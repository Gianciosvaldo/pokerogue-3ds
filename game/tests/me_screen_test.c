/* me_screen_test: the Mystery Encounter question and its pick lists (source/me_screen.c, source/me_flow.c) on the host, over game-core's
 * real option checks, battle-core's real text formatter and a small locale (the lines of two real encounters), with a fake drawing layer.
 *
 *   make me_screen_test && build/me_screen_test
 *
 * Checks: the BBCode and the (+)/(-) colouring; the question shows the encounter's title, description, query, labels and the
 * highlighted option's tooltip with its tokens filled (the price in thousands, the Pokemon and the move named); a disabled option shows its
 * disabled label and tooltip, is dimmed and cannot be taken; an option that needs a Pokemon opens the party list (B goes back to the
 * question), a Pokemon that cannot be picked cannot be taken, the choice carries the party slot; Field Trip asks for the move too; the
 * "selected" text is said only when every token in it is known; a tap on a row takes it. Exit 1 on a failed check. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

#include "../../game-core/src/internal.h"
#include "../../game-core/tests/challengers.native.inc"
#include "gm_item_ui.h"
#include "me_flow.h"
#include "me_screen.h"
#include "battle_view.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_widgets.h"

static int checks, failed;
#define CHECK(cond, ...)                                  \
  do {                                                    \
    checks++;                                             \
    if (!(cond)) {                                        \
      failed++;                                           \
      if (failed < 40) {                                  \
        printf("FAIL line %d: %s: ", __LINE__, #cond);    \
        printf(__VA_ARGS__);                              \
        printf("\n");                                     \
      }                                                   \
    }                                                     \
  } while (0)

/* ------------------------------------------------------------------ fakes */

typedef struct {
  float x, y;
  int screen;
  unsigned color;
  char text[400];
} drawn_t;
#define DRAWN_MAX 512
static drawn_t g_drawn[DRAWN_MAX];
static int n_drawn, g_which;
static ui_screen* g_stack[8];
static int g_depth, n_error;
/* the battle screen's fight menu for Jobin's rounds (battle_view.c, not linked here): what me_flow asked it */
static int n_duel_asks;
static struct { char name[4][64], desc[4][640]; bool ok[4]; } g_duel;
static void (*g_duel_pick)(int, void*);
static void* g_duel_arg;
void bv_ask_duel_move(const bv_duel_moves* m, void (*on_pick)(int, void*), void* arg) {
  n_duel_asks++;
  for (int i = 0; i < 4; i++) {
    snprintf(g_duel.name[i], sizeof g_duel.name[i], "%s", m->name[i] ? m->name[i] : "");
    snprintf(g_duel.desc[i], sizeof g_duel.desc[i], "%s", m->desc[i] ? m->desc[i] : "");
    g_duel.ok[i] = m->ok[i];
  }
  g_duel_pick = on_pick;
  g_duel_arg = arg;
}

void ui_push(ui_screen* s) { g_stack[g_depth++] = s; }
void ui_pop(void) { if (g_depth > 0) g_depth--; }
void ui_play_select(void) {}
void ui_play_error(void) { n_error++; }
bool ui_space(ui_space_id sp) {
  const bool top = sp == UI_FIELD || sp == UI_FIELD_UI || sp == UI_TOP_CANVAS || sp == UI_TOP_CANVAS_UI || sp == UI_PHYS_TOP;
  return top == (g_which == 0);
}
const rr_draw_opts RR_DEFAULT_OPTS = {0, 0, 1, 1, 0, 0xFFFFFFFFu};
static rr_frame g_frame;
#define N_REC 16
static char g_sil_key[N_REC][ME_SPRITE_LEN];
static unsigned g_sil_tint[N_REC];
static float g_sil_x[N_REC], g_sil_y[N_REC], g_sil_scale[N_REC], g_sil_ox[N_REC], g_sil_oy[N_REC];
static int n_sil;
const rr_frame* img_anim_frame(const char* key, int i) {
  (void)i;
  if (n_sil < N_REC) snprintf(g_sil_key[n_sil], ME_SPRITE_LEN, "%s", key);
  return &g_frame;
}
const rr_frame* mui_frame(const char* key, const char* frame) {
  if (n_sil < N_REC) snprintf(g_sil_key[n_sil], ME_SPRITE_LEN, "%s:%s", key, frame);
  return &g_frame;
}
void rr_draw(const rr_frame* f, float x, float y, const rr_draw_opts* o) {
  (void)f;
  if (n_sil < N_REC) {
    const float z = me_screen_intro_zoom();   /* the intro sprites are drawn zoomed about (200, 226): record them where me_flow placed them (160 wide, feet at 164) */
    g_sil_tint[n_sil] = (unsigned)o->tint;
    g_sil_x[n_sil] = z > 0 ? 160 + (x - 200) / z : x;
    g_sil_y[n_sil] = z > 0 ? 164 + (y - 226) / z : y;
    g_sil_scale[n_sil] = z > 0 ? o->scale_x / z : o->scale_x;
    g_sil_ox[n_sil] = o->origin_x;
    g_sil_oy[n_sil] = o->origin_y;
  }
  n_sil++;
}
void rr_rect(float x, float y, float w, float h, rr_color c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
void ui_window(float x, float y, float w, float h, win_variant v) { (void)x, (void)y, (void)w, (void)h, (void)v; }
void ui_cursor(float x, float y) { (void)x, (void)y; }
rr_color text_color(text_style st, bool shadow) { return (rr_color)(0x1000u + (unsigned)st * 2u + (shadow ? 1u : 0u)); }
text_opts text_defaults(void) {
  text_opts o;
  memset(&o, 0, sizeof o);
  o.chars = TEXT_ALL;
  return o;
}
float text_width(text_style st, const char* s, const text_opts* o) {
  (void)st, (void)o;
  return 6.0f * (float)strlen(s);
}
float text_line_width(text_style st, int font_px, const char* s, int nbytes) {
  (void)st, (void)font_px;
  return 6.0f * (float)(nbytes < 0 ? (int)strlen(s) : nbytes);
}
int text_lines(text_style st, const char* s, const text_opts* o) { (void)st, (void)o; int n = 1; for (; *s; s++) n += *s == '\n'; return n; }
float text_line_pitch(text_style st, const text_opts* o) { (void)st, (void)o; return 12.0f; }
float hint_x(text_style st, float x0, const char* const* texts, int i) {
  float x = x0;
  for (int k = 0; k < i; k++) x += text_width(st, texts[k], NULL) + HINT_GAP;
  return x;
}
int hint_at(text_style st, float x0, const char* const* texts, int n, float x) {
  for (int i = 0; i < n; i++)
    if (x < hint_x(st, x0, texts, i + 1) - HINT_GAP / 2.0f) return i;
  return -1;
}
float text_draw(text_style st, float x, float y, const char* s, const text_opts* o) {
  (void)st;
  if (n_drawn < DRAWN_MAX) {
    drawn_t* d = &g_drawn[n_drawn++];
    d->x = x;
    d->y = y;
    d->screen = g_which;
    d->color = o ? (unsigned)o->color : 0;
    snprintf(d->text, sizeof d->text, "%s", s);
  }
  return 6.0f * (float)strlen(s);
}
/* lines of at most 40 characters, broken at a space */
/* greedy word wrap at wrap_w pixels, the text's own newlines kept. The characters are 4.4 px wide on average here (the real font, not the 6 px
 * text_line_width counts): at that width the old 280 px window wrapped Weird Dream's question to 6 lines, the sixth being the lone "too?" lorenzo
 * saw on a second page, and the new 372 px window holds it in 5. */
void text_wrap(text_style st, const char* s, const text_opts* o, char* out, int n) {
  (void)st;
  const int max = o && o->wrap_w > 0 ? (int)(o->wrap_w / 4.4f) : 100000;
  int w = 0, k = 0;
  for (const char* p = s; *p && k + 2 < n;) {
    const char* e = p;
    while (*e && *e != ' ' && *e != '\n') e++;
    const int len = (int)(e - p);
    if (w > 0 && w + 1 + len > max) { out[k++] = '\n'; w = 0; }
    else if (w > 0) { out[k++] = ' '; w++; }
    for (int i = 0; i < len && k + 2 < n; i++) out[k++] = p[i];
    w += len;
    p = e;
    if (*p == ' ') p++;
    else if (*p == '\n') { out[k++] = '\n'; w = 0; p++; }
  }
  out[k] = 0;
}

const char* i18n_species_name(int id) { return id == 25 ? "Pikachu" : id == 131 ? "Lapras" : "Mon"; }
const char* i18n_ability_name(int id) { static char b[24]; snprintf(b, sizeof b, "Ability%d", id); return b; }
const char* i18n_t(char* out, int n, const char* key, ...) { snprintf(out, (size_t)n, "%s", key); return out; }
const char* i18n_move_name(int id) { return id == 57 ? "Surf" : id == 33 ? "Tackle" : id == 14 ? "Swords Dance" : id == MOVE_ID_MEGAHORN ? "Megahorn" : id == MOVE_ID_SIGNAL_BEAM ? "Signal Beam" : id == MOVE_ID_STICKY_WEB ? "Sticky Web" : id == MOVE_ID_U_TURN ? "U-turn" : "Move"; }
const char* i18n_type_name(int type) { return type == POKEMON_TYPE_BUG ? "Bug" : "Type"; }

/* a small locale: the real lines of Shady Vitamin Dealer and Lost at Sea (English), and the names the texts name */
static const char* const SHADY =
    "{\"intro\":\"A man in a dark coat approaches you.\",\"title\":\"The Vitamin Dealer\","
    "\"description\":\"The man opens his jacket.\",\"query\":\"Which deal will you choose?\","
    "\"option\":{\"1\":{\"label\":\"The Cheap Deal\",\"tooltip\":\"(-) Pay {{option1Money, money}}\\n(-) Side Effects?\\n(+) Chosen Pokémon Gains 2 Random Vitamins\"},"
    "\"2\":{\"label\":\"The Pricey Deal\",\"tooltip\":\"(-) Pay {{option2Money, money}}\\n(+) Chosen Pokémon Gains 2 Random Vitamins\"},"
    "\"3\":{\"label\":\"Leave\",\"tooltip\":\"(-) No Rewards\",\"selected\":\"Heh, wouldn't have figured you for a coward.\"},"
    "\"selected\":\"The man hands you two bottles.${{selectedPokemon}} gained {{boost1}} and {{boost2}} boosts!\"}}";
static const char* const TELE =
    "{\"title\":\"Teleporting Hijinks\",\"option\":{\"1\":{\"label\":\"Put Money In\",\"tooltip\":\"(-) Pay {{price, money}}\"},"
    "\"2\":{\"label\":\"A Pokémon Helps\",\"tooltip\":\"(-) {{option2PrimaryName}} Helps\"},\"3\":{\"label\":\"Inspect the Machine\",\"tooltip\":\"(-) Pokémon Battle\"}}}";
static const char* const LOST =
    "{\"intro\":\"Wandering aimlessly through the sea.\",\"title\":\"Lost at Sea\",\"description\":\"The sea is turbulent.\","
    "\"query\":\"What will you do?\",\"option\":{\"1\":{\"label\":\"{{option1PrimaryName}} Might Help\","
    "\"labelDisabled\":\"Can't {{option1RequiredMove}}\",\"tooltip\":\"(+) {{option1PrimaryName}} saves you\","
    "\"tooltipDisabled\":\"You have no Pokémon to {{option1RequiredMove}} on\","
    "\"selected\":\"{{option1PrimaryName}} swims ahead.\"},\"2\":{\"label\":\"{{option2PrimaryName}} Might Help\","
    "\"labelDisabled\":\"Can't {{option2RequiredMove}}\",\"tooltip\":\"(+) {{option2PrimaryName}} saves you\","
    "\"tooltipDisabled\":\"You have no Pokémon to {{option2RequiredMove}} with\"},"
    "\"3\":{\"label\":\"Wander Aimlessly\",\"tooltip\":\"(-) Each of your Pokémon lose {{damagePercentage}}% of their total HP\"}}}";
static const char* const TRIP = "{\"title\":\"Field Trip\",\"description\":\"A teacher.\",\"query\":\"Which move?\","
                                "\"option\":{\"1\":{\"label\":\"A Physical Move\",\"tooltip\":\"(+) Show a move\","
                                "\"selected\":\"Let's see {{pokeName}}.\"}}}";
static const char* const POKEMON = "{\"pikachu\":\"Pikachu\",\"lapras\":\"Lapras\"}";
static const char* const MOVE = "{\"surf\":{\"name\":\"Surf\"},\"fly\":{\"name\":\"Fly\"}}";

#include "fixtures/mystery-encounters-en.inc"
#include "../source/custom_texts.h"
static bool use_source_locales;

static const char* locale_get(void* ctx, const char* file, int fallback, size_t* len) {
  (void)ctx;
  const char* r = NULL;
  const char* own = custom_text_file(file, len);   /* lorenzo's own encounters: compiled in, as battle_events.c's text source does */
  if (own) return fallback ? NULL : own;
  if (fallback) return NULL;
  if (use_source_locales)
    for (size_t i = 0; i < sizeof source_locales / sizeof *source_locales; i++)
      if (!strcmp(file, source_locales[i].file)) {
        *len = strlen(source_locales[i].json);
        return source_locales[i].json;
      }
  /* the file names the packs really hold (locales/en/mystery-encounters/<kebab name>-dialogue.json): a looser match here once let the
   * formatter ask for ".../lost-at-sea" and show "Option 1" with no text on a console */
  if (!strcmp(file, "mystery-encounters/shady-vitamin-dealer-dialogue")) r = SHADY;
  else if (!strcmp(file, "mystery-encounters/lost-at-sea-dialogue")) r = LOST;
  else if (!strcmp(file, "mystery-encounters/teleporting-hijinks-dialogue")) r = TELE;
  else if (!strcmp(file, "mystery-encounters/field-trip-dialogue")) r = TRIP;
  else if (!strcmp(file, "pokemon")) r = POKEMON;
  else if (!strcmp(file, "move")) r = MOVE;
  if (r) *len = strlen(r);
  return r;
}
const pr_text_source* be_text_source(void) {
  static pr_text_source src = {locale_get, NULL, "en"};
  return &src;
}
void be_format_message(const pr_msg* msg, char* out, size_t size) {
  pr_msg display = *msg;
  for (int i = 0; i < display.n_args; i++)
    if (display.args[i].kind == PR_ARG_MOVE) display.args[i].v |= PR_MSG_MOVE_BARE;
  pr_msg_format(&display, be_text_source(), out, size);
}

/* ------------------------------------------------------------------ helpers */

static gc_run R;
static me_choice got;
static int n_got;

static void chosen(const me_choice* c, void* arg) { (void)arg; got = *c; n_got++; }

static ui_screen* top(void) { return g_depth ? g_stack[g_depth - 1] : NULL; }
static void draw(int which) {
  n_drawn = 0;
  g_which = which;
  if (!top()) { CHECK(false, "draw requires an open screen"); return; }
  top()->draw(top(), which ? RR_BOTTOM : RR_TOP);
}
static bool has_text(int screen, const char* needle) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == screen && strstr(g_drawn[i].text, needle)) return true;
  return false;
}
static const drawn_t* find_text(int screen, const char* needle) {
  for (int i = 0; i < n_drawn; i++)
    if (g_drawn[i].screen == screen && strstr(g_drawn[i].text, needle)) return &g_drawn[i];
  return NULL;
}
static void press(ui_button b) { if (!top()) { CHECK(false, "input requires an open screen"); return; } top()->input(top(), b); }

static void mon(int i, int species, int level, int hp, int max_hp) {
  memset(&R.party[i], 0, sizeof R.party[i]);
  R.party[i].b.species = (uint16_t)species;
  R.party[i].b.is_player = true;
  R.party[i].b.level = level;
  R.party[i].b.hp = hp;
  R.party[i].b.stats[0] = max_hp;
  R.party_order[i] = (int8_t)i;
}

static void run_at(int type, int n_options) {
  memset(&R, 0, sizeof R);
  R.screen.kind = GC_SCREEN_MYSTERY;
  R.screen.mystery_type = (int8_t)type;
  R.screen.n_options = n_options;
  for (int i = 0; i < n_options; i++) R.screen.option_ok[i] = true;
  R.n_party = 2;
  mon(0, 25, 30, 40, 40);
  mon(1, 131, 32, 10, 80);
  g_depth = 0;
  n_got = 0;
  memset(&got, 0, sizeof got);
}

static void money_arg(int slot, const char* name, double v) {
  uint64_t bits;
  memcpy(&bits, &v, sizeof bits);
  R.screen.me_args[slot] = (pr_msg_arg){name, PR_ARG_MONEY_EN_US, (uint32_t)bits, NULL, (uint32_t)(bits >> 32)};
  if (R.screen.n_me_args <= slot) R.screen.n_me_args = slot + 1;
}

int main(void) {
  /* ---- the BBCode */
  {
    char plain[200];
    uint8_t k[200];
    size_t n = me_markup("(-) Pay @[MONEY]{1,500}\n(+) Gains @[TOOLTIP_TITLE]{Vitamins} (x)", plain, k, sizeof plain);
    CHECK(!strcmp(plain, "(-) Pay 1,500\n(+) Gains Vitamins (x)"), "plain: %s", plain);
    CHECK(n == strlen(plain), "length");
    CHECK(k[0] == ME_K_BLUE && k[2] == ME_K_BLUE && k[4] == ME_K_BLUE, "(-) segment is blue");
    CHECK(k[8] == ME_K_MONEY && k[12] == ME_K_MONEY, "the wrapper wins inside the segment");
    const char* plus = strstr(plain, "(+)");
    CHECK(k[plus - plain] == ME_K_GREEN, "(+) is green");
    const char* vit = strstr(plain, "Vitamins");
    CHECK(k[vit - plain] == ME_K_TITLE, "title run");
    const char* x = strstr(plain, "(x)");
    CHECK(k[x - plain] == ME_K_NORMAL, "a '(' ends the coloured segment");
    n = me_markup("a @[NOPE]{b} @[MONEY]{unclosed", plain, k, sizeof plain);
    CHECK(!strcmp(plain, "a b @[MONEY]{unclosed"), "unknown style keeps its text, unclosed stays: %s", plain);
    n = me_markup("0123456789", plain, k, 5);
    CHECK(n == 4 && !strcmp(plain, "0123"), "cut to the buffer");
  }

  /* ---- Shady Vitamin Dealer: the question, the tooltips with their prices */
  run_at(GC_ME_SHADY_VITAMIN_DEALER, 3);
  R.screen.option_pick[0] = R.screen.option_pick[1] = GC_PICK_MEMBER;
  money_arg(0, "option1Money", 1500);
  money_arg(1, "option2Money", 5000);
  char intro[400];
  me_flow_intro(&R, intro, sizeof intro);
  CHECK(!strcmp(intro, "A man in a dark coat approaches you."), "intro: %s", intro);
  CHECK(me_flow_open(&R, chosen, NULL), "opens");
  CHECK(g_depth == 1, "the question is up");
  draw(0);
  CHECK(has_text(0, "The Vitamin Dealer") && has_text(0, "The man opens his jacket.") && has_text(0, "Which deal will you choose?"),
        "top: title, description, query");
  draw(1);
  CHECK(has_text(1, "The Cheap Deal") && has_text(1, "The Pricey Deal") && has_text(1, "Leave"), "the three labels");
  CHECK(has_text(1, "1,500") && !has_text(1, "5,000"), "the highlighted tooltip names its price");
  const drawn_t* price = find_text(1, "(-) Pay 1,500");
  CHECK(price && price->color == (unsigned)text_color(TS_SUMMARY_BLUE, false), "the (-) segment is drawn in blue");
  const drawn_t* gain = find_text(1, "(+) Chosen");
  CHECK(gain && gain->color == (unsigned)text_color(TS_SUMMARY_GREEN, false), "the (+) segment is drawn in green");
  press(BTN_DOWN);
  draw(1);
  CHECK(has_text(1, "5,000") && !has_text(1, "1,500"), "moving shows the next tooltip");
  press(BTN_DOWN);
  press(BTN_DOWN); /* stays on the last */
  draw(1);
  CHECK(has_text(1, "No Rewards"), "the last tooltip");
  CHECK(!find_text(1, "{{"), "no raw token is ever drawn");

  /* Leave: no pick; the "selected" line of the option is said, the general one (it needs boosts nobody knows) is not */
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 2 && g_depth == 0, "Leave answers at once and pops");
  CHECK(!strcmp(got.selected, "Heh, wouldn't have figured you for a coward."), "selected: %s", got.selected);

  /* the Cheap Deal opens the party; B goes back to the question on the same option; a Pokemon that cannot be picked is dimmed */
  CHECK(me_flow_open(&R, chosen, NULL), "opens again");
  press(BTN_CANCEL);
  CHECK(g_depth == 1 && n_got == 1, "B does nothing on the question: an encounter cannot be backed out of");
  press(BTN_ACTION);
  CHECK(g_depth == 1 && n_got == 1, "the party list is up, nothing answered");
  draw(1);
  CHECK(has_text(1, "Pikachu  Lv.30  40/40") && has_text(1, "Lapras  Lv.32  10/80"), "the party, as the player sees it");
  draw(0);
  CHECK(has_text(0, "Choose a Pokemon."), "the question of the list");
  press(BTN_CANCEL);
  CHECK(g_depth == 1, "back to the question");
  draw(1);
  CHECK(has_text(1, "The Cheap Deal"), "the question again");
  press(BTN_ACTION);
  press(BTN_DOWN);
  const int errors = n_error;
  press(BTN_ACTION); /* Lapras is under half HP: the cheap deal does not take it */
  CHECK(n_error == errors + 1 && n_got == 1 && g_depth == 1, "a Pokemon the deal rejects cannot be taken");
  press(BTN_UP);
  press(BTN_ACTION);
  CHECK(n_got == 2 && got.option == 0 && got.b == 0 && g_depth == 0, "Pikachu is slot 0");
  CHECK(!strcmp(got.selected, ""), "the general selected text needs boost1: left out (%s)", got.selected);

  /* the party order is the one the player sees: the second in line is slot 1 */
  R.party_order[0] = 1;
  R.party_order[1] = 0;
  CHECK(me_flow_open(&R, chosen, NULL), "again");
  press(BTN_DOWN);
  press(BTN_ACTION);                /* Pricey Deal */
  draw(1);
  CHECK(find_text(1, "Lapras")->y < find_text(1, "Pikachu")->y, "Lapras is first in line");
  press(BTN_ACTION);
  CHECK(n_got == 3 && got.option == 1 && got.b == 1, "the first row is the party slot 1 (Lapras): %d", got.b);
  R.party_order[0] = 0;
  R.party_order[1] = 1;

  /* a tap on a row takes it */
  CHECK(me_flow_open(&R, chosen, NULL), "again");
  CHECK(top()->touch(top(), 100, 6 + 24 * 2 + 5), "a tap on Leave");
  CHECK(n_got == 4 && got.option == 2, "the tap took it");

  /* ---- Lost at Sea: a disabled option shows its disabled texts, is dimmed and cannot be taken */
  run_at(GC_ME_LOST_AT_SEA, 3);
  R.screen.option_ok[1] = false;
  R.screen.n_me_args = 0;
  R.screen.me_args[R.screen.n_me_args++] = pr_arg_pokemon_name(NULL, "option1PrimaryName", &R.party[1].b);
  R.screen.me_args[R.screen.n_me_args++] = pr_arg_move("option1RequiredMove", 57);
  R.screen.me_args[R.screen.n_me_args++] = pr_arg_move("option2RequiredMove", 19);
  R.screen.me_args[R.screen.n_me_args++] = pr_arg_int("damagePercentage", 25);
  CHECK(me_flow_open(&R, chosen, NULL), "lost at sea opens");
  draw(1);
  CHECK(has_text(1, "Lapras Might Help"), "label with the Pokemon: first row");
  CHECK(has_text(1, "Can't Fly"), "the disabled label");
  CHECK(has_text(1, "Lapras saves you"), "tooltip of the first option");
  press(BTN_DOWN);
  draw(1);
  CHECK(has_text(1, "You have no Pokémon to Fly with"), "the disabled tooltip");
  press(BTN_ACTION);
  CHECK(n_got == 0 && g_depth == 1, "the disabled option is not taken");
  press(BTN_DOWN);
  draw(1);
  CHECK(has_text(1, "lose 25% of their total HP"), "the integer token");
  press(BTN_UP);
  press(BTN_UP);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 0 && got.b == 0 && !strcmp(got.selected, "Lapras swims ahead."), "selected with the primary's name: %s",
        got.selected);

  /* ---- Field Trip: the Pokemon, then one of its moves */
  run_at(GC_ME_FIELD_TRIP, 3);
  R.party[0].b.n_moves = 2;
  R.party[0].b.moves[0] = 33;
  R.party[0].b.moves[1] = 57;
  R.screen.option_pick[0] = R.screen.option_pick[1] = R.screen.option_pick[2] = GC_PICK_MEMBER_MOVE;
  CHECK(me_flow_open(&R, chosen, NULL), "field trip opens");
  press(BTN_ACTION);
  press(BTN_ACTION); /* Pikachu */
  draw(1);
  CHECK(has_text(1, "Tackle") && has_text(1, "Surf"), "its moves");
  press(BTN_CANCEL);
  draw(1);
  CHECK(has_text(1, "Pikachu  Lv.30"), "B on the moves goes back to the party");
  press(BTN_ACTION);
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 0 && got.b == 0 && got.c == 1, "the second move: %d %d %d", got.option, got.b, got.c);

  /* ---- Weird Dream: the whole question (the woman's words end "...do you see them too?") is on the first page of the top window, not one word on a second */
  use_source_locales = true;
  run_at(GC_ME_WEIRD_DREAM, 3);
  CHECK(me_flow_open(&R, chosen, NULL), "weird dream opens");
  draw(0);
  CHECK(has_text(0, "too"), "weird dream: the last words of the description show on the first page");
  draw(1);
  CHECK(!has_text(1, "Details"), "weird dream: one page, no Details hint");
  press(BTN_CANCEL);

  /* ---- Dancing Lessons: the third option lists the dance moves only, and its text names the move shown */
  use_source_locales = true;
  run_at(GC_ME_DANCING_LESSONS, 3);
  R.party[0].b.n_moves = 2;
  R.party[0].b.moves[0] = MOVE_ID_TACKLE;
  R.party[0].b.moves[1] = MOVE_ID_SWORDS_DANCE;
  R.screen.option_pick[1] = GC_PICK_MEMBER;
  R.screen.option_pick[2] = GC_PICK_MEMBER_MOVE;
  R.screen.me_args[0] = pr_arg_key("oricorioName", "pokemon:oricorio");
  R.screen.n_me_args = 1;
  CHECK(me_flow_open(&R, chosen, NULL), "dancing lessons opens");
  press(BTN_DOWN);
  press(BTN_DOWN);
  press(BTN_ACTION);
  press(BTN_ACTION); /* Pikachu: the only member with a dance move is listed as pickable */
  draw(1);
  CHECK(has_text(1, "Tackle") && has_text(1, "Swords Dance"), "dancing lessons: its moves");
  press(BTN_UP); /* the cursor starts on the first move that can be taken; Tackle is no dance */
  press(BTN_ACTION);
  CHECK(n_got == 0, "a move that is no dance cannot be shown");
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 2 && got.b == 0 && got.c == 1, "the dance move: %d %d %d", got.option, got.b, got.c);
  CHECK(strstr(got.selected, "Pikachu") && strstr(got.selected, "shows off swordsDance"), "the move is named (the fake locale has no move names, so by its key): %s", got.selected);
  use_source_locales = false;

  /* D'Arby the Gambler: the first screen (Standard asks for its soul), then the stages after the wager: the soul and card pickers are party screens with
   * their own query (the card one shows the deck), the accusation's two buttons and the six vitamins; every stage leaves its lines to the core */
  run_at(GC_ME_DARBY, 3);
  R.screen.option_pick[0] = GC_PICK_MEMBER;
  me_flow_intro(&R, intro, sizeof intro);
  CHECK(strstr(intro, "shuffling a deck of cards") != NULL, "darby intro: %s", intro);
  CHECK(me_flow_open(&R, chosen, NULL), "darby opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil >= 1 && !strcmp(g_sil_key[0], "images/trainer/custom/darby_screen"), "darby: the encounter screen draws his expressive sprite: %d %s", n_sil, g_sil_key[0]);
  {
    me_intro_sprite fs[ME_MAX_INTRO];
    CHECK(me_flow_intro_sprites(GC_ME_DARBY, 160, 164, fs, ME_MAX_INTRO) == 1 && !strcmp(fs[0].key, "images/trainer/custom/darby"), "darby: the platform keeps darby.png: %s", fs[0].key);
    /* his result poses on the platform: the Stand beside him after the player's lost hand, collapsed after the player's win, both falling back to darby.png */
    const int8_t type_was = R.mystery_type;
    R.mystery_type = GC_ME_DARBY;
    static const char* const POSE[3] = {"images/trainer/custom/darby", "images/trainer/custom/darby_victorious", "images/trainer/custom/darby_defeated"};
    for (int pose = 2; pose >= 0; pose--) {
      me_flow_set_darby_pose(pose);
      memset(fs, 0, sizeof fs);
      CHECK(me_flow_field_sprites(&R, fs, ME_MAX_INTRO) == 1 && !strcmp(fs[0].key, POSE[pose]) && (pose == 0 || !strcmp(fs[0].alt, POSE[0])),
            "darby pose %d: %s (alt %s)", pose, fs[0].key, fs[0].alt);
    }
    /* the result lines are shown after game-core has left the encounter: the pose alone must still give his sprite (lorenzo 2026-11-18: they never showed) */
    R.mystery_type = -1;
    for (int pose = 2; pose >= 1; pose--) {
      me_flow_set_darby_pose(pose);
      memset(fs, 0, sizeof fs);
      CHECK(me_flow_field_sprites(&R, fs, ME_MAX_INTRO) == 1 && !strcmp(fs[0].key, POSE[pose]), "darby pose %d after the encounter ended: %s", pose, fs[0].key);
    }
    me_flow_set_darby_pose(0);
    R.mystery_type = type_was;
  }
  CHECK(has_text(0, "D'Arby the Gambler") && has_text(0, "Will you play?"), "darby: title and query");
  draw(1);
  CHECK(has_text(1, "Wager one soul") && has_text(1, "Go all in") && has_text(1, "Walk away") && !find_text(1, "{{"), "darby: the three wagers");
  press(BTN_ACTION);   /* Standard: the party screen */
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 0 && got.b == 0, "darby: Standard with its soul %d %d", got.option, got.b);
  g_depth = n_got = 0;
  CHECK(me_flow_open(&R, chosen, NULL), "darby reopens");
  press(BTN_DOWN);
  press(BTN_ACTION);   /* All-In: no party screen here, its souls come after */
  CHECK(n_got == 1 && got.option == 1, "darby: All-In %d", got.option);
  g_depth = n_got = 0;
  CHECK(me_flow_open(&R, chosen, NULL), "darby reopens again");
  press(BTN_DOWN);
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 2 && !strcmp(got.selected, "You leave D'Arby to his cards."), "darby: walk away '%s'", got.selected);
  /* the soul stage */
  run_at(GC_ME_DARBY, 1);
  R.screen.me_stage = GC_ME_STAGE_DARBY_SOUL;
  R.screen.option_pick[0] = GC_PICK_MEMBER;
  R.screen.me_args[0] = pr_arg_int("soulsLeft", 2);
  R.screen.n_me_args = 1;
  me_flow_intro(&R, intro, sizeof intro);
  CHECK(!intro[0], "darby stages have no intro");
  CHECK(me_flow_open(&R, chosen, NULL), "darby soul stage opens");
  draw(0);
  bool q0 = has_text(0, "(2 left)");
  draw(1);
  CHECK((q0 || has_text(1, "(2 left)")) && has_text(1, "Pikachu"), "darby: the soul picker");
  press(BTN_CANCEL);
  CHECK(n_got == 0, "darby: the soul picker cannot be backed out of");
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 0 && got.b == 1 && !got.selected[0], "darby: soul %d %d '%s'", got.option, got.b, got.selected);
  /* the card stage: the deck in the description */
  run_at(GC_ME_DARBY, 1);
  R.screen.me_stage = GC_ME_STAGE_DARBY_CARD;
  R.screen.option_pick[0] = GC_PICK_MEMBER;
  static const int deck[6] = {25, 131, 76, 9, 143, 65};   /* the test's species names know Pikachu and Lapras */
  static const char* const names[6] = {"card1", "card2", "card3", "card4", "card5", "card6"};
  for (int k = 0; k < 6; k++) R.screen.me_args[k] = (pr_msg_arg){names[k], PR_ARG_POKEMON_NAME, pr_msg_pokemon((uint16_t)deck[k], 0, 0), NULL, 0};
  R.screen.me_args[6] = pr_arg_int("cardLevel", 52);
  R.screen.n_me_args = 7;
  CHECK(me_flow_open(&R, chosen, NULL), "darby card stage opens");
  draw(0);
  bool deck0 = has_text(0, "face up: Pikachu, Lapras, ") && has_text(0, "Lv. 52"), raw0 = find_text(0, "{{") != NULL;
  draw(1);
  /* the six icons are one size on one line whatever their canvas (lorenzo 2026-11-18: uneven): a 40x20 drawing in a 96x96 canvas at (10, 30) */
  g_frame = (rr_frame){.w = 40, .h = 20, .src_w = 96, .src_h = 96, .off_x = 10, .off_y = 30};
  draw(0);
  {
    int n_ok = 0;
    for (int i = 0; i < n_sil && i < N_REC; i++)
      if (fabsf(g_sil_scale[i] - 44.0f / 40.0f) < 1e-4f && fabsf(g_sil_ox[i] - 30.0f / 96.0f) < 1e-4f && fabsf(g_sil_oy[i] - 50.0f / 96.0f) < 1e-4f) n_ok++;
    CHECK(n_ok == 6, "darby: the six deck icons are fitted to 44 px by their drawn pixels, feet on the drawing's bottom (%d of 6)", n_ok);
  }
  memset(&g_frame, 0, sizeof g_frame);
  CHECK(deck0, "darby: the deck is shown, the six names joined by the app");
  CHECK(!raw0 && !find_text(1, "{{"), "darby: no raw token in the card screen");
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 0 && got.b == 0, "darby: card %d %d", got.option, got.b);
  /* the accusation */
  run_at(GC_ME_DARBY, 2);
  R.screen.me_stage = GC_ME_STAGE_DARBY_ACCUSE;
  CHECK(me_flow_open(&R, chosen, NULL), "darby accusation opens");
  draw(1);
  CHECK(has_text(1, "Accept the Deal") && has_text(1, "You Cheated!"), "darby: the two buttons");
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 1 && !got.selected[0], "darby: You Cheated! %d", got.option);
  /* the vitamins */
  run_at(GC_ME_DARBY, 6);
  R.screen.me_stage = GC_ME_STAGE_DARBY_VITAMIN;
  for (int i = 0; i < 6; i++) R.screen.option_pick[i] = GC_PICK_MEMBER;
  R.screen.option_ok[0] = false;
  CHECK(me_flow_open(&R, chosen, NULL), "darby vitamins open");
  draw(1);
  CHECK(has_text(1, "Protein") && has_text(1, "Carbos"), "darby: the vitamins by their item names");
  press(BTN_ACTION);   /* the cursor starts on Protein (HP Up is shut): its party screen */
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 1 && got.b == 1, "darby: Protein on Eevee? %d %d", got.option, got.b);
  g_depth = n_got = 0;

  /* Jobin's Gentleman's Bet (lorenzo 2026-11-23): the first screen (his encounter sprite, the three options, walk away says its line), then the round
   * (four moves with their tooltips and the meters in the description), the keep question of a loan and of a clean win's shiny beetle, and the Charcoal
   * (a party screen with its own query that cannot be backed out of) */
  run_at(GC_ME_JOBIN, 3);
  R.screen.option_pick[0] = GC_PICK_MEMBER;
  me_flow_intro(&R, intro, sizeof intro);
  CHECK(strstr(intro, "hollow drum") != NULL, "jobin intro: %s", intro);
  CHECK(me_flow_open(&R, chosen, NULL), "jobin opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil >= 1 && !strcmp(g_sil_key[0], "images/trainer/custom/jobin_screen"), "jobin: the encounter screen draws his sprite: %d %s", n_sil, g_sil_key[0]);
  CHECK(has_text(0, "Jobin's Gentleman's Bet") && has_text(0, "Will you take the bet?"), "jobin: title and query");
  draw(1);
  CHECK(has_text(1, "Use your own beetle") && has_text(1, "Borrow a beetle") && has_text(1, "Walk away") && !find_text(1, "{{"), "jobin: the three options");
  press(BTN_DOWN);
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 2 && !strcmp(got.selected, "You leave Jobin to his beetles."), "jobin: walk away '%s'", got.selected);
  {
    me_intro_sprite fs[ME_MAX_INTRO];
    CHECK(me_flow_intro_sprites(GC_ME_JOBIN, 160, 164, fs, ME_MAX_INTRO) == 1 && !strcmp(fs[0].key, "images/trainer/custom/jobin"), "jobin: the platform keeps jobin.png: %s", fs[0].key);
    const int type_was = R.mystery_type;
    R.mystery_type = GC_ME_JOBIN;
    static const char* const POSE[3] = {"images/trainer/custom/jobin", "images/trainer/custom/jobin_victorious", "images/trainer/custom/jobin_defeated"};
    for (int pose = 1; pose < 3; pose++) {
      me_flow_set_jobin_pose(pose);
      CHECK(me_flow_field_sprites(&R, fs, ME_MAX_INTRO) == 1 && !strcmp(fs[0].key, POSE[pose]) && !strcmp(fs[0].alt, POSE[0]), "jobin pose %d: %s (alt %s)", pose, fs[0].key, fs[0].alt);
    }
    me_flow_set_jobin_pose(0);
    R.mystery_type = type_was;
  }
  g_depth = n_got = 0;
  /* lorenzo 2026-11-23: the encounter screen, whenever it shows up, has him seated at the table: the own-beetle party pick too */
  g_depth = n_got = 0;
  run_at(GC_ME_JOBIN, 3);
  R.screen.option_pick[0] = GC_PICK_MEMBER;
  CHECK(me_flow_open(&R, chosen, NULL), "jobin opens again");
  press(BTN_ACTION);
  n_sil = 0;
  draw(0);
  CHECK(g_depth >= 1 && n_got == 0 && n_sil >= 1 && !strcmp(g_sil_key[0], "images/trainer/custom/jobin_screen"), "jobin: the beetle pick draws him seated: depth %d, %d %s", g_depth, n_sil, g_sil_key[0]);
  g_depth = n_got = 0;
  run_at(GC_ME_JOBIN, 1);
  R.screen.me_stage = GC_ME_STAGE_JOBIN_ROUND;
  for (int i = 0; i < 4; i++) R.screen.option_ok[i] = true;
  R.screen.me_args[0] = pr_arg_int("gripYou", 65);
  R.screen.me_args[1] = pr_arg_int("gripJobin", 40);
  R.screen.me_args[2] = pr_arg_int("suspicion", 35);
  R.screen.n_me_args = 3;
  me_flow_intro(&R, intro, sizeof intro);
  CHECK(!intro[0], "jobin stages have no intro");
  /* the round is the battle screen's fight menu (lorenzo 2026-11-23): no encounter screen is pushed; the four moves and their texts go to it */
  R.screen.option_ok[1] = false;
  n_duel_asks = 0;
  CHECK(me_flow_open(&R, chosen, NULL), "jobin round opens");
  CHECK(g_depth == 0 && n_duel_asks == 1 && g_duel_pick, "jobin: the round asks the fight menu, not an encounter screen (depth %d, asks %d)", g_depth, n_duel_asks);
  CHECK(!strcmp(g_duel.name[0], "Horn Lock") && !strcmp(g_duel.name[1], "Dig In") && !strcmp(g_duel.name[2], "Flank") && !strcmp(g_duel.name[3], "Stand Trick"), "jobin: the four moves %s/%s/%s/%s", g_duel.name[0], g_duel.name[1], g_duel.name[2], g_duel.name[3]);
  CHECK(!strcmp(g_duel.desc[0], "Beats Flank, loses to Dig In") && strstr(g_duel.desc[3], "Suspicion") && !strstr(g_duel.desc[3], "{{"), "jobin: the moves' texts: %s / %s", g_duel.desc[0], g_duel.desc[3]);
  CHECK(g_duel.ok[0] && !g_duel.ok[1] && g_duel.ok[2] && g_duel.ok[3], "jobin: what the round allows");
  g_duel_pick(3, g_duel_arg);
  CHECK(n_got == 1 && got.option == 3 && !got.selected[0], "jobin: Stand Trick %d '%s'", got.option, got.selected);
  g_depth = n_got = 0;
  run_at(GC_ME_JOBIN, 1);
  R.screen.me_stage = GC_ME_STAGE_JOBIN_KEEP;
  for (int i = 0; i < 2; i++) R.screen.option_ok[i] = true;
  R.screen.me_args[0] = pr_arg_int("bonus", 0);
  R.screen.n_me_args = 1;
  me_flow_set_jobin_pose(2);   /* the field shows him defeated: the encounter screen still has him seated */
  CHECK(me_flow_open(&R, chosen, NULL), "jobin keep opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil >= 1 && !strcmp(g_sil_key[0], "images/trainer/custom/jobin_screen"), "jobin: the beetle he offers draws him seated: %d %s", n_sil, g_sil_key[0]);
  me_flow_set_jobin_pose(0);
  draw(1);
  CHECK(has_text(1, "Keep it") && has_text(1, "Give it back"), "jobin: the loan's two answers");
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 1, "jobin: the second answer %d", got.option);
  g_depth = n_got = 0;
  run_at(GC_ME_JOBIN, 1);
  R.screen.me_stage = GC_ME_STAGE_JOBIN_CHARCOAL;
  R.screen.n_options = 1;
  R.screen.option_ok[0] = true;
  R.screen.option_pick[0] = GC_PICK_MEMBER;
  CHECK(me_flow_open(&R, chosen, NULL), "jobin charcoal opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil >= 1 && !strcmp(g_sil_key[0], "images/trainer/custom/jobin_screen"), "jobin: the Charcoal's party screen draws him seated: %d %s", n_sil, g_sil_key[0]);
  press(BTN_CANCEL);
  CHECK(n_got == 0, "jobin: the Charcoal's party screen cannot be backed out of");
  g_depth = n_got = 0;


  /* Tonio's Trattoria (lorenzo 2026-12-20): the first screen (his sprite, the title and query, the two options with the price in the tooltip, a Pokemon to eat),
   * then the menu after a meal (the same two options in the words of a second round, no intro, his sprite still there) */
  run_at(GC_ME_TONIO, 2);
  R.money = 5000;                   /* the party screen only lets a Pokemon eat when the money is there (gc_tonio_pick_ok) */
  R.screen.option_pick[0] = GC_PICK_MEMBER;
  money_arg(0, "price", 710);
  me_flow_intro(&R, intro, sizeof intro);
  CHECK(strstr(intro, "trattoria") != NULL, "tonio intro: %s", intro);
  CHECK(me_flow_open(&R, chosen, NULL), "tonio opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil >= 1 && !strcmp(g_sil_key[0], "images/trainer/custom/tonio"), "tonio: the encounter screen draws his sprite: %d %s", n_sil, g_sil_key[0]);
  CHECK(has_text(0, "Tonio's Trattoria") && has_text(0, "Who would like a plate?"), "tonio: title and query");
  draw(1);
  CHECK(has_text(1, "Order a meal") && has_text(1, "Leave") && !find_text(1, "{{"), "tonio: the two options");
  CHECK(has_text(1, "710") && has_text(1, "1 HP") && has_text(1, "+2 levels"), "tonio: the first option's tooltip names the price, the 1 HP and the 2 levels");
  press(BTN_ACTION);                /* a party screen: Pikachu is slot 0 */
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 0 && got.b == 0 && !got.selected[0], "tonio: Pikachu eats (the core says the line): %d %d '%s'", got.option, got.b, got.selected);
  g_depth = n_got = 0;
  run_at(GC_ME_TONIO, 2);
  R.money = 5000;
  R.screen.option_pick[0] = GC_PICK_MEMBER;
  money_arg(0, "price", 710);
  CHECK(me_flow_open(&R, chosen, NULL), "tonio opens again");
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 1 && !got.selected[0], "tonio: leaving says nothing here (the core's outro does) '%s'", got.selected);
  g_depth = n_got = 0;
  run_at(GC_ME_TONIO, 2);
  R.money = 5000;
  R.screen.me_stage = GC_ME_STAGE_TONIO_MENU;
  R.screen.option_pick[0] = GC_PICK_MEMBER;
  money_arg(0, "price", 710);
  me_flow_intro(&R, intro, sizeof intro);
  CHECK(!intro[0], "tonio menu has no intro: %s", intro);
  CHECK(me_flow_open(&R, chosen, NULL), "tonio menu opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil >= 1 && !strcmp(g_sil_key[0], "images/trainer/custom/tonio") && has_text(0, "Another plate?"), "tonio menu: his sprite and the second-round query: %d %s", n_sil, g_sil_key[0]);
  draw(1);
  CHECK(has_text(1, "Another plate") && has_text(1, "That's enough") && !find_text(1, "{{") && has_text(1, "710"), "tonio menu: the two options with the price");
  press(BTN_ACTION);
  press(BTN_DOWN);
  press(BTN_ACTION);                /* Lapras (slot 1) for another plate */
  CHECK(n_got == 1 && got.option == 0 && got.b == 1 && !got.selected[0], "tonio menu: another plate for Lapras: %d %d", got.option, got.b);
  g_depth = n_got = 0;
  run_at(GC_ME_TONIO, 2);
  R.screen.me_stage = GC_ME_STAGE_TONIO_MENU;
  R.screen.option_pick[0] = GC_PICK_MEMBER;
  R.screen.option_ok[0] = false;    /* nobody left who can eat or pay */
  money_arg(0, "price", 710);
  CHECK(me_flow_open(&R, chosen, NULL), "tonio menu opens with nobody left");
  press(BTN_UP);                    /* the cursor starts on the first row that can be taken ("That's enough"); up goes to the greyed-out plate */
  press(BTN_ACTION);
  CHECK(n_got == 0 && g_depth == 1, "tonio menu: a greyed-out plate cannot be chosen: %d opt %d b %d depth %d", n_got, got.option, got.b, g_depth);
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 1, "tonio menu: only leaving is left: %d", got.option);
  g_depth = n_got = 0;

  /* the Pillar Men: their own texts, three plain options, and three black silhouettes of the fighters on the top screen */
  run_at(GC_ME_PILLAR_MEN, 3);
  me_flow_intro(&R, intro, sizeof intro);
  CHECK(!strcmp(intro, "Three shadows rise in the dark.$A Bizarre Foe appears!"), "pillar intro: %s", intro);
  CHECK(me_flow_open(&R, chosen, NULL), "pillar question opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil == 3, "three silhouettes: %d", n_sil);
  CHECK(!strcmp(g_sil_key[0], "images/trainer/custom/esidisi") && !strcmp(g_sil_key[1], "images/trainer/custom/wamuu") &&
            !strcmp(g_sil_key[2], "images/trainer/custom/kars"),
        "in the order of the options");
  CHECK(g_sil_tint[0] == 0x000000FFu && g_sil_tint[1] == 0x000000FFu && g_sil_tint[2] == 0x000000FFu, "drawn black");
  draw(1);
  CHECK(has_text(1, "Esidisi") && has_text(1, "Wamuu") && has_text(1, "Kars"), "the three fighters");
  CHECK(has_text(1, "easy fight"), "the highlighted tooltip");
  press(BTN_DOWN);
  press(BTN_DOWN);
  draw(1);
  CHECK(has_text(1, "brutal fight"), "the last tooltip");
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 2 && got.b == 0 && !strcmp(got.selected, "You step up to Kars!"), "Kars: %d '%s'", got.option, got.selected);
  /* an encounter that is not the Pillar Men draws no silhouettes */
  run_at(GC_ME_SLUMBERING_SNORLAX, 3);
  CHECK(me_flow_open(&R, chosen, NULL), "another encounter opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil == 0, "no silhouettes elsewhere");

  /* intro sprites, laid out as upstream's MysteryEncounterIntroVisuals does */
  run_at(GC_ME_FIELD_TRIP, 3); /* three sprites without an offset: spaced over -40..40, 27 px apart, centre 4 right of the middle */
  CHECK(me_flow_open(&R, chosen, NULL), "field trip opens for its sprites");
  n_sil = 0;
  draw(0);
  CHECK(n_sil == 3, "field trip: three sprites: %d", n_sil);
  CHECK(!strcmp(g_sil_key[0], "images/trainer/preschooler_m") && !strcmp(g_sil_key[1], "images/mystery-encounters/field_trip_teacher") &&
            !strcmp(g_sil_key[2], "images/trainer/preschooler_f"),
        "field trip: the keys: %s %s %s", g_sil_key[0], g_sil_key[1], g_sil_key[2]);
  CHECK(g_sil_x[0] == 160 + -40 + 0.5f * 27 + 4 && g_sil_x[1] == 160 + -40 + 1.5f * 27 + 4 && g_sil_x[2] == 160 + -40 + 2.5f * 27 + 4,
        "field trip: spaced: %g %g %g", g_sil_x[0], g_sil_x[1], g_sil_x[2]);
  CHECK(g_sil_y[0] == 164 && g_sil_tint[0] == 0xFFFFFFFFu && g_sil_scale[0] == 1, "field trip: floor, no shading, native size");
  run_at(GC_ME_LOST_AT_SEA, 3); /* one sprite with an offset */
  CHECK(me_flow_open(&R, chosen, NULL), "lost at sea opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil == 1 && g_sil_x[0] == 160 + 4 + 20 && g_sil_y[0] == 164 + 3, "buoy at its offset: %d %g %g", n_sil, g_sil_x[0], g_sil_y[0]);
  run_at(GC_ME_THE_POKEMON_SALESMAN, 3); /* the run-time Pokemon keeps its place: one sprite drawn, spaced as one of two */
  CHECK(me_flow_open(&R, chosen, NULL), "salesman opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil == 1 && g_sil_x[0] == 160 + -40 + 0.5f * 40 + 4, "salesman at the left half: %d %g", n_sil, g_sil_x[0]);
  run_at(GC_ME_TRASH_TO_TREASURE, 3); /* scaled, shaded */
  CHECK(me_flow_open(&R, chosen, NULL), "trash opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil == 1 && !strcmp(g_sil_key[0], "images/pokemon/569-gigantamax") && g_sil_scale[0] == 1.5f && g_sil_tint[0] == 0x999999FFu,
        "garbodor: %d %s %g %08x", n_sil, g_sil_key[0], g_sil_scale[0], g_sil_tint[0]);
  /* Actual source labels, the cost token and both battle-introduction pages. */
  use_source_locales=true;run_at(GC_ME_TRASH_TO_TREASURE,2);R.n_party=3;mon(2,SPECIES_ID_MEW,30,40,40);
  gc_mystery_setup_screen(&R);
  CHECK(R.screen.n_options==2&&R.screen.option_ok[0]&&R.screen.option_ok[1],"both trash options work with an empty inventory");
  CHECK(me_flow_open(&R,chosen,NULL),"trash source question opens");press(BTN_DOWN);draw(1);
  CHECK(has_text(1,"Dig for Valuables")&&has_text(1,"2.5"),"digging shows source reward/cost description");
  press(BTN_UP);press(BTN_ACTION);
  CHECK(n_got==1&&got.option==0&&strstr(got.selected,"You wander around the heap")&&strstr(got.selected,"Suddenly, the garbage shifts!"),"investigation includes the Garbodor reveal: %s",got.selected);
  use_source_locales=false;
  run_at(GC_ME_ABSOLUTE_AVARICE, 3); /* 11 item icons from the items atlas, at the item base (-19, +2) plus their offsets */
  CHECK(me_flow_open(&R, chosen, NULL), "avarice opens");
  n_sil = 0;
  draw(0);
  CHECK(n_sil == 11 && !strcmp(g_sil_key[0], "items:lum_berry") && g_sil_x[0] == 160 + 4 + 7 && g_sil_y[0] == 164 + 2 - 14,
        "avarice berries: %d %s %g %g", n_sil, g_sil_key[0], g_sil_x[0], g_sil_y[0]);
  {
    me_intro_sprite sp[ME_MAX_INTRO];
    int drawn = 0;
    for (int t = 0; t < GC_ME_COUNT; t++) { /* nothing overflows, nothing is placed off the screen, every key is a known folder */
      const int n = me_flow_intro_sprites(t, 160, 164, sp, ME_MAX_INTRO);
      drawn += n > 0;
      for (int i = 0; i < n; i++)
        CHECK(sp[i].x > 40 && sp[i].x < 280 && sp[i].y > 100 && sp[i].y < 200 &&
                  (!strncmp(sp[i].key, "images/", 7) || !strcmp(sp[i].key, "items")),
              "sprite %d of encounter %d placed on the screen: %s %g %g", i, t, sp[i].key, sp[i].x, sp[i].y);
    }
    CHECK(drawn == 27, "27 encounters draw an intro (24 upstream ones, D'Arby, Jobin and Tonio): %d", drawn);
  }

  /* Training Session: the Pokemon, then one of the 25 natures (scrolling list) or its abilities */
  run_at(GC_ME_TRAINING_SESSION, 3);
  R.screen.option_pick[1] = GC_PICK_MEMBER_NATURE;
  R.screen.option_pick[2] = GC_PICK_MEMBER_ABILITY;
  CHECK(me_flow_open(&R, chosen, NULL), "training opens");
  press(BTN_DOWN);
  press(BTN_ACTION);
  draw(1);
  CHECK(has_text(1, "Pikachu  Lv.30"), "the party list first");
  press(BTN_ACTION); /* Pikachu */
  draw(1);
  CHECK(has_text(1, "nature:hardy (new)") && !has_text(1, "nature:nature"), "the nature list starts at Hardy, new without a dex");
  for (int i = 0; i < 24; i++) press(BTN_DOWN);
  press(BTN_ACTION); /* the 25th */
  CHECK(n_got == 1 && got.option == 1 && got.b == 0 && got.c == 24, "last nature: %d %d %d", got.option, got.b, got.c);
  CHECK(!strcmp(gc_nature_key(24), "nature:quirky"), "nature key table");
  run_at(GC_ME_TRAINING_SESSION, 3);
  R.screen.option_pick[1] = GC_PICK_MEMBER_NATURE;
  R.screen.option_pick[2] = GC_PICK_MEMBER_ABILITY;
  CHECK(me_flow_open(&R, chosen, NULL), "training opens again");
  press(BTN_DOWN);
  press(BTN_DOWN);
  press(BTN_ACTION);
  press(BTN_ACTION);
  draw(1);
  CHECK(has_text(1, "Ability9"), "Pikachu's first ability (Static): %s", "list");
  press(BTN_CANCEL);
  draw(1);
  CHECK(has_text(1, "Pikachu  Lv.30"), "B on the abilities goes back to the party");
  press(BTN_ACTION);
  press(BTN_DOWN);
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 2 && got.b == 0 && (got.c == 1 || got.c == 2), "an ability slot: %d %d %d", got.option, got.b, got.c);

  /* Teleporting Hijinks (texts not ported): tokens the screen does not carry never show their braces */
  run_at(GC_ME_TELEPORTING_HIJINKS, 3);
  CHECK(me_flow_open(&R, chosen, NULL), "teleporting opens");
  press(BTN_DOWN);
  draw(1);
  CHECK(!has_text(1, "{{") && has_text(1, "a Pokemon Helps"), "no raw tokens in the tooltip");

  /* The GTS must not silently pick offer zero. Exercise the actual generated offers and choice encoding. */
  run_at(GC_ME_GLOBAL_TRADE_SYSTEM, 4);
  gc_run_new(&R, GAME_MODES_CLASSIC, "mystery-ui-gts", 812);
  gc_starter starters[2] = {{.species = SPECIES_ID_PIKACHU, .tera_type = -1}, {.species = SPECIES_ID_LAPRAS, .tera_type = -1}};
  for (int k = 0; k < 2; k++) for (int j = 0; j < 6; j++) starters[k].ivs[j] = 15;
  const char* why = NULL;
  CHECK(gc_run_set_starters(&R, starters, 2, &why), "real GTS party: %s", why ? why : "");
  R.wave = 37;
  pr_run_reset_seed(&R.run, R.wave);
  R.mystery_type = R.screen.mystery_type = GC_ME_GLOBAL_TRADE_SYSTEM;
  R.screen.kind = GC_SCREEN_MYSTERY;
  gc_mystery_setup_screen(&R);
  CHECK(R.screen.option_pick[0] == GC_PICK_MEMBER_TRADE && R.screen.option_pick[2] == GC_PICK_MEMBER_ITEM, "both GTS second picks exposed");
  const pr_rng before_preview = R.run.rng;
  for (int offer = 0; offer < 3; offer++) {
    g_depth = n_got = 0;
    CHECK(me_flow_open(&R, chosen, NULL), "GTS offer %d", offer);
    press(BTN_ACTION); /* party */
    press(BTN_ACTION); /* member 0 */
    draw(0);
    CHECK(has_text(0, "Choose a trade offer."), "GTS asks before committing");
    CHECK(n_got == 0, "no automatic trade");
    press(BTN_CANCEL);
    CHECK(n_got == 0 && g_depth == 1, "back to party without a trade");
    press(BTN_ACTION);
    for (int i = 0; i < offer; i++) press(BTN_DOWN);
    press(BTN_ACTION);
    CHECK(n_got == 1 && got.option == 0 && got.b == 0 && got.c == offer, "GTS offer ordinal %d transmitted (%d)", offer, got.c);
    CHECK(!memcmp(&before_preview, &R.run.rng, sizeof before_preview), "preview and navigation preserve run RNG");
  }
  /* Transferable items beyond the screen's row capacity remain reachable, with actual variant names. */
  R.n_items = 0;
  for (int i = 0; i < 18; i++) gc_item_add(&R, "ATTACK_TYPE_BOOSTER", i, R.party[0].b.id, 1);
  for (int i = 0; i < 11; i++) gc_item_add(&R, "BERRY", i, R.party[0].b.id, 1);
  gc_item_add(&R, "BASE_STAT_BOOSTER", STAT_ATK, R.party[0].b.id, 1); /* not transferable */
  int held[GC_MAX_ITEMS];
  const int n_held = gc_gts_held_items(&R, 0, held);
  CHECK(n_held == 29, "only transferable held items: %d", n_held);
  g_depth = n_got = 0;
  CHECK(me_flow_open(&R, chosen, NULL), "item trade opens");
  press(BTN_DOWN); press(BTN_DOWN); press(BTN_ACTION); press(BTN_ACTION);
  draw(0);
  CHECK(has_text(0, "Choose an item to trade."), "item picker");
  CHECK(n_got == 0, "does not give away the first item");
  for (int i = 0; i < ME_MAX_OPTIONS - 2; i++) press(BTN_DOWN);
  draw(1);
  CHECK(has_text(1, "Next page"), "all inventory pages available");
  press(BTN_ACTION);
  press(BTN_DOWN); /* ordinal 24 */
  press(BTN_ACTION);
  CHECK(n_got == 1 && got.option == 2 && got.b == 0 && got.c == 24, "second page sends held-item ordinal 24: %d", got.c);
  const gc_item traded = R.items[held[24]];
  bool ok = false;
  gc_rq_reset(&gc_int(&R)->rq);
  CHECK(gc_mystery_execute(&R, got.option, got.b, got.c, &why, &ok) && ok, "real item-trade handler accepts the UI choice");
  bool remains = false;
  for (int i = 0; i < R.n_items; i++) remains |= R.items[i].pokemon_id == traded.pokemon_id && R.items[i].arg == traded.arg && !strcmp(R.items[i].key, traded.key);
  CHECK(!remains, "the selected item, rather than item zero, was consumed");
  gc_run_until_screen(&R);
  CHECK(R.screen.kind == GC_SCREEN_REWARD && R.screen.n_options == 1, "upgraded item reaches the reward screen");

  /* Delibird-y: Give Food and Give an Item ask for the Pokemon and then for the held item (upstream's two lists); the choice carries both and the
   * result text names the item. The real encounter code then runs on that choice. */
  {
    use_source_locales = true;
    g_depth = n_got = 0;
    gc_run_new(&R, GAME_MODES_CLASSIC, "mystery-ui-delibirdy", 813);
    CHECK(gc_run_set_starters(&R, starters, 2, &why), "real Delibird-y party: %s", why ? why : "");
    R.wave = 37;
    R.money = 1000000;
    pr_run_reset_seed(&R.run, R.wave);
    R.n_items = 0;
    gc_item_add(&R, "WIDE_LENS", -1, R.party[1].b.id, 1);
    gc_item_add(&R, "BERRY", BERRY_TYPE_SITRUS, R.party[1].b.id, 2);
    gc_item_add(&R, "BERRY", BERRY_TYPE_LUM, R.party[1].b.id, 1);
    gc_item_add(&R, "LEFTOVERS", -1, R.party[0].b.id, 1);
    R.mystery_type = R.screen.mystery_type = GC_ME_DELIBIRDY;
    R.screen.kind = GC_SCREEN_MYSTERY;
    gc_mystery_setup_screen(&R);
    CHECK(R.screen.n_options == 3 && R.screen.option_ok[0] && R.screen.option_ok[1] && R.screen.option_ok[2], "three Delibird-y options are on");
    CHECK(R.screen.option_pick[0] == GC_PICK_NONE && R.screen.option_pick[1] == GC_PICK_MEMBER_ITEM && R.screen.option_pick[2] == GC_PICK_MEMBER_ITEM,
          "both item options ask for a Pokemon and an item");
    me_intro_sprite sprites[ME_MAX_INTRO];
    CHECK(me_flow_intro_sprites(GC_ME_DELIBIRDY, 160, 164, sprites, ME_MAX_INTRO) == 3 && !strcmp(sprites[0].key, "images/pokemon/225"),
          "three Delibird sprites");
    CHECK(me_flow_open(&R, chosen, NULL), "Delibird-y opens");
    draw(0);
    CHECK(has_text(0, "Delibir-dy") && has_text(0, "What will you give them?"), "title and query");
    draw(1);
    CHECK(has_text(1, "Give Money") && has_text(1, "Give Food") && has_text(1, "Give an Item"), "the three options");

    /* Give Money asks for nothing */
    press(BTN_ACTION);
    CHECK(n_got == 1 && got.option == 0 && g_depth == 0 && strstr(got.selected, "You toss the money to the Delibirds"), "Give Money answers at once: %s", got.selected);

    /* Give Food: Pikachu holds no food (its row cannot be taken); Lapras holds a Wide Lens and two kinds of berry */
    g_depth = n_got = 0;
    CHECK(me_flow_open(&R, chosen, NULL), "reopens");
    press(BTN_DOWN); press(BTN_ACTION);
    press(BTN_UP); /* the cursor starts on Lapras, the first row that can be taken */
    const int errors_before = n_error;
    press(BTN_ACTION);
    CHECK(n_error == errors_before + 1 && n_got == 0 && g_depth == 1, "a Pokemon without food cannot be taken");
    press(BTN_DOWN); press(BTN_ACTION);
    draw(0);
    CHECK(has_text(0, "Select an item to give.") && g_depth == 1 && n_got == 0, "the second list asks for the item");
    draw(1);
    const gm_item_ui* sitrus = gm_item_ui_find("BERRY", BERRY_TYPE_SITRUS);
    const gm_item_ui* lum = gm_item_ui_find("BERRY", BERRY_TYPE_LUM);
    const gm_item_ui* lens = gm_item_ui_find("WIDE_LENS", -1);
    CHECK(sitrus && lum && lens && has_text(1, sitrus->name) && has_text(1, lum->name) && !has_text(1, lens->name), "only the food of the chosen Pokemon is listed");
    press(BTN_CANCEL);
    CHECK(n_got == 0 && g_depth == 1, "B goes back to the party");
    press(BTN_ACTION);
    press(BTN_DOWN);
    press(BTN_ACTION);
    CHECK(n_got == 1 && got.option == 1 && got.b == 1 && got.c == 1, "the second berry of slot 1: option %d b %d c %d", got.option, got.b, got.c);
    CHECK(lum && strstr(got.selected, lum->name) && strstr(got.selected, "to the Delibirds"), "the result names the berry: %s", got.selected);
    gc_rq_reset(&gc_int(&R)->rq);
    bool done = false;
    CHECK(gc_mystery_execute(&R, got.option, got.b, got.c, &why, &done) && done, "the real Give Food accepts the UI choice");
    gc_run_until_screen(&R);
    CHECK(gc_item_stack(&R, "CANDY_JAR") == 1 && gc_item_stack(&R, "BERRY") == 2 && gc_item_stack(&R, "WIDE_LENS") == 1,
          "a Candy Jar for one Lum Berry, the Sitrus Berries and the Wide Lens stay");

    /* Give an Item: Lapras's berries are food, so its list is the Wide Lens alone (not the transferable items the GTS lists) */
    g_depth = n_got = 0;
    R.mystery_type = R.screen.mystery_type = GC_ME_DELIBIRDY;
    R.screen.kind = GC_SCREEN_MYSTERY;
    gc_mystery_setup_screen(&R);
    CHECK(me_flow_open(&R, chosen, NULL), "reopens for Give an Item");
    press(BTN_DOWN); press(BTN_DOWN); press(BTN_ACTION);
    press(BTN_DOWN); /* Pikachu (Leftovers) and Lapras (Wide Lens) can both be taken */
    press(BTN_ACTION);
    draw(1);
    CHECK(n_got == 0 && has_text(1, lens->name) && !has_text(1, sitrus->name), "Give an Item lists the Wide Lens, not the berries");
    press(BTN_ACTION);
    CHECK(n_got == 1 && got.option == 2 && got.b == 1 && got.c == 0 && strstr(got.selected, lens->name),
          "the Wide Lens of slot 1: option %d b %d c %d: %s", got.option, got.b, got.c, got.selected);
    gc_rq_reset(&gc_int(&R)->rq);
    done = false;
    CHECK(gc_mystery_execute(&R, got.option, got.b, got.c, &why, &done) && done, "the real Give an Item accepts the UI choice");
    gc_run_until_screen(&R);
    CHECK(gc_item_stack(&R, "HEALING_CHARM") == 1 && gc_item_stack(&R, "WIDE_LENS") == 0 && gc_item_stack(&R, "BERRY") == 2, "a Healing Charm for the Wide Lens");
    use_source_locales = false;
  }

  /* Field Trip must transmit the original moveset slot after omitting empty rows. */
  run_at(GC_ME_FIELD_TRIP, 3);
  R.party[0].b.n_moves = 3;
  R.party[0].b.moves[0] = MOVE_ID_TACKLE;
  R.party[0].b.moves[1] = 0;
  R.party[0].b.moves[2] = MOVE_ID_SURF;
  R.screen.option_pick[0] = GC_PICK_MEMBER_MOVE;
  CHECK(me_flow_open(&R, chosen, NULL), "sparse move picker");
  press(BTN_ACTION); press(BTN_ACTION); press(BTN_DOWN); press(BTN_ACTION);
  CHECK(n_got == 1 && got.c == 2, "actual move slot retained (%d)", got.c);

  /* Markup is rendered rather than printed; long descriptions/tooltips can be read without drawing over the windows. */
  static me_args long_text;
  memset(&long_text, 0, sizeof long_text);
  snprintf(long_text.title, sizeof long_text.title, "Details");
  snprintf(long_text.description, sizeof long_text.description, "@[TOOLTIP_TITLE]{First}\nSecond\nThird\nFourth\nFifth\nSixth\nLast description");
  snprintf(long_text.query, sizeof long_text.query, "What will you do?");
  snprintf(long_text.options[0].label, ME_LABEL_LEN, "Read");
  snprintf(long_text.options[0].tooltip, ME_TOOLTIP_LEN, "Tip1\nTip2\nTip3\nTip4\nTip5\nLast tip");
  long_text.options[0].ok = true;
  long_text.n = 1;
  long_text.n_intro = 1;
  snprintf(long_text.intro[0].key, ME_SPRITE_LEN, "images/mystery-encounters/field_trip_teacher");
  long_text.intro[0].x = 160; long_text.intro[0].y = 164; long_text.intro[0].scale = 1;
  g_frame.src_h = g_frame.src_w = 96;
  n_sil = 0;
  g_depth = 0;
  CHECK(me_screen_open(&long_text), "long text opens");
  draw(0);
  {
    /* the sprite (96 high at the zoom it was drawn at) stands on the window's floor, under the question, inside the 400x240 top screen */
    const drawn_t* q = find_text(0, "What will you do?");
    const float sprite_top = 226 - me_screen_intro_zoom() * g_sil_scale[0] * 96 - (164 - g_sil_y[0]) * me_screen_intro_zoom();
    CHECK(me_screen_intro_zoom() > 1.0f, "the sprite is drawn bigger than native where the window has the room: %g", me_screen_intro_zoom());
    CHECK(n_sil == 1 && q && me_screen_intro_zoom() > 0 && sprite_top >= q->y, "art fits below description and query (top %g, question %g)", sprite_top, q ? q->y : -1.0f);
  }
  CHECK(has_text(0, "First") && !has_text(0, "@[") && !has_text(0, "Last description"), "first description page, no raw markup");
  draw(1);
  CHECK(has_text(1, "Tip1") && !has_text(1, "Last tip") && has_text(1, "Details 1/2"), "tooltip is paged");
  press(BTN_RIGHT);
  draw(0);
  CHECK(has_text(0, "Last description") && has_text(0, "What will you do?"), "last description and question reachable");
  draw(1);
  CHECK(has_text(1, "Last tip") && has_text(1, "Details 2/2"), "last tooltip reachable");
  for (int i = 0; i < n_drawn; i++) CHECK(g_drawn[i].y < 240, "text stays on the bottom screen: %g", g_drawn[i].y);
  press(BTN_LEFT);
  draw(1);
  CHECK(has_text(1, "Tip1"), "details can be reread");

  g_frame.src_h = g_frame.src_w = 0;

  /* The Expert Pokemon Breeder: each option is named after its Pokemon, and its tooltip is built in code (upstream's onInit): tooltipBase, then
   * eggsTooltip for the Rare eggs and again for the Common ones, each naming "N Rare Eggs" / "N Common Eggs" (a single one without the plural) */
  {
    use_source_locales = true;
    g_depth = n_got = 0;
    gc_run_new(&R, GAME_MODES_CLASSIC, "mystery-ui-breeder", 817);
    CHECK(gc_run_set_starters(&R, starters, 2, &why), "real Breeder party: %s", why ? why : "");
    R.wave = 37;
    pr_run_reset_seed(&R.run, R.wave);
    R.party[2] = R.party[0];
    R.party[2].b.id = R.party[0].b.id + 100;
    R.party_order[2] = 2;
    R.n_party = 3;
    R.party[0].b.friendship = 10;
    R.party[1].b.friendship = 20;
    R.party[2].b.friendship = 30;
    R.mystery_type = R.screen.mystery_type = GC_ME_THE_EXPERT_POKEMON_BREEDER;
    R.screen.kind = GC_SCREEN_MYSTERY;
    gc_mystery_setup_screen(&R);
    CHECK(R.screen.n_options == 3 && R.screen.option_ok[0] && R.screen.option_ok[1] && R.screen.option_ok[2], "three Breeder options are on");
    int commons[3], rares[3];
    for (int i = 0; i < 3; i++) gc_breeder_eggs(&R.party[i], &commons[i], &rares[i]);
    CHECK(me_flow_open(&R, chosen, NULL), "the Breeder opens");
    draw(0);
    CHECK(has_text(0, "The Expert Pokémon Breeder"), "title");
    for (int i = 0; i < 3; i++) {
      draw(1);
      char want[64];
      CHECK(!has_text(1, "{{") && !has_text(1, "a pokemon"), "no raw token or placeholder in the tooltip of option %d", i + 1);
      static const char* const named[3] = {"Pikachu", "Lapras", "Pikachu"};   /* the least friendship first */
      snprintf(want, sizeof want, "(+) Gain Friendship with %s", named[i]);
      CHECK(has_text(1, "(-) Tough Battle") && has_text(1, want), "option %d: %s", i + 1, want);
      if (rares[i] > 0) {
        snprintf(want, sizeof want, "(+) Earn %d Rare Egg%s", rares[i], rares[i] == 1 ? "" : "s");
        CHECK(has_text(1, want), "option %d: %s", i + 1, want);
      } else {
        CHECK(!has_text(1, "Rare Egg"), "option %d: no Rare line without Rare eggs", i + 1);
      }
      if (commons[i] > 0) {
        snprintf(want, sizeof want, "(+) Earn %d Common Egg%s", commons[i], commons[i] == 1 ? "" : "s");
        CHECK(has_text(1, want), "option %d: %s", i + 1, want);
      } else {
        CHECK(!has_text(1, "Common Egg"), "option %d: no Common line without Common eggs", i + 1);
      }
      press(BTN_DOWN);
    }
  }

  /* A Trainer's Test: onInit picks one of five stat trainers; the intro, the accept and the decline lines are the picked trainer's own, the sprites are its
   * signature Pokemon and the trainer, and the outro tokens are the core's */
  {
    use_source_locales = true;
    static const struct { const char* intro; const char* accept; const char* decline; const char* mon; const char* trainer; } T[5] = {
        {"Yo, Trainer! My name’s Buck.", "Whoooo, I’m getting fired up!", "Darn, it looks like your", "images/pokemon/344", "images/trainer/buck"},
        {"Hello, my name’s Cheryl.", "I hope you’re ready!", "I understand, it looks like your team", "images/pokemon/242", "images/trainer/cheryl"},
        {"I’m Marley.", "… I see.", "Your Pokémon look hurt…", "images/pokemon/59", "images/trainer/marley"},
        {"Hi! I’m Mira!", "You’ll battle Mira?", "Aww, no battle?", "images/pokemon/65", "images/trainer/mira"},
        {"I’m Riley.", "That look you have…", "I understand, your team looks beat up.", "images/pokemon/448", "images/trainer/riley"}};
    for (int pick = 0; pick < 5; pick++) {
      for (int opt = 0; opt < 2; opt++) {
        g_depth = n_got = 0;
        gc_run_new(&R, GAME_MODES_CLASSIC, "mystery-ui-trtest", 818);
        CHECK(gc_run_set_starters(&R, starters, 2, &why), "real Trainer's Test party: %s", why ? why : "");
        R.wave = 150;
        pr_run_reset_seed(&R.run, R.wave);
        R.mystery_type = R.screen.mystery_type = GC_ME_A_TRAINERS_TEST;
        R.screen.kind = GC_SCREEN_MYSTERY;
        gc_mystery_setup_screen(&R);
        int at = -1;
        for (int i = 0; i < R.screen.n_me_args; i++)
          if (!strcmp(R.screen.me_args[i].name, "trainerPick")) at = i;
        CHECK(at >= 0 && R.screen.n_options == 2 && R.screen.option_ok[0] && R.screen.option_ok[1], "Trainer's Test: the pick and both options come with the screen");
        R.screen.me_args[at].v = (uint32_t)pick;   /* the app words whatever the core picked: every trainer is checked */
        char tt_intro[600];
        me_flow_intro(&R, tt_intro, sizeof tt_intro);
        CHECK(strstr(tt_intro, "An extremely strong Trainer approaches you") && strstr(tt_intro, T[pick].intro) && !strstr(tt_intro, "{{"),
              "pick %d intro: %s", pick, tt_intro);
        me_intro_sprite sp[ME_MAX_INTRO];
        const int n_sp = me_flow_trtest_sprites(&R, 160, 164, sp, ME_MAX_INTRO);
        CHECK(n_sp == 2 && !strcmp(sp[0].key, T[pick].mon) && !strcmp(sp[1].key, T[pick].trainer) && sp[0].x == 160 + 4 + 22 && sp[0].y == 164 - 2 &&
                  sp[1].x == 160 + 4 - 24 && sp[1].y == 164 + 4,
              "pick %d sprites: %d %s %s", pick, n_sp, n_sp > 0 ? sp[0].key : "", n_sp > 1 ? sp[1].key : "");
        CHECK(me_flow_open(&R, chosen, NULL), "the Trainer's Test opens");
        n_sil = 0;
        draw(0);
        CHECK(n_sil == 2 && !strcmp(g_sil_key[0], T[pick].mon) && !strcmp(g_sil_key[1], T[pick].trainer), "pick %d: the opened screen draws the two sprites: %d %s %s", pick, n_sil,
              g_sil_key[0], g_sil_key[1]);
        CHECK(has_text(0, "A Trainer’s Test"), "title");
        draw(1);
        CHECK(has_text(1, "Accept the Challenge") && has_text(1, "Refuse the Challenge"), "the two options");
        if (opt) press(BTN_DOWN);
        press(BTN_ACTION);
        CHECK(n_got == 1 && got.option == opt && strstr(got.selected, opt ? T[pick].decline : T[pick].accept) && !strstr(got.selected, "{{"),
              "pick %d option %d answers with the trainer's line: %s", pick, opt, got.selected);
      }
    }
    use_source_locales = false;
  }

  /* Clowning Around: the first screen (intro lines, the Blacephalon in the description, Mr. Mime / Blacephalon / harlequin sprites), then the ability swap offer after the
   * shop: no intro (the clown's lines came as events), the prompt with the rolled ability, Yes and No; Yes asks for a Pokemon, backing out of that asks again, and
   * neither answer has a line of its own (the core says "abilityGained" and the outro) */
  {
    use_source_locales = true;
    g_depth = n_got = 0;
    memset(&got, 0, sizeof got);
    gc_run_new(&R, GAME_MODES_CLASSIC, "mystery-ui-clown", 818);
    CHECK(gc_run_set_starters(&R, starters, 2, &why), "real Clowning Around party: %s", why ? why : "");
    R.wave = 100;
    pr_run_reset_seed(&R.run, R.wave);
    R.mystery_type = R.screen.mystery_type = GC_ME_CLOWNING_AROUND;
    R.screen.kind = GC_SCREEN_MYSTERY;
    gc_mystery_setup_screen(&R);
    char clown_intro[600];
    me_flow_intro(&R, clown_intro, sizeof clown_intro);
    CHECK(strstr(clown_intro, "a clown?") && strstr(clown_intro, "Bumbling buffoon") && !strstr(clown_intro, "{{"), "Clowning Around intro: %s", clown_intro);
    me_intro_sprite sp[ME_MAX_INTRO];
    const int n_sp = me_flow_intro_sprites(GC_ME_CLOWNING_AROUND, 160, 164, sp, ME_MAX_INTRO);
    CHECK(n_sp == 3 && !strcmp(sp[0].key, "images/pokemon/122") && !strcmp(sp[1].key, "images/pokemon/806") && !strcmp(sp[2].key, "images/trainer/harlequin") &&
              sp[0].x == 160 + 4 - 25 && sp[1].x == 160 + 4 + 25 && sp[0].y == 164 - 3 && sp[2].y == 164 + 2 && sp[0].dark > 0.29f && sp[1].dark > 0.29f && sp[2].dark == 0.0f,
          "Mr. Mime, Blacephalon (tint .3) and the harlequin: %d %s %s", n_sp, n_sp > 0 ? sp[0].key : "", n_sp > 1 ? sp[1].key : "");
    CHECK(me_flow_open(&R, chosen, NULL), "Clowning Around opens");
    draw(0);
    CHECK(has_text(0, "Clowning Around") && !has_text(0, "{{"), "title");
    CHECK(has_text(0, "Something is off about this encounter"), "the description (its Blacephalon token is on a later page)");
    draw(1);
    CHECK(!has_text(1, "{{"), "no raw token");
    CHECK(has_text(1, "Battle the Clown") && has_text(1, "Remain Unprovoked") && has_text(1, "Return the Insults"), "the three options");
    press(BTN_ACTION);
    CHECK(n_got == 1 && got.option == 0 && strstr(got.selected, "pitiful") && !strstr(got.selected, "{{"), "the fight answers with its line: %s", got.selected);

    /* the offer after the shop */
    g_depth = n_got = 0;
    memset(&got, 0, sizeof got);
    gc_rq_reset(&gc_int(&R)->rq);
    gc_rq_unshift(&R, gc_rp(RP_ME_POST, GC_ME_CLOWNING_AROUND, 0, ABILITY_ID_INTIMIDATE));
    gc_run_until_screen(&R);
    CHECK(R.screen.kind == GC_SCREEN_MYSTERY && R.screen.me_stage == GC_ME_STAGE_ABILITY && R.screen.n_options == 2, "the offer's screen");
    char offer_intro[200];
    me_flow_intro(&R, offer_intro, sizeof offer_intro);
    CHECK(!offer_intro[0], "the offer has no intro: %s", offer_intro);
    CHECK(me_flow_open(&R, chosen, NULL), "the offer opens");
    draw(0);
    CHECK(has_text(0, "permanently teach a Pokémon the Intimidate ability") && !has_text(0, "{{"), "the prompt names the ability");
    draw(1);
    CHECK(has_text(1, "Yes") && has_text(1, "No") && !has_text(1, "Option"), "Yes and No");
    press(BTN_DOWN);
    press(BTN_ACTION);
    CHECK(n_got == 1 && got.option == 1 && !got.selected[0], "No: option %d [%s]", got.option, got.selected);
    /* Yes: the party; B asks again, a Pokemon (fainted or not) is taken */
    g_depth = n_got = 0;
    memset(&got, 0, sizeof got);
    R.party[0].b.hp = 0;
    CHECK(me_flow_open(&R, chosen, NULL), "the offer reopens");
    press(BTN_ACTION);
    CHECK(n_got == 0, "Yes alone answers nothing");
    draw(0);
    draw(1);
    CHECK(has_text(1, i18n_species_name(R.party[R.party_order[0]].b.species)) && has_text(1, i18n_species_name(R.party[R.party_order[1]].b.species)), "the party is listed");
    press(BTN_CANCEL);
    draw(0);
    CHECK(n_got == 0 && has_text(0, "permanently teach"), "backing out asks again");
    press(BTN_ACTION);
    press(BTN_ACTION);   /* the first Pokemon, fainted: still allowed */
    CHECK(n_got == 1 && got.option == 0 && got.b == R.party_order[0] && !got.selected[0], "Yes: option %d b %d [%s]", got.option, got.b, got.selected);
    {
      const gc_choice yes = {GC_CH_MYSTERY, (int16_t)got.option, (int16_t)got.b, 0};
      const char* clown_why = NULL;
      CHECK(gc_run_choose(&R, &yes, &clown_why), "the core takes the answer: %s", clown_why ? clown_why : "");
      CHECK(R.party[yes.b].b.custom_ability == ABILITY_ID_INTIMIDATE, "the ability is the Pokemon's now");
    }
    use_source_locales = false;
  }

  /* The Bug-Type Superfan: Show Your Bug-types words the page by the number of Bug types ("1 Bug-type", "3 Bug-types") and has no plain "selected"
   * page; Gift a Bug Item names the Quick Claw / Grip Claw / Bug booster in its tooltips, asks for the Pokemon and then the item (the prompt "Select an item to give."),
   * and answers with "You hand the Trainer a <item>." and the Trainer's thanks. */
  {
    use_source_locales = true;
    static const struct { int bugs; const char* page; } bands[] = {
        {1, "Huh? You only have 1 Bug-type"}, {3, "Hey, you’ve got 3 Bug-types!"}, {5, "What? You have 5 Bug-types?"}, {6, "Whoa! 6 Bug-types!"}};
    for (int b = 0; b < 4; b++) {
      g_depth = n_got = 0;
      gc_run_new(&R, GAME_MODES_CLASSIC, "mystery-ui-superfan", 818);
      CHECK(gc_run_set_starters(&R, starters, 2, &why), "real Superfan party: %s", why ? why : "");
      R.wave = 63;
      pr_run_reset_seed(&R.run, R.wave);
      for (int i = 2; i < 6; i++) {
        R.party[i] = R.party[0];
        R.party[i].b.id = R.party[0].b.id + 100 * (uint32_t)i;
        R.party_order[i] = (int8_t)i;
      }
      R.n_party = 6;
      for (int i = 0; i < 6; i++) R.party[i].b.species = i < bands[b].bugs ? SPECIES_ID_BEEDRILL : SPECIES_ID_SNORLAX;
      R.mystery_type = R.screen.mystery_type = GC_ME_BUG_TYPE_SUPERFAN;
      R.screen.kind = GC_SCREEN_MYSTERY;
      gc_mystery_setup_screen(&R);
      CHECK(R.screen.n_options == 3 && R.screen.option_ok[0] && R.screen.option_ok[1] && !R.screen.option_ok[2], "Superfan: the fight and the Bug types are on, the gift is not");
      CHECK(me_flow_open(&R, chosen, NULL), "the Superfan opens");
      draw(0);
      CHECK(has_text(0, "The Bug-Type Superfan"), "title");
      draw(1);
      CHECK(has_text(1, "Offer to Battle") && has_text(1, "Show Your Bug-types") && has_text(1, "Gift a Bug Item"), "the three options");
      press(BTN_DOWN);
      press(BTN_ACTION);
      CHECK(n_got == 1 && got.option == 1 && strstr(got.selected, bands[b].page) && !strstr(got.selected, "{{") && !strstr(got.selected, "You show the Trainer"),
            "%d Bug types: %s", bands[b].bugs, got.selected);
    }
    /* Gift a Bug Item: a Quick Claw on Snorlax (slot 5) and a Fire booster on slot 4 */
    g_depth = n_got = 0;
    gc_item_add(&R, "QUICK_CLAW", -1, R.party[5].b.id, 1);
    gc_item_add(&R, "ATTACK_TYPE_BOOSTER", POKEMON_TYPE_FIRE, R.party[4].b.id, 1);
    gc_mystery_setup_screen(&R);
    CHECK(R.screen.option_ok[2] && R.screen.option_pick[2] == GC_PICK_MEMBER_ITEM, "the gift is on with a Quick Claw");
    CHECK(me_flow_open(&R, chosen, NULL), "the Superfan reopens");
    draw(1);
    CHECK(!has_text(1, "{{"), "no raw token in the tooltips");
    press(BTN_DOWN); press(BTN_DOWN);
    draw(1);
    CHECK(has_text(1, "Give the Trainer a Quick Claw/Grip Claw/Silver Powder"), "the tooltip names the three items");
    press(BTN_ACTION);
    press(BTN_ACTION);   /* the cursor starts on the first row that can be taken: slot 5 */
    draw(0);
    CHECK(has_text(0, "Select an item to give.") && n_got == 0, "the item list asks for the item");
    const gm_item_ui* claw = gm_item_ui_find("QUICK_CLAW", -1);
    draw(1);
    CHECK(claw && has_text(1, claw->name), "the Quick Claw is listed");
    press(BTN_ACTION);
    CHECK(n_got == 1 && got.option == 2 && got.b == 5 && got.c == 0 && claw && strstr(got.selected, "You hand the Trainer a ") && strstr(got.selected, claw->name) &&
              strstr(got.selected, "for me?") && !strstr(got.selected, "{{"),
          "option %d b %d c %d: %s", got.option, got.b, got.c, got.selected);
    /* The move tutor after the win: no intro (battleWon came as an event), the prompt, the four moves with their details, a Pokemon, and no
     * text of its own; B is the cancel button (option 4) */
    {
      static const int moves[4] = {MOVE_ID_MEGAHORN, MOVE_ID_SIGNAL_BEAM, MOVE_ID_STICKY_WEB, MOVE_ID_U_TURN};
      g_depth = n_got = 0;
      memset(&got, 0, sizeof got);
      for (int k = 0; k < 4; k++) gc_int(&R)->superfan.tutor[k] = (uint16_t)moves[k];
      gc_int(&R)->superfan.tutor_pending = true;
      CHECK(gc_superfan_tutor_start(&R) && R.screen.me_stage == GC_ME_STAGE_TUTOR, "the tutor opens its screen");
      char tutor_intro[200];
      me_flow_intro(&R, tutor_intro, sizeof tutor_intro);
      CHECK(!tutor_intro[0], "the tutor has no intro: %s", tutor_intro);
      CHECK(me_flow_open(&R, chosen, NULL), "the tutor opens");
      draw(0);
      CHECK(has_text(0, "Select a move to teach"), "the prompt");
      draw(1);
      for (int k = 0; k < 4; k++) CHECK(has_text(1, i18n_move_name(moves[k])), "move %d is listed", k);
      CHECK(has_text(1, "Power") && !has_text(1, "{{") && !has_text(1, "Option"), "the highlighted move shows its details");
      press(BTN_DOWN);
      press(BTN_ACTION);   /* the second move: the Pokemon list */
      CHECK(n_got == 0, "a move alone answers nothing");
      draw(0);
      CHECK(has_text(0, "Choose a Pokemon."), "the Pokemon is asked for");
      press(BTN_ACTION);
      CHECK(n_got == 1 && got.option == 1 && got.b >= 0 && got.b < 6 && !got.selected[0], "move 1 for a Pokemon, no text: option %d b %d selected [%s]", got.option, got.b, got.selected);
      /* B on the list of moves is the cancel */
      g_depth = n_got = 0;
      CHECK(me_flow_open(&R, chosen, NULL), "the tutor reopens");
      press(BTN_CANCEL);
      CHECK(n_got == 1 && got.option == 4 && !got.selected[0], "B cancels: option %d [%s]", got.option, got.selected);
    }
    /* The Safari Zone's actions: no intro (the Pokemon's messages came as events), the Pokemon in front of the player on the top screen, the four
     * actions with their tooltips, the cursor where the core left it, and a line before ball, bait and mud ("safari.N.selected") but none for running */
    {
      gc_starter safari_party[2] = {{.species = SPECIES_ID_PIKACHU, .tera_type = -1}, {.species = SPECIES_ID_LAPRAS, .tera_type = -1}};
      for (int k = 0; k < 2; k++) for (int j = 0; j < 6; j++) safari_party[k].ivs[j] = 15;
      const char* safari_why = NULL;
      g_depth = n_got = 0;
      gc_run_new(&R, GAME_MODES_CLASSIC, "safari-ui", 812);
      CHECK(gc_run_set_starters(&R, safari_party, 2, &safari_why), "safari party: %s", safari_why ? safari_why : "");
      R.wave = 45; R.money = 100000;
      R.battle_type = BATTLE_TYPE_WILD;
      gc_rq_reset(&gc_int(&R)->rq);
      R.mystery_type = GC_ME_SAFARI_ZONE;
      gc_rq_unshift(&R, gc_rp(RP_MYSTERY, GC_ME_SAFARI_ZONE, GC_ME_GREAT, 0));
      gc_run_until_screen(&R);
      CHECK(R.screen.kind == GC_SCREEN_MYSTERY && R.screen.me_stage == GC_ME_STAGE_FIRST, "the Safari Zone's question");
      { gc_choice enter = {GC_CH_MYSTERY, 0, 0, 0}; CHECK(gc_run_choose(&R, &enter, &safari_why), "enter"); }
      CHECK(R.screen.me_stage == GC_ME_STAGE_SAFARI && R.screen.n_options == 4 && R.n_enemy == 1, "the actions screen");
      char safari_intro[200];
      me_flow_intro(&R, safari_intro, sizeof safari_intro);
      CHECK(!safari_intro[0], "the actions have no intro: %s", safari_intro);
      R.screen.slot = 2;   /* the core's cursor: the mud */
      R.enemy[0].b.species = SPECIES_ID_EEVEE;
      R.enemy[0].b.shiny = false;
      CHECK(me_flow_open(&R, chosen, NULL), "the actions open");
      n_sil = 0;
      draw(0);
      char want_key[64];
      snprintf(want_key, sizeof want_key, "images/pokemon/%d", (int)SPECIES_ID_EEVEE);
      CHECK(n_sil == 1 && !strcmp(g_sil_key[0], want_key), "the Pokemon is on the top screen: %d %s", n_sil, g_sil_key[0]);
      draw(1);
      CHECK(has_text(1, "Throw a Poké Ball") && has_text(1, "Throw Bait") && has_text(1, "Throw Mud") && has_text(1, "Flee"), "the four actions");
      CHECK(!has_text(1, "Option") && !has_text(1, "{{"), "no placeholder labels or raw tokens");
      CHECK(has_text(1, "(+)") || has_text(1, "(-)"), "the highlighted action carries its tooltip");
      press(BTN_UP);   /* from the mud to the bait */
      press(BTN_ACTION);
      CHECK(n_got == 1 && got.option == 1 && strstr(got.selected, "You throw some bait!") != NULL && !strstr(got.selected, "{{"), "bait: option %d [%s]", got.option, got.selected);
      /* the cursor starts where the core left it, and running says nothing */
      g_depth = n_got = 0;
      R.screen.slot = 3;
      CHECK(me_flow_open(&R, chosen, NULL), "the actions reopen");
      press(BTN_ACTION);
      CHECK(n_got == 1 && got.option == 3 && !got.selected[0], "run: option %d [%s]", got.option, got.selected);
      /* a shiny Pokemon is drawn from the shiny folder, the plain sprite behind it */
      g_depth = n_got = 0;
      R.enemy[0].b.shiny = true;
      CHECK(me_flow_open(&R, chosen, NULL), "the actions reopen for a shiny");
      n_sil = 0;
      draw(0);
      snprintf(want_key, sizeof want_key, "images/pokemon/shiny/%d", (int)SPECIES_ID_EEVEE);
      CHECK(n_sil == 1 && !strcmp(g_sil_key[0], want_key), "the shiny sprite: %s", g_sil_key[0]);
    }
    use_source_locales = false;
  }

  /* Audit the actual English texts of all fourteen source-backed encounters, not invented short translations. */
  use_source_locales = true;
  const int ported[] = {GC_ME_DEPARTMENT_STORE_SALE, GC_ME_SHADY_VITAMIN_DEALER, GC_ME_LOST_AT_SEA, GC_ME_FIELD_TRIP,
    GC_ME_PART_TIMER, GC_ME_AN_OFFER_YOU_CANT_REFUSE, GC_ME_THE_POKEMON_SALESMAN, GC_ME_FUN_AND_GAMES,
    GC_ME_GLOBAL_TRADE_SYSTEM, GC_ME_FIGHT_OR_FLIGHT, GC_ME_SLUMBERING_SNORLAX, GC_ME_BERRIES_ABOUND,
    GC_ME_DARK_DEAL, GC_ME_TRAINING_SESSION};
  for (size_t t = 0; t < sizeof ported / sizeof *ported; t++) {
    g_depth = n_got = 0;
    gc_run_new(&R, GAME_MODES_CLASSIC, "mystery-ui-locale", 812);
    CHECK(gc_run_set_starters(&R, starters, 2, &why), "locale party");
    R.wave = 37; R.money = 1000000;
    pr_run_reset_seed(&R.run, R.wave);
    R.party[0].b.n_moves = 3;
    R.party[0].b.moves[0] = MOVE_ID_MEAN_LOOK;
    R.party[0].b.moves[1] = MOVE_ID_THIEF;
    R.party[0].b.moves[2] = MOVE_ID_CHARM;
    R.mystery_type = R.screen.mystery_type = (int8_t)ported[t];
    R.screen.kind = GC_SCREEN_MYSTERY;
    const pr_rng before = R.run.rng;
    gc_mystery_setup_screen(&R);
    CHECK(!memcmp(&before, &R.run.rng, sizeof before), "encounter %d screen preserves RNG", ported[t]);
    CHECK(me_flow_open(&R, chosen, NULL), "encounter %d opens", ported[t]);
    draw(0);
    CHECK(!has_text(0, "@[") && !has_text(0, "{{") && !has_text(0, "some money") && !has_text(0, "a Pokemon"),
          "encounter %d description carries real values", ported[t]);
    for (int i = 0; i < R.screen.n_options; i++) {
      draw(1);
      CHECK(!has_text(1, "{{") && !has_text(1, "some money") && !has_text(1, "a Pokemon"),
            "encounter %d option %d carries real values", ported[t], i);
      press(BTN_DOWN);
    }
    if (ported[t] == GC_ME_SHADY_VITAMIN_DEALER) {
      g_depth = 0;
      R.ev_head = R.ev_count = 0;
      gc_rq_reset(&gc_int(&R)->rq);
      bool applied = false;
      CHECK(gc_mystery_execute(&R, 0, 0, 0, &why, &applied) && applied, "vitamin deal applies");
      gc_event e;
      bool selected = false;
      while (gc_run_next_event(&R, &e))
        if (e.msg.key && !strcmp(e.msg.key, "mysteryEncounters/shadyVitaminDealer:option.selected")) {
          char message[1200]; be_format_message(&e.msg, message, sizeof message);
          selected = true;
          CHECK(!strstr(message, "{{") && strstr(message, "Pikachu") && strstr(message, "boosts"), "actual vitamin result: %s", message);
        }
      CHECK(selected, "vitamin rewards are announced");
      gc_rphase post = gc_rp(RP_ME_POST, GC_ME_SHADY_VITAMIN_DEALER, 0, 0);
      gc_mystery_post(&R, &post);
      bool side = false;
      while (gc_run_next_event(&R, &e))
        if (e.msg.key && !strcmp(e.msg.key, "mysteryEncounters/shadyVitaminDealer:cheapSideEffects")) {
          char message[1200]; be_format_message(&e.msg, message, sizeof message);
          side = true;
          CHECK(!strstr(message, "{{") && strstr(message, "Pikachu"), "actual side effect names the Pokemon: %s", message);
        }
      CHECK(side, "vitamin side effects announced");
    }
    if (ported[t] == GC_ME_PART_TIMER) {
      for(int option=0;option<3;option++) {
        R.ev_head=R.ev_count=0;gc_rq_reset(&gc_int(&R)->rq);
        bool applied=false;CHECK(gc_mystery_execute(&R,option,1,0,&why,&applied)&&applied,"Part Timer option %d applies",option);
        gc_event e;int named=0;
        const char*expected=option==2?"Pikachu":"Lapras";
        while(gc_run_next_event(&R,&e))if(e.msg.key&&(!strcmp(e.msg.key,"mysteryEncounters/partTimer:jobCompleteGood")||!strcmp(e.msg.key,"mysteryEncounters/partTimer:jobCompleteBad")||!strcmp(e.msg.key,"mysteryEncounters/partTimer:pokemonTired"))){
          char message[1200];be_format_message(&e.msg,message,sizeof message);named++;
          CHECK(!strstr(message,"{{")&&strstr(message,expected),"Part Timer result names selected Pokemon: %s",message);
        }
        CHECK(named==2,"both Part Timer results delivered for option %d",option);
        R.mystery_type=R.screen.mystery_type=GC_ME_PART_TIMER;gc_mystery_setup_screen(&R);
      }
    }
    if (ported[t] == GC_ME_FIELD_TRIP) {
      g_depth = n_got = 0;
      CHECK(me_flow_open(&R, chosen, NULL), "actual Field Trip dialogue");
      press(BTN_ACTION); press(BTN_ACTION); /* Mean Look is status, wrong for physical */
      press(BTN_ACTION);
      CHECK(n_got == 1 && strstr(got.selected, "isn’t a Physical move") && !strstr(got.selected, "{{"), "wrong-category explanation: %s", got.selected);
      g_depth = n_got = 0;
      CHECK(me_flow_open(&R, chosen, NULL), "correct Field Trip dialogue");
      press(BTN_DOWN); press(BTN_DOWN); press(BTN_ACTION); press(BTN_ACTION); press(BTN_ACTION);
      CHECK(n_got == 1 && strstr(got.selected, "Thank you so much") && strstr(got.selected, "valuable experience"), "correct-category reward explanation: %s", got.selected);
    }
    if (ported[t] == GC_ME_THE_POKEMON_SALESMAN) {
      for (int shiny = 0; shiny < 2; shiny++) {
        for (int a = 0; a < R.screen.n_me_args; a++)
          if (!strcmp(R.screen.me_args[a].name, "salesmanShiny")) R.screen.me_args[a].v = (uint32_t)shiny;
        g_depth = n_got = 0;
        CHECK(me_flow_open(&R, chosen, NULL), "Salesman variant %d", shiny);
        draw(0);
        CHECK(has_text(0, shiny ? "has a pigment" : "carries an ability"), "correct Salesman description variant");
        draw(1);
        CHECK(has_text(1, shiny ? "Gain a shiny" : "Hidden Ability"), "correct Salesman offer tooltip");
      }
    }
    if (ported[t] == GC_ME_SLUMBERING_SNORLAX) {
      R.party[0].b.n_moves = 1;
      R.party[0].b.moves[0] = MOVE_ID_TACKLE;
      gc_mystery_setup_screen(&R);
      g_depth = n_got = 0;
      CHECK(me_flow_open(&R, chosen, NULL), "disabled steal");
      press(BTN_DOWN); press(BTN_DOWN);
      draw(1);
      CHECK(has_text(1, "need to know certain moves"), "source's disabledTooltip is used");
      R.ev_head=R.ev_count=0;gc_rq_reset(&gc_int(&R)->rq);
      bool applied=false;CHECK(gc_mystery_execute(&R,1,0,0,&why,&applied)&&applied,"Snorlax rest applies");
      gc_event e;int named=0;
      while(gc_run_next_event(&R,&e))if(e.msg.key&&!strcmp(e.msg.key,"mysteryEncounters/slumberingSnorlax:option.2.restResult")){
        char message[1200];be_format_message(&e.msg,message,sizeof message);named++;
        CHECK(!strstr(message,"{{")&&strstr(message,"Snorlax"),"Snorlax rest result names the Pokemon: %s",message);
      }
      CHECK(named==1,"Snorlax rest result delivered");

    }
    if (ported[t] == GC_ME_DARK_DEAL) {
      R.ev_head = R.ev_count = 0;
      gc_rq_reset(&gc_int(&R)->rq);
      bool applied = false;
      CHECK(gc_mystery_execute(&R, 0, 0, 0, &why, &applied) && applied, "Dark Deal applies");
      gc_event e;
      int announced = 0;
      while (gc_run_next_event(&R, &e))
        if (e.msg.key && (!strcmp(e.msg.key, "mysteryEncounters/darkDeal:option.1.selectedDialogue") ||
                         !strcmp(e.msg.key, "mysteryEncounters/darkDeal:option.1.selectedMessage"))) {
          char message[1200]; be_format_message(&e.msg, message, sizeof message);
          announced++;
          CHECK(!strstr(message, "{{") && (strstr(message, "Pikachu") || strstr(message, "Lapras")), "actual lost Pokemon is named: %s", message);
        }
      CHECK(announced == 2, "both Dark Deal messages delivered before the battle");
    }
  }
  const pr_msg_arg berry_name = gc_m_item_arg("itemName", "BERRY", BERRY_TYPE_LUM);
  CHECK(berry_name.kind == PR_ARG_STR && !strcmp(berry_name.s, "Lum Berry"), "concrete generated item, rather than missing BERRY.name");
  const pr_msg_arg booster_name = gc_m_item_arg("itemName", "BASE_STAT_BOOSTER", STAT_ATK);
  CHECK(booster_name.kind == PR_ARG_STR && !strcmp(booster_name.s, "Protein"), "concrete vitamin name");
  const pr_msg_arg ball_name = gc_m_item_arg("itemName", "POKEBALL", -1);
  CHECK(ball_name.kind == PR_ARG_STR && !strcmp(ball_name.s, "5× Poké Ball"), "ball-pack count and name, not a nonexistent generic locale key");
  /* A long run sees more than 48 distinct types; every registered plain item must retain its locale key. */
  const pr_msg_arg first_name = gc_m_item("itemName", "SHINY_CHARM");
  int plain_types = 0;
  for (int i = 0; i < PR_ITEM_COUNT_; i++) {
    if (pr_items[i].gen) continue;
    char expected[96];
    snprintf(expected, sizeof expected, "modifierType:ModifierType.%s.name", pr_item_keys[i]);
    const pr_msg_arg named = gc_m_item("itemName", pr_item_keys[i]);
    CHECK(named.kind == PR_ARG_KEY && !strcmp(named.s, expected), "plain item %s retains its translation after many types", pr_item_keys[i]);
    plain_types++;
  }
  CHECK(plain_types > 48, "full plain-item catalog was checked: %d", plain_types);
  CHECK(!strcmp(first_name.s, "modifierType:ModifierType.SHINY_CHARM.name"), "earlier message arguments remain valid");

  /* a screen that is not an encounter does not open */
  R.screen.kind = GC_SCREEN_COMMAND;
  CHECK(!me_flow_open(&R, chosen, NULL), "only on an encounter screen");
  CHECK(me_flow_ns(GC_ME_LOST_AT_SEA) && !strcmp(me_flow_ns(GC_ME_LOST_AT_SEA), "lostAtSea") && !me_flow_ns(GC_ME_COUNT),
        "namespace table");
  /* rundriver.txt "mystery=": the name (any letter case) or the number, nothing else */
  CHECK(me_flow_type_from_name("weirdDream") == GC_ME_WEIRD_DREAM && me_flow_type_from_name("WEIRDdream") == GC_ME_WEIRD_DREAM, "mystery= by name");
  CHECK(me_flow_type_from_name("lostAtSea") == GC_ME_LOST_AT_SEA, "mystery= by name, another encounter");
  { char num[16]; snprintf(num, sizeof num, "%d", GC_ME_WEIRD_DREAM); CHECK(me_flow_type_from_name(num) == GC_ME_WEIRD_DREAM, "mystery= by number"); }
  CHECK(me_flow_type_from_name("-1") == -1 && me_flow_type_from_name("9999") == -1 && me_flow_type_from_name("weird") == -1
            && me_flow_type_from_name("") == -1 && me_flow_type_from_name(NULL) == -1,
        "mystery= rejects anything else");
  for (int t = 0; t < GC_ME_COUNT; t++) CHECK(me_flow_type_from_name(me_flow_ns(t)) == t || !me_flow_ns(t), "every namespace maps back to its own type");

  /* every encounter's namespace names a real upstream locale file (the 31 files of locales 270ed0a; Pillar Men have none, their text is in the app) */
  {
    static const char* const FILES[GC_ME_COUNT] = {
        "mysterious-challengers", "mysterious-chest", "dark-deal", "fight-or-flight", "slumbering-snorlax", "training-session",
        "department-store-sale", "shady-vitamin-dealer", "field-trip", "safari-zone", "lost-at-sea", "fiery-fallout",
        "the-strong-stuff", "the-pokemon-salesman", "an-offer-you-cant-refuse", "delibirdy", "absolute-avarice", "a-trainers-test",
        "trash-to-treasure", "berries-abound", "clowning-around", "part-timer", "dancing-lessons", "weird-dream",
        "the-winstrate-challenge", "teleporting-hijinks", "bug-type-superfan", "fun-and-games", "uncommon-breed",
        "global-trade-system", "the-expert-pokemon-breeder", NULL};
    for (int t = 0; t < GC_ME_COUNT; t++) {
      char ns[96], file[96], want[96];
      if (!FILES[t]) continue;
      snprintf(ns, sizeof ns, "mysteryEncounters/%s", me_flow_ns(t));
      snprintf(want, sizeof want, "mystery-encounters/%s-dialogue", FILES[t]);
      pr_text_ns_file(ns, file, sizeof file);
      CHECK(!strcmp(file, want), "namespace -> locale file");
      if (strcmp(file, want)) printf("  %s -> %s, wanted %s\n", ns, file, want);
    }
  }

  /* The three onInit sprites must match source-selected trainers, not fixed
   * silhouettes. Observe actual me_flow -> me_screen draw keys for every record. */
  for(unsigned i=0;i<sizeof challenger_native/sizeof *challenger_native;i++){
    const challenger_case*c=&challenger_native[i];char seed[48],wave[48];snprintf(seed,sizeof seed,"challengers-run-%u",i);snprintf(wave,sizeof wave,"challengers-wave-%u",i);
    g_depth=n_got=0;gc_run_new(&R,GAME_MODES_CLASSIC,seed,1);R.wave=c->wave;R.biome=c->biome;R.wave_cycle_offset=5;pr_seed_from_ascii(&R.run.wave_seed,wave);
    R.mystery_type=R.screen.mystery_type=GC_ME_MYSTERIOUS_CHALLENGERS;R.screen.kind=GC_SCREEN_MYSTERY;gc_mystery_setup_screen(&R);
    const pr_rng before=R.run.rng;CHECK(me_flow_open(&R,chosen,NULL),"challengers %u opens",i);n_sil=0;draw(0);
    CHECK(n_sil==3,"challengers %u draws three trainers",i);
    for(int j=0;j<3;j++){char expected[ME_SPRITE_LEN];snprintf(expected,sizeof expected,"images/trainer/%s",c->sprites[j]);CHECK(!strcmp(g_sil_key[j],expected)&&g_sil_tint[j]==0x000000FFu,"challengers %u sprite%d: %s instead of %s",i,j,g_sil_key[j],expected);}
    CHECK(!memcmp(&before,&R.run.rng,sizeof before),"challenger preview/drawing preserves RNG");
    press(BTN_ACTION);CHECK(n_got==1&&got.option==0,"challenger choice delivered");
  }
  printf("me_screen_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}
