/*
 * fusion_design_screen: the picker for a fusion's Infinite Fusion picture (fusion_design.h), after a fusion and from the party menu's Design option.
 * A shiny, Mega, Primal or Gigantamax fusion has PokeRogue's own sprite as its first choice. An overlay on the bottom screen: one design at a time, Left / Right (or a tap beside it) for the next, A keeps it, B leaves it as it was.
 */
#ifndef GM_FUSION_DESIGN_SCREEN_H
#define GM_FUSION_DESIGN_SCREEN_H

#include <stdbool.h>
#include "menus.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Opens on the design in use. on_done runs once, after the overlay has popped itself; `changed`: another design was chosen (it is saved, and the pair's
 * sprites on the field are already the new ones). False, and nothing is opened, when there are fewer than two to choose from (fdes_has_choice). */
bool fusion_design_open(const menu_mon* m, void (*on_done)(bool changed, void* arg), void* arg);

#ifdef __cplusplus
}
#endif
#endif
