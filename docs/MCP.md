# MCP server (A4)

`langc mcp` (S14, A4; S19 u5) is an MCP server on stdin and stdout. It
gives the verbs `check --json`, `fmt`, `report` and `circuit` of `langc`
to an agent as 4 tools. The server is in `src/mcp.c`. It calls no
function of `src/main.c`: `src/main.c` gives it the verbs as a callback.
The server is a port of the permit-lang 279f3c2 server, with the
quotient-lang names and 4 tools. The rulings are Q-S14-1 to Q-S14-8 and
Q-S19-8 (`docs/PLAN.md`).

## Usage

```sh
build/langc mcp
build/langc --kit mcp
```

`mcp` takes no other argument: one more argument gives exit 2 and a
`USAGE` diagnostic on stderr. With `--kit`, each tool runs in the kit
mode, as `langc --kit VERB`. At EOF the server exits 0, also after error
replies. It exits 2 when stdin cannot be read or stdout cannot be
written.

## Framing

- The server reads one JSON-RPC 2.0 message on each line of stdin until
  EOF, and writes each reply on one line of stdout. A `\r` before the
  newline is not part of the message. An empty line gets no reply.
- The longest line is 1048576 bytes (1 MiB, `MCP_LINE_MAX_BYTES` in
  `src/mcp.h`), without the newline. A longer line gives -32700 with id
  null. The server drops the rest of that line and reads on.
- A line that is not JSON gives -32700 with id null. The reader is
  `src/jsonin.c`: a duplicate key, a lone surrogate or invalid UTF-8 is
  not JSON (Q-S14-6 (a)).
- An id is absent, a string or an integer. A message that is not a valid
  request gives -32600, with its id when the id is valid, else null.
- A notification (a valid request without an id) gets no reply, also
  when its method is not known.

## Protocol version

`initialize` always gives the protocol revision `2025-11-25`
(`MCP_PROTOCOL_VERSION` in `src/mcp.h`), only the capability `tools`,
and the server info `{"name":"quotient-lang","version":"S14"}`. The
request must have a `protocolVersion` string in its params, else it
gives -32602. The server does not compare that string with its own
revision (Q-S14-1 (a)).

## Methods

| Method | Result |
|---|---|
| `initialize` | the revision, the capabilities and the server info (Protocol version) |
| `ping` | `{}` |
| `tools/list` | the 4 tools, each with its `name`, `description` and `inputSchema` |
| `tools/call` | the tool result (Tools) |

Each other method gives -32601. The server does not need `initialize`
before another method.

## Tools

Each tool reads one program. It takes the path of the program in `path`,
not the source text.

| Tool | Arguments (`inputSchema`) | The CLI verb |
|---|---|---|
| `check` | `path` | `langc check --json PATH` (`docs/CHECK-JSON.md`) |
| `fmt` | `path` | `langc fmt PATH` |
| `report` | `path` | `langc report PATH` (`docs/REPORT-JSON.md`) |
| `circuit` | `path`, optional `field`, `entries`, `step`, `witness`, `compose` | `langc circuit PATH ...` |

`path` is a string, and it is required (Q-S14-4 (a)). A `tools/call`
without a string `path` gives -32602. The server does not read unknown
members of `arguments`.

The `circuit` tool (Q-S19-8 (a)) takes these arguments:

| Argument | JSON kind | Required | CLI flag |
|---|---|---|---|
| `path` | string | yes | `PATH` |
| `field` | string (`bn254` or `babybear`) | no | `--field` |
| `entries` | number (integer 1..64) | no | `--entries` |
| `step` | string | no | `--step` |
| `witness` | string (file path) | no | `--witness` |
| `compose` | string | no | `--compose` |

Type rule: an optional member of `circuit` that is present with the
wrong JSON kind (`field`, `step`, `witness` or `compose` not a string,
or `entries` not a number) gives -32602 (`Invalid params`).

Value rule: the server passes the present arguments to the CLI parser
`parse_circuit_options` with `--` before `path` (so dash-prefixed
filenames are treated as paths, matching `check`, `fmt` and `report`).
Positive integral JSON number lexemes for `entries` (such as `1.0`,
`0.2e1` and `100e-2`) normalize to canonical decimal digits before range
checking. A bad value (unknown `field`, `entries` not an integer in
1..64, empty `step`, `witness` or `compose`, or `compose` combined with
`step`, `witness` or `entries`) gives a tool result with empty item 1,
item 2 set to `langc: USAGE: ...` (no usage block), and `isError` `true`.

A tool result is

```json
{"content":[{"type":"text","text":"STDOUT"},{"type":"text","text":"STDERR"}],"isError":false}
```

The first item is the stdout of the CLI verb. The second item is its
stderr, and it is there only when the stderr is not empty. Invalid UTF-8
bytes in either stream become U+FFFD, also for an incomplete character
in a truncated diagnostic. `isError` is `true` when the exit code of the
verb is not 0. Thus a refused program is a tool result with `isError`
`true`, not a JSON-RPC error (Q-S14-5 (a)).

## Errors

The `message` of each error is the JSON-RPC text (`Parse error`,
`Invalid Request`, `Method not found`, `Invalid params`, `Internal
error`).

| Code | Cause | Row |
|---|---|---|
| -32700 | The line is not JSON, or it is longer than 1 MiB. The id is null. | `errors`, `mcp long line` |
| -32600 | The message is not a valid request: it is not an object (a batch array too), it has no `jsonrpc` `2.0`, no string `method`, an id that is not a string or an integer, or `params` that are not an object or an array. | `errors` |
| -32601 | The method is not one of the 4 methods. | `errors` |
| -32602 | `initialize` has no `protocolVersion` string, or a `tools/call` has no string `name`, `arguments` that are not an object, an unknown tool, no string `path`, or a `circuit` member with the wrong JSON kind. | `errors`, `kit-circuit-errors` |
| -32603 | The server cannot capture the output of the tool (`Internal error`). | none |

Only a failure of `open_memstream` or `fclose` gives -32603. No test row
gets it.

## Limits and state

- The server keeps no state between messages. Each message gets a fresh
  arena (1 GiB limit, `MCP_ARENA_LIMIT_BYTES` in `src/mcp.c`). Each
  `tools/call` runs its verb with fresh options, a fresh diagnostic and
  a fresh arena (Q-S14-5 (a)).
- The server gives tools only: no `resources`, no `prompts`, no
  cancellation and no progress notices.
- Each tool reads its program from the file `path`, and `circuit` reads
  its witness file from `witness` when given. No tool takes source text.
  A relative path starts at the working directory of the server.
- The server puts no size cap on a tool reply, as for `report`. A
  `circuit` reply holds the full words stream: about 168 KB for a small
  BN254 step with default entries 4, about 12 KB for a BabyBear step
  with entries 2, and under 200 bytes for `compose`.

## The test rows

`test/mcp/` has 8 rows: `check`, `errors`, `fmt`, `kit-check`,
`kit-circuit`, `kit-circuit-errors`, `lifecycle` and `report`
(Q-S14-7 (a), Q-S19-8 (a)). Each `X.in` is a list of
messages that starts with `initialize` and `notifications/initialized`,
and `X.out` has the exact bytes of the replies. `build/mcptool`
(`test/mcptool.c`) runs `langc mcp` on each row (`langc --kit mcp` when
`X` starts with `kit-`). The stdout must give the bytes of `X.out`, the
stderr must be empty and the exit status must be 0. The gate also runs
`build/mcptool` on 3 bad inputs (a changed `.out`, a missing `.out` and
no rows), and each must give exit 1. The gate lines are
`mcp rows: 8 passed`, `mcp negatives: 3 of 3`, `mcp tools: 4 of 4`,
`mcp long line: 1 of 1`, `mcp stdio: 2 of 2`, `mcp circuit: 11 of 11` and
`mcp cli equal: 3 of 3` (the mcp block of `test/gate.sh`). The
`mcp long line` check sends a line of 1048577 bytes and then a `ping`.
The `mcp stdio` checks cover a closed stdout pipe and a CRLF-terminated
request at the line limit. The `mcp circuit` check runs
`build/langc --kit circuit` and `build/langc --kit mcp` on 11 fixed cases
(defaults, `entries` including `1.0`/`0.2e1`/`100e-2`, `field`, `step`,
`witness`, `compose`) and compares the reply bytes with the encoded CLI
stdout. The `mcp cli equal`
check runs `check`, `fmt` and `report` on `examples/agg.lang`. The text
of each tool must be the stdout of the CLI verb, byte for byte.
