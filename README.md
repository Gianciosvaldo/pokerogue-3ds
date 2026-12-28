# PokeRogue for the Old 3DS

A native C port of [PokeRogue](https://github.com/pagefaultgames/pokerogue) for the original Nintendo 3DS. It plays offline from the SD card, with five save slots, and adds custom content of the owner’s own: a JoJo “Bizarre” mode, a fusion mode that can use Infinite Fusion’s community sprites, a Hall of Fame and a football playoff.

Every mode, title-menu entry and mystery encounter that upstream has is implemented, except the few things under [Not in the game](#not-in-the-game). What this README does **not** claim: that the port matches upstream everywhere, or that each feature has been seen on a console. See [How far it is verified](#how-far-it-is-verified) before quoting either.

This overview describes `main` at `f412db5` (2026-12-27, PR #943).

**Code only for Pokémon content.** Pokémon and PokeRogue art, music, fonts, logos and the generated `.pak` files are built on your own PC from pinned upstream sources, for your own SD card. Do not commit or redistribute them. CI can provide the bare homebrew app; it still needs locally generated packs. The custom pictures and music for the added characters are files the project owner supplied (see [sd-builder](sd-builder/README.md)); they are not Pokémon or PokeRogue content, and their licence is the owner’s to settle.

## Get it on your 3DS

You need a 3DS that runs homebrew (Homebrew Launcher, or Luma3DS and FBI for the `.cia`), a Windows 10 or 11 PC with internet, about 4 GB free on the PC, about 1 GB free on the SD card (2 GB for the `.cia`) and 20 to 60 minutes, mostly waiting. The project is built and measured for the original (Old) 3DS; this README says nothing about the New 3DS.

1. In this repository’s **Actions** tab, run **SD card builder on Windows** (Run workflow) and download its **PokeRogue-SD-Builder** artifact. The zip holds no Pokémon or PokeRogue content, only the tool and the game app.
2. Unzip it and double-click `BUILD-SD-CARD`. It finds the SD card, downloads PokeRogue’s public files at pinned versions, converts them (about 850 MB of packs), and writes one file to the card: `3ds/PokeRogue.3dsx` (start it from the Homebrew Launcher) or an installable `cias/PokeRogue.cia`. A third choice puts the plain app and the packs on the card as loose files (the packs in `3ds/pokerogue/`).
3. If it says sound needs one more step, run DSP1 once on the 3DS as it shows.
4. To update, extract a newer zip over the old builder folder and run it again: it skips every pack that has not changed.

Saves live in `3ds/pokerogue/save` on the card: keep that folder. [`sd-builder/READ-ME-FIRST.txt`](sd-builder/READ-ME-FIRST.txt) has the steps in full, [`sd-builder/WHATS-NEW.txt`](sd-builder/WHATS-NEW.txt) says what each build contains and what nobody has checked on a console, and [`sd-builder/README.md`](sd-builder/README.md) explains the builder.

**Optional: Infinite Fusion sprites.** If you own the fan game Pokémon Infinite Fusion, the builder can convert its community fusion sprites, and your own drawings, into one extra file (`ifusion.pak`). The game then shows the custom picture when a fused Pokémon’s exact pair exists there and keeps PokeRogue’s own recolour for every other pair. The art stays on your PC and card, never in Git or in the zip. Without it nothing changes.

## Controls

Upstream’s gamepad layout, by button position: A confirm, B back, START menu, SELECT stats. On the starter select, Y cycles the nature, X the Tera type, L the form, R the shiny tier, ZL the gender and ZR the ability. Hold SELECT in battle to see stat changes. Hold START and SELECT together for 1.5 seconds to quit (a quick press does neither).

The battle screen has two hotkeys of the port’s own: **X** cycles what the bottom screen shows (a debug line, the usual strip, or the Field view with weather, terrain and the moves each foe has shown) and **Y** cycles the game speed (Slow, Normal, Fast, Turbo). The menus and most screens also answer the touch screen. Football has its own controls, in [football-core/LIVE.md](football-core/LIVE.md); [game/README.md](game/README.md) has the rest.

## What is in the game

### Modes

The **Mode** row of the New Game settings offers:

- **Classic**, with Nemesis rematches.
- **Classic (Bizarre)**, the custom-content mode (see [Custom content](#custom-content)).
- **Classic (Fusion)**: Classic with free fuse, unfuse and reverse between waves, a PC (one box of 30) after each new biome that heals and keeps items, and about a quarter of wild and trainer Pokémon arriving fused. It is open from the start.
- **Daily Run**, always available: its starters and waves come from the console’s date, so it is the same for everyone only on the same date.
- **Challenge**, with the 11 challenges that can be chosen: Single Generation, Single Type, Fresh Start, Inverse Battle, Flip Stat, Limited Catch, Limited Support, Hardcore, Passives, Moveset Randomizer and Ability Randomizer.
- **Endless** and **Endless (Spliced)**, with the enemy buff phases, upstream’s starter rules (a 15-point budget), clear rewards and the Eternatus item lock.

Bizarre, Challenge and the Endless modes unlock by winning Classic, as upstream gates Endless; profiles with a recorded Classic win are recognized.

### Runs, screens and saves

- Title screen with Continue, New Game, Load Game, Run History, **Hall of Fame**, Nemesis Radar, Capsule Machine, Achievements, Stats, Egg List, Pokédex, Game Settings and Football Playoff.
- Five save slots, run renaming, Save and Quit, run history with run info and Summary pages, game-over and Classic-clear results, unlocks, vouchers and ribbons. Saves keep a backup and are checked with a CRC; a file that cannot be read is never overwritten. A run is saved between waves, never during an animation, and a wave with a mystery encounter is saved once, when its first question shows.
- **Starter select** with filters and sorting, customization of known moves, natures, shiny tiers, abilities and passives, upstream’s point budgets (10, or 15 in Endless), and Pokémon nicknames that stay across runs.
- **Eggs and candy**: species candy, voucher-based eggs, the capsule machine, hatching with animation, a luck display, three scheduled Pokérus starters per three hours, an Egg List, and an **Egg Summary** when two or more eggs hatch together (with an Egg Skip setting).
- **Pokédex** with a list, filters and a full species page (base stats, abilities, natures, level, egg and TM moves, biomes, evolutions, ribbons, candy purchases, an IV chart, back sprite and cry, and a Fusions entry).
- **Achievements**: 247 of the owner’s own plus upstream’s own 76, with a bar that appears on any screen, a Points header, a Vouchers page, and black silhouettes for what is still locked.
- **Game Stats**, a **Hall of Fame** of every team that won a run (up to 50, with the fusion picture chosen at game over), and the title screen’s **timed events** (below).
- **Game Settings** (15 rows): Game Speed, Battle Style, HP Bar Speed, EXP Gains Speed, Move Animations, Type Icons, Fusion Sprites, Sprite Set (Consistent or Experimental, animated), Window Type (upstream’s five window styles; grey is the default), Enable Audio, Master, Music and Sound-effect volume, Uninterrupted Music and Egg Skip.
- **Battle screen extras**: the biome, wave, your money and luck, a Field view, a music bar, a candy bar and a time-of-day widget; doubles with separate commands and a target choice drawn on the field; a Terastallize command; boss info box, HP-bar dividers and shields; a Pokémon’s sprite animates on real time, not the game speed.

### Battle and the run

- Battle logic is ported to C and compared with upstream: damage, accuracy, criticals, doubles, switching and fleeing, weather, terrain and arena tags, held items, Terastallization, Megas and form changes, fusions, boss segments, catching (including critical captures), experience and evolution. The enemy’s commands come from the ported trainer AI.
- Wild and boss encounters, rivals, **Gym Leaders, the Elite Four, Champions and the evil teams** (with their Terastallization, abilities, forms and fixed moves), biomes, the reward pools and the shop. Enemies get upstream’s generated movesets, including Daily Run and the Ability Randomizer. The final boss plays its dialogue and music and transforms into Eternamax for the double-battle second phase.
- Upstream 1.12.3.0 content on top of the `8555c08` logic: balance data, trainer-config order, enemy moveset generation, egg shiny pity and the flat candy price, the Ability Randomizer, audio settings, Check Team Swap, Forget Move, and its nine partial moves (Rollout, Ice Ball, Uproar, Dragon Darts, Pursuit, Sky Drop, Shell Side Arm’s contact and more).
- Some differences from upstream are on purpose (the battle-rule ones each sit behind a `PR_DEV_*` flag): see [docs/DEVIATIONS.md](docs/DEVIATIONS.md).

### Mystery encounters

All 31 upstream encounter types are ported, each with an upstream comparison test, and a real question screen draws each one’s intro, options, tooltips and party or move picks. They include Dark Deal, Fight or Flight, Slumbering Snorlax, Training Session, Berries Abound, Delibird-y, the Global Trade System, Mysterious Challengers, Mysterious Chest, The Strong Stuff, Fiery Fallout, Teleporting Hijinks, Uncommon Breed, Dancing Lessons, Absolute Avarice, Safari Zone, The Winstrate Challenge, A Trainer’s Test, Clowning Around, Weird Dream, Bug-Type Superfan, The Expert Pokémon Breeder, Trash to Treasure, Fun and Games and the no-battle ones (Department Store Sale, Shady Vitamin Dealer, Lost at Sea, Field Trip, Part Timer, An Offer You Can’t Refuse, the Pokémon Salesman). Selection follows upstream’s rules. [docs/PARITY-MATRIX.md](docs/PARITY-MATRIX.md) has one row per encounter.

### Custom content

All of the following is the project owner’s own design, not upstream behaviour, and is offered in Classic (Bizarre) runs unless noted.

- **Rematches and Nemeses.** A run’s final blow is recorded and an earlier killer can come back as a Nemesis, with a radar and rematch scheduling. Rematches and the radar apply to Classic **and** Bizarre runs (not Endless). A rematch Nemesis cannot be fled from or caught.
- **Capsule machine.** Voucher-to-egg transactions with a reveal, touch interaction and durable transaction handling.
- **JoJo challengers.** 78 characters are in the table; 74 are dealt in the trainer waves of Bizarre runs (Kars, Wamuu, Esidisi and DIO Over Heaven are not: they come from the Pillar Men encounter and wave 195). Every trainer wave of a Bizarre run is a challenger of that biome while one is left undealt, each at most once a run and at most one per wave, with their own intro (“A Bizarre Foe appears!”), lines, teams and music. Exp Shares come at waves 10, 20, 40 and 100.
- **Stands and passives.** Pucci’s Made in Heaven, DIO’s The World (time stops on one or two turns a battle, with its own sounds), Kars’s Perfect Being (the last Pokémon nullifies physical damage and halves special) and **DIO Over Heaven**, the wave-195 boss.
- **Pillar Men** (Esidisi, Wamuu, Kars) encounter, with silhouette screens and its own theme.
- **D’Arby the Gambler** (Soul Poker; waves 40 to 160, once per run, needs four or more Pokémon): a deck-and-wager card game with a lie-detector callout that appears only after a loss, an “All-In” that opens a Master and a Rogue reward screen, and the achievement “Gambler’s Downfall”. Accepting his deal seals the wagered Pokémon, with their held items, in his chips: they leave the party but are saved with the run. A wrong “You Cheated!” loses them for the run. D’Arby returns as a trainer rematch (17.5% per eligible single-trainer wave, certain on each from wave 165 to 172, never after 172); beating him gives “Debt Paid in Full” and the chance to take each Pokémon back (at full health, no status) or leave it for good.
- **Jobin’s beetle duel** (Great tier; waves 20 to 140, once per run, any biome; the player can decline): a gentleman’s bet on a drum, each side a beetle. Both sides have a Grip bar, shown like HP bars, and the player a Suspicion bar; Horn Lock, Dig In and Flank beat each other in a circle, the Stand Trick takes Grip at the price of Suspicion (caught at 100%: the bet is void and Jobin’s team fights), and the lines are in `game/source/custom_texts.h`.
- **Tonio’s Trattoria** (common tier; waves 20 to 180, once per run, any biome, needs the money for one meal): for half the wave’s money amount per Pokémon, each Pokémon you feed drops to 1 HP; it stays there until the wave that follows is over, and if it has not fainted by then it is back at full HP and two levels higher. A fainted Pokémon cannot eat, there is no refund, and each Pokémon eats once.
- **Stand Arrow** (the other planned Bizarre-only encounter) is **not built**: it waits for the owner’s spec.
- **Timed events** (the owner’s own, driven by the console clock, not upstream’s event calendar): Lucky Catch, Sweet Tooth, Shiny Day, Voucher Plus Day, Shiny Trainers, Golden Hour, Charm Hour, Lucky Species Hour, Candy Jar Day, Delibirdy Day, Fusion Day, Waiting Room and Snowy Town. The title screen lists all 13 in three groups. The numbers come from upstream’s own event effects; the days and hours are the owner’s draft and have not been tuned on hardware.

### Football Playoff

The title’s Football Playoff is a separate live 22-player mode: a 55-point draft (a Pokémon per position, with a filter and sort grid), editable offense and defense lineups, and a thirteen-match playoff (8 + 4 + 1) against the Kanto line-up. Matches have manual snaps, passing, running, tackling, coverage, 20 offensive plays, eight defensive schemes, kickoffs, punts, field goals, extra points, two-point tries and returns. The extras are weather and terrain on the field with passives that summon them, a defence that adapts to the plays you keep calling (Film Study), touchdown celebrations, a stat line for every Pokémon, F-to-S grades with Offense and Defense MVP pages, a halftime card with a lineup change, 25 custom sound effects and a crowd. Members gain friendship and levels per won round, evolve, earn species candy and use a shop; a won match gives an egg voucher. It saves to `football_live.sav`, separate from run saves. The older six-player mode is retired: a `football.sav` it left on the card is not read and not deleted. Football stays vanilla Pokémon only. See [football-core/LIVE.md](football-core/LIVE.md).

## Not in the game

- **Tutorials**, the **language** and **text speed** settings, and most of upstream’s other options. [docs/DEVIATIONS.md](docs/DEVIATIONS.md) lists them one by one, with those that cannot exist on a 3DS and those left out by choice. There is no player gender choice, by the owner’s decision.
- **Everything online**: accounts, cloud saves, leaderboards and the server’s daily seed (Daily Run uses the console’s date instead). Upstream’s timed-event calendar is replaced by the owner’s own events.
- **Many moves that upstream itself marks as unimplemented** (Bide, Fling and Z-moves among them) stay unimplemented here, apart from the nine partial moves listed above. [docs/PARITY-MATRIX.md](docs/PARITY-MATRIX.md) has the counts.
- **Stand Arrow** (above) and any custom content the owner has not specified.

## How far it is verified

**What is checked.** The logic cores are compared with upstream’s own code at `8555c08c823b856cbec4eb99ca84ea52a955836d`, plus selected 1.12.3.0 changes applied as patches (the list and the pins are in [docs/PARITY-MATRIX.md](docs/PARITY-MATRIX.md)). The comparisons replay recorded upstream results or run the upstream code on the same inputs, for the cases each pull request names and no more: damage, for example, was compared on 1000 of 1000 cases and the mystery-encounter selection rules on 31 encounters and 34 biomes with no mismatch. CI runs on every pull request: the C logic tests, the `game/` host tests and an ARM build of the 3DS app. Comparisons against upstream need an upstream checkout and run by hand, so CI replays only recorded ones. Since 2026-12-13 the SD packs are built from upstream 1.12.3.0’s art and text (assets `2417b23e196eef1473ae862df4e2c5c33fc0c2dc`, locales `bbb74c7d2c36cdf33b02c84ae8a931c4078d6cdd`, see `sd-builder/pins.json`). This is not a claim of parity with today’s upstream beta.

**What is not proven.**

- **Hardware.** The owner plays builds on a real Old 3DS and many fixes came from those sessions, but the repository has no per-feature hardware record: [docs/HARDWARE-ACCEPTANCE.md](docs/HARDWARE-ACCEPTANCE.md) is a checklist with nothing filled in, and each build’s `WHATS-NEW.txt` lists what nobody has seen on a console. Many screens were checked only as host mock-ups or in the Azahar emulator, which does not count as hardware acceptance.
- **Battle-core is not signed off.** Every “required before claiming completion” box of its [completion checklist](battle-core/COMPLETION-CHECKLIST.md) is still open (a full source inventory, remaining overflow and received-hit histories, identity, form and fusion callers, wide-level Endless). Read it before describing battle-core as finished.
- **No whole-run comparison.** No seeded complete run has been compared with upstream; a deep soak plays to wave 200 and counts stand-ins, but that is not parity.
- **Two checks did not run cleanly** when the matrix was written on 2026-12-24 (`run-core`’s `difftest.sh all` stops at its `encounter` suite, and reward-core’s `moneyitemtest --selftest` fails on a synthetic case); neither is run by CI, and this README has not rerun them.

[docs/PARITY-MATRIX.md](docs/PARITY-MATRIX.md) is the status sheet with one row per feature (Implemented, Stub, Missing, Intentionally excluded; Differential, Integration and Hardware each marked). Its “Hardware” column is `unknown` throughout, and it carries the proven gaps ranked. Older task tables ([docs/PARITY-LEDGER.md](docs/PARITY-LEDGER.md), [docs/PARITY-TASKS.md](docs/PARITY-TASKS.md)) are historical scopes, not a completion percentage.

## Repository layout

| Folder | Purpose |
| --- | --- |
| [game](game/README.md) | Native dual-screen app: menus, animation, audio and run presentation |
| [battle-core](battle-core/README.md) | Battle state, mechanics, phases and source-comparison evidence |
| [run-core](run-core/README.md) | Encounter, trainer, wave and enemy generation |
| [ai-core](ai-core/README.md) | Enemy command selection and scoring |
| [reward-core](reward-core/README.md) | Reward generation and application |
| [game-core](game-core/README.md) | Integrated run orchestration, progression, mystery encounters, profile data and saves |
| [custom-core](custom-core/README.md) | Legacy/Nemesis data, reducer, codec, scheduling, JoJo roster, timed events and custom trainer policy |
| [football-core](football-core/LIVE.md) | Live football engine and career integration |
| [assets-pipeline](assets-pipeline/README.md) | Local upstream asset and data pack generation, shared renderer and loaders |
| [sd-builder](sd-builder/README.md) | Windows builder, local asset setup and SD-card installation |
| [docs](docs/) | Parity matrix, deviations, hardware checklist, hand-off rules, change indexes |
| [tools/azahar-libretro](tools/azahar-libretro/README.md) | Headless emulator test tooling |
| [tools/football-sfx](tools/football-sfx) | Renders the football sound effects from the owner’s recipes |
| [bench-native](bench-native/README.md), [bench-gfx](bench-gfx/README.md) | Historical real-console timing and rendering measurements |
| [benchmark](benchmark/RESULTS.md), [skeleton](skeleton/README.md) | Earlier QuickJS feasibility work and native demo baseline |

## Building and testing

From the repository root, build the homebrew app with devkitPro:

```sh
docker run --rm -v "$PWD":/src -w /src/game devkitpro/devkitarm make
```

The whole repository is mounted because the app links its logic cores. `game/` is the current app; `assets-pipeline/app-src/` supplies the shared renderer, pack, audio and save support, while its own entry point is an older demo. Each successful pull-request CI run also publishes the bare `pokerogue.3dsx` as an artifact ([game/3DSX-ARTIFACT.md](game/3DSX-ARTIFACT.md)); it still needs the packs.

The SD packs are made on Windows by the [SD builder](sd-builder/README.md); elsewhere, use `assets-pipeline/build_sd.py` as described in the [asset pipeline](assets-pipeline/README.md). The builder also makes the one-file `.3dsx` or `.cia` with the packs inside. Nothing in this repository publishes a pack or bundles copyrighted content.

Representative host checks:

```sh
make -C game-core test
game/tests/run_host_tests.sh
make -C custom-core unit-test san-test
make -C football-core test
```

The [CI workflow](.github/workflows/ci.yml) lists the retained battle regression runners, failure controls and ARM checks. It runs on pull requests, not on pushes to `main`, so each PR head carries its own run and each PR records the commands and counts it ran. Reproducing native upstream comparisons also needs the pinned upstream checkout and each report’s producer instructions; where a recorded proof names Node, it is Node 22. Screenshots and pixel-test captures containing Pokémon art are not included here.

## History

The demo became an integrated run app between September and December 2026. Two indexes record every first-parent commit: [2026-10-04 to 10-25](docs/CHANGES-SINCE-2026-10-04.md) and [2026-10-25 to 11-19](docs/CHANGES-SINCE-2026-10-25.md). Work after 2026-11-19 (pull requests #688 onward) has no index: use `git log`, the merged pull requests, and the dated lists in [sd-builder/WHATS-NEW.txt](sd-builder/WHATS-NEW.txt). The earlier READMEs are kept as evidence: [2026-10-04](docs/history/README-2026-10-04.md) and [2026-10-25](docs/history/README-2026-10-25.md). The rules the work was done under are in [docs/HANDOFF.md](docs/HANDOFF.md).

## License

PokeRogue’s code is AGPL-3.0, and this port derives from it. Pokémon is © Nintendo, Game Freak and The Pokémon Company; their assets are not included here.
