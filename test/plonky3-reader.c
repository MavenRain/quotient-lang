/* Regression checks for the Plonky3 word reader and crate writer. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static int writer_rename(const char *from, const char *to);
#define rename writer_rename
#define main plonky3print_main
#include "../src/plonky3.c"
#undef main
#undef rename

static int rename_count;
static int fail_rename;

static int writer_rename(const char *from, const char *to)
{
  if (++rename_count == fail_rename) {
    errno = EIO;
    return -1;
  }
  return rename(from, to);
}

static int text_file(const char *path, const char *text)
{
  FILE *f = fopen(path, "w");
  if (f == NULL)
    return 0;
  const int ok = fputs(text, f) >= 0;
  return fclose(f) == 0 && ok;
}

static int has_text(const char *path, const char *text)
{
  char buffer[64];
  FILE *f = fopen(path, "r");
  if (f == NULL)
    return 0;
  const size_t count = fread(buffer, 1, sizeof buffer, f);
  const int ok = count == strlen(text) && memcmp(buffer, text, count) == 0 && !ferror(f);
  return fclose(f) == 0 && ok;
}

/* A refused write must preserve both existing files, even if installation of
   the second file fails after the first has been installed. */
static int check_write_refusal(int blocker)
{
  static unsigned int directory_number;
  const char *base = getenv("TMPDIR");
  char dir[512];
  const int length = snprintf(dir, sizeof dir, "%s/quotient-plonky3-write-%lu-%u",
                              base != NULL && base[0] != '\0' ? base : "/tmp",
                              (unsigned long)getpid(), directory_number++);
  if (length < 0 || (size_t)length >= sizeof dir || mkdir(dir, 0700) != 0) {
    fprintf(stderr, "FAIL plonky3 writer refusal %d: cannot make the directory %s\n", blocker, dir);
    return 1;
  }
  char cargo[sizeof dir + sizeof "/Cargo.toml"];
  char src[sizeof dir + sizeof "/src"];
  char lib[sizeof dir + sizeof "/src/lib.rs"];
  char stage[sizeof dir + sizeof "/.plonky3print"];
  snprintf(cargo, sizeof cargo, "%s/Cargo.toml", dir);
  snprintf(src, sizeof src, "%s/src", dir);
  snprintf(lib, sizeof lib, "%s/src/lib.rs", dir);
  snprintf(stage, sizeof stage, "%s/.plonky3print", dir);
  /* Empty circuit, empty input block and empty witness block. */
  uint32_t word[] = {1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0};
  Words w = {word, sizeof word / sizeof *word, sizeof word / sizeof *word};
  Entry e = {0};
  const Crate c = {"empty", &e, &w};
  int ok = check_entry(&e, &w) == NULL && text_file(cargo, "keep manifest\n");
  if (blocker == 0)
    ok = ok && text_file(src, "keep src\n");
  else
    ok = ok && mkdir(src, 0700) == 0 &&
         (blocker == 1 ? mkdir(lib, 0700) == 0 : text_file(lib, "keep source\n"));
  rename_count = 0;
  fail_rename = blocker >= 2 ? blocker - 1 : 0;
  if (ok)
    ok = !write_crate(dir, &c) && has_text(cargo, "keep manifest\n");
  fail_rename = 0;
  struct stat st;
  if (blocker == 0)
    ok = ok && has_text(src, "keep src\n");
  else if (blocker == 1)
    ok = ok && stat(lib, &st) == 0 && S_ISDIR(st.st_mode);
  else
    ok = ok && has_text(lib, "keep source\n");
  ok = ok && stat(stage, &st) != 0 && errno == ENOENT;
  remove(lib);
  remove(src);
  remove(cargo);
  remove(dir);
  if (!ok)
    fprintf(stderr, "FAIL plonky3 writer refusal %d: existing files changed or artifacts remain\n", blocker);
  return !ok;
}

static int check_words(const char *name, uint32_t *word, size_t count, const char *expected)
{
  Words w = {word, count, count};
  Entry e = {0};
  const char *msg = check_entry(&e, &w);
  if ((msg == NULL && expected == NULL) ||
      (msg != NULL && expected != NULL && strcmp(msg, expected) == 0))
    return 0;
  fprintf(stderr, "FAIL plonky3 reader %s: want %s, got %s\n", name,
          expected == NULL ? "accept" : expected, msg == NULL ? "accept" : msg);
  return 1;
}

static int check_read_error(void)
{
  const char text[] = "1 1 1 0 0 0 0 0 1 1 1 0 0\n";
  int descriptors[2];
  const int saved = dup(STDIN_FILENO);
  if (saved < 0 || pipe(descriptors) != 0) {
    if (saved >= 0)
      close(saved);
    fputs("FAIL plonky3 read error: cannot prepare input\n", stderr);
    return 1;
  }
  const ssize_t count = write(descriptors[1], text, sizeof text - 1);
  close(descriptors[1]);
  if (count != (ssize_t)(sizeof text - 1) || dup2(descriptors[0], STDIN_FILENO) < 0) {
    close(descriptors[0]);
    close(saved);
    fputs("FAIL plonky3 read error: cannot redirect input\n", stderr);
    return 1;
  }
  close(descriptors[0]);
  clearerr(stdin);
  /* Keep a complete entry in the stdio buffer, then make the next read fail. */
  const int first = getchar();
  const int buffered = first != EOF && ungetc(first, stdin) != EOF;
  close(STDIN_FILENO);
  Words w = {NULL, 0, 0};
  const char *msg = read_words(&w);
  const int read_failed = ferror(stdin);
  const int restored = dup2(saved, STDIN_FILENO) >= 0;
  close(saved);
  clearerr(stdin);
  free(w.word);
  if (buffered && read_failed && restored && msg != NULL &&
      strcmp(msg, "the input is not read") == 0)
    return 0;
  fprintf(stderr, "FAIL plonky3 read error: want refusal, got %s\n",
          msg == NULL ? "accept" : msg);
  return 1;
}

/* These accepted circuits check edge cases in the printed crate: an empty
   trace, used and unused weight 0, and a circuit with no output. */
static int check_render(const char *name, uint32_t *word, size_t count,
                        const char *want, const char *absent)
{
  Words w = {word, count, count};
  Entry e = {0};
  const char *msg = check_entry(&e, &w);
  FILE *f = tmpfile();
  int ok = msg == NULL && f != NULL;
  if (ok) {
    const Crate c = {name, &e, &w};
    put_lib(f, &c);
    ok = !ferror(f) && fseek(f, 0, SEEK_SET) == 0;
    if (ok) {
      char text[16384];
      const size_t length = fread(text, 1, sizeof text - 1, f);
      text[length] = '\0';
      ok = !ferror(f) && feof(f) && strstr(text, want) != NULL &&
           (absent == NULL || strstr(text, absent) == NULL);
    }
  }
  if (f != NULL && fclose(f) != 0)
    ok = 0;
  if (!ok)
    fprintf(stderr, "FAIL plonky3 render %s: expected %s without %s\n",
            name, want, absent == NULL ? "a forbidden fragment" : absent);
  return !ok;
}

#define RENDER(name, words, want, absent) check_render(name, words, sizeof words / sizeof *words, want, absent)

int main(void)
{
  uint32_t exact[] = {
    1, 1, 1, 0, 1, 1, 1, 5, 0, 0,
    0,
    1, 1, 1, 1, 7, 1, 7
  };
  uint32_t bad_weights[] = {
    1, 1, 1, 0, 1, 1, 1, 5, 0, 0,
    0,
    1, 1, 1, 2, 7, 1, 7
  };
  uint32_t bad_outputs[] = {
    1, 1, 1, 0, 1, 1, 1, 5, 0, 0,
    0,
    1, 1, 1, 1, 7, 2, 7
  };
  uint32_t max_weights_short[] = {
    1, 1, 1, 0, UINT32_MAX, 0, 0,
    0,
    1, 1, 1, UINT32_MAX, 0
  };
  uint32_t short_output[] = {
    1, 1, 1, 0, 1, 1, 1, 5, 0, 0,
    0,
    1, 1, 1, 1, 7, 1
  };
  int failed = 0;
  failed += check_words("exact counts", exact, sizeof exact / sizeof *exact, NULL);
  failed += check_words("weight count not m", bad_weights, sizeof bad_weights / sizeof *bad_weights,
                        "the weight count is not the circuit weight count");
  failed += check_words("output count not p", bad_outputs, sizeof bad_outputs / sizeof *bad_outputs,
                        "the output count is not the circuit output count");
  failed += check_words("max weight count short", max_weights_short,
                        sizeof max_weights_short / sizeof *max_weights_short, SHORT);
  failed += check_words("short output element", short_output, sizeof short_output / sizeof *short_output,
                        SHORT);
  failed += check_read_error();
  for (int blocker = 0; blocker < 6; blocker++)
    failed += check_write_refusal(blocker);
  uint32_t empty[] = {1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0};
  uint32_t weightused[] = {1, 1, 1, 0, 1, 1, 1, 5, 0, 0, 0, 1, 1, 1, 1, 7, 1, 7};
  uint32_t weightunused[] = {1, 1, 1, 0, 1, 0, 0, 0, 1, 1, 1, 1, 7, 0};
  uint32_t nooutput[] = {1, 1, 1, 1, 0, 0, 0, 1, 3, 1, 1, 1, 0, 0};
  failed += RENDER("empty", empty, "pub const WIDTH: usize = 1;", "rejects_mutated_output");
  failed += RENDER("weightused", weightused, "fn rejects_mutated_weight()", "accepts_mutated_weight");
  failed += RENDER("weightunused", weightunused, "fn accepts_mutated_weight()", "rejects_mutated_weight");
  failed += RENDER("nooutput", nooutput, "fn accepts_witness()", "rejects_mutated_output");
  if (failed != 0)
    return 1;
  puts("plonky3 reader: 6 checked");
  puts("plonky3 writer refusals: 6 checked");
  puts("plonky3 render: 4 checked");
  return 0;
}
