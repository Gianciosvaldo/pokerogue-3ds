/*
 * title_fusion: the title's top screen after a Classic (Fusion) run (lorenzo 2026-12-28): Infinite Fusion's own title animation (its IntroScreen.rb).
 * Two Pokemon slide in from the sides, turn white as they overlap, and become their fusion, drawn with the pair's custom sprite; it holds, then the
 * next pair comes. Every sprite stands 2 px above the bottom of the screen, twice its size.
 *
 * The art is the player's own Infinite Fusion's: the fused sprite from ifusion.pak, the two Pokemon from ifui.pak (images/ifui/title/<species>, which
 * the SD builder makes). Without them, or with Settings > Fusion Sprites off, nothing is drawn.
 */
#ifndef GM_TITLE_FUSION_H
#define GM_TITLE_FUSION_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* IntroScreen.rb at its 40 frames a second: the two close 4 px a frame of its 512 px wide screen from 550 apart, whiten over the last part, and the
 * fused one holds 150 frames */
enum { TFU_FPS = 40, TFU_SLIDE = 138, TFU_WHITE_FROM = 113, TFU_HOLD = 150, TFU_FEET = 238, TFU_TRIES = 64 };

/* Forgets the pair and frees its pictures */
void title_fusion_stop(void);
/* Once a frame while the animation is on show: `now_ms` is real time (not the game speed's). Loads the pictures it needs */
void title_fusion_update(float now_ms);
/* Draws the two or the fused one on the top screen, in its own pixels (UI_PHYS_TOP). False when there is nothing to draw */
bool title_fusion_draw(float now_ms);

#ifdef __cplusplus
}
#endif
#endif
