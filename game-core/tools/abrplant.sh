#!/bin/sh
# The Ability Randomizer: show the comparator and the host test can fail. Each plant changes one line of a copy of battle-core or game-core; a trace plant
# replays tests/ability-randomizer.producer.test.ts's trace (from tools/abrdiff.sh) through the copy and must make tests/ability_randomizer_diff_test.c exit 1,
# a host plant must make tests/ability_randomizer_host_test.c exit 1.
# Usage: tools/abrplant.sh <trace>        (ONLY="name ..." runs a subset)
set -e
TRACE=$(CDPATH= cd -- "$(dirname "${1:?trace}")" && pwd)/$(basename "$1")
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
WORK=${WORK:-/tmp/game-core-abr-plant}
fails=0; total=0
plant() {
  KIND=$1; NAME=$2; FILE=$3; EXPR=$4
  if [ -n "${ONLY:-}" ]; then case " $ONLY " in *" $NAME "*) ;; *) return 0 ;; esac; fi
  W="$WORK/$NAME"
  rm -rf "$W"; mkdir -p "$W/game-core"
  (cd "$HERE" && tar cf - --exclude=./build .) | tar xf - -C "$W/game-core"
  mkdir -p "$W/build"
  case $FILE in
  battle-core/*)
    for d in battle-core run-core ai-core reward-core; do mkdir -p "$W/$d"; (cd "$ROOT/$d" && tar cf - --exclude=./build --exclude=./node_modules .) | tar xf - -C "$W/$d"; done
    SRC="$ROOT/$FILE"; DST="$W/$FILE" ;;
  *)
    for d in battle-core run-core ai-core reward-core; do ln -s "$ROOT/$d" "$W/$d"; done
    for d in ai-core reward-core run-core; do [ ! -d "$HERE/build/$d" ] || cp -a "$HERE/build/$d" "$W/build/$d"; done
    SRC="$HERE/src/$FILE"; DST="$W/game-core/src/$FILE" ;;
  esac
  sed -i "$EXPR" "$DST"
  n=$(diff "$SRC" "$DST" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  if [ "$KIND" = trace ]; then TEST=ability_randomizer_diff_test; else TEST=ability_randomizer_host_test; fi
  make -s -j8 -C "$W/game-core" BUILD="$W/build" "$W/build/$TEST" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0
  if [ "$KIND" = trace ]; then "$W/build/$TEST" "$TRACE" >"$W/out.txt" 2>&1 || st=$?; else "$W/build/$TEST" >"$W/out.txt" 2>&1 || st=$?; fi
  echo "$NAME ($TEST): exit $st, $(grep 'TOTAL' "$W/out.txt" || true)"
  total=$((total + 1)); [ "$st" = 1 ] || fails=$((fails + 1))
  [ -n "${KEEP_WORK:-}" ] || rm -rf "$W"   # each copy holds a build: the disk would fill
}
A=battle-core/src/ability_randomizer.c
# the roll
plant trace seed-no-species $A 's/pr_seed_shift(&s, &ctx.seed, 500 \* species + ability);/pr_seed_shift(\&s, \&ctx.seed, ability);/'
plant trace seed-no-ability $A 's/pr_seed_shift(&s, &ctx.seed, 500 \* species + ability);/pr_seed_shift(\&s, \&ctx.seed, 500 * species);/'
plant trace seed-factor-400 $A 's/pr_seed_shift(&s, &ctx.seed, 500 \* species + ability);/pr_seed_shift(\&s, \&ctx.seed, 400 * species + ability);/'
plant trace roll-from-one $A 's/return ids\[pr_rng_integer_in_range(&r, 0, n - 1)\];/return ids[pr_rng_integer_in_range(\&r, 1, n - 1)];/'
plant trace roll-wave-seed $A 's/    pr_rng_sow(&r, &s);/    pr_rng_sow(\&r, \&ctx.seed);/'
# the list
plant trace list-has-commander $A 's/case ABILITY_ID_NONE: case ABILITY_ID_COMMANDER:/case ABILITY_ID_NONE:/'
plant trace list-has-none $A 's/case ABILITY_ID_NONE: case ABILITY_ID_COMMANDER:/case ABILITY_ID_COMMANDER:/'
plant trace list-has-disguise $A 's/    case ABILITY_ID_DISGUISE: case ABILITY_ID_FORECAST: case ABILITY_ID_GULP_MISSILE: case ABILITY_ID_HUNGER_SWITCH:/    case ABILITY_ID_FORECAST: case ABILITY_ID_GULP_MISSILE: case ABILITY_ID_HUNGER_SWITCH:/'
plant trace list-has-zen-mode $A 's/case ABILITY_ID_ZEN_MODE: case ABILITY_ID_ZERO_TO_HERO:/case ABILITY_ID_ZERO_TO_HERO:/'
plant trace list-has-truant $A 's/    case ABILITY_ID_STALL: case ABILITY_ID_TRUANT: case ABILITY_ID_WIMP_OUT:/    case ABILITY_ID_STALL: case ABILITY_ID_WIMP_OUT:/'
plant trace list-has-wimp-out $A 's/    case ABILITY_ID_STALL: case ABILITY_ID_TRUANT: case ABILITY_ID_WIMP_OUT:/    case ABILITY_ID_STALL: case ABILITY_ID_TRUANT:/'
plant trace list-has-unimplemented $A 's/ || (a->flags \& AB_FLAG_UNIMPLEMENTED)) continue;/) continue;/'
# what each value changes
plant trace value-2-keeps-form-abilities $A 's/    if (ctx.value > 2) {/    if (ctx.value > 1) {/'
plant trace value-3-rolls-form-abilities $A 's/    if (ctx.value > 2) {/    if (ctx.value > 3) {/'
plant trace passive-at-value-1 $A 's/    return ctx.value < 2 ? passive : roll(species, passive);/    return ctx.value < 1 ? passive : roll(species, passive);/'
plant trace passive-not-at-value-3 $A 's/    return ctx.value < 2 ? passive : roll(species, passive);/    return ctx.value != 2 ? passive : roll(species, passive);/'
plant trace keeps-schooling $A 's/case ABILITY_ID_SCHOOLING: case ABILITY_ID_POWER_CONSTRUCT: case ABILITY_ID_BATTLE_BOND: case ABILITY_ID_DISGUISE:/case ABILITY_ID_POWER_CONSTRUCT: case ABILITY_ID_BATTLE_BOND: case ABILITY_ID_DISGUISE:/'
plant trace keeps-battle-bond $A 's/case ABILITY_ID_POWER_CONSTRUCT: case ABILITY_ID_BATTLE_BOND: case ABILITY_ID_DISGUISE:/case ABILITY_ID_POWER_CONSTRUCT: case ABILITY_ID_DISGUISE:/'
plant trace keeps-tera-shell $A 's/case ABILITY_ID_ICE_FACE: case ABILITY_ID_SHIELDS_DOWN: case ABILITY_ID_ZERO_TO_HERO: case ABILITY_ID_TERA_SHIFT: case ABILITY_ID_TERA_SHELL:/case ABILITY_ID_ICE_FACE: case ABILITY_ID_SHIELDS_DOWN: case ABILITY_ID_ZERO_TO_HERO: case ABILITY_ID_TERA_SHIFT:/'
plant trace keeps-teraform-zero $A 's/        case ABILITY_ID_TERAFORM_ZERO:$/        case ABILITY_ID_TERAFORM_ZERO + 100000:/'
plant trace keeps-shields-down $A 's/case ABILITY_ID_ICE_FACE: case ABILITY_ID_SHIELDS_DOWN: case ABILITY_ID_ZERO_TO_HERO:/case ABILITY_ID_ICE_FACE: case ABILITY_ID_ZERO_TO_HERO:/'
# the starter costs (trace: Q lines)
plant trace cost-nincada $A 's/case SPECIES_ID_NINCADA: return -2;/case SPECIES_ID_NINCADA: return -1;/'
plant trace cost-meditite $A 's/case SPECIES_ID_MEDITITE: return -1;/case SPECIES_ID_MEDITITE: return 0;/'
plant trace cost-azurill $A 's/case SPECIES_ID_AZURILL: return -1;/case SPECIES_ID_AZURILL: return -2;/'
plant trace cost-dewpider $A 's/case SPECIES_ID_DEWPIDER: return -1;/case SPECIES_ID_DEWPIDER: return 1;/'
plant trace cost-archen $A 's/case SPECIES_ID_ARCHEN: return 1; /case SPECIES_ID_ARCHEN: return 2; /'
plant trace cost-slakoth $A 's/case SPECIES_ID_SLAKOTH: return 2; /case SPECIES_ID_SLAKOTH: return 1; /'
plant trace cost-regigigas $A 's/case SPECIES_ID_REGIGIGAS: return 1;/case SPECIES_ID_REGIGIGAS: return 2;/'
plant trace cost-ignored-with-fresh-start gc_challenge.c 's/    if (set \&\& set->value\[CHALLENGES_FRESH_START\]) return gc_starter_cost(species) + pr_ability_randomizer_cost_delta(species);/    if (set \&\& set->value[CHALLENGES_FRESH_START]) return gc_starter_cost(species);/'
plant trace cost-after-reductions gc_mon.c 's/    double v = base + pr_ability_randomizer_cost_delta(species);/    double v = base;/'
# where it is read (battle-core's getAbility and getPassiveAbility, game-core's creation)
plant trace pokemon-fusion-ability-not-rolled battle-core/src/pokemon.c 's/        return pr_form_ability(form, p->fusion_ability_index);/        return p->fusion_ability_index == 0 ? form->ability1 : p->fusion_ability_index == 1 ? form->ability2 : form->ability_hidden;/'
plant trace pokemon-ability-not-rolled battle-core/src/pokemon.c 's/    uint16_t ability = pr_form_ability(form, p->ability_index);/    uint16_t ability = p->ability_index == 0 ? form->ability1 : p->ability_index == 1 ? form->ability2 : form->ability_hidden;/'
plant trace pokemon-passive-not-rolled battle-core/src/pokemon.c 's/    return pr_species_passive(form->species, form->passive);.*/    return form->passive;/'
plant trace pokemon-passive-rolled-on-fusion-species battle-core/src/pokemon.c 's/    return pr_species_passive(form->species, form->passive);.*/    return pr_species_passive(p->fusion_species ? p->fusion_species : form->species, form->passive);/'
plant trace creation-ability-not-rolled gc_mon.c 's/    const int id = pr_form_ability(f, ability_index);.*/    const int id = ability_index == 0 ? f->ability1 : ability_index == 1 ? f->ability2 : f->ability_hidden;/'
plant trace sync-ignores-value gc_challenge.c 's/    pr_ability_randomizer_set(set->value\[CHALLENGES_ABILITY_RANDOMIZER\], &r->seed);.*/    pr_ability_randomizer_set(set->value[CHALLENGES_ABILITY_RANDOMIZER] ? 1 : 0, \&r->seed);/'
# the host test: admission, save, blocks
plant host max-two gc_challenge.c 's/    3,  \/\* ABILITY_RANDOMIZER \*\//    2,  \/* ABILITY_RANDOMIZER *\//'
plant host max-four gc_challenge.c 's/    3,  \/\* ABILITY_RANDOMIZER \*\//    4,  \/* ABILITY_RANDOMIZER *\//'
plant host not-played gc_challenge.c 's/^           | (1u << CHALLENGES_ABILITY_RANDOMIZER);/           | 0;/'
plant host ribbons-not-blocked gc_challenge.c 's/ || v\[CHALLENGES_ABILITY_RANDOMIZER\]) return 0;.*/) return 0;/'
plant host achievements-not-blocked gc_up_achv.c 's/ || v\[CHALLENGES_ABILITY_RANDOMIZER\] > 0; }/; }/'
plant host me-allowed gc_mystery.c 's/(1u<<12),0,0},   \/\* withDisallowedChallenges(ABILITY_RANDOMIZER) \*\//0,0,0},/'
plant host new-run-keeps-value gc_run.c 's/^    pr_ability_randomizer_set(0, NULL);$/    (void)0;/'
plant host load-keeps-value gc_save.c 's/^    pr_ability_randomizer_set(0, NULL);$/    (void)0;/'
plant host section-always-written gc_save.c 's/        if (run->challenges.value\[CHALLENGES_ABILITY_RANDOMIZER\]) {/        if (1) {/'
plant host section-zero-loads gc_save.c 's/||ar.pos!=ar.n||!chal.value\[CHALLENGES_ABILITY_RANDOMIZER\])) {/||ar.pos!=ar.n)) {/'
plant host section-in-classic-loads gc_save.c 's/    if (cr.bad \&\& !section(&body,"ability_randomizer").bad) {.*/    (void)0;/'
plant host section-value-unchecked gc_save.c 's/        if (!gc_challenge_set_valid(&chal,NULL)) { \*why="the challenges are damaged";return false; }/        (void)0;/'
plant host challenges-section-widened gc_save.c 's/#define GC_CHALLENGES_V1 12/#define GC_CHALLENGES_V1 13/'
echo "$total plants, $fails not caught"
[ "$fails" = 0 ]
