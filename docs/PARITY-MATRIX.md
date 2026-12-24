# Parity matrix

Baseline audit of 2026-12-24, on main `b446149` plus the four save-equality fixes that arrived with this file.
This is a status sheet, not a task list. Battle-core's task list stays
[battle-core/COMPLETION-CHECKLIST.md](../battle-core/COMPLETION-CHECKLIST.md) (all of its "required before claiming
completion" boxes are still open). Intended differences from upstream are in [DEVIATIONS.md](DEVIATIONS.md).

## Upstream target

| Part | Pin |
|---|---|
| Code | `pagefaultgames/pokerogue` `8555c08c823b856cbec4eb99ca84ea52a955836d` |
| 1.12.3.0 overlays, `battle-core/tools/`, in this order | `balance`, `egg-price`, `ability-randomizer`, `ability-randomizer-followups`, `trace-passive`, `rules-fixes`, `mystery-encounters`, `balance-code`, `moveset-generator`, `trainer-config` (each `<name>-overlay-1.12.3.0.patch`) |
| 1.12.3.0 overlay, `reward-core/tools/` | `evolution-item-weights-overlay-1.12.3.0.patch` |
| Locales for differentials | `270ed0a2938b2c3e2e34e7de940e84aecadf548b` |
| Assets the SD pack converts | `2417b23e196eef1473ae862df4e2c5c33fc0c2dc` (`battle-core/tools/port-assets-commit.txt`) |
| Locales the SD pack ships | `bbb74c7d2c36cdf33b02c84ae8a931c4078d6cdd` (`sd-builder/pins.json`) |

The overlay stack does not apply cleanly as one series. `mystery-encounters` conflicts with the Training Session hunk
of `ability-randomizer`, and `trainer-config` on top of `mystery-encounters` leaves
`encounter-phase-utils.ts` referring to a variable it moved out of scope. To build a tree that the encounter
comparisons can run on: apply both rejected Training Session hunks by hand, then reverse `trainer-config` for
`src/data/mystery-encounters/utils/encounter-phase-utils.ts` only. The Battle Bond fusion change (upstream
`74b0ca961`) has no overlay file.

## How to read the table

- **Implementation:** Implemented, Stub (a counted stand-in runs instead), Missing, or Intentionally excluded.
- **Differential:** "Differentially verified" means upstream's recorded behaviour was compared with the port, for the
  cases compared and no more. (CI) = replayed on every pull request. (rerun) = compared again with a pinned upstream
  copy on 2026-12-24. (23 Dec) = run by the battle and run audit of the day before, on main `30b5748` with the overlay
  stack; not rerun here. (record) = a validation file or script in the repository says so; not rerun.
  CI replays recorded upstream results for specific mechanics only; the random differentials are run by hand.
- **Integration:** "Integration verified" means a test CI runs drives the feature inside a real run or the app and
  checks the result.
- **Hardware:** "Hardware verified" needs a dated result in [HARDWARE-ACCEPTANCE.md](HARDWARE-ACCEPTANCE.md). There is
  none yet. The owner has played builds on a 3DS, but no per-feature record is in the repository.
- **unknown** means this audit did not check it.

## Proven gaps, ranked

| # | Gap | Where | Evidence |
|---|---|---|---|
| 1 | **Fixed 2026-12-24:** Daily Run enemies get upstream's movesets (every one had its last four level moves) | `game-core/src/gc_movegen.c`, `gc_moveset.c` | `gcplay --auto 100 --daily --deep`: 8157 stand-in uses before, 0 after; `evildiff.sh` with `DIFF_MODE=daily` and `movegendiff.sh` with `GC_MG_DAILY=1` |
| 2 | **Fixed 2026-12-24:** with the Ability Randomizer on, every battle was a lone wild Rattata with stand-in moves (first reported here as stand-in moves only) | `run-core/include/pr/run.h` (the challenge was not in the list run-core accepts), `game-core/src/gc_movegen.c` | waves 1 and 8 on six seeds before; `wildenemytest` 20,000 cases, `evildiff.sh` 6,000 and `movegendiff.sh` with the challenge on, 0 mismatches |
| 3 | **Fixed 2026-12-24:** critical captures happen outside Daily Run and the Catching Charm works (both did nothing) | `battle-core/src/phases.c` `pr_critical_capture_chance`, `game-core/src/gc_battle.c` | `critcapturediff.sh`, 20,000 cases, 0 mismatches |
| 4 | **Fixed 2026-12-24:** the Healing Charm raises healing in battle (it only raised shop healing) | `battle-core/src/phases.c` `pr_heal_amount`, `game-core/src/gc_items.c` | `healdiff.sh`, 20,000 cases, 0 mismatches |
| 5 | **Fixed 2026-12-24:** a Mint works on a Pokemon with a vitamin, Soul Dew, Shuckle Juice, Old Gateau or Macho Brace (it was taken and did nothing), past level 255 and in Spliced Endless. Still refused, read in code: a transient virtual stack in the inventory, which a wave's end clears | `game-core/src/gc_reward.c` `apply_mint`, `reward-core/src/mint.c` | `mintdiff.sh` with stat items, 8,000 cases, 0 mismatches; `gcplay --auto 300 --deep`: 23 Mint stand-ins before, 0 after |
| 6 | A Pokemon bought from the Salesman has a stand-in moveset (being fixed in another thread) | `gc_moveset.c` | 179 uses in 500 deep Classic runs, all from this encounter |
| 7 | No seeded complete-run comparison with upstream exists | `game-core/tools/` | none of the `*diff.sh` scripts plays a whole run |
| 8 | A trainer's name goes without its title in messages | `gc_run.c` | counted in nearly every soak run |

Smaller, **fixed 2026-12-24:** vitamins, Wide Lens and Multi Lens take their own effect beside stat items, fused
Pokemon, levels past 255 and Spliced Endless (before, the item was only added as held and the stats were not
recalculated). `vitamindiff.sh`, `multiacquirediff.sh` and `wideacquirediff.sh` with those cases, 8,000 cases each,
0 mismatches. In `gcplay --auto 300 --deep` the "reward taken without its own effect" counter went from 939 to 800.

**Fixed 2026-12-24, second pass:** the other 800 were the Soothe Bell's friendship gain, which gave up (the holder then
gained without the Bell) while a caught foe's item was still listed. Taking a Soothe Bell, Toxic Orb or Flame Orb also
works beside stat items and fusions now. `soothe-battle-diff.sh`, `soothe-acquisition-diff.sh` and
`orb-acquisition-diff.sh`, 8,000 cases each, 0 mismatches. `gcplay --auto 300 --deep`: the counter is at 0.

The language and text-speed settings and the tutorials are absent.

## Checks that do not run cleanly

Neither is run by CI. Both were reported on 23 December; the second was confirmed again on the 24th.

- `run-core` `difftest.sh all` stops at the `encounter` suite: its upstream producer crashes against the `trainer-config`
  overlay, so the suites after it need running one by one.
- `reward-core` `moneyitemtest --selftest` fails on a synthetic case (2048 Amulet Coins at wave 10000).

## Battle

| Feature | Implementation | Differential | Integration | Hardware | Evidence and notes |
|---|---|---|---|---|---|
| Turn engine, damage, accuracy, criticals | Implemented | Differentially verified (CI, 23 Dec) | Integration verified | unknown | damage 1000 of 1000, 19 turn modes 18,980 turns with 0 mismatches |
| Moves (921) | Implemented | Differentially verified (23 Dec), sample | unknown | unknown | Every attribute class in use is referenced. 86 moves are marked unimplemented in the data; upstream marks 119 moves unimplemented and 10 partial, of which the port completes some (DEVIATIONS.md) |
| Abilities (321) and passives | Implemented | Differentially verified (23 Dec), sample | unknown | unknown | Source inventory, checklist box 1 open |
| Held items in battle | Implemented | Differentially verified (record) | unknown | unknown | `battle-core/HELD-ITEM-INVENTORY.md`, `healing_charm_test`, `healdiff.sh` |
| Weather, terrain, arena tags | Implemented | Differentially verified (record) | unknown | unknown | |
| Doubles | Implemented | Differentially verified (CI, record) | Integration verified | unknown | `doubles-host-test`, `multi-host-test`; checklist box 3 open. Fixed 24 Dec: Revival Blessing on a partner already fainted when the wave began now sends it out (it stayed on the bench; this was the app harness report of a lone Pokemon asked from its column, run 15, wave 43). `revival-blessing-diff.sh` covers the empty field slot |
| Switching, fleeing, forced switches | Implemented | Differentially verified (record) | Integration verified | unknown | `battle-end-flee-host-test`; Training Session flee bug fixed with this audit |
| Fusion in battle | Implemented | Differentially verified (CI) | Integration verified | unknown | `fusion-replay`, `fusion-host-test` |
| Tera, Mega and form changes | Implemented | Differentially verified (record) | Integration verified | unknown | `tera-host-test`, `form-lifecycle-host-test` |
| Boss shields and segments | Implemented | Differentially verified (CI) | Integration verified | unknown | `boss_segments_test` |
| Catching | Implemented | Differentially verified (record) | Integration verified | unknown | `catch_test`, `catchdiff.sh`, `critical_capture_test`, `critcapturediff.sh` |
| Experience, levels, friendship | Implemented | Differentially verified (CI, record) | Integration verified | unknown | `wide-exp-phase-host-test` |
| Enemy commands (trainer AI) | Implemented | Differentially verified (23 Dec) | unknown | unknown | `ai-core/README.md`; soak counts a few unported AI cases (Illusion, a modifier subclass) |
| Wide-level Endless arithmetic | Implemented | Differentially verified (record), bounded | unknown | unknown | Checklist box 5 open |

## Run, rewards and saves

| Feature | Implementation | Differential | Integration | Hardware | Evidence and notes |
|---|---|---|---|---|---|
| Wild and boss encounters | Implemented | Differentially verified (23 Dec) | Integration verified | unknown | `run-core/README.md`, `ENDLESS-WAVE-SWEEP-VALIDATION.md` |
| Enemy movesets, Classic and Challenge | Implemented | Differentially verified (CI, record) | Integration verified | unknown | `wild-movesets-host-test`, `wild-boss-movesets-host-test`, `movegendiff.sh` |
| Enemy movesets, Daily Run | Implemented | Differentially verified (record) | Integration verified | unknown | `wild-movesets-host-test`, `trainer-constructor-test`, `movegendiff.sh`, `evildiff.sh` |
| Enemy movesets, Ability Randomizer wild and boss | Implemented | Differentially verified (record) | Integration verified | unknown | `challenge-me-moveset-host`, `movegendiff.sh` with `GC_MG_RND=1` |
| Rivals, gym leaders, Elite Four, champion, evil teams | Implemented | Differentially verified (record) | Integration verified | unknown | `evildiff.sh`, `gymdiff.sh`, `gym-e4-host-test` |
| Enemy held items | Implemented | Differentially verified (record) | unknown | unknown | |
| Biomes and the biome map | Implemented | Differentially verified (record) | Integration verified | unknown | `biome_test` |
| Reward pools and shop | Implemented | Differentially verified (record) | Integration verified | unknown | `rewarddiff.sh`, `reward_test` |
| Reward application | Implemented | Differentially verified (record), per family | Integration verified | unknown | `reward_apply_test`, `vitamin-host-test`, `mint-host-test`, `multi-acquire-host`, `wide-acquire-host` |
| Evolution | Implemented | Differentially verified (CI) | Integration verified | unknown | `level_evo_test`, `shedinja-host-test` |
| Save and resume equivalence | Implemented | n/a (the port's own format) | Integration verified | unknown | `gcplay --save-test`, `resume_test`. One known difference, below |
| Classic mode | Implemented | unknown for a whole run | Integration verified (to wave 200 by soak) | unknown | Gap 7 |
| Endless and Spliced Endless | Implemented | Differentially verified (record), bounded | Integration verified | unknown | `endless-journey-host-test` |
| Daily Run entry and starters | Implemented | Differentially verified (record) | Integration verified | unknown | `daily-start-host-test`, `dailystartdiff.sh` |
| Challenge Mode, 11 selectable challenges | Implemented | Differentially verified (record) | Integration verified | unknown | `challenge-host`, `game-core/CHALLENGE-VALIDATION.md` |
| Mystery encounter selection rules | Implemented | Differentially verified (CI, rerun) | Integration verified | unknown | `rulesdiff.sh`: 31 encounters, 34 biomes, 1302 values, 0 mismatches |
| Mystery encounters | Implemented (gap 6 in one) | See the table below | Integration verified | unknown | |

### Save equality

The roadmap's gate, "the same run with and without saving ends in the same state", held on the old soak, which dies
around wave 10. A deep soak (`gcplay --deep`, waves to 200) broke it in four places, fixed with this audit: a stale
double-battle flag after an encounter without a fight, the trainer AI's memory of revealed abilities not being saved, a
Training Session Pokemon able to teleport out of its own fight, and the tier of a kept Mint not being saved.

One difference remains, inherited from upstream: the tier of a held item with no tier in the player's reward pool
(a Lucky Egg) is a value cached while the game runs and not saved. After a reload, Clowning Around's item shuffle counts
it as Ultra and not Rogue. Upstream's `ModifierData` does not save it either (read in source, not run in upstream).

## Mystery encounters

All 31 are ported. None runs as a plain wild battle. "Rerun" is 100 cases on seed 777 (600 for the small encounters
under `mysterydiff.sh`), against the tree described under "Upstream target"; each comparison covers the options,
costs, items, Pokemon and RNG the encounter's own script observes, not every turn of its battle.

| Encounter | Port status | Differential |
|---|---|---|
| Mysterious Challengers | Full | recorded native cases replayed: 320 configurations, 15607 checks |
| Mysterious Chest | Full | rerun, 0 mismatches (`chestdiff.sh`) |
| Dark Deal | Full | rerun, 0 (`darkdealdiff.sh`) |
| Fight or Flight | Full | rerun, 0 (`fofdiff.sh`) |
| Slumbering Snorlax | Full | rerun, 0 (`snorlaxdiff.sh`) |
| Training Session | Full | rerun, 0 (`trainingdiff.sh`) |
| Department Store Sale | Full | rerun, 0 (`mysterydiff.sh`) |
| Shady Vitamin Dealer | Full | rerun, 0 (`mysterydiff.sh`) |
| Field Trip | Full | rerun, 0 (`mysterydiff.sh`) |
| Safari Zone | Full | rerun, 0 (`safaridiff.sh`) |
| Lost at Sea | Full | rerun, 0 (`mysterydiff.sh`) |
| Fiery Fallout | Full | rerun, 0 (`fierydiff.sh`) |
| The Strong Stuff | Full | rerun, 0 (`strongdiff.sh`) |
| The Pokemon Salesman | Partial: the bought Pokemon's moveset (gap 6) | rerun, 0 (`mysterydiff.sh`) |
| An Offer You Can't Refuse | Full | rerun, 0 (`mysterydiff.sh`) |
| Delibird-y | Full | rerun, 0 (`delibirddiff.sh`) |
| Absolute Avarice | Full | rerun, 0 (`avaricediff.sh`) |
| A Trainer's Test | Full | rerun, 0 (`trtestdiff.sh`) |
| Trash to Treasure | Full | recorded native cases replayed: 192 cases, 23004 checks |
| Berries Abound | Full; boss bar count follows the pin (DEVIATIONS.md) | rerun, 0 (`berriesdiff.sh`) |
| Clowning Around | Full | rerun, 0 (`clowndiff.sh`) |
| Part-Timer | Full | rerun, 0 (`mysterydiff.sh`) |
| Dancing Lessons | Full | rerun, 0 (`dancediff.sh`) |
| Weird Dream | Full | rerun, 0 (`weirddiff.sh`) |
| The Winstrate Challenge | Full | rerun, 0 (`winstratediff.sh`) |
| Teleporting Hijinks | Full | rerun, 0 (`teleportdiff.sh`) |
| Bug-Type Superfan | Full | rerun, 0 (`superfandiff.sh`, `superfanfightdiff.sh`) |
| Fun and Games | Full | rerun, 0 (`mysterydiff.sh`) |
| Uncommon Breed | Full | rerun, 0 (`breeddiff.sh`) |
| Global Trade System | Full | rerun, 0 (`gtsdiff.sh`) |
| The Expert Pokemon Breeder | Full | rerun, 0 (`breederdiff.sh`) |

A soak forced each encounter in 100 deep runs: no run stuck or crashed. CI itself replays only the selection rules and
Weird Dream; the other comparisons need an upstream checkout and run by hand.

One structural risk, not a proven gap: the port runs many encounter fights as wild battles with a flag, where upstream
keeps a separate battle type. This audit fixed the flee and forced-switch checks. The victory check still reads them as
wild; no difference was observed.

## Meta, screens and release

| Feature | Implementation | Differential | Integration | Hardware | Evidence and notes |
|---|---|---|---|---|---|
| Starter select, candy, passives, natures | Implemented | Differentially verified (record) | Integration verified | unknown | `starter_ui_test`, `starters-host-test` |
| Egg gacha and hatching | Implemented | Differentially verified (CI, record) | Integration verified | unknown | `egg-hatch-diff.sh`, `egg-gacha-host` |
| Egg List and Egg Summary | Implemented (a chart fix is open in PR #896) | unknown | Integration verified | unknown | `egglist_screen_test`, `egsummary_screen_test` |
| Pokedex list and species page | Implemented | unknown | Integration verified | unknown | #882 to #895; `pokedexpage_screen_test` |
| Vouchers | Implemented | Differentially verified (record) | Integration verified | unknown | `vouchers-host-test` |
| Achievements (upstream's 76) | Implemented | Differentially verified (record) | Integration verified | unknown | `up-achv-host-test` |
| Game stats, run history | Implemented | unknown | Integration verified | unknown | `gamestats-host-test`, `history_screen_test` |
| Settings | Implemented (core set; language and text speed Missing) | unknown | Integration verified | unknown | `game_settings_test`; DEVIATIONS.md |
| Tutorials | Missing | unknown | unknown | unknown | |
| Move and battle animations | Implemented | unknown | unknown | unknown | only some animations have host tests |
| Music and sound effects | Implemented | unknown | unknown | unknown | |
| SD builder, `.3dsx`, `.cia` | Implemented | n/a | unknown | unknown | checklist: HARDWARE-ACCEPTANCE.md |
| Custom content (Bizarre, Fusion mode, Nemesis, events, football) | Implemented | n/a | not audited here | unknown | outside the parity target |
| Online features | Intentionally excluded | | | | DEVIATIONS.md |
| Upstream's timed-event calendar | Intentionally excluded | | | | DEVIATIONS.md |

## Roadmap claims that were already closed

- The recorded save equality failure was fixed by #101. The new failures above are different ones.
- Daily Run entry exists (#774, #775).
- The species page is merged (#882 to #895).
- All 31 encounters are ported, not only able to appear.
- Enemy movesets are ported for Classic, Challenge and Daily Run, including trainers.
- The core settings set exists (#778 and later).
