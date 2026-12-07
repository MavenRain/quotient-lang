# JSON check output (A2)

This file specifies the schema of `langc [--kit] check [--json] PROG`
(`docs/PLAN.md`, A2 target, S13, rulings Q-S13-1 to Q-S13-4). An agent reads
one compact JSON line from stdout and does not parse text diagnostics. Schema
version is `1`.

## Usage

```
build/langc check --json PROG
build/langc check PROG --json
build/langc --kit check --json PROG
build/langc --kit check PROG --json
```

`--json` is valid before or after `PROG` (Q-S13-1 (a)). Both orders write
the same bytes.

| Exit | stdout | stderr |
| --- | --- | --- |
| 0 | one compact JSON line with `ok: true` and empty `diagnostics` | nothing |
| 1 | one compact JSON line with `ok: false` and one diagnostic | nothing |
| 2 | nothing | the text diagnostic `USAGE`, `IO`, `IO_SIZE`, or `OOM` |

`langc` ignores `SIGPIPE` while writing the JSON line, builds the full line
in an arena buffer before writing (`check_json` in `src/main.c`), and checks
`fwrite`, `fputc`, and `fflush`. An arena OOM or stdout write failure exits 2
with a text diagnostic on stderr.

## Rules for the line

- One line is one compact JSON object followed by `\n`. There is no
  whitespace outside string values.
- Every object uses a fixed key order written directly by `check_json_write`
  in `src/front/json.c`.
- String escapes (`put_string` and `json_utf8_width` in `src/front/json.c`):
  `"` and `\` are escaped as `\"` and `\\`. ASCII control bytes below `0x20`
  are escaped as `\u00xx`. Valid multi-byte UTF-8 scalars (2 to 4 bytes,
  excluding overlong forms, UTF-16 surrogates, and values above U+10FFFF) are
  copied as raw UTF-8 bytes. Any invalid byte `0x80` to `0xff` is escaped as
  `\u00xx`. A null string pointer writes `null`.
- The line has no time field.

## Key order

The top-level object has 6 keys in this exact order (Q-S13-2 (a)):

1. `"version"`: integer `1`.
2. `"ok"`: boolean, `true` when `langc check` accepts `PROG`, else `false`.
3. `"diagnostics"`: array. Empty when `ok` is `true`; one diagnostic object
   (the first failure) when `ok` is `false`.
4. `"progress"`: object with 4 integer keys in order: `parsed`, `typed`,
   `laws_discharged`, `laws_total`.
5. `"axioms"`: array of strings. Empty when `ok` is `false`. When `ok` is
   `true`, lists each reached O1 or O3 axiom symbol (definitions with an
   `OP_AXIOM` body reached from a program definition) in definition order
   (O3 before O1).
6. `"assumptions"`: array. Empty when `ok` is `false`. When `ok` is `true`,
   gives the `O1`, `O2`, and `O3` assumption rows in the same format as
   `docs/REPORT-JSON.md` (`assumptions_json` in `src/front/json.c`).

For every accepted program, `langc report PROG` and `langc check --json PROG`
share `assumptions_json` and `core_reach` (`reporttool --axioms-render`
cross-checks all 81 examples and 5 valid demos in `test/gate.sh`).

## Diagnostic object

When `ok` is `false`, `diagnostics` holds one object with 5 keys in order
(Q-S13-3 (a)):

1. `"code"`: string, the diagnostic code (`LEX_*`, `PARSE_*`, `REFUSE_*`,
   `TYPE_*`, etc.).
2. `"message"`: string `DEF: MSG`, the same text that plain `langc check`
   writes after `langc: CODE: ` on stderr (`DEF` is `-` when no declaration
   is active). Lexer and parser messages keep their `FILE:LINE:COL:` prefix.
3. `"span"`: span object or `null`.
4. `"hint"`: string or `null`. Every `REFUSE_*` code of `src/front/check.c`
   (27 codes, `refuse_hint`) emits a non-null ASD-STE100 hint string. Every
   other code emits `null`.
5. `"fix"`: `null`, or `{"span":SPAN,"text":T}` to replace the byte range
   of `SPAN` by `T`.

## Span

`span` is `{"file":F,"line":L,"col":C,"end_line":EL,"end_col":EC}`, or
`null` when the failure has no source position (`line` is 0).

- `file` is the `PROG` path argument passed on the command line.
- Lines and columns start at 1. Columns count bytes. `end_col` is exclusive.
- A lexer or parser failure carries the span of its token.
- A checker failure carries the span of the failing declaration, from its
  first byte to the exclusive end of its last token.
- Generated declarations checked by `check_generated` carry the spans of the
  generated text. `check_label` keeps the span of its enclosing declaration.
  Pairwise commute checks with no single declaration (`check_commute_leaf`)
  emit `span: null`.

## Deterministic fixes

A JSON `fix` edits one source span. `fix` is non-null only at these 5 code
families (Q-S13-3 (a)):

- `LEX_CHAR` (`src/front/lexer.c`, 2 sites): delete the offending byte.
- `REFUSE_CELL` (`src/front/check.c`, `List` head in guest mode): replace
  `List` by `FreeMon`.
- `REFUSE_SIG` (`src/front/check.c`, slot and program-signature type checks):
  replace the declared type span by the required signature type (null if the
  declaration has no type span).
- `REFUSE_STATE` (`src/front/check.c`, second `state` declaration): delete
  the second `state` declaration.
- `REFUSE_STEP` (`src/front/check.c`, second `step` declaration for a
  footprint family): delete the second `step` declaration.

Every other failure emits `"fix": null`.

## Progress

`progress` reports counts for program declarations only (`ORIGIN_PROGRAM`),
excluding `domain/domain.lang`, the kit prelude, and kernel splices:

- `parsed`: program declarations parsed (`and` blocks count each sort;
  `state`, `keyspace`, and `step` declarations count).
- `typed`: program declarations checked before the first failure.
- `laws_discharged`: typed program `def` declarations whose evaluated type
  ends in `Path` or `PathP` (`law_value`). `Trunc1` definitions are not
  counted as laws.
- `laws_total`: `laws_discharged`, plus remaining program `def` declarations
  from the failing declaration to the end whose syntactic type ends in `Path`
  or `PathP` (`law_syntax`).

After a lexer or parser failure, all 4 counts are `0`. `law_syntax` inspects
only syntactic `Path` and `PathP` heads: it does not unfold type aliases and
it counts a syntactic `Path` definition even if its body has an error.

## Example

The row `test/json/REFUSE_SIG.lang` (`langc check --json test/json/REFUSE_SIG.lang`):

```json
{"version":1,"ok":false,"diagnostics":[{"code":"REFUSE_SIG","message":"Query: the slot Query must have the type Type 0 (PLAN section 4)","span":{"file":"test/json/REFUSE_SIG.lang","line":1,"col":1,"end_line":1,"end_col":25},"hint":"Give the design slot its required signature type, use first-order data, and do not redefine kernel names.","fix":{"span":{"file":"test/json/REFUSE_SIG.lang","line":1,"col":13,"end_line":1,"end_col":17},"text":"Type 0"}}],"progress":{"parsed":1,"typed":0,"laws_discharged":0,"laws_total":0},"axioms":[],"assumptions":[]}
```

## Golden rows and gate

`test/json/` holds 34 rows (Q-S13-4 (a)). Each row `STEM.lang` has a golden
`STEM.json`. A row `CODE.TAG.lang` is an additional row for `CODE` (the code
is the stem up to the first dot).

- 3 accepted rows (`ok`, `kit`, `ok-laws`): exit 0, `ok: true`, canonical
  under `langc fmt --check`, no `.fix` file. `ok-laws` discharges 3 `Path`
  laws, includes 3 `Trunc1` non-laws, and reaches both O3 (`nodeDigestInj`,
  `storeLeafInj`, `nodeNotEmpty`) and O1 (`rootInj`).
- 27 `REFUSE_*` rows: one row for every `REFUSE_*` code in
  `src/front/check.c`, including `REFUSE_LAW` (reachable in guest mode via
  the kernel `nodeDigestInj` assumption splice).
- 4 lexer, parser, and type rows: `LEX_CHAR`, `PARSE_EXPECT`,
  `TYPE_MISMATCH`, and `TYPE_MISMATCH.after` (a `Path` law after the failing
  declaration, verifying `laws_total: 1`).
- 8 rows run with `--kit` (`json_kit` in `test/gate.sh`): `kit`, `ok-laws`,
  `REFUSE_APPEND`, `REFUSE_HISTORY_WRITE`, `REFUSE_MAP`, `REFUSE_OVERFLOW`,
  `REFUSE_PARTIAL`, and `REFUSE_STATE`. The remaining 26 rows run in guest
  mode.
- 31 refused rows each have `STEM.fix`. The 5 emitted-fix rows (`LEX_CHAR`,
  `REFUSE_CELL`, `REFUSE_SIG`, `REFUSE_STATE`, `REFUSE_STEP`) use the exact
  span and text from their JSON `fix` object. `build/fronttool fix` applies
  each `.fix` file, and `langc check --json` on the patched source must exit
  0 or exit 1 with a different code.

`test/gate.sh` prints 4 count lines for the json block:

```
json rows: 34 passed
json refusal codes: 27 of 27
json fixes: 31 passed
json usage/io: 9 passed
```
