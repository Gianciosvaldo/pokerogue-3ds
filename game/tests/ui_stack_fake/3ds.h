/* A stand-in for libctru's <3ds.h>, just the part game/source/ui.c uses (the clock, the buttons, the touch screen), so the real ui.c, with its screen stack and
 * its fades, compiles and runs on a PC (ui_stack_test.c defines the functions below). The types, key bits and signatures are libctru's (3ds/types.h,
 * 3ds/services/hid.h, 3ds/os.h, 3ds/services/apt.h); only what ui.c touches is here. */
#ifndef FAKE_3DS_H
#define FAKE_3DS_H
#include <stdbool.h>
#include <stdint.h>

typedef uint32_t u32;
typedef uint64_t u64;

enum {
  KEY_A = 1u << 0,
  KEY_B = 1u << 1,
  KEY_SELECT = 1u << 2,
  KEY_START = 1u << 3,
  KEY_DRIGHT = 1u << 4,
  KEY_DLEFT = 1u << 5,
  KEY_DUP = 1u << 6,
  KEY_DDOWN = 1u << 7,
  KEY_R = 1u << 8,
  KEY_L = 1u << 9,
  KEY_X = 1u << 10,
  KEY_Y = 1u << 11,
  KEY_ZL = 1u << 14,
  KEY_ZR = 1u << 15,
  KEY_TOUCH = 1u << 20,
  KEY_UP = KEY_DUP | (1u << 24),
  KEY_DOWN = KEY_DDOWN | (1u << 25),
  KEY_LEFT = KEY_DLEFT | (1u << 26),
  KEY_RIGHT = KEY_DRIGHT | (1u << 27),
};

typedef struct {
  uint16_t px, py;
} touchPosition;

void hidScanInput(void);
u32 hidKeysDown(void);
u32 hidKeysHeld(void);
u32 hidKeysUp(void);
void hidTouchRead(touchPosition* pos);
u64 osGetTime(void);
bool aptMainLoop(void);
#endif
