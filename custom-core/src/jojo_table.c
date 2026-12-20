/* custom-core: the JoJo characters (data, generated from lorenzo's lineup files of 2026-10-18/19 (the first 17) and 2026-11-15 (the next 17, from
 * Caesar to Giorno) and edited by hand; see jojo.h).
 *
 * One row per character: id, display name, iconic line, biome (BiomeId; -1 = not in a biome pool: the Pillar Men), the background
 * passive (an AbilityId; -1 = none; CC_JOJO_PASSIVE_MADE_IN_HEAVEN for Pucci, CC_JOJO_PASSIVE_THE_WORLD for DIO, CC_JOJO_PASSIVE_PERFECT_BEING for Kars) and up to six members. A member is the species, the form index, the ability slot (0, 1 = the
 * form's abilities, 2 = hidden), shiny (0/1) and its variant tier (0..2, 0 unless the species has variant palettes), four move ids and
 * the held items {modifierTypes key, argument, stack}. The comments name the species, form and moves. Held items upstream does not have
 * were dropped (lorenzo, 2026-10-18: no substitutions); stacks are capped as upstream caps them. The ids are checked against
 * battle-core's data by game-core/tests/custom_trainer_host_test.c; a clean sweep through battle-core means no unported id was
 * consulted, it is not upstream parity. */
#include "cc/jojo.h"

const cc_jojo_char cc_jojo_chars[] = {
    {"kars", "Kars", "I shall become the ultimate lifeform!", -1, CC_JOJO_PASSIVE_PERFECT_BEING, 6, {
        {151, 0, 0, 1, 1, {144, 94, 396, 105}, 3, {{"BERRY", 1, 1}, {"FOCUS_BAND", -1, 1}, {"GOLDEN_EGG", -1, 1}}, 0, 0, 0}, /* Mew; Transform, Psychic, Aura Sphere, Recover */
        {132, 0, 2, 0, 0, {144, 0, 0, 0}, 2, {{"RARE_SPECIES_STAT_BOOSTER", 2, 1}, {"RARE_SPECIES_STAT_BOOSTER", 3, 1}}, 0, 0, 0}, /* Ditto; Transform (no Reviver Seed: lorenzo 2026-12-01) */
        {773, 16, 0, 0, 0, {718, 14, 575, 242}, 2, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Silvally (dark); Multi-Attack, Swords Dance, Parting Shot, Crunch */
        {475, 0, 0, 1, 0, {533, 427, 14, 400}, 3, {{"SCOPE_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}, {"BERRY", 1, 1}}, 0, 0, 0}, /* Gallade; Sacred Sword, Psycho Cut, Swords Dance, Night Slash */
        {567, 0, 0, 0, 0, {512, 444, 369, 355}, 2, {{"BERRY", 0, 1}, {"ATTACK_TYPE_BOOSTER", 2, 1}}, 0, 0, 0}, /* Archeops; Acrobatics, Stone Edge, U-turn, Roost */
        {774, 0, 0, 1, 1, {504, 512, 408, 153}, 2, {{"WHITE_HERB", -1, 1}, {"ATTACK_TYPE_BOOSTER", 5, 1}}, 0, 0, 0}, /* Minior (red-meteor); Shell Smash, Acrobatics, Power Gem, Explosion */
    }, 0, {0}, 0, 0, NULL},
    {"gyro", "Gyro Zeppeli", "Nyo-ho!", 14 /* Desert */, -1, 6, {
        {750, 0, 0, 0, 0, {667, 484, 334, 776}, 3, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 4, 1}, {"QUICK_CLAW", -1, 1}}, 0, 0, 0}, /* Mudsdale; High Horsepower, Heavy Slam, Iron Defense, Body Press */
        {205, 0, 0, 1, 2, {229, 360, 191, 153}, 2, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}}, 0, 0, 0}, /* Forretress; Rapid Spin, Gyro Ball, Spikes, Explosion */
        {237, 0, 0, 0, 0, {229, 370, 813, 183}, 2, {{"ATTACK_TYPE_BOOSTER", 1, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0}, /* Hitmontop; Rapid Spin, Close Combat, Triple Axel, Mach Punch */
        {121, 0, 0, 1, 2, {229, 56, 94, 105}, 2, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"ATTACK_TYPE_BOOSTER", 13, 1}}, 0, 0, 0}, /* Starmie; Rapid Spin, Hydro Pump, Psychic, Recover */
        {947, 0, 0, 0, 0, {229, 438, 809, 191}, 3, {{"ATTACK_TYPE_BOOSTER", 11, 1}, {"FOCUS_BAND", -1, 1}, {"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0}, /* Brambleghast; Rapid Spin, Power Whip, Poltergeist, Spikes */
        {760, 0, 0, 1, 0, {38, 359, 14, 409}, 3, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"SHELL_BELL", -1, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Bewear; Double-Edge, Hammer Arm, Swords Dance, Drain Punch */
    }, 0, {0}, 0, 0, NULL},
    {"diavolo", "Diavolo", "No one can escape the fate that was chosen for them.", 4 /* Metropolis */, -1, 6, {
        {983, 0, 0, 0, 0, {869, 389, 442, 14}, 1, {{"ATTACK_TYPE_BOOSTER", 15, 1}}, 0, 0, 0}, /* Kingambit (lorenzo 2026-12-06, was Dialga; items kept); Kowtow Cleave, Sucker Punch, Iron Head, Swords Dance */
        {487, 1, 0, 0, 0, {467, 434, 414, 261}, 1, {{"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0}, /* Giratina (origin) (lorenzo 2026-12-06, was Palkia; items kept); Shadow Force, Draco Meteor, Earth Power, Will-O-Wisp */
        {981, 0, 0, 1, 1, {888, 304, 94, 417}, 3, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"ATTACK_TYPE_BOOSTER", 13, 1}, {"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Farigiraf; Twin Beam, Hyper Voice, Psychic, Nasty Plot */
        {178, 0, 0, 0, 0, {248, 94, 355, 100}, 3, {{"ATTACK_TYPE_BOOSTER", 13, 1}, {"ATTACK_TYPE_BOOSTER", 2, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Xatu; Future Sight, Psychic, Roost, Teleport */
        {877, 0, 0, 0, 0, {783, 182, 575, 269}, 3, {{"ATTACK_TYPE_BOOSTER", 12, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}, {"FOCUS_BAND", -1, 1}}, 0, 0, 0}, /* Morpeko (full-belly); Aura Wheel, Protect, Parting Shot, Taunt */
        {430, 0, 0, 1, 0, {389, 413, 355, 269}, 3, {{"ATTACK_TYPE_BOOSTER", 16, 1}, {"ATTACK_TYPE_BOOSTER", 2, 1}, {"SCOPE_LENS", -1, 1}}, 0, 0, 0}, /* Honchkrow; Sucker Punch, Brave Bird, Roost, Taunt */
    }, 0, {0}, 0, 0, NULL},
    {"kira", "Yoshikage Kira", "My name is Yoshikage Kira. I'm 33 years old.", 9 /* Lake */, -1, 6, {
        {908, 0, 0, 1, 0, {870, 282, 369, 583}, 3, {{"ATTACK_TYPE_BOOSTER", 11, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}, {"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Meowscarada; Flower Trick, Knock Off, U-turn, Play Rough */
        {442, 0, 0, 1, 0, {261, 506, 389, 492}, 3, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Spiritomb; Will-O-Wisp, Hex, Sucker Punch, Foul Play */
        {426, 0, 0, 0, 0, {153, 506, 261, 247}, 2, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0}, /* Drifblim; Explosion, Hex, Will-O-Wisp, Shadow Ball */
        {251, 0, 0, 1, 1, {105, 94, 437, 369}, 3, {{"BERRY", 1, 1}, {"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 11, 1}}, 0, 0, 0}, /* Celebi; Recover, Psychic, Leaf Storm, U-turn */
        {424, 0, 0, 0, 0, {252, 458, 369, 282}, 3, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"KINGS_ROCK", -1, 1}, {"GRIP_CLAW", -1, 1}}, 0, 0, 0}, /* Ambipom; Fake Out, Double Hit, U-turn, Knock Off */
        {289, 0, 0, 0, 0, {38, 89, 389, 303}, 2, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Slaking; Double-Edge, Earthquake, Sucker Punch, Slack Off */
    }, 0, {0}, 0, 0, NULL},
    {"pucci", "Enrico Pucci", "Do you believe in 'gravity'?", 29 /* Temple */, CC_JOJO_PASSIVE_MADE_IN_HEAVEN, 6, {
        {687, 0, 0, 0, 0, {276, 282, 427, 576}, 2, {{"ATTACK_TYPE_BOOSTER", 16, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Malamar; Superpower, Knock Off, Psycho Cut, Topsy-Turvy */
        {826, 1, 0, 1, 0, {356, 94, 405, 105}, 2, {{"ATTACK_TYPE_BOOSTER", 13, 1}, {"ATTACK_TYPE_BOOSTER", 6, 1}}, 0, 0, 0}, /* Orbeetle (gigantamax); Gravity, Psychic, Bug Buzz, Recover */
        {894, 0, 0, 0, 0, {486, 521, 229, 182}, 2, {{"ATTACK_TYPE_BOOSTER", 12, 1}, {"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Regieleki; Electro Ball, Volt Switch, Rapid Spin, Protect */
        {625, 0, 0, 1, 0, {442, 389, 14, 282}, 2, {{"ATTACK_TYPE_BOOSTER", 16, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}}, 0, 0, 0}, /* Bisharp; Iron Head, Sucker Punch, Swords Dance, Knock Off */
        {292, 0, 0, 0, 0, {809, 404, 261, 425}, 2, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"BERRY", 1, 1}}, 0, 0, 0}, /* Shedinja; Poltergeist, X-Scissor, Will-O-Wisp, Shadow Sneak */
        {493, 17, 0, 1, 0, {449, 105, 347, 414}, 1, {{"ATTACK_TYPE_BOOSTER", 0, 1}}, 0, 0, 0}, /* Arceus (fairy); Judgment, Recover, Calm Mind, Earth Power */
    }, 0, {0}, 0, 0, NULL},
    {"jolyne", "Jolyne Cujoh", "Gimme a break...", 6 /* Sea */, -1, 6, {
        {918, 0, 0, 1, 0, {852, 564, 369, 884}, 3, {{"ATTACK_TYPE_BOOSTER", 6, 1}, {"FOCUS_BAND", -1, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Spidops; Silk Trap, Sticky Web, U-turn, Pounce */
        {465, 0, 0, 0, 0, {438, 282, 79, 73}, 2, {{"ATTACK_TYPE_BOOSTER", 11, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Tangrowth; Power Whip, Knock Off, Sleep Powder, Leech Seed */
        {675, 0, 0, 0, 0, {370, 282, 418, 575}, 2, {{"ATTACK_TYPE_BOOSTER", 1, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Pangoro; Close Combat, Knock Off, Bullet Punch, Parting Shot */
        {707, 0, 0, 1, 0, {115, 113, 86, 583}, 2, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 17, 1}}, 0, 0, 0}, /* Klefki; Reflect, Light Screen, Thunder Wave, Play Rough */
        {186, 0, 0, 0, 0, {503, 92, 182, 156}, 3, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"LEFTOVERS", -1, 1}, {"TOXIC_ORB", -1, 1}}, 0, 0, 0}, /* Politoed; Scald, Toxic, Protect, Rest */
        {267, 0, 0, 0, 0, {483, 405, 314, 355}, 2, {{"ATTACK_TYPE_BOOSTER", 6, 1}, {"ATTACK_TYPE_BOOSTER", 2, 1}}, 0, 0, 0}, /* Beautifly; Quiver Dance, Bug Buzz, Air Cutter, Roost */
    }, 0, {0}, 0, 0, NULL},
    {"joseph", "Joseph Joestar", "Your next line is...", 5 /* Forest */, -1, 6, {
        {768, 0, 0, 0, 0, {660, 710, 141, 191}, 2, {{"ATTACK_TYPE_BOOSTER", 6, 1}, {"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0}, /* Golisopod; First Impression, Liquidation, Leech Life, Spikes */
        {202, 0, 0, 0, 0, {68, 243, 227, 194}, 3, {{"LEFTOVERS", -1, 1}, {"FOCUS_BAND", -1, 1}, {"BERRY", 1, 1}}, 0, 0, 0}, /* Wobbuffet; Counter, Mirror Coat, Encore, Destiny Bond */
        {185, 0, 0, 0, 0, {452, 444, 389, 446}, 3, {{"ATTACK_TYPE_BOOSTER", 5, 1}, {"LEFTOVERS", -1, 1}, {"QUICK_CLAW", -1, 1}}, 0, 0, 0}, /* Sudowoodo; Wood Hammer, Stone Edge, Sucker Punch, Stealth Rock */
        {781, 0, 0, 0, 0, {438, 809, 677, 282}, 3, {{"ATTACK_TYPE_BOOSTER", 11, 1}, {"ATTACK_TYPE_BOOSTER", 7, 1}, {"GRIP_CLAW", -1, 1}}, 0, 0, 0}, /* Dhelmise; Power Whip, Poltergeist, Anchor Shot, Knock Off */
        {466, 0, 0, 0, 0, {9, 8, 238, 521}, 1, {{"ATTACK_TYPE_BOOSTER", 12, 1}}, 0, 0, 0}, /* Electivire; Thunder Punch, Ice Punch, Cross Chop, Volt Switch */
        {468, 0, 1, 0, 0, {403, 605, 355, 86}, 3, {{"KINGS_ROCK", -1, 1}, {"ATTACK_TYPE_BOOSTER", 2, 1}, {"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Togekiss; Air Slash, Dazzling Gleam, Roost, Thunder Wave */
    }, 0, {0}, 0, 0, NULL},
    {"jotaro", "Jotaro Kujo", "Good grief.", 10 /* Seabed */, -1, 6, {
        {68, 0, 0, 1, 0, {370, 418, 282, 8}, 2, {{"ATTACK_TYPE_BOOSTER", 1, 1}, {"FOCUS_BAND", -1, 1}}, 0, 0, 0}, /* Machamp; Close Combat, Bullet Punch, Knock Off, Ice Punch */
        {964, 0, 0, 0, 0, {857, 834, 370, 812}, 3, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0}, /* Palafin (zero); Jet Punch, Wave Crash, Close Combat, Flip Turn */
        {376, 1, 0, 0, 0, {309, 428, 418, 89}, 2, {{"ATTACK_TYPE_BOOSTER", 8, 1}, {"QUICK_CLAW", -1, 1}}, 0, 0, 0}, /* Metagross (mega); Meteor Mash, Zen Headbutt, Bullet Punch, Earthquake */
        {892, 1, 0, 0, 0, {818, 370, 453, 369}, 3, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"MULTI_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0}, /* Urshifu (rapid-strike); Surging Strikes, Close Combat, Aqua Jet, U-turn */
        {121, 1, 0, 0, 0, {56, 94, 58, 105}, 1, {{"ATTACK_TYPE_BOOSTER", 8, 1}}, 0, 0, 0}, /* Starmie (mega) (lorenzo 2026-12-06, was Mega Scizor; items kept); Hydro Pump, Psychic, Ice Beam, Recover */
        {395, 0, 0, 0, 0, {56, 430, 58, 355}, 3, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Empoleon; Hydro Pump, Flash Cannon, Ice Beam, Roost */
    }, 0, {0}, 0, 0, NULL},
    {"dio", "DIO", "You thought your first kiss would be JoJo, but it was I, DIO!", 19 /* Graveyard */, CC_JOJO_PASSIVE_THE_WORLD, 6, {
        {1000, 0, 0, 0, 0, {874, 247, 417, 105}, 2, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}}, 0, 0, 0}, /* Gholdengo; Make It Rain, Shadow Ball, Nasty Plot, Recover */
        {534, 0, 0, 0, 0, {409, 183, 282, 263}, 2, {{"FLAME_ORB", -1, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0}, /* Conkeldurr; Drain Punch, Mach Punch, Knock Off, Facade */
        {169, 0, 0, 1, 1, {413, 440, 355, 369}, 2, {{"ATTACK_TYPE_BOOSTER", 2, 1}, {"ATTACK_TYPE_BOOSTER", 3, 1}}, 0, 0, 0}, /* Crobat; Brave Bird, Cross Poison, Roost, U-turn */
        {983, 0, 0, 1, 0, {869, 389, 442, 14}, 3, {{"ATTACK_TYPE_BOOSTER", 16, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Kingambit; Kowtow Cleave, Sucker Punch, Iron Head, Swords Dance */
        {483, 0, 0, 0, 0, {459, 430, 434, 414}, 2, {{"ATTACK_TYPE_BOOSTER", 14, 1}, {"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0}, /* Dialga (lorenzo 2026-12-06, was Mega Froslass; items kept); Roar of Time, Flash Cannon, Draco Meteor, Earth Power */
        {491, 0, 0, 0, 0, {464, 399, 417, 188}, 3, {{"ATTACK_TYPE_BOOSTER", 16, 1}, {"WIDE_LENS", -1, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Darkrai; Dark Void, Dark Pulse, Nasty Plot, Sludge Bomb */
    }, 0, {0}, 0, 0, NULL},
    {"koichi", "Koichi Hirose", "OK, master! Let's kill da ho! Beeetch!", 1 /* Plains */, -1, 5, {   /* nerfed (lorenzo 2026-11-22): Arcanine gone, only Riolu's Eviolite left */
        {441, 0, 0, 0, 0, {448, 586, 417, 355}, 0, {{0}}, 0, 0, 0}, /* Chatot; Chatter, Boomburst, Nasty Plot, Roost */
        {235, 0, 0, 0, 0, {147, 564, 446, 575}, 0, {{0}}, 0, 0, 0}, /* Smeargle; Spore, Sticky Web, Stealth Rock, Parting Shot */
        {841, 0, 0, 0, 0, {788, 200, 389, 369}, 0, {{0}}, 0, 0, 0}, /* Flapple; Grav Apple, Outrage, Sucker Punch, U-turn */
        {920, 0, 0, 0, 0, {660, 369, 282, 389}, 0, {{0}}, 0, 0, 0}, /* Lokix; First Impression, U-turn, Knock Off, Sucker Punch */
        {447, 0, 0, 0, 0, {410, 418, 383, 179}, 1, {{"EVIOLITE", -1, 1}}, 0, 0, 0}, /* Riolu; Vacuum Wave, Bullet Punch, Copycat, Reversal */
    }, 0, {0}, 0, 0, NULL},
    {"mista", "Guido Mista", "Pass, pass, pass!", 30 /* Slum */, -1, 6, {
        {870, 0, 0, 1, 0, {748, 370, 224, 398}, 2, {{"ATTACK_TYPE_BOOSTER", 1, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0}, /* Falinks; No Retreat, Close Combat, Megahorn, Poison Jab */
        {818, 0, 0, 0, 0, {745, 58, 369, 403}, 2, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"SCOPE_LENS", -1, 1}}, 0, 0, 0}, /* Inteleon; Snipe Shot, Ice Beam, U-turn, Air Slash */
        {224, 0, 0, 0, 0, {190, 331, 126, 58}, 2, {{"MULTI_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0}, /* Octillery; Octazooka, Bullet Seed, Fire Blast, Ice Beam */
        {693, 0, 0, 0, 0, {352, 396, 399, 406}, 2, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Clawitzer; Water Pulse, Aura Sphere, Dark Pulse, Dragon Pulse */
        {9, 0, 0, 0, 0, {56, 396, 58, 504}, 3, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"WHITE_HERB", -1, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0}, /* Blastoise; Hydro Pump, Aura Sphere, Ice Beam, Shell Smash */
        {359, 2, 0, 0, 0, {389, 282, 583, 14}, 1, {{"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Absol (mega-z); Sucker Punch, Knock Off, Play Rough, Swords Dance */
    }, 0, {0}, 0, 0, NULL},
    {"wamuu", "Wamuu", "Awaken, my masters!", -1, -1, 6, {
        {641, 0, 0, 0, 0, {846, 542, 366, 369}, 2, {{"ATTACK_TYPE_BOOSTER", 2, 1}, {"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Tornadus (incarnate); Bleakwind Storm, Hurricane, Tailwind, U-turn */
        {530, 0, 0, 0, 0, {89, 442, 14, 229}, 3, {{"ATTACK_TYPE_BOOSTER", 4, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Excadrill; Earthquake, Iron Head, Swords Dance, Rapid Spin */
        {450, 0, 0, 0, 0, {89, 303, 446, 18}, 2, {{"ATTACK_TYPE_BOOSTER", 4, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Hippowdon; Earthquake, Slack Off, Stealth Rock, Whirlwind */
        {589, 0, 0, 0, 0, {224, 442, 370, 14}, 2, {{"ATTACK_TYPE_BOOSTER", 6, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}}, 0, 0, 0}, /* Escavalier; Megahorn, Iron Head, Close Combat, Swords Dance */
        {865, 0, 0, 1, 0, {794, 660, 282, 413}, 2, {{"LEEK", -1, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0}, /* Sirfetch'd; Meteor Assault, First Impression, Knock Off, Brave Bird */
        {142, 0, 0, 0, 0, {444, 814, 89, 355}, 3, {{"ATTACK_TYPE_BOOSTER", 5, 1}, {"ATTACK_TYPE_BOOSTER", 2, 1}, {"KINGS_ROCK", -1, 1}}, 0, 0, 0}, /* Aerodactyl; Stone Edge, Dual Wingbeat, Earthquake, Roost */
    }, 0, {0}, 0, 0, NULL},
    {"esidisi", "Esidisi", "I'll light you on fire like candles on a birthday cake!", -1, -1, 6, {
        {721, 0, 0, 0, 0, {592, 53, 188, 414}, 2, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"ATTACK_TYPE_BOOSTER", 9, 1}}, 0, 0, 0}, /* Volcanion; Steam Eruption, Flamethrower, Sludge Bomb, Earth Power */
        {555, 0, 2, 0, 0, {394, 89, 369, 157}, 2, {{"ATTACK_TYPE_BOOSTER", 9, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0}, /* Darmanitan; Flare Blitz, Earthquake, U-turn, Rock Slide */
        {851, 0, 0, 0, 0, {680, 141, 489, 282}, 3, {{"ATTACK_TYPE_BOOSTER", 9, 1}, {"ATTACK_TYPE_BOOSTER", 6, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0}, /* Centiskorch; Fire Lash, Leech Life, Coil, Knock Off */
        {73, 0, 1, 1, 0, {503, 188, 229, 390}, 2, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"ATTACK_TYPE_BOOSTER", 3, 1}}, 0, 0, 0}, /* Tentacruel; Scald, Sludge Bomb, Rapid Spin, Toxic Spikes */
        {793, 0, 0, 0, 0, {408, 482, 447, 446}, 2, {{"ATTACK_TYPE_BOOSTER", 5, 1}, {"ATTACK_TYPE_BOOSTER", 3, 1}}, 0, 0, 0}, /* Nihilego; Power Gem, Sludge Wave, Grass Knot, Stealth Rock */
        {467, 0, 0, 0, 0, {126, 85, 411, 269}, 2, {{"ATTACK_TYPE_BOOSTER", 9, 1}, {"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Magmortar; Fire Blast, Thunderbolt, Focus Blast, Taunt */
    }, 0, {0}, 0, 0, NULL},
    {"valentine", "Funny Valentine", "My heart and actions are utterly unclouded... They are all those of 'Justice'.", 24 /* Abyss */, -1, 6, {
        {720, 0, 0, 0, 0, {593, 247, 411, 417}, 2, {{"ATTACK_TYPE_BOOSTER", 13, 1}, {"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0}, /* Hoopa; Hyperspace Hole, Shadow Ball, Focus Blast, Nasty Plot */
        {628, 0, 0, 0, 0, {413, 370, 369, 355}, 2, {{"ATTACK_TYPE_BOOSTER", 2, 1}, {"ATTACK_TYPE_BOOSTER", 0, 1}}, 0, 0, 0}, /* Braviary; Brave Bird, Close Combat, U-turn, Roost */
        {778, 0, 0, 0, 0, {583, 425, 14, 452}, 2, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"ATTACK_TYPE_BOOSTER", 17, 1}}, 0, 0, 0}, /* Mimikyu (disguised); Play Rough, Shadow Sneak, Swords Dance, Wood Hammer */
        {925, 0, 0, 0, 0, {860, 44, 331, 882}, 3, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"WIDE_LENS", -1, 1}, {"KINGS_ROCK", -1, 1}}, 0, 0, 0}, /* Maushold (four); Population Bomb, Bite, Bullet Seed, Tidy Up */
        {571, 0, 0, 1, 1, {399, 53, 188, 417}, 2, {{"ATTACK_TYPE_BOOSTER", 16, 1}, {"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Zoroark; Dark Pulse, Flamethrower, Sludge Bomb, Nasty Plot */
        {719, 1, 0, 1, 0, {591, 585, 414, 446}, 2, {{"ATTACK_TYPE_BOOSTER", 5, 1}, {"ATTACK_TYPE_BOOSTER", 17, 1}}, 0, 0, 0}, /* Diancie (mega); Diamond Storm, Moonblast, Earth Power, Stealth Rock */
    }, 0, {0}, 0, 0, NULL},
    {"polnareff", "Jean Pierre Polnareff", "I'm gonna turn you into a pincushion!", 20 /* Dojo */, -1, 5, {
        {589, 0, 0, 0, 0, {442, 224, 529, 14}, 2, {{"ATTACK_TYPE_BOOSTER", 8, 1}, {"ATTACK_TYPE_BOOSTER", 6, 1}}, 0, 0, 0}, /* Escavalier; Iron Head, Megahorn, Drill Run, Swords Dance */
        {681, 0, 0, 1, 0, {442, 425, 14, 588}, 3, {{"ATTACK_TYPE_BOOSTER", 8, 1}, {"ATTACK_TYPE_BOOSTER", 7, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Aegislash (shield); Iron Head, Shadow Sneak, Swords Dance, King’s Shield */
        {798, 0, 0, 0, 0, {348, 533, 684, 282}, 2, {{"ATTACK_TYPE_BOOSTER", 11, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}}, 0, 0, 0}, /* Kartana; Leaf Blade, Sacred Sword, Smart Strike, Knock Off */
        {676, 0, 0, 0, 0, {216, 538, 389, 369}, 2, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Furfrou; return.name, Cotton Guard, Sucker Punch, U-turn */
        {1024, 0, 0, 0, 0, {906, 414, 347, 229}, 3, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"LEFTOVERS", -1, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0}, /* Terapagos; Tera Starstorm, Earth Power, Calm Mind, Rapid Spin */
    }, 0, {0}, 0, 0, NULL},
    {"risotto", "Risotto Nero", "Metallica!", 13 /* Cave */, -1, 5, {
        {808, 0, 0, 0, 0, {430, 86, 151, 92}, 3, {{"ATTACK_TYPE_BOOSTER", 8, 1}, {"EVIOLITE", -1, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Meltan; Flash Cannon, Thunder Wave, Acid Armor, Toxic */
        {598, 0, 0, 0, 0, {360, 438, 73, 191}, 2, {{"ATTACK_TYPE_BOOSTER", 8, 1}, {"ATTACK_TYPE_BOOSTER", 11, 1}}, 0, 0, 0}, /* Ferrothorn; Gyro Ball, Power Whip, Leech Seed, Spikes */
        {352, 0, 0, 0, 0, {425, 282, 409, 252}, 2, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Kecleon; Shadow Sneak, Knock Off, Drain Punch, Fake Out */
        {461, 0, 0, 0, 0, {813, 282, 420, 14}, 3, {{"ATTACK_TYPE_BOOSTER", 14, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}, {"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Weavile; Triple Axel, Knock Off, Ice Shard, Swords Dance */
        {862, 0, 2, 1, 1, {792, 282, 263, 370}, 3, {{"FLAME_ORB", -1, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}, {"ATTACK_TYPE_BOOSTER", 0, 1}}, 0, 0, 0}, /* Obstagoon; Obstruct, Knock Off, Facade, Close Combat */
    }, 0, {0}, 0, 0, NULL},
    {"stroheim", "Rudolf von Stroheim", "You fool! German science is the finest in the world!", 41 /* Laboratory */, -1, 5, {
        {649, 2, 0, 0, 0, {546, 442, 369, 153}, 4, {{"MULTI_LENS", -1, 2}, {"GRIP_CLAW", -1, 4}, {"REVIVER_SEED", -1, 1}, {"SOUL_DEW", -1, 3}}, 0, 0, 0}, /* Genesect (burn); Techno Blast, Iron Head, U-turn, Explosion */
        {992, 0, 0, 0, 0, {409, 9, 370, 252}, 3, {{"LEFTOVERS", -1, 4}, {"BASE_STAT_BOOSTER", 1, 10}, {"BASE_STAT_BOOSTER", 2, 10}}, 0, 0, 0}, /* Iron Hands; Drain Punch, Thunder Punch, Close Combat, Fake Out */
        {295, 0, 2, 0, 0, {586, 315, 304, 59}, 1, {{"ATTACK_TYPE_BOOSTER", 0, 5}}, 0, 0, 0}, /* Exploud; Boomburst, Overheat, Hyper Voice, Blizzard */
        {966, 0, 2, 0, 0, {859, 441, 508, 442}, 4, {{"QUICK_CLAW", -1, 3}, {"ATTACK_TYPE_BOOSTER", 8, 4}, {"SHELL_BELL", -1, 3}, {"FOCUS_BAND", -1, 2}}, 0, 0, 0}, /* Revavroom; Spin Out, Gunk Shot, Shift Gear, Iron Head */
        {376, 1, 0, 0, 0, {309, 418, 428, 153}, 1, {{"ATTACK_TYPE_BOOSTER", 8, 5}}, 0, 0, 0}, /* Metagross (mega); Meteor Mash, Bullet Punch, Zen Headbutt, Explosion */
    }, 0, {0}, 0, 0, NULL},
    {"caesar", "Caesar Zeppeli", "My spirit is unbending! Witness the ultimate Zeppeli technique!", 20 /* Dojo */, -1, 4, {
        {730, 0, 0, 1, 0, {664, 585, 453, 304}, 0, {{0}}, 0, 0, 0}, /* Primarina; Sparkling Aria, Moonblast, Aqua Jet, Hyper Voice */
        {752, 0, 0, 0, 0, {710, 679, 564, 277}, 1, {{"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0}, /* Araquanid; Liquidation, Lunge, Sticky Web, Magic Coat */
        {700, 0, 0, 0, 0, {304, 585, 595, 98}, 0, {{0}}, 0, 0, 0}, /* Sylveon; Hyper Voice, Moonblast, Mystical Fire, Quick Attack */
        {448, 0, 0, 1, 2, {396, 370, 418, 245}, 1, {{"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0}, /* Lucario; Aura Sphere, Close Combat, Bullet Punch, Extreme Speed */
    }, 0, {0}, 0, 0, NULL},
    {"kakyoin", "Noriaki Kakyoin", "Rororerorerorerorerorero", 29 /* Temple */, -1, 5, {
        {254, 1, 0, 0, 0, {437, 406, 411, 202}, 1, {{"ATTACK_TYPE_BOOSTER", 11, 1}}, 0, 0, 0}, /* Sceptile (mega); Leaf Storm, Dragon Pulse, Focus Blast, Giga Drain */
        {302, 1, 0, 1, 0, {421, 492, 261, 105}, 0, {{0}}, 0, 0, 0}, /* Sableye (mega, shiny tier 1) (lorenzo 2026-12-06, was Tentacruel); Shadow Claw, Foul Play, Will-O-Wisp, Recover */
        {724, 0, 0, 0, 0, {662, 348, 389, 369}, 0, {{0}}, 0, 0, 0}, /* Decidueye; Spirit Shackle, Leaf Blade, Sucker Punch, U-turn */
        {429, 0, 0, 1, 1, {247, 595, 417, 220}, 1, {{"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0}, /* Mismagius; Shadow Ball, Mystical Fire, Nasty Plot, Pain Split */
        {420, 0, 0, 0, 0, {345, 73, 241, 74}, 0, {{0}}, 0, 0, 0}, /* Cherubi (lorenzo 2026-12-06, no item); Magical Leaf, Leech Seed, Sunny Day, Growth */
    }, 0, {0}, 0, 0, NULL},
    {"avdol", "Muhammad Avdol", "I truly did plan to send you to the hospital", 18 /* Volcano */, -1, 4, {
        {257, 0, 0, 0, 0, {394, 370, 182, 14}, 2, {{"ATTACK_TYPE_BOOSTER", 9, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0}, /* Blaziken; Flare Blitz, Close Combat, Protect, Swords Dance */
        {655, 0, 0, 0, 0, {53, 94, 595, 347}, 2, {{"ATTACK_TYPE_BOOSTER", 9, 1}, {"ATTACK_TYPE_BOOSTER", 13, 1}}, 0, 0, 0}, /* Delphox; Flamethrower, Psychic, Mystical Fire, Calm Mind */
        {663, 0, 0, 0, 0, {413, 394, 355, 369}, 3, {{"ATTACK_TYPE_BOOSTER", 2, 1}, {"ATTACK_TYPE_BOOSTER", 9, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0}, /* Talonflame; Brave Bird, Flare Blitz, Roost, U-turn */
        {178, 0, 0, 0, 0, {94, 403, 355, 100}, 3, {{"ATTACK_TYPE_BOOSTER", 13, 1}, {"ATTACK_TYPE_BOOSTER", 2, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Xatu; Psychic, Air Slash, Roost, Teleport */
    }, 0, {0}, 0, 0, NULL},
    {"vanillaice", "Vanilla Ice", "Into the void of absolute dark! Cream, devour them!", 24 /* Abyss */, -1, 5, {
        {799, 0, 0, 0, 0, {242, 407, 484, 282}, 2, {{"LEFTOVERS", -1, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0}, /* Guzzlord; Crunch, Dragon Rush, Heavy Slam, Knock Off */
        {362, 0, 0, 0, 0, {38, 89, 242, 153}, 2, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"ATTACK_TYPE_BOOSTER", 5, 1}}, 0, 0, 0}, /* Glalie; Double-Edge, Earthquake, Crunch, Explosion */
        {442, 0, 0, 1, 0, {389, 506, 261, 492}, 0, {{0}}, 0, 0, 0}, /* Spiritomb; Sucker Punch, Hex, Will-O-Wisp, Foul Play */
        {635, 0, 0, 0, 0, {399, 434, 126, 369}, 2, {{"ATTACK_TYPE_BOOSTER", 16, 1}, {"ATTACK_TYPE_BOOSTER", 15, 1}}, 0, 0, 0}, /* Hydreigon; Dark Pulse, Draco Meteor, Fire Blast, U-turn */
        {94, 2, 0, 0, 0, {247, 188, 411, 417}, 0, {{0}}, 0, 0, 0}, /* Gengar (gigantamax) (lorenzo 2026-12-06, no item); Shadow Ball, Sludge Bomb, Focus Blast, Nasty Plot */
    }, 0, {0}, 0, 0, NULL},
    {"holhorse", "Hol Horse", "I'm strictly a 'Number Two' guy, but I never miss my mark!", 23 /* Wasteland */, -1, 3, {
        {818, 0, 0, 0, 0, {745, 58, 369, 403}, 2, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"SCOPE_LENS", -1, 1}}, 0, 0, 0}, /* Inteleon; Snipe Shot, Ice Beam, U-turn, Air Slash */
        {750, 0, 0, 0, 0, {667, 334, 776, 484}, 0, {{0}}, 0, 0, 0}, /* Mudsdale; High Horsepower, Iron Defense, Body Press, Heavy Slam */
        {128, 0, 0, 0, 0, {38, 89, 370, 37}, 1, {{"ATTACK_TYPE_BOOSTER", 0, 1}}, 0, 0, 0}, /* Tauros; Double-Edge, Earthquake, Close Combat, Thrash */
    }, 0, {0}, 0, 0, NULL},
    {"iggy", "Iggy", "*farts*", 14 /* Desert */, -1, 4, {
        {943, 0, 0, 0, 0, {242, 583, 746, 575}, 1, {{"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Mabosstiff; Crunch, Play Rough, Jaw Lock, Parting Shot */
        {450, 0, 0, 0, 0, {89, 303, 446, 18}, 0, {{0}}, 0, 0, 0}, /* Hippowdon; Earthquake, Slack Off, Stealth Rock, Whirlwind */
        {770, 0, 0, 0, 0, {414, 247, 659, 202}, 1, {{"ATTACK_TYPE_BOOSTER", 4, 1}}, 0, 0, 0}, /* Palossand; Earth Power, Shadow Ball, Shore Up, Giga Drain */
        {508, 0, 0, 0, 0, {216, 242, 583, 276}, 1, {{"ATTACK_TYPE_BOOSTER", 0, 1}}, 0, 0, 0}, /* Stoutland; Return, Crunch, Play Rough, Superpower */
    }, 0, {0}, 0, 0, NULL},
    {"narancia", "Narancia Ghirga", "Aerosmith! Volare Via!", 21 /* Factory */, -1, 4, {
        {886, 0, 0, 0, 0, {751, 566, 369, 389}, 2, {{"ATTACK_TYPE_BOOSTER", 15, 1}, {"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0}, /* Drakloak; Dragon Darts, Phantom Force, U-turn, Sucker Punch */
        {380, 0, 0, 0, 0, {296, 406, 396, 355}, 2, {{"ATTACK_TYPE_BOOSTER", 13, 1}, {"ATTACK_TYPE_BOOSTER", 15, 1}}, 0, 0, 0}, /* Latias (lorenzo 2026-12-06, was Mega Latios); Mist Ball, Dragon Pulse, Aura Sphere, Roost */
        {715, 0, 0, 0, 0, {586, 434, 542, 369}, 2, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"ATTACK_TYPE_BOOSTER", 15, 1}}, 0, 0, 0}, /* Noivern; Boomburst, Draco Meteor, Hurricane, U-turn */
        {227, 0, 0, 0, 0, {413, 355, 191, 18}, 3, {{"ATTACK_TYPE_BOOSTER", 2, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Skarmory; Brave Bird, Roost, Spikes, Whirlwind */
    }, 0, {0}, 0, 0, NULL},
    {"bruno", "Bruno Bucciarati", "Arrivederci! Sticky Fingers!", 8 /* Beach */, -1, 4, {
        {354, 1, 0, 1, 0, {809, 425, 282, 194}, 0, {{0}}, 0, 0, 0}, /* Banette (mega); Poltergeist, Shadow Sneak, Knock Off, Destiny Bond */
        {625, 0, 0, 1, 0, {442, 389, 282, 14}, 0, {{0}}, 0, 0, 0}, /* Bisharp; Iron Head, Sucker Punch, Knock Off, Swords Dance */
        {707, 0, 0, 0, 0, {583, 191, 86, 115}, 0, {{0}}, 0, 0, 0}, /* Klefki; Play Rough, Spikes, Thunder Wave, Reflect */
        {448, 0, 0, 0, 0, {396, 370, 309, 245}, 1, {{"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0}, /* Lucario; Aura Sphere, Close Combat, Meteor Mash, Extreme Speed */
    }, 0, {0}, 0, 0, NULL},
    {"abbacchio", "Leone Abbacchio", "Moody Blues!", 19 /* Graveyard */, -1, 3, {
        {233, 0, 0, 1, 0, {161, 58, 85, 105}, 1, {{"EVIOLITE", -1, 1}}, 0, 0, 0}, /* Porygon2; Tri Attack, Ice Beam, Thunderbolt, Recover */
        {132, 0, 2, 1, 0, {144, 0, 0, 0}, 0, {{0}}, 0, 0, 0}, /* Ditto; Transform */
        {571, 0, 0, 0, 0, {399, 53, 188, 417}, 1, {{"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Zoroark; Dark Pulse, Flamethrower, Sludge Bomb, Nasty Plot */
    }, 0, {0}, 0, 0, NULL},
    {"weather", "Weather Report", "You... The kind of evil that doesn't realize that it's evil... is the worst one there is...", 30 /* Slum */, -1, 5, {
        {351, 0, 0, 0, 0, {311, 126, 56, 59}, 0, {{0}}, 0, 0, 0}, /* Castform; Weather Ball, Fire Blast, Hydro Pump, Blizzard */
        {186, 0, 2, 0, 0, {503, 92, 182, 156}, 1, {{"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0}, /* Politoed; Scald, Toxic, Protect, Rest */
        {6706, 0, 0, 0, 0, {406, 188, 330, 151}, 1, {{"ATTACK_TYPE_BOOSTER", 3, 1}}, 0, 0, 0}, /* Goodra; Dragon Pulse, Sludge Bomb, Muddy Water, Acid Armor */
        {641, 0, 0, 0, 0, {846, 542, 369, 282}, 0, {{0}}, 0, 0, 0}, /* Tornadus (incarnate); Bleakwind Storm, Hurricane, U-turn, Knock Off */
        {642, 1, 0, 0, 0, {85, 521, 411, 447}, 1, {{"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Thundurus (therian); Thunderbolt, Volt Switch, Focus Blast, Grass Knot */
    }, 0, {0}, 0, 0, NULL},
    {"johnny", "Johnny Joestar", "Gyro! What are you trying to make her do?! She's only 14!", 14 /* Desert */, -1, 4, {
        {4080, 0, 0, 1, 1, {801, 188, 94, 303}, 0, {{0}}, 0, 0, 0}, /* Slowbro; Shell Side Arm, Sludge Bomb, Psychic, Slack Off */
        {237, 0, 0, 0, 0, {229, 370, 813, 389}, 1, {{"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0}, /* Hitmontop; Rapid Spin, Close Combat, Triple Axel, Sucker Punch */
        {896, 0, 0, 0, 0, {556, 667, 370, 14}, 0, {{0}}, 0, 0, 0}, /* Glastrier; Icicle Crash, High Horsepower, Close Combat, Swords Dance */
        {724, 0, 0, 1, 0, {662, 348, 389, 369}, 1, {{"SCOPE_LENS", -1, 1}}, 0, 0, 0}, /* Decidueye; Spirit Shackle, Leaf Blade, Sucker Punch, U-turn */
    }, 0, {0}, 0, 0, NULL},
    {"sandman", "Sandman", "I will cross the continent with my feet alone.", 14 /* Desert */, -1, 4, {
        {291, 0, 0, 0, 0, {814, 404, 14, 182}, 0, {{0}}, 0, 0, 0}, /* Ninjask; Dual Wingbeat, X-Scissor, Swords Dance, Protect */
        {849, 0, 0, 0, 0, {786, 586, 188, 521}, 1, {{"ATTACK_TYPE_BOOSTER", 12, 1}}, 0, 0, 0}, /* Toxtricity (amped); Overdrive, Boomburst, Sludge Bomb, Volt Switch */
        {85, 0, 0, 0, 0, {413, 65, 26, 14}, 0, {{0}}, 0, 0, 0}, /* Dodrio; Brave Bird, Drill Peck, Jump Kick, Swords Dance */
        {330, 0, 0, 0, 0, {89, 337, 369, 349}, 2, {{"ATTACK_TYPE_BOOSTER", 4, 1}, {"ATTACK_TYPE_BOOSTER", 15, 1}}, 0, 0, 0}, /* Flygon; Earthquake, Dragon Claw, U-turn, Dragon Dance */
    }, 0, {0}, 0, 0, NULL},
    {"diego", "Diego Brando", "Ohh...are you wondering why I was eating those rocks?", 23 /* Wasteland */, -1, 5, {
        {253, 0, 0, 0, 0, {348, 404, 98, 14}, 0, {{0}}, 0, 0, 0}, /* Grovyle; Leaf Blade, X-Scissor, Quick Attack, Swords Dance */
        {880, 0, 0, 0, 0, {754, 200, 89, 332}, 1, {{"ATTACK_TYPE_BOOSTER", 12, 1}}, 0, 0, 0}, /* Dracozolt; Bolt Beak, Outrage, Earthquake, Aerial Ace */
        {567, 0, 0, 0, 0, {512, 444, 89, 369}, 1, {{"ATTACK_TYPE_BOOSTER", 2, 1}}, 0, 0, 0}, /* Archeops; Acrobatics, Stone Edge, Earthquake, U-turn */
        {445, 0, 0, 0, 0, {89, 200, 14, 444}, 1, {{"ATTACK_TYPE_BOOSTER", 4, 1}}, 0, 0, 0}, /* Garchomp; Earthquake, Outrage, Swords Dance, Stone Edge */
        {483, 0, 0, 0, 0, {459, 430, 414, 396}, 0, {{0}}, 0, 0, 0}, /* Dialga; Roar of Time, Flash Cannon, Earth Power, Aura Sphere */
    }, 0, {0}, 0, 0, NULL},
    {"shigechi", "Shigechi", "You won't get nothing from me! Not a single yen!", 26 /* Construction Site */, -1, 4, {
        {925, 0, 0, 0, 0, {860, 44, 369, 882}, 1, {{"KINGS_ROCK", -1, 1}}, 0, 0, 0}, /* Maushold (four); Population Bomb, Bite, U-turn, Tidy Up */
        {999, 1, 0, 0, 0, {310, 33, 168, 109}, 0, {{0}}, 0, 0, 0}, /* Gimmighoul (roaming); Astonish, Tackle, Thief, Confuse Ray */
        {820, 0, 0, 0, 0, {34, 242, 89, 747}, 2, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"BERRY", 0, 1}}, 0, 0, 0}, /* Greedent; Body Slam, Crunch, Earthquake, Stuff Cheeks */
        {102, 0, 0, 1, 0, {94, 202, 79, 73}, 0, {{0}}, 0, 0, 0}, /* Exeggcute (shiny tier 1, lorenzo 2026-12-06, no item); Psychic, Giga Drain, Sleep Powder, Leech Seed */
    }, 0, {0}, 0, 0, NULL},
    {"josuke", "Josuke Higashikata", "What did you just say about my hair?!", 1 /* Plains */, -1, 5, {
        {719, 0, 0, 1, 0, {591, 585, 215, 776}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Diancie; Diamond Storm, Moonblast, Heal Bell, Body Press */
        {931, 1, 0, 0, 0, {413, 263, 575, 98}, 0, {{0}}, 0, 0, 0}, /* Squawkabilly (blue plumage, Intimidate), lorenzo 2026-11-29 in place of Bouffalant; moves are Claude's pick: Brave Bird, Facade, Parting Shot, Quick Attack */
        {675, 0, 0, 0, 0, {370, 282, 418, 575}, 2, {{"ATTACK_TYPE_BOOSTER", 1, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Pangoro; Close Combat, Knock Off, Bullet Punch, Parting Shot */
        {764, 0, 1, 0, 0, {666, 577, 347, 235}, 0, {{0}}, 0, 0, 0}, /* Comfey; Floral Healing, Draining Kiss, Calm Mind, Synthesis */
        {936, 0, 0, 1, 0, {890, 797, 396, 347}, 1, {{"ATTACK_TYPE_BOOSTER", 9, 1}}, 0, 0, 0}, /* Armarouge; Armor Cannon, Expanding Force, Aura Sphere, Calm Mind */
    }, 0, {0}, 0, 0, NULL},
    {"rohan", "Rohan Kishibe", "It's great! I've found the perfect inspiration for my comics!!", 41 /* Laboratory */, -1, 4, {
        {235, 0, 0, 0, 0, {147, 564, 417, 226}, 2, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"BERRY", 1, 1}}, 0, 0, 0}, /* Smeargle; Spore, Sticky Web, Nasty Plot, Baton Pass */
        {765, 0, 0, 1, 0, {689, 94, 492, 433}, 2, {{"ATTACK_TYPE_BOOSTER", 13, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Oranguru; Instruct, Psychic, Foul Play, Trick Room */
        {168, 0, 0, 0, 0, {564, 672, 224, 389}, 2, {{"ATTACK_TYPE_BOOSTER", 3, 1}, {"ATTACK_TYPE_BOOSTER", 6, 1}}, 0, 0, 0}, /* Ariados; Sticky Web, Toxic Thread, Megahorn, Sucker Punch */
        {201, 17, 0, 0, 0, {237, 0, 0, 0}, 1, {{"ATTACK_TYPE_BOOSTER", 13, 1}}, 0, 0, 0}, /* Unown (r); Hidden Power */
    }, 0, {0}, 0, 0, NULL},
    {"giorno", "Giorno Giovanna", "I, Giorno Giovanna, have a dream!", 2 /* Grass */, -1, 5, {
        {1000, 0, 0, 0, 0, {874, 247, 417, 105}, 2, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}}, 0, 0, 0}, /* Gholdengo; Make It Rain, Shadow Ball, Nasty Plot, Recover */
        {3, 1, 0, 0, 0, {202, 188, 414, 235}, 2, {{"ATTACK_TYPE_BOOSTER", 11, 1}, {"ATTACK_TYPE_BOOSTER", 3, 1}}, 0, 0, 0}, /* Venusaur (mega); Giga Drain, Sludge Bomb, Earth Power, Synthesis */
        {166, 0, 0, 1, 0, {409, 183, 405, 115}, 0, {{0}}, 0, 0, 0}, /* Ledian; Drain Punch, Mach Punch, Bug Buzz, Reflect */
        {510, 0, 0, 0, 0, {282, 389, 369, 252}, 0, {{0}}, 0, 0, 0}, /* Liepard; Knock Off, Sucker Punch, U-turn, Fake Out */
        {716, 0, 0, 1, 2, {601, 585, 411, 87}, 1, {{"ATTACK_TYPE_BOOSTER", 17, 1}}, 0, 0, 0}, /* Xerneas (neutral); Geomancy, Moonblast, Focus Blast, Thunder */
    }, 0, {0}, 0, 0, NULL},
    /* the third batch (lorenzo 2026-11-22) */
    {"ghiaccio", "Ghiaccio", "learn a little italian puttana! Its called Venezia", 15 /* Ice Cave */, -1, 5, {
        {615, 0, 0, 0, 0, {883, 115, 573, 105}, 0, {{0}}, 0, 0, 0}, /* Cryogonal (Levitate); Snowscape, Reflect, Freeze-Dry, Recover; Light Clay: not in PokeRogue, ask */
        {2028, 0, 2, 0, 0, {813, 442, 229, 89}, 0, {{0}}, 0, 0, 0}, /* Alolan Sandslash (Slush Rush); Triple Axel, Iron Head, Rapid Spin, Earthquake */
        {461, 0, 0, 0, 0, {400, 556, 420, 14}, 1, {{"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Weavile (Pressure), Black Glasses; Night Slash, Icicle Crash, Ice Shard, Swords Dance */
        {362, 0, 0, 0, 0, {861, 242, 269, 153}, 0, {{0}}, 0, 0, 0}, /* Glalie (Inner Focus); Ice Spinner, Crunch, Taunt, Explosion */
        {998, 0, 0, 0, 0, {862, 333, 89, 349}, 1, {{"ATTACK_TYPE_BOOSTER", 14, 1}}, 0, 0, 0}, /* Baxcalibur (Thermal Exchange), Never-Melt Ice; Glaive Rush, Icicle Spear, Earthquake, Dragon Dance */
    }, 1, {31 /* Snowy Forest */}, 0, 0, NULL},
    {"prosciutto", "Prosciutto & Pesci", "I'm angry at your spiritual weakness, Pesci.", 30 /* Slum */, -1, 4, {
        {4110, 0, 1, 0, 0, {790, 188, 261, 220}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Galarian Weezing (Neutralizing Gas), Black Sludge is no held item in PokeRogue -> Leftovers (asked); Strange Steam, Sludge Bomb, Will-O-Wisp, Pain Split */
        {781, 0, 0, 0, 0, {677, 438, 566, 14}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Dhelmise (Steelworker), Leftovers; Anchor Shot, Power Whip, Phantom Force, Swords Dance */
        {354, 1, 0, 0, 0, {421, 261, 194, 269}, 0, {{0}}, 0, 0, 0}, /* Banette (mega) (Prankster); Shadow Claw, Will-O-Wisp, Destiny Bond, Taunt */
        {904, 0, 2, 0, 0, {839, 242, 710, 453}, 0, {{0}}, 0, 0, 0}, /* Overqwil (Intimidate); Barb Barrage, Crunch, Liquidation, Aqua Jet */
    }, 0, {0}, 1 /* a double battle */, 0, NULL},
    {"jodio", "Jodio Joestar", "you were jamming out to Dua Lipa too hard", 8 /* Beach */, -1, 5, {
        {279, 0, 1, 0, 0, {311, 542, 369, 355}, 1, {{"MYSTICAL_ROCK", -1, 1}}, 0, 0, 0}, /* Pelipper (Drizzle), Damp Rock -> Mystical Rock (ask); Weather Ball, Hurricane, U-turn, Roost */
        {752, 0, 0, 0, 0, {710, 141, 564, 243}, 1, {{"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0}, /* Araquanid (Water Bubble), Mystic Water; Liquidation, Leech Life, Sticky Web, Mirror Coat */
        {302, 0, 2, 0, 0, {261, 282, 492, 105}, 0, {{0}}, 0, 0, 0}, /* Sableye (Prankster); Will-O-Wisp, Knock Off, Foul Play, Recover */
        {560, 1, 0, 0, 0, {409, 282, 339, 398}, 1, {{"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Scrafty (mega) (Intimidate), Black Glasses; Drain Punch, Knock Off, Bulk Up, Poison Jab */
        {1000, 0, 0, 0, 0, {874, 247, 87, 417}, 0, {{0}}, 0, 0, 0}, /* Gholdengo (Good as Gold); Make It Rain, Shadow Ball, Thunder, Nasty Plot */
    }, 0, {0}, 0, 0, NULL},
    {"jonathan", "Jonathan Joestar", "I strive to be a true gentleman!", 22 /* Ruins */, -1, 4, {
        {508, 0, 0, 0, 0, {216, 583, 242, 528}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Stoutland (Intimidate), Leftovers; Return, Play Rough, Crunch, Wild Charge */
        {149, 0, 2, 0, 0, {349, 245, 7, 9}, 0, {{0}}, 0, 0, 0}, /* Dragonite (Multiscale); Dragon Dance, Extreme Speed, Fire Punch, Thunder Punch; no item (lorenzo: Weakness Policy is not in PokeRogue) */
        {936, 0, 0, 0, 0, {890, 396, 94, 241}, 1, {{"ATTACK_TYPE_BOOSTER", 9, 1}}, 0, 0, 0}, /* Armarouge (Flash Fire), Charcoal; Armor Cannon, Aura Sphere, Psychic, Sunny Day */
        {475, 1, 0, 0, 0, {533, 427, 370, 14}, 0, {{0}}, 0, 0, 0}, /* Gallade (mega) (Inner Focus); Sacred Sword, Psycho Cut, Close Combat, Swords Dance */
    }, 0, {0}, 0, 0, NULL},
    /* Tooru (lorenzo 2026-11-22: the species, Absol's Super Luck and Scope Lens, Mr. Rime's roles, Cofagrigus's Mummy and moves, Darkrai's Bad
     * Dreams and Dark Void; 2026-11-23 "generate the moveset yourself": the other moves, abilities and items are Claude's picks) */
    {"tooru", "Tooru", "Looks like we ran into each other at a good time.", 5 /* Forest */, -1, 6, {
        {465, 0, 2, 0, 0, {438, 282, 79, 73}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Tangrowth (Regenerator), Leftovers; Power Whip, Knock Off, Sleep Powder, Leech Seed */
        {359, 0, 1, 0, 0, {400, 427, 389, 14}, 1, {{"SCOPE_LENS", -1, 1}}, 0, 0, 0}, /* Absol (Super Luck), Scope Lens; Night Slash, Psycho Cut, Sucker Punch, Swords Dance */
        {866, 0, 1, 0, 0, {115, 113, 229, 573}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Mr. Rime (Screen Cleaner), Leftovers; Reflect, Light Screen, Rapid Spin, Freeze-Dry */
        {934, 0, 0, 0, 0, {864, 105, 446, 776}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Garganacl (Purifying Salt), Leftovers; Salt Cure, Recover, Stealth Rock, Body Press */
        {563, 0, 0, 0, 0, {228, 220, 506, 261}, 1, {{"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0}, /* Cofagrigus (Mummy), Spell Tag; Pursuit (P: no double damage on a switch-out), Pain Split, Hex, Will-O-Wisp */
        {491, 0, 0, 0, 0, {464, 399, 417, 188}, 1, {{"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Darkrai (Bad Dreams), Black Glasses; Dark Void, Dark Pulse, Nasty Plot, Sludge Bomb */
    }, 0, {0}, 0, 0, NULL},
    /* Okuyasu (lorenzo 2026-11-22/23: species, moves, items, default abilities; Pancham's moves were "any fitting moves", Claude's pick;
     * "white scarf" read as the Silk Scarf). Space, where trainers come one wave in 16 ("keep him in space"). */
    {"okuyasu", "Okuyasu Nijimura", "I'm just dying to erase your goddamn existence", 25 /* Space */, -1, 6, {
        {484, 0, 0, 0, 0, {460, 56, 414, 126}, 0, {{0}}, 0, 0, 0}, /* Palkia; Spacial Rend, Hydro Pump, Earth Power, Fire Blast */
        {992, 0, 0, 0, 0, {409, 528, 8, 484}, 0, {{0}}, 0, 0, 0}, /* Iron Hands; Drain Punch, Wild Charge, Ice Punch, Heavy Slam */
        {891, 0, 0, 0, 0, {370, 339, 8, 369}, 1, {{"EVIOLITE", -1, 1}}, 0, 0, 0}, /* Kubfu, Eviolite; Close Combat, Bulk Up, Ice Punch, U-turn */
        {674, 0, 0, 0, 0, {509, 282, 242, 575}, 1, {{"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0}, /* Pancham, Black Glasses; Circle Throw, Knock Off, Crunch, Parting Shot */
        {720, 0, 0, 0, 0, {593, 428, 409, 441}, 0, {{0}}, 0, 0, 0}, /* Hoopa; Hyperspace Hole, Zen Headbutt, Drain Punch, Gunk Shot */
        {143, 0, 0, 0, 0, {174, 34, 89, 242}, 2, {{"BERRY", 0, 1}, {"ATTACK_TYPE_BOOSTER", 0, 1}}, 0, 0, 0}, /* Snorlax, Sitrus Berry, Silk Scarf; Curse, Body Slam, Earthquake, Crunch */
    }, 0, {0}, 0, 0, NULL},
    /* the fifth batch (lorenzo 2026-11-29): teams, items, biomes, lines from his teamsheet; default abilities; Speedwagon's Obstagoon is Adamant with
     * Soul Dew (the member's nature field); Gappy says his line twice, on two lines of the box. Oingo & Boingo wait for a sprite. */
    {"hermes", "Hermes Costello", "OK asshole! Time to give back the money you stole!", 17 /* Power Plant */, -1, 4, {
        {68, 0, 0, 0, 0, {38, 370, 418, 282}, 0, {{0}}, 0, 0, 0}, /* Machamp (Guts); Double-Edge, Close Combat, Bullet Punch, Knock Off */
        {861, 0, 0, 0, 0, {789, 389, 575, 252}, 1, {{"ATTACK_TYPE_BOOSTER", 17, 1}}, 0, 0, 0}, /* Grimmsnarl (Prankster); Spirit Break, Sucker Punch, Parting Shot, Fake Out */
        {701, 0, 0, 0, 0, {14, 512, 560, 227}, 0, {{0}}, 0, 0, 0}, /* Hawlucha (Limber); Swords Dance, Acrobatics, Flying Press, Encore */
        {711, 0, 0, 0, 0, {567, 809, 194, 425}, 1, {{"BERRY", 0, 1}}, 0, 0, 0}, /* Gourgeist (Pickup); Trick-or-Treat, Poltergeist, Destiny Bond, Shadow Sneak */
    }, 0, {0}, 0, 0, NULL},
    {"speedwagon", "Robert E. O. Speedwagon", "Fate, huh...? Some people are, just fated to meet each other...", 22 /* Ruins */, -1, 4, {
        {430, 0, 0, 0, 0, {400, 389, 413, 366}, 0, {{0}}, 0, 0, 0}, /* Honchkrow (Insomnia); Night Slash, Sucker Punch, Brave Bird, Tailwind */
        {59, 0, 0, 0, 0, {394, 245, 370, 270}, 0, {{0}}, 0, 0, 0}, /* Arcanine (Intimidate); Flare Blitz, Extreme Speed, Close Combat, Helping Hand */
        {862, 0, 0, 0, 0, {792, 282, 263, 575}, 1, {{"SOUL_DEW", -1, 1}}, 4, 0, 0}, /* Obstagoon (Reckless); Obstruct, Knock Off, Facade, Parting Shot, Adamant */
        {18, 0, 0, 0, 0, {403, 257, 369, 98}, 1, {{"ATTACK_TYPE_BOOSTER", 2, 1}}, 0, 0, 0}, /* Pidgeot (Keen Eye); Air Slash, Heat Wave, U-turn, Quick Attack */
    }, 0, {0}, 0, 0, NULL},
    {"ff", "F.F.", "Hey, you! Don't you even think about going near my water!", 7 /* Swamp */, -1, 4, {
        {746, 0, 0, 0, 0, {56, 58, 812, 392}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Wishiwashi (Schooling); Hydro Pump, Ice Beam, Flip Turn, Aqua Ring */
        {442, 0, 0, 0, 0, {247, 399, 389, 220}, 0, {{0}}, 0, 0, 0}, /* Spiritomb (Pressure); Shadow Ball, Dark Pulse, Sucker Punch, Pain Split */
        {693, 0, 0, 0, 0, {352, 396, 399, 406}, 1, {{"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Clawitzer (Mega Launcher); Water Pulse, Aura Sphere, Dark Pulse, Dragon Pulse */
        {224, 0, 0, 0, 0, {190, 331, 350, 58}, 1, {{"SCOPE_LENS", -1, 1}}, 0, 0, 0}, /* Octillery (Suction Cups); Octazooka, Bullet Seed, Rock Blast, Ice Beam */
    }, 0, {0}, 0, 0, NULL},
    {"narciso", "Narciso Anasui", "If there's no Mickey, this shit ain't Disney!!", 11 /* Mountain */, -1, 5, {
        {479, 0, 0, 0, 0, {247, 85, 521, 261}, 1, {{"ATTACK_TYPE_BOOSTER", 12, 1}}, 0, 0, 0}, /* Rotom (Levitate); Shadow Ball, Thunderbolt, Volt Switch, Will-O-Wisp */
        {367, 0, 0, 0, 0, {291, 242, 423, 389}, 0, {{0}}, 0, 0, 0}, /* Huntail (Swift Swim); Dive, Crunch, Ice Fang, Sucker Punch */
        {368, 0, 0, 0, 0, {291, 94, 58, 577}, 0, {{0}}, 0, 0, 0}, /* Gorebyss (Swift Swim); Dive, Psychic, Ice Beam, Draining Kiss */
        {778, 0, 0, 0, 0, {583, 421, 425, 566}, 1, {{"BERRY", 0, 1}}, 0, 0, 0}, /* Mimikyu (Disguise); Play Rough, Shadow Claw, Shadow Sneak, Phantom Force */
        {959, 0, 0, 0, 0, {893, 583, 282, 252}, 1, {{"FOCUS_BAND", -1, 1}}, 0, 0, 0}, /* Tinkaton (Mold Breaker); Gigaton Hammer, Play Rough, Knock Off, Fake Out */
    }, 0, {0}, 0, 0, NULL},
    {"mountaintim", "Mountain Tim", "I'm a cowboy. All I wanted was a place to come home to...", 12 /* Badlands */, -1, 4, {
        {918, 0, 0, 0, 0, {852, 564, 509, 660}, 1, {{"BERRY", 0, 1}}, 0, 0, 0}, /* Spidops (Insomnia); Silk Trap, Sticky Web, Circle Throw, First Impression */
        {128, 0, 0, 0, 0, {873, 370, 89, 528}, 0, {{0}}, 0, 0, 0}, /* Tauros (Intimidate); Raging Bull, Close Combat, Earthquake, Wild Charge */
        {626, 0, 0, 0, 0, {543, 224, 667, 675}, 0, {{0}}, 0, 0, 0}, /* Bouffalant (Reckless); Head Charge, Megahorn, High Horsepower, Throat Chop */
        {4078, 0, 0, 0, 0, {583, 427, 667, 14}, 0, {{0}}, 0, 0, 0}, /* Rapidash (Galarian) (Run Away); Play Rough, Psycho Cut, High Horsepower, Swords Dance */
    }, 0, {0}, 0, 0, NULL},
    {"trish", "Trish Una", "H..hey you! Where do you think your fingers are going!?", 28 /* Fairy Cave */, -1, 5, {
        {648, 1, 0, 1, 0, {547, 370, 813, 282}, 0, {{0}}, 0, 0, 0}, /* Meloetta (pirouette forme) (Serene Grace), shiny tier 1 (lorenzo 2026-12-08); Relic Song, Close Combat, Triple Axel, Knock Off */
        {282, 0, 0, 0, 0, {585, 94, 595, 347}, 1, {{"ATTACK_TYPE_BOOSTER", 17, 1}}, 0, 0, 0}, /* Gardevoir (Synchronize); Moonblast, Psychic, Mystical Fire, Calm Mind */
        {706, 0, 0, 0, 0, {406, 151, 776, 53}, 0, {{0}}, 0, 0, 0}, /* Goodra (Sap Sipper); Dragon Pulse, Acid Armor, Body Press, Flamethrower */
        {763, 0, 0, 0, 0, {688, 136, 813, 369}, 0, {{0}}, 0, 0, 0}, /* Tsareena (Leaf Guard); Trop Kick, High Jump Kick, Triple Axel, U-turn */
        {350, 0, 0, 0, 0, {503, 58, 243, 105}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Milotic (Marvel Scale); Scald, Ice Beam, Mirror Coat, Recover */
    }, 0, {0}, 0, 0, NULL},
    {"gappy", "Josuke \"Gappy\" Higashikata", "I love large-size French fries\nI love large-size French fries", 16 /* Meadow */, -1, 5, {
        {150, 0, 0, 0, 0, {540, 396, 58, 105}, 0, {{0}}, 0, 0, 0}, /* Mewtwo (Pressure); Psystrike, Aura Sphere, Ice Beam, Recover */
        {818, 0, 0, 0, 0, {745, 403, 399, 369}, 0, {{0}}, 0, 0, 0}, /* Inteleon (Torrent); Snipe Shot, Air Slash, Dark Pulse, U-turn */
        {752, 0, 0, 0, 0, {710, 141, 564, 243}, 0, {{0}}, 0, 0, 0}, /* Araquanid (Water Bubble); Liquidation, Leech Life, Sticky Web, Mirror Coat */
        {781, 0, 0, 0, 0, {677, 438, 809, 229}, 0, {{0}}, 0, 0, 0}, /* Dhelmise (Steelworker); Anchor Shot, Power Whip, Poltergeist, Rapid Spin */
        {214, 0, 0, 0, 0, {224, 370, 350, 331}, 0, {{0}}, 0, 0, 0}, /* Heracross (Swarm); Megahorn, Close Combat, Rock Blast, Bullet Seed */
    }, 0, {0}, 0, 0, NULL},
    {"howler", "Howler", "That shitty lawyer Key West already said you won't be getting off this ship.", 40 /* Island */, -1, 5, {
        {788, 0, 0, 0, 0, {585, 56, 54, 114}, 0, {{0}}, 0, 0, 0}, /* Tapu Fini (Misty Surge); Moonblast, Hydro Pump, Mist, Haze */
        {4110, 0, 1, 0, 0, {790, 581, 499, 432}, 0, {{0}}, 0, 0, 0}, /* Galarian Weezing (Neutralizing Gas); Strange Steam, Misty Terrain, Clear Smog, Defog */
        {1000, 0, 0, 0, 0, {874, 247, 417, 105}, 0, {{0}}, 0, 0, 0}, /* Gholdengo (Good as Gold); Make It Rain, Shadow Ball, Nasty Plot, Recover */
        {792, 0, 0, 1, 0, {714, 585, 347, 236}, 1, {{"MULTI_LENS", -1, 1}}, 0, 0, 0}, /* Lunala (Shadow Shield), shiny (tier 1, assumed), Multi Lens; Moongeist Beam, Moonblast, Calm Mind, Moonlight */
        {334, 1, 0, 1, 0, {304, 53, 538, 355}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Altaria (mega) (Pixilate), shiny (tier 1, assumed), Leftovers; Hyper Voice, Flamethrower, Cotton Guard, Roost */
    }, 0, {0}, 0, 6 /* Fog for the whole fight (lorenzo 2026-11-30) */, NULL},
    {"cioccolatasecco", "Cioccolata & Secco", "Oooh!! Good good good!! That's an excellent recording, Secco!", 3 /* Tall Grass */, -1, 6, {
        {591, 0, 2, 0, 0, {147, 476, 676, 188}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Cioccolata: Amoonguss (Regenerator), Leftovers; Spore, Rage Powder, Pollen Puff, Sludge Bomb */
        {537, 0, 2, 0, 0, {330, 414, 196, 182}, 1, {{"BERRY", 0, 1}}, 0, 0, 0}, /* Secco: Seismitoad (Water Absorb), Sitrus Berry; Muddy Water, Earth Power, Icy Wind, Protect */
        {579, 0, 1, 0, 0, {356, 94, 412, 105}, 1, {{"SOUL_DEW", -1, 1}}, 16 /* Modest */, 0, 0}, /* Cioccolata: Reuniclus (Magic Guard), Soul Dew, Modest; Gravity, Psychic, Energy Ball, Recover */
        {530, 0, 2, 0, 0, {667, 350, 442, 182}, 1, {{"FOCUS_BAND", -1, 1}}, 0, 0, 0}, /* Secco: Excadrill (Mold Breaker), Focus Band; High Horsepower, Rock Blast, Iron Head, Protect */
        {3, 1, 0, 0, 0, {188, 202, 73, 182}, 0, {{0}}, 0, 0, 0}, /* Cioccolata: Venusaur (mega) (Thick Fat); Sludge Bomb, Giga Drain, Leech Seed, Protect */
        {770, 0, 0, 0, 0, {328, 815, 247, 659}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0}, /* Secco: Palossand (Water Compaction), Leftovers; Sand Tomb, Scorching Sands, Shadow Ball, Shore Up */
    }, 0, {0}, 1 /* a double battle: Cioccolata's members even, Secco's odd, one of each on the field */, 0, NULL},
    {"oingoboingo", "Oingo & Boingo", "The predictions in my comic... are one hundred percent true!", 27 /* Jungle */, -1, 6, {
        {352, 0, 0, 0, 0, {252, 389, 409, 425}, 0, {{0}}, 0, 0, 0}, /* Oingo: Kecleon; Fake Out, Sucker Punch, Drain Punch, Shadow Sneak */
        {178, 0, 0, 0, 0, {248, 403, 257, 355}, 0, {{0}}, 0, 0, 0}, /* Boingo: Xatu; Future Sight, Air Slash, Heat Wave, Roost */
        {571, 0, 0, 0, 0, {399, 53, 411, 417}, 0, {{0}}, 0, 0, 0}, /* Oingo: Zoroark; Dark Pulse, Flamethrower, Focus Blast, Nasty Plot */
        {235, 0, 0, 0, 0, {248, 564, 575, 283}, 0, {{0}}, 0, 0, 0}, /* Boingo: Smeargle; Future Sight, Sticky Web, Parting Shot, Endeavor */
        {6101, 0, 0, 0, 0, {835, 85, 521, 153}, 0, {{0}}, 0, 0, 0}, /* Oingo: Hisuian Electrode; Chloroblast, Thunderbolt, Volt Switch, Explosion */
        {359, 0, 0, 0, 0, {389, 400, 583, 14}, 0, {{0}}, 0, 0, 0}, /* Boingo: Absol; Sucker Punch, Night Slash, Play Rough, Swords Dance */
    }, 0, {0}, 1 /* a double battle: Oingo's members even, Boingo's odd, one of each on the field (lorenzo 2026-11-30) */, 0, NULL},
    /* DIO Over Heaven (lorenzo 2026-11-30): wave 195 of a Bizarre run (the last rival's), never dealt in a biome; standalone, no Part set.
     * Starts single; Ultra Necrozma's faint turns it double (line2), then Yveltal and Xerneas, Giratina replaces the first of them to faint,
     * Arceus the second. Natures random unless given, default abilities, shinies tier 1. */
    {"dioheaven", "DIO Over Heaven", "Something wrong? Is something chasing you? You look so terrified...", -1, CC_JOJO_PASSIVE_OVER_HEAVEN, 6, {
        {483, 1, 0, 0, 0, {459, 430, 414, 86}, 1, {{"FORM_CHANGE_ITEM", 102, 1}}, 0, 0, 0},          /* Dialga (Origin), Adamant Crystal; Roar of Time, Flash Cannon, Earth Power, Thunder Wave */
        {800, 3, 0, 0, 0, {722, 713, 406, 414}, 0, {{0}}, 0, 3, 0},                                    /* Ultra Necrozma, 3 shields; Photon Geyser, Sunsteel Strike, Dragon Pulse, Earth Power */
        {717, 0, 0, 1, 0, {613, 399, 389, 257}, 1, {{"GRIP_CLAW", -1, 1}}, 14 + 1, 0, 0},              /* shiny Yveltal, Naive, Grip Claw; Oblivion Wing, Dark Pulse, Sucker Punch, Heat Wave */
        {716, 0, 0, 1, 0, {585, 85, 411, 473}, 1, {{"LEFTOVERS", -1, 1}}, 10 + 1, 0, 0},               /* shiny Xerneas, Timid, Leftovers; Moonblast, Thunderbolt, Focus Blast, Psyshock */
        {487, 1, 0, 0, 0, {467, 434, 396, 425}, 2, {{"FORM_CHANGE_ITEM", 104, 1}, {"MINI_BLACK_HOLE", -1, 1}}, 0, 2, 0},   /* Giratina (Origin), Griseous Core, Mini Black Hole, 2 shields; Shadow Force, Draco Meteor, Aura Sphere, Shadow Sneak */
        {493, 0, 0, 0, 0, {449, 245, 414, 247}, 1, {{"LUCKY_EGG", -1, 1}}, 0, 4, 0},                  /* Arceus (Normal), Lucky Egg, 4 shields; Judgment, Extreme Speed, Earth Power, Shadow Ball */
    }, 0, {0}, 0, 0, "This is... The World Over Heaven. I, DIO, can arrive at any reality I wish!"},
    {"blackmore", "Blackmore", "My ability's name is Catch the Rainbow. The raindrops I touch, I can stabilize in the air.", 9 /* Lake */, -1, 4, {
        {818, 0, 2, 0, 0, {745, 58, 403, 240}, 2, {{"SCOPE_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0},   /* Inteleon (Sniper), Scope Lens, Mystic Water; Snipe Shot, Ice Beam, Air Slash, Rain Dance */
        {903, 0, 2, 0, 0, {827, 370, 675, 14}, 2, {{"MULTI_LENS", -1, 1}, {"BERRY", 1, 1}}, 0, 0, 0},            /* Sneasler (Poison Touch), Multi Lens, Lum Berry; Dire Claw, Close Combat, Throat Chop, Swords Dance */
        {359, 2, 0, 0, 0, {421, 400, 370, 389}, 2, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"REVIVER_SEED", -1, 1}}, 0, 0, 0},   /* Absol (Mega Z) (Sharpness), Spell Tag, Reviver Seed; Shadow Claw, Night Slash, Close Combat, Sucker Punch */
        {658, 1, 0, 0, 0, {56, 399, 58, 482}, 2, {{"KINGS_ROCK", -1, 1}, {"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0},     /* Greninja (Mega) (Protean), King's Rock, Mystic Water; Hydro Pump, Dark Pulse, Ice Beam, Sludge Wave */
    }, 0, {0}, 0, 2 /* Rain for the whole fight (lorenzo 2026-12-01) */, NULL},
    /* Tarkus & Bruford (lorenzo 2026-12-01): a double battle in the Graveyard; Tarkus's members even, Bruford's odd, one of each on the field */
    {"tarkusbruford", "Tarkus & Bruford", "Lord Dio...$There is no greater honor than your giving us life and allowing us to fight this man!", 19 /* Graveyard */, -1, 4, {
        {68, 1, 0, 0, 0, {263, 444, 469, 418}, 3, {{"SHELL_BELL", -1, 2}, {"BERRY", 0, 1}, {"FLAME_ORB", -1, 1}}, 0, 0, 0},   /* Tarkus: G-Max Machamp (Guts), Shell Bell x2, Sitrus Berry, Flame Orb; Facade, Stone Edge, Wide Guard, Bullet Punch */
        {681, 0, 0, 0, 0, {588, 442, 425, 533}, 2, {{"ATTACK_TYPE_BOOSTER", 8, 2}, {"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0},   /* Bruford: Aegislash (Stance Change), Metal Coat x2, Spell Tag; King's Shield, Iron Head, Shadow Sneak, Sacred Sword */
        {889, 0, 0, 0, 0, {334, 776, 242, 484}, 2, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0},   /* Tarkus: Zamazenta (Dauntless Shield), Leftovers, Black Belt; Iron Defense, Body Press, Crunch, Heavy Slam */
        {888, 0, 0, 0, 0, {583, 533, 706, 14}, 3, {{"WIDE_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 17, 1}, {"BERRY", 1, 1}}, 0, 0, 0},   /* Bruford: Zacian (Intrepid Sword), Wide Lens, Fairy Feather, Lum Berry; Play Rough, Sacred Sword, Psychic Fangs, Swords Dance */
    }, 0, {0}, 1 /* a double battle: Tarkus's members even, Bruford's odd (lorenzo 2026-12-01) */, 0, NULL},
    /* Akira Otoishi (lorenzo 2026-12-02): the Metropolis, Diamond Is Unbreakable */
    {"akira", "Akira Otoishi", "See this? The city's energy! It's all mine!", 4 /* Metropolis */, -1, 5, {
        {849, 0, 0, 0, 0, {786, 586, 188, 521}, 3, {{"ATTACK_TYPE_BOOSTER", 12, 1}, {"ATTACK_TYPE_BOOSTER", 3, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0},   /* Toxtricity (Amped) (Punk Rock), Magnet, Poison Barb, Shell Bell; Overdrive, Boomburst, Sludge Bomb, Volt Switch */
        {405, 0, 2, 0, 0, {528, 263, 242, 423}, 2, {{"FLAME_ORB", -1, 1}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Luxray (Guts), Flame Orb, Sitrus Berry; Wild Charge, Facade, Crunch, Ice Fang */
        {479, 0, 0, 0, 0, {247, 435, 521, 261}, 2, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"ATTACK_TYPE_BOOSTER", 12, 1}}, 0, 0, 0},   /* Rotom (Levitate), Spell Tag, Magnet; Shadow Ball, Discharge, Volt Switch, Will-O-Wisp */
        {807, 0, 0, 0, 0, {721, 370, 282, 299}, 3, {{"ATTACK_TYPE_BOOSTER", 1, 1}, {"FOCUS_BAND", -1, 1}, {"BERRY", 3, 1}}, 0, 0, 0},   /* Zeraora (Volt Absorb), Black Belt, Focus Band, Liechi Berry; Plasma Fists, Close Combat, Knock Off, Blaze Kick */
        {26, 2, 0, 0, 0, {192, 411, 57, 521}, 1, {{"ATTACK_TYPE_BOOSTER", 12, 1}}, 0, 0, 0},   /* Raichu (Mega Y) (No Guard), Magnet; Zap Cannon, Focus Blast, Surf, Volt Switch */
    }, 0, {0}, 0, 0, NULL},
    /* Will A. Zeppeli (lorenzo 2026-12-02): the Grass, Phantom Blood */
    {"zeppeli", "Will A. Zeppeli", "The Ripple technique is the product of courage! A hymn to humanity is a hymn to courage!", 2 /* Grass */, -1, 5, {
        {308, 0, 0, 0, 0, {136, 428, 7, 418}, 3, {{"ATTACK_TYPE_BOOSTER", 1, 1}, {"WIDE_LENS", -1, 1}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Medicham (Pure Power), Black Belt, Wide Lens, Sitrus Berry; High Jump Kick, Zen Headbutt, Fire Punch, Bullet Punch */
        {1013, 0, 2, 0, 0, {902, 247, 503, 668}, 1, {{"BERRY", 1, 1}}, 0, 0, 0},   /* Sinistcha (Heatproof), Lum Berry; Matcha Gotcha, Shadow Ball, Scald, Strength Sap */
        {637, 0, 0, 0, 0, {552, 405, 202, 234}, 1, {{"ATTACK_TYPE_BOOSTER", 9, 1}}, 0, 0, 0},   /* Volcarona (Flame Body), Charcoal; Fiery Dance, Bug Buzz, Giga Drain, Morning Sun */
        {923, 0, 2, 0, 0, {9, 370, 183, 863}, 2, {{"ATTACK_TYPE_BOOSTER", 12, 1}, {"BERRY", 3, 1}}, 0, 0, 0},   /* Pawmot (Iron Fist), Magnet, Liechi Berry; Thunder Punch, Close Combat, Mach Punch, Revival Blessing */
        {448, 2, 0, 0, 0, {396, 430, 399, 410}, 2, {{"ATTACK_TYPE_BOOSTER", 1, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}}, 0, 0, 0},   /* Lucario (Mega Z) (Aura Guard), Black Belt, Metal Coat; Aura Sphere, Flash Cannon, Dark Pulse, Vacuum Wave */
    }, 0, {0}, 0, 0, NULL},
    /* lorenzo 2026-12-02, the seventh batch (spec /mnt/project-files/custom-rivals/batch7/spec.txt): a member's own passive is the trailing field */
    {"ringo", "Ringo Roadagain", "If we were to engage in a shootout, now... If, of course... You wouldn't be able to defeat me.", 5 /* Forest */, -1, 5, {
        {4080, 0, 0, 0, 0, {801, 94, 53, 57}, 1, {{"QUICK_CLAW", -1, 2}}, 0, 0, 0},   /* Galarian Slowbro (Quick Draw), Quick Claw x2; Shell Side Arm, Psychic, Flamethrower, Surf. TODO (lorenzo 2026-12-02, fix later): Shell Side Arm is marked partial ("(P)") in the pinned data; its physical-or-special choice (whichever predicts more damage) is probably what is missing */
        {949, 0, 0, 1, 0, {147, 414, 202, 282}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0},   /* Toedscruel (Mycelium Might), shiny tier 1, Leftovers; Spore, Earth Power, Giga Drain, Knock Off */
        {692, 0, 0, 1, 0, {352, 396, 399, 406}, 2, {{"MULTI_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0},   /* Clauncher (Mega Launcher), shiny tier 1, Multi-Lens, Mystic Water; Water Pulse, Aura Sphere, Dark Pulse, Dragon Pulse */
        {806, 0, 0, 0, 0, {720, 126, 247, 347}, 1, {{"ATTACK_TYPE_BOOSTER", 9, 2}}, 0, 0, 0},   /* Blacephalon (Beast Boost), Charcoal x2; Mind Blown, Fire Blast, Shadow Ball, Calm Mind */
        {251, 0, 0, 1, 0, {94, 202, 414, 396}, 3, {{"REVIVER_SEED", -1, 1}, {"ATTACK_TYPE_BOOSTER", 13, 2}, {"BERRY", 5, 1}}, 0, 1, 227},   /* Celebi (Natural Cure), shiny tier 1, ace, 1 shield, passive Psychic Surge, Reviver Seed, Twisted Spoon x2, Petaya Berry; Psychic, Giga Drain, Earth Power, Aura Sphere */
    }, 0, {0}, 0, 0, NULL},
    {"johngalli", "Johngalli A.", "Target identified. Full body confirmed! Locked on the head!", 17 /* Power Plant */, -1, 4, {
        {707, 0, 0, 0, 0, {86, 115, 191, 605}, 1, {{"BERRY", 1, 1}}, 0, 0, 0},   /* Klefki (Prankster), Lum Berry; Thunder Wave, Reflect, Spikes, Dazzling Gleam */
        {169, 0, 2, 0, 0, {366, 440, 413, 369}, 2, {{"SCOPE_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 3, 1}}, 0, 0, 0},   /* Crobat (Infiltrator), Scope Lens, Poison Barb; Tailwind, Cross Poison, Brave Bird, U-turn */
        {230, 0, 1, 0, 0, {116, 434, 57, 58}, 2, {{"SCOPE_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 15, 1}}, 0, 0, 0},   /* Kingdra (Sniper), Scope Lens, Dragon Fang; Focus Energy, Draco Meteor, Surf, Ice Beam */
        {818, 1, 0, 0, 0, {745, 403, 58, 399}, 2, {{"SCOPE_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 2, 105},   /* Inteleon (gigantamax) (Sniper), ace, 2 shields, passive Super Luck, Scope Lens (x2 asked, upstream holds 1), Mystic Water; Snipe Shot, Air Slash, Ice Beam, Dark Pulse */
    }, 0, {0}, 0, 0, NULL},
    {"lisalisa", "Lisa Lisa", "Hey, big guy, I don't like your face. I'm gonna have to hurt you.", 20 /* Dojo */, -1, 5, {
        {573, 0, 2, 0, 0, {541, 331, 813, 369}, 2, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"KINGS_ROCK", -1, 1}}, 0, 0, 0},   /* Cinccino (Skill Link), Silk Scarf, King's Rock; Tail Slap, Bullet Seed, Triple Axel, U-turn */
        {620, 0, 1, 0, 0, {136, 369, 252, 530}, 1, {{"BERRY", 0, 1}}, 0, 0, 0},   /* Mienshao (Regenerator), Sitrus Berry; High Jump Kick, U-turn, Fake Out, Dual Chop */
        {637, 0, 0, 0, 0, {483, 552, 405, 234}, 2, {{"ATTACK_TYPE_BOOSTER", 9, 2}, {"BERRY", 1, 1}}, 0, 0, 0},   /* Volcarona (Flame Body), Charcoal x2, Lum Berry; Quiver Dance, Fiery Dance, Bug Buzz, Morning Sun (lorenzo 2026-12-02) */
        {350, 0, 0, 0, 0, {503, 58, 105, 243}, 1, {{"FLAME_ORB", -1, 1}}, 0, 0, 0},   /* Milotic (Marvel Scale), Flame Orb; Scald, Ice Beam, Recover, Mirror Coat */
        {2658, 0, 0, 1, 0, {594, 399, 58, 326}, 3, {{"ATTACK_TYPE_BOOSTER", 14, 1}, {"ATTACK_TYPE_BOOSTER", 10, 1}, {"FOCUS_BAND", -1, 1}}, 0, 2, 0},   /* Greninja (Battle Bond), shiny tier 1, ace, 2 shields, Never-Melt Ice, Mystic Water, Focus Band; Water Shuriken, Dark Pulse, Ice Beam, Extrasensory */
    }, 0, {0}, 0, 0, NULL},
    {"petshop", "Pet Shop", "...", 29 /* Temple */, -1, 3, {
        {398, 1, 0, 0, 0, {413, 370, 38, 369}, 1, {{"ATTACK_TYPE_BOOSTER", 2, 2}}, 0, 0, 0},   /* Staraptor (mega) (Contrary), Sharp Beak x2; Brave Bird, Close Combat, Double-Edge, U-turn */
        {823, 1, 0, 0, 0, {413, 442, 776, 355}, 1, {{"ATTACK_TYPE_BOOSTER", 8, 2}}, 0, 0, 0},   /* Corviknight (gigantamax) (Mirror Armor), Metal Coat x2; Brave Bird, Iron Head, Body Press, Roost */
        {144, 0, 0, 1, 1, {59, 573, 542, 355}, 2, {{"ATTACK_TYPE_BOOSTER", 14, 2}, {"LEFTOVERS", -1, 1}}, 0, 1, 117},   /* Articuno (Pressure), shiny tier 2, ace (sent last), 1 shield, passive Snow Warning, Never-Melt Ice x2, Leftovers; Blizzard, Freeze-Dry, Hurricane, Roost */
    }, 0, {0}, 0, 0, NULL},
    /* the eighth batch (lorenzo 2026-12-06): Tamaki Damo, Dragona, Joshu, Norisuke, Mariah, Kenzou, Steven & Lucy (a double), Sports Maxx, Old Joseph */
    {"tamakidamo", "Tamaki Damo", "Do not underestimate me.", 1 /* Plains */, -1, 3 /* Malamar removed (lorenzo 2026-12-13), no replacement */, {
        {563, 0, 0, 1, 2, {247, 776, 334, 261}, 2, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0},   /* Cofagrigus (Mummy), shiny tier 3, Leftovers, Spell Tag; Shadow Ball, Body Press, Iron Defense, Will-O-Wisp */
        {73, 0, 1, 1, 0, {503, 482, 58, 151}, 2, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Tentacruel (Liquid Ooze), shiny tier 1, Mystic Water, Sitrus Berry; Scald, Sludge Wave, Ice Beam, Acid Armor */
        {2089, 0, 0, 0, 0, {398, 282, 409, 425}, 1, {{"BERRY", 1, 1}}, 0, 0, 0},   /* Alola Muk (Poison Touch), Lum Berry; Poison Jab, Knock Off, Drain Punch, Shadow Sneak */
    }, 0, {0}, 0, 0, NULL},
    {"dragona", "Dragona Joestar", "We came to this island to make money.", 40 /* Island */, -1, 5, {
        {870, 0, 2, 0, 0, {748, 370, 442, 660}, 3, {{"ATTACK_TYPE_BOOSTER", 1, 1}, {"WHITE_HERB", -1, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0},   /* Falinks (Defiant), Black Belt, White Herb, Leftovers; No Retreat, Close Combat, Iron Head, First Impression */
        {428, 1, 0, 0, 0, {252, 370, 8, 369}, 2, {{"ATTACK_TYPE_BOOSTER", 1, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0},   /* Lopunny (mega) (Scrappy), Black Belt, Shell Bell; Fake Out, Close Combat, Ice Punch, U-turn */
        {419, 0, 2, 0, 0, {834, 453, 861, 242}, 1, {{"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0},   /* Floatzel (Water Veil), Mystic Water; Wave Crash, Aqua Jet, Ice Spinner, Crunch */
        {741, 3, 0, 0, 0, {686, 542, 483, 355}, 3, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"LEFTOVERS", -1, 1}, {"BERRY", 1, 1}}, 0, 0, 0},   /* Oricorio (sensu) (Dancer), Spell Tag, Leftovers, Lum Berry; Revelation Dance, Hurricane, Quiver Dance, Roost */
        {254, 1, 0, 0, 0, {437, 406, 411, 202}, 3, {{"ATTACK_TYPE_BOOSTER", 11, 1}, {"ATTACK_TYPE_BOOSTER", 15, 1}, {"WIDE_LENS", -1, 1}}, 0, 0, 0},   /* Sceptile (mega) (Lightning Rod), Miracle Seed, Dragon Fang, Wide Lens; Leaf Storm, Dragon Pulse, Focus Blast, Giga Drain */
    }, 0, {0}, 0, 0, NULL},
    {"joshu", "Joshu Higashikata", "Yasuho is my woman. She even let me kiss heeer...", 26 /* Construction Site */, -1, 4, {
        {601, 0, 2, 0, 0, {508, 544, 528, 164}, 2, {{"ATTACK_TYPE_BOOSTER", 8, 1}, {"WIDE_LENS", -1, 1}}, 0, 0, 0},   /* Klinklang (Clear Body), Metal Coat, Wide Lens; Shift Gear, Gear Grind, Wild Charge, Substitute */
        {34, 0, 2, 0, 0, {414, 482, 58, 85}, 3, {{"ATTACK_TYPE_BOOSTER", 3, 1}, {"ATTACK_TYPE_BOOSTER", 4, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0},   /* Nidoking (Sheer Force), Poison Barb, Soft Sand, Shell Bell; Earth Power, Sludge Wave, Ice Beam, Thunderbolt */
        {860, 0, 0, 0, 0, {252, 793, 583, 86}, 3, {{"GRIP_CLAW", -1, 1}, {"BERRY", 1, 1}, {"EVIOLITE", -1, 1}}, 0, 0, 0},   /* Morgrem (Prankster), Grip Claw, Lum Berry, Eviolite; Fake Out, False Surrender, Play Rough, Thunder Wave */
        {809, 1, 0, 0, 0, {742, 9, 8, 89}, 1, {{"ATTACK_TYPE_BOOSTER", 8, 1}}, 0, 0, 0},   /* Melmetal (gigantamax) (Iron Fist), Metal Coat; Double Iron Bash, Thunder Punch, Ice Punch, Earthquake */
    }, 0, {0}, 0, 0, NULL},
    {"norisuke", "Norisuke Higashikata", "My ability is a long-distance Stand. But I'm not saying anything more... this is private too.", 16 /* Meadow */, -1, 4, {
        {763, 0, 1, 0, 0, {688, 136, 813, 583}, 2, {{"FOCUS_BAND", -1, 1}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Tsareena (Queenly Majesty), Focus Band, Sitrus Berry; Trop Kick, High Jump Kick, Triple Axel, Play Rough */
        {869, 0, 2, 0, 0, {605, 595, 151, 105}, 2, {{"ATTACK_TYPE_BOOSTER", 17, 1}, {"BERRY", 1, 1}}, 0, 0, 0},   /* Alcremie (vanilla-cream) (Aroma Veil), Fairy Feather, Lum Berry; Dazzling Gleam, Mystical Fire, Acid Armor, Recover */
        {842, 1, 0, 0, 0, {787, 406, 776, 105}, 3, {{"ATTACK_TYPE_BOOSTER", 11, 1}, {"LEFTOVERS", -1, 1}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Appletun (gigantamax) (Thick Fat), Miracle Seed, Leftovers, Sitrus Berry; Apple Acid, Dragon Pulse, Body Press, Recover */
        {718, 2, 0, 0, 0, {614, 200, 245, 489}, 2, {{"ATTACK_TYPE_BOOSTER", 15, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0},   /* Zygarde (50-pc) (Power Construct), Dragon Fang, Leftovers; Thousand Arrows, Outrage, Extreme Speed, Coil */
    }, 0, {0}, 0, 0, NULL},
    {"mariah", "Mariah", "Nowhere to run? Me? You don't get it, do you? You didn't realize I led you here!", 21 /* Factory */, -1, 4, {
        {476, 0, 1, 0, 0, {446, 334, 776, 435}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0},   /* Probopass (Magnet Pull), Leftovers; Stealth Rock, Iron Defense, Body Press, Discharge */
        {462, 0, 1, 0, 0, {85, 430, 393, 521}, 2, {{"ATTACK_TYPE_BOOSTER", 12, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0},   /* Magnezone (Sturdy), Magnet, Shell Bell; Thunderbolt, Flash Cannon, Magnet Rise, Volt Switch */
        {510, 0, 2, 1, 0, {252, 86, 282, 492}, 1, {{"WIDE_LENS", -1, 1}}, 0, 0, 0},   /* Liepard (Prankster), shiny tier 1, Wide Lens; Fake Out, Thunder Wave, Knock Off, Foul Play */
        {758, 0, 0, 1, 0, {53, 482, 92, 417}, 2, {{"ATTACK_TYPE_BOOSTER", 9, 1}, {"ATTACK_TYPE_BOOSTER", 3, 1}}, 0, 0, 0},   /* Salazzle (Corrosion), shiny tier 1, Charcoal, Poison Barb; Flamethrower, Sludge Wave, Toxic, Nasty Plot */
    }, 0, {0}, 0, 0, NULL},
    {"kenzou", "Kenzou", "You there! Do you want to drown too?", 10 /* Seabed */, -1, 4, {
        {106, 0, 2, 0, 0, {136, 299, 444, 282}, 3, {{"BERRY", 3, 1}, {"WIDE_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0},   /* Hitmonlee (Unburden), Liechi Berry, Wide Lens, Black Belt; High Jump Kick, Blaze Kick, Stone Edge, Knock Off */
        {302, 0, 2, 0, 0, {261, 105, 492, 269}, 2, {{"LEFTOVERS", -1, 1}, {"GRIP_CLAW", -1, 1}}, 0, 0, 0},   /* Sableye (Prankster), Leftovers, Grip Claw; Will-O-Wisp, Recover, Foul Play, Taunt */
        {780, 1, 0, 0, 0, {304, 406, 53, 347}, 2, {{"BERRY", 0, 1}, {"FOCUS_BAND", -1, 1}}, 0, 0, 0},   /* Drampa (mega) (Berserk), Sitrus Berry, Focus Band; Hyper Voice, Dragon Pulse, Flamethrower, Calm Mind */
        {384, 0, 0, 0, 0, {620, 349, 245, 89}, 2, {{"ATTACK_TYPE_BOOSTER", 15, 1}, {"BERRY", 1, 1}}, 0, 0, 0},   /* Rayquaza (Air Lock), Dragon Fang, Lum Berry; Dragon Ascent, Dragon Dance, Extreme Speed, Earthquake, ace */
    }, 0, {0}, 0, 0, NULL},
    {"stevenlucy", "Steven & Lucy Steel", "Lucy, as long as you’re here beside me… I’m content with leading an ordinary life.", 12 /* Badlands */, -1, 4, {
        {385, 0, 0, 1, 0, {442, 428, 266, 273}, 1, {{"KINGS_ROCK", -1, 1}}, 0, 0, 0},   /* Lucy: Jirachi (Serene Grace), shiny tier 1, King's Rock only (lorenzo 2026-12-13: no Multi Lens); Iron Head, Zen Headbutt, Follow Me, Wish */
        {115, 1, 0, 1, 0, {252, 612, 38, 389}, 2, {{"ATTACK_TYPE_BOOSTER", 0, 1}, {"SHELL_BELL", -1, 1}}, 0, 0, 0},   /* Steven: Kangaskhan (mega) (Parental Bond), shiny tier 1, Silk Scarf, Shell Bell; Fake Out, Power-Up Punch, Double-Edge, Sucker Punch (his file: "Shiny", tier 1 by his rule) */
        {407, 0, 0, 0, 0, {79, 188, 202, 605}, 2, {{"ATTACK_TYPE_BOOSTER", 11, 1}, {"ATTACK_TYPE_BOOSTER", 3, 1}}, 0, 0, 0},   /* Lucy: Roserade (Natural Cure), Miracle Seed, Poison Barb; Sleep Powder, Sludge Bomb, Giga Drain, Dazzling Gleam */
        {379, 0, 0, 0, 0, {334, 776, 484, 86}, 3, {{"LEFTOVERS", -1, 1}, {"BASE_STAT_BOOSTER", 2, 3}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Steven: Registeel (Clear Body), Leftovers, Iron (x3), Sitrus Berry; Iron Defense, Body Press, Heavy Slam, Thunder Wave */
    }, 0, {0}, 1 /* a double battle: Lucy's members even, Steven's odd */, 0, NULL},
    {"sportsmaxx", "Sports Maxx", "Listen... I'm gonna go ahead and suck your brains out, right now...", 7 /* Swamp */, -1, 4, {
        {972, 0, 2, 0, 0, {854, 776, 583, 659}, 2, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0},   /* Houndstone (Fluffy), Spell Tag, Leftovers; Last Respects, Body Press, Play Rough, Shore Up */
        {354, 1, 0, 0, 0, {421, 282, 261, 174}, 2, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"WIDE_LENS", -1, 1}}, 0, 0, 0},   /* Banette (mega) (Prankster), Banettite, Spell Tag, Wide Lens; Shadow Claw, Knock Off, Will-O-Wisp, Curse */
        {553, 0, 1, 0, 0, {89, 207, 370, 157}, 3, {{"ATTACK_TYPE_BOOSTER", 4, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}, {"BERRY", 3, 1}}, 0, 0, 0},   /* Krookodile (Moxie), Soft Sand, Black Glasses, Liechi Berry; Earthquake, Swagger, Close Combat, Rock Slide */
        {94, 1, 0, 0, 0, {247, 188, 195, 417}, 3, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"ATTACK_TYPE_BOOSTER", 3, 1}, {"BERRY", 2, 1}}, 0, 0, 0},   /* Gengar (mega) (Shadow Tag), Gengarite, Spell Tag, Poison Barb, Enigma Berry; Shadow Ball, Sludge Bomb, Perish Song, Nasty Plot */
    }, 0, {0}, 0, 0, NULL},
    {"oldjoseph", "Old Joseph Joestar", "This is the third time I've been in a plane crash! Am I cursed?", 27 /* Jungle */, -1, 4, {
        {901, 0, 0, 0, 0, {263, 838, 409, 7}, 3, {{"FLAME_ORB", -1, 1}, {"ATTACK_TYPE_BOOSTER", 0, 1}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Ursaluna (Guts), Flame Orb, Silk Scarf, Sitrus Berry; Facade, Headlong Rush, Drain Punch, Fire Punch */
        {114, 0, 2, 1, 1, {438, 282, 73, 78}, 2, {{"LEFTOVERS", -1, 1}, {"GRIP_CLAW", -1, 1}}, 0, 0, 0},   /* Tangela (Regenerator), shiny tier 2, Leftovers, Grip Claw; Power Whip, Knock Off, Leech Seed, Stun Spore */
        {479, 2, 0, 0, 0, {56, 521, 261, 220}, 1, {{"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0},   /* Rotom (wash) (Levitate), Mystic Water; Hydro Pump, Volt Switch, Will-O-Wisp, Pain Split */
        {65, 1, 0, 0, 0, {94, 248, 411, 227}, 3, {{"ATTACK_TYPE_BOOSTER", 13, 1}, {"WIDE_LENS", -1, 1}, {"REVIVER_SEED", -1, 1}}, 0, 0, 0},   /* Alakazam (mega) (Trace), Twisted Spoon, Wide Lens, Reviver Seed; Psychic, Future Sight, Focus Blast, Encore */
    }, 0, {0}, 0, 0, NULL},
    {"yasuho", "Yasuho Hirose", "There were 4... I'm sure of it, his balls...", 28 /* Fairy Cave */, -1, 5, {
        {36, 0, 1, 0, 0, {585, 53, 347, 236}, 2, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 17, 1}}, 0, 0, 0},   /* Clefable (Magic Guard), Leftovers, Fairy Feather; Moonblast, Flamethrower, Calm Mind, Moonlight */
        {479, 0, 0, 1, 0, {85, 247, 261, 521}, 2, {{"ATTACK_TYPE_BOOSTER", 12, 1}, {"BERRY", 1, 1}}, 0, 0, 0},   /* Rotom (Levitate), shiny tier 1, Magnet, Lum Berry; Thunderbolt, Shadow Ball, Will-O-Wisp, Volt Switch */
        {407, 0, 0, 0, 0, {202, 188, 605, 79}, 1, {{"WIDE_LENS", -1, 1}}, 0, 0, 0},   /* Roserade (Natural Cure), Wide Lens; Giga Drain, Sludge Bomb, Dazzling Gleam, Sleep Powder */
        {858, 1, 0, 0, 0, {797, 605, 595, 347}, 1, {{"SHELL_BELL", -1, 1}}, 0, 0, 0},   /* Hatterene (gigantamax) (Magic Bounce), Shell Bell (the form is set directly: no Max Mushroom); Expanding Force, Dazzling Gleam, Mystical Fire, Calm Mind */
        {786, 0, 0, 0, 0, {94, 585, 247, 347}, 1, {{"ATTACK_TYPE_BOOSTER", 13, 1}}, 0, 0, 0},   /* Tapu Lele (Psychic Surge), Twisted Spoon; Psychic, Moonblast, Shadow Ball, Calm Mind */
    }, 0, {0}, 0, 0, NULL},
    {"mariozucchero", "Mario Zucchero", "I'm the one doin' the talking here! I'm the one in control!", 6 /* Sea */, -1, 4, {
        {211, 0, 2, 0, 0, {710, 398, 565, 390}, 1, {{"ATTACK_TYPE_BOOSTER", 10, 1}}, 0, 0, 0},   /* Qwilfish (Intimidate), Mystic Water; Liquidation, Poison Jab, Fell Stinger, Toxic Spikes */
        {426, 0, 1, 0, 0, {247, 403, 261, 668}, 2, {{"BERRY", 0, 1}, {"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0},   /* Drifblim (Unburden), Sitrus Berry, Spell Tag; Shadow Ball, Air Slash, Will-O-Wisp, Strength Sap */
        {589, 0, 2, 0, 0, {224, 442, 529, 14}, 2, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 8, 1}}, 0, 0, 0},   /* Escavalier (Overcoat), Leftovers, Metal Coat; Megahorn, Iron Head, Drill Run, Swords Dance */
        {352, 0, 2, 0, 0, {252, 425, 389, 409}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0},   /* Kecleon (Protean), Leftovers; Fake Out, Shadow Sneak, Sucker Punch, Drain Punch */
    }, 0, {0}, 0, 0, NULL},
    {"pocoloco", "Poco Loco", "I'm a one-in-five-billion lucky guy! UH! OHHH!", 3 /* Tall Grass */, -1, 4, {
        {272, 0, 0, 0, 0, {57, 202, 58, 298}, 4, {{"ATTACK_TYPE_BOOSTER", 10, 1}, {"SCOPE_LENS", -1, 1}, {"QUICK_CLAW", -1, 1}, {"BERRY", 1, 1}}, 0, 0, 0},   /* Ludicolo (Swift Swim), Mystic Water, Scope Lens, Quick Claw, Lum Berry; Surf, Giga Drain, Ice Beam, Teeter Dance */
        {556, 0, 2, 0, 0, {367, 202, 596, 389}, 4, {{"LEFTOVERS", -1, 1}, {"FOCUS_BAND", -1, 1}, {"BERRY", 9, 1}, {"ATTACK_TYPE_BOOSTER", 11, 1}}, 0, 0, 0},   /* Maractus (Storm Drain), Leftovers, Focus Band, Starf Berry, Miracle Seed; Acupressure, Giga Drain, Spiky Shield, Sucker Punch */
        {911, 0, 2, 0, 0, {871, 247, 414, 303}, 4, {{"SHELL_BELL", -1, 1}, {"ATTACK_TYPE_BOOSTER", 9, 1}, {"FOCUS_BAND", -1, 1}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Skeledirge (Unaware), Shell Bell, Charcoal, Focus Band, Sitrus Berry; Torch Song, Shadow Ball, Earth Power, Slack Off */
        {741, 1, 0, 0, 0, {686, 403, 483, 552}, 5, {{"ATTACK_TYPE_BOOSTER", 12, 1}, {"FOCUS_BAND", -1, 1}, {"QUICK_CLAW", -1, 1}, {"SCOPE_LENS", -1, 1}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Oricorio (pom-pom) (Dancer), Magnet, Focus Band, Quick Claw, Scope Lens, Sitrus Berry; Revelation Dance, Air Slash, Quiver Dance, Fiery Dance */
    }, 0, {0}, 0, 0, NULL},
    {"hotpants", "Hot Pants", "Let's skip the chit-chat and get straight to the point. I will now hang you from this tree", 31 /* Snowy Forest */, -1, 4, {
        {683, 0, 2, 0, 0, {585, 94, 577, 312}, 2, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 17, 1}}, 0, 0, 0},   /* Aromatisse (Aroma Veil), Leftovers, Fairy Feather; Moonblast, Psychic, Draining Kiss, Aromatherapy */
        {78, 0, 1, 0, 0, {394, 667, 583, 14}, 2, {{"ATTACK_TYPE_BOOSTER", 9, 1}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Rapidash (Flash Fire), Charcoal, Sitrus Berry; Flare Blitz, High Horsepower, Play Rough, Swords Dance */
        {282, 1, 0, 0, 0, {304, 94, 595, 347}, 3, {{"SOUL_DEW", -1, 1}, {"SHELL_BELL", -1, 1}, {"ATTACK_TYPE_BOOSTER", 17, 1}}, 0, 0, 0},   /* Gardevoir (mega) (Pixilate), Soul Dew, Shell Bell, Fairy Feather; Hyper Voice, Psychic, Mystical Fire, Calm Mind */
        {869, 9, 0, 0, 0, {605, 595, 105, 151}, 1, {{"LEFTOVERS", -1, 1}}, 0, 0, 0},   /* Alcremie (gigantamax) (Misty Surge: the G-Max form's only ability; lorenzo asked Ruby Cream + Sweet Veil, then chose this on the card 2026-12-08), Leftovers (no Max Mushroom: the form is set directly); Dazzling Gleam, Mystical Fire, Recover, Acid Armor */
    }, 0, {0}, 0, 0, NULL},
    {"fugo", "Pannacotta Fugo", "Is this your idea of a joke, you little punk?!", 6 /* Sea */, -1, 4, {
        {979, 0, 2, 1, 0, {889, 409, 441, 339}, 2, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 7, 1}}, 0, 0, 0},   /* Annihilape (Defiant), shiny tier 1, Leftovers, Spell Tag; Rage Fist, Drain Punch, Gunk Shot, Bulk Up */
        {65, 1, 0, 0, 0, {94, 411, 247, 347}, 1, {{"ATTACK_TYPE_BOOSTER", 13, 1}}, 0, 0, 0},   /* Alakazam (mega) (Trace), Twisted Spoon; Psychic, Focus Blast, Shadow Ball, Calm Mind */
        {110, 0, 0, 0, 0, {188, 53, 261, 220}, 1, {{"ATTACK_TYPE_BOOSTER", 3, 1}}, 0, 0, 0},   /* Weezing (Kanto) (Levitate), Poison Barb; Sludge Bomb, Flamethrower, Will-O-Wisp, Pain Split */
        {454, 0, 2, 0, 0, {398, 370, 389, 14}, 1, {{"SHELL_BELL", -1, 1}}, 0, 0, 0},   /* Toxicroak (Poison Touch), Shell Bell; Poison Jab, Close Combat, Sucker Punch, Swords Dance */
    }, 0, {0}, 0, 0, NULL},
    {"santana", "Santana", "Cease this foolishness, primitive...", 13 /* Cave */, -1, 4, {
        {229, 1, 0, 0, 0, {399, 53, 188, 417}, 2, {{"ATTACK_TYPE_BOOSTER", 9, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0},   /* Houndoom (mega) (Solar Power), Charcoal, Black Glasses; Dark Pulse, Flamethrower, Sludge Bomb, Nasty Plot */
        {472, 0, 2, 0, 0, {89, 263, 282, 14}, 2, {{"TOXIC_ORB", -1, 1}, {"LEFTOVERS", -1, 1}}, 0, 0, 0},   /* Gliscor (Poison Heal), Toxic Orb, Leftovers; Earthquake, Facade, Knock Off, Swords Dance */
        {377, 0, 0, 0, 0, {444, 776, 89, 334}, 1, {{"ATTACK_TYPE_BOOSTER", 5, 1}}, 0, 0, 0},   /* Regirock (Clear Body), Hard Stone; Stone Edge, Body Press, Earthquake, Iron Defense */
        {477, 0, 0, 0, 0, {809, 425, 8, 220}, 1, {{"BERRY", 0, 1}}, 0, 0, 0},   /* Dusknoir (Pressure), Sitrus Berry; Poltergeist, Shadow Sneak, Ice Punch, Pain Split */
    }, 0, {0}, 0, 0, NULL},
    {"westwood", "Viviano Westwood", "You scummy prisoner!", 18 /* Volcano */, -1, 4, {
        {727, 0, 2, 0, 0, {663, 394, 370, 339}, 4, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 9, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}, {"BERRY", 0, 1}}, 0, 0, 0},   /* Incineroar (Intimidate), Leftovers, Charcoal, Black Glasses, Sitrus Berry; Darkest Lariat, Flare Blitz, Close Combat, Bulk Up */
        {853, 0, 2, 0, 0, {753, 612, 409, 710}, 2, {{"LEFTOVERS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0},   /* Grapploct (Technician), Leftovers, Black Belt; Octolock, Power-Up Punch, Drain Punch, Liquidation */
        {68, 0, 1, 0, 0, {223, 444, 282, 418}, 2, {{"SCOPE_LENS", -1, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}}, 0, 0, 0},   /* Machamp (No Guard), Scope Lens, Black Belt; Dynamic Punch, Stone Edge, Knock Off, Bullet Punch */
        {774, 7, 0, 0, 0, {504, 444, 89, 153}, 1, {{"BERRY", 1, 1}}, 0, 0, 0},   /* Minior (Red Core) (Shields Down), Lum Berry; Shell Smash, Stone Edge, Earthquake, Explosion */
    }, 0, {0}, 0, 0, NULL},
    {"straizo", "Straizo", "I, Straizo will show you no mercy!", 22 /* Ruins */, -1, 3, {
        {42, 0, 0, 0, 0, {413, 305, 141, 878}, 4, {{"EVIOLITE", -1, 1}, {"LEFTOVERS", -1, 1}, {"SHELL_BELL", -1, 1}, {"BERRY", 0, 2}}, 0, 0, 0},   /* Golbat (Inner Focus), Eviolite, Leftovers, Shell Bell, Sitrus Berry x2; Brave Bird, Poison Fang, Leech Life, Collision Course */
        {308, 0, 0, 0, 0, {823, 722, 418, 389}, 1, {{"ATTACK_TYPE_BOOSTER", 1, 2}}, 0, 0, 0},   /* Medicham (Pure Power), Black Belt x2; Thunderous Kick, Photon Geyser, Bullet Punch, Sucker Punch */
        {472, 0, 2, 0, 0, {615, 910, 731, 596}, 2, {{"TOXIC_ORB", -1, 1}, {"LEFTOVERS", -1, 2}}, 0, 0, 0},   /* Gliscor (Poison Heal), Toxic Orb, Leftovers x2; Thousand Waves, Mighty Cleave, Floaty Fall, Spiky Shield */
    }, 0, {0}, 0, 0, NULL},
    {"keinijimura", "Kei Nijimura", "The Higashikata Family... that family has secrets...", 11 /* Mountain */, -1, 4, {
        {967, 0, 2, 0, 0, {880, 229, 282, 434}, 3, {{"BERRY", 0, 1}, {"BATON", -1, 1}, {"ATTACK_TYPE_BOOSTER", 15, 1}}, 0, 0, 0},   /* Cyclizar (Regenerator), Sitrus Berry, Baton, Dragon Fang; Shed Tail, Rapid Spin, Knock Off, Draco Meteor */
        {461, 0, 0, 0, 0, {813, 282, 420, 14}, 2, {{"ATTACK_TYPE_BOOSTER", 14, 2}, {"FOCUS_BAND", -1, 1}}, 0, 0, 0},   /* Weavile (Pressure), Never-Melt Ice x2, Focus Band; Triple Axel, Knock Off, Ice Shard, Swords Dance */
        {478, 0, 2, 0, 0, {191, 58, 247, 194}, 4, {{"ATTACK_TYPE_BOOSTER", 7, 1}, {"ATTACK_TYPE_BOOSTER", 14, 1}, {"BERRY", 0, 1}, {"BERRY", 1, 1}}, 0, 0, 0},   /* Froslass (Cursed Body), Spell Tag, Never-Melt Ice, Sitrus Berry, Lum Berry; Spikes, Ice Beam, Shadow Ball, Destiny Bond */
        {876, 1, 2, 0, 0, {797, 304, 595, 361}, 2, {{"ATTACK_TYPE_BOOSTER", 13, 1}, {"ATTACK_TYPE_BOOSTER", 0, 1}}, 0, 0, 0},   /* Indeedee (Female) (Psychic Surge), Twisted Spoon, Silk Scarf; Expanding Force, Hyper Voice, Mystical Fire, Healing Wish */
    }, 0, {0}, 0, 0, NULL},
    {"pacolaburantes", "Paco Laburantes", "The Hustle! Time to do your stuff!", 18 /* Volcano */, -1, 4, {
        {560, 0, 2, 0, 0, {409, 282, 349, 813}, 3, {{"LEFTOVERS", -1, 1}, {"BERRY", 0, 1}, {"BERRY", 1, 1}}, 0, 0, 0},   /* Scrafty (Intimidate), Leftovers, Sitrus Berry, Lum Berry; Drain Punch, Knock Off, Dragon Dance, Triple Axel */
        {67, 0, 1, 0, 0, {223, 282, 418, 339}, 3, {{"EVIOLITE", -1, 1}, {"ATTACK_TYPE_BOOSTER", 1, 1}, {"BERRY", 1, 1}}, 0, 0, 0},   /* Machoke (No Guard), Eviolite, Black Belt, Lum Berry; Dynamic Punch, Knock Off, Bullet Punch, Bulk Up */
        {828, 0, 2, 0, 0, {417, 399, 575, 807}, 3, {{"GRIP_CLAW", -1, 1}, {"GOLDEN_PUNCH", -1, 1}, {"ATTACK_TYPE_BOOSTER", 16, 1}}, 0, 0, 0},   /* Thievul (Stakeout), Grip Claw, Golden Punch, Black Glasses; Nasty Plot, Dark Pulse, Parting Shot, Burning Jealousy */
        {794, 0, 0, 0, 0, {409, 141, 8, 339}, 1, {{"SHELL_BELL", -1, 2}}, 0, 0, 0},   /* Buzzwole (Beast Boost), Shell Bell x2; Drain Punch, Leech Life, Ice Punch, Bulk Up */
    }, 0, {0}, 0, 0, NULL},
};

const unsigned cc_jojo_count = sizeof cc_jojo_chars / sizeof *cc_jojo_chars;
