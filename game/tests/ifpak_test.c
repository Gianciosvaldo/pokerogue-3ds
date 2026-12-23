/* menus/ifpak.c over a pack made by assets-pipeline/if_pack.py (fixtures/ifpak.txt, from game/tools/make_ifpak_fixture.py): the species
 * translation, which pairs it has, the stored textures read back as the pixels they were cut from, and that a damaged pack is refused.
 * The fixture has no Infinite Fusion art. Usage: ifpak_test fixtures/ifpak.txt */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fusion_palette.h"
#include "ifpak.h"

/* a reference LZ4 block decoder, so that the stored (compressed) entries are checked without liblz4 */
int LZ4_decompress_safe(const char* src, char* dst, int csize, int cap) {
  const uint8_t* s = (const uint8_t*)src;
  const uint8_t* end = s + csize;
  uint8_t* d = (uint8_t*)dst;
  uint8_t* dend = d + cap;
  while (s < end) {
    const unsigned token = *s++;
    size_t lit = token >> 4;
    if (lit == 15) { unsigned b; do { if (s >= end) return -1; b = *s++; lit += b; } while (b == 255); }
    if (s + lit > end || d + lit > dend) return -1;
    memcpy(d, s, lit); s += lit; d += lit;
    if (s >= end) break;
    if (s + 2 > end) return -1;
    const size_t off = s[0] | (size_t)s[1] << 8; s += 2;
    size_t len = token & 15;
    if (len == 15) { unsigned b; do { if (s >= end) return -1; b = *s++; len += b; } while (b == 255); }
    len += 4;
    if (!off || off > (size_t)(d - (uint8_t*)dst) || d + len > dend) return -1;
    for (size_t i = 0; i < len; i++, d++) *d = d[-(ptrdiff_t)off];
  }
  return (int)(d - (uint8_t*)dst);
}

static int unhex(int c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; }
static uint8_t* from_hex(const char* h, size_t* n) {
  *n = strlen(h) / 2;
  uint8_t* o = malloc(*n + 1);
  for (size_t i = 0; i < *n; i++) o[i] = (uint8_t)(unhex(h[i * 2]) * 16 + unhex(h[i * 2 + 1]));
  return o;
}

static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

int main(int argc, char** argv) {
  if (argc < 2) { fputs("usage: ifpak_test <fixture>\n", stderr); return 2; }
  FILE* f = fopen(argv[1], "r");
  if (!f) { perror(argv[1]); return 2; }
  static char line[400000];
  uint8_t* pak = NULL;
  size_t plen = 0;
  struct { int h, b, d, tag, w, hh; uint8_t* px; } ex[8];
  int nex = 0;
  struct { int h, b, w; uint8_t* px; } sh[12];
  int nsh = 0;
  while (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\n")] = 0;
    if (line[0] == 'P' && line[1] == ' ') pak = from_hex(line + 2, &plen);
    else if (line[0] == 'S') {
      int at;
      size_t n;
      if (nsh == 12 || sscanf(line, "S %d %d 0 %d %n", &sh[nsh].h, &sh[nsh].b, &sh[nsh].w, &at) < 3) return 2;
      sh[nsh].w |= (line[at] - '0') << 1;
      sh[nsh++].px = from_hex(line + at + 2, &n);
    }
    else if (line[0] == 'E') {
      int h, b, d, tag, w, hh, at;
      if (sscanf(line, "E %d %d %d %d %d %d %n", &h, &b, &d, &tag, &w, &hh, &at) < 6) return 2;
      size_t n;
      ex[nex].h = h; ex[nex].b = b; ex[nex].d = d; ex[nex].tag = tag; ex[nex].w = w; ex[nex].hh = hh;
      ex[nex++].px = from_hex(line + at, &n);
    }
  }
  if (!pak || !nex) { fputs("malformed fixture\n", stderr); return 2; }
  const char* path = "ifpak_test.tmp.pak";
  FILE* o = fopen(path, "wb");
  fwrite(pak, 1, plen, o);
  fclose(o);

  CHECK(!ifpak_has(1, 1) && ifpak_count() == 0, "nothing is open yet");
  CHECK(ifpak_open(path), "the pack opens");
  CHECK(ifpak_count() == 3, "3 fusions, got %d", ifpak_count());
  /* Infinite Fusion's dex numbers 1, 2, 3 are PokeRogue's Bulbasaur (1), Mr. Mime (122) and Nidoran F (29) */
  CHECK(ifpak_has(1, 1) && ifpak_has(1, 122) && ifpak_has(122, 1), "the three pairs");
  CHECK(!ifpak_has(122, 122) && !ifpak_has(29, 1) && !ifpak_has(1, 29) && !ifpak_has(2, 1) && !ifpak_has(1, 2) && !ifpak_has(0, 1),
        "pairs that are not in it, and species it does not know");
  for (int i = 0; i < nex; i++) {
    size_t len;
    void* rrt = ifpak_read((uint16_t)ex[i].h, (uint16_t)ex[i].b, ex[i].d, &len);
    uint32_t tag = 12345;
    CHECK(ifpak_tag((uint16_t)ex[i].h, (uint16_t)ex[i].b, ex[i].d, &tag) && tag == (uint32_t)ex[i].tag, "pair %d/%d design %d has tag %u, want %d", ex[i].h, ex[i].b, ex[i].d, tag, ex[i].tag);
    CHECK(rrt != NULL, "pair %d/%d reads", ex[i].h, ex[i].b);
    if (!rrt) continue;
    int w = 0, h = 0;
    CHECK(fp_rrt_first_frame(rrt, len, NULL, 0, &w, &h) && w == ex[i].w && h == ex[i].hh, "pair %d/%d is %dx%d, got %dx%d", ex[i].h,
          ex[i].b, ex[i].w, ex[i].hh, w, h);
    uint8_t* got = malloc((size_t)w * h * 4 + 4);
    CHECK(fp_rrt_first_frame(rrt, len, got, (size_t)w * h * 4, &w, &h) && !memcmp(got, ex[i].px, (size_t)ex[i].w * ex[i].hh * 4),
          "pair %d/%d pixels", ex[i].h, ex[i].b);
    free(got);
    free(rrt);
  }
  CHECK(ifpak_designs(1, 1) == 3 && ifpak_designs(1, 122) == 1 && ifpak_designs(122, 1) == 1 && ifpak_designs(122, 122) == 0 && ifpak_designs(1, 29) == 0, "how many designs each pair has");
  uint32_t none = 7;
  CHECK(!ifpak_tag(1, 1, 3, &none) && !ifpak_tag(1, 1, -1, &none) && !ifpak_tag(122, 122, 0, &none) && none == 7, "no such design, no tag");
  CHECK(ifpak_read(122, 122, 0, NULL) == NULL && ifpak_read(1, 1, 3, NULL) == NULL && ifpak_read(1, 1, -1, NULL) == NULL && ifpak_read(1, 122, 1, NULL) == NULL, "no sprite, no buffer");
  /* the shiny colours, against the fixture maker's own reading of Infinite Fusion's rules; the picture's shape and transparency stay */
  CHECK(nsh == 9 && ifpak_has_shiny(1) && ifpak_has_shiny(122) && !ifpak_has_shiny(29) && !ifpak_has_shiny(5) && !ifpak_has_shiny(0), "who has shiny colours");
  for (int i = 0; i < nsh; i++) {
    size_t len;
    int w, h;
    uint8_t* rrt = ifpak_read((uint16_t)sh[i].h, (uint16_t)sh[i].b, 0, &len);
    CHECK(ifpak_shine((uint16_t)sh[i].h, (uint16_t)sh[i].b, sh[i].w & 1, sh[i].w >> 1, rrt, len), "%d/%d has a shiny", sh[i].h, sh[i].b);
    CHECK(fp_rrt_first_frame(rrt, len, NULL, 0, &w, &h), "still a texture");
    uint8_t* got = malloc((size_t)w * h * 4);
    fp_rrt_first_frame(rrt, len, got, (size_t)w * h * 4, &w, &h);
    CHECK(!memcmp(got, sh[i].px, (size_t)w * h * 4), "%d/%d shiny %d: the colours", sh[i].h, sh[i].b, sh[i].w);
    free(got);
    CHECK(!ifpak_shine(1, 1, false, false, rrt, len) && !ifpak_shine(29, 1, true, false, rrt, len) && !ifpak_shine(1, 1, true, true, rrt, 19), "nothing to do");
    free(rrt);
  }
  /* pictures with more than 255 colours have their colours in the texels: RGBA8, and 5551 (rounded to its 32 steps) */
  {
    struct { char head[20]; uint16_t page[2]; uint8_t frame[20]; uint32_t t[2]; } d = {"RRT1", {1, 2}, {0}, {0xFF0000FF, 0xFF000000}};
    d.head[4] = 1, d.head[5] = 1, d.head[6] = 1, d.head[8] = 1;
    CHECK(ifpak_shine(1, 1, true, false, &d, sizeof d) && d.t[0] == 0x0AFF80FF && d.t[1] == 0xFF000000 && d.page[1] == 2, "RGBA8 texels, got %08x", (unsigned)d.t[0]);
    d.t[0] = 0xC80AC8FF; /* as far from the rule of red as from that of blue: the first one's */
    CHECK(ifpak_shine(1, 1, true, false, &d, sizeof d) && d.t[0] == 0x07FFFFFF, "a tie, got %08x", (unsigned)d.t[0]);
    const uint16_t in[4] = {0xF801, 0xF800, 0xF801, 0};
    uint16_t out[4];
    memcpy(d.t, in, 8);
    d.head[5] = 0;
    CHECK(ifpak_shine(1, 1, true, false, &d, sizeof d), "5551 texels");
    memcpy(out, d.t, 8);
    CHECK(out[0] == (10 >> 3 << 11 | 31 << 6 | 16 << 1 | 1) && out[1] == 0xF800 && out[2] == out[0] && !out[3], "5551 texels, got %04x", out[0]);
  }
  ifpak_close();
  CHECK(!ifpak_has(1, 1), "closed");

  /* a texture LZ4 cannot shrink is stored as it is (stored size == size): the same pack with its first design rewritten that way */
  {
    CHECK(ifpak_open(path), "opens again");
    size_t len = 0;
    uint8_t* rrt = ifpak_read(1, 1, 0, &len);
    ifpak_close();
    uint32_t art_off;
    memcpy(&art_off, pak + 28, 4);
    uint8_t* raw = malloc(plen + len);
    memcpy(raw, pak, plen);
    memcpy(raw + plen, rrt, len);
    const uint32_t rec[3] = {(uint32_t)plen, (uint32_t)len, (uint32_t)len};
    memcpy(raw + art_off, rec, sizeof rec);
    o = fopen(path, "wb"); fwrite(raw, 1, plen + len, o); fclose(o);
    size_t got_len = 0;
    CHECK(ifpak_open(path), "the rewritten pack opens");
    uint8_t* got = ifpak_read(1, 1, 0, &got_len);
    CHECK(got && got_len == len && !memcmp(got, rrt, len), "a design stored as it is reads back");
    ifpak_close();
    free(got); free(raw); free(rrt);
  }

  /* a damaged pack is refused: bad magic, then a bit count that does not match */
  pak[0] = 'X';
  o = fopen(path, "wb"); fwrite(pak, 1, plen, o); fclose(o);
  CHECK(!ifpak_open(path), "bad magic refused");
  pak[0] = 'I';
  pak[4] = 1;
  o = fopen(path, "wb"); fwrite(pak, 1, plen, o); fclose(o);
  CHECK(!ifpak_open(path), "version 1 (one design a pair) is another layout: refused");
  pak[4] = 2;
  uint32_t npairs;
  memcpy(&npairs, pak + 12, 4);
  npairs++;
  memcpy(pak + 12, &npairs, 4);
  o = fopen(path, "wb"); fwrite(pak, 1, plen, o); fclose(o);
  CHECK(!ifpak_open(path), "a wrong pair count is refused");
  CHECK(!ifpak_open("no-such-file.pak"), "a missing file is not a pack");
  remove(path);
  for (int i = 0; i < nex; i++) free(ex[i].px);
  for (int i = 0; i < nsh; i++) free(sh[i].px);
  free(pak);
  printf(bad ? "ifpak_test: %d FAILED\n" : "ifpak_test: OK\n", bad);
  return bad ? 1 : 0;
}
