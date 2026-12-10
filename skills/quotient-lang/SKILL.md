---
name: quotient-lang
description: Write, check and repair quotient-lang programs (a Cubical TT language for a quotient blockchain) with the langc checker. Use it for a ledger transfer, a UTxO spend, a mempool merge, a BLS quorum or a rollup of Valid claims.
---

# quotient-lang

## Routing rule

Use quotient-lang for the core logic of a quotient blockchain: a ledger
transfer (G1), a UTxO spend (G2), a mempool merge (G3), a BLS quorum (G4)
and a rollup of Valid claims (G5). No program reads a clock: a time word
gives `REFUSE_TIME`. Use something else for an EVM contract, a consensus
protocol and a general application (README.md, "When to reach for
quotient-lang").

## The loop

1. Write FILE.lang: one `def NAME : TYPE := TERM` for each value. A kit
   item (`Nat` or a Nat literal) needs the kit mode (`langc --kit`). G2,
   G3 and G5 are kit files (examples/skill/kit.txt). G1 and G4 are guest
   files.
2. Run `build/langc [--kit] check --json FILE.lang`. It writes one JSON
   line on stdout with `ok` and `diagnostics` (docs/CHECK-JSON.md). Exit
   0: accepted. Exit 1: refused. Exit 2: no JSON line, and stderr has
   `OOM`, `IO` or `USAGE`.
3. Read the `code` and the `message` of each diagnostic. Change the
   file, then do step 2 again.
4. Run `build/langc [--kit] fmt FILE.lang --check`. Exit 0 means the text
   is canonical. On exit 1, write `build/langc [--kit] fmt FILE.lang` to a
   temporary file and replace FILE.lang if that command succeeds. On exit
   2, fix the diagnostic first.
5. Run `build/langc [--kit] eval FILE.lang NAME` for the value of the def
   NAME. A Size prints as `szS (szS sz0)`, a Maybe as `some (...)` or
   `none`, a bit as `inr unit` (true) or `inl unit` (false), a Flag as
   `1` or `0` and a Nat as `44`. `some 5` of Maybe Nat prints as `5`.

## Verbs

`build/langc` with no argument writes this text on stderr and exits with
code 2:

```text
langc: USAGE: -: expected a command and a program path
usage: langc [--kit] check [--json] PROG
       langc [--kit] eval PROG NAME [ARGS...]
       langc [--kit] ir PROG
       langc [--kit] abi PROG [--text]
       langc [--kit] build PROG -o OUT [--runtime]
       langc [--kit] ind PROG
       langc [--kit] report PROG
       langc [--kit] fmt PROG [--check]
       langc [--kit] mcp
       langc footprint MODULE.wasm
--kit: the kit mode, the trusted test scope of the kit gate
```

- `check [--json] PROG`: plain text by default. With `--json`, see step 2.
- `eval PROG NAME [ARGS...]`: the value of the def NAME.
- `fmt PROG [--check]`: the canonical text of PROG.
- `mcp`: the MCP server for check, fmt and report (docs/MCP.md).
- This skill does not use the other verbs (docs/host/README.md).

## Examples

Run each command from the repository root. The block below each command
is its stdout and its stderr. The gate (test/skilltool.c) runs each
command and compares the output and the exit code with the text.

### G1

A ledger transfer. Each account starts with 2 units, and each `pay` moves
1 unit from account 0 to account 1. The third `pay` finds 0 units, so
`overdrawn` is `none`. It is a guest file: no command uses `--kit`.

File: examples/skill/g1-transfer.lang
```lang
-- G1 (S15, Q-S15-2 (a)): a transfer on a ledger. Each account starts with
-- 2 units. The step of Pay moves 1 unit from the sender to the receiver,
-- and debit gives none when the sender has 0 units. Ledger s0 is the set
-- quotient of the traces from s0. A guest file: it has no kit item.
def Val : Type 0 := Size

keyspace Bal : Size -> Key

family Pay := mk (from : Size) (to : Size)
  footprint b reads [Bal(b.from), Bal(b.to)] writes [Bal(b.from), Bal(b.to)]

def debit : Size -> Maybe Size :=
  fun (n : Size) => elim (fun (t : Size) => Maybe Size) none (fun (k : Size) (r : Maybe Size) => some k) n

step Pay p := [
  get x := Bal(p.from), get y := Bal(p.to),
  let d := debit x, let c := szS y,
  set Bal(p.from) := d, set Bal(p.to) := c
]

def pay0 : Body := bodyPay (mk sz0 (szS sz0))

def s0 : State := fun (k : Key) => szS (szS sz0)

def start : Ledger s0 := ledgerIn s0 traceEps

-- pay adds pay0 at the end of each trace of a ledger. bal reads the
-- balance of the receiver from the result state.
def pay : Ledger s0 -> Ledger s0 := fun (l : Ledger s0) => apply s0 l pay0

def bal : Ledger s0 -> Maybe Val :=
  fun (l : Ledger s0) => query s0 Val sizeIsSet (fun (s : State) => s (Bal (szS sz0))) l

def lawPaid : Path (Maybe Val) (bal (pay start)) (some (szS (szS (szS sz0)))) := refl

def lawShort : Path (Maybe Val) (bal (pay (pay (pay start)))) none := refl

def paidOnce : Maybe Val := bal (pay start)

def paidTwice : Maybe Val := bal (pay (pay start))

def overdrawn : Maybe Val := bal (pay (pay (pay start)))
```

`build/langc check examples/skill/g1-transfer.lang` gives:
```text
ok
```
The exit code is 0.

`build/langc eval examples/skill/g1-transfer.lang paidOnce` gives:
```text
some (szS (szS (szS sz0)))
```
The exit code is 0.

`build/langc eval examples/skill/g1-transfer.lang paidTwice` gives:
```text
some (szS (szS (szS (szS sz0))))
```
The exit code is 0.

`build/langc eval examples/skill/g1-transfer.lang overdrawn` gives:
```text
none
```
The exit code is 0.

### G2

A UTxO spend. `Mint` makes an output with the value 5, and `Spend` moves
it to a different key. A second spend of the same output gives `none`. It
is a kit file (examples/skill/kit.txt): each command uses `--kit`.

File: examples/skill/g2-utxo.lang
```lang
-- G2 (S15, Q-S15-2 (a)): a UTxO spend. The module is the module of
-- examples/demo/e1.lang. Mint makes an output with the value 5, and Spend
-- moves the value of an output to a different key. A second spend of the
-- same output gives none. Kit mode: Nat and the Nat literals are kit items.
def Val : Type 0 := Nat

keyspace Utxo : Size -> Key

family Mint := mt (mkey : Size) (mval : Nat) footprint b reads [Utxo(b.mkey)] writes [Utxo(b.mkey)]

family Spend := sp (src : Size) (dst : Size)
  footprint b reads [Utxo(b.src), Utxo(b.dst)] writes [Utxo(b.src), Utxo(b.dst)]

def chk : Nat -> Maybe Nat := fun (n : Nat) => flagIf (natEq n 0) none (some n)

step Mint q := [
  get v := Utxo(q.mkey),
  set Utxo(q.mkey) := 5
]

step Spend s := [
  get v := Utxo(s.src), get d := Utxo(s.dst),
  let c := chk v,
  set Utxo(s.src) := 0, set Utxo(s.dst) := c
]

def s0 : State := fun (k : Key) => 0

def tSpend : Trace := [bodyMint (mt sz0 5)] ++ [bodySpend (sp sz0 (szS sz0))]

def tTwice : Trace := tSpend ++ [bodySpend (sp sz0 (szS (szS sz0)))]

-- valueAt runs a trace from s0 and reads the key Utxo(k) of the result.
def valueAt : Size -> Trace -> Maybe Val :=
  fun (k : Size) (t : Trace) => option none (fun (s : State) => some (s (Utxo k))) ([[t]] s0)

def lawMoved : Path (Maybe Val) (valueAt (szS sz0) tSpend) (some 5) := refl

def lawTwice : Path (Maybe Val) (valueAt (szS (szS sz0)) tTwice) none := refl

def moved : Maybe Val := valueAt (szS sz0) tSpend

def spent : Maybe Val := valueAt sz0 tSpend

def spentTwice : Maybe Val := valueAt (szS (szS sz0)) tTwice
```

`build/langc --kit check examples/skill/g2-utxo.lang` gives:
```text
ok
```
The exit code is 0.

`build/langc --kit eval examples/skill/g2-utxo.lang moved` gives:
```text
5
```
The exit code is 0.

`build/langc --kit eval examples/skill/g2-utxo.lang spent` gives:
```text
0
```
The exit code is 0.

`build/langc --kit eval examples/skill/g2-utxo.lang spentTwice` gives:
```text
none
```
The exit code is 0.

### G3

A mempool merge. A mempool is a finite set of authorized transactions.
Thus a merge does not use the order of the two pools (`lawOrder`), and a
transaction in the two pools has one copy (`lawCopy`). It is a kit file.

File: examples/skill/g3-mempool.lang
```lang
-- G3 (S15, Q-S15-2 (a)): a mempool merge. The module is the module of
-- examples/demo/e3.lang. A mempool is a finite set of authorized
-- transactions. Thus a merge does not use the order of the two pools, and
-- a transaction in the two pools has one copy. Kit mode: Nat and the Nat
-- literals are kit items.
def Val : Type 0 := Nat

keyspace Utxo : Size -> Key

family Mint := mt (mkey : Size) (mval : Nat) footprint b reads [Utxo(b.mkey)] writes [Utxo(b.mkey)]

family Spend := sp (src : Size) (dst : Size)
  footprint b reads [Utxo(b.src), Utxo(b.dst)] writes [Utxo(b.src), Utxo(b.dst)]

def chk : Nat -> Maybe Nat := fun (n : Nat) => flagIf (natEq n 0) none (some n)

step Mint q := [
  get v := Utxo(q.mkey),
  set Utxo(q.mkey) := 5
]

step Spend s := [
  get v := Utxo(s.src), get d := Utxo(s.dst),
  let c := chk v,
  set Utxo(s.src) := 0, set Utxo(s.dst) := c
]

def Witness : Type 0 := Size

def witnessOk : Body -> Witness -> Sum Unit Unit := fun (b : Body) (w : Witness) => btrue

def tx : Body -> AuthTx :=
  fun (b : Body) => pack b (trunc1 (Sigma (w : Witness) (Path (Sum Unit Unit) (witnessOk b w) btrue)) (pack sz0 refl))

def mint0 : AuthTx := tx (bodyMint (mt sz0 5))

def mint1 : AuthTx := tx (bodyMint (mt (szS sz0) 7))

def spend0 : AuthTx := tx (bodySpend (sp sz0 (szS sz0)))

-- mint1 is in the two pools.
def pool1 : Mempool := union AuthTx (pfinOf AuthTx mint0) (pfinOf AuthTx mint1)

def pool2 : Mempool := union AuthTx (pfinOf AuthTx mint1) (pfinOf AuthTx spend0)

def txEq : AuthTx -> AuthTx -> Sum Unit Unit :=
  fun (x : AuthTx) (y : AuthTx) => flagIf (bodyEq (witness x) (witness y)) btrue bfalse

def lawOrder : Path Mempool (union AuthTx pool1 pool2) (union AuthTx pool2 pool1) :=
  unionComm AuthTx pool1 pool2

def lawCopy : Path Mempool (union AuthTx pool1 pool1) pool1 := unionIdem AuthTx pool1

def hasMint : Sum Unit Unit := pfinIn AuthTx txEq mint0 (union AuthTx pool1 pool2)

def hasSpend : Sum Unit Unit := pfinIn AuthTx txEq spend0 (union AuthTx pool2 pool1)

def hasOther : Sum Unit Unit :=
  pfinIn AuthTx txEq (tx (bodyMint (mt (szS (szS sz0)) 5))) (union AuthTx pool1 pool2)
```

`build/langc --kit check examples/skill/g3-mempool.lang` gives:
```text
ok
```
The exit code is 0.

`build/langc --kit eval examples/skill/g3-mempool.lang hasMint` gives:
```text
inr unit
```
The exit code is 0.

`build/langc --kit eval examples/skill/g3-mempool.lang hasSpend` gives:
```text
inr unit
```
The exit code is 0.

`build/langc --kit eval examples/skill/g3-mempool.lang hasOther` gives:
```text
inl unit
```
The exit code is 0.

### G4

A model of a BLS quorum with bits for signatures and `or` for `sigMul`.
The bag aggregate `agg` needs the commutativity law `sigComm`. This guest
file supplies the law. The last command checks examples/demo/e5.lang, a
kit file that the checker refuses because it lacks `sigComm`.

File: examples/skill/g4-quorum.lang
```lang
-- G4 (S15, Q-S15-2 (a), Q-S15-3 (a)): a BLS quorum. agg joins a bag of
-- signatures with sigMul. A bag has no order, thus agg needs the law
-- sigComm. This file is the repair of examples/demo/e5.lang
-- (REFUSE_BAG_NONCOMM). Here a signature is a bit and sigMul is or. There
-- are two nodes, and a quorum is a set that has the two nodes. A guest
-- file: it has no kit item.
def Node : Type 0 := Sum Unit Unit

def Body : Type 0 := Unit

def Sig : Type 0 := Sum Unit Unit

def sigIsSet : isSet Sig := bitIsSet

def sigOne : Sig := bfalse

def sigMul : Sig -> Sig -> Sig := or

def sigAssoc : (x : Sig) -> (y : Sig) -> (z : Sig) -> Path Sig (sigMul (sigMul x y) z) (sigMul x (sigMul y z)) :=
  orAssoc

def sigComm : (x : Sig) -> (y : Sig) -> Path Sig (sigMul x y) (sigMul y x) := orComm

def sigUnitL : (x : Sig) -> Path Sig (sigMul sigOne x) x := orUnitL

def nodeEq : Node -> Node -> Sum Unit Unit := eqBit

def quorum : Pfin Node -> Sum Unit Unit :=
  fun (q : Pfin Node) => elim (fun (s : Sum Unit Unit) => Sum Unit Unit) (fun (u : Unit) => bfalse) (fun (u : Unit) => pfinIn Node nodeEq btrue q) (pfinIn Node nodeEq bfalse q)

def signs : Node -> Body -> Sig -> Sum Unit Unit := fun (v : Node) (b : Body) (s : Sig) => s

def sigs : Bag Sig := bagOp Sig (bagOf Sig bfalse) (bagOf Sig btrue)

-- The two orders of the signatures give the same aggregate.
def lawOrder : Path Sig (agg sigs) (agg (bagOp Sig (bagOf Sig btrue) (bagOf Sig bfalse))) := refl

def aggSigs : Sig := agg sigs

def quorumBoth : Sum Unit Unit := quorum (union Node (pfinOf Node bfalse) (pfinOf Node btrue))

def quorumOne : Sum Unit Unit := quorum (pfinOf Node btrue)
```

`build/langc check examples/skill/g4-quorum.lang` gives:
```text
ok
```
The exit code is 0.

`build/langc eval examples/skill/g4-quorum.lang aggSigs` gives:
```text
inr unit
```
The exit code is 0.

`build/langc eval examples/skill/g4-quorum.lang quorumBoth` gives:
```text
inr unit
```
The exit code is 0.

`build/langc eval examples/skill/g4-quorum.lang quorumOne` gives:
```text
inl unit
```
The exit code is 0.

`build/langc --kit check --json examples/demo/e5.lang` gives:
```text
{"version":1,"ok":false,"diagnostics":[{"code":"REFUSE_BAG_NONCOMM","message":"Sig: agg at Bag Sig needs sigComm, the commutative clause (law L1, O2): the program does not define sigComm (PLAN section 4, USER ruling Q-S4-4 (a))","span":{"file":"examples/demo/e5.lang","line":5,"col":1,"end_line":5,"end_col":24},"hint":"Provide all Bag or Pfin path clauses, and define sigComm with the commutative law for Sig.","fix":null}],"progress":{"parsed":2,"typed":0,"laws_discharged":0,"laws_total":0},"axioms":[],"assumptions":[]}
```
The exit code is 1.

### G5

A rollup of two Valid claims. `Valid r r2` is a claim: a trace changes a
store with the Merkle root `r` into a store with the root `r2`. `compose`
joins `v1` and `v2`. The stores are equal, so the roots are equal. This kit
example uses natural numbers and simple arithmetic for its digests.

File: examples/skill/g5-rollup.lang
```lang
-- G5 (S15, Q-S15-2 (a)): a rollup of two Valid claims. The module is the
-- module of examples/demo/e4.lang. Valid r r2 is a truncated claim: a
-- trace changes a store with the Merkle root r into a store with the
-- Merkle root r2. compose joins two claims when the end root of the first
-- claim is the start root of the second claim. The families have no step,
-- thus each trace keeps the state. Kit mode: Nat and the Nat literals are
-- kit items.
def Val : Type 0 := Nat

def valZero : Val := 0

keyspace Utxo : Size -> Key

family Spend := sp (src : Size) (dst : Size)
  footprint b reads [Utxo(b.src), Utxo(b.dst)] writes [Utxo(b.src), Utxo(b.dst)]

family Mint := mt (mkey : Size) (mval : Nat) footprint b reads [Utxo(b.mkey)] writes [Utxo(b.mkey)]

def Digest : Type 0 := Nat

def digestAdd : Nat -> Nat -> Nat :=
  fun (x : Nat) (y : Nat) => option x (fun (s : Nat) => s) (natAdd x y)

def storeLeaf : Key -> Val -> Digest := fun (k : Key) (v : Val) => digestAdd v 1

def nodeDigest : Digest -> Digest -> Digest :=
  fun (a : Digest) (b : Digest) => digestAdd (digestAdd a (digestAdd a a)) (digestAdd b 1)

def emptyDigest : Digest := 0

def tEff : isSet Eff := effIsSet

def s0 : Store := fmPut (Utxo sz0) 5 (fmPut (Utxo sz0) 3 (fmPut (Utxo (szS sz0)) 7 fmEmpty))

def s1 : Store := fmPut (Utxo sz0) 5 (fmPut (Utxo (szS sz0)) 7 fmEmpty)

def s2 : Store := fmPut (Utxo (szS sz0)) 7 (fmPut (Utxo sz0) 5 fmEmpty)

def t1 : Trace := [bodySpend (sp sz0 (szS sz0))]

def t2 : Trace := [bodyMint (mt (szS (szS sz0)) 5)]

-- Claim a b is the witness type of Valid (storeRoot a) (storeRoot b): the
-- two stores, the trace and three paths.
def Claim : Store -> Store -> Type 0 :=
  fun (a : Store) (b : Store) => Sigma (x : Store) (Sigma (y : Store) (Sigma (u : Trace) (Prod (Path Digest (storeRoot x) (storeRoot a)) (Prod (Path Digest (storeRoot y) (storeRoot b)) (Path (Maybe State) ([[u]] (storeState x)) (some (storeState y)))))))

-- v1: fmOver removes an old write. v2: fmComm changes the order of two
-- entries.
def v1 : Valid (storeRoot s0) (storeRoot s1) :=
  trunc1 (Claim s0 s1) (pack s0 (pack s1 (pack t1 (pair refl (pair refl (fun (i : I) => some (storeState (fmOver (Utxo sz0) 5 3 (fmPut (Utxo (szS sz0)) 7 fmEmpty) i))))))))

def v2 : Valid (storeRoot s1) (storeRoot s2) :=
  trunc1 (Claim s1 s2) (pack s1 (pack s2 (pack t2 (pair refl (pair refl (fun (i : I) => some (storeState (fmComm (Utxo sz0) (Utxo (szS sz0)) 5 7 fmEmpty refl i))))))))

def v12 : Valid (storeRoot s0) (storeRoot s2) :=
  compose (storeRoot s0) (storeRoot s1) (storeRoot s2) v1 v2

def rootStart : Digest := storeRoot s0

def rootEnd : Digest := storeRoot s2

def sameRoot : Flag := natEq (storeRoot s0) (storeRoot s2)
```

`build/langc --kit check examples/skill/g5-rollup.lang` gives:
```text
ok
```
The exit code is 0.

`build/langc --kit eval examples/skill/g5-rollup.lang rootStart` gives:
```text
44
```
The exit code is 0.

`build/langc --kit eval examples/skill/g5-rollup.lang rootEnd` gives:
```text
44
```
The exit code is 0.

`build/langc --kit eval examples/skill/g5-rollup.lang sameRoot` gives:
```text
1
```
The exit code is 0.

### Circuit record (S17)

Use `build/langc --kit circuit FILE.lang --compose DEF` to write the
aggregation record of a `compose` def `DEF` as one line of numeric words
whose first word is `4`. The body of `DEF` must apply `compose` to 5
arguments, and arguments 4 and 5 must be def names in the file. Each root
must evaluate to a `Nat` numeral below the field modulus (`--field bn254`
is the default; `--field babybear` selects BabyBear); if not, the command
exits 1 with `REFUSE_CIRCUIT`. Combining `--compose` with `--step`,
`--witness` or `--entries` exits 2 with `USAGE`, as does a missing or
empty `--compose` argument.

Rule: the aggregation record assumes `rootInj`, because a root equality
gives a store equality only under `rootInj`. With each use of the record,
give the `O1` row of `build/langc --kit report FILE.lang`, and state no
store equality without it.

In G5 (`examples/skill/g5-rollup.lang`), the three stores `s0`, `s1` and
`s2` all have the Merkle root `44`, so `v12` records `44` for every root.
For an example with three distinct Merkle roots (`7`, `16` and `41`), see
`examples/compose-steps.lang` with def `v12`.
