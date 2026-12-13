#!/bin/sh
# The kit gate. `make check` runs it from the kit directory after the build.
set -eu
fail=0
count=0
# kit LIST FILE prints --kit when FILE is a line of LIST. A row whose text uses a
# kit name or a Nat or word literal is a kit row (orbit-lang S3); the others run
# in guest mode.
kit() {
  if [ -f "$1" ] && rg -q -x -F "$2" "$1"; then echo --kit; fi
}
for prog in examples/*.lang; do
  out=$(build/langc $(kit examples/kit.txt "${prog#examples/}") check "$prog" 2>&1) || true
  count=$((count + 1))
  if [ "$out" != "ok" ]; then
    echo "FAIL $prog: $out"
    fail=$((fail + 1))
  fi
done
echo "examples: $count checked, $fail failed"

tmp=${TMPDIR:-/tmp}/langc-gate.$$
mkdir -p "$tmp"
awk 'BEGIN { printf "def deep : Nat := " } { } END {
  for (i = 0; i < 1100; i++) printf "("; printf "1"; for (i = 0; i < 1100; i++) printf ")"; print "" }' </dev/null >"$tmp/deep.lang"

# refusals DIR LABEL: each line of DIR/expect.txt is `FILE CODE`. `langc check`
# must exit 1 and print `langc: CODE: ...` on stderr.
refusals() {
  checked=0
  while read -r file code; do
    path="$1/$file"
    [ "$file" = "deep.lang" ] && path="$tmp/deep.lang"
    status=0
    build/langc $(kit "$1/kit.txt" "$file") check "$path" 2>"$tmp/err" >/dev/null || status=$?
    first=$(head -n 1 "$tmp/err")
    checked=$((checked + 1))
    case "$status:$first" in
      "1:langc: $code: "*) ;;
      *) echo "FAIL $file: want exit 1 and $code, got exit $status: $first"; fail=$((fail + 1)) ;;
    esac
  done <"$1/expect.txt"
  echo "$2 refusals: $checked checked"
}
refusals test/parse parse
refusals test/check check

# A REFUSE_KIT row refuses a kit item in guest mode only: `langc --kit check`
# must print ok.
kit_only=0
while read -r file code; do
  [ "$code" = "REFUSE_KIT" ] || continue
  status=0
  out=$(build/langc --kit check "test/check/$file" 2>&1) || status=$?
  kit_only=$((kit_only + 1))
  if [ "$status:$out" != "0:ok" ]; then
    echo "FAIL $file: want ok under --kit, got exit $status: $out"
    fail=$((fail + 1))
  fi
done <test/check/expect.txt
echo "kit-only refusals: $kit_only checked"

# A refl refusal shows both normal forms.
build/langc $(kit test/check/kit.txt bad-refl.lang) check test/check/bad-refl.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'the path at i1 is some 1201, but the type needs some 1200' "$tmp/err"; then
  echo "FAIL bad-refl.lang: the message does not show both normal forms"
  fail=$((fail + 1))
fi

# A REFUSE_TIME refusal names the op-count form (S3, O3).
time_hint=0
build/langc $(kit test/check/kit.txt time-block.lang) check test/check/time-block.lang 2>"$tmp/err" >/dev/null || true
time_hint=$((time_hint + 1))
if ! rg -q -F 'count operations: a position is `len r` (an OpPos) and a deadline is a count of later operations' "$tmp/err"; then
  echo "FAIL time-block.lang: the message does not name the op-count form"
  fail=$((fail + 1))
fi

# A higher-order Asset is refused at the slot, not later at valueBal (S2,
# USER ruling Q-S2-5 (a)): rule_value_count gives the same code.
build/langc check test/check/sig-asset-higher.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'Asset: the slot Asset must be first-order data' "$tmp/err"; then
  echo "FAIL sig-asset-higher.lang: the message does not name the Asset slot"
  fail=$((fail + 1))
fi
build/langc check test/check/sig-key-higher.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'Key: the slot Key must be first-order data' "$tmp/err"; then
  echo "FAIL sig-key-higher.lang: the message does not name the Key slot"
  fail=$((fail + 1))
fi
# The auth slots (S4, USER rulings Q-S4-1 (a), Q-S4-2 (a) and Q-S4-6 (a)):
# Witness is first-order data, Body does not mention Witness, and
# witnessOk has the kernel-fixed type.
build/langc check test/check/witness-higher.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'Witness: the slot Witness must be first-order data' "$tmp/err"; then
  echo "FAIL witness-higher.lang: the message does not name the Witness slot"
  fail=$((fail + 1))
fi
build/langc check test/check/body-has-witness.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'Body: the slot Body must not mention Witness' "$tmp/err"; then
  echo "FAIL body-has-witness.lang: the message does not name the Body slot"
  fail=$((fail + 1))
fi
build/langc check test/check/witnessok-type.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'witnessOk: witnessOk must have the type Body -> Witness -> Sum Unit Unit' "$tmp/err"; then
  echo "FAIL witnessok-type.lang: the message does not name the witnessOk type"
  fail=$((fail + 1))
fi
# The Digest slot and txid (S4, USER rulings Q-S4-2 (a), Q-S4-3 (a) and
# Q-S4-8 (a)): Digest is first-order data, and txid has the type Body ->
# Digest.
build/langc check test/check/digest-higher.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'Digest: the slot Digest must be first-order data' "$tmp/err"; then
  echo "FAIL digest-higher.lang: the message does not name the Digest slot"
  fail=$((fail + 1))
fi
build/langc check test/check/txid-reads-witness.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'txid: txid must have the type Body -> Digest' "$tmp/err"; then
  echo "FAIL txid-reads-witness.lang: the message does not name the txid type"
  fail=$((fail + 1))
fi
build/langc check test/check/txid-authtx.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'txid: txid must have the type Body -> Digest' "$tmp/err"; then
  echo "FAIL txid-authtx.lang: the message does not name the txid type"
  fail=$((fail + 1))
fi
# The Sig slot and agg (S4, USER rulings Q-S4-4 (a) and Q-S4-6 (a)): agg
# at Bag Sig needs sigComm, the commutative clause (law L1).
build/langc check test/check/sig-no-comm.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'Sig: agg at Bag Sig needs sigComm, the commutative clause (law L1, O2)' "$tmp/err"; then
  echo "FAIL sig-no-comm.lang: the message does not name the sigComm clause"
  fail=$((fail + 1))
fi
build/langc check test/check/sig-comm-wrong.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'sigComm: agg at Bag Sig needs sigComm, the commutative clause (law L1, O2)' "$tmp/err"; then
  echo "FAIL sig-comm-wrong.lang: the message does not name the sigComm clause"
  fail=$((fail + 1))
fi
# The QC prelude (S4, USER ruling Q-S4-5 (a)): quorum must have the type
# Pfin Node -> Sum Unit Unit.
build/langc check test/check/qc-quorum-wrong.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'quorum: quorum must have the type Pfin Node -> Sum Unit Unit' "$tmp/err"; then
  echo "FAIL qc-quorum-wrong.lang: the message does not name the quorum type"
  fail=$((fail + 1))
fi
# A fold out of Pfin without the idem case names the pfinIdem case (S3,
# law L2, USER ruling Q-S2-4 (a)).
build/langc check test/check/pfin-no-idem.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'the pfinIdem case is the idempotent clause (law L2)' "$tmp/err"; then
  echo "FAIL pfin-no-idem.lang: the message does not name the pfinIdem case"
  fail=$((fail + 1))
fi
# A fold out of Policy with a wrong case count names the bounded distributive
# lattice clauses, and the Owner slot must be first-order data (S18, USER
# rulings Q-S18-2 (a) and Q-S18-6 (a)).
build/langc check test/check/policy-fold-missing.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'the polAndComm, polOrComm, polAbsorbAnd and polDist cases are the bounded distributive lattice clauses (S18, Q-S18-2 (a))' "$tmp/err"; then
  echo "FAIL policy-fold-missing.lang: the message does not name the Policy lattice clauses"
  fail=$((fail + 1))
fi
build/langc check test/check/sig-owner-higher.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'Owner: the slot Owner must be first-order data' "$tmp/err"; then
  echo "FAIL sig-owner-higher.lang: the message does not name the Owner slot"
  fail=$((fail + 1))
fi
# Policy normalizer refusals (S18 u3): Owner family, 7-law fold into NFr,
# and polNorm without ownerLeTrans.
build/langc check test/check/policy-norm-owner-family.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'Owner: the slot Owner must have the type Type 0' "$tmp/err"; then
  echo "FAIL policy-norm-owner-family.lang: the message does not name the Owner slot type"
  fail=$((fail + 1))
fi
build/langc --kit check test/check/policy-norm-bad-fold.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'the polAndComm, polOrComm, polAbsorbAnd and polDist cases are the bounded distributive lattice clauses (S18, Q-S18-2 (a))' "$tmp/err"; then
  echo "FAIL policy-norm-bad-fold.lang: the message does not name the Policy lattice clauses"
  fail=$((fail + 1))
fi
build/langc --kit check test/check/policy-norm-no-proofs.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'bad: unknown name polNorm' "$tmp/err"; then
  echo "FAIL policy-norm-no-proofs.lang: the message does not name unknown polNorm"
  fail=$((fail + 1))
fi
# Policy address and soundness refusals (S18 u4): missing polLeaf, program
# axiom polLeafInj, and non-law def using polClauseSound (rule O7).
build/langc --kit check test/check/policy-addr-no-leaf.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'bad: unknown name polAddr' "$tmp/err"; then
  echo "FAIL policy-addr-no-leaf.lang: the message does not name unknown polAddr"
  fail=$((fail + 1))
fi
build/langc --kit check test/check/policy-addr-axiom.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'an axiom has no proof (rule R2)' "$tmp/err"; then
  echo "FAIL policy-addr-axiom.lang: the message does not name rule R2"
  fail=$((fail + 1))
fi
build/langc --kit check test/check/policy-addr-sound-def.lang 2>"$tmp/err" >/dev/null || true
if ! rg -q -F 'uses a law-only name' "$tmp/err"; then
  echo "FAIL policy-addr-sound-def.lang: the message does not name rule O7 law-only use"
  fail=$((fail + 1))
fi
echo "time hint: $time_hint checked"

# Each line of test/eval/expect.txt is `FILE NAME [ARGS] => OUTPUT`. `langc eval`
# must exit 0 and print OUTPUT.
evals=0
while IFS= read -r line; do
  want=${line#* => }
  set -- ${line%% => *}
  file=$1
  name=$2
  shift 2
  status=0
  got=$(build/langc $(kit examples/kit.txt "$file.lang") eval "examples/$file.lang" "$name" "$@" 2>"$tmp/err") || status=$?
  first=$(head -n 1 "$tmp/err")
  evals=$((evals + 1))
  case "$status|$got|$first" in
    "0|$want|"*) ;;
    *) echo "FAIL eval $file $name: want $want, got exit $status: $got $first"; fail=$((fail + 1)) ;;
  esac
done <test/eval/expect.txt
echo "evals: $evals checked"

# eval_refused STATUS CODE NAME [ARGS]: `langc --kit eval examples/entries.lang
# NAME ARGS` must exit STATUS and print `langc: CODE: NAME: ...` on stderr.
eval_refused() {
  want_status=$1
  code=$2
  shift 2
  status=0
  build/langc --kit eval examples/entries.lang "$@" 2>"$tmp/err" >/dev/null || status=$?
  case "$status:$(head -n 1 "$tmp/err")" in
    "$want_status:langc: $code: $1: "*) ;;
    *) echo "FAIL eval $*: want exit $want_status and $code, got exit $status"; fail=$((fail + 1)) ;;
  esac
}
eval_refused 2 EVAL_ARGS addPrice 1
eval_refused 2 EVAL_ARGS addPrice x 1
eval_refused 2 EVAL_ARGS addPrice 18446744073709551616 1
eval_refused 2 EVAL_ARGS pick 2 4 9
eval_refused 1 EVAL_ENTRY nope

# step_eval STATUS WANT FILE NAME [ARGS]: the step form of `langc --kit eval`
# (S9). The arguments of a step are the fields of the family, then the values
# of its reads. With STATUS 0 the command must exit 0 and print WANT (the
# flag, then the value of each write). With an other STATUS the command must
# exit STATUS and print `langc: WANT: NAME: ...` on stderr.
stepevals=0
step_eval() {
  want_status=$1
  want=$2
  shift 2
  status=0
  got=$(build/langc --kit eval "$@" 2>"$tmp/err") || status=$?
  first=$(head -n 1 "$tmp/err")
  stepevals=$((stepevals + 1))
  case "$want_status:$status:$got:$first" in
    "0:0:$want:") ;;
    "$want_status:$want_status::langc: $want: $2: "*) ;;
    *) echo "FAIL step eval $*: want exit $want_status and $want, got exit $status: $got $first"; fail=$((fail + 1)) ;;
  esac
}
step_eval 0 "1 6 5" test/ir/step.lang step_Pay 3 4 5 6
step_eval 0 "0" test/ir/step.lang step_Pay 3 4 0 6
step_eval 0 "1 5 5" test/ir/step.lang step_Pay 3 4 5 0
step_eval 0 "1 65535" examples/step-ok.lang step_Pay 1 2 65535 8 9
step_eval 2 EVAL_ARGS examples/step-ok.lang step_Pay 1 2 65536 8 9
step_eval 2 EVAL_ARGS test/ir/step.lang step_Pay 3 4 5
step_eval 2 EVAL_ARGS test/ir/step.lang step_Pay x 4 5 6
step_eval 2 EVAL_ARGS test/ir/step.lang step_Pay 3 4 5 abc
echo "step evals: $stepevals checked"

# The target (S3). The Wasm writer is in the build: `langc build
# examples/functions.lang` must exit 0 and write a module that wasm-validate
# accepts.
builds=0
status=0
build/langc $(kit examples/kit.txt functions.lang) build examples/functions.lang -o "$tmp/functions.wasm" 2>"$tmp/err" || status=$?
builds=$((builds + 1))
if [ "$status" -ne 0 ] || ! wasm-validate "$tmp/functions.wasm" 2>>"$tmp/err"; then
  echo "FAIL build functions: want exit 0 and a valid module, got exit $status: $(head -n 1 "$tmp/err")"
  fail=$((fail + 1))
fi
echo "builds: $builds checked"

# The IR (S3): `langc ir examples/functions.lang` must exit 0 and give one
# func line for each line of `langc abi`.
irs=0
status=0
build/langc $(kit examples/kit.txt functions.lang) ir examples/functions.lang >"$tmp/ir.txt" 2>"$tmp/ir.err" || status=$?
irs=$((irs + 1))
funcs=$(rg -c '^func ' "$tmp/ir.txt" || echo 0)
entries=$(build/langc $(kit examples/kit.txt functions.lang) abi examples/functions.lang | rg -c '.' || echo 0)
[ "$status" -eq 0 ] && [ "$funcs" -gt 0 ] && [ "$funcs" -eq "$entries" ] || { echo "FAIL ir functions: exit $status, $funcs funcs for $entries entries: $(head -n 1 "$tmp/ir.err")"; fail=$((fail + 1)); }
echo "ir: $irs lowered"

# The IR refusals (S3): `langc --kit check` must accept each file, and
# `langc --kit ir` must exit 1 and print `langc: ` and the given text first.
# closure.lang gives a function value at run time (REFUSE_RUNTIME_CLOSURE).
# kmap.lang uses a KMap operation at run time (a refuse() arm of lower.c).
# tree.lang folds a tree that exists only at run time (REFUSE_RUNTIME_TREE).
# spine.lang walks lists that exist only at run time, so its heap use has no
# static bound (S3).
# step-val.lang has a step and a `Val` that is not Nat, Amount, Flag or Size
# (S9: a step entry reads and writes each `Val` as one word).
# test/ir/step-memory.lang has a definition with the name of the memory
# export of a step module (S9 u3b, Q-S9-21 (a)).
irrefusals=0
ir_refused() {
  status=0
  build/langc --kit check "test/ir/$1" > /dev/null 2>&1 || status=$?
  [ "$status" -eq 0 ] || { echo "FAIL $1: check exit $status"; fail=$((fail + 1)); }
  status=0
  first=$(build/langc --kit ir "test/ir/$1" 2>&1 > /dev/null) || status=$?
  case "$status:$first" in
    "1:langc: $2"*) ;;
    *) echo "FAIL $1: want exit 1 and $2, got exit $status: $first"; fail=$((fail + 1)) ;;
  esac
  irrefusals=$((irrefusals + 1))
}
ir_refused closure.lang "REFUSE_RUNTIME_CLOSURE: bad: "
ir_refused kmap.lang "REFUSE_LOWER: got: the Wasm host does not lower an elim, KMap"
ir_refused tree.lang "REFUSE_RUNTIME_TREE: tips: "
ir_refused step-val.lang "REFUSE_LOWER: step_Pay: the Wasm host does not lower a step when the type Val is not Nat, Amount, Flag or Size"
ir_refused step-memory.lang "REFUSE_LOWER: step_Pay: a definition has the name of the memory export"
ir_refused spine.lang "REFUSE_LOWER: trapHead: heap use has no static bound"
ir_refused hop.lang "REFUSE_LOWER: hopDepth: a recursive fold over a block of families"
echo "ir refusals: $irrefusals checked"

# The Ind matrix (S5 unit 5, Q-S5-32 (a)). Each line of test/ind/expect.txt is
# `NAME ROW`: `langc --kit ind` of examples/ind-*.lang and test/ind/*.lang must
# exit 0 and print the rows of NAME.lang in the file order. A refused program
# stays refused, and a program with no footprint family prints no row.
: >"$tmp/ind.txt"
for prog in examples/ind-*.lang test/ind/*.lang; do
  name=$(basename "$prog" .lang)
  status=0
  build/langc --kit ind "$prog" >"$tmp/ind.one" 2>"$tmp/err" || status=$?
  [ "$status" -eq 0 ] || { echo "FAIL ind $name: want exit 0, got exit $status: $(head -n 1 "$tmp/err")"; fail=$((fail + 1)); }
  awk -v n="$name" '{print n " " $0}' "$tmp/ind.one" >>"$tmp/ind.txt"
done
cmp -s "$tmp/ind.txt" test/ind/expect.txt || { echo "FAIL ind rows: the rows are not the rows of test/ind/expect.txt"; fail=$((fail + 1)); }
indrows=$(awk 'END {print NR}' "$tmp/ind.txt")
status=0
build/langc $(kit test/check/kit.txt step-reads-witness.lang) ind test/check/step-reads-witness.lang >"$tmp/ind.one" 2>"$tmp/err" || status=$?
case "$status:$(head -n 1 "$tmp/err")" in
  "1:langc: REFUSE_WITNESS_READ: "*) ;;
  *) echo "FAIL ind step-reads-witness: want exit 1 and REFUSE_WITNESS_READ, got exit $status"; fail=$((fail + 1)) ;;
esac
if [ -s "$tmp/ind.one" ]; then
  echo "FAIL ind step-reads-witness: a refused program printed a row"
  fail=$((fail + 1))
fi
status=0
build/langc $(kit examples/kit.txt functions.lang) ind examples/functions.lang >"$tmp/ind.one" 2>"$tmp/err" || status=$?
[ "$status" -eq 0 ] && [ ! -s "$tmp/ind.one" ] || { echo "FAIL ind functions: want exit 0 and no row, got exit $status"; fail=$((fail + 1)); }
indrows=$((indrows + 2))
echo "ind rows: $indrows checked"

# The JSON report (S11 u2 to u5, Q-S11-1 (a), Q-S11-6 (a), Q-S11-16 (a)).
# Footprint examples (examples/ind-*.lang and test/ind/*.lang) cross-checked
# against test/ind/expect.txt, followed by the u3 axioms, u4 shards, and u5
# ind, golden, doc, refusal and IO checks.
: >"$tmp/rep.txt"
for prog in examples/ind-*.lang test/ind/*.lang; do
  name=$(basename "$prog" .lang)
  status=0
  build/langc --kit report "$prog" >"$tmp/rep.one" 2>"$tmp/err" || status=$?
  [ "$status" -eq 0 ] || { echo "FAIL report $name: want exit 0, got exit $status: $(head -n 1 "$tmp/err")"; fail=$((fail + 1)); }
  lines=$(awk 'END {print NR}' "$tmp/rep.one")
  [ "$lines" -eq 1 ] || { echo "FAIL report $name: want 1 line, got $lines"; fail=$((fail + 1)); }
  rstatus=0
  build/reporttool --ind-render <"$tmp/rep.one" >"$tmp/rep.ind" 2>"$tmp/err" || rstatus=$?
  [ "$rstatus" -eq 0 ] || { echo "FAIL report render $name: want exit 0, got exit $rstatus: $(head -n 1 "$tmp/err")"; fail=$((fail + 1)); }
  awk -v n="$name" '{print n " " $0}' "$tmp/rep.ind" >>"$tmp/rep.txt"
done
cmp -s "$tmp/rep.txt" test/ind/expect.txt || { echo "FAIL report ind cross-check: rendered ind rows differ from test/ind/expect.txt"; fail=$((fail + 1)); }
reprows=$(awk 'END {print NR}' "$tmp/rep.txt")
status=0
build/langc $(kit test/check/kit.txt step-reads-witness.lang) report test/check/step-reads-witness.lang >"$tmp/rep.one" 2>"$tmp/err" || status=$?
case "$status:$(head -n 1 "$tmp/err")" in
  "1:langc: REFUSE_WITNESS_READ: "*) ;;
  *) echo "FAIL report step-reads-witness: want exit 1 and REFUSE_WITNESS_READ, got exit $status"; fail=$((fail + 1)) ;;
esac
if [ -s "$tmp/rep.one" ]; then
  echo "FAIL report step-reads-witness: a refused program printed stdout"
  fail=$((fail + 1))
fi
status=0
build/langc report >"$tmp/rep.one" 2>"$tmp/err" || status=$?
[ "$status" -eq 2 ] && [ ! -s "$tmp/rep.one" ] || { echo "FAIL report usage no-prog: want exit 2 and empty stdout, got exit $status"; fail=$((fail + 1)); }
status=0
build/langc report examples/ind-spaces.lang extra >"$tmp/rep.one" 2>"$tmp/err" || status=$?
[ "$status" -eq 2 ] && [ ! -s "$tmp/rep.one" ] || { echo "FAIL report usage extra-arg: want exit 2 and empty stdout, got exit $status"; fail=$((fail + 1)); }
reprows=$((reprows + 3))
# The law and assumption rows (S11 u3, Q-S11-17 (a) to Q-S11-19 (a)). For each
# of the 82 examples and the 5 valid demos, `langc report` must exit 0 and
# print 1 line. `reporttool --axioms-render` must accept that line: the kernel
# discharges the 9 laws L1 to L9, and O2 is open or not-used with no symbols.
# With the progress counts of the `langc check --json PROG` line (S13 u3,
# Q-S13-4 (a): a pass has typed = parsed and laws_discharged = laws_total),
# its output must be the bytes of that line: version 1, ok true, no
# diagnostics, the axioms and the assumptions of the report.
# `langc check PROG --json` must print the same bytes. The 10 law files
# bag, pfin, authtx, step-ok, eval-append, nerode, valid, compose-steps, value
# and chain must pass.
axrows=0
axlaws=0
for prog in examples/*.lang examples/demo/e1.lang examples/demo/e2.lang examples/demo/e3.lang examples/demo/e4.lang examples/demo/e6.lang; do
  name=${prog#examples/}
  case "$prog" in
    examples/demo/*) axkit=--kit ;;
    *) axkit=$(kit examples/kit.txt "$name") ;;
  esac
  axrows=$((axrows + 1))
  status=0
  build/langc $axkit report "$prog" >"$tmp/rep.one" 2>"$tmp/err" || status=$?
  lines=$(awk 'END {print NR}' "$tmp/rep.one")
  if [ "$status" -ne 0 ] || [ "$lines" -ne 1 ]; then
    echo "FAIL report axioms $name: want exit 0 and 1 line, got exit $status and $lines lines: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  status=0
  build/langc $axkit check --json "$prog" >"$tmp/rep.chk" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ] || [ -s "$tmp/err" ]; then
    echo "FAIL report axioms $name: want check --json to exit 0 with no stderr text, got exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  status=0
  build/langc $axkit check "$prog" --json >"$tmp/rep.chk2" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ] || ! cmp -s "$tmp/rep.chk" "$tmp/rep.chk2"; then
    echo "FAIL report axioms $name: want check PROG --json to exit 0 and to print the check --json PROG bytes, got exit $status"
    fail=$((fail + 1))
    continue
  fi
  rstatus=0
  build/reporttool --axioms-render "$tmp/rep.chk" <"$tmp/rep.one" >"$tmp/rep.ax" 2>"$tmp/err" || rstatus=$?
  if [ "$rstatus" -ne 0 ]; then
    echo "FAIL report axioms render $name: want exit 0, got exit $rstatus: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  if ! cmp -s "$tmp/rep.ax" "$tmp/rep.chk"; then
    echo "FAIL report axioms $name: want check --json to print the --axioms-render bytes"
    fail=$((fail + 1))
    continue
  fi
  case "$name" in
    bag.lang | pfin.lang | authtx.lang | step-ok.lang | eval-append.lang | nerode.lang | valid.lang | compose-steps.lang | value.lang | chain.lang) axlaws=$((axlaws + 1)) ;;
  esac
done
[ "$axlaws" -eq 10 ] || { echo "FAIL report axioms law files: want 10 law files to pass, got $axlaws"; fail=$((fail + 1)); }
# The assumption rows of 8 programs (S11 u3, Q-S11-18 (a)). O2 is open when the
# program has the agg definition, and it is used only when a program
# definition reaches agg. O1 and O3 are assumed only when a program definition
# reaches their symbols.
while read -r prog axwant; do
  name=${prog#examples/}
  case "$prog" in
    examples/demo/*) axkit=--kit ;;
    *) axkit=$(kit examples/kit.txt "$name") ;;
  esac
  axrows=$((axrows + 1))
  status=0
  build/langc $axkit report "$prog" </dev/null >"$tmp/rep.one" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ] || ! rg -q -F -e "$axwant" "$tmp/rep.one"; then
    echo "FAIL report assumption $name: want exit 0 and $axwant, got exit $status"
    fail=$((fail + 1))
  fi
done <<'AXROWS'
examples/agg.lang {"id":"O2","status":"open","used":true,"symbols":[]}
examples/agg-bag.lang {"id":"O2","status":"open","used":true,"symbols":[]}
examples/qc.lang {"id":"O2","status":"open","used":false,"symbols":[]}
examples/step-qc.lang {"id":"O2","status":"open","used":false,"symbols":[]}
examples/valid.lang {"id":"O1","status":"assumed","used":true,"symbols":["rootInj"]}
examples/compose-steps.lang {"id":"O1","status":"assumed","used":true,"symbols":["rootInj"]}
examples/demo/e4.lang {"id":"O1","status":"assumed","used":true,"symbols":["rootInj"]}
examples/incl-sound.lang {"id":"O3","status":"assumed","used":true,
AXROWS
reprows=$((reprows + axrows + 1))
# The shard decomposition, cross-shard letters and full ind cross-check
# (S11 u4 to u5, Q-S11-20 (a) to Q-S11-25 (a)). For each of the 82 examples
# and the 5 valid demos, `reporttool --shards-check` must accept the report
# line and `reporttool --ind-render` must equal live `langc ind`. Four
# programs must also match their exact "shards" object.
shrows=0
indrows=0
for prog in examples/*.lang examples/demo/e1.lang examples/demo/e2.lang examples/demo/e3.lang examples/demo/e4.lang examples/demo/e6.lang; do
  name=${prog#examples/}
  case "$prog" in
    examples/demo/*) shkit=--kit ;;
    *) shkit=$(kit examples/kit.txt "$name") ;;
  esac
  shrows=$((shrows + 1))
  indrows=$((indrows + 1))
  status=0
  build/langc $shkit report "$prog" >"$tmp/rep.one" 2>"$tmp/err" || status=$?
  lines=$(awk 'END {print NR}' "$tmp/rep.one")
  if [ "$status" -ne 0 ] || [ "$lines" -ne 1 ]; then
    echo "FAIL report shards $name: want exit 0 and 1 line, got exit $status and $lines lines: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  rstatus=0
  build/reporttool --shards-check <"$tmp/rep.one" 2>"$tmp/err" || rstatus=$?
  if [ "$rstatus" -ne 0 ]; then
    echo "FAIL report shards check $name: want exit 0, got exit $rstatus: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
  fi
  rstatus=0
  build/reporttool --ind-render <"$tmp/rep.one" >"$tmp/rep.ind" 2>"$tmp/err" || rstatus=$?
  if [ "$rstatus" -ne 0 ]; then
    echo "FAIL report ind render $name: want exit 0, got exit $rstatus: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  status=0
  build/langc $shkit ind "$prog" >"$tmp/rep.lind" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ] || ! cmp -s "$tmp/rep.ind" "$tmp/rep.lind"; then
    echo "FAIL report ind live $name: want langc ind exit 0 and bytes equal to --ind-render, got exit $status"
    fail=$((fail + 1))
  fi
done
while read -r prog shwant; do
  name=${prog#examples/}
  case "$prog" in
    examples/demo/*) shkit=--kit ;;
    *) shkit=$(kit examples/kit.txt "$name") ;;
  esac
  shrows=$((shrows + 1))
  status=0
  build/langc $shkit report "$prog" </dev/null >"$tmp/rep.one" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ] || ! rg -q -F -e "$shwant" "$tmp/rep.one"; then
    echo "FAIL report shards exact $name: want exit 0 and $shwant, got exit $status"
    fail=$((fail + 1))
  fi
done <<'SHROWS'
examples/ind-spaces.lang "shards":{"touched":[{"family":"Pay","spaces":["Bal"]},{"family":"Cast","spaces":["Vote"]}],"cross_shard_letter_count":0,"cross_shard_letters":[],"components":[["Pay"],["Cast"]]}
examples/ind-acct.lang "shards":{"touched":[{"family":"Pay","spaces":["Bal","Total"]}],"cross_shard_letter_count":1,"cross_shard_letters":["Pay"],"components":[["Pay"]]}
examples/demo/e1.lang "shards":{"touched":[{"family":"Mint","spaces":["Utxo"]},{"family":"Spend","spaces":["Utxo"]}],"cross_shard_letter_count":0,"cross_shard_letters":[],"components":[["Mint","Spend"]]}
examples/agg.lang "shards":{"touched":[],"cross_shard_letter_count":0,"cross_shard_letters":[],"components":[]}
SHROWS
# Curated golden reports, doc golden example, demo/e5 refusal, and missing
# file IO error (S11 u5, Q-S11-26 (a), Q-S11-27 (a)).
u5rows=0
grows=0
gfiles=0
for gf in test/report/*.json; do
  if [ -f "$gf" ]; then gfiles=$((gfiles + 1)); fi
done
while read -r prog; do
  [ -n "$prog" ] || continue
  name=${prog#examples/}
  case "$prog" in
    examples/demo/*) gkit=--kit ;;
    *) gkit=$(kit examples/kit.txt "$name") ;;
  esac
  base=$(basename "$prog" .lang)
  gold="test/report/$base.json"
  grows=$((grows + 1))
  u5rows=$((u5rows + 1))
  status=0
  build/langc $gkit report "$prog" </dev/null >"$tmp/rep.one" 2>"$tmp/err" || status=$?
  lines=$(awk 'END {print NR}' "$tmp/rep.one")
  if [ "$status" -ne 0 ] || [ "$lines" -ne 1 ] || [ ! -f "$gold" ] || ! cmp -s "$tmp/rep.one" "$gold"; then
    echo "FAIL report golden $base: want exit 0, 1 line and exact match with $gold, got exit $status and $lines lines"
    fail=$((fail + 1))
  fi
done <test/report/list.txt
if [ "$grows" -eq 0 ] || [ "$grows" -ne "$gfiles" ]; then
  echo "FAIL report goldens count: list has $grows rows, test/report has $gfiles json files"
  fail=$((fail + 1))
fi
dstatus=0
awk '/^```json$/ { o++; f = 1; next } f && /^```$/ { c++; f = 0; next } f { print } END { if (o != 1 || c != 1) exit 2 }' docs/REPORT-JSON.md >"$tmp/rep.doc" || dstatus=$?
dlines=$(awk 'END {print NR}' "$tmp/rep.doc")
status=0
build/langc --kit report examples/demo/e1.lang >"$tmp/rep.one" 2>"$tmp/err" || status=$?
if [ "$dstatus" -ne 0 ] || [ "$dlines" -ne 1 ] || [ "$status" -ne 0 ] || ! cmp -s "$tmp/rep.doc" test/report/e1.json || ! cmp -s "$tmp/rep.doc" "$tmp/rep.one"; then
  echo "FAIL report doc golden: want 1 json fence line equal to test/report/e1.json and live e1, got awk $dstatus lines $dlines e1 $status"
  fail=$((fail + 1))
fi
u5rows=$((u5rows + 1))
status=0
build/langc --kit report examples/demo/e5.lang >"$tmp/rep.one" 2>"$tmp/err" || status=$?
case "$status:$(head -n 1 "$tmp/err")" in
  "1:langc: REFUSE_BAG_NONCOMM: "*) ;;
  *) echo "FAIL report demo/e5: want exit 1 and REFUSE_BAG_NONCOMM, got exit $status: $(head -n 1 "$tmp/err")"; fail=$((fail + 1)) ;;
esac
if [ -s "$tmp/rep.one" ]; then
  echo "FAIL report demo/e5: a refused program printed stdout"
  fail=$((fail + 1))
fi
u5rows=$((u5rows + 1))
status=0
build/langc report test/report/nosuch.lang >"$tmp/rep.one" 2>"$tmp/err" || status=$?
[ "$status" -eq 2 ] && [ ! -s "$tmp/rep.one" ] || { echo "FAIL report missing file: want exit 2 and empty stdout, got exit $status"; fail=$((fail + 1)); }
u5rows=$((u5rows + 1))
reprows=$((reprows + shrows + indrows + u5rows))
echo "report rows: $reprows checked"

# The IR lowerings (S3): `langc
# --kit check` must accept each file and `langc --kit ir` must exit 0. The
# IR text of natops.lang and of block.lang (S3) and of step.lang (S9: the
# step entry) must be test/ir/natops.ir, test/ir/block.ir and
# test/ir/step.ir (golden files: a change of the lowering changes the
# text).
irlowered=0
ir_lowered() {
  status=0
  build/langc --kit check "test/ir/$1" > /dev/null 2>&1 || status=$?
  [ "$status" -eq 0 ] || { echo "FAIL $1: check exit $status"; fail=$((fail + 1)); }
  status=0
  build/langc --kit ir "test/ir/$1" >"$tmp/$1.ir" 2>"$tmp/ir.err" || status=$?
  [ "$status" -eq 0 ] || { echo "FAIL $1: want ir exit 0, got exit $status: $(head -n 1 "$tmp/ir.err")"; fail=$((fail + 1)); }
  irlowered=$((irlowered + 1))
}
ir_lowered natops.lang
cmp -s "$tmp/natops.lang.ir" test/ir/natops.ir || { echo "FAIL natops.lang: the IR text is not test/ir/natops.ir"; fail=$((fail + 1)); }
ir_lowered block.lang
cmp -s "$tmp/block.lang.ir" test/ir/block.ir || { echo "FAIL block.lang: the IR text is not test/ir/block.ir"; fail=$((fail + 1)); }
ir_lowered step.lang
cmp -s "$tmp/step.lang.ir" test/ir/step.ir || { echo "FAIL step.lang: the IR text is not test/ir/step.ir"; fail=$((fail + 1)); }
echo "ir lowerings: $irlowered lowered"

# The writer (S3): `langc --kit build
# test/ir/natops.lang` must exit 0 and write a module that wasm-validate
# accepts. In `wasm-objdump -x`, memory 0 must have 1 page (minimum =
# maximum = the pages of the largest heap bound, at least 1). The module of
# examples/functions.lang (the builds rows) has 0 heap words: its memory 0
# must also have 1 page. The differential grid below runs these modules
# with node and compares their results with the evaluator.

status=0
build/langc --kit build test/ir/natops.lang -o "$tmp/natops.wasm" 2>"$tmp/err" || status=$?
if [ "$status" -ne 0 ] || ! wasm-validate "$tmp/natops.wasm" 2>>"$tmp/err"; then
  echo "FAIL build natops: want exit 0 and a valid module, got exit $status: $(head -n 1 "$tmp/err")"
  fail=$((fail + 1))
fi
# The module of test/ir/block.lang (S3): the same build
# check. The notrap row below uses it.
status=0
build/langc --kit build test/ir/block.lang -o "$tmp/block.wasm" 2>"$tmp/err" || status=$?
if [ "$status" -ne 0 ] || ! wasm-validate "$tmp/block.wasm" 2>>"$tmp/err"; then
  echo "FAIL build block: want exit 0 and a valid module, got exit $status: $(head -n 1 "$tmp/err")"
  fail=$((fail + 1))
fi
# The module of examples/state-no-history.lang (Q-S3-3 (b)): build lowers a
# state family as a plain family. The same build check; the notrap row
# below uses it, as does the differential grid.
status=0
build/langc $(kit examples/kit.txt state-no-history.lang) build examples/state-no-history.lang -o "$tmp/state-no-history.wasm" 2>"$tmp/err" || status=$?
if [ "$status" -ne 0 ] || ! wasm-validate "$tmp/state-no-history.wasm" 2>>"$tmp/err"; then
  echo "FAIL build state-no-history: want exit 0 and a valid module, got exit $status: $(head -n 1 "$tmp/err")"
  fail=$((fail + 1))
fi
for mod in natops functions; do
  wasm-objdump -x "$tmp/$mod.wasm" 2>/dev/null | rg -q -x -F ' - memory[0] pages: initial=1 max=1' ||
    { echo "FAIL $mod.wasm: memory 0 is not initial=1 max=1"; fail=$((fail + 1)); }
done
# build/notraptool (test/notraptool.c, S3) must accept the
# modules of natops.lang, block.lang, functions.lang and
# state-no-history.lang: exit 0 and no output. It fails a module with unreachable, memory.grow, an opcode that
# is not in src/wasmop.h, an i64.div_u or i64.rem_u with no divisor guard,
# a memory with no maximum or a maximum that is not the minimum, an import,
# or a second memory (S9 u6, Q-S9-41 (a)).
notrapmods=0
for mod in natops block functions state-no-history; do
  notrapmods=$((notrapmods + 1))
  status=0
  got=$(build/notraptool "$tmp/$mod.wasm" 2>&1) || status=$?
  [ "$status" -eq 0 ] && [ -z "$got" ] ||
    { echo "FAIL notrap $mod.wasm: want exit 0 and no output, got exit $status: $got"; fail=$((fail + 1)); }
done
echo "notrap modules: $notrapmods checked"
# The bad rows (S3): each line of test/notrap/bad/expect.txt is
# `NAME MESSAGE`. wat2wasm makes $tmp/NAME.wasm from test/notrap/bad/NAME.wat.
# build/notraptool must exit 1 and print the one line
# `notraptool: $tmp/NAME.wasm: MESSAGE`.
notrapbad=0
while read -r name msg; do
  notrapbad=$((notrapbad + 1))
  status=0
  got=$(wat2wasm --enable-annotations --enable-multi-memory "test/notrap/bad/$name.wat" -o "$tmp/$name.wasm" 2>&1 && build/notraptool "$tmp/$name.wasm" 2>&1) || status=$?
  [ "$status" -eq 1 ] && [ "$got" = "notraptool: $tmp/$name.wasm: $msg" ] ||
    { echo "FAIL notrap bad $name: want exit 1 and $msg, got exit $status: $got"; fail=$((fail + 1)); }
done <test/notrap/bad/expect.txt
echo "notrap bad rows: $notrapbad checked"
# The footprint bad rows (S9 u6, Q-S9-42 (a)): each line of
# test/footprint/bad.txt is `NAME OCTAL TAIL`. printf writes the bytes of
# OCTAL to $tmp/fp-NAME.wasm. `build/langc footprint` must exit 1, and its
# first stderr line must start with `langc: FOOTPRINT: -: ` and end with TAIL.
fpbad=0
while read -r name octal tail; do
  fpbad=$((fpbad + 1))
  printf "$octal" >"$tmp/fp-$name.wasm"
  status=0
  build/langc footprint "$tmp/fp-$name.wasm" >/dev/null 2>"$tmp/fp-bad.err" || status=$?
  first=$(head -n 1 "$tmp/fp-bad.err")
  case "$status:$first" in
    "1:langc: FOOTPRINT: -: "*"$tail") ;;
    *) echo "FAIL footprint bad $name: want exit 1 and FOOTPRINT ... $tail, got exit $status: $first"; fail=$((fail + 1)) ;;
  esac
done <test/footprint/bad.txt
echo "footprint bad rows: $fpbad checked"
# The kit evals of test/ir/spine.lang at 4. Each line is `NAME VALUE`.
spineevals=0
while read -r name want; do
  got=$(build/langc --kit eval test/ir/spine.lang "$name" 4 2>&1) || got="exit $?: $got"
  spineevals=$((spineevals + 1))
  [ "$got" = "$want" ] || { echo "FAIL spine $name 4: want $want, got $got"; fail=$((fail + 1)); }
done <<'EOF'
foldOnes 8
mapUp 20
bindUp 50
filterUp 3
trapHead 1
trapSum 3
filterTrap 7
bindTrap 1
sizeSum 20
sizeTrap 4
EOF
echo "spine evals: $spineevals checked"

# Run the scalar exports on the same grid as the evaluator. Option results
# stay outside the Wasm ABI in this slice.
wasms=0
fpmods=0
notrapwasms=0
cases=0
mismatches=0
stepruns=0
nodemods=0
nodemalformed=0
nodeedge=0
wasmrefused=0
stepexports=0
for f in examples/*.lang test/ir/natops.lang test/ir/block.lang test/ir/step.lang test/ir/step-empty.lang test/ir/step-pages.lang; do
  mode=$(kit examples/kit.txt "${f#examples/}")
  case "$f" in test/ir/*) mode=--kit ;; esac
  w="$tmp/$(basename "$f" .lang).wasm"
  # The step of these 4 examples has no code in the Wasm host (a Size
  # constructor or an elim in the step). `langc build` must refuse the module
  # with REFUSE_LOWER (Q-S9-12 (a)); the module has no differential row.
  case "$f" in
    examples/ledger.lang|examples/prefix.lang|examples/step-hygiene.lang|examples/step-run-maybe.lang)
      status=0
      first=$(build/langc $mode build "$f" -o "$w" 2>&1 >/dev/null) || status=$?
      case "$status:$first" in
        "1:langc: REFUSE_LOWER: step_"*) ;;
        *) echo "FAIL wasm $f: want exit 1 and REFUSE_LOWER on a step, got exit $status: $first"; fail=$((fail + 1)) ;;
      esac
      wasmrefused=$((wasmrefused + 1))
      continue ;;
  esac
  wasms=$((wasms + 1))
  if ! build/langc $mode build "$f" -o "$w" 2>"$tmp/w.err" || ! wasm-validate "$w" 2>>"$tmp/w.err"; then
    echo "FAIL wasm $f: $(head -n 1 "$tmp/w.err")"
    fail=$((fail + 1))
    continue
  fi
  # notraptool must accept each valid module of the loop (S9 u6,
  # Q-S9-40 (a)): exit 0 and no output.
  notrapwasms=$((notrapwasms + 1))
  status=0
  got=$(build/notraptool "$w" 2>&1) || status=$?
  [ "$status" -eq 0 ] && [ -z "$got" ] ||
    { echo "FAIL notrap wasm $f: want exit 0 and no output, got exit $status: $got"; fail=$((fail + 1)); }
  # The footprint section (S9 u4, Q-S9-25 to Q-S9-28 (a)): `langc footprint`
  # must exit 0 on the module, and its row lines (each line that is not a
  # family line `NAME: footprint ...`) must be the `langc ind` text of the
  # source in the mode of the build. A source with no family gives no output.
  # The notrap wasm row above checks each module with the section.
  status=0
  build/langc footprint "$w" >"$tmp/fp-out.txt" 2>"$tmp/w.err" || status=$?
  build/langc $mode ind "$f" >"$tmp/fp-ind.txt" 2>>"$tmp/w.err" || status="ind $?"
  [ -s "$tmp/fp-ind.txt" ] || [ ! -s "$tmp/fp-out.txt" ] || status="no ind rows"
  rg -v -F ': footprint ' "$tmp/fp-out.txt" >"$tmp/fp-rows.txt" || true
  if [ "$status" != 0 ] || ! cmp -s "$tmp/fp-rows.txt" "$tmp/fp-ind.txt"; then
    echo "FAIL footprint $f: want exit 0 and the rows of langc ind, got $status: $(head -n 1 "$tmp/w.err")"
    fail=$((fail + 1))
  elif [ -s "$tmp/fp-out.txt" ]; then
    fpmods=$((fpmods + 1))
  fi
  # The full text of `langc footprint` (S9 u4, the USER ruling of S9 s23).
  # The module of examples/ind-acct.lang has family lines and the only dep row
  # of the examples. Its text must be test/ir/ind-acct.footprint.txt.
  case "$f" in examples/ind-acct.lang)
    cmp -s "$tmp/fp-out.txt" test/ir/ind-acct.footprint.txt ||
      { echo "FAIL footprint $f: the text is not test/ir/ind-acct.footprint.txt"; fail=$((fail + 1)); } ;;
  esac
  if ! build/langc $mode ir "$f" >"$tmp/ir.txt" 2>"$tmp/w.err"; then
    echo "FAIL differential ir $f: $(head -n 1 "$tmp/w.err")"
    fail=$((fail + 1))
    continue
  fi
  # A module with a step entry (S9 u3, Q-S9-18 (a)): memory 0 must have its
  # expected number of pages (Q-S9-23 (a): 2 for test/ir/step-pages.lang, 1
  # for each other module), memory 0 must be the export `memory` (Q-S9-7 (a),
  # Q-S9-22 (a)), and each `step_<Family>` entry of the IR text must be a
  # function export with its name. The IR line of each step entry ends
  # with the part `N buffer words, R reads`, also for 0 words (Q-S9-29 (a),
  # Q-S9-38 (a)). A module with no
  # step entry must not export memory 0.
  wasm-objdump -x "$w" >"$tmp/w.dump" 2>/dev/null || true
  stepnames=$(awk '/^func step_.* buffer words, [0-9]+ reads$/ { print $2 }' "$tmp/ir.txt")
  if [ -n "$stepnames" ]; then
    stepexports=$((stepexports + 1))
    pages=1
    case "$f" in test/ir/step-pages.lang) pages=2 ;; esac
    rg -q -x -F " - memory[0] pages: initial=$pages max=$pages" "$tmp/w.dump" ||
      { echo "FAIL step export $f: memory 0 is not initial=$pages max=$pages"; fail=$((fail + 1)); }
    rg -q -x -F ' - memory[0] -> "memory"' "$tmp/w.dump" ||
      { echo "FAIL step export $f: memory 0 is not the export memory"; fail=$((fail + 1)); }
    for name in $stepnames; do
      rg -q -x " - func\[[0-9]+\] <$name> -> \"$name\"" "$tmp/w.dump" ||
        { echo "FAIL step export $f: $name is not a function export"; fail=$((fail + 1)); }
    done
  elif rg -q -F ' - memory[0] -> ' "$tmp/w.dump"; then
    echo "FAIL step export $f: a module with no step entry exports memory 0"
    fail=$((fail + 1))
  fi
  # A step case `@N NAME ARGS` (S9 u5, Q-S9-35 (a)) goes to test/run-wasm.mjs
  # as it is, and to `langc eval` without its `@N` word.
  awk -f test/grid.awk "$tmp/ir.txt" >"$tmp/cases.txt"
  : >"$tmp/want.txt"
  while read -r call; do
    status=0
    want=$(build/langc $mode eval "$f" ${call#@* } 2>/dev/null) || status=$?
    [ "$status" -eq 0 ] || want="eval-exit-$status"
    echo "$want" >>"$tmp/want.txt"
  done <"$tmp/cases.txt"
  if ! node test/run-wasm.mjs "$w" - <"$tmp/cases.txt" >"$tmp/got.txt" 2>"$tmp/w.err"; then
    echo "FAIL node $f: $(head -n 1 "$tmp/w.err")"
    fail=$((fail + 1))
    continue
  fi
  # nodetool (S10 u2, Q-S10-10 (a)) runs the same cases on the C engine of
  # node/. Its rows must be the rows of test/run-wasm.mjs, byte for byte.
  status=0
  build/nodetool "$w" - <"$tmp/cases.txt" >"$tmp/nodegot.txt" 2>"$tmp/n.err" || status=$?
  case "$status" in
    0) cmp -s "$tmp/got.txt" "$tmp/nodegot.txt" ||
         { echo "FAIL nodetool $f: the rows are not the rows of test/run-wasm.mjs"; fail=$((fail + 1)); } ;;
    *) echo "FAIL nodetool $f: exit $status: $(head -n 1 "$tmp/n.err")"; fail=$((fail + 1)) ;;
  esac
  nodemods=$((nodemods + 1))
  cases=$((cases + $(rg -c '.' "$tmp/cases.txt" || echo 0)))
  stepruns=$((stepruns + $(rg -c '^@' "$tmp/cases.txt" || echo 0)))
  paste -d '|' "$tmp/cases.txt" "$tmp/want.txt" "$tmp/got.txt" | awk -F '|' '$2 != $3' >"$tmp/bad.txt"
  bad=$(rg -c '.' "$tmp/bad.txt" || echo 0)
  mismatches=$((mismatches + bad))
  [ "$bad" -eq 0 ] || { echo "FAIL differential $f: $bad mismatches, first $(head -n 1 "$tmp/bad.txt")"; fail=$((fail + 1)); }
done
# The code of the module of test/ir/step.lang (S9 u3, Q-S9-20 (a)): the
# `wasm-objdump -d` text, with no offset column and no byte column, must be
# test/ir/step.wasm.txt. It shows the heap reset of the step entry and the
# byte offset of each buffer word.
wasm-objdump -d "$tmp/step.wasm" 2>/dev/null |
  awk 'p { if ($0 ~ /^[0-9a-f]+ func/) sub(/^[0-9a-f]+ /, ""); if ($0 ~ / [|] /) sub(/^.* [|] /, " "); print } /^Code Disassembly:/ { p = 1 }' >"$tmp/step.wasm.txt"
cmp -s "$tmp/step.wasm.txt" test/ir/step.wasm.txt || { echo "FAIL step.lang: the code text of the module is not test/ir/step.wasm.txt"; fail=$((fail + 1)); }
# One truncated copy of the step module (S10 u2, Q-S10-11 (a)): the engine
# of node/ must refuse it, and nodetool must give only the row
# `rejected malformed` and exit 1. Byte 128 is in the body of the code
# section.
cutstatus=0
head -c 128 "$tmp/step.wasm" >"$tmp/step-cut.wasm" 2>/dev/null || cutstatus=$?
status=0
malformed=$(build/nodetool "$tmp/step-cut.wasm" - </dev/null 2>/dev/null) || status=$?
[ "$cutstatus:$status:$malformed" = "0:1:rejected malformed" ] ||
  { echo "FAIL nodetool malformed step.wasm: want exit 1 and rejected malformed, got exit $status: $malformed"; fail=$((fail + 1)); }
nodemalformed=$((nodemalformed + 1))
# The step module with the size of its first section written as a LEB128
# of 6 bytes with the same value (S10 u2, Q-S10-12 (a)). A u32 LEB128 has 5
# bytes at most, so nodetool must give only the row `rejected malformed` and
# exit 1. Byte 9 is the size byte (12) of the type section.
lebstatus=0
{ head -c 9 "$tmp/step.wasm" && printf '\214\200\200\200\200\000' && tail -c +11 "$tmp/step.wasm"; } >"$tmp/step-leb6.wasm" 2>/dev/null || lebstatus=$?
status=0
malformed=$(build/nodetool "$tmp/step-leb6.wasm" - </dev/null 2>/dev/null) || status=$?
[ "$lebstatus:$status:$malformed" = "0:1:rejected malformed" ] ||
  { echo "FAIL nodetool malformed step.wasm (LEB128 of 6 bytes): want exit 1 and rejected malformed, got exit $status: $malformed"; fail=$((fail + 1)); }
nodemalformed=$((nodemalformed + 1))
# 2 rows at the end of the memory of the step module (S10 u2, Q-S10-13 (a)).
# The memory has 1 page, 65536 bytes. With `@8192`, nodetool puts the last
# word at byte 65528: want exit 0. With `@8193`, nodetool puts a word at byte
# 65536, out of the memory: want exit 1.
for edge in 8192:0 8193:1; do
  status=0
  printf '@%s step_Pay 0 0 0 0\n' "${edge%:*}" | build/nodetool "$tmp/step.wasm" - >/dev/null 2>/dev/null || status=$?
  [ "$status" = "${edge#*:}" ] ||
    { echo "FAIL nodetool step.wasm @${edge%:*}: want exit ${edge#*:}, got exit $status"; fail=$((fail + 1)); }
  nodeedge=$((nodeedge + 1))
done
# The pair row of test/ir/step.lang (S9 u5, Q-S9-37 (a)): 2 Pay steps on 4
# different accounts, so the ind-if of `Pay Pay` holds. Each order of the 2
# steps must give the same end state. The state has 4 words, [5, 0, 7, 9].
# The call `@4 step_Pay F T S[F] S[T]` of test/run-wasm.mjs gives `1 W0 W1`,
# then S[F] := W0 and S[T] := W1. Each order must give [5, 5, 9, 7].
pair_pay() {
  printf '@4 step_Pay %s %s %s %s\n' "$1" "$2" "$3" "$4" | node test/run-wasm.mjs "$tmp/step.wasm" - 2>/dev/null
}
pair_state() {
  pst0=5
  pst1=0
  pst2=7
  pst3=9
  for pstep in "$@"; do
    case "$pstep" in
      01) pres=$(pair_pay 0 1 "$pst0" "$pst1") || pres="exit $?" ;;
      *) pres=$(pair_pay 2 3 "$pst2" "$pst3") || pres="exit $?" ;;
    esac
    set -- $pres
    [ "${1:-}" = 1 ] || { echo "step $pstep gives $pres"; return 0; }
    case "$pstep" in
      01) pst0=${2:-} pst1=${3:-} ;;
      *) pst2=${2:-} pst3=${3:-} ;;
    esac
  done
  echo "$pst0 $pst1 $pst2 $pst3"
}
pairab=$(pair_state 01 23)
pairba=$(pair_state 23 01)
case "$pairab:$pairba" in
  "5 5 9 7:5 5 9 7") ;;
  *) echo "FAIL pair step.lang: the 2 orders give $pairab and $pairba, want 5 5 9 7 for each"; fail=$((fail + 1)) ;;
esac
# The dirty row (S9 u5, Q-S9-39 (a)). A langc step entry stores no write
# word when its flag is 0, so no langc module reaches the `0 dirty` compare
# of test/run-wasm.mjs. test/ir/step-dirty.wat has the step ABI of
# test/ir/step.lang (2 fields, 2 reads, 4 buffer words); it writes write
# word 0 (buffer word 2) and gives the flag 0. The host must print `0 dirty`.
if wat2wasm test/ir/step-dirty.wat -o "$tmp/step-dirty.wasm" 2>"$tmp/w.err"; then
  dirty=$(printf '@4 step_Pay 0 1 5 0\n' | node test/run-wasm.mjs "$tmp/step-dirty.wasm" - 2>/dev/null) || dirty="exit $?"
else
  dirty="wat2wasm: $(head -n 1 "$tmp/w.err")"
fi
[ "$dirty" = "0 dirty" ] || { echo "FAIL dirty step-dirty.wat: test/run-wasm.mjs gives $dirty, want 0 dirty"; fail=$((fail + 1)); }
echo "wasm: $wasms modules valid"
echo "notrap wasm modules: $notrapwasms checked"
echo "wasm refusals: $wasmrefused refused"
echo "step exports: $stepexports checked"
echo "footprint modules: $fpmods checked"
echo "differential: $cases cases, $mismatches mismatches"
echo "step runs: $stepruns checked"
echo "nodetool modules: $nodemods checked"
echo "nodetool malformed modules: $nodemalformed checked"
echo "nodetool page-edge rows: $nodeedge checked"
# SHA-256 (S10 u3, Q-S10-15 (a)): build/shatool checks node/sha256.c on the 4
# FIPS 180-4 vectors and 3 pad rows (55, 56 and 64 bytes of "a").
status=0
build/shatool >"$tmp/sha.txt" 2>"$tmp/err" || status=$?
if [ "$status" -ne 0 ]; then
  echo "FAIL sha256: exit $status: $(head -n 1 "$tmp/err")"
  fail=$((fail + 1))
else
  cat "$tmp/sha.txt"
fi
# BLS12-381 field (S10b u2, Q-S10b-1 (a), Q-S10b-11 (a)): build/blstool checks
# node/bls12381.c on rows K1 to K7 (the constants, the coordinates, G1 and G2).
status=0
build/blstool >"$tmp/bls.txt" 2>"$tmp/err" || status=$?
if [ "$status" -ne 0 ]; then
  echo "FAIL bls12381: exit $status: $(head -n 1 "$tmp/err")"
  fail=$((fail + 1))
else
  cat "$tmp/bls.txt"
fi
# The node (S10 u4b and u4d, Q-S10-17 (a), Q-S10-18 (a)): for each NAME,
# build/quotientd run gives one row for each step of test/node/NAME.steps: the
# txid, then `nothing` or `applied` and the words. build/quotientd ind gives the
# pairs of the steps. The rows and the stderr lines must be the lines of
# test/node/NAME-VERB.txt and test/node/NAME-VERB.err. NAME trace is the u4b
# trace. NAME bound is the u4d txid trace: the words after `|` are not in the txid.
# NAME reject is the edge trace: the node applies a word at its bound and rejects a bad word.
# NAME def is the def operand trace: the key pattern Cfg(b.rkey, lim) holds the def lim; the ind rows change when the numeral of lim changes (Q-S10-29 (a)).
for name in trace bound reject def poison; do
  noderows=0
  status=0
  build/langc --kit build "test/node/$name.lang" -o "$tmp/node-$name.wasm" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ]; then
    echo "FAIL node $name.lang: exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
  else
    for verb in run ind; do
      status=0
      build/quotientd "$verb" "$tmp/node-$name.wasm" "test/node/$name.steps" >"$tmp/node-$verb.txt" 2>"$tmp/node-$verb.err" || status=$?
      if [ "$status" -ne 0 ]; then
        echo "FAIL quotientd $verb $name.steps: exit $status: $(head -n 1 "$tmp/node-$verb.err")"
        fail=$((fail + 1))
      elif ! cmp -s "$tmp/node-$verb.txt" "test/node/$name-$verb.txt"; then
        echo "FAIL quotientd $verb $name.steps: the rows are not the rows of test/node/$name-$verb.txt"
        fail=$((fail + 1))
      elif ! cmp -s "$tmp/node-$verb.err" "test/node/$name-$verb.err"; then
        echo "FAIL quotientd $verb $name.steps: the stderr lines are not the lines of test/node/$name-$verb.err"
        fail=$((fail + 1))
      else
        noderows=$((noderows + 1))
      fi
    done
  fi
  echo "quotientd $name rows: $noderows checked"
done
# NAME two (S10 u4e, Q-S10-29 (a)): the module of test/node/bound.lang with a
# second quotient.footprint section (an empty section at the end). For each verb,
# build/quotientd on test/node/bound.steps must exit 1, write the 1 row
# `- rejected malformed` and write the 1 stderr line about the 2 sections.
tworows=0
if [ -f "$tmp/node-bound.wasm" ]; then
  cp "$tmp/node-bound.wasm" "$tmp/node-two.wasm"
  printf '\000\023\022quotient.footprint' >>"$tmp/node-two.wasm"
  for verb in run ind; do
    status=0
    build/quotientd "$verb" "$tmp/node-two.wasm" test/node/bound.steps >"$tmp/node-$verb.txt" 2>"$tmp/node-$verb.err" || status=$?
    if [ "$status" -ne 1 ]; then
      echo "FAIL quotientd $verb two: want exit 1, got exit $status"
      fail=$((fail + 1))
    elif [ "$(cat "$tmp/node-$verb.txt")" != "- rejected malformed" ]; then
      echo "FAIL quotientd $verb two: the row is not - rejected malformed"
      fail=$((fail + 1))
    elif [ "$(cat "$tmp/node-$verb.err")" != "quotientd: the module has 2 or more quotient.footprint sections" ]; then
      echo "FAIL quotientd $verb two: the stderr line is not the 2 sections line"
      fail=$((fail + 1))
    else
      tworows=$((tworows + 1))
    fi
  done
fi
echo "quotientd two rows: $tworows checked"
# NAME witness (S10 u7c, Q-S10-42 (a), Q-S10-46 (a)): the module of
# test/node/witness.lang exports witnessOk. build/quotientd run on
# test/node/witness.steps must exit 0 and write the rows and the stderr lines of
# test/node/witness-run.txt and test/node/witness-run.err: a good witness gives a
# row, a bad witness gives `- rejected badWitness` and a witness word count that
# is not 1 gives `- rejected malformed`.
# build/quotientd ind on the same trace (S10 u8a2, Q-S10-56 (a) to Q-S10-58 (a))
# must exit 0 and write the rows and the stderr lines of
# test/node/witness-ind.txt and test/node/witness-ind.err: ind calls witnessOk
# for each good line and makes no step call. A pair with a malformed line gives
# `- rejected malformed`. If no line of the pair is malformed, a bad witness
# gives `- rejected badWitness`. A bad witness gives no stderr line.
witnessrows=0
status=0
build/langc --kit build test/node/witness.lang -o "$tmp/node-witness.wasm" 2>"$tmp/err" || status=$?
if [ "$status" -ne 0 ]; then
  echo "FAIL node witness.lang: exit $status: $(head -n 1 "$tmp/err")"
  fail=$((fail + 1))
else
  status=0
  build/quotientd run "$tmp/node-witness.wasm" test/node/witness.steps >"$tmp/node-run.txt" 2>"$tmp/node-run.err" || status=$?
  if [ "$status" -ne 0 ]; then
    echo "FAIL quotientd run witness.steps: exit $status: $(head -n 1 "$tmp/node-run.err")"
    fail=$((fail + 1))
  elif ! cmp -s "$tmp/node-run.txt" test/node/witness-run.txt; then
    echo "FAIL quotientd run witness.steps: the rows are not the rows of test/node/witness-run.txt"
    fail=$((fail + 1))
  elif ! cmp -s "$tmp/node-run.err" test/node/witness-run.err; then
    echo "FAIL quotientd run witness.steps: the stderr lines are not the lines of test/node/witness-run.err"
    fail=$((fail + 1))
  else
    witnessrows=$((witnessrows + 1))
  fi
  status=0
  build/quotientd ind "$tmp/node-witness.wasm" test/node/witness.steps >"$tmp/node-ind.txt" 2>"$tmp/node-ind.err" || status=$?
  if [ "$status" -ne 0 ]; then
    echo "FAIL quotientd ind witness.steps: exit $status: $(head -n 1 "$tmp/node-ind.err")"
    fail=$((fail + 1))
  elif ! cmp -s "$tmp/node-ind.txt" test/node/witness-ind.txt; then
    echo "FAIL quotientd ind witness.steps: the rows are not the rows of test/node/witness-ind.txt"
    fail=$((fail + 1))
  elif ! cmp -s "$tmp/node-ind.err" test/node/witness-ind.err; then
    echo "FAIL quotientd ind witness.steps: the stderr lines are not the lines of test/node/witness-ind.err"
    fail=$((fail + 1))
  else
    witnessrows=$((witnessrows + 1))
  fi
fi
echo "quotientd witness rows: $witnessrows checked"
# The verb merge (S10 u5b, Q-S10-36 (a)): build/quotientd merge gives the rows of
# 2 pools of steps for the module of NAME bound. For test/node/bound-pool1.steps
# and bound-pool2.steps, in the 2 orders, the rows and the stderr lines must be
# the lines of test/node/bound-merge.txt and test/node/bound-merge.err.
mergerows=0
if [ -f "$tmp/node-bound.wasm" ]; then
  for order in 12 21; do
    poola=${order%?}
    poolb=${order#?}
    status=0
    build/quotientd merge "$tmp/node-bound.wasm" "test/node/bound-pool$poola.steps" "test/node/bound-pool$poolb.steps" >"$tmp/node-merge.txt" 2>"$tmp/node-merge.err" || status=$?
    if [ "$status" -ne 0 ]; then
      echo "FAIL quotientd merge pool$poola pool$poolb: exit $status: $(head -n 1 "$tmp/node-merge.err")"
      fail=$((fail + 1))
    elif ! cmp -s "$tmp/node-merge.txt" test/node/bound-merge.txt; then
      echo "FAIL quotientd merge pool$poola pool$poolb: the rows are not the rows of test/node/bound-merge.txt"
      fail=$((fail + 1))
    elif ! cmp -s "$tmp/node-merge.err" test/node/bound-merge.err; then
      echo "FAIL quotientd merge pool$poola pool$poolb: the stderr lines are not the lines of test/node/bound-merge.err"
      fail=$((fail + 1))
    else
      mergerows=$((mergerows + 1))
    fi
  done
fi
echo "quotientd merge rows: $mergerows checked"
# The bad pool (Q-S10-36 (a)): test/node/bound-pool3.steps has a bad line. With
# bound-pool1.steps, in the 2 orders, build/quotientd merge must exit 1, write no
# row and write 1 stderr line.
badpool=0
if [ -f "$tmp/node-bound.wasm" ]; then
  for order in 31 13; do
    poola=${order%?}
    poolb=${order#?}
    status=0
    build/quotientd merge "$tmp/node-bound.wasm" "test/node/bound-pool$poola.steps" "test/node/bound-pool$poolb.steps" >"$tmp/node-merge.txt" 2>"$tmp/node-merge.err" || status=$?
    if [ "$status" -ne 1 ]; then
      echo "FAIL quotientd merge pool$poola pool$poolb: want exit 1, got exit $status"
      fail=$((fail + 1))
    elif [ -s "$tmp/node-merge.txt" ]; then
      echo "FAIL quotientd merge pool$poola pool$poolb: want no row"
      fail=$((fail + 1))
    elif [ $(wc -l <"$tmp/node-merge.err") -ne 1 ]; then
      echo "FAIL quotientd merge pool$poola pool$poolb: want 1 stderr line"
      fail=$((fail + 1))
    else
      badpool=$((badpool + 1))
    fi
  done
fi
echo "quotientd bad pool rows: $badpool checked"
# The verb query (S10 u5c, Q-S10-37 (a), Q-S10-39 (a)): each line of
# test/node/NAME-query.txt has the words TRACE (a file in test/node), SPACE, the
# key words and ANSWER. build/quotientd query on the module of NAME and all the
# words but the last must exit 0 and write no stderr line. For each line, the
# words but the last and the answer of the node make a row. The rows must be the
# lines of test/node/NAME-query.txt. NAME trace holds the flag 0 case: a step
# with the run row `nothing` makes each answer `nothing`.
for name in bound trace poison; do
  queryrows=0
  if [ -f "$tmp/node-$name.wasm" ]; then
    : >"$tmp/node-query-rows.txt"
    while read -r queryline; do
      querywords=${queryline% *}
      status=0
      build/quotientd query "$tmp/node-$name.wasm" "test/node/${querywords%% *}" ${querywords#* } </dev/null >"$tmp/node-query.txt" 2>"$tmp/node-query.err" || status=$?
      if [ "$status" -ne 0 ]; then
        echo "FAIL quotientd query $queryline: exit $status: $(head -n 1 "$tmp/node-query.err")"
        fail=$((fail + 1))
      elif [ -s "$tmp/node-query.err" ]; then
        echo "FAIL quotientd query $queryline: a stderr line: $(head -n 1 "$tmp/node-query.err")"
        fail=$((fail + 1))
      else
        queryrows=$((queryrows + 1))
      fi
      printf '%s %s\n' "$querywords" "$(cat "$tmp/node-query.txt")" >>"$tmp/node-query-rows.txt"
    done <"test/node/$name-query.txt"
    if ! cmp -s "$tmp/node-query-rows.txt" "test/node/$name-query.txt"; then
      echo "FAIL quotientd query $name: the rows are not the rows of test/node/$name-query.txt"
      fail=$((fail + 1))
      queryrows=0
    fi
  fi
  echo "quotientd $name query rows: $queryrows checked"
done
# A bad KEY word (Q-S10-38 (a)): build/quotientd query must exit 1, write no row
# and write the 1 stderr line about the word.
badkey=0
if [ -f "$tmp/node-bound.wasm" ]; then
  status=0
  build/quotientd query "$tmp/node-bound.wasm" test/node/bound.steps Bal x3 >"$tmp/node-query.txt" 2>"$tmp/node-query.err" || status=$?
  if [ "$status" -ne 1 ]; then
    echo "FAIL quotientd query bad key: want exit 1, got exit $status"
    fail=$((fail + 1))
  elif [ -s "$tmp/node-query.txt" ]; then
    echo "FAIL quotientd query bad key: want no row"
    fail=$((fail + 1))
  elif [ "$(cat "$tmp/node-query.err")" != "quotientd: the key word x3 is not a word" ]; then
    echo "FAIL quotientd query bad key: the stderr line is not the key word line"
    fail=$((fail + 1))
  else
    badkey=1
  fi
fi
echo "quotientd bad key rows: $badkey checked"
# Q-S10-40 (a) (S10 s72): pool 1 and pool 4 each hold a line of the txid of
# step_BNat 3 77. The 2 lines have the same size, thus the byte order decides:
# the merge keeps the least line, step_BNat 3 77 | 4. The rows of the 2 orders
# must be the lines of test/node/bound-merge4.txt.
merge4rows=0
if [ -f "$tmp/node-bound.wasm" ]; then
  for order in 14 41; do
    poola=${order%?}
    poolb=${order#?}
    status=0
    build/quotientd merge "$tmp/node-bound.wasm" "test/node/bound-pool$poola.steps" "test/node/bound-pool$poolb.steps" >"$tmp/node-merge.txt" 2>"$tmp/node-merge.err" || status=$?
    if [ "$status" -ne 0 ]; then
      echo "FAIL quotientd merge pool$poola pool$poolb: exit $status: $(head -n 1 "$tmp/node-merge.err")"
      fail=$((fail + 1))
    elif ! cmp -s "$tmp/node-merge.txt" test/node/bound-merge4.txt; then
      echo "FAIL quotientd merge pool$poola pool$poolb: the rows are not the rows of test/node/bound-merge4.txt"
      fail=$((fail + 1))
    elif ! cmp -s "$tmp/node-merge.err" test/node/bound-merge.err; then
      echo "FAIL quotientd merge pool$poola pool$poolb: the stderr lines are not the lines of test/node/bound-merge.err"
      fail=$((fail + 1))
    else
      merge4rows=$((merge4rows + 1))
    fi
  done
fi
echo "quotientd merge pool 4 rows: $merge4rows checked"
# NAME sig (S10b u6, Q-S10b-2, 3, 5, 8, 9, 22, 23, 24 (a)): the module of
# test/node/sig.lang exports keyOk_Pay. build/quotientd run and ind on
# test/node/sig.steps must exit 0 and match test/node/sig-run.{txt,err} and
# test/node/sig-ind.{txt,err}. merge of valid signed pools (12, 21) matches
# test/node/sig-merge.{txt,err}; merge with a badSig or badKey pool (both
# orders) exits 0 with `- rejected badSig` or `- rejected badKey` and empty
# stderr. query matches test/node/sig-query.txt.
sigrows=0
sigqrows=0
status=0
build/langc --kit build test/node/sig.lang -o "$tmp/node-sig.wasm" 2>"$tmp/err" || status=$?
if [ "$status" -ne 0 ]; then
  echo "FAIL node sig.lang: exit $status: $(head -n 1 "$tmp/err")"
  fail=$((fail + 1))
else
  for verb in run ind; do
    status=0
    build/quotientd "$verb" "$tmp/node-sig.wasm" test/node/sig.steps >"$tmp/node-sig-$verb.txt" 2>"$tmp/node-sig-$verb.err" || status=$?
    if [ "$status" -ne 0 ]; then
      echo "FAIL quotientd $verb sig.steps: exit $status: $(head -n 1 "$tmp/node-sig-$verb.err")"
      fail=$((fail + 1))
    elif ! cmp -s "$tmp/node-sig-$verb.txt" "test/node/sig-$verb.txt"; then
      echo "FAIL quotientd $verb sig.steps: the rows are not the rows of test/node/sig-$verb.txt"
      fail=$((fail + 1))
    elif ! cmp -s "$tmp/node-sig-$verb.err" "test/node/sig-$verb.err"; then
      echo "FAIL quotientd $verb sig.steps: the stderr lines are not the lines of test/node/sig-$verb.err"
      fail=$((fail + 1))
    else
      sigrows=$((sigrows + 1))
    fi
  done
  for order in 12 21; do
    poola=${order%?}
    poolb=${order#?}
    status=0
    build/quotientd merge "$tmp/node-sig.wasm" "test/node/sig-pool$poola.steps" "test/node/sig-pool$poolb.steps" >"$tmp/node-sig-merge.txt" 2>"$tmp/node-sig-merge.err" || status=$?
    if [ "$status" -ne 0 ]; then
      echo "FAIL quotientd merge sig pool$poola pool$poolb: exit $status: $(head -n 1 "$tmp/node-sig-merge.err")"
      fail=$((fail + 1))
    elif ! cmp -s "$tmp/node-sig-merge.txt" test/node/sig-merge.txt; then
      echo "FAIL quotientd merge sig pool$poola pool$poolb: the rows are not the rows of test/node/sig-merge.txt"
      fail=$((fail + 1))
    elif ! cmp -s "$tmp/node-sig-merge.err" test/node/sig-merge.err; then
      echo "FAIL quotientd merge sig pool$poola pool$poolb: the stderr lines are not the lines of test/node/sig-merge.err"
      fail=$((fail + 1))
    else
      sigrows=$((sigrows + 1))
    fi
  done
  for pair in "sig-pool-badsig sig-pool1 badSig" "sig-pool1 sig-pool-badsig badSig" "sig-pool-badkey sig-pool1 badKey" "sig-pool1 sig-pool-badkey badKey" "sig-pool-badsig sig-pool-badkey badSig" "sig-pool-badkey sig-pool-badsig badSig"; do
    pa=${pair%% *}
    rest=${pair#* }
    pb=${rest%% *}
    want=${rest#* }
    status=0
    build/quotientd merge "$tmp/node-sig.wasm" "test/node/$pa.steps" "test/node/$pb.steps" >"$tmp/node-sig-merge.txt" 2>"$tmp/node-sig-merge.err" || status=$?
    if [ "$status" -ne 0 ]; then
      echo "FAIL quotientd merge $pa $pb: exit $status: $(head -n 1 "$tmp/node-sig-merge.err")"
      fail=$((fail + 1))
    elif [ "$(cat "$tmp/node-sig-merge.txt")" != "- rejected $want" ]; then
      echo "FAIL quotientd merge $pa $pb: want - rejected $want, got $(cat "$tmp/node-sig-merge.txt")"
      fail=$((fail + 1))
    elif [ -s "$tmp/node-sig-merge.err" ]; then
      echo "FAIL quotientd merge $pa $pb: want empty stderr"
      fail=$((fail + 1))
    else
      sigrows=$((sigrows + 1))
    fi
  done
  : >"$tmp/node-sig-query-rows.txt"
  while read -r queryline; do
    querywords=${queryline% *}
    status=0
    build/quotientd query "$tmp/node-sig.wasm" "test/node/${querywords%% *}" ${querywords#* } </dev/null >"$tmp/node-sig-query.txt" 2>"$tmp/node-sig-query.err" || status=$?
    if [ "$status" -ne 0 ]; then
      echo "FAIL quotientd query sig $queryline: exit $status: $(head -n 1 "$tmp/node-sig-query.err")"
      fail=$((fail + 1))
    elif [ -s "$tmp/node-sig-query.err" ]; then
      echo "FAIL quotientd query sig $queryline: a stderr line: $(head -n 1 "$tmp/node-sig-query.err")"
      fail=$((fail + 1))
    else
      sigqrows=$((sigqrows + 1))
    fi
    printf '%s %s
' "$querywords" "$(cat "$tmp/node-sig-query.txt")" >>"$tmp/node-sig-query-rows.txt"
  done <test/node/sig-query.txt
  if ! cmp -s "$tmp/node-sig-query-rows.txt" test/node/sig-query.txt; then
    echo "FAIL quotientd query sig: the rows are not the rows of test/node/sig-query.txt"
    fail=$((fail + 1))
    sigqrows=0
  fi
fi
echo "quotientd sig rows: $sigrows checked"
echo "quotientd sig query rows: $sigqrows checked"
# NAME demo (S10 u7d, Q-S10-4 (a), Q-S10-41 (a)): the demo rows E1 to E6 of
# examples/demo. langc --kit check of e1.lang, e2.lang, e3.lang, e4.lang and
# e6.lang must exit 0 and print ok. For each row `MODULE TRACE VERB`,
# build/quotientd VERB on examples/demo/TRACE.steps with the module of
# examples/demo/MODULE.lang must exit 0 and write the rows and the stderr lines of
# examples/demo/TRACE-VERB.txt and examples/demo/TRACE-VERB.err (E1: the 2 orders
# of the spends; E2: the double spend; E6: the witness forms). For E3 and E6,
# build/quotientd merge of the 2 pools, in the 2 orders, must write the lines of
# examples/demo/MODULE-merge.txt and examples/demo/MODULE-merge.err. Each line of
# examples/demo/expect.txt is `FILE CODE` (E5): langc --kit check must exit 1 and
# print `langc: CODE: ...` on stderr.
demorows=0
for m in e1 e2 e3 e4 e6; do
  status=0
  out=$(build/langc --kit check "examples/demo/$m.lang" 2>&1) || status=$?
  if [ "$status" -ne 0 ] || [ "$out" != "ok" ]; then
    echo "FAIL langc check demo $m.lang: want exit 0 and ok, got exit $status: $out"
    fail=$((fail + 1))
  else
    demorows=$((demorows + 1))
  fi
done
for m in e1 e2 e3 e6; do
  status=0
  build/langc --kit build "examples/demo/$m.lang" -o "$tmp/demo-$m.wasm" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ]; then
    echo "FAIL langc build demo $m.lang: exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
  fi
done
for row in "e1 e1 run" "e1 e1 ind" "e1 e1-swap run" "e1 e1-swap ind" "e2 e2 run" "e2 e2 ind" "e6 e6 run" "e6 e6 ind"; do
  m=${row%% *}
  rest=${row#* }
  trace=${rest%% *}
  verb=${rest#* }
  status=0
  build/quotientd "$verb" "$tmp/demo-$m.wasm" "examples/demo/$trace.steps" >"$tmp/demo.txt" 2>"$tmp/demo.err" || status=$?
  if [ "$status" -ne 0 ]; then
    echo "FAIL quotientd $verb demo $trace.steps: exit $status: $(head -n 1 "$tmp/demo.err")"
    fail=$((fail + 1))
  elif ! cmp -s "$tmp/demo.txt" "examples/demo/$trace-$verb.txt"; then
    echo "FAIL quotientd $verb demo $trace.steps: the rows are not the rows of examples/demo/$trace-$verb.txt"
    fail=$((fail + 1))
  elif ! cmp -s "$tmp/demo.err" "examples/demo/$trace-$verb.err"; then
    echo "FAIL quotientd $verb demo $trace.steps: the stderr lines are not the lines of examples/demo/$trace-$verb.err"
    fail=$((fail + 1))
  else
    demorows=$((demorows + 1))
  fi
done
for row in "e3 12" "e3 21" "e6 12" "e6 21"; do
  m=${row%% *}
  order=${row#* }
  poola=${order%?}
  poolb=${order#?}
  status=0
  build/quotientd merge "$tmp/demo-$m.wasm" "examples/demo/$m-pool$poola.steps" "examples/demo/$m-pool$poolb.steps" >"$tmp/demo.txt" 2>"$tmp/demo.err" || status=$?
  if [ "$status" -ne 0 ]; then
    echo "FAIL quotientd merge demo $m pool$poola pool$poolb: exit $status: $(head -n 1 "$tmp/demo.err")"
    fail=$((fail + 1))
  elif ! cmp -s "$tmp/demo.txt" "examples/demo/$m-merge.txt"; then
    echo "FAIL quotientd merge demo $m pool$poola pool$poolb: the rows are not the rows of examples/demo/$m-merge.txt"
    fail=$((fail + 1))
  elif ! cmp -s "$tmp/demo.err" "examples/demo/$m-merge.err"; then
    echo "FAIL quotientd merge demo $m pool$poola pool$poolb: the stderr lines are not the lines of examples/demo/$m-merge.err"
    fail=$((fail + 1))
  else
    demorows=$((demorows + 1))
  fi
done
while read -r file code; do
  status=0
  build/langc --kit check "examples/demo/$file" 2>"$tmp/err" >/dev/null || status=$?
  first=$(head -n 1 "$tmp/err")
  case "$status:$first" in
    "1:langc: $code: "*) demorows=$((demorows + 1)) ;;
    *) echo "FAIL demo $file: want exit 1 and $code, got exit $status: $first"; fail=$((fail + 1)) ;;
  esac
done <examples/demo/expect.txt
echo "quotientd demo rows: $demorows checked"
# The R0 boundary normalizes each nonzero Flag word to true.
got=$(node test/run-wasm.mjs "$tmp/natops.wasm" flagPick 2 4 9 2>&1) || got="exit $?: $got"
[ "$got" = 4 ] || { echo "FAIL wasm flagPick 2 4 9: want 4, got $got"; fail=$((fail + 1)); }

# The canonical printer (S12, rulings Q-S12-1 to Q-S12-4).
# Each checked example and demo formats into build/fmt without changing the
# source file. The formatted copy passes fmt --check, check and report.
rm -rf build/fmt
mkdir -p build/fmt/demo
fmtex=0
for prog in examples/*.lang examples/demo/e1.lang examples/demo/e2.lang examples/demo/e3.lang examples/demo/e4.lang examples/demo/e6.lang; do
  name=${prog#examples/}
  case "$prog" in
    examples/demo/*) fkit=--kit ;;
    *) fkit=$(kit examples/kit.txt "$name") ;;
  esac
  dst="build/fmt/$name"
  status=0
  build/langc $fkit fmt "$prog" >"$dst" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ] || [ -s "$tmp/err" ]; then
    echo "FAIL fmt $name: want exit 0 and empty stderr, got exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  status=0
  build/langc $fkit fmt "$dst" --check >"$tmp/out" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ] || [ -s "$tmp/out" ] || [ -s "$tmp/err" ]; then
    echo "FAIL fmt --check $name: want exit 0 and empty output, got exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  out=$(build/langc $fkit check "$dst" 2>&1) || true
  if [ "$out" != "ok" ]; then
    echo "FAIL fmt check $name: $out"
    fail=$((fail + 1))
    continue
  fi
  status=0
  build/langc $fkit report "$prog" >"$tmp/rep.orig" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ]; then
    echo "FAIL fmt report orig $name: want exit 0, got exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  status=0
  build/langc $fkit report "$dst" >"$tmp/rep.fmt" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ]; then
    echo "FAIL fmt report copy $name: want exit 0, got exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  awk '{sub(/^\{"version":1,"file":"[^"]*",/, "{\"version\":1,"); print}' "$tmp/rep.orig" >"$tmp/rep.orig.norm"
  awk '{sub(/^\{"version":1,"file":"[^"]*",/, "{\"version\":1,"); print}' "$tmp/rep.fmt" >"$tmp/rep.fmt.norm"
  if ! cmp -s "$tmp/rep.orig.norm" "$tmp/rep.fmt.norm"; then
    echo "FAIL fmt report match $name: formatted report differs from original"
    fail=$((fail + 1))
    continue
  fi
  fmtex=$((fmtex + 1))
done
echo "fmt examples: $fmtex checked"

# Rerun each eval expectation on the formatted copy.
fmtevals=0
while IFS= read -r line; do
  want=${line#* => }
  set -- ${line%% => *}
  file=$1
  name=$2
  shift 2
  status=0
  got=$(build/langc $(kit examples/kit.txt "$file.lang") eval "build/fmt/$file.lang" "$name" "$@" 2>"$tmp/err") || status=$?
  first=$(head -n 1 "$tmp/err")
  case "$status|$got|$first" in
    "0|$want|"*) fmtevals=$((fmtevals + 1)) ;;
    *) echo "FAIL fmt eval $file $name: want $want, got exit $status: $got $first"; fail=$((fail + 1)) ;;
  esac
done <test/eval/expect.txt
echo "fmt evals: $fmtevals checked"

# Canonical golden files: each input is non-canonical and formats to X.canon.
fmtgold=0
for prog in test/fmt/*.lang; do
  name=${prog#test/fmt/}
  canon="${prog%.lang}.canon"
  fkit=$(kit test/fmt/kit.txt "$name")
  if [ ! -f "$canon" ]; then
    echo "FAIL fmt golden $name: missing $canon"
    fail=$((fail + 1))
    continue
  fi
  status=0
  build/langc $fkit fmt "$prog" >"$tmp/out" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ] || [ -s "$tmp/err" ] || ! cmp -s "$tmp/out" "$canon"; then
    echo "FAIL fmt golden $name: want exit 0 and match $canon, got exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  status=0
  build/langc $fkit fmt "$canon" --check >"$tmp/out" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 0 ] || [ -s "$tmp/out" ] || [ -s "$tmp/err" ]; then
    echo "FAIL fmt golden canon --check $name: want exit 0 and empty output, got exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  status=0
  build/langc $fkit fmt "$prog" --check >"$tmp/out" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 1 ] || [ -s "$tmp/out" ] || [ -s "$tmp/err" ]; then
    echo "FAIL fmt golden input --check $name: want exit 1 and empty output, got exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  fmtgold=$((fmtgold + 1))
done
echo "fmt goldens: $fmtgold checked"

# Refused formatter inputs must exit 2 with empty stdout.
fmtref=0
while read -r flag file; do
  case "$flag" in
    -) fkit="" ;;
    --kit) fkit=--kit ;;
    *) echo "FAIL fmt refused bad flag $flag $file"; fail=$((fail + 1)); continue ;;
  esac
  status=0
  build/langc $fkit fmt "$file" >"$tmp/out" 2>"$tmp/err" || status=$?
  if [ "$status" -ne 2 ] || [ -s "$tmp/out" ]; then
    echo "FAIL fmt refused $flag $file: want exit 2 and empty stdout, got exit $status: $(head -n 1 "$tmp/err")"
    fail=$((fail + 1))
    continue
  fi
  fmtref=$((fmtref + 1))
done <test/fmt/refused.txt
status=0
build/langc fmt test/fmt/check.lang --bogus >"$tmp/out" 2>"$tmp/err" || status=$?
if [ "$status" -eq 2 ] && [ ! -s "$tmp/out" ]; then
  fmtref=$((fmtref + 1))
else
  echo "FAIL fmt bogus flag: want exit 2 and empty stdout, got exit $status: $(head -n 1 "$tmp/err")"
  fail=$((fail + 1))
fi
status=0
build/langc fmt "$tmp/missing-fmt.lang" >"$tmp/out" 2>"$tmp/err" || status=$?
if [ "$status" -eq 2 ] && [ ! -s "$tmp/out" ]; then
  fmtref=$((fmtref + 1))
else
  echo "FAIL fmt missing file: want exit 2 and empty stdout, got exit $status: $(head -n 1 "$tmp/err")"
  fail=$((fail + 1))
fi
echo "fmt refused: $fmtref checked"

# json rows: begin
# S13 u4 (Q-S13-4 (a), 34 rows). Each test/json/CODE.lang is a row:
# `langc check --json` writes test/json/CODE.json on stdout and nothing on
# stderr, and `langc check PROG --json` writes the same bytes. Accepted rows
# (ok, kit, ok-laws) exit 0 and are canonical under `langc fmt --check`. Every
# other row exits 1 with first code CODE and has test/json/STEM.fix:
# `fronttool fix` applies it, and `langc check --json` of the result exits 0
# or gives a first code other than CODE. All 27 REFUSE_* codes of
# src/front/check.c have a row (including REFUSE_LAW).
json_kit() {
  case $1 in
    kit | ok-laws | REFUSE_APPEND | REFUSE_HISTORY_WRITE | REFUSE_MAP | REFUSE_OVERFLOW | REFUSE_PARTIAL | REFUSE_STATE) echo --kit ;;
  esac
}
jrows=0
for f in test/json/*.lang; do
  stem=$(basename "$f" .lang)
  code=${stem%%.*}
  jkit=$(json_kit "$code")
  case $code in
    ok | kit | ok-laws) want=0 head='{"version":1,"ok":true,"diagnostics":[],' ;;
    *)
      want=1 head="{\"version\":1,\"ok\":false,\"diagnostics\":[{\"code\":\"$code\","
      [ -f "test/json/$stem.fix" ] || { echo "FAIL json $f: test/json/$stem.fix is missing"; fail=$((fail + 1)); }
      ;;
  esac
  status=0
  build/langc $jkit check --json "$f" >"$tmp/json.out" 2>"$tmp/json.err" || status=$?
  first=0
  case $(cat "$tmp/json.out") in
    "$head"*) first=1 ;;
  esac
  status2=0
  build/langc $jkit check "$f" --json >"$tmp/json.out2" 2>"$tmp/json.err2" || status2=$?
  fmtok=1
  if [ "$want" -eq 0 ]; then
    fstatus=0
    build/langc $jkit fmt "$f" --check >"$tmp/json.fout" 2>"$tmp/json.ferr" || fstatus=$?
    if [ "$fstatus" -ne 0 ] || [ -s "$tmp/json.fout" ] || [ -s "$tmp/json.ferr" ]; then
      fmtok=0
    fi
  fi
  if [ "$status" -eq "$want" ] && [ "$first" -eq 1 ] && [ ! -s "$tmp/json.err" ] && cmp -s "${f%.lang}.json" "$tmp/json.out"      && [ "$status2" -eq "$want" ] && [ ! -s "$tmp/json.err2" ] && cmp -s "$tmp/json.out" "$tmp/json.out2"      && [ "$fmtok" -eq 1 ]; then
    jrows=$((jrows + 1))
  else
    echo "FAIL json $f: want exit $want and ${f%.lang}.json, got exit $status/$status2 fmtok $fmtok: $(head -c 80 "$tmp/json.out")"
    fail=$((fail + 1))
  fi
done
jcodes=0
jwant=0
for code in $(rg -o --no-filename '"REFUSE_[A-Z_]+"' src/front/check.c | tr -d '"' | sort -u); do
  jwant=$((jwant + 1))
  if [ -f "test/json/$code.lang" ]; then
    jcodes=$((jcodes + 1))
  else
    echo "FAIL json: no row test/json/$code.lang for the check code $code"
    fail=$((fail + 1))
  fi
done
[ "$jwant" -gt 0 ] || { echo "FAIL json: no REFUSE_ code in src/front/check.c"; fail=$((fail + 1)); }
jfixes=0
for x in test/json/*.fix; do
  stem=$(basename "$x" .fix)
  code=${stem%%.*}
  jkit=$(json_kit "$code")
  if ! build/fronttool fix "test/json/$stem.lang" "$x" >"$tmp/fixed.lang" 2>"$tmp/json.err"; then
    echo "FAIL json fix $x: fronttool fix fails: $(head -n 1 "$tmp/json.err")"
    fail=$((fail + 1))
    continue
  fi
  status=0
  build/langc $jkit check --json "$tmp/fixed.lang" >"$tmp/json.out" 2>"$tmp/json.err" || status=$?
  same=0
  case $(cat "$tmp/json.out") in
    "{\"version\":1,\"ok\":false,\"diagnostics\":[{\"code\":\"$code\","*) same=1 ;;
  esac
  if [ "$status" -eq 0 ] || { [ "$status" -eq 1 ] && [ "$same" -eq 0 ]; }; then
    jfixes=$((jfixes + 1))
  else
    echo "FAIL json fix $x: the fixed file gives exit $status: $(head -c 80 "$tmp/json.out")"
    fail=$((fail + 1))
  fi
done
jio=0
json_expect_exit2() {
  label=$1
  wantcode=$2
  shift 2
  status=0
  "$@" >"$tmp/json.io.out" 2>"$tmp/json.io.err" || status=$?
  errline=$(head -n 1 "$tmp/json.io.err")
  codeok=1
  if [ -n "$wantcode" ]; then
    case "$errline" in
      *"$wantcode"*) codeok=1 ;;
      *) codeok=0 ;;
    esac
  fi
  if [ "$status" -eq 2 ] && [ ! -s "$tmp/json.io.out" ] && [ -s "$tmp/json.io.err" ] && [ "$codeok" -eq 1 ]; then
    jio=$((jio + 1))
  else
    echo "FAIL json usage/io $label: want exit 2 ($wantcode) and empty stdout, got exit $status: $errline"
    fail=$((fail + 1))
  fi
}
json_expect_exit2 "no-path" "USAGE" build/langc check --json
json_expect_exit2 "kit-no-path" "USAGE" build/langc --kit check --json
json_expect_exit2 "missing-front" "IO" build/langc check --json "$tmp/missing-json.lang"
json_expect_exit2 "missing-back" "IO" build/langc check "$tmp/missing-json.lang" --json
json_expect_exit2 "extra-arg" "USAGE" build/langc check --json test/json/ok.lang --bogus
json_expect_exit2 "dup-json" "USAGE" build/langc check --json --json test/json/ok.lang
json_expect_exit2 "fix-missing-src" "" build/fronttool fix "$tmp/missing-json.lang" test/json/LEX_CHAR.fix
json_expect_exit2 "fix-missing-edit" "" build/fronttool fix test/json/LEX_CHAR.lang "$tmp/missing-json.fix"
json_expect_exit2 "fronttool-usage" "" build/fronttool --bogus
# CHECK-JSON.md single json fence must match test/json/REFUSE_SIG.json.
jdstatus=0
awk '/^```json$/ { o++; f = 1; next } f && /^```$/ { c++; f = 0; next } f { print } END { if (o != 1 || c != 1) exit 2 }' docs/CHECK-JSON.md >"$tmp/json.doc" || jdstatus=$?
jdlines=$(awk 'END {print NR}' "$tmp/json.doc")
if [ "$jdstatus" -ne 0 ] || [ "$jdlines" -ne 1 ] || ! cmp -s "$tmp/json.doc" test/json/REFUSE_SIG.json; then
  echo "FAIL json doc golden: want 1 json fence line equal to test/json/REFUSE_SIG.json, got awk $jdstatus lines $jdlines"
  fail=$((fail + 1))
fi
echo "json rows: $jrows passed"
echo "json refusal codes: $jcodes of $jwant"
echo "json fixes: $jfixes passed"
echo "json usage/io: $jio passed"
# json rows: end

# mcp rows: begin
# S14 A4 (Q-S14-7 (a), port of permit-lang 279f3c2 test/gate.sh L686-784).
# Each test/mcp/NAME.in is a row: build/mcptool runs `langc mcp` (`langc --kit
# mcp` when NAME starts with kit-) with NAME.in on stdin. The stdout equals
# test/mcp/NAME.out byte for byte, the stderr is empty and the exit is 0.
# build/mcptool exits 1 on each of 3 bad inputs: a changed .out, a missing
# .out and no rows (its FAIL lines go to $tmp, not to the log). The rows call
# each of the 4 tools (check, fmt, report, circuit), including kit-circuit
# and kit-circuit-errors (S19 u5, Q-S19-8 (a)). A line of 1048577 bytes
# (MCP_LINE_MAX_BYTES of src/mcp.h, plus 1) gets the -32700 reply with id
# null, and the ping on the next line gets its reply. Each tool output equals
# the CLI stdout byte for byte (build/mcptool --circuit checks circuit).
status=0
build/mcptool test/mcp/*.in || status=$?
[ "$status" -eq 0 ] || { echo "FAIL mcp: build/mcptool exit $status"; fail=$((fail + 1)); }
mkdir -p "$tmp/neg"
cp test/mcp/lifecycle.in test/mcp/lifecycle.out "$tmp/neg/"
printf x >>"$tmp/neg/lifecycle.out"
neg=0
status=0
build/mcptool "$tmp/neg/lifecycle.in" >"$tmp/neg.out" 2>&1 || status=$?
if [ "$status" -eq 1 ]; then
  neg=$((neg + 1))
else
  echo "FAIL mcp negative changed .out: exit $status"
  fail=$((fail + 1))
fi
cp test/mcp/lifecycle.out "$tmp/neg/lifecycle.out"
cp test/mcp/lifecycle.in "$tmp/neg/kit-lifecycle.in"
status=0
build/mcptool "$tmp/neg/lifecycle.in" "$tmp/neg/kit-lifecycle.in" >"$tmp/neg.out" 2>&1 || status=$?
if [ "$status" -eq 1 ]; then
  neg=$((neg + 1))
else
  echo "FAIL mcp negative missing .out: exit $status"
  fail=$((fail + 1))
fi
status=0
build/mcptool >"$tmp/neg.out" 2>&1 || status=$?
if [ "$status" -eq 1 ]; then
  neg=$((neg + 1))
else
  echo "FAIL mcp negative no rows: exit $status"
  fail=$((fail + 1))
fi
echo "mcp negatives: $neg of 3"
tools=0
for t in check fmt report circuit; do
  if rg -qF -- "\"method\":\"tools/call\",\"params\":{\"name\":\"$t\"" test/mcp/*.in; then
    tools=$((tools + 1))
  else
    echo "FAIL mcp tools: no row of test/mcp calls $t"
    fail=$((fail + 1))
  fi
done
echo "mcp tools: $tools of 4"
mpre='{"jsonrpc":"2.0","id":8,"method":"ping","params":{"pad":"'
{
  printf '%s' "$mpre"
  head -c $((1048577 - ${#mpre} - 3)) /dev/zero | tr '\0' a
  printf '"}}\n{"jsonrpc":"2.0","id":9,"method":"ping"}\n'
} >"$tmp/long.in"
printf '%s\n' '{"jsonrpc":"2.0","id":null,"error":{"code":-32700,"message":"Parse error"}}' \
  '{"jsonrpc":"2.0","id":9,"result":{}}' >"$tmp/long.want"
mlong=0
mlen=$(($(head -n 1 "$tmp/long.in" | wc -c)))
status=0
build/langc mcp <"$tmp/long.in" >"$tmp/long.out" 2>"$tmp/long.err" || status=$?
if [ "$mlen" -eq 1048578 ] && [ "$status" -eq 0 ] && cmp -s "$tmp/long.want" "$tmp/long.out" && [ ! -s "$tmp/long.err" ]; then
  mlong=$((mlong + 1))
else
  echo "FAIL mcp long line: line of $mlen bytes, exit $status, or the reply is not $tmp/long.want"
  fail=$((fail + 1))
fi
echo "mcp long line: $mlong of 1"
build/mcptool --stdio || fail=$((fail + 1))
build/mcptool --circuit || fail=$((fail + 1))
mkdir -p "$tmp/mcpcli"
mcli=0
for t in check fmt report; do
  status=0
  case $t in
    check) build/langc check --json examples/agg.lang >"$tmp/mcpcli/$t.cli" 2>"$tmp/mcpcli/$t.cerr" || status=$? ;;
    fmt) build/langc fmt examples/agg.lang >"$tmp/mcpcli/$t.cli" 2>"$tmp/mcpcli/$t.cerr" || status=$? ;;
    report) build/langc report examples/agg.lang >"$tmp/mcpcli/$t.cli" 2>"$tmp/mcpcli/$t.cerr" || status=$? ;;
  esac
  mstatus=0
  printf '{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"%s","arguments":{"path":"examples/agg.lang"}}}\n' "$t" |
    build/langc mcp >"$tmp/mcpcli/$t.mcp" 2>"$tmp/mcpcli/$t.merr" || mstatus=$?
  od -An -tx1 -v "$tmp/mcpcli/$t.cli" | LC_ALL=C awk '
    BEGIN {
      printf "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\""
      for (i = 0; i < 16; i++) hex[substr("0123456789abcdef", i + 1, 1)] = i
    }
    {
      for (i = 1; i <= NF; i++) {
        b = hex[substr($i, 1, 1)] * 16 + hex[substr($i, 2, 1)]
        if (b == 34) printf "\\\""
        else if (b == 92) printf "\\\\"
        else if (b == 10) printf "\\n"
        else if (b == 9) printf "\\t"
        else if (b < 32) printf "\\u%04x", b
        else printf "%c", b
      }
    }
    END { printf "\"}],\"isError\":false}}\n" }
  ' >"$tmp/mcpcli/$t.want"
  if [ "$status" -eq 0 ] && [ "$mstatus" -eq 0 ] && [ ! -s "$tmp/mcpcli/$t.cerr" ] && [ ! -s "$tmp/mcpcli/$t.merr" ] && cmp -s "$tmp/mcpcli/$t.want" "$tmp/mcpcli/$t.mcp"; then
    mcli=$((mcli + 1))
  else
    echo "FAIL mcp cli equal $t: cli exit $status, mcp exit $mstatus, or MCP text is not the CLI stdout"
    fail=$((fail + 1))
  fi
done
echo "mcp cli equal: $mcli of 3"
status=0
build/langc mcp extra >"$tmp/mcp.uout" 2>"$tmp/mcp.uerr" || status=$?
if [ "$status" -ne 2 ] || [ -s "$tmp/mcp.uout" ] || ! rg -qF 'USAGE' "$tmp/mcp.uerr"; then
  echo "FAIL mcp usage: want exit 2 and USAGE on stderr, got $status"
  fail=$((fail + 1))
fi
status=0
build/langc --kit mcp extra >"$tmp/mcp.uout" 2>"$tmp/mcp.uerr" || status=$?
if [ "$status" -ne 2 ] || [ -s "$tmp/mcp.uout" ] || ! rg -qF 'USAGE' "$tmp/mcp.uerr"; then
  echo "FAIL mcp --kit usage: want exit 2 and USAGE on stderr, got $status"
  fail=$((fail + 1))
fi
# mcp rows: end
# skill rows: begin
# The skill rows (S15 u3, Q-S15-1 (a)). Each examples/skill/*.lang checks to ok,
# and `langc fmt PROG --check` accepts it with no output (the two commands
# have `--kit` when the file is a line of examples/skill/kit.txt).
# build/skilltool compares the program block of each example of
# skills/quotient-lang/SKILL.md with its file and runs each row: the output
# equals the text block and the exit code equals the sentence.
# The negative rows check a changed program byte, a missing text block,
# a wrong exit code and a misspelled command name.
checked=0
for prog in examples/skill/*.lang; do
  skit=$(kit examples/skill/kit.txt "${prog#examples/skill/}")
  out=$(build/langc $skit check "$prog" 2>&1) || true
  status=0
  build/langc $skit fmt "$prog" --check >"$tmp/skill.fmt" 2>&1 || status=$?
  if [ "$out" = "ok" ] && [ "$status" -eq 0 ] && [ ! -s "$tmp/skill.fmt" ]; then
    checked=$((checked + 1))
  else
    echo "FAIL skill check $prog: $out; fmt --check exit $status"
    fail=$((fail + 1))
  fi
done
echo "skill checks: $checked of 5"
status=0
build/skilltool || status=$?
[ "$status" -eq 0 ] || { echo "FAIL skill: build/skilltool exit $status"; fail=$((fail + 1)); }
# skill_negative FILE LINE: build/skilltool FILE 1 exits 1 and
# writes the line LINE.
skill_negative() {
  status=0
  build/skilltool "$1" 1 >"$tmp/skill.out" 2>&1 || status=$?
  if [ "$status" -eq 1 ] && rg -q -x -F -- "$2" "$tmp/skill.out"; then
    neg=$((neg + 1))
  else
    echo "FAIL skill negative $1: exit $status"
    fail=$((fail + 1))
  fi
}
neg=0
skill_negative test/skill/changed-quote.md "FAIL: skill: G1: the program block is not examples/skill/g1-transfer.lang"
skill_negative test/skill/no-text.md "FAIL: skill: G1: the row at line 53 has no command, text block or exit sentence"
skill_negative test/skill/bad-exit.md "FAIL: skill: G1: \`build/langc check examples/skill/g1-transfer.lang\` exits 0, the sentence gives '1.'"
awk '/^### G1$/ { active = 1 }
     /^### G2$/ { exit }
     active {
       if ($0 ~ /^`build\/langc eval .* overdrawn` gives:$/) sub("build/langc", "build/lagc")
       print
     }' \
  skills/quotient-lang/SKILL.md >"$tmp/skill-missed-command.md"
skill_negative "$tmp/skill-missed-command.md" "FAIL: skill: G1: expected 4 command rows, found 3"
echo "skill negatives: $neg of 4"
# skill rows: end
# token rows: begin
# The token rows (S16 u3, A6; Q-S16-1 (a), Q-S16-3 (a)). For each of the 15
# counted files, docs/TOKEN-BASELINE.md has 1 table row with the SHA-256 of
# the file now (`build/tokcount --check`). The lines between the markers of
# that file equal the `build/tokcount --estimate` output, byte for byte. The
# compare fails when the tool fails or when its output is empty.
build/tokcount --self-test || fail=$((fail + 1))
status=0
build/tokcount --check docs/TOKEN-BASELINE.md || status=$?
[ "$status" -eq 0 ] || { echo "FAIL tokens: build/tokcount --check exit $status"; fail=$((fail + 1)); }
status=0
build/tokcount --estimate >"$tmp/tokens-estimate.md" || status=$?
awk '/^<!-- tokcount end -->/ {p = 0} p; /^<!-- tokcount begin -->/ {p = 1}' docs/TOKEN-BASELINE.md >"$tmp/tokens-block.md"
if [ "$status" -eq 0 ] && [ -s "$tmp/tokens-estimate.md" ] && cmp -s "$tmp/tokens-block.md" "$tmp/tokens-estimate.md"; then
  echo "token estimate: passed"
else
  echo "FAIL tokens: the estimate block of docs/TOKEN-BASELINE.md is not the build/tokcount --estimate output"
  fail=$((fail + 1))
fi
# token rows: end
# circuit rows: begin
# The circuit rows (S17 u2, Q-S17-4 (a); C only). Each line of
# test/circuit/rows.txt is a row: a kind, a stem and the options of
# `langc --kit circuit`. Each test/circuit/STEM.lang is in 1 row and is
# canonical under `langc --kit fmt --check`. A golden row exits 0 with empty
# stderr and writes test/circuit/STEM.words on stdout, byte for byte. A refuse
# row exits 1 with 0 stdout bytes and writes test/circuit/STEM.err on stderr,
# byte for byte; that line has the code REFUSE_CIRCUIT. A usage row exits 2
# with 0 stdout bytes and its first stderr line has the code USAGE or IO.
cgold=0
cref=0
crows=0
while read -r kind stem copts; do
  crows=$((crows + 1))
  status=0
  build/langc --kit fmt "test/circuit/$stem.lang" --check >"$tmp/circuit.out" 2>"$tmp/circuit.err" || status=$?
  if [ "$status" -ne 0 ] || [ -s "$tmp/circuit.out" ] || [ -s "$tmp/circuit.err" ]; then
    echo "FAIL circuit fmt $stem: want exit 0 and empty output, got exit $status"
    fail=$((fail + 1))
  fi
  status=0
  # shellcheck disable=SC2086
  build/langc --kit circuit "test/circuit/$stem.lang" $copts >"$tmp/circuit.out" 2>"$tmp/circuit.err" || status=$?
  case "$kind" in
    golden)
      if [ "$status" -eq 0 ] && [ ! -s "$tmp/circuit.err" ] && cmp -s "$tmp/circuit.out" "test/circuit/$stem.words"; then
        cgold=$((cgold + 1))
      else
        echo "FAIL circuit golden $stem: want exit 0, empty stderr and test/circuit/$stem.words, got exit $status"
        fail=$((fail + 1))
      fi
      ;;
    refuse)
      if [ "$status" -eq 1 ] && [ ! -s "$tmp/circuit.out" ] && cmp -s "$tmp/circuit.err" "test/circuit/$stem.err" && rg -q '^langc: REFUSE_CIRCUIT: ' "test/circuit/$stem.err"; then
        cref=$((cref + 1))
      else
        echo "FAIL circuit refusal $stem: want exit 1, 0 stdout bytes and test/circuit/$stem.err, got exit $status"
        fail=$((fail + 1))
      fi
      ;;
    *)
      echo "FAIL circuit rows: test/circuit/rows.txt has the unknown kind $kind"
      fail=$((fail + 1))
      ;;
  esac
done <test/circuit/rows.txt
clang=$(find test/circuit -name '*.lang' | wc -l | tr -d ' ')
[ "$clang" -eq "$crows" ] || { echo "FAIL circuit rows: $clang .lang files, $crows rows"; fail=$((fail + 1)); }
echo "circuit goldens: $cgold checked"
echo "circuit refusals: $cref checked"
cuse=0
circuit_usage() {
  label=$1
  wantcode=$2
  shift 2
  status=0
  "$@" >"$tmp/circuit.out" 2>"$tmp/circuit.err" || status=$?
  case "$(head -n 1 "$tmp/circuit.err")" in
    "langc: $wantcode: "*) codeok=1 ;;
    *) codeok=0 ;;
  esac
  if [ "$status" -eq 2 ] && [ ! -s "$tmp/circuit.out" ] && [ "$codeok" -eq 1 ]; then
    cuse=$((cuse + 1))
  else
    echo "FAIL circuit usage $label: want exit 2, 0 stdout bytes and the code $wantcode, got exit $status"
    fail=$((fail + 1))
  fi
}
circuit_usage "bad-field" "USAGE" build/langc --kit circuit test/circuit/step-arith-e1.lang --field goldilocks
circuit_usage "entries-0" "USAGE" build/langc --kit circuit test/circuit/step-arith-e1.lang --entries 0
circuit_usage "entries-65" "USAGE" build/langc --kit circuit test/circuit/step-arith-e1.lang --entries 65
circuit_usage "unknown-flag" "USAGE" build/langc --kit circuit test/circuit/step-arith-e1.lang --bogus
circuit_usage "no-prog" "USAGE" build/langc --kit circuit
circuit_usage "missing-file" "IO" build/langc --kit circuit "$tmp/missing-circuit.lang"
circuit_usage "witness-no-arg" "USAGE" build/langc --kit circuit test/circuit/step-arith-e1.lang --witness
circuit_usage "missing-witness" "IO" build/langc --kit circuit test/circuit/step-arith-e1.lang --entries 1 --witness "$tmp/missing-circuit.wit"
# Compose usage rows (S17 u6c, Q-S17-36): --compose needs a def name and does
# not join --step, --witness or --entries.
circuit_usage "compose-no-arg" "USAGE" build/langc --kit circuit test/circuit/compose-valid.lang --compose
circuit_usage "compose-empty" "USAGE" build/langc --kit circuit test/circuit/compose-valid.lang --compose ""
circuit_usage "compose-step" "USAGE" build/langc --kit circuit test/circuit/compose-valid.lang --compose v12 --step Pay
circuit_usage "compose-witness" "USAGE" build/langc --kit circuit test/circuit/compose-valid.lang --compose v12 --witness "$tmp/compose-circuit.wit"
circuit_usage "compose-entries" "USAGE" build/langc --kit circuit test/circuit/compose-valid.lang --compose v12 --entries 4
echo "circuit usage: $cuse checked"
# circuit rows: end

# witness rows
# The witness rows (S17 u3c, Q-S17-12 (b); C only). Each line of
# test/circuit/witness-rows.txt is a row: a kind, a stem, a witness stem and
# the options of `langc --kit circuit`. Each test/circuit/WIT.wit is in 1 row.
# A golden row exits 0 with empty stderr and writes test/circuit/WIT.wwords on
# stdout, byte for byte. A prefix row exits 0 with empty stderr and its stdout
# starts with test/circuit/STEM.words without its newline plus a space. A
# refuse row exits 1 with 0 stdout bytes and writes test/circuit/WIT.werr on
# stderr, byte for byte; that line has the code REFUSE_WITNESS.
wgold=0
wpre=0
wref=0
wrows=0
while read -r kind stem wstem wopts; do
  wrows=$((wrows + 1))
  status=0
  # shellcheck disable=SC2086
  build/langc --kit circuit "test/circuit/$stem.lang" $wopts --witness "test/circuit/$wstem.wit" >"$tmp/wit.out" 2>"$tmp/wit.err" || status=$?
  case "$kind" in
    golden)
      if [ "$status" -eq 0 ] && [ ! -s "$tmp/wit.err" ] && cmp -s "$tmp/wit.out" "test/circuit/$wstem.wwords"; then
        wgold=$((wgold + 1))
      else
        echo "FAIL circuit witness golden $wstem: want exit 0, empty stderr and test/circuit/$wstem.wwords, got exit $status"
        fail=$((fail + 1))
      fi
      ;;
    prefix)
      tr '\n' ' ' <"test/circuit/$stem.words" >"$tmp/wit.pre"
      plen=$(wc -c <"$tmp/wit.pre" | tr -d ' ')
      head -c "$plen" "$tmp/wit.out" >"$tmp/wit.head"
      olen=$(wc -c <"$tmp/wit.out" | tr -d ' ')
      if [ "$status" -eq 0 ] && [ ! -s "$tmp/wit.err" ] && [ "$olen" -gt "$plen" ] && cmp -s "$tmp/wit.head" "$tmp/wit.pre"; then
        wpre=$((wpre + 1))
      else
        echo "FAIL circuit witness prefix $wstem: want exit 0, empty stderr and prefix test/circuit/$stem.words, got exit $status"
        fail=$((fail + 1))
      fi
      ;;
    refuse)
      if [ "$status" -eq 1 ] && [ ! -s "$tmp/wit.out" ] && cmp -s "$tmp/wit.err" "test/circuit/$wstem.werr" && rg -q '^langc: REFUSE_WITNESS: ' "test/circuit/$wstem.werr"; then
        wref=$((wref + 1))
      else
        echo "FAIL circuit witness refusal $wstem: want exit 1, 0 stdout bytes and test/circuit/$wstem.werr, got exit $status"
        fail=$((fail + 1))
      fi
      ;;
    *)
      echo "FAIL circuit witness rows: test/circuit/witness-rows.txt has the unknown kind $kind"
      fail=$((fail + 1))
      ;;
  esac
done <test/circuit/witness-rows.txt
cwit=$(rg --files -g '*.wit' test/circuit | wc -l | tr -d ' ')
[ "$cwit" -eq "$wrows" ] || { echo "FAIL circuit witness rows: $cwit .wit files, $wrows rows"; fail=$((fail + 1)); }
echo "circuit witness goldens: $wgold checked"
echo "circuit witness prefixes: $wpre checked"
echo "circuit witness refusals: $wref checked"
# witness rows: end

# halo2 rows
halo2_words() {
  if [ -f "test/halo2/$1.words" ]; then
    cp "test/halo2/$1.words" "$tmp/halo2.words"
  else
    # arith has no static stream: langc circuit writes its words; compose reads the compose-valid record.
    case "$1" in
      arith) build/langc --kit circuit test/circuit/step-arith-e1.lang --entries 1 --witness test/circuit/step-arith-e1.wit >"$tmp/halo2.words" 2>/dev/null || true ;;
      compose) cp test/circuit/compose-valid.words "$tmp/halo2.words" ;;
      *) : >"$tmp/halo2.words" ;;
    esac
  fi
}
halo2s=0
halo2_golden() {
  halo2_words "$1"
  status=0
  build/halo2print "$1" "$tmp/halo2/$1" <"$tmp/halo2.words" >"$tmp/halo2.out" 2>"$tmp/halo2.err" || status=$?
  halo2s=$((halo2s + 1))
  if [ "$status" -ne 0 ] || [ -s "$tmp/halo2.out" ] || [ -s "$tmp/halo2.err" ] ||
    ! cmp -s "$tmp/halo2/$1/Cargo.toml" "test/halo2/$1/Cargo.toml" ||
    ! cmp -s "$tmp/halo2/$1/src/lib.rs" "test/halo2/$1/src/lib.rs"; then
    echo "FAIL halo2 $1: exit $status or a different crate"
    fail=$((fail + 1))
  fi
}
halo2_refusals=0
halo2_refused() {
  halo2_words "$1"
  status=0
  build/halo2print "$1" "$tmp/halo2/$1" <"$tmp/halo2.words" >"$tmp/halo2.out" 2>"$tmp/halo2.err" || status=$?
  halo2_refusals=$((halo2_refusals + 1))
  if [ -e "$tmp/halo2/$1" ]; then
    written=written
  else
    written=
  fi
  case "$status|$(cat "$tmp/halo2.err")|$(wc -c <"$tmp/halo2.out" | tr -d ' ')|$written" in
    "1|halo2print: $2|0|") ;;
    *) echo "FAIL halo2 refusal $1: want exit 1 and $2, got exit $status"; fail=$((fail + 1)) ;;
  esac
}
mkdir -p "$tmp/halo2"
for name in tiny arith; do
  halo2_golden "$name"
done
echo "halo2: $halo2s checked"
halo2_refused field 'the field id is not 2'
halo2_refused inputs 'the input count is not the circuit input count'
halo2_refused weights 'the weight count is not the circuit weight count'
halo2_refused outputs 'the output count is not the circuit output count'
halo2_refused element 'an element is not below the field modulus'
halo2_refused extra 'a word follows the witness block'
halo2_refused short 'the block is short'
halo2_refused Bad 'the name is empty or has a character that is not a to z or 0 to 9'
halo2_refused compose 'the version is not 1'
: >"$tmp/halo2/file"
halo2_words tiny
status=0
build/halo2print file "$tmp/halo2/file" <"$tmp/halo2.words" >"$tmp/halo2.out" 2>"$tmp/halo2.err" || status=$?
halo2_refusals=$((halo2_refusals + 1))
case "$status|$(cat "$tmp/halo2.err")|$(wc -c <"$tmp/halo2.out" | tr -d ' ')" in
  "1|halo2print: the write to $tmp/halo2/file failed|0") ;;
  *) echo "FAIL halo2 refusal file: want exit 1 and the write failure, got exit $status"; fail=$((fail + 1)) ;;
esac
echo "halo2 refusals: $halo2_refusals checked"
# halo2 rows: end

# plonky3 rows
plonky3_words() {
  if [ -f "test/plonky3/$1.words" ]; then
    cp "test/plonky3/$1.words" "$tmp/plonky3.words"
  else
    # babybear has no static stream: langc circuit writes its words; compose reads the compose-valid record.
    case "$1" in
      babybear) build/langc --kit circuit test/circuit/step-babybear-e2.lang --field babybear --entries 2 --witness test/circuit/step-babybear-e2.wit >"$tmp/plonky3.words" 2>/dev/null || true ;;
      compose) cp test/circuit/compose-valid.words "$tmp/plonky3.words" ;;
      *) : >"$tmp/plonky3.words" ;;
    esac
  fi
}
plonky3s=0
plonky3_golden() {
  plonky3_words "$1"
  status=0
  build/plonky3print "$1" "$tmp/plonky3/$1" <"$tmp/plonky3.words" >"$tmp/plonky3.out" 2>"$tmp/plonky3.err" || status=$?
  plonky3s=$((plonky3s + 1))
  if [ "$status" -ne 0 ] || [ -s "$tmp/plonky3.out" ] || [ -s "$tmp/plonky3.err" ] ||
    ! cmp -s "$tmp/plonky3/$1/Cargo.toml" "test/plonky3/$1/Cargo.toml" ||
    ! cmp -s "$tmp/plonky3/$1/src/lib.rs" "test/plonky3/$1/src/lib.rs"; then
    echo "FAIL plonky3 $1: exit $status or a different crate"
    fail=$((fail + 1))
  fi
}
plonky3_refusals=0
plonky3_refused() {
  plonky3_words "$1"
  status=0
  build/plonky3print "$1" "$tmp/plonky3/$1" <"$tmp/plonky3.words" >"$tmp/plonky3.out" 2>"$tmp/plonky3.err" || status=$?
  plonky3_refusals=$((plonky3_refusals + 1))
  if [ -e "$tmp/plonky3/$1" ]; then
    written=written
  else
    written=
  fi
  case "$status|$(cat "$tmp/plonky3.err")|$(wc -c <"$tmp/plonky3.out" | tr -d ' ')|$written" in
    "1|plonky3print: $2|0|") ;;
    *) echo "FAIL plonky3 refusal $1: want exit 1 and $2, got exit $status"; fail=$((fail + 1)) ;;
  esac
}
mkdir -p "$tmp/plonky3"
for name in tiny babybear; do
  plonky3_golden "$name"
done
echo "plonky3: $plonky3s checked"
plonky3_refused field 'the field id is not 1'
plonky3_refused inputs 'the input count is not the circuit input count'
plonky3_refused weights 'the weight count is not the circuit weight count'
plonky3_refused outputs 'the output count is not the circuit output count'
plonky3_refused element 'an element is not below the field modulus'
plonky3_refused extra 'a word follows the witness block'
plonky3_refused short 'the block is short'
plonky3_refused Bad 'the name is empty or has a character that is not a to z or 0 to 9'
plonky3_refused compose 'the version is not 1'
: >"$tmp/plonky3/file"
plonky3_words tiny
status=0
build/plonky3print file "$tmp/plonky3/file" <"$tmp/plonky3.words" >"$tmp/plonky3.out" 2>"$tmp/plonky3.err" || status=$?
plonky3_refusals=$((plonky3_refusals + 1))
case "$status|$(cat "$tmp/plonky3.err")|$(wc -c <"$tmp/plonky3.out" | tr -d ' ')" in
  "1|plonky3print: the write to $tmp/plonky3/file failed|0") ;;
  *) echo "FAIL plonky3 refusal file: want exit 1 and the write failure, got exit $status"; fail=$((fail + 1)) ;;
esac
echo "plonky3 refusals: $plonky3_refusals checked"
# plonky3 rows: end

# llzk rows
llzk_words() {
  case "$1" in
    babybear) cp test/circuit/step-babybear-e2.words "$tmp/llzk.words" ;;
    arith) cp test/circuit/step-arith-e1.words "$tmp/llzk.words" ;;
    if) cp test/circuit/step-if-e2.words "$tmp/llzk.words" ;;
    default) cp test/circuit/step-default.words "$tmp/llzk.words" ;;
    compose) cp test/circuit/compose-valid.words "$tmp/llzk.words" ;;
    *) cp "test/llzk/$1.words" "$tmp/llzk.words" ;;
  esac
}
llzks=0
llzk_golden() {
  llzk_words "$1"
  status=0
  build/llzkprint <"$tmp/llzk.words" >"$tmp/llzk.mlir" 2>"$tmp/llzk.err" || status=$?
  llzks=$((llzks + 1))
  if [ "$status" -ne 0 ] || [ -s "$tmp/llzk.err" ] || ! cmp -s "$tmp/llzk.mlir" "test/llzk/$1.mlir"; then
    echo "FAIL llzk $1: exit $status or a different module"
    fail=$((fail + 1))
  fi
}
llzk_steps=0
llzk_step() {
  llzk_words "$1"
  status=0
  build/llzkprint <"$tmp/llzk.words" >"$tmp/llzk.mlir" 2>"$tmp/llzk.err" || status=$?
  llzk_steps=$((llzk_steps + 1))
  lines=$(wc -l <"$tmp/llzk.mlir" | tr -d ' ')
  if [ "$status" -ne 0 ] || [ -s "$tmp/llzk.err" ] || [ "$lines" -ne "$2" ]; then
    echo "FAIL llzk step $1: want exit 0 and $2 lines, got exit $status and $lines lines"
    fail=$((fail + 1))
  fi
}
llzk_refusals=0
llzk_refused() {
  llzk_words "$1"
  status=0
  build/llzkprint <"$tmp/llzk.words" >"$tmp/llzk.mlir" 2>"$tmp/llzk.err" || status=$?
  llzk_refusals=$((llzk_refusals + 1))
  case "$status|$(cat "$tmp/llzk.err")|$(wc -c <"$tmp/llzk.mlir" | tr -d ' ')" in
    "1|llzkprint: $2|0") ;;
    *) echo "FAIL llzk refusal $1: want exit 1 and $2, got exit $status"; fail=$((fail + 1)) ;;
  esac
}
for name in empty tiny tinybb decimal babybear; do
  llzk_golden "$name"
done
echo "llzk: $llzks checked"
llzk_step arith 6107
llzk_step if 13684
llzk_step default 24951
echo "llzk steps: $llzk_steps checked"
llzk_refused word 'a word is not a decimal number below 2^32'
llzk_refused short 'the block is short'
llzk_refused version 'the version is not 1'
llzk_refused field 'the field id is not 1 or 2'
llzk_refused size 'the element size does not agree with the field id'
llzk_refused tag 'the tag is not known'
llzk_refused r 'a const is not below the field modulus'
llzk_refused rbb 'a const is not below the field modulus'
llzk_refused forward 'a value number is not defined yet'
llzk_refused outadd 'an out value is an operand of an op that is not eq'
llzk_refused outnum 'an output number is not below the output count'
llzk_refused twice 'an output is written twice'
llzk_refused refuse 'the refuse code is not known'
llzk_refused count 'the block has extra words'
llzk_refused unwritten 'an output is not written'
llzk_refused compose 'the version is not 1'
llzk_words empty
status=0
build/llzkprint <"$tmp/llzk.words" 2>"$tmp/llzk.err" >&- || status=$?
llzk_refusals=$((llzk_refusals + 1))
case "$status|$(cat "$tmp/llzk.err")" in
  "1|llzkprint: the write to stdout failed") ;;
  *) echo "FAIL llzk refusal stdout: want exit 1 and the write failure, got exit $status"; fail=$((fail + 1)) ;;
esac
echo "llzk refusals: $llzk_refusals checked"
# llzk rows: end

# halo2-check recipe rows
# The halo2-check recipe of the Makefile runs here with stubs for langc,
# halo2print and cargo test. A Rust toolchain is not necessary. The cargo
# stub refuses a lock that is not test/halo2/Cargo.lock and a command that
# has no --offline --locked.
h2r="$tmp/h2r"
h2r_root=$PWD
mkdir -p "$h2r/build" "$h2r/bin" "$h2r/test/halo2"
cp test/halo2/tiny.words test/halo2/Cargo.lock "$h2r/test/halo2/"
cat >"$h2r/build/langc" <<'EOF'
#!/bin/sh
echo '1 1 1 0 0 0 0'
exit "${H2R_LANGC_STATUS:-0}"
EOF
cat >"$h2r/build/halo2print" <<'EOF'
#!/bin/sh
[ "$1" != "${H2R_PRINT_FAIL:-}" ] || exit 1
mkdir -p "$2/src"
: >"$2/Cargo.toml"
printf 'fn rejects_mutated_output\nfn rejects_mutated_weight\n' >"$2/src/lib.rs"
EOF
cat >"$h2r/bin/cargo-test" <<'EOF'
#!/bin/sh
cmp -s build/halo2/Cargo.lock test/halo2/Cargo.lock || exit 2
case " $* " in
  *" --offline --locked "*) ;;
  *) exit 2 ;;
esac
case " $* " in
  *" -p quotient-halo2-${H2R_TEST_FAIL:-} "*) exit 1 ;;
  *" -p quotient-halo2-"*) ;;
  *) exit 2 ;;
esac
EOF
chmod +x "$h2r/build/langc" "$h2r/build/halo2print" "$h2r/bin/cargo-test"
h2rec=0
# h2r_case WANT LINES SETTING: WANT is pass or fail, LINES starts the output.
h2r_case() {
  status=0
  (cd "$h2r" && rm -rf build/halo2 && env MAKEFLAGS= "$3" make -s -f "$h2r_root/Makefile" -o build/langc -o build/halo2print CARGO_TEST="$h2r/bin/cargo-test" halo2-check) >"$tmp/h2r.out" 2>&1 || status=$?
  h2rec=$((h2rec + 1))
  if [ "$status" -eq 0 ]; then h2r_got=pass; else h2r_got=fail; fi
  case "$h2r_got|$(cat "$tmp/h2r.out")" in
    "$1|$2"*) ;;
    *) echo "FAIL halo2-check recipe $3: want $1 and $2, got exit $status"; fail=$((fail + 1)) ;;
  esac
}
h2r_case pass 'halo2-check: 4 accepted, 8 rejected' H2R_LANGC_STATUS=0
h2r_case fail 'FAIL halo2-check arith: langc circuit fails' H2R_LANGC_STATUS=1
h2r_case fail 'FAIL halo2-check if: halo2print refuses the words' H2R_PRINT_FAIL=if
h2r_case fail 'FAIL halo2-check if: cargo test fails
halo2-check: 3 accepted, 6 rejected' H2R_TEST_FAIL=if
echo "halo2-check recipe: $h2rec checked"
# halo2-check recipe rows: end

# plonky3-check recipe rows
# The plonky3-check recipe of the Makefile runs here with stubs for langc,
# plonky3print and cargo test. A Rust toolchain is not necessary. The cargo
# stub refuses a lock that is not test/plonky3/Cargo.lock and a command that
# has no --offline --locked.
p3r="$tmp/p3r"
p3r_root=$PWD
mkdir -p "$p3r/build" "$p3r/bin" "$p3r/test/plonky3"
cp test/plonky3/tiny.words test/plonky3/Cargo.lock "$p3r/test/plonky3/"
cat >"$p3r/build/langc" <<'EOF'
#!/bin/sh
echo '1 1 1 0 0 0 0'
exit "${P3R_LANGC_STATUS:-0}"
EOF
cat >"$p3r/build/plonky3print" <<'EOF'
#!/bin/sh
[ "$1" != "${P3R_PRINT_FAIL:-}" ] || exit 1
mkdir -p "$2/src"
: >"$2/Cargo.toml"
printf 'fn rejects_mutated_output\nfn rejects_mutated_weight\n' >"$2/src/lib.rs"
EOF
cat >"$p3r/bin/cargo-test" <<'EOF'
#!/bin/sh
cmp -s build/plonky3/Cargo.lock test/plonky3/Cargo.lock || exit 2
case " $* " in
  *" --offline --locked "*) ;;
  *) exit 2 ;;
esac
case " $* " in
  *" -p quotient-plonky3-${P3R_TEST_FAIL:-} "*) exit 1 ;;
  *" -p quotient-plonky3-"*) ;;
  *) exit 2 ;;
esac
EOF
chmod +x "$p3r/build/langc" "$p3r/build/plonky3print" "$p3r/bin/cargo-test"
p3rec=0
# p3r_case WANT LINES SETTING: WANT is pass or fail, LINES starts the output.
p3r_case() {
  status=0
  (cd "$p3r" && rm -rf build/plonky3 && env MAKEFLAGS= "$3" make -s -f "$p3r_root/Makefile" -o build/langc -o build/plonky3print CARGO_TEST="$p3r/bin/cargo-test" plonky3-check) >"$tmp/p3r.out" 2>&1 || status=$?
  p3rec=$((p3rec + 1))
  if [ "$status" -eq 0 ]; then p3r_got=pass; else p3r_got=fail; fi
  case "$p3r_got|$(cat "$tmp/p3r.out")" in
    "$1|$2"*) ;;
    *) echo "FAIL plonky3-check recipe $3: want $1 and $2, got exit $status"; fail=$((fail + 1)) ;;
  esac
}
p3r_case pass 'plonky3-check: 2 accepted, 4 rejected' P3R_LANGC_STATUS=0
p3r_case fail 'FAIL plonky3-check babybear: langc circuit fails' P3R_LANGC_STATUS=1
p3r_case fail 'FAIL plonky3-check babybear: plonky3print refuses the words' P3R_PRINT_FAIL=babybear
p3r_case fail 'FAIL plonky3-check babybear: cargo test fails
plonky3-check: 1 accepted, 2 rejected' P3R_TEST_FAIL=babybear
echo "plonky3-check recipe: $p3rec checked"
# plonky3-check recipe rows: end

status=0
build/langc 2>/dev/null || status=$?
[ "$status" -eq 2 ] || { echo "FAIL usage: want exit 2, got $status"; fail=$((fail + 1)); }
status=0
build/langc --kit 2>/dev/null || status=$?
[ "$status" -eq 2 ] || { echo "FAIL usage --kit: want exit 2, got $status"; fail=$((fail + 1)); }
status=0
build/langc check "$tmp/missing.lang" 2>/dev/null || status=$?
[ "$status" -eq 2 ] || { echo "FAIL missing file: want exit 2, got $status"; fail=$((fail + 1)); }
rm -rf "$tmp"

# design/DESIGN.md is verbatim and can hold a dash (as leaf-lang and permit-lang).
if rg -n -g '!design/DESIGN.md' '\x{2013}|\x{2014}' . >/dev/null; then
  echo "FAIL: an em-dash or en-dash is in the kit"
  fail=$((fail + 1))
fi
echo "gate: $fail failures"
[ "$fail" -eq 0 ]
