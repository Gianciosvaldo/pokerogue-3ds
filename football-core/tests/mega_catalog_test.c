#include "gc/football.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* The Mega Stone catalog the live career and shop read (game-core's gc_football_mega_*): which stone fits which member, what it turns the holder into, no repeat offer, and that
 * every species with a stone maps back to its own Mega form. (Moved out of the retired six-player mode's mega_test; its purchase, selection and match-stat steps ran through the
 * six-player season, and the live ones are in mega_career_test and mega_split_test.) */
static gc_run roster;
static const pr_form *base(unsigned species)
{
    for (unsigned i=0;i<PR_FORM_COUNT;++i)
        if (pr_forms[i].species==species && !pr_forms[i].form_index) return &pr_forms[i];
    return NULL;
}
static void setup(void)
{
    gc_football_new(&roster,NULL,"mega-catalog",123);
    gc_starter team[2]={{.species=SPECIES_ID_MAWILE,.tera_type=-1},{.species=SPECIES_ID_BULBASAUR,.tera_type=-1}};
    assert(gc_football_draft(&roster,team,2,NULL));
}
int main(void)
{
    setup();
    assert(!gc_football_give_mega(&roster,0,FORM_CHANGE_ITEM_CHARIZARDITE_X)); /* a stone that is not this member's */
    int stone=gc_football_mega_item(&roster,0);assert(stone>=0);
    assert(gc_football_give_mega(&roster,0,stone));
    assert(gc_football_mega_item(&roster,0)==-1); /* No duplicate shop offer. */
    const pr_form *mega=gc_football_owned_mega(&roster,0);assert(mega && !strcmp(mega->form_key,"mega"));
    /* Alternate stone identity resolves the actual target, never guessed form 1. */
    for (unsigned y=0;y<2;++y) {
        setup();roster.party[0].b.species=SPECIES_ID_CHARIZARD;roster.n_items=0;
        int item=y ? FORM_CHANGE_ITEM_CHARIZARDITE_Y : FORM_CHANGE_ITEM_CHARIZARDITE_X;
        assert(gc_football_give_mega(&roster,0,item));
        mega=gc_football_owned_mega(&roster,0);assert(mega);
        assert(!strcmp(mega->form_key,y ? "mega-y" : "mega-x"));
        roster.party[0].b.form=mega->form_index;
        assert(!gc_football_owned_mega(&roster,0)); /* Already transformed cannot retrigger. */
    }
    /* Walk every generated species to catch missing reverse-key mappings. */
    unsigned supported=0;
    setup();
    for (unsigned i=0;i<PR_SPECIES_COUNT;++i) {
        unsigned species=pr_species_table[i].id;
        if (!base(species)) continue;
        roster.party[0].b.species=(uint16_t)species;roster.party[0].b.form=0;roster.n_items=0;
        stone=gc_football_mega_item(&roster,0);
        if (stone<0) continue;
        assert(gc_football_give_mega(&roster,0,stone));
        mega=gc_football_owned_mega(&roster,0);
        assert(mega && mega->species==species && !strncmp(mega->form_key,"mega",4));++supported;
    }
    assert(supported>=40);
    puts("football mega catalog: wrong stone refused, no repeat offer, X/Y identity and the species walk passed");
}
