/* A stand-in for libctru's <3ds.h>, just the part assets-pipeline/app-src/source/snd.c uses, so the real snd.c compiles and runs on a PC over a fake DSP
 * (snd_loop_test.c defines the functions below and records every call). The types and signatures are the ones in libctru (ndsp/ndsp.h, ndsp/channel.h);
 * only what snd.c touches is here. */
#ifndef FAKE_3DS_H
#define FAKE_3DS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef s32 Result;
typedef u32 Handle;
#define R_FAILED(r) ((r) < 0)
#define U64_MAX UINT64_MAX
#define CUR_THREAD_HANDLE 0xFFFF8000u

typedef int LightLock;
typedef int LightEvent;
#define RESET_ONESHOT 0
void LightLock_Init(LightLock* l);
void LightLock_Lock(LightLock* l);
void LightLock_Unlock(LightLock* l);
void LightEvent_Init(LightEvent* e, int reset);
void LightEvent_Signal(LightEvent* e);
void LightEvent_Wait(LightEvent* e);

typedef struct FakeThread* Thread;
typedef void (*ThreadFunc)(void*);
Thread threadCreate(ThreadFunc entry, void* arg, size_t stack_size, int prio, int affinity, bool detached);
Result threadJoin(Thread t, u64 timeout);
void threadFree(Thread t);
Result svcGetThreadPriority(s32* out, Handle h);

void* linearAlloc(size_t size);
void linearFree(void* mem);
Result DSP_FlushDataCache(const void* address, u32 size);

enum { NDSP_WBUF_FREE = 0, NDSP_WBUF_QUEUED = 1, NDSP_WBUF_PLAYING = 2, NDSP_WBUF_CANCELLED = 3, NDSP_WBUF_DONE = 4 };
enum { NDSP_INTERP_POLYPHASE = 0, NDSP_INTERP_LINEAR = 1, NDSP_INTERP_NONE = 2 };
enum { NDSP_FORMAT_MONO_PCM8 = 0, NDSP_FORMAT_MONO_PCM16 = 1, NDSP_FORMAT_MONO_ADPCM = 5 };
enum { NDSP_OUTPUT_MONO = 0, NDSP_OUTPUT_STEREO = 1, NDSP_OUTPUT_SURROUND = 2 };

typedef struct {
  u16 index;
  s16 history0, history1;
} ndspAdpcmData;

typedef struct tag_ndspWaveBuf ndspWaveBuf;
struct tag_ndspWaveBuf {
  union {
    s8* data_pcm8;
    s16* data_pcm16;
    u8* data_adpcm;
    const void* data_vaddr;
  };
  u32 nsamples;
  ndspAdpcmData* adpcm_data;
  u32 offset;
  bool looping;
  u8 status;
  u16 sequence_id;
  ndspWaveBuf* next;
};

Result ndspInit(void);
void ndspExit(void);
void ndspSetOutputMode(int mode);
void ndspSetCallback(void (*callback)(void*), void* data);
void ndspChnReset(int id);
void ndspChnSetInterp(int id, int type);
void ndspChnSetRate(int id, float rate);
void ndspChnSetFormat(int id, u16 format);
void ndspChnSetAdpcmCoefs(int id, u16* coefs);
void ndspChnSetMix(int id, float mix[12]);
void ndspChnSetPaused(int id, bool paused);
void ndspChnWaveBufAdd(int id, ndspWaveBuf* buf);
void ndspChnWaveBufClear(int id);
bool ndspChnIsPlaying(int id);
#endif
