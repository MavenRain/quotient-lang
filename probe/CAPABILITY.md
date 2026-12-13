# Host capability probe: tcc-wasm

Date: 2026-12-11. Host tree: `/Users/oobi/Documents/quotient-lang` at `050b1d4`
plus S19 working tree (u2 to u7; read only during the probe). Driver:
`build/langc` (built 2026-12-11 11:57:38 PST, 1292080 bytes) and
`build/quotientd` (built 2026-12-11 11:57:38 PST, 199536 bytes). `make -q -C
/Users/oobi/Documents/quotient-lang build` exited 0 (`u7-probe.log:1`). Tool
versions matched `PIN`: `tcc 0.9.28rc 2026-09-04 mob@0fb54300 (AArch64 Darwin)`,
`node v23.10.0`, and `wasm-validate 1.0.39`. Host load averages at start
(`uptime`): `14.10 13.35 9.50`; each wall time is an upper bound under host
load.

To run the probe again: run `errand run
~/Documents/quotient-lang-work/s19/u7-probe.lang main` using the external
`errand-lang` CLI on `PATH` (not this repo's `build/langc`, which has no `run`
verb and uses `build/langc fmt FILE --check`; proof-driven `errand-lang`
runner, 16 `Path` laws, canonical `errand fmt --check` exit 0; writes external
local work fixtures and logs only under
`~/Documents/quotient-lang-work/s19/u7-probe/` with `rows.tsv` and
`u7-probe.log`). Each of the 72 steps runs below `probe/guard.py --rss-mb 4096
--timeout 120 --`, which stops a command above 4096 MB resident memory or above
120 s wall time. No step timed out or tripped the memory cap. The largest
process in the probe used 569.7 MB (`circuit-compose` on
`examples/compose-steps.lang`, `u7-probe.log:91`).

Note on guest mode vs kit mode: default `build/langc` runs in guest mode,
admitting `VIS_GUEST` builtins (including `I`, `i0`, `i1`, `Path`, `PathP`,
`refl`, `sym`, `cong`, `funExt`, `transp`, `hcomp`, `Glue`, `glue`, `unglue`,
and numerals checked against `Amount`) plus `domain/domain.lang`
(`src/front/check.c:186-256,3372-3381`). Guest mode refuses `VIS_INTERNAL`
items (`Nat`, `Flag`/`flagYes`/`flagNo`/`flagIf`, `Fin`/`finAdd`/`finNeg`,
`Map`/`mapEmpty`/`mapGet`/`mapSet`, `NonZero`/`nonZero`/`nonZeroValue`, `nat*`
ops, non-`Amount` numerals, and `state` declarations) with `REFUSE_KIT`, and
refuses `VIS_CELL` cons-list items (`List`, `nil`, `cons`, `unfold`) with
`REFUSE_CELL` (`src/front/check.c:2878-2924,5935-5936`). In `u7-probe.lang`,
steps that probe `Nat`, `--kit` examples (such as `paths.lang`, `equality.lang`,
and `circle.lang` that use `Nat`/`Fin`), and Section 7 to 9 probe fixtures pass
`--kit` (even though `I` and cubical `Path` primitives are `VIS_GUEST`).

## Questions

Each host must answer these questions. Each answer is one numbered section
below. An answer sets the status of a former in `formers/tcc-wasm.md`.

| Question | Section | Formers |
|---|---|---|
| Which commands check a file, print a normal form, build and run? | 1 | all |
| Does the host take several files, or must the driver join them? | 2 | all |
| Which recursion does the host accept, and how does it refuse the rest? | 3 | F6, F7 |
| Which `Nat` primitives exist? Does `Nat` have an eliminator? | 4 | F6, F7 |
| How does a result leave the host? | 5 | target |
| What do check and build cost (time and resident memory) at N = 100 and N = 1000? | 6 | all |
| Can a family take a parameter? Can a constructor of such a family appear in a term? | 7 | F4, F12, F15 |
| Can a program project a Sigma? Does the kernel accept Sigma eta? | 8 | F11 |
| How does a program use equality: transport, cong, an index type? | 9 | F12, F13 |
| How does the host report an axiom? | 10 | R2 |

## 1. Commands

| Job | Command | Result |
| --- | --- | --- |
| Usage | `build/langc` | Exit 2, stderr `langc: USAGE: -: expected a command and a program path` plus 11-verb usage block (`u7-probe.log:7`). |
| Check | `build/langc [--kit] check [--json] FILE` | Exit 0, stdout `ok` (3 B) in plain mode (`check-g1`, `u7-probe.log:13`) or 1 JSON line with `--json` (`json-clean`, 312 B, `u7-probe.log:325`). Exit 1 on refusal, exit 2 on usage or IO error. |
| Print normal form | `build/langc [--kit] eval FILE NAME [ARGS...]` | Exit 0, prints normalized value (`eval-g1` `paidOnce` prints `some (szS (szS (szS sz0)))`, 27 B, `u7-probe.log:19`). |
| Lower / ABI / Ind | `build/langc [--kit] ir FILE`, `abi FILE --text`, `ind FILE` | Exit 0: `ir-e1` (488 B, `u7-probe.log:25`), `abi-e1` (21 B, `:31`), `ind-g1` (96 B, `:37`). |
| Build | `build/langc [--kit] build FILE -o OUT [--runtime]` | Exit 0, 0 B stdout; writes a WebAssembly 1.0 MVP module (`build-e1` writes 510 B `e1.wasm`, `:43`; passes `wasm-validate` `:49`, `notraptool` `:55`, and `langc footprint` 343 B `:61`). |
| Run | `build/quotientd run MODULE.wasm TRACE` | Exit 0, prints one row per step (`txid applied ...` or rejection line; `quotientd-e1` writes 312 B, `:67`). No-arg `quotientd` exits 2 with usage (`:97`). |
| Report / Fmt / Circuit / MCP | `report`, `fmt --check`, `circuit`, `mcp` | Exit 0: `report-g1` (2066 B JSON, `:73`), `fmt-g1` (0 B, `:79`), `circuit-step` (171986 B BN254 words, `:85`), `circuit-compose` (169 B word-4 record, `:91`), `mcp-eof` (clean exit 0 on EOF, `:103`). |

- Limits: every compiler verb takes one source file (section 2). Guest steps
  that use `elim` or `Size` constructors inside a `step` body check and eval,
  but Wasm lowering refuses them with `REFUSE_LOWER` (for example `examples/skill/g1-transfer.lang`); Wasm steps use `Amount` or `Nat` values as in `examples/demo/e1.lang` and the Section 6 `Bump` fixture.
- Not probed here: `quotientd ind`, `quotientd merge`, `quotientd query`, the
  three standalone circuit printers (`halo2print`, `plonky3print`, `llzkprint`,
  verified by hand in S19 u6), live `mcp` JSON-RPC tool calls (covered by
  `build/mcptool`), and `make tokens` (requires an API key).

## 2. Several files

The host takes one source file only. Passing two files to `langc check` gives
exit 2 with `langc: USAGE: -: check takes only --json and the program`
(`two-files`, `u7-probe.log:109`). There is no `import` keyword: `import foo`
gives exit 1 with `PARSE_EXPECT` (`import-kw`, `u7-probe.log:115`). A single
guest file `def one : Size := szS sz0` checks with exit 0 (`one-file`,
`u7-probe.log:121`).

The domain prelude (`domain/domain.lang`) is embedded into `build/langc` at
build time (`build/domain.c`) and the front end splices domain definitions in
fixed dependency order (`src/front/front.c:4627-4648`). Because forward
references are refused (section 3), any multi-part source must be concatenated
into one file in topological order.

## 3. Recursion and totality

General recursion and forward references are refused with `REFUSE_REC` and
exit 1 (rule R3):

- `test/check/rec.lang` (`def rec`): `langc: REFUSE_REC: loop: def rec is
  refused (rule R3); use fold or unfold` (`check-rec`, `u7-probe.log:127`).
- `test/check/self.lang` (self-reference): `langc: REFUSE_REC: spin: spin is
  this definition or a later one; a definition can use only earlier ones (rule
  R3)` (`check-self`, `u7-probe.log:133`). The same refusal holds in guest mode
  (`guest-self`, `u7-probe.log:145`).
- `test/check/later.lang` (forward reference): `langc: REFUSE_REC: early: late
  is this definition or a later one; a definition can use only earlier ones
  (rule R3)` (`check-later`, `u7-probe.log:139`).

Structural recursion is provided by `fold` (F6, over `Nat`, `List`, `FreeMon`,
`Tree`, and domain HITs) and kit-only bounded `unfold` (F7, into `List` with a
`Nat` step limit).

## 4. Nat

The host primitives are `natAdd`, `natSub`, `natDiv`, `natMod`, `natEq`,
`natLe`, and `natSucc` (`src/front/check.c:235-249`). `Nat` is `VIS_INTERNAL`
and refused in guest mode: `test/check/kit-type-nat.lang` gives exit 1 with
`langc: REFUSE_KIT: T: Nat is a kit item outside the base span (PLAN section
4); only the kit mode langc --kit admits it` (`nat-guest`, `u7-probe.log:151`).
In `--kit` mode:

- `natAdd 2 3` evaluates to `5` (`nat-add`, `:157`) and `natAdd
  18446744073709551615 1` evaluates to `none` (`nat-over`, `:163`), no wrap.
- `natSub 4 9` saturates at `0` (`nat-sub`, `:169`).
- `natDiv 7 2` evaluates to `3` (`nat-div`, `:181`). Passing literal `0` as the
  `NonZero Nat` divisor gives exit 1 with `REFUSE_PARTIAL: the literal 0 is not
  a value of NonZero Nat: use nonZero, which gives an Option` for both `natDiv`
  (`nat-divz`, `:187`) and `natMod` (`nat-modz`, `:193`).
- `natMul` and `natRec` do not exist (`NAME_UNKNOWN`, exit 1; `nat-mul` `:199`,
  `nat-rec` `:205`). The eliminator for `Nat` is `fold` (F6).
- The largest `Nat` literal is `18446744073709551615` (`2^64 - 1`, `nat-big`,
  `:175`). `18446744073709551616` gives exit 1 with `LEX_NAT_RANGE`
  (`nat-range`, `:211`).
- Guest programs count with `Size` (`domain/domain.lang`) and transact with
  checked `Amount` (`amountAdd`/`amountSub` returning `Maybe Amount`).

## 5. How a result leaves the host

Results leave through five structured channels:

1. **Printed text on stdout**: `eval` prints the normal form (`eval-g1`,
   `eval100`, `eval1000`), `ir` and `abi --text` print lowered IR and export
   signatures (`ir-e1`, `abi-e1`), `ind` prints the commutation matrix
   (`ind-g1`), `footprint` prints decoded custom section metadata
   (`footprint-e1`), and `fmt` prints canonical source (`fmt-g1`).
2. **JSON lines on stdout**: `check --json` emits diagnostics, progress,
   axioms, and assumptions (`json-clean`, `json-axiom`, `json-o1`, `json-o3`);
   `report` emits the v1 law, shard, and assumption report (`report-g1`); `mcp`
   speaks JSON-RPC 2.0 on stdio (`mcp-eof`).
3. **WebAssembly 1.0 MVP binary via `-o OUT`**: `build` writes a trap-free
   `.wasm` module (`build-e1`, `build100`, `build1000`), accepted by
   `wasm-validate` and `build/notraptool`.
4. **Batch node execution (`build/quotientd`)**: executes Wasm step modules on
   trace files and prints one applied or rejected row per step (`quotientd-e1`,
   `run100`, `run1000`).
5. **ZK circuit word streams**: `circuit` writes one line of decimal `uint32`
   words (`circuit-step`, `circuit-compose`) consumed by `build/halo2print`,
   `build/plonky3print`, and `build/llzkprint`.

## 6. Cost

Each scaling file (`~/Documents/quotient-lang-work/s19/u7-probe/cost100.lang`,
`cost1000.lang`, external local work files outside the repo) is a guest
program (no `--kit`) with `Val := Amount`, `keyspace Bal : Size -> Key`, one
`Bump` step calling `amountAdd x 1`, a chain of `N` `Size` definitions
(`def k0 : Size := sz0`, ..., `def kN : Size := szS k(N-1)`), and
`def total : Size := kN`. Using a definition chain avoids `PARSE_DEPTH` (1000).
Check runs `langc check FILE`. Build runs `langc build FILE -o OUT` (both
`cost100.wasm` and `cost1000.wasm` are 335 bytes and pass `wasm-validate` and
`notraptool`). Run executes `build/quotientd run` on `N` lines of `step_Bump 0`
(7792 B stdout for N = 100, 78893 B stdout for N = 1000, every step applied).
Each cell gives wall time and peak resident memory (the larger of `guard.py`'s
`peak_polled_mb` and `peak_child_mb`).

| Step | N = 100 | N = 1000 |
| --- | --- | --- |
| Check (`langc check FILE`) | 0.049 s, 40.0 MB (`:349`) | 0.101 s, 47.6 MB (`:385`) |
| Build (`langc build FILE -o OUT`) | 0.045 s, 40.2 MB (`:355`) | 0.091 s, 47.8 MB (`:391`) |
| Validate (`wasm-validate` + `notraptool`) | 0.026 s / 1.9 MB, 0.027 s / 1.4 MB (`:361`, `:367`) | 0.026 s / 1.9 MB, 0.027 s / 1.4 MB (`:397`, `:403`) |
| Run (`quotientd run`, N steps) | 0.022 s, 1.6 MB (`:373`) | 0.025 s, 1.8 MB (`:409`) |
| Eval (`langc eval FILE total`) | 0.051 s, 38.9 MB (`:379`) | 0.090 s, 47.8 MB (`:415`) |

Heavy real-workload reference rows in the same probe:

- `examples/policy-norm.lang` (`--kit check`, 3-factor 8-clause K10 fix):
  `0.306 s`, `336.9 MB` (`check-polynorm`, `:421`); `eval eq3Factor` (`1`):
  `0.287 s`, `336.8 MB` (`eval-eq3`, `:427`).
- `examples/compose-steps.lang`: `check --json` `0.606 s`, `554.5 MB`
  (`json-o1`, `:337`); `circuit --compose v12` `0.446 s`, `569.7 MB`
  (`circuit-compose`, `:91`, highest peak in the probe).
- `examples/policy-addr.lang`: `check --json` `0.242 s`, `279.2 MB` (`json-o3`,
  `:343`).
- `examples/circle.lang`: `--kit check` `0.124 s`, `176.2 MB` (`eq-circle`,
  `:295`).

## 7. Parametric families

A user program cannot declare a general or parameterized `family` (rule R1):
both `test/check/data.lang` (`data-refuse`, `:217`) and `p-box.lang`
(`family Box (A : Type 0) := mk (x : A)`, `param-family`, `:223`) exit 1 with
`REFUSE_DATA: a program cannot declare a family (rule R1); only
domain/domain.lang can`. (A program `family` declaration is admitted only as an
unparameterized single-constructor transaction body with a `footprint` clause.)

Domain-declared parameterized and indexed families work in terms and check
arity strictly:

- `p-trunc-noarg.lang` (`Trunc1` without its type argument) exits 1 with
  `TYPE_ARITY: bad: Trunc1 needs 1 arguments, found 0` (`trunc-noarg`, `:229`).
- `p-trunc-arg.lang` (`def ok1 : Trunc1 Unit := trunc1 Unit unit`) exits 0
  (`trunc-arg`, `:235`).
- `examples/trunc.lang` (`check-trunc`, `:241`), `examples/quot.lang`
  (`check-quot`, `:247`), and `examples/bagorbit.lang` (`check-bagorbit`,
  `:253`) all exit 0.

## 8. Sigma projection and eta

`witness` and `payload` project a dependent pair `Sigma (x : A) B` constructed
with `pack`, and the kernel accepts Sigma eta definitionally (`refl`):

- `examples/sigma.lang` (`check-sigma`, `:259`) and `p-sigma-proj.lang`
  (`sigma-proj`, `:265`) exit 0.
- Tuple destructuring patterns in `fun` do not parse: `p-sigma-pat.lang`
  (`fun ((x, y) : ...) => x`) exits 1 with `PARSE_EXPECT: expected a binder`
  (`sigma-pat`, `:271`).
- `p-sigma-eta.lang` checks `Path (Sigma (n : Nat) (Path Nat n 1)) (pack
  (witness s) (payload s)) s := refl` with exit 0 (`sigma-eta`, `:277`).

## 9. Equality

Equality is cubical `Path` / `PathP` over the interval `I`, with builtin
`refl`, `sym`, `cong`, `funExt`, `transp`, `hcomp`, `Glue` and `domain/domain.lang`
combinators `transport : (X Y : Type 0) -> Path (Type 0) X Y -> X -> Y`,
`subst : (A : Type 0) -> (B : A -> Type 0) -> (x y : A) -> Path A x y -> B x ->
B y`, `J`, `JRefl`, and `trans`:

- `examples/paths.lang` (`eq-paths`, `:283`), `examples/equality.lang`
  (`eq-equality`, `:289`), and `examples/circle.lang` (`eq-circle`, `:295`,
  176.2 MB) all exit 0.
- `p-transport.lang` (`eq-transport`, `:301`), `p-subst.lang` (`eq-subst`,
  `:307`), and `p-trans.lang` (`eq-trans`, `:313`) all exit 0.
- A single builtin cubical path former (`Path A a b` for any `A : Type 0` or
  `Type 1`, and dependent `PathP (fun (i : I) => A) a b`) serves every type
  without declaring per-type equality families, and does not support `elim` (no
  K). Separately, `Fin n` (`VIS_INTERNAL`, `--kit` only) is a builtin
  finite-index type over `Nat` only (not `Type 0`), while value-indexed F15
  families (`Pos`, `Word`, `ChoiceBag`, `OrbitN`, `Ratified`) live in
  `domain/domain.lang` (and value-parameterized `Ledger (s0 : State)` plus
  dependent `def`s like `Valid r r'` come from `src/front/front.c`).

## 10. Axiom detection

There is no separate axiom-listing verb. User `axiom` declarations are refused
with `REFUSE_AXIOM` and exit 1 (`test/check/axiom.lang`, `check-axiom`, `:319`).
Structured axiom and assumption reporting comes from `langc [--kit] check
--json FILE` (and `langc [--kit] report FILE`):

- Clean guest file `p-one.lang`: exit 0, stdout 312 B with `"ok":true` and
  `"axioms":[]` (`json-clean`, `:325`).
- User axiom `test/check/axiom.lang`: exit 1, stdout 405 B with `"ok":false`
  and diagnostic `"code":"REFUSE_AXIOM"` (`json-axiom`, `:331`).
- Domain O1 file `examples/compose-steps.lang`: exit 0, stdout 330 B with
  reached O1 symbol `rootInj` (`json-o1`, `:337`).
- Domain O3 file `examples/policy-addr.lang`: exit 0, stdout 400 B with reached
  O3 symbols `polLeafInj`, `nodeDigestInj`, `nodeNotEmpty` (`json-o3`, `:343`).

## Consequences for M0

1. Every program must fit in one source file with no forward references, and
   the prelude must be embedded and spliced in dependency order (sections 2, 3).
2. General recursion is excluded; loops use structural `fold` or kit-only
   bounded `unfold`, keeping every check total (section 3).
3. Guest programs cannot use `Nat`; arithmetic uses checked `Amount` and
   unary `Size`, preventing silent overflow and runtime traps (sections 1, 4).
4. Wasm steps lower `Amount` and `Nat` scalar operations cleanly (`335 B` to
   `510 B` modules) while rejecting `Size` constructors or `elim` inside steps
   with `REFUSE_LOWER` (sections 1, 6).
5. All user HITs and parameterized data families stay in `domain/domain.lang`
   or the front-end splice table; user `family` declarations are restricted to
   single-constructor transaction bodies with footprints (section 7).
6. Sigma proofs project with `witness`/`payload` without tuple patterns, and
   eta holds by `refl` (section 8).
7. Reached domain axioms (`O1` `rootInj` and `O3` hash axioms) must be surfaced
   automatically in `check --json` and `report` output (section 10).
8. Single-invocation memory stays well below the 1 GiB arena cap (max 569.7 MB
   across all 72 probe rows including 1000-def chains, `circle.lang`,
   `compose-steps.lang`, and 3-factor 8-clause `policy-norm.lang`), and
   `quotientd` executes 1000 Wasm steps in 0.025 s at 1.8 MB RSS (section 6).

## Guard rows

One row for each of the 72 guarded steps from external local work files
`~/Documents/quotient-lang-work/s19/u7-probe/rows.tsv` and
`~/Documents/quotient-lang-work/s19/u7-probe/u7-probe.log`. `Log line` is the
`## NAME` header line in `u7-probe.log`. `MB` is `max(peak_polled_mb,
peak_child_mb)`.

| Log line | Step | rc | s | MB |
| --- | --- | --- | --- | --- |
| 1 | `make-q` | 0 | 0.026 | 2.0 |
| 7 | `usage` | 2 | 0.024 | 1.7 |
| 13 | `check-g1` | 0 | 0.093 | 87.0 |
| 19 | `eval-g1` | 0 | 0.094 | 88.7 |
| 25 | `ir-e1` | 0 | 0.069 | 91.1 |
| 31 | `abi-e1` | 0 | 0.072 | 92.5 |
| 37 | `ind-g1` | 0 | 0.077 | 88.6 |
| 43 | `build-e1` | 0 | 0.073 | 92.4 |
| 49 | `valid-e1` | 0 | 0.027 | 1.9 |
| 55 | `notrap-e1` | 0 | 0.023 | 1.4 |
| 61 | `footprint-e1` | 0 | 0.025 | 1.6 |
| 67 | `quotientd-e1` | 0 | 0.027 | 1.9 |
| 73 | `report-g1` | 0 | 0.092 | 88.5 |
| 79 | `fmt-g1` | 0 | 0.073 | 88.8 |
| 85 | `circuit-step` | 0 | 0.071 | 93.8 |
| 91 | `circuit-compose` | 0 | 0.446 | 569.7 |
| 97 | `quotientd-usage` | 2 | 0.027 | 1.4 |
| 103 | `mcp-eof` | 0 | 0.035 | 1.6 |
| 109 | `two-files` | 2 | 0.028 | 1.6 |
| 115 | `import-kw` | 1 | 0.029 | 4.7 |
| 121 | `one-file` | 0 | 0.022 | 13.6 |
| 127 | `check-rec` | 1 | 0.026 | 12.4 |
| 133 | `check-self` | 1 | 0.027 | 12.3 |
| 139 | `check-later` | 1 | 0.024 | 12.3 |
| 145 | `guest-self` | 1 | 0.026 | 13.7 |
| 151 | `nat-guest` | 1 | 0.027 | 12.3 |
| 157 | `nat-add` | 0 | 0.023 | 13.8 |
| 163 | `nat-over` | 0 | 0.024 | 13.9 |
| 169 | `nat-sub` | 0 | 0.027 | 13.8 |
| 175 | `nat-big` | 0 | 0.026 | 13.8 |
| 181 | `nat-div` | 0 | 0.027 | 13.8 |
| 187 | `nat-divz` | 1 | 0.026 | 13.7 |
| 193 | `nat-modz` | 1 | 0.023 | 13.7 |
| 199 | `nat-mul` | 1 | 0.027 | 13.6 |
| 205 | `nat-rec` | 1 | 0.024 | 13.7 |
| 211 | `nat-range` | 1 | 0.027 | 4.7 |
| 217 | `data-refuse` | 1 | 0.027 | 12.4 |
| 223 | `param-family` | 1 | 0.024 | 12.4 |
| 229 | `trunc-noarg` | 1 | 0.026 | 13.6 |
| 235 | `trunc-arg` | 0 | 0.024 | 13.7 |
| 241 | `check-trunc` | 0 | 0.027 | 14.4 |
| 247 | `check-quot` | 0 | 0.027 | 13.8 |
| 253 | `check-bagorbit` | 0 | 0.052 | 23.8 |
| 259 | `check-sigma` | 0 | 0.027 | 12.5 |
| 265 | `sigma-proj` | 0 | 0.024 | 13.6 |
| 271 | `sigma-pat` | 1 | 0.027 | 4.7 |
| 277 | `sigma-eta` | 0 | 0.027 | 13.8 |
| 283 | `eq-paths` | 0 | 0.025 | 13.0 |
| 289 | `eq-equality` | 0 | 0.027 | 13.8 |
| 295 | `eq-circle` | 0 | 0.124 | 176.2 |
| 301 | `eq-transport` | 0 | 0.026 | 13.7 |
| 307 | `eq-subst` | 0 | 0.025 | 13.8 |
| 313 | `eq-trans` | 0 | 0.035 | 13.8 |
| 319 | `check-axiom` | 1 | 0.027 | 12.3 |
| 325 | `json-clean` | 0 | 0.022 | 13.8 |
| 331 | `json-axiom` | 1 | 0.025 | 13.8 |
| 337 | `json-o1` | 0 | 0.606 | 554.5 |
| 343 | `json-o3` | 0 | 0.242 | 279.2 |
| 349 | `check100` | 0 | 0.049 | 40.0 |
| 355 | `build100` | 0 | 0.045 | 40.2 |
| 361 | `valid100` | 0 | 0.026 | 1.9 |
| 367 | `notrap100` | 0 | 0.027 | 1.4 |
| 373 | `run100` | 0 | 0.022 | 1.6 |
| 379 | `eval100` | 0 | 0.051 | 38.9 |
| 385 | `check1000` | 0 | 0.101 | 47.6 |
| 391 | `build1000` | 0 | 0.091 | 47.8 |
| 397 | `valid1000` | 0 | 0.026 | 1.9 |
| 403 | `notrap1000` | 0 | 0.027 | 1.4 |
| 409 | `run1000` | 0 | 0.025 | 1.8 |
| 415 | `eval1000` | 0 | 0.090 | 47.8 |
| 421 | `check-polynorm` | 0 | 0.306 | 336.9 |
| 427 | `eval-eq3` | 0 | 0.287 | 336.8 |
