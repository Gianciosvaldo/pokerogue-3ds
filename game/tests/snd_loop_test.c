/* The 3DS sound code's looping voices (snd_loop_start / snd_loop_volume / snd_loop_stop in assets-pipeline/app-src/source/snd.c), run on a PC: the real snd.c
 * compiled against a fake libctru (ndsp_fake/3ds.h) whose DSP records every call, and a fake pak that makes RSND sounds of any size.
 *
 *   make snd_loop_test && build/snd_loop_test           (tests/snd_loop_plant.sh: each planted fault in a copy of snd.c must make it fail)
 *
 * What it proves: a loop is queued with the looping flag, one buffer per channel, on its own DSP channels (16..21, never the one-shot voices 2..15 or the
 * music 0,1), at the sound's rate, with the first ADPCM frame's header as the start index; the volume is a mix per channel (stereo: left to left, right to
 * right; mono: both) times the sfx volume and can change while it plays; the cache cannot evict a playing loop (the DSP would read freed memory) but can after
 * it stops; a stopped or wrong handle is ignored; snd_exit stops them all. What it cannot prove: how the real DSP wraps a looping ADPCM buffer, or how it
 * sounds (the sounds' ends are silent so the wrap does not depend on it), or that the 3DS toolchain accepts the file (CI build-3ds compiles it). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pak.h"
#include "snd.h"
#include <3ds.h>

static int g_checks, g_fails;
#define CHECK(c, ...) \
  do { \
    g_checks++; \
    if (!(c)) { \
      g_fails++; \
      printf("FAIL line %d: ", __LINE__); \
      printf(__VA_ARGS__); \
      printf("\n"); \
    } \
  } while (0)

/* ---- the fake DSP ---- */
#define NCH 24
typedef struct {
  int resets, clears, adds, mixes;
  float rate;
  int format, interp;
  float mix[12];
  ndspWaveBuf* buf; /* the queued buffer, NULL when none */
  bool looping;
  u32 nsamples;
  const u8* data;
  u16 index_at_add;
  bool touched;
} fake_chan;
static fake_chan g_ch[NCH];

/* every linear allocation, so a free of one the DSP still reads can be seen */
#define MAXALLOC 8192
static struct {
  void* p;
  size_t n;
  bool live;
} g_alloc[MAXALLOC];
static int g_nalloc, g_freed_total;

static bool fake_ready;
Result ndspInit(void) {
  fake_ready = true;
  return 0;
}
void ndspExit(void) { fake_ready = false; }
void ndspSetOutputMode(int mode) { (void)mode; }
void ndspSetCallback(void (*cb)(void*), void* d) {
  (void)cb;
  (void)d;
}
void ndspChnReset(int id) {
  g_ch[id].resets++;
  g_ch[id].touched = true;
  g_ch[id].buf = NULL;
  g_ch[id].looping = false;
}
void ndspChnSetInterp(int id, int t) { g_ch[id].interp = t; }
void ndspChnSetRate(int id, float r) { g_ch[id].rate = r; }
void ndspChnSetFormat(int id, u16 f) { g_ch[id].format = f; }
void ndspChnSetAdpcmCoefs(int id, u16* c) { (void)id, (void)c; }
void ndspChnSetMix(int id, float m[12]) {
  g_ch[id].touched = true;
  g_ch[id].mixes++;
  memcpy(g_ch[id].mix, m, sizeof g_ch[id].mix);
}
void ndspChnSetPaused(int id, bool p) { (void)id, (void)p; }
void ndspChnWaveBufAdd(int id, ndspWaveBuf* b) {
  fake_chan* c = &g_ch[id];
  c->touched = true;
  c->adds++;
  c->buf = b;
  c->looping = b->looping;
  c->nsamples = b->nsamples;
  c->data = b->data_adpcm;
  c->index_at_add = b->adpcm_data ? b->adpcm_data->index : 0xFFFF;
  b->status = NDSP_WBUF_PLAYING;
}
void ndspChnWaveBufClear(int id) {
  fake_chan* c = &g_ch[id];
  c->touched = true;
  c->clears++;
  if (c->buf) c->buf->status = NDSP_WBUF_DONE;
  c->buf = NULL;
  c->looping = false;
}
bool ndspChnIsPlaying(int id) { return g_ch[id].buf != NULL && g_ch[id].buf->status == NDSP_WBUF_PLAYING; }
/* a one-shot ends by itself (a looping one never does) */
static void fake_finish(int id) {
  if (g_ch[id].buf && !g_ch[id].looping) {
    g_ch[id].buf->status = NDSP_WBUF_DONE;
    g_ch[id].buf = NULL;
  }
}

void LightLock_Init(LightLock* l) { *l = 0; }
void LightLock_Lock(LightLock* l) { (void)l; }
void LightLock_Unlock(LightLock* l) { (void)l; }
void LightEvent_Init(LightEvent* e, int r) { (void)e, (void)r; }
void LightEvent_Signal(LightEvent* e) { (void)e; }
void LightEvent_Wait(LightEvent* e) { (void)e; }
Thread threadCreate(ThreadFunc f, void* a, size_t s, int p, int af, bool d) {
  (void)f, (void)a, (void)s, (void)p, (void)af, (void)d;
  return (Thread)malloc(1);
}
Result threadJoin(Thread t, u64 to) { (void)t, (void)to; return 0; }
void threadFree(Thread t) { free(t); }
Result svcGetThreadPriority(s32* o, Handle h) { (void)h; *o = 0x30; return 0; }

void* linearAlloc(size_t n) {
  void* p = malloc(n);
  if (g_nalloc < MAXALLOC) {
    g_alloc[g_nalloc].p = p;
    g_alloc[g_nalloc].n = n;
    g_alloc[g_nalloc].live = true;
    g_nalloc++;
  }
  return p;
}
/* the newest allocation that covers p (malloc reuses addresses, so an older, freed one at the same place must not count) */
static int alloc_index(const void* p) {
  for (int i = g_nalloc - 1; i >= 0; i--)
    if (p >= g_alloc[i].p && (const char*)p < (const char*)g_alloc[i].p + g_alloc[i].n) return i;
  return -1;
}
static bool alloc_live(const void* p) {
  int i = alloc_index(p);
  return i >= 0 && g_alloc[i].live;
}
void linearFree(void* p) {
  for (int i = 0; i < g_nalloc; i++)
    if (g_alloc[i].p == p && g_alloc[i].live) {
      g_alloc[i].live = false;
      g_freed_total++;
      free(p); /* real free: a stale read is an ASan error */
      return;
    }
  printf("linearFree of something that is not live\n");
  g_fails++;
}
Result DSP_FlushDataCache(const void* a, u32 n) { (void)a, (void)n; return 0; }

/* ---- the fake pak: RSND sounds by name ---- */
typedef struct {
  const char* key;
  int channels;
  u32 samples, rate;
} fake_sound;
static fake_sound g_sounds[64];
static int g_nsounds;
static void add_sound(const char* key, int channels, u32 samples, u32 rate) {
  g_sounds[g_nsounds++] = (fake_sound){key, channels, samples, rate};
}
uint64_t pak_hash(const char* k) {
  uint64_t h = 1469598103934665603ull;
  for (; *k; k++) h = (h ^ (uint8_t)*k) * 1099511628211ull;
  return h;
}
bool pak_find(rr_pak* p, const char* key, pak_entry* out) { (void)p, (void)key, (void)out; return false; }
FILE* pak_fopen(const rr_pak* p) { (void)p; return NULL; }
void* pak_read(const char* key, size_t* len) {
  for (int i = 0; i < g_nsounds; i++) {
    if (strcmp(g_sounds[i].key, key)) continue;
    const fake_sound* s = &g_sounds[i];
    u32 per_chan = (s->samples + 13) / 14 * 8, off = 36 + 36 * (u32)s->channels, total = off + per_chan * (u32)s->channels;
    u8* b = calloc(1, total + 1);
    memcpy(b, "RSN1", 4);
    b[4] = (u8)s->channels;
    b[5] = 2; /* DSP-ADPCM */
    u32 h[7] = {s->rate, s->samples, 0, 14, 8, off, 1}; /* rate samples loop_start block_samples block_bytes data_offset blocks */
    memcpy(b + 8, h, sizeof h);
    for (int c = 0; c < s->channels; c++)
      for (u32 j = 0; j < per_chan; j++) b[off + c * per_chan + j] = (u8)(0x10 * (c + 1) + (j == 0 ? 0 : 1)); /* the first byte of a channel tells them apart */
    *len = total;
    return b;
  }
  return NULL;
}

/* ---- the tests ---- */
static const char* LOOP_A = "audio/se/football/loop_a"; /* stereo, the size of a crowd bed */
static const char* LOOP_B = "audio/se/football/loop_b"; /* stereo */
static const char* LOOP_C = "audio/se/football/loop_c"; /* mono */
static const char* ONE_SHOT = "audio/se/football/shot";

static bool near(float a, float b) { return fabsf(a - b) < 1e-6f; }
static int touched_in(int lo, int hi) {
  int n = 0;
  for (int i = lo; i <= hi; i++) n += g_ch[i].touched;
  return n;
}
static void clear_touched(void) {
  for (int i = 0; i < NCH; i++) g_ch[i].touched = false;
}
/* no buffer a channel plays may point at memory that was freed */
static void all_playing_data_live(const char* where) {
  for (int i = 0; i < NCH; i++)
    if (g_ch[i].buf) CHECK(alloc_live(g_ch[i].data), "%s: channel %d plays freed memory", where, i);
}

int main(void) {
  add_sound(LOOP_A, 2, 97020, 22050);
  add_sound(LOOP_B, 2, 97020, 22050);
  add_sound(LOOP_C, 1, 66150, 22050);
  add_sound(ONE_SHOT, 1, 2000, 32000);
  static char fillers[40][32];
  for (int i = 0; i < 40; i++) {
    snprintf(fillers[i], sizeof fillers[i], "audio/se/filler%d", i);
    add_sound(fillers[i], 2, 97020, 22050); /* about 111 KB each */
  }

  /* before snd_init nothing plays and nothing breaks */
  CHECK(snd_loop_start(LOOP_A, 0.5f) == -1, "a loop started before snd_init");
  snd_loop_volume(0, 0.3f);
  snd_loop_stop(0);

  CHECK(snd_init(), "snd_init");

  /* a stereo loop: two channels, looping, own DSP channels */
  int a = snd_loop_start(LOOP_A, 0.5f);
  CHECK(a == 0, "first loop handle %d", a);
  for (int c = 0; c < 2; c++) {
    fake_chan* k = &g_ch[16 + c];
    CHECK(k->adds == 1 && k->buf, "stereo loop channel %d queued once", c);
    CHECK(k->looping, "channel %d: looping flag", c);
    CHECK(k->nsamples == 97020, "channel %d: %u samples", c, k->nsamples);
    CHECK(near(k->rate, 22050.0f), "channel %d: rate %.1f", c, k->rate);
    CHECK(k->format == NDSP_FORMAT_MONO_ADPCM, "channel %d: format %d", c, k->format);
    CHECK(k->index_at_add == (0x10 * (c + 1)), "channel %d starts at its own first ADPCM frame (index %u)", c, k->index_at_add);
    CHECK(near(k->mix[c], 0.5f) && near(k->mix[1 - c], 0.0f), "channel %d mix %.2f/%.2f (left to left, right to right)", c, k->mix[0], k->mix[1]);
  }
  CHECK(g_ch[16].data != g_ch[17].data, "both channels read the same data");
  CHECK(touched_in(0, 15) == 0 && touched_in(18, 23) == 0, "a loop touched channels outside 16,17");

  /* a mono loop uses one channel and both sides; a third loop; no fourth */
  int c = snd_loop_start(LOOP_C, 0.25f);
  CHECK(c == 1, "second loop handle %d", c);
  CHECK(g_ch[18].adds == 1 && g_ch[18].looping && g_ch[19].adds == 0, "mono loop on channel 18 only");
  CHECK(near(g_ch[18].mix[0], 0.25f) && near(g_ch[18].mix[1], 0.25f), "mono loop on both sides");
  int b = snd_loop_start(LOOP_B, 0.0f);
  CHECK(b == 2 && g_ch[20].adds == 1 && g_ch[21].adds == 1, "third loop handle %d on channels 20,21", b);
  CHECK(snd_loop_start(LOOP_A, 0.5f) == -1, "a fourth loop started");
  CHECK(touched_in(0, 15) == 0, "loops touched the music or one-shot channels");

  /* a missing sound does not use a handle (after one is freed, below) */
  CHECK(snd_loop_start("audio/se/football/nope", 0.5f) == -1, "a missing sound started");

  /* volume follows, clamps, and the sfx volume scales it */
  snd_loop_volume(a, 0.8f);
  CHECK(near(g_ch[16].mix[0], 0.8f) && near(g_ch[16].mix[1], 0.0f) && near(g_ch[17].mix[1], 0.8f) && near(g_ch[17].mix[0], 0.0f), "volume 0.8 on a stereo loop");
  snd_loop_volume(a, -3.0f);
  CHECK(near(g_ch[16].mix[0], 0.0f) && near(g_ch[17].mix[1], 0.0f), "a negative volume is silence");
  snd_loop_volume(a, 0.8f);
  snd_sfx_volume(0.5f);
  CHECK(near(g_ch[16].mix[0], 0.4f) && near(g_ch[17].mix[1], 0.4f) && near(g_ch[18].mix[0], 0.125f) && near(g_ch[18].mix[1], 0.125f), "the sfx volume scales every loop at once");
  snd_loop_volume(b, 1.0f);
  CHECK(near(g_ch[20].mix[0], 0.5f), "volume set on the third loop under the sfx volume");
  snd_sfx_volume(1.0f);
  CHECK(near(g_ch[16].mix[0], 0.8f), "sfx volume back to 1");
  int mixes = g_ch[16].mixes;
  snd_loop_volume(-1, 0.5f);
  snd_loop_volume(3, 0.5f);
  snd_loop_volume(99, 0.5f);
  snd_loop_stop(-1);
  snd_loop_stop(3);
  snd_loop_stop(99);
  CHECK(g_ch[16].mixes == mixes && g_ch[16].clears == 0, "a wrong handle changed something");

  /* a one-shot never lands on the loop channels or the other way round, and the loops keep playing under it */
  clear_touched(); /* from here on, which channels does a one-shot use */
  for (int i = 0; i < 6; i++) CHECK(snd_sfx_play_ex(ONE_SHOT, 0.5f, 1.0f), "one-shot %d", i);
  CHECK(touched_in(16, 23) == 0, "one-shots touched the loop channels");
  CHECK(touched_in(2, 15) >= 6, "one-shots used channels 2..15 (%d)", touched_in(2, 15));
  for (int i = 2; i < 16; i++) fake_finish(i);

  /* the cache cannot evict a playing loop */
  int freed_before = g_freed_total;
  for (int round = 0; round < 3; round++)
    for (int i = 0; i < 40; i++) {
      CHECK(snd_sfx_preload(fillers[i]), "preload filler %d", i);
    }
  CHECK(g_freed_total > freed_before, "the filler sounds never made the cache evict anything (the test does not press on the cache)");
  all_playing_data_live("under the filler churn"); /* the three loops were queued before it: the DSP must still read live memory */
  snd_loop_stop(b);
  CHECK(g_ch[20].clears == 1 && g_ch[21].clears == 1, "stopping the third loop cleared its two channels (%d,%d)", g_ch[20].clears, g_ch[21].clears);
  CHECK(snd_loop_start(LOOP_B, -0.5f) == 2, "a loop started after a stop did not get the freed handle");
  CHECK(near(g_ch[20].mix[0], 0.0f) && near(g_ch[21].mix[1], 0.0f), "a loop started at a negative volume is silent, not inverted");
  snd_loop_volume(2, 0.3f);
  CHECK(g_ch[20].looping && g_ch[21].looping && g_ch[20].buf && g_ch[21].buf, "the restarted loop is queued and looping");

  /* a loop that is still playing keeps its data across heavy cache use: queued data is live memory */
  all_playing_data_live("after filler churn");

  /* stop: channels cleared, entry free to evict, handle free */
  freed_before = g_freed_total;
  int a_alloc = alloc_index(g_ch[16].data);
  CHECK(a_alloc >= 0 && g_alloc[a_alloc].live, "loop A's data is not a live allocation");
  snd_loop_stop(a);
  CHECK(g_ch[16].clears == 1 && g_ch[17].clears == 1 && !g_ch[16].buf && !g_ch[17].buf, "stop clears both channels of the stereo loop");
  int m16 = g_ch[16].mixes;
  snd_loop_volume(a, 0.9f);
  CHECK(g_ch[16].mixes == m16, "a volume change on a stopped loop was applied");
  snd_loop_stop(a);
  CHECK(g_ch[16].clears == 1, "a second stop cleared again");
  /* now nothing holds loop A: fill the cache and it may go */
  for (int round = 0; round < 3; round++)
    for (int i = 0; i < 40; i++) snd_sfx_preload(fillers[i]);
  all_playing_data_live("after the stopped loop was evictable");
  CHECK(!g_alloc[a_alloc].live, "the stopped loop's sound stayed in the cache (it must be evictable once it stops)");
  int a2 = snd_loop_start(LOOP_A, 0.6f);
  CHECK(a2 == 0, "handle 0 free again after stop (%d)", a2);
  CHECK(near(g_ch[16].mix[0], 0.6f) && g_ch[16].looping, "a loop restarted on the same handle");
  CHECK(g_freed_total > freed_before, "nothing was freed after the loop stopped (the cache never pressed)");

  /* snd_exit stops every loop and leaves none */
  snd_exit();
  for (int ch = 16; ch < 22; ch++) CHECK(g_ch[ch].buf == NULL && !g_ch[ch].looping, "channel %d still queued after snd_exit", ch);
  for (int i = 0; i < g_nalloc; i++) CHECK(!g_alloc[i].live, "allocation %d not freed by snd_exit", i);
  CHECK(snd_init(), "snd_init again");
  CHECK(snd_loop_start(LOOP_A, 0.5f) == 0, "after exit and init the handles start over");
  snd_exit();

  printf("snd_loop_test: %d checks, %d failed\n", g_checks, g_fails);
  return g_fails ? 1 : 0;
}
