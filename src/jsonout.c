/* The JSON string writer. See jsonout.h. */
#include "jsonout.h"

/* The byte count of the UTF-8 scalar at TEXT, or 0 when the bytes are not
   one: utf8_char_size of src/jsonin.c, static here. */
static size_t utf8_char_size(const char *text, size_t len) {
  unsigned char c;
  unsigned char next;
  size_t width;
  size_t i;
  if (len == 0)
    return 0;
  c = (unsigned char)text[0];
  width = c < 0x80 ? 1 : c >= 0xc2 && c <= 0xdf ? 2 : c >= 0xe0 && c <= 0xef ? 3 : c >= 0xf0 && c <= 0xf4 ? 4 : 0;
  if (width == 0 || width > len)
    return 0;
  for (i = 1; i < width; i++)
    if (((unsigned char)text[i] & 0xc0) != 0x80)
      return 0;
  next = width >= 3 ? (unsigned char)text[1] : 0u;
  if (width >= 3 &&((c == 0xe0 && next < 0xa0) || (c == 0xed && next >= 0xa0) || (c == 0xf0 && next < 0x90) ||
                     (c == 0xf4 && next >= 0x90)))
    return 0;
  return width;
}

/* One byte of a JSON string of json_string_n. */
static void put_char(unsigned char c, FILE *file) {
  const char *escape = c == '"' ? "\\\"" : c == '\\' ? "\\\\" : c == '\n' ? "\\n" : c == '\t' ? "\\t" : NULL;
  if (escape != NULL) {
    fputs(escape, file);
    return;
  }
  if (c < 0x20u) {
    fprintf(file, "\\u%04x", (unsigned)c);
    return;
  }
  fputc(c, file);
}

void json_string_n(const char *text, size_t len, FILE *file) {
  size_t pos;
  size_t width;
  size_t i;
  fputc('"', file);
  for (pos = 0; pos < len; pos += width == 0 ? 1u : width) {
    width = utf8_char_size(text + pos, len - pos);
    /* Paths and truncated diagnostic buffers can hold invalid bytes. */
    if (width == 0)
      fputs("\\ufffd", file);
    for (i = 0; i < width; i++)
      put_char((unsigned char)text[pos + i], file);
  }
  fputc('"', file);
}
