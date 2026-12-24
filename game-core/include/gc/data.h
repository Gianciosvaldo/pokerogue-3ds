/* game-core's generated tables (gen/out/gc_<name>.c, dumped from upstream by gen/dump-<name>.test.ts). */
#ifndef GC_DATA_H
#define GC_DATA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* EvoCondKey (src/data/balance/pokemon-evolutions.ts) */
enum {
    GC_EVO_FRIENDSHIP = 1, GC_EVO_TIME, GC_EVO_MOVE, GC_EVO_MOVE_TYPE, GC_EVO_PARTY_TYPE, GC_EVO_WEATHER,
    GC_EVO_BIOME, GC_EVO_TYROGUE, GC_EVO_SHEDINJA, GC_EVO_TREASURE_TRACKER, GC_EVO_RANDOM_FORM,
    GC_EVO_SPECIES_CAUGHT, GC_EVO_GENDER, GC_EVO_NATURE, GC_EVO_HELD_ITEM,
};
/* One SpeciesEvolutionCondition entry: its key and the values it compares with */
typedef struct { uint8_t key, n; int16_t v[16]; const char *item_key; } gc_evo_cond;
/* A SpeciesFormEvolution: target species, level, EvolutionItem, preFormKey and evoFormKey as form
 * indexes (-1 = null, -2 = a key no form has; for preFormKey also -3 = "" when no form has it: matches a species whose
 * getFormKey() is "", i.e. one without forms), and its conditions in gc_evo_conds */
typedef struct {
    uint16_t species;
    uint8_t level, item;
    int8_t pre_form, evo_form;
    uint16_t cond_start;
    uint8_t n_cond;
} gc_evo;
typedef struct { uint16_t id, start, n; } gc_species_evo;   /* by SpeciesId, ascending */
extern const gc_species_evo gc_species_evos[];
extern const int gc_species_evo_count;
extern const gc_evo gc_evo_data[];
extern const gc_evo_cond gc_evo_conds[];

/* Each biome's weatherPool and terrainPool as weights by WeatherType (0..9) and TerrainType (0..4); a missing entry is 0.
 * By BiomeId, ascending (gen/out/gc_biome_fields.c) */
typedef struct { uint16_t biome; uint16_t weather[10]; uint16_t terrain[5]; } gc_biome_field;
extern const gc_biome_field gc_biome_fields[];
extern const int gc_biome_field_count;

/* speciesStarterCosts: the starter species (sorted by id) and their cost */
typedef struct { uint16_t id; uint8_t cost; } gc_starter_cost_entry;
extern const gc_starter_cost_entry gc_starter_costs[];
extern const int gc_starter_cost_count;
extern const uint16_t gc_default_starters[];
extern const int gc_default_starter_count;

/* Dex info dumped from upstream (gen/out/gc_dex.c) */
extern const uint8_t gc_default_starter_natures[];

typedef struct {
    uint16_t species;
    int16_t prevolution;        /* 0 if none */
    int16_t male_percent;       /* -1 if genderless / null, otherwise 0..100 */
    bool has_variants;
    bool has_ability2;
    uint64_t full_unlocks;      /* PokemonSpecies.getFullUnlocksData(): every dex attribute a catch of it can set */
    uint64_t starter_forms;     /* bit f: forms[f].isStarterSelectable (a species with one form: bit 0) */
} gc_species_dex_info;
extern const gc_species_dex_info gc_species_dex_info_data[];
extern const int gc_species_dex_info_count;

/* The form keys a species' form changes lead to (speciesFormChanges[species][].formKey) */
typedef struct { uint16_t species; const char *form_key; } gc_form_change_target;
extern const gc_form_change_target gc_form_change_targets_data[];
extern const int gc_form_change_targets_count;

typedef struct {
    uint16_t species;
    uint16_t egg_moves[4];      /* MoveId, 0 if < 4 */
} gc_starter_egg_moves;
extern const gc_starter_egg_moves gc_starter_egg_moves_data[];
extern const int gc_starter_egg_moves_count;

/* A species' form-specific level moves (formLevelMoves[form_key]), appended after the species' own level
 * moves (battle-core's pr_species.level_moves) by getLevelMoves (gen/out/gc_learnsets.c). Level 0 is
 * EVOLVE_MOVE and -1 RELEARN_MOVE; the rows are in upstream's order, ascending by (species, key) */
typedef struct { int8_t level; uint16_t move; } gc_level_move;
typedef struct { uint16_t species; const char *form_key; const gc_level_move *v; uint16_t n; } gc_form_level_moves;
extern const gc_form_level_moves gc_form_level_moves_data[];
extern const int gc_form_level_moves_count;

/* One row of a level move list (src/gc_learnset.c): its level (-1 RELEARN_MOVE, 0 EVOLVE_MOVE), the move and its LearnableMoveSource (PR_LEARN_SOURCE_*) */
typedef struct { int16_t level; uint16_t move; int8_t source; } gc_learn_row;
/* The level moves the Pokedex's species page lists: getLevelMoves at level 100 from level 1, with the evolution, prevolution and relearner moves, as outside a run
 * (the Moveset Randomizer is not applied). Returns the number of rows, or -1 when they don't fit in `cap`. */
int gc_dex_level_moves(int species, int form, gc_learn_row *out, int cap);

/* A run of locale keys in gc_trainer_dialogue_keys (gen/out/gc_trainers.c) */
typedef struct { uint16_t first; uint8_t n; } gc_dialogue_list;

/* A trainer config, as Trainer.getName and the money reward read it (gen/out/gc_trainers.c) */
typedef struct {
    uint16_t type;              /* TrainerType */
    const char *class_key;      /* trainersCommon:<class_key>: its personal names; NULL = it has none */
    double money_multiplier;    /* config.moneyMultiplier */
    bool is_boss, double_only;
    uint8_t n_reward_funcs;     /* config.modifierRewardFuncs.length: the rewards TrainerVictoryPhase gives */
    /* by TrainerVariant, then GC_TNAME_* (gc/run.h): the name as a gc_trainer_name_templates index. A
     * template is text with $t(key) where upstream translates; @N and @P stand for the trainer's and the
     * partner's personal names */
    uint16_t names[3][4];
    /* Trainer.config.hasCharSprite: the dialogue shows the trainer's portrait (the rivals) */
    bool has_char_sprite;
    /* getEncounterMessages / getVictoryMessages by TrainerVariant (DEFAULT, FEMALE, DOUBLE), then 0 = encounter, 1 = victory:
     * the dialogue's locale keys (a Trainer's variant falls back to the default lists where upstream's `||` does). n = 0: none */
    gc_dialogue_list dialogue[3][2];
    /* How the trainer Terastallizes (config.trainerAI, and the genAIFuncs of setRandomTeraModifiers: the gym leaders' and the Elite Four's).
     * tera_static: bit i = party slot i is listed by setInstantTera at config time. tera_random: genAI makes one more slot Terastallize
     * (and gives it tera_type, -1 = keeps its own) from wave tera_min_wave on (1 = always, 100 = GYM_LEADER_TERA_WAVE); tera_slot[n] =
     * the slot it takes for a party of n (teraSlot wrapped), -1 = a random one (randSeedItem), Shedinja excluded unless the specialty
     * type is Bug or there is none. */
    uint8_t tera_static;
    bool tera_random;
    uint8_t tera_min_wave;
    int8_t tera_slot[7];
    int8_t tera_type;
} gc_trainer_config;
extern const char *const gc_trainer_dialogue_keys[];
extern const gc_trainer_config gc_trainer_configs[];   /* ascending TrainerType */
extern const int gc_trainer_config_count;
extern const char *const gc_trainer_name_templates[];
const gc_trainer_config *gc_trainer_config_of(int type);   /* NULL = no such config */

#endif
