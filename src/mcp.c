#define _POSIX_C_SOURCE 200809L
/* The MCP stdio server of `langc mcp` (mcp.h): the framing, the lifecycle
   (Q-S14-1 (a)) and the tools check, fmt, report and circuit (Q-S14-3 to
   Q-S14-5 (a), Q-S19-8 (a)). The port of permit-lang 279f3c2 src/mcp.c. Its
   changes: the 4 tools of quotient-lang, the optional members of circuit,
   and the name mcp_string of the string writer (src/front/json.h has a
   put_string). */
#include "mcp.h"

#include <stdlib.h>
#include <string.h>

#include "front/base.h"
#include "jsonin.h"
#include "jsonout.h"
/* The arena of one request line (the limit of main.c). */
#define MCP_ARENA_LIMIT_BYTES ((size_t)1 << 30)

/* JSON-RPC 2.0 error codes. */
enum {
  RPC_PARSE = -32700,
  RPC_BAD_REQUEST = -32600,
  RPC_UNKNOWN_METHOD = -32601,
  RPC_BAD_PARAMS = -32602,
  RPC_INTERNAL = -32603
};

/* The tools/list result (Q-S14-3, Q-S14-4 and Q-S19-8 (a)). */
static const char MCP_TOOLS[] =
  "{\"tools\":["
  "{\"name\":\"check\",\"description\":\"Checks the quotient-lang program at path. The text is the langc check --json line.\","
  "\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}},"
  "{\"name\":\"fmt\",\"description\":\"Gives the canonical text of the quotient-lang program at path, as langc fmt.\","
  "\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}},"
  "{\"name\":\"report\",\"description\":\"Gives the JSON report of the quotient-lang program at path, as langc report.\","
  "\"inputSchema\":{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}},"
  "{\"name\":\"circuit\",\"description\":\"Gives the circuit words of the quotient-lang program at path, as langc circuit.\","
  "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
  "\"path\":{\"type\":\"string\"},"
  "\"field\":{\"type\":\"string\",\"enum\":[\"bn254\",\"babybear\"]},"
  "\"entries\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64},"
  "\"step\":{\"type\":\"string\"},"
  "\"witness\":{\"type\":\"string\"},"
  "\"compose\":{\"type\":\"string\"}"
  "},\"required\":[\"path\"]}}"
  "]}";

/* The shared writer replaces invalid UTF-8 bytes in captured CLI output
   (including truncated diagnostics) so every reply remains valid JSON. */
static void mcp_string(const char *text, size_t len, FILE *out) {
  json_string_n(text, len, out);
}

/* Writes the id of a request: a string, an integer (its source text) or
   null. */
static void put_id(const JsonValue *id, FILE *out) {
  if (id != NULL && id->kind == JSON_STRING) {
    mcp_string(id->text, id->len, out);
    return;
  }
  fputs(id != NULL && id->kind == JSON_NUMBER ? id->text : "null", out);
}

static void rpc_head(const JsonValue *id, FILE *out) {
  fputs("{\"jsonrpc\":\"2.0\",\"id\":", out);
  put_id(id, out);
}

static void rpc_error(const JsonValue *id, int code, const char *message, FILE *out) {
  rpc_head(id, out);
  fprintf(out, ",\"error\":{\"code\":%d,\"message\":", code);
  mcp_string(message, strlen(message), out);
  fputs("}}\n", out);
}

/* `initialize` always gives MCP_PROTOCOL_VERSION, whatever revision the
   client asks for (Q-S14-1 (a)). */
static void mcp_initialize(Arena *arena, const JsonValue *id, const JsonValue *params, McpRunTool run_tool, FILE *out) {
  (void)arena;
  (void)run_tool;
  if (json_get_string(json_member(params, "protocolVersion")) == NULL) {
    rpc_error(id, RPC_BAD_PARAMS, "Invalid params", out);
    return;
  }
  rpc_head(id, out);
  fputs(",\"result\":{\"protocolVersion\":\"" MCP_PROTOCOL_VERSION "\",\"capabilities\":{\"tools\":{}},"
        "\"serverInfo\":{\"name\":\"quotient-lang\",\"version\":\"S14\"}}}\n",
        out);
}

static void mcp_ping(Arena *arena, const JsonValue *id, const JsonValue *params, McpRunTool run_tool, FILE *out) {
  (void)arena;
  (void)params;
  (void)run_tool;
  rpc_head(id, out);
  fputs(",\"result\":{}}\n", out);
}

static void mcp_tools_list(Arena *arena, const JsonValue *id, const JsonValue *params, McpRunTool run_tool, FILE *out) {
  (void)arena;
  (void)params;
  (void)run_tool;
  rpc_head(id, out);
  fputs(",\"result\":", out);
  fputs(MCP_TOOLS, out);
  fputs("}\n", out);
}

/* Reads an optional string member KEY of ARGS into *OUT. Returns 1 when KEY is
   absent (*OUT stays NULL) or is a string without a NUL byte, else 0. */
static int opt_string(const JsonValue *args, const char *key, const char **out) {
  const JsonValue *v = json_member(args, key);
  if (v == NULL) return 1;
  *out = json_get_string(v);
  return *out != NULL;
}

/* Normalizes a positive integral RFC 8259 JSON number lexeme (up to 10 digits)
   into BUF so forms such as 1.0, 1e1 and 100e-2 pass CLI decimal parsing.
   Leaves *OUT as S when S is negative, zero, fractional or wider than 10
   digits so the CLI reports USAGE. */
static void normalize_pos_int(const char *s, char buf[16], const char **out) {
  *out = s;
  if (s[0] == '-' || s[0] == '\0') return;
  const char *p = s;
  long long int_digits = 0;
  long long idx = 0;
  long long first_nz = -1;
  long long last_nz = -1;
  char sig[10];
  size_t sig_len = 0;
  while (*p >= '0' && *p <= '9') {
    if (*p != '0') {
      if (first_nz < 0) first_nz = idx;
      last_nz = idx;
    }
    if (first_nz >= 0 && sig_len < sizeof sig) sig[sig_len++] = *p;
    int_digits++;
    idx++;
    p++;
  }
  if (*p == '.') {
    p++;
    while (*p >= '0' && *p <= '9') {
      if (*p != '0') {
        if (first_nz < 0) first_nz = idx;
        last_nz = idx;
      }
      if (first_nz >= 0 && sig_len < sizeof sig) sig[sig_len++] = *p;
      idx++;
      p++;
    }
  }
  long long exp = 0;
  if (*p == 'e' || *p == 'E') {
    int neg = 0;
    p++;
    if (*p == '-') {
      neg = 1;
      p++;
    } else if (*p == '+') {
      p++;
    }
    long long mag = 0;
    while (*p >= '0' && *p <= '9') {
      if (mag < 2000000LL) mag = mag * 10LL + (long long)(*p - '0');
      p++;
    }
    exp = neg ? -mag : mag;
  }
  if (*p != '\0' || first_nz < 0) return;
  long long dot_pos = int_digits + exp;
  if (last_nz >= dot_pos) return;
  long long len = dot_pos - first_nz;
  if (len < 1 || len > 10) return;
  for (size_t k = 0; k < (size_t)len; k++) buf[k] = k < sig_len ? sig[k] : '0';
  buf[len] = '\0';
  *out = buf;
}

/* Reads an optional number member KEY of ARGS into *OUT (canonical decimal
   digits in BUF for positive JSON integers up to 10 digits, else its JSON
   source text). Returns 1 when KEY is absent (*OUT stays NULL) or is a JSON
   number, else 0. */
static int opt_number(const JsonValue *args, const char *key, char buf[16], const char **out) {
  const JsonValue *v = json_member(args, key);
  if (v == NULL) return 1;
  if (v->kind != JSON_NUMBER) return 0;
  normalize_pos_int(v->text, buf, out);
  return 1;
}

/* Runs the tool NAME with ARGS. Returns the exit code of the verb, or -1
   for an unknown tool or a missing or wrong argument kind (Q-S14-4 (a),
   Q-S19-8 (a)). */
static int call_tool(const char *name, const JsonValue *args, McpRunTool run_tool, FILE *out, FILE *err) {
  McpArgs in;
  char entries_buf[16];
  memset(&in, 0, sizeof in);
  in.path = json_get_string(json_member(args, "path"));
  if (in.path == NULL) return -1;
  if (strcmp(name, "check") == 0) return run_tool(MCP_TOOL_CHECK, &in, out, err);
  if (strcmp(name, "fmt") == 0) return run_tool(MCP_TOOL_FMT, &in, out, err);
  if (strcmp(name, "report") == 0) return run_tool(MCP_TOOL_REPORT, &in, out, err);
  if (strcmp(name, "circuit") == 0) {
    if (!opt_string(args, "field", &in.field)) return -1;
    if (!opt_number(args, "entries", entries_buf, &in.entries)) return -1;
    if (!opt_string(args, "step", &in.step)) return -1;
    if (!opt_string(args, "witness", &in.witness)) return -1;
    if (!opt_string(args, "compose", &in.compose)) return -1;
    return run_tool(MCP_TOOL_CIRCUIT, &in, out, err);
  }
  return -1;
}

/* `tools/call`: item 1 is the CLI stdout of the verb, item 2 is the CLI
   stderr when it is not empty, and isError is exit != 0. */
static void mcp_call(Arena *arena, const JsonValue *id, const JsonValue *params, McpRunTool run_tool, FILE *out) {
  (void)arena;
  const char *name = json_get_string(json_member(params, "name"));
  const JsonValue *args = json_member(params, "arguments");
  if (name == NULL || (args != NULL && args->kind != JSON_OBJECT)) {
    rpc_error(id, RPC_BAD_PARAMS, "Invalid params", out);
    return;
  }
  char *text = NULL;
  size_t len = 0;
  char *err_text = NULL;
  size_t err_len = 0;
  FILE *capture = open_memstream(&text, &len);
  FILE *err_capture = open_memstream(&err_text, &err_len);
  int opened = capture != NULL && err_capture != NULL;
  int status = opened ? call_tool(name, args, run_tool, capture, err_capture) : 0;
  /* Close both captures, also when the first close fails. */
  int closed = capture == NULL || fclose(capture) == 0;
  closed = (err_capture == NULL || fclose(err_capture) == 0) && closed;
  if (!opened || !closed) {
    rpc_error(id, RPC_INTERNAL, "Internal error", out);
  } else if (status < 0) {
    rpc_error(id, RPC_BAD_PARAMS, "Invalid params", out);
  } else {
    rpc_head(id, out);
    fputs(",\"result\":{\"content\":[{\"type\":\"text\",\"text\":", out);
    mcp_string(text != NULL ? text : "", text != NULL ? len : 0, out);
    if (err_len > 0) {
      fputs("},{\"type\":\"text\",\"text\":", out);
      mcp_string(err_text, err_len, out);
    }
    fprintf(out, "}],\"isError\":%s}}\n", status != 0 ? "true" : "false");
  }
  free(text);
  free(err_text);
}

typedef void (*McpMethod)(Arena *arena, const JsonValue *id, const JsonValue *params, McpRunTool run_tool, FILE *out);

static const struct {
  const char *name;
  McpMethod run;
} MCP_METHODS[] = {
  {"initialize", mcp_initialize},
  {"ping", mcp_ping},
  {"tools/list", mcp_tools_list},
  {"tools/call", mcp_call},
};

/* An id is absent, a string or an integer. */
static int id_ok(const JsonValue *id) {
  return id == NULL || id->kind == JSON_STRING || (id->kind == JSON_NUMBER && strpbrk(id->text, ".eE") == NULL);
}

/* Answers the message in the LEN bytes of LINE on OUT. A notification (a
   valid request without an id) gets no reply. Any other method gives
   -32601 (Q-S14-1 (a)). */
static void mcp_message(Arena *arena, const char *line, size_t len, McpRunTool run_tool, FILE *out) {
  JsonValue msg;
  Diag diag;
  diag_init(&diag);
  if (!json_parse(arena, line, len, &msg, &diag)) {
    rpc_error(NULL, RPC_PARSE, "Parse error", out);
    return;
  }
  const JsonValue *id = json_member(&msg, "id");
  const JsonValue *params = json_member(&msg, "params");
  const char *version = json_get_string(json_member(&msg, "jsonrpc"));
  const JsonValue *method = json_member(&msg, "method");
  int valid = version != NULL && strcmp(version, "2.0") == 0 && method != NULL && method->kind == JSON_STRING &&
              id_ok(id) && (params == NULL || params->kind == JSON_OBJECT || params->kind == JSON_ARRAY);
  if (!valid) {
    rpc_error(id_ok(id) ? id : NULL, RPC_BAD_REQUEST, "Invalid Request", out);
    return;
  }
  if (id == NULL) return;
  for (size_t i = 0; i < sizeof MCP_METHODS / sizeof MCP_METHODS[0]; i++) {
    if (strlen(MCP_METHODS[i].name) == method->len && memcmp(MCP_METHODS[i].name, method->text, method->len) == 0) {
      MCP_METHODS[i].run(arena, id, params, run_tool, out);
      return;
    }
  }
  rpc_error(id, RPC_UNKNOWN_METHOD, "Method not found", out);
}

/* Reads one line of IN into LINE, with room for one extra byte for a CR.
   Sets *LEN to the length without the line ending. Returns 0 at EOF before
   the first byte, 1 for a line, or -1 for a longer line after draining it. */
static int read_line(FILE *in, char *line, size_t *len) {
  int c = getc(in);
  if (c == EOF) return 0;
  size_t n = 0;
  int over = 0;
  for (; c != EOF && c != '\n'; c = getc(in)) {
    if (n < MCP_LINE_MAX_BYTES + 1) line[n++] = (char)c;
    else over = 1;
  }
  if (n > 0 && line[n - 1] == '\r') n--;
  *len = n;
  return over || n > MCP_LINE_MAX_BYTES ? -1 : 1;
}

int mcp_serve(FILE *in, FILE *out, McpRunTool run_tool) {
  char *line = malloc(MCP_LINE_MAX_BYTES + 1);
  if (line == NULL) return 2;
  size_t len = 0;
  int got;
  int ok = 1;
  while (ok && (got = read_line(in, line, &len)) != 0) {
    Arena arena;
    arena_init(&arena, MCP_ARENA_LIMIT_BYTES);
    if (got < 0) {
      rpc_error(NULL, RPC_PARSE, "Parse error", out);
    } else if (len > 0) {
      mcp_message(&arena, line, len, run_tool, out);
    }
    arena_release(&arena);
    ok = fflush(out) == 0 && !ferror(out);
  }
  free(line);
  return ok && !ferror(in) ? 0 : 2;
}
