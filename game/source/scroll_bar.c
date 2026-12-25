/* The thin scroll bar (see scroll_bar.h). */
#include "scroll_bar.h"

#include "rr.h"
#include "ui_widgets.h"

#define HANDLE_FOOT 2.0f /* the handle's darker last rows */

void scroll_bar_draw(float x, float y, float h, float first, int visible, int total) {
  if (total <= visible) return;
  const rr_frame* f = img_frame("images/ui/scroll_bar", NULL);
  if (f) rr_nineslice(f, x, y, SCROLL_BAR_W, h, 2);
  else rr_rect(x, y, SCROLL_BAR_W, h, RR_RGBA(0x30, 0x30, 0x30, 255));
  const float body_h = (h - 1.0f - HANDLE_FOOT) * visible / (float)total;
  const float top = 1.0f + ((h - 1.0f - HANDLE_FOOT) / (float)total) * first;
  rr_rect(x + 1, y + top, SCROLL_BAR_W - 2, body_h, RR_RGBA(0xaa, 0xaa, 0xaa, 255));
  rr_rect(x + 1, y + top + body_h, SCROLL_BAR_W - 2, HANDLE_FOOT, RR_RGBA(0x70, 0x70, 0x70, 255));
}
