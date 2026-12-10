/* The circuit emitter of `langc circuit` (S17 u2). Emits the words format
   shared by halo2print, plonky3print and llzkprint. */
#ifndef LANG_CIRCUIT_H
#define LANG_CIRCUIT_H

#include <stdint.h>
#include <stdio.h>

#include "front/core.h"
#include "ir.h"

typedef enum {
  CIRCUIT_FIELD_BN254,
  CIRCUIT_FIELD_BABYBEAR
} CircuitField;

#define CIRCUIT_ENTRY_BOUND_DEFAULT 4u
#define CIRCUIT_ENTRY_BOUND_MAX 64u

typedef struct {
  CircuitField field;
  uint32_t entries;         /* 1..CIRCUIT_ENTRY_BOUND_MAX (default 4) */
  const char *step_family;  /* NULL when --step is absent */
  const char *witness_path; /* NULL when --witness is absent */
  const char *compose_def;  /* NULL when --compose is absent */
} CircuitOpts;

/* Emits the step-relation circuit of PROG to OUT. With a witness path, the
   inputs block and the witness block follow the circuit block on the same
   line. Returns 1, or 0 after a diagnostic on M->diag (REFUSE_CIRCUIT,
   REFUSE_WITNESS, OOM or IO; 0 stdout bytes on any refusal). */
int circuit_emit_program(Machine *m, const DeclList *decls, const IrProgram *prog, const CircuitOpts *opts, FILE *out);

/* Emits the compose aggregation record of OPTS->compose_def to OUT. Returns 1,
   or 0 after a diagnostic on M->diag (REFUSE_CIRCUIT, OOM or IO; 0 stdout
   bytes on any refusal). */
int circuit_emit_compose(Machine *m, const DeclList *decls, const CircuitOpts *opts, FILE *out);

#endif
