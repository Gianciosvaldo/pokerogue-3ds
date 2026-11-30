# PokemonMove objects shared by several moveset slots

Base: `2cc8e57`. Source: `8555c08c823b856cbec4eb99ca84ea52a955836d`. Node 22, GCC 13.3.

Upstream's Moveset Randomizer (`MovesetRandomizerChallenge.applyMovesetModify`) gives the wave 200 enemy Eternatus `pokemon.moveset = new Array(4).fill(new PokemonMove(MoveId.METRONOME))`:
**one `PokemonMove` object in four slots.** One object has one `ppUsed` and one `ppUp`, so a Metronome used through any slot is used through all four: ten uses in all (Metronome has 10 PP), then
Struggle, where four separate pools would last forty. battle-core kept PP per slot, so each slot had its own pool.

## What changed

battle-core already represented object identity between the permanent moveset and a temporary one (Mimic's summon moveset, Transform's): `summon_moves_alias_mask`, and `pr_sync_moveset_aliases` after
every PP write. This adds the same for slots of the permanent moveset that are one object:

* `pr_pokemon.pp_shared_mask`: the slots that are the same `PokemonMove` (one group per Pokemon). `pr_sync_shared_pp(p, slot, effective)` copies the written slot's `ppUsed` and `ppUp` to the other
  slots of the group (and to their temporary copies when those are the same objects as the permanent ones).
* Called after every PP write: `pr_use_moveset_pp` (`PokemonMove.usePp`: what `MovePhase` does), Spite (`ReducePpMoveAttr`, `move_effects.c`), Grudge (`GrudgeTag.lapse`,
  `battler_tags.c`), the Leppa Berry (`modifiers.c`) and the heal phase's full PP restore (`phases.c`). `pr_set_original_move` (a slot that learns a move, `setMove`) takes its slot out of the
  group: a new `PokemonMove` in one slot, the others keep the old object.
* `effective`: `getMoveset()` returns the summon moveset while there is one, so a write through an effective slot that is a temporary move of its own (Transform's copy) does not reach the permanent
  shared object; a write through an aliased one does.
* game-core: `moveset_modify()` (part 4f of `game-core/CHALLENGE-VALIDATION.md`) sets `pp_shared_mask = 0x0F` with the four Metronomes, and `gc_refresh_enemy` keeps the mask.
* **Not saved.** A loaded session builds a `PokemonMove` per slot from `PokemonData.moveset` (`PokemonMove.loadMove`), so after a reload the slots no longer share. battle-core's save does not carry the mask
  either, which is the same behaviour (each slot keeps the `ppUsed` it had when the session was saved, then counts on its own). `PokemonData`'s constructor maps the saved moveset through `PokemonMove.loadMove` (`pokemon-data.ts` line 105). **Not replayed against upstream's save path**: this is read from its source.

## Differential

`tools/shared-pp-diff.sh <upstream> <N> <seed>` copies `tests/shared-pp.producer.test.ts` into the pinned checkout (Node 22 only; refuses a dirty or other upstream), which builds a real `EnemyPokemon`'s
moveset of `PokemonMove` objects (the slots of one of five shared sets: all four, 0+1, 1+3, 0+2+3, 2+3, one object; the others of their own), gives them random `ppUp` and `ppUsed`, a summon moveset that is
none, Mimic's (shares the objects, one slot replaced), Transform's (fresh objects) or a plain copy, and runs one operation of the **real classes**: `PokemonMove.usePp` (through the effective moveset, or through the
permanent object a queued phase still holds), `Pokemon.setMove`, a replaced slot (learning), `ReducePpMoveAttr.apply` (Spite, with its condition on the target's last move: the effective move of a random slot,
Struggle once in 17), `GrudgeTag.lapse`, `getBerryEffectFunc(LEPPA)` and the heal phase's restore. The state of all four slots, which slots hold the same object and which of them are the summon moveset's
(41 numbers) is written before and after. `tests/shared-pp-test.c` loads each state, runs battle-core's own function and compares every number.

Seed 777, 4,000 cases (usePp 580, setMove 580, learn 580, Spite 580, Grudge 560, Leppa 560, heal 560; every case has shared slots, 2,840 of them written through one): **4,000 exact, 0 failures.**
Seeds 1, 2 and 3, 6,000 cases each: **6,000 exact, 0 failures** in all three. In CI: `make -C battle-core shared-pp-host-test` replays `tests/fixtures/shared-pp.native.txt.gz`
(the seed 777 trace, 116,503 bytes) without upstream.

## End to end

`final_boss_pp()` in `game-core/tests/challenge_me_moveset_test.c`: a Challenge run with the randomizer at 1 and 2 at wave 199, a party of six Shuckle that only Splash, played through the
real queue (`NewBattlePhase` + `EncounterPhase`, then the turns): the wave 200 Eternatus has four Metronomes with `pp_shared_mask == 0x0F`; every turn the four slots show the same PP used, it rises by at
most one a turn up to ten, stays at ten, and the turns after that are Struggle's (the enemy loses HP to recoil). The loop ends when Eternatus Eternamaxes (its own moveset, not the randomizer's).

## Plants

`tools/shared-pp-plant.sh build/shared-pp-777.txt`: **11 plants, 0 not caught**, failures of 4,000: `use-pp-not-synced` 274, `spite-not-synced` 226, `grudge-not-synced` 211, `leppa-not-synced` 210,
`heal-not-synced` 82, `sync-copies-to-every-slot` 981, `sync-skips-the-temporary-copy` 523, `sync-effective-ignored` 50, `sync-temporary-own-move-written` 23, `sync-needs-no-mask` 826,
`learning-keeps-the-slot-shared` 773. `game-core/tools/challengehostplant.sh` has two for the game side, both caught by `final_boss_pp()`: `final-boss-pp-not-shared` (the mask not set) and `final-boss-pp-mask-lost-by-refresh` (`gc_refresh_enemy` drops it).

## Gaps

* **One shared group per Pokemon.** A moveset with two different shared objects at once (slots 0+1 one object and 2+3 another) is not modelled; nothing in the game makes one (only the wave 200 Eternatus does).
* The flag is not saved (above): a fight saved and reloaded after PP was used shares nothing from then on. Upstream's code says the same; it is not replayed.
* The oracle covers the five write sites above and learning. Other writes to a shared object (none known for the one Pokemon that has one: the player's PP Up and Ether items apply to the party) would need
  `pr_sync_shared_pp` too.
* Nothing here was run on a 3DS or in Azahar.
