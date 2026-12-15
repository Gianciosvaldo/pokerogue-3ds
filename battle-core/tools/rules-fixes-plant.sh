#!/bin/sh
# tests/rules-fixes-host-test.c can fail: each copy of battle-core below has ONE line of src/ changed (a rules fix of upstream 1.12.3.0 undone or bent) and the host test must exit 1.
# What this does not reach (tools/doublesdiff.sh against a tree with tools/rules-fixes-overlay-1.12.3.0.patch does): Milk Drink, Life Dew, frenzy retargeting,
# fog accuracy with Cloud Nine, multi-hit stop when the user faints, Shell Bell with Future Sight.
# Usage: tools/rules-fixes-plant.sh   (RULES_PLANT_FROM=<name> starts at that plant)
set -e
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
WORK=${WORK:-/tmp/battle-core-rules-fixes-plant}
fails=0; total=0; started=0
plant() {
  NAME=$1; FILE=$2; shift 2
  [ "$NAME" != "${RULES_PLANT_FROM:-}" ] || started=1
  [ -z "${RULES_PLANT_FROM:-}" ] || [ "$started" = 1 ] || return 0
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W"
  (cd "$HERE" && tar cf - --exclude='build/*.txt' --exclude='build/*.gz' .) | tar xf - -C "$W"   # the objects stay: only the changed one is made again
  for EXPR in "$@"; do sed -i "$EXPR" "$W/$FILE"; done
  n=$(diff "$HERE/$FILE" "$W/$FILE" | grep -c '^[<>]' || true)
  [ "$n" -ge 1 ] || { echo "$NAME: the change didn't apply"; exit 2; }
  make -s -j2 -C "$W" build/rules-fixes-host-test >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; "$W/build/rules-fixes-host-test" >"$W/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(grep 'Rules fixes host' "$W/out.txt" || echo 'no summary')"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
  rm -rf "$W"
}
# No Retreat (9aa2eddce)
plant no-retreat-history-not-remembered src/history.c '/if(tm->move==MOVE_ID_NO_RETREAT&&tm->result==MOVE_RESULT_SUCCESS){p->history_all_known|=4;p->history_all_present|=4;}/d'
plant no-retreat-ignores-history src/closures_conditions.c 's/return !pr_history_no_retreat_success(bt, u, &unknown);/return 1;/'
plant no-retreat-counts-a-failed-use src/history.c 's/if(p->move_history\[i\].move==MOVE_ID_NO_RETREAT&&p->move_history\[i\].result==MOVE_RESULT_SUCCESS)return true;/if(p->move_history[i].move==MOVE_ID_NO_RETREAT)return true;/'
plant no-retreat-guesses-an-unknown-past src/history.c '/^bool pr_history_no_retreat_success/,/^}/s/pr_note_unported(bt,PR_FEAT_MOVE_HISTORY);\*unknown=true;return false;/return false;/'
# Sketch (f7e8c9a15)
plant sketch-works-transformed src/closures_conditions.c '/if (u->transformed) return 0;/d'
# Captivate (7f817af57)
plant captivate-any-gender src/closures_conditions.c 's/if (o \&\& is_active(bt, o) \&\& opposite_gender(o, u)) return 1;/if (o \&\& is_active(bt, o)) return 1;/'
plant captivate-fainted-foe src/closures_conditions.c 's/if (o \&\& is_active(bt, o) \&\& opposite_gender(o, u)) return 1;/if (o \&\& opposite_gender(o, u)) return 1;/'
plant captivate-own-side src/closures_conditions.c 's/for (int i = u->is_player ? 2 : 0, end = i + 2; i < end; i++) {/for (int i = u->is_player ? 0 : 2, end = i + 2; i < end; i++) {/'
# Gorilla Tactics (c499aebc7)
plant gorilla-tag-multiplies-attack src/battler_tags.c 's/^        t->move_id = last ? last->move : MOVE_ID_NONE;$/        t->move_id = last ? last->move : MOVE_ID_NONE; p->summon_stats[STAT_ATK] = pr_get_stat(p, STAT_ATK, false) * 1.5;/'
plant gorilla-lock-stays src/ab_attrs.c 's/if (!pp->simulated) pr_remove_tag(bt, c->e, (pr_pokemon \*)p, tag);/(void)0;/'
# Protosynthesis / Quark Drive (13f2d8b98)
plant highest-stat-counts-without-abilities src/pokemon.c 's/for (int i = 0; i < p->n_tags \&\& !sp->ignore_ability; i++)/for (int i = 0; i < p->n_tags; i++)/'
# Fusion Flare / Bolt (fef147ee7)
plant fusion-bolt-off-field src/move_attrs.c '/if (!p->on_field) { stopped = true; break; }/d'
# post-faint abilities (74b3c9f36)
plant faint-reset-first src/phases.c 's/^    reset_summon_data(p);$/    (void)0;/' 's/^    if (!f->prevent_instant_revive) {$/    reset_summon_data(p);\n    if (!f->prevent_instant_revive) {/'
plant faint-reset-before-knockout src/phases.c 's/^    reset_summon_data(p);$/    (void)0;/' 's/^    pr_apply_ab_attrs(bt, PR_AC_PostFaintAbAttr, &faint_params);$/    pr_apply_ab_attrs(bt, PR_AC_PostFaintAbAttr, \&faint_params);\n    reset_summon_data(p);/'
plant faint-never-reset src/phases.c 's/^    reset_summon_data(p);$/    (void)0;/'
# loot of a fainted enemy (effbdcdba, 3368c11f9)
plant loot-detached-at-faint src/pickup.c 's/^    stock->loot_ref=++bt->loot_ref_max;.*$/    stock->loot_ref=++bt->loot_ref_max; stock->pokemon_id=0;/'
plant revival-keeps-loot src/phases.c '/^    pr_reclaim_post_battle_loot(bt,p);$/d'
plant revival-takes-any-loot src/pickup.c 's/if(!stock||stock->pokemon_id!=(int64_t)p->id)continue;/if(!stock)continue;/'
plant revival-takes-other-loot src/pickup.c 's/if(!stock||stock->pokemon_id!=(int64_t)p->id)continue;/if(!stock||stock->pokemon_id==(int64_t)p->id)continue;/'
plant battle-end-keeps-owner src/engine.c '/^    pr_detach_post_battle_loot(bt);$/d'
plant detach-reaches-first-loot-only src/pickup.c 's/for(int i=0;i<bt->post_battle_loot;i++){$/for(int i=0;i<bt->post_battle_loot\&\&i<1;i++){/'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]
