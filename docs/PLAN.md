# quotient-lang plan

quotient-lang is a Cubical TT language for one job: the core logic of a
quotient blockchain. A transaction body declares the keys that it reads and
the keys that it writes. The checker proves that the step of the body keeps
to that footprint. From that proof it derives that two independent
transactions commute. So the language identifies histories that differ only
in the order of independent transactions, by construction. The mempool is a
finite set, merged by union. The ledger is the quotient of the history that
no later observer can tell apart. No program can trap: an abort is the value
`nothing`.

The design is `design/DESIGN.md`: the request, verbatim, the S0 rulings,
verbatim, the rectification of the two designs (D1 and D2) with the USER
rulings, the D1 digest, the D2 text, verbatim, and the overlap facts. This
file gives the readings of that request, the route, the slices and the open
items. The USER ruled Q-R1 to Q-R8 before S0 (section 14). So sections 2 to
5 are RULED, not proposals.

Status: S19 CLOSED. S19 adds the MCP tool `circuit`, reduces the arena
use of `polNorm` (K10) and proves policy satisfaction from a verified
clause that holds (K9 (2), for `PolicyExpr` under O3). See `SPEC.md`,
`probe/CAPABILITY.md`, `docs/STATUS.md` and `docs/VALIDATION.md` for the
specification, host limits, status and checks.

S18 DONE (2026-12-10): policy normal forms (D1 sec 12, Q-R7
(a)). `domain/domain.lang` (566 lines) has the family `Policy (A : Type
0)`, the free bounded distributive lattice on `A`: 5 point
constructors, 8 path constructors and `polSquash` (Q-S18-6 (a)), with
`polIsSet`, `polFold`, `polMap`, `polSat` and 8 derived laws. The
policy prelude of `src/front/front.c` (4594 lines) is over the slot
`Owner` (Q-S18-2 (a)). `polNorm` gives the normal form: a sorted
antichain of sorted clauses (Q-S18-3 (a)). `polAddr` is the Merkle root
of the normal form on a right spine. `polClauseProof` and
`polClauseVerify` show one clause, and the law `polClauseSound` holds
under O3 with the new kernel assumption row `polLeafInj` (Q-S18-4 (a)).
No refusal code is new (Q-S18-5 (a)). The gate checks 85 examples, 281
check refusals and 266 evals. Mutants: 26 of 26 KILLED. `AGENTS.md` and
`README.md` are updated to S18.
S17 DONE (2026-12-10): T2 (Q-R8 (a)), the ZK circuit IR ported
from zkml-lang. `langc circuit` (`src/circuit.c`, 2814 lines) emits the
step-relation words stream (BN254 faithful u64 and BabyBear
`noOverflow`). `--witness FILE` writes the witness block and `--compose
DEF` writes the aggregation record (first word `4`, assumption
`rootInj`, no in-circuit verifier: open item K8). Three printers emit
circuits from the words stream: `halo2print` (`src/halo2.c`, 983 lines),
`plonky3print` (`src/plonky3.c`, 898 lines) and `llzkprint`
(`src/llzk.c`, 423 lines), with `src/fr.c` (289 lines) for the field
words (Q-S17-1 (c)). The gate checks 7 circuit goldens, 12 circuit
refusals, 10 halo2 refusals, 10 plonky3 refusals, 17 llzk refusals and
77 fr vectors. The offline `make halo2-check` (4 accepted, 8 rejected)
and `make plonky3-check` (2 accepted, 4 rejected, 0 warnings) are not in
`make check` (Q-S17-38 (a)). Mutants: 8 of 8 KILLED. `AGENTS.md` (208
lines) and `README.md` (110 lines) are updated to S17.
S16 DONE (2026-12-08): A6. `docs/TOKEN-BASELINE.md` (163 lines)
compares the 5 graded examples G1 to G5 in quotient-lang
(`examples/skill/`), Python (`test/baseline/g1-transfer.py` to
`g5-rollup.py`, stdlib only) and Rust (`test/baseline/rust/` crate
`quotient-baseline` with bins `g1` to `g5`, `Cargo.lock` 1 package,
`.gitignore` entry `test/baseline/rust/target/`). Each Python and Rust
copy does the task only without law code and prints the 3 `langc eval`
lines of its G byte for byte (`make baseline`: `token outputs: 10 of
10`, no key, not in `make check`). `build/tokcount` (`test/tokcount.c`,
386 lines, with `node/sha256.c`) computes the offline estimate
`ceil(bytes / 4)` for the 15 counted files (ratios 0.89 Python and 1.43
Rust over quotient-lang) and gives the `make tokens` Anthropic API route
(not run, not in `make check`). The gate checks 15 of 15 token report
hashes and `token estimate: passed`, and `test/review.sh` (120 lines)
checks the `make tokens` error guards (`review regressions: passed`).
`AGENTS.md` (193 lines) and `README.md` (100 lines) are updated to S16
with their byte-equal when-to-use tables unchanged.
S15 DONE (2026-12-07): A3 and A5.
`skills/quotient-lang/SKILL.md` (497 lines, 16775 bytes) holds front
matter, Routing rule, The loop, Verbs and 5 graded examples G1 to G5
(`examples/skill/g1-transfer.lang` to `g5-rollup.lang` plus `kit.txt`;
g1 and g4 guest, g2, g3 and g5 kit; 3 `langc eval` rows each plus the G4
repair pair on `examples/demo/e5.lang` exiting 1 with
`REFUSE_BAG_NONCOMM`). `build/skilltool` (`test/skilltool.c`) verifies
each program block, each command row and the row count per example.
The gate checks 5 programs, 5 quotes and 21 outputs. It checks three
negative fixtures in `test/skill/` and generates a fourth case with a
misspelled command name. `AGENTS.md` (176 lines, 7
sections in the permit/cairn shape) and `README.md` (85 lines) are in
their S15 form with a byte-equal 3-column when-to-use table (5 yes rows
G1 to G5, 4 no rows).
S14 DONE (2026-12-07): A4. `langc [--kit] mcp` runs a stdio
JSON-RPC 2.0 MCP server in C99 (`src/mcp.c`, `src/mcp.h`,
`src/jsonin.c`, `src/jsonin.h`, `src/jsonout.c`, `src/jsonout.h`,
`src/main.c`) on stdin and stdout with protocol `2025-11-25`, a 1 MiB
line cap, methods `initialize`, `ping`, `tools/list` and `tools/call`,
and tools `check`, `fmt` and `report` taking `path` (each call uses a
fresh 1 GiB arena and matches CLI stdout byte for byte), with its
specification in `docs/MCP.md` and a pointer in `docs/host/README.md`.
`test/mcp/` holds 6 golden rows (`check`, `errors`, `fmt`, `kit-check`,
`lifecycle`, `report`), `build/mcptool` runs them, and the gate mcp
block checks 6 mcp rows, 3 of 3 negatives, 3 of 3 tools, 1 of 1 long
line and 3 of 3 CLI byte-equality rows (commit 4e6ebe2 adds 2 of 2
mcp stdio rows for closed stdout and 1 MiB CRLF; S15 u1 re-gate EXIT 0,
PEAK_KB 977664, 10 of 10 mutants KILLED).
S13 DONE (2026-12-06): A2. `langc [--kit] check [--json] PROG`
(and `PROG --json`) prints one compact v1 JSON line to stdout from
`src/front/json.c` and `src/front/json.h` on exit 0 (accepted) or 1
(refused) with empty stderr, and writes text diagnostics to stderr on
exit 2 (`USAGE`, `IO`, `IO_SIZE`, `OOM` or write error), with its schema
in `docs/CHECK-JSON.md`. Each result gives `version`, `ok`,
`diagnostics` (`code`, `message`, `span`, ASD-STE100 `hint` for all 27
`REFUSE_*` codes, and deterministic `fix` edits), `progress` (`parsed`,
`typed`, `laws_discharged`, `laws_total`), `axioms` (O3 before O1) and
`assumptions` (O1 to O3 via `assumptions_json`). `test/json/` holds 34
golden rows and 31 `.fix` edits, `build/fronttool` adds `fix` mode and C
unit tests, and `build/reporttool` cross-checks `langc report` against
`langc check --json` across all 81 examples and 5 valid demos. The gate
json block checks 34 json rows, 27 of 27 refusal codes, 31 fixes, 9
usage/io rows and the `docs/CHECK-JSON.md` golden fence.
S12 DONE (2026-12-05): A1. `langc [--kit] fmt PROG [--check]`
prints checked programs to stdout from `src/front/fmt.c` and
`src/front/fmt.h` (exit 0 when written or canonical under `--check`, 1
when non-canonical under `--check` with no output, 2 on refusal). Full
unshadowed global applications print as `c ++ d`, `[t]`, `[[t]]` and `a
<| t`, steps print in the read, decide, write layout, and comments stay
at column 0 above their decl. `test/fmt/` holds 12 golden pairs,
`refused.txt` and `.bad` fixtures, and `build/fmttool` runs 13 checks.
The gate fmt block checks 86 examples and demos, 218 evals, 12 goldens
and 9 refusals.
S11 DONE (2026-12-03): T3. `langc [--kit] report PROG` prints a
compact single-line JSON law report from `src/front/json.c` and
`src/front/json.h`, with its schema in `docs/REPORT-JSON.md`. Each
report gives `keyspaces`, `footprints`, `ind`, `d_surface` (X21), static
`laws` (L1 to L9), per-program `assumptions` (O1 to O3 via `core_reach`)
and `shards` (X20: `touched`, `cross_shard_letter_count`,
`cross_shard_letters` and `D`-graph `components`). `test/report/` holds
9 golden JSON files, and `build/reporttool` checks JSON escaping, pair
rows, laws, assumptions, shards, `--ind-render` and `--axioms-render`.
The gate checks all 81 examples, 5 valid demo modules, the 9 goldens,
the `docs/REPORT-JSON.md` example and the refusal and usage exit codes
(`report rows: 310 checked`).
S10b DONE (2026-12-02): T1 part 3. `quotientd` (`node/`) has its
own C99 BLS12-381 minimal-pubkey-size PoP verifier (`node/bls12381.c`,
`node/bls12381.h`: 32-bit Fp limbs, Fp2/Fp6/Fp12 tower, G1 and G2,
optimal ate pairing, RFC 9380 SSWU hash-to-curve on `node/sha256.c`,
KeyValidate, CoreVerify and Verify). A family whose module exports
`keyOk_<Family>` requires `pk:` and `sig:` tokens on each trace line. A
failed signature check gives `- rejected badSig` (N6), and a failed
`keyOk_<Family>` check gives `- rejected badKey`, across `run`, `ind`,
`merge` and `query`. `build/blstool` checks the field, curve, pairing,
RFC 9380 hash-to-curve and `ethereum/bls12-381-tests` v0.1.2 vectors
(`test/node/bls12381-eth-v0.1.2.txt`), and the gate checks the signed
trace cases while keeping demo E1 to E6 green.
S10 DONE (2026-11-30): T1 part 2. The C node `quotientd`
(`node/`) has its own C99 Wasm engine and SHA-256, and it reads the
section `quotient.footprint` of a module. Its verbs are `run`, `ind`,
`merge` (the mempool) and `query` (the query answers). Bytes that the
node cannot decode and a bad witness are the values
`rejected malformed` and `rejected badWitness` (N6). The gate runs
the demo E1 to E6 (`examples/demo`). BLS12-381 and `rejected badSig`
are S10b. The engine tracks guest stores, so every u64 value can be
written to state, including the memory initialization word. The reader
rejects integer encodings whose terminal bits exceed their declared
width. The gate covers both cases.
S9 DONE (2026-11-12): T1 part 1. `langc eval` has a step form.
Each step body family lowers to one Wasm export `step_<Family>` with a
static buffer at address 0 of memory 0; a module with a step exports
`memory`. A module of a program with footprint families has the custom
section `quotient.footprint`, and the verb `langc footprint` prints it.
The gate runs each step export on the grid cases and on a pair row, and
compares each result with `langc eval`. `test/notraptool.c` checks the
footprint section, the import section and the memory count.
S8 DONE (2026-11-10): `FinMap`, `canon`, `root`, the inclusion
proof, `UTxO`, `Valid`, `compose`, O1, O3 and L7. S7 (2026-11-07) gave
`Ledger` (the Nerode set quotient at a
start state), `apply`, `query`, `[[ ]]N`, `<=` (`prefix`), `Compatible`,
the Foata decider (`bodyEq`, `foata`, `foataEq`, `traceLe`,
`compatible`; its soundness proof is OPEN) and L6. S6 (2026-11-06) gave
`Trace` over `Body`, the generated `ind`,
`commute` and `D`, `[[ ]]` (`traceEval`), `Blockchain`, the sugar `<|`,
`++`, `[t]` and `[[t]]`, REFUSE_EQ_UNDECIDABLE, L4 and L9. S5
(2026-11-04) gave footprint families, key spaces, `step`, the `ind`
verb, the REFUSE_FOOTPRINT codes and L3. S4 (2026-11-03) gave the
slots `Body`, `Witness`, `Digest`
and `Sig`, the auth, agg and QC preludes (section 4),
REFUSE_WITNESS_READ, REFUSE_BAG_NONCOMM at `Bag Sig` (section 7) and
L5 (section 6). S3 (2026-11-03) gave `Pfin`, `in`, `union`, the slot
`Key`, `Footprint = Pfin Key`, REFUSE_BAG_NONCOMM at `Pfin` and L2. S2
(2026-11-02) gave `Amount`, `Bag`, `Value`, `Balance`, `[[ ]]v`,
`Delta`, `neg`, `Balanced`, REFUSE_OVERFLOW and REFUSE_BAG_NONCOMM at
`Bag`, with L1 and L8, on the S1 kernel (section 8.1).
Next: None. S19 closes the plan. See `SPEC.md` section 9 and
`docs/STATUS.md` for open items.

## 1. Rulings

| Date | Ruling | Source |
|---|---|---|
| 2026-11-02 | Targets: "Wasm STF + C node (Recommended)" (T1), "ZK circuit IR (rollup)" (T2), "JSON law report" (T3). Not chosen: "EVM bytecode". | DESIGN.md 2 |
| 2026-11-02 | Crypto: "Abstract + v1 binds (Recommended)". The language has one opaque `Digest` and one commutative `Sig`, with their laws. Binding stays a named assumption (O1). v1 binds SHA-256 and BLS12-381 in the C node only. | DESIGN.md 2 |
| 2026-11-02 | Grok design: "I will paste it". The USER pasted D2 (DESIGN.md 5). R2 is built from D1 and D2 at once (DESIGN.md 3). | DESIGN.md 2, 5 |
| 2026-11-02 | Name: "quotient-lang (Recommended)". Private repo MavenRain/quotient-lang, seeded from lang-template. | DESIGN.md 2 |
| 2026-11-02 | Host: TinyCC. All of `langc` is C99 that TinyCC builds, `langc mcp` too. The T1 node is C99 that TinyCC builds. From the request, not asked. | DESIGN.md 1 |
| 2026-11-02 | Q-R1 R1 reading: (a) accept. One cell monad and its dual; the HITs are R2 base types at fixed instances (section 3). | USER, pre-S0 |
| 2026-11-02 | Q-R2 Rectification verdicts X1 to X21: (a) accept as written (section 4). | USER, pre-S0 |
| 2026-11-02 | Q-R3 Numbers: (a) bounded u64 amounts; arithmetic is typed as `Maybe`; overflow is the abort value, never a trap (section 2). | USER, pre-S0 |
| 2026-11-02 | Q-R4 Canonical append: (a) `c ++ [t]` only; `langc fmt` rewrites any append sugar (A1). | USER, pre-S0 |
| 2026-11-02 | Q-R5 Footprint form: (a) static key patterns per body type, so `Ind` is decidable at compile time (section 5). | USER, pre-S0 |
| 2026-11-02 | Q-R6 QC (X15): (a) in v1, as a type with `Pfin Node`. | USER, pre-S0 |
| 2026-11-02 | Q-R7 Policy normal forms (D1 sec 12): (a) a later slice. | USER, pre-S0 |
| 2026-11-02 | Q-R8 Seed kit: (a) tcc-wasm (Wasm STF, C node, `langc mcp`); the ZK circuit IR is a later slice that ports the zkml-lang Circuit IR. | USER, pre-S0 |

The USER words for Q-R1 to Q-R8 (2026-11-02, verbatim): "Take the
recommendation for Q-R1 through Q-R8, and give next session prompt".

## 2. The reading of R0: no trap (RULED)

R0: no program that compiles can reach a run-time error, on any target.

The reading is the permit-lang and relay-lang reading: each operation is
total on its declared type, and each run of each target gives a value of
the result type. An abort is a value, never a trap. The step type is
`Eff = State -> Maybe State` (D1 sec 7, X5), and `nothing` is the abort.

| Rule | Statement | Where |
|---|---|---|
| N1 | Each operation is total on its declared type. An operation that can fail returns `Maybe`; `nothing` is the abort. | kernel, `REFUSE_PARTIAL` |
| N2 | Amounts are u64 (Q-R3 (a)). `add`, `sub` and `mul` on `Amount` return `Maybe Amount`. Overflow and underflow give `nothing`. `Delta` subtraction is total: it has no underflow (X13). | S2 |
| N3 | A step aborts only from the values that it read (the frame law, section 5). An aborted step leaves the state as it was: `step b s = nothing` and the run keeps `s`. | S5 |
| N4 | Recursion is structural only: the eliminators of the base types. There is no general fixpoint. | kernel, `REFUSE_PARTIAL` |
| N5 | The Wasm writer emits no `unreachable` and no trap form, and uses static memory only. `test/notraptool.c` checks each built module (relay-lang 5c386bb, permit-lang S3). | S1, S9 DONE |
| N6 | The C node never gives an error to a program. Bytes that it cannot decode, a bad witness and a bad signature are values: `rejected malformed`, `rejected badWitness`, `rejected badSig`. | S10 DONE (malformed, badWitness), S10b DONE (badSig) |
| N7 | No equality test on `Eff` or on `Blockchain`. Equality of two effects over an infinite `State` is not decidable (X6). The checker refuses the test. S6 DONE: a two-argument test on `Eff` or on `Blockchain` gives `REFUSE_EQ_UNDECIDABLE`, also through an alias (Q-S6-6 (a)); eq-eff.lang, eq-eff-alias.lang, eq-chain.lang. | S6 |

Refusals at run time are values. Refusals at check time are `REFUSE_*`
codes (section 7).

## 3. The reading of R1: one cell monad and its dual (RULED, Q-R1 (a))

R1: the only type constructors and higher-kinded types are cell monads and
their duals, as Cubical TT realizes them.

- The cell monad is `Maybe` (partiality). The step type
  `Eff = State -> Maybe State` is the Kleisli form of `Maybe` on `State`.
  `Eff` is a monoid: `(f ; g) s = f s >>= g`, unit `just` (D1 sec 7, X5).
- Its dual is the ledger residual `Ledger -> (Trace -> Query -> Answer)`
  (D1 sec 9, X8): a behaviour that answers each query after each further
  history. It is a cofree-comonad behaviour (the Nerode quotient). A node
  holds a `Ledger`, and `query` reads the residual.
- The HITs of the designs enter as R2 BASE types at fixed instances:
  `Value = Bag Asset`, `Sigs = Bag Sig`, `Mempool = Pfin AuthTx`,
  `Footprint = Pfin Key`, `Signers = Pfin Node`, `History = Trace Body`,
  `Net = Delta Value`, `UTxO = FinMap OutRef Output`,
  `Store = FinMap Key Val`, and the truncations `Authorized b`, `QC b`,
  `Valid r r'` and `t <= u`. A program cannot apply `Bag`, `Pfin`,
  `Trace`, `Delta`, `FinMap` or a truncation to a new type.
- The kernel `REFUSE_CELL` refuses any other type constructor in a program.

## 4. The base signature (R2, RULED: Q-R2 (a))

Source: `design/DESIGN.md` section 3 (the rectification). Each admitted name
cites D1 (the digest, DESIGN.md 4) or D2 (the text, DESIGN.md 5), or both.
KEEP: both designs agree, or the name is D1 only and inside R0 and R1.
CORRECT: one design fixes the other; the fixed form wins. DROP: the name
conflicts with R0 or R1, or has no definition. A DROP row is a refused
name: a program that uses it gets a refusal (section 7).

| # | Admitted name(s) | D1 | D2 | Verdict | Slice |
|---|---|---|---|---|---|
| X1 | `Body`, `Witness`, `Authorized b`, `AuthTx` | sec 4 | Semantic domain (Tx) | CORRECT: D2 Tx is `Body` with a truncated witness; txid and effect read `Body` only. S4 DONE: the slots `Body` and `Witness`, `witnessOk`, `Authorized b` and `AuthTx` (auth prelude, Q-S4-1 (a)); `txid : Body -> Digest` (Q-S4-2 (a)) | S4 |
| X2 | `Ind a b` (Bernstein) | sec 7 | Semantic domain (t1 perp t2) | CORRECT: shared reads are allowed; D2 "etc." is not a definition | S5 |
| X3 | `Trace` (`eps`, `<|`, `swap` on `Ind`, trunc) | sec 8 | CTT realisation (generators) | KEEP: the only generator is commutation. S6 DONE: front.c generates `Trace` over `Body` with `traceEps`, `traceCons`, `traceSwap` on a pair with `ind a b` = `flagYes`, `traceSquash` and `traceFold`; `ind : Body -> Body -> Flag` comes from the Ind matrix (Q-S6-10 (a), Q-S6-11 (a)); `commute` for each pair of `Body` constructors gives the kernel path from `effSeq (step a) (step b)` to `effSeq (step b) (step a)` (Q-S6-3 (b), Q-S6-8 (a)); examples/trace.lang, examples/commute.lang | S6 |
| X4 | (absorption path) | sec 6 note | CTT realisation ("absorption of invalid or no-op transactions") | DROP, refused: "invalid" depends on the state, so it is no path on histories; replay counts. S6 DONE: `REFUSE_NOT_IN_DESIGN` (the S1 code; design-x4.lang) | S6 |
| X5 | `eval` = `[[ ]] : Trace -> Eff`, `Eff`, `;`, `just` | secs 7, 8 | Semantic domain (eval); Operations (eval factors) | KEEP: `nothing` is the abort value. S6 DONE: `traceEval` is `traceFold` into `Eff` (unit `just`, op `effSeq`, the swap case `commute`), after the set lemmas for `Eff` and `Trace` (Q-S6-26 (a), Q-S6-28 (a)); examples/eval.lang | S5, S6 |
| X6 | `Blockchain = Im [[ ]]` | secs 9, 13 | Semantic domain (List Tx / ~) | CORRECT: `List Tx / ~` = `Im eval`, built by image factorization with no decision procedure; a function out of `Blockchain` factors through `eval`. S6 DONE: `Blockchain` is the Sigma of `f : Eff` and the truncated fiber of `traceEval` over `f`, with `chainOf`, `chainEval` (the first projection) and `chainAppend` (Q-S6-4 (a)); examples/chain.lang | S6 |
| X7 | `++`, `[t]` (monoid on `Trace` and `Blockchain`) | sec 8 | Operations | KEEP: one spelling for append, `c ++ [t]` (Q-R4 (a)). S6 DONE: `traceAppend`, `traceOne` and the parser sugar: `a <| t` is `traceCons`, `c ++ d` is the append of the type of `c`, `[t]` is `traceOne` and `[[t]]` is `traceEval` (Q-S6-5 (a), Q-S6-9 (a)); examples/sugar.lang, 10 parse refusals. S12 DONE: `langc fmt` prints `traceAppend c d` and the Blockchain append as `c ++ d`, `traceOne t` as `[t]`, `traceEval t` as `[[t]]` and `traceCons a t` as `a <| t`, for full applications of the unshadowed global names only (Q-S12-3 (a)) | S6, S12 |
| X8 | `Ledger = Trace / ~N`, `apply`, `query`, `[[ ]]N` | sec 9 | (none) | KEEP: node state; a right congruence is enough. S7 DONE: `~N` is evaluation at a start state: `nerode s0 t u` is a path in `Maybe State` from `traceEval t s0` to `traceEval u s0` (Q-S7-1 (a)). front.c generates `Ledger s0` as a set quotient HIT with `ledgerIn`, `ledgerGlue` on a `nerode` path, `ledgerSquash` and `ledgerFold` into a set (Q-S7-2 (a)). `apply s0 l b` adds `b` at the end of each trace (the glue case uses `nerodeRight`); `ledgerEval` runs a ledger at `s0`; `query` reads a value of a set `A` from the result state through `State -> A` and gives `Maybe A` (Q-S7-3 (a)); the sugar `[[l]]N s` is `ledgerEval s l` (Q-S7-5 (a), Q-S7-9 (a)); examples/ledger.lang, ledger-glue-type.lang, ledger-fold-noglue.lang, sugar-bracket-n.lang | S7 |
| X9 | `<=` (prefix), `Compatible` | sec 10 | Consensus ("agreement = path equality") | CORRECT: agreement is `Compatible` (a common extension); decidable on `Trace` through the Foata normal form. S7 DONE: the kernel defs `prefix` and `Compatible` (Q-S7-4 (a)), the sugar `t <= u` for `prefix t u` (Q-S7-6 (a)), and `traceAppendEps`, `prefixRefl` and `compatibleOfPrefix` (Q-S7-10 (a)). front.c generates the decider on `List Body`: `bodyEq` and `bodyEqSound` on the key-eq prelude, only when each field of each footprint family is a key argument form (Q-S7-7 (a), Q-S7-11 (a), Q-S7-12 (a)); `foataPeel`, `foata` and `foataEq`, with each Foata step compared as a bag (Q-S7-13 (a)); `traceResidual`, `traceLe` and `compatible` (Q-S7-14 (a)). The decider runs in eval and Wasm; its soundness proof is OPEN for a later slice (Q-S7-4 (a)); examples/prefix.lang, examples/body-eq.lang, examples/foata.lang, prefix-wrong-k.lang, body-eq-seal.lang, sugar-le-chain.lang | S7 |
| X10 | (`GenConsensus`, `CanonicalChain`, run colimit) | sec 10 | Consensus (CanonicalChain) | DROP, refused: no finite value; `Forks` and `~cons` have no definition. SPEC text only. S6 DONE: `REFUSE_NOT_IN_DESIGN` (the S1 code; canonical-chain.lang) | S6 |
| X11 | `Bag A` (comm, trunc), `Value = Bag Asset`, `Balance`, `[[ ]]v` | sec 2 | Consensus (List Output / perm) | KEEP: the free commutative monoid | S2 |
| X12 | `UTxO = FinMap OutRef Output` | secs 2, 12 | Consensus (List Output / perm) | CORRECT: outputs have unique refs, so a finite map, not a bag. S8 DONE: the front end splices the UTxO prelude after the program defs of `OutRef` and `Output` (Q-S8-6 (a)); the SIG_PROGRAM rows `outRefEq` and `outRefLe` (Q-S8-5 (a), Q-S8-6 (a)) and the lemma rows `outRefEqSound`, `outRefEqRefl`, `outRefLeFlip` and `outRefLeTrans` (Q-S8-10 (a)); `utxoLeaf`, and `utxoSpend` through `canon` with no new HIT generator (Q-S8-11 (a)); examples/utxo.lang | S8 |
| X13 | `Delta M`, `neg`, `Balanced`, mint and burn policy | sec 3 | (none) | KEEP: subtraction is total | S2 |
| X14 | `agg : Bag Sig -> Sig` (commutative `Sig`) | sec 5 | (none) | KEEP: a non-commutative scheme is refused at `Bag Sig`. S4 DONE: the slot `Sig` and its six program names; the agg prelude gives `agg` (`bagFold`) and `aggOp`; no `sigComm`, or a wrong one, gives `REFUSE_BAG_NONCOMM` (Q-S4-4 (a)) | S4 |
| X15 | `QC b` (signer set outside, signatures inside the truncation) | sec 4 | (none) | KEEP, v1 (Q-R6 (a)). S4 DONE: the QC prelude; the program bit `quorum : Pfin Node -> bit` is in the `Sigma`, outside the truncation (Q-S4-5 (a)) | S4 |
| X16 | `Pfin A`, `in`, `union`, `Mempool = Pfin AuthTx` | sec 6 | (none) | KEEP: gossip merge is union. S3 DONE: `Pfin A`, `in` and `union`. `Mempool` moves to S4, because it needs `AuthTx` (S4). S4 DONE: `Mempool = Pfin AuthTx` in the auth prelude | S3, S4 |
| X17 | `reads`, `writes : Body -> Pfin Key`; frame law gives commute | sec 7 | (none) | KEEP: the core checker feature (section 5) | S5 |
| X18 | `FinMap Key Val`, `canon`, `root`, inclusion proof, `Digest` | sec 12 | (none) | KEEP: binding is assumption O1; policy normal forms in S18 (Q-R7 (a)). S8 DONE: the Store `FinMap` prelude HIT with the path generators `fmOver` and `fmComm`, and the lookup (Q-S8-1 (a)); the bridge `storeState` with the SIG_PROGRAM row `valZero` (Q-S8-2 (a)); `canon` on the generated `keyLe` (Q-S8-5 (a)), with `canonIsSorted`; `root` is a Merkle fold on a right spine over `canon` (Q-S8-3 (b), Q-S8-7 (a)), with `storeLeaf`, `nodeDigest` and `storeRoot`; the inclusion verifier `inclVerify` and the lemma `inclSound` (Q-S8-8 (b)); `nat_le_open` in eval.c (Q-S8-9 (a)); examples/finmap.lang, keyorder.lang, merkle.lang, incl-sound.lang. S18 DONE: the `Policy` HIT (Q-S18-2 (a), Q-S18-6 (a)), `polNorm` and the `PolicyExpr` helpers (Q-S18-3 (a)), `polAddr`, `polClauseProof`, `polClauseVerify` and `polClauseSound` under O3 (Q-S18-4 (a)); examples/policy.lang, policy-norm.lang, policy-addr.lang | S8, S18 |
| X19 | `Valid r r'`, `compose` | sec 13 | (none) | KEEP: the T2 circuit emits `Valid`; `compose` uses L4 and O1 once. S8 DONE: the prelude defs `Valid r r'` (a `Trunc1` over two stores `s`, `s2` and a trace `t`, with `storeRoot s = r` and `storeRoot s2 = r'`) and `compose` (Q-S8-4 (a)); `langc check --json` of examples/valid.lang lists `rootInj` in `axioms`. S17 DONE: `langc circuit` emits step-relation circuits for `Valid` and the aggregation record for `compose` (Q-S17-2 (a), Q-S17-3 (a), Q-S17-31 (a), Q-S17-32 (a)); `halo2print`, `plonky3print` and `llzkprint` print the step circuits (Q-S17-1 (c)); `examples/compose-steps.lang` | S8, S17 |
| X20 | shards: `Trace (B1 + B2) ~ Trace B1 x Trace B2` | sec 11 | (none) | KEEP as a T3 report fact (cross-shard letter count), no type. S11 DONE: `langc report` emits `shards` with `touched`, `cross_shard_letter_count`, `cross_shard_letters` and the `D` graph `components` (Q-S11-5 (a), Q-S11-20 (a) to Q-S11-23 (a)) | S11 |
| X21 | `D = (Body x Body) minus Ind`, the MEV surface | sec 14 | Summary | KEEP: T3 lists the `D` pairs. S6 DONE: front.c generates `D : Body -> Body -> Flag`, the negation of `ind` (Q-S6-7 (a)); S11 DONE: `langc report` lists every non-`ind` pair in `d_surface` (`dep` as `always`, `ind-if` as `conditional`; Q-S11-2 (a), Q-S11-10 (a)) | S6, S11 |

Design parameters that the rows use, each a base sort with decidable
equality and no other operation unless a row gives one: `Asset`, `Owner`,
`Key`, `Val`, `Node`, `OutRef`, `Output`, `Query`, `Answer`, `Amount`
(u64, Q-R3 (a)). `State` is `Key -> Val` (D1 sec 7), held as
`FinMap Key Val`.

`Pfin A` (S3) is the `Bag` generator form with the idempotence cell
`pfinIdem` (the union of `s` with `s` is `s`, Q-S1-5 (a)). `union` is
its operation. `in` is a prelude fold out of `Pfin A` into the bit
`Sum Unit Unit` by `or`, with an equality from the program (Q-S3-1 (b),
Q-S3-3 (a)). `Key` (S3, Q-S3-2 (a)) is a program slot, as `Asset` is,
and it must be first-order data (`REFUSE_SIG`, section 7). After the
program definition of `Key`, the front end splices the key prelude
`Footprint = Pfin Key` (`key_after_key` in `front_load` and
`front_load_domain`, src/front/front.c). A program that uses
`Footprint` and does not define `Key` gets NAME_UNKNOWN
(footprint-no-key.lang). `reads`, `writes` and the key patterns stay at
S5. `Mempool = Pfin AuthTx` moves to S4 (X16).

S4 (Q-S4-1 to Q-S4-8 (a)) adds four program slots: `Body`, `Witness`,
`Digest` and `Sig`. `Node` was a slot before S4. The slots `Body`,
`Witness` and `Digest` must be first-order data (`REFUSE_SIG`, section
7). The `Body` slot must not mention `Witness`, `Authorized` or
`AuthTx` (`REFUSE_WITNESS_READ`, Q-S4-2 (a)). `Digest` is abstract, and
O3 stays a named assumption (Q-S4-3 (a)). The kernel fixes the type of
these program names, with one `SIG_PROGRAM` row each (Q-S4-6 (a)):
`witnessOk : Body -> Witness -> bit`, `txid : Body -> Digest`, the six
monoid names of `Sig` (`sigIsSet`, `sigOne`, `sigMul`, `sigAssoc`,
`sigComm`, `sigUnitL`), `nodeEq`, `quorum : Pfin Node -> bit` and
`signs`. Here `bit` is `Sum Unit Unit`. A wrong type gives
`REFUSE_SIG`, with two exceptions: a `txid` type that mentions
`Witness` or `AuthTx` gives `REFUSE_WITNESS_READ`, and a wrong `sigComm`
gives `REFUSE_BAG_NONCOMM` (section 7). The front end
(src/front/front.c) splices three preludes:

- auth (`auth_after_witness`): `Authorized b`, the truncation of the
  witnesses `w` with `witnessOk b w = btrue` (Q-S4-1 (a)), `AuthTx`,
  `Mempool = Pfin AuthTx` (X16) and the L5 lemma `authTxEq`: two
  `AuthTx` values with equal bodies are equal (Q-S4-7 (a)). Example:
  examples/authtx.lang.
- agg: `agg : Bag Sig -> Sig` by `bagFold`, and `aggOp` (Q-S4-4 (a)).
  A program with the slot `Sig` and no `sigComm` gets
  `REFUSE_BAG_NONCOMM`. Example: examples/agg.lang.
  The six monoid names admit any set with the required proofs, including
  quotient sets. examples/agg-bag.lang checks `Sig = Bag Unit`, the empty
  and singleton aggregation rules, and `aggOp`.

- QC (`qc_after_signs`, the source `qc_source`): in `QC b`, the signer
  set and the bit `quorum q` are outside the truncation, and the
  signatures are inside it (X15, Q-S4-5 (a)). The inner `Sigma` has the
  binder `h`. A program that uses `QC` and does not define the QC names
  gets NAME_UNKNOWN (qc-no-quorum.lang). Example: examples/qc.lang.

`Amount` (S2, Q-S2-2 (a)) is a nominal builtin type that a guest can
use. `amountAdd` and `amountSub` give `Maybe Amount`: `none` at
overflow and at underflow, never a trap. A numeral is an `Amount`
literal when the wanted type is `Amount`. `Maybe A` is `Option A`
(`domain/domain.lang`). An `amountAdd` or `amountSub` result where an
`Amount` is wanted gives REFUSE_OVERFLOW (section 7). `langc` does not
lower a Wasm entry with a `Maybe` result, so the Wasm entries of
`examples/amount.lang` give an `Amount` (`none` keeps the old value).

Value prelude (S2, Q-S2-3 (a), Q-S2-5 (a), Q-S2-6 (a)): after a
program defines the slot `Asset`, the front end puts kernel
declarations after it:

- `Value = Bag Asset`.
- `Balance = Asset -> Amount`, and `valueBal v a`, the code name of
  `[[ ]]v`: the count of `a` in `v`. The C builtin `valueCount` (eval
  only, as `len`) counts. It compares two assets with the conversion
  check of the evaluator. So the `Asset` slot must be first-order data
  (REFUSE_SIG, section 7).
- `balanceAdd`: `amountAdd` at each asset, so it gives `Maybe Amount`.
- The family `Delta`: the formal differences `deltaOf a b` of `Value`,
  the path `deltaEq` when `a + d = c + b`, and the squash
  `deltaSquash`. Then `deltaZero`; `deltaSub`, the code name of
  `a - b`; `neg`; `Balanced d`, a path from `d` to `deltaZero`.
- `deltaAdd`, the code name of `+` on `Delta`: a nested fold. Its path
  case uses `deltaExt`: two maps out of `Delta` into a set are equal
  when they agree at each `deltaOf a b`. The helpers are `valueSwap`,
  `deltaShift` and `deltaAddZero`.
- The L8 paths (section 6): `deltaSelf` (`a - a = 0`), `balancedNeg`
  and `balancedAdd`.

`Delta` is `Delta Value` only (the instance `Net` of section 3). A
program without an `Asset` slot gets no value prelude: `Value` is then
an unknown name (NAME_UNKNOWN, `test/check/value-no-asset.lang`).

The policy layer (S18, D1 sec 12, Q-S18-2 (a) to Q-S18-6 (a)):

- The family `Policy (A : Type 0)` in `domain/domain.lang`: `polAtom`,
  `polTop`, `polBot`, `polAnd`, `polOr`, the 8 paths `polAndAssoc`,
  `polAndComm`, `polAndTop`, `polOrAssoc`, `polOrComm`, `polOrBot`,
  `polAbsorbAnd` and `polDist`, and the squash `polSquash`. The 8
  derived laws are defs: `polAndTopR`, `polOrBotR`, `polOrTop`,
  `polAbsorbOr`, `polAndIdem`, `polOrIdem`, `polAndBot` and
  `polDistOr`. A fold or elim out of `Policy` without the path clauses
  is refused (REFUSE_BAG_NONCOMM, as for `Pfin` and `Trace`).
- The slot `Owner` must be first-order data (REFUSE_SIG). The program
  gives `ownerEq`, `ownerLe`, `ownerEqSound`, `ownerEqRefl`,
  `ownerLeFlip` and `ownerLeTrans`. For the address, the program also
  gives `polLeaf : Owner -> Digest`.
- `polNorm : Policy Owner -> List (List Owner)` is a `polFold` into
  the normal forms: a sorted antichain of sorted clauses (an
  irredundant DNF). Equal policies have the same normal form by
  construction. The `PolicyExpr` helpers give a first-order form of a
  policy for the Wasm target.
- `polAddr p` is `polRoot (polNorm p)`: a Merkle fold on a right spine
  over the clause digests (`polLeaf`, `clauseDigest`, `nodeDigest`).
- `polClauseProof c a` gives the digests of the clauses before `c` and
  the root of the clauses after it. `polClauseVerify` folds them to a
  root. `polClauseSound` (section 6, O3): if that root is `polAddr p`,
  then `c` is a clause of `polNorm p`.

Privacy cost (Q-S18-4 (a)). A flat reveal shows the full normal form:
each clause and each owner, for the spent clause and for all the
unspent clauses. The normal form can be exponential in the size of the
policy: a conjunction of `n` disjunctions of 2 owners has `2^n`
clauses. A clause proof shows less: the owners of the spent clause, the
position of that clause on the spine and thus a lower bound on the
clause count. It hides the owners of the unspent clauses. In
`examples/policy-addr.lang` the policy `(a or b) and (c or d)` has 4
clauses: the flat reveal shows 8 owner entries, and a clause proof
shows 2 owners and 1 digest.

## 5. Footprint checking (RULED: X17, Q-R5 (a))

This is the core checker feature. D1 sec 7 gives the law. D1 does not
mechanize the frame law; quotient-lang checks it for each program.

### 5.1 Declarations

Each body type declares `reads` and `writes` as static key patterns. A key
pattern is a key space name applied to body fields or to constants, for
example `utxo(b.input)` or `acct(b.from)`. A pattern cannot read the state.
So the footprint of a body value is a finite set of keys, computed from the
body alone (`reads, writes : Body -> Pfin Key`, X17).

### 5.2 The frame law

The checker proves three facts for each step:

1. The step reads only keys in `reads b`.
2. The step writes only keys in `writes b`.
3. The step aborts from the values that it read alone.

The canonical step has three phases: read (each `get` names a `reads`
pattern), decide (pure code over the body and the read values; `nothing`
only here), write (each `set` names a `writes` pattern). There is no `get`
after a `set`. A step in this form satisfies the frame law by its shape.
`langc fmt` prints this form (A1; S12 DONE: fmt prints each checked step
in the read, decide, write layout and does not reorder it, Q-S12-3 (a)).
Refusals: `REFUSE_FOOTPRINT_READ`, `REFUSE_FOOTPRINT_WRITE`,
`REFUSE_FOOTPRINT_PHASE` (section 7).

### 5.3 Ind and commute

`Ind a b` is the Bernstein condition (X2): `writes a` is disjoint from
`reads b` and `writes b`, and `writes b` is disjoint from `reads a`.
Shared reads are allowed. The frame law gives commute: if `Ind a b`, then
`step a ; step b = step b ; step a` (D1 sec 7). The checker discharges this
law for each body type pair (L3).

### 5.4 Decidability (Q-R5 (a))

For each pair of body types the checker computes one of three verdicts at
compile time:

- `ind`: no pattern of one type can unify with a conflicting pattern of the
  other (different key spaces, or different constants). The pair always
  commutes.
- `dep`: the patterns always overlap. The pair is in `D` (X21).
- `ind-if`: a finite list of field inequalities. On two body values the
  test is a finite comparison of keys, because `Key` has decidable
  equality.

T3 prints this matrix. The node uses it to put a trace in Foata normal
form (X9).

### 5.5 S1 survey (2026-11-02, committed trees only)

**1. Key-pattern syntax (proposal for S5).** The body type is a one-constructor `family` (permit-lang 18deea2 `parse_family`). Its fields are projections (`proj_app`, src/front/check.c 2472). The footprint clause follows the family, in the way that the `sealed` and `law` modifiers attach (src/front/parser.c 591 to 600).
```
keyspace  ::= 'keyspace' Space ':' Type '->' 'Key'
decl      ::= 'family' Name ':=' ctor 'footprint' Binder reads writes
reads     ::= 'reads' '[' pats ']'        writes ::= 'writes' '[' pats ']'
pats      ::= (pat (',' pat)*)?
pat       ::= Space '(' arg (',' arg)* ')'
arg       ::= Binder '.' Field | Nat | Name     -- Name: a closed def
item      ::= 'get' Name ':=' pat | 'let' Name ':=' term | 'set' pat ':=' term
```
Reused tokens: `[`, `,`, `]`, `:=`, `(`, `)`. New tokens: `.` (today an identifier char in internal mode only, src/front/lexer.c 135), and `keyspace`, `footprint`, `reads`, `writes`, `get`, `set`. A `get` or `set` names a pattern by its text. The checker compares it with the declared list after it renames the binder.

**2. Three-phase step.** The step body is one flat list of items. `get` and `set` are items, not terms, so a pure term cannot hold them. The checker makes one pass and keeps a phase: read, decide or write. The phase starts at read.
- `REFUSE_FOOTPRINT_READ`: the pattern of a `get` is not in `reads`.
- `REFUSE_FOOTPRINT_WRITE`: the pattern of a `set` is not in `writes`. A `set` moves the phase to write.
- `REFUSE_FOOTPRINT_PHASE`: a `get`, or a `let` that can give `nothing`, when the phase is write.
- `REFUSE_FOOTPRINT_DYNAMIC`: an `arg` that is not `b.field`, a numeral or a closed def. An example is a name bound by a `get`. The checker tests this at the declaration and at each `get` and `set`.

**3. The `Ind` matrix (C99 sketch).**
```c
typedef enum { ARG_FIELD, ARG_CONST } ArgKind;
typedef struct { ArgKind kind; uint32_t index; } PatArg;
typedef struct { uint32_t space; const PatArg *args; uint32_t arg_count; } KeyPat;
typedef struct { uint32_t family; const KeyPat *reads, *writes; uint32_t read_count, write_count; } Footprint;
typedef enum { IND_ALWAYS, IND_DEP, IND_IF } IndVerdict;          /* ind, dep, ind-if */
typedef enum { OPD_FIELD_A, OPD_FIELD_B, OPD_CONST } OpdKind;
typedef struct { OpdKind kind; uint32_t index; } Operand;         /* field, or constant pool index */
typedef struct { Operand left, right; } IndLit;                   /* left != right; not both OPD_CONST */
typedef struct { const IndLit *lits; uint32_t lit_count; } IndClause;   /* OR */
typedef struct { uint32_t a, b; IndVerdict verdict; const IndClause *clauses; uint32_t clause_count, dep_space; } IndRow; /* AND */
typedef struct { const IndRow *rows; uint32_t row_count, body_count; } IndMatrix;
```
There is one row for each unordered pair `a <= b` in declaration order, `a = b` included. The rows grow in an arena, as merge-lang `machine_row` does. Each conflict pair is a pattern pair from `writes a` x (`reads b` + `writes b`), or from `reads a` x `writes b`:
- Different spaces, or two different constants at one position: the pair does not conflict, so the checker skips it.
- Otherwise the checker makes one clause. The clause has one literal for each position that holds a field.
- An empty clause means `dep`.
- No clauses means `ind`. Some clauses means `ind-if`.

T3 (S11) prints one JSON row for each pair, as merge-lang `row_json` does. The node (S7, S10) looks up the row by the two body tags. It swaps the sides when the tag of `a` is larger. Then it tests each clause on the two body values with `Key` equality. Foata normal form uses this test.

**4. Sources to port**

| Repo | SHA | Path(s) | Take | Slice |
|---|---|---|---|---|
| merge-lang | 7bbcd58 | src/front/core.h 226 to 251 (`RowClass`, `RowMark`, `PairRow`) | the per-pair row shape | S5 |
| merge-lang | 7bbcd58 | src/front/check.c 3693 to 3700 (`OpWrites`), 4260 (`machine_row`), 4421 to 4470 (`pair_cover`, `form_row`) | per-op write flags, arena rows, pairs O1 <= O2, first-match class map | S5 |
| merge-lang | 7bbcd58 | src/front/json.c 116 (`CLASS_NAME`), 185 (`row_json`) | JSON pair rows | S11 |
| merge-lang | 7bbcd58 | domain/domain.lang (`orIdem`, `natMaxIdem`, comm, assoc) | semilattice law proofs, the model for L2 | S3 |
| quorum-lang | 4537d57 | examples/bag.lang 49 to 75 (`FMSet` generator form, `module Bag` union laws) | the HIT; `Pfin` = this plus an idempotence 1-cell | S2 (`Bag`), S3 |
| quorum-lang | 4537d57 | src/front/check.c 1711 to 1725 (`bag_shaped`), src/front/basenames.c 50, test/check/cell-fmset-cons.lang | CM shape check; `REFUSE_CELL` for the cons form | S3 |
| quorum-lang | 4537d57 | examples/agent/05-replica-merge.lang | join merge (comm, assoc, idem) | S3 (`Mempool` union) |
| permit-lang | 18deea2 (HEAD 505ca37) | src/front/parser.c 591 to 600, `parse_family`; src/front/check.c 2472 (`proj_app`); src/front/lexer.c 135 | modifier and family forms, projections | S5 |

Notes:
- merge-lang moved from ff5720b to 7bbcd58 (S8 agent kit, MCP). core.h did not change. check.c has 22 changed lines.
- The quorum surface uses an Agda-like Unicode syntax. The port must rewrite it into the permit-lang `family` syntax.
- Other repos: no checker. The committed trees of all ~/Documents/*-lang repos have no `footprint|bernstein|frame law|read set|write set|trace swap|foata` checker. This includes relay 9109e2a, cairn a56e602, orbit 2162fb2, tranche 9aafbf8 and accrue 20852a1. merge-lang 7bbcd58 is the best match: it has pair classes, but it writes flags for each part, not key patterns. charter-lang dff5802 docs/PLAN.md 373 (Q-S2d-1) has an independence relation over footprints for tests only. It has no checker.


## 6. Laws and assumptions

| Law | Statement | Discharge |
|---|---|---|
| L1 | `Bag` is commutative: an eliminator out of `Bag A` gives the `comm` clause. `agg (xs ++ ys) = agg xs (x) agg ys`. | kernel, per eliminator. S2 DONE at `Bag`: a fold or elim out of `Bag` with a wrong count of cases gives `REFUSE_BAG_NONCOMM` (Q-S2-4 (a)). S4 DONE at `Bag Sig`: the agg prelude gives `agg` and `aggOp`; a program with the slot `Sig` and no `sigComm`, or a wrong `sigComm`, gets `REFUSE_BAG_NONCOMM` (Q-S4-4 (a)); examples/agg.lang; `examples/bag.lang`. `agg` needs O2 (S4) |
| L2 | `Pfin` union laws: unit, assoc, comm, idem. Mempool merge is order-free. S4: `Mempool = Pfin AuthTx` (auth prelude), so these laws hold at `Mempool` (examples/authtx.lang). | prelude (merge-lang S1b, quorum-lang FMSet port), S3 DONE at `Pfin`: `unionUnitL`, `unionUnitR`, `unionAssoc`, `unionComm` and `unionIdem` (domain/domain.lang); `examples/pfin.lang`. The `Mempool` instance comes with `AuthTx` (S4) |
| L3 | Trace swap: if `Ind a b`, `[[a <| b <| t]] = [[b <| a <| t]]`. | checker, from the frame law (section 5). S5 DONE by shape (Q-S5-5 (a)): the read, decide, write phases of each `step` and the `Ind` matrix (`langc ind`) are the evidence; there is no kernel path term. |
| L4 | `[[t ++ u]] = [[t]] ; [[u]]`, and `[[ ]]` is the unique monoid map that extends `step` (D1 sec 8). | prelude. S6 DONE: `evalAppend` by a dependent `Trace` elim (Q-S6-27 (a)); examples/eval-append.lang |
| L5 | No-malleability: equal bodies give equal `AuthTx`; txid reads `Body` only. | checker: a step or txid that reads a `Witness` is refused. S4 DONE for `txid` and the `Body` slot: `REFUSE_WITNESS_READ` (Q-S4-2 (a)), and the prelude lemma `authTxEq` (Q-S4-7 (a)); examples/authtx.lang. S5 DONE for `step`: a footprint family that mentions `Witness`, `Authorized` or `AuthTx` gives `REFUSE_WITNESS_READ` (step-reads-witness.lang, step-reads-witness-alias.lang). |
| L6 | Nerode right congruence: `t ~N u` gives `t ++ k ~N u ++ k`. | prelude. S7 DONE: `nerodeRight` from `evalAppend` and bind (Q-S7-1 (a)), with `nerodeCat`, `nerodeRefl`, `nerodeSym` and `nerodeTrans`; examples/nerode.lang, nerode-end.lang |
| L7 | `Valid` compose: `Valid r r'` and `Valid r' r''` give `Valid r r''`. Uses L4 and O1 once. | prelude; T2 emits it. S8 DONE: the prelude def `compose`, with `evalAppend` (L4) and the O1 row `rootInj` (Q-S8-4 (a)); examples/valid.lang. S17 DONE: `langc circuit --compose DEF` emits the numeric aggregation record (first word `4`) with the assumption `rootInj` (Q-S17-3 (a), Q-S17-31 (a), Q-S17-32 (a)); `examples/compose-steps.lang` |
| L8 | `Delta`: `a - a = 0`; `Balanced` is closed under `+`. | prelude, S2 DONE: `deltaSelf` (`a - a = 0`), `balancedAdd` (Q-S2-6 (a)) and `balancedNeg` (section 4); `examples/value.lang` |
| L9 | `eval` factors through `Blockchain` (X6). | by construction. S6 DONE: `chainEval` of `chainOf t` is `traceEval t` by refl (Q-S6-4 (a)); examples/chain.lang |

Assumptions (named, never proved in the language):

- O1 Binding: `root` is injective on the quotient (D1 sec 12).
  S8 DONE: the kernel assumption row `rootInj : (a : Store) -> (b :
  Store) -> Path Digest (storeRoot a) (storeRoot b) -> Path Store a b`
  (Q-S8-4 (a)). `langc check --json` lists `rootInj` in `axioms`.
- O2 `Sig` is commutative: BLS12-381 aggregation (crypto ruling).
  S10b note (Q-S10b-4 (a)): S10b does one signature verify per line and
  `rejected badSig`. O2 stays open (at the latest the S15 G4 "BLS
  quorum" example); the min-pk PoP ciphersuite (Q-S10b-2 (a)) keeps the
  bytes the same when O2 comes. S19 close note: S15 G4 modeled `Sig`
  abstractly (`Sum Unit Unit` with `or`) and multi-signature aggregation
  in `node/` remains OPEN.
- O3 Hash collision resistance of `Digest` (v1: SHA-256 in the C node).
  S8 DONE: the kernel assumption rows `nodeDigestInj`, `storeLeafInj`
  and `nodeNotEmpty` (Q-S8-8 (b)), for the proof of `inclSound`. A
  program axiom keeps REFUSE_AXIOM (rule R2).
  S18 DONE: the kernel assumption row `polLeafInj` (Q-S18-4 (a)), for
  the proof of `polClauseSound`. `langc check --json` lists it in
  `axioms` when a program reaches it. `clauseDigestInj`,
  `polClauseEntry` and `polClauseSound` are law defs of the policy
  prelude. The laws of `Policy` are not rows of `langc report`: L1 to
  L9 do not change (Q-S18-5 (a)).
  S19 DONE: `polClauseSat` (Q-S19-7 (a)) is a law def using
  `polClauseSound` and the O3 axioms (`nodeDigestInj`, `nodeNotEmpty`
  and `polLeafInj`); `peClauseSat` proves `peSat` without O3.

`langc check --json` counts each discharged law and lists O1 to O3 as
assumptions (A2; S13 DONE: `version` 1, `progress` counts `parsed`,
`typed`, `laws_discharged` and `laws_total`, `axioms` lists reached
`OP_AXIOM` symbols in def order O3 before O1, and `assumptions` reuses
`assumptions_json` for O1 to O3 on `ok: true` with `[]` on refusal;
Q-S13-2 (a), Q-S13-3 (a)).

## 7. Refusal names (proposals until their slice)

| Code | Refuses | Slice |
|---|---|---|
| `REFUSE_CELL` | A type constructor other than the cell monad and its dual (kernel) | S1 |
| `REFUSE_PARTIAL` | A partial operation or general recursion (kernel R0) | S1, DONE (port). Two sites give this code for a partial name in a spine head: `unknown_name` and `var_core`. A mutant that removes the `unknown_name` refusal is equivalent: `var_core` then refuses the same name with the same code and text. The S1 mutant PARTIAL-CODE changes the code at `unknown_name`, and the row partial-name.lang kills it. |
| `REFUSE_NOT_IN_DESIGN` | A name of the DROP rows X4 and X10 in any declaration form or binder (path 1); an axiom of a universe type whose name is not an admitted base sort (path 2, Q-S1-2 (a)) | S1, DONE |
| `REFUSE_SIG` | A program that does not keep to the base signature of section 4: a base sort that is not a slot of `Type 0`, a program definition of a kernel name of S2 to S8, or an `Asset` slot that is not first-order data (Q-S2-5 (a)) | S1 (port: the orbit-lang sample table). S2, DONE: the table is now the section 4 names (Q-S1-3 (a)). The 9 base sorts other than `Amount` are slots of `Type 0`, and the kernel names of S2 to S8 are defined rows. A mutant that makes the `SIG_DEFINED` case of `check_sig` give 1 is equivalent: `kernel_sig` refuses the same program first. The S2 mutant SLOT-FIRST-ORDER lived in round 1: the prelude `valueBal` then refuses the same program by `rule_value_count` with the same code. The message row of sig-asset-higher.lang ("Asset: the slot Asset must be first-order data") kills it. S3, DONE at `Key` (Q-S3-2 (a)): the `Key` slot must be first-order data. Row: sig-key-higher.lang, with a message row that names the slot `Key`. A mutant that removes the key splice from `front_load_domain` (KEY-SPLICE-2) is equivalent: `langc` has no caller of `front_load_domain`, and the guest mode and `--kit` both use `front_load` (Q-S3-6 (a)). S4, DONE (Q-S4-3, Q-S4-6 (a)): the slots `Witness` and `Digest` must be first-order data (witness-higher.lang, digest-higher.lang); a program definition of `Mempool` is refused (mempool-define.lang); a wrong type of a program name that the kernel fixes, for example `witnessOk` or `quorum`, is refused (witnessok-type.lang, qc-quorum-wrong.lang). S5, DONE: with a footprint family, a program def of `Body` gives `REFUSE_SIG` (Q-S5-8 (a); body-footprint.lang, body-footprint-before.lang). |
| `REFUSE_OVERFLOW` | `Amount` arithmetic used outside `Maybe` | S2, DONE: an `amountAdd` or `amountSub` result where an `Amount` is wanted (`overflow_result_ok`). Rows: amount-overflow.lang, amount-underflow.lang. |
| `REFUSE_BAG_NONCOMM` | An eliminator out of `Bag` or `Pfin` without its path clauses; a non-commutative `agg` (E5) | S2, DONE at `Bag` (Q-S2-4 (a)): a fold or elim out of `Bag` with a wrong count of cases. Rows: bag-no-squash.lang, bag-no-comm.lang, bag-elim-no-comm.lang. S3, DONE at `Pfin`: a fold or elim out of `Pfin` with a wrong count of cases (no `pfinIdem` case). Rows: pfin-no-idem.lang (the message names the `pfinIdem` case), pfin-elim-no-idem.lang. S4, DONE at `Bag Sig` (Q-S4-4 (a)): a program with the slot `Sig` and no `sigComm`, or a `sigComm` of a wrong type. Rows: sig-no-comm.lang, sig-comm-wrong.lang. |
| `REFUSE_WITNESS_READ` | A step or txid that reads a `Witness` (L5) | S4, DONE for `txid` and the `Body` slot (Q-S4-2 (a), by type): a `Body` slot that mentions `Witness`, also by an alias (body-has-witness.lang, body-alias-witness.lang), or a `txid` whose type mentions `Witness` or `AuthTx` (txid-reads-witness.lang, txid-authtx.lang). S5, DONE for `step` (S5 survey section 4): a footprint family that mentions `Witness`, `Authorized` or `AuthTx`, also by an alias (step-reads-witness.lang, step-reads-witness-alias.lang). |
| `REFUSE_FOOTPRINT_READ` | A `get` outside `reads` | S5, DONE: a `get` pattern that is not in the `reads` of the footprint (X17; footprint-read.lang) |
| `REFUSE_FOOTPRINT_WRITE` | A `set` outside `writes` | S5, DONE: a `set` pattern that is not in the `writes` of the footprint (X17; footprint-write.lang) |
| `REFUSE_FOOTPRINT_PHASE` | A `get` after a `set`, or `nothing` after a `set` | S5, DONE: the phase order is read, decide, write; a `let` at `Maybe T` after a `set` is also refused (X17, Q-S5-4 (a); footprint-phase-get.lang, footprint-phase-let.lang) |
| `REFUSE_FOOTPRINT_DYNAMIC` | A key pattern that reads the state (Q-R5 (a)) | S5, DONE: a footprint argument that is not `b.field`, a numeral or a closed def, or a step pattern argument that is a name of a `get` or a `let` (X17, Q-S5-21 (a); footprint-dynamic-*.lang, 6 rows) |
| `REFUSE_FOOTPRINT_SHAPE` | A footprint clause on a form that is not a family of one sort with one constructor, no parameters and no index (Q-S5-12 (a), Q-S5-17 (a)) | S5, DONE: footprint-shape-*.lang (5 rows) and footprint-param.lang |
| `REFUSE_KEYSPACE` | A key space that is not `A1 -> ... -> An -> Key` with n >= 1 and key argument types (Q-S5-13 (a), Q-S5-14 (a), Q-S5-25 (a)), or a footprint pattern with a wrong arity (Q-S5-16 (a)) | S5, DONE: keyspace-codomain.lang, keyspace-no-arg.lang, keyspace-arg-order.lang, keyspace-family-arg.lang, keyspace-alias-arg.lang, footprint-space-arity.lang |
| `REFUSE_STEP` | A second `step` for one family (Q-S5-20 (a)) | S5, DONE: step-twice.lang |
| `REFUSE_EQ_UNDECIDABLE` | An equality test on `Eff` or `Blockchain` (N7) | S6 |

## 8. Route

### 8.1 Kernel

S1 ports a Cubical TT kernel that has R0 (`REFUSE_PARTIAL`, the no-trap
Wasm writer, `test/notraptool.c`). Candidates: permit-lang (the relay-lang
05dd63b kernel plus R0 from relay-lang 5c386bb, at S3 of permit), and
relay-lang itself. The affine layer of permit-lang S4 is not needed. S1
surveys the candidates, records the SHA and the tree, and the cut list.

S1 result (2026-11-02, W/S1-survey.md): permit-lang 18deea2 "Port R0 and
the no-trap Wasm writer from relay-lang (S3)", tree fc4f8475. S1 took 230
of its 233 paths (185 A, 41 M, 2 D, 1 R100). It did not take the permit
text of docs/PLAN.md, AGENTS.md and README.md. Not taken: permit-lang
505ca37 (the S4 affine layer) and relay-lang 9109e2a (the relay domain).
The cut list (crypto, the ZK prelude, the chain words, the relay domain)
is at relay 05dd63b and permit S3. The kernel keeps REFUSE_TIME and the
other codes of 18deea2. S2 replaced the orbit-lang sample
signature of REFUSE_SIG with the section 4 names (Q-S1-3 (a)). S2 adds
`conv_system_same` to `src/front/eval.c` (Q-S2-7 (a), section 13 K7).

### 8.2 The three targets

- T1 (now): Wasm STF and C node. `langc` compiles each body type to a Wasm
  step function, with its footprint and the `Ind` matrix. A C node
  (`quotientd`, C99 that TinyCC builds) applies traces, merges the mempool
  by union, and answers queries. It binds SHA-256 in S10 and BLS12-381 in
  S10b (crypto ruling). S9, S10 and S10b.
- T2 (Q-R8 (a)): ZK circuit IR, ported from zkml-lang (section 11). S17
  DONE: `langc circuit` emits the step-relation words stream (BN254
  faithful u64 and BabyBear `noOverflow`), `--witness FILE` writes the
  witness block and `--compose DEF` writes the aggregation record (first
  word `4`, assumption `rootInj`, no in-circuit verifier: open item K8).
  Three printers emit circuits from the words stream: `halo2print`,
  `plonky3print` and `llzkprint` (Q-S17-1 (c)).
- T3: JSON law report: the footprints, the `Ind` matrix and `D` (the MEV
  surface), each law discharged, the assumptions O1 to O3, the
  cross-shard letter count (X20). `docs/REPORT-JSON.md`. S11 DONE:
  `langc [--kit] report PROG` (`src/front/json.c`), the schema in
  `docs/REPORT-JSON.md` and the goldens in `test/report/`.

The step ABI of T1 (S9 u3 and u3b; the rulings Q-S9-1, Q-S9-2, Q-S9-7 to
Q-S9-11, Q-S9-16, Q-S9-17 and Q-S9-21 to Q-S9-23):

- The module. One Wasm module for each program, with no import. Each body
  family has one export `step_<Family>`. Each module with a step entry
  exports memory 0 as `memory`, and a footprint with no slot does not change
  this export. `langc build` refuses a step module that has a definition
  with the name `memory` (REFUSE_LOWER).
- The call. The parameters of `step_<Family>` are the fields of the body,
  one i64 for each field. The result is one i64 flag, 1 or 0 (N3).
- The buffer offsets. The buffer starts at address 0 of memory 0. A word is
  8 bytes (little-endian), and buffer word K is at byte 8K. For R `reads`
  slots and W `writes` slots, read slot I is word I and write slot J is
  word R + J. The host writes the read words before the call. After a
  result of 1, the host reads the write words.
- The value encoding. A value of the type Nat, Amount, Flag or Size is one
  64-bit word. A Size value is an opaque word. `langc build` refuses a
  step with an other `Val` type (REFUSE_LOWER).
- The flag. When the result is 0, the entry stores no write word. A write
  slot that has no `set` gets no store.
- The heap. The heap of a step entry starts at byte 8 * (R + W), after the
  buffer. Memory 0 has a fixed size (minimum = maximum): the pages of the
  largest sum of the buffer words and the heap bound of an entry, at least
  1 page. A page is 65536 bytes. The module of test/ir/step-pages.lang needs
  2 pages (8324 heap words and 4 buffer words), and the gate compares the
  pages of each step module with the expected number.
- The host side (S9 u5; the rulings Q-S9-4 and Q-S9-35 to Q-S9-39). The
  gate runs each step export with test/run-wasm.mjs. A step case is the
  line `@N step_X F1..Fk R1..Rr`: N is the count of the buffer words of
  the entry, k is the parameter count of the export, and the R words after
  the fields are the reads. Before the call, the host writes read word I
  at byte 8I of `memory` and fills each of the N - R write words with the
  poison word 0xA5A5A5A5A5A5A5A5. After the call, it prints the form of
  `langc eval`: the flag, then for the flag 1 each write word (`-` for a
  poison word). The flag 0 with a changed write word prints `0 dirty`.
  The IR text gives N and R on the `func` line of a step entry (`N buffer
  words, R reads`, Q-S9-38), because a body can leave a read slot unread.
  test/grid.awk makes the step cases from this line: the values 0, 1 and
  2 for each field and each read slot (0 and 1 for a Flag field), at most
  243 cases for each entry (Q-S9-36). The pair row runs 2 Pay steps of
  test/ir/step.lang on 4 different accounts in the 2 orders, and the 2 end
  states must be equal (Q-S9-37). The dirty row runs
  test/ir/step-dirty.wat: it writes a write word and gives the flag 0, and
  the host must print `0 dirty` (Q-S9-39). A langc module stores no write
  word on the flag 0, so no other row reaches this compare.
- The IR header. src/ir.h is the IR header that the tcc kits share. S9
  adds a kit delta to it (Q-S9-30): the 2 buffer word forms of Q-S9-6 (an
  expression that reads buffer word K, a statement that writes it), the
  field step_mark of IrFunc (Q-S9-22), and the fields custom_name,
  custom_bytes and custom_size of IrProgram (the custom section of u4).

The footprint section of T1 (S9 u4; the rulings Q-S9-3, Q-S9-25 to
Q-S9-28 and Q-S9-31 to Q-S9-34). The custom section `quotient.footprint`
holds the footprints of the program and the `Ind` matrix. The section is
binary and structured, and a host reads it with no text parser. A uleb is
an unsigned LEB128 number. The layout (Q-S9-25):

```text
id 0, size, name "quotient.footprint"
version: byte 1
family_count: uleb
  family: name, binder name
    read_count: uleb, key patterns
    write_count: uleb, key patterns
  key pattern: space name, arg_count, operands
  operand: kind byte + name or uleb numeral
row_count: uleb
  row: a index, b index, verdict byte
    0 ind | 1 dep + space name
    2 ind-if + clauses (lit_count, left, right)
```

- The rule. Each module of a program with 1 or more footprint families
  gets the section, after the code section. A module of a program with no
  footprint family keeps its bytes (Q-S9-27, the Q-S9-7 form).
- The operands. The kind byte of a key pattern operand is 0 for a field, 1
  for a Nat and 2 for a closed definition (Q-S9-31). The kind byte of an
  operand in a literal of an ind-if row is 0 for a field of family a, 1 for
  a Nat, 2 for a closed definition and 3 for a field of family b (Q-S9-33).
  A Nat operand is a uleb numeral, and the other operands are a name.
- The rows. A row gives the index of family a, the index of family b and
  the verdict byte. An ind-if row writes the clauses that `langc ind`
  prints (Q-S9-34).
- The verb. `langc footprint MODULE.wasm` reads a Wasm module (no --kit)
  and prints the section (Q-S9-26): one line for each family
  (`NAME: footprint ...`), then the matrix rows in the form of
  `langc ind`. A module with no section prints nothing and gives exit 0.
  A bad module gives FOOTPRINT and exit 1. A file that the verb cannot
  read gives IO and exit 2.
- notraptool. test/notraptool.c accepts one custom section with the name
  `quotient.footprint`, at each place in the module (Q-S9-3, Q-S9-32). A
  section with an other name gives `an unknown custom section`, and a
  second `quotient.footprint` section gives
  `a second quotient.footprint section`. The bad rows
  test/notrap/bad/custom-other.wat and test/notrap/bad/custom-twice.wat
  give these 2 messages (Q-S9-28), and the bad-row loop calls
  `wat2wasm --enable-annotations` (wabt 1.0.39).
- The gate rows. The Wasm loop of test/gate.sh runs `langc footprint` on
  each module and `langc ind` on its source. The row lines of
  `langc footprint` (not the family lines) must be equal to the
  `langc ind` text. A module with footprint output and no `langc ind`
  text fails, and notraptool checks each module with the section. The
  count line `footprint modules: N checked` gives the number of modules
  with the section.

## 9. Agent adoption (A1 to A6)

| Item | Request words | Plan |
|---|---|---|
| A1 | one canonical form per operation; `langc fmt` | `c ++ [t]` only (Q-R4 (a)); the three-phase step (5.2); S12 DONE: `langc [--kit] fmt PROG [--check]` (`src/front/fmt.c`, `fmt.h`), stdout only, exit 0, 1 or 2; comments at column 0 above the decl; the sugar spellings win; goldens and `refused.txt` in `test/fmt/`, `test/fmttool.c` and the gate fmt block (Q-S12-1 (a) to Q-S12-4 (a)) |
| A2 | `langc check --json`, fix hints, counts | counts: parsed, typed, laws discharged; each `REFUSE_*` has a fix hint; S13 DONE: `langc [--kit] check [--json] PROG` and `PROG --json` (`src/front/json.[ch]`, `src/main.c`), stdout compact JSON on exit 0 or 1, stderr text on exit 2; spans and `diag_fix` in `base.[ch]`, `lexer.c`, `parser.c`, `check.[ch]`; `hint` for all 27 `REFUSE_*` codes; `docs/CHECK-JSON.md`, `test/json/` (34 rows, 31 `.fix`), `fronttool fix`, `reporttool` cross-check and the gate json block (Q-S13-1 (a) to Q-S13-4 (a)) |
| A3 | SKILL.md with 3 to 5 graded examples | G1 transfer, G2 UTxO spend, G3 mempool merge, G4 BLS quorum, G5 rollup `Valid`; S15 DONE: `skills/quotient-lang/SKILL.md` (497 lines, 16775 bytes; front matter, Routing rule, The loop, Verbs, G1 to G5 with 21 command rows including the G4 repair pair on `examples/demo/e5.lang`), `examples/skill/g1-transfer.lang` to `g5-rollup.lang` and `kit.txt` (g1 and g4 guest; g2, g3 and g5 kit; 3 eval rows each), `test/skilltool.c`, `test/skill/` (3 negative fixtures and a generated gate case), `Makefile` `build/skilltool` and the gate `# skill rows` block (Q-S15-1 (a) to Q-S15-3 (a), Q-S15-5 (a), Q-S15-8 (a)); S19 u6 DONE: expanded `skills/quotient-lang/SKILL.md` to 658 lines with Circuit (S17), Policy forms (S18, S19) and updated Verbs/MCP notes (Q-S19-9 (a)) |
| A4 | `langc mcp` in TinyCC | stdio MCP server in C99; tools fmt, check, report; S14 DONE: `langc [--kit] mcp` (`src/mcp.[ch]`, `src/jsonin.[ch]`, `src/jsonout.[ch]`, `src/main.c`), JSON-RPC 2.0 on stdin and stdout, protocol `2025-11-25`, 1 MiB line cap, methods `initialize`, `ping`, `tools/list`, `tools/call`, tools `check`, `fmt`, `report` with `path`, `docs/MCP.md`, `docs/host/README.md`, `test/mcptool.c`, `test/mcp/` (6 rows) and the gate mcp block (Q-S14-1 (a) to Q-S14-7 (a)); S19 u5 DONE: added 4th tool `circuit`, 8 `test/mcp/` rows (`kit-circuit`, `kit-circuit-errors`), and 11 of 11 `mcp circuit` CLI-parity checks (Q-S19-8 (a)) |
| A5 | AGENTS.md and a README when-to-use table | this seed has both; S15 DONE: `AGENTS.md` (176 lines, 7 sections in the permit/cairn shape) and `README.md` (85 lines) with byte-equal 3-column table (`Task`, `quotient-lang?`, `Use instead`: 5 yes rows G1 to G5, 4 no rows) and S15 Status and Files (`SPEC.md`, `docs/STATUS.md` and `docs/VALIDATION.md` waited for S19; Q-S15-4 (a), Q-S15-6 (a)); S19 u7/u8 DONE: completed `SPEC.md` (K5), `docs/STATUS.md`, `docs/VALIDATION.md`, and S19-closed `AGENTS.md` (255 lines) and `README.md` (140 lines) with 7 yes rows (G1 to G5, spending policies, ZK step circuits) and 4 no rows (Q-S19-4 (a)) |
| A6 | token count against Python and Rust | S16 DONE. `docs/TOKEN-BASELINE.md` compares the G1 to G5 programs in three languages (15 files). The offline estimates use `ceil(bytes / 4)` and give aggregate ratios of 0.89 for Python and 1.43 for Rust over quotient-lang. The `.lang` files include the laws. The copies in `test/baseline/` do not. `make baseline` checks 10 outputs offline. `make tokens` runs that check before calling the Anthropic `count_tokens` API. `test/tokcount.c` reads replies with `src/jsonin.c` and checks file hashes with `node/sha256.c`. `make check` tests the API response readers, report hashes, estimates and producer exit handling offline (Q-S16-1 (a) to Q-S16-4 (a)). |

## 10. Demo rows

| Row | Program | Expected |
|---|---|---|
| E1 | A UTxO pair with disjoint spends | The two orders are one `Trace` value: the path is `swap`, the check is `refl` on the Foata form |
| E2 | A double spend of one `OutRef` | The pair is in `D`; the order stays; the second step gives `nothing` |
| E3 | Two mempools merged | `m1 union m2 = m2 union m1` (L2) |
| E4 | Two `Valid` proofs in a row | `compose` gives one `Valid` (L7) |
| E5 | ECDSA signatures concatenated into a `Bag Sig` | Refused: `REFUSE_BAG_NONCOMM` |
| E6 | A witness encoded again | The txid does not change (L5) |

## 11. Port pins (2026-11-02, `git -C <repo> log -1`; S1 repin: merge-lang moved)

| Repo | HEAD | Use |
|---|---|---|
| lang-template | 5265a2a | the seed kit (tcc-wasm) |
| permit-lang | 505ca37 | kernel with R0 (S1 took 18deea2, tree fc4f8475), R0 and R1 table, A1 to A6 shape |
| relay-lang | 9109e2a | kernel and R0 source (S1 candidate) |
| quorum-lang | 4537d57 | `Pfin` (FMSet), CRDT merge, IVC compose |
| merge-lang | 7bbcd58 | semilattice merge laws (S1b induction port), Wasm merge engine (S7) |
| zkml-lang | b06c0e8 | Circuit IR (T2, S17) |
| zkpolicy-lang | 1d263fb | ZK verifier |
| leaf-lang | 5ccc494 | gate dash-check skip for design/DESIGN.md |

Some of these repos have work that is not committed. A port takes the
committed tree only. Each slice pins the SHA again at its survey.

## 12. Slices

One session for each slice: scope, gate, mutants, docs, close.

| Slice | Work | Status |
|---|---|---|
| S0 | Seed from tcc-wasm, DESIGN.md, this plan, README table, AGENTS.md; serial gate EXIT 0 (9 parse refusals, 19 check refusals, 32 evals, 10 lowered, 13 Wasm modules valid, 813 differential cases, 0 mismatches, review and domain regressions passed); seed commit; private repo | DONE |
| S1 | First build slice. Survey and port the Cubical TT kernel with R0 (8.1): `REFUSE_CELL`, `REFUSE_PARTIAL`, the no-trap Wasm writer, `test/notraptool.c`. Add `REFUSE_NOT_IN_DESIGN` with the section 4 name list. Survey the footprint checker (section 5): the key-pattern syntax, the three-phase step, the sources to port. | DONE: serial gate EXIT 0 (31 examples, 16 parse refusals, 160 check refusals, 10 kit-only refusals, 86 evals, 4 notrap modules, 7 notrap bad rows, 10 spine evals, 0 failures; review, domain and path regressions passed). Review restored 33 valid Wasm modules and 1088 differential cases with 0 mismatches; 7 of 8 mutants KILLED, PARTIAL equivalent (section 7) |
| S2 | `Amount` (u64, `Maybe` arithmetic), `Asset`, `Bag`, `Value`, `Balance`, `[[ ]]v`, `Delta`, `neg`, `Balanced`; `REFUSE_OVERFLOW`; L1, L8. | DONE: serial gate EXIT 0 (31 examples, 16 parse refusals, 154 check refusals, 10 kit-only refusals, 90 evals, 4 notrap modules, 7 notrap bad rows, 10 spine evals, 33 valid Wasm modules, 2293 differential cases with 0 mismatches, 0 failures; review, domain and path regressions passed). 20 of 20 mutants KILLED (SLOT-FIRST-ORDER by the message row sig-asset-higher.lang); the `SIG_DEFINED` mutant is equivalent (section 7) |
| S3 | `Pfin`, `in`, `union`, `Key`, `Footprint`; L2. | DONE: serial gate EXIT 0 (33 examples, 16 parse refusals, 158 check refusals, 10 kit-only refusals, 98 evals, 4 notrap modules, 7 notrap bad rows, 10 spine evals, 35 valid Wasm modules, 2293 differential cases with 0 mismatches, 0 failures; review, domain and path regressions passed). 11 of 12 mutants KILLED; KEY-SPLICE-2 is equivalent (section 7, Q-S3-6 (a)). `Mempool` moves to S4 (X16) |
| S4 | `Body`, `Witness`, `Authorized`, `AuthTx`, `Mempool = Pfin AuthTx`, `Digest` (abstract), `Sig`, `agg`, `QC`; `REFUSE_WITNESS_READ`, `REFUSE_BAG_NONCOMM` at `Bag Sig`; L5. | DONE: serial gate EXIT 0 (37 examples, 16 parse refusals, 171 check refusals, 10 kit-only refusals, 106 evals, 4 notrap modules, 7 notrap bad rows, 10 spine evals, 39 valid Wasm modules, 2293 differential cases with 0 mismatches, 0 failures; review, domain and path regressions passed). Mutants: 14 of 15 KILLED; AUTH-SPLICE-2 is EQUIVALENT (the S4 mutants table below). |
| S5 | `State`, `Eff`, `step`, `reads`, `writes`, the frame-law checker, `Ind`, the `Ind` matrix; `REFUSE_FOOTPRINT_*`; L3. | DONE: serial gate EXIT 0 (56 examples, 18 parse refusals, 215 check refusals, 10 kit-only refusals, 134 evals, 4 notrap modules, 7 notrap bad rows, 10 spine evals, 58 valid Wasm modules, 2350 differential cases with 0 mismatches, 27 ind rows, 0 failures; review, domain and path regressions passed). L3 is by shape (Q-S5-5 (a)): the phase check of each `step` and the `Ind` matrix are the evidence; there is no kernel path term. Mutants: 8 of 8 KILLED (the S5 mutants table below). |
| S6 | `Trace`, `swap`, `++`, `[t]`, `[[ ]]`, `Blockchain`, `D`; X4 and X10 refused; `REFUSE_EQ_UNDECIDABLE`; L4, L9. | DONE: serial gate EXIT 0 (68 examples, 28 parse refusals, 244 check refusals, 10 kit-only refusals, 170 evals, 4 notrap modules, 7 notrap bad rows, 10 spine evals, 70 valid Wasm modules, 2361 differential cases with 0 mismatches, 27 ind rows, 0 failures; review, domain and path regressions passed). Mutants: 16 of 16 KILLED. |
| S7 | `Ledger`, `apply`, `query`, `[[ ]]N`, `<=`, `Compatible`, Foata normal form; L6. | DONE: serial gate EXIT 0 (74 examples, 30 parse refusals, 249 check refusals, 10 kit-only refusals, 184 evals, 4 notrap modules, 7 notrap bad rows, 10 spine evals, 76 valid Wasm modules, 2375 differential cases with 0 mismatches, 27 ind rows, 0 failures; review, domain and path regressions passed). The soundness proof of the Foata decider is OPEN (Q-S7-4 (a)). Mutants: 5 of 5 KILLED. |
| S8 | `FinMap`, `canon`, `root`, inclusion proof, `UTxO`, `Valid`, `compose`; O1, O3; L7. | DONE: serial gate EXIT 0 (81 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 204 evals, 4 notrap modules, 7 notrap bad rows, 10 spine evals, 83 valid Wasm modules, 3516 differential cases with 0 mismatches, 27 ind rows, 0 failures). The soundness proof of the Foata decider stays OPEN (Q-S7-4 (a)). Mutants: 26 of 26 KILLED. |
| S9 | T1 part 1: the Wasm step modules with their footprints; the notrap rows. | DONE: serial gate EXIT 0 (81 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 218 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 6 footprint bad rows, 10 spine evals, 82 valid Wasm modules, 82 notrap Wasm modules, 4 Wasm refusals, 12 step exports, 30 footprint modules, 5307 differential cases with 0 mismatches, 1791 step runs, 27 ind rows, 0 failures). Mutants: 45 of 45 KILLED. |
| S10 | T1 part 2: `quotientd`: the Wasm engine, SHA-256, the mempool, the query answers, N6 (`rejected malformed`, `rejected badWitness`); the demo E1 to E6. | DONE: serial gate EXIT 0 (81 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 218 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 8 footprint bad rows, 10 spine evals, 82 valid Wasm modules, 82 notrap Wasm modules, 4 Wasm refusals, 12 step exports, 30 footprint modules, 5559 differential cases with 0 mismatches, 1791 step runs, 27 ind rows, 82 nodetool modules, 2 nodetool malformed modules, 2 nodetool page-edge rows, 7 SHA-256 vectors, 18 quotientd rows, 8 quotientd query rows, 18 demo rows, 0 failures). Mutants: 50 of 50 KILLED (42 in the close run, 8 in a second run after a runner fix). |
| S10b | T1 part 3: `quotientd`: BLS12-381; N6 (`rejected badSig`). | DONE: serial gate EXIT 0 (81 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 218 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 8 footprint bad rows, 10 spine evals, 82 valid Wasm modules, 82 notrap Wasm modules, 4 Wasm refusals, 12 step exports, 30 footprint modules, 5559 differential cases with 0 mismatches, 1791 step runs, 27 ind rows, 82 nodetool modules, 2 nodetool malformed modules, 2 nodetool page-edge rows, 512 node integer encoding cases and 3 modules, 7 SHA-256 vectors, 146 BLS12-381 field checks, 109 curve checks, 32 pairing checks, 65 hash checks, 73 verify checks, 20 quotientd rows, 10 quotientd sig rows, 12 quotientd query rows, 4 quotientd sig query rows, 18 demo rows, 0 failures). Mutants: 12 of 12 KILLED. |
| S11 | T3: the JSON law report, `docs/REPORT-JSON.md`, the shard letters (X20). | DONE: serial gate EXIT 0 (81 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 218 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 8 footprint bad rows, 10 spine evals, 82 valid Wasm modules, 82 notrap Wasm modules, 4 Wasm refusals, 12 step exports, 30 footprint modules, 5559 differential cases with 0 mismatches, 1791 step runs, 27 ind rows, 82 nodetool modules, 2 nodetool malformed modules, 2 nodetool page-edge rows, 512 node integer encoding cases and 3 modules, 7 SHA-256 vectors, 146 BLS12-381 field checks, 109 curve checks, 32 pairing checks, 65 hash checks, 73 verify checks, 20 quotientd rows, 10 quotientd sig rows, 12 quotientd query rows, 4 quotientd sig query rows, 18 demo rows, 310 report rows, report regressions passed, 0 failures). Mutants: 18 of 18 KILLED. |
| S12 | A1: canonical forms and `langc fmt`. | DONE: serial gate EXIT 0 (81 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 218 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 8 footprint bad rows, 10 spine evals, 82 valid Wasm modules, 82 notrap Wasm modules, 4 Wasm refusals, 12 step exports, 30 footprint modules, 5559 differential cases with 0 mismatches, 1791 step runs, 27 ind rows, 82 nodetool modules, 2 nodetool malformed modules, 2 nodetool page-edge rows, 512 node integer encoding cases and 3 modules, 7 SHA-256 vectors, 146 BLS12-381 field checks, 109 curve checks, 32 pairing checks, 65 hash checks, 73 verify checks, 20 quotientd rows, 10 quotientd sig rows, 12 quotientd query rows, 4 quotientd sig query rows, 18 demo rows, 310 report rows, report regressions passed, 86 fmt examples, 218 fmt evals, 12 fmt goldens, 9 fmt refused, 15 fmttool checks, 0 failures). Mutants: 6 of 6 KILLED. |
| S13 | A2: `langc check --json`. | DONE: serial gate EXIT 0 (81 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 218 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 8 footprint bad rows, 10 spine evals, 82 valid Wasm modules, 82 notrap Wasm modules, 4 Wasm refusals, 12 step exports, 30 footprint modules, 5559 differential cases with 0 mismatches, 1791 step runs, 27 ind rows, 82 nodetool modules, 2 nodetool malformed modules, 2 nodetool page-edge rows, 512 node integer encoding cases and 3 modules, 7 SHA-256 vectors, 146 BLS12-381 field checks, 109 curve checks, 32 pairing checks, 65 hash checks, 73 verify checks, 20 quotientd rows, 10 quotientd sig rows, 12 quotientd query rows, 4 quotientd sig query rows, 18 demo rows, 310 report rows, report regressions passed, 86 fmt examples, 218 fmt evals, 12 fmt goldens, 9 fmt refused, 15 fmttool checks, 34 json rows, 27 of 27 json refusal codes, 31 json fixes, 9 json usage/io checks, 0 failures). Mutants: 9 of 9 KILLED (8 mutants, M6a and M6b). |
| S14 | A4: `langc mcp`. | DONE: serial gate EXIT 0 (81 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 218 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 8 footprint bad rows, 10 spine evals, 82 valid Wasm modules, 82 notrap Wasm modules, 4 Wasm refusals, 12 step exports, 30 footprint modules, 5559 differential cases with 0 mismatches, 1791 step runs, 27 ind rows, 82 nodetool modules, 2 nodetool malformed modules, 2 nodetool page-edge rows, 512 node integer encoding cases and 3 modules, 7 SHA-256 vectors, 146 BLS12-381 field checks, 109 curve checks, 32 pairing checks, 65 hash checks, 73 verify checks, 20 quotientd rows, 10 quotientd sig rows, 12 quotientd query rows, 4 quotientd sig query rows, 18 demo rows, 310 report rows, report regressions passed, 86 fmt examples, 218 fmt evals, 12 fmt goldens, 9 fmt refused, 15 fmttool checks, 34 json rows, 27 of 27 json refusal codes, 31 json fixes, 9 json usage/io checks, 6 mcp rows, 3 of 3 mcp negatives, 3 of 3 mcp tools, 1 of 1 mcp long line, 3 of 3 mcp cli equal, 0 failures). Mutants: 8 of 8 KILLED (M1 in src/mcp.h, M2 to M6 in src/mcp.c, M7 in src/main.c, M8 in src/jsonin.c). USER commit 4e6ebe2 (tree 47ee4cb9; +72/-14 across 5 files: exit 2 on closed stdout and 1 MiB cap for LF and CRLF) re-gated in S15 u1: serial gate EXIT 0 (same 54 base counts, fmt 86/218/12/9/15, json 34/27 of 27/31/9, mcp 6/3 of 3/3 of 3/1 of 1/2 of 2 stdio/3 of 3 cli equal, 0 failures, PEAK_KB 977664); Mutants: 10 of 10 KILLED (M1 to M8 plus M9 closed stdout in src/main.c and M10 CRLF 1 MiB limit in src/mcp.c). |
| S15 | A3 and A5: SKILL.md, G1 to G5, AGENTS.md and the README table final. | DONE: serial gate EXIT 0 (81 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 218 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 8 footprint bad rows, 10 spine evals, 82 valid Wasm modules, 82 notrap Wasm modules, 4 Wasm refusals, 12 step exports, 30 footprint modules, 5559 differential cases with 0 mismatches, 1791 step runs, 27 ind rows, 82 nodetool modules, 2 nodetool malformed modules, 2 nodetool page-edge rows, 512 node integer encoding cases and 3 modules, 7 SHA-256 vectors, 146 BLS12-381 field checks, 109 curve checks, 32 pairing checks, 65 hash checks, 73 verify checks, 20 quotientd rows, 10 quotientd sig rows, 12 quotientd query rows, 4 quotientd sig query rows, 18 demo rows, 310 report rows, report regressions passed, 86 fmt examples, 218 fmt evals, 12 fmt goldens, 9 fmt refused, 15 fmttool checks, 34 json rows, 27 of 27 json refusal codes, 31 json fixes, 9 json usage/io checks, 6 mcp rows, 3 of 3 mcp negatives, 3 of 3 mcp tools, 1 of 1 mcp long line, 2 of 2 mcp stdio, 3 of 3 mcp cli equal, 5 of 5 skill checks, 5 of 5 skill quotes, 21 of 21 skill outputs, 3 of 3 skill negatives, 0 failures). Mutants: 9 of 9 KILLED (M1 to M3 in test/skilltool.c, M4 to M6 in skills/quotient-lang/SKILL.md, M7 in examples/skill/g1-transfer.lang, M8 in examples/skill/g2-utxo.lang, M9 in examples/skill/kit.txt). |
| S16 | A6: the token comparison. | DONE: serial gate EXIT 0 (81 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 218 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 8 footprint bad rows, 10 spine evals, 82 valid Wasm modules, 82 notrap Wasm modules, 4 Wasm refusals, 12 step exports, 30 footprint modules, 5559 differential cases with 0 mismatches, 1791 step runs, 27 ind rows, 82 nodetool modules, 2 nodetool malformed modules, 2 nodetool page-edge rows, 512 node integer encoding cases and 3 modules, 7 SHA-256 vectors, 146 BLS12-381 field checks, 109 curve checks, 32 pairing checks, 65 hash checks, 73 verify checks, 20 quotientd rows, 10 quotientd sig rows, 12 quotientd query rows, 4 quotientd sig query rows, 18 demo rows, 310 report rows, report regressions passed, 86 fmt examples, 218 fmt evals, 12 fmt goldens, 9 fmt refused, 15 fmttool checks, 34 json rows, 27 of 27 json refusal codes, 31 json fixes, 9 json usage/io checks, 6 mcp rows, 3 of 3 mcp negatives, 3 of 3 mcp tools, 1 of 1 mcp long line, 2 of 2 mcp stdio, 3 of 3 mcp cli equal, 5 of 5 skill checks, 5 of 5 skill quotes, 21 of 21 skill outputs, 4 of 4 skill negatives, 15 of 15 token report hashes, token estimate passed, review regressions passed, 0 failures). Mutants: 7 of 7 non-equivalent KILLED (M1 in test/tokcount.c, M2 and M3 in docs/TOKEN-BASELINE.md, M4b and M5 to M7 in Makefile; M4a guest G1 with --kit in Makefile EQUIVALENT). |
| S17 | T2: the ZK circuit IR, ported from zkml-lang (Q-R8 (a)). | DONE: serial gate EXIT 0 (82 examples, 30 parse refusals, 263 check refusals, 10 kit-only refusals, 218 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 8 footprint bad rows, 10 spine evals, 83 valid Wasm modules, 83 notrap Wasm modules, 4 Wasm refusals, 13 step exports, 31 footprint modules, 5788 differential cases with 0 mismatches, 1818 step runs, 27 ind rows, 83 nodetool modules, 2 nodetool malformed modules, 2 nodetool page-edge rows, 512 node integer encoding cases and 3 modules, 7 SHA-256 vectors, 146 BLS12-381 field checks, 109 curve checks, 32 pairing checks, 65 hash checks, 73 verify checks, 20 quotientd rows, 10 quotientd sig rows, 12 quotientd query rows, 4 quotientd sig query rows, 18 demo rows, 314 report rows, report regressions passed, 87 fmt examples, 218 fmt evals, 12 fmt goldens, 9 fmt refused, 15 fmttool checks, 34 json rows, 27 of 27 json refusal codes, 31 json fixes, 9 json usage/io checks, 6 mcp rows, 3 of 3 mcp negatives, 3 of 3 mcp tools, 1 of 1 mcp long line, 2 of 2 mcp stdio, 3 of 3 mcp cli equal, 5 of 5 skill checks, 5 of 5 skill quotes, 21 of 21 skill outputs, 4 of 4 skill negatives, 15 of 15 token report hashes, token estimate passed, 7 circuit goldens, 12 circuit refusals, 13 circuit usage checks, 2 circuit witness goldens, 2 circuit witness prefixes, 6 circuit witness refusals, 5 halo2 reader checks, 6 halo2 writer refusals, 77 fr vectors, 2 halo2 rows, 10 halo2 refusals, 4 halo2-check recipe checks, 6 plonky3 reader checks, 6 plonky3 writer refusals, 4 plonky3 render checks, 2 plonky3 rows, 10 plonky3 refusals, 4 plonky3-check recipe checks, 5 llzk rows, 3 llzk steps, 17 llzk refusals, review regressions passed, 0 failures). Mutants: 8 of 8 KILLED (M1 to M7 in src/circuit.c, M8 in src/main.c; cited from u6, no rerun, Q-S17-37 (a)). Offline (cited, Q-S17-38 (a)): `make halo2-check` 4 accepted and 8 rejected; `make plonky3-check` 2 accepted, 4 rejected and 0 warnings. |
| S18 | Policy normal forms (D1 sec 12, Q-R7 (a)). | DONE: serial gate EXIT 0 (85 examples, 30 parse refusals, 281 check refusals, 10 kit-only refusals, 266 evals, 8 step evals, 4 notrap modules, 11 notrap bad rows, 8 footprint bad rows, 10 spine evals, 86 valid Wasm modules, 86 notrap Wasm modules, 4 Wasm refusals, 13 step exports, 31 footprint modules, 6012 differential cases with 0 mismatches, 1818 step runs, 27 ind rows, 86 nodetool modules, 2 nodetool malformed modules, 2 nodetool page-edge rows, 512 node integer encoding cases and 3 modules, 7 SHA-256 vectors, 146 BLS12-381 field checks, 109 curve checks, 32 pairing checks, 65 hash checks, 73 verify checks, 20 quotientd rows, 10 quotientd sig rows, 12 quotientd query rows, 4 quotientd sig query rows, 18 demo rows, 323 report rows, report regressions passed, 90 fmt examples, 266 fmt evals, 12 fmt goldens, 9 fmt refused, 15 fmttool checks, 34 json rows, 27 of 27 json refusal codes, 31 json fixes, 9 json usage/io checks, 6 mcp rows, 3 of 3 mcp negatives, 3 of 3 mcp tools, 1 of 1 mcp long line, 2 of 2 mcp stdio, 3 of 3 mcp cli equal, 5 of 5 skill checks, 5 of 5 skill quotes, 21 of 21 skill outputs, 4 of 4 skill negatives, 15 of 15 token report hashes, token estimate passed, 7 circuit goldens, 12 circuit refusals, 13 circuit usage checks, 2 circuit witness goldens, 2 circuit witness prefixes, 6 circuit witness refusals, 5 halo2 reader checks, 6 halo2 writer refusals, 77 fr vectors, 2 halo2 rows, 10 halo2 refusals, 4 halo2-check recipe checks, 6 plonky3 reader checks, 6 plonky3 writer refusals, 4 plonky3 render checks, 2 plonky3 rows, 10 plonky3 refusals, 4 plonky3-check recipe checks, 5 llzk rows, 3 llzk steps, 17 llzk refusals, review regressions passed, 0 failures). Mutants: 26 of 26 KILLED (U2M1 to U2M10, U3M1 to U3M8 and U4M1 to U4M8 in src/front/check.c, src/front/front.c, src/front/json.c and domain/domain.lang; cited from u4, no rerun). |
| S19 | u1 review and rulings, u2 baseline at `050b1d4`, u3 arena fix (K10), u4 clause satisfaction (K9 (2)), u5 MCP `circuit`, u6 skill and 16 transcripts, u7 `SPEC.md`, `probe/CAPABILITY.md` (72 guard rows), `docs/STATUS.md`, `docs/VALIDATION.md` and JSON guides, u8 plan, README, AGENTS and final gate. | DONE. 85 examples, 281 check refusals, 271 evals, 271 fmt evals, 6013 differential cases with 0 mismatches, 323 report rows, 8 MCP rows, 4 of 4 tools, 11 of 11 MCP circuit checks, 5 skill checks, 5 quotes, 21 outputs and 4 negatives. The tests killed 24 of 24 mutants (u3 3 of 3, u4 9 of 9, u5 12 of 12). |

S3 mutants (12 rows; a serial `make -B check` for each mutant, then a
restore check and a serial gate): 11 KILLED, 1 EQUIVALENT.

| Mutant | Change | Result |
|---|---|---|
| PFIN-NONCOMM | `Pfin` is not in `bag_family` | KILLED: 3 FAIL rows (pfin-no-idem.lang and pfin-elim-no-idem.lang give TYPE_MISMATCH, and the message row) |
| PFIN-CLAUSE | `bag_clause` gives the `Bag` text at `Pfin` | KILLED: 1 FAIL row (the message row of pfin-no-idem.lang) |
| PFIN-IDEM-CELL | the boundary of `pfinIdem` at `~i` changes to `pIdemX` | KILLED: 369 FAIL rows (PATH_END in the domain at `pfinFold`) |
| IN-FOLD | `or` gives `b` on the right | KILLED: 369 FAIL rows (PATH_END in the domain at `orComm`) |
| L2-UNITL | one wrong path in `unionUnitL` | KILLED: 369 FAIL rows (PATH_END in the domain at `unionUnitL`) |
| L2-UNITR | one wrong path in `unionUnitR` | KILLED: 369 FAIL rows (PATH_END in the domain at `unionUnitR`) |
| L2-ASSOC | one wrong path in `unionAssoc` | KILLED: 369 FAIL rows (PATH_END in the domain at `unionAssoc`) |
| L2-COMM | one wrong path in `unionComm` | KILLED: 369 FAIL rows (PATH_END in the domain at `unionComm`) |
| L2-IDEM | one wrong path in `unionIdem` | KILLED: 369 FAIL rows (PATH_END in the domain at `unionIdem`) |
| KEY-FIRST-ORDER | `first_order_slot` admits `Asset` only | KILLED: 2 FAIL rows (sig-key-higher.lang gives exit 0, and its message row) |
| KEY-SPLICE-1 | no `key_after_key` call in `front_load` | KILLED: 4 FAIL rows (the footprint example and evals give NAME_UNKNOWN `Footprint`) |
| KEY-SPLICE-2 | no `key_after_key` call in `front_load_domain` | EQUIVALENT: exit 0, 0 FAIL rows; `langc` has no caller of `front_load_domain` (section 7, Q-S3-6 (a)) |

S4 mutants (15 rows; a serial `make -B check` for each mutant, then a
restore check and a serial gate): 14 KILLED, 1 EQUIVALENT.

| Mutant | Change | Result |
|---|---|---|
| AUTH-TRUNC | no `Trunc1` in `Authorized` | KILLED: 8 FAIL rows (TYPE_MISMATCH at the L5 lemma `authTxEq` in each program with the auth prelude) |
| AUTH-SPLICE-1 | no `auth_after_witness` call in `front_load` | KILLED: 8 FAIL rows (examples/authtx.lang and txid-authtx.lang give NAME_UNKNOWN `AuthTx`) |
| AUTH-SPLICE-2 | no `auth_after_witness` call in `front_load_domain` | EQUIVALENT: exit 0, 0 FAIL rows; `langc` has no caller of `front_load_domain` (section 7, as KEY-SPLICE-2, Q-S3-6 (a)) |
| L5-PATH | `authTxEq` applies `J` along the constant path at `witness x`, not along `p` | KILLED: 8 FAIL rows (TYPE_MISMATCH at `authTxEq`) |
| WITNESS-FIRST-ORDER | `first_order_slot` does not admit `Witness` | KILLED: 2 FAIL rows (witness-higher.lang gives exit 0, and its message row) |
| BODY-WITNESS | the `Body` check of law L5 is off | KILLED: 3 FAIL rows (body-has-witness.lang gives REFUSE_SIG, body-alias-witness.lang gives exit 0, and a message row) |
| TXID-TYPE | `program_type` admits each type of `txid` | KILLED: 4 FAIL rows (txid-reads-witness.lang and txid-authtx.lang give exit 0, and their message rows) |
| DIGEST-FIRST-ORDER | `first_order_slot` does not admit `Digest` | KILLED: 2 FAIL rows (digest-higher.lang gives exit 0, and its message row) |
| SIG-COMM | the check for a `Sig` slot with no `sigComm` is off | KILLED: 2 FAIL rows (sig-no-comm.lang gives exit 0, and its message row) |
| SIG-CLAUSE | the message of that check does not name `sigComm` or the commutative clause | KILLED: 1 FAIL row (the message row of sig-no-comm.lang) |
| AGG-SPLICE | no `agg_after_sig` call in `front_load` | KILLED: 4 FAIL rows (examples/agg.lang and its evals give NAME_UNKNOWN `agg`) |
| AGG-OP | the `aggOp` path is `sigMul (agg ys) (agg xs)` | KILLED: 9 FAIL rows (PATH_END at `aggOp` in each program with the agg prelude) |
| QC-QUORUM | `QC` has no quorum field | KILLED: 4 FAIL rows (examples/qc.lang and its evals give TYPE_INFER) |
| QC-SPLICE | no `qc_after_signs` call in `front_load` | KILLED: 4 FAIL rows (examples/qc.lang and its evals give NAME_UNKNOWN `QC`) |
| MEMPOOL-IN | the `AuthTx` equality of examples/authtx.lang compares the body of `x` with itself | KILLED: 6 FAIL rows (examples/authtx.lang and its `mempoolIn` rows) |

S5 mutants (8 rows; a serial `make -B check` for each mutant, then a
restore check and a serial gate): 8 KILLED.

| Mutant | Change | Result |
|---|---|---|
| IND-CONST-SKIP | `ind_meet` does not skip two constants that are not equal | KILLED: 1 FAIL row (the ind rows are not the rows of test/ind/expect.txt) |
| IND-PAIR-READS | `ind_pair` has no `reads a` x `writes b` half | KILLED: 1 FAIL row (the ind rows are not the rows of test/ind/expect.txt) |
| IND-CONST-NAME | `ind_const_same` compares two def names by name, not by value (Q-S5-33 (b)) | KILLED: 1 FAIL row (the ind rows are not the rows of test/ind/expect.txt) |
| IND-CLAUSE-SEEN | `ind_print` prints a clause again when it is equal to an earlier clause of its row | KILLED: 1 FAIL row (the ind rows are not the rows of test/ind/expect.txt) |
| FOOTPRINT-WITNESS | no `REFUSE_WITNESS_READ` for a footprint family that mentions `Witness` | KILLED: 4 FAIL rows (step-reads-witness.lang and step-reads-witness-alias.lang give exit 0; in the ind rows, step-reads-witness gives exit 0 and prints a row) |
| FOOTPRINT-SHAPE-CTORS | no `REFUSE_FOOTPRINT_SHAPE` for a family with a constructor count that is not 1 | KILLED: 1 FAIL row (footprint-shape-ctors.lang gives NAME_UNKNOWN for the pattern `Bal`, not REFUSE_FOOTPRINT_SHAPE) |
| BODY-SLOT-DEF | no `REFUSE_SIG` for a program def of `Body` with a footprint family (Q-S5-8 (a)) | KILLED: 2 FAIL rows (body-footprint.lang and body-footprint-before.lang give REFUSE_NAME, rule R4, not REFUSE_SIG) |
| KEYSPACE-CODOMAIN | no `REFUSE_KEYSPACE` for a key space with a codomain that is not `Key` (Q-S5-13 (a)) | KILLED: 1 FAIL row (keyspace-codomain.lang gives exit 0) |

## 13. Open items

- K1 D1 is in DESIGN.md as a digest only. A slice that needs a detail reads
  D1 again with the Claude Docs connector (DESIGN.md 4 gives the ids), and
  records the detail here. S2 (D1 sec 2 and 3, as built):
  `Value = Bag Asset`; `Balance = Asset -> Amount`; `[[ ]]v` is
  `valueBal`, a count by `valueCount`; `Delta` is the formal
  differences of `Value`, with the path `deltaEq` when
  `a + d = c + b`; `Balanced d` is a path to `deltaZero`; `+` on
  `Delta` is `deltaAdd` (section 4). S18 (D1 sec 12, as built): a
  policy is a point of the free bounded distributive lattice `Policy
  Owner`; its normal form is `polNorm`, a sorted antichain of sorted
  clauses; its address is `polAddr`, the Merkle root of the normal
  form; section 4 gives the privacy cost.
- K2 D1 marks these as not mechanized: the concat law (sec 1), `Balanced`
  (sec 3), `QC` (sec 4), the frame law (sec 7), the consensus colimit
  (sec 10), shards (sec 11), `FinMap` and `root` (sec 12). The checker of
  section 5 is the mechanization of the frame law for each program.
- K3 DONE (S10, S10b). SHA-256 (S10) and BLS12-381 (S10b) in C99 that TinyCC
  builds. BLS12-381 is own C99 in `node/bls12381.c` and `node/bls12381.h`
  (32-bit limbs for Fp, Fp2/Fp6/Fp12 tower, G1 and G2, optimal ate
  pairing, RFC 9380 SSWU hash-to-curve on `node/sha256.c`, min-pk PoP
  Verify; no external library; Q-S10b-1 (a), Q-S10b-2 (a)).
- K4 DONE (S10). The Wasm engine of `quotientd` (S10): an own C99 interpreter
  in `node/` for the MVP subset that `langc` emits (permit-lang Q-S0-1
  precedent, Q-S10-5 (a)).
- K5 DONE. S19 replaces the kit text in `SPEC.md` with the specification.
- K6 DONE (S2). The REFUSE_SIG table is the section 4 names (Q-S1-3
  (a)). The orbit-lang sample splice is gone from `src/front/front.c`
  (Q-S2-1 (a)). `domain/domain.lang` keeps the permit-lang 18deea2 kit
  names and adds `bagIsSet`, `bagFold`, `bagMap` and `Maybe`.
- K7 Kernel divergence (S2, Q-S2-7 (a)): `src/front/eval.c` differs
  from the permit-lang 18deea2 port by `conv_system_same`. The cover
  test of `conv_system` compares all pairs of branches in both
  directions, so its cost is exponential in the hcomp depth of
  `deltaExt` and `deltaAdd`. `conv_loop` tries `conv_system_same` (the
  same faces in the same order, and each pair of branches equal) first.
  A repin of the kernel must keep it.
- K8 OPEN. In-circuit verifier for `compose` (S17, Q-S17-3 (a)): `langc`
  `circuit --compose DEF` writes an aggregation record (first word `4`)
  with two `Valid` instances, public roots `r` and `r3`, one equality
  on `r2` and the assumption `rootInj`. S17 does not emit an in-circuit
  proof verifier; recursive proof verification stays open.
- K9 PARTIAL. Policy lemmas (Q-S18-4 (a), Q-S19-7 (a)).
  (1) OPEN. General completeness for a member `c` requires
  `polClauseVerify c (polClauseProof c a) = polRoot a`. S18 gives
  closed `refl` rows only.
  (2) DONE. For an expression `e`, if a clause verifies against
  `polAddr (peToPol e)` and satisfies `clauseSat`, the law
  `polClauseSat` gives `polSat Owner sat (peToPol e) = btrue` under O3.
  The lemma `peClauseSat` uses membership in `peNorm e` without O3.
  (3) OPEN. The retraction is `polReadback (polNorm p) = p`.
- K10 DONE. In S19 the check of the policy with 3 factors and 8
  clauses, `(a or b) and (c or d) and (e or f)`, fits in the 1 GiB
  arena (about 150 MiB RSS on an isolated single-policy `SpendPolicy`
  check without `PolicyExpr`, and 336.9 MiB RSS on the combined
  repository example `examples/policy-norm.lang` under `--kit check`;
  336.8 MiB for `eval eq3Factor`). The change is in the policy prelude
  (Q-S19-6 (a)).
- Foata decider soundness OPEN (Q-S7-4 (a)). `foataEq` decides trace
  equality operationally; its cubical soundness proof into `Path Trace`
  stays open.

## 14. Questions for the USER

The USER ruled Q-R1 to Q-R8 before S0 (2026-11-02, verbatim in section 1).
A slice that finds a new question adds it here as Q-Sn-m, with a
recommendation (a).

- Q-R1: R1 reading above. (a) accept.
  RULED: (a), USER 11-02 (pre-S0).
- Q-R2: Rectification verdicts X1 to X21. (a) accept as written.
  RULED: (a), USER 11-02 (pre-S0).
- Q-R3: Numbers (Balance uses N). (a) bounded u64 amounts with arithmetic
  typed as Maybe (overflow = abort value, never a trap); (b) arbitrary
  precision (allocation failure is then a runtime risk, so R0 needs a
  static size bound).
  RULED: (a), USER 11-02 (pre-S0).
- Q-R4: Canonical append (A1). (a) `c ++ [t]` only; fmt rewrites any
  append sugar; (b) `append t c` only.
  RULED: (a), USER 11-02 (pre-S0).
- Q-R5: Footprint form. (a) static key patterns per body type, so Ind is
  decidable at compile time; (b) footprints computed from the body value at
  run time.
  RULED: (a), USER 11-02 (pre-S0).
- Q-R6: QC (X15). (a) in v1 as a type with Pfin Node; (b) later slice.
  RULED: (a), USER 11-02 (pre-S0).
- Q-R7: Policy normal forms (D1 sec 12, free distributive lattice, address
  = hash of the normal form; privacy cost). (a) later slice; (b) v1.
  RULED: (a), USER 11-02 (pre-S0).
- Q-R8: Seed kit. (a) tcc-wasm (Wasm STF + C node + langc mcp); ZK circuit
  IR as a later slice that ports zkml-lang Circuit IR.
  RULED: (a), USER 11-02 (pre-S0).
- Q-S1-1: Node rows. Review on 2026-11-02 restored the Wasm execution
  and differential checks in S1: 33 modules, 1088 cases, 0 mismatches.
  The gate covers every example and both scalar IR fixtures. Node is a
  gate dependency. The three targets still come at S9 (T1 part 1).
- Q-S1-2: The scope of REFUSE_NOT_IN_DESIGN. A program has one opaque
  declaration form, `axiom`, and families come from domain/domain.lang
  only. (a) path 1: an X4 or X10 name is refused in each declaration form
  and binder; path 2: an axiom of a universe type whose name is not an
  admitted base sort is refused; each other axiom keeps REFUSE_AXIOM, so
  the ported fixtures keep their codes; (b) refuse each axiom and each
  program type definition whose name section 4 does not admit.
  Recommendation: (a).
- Q-S1-3: The REFUSE_SIG table of the kernel is the orbit-lang sample
  signature (`Member`, `Choice`, `Outcome`, `Group`, `Orbit`, `act`,
  `menu` and others), not a section 4 name. Fixtures of the port use it.
  (a) keep it until the slice that gives the first section 4 slot (S2
  or S4), which replaces it with section 4 rows; (b) cut it in S1.
  Recommendation: (a).
  RULED: (a), USER 11-02 (S2 STEP 0): S2 replaces the rows.
- Q-S1-4: The section 5.4 "list of field inequalities" for a key space
  with more than one argument. For `allow(a.o, a.s)` against
  `allow(b.o, b.s)` the test is `a.o != b.o` OR `a.s != b.s`. (a) store
  an AND of OR-clauses (`IndClause`); a one-argument space gives clauses
  with one literal each; (b) allow only one-argument key spaces.
  Recommendation: (a).
  RULED: (a), USER 11-02 (S2 STEP 0).
- Q-S1-5: The `Pfin` idempotence cell. (a) `midem : (s : Pfin A) -> m s s
  = s`, which uses only recursive fields and passes the quorum cell rule;
  (b) the singleton form `m (eta x) (eta x) = eta x`, which can hit
  REFUSE_CELL. Recommendation: (a).
  RULED: (a), USER 11-02 (S2 STEP 0).
- Q-S1-6: Field access in a pattern. Section 5.1 writes `b.input`, but the
  kernel has no `.` token. (a) add `.` only inside a pattern and lower it
  to `proj_app`; (b) write `utxo (input b)` and change the 5.1 example.
  Recommendation: (a).
  RULED: (a), USER 11-02 (S2 STEP 0).
- Q-S2-1: The orbit-lang sample in src/front/front.c (the Orbit family
  after `act`, the DAO prelude after `outcomeSet`; K6). (a) S2 removes
  the splice and drops or rewrites the 15 check rows and 5 examples that
  use it; a kernel code that would lose its last row gets a row with
  section 4 names; (b) keep the splice to a later slice.
  RULED: (a), USER 11-02 (S2).
  DONE (S2): the splice is gone. S2 drops 13 obsolete check rows,
  3 examples and 16 eval rows, and rewrites 9 REFUSE_SIG fixtures.
  Review keeps the standalone signature example, the OrbitN theorem
  in bagorbit.lang, and the independent PATH_END rows beta-critical
  and perm-member0-wrong. Only the final DAO section of bagorbit.lang
  needs the removed Orbit splice.
- Q-S2-2: The form of `Amount`. (a) a nominal builtin type that a guest
  can use, with `amountAdd` and `amountSub` that give `Maybe Amount`
  (`none` at overflow and at underflow), an `Amount` literal form, and
  eval and lower ops; (b) a domain alias of `Nat`.
  RULED: (a), USER 11-02 (S2).
- Q-S2-3: `Asset` is a program slot, and domain/domain.lang loads before
  the program. (a) after a program defines `Asset`, the front end splices
  the value prelude (`Value`, `Balance`, `[[ ]]v`, `Delta`, `neg`,
  `Balanced`), as the orbit sample did after `act`; (b) each domain
  definition takes the asset type as a parameter.
  RULED: (a), USER 11-02 (S2).
- Q-S2-4: The scope of `REFUSE_BAG_NONCOMM`. Fold and elim cases are
  positional. (a) a fold or elim out of `Bag` with a wrong count of cases
  gives `REFUSE_BAG_NONCOMM`; other families keep `TYPE_MISMATCH`; (b)
  tag the cases, so that only a missing `comm` case gives it.
  RULED: (a), USER 11-02 (S2).
- Q-S2-5: the equality on `Asset` for `[[ ]]v`. RULED (a) by the USER,
  2026-11-02: a C builtin `valueCount` (eval only, as `len`) counts with
  the conversion check of the evaluator. `check_sig` requires that the
  `Asset` slot is first-order data (no path constructor, no function).
- Q-S2-6: L8, `Balanced` is closed under `+`. RULED (a) by the USER,
  2026-11-02: the prelude builds `deltaAdd` (a nested fold) and the path
  `balancedAdd`.
- Q-S2-7: the cost of `conv_system` at `balancedAdd`. RULED (a) by the
  USER, 2026-11-02: the kernel fast path `conv_system_same` in
  `src/front/eval.c`. The all-pairs cover test of `conv_system` is
  exponential in the hcomp depth of `deltaExt` and `deltaAdd`. The fast
  path accepts a pair only when the cover test also accepts it.
  `ARENA_LIMIT_BYTES` stays 1 GiB (section 13 K7).
- Q-S3-1: the form of `in`. A count is not well-defined on `Pfin` (the
  idem cell gives `m s s = s`). (a) an eval-only C builtin, as S2
  `valueCount`, with a first-order element type; (b) a prelude fold out
  of `Pfin A` into a 2-valued semilattice by `or`, with an equality from
  the program; (c) (a) at `Pfin Key` only.
  RULED: (b), USER 11-02 (S3). No C builtin. Q-S3-3 gives the carrier.
- Q-S3-2: `Key` and `Footprint`. (a) after a program defines the slot
  `Key`, the front end splices `Footprint = Pfin Key`, as the value
  prelude follows `Asset`; the `Key` slot must be first-order data
  (REFUSE_SIG, as `Asset`); `reads`, `writes` and key patterns (Q-S1-4,
  Q-S1-6) stay at S5; (b) defer `Footprint` to S5; (c) a domain def
  `Footprint (K : Type 0)` with no splice.
  RULED: (a), USER 11-02 (S3).
  DONE (S3): `key_after_key` in src/front/front.c, the rows
  sig-key-higher.lang and footprint-no-key.lang, examples/footprint.lang.
- Q-S3-3: the carrier of `in`. RULED (a) by the USER, 2026-11-02:
  `Bool` is a reserved name of the kernel (src/front/check.c), and the
  repo has no `Bool`, no `or` and no isSet proof of a 2-valued type. So
  the carrier is the bit `Sum Unit Unit`, with the domain defs `bfalse`,
  `btrue` and `or` and the `or` laws by elim. `isSet (Sum Unit Unit)`
  comes from a generic `discreteIsSet` (Hedberg), a port of quorum-lang
  lib/prelude.lang. No C change. `Bool` stays reserved.
- Q-S3-4 and Q-S3-5: the S3 records give no question with these ids.
- Q-S3-6: the mutant KEY-SPLICE-2 (no key splice in `front_load_domain`)
  lives. `langc` has no caller of `front_load_domain`: the guest mode
  and `--kit` both call `front_load`, and `--kit` sets only the check
  mode. `front_load_domain` is shared seed code. RULED (a) by the USER,
  2026-11-03: keep the splice in `front_load_domain`, record
  KEY-SPLICE-2 as an equivalent mutant (no caller), no source change
  (section 7).
- Q-S4-1: the form of the witness truncation. RULED (a) by the USER,
  2026-11-03 (S4): `Authorized b = Trunc1 (Sigma Witness (fun w => Path
  bit (witnessOk b w) btrue))`. `Body` and `Witness` are first-order
  program slots, and `witnessOk : Body -> Witness -> bit` is a program
  def. DONE (S4): the auth prelude, examples/authtx.lang.
- Q-S4-2: how REFUSE_WITNESS_READ finds a read. RULED (a): by type. The
  `Body` slot must not mention `Witness`, `Authorized` or `AuthTx`;
  `txid` has the kernel type `Body -> Digest` (S5: `step : Body ->
  Eff`). DONE (S4): four REFUSE_WITNESS_READ rows (section 7).
- Q-S4-3: `Digest`. RULED (a): a first-order program slot, as `Key` is
  (REFUSE_SIG). O3 stays a named assumption. DONE (S4):
  digest-higher.lang.
- Q-S4-4: `agg` and the commutative `Sig`. RULED (a): `Sig` is a slot,
  the program gives the six monoid names, and the front end splices
  `agg` (`bagFold`) and `aggOp`. No `sigComm`, or a wrong one, gives
  REFUSE_BAG_NONCOMM. DONE (S4): examples/agg.lang, sig-no-comm.lang,
  sig-comm-wrong.lang.
- Q-S4-5: the threshold of `QC b`. RULED (a): a program bit `quorum :
  Pfin Node -> bit` in the `Sigma`, outside the truncation. DONE (S4):
  the QC prelude, examples/qc.lang.
- Q-S4-6: the program names of the splices. RULED (a): one SIG row
  each, of a new kind (`SIG_PROGRAM`) with a type that the kernel fixes.
  A wrong type gives a named refusal. DONE (S4): section 4.
- Q-S4-7: the L5 law. RULED (a): the prelude lemma `authTxEq : (x y :
  AuthTx) -> Path Body (witness x) (witness y) -> Path AuthTx x y`; (b)
  `authSame` if the kernel has no Sigma eta. DONE (S4) as (a).
- Q-S4-8: the order of the build units. RULED (a): u2 the auth prelude,
  L5, REFUSE_WITNESS_READ and `Mempool`; u3 `Digest` and `txid`; u4
  `Sig` and `agg`; u5 `QC`; u6 this plan, the docs and the mutants; u7
  the close.
- Q-S8-1: the form of `FinMap`. RULED (a) by the USER, 2026-11-07 (S8
  u2): a prelude HIT with its generators, with the path generators
  `fmOver` and `fmComm`. DONE (S8 u3): the Store FinMap prelude and the
  lookup.
- Q-S8-2: `State` and the store. RULED (a) by the USER, 2026-11-07 (S8
  u2): `State` stays `Key -> Val`. The bridge is `storeState`, with the
  SIG_PROGRAM row `valZero : Val`. DONE (S8 u4).
- Q-S8-3: `root` and the inclusion proof. RULED (b) by the USER,
  2026-11-07 (S8 u2): a Merkle fold over `canon`. DONE (S8 u5):
  examples/merkle.lang.
- Q-S8-4: the form of O1. RULED (a) by the USER, 2026-11-07 (S8 u2): the
  kernel assumption row `rootInj`. DONE (S8 u8): `langc check --json` of
  examples/valid.lang lists `rootInj` in `axioms`.
- Q-S8-5: the key order for `canon`. RULED (a) by the USER, 2026-11-07
  (S8 u2): the key prelude generates `keyLe`; the SIG_PROGRAM row
  `outRefLe` gives the order of `OutRef`. DONE (S8 u4, u7).
- Q-S8-6: the place of the UTxO prelude and the equality of `OutRef`.
  RULED (a) by the USER, 2026-11-07 (S8 u2): the front end splices the
  UTxO prelude after the program defs of `OutRef` and `Output`; the
  SIG_PROGRAM row `outRefEq`. DONE (S8 u7): examples/utxo.lang.
- Q-S8-7: the Merkle shape. RULED (a) by the USER, 2026-11-07 (S8 u2): a
  right spine over `canon`. DONE (S8 u5).
- Q-S8-8: inclusion soundness. RULED (b) by the USER, 2026-11-07 (S8
  u2): S8 proves inclusion soundness, and O3 becomes kernel assumption
  rows. DONE (S8 u6).
- Q-S8-9: `natLe` on open terms. RULED (a) by the USER, 2026-11-08 (S8
  u4d): eval.c gets `nat_le_open`, because the core `natLe` did not
  reduce on open terms. DONE (S8 u4d).
- Q-S8-10: the `OutRef` lemmas. RULED (a) by the USER, 2026-11-09 (S8
  u7): four SIG_PROGRAM rows `outRefEqSound`, `outRefEqRefl`,
  `outRefLeFlip` and `outRefLeTrans`, with the types of the `Key`
  lemmas. The program gives the proofs; check.c checks their types. DONE
  (S8 u7).
- Q-S8-11: the spend. RULED (a) by the USER, 2026-11-09 (S8 u7): the
  spend goes through `canon`. A list function removes the entry at the
  spent ref, and a fold makes the UTxO again. There is no new HIT
  generator. DONE (S8 u7): `utxoSpend`.
- Q-S8-12: the kernel cost of `storeRoot` at a neutral store. RULED (a)
  by the USER, 2026-11-10 (S8 u8): a lazy unfold in the kernel. The
  kernel does not unfold a def head at a neutral argument before
  conversion needs it. DONE (S8 u8): three kernel fixes in eval.c and
  check.c.
- Q-S9-0: the S9 base. RULED (a) by the USER, 2026-11-10 (S9): the base
  of S9 is the USER commit 8b0f52a (the S8 commit).
- Q-S9-1: the step values. RULED (a) by the USER, 2026-11-10 (S9): a
  static buffer in memory 0 holds the `reads` and `writes` values. The
  export gives the flag 1 or 0 (N3). The module has no import.
- Q-S9-2: the module form. RULED (a) by the USER, 2026-11-10 (S9): one
  module for each program, with one export `step_<Family>` for each body
  family.
- Q-S9-3: the footprint record. RULED (a) by the USER, 2026-11-10 (S9):
  the custom section `quotient.footprint` holds the footprints and the
  `Ind` matrix. notraptool accepts this name, and a verb prints the
  section.
- Q-S9-4: the run rows. RULED (a) by the USER, 2026-11-10 (S9):
  test/run-wasm.mjs gets the step call. The expected values come from
  `langc eval`.
- Q-S9-5: the step form of eval. RULED (a) by the USER, 2026-11-10 (S9):
  `langc eval FILE step_<Family> FIELDS READS` prints the flag and the
  write values.
- Q-S9-6: the buffer forms of the IR. RULED (a) by the USER, 2026-11-10
  (S9): src/ir.h gets the expression `buffer word K` and the statement
  `buffer word K := expr`, with a static word number K. src/wasm.c gets
  2 cases (a kit delta of the shared header).
- Q-S9-7: the place of the buffer. RULED (a) by the USER, 2026-11-10
  (S9): the buffer starts at address 0 of memory 0. A step entry sets
  the heap pointer to the end of the buffer; an old entry sets it to 0.
- Q-S9-8: the slot order. RULED (a) by the USER, 2026-11-10 (S9): reads
  first. Read slot I is word I, and write slot J is word R + J.
- Q-S9-9: a write with no set. RULED (a) by the USER, 2026-11-10 (S9):
  the module stores nothing for it, and eval prints `-`.
- Q-S9-10: a step with no code. RULED (a) by the USER, 2026-11-10 (S9):
  REFUSE_LOWER on the module.
- Q-S9-11: a Size value in a step. RULED (a) by the USER, 2026-11-10
  (S9): a Size value is one opaque u64 word. A Size constructor in a
  step is REFUSE_LOWER.
- Q-S9-12: a module that refuses. RULED (a) by the USER, 2026-11-10
  (S9): the module leaves the Wasm rows of the gate.
- Q-S9-13: a Size argument of eval. RULED (a) by the USER, 2026-11-11
  (S9): a decimal count from 0 to 65535. A larger value gives EVAL_ARGS.
- Q-S9-14: the argument count of eval. RULED (a) by the USER, 2026-11-11
  (S9): a wrong number of arguments of the step form gives EVAL_ARGS
  with exit 2.
- Q-S9-15: the u2 stand-ins. RULED (a) by the USER, 2026-11-11 (S9): the
  stand-in mutants m2 and m3b of the u2 run stay.
- Q-S9-16: the heap reset. RULED (a) by the USER, 2026-11-11 (S9): the
  heap reset of a step entry is u3 work.
- Q-S9-17: the pages of memory 0. RULED (a) by the USER, 2026-11-11
  (S9): the largest buffer_words + heap_words of an entry gives the
  pages (at least 1 page; the minimum is the maximum).
- Q-S9-18: the export row. RULED (a) by the USER, 2026-11-11 (S9): each
  step module that builds in the Wasm loop gets the wasm-objdump row.
- Q-S9-19: the u3 run. RULED (yes) by the USER, 2026-11-11 (S9): one u3
  gate and one u3 mutant run in one chain.
- Q-S9-20: the offset mutants. RULED (a) by the USER, 2026-11-11 (S9): a
  golden disassembly (test/ir/step.wasm.txt) kills the wasm.c offset
  mutants.
- Q-S9-21: a def with the name `memory`. RULED (a) by the USER,
  2026-11-11 (S9): REFUSE_LOWER on a step module that has this def.
- Q-S9-22: the memory export. RULED (a) by the USER, 2026-11-11 (S9):
  each step module exports `memory`. The step mark is in src/ir.h (a kit
  delta of the shared header).
- Q-S9-23: the pages row. RULED (a) by the USER, 2026-11-11 (S9): one
  new test/ir step module needs 2 pages. The step export row compares
  the pages of a module with the expected number.
- Q-S9-24: the u4 mutants. RULED (a) by the USER, 2026-11-11 (S9): 3
  more mutants (the kind of a function export, the memory limits,
  has_step always 1) and one module with no step entry in the mini.
- Q-S9-25: the footprint layout. RULED (a) by the USER, 2026-11-11 (S9):
  the layout of `quotient.footprint` is binary and structured (section
  8.2).
- Q-S9-26: the footprint verb. RULED (a) by the USER, 2026-11-11 (S9):
  `langc footprint MODULE.wasm` prints the section.
- Q-S9-27: the modules with the section. RULED (a) by the USER,
  2026-11-11 (S9): each module of a program with 1 or more footprint
  families gets the section. A module with no family keeps its bytes.
- Q-S9-28: the custom bad row. RULED (a) by the USER, 2026-11-11 (S9):
  the bad row is test/notrap/bad/custom-other.wat (`wat2wasm
  --enable-annotations`).
- Q-S9-29: the buffer words in the IR text. RULED (a) by the USER,
  2026-11-11 (S9): the `func` line of each step entry gives `N buffer
  words`.
- Q-S9-30: the IR header item. RULED (a) by the USER, 2026-11-11 (S9):
  section 8.2 records the kit delta of src/ir.h.
- Q-S9-31: the kind byte of a pattern operand. RULED (a) by the USER,
  2026-11-11 (S9): 0 a field, 1 a Nat, 2 a closed def.
- Q-S9-32: the count of footprint sections. RULED (a) by the USER,
  2026-11-11 (S9): notraptool accepts at most one `quotient.footprint`
  section, at each place.
- Q-S9-33: the kind byte of an Ind operand. RULED (a) by the USER,
  2026-11-11 (S9): 0 a field of a, 1 a Nat, 2 a closed def, 3 a field of
  b.
- Q-S9-34: an ind-if row. RULED (a) by the USER, 2026-11-11 (S9): the
  row writes the clause count, then the clauses that `langc ind` prints.
- Q-S9-35: the case line of a step run. RULED (a) by the USER,
  2026-11-11 (S9): `@N step_X F1..Fk R1..Rr`. The host fills each write
  word with the poison word 0xA5A5A5A5A5A5A5A5 and prints `-` for it. A
  flag 0 with a changed write word prints `0 dirty`.
- Q-S9-36: the grid step cases. RULED (a) by the USER, 2026-11-11 (S9):
  grid.awk gives the values 0, 1 and 2 for each field and read slot,
  with a cap for each entry.
- Q-S9-37: the pair row. RULED (a) by the USER, 2026-11-11 (S9): one row
  on test/ir/step.lang runs 2 Pay steps on 4 accounts in each order and
  wants equal end states.
- Q-S9-38: the read count. RULED (a) by the USER, 2026-11-11 (S9): the
  IR printer adds `R reads` to the `func` line of a step entry, and
  grid.awk takes R from it.
- Q-S9-39: the dirty row. RULED (a) by the USER, 2026-11-11 (S9): a
  hand-written module (test/ir/step-dirty.wat) and one gate row.
  run-wasm.mjs must print `0 dirty` for it.
- Q-S9-40: the notrap wasm row. RULED (a) by the USER, 2026-11-11 (S9):
  notraptool checks each valid module of the Wasm loop (the count line
  `notrap wasm modules: N checked`).
- Q-S9-41: 2 notraptool checks. RULED (a) by the USER, 2026-11-11 (S9):
  an import section gives `an import`, and a memory count above 1 gives
  `a second memory`. Each check has a bad row and a mutant.
- Q-S9-42: the footprint checks. RULED (a) by the USER, 2026-11-11 (S9):
  each of the 5 bad-module checks of `langc footprint` gets a bad
  module, a gate row and a mutant.
- Q-S9-43: the footprint bad modules. RULED (a) by the USER, 2026-11-12
  (S9): text rows in test/footprint/bad.txt. The gate writes each module
  with printf and wants exit 1 and FOOTPRINT.
- Q-S9-44: the u6 names. RULED (a) by the USER, 2026-11-12 (S9): the
  count lines `notrap wasm modules: N checked` and `footprint bad rows:
  5 checked`. u6 removes the footprint-only notraptool call of the Wasm
  loop.
- Q-S9-45: the u6 mutants. RULED (a) by the USER, 2026-11-12 (S9): 8
  mutants (the 2 notraptool checks, the 5 footprint checks and the
  notrap wasm row).
- Q-S9-46: the kill of the notrap wasm row mutant. RULED (a) by the
  USER, 2026-11-12 (S9): a row script runs the row on 2 bad modules and
  must give 2 FAIL rows.
- Q-S9-47: the u6 docs. RULED (a) by the USER, 2026-11-12 (S9): no u6
  docs edit. The S9 row of section 12 records u6.
- Q-S9-48: the close mutant run. RULED (a) by the USER, 2026-11-12 (S9):
  the union of the mutant rows of the S9 units. Each old string comes
  again from the current text with a count check of 1.
- Q-S9-49: the S9 docs. RULED (a) by the USER, 2026-11-12 (S9): the S8
  form (the Status, the S9 row of section 12, N5 and these rows). The
  section 8.2 text stays.
- Q-S9-50: the close chain. RULED (a) by the USER, 2026-11-12 (S9): one
  close gate, then the close mutant run only on EXIT 0 and no FAIL row.
- Q-S10-1: the slice split. RULED (b) by the USER, 2026-11-12 (S10): two
  slices. S10 has the Wasm engine, SHA-256, the state, the mempool, the
  query answers, the N6 refusals `rejected malformed` and `rejected
  badWitness`, and the demo E1 to E6. S10b has BLS12-381 and `rejected
  badSig`. S11 to S17 keep their numbers.
- Q-S10-2: the node form. RULED (a) by the USER, 2026-11-12 (S10): a
  batch CLI, `quotientd`, with the verbs `run`, `merge` and `query`: one
  row for each step, and the gate compares the rows with `langc eval`.
  No daemon.
- Q-S10-3: the node place. RULED (a) by the USER, 2026-11-12 (S10): the
  directory `node/`. The Makefile target `build` gives `build/quotientd`
  (tcc -Wall -Werror). The node tests are C tools and text rows.
- Q-S10-4: the demo form. RULED (a) by the USER, 2026-11-12 (S10): one
  file `examples/demo/eN.lang` for each E row, with gate rows. E5 is a
  `langc` check refusal row. Q-S10-41 gives the verb of each E row.
- Q-S10-5: the engine. RULED (a) by the USER, 2026-11-12 (S10): a copy
  of the permit-lang files `host/engine.[ch]` and `host/wasmread.[ch]`
  in `node/`, without the host import table and the data segments
  (quotient emits neither).
- Q-S10-6: SHA-256. RULED (a) by the USER, 2026-11-12 (S10): a copy of
  the permit-lang files `host/sha256.[ch]` in `node/`, with the FIPS
  180-4 vectors and mutant rows.
- Q-S10-7: the engine oracle. RULED (a) by the USER, 2026-11-12 (S10):
  node only. The engine rows must be byte-equal to the
  `test/run-wasm.mjs` rows for each step export of the gate.
- Q-S10-8: the C case runner. RULED (a) by the USER, 2026-11-12 (S10):
  `test/nodetool.c` gives `build/nodetool` (the permit-lang
  `test/enginetool.c` form).
- Q-S10-9: the input of the runner. RULED (a) by the USER, 2026-11-12
  (S10): `build/nodetool FILE -` reads the `cases.txt` lines of
  `test/run-wasm.mjs` on stdin and prints the `run-wasm.mjs` rows.
- Q-S10-10: the engine gate row. RULED (a) by the USER, 2026-11-12
  (S10): it is in the grid loop of `test/gate.sh`: nodetool writes a
  second file from the same `cases.txt`, a cmp miss is one FAIL row, and
  one count line gives the C engine rows.
- Q-S10-11: the truncated module row. RULED (a) by the USER, 2026-11-12
  (S10): one truncated step module gives exactly `rejected malformed`
  from nodetool.
- Q-S10-12: the LEB row. RULED (a) by the USER, 2026-11-12 (S10): one
  more gate row: a section size LEB written as 6 bytes gives exactly
  `rejected malformed` (a u32 LEB has 5 bytes at most).
- Q-S10-13: the memory bound rows. RULED (a) by the USER, 2026-11-12
  (S10): 2 more gate rows: a step line `@8192` gives exit 0 (the last
  word, at address 65528) and a step line `@8193` gives exit 1 (a word
  at address 65536).
- Q-S10-14: the u3 scope. RULED (a) by the USER, 2026-11-14 (S10): u3 is
  SHA-256 only. The txid and the E6 check move to u4, and
  `node/quotientd.c` starts in u4 (this changes the Q-S10-8 text).
- Q-S10-15: the FIPS 180-4 vector runner. RULED (a) by the USER,
  2026-11-14 (S10): `test/shatool.c`, a copy of the permit-lang file,
  gives `build/shatool`. One gate row prints `sha256 vectors: 7
  checked`.
- Q-S10-16: the start state. RULED (a) by the USER, 2026-11-14 (S10):
  the start state of `quotientd run` is empty. A read of a key that no
  step wrote gives the word 0. Only steps set keys.
- Q-S10-17: the run row. RULED (a) by the USER, 2026-11-14 (S10): one
  row for each step: the 64-hex txid, then `applied F W1..Wk`,
  `nothing`, `rejected malformed` (txid `-`) or `rejected badWitness`.
  The gate cuts the txid column for the compare with `langc eval`.
- Q-S10-18: the txid. RULED (a) by the USER, 2026-11-14 (S10): SHA-256
  of the family name bytes, one 0 byte, then each body field as an
  8-byte little-endian word in the export parameter order. The witness
  words are not an input (L5).
- Q-S10-19: the witness words. RULED (a) by the USER, 2026-11-14 (S10):
  they follow a `|` on a TRACE line. If langc emits a witness check
  export, the node calls it with the body and witness words, and the
  result 0 gives `rejected badWitness`.
- Q-S10-20: the pair verdict. RULED (a) by the USER, 2026-11-20 (S10): a
  new verb, `quotientd ind MODULE.wasm TRACE`, with no state and no
  call: one row for each pair of adjacent TRACE lines, `TXID1 TXID2 ind`
  or `TXID1 TXID2 dep`. A pair with a bad line gives `- rejected
  malformed`.
- Q-S10-21: footprint section version 2. RULED (a) by the USER,
  2026-11-14 (S10): each family record of `quotient.footprint` holds the
  field count and the field names in the export parameter order. The
  node gets the parameter position of a field by its name.
- Q-S10-22: the kind 2 operand. RULED (a) by the USER, 2026-11-14 (S10):
  in version 2 it holds the def name, then the uleb numeral of the def.
  langc refuses a footprint def that is not a closed Nat numeral.
- Q-S10-23: the count of footprint sections in the node. RULED (a) by
  the USER, 2026-11-14 (S10): 2 or more `quotient.footprint` sections
  give `- rejected malformed`, as in langc and notraptool (Q-S9-32).
- Q-S10-24: the Size bound. RULED (a) by the USER, 2026-11-20 (S10): a
  field word above 65535 gives `- rejected malformed`, as `langc eval`
  refuses it. Held until Q-S10-25: the footprint section had no field
  types.
- Q-S10-25: the source of the Size bound. RULED (a) by the USER,
  2026-11-20 (S10): the node gets the Size bound from the field types.
  Footprint section version 3 holds a type byte for each field.
- Q-S10-26: the type byte of the other field types. RULED (a) by the
  USER, 2026-11-20 (S10): a field with a type that is not Nat, Size,
  Flag or Amount gets the type byte 4.
- Q-S10-27: a `-` token. RULED (a) by the USER, 2026-11-22 (S10): a
  token with `-` is not a word of a TRACE line: the node gives `-
  rejected malformed` (`run` and `ind`).
- Q-S10-28: the 2 stale langc mutant rows. RULED (a) by the USER,
  2026-11-23 (S10): the u4 rows m1 and m4 had the version 2 text. Each
  row gets a port to the version 3 text.
- Q-S10-29: the 3 langc mutant survivors. RULED (a) by the USER,
  2026-11-24 (S10): the 3 survivors of the u4 langc mutant run get gate
  rows.
- Q-S10-30: the verb merge. RULED (a) by the USER, 2026-11-25 (S10):
  `quotientd merge MODULE.wasm POOL1 POOL2`: each POOL is a TRACE file.
  The node prints one row `TXID LINE` for each distinct txid, in the
  order of the txid. For a repeated txid the node keeps the line that is
  least in byte order.
- Q-S10-31: the verb query. RULED (a) by the USER, 2026-11-25 (S10):
  `quotientd query MODULE.wasm TRACE KEY`: the node applies the trace
  and prints one row, the word at KEY or `nothing`. An absent key reads
  0 (Q-S10-16).
- Q-S10-32: the merge check. RULED (a) by the USER, 2026-11-25 (S10):
  `langc eval` of a Pfin union prints a term with no sort and no dedup,
  so it gives no rows. The check is a hand rows file,
  `test/node/NAME-merge.txt`.
- Q-S10-33: a bad POOL line. RULED (a) by the USER, 2026-11-25 (S10):
  merge exits 1 with no rows and one stderr line. A pool with a bad line
  is not a set, and stdout is the same for the 2 orders of the pools.
- Q-S10-34: the KEY of the verb query. RULED (a) by the USER, 2026-11-25
  (S10): the KEY is the SPACE word and n argument words: `quotientd
  query MODULE.wasm TRACE SPACE A1 .. An`. The node parses each key word
  as it parses a step field word.
- Q-S10-35: the check of the verb query. RULED (a) by the USER,
  2026-11-25 (S10): a hand rows file, `test/node/NAME-query.txt` (the
  Q-S10-32 form). No `langc eval` check and no src edit.
- Q-S10-36: the merge gate rows. RULED (a) by the USER, 2026-11-25
  (S10): they are for NAME bound: 2 pool files in `test/node`, the rows
  `test/node/bound-merge.txt` and an empty `bound-merge.err`. The gate
  runs the 2 orders of the pools.
- Q-S10-37: the KEY of a query gate row. RULED (a) by the USER,
  2026-11-25 (S10): each line of `test/node/NAME-query.txt` is `TRACE
  SPACE A1 .. An ANSWER`. The gate runs the verb query with all the
  words but the last.
- Q-S10-38: a bad KEY word. RULED (a) by the USER, 2026-11-25 (S10): it
  stays a data error (the Q-S10-33 form): one stderr line and no row.
  The gate has an inline bad KEY check.
- Q-S10-39: the flag 0 query case. RULED (a) by the USER, 2026-11-25
  (S10): one row in `test/node/trace-query.txt` with the ANSWER
  `nothing` (bound.lang has no flag 0 step).
- Q-S10-40: the merge order key. RULED (a) by the USER, 2026-11-25
  (S10): a gate row with a byte-order tie: `test/node/bound-pool4.steps`
  holds one line that has the txid of a pool 1 line and is less in byte
  order.
- Q-S10-41: the E row verbs. RULED (a) by the USER, 2026-11-26 (S10):
  each E row uses the verb that fits it. For example, E1 is a langc
  check and a `quotientd run` of the 2 orders (the same state bytes),
  and E2 is a `quotientd run` (the second step gives `nothing`).
- Q-S10-42: the badWitness row. RULED (a) by the USER, 2026-11-26 (S10):
  u7 adds a node row: a step with a bad witness gives `rejected
  badWitness`, with a gate row and a mutant row. `rejected badSig` stays
  in S10b.
- Q-S10-43: the badWitness check. RULED (a) by the USER, 2026-11-26
  (S10): the node had no witness check and langc emitted no witnessOk
  export. u7 adds a langc build edit: a program that defines witnessOk
  exports it.
- Q-S10-44: E4. RULED (a) by the USER, 2026-11-26 (S10): E4 is
  `examples/demo/e4.lang` as staged: `examples/valid.lang` in the Utxo
  names. E4 shows compose.
- Q-S10-45: the witnessOk export form. RULED (a) by the USER, 2026-11-26
  (S10): when the program defines witnessOk, langc emits one export
  `witnessOk_<Family>` for each step family. The parameters are the
  fields of the family constructor, then the Witness words. The result
  is one 0/1 word.
- Q-S10-46: the witness word count. RULED (a) by the USER, 2026-11-26
  (S10): on a module that exports witnessOk, a TRACE line with a witness
  word count that is not the Witness arity gives `- rejected malformed`
  (the rule of a field count miss).
- Q-S10-47: a module with no witnessOk export. RULED (a) by the USER,
  2026-11-26 (S10): no witness call: the node does not check the words
  after `|`.
- Q-S10-48: the witnessOk cases of the gate differential. RULED (a) by
  the USER, 2026-11-29 (S10): the u7 gate differential runs the grid.awk
  cases of the `witnessOk_<Family>` exports. `langc --kit eval` had no
  witnessOk form: it gets a `witnessOk_<Family>` form.
- Q-S10-49: the big words of the witnessOk grid cases. RULED (a) by the
  USER, 2026-11-29 (S10): the u7 gate differential had 848 mismatches on
  step-auth.lang: grid.awk gave the `witnessOk_<Family>` slots the big
  words (4294967295 and up), and `langc --kit eval` refuses such a word
  for a Size. The fix is an edit of `test/grid.awk`.
- Q-S10-50: the N6 mark at the S10 close. RULED (a) by the USER,
  2026-11-29 (S10): the split mark `S10 DONE (malformed, badWitness),
  S10b (badSig)`.
- Q-S10-51: the `ind` row of a bad witness line. RULED (b) by the USER,
  2026-11-29 (S10): a fix in u8: `quotientd ind` prints `- rejected
  badWitness` for that line, with a gate row and a mutant row before the
  close gate. Q-S10-56 corrects the premise.
- Q-S10-52: the E4 gate row. RULED (a) by the USER, 2026-11-29 (S10): E4
  stays with the `langc --kit check` gate row only: `e4.lang` has no
  step, thus no TRACE can run.
- Q-S10-53: the `-N` word of nodetool. RULED (a) by the USER, 2026-11-29
  (S10): no edit: `test/nodetool.c` reads `-N` as a word mod 2^64, equal
  to `test/run-wasm.mjs` (the tool reads case lines, not TRACE lines).
  quotientd refuses a `-` token (Q-S10-27).
- Q-S10-54: the SPEC.md text for S10. RULED (a) by the USER, 2026-11-29
  (S10): no SPEC.md edit at the S10 close.
- Q-S10-55: the other docs. RULED (a) by the USER, 2026-11-29 (S10): the
  S10 close (and S10b close, Q-S10b-26 (a); S11 close, Q-S11-28 (a);
  S12 close, Q-S12-5 (a); S13 close, Q-S13-5 (a); S14 close, Q-S14-11
  (a); S15 close, Q-S15-4 (a); S16 close, Q-S16-5 (a)) edits
  docs/PLAN.md only. SPEC.md, docs/STATUS.md and docs/VALIDATION.md stay
  behind for S19 (S11 u5 added docs/REPORT-JSON.md; S13 u4 added
  docs/CHECK-JSON.md; S14 u4 added docs/MCP.md; S15 u3 added
  skills/quotient-lang/SKILL.md; S15 u4 updated AGENTS.md and README.md
  to S15; S16 u3 added docs/TOKEN-BASELINE.md; S16 u4 updated AGENTS.md
  and README.md to S16).
- Q-S10-56: the witness call of `ind`. RULED (a) by the USER, 2026-11-29
  (S10): the premise of Q-S10-51 was wrong: `quotientd ind` made no
  call, thus a bad witness line was a good line for ind. ind calls only
  the witness export of each good line (no state, no step call). `run`
  and `ind` share the one witness test. An engine refusal of the witness
  call gives `- rejected malformed` and a stderr line, as in `run`.
- Q-S10-57: an ind pair with 2 bad lines. RULED (a) by the USER,
  2026-11-29 (S10): a pair with one malformed line and one bad witness
  line gives `- rejected malformed`.
- Q-S10-58: the stderr of ind for a bad witness line. RULED (a) by the
  USER, 2026-11-29 (S10): ind writes no stderr line for a bad witness
  line, as `run`.
- Q-S10b-1: the BLS12-381 source. RULED (a) by the USER, 2026-12-01
  (S10b): own C99 in `node/bls12381.c` and `node/bls12381.h` (32-bit
  limbs for Fp, Fp2/Fp6/Fp12 tower, G1 and G2, optimal ate pairing, and
  RFC 9380 SSWU hash-to-curve on `node/sha256.c`, with no external
  library).
- Q-S10b-2: the ciphersuite. RULED (a) by the USER, 2026-12-01 (S10b):
  minimal-pubkey-size with proof of possession (G1 48-byte key, G2
  96-byte signature, `BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_`); the
  node runs Verify (KeyValidate then CoreVerify with the POP DST), and
  PopVerify waits for O2.
- Q-S10b-3: the signed trace line. RULED (a) by the USER, 2026-12-01
  (S10b): the trace line carries the key and signature, and the signed
  message is the line bytes without the signature; a verify failure
  prints `- rejected badSig` and the run continues, while a pass hands
  the key to the guest so the node stays generic.
- Q-S10b-4: aggregation scope. RULED (a) by the USER, 2026-12-01 (S10b):
  S10b does one signature verify per line and `rejected badSig`; O2
  stays open (at the latest for the S15 G4 "BLS quorum" example), and
  the PoP ciphersuite keeps the bytes the same when O2 comes.
- Q-S10b-5: which lines need a signature. RULED (a) by the USER,
  2026-12-01 (S10b): only a family whose module exports `keyOk_<Family>`
  requires a signature (the `witnessOk_<Family>` form, no footprint
  change), so the S10 rows and demo E1 to E6 stay true (Q-S10-4 (a)).
- Q-S10b-6: the test vector sources. RULED (a) by the USER, 2026-12-01
  (S10b): RFC 9380 Appendix J.10.1 and K.1 for hash-to-curve, and
  `ethereum/bls12-381-tests` sign and verify cases (min-pk, POP DST)
  copied into `test/node` after a license check.
- Q-S10b-7: the gate time cap. CLOSED by measurement, 2026-12-02 (S10b):
  no BLS12-381 gate row exceeds 10 s in tcc (one pairing 0.1025 s,
  CoreVerify 0.1857 s, u4 blstool 3.06 s, u6 blstool 5.36 s, u6 sig mini
  6.79 s), so no cap is needed.
- Q-S10b-8: the signed line syntax. RULED (a) by the USER, 2026-12-01
  (S10b): `step_<Family> F1..Fk [| W1..Wm] pk:<96 hex> sig:<192 hex>`
  with lowercase hex compressed points; the message runs from byte 0
  through the last byte of the `pk` token; bad hex gives `- rejected
  malformed` and failed Verify gives `- rejected badSig`.
- Q-S10b-9: the key ownership check. RULED (a) by the USER, 2026-12-01
  (S10b): after Verify passes, the node calls `keyOk_<Family>(F1..Fk,
  K1..K6)` with the 48 key bytes as 6 big-endian words; flag 0 gives `-
  rejected badKey` and the step export stays unchanged.
- Q-S10b-10: the Fp2 square root. RULED (a) by the USER, 2026-12-01
  (S10b): Algorithm 9 of eprint 2012/685 (p = 3 mod 4), with the result
  accepted only when `x*x == a`.
- Q-S10b-11: the field check values. RULED (a) by the USER, 2026-12-01
  (S10b): `build/blstool` checks Fp and Fp2 with published constants
  only (p from RFC 9380 8.8.1, generators from pairing-friendly-curves
  4.2.1, Z = -(2 + u) from RFC 9380 8.8.2) plus curve, sqrt, ring and
  carry identities.
- Q-S10b-12: the u3 curve checks. RULED (a) by the USER, 2026-12-01
  (S10b): group identities in `blstool` ([r]G = O, doubling, addition,
  negation, identity) plus the Appendix D.1 generator bytes of
  draft-irtf-cfrg-pairing-friendly-curves-16, with no derived point
  tables.
- Q-S10b-13: the subgroup check. RULED (a) by the USER, 2026-12-01
  (S10b): naive [r]P = O for G1 and G2 (draft-irtf-cfrg-bls-signature-07
  section 1.3).
- Q-S10b-14: the curve coordinates and formulas. RULED (a) by the USER,
  2026-12-01 (S10b): Jacobian points with EFD `dbl-2009-l` and
  `add-2007-bl` and explicit P = O, Q = O, P = Q and P = -Q branches,
  each checked in `blstool`.
- Q-S10b-15: the final exponentiation hard part. RULED (a) by the USER,
  2026-12-02 (S10b): exact `(p^4 - p^2 + 1) / r` (alpha = 1), matching
  draft-irtf-cfrg-pairing-friendly-curves-16 Appendix C `e_0..e_11`
  byte-for-byte.
- Q-S10b-16: the Miller loop form. RULED (a) by the USER, 2026-12-02
  (S10b): twisted Jacobian doubling and mixed addition on E'(Fp2) with
  zero inversions in the 63-step loop, verified identical to Appendix
  A.2 after `final_exp`.
- Q-S10b-17: the pairing API and Fp12 arithmetic. RULED (a) by the USER,
  2026-12-02 (S10b): expose `bls12381_miller_loop`, `bls12381_final_exp`
  and `bls12381_pairing` over `fp12_mul` and `fp12_sqr` (no sparse
  `mul_014` or cyclotomic squaring), letting CoreVerify share one
  `final_exp`.
- Q-S10b-18: the r17 STEP 0 file count. RULED (a) by the USER,
  2026-12-02 (S10b): set `step0-s10b-r17.expected` line 113 to 243
  (`pre-u4.txt` created before STEP 0) and rerun the u4 chain.
- Q-S10b-19: the SSWU map-to-curve form. RULED (a) by the USER,
  2026-12-02 (S10b): direct RFC 9380 Section 6.6.2 SSWU on E' reusing
  `fp2_inv` and `fp2_sqrt` (Alg 9), with zero Tonelli-Shanks constants.
- Q-S10b-20: G2 cofactor clearing. RULED (a) by the USER, 2026-12-02
  (S10b): Budroni-Pintore fast G2 cofactor clearing (RFC 9380 Appendix
  G.3), cross-checked against `[h_eff]P` in `blstool`.
- Q-S10b-21: expand_message_xmd DST support. RULED (a) by the USER,
  2026-12-02 (S10b): support both short DST (1..255 bytes, RFC 9380
  Section 5.3.1) and oversize DST (> 255 bytes, Section 5.3.3) over a
  streaming SHA-256 helper, verified with RFC 9380 K.1 and K.2.
- Q-S10b-22: merge signature checks. RULED (a) by the USER, 2026-12-02
  (S10b): `quotientd merge` checks all lines of both pools; any
  malformed line or `keyOk` engine refusal keeps Q-S10-33 (a) (exit 1,
  stderr); else any badSig prints `- rejected badSig` (exit 0); else any
  badKey prints `- rejected badKey` (exit 0); else sorted `TXID LINE`
  rows (preserving L2/E3 order-independence).
- Q-S10b-23: check order and ind precedence. RULED (a) by the USER,
  2026-12-02 (S10b): per-line order is parse, Verify (`badSig`), `keyOk`
  (`badKey`), `witnessOk` (`badWitness`), step; `ind` pair precedence is
  malformed > badSig > badKey > badWitness > ind/dep, with no stderr for
  badSig or badKey.
- Q-S10b-24: keyOk export lowering. RULED (a) by the USER, 2026-12-02
  (S10b): `keyOk_<Family>` in `test/node/sig.lang` is a plain program
  `def` lowered and exported by existing `entry_of` in
  `src/front/lower.c`, with zero edits under `src/`.
- Q-S10b-25: the eth signature vector layout. RULED (a) by the USER,
  2026-12-02 (S10b): copy all 29 verify and 10 sign vectors from
  `ethereum/bls12-381-tests` v0.1.2 (CC0-1.0) with source notice into
  one ASCII file `test/node/bls12381-eth-v0.1.2.txt`, and check all 29
  verify plus 11 G1 and 13 G2 fixed-size deserialization vectors in
  `test/blstool.c`.
- Q-S10b-26: the S10b close docs scope. RULED (a) by the USER,
  2026-12-02 (S10b): the S10b close edits `docs/PLAN.md` only, and the
  Q-S10-55 (a) line also names S10b (`SPEC.md`, `STATUS.md`,
  `VALIDATION.md` and `README.md` stay behind).
- Q-S10b-27: the S10b close mutant set. RULED (a) by the USER,
  2026-12-02 (S10b): the close mutant rows are the union of
  `W/s10b/mutants-u2.py` to `mutants-u6.py` (no S10 close rows), with
  each old string checked at count 1 against the current text and one
  kill command.
- Q-S11-1: the T3 report source. RULED (a) by the USER, 2026-12-02 (S11
  s1): a new CLI subcommand `langc [--kit] report PROG` in `src/main.c`
  uses a new C99 module `src/front/json.c` (and `json.h`), and `langc
  check --json` stays the same until S13 (A2).
- Q-S11-2: the JSON schema. RULED (a) by the USER, 2026-12-02 (S11 s1):
  a quotient-lang native T3 schema on the merge-lang `src/front/json.c`
  builder and escape helpers, with the top-level keys `version`, `file`,
  `keyspaces`, `footprints`, `ind`, `d_surface` (X21), `laws`,
  `assumptions` and `shards` (X20), and no unused CRDT fields.
- Q-S11-3: the schema document. RULED (a) by the USER, 2026-12-02 (S11
  s1): `docs/REPORT-JSON.md` is a hand-written ASD-STE100 specification
  of the v1 JSON schema, with a golden example that `test/gate.sh`
  checks against live `langc report` output.
- Q-S11-4: the law and assumption status. RULED (a) by the USER,
  2026-12-02 (S11 s1): laws L1 to L9 have a per-program status, a
  mechanism and symbol evidence, and assumptions O1 to O3 have a
  per-program status (`used` from `core_reach` on `OP_AXIOM`) with their
  symbols; Q-S11-12 (b) narrows this ruling, so the per-program status
  applies to O1 to O3 only.
- Q-S11-5: the X20 shards. RULED (a) by the USER, 2026-12-02 (S11 s1):
  the shards come from the declared keyspaces and footprints with no new
  `.lang` syntax: a body family whose reads and writes touch 2 or more
  keyspaces is a cross-shard letter, and the connected components of the
  `D` graph give the factorization `Trace B ~ Trace B1 x ... x Trace
  Bk`.
- Q-S11-6: the gate scope. RULED (a) by the USER, 2026-12-02 (S11 s1):
  `test/gate.sh` runs `langc report` on all 81 passing examples and the
  5 valid demo modules (`e1`, `e2`, `e3`, `e4`, `e6`), checks exit 0 and
  valid JSON, cross-checks with `langc ind` and `langc check --json`,
  and compares the golden files in `test/report/`.
- Q-S11-7: the mutant form. RULED (a) by the USER, 2026-12-02 (S11 s1):
  each code unit (u2 to u5) has its own mutant rows, and one close
  script `W/s11/mutants-close.py` kills their union at the S11 close
  (the S10b close form).
- Q-S11-8: the refusal output. RULED (a) by the USER, 2026-12-02 (S11
  s1): on a parse or type-check refusal, `langc report` writes the
  normal diagnostic to stderr and exits 1, and a usage or IO error exits
  2 (JSON error objects stay in S13 A2).
- Q-S11-9: the JSON line form. RULED (a) by the USER, 2026-12-02 (S11
  s2): `langc report` prints one compact JSON line and a newline, and
  the goldens compare with `cmp`.
- Q-S11-10: the d_surface rows. RULED (a) by the USER, 2026-12-02 (S11
  s2): `d_surface` holds each non-`ind` pair: `dep` as kind `"always"`
  (with `dep_space` in the ind row) and `ind-if` as kind `"conditional"`
  (with the clauses in the ind row).
- Q-S11-11: the json.c unit checks. RULED (a) by the USER, 2026-12-02
  (S11 s2): the json.c unit checks extend `test/reporttool.c`, with no
  new Makefile target.
- Q-S11-12: the static laws. RULED (b) by the USER, 2026-12-02 (S11 s2):
  L1 to L9 are always `"discharged"` with a fixed mechanism and fixed
  kit-level evidence, and only O1 to O3 change per program (status,
  `used` from `core_reach`, symbols); this narrows Q-S11-4 (a) for L1 to
  L9, so its per-program status applies to O1 to O3 only.
- Q-S11-13: the ind row form. RULED (a) by the USER, 2026-12-03 (S11
  s3): an ind row is `{"a","b","verdict","dep_space","clauses"}`, a
  clause is `{"lits":[{"left":OPD,"right":OPD}]}` (the OR of its
  literals), and an operand is a field, a def or a nat.
- Q-S11-14: the footprints entry form. RULED (a) by the USER, 2026-12-03
  (S11 s3): a footprints entry is
  `{"family":F,"reads":[KP],"writes":[KP]}`, where KP is
  `{"space":S,"args":[T]}` and T is the text of a pattern argument.
- Q-S11-15: the keyspaces entry form. RULED (a) by the USER, 2026-12-03
  (S11 s3): a keyspaces entry is `{"name":S,"arity":N}`, with no args
  field.
- Q-S11-16: the ind render check. RULED (a) by the USER, 2026-12-03 (S11
  s3): a `build/reporttool` mode reads one report line and prints the
  ind rows in the `langc ind` text form, and `test/gate.sh` compares
  them with the `test/ind/expect.txt` rows.
- Q-S11-17: the static law evidence. RULED (a) by the USER, 2026-12-03
  (S11 s6): the L1 to L9 evidence uses compact primary symbols: L1
  `bagFold`/`agg`/`aggOp`, L2 `union*`/`Mempool`, L3 `step`/`ind`, L4
  `evalAppend`, L5 `authTxEq`, L6 `nerodeRight`, L7 `Valid`/`compose`,
  L8 `deltaSelf`/`balancedAdd`/`balancedNeg`, L9 `chainEval`.
- Q-S11-18: the reached assumptions. RULED (a) by the USER, 2026-12-03
  (S11 s6): the O1 and O3 symbols hold only the `OP_AXIOM` defs that
  `core_reach` sees (the same as `langc check --json` on unused and
  reflected), and O2 `used` is `seen[agg]` (true on agg and agg-bag,
  false on qc and step-qc).
- Q-S11-19: the axioms render check. RULED (a) by the USER, 2026-12-03
  (S11 s6): `build/reporttool --axioms-render` (C99, as Q-S11-16)
  renders the assumptions, and `test/gate.sh` cross-checks the report
  and `check --json` on all 81 examples and 5 valid demos.
- Q-S11-20: the shards keys. RULED (a) by the USER, 2026-12-03 (S11
  s12): the report key `shards` has 4 keys: `touched` (`[{family,
  spaces}]`), `cross_shard_letter_count`, `cross_shard_letters`
  (`[family]`) and `components` (`[[family]]`); the shards are the
  top-level `keyspaces`, with no copy.
- Q-S11-21: the D graph edges. RULED (a) by the USER, 2026-12-03 (S11
  s12): the `D` graph edges for `components` are the ind rows with
  verdict `dep` or `ind-if` (the `d_surface` rows), and self rows add no
  edge.
- Q-S11-22: the shards order. RULED (a) by the USER, 2026-12-03 (S11
  s12): families are in declaration order (the `footprints` order), and
  components are in the order of their first family.
- Q-S11-23: the shards families. RULED (a) by the USER, 2026-12-03 (S11
  s12): `shards` holds the footprint families only (the Body summands),
  and a family with empty reads and writes is a singleton component and
  not a letter.
- Q-S11-24: the u4 mutant rows. RULED (a) by the USER, 2026-12-03 (S11
  s12): the u4 mutant rows are M8a (`>= 2` to `> 2`), M8b (count =
  length + 1), M9a (the union skips `ind-if` rows) and M9b (the union
  also takes `ind` rows).
- Q-S11-25: the ind cross-check. RULED (a) by the USER, 2026-12-03 (S11
  s15): the 81+5 ind cross-check is in the u4 shards loop: the same
  report line goes through `reporttool --ind-render`, and its bytes must
  be equal to live `langc ind PROG`.
- Q-S11-26: the golden set. RULED (a) by the USER, 2026-12-03 (S11 s15):
  the goldens in `test/report/` cover the parts that change between
  programs: demo e1, ind-acct, ind-spaces, agg, qc, valid, incl-sound,
  and 1 or 2 programs with cross-shard letters above 0.
- Q-S11-27: the doc golden example. RULED (a) by the USER, 2026-12-03
  (S11 s15): the `docs/REPORT-JSON.md` golden example is the demo e1
  report line, the same bytes as `test/report/e1.json`.
- Q-S11-28: the S11 close docs scope. RULED (a) by the USER, 2026-12-03
  (S11 s18): the S11 close edits `docs/PLAN.md` only
  (`docs/REPORT-JSON.md` is done in u5), and the Q-S10-55 (a) line also
  names S11 (`SPEC.md`, `STATUS.md`, `VALIDATION.md` and `README.md`
  stay behind for a later docs slice).
- Q-S11-29: the S11 close mutant set. RULED (a) by the USER, 2026-12-03
  (S11 s18): `W/s11/mutants-close.py` runs the 18-mutant union (u2 6, u3
  4, u4 4, u5 4) with one kill command (`make -B build`,
  `build/reporttool` and the 310-row `gate.sh` JSON report mini block),
  with the 4 u3 sites at the current `json.c` lines (426, 461, 508, 543)
  and a count-1 check of each site before any write.
- Q-S11-30: the S11 close PLAN.md split. RULED (a) by the USER,
  2026-12-03 (S11 s18): the S11 close edits `docs/PLAN.md` in 2 parts as
  in S10b: part 1 before the gate (X20, X21, T3, the Q-S10-55 note and
  these rows), and part 2 after the gate (Status, Next S12 and the S11
  row counts from the close gate).
- Q-S12-0: the S12 base. RULED (a) by the USER, 2026-12-04 (S12 s1):
  accept commit 893e91b (tree 4d43b900) as the S11 base; S12 u1 gates it
  again first.
- Q-S12-1: the fmt CLI. RULED (a) by the USER, 2026-12-04 (S12 s1):
  `langc [--kit] fmt PROG [--check]` writes to stdout only, never in
  place; exit 0 when the text is written (or PROG is canonical under
  `--check`), 1 when PROG is not canonical under `--check` (no output),
  2 on a refusal (parse or check failure, IO).
- Q-S12-2: the printer. RULED (a) by the USER, 2026-12-04 (S12 s1): an
  AST printer in new `src/front/fmt.c` and `fmt.h`; fmt parses and
  checks PROG and refuses what `langc check` refuses; each comment stays
  as written on its own line at column 0, and a comment in a decl or
  after code on its line moves above that decl.
- Q-S12-3: the canonical rewrites. RULED (a) by the USER, 2026-12-04
  (S12 s1): the sugar wins: `traceAppend c d` and the Blockchain append
  to `c ++ d`, `traceOne t` to `[t]`, `traceEval t` to `[[t]]` and
  `traceCons a t` to `a <| t`, for full applications of the global names
  only (a partial application or a shadowed name stays); fmt does not
  reorder a step and prints it in the read, decide, write layout.
- Q-S12-4: the gate and the repo files. RULED (a) by the USER,
  2026-12-04 (S12 s1): the examples and the demos stay as written; the
  gate fmt block sends each checked file through fmt into `build/fmt/`,
  checks that `fmt --check` on the output is exit 0 and that check, eval
  and report on the output equal the original; `test/fmt/refused.txt`,
  the goldens in `test/fmt/` and the C tool `test/fmttool.c`.
- Q-S12-5: the S12 close docs scope. RULED (a) by the USER, 2026-12-04
  (S12 s13): the S12 close edits `docs/PLAN.md` only, and the Q-S10-55
  (a) line also names S12 (`SPEC.md`, `STATUS.md`, `VALIDATION.md` and
  `README.md` stay behind for a later docs slice; no new `docs/FMT.md`).
- Q-S12-6: the S12 close mutant set. RULED (a) by the USER, 2026-12-04
  (S12 s13): `W/s12/mutants-close.py` runs the 6 u5 mutants (4 in
  `fmt.c`, 2 in `main.c`) again in an isolated copy of the repo after
  the close gate, only when the gate is EXIT 0 with 0 failures and the
  same counts.
- Q-S12-7: the S12 close PLAN.md split. RULED (a) by the USER,
  2026-12-04 (S12 s13): the S12 close edits `docs/PLAN.md` in 2 parts as
  in S10b and S11: part 1 before the gate (X7, section 5.2, A1, the
  Q-S10-55 note and these rows), and part 2 after the gate (Status, Next
  S13 and the S12 row counts from the close gate).
- Q-S13-1: the check --json CLI. RULED (a) by the USER, 2026-12-05
  (S13 s1): accept both `langc [--kit] check --json PROG` and
  `langc [--kit] check PROG --json` (usage prints `langc [--kit] check
  [--json] PROG`). Exit 0 (accepted) or 1 (lex, parse or check refusal)
  writes one compact JSON line and a newline on stdout and nothing on
  stderr. Exit 2 (`USAGE`, `IO`, `IO_SIZE`, `OOM` or stdout write error
  with `SIGPIPE` ignored and `fflush` checked) writes nothing on stdout
  and the text diagnostic on stderr.
- Q-S13-2: the check --json top-level schema. RULED (a) by the USER,
  2026-12-05 (S13 s1): quotient-native v1 schema via `src/front/json.c`
  `Out` (fixed compact key order, no JCS re-parse): `version` 1, `ok`,
  `diagnostics`, `progress`, `axioms` and `assumptions`. On `ok: true`,
  `diagnostics` is `[]`, `axioms` holds reached `OP_AXIOM` symbols in
  def order (O3 before O1) and `assumptions` reuses `assumptions_json`
  (O1 to O3). On `ok: false`, `axioms` and `assumptions` are `[]`.
  `test/reporttool.c` and `test/gate.sh` cross-check `langc report` and
  `langc check --json` on all 81 examples and 5 valid demos.
- Q-S13-3: diagnostic fields, spans, progress and fixes. RULED (a) by
  the USER, 2026-12-05 (S13 s1): `diagnostics` holds 0 or 1 object with
  keys `code`, `message` (`"DEF: MSG"`), `span` (1-based line and byte
  col, exclusive `end_col`, or `null` if line 0; token span for lex and
  parse, decl span with `Decl.end_col` for check), `hint` (non-empty
  ASD-STE100 string for every `REFUSE_*` code, `null` otherwise) and
  `fix` (`{"span":...,"text":...}` at deterministic single-span sites
  `LEX_CHAR`, `REFUSE_CELL`, `REFUSE_SIG`, `REFUSE_STATE` and
  `REFUSE_STEP`, else `null`). `progress` counts program decls only
  (`parsed`, `typed`, `laws_discharged`, `laws_total`; all 0 on lex or
  parse failure).
- Q-S13-4: the test suite, tools, mutants and docs. RULED (a) by the
  USER, 2026-12-05 (S13 s1): goldens in `test/json/` (`.lang`, `.json`,
  `.fix` for each refused row) covering all 27 `REFUSE_*` codes of
  `src/front/check.c` plus `ok`, `kit`, `ok-laws`, `LEX_CHAR`,
  `PARSE_EXPECT`, `TYPE_MISMATCH` and `TYPE_MISMATCH.after`; extend
  `test/fronttool.c` (`fix` mode and C unit tests) and
  `test/reporttool.c` with no new Makefile target; gate json block
  prints `json rows`, `json refusal codes`, `json fixes` and `json
  usage/io`; add `docs/CHECK-JSON.md` and update `docs/PLAN.md` only.
- Q-S13-5: the S13 close docs scope. RULED (a) by the USER, 2026-12-06
  (S13 s9): the S13 close edits `docs/PLAN.md` only, and the Q-S10-55
  (a) line also names S13 and notes `docs/CHECK-JSON.md` added in u4
  (`SPEC.md`, `STATUS.md`, `VALIDATION.md` and `README.md` stay behind
  for a later docs slice).
- Q-S13-6: the S13 close mutant set. RULED (a) by the USER, 2026-12-06
  (S13 s9): `W/s13/mutants-close.py` runs all 9 u5 rows (M1 to M5, M6a,
  M6b, M7 and M8 across `base.c`, `check.c`, `json.c` and `main.c`)
  again in an isolated copy of the repo after the close gate, only when
  the gate is EXIT 0 with 0 failures and the same counts.
- Q-S13-7: the S13 close PLAN.md split. RULED (a) by the USER,
  2026-12-06 (S13 s9): the S13 close edits `docs/PLAN.md` in 2 parts as
  in S10b, S11 and S12: part 1 before the gate (section 6 O1/O3 and A2
  note, section 9 A2, the Q-S10-55 note and these rows), and part 2
  after the gate (Status, Next S14 and the S13 row counts from the
  close gate).
- Q-S14-s1-1: the S13 base commit. RULED (a) by the USER, 2026-12-06
  (S14 s1): accept commit 4624124 (parent 3a99111, tree 9be3c0ed; 16
  files +67/-22 vs gated tree 6df3b365) as the S14 base, audit the
  delta and gate it again as u1 before any S14 edit. S14 u1 (2026-12-07)
  found 0 audit issues and passed the re-gate: EXIT 0, 0 FAIL, 0 diags,
  PEAK_KB 977632, 54 base counts diff 0 vs `W/s13/u4-gate-counts.txt`
  (`bef4d8e6`), fmt 86/218/12/9/15 exact, json 34/27 of 27/31/9 exact,
  S13 close mutants rerun 9 of 9 KILLED, restore PASS and Q guard
  same.
- Q-S14-1: the MCP protocol pin and framing. RULED (a) by the USER,
  2026-12-06 (S14 s1): pin `MCP_PROTOCOL_VERSION` to `2025-11-25` in
  `src/mcp.h`; `initialize` always returns that version and requires a
  string `params.protocolVersion` (else -32602). One JSON-RPC 2.0
  message per line; strip trailing `\r`; ignore empty lines; cap lines
  at 1048576 bytes (longer lines return -32700 with id null and reading
  continues). Support 4 methods (`initialize`, `ping`, `tools/list`,
  `tools/call`); notifications get no reply; capability is `tools` only;
  `serverInfo` is `{"name":"quotient-lang","version":"S14"}`.
- Q-S14-2: the MCP CLI. RULED (a) by the USER, 2026-12-06 (S14 s1):
  accept `langc [--kit] mcp` with no other argument (else `USAGE` and
  exit 2); `--kit` sets the check mode for every tool call; exit 0 at
  stdin EOF.
- Q-S14-3: the MCP tools. RULED (a) by the USER, 2026-12-06 (S14 s1):
  expose the 3 tools `check`, `fmt` and `report` (PLAN A4 615). `check`
  returns the `langc check --json` line, `fmt` returns canonical text
  without writing files, and `report` returns the `langc report` JSON.
- Q-S14-4: the tool input. RULED (a) by the USER, 2026-12-06 (S14 s1):
  each tool takes one required string argument `path` and reads the file
  with the CLI reader and its limits.
- Q-S14-5: tool results, errors and bounds. RULED (a) by the USER,
  2026-12-06 (S14 s1): content text is stdout followed by stderr when
  stderr is non-empty; `isError` is true on exit != 0 (exit 1 or 2).
  JSON-RPC errors (-32700, -32600, -32601, -32602, -32603) are for
  protocol faults only. Each tool call uses a fresh `ARENA_LIMIT_BYTES`
  (1 GiB) arena released after the call.
- Q-S14-6: JSON parser and writer. RULED (a) by the USER, 2026-12-06
  (S14 s1): port permit-lang 279f3c2 `host/jsonin.c` and its header to
  `src/jsonin.[ch]`, and `json_string_n` to `src/jsonout.[ch]`. Reject
  duplicate keys, lone surrogates and invalid UTF-8 as -32700. Keep
  `report` and `check --json` output bytes unchanged.
- Q-S14-7: test rows, gate lines and docs. RULED (a) by the USER,
  2026-12-06 (S14 s1): add `test/mcptool.c`, 6 rows in `test/mcp/`
  (`check`, `errors`, `fmt`, `kit-check`, `lifecycle`, `report`), and
  the gate mcp block (`mcp rows`, `mcp negatives`, `mcp tools`, `mcp
  long line`, `mcp cli equal`); add `docs/MCP.md` and a pointer bullet
  in `docs/host/README.md`, leaving `SPEC.md`, `STATUS.md`,
  `VALIDATION.md` and `README.md` behind (Q-S10-55).
- Q-S14-8: the S14 unit split. RULED (a) by the USER, 2026-12-06
  (S14 s1): u1 re-gate and delta audit, u2 source, u3 rows and gate
  block, u4 docs and 8 mutants, u5 close.
- Q-S14-9: M1 mutant site. RULED (a) by the USER, 2026-12-07 (S14 s8):
  place M1 at `src/mcp.h` line 14 (`MCP_LINE_MAX_BYTES`: 1 MiB to
  1 MiB + 1) instead of `src/mcp.c` line 209, where changing the cap
  test writes 1 byte past the line buffer.
- Q-S14-10: lang-template doc check. RULED (a) by the USER, 2026-12-07
  (S14 s8): accept 0 problems in the S14 files (`docs/MCP.md`,
  `docs/host/README.md`) and leave the 4 pre-existing base problems
  (`design/DESIGN.md` 198 and 200, `docs/CHECK-JSON.md` 141,
  `docs/REPORT-JSON.md` 196: malformed placeholder on JSON/brace lines)
  untouched in S14.
- Q-S14-11: the S14 close docs scope. RULED (a) by the USER, 2026-12-07
  (S14 s8): the S14 close edits `docs/PLAN.md` only, and the Q-S10-55
  (a) line also names S14 and notes `docs/MCP.md` added in u4
  (`SPEC.md`, `STATUS.md`, `VALIDATION.md` and `README.md` stay behind
  for a later docs slice).
- Q-S14-12: the S14 close mutant set. RULED (a) by the USER, 2026-12-07
  (S14 s8): `W/s14/mutants-close.py` runs all 8 u4 rows (M1 in
  `src/mcp.h`, M2 to M6 in `src/mcp.c`, M7 in `src/main.c`, M8 in
  `src/jsonin.c`) again in an isolated copy (`W/s14/mut-close`) after
  the close gate, only when the gate is EXIT 0 with 0 failures and the
  same counts.
- Q-S14-13: the S14 close PLAN.md split. RULED (a) by the USER,
  2026-12-07 (S14 s8): the S14 close edits `docs/PLAN.md` in 2 parts as
  in S10b, S11, S12 and S13: part 1 before the gate (section 9 A4, the
  Q-S10-55 note and these rows), and part 2 after the gate (Status, Next
  S15 and the S14 row counts from the close gate).
- Q-S15-s1-1: the S14 base commit. RULED (a) by the USER, 2026-12-07
  (S15 s1): accept commit 4e6ebe2 (parent 4624124, tree 47ee4cb9; 5
  files +72/-14, 169 diff lines vs gated tree c9888f14) as the S15 base,
  audit the delta and gate it again as u1 before any S15 edit. S15 u1
  (2026-12-07) found 0 audit issues and passed the re-gate: EXIT 0, 0
  FAIL, 0 diags, PEAK_KB 977664, 54 base counts diff 0 vs
  `W/s14/u4-gate/u4-gate-counts.txt` (`bef4d8e6`), fmt 86/218/12/9/15 exact,
  json 34/27 of 27/31/9 exact, mcp 6/3 of 3/3 of 3/1 of 1/2 of
  2 stdio/3 of 3 cli equal exact, 10 of 10 mutants KILLED (M1 to M8
  plus M9 closed stdout in `src/main.c` and M10 CRLF 1 MiB limit in
  `src/mcp.c`), restore PASS and Q guard same.
- Q-S15-1: the skill layout. RULED (a) by the USER, 2026-12-07 (S15
  s1): use the permit-lang 279f3c2 shape: `skills/quotient-lang/SKILL.md`
  with front matter; `examples/skill/g1..g5` and `kit.txt`;
  `test/skilltool.c` (each program block equals its file, each command
  has its exit sentence); 3 negative fixtures in `test/skill/`; and the
  gate block `# skill rows` after `# mcp rows: end`.
- Q-S15-2: the G programs. RULED (a) by the USER, 2026-12-07 (S15 s1):
  add 5 new files in `examples/skill/`: `g1-transfer.lang`,
  `g2-utxo.lang`, `g3-mempool.lang`, `g4-quorum.lang` and
  `g5-rollup.lang`. G2, G3 and G5 take the module of demo E1/E2, E3 and
  E4; G1 comes from `ledger.lang`, G4 from `qc.lang` and `agg.lang`.
  Each file has 3 `langc eval` rows for S16. A file is a guest file
  where it can be (g1 and g4), and a kit file only for a kit-only name
  (g2, g3 and g5 in `examples/skill/kit.txt`).
- Q-S15-3: the repair pair. RULED (a) by the USER, 2026-12-07 (S15 s1):
  include one pair in G4 on demo E5 (`build/langc --kit check --json
  examples/demo/e5.lang`, exit 1, `REFUSE_BAG_NONCOMM`), with
  `g4-quorum.lang` as the repair. Add no new refused file and no new
  verb.
- Q-S15-4: the docs shape. RULED (a) by the USER, 2026-12-07 (S15 s1):
  rewrite `AGENTS.md` in the permit/cairn shape (Routing rule, The loop,
  Status at S15, Commands that work now, Rules for a change, When to use
  quotient-lang with 3 columns Task, quotient-lang?, Use instead, 5 yes
  rows G1 to G5 and 4 no rows for an EVM contract, a consensus protocol,
  a general application and a record ledger, and Files). Give `README.md`
  the same table, with Status and Files true at S15. `SPEC.md`,
  `docs/STATUS.md` and `docs/VALIDATION.md` wait for S19.
- Q-S15-5: the SKILL.md size. RULED (a) by the USER, 2026-12-07 (S15
  s1): keep the unit target at most 500 lines and 17000 bytes as a check
  of the u3 plan in W, with no gate size row.
- Q-S15-6: the doc check. RULED (a) by the USER, 2026-12-07 (S15 s1):
  allow 0 new problems in `doc-check.pl`. Fix any Q-S14-10 (a) base
  problem found in `AGENTS.md`, `README.md` or `SKILL.md`; keep base
  problems in untouched files (all 4 base problems are outside S15
  files, so the accepted base count stays 4).
- Q-S15-7: the unit split. RULED (a) by the USER, 2026-12-07 (S15 s1):
  split S15 into 5 units u1 to u5 (u1 re-gate, u2 G1 to G5, u3 skilltool
  and SKILL.md, u4 AGENTS.md and README.md, u5 close in S14 close form),
  with full serial gates at u1, u3 and u5 and mini gates at u2 and u4.
- Q-S15-8: the SKILL.md line budget. RULED (a) by the USER, 2026-12-07
  (S15 s4): keep the 5 applied G files (251 lines, 9584 bytes) and write
  compact `SKILL.md` prose to fit the Q-S15-5 target (u3 file: 496
  lines, 16608 bytes).
- Q-S16-1: the tokenizer. RULED (a) by the USER, 2026-12-07 (S16 s1):
  use the permit-lang route. `docs/TOKEN-BASELINE.md` and `test/gate.sh`
  use the offline estimate `ceil(bytes / 4)`. `make tokens` holds the
  Anthropic `count_tokens` API route (the newest model of
  `GET /v1/models`, frame message `x`, net count = N minus the frame),
  run outside the sandbox with `ANTHROPIC_API_KEY` and not in
  `make check`.
- Q-S16-2: the programs and the laws. RULED (a) by the USER, 2026-12-07
  (S16 s1): write 5 Python and 5 Rust copies with ordinary data types.
  Each copy prints the 3 `langc eval` lines of its G in SKILL.md order,
  byte for byte (G1 and G4 `langc eval`; G2, G3 and G5 `langc --kit
  eval`; 15 eval rows and 15 counted files). A copy has no law code;
  `docs/TOKEN-BASELINE.md` states that `.lang` includes the laws and the
  copies do not prove them.
- Q-S16-3: the layout and the gate rows. RULED (a) by the USER,
  2026-12-07 (S16 s1): use `test/baseline/g1-transfer.py` to
  `g5-rollup.py` (standard library only), `test/baseline/rust/` (1 crate
  `quotient-baseline`, bins `g1` to `g5`, `Cargo.lock`), `.gitignore`
  entry `test/baseline/rust/target/`, `test/tokcount.c` with
  `node/sha256.c` and `src/jsonin.c` (`--model`, `--request`, `--table`,
  `--check`, `--estimate`, `--self-test`), `docs/TOKEN-BASELINE.md`, the token recipe block of
  `test/review.sh` and a `# token rows` block in `test/gate.sh`
  (`token report hashes: 15 of 15`, `token estimate: passed`).
- Q-S16-4: the output check. RULED (a) by the USER, 2026-12-07 (S16 s1):
  add `make baseline` (no key, no network): `cargo build --locked --offline -j 2`, the 15
  `langc eval` rows, the 10 copies, `cmp` and `token outputs: 10 of 10`.
  `make tokens` starts with the same output check. Neither target is in `make check`.
- Q-S16-5: the unit split. RULED (a) by the USER, 2026-12-07 (S16 s1):
  split S16 into 4 units u1 to u4 (u1 plan and rulings, u2 10 copies,
  u3 `test/tokcount.c`, Makefile, gate, review and report, u4 mutants M1
  to M7 and close). USER committed S15 as `f0a0abd` (parent `4e6ebe2`,
  tree `7684593d`, accepted as S16 base in S16 s4; added a 4th skill
  negative in `test/gate.sh`). In u4 part 1 (S16 s4), M7 initially
  survived `test/review.sh` with 1 program; `test/review.sh` was updated
  to 2 programs (`g2-utxo g3-mempool`, failing only on `g2`), yielding 7
  of 7 non-equivalent mutants KILLED (M1, M2, M3, M4b, M5, M6, M7) and
  M4a (guest G1 with `--kit`) equivalent.
- Q-S17-s1-1: RULED (a), USER, 2026-12-08 (S17 s1): `ffb4d1c` is the S17
  base; u1 audits the 6-file delta and reruns the gate and S16 mutants.
- Q-S17-1: RULED (c), USER, 2026-12-08 (S17 s1): port all three printers
  (`halo2`, `plonky3`, `llzk`); LLZK compares bytes while `llzk-opt` is
  absent.
- Q-S17-2: RULED (a), USER, 2026-12-08 (S17 s1): step-relation circuit
  per lowered step; public inputs roots `r` and `r'`, bounded store root
  constraints.
- Q-S17-3: RULED (a), USER, 2026-12-08 (S17 s1): `compose` emits an
  aggregation record naming `rootInj`; no in-circuit verifier in S17
  (open item K8).
- Q-S17-4: RULED (a), USER, 2026-12-08 (S17 s1): add `langc circuit
  PROG`; keep printers stand-alone; `make check` is C-only; cargo
  targets stay outside.
- Q-S17-5: RULED (a), USER, 2026-12-08 (S17 s2): entry-list bound
  defaults to 4 (`--entries N` up to 64), needing no new `.lang` slot.
- Q-S17-6: RULED (a), USER, 2026-12-08 (S17 s2): defer `langc mcp`
  exposure of `circuit` to S19.
- Q-S17-7: RESOLVED, 2026-12-08 (S17 s2): u1b re-gate matched the 54 S16
  base counts with 0 diff lines; no base count update needed.
- Q-S17-8: RULED (a), USER, 2026-12-08 (S17 s2): adapt `plonky3print` to
  the shared BabyBear arithmetic circuit block, keeping writer and
  reader.
- Q-S17-9: RULED (a), USER, 2026-12-08 (S17 s3): symbolic IR evaluation
  in `src/circuit.c` (ALLOC tuples, LOAD select, IF/SWITCH mux).
- Q-S17-10: RULED (a), USER, 2026-12-08 (S17 s3): non-exported
  `lower_store_leaf` in `src/front/lower.c` for `circuit` only;
  `ir`/`abi`/`build` unchanged.
- Q-S17-11: RULED (b), USER, 2026-12-08 (S17 s3): faithful u64 words on
  BN254 via 64-bit decomposition for `add_carry`, `SUB` and `LE`; no
  `noOverflow`.
- Q-S17-12: RULED (b), USER, 2026-12-08 (S17 s3): value-producing `EQ`
  uses an is-zero gadget (`inv`, `z = 1 - d * inv`, `d * z = 0`).
- Q-S17-13: RULED (a), USER, 2026-12-08 (S17 s4): dynamic key-matching
  selectors tie reads and writes to bounded slots with last-write-wins
  aliasing.
- Q-S17-14: RULED (a), USER, 2026-12-08 (S17 s4): enforce strict `keyLe`
  on one shared active prefix and require every written key to match an
  active slot.
- Q-S17-15: RULED (a), USER, 2026-12-08 (S17 s4): keep BN254 faithful
  u64 and allow `--field babybear` a documented small-field `noOverflow`
  (< 2^29).
- Q-S17-16: RULED (b), USER, 2026-12-08 (S17 s6): delegate u2b slices B
  and C to one `wf-builder`, with main-loop review, build and smoke
  checks.
- Q-S17-17: RULED (a), USER, 2026-12-08 (S17 s9): generic witness block
  `1 2 8 m <m el> p <p el>` in `halo2print`, dropping zkml-lang Block 2.
- Q-S17-18: RULED (a), USER, 2026-12-08 (S17 s9): C witness path `langc
  --kit circuit --witness FILE` via shadow eval in `circuit.c` and
  `fr.c`.
- Q-S17-19: RULED (a), USER, 2026-12-08 (S17 s9): one online `cargo
  fetch --locked` outside the sandbox in u3d, then offline `make
  halo2-check`.
- Q-S17-20: RULED (a), USER, 2026-12-08 (S17 s9): Halo2 byte goldens
  cover the tiny hand-made crate and `step-arith-e1` only.
- Q-S17-21: RULED (a), USER, 2026-12-08 (S17 s12): hand build u3c in the
  main loop in three parts (`fr`, `--witness`, fixtures/oracle).
- Q-S17-22: RULED (a), USER, 2026-12-09 (S17 s19): table-driven Plonky3
  AIR (one column per value, HEIGHT 1, degree 2, printed `PROGRAM` and
  `EQS`).
- Q-S17-23: RULED (a), USER, 2026-12-09 (S17 s19): one online `cargo
  fetch --locked` outside the sandbox in u4d, then offline `make
  plonky3-check`.
- Q-S17-24: RULED (a), USER, 2026-12-09 (S17 s19): Plonky3 byte goldens
  cover `test/plonky3/tiny/` and `test/plonky3/babybear/`
  (`step-babybear-e2`).
- Q-S17-25: RULED (a), USER, 2026-12-09 (S17 s19): delegate u4b to one
  `wf-builder` from `W/s17/u4b-brief.md`, with main-loop verification.
- Q-S17-26: RULED (a), USER, 2026-12-09 (S17 s23): drop unused
  `AirBuilder` import in `src/plonky3.c` and goldens; rerun `make
  plonky3-check` (0 warnings).
- Q-S17-27: RULED (a), USER, 2026-12-09 (S17 s25): port `llzkprint` by
  copying zkml-lang `src/llzk.c` plus the three Q deltas D1 to D3.
- Q-S17-28: RULED (a), USER, 2026-12-09 (S17 s25): LLZK tests cover 5
  byte goldens, 3 step accept rows (`arith`, `if`, `default`) and 15
  refusal rows.
- Q-S17-29: RULED (a), USER, 2026-12-09 (S17 s25): LLZK goldens and
  refusals in `make check` plus a one-time zkml-lang source cross check.
- Q-S17-30: RULED (a), USER, 2026-12-09 (S17 s25): hand build u5b in the
  main loop from `W/s17/u5b-brief.md` and verify it.
- Q-S17-31: RULED (a), USER, 2026-12-10 (S17 s28): `compose` record uses
  numeric words starting with `4` (refused by all 3 printers), names
  length+ASCII.
- Q-S17-32: RULED (a), USER, 2026-12-10 (S17 s28): `--compose DEF`
  requires Nat roots below modulus and def names at args 4 and 5, else
  `REFUSE_CIRCUIT`.
- Q-S17-33: RULED (b), USER, 2026-12-10 (S17 s28): u6c updates
  `README.md`, `AGENTS.md`, `SKILL.md` prose and adds
  `examples/compose-steps.lang`.
- Q-S17-34: RULED (a), USER, 2026-12-10 (S17 s28): hand build u6b in the
  main loop from `W/s17/u6b-brief.md` and verify it.
- Q-S17-35: RULED, USER, 2026-12-10 (S17 s29): proceed with C-only u6b
  below the 30 GiB disk floor (29.1 GiB free) with no Rust builds.
- Q-S17-36: RULED, USER, 2026-12-10 (S17 s29): keep 0 `test/gate.sh`
  edits in u6b (7 compose rows in `rows.txt`); add `circuit_usage` rows
  in u6c.
- Q-S17-37: RULED (a), USER, 2026-12-10 (S17 s33): close runs the serial
  gate via an idle waiter with a code guard (`9d8b2397`) and cites
  `mut-u6` (8/8).
- Q-S17-38: RULED (a), USER, 2026-12-10 (S17 s33): cite offline `make
  halo2-check` (u3d) and `make plonky3-check` (u4d2); guard covers both
  crate dirs.
- Q-S17-39: RULED (a), USER, 2026-12-10 (S17 s33): `README.md` and
  `AGENTS.md` get S17 close edits; when-to-use tables and `SKILL.md`
  stay untouched.
- Q-S17-40: RULED (a), USER, 2026-12-10 (S17 s33): `docs/PLAN.md`
  section 14 records Q-S17-s1-1 and Q-S17-1 to Q-S17-40 as one short
  entry each.
- Q-S18-1: RULED (a), USER, 2026-12-10 (S18 s1): audit the 10-file
  diff of the S17 commit `78a8c72` and run one serial base gate; cite
  the S17 mutants.
- Q-S18-2: RULED (a), USER, 2026-12-10 (S18 s1): `Policy (A : Type 0)`
  is a cell-monad HIT in `domain/domain.lang`, with a prelude over the
  slot `Owner`.
- Q-S18-3: RULED (a), USER, 2026-12-10 (S18 s1): `polNorm` is a
  `polFold` into sorted antichains, with the `PolicyExpr` helpers.
- Q-S18-4: RULED (a), USER, 2026-12-10 (S18 s1): `polAddr` is a Merkle
  fold on a right spine; clause proofs with `polClauseSound` under O3;
  privacy-cost notes in this file.
- Q-S18-5: RULED (a), USER, 2026-12-10 (S18 s1): no new refusal code
  (REFUSE_SIG, REFUSE_BAG_NONCOMM); `langc report` L1 to L9, `langc
  mcp`, `langc fmt` and `langc circuit` do not change.
- Q-S18-6: RULED (a), USER, 2026-12-10 (S18 s3): 8 path constructors
  and `polSquash` (14 constructors); the other 8 lattice laws are defs.
- Q-S19-1: RULED (a). Use `050b1d4` with the post-close fix as the
  base. Run the full gate again and check the new triggers and host test.
- Q-S19-2: RULED (b). Allow up to two sessions for K9 (2). Keep
  K9 (1) and (3) open.
- Q-S19-3: RULED (c). Reduce arena use for the 8-clause policy in a
  separate unit with its own mutants.
- Q-S19-4: RULED (a). Complete the specification, probe, validation,
  status, skill and MCP guides. Add the MCP circuit tool with C tests
  and mutants. Run a final gate.
- Q-S19-5: RULED (b). Index the Markdown files at the base with
  `ark.py` for the review.
- Q-S19-6: RULED (a). Use lazy path eta for the payloads of `nfrMk`,
  `nfrMeet` and `nfrJoin`. Keep `src/front/eval.c` unchanged.
- Q-S19-7: RULED (a), as amended. Use `PolicyExpr` and the domain
  `polSat`. Load the law-only prelude on `polClauseSat`. Keep
  `peClauseSat` and its helpers free of O3.
- Q-S19-8: RULED (a). Add one MCP tool `circuit` with CLI options
  and output. Require `path`. Use the server kit mode. Return -32602
  for a wrong JSON kind and a tool error for a bad CLI value.
- Q-S19-9: RULED (a). Update the skill text and references. Keep the
  five graded examples. Check each new command and run the full gate.
- Q-S19-10: RULED (a). Run all ten host probe sections, including
  scaling at 100 and 1000, and record the guard rows. Keep
  `probe/guard.py` unchanged.
- Q-S19-11: RULED (a). Correct the O3 list and counts in the JSON
  guides. Record the seed host errata in `SPEC.md` and keep the seed
  host guides unchanged.
- Q-S19-12: RULED (a). Run the full serial gate and the document
  check at the end of u7. Compare the counts with u6 before u8.
