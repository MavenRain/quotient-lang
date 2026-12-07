/* Exercise the CLI report on proof bodies produced by the checker. */
#define _POSIX_C_SOURCE 200809L
#include <unistd.h>

#define main langc_cli_main
#include "../src/main.c"
#undef main

/* S13 u3: the start of the check --json line of a pass. */
static const char CHECK_OK_HEAD[] = "{\"version\":1,\"ok\":true,\"diagnostics\":[],\"progress\":{\"parsed\":";

static void check_json_opt(Options *opt, const char *path) {
  memset(opt, 0, sizeof *opt);
  opt->command = CMD_CHECK;
  opt->prog_path = path;
  opt->json = 1;
  opt->mode = CHECK_KIT;
}

/* Checks BODY through check --json (S13 u3). The line must be that of a pass
   and must contain WANT (the end of the progress object, the axioms and the
   start of the assumptions). */
static int report(const char *body, const char *want) {
  static const char prelude[] =
    "def Val : Type 0 := Nat\n"
    "keyspace Bal : Nat -> Key\n"
    "def Digest : Type 0 := Nat\n"
    "def storeLeaf : Key -> Val -> Digest := fun k v => 1\n"
    "def nodeDigest : Digest -> Digest -> Digest := fun a b => 1\n"
    "def emptyDigest : Digest := 0\n";
  Arena arena;
  Diag diag;
  Options opt;
  char text[4096];
  char got[1024] = {0};
  FILE *out = tmpfile();
  int ok;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  diag_init(&diag);
  snprintf(text, sizeof text, "%s%s", prelude, body);
  check_json_opt(&opt, "report-test");
  ok = out != NULL && check_json(&opt, &arena, text, strlen(text), &diag, out) == 0;
  if (ok) {
    size_t n;
    rewind(out);
    ok = fgets(got, sizeof got, out) != NULL && fgetc(out) == EOF;
    n = strlen(got);
    ok = ok && strncmp(got, CHECK_OK_HEAD, strlen(CHECK_OK_HEAD)) == 0
      && strstr(got, want) != NULL
      && n >= 3u && strcmp(got + n - 3u, "]}\n") == 0;
  }
  if (!ok)
    fprintf(stderr, "FAIL report: wanted %s, got %s (%s)\n", want, got,
            diag.code == NULL ? "no diagnostic" : diag.code);
  if (out != NULL)
    fclose(out);
  arena_release(&arena);
  return ok;
}

/* E1 (R-esc): put_string escapes quote, backslash, control, invalid UTF-8. */
static int test_esc(void) {
  static const char in[] = {'a', '"', 'b', '\\', 'c', 0x01, (char)0xff, '\0'};
  static const char want[] = "\"a\\\"b\\\\c\\u0001\\u00ff\"";
  Arena arena;
  Diag diag;
  Out out;
  Out nul;
  int ok;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  diag_init(&diag);
  out_init(&out, &arena, &diag, NULL);
  out_init(&nul, &arena, &diag, NULL);
  ok = put_string(&out, in)
    && out.len == strlen(want)
    && strcmp(out.data, want) == 0
    && put_string(&nul, NULL)
    && strcmp(nul.data, "null") == 0;
  if (!ok)
    fprintf(stderr, "FAIL R-esc: wanted %s, got %s\n", want,
            out.data == NULL ? "<null>" : out.data);
  arena_release(&arena);
  return ok;
}

static int report_has(const char *label, const char *src, const char *want) {
  Arena arena;
  Diag diag;
  DeclList decls = {0};
  Machine machine;
  Out out;
  int ok;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  diag_init(&diag);
  out_init(&out, &arena, &diag, NULL);
  ok = front_load(&arena, "report-test", src, strlen(src), &decls, &diag)
    && check_program(&arena, &decls, &machine, &diag, CHECK_KIT)
    && report_json(&machine, &decls, "report-test", &out)
    && strstr(out.data, want) != NULL;
  if (!ok)
    fprintf(stderr, "FAIL %s: wanted %s, got %s (%s)\n", label, want,
            out.data == NULL ? "<null>" : out.data,
            diag.code == NULL ? "no diagnostic" : diag.code);
  arena_release(&arena);
  return ok;
}

/* E2 (R-ind): exact ind-if row with field side a and side b. */
static int test_ind(void) {
  static const char src[] =
    "def Val : Type 0 := Size\n"
    "keyspace Vote : Size -> Key\n"
    "family Cast := mkcast (voter : Size) footprint b reads [Vote(b.voter)] writes [Vote(b.voter)]\n";
  static const char want[] =
    "\"ind\":[{\"a\":\"Cast\",\"b\":\"Cast\",\"verdict\":\"ind-if\",\"dep_space\":null,"
    "\"clauses\":[{\"lits\":[{\"left\":{\"kind\":\"field\",\"side\":\"a\",\"name\":\"voter\"},"
    "\"right\":{\"kind\":\"field\",\"side\":\"b\",\"name\":\"voter\"}}]}]}]";
  return report_has("R-ind", src, want);
}

/* E3 (R-dsurf): ind, dep and ind-if rows; exact d_surface and verdicts. */
static int test_dsurf(void) {
  static const char src[] =
    "def Val : Type 0 := Size\n"
    "keyspace Vote : Size -> Key\n"
    "keyspace Total : Size -> Key\n"
    "def gen : Size := sz0\n"
    "family Cast := mkcast (voter : Size) footprint b reads [Vote(b.voter)] writes [Vote(b.voter)]\n"
    "family Tally := mktally (n : Size) footprint b reads [Total(gen)] writes [Total(gen)]\n";
  static const char want_dsurf[] =
    "\"d_surface\":[{\"a\":\"Cast\",\"b\":\"Cast\",\"kind\":\"conditional\"},"
    "{\"a\":\"Tally\",\"b\":\"Tally\",\"kind\":\"always\"}]";
  static const char want_ind[] =
    "{\"a\":\"Cast\",\"b\":\"Tally\",\"verdict\":\"ind\",\"dep_space\":null,\"clauses\":[]}";
  static const char want_dep[] =
    "{\"a\":\"Tally\",\"b\":\"Tally\",\"verdict\":\"dep\",\"dep_space\":\"Total\",\"clauses\":[]}";
  return report_has("R-dsurf", src, want_dsurf)
    && report_has("R-dsurf-ind", src, want_ind)
    && report_has("R-dsurf-dep", src, want_dep);
}

/* E4 (R-dedup): Spend Spend has 3 raw clauses in IndMatrix, 1 after dedup. */
static int test_dedup(void) {
  static const char src[] =
    "def Val : Type 0 := Size\n"
    "keyspace Coin : Size -> Key\n"
    "family Spend := spend (coin : Size) footprint b reads [Coin(b.coin)] writes [Coin(b.coin)]\n";
  static const char want[] =
    "\"clauses\":[{\"lits\":[{\"left\":{\"kind\":\"field\",\"side\":\"a\",\"name\":\"coin\"},"
    "\"right\":{\"kind\":\"field\",\"side\":\"b\",\"name\":\"coin\"}}]}]";
  Arena arena;
  Diag diag;
  DeclList decls = {0};
  Machine machine;
  Out out;
  int ok;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  diag_init(&diag);
  out_init(&out, &arena, &diag, NULL);
  ok = front_load(&arena, "report-test", src, strlen(src), &decls, &diag)
    && check_program(&arena, &decls, &machine, &diag, CHECK_KIT)
    && machine.ind.row_count == 1u
    && machine.ind.rows[0].clause_count > 1u
    && report_json(&machine, &decls, "report-test", &out)
    && strstr(out.data, want) != NULL;
  if (!ok)
    fprintf(stderr, "FAIL R-dedup: raw=%u got %s (%s)\n",
            machine.ind.row_count > 0 ? (unsigned)machine.ind.rows[0].clause_count : 0u,
            out.data == NULL ? "<null>" : out.data,
            diag.code == NULL ? "no diagnostic" : diag.code);
  arena_release(&arena);
  return ok;
}

/* E6 (--ind-render): small JSON scanner for the fixed u2 report shape. */
typedef struct {
  const char *s;
  size_t pos;
  size_t len;
  int ok;
} JScan;

static int js_peek(JScan *j) {
  return j->ok && j->pos < j->len ? (unsigned char)j->s[j->pos] : -1;
}

static int js_char(JScan *j, char c) {
  if (js_peek(j) == (unsigned char)c) {
    j->pos++;
    return 1;
  }
  j->ok = 0;
  return 0;
}

static int js_word(JScan *j, const char *w) {
  size_t n = strlen(w);
  if (j->ok && j->pos + n <= j->len && memcmp(j->s + j->pos, w, n) == 0) {
    j->pos += n;
    return 1;
  }
  j->ok = 0;
  return 0;
}

static int js_hex(int c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static int js_str(JScan *j, char *buf, size_t cap) {
  size_t n = 0;
  if (!js_char(j, '"')) return 0;
  while (j->ok && j->pos < j->len) {
    unsigned char c = (unsigned char)j->s[j->pos++];
    if (c == '"') {
      if (buf != NULL) buf[n] = '\0';
      return 1;
    }
    if (c < 0x20) {
      j->ok = 0;
      return 0;
    }
    if (c == '\\') {
      if (j->pos >= j->len) { j->ok = 0; return 0; }
      unsigned char e = (unsigned char)j->s[j->pos++];
      if (e == '"' || e == '\\' || e == '/') {
        c = e;
      } else if (e == 'b' || e == 'f' || e == 'n' || e == 'r' || e == 't') {
        c = e;
      } else if (e == 'u') {
        if (j->pos + 4 > j->len
            || !js_hex((unsigned char)j->s[j->pos])
            || !js_hex((unsigned char)j->s[j->pos + 1])
            || !js_hex((unsigned char)j->s[j->pos + 2])
            || !js_hex((unsigned char)j->s[j->pos + 3])) {
          j->ok = 0;
          return 0;
        }
        j->pos += 4;
        c = '?';
      } else {
        j->ok = 0;
        return 0;
      }
    }
    if (buf != NULL) {
      if (n + 1 >= cap) { j->ok = 0; return 0; }
      buf[n++] = (char)c;
    }
  }
  j->ok = 0;
  return 0;
}

static int js_u64(JScan *j, uint64_t *out) {
  uint64_t v = 0;
  int c = js_peek(j);
  if (c < '0' || c > '9') { j->ok = 0; return 0; }
  j->pos++;
  v = (uint64_t)(c - '0');
  if (c == '0') {
    int next = js_peek(j);
    if (next >= '0' && next <= '9') { j->ok = 0; return 0; }
  } else {
    while ((c = js_peek(j)) >= '0' && c <= '9') {
      if (v > (UINT64_MAX - (uint64_t)(c - '0')) / 10u) { j->ok = 0; return 0; }
      v = v * 10u + (uint64_t)(c - '0');
      j->pos++;
    }
  }
  if (out != NULL) *out = v;
  return 1;
}

static int js_skip(JScan *j, unsigned depth) {
  int c = js_peek(j);
  if (depth > 64u || c < 0) { j->ok = 0; return 0; }
  if (c == '"') return js_str(j, NULL, 0);
  if (c == 't') return js_word(j, "true");
  if (c == 'f') return js_word(j, "false");
  if (c == 'n') return js_word(j, "null");
  if (c == '-' || (c >= '0' && c <= '9')) {
    if (c == '-') j->pos++;
    return js_u64(j, NULL);
  }
  if (c == '[') {
    j->pos++;
    if (js_peek(j) == ']') { j->pos++; return 1; }
    for (;;) {
      if (!js_skip(j, depth + 1u)) return 0;
      if (js_peek(j) == ',') { j->pos++; continue; }
      return js_char(j, ']');
    }
  }
  if (c == '{') {
    j->pos++;
    if (js_peek(j) == '}') { j->pos++; return 1; }
    for (;;) {
      if (!js_str(j, NULL, 0) || !js_char(j, ':') || !js_skip(j, depth + 1u)) return 0;
      if (js_peek(j) == ',') { j->pos++; continue; }
      return js_char(j, '}');
    }
  }
  j->ok = 0;
  return 0;
}

static int js_operand(JScan *j, FILE *out) {
  char key[32];
  char kind[16] = {0};
  char side[8] = {0};
  char name[256] = {0};
  uint64_t val = 0;
  int has_kind = 0, has_side = 0, has_name = 0, has_val = 0;
  if (!js_char(j, '{')) return 0;
  for (;;) {
    if (!js_str(j, key, sizeof key) || !js_char(j, ':')) return 0;
    if (strcmp(key, "kind") == 0) { if (!js_str(j, kind, sizeof kind)) return 0; has_kind = 1; }
    else if (strcmp(key, "side") == 0) { if (!js_str(j, side, sizeof side)) return 0; has_side = 1; }
    else if (strcmp(key, "name") == 0) { if (!js_str(j, name, sizeof name)) return 0; has_name = 1; }
    else if (strcmp(key, "value") == 0) { if (!js_u64(j, &val)) return 0; has_val = 1; }
    else { j->ok = 0; return 0; }
    if (js_peek(j) == ',') { j->pos++; continue; }
    if (!js_char(j, '}')) return 0;
    break;
  }
  if (has_kind && strcmp(kind, "field") == 0 && has_side && has_name
      && (strcmp(side, "a") == 0 || strcmp(side, "b") == 0)) {
    fprintf(out, "%s.%s", side, name);
    return 1;
  }
  if (has_kind && strcmp(kind, "def") == 0 && has_name) {
    fputs(name, out);
    return 1;
  }
  if (has_kind && strcmp(kind, "nat") == 0 && has_val) {
    fprintf(out, "%llu", (unsigned long long)val);
    return 1;
  }
  j->ok = 0;
  return 0;
}

static int js_clause(JScan *j, FILE *out) {
  char key[32];
  int first = 1;
  if (!js_char(j, '{') || !js_str(j, key, sizeof key) || strcmp(key, "lits") != 0
      || !js_char(j, ':') || !js_char(j, '[')) {
    j->ok = 0;
    return 0;
  }
  fputs("(", out);
  for (;;) {
    if (!first) fputs(" or ", out);
    first = 0;
    if (!js_char(j, '{') || !js_str(j, key, sizeof key) || strcmp(key, "left") != 0
        || !js_char(j, ':') || !js_operand(j, out) || !js_char(j, ',')) {
      j->ok = 0;
      return 0;
    }
    fputs(" != ", out);
    if (!js_str(j, key, sizeof key) || strcmp(key, "right") != 0
        || !js_char(j, ':') || !js_operand(j, out) || !js_char(j, '}')) {
      j->ok = 0;
      return 0;
    }
    if (js_peek(j) == ',') { j->pos++; continue; }
    break;
  }
  fputs(")", out);
  return js_char(j, ']') && js_char(j, '}');
}

static int js_ind_row(JScan *j, FILE *out) {
  char key[32];
  char a[256], b[256], verdict[16], dep[256];
  int has_dep = 0;
  int clauses = 0;
  if (!js_char(j, '{')) return 0;
  if (!js_str(j, key, sizeof key) || strcmp(key, "a") != 0 || !js_char(j, ':') || !js_str(j, a, sizeof a) || !js_char(j, ',')) { j->ok = 0; return 0; }
  if (!js_str(j, key, sizeof key) || strcmp(key, "b") != 0 || !js_char(j, ':') || !js_str(j, b, sizeof b) || !js_char(j, ',')) { j->ok = 0; return 0; }
  if (!js_str(j, key, sizeof key) || strcmp(key, "verdict") != 0 || !js_char(j, ':') || !js_str(j, verdict, sizeof verdict) || !js_char(j, ',')) { j->ok = 0; return 0; }
  if (!js_str(j, key, sizeof key) || strcmp(key, "dep_space") != 0 || !js_char(j, ':')) { j->ok = 0; return 0; }
  if (js_peek(j) == 'n') {
    if (!js_word(j, "null")) return 0;
  } else {
    if (!js_str(j, dep, sizeof dep)) return 0;
    has_dep = 1;
  }
  if (!js_char(j, ',')) return 0;
  int is_ind = strcmp(verdict, "ind") == 0;
  int is_dep = strcmp(verdict, "dep") == 0;
  int is_if = strcmp(verdict, "ind-if") == 0;
  if ((!is_ind && !is_dep && !is_if) || (is_dep && !has_dep) || (!is_dep && has_dep)) {
    j->ok = 0;
    return 0;
  }
  fprintf(out, "%s %s: %s", a, b, verdict);
  if (!js_str(j, key, sizeof key) || strcmp(key, "clauses") != 0 || !js_char(j, ':') || !js_char(j, '[')) {
    j->ok = 0;
    return 0;
  }
  if (js_peek(j) != ']') {
    for (;;) {
      if (!is_if) { j->ok = 0; return 0; }
      fputs(clauses == 0 ? " " : " and ", out);
      clauses++;
      if (!js_clause(j, out)) return 0;
      if (js_peek(j) == ',') { j->pos++; continue; }
      break;
    }
  }
  if ((is_if && clauses == 0) || !js_char(j, ']') || !js_char(j, '}')) {
    j->ok = 0;
    return 0;
  }
  fputs("\n", out);
  return 1;
}

static int ind_render(FILE *in, FILE *out) {
  Arena arena;
  char *buf;
  size_t len;
  JScan j;
  int found_ind = 0;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  buf = arena_alloc(&arena, SOURCE_MAX_BYTES + 1u);
  if (buf == NULL) { arena_release(&arena); return 1; }
  len = fread(buf, 1, SOURCE_MAX_BYTES + 1u, in);
  if (ferror(in) || len == 0 || len > SOURCE_MAX_BYTES) {
    fprintf(stderr, "reporttool: invalid input length\n");
    arena_release(&arena);
    return 1;
  }
  if (buf[len - 1u] == '\n') len--;
  if (memchr(buf, '\n', len) != NULL) {
    fprintf(stderr, "reporttool: expected one JSON line\n");
    arena_release(&arena);
    return 1;
  }
  j.s = buf;
  j.pos = 0;
  j.len = len;
  j.ok = 1;
  if (js_char(&j, '{') && js_peek(&j) != '}') {
    for (;;) {
      char key[64];
      if (!js_str(&j, key, sizeof key) || !js_char(&j, ':')) break;
      if (strcmp(key, "ind") == 0) {
        found_ind++;
        if (!js_char(&j, '[')) break;
        if (js_peek(&j) != ']') {
          for (;;) {
            if (!js_ind_row(&j, out)) break;
            if (js_peek(&j) == ',') { j.pos++; continue; }
            break;
          }
        }
        if (!js_char(&j, ']')) break;
      } else {
        if (!js_skip(&j, 0)) break;
      }
      if (js_peek(&j) == ',') { j.pos++; continue; }
      (void)js_char(&j, '}');
      break;
    }
  }
  int ok = j.ok && j.pos == j.len && found_ind == 1 && !ferror(out);
  if (!ok) fprintf(stderr, "reporttool: invalid report JSON at byte %zu\n", j.pos);
  arena_release(&arena);
  return ok ? 0 : 1;
}

/* E7 (R-laws): exact 9-row laws array (L1..L9, all discharged). Kills M5. */
static int test_laws(void) {
  static const char src[] = "def x : Nat := 0\n";
  static const char want[] =
    "\"laws\":["
    "{\"id\":\"L1\",\"status\":\"discharged\",\"mechanism\":\"kernel\","
    "\"evidence\":[\"bagFold\",\"agg\",\"aggOp\"]},"
    "{\"id\":\"L2\",\"status\":\"discharged\",\"mechanism\":\"prelude\","
    "\"evidence\":[\"unionUnitL\",\"unionUnitR\",\"unionAssoc\",\"unionComm\","
    "\"unionIdem\",\"Mempool\"]},"
    "{\"id\":\"L3\",\"status\":\"discharged\",\"mechanism\":\"checker\","
    "\"evidence\":[\"step\",\"ind\"]},"
    "{\"id\":\"L4\",\"status\":\"discharged\",\"mechanism\":\"prelude\","
    "\"evidence\":[\"evalAppend\"]},"
    "{\"id\":\"L5\",\"status\":\"discharged\",\"mechanism\":\"checker\","
    "\"evidence\":[\"authTxEq\"]},"
    "{\"id\":\"L6\",\"status\":\"discharged\",\"mechanism\":\"prelude\","
    "\"evidence\":[\"nerodeRight\"]},"
    "{\"id\":\"L7\",\"status\":\"discharged\",\"mechanism\":\"prelude\","
    "\"evidence\":[\"Valid\",\"compose\"]},"
    "{\"id\":\"L8\",\"status\":\"discharged\",\"mechanism\":\"prelude\","
    "\"evidence\":[\"deltaSelf\",\"balancedAdd\",\"balancedNeg\"]},"
    "{\"id\":\"L9\",\"status\":\"discharged\",\"mechanism\":\"construction\","
    "\"evidence\":[\"chainEval\"]}"
    "]";
  return report_has("R-laws", src, want);
}

/* E8 (R-o1): reaching rootInj marks O1 assumed and used; O2 and O3 not-used. */
static int test_o1(void) {
  static const char src[] =
    "def Val : Type 0 := Nat\n"
    "keyspace Bal : Nat -> Key\n"
    "def Digest : Type 0 := Nat\n"
    "def storeLeaf : Key -> Val -> Digest := fun k v => 1\n"
    "def nodeDigest : Digest -> Digest -> Digest := fun a b => 1\n"
    "def emptyDigest : Digest := 0\n"
    "def useRoot : Path Store fmEmpty fmEmpty := rootInj fmEmpty fmEmpty refl\n";
  static const char want[] =
    "\"assumptions\":["
    "{\"id\":\"O1\",\"status\":\"assumed\",\"used\":true,\"symbols\":[\"rootInj\"]},"
    "{\"id\":\"O2\",\"status\":\"not-used\",\"used\":false,\"symbols\":[]},"
    "{\"id\":\"O3\",\"status\":\"not-used\",\"used\":false,\"symbols\":[]}"
    "]";
  return report_has("R-o1", src, want);
}

/* E9 (R-o2 and R-o2-unused): Sig splices agg (O2 open); used tracks reachability. Kills M7. */
static int test_o2(void) {
  static const char base[] =
    "def Sig : Type 0 := Sum Unit Unit\n"
    "def sigIsSet : isSet Sig := bitIsSet\n"
    "def sigOne : Sig := bfalse\n"
    "def sigMul : Sig -> Sig -> Sig := or\n"
    "def sigAssoc : (x : Sig) -> (y : Sig) -> (z : Sig) -> Path Sig (sigMul (sigMul x y) z) (sigMul x (sigMul y z)) := orAssoc\n"
    "def sigComm : (x : Sig) -> (y : Sig) -> Path Sig (sigMul x y) (sigMul y x) := orComm\n"
    "def sigUnitL : (x : Sig) -> Path Sig (sigMul sigOne x) x := orUnitL\n";
  static const char want_used[] =
    "\"assumptions\":["
    "{\"id\":\"O1\",\"status\":\"not-used\",\"used\":false,\"symbols\":[]},"
    "{\"id\":\"O2\",\"status\":\"open\",\"used\":true,\"symbols\":[]},"
    "{\"id\":\"O3\",\"status\":\"not-used\",\"used\":false,\"symbols\":[]}"
    "]";
  static const char want_unused[] =
    "\"assumptions\":["
    "{\"id\":\"O1\",\"status\":\"not-used\",\"used\":false,\"symbols\":[]},"
    "{\"id\":\"O2\",\"status\":\"open\",\"used\":false,\"symbols\":[]},"
    "{\"id\":\"O3\",\"status\":\"not-used\",\"used\":false,\"symbols\":[]}"
    "]";
  char used_src[1024];
  snprintf(used_src, sizeof used_src, "%sdef aggNone : Sig := agg (bagUnit Sig)\n", base);
  return report_has("R-o2", used_src, want_used)
    && report_has("R-o2-unused", base, want_unused);
}

/* E10 (R-o3-unused and R-o3-refl): O3 assumed; used and symbols track core_reach. Kills M6a and M6b. */
static int test_o3(void) {
  static const char prelude[] =
    "def Val : Type 0 := Nat\n"
    "keyspace Bal : Nat -> Key\n"
    "def Digest : Type 0 := Nat\n"
    "def storeLeaf : Key -> Val -> Digest := fun k v => 1\n"
    "def nodeDigest : Digest -> Digest -> Digest := fun a b => 1\n"
    "def emptyDigest : Digest := 0\n";
  static const char unused_body[] =
    "def unused : (p : Path Digest 1 1) -> Path Digest (first (nodeDigestInj 0 0 0 0 p) @ i0) 0 := fun p => refl\n";
  static const char refl_body[] =
    "def reflected : (p : Path Digest 1 1) -> Path (Path Digest 0 0) (first (nodeDigestInj 0 0 0 0 p)) (first (nodeDigestInj 0 0 0 0 p)) := fun p => refl\n";
  static const char want_unused[] =
    "\"assumptions\":["
    "{\"id\":\"O1\",\"status\":\"not-used\",\"used\":false,\"symbols\":[]},"
    "{\"id\":\"O2\",\"status\":\"not-used\",\"used\":false,\"symbols\":[]},"
    "{\"id\":\"O3\",\"status\":\"assumed\",\"used\":false,\"symbols\":[]}"
    "]";
  static const char want_refl[] =
    "\"assumptions\":["
    "{\"id\":\"O1\",\"status\":\"not-used\",\"used\":false,\"symbols\":[]},"
    "{\"id\":\"O2\",\"status\":\"not-used\",\"used\":false,\"symbols\":[]},"
    "{\"id\":\"O3\",\"status\":\"assumed\",\"used\":true,\"symbols\":[\"nodeDigestInj\"]}"
    "]";
  char unused_src[1024];
  char refl_src[1024];
  snprintf(unused_src, sizeof unused_src, "%s%s", prelude, unused_body);
  snprintf(refl_src, sizeof refl_src, "%s%s", prelude, refl_body);
  return report_has("R-o3-unused", unused_src, want_unused)
    && report_has("R-o3-refl", refl_src, want_refl);
}

/* E12 (R-shards): four shard programs (S11 u4, plan section 7). Kills M8a, M8b, M9a, M9b. */
static int test_shards(void) {
  static const char src_disjoint[] =
    "def Val : Type 0 := Size\n"
    "keyspace Bal : Size -> Key\n"
    "keyspace Vote : Size -> Key\n"
    "family Pay := mkpay (acct : Size) footprint b reads [Bal(b.acct)] writes [Bal(b.acct)]\n"
    "family Cast := mkcast (voter : Size) footprint b reads [Vote(b.voter)] writes [Vote(b.voter)]\n";
  static const char want_disjoint[] =
    "\"shards\":{\"touched\":[{\"family\":\"Pay\",\"spaces\":[\"Bal\"]},"
    "{\"family\":\"Cast\",\"spaces\":[\"Vote\"]}],"
    "\"cross_shard_letter_count\":0,\"cross_shard_letters\":[],"
    "\"components\":[[\"Pay\"],[\"Cast\"]]}";
  static const char src_cross[] =
    "def Val : Type 0 := Size\n"
    "keyspace Bal : Size -> Key\n"
    "keyspace Total : Size -> Key\n"
    "def gen : Size := sz0\n"
    "family Pay := mkpay (acct : Size) footprint b reads [Total(gen), Bal(b.acct)] writes [Bal(b.acct)]\n";
  static const char want_cross[] =
    "\"shards\":{\"touched\":[{\"family\":\"Pay\",\"spaces\":[\"Bal\",\"Total\"]}],"
    "\"cross_shard_letter_count\":1,\"cross_shard_letters\":[\"Pay\"],"
    "\"components\":[[\"Pay\"]]}";
  static const char src_indif[] =
    "def Val : Type 0 := Size\n"
    "keyspace Utxo : Size -> Key\n"
    "family Mint := mkmint (mcoin : Size) footprint b reads [Utxo(b.mcoin)] writes [Utxo(b.mcoin)]\n"
    "family Spend := mkspend (scoin : Size) footprint b reads [Utxo(b.scoin)] writes [Utxo(b.scoin)]\n";
  static const char want_indif[] =
    "\"shards\":{\"touched\":[{\"family\":\"Mint\",\"spaces\":[\"Utxo\"]},"
    "{\"family\":\"Spend\",\"spaces\":[\"Utxo\"]}],"
    "\"cross_shard_letter_count\":0,\"cross_shard_letters\":[],"
    "\"components\":[[\"Mint\",\"Spend\"]]}";
  static const char src_empty[] =
    "def Val : Type 0 := Size\n"
    "keyspace Bal : Size -> Key\n"
    "def zero : Size := sz0\n";
  static const char want_empty[] =
    "\"d_surface\":[],\"shards\":{\"touched\":[],\"cross_shard_letter_count\":0,"
    "\"cross_shard_letters\":[],\"components\":[]},\"laws\":[";
  return report_has("R-shards-disjoint", src_disjoint, want_disjoint)
    && report_has("R-shards-cross", src_cross, want_cross)
    && report_has("R-shards-indif", src_indif, want_indif)
    && report_has("R-shards-empty", src_empty, want_empty);
}

/* E11 (--axioms-render): validate laws and assumptions in one report line and
   emit the v1 check --json line of a pass: the progress counts of the CHECK
   file, the axioms (O3 before O1) and the assumptions of the report. */
typedef struct {
  const char *id;
  const char *mechanism;
  const char *evidence[7];
} ExpectLaw;

static const ExpectLaw EXPECT_LAWS[] = {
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

static int js_bool(JScan *j, int *out) {
  if (js_peek(j) == 't' && js_word(j, "true")) {
    *out = 1;
    return 1;
  }
  if (js_peek(j) == 'f' && js_word(j, "false")) {
    *out = 0;
    return 1;
  }
  j->ok = 0;
  return 0;
}

static int js_laws(JScan *j) {
  char key[32];
  char val[64];
  if (!js_char(j, '[')) return 0;
  for (size_t r = 0; r < sizeof EXPECT_LAWS / sizeof EXPECT_LAWS[0]; r++) {
    const ExpectLaw *law = &EXPECT_LAWS[r];
    if (r > 0 && !js_char(j, ',')) return 0;
    if (!js_char(j, '{')) return 0;
    if (!js_str(j, key, sizeof key) || strcmp(key, "id") != 0 || !js_char(j, ':')
        || !js_str(j, val, sizeof val) || strcmp(val, law->id) != 0 || !js_char(j, ',')) {
      j->ok = 0;
      return 0;
    }
    if (!js_str(j, key, sizeof key) || strcmp(key, "status") != 0 || !js_char(j, ':')
        || !js_str(j, val, sizeof val) || strcmp(val, "discharged") != 0 || !js_char(j, ',')) {
      j->ok = 0;
      return 0;
    }
    if (!js_str(j, key, sizeof key) || strcmp(key, "mechanism") != 0 || !js_char(j, ':')
        || !js_str(j, val, sizeof val) || strcmp(val, law->mechanism) != 0 || !js_char(j, ',')) {
      j->ok = 0;
      return 0;
    }
    if (!js_str(j, key, sizeof key) || strcmp(key, "evidence") != 0 || !js_char(j, ':')
        || !js_char(j, '[')) {
      j->ok = 0;
      return 0;
    }
    for (size_t e = 0; law->evidence[e] != NULL; e++) {
      if (e > 0 && !js_char(j, ',')) return 0;
      if (!js_str(j, val, sizeof val) || strcmp(val, law->evidence[e]) != 0) {
        j->ok = 0;
        return 0;
      }
    }
    if (!js_char(j, ']') || !js_char(j, '}')) return 0;
  }
  return js_char(j, ']');
}

static int js_assumptions(JScan *j, char o1_syms[4][64], size_t *o1_n,
                          char o3_syms[4][64], size_t *o3_n) {
  static const char *const IDS[3] = {"O1", "O2", "O3"};
  char key[32];
  char id[16];
  char status[32];
  *o1_n = 0;
  *o3_n = 0;
  if (!js_char(j, '[')) return 0;
  for (size_t r = 0; r < 3u; r++) {
    int used = 0;
    if (r > 0 && !js_char(j, ',')) return 0;
    if (!js_char(j, '{')) return 0;
    if (!js_str(j, key, sizeof key) || strcmp(key, "id") != 0 || !js_char(j, ':')
        || !js_str(j, id, sizeof id) || strcmp(id, IDS[r]) != 0 || !js_char(j, ',')) {
      j->ok = 0;
      return 0;
    }
    if (!js_str(j, key, sizeof key) || strcmp(key, "status") != 0 || !js_char(j, ':')
        || !js_str(j, status, sizeof status) || !js_char(j, ',')) {
      j->ok = 0;
      return 0;
    }
    if (!js_str(j, key, sizeof key) || strcmp(key, "used") != 0 || !js_char(j, ':')
        || !js_bool(j, &used) || !js_char(j, ',')) {
      j->ok = 0;
      return 0;
    }
    if (r == 1u) {
      int is_open = strcmp(status, "open") == 0;
      int is_none = strcmp(status, "not-used") == 0;
      if ((!is_open && !is_none) || (is_none && used)) {
        j->ok = 0;
        return 0;
      }
    } else {
      int is_assumed = strcmp(status, "assumed") == 0;
      int is_none = strcmp(status, "not-used") == 0;
      if ((!is_assumed && !is_none) || (is_none && used)) {
        j->ok = 0;
        return 0;
      }
    }
    if (!js_str(j, key, sizeof key) || strcmp(key, "symbols") != 0 || !js_char(j, ':')
        || !js_char(j, '[')) {
      j->ok = 0;
      return 0;
    }
    if (js_peek(j) != ']') {
      for (;;) {
        char sym[64];
        if (!js_str(j, sym, sizeof sym)) return 0;
        if (r == 1u) {
          j->ok = 0;
          return 0;
        }
        if (r == 0u) {
          if (*o1_n >= 4u) { j->ok = 0; return 0; }
          memcpy(o1_syms[(*o1_n)++], sym, strlen(sym) + 1u);
        } else {
          if (*o3_n >= 4u) { j->ok = 0; return 0; }
          memcpy(o3_syms[(*o3_n)++], sym, strlen(sym) + 1u);
        }
        if (js_peek(j) == ',') { j->pos++; continue; }
        break;
      }
    }
    if (r != 1u) {
      size_t n = r == 0u ? *o1_n : *o3_n;
      if ((n != 0u) != (used != 0)) {
        j->ok = 0;
        return 0;
      }
    }
    if (!js_char(j, ']') || !js_char(j, '}')) return 0;
  }
  return js_char(j, ']');
}

/* S13 u3 (Q-S13-4 (a)): copies the progress object of the check --json line
   in the file PATH to TEXT. The line must be that of a pass: version 1, ok
   true, no diagnostics, typed = parsed and laws_discharged = laws_total. */
static int check_progress_text(const char *path, char *text, size_t cap) {
  static const char HEAD[] = "{\"version\":1,\"ok\":true,\"diagnostics\":[],\"progress\":";
  static const char *const KEYS[4] = {"parsed", "typed", "laws_discharged", "laws_total"};
  char line[4096];
  char key[32];
  uint64_t n[4] = {0, 0, 0, 0};
  JScan j;
  size_t start;
  FILE *f = fopen(path, "rb");
  if (f == NULL) return 0;
  j.s = line;
  j.pos = 0;
  j.len = fread(line, 1, sizeof line, f);
  j.ok = !ferror(f) && j.len < sizeof line;
  fclose(f);
  (void)js_word(&j, HEAD);
  start = j.pos;
  (void)js_char(&j, '{');
  for (size_t k = 0; j.ok && k < 4u; k++) {
    j.ok = (k == 0u || js_char(&j, ',')) && js_str(&j, key, sizeof key)
      && strcmp(key, KEYS[k]) == 0 && js_char(&j, ':') && js_u64(&j, &n[k]);
  }
  if (!js_char(&j, '}') || n[0] != n[1] || n[2] != n[3] || j.pos - start + 1u > cap) return 0;
  memcpy(text, line + start, j.pos - start);
  text[j.pos - start] = '\0';
  return 1;
}

static int axioms_render(FILE *in, const char *check_path, FILE *out) {
  Arena arena;
  Diag diag;
  Out jout;
  char *buf;
  size_t len;
  JScan j;
  char o1_syms[4][64];
  char o3_syms[4][64];
  size_t o1_n = 0;
  size_t o3_n = 0;
  int found_laws = 0;
  int found_assumptions = 0;
  int first = 1;
  size_t as_start = 0;
  size_t as_end = 0;
  char progress[160];
  if (!check_progress_text(check_path, progress, sizeof progress)) {
    fprintf(stderr, "reporttool: invalid check --json line\n");
    return 1;
  }
  arena_init(&arena, ARENA_LIMIT_BYTES);
  buf = arena_alloc(&arena, SOURCE_MAX_BYTES + 1u);
  if (buf == NULL) { arena_release(&arena); return 1; }
  len = fread(buf, 1, SOURCE_MAX_BYTES + 1u, in);
  if (ferror(in) || len == 0 || len > SOURCE_MAX_BYTES) {
    fprintf(stderr, "reporttool: invalid input length\n");
    arena_release(&arena);
    return 1;
  }
  if (buf[len - 1u] == '\n') len--;
  if (memchr(buf, '\n', len) != NULL) {
    fprintf(stderr, "reporttool: expected one JSON line\n");
    arena_release(&arena);
    return 1;
  }
  j.s = buf;
  j.pos = 0;
  j.len = len;
  j.ok = 1;
  if (js_char(&j, '{') && js_peek(&j) != '}') {
    for (;;) {
      char key[64];
      if (!js_str(&j, key, sizeof key) || !js_char(&j, ':')) break;
      if (strcmp(key, "laws") == 0) {
        found_laws++;
        if (!js_laws(&j)) break;
      } else if (strcmp(key, "assumptions") == 0) {
        found_assumptions++;
        as_start = j.pos;
        if (!js_assumptions(&j, o1_syms, &o1_n, o3_syms, &o3_n)) break;
        as_end = j.pos;
      } else {
        if (!js_skip(&j, 0)) break;
      }
      if (js_peek(&j) == ',') { j.pos++; continue; }
      (void)js_char(&j, '}');
      break;
    }
  }
  int ok = j.ok && j.pos == j.len && found_laws == 1 && found_assumptions == 1;
  if (!ok) {
    fprintf(stderr, "reporttool: invalid report JSON at byte %zu\n", j.pos);
    arena_release(&arena);
    return 1;
  }
  diag_init(&diag);
  out_init(&jout, &arena, &diag, NULL);
  ok = put_text(&jout, "{\"version\":1,\"ok\":true,\"diagnostics\":[],\"progress\":")
    && put_text(&jout, progress) && put_text(&jout, ",\"axioms\":[");
  for (size_t i = 0; ok && i < o3_n; i++) {
    ok = (first || put_text(&jout, ",")) && put_string(&jout, o3_syms[i]);
    first = 0;
  }
  for (size_t i = 0; ok && i < o1_n; i++) {
    ok = (first || put_text(&jout, ",")) && put_string(&jout, o1_syms[i]);
    first = 0;
  }
  ok = ok && put_text(&jout, "],\"assumptions\":")
    && put(&jout, buf + as_start, as_end - as_start)
    && put_text(&jout, "}\n")
    && fwrite(jout.data, 1, jout.len, out) == jout.len
    && !ferror(out);
  arena_release(&arena);
  return ok ? 0 : 1;
}

/* E13 (--shards-check): validate footprints and shards invariants on one report line. */
enum { SHARD_FAMS_MAX = 128, SHARD_NAME_MAX = 128 };

static size_t shard_fam_pos(const char *fams, size_t fam_n, const char *name) {
  for (size_t i = 0; i < fam_n; i++) {
    if (strcmp(fams + i * SHARD_NAME_MAX, name) == 0)
      return i;
  }
  return fam_n;
}

static int js_footprints_fams(JScan *j, char *fams, size_t *fam_n) {
  char key[32];
  char name[SHARD_NAME_MAX];
  *fam_n = 0;
  if (!js_char(j, '[')) return 0;
  if (js_peek(j) == ']') {
    j->pos++;
    return 1;
  }
  for (;;) {
    if (!js_char(j, '{')) return 0;
    if (!js_str(j, key, sizeof key) || strcmp(key, "family") != 0 || !js_char(j, ':')
        || !js_str(j, name, sizeof name) || !js_char(j, ',')) {
      j->ok = 0;
      return 0;
    }
    if (*fam_n >= SHARD_FAMS_MAX) { j->ok = 0; return 0; }
    memcpy(fams + (*fam_n) * SHARD_NAME_MAX, name, strlen(name) + 1u);
    (*fam_n)++;
    if (!js_str(j, key, sizeof key) || strcmp(key, "reads") != 0 || !js_char(j, ':')
        || !js_skip(j, 0) || !js_char(j, ',')) {
      j->ok = 0;
      return 0;
    }
    if (!js_str(j, key, sizeof key) || strcmp(key, "writes") != 0 || !js_char(j, ':')
        || !js_skip(j, 0) || !js_char(j, '}')) {
      j->ok = 0;
      return 0;
    }
    if (js_peek(j) == ',') { j->pos++; continue; }
    break;
  }
  return js_char(j, ']');
}

static int js_shards_check(JScan *j, const char *fams, size_t fam_n) {
  char key[32];
  char name[SHARD_NAME_MAX];
  unsigned char want_cross[SHARD_FAMS_MAX] = {0};
  unsigned char seen_cross[SHARD_FAMS_MAX] = {0};
  unsigned char seen_comp[SHARD_FAMS_MAX] = {0};
  uint64_t letter_count = 0;
  size_t touched_n = 0;
  size_t letter_n = 0;
  size_t comp_n = 0;
  if (!js_char(j, '{')) return 0;
  if (!js_str(j, key, sizeof key) || strcmp(key, "touched") != 0 || !js_char(j, ':')
      || !js_char(j, '[')) {
    j->ok = 0;
    return 0;
  }
  if (js_peek(j) != ']') {
    for (;;) {
      size_t sp_n = 0;
      if (touched_n >= fam_n) { j->ok = 0; return 0; }
      if (!js_char(j, '{')) return 0;
      if (!js_str(j, key, sizeof key) || strcmp(key, "family") != 0 || !js_char(j, ':')
          || !js_str(j, name, sizeof name)
          || strcmp(name, fams + touched_n * SHARD_NAME_MAX) != 0 || !js_char(j, ',')) {
        j->ok = 0;
        return 0;
      }
      if (!js_str(j, key, sizeof key) || strcmp(key, "spaces") != 0 || !js_char(j, ':')
          || !js_char(j, '[')) {
        j->ok = 0;
        return 0;
      }
      if (js_peek(j) != ']') {
        for (;;) {
          if (!js_str(j, name, sizeof name)) return 0;
          sp_n++;
          if (js_peek(j) == ',') { j->pos++; continue; }
          break;
        }
      }
      if (!js_char(j, ']') || !js_char(j, '}')) return 0;
      if (sp_n >= 2u) want_cross[touched_n] = 1;
      touched_n++;
      if (js_peek(j) == ',') { j->pos++; continue; }
      break;
    }
  }
  if (touched_n != fam_n || !js_char(j, ']') || !js_char(j, ',')) {
    j->ok = 0;
    return 0;
  }
  if (!js_str(j, key, sizeof key) || strcmp(key, "cross_shard_letter_count") != 0
      || !js_char(j, ':') || !js_u64(j, &letter_count) || !js_char(j, ',')) {
    j->ok = 0;
    return 0;
  }
  if (!js_str(j, key, sizeof key) || strcmp(key, "cross_shard_letters") != 0
      || !js_char(j, ':') || !js_char(j, '[')) {
    j->ok = 0;
    return 0;
  }
  if (js_peek(j) != ']') {
    for (;;) {
      size_t idx;
      if (!js_str(j, name, sizeof name)) return 0;
      idx = shard_fam_pos(fams, fam_n, name);
      if (idx >= fam_n || !want_cross[idx] || seen_cross[idx]) {
        j->ok = 0;
        return 0;
      }
      seen_cross[idx] = 1;
      letter_n++;
      if (js_peek(j) == ',') { j->pos++; continue; }
      break;
    }
  }
  if (letter_count != (uint64_t)letter_n || !js_char(j, ']') || !js_char(j, ',')) {
    j->ok = 0;
    return 0;
  }
  for (size_t i = 0; i < fam_n; i++) {
    if (seen_cross[i] != want_cross[i]) { j->ok = 0; return 0; }
  }
  if (!js_str(j, key, sizeof key) || strcmp(key, "components") != 0 || !js_char(j, ':')
      || !js_char(j, '[')) {
    j->ok = 0;
    return 0;
  }
  if (js_peek(j) != ']') {
    for (;;) {
      if (!js_char(j, '[') || js_peek(j) == ']') { j->ok = 0; return 0; }
      for (;;) {
        size_t idx;
        if (!js_str(j, name, sizeof name)) return 0;
        idx = shard_fam_pos(fams, fam_n, name);
        if (idx >= fam_n || seen_comp[idx]) { j->ok = 0; return 0; }
        seen_comp[idx] = 1;
        if (js_peek(j) == ',') { j->pos++; continue; }
        break;
      }
      if (!js_char(j, ']')) return 0;
      comp_n++;
      if (js_peek(j) == ',') { j->pos++; continue; }
      break;
    }
  }
  if (!js_char(j, ']') || !js_char(j, '}')) return 0;
  if ((fam_n > 0u && comp_n == 0u) || (fam_n == 0u && comp_n != 0u)) {
    j->ok = 0;
    return 0;
  }
  for (size_t i = 0; i < fam_n; i++) {
    if (seen_comp[i] != 1u) { j->ok = 0; return 0; }
  }
  return 1;
}

static int shards_check(FILE *in) {
  Arena arena;
  char *buf;
  char *fams;
  size_t len;
  size_t fam_n = 0;
  JScan j;
  int found_fp = 0;
  int found_shards = 0;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  buf = arena_alloc(&arena, SOURCE_MAX_BYTES + 1u);
  fams = arena_alloc(&arena, (size_t)SHARD_FAMS_MAX * SHARD_NAME_MAX);
  if (buf == NULL || fams == NULL) { arena_release(&arena); return 1; }
  len = fread(buf, 1, SOURCE_MAX_BYTES + 1u, in);
  if (ferror(in) || len == 0 || len > SOURCE_MAX_BYTES) {
    fprintf(stderr, "reporttool: invalid input length\n");
    arena_release(&arena);
    return 1;
  }
  if (buf[len - 1u] == '\n') len--;
  if (memchr(buf, '\n', len) != NULL) {
    fprintf(stderr, "reporttool: expected one JSON line\n");
    arena_release(&arena);
    return 1;
  }
  j.s = buf;
  j.pos = 0;
  j.len = len;
  j.ok = 1;
  if (js_char(&j, '{') && js_peek(&j) != '}') {
    for (;;) {
      char key[64];
      if (!js_str(&j, key, sizeof key) || !js_char(&j, ':')) break;
      if (strcmp(key, "footprints") == 0) {
        found_fp++;
        if (!js_footprints_fams(&j, fams, &fam_n)) break;
      } else if (strcmp(key, "shards") == 0) {
        found_shards++;
        if (found_fp != 1 || !js_shards_check(&j, fams, fam_n)) { j.ok = 0; break; }
      } else {
        if (!js_skip(&j, 0)) break;
      }
      if (js_peek(&j) == ',') { j.pos++; continue; }
      (void)js_char(&j, '}');
      break;
    }
  }
  int ok = j.ok && j.pos == j.len && found_fp == 1 && found_shards == 1;
  if (!ok)
    fprintf(stderr, "reporttool: invalid shards JSON at byte %zu\n", j.pos);
  arena_release(&arena);
  return ok ? 0 : 1;
}

static int test_report_write_error(void) {
  int fds[2];
  if (pipe(fds) != 0) return 0;
  close(fds[0]);
  FILE *out = fdopen(fds[1], "w");
  if (out == NULL) {
    close(fds[1]);
    return 0;
  }
  char buffer[4096];
  Arena arena;
  Diag diag;
  static const Machine machine = {0};
  arena_init(&arena, ARENA_LIMIT_BYTES);
  diag_init(&diag);
  void (*previous)(int) = signal(SIGPIPE, SIG_IGN);
  int ok = previous != SIG_ERR
    && setvbuf(out, buffer, _IOFBF, sizeof buffer) == 0
    && report_print(&machine, NULL, "report-test", &arena, &diag, out) == 2;
  fclose(out);
  if (previous != SIG_ERR) signal(SIGPIPE, previous);
  arena_release(&arena);
  if (!ok) fputs("reporttool: expected exit 2 for a buffered write error\n", stderr);
  return ok;
}

/* S13 u3: check_json_write on a refusal. The wanted line is HEAD, the JSON
   string of HINT (null when HINT is NULL), then TAIL. */
static int check_line(const Diag *diag, const char *head, const char *hint, const char *tail) {
  static const CheckProgress progress = {3, 1, 0, 2};
  Arena arena;
  Diag sink;
  Out got;
  Out want;
  int ok;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  diag_init(&sink);
  out_init(&got, &arena, &sink, "check");
  out_init(&want, &arena, &sink, "check");
  ok = check_json_write(NULL, "a\"b.lang", diag, &progress, &got)
    && put_text(&want, head) && put_string(&want, hint) && put_text(&want, tail)
    && got.len == want.len && memcmp(got.data, want.data, want.len) == 0;
  if (!ok)
    fprintf(stderr, "FAIL check line: wanted %s, got %s\n",
            want.data == NULL ? "<null>" : want.data, got.data == NULL ? "<null>" : got.data);
  arena_release(&arena);
  return ok;
}

#define CHECK_LINE_TAIL "}],\"progress\":{\"parsed\":3,\"typed\":1,\"laws_discharged\":0,\"laws_total\":2},\"axioms\":[],\"assumptions\":[]}"

/* S13 u3 (Q-S13-3 (a)): the diagnostic of a refusal. */
static int test_check_json_refusal(void) {
  Diag d;
  const char *hint = refuse_hint("REFUSE_KIT");
  int ok = hint != NULL && refuse_hint("PARSE") == NULL;
  /* A span, a hint and a fix. The path, the message and the fix text need
     escapes. A valid UTF-8 scalar stays as its bytes. */
  diag_init(&d);
  diag_fix(&d, span_make(2, 5, 2, 8), "x\ty");
  (void)diag_fail_at(&d, span_make(2, 1, 3, 4), "REFUSE_KIT", "f", "bad \"q\" \xc3\xa9 \x01");
  ok = ok && check_line(&d,
    "{\"version\":1,\"ok\":false,\"diagnostics\":[{\"code\":\"REFUSE_KIT\","
    "\"message\":\"f: bad \\\"q\\\" \xc3\xa9 \\u0001\","
    "\"span\":{\"file\":\"a\\\"b.lang\",\"line\":2,\"col\":1,\"end_line\":3,\"end_col\":4},\"hint\":",
    hint,
    ",\"fix\":{\"span\":{\"file\":\"a\\\"b.lang\",\"line\":2,\"col\":5,\"end_line\":2,\"end_col\":8},"
    "\"text\":\"x\\u0009y\"}" CHECK_LINE_TAIL);
  /* No definition, no span, no hint and no fix. */
  diag_init(&d);
  (void)diag_fail(&d, "PARSE", NULL, "unexpected end");
  ok = ok && check_line(&d,
    "{\"version\":1,\"ok\":false,\"diagnostics\":[{\"code\":\"PARSE\","
    "\"message\":\"-: unexpected end\",\"span\":null,\"hint\":",
    NULL,
    ",\"fix\":null" CHECK_LINE_TAIL);
  if (!ok) fputs("reporttool: check --json refusal lines failed\n", stderr);
  return ok;
}

/* S13 u3 (Q-S13-1 (a)): a refused program gives exit 1 and one ok:false
   line with no axioms and no assumptions. */
static int test_check_json_refused(void) {
  static const char text[] = "def bad : Nat := missing\n";
  static const char head[] = "{\"version\":1,\"ok\":false,\"diagnostics\":[{\"code\":\"";
  static const char tail[] = ",\"axioms\":[],\"assumptions\":[]}\n";
  char got[2048] = {0};
  Arena arena;
  Diag diag;
  Options opt;
  FILE *out = tmpfile();
  size_t n;
  int ok;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  diag_init(&diag);
  check_json_opt(&opt, "refused-test");
  ok = out != NULL && check_json(&opt, &arena, text, strlen(text), &diag, out) == 1 && diag.set;
  if (ok) {
    rewind(out);
    ok = fgets(got, sizeof got, out) != NULL && fgetc(out) == EOF;
  }
  n = strlen(got);
  ok = ok && strncmp(got, head, strlen(head)) == 0
    && n >= strlen(tail) && strcmp(got + n - strlen(tail), tail) == 0;
  if (!ok) fprintf(stderr, "FAIL check refused: got %s\n", got);
  if (out != NULL) fclose(out);
  arena_release(&arena);
  return ok;
}

/* S13 u3 (Q-S13-1 (a)): OOM gives exit 2 and no JSON. */
static int test_check_json_oom(void) {
  static const CheckProgress progress = {0, 0, 0, 0};
  static const char text[] = "def a : Nat := 0\n";
  static const char keyspace[] = "keyspace Bal : Size -> Key\n";
  Arena arena;
  Diag diag;
  Diag sink;
  Out line;
  Options opt;
  FILE *out = tmpfile();
  int ok;
  /* The line does not fit the arena. */
  arena_init(&arena, 16);
  diag_init(&diag);
  diag_init(&sink);
  (void)diag_fail(&diag, "PARSE", NULL, "x");
  out_init(&line, &arena, &sink, "check");
  ok = !check_json_write(NULL, "t", &diag, &progress, &line)
    && sink.set && strcmp(sink.code, "OOM") == 0;
  arena_release(&arena);
  /* The front does not fit the arena. */
  arena_init(&arena, 64);
  diag_init(&diag);
  check_json_opt(&opt, "oom-test");
  ok = ok && out != NULL
    && check_json(&opt, &arena, text, strlen(text), &diag, out) == 2
    && diag.set && strcmp(diag.code, "OOM") == 0
    && ftell(out) == 0;
  arena_release(&arena);
  /* The program parses but the arena cannot hold the generated Key prelude. */
  arena_init(&arena, (size_t)31 << 16);
  diag_init(&diag);
  ok = ok && check_json(&opt, &arena, keyspace, strlen(keyspace), &diag, out) == 2
    && diag.set && strcmp(diag.code, "OOM") == 0
    && ftell(out) == 0;
  if (out != NULL) fclose(out);
  arena_release(&arena);
  if (!ok) fputs("reporttool: expected exit 2 and no JSON for OOM\n", stderr);
  return ok;
}

static int test_check_json_duplicate_option(void) {
  char *args[] = {"langc", "check", "--json", "--json"};
  Options opt;
  Diag diag;
  diag_init(&diag);
  int ok = !parse_options(4, args, &opt, &diag)
    && diag.set && strcmp(diag.code, "USAGE") == 0;
  if (!ok) fputs("reporttool: expected USAGE for duplicate --json\n", stderr);
  return ok;
}

/* S13 u3 (Q-S13-1 (a)): a write error of the check --json line is exit 2. */
static int test_check_write_error(void) {
  static const char text[] = "def a : Nat := 0\n";
  int fds[2];
  if (pipe(fds) != 0) return 0;
  close(fds[0]);
  FILE *out = fdopen(fds[1], "w");
  if (out == NULL) {
    close(fds[1]);
    return 0;
  }
  char buffer[4096];
  Arena arena;
  Diag diag;
  Options opt;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  diag_init(&diag);
  check_json_opt(&opt, "write-test");
  void (*previous)(int) = signal(SIGPIPE, SIG_IGN);
  int ok = previous != SIG_ERR
    && setvbuf(out, buffer, _IOFBF, sizeof buffer) == 0
    && check_json(&opt, &arena, text, strlen(text), &diag, out) == 2
    && diag.set && strcmp(diag.code, "IO") == 0;
  fclose(out);
  if (previous != SIG_ERR) signal(SIGPIPE, previous);
  arena_release(&arena);
  if (!ok) fputs("reporttool: expected exit 2 for a check --json write error\n", stderr);
  return ok;
}

int main(int argc, char **argv) {
  if (argc == 2 && strcmp(argv[1], "--ind-render") == 0)
    return ind_render(stdin, stdout);
  if (argc == 3 && strcmp(argv[1], "--axioms-render") == 0)
    return axioms_render(stdin, argv[2], stdout);
  if (argc == 2 && strcmp(argv[1], "--shards-check") == 0)
    return shards_check(stdin);
  if (argc != 1) {
    fprintf(stderr, "usage: reporttool [--ind-render | --axioms-render CHECK | --shards-check]\n");
    return 2;
  }
  int ok = 1;
  /* This type mentions an assumption, but the body does not use it. */
  ok &= report(
    "def unused : (p : Path Digest 1 1) -> Path Digest (first (nodeDigestInj 0 0 0 0 p) @ i0) 0 := fun p => refl\n",
    "},\"axioms\":[],\"assumptions\":[{\"id\":\"O1\",");
  /* refl reads its endpoint back into the body as an opaque OP_AXIOM. */
  ok &= report(
    "def reflected : (p : Path Digest 1 1) -> Path (Path Digest 0 0) (first (nodeDigestInj 0 0 0 0 p)) (first (nodeDigestInj 0 0 0 0 p)) := fun p => refl\n",
    "},\"axioms\":[\"nodeDigestInj\"],\"assumptions\":[{\"id\":\"O1\",");
  ok &= test_esc();
  ok &= test_ind();
  ok &= test_dsurf();
  ok &= test_dedup();
  ok &= test_laws();
  ok &= test_o1();
  ok &= test_o2();
  ok &= test_o3();
  ok &= test_shards();
  ok &= test_report_write_error();
  ok &= test_check_json_refusal();
  ok &= test_check_json_refused();
  ok &= test_check_json_oom();
  ok &= test_check_json_duplicate_option();
  ok &= test_check_write_error();
  if (ok)
    puts("report regressions: passed");
  return ok ? 0 : 1;
}
