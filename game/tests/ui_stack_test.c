/* ui_stack_test: the real game/source/ui.c (its screen stack, its fades and its input) over a fake libctru (ui_stack_fake/3ds.h) and stand-in screens.
 *
 * Why it exists: leaving the Egg Summary froze the game (lorenzo, 2026-12-30). The summary is a UI_FADE screen, so ui_pop() only STARTS a fade and the screen
 * leaves at its black point, but the run driver went on at once (ui_pop(); pump()): the reward screen it opened was put on the stack while the summary was
 * still there, and the pop at black took the reward screen off. What stayed was the summary, which had already said it was leaving and answered nothing. The
 * run test (runtest.c) fakes the whole stack, so it could not see that. ui_pop_then (ui.h) is the way out: it runs the callback after the screen is gone.
 *
 *   make ui_stack_test && build/ui_stack_test          UI_STACK_C=<copy of ui.c> UI_STACK_OUT=<exe> makes the same test over another copy (ui_stack_plant.sh)
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "3ds.h"
#include "achv_toast.h"
#include "bgm.h"
#include "bgm_bar.h"
#include "candy_bar.h"
#include "game_settings.h"
#include "screen_clip.h"
#include "snd.h"
#include "tween.h"
#include "ui.h"

static int g_fail;
#define CHECK(c, ...)                              \
  do {                                             \
    if (!(c)) {                                    \
      fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); \
      fprintf(stderr, __VA_ARGS__);                \
      fprintf(stderr, "\n");                       \
      g_fail++;                                    \
    }                                              \
  } while (0)

/* ------------------------------------------------------------------ the fake machine ui.c sits on */
static u64 g_time_ms = 1000;
static bool g_alive = true;
static u32 g_down, g_held, g_up;
u64 osGetTime(void) { return g_time_ms; }
bool aptMainLoop(void) { return g_alive; }
void hidScanInput(void) {}
u32 hidKeysDown(void) { return g_down; }
u32 hidKeysHeld(void) { return g_held; }
u32 hidKeysUp(void) { return g_up; }
void hidTouchRead(touchPosition* p) { p->px = p->py = 0; }

void atoast_update(float dt) { (void)dt; }
bool atoast_active(void) { return false; }
void atoast_draw(void) {}
void bgm_tick(float dt) { (void)dt; }
void bgm_settings_tick(void) {}
void bgmbar_update(float dt) { (void)dt; }
bool bgmbar_active(void) { return false; }
void bgmbar_draw(void) {}
void candybar_update(float dt) { (void)dt; }
bool candybar_active(void) { return false; }
void candybar_draw(void) {}
void clip_off(void) {}
bool gset_audio_enabled(void) { return false; }
float ease(ease_fn f, float t) { (void)f; return t < 0 ? 0 : t > 1 ? 1 : t; }
bool snd_ready(void) { return false; }
int snd_loop_start(const char* k, float v) { (void)k, (void)v; return -1; }
void snd_loop_stop(int h) { (void)h; }
void snd_loop_volume(int h, float v) { (void)h, (void)v; }
bool snd_sfx_play(const char* k) { (void)k; return false; }
bool snd_sfx_play_ex(const char* k, float v, float r) { (void)k, (void)v, (void)r; return false; }
float snd_sfx_seconds(const char* k) { (void)k; return 0; }
void snd_update(void) {}
void rr_frame_begin(void) {}
void rr_frame_end(void) {}
void rr_target(rr_screen s, rr_color c) { (void)s, (void)c; }
void rr_set_origin(rr_screen s, int x, int y) { (void)s, (void)x, (void)y; }
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
void rr_set_blend(rr_blend b) { (void)b; }
void rr_set_grey(int a) { (void)a; }
void rr_set_tone(int r, int g, int b) { (void)r, (void)g, (void)b; }
void rr_set_zoom(float z, float x, float y) { (void)z, (void)x, (void)y; }

/* one frame, 17 ms of the real clock */
static void frame(void) {
  g_time_ms += 17;
  ui_tick();
  g_down = g_held = g_up = 0;
}
static void frames(int n) {
  while (n-- > 0) frame();
}
/* until no fade runs (a full fade is 600 ms of game time, 3 x faster at Normal: 40 frames at speed 1 is plenty) */
static void settle(void) {
  for (int i = 0; i < 400 && ui_busy(); i++) frame();
  CHECK(!ui_busy(), "a fade never ended");
  frames(2);
}

/* ------------------------------------------------------------------ the stand-in screens */
static char g_log[4096];
static void say(const char* what) {
  strncat(g_log, what, sizeof g_log - strlen(g_log) - 2);
  strcat(g_log, ";");
}
static bool log_is(const char* want) {
  if (strcmp(g_log, want)) {
    fprintf(stderr, "  log is   \"%s\"\n  wanted   \"%s\"\n", g_log, want);
    return false;
  }
  return true;
}

/* the battle screen under everything */
static void base_resume(ui_screen* s) { (void)s; say("base-resumed"); }
static ui_screen g_base = {"base", 0, NULL, NULL, base_resume, NULL, NULL, NULL, NULL, NULL, NULL};

/* the reward screen (reward_host.c): an overlay with no fade, put on the stack by the driver */
static void rewards_leave(ui_screen* s) { (void)s; say("rewards-left"); }
static void rewards_enter(ui_screen* s) { (void)s; say("rewards-in"); }
static ui_screen g_rewards = {"rewards", UI_OVERLAY, rewards_enter, rewards_leave, NULL, NULL, NULL, NULL, NULL, NULL, NULL};

/* the Egg Summary: UI_FADE, B leaves once; every button after that is swallowed, as in egsummary_screen.c (S.left) */
enum { LEAVE_THEN, LEAVE_PLAIN_POP };
static int g_leave_how = LEAVE_THEN;
static bool g_left;
static int g_driver_runs;
static void driver(void* arg) { /* run_screen.c's pump: the step after the eggs opens the reward screen */
  (void)arg;
  g_driver_runs++;
  say("driver");
  ui_push(&g_rewards);
}
static void summary_leave(ui_screen* s) { (void)s; say("summary-left"); }
static bool summary_input(ui_screen* s, ui_button b) {
  (void)s;
  if (g_left) return true;
  if (b != BTN_CANCEL) return false;
  g_left = true;
  if (g_leave_how == LEAVE_THEN) {
    ui_pop_then(driver, NULL);
  } else {
    ui_pop();   /* what run_screen.c did before: the driver goes on while the fade is still running */
    driver(NULL);
  }
  return true;
}
static ui_screen g_summary = {"summary", UI_FADE, NULL, summary_leave, NULL, summary_input, NULL, NULL, NULL, NULL, NULL};

/* a screen with the fade that does not care what comes after it */
static ui_screen g_plain_fade = {"plain-fade", UI_FADE, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL};

static void push_screen(void* arg) { ui_push((ui_screen*)arg); }   /* the callback's own argument: a screen the driver opens */

static void start_stack(void) {
  ui_init();
  ui_set(&g_base);
  settle();
  ui_push(&g_summary);   /* the summary opens with a fade */
  settle();
  g_log[0] = 0;
  g_left = false;
  g_driver_runs = 0;
  g_leave_how = LEAVE_THEN;
  CHECK(ui_depth() == 2 && ui_top() == &g_summary, "the summary did not open over the base (depth %d)", ui_depth());
}

static void press_cancel(void) {
  ui_inject(BTN_CANCEL);
  frame();
}

int main(void) {
  /* ---- 1. the Egg Summary's exit: B, the fade, the driver goes on after the summary is gone and puts the reward screen on top ---- */
  start_stack();
  press_cancel();
  CHECK(ui_busy(), "B on the summary did not start a fade");
  CHECK(g_driver_runs == 0, "the driver went on before the summary had left (it ran %d times)", g_driver_runs);
  CHECK(ui_top() == &g_summary, "the summary left before the fade was black");
  settle();
  CHECK(g_driver_runs == 1, "the driver ran %d times, once was wanted", g_driver_runs);
  CHECK(ui_depth() == 2, "the stack is %d deep, base and rewards were wanted", ui_depth());
  CHECK(ui_top() == &g_rewards, "the top screen is %s, the rewards were wanted", ui_top() ? ui_top()->name : "(none)");
  CHECK(log_is("summary-left;base-resumed;driver;rewards-in;"), "order of events");
  /* the screen on top answers: a summary left behind would swallow this */
  CHECK(strcmp(ui_top()->name, "summary") != 0, "the summary is the top screen");

  /* ---- 2. the same without ui_pop_then, as it was: the summary stays on top, answering nothing (this is the hazard, kept as a test of ui.c's own rule) ---- */
  start_stack();
  g_leave_how = LEAVE_PLAIN_POP;
  press_cancel();
  settle();
  CHECK(ui_top() == &g_summary && ui_depth() == 2, "a plain ui_pop then a push is no longer the trap it was: ui.c's fade rule changed (top %s, depth %d); revisit ui_pop_then",
        ui_top() ? ui_top()->name : "(none)", ui_depth());
  CHECK(strstr(g_log, "rewards-left") != NULL, "the pop at black did not take the reward screen off");
  CHECK(strstr(g_log, "summary-left") == NULL, "the summary left after all");

  /* ---- 3. a screen with no fade: gone at once, then the callback ---- */
  ui_init();
  ui_set(&g_base);
  settle();
  ui_push(&g_rewards);
  settle();
  g_log[0] = 0;
  g_driver_runs = 0;
  ui_pop_then(driver, NULL);
  CHECK(!ui_busy(), "a screen with no fade started one");
  CHECK(g_driver_runs == 1 && ui_depth() == 2 && ui_top() == &g_rewards, "no-fade pop: the callback ran %d times, top %s depth %d", g_driver_runs,
        ui_top() ? ui_top()->name : "(none)", ui_depth());
  CHECK(log_is("rewards-left;base-resumed;driver;rewards-in;"), "no-fade pop: order of events");

  /* ---- 4. no callback: just the pop ---- */
  start_stack();
  ui_pop_then(NULL, NULL);
  settle();
  CHECK(ui_depth() == 1 && ui_top() == &g_base, "no callback: top %s depth %d", ui_top() ? ui_top()->name : "(none)", ui_depth());

  /* ---- 5. a fade already running (the next wave's own): the pop and the callback happen at once, in order ---- */
  start_stack();
  ui_fade(250, 100, 250, NULL, NULL);
  ui_pop_then(driver, NULL);
  CHECK(g_driver_runs == 1 && ui_top() == &g_rewards && ui_depth() == 2, "fade running: callback ran %d times, top %s", g_driver_runs, ui_top() ? ui_top()->name : "(none)");
  CHECK(log_is("summary-left;base-resumed;driver;rewards-in;"), "fade running: order of events");
  settle();
  CHECK(ui_top() == &g_rewards && ui_depth() == 2, "fade running: the stack changed when the fade ended");

  /* ---- 6. the callback puts a fading screen on the stack (a screen that is opened with a fade, from the driver): it lands on top of the base, once ---- */
  start_stack();
  ui_pop_then(push_screen, &g_plain_fade);
  settle();
  CHECK(ui_depth() == 2 && ui_top() == &g_plain_fade, "a fading screen pushed by the callback: top %s depth %d", ui_top() ? ui_top()->name : "(none)", ui_depth());

  /* ---- 7. two summaries in a row (two waves with eggs): each one's exit goes on ---- */
  start_stack();
  press_cancel();
  settle();
  CHECK(g_driver_runs == 1 && ui_top() == &g_rewards, "first summary: driver ran %d times, top %s", g_driver_runs, ui_top() ? ui_top()->name : "(none)");
  ui_pop();   /* the reward screen is answered */
  g_left = false;
  ui_push(&g_summary);
  settle();
  CHECK(ui_depth() == 2 && ui_top() == &g_summary, "second summary did not open (top %s)", ui_top() ? ui_top()->name : "(none)");
  press_cancel();
  settle();
  CHECK(g_driver_runs == 2 && ui_depth() == 2 && ui_top() == &g_rewards, "second summary: driver ran %d times, top %s depth %d", g_driver_runs,
        ui_top() ? ui_top()->name : "(none)", ui_depth());

  if (g_fail) {
    fprintf(stderr, "ui_stack_test: %d FAILED\n", g_fail);
    return 1;
  }
  printf("ui_stack_test: all passed\n");
  return 0;
}
