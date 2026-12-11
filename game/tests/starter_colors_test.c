/* starter_colors_test: the starters' candy tints (source/starter_colors.c), upstream's getStarterColors over starter-colors.json.
 *
 *   make starter_colors_test && build/starter_colors_test [starter-colors.json list.txt]
 *
 * Checks: the reader over files of the shape upstream's is ({"<species id>": ["<candy>", "<overlay>"], ...}, six hex digits each) written compact, spread over
 * lines, with extra spaces and with a third string in a pair; an id only matches the whole key (1 is not 10 or 100 or 21, and 10 is not 1); the first, the
 * middle and the last entries; a string that is not exactly six hex digits (a '#', seven digits, a letter outside a-f, empty) is black as upstream's rgbHexToRgba
 * reads it; a species the file does not list, an empty or damaged file and no file at all leave the two as they were (the parser) or make them white (the lookup
 * the bar uses); the lookup asks data.pak for "starter-colors.json" and lets the text go.
 * With the file's path and a list made from it (one line "id candy overlay" for each entry, e.g. python3 -c 'import json,sys; [print(k, *v) for k, v in json.load(open(sys.argv[1])).items()]' starter-colors.json > list.txt)
 * it also checks every starter of the real file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "starter_colors.h"

static int checks, failed;
#define CHECK(cond, ...)                               \
  do {                                                 \
    checks++;                                          \
    if (!(cond)) {                                     \
      failed++;                                        \
      if (failed < 40) {                               \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__);                           \
        printf("\n");                                  \
      }                                                \
    }                                                  \
  } while (0)

/* the pak: one file, which the test sets */
static const char* g_file;
static int n_reads, n_freed_ok;
static char g_key[64];
void* pak_read(const char* key, size_t* len) {
  n_reads++;
  snprintf(g_key, sizeof g_key, "%s", key);
  if (!g_file) return NULL;
  const size_t n = strlen(g_file);
  char* p = malloc(n);   /* not terminated: the reader is given the length */
  memcpy(p, g_file, n);
  *len = n;
  return p;
}

static bool lookup(const char* json, int id, uint32_t* a, uint32_t* b) { return starter_colors_parse(json, strlen(json), id, a, b); }

int main(int argc, char** argv) {
  uint32_t a, b;
  const char* compact = "{\"1\":[\"463b38\",\"7dc084\"],\"4\":[\"16181e\",\"e7803d\"],\"10\":[\"4e9c44\",\"e4ad77\"],\"100\":[\"112233\",\"445566\"],\"21\":[\"A7563A\",\"f7bd93\"],\"8901\":[\"abcdef\",\"012345\"]}";
  /* each entry, the first, the middle and the last */
  a = b = 0;
  CHECK(lookup(compact, 1, &a, &b) && a == 0x463b38 && b == 0x7dc084, "1: %06x %06x", (unsigned)a, (unsigned)b);
  CHECK(lookup(compact, 4, &a, &b) && a == 0x16181e && b == 0xe7803d, "4");
  CHECK(lookup(compact, 10, &a, &b) && a == 0x4e9c44 && b == 0xe4ad77, "10 is not 1");
  CHECK(lookup(compact, 100, &a, &b) && a == 0x112233 && b == 0x445566, "100 is not 10");
  CHECK(lookup(compact, 21, &a, &b) && a == 0xA7563A && b == 0xf7bd93, "upper case digits");
  CHECK(lookup(compact, 8901, &a, &b) && a == 0xabcdef && b == 0x012345, "the last entry");
  /* not listed: the two stay as they were */
  a = 0x111111, b = 0x222222;
  CHECK(!lookup(compact, 2, &a, &b) && a == 0x111111 && b == 0x222222, "2 is not listed");
  CHECK(!lookup(compact, 0, &a, &b) && !lookup(compact, 1000, &a, &b) && !lookup(compact, 890, &a, &b) && !lookup(compact, -1, &a, &b), "other ids are not listed");
  CHECK(a == 0x111111 && b == 0x222222, "and nothing was written");

  /* the shape spread over lines, with spaces, and a pair with a third string */
  const char* spread = "{\n  \"3\" : [ \"010203\" ,\n \"040506\" ] ,\n\t\"5\":[\"070809\",\"0a0b0c\",\"ffffff\"],\n  \"6\":[\"0d0e0f\", \"101112\"]\n}\n";
  CHECK(lookup(spread, 3, &a, &b) && a == 0x010203 && b == 0x040506, "spread over lines");
  CHECK(lookup(spread, 5, &a, &b) && a == 0x070809 && b == 0x0a0b0c, "a third string is ignored");
  CHECK(lookup(spread, 6, &a, &b) && a == 0x0d0e0f && b == 0x101112, "the entry after a pair with a third string");

  /* strings that are not six hex digits are black */
  const char* odd = "{\"1\":[\"#463b38\",\"7dc08\"],\"2\":[\"7dc0840\",\"\"],\"3\":[\"12345g\",\"gggggg\"],\"4\":[\"ABCDEF\",\"abcdef\"]}";
  CHECK(lookup(odd, 1, &a, &b) && a == 0 && b == 0, "a '#' or five digits is black: %06x %06x", (unsigned)a, (unsigned)b);
  CHECK(lookup(odd, 2, &a, &b) && a == 0 && b == 0, "seven digits or none is black");
  CHECK(lookup(odd, 3, &a, &b) && a == 0 && b == 0, "a letter past f is black");
  CHECK(lookup(odd, 4, &a, &b) && a == 0xABCDEF && b == 0xabcdef, "but the plain ones are read");

  /* damaged files: nothing is listed */
  a = 0x111111, b = 0x222222;
  const char* bad[] = {"", "{", "{}", "[]", "{\"1\":}", "{\"1\":[\"463b38\"]}", "{\"1\":[\"463b38\",\"7dc084\"", "{\"1\":\"463b38\"}", "{\"1\":[1,2]}", "1", "{1:[\"a\",\"b\"]}", "{\"1\" [\"463b38\",\"7dc084\"]}", "{\"1\":\"463b38\",\"7dc084\"]}", "{\"1\":[\"463b38\" \"7dc084\"]}", "{\"1\":[\"463b38\",\"7dc084\"}", "{\"1\":[\"463b38\",\"7dc"};
  for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) CHECK(!lookup(bad[i], 1, &a, &b) && a == 0x111111 && b == 0x222222, "damaged file %zu: \"%s\"", i, bad[i]);
  /* what comes before a damaged entry is still read */
  CHECK(lookup("{\"1\":[\"463b38\",\"7dc084\"],\"2\":[", 1, &a, &b) && a == 0x463b38, "an entry before the damage is read");
  CHECK(lookup("{\"1\":[\"463b38\",\"7dc084\"]", 1, &a, &b) && a == 0x463b38 && b == 0x7dc084, "a file cut after the entry still gives it");
  CHECK(starter_colors_parse(NULL, 10, 1, &a, &b) == false, "no text");
  CHECK(!lookup("{\"1\":[\"463b38\",\"7dc084\"] \"2\":[\"010203\",\"040506\"]}", 2, &a, &b), "entries with no comma between them are not read on");
  CHECK(lookup("{\"1\":[\"a\\\"b\",\"7dc084\"],\"2\":[\"010203\",\"040506\"]}", 2, &a, &b) && a == 0x010203 && b == 0x040506, "a quote with a backslash does not end a string");
  CHECK(lookup("{\"1\":[\"a\\\"b\",\"7dc084\"],\"2\":[\"010203\",\"040506\"]}", 1, &a, &b) && a == 0 && b == 0x7dc084, "and the string it is in is not six digits");
  /* a length cuts the text */
  CHECK(!starter_colors_parse(compact, 10, 4, &a, &b), "the text ends where the length says");

  /* the lookup the candy bar uses: the pak, then white where nothing is found */
  g_file = compact;
  n_reads = 0;
  starter_colors(4, &a, &b);
  CHECK(a == 0x16181e && b == 0xe7803d && n_reads == 1 && !strcmp(g_key, "starter-colors.json"), "the lookup reads starter-colors.json (%s)", g_key);
  starter_colors(7, &a, &b);
  CHECK(a == 0xFFFFFF && b == 0xFFFFFF, "an unlisted starter is white: %06x %06x", (unsigned)a, (unsigned)b);
  g_file = NULL;
  a = b = 0;
  starter_colors(4, &a, &b);
  CHECK(a == 0xFFFFFF && b == 0xFFFFFF, "no file is white");
  g_file = "{\"4\":";
  starter_colors(4, &a, &b);
  CHECK(a == 0xFFFFFF && b == 0xFFFFFF, "a damaged file is white");
  /* the text the pak gives is exactly its length with no terminator after it: the reader must not look past it */
  g_file = "{\"4\":[\"463b38\",";
  starter_colors(4, &a, &b);
  CHECK(a == 0xFFFFFF && b == 0xFFFFFF, "a file that ends where a string should begin is white");
  g_file = "{\"4\":[\"463b38\",\"7\"]}";
  starter_colors(4, &a, &b);
  CHECK(a == 0x463b38 && b == 0, "a one-digit tint at the end of the file is black");
  g_file = "{\"4\":[\"463b38\",\"7dc08\"]}";
  starter_colors(4, &a, &b);
  CHECK(a == 0x463b38 && b == 0, "a five-digit tint at the end of the file is black");
  (void)n_freed_ok;

  /* the real file, when given with its list */
  if (argc > 2) {
    FILE* f = fopen(argv[1], "rb");
    FILE* l = fopen(argv[2], "r");
    if (!f || !l) {
      printf("cannot open %s / %s\n", argv[1], argv[2]);
      return 2;
    }
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* text = malloc((size_t)n + 1);
    CHECK(fread(text, 1, (size_t)n, f) == (size_t)n, "read the file");
    text[n] = 0;
    char line[128];
    int listed = 0, max_id = 0;
    while (fgets(line, sizeof line, l)) {
      int id;
      char c[16], o[16];
      if (sscanf(line, "%d %15s %15s", &id, c, o) != 3) continue;
      listed++;
      if (id > max_id) max_id = id;
      CHECK(starter_colors_parse(text, (size_t)n, id, &a, &b) && a == (uint32_t)strtoul(c, NULL, 16) && b == (uint32_t)strtoul(o, NULL, 16), "real file: %d %s %s -> %06x %06x", id, c, o, (unsigned)a, (unsigned)b);
    }
    CHECK(listed > 500, "the real file lists %d starters", listed);
    for (int id = 0; id <= max_id + 3; id++) {   /* the ids between the entries are not listed */
      uint32_t x, y;
      const bool in = starter_colors_parse(text, (size_t)n, id, &x, &y);
      rewind(l);
      bool want = false;
      while (fgets(line, sizeof line, l)) {
        int lid;
        if (sscanf(line, "%d", &lid) == 1 && lid == id) want = true;
      }
      CHECK(in == want, "real file: id %d listed %d, want %d", id, in, want);
    }
    printf("real file: %d starters checked\n", listed);
    free(text);
    fclose(f);
    fclose(l);
  }

  printf("starter_colors_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}
