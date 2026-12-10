#!/bin/sh
# Upstream's own achievements, the HOOKS: show tests/up_achv_events_test.c can fail. Each plant removes or bends one hook line (or one condition of a hook) in a copy
# of the tree; the events test must exit 1 on every plant. A plant that does not build (exit 2) is a broken plant, not a caught one. Do not edit sources while it runs.
# (The functions behind the hooks are planted by tools/upachvplant.sh against the upstream trace.)
# Usage: [ONLY=<plant name>] [JOBS=n] [DRY=1: only check each change applies as one line] tools/upachvhookplant.sh
set -e
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/game-core-upachv-hookplant}
JOBS=${JOBS:-2}
fails=0; total=0
# One private copy of the tree and one build folder serve every plant (make rebuilds just the file that changed); each plant is put back before the next.
W="$WORK"
if [ -z "${DRY:-}" ]; then
  rm -rf "$W"; mkdir -p "$W/game-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/game-core"
  for d in run-core ai-core reward-core; do ln -s "$ROOT/$d" "$W/$d"; done
  mkdir -p "$W/battle-core"
  (cd "$ROOT/battle-core" && tar cf - --exclude=./build --exclude=./.git .) | tar xf - -C "$W/battle-core"
  export BATTLE_CORE="$W/battle-core"
  make -s -j"$JOBS" -C "$W/game-core" BUILD="$W/build" "$W/build/up_achv_events_test" >"$W/build.txt" 2>&1 || true
  [ -x "$W/build/up_achv_events_test" ] || { echo "the unchanged copy did not build (see $W/build.txt)"; exit 2; }
  st=0; "$W/build/up_achv_events_test" >"$W/out.txt" 2>&1 || st=$?
  [ "$st" = 0 ] || { echo "the unchanged copy fails its own test: $(tail -1 "$W/out.txt")"; exit 2; }
  echo "unchanged copy: $(tail -1 "$W/out.txt")"
fi
# plant NAME SED-EXPRESSION FILE (a path under the repo root): the one changed line must be the only difference
plant() {
  NAME=$1; EXPR=$2; FILE=$3
  [ -z "${ONLY:-}" ] || [ "$ONLY" = "$NAME" ] || return 0
  n=$(sed "$EXPR" "$ROOT/$FILE" | diff "$ROOT/$FILE" - | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  [ -z "${DRY:-}" ] || { echo "$NAME: ok"; return 0; }
  sed "$EXPR" "$ROOT/$FILE" >"$W/$FILE"
  make -s -j"$JOBS" -C "$W/game-core" BUILD="$W/build" "$W/build/up_achv_events_test" >"$W/build.txt" 2>&1 || { echo "$NAME: did not build (see $W/build.txt)"; exit 2; }
  st=0; "$W/build/up_achv_events_test" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$W/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
  cp "$ROOT/$FILE" "$W/$FILE"
}
S=game-core/src
# the battle: damage, heal, the callback and what it maps to
plant damage-hook 's/^\( *\)gc_up_achv_damage(run->sys, value);.*/\1;/' $S/gc_battle.c
plant heal-hook 's/^\( *\)gc_up_achv_heal(run->sys, value);.*/\1;/' $S/gc_battle.c
plant callback-not-installed 's/bt->achievement_check = battle_achievement_check; bt->achievement_check_ctx = run;/bt->achievement_check_ctx = run;/' $S/gc_battle.c
plant tera-unmapped 's/if (check == PR_ACHV_CHECK_TERASTALLIZE) gc_up_achv_unlock(run->sys, GC_UACHV_TERASTALLIZE);/if (check == PR_ACHV_CHECK_TERASTALLIZE) ;/' $S/gc_battle.c
plant stellar-as-plain-tera 's/PR_ACHV_CHECK_STELLAR_TERASTALLIZE) gc_up_achv_unlock(run->sys, GC_UACHV_STELLAR_TERASTALLIZE)/PR_ACHV_CHECK_STELLAR_TERASTALLIZE) gc_up_achv_unlock(run->sys, GC_UACHV_TERASTALLIZE)/' $S/gc_battle.c
plant baton-unmapped 's/PR_ACHV_CHECK_TRANSFER_MAX_STAT_STAGE) gc_up_achv_unlock(run->sys, GC_UACHV_TRANSFER_MAX_STAT_STAGE)/PR_ACHV_CHECK_TRANSFER_MAX_STAT_STAGE) (void)0/' $S/gc_battle.c
plant golden-punch-money-unchecked 's/^\( *\)if (gained) gc_up_achv_money(run->sys, run->money);.*/\1;/' $S/gc_battle.c
# battle-core: who gets the Baton Pass call
plant baton-for-foes 's/if (to->is_player \&\& from->stat_stages\[s\] == 6 \&\& bt->achievement_check)/if (from->stat_stages[s] == 6 \&\& bt->achievement_check)/' battle-core/src/battler_tags.c
plant baton-any-positive-stage 's/if (to->is_player \&\& from->stat_stages\[s\] == 6 \&\& bt->achievement_check)/if (to->is_player \&\& from->stat_stages[s] >= 5 \&\& bt->achievement_check)/' battle-core/src/battler_tags.c
# money
plant ev-money-all-changes 's/if (change > 0) gc_up_achv_money(run->sys, run->money);/if (change != 0) gc_up_achv_money(run->sys, run->money);/' $S/gc_run.c
plant ev-money-removed 's/^\( *\)if (change > 0) gc_up_achv_money(run->sys, run->money);.*/\1;/' $S/gc_run.c
plant nugget-money-unchecked 's/^\( *\)gc_up_achv_money(run->sys, run->money);.*/\1;/' $S/gc_reward.c
# the dex and the party
plant perfect-ivs-one-short 's/entry->ivs\[4\] == 31 \&\& entry->ivs\[5\] == 31)/entry->ivs[4] == 31)/' $S/gc_system.c
plant perfect-ivs-removed 's/^\( *\)gc_up_achv_unlock(sys, GC_UACHV_PERFECT_IVS);/\1;/' $S/gc_system.c
plant friendship-254 's/m->b.friendship >= 255) gc_up_achv_unlock/m->b.friendship >= 254) gc_up_achv_unlock/' $S/gc_system.c
plant friendship-removed 's/^\( *\)if (sys \&\& m->b.friendship >= 255) gc_up_achv_unlock.*/\1;/' $S/gc_system.c
plant flags-cap-256 's/achievement_id < 0 || achievement_id >= 512) return false;   \/\*/achievement_id < 0 || achievement_id >= 256) return false;   \/*/' $S/gc_system.c
plant item-hook-removed 's/^\( *\)gc_up_achv_modifier(run->sys, key);.*/\1;/' $S/gc_items.c
plant fuse-removed 's/^\( *\)gc_up_achv_unlock(run->sys, GC_UACHV_SPLICE);.*/\1;/' $S/gc_fusion.c
plant hatch-removed 's/^\( *\)gc_up_achv_hatched(sys,&mon);.*/\1;/' $S/gc_egg_hatch.c
# the catch and the other ways a Pokemon is added
plant catch-removed 's/^\( *\)gc_up_achv_caught(run->sys, e);.*/\1;/' $S/gc_catch.c
plant party-after-catch-removed 's/^\( *\)gc_up_achv_party(run->sys, run);.*/\1;/' $S/gc_catch.c
plant gts-removed 's/^\( *\)gc_up_achv_caught(run->sys, \&run->party\[slot\]);/\1;/' $S/gc_gts.c
plant weird-removed 's/^\( *\)gc_up_achv_caught(run->sys, m);.*/\1;/' $S/gc_weird.c
plant weird-always 's/if (!for_battle \&\& run->sys \&\& (gc_form(p->species, p->form)->base_total <= NON_LEGENDARY_BST || p->shiny)) {/if (!for_battle \&\& run->sys) {/' $S/gc_weird.c
# the encounter
# the phases
plant level-removed 's/^\( *\)gc_up_achv_level(run->sys, p->c);.*/\1;/' $S/gc_phases.c
plant level-before-level-up 's/gc_up_achv_level(run->sys, p->c);/gc_up_achv_level(run->sys, p->c - 1);/' $S/gc_phases.c
plant breeders-removed 's/^\( *\)if (!gc_custom_trainer_named(run)) gc_up_achv_trainer_won(run->sys, run->biome, run->trainer_type);.*/\1;/' $S/gc_phases.c
plant encounter-call-removed 's/^\( *\)gc_up_achv_encounter(run->sys, run);.*/\1;/' $S/gc_encounter.c
plant encounter-saw-removed 's/n += gc_up_achv_saw(sys, \&run->enemy\[i\]);/;/' $S/gc_up_achv.c
plant encounter-saw-any-battle 's/if (run->battle_type == BATTLE_TYPE_WILD)   \/\* doEncounterCommon/if (1)   \/* doEncounterCommon/' $S/gc_up_achv.c
plant encounter-party-removed 's/return n + gc_up_achv_party(sys, run);/return n;/' $S/gc_up_achv.c
plant breeders-custom-teams 's/if (!gc_custom_trainer_named(run)) gc_up_achv_trainer_won/if (1) gc_up_achv_trainer_won/' $S/gc_phases.c
plant daily-finish-removed 's/^\( *\)if (run->run.mode == GAME_MODES_DAILY) gc_daily_finish(run, clear);/\1;/' $S/gc_phases.c
# the ends of a run
plant daily-no-first-clear-rule 's/ || run->daily_cleared_before) return false;/) return false;/' $S/gc_daily.c
plant daily-counts-defeats 's/ || !victory || run->daily_cleared_before) return false;/ || run->daily_cleared_before) return false;/' $S/gc_daily.c
plant daily-no-win-count 's/^\( *\)if (run->sys->gstats.daily_run_sessions_won < UINT32_MAX) run->sys->gstats.daily_run_sessions_won++;.*/\1;/' $S/gc_daily.c
plant daily-no-achievement 's/^\( *\)gc_up_achv_unlock(run->sys, GC_UACHV_DAILY_VICTORY);.*/\1;/' $S/gc_daily.c
plant challenge-win-removed 's/^\( *\)if(run->run.mode==GAME_MODES_CHALLENGE)gc_up_achv_challenge_win(&next,run->challenges.value,NULL);/\1;/' $S/gc_classic.c
plant challenge-win-in-classic 's/if(run->run.mode==GAME_MODES_CHALLENGE)gc_up_achv_challenge_win/if(run->run.mode==GAME_MODES_CLASSIC)gc_up_achv_challenge_win/' $S/gc_classic.c
plant ribbons-removed 's/^\( *\)gc_up_achv_ribbons(s,s->stats.ribbons_owned);/\1;/' $S/gc_classic.c
# the form items
plant item-mega-removed 's/^\( *\)gc_up_achv_unlock(run->sys, GC_UACHV_MEGA_EVOLVE);.*/\1;/' $S/gc_reward_lifecycle.c
plant item-gigantamax-removed 's/^\( *\)gc_up_achv_unlock(run->sys, GC_UACHV_GIGANTAMAX);    \/\*/\1; \/*/' $S/gc_reward_lifecycle.c
plant item-eternamax-removed 's/^\( *\)gc_up_achv_unlock(run->sys, GC_UACHV_GIGANTAMAX);$/\1;/' $S/gc_reward_lifecycle.c
echo "$total planted, $fails not caught"
[ "$fails" = 0 ]
