/* The trapping moves' messages against the locale pack the game ships. The code asks for upstream 8555c08's "battlerTags:wrapOnTrap" and its kin; the pack
 * (upstream 1.12.3.0's locales, sd-builder/pins.json) renamed them "...OnAdd" with other argument names, so on a console Wrap, Bind, Clamp and the rest
 * showed the key's tail ("wrapOnTrap"). src/text.c's key_aliases ask the new key when the old is missing. This test hands the formatter the real texts of
 * both packs (copied from en/battler-tags.json at 1.12.3.0's locales bbb74c7 and at the oracle's 270ed0a) and checks each of the ten messages the way
 * battler_tags.c builds them. No upstream checkout needed. */
#include "pr/text.h"
#include <stdio.h>
#include <string.h>

static const char NEW_PACK[] =
    "{\"ingrainOnAdd\": \"{{pokemonNameWithAffix}} planted its roots!\", \"wrapOnAdd\": \"{{pokemonNameWithAffix}} was wrapped\\nby {{sourcePokemonName}}!\", "
    "\"bindOnAdd\": \"{{pokemonNameWithAffix}} was squeezed by\\n{{sourcePokemonName}}!\", \"whirlpoolOnAdd\": \"{{pokemonNameWithAffix}} became trapped\\nin the vortex!\", "
    "\"clampOnAdd\": \"{{sourcePokemonName}} clamped down on\\n{{pokemonNameWithAffix}}!\", \"sandTombOnAdd\": \"{{pokemonNameWithAffix}} became trapped\\nby the quicksand!\", "
    "\"magmaStormOnAdd\": \"{{pokemonNameWithAffix}} became trapped\\nby swirling magma!\", \"snapTrapOnAdd\": \"{{pokemonNameWithAffix}} got trapped\\nby a snap trap!\", "
    "\"thunderCageOnAdd\": \"{{sourcePokemonName}} trapped\\n{{pokemonNameWithAffix}}!\", "
    "\"infestationOnAdd\": \"{{pokemonNameWithAffix}} has been afflicted \\nwith an infestation by {{sourcePokemonName}}!\"}";
static const char OLD_PACK[] =
    "{\"ingrainOnTrap\": \"{{pokemonNameWithAffix}} planted its roots!\", \"bindOnTrap\": \"{{pokemonNameWithAffix}} was squeezed by\\n{{sourcePokemonName}}\\u2019s {{moveName}}!\", "
    "\"wrapOnTrap\": \"{{pokemonNameWithAffix}} was Wrapped\\nby {{sourcePokemonName}}!\", \"vortexOnTrap\": \"{{pokemonNameWithAffix}} was trapped\\nin the vortex!\", "
    "\"clampOnTrap\": \"{{sourcePokemonNameWithAffix}} Clamped\\n{{pokemonName}}!\", \"sandTombOnTrap\": \"{{pokemonNameWithAffix}} became trapped\\nby {{moveName}}!\", "
    "\"magmaStormOnTrap\": \"{{pokemonNameWithAffix}} became trapped\\nby swirling magma!\", \"snapTrapOnTrap\": \"{{pokemonNameWithAffix}} got trapped\\nby a snap trap!\", "
    "\"thunderCageOnTrap\": \"{{sourcePokemonNameWithAffix}} trapped\\n{{pokemonNameWithAffix}}!\", "
    "\"infestationOnTrap\": \"{{pokemonNameWithAffix}} has been afflicted \\nwith an infestation by {{sourcePokemonNameWithAffix}}!\"}";

static const char *pack;
static const char *locale_get(void *ctx, const char *file, int fallback, size_t *len)
{
    (void)ctx;
    if (fallback || strcmp(file, "battler-tags")) return NULL;
    *len = strlen(pack);
    return pack;
}
static const pr_text_source src = {locale_get, NULL, "en"};

static int fails, checks;
static pr_msg_arg str(const char *name, const char *v) { pr_msg_arg a = {0}; a.name = name; a.kind = PR_ARG_STR; a.s = v; return a; }
static void say(const pr_msg *m, const char *want, const char *what)
{
    char out[256];
    pr_msg_format(m, &src, out, sizeof out);
    checks++;
    if (strcmp(out, want)) { fails++; fprintf(stderr, "FAIL %s: \"%s\", wanted \"%s\"\n", what, out, want); }
}
/* the message battler_tags.c's trap_message makes for each tag: its key and the arguments it hands over */
static void all(const char *label, const char *want[10])
{
    char w[64];
    pr_msg_arg me = str("pokemonNameWithAffix", "Pikachu"), src_n = str("sourcePokemonName", "Geodude"), mv = str("moveName", "Wrap");
    pr_msg_arg src_aff = str("sourcePokemonNameWithAffix", "Wild Clamperl"), plain = str("pokemonName", "Pikachu");
    pr_msg m[10] = {
        {"battlerTags:ingrainOnTrap", 1, {me}},
        {"battlerTags:wrapOnTrap", 3, {me, src_n, mv}},
        {"battlerTags:bindOnTrap", 3, {me, src_n, mv}},
        {"battlerTags:vortexOnTrap", 1, {me}},
        {"battlerTags:clampOnTrap", 2, {src_aff, plain}},
        {"battlerTags:sandTombOnTrap", 2, {me, mv}},
        {"battlerTags:magmaStormOnTrap", 1, {me}},
        {"battlerTags:snapTrapOnTrap", 1, {me}},
        {"battlerTags:thunderCageOnTrap", 2, {me, src_aff}},
        {"battlerTags:infestationOnTrap", 2, {me, src_aff}},
    };
    for (int i = 0; i < 10; i++) { snprintf(w, sizeof w, "%s: %s", label, m[i].key); say(&m[i], want[i], w); }
}

int main(void)
{
    /* the pack the game ships: the new keys answer, with the new texts' own argument names filled from what the message holds */
    pack = NEW_PACK;
    const char *new_want[10] = {
        "Pikachu planted its roots!",
        "Pikachu was wrapped\nby Geodude!",
        "Pikachu was squeezed by\nGeodude!",
        "Pikachu became trapped\nin the vortex!",
        "Wild Clamperl clamped down on\nPikachu!",
        "Pikachu became trapped\nby the quicksand!",
        "Pikachu became trapped\nby swirling magma!",
        "Pikachu got trapped\nby a snap trap!",
        "Wild Clamperl trapped\nPikachu!",
        "Pikachu has been afflicted \nwith an infestation by Wild Clamperl!",
    };
    all("shipped pack", new_want);
    /* the oracle's pack: the keys exist, so nothing is aliased and the old texts and arguments are used as they were */
    pack = OLD_PACK;
    const char *old_want[10] = {
        "Pikachu planted its roots!",
        "Pikachu was Wrapped\nby Geodude!",
        "Pikachu was squeezed by\nGeodude\xe2\x80\x99s Wrap!",
        "Pikachu was trapped\nin the vortex!",
        "Wild Clamperl Clamped\nPikachu!",
        "Pikachu became trapped\nby Wrap!",
        "Pikachu became trapped\nby swirling magma!",
        "Pikachu got trapped\nby a snap trap!",
        "Wild Clamperl trapped\nPikachu!",
        "Pikachu has been afflicted \nwith an infestation by Wild Clamperl!",
    };
    all("oracle pack", old_want);
    /* a key in neither pack still comes out as its tail, as i18next shows it (no alias is made up) */
    pack = NEW_PACK;
    pr_msg none = {"battlerTags:noSuchTrapOnTrap", 0, {{0}}};
    say(&none, "noSuchTrapOnTrap", "unknown key");
    if (fails) { fprintf(stderr, "%d of %d checks failed\n", fails, checks); return 1; }
    printf("text-alias-test: %d checks, 0 failed\n", checks);
    return 0;
}
