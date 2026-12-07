/* The JSON string writer of the `langc mcp` replies (S14 u2, Q-S14-6 (a)):
   json_string_n of permit-lang 279f3c2 src/jsonout.c. The writers of
   `langc report` and `langc check --json` are in src/front/json.c and do
   not change. */
#ifndef QUOTIENT_JSONOUT_H
#define QUOTIENT_JSONOUT_H

#include <stddef.h>
#include <stdio.h>

/* Writes the LEN bytes of TEXT to FILE as a JSON string: the quote, the
   backslash, the newline and the tab get a short escape, each other byte
   below 0x20 gets a 4-digit hex escape, each byte that does not start a
   UTF-8 scalar gets the escape of U+FFFD, and each other byte is written
   as it is. */
void json_string_n(const char *text, size_t len, FILE *file);

#endif
