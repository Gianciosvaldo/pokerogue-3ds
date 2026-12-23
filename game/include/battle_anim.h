/*
 * battle_anim: upstream's battle animation player (BattleAnim in src/data/battle-anims.ts).
 *
 * Plays the animation files upstream plays (battle-anims/<move>.json, common-<anim>.json,
 * <charge anim>.json, read from data.pak): every 50 ms the next frame places the animation's
 * graphic cells (images/battle_anims/<graphic>, 96x96 cells "0", "1"...) and copies of the
 * user's and target's sprites, relative to where the user and target stand; timed events play
 * sounds (audio/battle_anims/..., or the user's cry) and add or move a background. While it
 * plays, the real user and target sprites are hidden.
 *
 * Moves missing a file fall back as upstream does (TACKLE for attacks, FOCUS_ENERGY for
 * self-status moves, TAIL_WHIP otherwise). Not done yet: the tone's grey part (tone[3]),
 * Substitute, and the frames' color/flash fields (upstream ignores them too).
 *
 * The 400x240 top screen shows 40 px more on each side and 30 px more above and below upstream's
 * 320x180 field: the background tiles over all of it, and battle_view draws the border under the
 * field while an animation plays, so the graphics run across it.
 */
#ifndef GM_BATTLE_ANIM_H
#define GM_BATTLE_ANIM_H

#include <stdbool.h>

#include "rr.h"

/* A field position as the battle screen shows it (upstream's Pokemon container and sprite). */
typedef struct {
  bool on_field;
  bool player;
  float x, y;             /* the Pokemon's position (its sprite's bottom centre) */
  float half_h;           /* half the sprite's displayed height */
  const rr_frame* frame;  /* the sprite's current frame (copies follow its animation) */
  int species;            /* for the cry */
  bool visible;           /* the Pokemon itself (not just its sprite) is shown: false while it's in
                           * the air or underground, and then its copies aren't drawn either */
  bool mirror;            /* the frame is shown flipped left to right, and so are its copies (an Infinite Fusion picture seen from behind) */
  float art;              /* the copies' scale besides the animation's own; 0 = 1 */
} ba_mon;

typedef enum { BA_MOVE, BA_COMMON, BA_CHARGE } ba_kind;

/* Where the battle screen draws each layer (upstream's field container order):
 * BELOW_ENEMY after the arena, MID between the enemy and the player, TOP over both. */
typedef enum { BA_LAYER_BELOW_ENEMY, BA_LAYER_MID, BA_LAYER_TOP } ba_layer;

/* Reads a move's animation (and its fallback) and loads its graphics, backgrounds and sounds.
 * Call between scenes: this reads the SD card. */
void ba_preload_move(int move);
/* Frees the move and charge animations and their images (common animations stay). */
void ba_drop_moves(void);
/* Frees the animation images that nothing is playing, for texture memory a Pokemon's sprite needs. They load again when a move
 * plays. Does nothing, and returns false, while an animation plays. */
bool ba_release_graphics(void);
/* A function that frees the texture memory the menus left idle (their icon sheets) and returns how many it freed. A background image that
 * fails to load while its animation plays calls it once, forgets the failed load and loads the image again (what the battle screen
 * does for a Pokemon's sprite). Unset: no second try. */
void ba_set_reclaim(int (*reclaim)(void));
/* Clips the drawing to a rectangle of the field (its coordinates) and lifts the clip again; the battle screen gives them, because only it knows the
 * field's zoom. With them a move's background is drawn as upstream draws it inside the 320 x 180 field, and the 40 px bands the top screen adds at the
 * sides and the 30 px ones above and below hold that picture mirrored out from the field's edges (as the biome's background is: field_border.h).
 * Upstream's backgrounds are tiles drawn for that one field (Giga Drain's and Misty Terrain's are 256 x 144, 1.25 times over exactly 320 x 180),
 * so repeating them past the edge showed a hard seam where the bands begin. Unset: the tiles repeat, as before. */
void ba_set_clip(void (*clip)(float x, float y, float w, float h), void (*clip_off)(void));
/* One line about the last animation played (the file used, whether its images were found, how many sounds played), for the debug row. A "+"
 * after the background's "ok" or "MISS" says that its first load failed and the idle menu sheets were freed for a second try. */
void ba_debug_text(char* out, size_t n);

/* Starts an animation: kind and id (MoveId, CommonAnim or ChargeAnim), the user's and the
 * target's battler index (target < 0: the user), the field. Returns false when nothing plays
 * (no animation, or the target isn't on the field); then ba_active() is false. */
bool ba_play(ba_kind kind, int id, int user, int target, const ba_mon field[4]);
bool ba_active(void);
/* Advances the animation; `field` gives the current sprite frames. */
void ba_update(float dt, const ba_mon field[4]);
/* Draws one layer (in the field's coordinates). */
void ba_draw(ba_layer layer, const ba_mon field[4]);
/* Whether the battler's real sprite is hidden: during an animation it takes part in, and after a
 * move with HIDE_USER / HIDE_TARGET (until the screen shows a new Pokemon there). */
bool ba_hidden(int battler);
void ba_show(int battler);

/* Animation details (pure logic helpers for tone gray math and Substitute target selection). */

/* Applies tone gray (luma desaturation) and RGB tone offset based on upstream's sprite fragment shader
 * (sprite-frag-shader.frag lines 218-222). tone is [r, g, b, gray] where gray is 0..255 (or 0..1 scaled). */
void anim_apply_tone_gray(uint8_t r, uint8_t g, uint8_t b, uint8_t a, const int16_t tone[4], uint8_t out_rgb[3]);

/* Determines whether an animation target should be directed at the Substitute doll sprite instead of
 * the target Pokemon sprite based on upstream's BattleAnim.play / getGraphicFrameData
 * (battle-anims.ts lines 778 & 852: `onSubstitute && user !== target ? target.getTag(BattlerTagType.SUBSTITUTE) : null`).
 * Returns true if the Substitute doll sprite is targeted. */
bool anim_get_target_is_substitute(int user_battler, int target_battler, bool on_substitute, bool target_has_substitute);

#endif
