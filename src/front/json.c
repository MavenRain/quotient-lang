/* Compact JSON builder and the T3 program report (S11 u2). See json.h. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "front/json.h"

void out_init(Out *out, Arena *arena, Diag *diag, const char *def) {
  out->arena = arena;
  out->diag = diag;
  out->def = def;
  out->data = NULL;
  out->len = 0;
  out->cap = 0;
}

int put(Out *out, const char *bytes, size_t len) {
  if (out->len + len + 1 > out->cap) {
    size_t cap = out->cap == 0 ? 4096 : out->cap;
    char *data;
    while (cap < out->len + len + 1)
      cap *= 2;
    data = arena_alloc(out->arena, cap);
    if (data == NULL)
      return diag_fail(out->diag, "OOM", out->def, "the arena limit is reached");
    if (out->len > 0)
      memcpy(data, out->data, out->len);
    out->data = data;
    out->cap = cap;
  }
  if (len > 0)
    memcpy(out->data + out->len, bytes, len);
  out->len += len;
  out->data[out->len] = '\0';
  return 1;
}

int put_text(Out *out, const char *text) {
  return put(out, text, strlen(text));
}

int put_format(Out *out, const char *fmt, ...) {
  char buf[256];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  if (n < 0 || (size_t)n >= sizeof buf)
    return diag_fail(out->diag, "INTERNAL", out->def, "a JSON number is too long");
  return put(out, buf, (size_t)n);
}

/* Width of one valid UTF-8 scalar, or zero for an invalid byte sequence. */
static size_t json_utf8_width(const unsigned char *s) {
  size_t width = *s >= 0xc2 && *s <= 0xdf ? 2
               : *s >= 0xe0 && *s <= 0xef ? 3
               : *s >= 0xf0 && *s <= 0xf4 ? 4 : 0;
  for (size_t i = 1; i < width; i++) {
    if (s[i] < 0x80 || s[i] > 0xbf) return 0;
  }
  if ((*s == 0xe0 && s[1] < 0xa0) || (*s == 0xed && s[1] >= 0xa0)
      || (*s == 0xf0 && s[1] < 0x90) || (*s == 0xf4 && s[1] >= 0x90)) return 0;
  return width;
}

static int put_string_body(Out *out, const char *text) {
  int ok = 1;
  for (const unsigned char *s = (const unsigned char *)text; ok && *s != '\0'; s++) {
    if (*s >= 0x80) {
      size_t width = json_utf8_width(s);
      if (width == 0) {
        ok = put_format(out, "\\u%04x", (unsigned)*s);
      } else {
        ok = put(out, (const char *)s, width);
        s += width - 1;
      }
      continue;
    }
    int quote = *s == '"' || *s == '\\';
    int control = *s < 0x20;
    if (quote) ok = put(out, "\\", 1) && put(out, (const char *)s, 1);
    if (control) ok = put_format(out, "\\u%04x", (unsigned)*s);
    if (!quote && !control) ok = put(out, (const char *)s, 1);
  }
  return ok;
}

int put_string(Out *out, const char *text) {
  if (text == NULL) return put_text(out, "null");
  return put_text(out, "\"") && put_string_body(out, text) && put_text(out, "\"");
}

/* Returns 1 when the Ind operands X and Y are the same operand. */
static int ind_operand_same(const IndOperand *x, const IndOperand *y) {
  if (x->kind != y->kind) return 0;
  if (x->name == NULL || y->name == NULL) return x->name == y->name && x->nat == y->nat;
  return strcmp(x->name, y->name) == 0;
}

/* Returns 1 when the clauses X and Y have the same literals in the same order. */
static int ind_clause_same(const IndClause *x, const IndClause *y) {
  if (x->lit_count != y->lit_count) return 0;
  for (uint32_t l = 0; l < x->lit_count; l++) {
    if (!ind_operand_same(&x->lits[l].left, &y->lits[l].left)) return 0;
    if (!ind_operand_same(&x->lits[l].right, &y->lits[l].right)) return 0;
  }
  return 1;
}

/* Returns 1 when clause C of ROW is equal to an earlier clause of ROW. */
int ind_clause_seen(const IndRow *row, uint32_t c) {
  for (uint32_t e = 0; e < c; e++) {
    if (ind_clause_same(&row->clauses[e], &row->clauses[c])) return 1;
  }
  return 0;
}

static int keyspaces_json(const Machine *m, Out *out) {
  int ok = put_text(out, "[");
  for (uint32_t i = 0; ok && i < m->space_count; i++) {
    if (i > 0) ok = put_text(out, ",");
    ok = ok && put_text(out, "{\"name\":") && put_string(out, m->spaces[i].name)
      && put_format(out, ",\"arity\":%u}", (unsigned)m->spaces[i].arity);
  }
  return ok && put_text(out, "]");
}

static int pat_arg_json(const PatArg *pa, Out *out) {
  switch (pa->kind) {
    case PAT_ARG_FIELD:
      return put_text(out, "\"")
        && put_string_body(out, pa->base != NULL ? pa->base : "")
        && put_text(out, ".")
        && put_string_body(out, pa->name != NULL ? pa->name : "")
        && put_text(out, "\"");
    case PAT_ARG_NAT:
      return put_format(out, "\"%llu\"", (unsigned long long)pa->nat);
    case PAT_ARG_NAME:
      return put_string(out, pa->name);
  }
  return 0;
}

static int keypat_list_json(const KeyPat *pats, size_t count, Out *out) {
  int ok = put_text(out, "[");
  for (size_t i = 0; ok && i < count; i++) {
    if (i > 0) ok = put_text(out, ",");
    ok = ok && put_text(out, "{\"space\":") && put_string(out, pats[i].space)
      && put_text(out, ",\"args\":[");
    for (size_t j = 0; ok && j < pats[i].arg_count; j++) {
      if (j > 0) ok = put_text(out, ",");
      ok = ok && pat_arg_json(&pats[i].args[j], out);
    }
    ok = ok && put_text(out, "]}");
  }
  return ok && put_text(out, "]");
}

static int footprints_json(const DeclList *decls, Out *out) {
  int ok = put_text(out, "[");
  int first = 1;
  for (size_t i = 0; ok && decls != NULL && i < decls->count; i++) {
    const Decl *d = &decls->items[i];
    if (d->kind != DECL_FAMILY || d->origin != ORIGIN_PROGRAM || d->footprint == NULL)
      continue;
    if (!first) ok = put_text(out, ",");
    first = 0;
    ok = ok && put_text(out, "{\"family\":") && put_string(out, d->name)
      && put_text(out, ",\"reads\":")
      && keypat_list_json(d->footprint->reads, d->footprint->read_count, out)
      && put_text(out, ",\"writes\":")
      && keypat_list_json(d->footprint->writes, d->footprint->write_count, out)
      && put_text(out, "}");
  }
  return ok && put_text(out, "]");
}

static int operand_json(const IndOperand *opd, Out *out) {
  switch (opd->kind) {
    case IND_OPD_FIELD_A:
      return put_text(out, "{\"kind\":\"field\",\"side\":\"a\",\"name\":") && put_string(out, opd->name) && put_text(out, "}");
    case IND_OPD_FIELD_B:
      return put_text(out, "{\"kind\":\"field\",\"side\":\"b\",\"name\":") && put_string(out, opd->name) && put_text(out, "}");
    case IND_OPD_CONST:
      if (opd->name != NULL)
        return put_text(out, "{\"kind\":\"def\",\"name\":") && put_string(out, opd->name) && put_text(out, "}");
      return put_format(out, "{\"kind\":\"nat\",\"value\":%llu}", (unsigned long long)opd->nat);
  }
  return 0;
}

static int ind_json(const Machine *m, Out *out) {
  int ok = put_text(out, "[");
  for (uint32_t r = 0; ok && r < m->ind.row_count; r++) {
    const IndRow *row = &m->ind.rows[r];
    const char *verdict = "";
    switch (row->verdict) {
      case IND_ALWAYS: verdict = "ind"; break;
      case IND_DEP:    verdict = "dep"; break;
      case IND_IF:     verdict = "ind-if"; break;
    }
    if (r > 0) ok = put_text(out, ",");
    ok = ok && put_text(out, "{\"a\":") && put_string(out, row->a)
      && put_text(out, ",\"b\":") && put_string(out, row->b)
      && put_text(out, ",\"verdict\":") && put_string(out, verdict)
      && put_text(out, ",\"dep_space\":")
      && put_string(out, row->verdict == IND_DEP ? row->dep_space : NULL)
      && put_text(out, ",\"clauses\":[");
    if (row->verdict == IND_IF) {
      int first_clause = 1;
      for (uint32_t c = 0; ok && c < row->clause_count; c++) {
        if (ind_clause_seen(row, c)) continue;
        const IndClause *clause = &row->clauses[c];
        if (!first_clause) ok = put_text(out, ",");
        first_clause = 0;
        ok = ok && put_text(out, "{\"lits\":[");
        for (uint32_t l = 0; ok && l < clause->lit_count; l++) {
          if (l > 0) ok = put_text(out, ",");
          ok = ok && put_text(out, "{\"left\":") && operand_json(&clause->lits[l].left, out)
            && put_text(out, ",\"right\":") && operand_json(&clause->lits[l].right, out)
            && put_text(out, "}");
        }
        ok = ok && put_text(out, "]}");
      }
    }
    ok = ok && put_text(out, "]}");
  }
  return ok && put_text(out, "]");
}

static int d_surface_json(const Machine *m, Out *out) {
  int ok = put_text(out, "[");
  int first = 1;
  for (uint32_t r = 0; ok && r < m->ind.row_count; r++) {
    const IndRow *row = &m->ind.rows[r];
    const char *kind = NULL;
    switch (row->verdict) {
      case IND_ALWAYS: kind = NULL; break;
      case IND_DEP:    kind = "always"; break;
      case IND_IF:     kind = "conditional"; break;
    }
    if (kind == NULL) continue;
    if (!first) ok = put_text(out, ",");
    first = 0;
    ok = ok && put_text(out, "{\"a\":") && put_string(out, row->a)
      && put_text(out, ",\"b\":") && put_string(out, row->b)
      && put_text(out, ",\"kind\":") && put_string(out, kind)
      && put_text(out, "}");
  }
  return ok && put_text(out, "]");
}

/* S11 u4: the index of keyspace NAME in declaration order, or m->space_count. */
static uint32_t space_index(const Machine *m, const char *name) {
  for (uint32_t i = 0; i < m->space_count; i++) {
    if (m->spaces[i].name != NULL && name != NULL
        && strcmp(m->spaces[i].name, name) == 0)
      return i;
  }
  return m->space_count;
}

/* S11 u4: the index of footprint family NAME in FAMS, or count when absent. */
static uint32_t shard_family_index(const Decl *const *fams, uint32_t count, const char *name) {
  for (uint32_t i = 0; i < count; i++) {
    if (fams[i]->name != NULL && name != NULL && strcmp(fams[i]->name, name) == 0)
      return i;
  }
  return count;
}

/* S11 u4: union-find root with path halving. */
static uint32_t uf_root(uint32_t *parent, uint32_t x) {
  while (parent[x] != x) {
    parent[x] = parent[parent[x]];
    x = parent[x];
  }
  return x;
}

/* S11 u4 (Q-S11-20 (a) to Q-S11-23 (a)): per-family touched keyspaces,
   cross-shard letters (2 or more distinct spaces) and connected components
   over the D dependence rows (IND_DEP and IND_IF; self rows add no edge). */
static int shards_json(const Machine *m, const DeclList *decls, Out *out) {
  uint32_t fam_count = 0;
  for (size_t i = 0; decls != NULL && i < decls->count; i++) {
    const Decl *d = &decls->items[i];
    if (d->kind == DECL_FAMILY && d->origin == ORIGIN_PROGRAM && d->footprint != NULL)
      fam_count++;
  }
  if (fam_count == 0u) {
    return put_text(out,
      "{\"touched\":[],\"cross_shard_letter_count\":0,"
      "\"cross_shard_letters\":[],\"components\":[]}");
  }
  const Decl **fams = arena_alloc(out->arena, (size_t)fam_count * sizeof *fams);
  uint32_t *cross = arena_alloc(out->arena, (size_t)fam_count * sizeof *cross);
  uint32_t *parent = arena_alloc(out->arena, (size_t)fam_count * sizeof *parent);
  unsigned char *seen = arena_alloc(out->arena, (size_t)m->space_count + 1u);
  if (fams == NULL || cross == NULL || parent == NULL || seen == NULL)
    return diag_fail(out->diag, "OOM", out->def, "the arena limit is reached");
  uint32_t fi = 0;
  for (size_t i = 0; i < decls->count; i++) {
    const Decl *d = &decls->items[i];
    if (d->kind == DECL_FAMILY && d->origin == ORIGIN_PROGRAM && d->footprint != NULL) {
      fams[fi] = d;
      parent[fi] = fi;
      fi++;
    }
  }
  uint32_t cross_count = 0;
  int ok = put_text(out, "{\"touched\":[");
  for (uint32_t i = 0; ok && i < fam_count; i++) {
    const FootprintDecl *fp = fams[i]->footprint;
    uint32_t touched_count = 0;
    if (m->space_count > 0u)
      memset(seen, 0, m->space_count);
    for (size_t k = 0; k < fp->read_count; k++) {
      uint32_t s = space_index(m, fp->reads[k].space);
      if (s < m->space_count) seen[s] = 1;
    }
    for (size_t k = 0; k < fp->write_count; k++) {
      uint32_t s = space_index(m, fp->writes[k].space);
      if (s < m->space_count) seen[s] = 1;
    }
    if (i > 0u) ok = put_text(out, ",");
    ok = ok && put_text(out, "{\"family\":") && put_string(out, fams[i]->name)
      && put_text(out, ",\"spaces\":[");
    for (uint32_t s = 0; ok && s < m->space_count; s++) {
      if (!seen[s]) continue;
      if (touched_count > 0u) ok = put_text(out, ",");
      ok = ok && put_string(out, m->spaces[s].name);
      touched_count++;
    }
    ok = ok && put_text(out, "]}");
    if (touched_count >= 2u)
      cross[cross_count++] = i;
  }
  ok = ok && put_format(out, "],\"cross_shard_letter_count\":%u,\"cross_shard_letters\":[",
                        (unsigned)cross_count);
  for (uint32_t i = 0; ok && i < cross_count; i++) {
    if (i > 0u) ok = put_text(out, ",");
    ok = ok && put_string(out, fams[cross[i]]->name);
  }
  for (uint32_t r = 0; r < m->ind.row_count; r++) {
    const IndRow *row = &m->ind.rows[r];
    int edge = 0;
    switch (row->verdict) {
      case IND_ALWAYS: edge = 0; break;
      case IND_DEP:    edge = 1; break;
      case IND_IF:     edge = 1; break;
    }
    if (!edge) continue;
    uint32_t a = shard_family_index(fams, fam_count, row->a);
    uint32_t b = shard_family_index(fams, fam_count, row->b);
    if (a < fam_count && b < fam_count && a != b) {
      uint32_t ra = uf_root(parent, a);
      uint32_t rb = uf_root(parent, b);
      if (ra < rb)
        parent[rb] = ra;
      else if (rb < ra)
        parent[ra] = rb;
    }
  }
  for (uint32_t i = 0; i < fam_count; i++)
    parent[i] = uf_root(parent, i);
  ok = ok && put_text(out, "],\"components\":[");
  int first_comp = 1;
  for (uint32_t r = 0; ok && r < fam_count; r++) {
    if (parent[r] != r) continue;
    if (!first_comp) ok = put_text(out, ",");
    first_comp = 0;
    ok = ok && put_text(out, "[");
    int first_mem = 1;
    for (uint32_t j = r; ok && j < fam_count; j++) {
      if (parent[j] != r) continue;
      if (!first_mem) ok = put_text(out, ",");
      first_mem = 0;
      ok = ok && put_string(out, fams[j]->name);
    }
    ok = ok && put_text(out, "]");
  }
  return ok && put_text(out, "]}");
}

/* u6b5: mark each definition that t reaches through CORE_GLOBAL. The rows
   are the rows of history_ok (check.c). A NULL child is a leaf. */
void core_reach(const Machine *m, const Core *t, unsigned char *seen) {
  uint32_t i;
  if (t == NULL)
    return;
  switch (t->kind) {
  case CORE_VAR:
  case CORE_NAT:
  case CORE_UNIV:
  case CORE_IZERO:
  case CORE_IONE:
    return;
  case CORE_GLOBAL:
    if (t->index < m->def_count && !seen[t->index]) {
      seen[t->index] = 1;
      core_reach(m, m->defs[t->index].body, seen);
    }
    return;
  case CORE_LAM:
  case CORE_PI:
  case CORE_SIGMA:
  case CORE_PLAM:
  case CORE_APP:
  case CORE_INEG:
  case CORE_IMEET:
  case CORE_IJOIN:
    core_reach(m, t->a, seen);
    core_reach(m, t->b, seen);
    return;
  case CORE_PATHP:
  case CORE_PAPP:
    core_reach(m, t->a, seen);
    core_reach(m, t->b, seen);
    core_reach(m, t->args[0], seen);
    core_reach(m, t->args[1], seen);
    return;
  case CORE_OP:
    /* Readback can embed an assumption in a refl body without a global. */
    if (t->op == OP_AXIOM && t->inst < m->def_count)
      seen[t->inst] = 1;
    for (i = 0; i < t->argc; i++)
      core_reach(m, t->args[i], seen);
    return;
  }
}

/* S11 u3 (Q-S11-12 (b), Q-S11-17 (a)): the laws L1..L9 are static. Each law
   has a mechanism and the primary symbols of u1 survey section 5. NULL ends
   the evidence list. */
typedef struct {
  const char *id;
  const char *mechanism;
  const char *evidence[7];
} LawRow;

static const LawRow LAW_ROWS[] = {
  {"L1", "kernel", {"bagFold", "agg", "aggOp"}},
  {"L2", "prelude",
   {"unionUnitL", "unionUnitR", "unionAssoc", "unionComm", "unionIdem", "Mempool"}},
  {"L3", "checker", {"step", "ind"}},
  {"L4", "prelude", {"evalAppend"}},
  {"L5", "checker", {"authTxEq"}},
  {"L6", "prelude", {"nerodeRight"}},
  {"L7", "prelude", {"Valid", "compose"}},
  {"L8", "prelude", {"deltaSelf", "balancedAdd", "balancedNeg"}},
  {"L9", "construction", {"chainEval"}},
};

static int laws_json(Out *out) {
  int ok = put_text(out, "[");
  for (size_t r = 0; ok && r < sizeof LAW_ROWS / sizeof LAW_ROWS[0]; r++) {
    const LawRow *law = &LAW_ROWS[r];
    ok = (r == 0 || put_text(out, ","))
      && put_text(out, "{\"id\":") && put_string(out, law->id)
      && put_text(out, ",\"status\":\"discharged\",\"mechanism\":")
      && put_string(out, law->mechanism)
      && put_text(out, ",\"evidence\":[");
    for (size_t e = 0; ok && law->evidence[e] != NULL; e++)
      ok = (e == 0 || put_text(out, ",")) && put_string(out, law->evidence[e]);
    ok = ok && put_text(out, "]}");
  }
  return ok && put_text(out, "]");
}

/* S11 u3: the index of the domain definition NAME, or m->def_count. A program
   definition with the same name does not count. */
static uint32_t domain_def_index(const Machine *m, const char *name) {
  for (uint32_t i = 0; i < m->def_count; i++) {
    if (m->defs[i].origin == ORIGIN_DOMAIN && m->defs[i].name != NULL
        && strcmp(m->defs[i].name, name) == 0)
      return i;
  }
  return m->def_count;
}

/* S11 u3: 1 when row I is a domain definition with an OP_AXIOM body (check.c
   admits OP_AXIOM only for a domain row) and a name in NAMES. */
static int axiom_in(const Machine *m, uint32_t i, const char *const *names, size_t count) {
  const Core *b = m->defs[i].body;
  int hit = 0;
  if (m->defs[i].origin != ORIGIN_DOMAIN || m->defs[i].name == NULL || b == NULL
      || b->kind != CORE_OP || b->op != OP_AXIOM)
    return 0;
  for (size_t k = 0; k < count; k++)
    hit = hit || strcmp(m->defs[i].name, names[k]) == 0;
  return hit;
}

/* S11 u3 (Q-S11-12 (b), Q-S11-18 (a)): one O1 or O3 row. The row is present
   when the front splices one of NAMES. "used" and "symbols" take only the
   rows that a program definition reaches (SEEN), in definition order, the
   same as check --json. */
static int axiom_row_json(const Machine *m, const unsigned char *seen, const char *id,
                          const char *const *names, size_t count, Out *out) {
  int present = 0;
  int used = 0;
  int first = 1;
  int ok;
  for (uint32_t i = 0; i < m->def_count; i++) {
    if (axiom_in(m, i, names, count)) {
      present = 1;
      used = used || seen[i] != 0;
    }
  }
  ok = put_text(out, "{\"id\":") && put_string(out, id)
    && put_text(out, ",\"status\":") && put_string(out, present ? "assumed" : "not-used")
    && put_text(out, used ? ",\"used\":true" : ",\"used\":false")
    && put_text(out, ",\"symbols\":[");
  for (uint32_t i = 0; ok && i < m->def_count; i++) {
    if (seen[i] && axiom_in(m, i, names, count)) {
      ok = (first || put_text(out, ",")) && put_string(out, m->defs[i].name);
      first = 0;
    }
  }
  return ok && put_text(out, "]}");
}

/* S11 u3 (u1 survey section 5): the assumptions O1 (rootInj), O2 (the Sig
   aggregation agg, open when spliced) and O3 (the hash rows), in this
   order. */
static int assumptions_json(const Machine *m, Out *out) {
  static const char *const o1_names[] = {"rootInj"};
  static const char *const o3_names[] = {"nodeDigestInj", "storeLeafInj", "nodeNotEmpty", "polLeafInj"};
  unsigned char seen[m->def_count + 1u];
  uint32_t agg;
  int agg_used;
  memset(seen, 0, sizeof seen);
  for (uint32_t i = 0; i < m->def_count; i++) {
    if (m->defs[i].origin == ORIGIN_PROGRAM)
      core_reach(m, m->defs[i].body, seen);
  }
  agg = domain_def_index(m, "agg");
  agg_used = agg < m->def_count && seen[agg] != 0;
  return put_text(out, "[")
    && axiom_row_json(m, seen, "O1", o1_names, 1, out)
    && put_text(out, ",{\"id\":\"O2\",\"status\":")
    && put_string(out, agg < m->def_count ? "open" : "not-used")
    && put_text(out, agg_used ? ",\"used\":true" : ",\"used\":false")
    && put_text(out, ",\"symbols\":[]},")
    && axiom_row_json(m, seen, "O3", o3_names, 4, out)
    && put_text(out, "]");
}

int report_json(const Machine *m, const DeclList *decls, const char *file, Out *out) {
  return put_text(out, "{\"version\":1,\"file\":")
    && put_string(out, file)
    && put_text(out, ",\"keyspaces\":")
    && keyspaces_json(m, out)
    && put_text(out, ",\"footprints\":")
    && footprints_json(decls, out)
    && put_text(out, ",\"ind\":")
    && ind_json(m, out)
    && put_text(out, ",\"d_surface\":")
    && d_surface_json(m, out)
    && put_text(out, ",\"shards\":")
    && shards_json(m, decls, out)
    && put_text(out, ",\"laws\":")
    && laws_json(out)
    && put_text(out, ",\"assumptions\":")
    && assumptions_json(m, out)
    && put_text(out, "}");
}

/* S13 u3: the O1 and O3 symbols (the definitions with an OP_AXIOM body) that
   a program definition reaches, in definition order. */
static int axioms_json(const Machine *m, Out *out) {
  unsigned char seen[m->def_count + 1u];
  int first = 1;
  int ok = put_text(out, "[");
  memset(seen, 0, sizeof seen);
  for (uint32_t i = 0; i < m->def_count; i++) {
    if (m->defs[i].origin == ORIGIN_PROGRAM)
      core_reach(m, m->defs[i].body, seen);
  }
  for (uint32_t i = 0; ok && i < m->def_count; i++) {
    const Core *b = m->defs[i].body;
    if (seen[i] && b != NULL && b->kind == CORE_OP && b->op == OP_AXIOM) {
      ok = (first || put_text(out, ",")) && put_string(out, m->defs[i].name);
      first = 0;
    }
  }
  return ok && put_text(out, "]");
}

/* The span SPAN of the file FILE, or null when SPAN has no source position
   (line 0). */
static int span_json(Out *out, const char *file, Span span) {
  if (span.line == 0) return put_text(out, "null");
  return put_text(out, "{\"file\":") && put_string(out, file)
    && put_format(out, ",\"line\":%d,\"col\":%d,\"end_line\":%d,\"end_col\":%d}",
                  span.line, span.col, span.end_line, span.end_col);
}

/* Q-S13-3 (a): the one diagnostic of a refusal. The message is the text
   after `CODE: ` that diag_print writes. The hint is null when the code is
   not a REFUSE_* code. The fix is null when DIAG has no fix. */
static int diagnostic_json(Out *out, const char *file, const Diag *diag) {
  char message[sizeof diag->def + sizeof diag->msg + 2];
  snprintf(message, sizeof message, "%s: %s", diag->def, diag->msg);
  int ok = put_text(out, "{\"code\":") && put_string(out, diag->code)
    && put_text(out, ",\"message\":") && put_string(out, message)
    && put_text(out, ",\"span\":") && span_json(out, file, diag->span)
    && put_text(out, ",\"hint\":") && put_string(out, refuse_hint(diag->code))
    && put_text(out, ",\"fix\":");
  if (!diag->fix_set) return ok && put_text(out, "null}");
  return ok && put_text(out, "{\"span\":") && span_json(out, file, diag->fix_span)
    && put_text(out, ",\"text\":") && put_string(out, diag->fix) && put_text(out, "}}");
}

int check_json_write(const Machine *m, const char *file, const Diag *diag, const CheckProgress *progress, Out *out) {
  int ok = put_text(out, "{\"version\":1,\"ok\":")
    && put_text(out, m != NULL ? "true" : "false")
    && put_text(out, ",\"diagnostics\":[")
    && (m != NULL || diagnostic_json(out, file, diag))
    && put_format(out, "],\"progress\":{\"parsed\":%d,\"typed\":%d,\"laws_discharged\":%d,\"laws_total\":%d}",
                  progress->parsed, progress->typed, progress->laws_discharged, progress->laws_total)
    && put_text(out, ",\"axioms\":");
  if (m == NULL) return ok && put_text(out, "[],\"assumptions\":[]}");
  return ok && axioms_json(m, out) && put_text(out, ",\"assumptions\":")
    && assumptions_json(m, out) && put_text(out, "}");
}
