/* The compiled-in texts (game/include/own_texts.h) that i18n.c and the menus' mui.c ask before the locale pack: Special Order, the ability of
 * Mega Tatsugiri, is not in the pinned locale pack (upstream 1.12.3.0 added it), so its name and description must come from here, and nothing else must be answered here. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "own_texts.h"

static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "own texts FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

int main(void)
{
    const char *name = own_text("ability:specialOrder.name"), *desc = own_text("ability:specialOrder.description");
    CHECK(name && !strcmp(name, "Special Order"));
    CHECK(desc && !strcmp(desc, "When the Pokémon enters a battle, its Sp. Atk stat is boosted by 1 stage."));   /* upstream 1.12.3.0 en/ability.json */
    /* the Settings row of lorenzo's Type Icons switch (upstream has none, so no locale text) */
    const char *types = own_text("settings:typeIcons");
    CHECK(types && !strcmp(types, "Type Icons"));
    const char *des = own_text("partyUiHandler:design");
    CHECK(des && !strcmp(des, "Design"));
    static const char *const ops[3][2] = {{"partyUiHandler:fuse", "Fuse"}, {"partyUiHandler:unfuse", "Unfuse"}, {"partyUiHandler:reverse", "Reverse"}};
    for (int i = 0; i < 3; i++) { const char *t = own_text(ops[i][0]); CHECK(t && !strcmp(t, ops[i][1])); }
    /* the refusal of a shop pick the player cannot pay: upstream has only a sound, the pack no text (the line showed as "notEnoughMoney") */
    const char *poor = own_text("modifierSelectUiHandler:notEnoughMoney");
    CHECK(poor && !strcmp(poor, "You can't afford that."));
    CHECK(!own_text("modifierSelectUiHandler:rerollCost") && !own_text("modifierSelectUiHandler:itemCost"));   /* the pack's own texts stay the pack's */
    const char *fus = own_text("settings:fusionSprites");
    CHECK(fus && !strcmp(fus, "Fusion Sprites"));
    CHECK(!own_text("settings:typeIcon") && !own_text("settings:typeIcons.name") && !own_text("settings:moveAnimations") && !own_text("settings:on"));
    /* what the locale pack holds is not ours */
    CHECK(!own_text("ability:intrepidSword.name") && !own_text("ability:waterCompaction.name") && !own_text("ability:waterCompaction.description"));
    CHECK(!own_text("ability:specialOrder") && !own_text("ability:specialOrder.name ") && !own_text("") && !own_text("move:tackle.name"));
    printf("Own texts (Special Order name and description, the Type Icons row): %u checks passed\n", checks);
    return 0;
}
