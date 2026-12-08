# Builds the quotient-lang kernel (permit-lang 18deea2: the intent-lang kernel at 67445ae) on the
# tcc-wasm host with TinyCC. See README.md. src/front/lower.c, src/wasm.c and
# src/ir.h are in the build (quotient-lang S1). node/ is the node engine of
# build/nodetool (S10 u2). node/sha256.c is the SHA-256 of the node;
# build/shatool checks it (S10 u3).
# node/quotientd.c is the batch node: build/quotientd (S10 u4).
# node/bls12381.c is the BLS12-381 field code; build/blstool checks it (S10b u2).
# src/mcp.c is the MCP stdio server of langc mcp; build/mcptool runs its rows (S14 u2).
# test/skilltool.c is the test of skills/quotient-lang/SKILL.md; build/skilltool runs it (S15 u3).
TCC ?= tcc
CC ?= cc
CFLAGS = -std=c99 -Wall -Werror -Isrc
CLANG_FLAGS = -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only -Isrc
FRONT = src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/lower.c src/front/json.c src/front/fmt.c
TARGET = src/wasm.c
SRC = src/main.c $(FRONT) $(TARGET) src/jsonin.c src/jsonout.c src/mcp.c
FRONT_TOOL = test/fronttool.c $(filter-out src/front/lower.c,$(FRONT)) build/domain.c
PATH_TOOL = test/pathtool.c $(filter-out src/front/lower.c,$(FRONT)) build/domain.c
FMT_TOOL = test/fmttool.c src/front/base.c src/front/lexer.c src/front/parser.c src/front/fmt.c
NOTRAP_TOOL = test/notraptool.c
MCP_TOOL = test/mcptool.c
SKILL_TOOL = test/skilltool.c
NODE = node/engine.c node/wasmread.c
NODE_TOOL = test/nodetool.c $(NODE)
WASMREAD_TOOL = test/wasmreadtool.c $(NODE)
SHA_TOOL = test/shatool.c node/sha256.c
BLS_TOOL = test/blstool.c node/bls12381.c node/sha256.c
QUOTIENTD = node/quotientd.c $(NODE) node/sha256.c node/bls12381.c
NODE_HEADERS = $(wildcard node/*.h)
HEADERS = $(wildcard src/*.h src/front/*.h)

.PHONY: build check check-clang clean

build: build/langc build/fronttool build/pathtool build/notraptool build/reporttool build/fmttool build/nodetool build/shatool build/blstool build/quotientd build/mcptool build/skilltool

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

check: build/langc build/fronttool build/pathtool build/notraptool build/reporttool build/fmttool build/nodetool build/shatool build/blstool build/quotientd build/mcptool build/wasmreadtool build/skilltool check-clang
	build/wasmreadtool
	sh test/gate.sh
	sh test/review.sh
	build/fronttool
	build/pathtool
	build/reporttool
	build/fmttool

clean:
	rm -rf build
