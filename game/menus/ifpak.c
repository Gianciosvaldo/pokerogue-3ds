/* See ifpak.h. The pack's layout is in assets-pipeline/infinite-fusion/if_pack.py. */
#include "ifpak.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* liblz4's block decoder (the same one pak.c uses), declared here so the host test can stand a small one of its own in */
int LZ4_decompress_safe(const char* src, char* dst, int compressed_size, int dst_capacity);

typedef struct {
  FILE* f;
  uint32_t n, npairs, dir_off, art_off;
  uint16_t* pr_of_if;   /* n entries */
  uint8_t* bits;        /* n*n bits */
  uint32_t* prefix;     /* set bits before each 64-byte block */
  uint32_t nblocks;
} pack;

static pack P;
static bool tried_default;

void ifpak_close(void) {
  if (P.f) fclose(P.f);
  free(P.pr_of_if);
  free(P.bits);
  free(P.prefix);
  memset(&P, 0, sizeof P);
}

static int popcount8(uint8_t v) {
  int c = 0;
  for (; v; v &= v - 1) c++;
  return c;
}

bool ifpak_open(const char* path) {
  ifpak_close();
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  uint32_t h[8];
  if (fread(h, 4, 8, f) != 8 || memcmp(h, "IFP1", 4) || h[1] != 2 || h[2] < 2 || h[2] > 4096) {
    fclose(f);
    return false;
  }
  P.f = f;
  P.n = h[2];
  P.npairs = h[3];
  P.dir_off = h[6];
  P.art_off = h[7];
  const size_t nbytes = ((size_t)P.n * P.n + 7) / 8;
  P.pr_of_if = malloc(sizeof(uint16_t) * P.n);
  P.bits = malloc(nbytes);
  P.nblocks = (uint32_t)((nbytes + 63) / 64);
  P.prefix = malloc(sizeof(uint32_t) * (P.nblocks + 1));
  if (!P.pr_of_if || !P.bits || !P.prefix || fseek(f, (long)h[4], SEEK_SET) || fread(P.pr_of_if, 2, P.n, f) != P.n ||
      fseek(f, (long)h[5], SEEK_SET) || fread(P.bits, 1, nbytes, f) != nbytes) {
    ifpak_close();
    return false;
  }
  uint32_t total = 0;
  for (uint32_t b = 0; b < P.nblocks; b++) {
    P.prefix[b] = total;
    for (size_t i = (size_t)b * 64; i < (size_t)b * 64 + 64 && i < nbytes; i++) total += (uint32_t)popcount8(P.bits[i]);
  }
  P.prefix[P.nblocks] = total;
  if (total != P.npairs) {
    ifpak_close();
    return false;
  }
  return true;
}

bool ifpak_open_default(void) {
  if (P.f) return true;
  if (tried_default) return false;
  tried_default = true;
  return ifpak_open("romfs:/ifusion.pak") || ifpak_open("sdmc:/3ds/pokerogue/ifusion.pak");
}

int ifpak_count(void) { return P.f ? (int)P.npairs : 0; }

static uint32_t dex_of(uint16_t species) {
  if (!species) return 0;
  for (uint32_t i = 1; i < P.n; i++)
    if (P.pr_of_if[i] == species) return i;
  return 0;
}

/* Index of the pair in the directory, or -1 */
static int64_t rank_of(uint16_t head_species, uint16_t body_species) {
  if (!P.f) return -1;
  const uint32_t head = dex_of(head_species), body = dex_of(body_species);
  if (!head || !body) return -1;
  const size_t bit = (size_t)head * P.n + body;
  if (!(P.bits[bit >> 3] >> (bit & 7) & 1)) return -1;
  const size_t byte = bit >> 3, block = byte / 64;
  uint32_t r = P.prefix[block];
  for (size_t i = block * 64; i < byte; i++) r += (uint32_t)popcount8(P.bits[i]);
  r += (uint32_t)popcount8((uint8_t)(P.bits[byte] & ((1u << (bit & 7)) - 1)));
  return r;
}

bool ifpak_has(uint16_t head_species, uint16_t body_species) { return rank_of(head_species, body_species) >= 0; }

/* The pair's designs are art entries first .. first + n - 1; n = 0 when it has none */
static int designs_of(uint16_t head_species, uint16_t body_species, uint32_t* first) {
  const int64_t r = rank_of(head_species, body_species);
  uint32_t at[2];
  if (r < 0 || fseek(P.f, (long)(P.dir_off + 4u * (uint32_t)r), SEEK_SET) || fread(at, 4, 2, P.f) != 2) return 0;
  if (at[1] <= at[0] || at[1] - at[0] > 1000) return 0;
  *first = at[0];
  return (int)(at[1] - at[0]);
}

/* {offset, stored size, size, tag} */
static bool art_entry(uint16_t head_species, uint16_t body_species, int design, uint32_t rec[4]) {
  uint32_t first;
  const int n = designs_of(head_species, body_species, &first);
  return design >= 0 && design < n && !fseek(P.f, (long)(P.art_off + 16u * (first + (uint32_t)design)), SEEK_SET) && fread(rec, 4, 4, P.f) == 4;
}

int ifpak_designs(uint16_t head_species, uint16_t body_species) {
  uint32_t first;
  return designs_of(head_species, body_species, &first);
}

bool ifpak_tag(uint16_t head_species, uint16_t body_species, int design, uint32_t* tag) {
  uint32_t rec[4];
  if (!art_entry(head_species, body_species, design, rec)) return false;
  *tag = rec[3];
  return true;
}

void* ifpak_read(uint16_t head_species, uint16_t body_species, int design, size_t* len) {
  uint32_t rec[4];
  if (!art_entry(head_species, body_species, design, rec)) return NULL;
  const uint32_t off = rec[0], stored = rec[1], size = rec[2];
  if (!size || size > (1u << 20) || stored > size + 64) return NULL;
  uint8_t* in = malloc(stored ? stored : 1);
  uint8_t* out = in ? malloc(size + 4) : NULL;
  if (!out || fseek(P.f, (long)off, SEEK_SET) || fread(in, 1, stored, P.f) != stored) {
    free(in);
    free(out);
    return NULL;
  }
  bool ok = true;
  if (stored == size) memcpy(out, in, size);
  else ok = LZ4_decompress_safe((const char*)in, (char*)out, (int)stored, (int)size) == (int)size;
  free(in);
  if (!ok) {
    free(out);
    return NULL;
  }
  if (len) *len = size;
  return out;
}
