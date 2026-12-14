# game/: the PokeRogue 3DS app

The game itself: the screens, their input and drawing, built on the renderer, packs, sound and
saves from [`assets-pipeline/app-src/`](../assets-pipeline/app-src/), and linking the logic cores
([`battle-core/`](../battle-core/), [`run-core/`](../run-core/), [`ai-core/`](../ai-core/),
[`reward-core/`](../reward-core/) and [`game-core/`](../game-core/)).

Status: the app opens on the title screen and starts or resumes a run. **game-core's run loop** (`game-core/include/gc/run.h`) plays the waves, the
experience, level ups, new moves, evolution, rewards, biome changes and game over, and `run_screen.c` shows them
with the battle screen: each turn is **run by battle-core** and shown from its events
(`battle-core/include/pr/events.h`): the texts upstream shows, move animations, hits and HP bars, stat changes,
faints, switching. The enemy's moves come from ai-core. A Pokemon in the air or underground (Fly, Dig...)
disappears and comes back as upstream's SemiInvulnerableTag makes it do. A Substitute doll stands in front of its
Pokemon, which steps aside and fades (PokemonAnimPhase's add, pre-move, post-move and remove animations). POKEMON,
a faint and a catch that needs a release open the menus thread's party screen (`menus/`) on the bottom screen;
BALL opens the Poke Ball list; a new move with four known opens menus' learn-move dialog and summary page.

The app opens on the **title screen** (Continue, New Game, Load Game, Run History) and a run is saved to the SD card between waves.
The flow is in [`app_flow.c`](source/app_flow.c): title, the five save slots (`slot_screen.c`: a slot's lead Pokemon, wave,
biome, score and money; a slot that can't be loaded says why and is never touched), the run (`run_screen.c`), and the
game over and clear screens (`result_screen.c`). A run is written with game-core's own `gc_run_save` by
[`run_saves.c`](source/run_saves.c) at each of game-core's save points (`gc_run_can_save`: after the wave's setup, before
the first turn), through `save.c` (temporary file with a checksum, renamed into place, the previous save kept as `.bak`).
It is never written during an animation: `run_screen.c` waits until the screen is idle and tries again at the next wave
if the card refuses. Game over and a win clear the slot, as upstream's `tryClearSession` does.

START opens the **in-run menu** ([`run_menu.c`](source/run_menu.c), upstream's `MenuUiHandler`) on the command menu and on the reward screen,
over the bottom screen: the option window along the right edge and the message box at the bottom left, as upstream lays them out; on the top screen upstream's **"Music: <track>" bar** ([`bgm_bar.c`](source/bgm_bar.c), `BgmBar`) slides in from the left edge while it is open and out when it closes (the track's name from the locale's `bgmName`, or the track in Title Case when the locale has none, as upstream; the project's own tracks, "custom/dio", have no name yet; no "show BGM bar" setting). It lists
**Save and Quit** only: upstream's other entries (settings, achievements, stats, egg list, Pokedex, manage data, community, log out) have no screen
here or are online features. Past the battle's first turn it asks the upstream warning ("You will lose any progress since the beginning of the
battle. Proceed?") and Yes / No first; Yes fades to the title. Upstream's `saveAll(true, true, true, true)` writes the *cached* session and system
data, which is what the battle's start wrote, so nothing new is written here either: the slot already holds the battle's start (Continue loads it),
and what the battle changed in memory and never wrote (a catch, the dex) is dropped: the system data is read from the card again (`app_flow.c`,
`on_run_quit`). If the last save of this battle was refused by the SD card the menu says so in its own words (not upstream's) and asks even in the
first turn. A custom run quits the same way (`cr_end`; its slot keeps its overlay).

**Rename Run** is the second entry of the Load Game list's slot menu (Load Game / Rename Run / Delete Run / Cancel; the custom list has it
too). Upstream types the name into a browser text input; here [`name_entry.c`](source/name_entry.c) is a keyboard of its own for the D-pad: the
form on the top screen (title, "Run Name", the text in a box, a count) and the keys on the bottom one (digits, letters, a few marks, the accented
vowels, Shift / Space / Delete, and the Rename and Cancel buttons). A types a key, B deletes (and cancels when nothing is typed), START renames, L/R is
Shift (the next letter, or all), X is a space, Y deletes. 20 characters at most (upstream's `maxLength`), trimmed, and an empty name changes nothing,
as upstream's `renameSession`. Upstream keeps the name in the session data; here it is a file of its own beside the slot's (`session_<n>_name`,
`run_saves.c`), keyed by a hash of the run's seed so a name never shows for another run, and removed with the slot (`rsv_clear`, `cr_clear`).
game-core's run save is not touched. A named run shows its name as the first line of its window on the list (the biome line makes room: the
top screen's backdrop shows the biome); a run nobody named shows the lines it always did. Differences from upstream: upstream gives every run a
default name (the mode and the number of runs played), this app does not (it keeps no count of runs), and upstream's `renameSession` bumps the save's
timestamp, which this app does not keep. A name file the card refused to remove is shown only for a run with the same seed (the case where it would be wrong: the same seed twice in one slot).

**Run History** is the entry after Load Game on the title menu (upstream: the menu's "Run History", `RunHistoryUiHandler` and `RunInfoUiHandler`;
[`history_screen.c`](source/history_screen.c)). A run that ends (a game over or a win; Save and Quit does not end one) adds an entry to
[`run_history.c`](source/run_history.c), the file `run_history` on the card (the app's own byte format with a magic and a version, CRC and
backup through `save.h`; 25 entries at most, adding to a full history drops the oldest, as upstream's `RUN_HISTORY_LIMIT`). An entry keeps what
the two screens show and none of the run's state: result, mode, wave, biome, score, money, when it ended, the run's name (Rename Run), the party
as it ended with what the Summary page needs (moves, ability, nature, stats, ivs, luck), and for a defeat what beat the run (the wild Pokemon, or
the trainer's name as game-core hands it out, `history_record.c`). The list is on the bottom screen (four runs in view, newest first: result,
mode and wave, the time, the party's icons with their levels) and the top screen shows the highlighted run in full (`run_summary.c`); A opens the
run's **info page** (the result, the trainer that won, mode, money and luck, the six party rows on the top screen, laid out on the whole 400 x 240
with 16 px words, the 8 px pixel font for nature and ability, 1.0 party icons and 2.0 icons for the wild Pokemon that won; the highlighted Pokemon's
stats and moves on the bottom one with its icon at 2.0, UP / DOWN picks the Pokemon), and A there opens the **Summary** page (the same `menus/summary.c` the party
screen hosts), B goes back. An empty history says "Empty". A history file that does not decode is never overwritten: the screen says it can't be
read and a run that ends meanwhile says it was not added (`on_run_end`). Differences from upstream: no browser session data (upstream keeps the
whole session of every finished run and rebuilds the Pokemon from it), so the entry has no run length, no player and held items, no Hall of Fame or
ending art, no trainer sprite on the info page and no personal-best tint; the time is UTC (the 3DS app keeps no time zone). Not covered by an
upstream differential (the screens are 3DS-only); `game/tests` has `run_history_test` (the file: round trip, fuzz, limit, unreadable, refused write,
the record built from a run) and `history_screen_test` (the screens, with the drawing replaced by fakes).

**What a Classic win gives** (upstream: `GameOverPhase.handleGameOver`, `awardFirstClassicCompletion`, `AchvBar`; [`win_gains.c`](source/win_gains.c),
[`toast_view.c`](menus/toast_view.c), [`result_screen.c`](source/result_screen.c)). game-core's `gc_classic_finish` already writes the win into the
system data (the Classic win achievement and its Golden voucher, Undefeated's unlocks, the win counts, the Plus voucher of a first win by a species,
the ribbon achievements, the Premium voucher of a later win); the app only did not tell the player. `run_config` takes a copy of the fields a win
changes when a run starts (`wg_snapshot`), and when a Classic run is won `on_run_end` takes the difference (`wg_collect`) and hands it to the
result screen. In upstream's order: the **achievement bars** on the top screen (the Classic win, the Golden voucher it unlocks, the unevolved-win
achievement, the ribbon milestones; one at a time, 500 ms in from the right edge, in place until 10 s after they began, 500 ms out, the achievement
sound at each, through the app's achievement bar queue (`achv_toast.h`); the art is upstream's `achv_bar` 9-slice, tier by score), the end card's line (A), then **one message per A** with the level-up
fanfare: what was unlocked (Endless Mode, Spliced Endless Mode, Mini Black Hole, Eviolite: "... has been unlocked."), each species that won Classic
for the first time ("X beat Classic Mode for the first time! You received 1x Egg Voucher Plus!"; the species and its starter's root, once each) and
the Premium voucher of a win that is not the first. Then the post-mortem or the title, as before. A game over is told none of it, and the
post-mortem's B comes back to the line without telling it again. The words are upstream's locale strings (`achv`, `battle`, `modifierType`, `voucher`);
the bar is at its art's own size with the 8 px pixel font (upstream draws it half size on a canvas six times larger than this screen).
Not here yet: the result screens' upstream strings (the line under the end card is still the stand-in). Sounds could not be checked in the emulator's screenshots: the code plays `se/achv` with each bar and `se/level_up_fanfare` with each
message, as the phases do. `game/tests`: `win_gains_test` (the real game-core: first win, second win by the same and by another
species, an evolved line, a fused Pikachu, duplicates, the ribbon milestones, an Endless or lost run, and invariants against the system data),
`result_gains_test` (the pages, the bars' easing and timing, the sounds, the box, the post-mortem's B) and `flowtest` (the app hands the
difference to the result screen).

**Trainer dialogue** (upstream: `EncounterPhase`, `TrainerVictoryPhase`, `CharSprite`, `showFieldOverlay`): `run_screen.c` turns `GC_EV_DIALOGUE` into `BEV_DIALOGUE`
(text from the locale key, speaker from the event's name argument, a portrait atlas only for the rivals). The speaker and the victory music's trainer
come from the events, not from the run: a win on a wave with no reward screen (a gym leader, the Champion) is played after the next wave has started. Before a fight the intro slides in with no message
(`BEV_INTRO_WILD` b=1), then the field darkens (0x424242, alpha .5, 500 ms; over the whole 400x240 top screen, the bands around the field included, `tests/field_overlay_test.c`), the portrait slides in (750 ms), the pages play with the name box at (12, -55)
on whichever screen shows the message, the portrait goes out and the field clears (250 ms), and then "X would like to battle!" follows. After a win the
defeated trainer slides back onto the platform (`BEV_TRAINER_SHOW`, 750 ms) and says its line. `@c{expression}` markers drive the portrait. Not done: the
"skip seen dialogue" setting. `runtest` checks the order of these events on every trainer wave; `trainer_render_test` the slide back.

**The rival's ending** (upstream: `GameOverPhase.handleGameOver`, `CharSprite`, `MessageUiHandler.showText`, `BattleMessageUiHandler.showNameText`;
[`char_sprite.c`](source/char_sprite.c), [`dialogue_view.c`](menus/dialogue_view.c), [`result_screen.c`](source/result_screen.c)). A Classic win
(`result_args.ending`, set by `on_run_end`) opens on the arena the last wave was fought in, in the black: the screen fades in over 500 ms, the rival
(images/character/rival_f, Ivy, as the player here is the male one, so `miscDialogue:ending`) slides in from the right edge of the field over 750 ms,
and her seven pages come one per A in the bottom screen's message box under a name box ("Ivy", upstream's `namebox` art); her expression changes
where the text says `@c{...}` (the new one fades in over the old in 250 ms); after the last A the screen fades out in 500 ms, she leaves under the
black (750 ms) and the end card fades in over 1 s before its line, as in EndCardPhase. The message box now understands `@c{variant}` (handed over
once with `msgbox_take_variant`), and a marker at the very start of a page fires on the timer's first tick, which shows no character, as upstream's
does (this also moves the first character of every message 20 ms later, as upstream). Differences from upstream: the dialogue text and name box are
on the bottom screen and the portrait on the top one (upstream has them in one field over the message window), the arena is drawn without its
battle zoom, the 10 s fade of the previous scene and the music fade are not done, no "skip seen dialogue" setting, and a female player's rival
(rival_m, `ending_female`) and the Endless ending ("Devs") are not built, as the app has no player gender and no Endless victory yet. `game/tests`:
`char_sprite_test` (the slide in and out, the expression fade, a second change in the middle of one, a missing atlas), `msgbox_test` (the real message
box: typing, pages, `@c` / `@d` / `@s` at the start and in the middle) and `result_gains_test` (the stages: fade, slide, pages, expressions, name box,
fade out, hide, end card fade, the line; no dialogue without text or on a defeat; the post-mortem's B comes back without her).

New Game goes through the **starter select** (`menus/starter.c`, hosted by `starter_host.c`): the species the dex says are caught,
a team of up to six within the Classic cost budget (10), Begin / Exit. What can be picked, what it costs and whether game-core
takes the team is game-core's own (`gc_starter_is_available`, `gc_starter_value`, `gc_starter_budget`, `gc_run_set_starters`),
glued in [`starter_data.c`](source/starter_data.c). The dex and the starter unlocks are game-core's `gc_system`, kept on the card
as `save/system.sav` by [`system_data.c`](source/system_data.c): read when the app first needs it, attached to each run, and
written with each save point of a run and when a run ends, only when it changed. A file that can't be read (damaged, or from a newer
version) is never overwritten: the player is told, starts with the defaults, and nothing is saved to it until it is removed. Backing
out of the starter select leaves the slot's old run as it was; it is cleared only once a team is confirmed. A developer's team in
`rundriver.txt` skips the screen and runs without system data, as before.

**Sprites that vanished on the starter select (lorenzo, 2026-11-08, "disappear seemingly at random").** Cause, as far as it can be known without a console: `mui_frame` remembered a failed texture load as "this image is missing" until `mui_unload_all`, and a load can fail for lack of room (the 32 MB linear heap is shared with the last run's battle graphics, still loaded when the starter select opens), so one failed load of an icon sheet blanked a generation's icons, and one failed load of the Pokemon picture blanked it for as long as the cursor rested there. Now the cache's rules are [`menus/img_cache.c`](menus/img_cache.c) (tested on the host by `img_cache_test` against fake loads): a key the pack lacks is still remembered as missing, a key the pack holds that did not load is not, it is tried again after 30 frames, then 60, 120... (up to 16 times the first wait), after giving back the icon sheets (`pokemon_icons_*`) no screen drew this frame, which reload when drawn; nothing else is ever freed to make room, so a frame pointer taken in a frame stays valid for that frame. The starter select also retries a Pokemon picture that failed (reclaiming icon sheets first; 400 ms, then 800, 1600, 3200; six tries), and `sh_open` drops the battle graphics (`images/pokemon/`, `trainer/`, `arenas/`, `battle_anims/`, `effects/`) before it opens. Not verified on a console: the cause is a hypothesis (no off-console way to fill the texture heap), the fix is the one that makes it self-healing either way. The frame clock is `mui_tick`; a screen that never calls it keeps the old no-retry, no-eviction behaviour.

The end of a run has a **post-mortem** (custom content, task C03): the run driver hands the raw battle events of every drain to
[`combat_observer.c`](source/combat_observer.c), which feeds custom-core's bounded history reducer (the last 5 turns, 64 events each),
and the result screen's A opens [`postmortem_screen.c`](source/postmortem_screen.c): how the run ended and the player's Pokemon that fell
last on the top screen, the last turns' hits, heals, HP losses, faints and switches on the bottom (LEFT/RIGHT turn, UP/DOWN scroll, A
continue, B back). It says what the battle log showed and no more: **who dealt a hit, with what move, and why HP was lost are not in the
events and are never guessed**, so the screen says "source not recorded". A turn that lost events says so and its totals read "at least". The
history is no longer lost when the app closes (C04): [`custom_store.c`](source/custom_store.c) keeps the last run's report with its
last turns, the id counters and the transaction ledger in one file, `save/custom.sav`, written once at the start of a run (the run's
durable uid) and once at its end (the report; before the run's slot is cleared). A file that can't be used (damaged, or from another
version) is never overwritten or removed: the result screen says why and nothing is stored until the player removes it. An ordinary run stores
the report with an unknown cause and inserts no Nemesis; a Classic or Classic (Bizarre) run (C10, below) can name the finishing enemy
(contracts sections 2.10 and 2.16).

The title screen has a **Nemesis Radar** (custom content, task C06): [`radar_screen.c`](source/radar_screen.c) lists the remembered enemies
of `custom.sav`, newest first, with a free Scout page for each (what the record remembers, "not recorded" for the rest). It is a read-only
look: it writes nothing, starts no rematch, spends nothing and says that Classic and Classic (Bizarre) runs offer rematches (C10). Only those
runs create records (only the ordinary wild Pokemon whose attack finished the team: bosses, trainers and fixed encounters are not kept, and the
result screen of such a run's defeat says "No enemy remembered: ..." with the reason, `cr_not_remembered_note`), so a fresh install shows an empty roster; [`mkcustom.c`](tests/mkcustom.c) writes a file with
records for the emulator (contracts section 2.12). Buttons only: the framework has no touch path for these screens.

There is a **capsule machine preview** (custom content, task C07): [`capsule_screen.c`](source/capsule_screen.c) over the pure
[`capsule_model.c`](source/capsule_model.c) plays a dual-screen capsule drop (top: up to 25 capsules fall from a chute, bounce, settle
and open; bottom: the knob, then the list of results) over a *fixed list of results it is given*. It is a debug / test preview, not a
purchase: normal play never opens it, it touches no wallet, profile, unlock or random number, and it is not connected to the gacha
until C09. Put `capsule=<1..25>` in `rundriver.txt` to open it before the title with that many fixed results. A pulls the knob, B or
START skips to the results, UP/DOWN scroll the list, A / B / START close it; a held button acts once (`ui_input_repeating`). No touch
(same reason as the Radar). Contracts section 2.13.

There is a **Capsule Machine** on the title (custom content, task C09; upstream reaches its gacha from the in-run menu, which only has Save and Quit so
far): [`gacha_screen.c`](source/gacha_screen.c) shows the three machines (LEFT/RIGHT) and their five options (UP/DOWN) with the real voucher
balances and egg count; an option the source refuses is greyed with the source's own words. A asks, the question opens on **No**, Yes buys. The
cost, the eggs given and the capacity are read from game-core by [`gacha_host.c`](source/gacha_host.c) (it pulls once per option on a scratch
profile), never from the labels. One accepted pull is one `profile_tx` transaction; the capsule screen (C07) then plays the committed result in
the source's display order and records it as shown. Opening the machine first finishes a purchase a restart left unfinished and shows eggs a
restart left unshown, once; neither pulls again. The result is eggs only: no species is marked caught, nothing hatches. A held button acts once;
no touch (same reason as the Radar). Contracts section 2.15.

Every **Classic** and **Classic (Bizarre)** run is a custom run (custom content, task C10; the Mode row of the run settings picks one, Bizarre after a Classic
win: it adds the JoJo trainers and the Pillar Men, plain Classic has the rematches only; Endless and Endless (Spliced) are ordinary runs). A custom run is a Classic run with the optional hooks of game-core's
[`gc/custom.h`](../game-core/include/gc/custom.h) installed and the controller [`custom_run.c`](source/custom_run.c) behind them, saved in its own slot list
(`csession_<n>.sav`: the run bytes and the run's custom state in one file, never readable as an ordinary session). At the windows of the frozen
schedule (waves 27, 77, 127 and 177) it may ask, before any combat, whether to fight a remembered Nemesis; Yes builds that enemy through game-core's
own enemy construction at the wave's ordinary level (no scaling, boosts, boss segments or change to what the player carries), No gives the ordinary
encounter. A win pays one regular voucher, once. A verified wild finisher from a double battle can be remembered on its own; only an ordinary single wild encounter can be offered; the defeat that makes a Nemesis is named only
when battle-core's own state names the attacker. An ordinary run never installs a hook. If `custom.sav` cannot be used a Bizarre run refuses to start and says so; a Classic run starts as an ordinary
run with a note that it has no rematches. Contracts section 2.16.

A Bizarre run's waves (lorenzo 2026-11-30; game-core's `bizarre` hook): Classic's fixed battles (the wave-5 Youngster, the rival, the evil team,
the Elite Four and the Champion) are plain wild waves. They do not roll the ordinary trainer or mystery encounter chance, because run-core treats those
waves as fixed and this change leaves run-core alone. Every trainer wave but the final one, gym waves and double trainers included, is a JoJo
character of that biome (no chance roll: `cc_jojo_deal`). A single character on a double trainer wave fights a single battle, and a gym wave's
character keeps the gym leader's rewards. With nobody of the biome left the wave is a wild one at the wave's level. D'Arby's rematch still takes
ordinary single trainer waves first. An Exp Share is given after each of waves 10, 20, 40 and 100, since no rival gives them, and Ivy's other two items with the first and the last (lorenzo 2026-12-01): the Super Exp Charm after wave 10 and the Tera Orb after wave 100, and a win goes
straight to the end card without Ivy's ending. Wave 195 (the last rival's) stays a trainer wave and is DIO Over Heaven's fight (lorenzo's spec 2026-11-30, `cr_jojo_team` of
"dioheaven", marked dealt like the Pillar Men; a wild wave if the app declines). His custom passive Over Heaven (battle-core
`PR_CUSTOM_PASSIVE_OVER_HEAVEN`): he starts single with Dialga-Origin and Ultra Necrozma; on his side's second faint (`PR_OVER_HEAVEN_FAINTS`)
`OverHeavenPhase` makes the battle a double, he slides in and says his second line (`cc_jojo_char.line2`), slides out, and sends out his next
two in party order (shiny Yveltal and shiny Xerneas); each later faint is replaced in party order (Giratina-Origin, then Arceus). A member's
`shields` (0..4) make it a boss with that many shields (boss segments = shields + 1). The party is fully healed after the win. (since 2026-12-01 the heal is read from his team's passive on the field, so a battle reloaded from its wave-start save heals too). A JoJo character on a gym, Elite Four, Champion or rival wave is not that trainer (lorenzo 2026-12-01): no trainer voucher unlock (so no Gym Leader, Elite Four or Champion achievement progress) and Run History names him instead of "Rival" (`gc_custom_trainer_named`). His music is
`custom/dioheaven`, else DIO's `custom/dio`; his sprite is `images/trainer/custom/dioheaven`.

Stand-ins in the run flow (listed in [`run_screen.h`](include/run_screen.h)): the starters of a run with no starter select (the host
tests' later runs) are a random team, reward names are the item key in words, evolution is automatic, a
mystery encounter is a message and its first usable option. The words on the game over and clear screens, and the
slot list's messages ("The save is damaged...", "Made by a newer version of the game.") are plain English, not upstream's
strings. Seeing the ending screens without playing 200 waves: `game/tests/mkfixture.c` writes a run one turn from the end.

## Build and run
From the repo root (the whole repo is mounted because the game links the cores):

```
docker run --rm -v "$PWD":/src -w /src/game devkitpro/devkitarm make
```

That gives `game/pokerogue.3dsx`. It needs the packs (`gfx.pak`, `data.pak`, `font.pak`; `snd.pak`
for sound effects, `bgm.pak` for music) in `sdmc:/3ds/pokerogue/`, built with [`assets-pipeline/`](../assets-pipeline/). Without
them it shows a message saying so.

In the emulator rig ([`tools/azahar-libretro/`](../tools/azahar-libretro/)), put the packs in
`DIR/Azahar/sdmc/3ds/pokerogue/` and run
`lr-run azahar_libretro.so game/pokerogue.3dsx DIR frames=700 shot=620:out.png press=640:a`.

Controls: upstream's gamepad layout by button position. A = ACTION, B = CANCEL, START = MENU,
SELECT = STATS, Y = CYCLE_NATURE, X = CYCLE_TERA, L = CYCLE_FORM, R = CYCLE_SHINY,
ZL = CYCLE_GENDER, ZR = CYCLE_ABILITY. START + SELECT together quits.

On the battle screen (`battle_view.c`) X and Y are the port's own hotkeys (lorenzo, 2026-11-16), taken before the screen's other keys, in every mode:
**X** changes what the bottom screen shows (the debug view, which is the screen as it was, with the strip and the debug rows; the standard one, the
strip alone until its larger "what will you do" design is made; the **Field** one, upstream's arena flyout as a panel: [`field_panel.c`](source/field_panel.c) lists "Active Battle Effects" in three columns, Player / Field / Enemy, the weather and terrain with their turns left, then the tags of each side, `fp_snapshot` taking a copy of the arena each time `run_screen.c`'s screen settles and `bv_set_field_view(fp_draw)` in `main.c` drawing it; hidden over the doubles target choice), and under the arena upstream's battle flyout for each foe on the field: its name and four cells, the moves it has been seen to use as "Move  PP left/PP" and "???" for the rest; the engine has no move-used event, so `field_panel_state.c` reads the foe's PP used at each settle, keeps a move listed once its PP used was above 0 and forgets the lists at each new wave (`fp_new_battle`), **Y** steps the game speed Slow, Normal, Fast, Turbo and round (`bv_set_speed_hook`,
wired in `main.c`). The speed lasts for the session and the run settings screen opens on it. Both labels are on the bottom screen, right side;
a held key changes once. L and R switch the item bar there, as before. Name entry and the football game keep their own use of X and Y.

Holding SELECT shows the battle's stat changes, and a Yes / No box over the battle ("Will you switch?" at a wild battle's start, the evolve, release and
IV scan questions) passes it on to the screen under it (`ui_input_below`, `ui_widgets.c`), as upstream's info button works in Mode.CONFIRM; the release
reaches every screen of the stack already. A plain option list keeps SELECT to itself. `tests/confirm_stats_test.c` checks the box, and
`tests/confirm_stats_plant.sh` changes it 8 ways, each of which the test catches; the 4 lines of `ui_input_below` in `ui.c` are compiled by the 3DS build
only (no host test links `ui.c`).

The foe item bar (top screen, under the command strip) lists the enemy's tokens and the held items of the Pokemon **on the field**, as upstream's ModifierBar does (`isIconVisible`: a held item shows while
its holder is out), so a rival's benched team is not on it (`run_foe_items.h`, `tests/foe_items_test.c`, `tests/foe_items_plant.sh`). In a double battle each held item also has its holder's party icon
beside it (0.75 scale, the item's own; lorenzo, 2026-12-02: "the smallest pokemon sprite available", not over the item), drawn as the foe looks on the field, so a disguise shows its disguise's icon; every cell
is 24 px wider while any item has a holder. `tests/persistent_item_bar_test.c` and `tests/foe_bar_plant.sh` check the drawing; `runtest` checks that a double battle's bar names exactly its held items' holders.

## Screens
Upstream draws everything on one 320x180 canvas. Here:
- **Top screen (400x240)**: the battle field at 1:1, centred (the field and its info boxes), and upstream's message / command / fight strip over its last 48 rows (`draw_bottom(true)`, drawn through `UI_TOP_CANVAS_UI`, where upstream puts it; it covers the lower part of the player's Pokemon as upstream's does).
- **Window style**: `GM_DEFAULT_WINDOW_STYLE` (`ui_widgets.h`) is 5, the grey windows of the reference screenshots (lorenzo, 2026-10-12); upstream's own default is 1 (red). `main.c` hands it to the menus (`mui_set_window_style`), so every window uses the same style. Change the one constant to go back.
- **Bottom screen (320x240)**: upstream's `ui` container, bottom-aligned, so the message and
  command strip (upstream y -48..0) is the last 48 rows. Full-screen menus (party, summary,
  starter select...) use `UI_BOTTOM_CANVAS`: a whole 320x180 canvas, centred.

Every position in the code is upstream's own number in one of these spaces (see `ui_space` in
[`include/ui.h`](include/ui.h)), so layouts can be copied from upstream's handlers directly.

## Music
The app plays upstream's music from `bgm.pak` (built from the player's own copy of the assets, never in Git). Without the pack, or
without the DSP firmware (`sdmc:/3ds/dspfirm.cdc` on a console), it is silent and nothing else changes. Azahar's HLE audio also wants
that file to exist; any bytes will do for the emulator.

- **Which track**: `source/bgm_choose.c`, pure, so the host test can check every answer. Ported from upstream (`8555c08`):
  `Battle.getBgmOverride` (trainers' encounter and battle music, the Classic end waves, legendary / sub-legendary / mythical / Paradox wild
  Pokemon, wave 1-4's `battle_wild`, the final boss), the biome's music (`Arena.bgm`) and the title date rule
  (`winter_title` from December to January 15). The trainer table (`gen/gm_bgm_data.c`) is generated from upstream's `trainerConfigs`
  by `tools/dump-bgm.test.ts` (`tools/redump-bgm.sh <upstream dir>`).
- **Playing it**: `source/bgm_player.c` (`bgm_play` does nothing for the track already playing, as upstream's `playBgm`; a track the
  pack lacks leaves silence; `bgm_fade_out`) over `snd.c`; the loop point is the pack's, which is upstream's.
- **When**: `source/bgm.c`, called where upstream changes the music: the title and starter select screens as they come up, a new wave at
  black (the old music goes down with the screen when the track changes), a trainer's first Pokemon sent out (encounter music gives way
  to battle music), the trainer's defeat (its class's victory music; a JoJo character with his own theme keeps it playing until the wave is left, lorenzo 2026-12-01) and the end of a run (a fade of 10 s after a win, 5 s after a loss). A
  track starts with a few SD card reads on the main thread, so it is only ever started at black or between two screen events, never
  while an animation plays.
- **Checked**: `make -C game/tests bgmtest && game/tests/build/bgmtest [BGM_TRACKS=<one track name per line>]` compares the chooser with
  what upstream's own `getBgmOverride` answered for every wave, species and form, trainer and variant (`tests/bgm_expected.c`,
  generated), then runs the player and the scene calls over a fake DSP (`tests/snd_fake.c`). `runtest` runs the real scene calls in
  every run and fails when a scene starts with other music than the chooser gives, a command is asked with the wrong music playing, a
  trainer's reward screen is not under its victory music, or a track starts while a battle animation plays.

## Framework (for anyone writing a screen)
| Header | What it is |
|---|---|
| [`ui.h`](include/ui.h) | The screen stack (`ui_set` / `ui_push` / `ui_pop`, upstream's setMode / setOverlayMode / revertMode), buttons (upstream's `Button` enum, 250 ms repeat), game time and one-shot timers (`ui_after`), fades, sounds (`ui_play_select`, `ui_play_sound("se/hit")`), drawing spaces (`ui_space`). A screen is a `ui_screen` with `enter/leave/resume/input/update/draw` callbacks. |
| [`ui_text.h`](include/ui_text.h) | Upstream's `TextStyle`s (`TS_MESSAGE`, `TS_WINDOW`, `TS_BATTLE_INFO`, `TS_PARTY`...) with their fonts, sizes, colours and shadows, and Phaser's text layout: baselines and line heights measured from Chromium, `lineSpacing`, word wrap, alignment, typing (`chars`). Pass upstream's `addTextObject` position and style. |
| [`i18n.h`](include/i18n.h) | `i18n_t(out, n, "battle:useMove", "pokemonNameWithAffix", name, ..., NULL)` over the locale JSON in data.pak: namespaces, `{{vars}}`, `$t()` nesting, `_context` and `_one/_other` plurals, fallback to English. Name helpers for species, moves, abilities, types, stats. |
| [`ui_widgets.h`](include/ui_widgets.h) | Images from gfx.pak by upstream key (`img_draw("images/ui/cursor", NULL, x, y, 0.5, 0.5)`, animation frames), `ui_window` (addWindow's 9-slice), `ui_cursor`, `msgbox` (typing, `$` pages, prompt arrow, `@d`/`@s`), `optlist` (OptionSelectUiHandler), `ui_push_options` and `ui_push_confirm` overlays. |
| [`tween.h`](include/tween.h) | Phaser's easing functions and a small tween. |
| [`battle_view.h`](include/battle_view.h) | The battle screen: `bv_begin`, `bv_play(events)`, `bv_ask_command`. |
| [`battle_events.h`](include/battle_events.h) | battle-core's turn events as battle screen events, with their text rendered from data.pak (`pr_msg_format`). Catches up at the end of a turn on anything battle-core doesn't emit yet (HP, faints), while the battle goes on. |
| [`battle_anim.h`](include/battle_anim.h) | Upstream's battle animation player (`BattleAnim` in `battle-anims.ts`): move, common and charge animations from data.pak, their graphic cells, Pokemon copies, backgrounds, sounds, layers. `ba_preload_move` at battle start. |
| [`party_screen.h`](include/party_screen.h) | `menus/`' party and summary screens as an overlay on the bottom screen, filled from battle-core's party: `ps_open(bt, PS_SWITCH or PS_FAINT_SWITCH, on_pick)`. |
| [`ball_menu.h`](include/ball_menu.h) | Upstream's `BallUiHandler`: the Poke Ball list with counts, `ball_menu_open(counts, on_pick)`. |
| [`run_screen.h`](include/run_screen.h) | The run driver: owns the `gc_run`, turns its events into battle screen events and its screens (command, switch, learn a move, evolve, rewards, biome, game over) into the menus the game has, and gives each answer to `gc_run_choose`. `rs_start(&cfg)` boots a run. |
| [`combat_observer.h`](include/combat_observer.h) | The custom content's view of a run: `co_observe` takes the raw WAVE / TURN / BATTLE events of one drain (once, from `run_screen.c`'s `drain()`), gives each battle range to the reducer as a batch, and `co_finish` captures a report that owns its data. Never changes the run. |
| [`postmortem_screen.h`](include/postmortem_screen.h) | The post-mortem screen over that report, opened from the result screen. |
| [`char_sprite.h`](include/char_sprite.h), [`dialogue_view.h`](include/dialogue_view.h) | The character portrait that slides in while someone talks (`chs_show` / `chs_set_variant` / `chs_hide`, upstream's `CharSprite`) and the dialogue's name box (`dv_namebox`); used by the rival's ending on the result screen. |
| [`win_gains.h`](include/win_gains.h), [`toast_view.h`](include/toast_view.h), [`achv_toast.h`](include/achv_toast.h) | What a Classic win gave (`wg_snapshot` at a run's start, `wg_collect` at its end, `wg_toast_of` / `wg_message_of` for the words), upstream's achievement bar drawn on the top screen, and the queue that tells every achievement and voucher with it (`atoast_push`, `atoast_push_achv`; `ui_tick` updates and draws it). |
| [`radar_screen.h`](include/radar_screen.h) | The Nemesis Radar (C06): `radar_open` copies a roster and an optional schedule and shows the list and Scout pages. Read-only. `radar_assets.h` is its bridge to the menus layer (species types, icons, sprites, move and nature names). |
| [`capsule_model.h`](include/capsule_model.h), [`capsule_screen.h`](include/capsule_screen.h) | The capsule machine preview (C07): `capsule_model` is the pure motion and timeline (fixed 8 ms steps, dt in ms, clamped; settled by 1.5 s at the latest); `capsule_screen_open` plays it over an immutable `cap_fixture` and calls `on_settled` once and `on_exit` once from the player's input. |
| [`gacha_host.h`](include/gacha_host.h), [`gacha_screen.h`](include/gacha_screen.h) | The capsule machine (C09): `gacha_host` reads the option table from game-core, decides what can be bought, runs ONE purchase through `profile_tx` (busy while another is unfinished or unshown), builds the capsule fixture in the source's display order and records eggs as shown; `gacha_screen_open` is the menu (machine, option, question defaulting to No) and opens the capsule screen on the committed result. |
| [`profile_tx.h`](include/profile_tx.h) | The profile transaction owner (C08; C09 added the shown-eggs mark `ptx_unrevealed` / `ptx_mark_revealed`): a voucher-to-egg pull (`ptx_begin_pull` / `ptx_execute`) or a Nemesis reward claim (`ptx_begin_claim`) commits through ONE write-ahead envelope (`save/ptx.sav`: candidate profile bytes, gacha scene RNG, immutable result) and is rolled forward to `system.sav` and `custom.sav`; a retry or restart returns the same result and never pulls twice. `ptx_boot()` runs in `app_start`. |
| [`custom_store.h`](include/custom_store.h) | The custom content file on the SD card (`save/custom.sav`): `cs_begin_run` hands the observer a durable run uid (written first), `cs_commit` stores a finished run's report as one idempotent transaction, and a file it can't use is left exactly as it is. |
| [`custom_run.h`](include/custom_run.h) | The live rematch of a custom run (C10): `cr_begin` / `cr_load` / `cr_save` / `cr_clear` for the custom slot, `cr_on_screen` / `cr_on_run_end` for the run driver, the offer's species and message for the screen, `cr_settle_owed` at boot (a win whose voucher a crash left unclaimed). The hooks, the roster changes (each one `cs_txn`) and the voucher (`profile_tx`) are inside. |
| [`gen/gm_enum_names.h`](gen/gm_enum_names.h) | Names of battle-core's enums (`gm_enum_camel(GM_E_SPECIES_ID, id, ...)` gives upstream's i18n key). Regenerate with `python3 game/tools/gen_enum_names.py` when battle-core's enums change. |

New screens go in their own source files; `menus/` (party, summary, starter select, reward
select, learn move, biome map) is picked up by the Makefile when it exists.

## PC check
`game/tests/` builds on the PC against the cores. **The run driver** (`run_screen.c` and the converter) plays whole
runs against a fake battle screen and menus that check every screen event against a model of what the real screen
would show:
```
make -C game/tests runtest && game/tests/build/runtest 1000      # runs, then optionally the first run number
RUNTEST_VERBOSE=1 game/tests/build/runtest 200                    # each violation with its trail of screen events
```
It exits 1 on a violation, a Pokemon the converter could not find, a screen that doesn't match the run at a command,
a stuck driver or a run that stops making progress. It does not show how anything looks.
`RUNTEST_SYS=1` (or `all`: every starter unlocked) gives the runs system data, as the app does, and with `RUNTEST_SAVE` every save
point serializes it and loads it back.

**The starter select and the system data** have host tests of their own (`make -C game/tests <name> && game/tests/build/<name>`):
`startertest` (the model: every button, the cursor, the team and the cost), `starter_data_test` (the system file on the card, and the
list, panel and team against game-core's own functions, with a fuzz of random systems), `starter_ui_test` (the screen over a fake
drawing layer, with the host that hands the team to the app), and `flowtest` (New Game, Continue and Load around it).
CI runs all of them with `game/tests/run_host_tests.sh` (the `game-tests` job): the targets that need nothing outside the repo, and
`runtest` for 10000 runs and for 100 with system data and saves. Not in CI: `evtest` and `switchtest` (need upstream's `locales/en`),
`startertest` (compares against an upstream checkout), `animtest` and `anim_details_test` (need libjansson and upstream's animation
files), `mkfixture` (a tool) and `observer_mutations.py` (about 6 minutes).

**The combat observer and the post-mortem** (custom content, C03): `runtest` also checks, at the end of every run, that the combat report is
there, matches the run (outcome, wave, biome), holds a history custom-core accepts, and that no real event was refused, dropped, lost or
counted twice (its battle ranges must equal the ones the screen played). Their own tests, on literal fixtures:
```
make -C game/tests observer_test && game/tests/build/observer_test        # the observer + reducer: drains, switches, faints, overflow, replay/skip...
make -C game/tests postmortem_test && game/tests/build/postmortem_test    # the screen's words, pages, buttons, and the result screen's flow into it
make -C game/tests win_gains_test && game/tests/build/win_gains_test      # what a Classic win gave, over the real game-core
make -C game/tests result_gains_test && game/tests/build/result_gains_test # the result screen's bars, messages, sounds and the rival's ending
make -C game/tests char_sprite_test && game/tests/build/char_sprite_test    # the portrait's slide and expression fade
make -C game/tests msgbox_test && game/tests/build/msgbox_test              # the message box: typing, pages, @c / @d / @s markers
python3 game/tests/observer_mutations.py                                  # one-line mutations of the wiring and the screen; every one must make a test fail
```

**The custom store** (C04): `store_test` runs `custom_store.c` over the real `save.c` in a temporary folder (new install, restart, backup
fallback, every kind of unusable file left byte for byte as it was, a write that fails at each step of `save_write`, a replayed commit,
budgets); `flowtest` checks it through the app's flow (the file is created at a run's start, one report is stored at its end, the same
end twice stores nothing, a refusing card is told and retried once, an unusable file is reported). The pure codec and transaction are in
`custom-core` (`make -C custom-core test`).
```
make -C game/tests store_test && game/tests/build/store_test
```
`flowtest` checks that the result screen is given the report of the run that ended (and none after a new run starts).

**The live rematch** (C10): `custom_run_test` drives `custom_run.c` and game-core's real hooks with a mini driver over the real `save.c`, `custom_store.c`
and `profile_tx.c` in a temporary folder: real defeats that must create a Nemesis (and the ones that must not), the finisher gate, the four windows
and every way to skip them, accept / decline, the rematch matrix (won, lost, caught, fled; reload before and after the offer, accept, victory,
defeat and reward), the real enemy checked against the generated one and a control, five exact identity fixtures, saves (older, damaged,
mismatched, custom bytes as an ordinary session and the reverse) and a crash at every write of the reward. `runtest` has `RUNTEST_CUSTOM=1|strong`
(custom runs with offers and wins end to end through the real `run_screen.c`; `strong` makes the party win the rematch) and `RUNTEST_SAVE=resume`.
`flowtest` checks the title entries. `custom_run_mutations.py` removes the hook, the duplicate-grant guard, the gates and the reconcile rules one line
at a time; every mutation must make a test fail (the two documented exceptions are listed by the script).
```
make -C game/tests custom_run_test && game/tests/build/custom_run_test [extra seeds]
python3 game/tests/custom_run_mutations.py [mutation numbers]
RUNTEST_CUSTOM=strong game/tests/build/runtest 200 0
```

**The Nemesis Radar** (C06): `radar_test` runs `radar_screen.c` over custom-core's real validators with a fake drawing layer (every drawn
line must be on its screen, in a readable style, and free of words that offer a fight, an invasion or a purchase), plus a seeded fuzz of
button presses; `flowtest` checks the title entry (an unusable file is explained and left untouched, an absent file is not created,
a refused open is not silent, leaving returns to the title).
```
make -C game/tests radar_test && game/tests/build/radar_test [fuzz sessions]
python3 game/tests/radar_mutations.py     # one-line mutations of the screen and its hook; every one must make a test fail
make -C game/tests mkcustom && (cd some/folder && /path/to/build/mkcustom few|full|empty|junk|future)   # a custom.sav for the emulator
```

**The capsule preview** (C07): `capsule_test` runs the model and the screen with a fake drawing layer (every line on screen and
readable, no word that offers a purchase, unlock or currency, capsule rectangles inside the field) plus a seeded fuzz of buttons and
frame times; `flowtest` checks the debug entry (`capsule=7` opens the preview before the title, leaving it is the title, 26 / 0 / -3 are
ignored).
```
make -C game/tests capsule_test && game/tests/build/capsule_test [fuzz sessions]
python3 game/tests/capsule_mutations.py   # one-line mutations of the model, the screen and the debug entry; every one must make a test fail
```

**The profile transactions** (C08): `profile_tx_test` runs `profile_tx.c` over game-core's real gacha and the real `save.c` with a fault-injecting
layer under every file: a power cut or a failed write at every write of a pull, a claim and a refusal, and a seeded fuzz; after each, the card
holds exactly one coherent state and a retry ends in the clean run's result.
```
make -C game/tests profile_tx_test && game/tests/build/profile_tx_test [fuzz scenarios]
python3 game/tests/profile_tx_mutations.py   # one-line mutations of profile_tx.c and its hooks; every one must make a test fail
```

**The capsule machine** (C09): `gacha_host_test` checks the option table and the screen's "can be bought / refused with key" against game-core's own
answer over a grid of edge states, every machine x option against a direct `gc_system_gacha_pull` on the same inputs, refusals (they write nothing),
no second purchase, and a power cut and a failed write at every write of a purchase and of its shown-mark. `gacha_screen_test` drives the real menu and
the real capsule screen with buttons over a fake drawing layer (the question's default, held buttons, stale input, refusal rows, restarts at every
write, a seeded fuzz of buttons, frame times, held buttons, cuts and restarts, and that every frame of the machine and of the capsule screen ticks the menus' image clock, `gv_tick`: the image cache tries a load that failed for lack of room again only as that clock runs, so a screen that never ticked it (these two did not, found 2026-12-01 after lorenzo saw machine sprites fail to load now and then) kept one failed sprite blank for as long as it was open; `img_cache_test` shows that rule). They share `gacha_test_common.h`.
```
make -C game/tests gacha_host_test gacha_screen_test && game/tests/build/gacha_host_test [states] && game/tests/build/gacha_screen_test [fuzz steps]
python3 game/tests/gacha_mutations.py   # one-line mutations of the machine; every one must make one of the two tests fail
```

The single-turn converter tests use `tests/battle_setup.c`, a test-only fixture that builds a battle-core battle by hand
(the app no longer has it). `game/tests/` prints each turn's events with their English text (needs upstream's
`locales/en`):
```
make -C game/tests && game/tests/build/evtest path/to/pokerogue/locales/en 2
```

Switching through the fixture battle (a switch turn, then faint switches until the party is
out; exits 0 when the level 80 enemy wins, as it should):
```
make -C game/tests build/switchtest && game/tests/build/switchtest path/to/pokerogue/locales/en
```

The animation player runs on the PC over every upstream animation file (all moves from both
sides, the common and charge animations), with ASan, and prints how long each one takes (needs
upstream's assets checkout and libjansson):
```
make -C game/tests animtest && game/tests/build/animtest path/to/pokerogue-assets
```

## Checked against upstream
- Text metrics: Phaser 3.90's `MeasureText` in Chromium for both fonts at every size used (ascent,
  descent, line pitch; the message box's is 14.83 px). The baked fonts' ascents match except
  pkmnems at 8 px (PIL 12, Chromium 11), corrected in the tables.
- Layout numbers from upstream `8555c08`: message and command windows, the fight menu and move
  info, both info boxes (name, level, HP bar and numbers, EXP bar, types, status), sprite anchors.
- A boss's info box (`EnemyBattleInfo.updateBossSegments` / `updateBossSegmentDividers`, `Pokemon.showInfo`): the wide
  `pbinfo_enemy_boss`, its 86 px HP bar and label, one divider per segment but the first (white while the shield is up, dark
  once broken) and the 246 px slide. Transcribed from the pinned source, not run against upstream: the numbers are constants
  there; `tests/boss_panel_test.c` holds them. The shields come from battle-core's own `boss_segment_index` through
  `BEV_BOSS_SHIELD` (`tests/boss_shield_events_test.c`, `runtest`). There is no "BOSS" text in upstream's box; the wide box and
  the divided bar are what marks a boss.
- The final boss' second phase (`BattleScene.initFinalBossPhaseTwo`): Eternatus becomes Eternamax and the fight turns into a double
  with one foe. Battle-core's `ToggleDoublePositionPhase` for it says so (`PR_EV_DOUBLE_START`, from that queued phase only) and the
  screen takes `BEV_DOUBLES`: the lead slides to `FieldPosition.LEFT` (-32, -8) over 500 ms, both player boxes take their doubles
  places and the ally the next `BEV_SUMMON` sends out stands at RIGHT (+32, 0). Only the player's side changes (`player_doubles()`
  in `battle_view.c`); the one boss keeps its place and its single-layout box, as upstream, which repositions no enemy there. Before
  this the layout was fixed at `bv_begin` (`setup.doubles`), so the ally stood on the lead with its box on the lead's: two Pokemon
  overlapping and one HP bar. `tests/final_boss_double_layout_test.c`, `tests/final_boss_double_events_test.c` (real battle-core
  wave-200 fights). Positions are transcribed from the pinned source, not seen on a screen or run against upstream.
- A lone Pokemon of the player's in a double battle (lorenzo, 2026-11-15): when only one of the player's Pokemon is on the field and no
  other can come in (the battle began that way, or the partner fainted with nobody on the bench), it stands at `FieldPosition.CENTER`
  (0, 0) with the single battle's HP box, not on its column with the mini box. Upstream does this inside the faint (`FaintPhase` queues
  `ToggleDoublePositionPhase(true)`, a 500 ms tween that also swaps party slots 0 and 1 when the survivor was in slot 1); lorenzo wants
  it when the turn is over, so battle-core says where upstream moves it (`PR_EV_FIELD_CENTER`, presentation only: no state or RNG
  changes; id 1 is `SummonPhase.summon`'s own `setFieldPosition`, before the send-out) and the converter holds the move to the end of
  the batch (`BEV_PLAYER_CENTRE`). A partner coming back before the end cancels it; the way back to two columns is not held. A mid-turn
  `BEV_FIELD_SWAP` is invisible while the pair is in two columns (`B.flipped`). `tests/lone_player_layout_test.c`,
  `tests/lone_player_events_test.c`, and `runtest` (a double with one able Pokemon never asks a command in the columns). Not seen
  on a console.
- "Will you switch?" (CheckSwitchPhase): the Yes / No opens under the question itself. Other text can be written after the question in the
  same drain (the biome's weather, a level cap line); `run_screen.c` remembers the question and, when it is not the last text written,
  shows it again (callbackDelay 1 ms) before the Yes / No (lorenzo, 2026-11-15: "it started to snow   Yes / No"). `runtest` checks the
  last text written when a CHECK_SWITCH confirm opens (489 violations in 5000 runs without the fix, 0 with it).
- Timings: encounter slide 2000 ms, info boxes 1000 ms in and 500 ms out, HP bar
  `clamp(|dHP| x 5, 250, 5000)` ms, damage blink 6 x 100 ms, 20 ms per character, 1500 ms message
  wait, fades 250 / 100 / 250 ms.
- Checked by eye in Azahar screenshots, not pixel-diffed against upstream yet.

## Current scope and remaining work

The [root README](../README.md) summarizes additions through 2026-10-25 and links
all changes since its previous update. Starter moves/natures/shiny tiers, candy
purchases, Pokérus, eggs and hatch presentation, evolution choices, doubles, stat
inspection, final-blow reports and Nemesis integration have landed; the former
"Not done yet" list described an older app and is superseded.

Starter filtering/sorting and JoJo Custom Run integration have also landed.
Remaining work includes the full Pokédex interface,
complete Daily/Endless/Challenge entry flows, online/cloud features, broader
mystery-encounter presentation and full music/animation acceptance. Core support
for a mechanic does not establish complete app presentation. Real-console pack
loading, audio and save-write costs need their own measurements. Existing saves
are not retrospectively back-filled into profile records.

Battle mechanics and wide-level completion are tracked in the
[battle-core checklist](../battle-core/COMPLETION-CHECKLIST.md). Historical
screenshots and bounded source comparisons above retain their original scope;
they do not certify every current screen or full-game parity.

The ARM main thread reserves 512 KiB explicitly through libctru's startup stack
override. The real-command guard-page regression and built-ELF checks are described
in [STACK-CRASH-VALIDATION.md](STACK-CRASH-VALIDATION.md). Keep these checks when
changing startup or the Windows builder payload.

- **Field zoom**: the top screen is 400x240 around upstream's 320x180 field, so `battle_view.c` draws the field container (platforms, Pokemon, trainers, animations) `FIELD_ZOOM` = 1.2 times bigger about the arena's bottom centre (1.1 in doubles), under which the border is drawn first so it reaches the screen's edges. In doubles the foes stand 36 and 44 px higher so the player's two 42 px boxes no longer cover them (`battle_stat_panels_test` checks it). Both constants were chosen without a screenshot: tune them on the console.
- **Animations hide the battler they belong to** (2026-12-01, lorenzo: "the sprite of the pokemon on the right gets removed whenever there's a weather effect on screen"): `battle_anim.c` hides the real sprites of an animation's user and target from its first frame and draws copies in their place; `battle_view.c`'s `draw_sprite` asked `ba_hidden` about battler 0 for every player's Pokemon and battler 2 for every foe, so in a double battle the second column went with the first. The weather's animation (user = target = the first active Pokemon, `default_battler` in battle-core) therefore hid the player's right-hand Pokemon too, with no copy to stand in; a second-column user kept its real sprite beside its own copy. It now asks about the sprite's own battler (`field_of`). `tests/anim_hide_test.c` runs the real `draw_field` with `ba_hidden` set per battler (60 checks: nothing hidden, each battler alone, user and target in different columns, a single battle) and `tests/anim_hide_plant.sh` (9 planted bugs). Not checked on a console, and the weather animations' own frames are not in this checkout, so whether the left-hand Pokemon's copy shows through them is not known here.

## Achievements (custom content)

A list of custom achievements with rewards, from one Egg Voucher up to a legendary egg or an egg with a guaranteed tier-3 shiny (lorenzo, 2026-10-25; the full proposal of 100 is built in groups, one PR each). Group A, the 30 about the JoJo challengers (one for each of the 17, the Part sets, 5/10/17 different ones, 3 in one run, 100 battles, a clean win), is in; the 17 characters added on 2026-11-15 (Caesar to Giorno) have a "Defeat" achievement each, ids 100..116, appended after the older ones because a profile keeps achievements by id. The "different ones" counts (5, 10, a new "Twenty Faces" with id 117 and one Premium voucher, and every one) count the whole table, so "Every Face" now asks for all 34. The Part sets hold every challenger of their Part, the second batch included (Battle Tendency 6, Stardust Crusaders 8, Diamond Is Unbreakable 5, Golden Wind 7, Stone Ocean 3, Steel Ball Run 5: the six Parts together are the 34), with the rewards unchanged; a profile that already has an achievement keeps it, since the flags are saved by id and nothing clears one. "Hat Trick", "Hundred Duels" and "Untouched" are unchanged. Each of the 34 characters also has a "Flawless X" (ids 118..151, two regular vouchers: beat that character with none of your Pokemon fainting in that battle, the same test as "Untouched"; the profile keeps which characters were beaten clean in `jojo_clean_mask` and `jojo_clean_mask_hi`, saved after the other achievement fields so an older profile loads with none, which means a character beaten clean before this existed does not count until it is beaten clean again). The list is in `gc_achv_order`, not in id order, and since 2026-11-23 (lorenzo: "wrongly grouped", chosen on a decision card: by Part, with titles) it goes by Part: Part 1 (Jonathan) to Part 9 (Jodio), each with its challengers in table order, a "Defeat X" and its "Flawless X" side by side, then D'Arby (Part 3) and Jobin (Part 8), who are encounters and not challengers, then the Part's sets; then "Every Part" (the counts and feats), then the runs, the collection, the eggs, the trainers and the football ones. `gc_achv_section` / `gc_achv_section_name` give each position its title and `gc_achv_character` the challenger an achievement is about (for the screen's sprite); the Part of each challenger is the Part set's own mask (`SET_P2`..`SET_P8`) plus Jonathan and Jodio, who have no set, and `achv_test` holds the canon by hand. Ids never move. Bizarre runs only: the challengers appear in no other run. Since 2026-11-23 (lorenzo) Stardust Crusaders also asks for D'Arby the Gambler (nine members) and a new "JoJolion" set (id 168, one Plus voucher: the author's pick) asks for Tooru and Jobin; D'Arby and Jobin each count once beaten at either of their two ways (D'Arby: his game or the rematch fight; Jobin: the beetle duel or his team after he catches the player cheating), and Josuke "Gappy" Higashikata joins JoJolion when he is ported. A profile that already has Stardust Crusaders keeps it. The challengers after Okuyasu take their pairs from id 169 (GC_ACHV_JOJO5_FIRST). Howler (lorenzo 2026-11-30, Part 9 with Jodio) takes 184, 185 (GC_ACHV_JOJO6_FIRST), after the Phantom Blood set (183). Cioccolata & Secco (lorenzo 2026-11-30, a double battle, Golden Wind) take 186, 187. "The JoJoLands" (188, lorenzo 2026-11-30) is the Part 9 set: Jodio and Howler (Dragona to follow); it shows `images/achv/part9` once that logo is on the card. Oingo & Boingo (lorenzo 2026-11-30, a double battle in the Jungle, Stardust Crusaders) take 189, 190 (GC_ACHV_JOJO7_FIRST); Stardust Crusaders now asks for them too (ten members), and "Every Face" for all 50. DIO Over Heaven (lorenzo 2026-11-30, the Bizarre run's wave-195 boss) takes 191, 192 ("Dethroned Over Heaven", "Untouched by the Overwrite", the normal and Flawless rewards); he is listed under Part 3 but is no member of its set, and "Every Face" asks for all 51. Blackmore (lorenzo 2026-12-01, Steel Ball Run, the Lake, rain for his whole fight like Howler's fog) takes 193, 194 ("End of the Rainbow", "Between the Raindrops"); Steel Ball Run now asks for him too, and "Every Face" for all 52. Tarkus & Bruford (lorenzo 2026-12-01, a double battle in the Graveyard, Phantom Blood) take 195, 196 ("Dark Knights Laid to Rest", "Untouched by Blade and Chain"); Phantom Blood now asks for them too (three), and "Every Face" for all 53. Akira Otoishi (lorenzo 2026-12-02, the Metropolis, Diamond Is Unbreakable) takes 197, 198 ("Cut the Power Chord", "Unplugged & Untouched") and Will A. Zeppeli (the Grass, Phantom Blood) 199, 200 ("Deep Pass Overdrive", "The Greatness of Courage"); Diamond Is Unbreakable asks for seven, Phantom Blood for four, and "Every Face" for all 55. The seventh batch (lorenzo 2026-12-02): Ringo Roadagain (the Forest, Steel Ball Run) takes 201, 202 ("Welcome to the True Man's World", "Outdrew Mandom"), Johngalli A. (the Power Plant, Stone Ocean) 203, 204 ("Enemy Sniper Down!", "Dodged Every Ricochet"), Lisa Lisa (the Dojo, Battle Tendency) 205, 206 ("A Masterpiece of the Ripple", "Final Trial of Air Supplena Island") and Pet Shop (the Temple, Stardust Crusaders) 207, 208 ("Past the Gatekeeper of DIO's Mansion", "Stray Over Falcon"); Steel Ball Run asks for eight, Stone Ocean for seven, Battle Tendency for seven, Stardust Crusaders for eleven with D'Arby, and "Every Face" for all 59. Their aces have boss shields, and a member can now have a passive of its own (`cc_jojo_member.passive`, `gc_custom_team_member.passive`) in place of the team's: Ringo's Celebi Psychic Surge, Johngalli A.'s Inteleon Super Luck, Pet Shop's Articuno Snow Warning. Their line is two pages ("Lord Dio..." first): a `$` in a line starts a new page of the dialogue box. Since 2026-11-30 the profile has room for 512 achievement flags: ids stay one list (0, 1, 2...), and `gc_achv_slot` keeps ids 0..191 where they always were and ours from 192 on after the 80 slots kept for upstream's own (192..271), so up to 432 of ours fit; the slots 256..511 are saved in a section of their own (`achievements_hi`), written only once one is set, so an older profile loads with none. Group B, the 14 about runs (Classic wins 1/5/10/25/50, Custom wins 1/10, waves 50/100/150/190, and the feats: six Pokemon that can still evolve, only one Pokemon ever on the field, no Poke Ball thrown), works in every run. A Custom win also counts as a Classic win. The two feats that need the whole run (only one Pokemon, no Poke Ball) cannot be earned by a run resumed from a save, since the save holds no record of what came before. A Pokemon that was on the field only between two command screens is not seen by the "only one Pokemon" count. Group C, the 16 about the collection (species caught 10/50/100/250/500/every, shinies 1/5/25 and a tier-3 shiny, legendaries 1/5/all, a mythical, one and all generations), reads the profile's Pokedex when a wave starts, at a run's end and when the Achievements list opens (so a hatch is paid before the list shows). The species a new profile starts with do not count as catches; "every" and a "complete generation" count the species battle-core marks catchable (SpeciesId 1..1025); a legendary is a legendary or sub-legendary. Group D, the 8 about eggs (hatches 1/10/50/100/500, an Epic egg, a Legendary egg, a shiny from an egg), is counted by game-core itself where it hatches the eggs (`gc_system_hatch_ready_eggs`), and paid when the next wave starts.
Group E, the 23 about trainers (lorenzo, 2026-11-08): Gym Leaders 1/8/25/50/all 74, Elite Four members 1/4/16/all 42, Champions 1/5/all 16, then one "Conqueror" for each of the 10 regions (Kanto, Johto, Hoenn, Sinnoh, Unova, Kalos, Alola, Galar, Paldea, Blueberry: every Gym Leader, Elite Four member and the Champion of it; Alola and Blueberry have no Gym Leaders) and the Grand Tour for all ten. They read the profile's `voucher_unlocks` (the first win against a boss trainer sets its bit, checked against upstream by `trainer_victory_diff_test`), so a profile that beat them before the achievements existed gets them at the next wave start, and nothing new is saved. A run meets one region's Elite Four and Champion (run-core's `e4_fixed` column); the Champion slot takes either of a region's pair (Red or Lance, Steven or Wallace, ...), as upstream plays it (lorenzo); "Champion of Champions" still asks for all 16. Rewards are vouchers and Epic eggs only (no Legendary or tier-3 shiny egg).

Group F, the 9 about the Football Playoffs (ids 91..99; lorenzo asked for football achievements without names, so the list is mine): matches won 1/10/50/200 (Kickoff, Wild Card, Playoff Regular, League Legend: Regular, Plus and Premium voucher, then an Epic egg), the title 1/3/10 times (Football Champion, Dynasty, Hall of Famer: Plus, Premium, Golden voucher), a Shutout (a win conceding nothing) and a Blowout (a win by 21 points or more), 2 Regular vouchers each. Losses count for nothing. The counters (`achv.fb_wins`, `fb_titles`, `fb_shutouts`, `fb_blowouts`) are saved with the other achievement counters; an older save loads them at zero. A won match counts them in `football_career_continue`, but they reach the profile only with the checkpoint that records the win (`football_career_flush_achievements`, called by the screen right after the vouchers and before it saves the profile), like the vouchers and the candy. What the flush unlocks is told in the football screen's header (\"Achievement!\" and the name, 3.5 s each, one after another). Rewards: vouchers and an Epic egg only, no Legendary egg.
- [`gc/achv.h`](../game-core/include/gc/achv.h): the table (name, what it asks, reward), the counters in `gc_system.achv` (saved in a new `achv` section, written only once there is progress, so an untouched profile saves as before), `gc_achv_jojo_won` and `gc_achv_evaluate`, which unlocks what is met and gives the reward in the same call. An egg reward that finds the egg list full waits, still locked, until there is room. Reward eggs come from the pull's own generator (`gc_system_gift_egg`: no pity or statistics change). Tested by `game-core/tests/achv_test.c`.
- [`achv_hooks.c`](source/achv_hooks.c): the run driver reports each screen; the first COMMAND of a wave notes the challenger and the fainted count, the reward screen after it is the win. Each unlock is queued as an id (`ach_take_unlock`), the driver gives it to the achievement bar before the screen is handled, and the profile is written. Tested by `tests/achv_hooks_test.c`.
- [`achv_toast.c`](source/achv_toast.c), [`achv_toast_text.c`](source/achv_toast_text.c): **the achievement bar** (2026-11-16, lorenzo: "there is currently no way to see when an achievement has been reached"). Upstream's `AchvBar` is one object in the UI container and a queue (`ui.achvBar.showAchv`, checked against `src/ui/containers/achv-bar.ts` at the pin): whatever earns an achievement or a voucher calls it, on any screen, and the bar slides in from the right edge of the field, stays until 10 s after it began, slides out, and the next one waits its turn, with `se/achv` as each begins; it takes no input and no time from the player. Before this the port had that bar only on the Classic win screen (its own copy of the timing); a custom achievement was two plain messages at the next wave, the Achievements list opening told nothing, and the football screen had its own header line. Now `ui_tick` updates and draws one queue over every screen and over the fade (`atoast_update`, `atoast_draw`; the draw state is reset first, so a screen's tint, zoom or scissor does not reach the bar), drawn by `toast_view.c` as before. Fed from: the run driver (a JoJo challenger beaten, a wave reached, a run won or lost, the Pokedex read at a wave's start), the Achievements list on opening (the collection ones, an egg hatched), and the result screen's Classic-win bars (same timing as before, moved onto the shared queue). The custom bar's words: the achievement's name, what it asks, "Reward: 1 Egg Voucher"; the art is a stand-in of mine, not upstream's (no points: a voucher's own icon in its own tier, the Lucky Egg or, from a Legendary egg, the Golden Egg for an egg, the top tier for an egg with a guaranteed shiny). One deviation from upstream: a custom bar with others waiting behind it stays 3 s, not 10, so a profile that unlocks twenty at once is not twenty bars of ten seconds (the Classic win's bars keep upstream's 10 s). **Not changed**: the football screen keeps its header line ("Achievement!" and the name) for its own unlocks, and upstream's own achievement list (`src/system/achv.ts` at the pin has 76: money, damage, healing, levels, Mega / Tera / splice, shinies, mono-type and mono-generation wins, challenges...) is not ported beyond the seven a Classic win gives (the win, the unevolved win and the five ribbon milestones, `GC_ACHV_CLASSIC_VICTORY..GC_ACHV_100_RIBBONS`): the other 69 never unlock in this port, so no bar is ever asked for them (`gc_system_unlock_achievement` has no caller outside tests). **Not checked on a console**: the bar over the battle, the shop and the title on real hardware (its look and the cost of the frame with a bar up), and the choice of icons, which could not be compared against the packs here. Tested by `tests/achv_toast_test.c` (the queue and timing, the words and art of every one of the 152, a full queue, a reset), `result_gains_test` (the win's bars, unchanged checks), `flowtest` (the list opening asks for the bar of what it unlocked, once) and `achv_hooks_test`.
- [`candy_bar.c`](source/candy_bar.c), [`starter_colors.c`](source/starter_colors.c): **the candy bar** (lorenzo, 2026-12-11, from the leftovers list). Upstream's `CandyBar` (`src/ui/containers/candy-bar.ts`, shown by `GameData.addStarterCandy`): a small bar that slides in from the right edge of the top screen when a starter earns candy, with the candy and its overlay (the `items` atlas frames `candy` and `candy_overlay`, half size) tinted in the starter's own two colours (`starter-colors.json` from `data.pak`, read for each bar and let go), the art `ui/party_exp_bar` (a 9-slice, borders 21 / 5 / 6 / 4, 18 px tall) and the text "count (+added)", with `se/shing`; 500 ms in (Sine.easeOut), 2.5 s in place (0.5 s while another waits, restarted by an add to the bar or to a waiting entry), 500 ms out (Sine.easeIn, from wherever it is). `showStarterSpeciesCandy`'s rules: the same species while its bar is up adds to it (not while it leaves), another waits, the same one waiting adds to its own entry, at most 5 wait and a new entry or an add past that is dropped. Game-core tells it of every gain through `gc_system_set_candy_hook` (the one funnel `gc_system_add_starter_candy`: a catch's candy, a starter's friendship bar filling, Weird Dream's; the count told is the one asked for, as upstream's "+n"); the notes are held until the run's screen settles (`candybar_release` from `run_screen.c`'s `screen_step`, as the achievements are told) because game-core adds the candy before the events of the turn have played and a bar sliding in during a throw would give the catch away, and a new run or a load forgets what was held (the football mode's candies, told on its own screen, are never shown). `ui_tick` updates and draws it over every screen. **Differences, on purpose:** the bar sits at the right edge of the 400 px top screen at upstream's height under the wave / money / luck texts, which this port keeps on the bottom screen (the enemy item row's push-down is not modelled); a count that grows a digit while the bar is up keeps its right 5 px off the edge (upstream's stays put and clips the text); it is shown when the screen settles, not at the moment of the gain, and the eggs' hatch does not hide it first (eggs hatch inside the events and the bar comes after them); an unlisted starter is white (upstream's fallback string `"#FFFFFF"` has a `#` its own hexRegex rejects, which would tint it black). **Not seen on a console.** Tests: `game-core/tests/candy_hook_test.c` (33 checks) and `game-core/tools/candyhookplant.sh` (12 planted), `tests/candy_bar_test.c` (88) and `tests/candy_bar_plant.sh` (106), `tests/starter_colors_test.c` (46; given the real file and a list made from it, 589 starters) and `tests/starter_colors_plant.sh` (37), and `runtest`'s own counts of the driver's calls with `tests/candy_hooks_plant.sh` (4). **Found on the way, not fixed here:** the Summary screen's candy row (`menus/summary.c`) is fed zeros by the app (`candy_count`, `starter_friendship`, `friendship_cap` and `candy_colors` of `menu_mon` are only set by the menu test), so it shows a black "×0" candy; `starter_colors()` is what it needs.
- [`summary_starter.c`](source/summary_starter.c): **what the Summary screen reads from the profile and the run** (lorenzo, 2026-12-13: "go ahead and fix the black x0", then "go for it" for the other empty fields). The row at the top left of the Summary (`menus/summary.c`, upstream's `summary-ui-handler.ts` `show()`) draws the candy tinted in the starter's colours, the share of it filled by the starter's friendship, and "x count"; its fields in `menu_mon` (`candy_count`, `starter_friendship`, `friendship_cap`, `candy_colors`) were only ever filled by `menutest`, so the app's Summary showed a black candy with "x0" for every Pokemon. `summary_fill_starter` fills them from the Pokemon's root species (`getRootSpeciesId()`, so Charizard's are Charmander's): the candy count (at most 9999) and friendship from the run's system data, the cap from `getStarterValueFriendshipCap` of the root's starter cost (600 for a root with none, upstream's `default`), the tints from `starter_colors` (white for a species the file does not list, as the candy bar does). It is called where the Summary is handed its Pokemon, as it opens, not when the party screen does (the colour file is read from the SD card for each Pokemon): `party_screen.c`'s `on_summary` (the party, from a run's system data), `ps_learn_move` (the learn-move dialog's own Summary) and `history_screen.c`'s `open_summary` (a past run's party, with the system data as it is now, as upstream reads it). The same call also sets `champion` (upstream's ribbon test: the classic win count of the root species and of the root toward a starter, `getRootSpeciesId(true)`, are both above 0) and `show_tera` (the Terastallize achievement is unlocked). `summary_fill_run_mon` fills what a party member's `gc_mon` holds: `pokeball`, `luck` (`getLuck()`: the fusion half's counts too), `exp`, and, below the level cap of the run's wave (`getMaxExpLevel`), `next_lv_exp` and `exp_ratio` (the Stats page showed 0 Exp. Points, 0 Next Lv. and an empty bar); `party_screen.c`'s two conversions call it and give `tera_type` as `getTeraType()` does (Terapagos, Ogerpon, Shedinja), and `history_record.c` records the same luck and tera type. Not filled: `exp` and `pokeball` of a past run's Pokemon (the run history's record does not keep them: a format change, left alone). Tests: `summary_starter_test` (682 checks over game-core's real species and starter data, the level caps worked by hand; `summary_starter_plant.sh` 58 plants), `party_item_test`, `history_screen_test` and `run_history_test` (the wiring and the record; `summary_starter_hooks_plant.sh` 24 plants).
- [`tod_widget.c`](source/tod_widget.c), [`tween.c`](source/tween.c): **the time-of-day widget** (lorenzo, 2026-12-11, from the leftovers list). Upstream's `TimeOfDayWidget` (`src/ui/containers/time-of-day-widget.ts`): the 16 x 16 icon at the right edge of the Field view's header (`field_panel.c` draws it after the header's text, at the header's right edge and middle as `arena-flyout.ts` places it), three layers of `images/ui/<dawn|day|dusk|night>_icon_<bg|mg|fg>` from the SD pack. `run_screen.c`'s `wave_black` (EncounterPhase) sets the time of the wave that begins (`pr_run_get_time_of_day` of the wave event's wave and biome and the run's wave cycle offset); when it is not the one the widget has (none at first, kept over runs and loads as upstream's widget is kept over the session), the new icon's middle layer turns from -90 * (3.14 / 180) rad by a quarter turn over 2000 ms with Bounce.easeOut (new `EASE_BOUNCE_OUT` in `tween.c`, checked against Phaser's own `Out.js` at 410 points by `tests/fixtures/bounce-reference.txt`) while the icon of the time before (the one before in the list dawn, day, dusk, night, as upstream takes it: `previousTime = current - 1`) fades out over 800 ms, linear, its middle layer turning on from 0. Drawn in upstream's order (new bg, new mg, old bg, old mg, new fg, old fg: the container order after its `moveBelow` calls). The animation runs in real time as upstream's `fixedInt` durations do (the game speed does not hurry it, read at each draw) and begins at the first draw after the change (upstream creates its tweens paused while the flyout is hidden and resumes them when it is shown), then goes on drawn or not. Not ported: the settings `showTimeOfDayWidget` (always on) and `timeOfDayAnimation` (always Bounce; the Back variant is not here, there are no Settings rows for either), the 125 ms of the flyout's own slide before upstream's tweens resume. Mine: the angle's sign (a positive angle is taken as clockwise as `rr_draw_opts.angle` is for the animation sprites; unseen on a console). Tests: `tween_test` (423 checks, `tween_plant.sh` 16 plants), `tod_widget_test` (112 checks, `tod_widget_plant.sh` 63 plants over a fake clock and drawing layer), `field_panel_test` (the widget's place and order in the panel, 8 more plants in `field_panel_plant.sh`), `runtest` (one `tod_set` for each battle scene, with the run's own wave time; `tod_hooks_plant.sh` 5 plants).
- [`achv_screen.c`](source/achv_screen.c): the list from the title ("Achievements"): seven rows at a time on the bottom screen with the reward and "Done" or the count, grouped by Part with a title row above each section (game-core's `gc_achv_order` / `gc_achv_section`), the highlighted one in full on the top screen; UP/DOWN (they go round at both ends since 2026-11-23, lorenzo: "scrolling up from the top row does not bring you to the bottom row"), LEFT/RIGHT page by seven rows and stop at the ends, taps, B. Since the same playtest ("still a black band around the top screen") the top screen is the whole 400 x 240 and not the 320 x 180 field in a dark frame: the section, name, what it asks, reward and state in one window, and for an achievement about a character (a "Defeat X" or "Flawless X", D'Arby's and Jobin's) his sprite (`images/trainer/custom/<id>`, D'Arby's and Jobin's `_battle` one first) in a second window beside it, drawn at its own size, shrunk only when it does not fit (since 2026-12-01, lorenzo: one scale for all, as drawn; it used to be doubled when it fitted twice, which made the short drawings bigger than the tall ones); the sprite is read from the SD card once the selection has rested 140 ms, and freed on leaving. **The Pillar Men** (id 17, the one set that is not a Part's own, `gc_achv_members`) show their three members, Kars, Wamuu and Esidisi, side by side in that window (lorenzo, 2026-11-29: "yes" to a set showing its members), each centred in its third with his feet on one line, at the largest size that fits (a whole number of times when it is 1 or more), the three read together after the same 140 ms and freed together; one whose file is not on the card is left out and the others stay in their thirds. **The Part sets** (Phantom Blood, Battle Tendency, Stardust Crusaders, Diamond Is Unbreakable, Golden Wind, Stone Ocean, Steel Ball Run, JoJolion; `achv_set_part`) show their Part's logo (lorenzo, 2026-11-29), `images/achv/part<n>` (sd-builder/extra-images/achv/part1..8.png, read from his pictures), in the middle of the same picture window, read after the same 140 ms, at a whole number of times its size when it fits (the logos are about 97 x 38, Phantom Blood's 128 x 62, so once), freed on leaving or on the next achievement; a missing logo leaves the window empty and tries nothing else. **Not shown:** the counts have no picture; a silhouette for an achievement not yet earned, a scroll bar. **Not checked on a console:** the look of the top screen and the sprites' sizes, and how three sprites fit a 176 px window (the SD pack is not in this checkout). Tested by `tests/achv_screen_test.c` (1,670 checks) and `tests/achv_screen_plant.sh` (51 planted bugs). **A** opens the Vouchers page (below), as upstream's menu has it as its second page.
- [`gamestats_model.c`](source/gamestats_model.c), [`gamestats_screen.c`](source/gamestats_screen.c): **the Game Stats screen** (title entry "Stats", upstream's `menu:stats`; upstream's `GameStatsUiHandler` at the pin): the 40 stats in upstream's order (play time `dd:hh:mm:ss`, battles, starters and shiny starters of 572, species fought / seen / caught of 1084, ribbons, Classic and Daily runs and wins, hidden Endless runs and highest wave, highest money abbreviated `1.235M`, damage, HP healed, Pokemon encountered / defeated / caught, eggs hatched, the hidden sub-legend / legend / mythical / shiny seen-caught-hatched, fused, trainers defeated, eggs pulled by tier), two columns of nine, UP/DOWN scroll one row (two stats), the scroll arrows, "???" for a hidden stat that is 0, taps (upper half up, lower half down), B. The numbers are what game-core's Game Stats recorders keep (`game-core/GAME-STATS-VALIDATION.md`); the model is pure data over the profile and is compared with upstream's real handler (`tests/gamestats-screen.producer.test.ts` in the pinned checkout, Node 22, headless: every scroll position over random profiles, fixture `tests/fixtures/game-stats-screen.native.txt.gz`, `tests/gamestats_model_test.c`: 40 cases, 1600 rows, 0 mismatches; also 3 more seeds of 100 cases not committed), with `tests/gamestats_model_plant.sh` (13 planted bugs). The screen is tested by `tests/gamestats_screen_test.c` (geometry, every scroll position, arrows, taps) and `tests/gamestats_screen_plant.sh` (12). Header: "Stats for Guest" (upstream's own name for no account; the game is offline). Not shown: "Highest level" (recorded, upstream does not show it). Layout deviations: the screen is the 320 x 240 bottom screen with upstream's 320 x 180 layout at the top and the hint line below; nothing on the top screen. Play time is the profile's plus what the device has pending (`sysd_play_seconds`). **Not checked on a console.**
- [`egglist_model.c`](source/egglist_model.c), [`scroll_grid.c`](source/scroll_grid.c), [`egglist_screen.c`](source/egglist_screen.c): **the Egg List** (title entry "Egg List", upstream's `menuUiHandler:eggList`; upstream's `EggListUiHandler` and `ScrollableGridHelper` at the pin): a grid of 9 rows by 11 columns of egg icons (the tier's colour, the Manaphy egg for a Phione / Manaphy egg or a legacy Common egg whose id is divisible by 204), the egg under the cursor on the left (picture, "Egg (Common)", the date in the device's time zone as `Fri, 02/13/2026`, the hatch message by waves left, and where it came from: Rare Egg Move / Shiny / Legendary Rate Up with the day's featured Legendary / the species of a Same Species egg / Mystery Event); D-pad moves with upstream's wraparound and scrolls a row at a time past nine rows, B leaves. With no eggs upstream does not open the list but says "You are not hatching any Eggs at the moment!": the screen shows that message. A tap on an icon moves the cursor onto it (the app's own). The scroll model (`scroll_grid.h`) is the Egg List's own: upstream's Pokedex list does not use `ScrollableGridHelper`. Compared with upstream's real handler (`tests/egglist.producer.test.ts` in the pinned checkout, Node 22, `TZ=UTC`, headless: egg texts and 300 button presses per list over random lists of 1 to 150 eggs, fixture `tests/fixtures/egg-list.native.txt.gz`, `tests/egglist_model_test.c`: 24 lists, 1,072 egg texts, 7,224 presses, 0 mismatches; also seeds 4242, 31337 and 9001 of 40 lists, not committed), with `tests/egglist_model_plant.sh` (27 planted bugs); the screen by `tests/egglist_screen_test.c` (1,610 checks) and `tests/egglist_screen_plant.sh` (28). **Screen** (2026-12-01, from lorenzo's playtest: "in egg list there is still a wide black bar in the bottom screen"): upstream's 320 x 180 layout is centred on the 320 x 240 bottom screen (`UI_BOTTOM_CANVAS`, 30 px down), the whole screen is the layout's own colour, the title and how many of the 100 eggs there are sit in the band above, the buttons in the band below; a tap on an icon is measured from the canvas. **Not ported:** an egg's own `eggDescriptor` (Breeder / Trainer's Test eggs; the port's egg has no such field, so they show their source type's line); the dates are always in the English format (upstream uses the browser's locale, the game's language is not it). Not checked on a console: the icon frames of `egg_icons` and the position of `select_cursor` come from upstream's code, not from the art (the assets are not in this checkout).

- [`pokedex_model.c`](source/pokedex_model.c), [`pokedex_screen.c`](source/pokedex_screen.c), [`pokedex_filter_menu.c`](source/pokedex_filter_menu.c), [`pokedex_assets.c`](source/pokedex_assets.c): **the Pokedex list and its filters** (title entry "Pokédex", upstream's `menuUiHandler:pokedex`; upstream's `PokedexUiHandler` at the pin, first of its lanes): the 9 x 9 grid of every species the dex lists (sorted by number, scrolling a row at a time), each icon in colour when caught (its own catch, its starter's and what the species can unlock, all three), grey when seen (its own seen attributes, or its starter is caught), black when not; the species under the cursor on the top screen (number `No. 0001`, name or `???`, its two types); D-pad with upstream's moves except that UP from the first row goes round to the last row, in the same column (lorenzo, 2026-11-23; upstream's UP there enters its filter bar, which is on START here, `pdx_wrap_up`), B leaves; a tap on an icon moves the cursor (the app's own). **Screens** (2026-11-23, from lorenzo's playtest: the bottom screen had a thick black band and the top screen was empty; 2026-12-01: the left third of the bottom screen was empty because the big picture is on the top screen, and the icons were too small to tell the species): the bottom screen is the screen's colour from edge to edge with the list alone across it, a window 318 px wide with the nine columns of icons at their own 32 px (34 px cells, no name, number or types on this screen: they are on the top) and **five of the model's nine rows at a time** (the first row shown moves only when the cursor's row would leave the window; the model, its moves and its scrolling are not touched), the cursor a 2 px white frame round its cell, the scroll bar on the right edge (the handle is the share of the rows shown, 5 of the list's rows), the Filter button and "Caught / Seen" counts in the band above the list and three hints below it (B back, D-pad move, START filter); a tap maps through the rows shown; the top screen shows the species under the cursor in big (the base form's sprite from the SD card once the cursor has rested 140 ms, the icon at twice its size until then or when the pack has none, a black shape for a species not seen), its name or `???`, its number and types, and how much of the dex is caught and seen. Icons that did not show on lorenzo's console: **the cause is not known** (it could not be reproduced here, no console or assets), so the screen runs the menus layer's clock each frame (a failed image load is tried again as frames pass) and says a failed load in small print in the band below the list (`image load failed xN: key`) so the next playtest names the file. **Filters and sort** (upstream's filter bar as a menu, like the starter select's, opened by START or the "Filter" button; the list is rebuilt and the cursor goes to its first species): generation, type, caught (shiny tiers, normal, **Not caught**), passive (unlocked / can unlock now / locked), cost reduction (any / once / twice / can unlock now / locked), starter, has won, hidden ability, seen, encountered, egg affordable, Pokerus, and the seven sorts, ascending or descending; ties keep the dex order, as the browser's stable sort does. Compared with upstream's real handler (`tests/pokedex-list.producer.test.ts` in the pinned checkout, Node 22, headless, run from its root: it loads the variant master list the harness does not, which decides each species' full unlock mask; 6 random dex profiles per run (counts, IVs, candies, passives, reductions, wins, hidden abilities, Pokerus, stored form preferences), 450 random presses plus a scripted tail, then 30 random filters each (the drop-downs' answers are given to the real `updateStarters`; seven Exclude filters are forced), fixture `tests/fixtures/pokedex-list.native.txt.gz`, `tests/pokedex_model_test.c`: result, cursor, scroll, mode, number, name, both types, the first cell's species and the tint of all 81 cells after every press, and every filtered list id by id: 4,764 presses, 180 filters (6 empty lists, 160 narrowed), 21,650 checks, 0 mismatches; also seeds 4242, 31337 and 9001, same counts, not committed), with `tests/pokedex_model_plant.sh` (51 planted bugs); the screen by `tests/pokedex_screen_test.c` (2,912 checks) and `tests/pokedex_screen_plant.sh` (78), the menu by the same test and `tests/pokedex_filter_menu_plant.sh` (15). **Not ported yet (next lanes):** the biome filter and the text filters (name, moves, abilities; LEFT / RIGHT at the edges do nothing), the Favourite filter (the app has no favourites: the model treats nobody as one), the form tray, the species page (A), the decorations on the icons (candy, shiny stars, favorite, egg moves, passives), the form line under the name; the icons are the base form's (upstream opens each species in the form it has by default). The type labels are drawn full size (32 x 14, 35 px apart) because upstream's half size turns the lettering to mud at 1:1 pixels, as the starter select does. Not checked on a console: positions come from upstream's code, not from the art (the assets are not in this checkout).
- [`game_settings.c`](source/game_settings.c), [`settings_screen.c`](source/settings_screen.c): **Settings** (title entry "Game Settings", upstream's `menuUiHandler:gameSettings`; the part of upstream's menu the port obeys, **not** its ~50 options). Rows in upstream's order: Game Speed (the run settings' own row, saved with it in "settings"), **Battle Style** (Switch asks "Will you switch?" at a wild battle's start, Set does not: `run_config` gives game-core's `ask_switch`, also for a loaded run), **HP Bar Speed** and **EXP Gains Speed** (Normal, Fast, Faster, Skip: the tween's length is divided by 2^speed, Skip is instant, as upstream's `updatePokemonHp` / `doUpdateExpAnimation`; both fills of a level up; `bv_set_options` in `battle_view.c`), **Move Animations** (Off: a move's animation is not played), **Enable Audio** (Off: no music and no sound effects; upstream's `enableAudio` needs a reload, here it acts at once: `bgm_player.c` stops and starts nothing, `ui.c` plays no effect, the track the scene last asked for comes back when it is On again; the move animations' own sounds (`battle_anim.c` calls `snd` directly) are not gated, only silenced because the effects' gain is 0 while Audio is Off) and **Uninterrupted Music** (On: during a run the music stays the biome's track, `AudioManager.isBiomeBgmLocked`: no trainer, victory, encounter or first-boss-stage music, no fade at the boss's first stage, a new biome still changes it, the run's end still fades it (`fadeOutBgm`'s force); my lock covers the custom JoJo themes too; changing it during a run fades to the music the scene now allows, as `BattleScene.setSetting`; upstream's `bw/heal` exception has no counterpart, the port has no heal music), and **Master / BGM / SFX Volume** (Mute, 10 to 100; the music plays at master x BGM times its fade share: `bgm_player.c` `set_volume`, `bgm_refresh_volume`; the effects at master x SFX through `snd_sfx_volume`). Up / Down choose, Left / Right step (the ends stay, as upstream's menu), A steps on and wraps, B saves and leaves; a change is in force at once. The options are the SD card's file "options" (`key=value` lines: a missing or bad value is its default, a file that cannot be read is all defaults and is never written over by a read; only changed options are written, on B). **My choices, not upstream's:** the volumes start at 100 (upstream's own defaults are lower: this is a handheld with its own volume slider), the rows' help lines are my own words, the entry sits after the Pokedex. **Not ported:** language, text speed, the sprite and UI toggles, the controls. Tests: `tests/game_settings_test.c` (72 checks, `game_settings_plant.sh` 55 planted), `tests/settings_screen_test.c` (143, `settings_screen_plant.sh` 84), `tests/battle_options_test.c` (the view's three options over the real events, `battle_options_plant.sh` 20), the volume checks and the 31 audio-setting checks of `tests/bgmtest.c` (`bgm_volume_plant.sh`, `bgm_audio_plant.sh` 21 planted), the Battle Style in `tests/flowtest.c`, the entry in `tests/title_events_test.c`. Not seen on a console.
- [`voucher_text.c`](source/voucher_text.c), [`vouchers_screen.c`](source/vouchers_screen.c): **the Vouchers page** (upstream's achievements menu has two pages, Achievements and Vouchers: `achvs-ui-handler.ts`; here **A** on the Achievements list opens it as a screen on top, B comes back). Upstream's 153 vouchers in its order (game-core `gc/vouchers.h`, dumped from `initVouchers()`: the Classic victory one, then one for each boss trainer with a voucher: gym leaders, the Elite Four, champions, the evil teams' bosses; the rival and the admins have none). Each row has its icon (the "items" atlas frame of its type: `coupon`, `pair_of_tickets`, `mystic_ticket`, `golden_mystic_ticket`; half size, a black shape while locked as upstream tints a locked one), what it asks ("Defeat Brock  (Gym Leader)": `voucher:defeatTrainer` and the trainer's `trainerNames` / `titles` entries, with upstream's two spaces before the bracket; cut with `..` when it does not fit), the voucher's name under it ("Egg Voucher Plus") and "Done" once it is unlocked (the port keeps a flag, upstream keeps the date); the top screen has the highlighted one in full ("Locked" is upstream's own word). Up / Down go round, Left / Right page by seven, a tap on a row points at it. It only reads the profile (`voucher_unlocks`, `classic_voucher_unlocked`: set by the trainer victory in game-core). Tests: `game-core/tests/vouchers_test.c` (2,146 checks: the table against reward-core's independent dump of the trainers, `game-core/tools/voucherplant.sh` 25 planted), `tests/voucher_text_test.c` (618), `tests/vouchers_screen_test.c` (299), `tests/vouchers_plant.sh` (61 planted), and the A key / hint in `tests/achv_screen_test.c`. My choices, not upstream's: the description is the row's first line (upstream shows only icons in its grid and the words for the selected one), "Done" instead of a date. Not seen on a console.
- Approximations: a Pokemon revived and another that fainted in its battle hide each other in "clean" and the run tag is a hash of the run's seed.

## Mystery encounters (the question)
`source/me_flow.c` and `source/me_screen.c` are the app's side of a Mystery Encounter. The run says the encounter's `intro`/`introDialogue`, then the question opens: the top screen has the title, description and query, the bottom the options and, under them, the highlighted option's tooltip with upstream's colours (`(+)` green, `(-)` blue, `@[MONEY]{..}` and friends). A disabled option shows its `labelDisabled`/`tooltipDisabled`, is dimmed and cannot be taken. An option that needs a Pokemon opens a party list (a member the option's filter rejects is dimmed; B goes back), Field Trip then asks for the move. The option's `selected` text is said before the choice runs, only when every `{{token}}` in it is known.
Tokens come from game-core (`gc_screen.me_args`, `option_pick`), filled for Shady Vitamin Dealer, Lost at Sea, Part Timer, Fun and Games and Field Trip. Not done: `outro`, texts that depend on the result, the Global Trade System's second pick (offer / item: the first is taken), tokens for encounters not ported with their texts yet (they show with the token left out). Host test: `game/tests` `me_screen_test`; the run-driver tests use `me_fake.c`, which answers the question at once.
