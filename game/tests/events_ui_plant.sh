#!/bin/sh
# The title screen's events (source/events_view.c, source/title_screen.c): show events_view_test and title_events_test can fail. Each plant changes ONE line
# of a copy of a source file, rebuilds the tests with it and runs them; every copy must fail (a non-zero exit of either test: its own check, or the sanitizers').
# Left out as equivalent on the shipped table: a pick of -1 never matches a row's index; an empty table with a good clock (the shipped one has 13);
# names with multi-byte letters (none); the tap's layout using the picked row (it only matters when the list scrolls); a one-event table (the shipped one has 13); the "^N / vN more" hint (13 events always fit, so no scroll is ever on show here; ev_panel_layout is checked by events_view_test).
# Usage: tests/events_ui_plant.sh   (from any folder)
#   DRY=1   only check that every plant applies (one changed line), no build
#   ONLY=<regex>   only the plants whose name matches
#   CONT=1   go on past a copy that does not build (for writing plants)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${WORK:-/tmp/events-ui-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
cd "$HERE"
plant() {   # plant FILE NAME SED-EXPRESSION
  F=$1; NAME=$2; EXPR=$3
  if [ -n "$ONLY" ] && ! echo "$NAME" | grep -Eq "$ONLY"; then return 0; fi
  cp "$HERE/../source/$F" "$WORK/$F"
  sed -i "$EXPR" "$WORK/$F"
  n=$(diff "$HERE/../source/$F" "$WORK/$F" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  if [ -n "$DRY" ]; then echo "$NAME: applies"; return 0; fi
  if [ "$F" = events_view.c ]; then VIEW="$WORK/$F"; TITLE="$HERE/../source/title_screen.c"; else VIEW="$HERE/../source/events_view.c"; TITLE="$WORK/$F"; fi
  st=0
  if [ "$F" = events_view.c ]; then
    make -s -C "$HERE" EVV_VIEW="$VIEW" EVV_OUT="$WORK/v" "$WORK/v" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build (view test)"; [ -n "$CONT" ] && return 0; exit 2; }
    timeout 300 "$WORK/v" >"$WORK/out.txt" 2>&1 || st=$?
  fi
  if [ "$st" = 0 ]; then
    make -s -C "$HERE" TEV_VIEW="$VIEW" TEV_TITLE="$TITLE" TEV_OUT="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build (title test)"; [ -n "$CONT" ] && return 0; exit 2; }
    timeout 300 "$WORK/t" >"$WORK/out.txt" 2>&1 || st=$?
  fi
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt" | cut -c1-110)"
  total=$((total + 1))
  [ "$st" != 0 ] || fails=$((fails + 1))
  rm -f "$WORK/v" "$WORK/t"
}
V=events_view.c
S=title_screen.c
# durations and words
plant $V left-no-roundup        's|const int64_t m = (secs + 59) / 60;|const int64_t m = secs / 60;|'
plant $V left-hour-limit        's|  if (m >= 60) {|  if (m > 60) {|'
plant $V left-minutes-shown     's|if (m % 60) snprintf(out, n, "%d h %d min", (int)(m / 60), (int)(m % 60));|if (m % 60) snprintf(out, n, "%d h %d min", (int)(m / 60), (int)(m / 60));|'
plant $V sched-all-day-start    's|const bool all_day = s->start_minute == 0 \&\& s->length_minutes == 1440u;|const bool all_day = s->length_minutes == 1440u;|'
plant $V sched-all-day-length   's|const bool all_day = s->start_minute == 0 \&\& s->length_minutes == 1440u;|const bool all_day = s->start_minute == 0 \&\& s->length_minutes >= 1440u;|'
plant $V sched-always-limit     's|if (!all_day \&\& s->length_minutes >= s->period_days \* 1440u) {|if (!all_day \&\& s->length_minutes > s->period_days * 1440u) {|'
plant $V sched-period-one       's|if (s->period_days <= 1) snprintf(often|if (s->period_days < 1) snprintf(often|'
plant $V sched-end-no-wrap      's|const unsigned end = (s->start_minute + s->length_minutes) % 1440u;|const unsigned end = (s->start_minute + s->length_minutes);|'
plant $V sched-span-limit       's|else if (s->length_minutes < 1440u) snprintf(span|else if (s->length_minutes <= 1440u) snprintf(span|'
plant $V sched-hour-multiple    's|else if (s->length_minutes % 60u == 0) snprintf|else if (s->length_minutes % 30u == 0) snprintf|'
plant $V when-on-shows-open     's|    ev_left(r->secs, out, n);|    snprintf(out, n, "today %02d:%02d", r->start_hour, r->start_minute);|'
plant $V when-tomorrow-word     's|r->day_offset == 0 ? "today" : r->day_offset == 1 ? "tomorrow" : "", r->day_offset <= 1 ? " " : "",|r->day_offset == 0 ? "today" : r->day_offset == 1 ? "today" : "", r->day_offset <= 1 ? " " : "",|'
plant $V when-later-offset-one  '/^void ev_when/,/^}/s/r->group == EV_NEXT || r->day_offset <= 1/r->group == EV_NEXT/'
plant $V when-days-count        's|    snprintf(out, n, "in %d days", r->day_offset);|    snprintf(out, n, "in %d days", r->day_offset + 1);|'
plant $V status-closes-at       's|"On now: closes at %02d:%02d, in %s", r->end_hour, r->end_minute, left);|"On now: closes at %02d:%02d, in %s", r->end_minute, r->end_hour, left);|'
plant $V status-opens-day       's|r->day_offset == 0 ? "today" : "tomorrow", r->start_hour, r->start_minute,|r->day_offset == 1 ? "today" : "tomorrow", r->start_hour, r->start_minute,|'
plant $V status-next-in         's|r->group == EV_NEXT ? ", in " : "", r->group == EV_NEXT ? left : "");|r->group == EV_NEXT ? "" : ", in ", r->group == EV_NEXT ? left : "");|'
plant $V status-later-days      's|"Opens in %d days, at %02d:%02d", r->day_offset, r->start_hour, r->start_minute);|"Opens in %d days, at %02d:%02d", r->day_offset, r->start_minute, r->start_hour);|'
# the rows
plant $V fill-idx-dropped       's|^  r->idx = idx;|  r->idx = 0;|'
plant $V fill-period-dropped    's|^  r->period = e->when.period_days;|  r->period = 1;|'
plant $V fill-end-hour          's|^  r->end_hour = (int)(end_s % 86400 / 3600);|  r->end_hour = (int)(end_s % 86400 / 3600) + 1;|'
plant $V fill-end-minute        's|^  r->end_minute = (int)(end_s % 3600 / 60);|  r->end_minute = (int)(end_s % 3600 / 61);|'
plant $V fill-day-offset        's|r->day_offset = (int)(start_s / 86400 - (start_s - secs) / 86400);|r->day_offset = (int)(start_s / 86400 - (start_s - secs) / 86401);|'
plant $V fill-start-hour        's|r->start_hour = (int)(start_s % 86400 / 3600);|r->start_hour = (int)(start_s % 86400 / 3601);|'
plant $V fill-start-minute      's|r->start_minute = (int)(start_s % 3600 / 60);|r->start_minute = (int)(start_s % 3600 / 61);|'
plant $V fill-sched-dropped     's|^  ev_schedule_text(&e->when, r->sched, sizeof r->sched);|  r->sched[0] = 0;|'
plant $V sort-group             's|  if (a->group != b->group) return a->group < b->group;|  if (a->group != b->group) return a->group > b->group;|'
plant $V sort-secs              's|  if (a->secs != b->secs) return a->secs < b->secs;|  if (a->secs != b->secs) return a->secs > b->secs;|'
plant $V sort-rarer-last        's|  if (a->period != b->period) return a->period > b->period;|  if (a->period != b->period) return a->period < b->period;|'
plant $V sort-no-rarer          's|  if (a->period != b->period) return a->period > b->period;|  if (a->period != b->period) return a->idx < b->idx;|'
plant $V sort-table-order       's|  return a->idx < b->idx;|  return a->idx > b->idx;|'
plant $V count-not-kept         's|^  v->count\[r->group\]++;|  v->count[EV_ON]++;|'
plant $V build-no-ok            's|^  out->ok = true;|  out->ok = false;|'
plant $V build-negative-ok      's|  if (local_s < 0 \|\| local_s > CC_TEVENT_TIME_MAX) return;|  if (local_s > CC_TEVENT_TIME_MAX) return;|'
plant $V build-max-time         's|  if (local_s < 0 \|\| local_s > CC_TEVENT_TIME_MAX) return;|  if (local_s < 0 \|\| local_s >= CC_TEVENT_TIME_MAX) return;|'
plant $V coming-limit           's|start - local_s <= EV_COMING_SECONDS ? EV_NEXT : EV_LATER|start - local_s < EV_COMING_SECONDS ? EV_NEXT : EV_LATER|'
plant $V coming-never           's|start - local_s <= EV_COMING_SECONDS ? EV_NEXT : EV_LATER|start - local_s <= EV_COMING_SECONDS / 2 ? EV_NEXT : EV_LATER|'
plant $V on-secs                's|fill(&r, (int)i, &ev\[i\], EV_ON, end - local_s, start, end);|fill(\&r, (int)i, \&ev[i], EV_ON, start - local_s + 1, start, end);|'
plant $V window-error-kept      's|!= CC_OK) continue;|!= CC_OK) ;|'
# picking
plant $V find-unlisted          's|^  return 0;$|  return v->n - 1;|'
plant $V find-empty             '/^int ev_find/,/^}/s/if (!v->ok || v->n <= 0) return -1;/if (!v->ok) return -1;/'
plant $V step-no-wrap           's|  return ((pos + dir) % v->n + v->n) % v->n;|  return (pos + dir) % v->n;|'
plant $V step-skips             's|  return ((pos + dir) % v->n + v->n) % v->n;|  return ((pos + 2 * dir) % v->n + v->n) % v->n;|'
# the panel's layout
plant $V place-label-height     's|      y += EV_LABEL_H;|      y += EV_LABEL_H - 1;|'
plant $V place-row-height       's|^    y += EV_ROW_H;|    y += EV_ROW_H - 1;|'
plant $V place-fit-limit        's|    if (y + need > avail \&\& i > first) break;|    if (y + need >= avail \&\& i > first) break;|'
plant $V place-lone-row         's|    if (y + need > avail \&\& i > first) break;|    if (y + need > avail) break;|'
plant $V place-label-skipped    's|    const bool label = (int)v->rows\[i\].group != group;|    const bool label = i == first;|'
plant $V place-need-no-label    's|    const int need = EV_ROW_H + (label ? EV_LABEL_H : 0);|    const int need = EV_ROW_H;|'
plant $V place-last             's|^    last = i;|    last = first;|'
plant $V layout-bad-pick        's|  if (sel < 0 \|\| sel >= v->n) sel = 0;|  if (sel >= v->n) sel = v->n - 1;|'
plant $V layout-scroll-early    's|  while (last < sel \&\& first < sel) last = place(v, ++first, avail, out);|  while (last <= sel \&\& first < sel) last = place(v, ++first, avail, out);|'
plant $V layout-never-scroll    's|  while (last < sel \&\& first < sel) last = place(v, ++first, avail, out);|  while (0) last = place(v, ++first, avail, out);|'
plant $V layout-scroll-far      's|  while (last < sel \&\& first < sel) last = place(v, ++first, avail, out);|  while (last < sel \&\& first < sel) { first += 2; if (first > sel) first = sel; last = place(v, first, avail, out); }|'
plant $V layout-more-above      's|  out->more_above = first > 0;|  out->more_above = first > 1;|'
plant $V layout-more-below      's|  out->more_below = last < v->n - 1;|  out->more_below = last < v->n - 2;|'
plant $V hit-row-end            's|y < p->s\[i\].y + EV_ROW_H) return p->s\[i\].flat;|y <= p->s[i].y + EV_ROW_H) return p->s[i].flat;|'
plant $V hit-row-start          's|y >= p->s\[i\].y \&\& y < p->s\[i\].y + EV_ROW_H) return|y > p->s[i].y \&\& y < p->s[i].y + EV_ROW_H) return|'
plant $V hit-labels             's|    if (!p->s\[i\].label \&\& y >= p->s\[i\].y|    if (y >= p->s[i].y|'
# the screen: where things stand
plant $S panel-gap              's|^#define EV_GAP 6 |#define EV_GAP 0 |'
plant $S panel-pad              's|^#define EV_PAD 12 |#define EV_PAD 4 |'
plant $S panel-head-height      's|^#define EV_HEAD_H 32 |#define EV_HEAD_H 20 |'
plant $S panel-foot-height      's|^#define EV_FOOT_H 18 |#define EV_FOOT_H 30 |'
plant $S panel-top              's|^#define EV_PANEL_TOP (-236)|#define EV_PANEL_TOP (-230)|'
plant $S panel-height           's|^#define EV_PANEL_H 232|#define EV_PANEL_H 236|'
plant $S panel-x                's|^#define EV_PANEL_X 4|#define EV_PANEL_X 0|'
plant $S panel-width-ignores-list 's|^static float ev_panel_w(void) { return T.list.x - T.list.w - EV_GAP - EV_PANEL_X; }|static float ev_panel_w(void) { return 200; }|'
plant $S green                  's|^#define EV_GREEN RR_RGBA(0x98, 0xe8, 0x98, 255)|#define EV_GREEN RR_RGBA(0x98, 0xe8, 0x99, 255)|'
plant $S blue                   's|^#define EV_BLUE RR_RGBA(0x88, 0xc8, 0xf0, 255)|#define EV_BLUE RR_RGBA(0x88, 0xc8, 0xf1, 255)|'
plant $S grey                   's|^#define EV_GREY RR_RGBA(0xb0, 0xb0, 0xb0, 255)|#define EV_GREY RR_RGBA(0xb0, 0xb0, 0xb1, 255)|'
plant $S group-colours          's|^static rr_color ev_group_color(ev_group g) { return g == EV_ON ? EV_GREEN : g == EV_NEXT ? EV_BLUE : EV_GREY; }|static rr_color ev_group_color(ev_group g) { return g == EV_ON ? EV_GREEN : g == EV_NEXT ? EV_GREY : EV_BLUE; }|'
plant $S header-text            's|"EVENTS", 0, 0);|"EVENT", 0, 0);|'
plant $S header-style           's|ev_text(TS_SUMMARY_GOLD, left, top + 7, "EVENTS", 0, 0);|ev_text(TS_WINDOW, left, top + 7, "EVENTS", 0, 0);|'
plant $S header-y               's|ev_text(TS_SUMMARY_GOLD, left, top + 7, "EVENTS", 0, 0);|ev_text(TS_SUMMARY_GOLD, left, top + 6, "EVENTS", 0, 0);|'
plant $S count-text             's|snprintf(count, sizeof count, "%d on now", v->count\[EV_ON\]);|snprintf(count, sizeof count, "%d on now", v->n);|'
plant $S count-y                's|ev_text(TS_INSTRUCTIONS_TEXT, right, top + 13, count, EV_GREEN, 1.0f);|ev_text(TS_INSTRUCTIONS_TEXT, right, top + 14, count, EV_GREEN, 1.0f);|'
plant $S rule-y                 's|rr_rect(x + 8, top + 26, w - 16, 1,|rr_rect(x + 8, top + 27, w - 16, 1,|'
plant $S rule-width             's|rr_rect(x + 8, top + 26, w - 16, 1,|rr_rect(x + 8, top + 26, w - 8, 1,|'
plant $S clock-message-y        's|top + EV_HEAD_H + 4, "The console clock cannot be read."|top + EV_HEAD_H + 40, "The console clock cannot be read."|'
plant $S label-text             's|{"ON NOW", "COMING UP", "LATER"}|{"ON NOW", "COMING UP", "LATER "}|'
plant $S label-order            's|{"ON NOW", "COMING UP", "LATER"}|{"ON NOW", "LATER", "COMING UP"}|'
plant $S label-y                's|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 1, LABEL\[s->group\], ev_group_color(s->group), 0);|ev_text(TS_INSTRUCTIONS_TEXT, left, y, LABEL[s->group], ev_group_color(s->group), 0);|'
plant $S highlight-row          's|s->flat == sel) rr_rect|s->flat == sel + 1) rr_rect|'
plant $S highlight-y            's|rr_rect(x + 8, y - 1, w - 16, EV_ROW_H, |rr_rect(x + 8, y, w - 16, EV_ROW_H, |'
plant $S highlight-height       's|rr_rect(x + 8, y - 1, w - 16, EV_ROW_H, |rr_rect(x + 8, y - 1, w - 16, EV_ROW_H - 1, |'
plant $S highlight-width        's|rr_rect(x + 8, y - 1, w - 16, EV_ROW_H, |rr_rect(x + 8, y - 1, w - 12, EV_ROW_H, |'
plant $S name-y                 's|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 1, name, r->group == EV_LATER ? EV_GREY : 0, 0);|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 2, name, r->group == EV_LATER ? EV_GREY : 0, 0);|'
plant $S name-later-colour      's|name, r->group == EV_LATER ? EV_GREY : 0, 0);|name, 0, 0);|'
plant $S name-cut-short         's|fit_to(name, sizeof name, TS_INSTRUCTIONS_TEXT, right - left - tw - 8);|fit_to(name, sizeof name, TS_INSTRUCTIONS_TEXT, right - left - tw + 8);|'
plant $S name-not-cut           's|fit_to(name, sizeof name, TS_INSTRUCTIONS_TEXT, right - left - tw - 8);|(void)tw;|'
plant $S when-y                 's|ev_text(TS_INSTRUCTIONS_TEXT, right, y + 1, when, ev_group_color(r->group), 1.0f);|ev_text(TS_INSTRUCTIONS_TEXT, right, y, when, ev_group_color(r->group), 1.0f);|'
plant $S when-colour            's|ev_text(TS_INSTRUCTIONS_TEXT, right, y + 1, when, ev_group_color(r->group), 1.0f);|ev_text(TS_INSTRUCTIONS_TEXT, right, y + 1, when, EV_GREEN, 1.0f);|'
plant $S when-side              's|ev_text(TS_INSTRUCTIONS_TEXT, right, y + 1, when, ev_group_color(r->group), 1.0f);|ev_text(TS_INSTRUCTIONS_TEXT, right, y + 1, when, ev_group_color(r->group), 0.0f);|'
plant $S hint-text              's|"A: details   Right: menu" : "Left: events"|"A: details" : "Left: events"|'
plant $S hint-y                 's|const float fy = top + EV_PANEL_H - EV_FOOT_H + 2;|const float fy = top + EV_PANEL_H - EV_FOOT_H + 4;|'
plant $S hint-never             's|if (v->n > 0) ev_text_fit(TS_INSTRUCTIONS_TEXT, left, fy, |if (v->n < 0) ev_text_fit(TS_INSTRUCTIONS_TEXT, left, fy, |'
plant $S rows-top               's|const float y0 = top + EV_HEAD_H;|const float y0 = top + EV_HEAD_H + 1;|'
# the top screen
plant $S top-logo-y             's|    if (!fusion) draw_logo(160, 8);|    if (!fusion) draw_logo(160, 9);|'
plant $S top-logo-always        's|    if (!fusion) draw_logo(160, 8);|    draw_logo(160, 8);|'
plant $S top-fusion-logo-y      's|if (ui_space(UI_FIELD)) draw_logo(160, 8);|if (ui_space(UI_FIELD)) draw_logo(160, 48);|'
plant $S top-fusion-logo-under  's|      title_fusion_draw(ui_real_now());|      if (ui_space(UI_FIELD)) draw_logo(160, 8); if (ui_space(UI_PHYS_TOP)) title_fusion_draw(ui_real_now());|'
plant $S top-no-animation       's|^      title_fusion_draw(ui_real_now());|      ;|'
plant $S top-never-updates      's|  if (T.args.fusion) title_fusion_update(ui_real_now());|  (void)0;|'
plant $S top-always-updates     's|  if (T.args.fusion) title_fusion_update(ui_real_now());|  title_fusion_update(ui_real_now());|'
plant $S top-always-fusion      's|    draw_top(T.args.fusion, true);|    draw_top(true, true);|'
plant $S top-never-freed        's|^  title_fusion_stop();|  ;|'
# the picked event's window
plant $S card-y                 's|const float y = v->ok \&\& v->n > 0 ? 240 - 88 : 240 - 44;|const float y = 62;|'
plant $S card-x                 's|const float x = 56, w = 288;|const float x = 8, w = 288;|'
plant $S card-width             's|const float x = 56, w = 288;|const float x = 56, w = 300;|'
plant $S card-height            's|ui_window(x, y, w, 88, WIN_NORMAL);|ui_window(x, y, w, 90, WIN_NORMAL);|'
plant $S card-name-style        's|ev_text(r->group == EV_ON ? TS_SUMMARY_GOLD : TS_SUMMARY_BLUE, left, y + 7, name, 0, 0);|ev_text(r->group != EV_ON ? TS_SUMMARY_GOLD : TS_SUMMARY_BLUE, left, y + 7, name, 0, 0);|'
plant $S card-name-y            's|ev_text(r->group == EV_ON ? TS_SUMMARY_GOLD : TS_SUMMARY_BLUE, left, y + 7, name, 0, 0);|ev_text(r->group == EV_ON ? TS_SUMMARY_GOLD : TS_SUMMARY_BLUE, left, y + 8, name, 0, 0);|'
plant $S card-counter           's|snprintf(cnt, sizeof cnt, "%d/%d", pos + 1, v->n);|snprintf(cnt, sizeof cnt, "%d/%d", pos, v->n);|'
plant $S card-counter-total     's|snprintf(cnt, sizeof cnt, "%d/%d", pos + 1, v->n);|snprintf(cnt, sizeof cnt, "%d/%d", pos + 1, v->count[EV_ON]);|'
plant $S card-counter-y         's|ev_text(TS_INSTRUCTIONS_TEXT, right, y + 12, cnt, EV_GREY, 1.0f);|ev_text(TS_INSTRUCTIONS_TEXT, right, y + 13, cnt, EV_GREY, 1.0f);|'
plant $S card-status-y          's|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 28, status, ev_group_color(r->group), 0);|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 27, status, ev_group_color(r->group), 0);|'
plant $S card-status-colour     's|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 28, status, ev_group_color(r->group), 0);|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 28, status, EV_GREY, 0);|'
plant $S card-rule-y            's|rr_rect(x + 8, y + 41, w - 16, 1,|rr_rect(x + 8, y + 40, w - 16, 1,|'
plant $S card-blurb-y           's|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 48, blurb, 0, 0);|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 49, blurb, 0, 0);|'
plant $S card-sched-y           's|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 67, sched, EV_GREY, 0);|ev_text(TS_INSTRUCTIONS_TEXT, left, y + 66, sched, EV_GREY, 0);|'
plant $S card-sched-word        's|snprintf(sched, sizeof sched, "Comes: %s", r->sched);|snprintf(sched, sizeof sched, "Comes %s", r->sched);|'
plant $S card-name-not-cut      's|fit_to(name, sizeof name, TS_SUMMARY_GOLD, right - left - cw - 8);|(void)cw;|'
plant $S card-status-not-cut    's|fit_to(status, sizeof status, TS_INSTRUCTIONS_TEXT, right - left);|(void)status;|'
plant $S card-blurb-not-cut     's|fit_to(blurb, sizeof blurb, TS_INSTRUCTIONS_TEXT, right - left);|(void)blurb;|'
plant $S card-sched-not-cut     's|fit_to(sched, sizeof sched, TS_INSTRUCTIONS_TEXT, right - left);|(void)sched;|'
plant $S fit-keeps-uncut        's|^  snprintf(s, cap, "..");|  (void)s;|'
plant $S fit-stops-early        's|^  while (len > 0) {|  while (len > 3) {|'
# the picking
plant $S pick-up-forward        's|    if (b == BTN_UP) return ev_pick_step(-1);|    if (b == BTN_UP) return ev_pick_step(1);|'
plant $S pick-down-back         's|    if (b == BTN_DOWN) return ev_pick_step(1);|    if (b == BTN_DOWN) return ev_pick_step(-1);|'
plant $S focus-left-never       's|^    ev_focus(true);|    ev_focus(false);|'
plant $S focus-keeps-window     's|^  if (!on) T.ev_open = false;|  ;|'
plant $S window-no-toggle       's|^      T.ev_open = !T.ev_open;|      T.ev_open = true;|'
plant $S window-always          's|    if (T.ev_open \&\& over \&\& ui_space(UI_PHYS_TOP)) ev_draw_card(&EVV);|    if (over \&\& ui_space(UI_PHYS_TOP)) ev_draw_card(\&EVV);|'
plant $S window-never           's|    if (T.ev_open \&\& over \&\& ui_space(UI_PHYS_TOP)) ev_draw_card(&EVV);|    ;|'
plant $S row-always-lit         's|if (T.ev_focus \&\& s->flat == sel) rr_rect|if (s->flat == sel) rr_rect|'
plant $S tap-never-closes       's|^  T.ev_open = !(T.ev_open \&\& flat == ev_sel_pos(&EVV));|  T.ev_open = true;|'
plant $S tap-no-focus           's|^  T.ev_focus = true;|  ;|'
plant $S pick-step-silent       's|^  T.ev_sel = EVV.rows\[ev_step(&EVV, ev_sel_pos(&EVV), dir)\].idx;|  T.ev_sel = EVV.rows[ev_step(\&EVV, ev_sel_pos(\&EVV), dir)].idx; return true;|'
plant $S pick-by-place          's|^  T.ev_sel = EVV.rows\[ev_step(&EVV, ev_sel_pos(&EVV), dir)\].idx;|  T.ev_sel = ev_step(\&EVV, ev_sel_pos(\&EVV), dir);|'
plant $S pick-forgets           's|^  ev_build(eh_now(), &EVV); /\* the console|  T.ev_sel = -1; ev_build(eh_now(), \&EVV); /* the console|'
plant $S open-picks-first-table 's|^  T.ev_sel = -1;|  T.ev_sel = 0;|'
plant $S open-keeps-pick        's|^  T.ev_sel = -1;|  ;|'
plant $S tap-left-edge          's|  if (x < EV_PANEL_X \|\| x >= EV_PANEL_X + ev_panel_w()) return false;|  if (x >= EV_PANEL_X + ev_panel_w()) return false;|'
plant $S tap-right-edge         's|  if (x < EV_PANEL_X \|\| x >= EV_PANEL_X + ev_panel_w()) return false;|  if (x < EV_PANEL_X \|\| x >= EV_PANEL_X + ev_panel_w() + 60) return false;|'
plant $S tap-y-offset           's|ev_panel_hit(&p, (int)(y - (EV_PANEL_TOP + EV_HEAD_H)));|ev_panel_hit(\&p, (int)(y - (EV_PANEL_TOP + EV_HEAD_H - 2)));|'
plant $S tap-miss-consumed        's|  if (flat < 0) return false;|  if (flat < 0) return true;|'
plant $S touch-list-first       's|^  if (ev_pick_tap(x, ui_bottom_ui_y(y))) return true;|  if (optlist_touch(\&T.list, x, ui_bottom_ui_y(y))) return true; if (ev_pick_tap(x, ui_bottom_ui_y(y))) return true;|'
plant $S touch-no-ui-y          's|  if (ev_pick_tap(x, ui_bottom_ui_y(y))) return true;|  if (ev_pick_tap(x, y)) return true;|'
plant $S draw-clock-once        's|^  ev_build(eh_now(), &EVV); /\* the console|  static bool once; if (!once) ev_build(eh_now(), \&EVV); once = true; /* the console|'
plant $S panel-avail            's|^static int ev_rows_avail(void) { return EV_PANEL_H - EV_HEAD_H - EV_FOOT_H; }|static int ev_rows_avail(void) { return 100; }|'
echo "$total planted faults, $fails not caught"
[ "$fails" = 0 ]
