# quotient-lang status

As of 2026-12-12 (S19 close), `quotient-lang` completes milestones M0, M1, M2,
and the agent suite A1 to A6 across slices S0 to S19. All three targets (T1
Wasm STF and `build/quotientd` C node, T2 ZK circuit IR and Halo2/Plonky3/LLZK
printers, T3 JSON law report) and all six agent tools (`fmt`, `check --json`,
`SKILL.md` with G1 to G5, `mcp` with 4 tools, `AGENTS.md`/`README.md` table,
and `TOKEN-BASELINE.md`) are implemented and gated under `make check`. M3
hardening is partial: R0 trap-freedom verification, per-slice mutation testing,
and the S19 K10 arena fix are done, while in-circuit recursive proof
verification (`K8`), multi-signature aggregation (`O2`), general policy
completeness/retraction (`K9 (1)` and `K9 (3)`), and Foata decider soundness
remain open.

## Implemented

- **Type formers (F1 to F15, `formers/tcc-wasm.md`)**: `F1` Product (`Prod`),
  `F2` Coproduct (`Sum`; `Unit` is a `VIS_GUEST` builtin and `Empty` is a
  domain family), `F3` `Option`, `F4` kit-only `List` (`VIS_CELL`; guest
  programs use `FreeMon`), `F5` Monad (`Option`, `Sum E`, `List`), `F6`
  structural `fold` (check-time `Tree`, domain HITs), `F7` bounded kit-only
  `unfold` (`VIS_CELL`), `F8` `filter`, `F9` non-dependent functions
  (check-time; Wasm refuses runtime closures), `F10` dependent types over
  `Type 0`, `Nat`, `Size`, `Charter`, and `Digest`, `F11` Sigma with eta,
  `F12` cubical equality (`Path`/`PathP`/`I`/`refl`/`sym`/`funExt`/`hcomp`/
  `Glue` + `trans`/`ua`), `F13` equality congruence and transport
  (`cong`/`transp` + `transport`/`subst`/`J`/`JRefl`; separately `Fin n` is a
  `VIS_INTERNAL` kit-only builtin refused on Wasm), `F14` two universes
  `Type 0 : Type 1`, and `F15` domain/spliced HITs and indexed families.
- **Core types and operations (`domain/domain.lang`, `src/front/front.c`)**:
  checked `Amount` (`amountAdd`, `amountSub`), `Bag` (`bagFold`, `L1`),
  `Value`/`Balance`/`Delta`/`Balanced` (`L8`), `Pfin` (`union`, `L2`),
  `Key`/`Footprint`, `State`/`Eff`/`step` with static `reads`/`writes` frame
  check and `Ind` matrix (`L3`), `Body`/`Authorized`/`AuthTx`/`Mempool` (`L5`),
  `QC`, `Trace`/`Blockchain` (`L4`, `L9`), `Ledger`/`Nerode`/Foata decider
  (`L6`), `Store`/`UTxO`/`canon`/`storeRoot`/`inclVerify`/`inclSound` (`O3`),
  `Valid`/`compose` (`L7`, `O1`), and `Policy`/`SpendPolicy`/`PolicyExpr`
  normal forms (`polNorm`, `polEq`, `polReadback`, `polNormSection`), Merkle
  policy addresses (`polAddr`, `polClauseProof`, `polClauseVerify`,
  `polClauseSound`), and selective clause satisfaction (`polClauseSat`,
  `peClauseSat`, S19 u4).
- **Target T1 (`src/front/lower.c`, `src/wasm.c`, `node/`)**: Wasm 1.0 MVP step
  exports (`step_<Family>`, optional `witnessOk_<Family>` and `keyOk_<Family>`),
  `quotient.footprint` custom section v3, `langc footprint`, trap-freedom gate
  `build/notraptool`, and `build/quotientd` (`run`, `ind`, `merge`, `query`)
  with own C99 Wasm interpreter, SHA-256, BLS12-381 min-pk PoP, and demos E1 to
  E6.
- **Target T2 (`src/circuit.c`, `src/fr.c`, `src/halo2.c`, `src/plonky3.c`,
  `src/llzk.c`)**: `langc circuit` for BN254 and BabyBear with `--entries`,
  `--step`, `--witness`, and `--compose`; standalone printers `build/halo2print`,
  `build/plonky3print`, and `build/llzkprint`; offline Rust prover targets
  `make halo2-check` and `make plonky3-check`.
- **Target T3 (`src/front/json.c`, `docs/REPORT-JSON.md`)**: `langc report`
  single-line JSON v1 law, shard, dependence surface, and assumption report.
- **Agent suite A1 to A6**: `langc fmt [--check]` (`src/front/fmt.c`),
  `langc check --json` with spans, 27 `REFUSE_*` hints, and deterministic fixes
  (`docs/CHECK-JSON.md`), `skills/quotient-lang/SKILL.md` with G1 to G5 and
  S17/S18 reference (`test/skilltool.c`), `langc mcp` JSON-RPC 2.0 stdio server
  exposing `check`, `fmt`, `report`, and `circuit` (`src/mcp.c`, `docs/MCP.md`,
  `test/mcptool.c`), `AGENTS.md`/`README.md` routing table, and
  `docs/TOKEN-BASELINE.md` (`test/tokcount.c`).

## Remaining open work

1. **In-circuit recursive proof verifier (`K8`)**: `langc circuit --compose DEF`
   emits an aggregation record (word `4`) assuming `O1` (`rootInj`), refused by
   the three printers. An in-circuit verifier needs a recursive proving backend
   and SNARK-friendly hash instantiation.
2. **General policy completeness (`K9 (1)`)**: proving
   `polClauseVerify c (polClauseProof c a) = polRoot a` universally over
   quantified clauses and normalized antichains (beyond closed `refl` examples)
   needs induction lemmas over the Merkle spine and antichain membership.
3. **Policy normalization retraction (`K9 (3)`)**: proving
   `polReadback (polNorm p) = p` in `Policy Owner` (dual to `polNormSection`)
   needs a cubical absorption/distribution normal-form retraction proof on the
   `Policy` HIT.
4. **Commutative signature aggregation (`O2`)**: `build/quotientd` verifies
   single BLS12-381 min-pk PoP signatures per line; aggregating a `Bag Sig` into
   one verified multi-signature requires protocol-level rogue-key / PoP
   registry tracking and multi-sig batch verification in `node/`.
5. **Foata decider soundness (`Q-S7-4 (a)`)**: `foataEq` decides trace equality
   and prefix operationally; constructing a cubical `Path Trace` soundness proof
   from `foataEq t u = true` remains open.
6. **M3 production hardening**: general performance profiling beyond the S19
   K10 `polNorm` arena fix and proof-carrying execution certificates remain
   outside the S19 close scope.

## Known limits

- **Arena memory cap (1 GiB)**: `ARENA_LIMIT_BYTES` in `src/main.c:18` and
  `MCP_ARENA_LIMIT_BYTES` in `src/mcp.c:17`. S19 u3 (`Q-S19-6 (a)`) resolved K10 for 3-factor 8-clause
  `polNorm` via lazy path-eta (`nfrMk`/`nfrMeet`/`nfrJoin`), cutting RSS to
  about 150 MiB on an isolated single-policy `SpendPolicy` check (without
  `PolicyExpr`) and 336.9 MiB RSS on the combined repository example
  `examples/policy-norm.lang` (`--kit check`; 336.8 MiB for `eval eq3Factor`);
  very large symbolic normalizations (for example 5+ factor exponential clause
  expansions) still hit `OOM`.
- **Single-file input and size caps**: one source file per invocation (no
  `import`), capped at 1 MiB (`SOURCE_MAX_BYTES`, `src/front/front.h:8`); MCP
  JSON-RPC lines capped at 1 MiB (`MCP_LINE_MAX_BYTES`, `src/mcp.h:14`).
- **Checker, evaluator, and Wasm depth/fuel caps**: parser depth 1000
  (`src/front/parser.c:20`), check depth 2000 (`src/front/check.c:15`), eval
  depth 2000 and fuel 20000000 (`src/front/core.h:14-15`), IR print depth 4000
  (`src/front/lower.c:17`), Wasm nesting 2000 (`src/wasm.c:38`), IR heap limit
  `1 << 27` words (`src/ir.h:90`).
- **Wasm lowering host limits (F6, F9)**: runtime closures refuse with
  `REFUSE_RUNTIME_CLOSURE` (`src/front/lower.c:570`) and runtime `Tree`
  recursion refuses with `REFUSE_RUNTIME_TREE` (`src/front/lower.c:1123`).
- **Circuit lowering bounds (`src/circuit.h:17-18`, `src/circuit.c:16-22`)**:
  `--entries` bounded to `1`..`64` (default `4`), loop unroll cap 1024, depth
  4000, block cap 16, and BabyBear values `< 2^29` (`noOverflow`).
- **Evaluator and node step argument limits**: `Size` step arguments are capped
  at `STEP_SIZE_MAX = 65535` in `langc eval` (`src/front/check.c:6480,6515`,
  `Q-S9-13 (a)`) and `quotientd` (`node/quotientd.c:446,456`, `Q-S10-24 (a)` /
  `Q-S10-25 (a)`).
- **Assumptions `O1` and `O3`**: `Valid` composition assumes `rootInj` (`O1`),
  and Merkle inclusion/policy soundness assume `nodeDigestInj`, `storeLeafInj`,
  `nodeNotEmpty`, and `polLeafInj` (`O3`). Both are tracked and reported by
  `langc report` and `langc check --json`.
- **Kernel divergence `K7`**: `conv_system_same` in `src/front/eval.c` is a
  performance fast path not present in upstream `permit-lang` `18deea2` and
  must be preserved across any kernel repin.

## Internal boundaries

- **Front end and cubical kernel (`src/front/`)**: `lexer.c`, `parser.c`,
  `core.h`, `check.c`, `eval.c`, and `front.c` parse, splice the domain prelude
  (`domain/domain.lang` compiled into `build/domain.c` plus generated splices
  in `src/front/front.c`), enforce guest vs `--kit` visibility and all 27
  `REFUSE_*` rules, and normalize terms. `fmt.c` implements canonical printing,
  and `json.c` implements `langc check --json` and `langc report`. Checked by
  `build/fronttool`, `build/pathtool`, `build/reporttool`, `build/fmttool`, and
  `test/gate.sh`. Guest programs cannot use `VIS_INTERNAL` items (`Nat`,
  `Flag`, `Fin`, `Map`, `NonZero`, their operations, non-`Amount` numerals, and
  `state`, refused with `REFUSE_KIT`) or `VIS_CELL` items (`List`, `nil`,
  `cons`, `unfold`, refused with `REFUSE_CELL`) without `--kit`.
- **Lowering and Wasm target (`src/front/lower.c`, `src/ir.h`, `src/wasm.c`,
  `src/wasmop.h`)**: lowers checked definitions and `step` families to typed IR
  and Wasm 1.0 MVP with custom section `quotient.footprint` v3. Checked by
  `wasm-validate`, `build/notraptool`, and differential tests in `test/gate.sh`.
- **Batch C node (`node/`)**: `quotientd.c`, `engine.c`, `wasmread.c`,
  `sha256.c`, and `bls12381.c` execute lowered Wasm modules offline without
  external Wasm or crypto runtimes. Checked by `build/wasmreadtool`,
  `build/nodetool`, `build/shatool`, `build/blstool`, and `test/gate.sh`.
- **Circuit IR and printers (`src/circuit.c`, `src/fr.c`, `src/halo2.c`,
  `src/plonky3.c`, `src/llzk.c`)**: lowers single-step relations and `--compose`
  records to field-element circuits and prints standalone Halo2, Plonky3, and
  LLZK outputs. Checked by `build/frtool`, `build/halo2-reader`,
  `build/plonky3-reader`, `test/gate.sh`, and offline `make halo2-check` /
  `make plonky3-check`.
- **CLI driver, MCP server, and agent tools (`src/main.c`, `src/mcp.c`,
  `skills/quotient-lang/SKILL.md`, `test/mcptool.c`, `test/skilltool.c`,
  `test/tokcount.c`)**: dispatches the 11 CLI verbs, runs the 4-tool JSON-RPC
  MCP loop with isolated 1 GiB arenas, and verifies skill quotes/outputs and
  token baselines.
