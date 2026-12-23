/*
 * fusion_scene: two Pokemon become one, as Infinite Fusion shows it (lorenzo 2026-12-23: "There is also more content in my folder of infinite fusion regarding
 * fusion animations and more"). They circle each other over the green backdrop around the DNA Splicers, faster and closer, turning white; the fusion
 * appears white, shakes, and is there in its colours under confetti. The paths and times are its FusionScene's (Data/PokemonFusion.rb).
 *
 * The backdrop, splicers, confetti and tune come from the optional ifui.pak (assets-pipeline/infinite-fusion/if_ui.py). Without it there is no scene.
 */
#ifndef GM_FUSION_SCENE_H
#define GM_FUSION_SCENE_H

#include <stdbool.h>

#include "menus.h"

#ifdef __cplusplus
extern "C" {
#endif

/* An overlay over both screens. A skips to the end; A there leaves. on_done once, after the overlay has popped itself.
 * False, with nothing opened and on_done not called, when the pack or a picture is not there. */
bool fusion_scene_open(const menu_mon* first, const menu_mon* second, const menu_mon* fused, const char* name, void (*on_done)(void* arg), void* arg);

/* Infinite Fusion's timeline, 40 frames a second. `at` runs from 0 to FSC_END, where everything has come to rest */
enum { FSC_FPS = 40, FSC_SPIN = 248, FSC_SHAKE = 40, FSC_FLASH = 10, FSC_REVEAL = FSC_SPIN + FSC_SHAKE + FSC_FLASH, FSC_END = FSC_REVEAL + 80 };

#ifdef __cplusplus
}
#endif
#endif
