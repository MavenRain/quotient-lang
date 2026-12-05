/* Formatter unit tests: AST-only cases, parentheses, comments, OOM and domain.lang. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "front/base.h"
#include "front/fmt.h"
#include "front/lexer.h"
#include "front/parser.h"

static int check_case(const char *name, const char *src, const char *expected) {
  Arena arena;
  Diag diag;
  TokenList toks = {0};
  DeclList decls = {NULL, 0, 0};
  FmtText out;
  TokenList toks2 = {0};
  DeclList decls2 = {NULL, 0, 0};
  FmtText out2;
  int ok = 1;

  arena_init(&arena, 64u * 1024u * 1024u);
  diag_init(&diag);
  if (!lex_source(&arena, name, src, strlen(src), &toks, &diag)
      || !parse_source(&arena, name, ORIGIN_DOMAIN, &toks, &decls, &diag)) {
    fprintf(stderr, "FAIL %s: parse input: ", name);
    diag_print(&diag, stderr);
    ok = 0;
    goto done;
  }
  fmt_text_init(&out, &arena);
  if (!fmt_program(&out, decls.items, decls.count, &toks)
      || !fmt_validate(&out, name, &diag)) {
    fprintf(stderr, "FAIL %s: fmt/validate: ", name);
    diag_print(&diag, stderr);
    ok = 0;
    goto done;
  }
  if (expected != NULL) {
    size_t elen = strlen(expected);
    if (out.len != elen || memcmp(out.data, expected, elen) != 0) {
      fprintf(stderr, "FAIL %s: mismatch\n--- got ---\n%.*s--- expected ---\n%s",
              name, (int)out.len, out.data, expected);
      ok = 0;
      goto done;
    }
  }
  if (!lex_source(&arena, name, out.data, out.len, &toks2, &diag)
      || !parse_source(&arena, name, ORIGIN_DOMAIN, &toks2, &decls2, &diag)) {
    fprintf(stderr, "FAIL %s: reparse: ", name);
    diag_print(&diag, stderr);
    ok = 0;
    goto done;
  }
  fmt_text_init(&out2, &arena);
  if (!fmt_program(&out2, decls2.items, decls2.count, &toks2)
      || !fmt_validate(&out2, name, &diag)) {
    fprintf(stderr, "FAIL %s: refmt: ", name);
    diag_print(&diag, stderr);
    ok = 0;
    goto done;
  }
  if (out2.len != out.len || (out.len > 0 && memcmp(out2.data, out.data, out.len) != 0)) {
    fprintf(stderr, "FAIL %s: not idempotent\n", name);
    ok = 0;
    goto done;
  }
done:
  arena_release(&arena);
  return ok;
}

static int check_oom(void) {
  Arena parse_arena;
  Arena tiny;
  Diag diag;
  TokenList toks = {0};
  DeclList decls = {NULL, 0, 0};
  FmtText out;
  const char *src = "def x : Size := sz0\n";
  int ok = 1;

  arena_init(&parse_arena, (size_t)1 << 20);
  arena_init(&tiny, 16u);
  diag_init(&diag);
  if (!lex_source(&parse_arena, "oom", src, strlen(src), &toks, &diag)
      || !parse_source(&parse_arena, "oom", ORIGIN_PROGRAM, &toks, &decls, &diag)) {
    fprintf(stderr, "FAIL oom: parse input: ");
    diag_print(&diag, stderr);
    ok = 0;
  } else {
    fmt_text_init(&out, &tiny);
    if (fmt_program(&out, decls.items, decls.count, &toks) != 0 || out.oom != 1) {
      fprintf(stderr, "FAIL oom: want return 0 and oom 1, got oom %d\n", out.oom);
      ok = 0;
    }
  }
  arena_release(&tiny);
  arena_release(&parse_arena);
  return ok;
}

static char *slurp(const char *path) {
  FILE *fp = fopen(path, "rb");
  long n;
  char *buf;
  if (fp == NULL) return NULL;
  if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
  n = ftell(fp);
  if (n < 0 || fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return NULL; }
  buf = malloc((size_t)n + 1u);
  if (buf == NULL) { fclose(fp); return NULL; }
  if (n > 0 && fread(buf, 1, (size_t)n, fp) != (size_t)n) { free(buf); fclose(fp); return NULL; }
  buf[n] = '\0';
  fclose(fp);
  return buf;
}

int main(void) {
  int ok = 1;
  int checked = 0;
  char *dom;

  ok &= check_case(
      "ctor-result-one",
      "family Tag : Trace -> Type 0 := mkTag : Tag (traceOne pay0)\n",
      "family Tag : Trace -> Type 0 := mkTag : Tag ([pay0])\n");
  checked++;
  ok &= check_case(
      "ctor-result-app",
      "family Tag : Trace -> Type 0 := mkTagApp (f : Trace -> Trace) : Tag (f (traceOne pay0))\n",
      "family Tag : Trace -> Type 0 := mkTagApp (f : Trace -> Trace) : Tag (f ([pay0]))\n");
  checked++;
  ok &= check_case(
      "ctor-result-eval",
      "family Tag : Trace -> Type 0 := mkTagEval (g : Eff -> Trace) : Tag (g (traceEval tA))\n",
      "family Tag : Trace -> Type 0 := mkTagEval (g : Eff -> Trace) : Tag (g ([[tA]]))\n");
  checked++;
  ok &= check_case(
      "eval-inside-one",
      "def x : Trace := traceOne (traceEval tA)\n",
      "def x : Trace := [([[tA]])]\n");
  checked++;
  ok &= check_case(
      "one-inside-one",
      "def x : Trace := traceOne (traceOne pay0)\n",
      "def x : Trace := [([pay0])]\n");
  checked++;
  ok &= check_case(
      "append-inside-one",
      "def x : Trace := traceOne (traceAppend (traceOne pay0) (traceOne cast0))\n",
      "def x : Trace := [([pay0] ++ [cast0])]\n");
  checked++;
  ok &= check_case(
      "family-ctor-traceCons",
      "family MyList : Type 0 := myNil | traceCons (h : Size) (t : MyList)\n"
      "def u : MyList := sz0 <| myNil\n",
      "family MyList : Type 0 := myNil | traceCons (h : Size) (t : MyList)\n\n"
      "def u : MyList := traceCons sz0 myNil\n");
  checked++;
  ok &= check_case(
      "h1-group-kept",
      "def h1 : (x : Type 0) -> (x y : x) -> x := fun (x : Type 0) (x y : x) => y\n",
      "def h1 : (x : Type 0) -> (x y : x) -> x := fun (x : Type 0) (x y : x) => y\n");
  checked++;
  ok &= check_case(
      "h1-group-split",
      "def split : (a b : Size) -> Size := fun (a b : Size) => a\n",
      "def split : (a : Size) -> (b : Size) -> Size := fun (a : Size) (b : Size) => a\n");
  checked++;
  ok &= check_case(
      "needed-parens",
      "def parens : (Size -> Size) -> Size := fun (h : Size -> Size) => h (f (g sz0))\n"
      "def parenAppend : Trace := f ([a] ++ [b])\n",
      "def parens : (Size -> Size) -> Size := fun (h : Size -> Size) => h (f (g sz0))\n\n"
      "def parenAppend : Trace := f ([a] ++ [b])\n");
  checked++;
  ok &= check_case(
      "comment-kept",
      "-- above one\ndef a : Size := sz0\n-- above two\ndef b : Size :=\n  -- inside two\n  szS a\n-- tail\n",
      "-- above one\ndef a : Size := sz0\n\n-- above two\n-- inside two\ndef b : Size := szS a\n\n-- tail\n");
  checked++;
  ok &= check_case(
      "comment-on-shared-line",
      "def a : Size := sz0 def b : Size := -- inside b\n"
      "  szS a def c : Size := szS b -- after c\n",
      "def a : Size := sz0\n\n-- inside b\ndef b : Size := szS a\n\n"
      "-- after c\ndef c : Size := szS b\n");
  checked++;
  ok &= check_case(
      "comment-text-preserved",
      "  -- above one  \t\r\ndef a : Size := sz0\n-- tail\t ",
      "-- above one  \t\ndef a : Size := sz0\n\n-- tail\t \n");
  checked++;
  ok &= check_oom();
  checked++;

  dom = slurp("domain/domain.lang");
  if (dom == NULL) {
    fprintf(stderr, "FAIL domain.lang: cannot read domain/domain.lang\n");
    ok = 0;
  } else {
    ok &= check_case("domain.lang", dom, NULL);
    free(dom);
  }
  checked++;

  if (ok) printf("fmttool: %d checked\n", checked);
  return ok ? 0 : 1;
}
