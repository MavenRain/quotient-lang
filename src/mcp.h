/* The MCP stdio server of `langc mcp` (S14 u2, Q-S14-1 to Q-S14-8 (a);
   S19 u5, Q-S19-8 (a)): the port of permit-lang 279f3c2 src/mcp.h with the
   tools check, fmt, report and circuit. This file calls no function of
   main.c: main.c gives the verbs as a callback. */
#ifndef QUOTIENT_MCP_H
#define QUOTIENT_MCP_H

#include <stddef.h>
#include <stdio.h>

/* The longest request line that the server reads, without the newline. A
   longer line gives -32700 with id null; the server drops the rest of the
   line and reads on (Q-S14-1 (a)). */
#define MCP_LINE_MAX_BYTES ((size_t)1 << 20)

/* The protocol revision that `initialize` always gives (Q-S14-1 (a)). */
#define MCP_PROTOCOL_VERSION "2025-11-25"

/* The tools (Q-S14-3 (a), Q-S19-8 (a)). */
typedef enum {
  MCP_TOOL_CHECK,
  MCP_TOOL_FMT,
  MCP_TOOL_REPORT,
  MCP_TOOL_CIRCUIT
} McpTool;

/* The arguments of one tools/call (Q-S14-4 (a), Q-S19-8 (a)). Optional
   members of `circuit` are NULL when absent. */
typedef struct {
  const char *path;    /* the program file */
  const char *field;   /* circuit: --field value, or NULL */
  const char *entries; /* circuit: --entries JSON number text, or NULL */
  const char *step;    /* circuit: --step value, or NULL */
  const char *witness; /* circuit: --witness file path, or NULL */
  const char *compose; /* circuit: --compose definition name, or NULL */
} McpArgs;

/* Runs the verb of TOOL as the CLI does (`check --json PATH`, `fmt PATH`,
   `report PATH`, `circuit PATH ...`) with fresh Options, a fresh Diag and a
   fresh Arena (Q-S14-5 (a), Q-S19-8 (a)). Writes the CLI stdout to OUT and
   the CLI stderr to ERR. Returns the CLI exit code. */
typedef int (*McpRunTool)(McpTool tool, const McpArgs *args, FILE *out, FILE *err);

/* Reads one JSON-RPC 2.0 message on each line of IN until EOF and writes
   each reply on one line of OUT. Returns 0, or 2 when IN cannot be read or
   OUT cannot be written. */
int mcp_serve(FILE *in, FILE *out, McpRunTool run_tool);

#endif
