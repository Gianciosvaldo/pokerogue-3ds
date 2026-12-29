/*
 * Classic (Fusion): lorenzo's own mode (2026-12-23). "There should be a custom mode that functions exactly like Classic, but you can freely fuse, unfuse and
 * reverse the fusion of the pokemon in your party between waves. Unfusing in this case gives you back both pokemon, not just one. If your party is full
 * you should be prompted what pokemon you want to keep and which one you want to swap in for another pokemon or release", "many of the wild pokemon (and
 * in this case gym leaders, rivals etc. if possible) should be fused pokemon" (gc_encounter.c) and "a PC only for this mode [...] accessible after moving
 * to a new biome, that works like every main line pokemon game". Upstream has none of it. The run under it is a Classic one: with fm.on false nothing of the mode runs (the modifiers
 * gc_fm_mod_shared names are a plain Classic run's too).
 *
 * What his words leave open, and what is done:
 *   - A fusion is PlayerPokemon.fuse() as DNA Splicers do it (gc_fusion.c), with no item. The second Pokemon is kept as it was (fm.half, by the fused one's id).
 *   - Unfuse: the first Pokemon is the fused one without its second half: its level and held items stay with it, and its own moves (own_moves: none that only
 *     the second one could give it). The second one is the one on record,
 *     as the species its half is now (it may have evolved), with the levels the fusion gained since, never above the fusion's own level unless it already was;
 *     the moves of those levels are offered, and before them the moves of its own the fusion knew (carried_moves). Both have the fusion's share of HP and its
 *     status.
 *   - Reverse: the two halves change places (species, form, ability, gender, shiny, luck, passive unlock); the level, IVs, nature, moves and items are the
 *     fused Pokemon's and stay. Unfusing a reversed fusion gives back the same two Pokemon as before.
 *   - A fusion met as one (a wild catch) has no second Pokemon on record: it is made from what the fusion shows, at its level with its IVs and nature, with
 *     the fusion's moves it could learn and then the last ones its species learns by then.
 *   - A catch with a full party can go to the PC, or send a member there, besides upstream's release (gc_catch.c), as in the main games.
 *   - The PC is one box of 30. A Pokemon put in it is healed and keeps its held items, as in the main games up to generation 7.
 *   - At least one Pokemon that can fight stays in the party.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

/* ---- records ---- */
static void to_stored(const gc_mon *m, gc_stored *s)
{
    const pr_pokemon *p = &m->b;
    memset(s, 0, sizeof *s);
#define P(f) s->f = p->f
#define M(f) s->f = m->f
    P(id); P(species); P(fusion_species); P(form); P(fusion_form); P(fusion_gender); P(fusion_ability_index); P(gender);
    P(fusion_gender_known); P(shiny); P(passive_flag); P(level); P(nature); P(friendship); P(custom_passive); P(custom_ability);
    P(fusion_custom_ability); P(tera_type); P(stellar_types_boosted); P(n_moves);
    M(met_species); M(fusion_shiny); M(pokerus); M(pause_evolutions); M(has_custom_nature); M(met_level); M(exp); M(base_nature); M(ability_index);
    M(variant); M(fusion_variant); M(pokeball); M(met_wave); M(luck); M(fusion_luck); M(met_biome); M(n_used_tms);
#undef P
#undef M
    memcpy(s->ivs, p->ivs, sizeof s->ivs);
    memcpy(s->custom_types, p->custom_types, sizeof s->custom_types);
    memcpy(s->fusion_custom_types, p->fusion_custom_types, sizeof s->fusion_custom_types);
    memcpy(s->moves, p->moves, sizeof s->moves);
    memcpy(s->pp_used, p->pp_used, sizeof s->pp_used);
    memcpy(s->pp_up, p->pp_up, sizeof s->pp_up);
    memcpy(s->max_pp_override, p->max_pp_override, sizeof s->max_pp_override);
    memcpy(s->nickname, p->nickname, sizeof s->nickname);
    memcpy(s->used_tms, m->used_tms, sizeof s->used_tms);
}

/* getAbility() of the Pokemon as its species, fusion half and indexes are now */
static void set_ability(gc_mon *m)
{
    pr_pokemon *p = &m->b;
    if (p->fusion_species) {
        const pr_form *ff = gc_form(p->fusion_species, p->fusion_form);
        const int fi = p->fusion_ability_index;
        p->base_ability = fi == 1 ? ff->ability2 : fi == 2 ? ff->ability_hidden : ff->ability1;
    } else p->base_ability = (uint16_t)gc_form_ability(p->species, gc_form(p->species, p->form), m->ability_index);
    if (p->ability_override <= 0) p->ability = p->base_ability;
    pr_refresh_ability(p);
}

/* the party member a record is: full HP, no status, its PP as recorded */
void gc_fm_from_stored(gc_run *run, const gc_stored *s, gc_mon *m)
{
    memset(m, 0, sizeof *m);
    pr_pokemon *p = &m->b;
    m->variant = s->variant;
    m->ability_index = s->ability_index;
    gc_mon_init_common(m);
#define P(f) p->f = s->f
#define M(f) m->f = s->f
    P(id); P(species); P(fusion_species); P(form); P(fusion_form); P(fusion_gender); P(fusion_ability_index); P(gender);
    P(fusion_gender_known); P(shiny); P(passive_flag); P(level); P(nature); P(friendship); P(custom_passive); P(custom_ability);
    P(fusion_custom_ability); P(tera_type); P(stellar_types_boosted); P(n_moves);
    M(met_species); M(fusion_shiny); M(pokerus); M(pause_evolutions); M(has_custom_nature); M(met_level); M(exp); M(base_nature);
    M(fusion_variant); M(pokeball); M(met_wave); M(luck); M(fusion_luck); M(met_biome); M(n_used_tms);
#undef P
#undef M
    p->is_player = true;
    memcpy(p->ivs, s->ivs, sizeof s->ivs);
    memcpy(p->custom_types, s->custom_types, sizeof s->custom_types);
    memcpy(p->fusion_custom_types, s->fusion_custom_types, sizeof s->fusion_custom_types);
    memcpy(p->moves, s->moves, sizeof s->moves);
    memcpy(p->pp_used, s->pp_used, sizeof s->pp_used);
    memcpy(p->pp_up, s->pp_up, sizeof s->pp_up);
    memcpy(p->max_pp_override, s->max_pp_override, sizeof s->max_pp_override);
    memcpy(p->nickname, s->nickname, sizeof s->nickname);
    memcpy(m->used_tms, s->used_tms, sizeof s->used_tms);
    set_ability(m);
    pr_update_passive(&run->bt, p);
    pr_calculate_stats(&run->bt, p);
    p->hp = p->stats[STAT_HP];
}

static gc_stored *half_of(gc_run *run, uint32_t host)
{
    for (int i = 0; i < GC_HALF_SLOTS; i++) if (run->fm.half[i].species && run->fm.half[i].host == host) return &run->fm.half[i];
    return NULL;
}
static void drop_half(gc_run *run, uint32_t host)
{
    gc_stored *h;
    while ((h = half_of(run, host))) memset(h, 0, sizeof *h);
}
static bool with_us(const gc_run *run, uint32_t id)
{
    for (int i = 0; i < run->n_party; i++) if (run->party[i].b.id == id) return true;
    for (int i = 0; i < GC_BOX_SLOTS; i++) if (run->fm.box[i].species && run->fm.box[i].id == id) return true;
    return false;
}
/* a place for `host`'s second half. Halves of Pokemon that are gone (released after a catch, traded) are only cleared when the places run out: a
 * Pokemon an encounter took for a while comes back */
static gc_stored *new_half(gc_run *run, uint32_t host)
{
    drop_half(run, host);
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < GC_HALF_SLOTS; i++) if (!run->fm.half[i].species) return &run->fm.half[i];
        for (int i = 0; i < GC_HALF_SLOTS; i++) if (!with_us(run, run->fm.half[i].host)) memset(&run->fm.half[i], 0, sizeof run->fm.half[i]);
    }
    return NULL;   /* not reached: party and box together are fewer than the places */
}

void gc_fm_keep_half(gc_run *run, const gc_mon *host, const gc_mon *donor)
{
    gc_stored *h = new_half(run, host->b.id);
    if (!h) return;
    to_stored(donor, h);
    h->host = host->b.id;
    h->host_level = host->b.level;
    memcpy(h->host_moves, host->b.moves, sizeof h->host_moves);
    memcpy(h->host_pp_used, host->b.pp_used, sizeof h->host_pp_used);
    memcpy(h->host_pp_up, host->b.pp_up, sizeof h->host_pp_up);
    memcpy(h->host_max_pp_override, host->b.max_pp_override, sizeof h->host_max_pp_override);
    h->host_n_moves = host->b.n_moves;
}

static bool in_moves(const uint16_t *moves, int n, int move)
{
    for (int i = 0; i < n; i++) if (moves[i] == move) return true;
    return false;
}

/* What a Pokemon could learn by itself: its level moves up to its level, its TMs, its egg moves */
typedef struct { gc_learn_row rows[768]; uint16_t tms[PR_REWARD_MAX_TM_SET], egg[4]; int n_rows, n_tms, n_egg; } learnset;
static void learnset_of(const gc_mon *m, learnset *l)
{
    l->n_rows = gc_level_moves(m, 1, true, true, true, l->rows, (int)(sizeof l->rows / sizeof l->rows[0]));
    l->n_tms = gc_mon_compatible_tms(m, l->tms, PR_REWARD_MAX_TM_SET);
    l->n_egg = gc_egg_moves(m, l->egg);
}
static bool learns(const learnset *l, int move)
{
    if (in_moves(l->tms, l->n_tms, move) || in_moves(l->egg, l->n_egg, move)) return true;
    for (int i = 0; i < l->n_rows; i++) if (l->rows[i].move == move) return true;
    return false;
}

/* the second half of a fusion that never was two Pokemon of the player */
static void made_half(gc_run *run, const gc_mon *m, gc_stored *h)
{
    const pr_pokemon *p = &m->b;
    const pr_species *sp = gc_species(p->fusion_species);
    gc_starter st;
    memset(&st, 0, sizeof st);
    st.species = p->fusion_species;
    st.form = p->fusion_form;
    st.ability_index = (uint8_t)(p->fusion_ability_index < 0 ? 0 : p->fusion_ability_index);
    st.shiny = m->fusion_shiny;
    st.variant = m->fusion_variant;
    st.nature = p->nature;
    st.tera_type = -1;
    st.female = p->fusion_gender_known && p->fusion_gender == 1;
    memcpy(st.ivs, p->ivs, 6);
    gc_learn_row rows[128];
    const int n = gc_species_level_moves(st.species, st.form, rows, 128);
    int w = 0;
    for (int i = n - 1; i >= 0 && w < 4; i--) {
        if (rows[i].level > p->level || rows[i].level < 1 || pr_moves[rows[i].move].unimplemented) continue;
        bool dup = false;
        for (int k = 0; k < w; k++) dup |= st.moves[k] == rows[i].move;
        if (!dup) st.moves[w++] = rows[i].move;
    }
    if (!w) st.moves[0] = MOVE_ID_TACKLE;
    /* its id from the port's own generator: the run's seeded rolls do not move */
    uint32_t id;
    do {
        id = 0;
        for (int i = 0; i < 4; i++) id = id << 8 | gc_stub_rand(run, 256);
    } while (!id || with_us(run, id));
    static gc_mon made;   /* 4 KB, off the 3DS stack */
    gc_mon_new_player_id(run, &made, &st, p->level, id);
    made.exp = gc_level_total_exp(p->level, sp ? sp->growth_rate : 0);
    made.luck = m->fusion_luck;
    made.pokeball = m->pokeball;
    made.met_wave = m->met_wave;
    made.met_level = m->met_level;
    made.met_biome = m->met_biome;
    /* of the moves the fusion shows, those it could learn itself; then the newest of its level moves */
    static learnset l;
    learnset_of(&made, &l);
    uint16_t moves[4] = {0};
    int k = 0;
    for (int i = 0; i < p->n_moves; i++) if (learns(&l, p->moves[i])) moves[k++] = p->moves[i];
    for (int i = 0; i < w && k < 4; i++) if (!in_moves(moves, k, st.moves[i])) moves[k++] = st.moves[i];
    made.b.n_moves = 0;
    memset(made.b.moves, 0, sizeof made.b.moves);
    for (int i = 0; i < k; i++) pr_set_original_move(&made.b, i, moves[i]);
    to_stored(&made, h);
    h->host = p->id;
    h->host_level = p->level;
}

/* ---- the two halves ---- */
static double hp_share(const gc_mon *m) { return m->b.stats[STAT_HP] > 0 ? (double)m->b.hp / m->b.stats[STAT_HP] : 0; }
static void set_hp_share(gc_mon *m, double share)
{
    const int max = m->b.stats[STAT_HP];
    int hp = (int)js_round(max * share);
    if (share > 0 && hp < 1) hp = 1;
    m->b.hp = hp > max ? max : hp;
}

/* the experience of the same level, and the same part of the way to the next, at another growth rate */
static double exp_at_rate(const gc_mon *m, int from, int to)
{
    if (from == to) return m->exp;
    const int l = m->b.level;
    const double a = gc_level_total_exp(l, from), b = gc_level_total_exp(l + 1, from), c = gc_level_total_exp(l, to), d = gc_level_total_exp(l + 1, to);
    double part = b > a ? (m->exp - a) / (b - a) : 0;
    part = part < 0 ? 0 : part > 1 ? 1 : part;
    double e = floor(c + part * (d - c));
    return e >= d && d > c ? d - 1 : e;
}
static int rate_of(int species) { const pr_species *sp = gc_species(species); return sp ? sp->growth_rate : 0; }

#define SWAP(T, x, y) do { const T t_ = (T)(x); (x) = (y); (y) = t_; } while (0)
static void swap_halves(gc_run *run, gc_mon *m, bool *other_passive)
{
    pr_pokemon *p = &m->b;
    const double share = hp_share(m);
    if (!p->fusion_gender_known) {
        const pr_species *fs = gc_species(p->fusion_species);
        p->fusion_gender = fs && fs->male_permille < 0 ? -1 : 0;
        p->fusion_gender_known = true;
    }
    if (p->fusion_ability_index < 0) p->fusion_ability_index = 0;
    m->exp = exp_at_rate(m, rate_of(p->species), rate_of(p->fusion_species));
    SWAP(uint16_t, p->species, p->fusion_species);
    SWAP(uint8_t, p->form, p->fusion_form);
    SWAP(int8_t, p->gender, p->fusion_gender);
    const uint8_t own = m->ability_index;
    m->ability_index = (uint8_t)p->fusion_ability_index;
    p->ability_index = p->fusion_ability_index;
    p->fusion_ability_index = (int8_t)own;
    SWAP(int16_t, p->custom_ability, p->fusion_custom_ability);
    for (int i = 0; i < 2; i++) SWAP(uint8_t, p->custom_types[i], p->fusion_custom_types[i]);
    SWAP(bool, p->shiny, m->fusion_shiny);
    SWAP(uint8_t, m->variant, m->fusion_variant);
    p->variant = m->variant;
    SWAP(int8_t, m->luck, m->fusion_luck);
    SWAP(bool, p->passive_flag, *other_passive);
    set_ability(m);
    gc_mon_recalc(run, m);
    set_hp_share(m, share);
}

/* The first Pokemon keeps no move only the second one could give it (lorenzo, 2026-12-25). It keeps what it had when they were fused and whatever it can
 * learn by itself: its level moves up to its level, its TMs, its egg moves. The place of any other move goes back to one it had; with none on record (a
 * fusion met as one, or made before this was kept) to the newest of its level moves. Its used TMs, which the Memory Mushroom offers again, are its own too */
static void own_moves(gc_mon *m, const gc_stored *h)
{
    static learnset l;
    pr_pokemon *p = &m->b;
    learnset_of(m, &l);

    int w = 0;
    for (int i = 0; i < m->n_used_tms; i++) if (in_moves(l.tms, l.n_tms, m->used_tms[i])) m->used_tms[w++] = m->used_tms[i];
    for (int i = w; i < m->n_used_tms; i++) m->used_tms[i] = 0;
    m->n_used_tms = (uint16_t)w;

    const int n = p->n_moves;
    uint16_t moves[4] = {0};
    uint8_t used[4] = {0};
    int8_t up[4] = {0};
    int16_t max[4] = {-1, -1, -1, -1};
    bool stays[4] = {false};
    for (int i = 0; i < n; i++) {
        const int mv = p->moves[i];
        if (!in_moves(h->host_moves, h->host_n_moves, mv) && !learns(&l, mv)) continue;
        stays[i] = true;
        moves[i] = (uint16_t)mv;
        used[i] = p->pp_used[i];
        up[i] = p->pp_up[i];
        max[i] = p->max_pp_override[i];
    }
    for (int i = 0; i < n; i++) {
        if (stays[i]) continue;
        /* the move that was in this place first, then the others it had */
        int from = -1;
        if (i < h->host_n_moves && !in_moves(moves, 4, h->host_moves[i])) from = i;
        for (int k = 0; k < h->host_n_moves && from < 0; k++) if (!in_moves(moves, 4, h->host_moves[k])) from = k;
        if (from >= 0) {
            moves[i] = h->host_moves[from];
            used[i] = h->host_pp_used[from];
            up[i] = h->host_pp_up[from];
            max[i] = h->host_max_pp_override[from];
        } else if (!h->host_n_moves) {
            for (int k = l.n_rows - 1; k >= 0 && !moves[i]; k--)
                if (l.rows[k].level >= 1 && !pr_moves[l.rows[k].move].unimplemented && !in_moves(moves, 4, l.rows[k].move)
                    && !in_moves(p->moves, n, l.rows[k].move)) moves[i] = l.rows[k].move;
        }
    }

    w = 0;
    memset(p->moves, 0, sizeof p->moves);
    memset(p->pp_used, 0, sizeof p->pp_used);
    memset(p->pp_up, 0, sizeof p->pp_up);
    for (int i = 0; i < 4; i++) p->max_pp_override[i] = -1;
    p->n_moves = 0;
    for (int i = 0; i < n; i++) {
        if (!moves[i]) continue;
        pr_set_original_move(p, w, moves[i]);
        p->pp_used[w] = used[i];
        p->pp_up[w] = up[i];
        p->max_pp_override[w] = max[i];
        w++;
    }
    if (!p->n_moves) pr_set_original_move(p, 0, MOVE_ID_TACKLE);
}

/* The second Pokemon's own of what the fusion knew (lorenzo, 2026-12-26: the Water Shuriken a Greninja learned inside one was gone after the unfuse): a move
 * it could learn, does not have yet and the first one did not bring. With the first one's moves not on record, only one the first could not learn */
static int carried_moves(const gc_mon *fused, const gc_mon *first, const gc_mon *second, const gc_stored *h, uint16_t out[4])
{
    static learnset of_second, of_first;
    learnset_of(second, &of_second);
    learnset_of(first, &of_first);
    int n = 0;
    for (int i = 0; i < fused->b.n_moves; i++) {
        const int mv = fused->b.moves[i];
        if (in_moves(second->b.moves, second->b.n_moves, mv) || !learns(&of_second, mv)) continue;
        if (h->host_n_moves ? in_moves(h->host_moves, h->host_n_moves, mv) : learns(&of_first, mv)) continue;
        out[n++] = (uint16_t)mv;
    }
    return n;
}

/* A carried TM stays one of its used ones, which the Memory Mushroom offers again */
static void carried_tms(const gc_mon *fused, gc_mon *second, const uint16_t *carried, int n)
{
    static uint16_t tms[PR_REWARD_MAX_TM_SET];
    const int n_tms = gc_mon_compatible_tms(second, tms, PR_REWARD_MAX_TM_SET);
    for (int i = 0; i < n; i++)
        if (in_moves(fused->used_tms, fused->n_used_tms, carried[i]) && in_moves(tms, n_tms, carried[i])
            && !in_moves(second->used_tms, second->n_used_tms, carried[i]) && second->n_used_tms < PR_TM_HISTORY_CAPACITY)
            second->used_tms[second->n_used_tms++] = carried[i];
}

/* A second one that goes straight to the PC has no screen to choose on: a carried move takes a free place, or that of a move the fusion had let go */
static void box_takes_moves(gc_mon *m, const uint16_t *fused, int n_fused, const uint16_t *carried, int n)
{
    pr_pokemon *p = &m->b;
    for (int i = 0; i < n; i++) {
        int slot = p->n_moves < 4 ? p->n_moves : -1;
        for (int k = 3; k >= 0 && slot < 0; k--) if (!in_moves(fused, n_fused, p->moves[k]) && !in_moves(carried, n, p->moves[k])) slot = k;
        for (int k = 3; k >= 0 && slot < 0; k--) if (!in_moves(carried, n, p->moves[k])) slot = k;
        if (slot >= 0) pr_set_original_move(p, slot, carried[i]);
    }
}

/* both Pokemon of the fused `m`, whose second half is `h` */
static void split(gc_run *run, const gc_mon *m, const gc_stored *h, gc_mon *first, gc_mon *second)
{
    const double share = hp_share(m);
    *first = *m;
    bool other_passive = h->passive_flag;
    if (h->reversed) swap_halves(run, first, &other_passive);
    pr_pokemon *p = &first->b;

    gc_stored s = *h;
    s.species = p->fusion_species;
    s.form = p->fusion_form;
    if (p->fusion_gender_known) s.gender = p->fusion_gender;
    s.ability_index = (uint8_t)(p->fusion_ability_index < 0 ? 0 : p->fusion_ability_index);
    s.custom_ability = p->fusion_custom_ability;
    memcpy(s.custom_types, p->fusion_custom_types, sizeof s.custom_types);
    s.shiny = first->fusion_shiny;
    s.variant = first->fusion_variant;
    s.luck = first->fusion_luck;
    s.passive_flag = other_passive;
    const int gained = p->level - h->host_level;
    if (gained > 0) {
        const int top = h->level > p->level ? h->level : p->level;
        s.level = h->level + gained < top ? h->level + gained : top;
    }
    if (s.level != h->level || rate_of(s.species) != rate_of(h->species)) s.exp = gc_level_total_exp(s.level, rate_of(s.species));

    p->fusion_species = 0;
    p->fusion_form = 0;
    p->fusion_ability_index = 0;
    p->fusion_gender = 0;
    p->fusion_gender_known = false;
    p->fusion_custom_ability = -1;
    p->fusion_custom_types[0] = p->fusion_custom_types[1] = 0;
    first->fusion_shiny = false;
    first->fusion_variant = 0;
    first->fusion_luck = 0;
    set_ability(first);
    gc_mon_recalc(run, first);
    set_hp_share(first, share);
    own_moves(first, h);

    gc_fm_from_stored(run, &s, second);
    set_hp_share(second, share);
    second->b.status = p->status;
    second->b.status_toxic_turns = p->status_toxic_turns;
    second->b.status_sleep_turns = p->status_sleep_turns;
    second->b.status_freeze_turns = p->status_freeze_turns;
}

/* the record of a fused member's second half, made now when it has none */
static bool known_half(gc_run *run, int member, gc_stored *h)
{
    if (!run->fm.on || member < 0 || member >= run->n_party || !run->party[member].b.fusion_species) return false;
    const gc_stored *k = half_of(run, run->party[member].b.id);
    if (k) *h = *k;
    else made_half(run, &run->party[member], h);
    return true;
}

bool gc_fusion_split_preview(gc_run *run, int member, gc_mon *first, gc_mon *second)
{
    static gc_stored h;
    const uint32_t rng = gc_int(run)->stub_rng;
    if (!known_half(run, member, &h)) return false;
    gc_int(run)->stub_rng = rng;
    split(run, &run->party[member], &h, first, second);
    return true;
}

bool gc_fusion_reverse_preview(gc_run *run, int member, gc_mon *out)
{
    static gc_stored h;
    const uint32_t rng = gc_int(run)->stub_rng;
    if (!known_half(run, member, &h)) return false;
    gc_int(run)->stub_rng = rng;
    *out = run->party[member];
    swap_halves(run, out, &h.passive_flag);
    return true;
}

/* ---- the party and the box ---- */
static int able(const gc_run *run, int without)
{
    int n = 0;
    for (int i = 0; i < run->n_party; i++) n += i != without && run->party[i].b.hp > 0;
    return n;
}
static int box_free(const gc_run *run)
{
    if (!gc_run_has_pc(run)) return -1;   /* NO_PC: as a full box, nothing goes in */
    for (int i = 0; i < GC_BOX_SLOTS; i++) if (!run->fm.box[i].species) return i;
    return -1;
}
int gc_box_count(const gc_run *run)
{
    int n = 0;
    for (int i = 0; i < GC_BOX_SLOTS; i++) n += run->fm.box[i].species != 0;
    return n;
}
bool gc_box_mon(gc_run *run, int slot, gc_mon *out)
{
    if (slot < 0 || slot >= GC_BOX_SLOTS || !run->fm.box[slot].species) return false;
    gc_fm_from_stored(run, &run->fm.box[slot], out);
    return true;
}
int gc_box_held_items(const gc_run *run, int slot, const gc_item **out, int max)
{
    if (slot < 0 || slot >= GC_BOX_SLOTS || !run->fm.box[slot].species) return 0;
    int n = 0;
    for (int i = 0; i < run->fm.n_items && n < max; i++) if (run->fm.items[i].pokemon_id == run->fm.box[slot].id) out[n++] = &run->fm.items[i];
    return n;
}

static int count_items(const gc_item *it, int n, uint32_t id) { int c = 0; for (int i = 0; i < n; i++) c += it[i].pokemon_id == id; return c; }
static void items_to_box(gc_run *run, uint32_t id)
{
    for (int i = 0; i < run->n_items;) {
        if (run->items[i].pokemon_id != id) { i++; continue; }
        gc_item it = run->items[i];
        it.virtual_stack = 0;
        run->fm.items[run->fm.n_items++] = it;
        gc_item_remove_at(run, i);
    }
}
static void box_items_out(gc_run *run, uint32_t id, bool keep)
{
    int w = 0;
    for (int i = 0; i < run->fm.n_items; i++) {
        if (run->fm.items[i].pokemon_id != id) run->fm.items[w++] = run->fm.items[i];
        else if (keep) run->items[run->n_items++] = run->fm.items[i];
    }
    memset(&run->fm.items[w], 0, sizeof run->fm.items[0] * (size_t)(run->fm.n_items - w));
    run->fm.n_items = w;
}
static bool box_takes_items(const gc_run *run, uint32_t id) { return run->fm.n_items + count_items(run->items, run->n_items, id) <= GC_BOX_ITEMS; }

/* `m` into an empty box place, healed, with its items */
static void put_in_box(gc_run *run, const gc_mon *m, int slot)
{
    gc_stored *s = &run->fm.box[slot];
    to_stored(m, s);
    memset(s->pp_used, 0, sizeof s->pp_used);
    items_to_box(run, m->b.id);
}

/* Whether the box has a place for one more, with the items the party's `id` holds and `extra` others */
bool gc_fm_box_room(const gc_run *run, uint32_t id, int extra)
{
    return run->fm.on && box_free(run) >= 0 && run->fm.n_items + count_items(run->items, run->n_items, id) + extra <= GC_BOX_ITEMS;
}
void gc_fm_box_put(gc_run *run, const gc_mon *m) { put_in_box(run, m, box_free(run)); }

static void refresh(gc_run *run)
{
    run->bt.n_party[0] = (uint8_t)run->n_party;
    for (int k = 0; k < run->n_party; k++) run->bt.party[0][k] = &run->party[run->party_order[k]].b;
    gc_me_update_modifiers(run);
}
static void remove_member(gc_run *run, int idx)
{
    int field_at[2];
    gc_fusion_field_at(run, field_at);
    gc_party_remove(run, idx);
    gc_fusion_party_changed(run, field_at, idx);
}
/* `m` at storage index `at` (the member there has left; the battle's field no longer holds it), or at the end of the party */
static int put_in_party(gc_run *run, const gc_mon *m, int at)
{
    if (at < 0) {
        at = run->n_party++;
        run->party_order[at] = (int8_t)at;
    } else for (int f = 0; f < 2; f++) if (run->bt.field[f] == &run->party[at].b) run->bt.field[f] = NULL;
    run->party[at] = *m;
    return at;
}
static void hp_event(gc_run *run, int idx)
{
    gc_event *ev = gc_ev_new(run, GC_EV_HP);
    if (ev) { ev->a = 0; ev->b = idx; ev->c = run->party[idx].b.hp; }
}
static void say_goodbye(gc_run *run, const gc_mon *m)
{
    gc_ev_msg(run, gc_release_key(run), 1, pr_arg_pokemon_name(&run->bt, "pokemonName", &m->b));
}

static bool do_split(gc_run *run, const gc_choice *c, const char **why, bool *moves)
{
    static gc_mon first, second, gone;
    static gc_stored h;
    const int a = c->a, b = c->b;
    const uint32_t rng = gc_int(run)->stub_rng;
    if (!known_half(run, a, &h)) { *why = "not a fusion"; return false; }
#define REFUSE(text) do { gc_int(run)->stub_rng = rng; *why = text; return false; } while (0)
    if (b < GC_SPLIT_SECOND || b >= run->n_party) REFUSE("no such member");
    if (c->c != GC_LEAVE_RELEASE && c->c != GC_LEAVE_PC) REFUSE("release it or send it to the PC");
    if (b == GC_SPLIT_NOBODY && run->n_party >= 6) REFUSE("the party is full");
    const bool fights = run->party[a].b.hp > 0;
    /* one that can fight stays: the two have the fusion's share of HP each */
    if (!(able(run, a) - (b >= 0 && b != a && run->party[b].b.hp > 0) + (fights ? b == GC_SPLIT_NOBODY || (b >= 0 && b != a) ? 2 : 1 : 0)))
        REFUSE("partyUiHandler:noEnergy");
    const int slot = box_free(run);
    if (b != GC_SPLIT_NOBODY && c->c == GC_LEAVE_PC && (slot < 0 || (b >= 0 && !box_takes_items(run, run->party[b].b.id)))) REFUSE("the PC is full");
    /* No Reviving: the PC gives back at full HP, so it takes no fainted Pokemon */
    if (b != GC_SPLIT_NOBODY && c->c == GC_LEAVE_PC && gc_run_no_revive(run) && (b == GC_SPLIT_SECOND ? !fights : run->party[b].b.hp <= 0))
        REFUSE("partyUiHandler:noEnergy");

    split(run, &run->party[a], &h, &first, &second);
    uint16_t carried[4], fused[4];
    const int n_carried = carried_moves(&run->party[a], &first, &second, &h, carried), n_fused = run->party[a].b.n_moves;
    carried_tms(&run->party[a], &second, carried, n_carried);
    memcpy(fused, run->party[a].b.moves, sizeof fused);
    drop_half(run, run->party[a].b.id);
    run->party[a] = first;
    int at = -1;
    if (b == GC_SPLIT_NOBODY) at = put_in_party(run, &second, -1);
    else {
        gone = b == GC_SPLIT_SECOND ? second : run->party[b];
        if (c->c == GC_LEAVE_PC) {
            if (b == GC_SPLIT_SECOND) box_takes_moves(&gone, fused, n_fused, carried, n_carried);
            put_in_box(run, &gone, slot);
        }
        else {
            say_goodbye(run, &gone);
            gc_items_drop_held_of(run, gone.b.id);
            drop_half(run, gone.b.id);
        }
        if (b >= 0) at = put_in_party(run, &second, b);
    }
    refresh(run);
    if (b != a) hp_event(run, a);
    if (at < 0) return true;
    hp_event(run, at);
    /* the moves it takes with it from the fusion, then those of the levels it went up by inside it */
    uint16_t mv[64], up[64];
    int n = n_carried;
    memcpy(mv, carried, sizeof carried);
    if (second.b.level > h.level) {
        const int k = gc_level_up_moves(&run->party[at], h.level + 1, up, 64);
        /* a queue level holds GC_RQ_CAP phases, the screen that comes back one of them: after a long fusion the newest moves are offered (the Memory
         * Mushroom has the others) */
        const int room = GC_RQ_CAP - 1 - n_carried;
        for (int i = k > room ? k - room : 0; i < k; i++) if (!in_moves(carried, n_carried, up[i])) mv[n++] = up[i];
    }
    for (int i = 0; i < n; i++) gc_rq_unshift(run, gc_rp(RP_LEARN_MOVE, at, mv[i], 0));
    *moves = n > 0;
    return true;
#undef REFUSE
}

static bool do_reverse(gc_run *run, int a, const char **why)
{
    static gc_stored h;
    if (!known_half(run, a, &h)) { *why = "not a fusion"; return false; }
    gc_mon *m = &run->party[a];
    swap_halves(run, m, &h.passive_flag);
    h.reversed = !h.reversed;
    gc_stored *k = new_half(run, m->b.id);
    if (k) *k = h;
    refresh(run);
    hp_event(run, a);
    return true;
}

bool gc_fm_choose(gc_run *run, const gc_choice *c, const char **why, bool *ok, bool *moves)
{
    if (c->kind != GC_CH_FUSE && c->kind != GC_CH_SPLIT && c->kind != GC_CH_REVERSE) return false;
    *ok = *moves = false;
    if (!run->fm.on) { *why = "not in this mode"; return true; }
    if (c->kind == GC_CH_FUSE) *ok = *moves = gc_fusion_scene_apply(run, NULL, c->a, c->b, why) == GC_APPLY_DONE;
    else if (c->kind == GC_CH_SPLIT) *ok = do_split(run, c, why, moves);
    else *ok = do_reverse(run, c->a, why);
    return true;
}

/* ---- the PC ---- */
bool gc_fm_pc_start(gc_run *run)
{
    gc_screen *s = &run->screen;
    memset(s, 0, sizeof *s);
    s->kind = GC_SCREEN_PC;
    s->can_skip = true;
    return false;
}

static bool pc_do(gc_run *run, const gc_choice *c, const char **why)
{
    static gc_mon out, in;
    gc_stored *box = run->fm.box;
    const bool party_a = c->a >= 0 && c->a < run->n_party, box_a = c->a >= 0 && c->a < GC_BOX_SLOTS, box_b = c->b >= 0 && c->b < GC_BOX_SLOTS;
    switch (c->kind) {
    case GC_CH_PC_DEPOSIT: {
        const int slot = c->b == -1 ? box_free(run) : c->b;
        if (!party_a) { *why = "no such member"; return false; }
        if (slot < 0 || slot >= GC_BOX_SLOTS || box[slot].species) { *why = c->b == -1 ? "the PC is full" : "that place is taken"; return false; }
        if (!able(run, c->a) || (gc_run_no_revive(run) && run->party[c->a].b.hp <= 0)) { *why = "partyUiHandler:noEnergy"; return false; }
        if (!box_takes_items(run, run->party[c->a].b.id)) { *why = "the PC is full"; return false; }
        out = run->party[c->a];
        put_in_box(run, &out, slot);
        remove_member(run, c->a);
        break;
    }
    case GC_CH_PC_WITHDRAW:
        if (!box_a || !box[c->a].species) { *why = "nothing in that place"; return false; }
        if (run->n_party >= 6) { *why = "the party is full"; return false; }
        if (run->n_items + count_items(run->fm.items, run->fm.n_items, box[c->a].id) > PR_MAX_MODIFIERS) { *why = "too many items"; return false; }
        gc_fm_from_stored(run, &box[c->a], &in);
        memset(&box[c->a], 0, sizeof box[0]);
        box_items_out(run, in.b.id, true);
        put_in_party(run, &in, -1);
        break;
    case GC_CH_PC_SWAP: {
        if (!party_a || !box_b || !box[c->b].species) { *why = "nothing in that place"; return false; }
        if (gc_run_no_revive(run) && run->party[c->a].b.hp <= 0) { *why = "partyUiHandler:noEnergy"; return false; }
        out = run->party[c->a];
        const int gives = count_items(run->items, run->n_items, out.b.id), takes = count_items(run->fm.items, run->fm.n_items, box[c->b].id);
        if (run->fm.n_items + gives > GC_BOX_ITEMS || run->n_items - gives + takes > PR_MAX_MODIFIERS) { *why = "too many items"; return false; }
        gc_fm_from_stored(run, &box[c->b], &in);
        put_in_box(run, &out, c->b);
        box_items_out(run, in.b.id, true);
        put_in_party(run, &in, c->a);
        break;
    }
    case GC_CH_PC_MOVE: {
        if (!box_a || !box_b || !box[c->a].species) { *why = "nothing in that place"; return false; }
        static gc_stored t;
        t = box[c->a];
        box[c->a] = box[c->b];
        box[c->b] = t;
        return true;
    }
    case GC_CH_PC_RELEASE:
        if (!box_a || !box[c->a].species) { *why = "nothing in that place"; return false; }
        gc_fm_from_stored(run, &box[c->a], &out);
        say_goodbye(run, &out);
        box_items_out(run, out.b.id, false);
        drop_half(run, out.b.id);
        memset(&box[c->a], 0, sizeof box[0]);
        return true;
    default:
        *why = "not a choice of the PC";
        return false;
    }
    refresh(run);
    /* the box is healed: a Pokemon that comes out of it is at the maximum its items give it */
    for (int i = 0; i < run->n_party; i++) if (c->kind != GC_CH_PC_DEPOSIT && run->party[i].b.id == in.b.id) {
        run->party[i].b.hp = run->party[i].b.stats[STAT_HP];
        hp_event(run, i);
    }
    return true;
}

bool gc_fm_pc_choose(gc_run *run, const gc_choice *c, const char **why, bool *ok)
{
    bool moves = false;
    if (c->kind == GC_CH_SKIP) { *ok = true; return true; }
    if (gc_fm_choose(run, c, why, ok, &moves)) {
        if (!*ok || !moves) return false;
        gc_rq_unshift(run, gc_rp(RP_PC, 0, 0, 0));   /* after the moves */
        return true;
    }
    *ok = pc_do(run, c, why);
    return false;
}

static gc_fusion_art_fn fusion_art;
void gc_set_fusion_art(gc_fusion_art_fn fn) { fusion_art = fn; }

/* (all zero unless gc_run_set_fusion_mods or a load set them) */
bool gc_fm_mod(const gc_run *run, int mod) { return run->fm.mods[mod] != 0; }

bool gc_fm_mod_shared(int mod)
{
    return mod == GC_FM_NO_REVIVING || mod == GC_FM_HARD || mod == GC_FM_RANDOM_WILD || mod == GC_FM_WILD_DEGREE || mod == GC_FM_WILD_LEGENDS;
}

bool gc_run_has_pc(const gc_run *run) { return run->fm.on && !gc_fm_mod(run, GC_FM_NO_PC); }
bool gc_run_no_cost_limit(const gc_run *run) { return gc_fm_mod(run, GC_FM_NO_COST_LIMIT) && !gc_fm_mod(run, GC_FM_HARD); }

bool gc_run_no_revive(const gc_run *run)
{
    return gc_fm_mod(run, GC_FM_NO_REVIVING)
        || (run->run.has_challenges && (run->run.challenge_flags & (1u << CHALLENGES_HARDCORE)));
}

int gc_fm_trainer_level(const gc_run *run, int level)
{
    return gc_fm_mod(run, GC_FM_HARD) ? (level * 11 + 9) / 10 : level;   /* ceil(level * 1.1) */
}

#define ART_TRIES 100   /* a first species few pictures have gets this many draws of a second one */

void gc_fm_fix_fusion(const gc_run *run, pr_run *r, const pr_enemy_gen_ctx *ec, int species, pr_enemy_gen *g)
{
    if (!gc_fm_mod(run, ec->trainer_slot ? GC_FM_TRAINER_CUSTOM : GC_FM_WILD_CUSTOM) || !fusion_art || g->fusion_species <= 0) return;
    pr_enemy_gen_ctx c = *ec;
    c.species = species;
    for (int i = 0; i < ART_TRIES; i++) {
        if (fusion_art(species, g->form, g->fusion_species, g->fusion_form)) return;
        if (pr_run_generate_fusion(r, &c, g) < 0) break;
    }
    if (!fusion_art(species, g->form, g->fusion_species, g->fusion_form)) g->fusion_species = -1;
    /* the constructor rolled the Tera type from the first pair's types: it stays one of the Pokemon's own */
    int8_t types[2];
    const int n = pr_run_enemy_types(g, species, types);
    if (n > 0 && g->tera_type != types[0] && (n < 2 || g->tera_type != types[1])) g->tera_type = types[0];
}

int gc_fm_mod_max(int mod) { return mod == GC_FM_WILD_DEGREE ? GC_FM_DEGREE_MAX : mod == GC_FM_RETIRED_1 || mod == GC_FM_RETIRED_2 ? 0 : 1; }

bool gc_run_set_fusion_mods(gc_run *run, const uint8_t mods[GC_FM_MOD_COUNT], const char **why)
{
    const char *dummy;
    if (!why) why = &dummy;
    if (!run->fm.on && run->run.mode != GAME_MODES_CLASSIC) { *why = "not a Classic run"; return false; }
    if (run->screen.kind != GC_SCREEN_STARTERS) { *why = "not on the starter screen"; return false; }
    for (int i = 0; i < GC_FM_MOD_COUNT; i++)
        if (!run->fm.on && mods[i] && !gc_fm_mod_shared(i)) { *why = "a modifier of Classic (Fusion) only"; return false; }
    for (int i = 0; i < GC_FM_MOD_COUNT; i++)
        if (mods[i] > gc_fm_mod_max(i)) { *why = "not a value of the modifier"; return false; }
    if (mods[GC_FM_RANDOM_WILD] && !mods[GC_FM_WILD_DEGREE]) {
        *why = "a randomizer needs its degree";
        return false;
    }
    memcpy(run->fm.mods, mods, GC_FM_MOD_COUNT);
    if (!mods[GC_FM_RANDOM_WILD]) run->fm.mods[GC_FM_WILD_DEGREE] = run->fm.mods[GC_FM_WILD_LEGENDS] = 0;
    if (mods[GC_FM_HARD]) run->fm.mods[GC_FM_NO_COST_LIMIT] = 0;
    return true;
}

/* ---- the wild randomizer ---- */
static bool legendary_class(const pr_species_gen *g) { return g->sub_legendary || g->legendary || g->mythical; }

/* what `from` may turn into, and how far its base stat total is from it; -1 = not a candidate */
static int distance(const pr_species_gen *c, int total, bool legendary, bool any)
{
    if (!c->catchable) return -1;
    if (legendary ? !legendary_class(c) : !any && legendary_class(c)) return -1;
    const pr_form *f = gc_form(c->id, 0);
    return f ? abs((int)f->base_total - total) : -1;
}

/* Infinite Fusion's pick for the wild (randomizer.rb get_randomized_bst_hash): a species whose base stat total is within the degree of the replaced
 * one's, the range widening until there is one. It depends on the run's seed and the species only, so it draws nothing from the run and is the same
 * again after a load */
int gc_fm_random_species(const gc_run *run, int species)
{
    const pr_species_gen *from = gc_species_gen(species);
    const pr_form *form = gc_form(species, 0);
    if (!from || !form) return species;
    const int total = form->base_total;
    const bool legendary = legendary_class(from), any = run->fm.mods[GC_FM_WILD_LEGENDS];
    const int degree = GC_FM_DEGREE_STEP * run->fm.mods[GC_FM_WILD_DEGREE];
    int nearest = -1;
    for (int i = 0; i < pr_species_gen_count; i++) {
        const int d = distance(&pr_species_gens[i], total, legendary, any);
        if (d >= 0 && (nearest < 0 || d < nearest)) nearest = d;
    }
    if (nearest < 0) return species;
    /* the total must be inside the range, not at its edge (Infinite Fusion's rule) */
    const int range = nearest + 1 > degree ? nearest + 1 : degree, limit = range - 1;
    static uint16_t list[1600];
    int n = 0;
    for (int i = 0; i < pr_species_gen_count && n < (int)(sizeof list / sizeof list[0]); i++) {
        const int d = distance(&pr_species_gens[i], total, legendary, any);
        if (d >= 0 && d <= limit) list[n++] = pr_species_gens[i].id;
    }
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < run->run.seed.len && i < sizeof run->run.seed.u / sizeof run->run.seed.u[0]; i++) h = (h ^ (uint32_t)run->run.seed.u[i]) * 16777619u;
    const uint32_t key[3] = {(uint32_t)species, 0, 0};   /* (the zeros keep the picks of a run already going) */
    for (int i = 0; i < 3; i++) h = (h ^ key[i]) * 16777619u;
    h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
    return list[h % (uint32_t)n];
}

bool gc_run_set_fusion_mode(gc_run *run, const char **why)
{
    const char *dummy;
    if (!why) why = &dummy;
    if (run->run.mode != GAME_MODES_CLASSIC) { *why = "not a Classic run"; return false; }
    if (run->screen.kind != GC_SCREEN_STARTERS) { *why = "not on the starter screen"; return false; }
    memset(&run->fm, 0, sizeof run->fm);
    run->fm.on = true;
    return true;
}
