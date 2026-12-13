# JSON report (T3)

This file specifies the schema of the T3 JSON law report (`docs/PLAN.md`,
T3 target, S11, rulings Q-S11-1 to Q-S11-27). `langc [--kit] report PROG`
checks `PROG`, builds the report in memory (`src/front/json.c`), and writes
one compact JSON line and a newline to stdout (Q-S11-1 (a), Q-S11-9 (a)).
It does not lower `PROG`, and `quotientd` does not change. Schema version
is `1`. `langc check --json` stays unchanged in S11.

## Rules for the line

- One line is one compact JSON object followed by `\n` (Q-S11-9 (a)). There
  is no whitespace outside string values.
- Every object uses a fixed key order emitted directly by `src/front/json.c`.
- String escapes (`put_string_body` in `src/front/json.c`): `"` and `\` are
  escaped as `\"` and `\\`. ASCII control bytes below `0x20` are escaped
  as `\u00xx`. Valid multi-byte UTF-8 scalars (2 to 4 bytes, excluding
  overlong sequences, UTF-16 surrogates, and values above U+10FFFF) are
  copied as raw UTF-8 bytes. Any invalid byte `0x80` to `0xff` is escaped
  as `\u00xx`. A null string pointer emits `null`.
- Arrays follow source declaration order: keyspaces, program footprint
  families, `reads` and `writes` patterns, `ind` and `d_surface` rows,
  `shards` arrays, and reached `assumptions` symbols. `laws` and
  `assumptions` have fixed top-level order.
- The line has no time field.
- Collect before write: `langc` loads and type-checks `PROG`, then builds
  the full report line in an arena buffer (`report_print` in `src/main.c`)
  before writing to stdout. A refused program writes 0 bytes to stdout
  (Q-S11-8 (a)).

## Key order

The top-level object has 9 keys in this exact order (`report_json` in
`src/front/json.c`):

1. `"version"`: integer `1` (schema version).
2. `"file"`: string, the `PROG` path argument passed on the command line.
3. `"keyspaces"`: array of declared keyspaces.
4. `"footprints"`: array of program body-family footprints.
5. `"ind"`: array of pairwise independence rows.
6. `"d_surface"`: array of non-independent dependence rows (X21).
7. `"shards"`: object with per-family touched keyspaces, cross-shard
   letters, and dependence components (X20). Note: `"shards"` precedes
   `"laws"` in the live output.
8. `"laws"`: array of the 9 static kit-level laws `L1` to `L9`.
9. `"assumptions"`: array of the 3 per-program assumption rows `O1` to `O3`.

## keyspaces

Array of declared keyspace objects in declaration order (Q-S11-15 (a)). Each
element is `{"name": S, "arity": N}`:

- `"name"`: string, the keyspace name.
- `"arity"`: non-negative integer, the number of key arguments.

## footprints

Array of footprint objects for program-declared `family` definitions that
carry a footprint, in declaration order (Q-S11-14 (a)). Each element is
`{"family": F, "reads": [KP], "writes": [KP]}`:

- `"family"`: string, the body family name.
- `"reads"`: array of key-pattern access objects in source order.
- `"writes"`: array of key-pattern access objects in source order.

Each access object `KP` is `{"space": S, "args": [T]}`:

- `"space"`: string, the keyspace name.
- `"args"`: array of pattern argument strings `T`:
  - Field access (`PAT_ARG_FIELD`): `"<base>.<name>"` (for example
    `"b.src"`).
  - Natural literal (`PAT_ARG_NAT`): decimal digits as a string (for
    example `"0"`).
  - Identifier (`PAT_ARG_NAME`): the identifier string.

## ind

Array of pairwise independence rows in `m->ind.rows` order (Q-S11-13 (a)).
Each element is
`{"a": A, "b": B, "verdict": V, "dep_space": D, "clauses": [C]}`:

- `"a"`, `"b"`: strings, the two body family names.
- `"verdict"`: `"ind"`, `"dep"`, or `"ind-if"`.
- `"dep_space"`: string (the colliding keyspace name) when `"verdict"` is
  `"dep"`, otherwise `null`.
- `"clauses"`: empty array `[]` when `"verdict"` is `"ind"` or `"dep"`. When
  `"verdict"` is `"ind-if"`, an array of deduplicated clause objects in
  source order (`ind_clause_seen` omits exact duplicate earlier clauses).

Each clause `C` is `{"lits": [{"left": OPD, "right": OPD}]}`. A clause is
the disjunction of its `left != right` inequality literals; the row holds
when all clauses hold.

Each operand `OPD` has one of four shapes:

- Body field on side `a`: `{"kind":"field","side":"a","name":N}`.
- Body field on side `b`: `{"kind":"field","side":"b","name":N}`.
- Named constant definition: `{"kind":"def","name":N}`.
- Natural number constant: `{"kind":"nat","value":K}` (non-negative
  integer).

## d_surface

Array of dependence rows (the MEV surface `D`, X21, Q-S11-10 (a)) derived
from `ind` in the same order. Rows with verdict `"ind"` are omitted. Each
element is `{"a": A, "b": B, "kind": K}`:

- `"a"`, `"b"`: strings, the two body family names.
- `"kind"`: `"always"` when the `ind` verdict is `"dep"`, or
  `"conditional"` when the `ind` verdict is `"ind-if"`.

## shards

Shard decomposition and cross-shard letter summary (X20, Q-S11-5 (a),
Q-S11-20 (a) to Q-S11-23 (a)). Derived from `keyspaces`, `footprints`, and
`ind` with no new `.lang` syntax. Covers program footprint families only.
When a program has no footprint families, `"shards"` is
`{"touched":[],"cross_shard_letter_count":0,"cross_shard_letters":[],"components":[]}`.

Keys in fixed order:

- `"touched"`: array of `{"family": F, "spaces": [S]}` for each footprint
  family `F` in declaration order. `"spaces"` lists the distinct declared
  keyspaces referenced in `F`'s `reads` union `writes`, in keyspace
  declaration order.
- `"cross_shard_letter_count"`: non-negative integer, the length of
  `"cross_shard_letters"`.
- `"cross_shard_letters"`: array of family names `F` whose `"spaces"` list
  contains 2 or more distinct keyspaces, in declaration order. A family
  with empty `reads` and `writes` touches 0 spaces and is not a cross-shard
  letter.
- `"components"`: array of connected components `[F1, ...]` of the
  undirected graph whose vertices are the footprint families and whose
  edges are the non-self `ind` rows with verdict `"dep"` or `"ind-if"`
  (self rows and `"ind"` rows add no edge). Components appear in the order
  of their first member family, and members within a component appear in
  declaration order. A family with empty `reads` and `writes` forms a
  singleton component `[F]`.

## laws

Fixed array of 9 static kit-level laws `L1` to `L9` (Q-S11-12 (b),
Q-S11-17 (a)). Every report emits the same 9 rows in order. Each element is
`{"id": ID, "status": "discharged", "mechanism": M, "evidence": [E]}`:

| id | status | mechanism | evidence |
|---|---|---|---|
| `L1` | `discharged` | `kernel` | `bagFold`, `agg`, `aggOp` |
| `L2` | `discharged` | `prelude` | `unionUnitL`, `unionUnitR`, `unionAssoc`, `unionComm`, `unionIdem`, `Mempool` |
| `L3` | `discharged` | `checker` | `step`, `ind` |
| `L4` | `discharged` | `prelude` | `evalAppend` |
| `L5` | `discharged` | `checker` | `authTxEq` |
| `L6` | `discharged` | `prelude` | `nerodeRight` |
| `L7` | `discharged` | `prelude` | `Valid`, `compose` |
| `L8` | `discharged` | `prelude` | `deltaSelf`, `balancedAdd`, `balancedNeg` |
| `L9` | `discharged` | `construction` | `chainEval` |

## assumptions

Array of 3 per-program assumption rows in fixed order `O1`, `O2`, `O3`
(Q-S11-12 (b), Q-S11-18 (a)). Each element is
`{"id": ID, "status": S, "used": U, "symbols": [N]}`:

- `"O1"` (root injectivity, domain axiom `rootInj`): `"status"` is
  `"assumed"` when the front splices `rootInj` as a domain `OP_AXIOM`,
  otherwise `"not-used"`. `"used"` is `true` when any program definition
  reaches `rootInj` (`core_reach`), otherwise `false`. `"symbols"` lists
  the reached symbols from `["rootInj"]` in definition order.
- `"O2"` (signature aggregation, domain definition `agg`): `"status"` is
  `"open"` when the front splices domain definition `agg`, otherwise
  `"not-used"`. `"used"` is `true` when any program definition reaches
  `agg`, otherwise `false`. `"symbols"` is always `[]`.
- `"O3"` (hash axioms `nodeDigestInj`, `storeLeafInj`, `nodeNotEmpty`,
  `polLeafInj`): `"status"` is `"assumed"` when the front splices any of
  those domain `OP_AXIOM` rows, otherwise `"not-used"`. `"used"` is `true`
  when any program definition reaches any of them, otherwise `false`.
  `"symbols"` lists the reached symbols in definition order.

## Exit status

- `0`: `PROG` passed checking and the report line was written to stdout.
- `1`: `PROG` was refused during parsing or type-checking. `langc` prints
  the diagnostic to stderr and writes 0 bytes to stdout (Q-S11-8 (a)).
- `2`: usage error (missing `PROG` or extra arguments), unreadable input
  file (`IO`), arena out-of-memory during formatting, or stdout write
  error. Usage and unreadable-file errors print the diagnostic to stderr
  and write 0 bytes to stdout.

## Golden example

Live output of `build/langc --kit report examples/demo/e1.lang` (2762
bytes, identical to `test/report/e1.json`, Q-S11-27 (a)). This is the only
`json` fenced code block in this file.

```json
{"version":1,"file":"examples/demo/e1.lang","keyspaces":[{"name":"Utxo","arity":1}],"footprints":[{"family":"Mint","reads":[{"space":"Utxo","args":["b.mkey"]}],"writes":[{"space":"Utxo","args":["b.mkey"]}]},{"family":"Spend","reads":[{"space":"Utxo","args":["b.src"]},{"space":"Utxo","args":["b.dst"]}],"writes":[{"space":"Utxo","args":["b.src"]},{"space":"Utxo","args":["b.dst"]}]}],"ind":[{"a":"Mint","b":"Mint","verdict":"ind-if","dep_space":null,"clauses":[{"lits":[{"left":{"kind":"field","side":"a","name":"mkey"},"right":{"kind":"field","side":"b","name":"mkey"}}]}]},{"a":"Mint","b":"Spend","verdict":"ind-if","dep_space":null,"clauses":[{"lits":[{"left":{"kind":"field","side":"a","name":"mkey"},"right":{"kind":"field","side":"b","name":"src"}}]},{"lits":[{"left":{"kind":"field","side":"a","name":"mkey"},"right":{"kind":"field","side":"b","name":"dst"}}]}]},{"a":"Spend","b":"Spend","verdict":"ind-if","dep_space":null,"clauses":[{"lits":[{"left":{"kind":"field","side":"a","name":"src"},"right":{"kind":"field","side":"b","name":"src"}}]},{"lits":[{"left":{"kind":"field","side":"a","name":"src"},"right":{"kind":"field","side":"b","name":"dst"}}]},{"lits":[{"left":{"kind":"field","side":"a","name":"dst"},"right":{"kind":"field","side":"b","name":"src"}}]},{"lits":[{"left":{"kind":"field","side":"a","name":"dst"},"right":{"kind":"field","side":"b","name":"dst"}}]}]}],"d_surface":[{"a":"Mint","b":"Mint","kind":"conditional"},{"a":"Mint","b":"Spend","kind":"conditional"},{"a":"Spend","b":"Spend","kind":"conditional"}],"shards":{"touched":[{"family":"Mint","spaces":["Utxo"]},{"family":"Spend","spaces":["Utxo"]}],"cross_shard_letter_count":0,"cross_shard_letters":[],"components":[["Mint","Spend"]]},"laws":[{"id":"L1","status":"discharged","mechanism":"kernel","evidence":["bagFold","agg","aggOp"]},{"id":"L2","status":"discharged","mechanism":"prelude","evidence":["unionUnitL","unionUnitR","unionAssoc","unionComm","unionIdem","Mempool"]},{"id":"L3","status":"discharged","mechanism":"checker","evidence":["step","ind"]},{"id":"L4","status":"discharged","mechanism":"prelude","evidence":["evalAppend"]},{"id":"L5","status":"discharged","mechanism":"checker","evidence":["authTxEq"]},{"id":"L6","status":"discharged","mechanism":"prelude","evidence":["nerodeRight"]},{"id":"L7","status":"discharged","mechanism":"prelude","evidence":["Valid","compose"]},{"id":"L8","status":"discharged","mechanism":"prelude","evidence":["deltaSelf","balancedAdd","balancedNeg"]},{"id":"L9","status":"discharged","mechanism":"construction","evidence":["chainEval"]}],"assumptions":[{"id":"O1","status":"not-used","used":false,"symbols":[]},{"id":"O2","status":"not-used","used":false,"symbols":[]},{"id":"O3","status":"not-used","used":false,"symbols":[]}]}
```

## Gate rows

- `build/reporttool` (`test/reporttool.c`, Q-S11-11 (a)): unit and
  regression checks for `src/front/json.c` string escaping, `ind`,
  `d_surface`, `shards`, `laws`, `assumptions`, and `--ind-render`,
  `--axioms-render`, and `--shards-check` validators. Gate line:
  `report regressions: passed`.
- `test/gate.sh` (`report rows: N checked`):
  - Footprint cross-check (u2): `examples/ind-*.lang` and `test/ind/*.lang`
    via `reporttool --ind-render` compared with `test/ind/expect.txt`;
    `test/check/step-reads-witness.lang` refusal (`REFUSE_WITNESS_READ`,
    exit 1, 0 stdout bytes); usage errors (no `PROG` and extra argument,
    exit 2, 0 stdout bytes).
  - Law and assumption cross-check (u3): all 85 passing `examples/*.lang`
    and 5 valid demos (`e1`, `e2`, `e3`, `e4`, `e6`) via
    `reporttool --axioms-render` compared with `langc check --json`; 10 law
    files pass; 8 exact assumption rows (`agg`, `agg-bag`, `qc`, `step-qc`,
    `valid`, `compose-steps`, `demo/e4`, `incl-sound`).
  - Shard check and full `ind` cross-check (u4 and u5, Q-S11-25 (a)): all
    85 passing examples and 5 valid demos pass `reporttool --shards-check`
    and `reporttool --ind-render` equals live `langc ind` byte for byte; 4
    exact `"shards"` rows (`ind-spaces`, `ind-acct`, `demo/e1`, `agg`;
    323 report rows checked as of S18/S19, up from 310 at S11).
  - Curated golden files (`test/report/list.txt` and `test/report/*.json`,
    Q-S11-26 (a)): exact `cmp` against live `langc report`, with list line
    count equal to `.json` file count (no orphan golden).
  - Doc golden (`docs/REPORT-JSON.md`, Q-S11-27 (a)): single `json` fenced
    block has 1 line and equals `test/report/e1.json` and live
    `langc --kit report examples/demo/e1.lang`.
  - Refusal and IO checks (u5): `examples/demo/e5.lang` exits 1 with
    `langc: REFUSE_BAG_NONCOMM: ` on stderr and 0 stdout bytes;
    `test/report/nosuch.lang` exits 2 with 0 stdout bytes.

## Mutants (S11)

S11 uses per-unit mutant rows across u2 to u5 (Q-S11-7 (a)): u2 to u4 cover
`M1` to `M9` in `src/front/json.c`, and u5 defines `M10` and `M11`:

| Mutant | Site | Change | Intended killers |
|---|---|---|---|
| `M10a` | `src/front/json.c:551` | `"version":1` changed to `"version":2` | `test/report/*.json` goldens, doc golden row, `reporttool` |
| `M10b` | `src/front/json.c:559` | Top-level key `"d_surface"` renamed `"dsurface"` | `test/report/*.json` goldens, doc golden row, `reporttool` |
| `M11a` | `src/main.c:728` (S11: 546) | `CMD_REPORT` refusal returns exit `0` instead of `1` | `demo/e5` and `step-reads-witness` refusal rows |
| `M11b` | `src/main.c:728` (S11: 546) | `CMD_REPORT` refusal writes `{}` to stdout before exit `1` | `demo/e5` and `step-reads-witness` empty-stdout rows |
