/* Tonio's Trattoria (a Mystery Encounter of lorenzo's own for Bizarre runs; his spec 2026-12-20, custom policy, no upstream).
 *
 * "You pay a small fee for each Pokemon of yours you want to eat Tonio's meal, then those Pokemon drop to 1 HP for one wave, and if they survive the wave their HP
 * goes back to full and they gain 2 levels." His answers, the same day:
 *   - the fee is a multiple of the wave's money amount (the multiple: TONIO_MONEY_MULTIPLIER, my default, not his number);
 *   - a fainted Pokemon cannot eat; no minimum party size, no maximum number of Pokemon; no refund when one faints;
 *   - "one wave" means the wave after the encounter: the Pokemon stay at 1 HP through it (one that never fights stays at 1 HP too), and when it is over, the ones
 *     that did not faint get the boosts (the level cap holds; evolutions and new moves come as in any level up);
 *   - Common, from wave 20 (the rest of the rule is mine, marked "default" in gc_mystery.c's table: waves up to 180, any biome, once per run).
 * What the spec left open and this file decides, each marked "default" so the owner can change it in one place:
 *   - "survives" = is not fainted when the wave's battle ends, after the fight's own healing and revives (a Pokemon revived mid-wave counts);
 *   - the wave ends at its BattleEndPhase (the boosts come before the reward screen); a wave without a battle ends when the next one starts;
 *   - one meal per Pokemon (a second plate for the same one is not offered);
 *   - a Pokemon that is challenge-illegal counts as fainted (gc_mon_allowed, as the other encounters' party screens do);
 *   - the plates are ordered one after the other (the same two options come back after each meal), and the encounter ends when nobody can eat or pay. */
#include "internal.h"
#include <math.h>

#define TONIO_LEVELS 2   /* "gain 2 levels" */

double gc_tonio_price(const gc_run *run) { return pr_run_get_wave_money_amount(run->wave, GC_TONIO_MONEY_MULTIPLIER); }

bool gc_tonio_fed(const gc_run *run, uint32_t pokemon_id)
{
    const gc_internal *in = gc_int((gc_run *)run);
    for (int i = 0; i < in->tonio.n; i++) if (in->tonio.id[i] == pokemon_id) return true;
    return false;
}

bool gc_tonio_pick_ok(const gc_run *run, int option, int idx)
{
    if (option != 0 || idx < 0 || idx >= run->n_party) return false;
    const gc_mon *m = &run->party[idx];
    return gc_mon_allowed(run, m) && !gc_tonio_fed(run, m->b.id) && run->money >= gc_tonio_price(run);
}

static bool anyone_can_eat(const gc_run *run)
{
    for (int i = 0; i < run->n_party; i++) if (gc_tonio_pick_ok(run, 0, i)) return true;
    return false;
}

static int fed_count(const gc_run *run) { return gc_int((gc_run *)run)->tonio.n; }

void gc_tonio_setup_screen(gc_run *run)
{
    gc_screen *s = &run->screen;
    s->option_pick[0] = GC_PICK_MEMBER;
    s->option_ok[0] = anyone_can_eat(run);
    s->me_args[s->n_me_args++] = pr_arg_money_en_us("price", gc_tonio_price(run));
}

/* the plate for party member idx: the fee, the 1 HP, the record the wave's end reads */
static void feed(gc_run *run, int idx)
{
    gc_internal *in = gc_int(run);
    gc_mon *m = &run->party[idx];
    const double cost = gc_tonio_price(run);
    const double before = run->money;
    run->money = fmin(fmax(run->money - cost, 0.0), 9007199254740991.0);   /* updatePlayerMoney(-amount): the wallet stays within 0..Number.MAX_SAFE_INTEGER */
    gc_ev_money(run, run->money - before);
    gc_ev_msg(run, "mysteryEncounterMessages:paidMoney", 1, pr_arg_int("amount", (int32_t)cost));
    m->b.hp = 1;
    if (in->tonio.n == 0) in->tonio.wave = (uint16_t)run->wave;
    in->tonio.id[in->tonio.n++] = m->b.id;
    gc_event *ev = gc_ev_new(run, GC_EV_HP);
    if (ev) { ev->a = 0; ev->b = idx; ev->c = 1; }
    gc_ev_msg(run, "mysteryEncounters/tonio:meal", 1, pr_arg_pokemon_name(&run->bt, "pokemonName", &m->b));
}

static void leave(gc_run *run)
{
    gc_event *ev = gc_ev_msg(run, "mysteryEncounters/tonio:outro", 0);
    if (ev) ev->prompt = true;
    gc_me_leave(run);
}

static void push_menu(gc_run *run) { gc_rq_push(run, gc_rp(RP_TONIO, 0, 0, 0)); }

void gc_tonio_execute(gc_run *run, int option, int member)
{
    gc_internal *in = gc_int(run);
    memset(&in->tonio, 0, sizeof in->tonio);
    if (option != 0 || !gc_tonio_pick_ok(run, 0, member)) { leave(run); return; }
    feed(run, member);
    push_menu(run);
}

bool gc_tonio_stage_start(gc_run *run, const gc_rphase *p)
{
    (void)p;
    if (!anyone_can_eat(run)) { leave(run); return true; }   /* nobody left who can eat and pay: the way out */
    gc_screen *s = &run->screen;
    memset(s, 0, sizeof *s);
    s->kind = GC_SCREEN_MYSTERY;
    s->mystery_type = GC_ME_TONIO;
    s->mystery_tier = GC_ME_COMMON;
    s->me_stage = GC_ME_STAGE_TONIO_MENU;
    s->n_options = 2;
    s->option_ok[0] = s->option_ok[1] = true;
    for (int i = 0; i < 3; i++) s->mc_trainer[i] = -1;
    s->option_pick[0] = GC_PICK_MEMBER;
    s->me_args[s->n_me_args++] = pr_arg_money_en_us("price", gc_tonio_price(run));
    s->me_args[s->n_me_args++] = pr_arg_int("fed", fed_count(run));
    return false;
}

bool gc_tonio_stage_choose(gc_run *run, const gc_rphase *p, const gc_choice *c, const char **why, bool *ok)
{
    (void)p;
    if (c->kind != GC_CH_MYSTERY) { *why = "choose a mystery encounter action"; return false; }
    if (c->a < 0 || c->a >= run->screen.n_options || !run->screen.option_ok[c->a]) { *why = "option not allowed"; return false; }
    if (c->a == 0 && !gc_tonio_pick_ok(run, 0, c->b)) { *why = "no such Pokemon"; return false; }
    *ok = true;
    memset(&run->screen, 0, sizeof run->screen);
    if (c->a == 1) { leave(run); return true; }
    feed(run, c->b);
    push_menu(run);
    return true;
}

/* The wave after the meals is over: the Pokemon still standing are healed and gain TONIO_LEVELS levels (to the level cap), the others get nothing. */
void gc_tonio_resolve(gc_run *run)
{
    gc_internal *in = gc_int(run);
    if (in->tonio.n == 0 || run->wave <= in->tonio.wave) return;
    bool alive = false;
    for (int i = 0; i < run->n_party; i++) alive |= run->party[i].b.hp > 0;
    if (!alive) return;   /* the run is over: nobody is left to give anything to */
    const int n = in->tonio.n;
    uint32_t ids[6];
    memcpy(ids, in->tonio.id, sizeof ids);
    memset(&in->tonio, 0, sizeof in->tonio);
    for (int k = 0; k < n; k++) {
        int idx = -1;
        for (int i = 0; i < run->n_party; i++) if (run->party[i].b.id == ids[k]) idx = i;
        if (idx < 0) continue;   /* released or swapped out since: nothing to give */
        gc_mon *m = &run->party[idx];
        if (m->b.hp <= 0) {
            gc_ev_msg(run, "mysteryEncounters/tonio:fed.fainted", 1, pr_arg_pokemon_name(&run->bt, "pokemonName", &m->b));
            continue;
        }
        const int old = m->b.level;
        const pr_species *sp = gc_species(m->b.species);
        const int rate = sp ? sp->growth_rate : 0;
        const double cap = pr_run_get_max_exp_level(&run->run, run->wave, false);
        int target = old + TONIO_LEVELS;
        if (target > cap) target = (int)cap;
        if (target < old) target = old;
        if (target > old) {
            m->b.level = target;
            const double total = gc_level_total_exp(target, rate);
            if (m->exp < total) m->exp = total;
        }
        gc_mon_recalc(run, m);
        m->b.hp = m->b.stats[STAT_HP];   /* full at the new level (a level up alone would add only the difference to the 1 HP) */
        gc_ev_msg(run, "mysteryEncounters/tonio:fed.survived", 1, pr_arg_pokemon_name(&run->bt, "pokemonName", &m->b));
        gc_event *ev = gc_ev_new(run, GC_EV_HP);
        if (ev) { ev->a = 0; ev->b = idx; ev->c = m->b.hp; }
        if (target > old) gc_rq_unshift(run, gc_rp(RP_LEVEL_UP, idx, old, target));
    }
}
