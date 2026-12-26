#!/usr/bin/env python3
"""Every Pokemon sprite frame and icon bob in the app reads the real clock, not the game speed's.

Upstream's game speed (system/game-speed.ts) divides tweens, timers and fades and nothing else: a Pokemon's sprite is a Phaser animation at 10 fps
(Pokemon.loadAssets, frameRate 10) and the party / starter / Pokedex icons bob on fixedInt(200), so both keep real time at every speed. The app's
screens run on ui_now() / mui_now() / the dt their update gets, which are the GAME's clock (Normal 3x, Turbo 5x): a sprite or a bob read from them plays
three times too fast (lorenzo, 2026-12-25: a Machoke "looks very choppy"). The real clock is ui_real_now() (the menus' layer: mui_real_now(); the battle
view: sprite_ms()).

This lints game/source and game/menus: a call that gives a sprite frame its time (menu_sprite_frame, menu_sprite_stand, ra_sprite_stand, ra_sprite_draw,
ppa_sprite_draw, an img_anim_frame with a time) and a 200 ms icon bob (`/ 200` with `& 1`) must name a real-clock token on the same line, or a literal 0 (one
still picture). A screen that does not yet is in ALLOW with the reason, so the gap is written down and a new one fails the check.

Usage: python3 -I game/tests/check_sprite_clock.py [ROOT]   (default: the repository this file is in)
       python3 -I game/tests/check_sprite_clock.py --selftest   (the lint over planted lines: every bad one must be caught)
Exit 0 clean, 1 a line reads the game clock, 2 an ALLOW entry that matches nothing (stale).
"""
import os
import re
import sys

# What a call's time argument may name
REAL = ("ui_real_now", "mui_real_now", "sprite_ms")

# The calls that take a frame time: name -> index of the time argument
CALLS = {
    "menu_sprite_frame": 1,
    "menu_sprite_stand": 1,
    "ra_sprite_stand": 2,
    "ra_sprite_draw": 2,
    "ppa_sprite_draw": 2,
    "img_anim_frame": 1,
}

# (file, a substring of the line, why it is allowed to read another clock)
ALLOW = [
    ("game/source/fusion_scene.c", "menu_sprite_frame(",
     "the fusion scene's own timeline (Infinite Fusion's script at FSC_FPS): the frames ride the scene's clock on purpose; its pace is lorenzo's to say"),
    ("game/source/football_render.c", "menu_sprite_frame(",
     "football runs at game speed 1 (football_live_screen.c), so the game clock is real time there"),
    ("game/source/battle_view.c", "B.darby.key[k]",
     "D'Arby's card pictures: custom art with no upstream animation to match"),
    ("game/source/battle_view.c", "B.jobin.key[k]",
     "Jobin's beetle pictures: custom art with no upstream animation to match"),
    ("game/source/battle_view.c", "img_anim_frame(key,frame)",
     "the player trainer's throw poses (a trainer picture, not a Pokemon), picked by the throw's own tween"),
    ("game/menus/sprite.c", "menu_sprite_frame(",
     "the loader: it hands the caller's time on"),
    ("game/source/radar_assets.c", "menu_sprite_",
     "a pass-through: it hands the screen's time on"),
    ("game/source/pokedexpage_assets.c", "menu_sprite_stand(",
     "a pass-through: it hands the screen's time on"),
]

SOURCES = ("game/source", "game/menus")
DEF_RE = re.compile(r"^\s*(?:static\s+)?(?:const\s+)?[A-Za-z_][\w\s\*]*?\b(?:%s)\s*\([^;{]*\)\s*\{?\s*$" % "|".join(CALLS))


def split_args(s):
    """The top-level arguments of a call's parenthesis starting at s[0] == '(' ; None when it is not closed on the line."""
    depth = 0
    out, cur = [], ""
    for i, ch in enumerate(s):
        if ch == "(":
            depth += 1
            if depth == 1:
                continue
        elif ch == ")":
            depth -= 1
            if depth == 0:
                out.append(cur.strip())
                return out
        elif ch == "," and depth == 1:
            out.append(cur.strip())
            cur = ""
            continue
        cur += ch
    return None


def bad_lines(path, text):
    """[(line number, line, why)] of the lines in `text` that read the game's clock for a sprite frame or a bob."""
    found = []
    for n, line in enumerate(text.split("\n"), 1):
        code = re.sub(r"/\*.*?\*/", "", line.split("//")[0])
        if code.lstrip().startswith(("*", "/*")):
            continue
        # a 200 ms bob
        if re.search(r"/\s*200(\.0f)?\)\)?\s*&\s*1", code) or re.search(r"/\s*200\)\s*&\s*1", code):
            if not any(t in code for t in REAL):
                found.append((n, line.strip(), "an icon bob on the game's clock"))
        for name, idx in CALLS.items():
            for m in re.finditer(r"\b%s\s*\(" % name, code):
                if DEF_RE.match(code):
                    continue
                args = split_args(code[m.end() - 1:])
                if args is None or len(args) <= idx:
                    continue
                arg = args[idx]
                if re.fullmatch(r"(?:\(uint32_t\))?\(?0\)?", arg) or re.fullmatch(r"\(int\)?0", arg):
                    continue  # a literal frame 0: one still picture
                if any(t in arg for t in REAL):
                    continue
                found.append((n, line.strip(), "%s is given %r, not the real clock" % (name, arg)))
    return found


def allowed(rel, line):
    return any(rel == f and sub in line for f, sub, _ in ALLOW)


def scan(root):
    unused = set(range(len(ALLOW)))
    bad = []
    for d in SOURCES:
        for dirpath, _, names in os.walk(os.path.join(root, d)):
            if os.path.sep + "test" in dirpath:
                continue
            for name in sorted(names):
                if not name.endswith(".c"):
                    continue
                full = os.path.join(dirpath, name)
                rel = os.path.relpath(full, root).replace(os.sep, "/")
                with open(full, encoding="utf-8", errors="replace") as f:
                    text = f.read()
                for n, line, why in bad_lines(rel, text):
                    hit = [i for i, (fl, sub, _) in enumerate(ALLOW) if rel == fl and sub in line]
                    if hit:
                        unused.difference_update(hit)
                    else:
                        bad.append((rel, n, line, why))
    return bad, [ALLOW[i] for i in sorted(unused)]


def selftest():
    plants = [
        ("a frame from the screen's clock", "const rr_frame* f = menu_sprite_frame(&S.sprite, (uint32_t)(S.now - S.sprite_t0));"),
        ("a frame from the game clock", "return img_anim_frame(sd->sprite_key, (int)(ui_now() * 10 / 1000));"),
        ("a stand from the game clock", "ra_sprite_stand(160, FEET_Y, (uint32_t)(ui_now() - R.sprite_t0), 96, tint)"),
        ("a draw from a dt sum", "ra_sprite_draw(SPR_X, SPR_Y, (uint32_t)S.ms, SPR_MAX_H);"),
        ("a Pokedex page stand", "ppa_sprite_draw(SPR_X, FEET_Y, (uint32_t)(ui_now() - S.spr_t0), SPR_MAX_H, tint)"),
        ("a bob on the game clock", "const int bob = ((int)(ui_now() / 200.0f)) & 1;"),
        ("a bob on a dt sum", "bool toggled = ((int)(P.anim_ms / 200)) & 1;"),
    ]
    goods = [
        ("a frame from the real clock", "const rr_frame* f = menu_sprite_frame(&S.sprite, (uint32_t)((float)mui_real_now() - S.real_t0));"),
        ("the view's sprite clock", "int frame = (int)(sprite_ms() * 10 / 1000);"),
        ("a stand from the real clock", "ra_sprite_stand(160, FEET_Y, (uint32_t)(ui_real_now() - R.sprite_t0), 96, tint)"),
        ("a bob on the real clock", "const int bob = ((int)(ui_real_now() / 200.0f)) & 1;"),
        ("a still picture", "const rr_frame* f = img_anim_frame(s->key, 0);"),
        ("a definition", "const rr_frame* menu_sprite_frame(const menu_sprite* s, uint32_t ms) {"),
        ("a comment", "/* menu_sprite_frame(&S.sprite, ui_now()) is what this used to read */"),
    ]
    failed = 0
    for what, line in plants:
        if not bad_lines("x.c", line):
            print("selftest: NOT caught: %s: %s" % (what, line))
            failed += 1
    for what, line in goods:
        got = bad_lines("x.c", line)
        if got:
            print("selftest: wrongly flagged: %s: %s (%s)" % (what, line, got[0][2]))
            failed += 1
    print("check_sprite_clock selftest: %d planted lines all caught, %d good lines all passed" % (len(plants), len(goods)) if not failed
          else "check_sprite_clock selftest: %d wrong" % failed)
    return 1 if failed else 0


def main(argv):
    if "--selftest" in argv:
        return selftest()
    root = argv[1] if len(argv) > 1 else os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    bad, stale = scan(root)
    for rel, n, line, why in bad:
        print("%s:%d: %s\n    %s" % (rel, n, why, line))
    for f, sub, why in stale:
        print("ALLOW entry matches nothing (fixed? remove it): %s %r - %s" % (f, sub, why))
    if bad:
        print("check_sprite_clock: %d line(s) read the game's clock for a Pokemon sprite or icon bob; read ui_real_now() / mui_real_now() instead" % len(bad))
        return 1
    if stale:
        return 2
    print("check_sprite_clock: every Pokemon sprite frame and icon bob reads the real clock (%d known exceptions listed)" % len(ALLOW))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
