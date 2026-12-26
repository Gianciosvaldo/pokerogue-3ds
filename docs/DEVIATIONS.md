# Differences from upstream

Intended differences only. Things that are simply not finished are gaps and are listed in
[PARITY-MATRIX.md](PARITY-MATRIX.md). Written 2026-12-24 from the code and the repository's records; anything added
after that date, or not listed here, has not been reviewed.

## Battle rules

Each has a flag (`PR_DEV_*`) and its full description and tests are in
[battle-core/DEVIATIONS.md](../battle-core/DEVIATIONS.md). All were the owner's decisions.

| Feature | Upstream behaviour (pin) | 3DS behaviour | Reason |
|---|---|---|---|
| Illusion | does nothing | disguises the holder | as in the games |
| Fusion abilities | form abilities are inert on a fusion | they work from the second species | custom rule |
| Enemy Zero to Hero | an enemy Palafin never changes | takes Hero form like the player's | parity between sides |
| Shell Side Arm | never makes contact | contact when physical | as in the games |
| Tera Blast and Tera Starstorm | Ruin abilities and Slow Start affect the choice of category | they do not | as in the games |
| Conversion 2 | reads the move's original type | reads the type it was used with | as in the games |
| Rollout and Ice Ball | no lock | lock the user in, power doubles | as in the games |
| Uproar | one use | three uses, wakes and blocks sleep | as in the games |
| Dragon Darts | both hits on the aimed foe | one on each foe when possible | as in the games |
| Pursuit | plain attack | strikes a switching foe first | as in the games |
| Sky Drop | user flies alone | carries the target | as in the games |
| Mega Heatran, Mega Tatsugiri | upstream's abilities | Water Compaction, a new Special Order | custom (generated data) |

## Version differences

| Feature | Upstream behaviour | 3DS behaviour | Reason |
|---|---|---|---|
| Base version | 1.12.3.0 and later | code of `8555c08` with selected 1.12.3.0 data and fixes | no wholesale re-pin; see the manifest in PARITY-MATRIX.md |
| Encounter boss health bars | 1.12.3.0 counts them from the wave's enemy level | counts them from the level the encounter configures, as the pin does | side effect of 1.12.3.0's rewritten setup loop; whether upstream meant it is unknown |

## Platform

| Feature | Upstream behaviour | 3DS behaviour | Reason |
|---|---|---|---|
| Online services (account, cloud saves, leaderboards, server daily seed) | server | offline, saves on the SD card | architectural decision |
| Daily Run seed | from the server, by UTC date | made from the console's local date | offline |
| Saves | browser storage, encrypted export | five slots in the port's own format with a `.bak` copy | platform |
| Screen | one 16:9 canvas | 400x240 top and 320x240 touch bottom | platform |
| Rendering, transitions, animation timing | Phaser in a browser | native renderer | platform |
| Art, music and fonts | web assets | converted on the owner's PC by the SD builder | platform; none are in the repository |
| Controls | keyboard, gamepad, touch | 3DS buttons and touch; X and Y battle hotkeys; hold START and SELECT to quit | platform |

## Choices

| Feature | Upstream behaviour | 3DS behaviour | Reason |
|---|---|---|---|
| Timed events | upstream's event calendar | the owner's own events, by the console clock | custom feature (2026-10-12) |
| Player character | asks boy or girl | no choice | the owner's decision |
| Window style default | 1 | 5 (grey); 1 to 5 selectable | the owner's choice |
| Type icons on battle boxes | always shown | can be turned off | owner's request (2026-12-18) |
| Volume defaults | lower than maximum | maximum | the console has its own slider |
| Battle and arena flyouts | pop-out panels | a Field view on the bottom screen | small screen |
| Training Session with a fused Pokemon | 1.12.3.0 refuses it (the pin's encounter allowed it) | trains it in Classic (Fusion), as the pin does (the fusion half's abilities, its starter's ability bit); refused in every other mode, as 1.12.3.0 | the owner's choice (2026-12-26) |
| Custom content (Bizarre mode and its encounters, Classic (Fusion), Nemesis, extra achievements, Football Playoffs) | none | added | custom features, outside the parity target |

## Settings

Ported from upstream: battle style, game speed, HP bar speed, EXP gain speed, move animations, egg skip, window style,
master, music and sound-effect volume, enable audio, uninterrupted biome music.

Added for the 3DS: type icons.

**Upstream settings with no equivalent yet** (meaningful on a 3DS; the port's fixed behaviour for each was not checked):
battle cursor memory, retries, tutorials, hide IV scanner, level-move confirmation, manual message clearing, party EXP
notification, prefer Baton Pass, skip seen dialogue, candy upgrade display and notification, damage numbers, fusion
palette swaps, move info, language, money format, shop cursor target, shop overlay opacity, the arena, moveset, music-bar
and time-of-day toggles, time-of-day animation, missing ribbons, level-up stats, type hints, sprite set, UI theme, field
and UI volume, music preference.

**Cannot meaningfully exist on a 3DS:** gamepad and keyboard binding, the touch-controls switch, vibration, hide
username, the developer Pokedex switch.

**Excluded by choice:** player gender.
