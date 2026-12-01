/* Integer encoding regressions for the node reader and loader. */
#include <stdio.h>
#include <string.h>
#include "engine.h"
#include "wasmread.h"

static int terminal_bytes(unsigned bits, int sign) {
  unsigned char bytes[10];
  unsigned count = (bits + 6u) / 7u;
  unsigned remaining = bits - 7u * (count - 1u);
  unsigned last;
  memset(bytes, 0x80, sizeof bytes);
  for (last = 0; last < 128; last++) {
    Reader r;
    uint64_t value = 0;
    unsigned limit = 1u << (remaining - (unsigned)sign);
    int want = sign ? (last < limit || last >= 128u - limit) : last < limit;
    int got;
    memset(&r, 0, sizeof r);
    bytes[count - 1u] = (unsigned char)last;
    r.bytes = bytes;
    r.end = count;
    got = sign ? get_sleb(&r, bits, &value) : get_leb(&r, bits, &value);
    if (got != want || (got && r.pos != count)) {
      fprintf(stderr, "LEB%u sign %d terminal %u: want %d, got %d\n", bits, sign, last, want, got);
      return 0;
    }
  }
  return 1;
}

static int constant_module(unsigned char last, int want) {
  static Engine e;
  unsigned char module[] = {
    0,97,115,109,1,0,0,0,
    1,5,1,96,0,1,126,
    3,2,1,0,
    7,5,1,1,102,0,0,
    10,15,1,13,0,66,128,128,128,128,128,128,128,128,128,0,11
  };
  uint64_t value = 0;
  int ok;
  module[sizeof module - 2] = last;
  ok = engine_load(&e, module, sizeof module) == (want ? ENGINE_OK : ENGINE_REFUSE);
  if (want && ok)
    ok = engine_call(&e, 0, NULL, 0, &value) == ENGINE_OK && value == (last == 0 ? 0 : (uint64_t)1 << 63);
  engine_free(&e);
  if (!ok) fprintf(stderr, "i64.const terminal %u: wrong load or value\n", last);
  return ok;
}

int main(void) {
  if (!terminal_bytes(32, 0) || !terminal_bytes(64, 0) ||
      !terminal_bytes(32, 1) || !terminal_bytes(64, 1) ||
      !constant_module(0, 1) || !constant_module(127, 1) || !constant_module(2, 0))
    return 1;
  puts("node integer encodings: 512 reader cases and 3 modules checked");
  return 0;
}
