# AGENTS.md

## Routing rule

Use quotient-lang when the task is in a "yes" row of the table "When to use
quotient-lang" below (the README table "When to reach for quotient-lang"
has the same rows): the core logic of a quotient blockchain. A transaction
body declares the keys that it reads and the keys that it writes, and the
checker proves that each step keeps to that footprint. The yes rows are a
transfer on a ledger (G1), a UTxO spend (G2), a mempool merge (G3), a BLS
quorum (G4), a rollup of `Valid` claims (G5), a spending policy
(`examples/policy.lang`, `examples/policy-norm.lang`,
`examples/policy-addr.lang`) and a ZK step-circuit words stream or
aggregation record (`test/circuit/step-default.lang`,
`examples/compose-steps.lang`). No program can trap: an
abort is a `Maybe` value (`nothing` in the design, `none` in the output of
`langc eval`). No program reads a clock: a time word gives `REFUSE_TIME`.
Do not use it for an EVM contract, a consensus protocol, a general
application or a record ledger. The skill `skills/quotient-lang/SKILL.md`
gives the routing rule, the loop, 5 graded examples (G1 to G5, the files
of `examples/skill/`), circuit usage, policy forms and O1/O3 reporting
rules.

## The loop

1. Write FILE.lang: one `def NAME : TYPE := TERM` for each value. A kit
   item (`Nat` or a Nat literal) needs the kit mode (`build/langc --kit`).
   G2, G3 and G5 are kit files (`examples/skill/kit.txt` lists them). G1
   and G4 are guest files.
2. Run `build/langc --kit check --json FILE.lang` for a kit file
   (`build/langc check --json FILE.lang` for a guest file). It writes one
   JSON line on stdout, with `ok`, the `diagnostics` array and the
   `progress` object (`docs/CHECK-JSON.md`). Exit 0: the checker accepts
   the file. Exit 1: the checker refuses the file. Exit 2: there is no
   JSON line, and stderr has the text diagnostic `OOM`, `IO` or `USAGE`.
3. A refused file gives one diagnostic. Read its `code`, `message`, `hint`
   and `fix`. Each of the 27 refusal codes has a hint
   (`docs/CHECK-JSON.md`). There is no `explain` verb. Change the file,
   then do step 2 again.
4. Run `build/langc [--kit] fmt FILE.lang --check`. Exit 0 means the text
   is canonical. On exit 1, run `build/langc [--kit] fmt FILE.lang` into a
   temporary file and replace FILE.lang only if that command succeeds.
   On exit 2, fix the diagnostic first.
5. Run `build/langc [--kit] eval FILE.lang NAME` for the value of the def
   NAME. A Maybe prints `none` for an absent value. The skill shows how
   present values print.

`build/langc [--kit] mcp` gives `check`, `fmt`, `report` and `circuit` as
an MCP server on stdin and stdout (`docs/MCP.md`). There is no `explain`,
`base` or `law` verb, and no such tool.

`build/langc --kit circuit FILE.lang --compose DEF` writes the aggregation
record of the compose def `DEF`: one line of numeric words whose first
word is `4`. The body of `DEF` must apply `compose` to 5 arguments, and
arguments 4 and 5 must be def names in the file. Each root must evaluate
to a `Nat` numeral below the field modulus (`--field bn254` is the
default; `--field babybear` selects BabyBear); if not, the command exits 1
with `REFUSE_CIRCUIT`. Rule: the record assumes `rootInj` (a root equality
gives a store equality only under `rootInj`), so give the `O1` row of
`build/langc --kit report FILE.lang` with each use, and state no store
equality without it.

Rule: `polClauseSound` and `polClauseSat` assume `O3` (`nodeDigestInj`,
`nodeNotEmpty` and `polLeafInj`). With each clause inclusion or clause
satisfaction claim, give the `O3` row of `build/langc --kit report FILE.lang`,
and state no membership or satisfaction claim from a verified digest
without it.

## Status (S19 closed)

The slices S0 to S14 give the kernel with R0 and `REFUSE_NOT_IN_DESIGN`
(S1), the value layer (`Amount`, `Bag`, `Value`, `Balance`, `Delta`; S2),
the set layer (`Pfin`, `Key`, `Footprint`; S3), the transaction layer
(`Body`, `Witness`, `AuthTx`, `Mempool`, `Sig`, `agg`, `QC`; S4), the
footprint checker with `State`, `Eff`, `step` and `Ind` (S5), `Trace` and
`Blockchain` (S6), `Ledger` with `apply` and `query` (S7), `FinMap`,
`root`, `UTxO`, `Valid` and `compose` (S8), the Wasm step modules with
their footprints and the node `quotientd` (T1; S9, S10 and S10b), the JSON
law report (T3, S11), `langc fmt` (A1, S12), `langc check --json` (A2,
S13) and `langc mcp` (A4, S14). S15 adds `skills/quotient-lang/SKILL.md`,
the graded examples of `examples/skill/`, `test/skilltool.c`, the fixtures
of `test/skill/`, this file and the README table (A3 and A5). S16 adds
the token comparison (A6): G1 to G5 in Python and in Rust
(`test/baseline/`), `test/tokcount.c`, `docs/TOKEN-BASELINE.md`, the
token rows in `test/gate.sh`, the token recipe check in `test/review.sh`,
`make baseline` and `make tokens`. S17 adds the ZK circuit IR (T2):
`langc circuit` (step circuits, `--witness FILE` and `--compose DEF`),
the printers `halo2print`, `plonky3print` and `llzkprint`,
`examples/compose-steps.lang`, `test/circuit/`, `test/halo2/`,
`test/plonky3/`, `test/llzk/`, `make halo2-check` and
`make plonky3-check`. S18 adds policy normal forms: the family `Policy`
in `domain/domain.lang`, the policy prelude over the slot `Owner`
(`polNorm`, `polAddr`, `polClauseProof`, `polClauseVerify` and
`polClauseSound` under O3 with `polLeafInj`), `examples/policy.lang`,
`examples/policy-norm.lang` and `examples/policy-addr.lang`. S19 adds
`polClauseSat` under O3 and `peClauseSat` without O3. The policy with
3 factors and 8 clauses now fits in the 1 GiB arena. The MCP tool
`circuit` takes the same options as the CLI. S19 closes the plan.
See `docs/PLAN.md` section 12 for each slice and `SPEC.md` section 9
and `docs/STATUS.md` for open items.

## Commands that work now

- `make` (or `make build`): build `build/langc`, the node
  `build/quotientd`, `build/tokcount`, the circuit printers and readers
  (`build/halo2print`, `build/halo2-reader`, `build/plonky3print`,
  `build/plonky3-reader`, `build/llzkprint`) and the test tools
  (`build/*tool`).
- `make check`: build all 20 binaries (adding `build/wasmreadtool`),
  compile the sources again with `cc` for syntax only (`make check-clang`),
  then run `build/wasmreadtool`, `build/halo2-reader`,
  `build/plonky3-reader`, `build/frtool`, the gate `test/gate.sh`,
  `test/review.sh`, `build/fronttool`, `build/pathtool`, `build/reporttool`
  and `build/fmttool`. The gate prints count lines (for example
  `skill checks: 5 of 5`, `token report hashes: 15 of 15` and
  `token estimate: passed`) and `gate: 0 failures` at its end. Each
  failure prints a line that starts with `FAIL`. For a log that you
  compare byte for byte, run `make check` without `-j`: a parallel make
  changes the order of the build lines. The gate needs `wasm-validate`,
  `wasm-objdump`, `wat2wasm` and `node` on the `PATH`.
- `make halo2-check`: print the 4 BN254 Halo2 crates from `langc circuit`
  via `build/halo2print` and run `cargo test --offline --locked` against
  `test/halo2/Cargo.lock` (`halo2-check: 4 accepted, 8 rejected`; needs
  offline Cargo cache; not in `make check`).
- `make plonky3-check`: print the 2 BabyBear Plonky3 crates from
  `langc circuit` via `build/plonky3print` and run
  `cargo test --offline --locked` against `test/plonky3/Cargo.lock`
  (`plonky3-check: 2 accepted, 4 rejected`; needs offline Cargo cache;
  not in `make check`).
- `make baseline`: build the Rust crate in `test/baseline/rust/`, run the
  15 `langc eval` rows and the 10 baseline programs, and compare each
  output byte for byte (`token outputs: 10 of 10`; no key and no network;
  not in `make check`).
- `make tokens`: run `make baseline`, then count tokens with the
  Anthropic `count_tokens` API (`docs/TOKEN-BASELINE.md`; needs
  `ANTHROPIC_API_KEY` and network; not in `make check`).
- `build/langc [--kit] check [--json] PROG`: check PROG. Text: `ok` on
  stdout, or one line on stderr. `--json`: one JSON line
  (`docs/CHECK-JSON.md`).
- `build/langc [--kit] eval PROG NAME [ARGS...]`: the value of the def
  NAME.
- `build/langc [--kit] fmt PROG [--check]`: print the canonical text of
  PROG. With `--check`: no output and exit 0 when PROG is canonical.
- `build/langc [--kit] report PROG`: the JSON law report
  (`docs/REPORT-JSON.md`).
- `build/langc [--kit] ind PROG`: one line for each pair of transaction
  families, with the condition that makes the pair independent.
- `build/langc [--kit] mcp`: the MCP server (`docs/MCP.md`).
- `build/langc [--kit] circuit PROG [--field bn254|babybear] [--entries N] [--step FAMILY] [--witness FILE] [--compose DEF]`:
  write step circuit words (default `--field bn254`, `--entries 4`; `N`
  in 1 to 64). Use `--step FAMILY` when PROG has more than one step,
  `--witness FILE` for the witness block, or `--compose DEF` for the
  aggregation record (cannot combine with `--step`, `--witness` or
  `--entries`; assumes `rootInj`, K8).
- `build/halo2print`, `build/plonky3print` and `build/llzkprint` read
  circuit words and print the circuit for each back end.
- `build/langc [--kit] ir PROG`, `build/langc [--kit] abi PROG [--text]`
  and `build/langc [--kit] build PROG -o OUT [--runtime]`: the back end
  and the Wasm target (`docs/host/README.md`).
- `build/langc footprint MODULE.wasm`: the footprints of a built Wasm
  module. This verb has no kit mode.
- `build/quotientd`: the node. Its verbs are `run`, `ind`, `merge` and
  `query` on a built module. With no argument it prints its usage text.
- `build/tokcount`: the token tool (`--check`, `--estimate`, `--model`,
  `--request`, `--table`; `docs/TOKEN-BASELINE.md`).

`build/langc` with no argument writes a USAGE line and the usage text on
stderr, and exits 2.
`build/langc check examples/skill/g1-transfer.lang` exits 0 and prints
this line:

```text
ok
```

## Rules for a change

- `design/DESIGN.md` is verbatim. Do not edit it. A design change is a
  new paste and an open item.
- No run-time error: an abort is the value `nothing` (R0, `docs/PLAN.md`
  section 2).
- Type constructors: only the cell monad `Maybe` (with `Eff`, its Kleisli
  form on `State`) and its dual, the ledger residual (R1, section 3).
- Base names: only the names of section 4. Each one cites D1 or D2.
- Each body declares its footprint (`reads`, `writes`) as static key
  patterns. The checker proves the frame law (section 5).
- No clock words: a time word gives `REFUSE_TIME`.
- Keep each `.lang` file canonical:
  `build/langc [--kit] fmt FILE.lang --check` gives no output and exit 0.
  The fmt rows of `test/gate.sh` give the
  exceptions (the `test/fmt/` files).
- Put a test in a C tool in `test/` or in a `.lang` file, with a row in
  `test/gate.sh`. Do not add a new node, Python or shell test harness.
- Each example block of SKILL.md is byte equal to its file in
  `examples/skill/`, and each output block is the output of its command.
  The gate checks both (`skill quotes`, `skill outputs`). Change the file
  and the block together.
- No em-dash or en-dash outside `design/DESIGN.md`. The gate checks it.
- Repo text uses short sentences in the active voice.
- The gate does not compare the verbs in this file with the usage text.
  After a change to the usage text, compare them by hand.

## When to use quotient-lang

| Task | quotient-lang? | Use instead |
| --- | --- | --- |
| A transfer on a ledger: a step moves units from the sender to the receiver, and a debit from an account with 0 units gives `none` (G1) | yes | |
| A UTxO spend: a spend moves the value of an output to a different key, and a second spend of the same output gives `none` (G2) | yes | |
| A mempool merge: a mempool is a finite set of authorized transactions, thus a merge does not use the order of the two pools (G3) | yes | |
| A BLS quorum: `agg` joins a bag of signatures. A bag has no order, thus `agg` needs a commutative operation, and the checker gives `REFUSE_BAG_NONCOMM` without that law (G4) | yes | |
| A rollup of `Valid` claims: a claim changes a store with the Merkle root `r` into a store with the Merkle root `r2`, and `compose` joins two claims (G5) | yes | |
| A spending policy: `Policy` is the free bounded distributive lattice on `Owner`, `polNorm` gives the canonical antichain DNF, and `polAddr` with `polClauseProof` proves one clause under `O3` (`examples/policy.lang`, `examples/policy-norm.lang`, `examples/policy-addr.lang`) | yes | |
| A ZK step-circuit words stream or aggregation record: `langc circuit` emits step-relation words for BN254 or BabyBear (for `halo2print`, `plonky3print` and `llzkprint`) or a `Valid` aggregation record under `rootInj` (`test/circuit/step-default.lang`, `examples/compose-steps.lang`) | yes | |
| An EVM contract | no | Solidity or a different EVM language (quotient-lang has no EVM target) |
| A consensus protocol: leader election or fork choice | no | a protocol model (for example TLA+) and node code in a general-purpose language (quotient-lang states agreement as a fact about histories, not as a protocol) |
| A general application, a web service or a script | no | a general-purpose language, for example Rust or Python |
| A record ledger: records with no state transitions | no | a database |

## Files

- `design/DESIGN.md`: the request, the rulings, the rectification of the
  two designs, the D1 digest and the D2 text. It is verbatim. Do not edit
  it.
- `docs/PLAN.md`: the readings, the base names, the laws, the targets, the
  slices and the rulings.
- `README.md`: the overview and the table "When to reach for
  quotient-lang".
- `skills/quotient-lang/SKILL.md`: the skill for an agent. Its examples G1
  to G5 are the files of `examples/skill/`.
- `SPEC.md`: the specification.
- `src/`: `langc` (C99, TinyCC): the front end `src/front/`, the Wasm
  writer `src/wasm.c`, the circuit IR and field code (`src/circuit.c`,
  `src/fr.c`), the circuit printers (`src/halo2.c`, `src/plonky3.c`,
  `src/llzk.c`) and the MCP server `src/mcp.c`.
- `node/`: `quotientd`, the node, with its Wasm engine, SHA-256 and
  BLS12-381.
- `domain/domain.lang`: the domain. `examples/`: the example programs.
  `examples/demo/`: the demos E1 to E6.
- `test/`: the gate `test/gate.sh`, the C test tools (`test/*tool.c`,
  `test/halo2-reader.c`, `test/plonky3-reader.c`) and their rows.
  `test/circuit/`, `test/halo2/`, `test/plonky3/` and `test/llzk/` hold
  the T2 circuit and printer fixtures. `test/skill/` holds the negative
  SKILL.md fixtures. `test/baseline/` holds G1 to G5 in Python and in
  Rust (the crate `test/baseline/rust/`). `test/tokcount.c` is the token
  tool.
- `formers/FORMERS.md`: the type formers. `formers/tcc-wasm.md` gives their
  status on the tcc-wasm host.
- `probe/CAPABILITY.md`: the host probe.
- `docs/STATUS.md` and `docs/VALIDATION.md`: the status and the gate
  results.
- `docs/host/README.md`: how to build and test the host kit, and the CLI.
  `docs/CHECK-JSON.md`, `docs/MCP.md` and `docs/REPORT-JSON.md`: the JSON
  line, the MCP server and the law report.
- `docs/TOKEN-BASELINE.md`: the token comparison of G1 to G5 in
  quotient-lang, Python and Rust (A6).
