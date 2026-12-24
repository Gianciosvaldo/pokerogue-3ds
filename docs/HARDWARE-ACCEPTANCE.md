# Hardware acceptance (roadmap T07)

For a real 3DS. Azahar does not count. Nothing below has been run yet: every row starts as **unknown**.

Record results in the table at the end and copy a pass or fail into the Hardware column of [`PARITY-MATRIX.md`](PARITY-MATRIX.md).

## Before you start

1. Copy `3ds/pokerogue/save/` from the SD card to the PC. Keep that copy until the whole run of tests is done.
2. Note the console model (Old or New 3DS), Luma version and free space on the card.
3. Keep `build-log.txt` from the builder run. Photograph every crash screen and error box.

## A. Build and install

| # | Do | Pass when |
|---|----|-----------|
| A1 | Run `BUILD-SD-CARD.bat`, choose 1 (`.3dsx`) | It ends with "Done". The version printed near the start equals `files/VERSION.txt` and the same line is in `build-log.txt` |
| A2 | Open `build-log.txt` | One `<name>.pak sha256` line each for `data`, `font`, `gfx`, `snd`, `bgm`, and no "errors:" line |
| A3 | Card with no earlier install: start from the Homebrew Launcher | Title screen with pictures, text, music and a menu sound |
| A4 | Card with an earlier install and saves: build over it | Every old slot loads, the Pokedex, candy and achievements are unchanged |
| A5 | Choose 3 (loose files) on a spare card or folder | Same as A3 |
| A6 | Choose 2 (`.cia`), install with FBI | Starts from the HOME menu and sees the saves made by the `.3dsx` |

## B. Saves

| # | Do | Pass when |
|---|----|-----------|
| B1 | Start a run, reach wave 3, START, Save and Quit, Continue | Same wave, party, money, items and enemy |
| B2 | Power the console off during a battle (hold the button), then Continue | The run resumes at the start of that wave |
| B3 | On the PC, truncate `save/session_0.sav` to half its size (a `session_0.sav.bak` must exist). Load that slot | It loads from the backup, one wave behind or equal |
| B4 | Truncate both `session_0.sav` and `.bak` | The slot says it cannot be read and is not overwritten; other slots still work |
| B5 | Finish or lose a run | The slot is empty and Run History has the entry |

## C. Modes

"Loads" below means: quit with Save and Quit in the middle and Continue at least once.

| # | Roadmap row | Do | Pass when |
|---|-------------|----|-----------|
| C1 | Classic complete run | Wave 1 to the win screen, loads at a gym wave, after a mystery encounter and before wave 200 | Credits or clear screen, no crash, no missing art |
| C2 | Daily Run | Play 10 waves, quit, start today's Daily again | Same starters and same first enemies both times. |
| C3 | Challenge Mode | One run with Single Type, one with Ability Randomizer, 10 waves each, loads | Rules hold (party limits, abilities stay the same after a load, the randomizer run meets varied wild Pokemon and the wave 8 rival) |
| C4 | Endless | Reach wave 60, cross a boss wave and a biome change, loads | No crash, biome art and music change |
| C5 | Fusion Mode | Fuse twice, use the PC, loads | Fused names, sprites and moves survive the load |
| C6 | Bizarre Mode | 20 waves, meet a JoJo challenger, loads | Theme music and sprites appear, state survives the load |
| C7 | Mystery encounter save and resume | Quit at an encounter's first question and Continue; then finish one that starts a fight | The same encounter with the same options; party whole after the fight |
| C8 | Training Session | Take any training option and finish the fight | The trained Pokemon is back in the party |
| C9 | Doubles | A double trainer, a double wild wave, a Lure | Targeting works on both screens, both faints handled |
| C10 | Football Playoffs | One full match with weather or terrain | No crash, sounds play, result screen |

## D. Stability and performance

| # | Do | Pass when |
|---|----|-----------|
| D1 | Play 90 minutes without closing, several biomes and at least one evolution, egg hatch and fusion | No crash, no sprites turning into blue boxes. If one does, note the "free N" figure shown |
| D2 | Old 3DS: a double battle with weather and several particles | No long stalls. Note where it drops frames |
| D3 | Ten battles in a row with sound on | No missing or repeating sound effects, music loops |
| D4 | Sleep (close the lid) mid-battle for a minute, reopen | The game continues with sound |
| D5 | Press HOME and return (`.cia`), and quit with START + SELECT held | Both work and the save is intact |

## Results

| Date | Console | Build (VERSION.txt) | Row | Pass or fail | Note |
|------|---------|---------------------|-----|--------------|------|
| | | | | | |
