# Builds the quotient-lang kernel (permit-lang 18deea2: the intent-lang kernel at 67445ae) on the
# tcc-wasm host with TinyCC. See README.md. src/front/lower.c, src/wasm.c and
# src/ir.h are in the build (quotient-lang S1). node/ is the node engine of
# build/nodetool (S10 u2). node/sha256.c is the SHA-256 of the node;
# build/shatool checks it (S10 u3).
# node/quotientd.c is the batch node: build/quotientd (S10 u4).
# node/bls12381.c is the BLS12-381 field code; build/blstool checks it (S10b u2).
# src/mcp.c is the MCP stdio server of langc mcp; build/mcptool runs its rows (S14 u2).
# test/skilltool.c is the test of skills/quotient-lang/SKILL.md; build/skilltool runs it (S15 u3).
# test/tokcount.c is the token tool of docs/TOKEN-BASELINE.md; build/tokcount runs it (S16 u3).
TCC ?= tcc
CC ?= cc
CFLAGS = -std=c99 -Wall -Werror -Isrc
CLANG_FLAGS = -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only -Isrc
FRONT = src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/lower.c src/front/json.c src/front/fmt.c
TARGET = src/wasm.c
SRC = src/main.c $(FRONT) $(TARGET) src/circuit.c src/fr.c src/jsonin.c src/jsonout.c src/mcp.c
FRONT_TOOL = test/fronttool.c $(filter-out src/front/lower.c,$(FRONT)) build/domain.c
PATH_TOOL = test/pathtool.c $(filter-out src/front/lower.c,$(FRONT)) build/domain.c
FMT_TOOL = test/fmttool.c src/front/base.c src/front/lexer.c src/front/parser.c src/front/fmt.c
NOTRAP_TOOL = test/notraptool.c
MCP_TOOL = test/mcptool.c
SKILL_TOOL = test/skilltool.c
TOK_TOOL = test/tokcount.c node/sha256.c src/jsonin.c src/front/base.c
FR_TOOL = test/frtool.c src/fr.c
NODE = node/engine.c node/wasmread.c
NODE_TOOL = test/nodetool.c $(NODE)
WASMREAD_TOOL = test/wasmreadtool.c $(NODE)
SHA_TOOL = test/shatool.c node/sha256.c
BLS_TOOL = test/blstool.c node/bls12381.c node/sha256.c
QUOTIENTD = node/quotientd.c $(NODE) node/sha256.c node/bls12381.c
NODE_HEADERS = $(wildcard node/*.h)
HEADERS = $(wildcard src/*.h src/front/*.h)

.PHONY: build check check-clang clean baseline tokens halo2-check plonky3-check

build: build/langc build/fronttool build/pathtool build/notraptool build/reporttool build/fmttool build/nodetool build/shatool build/blstool build/quotientd build/mcptool build/skilltool build/tokcount build/halo2print build/halo2-reader build/plonky3print build/plonky3-reader build/llzkprint build/frtool

build/domain.c: domain/domain.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c domain/domain.lang build/domain.c

build/langc: $(SRC) $(HEADERS) build/domain.c
	$(TCC) $(CFLAGS) -o build/langc $(SRC) build/domain.c

build/fronttool: $(FRONT_TOOL) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/fronttool $(FRONT_TOOL)

build/pathtool: $(PATH_TOOL) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/pathtool $(PATH_TOOL)

build/notraptool: $(NOTRAP_TOOL) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/notraptool $(NOTRAP_TOOL)

build/nodetool: $(NODE_TOOL) $(HEADERS) $(NODE_HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -Inode -o build/nodetool $(NODE_TOOL)

build/shatool: $(SHA_TOOL) $(NODE_HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -Inode -o build/shatool $(SHA_TOOL)
build/blstool: $(BLS_TOOL) $(NODE_HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -Inode -o build/blstool $(BLS_TOOL)
build/quotientd: $(QUOTIENTD) $(NODE_HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -Inode -o build/quotientd $(QUOTIENTD)

build/wasmreadtool: $(WASMREAD_TOOL) $(HEADERS) $(NODE_HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -Inode -o build/wasmreadtool $(WASMREAD_TOOL)

build/reporttool: test/reporttool.c $(SRC) $(HEADERS) build/domain.c
	$(TCC) $(CFLAGS) -o build/reporttool test/reporttool.c $(filter-out src/main.c,$(SRC)) build/domain.c

build/fmttool: $(FMT_TOOL) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/fmttool $(FMT_TOOL)

build/mcptool: $(MCP_TOOL)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/mcptool $(MCP_TOOL)

build/skilltool: $(SKILL_TOOL)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/skilltool $(SKILL_TOOL)

build/tokcount: $(TOK_TOOL) node/sha256.h src/jsonin.h src/front/base.h
	mkdir -p build
	$(TCC) $(CFLAGS) -Inode -o build/tokcount $(TOK_TOOL)

build/halo2print: src/halo2.c
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/halo2print src/halo2.c

build/halo2-reader: test/halo2-reader.c src/halo2.c
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/halo2-reader test/halo2-reader.c

build/plonky3print: src/plonky3.c
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/plonky3print src/plonky3.c

build/plonky3-reader: test/plonky3-reader.c src/plonky3.c
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/plonky3-reader test/plonky3-reader.c

build/llzkprint: src/llzk.c
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/llzkprint src/llzk.c

build/frtool: $(FR_TOOL) src/fr.h
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/frtool $(FR_TOOL)

check-clang: build/domain.c
	$(CC) $(CLANG_FLAGS) $(SRC) build/domain.c
	$(CC) $(CLANG_FLAGS) $(FRONT_TOOL)
	$(CC) $(CLANG_FLAGS) $(PATH_TOOL)
	$(CC) $(CLANG_FLAGS) $(NOTRAP_TOOL)
	$(CC) $(CLANG_FLAGS) -Inode $(NODE_TOOL)
	$(CC) $(CLANG_FLAGS) -Inode $(SHA_TOOL)
	$(CC) $(CLANG_FLAGS) -Inode $(BLS_TOOL)
	$(CC) $(CLANG_FLAGS) -Inode $(QUOTIENTD)
	$(CC) $(CLANG_FLAGS) -Inode $(WASMREAD_TOOL)
	$(CC) $(CLANG_FLAGS) test/reporttool.c
	$(CC) $(CLANG_FLAGS) $(FMT_TOOL)
	$(CC) $(CLANG_FLAGS) $(MCP_TOOL)
	$(CC) $(CLANG_FLAGS) $(SKILL_TOOL)
	$(CC) $(CLANG_FLAGS) -Inode $(TOK_TOOL)
	$(CC) $(CLANG_FLAGS) src/halo2.c
	$(CC) $(CLANG_FLAGS) test/halo2-reader.c
	$(CC) $(CLANG_FLAGS) src/plonky3.c
	$(CC) $(CLANG_FLAGS) test/plonky3-reader.c
	$(CC) $(CLANG_FLAGS) src/llzk.c
	$(CC) $(CLANG_FLAGS) $(FR_TOOL)

check: build/langc build/fronttool build/pathtool build/notraptool build/reporttool build/fmttool build/nodetool build/shatool build/blstool build/quotientd build/mcptool build/wasmreadtool build/skilltool build/tokcount build/halo2print build/halo2-reader build/plonky3print build/plonky3-reader build/llzkprint build/frtool check-clang
	build/wasmreadtool
	build/halo2-reader
	build/plonky3-reader
	build/frtool
	sh test/gate.sh
	sh test/review.sh
	build/fronttool
	build/pathtool
	build/reporttool
	build/fmttool

# S17 u3d (Q-S17-19 (a)): the Halo2 Rust row. halo2print writes one crate for
# each BN254 witness stream into build/halo2. tiny uses the static stream
# test/halo2/tiny.words; `langc circuit --witness` writes the streams of
# arith, if and default. cargo tests each crate with the lock
# test/halo2/Cargo.lock: the MockProver must accept the witness and reject
# each mutated witness. `check` does not run this row, because it needs a
# Rust toolchain and halo2_proofs v0.3.0 in the cargo cache (--offline).
# test/gate.sh checks this recipe with stubs (`# halo2-check recipe rows`).
CARGO_TEST ?= cargo test

halo2-check: build/langc build/halo2print
	@set -e; mkdir -p build/halo2; ok=0; no=0; fail=0; \
	crates='tiny arith if default'; \
	for n in $$crates; do \
	  case "$$n" in \
	    arith) stem=step-arith-e1; entries='--entries 1' ;; \
	    if) stem=step-if-e2; entries='--entries 2' ;; \
	    default) stem=step-default; entries= ;; \
	    *) stem=; entries= ;; \
	  esac; \
	  if [ -n "$$stem" ]; then \
	    build/langc --kit circuit "test/circuit/$$stem.lang" $$entries --witness "test/circuit/$$stem.wit" >"build/halo2/$$n.words" || \
	      { echo "FAIL halo2-check $$n: langc circuit fails"; exit 1; }; \
	  else cp "test/halo2/$$n.words" "build/halo2/$$n.words"; fi; \
	  build/halo2print "$$n" "build/halo2/$$n" <"build/halo2/$$n.words" || \
	    { echo "FAIL halo2-check $$n: halo2print refuses the words"; exit 1; }; \
	done; \
	{ printf '[workspace]\nresolver = "2"\nmembers = ['; sep=; \
	  for n in $$crates; do printf '%s"%s"' "$$sep" "$$n"; sep=', '; done; \
	  printf ']\n'; } >build/halo2/Cargo.toml; \
	cp test/halo2/Cargo.lock build/halo2/Cargo.lock; \
	for n in $$crates; do \
	  if $(CARGO_TEST) --offline --locked -j 2 --manifest-path build/halo2/Cargo.toml \
	    --target-dir build/halo2/target -p "quotient-halo2-$$n"; then \
	    ok=$$((ok + 1)); \
	    no=$$((no + $$(awk '/fn rejects_/ { k++ } END { print k + 0 }' "build/halo2/$$n/src/lib.rs"))); \
	  else echo "FAIL halo2-check $$n: cargo test fails"; fail=$$((fail + 1)); fi; \
	done; \
	echo "halo2-check: $$ok accepted, $$no rejected"; \
	[ "$$fail" -eq 0 ] && [ "$$ok" -eq 4 ] && [ "$$no" -eq 8 ]

# The Plonky3 Rust row. plonky3print writes one crate for each BabyBear
# witness stream into build/plonky3. tiny uses the static stream
# test/plonky3/tiny.words; `langc circuit --witness` writes the stream of
# babybear. cargo tests each crate with the lock test/plonky3/Cargo.lock: the
# uni-stark prover must prove and verify the witness trace, and its
# check_constraints must reject each mutated trace. `check` does not run this
# row, because it needs a Rust toolchain and the Plonky3 crates of rev
# 5fcf8d7c in the cargo cache (--offline). No --release: check_constraints
# runs only with debug_assertions. test/gate.sh checks this recipe with stubs
# (`# plonky3-check recipe rows`).
plonky3-check: build/langc build/plonky3print
	@set -e; mkdir -p build/plonky3; ok=0; no=0; fail=0; \
	crates='tiny babybear'; \
	for n in $$crates; do \
	  case "$$n" in \
	    babybear) stem=step-babybear-e2; opts='--field babybear --entries 2' ;; \
	    *) stem=; opts= ;; \
	  esac; \
	  if [ -n "$$stem" ]; then \
	    build/langc --kit circuit "test/circuit/$$stem.lang" $$opts --witness "test/circuit/$$stem.wit" >"build/plonky3/$$n.words" || \
	      { echo "FAIL plonky3-check $$n: langc circuit fails"; exit 1; }; \
	  else cp "test/plonky3/$$n.words" "build/plonky3/$$n.words"; fi; \
	  build/plonky3print "$$n" "build/plonky3/$$n" <"build/plonky3/$$n.words" || \
	    { echo "FAIL plonky3-check $$n: plonky3print refuses the words"; exit 1; }; \
	done; \
	{ printf '[workspace]\nresolver = "2"\nmembers = ['; sep=; \
	  for n in $$crates; do printf '%s"%s"' "$$sep" "$$n"; sep=', '; done; \
	  printf ']\n'; } >build/plonky3/Cargo.toml; \
	cp test/plonky3/Cargo.lock build/plonky3/Cargo.lock; \
	for n in $$crates; do \
	  if $(CARGO_TEST) --offline --locked -j 2 --manifest-path build/plonky3/Cargo.toml \
	    --target-dir build/plonky3/target -p "quotient-plonky3-$$n"; then \
	    ok=$$((ok + 1)); \
	    no=$$((no + $$(awk '/fn rejects_/ { k++ } END { print k + 0 }' "build/plonky3/$$n/src/lib.rs"))); \
	  else echo "FAIL plonky3-check $$n: cargo test fails"; fail=$$((fail + 1)); fi; \
	done; \
	echo "plonky3-check: $$ok accepted, $$no rejected"; \
	[ "$$fail" -eq 0 ] && [ "$$ok" -eq 2 ] && [ "$$no" -eq 4 ]

# S16 (A6): the baseline programs and the counts of docs/TOKEN-BASELINE.md.
# `make baseline` (Q-S16-4 (a)) needs no key and no network: it builds the
# Rust crate, runs the 15 `langc eval` rows and the 10 programs, and compares
# each output with the eval output of its G. G1 and G4 run in guest mode;
# G2, G3 and G5 run in kit mode (Q-S16-2 (a)). `make tokens` (Q-S16-1 (a))
# starts with `make baseline`, then calls the Anthropic API: run it outside
# the sandbox with ANTHROPIC_API_KEY set. The 2 targets are not in check;
# test/gate.sh runs the offline `build/tokcount --check` and compares the
# estimate block of the report with the `build/tokcount --estimate` output
# (Q-S16-3 (a)). A `make tokens` run that replaces the estimate block must
# also remove that compare.
TOKEN_API = https://api.anthropic.com/v1
TOKEN_CURL = printf 'x-api-key: %s\n' "$$ANTHROPIC_API_KEY" | curl -sS --fail-with-body -H @- -H 'anthropic-version: 2023-06-01'
TOKEN_PROGRAMS = g1-transfer g2-utxo g3-mempool g4-quorum g5-rollup
TOKEN_GUEST = g1-transfer g4-quorum
TOKEN_EVALS = g1-transfer:paidOnce g1-transfer:paidTwice g1-transfer:overdrawn \
  g2-utxo:moved g2-utxo:spent g2-utxo:spentTwice \
  g3-mempool:hasMint g3-mempool:hasSpend g3-mempool:hasOther \
  g4-quorum:aggSigs g4-quorum:quorumBoth g4-quorum:quorumOne \
  g5-rollup:rootStart g5-rollup:rootEnd g5-rollup:sameRoot
TOKEN_FILES = $(foreach g,$(TOKEN_PROGRAMS),examples/skill/$(g).lang test/baseline/$(g).py test/baseline/rust/src/bin/$(firstword $(subst -, ,$(g))).rs)
RUST_BUILD ?= cargo build --locked --offline -j 2
# Use the executable path from this build, including custom Cargo targets and profiles.
TOKEN_RUST_BIN = python3 -I -c 'import json, sys; messages = map(json.loads, sys.stdin); print(next(m["executable"] for m in messages if m.get("reason") == "compiler-artifact" and m["target"]["name"] == sys.argv[1] and m.get("executable")))'

define TOKEN_API_RUN
{ date -u +%Y-%m-%dT%H:%M:%SZ; python3 --version; rustc --version; cargo --version; } > "$$token_dir/versions.txt"; \
$(TOKEN_CURL) "$(TOKEN_API)/models?limit=1000" -o "$$token_dir/models.json"; \
build/tokcount --model "$$token_dir/models.json" > "$$token_dir/model.txt"; \
model=$$(cut -d ' ' -f 1 "$$token_dir/model.txt"); \
for f in frame $(TOKEN_FILES); do \
  n=$${f##*/}; src=$$f; if [ "$$f" = frame ]; then src=; fi; \
  build/tokcount --request "$$model" $$src > "$$token_dir/$$n.req.json"; \
  $(TOKEN_CURL) -H 'content-type: application/json' --data-binary "@$$token_dir/$$n.req.json" "$(TOKEN_API)/messages/count_tokens" -o "$$token_dir/$$n.json"; \
done; \
build/tokcount --table "$$token_dir" > "$$token_dir/table.md"; \
cat "$$token_dir/model.txt" "$$token_dir/versions.txt" "$$token_dir/table.md";
endef

tokens: build/tokcount
baseline tokens: build/langc
	@set -e; \
	$(if $(filter tokens,$@),test -n "$$ANTHROPIC_API_KEY" || { echo 'FAIL tokens: ANTHROPIC_API_KEY is not set'; exit 1; };) \
	mkdir -p build/tokens; \
	token_dir=$$(mktemp -d build/tokens/run.XXXXXX); \
	printf 'token artifacts: %s\n' "$$token_dir"; \
	(cd test/baseline/rust && $(RUST_BUILD) --message-format=json) > "$$token_dir/cargo.jsonl"; \
	for row in $(TOKEN_EVALS); do g=$${row%%:*}; kit=--kit; case " $(TOKEN_GUEST) " in *" $$g "*) kit= ;; esac; build/langc $$kit eval examples/skill/$$g.lang $${row#*:} >> "$$token_dir/$$g.want" || exit 1; done; \
	for g in $(TOKEN_PROGRAMS); do \
	  python3 -I test/baseline/$$g.py > "$$token_dir/$$g.py.out" && cmp -s "$$token_dir/$$g.want" "$$token_dir/$$g.py.out" || { echo "FAIL baseline: test/baseline/$$g.py failed or its output is not the langc eval output"; exit 1; }; \
	  bin=$${g%%-*}; exe=$$($(TOKEN_RUST_BIN) "$$bin" < "$$token_dir/cargo.jsonl") && "$$exe" > "$$token_dir/$$g.rs.out" && cmp -s "$$token_dir/$$g.want" "$$token_dir/$$g.rs.out" || { echo "FAIL baseline: the Rust bin $$bin failed or its output is not the langc eval output"; exit 1; }; \
	done; \
	echo "token outputs: $$((2 * $(words $(TOKEN_PROGRAMS)))) of 10"; \
	$(if $(filter tokens,$@),$(TOKEN_API_RUN),:)

clean:
	rm -rf build
