#!/bin/sh
# Regression checks for the staged compiler review.
set -eu
tmp=$(mktemp -d "${TMPDIR:-/tmp}/lang-review.XXXXXX")
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

cat >"$tmp/capture.lang" <<'EOF'
def keep : Nat -> Nat -> Nat := fun x y => x
def value : Unit -> Nat -> Nat -> Nat := fun u y => keep y
EOF
normal=$(build/langc --kit eval "$tmp/capture.lang" value)
printf 'def value : Unit -> Nat -> Nat -> Nat := %s\ndef answer : Nat := value unit 4 9\n' "$normal" >"$tmp/roundtrip.lang"
test "$(build/langc --kit eval "$tmp/roundtrip.lang" answer)" = 4

# Reducing a closure can expose a constructor with the binder's old name.
cat >"$tmp/constructor.lang" <<'EOF'
def constant : Unit -> Flag := fun u => flagYes
def value : Unit -> Flag := fun flagYes => constant flagYes
EOF
normal=$(build/langc --kit eval "$tmp/constructor.lang" value)
printf 'def value : Unit -> Flag := %s\ndef answer : Nat := flagIf (value unit) 1 2\n' "$normal" >"$tmp/roundtrip.lang"
test "$(build/langc --kit eval "$tmp/roundtrip.lang" answer)" = 1

# A generated eta binder must also print as a source identifier.
printf 'def value : Unit -> Nat -> Nat -> Option Nat := fun u => natAdd\n' >"$tmp/eta.lang"
normal=$(build/langc --kit eval "$tmp/eta.lang" value)
printf 'def value : Unit -> Nat -> Nat -> Option Nat := %s\ndef answer : Option Nat := value unit 4 9\n' "$normal" >"$tmp/roundtrip.lang"
test "$(build/langc --kit eval "$tmp/roundtrip.lang" answer)" = 13

# More than 64 live binders used to read past the printer's name table.
awk 'BEGIN {
  printf "def value : "; for (i = 0; i < 70; i++) printf "Unit -> ";
  printf "Unit := fun "; for (i = 0; i < 70; i++) printf "u%d ", i;
  print "=> u69"
}' >"$tmp/binders.lang"
awk 'BEGIN {
  for (i = 0; i < 70; i++) printf "fun u%d => ", i;
  print "u69"
}' >"$tmp/want"
build/langc --kit eval "$tmp/binders.lang" value >"$tmp/got"
cmp "$tmp/want" "$tmp/got"

# bind preserves a Sum error and can change the success type.
cat >"$tmp/sum.lang" <<'EOF'
def input : Sum Nat Nat := inl 7
def output : Sum Nat Flag := bind input (fun x => inr flagYes)
def right : Sum Nat Nat := inr 7
def mapped : Sum Nat Flag := bind right (fun x => inr flagYes)
EOF
test "$(build/langc --kit eval "$tmp/sum.lang" output)" = 'inl 7'
test "$(build/langc --kit eval "$tmp/sum.lang" mapped)" = 'inr flagYes'
# A truncated normal form must not be reported as successful evaluation.
printf 'def value : List Nat := fold (fun xs => cons 0 xs) nil 10000\n' >"$tmp/large.lang"
status=0
build/langc --kit eval "$tmp/large.lang" value >"$tmp/got" 2>"$tmp/err" || status=$?
test "$status" = 1
test ! -s "$tmp/got"
case "$(cat "$tmp/err")" in
  'langc: EVAL_PRINT:'*) ;;
  *) exit 1 ;;
esac
# The sample domain is gone (S2, R21): its names are free for a program.
printf 'def red : Nat := 1\ndef Color : Nat := 2\ndef lineTotal : Option Nat := natAdd red Color\n' >"$tmp/free.lang"
test "$(build/langc --kit eval "$tmp/free.lang" lineTotal)" = 3

# Exercise the token output recipes without Python, Rust or the network.
# `make baseline` and `make tokens` must give the same 2 producer recipes.
# A producer that prints the right bytes and then fails must be refused.
token_root="$tmp/tokens"
mkdir -p "$token_root/build/tokens" "$token_root/bin" \
  "$token_root/test/baseline/rust/target/debug"
for target in baseline tokens; do
  make -n "$target" 'TOKEN_PROGRAMS=g2-utxo g3-mempool' \
    'TOKEN_EVALS=g2-utxo:moved g2-utxo:spent g3-mempool:hasMint g3-mempool:hasSpend' >"$tmp/token-make"
  awk '/^[[:blank:]]*echo "token outputs:/ { active = 0 }
       /^[[:blank:]]*for row in / { active = 1 }
       active { print }
       END { print ":" }' "$tmp/token-make" >"$tmp/token-recipes-$target"
  test "$(awk '/^[[:blank:]]*for / { n++ } END { print n + 0 }' "$tmp/token-recipes-$target")" -eq 2
done
cmp "$tmp/token-recipes-baseline" "$tmp/token-recipes-tokens"
cat >"$token_root/bin/producer" <<'EOF'
#!/bin/sh
case "$0:$2" in
  */python3:-c) printf 'test/baseline/rust/target/debug/%s\n' "$4"; exit 0 ;;
esac
printf 'some 1\n'
case "$0" in
  */langc)
    case "$*" in *moved) exit "${TOKEN_LANGC_EXIT:-0}" ;; esac
    ;;
  */python3)
    printf 'some 1\n'
    case "$*" in *g2-utxo.py) exit "${TOKEN_PYTHON_EXIT:-0}" ;; esac
    ;;
  */g2) printf 'some 1\n'; exit "${TOKEN_RUST_EXIT:-0}" ;;
  */g3) printf 'some 1\n' ;;
esac
EOF
chmod +x "$token_root/bin/producer"
cp "$token_root/bin/producer" "$token_root/build/langc"
cp "$token_root/bin/producer" "$token_root/bin/python3"
cp "$token_root/bin/producer" "$token_root/test/baseline/rust/target/debug/g2"
cp "$token_root/bin/producer" "$token_root/test/baseline/rust/target/debug/g3"
run_token_recipes() {
  rm -f "$token_root/build/tokens/"*
  : >"$token_root/build/tokens/cargo.jsonl"
  (cd "$token_root" && PATH="$token_root/bin:$PATH" token_dir=build/tokens sh -e) <"$tmp/token-recipes-baseline"
}
TOKEN_LANGC_EXIT=0 TOKEN_PYTHON_EXIT=0 TOKEN_RUST_EXIT=0
export TOKEN_LANGC_EXIT TOKEN_PYTHON_EXIT TOKEN_RUST_EXIT
run_token_recipes
for producer in langc python rust; do
  TOKEN_LANGC_EXIT=0 TOKEN_PYTHON_EXIT=0 TOKEN_RUST_EXIT=0
  case "$producer" in
    langc) TOKEN_LANGC_EXIT=7 ;;
    python) TOKEN_PYTHON_EXIT=7 ;;
    rust) TOKEN_RUST_EXIT=7 ;;
  esac
  if run_token_recipes >"$tmp/token-got" 2>"$tmp/token-err"; then
    echo "FAIL tokens: accepted failed $producer producer"
    exit 1
  fi
done
echo 'review regressions: passed'
