/* mcptool: the MCP rows of test/gate.sh (S14 u2, Q-S14-7 (a)): the port of
 * permit-lang 279f3c2 test/mcptool.c.
 *
 * `mcptool DIR/NAME.in ...` runs each row. `build/langc mcp` (`build/langc
 * --kit mcp` when NAME starts with kit-) reads NAME.in on stdin. Its stdout
 * must equal DIR/NAME.out byte for byte, its stderr must be empty and it must
 * exit 0. The method is the one of evolve-lang test/mcp.c: `system` runs the
 * server with the three streams redirected. mcptool prints a FAIL line for
 * each bad row, then `mcp rows: N passed`. It exits 0 when there is a row and
 * each row passes, else 1. Run it from the repo root.
 */
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
  char out[64];
  char err[64];
  char limit[64];
  char cli_out[64];
  char cli_err[64];
  char req[64];
  char want[64];
} McpPaths;

static McpPaths paths;

static int init_paths(void) {
  long pid = (long)getpid();
  int ok = 1;
  int n;
  n = snprintf(paths.out, sizeof paths.out, "build/mcptool-%ld.out", pid);
  ok &= n > 0 && (size_t)n < sizeof paths.out;
  n = snprintf(paths.err, sizeof paths.err, "build/mcptool-%ld.err", pid);
  ok &= n > 0 && (size_t)n < sizeof paths.err;
  n = snprintf(paths.limit, sizeof paths.limit, "build/mcptool-%ld-limit.in", pid);
  ok &= n > 0 && (size_t)n < sizeof paths.limit;
  n = snprintf(paths.cli_out, sizeof paths.cli_out, "build/mcptool-%ld-cli.out", pid);
  ok &= n > 0 && (size_t)n < sizeof paths.cli_out;
  n = snprintf(paths.cli_err, sizeof paths.cli_err, "build/mcptool-%ld-cli.err", pid);
  ok &= n > 0 && (size_t)n < sizeof paths.cli_err;
  n = snprintf(paths.req, sizeof paths.req, "build/mcptool-%ld-req.in", pid);
  ok &= n > 0 && (size_t)n < sizeof paths.req;
  n = snprintf(paths.want, sizeof paths.want, "build/mcptool-%ld-want.out", pid);
  ok &= n > 0 && (size_t)n < sizeof paths.want;
  return ok;
}

static void cleanup_paths(void) {
  (void)remove(paths.out);
  (void)remove(paths.err);
  (void)remove(paths.limit);
  (void)remove(paths.cli_out);
  (void)remove(paths.cli_err);
  (void)remove(paths.req);
  (void)remove(paths.want);
}

/* same_bytes returns 1 when the files at a and b open and hold the same
 * bytes. */
static int same_bytes(const char *a, const char *b) {
  FILE *fa = fopen(a, "rb");
  FILE *fb = fopen(b, "rb");
  int same = 0;
  if (fa != NULL && fb != NULL) {
    int ca = fgetc(fa);
    int cb = fgetc(fb);
    while (ca == cb && ca != EOF) {
      ca = fgetc(fa);
      cb = fgetc(fb);
    }
    same = ca == cb;
  }
  if (fa != NULL) {
    fclose(fa);
  }
  if (fb != NULL) {
    fclose(fb);
  }
  return same;
}

/* is_empty returns 1 when the file at path opens and holds no byte. */
static int is_empty(const char *path) {
  FILE *f = fopen(path, "rb");
  int empty = 0;
  if (f != NULL) {
    empty = fgetc(f) == EOF;
    fclose(f);
  }
  return empty;
}

/* run_row runs the row of the request file in and returns 1 when it passes. */
static int run_row(const char *in) {
  char want[512];
  char command[1024];
  size_t len = strlen(in);
  const char *slash = strrchr(in, '/');
  const char *base = slash == NULL ? in : slash + 1;
  const char *mode = strncmp(base, "kit-", 4) == 0 ? "--kit " : "";
  int n;
  int status;
  if (len < 4 || strcmp(in + len - 3, ".in") != 0 || len + 2 > sizeof want) {
    printf("FAIL mcp %s: the name does not end in .in, or it is too long\n", in);
    return 0;
  }
  memcpy(want, in, len - 3);
  memcpy(want + len - 3, ".out", 5);
  n = snprintf(command, sizeof command, "build/langc %smcp <%s >%s 2>%s", mode, in, paths.out, paths.err);
  if (n < 0 || (size_t)n >= sizeof command) {
    printf("FAIL mcp %s: the command is too long\n", in);
    return 0;
  }
  status = system(command);
  if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    printf("FAIL mcp %s: langc mcp did not exit 0 (status %d)\n", in, status);
    return 0;
  }
  if (!same_bytes(want, paths.out)) {
    printf("FAIL mcp %s: the stdout is not %s\n", in, want);
    return 0;
  }
  if (!is_empty(paths.err)) {
    printf("FAIL mcp %s: the stderr is not empty\n", in);
    return 0;
  }
  return 1;
}

static int test_broken_stdout(void) {
  int output[2];
  if (pipe(output) != 0) return 0;
  close(output[0]);
  pid_t child = fork();
  if (child == 0) {
    int input = open("test/mcp/lifecycle.in", O_RDONLY);
    if (input < 0 || dup2(input, STDIN_FILENO) < 0 || dup2(output[1], STDOUT_FILENO) < 0 ||
        signal(SIGPIPE, SIG_DFL) == SIG_ERR) _exit(127);
    close(input);
    close(output[1]);
    execl("build/langc", "build/langc", "mcp", (char *)NULL);
    _exit(127);
  }
  close(output[1]);
  int status;
  return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 2;
}

static int test_crlf_at_limit(void) {
  const char request[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\"}";
  const char want[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{}}\n";
  char command[512];
  FILE *input = fopen(paths.limit, "wb");
  if (input == NULL) return 0;
  fputs(request, input);
  for (size_t n = strlen(request); n < 1048576u; n++) {
    fputc(' ', input);
  }
  fputs("\r\n", input);
  int written = !ferror(input);
  if (fclose(input) != 0 || !written) return 0;
  int cn = snprintf(command, sizeof command, "build/langc mcp <%s >%s 2>%s", paths.limit, paths.out, paths.err);
  if (cn < 0 || (size_t)cn >= sizeof command) return 0;
  if (system(command) != 0 || !is_empty(paths.err)) return 0;
  FILE *output = fopen(paths.out, "rb");
  if (output == NULL) return 0;
  char got[sizeof want + 1];
  size_t n = fread(got, 1, sizeof got, output);
  int same = !ferror(output) && n == sizeof want - 1 && memcmp(got, want, n) == 0;
  fclose(output);
  return same;
}

typedef struct {
  const char *label;
  const char *cli_args;
  const char *mcp_args;
} CircuitCase;

/* write_circuit_want encodes the CLI stdout file at in_path into one MCP
 * tools/call reply at out_path, using the JSON escape rules of jsonout.c. */
static int write_circuit_want(const char *in_path, const char *out_path) {
  FILE *in = fopen(in_path, "rb");
  FILE *out = fopen(out_path, "wb");
  int ok = in != NULL && out != NULL;
  if (ok) {
    fputs("{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"", out);
    int c;
    while ((c = fgetc(in)) != EOF) {
      if (c == '"') {
        fputs("\\\"", out);
      } else if (c == '\\') {
        fputs("\\\\", out);
      } else if (c == '\n') {
        fputs("\\n", out);
      } else if (c == '\t') {
        fputs("\\t", out);
      } else if (c < 0x20) {
        fprintf(out, "\\u%04x", (unsigned)c);
      } else {
        fputc(c, out);
      }
    }
    fputs("\"}],\"isError\":false}}\n", out);
    ok = !ferror(in) && !ferror(out);
  }
  if (in != NULL) {
    fclose(in);
  }
  if (out != NULL && fclose(out) != 0) {
    ok = 0;
  }
  return ok;
}

/* run_circuit_case checks byte-for-byte CLI parity for one circuit tools/call. */
static int run_circuit_case(const CircuitCase *c) {
  char command[1024];
  int n = snprintf(command, sizeof command, "build/langc --kit circuit %s >%s 2>%s", c->cli_args, paths.cli_out, paths.cli_err);
  if (n < 0 || (size_t)n >= sizeof command) {
    printf("FAIL mcp circuit %s: CLI command is too long\n", c->label);
    return 0;
  }
  int status = system(command);
  if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0 || !is_empty(paths.cli_err)) {
    printf("FAIL mcp circuit %s: CLI exited %d or wrote stderr\n", c->label, status);
    return 0;
  }
  FILE *req = fopen(paths.req, "wb");
  if (req == NULL) {
    printf("FAIL mcp circuit %s: cannot open %s\n", c->label, paths.req);
    return 0;
  }
  fprintf(req, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"circuit\",\"arguments\":%s}}\n", c->mcp_args);
  int req_ok = !ferror(req);
  if (fclose(req) != 0 || !req_ok) {
    printf("FAIL mcp circuit %s: cannot write %s\n", c->label, paths.req);
    return 0;
  }
  n = snprintf(command, sizeof command, "build/langc --kit mcp <%s >%s 2>%s", paths.req, paths.out, paths.err);
  if (n < 0 || (size_t)n >= sizeof command) {
    printf("FAIL mcp circuit %s: MCP command is too long\n", c->label);
    return 0;
  }
  status = system(command);
  if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0 || !is_empty(paths.err)) {
    printf("FAIL mcp circuit %s: MCP exited %d or wrote stderr\n", c->label, status);
    return 0;
  }
  if (!write_circuit_want(paths.cli_out, paths.want)) {
    printf("FAIL mcp circuit %s: cannot encode CLI output\n", c->label);
    return 0;
  }
  if (!same_bytes(paths.want, paths.out)) {
    printf("FAIL mcp circuit %s: MCP text is not the CLI stdout\n", c->label);
    return 0;
  }
  return 1;
}

static int test_circuit_parity(void) {
  static const CircuitCase cases[] = {
    {"defaults", "test/circuit/step-arith-e1.lang",
     "{\"path\":\"test/circuit/step-arith-e1.lang\"}"},
    {"entries", "test/circuit/step-arith-e1.lang --entries 1",
     "{\"path\":\"test/circuit/step-arith-e1.lang\",\"entries\":1}"},
    {"entries-dot0", "test/circuit/step-arith-e1.lang --entries 1",
     "{\"path\":\"test/circuit/step-arith-e1.lang\",\"entries\":1.0}"},
    {"entries-exp", "test/circuit/step-babybear-e2.lang --field babybear --entries 2",
     "{\"path\":\"test/circuit/step-babybear-e2.lang\",\"field\":\"babybear\",\"entries\":0.2e1}"},
    {"entries-negexp", "test/circuit/step-arith-e1.lang --entries 1",
     "{\"path\":\"test/circuit/step-arith-e1.lang\",\"entries\":100e-2}"},
    {"babybear", "test/circuit/step-babybear-e2.lang --field babybear --entries 2",
     "{\"path\":\"test/circuit/step-babybear-e2.lang\",\"field\":\"babybear\",\"entries\":2}"},
    {"step", "test/circuit/refuse-multi-step.lang --step Pay --entries 1",
     "{\"path\":\"test/circuit/refuse-multi-step.lang\",\"step\":\"Pay\",\"entries\":1}"},
    {"witness", "test/circuit/step-babybear-e2.lang --field babybear --entries 2 --witness test/circuit/step-babybear-e2.wit",
     "{\"path\":\"test/circuit/step-babybear-e2.lang\",\"field\":\"babybear\",\"entries\":2,\"witness\":\"test/circuit/step-babybear-e2.wit\"}"},
    {"compose", "test/circuit/compose-valid.lang --compose v12",
     "{\"path\":\"test/circuit/compose-valid.lang\",\"compose\":\"v12\"}"},
    {"compose-bb", "test/circuit/compose-valid.lang --compose v12 --field babybear",
     "{\"path\":\"test/circuit/compose-valid.lang\",\"compose\":\"v12\",\"field\":\"babybear\"}"},
    {"arith-bb-e1", "test/circuit/step-arith-e1.lang --field babybear --entries 1",
     "{\"path\":\"test/circuit/step-arith-e1.lang\",\"field\":\"babybear\",\"entries\":1}"}
  };
  int total = (int)(sizeof cases / sizeof cases[0]);
  int passed = 0;
  for (int i = 0; i < total; i++) {
    passed += run_circuit_case(&cases[i]);
  }
  printf("mcp circuit: %d of %d\n", passed, total);
  return passed == total ? 0 : 1;
}

int main(int argc, char **argv) {
  if (!init_paths()) {
    puts("FAIL mcp: cannot initialize temp paths");
    return 1;
  }
  int rc;
  if (argc == 2 && strcmp(argv[1], "--stdio") == 0) {
    int broken = test_broken_stdout();
    int crlf = test_crlf_at_limit();
    if (!broken) puts("FAIL mcp broken stdout: expected exit 2");
    if (!crlf) puts("FAIL mcp CRLF at line limit: expected a ping reply");
    printf("mcp stdio: %d of 2\n", broken + crlf);
    rc = broken && crlf ? 0 : 1;
  } else if (argc == 2 && strcmp(argv[1], "--circuit") == 0) {
    rc = test_circuit_parity();
  } else {
    int passed = 0;
    int i;
    for (i = 1; i < argc; i++) {
      passed += run_row(argv[i]);
    }
    printf("mcp rows: %d passed\n", passed);
    rc = argc > 1 && passed == argc - 1 ? 0 : 1;
  }
  cleanup_paths();
  return rc;
}
