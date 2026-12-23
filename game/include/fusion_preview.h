/*
 * fusion_preview: what a fusion will give, shown before it is done (lorenzo 2026-12-23: "Before every fusion (even in classic) you should have a message
 * anticipating the typing combination and the ability and passive of the fused pokemon, after which you press A to move forward").
 * Upstream has no such screen: it fuses on the second pick. The numbers are game-core's (gc_fusion_preview), nothing in the run changes until on_done(true).
 *
 * An overlay on the bottom screen over whatever asked (the party screen): A or a tap goes ahead, B goes back.
 */
#ifndef GM_FUSION_PREVIEW_H
#define GM_FUSION_PREVIEW_H

#include <stdbool.h>

#include "gc/run.h"

#ifdef __cplusplus
extern "C" {
#endif

/* party[keep] stays, party[donor] fuses into it. on_done(true) for A, (false) for B, once, after the overlay has popped itself.
 * False when game-core refuses the pair: nothing is opened and on_done is not called. */
bool fusion_preview_open(gc_run* run, int keep, int donor, void (*on_done)(bool go, void* arg), void* arg);
/* The same for Classic (Fusion)'s Reverse of the fused party[member] (gc_fusion_reverse_preview): what it is with its halves the other way round */
bool fusion_preview_reverse(gc_run* run, int member, void (*on_done)(bool go, void* arg), void* arg);

#ifdef __cplusplus
}
#endif
#endif
