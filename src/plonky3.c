/* The Plonky3 printer. `build/plonky3print NAME DIR` reads the words of one
   step circuit on stdin.

   The stream has 3 blocks of decimal uint32 words (separators ' ' and '\n'
   only):
   1. Circuit block: the version 1, the field id 1, the element size 1, the
      input count n, the weight count m, the output count p, the instruction
      count, then the instructions. Each instruction is a tag and its operands:
      1 const k, 2 add i j, 3 sub i j, 4 mul i j, 5 out o i, 6 eq i j,
      7 refuse r.
   2. Inputs block: n, then n elements.
   3. Witness block: the version 1, the field id 1, the element size 1, the
      weight count m, m weight elements, the output count p, then p output
      elements.
   An element is 1 word below the BabyBear modulus p. Plonky3 is BabyBear only,
   so the field id of the circuit block must be 1.

   The printer checks NAME (a to z and 0 to 9) and all of the words first. A
   refusal exits 1 with one message line on stderr and writes no file. Then it
   writes the crate `quotient-plonky3-NAME`: DIR/Cargo.toml and DIR/src/lib.rs.
   A write that fails is a refusal. An accepted stream exits 0 and prints
   nothing. */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum {
  TAG_CONST = 1,
  TAG_ADD = 2,
  TAG_SUB = 3,
  TAG_MUL = 4,
  TAG_OUT = 5,
  TAG_EQ = 6,
  TAG_REFUSE = 7
};

/* The words before the first instruction. */
enum { HEADER_WORDS = 7 };

/* The words of one BabyBear element. */
enum { LIMBS = 1 };

/* The BabyBear modulus p = 15 * 2^27 + 1. */
static const uint32_t BABYBEAR_P = 2013265921u;

static const char *const SHORT = "the block is short";
static const char *const NOT_WRITTEN = "an output is not written";
static const char *const NOT_WORD = "a word is not a decimal number below 2^32";
static const char *const NO_MEMORY = "no memory";
static const char *const BAD_NAME = "the name is empty or has a character that is not a to z or 0 to 9";

typedef struct {
  uint32_t *word;
  size_t count;
  size_t cap;
} Words;

/* The circuit block. end is the first word after the block. vals is the count
   of value numbers: the inputs, the weights and one for each instruction that
   is not eq. out0 is the value number of output 0 when outputs > 0. */
typedef struct {
  const uint32_t *word;
  size_t count;
  uint32_t field;
  uint32_t size;
  uint32_t inputs;
  uint32_t weights;
  uint32_t outputs;
  uint32_t instrs;
  size_t end;
  uint64_t vals;
  uint64_t out0;
  int weight0_used;
} Block;

/* The checked stream. input is the first word of the input elements, weight
   the first word of the witness weight elements, and output the first word of
   the witness output elements. */
typedef struct {
  Block circuit;
  size_t input;
  size_t weight;
  size_t output;
} Entry;

/* push appends one word. It returns 0 when there is no memory. */
static int push(Words *w, uint32_t v)
{
  if (w->count == w->cap) {
    size_t cap = w->cap == 0 ? 64 : w->cap * 2;
    uint32_t *grown = realloc(w->word, cap * sizeof *grown);
    if (grown == NULL)
      return 0;
    w->word = grown;
    w->cap = cap;
  }
  w->word[w->count++] = v;
  return 1;
}

/* read_words reads the words on stdin. It returns NULL or a refusal. */
static const char *read_words(Words *w)
{
  uint64_t v = 0;
  int digits = 0;
  int c;
  while ((c = getchar()) != EOF) {
    if (c == ' ' || c == '\n') {
      if (digits && !push(w, (uint32_t)v))
        return NO_MEMORY;
      v = 0;
      digits = 0;
      continue;
    }
    if (c < '0' || c > '9')
      return NOT_WORD;
    v = v * 10 + (uint64_t)(c - '0');
    if (v > UINT32_MAX)
      return NOT_WORD;
    digits = 1;
  }
  if (ferror(stdin))
    return "the input is not read";
  if (digits && !push(w, (uint32_t)v))
    return NO_MEMORY;
  return NULL;
}

/* operands gives the operand count of a tag, or 0 for a tag that is not known. */
static size_t operands(uint32_t tag, uint32_t size)
{
  switch (tag) {
  case TAG_CONST:
    return size;
  case TAG_ADD:
  case TAG_SUB:
  case TAG_MUL:
  case TAG_OUT:
  case TAG_EQ:
    return 2;
  case TAG_REFUSE:
    return 1;
  default:
    return 0;
  }
}

/* below reports if the limbs k are below the limbs q (both low limb first). */
static int below(const uint32_t *k, const uint32_t *q, uint32_t size)
{
  for (uint32_t i = size; i > 0; i--)
    if (k[i - 1] != q[i - 1])
      return k[i - 1] < q[i - 1];
  return 0;
}

/* operand checks the value number v. vals is the count of values so far and
   base the first result value. Only an eq (any = 1) can read an out value. */
static const char *operand(uint32_t v, uint64_t base, uint64_t vals, const unsigned char *is_out, int any)
{
  if (v >= vals)
    return "a value number is not defined yet";
  if (!any && v >= base && is_out[v - base])
    return "an out value is an operand of an op that is not eq";
  return NULL;
}

/* walk checks each instruction. is_out has one entry for each result value and
   written one entry for each output. The words after the instructions are the
   other blocks, so walk records the end of the circuit block, the value count,
   the column of output 0 and whether an instruction uses weight 0. */
static const char *walk(Block *b, unsigned char *is_out, unsigned char *written)
{
  const uint64_t base = (uint64_t)b->inputs + b->weights;
  const uint32_t w0 = b->inputs;
  uint64_t vals = base;
  size_t at = HEADER_WORDS;
  b->out0 = 0;
  b->weight0_used = 0;
  for (uint32_t k = 0; k < b->instrs; k++) {
    if (at >= b->count)
      return SHORT;
    const uint32_t tag = b->word[at];
    const size_t need = operands(tag, b->size);
    if (need == 0)
      return "the tag is not known";
    if (b->count - at - 1 < need)
      return SHORT;
    const uint32_t *op = b->word + at + 1;
    const char *msg = NULL;
    switch (tag) {
    case TAG_CONST:
      if (!below(op, &BABYBEAR_P, b->size))
        msg = "a const is not below the field modulus";
      break;
    case TAG_ADD:
    case TAG_SUB:
    case TAG_MUL:
      msg = operand(op[0], base, vals, is_out, 0);
      if (msg == NULL)
        msg = operand(op[1], base, vals, is_out, 0);
      if (b->weights > 0 && (op[0] == w0 || op[1] == w0))
        b->weight0_used = 1;
      break;
    case TAG_OUT:
      if (op[0] >= b->outputs)
        return "an output number is not below the output count";
      if (written[op[0]])
        return "an output is written twice";
      written[op[0]] = 1;
      if (op[0] == 0)
        b->out0 = vals;
      msg = operand(op[1], base, vals, is_out, 0);
      if (b->weights > 0 && op[1] == w0)
        b->weight0_used = 1;
      break;
    case TAG_EQ:
      msg = operand(op[0], base, vals, is_out, 1);
      if (msg == NULL)
        msg = operand(op[1], base, vals, is_out, 1);
      if (b->weights > 0 && op[0] != op[1] && (op[0] == w0 || op[1] == w0))
        b->weight0_used = 1;
      break;
    case TAG_REFUSE:
      return "the refuse code is not known";
    default:
      return "the tag is not known";
    }
    if (msg != NULL)
      return msg;
    if (tag != TAG_EQ) {
      is_out[vals - base] = tag == TAG_OUT;
      vals++;
    }
    at += 1 + need;
  }
  for (uint32_t o = 0; o < b->outputs; o++)
    if (!written[o])
      return NOT_WRITTEN;
  b->end = at;
  b->vals = vals;
  return NULL;
}

/* check reads the header into b and checks the circuit block. It returns NULL
   or a refusal. */
static const char *check(Block *b, const Words *w)
{
  if (w->count < HEADER_WORDS)
    return SHORT;
  b->word = w->word;
  b->count = w->count;
  if (w->word[0] != 1)
    return "the version is not 1";
  b->field = w->word[1];
  if (b->field != 1)
    return "the field id is not 1";
  b->size = LIMBS;
  if (w->word[2] != b->size)
    return "the element size does not agree with the field id";
  b->inputs = w->word[3];
  b->weights = w->word[4];
  b->outputs = w->word[5];
  b->instrs = w->word[6];
  /* Each output needs one out instruction. */
  if (b->outputs > b->instrs)
    return NOT_WRITTEN;
  unsigned char *is_out = calloc((size_t)b->instrs + 1, 1);
  unsigned char *written = calloc((size_t)b->outputs + 1, 1);
  const char *msg = is_out == NULL || written == NULL ? NO_MEMORY : walk(b, is_out, written);
  free(is_out);
  free(written);
  return msg;
}

/* elements checks that count elements start at the word at and that each
   element is below p. It returns NULL or a refusal. */
static const char *elements(const Words *w, size_t at, uint64_t count)
{
  if ((w->count - at) / LIMBS < count)
    return SHORT;
  for (uint64_t e = 0; e < count; e++)
    if (!below(w->word + at + e * LIMBS, &BABYBEAR_P, LIMBS))
      return "an element is not below the field modulus";
  return NULL;
}

/* check_entry checks the 3 blocks into e. It returns NULL or a refusal. */
static const char *check_entry(Entry *e, const Words *w)
{
  const char *msg = check(&e->circuit, w);
  if (msg != NULL)
    return msg;
  size_t at = e->circuit.end;
  /* Inputs block: n, then n elements. */
  if (at >= w->count)
    return SHORT;
  if (w->word[at] != e->circuit.inputs)
    return "the input count is not the circuit input count";
  e->input = at + 1;
  if (e->circuit.inputs > (w->count - e->input) / LIMBS)
    return SHORT;
  msg = elements(w, e->input, e->circuit.inputs);
  if (msg != NULL)
    return msg;
  at = e->input + (size_t)e->circuit.inputs * LIMBS;
  /* Witness block: 1 1 1, weight count m, m elements, output count p, p elements. */
  if (w->count - at < 3)
    return SHORT;
  if (w->word[at] != 1 || w->word[at + 1] != 1 || w->word[at + 2] != LIMBS)
    return "the witness header is not 1 1 1";
  at += 3;
  if (at >= w->count)
    return SHORT;
  const uint32_t weights = w->word[at++];
  if (weights != e->circuit.weights)
    return "the weight count is not the circuit weight count";
  if (weights > (w->count - at) / LIMBS)
    return SHORT;
  e->weight = at;
  msg = elements(w, e->weight, weights);
  if (msg != NULL)
    return msg;
  at = e->weight + (size_t)weights * LIMBS;
  if (at >= w->count)
    return SHORT;
  const uint32_t outputs = w->word[at++];
  if (outputs != e->circuit.outputs)
    return "the output count is not the circuit output count";
  if (outputs > (w->count - at) / LIMBS)
    return SHORT;
  e->output = at;
  msg = elements(w, e->output, outputs);
  if (msg != NULL)
    return msg;
  at = e->output + (size_t)outputs * LIMBS;
  if (at != w->count)
    return "a word follows the witness block";
  return NULL;
}

/* name_ok reports if name is one or more of the characters a to z and 0 to 9
   (a part of a Cargo package name). */
static int name_ok(const char *name)
{
  if (*name == '\0')
    return 0;
  for (const char *c = name; *c != '\0'; c++)
    if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9')))
      return 0;
  return 1;
}

/* CARGO_DEPS: the dependencies of Cargo.toml. */
static const char *const CARGO_DEPS[] = {
  "",
  "[dependencies]",
  "# Plonky3 rev 5fcf8d7c (workspace version 0.4.2).",
  "p3-air = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "p3-baby-bear = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "p3-field = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "p3-matrix = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "",
  "[dev-dependencies]",
  "# The BabyBear config of uni-stark/tests/fib_air.rs at the rev (Poseidon2",
  "# hash and compress, a Merkle tree MMCS, Radix2DitParallel, DuplexChallenger,",
  "# the test FRI params, rand seed 1).",
  "p3-challenger = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "p3-commit = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "p3-dft = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "p3-fri = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "p3-merkle-tree = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "p3-symmetric = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "p3-uni-stark = { git = \"https://github.com/Plonky3/Plonky3\", rev = \"5fcf8d7c78666dd10304d45ae47b71c9e79bd141\" }",
  "rand = { version = \"0.9\", default-features = false, features = [\"small_rng\"] }",
};

/* LIB_HEAD: the doc comment after its first line, and the use block. */
static const char *const LIB_HEAD[] = {
  "//!",
  "//! build/plonky3print prints this crate from the words of the step circuit,",
  "//! so do not edit it: print it again.",
  "//!",
  "//! The layout: one wide row. The columns are the inputs, the weights, then",
  "//! one column for each instruction that is not eq. The public values are the",
  "//! inputs, then the outputs. The constraints have no row selector, so each",
  "//! row of the trace must hold the same values.",
  "",
  "use p3_air::{Air, AirBuilderWithPublicValues, BaseAir};",
  "use p3_baby_bear::BabyBear;",
  "use p3_field::PrimeCharacteristicRing;",
  "use p3_matrix::dense::RowMajorMatrix;",
  "use p3_matrix::Matrix;",
};

/* LIB_HEIGHT: the HEIGHT constant (1 row). */
static const char *const LIB_HEIGHT[] = {
  "",
  "/// The count of the rows: a power of two, the least that `prove` accepts at",
  "/// the test config.",
  "pub const HEIGHT: usize = 1;",
};

/* LIB_ROW: the Row enum. */
static const char *const LIB_ROW[] = {
  "/// One non-eq instruction of the circuit. Row r defines column",
  "/// INPUT_COUNT + WEIGHTS.len() + r.",
  "#[derive(Clone, Copy, Debug)]",
  "pub enum Row {",
  "    /// Column v = constant k.",
  "    Const(u32),",
  "    /// Column v = column a + column b.",
  "    Add(usize, usize),",
  "    /// Column v = column a - column b.",
  "    Sub(usize, usize),",
  "    /// Column v = column a * column b.",
  "    Mul(usize, usize),",
  "    /// Column v = column i, and public value INPUT_COUNT + o = column v.",
  "    Out(usize, usize),",
  "}",
};

/* LIB_EVAL: the body of Air::eval, then the field, row and trace functions. */
static const char *const LIB_EVAL[] = {
  "    fn eval(&self, builder: &mut AB) {",
  "        let main = builder.main();",
  "        let row = main.row_slice(0);",
  "        let public = <[AB::PublicVar; PUBLIC_COUNT]>::try_from(builder.public_values()).ok();",
  "        let valid = row",
  "            .as_deref()",
  "            .filter(|local| local.len() == WIDTH)",
  "            .zip(public);",
  "        // A row or a public value list of a different length fails here.",
  "        builder.assert_zero(AB::Expr::from_bool(valid.is_none()));",
  "        valid.into_iter().for_each(|(local, public)| {",
  "            if VAL_COUNT == 0 {",
  "                builder.assert_zero(local[0].clone());",
  "            } else {",
  "                (0..INPUT_COUNT).for_each(|i| {",
  "                    builder.assert_eq(local[i].clone(), public[i]);",
  "                });",
  "                let base = INPUT_COUNT + WEIGHTS.len();",
  "                PROGRAM.iter().enumerate().for_each(|(r, instr)| {",
  "                    let v = base + r;",
  "                    match *instr {",
  "                        Row::Const(k) => {",
  "                            builder.assert_eq(local[v].clone(), AB::Expr::from_u32(k));",
  "                        }",
  "                        Row::Add(a, b) => {",
  "                            builder.assert_eq(local[v].clone(), local[a].clone() + local[b].clone());",
  "                        }",
  "                        Row::Sub(a, b) => {",
  "                            builder.assert_eq(local[v].clone(), local[a].clone() - local[b].clone());",
  "                        }",
  "                        Row::Mul(a, b) => {",
  "                            builder.assert_eq(local[v].clone(), local[a].clone() * local[b].clone());",
  "                        }",
  "                        Row::Out(o, i) => {",
  "                            builder.assert_eq(local[v].clone(), local[i].clone());",
  "                            builder.assert_eq(local[v].clone(), public[INPUT_COUNT + o]);",
  "                        }",
  "                    }",
  "                });",
  "                EQS.iter().for_each(|&(i, j)| {",
  "                    builder.assert_eq(local[i].clone(), local[j].clone());",
  "                });",
  "            }",
  "        });",
  "    }",
  "}",
  "",
  "/// The values as BabyBear elements.",
  "pub fn field<const N: usize>(values: [u32; N]) -> [BabyBear; N] {",
  "    values.map(BabyBear::new)",
  "}",
  "",
  "/// Evaluate PROGRAM to produce row 0 of the trace.",
  "pub fn row(inputs: &[BabyBear], weights: &[BabyBear]) -> Vec<BabyBear> {",
  "    let mut values = Vec::with_capacity(WIDTH);",
  "    values.extend_from_slice(inputs);",
  "    values.extend_from_slice(weights);",
  "    PROGRAM.iter().for_each(|instr| {",
  "        let next = match *instr {",
  "            Row::Const(k) => BabyBear::new(k),",
  "            Row::Add(a, b) => values[a] + values[b],",
  "            Row::Sub(a, b) => values[a] - values[b],",
  "            Row::Mul(a, b) => values[a] * values[b],",
  "            Row::Out(_, i) => values[i],",
  "        };",
  "        values.push(next);",
  "    });",
  "    if values.is_empty() {",
  "        values.push(BabyBear::ZERO);",
  "    }",
  "    values",
  "}",
  "",
  "/// The trace: `first` is row 0, then HEIGHT - 1 copies of the witness row.",
  "pub fn trace(first: &[BabyBear]) -> RowMajorMatrix<BabyBear> {",
  "    let witness = row(&field(INPUTS), &field(WEIGHTS));",
  "    RowMajorMatrix::new(",
  "        first",
  "            .iter()",
  "            .copied()",
  "            .chain(core::iter::repeat_n(witness, HEIGHT - 1).flatten())",
  "            .collect(),",
  "        WIDTH,",
  "    )",
  "}",
};

/* LIB_CONFIG: the test imports and the test config, up to the prove call. */
static const char *const LIB_CONFIG[] = {
  "    use p3_baby_bear::{BabyBear, Poseidon2BabyBear};",
  "    use p3_challenger::DuplexChallenger;",
  "    use p3_commit::ExtensionMmcs;",
  "    use p3_dft::Radix2DitParallel;",
  "    use p3_field::extension::BinomialExtensionField;",
  "    use p3_field::{Field, PrimeCharacteristicRing};",
  "    use p3_fri::{create_test_fri_params, TwoAdicFriPcs};",
  "    use p3_merkle_tree::MerkleTreeMmcs;",
  "    use p3_symmetric::{PaddingFreeSponge, TruncatedPermutation};",
  "    use p3_uni_stark::{prove, verify, StarkConfig};",
  "    use rand::rngs::SmallRng;",
  "    use rand::SeedableRng;",
  "",
  "    // The BabyBear config of uni-stark/tests/fib_air.rs at the rev (test",
  "    // values, not a secure config).",
  "    type Val = BabyBear;",
  "    type Perm = Poseidon2BabyBear<16>;",
  "    type MyHash = PaddingFreeSponge<Perm, 16, 8, 8>;",
  "    type MyCompress = TruncatedPermutation<Perm, 2, 8, 16>;",
  "    type ValMmcs =",
  "        MerkleTreeMmcs<<Val as Field>::Packing, <Val as Field>::Packing, MyHash, MyCompress, 8>;",
  "    type Challenge = BinomialExtensionField<Val, 4>;",
  "    type ChallengeMmcs = ExtensionMmcs<Val, Challenge, ValMmcs>;",
  "    type Challenger = DuplexChallenger<Val, Perm, 16, 8>;",
  "    type Dft = Radix2DitParallel<Val>;",
  "    type Pcs = TwoAdicFriPcs<Val, Dft, ValMmcs, ChallengeMmcs>;",
  "    type MyConfig = StarkConfig<Pcs, Challenge, Challenger>;",
  "",
  "    fn config() -> MyConfig {",
  "        let mut rng = SmallRng::seed_from_u64(1);",
  "        let perm = Perm::new_from_rng_128(&mut rng);",
  "        let hash = MyHash::new(perm.clone());",
  "        let compress = MyCompress::new(perm.clone());",
  "        let val_mmcs = ValMmcs::new(hash, compress);",
  "        let challenge_mmcs = ChallengeMmcs::new(val_mmcs.clone());",
  "        let fri_params = create_test_fri_params(challenge_mmcs, 0);",
  "        let pcs = Pcs::new(Dft::default(), val_mmcs, fri_params);",
  "        MyConfig::new(pcs, Challenger::new(perm))",
  "    }",
  "",
  "    /// Prove the trace with `first` as row 0, then verify the proof. In the",
  "    /// dev profile, `prove` runs the debug check first: a failed constraint",
  "    /// panics there.",
  "    fn prove_and_verify(first: &[BabyBear]) -> Result<(), String> {",
  "        let config = config();",
  "        let public = field(PUBLIC);",
};

/* LIB_TESTS: bump and accepts_witness. */
static const char *const LIB_TESTS[] = {
  "    }",
  "",
  "    /// The witness row with the entry in `column` plus one.",
  "    fn bump(column: usize) -> Vec<BabyBear> {",
  "        row(&field(INPUTS), &field(WEIGHTS))",
  "            .into_iter()",
  "            .enumerate()",
  "            .map(|(i, v)| if i == column { v + BabyBear::ONE } else { v })",
  "            .collect()",
  "    }",
  "",
  "    #[test]",
  "    fn accepts_witness() -> Result<(), String> {",
  "        prove_and_verify(&row(&field(INPUTS), &field(WEIGHTS)))",
  "    }",
};

/* An unused weight can change without invalidating the trace. */
static const char *const LIB_WEIGHT_ACCEPT[] = {
  "",
  "    #[test]",
  "    fn accepts_mutated_weight() -> Result<(), String> {",
  "        prove_and_verify(&bump(FIRST_WEIGHT))",
  "    }",
};

/* The crate to write: the name and the checked stream. */
typedef struct {
  const char *name;
  const Entry *e;
  const Words *w;
} Crate;

/* LINES gives the lines of a fixed text and their count. */
#define LINES(text) (text), sizeof(text) / sizeof *(text)

/* put_lines prints count lines. */
static void put_lines(FILE *f, const char *const *line, size_t count)
{
  for (size_t i = 0; i < count; i++)
    fprintf(f, "%s\n", line[i]);
}

/* put_elements prints count elements from the word at, one line each. */
static void put_elements(FILE *f, const Words *w, size_t at, uint64_t count)
{
  for (uint64_t i = 0; i < count; i++)
    fprintf(f, "    %u,\n", w->word[at + i]);
}

/* open_table prints the doc line and the head of a table of count items. The
   items follow, then "];". */
static void open_table(FILE *f, const char *doc, const char *head, uint64_t count)
{
  fprintf(f, "\n/// %s\n%s%llu] = [%s", doc, head, (unsigned long long)count, count == 0 ? "" : "\n");
}

/* put_instrs prints a line for each instruction of the circuit block: the eq
   instructions (eqs = 1, the EQS pairs) or the others (eqs = 0, the PROGRAM
   rows). */
static void put_instrs(FILE *f, const Block *b, int eqs)
{
  size_t at = HEADER_WORDS;
  for (uint32_t k = 0; k < b->instrs; k++) {
    const uint32_t tag = b->word[at];
    const uint32_t *op = b->word + at + 1;
    if (eqs && tag == TAG_EQ)
      fprintf(f, "    (%u, %u),\n", op[0], op[1]);
    if (!eqs && tag == TAG_CONST)
      fprintf(f, "    Row::Const(%u),\n", op[0]);
    if (!eqs && tag == TAG_ADD)
      fprintf(f, "    Row::Add(%u, %u),\n", op[0], op[1]);
    if (!eqs && tag == TAG_SUB)
      fprintf(f, "    Row::Sub(%u, %u),\n", op[0], op[1]);
    if (!eqs && tag == TAG_MUL)
      fprintf(f, "    Row::Mul(%u, %u),\n", op[0], op[1]);
    if (!eqs && tag == TAG_OUT)
      fprintf(f, "    Row::Out(%u, %u),\n", op[0], op[1]);
    at += 1 + operands(tag, b->size);
  }
}

/* put_air prints the name of the AIR struct: NAME with its first letter in
   upper case, then Air ("Case" first when NAME starts with a digit). */
static void put_air(FILE *f, const char *name)
{
  fprintf(f, "%s%c%sAir", *name >= '0' && *name <= '9' ? "Case" : "",
          *name >= 'a' && *name <= 'z' ? *name - 'a' + 'A' : *name, name + 1);
}

/* put_cargo prints Cargo.toml. The crate is a workspace member, so it has no
   [workspace]. */
static void put_cargo(FILE *f, const Crate *c)
{
  fprintf(f,
          "[package]\n"
          "name = \"quotient-plonky3-%s\"\n"
          "version = \"0.1.0\"\n"
          "edition = \"2021\"\n"
          "license = \"MIT OR Apache-2.0\"\n"
          "description = \"The Plonky3 AIR of the quotient-lang step circuit %s (printed by plonky3print)\"\n"
          "publish = false\n",
          c->name, c->name);
  put_lines(f, LINES(CARGO_DEPS));
}

static void put_rejection(FILE *f, const char *name, const char *column, int zero)
{
  fprintf(f, "\n    #[test]\n    #[should_panic(expected = \"%s on row 0\")]\n"
             "    fn rejects_mutated_%s() {\n"
             "        prove_and_verify(&bump(%s)).unwrap_or_default();\n    }\n",
          zero ? "constraints had nonzero value" : "values didn't match", name, column);
}

/* put_lib prints lib.rs: the constants and the tables of the circuit, the AIR,
   the trace functions and the tests. Mutations only target existing columns,
   and an unused weight mutation must be accepted. */
static void put_lib(FILE *f, const Crate *c)
{
  const Entry *e = c->e;
  const Block *b = &e->circuit;
  const uint64_t prog_count = b->vals - b->inputs - b->weights;
  const uint64_t eq_count = b->instrs - prog_count;
  const uint64_t pub_count = (uint64_t)b->inputs + b->outputs;
  const uint64_t width = b->vals == 0 ? 1 : b->vals;
  fprintf(f, "//! quotient-plonky3-%s: the Plonky3 AIR of the quotient-lang step circuit `%s`.\n",
          c->name, c->name);
  put_lines(f, LINES(LIB_HEAD));
  if (b->vals == 0)
    fputs("\n/// The count of the columns: 1 zero padding column for an empty circuit.\n", f);
  else
    fprintf(f, "\n/// The count of the columns: %u inputs, %u weights, %llu instruction values.\n",
            b->inputs, b->weights, (unsigned long long)prog_count);
  fprintf(f,
          "pub const WIDTH: usize = %llu;\n"
          "\n/// The count of the value numbers.\n"
          "pub const VAL_COUNT: usize = %llu;\n"
          "\n/// The count of the inputs. Public values 0 .. INPUT_COUNT hold the inputs.\n"
          "pub const INPUT_COUNT: usize = %u;\n"
          "\n/// The count of the public values: %u inputs, then %u outputs.\n"
          "pub const PUBLIC_COUNT: usize = %llu;\n",
          (unsigned long long)width, (unsigned long long)b->vals, b->inputs,
          b->inputs, b->outputs, (unsigned long long)pub_count);
  put_lines(f, LINES(LIB_HEIGHT));
  if (b->weights > 0)
    fprintf(f, "\n/// The column of weight 0.\npub const FIRST_WEIGHT: usize = %u;\n", b->inputs);
  if (b->outputs > 0)
    fprintf(f, "\n/// The column of output 0.\npub const FIRST_OUTPUT: usize = %llu;\n",
            (unsigned long long)b->out0);
  open_table(f, "The inputs, in input-number order.", "pub const INPUTS: [u32; ", b->inputs);
  put_elements(f, c->w, e->input, b->inputs);
  fputs("];\n", f);
  open_table(f, "The weights, in weight-number order.", "pub const WEIGHTS: [u32; ", b->weights);
  put_elements(f, c->w, e->weight, b->weights);
  fputs("];\n", f);
  open_table(f, "The outputs, in output-number order.", "pub const OUTPUTS: [u32; ", b->outputs);
  put_elements(f, c->w, e->output, b->outputs);
  fputs("];\n", f);
  fprintf(f, "\n/// The public values: the inputs, then the outputs.\n"
             "pub const PUBLIC: [u32; PUBLIC_COUNT] = [%s",
          pub_count == 0 ? "" : "\n");
  put_elements(f, c->w, e->input, b->inputs);
  put_elements(f, c->w, e->output, b->outputs);
  fputs("];\n\n", f);
  put_lines(f, LINES(LIB_ROW));
  open_table(f, "The non-eq instructions, in value-number order.", "pub const PROGRAM: [Row; ", prog_count);
  put_instrs(f, b, 0);
  fputs("];\n", f);
  open_table(f, "The eq instructions: each constrains 2 columns to be equal.",
             "pub const EQS: [(usize, usize); ", eq_count);
  put_instrs(f, b, 1);
  fprintf(f, "];\n\n/// The AIR of `%s`.\n#[derive(Clone, Copy, Debug, Default)]\npub struct ", c->name);
  put_air(f, c->name);
  fputs(";\n\nimpl<F> BaseAir<F> for ", f);
  put_air(f, c->name);
  fputs(" {\n    fn width(&self) -> usize {\n        WIDTH\n    }\n}\n\n"
        "impl<AB: AirBuilderWithPublicValues> Air<AB> for ", f);
  put_air(f, c->name);
  fputs(" {\n", f);
  put_lines(f, LINES(LIB_EVAL));
  fputs("\n#[cfg(test)]\nmod tests {\n    use super::{field, row, trace, ", f);
  put_air(f, c->name);
  fprintf(f, ", %s%sINPUTS, PUBLIC, WEIGHTS};\n",
          b->outputs > 0 ? "FIRST_OUTPUT, " : "",
          b->weights > 0 ? "FIRST_WEIGHT, " : "");
  put_lines(f, LINES(LIB_CONFIG));
  fputs("        let proof = prove(&config, &", f);
  put_air(f, c->name);
  fputs(", trace(first), &public);\n        verify(&config, &", f);
  put_air(f, c->name);
  fputs(", &proof, &public).map_err(|e| format!(\"verify: {e:?}\"))\n", f);
  put_lines(f, LINES(LIB_TESTS));
  if (b->outputs > 0)
    put_rejection(f, "output", "FIRST_OUTPUT", 0);
  if (b->weights > 0) {
    if (b->weight0_used)
      put_rejection(f, "weight", "FIRST_WEIGHT", 0);
    else
      put_lines(f, LINES(LIB_WEIGHT_ACCEPT));
  }
  fputs("}\n", f);
}

/* put_file writes the file path with put. It returns 0 when a write fails. */
static int put_file(const char *path, void (*put)(FILE *, const Crate *), const Crate *c)
{
  FILE *f = fopen(path, "w");
  if (f == NULL)
    return 0;
  put(f, c);
  const int bad = ferror(f);
  return fclose(f) == 0 && !bad;
}

/* made reports if path is a directory and records whether it created it. */
static int made(const char *path, int *created)
{
  struct stat st;
  *created = mkdir(path, 0777) == 0;
  return (*created || errno == EEXIST) && stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* write_crate writes DIR/Cargo.toml and DIR/src/lib.rs. It returns 0 when a
   write fails. Render both files before replacing either destination. Keep
   backups until both replacements succeed, so a refusal preserves an existing
   crate. The private staging directory also prevents concurrent writers from
   sharing temporary files. */
static int write_crate(const char *dir, const Crate *c)
{
  enum { CARGO, LIB, SRC, STAGE, CARGO_NEW, LIB_NEW, CARGO_OLD, LIB_OLD, PATHS };
  const char *const suffix[PATHS] = {
    "/Cargo.toml", "/src/lib.rs", "/src", "/.plonky3print",
    "/.plonky3print/Cargo.toml", "/.plonky3print/lib.rs",
    "/.plonky3print/Cargo.toml.old", "/.plonky3print/lib.rs.old"
  };
  char *path[PATHS] = {NULL};
  int created[3] = {0};
  int existed[2] = {0};
  unsigned int mode[2] = {0};
  int saved[2] = {0};
  int installed[2] = {0};
  int ok = 0;
  const size_t len = strlen(dir);
  for (int i = 0; i < PATHS; i++) {
    path[i] = malloc(len + strlen(suffix[i]) + 1);
    if (path[i] == NULL)
      goto done;
    memcpy(path[i], dir, len);
    strcpy(path[i] + len, suffix[i]);
  }
  if (!made(dir, &created[0]) || !made(path[SRC], &created[1]))
    goto done;
  for (int i = CARGO; i <= LIB; i++) {
    struct stat st;
    const int status = stat(path[i], &st);
    if ((status == 0 && !S_ISREG(st.st_mode)) || (status != 0 && errno != ENOENT))
      goto done;
    existed[i] = status == 0;
    if (existed[i])
      mode[i] = st.st_mode & 0777;
  }
  if (mkdir(path[STAGE], 0700) != 0)
    goto done;
  created[2] = 1;
  if (!put_file(path[CARGO_NEW], put_cargo, c) || !put_file(path[LIB_NEW], put_lib, c))
    goto done;
  for (int i = 0; i < 2; i++)
    if (existed[i] && chmod(path[CARGO_NEW + i], mode[i]) != 0)
      goto done;
  for (int i = 0; i < 2; i++) {
    if (rename(path[i], path[CARGO_OLD + i]) == 0)
      saved[i] = 1;
    else if (errno != ENOENT)
      goto done;
  }
  for (int i = 0; i < 2; i++) {
    if (rename(path[CARGO_NEW + i], path[i]) != 0)
      goto done;
    installed[i] = 1;
  }
  ok = 1;
done:
  if (created[2]) {
    for (int i = 1; i >= 0; i--) {
      if (ok)
        remove(path[CARGO_OLD + i]);
      else {
        if (installed[i])
          remove(path[i]);
        if (saved[i])
          rename(path[CARGO_OLD + i], path[i]);
      }
      remove(path[CARGO_NEW + i]);
    }
    /* A failed restore leaves its backup in STAGE for recovery. */
    remove(path[STAGE]);
  }
  if (!ok) {
    if (created[1])
      remove(path[SRC]);
    if (created[0])
      remove(dir);
  }
  for (int i = 0; i < PATHS; i++)
    free(path[i]);
  return ok;
}

int main(int argc, char **argv)
{
  if (argc != 3) {
    fprintf(stderr, "usage: plonky3print NAME DIR\n");
    return 2;
  }
  Words w = {NULL, 0, 0};
  Entry e = {0};
  const char *msg = name_ok(argv[1]) ? read_words(&w) : BAD_NAME;
  if (msg == NULL)
    msg = check_entry(&e, &w);
  const Crate c = {argv[1], &e, &w};
  const int written = msg == NULL && write_crate(argv[2], &c);
  free(w.word);
  if (msg != NULL) {
    fprintf(stderr, "plonky3print: %s\n", msg);
    return 1;
  }
  if (!written) {
    fprintf(stderr, "plonky3print: the write to %s failed\n", argv[2]);
    return 1;
  }
  return 0;
}
