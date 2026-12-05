/* The canonical printer (`langc fmt`), ported from permit-lang. Rulings:
   Q-S12-2 layout (100-column flat width, comments at column 0 above the
   declaration), Q-S12-3 spellings (`Sigma (x : A) B`, one name in each
   group, one `fun` for consecutive lambdas, the H1 group, `c ++ d`, and
   the sugar `[t]`, `[[t]]`, `a ++ b` and `a <| t` for a full application
   of a domain global that no name in scope shadows) and the step layout
   (Q-S12-3: the items stay in source order; a broken step puts each run
   of one kind, read `get`, decide `let`, write `set`, on one line). */
#include "front/fmt.h"

#include <string.h>

#include "front/front.h"
#include "front/parser.h"

/* A decl whose flat text is longer breaks (Q-S12-2). */
#define FMT_WIDTH 100u

/* The precedence levels, low to high, as the parser reads them: an operand
   below the level that its place needs gets parentheses. */
typedef enum {
  LEVEL_TERM,
  LEVEL_CONS,
  LEVEL_APPEND,
  LEVEL_JOIN,
  LEVEL_MEET,
  LEVEL_PAPP,
  LEVEL_APP,
  LEVEL_ATOM
} FmtLevel;

void fmt_text_init(FmtText *out, Arena *arena) {
  out->arena = arena;
  out->data = NULL;
  out->len = 0;
  out->cap = 0;
  out->oom = 0;
}

static void put_bytes(FmtText *out, const char *bytes, size_t n) {
  if (out->oom || n == 0) return;
  if (out->len + n > out->cap) {
    size_t cap = out->cap == 0 ? 256u : out->cap;
    char *data;
    while (cap < out->len + n) cap *= 2u;
    data = arena_alloc(out->arena, cap);
    if (data == NULL) {
      out->oom = 1;
      return;
    }
    if (out->len > 0) memcpy(data, out->data, out->len);
    out->data = data;
    out->cap = cap;
  }
  memcpy(out->data + out->len, bytes, n);
  out->len += n;
}

static void put_str(FmtText *out, const char *text) {
  put_bytes(out, text, strlen(text));
}

static void put_nat(FmtText *out, uint64_t n) {
  char digits[24];
  size_t at = sizeof digits;
  do {
    digits[--at] = (char)('0' + n % 10u);
    n /= 10u;
  } while (n != 0);
  put_bytes(out, digits + at, sizeof digits - at);
}

/* The domain globals of the Q-S12-3 sugar (front.c), one bit each. A bit
   is set in FmtCtx.shadow when a declaration or a binder in scope has
   that name: then the application prints prefix. */
#define SH_TRACE_APPEND 1u
#define SH_CHAIN_APPEND 2u
#define SH_TRACE_ONE 4u
#define SH_TRACE_EVAL 8u
#define SH_TRACE_CONS 16u

static const struct {
  const char *name;
  unsigned bit;
} SUGAR_NAMES[] = {
  {"traceAppend", SH_TRACE_APPEND},
  {"chainAppend", SH_CHAIN_APPEND},
  {"traceOne", SH_TRACE_ONE},
  {"traceEval", SH_TRACE_EVAL},
  {"traceCons", SH_TRACE_CONS}
};

/* The print context. STOP_FOOTPRINT is 1 in a constructor result and
   boundary, where the parser does not read `[` as an argument (parser.c
   parse_app, parse_family). */
typedef struct {
  unsigned shadow;
  int stop_footprint;
} FmtCtx;

static unsigned shadow_bit(const char *name) {
  if (name == NULL) return 0;
  for (size_t k = 0; k < sizeof SUGAR_NAMES / sizeof SUGAR_NAMES[0]; k++) {
    if (strcmp(name, SUGAR_NAMES[k].name) == 0) return SUGAR_NAMES[k].bit;
  }
  return 0;
}

typedef enum { SUGAR_NONE, SUGAR_APPEND, SUGAR_ONE, SUGAR_EVAL, SUGAR_CONS } SugarKind;

/* The sugar of T (Q-S12-3): `traceOne a` is `[a]`, `traceEval a` is
   `[[a]]`, `traceAppend a b` and `chainAppend a b` are `a ++ b`, and
   `traceCons a b` is `a <| b`. A partial application stays prefix. In
   `traceEval t s0` the inner node prints `[[t]]`. `a ++ b` takes
   traceAppend before chainAppend (check.c elab_append), so chainAppend
   needs both names free. *A and *B get the operands. */
static SugarKind sugar_match(const Term *t, FmtCtx ctx, const Term **a, const Term **b) {
  if (t->kind != TERM_APP) return SUGAR_NONE;
  const Term *fn = t->left;
  if (fn->kind == TERM_VAR) {
    unsigned one = shadow_bit(fn->name) & ~ctx.shadow;
    *a = t->right;
    if (one == SH_TRACE_ONE) return SUGAR_ONE;
    return one == SH_TRACE_EVAL ? SUGAR_EVAL : SUGAR_NONE;
  }
  if (fn->kind != TERM_APP || fn->left->kind != TERM_VAR) return SUGAR_NONE;
  unsigned two = shadow_bit(fn->left->name) & ~ctx.shadow;
  *a = fn->right;
  *b = t->right;
  if (two == SH_TRACE_APPEND) return SUGAR_APPEND;
  if (two == SH_TRACE_CONS) return SUGAR_CONS;
  return two == SH_CHAIN_APPEND && (ctx.shadow & SH_TRACE_APPEND) == 0 ? SUGAR_APPEND : SUGAR_NONE;
}

/* Type n and Sigma are parenthesized as an argument, so they sit at the
   application level; `~` binds tighter than application. A system and a
   branch are never parenthesized. `[t]` and `[[t]]` are atoms. */
static FmtLevel term_level(const Term *t, FmtCtx ctx) {
  const Term *a = NULL;
  const Term *b = NULL;
  switch (sugar_match(t, ctx, &a, &b)) {
    case SUGAR_ONE:
    case SUGAR_EVAL:
      return LEVEL_ATOM;
    case SUGAR_APPEND: return LEVEL_APPEND;
    case SUGAR_CONS: return LEVEL_CONS;
    case SUGAR_NONE: break;
  }
  switch (t->kind) {
    case TERM_LAM:
    case TERM_PI:
      return LEVEL_TERM;
    case TERM_APPEND: return LEVEL_APPEND;
    case TERM_IJOIN: return LEVEL_JOIN;
    case TERM_IMEET: return LEVEL_MEET;
    case TERM_PAPP: return LEVEL_PAPP;
    case TERM_APP:
    case TERM_SIGMA:
    case TERM_UNIV:
      return LEVEL_APP;
    case TERM_VAR:
    case TERM_NAT:
    case TERM_INEG:
    case TERM_SYSTEM:
    case TERM_BRANCH:
      break;
  }
  return LEVEL_ATOM;
}

/* 1 when T at LEVEL prints `[` first: a `[t]` or `[[t]]` at its left edge
   with no parenthesis before it. A system is not counted: it is only a
   lambda body, and put_lambda prints it bare. */
static int starts_lbracket_at(const Term *t, FmtLevel level, FmtCtx ctx) {
  const Term *a = NULL;
  const Term *b = NULL;
  if (term_level(t, ctx) < level) return 0;
  switch (sugar_match(t, ctx, &a, &b)) {
    case SUGAR_ONE:
    case SUGAR_EVAL:
      return 1;
    case SUGAR_APPEND: return starts_lbracket_at(a, LEVEL_JOIN, ctx);
    case SUGAR_CONS: return starts_lbracket_at(a, LEVEL_APPEND, ctx);
    case SUGAR_NONE: break;
  }
  switch (t->kind) {
    case TERM_APP: return starts_lbracket_at(t->left, LEVEL_APP, ctx);
    case TERM_PAPP: return starts_lbracket_at(t->left, LEVEL_PAPP, ctx);
    case TERM_IMEET: return starts_lbracket_at(t->left, LEVEL_MEET, ctx);
    case TERM_IJOIN:
    case TERM_APPEND:
    case TERM_BRANCH:
      return starts_lbracket_at(t->left, LEVEL_JOIN, ctx);
    case TERM_PI: return t->name == NULL && starts_lbracket_at(t->left, LEVEL_CONS, ctx);
    case TERM_VAR:
    case TERM_NAT:
    case TERM_LAM:
    case TERM_SIGMA:
    case TERM_UNIV:
    case TERM_INEG:
    case TERM_SYSTEM:
      break;
  }
  return 0;
}

/* 1 when NAME is a free variable of T. A binder of T hides NAME in its own
   right side. */
static int names_free(const Term *t, const char *name) {
  if (t == NULL) return 0;
  switch (t->kind) {
    case TERM_VAR: return strcmp(t->name, name) == 0;
    case TERM_LAM:
    case TERM_PI:
    case TERM_SIGMA:
      return names_free(t->left, name)
          || ((t->name == NULL || strcmp(t->name, name) != 0) && names_free(t->right, name));
    case TERM_APP:
    case TERM_PAPP:
    case TERM_INEG:
    case TERM_IMEET:
    case TERM_IJOIN:
    case TERM_APPEND:
    case TERM_SYSTEM:
    case TERM_BRANCH:
      return names_free(t->left, name) || names_free(t->right, name);
    case TERM_NAT:
    case TERM_UNIV:
      break;
  }
  return 0;
}

static void put_term(FmtText *out, const Term *t, FmtLevel level, FmtCtx ctx);

/* T at LEVEL, or `(T)` when WRAP: the guard for a `[` that the parser
   would read as a system, as `[[` or as the end of the arguments. */
static void put_wrapped(FmtText *out, const Term *t, FmtLevel level, int wrap, FmtCtx ctx) {
  if (wrap) {
    put_str(out, "(");
    put_term(out, t, LEVEL_TERM, ctx);
    put_str(out, ")");
  } else {
    put_term(out, t, level, ctx);
  }
}

/* The number of nodes from T on that came from one binder group (parser.c
   wrap): one kind and one type pointer. T is a named Pi, a Sigma or a typed
   lambda. */
static size_t group_len(const Term *t) {
  size_t count = 1;
  for (const Term *next = t->right;
       next != NULL && next->kind == t->kind && next->name != NULL && next->left == t->left;
       next = next->right) {
    count++;
  }
  return count;
}

/* H1 (Q-S12-3): 1 when T names an earlier name of the group. Then
   the printer keeps the source group `(x y : T)`. The split
   `(x : T) -> (y : T)` has the same meaning: the checker also checks the T
   of node y with x in scope. */
static int group_kept(const Term *t, size_t count) {
  const Term *node = t;
  int keep = 0;
  for (size_t k = 0; k + 1 < count; k++) {
    keep |= names_free(t->left, node->name);
    node = node->right;
  }
  return keep;
}

/* `(x : A)` for the group that starts at T: one name in each group, or the
   whole group when T names an earlier name of the group (H1). A is in the
   scope of *CTX; the printed names then shadow in *CTX. Returns the node
   after the printed names. */
static const Term *put_binders(FmtText *out, const Term *t, FmtCtx *ctx) {
  size_t count = group_len(t);
  size_t take = group_kept(t, count) ? count : 1u;
  const Term *node = t;
  unsigned bits = 0;
  put_str(out, "(");
  for (size_t k = 0; k < take; k++) {
    put_str(out, node->name);
    put_str(out, " ");
    bits |= shadow_bit(node->name);
    node = node->right;
  }
  put_str(out, ": ");
  put_term(out, t->left, LEVEL_TERM, *ctx);
  put_str(out, ")");
  ctx->shadow |= bits;
  return node;
}

/* All leading lambdas go into one binder head; a NULL type is a bare name.
   A body that starts with `[` gets parentheses: a `[` after `=>` is a
   system (parser.c parse_lambda_tail). */
static void put_lambda(FmtText *out, const Term *t, FmtCtx ctx) {
  const Term *body = t;
  put_str(out, "fun");
  while (body->kind == TERM_LAM) {
    put_str(out, " ");
    if (body->left == NULL) {
      put_str(out, body->name);
      ctx.shadow |= shadow_bit(body->name);
      body = body->right;
    } else {
      body = put_binders(out, body, &ctx);
    }
  }
  put_str(out, " => ");
  put_wrapped(out, body, LEVEL_TERM, body->kind != TERM_SYSTEM && starts_lbracket_at(body, LEVEL_TERM, ctx), ctx);
}

/* A named Pi `(x : A) -> B`; an unnamed Pi `A -> B`, where A is at the
   `<|` level (parser.c parse_le). */
static void put_pi(FmtText *out, const Term *t, FmtCtx ctx) {
  const Term *body = t->right;
  if (t->name == NULL) {
    put_term(out, t->left, LEVEL_CONS, ctx);
  } else {
    body = put_binders(out, t, &ctx);
  }
  put_str(out, " -> ");
  put_term(out, body, LEVEL_TERM, ctx);
}

static void put_sigma(FmtText *out, const Term *t, FmtCtx ctx) {
  put_str(out, "Sigma ");
  const Term *body = put_binders(out, t, &ctx);
  put_str(out, " ");
  put_term(out, body, LEVEL_ATOM, ctx);
}

/* `[ k1 -> t1, k2 -> t2 ]`; the one cell of `[ ]` has no branch. */
static void put_system(FmtText *out, const Term *t, FmtCtx ctx) {
  put_str(out, "[");
  for (const Term *cell = t; cell != NULL; cell = cell->right) {
    if (cell->left != NULL) {
      put_str(out, cell == t ? " " : ", ");
      put_term(out, cell->left, LEVEL_ATOM, ctx);
    }
  }
  put_str(out, " ]");
}

/* An infix operator with the required precedence level of each operand. */
static void put_binary(FmtText *out, const Term *l, const char *op, const Term *r, FmtLevel left, FmtLevel right, FmtCtx ctx) {
  put_term(out, l, left, ctx);
  put_str(out, op);
  put_term(out, r, right, ctx);
}

/* An application `f a`. In a constructor result an argument that starts
   with `[` gets parentheses. */
static void put_app(FmtText *out, const Term *t, FmtCtx ctx) {
  put_term(out, t->left, LEVEL_APP, ctx);
  put_str(out, " ");
  put_wrapped(out, t->right, LEVEL_ATOM, ctx.stop_footprint && starts_lbracket_at(t->right, LEVEL_ATOM, ctx), ctx);
}

/* The sugar of T (sugar_match) or its plain form. In `[t]` a T that starts
   with `[` gets parentheses: `[` and `[` is `[[`. */
static void put_form(FmtText *out, const Term *t, FmtCtx ctx) {
  const Term *a = NULL;
  const Term *b = NULL;
  switch (sugar_match(t, ctx, &a, &b)) {
    case SUGAR_ONE:
      put_str(out, "[");
      put_wrapped(out, a, LEVEL_CONS, starts_lbracket_at(a, LEVEL_CONS, ctx), ctx);
      put_str(out, "]");
      return;
    case SUGAR_EVAL:
      put_str(out, "[[");
      put_term(out, a, LEVEL_CONS, ctx);
      put_str(out, "]]");
      return;
    case SUGAR_APPEND: put_binary(out, a, " ++ ", b, LEVEL_JOIN, LEVEL_APPEND, ctx); return;
    case SUGAR_CONS: put_binary(out, a, " <| ", b, LEVEL_APPEND, LEVEL_CONS, ctx); return;
    case SUGAR_NONE: break;
  }
  switch (t->kind) {
    case TERM_VAR: put_str(out, t->name); break;
    case TERM_NAT: put_nat(out, t->nat); break;
    case TERM_APP: put_app(out, t, ctx); break;
    case TERM_LAM: put_lambda(out, t, ctx); break;
    case TERM_PI: put_pi(out, t, ctx); break;
    case TERM_SIGMA: put_sigma(out, t, ctx); break;
    case TERM_UNIV:
      put_str(out, "Type ");
      put_nat(out, t->nat);
      break;
    case TERM_PAPP: put_binary(out, t->left, " @ ", t->right, LEVEL_PAPP, LEVEL_APP, ctx); break;
    case TERM_INEG:
      put_str(out, "~");
      put_term(out, t->left, LEVEL_ATOM, ctx);
      break;
    case TERM_IMEET: put_binary(out, t->left, " /\\ ", t->right, LEVEL_MEET, LEVEL_PAPP, ctx); break;
    case TERM_IJOIN: put_binary(out, t->left, " \\/ ", t->right, LEVEL_JOIN, LEVEL_MEET, ctx); break;
    case TERM_APPEND: put_binary(out, t->left, " ++ ", t->right, LEVEL_JOIN, LEVEL_APPEND, ctx); break;
    case TERM_SYSTEM: put_system(out, t, ctx); break;
    case TERM_BRANCH: put_binary(out, t->left, " -> ", t->right, LEVEL_JOIN, LEVEL_TERM, ctx); break;
  }
}

/* Parenthesizes T when its precedence level sits below LEVEL. */
static void put_term(FmtText *out, const Term *t, FmtLevel level, FmtCtx ctx) {
  int paren = term_level(t, ctx) < level;
  if (paren) put_str(out, "(");
  put_form(out, t, ctx);
  if (paren) put_str(out, ")");
}

/* The groups of a parameter or field list. The fields of one group share
   one type pointer and one history flag (parser.c parse_fields); they
   print as one group only when the type names an earlier name of the
   group (H1). A state field after the history marker prints
   `history (x : A)`. A printed name shadows in *CTX for the later fields
   and the rest of the declaration. */
static void put_fields(FmtText *out, const Field *fields, size_t count, FmtCtx *ctx) {
  size_t k = 0;
  while (k < count) {
    size_t n = 1;
    int keep = 0;
    unsigned bits = 0;
    while (k + n < count && fields[k + n].type == fields[k].type && fields[k + n].history == fields[k].history) n++;
    for (size_t j = 0; j + 1 < n; j++) keep |= names_free(fields[k].type, fields[k + j].name);
    size_t take = keep ? n : 1u;
    put_str(out, fields[k].history ? " history (" : " (");
    for (size_t j = 0; j < take; j++) {
      put_str(out, fields[k + j].name);
      put_str(out, " ");
      bits |= shadow_bit(fields[k + j].name);
    }
    put_str(out, ": ");
    put_term(out, fields[k].type, LEVEL_TERM, *ctx);
    put_str(out, ")");
    ctx->shadow |= bits;
    k += take;
  }
}

/* The result and the boundary of a constructor print with STOP_FOOTPRINT
   (parser.c parse_family). */
static void put_ctor(FmtText *out, const Ctor *c, FmtCtx ctx) {
  put_str(out, c->name);
  put_fields(out, c->fields, c->field_count, &ctx);
  ctx.stop_footprint = 1;
  if (c->result != NULL) {
    put_str(out, " : ");
    put_term(out, c->result, LEVEL_TERM, ctx);
  }
  if (c->boundary != NULL) {
    put_str(out, " ");
    put_system(out, c->boundary, ctx);
  }
}

static const char *family_head(const Decl *d) {
  if (d->is_state) return "state ";
  return d->is_sealed ? "sealed family " : "family ";
}

static void put_pat_arg(FmtText *out, const PatArg *a) {
  switch (a->kind) {
    case PAT_ARG_FIELD:
      put_str(out, a->base);
      put_str(out, ".");
      put_str(out, a->name);
      break;
    case PAT_ARG_NAT:
      put_nat(out, a->nat);
      break;
    case PAT_ARG_NAME:
      put_str(out, a->name);
      break;
  }
}

static void put_keypat(FmtText *out, const KeyPat *k) {
  put_str(out, k->space);
  put_str(out, "(");
  for (size_t i = 0; i < k->arg_count; i++) {
    if (i > 0) put_str(out, ", ");
    put_pat_arg(out, &k->args[i]);
  }
  put_str(out, ")");
}

static void put_keypats(FmtText *out, const KeyPat *pats, size_t count) {
  put_str(out, "[");
  for (size_t i = 0; i < count; i++) {
    if (i > 0) put_str(out, ", ");
    put_keypat(out, &pats[i]);
  }
  put_str(out, "]");
}

/* BROKEN: the footprint clause goes on its own line at a 2-space indent. */
static void put_footprint(FmtText *out, const FootprintDecl *f, int broken) {
  put_str(out, broken ? "\n  footprint " : " footprint ");
  put_str(out, f->binder);
  put_str(out, " reads ");
  put_keypats(out, f->reads, f->read_count);
  put_str(out, " writes ");
  put_keypats(out, f->writes, f->write_count);
}

/* The keywords and the name. A sort after the first of its block is an
   `and` sort. */
static void put_head(FmtText *out, const Decl *decls, size_t i) {
  const Decl *d = &decls[i];
  if (d->block_first != i) {
    put_str(out, "and ");
  } else {
    switch (d->kind) {
      case DECL_DEF:
        put_str(out, d->is_law ? "law def " : "def ");
        if (d->is_rec) put_str(out, "rec ");
        break;
      case DECL_AXIOM: put_str(out, "axiom "); break;
      case DECL_FAMILY: put_str(out, family_head(d)); break;
      case DECL_COFAMILY: put_str(out, "cofamily "); break;
      case DECL_KEYSPACE: put_str(out, "keyspace "); break;
      case DECL_STEP: put_str(out, "step "); break;
    }
  }
  put_str(out, d->name);
}

/* BROKEN: a def body goes on line 2 at a 2-space indent; an axiom never
   breaks. */
static void put_def(FmtText *out, const Decl *decls, size_t i, int broken, FmtCtx ctx) {
  const Decl *d = &decls[i];
  put_head(out, decls, i);
  put_str(out, " : ");
  put_term(out, d->type, LEVEL_TERM, ctx);
  if (d->kind == DECL_AXIOM) return;
  put_str(out, broken ? " :=\n  " : " := ");
  put_term(out, d->body, LEVEL_TERM, ctx);
}

/* BROKEN: each constructor after the first goes on its own line `  | c`,
   and the footprint clause goes on its own line at a 2-space indent. The
   parameters are in scope in the index and in each constructor. */
static void put_family(FmtText *out, const Decl *decls, size_t i, int broken, FmtCtx ctx) {
  const Decl *d = &decls[i];
  put_head(out, decls, i);
  put_fields(out, d->params, d->param_count, &ctx);
  if (d->index != NULL) {
    put_str(out, " : ");
    put_term(out, d->index, LEVEL_TERM, ctx);
  }
  put_str(out, " :=");
  for (size_t k = 0; k < d->ctor_count; k++) {
    put_str(out, k == 0 ? " " : broken ? "\n  | " : " | ");
    put_ctor(out, &d->ctors[k], ctx);
  }
  if (d->footprint != NULL) put_footprint(out, d->footprint, broken);
}

/* `keyspace Space : T`: a keyspace line never breaks. */
static void put_keyspace(FmtText *out, const Decl *decls, size_t i, FmtCtx ctx) {
  put_head(out, decls, i);
  put_str(out, " : ");
  put_term(out, decls[i].type, LEVEL_TERM, ctx);
}

/* A `get` or `let` name shadows in *CTX for the later items. */
static void put_step_item(FmtText *out, const StepItem *it, FmtCtx *ctx) {
  switch (it->kind) {
    case STEP_GET:
      put_str(out, "get ");
      put_str(out, it->name);
      put_str(out, " := ");
      put_keypat(out, &it->pat);
      ctx->shadow |= shadow_bit(it->name);
      break;
    case STEP_LET:
      put_str(out, "let ");
      put_str(out, it->name);
      put_str(out, " := ");
      put_term(out, it->term, LEVEL_TERM, *ctx);
      ctx->shadow |= shadow_bit(it->name);
      break;
    case STEP_SET:
      put_str(out, "set ");
      put_keypat(out, &it->pat);
      put_str(out, " := ");
      put_term(out, it->term, LEVEL_TERM, *ctx);
      break;
  }
}

/* 1 when the items of S have more than one kind: the step breaks, with
   one run of one kind on each line (Q-S12-3). */
static int step_multi_phase(const StepDecl *s) {
  for (size_t k = 1; k < s->item_count; k++) {
    if (s->items[k].kind != s->items[k - 1].kind) return 1;
  }
  return 0;
}

/* Items A to B - 1 of S, one run of one kind (read `get`, decide `let`,
   write `set`), at a 2-space indent: on one line when it fits in
   FMT_WIDTH, else one item on each line. An item before the last item of
   the step ends with `,`. */
static void put_phase(FmtText *out, const StepDecl *s, size_t a, size_t b, FmtCtx *ctx) {
  FmtText line;
  FmtCtx after = *ctx;
  fmt_text_init(&line, out->arena);
  put_str(&line, "  ");
  for (size_t k = a; k < b; k++) {
    if (k > a) put_str(&line, ", ");
    put_step_item(&line, &s->items[k], &after);
  }
  if (b < s->item_count) put_str(&line, ",");
  out->oom |= line.oom;
  if (line.len <= FMT_WIDTH) {
    put_bytes(out, line.data, line.len);
    put_str(out, "\n");
    *ctx = after;
    return;
  }
  for (size_t k = a; k < b; k++) {
    put_str(out, "  ");
    put_step_item(out, &s->items[k], ctx);
    put_str(out, k + 1 < s->item_count ? ",\n" : "\n");
  }
}

/* BROKEN: the items go on the lines of their runs (put_phase), in source
   order. The binder shadows in the items. */
static void put_step(FmtText *out, const Decl *decls, size_t i, int broken, FmtCtx ctx) {
  const StepDecl *s = decls[i].step;
  size_t a = 0;
  put_head(out, decls, i);
  put_str(out, " ");
  put_str(out, s->binder);
  put_str(out, " := [");
  ctx.shadow |= shadow_bit(s->binder);
  for (size_t k = 0; !broken && k < s->item_count; k++) {
    put_str(out, k > 0 ? ", " : "");
    put_step_item(out, &s->items[k], &ctx);
  }
  if (broken && s->item_count > 0) put_str(out, "\n");
  while (broken && a < s->item_count) {
    size_t b = a + 1;
    while (b < s->item_count && s->items[b].kind == s->items[a].kind) b++;
    put_phase(out, s, a, b, &ctx);
    a = b;
  }
  put_str(out, "]");
}

static void put_decl(FmtText *out, const Decl *decls, size_t i, int broken, FmtCtx ctx) {
  switch (decls[i].kind) {
    case DECL_DEF:
    case DECL_AXIOM:
      put_def(out, decls, i, broken, ctx);
      break;
    case DECL_FAMILY:
    case DECL_COFAMILY:
      put_family(out, decls, i, broken, ctx);
      break;
    case DECL_KEYSPACE:
      put_keyspace(out, decls, i, ctx);
      break;
    case DECL_STEP:
      put_step(out, decls, i, broken, ctx);
      break;
  }
}

/* The sugar names that declaration D adds to the module scope: its name
   and its constructor names. A step name is its family: no new name. */
static unsigned decl_bits(const Decl *d) {
  unsigned bits = 0;
  if (d->kind == DECL_STEP) return 0;
  bits = shadow_bit(d->name);
  for (size_t k = 0; k < d->ctor_count; k++) bits |= shadow_bit(d->ctors[k].name);
  return bits;
}

/* The module context of declaration I. BEFORE holds the names of the
   declarations before I. The names of I and of its block (a mutual block
   sees all of its sorts) are added: a name that can shadow keeps the
   prefix form, which is always safe. */
static FmtCtx module_ctx(const Decl *decls, size_t i, unsigned before) {
  FmtCtx ctx;
  size_t first = decls[i].block_first;
  ctx.shadow = before | decl_bits(&decls[i]);
  ctx.stop_footprint = 0;
  for (size_t j = first; j < first + decls[first].block_count; j++) ctx.shadow |= decl_bits(&decls[j]);
  return ctx;
}

/* The names of the declarations before I (module_ctx). */
static unsigned bits_before(const Decl *decls, size_t i) {
  unsigned bits = 0;
  for (size_t j = 0; j < i; j++) bits |= decl_bits(&decls[j]);
  return bits;
}

/* A step with more than one kind of item always breaks (Q-S12-3). */
static void fmt_decl_ctx(FmtText *out, const Decl *decls, size_t i, FmtCtx ctx) {
  FmtText flat;
  int multi = decls[i].kind == DECL_STEP && step_multi_phase(decls[i].step);
  fmt_text_init(&flat, out->arena);
  put_decl(&flat, decls, i, 0, ctx);
  out->oom |= flat.oom;
  if (flat.len <= FMT_WIDTH && !multi) {
    put_bytes(out, flat.data, flat.len);
  } else {
    put_decl(out, decls, i, 1, ctx);
  }
}

void fmt_decl(FmtText *out, const Decl *decls, size_t i) {
  fmt_decl_ctx(out, decls, i, module_ctx(decls, i, bits_before(decls, i)));
}

static void put_comment(FmtText *out, const Comment *c) {
  put_bytes(out, c->text, c->len);
  put_str(out, "\n");
}

static void fmt_region_ctx(FmtText *out, const Decl *decls, size_t i, const TokenList *toks, size_t *next_comment, unsigned before) {
  if (i > 0 && decls[i].block_first == i) put_str(out, "\n");
  while (*next_comment < toks->comment_count && toks->comments[*next_comment].line <= decls[i].comment_end_line) {
    put_comment(out, &toks->comments[*next_comment]);
    (*next_comment)++;
  }
  fmt_decl_ctx(out, decls, i, module_ctx(decls, i, before));
  put_str(out, "\n");
}

void fmt_region(FmtText *out, const Decl *decls, size_t i, const TokenList *toks, size_t *next_comment) {
  fmt_region_ctx(out, decls, i, toks, next_comment, bits_before(decls, i));
}

void fmt_tail(FmtText *out, size_t decl_count, const TokenList *toks, size_t next_comment) {
  if (decl_count > 0 && next_comment < toks->comment_count) put_str(out, "\n");
  for (size_t k = next_comment; k < toks->comment_count; k++) put_comment(out, &toks->comments[k]);
}

/* BEFORE grows by one declaration at a time: the module scope costs one
   pass. */
int fmt_program(FmtText *out, const Decl *decls, size_t count, const TokenList *toks) {
  size_t next_comment = 0;
  unsigned before = 0;
  for (size_t i = 0; i < count; i++) {
    fmt_region_ctx(out, decls, i, toks, &next_comment, before);
    before |= decl_bits(&decls[i]);
  }
  fmt_tail(out, count, toks, next_comment);
  return !out->oom;
}

int fmt_validate(const FmtText *out, const char *source, Diag *diag) {
  if (out->len > SOURCE_MAX_BYTES)
    return diag_fail(diag, "FMT_SIZE", NULL, "%s: canonical text is larger than %zu bytes", source, SOURCE_MAX_BYTES);
  TokenList toks = {0};
  DeclList decls = {0};
  Diag parsed;
  diag_init(&parsed);
  const char *text = out->data == NULL ? "" : out->data;
  if (!lex_source(out->arena, "canonical text", text, out->len, &toks, &parsed)
      || !parse_source(out->arena, "canonical text", ORIGIN_PROGRAM, &toks, &decls, &parsed))
    return diag_fail(diag, parsed.code, parsed.def, "%s: cannot emit canonical text: %s", source, parsed.msg);
  return 1;
}
