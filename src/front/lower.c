/* The lowering from checked values to the first-order IR. SHARED by the tcc
   kits.

   Each entry is evaluated on variables for its parameters. The normal form
   is the residual program, and this file writes it as IR statements. Each
   value becomes an Operand: one word (see src/ir.h). An eliminator on a heap
   value loads the tag and the fields of the block. A fold over a list or a
   linear family walks the spine into a reversed chain, then folds the chain
   from its last node. The chain is a list: a block [1, word, rest]. */
#include "front/lower.h"

#include <string.h>

#include "front/check.h"
#include "front/json.h"

#define IR_PRINT_DEPTH_MAX 4000u

/* A value at run time: its word, a constant or a local. */
typedef struct {
  const IrExpr *w;
} Operand;

/* The local of a result. */
typedef struct {
  uint32_t w;
} Slot;

typedef struct Buf Buf;

/* The operand of a value lowered earlier: one lowering per Value pointer
   (flag 51). A block finds the entries of its own memo and of the blocks it
   is placed in (flag 52), so a local set in a sibling arm is never read. */
typedef struct {
  const Value *key;
  Operand op;
} Memo;

struct Buf {
  const IrStmt **items;
  size_t count;
  size_t cap;
  const Buf *parent; /* the block this one is placed in, or NULL */
  Memo *memo;        /* open addressing on the Value pointer */
  size_t memo_count;
  size_t memo_cap; /* 0 or a power of two */
};

typedef struct {
  Machine *m;
  uint32_t local_count;
  Operand *levels; /* the operand of each de Bruijn level */
  uint32_t level_count;
  uint32_t level_cap;
  int size_word; /* 1 in a step entry: a Size value is one word that the code does not open (Q-S9-11 (a)) */
  int key_word;  /* 1 in lower_store_leaf: a Key value is one word that the code does not open (Q-S17-10 (a)) */
} Low;

static int oom(Low *l) {
  return diag_fail(l->m->diag, "OOM", l->m->def, "out of memory");
}

static int internal(Low *l, const char *what) {
  return diag_fail(l->m->diag, "INTERNAL", l->m->def, "the lowering found %s", what);
}

/* An operation that the Wasm host does not lower (S3). */
static int refuse(Low *l, const char *what) {
  return diag_fail(l->m->diag, "REFUSE_LOWER", l->m->def, "the Wasm host does not lower %s", what);
}

static IrExpr *expr_alloc(Low *l, IrExprKind kind) {
  IrExpr *e = arena_alloc(l->m->arena, sizeof *e);
  if (e == NULL)
    oom(l);
  else
    e->kind = kind;
  return e;
}

static const IrExpr *ex_const(Low *l, uint64_t value) {
  IrExpr *e = expr_alloc(l, IR_EXPR_CONST);
  if (e != NULL)
    e->value = value;
  return e;
}

static const IrExpr *ex_local(Low *l, uint32_t local) {
  IrExpr *e = expr_alloc(l, IR_EXPR_LOCAL);
  if (e != NULL)
    e->local = local;
  return e;
}

static const IrExpr *ex_bin(Low *l, IrOp op, const IrExpr *a, const IrExpr *b) {
  IrExpr *e = a == NULL || b == NULL ? NULL : expr_alloc(l, IR_EXPR_BINARY);
  if (e == NULL)
    return NULL;
  e->op = op;
  e->left = a;
  e->right = b;
  return e;
}

/* Word WORD of the block at ADDR. */
static const IrExpr *ex_load(Low *l, const IrExpr *base, uint32_t word) {
  IrExpr *e = base == NULL ? NULL : expr_alloc(l, IR_EXPR_LOAD);
  if (e == NULL)
    return NULL;
  e->left = base;
  e->field = word;
  return e;
}

/* Word WORD of the step buffer (S9 u2). */
static const IrExpr *ex_buffer(Low *l, uint32_t word) {
  IrExpr *e = expr_alloc(l, IR_EXPR_BUFFER);
  if (e != NULL)
    e->field = word;
  return e;
}

static int is_const(const IrExpr *e, uint64_t value) {
  return e != NULL && e->kind == IR_EXPR_CONST && e->value == value;
}

static Operand operand(const IrExpr *w) {
  Operand o;
  o.w = w;
  return o;
}

static int give(Low *l, Operand *out, uint64_t w) {
  *out = operand(ex_const(l, w));
  return out->w != NULL;
}

static uint32_t local_new(Low *l) {
  return l->local_count++;
}

static Slot slot_new(Low *l) {
  Slot s;
  s.w = local_new(l);
  return s;
}

static Operand slot_get(Low *l, Slot s) {
  return operand(ex_local(l, s.w));
}

/* A new block, placed in PARENT (NULL for the body of an entry). */
static Buf buf_under(const Buf *parent) {
  Buf b;
  memset(&b, 0, sizeof b);
  b.parent = parent;
  return b;
}

/* The slot of KEY in MEMO (CAP entries): its entry, or the free slot
   where it goes. */
static size_t memo_slot(const Memo *memo, size_t cap, const Value *key) {
  size_t i = (((size_t)(uintptr_t)key) >> 4) * 2654435761u & (cap - 1u);
  while (memo[i].key != NULL && memo[i].key != key)
    i = (i + 1u) & (cap - 1u);
  return i;
}

/* 1 and OUT when V was lowered into B or into a block B is placed in. */
static int memo_find(const Buf *b, const Value *v, Operand *out) {
  size_t i;
  for (; b != NULL; b = b->parent) {
    if (b->memo_cap == 0)
      continue;
    i = memo_slot(b->memo, b->memo_cap, v);
    if (b->memo[i].key == v) {
      *out = b->memo[i].op;
      return 1;
    }
  }
  return 0;
}

static int memo_grow(Low *l, Buf *b) {
  size_t cap = b->memo_cap == 0 ? 16u : b->memo_cap * 2u;
  Memo *grown = arena_alloc(l->m->arena, cap * sizeof *grown);
  size_t i;
  if (grown == NULL)
    return oom(l);
  memset(grown, 0, cap * sizeof *grown);
  for (i = 0; i < b->memo_cap; i++)
    if (b->memo[i].key != NULL)
      grown[memo_slot(grown, cap, b->memo[i].key)] = b->memo[i];
  b->memo = grown;
  b->memo_cap = cap;
  return 1;
}

/* Records V as O in the memo of B. The table stays at most half full. */
static int memo_put(Low *l, Buf *b, const Value *v, Operand o) {
  size_t i;
  if (2u * (b->memo_count + 1u) > b->memo_cap && !memo_grow(l, b))
    return 0;
  i = memo_slot(b->memo, b->memo_cap, v);
  if (b->memo[i].key == NULL)
    b->memo_count++;
  b->memo[i].key = v;
  b->memo[i].op = o;
  return 1;
}

/* A value with a lowering worth one memo entry: an operation or a stuck
   operation (flag 54). A number, a type, a variable and a closure are
   constants, a level or a diagnostic. */
static int memo_kind(const Value *v) {
  return v->kind == VAL_OP || v->kind == VAL_STUCK;
}

static int buf_grow(Low *l, Buf *b) {
  size_t cap = b->cap == 0 ? 8u : b->cap * 2u;
  const IrStmt **grown = arena_alloc(l->m->arena, cap * sizeof *grown);
  size_t i;
  if (grown == NULL)
    return oom(l);
  for (i = 0; i < b->count; i++)
    grown[i] = b->items[i];
  b->items = grown;
  b->cap = cap;
  return 1;
}

static int emit(Low *l, Buf *b, const IrStmt *s) {
  if (s == NULL || (b->count == b->cap && !buf_grow(l, b)))
    return 0;
  b->items[b->count++] = s;
  return 1;
}

static int splice(Low *l, Buf *b, const Buf *in) {
  size_t i;
  for (i = 0; i < in->count; i++)
    if (!emit(l, b, in->items[i]))
      return 0;
  return 1;
}

static IrBlock block_of(const Buf *b) {
  IrBlock out;
  out.items = b->items;
  out.count = b->count;
  return out;
}

static IrStmt *stmt_new(Low *l, IrStmtKind kind) {
  IrStmt *s = arena_alloc(l->m->arena, sizeof *s);
  if (s == NULL)
    oom(l);
  else
    s->kind = kind;
  return s;
}

/* A statement that reads the expression E. */
static IrStmt *stmt_expr(Low *l, IrStmtKind kind, const IrExpr *e) {
  IrStmt *s = e == NULL ? NULL : stmt_new(l, kind);
  if (s != NULL)
    s->expr = e;
  return s;
}

/* Buffer word WORD := E (S9 u2). */
static IrStmt *stmt_store(Low *l, uint32_t word, const IrExpr *e) {
  IrStmt *s = stmt_expr(l, IR_STMT_STORE, e);
  if (s != NULL)
    s->word = word;
  return s;
}

static int set(Low *l, Buf *b, uint32_t local, const IrExpr *e) {
  IrStmt *s = stmt_expr(l, IR_STMT_SET, e);
  if (s != NULL)
    s->local = local;
  return emit(l, b, s);
}

/* DST := SRC. */
static int store(Low *l, Buf *b, Slot dst, Operand src) {
  return src.w != NULL && set(l, b, dst.w, src.w);
}

/* E as a constant or a local. */
static const IrExpr *atom(Low *l, Buf *b, const IrExpr *e) {
  uint32_t t;
  if (e == NULL || e->kind == IR_EXPR_CONST || e->kind == IR_EXPR_LOCAL)
    return e;
  t = local_new(l);
  return set(l, b, t, e) ? ex_local(l, t) : NULL;
}

static int st_if(Low *l, Buf *b, const IrExpr *c, const Buf *yes, const Buf *no) {
  IrStmt *s = stmt_expr(l, IR_STMT_IF, c);
  if (s == NULL)
    return 0;
  s->body = block_of(yes);
  s->otherwise = block_of(no);
  return emit(l, b, s);
}

/* IF F {YES} ELSE {NO}. A constant F keeps one block. */
static int if_flag(Low *l, Buf *b, const IrExpr *f, const Buf *yes, const Buf *no) {
  if (f == NULL)
    return 0;
  if (is_const(f, 0) || is_const(f, 1))
    return splice(l, b, is_const(f, 1) ? yes : no);
  return st_if(l, b, f, yes, no);
}

static int st_switch(Low *l, Buf *b, const IrExpr *e, const IrBlock *arms, size_t n) {
  IrStmt *s = stmt_expr(l, IR_STMT_SWITCH, e);
  if (s == NULL)
    return 0;
  s->arms = arms;
  s->arm_count = n;
  return emit(l, b, s);
}

/* REPEAT COUNT {BODY}, with a new counter local. */
static int st_repeat(Low *l, Buf *b, const IrExpr *count, const Buf *body) {
  IrStmt *s = stmt_expr(l, IR_STMT_REPEAT, count);
  if (s == NULL)
    return 0;
  s->counter = local_new(l);
  s->body = block_of(body);
  return emit(l, b, s);
}

/* WHILE COUNT, LOCAL {BODY}, with a new counter local. */
static int st_while(Low *l, Buf *b, const IrExpr *count, uint32_t local, const Buf *body) {
  IrStmt *s = stmt_expr(l, IR_STMT_WHILE, count);
  if (s == NULL)
    return 0;
  s->counter = local_new(l);
  s->local = local;
  s->body = block_of(body);
  return emit(l, b, s);
}

/* A new block [TAG, the word of each of the N operands]. */
static int block_ops(Low *l, Buf *b, uint64_t tag, const Operand *ops, uint32_t n, Operand *out) {
  const IrExpr **fields = arena_alloc(l->m->arena, ((size_t)n + 1u) * sizeof *fields);
  IrStmt *s = stmt_new(l, IR_STMT_ALLOC);
  uint32_t i;
  if (fields == NULL || s == NULL)
    return fields == NULL ? oom(l) : 0;
  fields[0] = ex_const(l, tag);
  for (i = 0; i < n; i++)
    fields[1u + i] = ops[i].w;
  s->local = local_new(l);
  s->fields = fields;
  s->field_count = (size_t)n + 1u;
  *out = operand(ex_local(l, s->local));
  return fields[0] != NULL && emit(l, b, s);
}

/* The operand of field K of the block at ADDR. */
static Operand field_op(Low *l, const IrExpr *base, uint32_t k) {
  return operand(ex_load(l, base, 1u + k));
}

/* Field K of the block at ADDR, copied into a new local. */
static int field_at(Low *l, Buf *b, const IrExpr *base, uint32_t k, Operand *out) {
  Slot s = slot_new(l);
  *out = slot_get(l, s);
  return store(l, b, s, field_op(l, base, k));
}

static int levels_grow(Low *l) {
  uint32_t cap = l->level_cap == 0 ? 64u : l->level_cap * 2u;
  Operand *grown = arena_alloc(l->m->arena, (size_t)cap * sizeof *grown);
  uint32_t i;
  if (grown == NULL)
    return oom(l);
  for (i = 0; i < l->level_count; i++)
    grown[i] = l->levels[i];
  l->levels = grown;
  l->level_cap = cap;
  return 1;
}

/* A new variable that stands for the operand O. Levels never repeat. */
static const Value *fresh(Low *l, Operand o) {
  if (o.w == NULL || (l->level_count == l->level_cap && !levels_grow(l)))
    return NULL;
  l->levels[l->level_count] = o;
  return val_var(l->m, l->level_count++);
}

static const char *op_word(IrOp op) {
  switch (op) {
  case IR_OP_ADD:
    return "add";
  case IR_OP_SUB:
    return "sub";
  case IR_OP_MUL:
    return "mul";
  case IR_OP_EQ:
    return "eq";
  case IR_OP_LE:
    return "le";
  case IR_OP_ADD_CARRY:
    return "add_carry";
  case IR_OP_DIV:
    return "div";
  case IR_OP_MOD:
    return "mod";
  }
  return "?";
}

static void expr_print(const IrExpr *e, FILE *out, unsigned depth) {
  if (depth > IR_PRINT_DEPTH_MAX) {
    fputs("...", out);
    return;
  }
  switch (e->kind) {
  case IR_EXPR_CONST:
    fprintf(out, "%llu", (unsigned long long)e->value);
    return;
  case IR_EXPR_LOCAL:
    fprintf(out, "l%u", (unsigned)e->local);
    return;
  case IR_EXPR_BINARY:
    fprintf(out, "%s(", op_word(e->op));
    expr_print(e->left, out, depth + 1u);
    fputs(", ", out);
    expr_print(e->right, out, depth + 1u);
    fputs(")", out);
    return;
  case IR_EXPR_LOAD:
    fputs("load(", out);
    expr_print(e->left, out, depth + 1u);
    fprintf(out, ", %u)", (unsigned)e->field);
    return;
  case IR_EXPR_BUFFER:
    fprintf(out, "buffer(%u)", (unsigned)e->field);
    return;
  }
}

static void block_print(const IrBlock *b, FILE *out, unsigned depth);

static void indent(FILE *out, unsigned depth) {
  fprintf(out, "%*s", (int)(2u * depth), "");
}

static void close_print(FILE *out, unsigned depth) {
  indent(out, depth);
  fputs("}\n", out);
}

static void stmt_print(const IrStmt *s, FILE *out, unsigned depth) {
  size_t i;
  indent(out, depth);
  switch (s->kind) {
  case IR_STMT_SET:
    fprintf(out, "l%u := ", (unsigned)s->local);
    expr_print(s->expr, out, 0);
    fputs("\n", out);
    return;
  case IR_STMT_ALLOC:
    fprintf(out, "l%u := alloc [", (unsigned)s->local);
    for (i = 0; i < s->field_count; i++) {
      fputs(i == 0 ? "" : ", ", out);
      expr_print(s->fields[i], out, 0);
    }
    fputs("]\n", out);
    return;
  case IR_STMT_IF:
    fputs("if ", out);
    expr_print(s->expr, out, 0);
    fputs(" {\n", out);
    block_print(&s->body, out, depth + 1u);
    indent(out, depth);
    fputs("} else {\n", out);
    block_print(&s->otherwise, out, depth + 1u);
    close_print(out, depth);
    return;
  case IR_STMT_SWITCH:
    fputs("switch ", out);
    expr_print(s->expr, out, 0);
    fputs(" {\n", out);
    for (i = 0; i < s->arm_count; i++) {
      indent(out, depth);
      fprintf(out, "arm %zu:\n", i);
      block_print(&s->arms[i], out, depth + 1u);
    }
    close_print(out, depth);
    return;
  case IR_STMT_REPEAT:
    fprintf(out, "repeat l%u := ", (unsigned)s->counter);
    expr_print(s->expr, out, 0);
    fputs(" {\n", out);
    block_print(&s->body, out, depth + 1u);
    close_print(out, depth);
    return;
  case IR_STMT_WHILE:
    fprintf(out, "while l%u := ", (unsigned)s->counter);
    expr_print(s->expr, out, 0);
    fprintf(out, ", l%u {\n", (unsigned)s->local);
    block_print(&s->body, out, depth + 1u);
    close_print(out, depth);
    return;
  case IR_STMT_RETURN:
    fputs("return ", out);
    expr_print(s->expr, out, 0);
    fputs("\n", out);
    return;
  case IR_STMT_STORE:
    fprintf(out, "buffer(%u) := ", (unsigned)s->word);
    expr_print(s->expr, out, 0);
    fputs("\n", out);
    return;
  }
}

static void block_print(const IrBlock *b, FILE *out, unsigned depth) {
  size_t i;
  if (depth > IR_PRINT_DEPTH_MAX) {
    fputs("...\n", out);
    return;
  }
  for (i = 0; i < b->count; i++)
    stmt_print(b->items[i], out, depth);
}

static const char *scalar_word(IrScalar s) {
  switch (s) {
  case IR_SCALAR_NAT:
    return "nat";
  case IR_SCALAR_FLAG:
    return "flag";
  }
  return "?";
}

void ir_print(const IrProgram *prog, FILE *out) {
  size_t i;
  size_t k;
  for (i = 0; i < prog->func_count; i++) {
    const IrFunc *fn = &prog->funcs[i];
    fprintf(out, "func %s (", fn->name);
    for (k = 0; k < fn->param_count; k++)
      fprintf(out, "%s%s", k == 0 ? "" : ", ", scalar_word(fn->params[k]));
    fprintf(out, ") -> %s, %u locals, %u heap words", scalar_word(fn->result), (unsigned)fn->local_count,
            (unsigned)fn->heap_words);
    /* A step entry shows its buffer words and its read count, also
       when it has 0 words (Q-S9-29 (a), Q-S9-38 (a)): test/gate.sh and
       test/grid.awk read this part. */
    if (fn->step_mark != 0)
      fprintf(out, ", %u buffer words, %u reads", (unsigned)fn->buffer_words,
              (unsigned)fn->read_words);
    fputs("\n", out);
    block_print(&fn->body, out, 1u);
  }
}

static int lower(Low *l, Buf *b, const Value *v, Operand *out);

static int closure(Low *l) {
  return diag_fail(l->m->diag, "REFUSE_RUNTIME_CLOSURE", l->m->def, "a function value must exist at run time (HOST-LIMIT)");
}

/* 1 when the evaluator gave a value, else 0 after a diagnostic. */
static int got(Low *l, const Value *v) {
  return v != NULL ? 1 : (l->m->diag->set ? 0 : internal(l, "a missing value"));
}

/* RES := the lowering of V. */
static int lower_into(Low *l, Buf *b, const Value *v, Slot res) {
  Operand o;
  return lower(l, b, v, &o) && store(l, b, res, o);
}

/* RES := FN applied to N new variables, one for each operand of ARGS. */
static int apply_into(Low *l, Buf *b, const Value *fn, const Operand *args, uint32_t n, Slot res) {
  const Value *v = fn;
  const Value *x;
  uint32_t i;
  for (i = 0; i < n && v != NULL; i++) {
    x = fresh(l, args[i]);
    v = x == NULL ? NULL : apply_value(l->m, v, x);
  }
  return got(l, v) && lower_into(l, b, v, res);
}

/* A new block [TAG, the lowering of each of the N values of ARGS]. */
static int ctor_block(Low *l, Buf *b, uint64_t tag, const Value *const *args, uint32_t n, Operand *out) {
  Operand *ops = arena_alloc(l->m->arena, ((size_t)n + 1u) * sizeof *ops);
  uint32_t i;
  if (ops == NULL)
    return oom(l);
  for (i = 0; i < n; i++)
    if (!lower(l, b, args[i], &ops[i]))
      return 0;
  return block_ops(l, b, tag, ops, n, out);
}

/* A constructor with fewer arguments than its arity is a function. */
static int ctor_full(Low *l, Buf *b, const Value *v, uint32_t skip, uint32_t n, uint64_t tag, Operand *out) {
  return v->argc < skip + n ? closure(l) : ctor_block(l, b, tag, v->args + skip, n, out);
}

static int lower_ctor(Low *l, Buf *b, const Value *v, Operand *out) {
  const CtorInfo *c = &l->m->ctors[v->inst];
  const FamilyInfo *fam = &l->m->families[c->family];
  if (l->size_word && fam->name != NULL && strcmp(fam->name, "Size") == 0)
    return refuse(l, "a Size constructor in a step (a Size value of a step entry is one word of the host)");
  if (l->key_word && fam->name != NULL && strcmp(fam->name, "Key") == 0)
    return refuse(l, "a Key constructor in storeLeaf (a Key value is one word)");
  return ctor_full(l, b, v, fam->param_count, c->field_count, v->inst - fam->first_ctor, out);
}

/* A canonical value. An eliminator here has too few arguments, so it is a
   function. */
static int lower_canon(Low *l, Buf *b, const Value *v, Operand *out) {
  switch (v->op) {
  case OP_NAT:
  case OP_AMOUNT:
  case OP_FLAG:
  case OP_UNIT:
  case OP_PROD:
  case OP_SUM:
  case OP_OPTION:
  case OP_LIST:
  case OP_FAMILY:
  case OP_UNIT_VAL:
  case OP_FLAG_NO:
  case OP_INTERVAL:
  case OP_SYSTEM:
    return give(l, out, 0);
  case OP_TRANSP:
  case OP_HCOMP:
    return internal(l, "a stuck cubical operation");
  case OP_FLAG_YES:
    return give(l, out, 1);
  case OP_PAIR:
  case OP_PACK:
    return ctor_full(l, b, v, 0, 2, 0, out);
  case OP_INL:
    return ctor_full(l, b, v, 0, 1, 0, out);
  case OP_INR:
  case OP_SOME:
    return ctor_full(l, b, v, 0, 1, 1, out);
  case OP_NONE:
  case OP_NIL:
    return ctor_full(l, b, v, 0, 0, 0, out);
  case OP_CONS:
    return ctor_full(l, b, v, 0, 2, 1, out);
  case OP_CTOR:
    return lower_ctor(l, b, v, out);
  case OP_FIRST:
  case OP_SECOND:
  case OP_EITHER:
  case OP_OPTION_ELIM:
  case OP_PURE:
  case OP_MAP:
  case OP_BIND:
  case OP_FOLD_NAT:
  case OP_FOLD_LIST:
  case OP_FOLD_FAMILY:
  case OP_UNFOLD:
  case OP_FILTER:
  case OP_WITNESS:
  case OP_PAYLOAD:
  case OP_NAT_ADD:
  case OP_NAT_SUB:
  case OP_AMOUNT_ADD:
  case OP_AMOUNT_SUB:
  case OP_NAT_EQ:
  case OP_NAT_LE:
  case OP_FLAG_IF:
  case OP_PROJ:
  case OP_NAT_DIV:
  case OP_NAT_MOD:
  case OP_NONZERO_OF:
  case OP_NONZERO_VALUE:
    return closure(l);
  case OP_NONZERO:
    return give(l, out, 0);
  case OP_AXIOM:
    return refuse(l, "an O3 row (an assumption on the Merkle hash with no code)");
  case OP_FM_LEN:
    return refuse(l, "len (the op count of a FreeMon trace at run time)");
  case OP_VALUE_COUNT:
    return refuse(l, "valueCount (the count of an asset in a Value at run time)");
  case OP_NAT_SUCC:
  case OP_ELIM:
  case OP_KMAP:
  case OP_KMAP_OF:
  case OP_KMAP_GET:
  case OP_KMAP_SET:
  case OP_FIN:
  case OP_FIN_ADD:
  case OP_FIN_NEG:
  case OP_FIN_CASE:
  case OP_GLUE:
  case OP_GLUE_ELEM:
  case OP_UNGLUE:
    return refuse(l, "an elim, KMap, Fin or Glue operation");
  }
  return internal(l, "an unknown operation");
}

/* A Nat operation on the two arguments of V. Each op is total. */
static int nat_bin(Low *l, Buf *b, const Value *v, IrOp op, Operand *out) {
  Operand x;
  Operand y;
  if (!lower(l, b, v->args[0], &x) || !lower(l, b, v->args[1], &y))
    return 0;
  *out = operand(atom(l, b, ex_bin(l, op, x.w, y.w)));
  return out->w != NULL;
}

/* natAdd X Y: an Option block. ADD_CARRY selects the tag: none when the sum
   is larger than 2^64 - 1, else some (X + Y). */
static int nat_add(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand x;
  Operand y;
  Operand sum;
  Operand some;
  Operand none;
  Slot res = slot_new(l);
  Buf carry = buf_under(b);
  Buf fits = buf_under(b);
  *out = slot_get(l, res);
  if (!lower(l, b, v->args[0], &x) || !lower(l, b, v->args[1], &y))
    return 0;
  sum = operand(ex_bin(l, IR_OP_ADD, x.w, y.w));
  return sum.w != NULL && block_ops(l, &carry, 0, NULL, 0, &none) && store(l, &carry, res, none) &&
         block_ops(l, &fits, 1, &sum, 1, &some) && store(l, &fits, res, some) &&
         if_flag(l, b, ex_bin(l, IR_OP_ADD_CARRY, x.w, y.w), &carry, &fits);
}

/* amountSub X Y (S2, USER ruling Q-S2-2 (a)): an Option block. none when
   Y is more than X (underflow), else some (X - Y). amountAdd lowers as
   natAdd. */
static int amount_sub(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand x;
  Operand y;
  Operand diff;
  Operand some;
  Operand none;
  Slot res = slot_new(l);
  Buf fits = buf_under(b);
  Buf borrow = buf_under(b);
  *out = slot_get(l, res);
  if (!lower(l, b, v->args[0], &x) || !lower(l, b, v->args[1], &y))
    return 0;
  diff = operand(ex_bin(l, IR_OP_SUB, x.w, y.w));
  return diff.w != NULL && block_ops(l, &borrow, 0, NULL, 0, &none) && store(l, &borrow, res, none) &&
         block_ops(l, &fits, 1, &diff, 1, &some) && store(l, &fits, res, some) &&
         if_flag(l, b, ex_bin(l, IR_OP_LE, y.w, x.w), &fits, &borrow);
}

/* nonZero X: none when X is 0, else some X. */
static int nonzero_of(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand x;
  Operand some;
  Operand none;
  Slot res = slot_new(l);
  Buf zero = buf_under(b);
  Buf other = buf_under(b);
  *out = slot_get(l, res);
  return lower(l, b, v->args[0], &x) && block_ops(l, &zero, 0, NULL, 0, &none) && store(l, &zero, res, none) &&
         block_ops(l, &other, 1, &x, 1, &some) && store(l, &other, res, some) &&
         if_flag(l, b, ex_bin(l, IR_OP_EQ, x.w, ex_const(l, 0)), &zero, &other);
}

/* Field K of the block X. */
static int field_of(Low *l, Buf *b, const Value *xv, uint32_t k, Operand *out) {
  Operand x;
  Slot res = slot_new(l);
  *out = slot_get(l, res);
  return lower(l, b, xv, &x) && store(l, b, res, field_op(l, x.w, k));
}

static int flag_if(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand c;
  Slot res = slot_new(l);
  Buf yes = buf_under(b);
  Buf no = buf_under(b);
  *out = slot_get(l, res);
  return lower(l, b, v->args[0], &c) && lower_into(l, &yes, v->args[1], res) && lower_into(l, &no, v->args[2], res) &&
         if_flag(l, b, c.w, &yes, &no);
}

/* SWITCH on the tag of X, N arms. Arm I applies CASES[I] to the FIELDS[I]
   fields of the block (with 0 fields, the arm lowers CASES[I]). */
static int cases_of(Low *l, Buf *b, const Value *xv, const Value *const *cases, const uint32_t *fields, uint32_t n, Operand *out) {
  IrBlock *arms = arena_alloc(l->m->arena, ((size_t)n + 1u) * sizeof *arms);
  Operand *args;
  Operand x;
  Slot res = slot_new(l);
  Buf arm;
  uint32_t i;
  uint32_t k;
  *out = slot_get(l, res);
  if (arms == NULL)
    return oom(l);
  if (!lower(l, b, xv, &x))
    return 0;
  for (i = 0; i < n; i++) {
    arm = buf_under(b);
    args = arena_alloc(l->m->arena, ((size_t)fields[i] + 1u) * sizeof *args);
    if (args == NULL)
      return oom(l);
    for (k = 0; k < fields[i]; k++)
      if (!field_at(l, &arm, x.w, k, &args[k]))
        return 0;
    if (!apply_into(l, &arm, cases[i], args, fields[i], res))
      return 0;
    arms[i] = block_of(&arm);
  }
  return st_switch(l, b, ex_load(l, x.w, 0), arms, n);
}

static int two_cases(Low *l, Buf *b, const Value *v, uint32_t none_fields, Operand *out) {
  uint32_t fields[2];
  fields[0] = none_fields;
  fields[1] = 1;
  return cases_of(l, b, v->args[2], v->args, fields, 2, out);
}

/* The fuel of a walk over a heap spine. */
#define SPINE_FUEL ((uint64_t)1 << 63)

/* A constructor without a recursive field. */
#define NO_REC UINT32_MAX

/* The recursive field of each list tag: nil has none, cons has the tail. */
static const uint32_t LIST_REC[2] = {NO_REC, 1u};

/* The locals of a walk: the reversed chain, its length, the node where the
   walk stopped, and the WHILE condition. */
typedef struct {
  uint32_t rev;
  uint32_t count;
  uint32_t cur;
  uint32_t cont;
} Walk;

static Walk walk_new(Low *l) {
  Walk w;
  w.rev = local_new(l);
  w.count = local_new(l);
  w.cur = local_new(l);
  w.cont = local_new(l);
  return w;
}

/* REV := a new chain cell [1, the word of OP, REV], and COUNT increases by
   1. */
static int chain_push(Low *l, Buf *b, const Walk *w, Operand op) {
  Operand ops[2];
  Operand c;
  ops[0] = op;
  ops[1] = operand(ex_local(l, w->rev));
  return block_ops(l, b, 1, ops, 2u, &c) && set(l, b, w->rev, c.w) &&
         set(l, b, w->count, ex_bin(l, IR_OP_ADD, ex_local(l, w->count), ex_const(l, 1)));
}

/* A walk step at a node whose recursive field is K: push the node, then go
   to field K. */
static int walk_step(Low *l, Buf *b, const Walk *w, uint32_t k) {
  const IrExpr *cur = ex_local(l, w->cur);
  return chain_push(l, b, w, operand(cur)) && set(l, b, w->cur, field_op(l, cur, k).w);
}

/* The spine walk of X. A node with tag I has the recursive field REC[I] (or
   NO_REC). A node with a recursive field goes on the chain. The walk stops
   at a node without one (CUR). The cell of the last node comes first. */
static int walk(Low *l, Buf *b, Operand x, const uint32_t *rec, uint32_t n, Walk *w) {
  IrBlock *arms = arena_alloc(l->m->arena, ((size_t)n + 1u) * sizeof *arms);
  Buf body = buf_under(b);
  Buf arm;
  uint32_t i;
  *w = walk_new(l);
  if (arms == NULL)
    return oom(l);
  for (i = 0; i < n; i++) {
    arm = buf_under(&body);
    if (!(rec[i] == NO_REC ? set(l, &arm, w->cont, ex_const(l, 0)) : walk_step(l, &arm, w, rec[i])))
      return 0;
    arms[i] = block_of(&arm);
  }
  return set(l, b, w->rev, ex_const(l, 0)) && set(l, b, w->count, ex_const(l, 0)) && set(l, b, w->cur, x.w) &&
         set(l, b, w->cont, ex_const(l, 1)) &&
         st_switch(l, &body, ex_load(l, ex_local(l, w->cur), 0), arms, n) &&
         st_while(l, b, ex_const(l, SPINE_FUEL), w->cont, &body);
}

/* The start of a pass over the chain of W: NODE := field 0 of the cell. */
static int chain_node(Low *l, Buf *body, const Walk *w, const IrExpr **node) {
  uint32_t t = local_new(l);
  *node = ex_local(l, t);
  return set(l, body, t, field_op(l, ex_local(l, w->rev), 0).w);
}

/* The start of a pass over a chain of list nodes: H := the head. */
static int chain_head(Low *l, Buf *body, const Walk *w, Operand *h) {
  const IrExpr *node;
  return chain_node(l, body, w, &node) && field_at(l, body, node, 0, h);
}

/* The end of a pass: REV := the next cell, and REPEAT COUNT {BODY}. */
static int chain_end(Low *l, Buf *b, const Walk *w, Buf *body) {
  return set(l, body, w->rev, field_op(l, ex_local(l, w->rev), 1).w) && st_repeat(l, b, ex_local(l, w->count), body);
}

/* OUT := nil. */
static int tail_init(Low *l, Buf *b, Slot out) {
  Operand nil;
  return block_ops(l, b, 0, NULL, 0, &nil) && store(l, b, out, nil);
}

/* OUT := a new cons cell [1, H, OUT]. */
static int prepend(Low *l, Buf *b, Operand h, Slot out) {
  Operand ops[2];
  Operand c;
  ops[0] = h;
  ops[1] = slot_get(l, out);
  return block_ops(l, b, 1, ops, 2u, &c) && store(l, b, out, c);
}

/* A right fold over a list. F takes the head, then the acc. */
static int fold_list(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand x;
  Operand args[2];
  Walk w;
  Slot acc = slot_new(l);
  Buf in = buf_under(b);
  Buf body = buf_under(b);
  *out = slot_get(l, acc);
  args[1] = slot_get(l, acc);
  return lower(l, b, v->args[2], &x) && walk(l, b, x, LIST_REC, 2u, &w) && lower_into(l, &in, v->args[1], acc) &&
         splice(l, b, &in) && chain_head(l, &body, &w, &args[0]) &&
         apply_into(l, &body, v->args[0], args, 2u, acc) && chain_end(l, b, &w, &body);
}

/* MAP on a list. */
static int list_map(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand x;
  Operand h;
  Walk w;
  Slot res = slot_new(l);
  Slot ys = slot_new(l);
  Buf body = buf_under(b);
  *out = slot_get(l, res);
  return lower(l, b, v->args[1], &x) && walk(l, b, x, LIST_REC, 2u, &w) && tail_init(l, b, res) &&
         chain_head(l, &body, &w, &h) && apply_into(l, &body, v->args[0], &h, 1u, ys) &&
         prepend(l, &body, slot_get(l, ys), res) && chain_end(l, b, &w, &body);
}

/* BIND on a list. The pass starts at the last node and puts the items of
   each result of F in front. */
static int list_bind(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand x;
  Operand h;
  Operand y;
  Walk w;
  Walk u;
  Slot res = slot_new(l);
  Slot rs = slot_new(l);
  Buf body = buf_under(b);
  Buf inner = buf_under(&body);
  *out = slot_get(l, res);
  return lower(l, b, v->args[0], &x) && walk(l, b, x, LIST_REC, 2u, &w) && tail_init(l, b, res) &&
         chain_head(l, &body, &w, &h) && apply_into(l, &body, v->args[1], &h, 1u, rs) &&
         walk(l, &body, slot_get(l, rs), LIST_REC, 2u, &u) &&
         chain_head(l, &inner, &u, &y) && prepend(l, &inner, y, res) && chain_end(l, &body, &u, &inner) &&
         chain_end(l, b, &w, &body);
}

/* FILTER on a list. The pass starts at the last node and keeps each item
   whose test is 1. */
static int list_filter(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand x;
  Operand h;
  Walk w;
  Slot res = slot_new(l);
  Slot ts = slot_new(l);
  Buf body = buf_under(b);
  Buf keep = buf_under(&body);
  Buf drop = buf_under(&body);
  *out = slot_get(l, res);
  return lower(l, b, v->args[1], &x) && walk(l, b, x, LIST_REC, 2u, &w) && tail_init(l, b, res) &&
         chain_head(l, &body, &w, &h) && apply_into(l, &body, v->args[0], &h, 1u, ts) && prepend(l, &keep, h, res) &&
         if_flag(l, &body, ex_local(l, ts.w), &keep, &drop) &&
         chain_end(l, b, &w, &body);
}

/* Push the item of the pair at P, then SEED := the next seed. */
static int unfold_push(Low *l, Buf *b, const Walk *w, const IrExpr *p, Slot seed) {
  Operand a;
  Operand s;
  return field_at(l, b, p, 0, &a) && field_at(l, b, p, 1, &s) && chain_push(l, b, w, a) && store(l, b, seed, s);
}

/* The WHILE body of an unfold: R := G SEED. None stops; some(pair) pushes
   the item. */
static int unfold_step(Low *l, Buf *b, const Walk *w, const Value *g, Slot seed) {
  Operand s = slot_get(l, seed);
  Operand p;
  Slot rs = slot_new(l);
  Operand r = slot_get(l, rs);
  Buf some = buf_under(b);
  Buf none = buf_under(b);
  return apply_into(l, b, g, &s, 1u, rs) && field_at(l, &some, r.w, 0, &p) && unfold_push(l, &some, w, p.w, seed) &&
         set(l, &none, w->cont, ex_const(l, 0)) && if_flag(l, b, ex_load(l, r.w, 0), &some, &none);
}

/* UNFOLD G LIMIT SEED. The WHILE pushes the items on a chain, then a pass
   from the last item builds the list. */
static int unfold(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand lim;
  Operand h;
  Walk w = walk_new(l);
  Slot res = slot_new(l);
  Slot seed = slot_new(l);
  Buf in = buf_under(b);
  Buf step = buf_under(&in);
  Buf body = buf_under(&in);
  *out = slot_get(l, res);
  return lower(l, b, v->args[1], &lim) && set(l, &in, w.rev, ex_const(l, 0)) && set(l, &in, w.count, ex_const(l, 0)) &&
         set(l, &in, w.cont, ex_const(l, 1)) && lower_into(l, &in, v->args[2], seed) &&
         unfold_step(l, &step, &w, v->args[0], seed) && st_while(l, &in, lim.w, w.cont, &step) && tail_init(l, &in, res) &&
         field_at(l, &body, ex_local(l, w.rev), 0, &h) && prepend(l, &body, h, res) && chain_end(l, &in, &w, &body) &&
         splice(l, b, &in);
}

/* A fold step at the node ADDR of the constructor C: ACC := FN applied to
   the fields, with ACC for the recursive field R. */
static int fam_case(Low *l, Buf *b, const IrExpr *base, const Value *fn, const CtorInfo *c, uint32_t r, Slot acc) {
  Operand *args = arena_alloc(l->m->arena, ((size_t)c->field_count + 1u) * sizeof *args);
  uint32_t k;
  if (args == NULL)
    return oom(l);
  for (k = 0; k < c->field_count; k++)
    if (k != r && !field_at(l, b, base, k, &args[k]))
      return 0;
  if (r < c->field_count)
    args[r] = slot_get(l, acc);
  return apply_into(l, b, fn, args, c->field_count, acc);
}

/* SWITCH on the tag of the node at ADDR into ACC. When REC_ARMS is 1, the
   arms of the constructors with a recursive field apply their case (else
   the arms of the ones without). The other arms are not reached; they are
   empty. */
static int fam_switch(Low *l, Buf *b, const IrExpr *base, const Value *v, const uint32_t *rec, int rec_arms, Slot acc) {
  const FamilyInfo *fam = &l->m->families[v->inst];
  IrBlock *arms = arena_alloc(l->m->arena, ((size_t)fam->ctor_count + 1u) * sizeof *arms);
  Buf arm;
  uint32_t i;
  if (arms == NULL)
    return oom(l);
  for (i = 0; i < fam->ctor_count; i++) {
    arm = buf_under(b);
    if ((rec[i] != NO_REC) == rec_arms && !fam_case(l, &arm, base, v->args[i], &l->m->ctors[fam->first_ctor + i], rec[i], acc))
      return 0;
    arms[i] = block_of(&arm);
  }
  return st_switch(l, b, ex_load(l, base, 0), arms, fam->ctor_count);
}

/* A fold over a linear family: the walk, the base node into ACC, then a
   pass from the last recursive node with ACC for its recursive field. */
static int family_spine(Low *l, Buf *b, const Value *v, const uint32_t *rec, Operand *out) {
  const FamilyInfo *fam = &l->m->families[v->inst];
  const IrExpr *node;
  Operand x;
  Walk w;
  Slot acc = slot_new(l);
  Buf in = buf_under(b);
  Buf body = buf_under(b);
  *out = slot_get(l, acc);
  return lower(l, b, v->args[v->argc - 1u], &x) && walk(l, b, x, rec, fam->ctor_count, &w) &&
         fam_switch(l, &in, ex_local(l, w.cur), v, rec, 0, acc) && splice(l, b, &in) &&
         chain_node(l, &body, &w, &node) && fam_switch(l, &body, node, v, rec, 1, acc) && chain_end(l, b, &w, &body);
}

/* A fold over a family without a recursive field is a case split. With at
   most one recursive field in each constructor, it is a spine walk. The
   arguments are the cases of each constructor of the block, the target of
   each family of the block, then the value (stuck_fold). A family outside a
   block is a block of one. The cases of this family start at off. A
   recursive fold over a block of families refuses (S3). */
static int family_fold(Low *l, Buf *b, const Value *v, Operand *out) {
  const FamilyInfo *fam = &l->m->families[v->inst];
  uint32_t off = fam->first_ctor - l->m->families[fam->block_first].first_ctor;
  uint32_t *fields;
  uint32_t *recs;
  const CtorInfo *c;
  uint32_t rec = 0;
  uint32_t here;
  uint32_t i;
  uint32_t k;
  if (l->key_word && fam->name != NULL && strcmp(fam->name, "Key") == 0)
    return refuse(l, "a Key fold in storeLeaf (a Key value is one word)");
  fields = arena_alloc(l->m->arena, ((size_t)fam->ctor_count + 1u) * sizeof *fields);
  recs = arena_alloc(l->m->arena, ((size_t)fam->ctor_count + 1u) * sizeof *recs);
  if (fields == NULL || recs == NULL)
    return oom(l);
  for (i = 0; i < fam->ctor_count; i++) {
    c = &l->m->ctors[fam->first_ctor + i];
    here = 0;
    recs[i] = NO_REC;
    for (k = 0; k < c->field_count; k++) {
      here += c->fields[k].recursive ? 1u : 0u;
      recs[i] = c->fields[k].recursive ? k : recs[i];
    }
    if (here > 1u)
      return diag_fail(l->m->diag, "REFUSE_RUNTIME_TREE", l->m->def, "a fold over a tree of %s must exist at run time (HOST-LIMIT)", fam->name);
    rec += here;
    fields[i] = c->field_count;
  }
  if (rec != 0 && fam->block_count > 1u)
    return diag_fail(l->m->diag, "REFUSE_LOWER", l->m->def, "a recursive fold over a block of families");
  return rec != 0 ? family_spine(l, b, v, recs, out) : cases_of(l, b, v->args[v->argc - 1u], v->args + off, fields, fam->ctor_count, out);
}

/* The two arms of an option or a sum: a SWITCH on the tag of X. */
static int two_arms(Low *l, Buf *b, Operand x, const Buf *a0, const Buf *a1) {
  IrBlock *arms = arena_alloc(l->m->arena, 2u * sizeof *arms);
  if (arms == NULL)
    return oom(l);
  arms[0] = block_of(a0);
  arms[1] = block_of(a1);
  return st_switch(l, b, ex_load(l, x.w, 0), arms, 2u);
}

/* Lowers the option or sum XV into X. Arm 0 gets RES := X; arm 1 gets P :=
   the payload. */
static int carrier_begin(Low *l, Buf *b, const Value *xv, Slot res, Operand *x, Buf *a0, Buf *a1, Operand *p) {
  return lower(l, b, xv, x) && store(l, a0, res, *x) && field_at(l, a1, x->w, 0, p);
}

static int carrier_map(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand x;
  Operand p;
  Operand y;
  Operand t;
  Slot res = slot_new(l);
  Slot ts = slot_new(l);
  Buf a0 = buf_under(b);
  Buf a1 = buf_under(b);
  *out = slot_get(l, res);
  t = slot_get(l, ts);
  return carrier_begin(l, b, v->args[1], res, &x, &a0, &a1, &p) && apply_into(l, &a1, v->args[0], &p, 1, ts) &&
         block_ops(l, &a1, 1, &t, 1, &y) && store(l, &a1, res, y) && two_arms(l, b, x, &a0, &a1);
}

static int carrier_bind(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand x;
  Operand p;
  Slot res = slot_new(l);
  Buf a0 = buf_under(b);
  Buf a1 = buf_under(b);
  *out = slot_get(l, res);
  return carrier_begin(l, b, v->args[0], res, &x, &a0, &a1, &p) && apply_into(l, &a1, v->args[1], &p, 1, res) &&
         two_arms(l, b, x, &a0, &a1);
}

static int carrier_filter(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand x;
  Operand p;
  Operand y;
  Slot res = slot_new(l);
  Slot ts = slot_new(l);
  Buf a0 = buf_under(b);
  Buf a1 = buf_under(b);
  Buf keep = buf_under(&a1);
  Buf drop = buf_under(&a1);
  *out = slot_get(l, res);
  return carrier_begin(l, b, v->args[1], res, &x, &a0, &a1, &p) && apply_into(l, &a1, v->args[0], &p, 1, ts) &&
         store(l, &keep, res, x) && block_ops(l, &drop, 0, NULL, 0, &y) && store(l, &drop, res, y) &&
         if_flag(l, &a1, ex_local(l, ts.w), &keep, &drop) &&
         two_arms(l, b, x, &a0, &a1);
}

/* FILTER on a list, or on a sum. */
static int not_option(Low *l, Buf *b, const Value *v, Operand *out) {
  return v->inst == CARRIER_LIST ? list_filter(l, b, v, out) : internal(l, "a filter over a sum");
}

/* ACC := Z, then ACC := STEP ACC, N times. */
static int fold_nat(Low *l, Buf *b, const Value *v, Operand *out) {
  Operand n;
  Operand a;
  Slot acc = slot_new(l);
  Buf in = buf_under(b);
  Buf body = buf_under(&in);
  *out = slot_get(l, acc);
  a = slot_get(l, acc);
  return lower(l, b, v->args[2], &n) && lower_into(l, &in, v->args[1], acc) && apply_into(l, &body, v->args[0], &a, 1, acc) &&
         st_repeat(l, &in, n.w, &body) && splice(l, b, &in);
}

/* An eliminator on a variable. */
static int lower_stuck(Low *l, Buf *b, const Value *v, Operand *out) {
  switch (v->op) {
  case OP_NAT:
  case OP_AMOUNT:
  case OP_FLAG:
  case OP_UNIT:
  case OP_PROD:
  case OP_SUM:
  case OP_OPTION:
  case OP_LIST:
  case OP_FAMILY:
  case OP_UNIT_VAL:
  case OP_FLAG_YES:
  case OP_FLAG_NO:
  case OP_PAIR:
  case OP_INL:
  case OP_INR:
  case OP_NONE:
  case OP_SOME:
  case OP_NIL:
  case OP_CONS:
  case OP_PACK:
  case OP_CTOR:
  case OP_PURE:
  case OP_INTERVAL:
  case OP_SYSTEM:
    return internal(l, "a stuck canonical value");
  case OP_TRANSP:
  case OP_HCOMP:
    return internal(l, "a stuck cubical operation");
  case OP_FIRST:
  case OP_WITNESS:
    return field_of(l, b, v->args[0], 0, out);
  case OP_SECOND:
  case OP_PAYLOAD:
    return field_of(l, b, v->args[0], 1, out);
  case OP_PROJ:
    return field_of(l, b, v->args[0], v->field, out);
  case OP_EITHER:
    return two_cases(l, b, v, 1, out);
  case OP_OPTION_ELIM:
    return two_cases(l, b, v, 0, out);
  case OP_MAP:
    return v->inst == CARRIER_LIST ? list_map(l, b, v, out) : carrier_map(l, b, v, out);
  case OP_BIND:
    return v->inst == CARRIER_LIST ? list_bind(l, b, v, out) : carrier_bind(l, b, v, out);
  case OP_FILTER:
    return v->inst == CARRIER_OPTION ? carrier_filter(l, b, v, out) : not_option(l, b, v, out);
  case OP_FOLD_NAT:
    return fold_nat(l, b, v, out);
  case OP_FOLD_LIST:
    return fold_list(l, b, v, out);
  case OP_UNFOLD:
    return unfold(l, b, v, out);
  case OP_FOLD_FAMILY:
    return family_fold(l, b, v, out);
  case OP_NAT_SUB:
    return nat_bin(l, b, v, IR_OP_SUB, out);
  case OP_NAT_EQ:
    return nat_bin(l, b, v, IR_OP_EQ, out);
  case OP_NAT_LE:
    return nat_bin(l, b, v, IR_OP_LE, out);
  case OP_FLAG_IF:
    return flag_if(l, b, v, out);
  case OP_NAT_ADD:
  case OP_AMOUNT_ADD:
    return nat_add(l, b, v, out);
  case OP_AMOUNT_SUB:
    return amount_sub(l, b, v, out);
  case OP_NAT_DIV:
    return nat_bin(l, b, v, IR_OP_DIV, out);
  case OP_NAT_MOD:
    return nat_bin(l, b, v, IR_OP_MOD, out);
  case OP_NONZERO_OF:
    return nonzero_of(l, b, v, out);
  case OP_NONZERO_VALUE:
    return lower(l, b, v->args[0], out);
  case OP_NONZERO:
    return internal(l, "a stuck canonical value");
  case OP_AXIOM:
    return refuse(l, "an O3 row (an assumption on the Merkle hash with no code)");
  case OP_FM_LEN:
    return refuse(l, "len (the op count of a FreeMon trace at run time)");
  case OP_VALUE_COUNT:
    return refuse(l, "valueCount (the count of an asset in a Value at run time)");
  case OP_NAT_SUCC:
  case OP_ELIM:
  case OP_KMAP:
  case OP_KMAP_OF:
  case OP_KMAP_GET:
  case OP_KMAP_SET:
  case OP_FIN:
  case OP_FIN_ADD:
  case OP_FIN_NEG:
  case OP_FIN_CASE:
  case OP_GLUE:
  case OP_GLUE_ELEM:
  case OP_UNGLUE:
    return refuse(l, "an elim, KMap, Fin or Glue operation");
  }
  return internal(l, "an unknown operation");
}

static int lower_value(Low *l, Buf *b, const Value *v, Operand *out) {
  switch (v->kind) {
  case VAL_NAT:
    return give(l, out, v->nat);
  case VAL_UNIV:
  case VAL_PI:
  case VAL_SIGMA:
  case VAL_PLAM:
  case VAL_PATHP:
  case VAL_IVAL:
    return give(l, out, 0);
  case VAL_PAPP:
    return internal(l, "a stuck cubical operation");
  case VAL_LAM:
  case VAL_APP:
    return closure(l);
  case VAL_VAR:
    if (v->nat >= l->level_count)
      return internal(l, "a variable without an operand");
    *out = l->levels[v->nat];
    return 1;
  case VAL_OP:
    return lower_canon(l, b, v, out);
  case VAL_STUCK:
    return lower_stuck(l, b, v, out);
  }
  return internal(l, "an unknown value");
}

static int lower(Low *l, Buf *b, const Value *v, Operand *out) {
  int ok;
  if (v == NULL)
    return got(l, v);
  if (memo_kind(v) && memo_find(b, v, out))
    return 1;
  if (l->m->depth >= EVAL_DEPTH_LIMIT)
    return diag_fail(l->m->diag, "EVAL_DEPTH", l->m->def, "the lowering nests deeper than %u levels", EVAL_DEPTH_LIMIT);
  l->m->depth++;
  ok = lower_value(l, b, v, out);
  l->m->depth--;
  return ok && (!memo_kind(v) || memo_put(l, b, v, *out));
}

/* The heap bound (S3): the ALLOC words on the longest path of a block.
   An IF or a SWITCH takes its largest branch. A REPEAT or a WHILE with a
   constant count takes the count times its body. The bound stops at
   IR_HEAP_WORDS_MAX + 1. 0 (no static bound) when an ALLOC is under a
   REPEAT or a WHILE with a run-time count. */
static uint64_t heap_add(uint64_t a, uint64_t b) {
  return a + b > IR_HEAP_WORDS_MAX ? IR_HEAP_WORDS_MAX + 1u : a + b;
}

static uint64_t heap_times(uint64_t count, uint64_t words) {
  return words != 0 && count > IR_HEAP_WORDS_MAX / words ? IR_HEAP_WORDS_MAX + 1u : count * words;
}

static int heap_block(const IrBlock *b, uint64_t *out);

static int heap_stmt(const IrStmt *s, uint64_t *out) {
  uint64_t x = 0;
  uint64_t y = 0;
  size_t k;
  int ok = 1;
  *out = 0;
  switch (s->kind) {
    case IR_STMT_SET:
    case IR_STMT_RETURN:
    case IR_STMT_STORE:
      return 1;
    case IR_STMT_ALLOC:
      *out = heap_add(0, s->field_count);
      return 1;
    case IR_STMT_IF:
      ok = heap_block(&s->body, &x) && heap_block(&s->otherwise, &y);
      *out = x > y ? x : y;
      return ok;
    case IR_STMT_SWITCH:
      for (k = 0; k < s->arm_count && ok; k++) {
        ok = heap_block(&s->arms[k], &y);
        x = y > x ? y : x;
      }
      *out = x;
      return ok;
    case IR_STMT_REPEAT:
    case IR_STMT_WHILE:
      ok = heap_block(&s->body, &x) && (x == 0 || s->expr->kind == IR_EXPR_CONST);
      *out = s->expr->kind == IR_EXPR_CONST ? heap_times(s->expr->value, x) : 0;
      return ok;
  }
  return 0;
}

static int heap_block(const IrBlock *b, uint64_t *out) {
  uint64_t x = 0;
  size_t i;
  int ok = 1;
  *out = 0;
  for (i = 0; i < b->count && ok; i++) {
    ok = heap_stmt(b->items[i], &x);
    *out = heap_add(*out, x);
  }
  return ok;
}

/* The entry INDEX, applied to a variable for each parameter. */
static int lower_entry(Machine *m, uint32_t index, const Entry *e, IrFunc *fn) {
  Low l;
  Buf body = buf_under(NULL);
  IrScalar *params = arena_alloc(m->arena, ((size_t)e->param_count + 1u) * sizeof *params);
  const Value *v;
  const Value *x;
  Operand r;
  uint32_t k;
  memset(&l, 0, sizeof l);
  l.m = m;
  l.local_count = e->param_count;
  m->def = m->defs[index].name;
  m->fuel = EVAL_FUEL_STEPS;
  if (params == NULL)
    return oom(&l);
  v = def_value(m, index);
  for (k = 0; k < e->param_count && v != NULL; k++) {
    params[k] = e->param_flag[k] ? IR_SCALAR_FLAG : IR_SCALAR_NAT;
    x = fresh(&l, operand(ex_local(&l, k)));
    v = x == NULL ? NULL : apply_value(m, v, x);
  }
  if (!got(&l, v) || !lower(&l, &body, v, &r) || !emit(&l, &body, stmt_expr(&l, IR_STMT_RETURN, r.w)))
    return 0;
  fn->name = m->defs[index].name;
  fn->params = params;
  fn->param_count = e->param_count;
  fn->result = e->result_flag ? IR_SCALAR_FLAG : IR_SCALAR_NAT;
  fn->local_count = l.local_count;
  fn->body = block_of(&body);
  fn->buffer_words = 0;
  fn->read_words = 0;
  fn->step_mark = 0;
  fn->heap_words = 0;
  if (!heap_block(&fn->body, &fn->heap_words) || fn->heap_words > IR_HEAP_WORDS_MAX)
    return diag_fail(m->diag, "REFUSE_LOWER", m->def, "heap use has no static bound");
  return 1;
}

static int scalar_type(const Value *t) {
  return val_is(t, OP_NAT) || val_is(t, OP_AMOUNT) || val_is(t, OP_FLAG);
}

/* 1 if T is the prelude family Size. In a step entry a Size value is one
   word of the host: the code can copy it and cannot open it
   (Q-S9-11 (a)). */
static int size_type(Machine *m, const Value *t) {
  return val_is(t, OP_FAMILY) && t->argc == 0u && t->inst < m->family_count && m->families[t->inst].name != NULL && strcmp(m->families[t->inst].name, "Size") == 0;
}

/* RETURN W. */
static int st_return(Low *l, Buf *b, uint64_t w) {
  return emit(l, b, stmt_expr(l, IR_STMT_RETURN, ex_const(l, w)));
}

/* One item of a step (S9 u2). ENV is the step context: a get or a let adds
   its name. A get is a new local with the value of its read word. A let
   has no code: its value is the term. A let that aborts returns 0 on none
   and binds the payload. A set stores its value in the write word
   READS + slot. */
static int step_item(Low *l, Buf *b, const StepRecItem *it, uint32_t reads, const Env **env) {
  Buf none = buf_under(b);
  Buf some = buf_under(b);
  const Value *v = NULL;
  Operand x;
  Operand p;
  uint32_t t;
  switch (it->kind) {
  case STEP_GET:
    t = local_new(l);
    v = set(l, b, t, ex_buffer(l, it->slot)) ? fresh(l, operand(ex_local(l, t))) : NULL;
    break;
  case STEP_SET:
    v = eval_core(l->m, *env, it->term);
    return got(l, v) && lower(l, b, v, &x) && emit(l, b, stmt_store(l, reads + it->slot, x.w));
  case STEP_LET:
    v = eval_core(l->m, *env, it->term);
    if (it->aborts) {
      if (!got(l, v) || !lower(l, b, v, &x) || !st_return(l, &none, 0) || !field_at(l, &some, x.w, 0, &p) || !two_arms(l, b, x, &none, &some))
        return 0;
      v = fresh(l, p);
    }
    break;
  }
  if (!got(l, v))
    return 0;
  *env = env_push(l->m, *env, v);
  return *env != NULL ? 1 : oom(l);
}

/* The step S (S9 u2): the entry step_<Family>. The parameters are the
   fields of the family constructor and the result is the flag. Read slot I
   is buffer word I; write slot J is buffer word R + J (Q-S9-8 (a)). A
   family field or a Val that is not a scalar or Size has no entry
   (Q-S9-10 (a)). A Size value is one word of the host: the step can copy
   it, and a Size constructor or elim in the step is a refusal
   (Q-S9-11 (a)). */
static int lower_step(Machine *m, const StepInfo *s, IrFunc *fn) {
  Low l;
  Buf body = buf_under(NULL);
  const FamilyInfo *fam = NULL;
  const CtorInfo *c;
  const Value *val = NULL;
  const Value **args;
  const Env *env = NULL;
  const Value *t;
  IrScalar *params;
  char *name;
  size_t len = strlen(s->family);
  uint32_t i;
  memset(&l, 0, sizeof l);
  l.m = m;
  l.size_word = 1;
  name = arena_alloc(m->arena, len + 6u);
  if (name == NULL)
    return oom(&l);
  memcpy(name, "step_", 5u);
  memcpy(name + 5, s->family, len + 1u);
  m->def = name;
  m->fuel = EVAL_FUEL_STEPS;
  for (i = 0; i < m->family_count; i++)
    if (m->families[i].name != NULL && strcmp(m->families[i].name, s->family) == 0)
      fam = &m->families[i];
  for (i = 0; i < m->def_count; i++) {
    if (m->defs[i].name != NULL && strcmp(m->defs[i].name, name) == 0)
      return diag_fail(m->diag, "REFUSE_LOWER", m->def, "a definition has the name of the step entry");
    /* A module with a step entry exports memory 0 with the name `memory` (Q-S9-21 (a)). */
    if (m->defs[i].name != NULL && strcmp(m->defs[i].name, "memory") == 0)
      return diag_fail(m->diag, "REFUSE_LOWER", m->def, "a definition has the name of the memory export");
    if (m->defs[i].name != NULL && strcmp(m->defs[i].name, "Val") == 0)
      val = def_value(m, i);
  }
  if (fam == NULL)
    return internal(&l, "a step with no family");
  if (fam->param_count != 0 || fam->ctor_count != 1 || m->ctors[fam->first_ctor].interval_count != 0)
    return refuse(&l, "a step of a family with parameters or with more than one constructor");
  if (val == NULL || (!scalar_type(val) && !size_type(m, val)))
    return refuse(&l, "a step when the type Val is not Nat, Amount, Flag or Size");
  c = &m->ctors[fam->first_ctor];
  params = arena_alloc(m->arena, ((size_t)c->field_count + 1u) * sizeof *params);
  args = arena_alloc(m->arena, ((size_t)c->field_count + 1u) * sizeof *args);
  if (params == NULL || args == NULL)
    return oom(&l);
  l.local_count = c->field_count;
  for (i = 0; i < c->field_count; i++) {
    t = eval_core(m, env, c->fields[i].type);
    if (!got(&l, t))
      return 0;
    if (!scalar_type(t) && !size_type(m, t))
      return refuse(&l, "a step of a family with a field that is not Nat, Amount, Flag or Size");
    params[i] = val_is(t, OP_FLAG) ? IR_SCALAR_FLAG : IR_SCALAR_NAT;
    args[i] = fresh(&l, operand(ex_local(&l, i)));
    if (!got(&l, args[i]))
      return 0;
    env = env_push(m, env, args[i]);
    if (env == NULL)
      return oom(&l);
  }
  t = val_ctor(m, fam->first_ctor, args, c->field_count);
  if (!got(&l, t))
    return 0;
  env = env_push(m, NULL, t);
  if (env == NULL)
    return oom(&l);
  for (i = 0; i < s->item_count; i++)
    if (!step_item(&l, &body, &s->items[i], s->read_count, &env))
      return 0;
  if (!st_return(&l, &body, 1))
    return 0;
  fn->name = name;
  fn->params = params;
  fn->param_count = c->field_count;
  fn->result = IR_SCALAR_FLAG;
  fn->local_count = l.local_count;
  fn->body = block_of(&body);
  fn->heap_words = 0;
  fn->buffer_words = s->read_count + s->write_count;
  fn->read_words = s->read_count;
  fn->step_mark = 1;
  if (!heap_block(&fn->body, &fn->heap_words) || fn->heap_words > IR_HEAP_WORDS_MAX)
    return diag_fail(m->diag, "REFUSE_LOWER", m->def, "heap use has no static bound");
  return 1;
}

/* The witnessOk export of a step family (Q-S10-45 (a)): the fields of the family constructor, then the
   Witness word in; one 0/1 word out: 1 when witnessOk gives the constructor of btrue. */
static int lower_witness(Machine *m, const StepInfo *s, uint32_t ok, IrFunc *fn) {
  Low l;
  Buf body = buf_under(NULL);
  const FamilyInfo *fam = NULL;
  const CtorInfo *c;
  const Value *wit = NULL;
  const Value *yes = NULL;
  const Value **args;
  const Env *env = NULL;
  const Value *t;
  const Value *v;
  const Value *x;
  IrScalar *params;
  Operand r;
  char *name;
  size_t len = strlen(s->family);
  uint32_t i;
  uint32_t tag;
  const FamilyInfo *bfam = NULL;
  const Value *b;
  char *bname;
  uint32_t bctor = 0;
  int has_bctor = 0;
  memset(&l, 0, sizeof l);
  l.m = m;
  l.size_word = 1;
  name = arena_alloc(m->arena, len + 11u);
  if (name == NULL)
    return oom(&l);
  memcpy(name, "witnessOk_", 10u);
  memcpy(name + 10, s->family, len + 1u);
  m->def = name;
  m->fuel = EVAL_FUEL_STEPS;
  for (i = 0; i < m->family_count; i++)
    if (m->families[i].name != NULL && strcmp(m->families[i].name, s->family) == 0)
      fam = &m->families[i];
  for (i = 0; i < m->def_count; i++) {
    if (m->defs[i].name != NULL && strcmp(m->defs[i].name, name) == 0)
      return diag_fail(m->diag, "REFUSE_LOWER", m->def, "a definition has the name of the witness entry");
    if (m->defs[i].name != NULL && strcmp(m->defs[i].name, "Witness") == 0)
      wit = def_value(m, i);
    if (m->defs[i].name != NULL && strcmp(m->defs[i].name, "btrue") == 0)
      yes = def_value(m, i);
  }
  if (fam == NULL)
    return internal(&l, "a step with no family");
  if (fam->param_count != 0 || fam->ctor_count != 1 || m->ctors[fam->first_ctor].interval_count != 0)
    return refuse(&l, "a step of a family with parameters or with more than one constructor");
  if (wit == NULL || (!scalar_type(wit) && !size_type(m, wit)))
    return refuse(&l, "a witness check when the type Witness is not Nat, Amount, Flag or Size");
  if (yes == NULL || (!val_is(yes, OP_INL) && !val_is(yes, OP_INR)))
    return refuse(&l, "a witness check when btrue is not an inl or an inr value");
  tag = val_is(yes, OP_INL) ? 0u : 1u;
  /* witnessOk takes a Body: the constructor body<Family> of the generated family Body. */
  bname = arena_alloc(m->arena, len + 5u);
  if (bname == NULL)
    return oom(&l);
  memcpy(bname, "body", 4u);
  memcpy(bname + 4, s->family, len + 1u);
  for (i = 0; i < m->family_count; i++)
    if (m->families[i].name != NULL && strcmp(m->families[i].name, "Body") == 0)
      bfam = &m->families[i];
  for (i = 0; bfam != NULL && i < bfam->ctor_count; i++)
    if (m->ctors[bfam->first_ctor + i].name != NULL && strcmp(m->ctors[bfam->first_ctor + i].name, bname) == 0) {
      bctor = bfam->first_ctor + i;
      has_bctor = 1;
    }
  if (!has_bctor)
    return refuse(&l, "a witness check when Body has no constructor for the step family");
  c = &m->ctors[fam->first_ctor];
  params = arena_alloc(m->arena, ((size_t)c->field_count + 2u) * sizeof *params);
  args = arena_alloc(m->arena, ((size_t)c->field_count + 1u) * sizeof *args);
  if (params == NULL || args == NULL)
    return oom(&l);
  l.local_count = c->field_count + 1u;
  for (i = 0; i < c->field_count; i++) {
    t = eval_core(m, env, c->fields[i].type);
    if (!got(&l, t))
      return 0;
    params[i] = val_is(t, OP_FLAG) ? IR_SCALAR_FLAG : IR_SCALAR_NAT;
    args[i] = fresh(&l, operand(ex_local(&l, i)));
    if (!got(&l, args[i]))
      return 0;
    env = env_push(m, env, args[i]);
    if (env == NULL)
      return oom(&l);
  }
  params[c->field_count] = val_is(wit, OP_FLAG) ? IR_SCALAR_FLAG : IR_SCALAR_NAT;
  t = val_ctor(m, fam->first_ctor, args, c->field_count);
  b = t == NULL ? NULL : val_ctor(m, bctor, &t, 1);
  v = b == NULL ? NULL : apply_value(m, def_value(m, ok), b);
  x = v == NULL ? NULL : fresh(&l, operand(ex_local(&l, c->field_count)));
  v = x == NULL ? NULL : apply_value(m, v, x);
  if (!got(&l, v) || !lower(&l, &body, v, &r))
    return 0;
  if (!emit(&l, &body, stmt_expr(&l, IR_STMT_RETURN, ex_bin(&l, IR_OP_EQ, ex_load(&l, r.w, 0), ex_const(&l, tag)))))
    return 0;
  fn->name = name;
  fn->params = params;
  fn->param_count = c->field_count + 1u;
  fn->result = IR_SCALAR_FLAG;
  fn->local_count = l.local_count;
  fn->body = block_of(&body);
  fn->heap_words = 0;
  fn->buffer_words = 0;
  fn->read_words = 0;
  fn->step_mark = 0;
  if (!heap_block(&fn->body, &fn->heap_words) || fn->heap_words > IR_HEAP_WORDS_MAX)
    return diag_fail(m->diag, "REFUSE_LOWER", m->def, "heap use has no static bound");
  return 1;
}

int lower_program(Machine *m, IrProgram *prog) {
  IrFunc *funcs = arena_alloc(m->arena, ((size_t)m->def_count + 2u * (size_t)m->step_count + 1u) * sizeof *funcs);
  Entry e;
  size_t n = 0;
  uint32_t i;
  int entry;
  uint32_t ok = 0;
  int has_ok = 0;
  prog->funcs = funcs;
  prog->func_count = 0;
  prog->custom_name = NULL;
  prog->custom_bytes = NULL;
  prog->custom_size = 0;
  if (funcs == NULL)
    return diag_fail(m->diag, "OOM", m->def, "out of memory");
  for (i = 0; i < m->def_count; i++) {
    m->fuel = EVAL_FUEL_STEPS;
    entry = m->defs[i].origin == ORIGIN_PROGRAM && entry_of(m, m->defs[i].type, &e) && !e.result_option;
    if (entry && !lower_entry(m, i, &e, &funcs[n]))
      return 0;
    n += entry ? 1u : 0u;
  }
  for (i = 0; i < m->step_count; i++) {
    if (!lower_step(m, &m->steps[i], &funcs[n]))
      return 0;
    n++;
  }
  /* The witnessOk exports come after the step exports (Q-S10-45 (a)). */
  for (i = 0; i < m->def_count; i++)
    if (m->defs[i].origin == ORIGIN_PROGRAM && m->defs[i].name != NULL && strcmp(m->defs[i].name, "witnessOk") == 0) {
      ok = i;
      has_ok = 1;
    }
  for (i = 0; has_ok && i < m->step_count; i++) {
    if (!lower_witness(m, &m->steps[i], ok, &funcs[n]))
      return 0;
    n++;
  }
  prog->func_count = n;
  return 1;
}

/* 1 if T is the synthesized family Key. In storeLeaf a Key value is one
   word of the circuit (Q-S17-10 (a)). */
static int key_type(Machine *m, const Value *t) {
  return val_is(t, OP_FAMILY) && t->argc == 0u && t->inst < m->family_count && m->families[t->inst].name != NULL && strcmp(m->families[t->inst].name, "Key") == 0;
}

int lower_store_leaf(Machine *m, IrFunc *out, int *found) {
  Low l;
  Buf body = buf_under(NULL);
  IrScalar *params;
  const Value *t;
  const Value *v;
  const Value *x;
  Operand r;
  uint32_t i;
  uint32_t idx = m->def_count;
  int val_flag;
  int res_flag;
  *found = 0;
  for (i = 0; i < m->def_count; i++) {
    if (m->defs[i].origin == ORIGIN_PROGRAM && m->defs[i].name != NULL && strcmp(m->defs[i].name, "storeLeaf") == 0)
      idx = i;
  }
  if (idx == m->def_count)
    return 1;
  *found = 1;
  memset(&l, 0, sizeof l);
  l.m = m;
  l.local_count = 2u;
  l.size_word = 1;
  l.key_word = 1;
  m->def = m->defs[idx].name;
  m->fuel = EVAL_FUEL_STEPS;
  t = m->defs[idx].type;
  if (t == NULL || t->kind != VAL_PI || !key_type(m, t->dom))
    return refuse(&l, "storeLeaf without a Key first parameter");
  x = val_var(m, 0u);
  t = x == NULL ? NULL : closure_apply(m, t, x);
  if (!got(&l, t))
    return 0;
  if (t->kind != VAL_PI || (!scalar_type(t->dom) && !size_type(m, t->dom)))
    return refuse(&l, "storeLeaf without a scalar or Size Val parameter");
  val_flag = val_is(t->dom, OP_FLAG);
  x = val_var(m, 1u);
  t = x == NULL ? NULL : closure_apply(m, t, x);
  if (!got(&l, t))
    return 0;
  if (!scalar_type(t))
    return refuse(&l, "storeLeaf without a scalar Digest result");
  res_flag = val_is(t, OP_FLAG);
  params = arena_alloc(m->arena, 3u * sizeof *params);
  if (params == NULL)
    return oom(&l);
  params[0] = IR_SCALAR_NAT;
  params[1] = val_flag ? IR_SCALAR_FLAG : IR_SCALAR_NAT;
  v = def_value(m, idx);
  for (i = 0; i < 2u && v != NULL; i++) {
    x = fresh(&l, operand(ex_local(&l, i)));
    v = x == NULL ? NULL : apply_value(m, v, x);
  }
  if (!got(&l, v) || !lower(&l, &body, v, &r) || !emit(&l, &body, stmt_expr(&l, IR_STMT_RETURN, r.w)))
    return 0;
  out->name = m->defs[idx].name;
  out->params = params;
  out->param_count = 2u;
  out->result = res_flag ? IR_SCALAR_FLAG : IR_SCALAR_NAT;
  out->local_count = l.local_count;
  out->body = block_of(&body);
  out->buffer_words = 0u;
  out->read_words = 0u;
  out->step_mark = 0;
  out->heap_words = 0u;
  if (!heap_block(&out->body, &out->heap_words) || out->heap_words > IR_HEAP_WORDS_MAX)
    return diag_fail(m->diag, "REFUSE_LOWER", m->def, "heap use has no static bound");
  return 1;
}

/* The section quotient.footprint (S9 u4; the layout: Q-S9-25 (a), the
   operand kinds: Q-S9-31 (a) and Q-S9-33 (a), the clauses: Q-S9-34 (a)).
   Version 2 (S10 u4b0, Q-S10-21 (a)): a family record also holds the field
   names of the family, in the export parameter order.
   FpOut counts the bytes when buf is NULL, else it also writes them. */
typedef struct {
  unsigned char *buf;
  size_t len;
  Machine *m; /* for def_value (Q-S10-22 (a)) */
  const char *bad; /* the first footprint def with no closed numeral value */
} FpOut;

static void fp_byte(FpOut *o, unsigned v) {
  if (o->buf != NULL)
    o->buf[o->len] = (unsigned char)v;
  o->len++;
}

static void fp_uleb(FpOut *o, uint64_t v) {
  do {
    unsigned b = (unsigned)(v & 0x7Fu);
    v >>= 7;
    fp_byte(o, v != 0 ? b | 0x80u : b);
  } while (v != 0);
}

/* A name: the byte count, then the bytes. NULL is the empty name. */
static void fp_name(FpOut *o, const char *name) {
  size_t n = name == NULL ? 0 : strlen(name);
  size_t i;
  fp_uleb(o, (uint64_t)n);
  for (i = 0; i < n; i++)
    fp_byte(o, (unsigned char)name[i]);
}

/* The numeral of a closed def value (Q-S10-22 (a)): a Nat numeral, or a
   Size value (the count of its 1-field constructors on a 0-field
   constructor). The result is 0 when the value has no closed numeral. */
static int fp_numeral(const Machine *m, const Value *v, uint64_t *out) {
  uint64_t n = 0;
  if (v != NULL && v->kind == VAL_NAT) {
    *out = v->nat;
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

/* A def name of a footprint, then the numeral of the def (Q-S10-22 (a)).
   The first def with no closed numeral value goes to o->bad:
   lower_footprint refuses it. */
static void fp_def(FpOut *o, const char *name) {
  Machine *m = o->m;
  uint64_t n = 0;
  uint32_t at = m->def_count;
  uint32_t i;
  for (i = 0; i < m->def_count; i++)
    if (m->defs[i].name != NULL && strcmp(m->defs[i].name, name) == 0)
      at = i;
  m->fuel = EVAL_FUEL_STEPS;
  if (o->bad == NULL && (at == m->def_count || !fp_numeral(m, def_value(m, at), &n)))
    o->bad = name;
  fp_name(o, name);
  fp_uleb(o, n);
}

/* 1 when the declaration is a footprint family (the rule of ind_family in
   check.c). */
static int fp_family(const Decl *d) {
  return d->kind == DECL_FAMILY && d->origin == ORIGIN_PROGRAM && d->footprint != NULL;
}

static uint64_t fp_family_count(const DeclList *decls) {
  size_t i;
  uint64_t n = 0;
  for (i = 0; i < decls->count; i++)
    n += fp_family(&decls->items[i]) ? 1u : 0u;
  return n;
}

/* The index of the family NAME in the footprint families (declaration
   order); the family count when no footprint family has the name. */
static uint64_t fp_family_index(const DeclList *decls, const char *name) {
  size_t i;
  uint64_t k = 0;
  for (i = 0; i < decls->count; i++) {
    const Decl *d = &decls->items[i];
    if (!fp_family(d))
      continue;
    if (name != NULL && d->name != NULL && strcmp(d->name, name) == 0)
      return k;
    k++;
  }
  return k;
}

/* A key pattern: the space name, arg_count, then each operand: 0 and the
   field name, 1 and the numeral, or 2, the def name and the numeral of the
   def (Q-S10-22 (a)). */
static void fp_pattern(FpOut *o, const KeyPat *k) {
  size_t i;
  fp_name(o, k->space);
  fp_uleb(o, (uint64_t)k->arg_count);
  for (i = 0; i < k->arg_count; i++) {
    const PatArg *a = &k->args[i];
    switch (a->kind) {
    case PAT_ARG_FIELD:
      fp_byte(o, 0);
      fp_name(o, a->name);
      break;
    case PAT_ARG_NAT:
      fp_byte(o, 1);
      fp_uleb(o, a->nat);
      break;
    case PAT_ARG_NAME:
      fp_byte(o, 2);
      fp_def(o, a->name);
      break;
    }
  }
}

/* A literal operand: 0 and the field name of family a, 1 and the numeral,
   2, the def name and the numeral of the def (Q-S10-22 (a)), or 3 and the
   field name of family b. */
static void fp_operand(FpOut *o, const IndOperand *x) {
  switch (x->kind) {
  case IND_OPD_FIELD_A:
    fp_byte(o, 0);
    fp_name(o, x->name);
    break;
  case IND_OPD_FIELD_B:
    fp_byte(o, 3);
    fp_name(o, x->name);
    break;
  case IND_OPD_CONST:
    fp_byte(o, x->name == NULL ? 1u : 2u);
    if (x->name == NULL)
      fp_uleb(o, x->nat);
    else
      fp_def(o, x->name);
    break;
  }
}

/* A row: the a index, the b index, then the verdict byte: 0 (ind), 1 and
   the space name (dep), or 2 (ind-if), clause_count and each clause that
   `langc ind` prints: lit_count, then the left and the right operand of
   each literal. */
static void fp_row(FpOut *o, const DeclList *decls, const IndRow *row) {
  uint32_t c;
  uint32_t l;
  uint64_t shown = 0;
  fp_uleb(o, fp_family_index(decls, row->a));
  fp_uleb(o, fp_family_index(decls, row->b));
  switch (row->verdict) {
  case IND_ALWAYS:
    fp_byte(o, 0);
    break;
  case IND_DEP:
    fp_byte(o, 1);
    fp_name(o, row->dep_space);
    break;
  case IND_IF:
    fp_byte(o, 2);
    for (c = 0; c < row->clause_count; c++)
      shown += ind_clause_seen(row, c) ? 0u : 1u;
    fp_uleb(o, shown);
    for (c = 0; c < row->clause_count; c++) {
      const IndClause *clause = &row->clauses[c];
      if (ind_clause_seen(row, c))
        continue;
      fp_uleb(o, clause->lit_count);
      for (l = 0; l < clause->lit_count; l++) {
        fp_operand(o, &clause->lits[l].left);
        fp_operand(o, &clause->lits[l].right);
      }
    }
    break;
  }
}

/* The family NAME that has a constructor, or NULL (the family of fp_ctor). */
static const FamilyInfo *fp_info(const Machine *m, const char *name) {
  uint32_t i;
  for (i = 0; i < m->family_count; i++) {
    const FamilyInfo *f = &m->families[i];
    if (f->name != NULL && name != NULL && strcmp(f->name, name) == 0 && f->ctor_count != 0)
      return f;
  }
  return NULL;
}

/* The type byte of the field F of a constructor of FAM (section version 3,
   Q-S10-25 (a)): 0 Nat, 1 Size, 2 Flag, 3 Amount. Each other type gives 4
   (Q-S10-26 (a)); a field type that uses a parameter or an earlier field
   is not evaluated. A family with a step has no field of the type 4
   (lower_step). */
static unsigned fp_type(Machine *m, const FamilyInfo *fam, const FieldInfo *f) {
  const Value *t;
  if (fam == NULL || fam->param_count != 0 || f->type == NULL || f->recursive || f->dependent || f->over_recursive || f->path)
    return 4u;
  t = eval_core(m, NULL, f->type);
  if (t == NULL)
    return 4u;
  if (val_is(t, OP_NAT))
    return 0u;
  if (size_type(m, t))
    return 1u;
  if (val_is(t, OP_FLAG))
    return 2u;
  return val_is(t, OP_AMOUNT) ? 3u : 4u;
}

/* The constructor of the family NAME, or NULL. Its point fields, in order,
   are the parameters of the export step_NAME (lower_step). */
static const CtorInfo *fp_ctor(const Machine *m, const char *name) {
  uint32_t i;
  for (i = 0; i < m->family_count; i++) {
    const FamilyInfo *f = &m->families[i];
    if (f->name != NULL && name != NULL && strcmp(f->name, name) == 0 && f->ctor_count != 0)
      return &m->ctors[f->first_ctor];
  }
  return NULL;
}

/* The section bytes: the version byte 3, family_count and each family (its
   name, its binder name, field_count and each field (its name, then its
   type byte: fp_type), read_count and the reads, write_count and the
   writes), then row_count and each row of the Ind matrix. */
static void fp_section(FpOut *o, const Machine *m, const DeclList *decls) {
  size_t i;
  size_t j;
  uint32_t r;
  const CtorInfo *c;
  fp_byte(o, 3);
  fp_uleb(o, fp_family_count(decls));
  for (i = 0; i < decls->count; i++) {
    const Decl *d = &decls->items[i];
    const FootprintDecl *f = d->footprint;
    if (!fp_family(d))
      continue;
    fp_name(o, d->name);
    fp_name(o, f->binder);
    c = fp_ctor(m, d->name);
    fp_uleb(o, c == NULL ? 0 : (uint64_t)c->field_count);
    for (j = 0; c != NULL && j < c->field_count; j++) {
      fp_name(o, c->fields[j].name);
      fp_byte(o, fp_type(o->m, fp_info(m, d->name), &c->fields[j]));
    }
    fp_uleb(o, (uint64_t)f->read_count);
    for (j = 0; j < f->read_count; j++)
      fp_pattern(o, &f->reads[j]);
    fp_uleb(o, (uint64_t)f->write_count);
    for (j = 0; j < f->write_count; j++)
      fp_pattern(o, &f->writes[j]);
  }
  fp_uleb(o, m->ind.row_count);
  for (r = 0; r < m->ind.row_count; r++)
    fp_row(o, decls, &m->ind.rows[r]);
}

int lower_footprint(Machine *m, const DeclList *decls, IrProgram *prog) {
  FpOut o = {NULL, 0, m, NULL};
  if (fp_family_count(decls) == 0)
    return 1;
  fp_section(&o, m, decls);
  if (o.bad != NULL) {
    m->def = o.bad;
    return diag_fail(m->diag, "REFUSE_LOWER", m->def, "a footprint def with no closed numeral value");
  }
  o.buf = arena_alloc(m->arena, o.len);
  if (o.buf == NULL)
    return diag_fail(m->diag, "OOM", m->def, "out of memory");
  o.len = 0;
  fp_section(&o, m, decls);
  prog->custom_name = "quotient.footprint";
  prog->custom_bytes = o.buf;
  prog->custom_size = o.len;
  return 1;
}
