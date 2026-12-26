/*
 * PokeRogue 3DS: the game app.
 *
 * Boots into the title (app_flow.c: Continue, New Game and Load Game with five save slots). A run is game-core's run
 * loop; run_screen.c shows it with the battle screen (battle_events.c turns the turns' events into screen events), the
 * party and summary screens (game/menus), the reward and biome screens, the Poke Ball list and option lists, and saves it
 * at every save point. See run_screen.h for what is still a stand-in (the developer's starters, game over without an app around).
 *
 * Debug file: sdmc:/3ds/pokerogue/rundriver.txt, optional. Lines "seed=<24 characters>" and
 * "starters=<species id>,<species id>..." fix the first New Game of a session (for repeatable test runs). A line "capsule=<1..25>" opens
 * the capsule-machine preview (a debug view with fixed results, capsule_screen.h) before the title.
 * A line "mystery=<name or number>[,<wave>]" (for example "mystery=weirdDream" or "mystery=weirdDream,30") makes the first plain wave from <wave>
 * on (default 1, never a multiple of 10) that encounter, once per run, whatever its own wave window or rarity, so a Rogue-tier one can be played
 * without waiting for the draw; its party rules still apply (Weird Dream needs three Pokemon). The name is the locale namespace (me_flow.c).
 * Classic runs only; Custom runs ignore it, except for lorenzo's own Bizarre encounters ("mystery=darby,5" in a Bizarre run with four Pokemon).
 * Debug only: the line is absent on a normal install.
 * With no such line the encounters spawn by upstream's own rules (waves, weights, biomes, spawn chance): the hook is off.
 *
 * START + SELECT quits.
 */
#include <3ds.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_flow.h"
#include "battle_anim.h"
#include "battle_event_store.h"
#include "battle_view.h"
#include "bgm.h"
#include "candy_bar.h"
#include "field_panel.h"
#include "game_settings.h"
#include "i18n.h"
#include "me_flow.h"
#include "menus.h"             /* menu_sprite_set_experimental */
#include "mui.h"
#include "pak.h"
#include "rr.h"
#include "run_screen.h"
#include "run_settings.h"
#include "save.h"
#include "snd.h"
#include "system_data.h"
#include "ui.h"
#include "ui_widgets.h"
#include "party_screen.h"
#include "runtime_limits.h"

/* Strong override of libctru's weak startup default, used by 3DSX and CIA. */
u32 __stacksize__ = POKEROGUE_MAIN_STACK_BYTES;

/* ------------------------------------------------------------------ boot */

/* sdmc:/3ds/pokerogue/rundriver.txt (see the header comment) */
static void read_driver_file(rs_config* cfg) {
  app_debug_capsule(0);
  static char seed[160];
  FILE* f = fopen("sdmc:/3ds/pokerogue/rundriver.txt", "r");
  if (!f) return;
  char line[160];
  while (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!strncmp(line, "seed=", 5) && line[5]) {
      snprintf(seed, sizeof seed, "%s", line + 5);
      cfg->seed = seed;
    } else if (!strncmp(line, "capsule=", 8)) {
      app_debug_capsule(atoi(line + 8)); /* anything outside 1..25 is ignored there */
    } else if (!strncmp(line, "touch=", 6)) { /* "touch=<frame>:<x>,<y>": a tap at that frame (emulator runs have no touch) */
      unsigned fr = 0;
      int tx = 0, ty = 0;
      if (sscanf(line + 6, "%u:%d,%d", &fr, &tx, &ty) == 3) ui_debug_touch(fr, (float)tx, (float)ty);
    } else if (!strncmp(line, "mystery=", 8)) {
      int min_wave = 1;
      char* comma = strchr(line + 8, ',');
      if (comma) {
        *comma = 0;
        min_wave = atoi(comma + 1);
      }
      gc_debug_force_mystery(me_flow_type_from_name(line + 8), min_wave); /* an unknown name turns it off */
    } else if (!strncmp(line, "starters=", 9)) {
      cfg->n_starters = 0;
      for (char* t = strtok(line + 9, ", "); t && cfg->n_starters < 6; t = strtok(NULL, ", "))
        cfg->starters[cfg->n_starters++] = atoi(t);
    }
  }
  fclose(f);
}

static void fatal(const char* msg) {
  /* no packs: say so on the bottom screen until START */
  while (aptMainLoop()) {
    hidScanInput();
    if (hidKeysDown() & KEY_START) break;
    rr_frame_begin();
    rr_target(RR_TOP, RR_RGBA(0, 0, 0, 255));
    rr_target(RR_BOTTOM, RR_RGBA(0x20, 0, 0, 255));
    rr_text_sys(8, 8, 0.5f, msg, RR_RGBA(0xff, 0xff, 0xff, 255));
    rr_frame_end();
  }
}

/* Y on the battle screen (battle_view.h): the next game speed. It lasts for the session, and the run settings screen opens on it (app_flow.c),
 * which keeps it on the card once a run is started from there. */
static const char* speed_key(bool step) {
  int speed = rset_speed_from_scale(ui_game_speed());
  if (step) {
    speed = rset_next_speed(speed);
    ui_set_game_speed(rset_time_scale(speed));
  }
  return rset_speed_key(speed);
}

/* Settings' volumes (game_settings.h) reach the sound layer: the music (the player multiplies it with its fade) and the effects */
/* A rectangle of the field (its coordinates) for the GPU's scissor on the top screen, which a move's background uses to draw the bands round the field
 * (battle_anim.h: ba_set_clip). The field is drawn zoomed about (160, 132) at the origin (40, 30), as rr_draw does it; mui_clip adds the menus' origin. */
static void field_clip(float x, float y, float w, float h) {
  const float z = bv_field_zoom();
  /* every edge is rounded the same way, so two rectangles that share one (the field and its band) share the pixel: none is drawn into twice */
  const float x0 = roundf(160 + (x - 160) * z), x1 = roundf(160 + (x + w - 160) * z);
  const float y0 = roundf(132 + (y - 132) * z), y1 = roundf(132 + (y + h - 132) * z);
  mui_set_origin(RR_TOP, 40, 30);
  mui_clip(x0, y0, x1 - x0, y1 - y0);
}
static void field_clip_off(void) { mui_clip_off(); }

static void on_gain(float music, float sound) {
  (void)music;
  bgm_refresh_volume();
  snd_sfx_volume(sound);
}

/* Window Type (Settings): the one style every window, the message strip's background and the name box are drawn with, in both layers that draw them */
static void on_window_style(int style) {
  ui_set_window_style(style);
  mui_set_window_style(style);
}

int main(void) {
  osSetSpeedupEnable(true); /* no-op on Old 3DS */
  if (!rr_init()) return 1;
  if (pak_mount_default() <= 0) {
    fatal("PokeRogue 3DS\n\nNo asset packs found, inside\nthe app or in sdmc:/3ds/pokerogue/\n\nSee sd-builder/README.md\nfor how to build them.\n\nSTART: quit");
    rr_exit();
    return 0;
  }
  snd_init();
  save_init();
  {
    /* the options of the Settings screen, kept on the card: in force from the start (a missing or unreadable file is the defaults) */
    gset_values gv;
    gset_load(&gv);
    gset_set_sound_hook(on_gain);
    gset_set_window_hook(on_window_style);   /* before gset_set: the style on the card is in force from the first frame */
    gset_set(&gv);
    bv_set_options(gset_hp_ms, gset_exp_ms, gset_move_anims);
    bv_set_type_icons(gset_type_icons);
    menu_sprite_set_experimental(gset_exp_sprites);
  }
  srand((unsigned)osGetTime());
  ui_init();
  gc_system_set_candy_hook(candybar_note);   /* a starter's candy slides the candy bar in once the run's screen settles (candy_bar.h) */
  bv_set_speed_hook(speed_key);
  bv_set_real_clock(ui_real_now);   /* a Pokemon's frame loop is not sped up by the game speed (battle_view.h) */
  mui_set_real_clock(ui_real_now);   /* nor is a sprite or an icon's bob on the menus' screens (mui.h) */
  bv_set_field_view(fp_draw);
  bv_set_field_touch(fp_touch);
  ba_set_reclaim(mui_reclaim_images);   /* a move's background that will not load frees the menus' idle icon sheets and tries again (battle_anim.h) */
  ba_set_clip(field_clip, field_clip_off);   /* a move's background is mirrored out over the top screen's bands instead of repeating (battle_anim.h) */
  ps_init();
  rs_config cfg;
  memset(&cfg, 0, sizeof cfg);
  cfg.entropy = (uint32_t)osGetTime();
  read_driver_file(&cfg);
  app_start(&cfg);
  /* play time (Game Stats): the real time of each frame, folded into the profile at its next save (system_data.h) */
  u64 last_ms = osGetTime();
  while (ui_tick()) {
    const u64 now_ms = osGetTime();
    sysd_play_tick(now_ms > last_ms ? (uint32_t)(now_ms - last_ms) : 0u);
    last_ms = now_ms;
  }
  bes_shutdown();
  snd_exit();
  rr_exit();
  return 0;
}
