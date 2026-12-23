/*
 * fusion_design_screen: the picker for a fusion's Infinite Fusion picture (fusion_design.h), after a fusion and from the party menu's Design option.
 * An overlay on the bottom screen: one design at a time, Left / Right (or a tap beside it) for the next, A keeps it, B leaves it as it was.
 */
#ifndef GM_FUSION_DESIGN_SCREEN_H
#define GM_FUSION_DESIGN_SCREEN_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opens on the design in use. on_done runs once, after the overlay has popped itself; `changed`: another design was chosen (it is saved, and the pair's
 * sprites on the field are already the new ones). False, and nothing is opened, when the pair has fewer than two designs. */
bool fusion_design_open(uint16_t head, uint16_t body, void (*on_done)(bool changed, void* arg), void* arg);

#ifdef __cplusplus
}
#endif
#endif
