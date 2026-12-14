# Challenge Mode, part 1: the foundation and Fresh Start

Upstream pin 8555c08c823b856cbec4eb99ca84ea52a955836d. What this change makes playable: Challenge Mode (`GAME_MODES_CHALLENGE`) in game-core, with
**Fresh Start** (values 1 and 2) as the only challenge. Every other challenge is refused by `gc_run_set_challenges` and by `gc_run_load` until its own PR.

## What upstream has (checked, not assumed)

* `allChallenges` holds 10 challenges. `LOWER_MAX_STARTER_COST` and `LOWER_STARTER_POINTS` exist as ids but are **not** in that list: no value, no effect
  (the earlier plan counted 12; the producer showed the budget staying 10 with them set). Their maxima are 0 here.
* Challenge Mode is Classic with `isChallenge` and the challenge hooks: every strict Classic check in game-core now reads `gc_is_classic_mode`.
* `species.getLevelMoves()` = the species' level moves + `formLevelMoves[forms[0].formKey]`, no duplicate removal, stable-sorted by level
  (Fresh Start's moveset rule reads it; Calyrex and Indeedee have form rows that matter).
* A starter without a tera type gets `starterPokemon.species.type1` (the species', not the form's). game-core used the form's: fixed in `gc_mon.c`
  (Oricorio Pom-Pom was the case the differential caught; the change is for every mode).

## Differential (upstream functions replayed)

`tools/challengestartersdiff.sh <upstream checkout> [N] [seed]` runs `tests/challenge-starters.producer.test.ts` in the pinned upstream
(Node 22, vitest): per case a random profile (dex, natures, abilities, passives, IVs, egg moves, value reduction), then for Fresh Start 0/1/2
12 starter queries (cost, `checkStarterValidForChallenge`, `getStarterData` through the real `applyChallenges`) and a party through the real
`SelectStarterPhase.initBattle` (id, form, nature, ability, passive, luck, tera, HP, stats, IVs, moves, and the RNG state after). The comparator
`tests/challenge_starters_diff_test.c` replays the same inputs through game-core.

    cd game-core && make -s -j8 BUILD=/tmp/gcb /tmp/gcb/libgc.a
    BUILD=/tmp/gcb tools/challengestartersdiff.sh <upstream> 400 <seed>

| seed | cases (Fresh Start on) | queries | party members | checks | TOTAL mismatches |
|---|---|---|---|---|---|
| 777 | 400 (342) | 4800 | 1418 | 113304 | 0 |
| 9001 | 400 (342) | 4800 | 1404 | 112912 | 0 |
| 4242 | 400 (342) | 4800 | 1407 | 112996 | 0 |
| 31337 | 400 (342) | 4800 | 1369 | 111932 | 0 |

`tools/challengestartersplant.sh <trace>` replays a trace through copies of game-core with one line changed each (21 plants: cost, each
select-view mask, nature mask, IV cap, form reset, ability wrap, passive, move level bound, form moves, level sort, fill duplicates, luck, IV cap,
tera type, the hard-valid rule, the default tera). On the seed 777 trace every one exits 1 except `default-tera-form`, whose case (a form
with a different first type and no tera type) is not in that trace; on the seed 4242 trace it exits 1 too (`TOTAL mismatches=1`).

## Host test (what has no upstream function to replay)

`tests/challenge_host_test.c`, 184 checks (`make -C game-core challenge-host`): admission (Classic run refuses values; above-maximum, unplayed
challenges, Lower* ids refused; flags synced to run-core; refused after the starters), Fresh Start's nature filter and starter rules through
`gc_run_set_starters`, the ribbon table (Moveset Randomizer none; Flip/Inverse keep only their own; Passives on all; Nuzlocke needs all three;
Single Generation/Type bits; Limited Support), a Challenge win counted as a Classic one with the ribbons, a win with an unplayed challenge
refused and unsavable, the `challenges` save section round trip and its refusals (value too high, unplayed challenge, section missing, Classic
save has none). `tools/challengehostplant.sh`: 9 plants, all exit 1.

## Gaps (stated, not hidden)

* The ribbon table follows upstream's `awardRibbons` as read, **not** replayed against upstream; the host test pins that reading.
* (Done since: the `ChallengeAchv` achievements of a won challenge run are `gc_up_achv_challenge_win`, `gc/up_achv.h`, compared with upstream over every challenge value combination by `tools/upachvdiff.sh`.)
* `checkStarterValidForChallenge`'s soft step (a species' item-triggered form change to a valid form) is not done; no challenge played so far
  looks at the form. The evolution walk of the soft path is only exercisable with Single Type/Generation (later PRs): `softOnly=0` here.
* Single Generation, Single Type, Inverse, Flip Stat, Passives, Hardcore, Limited Catch/Support and Moveset Randomizer are refused until their PRs.
* Daily-Run/Challenge choices in the app (`game/`) still force Classic: that is PR 1b.
* run-core edit (disclosed, approved by lorenzo per PR): `run-core/src/shop.c` flags the shop UNPORTED for a Challenge run only when it has
  a challenge game-core does not play (`pr_run_has_unported_challenges`), otherwise as for Classic.

# Challenge Mode, part 2: Inverse Battle, Flip Stat, Passives

What this change makes playable: the three battle-rule challenges, alone or with Fresh Start. They are rows of the challenge screen (the app
lists what `gc_challenge_played_mask` plays). Hardcore, Limited Catch/Support, Single Type/Generation and Moveset Randomizer stay refused.

## What upstream does (8555c08, read and replayed)

* **Inverse Battle** is `applyChallenges(TYPE_EFFECTIVENESS)` inside `getTypeDamageMultiplier`: below 1 becomes 2, above 1 becomes 0.5, UNKNOWN
  stays 1. Every caller of that function sees it: `getAttackTypeEffectiveness` (and through it damage, the AI's matchups, hazards), Freeze-Dry,
  Nihil Light, Conversion 2's resistance pick, Strong Winds' check, and rival-team-gen's weakness walk. Here they all read
  `pr_type_chart_multiplier` (battle-core, ai-core) or `chart_mult` (run-core `rival.c`).
* **Flip Stat** is `applyChallenges(FLIP_STAT)` in `calculateBaseStats`: HP with Speed, Attack with Sp. Def, Defense with Sp. Atk, on the
  species' stats before Shuckle Juice / Old Gateau and, for a fusion, on the fusion's before the average.
* **Passives** is `applyPassiveAccess` in `hasPassive`: with the challenge on, the Classic final boss / Endless boss rule no longer removes the
  enemy's passive; value 1 gives a trainer's Pokemon its passive (the final boss is a boss, which has one anyway); value 2 gives every Pokemon one.
  A Challenge Mode game's final boss is wave 200 like Classic's: before this change battle-core only applied that rule to `GAME_MODES_CLASSIC`.
* The app's summary showed the passive from the unlock flag; it now shows it when the Pokemon has one (`hasPassive()`, as upstream's summary).

## Differential

The Fresh Start producer and comparator (part 1) were extended, so the same command checks all four challenges: each case also draws Inverse
(0/1), Flip (0/1) and Passives (0/1/2) and records `getTypeDamageMultiplier` over the whole chart (-1..18 squared, once per Inverse value),
each party member's `getAttackTypeEffectiveness` against the 18 types, its stats (flipped by the real `calculateStats`), its `hasPassive()`,
member 0 fused with member 1 and recalculated, and an enemy's `hasPassive()` for wild/trainer, boss/not, passive/not on waves 5, 25, 200, 250.

    cd game-core && make -s -j8 BUILD=/tmp/gcb /tmp/gcb/libgc.a
    BUILD=/tmp/gcb tools/challengestartersdiff.sh <upstream> 400 <seed>

| seed | Inverse / Flip / Passives cases | chart values | effectiveness | flipped fusions | enemy passives | checks | TOTAL mismatches |
|---|---|---|---|---|---|---|---|
| 777 | 141 / 129 / 259 | 800 | 25416 | 344 | 12800 | 155628 | 0 |
| 9001 | 139 / 137 / 264 | 800 | 25218 | 338 | 12800 | 155075 | 0 |
| 4242 | 137 / 122 / 267 | 800 | 24912 | 335 | 12800 | 154258 | 0 |
| 31337 | 139 / 124 / 269 | 800 | 25848 | 331 | 12800 | 156678 | 0 |

`tools/challengebattleplant.sh <trace>` replays a trace through copies of game-core and battle-core (and run-core, ai-core, reward-core: they
build battle-core from their own `../battle-core`), each with one line changed: see the PR for the run.

## Gaps

* The rival weakness walk under Inverse (`run-core/src/rival.c`) is ported by reading, not replayed: the producer has no rival team.
* Inverse inside a whole turn (damage numbers, messages) is not replayed; the chart, `getAttackTypeEffectiveness` without a source, and the
  places that read the chart are. With a source the immunity-ignoring abilities and tags run on the reversed chart value as upstream's do
  (they only look at 0, which Inverse never gives).
* run-core edits (disclosed, approved by lorenzo per PR): `rival.c` (Inverse in the weakness walk), `include/pr/run.h` (the three challenge bits
  and `challenge_passives`; `PR_CHALLENGE_RULES_PORTED` includes them).

# Fix: the rewards read the run's challenges

Before this fix game-core's reward context (`gc_reward.c` `ctx_base`) left `challenges` at 0, so reward-core never saw a Challenge Mode game's
challenges:

* Fresh Start: the Eviolite and the Mini Black Hole stayed in the pool when unlocked (upstream: `!gameMode.isFreshStartChallenge()`).
* Flip Stat: a Mint or a vitamin recalculated the stats with a `pr_battle` of zeros, unflipped, and wrote them back to the Pokemon (they stayed
  wrong until the next recalculation). reward-core refused Flip Stat outright, but the refusal never fired because the bit never arrived.

Now `ctx_base` sets `challenges` from the run (Challenge Mode only), and reward-core's Mint and vitamin recalculate with Flip Stat
(`pr_reward_stats_battle`, `src/pools.c`) instead of refusing it. Hardcore's revive rules in reward-core (part 3) read the same field.

The challenge-starters producer and comparator now also check, per case: the Eviolite's and the Mini Black Hole's PLAYER pool weights with both
unlocked (upstream's weight functions, the port's `pr_reward_regenerate_thresholds` through `gc_reward_ctx`), then a Mint and a vitamin on the
first member through `gc_port_apply_reward` (applied or not, hp, the six stats).

| seed | Fresh Start cases / open pools | Flip cases with both applied | reward weights | reward applications | checks | TOTAL mismatches |
|---|---|---|---|---|---|---|
| 777 | 342 / 50 | 123 | 400 | 800 | 162428 | 0 |
| 9001 | 342 / 52 | 134 | 400 | 800 | 161875 | 0 |
| 4242 | 342 / 53 | 118 | 400 | 800 | 161058 | 0 |
| 31337 | 342 / 51 | 118 | 400 | 800 | 163478 | 0 |

Plants (`tools/challengebattleplant.sh`): `rewards-without-challenges` (the old `ctx_base`), `rewards-stats-without-flip`,
`rewards-fresh-pools-ignored`. reward-core's `minttest`/`vitamintest` self-tests: the Flip Stat refusal check became a check that the Mint and the
vitamin apply with flipped stats.

# Challenge Mode, part 3: Limited Catch, Limited Support, Hardcore

The three are now in `gc_challenge_played_mask`: the challenge screen lists them (upstream's order: after Flip Stat, before Passives), a run takes
them, and a save that holds them loads. Single Generation, Single Type and Moveset Randomizer are still refused.

## What upstream does (8555c08, read and replayed)

* **Limited Support** (value 1 no heal, 2 no shop, 3 both). `applyShop` keeps the shop only with value 1 (`gameMode.getShopStatus()`),
  `applyPartyHeal` keeps the end-of-biome heal only with value 2. Without the heal, `SelectBiomePhase.setNextBiomeAndEnd` queues a
  `SelectModifierPhase` with the current wave's fixed battle's `customModifierRewardSettings` where the `PartyHealPhase` was. No Classic fixed
  battle at a wave X0 (only the Champion's, 190) sets any, so it is a plain reward screen; the X0 wave has no shop (`getPlayerShopModifierTypeOptionsForWave`
  is empty there). `unshiftNew` keeps the order of its calls: the screen, then `SwitchBiomePhase`.
* **Hardcore**. `SHOP_ITEM`: no item of the "revive" group (Revive, Max Revive, Sacred Ash) in the shop. `WAVE_REWARD`: none in the rewards
  (reward-core, already). `PREVENT_REVIVE`: `PartyHealPhase` skips a fainted Pokemon entirely (no hp, status or PP; `playerTerasUsed` still resets),
  a revive's select filter always says no effect (reward-core, already). `POKEMON_FUSION`: no fainted fusion (game-core, already). `POKEMON_MOVE`:
  Revival Blessing is not valid. It is read in three places: `PokemonMove.isUsable` for the player's Pokemon (text `battle:moveCannotUseChallenge`),
  `CallMoveAttrWithBanlist.isMoveAllowed` for any user (Metronome, Copycat, Mirror Move, Assist, Sleep Talk), and `MovePhase.checkValidity`. The last one
  starts its holder at `false`, which Hardcore leaves alone (`if (isValid.value)`), so it never cancels a move: not ported, as it does nothing.
  The party screen's `updateOptionsHardcore` for a fainted member.
* **Limited Catch** (`applyPokemonAddToParty`): a catch joins the party only when the Pokemon's `metWave` (the wave it was made in, always the
  current one here) is a biome's first (`% 10 === 1`), or the battle is Teleporting Hijinks' and its selected option is not `options[2]`.
  Otherwise `AttemptCapturePhase` says `battle:pokemonCaughtButChallenge`, `setPokemonCaught` still runs, and the Pokemon is removed with no
  party prompt. An encounter's `catchPokemon(.., isObtain)` always adds an obtain (the Salesman's).

## Where it is ported

| rule | file |
|---|---|
| shop status, shop items, party heal status, prevent revive | `run-core/src/shop.c` (disclosed run-core edit, with `include/pr/run.h`: the three bits, `challenge_limited_support`) |
| the value on the run, the played mask, `gc_challenge_add_to_party_ok` | `game-core/src/gc_challenge.c` |
| the no-heal reward screen, the heal that skips the fainted | `game-core/src/gc_phases.c` (`set_next_biome`, `party_heal`) |
| the catch that does not join, the Safari Zone's text | `game-core/src/gc_catch.c`; the battle's text from `bt->catch_not_added`, set at the ball command (`gc_battle.c`) |
| Teleporting Hijinks' exception | `gc_teleport.c` sets `me_teleport_catch` for the first two options; `gc_new_battle` clears it |
| Revival Blessing | `battle-core`: `pr_challenge_move_allowed` (`damage.c`), read by `pr_move_usable` (`commands.c`) and `move_allowed` (`called_moves.c`) |
| the fainted member's party options | `game/source/party_screen.c` sets `party_args.hardcore` (party.c already had `updateOptionsHardcore`) |
| the challenge screen's description scroll (`updateDescriptionScroll`) | `game/source/challenge_screen.c`, `chm_desc_scroll` in `challenge_model.c` |

## Differential

`tools/challengestartersdiff.sh <upstream> 400 <seed>`: each case now also sets Limited Catch (0/1), Limited Support (0..3) and Hardcore (0/1) in
the real Challenge game mode, and records `getShopStatus()` and `getPlayerShopModifierTypeOptionsForWave` (item and cost) on two waves, the
`PARTY_HEAL` and `PREVENT_REVIVE` answers, Revival Blessing, Tackle and a random move through `applyChallenges(POKEMON_MOVE)`,
`new PokemonMove(move).isUsable(member 0, true)` and Copycat's `isMoveAllowed`, and `applyChallenges(POKEMON_ADD_TO_PARTY)` for three enemies
(met on a biome's first wave or not; no encounter, Teleporting Hijinks or Fight or Flight, each option).

| seed | shop lists / items | heal + revive values | move values | add-to-party values | checks | TOTAL mismatches |
|---|---|---|---|---|---|---|
| 777 | 800 / 7355 | 800 | 3600 | 1200 | 178787 | 0 |
| 9001 | 800 / 7706 | 800 | 3600 | 1200 | 178087 | 0 |
| 4242 | 800 / 7646 | 800 | 3600 | 1200 | 176305 | 0 |
| 31337 | 800 / 7478 | 800 | 3600 | 1200 | 179163 | 0 |

Coverage on seed 777 (the producer's counters, each required above 0): 372 Hardcore shop lists, 406 closed shops, 205 cases with no heal,
207 Revival Blessing refusals, 269 refused party adds, 71 teleport adds away from a first wave.

The reward application differential (`tools/applydiff.sh`) no longer skips its Hardcore cases: on seed 777 (N 4000), 680 of the 2730 replayed
cases are Challenge Mode with Hardcore, 0 mismatches (revives refused, Sacred Ash's no effect, the rest as in Classic).

Plants (`tools/challengebattleplant.sh <trace>`, 26 in all, 0 missed): the 14 of parts 2 and the fix, and `shop-hardcore-keeps-revives`,
`shop-hardcore-keeps-sacred-ash`, `shop-hardcore-outside-challenge`, `support-shop-open`, `support-heal-on-both`, `prevent-revive-off`,
`support-not-synced`, `revival-blessing-allowed`, `usable-skips-challenge`, `copycat-skips-challenge`, `limited-catch-any-wave`,
`limited-catch-no-teleport`.

## Host tests

* `challenge_host_test` `run_rules`: per Limited Support value the statuses, the shop on wave 12, and the queue after the biome's last wave
  (heal or reward screen, then the biome switch; the X0 screen has no shop and leaves the hp alone); with and without Hardcore the shop of wave 199,
  `PartyHealPhase` on a fainted and a hurt member, Revival Blessing for the player's and the enemy's Pokemon, and Copycat.
* `catch_test limited`: a real throw on the first wave (kept), on wave 2 (refused, the text, the dex, no prompt even with a full party), after a
  teleport (kept); an encounter's catch with c = 1 (obtain, kept), 2 (refused, no text) and 3 (refused, the challenge text).
* `mystery_teleport_test`: the flag after options 0 and 1, not after 2, and cleared at the next wave.
* `game/tests/party_item_test` `hardcore_cases`: a fainted member offers only Cancel on the Ether and Apply screens and only Release on a catch's
  release prompt, with Hardcore; the usual options without it, and for the member that is not fainted.
* `game/tests/challenge_screen_test`: the three rows in order, Limited Support's four values and descriptions, the description clip, and the
  scroll's timeline (delay, halfway, hold, back, restart on a new description).
* Host plants (`tools/challengehostplant.sh`, now also on `catch_test` and `mystery_teleport_test`): 23, 0 missed. By hand on the app (not in a
  script): `party_screen.c` without the flag on the item screen or on the release prompt, and the challenge screen without the scroll, each made its
  test fail.

## Gaps

* The battle's switch screen and Check Team keep their usual options for a fainted member under Hardcore. Upstream offers Release alone there, and
  game-core has no release outside a catch's full-party prompt (Check Team hides Release in this port already).
* The detuned faint cry under Hardcore (`faintCry`, audio) is not ported.
* `PartyHealPhase` and the no-heal reward screen are host-tested on game-core's phases, not replayed against upstream's phases.
* The game speed's effect on the description scroll is assumed to be the same as upstream's tween (the screen's update gets the scaled time).
* With all ten challenges (part 4) the challenge window would be 12 rows and no longer fit above the description strip: part 4 needs a
  scrolling list (upstream shows 9 rows and scrolls).
* Nothing here was run on a 3DS or in Azahar.
* run-core edits (disclosed, approved by lorenzo per PR): `include/pr/run.h`, `src/shop.c`.

# Challenge Mode, part 4a: Single Type, and the in-battle rule it shares with Single Generation

Mono Type (`SINGLE_TYPE`) is now in `gc_challenge_played_mask`: the challenge screen lists it first (Single Generation, before it upstream,
is still refused), a run takes it, and a save that holds it loads. Single Generation's in-battle rule is ported with it (one function
answers both), but Single Generation itself stays refused until its fixed battles are ported (part 4b).

## What upstream does (8555c08, read and replayed)

* **STARTER_CHOICE** (`checkSpeciesValidForChallenge`): the form's types (or generation) must match. With `soft`, a starter also passes when an
  evolution of it does (an evolution whose `preFormKey` is set and is not the starter's form key is not followed; an empty key `""` is falsy and
  is followed), or when one of the species' form changes whose trigger has an `item` leads to a form that does. The party select allows such a
  "soft" starter next to a valid one (`starterSelectUiHandler:invalidParty` otherwise).
* **STARTER_SELECT_MODIFY**: Single Type drops Ralts' female bit under Fighting (Gallade), Snorunt's male bit under Ghost (Froslass), Burmy's
  female bit under Flying (Mothim) and its male bit under Grass, Ground and Steel (Wormadam); Single Generation 4 drops Ralts' female and Snorunt's
  male bits. `applyChallenges` runs `ret ||= c.applyX(..)`, so once one challenge answers true the later ones are not called: Fresh Start,
  Single Generation and Single Type all answer true, so only the first that is on (allChallenges order) applies.
* **POKEMON_IN_BATTLE** (`isAllowedInChallenge`): only the player's Pokemon are judged. Single Type: `isOfType(value - 1, {includeTeraType:
  false, bypassSummonData: true, ignoreThirdType: true})`, or Castform under Normal (`TYPE_OVERRIDES`). Single Generation: the species' and the
  fusion species' generation. `isAllowedInBattle` is that and not fainted, and `isActive` is built on it, so every "is this Pokemon active" check
  of the battle reads the challenge.
* **TurnInitPhase**: a player Pokemon on the field that is not allowed gets `challenges:illegalEvolution`; with none allowed the phase queue is
  cleared and `GameOverPhase` runs (the clear drops that message); with as many allowed as battlers (or, in a double, the first allowed one not on
  the field) it is switched out through the party screen; otherwise it just leaves the field; a double with one allowed Pokemon toggles to a
  single position.
* The party screens refuse a member the challenge does not allow with `partyUiHandler:cantBeUsed` (`FilterChallengeLegal`), the rewards' pool
  weights and the win's ribbons skip such members, and the Mystery Encounters' party helpers read `isAllowedInChallenge` / `isAllowedInBattle`.

## Where it is ported

| rule | file |
|---|---|
| `isAllowedInChallenge`, `isAllowedInBattle` | `battle-core/src/damage.c` (`pr_challenge_allowed`, `pr_allowed_in_battle`), the values on `pr_battle` (`challenge_generation`, `challenge_type`) |
| every `isActive` site (the `hp > 0 && on_field && !switch_out_status` pattern) | `battle-core` `ab_attrs.c`, `arena_tags.c`, `battler_tags.c`, `called_moves.c`, `closures_*.c`, `commands.c`, `engine.c`, `item_transfer.c`, `modifiers.c`, `move_effects.c`, `phases.c`, `pokemon.c`, `switching.c` |
| TurnInitPhase's switch | `battle-core/src/engine.c` `pr_run_turn_init_challenge`, called by game-core's `RP_TURN_INIT` (`gc_battle_turn_init_challenge`) |
| the values on every battle | `gc_challenge_to_battle` (`gc_challenge.c`), used by `gc_battle.c`, `gc_encounter.c`, `gc_phases.c` |
| STARTER_CHOICE soft step, STARTER_SELECT_MODIFY | `gc_challenge.c` (`species_valid_soft` over battle-core's `pr_item_form_rules`, `gc_challenge_starter_view`) |
| party screens' refusal | `gc_battle.c` (command switch), `gc_phases.c` (`RP_SWITCH`), `game/source/party_screen.c` (the app's switch modes) |
| rewards, ribbons, Mystery Encounter helpers | `gc_reward.c` (`allowed_in_challenge`), `gc_classic.c`, `gc_mon.c` (`gc_mon_allowed` now takes the run), `gc_mystery.c` |
| the challenge screen's Mono Type row | `game/source/challenge_screen.c`: the type icon (`types` atlas frame, `unknown` at 0) and `singleType.desc` / `descDefault` |

reward-core edit (disclosed): `reward_apply.c` no longer refuses a DNA Splicers fusion when either member is not allowed by the challenge.
Upstream's `FusePokemonModifierType` filter checks only `isFusion` and Hardcore's `POKEMON_FUSION`; that refusal was this port's own.

## Differential

`tools/challengestartersdiff.sh <upstream> 400 <seed>` now also sets Single Generation (about 1 case in 4) and Single Type (3 in 4), and records
`isAllowedInChallenge` for every starter and for 10 probes per case (member 0 made another species and form, from the form-change list or any
species, fused from the 7th probe on). The starter view now covers Single Type's and Single Generation's genders and the `ret ||=` precedence.

| seed | mono cases | allowed values | checks | TOTAL mismatches |
|---|---|---|---|---|
| 777 | 334 | 5486 | 209288 | 0 |
| 9001 | 334 | 5404 | 205686 | 0 |
| 4242 | 351 | 5403 | 205501 | 0 |
| 31337 | 339 | 5409 | 205581 | 0 |

The producer requires each coverage counter above 0: allowed, barred, fused and soft-form probes, and gender-dropped views. The cases without
Fresh Start cycle through Single Generation 4 and Single Type Fighting, Ghost, Flying and Grass and query Ralts, Snorunt and Burmy with both
genders caught (`J` lines: 174 views, about 60 with a gender dropped, on each seed); one case in ten starts its party with Calyrex, whose level
moves are not in level order (Fresh Start's moveset sort, which the new random stream had stopped reaching). Seed 31337 found the soft step not
following a `preFormKey` of `""` that no form has (Hisuian Basculin to Basculegion, Dunsparce to Dudunsparce); fixed.

Plants:
* `tools/challengestartersplant.sh <trace>`: 30, adding `choice-ignores-type`, `choice-ignores-gen`, `soft-no-item-forms`,
  `soft-empty-prekey-not-followed`, `soft-no-form-prekey-not-followed`, `view-fresh-then-type`, `view-type-burmy`, `view-type-ralts`,
  `view-gen-ralts`. On the seed 777 trace 28 exit 1; `soft-no-form-prekey-not-followed` is caught on the 31337 trace (the only one with that
  case), and `default-tera-form` is missed as before (see part 1). On 31337, 28 exit 1 (`soft-empty-prekey-not-followed`, caught on 777, and
  `default-tera-form` are missed).
* `tools/challengebattleplant.sh <trace>`: 31, adding `allowed-type-off`, `allowed-gen-off`, `allowed-fusion-gen-off`, `allowed-first-type-only`,
  `allowed-no-castform`. On the seed 777 trace: 31, 0 missed.

## Host tests

* `challenge_host_test` `single_type`: the admission (Single Type taken, its value on `run->bt`; Single Generation still refused); the party rule
  under Flying (Pidgey valid, Charmander only soft through Charizard, Bulbasaur not at all, Charmander alone `invalidParty`) and under Dragon (Mega
  Charizard X, an item form); `pr_challenge_allowed` for the foe (never judged), a Water tera (ignored), sunny Castform under Normal, a fainted
  member (`pr_allowed_in_battle` false). Then a real wave-1 battle of a Fire run (Charmander, Cyndaquil, Torchic): the lead and Torchic become
  Water, the next turn says `challenges:illegalEvolution`, the lead leaves, the switch screen offers Cyndaquil only and refuses the lead and Torchic
  with `partyUiHandler:cantBeUsed`, Cyndaquil comes in and the next turn has no message; the command screen's switch refuses the lead too. With
  every member Water: game over, and no message (upstream's `clearPhaseQueue` drops it). A win with one Water member: no ribbon for it.
* `game/tests/challenge_screen_test`: Mono Type is the first row, its value is the type icon (`unknown` at 0, Normal at 1, Fairy at 18, no
  further), its description `descDefault` at 0 and `desc` with the type's name after. `challenge_model_test` no longer assumes Fresh Start is the
  first row.
* Host plants (`tools/challengehostplant.sh`, which now copies battle-core for a `battle-core/` plant): 38, 0 missed, adding
  `single-type-unplayed`, `type-not-on-the-battle`, `party-soft-alone-ok`, `soft-no-item-forms`, `allowed-counts-tera`, `allowed-judges-the-foe`,
  `allowed-no-castform`, `allowed-fainted`, `turn-init-no-check`, `turn-init-leaves-only`, `turn-init-not-in-game-core`, `switch-refusal-no-energy`,
  `switch-takes-the-barred`, `ribbons-for-the-barred`, `switch-screen-offers-the-barred`.

Old plant and proof scripts whose anchors the new signatures changed (`gc_mon_allowed(run, m)`, `gc_dance_has_move(run, m)`, `is_active(bt, p)`
and the like) were updated: `avarice`, `berries`, `breeder`, `chest`, `dance`, `fiery`, `fof`, `snorlax`, `training` plants and battle-core's
`check-{arena,attention,commander,final-boss-faint,stance,weather,xerneas-active}-proof.py`. Every anchor was checked to match the new source;
only `check-final-boss-faint-proof.py` (the one in CI) was run, the others need traces from upstream. Six plants that already matched nothing
before this change (`berries win-callback-dropped`, five in `fofplant.sh`) were left as they were.

## Gaps

* **TurnInitPhase's timing.** In the pinned upstream (a headless GameManager run, Splash against Splash), `TurnInitPhase` queues the message,
  opens the party screen and goes on: no CommandPhase is pushed for the empty slot, so the foe's move runs, and the switch-in (a deferred
  `SwitchSummonPhase`) came only at the next turn's start, after another foe-only turn. How much of that is the test harness's timing of the pick
  I don't know. This port asks for the pick first, brings the Pokemon in, then starts the turn again: the newcomer gets a command and the foe gets
  no free turn.
* The double-battle branches (leave the field only; ToggleDoublePositionPhase with one allowed Pokemon) are ported but not tested: no wave-1
  double was found to host them.
* The description does not colour the type's name (upstream: the type's colour and shadow). The `unknown` frame at value 0 is taken from upstream's
  `setFrame`; it was not looked at on a 3DS.
* The message names the Pokemon by its current name; upstream uses `p.name`, which a direct species change does not update (the probe printed
  "Charmander" for the Squirtle-ified lead). Through a real evolution both say the new name, I believe, but did not check.
* The rewards' Attack Type Booster weights that skip members the challenge bars are not in the differential (the trace's reward weights pass,
  but no case isolates them).
* The Mystery Encounters' party filters (Shady Vitamin Dealer, the offer screens, the damage helper) read the new rule, but none is host-tested
  under Single Type, and their refusal texts stay the generic ones.
* Not every one of the ~250 `hp > 0` sites in battle-core was audited by hand: the `hp > 0 && on_field && !switch_out_status` pattern
  (upstream's `isActive(true)`) was converted everywhere; sites upstream writes as `isFainted()` / `hp > 0` (Counter, Revival Blessing, ability
  `canApply` with bypassFaint, the enemy-only and custom JoJo sites) were left alone on purpose.
* run-core still holds an unused `pr_run_challenge_capture_allowed` that has no upstream counterpart (from before part 3).
* With Single Generation (part 4b) the window is 11 rows and no longer fits: part 4b makes the rows 15 px and adds the scrolling.
* Nothing here was run on a 3DS or in Azahar. No run-core edit in this part; one reward-core edit (above).

# Challenge Mode, part 4b: Single Generation

Single Generation (`SINGLE_GENERATION`) is now in `gc_challenge_played_mask`: the challenge screen lists it first, a run takes it, and a save
that holds it loads. Its starter rules, its genders and its in-battle rule came before (parts 1 to 4a); this part ports its fixed battles.

## What upstream does (8555c08, read and replayed)

* **FIXED_BATTLES** (`SingleGenerationChallenge.applyFixedBattle`): the evil team's waves (35, 62, 64, 66, 112, 114, 115, 164, 165) take the
  generation's grunts, admins and bosses, every one through `getRandomTrainerFunc(list, true)`: seedOffset 0 (so a group's member is a plain
  `randSeedItem`, and an admin can repeat across the three fights), a random gender for all of them (bosses too, unlike Classic), and a grunt
  with a double variant rolls it. All under `setSeedOffsetWave(EVIL_GRUNT_1)` (wave 35 sets none: the same value). The Elite Four (182..188) and
  the Champion (190) are `new Trainer(list[value - 1], DEFAULT)`; their lists hold `randSeedItem([a, b])` calls that the array literal evaluates
  on the scene's RNG every time the hook runs, whatever the generation (182: two, 186: one, 190: six). Bosses keep Classic's reward tiers.
* The hook only takes over waves `classicFixedBattles` already has, so it never makes a wave fixed. `isFixedBattle(wave)` checks
  `Object.hasOwn(battleConfig, wave)` first and so never runs the hook at those waves; `getFixedBattle(wave)` always does. It is called by
  newBattle (after `resetSeed`, before the trainer), by `VictoryPhase` when it pushes the `SelectModifierPhase` (a wave not ending in 0), and by
  `SelectBiomePhase` when the party heal is off (Limited Support). So a Single Generation run draws at the newBattle and the victory of 182 and
  186, at the newBattle of 190, and at 190's biome select without the heal.

## Where it is ported

| rule | file |
|---|---|
| the evil team's lists and choice, the boss gender | `run-core/src/newbattle.c` (`sg_evil`, `sg_choice`, in `pr_run_new_battle`) |
| the Elite Four / Champion lists and their draws at newBattle | `run-core/src/newbattle.c` (`sg_e4`, `pr_run_single_gen_e4_trainer`) |
| no longer flagged as unported | `run-core/src/wave.c` (`pr_run_is_fixed_battle`) |
| the boss's gender roll (115, 165) | `game-core/src/gc_encounter.c` (the hash that stands in for `Math.random` now covers the bosses) |
| VictoryPhase's and SelectBiomePhase's `getFixedBattle` draws | `game-core/src/gc_phases.c` (`victory`, `set_next_biome`), through reward-core's `pr_reward_fixed_battle_settings` |
| the challenge screen's row | `game/source/challenge_screen.c`: `settings:off` / `starterSelectUiHandler:gen<v>`, `singleGeneration.desc` with `gen` |
| the scrolling list | `game/source/challenge_model.c` (`chm_move`, `scroll`, `CHM_VISIBLE` 9 = `MAX_ROWS_TO_DISPLAY`) |

run-core edits (disclosed): `newbattle.c`, `wave.c`, `include/pr/run.h`.

**Bug found and fixed on the way (every challenge, not only this one):** the scratch battle that computes a constructor's stats
(`gc_movegen.c` `ctx_init`) had the game mode but not the challenge flags. In Challenge Mode battle-core then noted the flags as unknown, the
moveset generator refused, and every trainer's Pokemon in a Challenge run got the stand-in moveset instead of upstream's. It now takes
`gc_challenge_to_battle`. The challenge differentials before this one never compared a Challenge run's trainer movesets, which is how it got
through. **Not fixed (a gap):** a Challenge run's wild Pokemon stay on the stand-in moveset: no differential validates them and
`wild_movesets_host_test` case 13 pins that refusal, so `generate_moveset` now refuses them explicitly. `gc_moveset.c` and `gc_fungames.c` have
the same missing flags and were left alone for the same reason.

## Differential

`tools/evildiff.sh` (the evil teams, waves 5, 35, 62, 64, 66, 112, 114, 115, 164, 165) and the same with `DIFF_MODE=gym` (gym leaders and the
Elite Four / Champion at 182..190) now take `DIFF_SINGLE_GEN=1`: two cases in three are a Challenge Mode game, with a random Single Generation
value 1..9 (one in ten with 0); half of the Generation-3 candidates at the admin waves are forced to 3 so that both members of the Hoenn pairs
appear. A `G` line says the mode and value, an `S` line is one draw of the scene's RNG after `isFixedBattle`, `getFixedBattle` and the trainer, which
`pr_run_new_battle` must leave in the same state (this is what compares the Elite Four / Champion lists' `randSeedItem` draws). The comparator
`tests/gym_e4_diff_test.c` compares the trainer, its variant, double or single, the levels and every member's constructor state, ability,
gender, form, boss segments, friendship, Tera type and moves.

`BUILD=/tmp/gcb tools/evildiff.sh <upstream> 600 <seed>` (plain, then `DIFF_SINGLE_GEN=1`, then `DIFF_MODE=gym DIFF_SINGLE_GEN=1`):

| seed | evil Classic | evil Single Gen (Challenge cases / draws) | gym Single Gen (Challenge cases / draws) |
|---|---|---|---|
| 777 | 0 | 0 (394 / 600) | 0 (408 / 302) |
| 9001 | 0 | 0 (393 / 600) | 0 (402 / 318) |
| 4242 | 0 | 0 (394 / 600) | 0 (385 / 320) |
| 31337 | 0 | 0 (407 / 600) | 0 (418 / 321) |

Numbers are TOTAL mismatches; all 12 runs: 0 mismatches, 600 cases each. The gen/wave pairs reached in one seed: 78 of 90 (evil) and 42 of 45 (E4).

## Plants

`tools/evilplant.sh <evil + gym Single Gen trace>` (`EVIL_PLANT_FROM=sg-off`): 15 plants caught (wrong generation, wrong list, group and entry choice, no
gender roll, per-wave seed, no constructor, E4 ignored / wrong member / wrong pick / draws only for the chosen / draws on a copy of the RNG, boss
without the roll, moveset flags not passed). `tools/challengehostplant.sh`: 47 plants, 0 not caught, 9 of them new (the played mask, the
victory draws: none, every time, before the last, stale RNG, not written back, on a wave ending in 0; the biome draws; the boss roll). Two plants
were found uncaught on the first run and fixed: the Hoenn pair choice (the producer rarely reached it) and the boss roll (the host test pinned the
roll to the value the plant left). One more, the grunt-only test of the double roll, is equivalent (no admin or boss config has a double variant,
measured on `pr_trainers`) and is documented in `evilplant.sh`.

## Host test

`tests/challenge_host_test.c` `single_gen()`: the admission; every generation's evil team and Elite Four / Champion trainers through
`gc_new_battle`; the boss gender roll (Classic: never female); Classic and value 0 unchanged; newBattle's draws (190: 6, 182: 2, 184: 0); the
VictoryPhase draws (182: 2, 186: 1, 184: 0, none at 190 or before the last Pokemon is down, once for a double KO); the SelectBiomePhase draws
(190 without the heal: 6, with it: 0). `game/tests/challenge_screen_test.c` and `challenge_model_test.c`: the Single Generation row and texts, 15 px rows with
nine challenges, and the scroll over an 11-row list.

## CI replica

63 of 63 steps pass locally (`ci-local.sh`, the workflow's test job), including `game-core` tests and `wild_movesets_host_test`.

## Gaps

* **Rewards of fixed battles.** game-core never applies a fixed battle's `customModifierRewardSettings` (the rivals' and the evil bosses' guaranteed
  tiers), in any mode. The Single Generation hook's draws are made (through reward-core's `pr_reward_fixed_battle_settings`) but the settings it returns are
  not used. reward-core has the rows; wiring them into the reward screen is its own change.
* Wild Pokemon of a Challenge run keep the stand-in moveset (above).
* The draws at VictoryPhase and SelectBiomePhase are checked against my reading of upstream (`victory-phase.ts`, `select-biome-phase.ts`), not
  replayed: the producer's `S` line covers newBattle only.
* The scroll is a model test only: with nine challenges played today no list is long enough to scroll on screen, and the 15 px rows were not looked at on a 3DS.
* Nothing here was run on a 3DS or in Azahar.

---

# Challenge Mode, part 4c-1: Moveset Randomizer, the learnsets and the starters

Part 4c is two changes. This one ports what the randomizer does to level-up learnsets, the starters, the wave 200 Eternatus and the Memory Mushroom's egg
moves. **The challenge is still not admitted** (`gc_run_set_challenges` refuses it, no challenge-screen row, saves with it are refused): its TM shuffles,
move-generation pool, move evolutions and Mystery Encounter movesets are 4c-2, which turns it on. The tests set the value on the run directly.

## What upstream does (8555c08, read and replayed)

`MovesetRandomizerChallenge` (`src/data/challenge.ts`), value 1 or 2 (they differ only in the evolutions, 4c-2):

* `applyLevelUpMoveset` (LEVEL_UP_MOVESET, called by `PokemonSpecies.getLevelMoves` before its sort by level): every `[level, move]` row, evolution (level 0)
  and relearn (-1) rows included, becomes `[level, randSeedItem(validMoveIds)]` rolled on the **run seed** at offset `2000 * getRootSpeciesId(true) + move`
  (plus the row's level for Smeargle). `validMoveIds` = `getEnumValues(MoveId)` minus NONE, SPLASH, HOLD_HANDS, STRUGGLE and every `isUnimplemented` move.
  Hidden (empty list) in the starter select and unchanged in the Pokedex: neither reads a learnset in this port (`getStarterMoves` reads the registry
  directly, upstream too).
* `applyStarterModify` (STARTER_MODIFY): the first three level 1-5 moves of the Pokemon's own randomized `getLevelMoves({startingLevel: 1, LEVEL_UP})`,
  and when none attacks a STAB move of `species.type1` (a table of 18 moves, Tackle for the rest) appended. `applyChallenges` ends at the first challenge
  that answers true and Fresh Start (listed first) always does: **with Fresh Start on, only Fresh Start's rules run.**
* `Pokemon.tryPopulateMoveset` validates the handed starter moveset with `validateStarterMoveset` against `species.getLevelMoves()`, so with the
  randomizer the real level 1-5 moves are invalid (the starter keeps no moves) unless they happen to be in the randomized list or are unlocked egg moves.
  This only shows with Fresh Start on (its moveset starts from what the starter has); found by the differential.
* `applyMovesetModify` (MOVESET_MODIFY): the wave 200 enemy Eternatus knows four Metronomes.
* `applyEggMoveRelearnAvailability`: false, as Fresh Start's. (game-core had `true` there for both: that gap is closed for Fresh Start too.)
* `applyStarterSelectModify`: `eggMoves = 0` in the view (Fresh Start's does it first; Fresh Start-less runs: unchanged here, the view is the
  starter select's and the randomizer has no row in it yet).

## Where it is ported

| upstream | game-core |
|---|---|
| `PokemonSpecies.getLevelMoves` + LEVEL_UP_MOVESET | `gc_species_level_moves` (gc_learnset.c), which every reader of a learnset calls: `gc_level_moves` (level-ups, evolutions, relearn, prevolutions), reward-core's rows (`fill_learnsets`), `gc_movegen`'s level pool, Fresh Start's valid moves, the stand-in enemy moveset |
| the run seed | `gc_moveset_randomizer_set(value, seed)`, called by `gc_challenge_sync`, cleared by `gc_run_new` and a save's load (a `gc_mon` carries no run, so the learnset readers use this one file-level context: one run at a time) |
| validMoveIds | `gc_moveset_randomizer_moves` (from `pr_moves`, the `unimplemented` flag) |
| STARTER_MODIFY | `randomizer_modify_starter` and `validate_starter_moveset` (gc_challenge.c) |
| EGG_MOVE_RELEARN_AVAILABILITY | `fill_learnsets` (gc_reward.c) |
| MOVESET_MODIFY for Eternatus | run-core `pokemongen.c` (**wrong, corrected in part 4f**: run-core's record has the Metronomes but the moveset a battle uses is game-core's, which did not) |

**Disclosed edits outside game-core (lorenzo's lanes):** run-core `include/pr/run.h` (one field, `challenge_moveset_randomizer`) and `src/pokemongen.c`
(three lines: four Metronomes for a wave 200 Eternatus when the randomizer is on).

## Differential

`tools/msrdiff.sh <upstream> 400 <seed>` runs the real `Species.getLevelMoves`, `Pokemon.getLevelMoves` (four situations per member at a random level) and
`SelectStarterPhase.initBattle` in a Challenge Mode game mode on random 24-character run seeds (values 0, 1, 2, Fresh Start 0..2, handed movesets that are
real, randomized-valid or egg moves), and `tests/moveset_randomizer_diff_test.c` replays it. It compares validMoveIds, 12 species and forms' whole learnsets per
case (Smeargle and form species included), every party member (id, species, form, level, hp, stats, IVs, the four moves), the Phaser RNG before/after, and
each member's four lists (level, move and source of every row).

| seed | cases | lists | rows | members | STAB fallbacks | TOTAL |
|---|---|---|---|---|---|---|
| 777 | 400 | ~10.3k | ~131k | ~1.4k | 25 | 0 |
| 11 | 400 | 10620 | 134370 | 1455 | 30 | 0 |
| 2024 | 400 | 10560 | 132777 | 1440 | 19 | 0 |
| 90210 | 400 | 10096 | 128639 | 1324 | 21 | 0 |

## Plants

`tools/msrplant.sh <trace>`: 28 plants, 0 not caught: 21 through the trace (seed root, species factor, no move in the offset, Smeargle's level, evolution/relearn
rows skipped, roll from 1, unimplemented / Hold Hands / Splash in the list, no re-sort, form rows not rolled, four starter moves, no fallback, fallback replaces,
the Grass and Fire fallback, fallback from the second type, randomizer beating Fresh Start, no moveset validation, level-5 bound, egg moves in the validation) and 7
through the host test (value dropped by the sync, a new run keeping it, the run-core field, egg relearn ignoring each challenge, Eternatus on any wave / without the
randomizer). The first producer had no valid handed movesets: the validation plants were found uncaught by thinking about it, then the producer was extended
(and the differential had already caught the missing validation itself, 3 mismatches in 3 of 4 seeds).

## Host test

`tests/challenge_host_test.c` `moveset_randomizer()`: validMoveIds (ascending, none of the four, none unimplemented); off = the species' own learnset; on =
levels kept, valid moves, mostly changed, value 2 = value 1, another seed differs, Smeargle's Sketches differ, a new Classic run clears the value; the
starter's first three moves and STAB fallbacks (Grass, Fire, Water, Electric, Normal, Ghost, Fighting) over 400 seeds; Fresh Start alone when both are on;
the egg relearn flag (randomizer, Fresh Start, neither); the wave 199 / 200 Eternatus with and without the randomizer.

## CI replica

63 of 63 steps pass locally (`ci-local.sh`); `tools/challengehostplant.sh`: 47 plants, 0 not caught; `challenge-starters` differential seeds 777 and 31337: 0.

## Other changes in this PR

* `tests/challenge_starters_diff_test.c` still expected Single Generation to be refused (part 4b admitted it): it failed on main with 93 mismatches on seed 777.
  It now expects the admission like every other challenge; seeds 777 and 31337 (400 cases): 0 mismatches.
* `tools/challengestartersplant.sh`: Fresh Start's learnset reading moved into `gc_species_level_moves`, so its three plants on it (`mon-move-level`,
  `mon-form-moves`, `mon-no-level-sort`) were re-anchored (the last two now plant `gc_learnset.c`); 3 of 3 caught.

## Gaps

* **Not playable yet:** see the top. The challenge row, the admission and the save of a run with it come with 4c-2.
* **Wild and boss enemies' movesets** in a Challenge run are still stand-ins (part 4b's gap: no wild Challenge validation). With the randomizer the stand-in
  takes the last four moves of the randomized learnset, which is not what upstream's `generateMoveset` makes (its pool also loses the egg moves: 4c-2).
  ~~The wave 200 Eternatus is made in run-core and does get the Metronomes.~~ **Wrong, corrected in part 4f**: only run-core's generated record had them; the game's enemy did not.
* The four Metronomes of upstream are one `PokemonMove` object four times (`new Array(4).fill(...)`), so their PP is shared; here each slot has its own PP.
* `PokemonSpecies.getLevelMoves` is also read by trainer species filters (Baker, Nurse...) and the Mystery Encounter requirement
  `CanLearnMoveRequirement`; neither is ported with a level-move test here, so the randomizer does not reach them.
* Nothing here was run on a 3DS or in Azahar.

---

# Challenge Mode, part 4c-2: Moveset Randomizer, the rest of it, and the challenge turned on

4c-1 ported the learnsets, the starters, Eternatus and the egg-move relearn. This change ports what is left of `MovesetRandomizerChallenge` and **admits the
challenge**: `gc_run_set_challenges` takes it (value 1 or 2), the challenge screen has its row (the tenth: the window shows nine, so the list scrolls), a save
with it loads, a win with it gives no ribbons. All ten challenges of `allChallenges` are played now.

## What upstream does (8555c08, read and replayed)

* `applyPlayerTMCompatibility(pokemon, tms)` (PLAYER_TM_COMPATIBILITY) and `applyEnemyTMCompatibility(species, tmList)` (ENEMY_TM_COMPATIBILITY): the Set / the
  list is emptied and refilled with the first `n` (its old size) of `randSeedShuffle(the global TM list)`, rolled on the **run seed** at `500 * speciesId`.
  The global list is `Object.keys(tmPoolTiers)` (ascending). The player's is read by `getCompatibleTms` (the party screens, the TM reward, `TmModifierType`
  filters), the enemy's by `getTrainerMoveset`'s TM pool.
* `applyAIMoveGenerationEggPool` (the pool is cleared after `getEggPoolForSpecies` filled it; returns false) and `applyAIMoveGenerationSupercededMap` (every
  move's list emptied): a trainer's egg and TM pools and `filterSupercededMoves`.
* `applyModifyEvolutions(pokemon, evos)`, **value 2 only**: Tyrogue (unless it knows Low Sweep, Mach Punch or Rapid Spin) gets the condition of the one of
  Hitmonchan / Hitmonlee / Hitmontop that `randSeedItem` picks on the run's wave seed offset by `pokemon.id` removed; any other species' evolution with a
  `MOVE` condition loses it, and an evolution at level 1 (Dipplin's) is at `evoLevelThreshold?.[0] ?? 50` (the copy constructors drop the threshold: 50). Applied to
  the fusion's evolutions as well.
* `applyMysteryEncounterMovesetModify(pokemon)` (ME_MOVESET_MODIFY, from `initBattleWithEnemyConfig`): in the seven encounters it lists (Absolute Avarice,
  Clowning Around, the Mysterious Chest, the Expert Pokemon Breeder, the Strong Stuff, the Winstrate Challenge, Trash to Treasure) the enemy gets the first four of
  `randSeedShuffle(validMoveIds)` rolled on the run seed at the Pokemon's `id`; it is called for every enemy whose config names a `moveSet`.

## Where it is ported

| upstream | game-core |
|---|---|
| the global TM list, the shuffle | `gc_moveset_randomizer_tms(species, count, out)` (gc_learnset.c; one entry cached by species and seed) |
| PLAYER_TM_COMPATIBILITY | `gc_mon_compatible_tms`, `tm_compatible` (`gc_can_learn_move`, `gc_mon_can_learn_tm`, `gc_mon_tm_state`: the party screens), and for the TM reward a callback in reward-core's context (`tm_compat`, `gc_reward.c`) |
| ENEMY_TM_COMPATIBILITY, the egg pool, the superceded map | `trainer_pools`, `egg_pool`, `filter_superceded_extra` (gc_movegen.c) |
| MODIFY_EVOLUTIONS (value 2) | `randomizer_evolution` (gc_mon.c), used by `gc_mon_get_evolution` and the fusion's loop of `gc_mon_get_evolution_target` through `conditions_fulfilled`'s waive mask |
| ME_MOVESET_MODIFY | `gc_me_randomize_moveset` (gc_learnset.c), called by `gc_avarice.c`, `gc_chest.c`, `gc_strong.c`, `gc_trash.c`, `gc_winstrate.c`, `gc_breeder.c` (`apply_config`), `gc_clown.c` (`build_fight`) right after the config's moves are set |
| the admission | `gc_challenge_played_mask` (gc_challenge.c), `game/source/challenge_model.c` (the row existed in its list; the played mask admits it) |
| wild and boss movesets in a Challenge run | `generate_moveset` (gc_movegen.c): the explicit refusal of a Challenge run's wild Pokemon is lifted for the randomizer and the challenges that do not change a moveset (below) |

**Disclosed edits outside game-core (lorenzo's lanes):**

* reward-core `include/pr/reward.h` and `src/reward.c`: `pr_reward_ctx.tm_compat` / `tm_compat_user` (NULL = unchanged), `PR_REWARD_MAX_TM_SET` (512, the old literal), and
  `gen_tm` takes the party member's Set from the callback when there is one (instead of flagging the challenge unported).
* run-core `include/pr/run.h`: `PR_CHALLENGE_MOVESET_RANDOMIZER` (bit 11) joins `PR_CHALLENGE_RULES_PORTED`. Without it `pr_run_enemy_pokemon_finish` reported the run's
  challenges unported and **every enemy of a randomizer run was refused** (the stand-in): found by the host test below, not by thinking. run-core's own part of the randomizer
  (the wave 200 Eternatus) is 4c-1's.

## Differential

`tools/msrdiff.sh <upstream> 400 <seed>` (4c-1's producer, extended): besides the learnsets and the starters it now replays, per case, the TM lists (`getCompatibleTms`
for a party member, `species.getTms()` after `applyEnemyTMCompatibility`, a fusion's), the TM reward's draws (`TmModifierType` through the real reward generator:
which TMs are offered for a party), `Pokemon.getEvolution` / the fusion's for 30+ species (every move-based evolution, Tyrogue with and without its moves,
Dipplin at levels 49, 50, 51, with and without the move) at values 0, 1, 2, and the seven encounters' `applyChallenges(ME_MOVESET_MODIFY, ...)`.

Seeds 777, 1, 2 and 3 (`BUILD=/tmp/gcb tools/msrdiff.sh <upstream> 400 <seed>`), **TOTAL mismatches 0** each. Per seed (400 cases, the randomizer at 0 in one case of six, else 1 or 2):

| seed | learnset lists | rows | party members | TM lists | TM reward draws | evolution queries (evolve) | ME movesets | checks |
|---|---|---|---|---|---|---|---|---|
| 777 | 10416 | 131439 | 1404 | 7200 | 1600 | 9600 (5764) | 4800 | 752552 |
| 1 | 10452 | 132394 | 1413 | 7200 | 1600 | 9600 (5885) | 4800 | 754078 |
| 2 | 10524 | 132847 | 1431 | 7200 | 1600 | 9600 (5817) | 4800 | 754562 |
| 3 | 10492 | 132654 | 1423 | 7200 | 1600 | 9600 (5782) | 4800 | 756930 |

The evolution queries of a seed (read from its trace): about 1,030 distinct species, about 1,200 of them Tyrogue (with and without Low Sweep / Mach Punch / Rapid Spin), about 4,200 with a fusion
(about 1,800 of which return the fusion's own evolution: Pokemon with no evolution of its own fused with one whose evolution asks for a move, and with Dipplin), Dipplin at levels 49, 50 and 51
(about 800 / 1,600 / 800 queries, with and without Dragon Cheer). The earlier run of this producer (before the fusion cases were added) had 7,200 queries per seed and the same 0 mismatches;
the fusion cases are what the `evo-fusion-level-unchanged` plant needed to be caught.

`tools/evildiff.sh` with `DIFF_RANDOMIZER=1 DIFF_SINGLE_GEN=1` (the evil teams' fixed fights) and the same with `DIFF_MODE=gym` (gym leaders, Elite Four, Champion): the
trainers' movesets are made through the randomized learnsets, the shuffled TM lists, no egg pool and no superceded moves, and compared with upstream's own
`generateAndPopulateMoveset` (the members' four moves and their RNG draws).

Seeds 777, 1, 2, 3 (600 cases each), `DIFF_RANDOMIZER=1 DIFF_SINGLE_GEN=1 BUILD=/tmp/gcb tools/evildiff.sh <upstream> 600 <seed>` and the same with `DIFF_MODE=gym`: **TOTAL 600 cases, 0 mismatches in all eight**.
Fixed fights (evil teams, rivals, bosses): 600 cases each, 2,756 / 2,865 / 2,764 / 2,686 members (seeds 777 / 1 / 2 / 3). Gyms, Elite Four, Champions: 289-298 fixed fights and 302-313 gym waves
per seed, 3,219 / 3,323 / 3,234 / 3,222 members. 0 stand-ins in all eight. 327-341 of the 400-419 Challenge cases of each trace had the randomizer on (the comparator prints the count). One member
(seed 3, evil teams: a Poochyena, species 261) has an **empty** constructor moveset in upstream's trace (`0 0 0 0`); game-core's generator made none either (the comparator counts it as
"declined" and compares what the post-process left, which matches). A probe during this work found the cause on upstream's side too (a level 4 Poochyena whose randomized pool is empty at its level), so the empty result is upstream's own; every other
member's four moves and RNG draws are upstream's. (Recompared after the last edit of `tests/gym_e4_diff_test.c` on the same traces: same totals.)

`tools/movegendiff.sh` with `GC_MG_RND=1`: the wild and boss generator in Challenge Mode runs: a random run seed, the randomizer at 0, 1 or 2 and, a third of the time each,
Fresh Start, Limited Catch, Limited Support, Hardcore, Single Type and Single Generation at a random value. The comparator makes each case's run again (`R` records)
and fails if the generator declines a Challenge case (a comparison that compared nothing would pass).

3 seeds (777, 1, 2) of `GC_MG_RND=1 BUILD=/tmp/gcb tools/movegendiff.sh <upstream> 1500 <seed>`: 1,500 wild movesets (1,438-1,445 with four moves, 5,908-5,920 moves) and 800 bosses
(3,128-3,157 moves, 76,916 effective powers) each, in Challenge runs at a random value of the randomizer and, a third of the time each, the validated challenges: **0 mismatches, 0 unsupported**.
The Classic trace (seed 1, 1,500 movesets, 6,530 bosses) is unchanged: 0.

## Plants

Each plant changes one line of a copy and must fail a check.

* `tools/msrplant.sh /tmp/gcb/msr-777.txt`: **54 plants (47 trace, 7 host), 0 not caught** (4c-1 had 28; 26 are new: 10 TM shuffle, 11 evolution, 5 Mystery Encounter). Two were first not caught and made the tools better: `tms-one-short` (the plant crashed with a negative count: it is now `count - 1` only when positive) and
  `evo-fusion-level-unchanged` (the producer had no fusion whose own evolution is move-based: the fusion cases q = 18..23 were added, then 181 mismatches; `evo-fusion-not-waived`: 294).
* `tools/challengehostplant.sh`: **59 plants, 0 not caught** (4c-1: 47). New: the admission (`randomizer-not-played`, `sg-not-played` now with the randomizer's bit), the seven encounters not randomized
  (`me-*-not-randomized`), run-core refusing the randomizer (`run-core-refuses-the-randomizer`: the bug the host test found), the TM cache (`tm-cache-ignores-seed`, `tm-cache-ignores-species`), the
  teaching filter, the reward callback, and `me-randomizes-when-off`. `save-takes-unplayed` is **gone, on purpose**: every challenge with a value is played now, so the save's refusal of
  "a challenge this build does not play" is unreachable and the mutant is equivalent (a comment in the script says so).
* `tools/evilplant.sh <trace of DIFF_RANDOMIZER=1 DIFF_SINGLE_GEN=1>` from `sg-off` on: **20 plants, 0 not caught** (the 15 Single Generation plants of 4b and 5 new `rnd-*`: the egg pool kept, the superceded
  map kept, the TM list unshuffled, the shuffle on the wrong species, one TM short). Plants before `sg-off` (Classic evil teams, closures) were not rerun here; their code is untouched, and the Classic evil and
  gym differentials were (seed 777, 600 cases each, 0 mismatches).
* `tools/movegenplant.sh` with four traces (Classic seeds 777 and 1, `GC_MG_RND=1` seeds 777 and 1): 40 plants, **39 caught**. New: `rnd-refused-with-the-randomizer`, `-hardcore`, `-single-type` (the lifted refusal), `rnd-superceded-kept`,
  `rnd-level-moves-plain`. Two anchors of `boss-superceded` and `boss-pain-split` were stale on main (the script stopped at the first one): re-anchored, both caught.
  **`weather-ball-rain` was not caught by any trace (5 Classic and 2 Challenge traces tried), and not on main either** (a pre-existing hole in the movegen oracle). **Closed in part 4d** (the cause was the producer: Weather Ball is a TM, and the species the weather pass picked came from level-up rows only).
* An anchor audit over every `tools/*plant*.sh` (a throwaway script, not in the tree: it applies each plant's sed expression to the sources and lists those that change nothing): no new stale anchor from this change (the one reported, `run-core-refuses-the-randomizer`, is in `run-core/include`, which the audit does not read). 15 anchors of other
  lanes' scripts (berries, clown, evil `regen-boss-declined`, five in `fofplant.sh`, gts, safari, trainer tera, three in `trainervictoryplant.sh`, trtest) match nothing on main and are untouched here.

## Host tests

* `tests/challenge_me_moveset_test.c` (new, in `make test`): the seven encounters' fights played in a Challenge run (the choice, the fight's screen) at randomizer 0 / 1 /
  2, every enemy's four moves equal what `gc_me_randomize_moveset` gives its id, the same fight without the randomizer keeps the config's moves (Strong Stuff, Absolute
  Avarice, the Mysterious Chest's trap, Clowning Around, the Breeder on Plains and in Space, the Winstrate, Trash to Treasure); and 30 wild-wave rolls per value (a Pikachu party at 30 on Plains,
  waves 20-49; a roll that is a trainer or an encounter is skipped, more than 15 wild battles must remain): every move is in the enemy's learnset as the run sees it or in its TM list,
  fewer than a tenth of the moves are the species' own at values 1 and 2 (more than four fifths without the randomizer), and fewer than a third of the battles got the stand-in moveset.
* `tests/challenge_host_test.c`: the admission of the randomizer (and of every challenge with a maximum), a win with it (`classic_wins`, no ribbons), a save with it (value 2
  loads, 3 is refused), and `tm_shuffles()`: the shuffle is a permutation's prefix of real TMs, the same for the same run and species (the cache), another species' own, another
  run's seed another list (the cache must follow the seed), and back; a party member's TMs are its shuffled list and `gc_can_learn_move` / `gc_mon_tm_state` agree with it; the
  reward context is given the callback only with the randomizer.
* `game/tests/challenge_model_test.c`, `challenge_screen_test.c`: ten rows, nine shown; Down from the ninth scrolls to the Moveset Randomizer's row (Off / On / Lite, its three
  descriptions), Right stops at 2, Down at the end goes back to the top; Start is offered with it on.
* `tests/wild_movesets_host_test.c` case 13 pinned the refusal with Flip Stat (a Challenge run's wild Pokemon with a challenge the generator is not validated for). **Part 4d below validates Flip Stat, Inverse Battle and Passives; case 13 now pins it with Lower Max Starter Cost.**

## CI replica

The commands and counts are in the description of PR #732 (merged with CI green on its head).

## Gaps

* ~~A Challenge run with Flip Stat, Inverse Battle or Passives on still gets the stand-in wild moveset~~: **closed in part 4d** (wild, boss and trainer movesets validated with the three).
* The trainer species filters (`PokemonSpecies.getLevelMoves` readers such as the Baker and Nurse) are not ported with the randomizer. (**`CanLearnMoveRequirement` is not a gap**, and the line that said
  "no level-move test in the port at all" was wrong: `gc_can_learn_move` is the requirement, Lost at Sea uses it, and it reads the randomized learnsets and TM lists: part 4d pins that.)
* The four Metronomes of the wave 200 Eternatus are one `PokemonMove` object four times upstream (`new Array(4).fill(...)`): their PP is shared; here each slot has its own.
* `evoLevelThreshold` is dropped by the species copy constructors in the pinned data, so Dipplin's level-1 evolution is at 50 here (checked at levels 49, 50, 51 against upstream).
* The Pokedex and the starter select do not read learnsets in this port; the randomizer's "hidden learnset" there is not applicable.
* The save's "a challenge this build does not play" refusal is unreachable now (every challenge with a value is played): `save-takes-unplayed` has no plant (see `tools/challengehostplant.sh`).
* Nothing here was run on a 3DS or in Azahar.

# Challenge Mode, part 4d: the 4c-2 gaps, game-core's share

4c-2 ended with a list of gaps. This part closes the ones that live in `game-core` and corrects one that was never a gap. The rest are separate changes (run-core: the trainer
species filters; battle-core: the Eternatus Metronomes' shared PP; tools: the stale plant anchors of other lanes, part 4g).

## What changed

* **Flip Stat, Inverse Battle and Passives are validated for the wild, boss and trainer generator.** `gc_movegen.c` refused (the stand-in) any Challenge run whose flags had one of them; the mask
  now holds every challenge that is played. Nothing but the mask changed for Flip Stat and Passives: the generator already read stats and passives through battle-core's `gc_challenge_to_battle`.
* **A latent bug the oracle found at once: Eternatus under Inverse Battle.** Upstream's `EnemyPokemon.generateAndPopulateMoveset` scripts Eternatus's four moves and swaps Flamethrower for Earth Power
  with Inverse Battle; `gc_movegen.c` called `pr_run_get_eternatus_moveset(form, false, ...)` unconditionally. It could not be seen on main (an Inverse run was refused before the call, and the stand-in
  in run-core passes the flag); it appeared the moment the refusal was lifted. Fixed (the flag from the run's challenges) and pinned by a plant.
* **`CanLearnMoveRequirement` was never a gap.** The 4c-2 list said "no level-move test in the port at all": wrong. `gc_can_learn_move` is the requirement (getLevelMoves() at the Pokemon's level,
  `getCompatibleTms()`, `getEggMoves()`), Lost at Sea calls it, and its three parts are the randomized ones (4c-1's `G` records of combo 1 and 4c-2's `T` records are compared with upstream).
  What was missing was a test that the three are what the requirement is made of. `can_learn_move()` in `tests/challenge_host_test.c`: for 8 species, a plain run and 6 randomized runs
  (the learnsets, then the learnsets and the TMs), `gc_can_learn_move` equals the union of the level moves at the best level, the party member's TMs and the egg moves for each of the
  920 moves; the level rows are read at exactly the level (a plant that reads from level 1 fails); the randomizer changes the answer for more than 100 moves; and `gc_mystery_primary_pokemon` for Lost at Sea's Surf and Fly
  agrees with it and differs from the plain run's answer at least once.
* **Weather Ball's type, the oracle hole of 4c-2.** `weather-ball-rain` was not caught by any trace, on main either. The cause was the producer: its weather focus picked species with a weather move
  in the level-up rows, and Weather Ball is a TM, so a species that has it almost never met a weather-summoning ability. `tests/movegen.producer.test.ts` has a new pass (`GC_MG_W`, 1800 wild
  Pokemon and 900 bosses at the end of every trace): species that can have the ball (TM, level-up row), a summoner of each weather as the ability (wild) or the passive (boss) in turn
  (Drizzle, Primordial Sea, Drought, Desolate Land, Orichalcum Pulse, Sand Stream x3, Snow Warning), mostly of the type the ball then takes, sometimes of the type a wrong entry would give it, at a level where the common TMs are in the pool.
  The Eternatus cases (`GC_MG_ET`, 80: both forms, boss and wild, half under Inverse Battle) are made on purpose too: the random draws reached it once per trace.
* **The oracle for trainers takes the three rules.** `tests/evil.producer.test.ts` with `DIFF_RULES=1` (`tools/evildiff.sh`) draws Inverse Battle, Flip Stat and Passives for the Challenge cases; the G line
  carries them and `tests/gym_e4_diff_test.c` sets them in the run. `tests/movegen.producer.test.ts`'s R record has them too (nine values), the challenges are set before the case's Pokemon is made (Flip Stat changes its stats).
* `tests/wild_movesets_host_test.c` case 13 pinned the refusal with Flip Stat; it now uses Lower Max Starter Cost (not played, refused by `gc_challenges_unplayed`). All ten played challenges are validated now, so
  the explicit mask in `gc_movegen.c` is the guard for the next challenge a build plays: it must be validated before it is let through.

## Differential

`BUILD=/tmp/gcb tools/movegendiff.sh <upstream> 1500 <seed>` for the Classic trace and the same with `GC_MG_RND=1` for the Challenge one, seeds 777, 1, 2, 3 (eight traces), **TOTAL 0 in all eight, 0 unsupported**. Per trace:
3,327 wild movesets (1,500 random, 1,800 of the Weather Ball pass, 27 Eternatus; 3,209-3,257 with four moves, 13,148-13,191 moves), 60 effective-power records (34,440 powers), and the bosses: 7,483 (27,610-27,665 moves,
711,186 effective powers) in the Classic traces and 1,753 (6,918-6,937 moves, 163,016 effective powers) in the Challenge ones. A Challenge trace has 5,081 runs (the randomizer at 0 / 1 / 2: about 1,650 / 1,730 / 1,690 each), of which
1,695-1,767 have Inverse Battle, 1,656-1,772 Flip Stat and 792-867 Passives at 2 (a wild Pokemon with its passive), at random with the other challenges; 80 Eternatus cases per trace (both forms, boss and wild), 52-54 of them under Inverse Battle.

`tools/evildiff.sh <upstream> 600 <seed>` with `DIFF_RANDOMIZER=1 DIFF_SINGLE_GEN=1 DIFF_RULES=1` (evil teams, rivals, bosses) and the same with `DIFF_MODE=gym` (gym leaders, Elite Four, Champion), seeds 777, 1, 2, 3 (eight runs):
**TOTAL 600 cases, 0 mismatches in all eight, 0 stand-ins.** Evil: 2,727-2,766 members per seed, 391-413 Challenge cases, of them 309-329 with the randomizer, 133-136 with Inverse Battle, 118-138 with Flip Stat, 110-141 with Passives.
Gym: 3,207-3,249 members, 388-413 Challenge cases, 309-329 with the randomizer, 124-149 with Inverse Battle, 128-156 with Flip Stat, 117-158 with Passives. The Classic traces of seed 777 (evil and gym, 600 cases, no challenge) are unchanged: 0 mismatches.

## Plants

* `tools/movegenplant.sh` with four traces (Classic seeds 777 and 1, `GC_MG_RND=1` seeds 777 and 1): **51 plants, 0 not caught** (4c-2: 40, 39 caught). 11 are new: five Weather Ball types (`weather-ball-heavy-rain`, `-sun`, `-harsh-sun`,
  `-sand`, `-snow`; `weather-ball-rain` is caught now), `rnd-refused-with-inverse`, `-flip-stat`, `-passives` (the mask), `rnd-eternatus-inverse` (54 and 52 mismatches: one per Eternatus case under the rule),
  `rnd-flip-stat-ignored` (about 1,500 mismatches) and `rnd-passives-boss-only` (61 and 53). `rnd-refused-with-the-randomizer` was re-anchored (the mask line changed shape). The weak ones, as measured: `weather-ball-sand`
  is caught by the two Challenge traces only (12 and 3 mismatches; the Classic traces: 0), `weather-ball-heavy-rain` by three of four, `weather-ball-harsh-sun` by three of four. Why: a plant that changes a weight by
  about 12 of about 600 changes a pick in one case in a few dozen, so these need volume; the Sand Stream share of the Weather Ball pass is tripled for that reason (only five Rock-type species have the TM).
  Earlier sizes of the pass: 240 wild Pokemon caught `weather-ball-rain` with 3 mismatches in the one trace it was tried on; 700 caught everything but `weather-ball-sand` (0 in all four traces).
* `tools/evilplant.sh <trace of DIFF_RANDOMIZER=1 DIFF_SINGLE_GEN=1 DIFF_RULES=1>` from `rules-flip-stat-ignored`: 2 new plants, both caught by the differential (105 and 88 mismatches of 600).
* `tools/challengehostplant.sh`: **63 plants, 0 not caught** (4c-2: 59). New: `can-learn-no-level-moves`, `can-learn-no-tms`, `can-learn-no-egg-moves`, `can-learn-level-moves-from-level-1` (`can_learn_move()` in the host test). The fourth was first not
  caught: the level with the most rows is level 1, where reading from level 1 is the same thing; the test now picks the best level from 10 up.
* Anchors: `tools/movegenplant.sh` has no stale anchor. An audit of the other lane scripts that read `gc_movegen.c` (a throwaway script, not in the tree) shows `evilplant.sh` (`pending-never-set` matches two lines,
  `regen-boss-declined` none), `clownplant.sh` (12) and `weirdplant.sh` (9) with anchors that no longer match exactly one line **on main already**: not touched here (the tools-only change after the next two).

## CI replica

Run on this head before the PR was opened (a local replay of `.github/workflows/ci.yml`'s `test` and `game-tests` steps in order, 63 steps): 63 of 63 exit 0, including `make -C game-core test` (which ran `challenge_host_test`'s
72,744 checks and `wild_movesets_host_test`). The commands and the counts are in the PR description. `work/faults/*.c` was restored (`git checkout -- work/faults`) before the commit.

## Gaps

* ~~The trainer species filters (Baker, Nurse, Firebreather and two more read `PokemonSpecies.getLevelMoves()`) still use the species' own learnset under the randomizer~~: **closed in part 4e** (run-core).
* ~~The four Metronomes of the wave 200 Eternatus share one PP pool upstream~~: **closed** (parts 4f and `battle-core/SHARED-PP-VALIDATION.md`).
* ~~15 stale plant anchors of other lanes: a tools-only change~~: **closed in part 4g** (33 plants of 14 scripts, the full count found).
* `evoLevelThreshold` is dropped by the species copy constructors in the pinned data, so Dipplin's level-1 evolution is at 50 here. **This matches upstream** (checked at levels 49, 50, 51), not a gap of the port.
* Nothing here was run on a 3DS or in Azahar.

# Challenge Mode, part 4e: the trainer species filters under the Moveset Randomizer (run-core)

Five trainer types choose their party species with a filter that also reads `species.getLevelMoves()`: the Baker (a species with Soft-Boiled, Spore, Milk Drink, Overheat or Teatime by level, or a baking ability),
the Doctor and Nurse (Heal Pulse), the Firebreather (Smog, or a Fire type), the Musician (Sing) and the Parasol Lady (Rain Dance, or a rain ability). `PokemonSpecies.getLevelMoves()` is what the Moveset Randomizer
changes, so under it the pool of those trainers' species changes with the run's seed. Before this part, run-core's filter rows were the dump of the species' own learnsets and game-core's trainer parties ignored the difference.

## What changed

* **The dump takes each filter apart.** `gen/dump-trainerspecies.test.ts` runs the real filter with no level moves at all and with every move, finds the moves that tell the two apart, and keeps the filter as
  `N(s) || (P(s) && s learns one of the moves)` (`pr_trainer_species_filters` for N and P, `pr_trainer_move_filters` for the two rows and the moves). It fails the dump unless the formula reproduces the filter on every
  species, with their real learnsets and with six rounds of random ones. The nine moves that matter are `pr_trainer_move_filter_moves`. P is row 0 (all ones).
* **`random_species` asks the caller.** `pr_party_species_ctx.level_moves_have(user, species, moves, n)` answers "`species` learns one of these moves" with the learnset the caller has (`pr_trainer_party_ctx` carries
  it to `trainerparty.c`, which copies it). With no callback a trainer with such a filter is `PR_RUN_UNPORTED_TRAINER`, never a guess; without the randomizer the generated rows are used as before.
* **game-core gives the callback.** `gc_level_moves_have_any` (`gc_learnset.c`) reads `gc_species_level_moves` once per species for the nine tracked moves and keeps the answer in a one-word mask per species
  (`lm_mask[PR_SPECIES_COUNT]`, 2 KB) until the randomizer's value or seed changes (`gc_moveset_randomizer_set` clears it). `gc_encounter.c`'s `trainer_level_moves_have` is the callback.
  Cost, **measured on the host only** (a 3DS number is not known): the first answers for all 1,084 species take about 38 ms, kept answers about 0 ms. Memory: the mask (2,168 bytes) and one 768-row buffer
  (4,608 bytes) of static storage; the two readers share the buffer.

## Differential

`BUILD=/tmp/rcb tools/difftest.sh <upstream> <N> <seed> trainerspecies`, seeds 777 (4,000 cases) and 1, 2, 3 (6,000 each): **0 mismatches in all four**, 0 not covered, upstream threw in 0 cases.
The trace now has the randomizer's answers (`R` and `L` lines: the run's randomizer value and the rows upstream gave for each species the filter asked about):

| seed | cases | from species pools | with the randomizer | of them with a level-move filter | level-move questions answered | the same cases with no callback |
|---|---|---|---|---|---|---|
| 777 | 4,000 | 2,309 | 261 | 134 | 121,951 | 134 refused, 0 not refused |
| 1 | 6,000 | 3,532 | 401 | 227 | 208,100 | 227 refused, 0 not refused |
| 2 | 6,000 | 3,588 | 393 | 194 | 176,893 | 194 refused, 0 not refused |
| 3 | 6,000 | 3,541 | 423 | 197 | 180,449 | 197 refused, 0 not refused |

"Asked about other moves than the filter's": 0 in all four (the comparator fails if the callback is asked about a move outside the filter's own). The Challenge cases draw the randomizer at 1 and 2 in a third of their cases.
The neighbouring comparators were rerun on this tree: `trainerparty` 3,000 cases (9,662 members pass, 0 fail, 1,792 fused members not covered: the same as main), `rival` 18,000 fights 0 mismatches, `gym_e4` 3,000 configurations
(16,257 members) 0 mismatches.

## Host test

`tests/trainer_level_moves_test.c` (`make -C game-core trainer-level-moves-host`, part of `make test`): **134,328 checks.** (1) The reader: for every species of the table and each of the five move lists plus one move no
filter lists (read the long way), `gc_level_moves_have_any` equals a direct read of `gc_species_level_moves` (the randomizer's rows), for the randomizer at 1 and 2 on two run seeds, each read twice (the second from the kept
answers); the answers differ from the species' own learnset for more than 200 species; the two seeds give different answers for at least three lists; the first seed's answers come back with it; and a seed changed
with no reset between (`gc_moveset_randomizer_set(value, &seed_b)`, the value staying) drops the kept answers and gives the other seed's. (2) The parties: Challenge runs with the randomizer at 0, 1 and 2 make 330 parties of the five
trainer types (11 waves, two variants each) through `gc_gen_trainer_party` with no run-core stand-in (`PR_RUN_UNPORTED_TRAINER` never set), 792 members in all, and each member's root is one the filter keeps, read directly from the
rows (not through the kept answers). That a run-core call with no callback is refused is checked by the species comparator (the table above), not here.

## Plants

* `tools/speciesplant.sh <the seed 3 trace>` (run-core, a new script): **11 plants, 0 not caught**, each with its failures of 6,000 cases: `randomizer-ignored` 178, `randomizer-in-classic` 178 (3 not covered),
  `no-callback-is-not-refused` (exit 139: the line was the guard against a missing callback, so the comparator crashes instead of refusing), `callback-always-yes` 196, `callback-always-no` 103 (73 not covered),
  `callback-first-move-only` 35, `callback-wrong-moves` 68 (73 not covered), `callback-wrong-species` 145, `own-rows-kept` 143, `n-rows-dropped` 115, `n-row-is-p-row` 196.
* `tools/challengehostplant.sh`: **8 new plants, 0 not caught** (`trainer-moves-wrong-bit`, `-kept-across-seeds`, `-seed-compared-by-length` (a seed that differs only past byte 64), `-first-move-only`,
  `-untracked-no-rows`, `-no-rows-read`, `-callback-not-given`, `-callback-dropped-in-run-core`). `trainer-moves-seed-compared-by-length` was first not caught: the test now switches the seed directly with
  `gc_moveset_randomizer_set` (starting a run resets the value to 0, so the cache was never reused across seeds).

## CI replica

Run on this head before the PR was opened: the commands and counts are in the PR description. `work/faults/*.c` was restored (`git checkout -- work/faults`) before the commit.

## Run-core disclosure

This part edits run-core (`src/trainerspecies.c`, `src/trainerparty.c`, `include/pr/run.h`, the generator and its dumped table `gen/out/run_trainerspecies.c`, the comparator and its producer): lorenzo's rule (2026-10-19: run-core
is his lane) is met by his 2026-11-21 OK for the challenge PRs ("Yes, disclosed per PR"). Nothing else in run-core changed.

## Gaps

* ~~The four Metronomes of the wave 200 Eternatus are not applied in the game at all~~: **closed in part 4f** (4c-2's text said they were; only run-core's generated record had them). Their shared PP: `battle-core/SHARED-PP-VALIDATION.md`.
* ~~15 stale plant anchors of other lanes: a tools-only change~~: **closed in part 4g** (33 plants of 14 scripts, the full count found).
* The first answers for all species cost about 38 ms on the host; on a 3DS this is unmeasured. Trainer parties are made at the wave's start, once per trainer.

# Challenge Mode, part 4f: the wave 200 Eternatus's Metronomes in the game, and the clean moveset factory under the battle rules

Two things found while preparing the shared PP of the four Metronomes: they were never in the game at all, and a Challenge run with Inverse Battle (no randomizer) had a wrong wave 200 Eternatus on main.

## What changed

* **`ChallengeType.MOVESET_MODIFY` is applied in the game.** Parts 4c-1 and 4c-2 said the wave 200 Eternatus has four Metronomes under the randomizer. That was only true of run-core's `pr_enemy_gen` record (which
  `pokemongen.c` fills and the differential compares with upstream); the battle's enemy takes its moveset from `gen_wild_slot` in `gc_encounter.c`, which did not apply it, and `gc_refresh_enemy` keeps the moveset the game made.
  A Challenge run with the randomizer on met Eternatus with its usual four moves. `moveset_modify()` in `gc_encounter.c` (a Challenge run, the randomizer at 1 or 2, wave 200, species Eternatus) sets the four slots after
  the moveset step. Upstream applies it in `EnemyPokemon`'s constructor, inside `if (!dataSource)` (an enemy made from saved data keeps its moveset), to an enemy Eternatus when `currentBattle.waveIndex` is 200
  (`challenge.ts` `MovesetRandomizerChallenge.applyMovesetModify`; the other call, in `PlayerPokemon`'s constructor, is a no-op there because it asks `isEnemy()`); it draws no random number and reads nothing the later steps make,
  so its place after the moveset step is the only thing that matters.
* **The clean factory knew no battle rule.** `gc_enemy_moveset` tries `clean_enemy_moveset` first (run-core's `pr_run_enemy_moveset`: Smeargle, Eternatus, Caterpie, Weedle, Magikarp, Ditto), and its context holds no
  Inverse Battle flag, no Flip Stat and builds the stats it weighs without the challenge flags. So a Challenge run **with Inverse Battle and no randomizer met the wave 200 Eternatus with Flamethrower** (Earth Power upstream),
  and with Flip Stat the moves of the four small species could come in another order. This was on main since the Challenge Mode went live (not introduced by #733: part 4d's Eternatus fix was in `gc_movegen.c`, the weighted generator, which a
  randomizer-less run never reached for these species). A run with Inverse Battle or Flip Stat now skips the clean factory and takes the weighted generator, validated with both rules in part 4d. Measured over
  6 species x 34 levels x 40 seeds per rule (8,160 cases each), the moves with the guard and without it (the clean factory alone) differ in: Inverse Battle 1,360 (every Eternatus case), Flip Stat 308 (Caterpie 183, Weedle 59, Magikarp 66, Ditto 0), **Passives 0**: so Passives
  is not in the guard (an unmeasurable line cannot have a plant); `clean_factory_and_the_rules()` asserts those three numbers' direction (at least 1,000, at least 200, none).

## Host test

`tests/challenge_me_moveset_test.c` (`make -C game-core challenge-me-moveset-host`): **49,659 checks.** `final_boss()`: a Challenge run at wave 198 and 199 with the randomizer at 0, 1, 2 (with and without Inverse Battle),
played through `gc_new_battle`: at wave 200 the enemy is Eternatus; with the randomizer its four slots are Metronome with no PP ups and no PP used; without it the form's usual set (Earth Power under Inverse Battle, the form's Recover with its -4 PP ups);
at the neighbour wave the enemy keeps its own moves. `clean_factory_and_the_rules()` is the measurement above.

## Plants

`tools/challengehostplant.sh`: 7 new plants, 0 not caught: `final-boss-metronomes-not-applied`, `-without-the-randomizer`, `-three-metronomes`, `-at-the-wrong-wave`, `clean-factory-takes-rule-runs` (the guard removed),
`clean-factory-takes-inverse-runs`, `clean-factory-takes-flip-stat-runs` (one rule dropped from the guard).

## CI replica

The commands and counts are in the PR description.

## Gaps

* ~~The four Metronomes are now in the game, but still four separate PP pools~~: **closed by the next change** (battle-core `pp_shared_mask`, `battle-core/SHARED-PP-VALIDATION.md`).
* ~~15 stale plant anchors of other lanes: a tools-only change~~: **closed in part 4g** (33 plants of 14 scripts, the full count found).
* The Flip Stat guard routes four small species to the weighted generator that part 4d validated against upstream's own `generateAndPopulateMoveset` with the rule; the integrated path (`gc_enemy_moveset` ->
  `gc_generate_moveset`) is not itself replayed against upstream in this change (the host test compares it with the clean factory only).
* Nothing here was run on a 3DS or in Azahar.

# Challenge Mode, part 4g: stale plant anchors of other lanes (tools only)

Every `game-core/tools/*plant*.sh` copies the sources, applies one `sed` expression and stops with exit 2 when that did not change exactly one line. When the code under an anchor moves, the plant
(and, since the script stops, every plant after it) quietly stops running. Parts 4c-2 to 4f listed "at least 15", then "at least 33" such plants in other lanes' scripts. This part fixes them: **33 plants in 14
scripts**, no source file changed.

## Method

* **Audit** (a throwaway script, not in the tree): each script runs as a copy in which the "didn't apply" `exit 2` is `return 0`, with a no-op `make` first on `PATH` and dummy trace arguments, and the "didn't apply"
  lines are counted. Before: 33 plants in 14 scripts. After: **0 in the 41 scripts of `game-core/tools`**; each script printed at least as many lines as it has plants, so none stopped early. For `reward-core/tools`
  (13 scripts) and `run-core/tools` (1) only a heuristic (apply each plant's expression to the sources of its folder and count changed lines) was run: nothing found. The audit cannot find an anchor that still
  changes exactly one line but not the intended one.
* **Fix**: a content anchor in place of a line number or a copy of text since reworded: a `sed` range (`/start/,/end/ s///`), the line after a marker (`/marker/{n;s///}`), the first match (`0,/re/ s///`), or the
  new spelling. Where the code changed meaning the mutation keeps the original idea (see the table in the PR description).
* **Re-run**: each changed plant ran against an upstream trace (seed 777, the diff script's default size) with the unmutated code at 0 mismatches first. **32 of 33 caught at that size; the 33rd, `luck-ignored`, only on larger traces (below).**

## Not caught at the default size

`fofplant.sh` `luck-ignored`: 0 mismatches on 400 cases (luck comes from shiny party members, rare). Above the baseline on 1,390 to 4,000 cases (5 vs 2, 6 vs 1, 6 vs 1, 10 vs 2; seeds 777, 1, 2, 777). Those baselines are not 0
because of two entry effects the oracle (no battle) does not play: a Porygon-Z boss's Download (+1 Atk or Sp. Atk) and a Terapagos boss's Tera Shift (Terastal form on entry). Found, not fixed.

## Gaps

* A lower bound: a stale anchor that still changes one line, or a script not named `*plant*` (`battle-core/tools/*-mutations.py`), is not found.
* The Fight or Flight comparator does not model Download and Tera Shift (above).
* Nothing here was run on a 3DS or in Azahar.

# Challenge Mode: the Ability Randomizer challenge (upstream 1.12.3.0, the 13th challenge)

Upstream a7e8796f6 (v1.12.3.0). Values: 1 abilities, 2 abilities and passives, 3 as 2 but the nine form-change abilities (Schooling, Power Construct, Battle Bond, Disguise, Ice Face, Zero to Hero, Tera Shift, Tera Shell,
Teraform Zero) are kept. A species' ability (and passive) is a pure function of the run seed and the species: the pick over the valid ability list (ascending id, minus None, Commander, the form-change
abilities, the seven negative ones and every ability flagged unimplemented) is made with the seed shifted by `500 * species + original ability id`. The valid list includes Special Order (id 320, as upstream
1.12.3.0 does). Also: seven starters are re-priced (Nincada 2, Meditite 2, Azurill 3, Dewpider 2, Archen 4, Slakoth 6, Regigigas 8) before candy reductions, except with Fresh Start on (upstream's `ret ||=` stops at
Fresh Start); no ribbons; achievements blocked (same block as the Moveset Randomizer); Training Session cannot appear.

## Port

* `battle-core/src/ability_randomizer.c`: the list, the roll, `pr_form_ability` / `pr_species_ability` / `pr_species_passive`, the cost delta. `pr_get_ability` / `pr_get_passive_ability` (pokemon.c) and
  `gc_form_ability` / `gc_starter_value` (game-core) call them. The state is a global set by `gc_challenge_sync`, cleared on a new run and on every load (like the Moveset Randomizer).
* Save: the `challenges` section keeps its first format (twelve one-byte values) so every existing Challenge Mode save loads with nothing dropped; the value lives in its own `ability_randomizer` section, written only
  when above 0. A save with that section but no challenges, or holding 0 or above 3, is refused.
* App: one more row on the challenge screen (11 rows). Not hidden in the Pokedex/starter-select (the app reads the form tables directly).

## Checks

* `tools/abrdiff.sh` against the pin + balance overlay + this overlay, 100 runs per seed, seeds 777, 4242, 9001, 31337: 17,705 / 17,725 / 17,545 / 17,525 checks, **0 mismatches** (species abilities, passives, Pokemon with
  fusions, starter costs, party members built by `gc_starters_build_party` incl. stats and RNG). Seed 777 is committed (`tests/fixtures/ability-randomizer.native.txt.gz`) and replayed by `make test`.
* `tests/ability_randomizer_host_test.c` 4,677 checks; `tools/abrplant.sh` 48 planted faults, all caught.
* `mystery-rules.native.txt` regenerated (Training Session's disallowed-challenge mask 1<<12), `tools/rulesdiff.sh` 0 mismatches.

## Gaps

* The `a10644173` egg-hatch UI fix, the Pokedex/starter-select/egg-hatch hiding and the upstream translated strings are not ported (the app has no such view of the randomized abilities).
* After a run ends, the global keeps its value until the next new run or load (only the seven re-priced starter costs can leak into Pokedex/starter views).
* Not seen on a console or in Azahar.
