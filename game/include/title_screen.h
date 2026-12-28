/*
 * title_screen: upstream's title (src/ui/handlers/title-ui-handler.ts, the options from title-phase.ts's showOptions).
 *
 * Top screen: the biome background of the last save (or the plains) and the logo from gfx.pak at upstream's place (centred,
 * 8 px from the top). Bottom screen: the option list in its corner: Continue (only with a last save), New Game, Load Game, Run History
 * (history_screen.h) and, last,
 * the custom content's own "Nemesis Radar" (radar_screen.h: a read-only look at the remembered enemies; upstream has no such entry)
 * "Achievements" (achv_screen.h: the custom achievements and their rewards), "Stats" (gamestats_screen.h: upstream's Game Stats), and "Capsule Machine" (gacha_screen.h: the voucher-to-egg machines; upstream reaches them from the in-run menu, which this app has only
 * with Save and Quit so far), plus the session-only "Football Playoff" mode (football_screen.h). A custom run (custom_run.h) is started from New Game's run settings (run_settings.h) and loaded from Load
 * Game, where it is labelled Custom.
 *
 * "Settings" (settings_screen.h: the options of upstream's menu that the port obeys) comes after the Pokedex.
 *
 * "Hall of Fame" (halloffame_screen.h: the teams that won a run, with the fusions as they were drawn; the port's own entry, lorenzo 2026-12-26) comes right after Run History.
 *
 * The timed events (events_view.h) are listed on the bottom screen: a window beside the option list (ON NOW, COMING UP, LATER). Controls
 * (lorenzo 2026-12-28): Left goes to that list, Up / Down step through it, A shows the picked event's window at the bottom of the top screen, Right
 * goes back to the option list. A tap on a row picks it and shows the window.
 *
 * After a Classic (Fusion) run the top screen has Infinite Fusion's title animation (title_fusion.h), with the logo lower, on the horizon.
 *
 * Not on it, on purpose: Daily Run (it is a New Game's Mode row value), the player count and the account line (the
 * game is fully offline), the splash message and the version text.
 */
#ifndef GM_TITLE_SCREEN_H
#define GM_TITLE_SCREEN_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { TITLE_CONTINUE, TITLE_NEW_GAME, TITLE_LOAD_GAME, TITLE_HISTORY, TITLE_RADAR, TITLE_CAPSULE, TITLE_FOOTBALL, TITLE_ACHIEVEMENTS, TITLE_STATS, TITLE_EGGLIST, TITLE_POKEDEX, TITLE_SETTINGS, TITLE_HALL_OF_FAME } title_choice;

typedef struct {
  bool can_continue;   /* shows the Continue entry */
  int biome;           /* BiomeId of the background, -1 = the plains */
  void (*on_choose)(title_choice c, void* arg);
  void* arg;
  bool fusion;         /* the last run played was a Classic (Fusion) one: the top screen has title_fusion.h's animation */
} title_args;

/* Makes the title the screen (ui_set, with a fade). */
void title_screen_open(const title_args* a);

/* The title's top screen alone, for a screen that opens over the save slots and has no save to show (Challenge Select). */
void title_backdrop_draw(void);

#ifdef __cplusplus
}
#endif
#endif
