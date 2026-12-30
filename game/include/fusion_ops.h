/*
 * fusion_ops: the questions behind Classic (Fusion)'s Fuse, Unfuse and Reverse (game-core gc_fusion_mode.c), asked over the party menu or the PC.
 * lorenzo 2026-12-23: "you can freely fuse, unfuse and reverse the fusion of the pokemon in your party between waves. Unfusing in this case gives you
 * back both pokemon [...]. If your party is full you should be prompted what pokemon you want to keep and which one you want to swap in for another
 * pokemon or release."
 *
 * Nothing in the run changes here: each one ends with the choice to give game-core, or NULL when the player backed out.
 */
#ifndef GM_FUSION_OPS_H
#define GM_FUSION_OPS_H

#include <stdbool.h>

#include "gc/run.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*fop_done)(const gc_choice* c, void* arg);

/* Which Pokemon goes in, then the preview (fusion_preview.h): GC_CH_FUSE. `member` is a party index, as everywhere here */
void fop_fuse(gc_run* run, int member, fop_done done, void* arg);
/* Which two come back and, with a full party, who makes room: GC_CH_SPLIT */
void fop_unfuse(gc_run* run, int member, fop_done done, void* arg);
/* The preview of the halves the other way round: GC_CH_REVERSE */
void fop_reverse(gc_run* run, int member, fop_done done, void* arg);

/* A full party and `name` to take in. done(who, leave): who = GC_SPLIT_SECOND (`name` itself) or the member that goes, leave = GC_LEAVE_*;
 * who = GC_SPLIT_NOBODY when backed out. `look` is that Pokemon, when it is one that exists to be looked at (a catch): the question then also offers
 * "Look at it", its Summary, and comes back after it (NULL: the unfused half, which has no Summary to open) */
void fop_make_room(gc_run* run, const char* name, const gc_mon* look, void (*done)(int who, int leave, void* arg), void* arg);

/* A question in the message strip with its answers in a list over it. on_done(index), -1 for B, once, after it has popped itself. The texts are copied.
 * At most FOP_ANSWERS answers */
#define FOP_ANSWERS 9
void fop_ask(const char* question, const char* const* answers, int n, void (*on_done)(int answer, void* arg), void* arg);

#ifdef __cplusplus
}
#endif
#endif
