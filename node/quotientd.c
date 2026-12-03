/* quotientd: the batch node of quotient-lang (S10 u4; USER rulings Q-S10-2
 * (a) and Q-S10-3 (a)).
 *
 *   build/quotientd run MODULE.wasm TRACE
 *   build/quotientd ind MODULE.wasm TRACE
 *
 * The node loads MODULE.wasm with the engine of node/engine.h. Then it
 * decodes the custom section `quotient.footprint` of the module (USER
 * ruling Q-S9-25 (a)): the family records with their read and write key
 * patterns, then the rows of the Ind matrix.
 *
 * A module that the engine refuses, and a module with no footprint section
 * or with a bad one, gives the one row `- rejected malformed` (USER ruling
 * Q-S10-17 (a)) and the exit status 1; the cause goes to stderr. A host
 * failure (a file that the node cannot read, no memory) gives a message on
 * stderr, no row, and the exit status 1. A bad command line gives the
 * usage text and the exit status 2.
 *
 * Then the node reads TRACE: one step for each line, in the form
 * `step_<Family> F1..Fk [| W1..Wm]`. A word is a decimal number from 0 to
 * 2^64-1: digits only. A token with a `-` is not a word (Q-S10-27 (a)). A
 * number above 2^64-1 is not a word. A line that is not good gives the row
 * `- rejected malformed` and its cause on stderr; the run continues with
 * the next line, and such a row does not change the exit status 0. A line
 * with a Size word above 65535 or a Flag word above 1 is not good: the
 * section gives the type of each field (USER ruling Q-S10-25 (a)).
 *
 * A good step gives one row (USER ruling Q-S10-17 (a)): the txid as 64 hex
 * digits (USER ruling Q-S10-18 (a)), then the outcome. Before the call, the
 * node writes the read words in the memory of the module (read word I is
 * the state value of read key I, and 0 for a key that no step wrote: USER
 * ruling Q-S10-16 (a)), then the poison word in each write word. The flag
 * 0 gives `nothing` and no change of the state. A flag of 1 or more gives
 * `applied F W1..Wk` (`-` for a write with no set), and each write word
 * with a set becomes the state value of its write key. A step that the
 * engine refuses gives the row `- rejected malformed` and its cause on
 * stderr. A host error of the call is a host failure.
 *
 * The verb `ind` (USER ruling Q-S10-20 (a)) reads TRACE as `run` does, with
 * no state and no call. Each pair of adjacent lines gives one row: the txid
 * of the first step, the txid of the second step, then `ind` or `dep`. The
 * node looks up the row of the Ind matrix by the 2 family indexes, and it
 * swaps the sides when the index of the first step is larger (PLAN line
 * 327). An ind row gives `ind` and a dep row gives `dep`. An ind-if row
 * gives `ind` when each clause has a literal with 2 different words, else
 * `dep`. A pair with no row gives `dep`. A pair with a line that is not
 * good gives the row `- rejected malformed`; the cause of the line goes to
 * stderr one time.
 *
 * S10 u4a: the usage, the load and the footprint decode. S10 u4b part 1:
 * the TRACE read and the line parse. S10 u4b part 2: the state list and the
 * keys of the read and write patterns. S10 u4b part 3: the call, the flag,
 * the rows and the write back (step_apply). S10 u4c: the verb `ind`
 * (pair_ind, run_pairs). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bls12381.h"
#include "engine.h"
#include "sha256.h"

/* A name of the section: SIZE bytes at AT in the module (no NUL). */
typedef struct {
  const unsigned char *at;
  size_t size;
} FpName;

/* The kind byte of a pattern argument (Q-S9-31 (a): 0 to 2) and of an Ind
 * operand (Q-S9-33 (a): 0 to 3). */
typedef enum {
  FP_FIELD_A, /* 0: a field of the family (of family a in a row) */
  FP_NAT,     /* 1: a numeral */
  FP_DEF,     /* 2: a closed def */
  FP_FIELD_B  /* 3: a field of family b (a row only) */
} FpKind;

/* A pattern argument or an Ind operand: NAME for a field or a def, NAT for
 * a numeral and for the numeral of a def (Q-S10-22 (a)), POS for the position
 * of a field in the field list of its family (Q-S10-21 (a)). */
typedef struct {
  FpKind kind;
  FpName name;
  uint64_t nat;
  uint64_t pos;
} FpOperand;

/* A key pattern: the space name and the arguments. */
typedef struct {
  FpName space;
  uint64_t arg_count;
  FpOperand *args;
} FpPattern;

/* A pattern list: the reads or the writes of a family. */
typedef struct {
  uint64_t count;
  FpPattern *patterns;
} FpList;

/* The type of a field, from its type byte (USER rulings Q-S10-25 (a) and
 * Q-S10-26 (a)). The node tests the bound of a Size word and of a Flag
 * word. */
typedef enum {
  FP_TYPE_NAT,    /* 0 */
  FP_TYPE_SIZE,   /* 1: a word from 0 to STEP_SIZE_MAX */
  FP_TYPE_FLAG,   /* 2: the word 0 or the word 1 */
  FP_TYPE_AMOUNT, /* 3 */
  FP_TYPE_OTHER   /* 4: each other type */
} FpType;

/* The largest type byte. */
#define FP_TYPE_MAX 4u

/* A family record: its name, its binder name, the field names in the export
 * parameter order (Q-S10-21 (a)), the type of each field, the reads, the
 * writes. */
typedef struct {
  FpName name;
  FpName binder;
  uint64_t field_count;
  FpName *fields;
  FpType *types;
  FpList reads;
  FpList writes;
} FpFamily;

/* A literal of a clause: `left != right`. */
typedef struct {
  FpOperand left;
  FpOperand right;
} FpLit;

/* A clause of an ind-if row. `langc footprint` prints the literals of a
 * clause with `or` between them and the clauses with `and` between them. */
typedef struct {
  uint64_t lit_count;
  FpLit *lits;
} FpClause;

/* The verdict byte of a row (Q-S9-34 (a)). */
typedef enum {
  FP_IND,   /* 0 */
  FP_DEP,   /* 1: the space name follows */
  FP_IND_IF /* 2: the clauses follow */
} FpVerdict;

/* A row of the Ind matrix: the family indexes of a and b, the verdict, the
 * space name of a dep row, the clauses of an ind-if row. */
typedef struct {
  uint64_t a;
  uint64_t b;
  FpVerdict verdict;
  FpName space;
  uint64_t clause_count;
  FpClause *clauses;
} FpRow;

/* The decoded section. */
typedef struct {
  uint64_t family_count;
  FpFamily *families;
  uint64_t row_count;
  FpRow *rows;
} Footprint;

/* A block of the decode. The blocks make a list, and fp_free releases each
 * block. */
typedef union FpBlock {
  union FpBlock *next;
  uint64_t align;
} FpBlock;

/* The read state: the next byte, the end, OK (0 after a bad byte), HOST (1
 * when the host has no memory) and the blocks. */
typedef struct {
  const unsigned char *at;
  const unsigned char *end;
  int ok;
  int host;
  FpBlock *blocks;
} FpIn;

static size_t fp_left(const FpIn *in) {
  return (size_t)(in->end - in->at);
}

static unsigned fp_byte(FpIn *in) {
  in->ok = in->ok && in->at != in->end;
  return in->ok ? *in->at++ : 0;
}

/* A uleb numeral of 64 bits or less. */
static uint64_t fp_uleb(FpIn *in) {
  uint64_t value = 0;
  unsigned shift = 0;
  unsigned b = 0x80u;
  while (in->ok && (b & 0x80u) != 0) {
    b = fp_byte(in);
    in->ok = in->ok && (shift < 63 || b <= 1u);
    value |= (uint64_t)(b & 0x7fu) << shift;
    shift += 7;
  }
  return in->ok ? value : 0;
}

/* A name: a uleb length, then the bytes. */
static FpName fp_name(FpIn *in) {
  FpName name = {NULL, 0};
  uint64_t n = fp_uleb(in);
  in->ok = in->ok && n <= fp_left(in);
  if (!in->ok) return name;
  name.at = in->at;
  name.size = (size_t)n;
  in->at += name.size;
  return name;
}

/* COUNT records of EACH bytes, all 0. Each record of the section has 1 or
 * more bytes: a count above the bytes that remain is a bad section, and
 * the size of a block cannot overflow. */
static void *fp_alloc(FpIn *in, uint64_t count, size_t each) {
  FpBlock *block;
  in->ok = in->ok && count <= fp_left(in);
  if (!in->ok) return NULL;
  block = calloc(1, sizeof *block + (size_t)count * each);
  in->host = block == NULL;
  in->ok = block != NULL;
  if (block == NULL) return NULL;
  block->next = in->blocks;
  in->blocks = block;
  return block + 1;
}

static void fp_free(FpIn *in) {
  while (in->blocks != NULL) {
    FpBlock *next = in->blocks->next;
    free(in->blocks);
    in->blocks = next;
  }
}

/* 1 if A and B hold the same bytes, else 0. */
static int fp_same(FpName a, FpName b) {
  size_t i = 0;
  if (a.size != b.size) return 0;
  while (i < a.size && a.at[i] == b.at[i]) i++;
  return i == a.size;
}

/* The position of the field NAME in the field list of F (Q-S10-21 (a)). A
 * name that is not in the list makes the section not valid. */
static uint64_t fp_field(FpIn *in, const FpFamily *f, FpName name) {
  uint64_t i;
  for (i = 0; in->ok && f != NULL && i < f->field_count; i++)
    if (fp_same(f->fields[i], name)) return i;
  in->ok = 0;
  return 0;
}

/* A pattern argument or an Ind operand: the kind byte (MAX_KIND or less),
 * then a numeral (kind 1) or a name. The numeral of the def comes after a
 * kind 2 name (Q-S10-22 (a)). A kind 0 name gets its position in the field
 * list of A, a kind 3 name its position in the field list of B. */
static FpOperand fp_operand(FpIn *in, unsigned max_kind, const FpFamily *a, const FpFamily *b) {
  static const FpKind kinds[4] = {FP_FIELD_A, FP_NAT, FP_DEF, FP_FIELD_B};
  FpOperand x = {FP_NAT, {NULL, 0}, 0, 0};
  unsigned kind = fp_byte(in);
  in->ok = in->ok && kind <= max_kind && kind < 4;
  if (!in->ok) return x;
  x.kind = kinds[kind];
  if (kind != 1) x.name = fp_name(in);
  if (kind == 1 || kind == 2) x.nat = fp_uleb(in);
  if (kind == 0) x.pos = fp_field(in, a, x.name);
  if (kind == 3) x.pos = fp_field(in, b, x.name);
  return x;
}

/* A key pattern of the family F: the space name, arg_count, then each
 * argument. */
static void fp_pattern(FpIn *in, const FpFamily *f, FpPattern *p) {
  uint64_t i;
  p->space = fp_name(in);
  p->arg_count = fp_uleb(in);
  p->args = fp_alloc(in, p->arg_count, sizeof *p->args);
  for (i = 0; in->ok && i < p->arg_count; i++)
    p->args[i] = fp_operand(in, 2, f, NULL);
}

/* A pattern list of the family F: the count, then each pattern. */
static void fp_list(FpIn *in, const FpFamily *f, FpList *list) {
  uint64_t i;
  list->count = fp_uleb(in);
  list->patterns = fp_alloc(in, list->count, sizeof *list->patterns);
  for (i = 0; in->ok && i < list->count; i++)
    fp_pattern(in, f, &list->patterns[i]);
}

/* The type byte of a field: 0 Nat, 1 Size, 2 Flag, 3 Amount, 4 each other
 * type. A byte above FP_TYPE_MAX is not valid. */
static FpType fp_type(FpIn *in) {
  static const FpType types[FP_TYPE_MAX + 1] = {FP_TYPE_NAT, FP_TYPE_SIZE, FP_TYPE_FLAG, FP_TYPE_AMOUNT, FP_TYPE_OTHER};
  unsigned byte = fp_byte(in);
  in->ok = in->ok && byte <= FP_TYPE_MAX;
  return types[in->ok ? byte : 0];
}

/* A family record: its name, its binder name, field_count and each field
 * name with its type byte immediately after it (a name that is in the list
 * 2 times is not valid), the reads, the writes. */
static void fp_family(FpIn *in, FpFamily *f) {
  uint64_t i;
  uint64_t j;
  f->name = fp_name(in);
  f->binder = fp_name(in);
  f->field_count = fp_uleb(in);
  f->fields = fp_alloc(in, f->field_count, sizeof *f->fields);
  f->types = fp_alloc(in, f->field_count, sizeof *f->types);
  for (i = 0; in->ok && i < f->field_count; i++) {
    f->fields[i] = fp_name(in);
    f->types[i] = fp_type(in);
    for (j = 0; in->ok && j < i; j++)
      in->ok = !fp_same(f->fields[j], f->fields[i]);
  }
  fp_list(in, f, &f->reads);
  fp_list(in, f, &f->writes);
}

/* A clause of a row of the families A and B: lit_count, then the left and
 * the right operand of each literal. */
static void fp_clause(FpIn *in, const FpFamily *a, const FpFamily *b, FpClause *clause) {
  uint64_t i;
  clause->lit_count = fp_uleb(in);
  clause->lits = fp_alloc(in, clause->lit_count, sizeof *clause->lits);
  for (i = 0; in->ok && i < clause->lit_count; i++) {
    clause->lits[i].left = fp_operand(in, 3, a, b);
    clause->lits[i].right = fp_operand(in, 3, a, b);
  }
}

/* A row: the family indexes of a and b (each below the family count of
 * FP), the verdict byte, then the space name (dep) or the clauses (ind-if). */
static void fp_row(FpIn *in, const Footprint *fp, FpRow *row) {
  static const FpVerdict verdicts[3] = {FP_IND, FP_DEP, FP_IND_IF};
  unsigned verdict;
  uint64_t i;
  row->a = fp_uleb(in);
  row->b = fp_uleb(in);
  in->ok = in->ok && row->a < fp->family_count && row->b < fp->family_count;
  verdict = fp_byte(in);
  in->ok = in->ok && verdict <= 2;
  if (!in->ok) return;
  row->verdict = verdicts[verdict];
  if (verdict == 1) row->space = fp_name(in);
  row->clause_count = verdict == 2 ? fp_uleb(in) : 0;
  row->clauses = fp_alloc(in, row->clause_count, sizeof *row->clauses);
  for (i = 0; in->ok && i < row->clause_count; i++)
    fp_clause(in, &fp->families[row->a], &fp->families[row->b], &row->clauses[i]);
}

/* The section payload: the version 3, family_count and each family, then
 * row_count and each row; no byte after the last row. Gives 1 for a good
 * section. */
static int fp_section(FpIn *in, Footprint *fp) {
  uint64_t i;
  in->ok = in->ok && fp_byte(in) == 3;
  fp->family_count = fp_uleb(in);
  fp->families = fp_alloc(in, fp->family_count, sizeof *fp->families);
  for (i = 0; in->ok && i < fp->family_count; i++)
    fp_family(in, &fp->families[i]);
  fp->row_count = fp_uleb(in);
  fp->rows = fp_alloc(in, fp->row_count, sizeof *fp->rows);
  for (i = 0; in->ok && i < fp->row_count; i++)
    fp_row(in, fp, &fp->rows[i]);
  return in->ok && in->at == in->end;
}

/* Reads the file at PATH. Gives 1, the bytes and the size, else 0. */
static int read_file(const char *path, unsigned char **bytes, size_t *size) {
  FILE *f = fopen(path, "rb");
  long end = -1;
  unsigned char *data = NULL;
  int ok = f != NULL && fseek(f, 0, SEEK_END) == 0 && (end = ftell(f)) >= 0 && fseek(f, 0, SEEK_SET) == 0;
  if (ok) data = malloc((size_t)end + 1);
  ok = ok && data != NULL && fread(data, 1, (size_t)end, f) == (size_t)end;
  if (f != NULL) fclose(f);
  if (!ok) free(data);
  *bytes = ok ? data : NULL;
  *size = ok ? (size_t)end : 0;
  return ok;
}

static int usage(void) {
  fputs("usage: build/quotientd run MODULE.wasm TRACE\n       build/quotientd ind MODULE.wasm TRACE\n       build/quotientd merge MODULE.wasm POOL1 POOL2\n       build/quotientd query MODULE.wasm TRACE SPACE A1..An\n", stderr);
  return 2;
}

/* The one row of a module that is not good (Q-S10-17 (a)). The cause goes
 * to stderr. */
static int malformed(const char *cause) {
  puts("- rejected malformed");
  fprintf(stderr, "quotientd: %s\n", cause);
  return 1;
}

/* A host failure: the message on stderr, no row. */
static int host_failure(const char *cause) {
  fprintf(stderr, "quotientd: %s\n", cause);
  return 1;
}

/* Decodes the footprint section of E into FP. Gives 0 for a good section,
 * else the exit status 1 after the row or the message of the failure. */
static int load_footprint(const Engine *e, FpIn *in, Footprint *fp) {
  const unsigned char *data = NULL;
  size_t size = 0;
  if (engine_section_count(e, "quotient.footprint") > 1) return malformed("the module has 2 or more quotient.footprint sections");
  if (!engine_section(e, "quotient.footprint", &data, &size)) return malformed("the module has no quotient.footprint section");
  in->at = data;
  in->end = data + size;
  if (fp_section(in, fp)) return 0;
  return in->host ? host_failure("no memory for the footprint") : malformed("the quotient.footprint section is not valid");
}

/* A step of the TRACE: the family record, the export, the field words and
 * the words after `|`. */
typedef struct {
  const FpFamily *family;
  unsigned func;
  uint64_t field_count;
  const uint64_t *fields;
  uint64_t after_count;
  const uint64_t *after;
  int witness; /* 1 when the module exports witnessOk_<Family> */
  unsigned wfunc; /* the witness export, when witness is 1 */
  int has_key; /* 1 when the module exports keyOk_<Family> (Q-S10b-5 (a)) */
  unsigned kfunc; /* the key export, when has_key is 1 */
  unsigned char pk[G1_BYTES]; /* compressed G1 public key (Q-S10b-8 (a)) */
  unsigned char sig[G2_BYTES]; /* compressed G2 signature (Q-S10b-8 (a)) */
  const unsigned char *msg; /* signed line bytes [first..end of pk token] */
  size_t msg_len;
} Step;

/* The largest word of a Size field (STEP_SIZE_MAX of the checker). */
#define STEP_SIZE_MAX 65535

/* The bound of each field word of a line of the family F (USER ruling
 * Q-S10-25 (a)): a Size word is STEP_SIZE_MAX or less, and a Flag word is 0
 * or 1. A field of each other type has no bound in the node. Gives 1 when
 * each word of WORDS is in its bound. */
static int step_bounds(const FpFamily *f, const uint64_t *words) {
  uint64_t i;
  for (i = 0; i < f->field_count; i++) {
    FpType type = f->types[i];
    if (type == FP_TYPE_SIZE && words[i] > STEP_SIZE_MAX) return 0;
    if (type == FP_TYPE_FLAG && words[i] > 1) return 0;
  }
  return 1;
}

/* The read state of a line of the TRACE: the next byte and the end. */
typedef struct {
  unsigned char *at;
  unsigned char *end;
} Line;

/* The stop of a run of words: the end of the line, a `|` token, or a token
 * that is not a word. */
typedef enum {
  RUN_END,
  RUN_BAR,
  RUN_BAD
} RunStop;

/* Gives 1 and the next token of LINE (bytes with no space and no tab), else
 * 0 at the end of the line. */
static int line_token(Line *line, FpName *token) {
  while (line->at < line->end && (*line->at == ' ' || *line->at == '\t')) line->at++;
  token->at = line->at;
  while (line->at < line->end && *line->at != ' ' && *line->at != '\t') line->at++;
  token->size = (size_t)(line->at - token->at);
  return token->size > 0;
}

/* The largest number of a word of a line: 2^64-1. */
#define LINE_WORD_MAX (~(uint64_t)0)

/* Gives 1 when the number VALUE with the decimal digit DIGIT after it is
 * LINE_WORD_MAX or less. */
static int word_room(uint64_t value, uint64_t digit) {
  return value <= (LINE_WORD_MAX - digit) / 10;
}

/* Gives 1 and the word of TOKEN, else 0. A word is a decimal number from 0
 * to 2^64-1: digits only. A token with a `-` is not a word (Q-S10-27 (a)).
 * A number above 2^64-1 is not a word: the digit read stops at the first
 * digit that has no room, and a token with a byte that is not a digit is
 * not a word. */
static int line_word(FpName token, uint64_t *word) {
  size_t i = 0;
  uint64_t value = 0;
  if (i == token.size) return 0;
  while (i < token.size && token.at[i] >= '0' && token.at[i] <= '9' && word_room(value, (uint64_t)(token.at[i] - '0'))) {
    value = value * 10 + (uint64_t)(token.at[i] - '0');
    i++;
  }
  if (i < token.size) return 0;
  *word = value;
  return 1;
}

/* Reads the words of LINE into WORDS until the stop. *COUNT gets the count
 * of the words. */
static RunStop line_words(Line *line, uint64_t *words, uint64_t *count) {
  FpName token;
  RunStop stop = RUN_END;
  uint64_t n = 0;
  while (stop == RUN_END && line_token(line, &token)) {
    int bar = token.size == 1 && token.at[0] == '|';
    int word = !bar && line_word(token, &words[n]);
    stop = bar ? RUN_BAR : (word ? RUN_END : RUN_BAD);
    n += (uint64_t)word;
  }
  *count = n;
  return stop;
}

/* Parses the line from AT to END into STEP. The line form is
 * `step_<Family> F1..Fk [| W1..Wm]`: the family has a record in FP, the
 * name is an exported function of E, k is the parameter count of the export
 * and the field count of the record, each field word is in the bound of its
 * type (step_bounds), and m is 1 or more. The byte at END is
 * in the buffer, and the parse writes a 0 after the name. WORDS has room
 * for each word of the line. Gives NULL for a good line, else the cause. */
/* Lowercase hex nibble [0-9a-f] -> 0..15, else -1 (Q-S10b-8 (a)). */
static int hex_nibble(unsigned char c) {
  if (c >= '0' && c <= '9') return (int)(c - '0');
  if (c >= 'a' && c <= 'f') return (int)(c - 'a' + 10);
  return -1;
}

/* Decodes 2 * SIZE lowercase hex bytes at AT into OUT. Gives 1, else 0. */
static int hex_decode(const unsigned char *at, size_t size, unsigned char *out) {
  size_t i = 0;
  while (i < size) {
    int hi = hex_nibble(at[2 * i]);
    int lo = hex_nibble(at[2 * i + 1]);
    if (hi < 0 || lo < 0) return 0;
    out[i] = (unsigned char)((hi << 4) | lo);
    i++;
  }
  return 1;
}

/* Reads the last token of [START, *END), skipping trailing space and tab.
 * Moves *END to the start of the token. Gives 1, else 0 when none exists. */
static int line_rtoken(const unsigned char *start, unsigned char **end, FpName *token) {
  unsigned char *p = *end;
  unsigned char *tok_end;
  while (p > start && (p[-1] == ' ' || p[-1] == '\t')) p--;
  tok_end = p;
  while (p > start && p[-1] != ' ' && p[-1] != '\t') p--;
  token->at = p;
  token->size = (size_t)(tok_end - p);
  *end = p;
  return token->size > 0;
}

static const char *step_parse(const Engine *e, const Footprint *fp, unsigned char *at, unsigned char *end, uint64_t *words, Step *step) {
  Line line = {at, end};
  FpName name;
  FpName family;
  uint64_t i = 0;
  uint64_t count = 0;
  RunStop stop;
  char wname[256];
  unsigned char saved;
  int found;
  step->has_key = 0;
  step->kfunc = 0;
  step->msg = NULL;
  step->msg_len = 0;
  if (!line_token(&line, &name)) return "the line has no word";
  if (name.size <= 5 || memcmp(name.at, "step_", 5) != 0) return "the first word is not step_<Family>";
  if (memchr(name.at, 0, name.size) != NULL) return "the name has a byte 0";
  family.at = name.at + 5;
  family.size = name.size - 5;
  while (i < fp->family_count && !fp_same(fp->families[i].name, family)) i++;
  if (i == fp->family_count) return "the footprint has no record of the family";
  saved = line.at < line.end ? *line.at : 0;
  *line.at = 0;
  found = engine_find(e, (const char *)name.at, &step->func);
  if (line.at < line.end) *line.at = saved;
  if (line.at < line.end) line.at++;
  if (!found) return "the module does not export the step";
  step->family = &fp->families[i];
  step->field_count = engine_params(e, step->func);
  if (step->field_count != step->family->field_count) return "the parameter count of the export is not the field count of the record";
  if (family.size > sizeof wname - 11) return "the family name is too long for the witness export";
  memcpy(wname, "witnessOk_", 10);
  memcpy(wname + 10, family.at, family.size);
  wname[10 + family.size] = 0;
  step->witness = engine_find(e, wname, &step->wfunc);
  if (step->witness && engine_params(e, step->wfunc) <= step->field_count) return "the witness export takes no witness word";
  memcpy(wname, "keyOk_", 6);
  memcpy(wname + 6, family.at, family.size);
  wname[6 + family.size] = 0;
  step->has_key = engine_find(e, wname, &step->kfunc);
  if (step->has_key && engine_params(e, step->kfunc) != step->field_count + 6) return "the key export parameter count is not the field count plus 6";
  if (step->has_key) {
    unsigned char *rend = line.end;
    FpName sig_tok;
    FpName pk_tok;
    if (!line_rtoken(line.at, &rend, &sig_tok)) return "the signed step has no sig token";
    if (sig_tok.size != 4 + 2 * G2_BYTES || memcmp(sig_tok.at, "sig:", 4) != 0 || !hex_decode(sig_tok.at + 4, G2_BYTES, step->sig)) return "the sig token is not sig:<192 lower hex>";
    if (!line_rtoken(line.at, &rend, &pk_tok)) return "the signed step has no pk token";
    if (pk_tok.size != 3 + 2 * G1_BYTES || memcmp(pk_tok.at, "pk:", 3) != 0 || !hex_decode(pk_tok.at + 3, G1_BYTES, step->pk)) return "the pk token is not pk:<96 lower hex>";
    step->msg = at;
    step->msg_len = (size_t)((pk_tok.at + pk_tok.size) - at);
    line.end = rend;
  }
  stop = line_words(&line, words, &count);
  if (stop == RUN_BAD) return "a field is not a word";
  if (count != step->field_count) return "the count of the fields is not the parameter count of the export";
  if (!step_bounds(step->family, words)) return "a field word is above the bound of its type";
  step->fields = words;
  step->after_count = 0;
  step->after = words + count;
  if (stop == RUN_END) return step->witness ? "the step has no witness words after `|`" : NULL;
  stop = line_words(&line, words + count, &step->after_count);
  if (stop != RUN_END) return "a token after `|` is not a word";
  if (step->after_count == 0) return "no word after `|`";
  if (step->witness && step->after_count != engine_params(e, step->wfunc) - step->field_count) return "the count of the words after `|` is not the witness word count";
  return NULL;
}

/* The row of a line that is not good (Q-S10-17 (a)). The cause goes to
 * stderr with the line number. */
static void bad_line(unsigned long number, const char *cause) {
  puts("- rejected malformed");
  fprintf(stderr, "quotientd: line %lu: %s\n", number, cause);
}

/* An entry of the state: the space name, the key words and the value word
 * of one key. The space name is in the module. The key words are in a list
 * of the entry. */
typedef struct {
  FpName space;
  uint64_t key_count;
  uint64_t *keys;
  uint64_t value;
} StateEntry;

/* The state: a list of entries, empty at the start (Q-S10-16 (a)). ROOM is
 * the count of the entries that the list can hold. */
typedef struct {
  size_t count;
  size_t room;
  StateEntry *entries;
} State;

/* The key word of the operand O of a key pattern for the step S: the field
 * word at the position of a field (Q-S10-21 (a)), else the numeral (of a
 * def too, Q-S10-22 (a)). A key pattern has no operand of kind 3
 * (Q-S9-31 (a)). */
static uint64_t key_word(const FpOperand *o, const Step *s) {
  if (o->kind == FP_FIELD_A) return s->fields[o->pos];
  return o->nat;
}

/* 1 if ENTRY has the key of the pattern P for the step S (the same space
 * name and the same key words), else 0. */
static int entry_is(const StateEntry *entry, const FpPattern *p, const Step *s) {
  uint64_t k = 0;
  if (entry->key_count != p->arg_count || !fp_same(entry->space, p->space)) return 0;
  while (k < p->arg_count && entry->keys[k] == key_word(&p->args[k], s)) k++;
  return k == p->arg_count;
}

/* The entry of STATE with the key of the pattern P for the step S, or NULL
 * when the state has no such entry. */
static StateEntry *state_find(const State *state, const FpPattern *p, const Step *s) {
  size_t i = 0;
  while (i < state->count && !entry_is(&state->entries[i], p, s)) i++;
  return i < state->count ? &state->entries[i] : NULL;
}

/* The state value of the key of the pattern P for the step S: the value
 * word of its entry, or 0 when the state has no such entry. */
static uint64_t state_value(const State *state, const FpPattern *p, const Step *s) {
  const StateEntry *entry = state_find(state, p, s);
  return entry == NULL ? 0 : entry->value;
}

/* Writes VALUE as the state value of the key of the pattern P for the step
 * S: in its entry, or in a new entry at the end of the list. Gives 1, or 0
 * when the node has no memory. */
static int state_put(State *state, const FpPattern *p, const Step *s, uint64_t value) {
  StateEntry *entry = state_find(state, p, s);
  uint64_t k = 0;
  if (entry != NULL) {
    entry->value = value;
    return 1;
  }
  if (state->count == state->room) {
    StateEntry *more = NULL;
    size_t room = 16;
    if (state->room > ((size_t)-1) / (2 * sizeof *more)) return 0;
    if (state->room != 0) room = state->room * 2;
    more = realloc(state->entries, room * sizeof *more);
    if (more == NULL) return 0;
    state->entries = more;
    state->room = room;
  }
  entry = &state->entries[state->count];
  entry->space = p->space;
  entry->key_count = p->arg_count;
  entry->keys = calloc(p->arg_count == 0 ? 1 : (size_t)p->arg_count, sizeof *entry->keys);
  if (entry->keys == NULL) return 0;
  while (k < p->arg_count) {
    entry->keys[k] = key_word(&p->args[k], s);
    k++;
  }
  entry->value = value;
  state->count++;
  return 1;
}

/* Frees the lists of STATE. */
static void state_free(State *state) {
  size_t i = 0;
  while (i < state->count) {
    free(state->entries[i].keys);
    i++;
  }
  free(state->entries);
}

/* The poison word (as in test/nodetool.c): the node writes it in each
 * write word before the call. Store tracking distinguishes a set of this
 * value from an untouched write word. */
static const uint64_t POISON = 0xA5A5A5A5A5A5A5A5ULL;

/* The cause of a step with words that are not in the exported memory. */
static const char NO_WORDS[] = "the step words are not in the memory of the module";

/* The outcome of step_apply. */
typedef enum {
  APPLY_ROW, /* the step is applied: the row `applied` */
  APPLY_NOTHING, /* the step gives nothing: the row `nothing` */
  APPLY_BAD, /* the step is not good: the row of a bad line */
  APPLY_HOST, /* a host failure: no row */
  APPLY_WITNESS, /* the witness export gives 0: the row `- rejected badWitness` */
  APPLY_SIG, /* BLS Verify gives 0: the row `- rejected badSig` */
  APPLY_KEY /* the key export gives 0: the row `- rejected badKey` */
} Apply;

/* The rows of a run of a trace: ROWS_STEP, the row of each line (the verb
 * run); ROWS_NONE, no row (the verb query, Q-S10-31 (a)). */
typedef enum {
  ROWS_STEP,
  ROWS_NONE
} Rows;

/* The answer of the verb query (Q-S10-31 (a)): ANSWER_WORD, the word at
 * KEY; ANSWER_NOTHING, after a step that gives nothing or a reject. */
typedef enum {
  ANSWER_WORD,
  ANSWER_NOTHING
} Answer;

/* Gives the outcome A, with its cause TEXT in *CAUSE. */
static Apply apply_stop(Apply a, const char *text, const char **cause) {
  *cause = text;
  return a;
}

/* Writes WORD at AT: 8 bytes, little endian. */
static void word_bytes(unsigned char *at, uint64_t word) {
  unsigned b = 0;
  while (b < 8) {
    at[b] = (unsigned char)(word >> (8 * b));
    b++;
  }
}

/* Gives the txid of the step S in DIGEST (Q-S10-18 (a)): SHA-256 of the
 * family name bytes, one 0 byte, then each body field as an 8-byte
 * little-endian word in the export parameter order. The words after the
 * `|` are not an input. Gives 1, or 0 when the node has no memory. */
static int step_txid(const Step *s, unsigned char digest[32]) {
  size_t name = s->family->name.size;
  size_t size = name + 1 + 8 * (size_t)s->field_count;
  unsigned char *data = malloc(size);
  uint64_t i = 0;
  if (data == NULL) return 0;
  memcpy(data, s->family->name.at, name);
  data[name] = 0;
  while (i < s->field_count) {
    word_bytes(data + name + 1 + 8 * (size_t)i, s->fields[i]);
    i++;
  }
  sha256(data, size, digest);
  free(data);
  return 1;
}

/* Writes the words of the step S in the memory of the module before the
 * call: read word I at byte 8 I (the state value of read key I, and 0 for
 * a key that is not in STATE), then the poison word in each write word.
 * Gives 1, or 0 when a word is not in the exported memory. */
static int step_words(const State *state, Engine *e, const Step *s) {
  uint64_t reads = s->family->reads.count;
  uint64_t slots = reads + s->family->writes.count;
  uint64_t i = 0;
  while (i < slots) {
    uint64_t word = i < reads ? state_value(state, &s->family->reads.patterns[i], s) : POISON;
    if (!engine_put_word(e, 8 * i, word)) return 0;
    i++;
  }
  return 1;
}

/* Reads the write words of the step S into OUT after the call: write word
 * J is at byte 8 (R + J), with R the count of the read keys. Gives 1, or 0
 * when a word is not in the exported memory. */
static int step_out(const Engine *e, const Step *s, uint64_t *out) {
  uint64_t reads = s->family->reads.count;
  uint64_t j = 0;
  while (j < s->family->writes.count) {
    if (!engine_word(e, 8 * (reads + j), &out[j])) return 0;
    j++;
  }
  return 1;
}

/* Writes back the write words OUT of the step S to STATE: each word that
 * the guest stored becomes the value of its write key. Gives 1, or
 * 0 when the node has no memory. */
static int step_back(State *state, const Engine *e, const Step *s, const uint64_t *out) {
  uint64_t j = 0;
  while (j < s->family->writes.count) {
    if (engine_word_written(e, 8 * (s->family->reads.count + j)) && !state_put(state, &s->family->writes.patterns[j], s, out[j])) return 0;
    j++;
  }
  return 1;
}

/* Prints the row of the step S (Q-S10-17 (a)): the txid DIGEST as 64 hex
 * digits, then `nothing` for the flag 0, else `applied`, the flag and each
 * write word of OUT (`-` for a write with no guest store). */
static void step_row(const Engine *e, const Step *s, const unsigned char digest[32], uint64_t flag, const uint64_t *out) {
  uint64_t j = 0;
  unsigned b = 0;
  while (b < 32) {
    printf("%02x", digest[b]);
    b++;
  }
  if (flag == 0) {
    puts(" nothing");
    return;
  }
  printf(" applied %llu", (unsigned long long)flag);
  while (j < s->family->writes.count) {
    if (!engine_word_written(e, 8 * (s->family->reads.count + j))) fputs(" -", stdout);
    else printf(" %llu", (unsigned long long)out[j]);
    j++;
  }
  putchar('\n');
}

/* The witness test of the step S (S10 u8a2, Q-S10-56 (a)): the node calls
 * the witness export with the body fields and the witness words. The test
 * uses no state. Gives APPLY_ROW for a step with no witness and for a flag
 * of 1 or more. Gives APPLY_WITNESS and the *CAUSE for the flag 0. Gives
 * APPLY_BAD and the *CAUSE when the engine refuses the call. Gives
 * APPLY_HOST and the *CAUSE when the call has a host error. */
/* Reads 8 bytes at AT as one big-endian uint64_t word (Q-S10b-9 (a)). */
static uint64_t key_be_word(const unsigned char *at) {
  uint64_t w = 0;
  unsigned b = 0;
  while (b < 8) {
    w = (w << 8) | (uint64_t)at[b];
    b++;
  }
  return w;
}

/* The signature and key test of the step S (S10b u6, Q-S10b-2 (a),
 * Q-S10b-3 (a), Q-S10b-8 (a), Q-S10b-9 (a), Q-S10b-23 (a)): verifies the
 * BLS12-381 signature first, then calls keyOk_<Family>(F1..Fk, K1..K6). */
static Apply step_sig(Engine *e, const Step *s, const char **cause) {
  uint64_t *args = NULL;
  uint64_t flag = 0;
  uint64_t i = 0;
  EngineResult called;
  if (!s->has_key) return APPLY_ROW;
  if (!bls12381_verify(s->pk, s->msg, s->msg_len, s->sig)) {
    return apply_stop(APPLY_SIG, "the signature is not valid", cause);
  }
  if (s->field_count > ((size_t)-1) / sizeof *args - 6) {
    return apply_stop(APPLY_HOST, "no memory for the key call", cause);
  }
  args = malloc(((size_t)s->field_count + 6) * sizeof *args);
  if (args == NULL) return apply_stop(APPLY_HOST, "no memory for the key call", cause);
  while (i < s->field_count) {
    args[i] = s->fields[i];
    i++;
  }
  i = 0;
  while (i < 6) {
    args[s->field_count + i] = key_be_word(s->pk + 8 * i);
    i++;
  }
  called = engine_call(e, s->kfunc, args, (unsigned)(s->field_count + 6), &flag);
  free(args);
  if (called == ENGINE_REFUSE) return apply_stop(APPLY_BAD, engine_message(e), cause);
  if (called == ENGINE_HOST) return apply_stop(APPLY_HOST, engine_message(e), cause);
  if (flag == 0) return apply_stop(APPLY_KEY, "the key export gives 0", cause);
  return APPLY_ROW;
}

static Apply step_witness(Engine *e, const Step *s, const char **cause) {
  uint64_t flag = 0;
  EngineResult called;
  if (!s->witness) return APPLY_ROW;
  called = engine_call(e, s->wfunc, s->fields, (unsigned)(s->field_count + s->after_count), &flag);
  if (called == ENGINE_REFUSE) return apply_stop(APPLY_BAD, engine_message(e), cause);
  if (called == ENGINE_HOST) return apply_stop(APPLY_HOST, engine_message(e), cause);
  if (flag == 0) return apply_stop(APPLY_WITNESS, "the witness export gives 0", cause);
  return APPLY_ROW;
}

/* The call of the step S, with the txid in DIGEST and the room for the
 * write words in OUT: the words in the memory, the call of the export with
 * the body fields, then the write back and the row. The outcomes are those
 * of step_apply. */
static Apply step_call(State *state, Engine *e, const Step *s, const unsigned char digest[32], uint64_t *out, Rows rows, const char **cause) {
  uint64_t flag = 0;
  EngineResult called;
  Apply tested = step_sig(e, s, cause);
  if (tested != APPLY_ROW) return tested;
  tested = step_witness(e, s, cause);
  if (tested != APPLY_ROW) return tested;
  if (!step_words(state, e, s)) return apply_stop(APPLY_BAD, NO_WORDS, cause);
  called = engine_call(e, s->func, s->fields, (unsigned)s->field_count, &flag);
  if (called == ENGINE_REFUSE) return apply_stop(APPLY_BAD, engine_message(e), cause);
  if (called == ENGINE_HOST) return apply_stop(APPLY_HOST, engine_message(e), cause);
  if (!step_out(e, s, out)) return apply_stop(APPLY_BAD, NO_WORDS, cause);
  if (flag != 0 && !step_back(state, e, s, out)) return apply_stop(APPLY_HOST, "no memory for the state", cause);
  if (rows == ROWS_STEP) step_row(e, s, digest, flag, out);
  return flag == 0 ? APPLY_NOTHING : APPLY_ROW;
}

/* Takes the good step S to STATE (S10 u4b part 3). The node writes the
 * read words and the poison words in the memory of the module and calls
 * the export with the body fields. The flag 0 gives the row `nothing` and
 * no write back. A flag of 1 or more gives the write back, then the row
 * `applied`. Gives APPLY_ROW, or APPLY_NOTHING for the flag 0 (ROWS_NONE: no row). Gives APPLY_BAD and the *CAUSE
 * when the step words are not in the exported memory or when the engine
 * refuses the call. Gives APPLY_HOST and the *CAUSE when the node has no
 * memory or when the call has a host error. */
static Apply step_apply(State *state, Engine *e, const Step *s, Rows rows, const char **cause) {
  unsigned char digest[32];
  uint64_t *out = NULL;
  Apply result;
  if (!step_txid(s, digest)) return apply_stop(APPLY_HOST, "no memory for the txid", cause);
  out = calloc((size_t)s->family->writes.count + 1, sizeof *out);
  if (out == NULL) return apply_stop(APPLY_HOST, "no memory for the write words", cause);
  result = step_call(state, e, s, digest, out, rows, cause);
  free(out);
  return result;
}

/* Reads the TRACE at PATH, parses each line and takes each good step to
 * STATE. With ROWS_STEP each line gives its row (a line that is not good
 * gives the row of a bad line); with ROWS_NONE no line gives a row. A step
 * that gives nothing or a reject sets *ANSWER to ANSWER_NOTHING. The run
 * continues with the next line. Gives the exit status: 0, or 1 after a
 * host failure (the message on stderr, no row). */
static int run_trace(Engine *e, const Footprint *fp, const char *path, Rows rows, State *state, Answer *answer) {
  unsigned char *bytes = NULL;
  size_t size = 0;
  uint64_t *words = NULL;
  unsigned char *at = NULL;
  unsigned long number = 1;
  int status = 0;
  if (!read_file(path, &bytes, &size)) {
    fprintf(stderr, "quotientd: cannot read %s\n", path);
    return 1;
  }
  words = calloc(size / 2 + 1, sizeof *words);
  if (words == NULL) {
    free(bytes);
    return host_failure("no memory for the trace");
  }
  at = bytes;
  while (status == 0 && at < bytes + size) {
    Step step;
    Apply applied = APPLY_BAD;
    const char *cause;
    unsigned char *end = memchr(at, '\n', (size_t)(bytes + size - at));
    if (end == NULL) end = bytes + size;
    cause = step_parse(e, fp, at, end, words, &step);
    if (cause == NULL) applied = step_apply(state, e, &step, rows, &cause);
    if (applied == APPLY_BAD && rows == ROWS_STEP) bad_line(number, cause);
    if (applied == APPLY_SIG && rows == ROWS_STEP) puts("- rejected badSig");
    if (applied == APPLY_KEY && rows == ROWS_STEP) puts("- rejected badKey");
    if (applied == APPLY_WITNESS && rows == ROWS_STEP) puts("- rejected badWitness");
    if (applied == APPLY_BAD || applied == APPLY_NOTHING || applied == APPLY_WITNESS || applied == APPLY_SIG || applied == APPLY_KEY) *answer = ANSWER_NOTHING;
    if (applied == APPLY_HOST) status = host_failure(cause);
    at = end < bytes + size ? end + 1 : end;
    number++;
  }
  free(words);
  free(bytes);
  return status;
}

/* The FpName of the C string TEXT. */
static FpName arg_name(const char *text) {
  FpName name;
  name.at = (const unsigned char *)text;
  name.size = strlen(text);
  return name;
}

/* The verb run: run_trace with ROWS_STEP and an empty state. */
static int run_rows(Engine *e, const Footprint *fp, const char *path) {
  State state = {0, 0, NULL};
  Answer answer = ANSWER_WORD;
  int status = run_trace(e, fp, path, ROWS_STEP, &state, &answer);
  state_free(&state);
  return status;
}

/* 1 if ENTRY has the space SPACE and the COUNT key words KEYS, else 0. */
static int entry_has(const StateEntry *entry, FpName space, const uint64_t *keys, uint64_t count) {
  uint64_t k = 0;
  if (entry->key_count != count || !fp_same(entry->space, space)) return 0;
  while (k < count && entry->keys[k] == keys[k]) k++;
  return k == count;
}

/* The verb query (Q-S10-31 (a), Q-S10-34 (a)): KEY is the COUNT words of
 * ARGS, the space name and then the key words. The node takes the TRACE at
 * PATH to an empty state with no step row and prints 1 row: the word at
 * KEY (an absent key reads 0, Q-S10-16 (a)), or `nothing` after a step
 * that gives nothing or a reject. A key word that is not a word gives 1
 * stderr line, no row and the exit status 1. */
static int run_query(Engine *e, const Footprint *fp, const char *path, int count, char **args) {
  State state = {0, 0, NULL};
  Answer answer = ANSWER_WORD;
  uint64_t *keys = calloc((size_t)count, sizeof *keys);
  int k = 1;
  int status = 0;
  size_t i = 0;
  if (keys == NULL) return host_failure("no memory for the key");
  while (k < count && line_word(arg_name(args[k]), &keys[k - 1])) k++;
  if (k < count) {
    fprintf(stderr, "quotientd: the key word %s is not a word\n", args[k]);
    free(keys);
    return 1;
  }
  status = run_trace(e, fp, path, ROWS_NONE, &state, &answer);
  while (status == 0 && i < state.count && !entry_has(&state.entries[i], arg_name(args[0]), keys, (uint64_t)(count - 1))) i++;
  if (status == 0 && answer == ANSWER_NOTHING) puts("nothing");
  if (status == 0 && answer == ANSWER_WORD) printf("%llu\n", i < state.count ? (unsigned long long)state.entries[i].value : 0ULL);
  state_free(&state);
  free(keys);
  return status;
}

/* The word of the operand O of a row of the Ind matrix for the steps A and
 * B: the field word of B for a kind 3 operand, else the word that key_word
 * gives for A (the field word of A, a numeral, the numeral of a def). */
static uint64_t pair_word(const FpOperand *o, const Step *a, const Step *b) {
  if (o->kind == FP_FIELD_B) return b->fields[o->pos];
  return key_word(o, a);
}

/* 1 if the clause C holds for the steps A and B (one literal or more has 2
 * different words: `Key` equality, PLAN line 327), else 0. */
static int clause_holds(const FpClause *c, const Step *a, const Step *b) {
  uint64_t i = 0;
  while (i < c->lit_count && pair_word(&c->lits[i].left, a, b) == pair_word(&c->lits[i].right, a, b)) i++;
  return i < c->lit_count;
}

/* The row of FP for the family indexes A and B, or NULL when the matrix
 * has no such row. */
static const FpRow *pair_row(const Footprint *fp, uint64_t a, uint64_t b) {
  uint64_t i = 0;
  while (i < fp->row_count && (fp->rows[i].a != a || fp->rows[i].b != b)) i++;
  return i < fp->row_count ? &fp->rows[i] : NULL;
}

/* 1 if the steps X and Y are independent, else 0 (PLAN line 327). The row
 * lookup is by the 2 family indexes; the sides swap when the index of X is
 * larger. An ind-if row gives 1 when each clause holds. A pair with no row
 * gives 0. */
static int pair_ind(const Footprint *fp, const Step *x, const Step *y) {
  uint64_t ix = (uint64_t)(x->family - fp->families);
  uint64_t iy = (uint64_t)(y->family - fp->families);
  const Step *a = ix <= iy ? x : y;
  const Step *b = ix <= iy ? y : x;
  const FpRow *row = pair_row(fp, ix <= iy ? ix : iy, ix <= iy ? iy : ix);
  uint64_t i = 0;
  if (row == NULL) return 0;
  switch (row->verdict) {
  case FP_IND:
    return 1;
  case FP_DEP:
    return 0;
  case FP_IND_IF:
    break;
  }
  while (i < row->clause_count && clause_holds(&row->clauses[i], a, b)) i++;
  return i == row->clause_count;
}

/* Prints the txid DIGEST as 64 hex digits (Q-S10-18 (a)). */
static void txid_print(const unsigned char digest[32]) {
  unsigned b = 0;
  while (b < 32) {
    printf("%02x", digest[b]);
    b++;
  }
}

/* Prints the row of the pair of the steps X and Y (Q-S10-20 (a)); X is the
 * first line. MARK_X and MARK_Y are APPLY_ROW for a good line. A pair with
 * a line that is not good (APPLY_BAD) gives `- rejected malformed`. If no
 * line is bad, a pair with a bad witness line (APPLY_WITNESS) gives
 * `- rejected badWitness` (S10 u8a2, Q-S10-57 (a)). Gives the exit status:
 * 0, or 1 after a host failure. */
static int pair_print(const Footprint *fp, const Step *x, Apply mark_x, const Step *y, Apply mark_y) {
  unsigned char dx[32];
  unsigned char dy[32];
  if (mark_x == APPLY_BAD || mark_y == APPLY_BAD) {
    puts("- rejected malformed");
    return 0;
  }
  if (mark_x == APPLY_SIG || mark_y == APPLY_SIG) {
    puts("- rejected badSig");
    return 0;
  }
  if (mark_x == APPLY_KEY || mark_y == APPLY_KEY) {
    puts("- rejected badKey");
    return 0;
  }
  if (mark_x == APPLY_WITNESS || mark_y == APPLY_WITNESS) {
    puts("- rejected badWitness");
    return 0;
  }
  if (!step_txid(x, dx) || !step_txid(y, dy)) return host_failure("no memory for the txid");
  txid_print(dx);
  putchar(' ');
  txid_print(dy);
  puts(pair_ind(fp, x, y) ? " ind" : " dep");
  return 0;
}

/* The verb `ind` (Q-S10-20 (a)). Reads the TRACE at PATH and parses each
 * line as run_trace does, with no state and no step call. A good line with
 * a witness gets the witness test (step_witness; S10 u8a2, Q-S10-56 (a)).
 * Each pair of adjacent lines gives one row (pair_print). The cause of a
 * line that is not good goes to stderr one time, with the line number. A
 * bad witness line gives no stderr line (Q-S10-58 (a)). Gives the exit
 * status: 0, or 1 after a host failure (the message on stderr, no row). */
static int run_pairs(Engine *e, const Footprint *fp, const char *path) {
  unsigned char *bytes = NULL;
  size_t size = 0;
  size_t room = 0;
  uint64_t *words = NULL;
  unsigned char *at = NULL;
  unsigned long number = 1;
  Step steps[2];
  const char *causes[2] = {NULL, NULL};
  Apply marks[2] = {APPLY_ROW, APPLY_ROW};
  int status = 0;
  memset(steps, 0, sizeof steps);
  if (!read_file(path, &bytes, &size)) {
    fprintf(stderr, "quotientd: cannot read %s\n", path);
    return 1;
  }
  room = size / 2 + 1;
  words = calloc(2 * room, sizeof *words);
  if (words == NULL) {
    free(bytes);
    return host_failure("no memory for the trace");
  }
  at = bytes;
  while (status == 0 && at < bytes + size) {
    unsigned side = (unsigned)(number % 2);
    unsigned char *end = memchr(at, '\n', (size_t)(bytes + size - at));
    if (end == NULL) end = bytes + size;
    causes[side] = step_parse(e, fp, at, end, words + side * room, &steps[side]);
    marks[side] = causes[side] == NULL ? step_sig(e, &steps[side], &causes[side]) : APPLY_BAD;
    if (marks[side] == APPLY_ROW) marks[side] = step_witness(e, &steps[side], &causes[side]);
    if (marks[side] == APPLY_BAD) fprintf(stderr, "quotientd: line %lu: %s\n", number, causes[side]);
    if (marks[side] == APPLY_HOST) status = host_failure(causes[side]);
    if (status == 0 && number > 1) status = pair_print(fp, &steps[1 - side], marks[1 - side], &steps[side], marks[side]);
    at = end < bytes + size ? end + 1 : end;
    number++;
  }
  free(words);
  free(bytes);
  return status;
}

/* A row of the verb merge (Q-S10-30 (a)): the txid of a POOL line and the
 * bytes of the line. */
typedef struct {
  unsigned char txid[32];
  const unsigned char *line;
  size_t size;
} MergeRow;

/* The order of the merge rows X and Y: by the txid, then by the line bytes,
 * so the least line of a txid comes first (Q-S10-30 (a)). */
static int merge_order(const void *x, const void *y) {
  const MergeRow *a = x;
  const MergeRow *b = y;
  size_t least = a->size < b->size ? a->size : b->size;
  int order = memcmp(a->txid, b->txid, 32);
  if (order == 0) order = memcmp(a->line, b->line, least);
  if (order == 0) order = (a->size > b->size) - (a->size < b->size);
  return order;
}

/* The row of the merge row R: the txid in hex, a space, the line. */
static void merge_print(const MergeRow *r) {
  unsigned b = 0;
  while (b < 32) {
    printf("%02x", r->txid[b]);
    b++;
  }
  putchar(' ');
  fwrite(r->line, 1, r->size, stdout);
  putchar('\n');
}

/* Adds a row to ROWS for each line of the POOL file PATH. BYTES holds the
 * file for the parse, TEXT holds a copy that the parse does not change.
 * A line that step_parse rejects gives 1 stderr line (the file, the line
 * number, the cause) and status 1 (Q-S10-33 (a)). */
static int pool_rows(Engine *e, const Footprint *fp, const char *path, unsigned char *bytes, const unsigned char *text, size_t size, uint64_t *words, MergeRow *rows, size_t *count, int *bad_sig, int *bad_key) {
  unsigned char *at = bytes;
  unsigned long number = 1;
  int status = 0;
  while (status == 0 && at < bytes + size) {
    Step step;
    Apply tested = APPLY_ROW;
    const char *cause;
    unsigned char *end = memchr(at, '\n', (size_t)(bytes + size - at));
    if (end == NULL) end = bytes + size;
    cause = step_parse(e, fp, at, end, words, &step);
    if (cause != NULL) {
      fprintf(stderr, "quotientd: %s: line %lu: %s\n", path, number, cause);
      status = 1;
    }
    if (status == 0) tested = step_sig(e, &step, &cause);
    if (status == 0 && tested == APPLY_BAD) {
      fprintf(stderr, "quotientd: %s: line %lu: %s\n", path, number, cause);
      status = 1;
    }
    if (status == 0 && tested == APPLY_HOST) status = host_failure(cause);
    if (status == 0 && tested == APPLY_SIG) *bad_sig = 1;
    if (status == 0 && tested == APPLY_KEY) *bad_key = 1;
    if (status == 0 && !*bad_sig && !*bad_key && !step_txid(&step, rows[*count].txid)) status = host_failure("no memory for the txid");
    if (status == 0 && !*bad_sig && !*bad_key) {
      rows[*count].line = text + (at - bytes);
      rows[*count].size = (size_t)(end - at);
      *count += 1;
    }
    at = end < bytes + size ? end + 1 : end;
    number++;
  }
  return status;
}

/* The verb merge (Q-S10-30 (a)): one row `TXID LINE` for each distinct
 * txid of the lines of the 2 POOL files, in the order of the txid. For a
 * repeated txid the row has the least line in byte order, so the 2 orders
 * of the files give the same bytes. A bad line gives no rows. */
static int run_merge(Engine *e, const Footprint *fp, char **paths) {
  unsigned char *bytes[2] = {NULL, NULL};
  unsigned char *text[2] = {NULL, NULL};
  size_t sizes[2] = {0, 0};
  MergeRow *rows = NULL;
  uint64_t *words = NULL;
  size_t count = 0;
  size_t i = 0;
  unsigned side = 0;
  int status = 0;
  int bad_sig = 0;
  int bad_key = 0;
  while (status == 0 && side < 2) {
    if (!read_file(paths[side], &bytes[side], &sizes[side])) {
      fprintf(stderr, "quotientd: cannot read %s\n", paths[side]);
      status = 1;
    }
    side++;
  }
  side = 0;
  while (status == 0 && side < 2) {
    text[side] = malloc(sizes[side] + 1);
    if (text[side] == NULL) status = host_failure("no memory for the pools");
    if (status == 0) memcpy(text[side], bytes[side], sizes[side]);
    side++;
  }
  if (status == 0) {
    rows = calloc(sizes[0] + sizes[1] + 2, sizeof *rows);
    words = calloc((sizes[0] > sizes[1] ? sizes[0] : sizes[1]) / 2 + 1, sizeof *words);
    if (rows == NULL || words == NULL) status = host_failure("no memory for the pools");
  }
  side = 0;
  while (status == 0 && side < 2) {
    status = pool_rows(e, fp, paths[side], bytes[side], text[side], sizes[side], words, rows, &count, &bad_sig, &bad_key);
    side++;
  }
  if (status == 0 && bad_sig) {
    puts("- rejected badSig");
  } else if (status == 0 && bad_key) {
    puts("- rejected badKey");
  } else {
    if (status == 0) qsort(rows, count, sizeof *rows, merge_order);
    while (status == 0 && i < count) {
      if (i == 0 || memcmp(rows[i].txid, rows[i - 1].txid, 32) != 0) merge_print(&rows[i]);
      i++;
    }
  }
  side = 0;
  while (side < 2) {
    free(text[side]);
    free(bytes[side]);
    side++;
  }
  free(words);
  free(rows);
  return status;
}

int main(int argc, char **argv) {
  static Engine e;
  static Footprint fp;
  FpIn in = {NULL, NULL, 1, 0, NULL};
  unsigned char *bytes = NULL;
  size_t size = 0;
  EngineResult loaded;
  int status;
  int merge = argc == 5 && strcmp(argv[1], "merge") == 0;
  int query = argc >= 5 && strcmp(argv[1], "query") == 0;
  if (!merge && !query && (argc != 4 || (strcmp(argv[1], "run") != 0 && strcmp(argv[1], "ind") != 0))) return usage();
  if (!read_file(argv[2], &bytes, &size)) {
    fprintf(stderr, "quotientd: cannot read %s\n", argv[2]);
    return 1;
  }
  loaded = engine_load(&e, bytes, size);
  if (loaded != ENGINE_OK) {
    status = loaded == ENGINE_HOST ? host_failure(engine_message(&e)) : malformed(engine_message(&e));
    free(bytes);
    return status;
  }
  status = load_footprint(&e, &in, &fp);
  if (status == 0 && merge) status = run_merge(&e, &fp, argv + 3);
  if (status == 0 && query) status = run_query(&e, &fp, argv[3], argc - 4, argv + 4);
  if (status == 0 && !merge && !query) status = strcmp(argv[1], "ind") == 0 ? run_pairs(&e, &fp, argv[3]) : run_rows(&e, &fp, argv[3]);
  fp_free(&in);
  engine_free(&e);
  free(bytes);
  return status;
}
