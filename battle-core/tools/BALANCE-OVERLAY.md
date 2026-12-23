# Balance overlay (upstream 1.12.3.0 data on the 8555c08 code)

Since 2026-12-13 the port's generated data and native fixtures come from upstream commit `8555c08` (code) **plus**
`balance-overlay-1.12.3.0.patch`: the data tables of upstream `0b777a9` (v1.12.3.0) under `src/data/balance`
(species stats, abilities, passives, level moves, TMs, egg moves, signature species, forbidden/superceded moves, one biome table).
Nothing else of 1.12.3.0 is in it: no rules code, `rates.ts`, `starters.ts`, `timed-events.ts` or form-change hunks, and no
item/modifier rework.

`AbilityId.SPECIAL_ORDER` is written as `320` (the id lorenzo's Mega Tatsugiri ability already uses). To let upstream's code run with
Remoraid/Octillery/Tatsugiri holding it, the scratch checkout also gets `SPECIAL_ORDER` appended to `src/enums/ability-id.ts` and an
empty `new AbBuilder(AbilityId.SPECIAL_ORDER, 9).build()` in `init-abilities.ts` (both are in the patch). It has no effect.

## Rebuilding a scratch upstream

    git -C <upstream> checkout 8555c08c823b856cbec4eb99ca84ea52a955836d    # + the port's locales/assets as in setup-upstream.sh
    git -C <upstream> apply battle-core/tools/balance-overlay-1.12.3.0.patch

Then the usual producers and `redump.sh` scripts run against it. `tools/reproduce-*.sh` still insist on the plain 8555c08 tree
(`git diff --name-only -- src`), so they stop at the overlay; run their producer by hand as the PR for the overlay did.

## Ability Randomizer overlay (third patch)

The pin has no Ability Randomizer challenge. `ability-randomizer-overlay-1.12.3.0.patch` adds upstream 1.12.3.0's (commit a7e8796f6) to the scratch
checkout, on top of the balance overlay: the challenge class and `loadChallenge`, the `CHALLENGES`/`ChallengeType` enum values, the
`getAbility`/`getPassiveAbility` hooks in `pokemon-species.ts`, the `STARTER_COST` order in `game-data.ts`, the achievement and ribbon blocks, the
Training Session disallow, and the UI hunks. Order: balance overlay, egg-price overlay, then this one (`patch -p1` or `git apply`).
`game-core/tools/abrdiff.sh <checkout> [N] [seed]` runs the producer against it. For a battle-core redump (`redump.sh`) use a tree without the
`SPECIAL_ORDER` hunks (`gen_tables.py` asserts it is not an upstream enum).

## Trace passive overlay (fourth patch)

`trace-passive-overlay-1.12.3.0.patch` is upstream a47918151 (`git diff effbdcdba a47918151 -- src`, v1.12.3.0): Trace copies the target's passive when it is
itself a passive, `getPassiveAbility` reads `summonData.passiveAbility` first, `setTempAbility` takes an ability id. It applies cleanly (`git apply`) on the
pin with the balance overlay. `tools/trace-passive-diff.sh <checkout> [seed] [cases]` runs the producer (`tools/build-trace-passive-proof.py`) against it.

## Ability Randomizer follow-ups (sixth patch)

`ability-randomizer-followups-overlay-1.12.3.0.patch` goes on top of the Ability Randomizer overlay (`git apply`): Shields Down is one of the abilities value 3 keeps
(13f1139f0), Fresh Start adds the stored reduction back to the cost instead of replacing it (1e55f5b74), and `applyChallenges` no longer stops at the first
challenge that answers true (5b7646e69, `challenge-utils.ts`), so Fresh Start and the Ability Randomizer both change a starter's cost. `game-core/tools/abrdiff.sh` and
`abrplant.sh` take that tree (the scratch checkout `up-abl` in the PR that made it): 100 cases, 18,263 checks, 0 differences; 49 plants caught. The producer walks a fixed list
of every (species, form, slot) holding a kept ability in each value-3 case, so no kept ability depends on the random sample.

## Rules fixes overlay (fifth patch)

`rules-fixes-overlay-1.12.3.0.patch` carries the upstream 1.12.3.0 rules fixes the port takes (all under `src/`, on top of the balance, egg-price and Trace overlays,
`git apply`): Milk Drink targets allies and Life Dew no longer fails on a full-HP target (data), Captivate's per-target gender check and its legal-target condition,
Sketch fails when transformed, No Retreat fails after one success, Gorilla Tactics' Attack x1.5 is the ability's (`StatMultiplierAbAttr`) and the lock goes with the
ability (`PreLeaveFieldRemoveBattlerTagAbAttr`), Sticky Hold no longer works after faint, Protosynthesis/Quark Drive ignore their own boost when picking the highest stat,
Cloud Nine/Air Lock count for fog's accuracy, a frenzy move keeps its last targets when no foe is left to roll, a multi-hit move stops when its user faints, Shell Bell is
not triggered by Future Sight, Fusion Flare/Bolt stop at a Pokemon that left the field, and the summon data of a fainted Pokemon is reset after its post-faint and
knock-out abilities. It also holds the Battle Bond fusion fix (74b0ca961: any fusion qualifies for the stat boost after a knock-out; the closure `ability:210` has a new hash), the
flee fix (86649c6b4: a successful run gives no reward even after a kill, `BattleEndPhase`) and the loot fixes (Revival Blessing returns the revived enemy's banked loot, effbdcdba; the loot items keep their holder until the battle ends and
BattleEndPhase sets their pokemonId to -1 before Pickup, 3368c11f9), which the port takes too, and the flyout hunk (b0c17793d), which the port does not use. The fixtures regenerated with it: `final-boss-faint`, `final-boss-dialogue`, `turn-order`, `turn-actors` (their producers run in a tree with all five
patches) and the closure capsule. `tools/doublesdiff.sh <checkout> [cases] [seed]` on that tree is the differential that found the port's differences.

## Mystery encounters overlay (seventh patch)

`mystery-encounters-overlay-1.12.3.0.patch` goes on top of the rules-fixes tree (`git apply`): upstream 3234af2e6 (Uncommon Breed: the egg move is drawn with `randSeedItem`, the extra egg move skips the first, stat stages Def/SpDef below wave 150 and Def/SpDef/Spd from 150), d80590309 (Clowning Around: 13 abilities, Mr. Mime knows Metronome instead of Ally Switch; the shiny commits d71fc74cc/6ed308fd7 net to nothing) and 8473de9f9 (Training Session: a fusion cannot be trained, and the encounter needs one unfused member, fainted ones counted). `game-core/tools/breeddiff.sh`, `clowndiff.sh` and `trainingdiff.sh` assert the exact pin HEAD, so they were run as copies without the `rev-parse HEAD` line (and `GC_MYS_OUT` an absolute path): seeds 777/4242/9001, 0 differences for Breed and Clowning Around; Training Session seed 777, 300 cases with fused members, 11,910 fields, 0 differences. The comparators' expectations for those three encounters now follow 1.12.3.0, not the pin.

## Moveset generator overlay (eighth patch)

`moveset-generator-overlay-1.12.3.0.patch` goes on top of the rules-fixes tree (`git apply`; the mystery-encounters overlay is independent): upstream's enemy moveset generator at
v1.12.3.0 (`src/ai/ai-moveset-gen.ts`, commits e6137c1eb and e14b84581) with the `RequireTypeCondition` / `hasCondition(fn)` / `getTypes({ forMoveGen })` hunks it needs in
`move-condition.ts`, `move.ts` and `pokemon.ts`. What it changes, all ported as written (quirks included): every Pokemon, wild too, is forced a STAB move of its Tera type
(`getTypes({ forMoveGen })` answers the Tera type alone; Terapagos Stellar, Ogerpon by form, Shedinja Bug), priority moves are not forced above level 45, Burn Up and Double Shock
need the type (bosses and trainers), the fill step keeps two damaging moves when the pool has them, the generate loop runs while `baseWeights.size > 0`.
`game-core/tools/movegendiff.sh` asserts the exact pin HEAD like the other rigs, so it is run as a copy without its `rev-parse HEAD` lines (and `GC_MG_OUT` absolute):
`sed '/rev-parse HEAD/d; s|^HERE=.*|HERE=<repo>/game-core|' game-core/tools/movegendiff.sh > /tmp/mvdiff.sh; sh /tmp/mvdiff.sh <tree> <cases> <seed>` (seeds 777/4242/9001; `GC_MG_RND=1` replays the Challenge Mode trace). The trace now carries each case's Tera type (the comparator passes it as `tera_type`; the producer sets `teraType`, else it keeps the
one Pokemon the producer reuses). `gen/out/gc_movegen_data.c` is redumped from this tree (`gen/dump-movegen.test.ts`: Gorilla Tactics is a StatMultiplier now, the require-type
table, `PRIORITY_STAB_LEVEL_CUTOFF`). `game-core/tools/regen-moveset-fixtures.sh <tree>` re-runs every producer whose fixture holds what upstream's generator makes (wild, wild
boss, fused boss, constructor finish, Weird Dream, and `adapter-legacy.native.inc`: the rows run-core's pinned "clean factory" used to answer for Caterpie, Weedle, Magikarp and
Ditto, which game-core no longer routes there). `MG_PLANT_PREBUILT=<build dir> tools/movegenplant.sh` reuses one build for every plant (about 3 minutes instead of hours).

## Trainer config overlay (ninth patch)

`trainer-config-overlay-1.12.3.0.patch` goes on top of the moveset-generator tree (`git apply`): upstream 1.12.3.0's trainer party generation. `trainer-config.ts` (balance:
the pools, templates and closures; the Doctor and Musician level-move filters are the only ones left, Baker, Firebreather and Parasol Lady use species lists now),
`trainer.ts` (`genPartyMember(index, level, isDoubleTrainer, usingPartyMemberFunc)`, `representedSpecies` instead of `checkDuplicateSpecies`, the retry rules with 25 attempts,
the specialty-type rule), `encounter-phase.ts` and the mystery-encounter `initBattleWithEnemyConfig` (predetermined members first, with the function's key as the index, which
moves the seed offset; `battle.enemyParty` has holes meanwhile, so `initialTeamIndex` and `isBalanced(length)` read the hole-ridden length), `ai-species-gen.ts` (a trainer's
specialty type filters the evolutions), `rival-team-gen.ts` (the second type always counts in `getWeakTypes`), `evil-admin-trainer-pools.ts`, and `pokemon.ts`
(`setMove` / `replaceInMoveset` / `addIfNotInMoveset`, the final 1.12.3.0 versions, not those of commit 87cf0f615). run-core reads it through `tools/redump.sh` (trainers,
trainerspecies, evolutions, pokemongen: its specialty table lives in `run_pokemongen.c`) and `tools/gen-evil-closures.py` (the ops `REPLACE_MOVE` and `ADD_IF_NOT`).
`run-core/tools/difftest.sh <tree> N seed <trainerspecies|trainerparty|rival|gym_e4>` has no pin assert; game-core's `tools/evildiff.sh` and `trtestdiff.sh` do, so run them as
copies without the `rev-parse HEAD` line (`DIFF_MODE=gym` for the gym leaders and the Elite Four: `gymdiff.sh`'s producer has no post-process lines and so cannot see the
closures that set `abilityIndex` after the constructor). `run-core/tools/trainerconfigplant.sh` plants the changed rules.

## Balance code overlay (tenth patch)

`balance-code-overlay-1.12.3.0.patch` goes on top of the rules-fixes tree (`git apply`; the offsets it needs are tolerated): the code hunks of v1.12.3.0 that move numbers the port
reads from the dump. `move.ts`: Screech accuracy 85 to 100, Rock Slide accuracy 90 to 95 and flinch 30 to 20, Steel Wing 90 to 100, Metal Sound 85 to 100, Frost Breath 90 to 100,
the second Substitute bypass in `hitsSubstitute` (`BypassSubstituteAbAttr`) and Curse reading the user's own types when its Tera type is Stellar
(`returnOriginalTypesIfStellar`); `ab-attrs.ts` / `init-abilities.ts`: the new `BypassSubstituteAbAttr` (Stalwart has it, as the port's `PR_AC_BypassSubstituteAbAttr`) and Toxic Boost 1.5x to 2x.
The evolution item weights of the same release are a separate patch in reward-core (`reward-core/tools/evolution-item-weights-overlay-1.12.3.0.patch`).
Not in it on purpose: the Soothe Bell event weight (his timed events are his own).

Rebuilding the tree the generated data comes from (`tools/redump.sh <tree>`, main reproduces byte for byte): the balance, egg-price, Ability Randomizer, Ability Randomizer follow-ups, Trace and
rules-fixes overlays, then this one, plus the Battle Bond fusion hunk of upstream 74b0ca961 in `init-abilities.ts` (no overlay file carries it; without it closure `ability:210` differs).
Leave the moveset-generator and trainer-config overlays OUT of that tree (`gen_tables.py` stops on `RequireTypeCondition`), and remove the two `SPECIAL_ORDER` lines
(`ability-id.ts` and the empty builder in `init-abilities.ts`) because `gen_tables.py` asserts it is not in the dump's enum. Differentials (`tools/difftest.sh`, `doublesdiff.sh`) take the same stack with the Battle Bond hunk, SPECIAL_ORDER kept, and the
moveset-generator and trainer-config overlays on top. The mystery-encounters overlay does not apply on top of that stack.
`tests/fixtures/closure-identity.native.json.gz` is rebuilt from `gen/upstream/*.json` of the redump tree (same files, same producer; the `balance_overlay` field says what the tree held).

## Known producer settings (not in the producers' own comments)

- `tests/mystery-weird.producer.test.ts`: `GC_W=42 GC_WD_N=120 GC_MYS_SEED=777`
- `tests/fusion.producer.test.ts`: `GC_FUSION_N=600 GC_FUSION_SEED=777`
- `game/tests/pokedex-list.producer.test.ts`: `GC_PX_FILTERS=30` (and the new variant masterlist). Since the egg-pity PR its fixture is made
  with a second overlay on top of the first, `egg-price-overlay-1.12.3.0.patch` (`git apply`; `getSameSpeciesEggCandyCounts` returns upstream
  1.12.3.0's flat price by point cost, which the Pokedex "Egg" filter reads). The code at 0b777a9 cannot make this fixture: its Pokedex UI differs.
- wild/boss retained producers take a filtered `wild-movesets.legacy-inputs` (wild: kind 1 or not legacy and not boss, 1025 rows;
  boss: kind 0, not legacy, boss, 750 rows); `tools/regen-moveset-fixtures.sh` does the filtering (and also replays the 1,131 `legacy` rows into `adapter-legacy.native.inc`)
- the pinned hashes in `build-trainer-constructor-proof.py` and `build-gym-egg-proof.py` cover observations; they were re-pinned
  because the same inputs were re-observed with the new data (again on 2026-12-16 for the moveset generator: the trainer, grunt, gym-egg and
  Daily start fixtures hold movesets). Their `reproduce-*.sh` scripts assert the pin, so run copies without the `rev-parse`/`git -C`/`cmp` lines
  against the moveset-overlay tree; `daily_start_host_test.c` keeps the moves/PP of its six starters from the same producer
  (`GC_DAILY_N=2 GC_DAILY_SEEDS=MjAyNC0wNS0xMA==,MjAyNi0xMi0xMA==`).
