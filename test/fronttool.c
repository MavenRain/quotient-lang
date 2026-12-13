/* Domain declaration regressions use the same parser and checker as langc. */
#include <stdio.h>
#include <string.h>

#include "front/check.h"
#include "front/front.h"
#include "front/json.h"
#include "front/lexer.h"
#include "front/parser.h"

/* checked parses TEXT with ORIGIN and checks it in MODE. A domain row is
   trusted text in kit mode; a guest row (orbit-lang S3) is program text in
   guest mode. */
static int checked_in(const char *domain_text, const char *text, Origin origin, CheckMode mode, const char *want) {
  Arena arena;
  Diag diag;
  TokenList tokens = {0};
  DeclList decls = {0};
  Machine machine;
  arena_init(&arena, (size_t)1 << 24);
  diag_init(&diag);
  int ok = domain_text == NULL
    || (lex_source(&arena, "test-prelude", domain_text, strlen(domain_text), &tokens, &diag)
        && parse_source(&arena, "test-prelude", ORIGIN_DOMAIN, &tokens, &decls, &diag));
  ok = ok && lex_source(&arena, "test-domain", text, strlen(text), &tokens, &diag)
    && parse_source(&arena, "test-domain", origin, &tokens, &decls, &diag)
    && check_program(&arena, &decls, &machine, &diag, mode);
  int passed = want == NULL ? ok : !ok && diag.code != NULL && strcmp(diag.code, want) == 0;
  if (passed && want == NULL && machine.has_state) {
    const CtorInfo *ci = &machine.ctors[machine.families[machine.state_family].first_ctor];
    for (uint32_t i = 0; i < ci->field_count; i++)
      passed &= eval_core(&machine, NULL, ci->fields[i].type) != NULL;
  }
  if (!passed) {
    fprintf(stderr, "FAIL %s: wanted %s, got %s: %s\n", mode == CHECK_KIT ? "domain" : "guest",
            want == NULL ? "ok" : want, ok ? "ok" : diag.code == NULL ? "no diagnostic" : diag.code, text);
  }
  arena_release(&arena);
  return passed;
}

static int checked(const char *text, Origin origin, CheckMode mode, const char *want) {
  return checked_in(NULL, text, origin, mode, want);
}

static int law_guest(const char *text, const char *want) {
  return checked_in(
    "family Size := sz0 | szS (szPred : Size)\n"
    "family Trunc1 (A : Type 0) := trunc1 (trunc1Of : A)\n"
    "  | squash1 (squash1X : Trunc1 A) (squash1Y : Trunc1 A) (i : I) [ ~i -> squash1X, i -> squash1Y ]\n"
    "sealed family Sl (A : Type 0) := slEta (slOf : A)\n"
    "law def slOut : (A : Type 0) -> Sl A -> A := fun A c => fold (fun a => a) c\n",
    text, ORIGIN_PROGRAM, CHECK_GUEST, want);
}

static int domain(const char *text, const char *want) {
  return checked(text, ORIGIN_DOMAIN, CHECK_KIT, want);
}

static int guest(const char *text, const char *want) {
  return checked(text, ORIGIN_PROGRAM, CHECK_GUEST, want);
}

static int normal_roundtrip_in(const char *domain_text, const char *type, const char *body) {
  char source[4096];
  char normal[2048];
  Arena arena;
  Diag diag;
  TokenList tokens = {0};
  DeclList decls = {0};
  Machine machine;
  snprintf(source, sizeof source, "%s\ndef value : %s := %s", domain_text, type, body);
  arena_init(&arena, (size_t)1 << 24);
  diag_init(&diag);
  int ok = lex_source(&arena, "test-roundtrip", source, strlen(source), &tokens, &diag)
    && parse_source(&arena, "test-roundtrip", ORIGIN_DOMAIN, &tokens, &decls, &diag)
    && check_program(&arena, &decls, &machine, &diag, CHECK_KIT);
  if (ok)
    ok = value_print(&machine, NULL, 0, def_value(&machine, 0), normal, sizeof normal);
  if (!ok) {
    fputs("FAIL normal roundtrip: ", stderr);
    diag_print(&diag, stderr);
  }
  arena_release(&arena);
  if (!ok)
    return 0;
  snprintf(source, sizeof source, "%s\ndef value : %s := %s", domain_text, type, normal);
  return domain(source, NULL);
}

static int normal_roundtrip(const char *type, const char *body) {
  return normal_roundtrip_in("", type, body);
}

static int len_roundtrip(const char *type, const char *body) {
  return normal_roundtrip_in(
    "family FreeMon (A : Type 0) := fmEta (fmEtaOf : A) | fmUnit\n"
    "  | fmSquash (fmFrom : FreeMon A) (fmTo : FreeMon A)"
    " (fmPathL : Path (FreeMon A) fmFrom fmTo) (fmPathR : Path (FreeMon A) fmFrom fmTo) (i : I) (j : I)\n"
    "    [ ~i -> fmPathL @ j, i -> fmPathR @ j, ~j -> fmFrom, j -> fmTo ]\n",
    type, body);
}

static int internal_print_refused(const char *type, const char *body) {
  char source[512];
  Arena arena;
  Diag diag;
  TokenList tokens = {0};
  DeclList decls = {0};
  Machine machine;
  FILE *out = tmpfile();
  FILE *err = tmpfile();
  int ok;
  snprintf(source, sizeof source,
    "cofamily Strm (A : Type 0) := strmCorec (strmHead : A) (strmTail : Strm A)\n"
    "def value : %s := %s\n", type, body);
  if (out == NULL || err == NULL) {
    if (out != NULL) fclose(out);
    if (err != NULL) fclose(err);
    return 0;
  }
  arena_init(&arena, (size_t)1 << 24);
  diag_init(&diag);
  ok = lex_source(&arena, "test-internal-print", source, strlen(source), &tokens, &diag)
    && parse_source(&arena, "test-internal-print", ORIGIN_DOMAIN, &tokens, &decls, &diag)
    && check_program(&arena, &decls, &machine, &diag, CHECK_KIT);
  ok = ok && eval_command(&machine, "value", NULL, 0, out, err) == 1
    && diag.code != NULL && strcmp(diag.code, "EVAL_PRINT") == 0
    && ftell(out) == 0;
  if (!ok) fputs("FAIL generated cofamily names must not print as source\n", stderr);
  fclose(out);
  fclose(err);
  arena_release(&arena);
  return ok;
}


/* S13 u2 unit tests for spans, fixes, refusal hints, and progress counts. */
static int span_eq(Span a, int line, int col, int end_line, int end_col) {
  return a.line == line && a.col == col && a.end_line == end_line && a.end_col == end_col;
}

static int fix_offset_u2(const char *text, size_t len, int line, int col, size_t *at) {
  int l = 1;
  int c = 1;
  size_t i;
  for (i = 0; i < len && (l != line || c != col); i++) {
    if (l == line && text[i] == '\n') return 0;
    int newline = text[i] == '\n';
    l += newline;
    c = newline ? 1 : c + 1;
  }
  *at = i;
  return l == line && c == col;
}

static int apply_fix_u2(const char *text, Span sp, const char *fix, char *out, size_t cap) {
  size_t len = strlen(text);
  size_t flen = strlen(fix);
  size_t from = 0;
  size_t to = 0;
  if (!fix_offset_u2(text, len, sp.line, sp.col, &from)
      || !fix_offset_u2(text, len, sp.end_line, sp.end_col, &to)
      || to < from || from + flen + (len - to) >= cap) {
    return 0;
  }
  memcpy(out, text, from);
  memcpy(out + from, fix, flen);
  memcpy(out + from + flen, text + to, len - to + 1u);
  return 1;
}

static int test_diag_fix_reset(void) {
  Diag diag;
  int ok;
  diag_init(&diag);
  diag_fix(&diag, span_make(1, 2, 1, 5), "x");
  diag_fail_at(&diag, span_make(1, 1, 1, 6), "TYPE_MISMATCH", "d", "first");
  ok = diag.set == 1 && diag.fix_set == 1 && diag.fix_next == 0
    && span_eq(diag.span, 1, 1, 1, 6)
    && span_eq(diag.fix_span, 1, 2, 1, 5)
    && strcmp(diag.fix, "x") == 0;
  diag_fix(&diag, span_make(2, 1, 2, 3), "y");
  ok = ok && diag.fix_next == 0 && strcmp(diag.fix, "x") == 0;
  diag.set = 0;
  diag_fail(&diag, "HIT_INDEX", NULL, "second");
  ok = ok && diag.fix_set == 0 && strcmp(diag.code, "HIT_INDEX") == 0
    && span_eq(diag.span, 0, 0, 0, 0);
  diag.set = 0;
  diag_fix(&diag, span_make(3, 1, 3, 2), NULL);
  diag_fail(&diag, "OOM", NULL, "third");
  ok = ok && diag.fix_set == 0 && strcmp(diag.code, "OOM") == 0;
  if (!ok) fprintf(stderr, "FAIL test_diag_fix_reset: fix_set=%d code=%s\n", diag.fix_set, diag.code ? diag.code : "null");
  return ok;
}

static int test_lex_parse_spans(void) {
  int passed = 1;
  Arena arena;
  Diag diag;
  TokenList toks = {0};
  DeclList decls = {0};
  char fixed[256];
  char deep[1200];

  /* 1. LEX_NAT_RANGE (no fix) */
  {
    const char *src = "def n : Nat := 18446744073709551616";
    arena_init(&arena, (size_t)1 << 20);
    diag_init(&diag);
    int ok = !lex_source(&arena, "t", src, strlen(src), &toks, &diag)
      && diag.code != NULL && strcmp(diag.code, "LEX_NAT_RANGE") == 0
      && span_eq(diag.span, 1, 16, 1, 36) && diag.fix_set == 0;
    if (!ok) fprintf(stderr, "FAIL test_lex_parse_spans: nat_range code=%s span=%d:%d-%d:%d fix=%d\n",
                     diag.code ? diag.code : "null", diag.span.line, diag.span.col, diag.span.end_line, diag.span.end_col, diag.fix_set);
    passed &= ok;
    arena_release(&arena);
  }

  /* 2. LEX_CHAR after Nat (empty fix) */
  {
    const char *src = "def n : Nat := 7a";
    arena_init(&arena, (size_t)1 << 20);
    diag_init(&diag);
    int ok = !lex_source(&arena, "t", src, strlen(src), &toks, &diag)
      && diag.code != NULL && strcmp(diag.code, "LEX_CHAR") == 0
      && span_eq(diag.span, 1, 17, 1, 18)
      && diag.fix_set == 1 && span_eq(diag.fix_span, 1, 17, 1, 18)
      && strcmp(diag.fix, "") == 0
      && apply_fix_u2(src, diag.fix_span, diag.fix, fixed, sizeof fixed);
    if (ok) {
      diag_init(&diag);
      ok = lex_source(&arena, "t", fixed, strlen(fixed), &toks, &diag);
    }
    if (!ok) fprintf(stderr, "FAIL test_lex_parse_spans: after_nat code=%s span=%d:%d-%d:%d fix=%d\n",
                     diag.code ? diag.code : "null", diag.span.line, diag.span.col, diag.span.end_line, diag.span.end_col, diag.fix_set);
    passed &= ok;
    arena_release(&arena);
  }

  /* 3. LEX_CHAR bad byte (empty fix) */
  {
    const char *src = "def a : Nat := 1\n#";
    arena_init(&arena, (size_t)1 << 20);
    diag_init(&diag);
    int ok = !lex_source(&arena, "t", src, strlen(src), &toks, &diag)
      && diag.code != NULL && strcmp(diag.code, "LEX_CHAR") == 0
      && span_eq(diag.span, 2, 1, 2, 2)
      && diag.fix_set == 1 && span_eq(diag.fix_span, 2, 1, 2, 2)
      && strcmp(diag.fix, "") == 0
      && apply_fix_u2(src, diag.fix_span, diag.fix, fixed, sizeof fixed);
    if (ok) {
      diag_init(&diag);
      ok = lex_source(&arena, "t", fixed, strlen(fixed), &toks, &diag);
    }
    if (!ok) fprintf(stderr, "FAIL test_lex_parse_spans: bad_byte code=%s span=%d:%d-%d:%d fix=%d\n",
                     diag.code ? diag.code : "null", diag.span.line, diag.span.col, diag.span.end_line, diag.span.end_col, diag.fix_set);
    passed &= ok;
    arena_release(&arena);
  }

  /* 4. PARSE_EXPECT token span */
  {
    const char *src = "def bad\n  Nat := 0";
    memset(&decls, 0, sizeof decls);
    arena_init(&arena, (size_t)1 << 20);
    diag_init(&diag);
    int ok = lex_source(&arena, "t", src, strlen(src), &toks, &diag)
      && !parse_source(&arena, "t", ORIGIN_PROGRAM, &toks, &decls, &diag)
      && diag.code != NULL && strcmp(diag.code, "PARSE_EXPECT") == 0
      && span_eq(diag.span, 2, 3, 2, 6) && diag.fix_set == 0;
    if (!ok) fprintf(stderr, "FAIL test_lex_parse_spans: parse_expect code=%s span=%d:%d-%d:%d\n",
                     diag.code ? diag.code : "null", diag.span.line, diag.span.col, diag.span.end_line, diag.span.end_col);
    passed &= ok;
    arena_release(&arena);
  }

  /* 5. PARSE_DEPTH token span */
  {
    size_t pos = strlen("def d : I := ");
    memcpy(deep, "def d : I := ", pos);
    memset(deep + pos, '~', 1000u);
    pos += 1000u;
    memcpy(deep + pos, "i0", 3u);
    memset(&decls, 0, sizeof decls);
    arena_init(&arena, (size_t)1 << 22);
    diag_init(&diag);
    int ok = lex_source(&arena, "t", deep, strlen(deep), &toks, &diag)
      && !parse_source(&arena, "t", ORIGIN_PROGRAM, &toks, &decls, &diag)
      && diag.code != NULL && strcmp(diag.code, "PARSE_DEPTH") == 0
      && span_eq(diag.span, 1, 1014, 1, 1016) && diag.fix_set == 0;
    if (!ok) fprintf(stderr, "FAIL test_lex_parse_spans: parse_depth code=%s span=%d:%d-%d:%d\n",
                     diag.code ? diag.code : "null", diag.span.line, diag.span.col, diag.span.end_line, diag.span.end_col);
    passed &= ok;
    arena_release(&arena);
  }

  return passed;
}

static int decl_span_check(const Decl *d, int l, int c, int el, int ec,
                           int tl, int tc, int tel, int tec, int cel) {
  return d->line == l && d->col == c && d->end_line == el && d->end_col == ec
    && d->type_line == tl && d->type_col == tc && d->type_end_line == tel && d->type_end_col == tec
    && d->comment_end_line == cel;
}

static int test_decl_spans(void) {
  const char *src = "def id : Unit -> Unit := fun x => x\naxiom ax : Unit\nkeyspace Bal : Size -> Key\nfamily Pay := mk (from : Size) footprint b reads [Bal(b.from)] writes [Bal(b.from)]\nstep Pay p := [get x := Bal(p.from), set Bal(p.from) := x]\nfamily Even := ez | es (p : Odd)\nand Odd := os (q : Even)\ndef a : Unit := unit def b : Unit := unit\ndef m : Unit ->\n  Unit := fun x => x\n";
  Arena arena;
  Diag diag;
  TokenList toks = {0};
  DeclList decls = {0};
  int ok;
  arena_init(&arena, (size_t)1 << 20);
  diag_init(&diag);
  ok = lex_source(&arena, "t", src, strlen(src), &toks, &diag)
    && parse_source(&arena, "t", ORIGIN_DOMAIN, &toks, &decls, &diag)
    && decls.count == 10u;
  if (ok) {
    ok &= decl_span_check(&decls.items[0], 1, 1, 1, 36, 1, 10, 1, 22, 1);
    ok &= decl_span_check(&decls.items[1], 2, 1, 2, 16, 2, 12, 2, 16, 2);
    ok &= decl_span_check(&decls.items[2], 3, 1, 3, 27, 3, 16, 3, 27, 3);
    ok &= decl_span_check(&decls.items[3], 4, 1, 4, 84, 0, 0, 0, 0, 4);
    ok &= decl_span_check(&decls.items[4], 5, 1, 5, 59, 0, 0, 0, 0, 5);
    ok &= decl_span_check(&decls.items[5], 6, 1, 6, 33, 0, 0, 0, 0, 6) && decls.items[5].block_count == 2u;
    ok &= decl_span_check(&decls.items[6], 7, 1, 7, 25, 0, 0, 0, 0, 7) && decls.items[6].block_count == 2u;
    ok &= decl_span_check(&decls.items[7], 8, 1, 8, 21, 8, 9, 8, 13, 7);
    ok &= decl_span_check(&decls.items[8], 8, 22, 8, 42, 8, 30, 8, 34, 8);
    ok &= decl_span_check(&decls.items[9], 9, 1, 10, 21, 9, 9, 10, 7, 10);
  }
  if (!ok) fprintf(stderr, "FAIL test_decl_spans: count=%lu code=%s\n",
                   (unsigned long)decls.count, diag.code ? diag.code : "ok");
  arena_release(&arena);
  return ok;
}

static int run_front_check(const char *src, CheckMode mode, Diag *diag) {
  Arena arena;
  DeclList decls = {0};
  Machine machine;
  int ok;
  arena_init(&arena, (size_t)1 << 28);
  diag_init(diag);
  ok = front_load(&arena, "test-u2", src, strlen(src), &decls, diag)
    && check_program(&arena, &decls, &machine, diag, mode);
  arena_release(&arena);
  return ok;
}

static int test_check_fixes(void) {
  int passed = 1;
  Diag diag;
  char fixed[1024];

  /* 1. REFUSE_CELL: List -> FreeMon, nil -> no fix */
  {
    const char *src = "def bad : Type 0 := List Size\n";
    int ok = !run_front_check(src, CHECK_GUEST, &diag)
      && diag.code != NULL && strcmp(diag.code, "REFUSE_CELL") == 0
      && span_eq(diag.span, 1, 1, 1, 30)
      && diag.fix_set == 1 && span_eq(diag.fix_span, 1, 21, 1, 25)
      && strcmp(diag.fix, "FreeMon") == 0
      && apply_fix_u2(src, diag.fix_span, diag.fix, fixed, sizeof fixed)
      && run_front_check(fixed, CHECK_GUEST, &diag);
    if (!ok) fprintf(stderr, "FAIL test_check_fixes: cell_list code=%s fix=%d text=%s\n",
                     diag.code ? diag.code : "ok", diag.fix_set, diag.fix);
    passed &= ok;
  }
  {
    const char *src = "def bad : Unit := nil Size\n";
    int ok = !run_front_check(src, CHECK_GUEST, &diag)
      && diag.code != NULL && strcmp(diag.code, "REFUSE_CELL") == 0
      && span_eq(diag.span, 1, 1, 1, 27) && diag.fix_set == 0;
    if (!ok) fprintf(stderr, "FAIL test_check_fixes: cell_nil code=%s fix=%d\n",
                     diag.code ? diag.code : "ok", diag.fix_set);
    passed &= ok;
  }

  /* 2. REFUSE_SIG: Asset slot -> Type 0 */
  {
    const char *src = "def Asset : Unit := unit\n";
    int ok = !run_front_check(src, CHECK_GUEST, &diag)
      && diag.code != NULL && strcmp(diag.code, "REFUSE_SIG") == 0
      && span_eq(diag.span, 1, 1, 1, 25)
      && diag.fix_set == 1 && span_eq(diag.fix_span, 1, 13, 1, 17)
      && strcmp(diag.fix, "Type 0") == 0
      && apply_fix_u2(src, diag.fix_span, diag.fix, fixed, sizeof fixed);
    if (ok) {
      ok = !run_front_check(fixed, CHECK_GUEST, &diag)
        && diag.code != NULL && strcmp(diag.code, "TYPE_MISMATCH") == 0;
    }
    if (!ok) fprintf(stderr, "FAIL test_check_fixes: sig_asset code=%s fix=%d text=%s\n",
                     diag.code ? diag.code : "ok", diag.fix_set, diag.fix);
    passed &= ok;
  }

  /* 3. REFUSE_SIG: 10 SIG_PROGRAM reps; each replacement type re-parses as a def type */
  {
    static const char *const reps[][2] = {
      {"valZero", "Val"},
      {"nodeEq", "Node -> Node -> Sum Unit Unit"},
      {"quorum", "Pfin Node -> Sum Unit Unit"},
      {"signs", "Node -> Body -> Sig -> Sum Unit Unit"},
      {"storeLeaf", "Key -> Val -> Digest"},
      {"outRefEq", "OutRef -> OutRef -> Flag"},
      {"outRefEqRefl", "(x : OutRef) -> Path Flag (outRefEq x x) flagYes"},
      {"sigIsSet", "isSet Sig"},
      {"sigUnitL", "(x : Sig) -> Path Sig (sigMul sigOne x) x"},
      {"witnessOk", "Body -> Witness -> Sum Unit Unit"}
    };
    size_t i;
    for (i = 0; i < sizeof reps / sizeof reps[0]; i++) {
      char src[256];
      int nlen = (int)strlen(reps[i][0]);
      int decl_end = 20 + nlen;
      int type_col = 8 + nlen;
      int type_end = 12 + nlen;
      int ok;
      snprintf(src, sizeof src, "def %s : Unit := unit\n", reps[i][0]);
      ok = !run_front_check(src, CHECK_GUEST, &diag)
        && diag.code != NULL && strcmp(diag.code, "REFUSE_SIG") == 0
        && span_eq(diag.span, 1, 1, 1, decl_end)
        && diag.fix_set == 1 && span_eq(diag.fix_span, 1, type_col, 1, type_end)
        && strcmp(diag.fix, reps[i][1]) == 0
        && apply_fix_u2(src, diag.fix_span, diag.fix, fixed, sizeof fixed);
      if (ok) {
        Arena arena;
        TokenList toks = {0};
        DeclList decls = {0};
        Diag pdiag;
        arena_init(&arena, (size_t)1 << 20);
        diag_init(&pdiag);
        ok = lex_source(&arena, "fix", fixed, strlen(fixed), &toks, &pdiag)
          && parse_source(&arena, "fix", ORIGIN_PROGRAM, &toks, &decls, &pdiag)
          && decls.count == 1u && decls.items[0].kind == DECL_DEF && decls.items[0].type != NULL;
        arena_release(&arena);
      }
      if (!ok) fprintf(stderr, "FAIL test_check_fixes: sig_rep %s code=%s fix=%d text=%s\n",
                       reps[i][0], diag.code ? diag.code : "ok", diag.fix_set, diag.fix);
      passed &= ok;
    }
  }

  /* 4. REFUSE_SIG without fix: asset_first_order and kernel_sig */
  {
    const char *src = "def Asset : Type 0 := Size -> Size\n";
    int ok = !run_front_check(src, CHECK_GUEST, &diag)
      && diag.code != NULL && strcmp(diag.code, "REFUSE_SIG") == 0
      && span_eq(diag.span, 1, 1, 1, 35) && diag.fix_set == 0;
    if (!ok) fprintf(stderr, "FAIL test_check_fixes: asset_first_order code=%s fix=%d\n",
                     diag.code ? diag.code : "ok", diag.fix_set);
    passed &= ok;
  }
  {
    const char *src = "def Store : Type 0 := Size\n";
    int ok = !run_front_check(src, CHECK_GUEST, &diag)
      && diag.code != NULL && strcmp(diag.code, "REFUSE_SIG") == 0
      && span_eq(diag.span, 1, 1, 1, 27) && diag.fix_set == 0;
    if (!ok) fprintf(stderr, "FAIL test_check_fixes: kernel_sig code=%s fix=%d\n",
                     diag.code ? diag.code : "ok", diag.fix_set);
    passed &= ok;
  }

  /* 5. REFUSE_STATE second state -> empty fix deletes second state */
  {
    const char *src = "state State := makeState (owner : Flag)\nstate State := makeState (held : Nat)\n";
    int ok = !run_front_check(src, CHECK_KIT, &diag)
      && diag.code != NULL && strcmp(diag.code, "REFUSE_STATE") == 0
      && span_eq(diag.span, 2, 1, 2, 38)
      && diag.fix_set == 1 && span_eq(diag.fix_span, 2, 1, 2, 38)
      && strcmp(diag.fix, "") == 0
      && apply_fix_u2(src, diag.fix_span, diag.fix, fixed, sizeof fixed)
      && run_front_check(fixed, CHECK_KIT, &diag);
    if (!ok) fprintf(stderr, "FAIL test_check_fixes: state2 code=%s span=%d:%d-%d:%d fix=%d\n",
                     diag.code ? diag.code : "ok", diag.span.line, diag.span.col, diag.span.end_line, diag.span.end_col, diag.fix_set);
    passed &= ok;
  }

  /* 6. REFUSE_STEP second step -> empty fix deletes second step */
  {
    const char *src = "def Val : Type 0 := Size\nkeyspace Bal : Size -> Key\nfamily Pay := mk (from : Size) footprint b reads [Bal(b.from)] writes [Bal(b.from)]\nstep Pay p := [get x := Bal(p.from), set Bal(p.from) := x]\nstep Pay p := [get x := Bal(p.from), set Bal(p.from) := x]\n";
    int ok = !run_front_check(src, CHECK_GUEST, &diag)
      && diag.code != NULL && strcmp(diag.code, "REFUSE_STEP") == 0
      && span_eq(diag.span, 5, 1, 5, 59)
      && diag.fix_set == 1 && span_eq(diag.fix_span, 5, 1, 5, 59)
      && strcmp(diag.fix, "") == 0
      && apply_fix_u2(src, diag.fix_span, diag.fix, fixed, sizeof fixed)
      && run_front_check(fixed, CHECK_GUEST, &diag);
    if (!ok) fprintf(stderr, "FAIL test_check_fixes: step2 code=%s span=%d:%d-%d:%d fix=%d\n",
                     diag.code ? diag.code : "ok", diag.span.line, diag.span.col, diag.span.end_line, diag.span.end_col, diag.fix_set);
    passed &= ok;
  }

  return passed;
}

static int test_refuse_hints(void) {
  static const char *const codes[] = {
    "REFUSE_APPEND", "REFUSE_AXIOM", "REFUSE_BAG_NONCOMM", "REFUSE_CELL",
    "REFUSE_COMMUTE", "REFUSE_DATA", "REFUSE_EQ_UNDECIDABLE",
    "REFUSE_FOOTPRINT_DYNAMIC", "REFUSE_FOOTPRINT_PHASE", "REFUSE_FOOTPRINT_READ",
    "REFUSE_FOOTPRINT_SHAPE", "REFUSE_FOOTPRINT_WRITE", "REFUSE_HISTORY_WRITE",
    "REFUSE_KEYSPACE", "REFUSE_KIT", "REFUSE_LAW", "REFUSE_MAP", "REFUSE_NAME",
    "REFUSE_NOT_IN_DESIGN", "REFUSE_OVERFLOW", "REFUSE_PARTIAL", "REFUSE_REC",
    "REFUSE_SIG", "REFUSE_STATE", "REFUSE_STEP", "REFUSE_TIME",
    "REFUSE_WITNESS_READ"
  };
  static const char *const non_refuse[] = {
    NULL, "TYPE_MISMATCH", "LEX_CHAR", "PARSE_EXPECT", "NAME_UNKNOWN", "OOM",
    "", "REFUSE_UNKNOWN"
  };
  int passed = 1;
  size_t i;
  for (i = 0; i < sizeof codes / sizeof codes[0]; i++) {
    const char *h = refuse_hint(codes[i]);
    int ok = h != NULL && h[0] != '\0';
    size_t j;
    for (j = 0; ok && h[j] != '\0'; j++) {
      unsigned char ch = (unsigned char)h[j];
      if (ch < 0x20u || ch > 0x7eu) ok = 0;
    }
    if (!ok) fprintf(stderr, "FAIL test_refuse_hints: missing or non-ASCII hint for %s\n", codes[i]);
    passed &= ok;
  }
  for (i = 0; i < sizeof non_refuse / sizeof non_refuse[0]; i++) {
    if (refuse_hint(non_refuse[i]) != NULL) {
      fprintf(stderr, "FAIL test_refuse_hints: expected NULL for %s\n", non_refuse[i] ? non_refuse[i] : "NULL");
      passed = 0;
    }
  }
  return passed;
}

static int test_refuse_law_guest(void) {
  const char *src = "def Key : Type 0 := Size\ndef Val : Type 0 := Size\ndef Digest : Type 0 := Size\ndef storeLeaf : Key -> Val -> Digest := fun (k : Key) (v : Val) => sz0\ndef nodeDigest : Digest -> Digest -> Digest := fun (a : Digest) (b : Digest) => sz0\ndef emptyDigest : Digest := sz0\ndef bad : (a : Digest) -> (b : Digest) -> (c : Digest) -> (d : Digest) -> Path Digest (nodeDigest a b) (nodeDigest c d) -> Prod (Path Digest a c) (Path Digest b d) := nodeDigestInj\n";
  Arena arena;
  Diag diag;
  DeclList decls = {0};
  Machine machine;
  CheckProgress prog;
  int ok;
  arena_init(&arena, (size_t)1 << 24);
  diag_init(&diag);
  ok = front_load(&arena, "test-law", src, strlen(src), &decls, &diag)
    && !check_program_progress(&arena, &decls, &machine, &diag, CHECK_GUEST, &prog)
    && diag.code != NULL && strcmp(diag.code, "REFUSE_LAW") == 0
    && strcmp(diag.def, "bad") == 0
    && span_eq(diag.span, 7, 1, 7, 181)
    && diag.fix_set == 0
    && refuse_hint("REFUSE_LAW") != NULL
    && prog.parsed == 7 && prog.typed == 6
    && prog.laws_discharged == 0 && prog.laws_total == 0;
  if (!ok) fprintf(stderr, "FAIL test_refuse_law_guest: code=%s def=%s span=%d:%d-%d:%d parsed=%d typed=%d\n",
                   diag.code ? diag.code : "ok", diag.def,
                   diag.span.line, diag.span.col, diag.span.end_line, diag.span.end_col,
                   prog.parsed, prog.typed);
  arena_release(&arena);
  return ok;
}

static int test_progress(void) {
  int passed = 1;

  /* 1. Valid program with Path law + Trunc1 non-law */
  {
    const char *src =
      "def x : Size := sz0\n"
      "def law1 : (a : Size) -> Path Size a a := fun a => refl\n"
      "def tr1 : Trunc1 Size := trunc1 Size sz0\n";
    Arena arena;
    Diag diag;
    DeclList decls = {0};
    Machine machine;
    CheckProgress prog;
    arena_init(&arena, (size_t)1 << 24);
    diag_init(&diag);
    int ok = front_load(&arena, "prog-ok", src, strlen(src), &decls, &diag)
      && check_program_progress(&arena, &decls, &machine, &diag, CHECK_GUEST, &prog)
      && prog.parsed == 3 && prog.typed == 3
      && prog.laws_discharged == 1 && prog.laws_total == 1;
    if (!ok) fprintf(stderr, "FAIL test_progress: valid code=%s p=%d t=%d d=%d tot=%d\n",
                     diag.code ? diag.code : "ok", prog.parsed, prog.typed, prog.laws_discharged, prog.laws_total);
    passed &= ok;
    arena_release(&arena);
  }

  /* 2. Failing program followed by syntactic Path law and shadowed Path */
  {
    const char *src = "def ok1 : Size := sz0\ndef bad : Size := unit\ndef laterLaw : (a : Size) -> Path Size a a := fun a => refl\ndef laterShadow : (Path : Type 0) -> Path -> Path := fun Path p => p\n";
    Arena arena;
    Diag diag;
    DeclList decls = {0};
    Machine machine;
    CheckProgress prog;
    arena_init(&arena, (size_t)1 << 24);
    diag_init(&diag);
    int ok = front_load(&arena, "prog-fail", src, strlen(src), &decls, &diag)
      && !check_program_progress(&arena, &decls, &machine, &diag, CHECK_GUEST, &prog)
      && diag.code != NULL && strcmp(diag.code, "TYPE_MISMATCH") == 0
      && span_eq(diag.span, 2, 1, 2, 23)
      && prog.parsed == 4 && prog.typed == 1
      && prog.laws_discharged == 0 && prog.laws_total == 1;
    if (!ok) fprintf(stderr, "FAIL test_progress: fail code=%s p=%d t=%d d=%d tot=%d\n",
                     diag.code ? diag.code : "ok", prog.parsed, prog.typed, prog.laws_discharged, prog.laws_total);
    passed &= ok;
    arena_release(&arena);
  }

  /* 3. Program with front_load splices (ORIGIN_DOMAIN splices ignored) */
  {
    const char *src =
      "def Key : Type 0 := Size\n"
      "def Val : Type 0 := Size\n"
      "def Digest : Type 0 := Size\n"
      "def storeLeaf : Key -> Val -> Digest := fun (k : Key) (v : Val) => sz0\n"
      "def nodeDigest : Digest -> Digest -> Digest := fun (a : Digest) (b : Digest) => sz0\n"
      "def emptyDigest : Digest := sz0\n"
      "def okLaw : (a : Digest) -> (b : Digest) -> (c : Digest) -> (d : Digest) -> "
      "Path Digest (nodeDigest a b) (nodeDigest c d) -> Path Digest a c := "
      "fun a b c d p => first (nodeDigestInj a b c d p)\n";
    Arena arena;
    Diag diag;
    DeclList decls = {0};
    Machine machine;
    CheckProgress prog;
    int saw_splice = 0;
    size_t i;
    arena_init(&arena, (size_t)1 << 24);
    diag_init(&diag);
    int ok = front_load(&arena, "prog-splice", src, strlen(src), &decls, &diag);
    for (i = 0; ok && i < decls.count; i++) {
      if (decls.items[i].origin == ORIGIN_DOMAIN && decls.items[i].name != NULL
          && strcmp(decls.items[i].name, "nodeDigestInj") == 0) {
        saw_splice = 1;
      }
    }
    ok = ok && saw_splice
      && check_program_progress(&arena, &decls, &machine, &diag, CHECK_GUEST, &prog)
      && prog.parsed == 7 && prog.typed == 7
      && prog.laws_discharged == 1 && prog.laws_total == 1;
    if (!ok) fprintf(stderr, "FAIL test_progress: splice saw=%d code=%s p=%d t=%d d=%d tot=%d\n",
                     saw_splice, diag.code ? diag.code : "ok", prog.parsed, prog.typed, prog.laws_discharged, prog.laws_total);
    passed &= ok;
    arena_release(&arena);
  }

  /* 4. Failing 2nd sort in an and block: typed excludes block, span is 2nd sort */
  {
    const char *p0 = "def p0 : Unit := unit\n";
    const char *blk = "family Good := g\nand Bad := b (x : NoSuch)\n";
    const char *p1 = "def p1 : Path Unit unit unit := refl\n";
    Arena arena;
    Diag diag;
    TokenList toks = {0};
    DeclList decls = {0};
    Machine machine;
    CheckProgress prog;
    arena_init(&arena, (size_t)1 << 24);
    diag_init(&diag);
    int ok = lex_source(&arena, "p0", p0, strlen(p0), &toks, &diag)
      && parse_source(&arena, "p0", ORIGIN_PROGRAM, &toks, &decls, &diag)
      && lex_source(&arena, "blk", blk, strlen(blk), &toks, &diag)
      && parse_source(&arena, "blk", ORIGIN_DOMAIN, &toks, &decls, &diag)
      && lex_source(&arena, "p1", p1, strlen(p1), &toks, &diag)
      && parse_source(&arena, "p1", ORIGIN_PROGRAM, &toks, &decls, &diag)
      && !check_program_progress(&arena, &decls, &machine, &diag, CHECK_KIT, &prog)
      && diag.code != NULL && strcmp(diag.code, "NAME_UNKNOWN") == 0
      && strcmp(diag.def, "Bad") == 0
      && span_eq(diag.span, 2, 1, 2, 26)
      && prog.parsed == 2 && prog.typed == 1
      && prog.laws_discharged == 0 && prog.laws_total == 1;
    if (!ok) fprintf(stderr, "FAIL test_progress: and_block code=%s def=%s span=%d:%d-%d:%d p=%d t=%d tot=%d\n",
                     diag.code ? diag.code : "ok", diag.def,
                     diag.span.line, diag.span.col, diag.span.end_line, diag.span.end_col,
                     prog.parsed, prog.typed, prog.laws_total);
    passed &= ok;
    arena_release(&arena);
  }

  /* The checker fits the arena, but evaluating every law type needs more space. */
  {
    char src[8192];
    size_t len = 0u;
    size_t base_bytes = 0u;
    size_t full_bytes = 0u;
    int nlaws = 27;
    int found = 0;
    Arena arena;
    Diag diag;
    DeclList decls = {0};
    Machine machine;
    CheckProgress prog = {0};
    for (; nlaws <= 96; nlaws += 2) {
      len = 0u;
      for (int i = 0; i < nlaws; i++)
        len += (size_t)snprintf(src + len, sizeof src - len,
          "def p%d : (a : Size) -> Path Size a a := fun a => refl\n", i);
      arena_init(&arena, (size_t)1 << 24);
      diag_init(&diag);
      memset(&decls, 0, sizeof decls);
      base_bytes = front_load(&arena, "prog-oom", src, len, &decls, &diag)
        && check_program(&arena, &decls, &machine, &diag, CHECK_GUEST) ? arena.used_bytes : 0u;
      arena_release(&arena);
      arena_init(&arena, (size_t)1 << 24);
      diag_init(&diag);
      memset(&decls, 0, sizeof decls);
      memset(&prog, 0, sizeof prog);
      full_bytes = front_load(&arena, "prog-oom", src, len, &decls, &diag)
        && check_program_progress(&arena, &decls, &machine, &diag, CHECK_GUEST, &prog) ? arena.used_bytes : 0u;
      arena_release(&arena);
      if (base_bytes > 0u && full_bytes > base_bytes) {
        found = 1;
        break;
      }
    }
    arena_init(&arena, found ? base_bytes : (size_t)102 << 16);
    diag_init(&diag);
    memset(&decls, 0, sizeof decls);
    memset(&prog, 0, sizeof prog);
    int ok = found
      && front_load(&arena, "prog-oom", src, len, &decls, &diag)
      && !check_program_progress(&arena, &decls, &machine, &diag, CHECK_GUEST, &prog)
      && diag.code != NULL && strcmp(diag.code, "OOM") == 0
      && prog.typed == nlaws;
    if (!ok) fprintf(stderr, "FAIL test_progress: wanted OOM after all %d checks (found=%d base=%lu full=%lu), got %s (typed=%d laws=%d)\n",
                     nlaws, found, (unsigned long)base_bytes, (unsigned long)full_bytes,
                     diag.code ? diag.code : "ok", prog.typed, prog.laws_discharged);
    passed &= ok;
    arena_release(&arena);
  }

  return passed;
}


/* S13 u4 (Q-S13-4 (a)): `fronttool fix FILE FIXFILE` applies one span edit
   from a `.fix` file and writes the patched source to stdout. Line 1 of
   FIXFILE is `LINE COL END_LINE END_COL` (1-based line and byte column,
   exclusive end); the rest of FIXFILE, less one final newline, replaces the
   span. Exit 2 on read error, bad line 1, out-of-range span, or write error. */
static int fix_load(const char *file, char *text, size_t size, size_t *len) {
  FILE *in = fopen(file, "rb");
  if (in == NULL) {
    fprintf(stderr, "fronttool: cannot read %s\n", file);
    return 0;
  }
  *len = fread(text, 1, size, in);
  int err = ferror(in);
  fclose(in);
  if (err) {
    fprintf(stderr, "fronttool: read error on %s\n", file);
    return 0;
  }
  if (*len == size) {
    fprintf(stderr, "fronttool: %s is too large\n", file);
    return 0;
  }
  return 1;
}

static int fix_offset(const char *text, size_t len, long line, long col, size_t *at) {
  long l = 1;
  long c = 1;
  size_t i;
  if (line < 1 || col < 1) return 0;
  for (i = 0; i < len && (l != line || c != col); i++) {
    if (l == line && text[i] == '\n') return 0;
    int newline = text[i] == '\n';
    l += newline;
    c = newline ? 1 : c + 1;
  }
  *at = i;
  return l == line && c == col;
}

static int fix(const char *file, const char *fixfile) {
  static char text[1 << 20];
  static char edit[1 << 20];
  size_t len, edit_len, from, to;
  long line, col, end_line, end_col;
  int head = 0;
  if (!fix_load(file, text, sizeof text, &len) || !fix_load(fixfile, edit, sizeof edit, &edit_len)) {
    return 2;
  }
  edit[edit_len] = '\0';
  if (sscanf(edit, "%ld %ld %ld %ld%n", &line, &col, &end_line, &end_col, &head) != 4
      || edit[head] != '\n' || memchr(edit, '\n', (size_t)head) != NULL) {
    fprintf(stderr, "fronttool: %s: line 1 is not LINE COL END_LINE END_COL\n", fixfile);
    return 2;
  }
  if (!fix_offset(text, len, line, col, &from)
      || !fix_offset(text, len, end_line, end_col, &to)
      || to < from) {
    fprintf(stderr, "fronttool: %s: the span is outside %s or ends before it starts\n", fixfile, file);
    return 2;
  }
  size_t at = (size_t)head + 1u;
  size_t count = edit_len - at;
  if (count > 0 && edit[edit_len - 1] == '\n') count--;
  if ((from > 0 && fwrite(text, 1, from, stdout) != from)
      || (count > 0 && fwrite(edit + at, 1, count, stdout) != count)
      || (len > to && fwrite(text + to, 1, len - to, stdout) != len - to)
      || fflush(stdout) != 0 || ferror(stdout)) {
    fputs("fronttool: write error on stdout\n", stderr);
    return 2;
  }
  return 0;
}

static int test_fix_offset_unit(void) {
  const char *s = "ab\ncd\n";
  size_t len = strlen(s);
  size_t at = 999u;
  int ok = 1;
  ok &= fix_offset(s, len, 1, 1, &at) && at == 0u;
  ok &= fix_offset(s, len, 1, 2, &at) && at == 1u;
  ok &= fix_offset(s, len, 1, 3, &at) && at == 2u;
  ok &= !fix_offset(s, len, 1, 4, &at);
  ok &= fix_offset(s, len, 2, 1, &at) && at == 3u;
  ok &= fix_offset(s, len, 2, 3, &at) && at == 5u;
  ok &= !fix_offset(s, len, 2, 4, &at);
  ok &= fix_offset(s, len, 3, 1, &at) && at == 6u;
  ok &= !fix_offset(s, len, 3, 2, &at);
  ok &= !fix_offset(s, len, 0, 1, &at);
  ok &= !fix_offset(s, len, 1, 0, &at);
  ok &= fix_offset("xy", 2u, 1, 3, &at) && at == 2u;
  ok &= !fix_offset("xy", 2u, 2, 1, &at);
  if (!ok) fputs("FAIL test_fix_offset_unit\n", stderr);
  return ok;
}

/* S13 u4 (Q-S13-4 (a)): UTF-8 and control escaping, null span/hint/fix, and
   arena OOM inside check_json_write. */
static int test_check_json_escaping(void) {
  static const CheckProgress prog = {3, 2, 1, 2};
  int ok = 1;
  {
    /* Quotes, backslashes, controls (< 0x20), valid 2/3/4-byte UTF-8, and
       invalid UTF-8 bytes (lone continuation, overlong, surrogate, >U+10FFFF,
       truncated lead, 0xff). */
    Arena arena;
    Diag d;
    Diag sink;
    Out out;
    const char *hint = refuse_hint("REFUSE_CELL");
    const char *file = "q\"\\p\x01\t\n\r\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80.lang";
    const char *bad_utf8 = "\x80\xc0\x80\xe0\x80\x80\xed\xa0\x80\xf4\x90\x80\x80\xff\xc3";
    const char *want_file = "q\\\"\\\\p\\u0001\\u0009\\u000a\\u000d\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80.lang";
    const char *want_bad = "\\u0080\\u00c0\\u0080\\u00e0\\u0080\\u0080\\u00ed\\u00a0\\u0080\\u00f4\\u0090\\u0080\\u0080\\u00ff\\u00c3";
    char want[2048];
    arena_init(&arena, (size_t)1 << 20);
    diag_init(&d);
    diag_init(&sink);
    diag_fix(&d, span_make(1, 2, 1, 6), "FreeMon\t\"\\");
    (void)diag_fail_at(&d, span_make(1, 1, 1, 9), "REFUSE_CELL", "t", "%s", bad_utf8);
    out_init(&out, &arena, &sink, "check");
    snprintf(want, sizeof want,
      "{\"version\":1,\"ok\":false,\"diagnostics\":[{\"code\":\"REFUSE_CELL\","
      "\"message\":\"t: %s\","
      "\"span\":{\"file\":\"%s\",\"line\":1,\"col\":1,\"end_line\":1,\"end_col\":9},"
      "\"hint\":\"%s\","
      "\"fix\":{\"span\":{\"file\":\"%s\",\"line\":1,\"col\":2,\"end_line\":1,\"end_col\":6},"
      "\"text\":\"FreeMon\\u0009\\\"\\\\\"}}],"
      "\"progress\":{\"parsed\":3,\"typed\":2,\"laws_discharged\":1,\"laws_total\":2},"
      "\"axioms\":[],\"assumptions\":[]}",
      want_bad, want_file, hint ? hint : "", want_file);
    int r = hint != NULL && check_json_write(NULL, file, &d, &prog, &out)
      && !sink.set && strcmp(out.data, want) == 0;
    if (!r) {
      fprintf(stderr, "FAIL test_check_json_escaping (utf8/ctrl)\nwant: %s\ngot:  %s\n",
              want, out.data ? out.data : "(null)");
    }
    ok &= r;
    arena_release(&arena);
  }
  {
    /* No span (line 0), non-refusal null hint, null fix. */
    Arena arena;
    Diag d;
    Diag sink;
    Out out;
    const char *want =
      "{\"version\":1,\"ok\":false,\"diagnostics\":[{\"code\":\"TYPE_MISMATCH\","
      "\"message\":\"-: bad\",\"span\":null,\"hint\":null,\"fix\":null}],"
      "\"progress\":{\"parsed\":0,\"typed\":0,\"laws_discharged\":0,\"laws_total\":0},"
      "\"axioms\":[],\"assumptions\":[]}";
    CheckProgress zero = {0, 0, 0, 0};
    arena_init(&arena, (size_t)1 << 20);
    diag_init(&d);
    diag_init(&sink);
    (void)diag_fail(&d, "TYPE_MISMATCH", NULL, "bad");
    out_init(&out, &arena, &sink, "check");
    int r = check_json_write(NULL, "f.lang", &d, &zero, &out)
      && !sink.set && strcmp(out.data, want) == 0;
    if (!r) fprintf(stderr, "FAIL test_check_json_escaping (nulls): got %s\n", out.data ? out.data : "(null)");
    ok &= r;
    arena_release(&arena);
  }
  {
    /* OOM inside check_json_write sets sink.code == OOM. */
    Arena arena;
    Diag d;
    Diag sink;
    Out out;
    CheckProgress zero = {0, 0, 0, 0};
    arena_init(&arena, 32u);
    diag_init(&d);
    diag_init(&sink);
    (void)diag_fail(&d, "PARSE_EXPECT", NULL, "x");
    out_init(&out, &arena, &sink, "check");
    int r = !check_json_write(NULL, "f.lang", &d, &zero, &out)
      && sink.set && strcmp(sink.code, "OOM") == 0;
    if (!r) fprintf(stderr, "FAIL test_check_json_escaping (oom)\n");
    ok &= r;
    arena_release(&arena);
  }
  return ok;
}

static int test_policy_helper_loading(void) {
  /* Each row uses only its own policy helper name as the prelude trigger. */
  static const char prefix[] =
    "keyspace Bal : Size -> Key\n"
    "def Owner : Type 0 := Size\n"
    "def ownerEq : Owner -> Owner -> Flag := sizeEq\n"
    "def ownerLe : Owner -> Owner -> Flag := sizeLe\n"
    "def ownerEqSound : (a : Owner) -> (b : Owner) -> Path Flag (ownerEq a b) flagYes -> Path Owner a b := sizeEqSound\n"
    "def ownerEqRefl : (a : Owner) -> Path Flag (ownerEq a a) flagYes := sizeEqRefl\n"
    "def ownerLeFlip : (a : Owner) -> (b : Owner) -> Path Flag (ownerEq a b) flagNo -> Path Flag (ownerLe b a) (flagIf (ownerLe a b) flagNo flagYes) := sizeLeFlip\n"
    "def ownerLeTrans : (a : Owner) -> (b : Owner) -> (c : Owner) -> Path Flag (ownerLe a b) flagYes -> Path Flag (ownerLe b c) flagYes -> Path Flag (ownerLe a c) flagYes := sizeLeTrans\n";
  static const char addr_prefix[] =
    "def Digest : Type 0 := Nat\n"
    "def digestAdd : Nat -> Nat -> Nat := fun (x : Nat) (y : Nat) => option x (fun (s : Nat) => s) (natAdd x y)\n"
    "def polLeaf : Owner -> Digest := fun (o : Owner) => fold 1 (fun (r : Nat) => digestAdd r 1) o\n"
    "def nodeDigest : Digest -> Digest -> Digest := fun (a : Digest) (b : Digest) => digestAdd (digestAdd a (digestAdd a a)) (digestAdd b 1)\n"
    "def emptyDigest : Digest := 0\n";
  static const struct {
    const char *label;
    const char *def;
    const char *want;
    int need_addr;
  } rows[] = {
    {"peToPol+peAtom", "def atom : Policy Owner := peToPol (peAtom sz0)\n", NULL, 0},
    {"peAtom", "def row : Size := first (pair sz0 (peAtom sz0))\n", NULL, 0},
    {"peTop", "def row : Size := first (pair sz0 peTop)\n", NULL, 0},
    {"peBot", "def row : Size := first (pair sz0 peBot)\n", NULL, 0},
    {"peAnd", "def peAnd : Size := sz0\n", "REFUSE_NAME", 0},
    {"peOr", "def peOr : Size := sz0\n", "REFUSE_NAME", 0},
    {"peToPol", "def row : Size := first (pair sz0 peToPol)\n", NULL, 0},
    {"peNormAgreeGen", "def row : Size := first (pair sz0 peNormAgreeGen)\n", NULL, 0},
    {"peNormAgree", "def row : Size := first (pair sz0 peNormAgree)\n", NULL, 0},
    {"pPathSym", "def row : Size := first (pair sz0 pPathSym)\n", NULL, 0},
    {"pPathAp", "def row : Size := first (pair sz0 pPathAp)\n", NULL, 0},
    {"pFlagToBitBit", "def row : Size := first (pair sz0 pFlagToBitBit)\n", NULL, 0},
    {"pFlagToBitAnd", "def row : Size := first (pair sz0 pFlagToBitAnd)\n", NULL, 0},
    {"pFlagToBitOr", "def row : Size := first (pair sz0 pFlagToBitOr)\n", NULL, 0},
    {"pBitToFlagAnd", "def row : Size := first (pair sz0 pBitToFlagAnd)\n", NULL, 0},
    {"clauseSatFlag", "def row : Size := first (pair sz0 clauseSatFlag)\n", NULL, 0},
    {"nfrMk", "def row : Size := first (pair sz0 nfrMk)\n", NULL, 0},
    {"nfrMeet", "def row : Size := first (pair sz0 nfrMeet)\n", NULL, 0},
    {"nfrJoin", "def row : Size := first (pair sz0 nfrJoin)\n", NULL, 0},
    {"polNormNFr", "def row : List (List Owner) := witness (polNormNFr (polAtom Owner sz0))\n", NULL, 0},
    {"polNormSection", "def row : List (List Owner) := polNormSection nil refl @ i1\n", NULL, 0},
    {"polEqSound", "def row : List (List Owner) := polEqSound (polTop Owner) (polTop Owner) refl @ i0\n", NULL, 0},
    {"pBitToFlag", "def row : Size := first (pair sz0 pBitToFlag)\n", NULL, 0},
    {"pFlagToBit", "def row : Size := first (pair sz0 pFlagToBit)\n", NULL, 0},
    {"clauseSat", "def row : Size := first (pair sz0 clauseSat)\n", NULL, 0},
    {"polSatExpr", "def row : Size := first (pair sz0 polSatExpr)\n", NULL, 0},
    {"pFlagOrElim", "def row : Size := first (pair sz0 pFlagOrElim)\n", NULL, 0},
    {"peSatMono", "def row : Size := first (pair sz0 peSatMono)\n", NULL, 0},
    {"peHasSubSat", "def row : Size := first (pair sz0 peHasSubSat)\n", NULL, 0},
    {"peClauseSat", "def row : Size := first (pair sz0 peClauseSat)\n", NULL, 0},
    {"polClauseSat", "def r0 : Path Size sz0 sz0 := refl\ndef row : Path Size sz0 sz0 := first (pair r0 polClauseSat)\n", NULL, 1},
    {"polClauseSat-law", "def row : Size := first (pair sz0 polClauseSat)\n", "REFUSE_LAW", 1},
  };
  int ok = 1;
  for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
    char source[2048];
    int len = snprintf(source, sizeof source, "%s%s%s", prefix, rows[i].need_addr ? addr_prefix : "", rows[i].def);
    if (len <= 0 || (size_t)len >= sizeof source) {
      fprintf(stderr, "FAIL policy helper loading (%s): source buffer too small\n", rows[i].label);
      return 0;
    }
    Arena arena;
    Diag diag;
    DeclList decls = {0};
    Machine machine;
    arena_init(&arena, (size_t)1 << 30);
    diag_init(&diag);
    int loaded = front_load(&arena, "policy-helper", source, (size_t)len, &decls, &diag)
      && check_program(&arena, &decls, &machine, &diag, CHECK_KIT);
    int row_ok = rows[i].want == NULL
      ? loaded
      : !loaded && diag.code != NULL && strcmp(diag.code, rows[i].want) == 0;
    if (!row_ok) {
      if (rows[i].want == NULL) {
        fprintf(stderr, "FAIL policy helper loading (%s): ", rows[i].label);
        diag_print(&diag, stderr);
      } else {
        fprintf(stderr, "FAIL policy helper loading (%s): wanted %s, got %s\n",
                rows[i].label, rows[i].want, loaded ? "ok" : diag.code == NULL ? "no diagnostic" : diag.code);
      }
    }
    ok &= row_ok;
    arena_release(&arena);
  }
  return ok;
}

static int test_front_load_oom_diag(void) {
  static const char source[] =
    "keyspace K0 : Size -> Key\n"
    "keyspace K1 : Size -> Key\n"
    "keyspace K2 : Size -> Key\n"
    "keyspace K3 : Size -> Key\n"
    "keyspace K4 : Size -> Key\n"
    "keyspace K5 : Size -> Key\n"
    "keyspace K6 : Size -> Key\n"
    "keyspace K7 : Size -> Key\n";
  static const size_t limits[] = {1024u, 65536u, 524288u};
  int ok = 1;
  for (size_t i = 0; i < sizeof limits / sizeof limits[0]; i++) {
    Arena arena;
    Diag diag;
    DeclList decls = {0};
    arena_init(&arena, limits[i]);
    diag_init(&diag);
    int loaded = front_load(&arena, "oom-test", source, sizeof source - 1u, &decls, &diag);
    if (loaded || !diag.set || diag.code == NULL || strcmp(diag.code, "OOM") != 0) {
      fprintf(stderr, "FAIL front_load OOM (%zu): loaded=%d set=%d code=%s\n",
              limits[i], loaded, diag.set, diag.code == NULL ? "(null)" : diag.code);
      ok = 0;
    }
    arena_release(&arena);
  }
  return ok;
}

int main(int argc, char **argv) {
  if (argc == 4 && strcmp(argv[1], "fix") == 0) return fix(argv[2], argv[3]);
  if (argc != 1) {
    fputs("usage: fronttool [fix FILE FIXFILE]\n", stderr);
    return 2;
  }
  int ok = 1;
  ok &= test_policy_helper_loading();
  ok &= test_front_load_oom_diag();
  /* Diagnostics can print binders while constructor slots are still unnamed. */
  ok &= domain("state State := makeState (value : fun (x : Nat) => x)", "TYPE_MISMATCH");
  /* Time words are forbidden in local scopes as well as declarations. */
  ok &= domain("def bad : (now : Nat) -> Nat := fun x => x", "REFUSE_TIME");
  ok &= domain("def bad : Nat -> Nat := fun clock => clock", "REFUSE_TIME");
  ok &= domain("def bad : Nat -> Nat := fun time => 0", "REFUSE_TIME");
  ok &= domain("def bad : Path Nat 0 0 := fun (block : I) => 0", "REFUSE_TIME");
  ok &= domain("family Test (timestamp : Type 0) := makeTest (payload : timestamp)", "REFUSE_TIME");
  ok &= domain("def bad : Path Nat 0 0 := fun epoch => 0", "REFUSE_TIME");
  /* Counting an open higher cell must preserve its path boundaries. */
  ok &= len_roundtrip(
    "(r : FreeMon Unit) -> (p : Path (FreeMon Unit) (fmUnit Unit) r) -> Path Nat 0 (len Unit r)",
    "fun r p => fun (j : I) => len Unit (hcomp (FreeMon Unit) j (fun (i : I) => [ j -> p @ i ]) (fmUnit Unit))");
  ok &= len_roundtrip(
    "(r : FreeMon Unit) -> (p : Path (FreeMon Unit) (fmUnit Unit) r) -> Path Nat 0 (len Unit r)",
    "fun r p => fun j => len Unit (fmSquash Unit (fmUnit Unit) r p p j j)");
  ok &= len_roundtrip(
    "(p : Path (FreeMon Unit) (fmUnit Unit) (fmUnit Unit)) -> "
    "PathP (fun (j : I) => Path Nat (len Unit (p @ j)) (len Unit (p @ j))) refl refl",
    "fun p => fun j => fun i => len Unit (fmSquash Unit (fmUnit Unit) (fmUnit Unit) p p i j)");
  ok &= len_roundtrip(
    "Path Nat (len Unit (hcomp (FreeMon Unit) i0 (fun (i : I) => [ ]) (fmUnit Unit))) 0", "refl");
  ok &= internal_print_refused("Type 0", "Strm Unit");
  ok &= internal_print_refused("Strm Unit", "strmCorec Unit Unit (fun s => s) (fun s => s) unit");
  ok &= normal_roundtrip("Map Nat Nat -> Nat", "fun m => mapGet m 0");
  ok &= normal_roundtrip("Map Nat Nat -> Map Nat Nat", "fun m => mapSet m 0 1");
  /* Recursive occurrences under function domains remain forbidden in paths. */
  ok &= domain("family Bad := base | mkBad (x : Bad) "
               "(p : Path (Bad -> Bad) (fun (y : Bad) => x) (fun (y : Bad) => x))",
               "DOMAIN_FAMILY");
  /* The empty domain (sealed-lang S2, R21) lexes, parses and checks. */
  ok &= domain("", NULL);
  /* Elimination consumes its scrutinee before applying a functional result. */
  ok &= guest("def applyUnit : Unit -> Unit -> Unit := fun (u : Unit) (v : Unit) => "
              "elim (fun (w : Unit) => Unit -> Unit) (fun x => x) u v", NULL);
  ok &= guest("def applySum : Sum Unit Unit -> Unit -> Unit := fun (s : Sum Unit Unit) (v : Unit) => "
              "elim (fun (t : Sum Unit Unit) => Unit -> Unit) (fun a x => x) (fun b x => x) s v", NULL);
  ok &= guest("def choose : Sum Unit Unit -> Unit := "
              "elim (fun (s : Sum Unit Unit) => Unit) (fun u => u) (fun u => u)", NULL);
  ok &= normal_roundtrip("Unit -> Unit", "fun (u : Unit) => elim (fun (v : Unit) => Unit) unit u");
  ok &= normal_roundtrip("Sum Unit Unit -> Unit", "fun (s : Sum Unit Unit) => "
                         "elim (fun (t : Sum Unit Unit) => Unit) (fun u => u) (fun u => u) s");
  ok &= normal_roundtrip("(A : Type 0) -> (s : Sum A Unit) -> Path (Sum A Unit) s s", "fun (A : Type 0) (s : Sum A Unit) => "
                         "elim (fun (t : Sum A Unit) => Path (Sum A Unit) t t) (fun a => refl) (fun u => refl) s");
  ok &= guest("def s : Sum Unit Unit := inl unit\n"
              "def left : (v : Unit) -> Path Unit (elim (fun (t : Sum Unit Unit) => Unit -> Unit) "
              "(fun a x => x) (fun b x => unit) s v) v := fun v => refl\n"
              "def t : Sum Unit Unit := inr unit\n"
              "def right : (v : Unit) -> Path Unit (elim (fun (t : Sum Unit Unit) => Unit -> Unit) "
              "(fun a x => x) (fun b x => unit) t v) unit := fun v => refl\n"
              "def one : (v : Unit) -> Path Unit (elim (fun (u : Unit) => Unit -> Unit) "
              "(fun x => x) unit v) v := fun v => refl", NULL);
  ok &= guest("def bad : Unit -> Unit := fun (u : Unit) => elim (fun v => unit) unit u", "TYPE_MISMATCH");
  ok &= guest("def bad : Unit -> Unit := fun (u : Unit) => "
              "elim (fun (t : Sum Unit Unit) => Unit) (fun a => a) (fun b => b) u", "TYPE_MISMATCH");
  ok &= guest("def bad : Unit -> Unit := fun (u : Unit) => "
              "elim (fun (v : Unit) => Unit) unit (inl u)", "TYPE_INFER");
  /* Family eliminators can await their scrutinee. The arity comes from
     the final motive domain, including for named and indexed motives. */
  ok &= domain("family N := zero | succ (pred : N)\n"
               "def id : N -> N := elim (fun (n : N) => N) zero (fun n ih => succ ih)", NULL);
  ok &= domain("family N := zero | succ (pred : N)\n"
               "def P : N -> Type 0 := fun n => N\n"
               "def id : N -> N := elim P zero (fun n ih => succ ih)", NULL);
  ok &= normal_roundtrip_in("family N := zero | succ (pred : N)", "N -> N",
                            "elim (fun n => N) zero (fun n ih => succ ih)");
  ok &= domain("family N := zero | succ (pred : N)\n"
               "family V : N -> Type 0 := nilV : V zero | consV (vlen : N) (tailV : V vlen) : V (succ vlen)\n"
               "def id : (n : N) -> V n -> N := fun n => "
               "elim (fun (k : N) (v : V k) => N) zero (fun k t ih => succ ih)", NULL);
  ok &= domain("family N := zero | succ (pred : N)\n"
               "family V : N -> Type 0 := nilV : V zero | consV (vlen : N) (tailV : V vlen) : V (succ vlen) | altV (altLen : N) : V altLen\n"
               "def id : (n : N) -> V n -> N := fun n => "
               "elim (fun (k : N) (v : V k) => N) zero (fun k t ih => succ ih) (fun k => k)", NULL);
  /* A saturated eliminator with a functional result still consumes the
     scrutinee before the result arguments. */
  ok &= domain("family N := zero | succ (pred : N)\n"
               "def id : N -> N -> N := fun n => elim (fun (k : N) => N -> N) (fun x => x) (fun k ih x => succ (ih x)) n\n"
               "def reduction : Path N (id (succ zero) zero) (succ zero) := refl", NULL);
  /* Bare indexed motives accept and check annotations on later binders. */
  ok &= domain("family N := zero | succ (pred : N)\n"
               "family V : N -> Type 0 := nilV : V zero | consV (vlen : N) (tailV : V vlen) : V (succ vlen)\n"
               "def id : (n : N) -> V n -> N := fun n v => "
               "elim (fun k => fun (t : V k) => N) zero (fun k t ih => succ ih) v", NULL);
  ok &= domain("family N := zero | succ (pred : N)\n"
               "family V : N -> Type 0 := nilV : V zero | consV (vlen : N) (tailV : V vlen) : V (succ vlen)\n"
               "def bad : (n : N) -> V n -> N := fun n v => "
               "elim (fun k => fun (t : N) => N) zero (fun k t ih => succ ih) v", "TYPE_MISMATCH");
  ok &= domain("family F := makeF [ i1 -> missing ]", "DOMAIN_FAMILY");
  ok &= domain("family F := makeF [ ]", "DOMAIN_FAMILY");
  /* A path constructor's fields are not record projections: projection
     would discard its boundary at a neutral interval. */
  ok &= domain("family Only := arc (arcFrom : Only) (arcTo : Only) (i : I) "
               "[ ~i -> arcFrom, i -> arcTo ]\n"
               "def bad : (x : Only) -> (y : Only) -> Path Only (arcFrom x) (arcFrom y) := "
               "fun x y => fun (i : I) => arcFrom (arc x y i)", "NAME_UNKNOWN");
  ok &= domain("family T := pt (value : Nat) | arc (previous : T) (i : I) "
               "[ ~i -> pt (fold (fun n => n) 1 previous), i -> pt (fold (fun n => n) 1 previous) ]", "HIT_BOUNDARY");
  /* Indexed families and blocks (S6). hiit-wrong-index: an end of a path
     constructor is the family at another index. hiit-no-result: a
     constructor of an indexed family states no result. block-order: a
     header names a later sort of its block. index-prop: Prop is not a type
     in an index telescope (rule R4). block-ok: a field names a later sort. */
  ok &= domain("family Sz := zs | ss (szPrev : Sz)\n"
               "family V : Sz -> Type 0 := vnil : V zs | vcons (vSize : Sz) (vTail : V vSize) : V (ss vSize) "
               "| vbad (badSize : Sz) (badTail : V badSize) (i : I) : V (ss badSize) "
               "[ ~i -> vcons badSize badTail, i -> badTail ]", "HIT_INDEX");
  ok &= domain("family Sz := zs | ss (szPrev : Sz)\n"
               "family V : Sz -> Type 0 := vnil | vcons (vSize : Sz) (vTail : V vSize) : V (ss vSize)", "HIT_INDEX");
  ok &= domain("family P0 : Q0 -> Type 0 := p0 : P0 q0 and Q0 := q0", "BLOCK_ORDER");
  /* hiit-wrong-head: the result of a constructor is not its family. */
  ok &= domain("family Sz := zs | ss (szPrev : Sz)\n"
               "family V : Sz -> Type 0 := vnil : Sz | vcons (vSize : Sz) (vTail : V vSize) : V (ss vSize)", "HIT_INDEX");
  ok &= domain("family W : Prop -> Type 0 := w0", "NAME_UNKNOWN");
  ok &= domain("family Ch := gen | adopt (adoptOf : Ch) (adoptBy : Rt adoptOf) "
               "and Rt : Ch -> Type 0 := rat (ratOf : Ch) : Rt ratOf", NULL);
  /* Index arguments are not constructor parameters in point or path cases. */
  ok &= domain("family Sz := zs | ss (pred : Sz)\n"
               "family V (A : Type 0) : Sz -> Type 0 := vn : V A zs "
               "| vc (item : A) : V A (ss zs) "
               "| seg (i : I) : V A zs [ ~i -> vn A, i -> vn A ]\n"
               "def result : Path Nat (fold 0 (fun a => a) refl (vc Nat 7)) 7 := refl", NULL);
  /* A transport's printed result must still inhabit the destination fibre. */
  ok &= normal_roundtrip_in("family Sz := zs | ss (pred : Sz)\n"
                            "family V (A : Type 0) : Sz -> Type 0 := vn : V A zs | vg (vgOf : A) : V A zs",
                            "V Nat zs", "transp (fun (i : I) => V Nat zs) i0 (vn Nat)");
  ok &= normal_roundtrip_in("family Sz := zs | ss (pred : Sz) "
                            "| edge (i : I) [ ~i -> zs, i -> ss zs ]\n"
                            "family V : Sz -> Type 0 := vn : V zs | vc : V (ss zs)",
                            "V (ss zs)", "transp (fun (i : I) => V (edge i)) i0 vn");
  ok &= normal_roundtrip_in("family Even := ez | es (oddPrev : Odd) "
                            "and Odd := os (evenPrev : Even)",
                            "Even", "transp (fun (i : I) => Even) i0 (es (os ez))");
  ok &= domain("family Even := ez | es (oddPrev : Odd) and Odd := os (evenPrev : Even)\n"
               "def result : Nat := fold 0 (fun n => natAdd n 1) (es (os ez))", "TYPE_MISMATCH");
  /* Block folds print their targets before their constructor cases. */
  ok &= normal_roundtrip_in("family Even := ez | es (oddPrev : Odd) and Odd := os (evenPrev : Even)",
                            "Even -> Nat", "fun x => fold Nat Unit 0 (fun u => 1) (fun n => unit) x");
  ok &= normal_roundtrip_in("family Even := ez | es (oddPrev : Odd) and Odd := os (evenPrev : Even)",
                            "Odd -> Unit", "fun x => fold Nat Unit 0 (fun u => 1) (fun n => unit) x");
  ok &= domain("family Even := ez | es (oddPrev : Odd) and Odd := os (evenPrev : Even)\n"
               "def point : Path Nat (fold Nat Unit 0 (fun u => 1) (fun n => unit) (es (os ez))) 1 := refl\n"
               "def other : Path Unit (fold Nat Unit 0 (fun u => 1) (fun n => unit) (os ez)) unit := refl", NULL);
  /* A recursive field of a sibling sort is typed at the target of that
     sort, and it folds at that sort. */
  ok &= domain("family Even := ez | es (oddPrev : Odd) and Odd := os (evenPrev : Even)\n"
               "def one : Path Nat (fold Nat Unit 0 (fun (u : Unit) => 1) (fun (n : Nat) => unit) (es (os ez))) 1 := refl", NULL);
  ok &= domain("family Even := ez | es (oddPrev : Odd) and Odd := os (evenPrev : Even)\n"
               "def two : Path (Option Nat) (fold (Option Nat) (Option Nat) (some 0) (fun (u : Option Nat) => bind u (fun (a : Nat) => natAdd a 1))"
               " (fun (n : Option Nat) => bind n (fun (a : Nat) => natAdd a 1)) (es (os ez))) (some 2) := refl", NULL);
  /* block-fold-extra: a block fold with an extra argument before the
     value. Without the arity test the extra argument is never read. */
  ok &= domain("family Even := ez | es (oddPrev : Odd) and Odd := os (evenPrev : Even)\n"
               "def bad : Nat := fold (Even -> Nat) Unit (fun (e : Even) => 0) (fun (u : Unit) => fun (e : Even) => 1) "
               "(fun (g : Even -> Nat) => unit) unit ez", "TYPE_MISMATCH");
  /* A path field over a sibling sort folds at that sibling. */
  ok &= domain("family Box := box (boxLeft : Item) (boxRight : Item) (boxPath : Path Item boxLeft boxRight) "
               "and Item := item\n"
               "def result : Path Nat 7 7 := fun (i : I) => "
               "fold Nat Unit (fun x y p => elim (fun (u : Unit) => Nat) 7 (p @ i)) unit (box item item refl)", NULL);
  /* Every sort's cases must use the scrutinee's parameter telescope. */
  ok &= domain("family F (m : Flag) := makeF (fValue : Nat) and G (n : Nat) := makeG\n"
               "def result : Unit := fold Unit Unit (fun x => unit) unit (makeG 7)", "TYPE_MISMATCH");
  ok &= domain("family F (m : Nat) := makeF (fValue : Nat) and G := makeG\n"
               "def result : Unit := fold Unit Unit (fun x => unit) unit makeG", "TYPE_MISMATCH");
  ok &= domain("family L (n : Nat) (e : Path Nat n n) := leftL (lValue : Nat) "
               "and R (n : Nat) (e : Path Nat n n) := rightR (rLeft : L n e)\n"
               "def firstL : Path Nat (fold Nat Unit (fun v => v) (fun v => unit) (leftL 7 refl 8)) 8 := refl\n"
               "def secondR : Path Unit (fold Nat Unit (fun v => v) (fun v => unit) (rightR 7 refl (leftL 7 refl 8))) unit := refl", NULL);
  /* Header folds must not see the zeroed, reserved constructor signatures. */
  ok &= domain("family A := a (n : Nat) and B (x : A) (y : fold Unit x) := b\n"
               "def value : B (a 0) unit := b (a 0) unit", "HIT_BOUNDARY");
  /* A later sort's universe propagates backwards through the block. */
  ok &= domain("family Low := low (high : High) and High := highCtor (big : Type 0)\n"
               "def small : Type 0 := Low", "TYPE_MISMATCH");
  ok &= domain("family Low := low (high : High) and High := highCtor (big : Type 0)\n"
               "def large : Type 1 := Low", NULL);
  ok &= domain("family F : ((G : Type 0) -> G -> G) -> Type 0 := "
               "mk (x : (T : Type 0) -> T -> T) : F x and G := g", NULL);
  ok &= domain("family F (G : Nat) : Path Nat G G -> Type 0 := mk (x : Path Nat G G) : F G x and G := g", NULL);
  ok &= domain("state State : Nat -> Type 0 := st (counter : Nat) : State counter", "REFUSE_STATE");
  ok &= domain("family U := u\n"
               "family T := pt (value : Nat) | arc (i : I) "
               "[ ~i -> pt (fold 0 u), i -> pt (fold 0 u) ]", NULL);
  ok &= domain("family T (n : Nat) := leafT (v : Nat) | nodeT (l : T 0) (r : T n)", "DOMAIN_FAMILY");
  /* A type constructor is a cell signature (S3, rule R1): a cons list, a
     value parameter, a parameter in no constructor, an and block and two
     generators for one parameter (open point QA1) are refused. */
  ok &= domain("family Lst (A : Type 0) := lstNil | lstCons (lstHead : A) (lstTail : Lst A)", "REFUSE_CELL");
  ok &= domain("family Tagged (A : Type 0) (n : Nat) := tagged (taggedOf : A)", "REFUSE_CELL");
  ok &= domain("family Phantom (A : Type 0) := phantom", "REFUSE_CELL");
  ok &= domain("family Even (A : Type 0) := ez | es (oddPrev : Odd A) and Odd (A : Type 0) := os (evenPrev : Even A)", "REFUSE_CELL");
  ok &= domain("family Two (A : Type 0) := genL (genLOf : A) | genR (genROf : A)", "REFUSE_CELL");
  /* Aliases and indices must not hide type arguments from the cell check. */
  ok &= domain("def U : Type 1 := Type 0\n"
               "family AliasList (A : U) := aliasNil | aliasCons (aliasHead : A) (aliasTail : AliasList A)", "REFUSE_CELL");
  ok &= domain("def U : Type 1 := Type 0\n"
               "family AliasCell (A : U) := aliasEta (aliasValue : A)", NULL);
  ok &= domain("family IndexedList : Type 0 -> Type 0 := idxNil (idxA : Type 0) : IndexedList idxA "
               "| idxCons (idxB : Type 0) (idxHead : idxB) (idxTail : IndexedList idxB) : IndexedList idxB", "REFUSE_CELL");
  ok &= domain("def U : Type 1 := Type 0\n"
               "family IndexedAlias : U -> Type 0 := indexedAlias (indexedType : U) : IndexedAlias indexedType", "REFUSE_CELL");
  ok &= domain("family Hkt (F : Type 0 -> Type 0) := hktNil | hktNode (hktValue : F Nat) (hktTail : Hkt F)", "REFUSE_CELL");
  ok &= domain("def Kind : Type 1 := Type 0 -> Type 0\n"
               "family HktAlias (F : Kind) := hktAliasNil", "REFUSE_CELL");
  /* Fixed operation labels are closed base data in a cell signature. */
  ok &= domain("family Labelled (A : Type 0) := labelledEta (labelledValue : A) "
               "| labelledNode (labelledTag : Nat) (labelledTail : Labelled A)", NULL);
  ok &= domain("family ClosedFn (A : Type 0) := closedEta (closedValue : A) "
               "| closedNode (closedLabel : (n : Nat) -> Path Nat n n) (closedTail : ClosedFn A)", NULL);
  ok &= domain("family BadLabel (A : Type 0) := badEta (badValue : A) "
               "| badNode (badLabel : Unit -> A) (badTail : BadLabel A)", "REFUSE_CELL");
  ok &= domain("family Wrapped (A : Type 0) := wrappedEta (wrappedValue : A) "
               "| wrappedNode (wrappedTail : Option (Wrapped A))", "REFUSE_CELL");
  ok &= domain("family F := makeF (field : Nat) (field : Flag)", "REFUSE_NAME");
  ok &= domain("family F := makeF (makeF : Nat)", "REFUSE_NAME");
  ok &= domain("family F := makeF (firstField : Nat) (secondField : Flag)", NULL);
  ok &= domain("family F := a (field : Nat) | b (field : Nat)", "REFUSE_NAME");
  ok &= domain("def s : Sum Nat Nat := inl 7\ndef bad : Sum Flag Nat := bind s (fun x => inr x)", "TYPE_MISMATCH");
  ok &= domain("family Lot (n : Nat) := makeLot (amount : Nat)\n"
               "def s : Sum Nat Nat := inl 0\n"
               "def f : (n : Nat) -> Nat -> Lot n := fun n x => makeLot n x\n"
               "def bad : (n : Nat) -> Lot n := first (pair (either f f s) 0)", "TYPE_MISMATCH");
  ok &= domain("def bad : Type 1 := Nat", "TYPE_MISMATCH");
  ok &= domain("def bad : Type 2 := Type 1", "TYPE_UNIVERSE");
  ok &= domain("family U := makeU (decode : Type 0)\ndef bad : Type 0 := U", "TYPE_MISMATCH");
  ok &= domain("family U := makeU (decode : Type 0)\nfamily W := makeW (wrapped : U)\ndef bad : Type 0 := W", "TYPE_MISMATCH");
  ok &= domain("family Box (A : Type 1) := box (unbox : A)\ndef bad : Type 0 := Box (Type 0)", "TYPE_MISMATCH");
  ok &= domain("family U := makeU (decode : Type 0)\ndef good : Type 1 := U", NULL);
  ok &= domain("def bad : Type 0 := Path (Type 0) Nat Nat", "TYPE_MISMATCH");
  ok &= domain("def good : Type 1 := Path (Type 0) Nat Nat", NULL);
  ok &= domain("def ConstNat : Nat -> Type 0 := fun n => Nat\n"
               "state State := makeState (count : Nat) (other : ConstNat count)\n"
               "def init : State := makeState 3 7\n"
               "def value : Path Nat (other init) 7 := refl", NULL);
  ok &= domain("state State := makeState (count : Nat) (proof : Path Nat count count)", "REFUSE_STATE");
  ok &= domain("family U := makeU (decode : Type 0)\n"
               "def bad : Type 0 := Path U (makeU Nat) (makeU Nat)", "TYPE_MISMATCH");
  ok &= domain("family U := makeU (decode : Type 0)\n"
               "def good : Type 1 := Path U (makeU Nat) (makeU Nat)", NULL);
  ok &= domain("family U := makeU (decode : Type 0)\n"
               "family W := makeW (proof : Path U (makeU Nat) (makeU Nat))\n"
               "def bad : Type 0 := W", "TYPE_MISMATCH");
  ok &= domain("family U := makeU (decode : Type 0)\n"
               "family W := makeW (proof : Path U (makeU Nat) (makeU Nat))\n"
               "def good : Type 1 := W", NULL);
  ok &= domain("def eta : (p : Prod Nat Nat) -> Path (Prod Nat Nat) (pair (first p) (second p)) p := fun p => refl", NULL);
  ok &= domain("def eta : (p : Sigma (n : Nat) (Path Nat n n)) -> Path (Sigma (n : Nat) (Path Nat n n)) (pack (witness p) (payload p)) p := fun p => refl", NULL);
  /* A cofamily is a cocell signature (S4, rule R1): one type parameter, one
     clause, exactly one observation `A`, and cofields `D A` or `E -> D A`
     with E closed. */
  ok &= domain("family Size := sz0 | szS (szPrev : Size)\n"
               "cofamily Strm (A : Type 0) := strmCorec (strmHead : A) (strmTail : Strm A)", NULL);
  ok &= domain("cofamily Tree (A : Type 0) := treeCorec (treeLabel : A) (treeLeft : Tree A) (treeRight : Tree A)", NULL);
  ok &= domain("family Lab := l0 | l1\n"
               "cofamily Br (A : Type 0) := brCorec (brHere : A) (brNext : Lab -> Br A)", NULL);
  ok &= domain("cofamily Ident (A : Type 0) := identCorec (identOut : A)", NULL);
  /* Closed labels are judged after normalization. Erased references to
     the parameter, self and earlier observations need no local context. */
  ok &= domain("family Lab := l0 | l1\n"
               "cofamily Br (A : Type 0) := brCorec (brHere : A) "
               "(brNext : ((fun (x : A) => Lab) brHere) -> Br A)\n"
               "def branch : Br Lab := brCorec Lab Lab (fun (s : Lab) => s) (fun (s : Lab) (e : Lab) => e) l0\n"
               "def branchLaw : Path Lab (brHere Lab (brNext Lab branch l1)) l1 := refl", NULL);
  ok &= domain("family Lab := l0 | l1\n"
               "cofamily Br (A : Type 0) := brCorec (brHere : A) "
               "(brNext : ((fun (T : Type 0) => Lab) (Br A)) -> Br A)", NULL);
  ok &= domain("cofamily Hi (A : Type 1) := hiCorec (hiOut : A) "
               "(hiType : Type 0 -> Hi A) (hiNat : Nat -> Hi A)", NULL);
  ok &= domain("cofamily Dep (A : Type 0) := depCorec (depOut : A) "
               "(depNext : Path A depOut depOut -> Dep A)", "REFUSE_CELL");
  ok &= domain("def U : Type 1 := Type 0\n"
               "cofamily AliasCo (A : U) := aliasCoCorec (aliasCoOut : A) (aliasCoNext : AliasCo A)", NULL);
  ok &= domain("cofamily Np := npCorec (npOut : Nat)", "REFUSE_CELL");
  ok &= domain("family Lab := l0 | l1\n"
               "cofamily Vp (n : Lab) := vpCorec (vpOut : Lab)", "REFUSE_CELL");
  ok &= domain("cofamily Tp (A : Type 0) (B : Type 0) := tpCorec (tpOut : A)", "REFUSE_CELL");
  ok &= domain("family Lab := l0 | l1\n"
               "cofamily Ix (A : Type 0) : Lab -> Type 0 := ixCorec (ixOut : A) : Ix A l0", "REFUSE_CELL");
  ok &= domain("cofamily Ab (A : Type 0) := abCorec (abOut : A) and Other := other", "REFUSE_CELL");
  ok &= domain("cofamily No (A : Type 0) := noCorec (noNext : No A)", "REFUSE_CELL");
  ok &= domain("cofamily Two (A : Type 0) := twoCorec (twoA : A) (twoB : A)", "REFUSE_CELL");
  ok &= domain("family Lab := l0 | l1\n"
               "cofamily Tg (A : Type 0) := tgCorec (tgOut : A) (tgTag : Lab)", "REFUSE_CELL");
  ok &= domain("family Lab := l0 | l1\n"
               "cofamily Dl (A : Type 0) := dlCorec (dlOut : A) (dlNext : Dl Lab)", "REFUSE_CELL");
  ok &= domain("cofamily Dd (A : Type 0) := ddCorec (ddOut : A) (ddNext : Dd (Dd A))", "REFUSE_CELL");
  ok &= domain("cofamily Ad (A : Type 0) := adCorec (adOut : A) (adNext : A -> Ad A)", "REFUSE_CELL");
  ok &= domain("cofamily Pf (A : Type 0) := pfCorec (pfOut : A) (pfT : Pf A) (pfP : Path (Pf A) pfT pfT)", "REFUSE_CELL");
  ok &= domain("cofamily Cf (A : Type 0) := cfCorec (cfOut : A) (cfNext : Cf A -> List (Cf A))", "REFUSE_CELL");
  ok &= domain("cofamily Lu (A : Type 0) := luCorec (luOut : A) (luNext : Type 0 -> Lu A)", "REFUSE_CELL");
  /* `sealed family` and `law def` are domain-only modifiers (S5, rule O7).
     A sealed family is a cell monad; a program cannot use either. */
  ok &= domain("sealed family Sl (A : Type 0) := slEta (slOf : A)", NULL);
  ok &= domain("sealed family Sl (A : Type 0) := slEta (slOf : A)\n"
               "law def slOut : (A : Type 0) -> Sl A -> A := fun A c => fold (fun a => a) c", NULL);
  ok &= domain("sealed family Sc := sc0 | sc1", "REFUSE_CELL");
  ok &= guest("sealed family Sl (A : Type 0) := slEta (slOf : A)", "REFUSE_DATA");
  ok &= guest("law def lawId : Type 1 := Type 0", "REFUSE_DATA");
  /* slOut is a law def (rule O7): a guest use outside a law type is
     refused, a use in a Trunc1 argument is not law-only, and a program
     def cannot take the name of the law def. */
  ok &= law_guest("def peek : Sl Size -> Size := fun c => slOut Size c", "REFUSE_LAW");
  ok &= law_guest("def settle : (c : Sl Size) -> Trunc1 (Path Size (slOut Size c) sz0) -> Size :=\n"
                  "  fun c p => sz0", NULL);
  ok &= law_guest("def slOut : Size := sz0", "REFUSE_NAME");
  /* The generated names are R4 names: a bisimulation name, a destructor
     name and a corecursor name that an earlier def holds are refused. */
  ok &= domain("def StrmBisim : Type 1 := Type 0\n"
               "cofamily Strm (A : Type 0) := strmCorec (strmHead : A) (strmTail : Strm A)", "REFUSE_NAME");
  ok &= domain("def strmTail : Type 1 := Type 0\n"
               "cofamily Strm (A : Type 0) := strmCorec (strmHead : A) (strmTail : Strm A)", "REFUSE_NAME");
  ok &= domain("def strmCorec : Type 1 := Type 0\n"
               "cofamily Strm (A : Type 0) := strmCorec (strmHead : A) (strmTail : Strm A)", "REFUSE_NAME");
  /* The elaborated destructors and corecursor compute by conversion: the
     head of the corecursor is the observation of the seed, and its tail is
     the corecursor at the next seed. */
  ok &= domain("family Size := sz0 | szS (szPrev : Size)\n"
               "cofamily Strm (A : Type 0) := strmCorec (strmHead : A) (strmTail : Strm A)\n"
               "def nats : Strm Size := strmCorec Size Size (fun (s : Size) => s) (fun (s : Size) => szS s) sz0\n"
               "def headLaw : Path Size (strmHead Size nats) sz0 := refl\n"
               "def tailLaw : Path (Strm Size) (strmTail Size nats) (strmCorec Size Size (fun (s : Size) => s) (fun (s : Size) => szS s) (szS sz0)) := refl", NULL);
  ok &= domain("family Lab := l0 | l1\n"
               "cofamily Br (A : Type 0) := brCorec (brHere : A) (brNext : Lab -> Br A)\n"
               "def brStep : Lab -> Lab -> Lab := fun (s : Lab) (e : Lab) => e\n"
               "def brAll : Br Lab := brCorec Lab Lab (fun (s : Lab) => s) brStep l0\n"
               "def brLaw : Path Lab (brHere Lab (brNext Lab brAll l1)) l1 := refl", NULL);
  ok &= normal_roundtrip("Nat -> (A : Type 0) -> A -> A",
    "fun (i0 : Nat) (A : Type 0) (a : A) => transp (fun (i : I) => A) (~i1) a");
  /* Guest mode (orbit-lang S3): a program with no kit name checks, and a Nat
     literal is a kit item. The second row passes in kit mode only if the mode
     is wrong. */
  ok &= guest("def keep : Sum Unit Unit -> Sum Unit Unit := fun c => c", NULL);
  ok &= guest("def three : Nat := 3", "REFUSE_KIT");
  ok &= test_diag_fix_reset();
  ok &= test_lex_parse_spans();
  ok &= test_decl_spans();
  ok &= test_check_fixes();
  ok &= test_refuse_hints();
  ok &= test_refuse_law_guest();
  ok &= test_progress();
  ok &= test_fix_offset_unit();
  ok &= test_check_json_escaping();
  if (ok) puts("domain regressions: passed");
  return ok ? 0 : 1;
}
