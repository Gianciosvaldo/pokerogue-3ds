CC ?= cc
CPPFLAGS += -Iinclude -I../battle-core/gen/out
CFLAGS ?= -O2 -std=c99 -Wall -Wextra -Werror
BUILD ?= build
.PHONY: test clean
test: $(BUILD)/stats_test
	$(BUILD)/stats_test
$(BUILD)/stats_test: tests/stats_test.c src/football_stats.c include/football_stats.h ../battle-core/gen/out/pr_data.c
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/stats_test.c src/football_stats.c ../battle-core/gen/out/pr_data.c -lm -o $@
clean:
	rm -rf $(BUILD)

CPPFLAGS += -I../game-core/include -I../run-core/include -I../battle-core/include
CORE_LIBS = ../game-core/build/libgc.a ../game-core/build/reward-core/libreward.a ../game-core/build/ai-core/libai.a ../game-core/build/run-core/librun.a ../game-core/build/run-core/battle-core/libprcore.a
.PHONY: season-test core-libs
core-libs:
	$(MAKE) -C ../game-core build/libgc.a build/reward-core/libreward.a build/ai-core/libai.a build/run-core/librun.a build/run-core/battle-core/libprcore.a
season-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/season_test.c src/football_stats.c src/playoff_season.c $(CORE_LIBS) -lm -o $(BUILD)/season_test
	$(BUILD)/season_test
test: season-test

.PHONY: playcall-test
playcall-test: $(BUILD)/playcall_test
	$(BUILD)/playcall_test
$(BUILD)/playcall_test: tests/playcall_test.c src/playcall_ui.c src/football_playbook.c include/playcall_ui.h include/football_playbook.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/playcall_test.c src/playcall_ui.c src/football_playbook.c -o $@
test: playcall-test

.PHONY: render-test
render-test: $(BUILD)/render_test
	$(BUILD)/render_test
$(BUILD)/render_test: tests/render_test.c ../game/source/football_render.c ../game/include/football_render.h tests/stubs/citro2d.h src/football_defense.c src/playcall_ui.c src/football_playbook.c src/evolution_ui.c include/football_playbook.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D__3DS__ -Itests/stubs -I../game/include -I../game/menus -I../assets-pipeline/app-src/include tests/render_test.c ../game/source/football_render.c src/football_defense.c src/playcall_ui.c src/football_playbook.c src/evolution_ui.c ../battle-core/gen/out/pr_data.c -lm -o $@
test: render-test

.PHONY: evolution-ui-test
evolution-ui-test: $(BUILD)/evolution_ui_test
	$(BUILD)/evolution_ui_test
$(BUILD)/evolution_ui_test: tests/evolution_ui_test.c src/evolution_ui.c include/evolution_ui.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/evolution_ui_test.c src/evolution_ui.c -o $@
test: evolution-ui-test

.PHONY: shop-ui-test
shop-ui-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/shop_ui_test.c src/football_stats.c src/playoff_season.c src/football_shop_ui.c $(CORE_LIBS) -lm -o $(BUILD)/shop_ui_test
	$(BUILD)/shop_ui_test
test: shop-ui-test

.PHONY: shop-render-test
shop-render-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D__3DS__ -Itests/stubs -I../game/include -I../game/menus -I../assets-pipeline/app-src/include tests/shop_render_test.c ../game/source/football_shop_render.c ../game/menus/item_ui.c ../game/gen/gm_item_ui.c src/football_stats.c src/playoff_season.c src/playcall_ui.c src/football_playbook.c src/football_shop_ui.c $(CORE_LIBS) -lm -o $(BUILD)/shop_render_test
	$(BUILD)/shop_render_test
test: shop-render-test

MATCH_SRCS = src/football_rules.c src/football_match.c src/football_playbook.c src/football_contact.c src/football_defense.c src/football_pass.c
.PHONY: rules-test match-test
rules-test: $(BUILD)/rules_test
	$(BUILD)/rules_test
$(BUILD)/rules_test: tests/rules_test.c src/football_rules.c include/football_rules.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/rules_test.c src/football_rules.c -o $@
match-test: $(BUILD)/match_test
	$(BUILD)/match_test
$(BUILD)/match_test: tests/match_test.c $(MATCH_SRCS) src/football_stats.c include/football_match.h include/football_rules.h include/football_playbook.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/match_test.c $(MATCH_SRCS) src/football_stats.c ../battle-core/gen/out/pr_data.c -lm -o $@
test: rules-test match-test

.PHONY: playoff-match-test
playoff-match-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/playoff_match_test.c $(MATCH_SRCS) src/football_stats.c src/playoff_season.c src/football_playoff_match.c $(CORE_LIBS) -lm -o $(BUILD)/playoff_match_test
	$(BUILD)/playoff_match_test
test: playoff-match-test

.PHONY: match-view-test
match-view-test: $(BUILD)/match_view_test
	$(BUILD)/match_view_test
$(BUILD)/match_view_test: tests/match_view_test.c ../game/source/football_match_view.c ../game/include/football_match_view.h $(MATCH_SRCS) include/football_match.h include/football_playbook.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D__3DS__ -Itests/stubs -I../game/include -I../game/menus -I../assets-pipeline/app-src/include tests/match_view_test.c ../game/source/football_match_view.c $(MATCH_SRCS) src/football_stats.c ../battle-core/gen/out/pr_data.c -lm -o $@
test: match-view-test

MODE_SRCS = src/football_save.c src/football_mode.c src/football_playoff_match.c src/playoff_season.c src/football_stats.c $(MATCH_SRCS) src/playcall_ui.c src/evolution_ui.c src/football_shop_ui.c
.PHONY: mode-test
mode-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/mode_test.c $(MODE_SRCS) $(CORE_LIBS) -lm -o $(BUILD)/mode_test
	$(BUILD)/mode_test
test: mode-test

.PHONY: screen-test
screen-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D__3DS__ -DFOOTBALL_SCREEN_TEST -Itests/stubs -I../game/include -I../game/menus -I../assets-pipeline/app-src/include tests/screen_test.c ../game/source/football_screen.c $(MODE_SRCS) $(CORE_LIBS) -lm -o $(BUILD)/screen_test
	$(BUILD)/screen_test
test: screen-test

.PHONY: mega-test
mega-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/mega_test.c $(MODE_SRCS) $(CORE_LIBS) -lm -o $(BUILD)/mega_test
	$(BUILD)/mega_test
test: mega-test

.PHONY: contact-test
contact-test: $(BUILD)/contact_test
	$(BUILD)/contact_test
$(BUILD)/contact_test: tests/contact_test.c src/football_contact.c include/football_contact.h include/football_stats.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/contact_test.c src/football_contact.c -o $@
test: contact-test

.PHONY: save-test
save-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/save_test.c $(MODE_SRCS) $(CORE_LIBS) -lm -o $(BUILD)/save_test
	$(BUILD)/save_test
test: save-test

.PHONY: save-file-test
save-file-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I../game/include -I../assets-pipeline/app-src/include tests/save_file_test.c ../game/source/football_saves.c ../assets-pipeline/app-src/source/save.c $(MODE_SRCS) $(CORE_LIBS) -lm -o $(BUILD)/save_file_test
	$(BUILD)/save_file_test
test: save-file-test

.PHONY: defense-test
defense-test: $(BUILD)/defense_test
	$(BUILD)/defense_test
$(BUILD)/defense_test: tests/defense_test.c $(MATCH_SRCS) src/football_stats.c include/football_defense.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/defense_test.c $(MATCH_SRCS) src/football_stats.c ../battle-core/gen/out/pr_data.c -lm -o $@
test: defense-test

.PHONY: pass-test
pass-test: $(BUILD)/pass_test
	$(BUILD)/pass_test
$(BUILD)/pass_test: tests/pass_test.c src/football_pass.c src/football_playbook.c src/football_defense.c include/football_pass.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/pass_test.c src/football_pass.c src/football_playbook.c src/football_defense.c -o $@
test: pass-test

.PHONY: tactics-test
tactics-test: $(BUILD)/tactics_test
	$(BUILD)/tactics_test
$(BUILD)/tactics_test: tests/tactics_test.c $(MATCH_SRCS) src/football_stats.c include/football_contact.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/tactics_test.c $(MATCH_SRCS) src/football_stats.c ../battle-core/gen/out/pr_data.c -lm -o $@
test: tactics-test

.PHONY: balance-report
balance-report: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tools/balance_report.c $(MODE_SRCS) $(CORE_LIBS) -lm -o $(BUILD)/balance_report

.PHONY: balance-baseline-report balance-test
balance-baseline-report: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I../reward-core/include -I../reward-core/gen/out -I../ai-core/include -DFB_DIFFICULTY_STEP_Q8=64 -DGC_FOOTBALL_EXP_FACTOR=500 tools/balance_report.c ../game-core/src/gc_football.c $(MODE_SRCS) $(CORE_LIBS) -lm -o $(BUILD)/balance_baseline
balance-test: balance-report
	$(BUILD)/balance_report 512 > $(BUILD)/balance-report.json
	python3 tools/check_balance_report.py $(BUILD)/balance-report.json
test: balance-test

.PHONY: live-test
live-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/live_test.c src/football_camera.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/live_test
	$(BUILD)/live_test
test: live-test

.PHONY: career-test live-screen-check
career-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/career_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/career_test
	$(BUILD)/career_test
live-screen-check:
	$(CC) $(CPPFLAGS) $(CFLAGS) -fsyntax-only -D__3DS__ -Itests/stubs -I../game/include -I../game/menus -I../assets-pipeline/app-src/include ../game/source/football_live_screen.c ../game/source/football_live_art.c ../game/source/football_live_fx.c ../game/source/football_stadium.c ../game/source/football_menu.c
test: career-test live-screen-check

.PHONY: live-screen-test
live-screen-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D__3DS__ -DFOOTBALL_LIVE_SCREEN_TEST -Itests/stubs -I../game/include -I../game/menus -I../assets-pipeline/app-src/include tests/live_screen_test.c ../game/source/football_live_screen.c ../game/source/football_draft.c ../game/source/football_menu.c src/football_draft_list.c ../game/menus/item_ui.c ../game/gen/gm_item_ui.c src/football_sound.c src/football_crowd.c src/football_career.c src/football_career_save.c src/playoff_season.c src/football_camera.c src/football_roster.c src/football_weather_draft.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/live_screen_test
	$(BUILD)/live_screen_test
test: live-screen-test

LIVE_SRCS = src/football_live.c src/football_live_ai.c src/football_live_defense.c src/football_live_physics.c src/football_live_special.c src/football_weather.c src/football_live_film.c

.PHONY: live-systems-test
live-systems-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/live_systems_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/live_systems_test
	$(BUILD)/live_systems_test
test: live-systems-test

.PHONY: expanded-playbook-test
expanded-playbook-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/expanded_playbook_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/expanded_playbook_test
	$(BUILD)/expanded_playbook_test
test: expanded-playbook-test

.PHONY: ai-test
ai-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/ai_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/ai_test
	$(BUILD)/ai_test
test: ai-test

.PHONY: run-game-test
run-game-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/run_game_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/run_game_test
	$(BUILD)/run_game_test
test: run-game-test

.PHONY: pass-game-test
pass-game-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/pass_game_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/pass_game_test
	$(BUILD)/pass_game_test
test: pass-game-test
.PHONY: route-line-test
route-line-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/route_line_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/route_line_test
	$(BUILD)/route_line_test
test: route-line-test
.PHONY: undo-test
undo-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/undo_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/undo_test
	$(BUILD)/undo_test
test: undo-test

.PHONY: turnover-test
turnover-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/turnover_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/turnover_test
	$(BUILD)/turnover_test
test: turnover-test
.PHONY: defense-goal-line-test
defense-goal-line-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/defense_goal_line_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/defense_goal_line_test
	$(BUILD)/defense_goal_line_test
test: defense-goal-line-test
.PHONY: defense-squat-test
defense-squat-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/defense_squat_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/defense_squat_test
	$(BUILD)/defense_squat_test
test: defense-squat-test
.PHONY: defense-overload-test
defense-overload-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/defense_overload_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/defense_overload_test
	$(BUILD)/defense_overload_test
test: defense-overload-test

.PHONY: special-test
special-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/special_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/special_test
	$(BUILD)/special_test
test: special-test

.PHONY: kickoff-test
kickoff-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/kickoff_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/kickoff_test
	$(BUILD)/kickoff_test
test: kickoff-test

.PHONY: candy-test
candy-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/candy_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/candy_test
	$(BUILD)/candy_test
test: candy-test

.PHONY: shop-evo-test
shop-evo-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/shop_evo_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/shop_evo_test
	$(BUILD)/shop_evo_test
test: shop-evo-test

.PHONY: friendship-test
friendship-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/friendship_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/friendship_test
	$(BUILD)/friendship_test
test: friendship-test

.PHONY: voucher-test
voucher-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/voucher_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/voucher_test
	$(BUILD)/voucher_test
test: voucher-test

.PHONY: achv-football-test
achv-football-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/achv_football_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/achv_football_test
	$(BUILD)/achv_football_test
test: achv-football-test

.PHONY: pace-test
pace-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/pace_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/pace_test
	$(BUILD)/pace_test
test: pace-test

.PHONY: evolve-all-test
evolve-all-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/evolve_all_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/evolve_all_test
	$(BUILD)/evolve_all_test
test: evolve-all-test

.PHONY: sound-test
sound-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/sound_test.c src/football_sound.c src/football_crowd.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/sound_test
	$(BUILD)/sound_test
test: sound-test
.PHONY: crowd-test
crowd-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/crowd_test.c src/football_crowd.c src/football_sound.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/crowd_test
	$(BUILD)/crowd_test
test: crowd-test
.PHONY: fx-test
fx-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/fx_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/fx_test
	$(BUILD)/fx_test
test: fx-test

# The row struct as football_live_screen.c and football_menu.c each see it, from their own #include lines, with the console's enum size.
.PHONY: menu-abi-test
menu-abi-test: core-libs
	mkdir -p $(BUILD)
	(echo '#include <stddef.h>'; grep '^#include' ../game/source/football_live_screen.c; \
	 echo 'unsigned abi_screen(unsigned *dim,unsigned *indent){*dim=(unsigned)offsetof(FootballMenuRow,dim);*indent=(unsigned)offsetof(FootballMenuRow,indent);return (unsigned)sizeof(FootballMenuRow);}') > $(BUILD)/menu_abi_screen.c
	(echo '#include <stddef.h>'; grep '^#include' ../game/source/football_menu.c; \
	 echo 'unsigned abi_menu(unsigned *dim,unsigned *indent){*dim=(unsigned)offsetof(FootballMenuRow,dim);*indent=(unsigned)offsetof(FootballMenuRow,indent);return (unsigned)sizeof(FootballMenuRow);}') > $(BUILD)/menu_abi_menu.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -fshort-enums -D__3DS__ -DFOOTBALL_LIVE_SCREEN_TEST -Itests/stubs -I../game/include -I../game/menus -I../assets-pipeline/app-src/include tests/menu_abi_test.c $(BUILD)/menu_abi_screen.c $(BUILD)/menu_abi_menu.c -o $(BUILD)/menu_abi_test
	$(BUILD)/menu_abi_test
test: menu-abi-test

.PHONY: menu-test
menu-test: $(BUILD)/menu_test
	$(BUILD)/menu_test
$(BUILD)/menu_test: tests/menu_test.c tests/menu_fakes.h ../game/source/football_menu.c ../game/include/football_menu.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D__3DS__ -Itests/stubs -I../game/include -I../game/menus -I../assets-pipeline/app-src/include tests/menu_test.c ../game/source/football_menu.c -lm -o $@
test: menu-test

.PHONY: live-art-test
live-art-test: $(BUILD)/live_art_test
	$(BUILD)/live_art_test
$(BUILD)/live_art_test: tests/live_art_test.c tests/menu_fakes.h ../game/source/football_live_art.c ../game/source/football_live_fx.c ../game/source/football_stadium.c ../game/source/football_menu.c src/football_live_physics.c src/football_camera.c src/football_defense.c src/football_playbook.c src/football_rules.c
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D__3DS__ -Itests/stubs -I../game/include -I../game/menus -I../assets-pipeline/app-src/include $^ -lm -o $@
test: live-art-test

.PHONY: stadium-test
stadium-test: $(BUILD)/stadium_test
	$(BUILD)/stadium_test
$(BUILD)/stadium_test: tests/stadium_test.c ../game/source/football_stadium.c ../game/include/football_stadium.h src/football_camera.c include/football_goal.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -D__3DS__ -Itests/stubs -I../game/include -I../game/menus -I../assets-pipeline/app-src/include tests/stadium_test.c ../game/source/football_stadium.c src/football_camera.c -lm -o $@
test: stadium-test

.PHONY: movement-regression-test
movement-regression-test: $(BUILD)/movement_regression_test
	$(BUILD)/movement_regression_test
$(BUILD)/movement_regression_test: tests/movement_regression_test.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ $(CORE_LIBS) -lm -o $@
test: movement-regression-test

.PHONY: mega-career-test
mega-career-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/mega_career_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/mega_career_test
	$(BUILD)/mega_career_test
test: mega-career-test

.PHONY: mega-split-test
mega-split-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/mega_split_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/mega_split_test
	$(BUILD)/mega_split_test
test: mega-split-test

.PHONY: form-item-shop-test
form-item-shop-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/form_item_shop_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/form_item_shop_test
	$(BUILD)/form_item_shop_test
test: form-item-shop-test

.PHONY: return-camera-test
return-camera-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/return_camera_test.c src/football_camera.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/return_camera_test
	$(BUILD)/return_camera_test
test: return-camera-test

.PHONY: opponent-test
opponent-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/opponent_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/opponent_test
	$(BUILD)/opponent_test
test: opponent-test

.PHONY: vitamin-test
vitamin-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/vitamin_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/vitamin_test
	$(BUILD)/vitamin_test
test: vitamin-test

.PHONY: weather-test
weather-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/weather_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/weather_test
	$(BUILD)/weather_test
test: weather-test

.PHONY: weather-save-test
weather-save-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/weather_save_test.c src/football_career.c src/football_career_save.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/weather_save_test
	$(BUILD)/weather_save_test
test: weather-save-test

.PHONY: film-test
film-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/film_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/film_test
	$(BUILD)/film_test
test: film-test

.PHONY: weather-draft-test
weather-draft-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/weather_draft_test.c src/football_roster.c src/football_weather_draft.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/weather_draft_test
	$(BUILD)/weather_draft_test
test: weather-draft-test

.PHONY: weather-effects-test
weather-effects-test: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/weather_effects_test.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/weather_effects_test
	$(BUILD)/weather_effects_test
test: weather-effects-test

# Not part of `make test`: plays whole games with one condition forced and prints what it does to the match (see tests/weather_tune.c).
.PHONY: weather-tune
weather-tune: core-libs
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/weather_tune.c src/football_roster.c $(LIVE_SRCS) src/football_stats.c src/football_rules.c src/football_playbook.c $(CORE_LIBS) -lm -o $(BUILD)/weather_tune
	$(BUILD)/weather_tune $(GAMES)

.PHONY: draft-list-test
draft-list-test: $(BUILD)/draft_list_test
	$(BUILD)/draft_list_test
$(BUILD)/draft_list_test: tests/draft_list_test.c src/football_draft_list.c include/football_draft_list.h
	mkdir -p $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/draft_list_test.c src/football_draft_list.c -o $@
test: draft-list-test
