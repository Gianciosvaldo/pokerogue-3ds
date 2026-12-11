/*
 * vouchers_screen: the Vouchers page (upstream's achievements menu has two pages, Achievements and Vouchers: achvs-ui-handler.ts). The Achievements list opens it with A
 * (the port's list is its own screen, so the page is another screen on top of it) and B comes back.
 *
 * Upstream's 153 vouchers (gc/vouchers.h: the Classic victory one, and one for each boss trainer that has one) in its order. The bottom screen lists them seven
 * at a time: the voucher's icon at half size (a black shape while locked, as upstream tints a locked icon), what it asks ("Defeat Brock  (Gym Leader)": upstream's
 * description), the voucher's name ("Egg Voucher Plus") in small letters under it and "Done" on the right when it is unlocked. UP/DOWN move and go round at either
 * end, LEFT/RIGHT page, a tap on a row points at it, B (or its hint) leaves. The top screen has the highlighted one in full: the icon at double size, the voucher's
 * name, what it asks, and "Done" or upstream's "Locked". It only reads the profile.
 */
#ifndef GM_VOUCHERS_SCREEN_H
#define GM_VOUCHERS_SCREEN_H

#include "gc/system.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  const gc_system* sys;          /* read on every frame, not copied */
  void (*on_exit)(void* arg);    /* B: after the screen has popped itself (NULL for none) */
  void* arg;
} vouchers_args;

/* Pushes the page over the screen below it, which is not drawn meanwhile. */
void vouchers_screen_open(const vouchers_args* a);

#ifdef __cplusplus
}
#endif
#endif
