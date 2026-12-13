/* The langc command line. SHARED by the tcc kits.
   Exit 0: ok. Exit 1: the program is refused. Exit 2: usage or IO.
   fmt (Q-S12-1): exit 1 = not canonical under --check, exit 2 = refused. */
#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "circuit.h"
#include "front/check.h"
#include "front/fmt.h"
#include "front/front.h"
#include "front/json.h"
#include "front/lower.h"
#include "front/parser.h"
#include "mcp.h"
#include "target.h"

#define ARENA_LIMIT_BYTES ((size_t)1 << 30)

typedef enum {
  CMD_CHECK,
  CMD_EVAL,
  CMD_IR,
  CMD_ABI,
  CMD_BUILD,
  CMD_CIRCUIT,
  CMD_IND,
  CMD_FOOTPRINT,
  CMD_REPORT,
  CMD_FMT,
  CMD_MCP,
} Command;

typedef struct {
  Command command;
  const char *prog_path;
  const char *entry;
  char **args;
  int arg_count;
  const char *out_path;
  int runtime;
  int json;
  CheckMode mode; /* orbit-lang S3: --kit selects the kit mode */
  int fmt_check; /* S12 u2c: fmt --check */
  CircuitOpts circuit; /* S17 u2: circuit --field/--entries/--step */
  FILE *out; /* stdout, or the output of an MCP tool (S14 u2); NULL is stdout */
  FILE *err; /* stderr, or the error output of an MCP tool; NULL is stderr */
} Options;

static const struct {
  const char *word;
  Command command;
} COMMANDS[] = {
  {"check", CMD_CHECK},
  {"eval", CMD_EVAL},
  {"ir", CMD_IR},
  {"abi", CMD_ABI},
  {"build", CMD_BUILD},
  {"circuit", CMD_CIRCUIT},
  {"ind", CMD_IND},
  {"footprint", CMD_FOOTPRINT},
  {"report", CMD_REPORT},
  {"fmt", CMD_FMT},
  {"mcp", CMD_MCP},
};

static int usage(FILE *err) {
  fputs("usage: langc [--kit] check [--json] PROG\n"
        "       langc [--kit] eval PROG NAME [ARGS...]\n"
        "       langc [--kit] ir PROG\n"
        "       langc [--kit] abi PROG [--text]\n"
        "       langc [--kit] build PROG -o OUT [--runtime]\n"
        "       langc [--kit] circuit PROG [--field bn254|babybear] [--entries N] [--step FAMILY] [--witness FILE] [--compose DEF]\n"
        "       langc [--kit] ind PROG\n"
        "       langc [--kit] report PROG\n"
        "       langc [--kit] fmt PROG [--check]\n"
        "       langc [--kit] mcp\n"
        "       langc footprint MODULE.wasm\n"
        "--kit: the kit mode, the trusted test scope of the kit gate\n", err);
  return 2;
}

static int find_command(const char *word, Command *out) {
  for (size_t i = 0; i < sizeof COMMANDS / sizeof COMMANDS[0]; i++) {
    if (strcmp(COMMANDS[i].word, word) == 0) {
      *out = COMMANDS[i].command;
      return 1;
    }
  }
  return 0;
}

/* The output of OPT: stdout when OUT is NULL (a test tool sets no
   stream). */
static FILE *opt_out(const Options *opt) {
  return opt->out != NULL ? opt->out : stdout;
}

/* The error output of OPT: stderr when ERR is NULL. */
static FILE *opt_err(const Options *opt) {
  return opt->err != NULL ? opt->err : stderr;
}

static int parse_build_options(int argc, char **argv, Options *opt, Diag *diag) {
  for (int i = 3; i < argc; i++) {
    int is_out = strcmp(argv[i], "-o") == 0 && i + 1 < argc;
    int is_runtime = strcmp(argv[i], "--runtime") == 0;
    if (!is_out && !is_runtime) return diag_fail(diag, "USAGE", NULL, "unknown build argument '%s'", argv[i]);
    opt->out_path = is_out ? argv[i + 1] : opt->out_path;
    opt->runtime |= is_runtime;
    i += is_out;
  }
  return opt->out_path != NULL ? 1 : diag_fail(diag, "USAGE", NULL, "build needs -o OUT");
}

static int parse_circuit_entries(const char *s, uint32_t *out) {
  uint32_t n = 0;
  if (s[0] == '\0') return 0;
  for (size_t i = 0; s[i] != '\0'; i++) {
    unsigned d = (unsigned)(unsigned char)s[i] - (unsigned)'0';
    if (d > 9u || n > CIRCUIT_ENTRY_BOUND_MAX) return 0;
    n = n * 10u + d;
  }
  if (n < 1u || n > CIRCUIT_ENTRY_BOUND_MAX) return 0;
  *out = n;
  return 1;
}

static int parse_circuit_options(int argc, const char *const *argv, Options *opt, Diag *diag) {
  int entries_set = 0;
  int opts_done = 0;
  opt->prog_path = NULL;
  opt->circuit.field = CIRCUIT_FIELD_BN254;
  opt->circuit.entries = CIRCUIT_ENTRY_BOUND_DEFAULT;
  opt->circuit.step_family = NULL;
  opt->circuit.witness_path = NULL;
  opt->circuit.compose_def = NULL;
  for (int i = 2; i < argc; i++) {
    if (!opts_done && strcmp(argv[i], "--") == 0) {
      opts_done = 1;
    } else if (!opts_done && strcmp(argv[i], "--field") == 0) {
      if (i + 1 >= argc) return diag_fail(diag, "USAGE", NULL, "--field needs bn254 or babybear");
      i++;
      if (strcmp(argv[i], "bn254") == 0) opt->circuit.field = CIRCUIT_FIELD_BN254;
      else if (strcmp(argv[i], "babybear") == 0) opt->circuit.field = CIRCUIT_FIELD_BABYBEAR;
      else return diag_fail(diag, "USAGE", NULL, "unknown circuit field '%s'", argv[i]);
    } else if (!opts_done && strcmp(argv[i], "--entries") == 0) {
      if (i + 1 >= argc) return diag_fail(diag, "USAGE", NULL, "--entries needs a number in 1..64");
      i++;
      if (!parse_circuit_entries(argv[i], &opt->circuit.entries))
        return diag_fail(diag, "USAGE", NULL, "--entries must be in 1..64");
      entries_set = 1;
    } else if (!opts_done && strcmp(argv[i], "--step") == 0) {
      if (i + 1 >= argc || argv[i + 1][0] == '\0')
        return diag_fail(diag, "USAGE", NULL, "--step needs a family name");
      i++;
      opt->circuit.step_family = argv[i];
    } else if (!opts_done && strcmp(argv[i], "--witness") == 0) {
      if (i + 1 >= argc || argv[i + 1][0] == '\0')
        return diag_fail(diag, "USAGE", NULL, "--witness needs a file");
      i++;
      opt->circuit.witness_path = argv[i];
    } else if (!opts_done && strcmp(argv[i], "--compose") == 0) {
      if (i + 1 >= argc || argv[i + 1][0] == '\0')
        return diag_fail(diag, "USAGE", NULL, "--compose needs a definition name");
      i++;
      opt->circuit.compose_def = argv[i];
    } else if (!opts_done && argv[i][0] == '-') {
      return diag_fail(diag, "USAGE", NULL, "unknown circuit argument '%s'", argv[i]);
    } else if (opt->prog_path == NULL) {
      opt->prog_path = argv[i];
    } else {
      return diag_fail(diag, "USAGE", NULL, "unknown circuit argument '%s'", argv[i]);
    }
  }
  if (opt->circuit.compose_def != NULL) {
    if (opt->circuit.step_family != NULL)
      return diag_fail(diag, "USAGE", NULL, "--compose cannot combine with --step");
    if (opt->circuit.witness_path != NULL)
      return diag_fail(diag, "USAGE", NULL, "--compose cannot combine with --witness");
    if (entries_set)
      return diag_fail(diag, "USAGE", NULL, "--compose cannot combine with --entries");
  }
  return opt->prog_path != NULL ? 1 : diag_fail(diag, "USAGE", NULL, "circuit needs a program path");
}

static int parse_options(int argc, char **argv, Options *opt, Diag *diag) {
  memset(opt, 0, sizeof *opt);
  /* mcp takes no program path and no other argument (S14 u2, Q-S14-2 (a)). */
  int found = argc >= 2 && find_command(argv[1], &opt->command);
  if (found && opt->command == CMD_MCP)
    return argc == 2 ? 1 : diag_fail(diag, "USAGE", NULL, "mcp takes no arguments");
  if (!found || argc < 3) {
    return diag_fail(diag, "USAGE", NULL, "expected a command and a program path");
  }
  opt->prog_path = argv[2];
  switch (opt->command) {
    case CMD_CHECK: {
      /* S13 u3 (Q-S13-1 (a)): `check --json PROG` and `check PROG --json`
         give the v1 JSON line. */
      int lead = strcmp(argv[2], "--json") == 0;
      int trail = !lead && argc == 4 && strcmp(argv[3], "--json") == 0;
      opt->json = lead || trail;
      if (lead && argc < 4) return diag_fail(diag, "USAGE", NULL, "check --json needs a program path");
      opt->prog_path = argv[2 + lead];
      if (lead && strcmp(opt->prog_path, "--json") == 0)
        return diag_fail(diag, "USAGE", NULL, "check takes --json only once");
      return argc == 3 + opt->json ? 1 : diag_fail(diag, "USAGE", NULL, "check takes only --json and the program");
    }
    case CMD_FOOTPRINT:
    case CMD_IND:
    case CMD_REPORT:
    case CMD_IR:
      return argc == 3 ? 1 : diag_fail(diag, "USAGE", NULL, "too many arguments");
    case CMD_ABI:
      /* The JSON ABI is the default; --text gives the C-K4-16 lines (C-c7-1). */
      opt->json = argc == 3;
      return argc == 3 || (argc == 4 && strcmp(argv[3], "--text") == 0) ? 1
        : diag_fail(diag, "USAGE", NULL, "abi takes only --text after the program");
    case CMD_FMT:
      opt->fmt_check = argc == 4 && strcmp(argv[3], "--check") == 0;
      return argc == 3 || opt->fmt_check ? 1 : diag_fail(diag, "USAGE", NULL, "fmt takes only --check after the program");
    case CMD_EVAL:
      if (argc < 4) return diag_fail(diag, "USAGE", NULL, "eval needs a definition name");
      opt->entry = argv[3];
      opt->args = argv + 4;
      opt->arg_count = argc - 4;
      return 1;
    case CMD_BUILD:
      return parse_build_options(argc, argv, opt, diag);
    case CMD_CIRCUIT:
      return parse_circuit_options(argc, (const char *const *)argv, opt, diag);
    case CMD_MCP: /* returned before the switch */
      break;
  }
  return 0;
}

static int read_source(Arena *arena, const char *path, char **out, size_t *len, Diag *diag) {
  FILE *file = fopen(path, "rb");
  if (file == NULL) return diag_fail(diag, "IO", NULL, "cannot open %s", path);
  char *buf = arena_alloc(arena, SOURCE_MAX_BYTES + 1);
  size_t count = buf == NULL ? 0 : fread(buf, 1, SOURCE_MAX_BYTES + 1, file);
  int read_error = ferror(file);
  fclose(file);
  if (buf == NULL) return diag_fail(diag, "OOM", NULL, "no memory for %s", path);
  if (read_error) return diag_fail(diag, "IO", NULL, "cannot read %s", path);
  if (count > SOURCE_MAX_BYTES) return diag_fail(diag, "IO_SIZE", NULL, "%s is larger than %zu bytes", path, SOURCE_MAX_BYTES);
  *out = buf;
  *len = count;
  return 1;
}

/* Lowers the entries and the footprint section (S9 u4), then runs the ir,
   abi or build command. */
static int run_target(const Options *opt, const DeclList *decls, Machine *machine, Diag *diag) {
  IrProgram prog;
  FILE *out;
  size_t i;
  int ok = 1;
  if (!lower_program(machine, &prog) || !lower_footprint(machine, decls, &prog)) {
    if (opt->command == CMD_CIRCUIT && diag->set && diag->code != NULL &&
        (strcmp(diag->code, "REFUSE_LOWER") == 0 || strcmp(diag->code, "REFUSE_RUNTIME_TREE") == 0) &&
        (strcmp(diag->def, "nodeDigest") == 0 || strcmp(diag->def, "emptyDigest") == 0))
      diag->code = "REFUSE_CIRCUIT";
    return 1;
  }
  switch (opt->command) {
    case CMD_IR:
      ir_print(&prog, stdout);
      return 0;
    case CMD_ABI:
      for (i = 0; i < prog.func_count && ok; i++) ok = target_abi_line(&prog.funcs[i], stdout, stderr);
      return ok ? 0 : 1;
    case CMD_CIRCUIT:
      if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
        return diag_fail(diag, "IO", NULL, "cannot handle circuit write errors") + 2;
      if (!circuit_emit_program(machine, decls, &prog, &opt->circuit, opt_out(opt)))
        return diag->set && diag->code != NULL && strcmp(diag->code, "IO") == 0 ? 2 : 1;
      return 0;
    case CMD_CHECK:
    case CMD_EVAL:
    case CMD_BUILD:
    case CMD_IND:
    case CMD_FOOTPRINT:
    case CMD_REPORT:
    case CMD_FMT:
    case CMD_MCP:
      break;
  }
  out = fopen(opt->out_path, "wb");
  if (out == NULL) return diag_fail(diag, "IO", NULL, "cannot write '%s'", opt->out_path) + 1;
  ok = target_write(&prog, opt->runtime ? TARGET_PART_RUNTIME : TARGET_PART_MAIN, out, stderr);
  return fclose(out) == 0 && ok ? 0 : 1;
}

/* Prints the Ind operand OPD: `a.NAME`, `b.NAME`, the closed def name or the
   numeral (S5 unit 5, Q-S5-32 (a)). */
static void ind_operand_print(const IndOperand *opd, FILE *out) {
  switch (opd->kind) {
    case IND_OPD_FIELD_A:
      fprintf(out, "a.%s", opd->name);
      return;
    case IND_OPD_FIELD_B:
      fprintf(out, "b.%s", opd->name);
      return;
    case IND_OPD_CONST:
      if (opd->name != NULL) {
        fputs(opd->name, out);
      } else {
        fprintf(out, "%llu", (unsigned long long)opd->nat);
      }
      return;
  }
}

/* Prints the Ind matrix IND (S5 unit 5, Q-S5-32 (a)): one line for each row in
   row order, `A B: ind`, `A B: dep` or `A B: ind-if C1 and C2`. A clause is
   `(L1 or L2)` and a literal is `X != Y`. A clause that is equal to an earlier
   clause of the row is not printed again (the AND is idempotent). Returns 0,
   or 1 on a write error. */
static int ind_print(const IndMatrix *ind, FILE *out) {
  for (uint32_t r = 0; r < ind->row_count; r++) {
    const IndRow *row = &ind->rows[r];
    uint32_t shown = 0;
    fprintf(out, "%s %s: ", row->a, row->b);
    switch (row->verdict) {
      case IND_ALWAYS:
        fputs("ind", out);
        break;
      case IND_DEP:
        fputs("dep", out);
        break;
      case IND_IF:
        fputs("ind-if", out);
        for (uint32_t c = 0; c < row->clause_count; c++) {
          if (ind_clause_seen(row, c)) continue;
          const IndClause *clause = &row->clauses[c];
          fputs(shown == 0 ? " (" : " and (", out);
          shown++;
          for (uint32_t l = 0; l < clause->lit_count; l++) {
            fputs(l == 0 ? "" : " or ", out);
            ind_operand_print(&clause->lits[l].left, out);
            fputs(" != ", out);
            ind_operand_print(&clause->lits[l].right, out);
          }
          fputs(")", out);
        }
        break;
    }
    fputs("\n", out);
  }
  return ferror(out) ? 1 : 0;
}

/* S13 u3 (Q-S13-1 (a), Q-S13-2 (a)): `langc [--kit] check --json`. Exit 0
   (accepted) or exit 1 (refused): one compact JSON line on OUT, and main
   prints no diag. Exit 2: no JSON. That is an OOM failure of the check, or a
   failure of the line itself (OOM, or a write error with SIGPIPE ignored);
   DIAG then holds that failure. A USAGE, IO or IO_SIZE failure is exit 2
   before this function. */
static int check_json(const Options *opt, Arena *arena, const char *text, size_t len, Diag *diag, FILE *out) {
  CheckProgress progress;
  DeclList decls;
  Machine machine;
  Diag line_diag;
  Out line;
  memset(&progress, 0, sizeof progress);
  diag_init(&line_diag);
  out_init(&line, arena, &line_diag, "check");
  int loaded = front_load(arena, opt->prog_path, text, len, &decls, diag);
  if (!loaded && !diag->set) {
    (void)diag_fail(diag, "OOM", NULL, "cannot load the program and its kernel declarations within the front end limits");
    return 2;
  }
  int ok = loaded && check_program_progress(arena, &decls, &machine, diag, opt->mode, &progress);
  if (!ok && diag->set && strcmp(diag->code, "OOM") == 0) return 2;
  int sent = signal(SIGPIPE, SIG_IGN) != SIG_ERR
    && check_json_write(ok ? &machine : NULL, opt->prog_path, diag, &progress, &line)
    && fwrite(line.data, 1, line.len, out) == line.len
    && fputc('\n', out) != EOF
    && fflush(out) == 0;
  if (!sent) {
    (void)diag_fail(&line_diag, "IO", NULL, "cannot write the check line");
    *diag = line_diag;
    return 2;
  }
  return ok ? 0 : 1;
}

/* Q-S9-26 (a): `langc footprint MODULE.wasm` reads the bytes of a module
   (no source) and prints its `quotient.footprint` section (Q-S9-25 (a)):
   one line for each family, then the Ind rows in the form of `langc ind`.
   A module with no such section gives no output. Each read has a bounds
   check; a first pass checks the whole section before the print pass. */
typedef struct {
  const unsigned char *buf;
  size_t len;
  size_t pos;
  int ok;
} FpIn;

static unsigned fd_byte(FpIn *in) {
  unsigned v = in->ok && in->pos < in->len ? in->buf[in->pos] : 0u;
  in->ok = in->ok && in->pos < in->len;
  in->pos += in->ok ? 1u : 0u;
  return v;
}

static uint64_t fd_uleb(FpIn *in) {
  uint64_t v = 0;
  unsigned shift = 0;
  unsigned b = 0x80u;
  while (in->ok && (b & 0x80u) != 0) {
    b = fd_byte(in);
    in->ok = in->ok && shift < 64 && (shift != 63 || (b & 0xFEu) == 0);
    v |= shift < 64 ? (uint64_t)(b & 0x7Fu) << shift : 0;
    shift += 7;
  }
  return v;
}

/* A name: a uleb length, then the bytes; the copy ends with a NUL. */
static char *fd_name(FpIn *in, Arena *arena) {
  uint64_t n = fd_uleb(in);
  char *s = NULL;
  in->ok = in->ok && n <= in->len - in->pos;
  s = in->ok ? arena_alloc(arena, (size_t)n + 1) : NULL;
  in->ok = in->ok && s != NULL;
  if (!in->ok) return NULL;
  memcpy(s, in->buf + in->pos, (size_t)n);
  s[n] = '\0';
  in->pos += (size_t)n;
  return s;
}

static void fd_put(const FpIn *in, FILE *out, const char *s) {
  if (out != NULL && in->ok) fputs(s, out);
}

/* The field names of a family record (section version 3; the names are
   Q-S10-21 (a)), in the export parameter order. */
typedef struct {
  char **names;
  uint64_t count;
} FdFields;

/* 1 if NAME is a field name of FIELDS. */
static int fd_field_known(const FdFields *fields, const char *name) {
  uint64_t i;
  if (name == NULL)
    return 0;
  for (i = 0; i < fields->count; i++)
    if (strcmp(fields->names[i], name) == 0)
      return 1;
  return 0;
}

/* The largest type byte of a field (Q-S10-25 (a), Q-S10-26 (a)): 0 Nat,
   1 Size, 2 Flag, 3 Amount, 4 each other type. */
#define FD_TYPE_MAX 4u

/* The field list of a family record: field_count, then each name and its
   type byte. A name that is in the list 2 times or a type byte above
   FD_TYPE_MAX gives a bad section. The footprint text does not show the
   type. */
static void fd_fields(FpIn *in, Arena *arena, FdFields *fields) {
  uint64_t n = fd_uleb(in);
  uint64_t i;
  fields->names = NULL;
  fields->count = 0;
  in->ok = in->ok && n <= in->len - in->pos;
  fields->names = in->ok ? arena_alloc(arena, (size_t)n * sizeof *fields->names + 1) : NULL;
  in->ok = in->ok && fields->names != NULL;
  for (i = 0; i < n && in->ok; i++) {
    char *name = fd_name(in, arena);
    unsigned type = (unsigned)fd_byte(in);
    in->ok = in->ok && name != NULL && !fd_field_known(fields, name) && type <= FD_TYPE_MAX;
    if (in->ok)
      fields->names[fields->count++] = name;
  }
}

/* A pattern argument (Q-S9-31 (a)): 0 and a field name (printed
   BINDER.field), 1 and a numeral, or 2 and a def name. */
static void fd_pat_arg(FpIn *in, Arena *arena, const char *binder, const FdFields *fields, FILE *out) {
  unsigned kind = fd_byte(in);
  char *name = kind == 1 ? NULL : fd_name(in, arena);
  uint64_t nat = kind == 1 ? fd_uleb(in) : 0;
  if (kind == 2) (void)fd_uleb(in); /* the numeral of the def (Q-S10-22 (a)): no print */
  in->ok = in->ok && kind <= 2 && (kind != 0 || fd_field_known(fields, name));
  if (out == NULL || !in->ok) return;
  if (kind == 0) fprintf(out, "%s.", binder);
  if (kind == 1) fprintf(out, "%llu", (unsigned long long)nat);
  else fputs(name, out);
}

/* A key pattern: the space name, arg_count, then each argument. */
static void fd_pattern(FpIn *in, Arena *arena, const char *binder, const FdFields *fields, FILE *out) {
  char *space = fd_name(in, arena);
  uint64_t n = fd_uleb(in);
  uint64_t i;
  fd_put(in, out, space);
  fd_put(in, out, n == 0 ? "" : "(");
  for (i = 0; i < n && in->ok; i++) {
    fd_put(in, out, i == 0 ? "" : ", ");
    fd_pat_arg(in, arena, binder, fields, out);
  }
  fd_put(in, out, n == 0 ? "" : ")");
}

/* A pattern list: the count, then each pattern. */
static void fd_list(FpIn *in, Arena *arena, const char *binder, const FdFields *fields, const char *head, FILE *out) {
  uint64_t n = fd_uleb(in);
  uint64_t i;
  fd_put(in, out, head);
  for (i = 0; i < n && in->ok; i++) {
    fd_put(in, out, i == 0 ? "" : ", ");
    fd_pattern(in, arena, binder, fields, out);
  }
  fd_put(in, out, "]");
}

/* A family record: its name, its binder name, the field list (version 3,
   Q-S10-21 (a); the text does not show it), the reads, the writes. */
static char *fd_family(FpIn *in, Arena *arena, FdFields *fields, FILE *out) {
  char *name = fd_name(in, arena);
  char *binder = fd_name(in, arena);
  fd_fields(in, arena, fields);
  if (out != NULL && in->ok) fprintf(out, "%s: footprint %s", name, binder);
  fd_list(in, arena, binder, fields, " reads [", out);
  fd_list(in, arena, binder, fields, " writes [", out);
  fd_put(in, out, "\n");
  return name;
}

/* An Ind operand (Q-S9-33 (a)): 0 a field of family a, 1 a Nat, 2 a closed
   def, 3 a field of family b. A field name that is not in the field list
   of its family gives a bad section (Q-S10-21 (a)). */
static void fd_operand(FpIn *in, Arena *arena, const FdFields *fa, const FdFields *fb, FILE *out) {
  IndOperand x;
  unsigned kind = fd_byte(in);
  memset(&x, 0, sizeof x);
  x.kind = kind == 0 ? IND_OPD_FIELD_A : kind == 3 ? IND_OPD_FIELD_B : IND_OPD_CONST;
  x.name = kind == 1 ? NULL : fd_name(in, arena);
  x.nat = kind == 1 ? fd_uleb(in) : 0;
  if (kind == 2) (void)fd_uleb(in); /* the numeral of the def (Q-S10-22 (a)): no print */
  in->ok = in->ok && kind <= 3;
  in->ok = in->ok && (kind != 0 || fd_field_known(fa, x.name)) && (kind != 3 || fd_field_known(fb, x.name));
  if (out != NULL && in->ok) ind_operand_print(&x, out);
}

/* A row: the family indexes of a and b, the verdict byte (0 ind, 1 dep and
   the space name, 2 ind-if and the clauses, Q-S9-34 (a)). */
static void fd_row(FpIn *in, Arena *arena, char *const *names, const FdFields *fields, uint64_t count, FILE *out) {
  uint64_t a = fd_uleb(in);
  uint64_t b = fd_uleb(in);
  unsigned verdict;
  uint64_t clauses;
  uint64_t c;
  in->ok = in->ok && a < count && b < count;
  verdict = fd_byte(in);
  in->ok = in->ok && verdict <= 2;
  if (out != NULL && in->ok) fprintf(out, "%s %s: %s", names[a], names[b], verdict == 0 ? "ind" : verdict == 1 ? "dep" : "ind-if");
  if (verdict == 1) (void)fd_name(in, arena);
  clauses = verdict == 2 ? fd_uleb(in) : 0;
  for (c = 0; c < clauses && in->ok; c++) {
    uint64_t lits = fd_uleb(in);
    uint64_t l;
    fd_put(in, out, c == 0 ? " (" : " and (");
    for (l = 0; l < lits && in->ok; l++) {
      fd_put(in, out, l == 0 ? "" : " or ");
      fd_operand(in, arena, &fields[a], &fields[b], out);
      fd_put(in, out, " != ");
      fd_operand(in, arena, &fields[a], &fields[b], out);
    }
    fd_put(in, out, ")");
  }
  fd_put(in, out, "\n");
}

/* The section payload: the version 3, family_count and each family, then
   row_count and each row; no byte after the last row. */
static int fd_section(FpIn *in, Arena *arena, FILE *out) {
  uint64_t count;
  uint64_t rows;
  uint64_t i;
  char **names;
  FdFields *fields;
  in->ok = in->ok && fd_byte(in) == 3;
  count = fd_uleb(in);
  in->ok = in->ok && count <= in->len - in->pos;
  names = in->ok ? arena_alloc(arena, (size_t)count * sizeof *names + 1) : NULL;
  fields = in->ok ? arena_alloc(arena, (size_t)count * sizeof *fields + 1) : NULL;
  in->ok = in->ok && names != NULL && fields != NULL;
  for (i = 0; i < count && in->ok; i++)
    names[i] = fd_family(in, arena, &fields[i], out);
  rows = fd_uleb(in);
  for (i = 0; i < rows && in->ok; i++)
    fd_row(in, arena, names, fields, count, out);
  return in->ok && in->pos == in->len;
}

/* The name of a custom section at start (size bytes): 1 when the name is
   `quotient.footprint` (*payload: the first byte after the name), 0 for an
   other name, -1 when the name does not fit in the section. */
static int fd_is_footprint(const unsigned char *buf, size_t start, size_t size, size_t *payload) {
  static const char want[] = "quotient.footprint";
  FpIn in = {buf, start + size, start, 1};
  uint64_t n = fd_uleb(&in);
  if (!in.ok || n > in.len - in.pos) return -1;
  *payload = in.pos + (size_t)n;
  return n == sizeof want - 1 && memcmp(buf + in.pos, want, sizeof want - 1) == 0;
}

/* The count of `quotient.footprint` sections in a module (*sec: the payload
   of the last one), or -1 when the bytes are not a module. */
static int fd_custom(const unsigned char *buf, size_t len, FpIn *sec) {
  static const unsigned char head[8] = {0x00, 0x61, 0x73, 0x6D, 0x01, 0x00, 0x00, 0x00};
  FpIn in = {buf, len, 8, 1};
  int found = 0;
  if (len < 8 || memcmp(buf, head, 8) != 0) return -1;
  while (in.ok && in.pos < len) {
    unsigned id = fd_byte(&in);
    uint64_t size = fd_uleb(&in);
    size_t start = in.pos;
    size_t payload = 0;
    int named;
    if (!in.ok || size > len - start) return -1;
    named = id == 0 ? fd_is_footprint(buf, start, (size_t)size, &payload) : 0;
    if (named < 0) return -1;
    found += named;
    if (named == 1) {
      sec->buf = buf;
      sec->len = start + (size_t)size;
      sec->pos = payload;
      sec->ok = 1;
    }
    in.pos = start + (size_t)size;
  }
  return found;
}

/* The bytes of a file, in the arena. */
static int read_bytes(Arena *arena, const char *path, unsigned char **buf, size_t *len, Diag *diag) {
  FILE *f = fopen(path, "rb");
  long size;
  if (f == NULL) return diag_fail(diag, "IO", NULL, "cannot read '%s'", path);
  size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
  *buf = size >= 0 && fseek(f, 0, SEEK_SET) == 0 ? arena_alloc(arena, (size_t)size + 1) : NULL;
  *len = *buf != NULL ? fread(*buf, 1, (size_t)size, f) : 0;
  fclose(f);
  return *buf != NULL && *len == (size_t)size ? 1 : diag_fail(diag, "IO", NULL, "cannot read '%s'", path);
}

static int footprint_command(const char *path, Arena *arena, Diag *diag) {
  unsigned char *buf = NULL;
  size_t len = 0;
  FpIn sec = {NULL, 0, 0, 0};
  FpIn pass;
  int found;
  if (!read_bytes(arena, path, &buf, &len, diag)) return 2;
  found = fd_custom(buf, len, &sec);
  if (found < 0) return diag_fail(diag, "FOOTPRINT", NULL, "'%s' is not a Wasm module", path) + 1;
  if (found > 1) return diag_fail(diag, "FOOTPRINT", NULL, "'%s' has more than one quotient.footprint section", path) + 1;
  pass = sec;
  if (found == 1 && !fd_section(&pass, arena, NULL))
    return diag_fail(diag, "FOOTPRINT", NULL, "the quotient.footprint section of '%s' is not valid", path) + 1;
  pass = sec;
  if (found == 1) (void)fd_section(&pass, arena, stdout);
  return ferror(stdout) ? 1 : 0;
}

static int report_print(const Machine *m, const DeclList *decls, const char *file, Arena *arena, Diag *diag, FILE *out) {
  Out buf;
  out_init(&buf, arena, diag, NULL);
  if (!report_json(m, decls, file, &buf)) return 2;
  if (fwrite(buf.data, 1, buf.len, out) != buf.len || fputc('\n', out) == EOF || fflush(out) == EOF)
    return diag_fail(diag, "IO", NULL, "cannot write report") + 2;
  return 0;
}

/* langc fmt (S12 u2c, rulings Q-S12-1 and Q-S12-2): loads and checks the
   program first, then lexes and parses the program source alone and prints
   its canonical text. A refused program is exit 2. With --check it prints
   nothing: exit 0 when the file is canonical, else exit 1. */
static int run_fmt(const Options *opt, Arena *arena, Diag *diag) {
  char *text = NULL;
  size_t len = 0;
  if (!read_source(arena, opt->prog_path, &text, &len, diag)) return 2;
  DeclList loaded;
  Machine machine;
  if (!front_load(arena, opt->prog_path, text, len, &loaded, diag)
      || !check_program(arena, &loaded, &machine, diag, opt->mode)) return 2;
  TokenList toks;
  DeclList decls = {NULL, 0, 0};
  if (!lex_source(arena, opt->prog_path, text, len, &toks, diag)
      || !parse_source(arena, opt->prog_path, ORIGIN_PROGRAM, &toks, &decls, diag)) return 2;
  FmtText out;
  fmt_text_init(&out, arena);
  if (!fmt_program(&out, decls.items, decls.count, &toks))
    return diag_fail(diag, "OOM", NULL, "no memory for the canonical text of %s", opt->prog_path) + 2;
  if (!fmt_validate(&out, opt->prog_path, diag)) return 2;
  if (opt->fmt_check) return out.len != len || (len != 0 && memcmp(out.data, text, len) != 0);
  if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
    return diag_fail(diag, "IO", NULL, "cannot handle fmt write errors") + 2;
  FILE *file = opt_out(opt);
  size_t written = out.len == 0 ? 0 : fwrite(out.data, 1, out.len, file);
  if (written != out.len || fflush(file) != 0)
    return diag_fail(diag, "IO", NULL, "cannot write the canonical text") + 2;
  return 0;
}

static int run(const Options *opt, Arena *arena, Diag *diag) {
  if (opt->command == CMD_FOOTPRINT) return footprint_command(opt->prog_path, arena, diag);
  if (opt->command == CMD_FMT) return run_fmt(opt, arena, diag);
  char *text = NULL;
  size_t len = 0;
  if (!read_source(arena, opt->prog_path, &text, &len, diag)) return 2;
  if (opt->command == CMD_CHECK && opt->json) return check_json(opt, arena, text, len, diag, opt_out(opt));
  DeclList decls;
  if (!front_load(arena, opt->prog_path, text, len, &decls, diag)) {
    if (!diag->set)
      (void)diag_fail(diag, "OOM", NULL, "cannot load the program and its kernel declarations within the front end limits");
    return diag->set && diag->code != NULL && strcmp(diag->code, "OOM") == 0 ? 2 : 1;
  }
  Machine machine;
  if (!check_program(arena, &decls, &machine, diag, opt->mode)) return 1;
  switch (opt->command) {
    case CMD_CHECK:
      fputs("ok\n", opt_out(opt));
      return 0;
    case CMD_EVAL:
      return eval_command(&machine, opt->entry, opt->args, opt->arg_count, opt_out(opt), opt_err(opt));
    case CMD_IND:
      return ind_print(&machine.ind, opt_out(opt));
    case CMD_REPORT:
      if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
        return diag_fail(diag, "IO", NULL, "cannot handle report write errors") + 2;
      return report_print(&machine, &decls, opt->prog_path, arena, diag, opt_out(opt));
    case CMD_CIRCUIT:
      if (opt->circuit.compose_def != NULL) {
        if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
          return diag_fail(diag, "IO", NULL, "cannot handle circuit write errors") + 2;
        if (!circuit_emit_compose(&machine, &decls, &opt->circuit, opt_out(opt)))
          return diag->set && diag->code != NULL && strcmp(diag->code, "IO") == 0 ? 2 : 1;
        return 0;
      }
      break;
    case CMD_IR:
    case CMD_ABI:
    case CMD_BUILD:
    case CMD_FOOTPRINT:
    case CMD_FMT:
    case CMD_MCP:
      break;
  }
  return run_target(opt, &decls, &machine, diag);
}

/* The diag rule of main, on the err of OPT: fmt --check gives exit 1 with
   no diag (Q-S12-1); check --json gives exit 1 with the diagnostic in its
   JSON line (Q-S13-1 (a)), so err stays empty. Returns STATUS. */
static int finish_status(const Options *opt, Diag *diag, int status) {
  int in_json = opt->command == CMD_CHECK && opt->json && status == 1;
  if (status != 0 && !in_json && (opt->command != CMD_FMT || diag->set)) diag_print(diag, opt_err(opt));
  return status;
}

/* The check mode of `langc [--kit] mcp`: main sets it before mcp_serve. */
static CheckMode mcp_mode = CHECK_GUEST;

/* Builds the CLI argv of `circuit` from ARGS and validates it with
   parse_circuit_options (S19 u5, Q-S19-8 (a)). Passing "--" before
   args->path keeps dash-prefixed filenames from parsing as flags. */
static int mcp_circuit_options(const McpArgs *args, Options *opt, Diag *diag) {
  const char *argv[14];
  int argc = 0;
  argv[argc++] = "langc";
  argv[argc++] = "circuit";
  if (args->field != NULL) {
    argv[argc++] = "--field";
    argv[argc++] = args->field;
  }
  if (args->entries != NULL) {
    argv[argc++] = "--entries";
    argv[argc++] = args->entries;
  }
  if (args->step != NULL) {
    argv[argc++] = "--step";
    argv[argc++] = args->step;
  }
  if (args->witness != NULL) {
    argv[argc++] = "--witness";
    argv[argc++] = args->witness;
  }
  if (args->compose != NULL) {
    argv[argc++] = "--compose";
    argv[argc++] = args->compose;
  }
  argv[argc++] = "--";
  argv[argc++] = args->path;
  return parse_circuit_options(argc, argv, opt, diag);
}

/* TOOL on ARGS, OPT, ARENA and DIAG, as the CLI runs the verb (S14 u2,
   Q-S14-3 (a); S19 u5, Q-S19-8 (a)): check is `check --json PATH`, fmt is
   `fmt PATH`, report is `report PATH` and circuit is `circuit PATH ...`. */
static int mcp_run(McpTool tool, const McpArgs *args, Options *opt, Arena *arena, Diag *diag) {
  switch (tool) {
    case MCP_TOOL_CHECK:
      opt->command = CMD_CHECK;
      opt->json = 1;
      return run(opt, arena, diag);
    case MCP_TOOL_FMT:
      opt->command = CMD_FMT;
      return run_fmt(opt, arena, diag);
    case MCP_TOOL_REPORT:
      opt->command = CMD_REPORT;
      return run(opt, arena, diag);
    case MCP_TOOL_CIRCUIT:
      opt->command = CMD_CIRCUIT;
      if (!mcp_circuit_options(args, opt, diag)) return 2;
      return run(opt, arena, diag);
  }
  return diag_fail(diag, "INTERNAL", NULL, "no handler for the MCP tool") + 1;
}

/* The tools of `langc mcp` (mcp.h): each call has fresh Options, a fresh
   Diag and a fresh Arena that is released after the call, and prints its
   output on OUT and its diag on ERR (Q-S14-5 (a)). */
static int mcp_tool(McpTool tool, const McpArgs *args, FILE *out, FILE *err) {
  Options opt;
  Diag diag;
  Arena arena;
  memset(&opt, 0, sizeof opt);
  opt.mode = mcp_mode;
  opt.out = out;
  opt.err = err;
  opt.prog_path = args->path;
  diag_init(&diag);
  arena_init(&arena, ARENA_LIMIT_BYTES);
  int status = mcp_run(tool, args, &opt, &arena, &diag);
  arena_release(&arena);
  return finish_status(&opt, &diag, status);
}

int main(int argc, char **argv) {
  Diag diag;
  diag_init(&diag);
  Options opt;
  int kit = argc > 1 && strcmp(argv[1], "--kit") == 0;
  if (!parse_options(argc - kit, argv + kit, &opt, &diag)) {
    diag_print(&diag, stderr);
    return usage(stderr);
  }
  opt.mode = kit ? CHECK_KIT : CHECK_GUEST;
  opt.out = stdout;
  opt.err = stderr;
  /* mcp serves the tools on stdin and stdout to the end of stdin; each
     call has its own Options, Diag and Arena (S14 u2, Q-S14-5 (a)). */
  if (opt.command == CMD_MCP) {
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
      diag_fail(&diag, "IO", NULL, "cannot handle mcp write errors");
      return finish_status(&opt, &diag, 2);
    }
    mcp_mode = opt.mode;
    return mcp_serve(stdin, stdout, mcp_tool);
  }
  Arena arena;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  int status = run(&opt, &arena, &diag);
  arena_release(&arena);
  return finish_status(&opt, &diag, status);
}
