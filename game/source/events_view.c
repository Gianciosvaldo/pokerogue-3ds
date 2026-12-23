/* The title screen's events lines (see events_view.h). */
#include "events_view.h"

#include <stdio.h>
#include <string.h>

/* What the items and species events say, by id: their effects are lists, so the line is worded by hand. */
static const struct {
  const char *id, *text;
} WORDED[] = {
    {"charm_hour", "Charms after waves 8 and 25"},
    {"lucky_species_hour", "Eevee line: luck +1 each"},
    {"candy_jar_day", "Candy Jar after wave 25"},
    {"delibirdy_day", "Delibird-y is common, +1 charm"},
    {"fusion_day", "Fusions feed candy faster"},
    {"waiting_room", "Mega + Dynamax items at wave 115"},
    {"snowy_town", "The Town is always snowing"},
};

static void put(char *out, size_t n, const char *s) {
  if (!n) return;
  snprintf(out, n, "%s", s);
}

void ev_blurb(const cc_tevent *e, char *out, size_t n) {
  if (!n) return;
  out[0] = 0;
  if (!e) {
    put(out, n, EV_BLURB_NONE);
    return;
  }
  for (size_t i = 0; i < sizeof WORDED / sizeof WORDED[0]; i++)
    if (e->id && !strcmp(e->id, WORDED[i].id)) {
      put(out, n, WORDED[i].text);
      return;
    }
  /* the numeric effects, in the order the header lists them, joined with "; " */
  const cc_tevent_effects *f = &e->fx;
  char t[EV_BLURB];
  t[0] = 0;
#define ADD(...)                                                      \
  do {                                                                \
    char one[48];                                                     \
    snprintf(one, sizeof one, __VA_ARGS__);                           \
    size_t l = strlen(t);                                             \
    snprintf(t + l, sizeof t - l, "%s%s", l ? "; " : "", one);        \
  } while (0)
  if (f->shiny_encounter_mult) ADD("Wild shiny odds x%u", (unsigned)f->shiny_encounter_mult);
  if (f->shiny_catch_mult) ADD("Shiny catch rate x%u", (unsigned)f->shiny_catch_mult);
  if (f->candy_mult) ADD("Classic candy rate x%u", (unsigned)f->candy_mult);
  if (f->luck_boost) ADD("Party luck +%u", (unsigned)f->luck_boost);
  if (f->trainer_shiny_chance) ADD("Trainer shiny chance 1 in %u", (unsigned)((65536u + f->trainer_shiny_chance / 2) / f->trainer_shiny_chance));
  if (f->upgrade_vouchers) ADD("Bosses give the upgraded voucher");
#undef ADD
  put(out, n, t[0] ? t : EV_BLURB_NONE);
}

void ev_left(int64_t secs, char *out, size_t n) {
  if (secs < 0) secs = 0;
  const int64_t m = (secs + 59) / 60;
  if (m >= 60) {
    if (m % 60) snprintf(out, n, "%d h %d min", (int)(m / 60), (int)(m % 60));
    else snprintf(out, n, "%d h", (int)(m / 60));
  } else {
    snprintf(out, n, "%d min", (int)m);
  }
}

void ev_schedule_text(const cc_tevent_schedule *s, char *out, size_t n) {
  const bool all_day = s->start_minute == 0 && s->length_minutes == 1440u;
  if (!all_day && s->length_minutes >= s->period_days * 1440u) {   /* as long as its period: it never closes */
    snprintf(out, n, "Always on");
    return;
  }
  char often[24], span[32];
  if (s->period_days <= 1) snprintf(often, sizeof often, "Every day");
  else snprintf(often, sizeof often, "Every %u days", (unsigned)s->period_days);
  const unsigned end = (s->start_minute + s->length_minutes) % 1440u;
  if (all_day) snprintf(span, sizeof span, "all day");
  else if (s->length_minutes < 1440u) snprintf(span, sizeof span, "%02u:%02u - %02u:%02u", s->start_minute / 60u, s->start_minute % 60u, end / 60u, end % 60u);
  else if (s->length_minutes % 60u == 0) snprintf(span, sizeof span, "%u h from %02u:%02u", s->length_minutes / 60u, s->start_minute / 60u, s->start_minute % 60u);
  else snprintf(span, sizeof span, "%u min from %02u:%02u", (unsigned)s->length_minutes, s->start_minute / 60u, s->start_minute % 60u);
  snprintf(out, n, "%s, %s", often, span);
}

void ev_when(const ev_row *r, char *out, size_t n) {
  if (r->group == EV_ON) {
    ev_left(r->secs, out, n);
  } else if (r->group == EV_NEXT || r->day_offset <= 1) {
    snprintf(out, n, "%s%s%02d:%02d", r->day_offset == 0 ? "today" : r->day_offset == 1 ? "tomorrow" : "", r->day_offset <= 1 ? " " : "",
             r->start_hour, r->start_minute);
  } else {
    snprintf(out, n, "in %d days", r->day_offset);
  }
}

void ev_status(const ev_row *r, char *out, size_t n) {
  char left[24];
  ev_left(r->secs, left, sizeof left);
  if (r->group == EV_ON) {
    snprintf(out, n, "On now: closes at %02d:%02d, in %s", r->end_hour, r->end_minute, left);
  } else if (r->group == EV_NEXT || r->day_offset <= 1) {
    snprintf(out, n, "Opens %s at %02d:%02d%s%s", r->day_offset == 0 ? "today" : "tomorrow", r->start_hour, r->start_minute,
             r->group == EV_NEXT ? ", in " : "", r->group == EV_NEXT ? left : "");
  } else {
    snprintf(out, n, "Opens in %d days, at %02d:%02d", r->day_offset, r->start_hour, r->start_minute);
  }
}

static void fill(ev_row *r, int idx, const cc_tevent *e, ev_group group, int64_t secs, int64_t start_s, int64_t end_s) {
  memset(r, 0, sizeof *r);
  r->idx = idx;
  r->group = group;
  snprintf(r->name, sizeof r->name, "%s", e->name ? e->name : "");
  ev_blurb(e, r->blurb, sizeof r->blurb);
  ev_schedule_text(&e->when, r->sched, sizeof r->sched);
  r->period = e->when.period_days;
  r->secs = secs;
  r->end_hour = (int)(end_s % 86400 / 3600);
  r->end_minute = (int)(end_s % 3600 / 60);
  if (group != EV_ON) {
    r->day_offset = (int)(start_s / 86400 - (start_s - secs) / 86400);
    r->start_hour = (int)(start_s % 86400 / 3600);
    r->start_minute = (int)(start_s % 3600 / 60);
  }
}

/* before: groups in order, then the one that closes (or opens) first, then the rarer one, then the table's order */
static bool before(const ev_row *a, const ev_row *b) {
  if (a->group != b->group) return a->group < b->group;
  if (a->secs != b->secs) return a->secs < b->secs;
  if (a->period != b->period) return a->period > b->period;
  return a->idx < b->idx;
}

static void add_sorted(ev_view *v, const ev_row *r) {
  int i = v->n;
  while (i > 0 && before(r, &v->rows[i - 1])) {
    v->rows[i] = v->rows[i - 1];
    i--;
  }
  v->rows[i] = *r;
  v->n++;
  v->count[r->group]++;
}

void ev_build_in(const cc_tevent *ev, unsigned count, int64_t local_s, ev_view *out) {
  memset(out, 0, sizeof *out);
  if (local_s < 0 || local_s > CC_TEVENT_TIME_MAX) return;
  out->ok = true;
  for (unsigned i = 0; i < count && i < EV_ROWS; i++) {
    int active = 0;
    int64_t start = 0, end = 0;
    if (cc_tevent_window(&ev[i].when, local_s, &active, &start, &end) != CC_OK) continue;
    ev_row r;
    if (active) fill(&r, (int)i, &ev[i], EV_ON, end - local_s, start, end);
    else fill(&r, (int)i, &ev[i], start - local_s <= EV_COMING_SECONDS ? EV_NEXT : EV_LATER, start - local_s, start, end);
    add_sorted(out, &r);
  }
}

void ev_build(int64_t local_s, ev_view *out) { ev_build_in(cc_tevents, cc_tevent_count, local_s, out); }

int ev_find(const ev_view *v, int idx) {
  if (!v->ok || v->n <= 0) return -1;
  for (int i = 0; idx >= 0 && i < v->n; i++)
    if (v->rows[i].idx == idx) return i;
  return 0;
}

int ev_step(const ev_view *v, int pos, int dir) {
  if (!v->ok || v->n <= 0) return -1;
  return ((pos + dir) % v->n + v->n) % v->n;
}

/* Places the rows from `first` on as far as `avail` pixels hold them (a row on its own is placed even when it does not fit); the flat position of the last one. */
static int place(const ev_view *v, int first, int avail, ev_panel *p) {
  int y = 0, last = first - 1, group = -1;
  p->n = 0;
  for (int i = first; i < v->n; i++) {
    const bool label = (int)v->rows[i].group != group;
    const int need = EV_ROW_H + (label ? EV_LABEL_H : 0);
    if (y + need > avail && i > first) break;
    if (label) {
      p->s[p->n++] = (ev_slot){true, v->rows[i].group, i, y};
      y += EV_LABEL_H;
      group = (int)v->rows[i].group;
    }
    p->s[p->n++] = (ev_slot){false, v->rows[i].group, i, y};
    y += EV_ROW_H;
    last = i;
  }
  return last;
}

void ev_panel_layout(const ev_view *v, int avail, int sel, ev_panel *out) {
  memset(out, 0, sizeof *out);
  out->first = out->last = -1;
  if (!v->ok || v->n <= 0) return;
  if (sel < 0 || sel >= v->n) sel = 0;
  int first = 0, last = place(v, 0, avail, out);
  while (last < sel && first < sel) last = place(v, ++first, avail, out);
  out->first = first;
  out->last = last;
  out->more_above = first > 0;
  out->more_below = last < v->n - 1;
}

int ev_panel_hit(const ev_panel *p, int y) {
  for (int i = 0; i < p->n; i++)
    if (!p->s[i].label && y >= p->s[i].y && y < p->s[i].y + EV_ROW_H) return p->s[i].flat;
  return -1;
}
