#include "football_defense.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* The defense card menu (football_defense.c): every card's touch rectangle, the keys, and the guard on an unknown card. The live engine and the draw code read these cards;
 * the live engine's use of the cards is exercised by defense_goal_line_test, defense_squat_test, defense_overload_test and live_systems_test. The retired six-player
 * resolver's 12,000-snap risk/reward check went with it (no live test measures the cards' balance fields: DEFENSE-AUDIT.md D6). */
int main(void)
{
    FootballDefenseMenu menu={0};FootballDefenseId out;
    for(unsigned i=0;i<FB_DEF_COUNT;++i) {
        memset(&menu,0,sizeof menu);FootballTouchRect r=football_defense_rect(i);
        football_defense_update(&menu,(FootballCallInput){.touch_down=true,.touch_x=(uint16_t)(r.x+r.w),.touch_y=(uint16_t)r.y});
        assert(!football_defense_take(&menu,&out));
        football_defense_update(&menu,(FootballCallInput){.touch_down=true,.touch_x=(uint16_t)r.x,.touch_y=(uint16_t)r.y});
        assert(football_defense_take(&menu,&out) && out==(FootballDefenseId)i);
        assert(!football_defense_take(&menu,&out));
    }
    football_defense_update(&menu,(FootballCallInput){.pressed=FB_INPUT_UP});assert(menu.selected==FB_DEF_COUNT-1);
    football_defense_update(&menu,(FootballCallInput){.pressed=FB_INPUT_BACK|FB_INPUT_ACCEPT});assert(menu.selected==0 && !menu.ready);
    assert(!football_defense_get(FB_DEF_COUNT));
    puts("football defense menu: every card's touch rectangle, keys and the unknown-card guard passed");
}
