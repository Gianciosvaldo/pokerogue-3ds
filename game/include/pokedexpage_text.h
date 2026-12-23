/*
 * The texts of the Pokedex species page's biome and evolution lists, built as upstream builds them from the locale: the rows, and the condition shown under
 * an evolution (SpeciesFormEvolution.description) and under a form change (its trigger's description).
 */
#ifndef GM_POKEDEXPAGE_TEXT_H
#define GM_POKEDEXPAGE_TEXT_H
#include "egsummary_feed.h" /* esf_i18n: the locale */
#include "pokedexpage_model.h"
#ifdef __cplusplus
extern "C" {
#endif
/* evo: an index in gc_evo_data (a PDE_PREVO / PDE_EVO entry's ref). Upstream breaks a long one into lines ('\n'). */
void pdt_evolution_text(int evo, const esf_i18n* i18n, char* out, int n);
/* The row of a PDE_BIOME entry: "Biome - Tier (Day, Night)". */
void pdt_biome_label(const pdp_entry* e, const esf_i18n* i18n, char* out, int n);
/* The row of a PDE_PREVO / PDE_EVO / PDE_FORM entry: the species' or the form's name. */
void pdt_species_label(const pdp_entry* e, const esf_i18n* i18n, char* out, int n);
/* change: an index in gm_pdf_changes (a PDE_FORM entry's ref). */
void pdt_form_text(int change, const esf_i18n* i18n, char* out, int n);
/* A ribbon by its bit (pdp_ribbons): the key of its description ("ribbons:<key>") and its icon's frame in the items atlas. */
const char* pdt_ribbon_key(int bit);
const char* pdt_ribbon_icon(int bit);
#ifdef __cplusplus
}
#endif
#endif
