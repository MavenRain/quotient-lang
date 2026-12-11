# quotient-lang

quotient-lang is a Cubical TT language for the core logic of a quotient
blockchain. A transaction body declares the keys that it reads and the keys
that it writes. The checker proves that each step keeps to that footprint,
and so it derives that two independent transactions commute. Histories that
differ only in the order of independent transactions are one value. No
program that compiles can trap: an abort is the value `nothing`.

## When to reach for quotient-lang

| Task | quotient-lang? | Use instead |
| --- | --- | --- |
| A transfer on a ledger: a step moves units from the sender to the receiver, and a debit from an account with 0 units gives `none` (G1) | yes | |
| A UTxO spend: a spend moves the value of an output to a different key, and a second spend of the same output gives `none` (G2) | yes | |
| A mempool merge: a mempool is a finite set of authorized transactions, thus a merge does not use the order of the two pools (G3) | yes | |
| A BLS quorum: `agg` joins a bag of signatures. A bag has no order, thus `agg` needs a commutative operation, and the checker gives `REFUSE_BAG_NONCOMM` without that law (G4) | yes | |
| A rollup of `Valid` claims: a claim changes a store with the Merkle root `r` into a store with the Merkle root `r2`, and `compose` joins two claims (G5) | yes | |
| An EVM contract | no | Solidity or a different EVM language (quotient-lang has no EVM target) |
| A consensus protocol: leader election or fork choice | no | a protocol model (for example TLA+) and node code in a general-purpose language (quotient-lang states agreement as a fact about histories, not as a protocol) |
| A general application, a web service or a script | no | a general-purpose language, for example Rust or Python |
| A record ledger: records with no state transitions | no | a database |

`skills/quotient-lang/SKILL.md` gives the examples G1 to G5 (the files of
`examples/skill/`). `AGENTS.md` gives the loop and the commands for an
agent.

## Status

S18: policy normal forms. `Policy` is the free bounded distributive
lattice on the slot `Owner`. `polNorm` gives the normal form, `polAddr`
gives its Merkle address, and `polClauseProof` with `polClauseVerify`
shows one clause of a policy (`polClauseSound`, under O3).
S17: the ZK circuit IR (T2). `langc circuit` emits step-relation words
(BN254 and BabyBear), `--witness FILE` emits the witness block and
`--compose DEF` emits the aggregation record. `halo2print`,
`plonky3print` and `llzkprint` print circuits from the words stream.
S16: the token comparison (A6). G1 to G5 are also in Python and in Rust
(`test/baseline/`). `docs/TOKEN-BASELINE.md` gives the bytes, the SHA-256
and an offline token estimate (`ceil(bytes / 4)`) of each of the 15
files, and `test/tokcount.c` checks them. S15: the skill
(`skills/quotient-lang/SKILL.md`), the graded examples G1 to G5
(`examples/skill/`), `AGENTS.md` and this table (A3 and A5). The code is
the permit-lang 18deea2 kernel with R0 (no trap) and
`REFUSE_NOT_IN_DESIGN` (S1). The slices S2 to S8 add the types of the
design: the value layer (`Amount` with `Maybe` arithmetic, `Bag`, `Value`,
`Balance`, `Delta`; S2), the set layer (`Pfin`, `Key`, `Footprint`; S3),
the transaction layer (`Body`, `Witness`, `AuthTx`, `Mempool`, `Sig`,
`agg`, `QC`; S4), the footprint checker with `State`, `Eff`, `step` and
`Ind` (S5), `Trace` and `Blockchain` (S6), `Ledger` with `apply` and
`query` (S7), and `FinMap`, `root`, `UTxO`, `Valid` and `compose` (S8).
Two targets exist: the Wasm step modules with their footprints and the
node `quotientd` (T1; S9, S10 and S10b), and the JSON law report
`langc report` (T3, S11). The agent items A1, A2 and A4 exist:
`langc fmt` (S12), `langc check --json` (S13) and `langc mcp` (S14). The
next slice is S19 (the close).
`SPEC.md`, `docs/STATUS.md` and `docs/VALIDATION.md` are kit text until
S19. `docs/PLAN.md` section 12 gives each slice.

S17 (T2) adds `langc circuit`.
`build/langc --kit circuit PROG --compose DEF` writes the aggregation
record of the compose def `DEF`: one line of numeric words whose first
word is `4`, with the assumption `rootInj`. `examples/compose-steps.lang`
gives a compose example with three distinct Merkle roots.

S18 adds the policy layer. `examples/policy.lang` shows the `Policy`
family and `polSat`. `examples/policy-norm.lang` shows `polNorm`.
`examples/policy-addr.lang` shows `polAddr` and a clause proof:
`build/langc --kit check examples/policy-addr.lang`. `docs/PLAN.md`
section 4 gives the privacy cost of a flat reveal and of a clause
proof.

## Files

- `design/DESIGN.md`: the request, the rulings, the rectification of the
  two designs, the D1 digest and the D2 text. It is verbatim. Do not edit
  it.
- `docs/PLAN.md`: the readings, the base names, the laws, the targets, the
  slices and the rulings.
- `AGENTS.md`: how an agent works in this repo.
- `skills/quotient-lang/SKILL.md`: the skill for an agent. Its examples G1
  to G5 are the files of `examples/skill/`.
- `SPEC.md`: the specification (kit text until the close slice S19).
- `src/`: `langc` (C99, TinyCC): the front end `src/front/`, the Wasm
  writer `src/wasm.c` and the MCP server `src/mcp.c`.
- `node/`: `quotientd`, the node, with its Wasm engine, SHA-256 and
  BLS12-381.
- `domain/domain.lang`: the domain. `examples/`: the example programs.
  `examples/demo/`: the demos E1 to E6.
- `test/`: the gate `test/gate.sh`, the C test tools (`test/*tool.c`) and
  their rows. `test/skill/` holds the negative SKILL.md fixtures.
  `test/baseline/` holds G1 to G5 in Python and in Rust (the crate
  `test/baseline/rust/`). `test/tokcount.c` is the token tool.
- `formers/FORMERS.md`: the type formers. `formers/tcc-wasm.md` gives their
  status on the tcc-wasm host.
- `probe/CAPABILITY.md`: the host probe.
- `docs/STATUS.md` and `docs/VALIDATION.md`: the status and the gate
  results (kit text until S19).
- `docs/host/README.md`: how to build and test the host kit, and the CLI.
  `docs/CHECK-JSON.md`, `docs/MCP.md` and `docs/REPORT-JSON.md`: the JSON
  line, the MCP server and the law report.
- `docs/TOKEN-BASELINE.md`: the token comparison of G1 to G5 in
  quotient-lang, Python and Rust (A6).

## Gate

```
make -j 2 check
```

Two extra targets check the token baseline (neither is in `make check`):

- `make baseline`: build the Rust crate in `test/baseline/rust/`, run the
  15 `langc eval` rows and the 10 baseline programs, and compare each
  output byte for byte (`token outputs: 10 of 10`; no key and no network).
- `make tokens`: run `make baseline`, then count tokens with the
  Anthropic `count_tokens` API (needs `ANTHROPIC_API_KEY` and network).

## License

MIT OR Apache-2.0.
