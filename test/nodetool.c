/* quotient-lang S10 u2b (Q-S10-8 (a), Q-S10-9 (a)): runs the case lines of
 * test/run-wasm.mjs on a module in the node engine (node/engine.c). The
 * form is permit-lang test/enginetool.c.
 *
 *   build/nodetool FILE -
 *
 * Each line on stdin is a case line of test/grid.awk (the input of
 * `node test/run-wasm.mjs FILE -`). A plain line is `NAME ARGS...`. A step
 * line is `@N NAME F1..Fk R1..Rr` (S9 u5, Q-S9-35 (a)): k is the parameter
 * count of the export, and the R words after the fields are the reads.
 * Before the call, the tool writes read word I at byte 8I of the exported
 * memory and the poison word 0xA5A5A5A5A5A5A5A5 in each of the N - r write
 * words. The tool makes the calls on one instance and prints one row for
 * each line, the rows of run-wasm.mjs: a plain call gives the result word
 * or `trap`. A step call gives `trap`, `0`, `0 dirty` (flag 0 and a changed
 * write word), or the flag and each write word (`-` for the poison word).
 * A word of a line is a decimal number with an optional `-`, mod 2^64.
 *
 * A module that engine_load refuses gives the one row `rejected malformed`
 * (Q-S10-11 (a)) and exit 1. Exit 1 also for a bad line, an entry that the
 * module does not export, a refused call, or a step line with no exported
 * memory. Exit 2: usage. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"

enum { LINE_BYTES = 1 << 15, WORD_MAX = 1024 };

static const uint64_t POISON = 0xA5A5A5A5A5A5A5A5ULL;

/* Reads the file PATH into *BYTES and *SIZE. */
static int read_file(const char *path, unsigned char **bytes, size_t *size) {
  FILE *f = fopen(path, "rb");
  long end = 0;
  unsigned char *b = NULL;
  if (!f)
    return 0;
  if (fseek(f, 0, SEEK_END) != 0 || (end = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
    fclose(f);
    return 0;
  }
  b = malloc(end > 0 ? (size_t)end : 1);
  if (!b || fread(b, 1, (size_t)end, f) != (size_t)end) {
    free(b);
    fclose(f);
    return 0;
  }
  fclose(f);
  *bytes = b;
  *size = (size_t)end;
  return 1;
}

/* 1 and the word of S: decimal digits with an optional `-`, mod 2^64 (the
 * BigInt.asUintN (64) form of run-wasm.mjs). */
static int number(const char *s, uint64_t *v) {
  const char *c = *s == '-' ? s + 1 : s;
  const char *d;
  uint64_t n = 0;
  if (*c == '\0')
    return 0;
  for (d = c; *d; d++) {
    if (*d < '0' || *d > '9')
      return 0;
    n = n * 10u + (uint64_t)(*d - '0');
  }
  *v = *s == '-' ? 0u - n : n;
  return 1;
}

/* Calls FUNC with the COUNT words of W. Gives 0 for a refused call, else 1
 * with the result in *RES and *TRAP = 1 for a failure of the run (the
 * WebAssembly.RuntimeError of run-wasm.mjs). */
static int call(Engine *e, unsigned func, const uint64_t *w, unsigned count, uint64_t *res, int *trap) {
  EngineResult r = engine_call(e, func, w, count, res);
  *trap = r == ENGINE_HOST;
  return r != ENGINE_REFUSE;
}

/* A plain line: F[0] is the entry, F[1..N-1] are the arguments. */
static int plain(Engine *e, char **f, unsigned n) {
  uint64_t w[WORD_MAX];
  uint64_t res = 0;
  unsigned func = 0, i;
  int trap = 0;
  if (!engine_find(e, f[0], &func))
    return 0;
  for (i = 1; i < n; i++)
    if (!number(f[i], &w[i - 1]))
      return 0;
  if (!call(e, func, w, n - 1, &res, &trap))
    return 0;
  if (trap)
    puts("trap");
  if (!trap)
    printf("%llu\n", (unsigned long long)res);
  return 1;
}

/* 1 when a write word (from slot READS to slot SLOTS - 1) is not the poison
 * word. *OK gets 0 when a word is not in the memory. */
static int dirty(const Engine *e, uint64_t reads, uint64_t slots, int *ok) {
  uint64_t j, word = 0;
  int d = 0;
  for (j = reads; j < slots; j++) {
    if (!engine_word(e, 8 * j, &word)) {
      *ok = 0;
      return 0;
    }
    d = d || word != POISON;
  }
  return d;
}

/* Prints the flag and the write words of a step call with flag 1 or more. */
static int writes(const Engine *e, uint64_t flag, uint64_t reads, uint64_t slots) {
  uint64_t j, word = 0;
  printf("%llu", (unsigned long long)flag);
  for (j = reads; j < slots; j++) {
    if (!engine_word(e, 8 * j, &word))
      return 0;
    if (word == POISON)
      fputs(" -", stdout);
    if (word != POISON)
      printf(" %llu", (unsigned long long)word);
  }
  putchar('\n');
  return 1;
}

/* A step line: F[0] is `@N`, F[1] is the entry, F[2..N-1] are the fields
 * and then the reads. */
static int step(Engine *e, char **f, unsigned n) {
  uint64_t w[WORD_MAX];
  uint64_t slots = 0, flag = 0, j, reads;
  unsigned func = 0, k, i;
  int trap = 0, ok = 1, d;
  if (n < 2 || f[0][1] == '-' || !number(f[0] + 1, &slots) || !engine_find(e, f[1], &func))
    return 0;
  k = engine_params(e, func);
  if (n - 2 < k)
    return 0;
  for (i = 2; i < n; i++)
    if (!number(f[i], &w[i - 2]))
      return 0;
  reads = n - 2 - k;
  for (j = 0; j < reads; j++)
    if (!engine_put_word(e, 8 * j, w[k + j]))
      return 0;
  for (j = reads; j < slots; j++)
    if (!engine_put_word(e, 8 * j, POISON))
      return 0;
  if (!call(e, func, w, k, &flag, &trap))
    return 0;
  if (trap) {
    puts("trap");
    return 1;
  }
  if (flag != 0)
    return writes(e, flag, reads, slots);
  d = dirty(e, reads, slots, &ok);
  if (ok)
    puts(d ? "0 dirty" : "0");
  return ok;
}

/* Runs one case line. An empty line gives no row. Gives 0 for a bad line. */
static int run_line(Engine *e, char *line) {
  char *f[WORD_MAX];
  unsigned n = 0;
  char *t;
  line[strcspn(line, "\r\n")] = '\0';
  for (t = strtok(line, " "); t && n < WORD_MAX; t = strtok(NULL, " "))
    f[n++] = t;
  if (t)
    return 0;
  if (n == 0)
    return 1;
  return f[0][0] == '@' ? step(e, f, n) : plain(e, f, n);
}

int main(int argc, char **argv) {
  static Engine e;
  static char line[LINE_BYTES];
  unsigned char *bytes = NULL;
  size_t size = 0;
  EngineResult loaded;
  int ok = 1;
  if (argc != 3 || strcmp(argv[2], "-") != 0) {
    fputs("usage: build/nodetool FILE -\n", stderr);
    return 2;
  }
  if (!read_file(argv[1], &bytes, &size)) {
    fprintf(stderr, "nodetool: cannot read %s\n", argv[1]);
    return 1;
  }
  loaded = engine_load(&e, bytes, size);
  free(bytes);
  if (loaded != ENGINE_OK) {
    puts("rejected malformed");
    fprintf(stderr, "nodetool: %s\n", engine_message(&e));
    return 1;
  }
  while (ok && fgets(line, sizeof line, stdin))
    ok = (strchr(line, '\n') != NULL || feof(stdin)) && run_line(&e, line);
  engine_free(&e);
  if (!ok) {
    fprintf(stderr, "nodetool: bad line or call: %s\n", engine_message(&e));
    return 1;
  }
  return 0;
}
