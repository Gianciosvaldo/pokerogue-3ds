/*
 * bgm_bar: upstream's BgmBar (src/ui/containers/bgm-bar.ts), the "Music: <track>" banner that slides in from the left edge of the top screen when
 * START opens the in-run menu and slides out when it closes. One service for the whole app, like the achievement bar (achv_toast.h): the menu calls
 * bgmbar_show, ui_tick runs bgmbar_update and draws the bar over every screen (bgmbar_draw), so the slide out plays on after the menu has left.
 *
 * Words: "bgmName:music" ("Music: "), then the track's name as AudioManager.getRealBgmName gives it: bgmName:<camelCase of the track> of the locale,
 * or bgmName:missingEntries with the track in Title Case when the locale has none (so a track the locale does not list shows as e.g. "Bw/victory
 * Trainer", as it does upstream). The project's own tracks ("custom/dio") have no entry: they show that way until they are given names.
 *
 * The track is the one the music player has (bgm_current), remembered from the last one that played: upstream sets the bar's text as each track
 * starts and keeps it when the music stops. With none ever played the bar stays away (toggleBgmBar's empty-text rule).
 *
 * Timing and art as upstream's: the slide takes 500 ms (Sine.easeInOut) each way, starting from where the bar is; the bar's width is its text's
 * plus 23, at most 230, its height the text's plus 20, at most 100; the text wraps at 920 / 6 px; art `bgm_bar` (118 x 31, a 9-slice with 0 / 0 /
 * 10 / 10 px borders), text at (+10, +10) from the art's corner, which sits 5 px beyond the field's top left (upstream's -5, -5).
 *
 * Differences, on purpose: the bar hugs the top screen's own left edge (the 320 px field is centred on the 400 px screen: x -40 in field
 * coordinates), and it slides its whole width out of sight and is not drawn at rest (upstream's constant 150 px would leave a long name's bar
 * sticking out when closed); there is no "show BGM bar" setting and no first-menu tutorial pause.
 */
#ifndef GM_BGM_BAR_H
#define GM_BGM_BAR_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BGMBAR_TRACK_BYTES 96
#define BGMBAR_TEXT_BYTES 256

/* BgmBar.toggleBgmBar(visible): the slide goes the way asked from where the bar is now, over 500 ms. Nothing happens while no track has played. */
void bgmbar_show(bool visible);

/* ui_tick: time passes, dt in ms of game time; the track the music player has is looked at (so the bar names the last one that played) */
void bgmbar_update(float dt);

/* ui_tick, once per physical screen after the screens and the fade: draws the bar on the top screen (nothing on the bottom one, nothing at rest) */
void bgmbar_draw(void);

/* The bar is on screen or sliding. */
bool bgmbar_active(void);

/* How far in it is: 0 = away, 1 = in place */
float bgmbar_slide(void);

/* AudioManager.getRealBgmName: the track's name for the bar ("Wild Battle"), into out */
void bgmbar_track_name(const char* track, char* out, size_t n);

/* "Music: " and the name, into out */
void bgmbar_text(const char* track, char* out, size_t n);

/* upstream's toCamelCase / toTitleCase (src/utils/strings.ts, splitWords), for the names of the bgm tracks */
void bgmbar_camel(const char* in, char* out, size_t n);
void bgmbar_title(const char* in, char* out, size_t n);

/* Forgets the track and puts the bar away (tests, a reset) */
void bgmbar_reset(void);

#ifdef __cplusplus
}
#endif
#endif
