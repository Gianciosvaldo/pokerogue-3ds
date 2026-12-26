#!/bin/sh
# A Pokemon's sprite speed with a status condition: show sprite_status_fps_test can fail. Each plant changes one line of a copy of source/battle_view.c,
# rebuilds the test over it and runs it; every copy must exit 1.
# Usage: tests/sprite_status_fps_plant.sh   (from any folder)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/sprite-status-fps-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/battle_view.c" "$WORK/battle_view.c"
  sed -i "$EXPR" "$WORK/battle_view.c"
  n=$(diff "$HERE/../source/battle_view.c" "$WORK/battle_view.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  make -s -C "$HERE" SFPS_SRC="$WORK/battle_view.c" SFPS_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
# the rates
plant poison-never-slowed          's/^    case STATUS_EFFECT_POISON:$/    case STATUS_EFFECT_POISON + 100:/'
plant toxic-never-slowed           's/case STATUS_EFFECT_TOXIC: return 8;/case STATUS_EFFECT_TOXIC + 100: return 8;/'
plant poison-9-fps                 's/case STATUS_EFFECT_TOXIC: return 8;/case STATUS_EFFECT_TOXIC: return 9;/'
plant paralysis-6-fps              's/case STATUS_EFFECT_PARALYSIS: return 5;/case STATUS_EFFECT_PARALYSIS: return 6;/'
plant sleep-4-fps                  's/case STATUS_EFFECT_SLEEP: return 3;/case STATUS_EFFECT_SLEEP: return 4;/'
plant freeze-keeps-moving          's/case STATUS_EFFECT_FREEZE: return 0;/case STATUS_EFFECT_FREEZE: return 1;/'
plant burn-15-fps                  's/case STATUS_EFFECT_BURN: return 14;/case STATUS_EFFECT_BURN: return 15;/'
plant faint-sets-a-rate            's/default: return -1; \/\* FAINT: setFrameRate is not called \*\//default: return SPRITE_FPS;/'
# set and cure
plant cure-ignored                 's/const int fps = status == STATUS_EFFECT_NONE ? SPRITE_FPS : status_fps(status);/const int fps = status == STATUS_EFFECT_NONE ? -1 : status_fps(status);/'
plant status-event-not-wired       's/^      sprite_status_changed(sd, player, e->a);/      ;/'
plant status-event-wrong-key       's/sprite_status_changed(sd, player, e->a);/sprite_status_changed(sd, !player, e->a);/'
plant status-no-restart            's/^  sd->anim_t0 = sprite_ms(); *$/  sd->anim_t0 = 0;/'
plant status-restart-on-game-clock 's/^  sd->anim_t0 = sprite_ms(); *$/  sd->anim_t0 = ui_now();/'
plant cure-plays-on-from-zero      's/^  sd->anim_custom = true; \/\* playAnim: from the first frame, at the new rate \*\//  sd->anim_custom = fps != SPRITE_FPS;/'
plant empty-side-gets-a-rate       's/if (fps < 0 || !sd->mon.species) return;/if (fps < 0) return;/'
plant key-not-remembered           's/^  key_set_fps(key, fps);$/  ;/'
# the frame
plant frame-ignores-the-rate       's/^  if (!sd->anim_custom) return now;/  return now;/'
plant rate-over-8                  's/\* (float)sd->anim_fps \/ (float)SPRITE_FPS;/* (float)sd->anim_fps \/ 8.0f;/'
plant stand-in-box-ignores-rate    's/(int)(anim_ms(sd, sprite_ms()) \* 10 \/ 1000)/(int)(sprite_ms() * 10 \/ 1000)/'
plant loaded-sprite-ignores-rate   's/menu_sprite_frame(&sd->sprite, (uint32_t)anim_ms(sd, sprite_ms()))/menu_sprite_frame(\&sd->sprite, (uint32_t)sprite_ms())/'
# loads
plant load-does-not-play           's/^  sprite_play(sd, player, sprite_ms());/  ;/'
plant enemy-key-kept               's/if (!player || sd->mon.status == STATUS_EFFECT_NONE) key_set_fps(key, SPRITE_FPS);/if (sd->mon.status == STATUS_EFFECT_NONE) key_set_fps(key, SPRITE_FPS);/'
plant cure-out-of-sight-unseen     's/if (!player || sd->mon.status == STATUS_EFFECT_NONE) key_set_fps(key, SPRITE_FPS);/if (!player) key_set_fps(key, SPRITE_FPS);/'
plant player-key-always-reset      's/if (!player || sd->mon.status == STATUS_EFFECT_NONE) key_set_fps(key, SPRITE_FPS);/key_set_fps(key, SPRITE_FPS);/'
plant load-starts-on-game-clock    's/^  sd->anim_t0 = now;/  sd->anim_t0 = ui_now();/'
# the table
plant table-never-forgets          's/if (fps == SPRITE_FPS) g_fps\[i\] = g_fps\[--g_fps_n\];/if (0) g_fps[i] = g_fps[--g_fps_n];/'
plant table-full-drops-the-newest  's/if (g_fps_n == FPS_KEYS) { memmove(&g_fps\[0\], &g_fps\[1\], sizeof g_fps\[0\] \* (FPS_KEYS - 1)); g_fps_n--; }/if (g_fps_n == FPS_KEYS) return;/'
echo "plants: $total run, $fails not caught"
[ "$fails" = 0 ]
