# Validation

Date: 2026-12-12. TinyCC: `0.9.28rc 2026-09-04 mob@0fb54300` (AArch64 Darwin).
Host executable: `build/langc` at `050b1d4` plus S19 close working tree (u1 to
u8 and staged close review fixes; prior to the S19 commit).

`make -B check` passes with zero failures: it compiles 20 `tcc -Werror` lines
and 20 `cc -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only` lines
(`check-clang`), builds 20 binaries (`langc`, `fronttool`, `pathtool`,
`notraptool`, `reporttool`, `fmttool`, `nodetool`, `shatool`, `blstool`,
`quotientd`, `mcptool`, `wasmreadtool`, `skilltool`, `tokcount`, `halo2print`,
`halo2-reader`, `plonky3print`, `plonky3-reader`, `llzkprint`, `frtool`), and
runs `wasmreadtool`, `halo2-reader`, `plonky3-reader`, `frtool`, `test/gate.sh`,
`test/review.sh`, `fronttool`, `pathtool`, `reporttool`, and `fmttool`. On the
final S19 close serial gate, `make -B check` exited 0 (peak RSS below the 4 GiB
cap) with `gate: 0 failures` across 85 examples, 30 parse refusals, 281 check
refusals, 10 kit-only refusals, 271 evals, 86 Wasm/notrap/nodetool modules,
6013 differential cases (0 mismatches), 1818 step runs, 323 report rows, 90 fmt
examples, 34 check-JSON rows, 8 MCP rows (4 tools, 11 circuit parity checks), 5
skill checks (5 quotes, 21 outputs, 4 negatives), 15 token hashes, and all S17
circuit and printer suites. Offline targets validated separately: `make
halo2-check` (4 accepted, 8 rejected), `make plonky3-check` (2 accepted, 4
rejected, 0 warnings), and `make baseline` (`token outputs: 10 of 10`). `make
tokens` (live API token count) was not run (no API key).

See `docs/PLAN.md` section 12 for the full slice table and `probe/CAPABILITY.md`
for the guarded host probe.

The S0 seed (`c85f3dc`) initializes the repository from `lang-template` with
the `tcc-wasm` host files, `design/DESIGN.md`, `docs/PLAN.md`, `README.md`, and
`AGENTS.md`. Its initial gate checks 9 parse refusals, 19 check refusals, 32
evals, 10 lowered modules, 13 Wasm modules, and 813 differential cases with 0
mismatches.

The S1 review (`32b4930`) ports the cubical kernel and R0 total arithmetic from
`permit-lang` `18deea2` (tree `fc4f8475`), adds `REFUSE_NOT_IN_DESIGN`, and
completes the footprint survey. The gate checks 31 examples, 16 parse refusals,
160 check refusals, 10 kit-only refusals, 86 evals, 4 notrap modules, 7 notrap
bad rows, 33 Wasm modules, and 1088 differential cases. Mutation testing kills
7 of 8 mutants (1 equivalent).

The S2 review (`92ec349`) adds checked `Amount`, `Maybe`, `Asset`, `Bag`,
`Value`, `Balance`, `Delta`, `Balanced`, `REFUSE_OVERFLOW`, laws `L1` and `L8`,
and the `K7` `conv_system_same` fast path in `src/front/eval.c`. The gate
checks 31 examples, 16 parse refusals, 154 check refusals, 90 evals, 33 Wasm
modules, and 2293 differential cases. Mutation testing kills 20 of 20
non-equivalent mutants (1 equivalent, `SIG_DEFINED`).

The S3 review (`b2be134`) adds `Pfin`, `pfinIn`, `union`, `Key`, `Footprint`,
and law `L2`. The gate checks 33 examples, 16 parse refusals, 158 check
refusals, 98 evals, 35 Wasm modules, and 2293 differential cases. Mutation
testing kills 11 of 12 mutants (`KEY-SPLICE-2` equivalent).

The S4 review (`c940cfe`) adds `Body`, `Witness`, `Authorized`, `AuthTx`,
`Mempool`, `Digest`, `Sig`, `agg`, `QC`, `REFUSE_WITNESS_READ`, and law `L5`.
The gate checks 37 examples, 16 parse refusals, 171 check refusals, 106 evals,
39 Wasm modules, and 2293 differential cases. Mutation testing kills 14 of 15
mutants (`AUTH-SPLICE-2` equivalent).

The S5 review (`32a1fef`) adds `State`, `Eff`, `step`, static `reads`/`writes`
footprints, the frame-law checker, the `Ind` matrix (`langc ind`), the
`REFUSE_FOOTPRINT_*` family, and law `L3`. The gate checks 56 examples, 18
parse refusals, 215 check refusals, 134 evals, 58 Wasm modules, 2350
differential cases, and 27 `ind` rows. Mutation testing kills 8 of 8 mutants.

The S6 review (`2c7dda6`) adds `Trace`, `traceSwap`, surface sugar (`++`,
`[t]`, `[[ ]]`, `<|`), `Blockchain`, dependence `D`, X4/X10 refusals,
`REFUSE_EQ_UNDECIDABLE`, and laws `L4` and `L9`. The gate checks 68 examples,
28 parse refusals, 244 check refusals, 170 evals, 70 Wasm modules, and 2361
differential cases. Mutation testing kills 16 of 16 mutants.

The S7 review (`36fc8e9`) adds `Ledger`, `apply`, `query`, `[[ ]]N`, prefix
`<=`, `Compatible`, the operational Foata decider (soundness open), and law
`L6`. The gate checks 74 examples, 30 parse refusals, 249 check refusals, 184
evals, 76 Wasm modules, and 2375 differential cases. Mutation testing kills 5 of
5 mutants.

The S8 review (`8b0f52a`) adds `FinMap`/`Store`, `canon`, `storeRoot`,
`inclVerify`/`inclSound` (`O3`), `UTxO`, `Valid`, `compose` (`O1`), and law
`L7`. The gate checks 81 examples, 30 parse refusals, 263 check refusals, 204
evals, 83 Wasm modules, and 3516 differential cases. Mutation testing kills 26 of
26 mutants.

The S9 review (`8aaaea5`) implements T1 part 1: Wasm `step_<Family>` exports,
the static buffer ABI, custom section `quotient.footprint`, `langc footprint`,
and expanded `notraptool` bad rows. The gate checks 81 examples, 218 evals, 8
step evals, 11 notrap bad rows, 6 footprint bad rows, 82 Wasm and notrap
modules, 4 Wasm refusals, 12 step exports, 30 footprint modules, 5307
differential cases, and 1791 step runs. Mutation testing kills 45 of 45 mutants.

The S10 review (`aa2758b`) implements T1 part 2: `build/quotientd` (`run`,
`ind`, `merge`, `query`), the C99 Wasm MVP interpreter, FIPS 180-4 SHA-256, N6
run-time rejections (`malformed`, `badWitness`), and demos `E1` to `E6`. The
gate expands to 8 footprint bad rows, 5559 differential cases, 82 `nodetool`
modules, 7 SHA-256 vectors, 18 `quotientd` rows, 8 query rows, and 18 demo
rows. Mutation testing kills 50 of 50 mutants.

The S10b review (`1df4ec7`) implements T1 part 3: own C99 BLS12-381 min-pk PoP
verification in `build/quotientd` and N6 `badSig`/`badKey` rejections. The gate
adds 512 node integer encoding checks, 425 BLS12-381 checks (146 field, 109
curve, 32 pairing, 65 hash, 73 verify), and signature/poison `quotientd` rows.
Mutation testing kills 12 of 12 mutants.

The S11 review (`893e91b`) implements T3: `langc report` JSON v1 law, shard
(`X20`), dependence surface (`X21`), and assumption reporting, plus
`docs/REPORT-JSON.md` and `build/reporttool`. The gate adds 310 report rows and
`report regressions: passed`. Mutation testing kills 18 of 18 mutants.

The S12 review (`3a99111`) implements A1: `langc fmt [--check]` canonical
printing and `build/fmttool`. The gate adds 86 fmt examples, 218 fmt evals, 12
fmt goldens, 9 fmt refusals, and 15 `fmttool` checks. Mutation testing kills 6
of 6 mutants.

The S13 review (`4624124`) implements A2: `langc check --json` with byte spans,
27 ASD-STE100 `REFUSE_*` hints, deterministic fixes, and `docs/CHECK-JSON.md`.
The gate adds 34 JSON rows, 27 of 27 refusal code checks, 31 fix checks, and 9
usage/IO checks. Mutation testing kills 9 of 9 mutants.

The S14 review (`4e6ebe2`) implements A4: `langc mcp` JSON-RPC 2.0 stdio server
with 3 initial tools (`check`, `fmt`, `report`), `docs/MCP.md`, and
`build/mcptool`. The gate adds 6 MCP rows, 3 of 3 negatives, 3 of 3 tools, 1 of
1 long-line check, 2 of 2 stdio checks, and 3 of 3 CLI-equal checks. Mutation
testing kills 10 of 10 mutants.

The S15 review (`f0a0abd`) implements A3 and A5: `skills/quotient-lang/SKILL.md`
with graded examples `G1` to `G5`, `build/skilltool`, and the byte-equal
when-to-use table in `AGENTS.md` and `README.md`. The gate adds 5 of 5 skill
checks, 5 of 5 skill quotes, 21 of 21 skill outputs, and 3 of 3 skill negatives
(expanded to 4 of 4 in S16). Mutation testing kills 9 of 9 mutants.

The S16 review (`ffb4d1c`) implements A6: `docs/TOKEN-BASELINE.md`, Python and
Rust G1 to G5 reference copies, `build/tokcount`, and `make baseline`/`tokens`.
The gate adds 4 of 4 skill negatives, 15 of 15 token hashes, and offline
estimate verification. Mutation testing kills 7 of 7 non-equivalent mutants
(`M4a` equivalent).

The S17 review (`78a8c72`) implements T2: `langc circuit` (BN254 and BabyBear,
`--entries`, `--step`, `--witness`, `--compose`), `src/fr.c`, and standalone
printers `build/halo2print`, `build/plonky3print`, and `build/llzkprint`. The
gate expands to 82 examples, 83 Wasm modules, 13 step exports, 31 footprint
modules, 5788 differential cases, 1818 step runs, 314 report rows, 87 fmt
examples, circuit checks (7 goldens, 12 refusals, 13 usage, 2 witness goldens,
2 witness prefixes, 6 witness refusals), 77 `fr` vectors, Halo2 checks (5
reader, 6 writer refusals, 2 print, 10 refusals, 4 recipe), Plonky3 checks (6
reader, 6 writer refusals, 4 render, 2 print, 10 refusals, 4 recipe), and LLZK
checks (5 print, 3 steps, 17 refusals). Mutation testing kills 8 of 8 mutants.
Offline Rust gates pass `make halo2-check` (4 accepted, 8 rejected) and `make
plonky3-check` (2 accepted, 4 rejected, 0 warnings).

The S18 review (`050b1d4`) adds `Policy` HIT lattice laws, `SpendPolicy`
canonical antichain normal forms (`polNorm`, `polEq`, `polReadback`,
`polNormSection`), `PolicyExpr`, Merkle policy addresses (`polAddr`,
`polClauseProof`, `polClauseVerify`, `polClauseSound`), and `O3` symbol
`polLeafInj`. The gate expands to 85 examples, 281 check refusals, 266 evals,
86 Wasm and `nodetool` modules, 6012 differential cases, 323 report rows, and
90 fmt examples (266 fmt evals). Mutation testing kills 26 of 26 mutants.

The S19 review (u1 to u8 plus close-review fixes in working tree on `050b1d4`)
closes the plan across three code units and the final close documents: u3 fixes
K10 via lazy path-eta in `nfrMk`/`nfrMeet`/`nfrJoin` so 3-factor 8-clause
`polNorm` passes at about 150 MiB RSS on an isolated single-policy
`SpendPolicy` check (without `PolicyExpr`) and 336.9 MiB RSS on the combined
`examples/policy-norm.lang` (`--kit check`; 336.8 MiB for `eval eq3Factor`; +4
evals 266 to 270, +1 differential 6012 to 6013, 3 of 3 mutants killed); u4
closes K9 (2) via `polClauseSat` (O3, law-only) and `peClauseSat` (O3-free) (+1
eval 270 to 271, +21 single-trigger `fronttool` rows exercising
`text_names_block` loading of `policy_expr_source` and `policy_norm_source`
helpers, plus `front_load` OOM diagnostic regression checks, 9 of 9 mutants killed); u5 adds the 4th MCP tool
`circuit` with full CLI parity (`mcp rows: 6 to 8`, `mcp tools: 3/3 to 4/4`,
`mcp circuit: 11 of 11` including integral JSON number forms, `--` path
separation, and per-PID temp cleanup in `test/mcptool.c`, 12 of 12 mutants
killed); u6 updates `skills/quotient-lang/SKILL.md` for S17 circuit and S18/S19
policy forms (verified by `build/skilltool`, 16 hand transcripts, and full
serial gate); u7 writes `SPEC.md`, `probe/CAPABILITY.md`, `docs/VALIDATION.md`,
and `docs/STATUS.md` and fixes O3/example count drift in `docs/REPORT-JSON.md`
and `docs/CHECK-JSON.md`; u8 updates `docs/PLAN.md`, `README.md`, and
`AGENTS.md` and closes the plan with a final serial `make -B check` gate.
