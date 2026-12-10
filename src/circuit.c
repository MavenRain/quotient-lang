/* The circuit emitter of `langc circuit` (S17 u2).
   Emits the shared Block 1 words format (Z/src/llzk.c, Z/src/halo2.c):
   1 <field_id> <elem_size> <n=2> <m> <p=2> <ic> <instrs...>
   Public inputs: 0 = pre-root r, 1 = post-root r'.
   Outputs: 0 = r_calc, 1 = r'_calc, bound by eq out0 0 and eq out1 1. */
#include "circuit.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "fr.h"
#include "front/lower.h"

#define CIRCUIT_BLOCK_MAX 16u
#define CIRCUIT_UNROLL_MAX 1024u
#define CIRCUIT_DEPTH_MAX 4000u
#define CIRCUIT_KEY_BITS_MAX_BN254 252u
#define CIRCUIT_KEY_BITS_MAX_BB 29u
#define BABYBEAR_P_VAL 2013265921u
#define BABYBEAR_RANGE_LIMIT ((uint64_t)1u << 29u)

enum {
  TAG_CONST = 1u,
  TAG_ADD = 2u,
  TAG_SUB = 3u,
  TAG_MUL = 4u,
  TAG_OUT = 5u,
  TAG_EQ = 6u
};

/* Field moduli, low 32-bit limb first (matches Z/src/llzk.c). */
static const uint32_t BABYBEAR_P[1] = {2013265921u};
static const uint32_t BN254_R[8] = {
  4026531841u, 1138881939u, 2042196113u, 674490440u,
  2172737629u, 3092268470u, 3778125865u, 811880050u
};

typedef enum {
  CV_INPUT = 0,
  CV_WEIGHT = 1,
  CV_INST = 2
} CValKind;

typedef struct {
  CValKind kind;
  uint32_t idx;
} CVal;

typedef struct {
  uint32_t tag;
  CVal a;
  CVal b;
  uint32_t out_idx;
  uint32_t limbs[8];
} CInstr;

typedef struct {
  int used;
  uint64_t val;
  CVal cv;
} ConstMemo;

typedef struct {
  int used;
  CVal a;
  CVal b;
  CVal carry;
  CVal lo;
} AddMemo;

typedef struct {
  CVal v;
  int has_val;
  int has_const;
  uint64_t cval;
  int is_bool;
} SymScalar;

typedef enum {
  SYM_UNSET = 0,
  SYM_SCALAR = 1,
  SYM_BLOCK = 2
} SymKind;

typedef struct {
  SymKind kind;
  SymScalar sc;
  SymScalar fields[CIRCUIT_BLOCK_MAX];
  size_t len;
} SymVal;

typedef struct {
  uint32_t w_slot;
  SymScalar val;
  SymScalar alive;
} WriteEvent;

typedef struct {
  SymVal *locals;
  const SymScalar *reads;
  SymScalar *writes;
  int *write_seen;
  SymScalar alive;
  SymScalar path_cond;
  SymScalar ret_val;
} SymState;

/* Witness mode (--witness FILE): the field value of one circuit value. */
typedef struct {
  Fr v;
  int set;
} WitVal;

typedef struct {
  FrField field;
  const char *path;
  WitVal in[2];
  WitVal *w; /* one slot for each weight */
  size_t w_cap;
  WitVal *c; /* one slot for each computed value */
  size_t c_cap;
} Witness;

typedef struct {
  Machine *m;
  const char *cur_fn;
  CircuitField field;
  uint32_t field_id;
  uint32_t elem_size;
  uint32_t w_bits;
  uint32_t max_key_bits;
  uint32_t a_max;
  uint32_t space_bits;
  uint32_t k_bits;
  const uint32_t *modulus;
  uint32_t weight_count;
  uint32_t computed_count;
  CInstr *instrs;
  size_t instr_count;
  size_t instr_cap;
  int has_c_zero;
  CVal c_zero;
  int has_c_one;
  CVal c_one;
  int has_c_2pW;
  CVal c_2pW;
  int has_pow2[4];
  CVal pow2_mul[4];
  ConstMemo *const_memo;
  size_t const_memo_count;
  size_t const_memo_cap;
  AddMemo *add_memo;
  size_t add_memo_count;
  size_t add_memo_cap;
  WriteEvent *write_events;
  size_t write_event_count;
  size_t write_event_cap;
  Witness *wit; /* NULL when --witness is absent */
} CircuitEmit;

static int circuit_oom(CircuitEmit *e) {
  return diag_fail(e->m->diag, "OOM", e->cur_fn, "out of memory");
}

static CVal cval_make(CValKind kind, uint32_t idx) {
  CVal v;
  v.kind = kind;
  v.idx = idx;
  return v;
}

static int cval_eq(CVal a, CVal b) {
  return a.kind == b.kind && a.idx == b.idx;
}

static int cval_less(CVal a, CVal b) {
  if (a.kind != b.kind)
    return a.kind < b.kind;
  return a.idx < b.idx;
}

/* Reports 1 if the SIZE limbs K (low limb first) are below Q. */
static int limbs_below(const uint32_t *k, const uint32_t *q, uint32_t size) {
  uint32_t i;
  for (i = size; i > 0u; i--) {
    if (k[i - 1u] != q[i - 1u])
      return k[i - 1u] < q[i - 1u];
  }
  return 0;
}

static int limbs_is_u64(const uint32_t limbs[8], uint64_t val) {
  uint32_t i;
  if (limbs[0] != (uint32_t)(val & 0xFFFFFFFFu) || limbs[1] != (uint32_t)(val >> 32u))
    return 0;
  for (i = 2u; i < 8u; i++) {
    if (limbs[i] != 0u)
      return 0;
  }
  return 1;
}

static int limbs_is_2p64(const uint32_t limbs[8]) {
  return limbs[0] == 0u && limbs[1] == 0u && limbs[2] == 1u &&
         limbs[3] == 0u && limbs[4] == 0u && limbs[5] == 0u &&
         limbs[6] == 0u && limbs[7] == 0u;
}

/* Adds VAL * 2^BIT_SHIFT into the 256-bit low-limb-first integer LIMBS. */
static void limbs_add_u64_shl(uint32_t limbs[8], uint64_t val, uint32_t bit_shift) {
  uint32_t word_shift = bit_shift / 32u;
  uint32_t rem = bit_shift % 32u;
  uint64_t lo = val & 0xFFFFFFFFu;
  uint64_t hi = val >> 32u;
  uint32_t add[3];
  uint64_t carry = 0u;
  uint32_t k;
  add[0] = (uint32_t)((lo << rem) & 0xFFFFFFFFu);
  add[1] = (uint32_t)(((hi << rem) | (rem == 0u ? 0u : (lo >> (32u - rem)))) & 0xFFFFFFFFu);
  add[2] = rem == 0u ? 0u : (uint32_t)(hi >> (32u - rem));
  for (k = 0u; k < 3u && word_shift + k < 8u; k++) {
    uint64_t sum = (uint64_t)limbs[word_shift + k] + (uint64_t)add[k] + carry;
    limbs[word_shift + k] = (uint32_t)(sum & 0xFFFFFFFFu);
    carry = sum >> 32u;
  }
  while (carry != 0u && word_shift + k < 8u) {
    uint64_t sum = (uint64_t)limbs[word_shift + k] + carry;
    limbs[word_shift + k] = (uint32_t)(sum & 0xFFFFFFFFu);
    carry = sum >> 32u;
    k++;
  }
}

static FrField wit_field(CircuitField field) {
  switch (field) {
  case CIRCUIT_FIELD_BN254:
    return FR_BN254;
  case CIRCUIT_FIELD_BABYBEAR:
    return FR_BABYBEAR;
  }
  return FR_BN254;
}

static int wit_refuse(CircuitEmit *e, const char *msg) {
  return diag_fail(e->m->diag, "REFUSE_WITNESS", NULL, "%s", msg);
}

/* Makes slot IDX of the value array ARR available. A new slot is not set. */
static int wit_reserve(CircuitEmit *e, WitVal **arr, size_t *cap, size_t idx) {
  size_t ncap;
  WitVal *grown;
  if (idx < *cap)
    return 1;
  ncap = *cap == 0u ? 256u : *cap * 2u;
  if (ncap <= idx || ncap > ((size_t)-1) / sizeof *grown)
    return circuit_oom(e);
  grown = arena_alloc(e->m->arena, ncap * sizeof *grown);
  if (grown == NULL)
    return circuit_oom(e);
  if (*cap > 0u)
    memcpy(grown, *arr, *cap * sizeof *grown);
  memset(grown + *cap, 0, (ncap - *cap) * sizeof *grown);
  *arr = grown;
  *cap = ncap;
  return 1;
}

static WitVal *wit_at(CircuitEmit *e, CVal v) {
  Witness *w = e->wit;
  switch (v.kind) {
  case CV_INPUT:
    return v.idx < 2u ? &w->in[v.idx] : NULL;
  case CV_WEIGHT:
    return (size_t)v.idx < w->w_cap ? &w->w[v.idx] : NULL;
  case CV_INST:
    return (size_t)v.idx < w->c_cap ? &w->c[v.idx] : NULL;
  }
  return NULL;
}

static void wit_set(CircuitEmit *e, CVal v, Fr x) {
  WitVal *slot = wit_at(e, v);
  if (slot != NULL) {
    slot->v = x;
    slot->set = 1;
  }
}

static int wit_get(CircuitEmit *e, CVal v, Fr *out) {
  const WitVal *slot = wit_at(e, v);
  if (slot == NULL || !slot->set)
    return 0;
  *out = slot->v;
  return 1;
}

static Fr wit_low64(Fr x) {
  Fr lo = fr_zero();
  lo.limb[0] = x.limb[0];
  lo.limb[1] = x.limb[1];
  return lo;
}

/* Hint of range(w, bits): weight b_i is bit i of the value of W. */
static void wit_hint_range(CircuitEmit *e, CVal w, const CVal *b, uint32_t bits) {
  Fr x;
  uint32_t i;
  if (!wit_get(e, w, &x))
    return;
  for (i = 0u; i < bits; i++)
    wit_set(e, b[i], fr_from_u64(e->wit->field, (uint64_t)((x.limb[i / 32u] >> (i % 32u)) & 1u)));
}

/* Hint of add_carry(a, b) at 64 bits: s = a + b; c is bit 64 of s; r is the
   low 64 bits of s. */
static void wit_hint_add_carry(CircuitEmit *e, CVal av, CVal bv, CVal c, CVal r) {
  Fr a;
  Fr b;
  Fr s;
  if (!wit_get(e, av, &a) || !wit_get(e, bv, &b))
    return;
  s = fr_add(e->wit->field, a, b);
  wit_set(e, c, fr_from_u64(e->wit->field, (uint64_t)(s.limb[2] & 1u)));
  wit_set(e, r, wit_low64(s));
}

/* Hint of sub_borrow(a, b) at W_BITS: t is 1 if a < b; r = a - b + t * 2^W_BITS. */
static void wit_hint_sub_borrow(CircuitEmit *e, CVal av, CVal bv, CVal t, CVal r) {
  Fr a;
  Fr b;
  Fr d;
  int borrow;
  if (!wit_get(e, av, &a) || !wit_get(e, bv, &b))
    return;
  borrow = fr_cmp(a, b) < 0;
  d = fr_sub(e->wit->field, a, b);
  if (borrow) {
    Fr p = fr_zero();
    p.limb[e->w_bits / 32u] = (uint32_t)1u << (e->w_bits % 32u);
    d = fr_add(e->wit->field, d, p);
  }
  wit_set(e, t, fr_from_u64(e->wit->field, borrow ? 1u : 0u));
  wit_set(e, r, d);
}

/* Hint of mul(a, b) at 64 bits: p = a * b; hi is bits 64..127 of p; lo is the
   low 64 bits of p. */
static void wit_hint_mul(CircuitEmit *e, CVal av, CVal bv, CVal hi, CVal lo) {
  Fr a;
  Fr b;
  Fr p;
  Fr h;
  if (!wit_get(e, av, &a) || !wit_get(e, bv, &b))
    return;
  p = fr_mul(e->wit->field, a, b);
  h = fr_zero();
  h.limb[0] = p.limb[2];
  h.limb[1] = p.limb[3];
  wit_set(e, hi, h);
  wit_set(e, lo, wit_low64(p));
}

/* Hint of is_zero(d): the inverse of D (0 for D = 0). */
static void wit_hint_inv(CircuitEmit *e, CVal dv, CVal inv) {
  Fr d;
  if (!wit_get(e, dv, &d))
    return;
  wit_set(e, inv, fr_inv(e->wit->field, d));
}

/* Witness mode: gives the new instruction INS its field value. An eq with 2
   set sides is a check. An eq with one set side sets the other side if that
   side is an input or a weight (assign at tie). */
static int wit_shadow(CircuitEmit *e, const CInstr *ins) {
  Witness *w = e->wit;
  WitVal *a;
  WitVal *b;
  WitVal *o;
  if (ins->tag == TAG_EQ) {
    a = wit_at(e, ins->a);
    b = wit_at(e, ins->b);
    if (a == NULL || b == NULL)
      return diag_fail(e->m->diag, "INTERNAL", e->cur_fn, "witness value id is out of range");
    if (a->set && b->set)
      return fr_cmp(a->v, b->v) == 0 ? 1 : wit_refuse(e, "an eq does not hold");
    if (a->set && ins->b.kind != CV_INST) {
      *b = *a;
      return 1;
    }
    if (b->set && ins->a.kind != CV_INST) {
      *a = *b;
      return 1;
    }
    return wit_refuse(e, "an eq has a side that is not set");
  }
  if (!wit_reserve(e, &w->c, &w->c_cap, (size_t)e->computed_count))
    return 0;
  o = &w->c[e->computed_count];
  o->set = 0;
  if (ins->tag == TAG_CONST) {
    o->set = fr_from_limbs(w->field, ins->limbs, (size_t)e->elem_size, &o->v);
    return 1;
  }
  a = wit_at(e, ins->a);
  if (a == NULL)
    return diag_fail(e->m->diag, "INTERNAL", e->cur_fn, "witness value id is out of range");
  if (ins->tag == TAG_OUT) {
    *o = *a;
    return 1;
  }
  b = wit_at(e, ins->b);
  if (b == NULL)
    return diag_fail(e->m->diag, "INTERNAL", e->cur_fn, "witness value id is out of range");
  if (!a->set || !b->set)
    return 1;
  if (ins->tag == TAG_ADD)
    o->v = fr_add(w->field, a->v, b->v);
  else if (ins->tag == TAG_SUB)
    o->v = fr_sub(w->field, a->v, b->v);
  else
    o->v = fr_mul(w->field, a->v, b->v);
  o->set = 1;
  return 1;
}

static int alloc_weight(CircuitEmit *e, CVal *out) {
  if (e->weight_count == UINT32_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "weight count exceeds uint32 limit");
  if (e->wit != NULL && !wit_reserve(e, &e->wit->w, &e->wit->w_cap, (size_t)e->weight_count))
    return 0;
  *out = cval_make(CV_WEIGHT, e->weight_count);
  e->weight_count++;
  return 1;
}

static int push_instr(CircuitEmit *e, const CInstr *ins) {
  if (e->instr_count == (size_t)UINT32_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "instruction count exceeds uint32 limit");
  if (e->instr_count == e->instr_cap) {
    size_t cap = e->instr_cap == 0u ? 128u : e->instr_cap * 2u;
    CInstr *grown;
    if (cap <= e->instr_cap || cap > ((size_t)-1) / sizeof *grown)
      return circuit_oom(e);
    grown = arena_alloc(e->m->arena, cap * sizeof *grown);
    if (grown == NULL)
      return circuit_oom(e);
    if (e->instr_count > 0u)
      memcpy(grown, e->instrs, e->instr_count * sizeof *grown);
    e->instrs = grown;
    e->instr_cap = cap;
  }
  if (e->wit != NULL && !wit_shadow(e, ins))
    return 0;
  e->instrs[e->instr_count] = *ins;
  e->instr_count++;
  return 1;
}

static int emit_const_raw(CircuitEmit *e, const uint32_t limbs[8], CVal *out) {
  CInstr ins;
  uint32_t i;
  if (!limbs_below(limbs, e->modulus, e->elem_size))
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "constant is not below the field modulus");
  for (i = e->elem_size; i < 8u; i++) {
    if (limbs[i] != 0u)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "constant is not below the field modulus");
  }
  if (e->computed_count == UINT32_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "value count exceeds uint32 limit");
  memset(&ins, 0, sizeof ins);
  ins.tag = TAG_CONST;
  for (i = 0u; i < e->elem_size; i++)
    ins.limbs[i] = limbs[i];
  if (!push_instr(e, &ins))
    return 0;
  *out = cval_make(CV_INST, e->computed_count);
  e->computed_count++;
  return 1;
}

static int get_c_zero(CircuitEmit *e, CVal *out) {
  uint32_t limbs[8];
  if (!e->has_c_zero) {
    memset(limbs, 0, sizeof limbs);
    if (!emit_const_raw(e, limbs, &e->c_zero))
      return 0;
    e->has_c_zero = 1;
  }
  *out = e->c_zero;
  return 1;
}

static int get_c_one(CircuitEmit *e, CVal *out) {
  uint32_t limbs[8];
  if (!e->has_c_one) {
    memset(limbs, 0, sizeof limbs);
    limbs[0] = 1u;
    if (!emit_const_raw(e, limbs, &e->c_one))
      return 0;
    e->has_c_one = 1;
  }
  *out = e->c_one;
  return 1;
}

static int get_c_2pW(CircuitEmit *e, CVal *out) {
  uint32_t limbs[8];
  if (!e->has_c_2pW) {
    memset(limbs, 0, sizeof limbs);
    limbs_add_u64_shl(limbs, 1u, e->w_bits);
    if (!emit_const_raw(e, limbs, &e->c_2pW))
      return 0;
    e->has_c_2pW = 1;
  }
  *out = e->c_2pW;
  return 1;
}

static int get_pow2_mul(CircuitEmit *e, uint32_t k, CVal *out) {
  uint32_t limbs[8];
  if (k == 0u)
    return get_c_one(e, out);
  if (k == 1u)
    return get_c_2pW(e, out);
  if (k >= 4u)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "key shift exceeds field limit");
  if (!e->has_pow2[k]) {
    memset(limbs, 0, sizeof limbs);
    limbs_add_u64_shl(limbs, 1u, e->w_bits * k);
    if (!emit_const_raw(e, limbs, &e->pow2_mul[k]))
      return 0;
    e->has_pow2[k] = 1;
  }
  *out = e->pow2_mul[k];
  return 1;
}

static int emit_const_limbs(CircuitEmit *e, const uint32_t limbs[8], CVal *out) {
  if (limbs_is_u64(limbs, 0u))
    return get_c_zero(e, out);
  if (limbs_is_u64(limbs, 1u))
    return get_c_one(e, out);
  if (e->field == CIRCUIT_FIELD_BN254 && limbs_is_2p64(limbs))
    return get_c_2pW(e, out);
  if (e->field == CIRCUIT_FIELD_BABYBEAR && limbs_is_u64(limbs, BABYBEAR_RANGE_LIMIT))
    return get_c_2pW(e, out);
  return emit_const_raw(e, limbs, out);
}

static size_t const_memo_slot(const ConstMemo *tab, size_t cap, uint64_t val) {
  uint32_t h = (uint32_t)(val ^ (val >> 32u)) * 2654435761u;
  size_t i = (size_t)h & (cap - 1u);
  while (tab[i].used && tab[i].val != val)
    i = (i + 1u) & (cap - 1u);
  return i;
}

static int const_memo_find(const CircuitEmit *e, uint64_t val, CVal *out) {
  size_t i;
  if (e->const_memo_cap == 0u)
    return 0;
  i = const_memo_slot(e->const_memo, e->const_memo_cap, val);
  if (!e->const_memo[i].used)
    return 0;
  *out = e->const_memo[i].cv;
  return 1;
}

static int const_memo_put(CircuitEmit *e, uint64_t val, CVal cv) {
  size_t i;
  if (2u * (e->const_memo_count + 1u) > e->const_memo_cap) {
    size_t cap = e->const_memo_cap == 0u ? 32u : e->const_memo_cap * 2u;
    ConstMemo *grown;
    size_t k;
    if (cap <= e->const_memo_cap || cap > ((size_t)-1) / sizeof *grown)
      return circuit_oom(e);
    grown = arena_alloc(e->m->arena, cap * sizeof *grown);
    if (grown == NULL)
      return circuit_oom(e);
    for (k = 0u; k < e->const_memo_cap; k++) {
      if (e->const_memo[k].used)
        grown[const_memo_slot(grown, cap, e->const_memo[k].val)] = e->const_memo[k];
    }
    e->const_memo = grown;
    e->const_memo_cap = cap;
  }
  i = const_memo_slot(e->const_memo, e->const_memo_cap, val);
  if (!e->const_memo[i].used)
    e->const_memo_count++;
  e->const_memo[i].used = 1;
  e->const_memo[i].val = val;
  e->const_memo[i].cv = cv;
  return 1;
}

static int emit_const_u64(CircuitEmit *e, uint64_t val, CVal *out) {
  uint32_t limbs[8];
  if (val == 0u)
    return get_c_zero(e, out);
  if (val == 1u)
    return get_c_one(e, out);
  if (e->field == CIRCUIT_FIELD_BABYBEAR && val == BABYBEAR_RANGE_LIMIT)
    return get_c_2pW(e, out);
  if (const_memo_find(e, val, out))
    return 1;
  memset(limbs, 0, sizeof limbs);
  limbs[0] = (uint32_t)(val & 0xFFFFFFFFu);
  limbs[1] = (uint32_t)(val >> 32u);
  if (!emit_const_raw(e, limbs, out))
    return 0;
  return const_memo_put(e, val, *out);
}

static int emit_bin_instr(CircuitEmit *e, uint32_t tag, CVal a, CVal b, CVal *out) {
  CInstr ins;
  if (e->computed_count == UINT32_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "value count exceeds uint32 limit");
  memset(&ins, 0, sizeof ins);
  ins.tag = tag;
  ins.a = a;
  ins.b = b;
  if (!push_instr(e, &ins))
    return 0;
  *out = cval_make(CV_INST, e->computed_count);
  e->computed_count++;
  return 1;
}

static int emit_add(CircuitEmit *e, CVal a, CVal b, CVal *out) {
  return emit_bin_instr(e, TAG_ADD, a, b, out);
}

static int emit_sub(CircuitEmit *e, CVal a, CVal b, CVal *out) {
  return emit_bin_instr(e, TAG_SUB, a, b, out);
}

static int emit_mul(CircuitEmit *e, CVal a, CVal b, CVal *out) {
  return emit_bin_instr(e, TAG_MUL, a, b, out);
}

static int emit_out(CircuitEmit *e, uint32_t out_idx, CVal a, CVal *out) {
  CInstr ins;
  if (e->computed_count == UINT32_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "value count exceeds uint32 limit");
  memset(&ins, 0, sizeof ins);
  ins.tag = TAG_OUT;
  ins.out_idx = out_idx;
  ins.a = a;
  if (!push_instr(e, &ins))
    return 0;
  *out = cval_make(CV_INST, e->computed_count);
  e->computed_count++;
  return 1;
}

static int emit_eq(CircuitEmit *e, CVal a, CVal b) {
  CInstr ins;
  memset(&ins, 0, sizeof ins);
  ins.tag = TAG_EQ;
  ins.a = a;
  ins.b = b;
  return push_instr(e, &ins);
}

static SymScalar sym_const(uint64_t cval) {
  SymScalar s;
  memset(&s, 0, sizeof s);
  s.has_const = 1;
  s.cval = cval;
  s.is_bool = cval <= 1u;
  return s;
}

static SymScalar sym_var(CVal v, int is_bool) {
  SymScalar s;
  memset(&s, 0, sizeof s);
  s.v = v;
  s.has_val = 1;
  s.is_bool = is_bool ? 1 : 0;
  return s;
}

static SymVal sym_val_scalar(SymScalar sc) {
  SymVal v;
  memset(&v, 0, sizeof v);
  v.kind = SYM_SCALAR;
  v.sc = sc;
  return v;
}

static int sym_is_const_zero(SymScalar s) {
  return s.has_const && s.cval == 0u;
}

static int sym_is_const_one(SymScalar s) {
  return s.has_const && s.cval == 1u;
}

static int sym_scalar_same(SymScalar a, SymScalar b) {
  if (a.has_const && b.has_const)
    return a.cval == b.cval;
  if (!a.has_const && !b.has_const && a.has_val && b.has_val)
    return cval_eq(a.v, b.v);
  return 0;
}

static int sym_materialize(CircuitEmit *e, SymScalar s, CVal *out) {
  if (s.has_val) {
    *out = s.v;
    return 1;
  }
  if (s.has_const)
    return emit_const_u64(e, s.cval, out);
  return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "uninitialized symbolic scalar");
}

/* bool(x): sq = mul x x; eq sq x. */
static int emit_bool_val(CircuitEmit *e, CVal x) {
  CVal sq;
  if (!emit_mul(e, x, x, &sq))
    return 0;
  return emit_eq(e, sq, x);
}

/* range(w, bits): bits weights b_0..b_{bits-1} LSB-first, 4*bits - 1 instrs. */
static int emit_range_val(CircuitEmit *e, CVal w, uint32_t bits) {
  CVal b[256];
  CVal acc;
  uint32_t i;
  if (bits == 0u) {
    CVal z;
    if (!get_c_zero(e, &z))
      return 0;
    return emit_eq(e, w, z);
  }
  if (bits == 1u)
    return emit_bool_val(e, w);
  if (bits > 256u)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "range bit width exceeds limit");
  for (i = 0u; i < bits; i++) {
    if (!alloc_weight(e, &b[i]))
      return 0;
  }
  if (e->wit != NULL)
    wit_hint_range(e, w, b, bits);
  for (i = 0u; i < bits; i++) {
    CVal sq;
    if (!emit_mul(e, b[i], b[i], &sq) || !emit_eq(e, sq, b[i]))
      return 0;
  }
  acc = b[bits - 1u];
  for (i = bits - 1u; i > 0u; i--) {
    CVal dbl;
    if (!emit_add(e, acc, acc, &dbl) || !emit_add(e, dbl, b[i - 1u], &acc))
      return 0;
  }
  return emit_eq(e, acc, w);
}

/* is_zero(d): 1 weight inv, 4 instrs (+ cached c_one, c_zero); folded on const. */
static int emit_is_zero(CircuitEmit *e, SymScalar d, SymScalar *out) {
  CVal dv;
  CVal inv;
  CVal one;
  CVal zero;
  CVal di;
  CVal z;
  CVal dz;
  if (d.has_const) {
    *out = sym_const(d.cval == 0u ? 1u : 0u);
    return 1;
  }
  if (!sym_materialize(e, d, &dv) || !alloc_weight(e, &inv))
    return 0;
  if (e->wit != NULL)
    wit_hint_inv(e, dv, inv);
  if (!get_c_one(e, &one) || !get_c_zero(e, &zero))
    return 0;
  if (!emit_mul(e, dv, inv, &di) || !emit_sub(e, one, di, &z) ||
      !emit_mul(e, dv, z, &dz) || !emit_eq(e, dz, zero))
    return 0;
  *out = sym_var(z, 1);
  return 1;
}

/* mux(c, t, el) for boolean c: 0 weights, 3 instrs; folded on consts or t==el. */
static int emit_mux(CircuitEmit *e, SymScalar c, SymScalar t, SymScalar el, SymScalar *out) {
  CVal cv;
  CVal tv;
  CVal ev;
  CVal diff;
  CVal p;
  CVal res;
  if (c.has_const) {
    *out = c.cval != 0u ? t : el;
    return 1;
  }
  if (sym_scalar_same(t, el)) {
    *out = t;
    return 1;
  }
  if (t.has_const && el.has_const && t.cval == 1u && el.cval == 0u) {
    *out = c;
    return 1;
  }
  if (t.has_const && el.has_const && t.cval == 0u && el.cval == 1u) {
    CVal one;
    if (!get_c_one(e, &one) || !sym_materialize(e, c, &cv) || !emit_sub(e, one, cv, &res))
      return 0;
    *out = sym_var(res, 1);
    return 1;
  }
  if (!sym_materialize(e, c, &cv) || !sym_materialize(e, t, &tv) || !sym_materialize(e, el, &ev))
    return 0;
  if (!emit_sub(e, tv, ev, &diff) || !emit_mul(e, cv, diff, &p) || !emit_add(e, ev, p, &res))
    return 0;
  *out = sym_var(res, t.is_bool && el.is_bool);
  return 1;
}

/* Product of two boolean path predicates with constant folding. */
static int emit_mul_scalar(CircuitEmit *e, SymScalar a, SymScalar b, SymScalar *out) {
  CVal av;
  CVal bv;
  CVal pv;
  if (sym_is_const_zero(a) || sym_is_const_zero(b)) {
    *out = sym_const(0u);
    return 1;
  }
  if (sym_is_const_one(a)) {
    *out = b;
    return 1;
  }
  if (sym_is_const_one(b)) {
    *out = a;
    return 1;
  }
  if (a.has_const && b.has_const) {
    *out = sym_const((a.cval != 0u && b.cval != 0u) ? 1u : 0u);
    return 1;
  }
  if (!sym_materialize(e, a, &av) || !sym_materialize(e, b, &bv) || !emit_mul(e, av, bv, &pv))
    return 0;
  *out = sym_var(pv, a.is_bool && b.is_bool);
  return 1;
}

static size_t add_memo_slot(const AddMemo *tab, size_t cap, CVal a, CVal b) {
  uint32_t h = (a.idx * 2654435761u) ^ (b.idx * 2246822519u) ^
               ((uint32_t)a.kind << 24u) ^ ((uint32_t)b.kind << 16u);
  size_t i = (size_t)h & (cap - 1u);
  while (tab[i].used && !(cval_eq(tab[i].a, a) && cval_eq(tab[i].b, b)))
    i = (i + 1u) & (cap - 1u);
  return i;
}

static int add_memo_find(const CircuitEmit *e, CVal a, CVal b, CVal *carry, CVal *lo) {
  size_t i;
  if (e->add_memo_cap == 0u)
    return 0;
  if (cval_less(b, a)) {
    CVal tmp = a;
    a = b;
    b = tmp;
  }
  i = add_memo_slot(e->add_memo, e->add_memo_cap, a, b);
  if (!e->add_memo[i].used)
    return 0;
  *carry = e->add_memo[i].carry;
  *lo = e->add_memo[i].lo;
  return 1;
}

static int add_memo_put(CircuitEmit *e, CVal a, CVal b, CVal carry, CVal lo) {
  size_t i;
  if (cval_less(b, a)) {
    CVal tmp = a;
    a = b;
    b = tmp;
  }
  if (2u * (e->add_memo_count + 1u) > e->add_memo_cap) {
    size_t cap = e->add_memo_cap == 0u ? 32u : e->add_memo_cap * 2u;
    AddMemo *grown;
    size_t k;
    if (cap <= e->add_memo_cap || cap > ((size_t)-1) / sizeof *grown)
      return circuit_oom(e);
    grown = arena_alloc(e->m->arena, cap * sizeof *grown);
    if (grown == NULL)
      return circuit_oom(e);
    for (k = 0u; k < e->add_memo_cap; k++) {
      if (e->add_memo[k].used)
        grown[add_memo_slot(grown, cap, e->add_memo[k].a, e->add_memo[k].b)] = e->add_memo[k];
    }
    e->add_memo = grown;
    e->add_memo_cap = cap;
  }
  i = add_memo_slot(e->add_memo, e->add_memo_cap, a, b);
  if (!e->add_memo[i].used)
    e->add_memo_count++;
  e->add_memo[i].used = 1;
  e->add_memo[i].a = a;
  e->add_memo[i].b = b;
  e->add_memo[i].carry = carry;
  e->add_memo[i].lo = lo;
  return 1;
}

/* BN254 ADD / ADD_CARRY gadget [66 weights: c, r, 64 bits], SSA-memoized. */
static int emit_add_carry_bn254(CircuitEmit *e, CVal av, CVal bv, CVal *carry_out, CVal *lo_out) {
  CVal c;
  CVal r;
  CVal s;
  CVal c2p64;
  CVal ch;
  CVal rhs;
  if (add_memo_find(e, av, bv, carry_out, lo_out))
    return 1;
  if (!alloc_weight(e, &c) || !alloc_weight(e, &r))
    return 0;
  if (e->wit != NULL)
    wit_hint_add_carry(e, av, bv, c, r);
  if (!emit_bool_val(e, c) || !emit_range_val(e, r, 64u))
    return 0;
  if (!emit_add(e, av, bv, &s) || !get_c_2pW(e, &c2p64) ||
      !emit_mul(e, c, c2p64, &ch) || !emit_add(e, r, ch, &rhs) ||
      !emit_eq(e, s, rhs))
    return 0;
  if (!add_memo_put(e, av, bv, c, r))
    return 0;
  *carry_out = c;
  *lo_out = r;
  return 1;
}

/* sub_borrow(a, b) at W_BITS (64 for BN254, 29 for BabyBear):
   bool(t); range(r, W_BITS); d = sub a b; th = mul t c_2pW; lhs = add d th; eq lhs r. */
static int emit_sub_borrow(CircuitEmit *e, CVal av, CVal bv, CVal *borrow_out, CVal *rem_out) {
  CVal t;
  CVal r;
  CVal d;
  CVal c2pW;
  CVal th;
  CVal lhs;
  if (!alloc_weight(e, &t) || !alloc_weight(e, &r))
    return 0;
  if (e->wit != NULL)
    wit_hint_sub_borrow(e, av, bv, t, r);
  if (!emit_bool_val(e, t) || !emit_range_val(e, r, e->w_bits))
    return 0;
  if (!emit_sub(e, av, bv, &d) || !get_c_2pW(e, &c2pW) ||
      !emit_mul(e, t, c2pW, &th) || !emit_add(e, d, th, &lhs) ||
      !emit_eq(e, lhs, r))
    return 0;
  *borrow_out = t;
  *rem_out = r;
  return 1;
}

/* BN254 MUL gadget [130 weights: hi, lo, 128 bits]. */
static int emit_mul_bn254(CircuitEmit *e, CVal av, CVal bv, CVal *lo_out) {
  CVal hi;
  CVal lo;
  CVal p;
  CVal c2p64;
  CVal hs;
  CVal rhs;
  if (!alloc_weight(e, &hi) || !alloc_weight(e, &lo))
    return 0;
  if (e->wit != NULL)
    wit_hint_mul(e, av, bv, hi, lo);
  if (!emit_range_val(e, hi, 64u) || !emit_range_val(e, lo, 64u))
    return 0;
  if (!emit_mul(e, av, bv, &p) || !get_c_2pW(e, &c2p64) ||
      !emit_mul(e, hi, c2p64, &hs) || !emit_add(e, hs, lo, &rhs) ||
      !emit_eq(e, p, rhs))
    return 0;
  *lo_out = lo;
  return 1;
}

static int record_write_event(CircuitEmit *e, uint32_t w_slot, SymScalar val, SymScalar alive) {
  WriteEvent ev;
  if (e->write_event_count == e->write_event_cap) {
    size_t cap = e->write_event_cap == 0u ? 16u : e->write_event_cap * 2u;
    WriteEvent *grown;
    if (cap <= e->write_event_cap || cap > ((size_t)-1) / sizeof *grown)
      return circuit_oom(e);
    grown = arena_alloc(e->m->arena, cap * sizeof *grown);
    if (grown == NULL)
      return circuit_oom(e);
    if (e->write_event_count > 0u)
      memcpy(grown, e->write_events, e->write_event_count * sizeof *grown);
    e->write_events = grown;
    e->write_event_cap = cap;
  }
  ev.w_slot = w_slot;
  ev.val = val;
  ev.alive = alive;
  e->write_events[e->write_event_count] = ev;
  e->write_event_count++;
  return 1;
}

/* Static scan of an IR function for constructs that are always refused
   (row 3: WHILE, DIV, MOD, block > 16; row 5: BabyBear const >= p). */
static int scan_expr_unsupported(CircuitEmit *e, const IrExpr *expr, unsigned depth) {
  if (expr == NULL)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "null IR expression");
  if (depth > CIRCUIT_DEPTH_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "expression nesting exceeds depth limit");
  switch (expr->kind) {
  case IR_EXPR_CONST:
    if (e->field == CIRCUIT_FIELD_BABYBEAR && expr->value >= (uint64_t)BABYBEAR_P_VAL)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "constant is not below the field modulus");
    return 1;
  case IR_EXPR_LOCAL:
  case IR_EXPR_BUFFER:
    return 1;
  case IR_EXPR_LOAD:
    return scan_expr_unsupported(e, expr->left, depth + 1u);
  case IR_EXPR_BINARY:
    if (expr->op == IR_OP_DIV)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "division is not supported in circuit");
    if (expr->op == IR_OP_MOD)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "modulo is not supported in circuit");
    return scan_expr_unsupported(e, expr->left, depth + 1u) &&
           scan_expr_unsupported(e, expr->right, depth + 1u);
  }
  return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "unknown IR expression");
}

static int scan_block_unsupported(CircuitEmit *e, const IrBlock *b, unsigned depth);

static int scan_stmt_unsupported(CircuitEmit *e, const IrStmt *st, unsigned depth) {
  size_t k;
  if (st == NULL)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "null IR statement");
  if (depth > CIRCUIT_DEPTH_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "statement nesting exceeds depth limit");
  switch (st->kind) {
  case IR_STMT_SET:
  case IR_STMT_RETURN:
  case IR_STMT_STORE:
    return scan_expr_unsupported(e, st->expr, depth + 1u);
  case IR_STMT_ALLOC:
    if (st->field_count > CIRCUIT_BLOCK_MAX)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "block length exceeds circuit limit 16");
    for (k = 0u; k < st->field_count; k++) {
      if (!scan_expr_unsupported(e, st->fields[k], depth + 1u))
        return 0;
    }
    return 1;
  case IR_STMT_IF:
    return scan_expr_unsupported(e, st->expr, depth + 1u) &&
           scan_block_unsupported(e, &st->body, depth + 1u) &&
           scan_block_unsupported(e, &st->otherwise, depth + 1u);
  case IR_STMT_SWITCH:
    if (!scan_expr_unsupported(e, st->expr, depth + 1u))
      return 0;
    for (k = 0u; k < st->arm_count; k++) {
      if (!scan_block_unsupported(e, &st->arms[k], depth + 1u))
        return 0;
    }
    return 1;
  case IR_STMT_REPEAT:
    return scan_expr_unsupported(e, st->expr, depth + 1u) &&
           scan_block_unsupported(e, &st->body, depth + 1u);
  case IR_STMT_WHILE:
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "while loop is not supported in circuit");
  }
  return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "unknown IR statement");
}

static int scan_block_unsupported(CircuitEmit *e, const IrBlock *b, unsigned depth) {
  size_t i;
  if (depth > CIRCUIT_DEPTH_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "block nesting exceeds depth limit");
  for (i = 0u; i < b->count; i++) {
    if (!scan_stmt_unsupported(e, b->items[i], depth + 1u))
      return 0;
  }
  return 1;
}

/* Reports 1 if B contains an IR_STMT_STORE statement. */
static int block_has_store(const IrBlock *b, unsigned depth) {
  size_t i;
  size_t k;
  if (depth > CIRCUIT_DEPTH_MAX)
    return 1;
  for (i = 0u; i < b->count; i++) {
    const IrStmt *st = b->items[i];
    switch (st->kind) {
    case IR_STMT_STORE:
      return 1;
    case IR_STMT_IF:
      if (block_has_store(&st->body, depth + 1u) || block_has_store(&st->otherwise, depth + 1u))
        return 1;
      break;
    case IR_STMT_SWITCH:
      for (k = 0u; k < st->arm_count; k++) {
        if (block_has_store(&st->arms[k], depth + 1u))
          return 1;
      }
      break;
    case IR_STMT_REPEAT:
    case IR_STMT_WHILE:
      if (block_has_store(&st->body, depth + 1u))
        return 1;
      break;
    case IR_STMT_SET:
    case IR_STMT_ALLOC:
    case IR_STMT_RETURN:
      break;
    }
  }
  return 0;
}

/* D4 block merge: merges two live SymVals under boolean COND. */
static int merge_sym_val(CircuitEmit *e, SymScalar cond, const SymVal *vt, const SymVal *ve, SymVal *out) {
  size_t k;
  size_t max_len;
  memset(out, 0, sizeof *out);
  if (vt->kind == SYM_UNSET || ve->kind == SYM_UNSET) {
    out->kind = SYM_UNSET;
    return 1;
  }
  if (vt->kind != ve->kind)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "scalar and block merge mismatch");
  switch (vt->kind) {
  case SYM_UNSET:
    out->kind = SYM_UNSET;
    return 1;
  case SYM_SCALAR:
    out->kind = SYM_SCALAR;
    return emit_mux(e, cond, vt->sc, ve->sc, &out->sc);
  case SYM_BLOCK:
    max_len = vt->len > ve->len ? vt->len : ve->len;
    if (max_len > CIRCUIT_BLOCK_MAX)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "block length exceeds circuit limit 16");
    out->kind = SYM_BLOCK;
    out->len = max_len;
    for (k = 0u; k < max_len; k++) {
      SymScalar ft = k < vt->len ? vt->fields[k] : sym_const(0u);
      SymScalar fe = k < ve->len ? ve->fields[k] : sym_const(0u);
      if (!emit_mux(e, cond, ft, fe, &out->fields[k]))
        return 0;
    }
    return 1;
  }
  return 0;
}

static int sym_state_clone(CircuitEmit *e, const SymState *src, uint32_t local_count, uint32_t write_count, SymState *dst) {
  memset(dst, 0, sizeof *dst);
  dst->reads = src->reads;
  dst->alive = src->alive;
  dst->path_cond = src->path_cond;
  dst->ret_val = src->ret_val;
  if (local_count > 0u) {
    dst->locals = arena_alloc(e->m->arena, (size_t)local_count * sizeof *dst->locals);
    if (dst->locals == NULL)
      return circuit_oom(e);
    memcpy(dst->locals, src->locals, (size_t)local_count * sizeof *dst->locals);
  }
  if (write_count > 0u) {
    dst->writes = arena_alloc(e->m->arena, (size_t)write_count * sizeof *dst->writes);
    dst->write_seen = arena_alloc(e->m->arena, (size_t)write_count * sizeof *dst->write_seen);
    if (dst->writes == NULL || dst->write_seen == NULL)
      return circuit_oom(e);
    memcpy(dst->writes, src->writes, (size_t)write_count * sizeof *dst->writes);
    memcpy(dst->write_seen, src->write_seen, (size_t)write_count * sizeof *dst->write_seen);
  }
  return 1;
}

static int eval_binary(CircuitEmit *e, IrOp op, SymScalar a, SymScalar b, SymScalar *out) {
  CVal av;
  CVal bv;
  CVal rv;
  CVal carry;
  CVal lo;
  CVal borrow;
  CVal rem;
  CVal one;
  CVal nt;
  switch (op) {
  case IR_OP_DIV:
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "division is not supported in circuit");
  case IR_OP_MOD:
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "modulo is not supported in circuit");
  case IR_OP_ADD:
    if (a.has_const && b.has_const) {
      if (e->field == CIRCUIT_FIELD_BABYBEAR)
        *out = sym_const((a.cval + b.cval) % (uint64_t)BABYBEAR_P_VAL);
      else
        *out = sym_const((uint64_t)(a.cval + b.cval));
      return 1;
    }
    if (!sym_materialize(e, a, &av) || !sym_materialize(e, b, &bv))
      return 0;
    if (e->field == CIRCUIT_FIELD_BABYBEAR) {
      if (!emit_add(e, av, bv, &rv))
        return 0;
      *out = sym_var(rv, 0);
      return 1;
    }
    if (!emit_add_carry_bn254(e, av, bv, &carry, &lo))
      return 0;
    *out = sym_var(lo, 0);
    return 1;
  case IR_OP_ADD_CARRY:
    if (e->field == CIRCUIT_FIELD_BABYBEAR) {
      *out = sym_const(0u);
      return 1;
    }
    if (a.has_const && b.has_const) {
      *out = sym_const(a.cval > UINT64_MAX - b.cval ? 1u : 0u);
      return 1;
    }
    if (!sym_materialize(e, a, &av) || !sym_materialize(e, b, &bv))
      return 0;
    if (!emit_add_carry_bn254(e, av, bv, &carry, &lo))
      return 0;
    *out = sym_var(carry, 1);
    return 1;
  case IR_OP_SUB:
    if (a.has_const && b.has_const) {
      if (e->field == CIRCUIT_FIELD_BABYBEAR)
        *out = sym_const((a.cval + (uint64_t)BABYBEAR_P_VAL - b.cval) % (uint64_t)BABYBEAR_P_VAL);
      else
        *out = sym_const(a.cval >= b.cval ? a.cval - b.cval : 0u);
      return 1;
    }
    if (!sym_materialize(e, a, &av) || !sym_materialize(e, b, &bv))
      return 0;
    if (e->field == CIRCUIT_FIELD_BABYBEAR) {
      if (!emit_sub(e, av, bv, &rv))
        return 0;
      *out = sym_var(rv, 0);
      return 1;
    }
    if (!emit_sub_borrow(e, av, bv, &borrow, &rem) || !get_c_one(e, &one) ||
        !emit_sub(e, one, borrow, &nt) || !emit_mul(e, nt, rem, &rv))
      return 0;
    *out = sym_var(rv, 0);
    return 1;
  case IR_OP_LE:
    if (e->field == CIRCUIT_FIELD_BABYBEAR) {
      if ((a.has_const && a.cval >= BABYBEAR_RANGE_LIMIT) ||
          (b.has_const && b.cval >= BABYBEAR_RANGE_LIMIT))
        return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "constant exceeds BabyBear range limit in LE");
    }
    if (a.has_const && b.has_const) {
      *out = sym_const(a.cval <= b.cval ? 1u : 0u);
      return 1;
    }
    if (!sym_materialize(e, a, &av) || !sym_materialize(e, b, &bv))
      return 0;
    if (!emit_sub_borrow(e, bv, av, &borrow, &rem) || !get_c_one(e, &one) ||
        !emit_sub(e, one, borrow, &rv))
      return 0;
    *out = sym_var(rv, 1);
    return 1;
  case IR_OP_MUL:
    if (a.has_const && b.has_const) {
      if (e->field == CIRCUIT_FIELD_BABYBEAR)
        *out = sym_const((a.cval * b.cval) % (uint64_t)BABYBEAR_P_VAL);
      else
        *out = sym_const((uint64_t)(a.cval * b.cval));
      return 1;
    }
    if (!sym_materialize(e, a, &av) || !sym_materialize(e, b, &bv))
      return 0;
    if (e->field == CIRCUIT_FIELD_BABYBEAR) {
      if (!emit_mul(e, av, bv, &rv))
        return 0;
      *out = sym_var(rv, 0);
      return 1;
    }
    if (!emit_mul_bn254(e, av, bv, &lo))
      return 0;
    *out = sym_var(lo, 0);
    return 1;
  case IR_OP_EQ:
    if (a.has_const && b.has_const) {
      *out = sym_const(a.cval == b.cval ? 1u : 0u);
      return 1;
    }
    if (!sym_materialize(e, a, &av) || !sym_materialize(e, b, &bv) || !emit_sub(e, av, bv, &rv))
      return 0;
    return emit_is_zero(e, sym_var(rv, 0), out);
  }
  return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "unknown IR binary operator");
}

static int eval_expr(CircuitEmit *e, const IrFunc *fn, const IrExpr *expr, const SymState *st, unsigned depth, SymVal *out) {
  SymVal lv;
  SymVal rv;
  SymScalar sc;
  if (depth > CIRCUIT_DEPTH_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "expression nesting exceeds depth limit");
  switch (expr->kind) {
  case IR_EXPR_CONST:
    if (e->field == CIRCUIT_FIELD_BABYBEAR && expr->value >= (uint64_t)BABYBEAR_P_VAL)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "constant is not below the field modulus");
    *out = sym_val_scalar(sym_const(expr->value));
    return 1;
  case IR_EXPR_LOCAL:
    if (expr->local >= fn->local_count || st->locals[expr->local].kind == SYM_UNSET)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "read of unset local in circuit");
    *out = st->locals[expr->local];
    return 1;
  case IR_EXPR_BINARY:
    if (!eval_expr(e, fn, expr->left, st, depth + 1u, &lv) ||
        !eval_expr(e, fn, expr->right, st, depth + 1u, &rv))
      return 0;
    if (lv.kind != SYM_SCALAR || rv.kind != SYM_SCALAR)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "binary operator requires scalar operands");
    if (!eval_binary(e, expr->op, lv.sc, rv.sc, &sc))
      return 0;
    *out = sym_val_scalar(sc);
    return 1;
  case IR_EXPR_LOAD:
    if (!eval_expr(e, fn, expr->left, st, depth + 1u, &lv))
      return 0;
    if (lv.kind != SYM_BLOCK || expr->field >= lv.len)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "invalid block load in circuit");
    *out = sym_val_scalar(lv.fields[expr->field]);
    return 1;
  case IR_EXPR_BUFFER:
    if (st->reads == NULL || expr->field >= fn->read_words)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "buffer read index is out of range");
    *out = sym_val_scalar(st->reads[expr->field]);
    return 1;
  }
  return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "unknown IR expression");
}

static int eval_block(CircuitEmit *e, const IrFunc *fn, const IrBlock *b, SymState *st, unsigned depth);

static int eval_if(CircuitEmit *e, const IrFunc *fn, const IrStmt *st, SymState *cur, unsigned depth) {
  SymVal cond_v;
  SymScalar b;
  SymState then_st;
  SymState else_st;
  uint32_t write_count = fn->buffer_words > fn->read_words ? fn->buffer_words - fn->read_words : 0u;
  uint32_t i;
  int then_dead;
  int else_dead;
  if (!eval_expr(e, fn, st->expr, cur, depth + 1u, &cond_v))
    return 0;
  if (cond_v.kind != SYM_SCALAR)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "if condition must be scalar");
  if (cond_v.sc.has_const)
    return eval_block(e, fn, cond_v.sc.cval != 0u ? &st->body : &st->otherwise, cur, depth + 1u);
  if (cond_v.sc.is_bool) {
    b = cond_v.sc;
  } else {
    SymScalar z;
    CVal one;
    CVal zv;
    CVal bv;
    if (!emit_is_zero(e, cond_v.sc, &z) || !get_c_one(e, &one) ||
        !sym_materialize(e, z, &zv) || !emit_sub(e, one, zv, &bv))
      return 0;
    b = sym_var(bv, 1);
  }
  if (!sym_state_clone(e, cur, fn->local_count, write_count, &then_st) ||
      !sym_state_clone(e, cur, fn->local_count, write_count, &else_st))
    return 0;
  if (write_count > 0u && block_has_store(&st->body, 0u)) {
    if (!emit_mul_scalar(e, cur->path_cond, b, &then_st.path_cond))
      return 0;
  }
  if (write_count > 0u && block_has_store(&st->otherwise, 0u)) {
    CVal one;
    CVal bv;
    CVal nbv;
    if (!get_c_one(e, &one) || !sym_materialize(e, b, &bv) || !emit_sub(e, one, bv, &nbv))
      return 0;
    if (!emit_mul_scalar(e, cur->path_cond, sym_var(nbv, 1), &else_st.path_cond))
      return 0;
  }
  if (!eval_block(e, fn, &st->body, &then_st, depth + 1u) ||
      !eval_block(e, fn, &st->otherwise, &else_st, depth + 1u))
    return 0;
  if (!emit_mux(e, b, then_st.alive, else_st.alive, &cur->alive) ||
      !emit_mux(e, b, then_st.ret_val, else_st.ret_val, &cur->ret_val))
    return 0;
  for (i = 0u; i < write_count; i++) {
    cur->write_seen[i] = then_st.write_seen[i] || else_st.write_seen[i];
    if (cur->write_seen[i]) {
      if (!emit_mux(e, b, then_st.writes[i], else_st.writes[i], &cur->writes[i]))
        return 0;
    }
  }
  then_dead = sym_is_const_zero(then_st.alive);
  else_dead = sym_is_const_zero(else_st.alive);
  if (then_dead && else_dead)
    return 1;
  for (i = 0u; i < fn->local_count; i++) {
    if (then_dead) {
      cur->locals[i] = else_st.locals[i];
    } else if (else_dead) {
      cur->locals[i] = then_st.locals[i];
    } else {
      if (!merge_sym_val(e, b, &then_st.locals[i], &else_st.locals[i], &cur->locals[i]))
        return 0;
    }
  }
  return 1;
}

static int eval_switch(CircuitEmit *e, const IrFunc *fn, const IrStmt *st, SymState *cur, unsigned depth) {
  SymVal scrut;
  size_t k = st->arm_count;
  size_t a;
  uint32_t write_count = fn->buffer_words > fn->read_words ? fn->buffer_words - fn->read_words : 0u;
  uint32_t i;
  SymScalar *hits;
  SymState *arms;
  if (k == 0u)
    return 1;
  if (!eval_expr(e, fn, st->expr, cur, depth + 1u, &scrut))
    return 0;
  if (scrut.kind != SYM_SCALAR)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "switch value must be scalar");
  if (scrut.sc.has_const) {
    size_t arm_idx = scrut.sc.cval < (uint64_t)k ? (size_t)scrut.sc.cval : (k - 1u);
    return eval_block(e, fn, &st->arms[arm_idx], cur, depth + 1u);
  }
  if (k == 1u)
    return eval_block(e, fn, &st->arms[0], cur, depth + 1u);
  hits = arena_alloc(e->m->arena, k * sizeof *hits);
  arms = arena_alloc(e->m->arena, k * sizeof *arms);
  if (hits == NULL || arms == NULL)
    return circuit_oom(e);
  if (k == 2u && scrut.sc.is_bool) {
    CVal one;
    CVal sv;
    CVal h0;
    if (!get_c_one(e, &one) || !sym_materialize(e, scrut.sc, &sv) || !emit_sub(e, one, sv, &h0))
      return 0;
    hits[0] = sym_var(h0, 1);
    hits[1] = scrut.sc;
  } else {
    SymScalar sum_hits = sym_const(0u);
    CVal one;
    CVal shv;
    CVal lastv;
    for (a = 0u; a + 1u < k; a++) {
      SymScalar diff_sc;
      if (a == 0u) {
        diff_sc = scrut.sc;
      } else {
        CVal sv;
        CVal cv;
        CVal dv;
        if (!sym_materialize(e, scrut.sc, &sv) || !emit_const_u64(e, (uint64_t)a, &cv) ||
            !emit_sub(e, sv, cv, &dv))
          return 0;
        diff_sc = sym_var(dv, 0);
      }
      if (!emit_is_zero(e, diff_sc, &hits[a]))
        return 0;
      if (a == 0u) {
        sum_hits = hits[0];
      } else {
        CVal s1;
        CVal s2;
        CVal av;
        if (!sym_materialize(e, sum_hits, &s1) || !sym_materialize(e, hits[a], &s2) ||
            !emit_add(e, s1, s2, &av))
          return 0;
        sum_hits = sym_var(av, 0);
      }
    }
    if (!get_c_one(e, &one) || !sym_materialize(e, sum_hits, &shv) || !emit_sub(e, one, shv, &lastv))
      return 0;
    hits[k - 1u] = sym_var(lastv, 1);
  }
  for (a = 0u; a < k; a++) {
    if (!sym_state_clone(e, cur, fn->local_count, write_count, &arms[a]))
      return 0;
    if (write_count > 0u && block_has_store(&st->arms[a], 0u)) {
      if (!emit_mul_scalar(e, cur->path_cond, hits[a], &arms[a].path_cond))
        return 0;
    }
    if (!eval_block(e, fn, &st->arms[a], &arms[a], depth + 1u))
      return 0;
  }
  cur->alive = arms[0].alive;
  cur->ret_val = arms[0].ret_val;
  for (a = 1u; a < k; a++) {
    if (!emit_mux(e, hits[a], arms[a].alive, cur->alive, &cur->alive) ||
        !emit_mux(e, hits[a], arms[a].ret_val, cur->ret_val, &cur->ret_val))
      return 0;
  }
  for (i = 0u; i < write_count; i++) {
    int seen = 0;
    for (a = 0u; a < k; a++)
      seen = seen || arms[a].write_seen[i];
    cur->write_seen[i] = seen;
    if (seen) {
      SymScalar acc_w = arms[0].writes[i];
      for (a = 1u; a < k; a++) {
        if (!emit_mux(e, hits[a], arms[a].writes[i], acc_w, &acc_w))
          return 0;
      }
      cur->writes[i] = acc_w;
    }
  }
  for (i = 0u; i < fn->local_count; i++) {
    int has_live = 0;
    SymVal acc_l;
    memset(&acc_l, 0, sizeof acc_l);
    for (a = 0u; a < k; a++) {
      if (sym_is_const_zero(arms[a].alive))
        continue;
      if (!has_live) {
        acc_l = arms[a].locals[i];
        has_live = 1;
      } else {
        SymVal merged;
        if (!merge_sym_val(e, hits[a], &arms[a].locals[i], &acc_l, &merged))
          return 0;
        acc_l = merged;
      }
    }
    if (has_live)
      cur->locals[i] = acc_l;
  }
  return 1;
}

static int eval_stmt(CircuitEmit *e, const IrFunc *fn, const IrStmt *st, SymState *cur, unsigned depth) {
  SymVal v;
  SymVal blk;
  size_t k;
  uint64_t iter;
  uint32_t w_slot;
  SymScalar eff_alive;
  if (depth > CIRCUIT_DEPTH_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "statement nesting exceeds depth limit");
  switch (st->kind) {
  case IR_STMT_SET:
    if (st->local >= fn->local_count)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "local index is out of range");
    if (!eval_expr(e, fn, st->expr, cur, depth + 1u, &v))
      return 0;
    cur->locals[st->local] = v;
    return 1;
  case IR_STMT_ALLOC:
    if (st->local >= fn->local_count)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "local index is out of range");
    if (st->field_count > CIRCUIT_BLOCK_MAX)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "block length exceeds circuit limit 16");
    memset(&blk, 0, sizeof blk);
    blk.kind = SYM_BLOCK;
    blk.len = st->field_count;
    for (k = 0u; k < st->field_count; k++) {
      if (!eval_expr(e, fn, st->fields[k], cur, depth + 1u, &v))
        return 0;
      if (v.kind != SYM_SCALAR)
        return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "nested block allocation is not supported");
      blk.fields[k] = v.sc;
    }
    cur->locals[st->local] = blk;
    return 1;
  case IR_STMT_IF:
    return eval_if(e, fn, st, cur, depth);
  case IR_STMT_SWITCH:
    return eval_switch(e, fn, st, cur, depth);
  case IR_STMT_REPEAT:
    if (st->counter >= fn->local_count)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "repeat counter index is out of range");
    if (!eval_expr(e, fn, st->expr, cur, depth + 1u, &v))
      return 0;
    if (v.kind != SYM_SCALAR || !v.sc.has_const || v.sc.cval > CIRCUIT_UNROLL_MAX)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "repeat bound must be a constant at most 1024");
    for (iter = v.sc.cval; iter > 0u; iter--) {
      if (sym_is_const_zero(cur->alive))
        break;
      cur->locals[st->counter] = sym_val_scalar(sym_const(iter));
      if (!eval_block(e, fn, &st->body, cur, depth + 1u))
        return 0;
    }
    if (!sym_is_const_zero(cur->alive))
      cur->locals[st->counter] = sym_val_scalar(sym_const(0u));
    return 1;
  case IR_STMT_WHILE:
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "while loop is not supported in circuit");
  case IR_STMT_RETURN:
    if (sym_is_const_zero(cur->alive))
      return 1;
    if (!eval_expr(e, fn, st->expr, cur, depth + 1u, &v))
      return 0;
    if (v.kind != SYM_SCALAR)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "return value must be scalar");
    if (!emit_mux(e, cur->alive, v.sc, cur->ret_val, &cur->ret_val))
      return 0;
    cur->alive = sym_const(0u);
    return 1;
  case IR_STMT_STORE:
    if (sym_is_const_zero(cur->alive))
      return 1;
    if (cur->writes == NULL || st->word < fn->read_words || st->word >= fn->buffer_words)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "buffer store index is out of range");
    if (!eval_expr(e, fn, st->expr, cur, depth + 1u, &v))
      return 0;
    if (v.kind != SYM_SCALAR)
      return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "store value must be scalar");
    w_slot = st->word - fn->read_words;
    if (!emit_mul_scalar(e, cur->path_cond, cur->alive, &eff_alive))
      return 0;
    if (!record_write_event(e, w_slot, v.sc, eff_alive))
      return 0;
    if (!emit_mux(e, cur->alive, v.sc, cur->writes[w_slot], &cur->writes[w_slot]))
      return 0;
    cur->write_seen[w_slot] = 1;
    return 1;
  }
  return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "unknown IR statement");
}

static int eval_block(CircuitEmit *e, const IrFunc *fn, const IrBlock *b, SymState *st, unsigned depth) {
  size_t i;
  if (depth > CIRCUIT_DEPTH_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "block nesting exceeds depth limit");
  for (i = 0u; i < b->count; i++) {
    if (sym_is_const_zero(st->alive))
      break;
    if (!eval_stmt(e, fn, b->items[i], st, depth + 1u))
      return 0;
  }
  return 1;
}

static int eval_pure_func(CircuitEmit *e, const IrFunc *fn, const SymScalar *args, size_t argc, SymScalar *out) {
  SymState st;
  const char *prev_fn = e->cur_fn;
  size_t i;
  if (argc != fn->param_count || argc > (size_t)fn->local_count)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", fn->name, "function arity mismatch in circuit");
  memset(&st, 0, sizeof st);
  if (fn->local_count > 0u) {
    st.locals = arena_alloc(e->m->arena, (size_t)fn->local_count * sizeof *st.locals);
    if (st.locals == NULL)
      return circuit_oom(e);
  }
  for (i = 0u; i < argc; i++)
    st.locals[i] = sym_val_scalar(args[i]);
  st.alive = sym_const(1u);
  st.path_cond = sym_const(1u);
  st.ret_val = sym_const(0u);
  e->cur_fn = fn->name;
  if (!eval_block(e, fn, &fn->body, &st, 0u)) {
    e->cur_fn = prev_fn;
    return 0;
  }
  e->cur_fn = prev_fn;
  *out = st.ret_val;
  return 1;
}

/* 1 if T is the domain family Size. */
static int is_size_type(const Machine *m, const Value *t) {
  return val_is(t, OP_FAMILY) && t->argc == 0u && t->inst < m->family_count &&
         m->families[t->inst].name != NULL && strcmp(m->families[t->inst].name, "Size") == 0;
}

/* Closed numeral of Nat, Flag or Size value (matches lower.c fp_numeral). */
static int closed_numeral(const Machine *m, const Value *v, uint64_t *out) {
  uint64_t n = 0u;
  if (v != NULL && v->kind == VAL_NAT) {
    *out = v->nat;
    return 1;
  }
  if (val_is(v, OP_FLAG_NO)) {
    *out = 0u;
    return 1;
  }
  if (val_is(v, OP_FLAG_YES)) {
    *out = 1u;
    return 1;
  }
  while (v != NULL && val_is(v, OP_CTOR)) {
    const CtorInfo *c = &m->ctors[v->inst];
    const FamilyInfo *fam = &m->families[c->family];
    if (fam->name == NULL || strcmp(fam->name, "Size") != 0 || v->argc != fam->param_count + c->field_count)
      return 0;
    if (c->field_count == 0u) {
      *out = n;
      return 1;
    }
    if (c->field_count != 1u)
      return 0;
    n++;
    v = v->args[fam->param_count];
  }
  return 0;
}

/* Evaluates def index AT, mapping any non-OOM failure to REFUSE_CIRCUIT. */
static const Value *eval_closed_def(Machine *m, uint32_t at, const char *name) {
  Diag *orig_diag = m->diag;
  Diag sub;
  const Value *v;
  diag_init(&sub);
  m->diag = &sub;
  m->fuel = EVAL_FUEL_STEPS;
  v = def_value(m, at);
  m->diag = orig_diag;
  if (v == NULL) {
    if (sub.set && sub.code != NULL && strcmp(sub.code, "OOM") == 0) {
      *orig_diag = sub;
      return NULL;
    }
    diag_fail(orig_diag, "REFUSE_CIRCUIT", name, "%s",
              sub.set && sub.msg[0] != '\0' ? sub.msg : "cannot evaluate closed definition");
    return NULL;
  }
  return v;
}

static int load_val_zero(Machine *m, CircuitField field, int val_is_flag, uint64_t *out) {
  uint32_t i;
  uint32_t at = m->def_count;
  const Value *v;
  uint64_t n = 0u;
  for (i = 0u; i < m->def_count; i++) {
    if (m->defs[i].name != NULL && strcmp(m->defs[i].name, "valZero") == 0)
      at = i;
  }
  if (at == m->def_count) {
    *out = 0u;
    return 1;
  }
  v = eval_closed_def(m, at, "valZero");
  if (v == NULL)
    return 0;
  if (!closed_numeral(m, v, &n))
    return diag_fail(m->diag, "REFUSE_CIRCUIT", "valZero", "valZero has no closed numeral value");
  if (val_is_flag && n > 1u)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", "valZero", "valZero Flag value is out of range");
  if (field == CIRCUIT_FIELD_BABYBEAR && n >= BABYBEAR_RANGE_LIMIT)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", "valZero", "valZero exceeds BabyBear range limit");
  *out = n;
  return 1;
}

/* Validates keyspaces and computes D1 bit widths (a_max, space_bits, k_bits). */
static int init_keyspaces(CircuitEmit *e) {
  const Machine *m = e->m;
  uint32_t s;
  uint32_t j;
  uint32_t a_max = 0u;
  uint32_t space_bits = 0u;
  for (s = 0u; s < m->space_count; s++) {
    const KeySpaceInfo *ks = &m->spaces[s];
    for (j = 0u; j < ks->arity; j++) {
      const Value *t = ks->arg_types[j];
      if (!val_is(t, OP_NAT) && !val_is(t, OP_FLAG) && !is_size_type(m, t))
        return diag_fail(e->m->diag, "REFUSE_CIRCUIT", ks->name, "keyspace argument is not Nat, Size or Flag");
    }
    if (ks->arity > a_max)
      a_max = ks->arity;
  }
  if (m->space_count > 1u) {
    uint32_t x = m->space_count - 1u;
    while (x > 0u) {
      space_bits++;
      x >>= 1u;
    }
  }
  if (a_max > e->max_key_bits / e->w_bits)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "key encoding width exceeds field limit %u", (unsigned)e->max_key_bits);
  if (space_bits > e->max_key_bits - e->w_bits * a_max)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "key encoding width exceeds field limit %u", (unsigned)e->max_key_bits);
  e->a_max = a_max;
  e->space_bits = space_bits;
  e->k_bits = space_bits + e->w_bits * a_max;
  return 1;
}

static const Decl *find_step_family_decl(const DeclList *decls, const char *family_name) {
  size_t i;
  for (i = 0u; i < decls->count; i++) {
    const Decl *d = &decls->items[i];
    if (d->kind == DECL_FAMILY && d->origin == ORIGIN_PROGRAM && d->footprint != NULL &&
        d->name != NULL && strcmp(d->name, family_name) == 0)
      return d;
  }
  return NULL;
}

static const CtorInfo *find_step_ctor(const Machine *m, const char *family_name) {
  uint32_t i;
  for (i = 0u; i < m->family_count; i++) {
    const FamilyInfo *f = &m->families[i];
    if (f->name != NULL && strcmp(f->name, family_name) == 0 && f->ctor_count == 1u)
      return &m->ctors[f->first_ctor];
  }
  return NULL;
}

/* Encodes a static footprint KeyPat into a D1 key integer field element. */
static int encode_keypat(CircuitEmit *e, const KeyPat *pat, const CtorInfo *ctor, const CVal *param_w, SymScalar *out) {
  Machine *m = e->m;
  uint32_t s_idx = m->space_count;
  uint32_t i;
  size_t j;
  uint32_t const_limbs[8];
  int has_const = 0;
  CVal dyn_w[4];
  uint32_t dyn_shift[4];
  uint32_t dyn_count = 0u;
  for (i = 0u; i < m->space_count; i++) {
    if (m->spaces[i].name != NULL && pat->space != NULL && strcmp(m->spaces[i].name, pat->space) == 0) {
      s_idx = i;
      break;
    }
  }
  if (s_idx == m->space_count || pat->arg_count != (size_t)m->spaces[s_idx].arity)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", e->cur_fn, "unknown keyspace or arity mismatch in footprint");
  memset(const_limbs, 0, sizeof const_limbs);
  if (s_idx > 0u) {
    limbs_add_u64_shl(const_limbs, (uint64_t)s_idx, e->w_bits * e->a_max);
    has_const = 1;
  }
  for (j = 0u; j < pat->arg_count; j++) {
    const PatArg *pa = &pat->args[j];
    uint32_t shift_words = e->a_max - 1u - (uint32_t)j;
    uint32_t bit_shift = e->w_bits * shift_words;
    const Value *arg_ty = m->spaces[s_idx].arg_types[j];
    switch (pa->kind) {
    case PAT_ARG_FIELD: {
      uint32_t p_idx = ctor->field_count;
      for (i = 0u; i < ctor->field_count; i++) {
        if (ctor->fields[i].name != NULL && pa->name != NULL && strcmp(ctor->fields[i].name, pa->name) == 0) {
          p_idx = i;
          break;
        }
      }
      if (p_idx == ctor->field_count)
        return diag_fail(m->diag, "REFUSE_CIRCUIT", e->cur_fn, "unknown footprint field '%s'", pa->name != NULL ? pa->name : "?");
      if (dyn_count >= 4u)
        return diag_fail(m->diag, "REFUSE_CIRCUIT", e->cur_fn, "key pattern has too many dynamic arguments");
      dyn_w[dyn_count] = param_w[p_idx];
      dyn_shift[dyn_count] = shift_words;
      dyn_count++;
      break;
    }
    case PAT_ARG_NAT: {
      uint64_t val = pa->nat;
      if (val_is(arg_ty, OP_FLAG) && val > 1u)
        return diag_fail(m->diag, "REFUSE_CIRCUIT", e->cur_fn, "key Flag argument is out of range");
      if (e->field == CIRCUIT_FIELD_BABYBEAR && val >= BABYBEAR_RANGE_LIMIT)
        return diag_fail(m->diag, "REFUSE_CIRCUIT", e->cur_fn, "key constant exceeds BabyBear range limit");
      if (val != 0u) {
        limbs_add_u64_shl(const_limbs, val, bit_shift);
        has_const = 1;
      }
      break;
    }
    case PAT_ARG_NAME: {
      uint32_t at = m->def_count;
      const Value *dv;
      uint64_t val = 0u;
      for (i = 0u; i < m->def_count; i++) {
        if (m->defs[i].name != NULL && pa->name != NULL && strcmp(m->defs[i].name, pa->name) == 0)
          at = i;
      }
      if (at == m->def_count)
        return diag_fail(m->diag, "REFUSE_CIRCUIT", e->cur_fn, "unknown footprint def '%s'", pa->name != NULL ? pa->name : "?");
      dv = eval_closed_def(m, at, pa->name);
      if (dv == NULL)
        return 0;
      if (!closed_numeral(m, dv, &val))
        return diag_fail(m->diag, "REFUSE_CIRCUIT", pa->name, "footprint def has no closed numeral value");
      if (val_is(arg_ty, OP_FLAG) && val > 1u)
        return diag_fail(m->diag, "REFUSE_CIRCUIT", pa->name, "key Flag argument is out of range");
      if (e->field == CIRCUIT_FIELD_BABYBEAR && val >= BABYBEAR_RANGE_LIMIT)
        return diag_fail(m->diag, "REFUSE_CIRCUIT", pa->name, "key constant exceeds BabyBear range limit");
      if (val != 0u) {
        limbs_add_u64_shl(const_limbs, val, bit_shift);
        has_const = 1;
      }
      break;
    }
    }
  }
  if (dyn_count == 0u) {
    if (!has_const) {
      *out = sym_const(0u);
      return 1;
    }
    if (const_limbs[2] == 0u && const_limbs[3] == 0u && const_limbs[4] == 0u &&
        const_limbs[5] == 0u && const_limbs[6] == 0u && const_limbs[7] == 0u) {
      uint64_t v64 = (uint64_t)const_limbs[0] | ((uint64_t)const_limbs[1] << 32u);
      *out = sym_const(v64);
      return 1;
    }
    {
      CVal kv;
      if (!emit_const_limbs(e, const_limbs, &kv))
        return 0;
      *out = sym_var(kv, 0);
      return 1;
    }
  }
  {
    int has_acc = 0;
    CVal acc = cval_make(CV_INPUT, 0u);
    if (has_const) {
      if (!emit_const_limbs(e, const_limbs, &acc))
        return 0;
      has_acc = 1;
    }
    for (i = 0u; i < dyn_count; i++) {
      CVal term;
      if (dyn_shift[i] == 0u) {
        term = dyn_w[i];
      } else {
        CVal mul_c;
        if (!get_pow2_mul(e, dyn_shift[i], &mul_c) || !emit_mul(e, dyn_w[i], mul_c, &term))
          return 0;
      }
      if (!has_acc) {
        acc = term;
        has_acc = 1;
      } else {
        if (!emit_add(e, acc, term, &acc))
          return 0;
      }
    }
    *out = sym_var(acc, 0);
    return 1;
  }
}

/* Right-spine Merkle fold over slots i = E - 1 down to 0 from emptyDigest(). */
static int eval_merkle_root(CircuitEmit *e, const IrFunc *store_leaf, const IrFunc *node_fn,
                            const IrFunc *empty_fn, const CVal *key_w, const SymScalar *vals,
                            const CVal *active_w, uint32_t entries, SymScalar *out) {
  SymScalar acc;
  uint32_t i;
  if (!eval_pure_func(e, empty_fn, NULL, 0u, &acc))
    return 0;
  for (i = entries; i > 0u; i--) {
    uint32_t idx = i - 1u;
    SymScalar leaf_args[2];
    SymScalar node_args[2];
    SymScalar leaf;
    SymScalar step;
    leaf_args[0] = sym_var(key_w[idx], 0);
    leaf_args[1] = vals[idx];
    if (!eval_pure_func(e, store_leaf, leaf_args, 2u, &leaf))
      return 0;
    node_args[0] = leaf;
    node_args[1] = acc;
    if (!eval_pure_func(e, node_fn, node_args, 2u, &step))
      return 0;
    if (!emit_mux(e, sym_var(active_w[idx], 1), step, acc, &acc))
      return 0;
  }
  *out = acc;
  return 1;
}

static uint32_t resolve_val(uint32_t inputs, uint32_t weights, CVal v) {
  switch (v.kind) {
  case CV_INPUT:
    return v.idx;
  case CV_WEIGHT:
    return inputs + v.idx;
  case CV_INST:
    return inputs + weights + v.idx;
  }
  return 0u;
}

static int write_word(FILE *out, uint32_t v, int first) {
  int n = first ? fprintf(out, "%u", (unsigned)v) : fprintf(out, " %u", (unsigned)v);
  return n > 0;
}

/* Reads one decimal number below 2^64 from the witness FILE. The separators
   are ' ' and '\n' only. Returns 1 with *GOT = 1 and the number, 1 with
   *GOT = 0 at the end of FILE, or 0 for a token that is not such a number. */
static int wit_token(FILE *f, uint64_t *out, int *got) {
  uint64_t v = 0u;
  int ch = fgetc(f);
  while (ch == ' ' || ch == '\n')
    ch = fgetc(f);
  *got = 0;
  if (ch == EOF)
    return 1;
  if (ch < '0' || ch > '9')
    return 0;
  while (ch >= '0' && ch <= '9') {
    uint64_t d = (uint64_t)(ch - '0');
    if (v > (UINT64_MAX - d) / 10u)
      return 0;
    v = v * 10u + d;
    ch = fgetc(f);
  }
  if (ch != ' ' && ch != '\n' && ch != EOF)
    return 0;
  *out = v;
  *got = 1;
  return 1;
}

static int wit_read(CircuitEmit *e, FILE *f, uint64_t *out, int *got) {
  int ok = wit_token(f, out, got);
  if (ferror(f))
    return diag_fail(e->m->diag, "IO", NULL, "cannot read '%s'", e->wit->path);
  return ok ? 1 : wit_refuse(e, "the witness file has a token that is not a number below 2^64");
}

static int wit_need(CircuitEmit *e, FILE *f, uint64_t *out) {
  int got = 0;
  if (!wit_read(e, f, out, &got))
    return 0;
  return got ? 1 : wit_refuse(e, "the witness file is short");
}

/* Reports 1 if V is a Flag value (0 or 1) or a word below 2^W_BITS. */
static int wit_in_range(const CircuitEmit *e, uint64_t v, int is_flag) {
  if (is_flag)
    return v <= 1u;
  if (e->w_bits >= 64u)
    return 1;
  return v < ((uint64_t)1u << e->w_bits);
}

/* Sets the primary weights from the witness FILE: `P p_0 .. p_{P-1}`, then
   `A`, then A rows `s a_0 .. val` in strict key order. A slot that is not
   active has key 0, value 0 and flag 0. */
static int wit_seed_file(CircuitEmit *e, FILE *f, const IrFunc *step_fn, size_t p_count, int val_is_flag,
                         uint32_t entries, const CVal *param_w, const CVal *key_w, const CVal *val_w,
                         const CVal *active_w) {
  const Machine *m = e->m;
  const FrField field = e->wit->field;
  Fr prev = fr_zero();
  uint64_t v = 0u;
  uint64_t active = 0u;
  size_t p;
  uint32_t i;
  uint32_t j;
  int got = 0;
  if (!wit_need(e, f, &v))
    return 0;
  if (v != (uint64_t)p_count)
    return wit_refuse(e, "the witness parameter count is not the step parameter count");
  for (p = 0u; p < p_count; p++) {
    if (!wit_need(e, f, &v))
      return 0;
    if (!wit_in_range(e, v, step_fn->params[p] == IR_SCALAR_FLAG))
      return wit_refuse(e, "a witness parameter is out of range");
    wit_set(e, param_w[p], fr_from_u64(field, v));
  }
  if (!wit_need(e, f, &active))
    return 0;
  if (active > (uint64_t)entries)
    return wit_refuse(e, "the witness has more entries than the entry bound");
  for (i = 0u; i < entries; i++) {
    const int is_active = (uint64_t)i < active;
    Fr key = fr_zero();
    Fr val = fr_zero();
    if (is_active) {
      const KeySpaceInfo *ks;
      uint64_t s = 0u;
      if (!wit_need(e, f, &s))
        return 0;
      if (s >= (uint64_t)m->space_count)
        return wit_refuse(e, "a witness keyspace index is out of range");
      ks = &m->spaces[s];
      limbs_add_u64_shl(key.limb, s, e->w_bits * e->a_max);
      for (j = 0u; j < ks->arity; j++) {
        if (!wit_need(e, f, &v))
          return 0;
        if (!wit_in_range(e, v, val_is(ks->arg_types[j], OP_FLAG)))
          return wit_refuse(e, "a witness key argument is out of range");
        limbs_add_u64_shl(key.limb, v, e->w_bits * (e->a_max - 1u - j));
      }
      if (!wit_need(e, f, &v))
        return 0;
      if (!wit_in_range(e, v, val_is_flag))
        return wit_refuse(e, "a witness value is out of range");
      val = fr_from_u64(field, v);
      if (i > 0u && fr_cmp(prev, key) >= 0)
        return wit_refuse(e, "the witness keys are not in strict order");
      prev = key;
    }
    wit_set(e, key_w[i], key);
    wit_set(e, val_w[i], val);
    wit_set(e, active_w[i], fr_from_u64(field, is_active ? 1u : 0u));
  }
  if (!wit_read(e, f, &v, &got))
    return 0;
  return got ? wit_refuse(e, "a token follows the witness entries") : 1;
}

static int wit_seed(CircuitEmit *e, const IrFunc *step_fn, size_t p_count, int val_is_flag, uint32_t entries,
                    const CVal *param_w, const CVal *key_w, const CVal *val_w, const CVal *active_w) {
  FILE *f = fopen(e->wit->path, "rb");
  int ok;
  if (f == NULL)
    return diag_fail(e->m->diag, "IO", NULL, "cannot read '%s'", e->wit->path);
  ok = wit_seed_file(e, f, step_fn, p_count, val_is_flag, entries, param_w, key_w, val_w, active_w);
  fclose(f);
  return ok;
}

/* Reports 1 if each input and each weight has a value. */
static int wit_complete(CircuitEmit *e) {
  const Witness *w = e->wit;
  uint32_t i;
  if (!w->in[0].set || !w->in[1].set)
    return wit_refuse(e, "a witness input is not set");
  for (i = 0u; i < e->weight_count; i++) {
    if (!w->w[i].set)
      return wit_refuse(e, "a witness weight is not set");
  }
  return 1;
}

static int write_elem(FILE *out, uint32_t elem_size, const Fr *v) {
  uint32_t j;
  for (j = 0u; j < elem_size; j++) {
    if (!write_word(out, v->limb[j], 0))
      return 0;
  }
  return 1;
}

/* Witness mode: writes the inputs block (`2 r r'`) and the witness block
   (`1 FIELD SIZE m`, the m weights, `2 r r'`) after the circuit block. */
static int write_witness(CircuitEmit *e, FILE *out) {
  const Witness *w = e->wit;
  uint32_t i;
  int ok = write_word(out, 2u, 0) &&
           write_elem(out, e->elem_size, &w->in[0].v) &&
           write_elem(out, e->elem_size, &w->in[1].v) &&
           write_word(out, 1u, 0) &&
           write_word(out, e->field_id, 0) &&
           write_word(out, e->elem_size, 0) &&
           write_word(out, e->weight_count, 0);
  for (i = 0u; ok && i < e->weight_count; i++)
    ok = write_elem(out, e->elem_size, &w->w[i].v);
  ok = ok && write_word(out, 2u, 0) &&
       write_elem(out, e->elem_size, &w->in[0].v) &&
       write_elem(out, e->elem_size, &w->in[1].v);
  return ok ? 1 : diag_fail(e->m->diag, "IO", NULL, "cannot write circuit");
}

/* Finalizes virtual IDs in one pass and writes the words line to OUT. */
static int write_circuit(CircuitEmit *e, FILE *out) {
  const uint32_t inputs = 2u;
  const uint32_t outputs = 2u;
  const uint32_t weights = e->weight_count;
  size_t k;
  uint32_t j;
  if (e->instr_count > (size_t)UINT32_MAX ||
      (uint64_t)inputs + (uint64_t)weights + (uint64_t)e->computed_count > (uint64_t)UINT32_MAX)
    return diag_fail(e->m->diag, "REFUSE_CIRCUIT", e->cur_fn, "circuit exceeds uint32 value limit");
  if (!write_word(out, 1u, 1) ||
      !write_word(out, e->field_id, 0) ||
      !write_word(out, e->elem_size, 0) ||
      !write_word(out, inputs, 0) ||
      !write_word(out, weights, 0) ||
      !write_word(out, outputs, 0) ||
      !write_word(out, (uint32_t)e->instr_count, 0))
    return diag_fail(e->m->diag, "IO", NULL, "cannot write circuit");
  for (k = 0u; k < e->instr_count; k++) {
    const CInstr *ins = &e->instrs[k];
    if (!write_word(out, ins->tag, 0))
      return diag_fail(e->m->diag, "IO", NULL, "cannot write circuit");
    switch (ins->tag) {
    case TAG_CONST:
      for (j = 0u; j < e->elem_size; j++) {
        if (!write_word(out, ins->limbs[j], 0))
          return diag_fail(e->m->diag, "IO", NULL, "cannot write circuit");
      }
      break;
    case TAG_ADD:
    case TAG_SUB:
    case TAG_MUL:
    case TAG_EQ:
      if (!write_word(out, resolve_val(inputs, weights, ins->a), 0) ||
          !write_word(out, resolve_val(inputs, weights, ins->b), 0))
        return diag_fail(e->m->diag, "IO", NULL, "cannot write circuit");
      break;
    case TAG_OUT:
      if (!write_word(out, ins->out_idx, 0) ||
          !write_word(out, resolve_val(inputs, weights, ins->a), 0))
        return diag_fail(e->m->diag, "IO", NULL, "cannot write circuit");
      break;
    default:
      return diag_fail(e->m->diag, "INTERNAL", e->cur_fn, "unknown circuit instruction tag");
    }
  }
  if (e->wit != NULL && !write_witness(e, out))
    return 0;
  if (fputc('\n', out) == EOF || fflush(out) != 0 || ferror(out))
    return diag_fail(e->m->diag, "IO", NULL, "cannot write circuit");
  return 1;
}

/* Finds a non-step lowered function NAME with ARITY parameters in PROG. */
static const IrFunc *find_merkle_func(const IrProgram *prog, const char *name, size_t arity) {
  size_t i;
  for (i = 0u; i < prog->func_count; i++) {
    const IrFunc *fn = &prog->funcs[i];
    if (!fn->step_mark && fn->name != NULL && strcmp(fn->name, name) == 0 && fn->param_count == arity)
      return fn;
  }
  return NULL;
}

/* Selects the lowered step entry for FAMILY (refusal rows 1 and 2). */
static const IrFunc *select_step_func(Machine *m, const IrProgram *prog, const char *family) {
  size_t i;
  size_t step_count = 0u;
  const IrFunc *only = NULL;
  const IrFunc *matched = NULL;
  for (i = 0u; i < prog->func_count; i++) {
    const IrFunc *fn = &prog->funcs[i];
    if (!fn->step_mark)
      continue;
    step_count++;
    only = fn;
    if (family != NULL && fn->name != NULL && strncmp(fn->name, "step_", 5u) == 0 && strcmp(fn->name + 5, family) == 0)
      matched = fn;
  }
  if (step_count == 0u) {
    diag_fail(m->diag, "REFUSE_CIRCUIT", NULL, "the program has no lowered step entry");
    return NULL;
  }
  if (family != NULL) {
    if (matched == NULL) {
      diag_fail(m->diag, "REFUSE_CIRCUIT", family, "unknown step family '%s'", family);
      return NULL;
    }
    return matched;
  }
  if (step_count > 1u) {
    diag_fail(m->diag, "REFUSE_CIRCUIT", NULL, "multiple step entries: pass --step FAMILY");
    return NULL;
  }
  return only;
}

/* Lowers the storeLeaf hook and maps any non-OOM lowering refusal to
   REFUSE_CIRCUIT row 4 (Q-S17-10 (a)). */
static int load_store_leaf(Machine *m, IrFunc *out) {
  Diag *orig_diag = m->diag;
  Diag sub;
  int found = 0;
  int ok;
  diag_init(&sub);
  m->diag = &sub;
  ok = lower_store_leaf(m, out, &found);
  m->diag = orig_diag;
  if (!ok) {
    if (sub.set && sub.code != NULL && strcmp(sub.code, "OOM") == 0) {
      *orig_diag = sub;
      return 0;
    }
    return diag_fail(orig_diag, "REFUSE_CIRCUIT", "storeLeaf", "%s",
                     sub.set && sub.msg[0] != '\0' ? sub.msg : "non-lowerable Merkle slot storeLeaf");
  }
  if (!found)
    return diag_fail(orig_diag, "REFUSE_CIRCUIT", "storeLeaf", "missing Merkle slot storeLeaf");
  if (out->param_count != 2u)
    return diag_fail(orig_diag, "REFUSE_CIRCUIT", "storeLeaf", "non-lowerable Merkle slot storeLeaf");
  return 1;
}

int circuit_emit_program(Machine *m, const DeclList *decls, const IrProgram *prog, const CircuitOpts *opts, FILE *out) {
  const IrFunc *step_fn;
  const IrFunc *node_fn;
  const IrFunc *empty_fn;
  IrFunc store_leaf;
  const char *family_name;
  const Decl *fam_decl;
  const CtorInfo *fam_ctor;
  CircuitEmit emit;
  int val_is_flag;
  uint64_t val_zero = 0u;
  uint32_t entries;
  size_t p_count;
  uint32_t r_count;
  uint32_t w_count;
  Witness wit;
  CVal *param_w;
  CVal *read_w;
  CVal *write_w;
  CVal *key_w;
  CVal *val_w;
  CVal *active_w;
  SymScalar *pre_vals;
  SymScalar *post_vals;
  SymScalar *step_reads;
  SymState step_st;
  int *w_cached;
  SymScalar *w_hits;
  SymScalar r_calc;
  SymScalar r_post_calc;
  CVal out0;
  CVal out1;
  CVal one;
  CVal zero;
  size_t p;
  size_t ev_i;
  uint32_t i;
  uint32_t j;

  if (opts->entries < 1u || opts->entries > CIRCUIT_ENTRY_BOUND_MAX)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", NULL, "entry bound must be in 1..64");
  entries = opts->entries;

  step_fn = select_step_func(m, prog, opts->step_family);
  if (step_fn == NULL)
    return 0;
  node_fn = find_merkle_func(prog, "nodeDigest", 2u);
  if (node_fn == NULL)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", "nodeDigest", "missing or non-lowerable Merkle slot nodeDigest");
  empty_fn = find_merkle_func(prog, "emptyDigest", 0u);
  if (empty_fn == NULL)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", "emptyDigest", "missing or non-lowerable Merkle slot emptyDigest");
  memset(&store_leaf, 0, sizeof store_leaf);
  if (!load_store_leaf(m, &store_leaf))
    return 0;

  if (step_fn->name == NULL || strncmp(step_fn->name, "step_", 5u) != 0)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", step_fn->name, "invalid step entry name");
  family_name = step_fn->name + 5;
  fam_decl = find_step_family_decl(decls, family_name);
  fam_ctor = find_step_ctor(m, family_name);
  if (fam_decl == NULL || fam_ctor == NULL || step_fn->read_words > step_fn->buffer_words)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", step_fn->name, "missing footprint metadata for step family");

  p_count = step_fn->param_count;
  r_count = step_fn->read_words;
  w_count = step_fn->buffer_words - step_fn->read_words;
  if ((size_t)fam_ctor->field_count != p_count ||
      p_count > (size_t)step_fn->local_count ||
      fam_decl->footprint->read_count != (size_t)r_count ||
      fam_decl->footprint->write_count != (size_t)w_count)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", step_fn->name, "step signature disagrees with footprint");

  memset(&emit, 0, sizeof emit);
  if (opts->witness_path != NULL) {
    memset(&wit, 0, sizeof wit);
    wit.field = wit_field(opts->field);
    wit.path = opts->witness_path;
    emit.wit = &wit;
  }
  emit.m = m;
  emit.cur_fn = step_fn->name;
  emit.field = opts->field;
  switch (opts->field) {
  case CIRCUIT_FIELD_BN254:
    emit.field_id = 2u;
    emit.elem_size = 8u;
    emit.w_bits = 64u;
    emit.max_key_bits = CIRCUIT_KEY_BITS_MAX_BN254;
    emit.modulus = BN254_R;
    break;
  case CIRCUIT_FIELD_BABYBEAR:
    emit.field_id = 1u;
    emit.elem_size = 1u;
    emit.w_bits = 29u;
    emit.max_key_bits = CIRCUIT_KEY_BITS_MAX_BB;
    emit.modulus = BABYBEAR_P;
    break;
  }

  val_is_flag = store_leaf.params[1] == IR_SCALAR_FLAG;
  if (!init_keyspaces(&emit))
    return 0;
  if (!load_val_zero(m, opts->field, val_is_flag, &val_zero))
    return 0;

  /* Static scan of step and Merkle IR for always-refused constructs. */
  emit.cur_fn = step_fn->name;
  if (!scan_block_unsupported(&emit, &step_fn->body, 0u))
    return 0;
  emit.cur_fn = store_leaf.name;
  if (!scan_block_unsupported(&emit, &store_leaf.body, 0u))
    return 0;
  emit.cur_fn = node_fn->name;
  if (!scan_block_unsupported(&emit, &node_fn->body, 0u))
    return 0;
  emit.cur_fn = empty_fn->name;
  if (!scan_block_unsupported(&emit, &empty_fn->body, 0u))
    return 0;
  emit.cur_fn = step_fn->name;

  param_w = arena_alloc(m->arena, (p_count + 1u) * sizeof *param_w);
  read_w = arena_alloc(m->arena, ((size_t)r_count + 1u) * sizeof *read_w);
  write_w = arena_alloc(m->arena, ((size_t)w_count + 1u) * sizeof *write_w);
  key_w = arena_alloc(m->arena, (size_t)entries * sizeof *key_w);
  val_w = arena_alloc(m->arena, (size_t)entries * sizeof *val_w);
  active_w = arena_alloc(m->arena, (size_t)entries * sizeof *active_w);
  pre_vals = arena_alloc(m->arena, (size_t)entries * sizeof *pre_vals);
  post_vals = arena_alloc(m->arena, (size_t)entries * sizeof *post_vals);
  step_reads = arena_alloc(m->arena, ((size_t)r_count + 1u) * sizeof *step_reads);
  w_cached = arena_alloc(m->arena, ((size_t)w_count + 1u) * sizeof *w_cached);
  w_hits = arena_alloc(m->arena, ((size_t)w_count * (size_t)entries + 1u) * sizeof *w_hits);
  if (param_w == NULL || read_w == NULL || write_w == NULL || key_w == NULL ||
      val_w == NULL || active_w == NULL || pre_vals == NULL || post_vals == NULL ||
      step_reads == NULL || w_cached == NULL || w_hits == NULL)
    return circuit_oom(&emit);

  /* Weight order section 4 items 1..4:
     1. Step parameters p_0 .. p_{P-1}.
     2. Step buffer read words r_0 .. r_{R-1}.
     3. Step buffer write words w_0 .. w_{W-1}.
     4. Canonical store slots i = 0 .. E-1: key_i, val_i, active_i. */
  for (p = 0u; p < p_count; p++) {
    if (!alloc_weight(&emit, &param_w[p]))
      return 0;
  }
  for (j = 0u; j < r_count; j++) {
    if (!alloc_weight(&emit, &read_w[j]))
      return 0;
  }
  for (j = 0u; j < w_count; j++) {
    if (!alloc_weight(&emit, &write_w[j]))
      return 0;
  }
  for (i = 0u; i < entries; i++) {
    if (!alloc_weight(&emit, &key_w[i]) ||
        !alloc_weight(&emit, &val_w[i]) ||
        !alloc_weight(&emit, &active_w[i]))
      return 0;
  }

  if (emit.wit != NULL &&
      !wit_seed(&emit, step_fn, p_count, val_is_flag, entries, param_w, key_w, val_w, active_w))
    return 0;

  /* 5(a): Parameter and store entry range checks and inactive zeroing. */
  for (p = 0u; p < p_count; p++) {
    if (step_fn->params[p] == IR_SCALAR_FLAG) {
      if (!emit_bool_val(&emit, param_w[p]))
        return 0;
    } else {
      if (!emit_range_val(&emit, param_w[p], emit.w_bits))
        return 0;
    }
  }
  for (i = 0u; i < entries; i++) {
    CVal na;
    CVal pk;
    CVal pv;
    if (!emit_bool_val(&emit, active_w[i]) ||
        !emit_range_val(&emit, key_w[i], emit.k_bits))
      return 0;
    if (val_is_flag) {
      if (!emit_bool_val(&emit, val_w[i]))
        return 0;
    } else {
      if (!emit_range_val(&emit, val_w[i], emit.w_bits))
        return 0;
    }
    if (!get_c_one(&emit, &one) || !get_c_zero(&emit, &zero) ||
        !emit_sub(&emit, one, active_w[i], &na) ||
        !emit_mul(&emit, na, key_w[i], &pk) || !emit_eq(&emit, pk, zero) ||
        !emit_mul(&emit, na, val_w[i], &pv) || !emit_eq(&emit, pv, zero))
      return 0;
  }

  /* 5(b): Active prefix and strict canonical key order for i = 0 .. E-2. */
  for (i = 0u; i + 1u < entries; i++) {
    CVal na;
    CVal pref;
    CVal diff;
    CVal d;
    CVal masked;
    if (!get_c_one(&emit, &one) || !get_c_zero(&emit, &zero) ||
        !emit_sub(&emit, one, active_w[i], &na) ||
        !emit_mul(&emit, active_w[i + 1u], na, &pref) || !emit_eq(&emit, pref, zero))
      return 0;
    if (!emit_sub(&emit, key_w[i + 1u], key_w[i], &diff) ||
        !emit_sub(&emit, diff, one, &d) ||
        !emit_mul(&emit, active_w[i + 1u], d, &masked) ||
        !emit_range_val(&emit, masked, emit.k_bits))
      return 0;
  }

  /* 5(c): Read key-match inv hints (R * E) and read value ties. */
  for (j = 0u; j < r_count; j++) {
    SymScalar kr;
    CVal krv;
    SymScalar acc = sym_const(val_zero);
    CVal accv;
    if (!encode_keypat(&emit, &fam_decl->footprint->reads[j], fam_ctor, param_w, &kr) ||
        !sym_materialize(&emit, kr, &krv))
      return 0;
    for (i = 0u; i < entries; i++) {
      CVal diff;
      SymScalar eq_k;
      CVal eqv;
      CVal hitv;
      if (!emit_sub(&emit, key_w[i], krv, &diff) ||
          !emit_is_zero(&emit, sym_var(diff, 0), &eq_k) ||
          !sym_materialize(&emit, eq_k, &eqv) ||
          !emit_mul(&emit, active_w[i], eqv, &hitv) ||
          !emit_mux(&emit, sym_var(hitv, 1), sym_var(val_w[i], val_is_flag), acc, &acc))
        return 0;
    }
    if (!sym_materialize(&emit, acc, &accv) || !emit_eq(&emit, read_w[j], accv))
      return 0;
  }

  /* 5(d): Step body symbolic evaluation, ret_val == 1, and write word ties. */
  memset(&step_st, 0, sizeof step_st);
  if (step_fn->local_count > 0u) {
    step_st.locals = arena_alloc(m->arena, (size_t)step_fn->local_count * sizeof *step_st.locals);
    if (step_st.locals == NULL)
      return circuit_oom(&emit);
  }
  for (p = 0u; p < p_count; p++)
    step_st.locals[p] = sym_val_scalar(sym_var(param_w[p], step_fn->params[p] == IR_SCALAR_FLAG));
  for (j = 0u; j < r_count; j++)
    step_reads[j] = sym_var(read_w[j], val_is_flag);
  step_st.reads = step_reads;
  if (w_count > 0u) {
    step_st.writes = arena_alloc(m->arena, (size_t)w_count * sizeof *step_st.writes);
    step_st.write_seen = arena_alloc(m->arena, (size_t)w_count * sizeof *step_st.write_seen);
    if (step_st.writes == NULL || step_st.write_seen == NULL)
      return circuit_oom(&emit);
    for (j = 0u; j < w_count; j++) {
      step_st.writes[j] = sym_const(0u);
      step_st.write_seen[j] = 0;
    }
  }
  step_st.alive = sym_const(1u);
  step_st.path_cond = sym_const(1u);
  step_st.ret_val = sym_const(0u);

  if (!eval_block(&emit, step_fn, &step_fn->body, &step_st, 0u))
    return 0;
  {
    CVal retv;
    if (!sym_materialize(&emit, step_st.ret_val, &retv) ||
        !get_c_one(&emit, &one) || !emit_eq(&emit, retv, one))
      return 0;
  }
  for (j = 0u; j < w_count; j++) {
    CVal wv;
    if (step_st.write_seen[j]) {
      if (!sym_materialize(&emit, step_st.writes[j], &wv) || !emit_eq(&emit, write_w[j], wv))
        return 0;
    } else {
      if (!get_c_zero(&emit, &zero) || !emit_eq(&emit, write_w[j], zero))
        return 0;
    }
  }

  /* 5(e): Write key-match inv hints (W_used * E) and post-store values. */
  for (i = 0u; i < entries; i++) {
    pre_vals[i] = sym_var(val_w[i], val_is_flag);
    post_vals[i] = sym_var(val_w[i], val_is_flag);
  }
  for (ev_i = 0u; ev_i < emit.write_event_count; ev_i++) {
    WriteEvent ev = emit.write_events[ev_i];
    uint32_t ws = ev.w_slot;
    if (!w_cached[ws]) {
      SymScalar kw;
      CVal kwv;
      CVal sum_hit = cval_make(CV_INPUT, 0u);
      if (!encode_keypat(&emit, &fam_decl->footprint->writes[ws], fam_ctor, param_w, &kw) ||
          !sym_materialize(&emit, kw, &kwv))
        return 0;
      for (i = 0u; i < entries; i++) {
        CVal diff;
        SymScalar eq_k;
        CVal eqv;
        CVal hitv;
        if (!emit_sub(&emit, key_w[i], kwv, &diff) ||
            !emit_is_zero(&emit, sym_var(diff, 0), &eq_k) ||
            !sym_materialize(&emit, eq_k, &eqv) ||
            !emit_mul(&emit, active_w[i], eqv, &hitv))
          return 0;
        w_hits[(size_t)ws * (size_t)entries + (size_t)i] = sym_var(hitv, 1);
        if (i == 0u) {
          sum_hit = hitv;
        } else {
          if (!emit_add(&emit, sum_hit, hitv, &sum_hit))
            return 0;
        }
      }
      if (!get_c_one(&emit, &one) || !emit_eq(&emit, sum_hit, one))
        return 0;
      w_cached[ws] = 1;
    }
    for (i = 0u; i < entries; i++) {
      SymScalar cond;
      if (!emit_mul_scalar(&emit, ev.alive, w_hits[(size_t)ws * (size_t)entries + (size_t)i], &cond) ||
          !emit_mux(&emit, cond, ev.val, post_vals[i], &post_vals[i]))
        return 0;
    }
  }

  /* 5(f): Pre-store and post-store right-spine Merkle folds and root eqs. */
  if (!eval_merkle_root(&emit, &store_leaf, node_fn, empty_fn, key_w, pre_vals, active_w, entries, &r_calc) ||
      !eval_merkle_root(&emit, &store_leaf, node_fn, empty_fn, key_w, post_vals, active_w, entries, &r_post_calc))
    return 0;
  {
    CVal rv0;
    CVal rv1;
    if (!sym_materialize(&emit, r_calc, &rv0) ||
        !sym_materialize(&emit, r_post_calc, &rv1) ||
        !emit_out(&emit, 0u, rv0, &out0) ||
        !emit_out(&emit, 1u, rv1, &out1) ||
        !emit_eq(&emit, out0, cval_make(CV_INPUT, 0u)) ||
        !emit_eq(&emit, out1, cval_make(CV_INPUT, 1u)))
      return 0;
  }

  if (emit.wit != NULL && !wit_complete(&emit))
    return 0;
  return write_circuit(&emit, out);
}

/* Finds a program DECL_DEF named NAME in DECLS. */
static const Decl *find_program_def(const DeclList *decls, const char *name) {
  size_t i;
  if (decls == NULL || name == NULL)
    return NULL;
  for (i = 0u; i < decls->count; i++) {
    const Decl *d = &decls->items[i];
    if (d->kind == DECL_DEF && d->origin == ORIGIN_PROGRAM &&
        d->name != NULL && strcmp(d->name, name) == 0)
      return d;
  }
  return NULL;
}

/* Finds a program DefInfo named NAME in M. */
static const DefInfo *find_program_core_def(const Machine *m, const char *name) {
  uint32_t i;
  if (m == NULL || name == NULL)
    return NULL;
  for (i = 0u; i < m->def_count; i++) {
    const DefInfo *d = &m->defs[i];
    if (d->origin == ORIGIN_PROGRAM && d->name != NULL && strcmp(d->name, name) == 0)
      return d;
  }
  return NULL;
}

/* Matches BODY against a 5-argument call `compose a b c d e` in the AST. */
static int match_compose_ast(const Term *body, const Term *args[5]) {
  const Term *cur = body;
  int i;
  for (i = 4; i >= 0; i--) {
    if (cur == NULL || cur->kind != TERM_APP)
      return 0;
    args[i] = cur->right;
    cur = cur->left;
  }
  return cur != NULL && cur->kind == TERM_VAR && cur->name != NULL &&
         strcmp(cur->name, "compose") == 0;
}

/* Matches BODY against a 5-argument call to the kernel def `compose` in Core. */
static int match_compose_core(const Machine *m, const Core *body, const Core *args[5]) {
  const Core *cur = body;
  const DefInfo *head;
  int i;
  for (i = 4; i >= 0; i--) {
    if (cur == NULL || cur->kind != CORE_APP)
      return 0;
    args[i] = cur->b;
    cur = cur->a;
  }
  if (cur == NULL || cur->kind != CORE_GLOBAL || cur->index >= m->def_count)
    return 0;
  head = &m->defs[cur->index];
  return head->origin != ORIGIN_PROGRAM && head->name != NULL &&
         strcmp(head->name, "compose") == 0;
}

/* Evaluates a closed core term, mapping any non-OOM failure to REFUSE_CIRCUIT. */
static const Value *eval_closed_core(Machine *m, const Core *core, const char *name) {
  Diag *orig_diag = m->diag;
  Diag sub;
  const Value *v;
  diag_init(&sub);
  m->diag = &sub;
  m->fuel = EVAL_FUEL_STEPS;
  v = eval_core(m, NULL, core);
  m->diag = orig_diag;
  if (v == NULL) {
    if (sub.set && sub.code != NULL && strcmp(sub.code, "OOM") == 0) {
      *orig_diag = sub;
      return NULL;
    }
    diag_fail(orig_diag, "REFUSE_CIRCUIT", name, "%s",
              sub.set && sub.msg[0] != '\0' ? sub.msg : "cannot evaluate compose root");
    return NULL;
  }
  return v;
}

/* Writes a name as its byte length word followed by one word per byte. */
static int write_name(FILE *out, const char *s) {
  size_t len = strlen(s);
  size_t i;
  if (len > (size_t)UINT32_MAX || !write_word(out, (uint32_t)len, 0))
    return 0;
  for (i = 0u; i < len; i++) {
    if (!write_word(out, (uint32_t)(unsigned char)s[i], 0))
      return 0;
  }
  return 1;
}

int circuit_emit_compose(Machine *m, const DeclList *decls, const CircuitOpts *opts, FILE *out) {
  const char *def_name;
  const Decl *decl;
  const DefInfo *core_def;
  const Term *ast_args[5];
  const Core *core_args[5];
  const char *v_name;
  const char *w_name;
  uint32_t field_id = 2u;
  uint32_t elem_size = 8u;
  FrField fr_field = FR_BN254;
  Fr roots[3];
  uint32_t i;

  if (opts == NULL || opts->compose_def == NULL)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", NULL, "compose needs a definition name");
  def_name = opts->compose_def;
  decl = find_program_def(decls, def_name);
  core_def = find_program_core_def(m, def_name);
  if (decl == NULL || core_def == NULL)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", def_name, "unknown program definition '%s'", def_name);
  if (!match_compose_ast(decl->body, ast_args))
    return diag_fail(m->diag, "REFUSE_CIRCUIT", def_name, "definition body is not a 5-argument compose call");
  if (!match_compose_core(m, core_def->body, core_args))
    return diag_fail(m->diag, "REFUSE_CIRCUIT", def_name, "definition body is not a kernel compose call");
  if (ast_args[3] == NULL || ast_args[3]->kind != TERM_VAR ||
      find_program_def(decls, ast_args[3]->name) == NULL)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", def_name, "compose argument 4 must name a program definition");
  if (ast_args[4] == NULL || ast_args[4]->kind != TERM_VAR ||
      find_program_def(decls, ast_args[4]->name) == NULL)
    return diag_fail(m->diag, "REFUSE_CIRCUIT", def_name, "compose argument 5 must name a program definition");
  v_name = ast_args[3]->name;
  w_name = ast_args[4]->name;

  switch (opts->field) {
  case CIRCUIT_FIELD_BN254:
    field_id = 2u;
    elem_size = 8u;
    fr_field = FR_BN254;
    break;
  case CIRCUIT_FIELD_BABYBEAR:
    field_id = 1u;
    elem_size = 1u;
    fr_field = FR_BABYBEAR;
    break;
  }

  for (i = 0u; i < 3u; i++) {
    const Value *rv = eval_closed_core(m, core_args[i], def_name);
    uint64_t val = 0u;
    uint32_t limbs[2];
    if (rv == NULL)
      return 0;
    if (!closed_numeral(m, rv, &val))
      return diag_fail(m->diag, "REFUSE_CIRCUIT", def_name, "compose root %u is not a closed numeral", (unsigned)(i + 1u));
    limbs[0] = (uint32_t)(val & 0xffffffffu);
    limbs[1] = (uint32_t)(val >> 32u);
    if (!fr_from_limbs(fr_field, limbs, 2u, &roots[i]))
      return diag_fail(m->diag, "REFUSE_CIRCUIT", def_name, "compose root %u is not below the field modulus", (unsigned)(i + 1u));
  }

  if (!write_word(out, 4u, 1) ||
      !write_word(out, field_id, 0) ||
      !write_word(out, elem_size, 0) ||
      !write_word(out, 2u, 0) ||
      !write_name(out, v_name) ||
      !write_elem(out, elem_size, &roots[0]) ||
      !write_elem(out, elem_size, &roots[1]) ||
      !write_name(out, w_name) ||
      !write_elem(out, elem_size, &roots[1]) ||
      !write_elem(out, elem_size, &roots[2]) ||
      !write_word(out, 2u, 0) ||
      !write_elem(out, elem_size, &roots[0]) ||
      !write_elem(out, elem_size, &roots[2]) ||
      !write_word(out, 1u, 0) ||
      !write_word(out, 1u, 0) ||
      !write_word(out, 2u, 0) ||
      !write_word(out, 2u, 0) ||
      !write_word(out, 1u, 0) ||
      !write_word(out, 1u, 0) ||
      !write_name(out, "rootInj") ||
      fputc('\n', out) == EOF || fflush(out) != 0 || ferror(out))
    return diag_fail(m->diag, "IO", NULL, "cannot write circuit");
  return 1;
}
