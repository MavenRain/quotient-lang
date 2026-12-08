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
The exit code is 1.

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
