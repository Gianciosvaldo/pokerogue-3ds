# Live football (default entry)

The title's Football option now opens `football_live_screen.c`, a dedicated
22-player, 55-point draft and live playoff. The older six-player mode was retired on
2026-12-23 (lorenzo: "retire the 6 player football mode"): its screen, its save reader and the pause menu's
"Open legacy six-player playoff" entry are gone, so it cannot be opened. A `football.sav` (with its `.bak`/`.tmp`) that it left on the SD card
is not read and not deleted. It only held a six-player run in progress: football's achievements, vouchers and candy come only from this live mode, and what the old mode's evolutions wrote to the profile was saved to the profile at the time.
Checkpoints use `football_live.sav`.
Classic parties, cost limits, saves and battle APIs remain six-wide.

## Roster and lineup

`football_roster.c` owns 22 `gc_mon` records, normalized football attributes,
boosts and a permutation assigning each member to one of 22 slots. There are
11 offense slots (QB, RB, three WR, TE, five OL) and 11 defense slots (four DL,
three LB, two CB, FS, SS). A swap always preserves one distinct member per slot.
The draft fills the slots in order, so the lineup is the picks; auto-assignment and swapping remain for changing it later.

The draft uses classic species costs and profile cost reductions with a 55-point
aggregate limit. Only base-form starters available in the current Classic/Endless
profile are listed and accepted. The same availability API enforces species,
form, nature, ability and shiny unlocks. Football chooses a valid unlocked starter
configuration, including shiny-only or non-default ability/nature catches.
A profile is required; a missing profile never opens the entire Pokédex.
Duplicate species and evolved starting species are rejected. The catalog starts
with cheaper unlocked species. The draft is one pick for each position, in slot order (Quarterback, Running back, Wide receiver 1
... Strong safety, `football_slot_titles`): the header names the slot being filled, the pick goes into it (`lineup` starts as the
identity and the draft never assigns), every row is tagged with the position its species is best at (`FootballPlayer.position`,
`football_position_label`) and the top screen shows the highlighted species' eight attributes. Left/Right pages, A picks for the
slot, B takes the last pick back. After the 22nd pick the round hub opens (no auto-assignment); its B opens the lineup screen.
All 22 slots must be filled. A pool smaller than 22 or too expensive even with
its cheapest 22 members shows a progression/cost-reduction notice. Existing saves
are also checked against the current profile's original starter unlocks and remain
preserved if they cannot be used with that profile.
On the lineup screen A picks up the position under the cursor (its row says "Moving", the header names the Pokemon) and A on another
position swaps the two Pokemon; the cursor can travel and page (Left/Right) as far as it likes first, and nothing moves until that second A.
B, or A on the same position, puts it back. (It used to cycle the slot through every Pokemon with Left/Right, swapping with each one it
passed, which scrambled them.) A touch on a row does the same as A. The bottom buttons are Auto-assign and Ready, and Cancel instead of
Auto-assign while a position is held. B with nothing held returns to the round hub. Lineups can be revisited between rounds.

One heap scratch `gc_run` creates members and runs the existing EXP/evolution
queue for one member at a time. Each winning match awards all 22 members exactly ten levels
(`GC_FOOTBALL_LEVELS_PER_WIN`, `gc_football_award_levels`): the EXP that member's growth rate needs, so after the seven games every member
is level 75 whatever it is, and the highest level evolution there is (Zweilous to Hydreigon at 64) happens in game 6. Levels do not
touch a player's attributes, which come from base stats, so this only decides when evolutions happen. The six-player season keeps its
own EXP schedule (`gc_football_award_exp`, 2000 * round squared). Evolution targets are explicitly selectable,
including Nincada's mutually exclusive Ninjask/Shedinja choice. Level-up moves are learned
without a prompt; with four known the weakest (lowest power, earliest slot) is replaced, but never a move the member's
evolution asks for (Tangela keeps Ancient Power for Tangrowth, an Eevee its only Fairy move for Sylveon) unless every move is one.
Every level evolution happens by its level. A member has no way to meet weather, a party type, a treasure count or a gender it was not
drafted with, nor a move its species only relearns (Piloswine's Ancient Power) or learns at a level a ten-level jump passes while it is
still the earlier form (Primeape's Rage Fist at 35, as a Mankey), so when a species has no evolution it can take by the rules, it takes
the ones that ask for nothing else (`gc_mon_football_evolutions`: the second pass waives those conditions, and a move only once its
learn level is behind the member). That is how Annihilape, Mamoswine, Vespiquen, Salazzle, Pangoro, Goodra and Gholdengo happen. It is a
fallback, never a replacement: a species with an evolution it can take (a Burmy of either gender, Tangela before it has learned Ancient
Power) keeps the rules and the round it always had. The rule belongs to football runs only (`gc_football_new` marks the run; classic and
custom runs queue evolutions by the upstream rules, unchanged). The evolution prompt is as before.
`tests/pace_test.c` takes every draftable species through the seven games and finds none with a level evolution left; `tests/evolve_all_test.c` pins the seven species, the unchanged rounds of the others, the moves and the classic runs. The shop retains Carbos, Protein and rare compatible
mega stones, using existing classic item icons, and adds the evolution items (next section). A mega holder is explicitly
selected between rounds; the form's stats and artwork apply for that match.

## Evolution items in the shop

Levels do not evolve everything (a Growlithe needs a Fire Stone, an Eevee one of five stones), so after a win the shop lists the
classic game's evolution items (`EVOLUTION_ITEM`, and the `RARE_EVOLUTION_ITEM` tier above id 50: Black Augurite, Metal Alloy, the
scrolls) that would evolve a member of the roster **now**. Which items fit comes from game-core (`gc_football_item_evolutions`: the
species' evolution table, the level, the form and the conditions, the same test the classic reward screen uses); an offer is
bound to its member, at most eight are shown (`FB_SHOP_EVO_MAX`), the first item of every member before anyone's second, from a
member that moves with the round so nobody is left out for good, and a member who holds a mega stone or is about to be offered one is
skipped (evolving would lose the stone). Price: `400 + 50 * round` for a common item, `800 + 75 * round` for a rare one.

Buying (`football_career_buy`, offer `FB_SHOP_FIXED + n`) runs the real evolution on the scratch run (`gc_football_item_evolve`: the
evolution phase, then any move the new form brings, a full set replacing the weakest move as after a level-up), copies the member back
and refreshes its player; the member's other items are voided, as it has evolved. The shop shows each offer as "Growlithe: Fire Stone"
with the item's icon, and the top screen the member beside what it would become with each attribute as "today>evolved"
(`football_career_evo_preview` runs the evolution without keeping it).

Not covered: fusion (football has none).

### Friendship

Every member gains `GC_FOOTBALL_FRIENDSHIP_PER_WIN` (15) friendship for each won round, in `gc_football_award_exp` before the round's
EXP is queued, so the level-up it brings can already evolve on it. A lost match gives nothing; friendship stops at 255. It is
the member's own friendship only: the classic game also feeds the starter's candy from it, which here is the candy rules' job
(see Species candy), so no profile is passed. The six-player team gets it from the same call.

Friendship evolutions are decided the way the classic game does, at a level-up with the friendship the species asks for (and
its time of day or move type where it asks for one): the EVOLVE screen offers them with the level-based ones. Starting
from each species' base friendship, a run of wins evolves Pichu, Cleffa, Igglybuff, Togepi, Azurill and Budew after round 2,
Chingling, Woobat, Cosmog and Snom after round 3, Buneary after round 4, Munchlax and Eevee after round 5, Riolu after round 6
and Type: Null after round 7 (the ones with a time of day or a move type wait for a round where it fits).
`tests/friendship_test.c` sweeps every draftable species with a friendship evolution through seven won rounds and checks
none evolves in round 1, each plain one evolves on the round its friendship allows and all have by round 7; the gain is a
design choice, and that test is what fails if it is made too fast or too slow. Mid-stages with a friendship evolution (Golbat,
Chansey, Swadloon) are not draftable, so they matter only once levels have brought a member there; the sweep does not cover them.

## Expanded playbook

Offense has 20 calls (eight runs, twelve passes), in five pages of four diagram
cards. L/R or the bottom footer changes page; D-pad/A or touch chooses a card.
Special teams follow the five offensive pages and are omitted on a two-point
try. Defense has two pages covering 2-Man, Cover 2 Zone, Man Blitz, Cover 1 Robber,
Cover 3, Cover 4 Quarters, Zone Blitz and Cover 0 Blitz. Their actual rush counts,
man assignments and deep/underneath zones differ; preview diagrams show those
counts. The CPU selects from the same catalogs by situation.

The new standard concepts include Stick, Mesh, Flood, Curls, Smash, HB Screen,
WR Bubble and Shallow Cross, plus Power, Counter, Outside Zone and Jet Sweep.
Receivers follow complementary routes; Jet Sweep uses WR3 as carrier (see "Run game"). Existing
IDs and checkpoint version 2 remain compatible. See the
[playbook validation and limits](EXPANDED-PLAYBOOK-VALIDATION.md).

## Live engine and controls

`football_live.c` is a fixed-size 60 Hz simulation in yard coordinates, with
22 simultaneous actors and no per-step allocation. Rendering does not consume
its RNG. Each frame catches up at most 100 ms; action edges are retained until
a simulation step consumes them, then used once. Menus and overlays pause play.

| Situation | Controls |
| --- | --- |
| Move controlled actor | Circle Pad or held D-pad |
| Human offense before snap | A or touch SNAP; no automatic human snap |
| Change your mind before the snap | B or the left button (Change play) returns to the playcall, see "Taking a play back" |
| Pass targets | X, Y, L, R, SELECT for receivers 1–5, or numbered touch buttons |
| After completion / run handoff | Control transfers to the receiver / RB |
| Carrier evasion | B or touch Juke, with a 1.6-second cooldown |
| Human defense | R / L switch to the next / previous defender, ordered by distance to the ball (nearest first, wrapping); A attempts a dive tackle |
| Pause / checkpoint | START (Resume, Return with a save, Delete the live save, Return without saving) |

Plays initialize formations and AI routes, rather than precomputing results.
Actors accelerate, blockers hold nearby rushers for strength-dependent intervals,
defenders keep coverage responsibilities, and a throw travels to a predicted receiver position.
Accuracy and arm range affect error; actors near the landing point determine
catches/interceptions. Passing beyond the line of scrimmage is disabled. Contact,
sidelines, scoring and a 25-second play bound end downs under the shared rules.
CPU offense chooses independently of the selected Man/Zone/Blitz scheme (see "CPU play" below).
The clock display advances during live play; the shared rules commit its elapsed
time and runoff once at the dead ball. The thirteen-round playoff, shop and EXP loop
remains (see "The thirteen opponents"). This is arcade football: punts, field goals, kickoffs, the try after a touchdown and both kinds of return exist (see "Special teams" and "Touchdowns, tries and kickoffs"), but no opening kickoff, onside kicks, penalties
or interception return phase are added here. A fumble uses a nearest-actor recovery
contest at its contact spot, without a bouncing-ball phase.

## Taking a play back

The line-up after a human call waits for A, and until then B (or a tap on the left button, which reads "B: change play") returns
to the playcall: `football_live_undo`. `football_live_call` and `football_live_special` keep what the call changes in
`undo_rules`, `undo_rng`, `undo_play` and `undo_defense` (not serialized, like the rest of the snap-local state); the undo puts the
rules (the try's kick moves the ball to the 15, taking it back leaves the 4), the previous play and defense back, sets up the picture the
playcall shows again, and then restores the random state. So the CPU's defense is the one it had already chosen (it never reads the call:
`football_live_ai_defense` takes the down, distance and field position), the same call lines up the same way, and nothing can be re-rolled
by changing one's mind. Refused after the snap, for the CPU's plays (the human on defense has no snap to wait for), with both sides CPU,
and for a kickoff (it follows the dead ball without a playcall). `tests/undo_test.c`: every play, both kicks, the try kick and the
two-point play, the kickoff, the CPU's offense, and 12 whole games each played straight and with every human call taken back and made
again, which end in the same rules, random state, snaps, steps and stats.

## Film Study

lorenzo 2026-12-18 ("Defensive Adaptation"): a drive remembers what the team with the ball has called, and a team that keeps calling the same
kind is read. The rules are his approved proposal, written out here so that retuning them is a decision and not an accident.

- **What is tallied.** Each scrimmage call of the team with the ball, by the playbook's own type: Run or Pass (`FootballFilm.calls[2]`).
  Kicks (`football_live_special`, which also ends the drive) and the two-point play are not tallied. The defense's scheme is kept as well,
  as Man (Man, Cover 1 Robber), Zone (Cover 2, 3, 4) or Blitz (Blitz, Zone Blitz, Cover 0) (`football_live_film_scheme`), for the screen only.
- **When a drive starts and ends.** The tally belongs to the team that began it in one half. It starts again when the other team has the ball, in
  the second half, after any kick, and at a kickoff (`football_live_film_reset`, `football_live_film_note`). It is not saved in a
  checkpoint: a drive resumed from a save starts clean (the call that sets the picture up on load is wiped, `football_career_save.c`).
- **Stacks.** A call is read by the number of earlier calls of its kind this drive, less one, at most `FB_FILM_STACK_MAX` (3): the third Run or Pass
  of a drive is one stack, the fourth two, the fifth and later three. A kind called once or twice is no habit (`football_live_film_stacks`).
- **The bonus.** For that snap each of the other team's eleven has speed, agility, tackling and hands raised by `FB_FILM_BONUS_PERCENT` (8) per
  stack, never above 99 (`football_live_film_apply`, run by the formation, so a defender who takes the ball on an interception keeps it for the play).
  Strength, stamina and the throwing numbers are not touched, nor is the offense. It is the same both ways: the trainer's defense reads the
  human's calls, and the human's defense reads the trainer's. Nothing draws a random number, so a seed replays the same game.
- **Undo.** `remember_call` keeps the tally as it was (`undo_film`), and taking the call back restores it with no stacks, so changing one's mind
  cannot be used to probe the defense and does not count a call twice.
- **Screen** (`football_live_screen.c`). The playcall header carries up to `FB_FILM_PIPS` (8) pips for the trainer's calls this drive, oldest at the
  left: its schemes while the human attacks (orange Man, blue Zone, red Blitz; right edge 232, left of the down and distance) and its Run (orange) and Pass
  (blue) calls while the human defends (right edge 304). A play card the trainer's defense has already read carries a "READ x2" tag in its bottom
  left corner, the one spot no diagram reaches (`live_art_test` checks all twenty cards). On the snap the header names the read from the human's side:
  "They read it x2" or "You read it x2". None of it shows on the special teams page or for the try.
- **Sizing** (throwaway runs before the build, equal teams, round 1, first and ten at midfield, 5,000 snaps): a run gains 1.19 yd and a pass 7.88 yd with
  no read; with three stacks (`tests/film_test.c`, 1,440 snaps each) 1.37 yd falls to 0.72 and 7.87 to 6.96. Against two CPU sides about 28% of calls meet one
  stack or more, 13% two or more and 7% three; drives average 3.9 scrimmage snaps.
- **Not included.** Reads against a repeated defensive scheme, and any use of the trainer's trend by the CPU's own play calling.

`tests/film_test.c` pins the ladder, the drive boundaries, the bonus on the actors in both directions (and its 99 ceiling), kicks, undo, the
trends, that nothing draws a random number, and that three stacks cost yards. `tests/live_screen_test.c` and `tests/live_art_test.c` cover the
pips, the tags and the geometry.

## Interceptions stay live

An intercepted pass is not a dead ball. `begin_turnover` (in `football_live.c`) hands the ball to the defender who caught it, the way a kick
return does: `rules.offense` flips to his team, he is the carrier, the play becomes a run (`FB_RUN_TOSS`, caught and thrown), blocking
assignments are cleared, and `turnover`, `interceptor` and `catch_x` (not serialized) mark it. The old offense now pursues, the new one blocks
and the carrier runs on the ordinary run-play systems. The human steers the taker, or chases with the player of his own team nearest the ball.
`finish` sends the end of the play to `finish_turnover`: a touchdown at the goal line (`football_rules_touchdown`), otherwise
`football_rules_possession` where he went down, and a fumble on the run-back gives the ball to the team that threw. The interception is
credited at the dead ball with everything else, so the career's candy and the stats see it once. An interception on a try (two-point play), in the
interceptor's own end zone or out of bounds is still a dead ball (a touchback or a failed try), because there is nothing to run back.
`return_yards` holds the run-back and the banner prints it. `tests/turnover_test.c`: 300 whole games (CPU on both sides, and a scripted human
who throws, runs the ball back and chases), every run-back checked for the swapped sides, the carrier, the spot, the touchdown, the fumble
and the credit, plus the end-zone case.

## The stadium

`game/source/football_stadium.c` draws everything under the yard lines on the top screen, from rectangles only (no art): mowed turf in a
checker, the two end zones with stripes and a painted border, goal posts, the midfield ball, a tan apron with each team's bench, ad boards, and
stands with a crowd behind both sidelines and both end lines (blue fans on the home half, red on the away half, a few neutral ones, aisles
every 15 seats). Everything is placed in field yards through the camera, culled to the window, and kept under z .04, so it scrolls with the
play and the lines, players and effects stay on top. The camera only shows the stands when the play is near a sideline (the field is taller
than the window), so a frame costs about 50 rectangles at midfield and up to about 260 where a whole stand shows. The round sets the time of
day (rounds 1-2 daylight, 3-5 dusk, 6-7 night: the turf and stands darken), the match clock moves the crowd (a slow wave, and everyone jumps for
a touchdown or an interception), never the frame time. `tests/stadium_test.c` checks the window, the depth, the cost bounds, determinism, day
against night and the cheer, and `STADIUM_PPM=<dir> make stadium-test` writes four views as PPM pictures for looking at on the host. The
reference's sky, light towers and skyline are not drawn: no camera position reaches them.

**Goal posts** (lorenzo 2026-11-08, "the poles are missing from the football field"; 2026-11-09, "way too small, facing the user and planted in the middle of the end zone", with a picture). The first fix drew a small yellow Y in the middle of the end zone; the picture asked for the post seen side-on, at the end line, and big. The field is seen from the side and above (`FB_CAMERA_SQUASH`), so `goal_post` in `football_stadium.c` draws a tall yellow mast (5 x 74 px, up the screen from the middle of the goal) with a cap for each upright (one at the tip, one a little below), a gooseneck bent out toward the end line and a padded blue base, the base standing outside the line like the real one. The post is mirrored for the away end. It stands where the kicks are aimed: `football_goal.h` holds `FB_GOAL_POST_INSET` (now 1 yd inside each end line, which is where `kick_goal` in `football_live_special.c` sends every kick, so the ball ends at the foot of the post, no longer 3 yd short of it), `FB_GOAL_MIDDLE` and `FB_GOAL_HALF_WIDTH` (3.1 yd; a good kick ends within about 1.8 of the middle and a miss starts 4.2 out). The camera centre stops at 12 and 108, so the post at 1 or 119 is on screen whenever the ball is inside the 12 and during every kick toward it. `stadium_test` checks the mast, the two caps, the gooseneck and the base at both ends (bent toward the end line) and none at midfield; `special_test` checks that 300 kicks (a third of them the CPU's, aimed the other way) end at the posts' plane, the good ones within `FB_GOAL_HALF_WIDTH` of the middle and the misses outside it on both sides.

## CPU play

`football_live_ai.c` holds everything the CPU decides; it reads only the live state and the match's own RNG,
so a seed still replays identically.

- **Play calling** (`football_live_ai_call`): a weight per play from down and distance (short yardage runs, long
  yardage throws), field position (no deep routes near the goal line, no pitches from the shadow of the own goal),
  and score/clock in the fourth quarter (trailing teams throw, leading teams run the clock). A play it ran on one of
  the last three snaps is much less likely, so drives are not one play repeated.
- **Defense** (`football_live_ai_defense`): blitz, zone or man by situation. Obvious passing downs bring more
  pressure and more zone; short yardage stays tight.
- **Ball carrier** (`football_live_ai_carrier`): follows the called run's route (the side it bends toward is picked
  per snap in `run_side`), leans away from defenders in the lane, slows when one stands square in front of it and
  stays off the sideline. Receivers and runners no longer share one straight line through the middle.
- **QB** (`football_live_ai_qb`): waits for the routes to break (quick routes early, deep and play-action routes
  late), throws to the most open receiver (the QB misjudges openness more the lower his `tha`), takes a smaller
  window as the clock in the pocket runs, reacts to pressure a beat late (a rusher can arrive first: a sack),
  throws the ball away or, with the agility, scrambles when nothing opens.
- **Receivers and blockers**: the targeted receiver runs to the landing spot; the others keep their routes and
  nudge away from nearby defenders. Run plays also use the tight end and receivers as blockers. Each block is a
  contest: strength tilts it, then a random edge sets how long it lasts and how fast a beaten blocker is shed.
- **The catch**: the ball comes down among the closest receiver and the closest defender. Alone under it a defender
  usually intercepts; with a receiver there the defender intercepts rarely or breaks the pass up; otherwise the
  receiver's hands decide.

`tests/ai_test.c` checks the call mix per situation, the anti-repeat rule, the QB timing, and plays 40 mirror
games between two CPU sides (`FootballLive.autoplay`, host tests only; the human is always HOME in the app) to hold
run/pass mix, completion, sack and interception rates, scoring and lateral variety of runs inside bands, and that
the same seeds give identical games.

## Run game

`OFFENSE-AUDIT.md` lists what each offensive play was meant to do and what it did before this section's changes.

- **Alignment.** `arrange()` in `football_live.c` places the five eligible players from the play's alignment (`football_playbook_alignment_for`):
  Spread (the old 2x2), Trips, Tight (tight end on the line with a wing behind him, the back straight behind the QB) and Jet. A run uses
  its usual alignment, or its alternate a third of the time, and the whole picture is mirrored about the middle of the field half the time.
  `snap_x/snap_y` hold where each player stood; routes, man coverage and the route lanes all read them, so nothing may assume that WR1 is on
  the low side. Passes have their own alignments (see Pass game).
- **Handoff.** A run no longer gives the ball to the runner at the snap. It stays on the QB (`carrier` is the QB, `hand_to` names the runner)
  while the runner goes to the mesh point beside the QB (`football_live_mesh_point`, per play in `football_playbook_handoff`: the side, how far
  across, and a delay). The runner becomes the carrier within 1.2 yd of it or after `FB_LIVE_HANDOFF_MAX` (1.1 s), and a human gets control
  then; before it his input is ignored. The runner is not a blocker until then. The line cannot tell run from pass yet and keeps coming at
  40% speed (the draw is built to fool it: its handoff is delayed 0.25 s and the rush keeps full speed). A QB brought down with the ball is a loss on a run, not a sack.
- **Lead blockers and strong side.** Toss, Power, Counter and Outside Zone send the wing (WR3, who lines up on the tight end's side) ahead of the
  runner, and the Jet Sweep sends the RB; the escort goes for the defender nearest the runner's path four yards on
  (`lead_actor`/`football_live_block_target`). These runs go to the strong side, the side of the tight end: `run_side` is chosen so that the
  end of the called path lands there. Other runs still bend either way.
- **The sweep.** The slot receiver lines up behind the line on the weak side of the QB (WR3, 3.5 yd back), takes the ball crossing in front of
  him, and runs the edge behind the line before turning upfield; the RB lines up on the strong side to lead, the TE and WR2 seal. It is an edge run
  now, no longer a sure gain: about 0.5 yd a carry for the CPU, 2.6 for a steered runner, with plenty of losses.
- A lateral leg of a run (the sweep, toss, outside zone) eases off the dodging in `football_live_ai_carrier` while the defenders are still
  downfield.

`tests/run_game_test.c` covers the alignments (no overlaps, inside the field, both mirrors, strong side), the handoff (ball on the QB, runner not
a blocker, control passes, input ignored, draw later than dive) and the balance of the eight runs (no run is a free yard or a certain loss).

## Pass game

- **Routes.** Each of the twelve concepts sends the five eligible players on five different routes (`support[]` in `football_playbook.c`: WR2, WR3,
  TE and RB rows; WR1 runs the play's own `route[]`). The back is the checkdown or flat outlet on every concept but the screens (never past 8 yards),
  no two receivers share a coordinate, and every route stays inside the field in each alignment its play uses. Routes are relative to the player's own
  spot and inside-positive, so they hold in every alignment and mirror. Routes that sit in a window instead of running through it (`football_playbook_settles`):
  Stick, Curls, Smash, PA Cross, Shallow Cross, Bubble. Mesh and Shallow Cross, and HB Screen and WR Bubble, no longer share routes.
- **Alignments.** A pass uses its usual alignment or an alternate a third of the time (Spread, Trips or Tight, `football_playbook_alignment_for`), mirrored half the
  time. Smash and Bubble avoid Trips (the slot runs to the sideline) and Flood avoids it too (the TE crosses the field); `tests/pass_game_test.c` checks every route
  against the field edge and against each other in both alignments of every concept.
- **Play action** (PA Cross, PA Post). The back's route runs through the mesh point beside the QB. For `FB_LIVE_FAKE` (0.8 s) the zone linebackers step up
  toward the line and the safeties half as far (`football_live_fake_active`, `bite` in `football_live_defense_intent`); man coverage keeps its men. The CPU
  QB waits `FB_LIVE_FAKE` longer before he looks for the open man (`football_playbook_window` plus the fake).
- **HB Screen.** The QB waits 1.45 s (a bubble throws at once). After `FB_LIVE_SCREEN_RELEASE` (0.5 s) the three linemen who lined up nearest the back's
  landing spot leave their men and set a wall three yards downfield of it (`football_live_screen_wall`); the other two keep the pocket. After the
  catch every eligible player and lineman blocks as on a run. WR Bubble: WR1 and WR2 stem to the corners and sit there (they block once it is caught), WR3 swings
  out behind them.
- Quick-game sacks are rare by design (Stick, Mesh, Curls, screens 0 to 0.4%); the deep and slow concepts carry the sack risk (Flood 12%, PA Post 9%, PA Cross 8%, Four Verticals 6%).
  `football_playbook_window` replaces the `gain` formula for the CPU QB's wait only for the screens; the other concepts still derive it from `gain`.

`tests/pass_game_test.c` covers all of it (routes spaced and in bounds, distinct per concept, alignments and mirrors, the fake and its bite, the wall, settling routes
from a goal-line snap).

### Route lines before the snap

While the play is set and you are on offense, the top screen draws where each eligible player is called to go (`route_lines` in `football_live_art.c`, fed
by `football_live_route_line` in `football_live_physics.c`). A pass shows five dotted lines, one per receiver, from his own spot along his own route (inside
toward the middle, the same clamp the receiver's steering applies), a square where he stops and three fainter dots when he runs on upfield. A run shows one
line, the runner's: his way to the mesh point beside the QB and on along the called path (the sweep's runner is WR3, the others' is the back). The primary
read, the route the play card shows, is gold. The lines are the plan, not a prediction: coverage and blocking bend the real path, and the lead blocker of a
run (the sweep's back, the wing) has no line. They are gone from the first frame after the snap, and are not drawn for the CPU's offense or for kicks.
Dots off the screen are skipped; in the test field no play adds more than 131 rectangles to a frame (a plain frame is 163), and only while the play is set. `football_live_mesh_point_for` lets the screen ask for the handoff point
before the snap, when `hand_to` is still empty. `tests/route_line_test.c` (every play, 40 spread seeds, both sides) and `tests/live_art_test.c` cover them.

## Weather and terrain (lorenzo's design 2026-12-19)

`football_weather.c` (types in `football_field.h`) holds when a condition is in force and what it does to the players; the screens for it (`game/source/football_live_screen.c`) come one PR at a
time: the Field page and the summon message (below) first, then the base colours, the visuals and the draft tags.
Nothing is in force at kickoff, there is no stadium weather, and a match with nothing in force plays exactly as it did before. A Pokemon whose ability can set one (`football_field_ability`:
Drizzle rain, Drought and Orichalcum Pulse sun, Sand Stream and Sand Spit sandstorm, the Surges, Hadron Engine and Seed Sower a terrain, Desolate Land, Primordial Sea and Delta
Stream a *locked* weather, Cloud Nine and Air Lock clear the weather) may do it **once a game**, at the playcall: `football_weather_options` lists what a team can do,
`football_weather_choose` records one pick (a team makes one a play, a weather or a terrain), and `football_live_call` / `football_live_special` resolve it
(`football_weather_commit`) before the line-up is set. The condition lasts **the half it was set in** (`football_weather_half`: overtime is the second half;
`football_weather_expire` runs whenever a play lines up). Either team can override the other's, a weather and a terrain never conflict, and what is already in force cannot be set again.
If both teams pick a weather (or both a terrain) in the same play the **slowest summoner** (lowest `spd` attribute) stays, a tie is a coin from the match's random
stream, and a locked weather beats an unlocked one; every Pokemon that picked has used its turn. A locked weather (Desolate Land and the others) cannot be overridden or
cleared until the half ends. `field.note[]` lists what happened for the message before the snap (the overridden one first, the one that stays last).

The abilities are per match (`FootballLive.ability[side][member]`, not saved, worked out again on load): the home team's from the roster form and its ability slot (a mega holder's
from the mega form), the opponent's one of its form's distinct abilities picked by a hash of the round's seed, never the match's random stream. The CPU (`cpu_pick`) sets a weather when none is in
force or the other team set it, then a terrain on the same rule, never clears one and never reads the human's pick. A call taken back (`football_live_undo`) takes the pick, the used
marks and the CPU's choice back with it (`undo_field`). The field is in the checkpoint from save version 5 (`weather`, `terrain`, `locked`, `half`, who set each, and the used
masks; an older save loads with an empty field).

The conditions: Harsh sunlight, Rain, Sandstorm, Snow (Snow Warning; no Hail) and Strong winds, and the terrains Electric, Grassy, Misty and Psychic. Forecast does nothing.

### What they do

Every number is in `FootballWeatherTuning` (`football_weather.h`, defaults in `football_weather.c`). **His** are lorenzo's; **mine** he left to me ("plausible numbers that don't make the
game broken") and were set by `make -C football-core weather-tune GAMES=300` (`tests/weather_tune.c`): whole AI-vs-AI games on mirrored attributes, one condition forced, against the
same seeds in clear weather. A percent is of the attribute (like Film Study's) and points are added after it, capped 1..99 (`football_weather_attributes`, applied to the 22 on the
field in `arrange`, before Film Study's read). A terrain only touches **grounded** Pokemon: not Flying types, not Levitate.

| Condition | Effect |
|---|---|
| Harsh sunlight | Water types (not part Fire, not with Chlorophyll, Solar Power, Leaf Guard, Flower Gift, Heatproof, Thick Fat or Well-Baked Body: **mine**, "their ability overrides this") lose 5 points on every attribute (**his**). Throws of 20 yards or more get 0.20 yards of extra error per yard thrown, none for a Fire-type QB (**mine**, the 12% he asked for in "10-15%": the deep completion rate falls from 56% to 49%). Chlorophyll +20% spd, Steam Engine +20% spd. Dry Skin -15% tak and sta |
| Rain | Fire types (not part Water) lose 5 points on every attribute. A tackle makes the carrier fumble 30 in 1000 times instead of 8 (**mine**: about 1 a game instead of 0.3), a contested catch is dropped 6 points more often (**mine**, about 2 points of completions), a field goal counts 5 yards longer and its range is 5 yards shorter (**mine**; short kicks keep their odds). Water types are unaffected by these three. Lightning on 7% of the plays (**his**): it strikes the ball carrier in the first one to one and a half seconds, waits for a catch if the ball is in the air, and halves his speed, or 1.3x if he is an Electric type or has Lightning Rod or Volt Absorb. Swift Swim +20% spd, Steam Engine +20% spd, Rain Dish and Dry Skin +15% tak and sta. **No Water speed boost** (his decision) |
| Sandstorm | Everybody but Ground, Rock and Steel: cth, tak and tha -20% (**mine**). Ground and Rock: +15% on spd, agi, str, tak and sta (**his**). Sand Rush +20% spd, Sand Veil +20% agi, Sand Force +20% str |
| Snow | Ice types +20% tak and sta, everybody else -5% spd (**his**). Slush Rush +20% spd, Ice Body +15% tak and sta |
| Strong winds | Flying types +20% spd (**his**). Throws of 20 yards or more: error x1.5 plus 0.40 yards per yard thrown (**mine**: deep completions fall from 56% to about 39%, interceptions up half). A punt's length swings up to 8 yards either way, a goal kick's real chance up to 20 points either way around the one shown (**mine**) |
| Grassy terrain | Grass +15% spd, every other grounded Pokemon -15% (**his**) |
| Electric terrain | Grounded Pokemon +5% spd and agi, Electric types +15% instead (**his**, after his correction of 0.5 to 0.05). Surge Surfer +20% spd |
| Misty terrain | Fairy types +5 points on every attribute (**his**, "flat 5 point"); grounded Dragons -20% on every attribute (**his**) |
| Psychic terrain | Psychic types +30% cth and tha (**his**). No block of priority moves: football has none |

**Protosynthesis** (harsh sunlight) and **Quark Drive** (Electric Terrain) add +20% to the holder's single highest attribute (the first of the eight on a tie): his card answer of 2026-12-20, the size of the speed abilities; Quark Drive needs the terrain up, not the feet on the ground (Iron Jugulis flies), and a Water type with Protosynthesis still loses its 5 points. **Flash Fire** does nothing in the weather (it was on the sun-proof list by my mistake, labelled "shrugs off the sun"). The ability speed boosts (Swift Swim, Chlorophyll, Sand Rush, Slush Rush, Surge Surfer) are +20% spd for the holder (**mine**). Measured as a whole team holding the ability, in mirrored
games: +10% wins 64% of the games, +20% 75%, +30% 83%, so a single holder's +20% is small and a team full of them is not.

**Steam Engine, Sand Veil, Sand Force** (his playtest 2026-12-22, his card answer the same day; they did nothing before): there are no moves in football, and in the base game Steam Engine fires when a Water or Fire move hits the holder, so it is +20% spd in rain and in harsh sunlight (the weathers that power those two types), his pick of two options; Steam Engine does nothing in sand, snow or on a terrain. In a sandstorm **Sand Veil** (evasion) is +20% agi and **Sand Force** (move power) +20% str, on top of the type's own sand bonus or penalty and for every holder whatever its type (the base game limits Sand Force to Rock, Ground and Steel moves; 18 of its 20 forms are those types anyway). All three are `speed_ability` / `sand_ability` (20) in the tuning table and the draft says "Faster in Rain and sun", "Elusive in a Sandstorm", "Stronger in a Sandstorm". The draft's effect line now tells a standout on its own: when one of the five physical attributes changes by 3 or more points more than the next biggest it comes first ("SPD +23, Other physical +7 to +8": Excadrill with Sand Rush; before, "Physical +7 to +23" hid it), and when all eight changed and five or more by the same amount the odd ones come alone and the rest as "Others" ("SPD +7, Others -5": Carkol's Steam Engine in rain against the Fire type's loss).

**Passives** (his playtest 2026-12-20, Regieleki's Electric Surge): a drafted Pokemon has its passive when the profile has it unlocked (`football_roster_passive_on`; Classic also wants the enabled bit, but football has no toggle, so lorenzo's answer of 2026-12-21 is: unlocked is enough). The roster mon carries `passive_flag` (saved with it; a checkpoint drafted before has none), `FootballLive.passive` holds it for the home team (the opponent has none), and every effect above reads the ability OR the passive (never twice). On the Field page a member offers its own ability when that sets or clears something, else its passive (`football_weather_summoner`); the row says ", passive" and the draft marks and tip say "Passive". A mega keeps its member's passive.

The summary cheat sheet for the screen: `football_weather_actor_trend(m, actor)` is +1, -1 or 0 by the sum of what the conditions change in an actor's attributes (buffed, debuffed, untouched).

### The Field page and the summon message (screen)

The playcall (offense and defense, not the try after a touchdown) gets one more page, **Field conditions**, after the plays (and after special teams on offense). It is there only when a
Pokemon of the human's has a summoning ability left (`football_weather_options`) or a weather or terrain is in force, so a match with neither shows no extra page. Its header's right side
names what is in force ("Rain", "Rain + Grassy Terrain"); each row is a Pokemon of the human's that could change it this play ("Pelipper (Drizzle): Rain", "Clear the weather" for Cloud Nine
and Air Lock while a weather is up). A, or a tap on a row, **arms** that Pokemon for the coming play (value "Armed"); A on the armed one takes it back, and A on another replaces it: one
pick a play (`football_weather_choose`). With nothing left to use, the page is a status: what is in force and until when ("until halftime", "until the end of the game"; "Nothing can
change this weather" for a locked one). The pick is resolved by the call, together with the CPU's own.

After the call the **summon message** plays on the top screen in the scoreboard's place (lorenzo 2026-12-22: it "doesnt need a floating window and could substitute the scoreboard momentarily": one centred line in the scoreboard's window, shrunk to fit, `FootballRenderer.message`), once for each thing that happened (`field.note[]`, the overridden one first): "Pelipper summoned the
rain", "Opposing Tyranitar whipped up a sandstorm", "Groudon made the sunlight extremely harsh", "Pelipper cleared the weather", "Tapu Koko charged the field with electricity". The snap waits
for them (the sim does not advance): each shows for 1.6 s, A or a tap goes on to the next, and B (or the left button) takes the whole call back, summon included (the Pokemon is armed again).
While a human defends, the CPU's snap waits the same way. The scoreboard's second line names what is in force at its right edge ("RAIN + GRASSY"). **Base colours** (lorenzo: "a color change to their base before the snap, so you can see who is being debuffed and buffed in both your team and the opponents"; no arrows): at the
playcall and the set formation, the turf shadow under each of the 22 players turns **green** when the conditions in force help him and **red** when they hurt him
(`football_weather_actor_trend`: the sum of what they change in his attributes), a little larger so it reads. The screen puts it in `FootballRenderer.base[]` every frame, so the art
needs no engine; it is plain while a summon message is up (the field changes after the message), once the ball is snapped, and when nothing is in force. The colours are mine
(green and a red that is not the away team's bar under the feet); the status page of the Field page says what they mean. **What the field looks like** (lorenzo: "terrains ... a change of hue of the field, with some further particle effects"; no art from him, everything is plain rectangles in
`football_live_art.c`, `field_effects`): a tint over the field (Harsh sunlight warm, Rain dark blue, Sandstorm tan, Snow pale blue, Strong winds grey; Electric yellow, Grassy green,
Misty pink, Psychic purple) and small things moving through it, from the animation clock so they go on during a message: rain streaks, sand specks, snow flakes (swaying), wind
streaks, electric sparks (flickering), leaves, mist puffs, psychic motes; the sun is a tint and a glare in the corner. At most 36 particles of a weather and 14 of a terrain (both can be
up), so a frame gains at most about 52 rectangles; the Old 3DS cost of them is **not measured**. A weather and a terrain stack. **A terrain is on the turf between the goal lines, and is
submitted first** (lorenzo 2026-12-22: "the sprites have a square around them that doesn't change colour with the terrain", "the end zones should not change colour", "if a weather is
set on top of a terrain you lose all visual cue"): the tint covers the 100 yards from goal line to goal line, not the end zones, and `terrain_on_ground` runs right after the stadium
(`football_live_art_top`), before the lines, the bases, the sprites and the weather. My reading of the first and the last: citro2d tests depth, so a rectangle drawn later at a lower
depth than one already drawn is hidden where that one is, transparent corners included; drawn after the players the tint (depth .035) was missing under each sprite's square, and drawn
after the weather's tint (.44, over the whole window) it was missing everywhere. `live_art_test` fails any rectangle at the terrain's depths that comes after one of a greater depth;
**not seen on a console**. The screen puts what to show in
`FootballRenderer.weather/terrain`: what is in force, except under a summon message, which shows the field from before the call (`undo_field`) until it has been told, so the visuals
change after the message. The scoreboard's tag follows the same. **Lightning**: the frame the match says a player was struck (`zap_actor`) the screen starts a half-second flash
(`FootballRenderer.flash`, once a play): a white wash over the field, a bolt down to the player, and PARALYZED (speed halved) or OVERCHARGED (Electric, Lightning Rod, Volt Absorb) in a box over
him for the rest of the play. There is no sound for it (no thunder sound in the pack). The tests are the Field page, base and visuals blocks of
`tests/live_screen_test.c` and the tag, notice, base and weather blocks of `tests/live_art_test.c`; `tests/field_screen_plant.sh` plants 131 faults, every one must fail them.

### The draft: weather marks and the ability picker (screen)

lorenzo (2026-12-19): the draft shows "if a Pokemon (or a future evolution) can set weather or carries a weather-related ability", and he chose an **ability picker in the draft**
(before it, the draft took the first ability the profile allowed, so a Wingull could never be a Drizzle Pelipper). `football_weather_draft.c` has the engine side:
`football_draft_abilities` (the abilities a profile lets a species be drafted with: slot 0 first, 1 second, 2 hidden, an ability once), `football_weather_draft_note` (what the ability of a
slot brings now, and the best a form it evolves into brings in the **same slot**, the way an evolution keeps its slot; the walk goes up to four steps) and `football_weather_draft_summary`
(the best over the allowed slots, for the list). `football_weather_ability_role` says what an ability does: sets a weather or terrain (`FB_ROLE_SETS`), clears the weather (Cloud Nine, Air Lock:
`FB_ROLE_CLEARS`) or does something in one (`FB_ROLE_USES`: the speed abilities, Protosynthesis and Quark Drive, Rain Dish, Dry Skin, Ice Body, the sun-proof list, Levitate in a terrain, Lightning Rod and Volt Absorb in
lightning), with the words for the tip and a one-word tag. `football_roster_starter_slot` is the starter of one slot; `football_roster_starter` still takes the first allowed.
The screen (2026-12-21 grid, below): a small dot in the corner of a cell, blue for a Pokemon that sets or clears a condition, green for one that does something in it (the stronger of what it is now
and what a form it evolves into brings); the top panel has the ability that will be drafted under the name of the position it plays best, with "(2/3)" when there is a choice; the tip bar says
what the ability brings ("Drizzle: Sets Rain, once a game", "As Pelipper (Drizzle): Sets Rain, once a game"); **SELECT, ZR or a tap on the ability button in the top band** go to the next ability
(SELECT, because the Old 3DS has no ZR), A drafts it (`ability_index` of the roster member), and a pick is kept for a species while the cursor is away. `tests/weather_draft_test.c` (engine,
over every draftable species, and a drafted Wingull reaching the match as a Pelipper with Drizzle only from its second slot), the draft block of `tests/live_screen_test.c` and
`tests/weather_draft_plant.sh` (88 faults, every one must fail them).

### The draft list: a grid with a filter and a sort (2026-12-21)

lorenzo (2026-12-21): the draft had "no way to quickly access a pokemon, sort them out, only select some", and the typing-boosted stats were not shown. The list is now a grid like the Pokedex's
(`game/source/football_draft.c`): nine columns of 34 px and four rows of icons with the cost under each, a white frame on the highlighted one, a scroll bar; the D-pad moves in it (left and right
wrap the whole list, up and down keep the column and wrap), **L and R page** by four rows, a tap on a cell moves to it and a second tap drafts it. **X or the Filter button** opens the menu of the
Pokedex's shape (position, type, generation, rarity, weather role, already picked, "only what the points left pay for", sort, order, reset); a column with several choices opens a list of `[x]` toggles
and the last one on stays on. **Y or the Sort button** steps the sort (number, cost, name, then each of the eight attributes, best first with Order: Descending); a new sort or filter starts at the first
species, a pick or an undo keeps the cursor. The button says "Filter (n)" for the n filter columns that are not at their default (the sort is not one: it has its own button). The model is
`football_draft_list.c` (plain data, `tests/draft_list_test.c`, with 42 planted faults in `tests/draft_screen_plant.sh`).

The top panel shows what typing does (`football_weather_draft_effects`, the same code as the match, via `football_weather_preview`): "Type +10% as RB" is the position fit the types give to the position it
plays best (`football_stats_type_scalar`; typing in the engine only moves that fit, never the eight attributes), and "On the field:" lists the weather and terrain conditions that change its attributes, the
biggest first, as "All -5", "Physical +4 to +9" or single attributes ("TAK -5 THA -6"), at most four lines and "+N more conditions" past that. Every one of the 571 base species and ability
combinations changes under at least one condition, so the sentence for none is never shown on today's data. Fonts are the game's pixel font (`football_menu_pixel*`, 8 px, cut with ".." instead of shrunk), the
windows are `WIN_NORMAL`. The pixel text width on a console is **not measured** (the host test estimates 4 px a character, the font is about 5 to 6), and the draw cost on an Old 3DS is not measured.

### Tests

`tests/weather_test.c` (activation), `tests/weather_save_test.c` (the field, abilities and types after a save) and `tests/weather_effects_test.c` (the table above, one line per row, plus throws,
catches, kicks, lightning and 60 whole games in rain). `tests/weather_plant.sh` plants 21 faults in the activation and `tests/weather_effects_plant.sh` 50 in the effects; every one must fail
its test. The draft draws the ability of the first unlocked slot, so a species whose summoner sits in a later slot (Pelipper's Drizzle is slot 2) does not summon for the human until the
draft can pick the ability.

## Special teams

`football_live_special.c` plays punts and field goals. The playcall has a third page, SPECIAL TEAMS (Left/Right
or tap the page hint); the CPU decides by itself on fourth down (`football_live_ai_special`: kicks inside its
kicker's range, goes for it on short yardage past midfield, never punts in overtime or when only a touchdown
helps late). A punt can be called on any down; a field goal only from inside 62 yards of kick length (line of
scrimmage to goal line, plus 17 for the end zone and the holder).

The kicker is the QB slot of the offense unit, so `thp` is leg strength and `tha` accuracy. The kick happens a fixed
time after the snap (1.45 s punt, 1.05 s field goal); until then the five-man line holds the closest rushers, and a
rusher who reaches the kicker blocks the kick (a human rusher can dive with A to try). Punt length is
`34 + thp/4` yards from the line of scrimmage with a few yards of variance; near the goal line the punter pooches
it short or aims for the corner rather than kick into the end zone. A human punter aims left/right with the
Circle Pad. Field goal chance is `98% - 1.55% per yard past 20` plus the kicker's `thp`/`tha` over 50.

Stages (`FootballLive.stage`): SNAP (line holds, rushers rush), FLIGHT (the ball flies, the landing spot is
`to_x/to_y` and is drawn as a marker), ROLL (nobody under it: it bounces on and is downed) and RETURN. The returner
(FS slot) runs to the landing spot; a catch inside 2.4 yards is a fair catch (the human presses A; the CPU does it when a
gunner is near or the catch would start in its own shadow), a muff (worse hands, a gunner on top of him) that either
team can recover, or a return. A return **flips `rules.offense` to the returning team**, so its carrier, blockers
and the kicking team's pursuit are the ordinary run-play code; `finish()` hands the end of the play to
`football_live_special_finish`. A kick into the end zone is a touchback to the 20, out of bounds is spotted where it
crossed the line, and a return can score a touchdown.

All rules changes go through `football_rules_possession` (punt/miss/block/muff/touchback: first and ten for the
receiver), `football_rules_field_goal` (+3, other team at its 25) and `football_rules_touchdown` (a return), which
share the clock, quarter, half and overtime logic with `football_rules_advance`. The dead-ball banner (`FootballLive.event`:
PUNT n YDS, FAIR CATCH, TOUCHBACK, BLOCKED, FIELD GOAL, NO GOOD, plus TOUCHDOWN, INTERCEPTION, SACK, FUMBLE, SAFETY after
ordinary plays) is drawn by `football_live_art_top`. `tests/special_test.c` covers the formation, snap timing, blocks,
fair catch with a steering human, returns, the field goal curve, the CPU's fourth-down choices and 30 whole CPU games.

## Touchdowns, tries and kickoffs

A touchdown is six points (`rules.td_points`, set by `football_live_begin`; the older six-player mode keeps its flat seven).
When the ball is dead after the score, `football_live_after_play` records what comes next in `FootballLive.after`:
`FB_AFTER_CONVERSION` after a touchdown (including a return touchdown and a defensive one), `FB_AFTER_KICKOFF` after a
field goal, a safety or the half. Nothing follows in overtime, or on the play that ends the game: those touchdowns are
worth the full seven, which is how `football_rules.c` scores a touchdown whose clock runs out the game or an overtime
possession. The next `CALL` (`begin_next` in `football_live.c`) then sets the state up.

**The try (`conversion` 1).** The scorer is offense on the 4-yard line and `football_live_call` is refused until it
chooses: `football_live_special(FB_SPECIAL_EXTRA_POINT)` (a kick from the 15 through the field-goal formation, 32 yards
of flight, chance `98% + the kicker's thp/tha over 50`, no distance penalty: about 93% with average legs; a rusher who
reaches the kicker blocks it) or `football_live_go_for_two` (`conversion` 2, then an ordinary playcall; two points if the
carrier or the catch crosses the goal line, nothing otherwise). A straight run from the 4 scored 62% in testing (93%
from the 2, the NFL spot, which was too easy here); the CPU's own plays score about 18%. `football_live_ai_goes_for_two`
decides for the CPU: only from the fourth quarter down by 2, 5, 8, 10 or 13 after the touchdown, and 4% of the time
(12% when 9+ behind) earlier. A try never runs the clock. `football_rules_conversion` books the points and gives the other
team the ball at its 25 until the kickoff decides the real spot.

**The kickoff (`FB_SPECIAL_KICKOFF`).** The team that scored (or conceded the safety, or the home team at the half)
kicks from its 35; rules.offense is the kicker until the catch like any kick. Ten coverage men line up abreast with the
kicker four yards behind the ball, the receiving team in a front line ten yards away, a second line, two corners and two
returners on its 5 and 10. The kick comes 1.1 s after the human presses A (the CPU 1.2 s after the set); the run-up is
scripted, and the line starts to run 0.6 s in. Length is `49 + 0.18 thp +/- 7` yards and a human aims it left/right with
the Circle Pad (a full push runs to the sideline and can go out of bounds, which gives the receiver the ball at the 40).
In the end zone it is a touchback to the 25. The deep man nearer the landing spot runs to it while the rest of the
return team falls back into a wall in front of the catch, and the nearest man within 2.8 yards catches it (there is no
fair catch on a kickoff; a muff is rarer than on a punt). A human receiver steers any man, and L/R switch (same order: by distance to the ball). The return is
the ordinary run-play code again, so juke, dive, fumbles, a tackle and a return touchdown all work. The clock runs from the
catch only (touchbacks cost one second).

`FootballLive.event`, `kick_yards` and `return_yards` drive the banners (KICKOFF 58 YDS RETURN 21, EXTRA POINT IS GOOD,
TWO-POINT CONVERSION GOOD / TRY STOPPED). A match is only saved at an ordinary playcall (`football_career_save_ready` refuses a
try), and the match always resumes with `td_points` at six. The opening kickoff is not played: a match still starts with
the home team at its 25. `tests/kickoff_test.c` covers the try (kick, block, two points, both outcomes of a real play),
touchdowns that are worth seven, the second-half and field-goal and safety kickoffs, human kicking and returning, a return
touchdown, 60 whole CPU games where every score is one of the known kinds, and replay determinism.

## Species candy

The human team's Pokemon earn species candy (the candy of the species each member started as, in the profile's starter
data, so it spends on passives and cost reductions like candy from a run) while playing. The engine only names the player
behind a play; the career pays.

- `FootballLive.credits` lists the plays of the last dead ball (at most four: an interception returned for a touchdown is
  two): the defender who intercepted (`FB_CREDIT_INTERCEPTION`), the rusher who sacked (`FB_CREDIT_SACK`) and whoever
  carried the ball in (`FB_CREDIT_TOUCHDOWN`, a return or a defender's touchdown too). A sack in the end zone is a safety and
  is still a sack. `stats[side][member][kind]` is the tally of the whole match (saturates at 255); both teams are tallied,
  only the human team is paid.
- Candy is earned in **points**, not candies: `football_credit_candy` is interception 4, sack 2, touchdown 5 (`FB_CANDY_*`),
  and every one of the 22 also gets 1 point for playing the match and 1 more for winning it. A point adds
  `FB_CANDY_FRIENDSHIP_PER_POINT` (45) to the species' candy bar, which is the starter's friendship in the profile and as long
  as its friendship cap in the classic game (`getStarterValueFriendshipCap` of the starter cost: 25 for cost 1 up to 600 for
  cost 10); a full bar pays one candy and the rest carries over to the next match (`gc_system_add_starter_friendship`, the
  same code the classic friendship gain ends in). So a touchdown is 9 candies to a cost 1 starter, 1.5 to a cost 5 one
  and exactly 0.5 to Yveltal (cost 8, bar 450): two touchdowns were 10 candies to a legendary in the flat version, and are
  one candy now. The 45 is the one number that tunes the whole mode (it was 6, which made a legendary touchdown 0.07; lorenzo
  asked for 0.5 on 2026-10-27, which is 7.5 times everything else too).
- Timing: a career earns the play points on the first tick after the dead ball (`seen_snaps` tells a new dead ball from the one
  already looked at; loading a save sets it, so a resumed match earns nothing twice) and the match points once, when the match
  is over. Earned points wait per member in `candy_pending`; `football_career_flush_candy` moves them to the profile (and
  returns the whole candies that made) and the screen calls it when it writes a checkpoint, just before it saves the profile.
  So the profile never has candy that no checkpoint knows about: quit mid-match and resume, and the plays after the last
  checkpoint are played again and earn again, and nothing is paid twice. The match points are flushed by the shop checkpoint
  after a win and the end checkpoint after a loss. With no profile (`football_career_new(..., NULL, ...)`) nothing is earned.
- `candy_plays` and `candy_team` are the point totals, and `candy_plays_milli` and `candy_team_milli` what they are worth in
  thousandths of a candy (`football_candy_milli`, the species' bar), shown with two decimals on the banner of a credited
  play, the result screen and the end screen (earned, flushed or not); none of them is saved, so they count from the last
  resume. The result screen's team figure before the bonus is paid is `football_career_team_candy_milli`.
`tests/candy_test.c` covers the credit list and tally bounds, a touchdown, a sack by a human defender, a return touchdown, 30
whole games where every credit matches one play and the tallies match the credits, and 8 whole careers (the bar points added
equal the points earned, nothing reaches the profile between checkpoints, the team points and the rest arrive with the shop
or end checkpoint, a resume earning nothing twice, a career without a profile), plus Yveltal against a cost 1 starter (what a
touchdown is worth, a bar filling across matches, many candies at once, a full candy store); `live_screen_test` checks that a
failed checkpoint write leaves the points pending and the saved one hands them over.

## Stat lines

Every Pokemon of a match keeps a stat line (`FootballLive.lines[side][member]`, `FootballLine` in `football_live.h`), the record behind the end-of-match
screens (lorenzo 2026-12-26: "stat lines for every player on your team"). It is a record only: nothing in the match reads it and it draws no random
number, so a match plays out exactly as before (same seeds, same scores, same RNG stream; the tests below prove the counts, and a run of 60 whole games before and after the change, hashing the random stream, the ball and a player every tick, was identical).
The line belongs to the member, not to the slot, so a Pokemon moved to another position at the half keeps one line.

- Passing: `pass_att` (a throw away too), `pass_cmp`, `pass_yds`, `pass_td`, `pass_int`, `sacked`; the same pass is the catcher's `catches`, `rec_yds`, `rec_td`.
  Rushing: `carries` (a QB scramble too), `rush_yds`, `rush_td`; `fumbles` are the carrier's, `forced_fumbles` the defender's hit that caused one.
  Yards are the play's, gross, from the line of scrimmage, exactly what the rules were given (`m->result.yards`).
- Defense: `tackles` (a sack is a tackle), `tackles_loss` (behind the line of scrimmage on a scrimmage play: not on a return, not on a run-back after an interception),
  `sacks`, `ints` (these two are the same numbers as the candy credits), `pass_defended` (the defender nearest where an incomplete pass came down), `def_td` (a pick or a fumble run in).
- Kicking: `fg_att`/`fg_made`, `xp_att`/`xp_made` (a blocked kick is an attempt, a blocked punt a punt of no yards), `punts` and `punt_yds` (gross); returns: `returns`, `ret_yds`, `ret_td` of kickoffs and punts.
- Duels: each time a blocker and a rusher engage, the contest that decides how long the block holds also decides who gets `blocks_won` / `rushes_lost` and who
  `blocks_lost` / `rushes_won` (the blocker's and the rusher's own counts, so a Pokemon who plays both sides of the ball at the half keeps both). No extra random number is drawn for it.
- The two-point try counts like any play (throws, catches, tackles) except that its yards and its touchdown are not counted. A touchdown is exactly one of `rush_td`,
  `rec_td` (with the QB's `pass_td`), `def_td` or `ret_td`; the candy credit total of a member is the sum of the four.
- The human's lines are in the checkpoint from save version 6 (the opponent's are not: a resumed match shows the human's whole match and the opponent's from the resume).
  An older checkpoint loads with every line at zero. Counts are `uint16_t` and stop at 65535; yards are `int16_t`, saved from 0 so every stream word is unsigned.
  A line no match could make (more catches and interceptions than throws, more tackles for a loss than tackles, more kicks made than tried, a word past 16 bits) refuses the whole save.

`tests/match_lines_test.c` plays 30 whole games (the CPU on both sides) and checks every play against what the lines recorded for it (rush, catch, sack, fumble, interception,
incomplete, try for two, punt, field goal, extra point, return, return touchdown), and each game's sums by side (throws and catches, interceptions and sacks, tackles against the
motion record's tackle moments, every touchdown against its candy credit). `tests/match_lines_save_test.c` covers the checkpoint (round trip, the ends of every range, each refusal, a
version 5 save and a version 7 one). `tests/match_lines_plant.sh` changes one hook or one codec line at a time (107 changes) and the tests must fail each.

## Grades and the Offense / Defense pages

After the result panel, A shows two pages, Offense and Defense (lorenzo 2026-12-26: "an mvp in offense and defense screen at the end of the game, with stat lines for
every player on your team and ratings from F to S"). The top screen is a striped table of the eleven Pokemon of the unit (position, name, the figures of his match,
grade, and the MVP's gold tag); the bottom screen is the card of the one under the cursor (Up/Down, or the two buttons; it starts on the MVP): his picture on the
platform every big Pokemon stands on, his grade, what it means, his figures. L/R switch the unit, B goes back a page, A goes on (Offense, Defense, then the
team's progression). The pages are `game/source/football_mvp.c`; `football_live_screen.c` only decides when they show and loads the picture.

**How a grade is worked out is my own formula, for the screen only: lorenzo gave none (2026-12-26), nothing in the match reads it, and it is in one file
(`src/football_rating.c`) to change.**

1. A line is worth points (tenths): a passing yard .05, a completion .3, an incompletion -.2, a touchdown 4 (pass) or 6 (rush, catch, return, defensive), an interception thrown -4,
   a sack taken -1, a rushing or receiving yard .1, a catch .5, a fumble -3, a return yard .05, a field goal 3 (a miss -2), an extra point 1 (a miss -2), 4 punt yards .1,
   a block won .1 (lost -.1), a tackle 1, a tackle for loss 1.5, a sack 3, an interception 6, a pass defended 2, a forced fumble 4, a rusher's win .1.
2. The points are ranked among what Pokemon of the same position group got in matches the CPU played against itself (`usual[]`: the value at 0, 5 ... 100% of 300 games,
   per group: QB, RB, receivers (WR and TE), OL, DL, LB, CB, S). That rank, 0 to 1000, is the standing: where this match falls among the matches of that position.
3. The standing gives the grade: S is the best 5% of matches of a position, A the next 10%, B the next 20%, C the middle 30%, D the next 20%, E the next 10%, F the worst 5%.
   The MVP of a unit is the highest standing (a tie: more touchdowns, then the lower slot).

So a grade means the same for every position (a lineman's C is as common as a quarterback's C), a quiet match is a C or a D, and the MVP of a poor match can be a C
(the page says "better than 53% of RB matches" so the letter is never a mystery). `make -C football-core rating-calibrate GAMES=300` measures `usual[]` again
(after any engine change that moves the stats), and `tests/rating_test.c` plays 300 other games and fails if the grades stop falling in those shares.

`tests/rating_test.c` pins what each stat is worth, each position's slots, the lookup (with tables that repeat a value), the cuts between the letters, the MVP and its
tie-breaks, the figures printed for each position (every cut-off space) and the spread of grades over 300 held-out games; `tests/rating_plant.sh` changes one thing at
a time (187 changes). `tests/live_screen_test.c` drives the pages (keys, touch, the picture, the platform's one height, the table's rows and stripes) and
`tests/mvp_screen_plant.sh` changes one thing at a time in the pages and their wiring (119 changes).

## Halftime

lorenzo (2026-12-26): "a screen that notifies the coming of halftime, and you being able to switch positions for the next half". The clock rolls into the third quarter on the play that
ends the half (a touchdown on it is followed by its try, played in "quarter 3"), and the dead ball after that play, or after that try, is where the match waits.

- **The engine.** `FootballLive.halftime` (`FootballHalftime`) is OFF after `football_live_begin`, so every host test, demo and the CPU-only matches play straight through, byte for byte
  as before (`halftime_test` compares 40 whole games armed against unarmed: same score, plays, random state and lines). `football_live_halftime_arm` sets ARMED in the first half and DONE
  in the second (so a checkpoint, which is only ever taken at a call, resumes right). Armed, the end of the dead-ball hold in the third quarter with no try owed turns it to WAITING:
  `step` then returns at once, nothing moves and no random number is drawn, however long it takes. `football_live_halftime_continue(match, lineup)` checks the lineup is each of 0..21
  once (NULL keeps the one the match has), copies it to the human's `lineup`, sets DONE and sets the kickoff up at once (`begin_next`), so the actors of the second half are the new
  ones when it returns. Stat lines, attributes, credits and the weather abilities are kept by member, so they follow a Pokemon to its new position. The opponent's lineup never changes.
- **The career.** `football_career_halftime_continue` hands the roster's lineup (what `football_roster_assign` changed) to the match, so a checkpoint of the second half has it. Nothing
  is saved while it waits (the ball is dead, and a checkpoint needs a call).
- **The screen** arms the match when it starts or is picked up (`update`), and when it waits shows a card (`football_half.c`): on top the banner with the score and the first half of
  the human's team (passing, rushing, receiving, defense, kicking, giveaways, summed over the 22) and who kicks off; on the bottom "Change positions" and "Second half" (A, or a tap; up
  and down move). "Change positions" is the lineup screen's own list, picture, keys and buttons ("Auto-assign" / "Cancel", "Second half"), run with the career's phase read as the
  lineup's for the length of a call, so the career stays in its match (a real lineup phase could be saved and resumed as a new match). B puts a held Pokemon back, then returns to the
  card; "Second half" (or the lineup's right button) starts it, and every one of the 22 sprites is loaded again for the place it plays now.
- **The grades** read the lineup the match ends with, so a Pokemon moved at the half is graded in its last position's group, for the whole match.
- **Tests.** `tests/halftime_test.c` (arming, the wait, nothing moving, the try before the wait, a pick-up in the second half, bad lineups, the new actors); `tests/halftime_plant.sh` changes
  one thing at a time in the engine (29 changes); `tests/live_screen_test.c` drives the card, the lineup, both ways of starting the second half, keys and touch;
  `tests/halftime_screen_plant.sh` changes one thing at a time in the card and its wiring (112 changes). Not seen on a console.

## A finished playoff starts over

lorenzo 2026-11-08: after a playoff was over, the next visit to Football offered the finished run again and the only way to a new
one was "Delete live playoff save" in the pause menu. Cause: the end screen (`FB_CAREER_END`) is a safe checkpoint, so it was
written to `football_live.sav`, and that checkpoint loaded straight back onto the end screen every time.

- Leaving the end screen (A, a tap, the pause menu's save-and-return) calls `leave_playoff` in `football_live_screen.c`: the
  checkpoint is written once more first if it is behind or a write failed (the last match's candy and vouchers reach the profile
  with it; if that write fails the player stays with the notice), then `clear_checkpoint` removes `football_live.sav`, `.bak` and
  `.tmp`. The pause menu's return-without-saving also removes it when the end checkpoint is the one on disk (`end_checkpoint_saved`).
- A checkpoint that loads on the end screen (left by an older version, or by a power cut there) is discarded when the screen opens:
  the files go and a new career starts at the draft. A removal that fails is harmless, the next load discards it again and the first
  checkpoint of the new playoff overwrites it.
- Mid-playoff nothing changes: the pause menu's return keeps the checkpoint, Football resumes it, and "Delete live playoff save" stays
  for abandoning a run on purpose. `live_screen_test` covers every way out of the end screen, a failed end write, a stale end
  checkpoint and a resumed unfinished one.

## The thirteen opponents

lorenzo 2026-11-09: the playoff is 8 + 4 + 1 = 13 matches (his "12 games" was a miscount; the coordinator told him it would be 13), one against each trainer of
the Kanto line-up in the classic game's order (`football_opponent.h`, the table in `football_live.c`): Brock (Rock), Misty (Water), Lt. Surge
(Electric), Erika (Grass), Janine (Poison), Sabrina (Psychic), Blaine (Fire), Giovanni (Ground), then Lorelei (Ice), Bruno (Fighting), Agatha
(Ghost), Lance (Dragon), and the Champion Blue. The type of each is the classic game's own specialty type (`pr_trainer_specialty`, checked by
`opponent_test`). `football_live_begin` lists the Pokedex forms that fit the round's opponent (`football_opponent_form_fits`: a form of the
type, or for the Champion, who has no type, a form with a base stat total of `FB_CHAMPION_MIN_BST` = 580 or more, about one form in six: a
stacked team) and each of the 22 opposing players takes one by a single random draw, as before, except that no species plays twice for a team (lorenzo 2026-11-10: the draw picks where to look in the list, and the first form of a species the team does not have yet from there is taken). Every round still scales the opposing
attributes by 1 + 0.0625 per round after the first (round 13: x1.75, capped at 99), so team strength climbs from about 37 per attribute
(Brock) through 56 (round 7) to 83 (Blue). Those two numbers are the tuning knobs (`FB_CHAMPION_MIN_BST` and the 0.0625 in
`football_live_begin`). Before each match the top screen shows an opponent card (`opponent_card` in `football_live_screen.c`): the trainer's
portrait from the pack (`images/trainer/...`; nothing is drawn when the pack lacks it), the role, the name, the type of their team and the
round. Levels cap at 100 by round 10 (`GC_FOOTBALL_LEVELS_PER_WIN` is still 10 a win) and `gc_football_award_*` accept rounds up to 13. A
saved playoff keeps its round and wins, so one saved before this change resumes where it was and plays on to round 13; the older six-player
season is still seven matches.

## Egg vouchers

lorenzo 2026-11-09 (it was one Regular per win and a Premium at the seventh while the playoff was seven matches long): the playoff is thirteen
matches, and beating a Gym Leader (rounds 1-8) pays one Regular voucher (`GC_VOUCHER_REGULAR`, "Egg Voucher"), an Elite Four member (9-12) one
Plus voucher (`GC_VOUCHER_PLUS`, "Egg Voucher Plus") and the Champion (13) one Premium voucher (`GC_VOUCHER_PREMIUM`): a title run is 8 Regular,
4 Plus and 1 Premium, a run knocked out after three wins is 3 Regular. `football_career_round_voucher` maps a round to its kind and
`FB_VOUCHER_PER_WIN` (1) is the knob.

- A win is counted in `football_career_continue` (`++wins`), which adds the voucher to `vouchers_regular`,
  `vouchers_plus` or `vouchers_premium` (due, not serialized). `football_career_flush_vouchers` moves them to the profile (`voucher_counts`, the
  counters the Capsule machine spends) and the screen calls it right after it writes a checkpoint, next to
  `football_career_flush_candy` and before it saves the profile. The shop checkpoint after a win is the first one that records
  it, so a voucher is never in the profile for a win no checkpoint knows about: quit between the win and the shop and the
  match is replayed and paid once. A career with no profile earns nothing; a loss pays nothing.
- The result screen of a win says which one it pays (`+1 Egg Voucher`, `+1 Egg Voucher Plus` or `+1 Egg Voucher Premium`); the end
  screen of a champion says the Premium voucher was earned. A career that was already running when this arrived is not paid back
  for its earlier wins.
`tests/voucher_test.c` covers a title run (8 Regular, 4 Plus, 1 Premium), a run knocked out in round 4, checkpoint and resume (once per win), and a career
with no profile; `live_screen_test` checks the texts and that a failed checkpoint write leaves the vouchers due.

## Motion

The engine records the moments worth animating in `FootballLive.fx` (a ring of eight, `FootballFx`: kind, who, who it
happened to, which way, where, and the `steps` it happened at). It is not serialized, and the next play lining up clears it.
`football_live_fx` is called where the play is decided: a juke (a human's press or a CPU carrier's), a dive (the
first press of a human defender, whether or not it reaches, and the next only after `FB_FX_DIVE_SECONDS` (1.4 s: the pose); lorenzo 2026-12-22, "if you spam A to dive, the sprite
glitches": every press used to add a pose on top of the others and fill the ring of eight, `tests/fx_plant.sh`), a tackle, a sack, a fumble, an interception (at the ball), a catch and a
touchdown (the scorer: the runner, the receiver, a returner, or the defender of a pick-six) and an incomplete pass (`FB_FX_INCOMPLETE`, at
the spot the ball came down: the receiver it was meant for, and the defender who was there). Nothing else in the engine reads
them, so they change no play.

`game/source/football_live_fx.c` turns them into motion from the recorded moment and `steps`, never from frame times, so a
moment looks the same at any speed. A player is lifted, shifted, stretched and turned (`football_live_fx_pose`, drawn with
`football_render_draw_sprite_pose`, the ordinary sprite turned about its middle: no new art): a juke shimmies and hops, a
dive launches, lies flat and gets up, a tackled runner falls the way he was hit, a sack throws the quarterback further and
shakes the field, an interception takes two jumps with rings and a PICK! popup, a touchdown is three jumps with the players
around him joining in a beat apart, a white flash, confetti and a banner that pops in. Dust, speed lines, outline ghosts,
impact stars and rings are plain rectangles. An incomplete pass is kept small: the ball hops twice where it fell
(`football_live_fx_ball_lift`, which the field art subtracts from the ball's height), a little dust, a small INCOMPLETE popup, the receiver
sags and shakes his head and a defender who was there hops. The banner now sits at the top of the field so the players stay in view.

**The touchdown celebration (lorenzo 2026-12-26, "a celebration after a touchdown ... a teammate coming to celebrate with him").** The scorer's three hops, the confetti, the flash and the shake were
there from #446; what was missing was anybody coming to him. The dead ball freezes all 22 actors, so the celebration is picture only (`celebrant_spot` in `football_live_fx.c`: no engine state, no
random number, nothing saved). Up to `CELEBRATE_MAX` (4) of his teammates within `CELEBRATE_REACH` (15 yd) run to him, the nearest first (a tie goes to the lower-numbered), over
`CELEBRATE_RUN_SECONDS` (1 s, each a few hundredths of a second after the one before); each ends up on the side of the scorer he came from, the first on a side 21 px out and the next one 12 px
farther and a few pixels higher (`FootballFxPose.gx/gy` is this walk, which the shadow and base follow, while `dx/dy` carry the whole sprite). From 0.8 s they jump on the scorer's own beat (the same
sine, eased in over a quarter of a second) and lean toward him, until the hops end at 2.1 s. The other team's players within 12 yd of him hang their heads. A beat after the score the scorer spikes the
ball: three hops (`football_live_fx_ball_lift`) that die away by 1.05 s. A touchdown scored by the away team is celebrated the same way by its own players. `tests/live_art_test.c` pins who is in the
pile and in what order, where each stands, the hop beat, the lean, the heads, the ball and that the shadow follows; `tests/celebration_plant.sh` plants 34 faults (CI). Not seen on a console.

**The confetti and the flash against the weather and the terrain (lorenzo 2026-12-26, "make sure the confetti interact the way they're supposed to with weather, and terrain effects").** The terrain is on the
ground (depth .035, submitted right after the stadium), the weather stays over everything (tint .44, glare .45, particles .46). The 40 pieces of confetti were at .5 and the touchdown's white flash at .74, and both
were submitted before the weather: citro2d hides a rectangle drawn later at a lower depth where an earlier one was drawn, so every piece cut a hole in the rain, the sand and the glare, and the flash (the whole
window) hid the weather's tint and particles for its third of a second. Now the confetti is in the air at `CONFETTI_Z` .35 (over the players' marks at .3 and the terrain, under the weather) and the flash is its
own call, `football_live_fx_flash`, made right after the weather. `tests/live_art_test.c` records the order the rectangles of a frame are submitted in and checks, for every weather with every terrain, that all
the confetti comes before the weather's first rectangle, the terrain's tint before the first piece, the flash after the weather's last rectangle, that the weather and the specks have exactly the rectangles they
have without a touchdown, and the timing (the flash lasts 0.3 s, the confetti 2.4 s, nothing for another kind of moment or before the score); 16 more faults in `tests/celebration_plant.sh` (50). Motion is not
changed: the confetti does not drift with the wind or fall faster in the rain (nothing in the match says it should, asked). Not seen on a console.

**The HUD's look (lorenzo 2026-12-21, "why the yellow and blue for the score board", it did not match PokeRogue).** The scoreboard, the banner and the candy line are the game's own
window (`ui_window`, so the Window Type setting picks the skin) with its own fonts: the emerald at 16 px, and the pixel font at 8 px when a line does not fit. The small labels (receiver
numbers, "A: fair catch", the lightning word) use the same fonts in plain boxes (`hud_chip`), because a skin's 8 px border is too big for them. The words are white (248) and only numbers
are the game's pale gold (232,232,168): a line is drawn in pieces (`label_runs`), a number being digits with a sign in front and ':' or '.' inside, so "HOME 07   AWAY 03" has two gold
pieces and a name that ends in a digit (Porygon2) stays white. The match draws its field with citro2d at depths and the shared renderer drew everything at depth 0, so it now takes a
depth (`rr_set_depth`, 0 by default and reset at every frame); the HUD sets it for each window or word and puts it back at once. The field's painted yard numbers and its gold lines are
turf marking and are unchanged (system font). `tests/live_art_test.c` pins the windows, their depths, each piece's place and colour; `tests/hud_style_plant.sh` plants 47 faults in them.
Not seen on a console: real glyph widths, and whether depth ordering of the glyphs looks right there.
**The scoreboard says it (lorenzo 2026-12-22).** The summon message and the plain dead-ball lines ("PUNT  45 YDS   RETURN 12", "KICKOFF  58 YDS   RETURN 21", "FIELD GOAL  45 YDS" and the like)
take the scoreboard's place for the moment they are up: one line centred in its window (`scoreboard_message`, words white, numbers gold, the emerald font, or the pixel font when wider than 368 px; the
score, the situation and the tag come back after). The four big moments, a touchdown, an interception, a sack and a fumble, keep the banner that pops in over the field with the confetti
and the candy line (`big_moment`), and the score stays up under them. He did not say which results count; no "run for X yards" line exists in the code, the yardage lines are these banners,
so this is my reading (a different list is one edit of `big_moment`). Not measured on a console: how a long line looks in the real font.

The dead ball waits longer when there is something to see: `FB_LIVE_HOLD_TOUCHDOWN` (2.4 s) for a touchdown,
`FB_LIVE_HOLD_TURNOVER` (1.4 s) for an interception, a sack or a fumble, 1 s for everything else. `tests/fx_test.c` checks the
record (ring, guards, juke and dive, and over 30 whole games that every touchdown, sack, interception and fumble has exactly
its moment naming the player the credits name, that the hold is as long as the event says and that the next play starts
clean); `live_art_test` keeps every pose, shake and draw inside bounds for every kind and age.
`FB_FX_TURN` (+1) says a positive angle tips a sprite clockwise on screen, which is how citro2d takes it as far as I know; it
has not been seen on a console, and flipping that one number reverses every lean.

## Sounds

The match was silent but for its music. `football_sound.c` (`football-core/src`) is a watcher that the screen calls once per frame
(`football_sound_scan`): it compares the match with what it saw the frame before and lists the sounds that frame earned, then the screen
plays each with `ui_play_sound(football_sound_key(...))`. It only reads the match, so it cannot change a play, and a match gives the same
sounds at any frame length (the order of two sounds inside one frame is the watcher's own: edges, then fx records, then the dead ball).
What it hears: the snap of a scrimmage play; the ball leaving a hand (`pb_throw`) or a foot (`hit_strong`); every new fx record (juke, dive,
tackle `hit`, sack `hit_strong`, fumble, catch, incomplete, interception, touchdown); and at each new dead ball a field goal, try, two-point
play or safety (a rising sound when HOME scored, a falling one when AWAY did), a kick that is no good (the error sound), a blocked kick, a muff, a
fair catch, a first down for HOME, a ball lost on downs or to a fumble (told by who holds it now), the end of a quarter, and the final whistle
(his whistle; upstream's `achv` and `faint` on a card without his sounds). The human is always HOME, so "for" and "against" are told from HOME's side. Menus click on every move
and choice and give the error sound when the game refuses one (a pick that does not fit, no cash, a kick out of range).

### lorenzo's own football sounds

Most of those sounds are now his own (2026-12-10), rendered from the synth recipes of his ALL-22 BOWL audio team by `tools/football-sfx`
(see its README) into `sd-builder/extra-audio/se/football/*.wav`, which the SD builder packs as `audio/se/football/<name>`. `football_sound_key`
is one table: for each sound the key of his file and, in `football_sound_fallback_key`, the upstream sound that played before it. The screen
plays his when the pack holds it (`ui_sound_seconds(key) > 0`) and the old one when not, so an SD card built before these files still clicks and
thuds as it did (a pack without them is not silent). The snap is his `snapPop` and `lineCrash`; a pass is one of three `throwZip` lengths told
by its flight time (under 0.6 s, under 0.9 s, longer: the engine's passes fly 0.25 to 1.33 s); a field goal or try, a punt and a kickoff are his
`kick` plus `ballFlight` at the engine's mean hang time for that kind; catch `catchThump`; interception `catchThump` hard; incomplete pass and
loose ball (fumble, muff) `bounce`; juke `juke`; dive `whoosh`; tackle `hit` at power 60; sack and blocked kick `hit` at power 100; first down
`chime`; a good kick `goodDing`; no good `noGood`. The menus: cursor and paging `blip`, a choice `select`, back `back`, a refusal `error`, a
draft pick `lock`, the pause menu `pauseIn` and `pauseOut`.

His stadium and crowd (2026-12-11, from his sample bank, `tools/football-sfx/recipes/audio-bank.js`): a touchdown for HOME is his stadium `horn`, the
end of a quarter his `quarterHorn`, the end of the game three blasts of his `whistle` (the last long), and the crowd answers with the bank's `cheer`,
`ooh` and `aww`, played at his react volumes (a small cheer, a big one with a deeper cheer under it, an "oooh", an "aww") and with his few percent of
pitch variation. A touchdown or a score against HOME, and a ball lost, are the crowd's "aww"; a ball won is its cheer. On top of the plays' own
sounds the watcher tells the crowd's reaction for: a good kick or a first down for HOME (cheer), a sack by HOME (cheer) or against it (aww), a pass
of HOME's that fell short (oooh) or one it broke up (cheer), a loose ball or muff (oooh), a kick that is no good (oooh), the whole-team win (big
cheer) or loss (aww). Like his crowd, a kind that just sounded is quiet for a moment (1.1 s of match time for cheers, 0.8 s for the rest), counted from
the step the play happened on so the frame length never changes it; a big cheer and the end of the game are always heard. **Which event gets which
sound and how loud is the choice of whoever wrote the table in `football_sound.c`, not his**: the calls that drive his crowd are not in the files he
sent (listed in the PR). The crowd has no upstream sound to fall back on, so a card built before these files has no crowd; its horn, whistle and aww
are the old stand-ins.

### The crowd bed (looping)

While a match is on, three looping sounds play under everything (his bank's `babble`, `roar` and `claps`, written as `crowd_murmur`, `crowd_roar` and `crowd_claps`:
stereo, 22.05 kHz, 4.4, 4.4 and 3.0 s, each as his "wide" layer: two copies half a loop apart panned to -0.6 and +0.6, silent at both ends so the loop's wrap has nothing to
click on). `snd.c` has a looping voice for them now (`snd_loop_start/volume/stop`, DSP channels 16 to 21, the cache keeps a playing loop), and `football_crowd.c`
is a C port of his `Crowd` class (`tools/football-sfx/recipes/audio-crowd.js`): the excitement `ex` that rises in 0.12 s and falls in 0.7 s toward
base + drive + a decaying impulse, the three layers' level curves in 1 dB steps and how fast each follows a step, the three breathing waves, the 0.4 s fade-in.
`tests/crowd_test.c` runs his own class over five scripted scenarios (`tools/football-sfx/crowd-reference.mjs` writes `tests/crowd_reference.txt`, CI regenerates it)
and the port matches it tick by tick (1,380 ticks, to 2e-6; the layer steps exactly).

**What is mine, not his** (the code that tells his model what happens in the game was not among the files he sent): `football_crowd_situation` (the base: 0.20, +0.05 with the
ball for the home side, +0.05 on third or fourth down, +0.06 in a fourth quarter within 8 points; the drive, during a play only: +0.12 with the ball in the air, +0.18 inside the
opponent's 20 or the home side's own, either side's), `football_crowd_hear` (the push each sound gives: 1.2 for the big cheer of a touchdown or a win, 0.7 a turnover won, 0.45 a score,
0.35 a small cheer, 0.25 an "ooh" or a loose ball, 0.2 a first down or the end of a quarter, 0.15 a score against, 0.4 the final whistle; every other sound none), the pause menu (a third of the level
instead of his 520 Hz low-pass), a 0.8 s fade-out when the match ends, the breathing waves' fixed starting moments (his are random), and the level: his layer gains x1.48 (as the
reactions) x `FB_CROWD_HEADROOM` 0.6. Mixed with the real files at a touchdown (horn, big and low cheer, loops at their loudest), 5 s, 200 random alignments: the median peak is 1.08 of full
scale and 0.004% of the samples go over 1.0, where the horn and the cheers alone are at 0.92 and 0.000%; the DSP has no limiter. **Left out**: his pink-noise bed and brown-noise
rumble layers, the roar's moving low-pass (the roar loop is as his bank has it), the fan whistles, the chant. **Nothing here has been heard on a console.**

The screen starts the three voices when a match begins (all or none; a pack built before them has no crowd bed), hands them the model's volumes each frame, goes distant under the
pause menu, fades them out when the match is over and stops them on every way out (leaving).

Not used: his chant, the fan whistles, the
referee's whistle at every play (his `whistle` recipe exists; the match has no whistle event), his voices (`hut`, `oof`, `hah`: the players are Pokemon),
his drums and music (the original soundtrack stays), `step`, `blockThud`, `handoff` and the type `flair` (the match has no event for them yet).

`tests/sound_test.c` (in `make test` and the sanitizer list) checks every change by hand, that sacks, interceptions and
touchdowns heard over 60 whole games match the engine's own credits, that frames six times as long hear the same sounds, which side a sound
is told for, that every key of his is a valid WAV in the builder's folder (audible, short, not clipping, 32 kHz, or 22.05 kHz for his crowd) and that the folder holds no
other file, that the crowd's hush works to the step and the volume and pitch tables hold; `live_screen_test` checks the clicks, the error sound, the snap and kick sounds and the crowd bed (start, volumes, pause, result, every way out, a pack without the beds, no free voice) through the real screen, with a pack that has
his sounds and one that has not; `tests/crowd_plant.sh` (CI) changes 52 things in the crowd model and the screen, one at a time, and every one must fail a test. `python3 tools/football-sfx/check.py --guards` (CI) checks the files against their recipes.

## Menus

The menus are built from the classic game's own widgets (`game/source/football_menu.c`): the grey bevelled windows (`ui_window`),
the emerald font (`text_draw`), the option list's cursor arrow and scroll bar, and the save-slot list's yellow frame for the button
that is chosen. Nothing in them keeps state; `football_live_screen.c` decides what to show.

- **Bottom screen** (320 x 240): a header window, one list window of nine rows (18 px apart, the same rows on every list so a tap lands
  where the cursor would), a hint bar or two buttons along the bottom. Draft, lineup, evolution and shop are that list; the lists page
  with Left/Right and show a scroll bar when there is more than a page. Text that does not fit steps down in size (never below 6 logical
  px) instead of running over.
- **Top screen** outside a match (draft, lineup, the hub, experience, shop, the end): the arena of the round behind a header, the
  Pokemon's sprite in one window and its name, cost or eight attribute bars in another, and a one-line tip. The match field itself
  (scoreboard, banner, effects) is unchanged.
- **Playcall**: offense, defense and special-teams cards are windows with the name inside and the route drawn over them, the chosen one
  framed in yellow. During a play the bottom screen shows the controls, the numbered receivers (X, Y, L, R, Select) with who they are,
  or a map of the field to tap a defender on.
- Host tests (`menu_test`, `live_screen_test`, `live_art_test`) run the real drawing code against fakes that record every window and
  text (`tests/menu_fakes.h`): nothing leaves its screen, every text sits inside a window and clear of every other, every card's
  diagram stays inside the card, and the screen draws every menu it has. They use a generous 8 logical px per character, so they
  cannot say how the real font looks. **Not seen on a console or an emulator.**

## Coverage, body contact and facing

**Goal-line squeeze.** The defense's start and drop spots follow the field, not the open-field depths: from `football_live_goal_room` (yards from the line
of scrimmage to the goal line) no defender is placed deeper than 2.5 yd past the goal line (the deep players) or 1 yd past it (the others), and a deep
player takes a receiver over once he is `min(8, room + 1)` yd downfield, so the end zone is covered from the 3 as it is from the 40. Nothing changes until
the ball is about 21 yd from the goal line. `tests/defense_goal_line_test.c` checks every call, play, side and ball position, the unchanged open field and
the end-zone hand-over. Numbers: `DEFENSE-AUDIT.md`, Status.

**Cover 4 and Zone Blitz corners.** The two corners of these calls (ranks 7 and 8, `football_defense_squat_mask`) start `FB_LIVE_SQUAT_START` (12) yd off the
ball and drop to their third or quarter (16 and 18 yd) as before; while no receiver is deep in a corner's strip he keeps one who is still short (3 yd behind the
line to the deep mark, within 10 yd of his lane) like an underneath defender, and the deep rule takes the same receiver once he passes the mark, a deeper receiver
first. Before this the corners stood 16-18 yd deep and the sideline routes were nobody's. `tests/defense_squat_test.c`; numbers in `DEFENSE-AUDIT.md`, Status.

**Overloaded side (Cover 2, Cover 3).** When three of WR1, WR2, WR3 and the TE stand on one side of the middle (Trips, Tight; `football_defense_matches_overload`),
`overload_lanes` puts the underneath defenders nearest that sideline (the flats and hooks) on the three receivers' spots, one each, sideline first, instead of the
fixed lanes that gave two defenders to three receivers; Spread and Jet (two and two) and the other calls keep the fixed lanes. `tests/defense_overload_test.c`;
numbers in `DEFENSE-AUDIT.md`, Status.

`football_live_defense.c` owns snap-local coverage: four DL rush, LB/corners
match the RB, TE and three receivers, and two safeties protect deep halves. Man
assignments persist for the entire held pass; there is no three-second collapse.
Zone defenders match threats inside their area and break on throws inside that
responsibility. A five-man blitz rotates a safety onto the RB while keeping one
high safety. Confirmed handoffs, catches and a QB crossing the line release the
shell into run pursuit. A thrown pass only pulls its covering defender and nearby
zone/safety help, rather than sending all eleven players to the ball. CPU defensive
schemes depend on the situation/seed, not the selected offensive play.

`football_live_physics.c` resolves solid circular bodies for all 22 players,
including the controlled defender. Five OL engage nearby opponents with a
strength/stamina-dependent hold, expiry and re-engagement cooldown. Strength
controls push and inverse mass; four bounded contact passes remove overlap and
closing velocity. A defender can go around a blocker or push the line, but does
not phase through a body merely because the user controls it. Normal tackle
reach includes body radius so contact remains possible after separation.

Horizontal heading follows actual velocity and persists when moving vertically
or stopping. The QB looks toward receivers even while retreating. The direction
uses the original snap offense during a dead-ball turnover display. Existing
adversary sheets natively face left: live rendering mirrors them for rightward
facing, the inverse of the earlier mistaken convention. The pinned Charizard
sheet (`pokerogue-assets` revision `87426a7`, `images/pokemon/6.png`) was inspected
to confirm the orientation. Front art supports horizontal mirroring only; no new
up/down sprite sheets are introduced.

## Art, UI and camera

`football_live_art.c` adapts the supplied JavaScript's pixel palette, oblique
field, numbered targets and diagram cards into bounded Citro2D primitives.
Alternating turf, yard numbers, hash marks, end zones, sidelines and repeated crowd
pixels replace the flat full-field presentation. Both the line of scrimmage and
first-down line are visible. Team markers and a gold selection frame distinguish
control. Play cards have route diagrams; defense cards show coverage/rush patterns.
The browser's DOM/CSS assets, full stadium skyline and weather system are not
executed or claimed as ported. These source files are mechanics/art references.

`football_camera.c` shows 44 horizontal yards, with a 0.62 vertical squash,
exponential easing at 3.2/s and a maximum 18-yard/s horizontal follow speed.
The camera follows the controlled actor or airborne ball, with capped velocity
lead. A far-away new formation waits for framing before it can snap. It does
not reset zoom or jump to the new focus each play.

Field actors fit a 38-pixel box, compared with the previous 24-pixel cap. Existing
front/adversary assets are loaded once on formation/possession changes. The renderer
snapshots their first frame into independent textures of at most 64x64 pixels,
then releases the full animation atlas. `rr_tex_thumbnail` preserves trim offsets,
aspect and native RGBA8/RGBA5551 pixels with nearest-neighbor sampling. Twenty-two
retained cutouts use at most 352 KiB of GPU storage (176 KiB with binary alpha),
within the existing 4 MiB sprite budget. They are static cutouts moving in the live
world; full source animation sheets are not retained. Draft previews can retain
one source atlas. A missing asset or allocation failure still uses a team marker.
Transient loading, fonts and other application assets are outside that figure.

## Persistence and validation

The versioned `PRFBLIVE` codec serializes named existing mon packets plus explicit
little-endian lineup, boost, shop (including the evolution offers, from format version 2; a version 1 checkpoint loads with none),
round and match-call fields (the human's stat lines from format version 6; an older checkpoint loads with none), with CRC validation. An offer that no longer holds against the roster (its member cannot use that item,
or it brings another species) refuses the checkpoint, as does one outside the shop.
It never serializes pointers or raw C structs. Size is capped before file reading.
Safe checkpoints are lineup/round hub, shop, final results and between snaps.
Live movement and pending EXP prompts are not checkpointed. START may return to
the last checkpoint, or explicitly leave without saving. Unreadable saves remain
untouched until explicit deletion. Profile and session are two separate files.

Host checks cover 55-point limits, locked/default-profile restrictions, valid
unlocked variants, cost reductions, saved-profile restrictions, assignment permutations, manual snapping,
movement, throws, deterministic replay, all-defender switching, bounded camera
movement, 20 full live matches, shared progression, codec rejection, shop currency,
and actual screen input/pause/save flows. Coverage through a four-second held pocket, mirrored matchups, zone discipline,
blitz matchups, sustained user-vs-OL body contact, passing around a body, native
sprite UV direction and the QB exception also have regressions. Live/career/screen
and coverage/physics/art tests are included
in sanitizer CI. The old balance audit describes the legacy snap engine; it is
not a win-rate claim for this new live engine. Visual and on-device performance
testing remain deferred to the next Windows build as requested.

The live shop sells six vitamins, listed together at the top of the shop (then the two Mega Stones, then the evolution items), and at most `FB_VITAMIN_LIMIT` (3) of them in all each round, of any kinds, for one member or several (lorenzo 2026-11-15: "3 in total"): Carbos (Speed), Protein (Strength), HP Up (Stamina), Iron (Tackling), Calcium (Throw accuracy) and Zinc (Catching), each +2 of its attribute up to a boost of 20 for a member (`FootballBoost`, `football_roster_boost`). Zinc's attribute is my pick: Special Defense feeds only Stamina. Offer numbers keep their old places (the screen maps rows to offers), so checkpoints and tests do not move. A checkpoint of version 4 carries the new boosts and the counts; older ones load with the Carbos or Protein they sold counted once. `tests/vitamin_test.c`.
