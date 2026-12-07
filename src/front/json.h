/* Compact JSON builder and the T3 program report (S11 u2). SHARED by the tcc
   kits. */
#ifndef QUOTIENT_FRONT_JSON_H
#define QUOTIENT_FRONT_JSON_H

#include "front/check.h"
#include "front/core.h"

typedef struct {
  Arena *arena;
  Diag *diag;
  const char *def;
  char *data;
  size_t len;
  size_t cap;
} Out;

void out_init(Out *out, Arena *arena, Diag *diag, const char *def);
int put(Out *out, const char *bytes, size_t len);
int put_text(Out *out, const char *text);
int put_format(Out *out, const char *fmt, ...);
int put_string(Out *out, const char *text);

/* 1 when clause C of ROW is equal to an earlier clause of ROW (the print of
   the Ind matrix, the footprint section and the JSON report give each clause
   once). */
int ind_clause_seen(const IndRow *row, uint32_t c);

/* Marks in SEEN (m->def_count + 1 bytes) each definition that T reaches
   through CORE_GLOBAL, and each OP_AXIOM row that a readback embeds. The
   check --json axioms and the report assumptions use it (S11 u3). */
void core_reach(const Machine *m, const Core *t, unsigned char *seen);

/* Writes the v1 JSON report of M and DECLS (source path FILE) as one compact
   line with no trailing newline. Returns 1, or 0 after a diagnostic. */
int report_json(const Machine *m, const DeclList *decls, const char *file, Out *out);

/* Writes the v1 line of `langc check --json` (S13 u3, Q-S13-2 (a) and
   Q-S13-3 (a)) as one compact line with no trailing newline. M is the
   checked machine after a pass, or NULL after a refusal. DIAG is the failure
   of a refusal, and FILE is the path of its spans. Returns 1, or 0 after a
   diagnostic in the sink of OUT. */
int check_json_write(const Machine *m, const char *file, const Diag *diag, const CheckProgress *progress, Out *out);

#endif
