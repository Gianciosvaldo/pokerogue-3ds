/* What a turn shows: the battle events the game screen plays back.
 *
 * pr_run_turn, pr_resume_switch and pr_continue each start a fresh list in e->events and append one
 * event for every presentation step upstream takes, in the order upstream takes them.
 * A caller can install bt->event_sink to receive full pending buffers in FIFO
 * order, process the remaining suffix after each call, and acknowledge delivery.
 * Without a drain, the original fixed-buffer overflow is still reported.
 * The screen plays them one by one, then reads bt for anything else it shows. Each event
 * carries the field as it stands once the event has happened (pr_event_field), so the
 * screen can move HP bars and status icons to it without knowing the rules.
 *
 * Status (2026-09-30): every message the engine shows has its text; the turn test checks
 * the texts of each covered turn against upstream's (identical on all but a setup
 * artifact). The other events follow upstream's code in the same order but are not
 * compared with upstream by the test. */
#ifndef PR_EVENTS_H
#define PR_EVENTS_H
#include <stdbool.h>
#include <stdint.h>
#include "pr/text.h"

typedef enum {
    PR_EV_NONE,
    /* A text box (MessagePhase, or a phase's own ui.showText). msg; battler = -1.
     * upstream shows it for 1.5 s or until a button press when prompt is set */
    PR_EV_TEXT,
    /* A move's animation (MoveAnim in MoveEffectPhase, each hit, when the move succeeded
     * against a target or has a POST_TARGET effect): id = MoveId, battler = user, target =
     * the target it plays against (one event per target on the field; the user itself
     * when none is left). Comes before the hit's DAMAGE and texts */
    PR_EV_MOVE_ANIM,
    /* A charge animation (MoveChargeAnim: a two-turn move's first turn, Future Sight and
     * Doom Desire): id = ChargeAnim, battler = user, target = its target or -1 */
    PR_EV_CHARGE_ANIM,
    /* CommonAnimPhase: id = CommonAnim (weather, status, Leech Seed, stat up/down...),
     * battler = where it plays, target = second position when it has one, else -1 */
    PR_EV_COMMON_ANIM,
    /* DamageAnimPhase: battler hit; value = damage; id = HitResult (effective, super
     * effective, not very effective, critical... picks the sound and flashes) */
    PR_EV_DAMAGE,
    /* HP changed with no damage animation: a heal (value = HP gained, as upstream's
     * damage number shows it) or status damage (value < 0): battler */
    PR_EV_HP,
    /* Stat stage arrows (StatStageChangePhase): battler; value = a bit per Stat changed;
     * id = 1 rising, 0 falling; stat_stages_applied[stat - 1] = the stages that stat actually
     * moved (getAppliedChanges: after Simple/Contrary and the -6..6 clamp; Fell Stinger +3,
     * Swords Dance +2, a +2 raise from +5 gives +1) */
    PR_EV_STAT_STAGES,
    /* The ability bar (ShowAbilityPhase / HideAbilityPhase): battler; id = AbilityId;
     * value = 1 when it is the passive. HIDE has battler -1 */
    PR_EV_ABILITY_SHOW,
    PR_EV_ABILITY_HIDE,
    /* PokemonAnimPhase: id = PokemonAnimType (Substitute doll added, moved, removed...) */
    PR_EV_POKEMON_ANIM,
    /* The Pokemon faints (cry, sprite drops): battler */
    PR_EV_FAINT,
    /* A Pokemon leaves the field into its ball (withdrawn, dragged out, fled): battler */
    PR_EV_SWITCH_OUT,
    /* A Pokemon is sent out: battler; value = its party slot. field[battler] already shows it */
    PR_EV_SWITCH_IN,
    /* ShinySparklePhase: battler */
    PR_EV_SHINY_SPARKLE,
    /* A trainer's switch (SwitchSummonPhase.showEnemyTrainer): the enemy trainer and its
     * party's ball tray slide in; id = TrainerSlot. HIDE: they slide out again, right
     * before the send-out text */
    PR_EV_TRAINER_SHOW,
    PR_EV_TRAINER_HIDE,
    PR_EV_TRANSFORM,           /* battler; value = play sound (Imposter only); transform = display state */
    PR_EV_ILLUSION_BREAK,      /* PR_DEV_ILLUSION: battler's disguise ended; field[battler] already shows its real look */
    PR_EV_FIELD_SWAP,          /* native ToggleDoublePosition: player slots 0 and 1 exchange places */
    PR_EV_DOUBLE_START,        /* initFinalBossPhaseTwo's ToggleDoublePositionPhase(true): the fight is a double from here and the
                                * player's lead steps to the left (FieldPosition.LEFT) for the ally the SummonPhase after it sends
                                * out. The enemy side is not repositioned: the one boss stays where it was. battler = -1 */
    PR_EV_DIALOGUE,            /* ui.showDialogue: msg is the locale key; id is the frozen speaker species (base name, without
                                * form/fusion/foe affixes). The final boss speaks before its second-form faint. No portrait. */
    PR_EV_FIELD_CENTER,        /* ToggleDoublePositionPhase's setFieldPosition in a double: value = 1 when the player's Pokemon on the field goes to the
                                * centre (FieldPosition.CENTER: only one Pokemon of the player can still fight, so it has no partner to stand beside
                                * and its info box is the single battle's), 0 when it takes its column again (FieldPosition.LEFT: two can). Comes
                                * before the PR_EV_FIELD_SWAP the same phase makes when the survivor stood in slot 1. battler = -1, id = 0.
                                * Also SummonPhase.summon's own position for a player's Pokemon sent out in a double (id = 1, battler = the slot,
                                * at once, before its PR_EV_SWITCH_IN): RIGHT in slot 1, in slot 0 CENTER when it is the only Pokemon of the party
                                * able to fight (value 1) and LEFT otherwise (value 0) */
    PR_EV_MADE_IN_HEAVEN,      /* lorenzo's JoJo content (PR_CUSTOM_PASSIVE_MADE_IN_HEAVEN): a faint on a Made in Heaven side with members
                                * still able to fight; value = 1 for the side's first faint (C-Moon: shown only), 2 for its second (Made
                                * in Heaven wakes). battler = the fainted Pokemon's field position. Comes after its
                                * fainted text (and the exp it gives), before the trainer's next Pokemon is sent out */
    PR_EV_THE_WORLD,           /* lorenzo's JoJo content (PR_CUSTOM_PASSIVE_THE_WORLD): value 1 = time stops (battler = the foe on the field
                                * that has it), at the start of the turn, before anything of it; value 2 = a player's Pokemon that chose a move
                                * cannot move (battler = its field position), where its move would have come; value 0 = time moves again
                                * (battler = -1), after the turn's TurnEndPhase */
    PR_EV_PERFECT_BEING,       /* lorenzo's JoJo content (PR_CUSTOM_PASSIVE_PERFECT_BEING): value 1 = the faint that leaves a Perfect Being
                                * side with one member with HP (battler = the fainted Pokemon's field position; after its fainted text and
                                * exp, before the next send-out); value 2 = a physical move did nothing against it (battler = its field
                                * position, where "It doesn't affect" would come); value 3 = a special move's damage was halved (battler =
                                * its field position, after the hit and its critical-hit text) */
    PR_EV_OVER_HEAVEN,         /* lorenzo's JoJo content (PR_CUSTOM_PASSIVE_OVER_HEAVEN): value 1 = the faint that turns the battle double
                                * (battler = the fainted Pokemon's field position; after its fainted text and exp, before the two send-outs):
                                * the trainer comes back with his line */
    PR_EV_COUNT_
} pr_event_type;

/* One field position after the event. species 0 = nobody there. */
typedef struct {
    uint16_t species;
    uint8_t form;
    int8_t party_slot;         /* index in bt->party[side] */
    int32_t hp, max_hp;
    uint8_t status;            /* StatusEffect */
    bool fainted;
    bool substitute;           /* a Substitute doll stands in front of it */
    bool visible;              /* drawn: on the field and not in the air, underground or underwater (a
                                * SemiInvulnerableTag: Fly, Bounce, Dig, Dive, Shadow Force, Phantom Force,
                                * Sky Drop). Upstream shows it again two frames after the tag goes. A
                                * fainting Pokemon is still visible in the FAINT event (its animation
                                * starts there) and hidden in the events after it. */
    int8_t gender, types[3];
    uint8_t variant, n_types;
    bool terastallized;        /* Pokemon.isTerastallized once the event has happened (TeraPhase.end comes after its CommonAnimPhase, so the
                                * TERASTALLIZE animation's own snapshot still shows false) */
    int8_t tera_type;          /* getTeraType(): the PokemonType its Tera icon and crystal show; read only with terastallized */
    float sprite_scale;
    uint8_t boss_segments;     /* EnemyPokemon.bossSegments, 0 = not a boss */
    uint8_t boss_segment_index;/* bossSegmentIndex: the shields still up. A hit that breaks one changes it before the
                                * hit's own DAMAGE event (Pokemon.damage -> handleBossSegmentCleared) */
    /* Stable identity survives later form changes and party reordering. */
    bool pokemon_id_known;
    uint32_t pokemon_id;
} pr_event_field;

typedef struct pr_event {
    uint8_t type;              /* pr_event_type */
    int8_t battler;            /* BattlerIndex 0-3 (player 0/1, enemy 2/3), -1 = none */
    int8_t target;             /* a second BattlerIndex, -1 = none */
    uint16_t id;               /* see the type */
    bool actor_ids_known;      /* explicit animation constructor references, including benches */
    uint32_t actor_id, target_id;
    int32_t value;             /* see the type */
    int8_t stat_stages_applied[7]; /* PR_EV_STAT_STAGES: signed stages moved per Stat (index stat - 1), 0 elsewhere */
    pr_msg msg;                /* PR_EV_TEXT */
    uint8_t weather, terrain;  /* WeatherType and TerrainType after the event */
    pr_event_field field[4];   /* by BattlerIndex, after the event */
    struct {
        int8_t gender, types[3], stat_stages[7];
        uint8_t n_types, n_moves;
        uint16_t moves[4];
        int16_t pp_max[4], pp_left[4];
        float sprite_scale;
    } transform;
} pr_event;

#define PR_MAX_EVENTS 192

#endif
