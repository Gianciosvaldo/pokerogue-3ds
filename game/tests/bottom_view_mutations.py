#!/usr/bin/env python3
"""Mutation check of the battle screen's X (bottom-screen view) and Y (game speed) hotkeys, the same method as capsule_mutations.py.

Each mutation is one textual change to a file under game/, applied in place, built into the host test that should notice it, run, and always
restored. KILLED: it builds and the test fails. SURVIVED: it builds and the test still passes. INVALID: the pattern did not match exactly
once, or the build failed (nothing was shown either way). Exit 1 on any SURVIVED or INVALID.

  python3 game/tests/bottom_view_mutations.py            # every mutation
  python3 game/tests/bottom_view_mutations.py 3 7        # only these numbers

Not covered (bv_begin cannot be built in a host test): the held-key flags being cleared when a battle begins. The HUD row's draw call in bv_draw
is not reached by the host test either (it calls draw_bottom_hud itself), so there is no mutation for a missing call; a look at the screen is what covers it.
"""
import os
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
TESTS = os.path.join(ROOT, "game", "tests")

BV = "game/source/battle_view.c"
RSC = "game/source/run_screen.c"
RS = "game/source/run_settings.c"
AF = "game/source/app_flow.c"
VT = (TESTS, "bottom_view_test", ["build/bottom_view_test"])
ST = (TESTS, "run_settings_test", ["build/run_settings_test"])
FT = (TESTS, "flowtest", ["build/flowtest"])
RT = (TESTS, "build/runtest", ["build/runtest", "200", "0"])
RTF = (TESTS, "build/runtest", ["env", "RUNTEST_FUSION=1", "build/runtest", "200", "0"])

# Not a mutation that can be seen: with two views, stepping backwards (g_view + BV_VIEW_COUNT - 1) is stepping forwards. A third view
# makes it one worth a mutation.
# (file under the repo, old text, new text, (cwd, make target, command), what the mutation is)
M = [
    # ---- X: the view
    (BV, "      g_view = (bottom_view)((g_view + 1) % BV_VIEW_COUNT);\n", "", VT, "X changes no view"),
    (BV, "(bottom_view)((g_view + 1) % BV_VIEW_COUNT)", "(bottom_view)(g_view + 1)", VT, "the views do not wrap round"),
    (BV, "      g_view_held = true;\n", "", VT, "a held X repeats the change"),
    (BV, "  if(b==BTN_CYCLE_TERA)g_view_held=false;\n", "", VT, "X is never released"),
    (BV, "  if(b==BTN_CYCLE_TERA)g_view_held=false;\n", "  if(b==BTN_CYCLE_TERA||b==BTN_CYCLE_NATURE)g_view_held=false;\n", VT, "Y's release frees X"),
    (BV, "      g_view = (bottom_view)((g_view + 1) % BV_VIEW_COUNT);\n      ui_play_select();\n", "      g_view = (bottom_view)((g_view + 1) % BV_VIEW_COUNT);\n", VT, "X plays no sound"),
    (BV, "  if (b == BTN_CYCLE_TERA) { /* X: the next bottom-screen view, in any mode (the events play with it too) */", "  if (b == BTN_CYCLE_TERA && B.mode != M_EVENTS) { /* X */", VT, "X does nothing while the events play"),
    (BV, "  if (b == BTN_CYCLE_TERA) { /* X: the next bottom-screen view, in any mode (the events play with it too) */", "  if (b == BTN_CYCLE_TERA && B.mode != M_COMMAND) { /* X */", VT, "X does nothing in the command menu"),
    (BV, "    return true;\n  }\n  if (b == BTN_CYCLE_NATURE && speed_hook) {", "    return false;\n  }\n  if (b == BTN_CYCLE_NATURE && speed_hook) {", VT, "X reports itself unpressed"),
    # ---- Y: the speed
    (BV, "      speed_hook(true);\n", "      speed_hook(false);\n", VT, "Y does not step the speed"),
    (BV, "      speed_hook(true);\n", "      speed_hook(true);\n      speed_hook(true);\n", VT, "Y steps the speed twice"),
    (BV, "      g_speed_held = true;\n", "", VT, "a held Y repeats the step"),
    (BV, "  if(b==BTN_CYCLE_NATURE)g_speed_held=false;\n", "", VT, "Y is never released"),
    (BV, "  if(b==BTN_CYCLE_NATURE)g_speed_held=false;\n", "  if(b==BTN_CYCLE_NATURE||b==BTN_CYCLE_TERA)g_speed_held=false;\n", VT, "X's release frees Y"),
    (BV, "      speed_hook(true);\n      ui_play_select();\n", "      speed_hook(true);\n", VT, "Y plays no sound"),
    (BV, "  if (b == BTN_CYCLE_NATURE && speed_hook) {", "  if (b == BTN_CYCLE_NATURE) {", VT, "Y without a hook takes the key and calls nothing"),
    (BV, "  if (b == BTN_CYCLE_NATURE && speed_hook) {", "  if (b == BTN_CYCLE_NATURE && speed_hook && B.mode != M_EVENTS) {", VT, "Y does nothing while the events play"),
    (BV, "  if (b == BTN_CYCLE_NATURE && speed_hook) {", "  if (b == BTN_CYCLE_NATURE && speed_hook && !B.lvl.on) {", VT, "Y does nothing over the level-up window"),
    # ---- the drawing
    (BV, "  if (g_view == BV_VIEW_DEBUG) draw_debug();", "  draw_debug();", VT, "the debug rows are drawn in both views"),
    (BV, "  if (g_view == BV_VIEW_DEBUG) draw_debug();", "  if (g_view != BV_VIEW_DEBUG) draw_debug();", VT, "the debug rows are drawn in the other view"),
    (BV, "  if (speed_hook) {\n    i18n_t(name", "  if (1) {\n    i18n_t(name", VT, "the speed line is drawn without a hook"),
    (BV, "    i18n_t(name, sizeof name, speed_hook(false), NULL);", "    i18n_t(name, sizeof name, speed_hook(true), NULL);", VT, "drawing the speed line steps the speed"),
    (BV, '  snprintf(x_label, sizeof x_label, "X  Screen: %s", g_view == BV_VIEW_DEBUG ? "Debug" : g_view == BV_VIEW_FIELD ? "Field" : "Standard");', '  snprintf(x_label, sizeof x_label, "X  Screen: %s", "Debug");', VT, "the view's name is always Debug"),
    (BV, '  snprintf(x_label, sizeof x_label, "X  Screen: %s", g_view == BV_VIEW_DEBUG ? "Debug" : g_view == BV_VIEW_FIELD ? "Field" : "Standard");', '  snprintf(x_label, sizeof x_label, "X  Screen: %s", g_view == BV_VIEW_DEBUG ? "Standard" : g_view == BV_VIEW_FIELD ? "Field" : "Debug");', VT, "the view's name is the other one's"),
    # ---- the Field view: the arena flyout's panel (field_panel.c), the third view
    (BV, '"Debug" : g_view == BV_VIEW_FIELD ? "Field" : "Standard");', '"Debug" : g_view == BV_VIEW_FIELD ? "Standard" : "Field");', VT, "the Field view's name is the Standard one's"),
    (BV, "  if (g_view == BV_VIEW_FIELD && field_view_hook && B.mode != M_TARGET && B.mode != M_FIGHT) field_view_hook();", "  if (g_view == BV_VIEW_FIELD && B.mode != M_TARGET && B.mode != M_FIGHT) field_view_hook();", VT, "the panel's hook is called without being set"),
    (BV, "  if (g_view == BV_VIEW_FIELD && field_view_hook && B.mode != M_TARGET && B.mode != M_FIGHT) field_view_hook();", "  if (g_view != BV_VIEW_DEBUG && field_view_hook && B.mode != M_TARGET && B.mode != M_FIGHT) field_view_hook();", VT, "the panel is drawn in the Standard view too"),
    (BV, "  if (g_view == BV_VIEW_FIELD && field_view_hook && B.mode != M_TARGET && B.mode != M_FIGHT) field_view_hook();", "  if (field_view_hook && B.mode != M_TARGET && B.mode != M_FIGHT) field_view_hook();", VT, "the panel is drawn in every view"),
    (BV, "  if (g_view == BV_VIEW_FIELD && field_view_hook && B.mode != M_TARGET && B.mode != M_FIGHT) field_view_hook();", "  if (g_view == BV_VIEW_FIELD && field_view_hook && B.mode != M_FIGHT) field_view_hook();", VT, "the panel is drawn over the target choice's tiles"),
    (BV, "  if (g_view == BV_VIEW_FIELD && field_view_hook && B.mode != M_TARGET && B.mode != M_FIGHT) field_view_hook();", "  if (g_view == BV_VIEW_FIELD && field_view_hook && B.mode != M_EVENTS && B.mode != M_TARGET && B.mode != M_FIGHT) field_view_hook();", VT, "the panel is not drawn while the events play"),
    (BV, "void bv_set_field_view(void (*draw)(void)) { field_view_hook = draw; }", "void bv_set_field_view(void (*draw)(void)) { }", VT, "the panel's hook is never kept"),
    (BV, "void bv_set_field_touch(bool (*touch)(float x, float y)) { field_touch_hook = touch; }", "void bv_set_field_touch(bool (*touch)(float x, float y)) { }", VT, "the panel's taps are never kept"),
    (BV, "  if (g_view != BV_VIEW_FIELD || !field_touch_hook", "  if (!field_touch_hook", VT, "the panel takes taps in the other views"),
    (BV, "    return field_touch(px, py);", "    return false;", VT, "no tap on the panel in the command menu"),
    (BV, "  if (B.mode == M_FIGHT) {\n    if (x < 240 && y >= -48) {", "  if (B.mode == M_FIGHT) {\n    if (y < -48 && field_touch(px, py)) return true;\n    if (x < 240 && y >= -48) {", VT, "the hidden panel takes taps on the move list"),
    (BV, "B.mode != M_TARGET && B.mode != M_FIGHT) field_view_hook();", "B.mode != M_TARGET) field_view_hook();", VT, "the panel is drawn over the move's description"),
    (BV, "#define DESC_MAX_LINES 8", "#define DESC_MAX_LINES 3", VT, "a long description is cut to three lines"),
    (BV, "  ui_window(0, -48 - h, 320, h, WIN_NORMAL);", "  ui_window(0, -48 - DESC_MIN_H, 320, DESC_MIN_H, WIN_NORMAL);", VT, "the description's window does not grow"),
    (BV, "  const float th = text_height(TS_WINDOW, s, &o) + 7;", "  const float th = text_height(TS_WINDOW, s, NULL) + 7;", VT, "the height is measured unwrapped"),
    (BV, "  text_draw(TS_WINDOW, 8, -48 - h + 4, s, &o);", "  text_draw(TS_WINDOW, 8, -48 - DESC_MIN_H + 4, s, &o);", VT, "a long description starts where a short one does"),
    (RSC, "  for(int i=0;i<2;i++)fp_set_halves(i,foe_half[i][0],foe_half[i][1]);\n", "", RTF, "the panel is not told a foe's halves"),
    (BV, "typedef enum { BV_VIEW_DEBUG, BV_VIEW_STANDARD, BV_VIEW_FIELD, BV_VIEW_COUNT } bottom_view;", "typedef enum { BV_VIEW_DEBUG, BV_VIEW_STANDARD, BV_VIEW_FIELD, BV_VIEW_FIELD2, BV_VIEW_COUNT } bottom_view;", VT, "a fourth, empty view"),
    (BV, "typedef enum { BV_VIEW_DEBUG, BV_VIEW_STANDARD, BV_VIEW_FIELD, BV_VIEW_COUNT } bottom_view;", "typedef enum { BV_VIEW_DEBUG, BV_VIEW_FIELD, BV_VIEW_STANDARD, BV_VIEW_COUNT } bottom_view;", VT, "Field comes before Standard in the cycle"),
    # ---- where the X / Y line sits (lorenzo, 2026-11-17)
    (BV, "static float bv_keys_y(void) { return g_view == BV_VIEW_DEBUG ? 34.0f : 6.0f; }", "static float bv_keys_y(void) { return 6.0f; }", VT, "the X / Y line sits on the debug rows"),
    (BV, "static float bv_keys_y(void) { return g_view == BV_VIEW_DEBUG ? 34.0f : 6.0f; }", "static float bv_keys_y(void) { return 34.0f; }", VT, "the standard view's X / Y line is not at the top"),
    (BV, "    text_draw(TS_MOVE_LABEL, BV_KEYS_X + text_width(TS_MOVE_LABEL, x_label, NULL) + BV_KEYS_GAP, bv_keys_y(), y_label, NULL);", "    text_draw(TS_MOVE_LABEL, BV_KEYS_X, bv_keys_y(), y_label, NULL);", VT, "Y's label is drawn over X's"),
    (BV, "  text_draw(TS_MOVE_LABEL, BV_KEYS_X, bv_keys_y(), x_label, NULL);", "  text_opts o = text_defaults();\n  o.origin_x = 1;\n  text_draw(TS_MOVE_LABEL, BV_KEYS_X, bv_keys_y(), x_label, &o);", VT, "X's label is right-aligned again"),
    (BV, "static void draw_bottom_extras(void) {\n  if (!ui_space(UI_PHYS_BOTTOM)) return;", "static void draw_bottom_extras(void) {", VT, "the labels are drawn on the top screen too"),
    (BV, "static bottom_view g_view = BV_VIEW_DEBUG;", "static bottom_view g_view = BV_VIEW_STANDARD;", VT, "the screen starts in the other view"),
    # ---- the HUD row: wave, biome, money and luck at the top of the bottom screen (lorenzo, 2026-12-10)
    (BV, "static float bv_hud_y(void) { return bv_keys_y() + 19.0f; }", "static float bv_hud_y(void) { return bv_keys_y() + 9.0f; }", VT, "the HUD row sits on the Hold SELECT hint"),
    (BV, "static float bv_hud_y(void) { return bv_keys_y() + 19.0f; }", "static float bv_hud_y(void) { return bv_keys_y() + 31.0f; }", VT, "the HUD row sits on the target choice's heading"),
    (BV, "static float bv_hud_y(void) { return bv_keys_y() + 19.0f; }", "static float bv_hud_y(void) { return 25.0f; }", VT, "the debug view's HUD row is on its debug rows"),
    (BV, "  if (B.hud.wave <= 0 || !ui_space(UI_PHYS_BOTTOM)) return;", "  if (B.hud.wave < 0 || !ui_space(UI_PHYS_BOTTOM)) return;", VT, "a battle with no run draws the HUD row"),
    (BV, "  if (B.hud.wave <= 0 || !ui_space(UI_PHYS_BOTTOM)) return;", "  if (B.hud.wave <= 0) return;", VT, "the HUD row is drawn on the top screen too"),
    (BV, "  const bool boss = B.hud.wave % 10 == 0;", "  const bool boss = B.hud.wave % 5 == 0;", VT, "every fifth wave is a boss wave"),
    (BV, "  const bool boss = B.hud.wave % 10 == 0;", "  const bool boss = B.hud.wave % 10 == 1;", VT, "the wave after a boss wave is pink"),
    (BV, "    o.color = RR_RGBA(0xf8, 0x98, 0x90, 255);", "    o.color = RR_RGBA(0xf8, 0x98, 0x91, 255);", VT, "the boss wave's pink is off"),
    (BV, "    o.shadow = RR_RGBA(0x98, 0x40, 0x38, 255);", "    o.shadow = RR_RGBA(0x63, 0x63, 0x63, 255);", VT, "the boss wave keeps the ordinary shadow"),
    (BV, '  snprintf(t, sizeof t, "%s - %d", B.hud.biome, B.hud.wave);', '  snprintf(t, sizeof t, "%d - %s", B.hud.wave, B.hud.biome);', VT, "the wave comes before the biome"),
    (BV, "  const float luck_x = HUD_RIGHT - value_w - label_w;", "  const float luck_x = HUD_RIGHT - label_w;", VT, "the luck's grade runs past the right edge"),
    (BV, "#define HUD_RIGHT 312.0f", "#define HUD_RIGHT 316.0f", VT, "the luck is closer to the edge than the wave is"),
    (BV, "  if (luck > 11) return RR_RGBA(0xe7, 0x4c, 0x18, 255);", "  if (luck > 12) return RR_RGBA(0xe7, 0x4c, 0x18, 255);", VT, "luck 12 is not the top tier's colour"),
    (BV, "  if (luck > 9) return RR_RGBA(0xe3, 0x31, 0xc5, 255);", "  if (luck > 10) return RR_RGBA(0xe3, 0x31, 0xc5, 255);", VT, "luck 10 is not Master's colour"),
    (BV, "  if (luck > 5) return RR_RGBA(0xdb, 0x43, 0x43, 255);", "  if (luck > 6) return RR_RGBA(0xdb, 0x43, 0x43, 255);", VT, "luck 6 is not Rogue's colour"),
    (BV, "  if (luck > 2) return RR_RGBA(0xf8, 0xd0, 0x38, 255);", "  if (luck > 3) return RR_RGBA(0xf8, 0xd0, 0x38, 255);", VT, "luck 3 is not Ultra's colour"),
    (BV, "  if (luck) return RR_RGBA(0x49, 0x98, 0xf8, 255);", "  if (luck > 1) return RR_RGBA(0x49, 0x98, 0xf8, 255);", VT, "luck 1 is not Great's colour"),
    (BV, "  if (luck < 14) {\n    v.color = hud_luck_tint(luck);", "  if (luck < 13) {\n    v.color = hud_luck_tint(luck);", VT, "luck 13 is rainbow"),
    (BV, "  if (luck < 14) {\n    v.color = hud_luck_tint(luck);", "  if (luck < 15) {\n    v.color = hud_luck_tint(luck);", VT, "luck 14 is one flat colour"),
    (BV, "      v.color = RAINBOW[i & 3];", "      v.color = RAINBOW[0];", VT, "the rainbow luck is one colour"),
    (BV, "(((c >> 24) & 0xff) * 0x70) / 0xff", "(((c >> 24) & 0xff) * 0x80) / 0xff", VT, "the tinted shadow is too light"),
    (BV, "  const int luck = B.opts.party_luck < 0 ? 0 : B.opts.party_luck > 14 ? 14 : B.opts.party_luck;\n  char label[48];", "  const int luck = B.opts.party_luck < 0 ? 0 : B.opts.party_luck > 14 ? 13 : B.opts.party_luck;\n  char label[48];", VT, "a luck past 14 is cut to 13"),
    (BV, "  const int luck = B.opts.party_luck < 0 ? 0 : B.opts.party_luck > 14 ? 14 : B.opts.party_luck;\n  char label[48];", "  const int luck = B.opts.party_luck > 14 ? 14 : B.opts.party_luck;\n  char label[48];", VT, "a negative luck is not clamped"),
    (BV, "  if (B.hud.money[0]) {", "  if (0) {", VT, "the money is never drawn"),
    (BV, "  if (B.hud.money[0]) {", "  if (1) {", VT, "an empty money is drawn with its coin"),
    (BV, "    const bool coin = x - HUD_COIN_W - 2 >= wave_right + HUD_GAP;", "    const bool coin = true;", VT, "the coin is drawn over a long biome name"),
    (BV, "    if (x < wave_right + HUD_GAP) x = wave_right + HUD_GAP;", "", VT, "the money can go over the wave's text"),
    (BV, '    const rr_frame* f = coin ? mui_frame("items", HUD_COIN) : NULL;', '    const rr_frame* f = NULL;', VT, "the coin is never drawn"),
    (BV, "      d.scale_x = d.scale_y = HUD_COIN_SCALE;\n      rr_draw(f, x, y - 4, &d);", "      d.scale_x = d.scale_y = 0.75f;\n      rr_draw(f, x, y - 4, &d);", VT, "the coin is drawn at the bar's size"),
    (BV, "      rr_draw(f, x, y - 4, &d);", "      rr_draw(f, x, y, &d);", VT, "the coin sits under the line of text"),
    (BV, "    text_draw(TS_MOVE_LABEL, x + (coin ? HUD_COIN_W + 2 : 0), y, B.hud.money, &m);", "    text_draw(TS_MONEY, x + (coin ? HUD_COIN_W + 2 : 0), y, B.hud.money, &m);", VT, "the money is back in the 12 px Emerald that smears"),
    (BV, "    text_draw(TS_MOVE_LABEL, x + (coin ? HUD_COIN_W + 2 : 0), y, B.hud.money, &m);", "    text_draw(TS_MOVE_LABEL, x, y, B.hud.money, &m);", VT, "the money's text is under the coin"),
    (BV, "    const float money_w = text_width(TS_MOVE_LABEL, B.hud.money, NULL);", "    const float money_w = text_width(TS_MONEY, B.hud.money, NULL);", VT, "the money's room is measured in another font"),
    (BV, "    m.color = HUD_MONEY_COLOR;\n", "", VT, "the money has no gold of its own"),
    (BV, "    m.shadow = HUD_MONEY_SHADOW;\n", "", VT, "the money has no shadow of its own"),
    (BV, "#define HUD_MONEY_COLOR RR_RGBA(0xe8, 0xe8, 0xa8, 255)", "#define HUD_MONEY_COLOR RR_RGBA(0xf8, 0xf8, 0xf8, 255)", VT, "the money is white"),
    (BV, "#define HUD_MONEY_SHADOW RR_RGBA(0xa0, 0xa0, 0x60, 255)", "#define HUD_MONEY_SHADOW RR_RGBA(0x70, 0x70, 0x70, 255)", VT, "the money's shadow is grey"),
    (BV, "  B.hud.wave = wave;\n", "", VT, "bv_set_hud keeps no wave"),
    (BV, '  snprintf(B.hud.biome, sizeof B.hud.biome, "%s", biome ? biome : "");', '  B.hud.biome[0] = 0;\n  if (biome) strcpy(B.hud.biome, biome);', VT, "bv_set_hud copies a long biome name without a limit"),
    (RSC, "  bv_set_hud((int)G.run.wave,rt_biome_name(G.run.biome,biome,sizeof biome),rt_money((double)G.run.money,money,sizeof money));", "  (void)biome;(void)money;", RT, "the run never feeds the HUD row"),
    (RSC, "  bv_set_hud((int)G.run.wave,rt_biome_name", "  bv_set_hud((int)G.run.wave+1,rt_biome_name", RT, "the HUD row's wave is the next one"),
    (RSC, "rt_money((double)G.run.money,money,sizeof money));", "\"\");(void)money;", RT, "the HUD row's money is empty"),
    # ---- the speeds
    (RS, "return speed == RSET_SPEED_TURBO ? RSET_SPEED_SLOW : speed + 1;", "return speed == RSET_SPEED_TURBO ? RSET_SPEED_TURBO : speed + 1;", ST, "Turbo does not wrap to Slow"),
    (RS, "return speed == RSET_SPEED_TURBO ? RSET_SPEED_SLOW : speed + 1;", "return speed == RSET_SPEED_TURBO ? RSET_SPEED_SLOW : speed - 1;", ST, "the speeds go down"),
    (RS, "  if (speed < RSET_SPEED_SLOW || speed > RSET_SPEED_TURBO) return RSET_SPEED_NORMAL;\n  return speed == RSET_SPEED_TURBO", "  return speed == RSET_SPEED_TURBO", ST, "a speed that is no preset is stepped from"),
    (RS, "  const int speed = (int)(scale + 0.5f);", "  const int speed = (int)scale;", ST, "a scale is cut, not rounded, to a preset"),
    (RS, '{"settings:gameSpeedSlow", "settings:gameSpeedNormal", "settings:gameSpeedFast",\n                                      "settings:gameSpeedTurbo"}', '{"settings:gameSpeedSlow", "settings:gameSpeedNormal", "settings:gameSpeedTurbo",\n                                      "settings:gameSpeedFast"}', ST, "Fast and Turbo are named each other's"),
    # ---- the run settings open on the speed in force
    (AF, "      A.settings.speed = rset_speed_from_scale(ui_game_speed());", "      ;", FT, "the run settings open on the saved speed, not the one in force"),
]


def run(cmd, cwd, timeout=1800):
    p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, timeout=timeout)
    return p.returncode, p.stdout


def main():
    want = set(int(a) for a in sys.argv[1:])
    results = []
    for i, (rel, old, new, (cwd, target, cmd), what) in enumerate(M, 1):
        if want and i not in want:
            continue
        path = os.path.join(ROOT, rel)
        with open(path) as f:
            src = f.read()
        if src.count(old) != 1:
            results.append((i, "INVALID", what))
            print("%2d %-8s %s (pattern matches %d times)" % (i, "INVALID", what, src.count(old)), flush=True)
            continue
        try:
            with open(path, "w") as f:
                f.write(src.replace(old, new))
            rc, out = run(["make", target], cwd)
            if rc == 0:
                rc, out = run(cmd, cwd)
                status = "KILLED" if rc != 0 else "SURVIVED"
            else:
                status = "INVALID"
                print(out[-600:])
        finally:
            with open(path, "w") as f:
                f.write(src)
            os.utime(path, None)  # newer than the mutant's build, so the next make rebuilds from the real source
        results.append((i, status, what))
        print("%2d %-8s %s" % (i, status, what), flush=True)
    bad = [r for r in results if r[1] != "KILLED"]
    print("\n%d mutations: %d killed, %d not killed" % (len(results), len(results) - len(bad), len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
