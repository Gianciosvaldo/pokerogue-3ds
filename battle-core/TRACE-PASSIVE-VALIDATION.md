# Trace as a passive (upstream 1.12.3.0, a47918151)

Upstream before: `setTempAbility(ability, passive = true)` stored `summonData.passiveAbility`, which nothing read, so a Trace that was a passive did nothing. After: `getPassiveAbility` reads
`summonData.passiveAbility` first (before `customPokemonData.passive`), and Trace (`PostSummonCopyAbilityAbAttr`) copies the target's passive when Trace is itself the passive and the target has
one (`passive && target.hasPassive() ? target.getPassiveAbility() : target.getAbility()`); the target filter still reads the target's ability (`copiable`, or Wonder Guard). The copy, its lose
and gain effects (`applyOnLoseAbAttrs`, `applyOnGainAbAttrs`) all take the `passive` flag, so they touch the passive only. The rest of the upstream change (ids instead of `Ability` objects in
`setTempAbility`, `randSeedItem` for the doubles pick: the same `integerInRange`) changes nothing observable.

## Port

* `pr_pokemon.passive_override` (summonData.passiveAbility, 0 = undefined). `pr_get_passive_ability` returns it first. `pr_set_temp_ability_as(bt, p, ability, passive)` (`pr_set_temp_ability` keeps its
  meaning): lose effects of the one that is replaced (`.only` 1 ability / 2 passive), the field, then the gain effects. NONE leaves the natural passive, as upstream's falsy check does. The summon data
  reset clears it and puts the natural passive back in `p->passive`. The ability bar of a passive names `pr_get_passive_ability` (it ignored the override and the Ability Randomizer's passive).
* Trace (`ab_attrs.c`): the target's passive or ability is chosen in canApply with the global RNG draw unchanged, used for the message and for the copy.
* **Not upstream:** copying NONE or Trace itself is skipped. Upstream gains the copied ability's PostSummon again; a passive Trace that copies NONE (summonData stays unchanged) or another passive Trace
  copies again without end (a stack overflow). `GATE(trace_ability != 0 && != TRACE)` stops it; nothing upstream can finish differs. Found by reading, covered by the host test, not by the differential.

## Checks

* `tools/trace-passive-diff.sh <pin + balance overlay + tools/trace-passive-overlay-1.12.3.0.patch> [seed] [cases]` (`tools/build-trace-passive-proof.py` is the producer): upstream's real `applyAbAttrs("PostSummonAbAttr")` /
  `applyOnGainAbAttrs` on Trace as ability, passive, both, disabled, suppressed, against one or two foes with random abilities and passives (pool of 13 abilities / 12 passives, copiable or not), singles and doubles,
  simulated or not, the three call shapes (both, gain ability, gain passive); snapshots of all eight Pokemon (abilities, passives, stat stages, HP, applied sets...), the queued phases, both RNG states.
  Seeds 777, 4242, 9001, 24,576 cases each: **0 failures**. Applies 2,650 / 2,227 (ability / passive) at seed 4242.
* The 3,072 first cases of seed 777 are `tests/fixtures/trace-passive.native.txt.gz`; `tools/check-trace-passive-proof.py` replays it (CI), runs `tests/trace-passive-host-test.c` (19 checks), compiles 19 production faults
  (each must fail the replay or the host test) and rejects 9 malformed captures. Without `TURNTEST_LOCALES` (the CI) the strings of message and heal phases and the Pokemon names of ability bars are not compared; one
  fault (`message-names-target-ability`) needs them and is caught with the locale files.
* Ability Randomizer interplay: not tested together (the producer sets passives by `customPokemonData.passive`).

## Gaps

* The pool leaves out abilities that queue phases other than messages, heals and ability bars (Intimidate, Download...): those effects have their own differentials; the copy reaches them through the same
  `pr_apply_ab_attrs` gain path.
* Not seen on a console or in Azahar.
