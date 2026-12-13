# quotient-lang specification

Status: S19 close (final kit text; K5 complete). See `docs/PLAN.md` for the
slice record and rulings, `docs/VALIDATION.md` for the gate and per-slice
validation log, `docs/STATUS.md` for the milestone and open-item summary, and
`probe/CAPABILITY.md` for the measured host probe.

## 1. Purpose

`quotient-lang` is a Cubical Type Theory language for the core logic of a
quotient blockchain. One program declares keyspaces, transaction body families
with static read and write footprints, total step transitions, and laws or
queries over the domain types. The compiler checks every definition in a total
cubical type checker, verifies frame laws and pairwise commutation (`Ind`) from
the footprints, identifies traces up to independent swaps, models the mempool
as a finite set `Pfin AuthTx` merged by union, and represents the ledger as a
Nerode quotient. Evaluation obeys R0 (no trap): an abort or failed transition
returns `nothing` (`none`), never a runtime trap.

Its type formers are F1 to F15 of `formers/FORMERS.md` realized on `tcc-wasm`
(`formers/tcc-wasm.md`). Its core data types and core operations are only the
types and operations of `design/DESIGN.md` (the design), as indexed in
`docs/PLAN.md` section 4.

The host is TinyCC (`PIN`, C99 with `-std=c99 -Wall -Werror` in `Makefile`).
The compiler (`build/langc`) writes three targets (`docs/PLAN.md` section
8.2):

- **T1 (Wasm STF and batch node)**: WebAssembly 1.0 MVP step-transition module
  (`src/wasm.c`) verified trap-free by `build/notraptool` and `wasm-validate`,
  executed by the C99 batch node `build/quotientd` (`node/`) with its own Wasm
  interpreter, SHA-256, and BLS12-381 min-pk proof-of-possession verifier.
- **T2 (ZK circuit IR and printers)**: decimal `uint32` circuit word streams
  (`src/circuit.c`, `src/fr.c`) for BN254 and BabyBear with optional witnesses
  and `Valid` aggregation records, consumed by three standalone printers:
  `build/halo2print` (`src/halo2.c`), `build/plonky3print` (`src/plonky3.c`),
  and `build/llzkprint` (`src/llzk.c`).
- **T3 (JSON law report)**: single-line versioned JSON report (`langc report`,
  `src/front/json.c`, `docs/REPORT-JSON.md`) listing keyspaces, footprints,
  `Ind`, dependence surface (`d_surface`), shard components (`shards`), laws
  `L1` to `L9`, and assumptions `O1` to `O3`.

EVM bytecode is not a target (`docs/PLAN.md` section 1).

Six agent tools (`A1` to `A6`, `docs/PLAN.md` section 9) sit alongside the
targets: `langc fmt` (`A1`, `src/front/fmt.c`), `langc check --json` (`A2`,
`docs/CHECK-JSON.md`), `skills/quotient-lang/SKILL.md` with graded examples
`G1` to `G5` (`A3`, `examples/skill/`), `langc mcp` (`A4`, `src/mcp.c`,
`docs/MCP.md`, 4 tools: `check`, `fmt`, `report`, `circuit`), the byte-equal
when-to-use table in `AGENTS.md` and `README.md` (`A5`), and the token
baseline harness `docs/TOKEN-BASELINE.md` with `test/tokcount.c` (`A6`).

`build/langc` implements 11 CLI verbs (`src/main.c:50-80`): `check [--json]`,
`eval`, `ir`, `abi [--text]`, `build -o OUT [--runtime]`, `circuit [--field
bn254|babybear] [--entries N] [--step FAMILY] [--witness FILE] [--compose
DEF]`, `ind`, `report`, `fmt [--check]`, `mcp`, and `footprint MODULE.wasm`
(which does not take `--kit`). There is no `explain`, `base`, `law`, `run`, or
`prove` verb.

## 2. Programs

A program is a single source file (at most 1 MiB, `SOURCE_MAX_BYTES` in
`src/front/front.h:8`) holding a sequence of top-level declarations in
dependency order (no forward references, no `import`):

```text
def NAME : TYPE := TERM
keyspace SPACE : A1 -> ... -> An -> Key
family NAME := CTOR (f1 : T1) ... (fk : Tk)
  footprint b reads [...] writes [...]
step FAMILY b := [get x := PAT, let y := TERM, set PAT := TERM]
```

A `family` declaration in a program defines one unparameterized transaction
body constructor with static key-pattern `reads` and `writes` lists. A `step`
declaration obeys a three-phase structure (read, decide, write): no `get` and
no `Maybe` `let` may follow a `set`. Line comments start with `--`. Domain
sugar tokens (`src/front/lexer.c:40-76`) are `<|` (`traceCons`), `++`
(`traceAppend` / `chainAppend`), `[t]` (`traceOne`), `[[t]]` (`traceEval`),
`[[l]]N s` (`ledgerEval`), `t <= u` (`prefix`), and `.` (record field access
in key patterns). String and text literals are not in the language (`"` gives
`LEX_CHAR`).

Reserved keywords (`src/front/lexer.c:25-38`): `def`, `rec`, `fun`, `family`,
`axiom`, `Type`, `Sigma`, `state`, `and`, `cofamily`, `sealed`, `law`.
Reserved names (`src/front/check.c:264`): `Bool`, `Text`, `Prop`, `SProp`.
Time words (`src/front/check.c:268`, `REFUSE_TIME`): `now`, `block`,
`timestamp`, `time`, `clock`, `epoch`. Dropped design names
(`src/front/check.c:293-301`, `REFUSE_NOT_IN_DESIGN`): `absorb`, `absorption`
(X4) and `GenConsensus`, `CanonicalChain`, `Forks`, `colimit`, `runColimit`
(X10).

Guest mode (default `langc`) admits `VIS_GUEST` builtins (including `I`, `i0`,
`i1`, `PathP`, `Path`, `refl`, `sym`, `cong`, `funExt`, `transp`, `hcomp`,
`Glue`, `glue`, `unglue`, `Unit`, `Prod`, `Sum`, `Option`, `Amount`, and
numerals checked against `Amount`) and `domain/domain.lang`
(`src/front/check.c:186-256,3372-3381`). In guest mode, `VIS_INTERNAL` builtins
(`Nat`, `Flag`, `Fin`, `Map`, `NonZero`, `nat*`, `fin*`, `flag*`, `map*`,
`nonZero*`, non-`Amount` numerals, and `state` declarations) are refused with
`REFUSE_KIT`, and `VIS_CELL` builtins (`List`, `nil`, `cons`, `unfold`) are
refused with `REFUSE_CELL` (`src/front/check.c:2878-2924,5935-5936`).
Separately, `ADMITTED[]` (`src/front/check.c:318-326`, 43 names) is the
mode-independent `REFUSE_NOT_IN_DESIGN` allowlist for opaque-sort declarations
`axiom NAME : Type n` (admitted names still fail with `REFUSE_AXIOM` in user
programs, `src/front/check.c:5931-5948`). Kit mode (`langc --kit`) is the
trusted scope used by the kit gate and the prelude examples listed in
`examples/kit.txt`.

The compiler enforces R1 to R4 (`formers/tcc-wasm.md:48-50`) and domain
safety rules across 27 checker `REFUSE_*` codes (`src/front/check.c:35-64`,
each paired with an ASD-STE100 `refuse_hint` string):

- **Core restrictions (R1 to R4)**: `REFUSE_DATA` (`test/check/data.lang`),
  `REFUSE_AXIOM` (`test/check/axiom.lang`), `REFUSE_REC` (`test/check/rec.lang`,
  `self.lang`, `later.lang`), `REFUSE_NAME` (`test/check/core-name.lang`),
  `REFUSE_LAW`, `REFUSE_STATE`, `REFUSE_CELL`, `REFUSE_KIT`, `REFUSE_MAP`.
- **Design and safety refusals**: `REFUSE_NOT_IN_DESIGN`, `REFUSE_TIME`,
  `REFUSE_OVERFLOW`, `REFUSE_PARTIAL`, `REFUSE_BAG_NONCOMM`, `REFUSE_SIG`,
  `REFUSE_WITNESS_READ`, `REFUSE_HISTORY_WRITE`, `REFUSE_APPEND`,
  `REFUSE_COMMUTE`, `REFUSE_EQ_UNDECIDABLE`.
- **Keyspace, footprint, and step refusals**: `REFUSE_KEYSPACE`,
  `REFUSE_FOOTPRINT_SHAPE`, `REFUSE_FOOTPRINT_DYNAMIC`,
  `REFUSE_FOOTPRINT_PHASE`, `REFUSE_FOOTPRINT_READ`,
  `REFUSE_FOOTPRINT_WRITE`, `REFUSE_STEP`.

Thus a guest program cannot add an arbitrary data type, an unproved axiom, or
general recursion. Recursion comes only from structural `fold` (and kit-only
bounded `unfold`, F6 and F7).

Additional diagnostic codes across layers:

- **Lexer and parser (`test/parse/expect.txt`, 30 rows)**: `LEX_CHAR`,
  `LEX_NAT_RANGE`, `PARSE_EXPECT`, `PARSE_DEPTH`.
- **Type checker and evaluator (`test/check/expect.txt`, 281 rows)**:
  `NAME_UNKNOWN`, `TYPE_MISMATCH`, `TYPE_INFER`, `TYPE_ARITY`,
  `TYPE_UNIVERSE`, `TYPE_NOT_FUNCTION`, `PATH_END`, `PATH_UIP`,
  `INTERVAL_TYPE`, `TRANSP_LINE`, `SYSTEM_OVERLAP`, `SYSTEM_COVER`,
  `HCOMP_CAP`, `HCOMP_UNIVERSE`, `DOMAIN_FAMILY`, `FIN_CASE`, `FIN_RANGE`,
  `GLUE_EQUIV`, `GLUE_BOUNDARY`, `UNGLUE_TYPE`, `GLUE_BINDER`, `CHECK_DEPTH`,
  `HIT_INDEX`, `HIT_BOUNDARY`, `BLOCK_ORDER`, `EVAL_ENTRY`, `EVAL_ARGS`,
  `EVAL_FUEL`, `EVAL_DEPTH`, `EVAL_PRINT`.
- **Lowering, Wasm, footprint, circuit, and host**: `REFUSE_LOWER`,
  `REFUSE_RUNTIME_CLOSURE` (`src/front/lower.c:570`), `REFUSE_RUNTIME_TREE`
  (`src/front/lower.c:1123`), `WASM_DEPTH` (`src/wasm.c:129`), `FOOTPRINT`
  (`src/main.c:664-668`), `REFUSE_CIRCUIT`, `REFUSE_WITNESS`
  (`src/circuit.h:30-35`), `USAGE`, `IO`, `IO_SIZE`, `OOM`, `INTERNAL`.

Run-time rejections in `build/quotientd` are ordinary values or structured
status lines (N6, `node/quotientd.c:12-37,1324-1328`), never traps: `nothing`,
`- rejected malformed`, `rejected badWitness`, `- rejected badSig`, and
`- rejected badKey`.

## 3. Type formers

The type formers are F1 to F15 of `formers/FORMERS.md` realized on the
`tcc-wasm` column (`formers/tcc-wasm.md`). Formers `F1` (Product, `Prod`),
`F2` (Coproduct, `Sum`), `F3` (`Option`), and `F11` (`Sigma`) are `DONE`
without a host limit (`Unit` is a `VIS_GUEST` builtin and `Empty` is a domain
family). `F4` (`List`) is `DONE` on `tcc-wasm` with the `VIS_CELL` kit-only
restriction (guest programs use `FreeMon`). Separately, `Fin n` is a
`VIS_INTERNAL` kit-only builtin refused in guest mode (`REFUSE_KIT`) and in
Wasm lowering (`src/front/lower.c:1301-1308`). The table below lists every
former with a host limit, partial scope, or restriction.

| ID | Status on tcc-wasm | Effect on this language | Open item |
|---|---|---|---|
| F5 | DONE (Option, Sum, List) | `pure`, `map`, `bind` on `Option`, `Sum E`, `List` (kit); guest programs use `Maybe` (`Option`) and `FreeMon` (`fmFold`, `fmBind`, `fmMap` in `domain/domain.lang:249-279`). | None |
| F6 | HOST-LIMIT | Structural `fold` works at check time and on `Tree` (`domain/domain.lang:415`), `Bag`, `Pfin`, `Policy`, `Trace`, `Ledger`, and `FreeMon`. Wasm lowering refuses runtime `Tree` recursion with `REFUSE_RUNTIME_TREE` (`src/front/lower.c:1123`). | Seed host limit (`formers/tcc-wasm.md`) |
| F7 | DONE (bounded, kit only) | `unfold` is `VIS_CELL` (`src/front/check.c:226`), producing `List` with a `Nat` step bound; unavailable in guest mode (`REFUSE_CELL`). | None |
| F8 | DONE (Option, List) | `filter` operates on `Option` and `List` (kit). | None |
| F9 | HOST-LIMIT | Non-dependent functions (`A -> B`) check and evaluate in the cubical kernel. Wasm lowering refuses runtime closures with `REFUSE_RUNTIME_CLOSURE` (`src/front/lower.c:570`). | Seed host limit (`formers/tcc-wasm.md`) |
| F10 | DONE (Type 0, value indices) | Dependent types index over `Type 0`, `Nat`, `Size`, `Charter`, and `Digest` (`Fin n` on `Nat`; `Pos`, `Word`, `ChoiceBag`, `OrbitN` on `Size`; `Ratified` on `Charter`; `Valid r r'` on `Digest`). | None |
| F12 | DONE (erased on Wasm) | Equality (`Path`, `PathP`, `I`, `refl`, `sym`, `funExt`, `hcomp`, `Glue`, `glue`, `unglue` in `src/front/check.c:197-234`; `trans`, `ua`, `uaArrow` in `domain/domain.lang:21-23,399-410`). All paths and proofs erase on Wasm. | K7 (`conv_system_same` kernel fast path) |
| F13 | DONE (erased / compile-time) | Equality transport and congruence (`cong`, `transp` in `src/front/check.c:228,230`; `transport`, `subst`, `J`, `JRefl` in `domain/domain.lang:8-18`). `cong` paths erase on Wasm; `transp` reduces during evaluation and stuck `transp` does not lower. | None |
| F14 | DONE (no cumulativity) | Two universes `Type 0 : Type 1` (`UNIVERSE_MAX 2u`, `src/front/check.c:19`) with no cumulativity. | None |
| F15 | PARTIAL | Higher inductive and indexed families are declared only in `domain/domain.lang` and the kernel splice table (`src/front/front.c`); user programs cannot declare new HITs or indexed families (R1, `REFUSE_DATA`). | Seed host rule (R1) |

Seed document errata (kept untouched per Q-S19-11 (a)): in
`formers/tcc-wasm.md`, line 40 names `docs/CAPABILITY.md` (the file in this
repo is `docs/host/CAPABILITY.md`), line 28 cites `domain/domain.lang:329`
(the closing line of `OrbitN` at lines 325 to 329), and lines 14 to 27 cite
`src/front/check.c:156-182` (shifted to lines 186 to 256).

## 4. Structures

- **Cell monad (R1) and Monad (F5)**: The transition monad is `Maybe A :=
  Option A` (`domain/domain.lang:427`) with Kleisli arrows `Eff := State ->
  Maybe State` (`just`, `effSeq`, `effIsSet`). Host `pure`, `map`, and `bind`
  act on `Option`, `Sum E`, and `List` (kit). Guest list-like sequences use
  `FreeMon` (`fmFold`, `fmBind`, `fmMap`, `domain/domain.lang:249-279`).
- **Dual (cocell / cofree comonad)**: `Stream` (`cofamily`,
  `domain/domain.lang:53`, `sExtend` line 56, `sDuplicate` line 58) and the
  ledger residual `Ledger -> (Trace -> Query -> Answer)` (`docs/PLAN.md`
  section 3).
- **Algebra (F6, F7)**: Structural `fold` acts on host `List`, `Nat`, `FreeMon`,
  `Tree`, and on the domain HITs `Bag` (`bagFold`, `bagMap`), `Pfin`
  (`pfinFold`, `pfinMap`), `Policy` (`polFold`, `polMap`, `polSat`), `Delta`,
  `Trace` (`traceFold`), `Ledger` (`ledgerFold`), `Store`, `UTxO`, and
  `PolicyExpr`. `unfold` is bounded by a `Nat` fuel argument into `List` and
  restricted to kit mode (`VIS_CELL`).
- **Filterable (F8)**: `filter` acts on `Option` and `List` (kit).
- **Domain-declared carriers (not host builtins)**: `domain/domain.lang`
  declares `Maybe`, `FreeMon`, `Bag`, `Pfin`, `Policy`, `Stream`, `Size`,
  `Trunc1`, `Trunc0`, `S1`, `Parity`, `Empty`, `Pos`, `Word`, `ChoiceBag`,
  `OrbitN`, `Charter`, `Ratified`, `Tree`, `Signal`, `Window`, `Hop`, and
  `Echo` (plus bit values `bfalse` and `btrue` on `Sum Unit Unit`). The
  front-end splice pipeline (`src/front/front.c:4627-4648`) adds `Key`,
  `Footprint`, `Value`, `Balance`, `Delta`, `Balanced`, `State`, `Eff`,
  `Store`, `UTxO`, `SpendPolicy`, `PolicyExpr`, `Body`, `Trace`, `Blockchain`,
  `Ledger`, `Valid`, `Authorized`, `AuthTx`, `Mempool`, and `QC`.

## 5. Core types

Ten design parameters (`docs/PLAN.md` section 4) instantiate a program:
`Asset`, `Owner`, `Key`, `Val`, `Node`, `OutRef`, `Output`, `Query`, `Answer`,
and `Amount`. `Amount` is a guest-visible nominal `u64` builtin
(`src/front/check.c:251`) with checked arithmetic `amountAdd` and `amountSub`
returning `Maybe Amount` (no wrap; overflow gives `nothing` / `REFUSE_OVERFLOW`)
and `valueCount`.

Every core type below comes from `design/DESIGN.md` via `domain/domain.lang`
(566 lines) or the front-end splice table (`src/front/front.c:4627-4648`).

| Type | Meaning (design section) | Definition |
|---|---|---|
| `Amount` | Checked non-negative asset quantity (sec 2) | Host builtin nominal `u64` (`src/front/check.c:251`); `amountAdd`, `amountSub : Amount -> Amount -> Maybe Amount` |
| `Bag A` | Commutative monoid / multiset quotient (sec 2, L1) | HIT in `domain/domain.lang:83-114` (`bagOf`, `bagUnit`, `bagOp`, `bagAssoc`, `bagComm`, `bagUnitL`, `bagSquash`) |
| `Value`, `Balance` | Multi-asset value and per-asset balance (sec 2) | `Value := Bag Asset`; `Balance := Asset -> Amount` (`src/front/front.c` `value_after_asset`) |
| `Delta`, `Balanced` | Conservation difference and zero-sum predicate (sec 3, L8) | HIT `Delta` (`deltaOf`, `deltaEq`, `deltaSquash`); `Balanced d := Path Delta d deltaZero` |
| `Pfin A` | Finite set quotient (sec 6, L2) | HIT in `domain/domain.lang:120-170` (`pfinOf`, `pfinUnit`, `pfinOp`, `union` alias for `pfinOp`, assoc/comm/idem/unit/set paths) |
| `Key`, `Footprint` | State key sum and static access set (sec 6, 7) | `Key` spliced from `keyspace` declarations (`key_family`); `Footprint := Pfin Key` |
| `State`, `Eff` | Store map and partial transition arrow (sec 7) | `State := Key -> Val`; `Eff := State -> Maybe State` (`step_after_val`) |
| `Body` | Sum of declared transaction body families (sec 4, 7) | Spliced tagged sum of all `family` declarations (`body_family`) |
| `Authorized`, `AuthTx` | Witness-erased authorized transaction (sec 4, L5) | `Authorized b := Trunc1 (Sigma (w : Witness) (Path (Sum Unit Unit) (witnessOk b w) btrue))`; `AuthTx := Sigma (b : Body) (Authorized b)` (`auth_after_witness`) |
| `Mempool` | Order-free transaction pool (sec 6, L2) | `Mempool := Pfin AuthTx` |
| `QC` | Quorum certificate with erased signature witnesses (sec 4) | `QC b := Sigma (quorum ...) (fun _ => Trunc1 ...)` (`qc_after_signs`, quorum outside `Trunc1`) |
| `Trace`, `Blockchain` | Mazurkiewicz trace monoid and `traceEval` image factorization (sec 8; secs 9, 13; L4, L9) | HIT `Trace` (`traceEps`, `traceCons`, `traceSwap`, `traceSquash`) over `Ind` (`trace_after_ind`); `Blockchain := Sigma (f : Eff) (Trunc1 (fiber Trace Eff traceEval f))` (`body_commute`) |
| `Ledger` | Nerode right-congruence quotient of traces (sec 9, L6) | HIT `Ledger (s0 : State)` (`ledgerIn`, `ledgerGlue`, `ledgerSquash`, `body_commute`) |
| `Store`, `UTxO` | Finite map quotient and UTxO set (sec 12) | Separate monomorphic HITs: `Store` (`fmEmpty`, `fmPut`, `fmOver`, `fmComm`, `storeSquash`, `store_after_val`) and `UTxO` (`utxoEmpty`, `utxoPut`, `utxoOver`, `utxoComm`, `utxoSquash`, `utxo_after_val`); no parameterized `FinMap` type |
| `Valid r r'` | Existence of a valid trace between Merkle roots (sec 13, L7) | `Trunc1` over pre-store, post-store, and trace with matching `storeRoot` (`valid_after_val`) |
| `Policy A` | Distributive lattice of spending policies (sec 12) | HIT in `domain/domain.lang:434-566` (5 point ctors, 8 lattice paths, `polSquash`) |
| `SpendPolicy`, `PolicyExpr` | Owner policy and syntax tree for Merkle addressing (sec 12) | `SpendPolicy := Policy Owner`; `PolicyExpr` tree (`peAtom`, `peTop`, `peBot`, `peAnd`, `peOr`, `src/front/front.c:3739-3746`) |

## 6. Core operations

| Operation | Type | Meaning (design section) |
|---|---|---|
| `amountAdd`, `amountSub` | `Amount -> Amount -> Maybe Amount` | Checked `u64` addition and subtraction; returns `none` on overflow or underflow (sec 2) |
| `bagFold`, `bagMap` | Commutative monoid eliminator and map on `Bag A` | Requires commutativity proof (L1, `REFUSE_BAG_NONCOMM`); `agg : Bag Sig -> Sig` assumes O2 (sec 2, 5) |
| `valueBal`, `deltaSub`, `deltaAdd`, `neg` | Balance projection and `Delta` group ops | Conservation laws `deltaSelf`, `balancedNeg`, `balancedAdd` (L8, sec 2, 3) |
| `pfinFold`, `pfinMap`, `union`, `pfinIn` | Finite set eliminator, union, and membership | Commutative idempotent monoid laws `unionUnitL..unionIdem` (L2, sec 6) |
| `step`, `just`, `effSeq` | `Body -> Eff`, Kleisli unit and composition | Checked against static `reads`/`writes` footprints; frame law and `ind` commutation (L3, sec 7) |
| `ind`, `D`, `commute` | `Body -> Body -> Flag` and commutation path | Pairwise independence matrix from footprints and conditional clauses (`langc ind`, sec 7, 14) |
| `traceAppend`, `traceEval`, `evalAppend` | `Trace` monoid and evaluation into `Eff` | Homomorphism `evalAppend` (L4, sec 8); `chainOf`, `chainEval`, `chainAppend` (L9, secs 9, 13) |
| `foataPeel`, `foata`, `foataEq`, `traceResidual`, `traceLe`, `compatible` | Foata normal form, prefix order, and compatibility | Decider for trace equality and prefix `<=` (sec 10; soundness proof open) |
| `ledgerFold`, `apply`, `ledgerEval`, `query`, `nerode`, `nerodeRight` | `Ledger` eliminator, transition, and Nerode congruence | Observational equivalence and right congruence (L6, sec 9) |
| `lookup`, `storeState`, `canon`, `storeRoot`, `inclVerify`, `inclSound` | `Store` canonicalization and Merkle inclusion proof | Right-spine Merkle root; `inclSound` assumes O3 (`nodeDigestInj`, `storeLeafInj`, `nodeNotEmpty`, sec 12) |
| `utxoLeaf`, `utxoSpend` | UTxO leaf construction and canonical spend | Uses `canon` to spend exact outputs without order dependence (sec 12) |
| `compose` | `Valid r1 r2 -> Valid r2 r3 -> Valid r1 r3` | Composes valid traces using `evalAppend` (L4) and O1 `rootInj` (L7, sec 13) |
| `polFold`, `polMap`, `polSat` | `Policy` lattice eliminator and satisfaction | Evaluates policy satisfaction into a bit (`Sum Unit Unit`, `btrue`/`bfalse`, sec 12) |
| `polNorm`, `polEq`, `polEqSound`, `polReadback`, `polNormSection` | Canonical antichain DNF normalization | Lazy path-eta `nfrMk`/`nfrMeet`/`nfrJoin` (K10, `Q-S19-6 (a)`); `polNorm (polReadback a) = a` (sec 12) |
| `peToPol`, `peNorm`, `peEq`, `peSat`, `peNormAgree`, `peClauseSat` | `PolicyExpr` interpretation and O3-free satisfaction | Connects syntax trees to `SpendPolicy` normal forms (sec 12; S18, S19 u4) |
| `polAddr`, `polRoot`, `polClauseProof`, `polClauseVerify`, `polClauseSound`, `polClauseSat` | Merkle policy address and selective clause reveal | `polClauseSound` and `polClauseSat` (law-only, S19 u4) assume O3 (`polLeafInj`, `nodeDigestInj`, `nodeNotEmpty`, sec 12) |

All 9 kit laws `L1` to `L9` report `"status":"discharged"` in
`src/front/json.c:442-453`: `L1` (kernel: `bagFold`, `agg`, `aggOp`), `L2`
(prelude: `unionUnitL`..`unionIdem`, `Mempool`), `L3` (checker: `step`, `ind`),
`L4` (prelude: `evalAppend`), `L5` (checker: `authTxEq`),
`L6` (prelude: `nerodeRight`), `L7` (prelude: `Valid`, `compose`), `L8`
(prelude: `deltaSelf`, `balancedAdd`, `balancedNeg`), and `L9` (construction:
`chainEval`).

Six end-to-end demo programs (`examples/demo/e1.lang` to `e6.lang`) check the
core scenarios: disjoint UTxO commutation (`E1`), double-spend rejection (`E2`),
commutative mempool merge (`E3`), `Valid` composition (`E4`, check-only),
refusal of non-commutative ECDSA signature bags (`E5`, `REFUSE_BAG_NONCOMM`),
and witness re-encoding txid invariance (`E6`, `L5`).

## 7. Target and instance encoding

An instance is a top-level `def` whose type is a data type (F14) for `eval`,
or a declared `step` family for `build` and `circuit`. Types, universes, paths,
proofs, and `Trunc1` witnesses erase completely before Wasm emission
(`formers/tcc-wasm.md:10`).

| Surface item / target | Encoding |
|---|---|
| `Nat`, `Size`, `Amount`, `Flag`, `Key` args | `i64` scalar in Wasm IR (`src/ir.h`); `Size` step args bounded `<= 65535`; `Amount` ops check overflow and return `0` (`nothing`) without trapping |
| `Unit`, `Empty`, `Option`, `Sum`, `Product`, `Sigma` | Flat `i64` words or linear-memory records allocated via internal `fn 0 alloc(i32) -> i64` advancing mutable `i64` global 0 |
| Wasm STF (`langc build -o OUT`) | WebAssembly 1.0 MVP binary (`src/wasm.c`), zero imports, fixed memory 0 (`min = max >= 1` 64 KiB page), exports `memory`, `step_<Family>(F1..Fk : i64) -> i64` (`1` applied, `0` nothing), optional `witnessOk_<Family>` and `keyOk_<Family>` (fields + 6 `u64` words for 48 B pk). Static state buffer at addr 0 (`read_words` then write slots, 8 B LE each; heap starts at `8 * (R + W)`). |
| Custom section `quotient.footprint` | Version `3` (`src/front/lower.c:2073-2107`): version byte `3`, family table (name, binder, field names and type tags `0=Nat 1=Size 2=Flag 3=Amount 4=Other`, read patterns, write patterns with def numerals), and `Ind` rows. Verified by `langc footprint` and `build/notraptool`. |
| Trap-freedom gate (R0) | Every built `.wasm` passes `wasm-validate` and `build/notraptool`: zero imports, at most 1 memory, at most 1 `quotient.footprint` section, whitelisted opcodes only (`src/wasmop.h`, no `unreachable`, no `memory.grow`), and zero-guarded `div_u`/`rem_u`. |
| C batch node (`build/quotientd`) | Four verbs (`node/quotientd.c:394-397`): `run`, `ind`, `merge`, `query`. Own C99 Wasm interpreter (`node/engine.c`, byte-tracked store so every `u64` including the poison word works), FIPS 180-4 SHA-256 txid (over family name + `0x00` + LE body fields, excluding witness), and own C99 BLS12-381 min-pk PoP (`node/bls12381.c`, RFC 9380 SSWU). |
| ZK circuit words (`langc circuit`) | One line of decimal `uint32` words (`src/circuit.c`): Block 1 version `1`, `field_id` (`1` BabyBear `p = 2013265921` size `1` with `< 2^29` `noOverflow`, `2` BN254 size `8` faithful `u64`), `n = 2` roots, weight count, `p = 2` outputs, instructions (`1` const, `2` add, `3` sub, `4` mul, `5` out, `6` eq; tag `7` refuse is a reserved Block 1 opcode parsed and unconditionally rejected by the three printers). `--witness FILE` appends Block 2 (inputs) and Block 3 (witness). `--compose DEF` emits aggregation record word `4` with two `Valid` names, roots, equality, and ASCII `rootInj` (refused by printers). Printers: `build/halo2print NAME DIR` (BN254 Halo2 Rust crate), `build/plonky3print NAME DIR` (BabyBear Plonky3 Rust crate), `build/llzkprint` (LLZK MLIR `@Main`). |
| JSON law report (`langc report`) | One compact JSON line, schema version `1` (`docs/REPORT-JSON.md`, `src/front/json.c:550-568`), 9 fixed keys: `version`, `file`, `keyspaces`, `footprints`, `ind`, `d_surface`, `shards`, `laws` (`L1`..`L9`), `assumptions` (`O1`..`O3`). |
| JSON diagnostics and MCP (`check --json`, `mcp`) | `check --json` emits 1 line (`docs/CHECK-JSON.md`): `version`, `ok`, `diagnostics`, `progress`, `axioms`, `assumptions`. `mcp` speaks JSON-RPC 2.0 on stdio (`protocolVersion` `2025-11-25`, 1 MiB line cap, `serverInfo` name `quotient-lang` version `S14`, 4 tools `check`, `fmt`, `report`, `circuit`, fresh 1 GiB arena per call; `docs/MCP.md`). |

## 8. Host and target

Host toolchain (`PIN`):

- `tcc`: `0.9.28rc 2026-09-04 mob@0fb54300` (AArch64 Darwin, `/Users/oobi/.local/bin/tcc`)
- `node`: `v23.10.0` (`/opt/homebrew/bin/node`)
- `wasm-validate` and `wasm-objdump`: `1.0.39` (`/opt/homebrew/bin`)
- Secondary compiler check: `cc -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only` (`make check-clang`, 20 `cc -Werror` commands)

Kernel provenance (`docs/PLAN.md` sections 8.1 and 11): ported from `permit-lang` commit
`18deea2` (tree `fc4f8475`, derived from `intent-lang` `67445ae` with R0),
extended with K7 (`conv_system_same` in `src/front/eval.c`) and S8 lazy unfold
and `nat_le_open`.

Probe-verified host facts (`probe/CAPABILITY.md`) set the compiler design:
single-file input (no `import`), total definitions (`REFUSE_REC`), `Nat`
bounded at `2^64 - 1` (`VIS_INTERNAL` kit only), Sigma projections `witness`
and `payload` with eta conversion, cubical `Path` equality with `transp`/`hcomp`,
and JSON axiom/assumption reporting (`check --json` and `report`).

Hard compiler limits enforced in C:

- Arena limit: 1 GiB (`ARENA_LIMIT_BYTES` at `src/main.c:18`, `MCP_ARENA_LIMIT_BYTES` at `src/mcp.c:17`)
- Source file limit: `SOURCE_MAX_BYTES = 1 MiB` (`src/front/front.h:8`)
- MCP line limit: `MCP_LINE_MAX_BYTES = 1 MiB` (`src/mcp.h:14`)
- Depth and fuel caps: parser depth 1000 (`src/front/parser.c:20`), check depth
  2000 (`src/front/check.c:15`), eval depth 2000 and fuel 20000000
  (`src/front/core.h:14-15`), IR print depth 4000 (`src/front/lower.c:17`),
  Wasm nesting 2000 (`src/wasm.c:38`), IR heap limit `1 << 27` words
  (`src/ir.h:90`), circuit entries 1 to 64 (`src/circuit.h:18`), unroll 1024,
  circuit depth 4000, block 16, BabyBear `< 2^29` (`src/circuit.c:16-22`).

Build and verification (`Makefile:37,119-151`): `make build` builds 19 core
binaries and `make check` builds all 20 binaries (adding `build/wasmreadtool`),
runs `make check-clang` (20 `cc -Werror` commands), `build/wasmreadtool`,
`build/halo2-reader`, `build/plonky3-reader`, `build/frtool`, `sh test/gate.sh`,
`sh test/review.sh`, `build/fronttool`, `build/pathtool`, `build/reporttool`,
and `build/fmttool`. Offline targets outside `make check` are `make halo2-check`,
`make plonky3-check`, `make baseline`, and `make tokens`.

Seed host document errata (kept untouched per Q-S19-11 (a)): `docs/host/README.md`
(lines 74-98, 123, 189-209) reflects the S3/S14 seed host state (3 MCP tools,
S3 counts, broken `docs/CAPABILITY.md` link) and `docs/host/CAPABILITY.md`
reflects S1/S3 line numbers and counts. Current S19 host facts live in this
file, `docs/MCP.md`, `docs/VALIDATION.md`, and `probe/CAPABILITY.md`.

## 9. Open items

Assumptions (`O1` to `O3`, emitted by `langc report` and `langc check --json`)
and standing open items (`docs/PLAN.md` sections 6 and 13):

- **O1 (Merkle root injectivity, assumed)**: `rootInj` is an `OP_AXIOM` spliced
  into `Valid` `compose` (S8) and assumed by `langc circuit --compose` (S17).
  On accepted programs, `langc report` and `langc check --json` (`ok: true`)
  emit the `O1` row (`status`: `"assumed"` or `"not-used"`, `used`: `true` or
  `false`, and `symbols`: `["rootInj"]` only when `used` is `true`, else `[]`).
  On refused programs, `langc check --json` (`ok: false`) emits
  `"assumptions":[]` and `langc report` exits 1 with empty stdout.
- **O2 (Commutative signature aggregation, OPEN)**: `agg : Bag Sig -> Sig`
  requires a commutative signature scheme (`L1`). S10b implements single-sig
  BLS12-381 min-pk PoP verification in `build/quotientd`; multi-signature
  aggregation remains OPEN (`status`: `"open"` when `agg` is spliced,
  `symbols`: `[]`).
- **O3 (Hash collision resistance, assumed)**: four `OP_AXIOM` symbols
  (`nodeDigestInj`, `storeLeafInj`, `nodeNotEmpty`, `polLeafInj`,
  `src/front/json.c:529,546`) back `inclSound` (S8) and `polClauseSound` /
  `polClauseSat` (S18, S19 u4). `langc report` and `langc check --json` emit
  the `O3` row with every reached symbol in definition order.
- **K8 (In-circuit recursive proof verification, OPEN)**: RULED 2026-12-10
  (USER, S17): `langc circuit --compose DEF` writes an aggregation record (word
  `4`) naming both `Valid` steps, their roots, and `rootInj`; there is no
  in-circuit recursive verifier.
- **K9 (Policy completeness and retraction, PARTIAL)**: RULED 2026-12-11 (USER,
  `Q-S19-2 (b)`, `Q-S19-7 (a)`): K9 (2) (`polSat` corollary for a revealed
  clause) is DONE via `polClauseSat` (O3, law-only) and `peClauseSat`
  (O3-free). K9 (1) (general completeness `polClauseVerify c (polClauseProof c
  a) = polRoot a`, beyond closed `refl` cases) and K9 (3) (retraction
  `polReadback (polNorm p) = p`, dual to `polNormSection`) stay OPEN.
- **Foata decider soundness (OPEN)**: RULED 2026-11-07 (USER, `Q-S7-4 (a)`):
  `foataEq` decides trace equality operationally; its cubical soundness proof
  into `Path Trace` stays OPEN.
- **Closed items**: `K3` (S10 SHA-256, S10b BLS12-381), `K4` (S10 C99 Wasm
  interpreter), `K5` (`SPEC.md` final at S19 u7), `K6` (S2 `REFUSE_SIG` table),
  and `K10` (S19 u3, `Q-S19-6 (a)`, 3-factor 8-clause `polNorm` fixed via lazy
  path-eta in `nfrMk`/`nfrMeet`/`nfrJoin`). Standing engineering notes: `K1`
  (D1 digest rule), `K2` (D1 unmechanized scope), and `K7` (`conv_system_same`
  kernel fast path in `src/front/eval.c` must survive any kernel repin).

## 10. Milestones

| Milestone | Slices | Content | Commits | Status |
|---|---|---|---|---|
| M0 | S0 to S3 | Seed from `tcc-wasm`, cubical kernel + R0, `Amount`/`Bag`/`Value`/`Delta`/`Balanced`, `Pfin`/`Key`/`Footprint`, refusals | `c85f3dc` to `b2be134` | DONE |
| M1 | S4 to S8 | `Body`/`AuthTx`/`Mempool`/`QC`, static footprints and `Ind` (L3), `Trace`/`Blockchain` (L4, L9), `Ledger`/`Nerode`/Foata (L6), `Store`/`UTxO`/`Valid` (L7, O1, O3) | `c940cfe` to `8b0f52a` | DONE |
| M2 | S9, S10, S10b, S11, S17, S18 | T1 Wasm STF + `quotientd` (Wasm engine, SHA-256, BLS12-381, demos E1..E6), T3 `langc report`, T2 `langc circuit` + Halo2/Plonky3/LLZK printers, S18 policy normal forms and Merkle policy addresses | `8aaaea5` to `893e91b`, `78a8c72`, `050b1d4` | DONE |
| Agent (A1..A6) | S12 to S16 | `langc fmt`, `langc check --json`, `langc mcp`, `SKILL.md` + G1..G5 + `AGENTS.md`/`README.md`, `TOKEN-BASELINE.md` + `tokcount` | `3a99111` to `ffb4d1c` | DONE |
| M3 | S9, S10, S19 | R0 `notraptool` hardening, per-slice mutant suites, S19 u3 K10 1 GiB arena fix (`polNorm`), S19 u4 K9 (2) `polClauseSat`, S19 u5 `mcp` `circuit` tool; general performance tuning and recursive proof certificate (`K8`) remain open | `050b1d4` + S19 working tree | PARTIAL (open items in sec 9) |
| Close | S19 | `SKILL.md` S17/S18 update (u6), `SPEC.md`, `probe/CAPABILITY.md`, `docs/VALIDATION.md`, `docs/STATUS.md`, `docs/REPORT-JSON.md`/`CHECK-JSON.md` drift fixes (u7), final close gate and PLAN/README/AGENTS close (u8) | `050b1d4` + S19 close | DONE |

Status date: 2026-12-12 (S19 closed).
