/*
 * gc_achv: the custom achievements (no upstream equivalent; custom content, tested by spec tests, never called upstream parity).
 *
 * A list of achievements with a reward each, from one Egg Voucher up to a legendary egg or an egg with a guaranteed tier-3 shiny. Their ids are
 * 0..GC_ACHV_COUNT-1, kept in `achievement_flags` of the system data at gc_achv_slot(id) (upstream's own achievements use 192 and up). What they count is in
 * `gc_system.achv`; the app reports events (gc_achv_jojo_won...), then asks gc_achv_evaluate for the achievements that are now met: each is
 * unlocked once and its reward goes to the profile in the same call. A reward that cannot be given yet (the egg list is full) leaves its
 * achievement locked, and a later evaluate gives it.
 */
#ifndef GC_ACHV_H
#define GC_ACHV_H

#include <stdbool.h>
#include <stdint.h>

#include "gc/system.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { GC_ACHV_GROUP_JOJO = 0, GC_ACHV_GROUP_RUNS, GC_ACHV_GROUP_COLLECTION, GC_ACHV_GROUP_EGGS, GC_ACHV_GROUP_TRAINERS, GC_ACHV_GROUP_FOOTBALL, GC_ACHV_GROUP_COUNT } gc_achv_group;

typedef enum {
    GC_AREW_VOUCHER,      /* arg = VoucherType, n = how many */
    GC_AREW_EGG,          /* arg = EggTier (0..3) */
    GC_AREW_SHINY_EGG,    /* an egg with a guaranteed tier-3 shiny (arg = EggTier of the egg) */
} gc_achv_reward_kind;

typedef struct {
    const char *name;
    const char *desc;
    uint8_t group;        /* gc_achv_group */
    uint8_t reward;       /* gc_achv_reward_kind */
    uint8_t arg, n;
} gc_achv_def;

#define GC_ACHV_COUNT 247   /* 0..99 as first made, the 17 "Defeat X" of the second batch, Twenty Faces, the 34 "Flawless X", D'Arby's two, then the third
                              * batch's "Defeat X" and "Flawless X" in pairs, Jobin's two, the fourth batch's pairs, the JoJolion set, the fifth batch's
                              * pairs (169..182), the Phantom Blood set, Howler's pair (184, 185), Cioccolata & Secco's (186, 187), The JoJoLands set (188), Oingo & Boingo's (189, 190), DIO Over Heaven's (191, 192), Blackmore's (193, 194), Tarkus & Bruford's (195, 196), Akira's (197, 198), Zeppeli's (199, 200), Ringo's (201, 202), Johngalli A.'s (203, 204), Lisa Lisa's (205, 206), Pet Shop's (207, 208), the eighth batch's (209..226), the ninth's (227..240), the tenth's (241..246).
                              * Ids are contiguous; where each is kept in achievement_flags is gc_achv_slot(id) */
/* The slot of achievement `id` in gc_system.achievement_flags. Ids 0..191 are their own slots, as they always were. Upstream's own achievements take
 * the slots from 192 (seven ported, 76 upstream): GC_ACHV_UPSTREAM_SLOTS of them are kept for those, so our ids from 192 on are kept after them.
 * A profile keeps the flags by slot, so neither a slot nor an id ever moves. */
#define GC_ACHV_UPSTREAM_FIRST 192
#define GC_ACHV_UPSTREAM_SLOTS 80
#define GC_ACHV_MAX (512 - GC_ACHV_UPSTREAM_SLOTS)   /* the most achievements of ours that fit: ids 0..431 */
static inline int gc_achv_slot(int id) { return id < GC_ACHV_UPSTREAM_FIRST ? id : id + GC_ACHV_UPSTREAM_SLOTS; }
typedef char gc_achv_count_fits[GC_ACHV_COUNT <= GC_ACHV_MAX ? 1 : -1];
#define GC_ACHV_TWENTY_FACES 117
#define GC_ACHV_DARBY 152   /* beating D'Arby the Gambler (Standard or All-In: a won hand or a caught cheat) */
#define GC_ACHV_DARBY_REMATCH 153   /* beating D'Arby's rematch, the battle for the sealed souls (lorenzo 2026-11-18) */
#define GC_ACHV_JOBIN 164          /* beating Jobin's beetle duel (lorenzo 2026-11-23) */
#define GC_ACHV_JOBIN_PUNISH 165   /* beating his team after he caught you cheating */
#define GC_ACHV_JOJOLION 168       /* the JoJolion Part set: Tooru, Josuke "Gappy" Higashikata and Jobin (lorenzo 2026-11-23) */
#define GC_ACHV_PHANTOM_BLOOD 183  /* the Phantom Blood Part set: Jonathan and Speedwagon (lorenzo 2026-11-29) */
#define GC_ACHV_JOJOLANDS 188      /* The JoJoLands Part set: Jodio and Howler (lorenzo 2026-11-30; Dragona joins it when she is ported) */
extern const gc_achv_def gc_achv_defs[GC_ACHV_COUNT];

/* The JoJo challengers' bit order: custom-core's cc_jojo_chars. */
enum { GC_JOJO_KARS, GC_JOJO_GYRO, GC_JOJO_DIAVOLO, GC_JOJO_KIRA, GC_JOJO_PUCCI, GC_JOJO_JOLYNE, GC_JOJO_JOSEPH, GC_JOJO_JOTARO, GC_JOJO_DIO,
       GC_JOJO_KOICHI, GC_JOJO_MISTA, GC_JOJO_WAMUU, GC_JOJO_ESIDISI, GC_JOJO_VALENTINE, GC_JOJO_POLNAREFF, GC_JOJO_RISOTTO,
       GC_JOJO_STROHEIM,
       /* the second batch (2026-11-15) */
       GC_JOJO_CAESAR, GC_JOJO_KAKYOIN, GC_JOJO_AVDOL, GC_JOJO_VANILLAICE, GC_JOJO_HOLHORSE, GC_JOJO_IGGY, GC_JOJO_NARANCIA, GC_JOJO_BRUNO,
       GC_JOJO_ABBACCHIO, GC_JOJO_WEATHER, GC_JOJO_JOHNNY, GC_JOJO_SANDMAN, GC_JOJO_DIEGO, GC_JOJO_SHIGECHI, GC_JOJO_JOSUKE, GC_JOJO_ROHAN,
       GC_JOJO_GIORNO,
       /* the third batch (lorenzo 2026-11-22) */
       GC_JOJO_GHIACCIO, GC_JOJO_PROSCIUTTO, GC_JOJO_JODIO, GC_JOJO_JONATHAN, GC_JOJO_TOORU, GC_JOJO_OKUYASU,
       /* the fifth batch (lorenzo 2026-11-29) */
       GC_JOJO_HERMES, GC_JOJO_SPEEDWAGON, GC_JOJO_FF, GC_JOJO_NARCISO, GC_JOJO_MOUNTAINTIM, GC_JOJO_TRISH, GC_JOJO_GAPPY,
       /* the sixth (lorenzo 2026-11-30) */
       GC_JOJO_HOWLER, GC_JOJO_CIOCCOLATA,
       /* the seventh (lorenzo 2026-11-30) */
       GC_JOJO_OINGO,
       /* the Bizarre run's wave-195 boss (lorenzo 2026-11-30): listed under Part 3, never in its set */
       GC_JOJO_DIO_HEAVEN,
       /* the eighth (lorenzo 2026-12-01) */
       GC_JOJO_BLACKMORE, GC_JOJO_TARKUS,
       /* lorenzo 2026-12-02 */
       GC_JOJO_AKIRA, GC_JOJO_ZEPPELI,
       /* the seventh batch (lorenzo 2026-12-02) */
       GC_JOJO_RINGO, GC_JOJO_JOHNGALLI, GC_JOJO_LISALISA, GC_JOJO_PETSHOP,
       GC_JOJO_TAMAKIDAMO, GC_JOJO_DRAGONA, GC_JOJO_JOSHU, GC_JOJO_NORISUKE, GC_JOJO_MARIAH, GC_JOJO_KENZOU, GC_JOJO_STEVENLUCY, GC_JOJO_SPORTSMAXX,
       GC_JOJO_OLDJOSEPH,
       /* the ninth batch (lorenzo 2026-12-08) */
       GC_JOJO_YASUHO, GC_JOJO_MARIOZUCCHERO, GC_JOJO_POCOLOCO, GC_JOJO_HOTPANTS, GC_JOJO_FUGO, GC_JOJO_SANTANA, GC_JOJO_WESTWOOD,
       /* the tenth batch (lorenzo 2026-12-19) */
       GC_JOJO_STRAIZO, GC_JOJO_KEI, GC_JOJO_PACO, GC_JOJO_COUNT };

/* The achievement of beating one challenger ("Defeat X"): ids 0..16 for the first 17 (the table index), then GC_ACHV_JOJO2_FIRST + (index - 17)
 * for the second batch, because the ids of the others (the sets, the runs, ...) were taken before it existed and a profile keeps them by id;
 * the third batch (GC_JOJO_GHIACCIO..GC_JOJO_TOORU) takes GC_ACHV_JOJO3_FIRST + 2 * (index - GC_JOJO_GHIACCIO), its "Flawless X" the id after it;
 * the fourth batch (GC_JOJO_OKUYASU..) the same from GC_ACHV_JOJO4_FIRST, since Jobin's two took the ids right after the third (164, 165).
 * -1 for an index outside the table. */
#define GC_ACHV_JOJO2_FIRST 100
#define GC_ACHV_JOJO3_FIRST 154
#define GC_ACHV_JOJO4_FIRST 166
/* The challengers after Okuyasu take their pairs from here, one id per achievement, in table order: 168 is the JoJolion set (a Part set holds ids
 * of its own, not a character's), so the next pair starts at 169 and not at 168. */
#define GC_ACHV_JOJO5_FIRST 169
/* The challengers from Howler on take their pairs from here: 183 is the Phantom Blood set, so Howler's pair is 184, 185, Cioccolata & Secco's 186, 187. */
#define GC_ACHV_JOJO6_FIRST 184
/* The challengers from Oingo & Boingo on take their pairs from here: 188 is The JoJoLands set, so Oingo & Boingo's pair is 189, 190, DIO Over Heaven's 191, 192, Blackmore's 193, 194, Tarkus & Bruford's 195, 196, Akira's 197, 198, Zeppeli's 199, 200, Ringo's 201, 202, Johngalli A.'s 203, 204, Lisa Lisa's 205, 206, Pet Shop's 207, 208. */
#define GC_ACHV_JOJO7_FIRST 189
int gc_achv_jojo_id(int jojo);

/* The achievement of beating one challenger with none of your Pokemon fainting in that battle ("Flawless X"): GC_ACHV_FLAWLESS_FIRST + the table
 * index for the first 34, the id after the "Defeat X" for the third batch on (-1 for an index outside the table). */
#define GC_ACHV_FLAWLESS_FIRST 118
int gc_achv_flawless_id(int jojo);

/* The order of the Achievements list: the id shown at list position `pos` (0..GC_ACHV_COUNT-1), -1 outside it. The ids are the saved identity of an
 * achievement and cannot move; the list can. Since 2026-11-23 (lorenzo) it goes by Part: for each Part of JoJo, in order, every challenger of it in table
 * order with its "Defeat X" and then its "Flawless X", then the encounters of that Part (D'Arby in Part 3, Jobin in Part 8) and the Part's sets; then
 * the counts and feats of every Part (Twenty Faces between Ten Faces and Every Face); then the runs, the collection, the eggs, the trainers and the
 * football ones, each in id order. */
int gc_achv_order(int pos);

/* The titles of the list: a section is a run of positions that follow each other, shown under a title. */
enum { GC_SECTION_PART1, GC_SECTION_PART2, GC_SECTION_PART3, GC_SECTION_PART4, GC_SECTION_PART5, GC_SECTION_PART6, GC_SECTION_PART7, GC_SECTION_PART8,
       GC_SECTION_PART9, GC_SECTION_ALL, GC_SECTION_RUNS, GC_SECTION_COLLECTION, GC_SECTION_EGGS, GC_SECTION_TRAINERS, GC_SECTION_FOOTBALL, GC_SECTION_COUNT };
/* The section of list position `pos`, -1 outside the list; positions of one section are consecutive and the sections come in the order above. */
int gc_achv_section(int pos);
/* The title of a section ("Part 3: Stardust Crusaders"), NULL outside GC_SECTION_*. */
const char *gc_achv_section_name(int section);
/* The challenger (GC_JOJO_*) an achievement of the list is about, as its "Defeat X" or its "Flawless X"; -1 for any other (the sets, the counts, D'Arby's
 * and Jobin's, which are not challengers). */
int gc_achv_character(int id);
/* The challengers a set is made of, as a mask (bit j = GC_JOJO_* j), for the set that is not a Part's own: "The Pillar Men" (id 17: Kars, Wamuu, Esidisi).
 * 0 for every other id, the Part sets included (lorenzo, 2026-11-29: a Part's set shows its logo, a smaller set its members). */
uint64_t gc_achv_members(int id);

/* A JoJo challenger (index in the order above) was beaten in a Bizarre run. `run_tag` names the run (any value that is the same for the
 * whole run and differs between runs), `clean` is true when none of the party fainted in the battle. */
void gc_achv_jojo_won(gc_system *sys, int jojo, uint32_t run_tag, bool clean);

/* Group B, the runs: what the app tells at the end of a run. The wave is told whenever a run reaches one (only a new best is kept). A won run
 * is told once, after game-core has counted the Classic win (gc_classic_finish); `feats` are the GC_FEAT_* it was won with. A Bizarre win also
 * counts as a Classic win (a Classic (Bizarre) run is a Classic run with the JoJo trainers and the Pillar Men on). `bizarre` is true for that
 * mode only: a plain Classic win counts for the Classic achievements alone (its counter keeps the old name custom_wins, which saves hold). */
enum { GC_FEAT_SIX_UNEVOLVED = 1, GC_FEAT_SOLO = 2, GC_FEAT_NO_BALL = 4 };
void gc_achv_wave_reached(gc_system *sys, uint32_t wave);
/* D'Arby the Gambler was beaten (a won hand, or his cheat caught), at either wager. */
void gc_achv_darby_won(gc_system *sys);
void gc_achv_darby_rematch_won(gc_system *sys);
void gc_achv_jobin_won(gc_system *sys);
void gc_achv_jobin_punish_won(gc_system *sys);
void gc_achv_run_won(gc_system *sys, bool bizarre, uint8_t feats);

/* Group C, the collection, reads the Pokedex of the profile itself (nothing to report): species caught, shinies owned, legendaries and
 * mythicals caught, generations completed. "Every species" and a "completed generation" count the species the game lets the player catch
 * (battle-core's `catchable`), of SpeciesId 1..1025 (the ones a new profile starts with do not count towards "catch N species"); "legendary" is a legendary or a sub-legendary of that range. */

/* Group D, the eggs: game-core's hatching (gc_system_hatch_ready_eggs) reports each hatch here itself; hatches are counted in stats.total_hatches.
 * `tier` is the egg's EggTier (0 common .. 3 legendary). */
enum { GC_HATCH_EPIC = 1, GC_HATCH_LEGENDARY = 2, GC_HATCH_SHINY = 4 };
void gc_achv_egg_hatched(gc_system *sys, int tier, bool shiny);

/* Group E, the trainers, reads the profile itself (nothing to report): the first win against a Gym Leader, an Elite Four member or a Champion
 * sets voucherUnlocks[trainer type] (TrainerVictoryPhase's validateVoucher, game-core's trainer_victory, checked against upstream by
 * trainer_victory_diff_test), and that set is what these count. A profile that beat them before the achievements existed gets them at once.
 * A "region" is the set of trainers a Classic run can meet in that region: its Gym Leaders (none in Alola and Blueberry), its four Elite Four
 * members and its Champion; where upstream picks one of two (Hala/Molayne, Red/Lance, Steven/Wallace...) "every" asks for both, which takes
 * more than one run. A run meets one region's Elite Four and Champion (run-core's pr_run_fixed_e4_trainer), so a region's table is checked
 * against it by achv_test. */
enum { GC_REGION_KANTO, GC_REGION_JOHTO, GC_REGION_HOENN, GC_REGION_SINNOH, GC_REGION_UNOVA, GC_REGION_KALOS, GC_REGION_ALOLA, GC_REGION_GALAR,
       GC_REGION_PALDEA, GC_REGION_BLUEBERRY, GC_REGION_COUNT };
/* The first achievement of the region list: its id is GC_ACHV_REGION_FIRST + GC_REGION_*, and GC_ACHV_GRAND_TOUR follows the last. */
#define GC_ACHV_REGION_FIRST 80
#define GC_ACHV_GRAND_TOUR (GC_ACHV_REGION_FIRST + GC_REGION_COUNT)
/* The trainer types (TrainerType values) of a region: gym[] lists the Gym Leaders (0-terminated, empty in Alola and Blueberry), elite[] the
 * Elite Four members (4 to 6, 0-terminated) and champion[] the Champions (1 or 2, 0-terminated). False for a bad region. */
typedef struct {
    const char *name;
    uint16_t gym_first, gym_last;   /* TrainerType range of its Gym Leaders; 0, 0 = none */
    uint16_t elite[7];
    uint16_t champion[3];
} gc_region;
const gc_region *gc_achv_region(int region);

/* A progress line for the screen: how far a count-based achievement is. False for one with no count. */
bool gc_achv_progress_of(const gc_system *sys, int id, uint32_t *have, uint32_t *need);

bool gc_achv_unlocked(const gc_system *sys, int id);

#define GC_ACHV_MAX_NEW 32
typedef struct {
    int n;
    uint16_t id[GC_ACHV_MAX_NEW];
} gc_achv_new;

/* Unlocks every achievement that is met and whose reward could be given, and gives the rewards. `seed_text` (any text) and `now_ms` make a
 * reward egg. `out` may be NULL. Returns how many were unlocked. */
int gc_achv_evaluate(gc_system *sys, const char *seed_text, uint64_t now_ms, gc_achv_new *out);

/* Group F, football: the playoff tells the profile the matches it won (football-core's football_career_flush_achievements, at the checkpoint
 * that records them). Each is a win; `title` is the seventh round's, `shutout` a win with nothing conceded, `blowout` a win by
 * GC_FB_BLOWOUT_MARGIN points or more. Losses count for nothing. Ids 91..99: matches won 1/10/50/200, titles 1/3/10, shutout, blowout. */
#define GC_FB_BLOWOUT_MARGIN 21u
void gc_achv_football_won(gc_system *sys, unsigned wins, unsigned titles, unsigned shutouts, unsigned blowouts);

/* "1 Egg Voucher", "1 Legendary Egg"... (a static string) */
const char *gc_achv_reward_name(const gc_achv_def *d);

#ifdef __cplusplus
}
#endif
#endif
