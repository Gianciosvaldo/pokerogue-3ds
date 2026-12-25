/*
 * scroll_bar: upstream's ScrollBar as the Pokedex list draws it, a thin track with the part in view as its handle.
 */
#ifndef GM_SCROLL_BAR_H
#define GM_SCROLL_BAR_H

#ifdef __cplusplus
extern "C" {
#endif

#define SCROLL_BAR_W 4

/* Draws it at (x, y), h tall, in the current space: `first` items are above the view (a fraction while a list eases), `visible` of `total`
 * are in it. Draws nothing when everything fits. */
void scroll_bar_draw(float x, float y, float h, float first, int visible, int total);

#ifdef __cplusplus
}
#endif
#endif
