#ifndef FOOTBALL_RENDER_H
#define FOOTBALL_RENDER_H
#include <citro2d.h>
#include "menus.h"
#include "playcall_ui.h"
#include "football_defense.h"
#define FB_RENDER_ACTOR_CAP 22
#define FB_RENDER_TEXTURE_BUDGET (4u * 1024u * 1024u)

typedef struct {
    C2D_TextBuf text;
    menu_sprite sprites[FB_RENDER_ACTOR_CAP];
    rr_tex *compact[FB_RENDER_ACTOR_CAP];
    rr_frame compact_frame[FB_RENDER_ACTOR_CAP];
    size_t sprite_bytes[FB_RENDER_ACTOR_CAP], total_sprite_bytes;
    uint8_t weather,terrain;          /* what the field shows (FootballWeather, FootballTerrain; the screen holds the old ones while a summon message is up) */
    float flash;                      /* a lightning strike's flash: 1 at the strike, fading to 0 (set by the screen) */
    int8_t base[FB_RENDER_ACTOR_CAP]; /* the colour of each player's base before the snap: +1 green (the weather or terrain helps him), -1 red (it hurts him), 0 plain; the screen sets it every frame */
    const char *message;              /* a line that stands in the scoreboard's place (a summon: "Pelipper summoned the rain"), or NULL; the screen sets it every frame */
} FootballRenderer;

/* After rr_init; renderer should be static/heap, zero initialized.
 * Caller frees it before rr_exit. Loading happens only between matches. */
bool football_render_init(FootballRenderer *renderer);
/* Synchronize GPU work before clearing/reloading borrowed sprite textures. */
void football_render_clear_sprites(FootballRenderer *renderer);
void football_render_free(FootballRenderer *renderer);
bool football_render_load_front(FootballRenderer *renderer, unsigned slot,
                                const menu_mon *mon);
/* Live mode snapshots one existing front frame into <=64x64 texture storage. */
bool football_render_load_compact(FootballRenderer *renderer,unsigned slot,const menu_mon *mon);
const rr_frame *football_render_front_frame(const FootballRenderer *renderer,
                                            unsigned slot, uint32_t animation_ms);
/* The caller draws inside its own rr frame. */
bool football_render_draw_sprite(const rr_frame *front, float x, float y,
                                 float scale, bool faces_left);
/* The same sprite stretched (factors on top of scale) and turned about (x, y), the middle of its untrimmed frame; angle in
 * radians as citro2d takes it. Stretch 1 and angle 0 draw exactly as above. */
bool football_render_draw_sprite_pose(const rr_frame *front, float x, float y,
                                      float scale, bool faces_left,
                                      float stretch_x, float stretch_y, float angle);
#endif
