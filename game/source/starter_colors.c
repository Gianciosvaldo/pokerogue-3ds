/* The tints of a starter's candy (see starter_colors.h). */
#include "starter_colors.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pak.h"

#define WHITE 0xFFFFFFu

/* rgbHexToRgba: exactly six hex digits (hexRegex has no '#'); anything else is "000000" */
static uint32_t hex_color(const char* s, size_t n) {
  if (n > 6) return 0;   /* a shorter one is stopped by its own closing quote below (it is no hex digit) */
  for (size_t i = 0; i < 6; i++)
    if (!isxdigit((unsigned char)s[i])) return 0;
  char t[7] = {0};
  memcpy(t, s, 6);
  return (uint32_t)strtoul(t, NULL, 16);
}

/* a small reader for the one shape the file has, {"<id>": ["<candy>", "<overlay>"], ...}: it reads the entries in order and stops at the first that is not
 * of that shape (then the species is "not listed") */
typedef struct {
  const char* p;
  const char* end;
} cursor;

static void skip_ws(cursor* c) {
  while (c->p < c->end && isspace((unsigned char)*c->p)) c->p++;
}
static bool eat(cursor* c, char ch) {
  skip_ws(c);
  if (c->p < c->end && *c->p == ch) {
    c->p++;
    return true;
  }
  return false;
}
/* a "string" with no escapes worth the name (a backslash skips the character after it); the text between the quotes */
static bool read_string(cursor* c, const char** s, size_t* n) {
  skip_ws(c);
  if (c->p >= c->end || *c->p != '"') return false;
  const char* start = ++c->p;
  while (c->p < c->end && *c->p != '"') c->p += (*c->p == '\\' && c->p + 1 < c->end) ? 2 : 1;
  if (c->p >= c->end) return false;
  *s = start;
  *n = (size_t)(c->p - start);
  c->p++;
  return true;
}

bool starter_colors_parse(const char* json, size_t len, int species_id, uint32_t* candy, uint32_t* overlay) {
  if (!json) return false;
  char want[16];
  const size_t want_n = (size_t)snprintf(want, sizeof want, "%d", species_id);
  cursor c = {json, json + len};
  if (!eat(&c, '{')) return false;
  for (;;) {
    const char *key, *a, *b;
    size_t key_n, a_n, b_n;
    if (!read_string(&c, &key, &key_n) || !eat(&c, ':') || !eat(&c, '[')) return false;
    if (!read_string(&c, &a, &a_n) || !eat(&c, ',') || !read_string(&c, &b, &b_n)) return false;
    while (eat(&c, ',')) {   /* a pair is all upstream reads; more would be ignored */
      const char* extra;
      size_t extra_n;
      if (!read_string(&c, &extra, &extra_n)) return false;
    }
    if (!eat(&c, ']')) return false;
    if (key_n == want_n && !memcmp(key, want, want_n)) {
      *candy = hex_color(a, a_n);
      *overlay = hex_color(b, b_n);
      return true;
    }
    if (!eat(&c, ',')) return false;   /* the closing brace (or anything else): no more entries */
  }
}

void starter_colors(int species_id, uint32_t* candy, uint32_t* overlay) {
  size_t len = 0;
  char* data = pak_read("starter-colors.json", &len);
  const bool ok = starter_colors_parse(data, len, species_id, candy, overlay);
  free(data);
  if (!ok) *candy = *overlay = WHITE;
}
