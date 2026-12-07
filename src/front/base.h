/* Arena allocation and the diagnostic sink. SHARED by the tcc kits. */
#ifndef LANG_FRONT_BASE_H
#define LANG_FRONT_BASE_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct ArenaChunk ArenaChunk;

/* Every compiler object lives in one arena. The arena frees all at once. */
typedef struct {
  ArenaChunk *head;
  size_t used_bytes;
  size_t limit_bytes;
} Arena;

void arena_init(Arena *arena, size_t limit_bytes);
/* Returns zeroed memory, or NULL when the limit is reached. */
void *arena_alloc(Arena *arena, size_t size);
char *arena_strndup(Arena *arena, const char *text, size_t len);
void arena_release(Arena *arena);

/* A source span (S13): 1-based lines and byte columns. END_COL is
   exclusive. LINE is 0 when no source position applies. */
typedef struct {
  int line;
  int col;
  int end_line;
  int end_col;
} Span;

Span span_make(int line, int col, int end_line, int end_col);

/* The first failure wins. Later failures do not overwrite it. */
typedef struct {
  int set;
  const char *code;
  char def[64];
  char msg[512];
  Span span;     /* the source span of the failure (S13) */
  int fix_set;   /* 1 when FIX_SPAN and FIX go with the failure */
  int fix_next;  /* 1 after diag_fix, until the next failure */
  Span fix_span; /* the bytes that FIX replaces */
  char fix[256]; /* the replacement text; "" deletes the span */
} Diag;

void diag_init(Diag *diag);
/* Records the failure and returns 0, so a caller can write
   `return diag_fail(...)`. DEF is NULL when no definition applies. */
int diag_fail(Diag *diag, const char *code, const char *def, const char *fmt, ...);
/* As diag_fail, with the source span SPAN (S13). */
int diag_fail_at(Diag *diag, Span span, const char *code, const char *def, const char *fmt, ...);
/* Gives the next failure a fix (S13): TEXT replaces SPAN. No effect after
   a failure, or when TEXT is NULL. */
void diag_fix(Diag *diag, Span span, const char *text);
/* Prints `langc: CODE: DEF: message`. */
void diag_print(const Diag *diag, FILE *out);

#endif
