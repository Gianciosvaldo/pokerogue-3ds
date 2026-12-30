# Host build of the game's battle adapter check (no 3DS code). make; build/evtest [locales/en dir] [seed]
CC ?= gcc
CFLAGS ?= -O1 -g -std=gnu11 -Wall -Wno-unused-parameter -ffp-contract=off
BC := ../../battle-core
CPPFLAGS += -I. -I../include -I$(BC)/include -I$(BC)/gen/out
AI := ../../ai-core
CPPFLAGS += -I$(AI)/include -I$(AI)/gen/out
SRCS := evtest.c battle_setup.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/evtest: $(SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SRCS) -lm -o $@
clean:
	rm -rf build
.PHONY: clean

# the battle animation player over every upstream animation file (needs libjansson)
ANIM_SRCS := animtest.c ../source/battle_anim.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c
build/animtest: $(ANIM_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined $(ANIM_SRCS) -ljansson -lm -o $@
animtest: build/animtest
.PHONY: animtest

# unit test for animation details (tone gray and substitute target selection)
DETAILS_SRCS := anim_details_test.c ../source/battle_anim.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c
build/anim_details_test: $(DETAILS_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined $(DETAILS_SRCS) -ljansson -lm -o $@
anim_details_test: build/anim_details_test
.PHONY: anim_details_test

# a move's background over the top screen's bands: mirrored out from the field's edges, not repeated (needs libjansson; ABG_SRC / ABG_OUT for the plants)
ABG_SRC := ../source/battle_anim.c
ABG_OUT := build/anim_bg_extension_test
$(ABG_OUT): anim_bg_extension_test.c $(ABG_SRC) ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c
	@mkdir -p $(dir $(ABG_OUT))
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined anim_bg_extension_test.c $(ABG_SRC) ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -ljansson -lm -o $(ABG_OUT)
anim_bg_extension_test: $(ABG_OUT)
.PHONY: anim_bg_extension_test

# a TurnInitPhase mid-turn keeps the phases still queued (a stale dynamic marker; Commander)
PENDING_SRCS := pending_phases_test.c battle_setup.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/pending_phases_test: $(PENDING_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PENDING_SRCS) -lm -o $@
pending_phases_test: build/pending_phases_test
.PHONY: pending_phases_test

# switching through the stand-in battle (a switch turn, a faint switch)
SW_SRCS := switchtest.c battle_setup.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/switchtest: $(SW_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SW_SRCS) -lm -o $@

# unit test for stat stage modifier indicators, status visual banners, and text banner queuing
BANNER_SRCS := stat_banner_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/stat_banner_test: $(BANNER_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(BANNER_SRCS) -lm -o $@
stat_banner_test: build/stat_banner_test
.PHONY: stat_banner_test

# the battle info box names a fused Pokemon as both halves (source/fused_name.h, be_mon)
FUSED_NAME_SRCS := fused_name_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/fused_name_test: $(FUSED_NAME_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(FUSED_NAME_SRCS) -lm -o $@
fused_name_test: build/fused_name_test
.PHONY: fused_name_test

# unit test for Mega/Dynamax/Gigantamax form animation states, event conversion, sprite keys, and scaling
FORM_ANIM_SRCS := form_anim_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
TRANSFORM_VISUAL_SRCS := transform_visual_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/transform_visual_test: $(TRANSFORM_VISUAL_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(TRANSFORM_VISUAL_SRCS) -lm -o $@
transform_visual_test: build/transform_visual_test
.PHONY: transform_visual_test
build/form_anim_test: $(FORM_ANIM_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(FORM_ANIM_SRCS) -lm -o $@
form_anim_test: build/form_anim_test
.PHONY: form_anim_test

# a fusion's second Pokemon changing form (Schooling, Zen Mode...): the converter tells the screen (fusion_half_form_plant.sh builds it over a changed copy through FHF_EVENTS and FHF_OUT)
FHF_EVENTS ?= ../source/battle_events.c
FHF_OUT ?= build/fusion_half_form_test
FHF_SRCS = fusion_half_form_test.c battle_setup.c $(FHF_EVENTS) $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
$(FHF_OUT): $(FHF_SRCS)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(FHF_SRCS) -lm -o $@
fusion_half_form_test: $(FHF_OUT)
.PHONY: fusion_half_form_test

# unit test for the Terastallize icon events (a real Tera turn run through battle-core and converted)
TERA_VISUAL_SRCS := tera_visual_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/tera_visual_test: $(TERA_VISUAL_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(TERA_VISUAL_SRCS) -lm -o $@
tera_visual_test: build/tera_visual_test
.PHONY: tera_visual_test

# unit test for map selection UI driven by game-core
GC := ../../game-core
RC := ../../run-core
APP := ../../assets-pipeline/app-src
RW := ../../reward-core
MAP_CPPFLAGS := $(CPPFLAGS) -I../menus -I$(GC)/include -I$(GC)/src -I$(GC)/gen/out -I$(RC)/include -I$(RC)/gen/out -I$(RW)/include -I$(RW)/gen/out -I$(APP)/include
MAP_SRCS := map_ui_test.c ../menus/biome_map.c ../menus/menus_names.c $(wildcard $(GC)/src/*.c) $(wildcard $(GC)/gen/out/*.c) $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(RW)/src/*.c) $(RW)/gen/out/reward_data.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/map_ui_test: $(MAP_SRCS)
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) $(CFLAGS) $(MAP_SRCS) -lm -o $@
map_ui_test: build/map_ui_test
.PHONY: map_ui_test

# unit test for DNA Splicers target selection UI
SPLICER_CPPFLAGS := $(CPPFLAGS) -I../menus -I$(GC)/include -I$(GC)/gen/out -I$(RC)/include -I$(RC)/gen/out -I$(APP)/include
SPLICER_SRCS := splicer_ui_test.c ../menus/party.c ../menus/menus_names.c ../menus/move_names.c ../menus/menus_data.c $(BC)/gen/out/pr_data.c
build/splicer_ui_test: $(SPLICER_SRCS)
	@mkdir -p build
	$(CC) $(SPLICER_CPPFLAGS) $(CFLAGS) $(SPLICER_SRCS) -lm -o $@
splicer_ui_test: build/splicer_ui_test
.PHONY: splicer_ui_test

# unit test for shop UI and Lock Capsule visuals
SHOP_CPPFLAGS := $(CPPFLAGS) -I../menus -I../include -I$(GC)/include -I$(GC)/src -I$(GC)/gen/out -I$(RC)/include -I$(RC)/gen/out -I$(RW)/include -I$(RW)/gen/out -I$(APP)/include
SHOP_SRCS := shop_ui_test.c ../menus/shop_ui.c ../source/reward_host.c ../menus/item_ui.c ../gen/gm_item_ui.c ../menus/menus_names.c ../menus/move_names.c ../menus/menus_data.c $(wildcard $(GC)/src/*.c) $(wildcard $(GC)/gen/out/*.c) $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(RW)/src/*.c) $(RW)/gen/out/reward_data.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/shop_ui_test: $(SHOP_SRCS)
	@mkdir -p build
	$(CC) $(SHOP_CPPFLAGS) $(CFLAGS) $(SHOP_SRCS) -lm -o $@
shop_ui_test: build/shop_ui_test
.PHONY: shop_ui_test

# unit test for summary UI, shiny tier parsing and passive ability slot
SUMMARY_CPPFLAGS := $(CPPFLAGS) -I../menus -I$(GC)/include -I$(GC)/src -I$(GC)/gen/out -I$(RC)/include -I$(RC)/gen/out -I$(APP)/include
# (summary_move_menu_plant.sh builds the test with a changed copy of summary.c through SUMMARY_C and SUMMARY_OUT)
SUMMARY_C ?= ../menus/summary.c
SUMMARY_OUT ?= build/summary_ui_test
SUMMARY_SRCS := summary_ui_test.c $(SUMMARY_C) ../menus/menus_names.c ../menus/move_names.c ../menus/menus_data.c $(BC)/gen/out/pr_data.c
$(SUMMARY_OUT): $(SUMMARY_SRCS)
	@mkdir -p $(dir $@)
	$(CC) $(SUMMARY_CPPFLAGS) $(CFLAGS) $(SUMMARY_SRCS) -lm -o $@
summary_ui_test: $(SUMMARY_OUT)
.PHONY: summary_ui_test

# the app's run driver (run_screen.c + battle_events.c) over the real game-core run, with a fake battle screen and menus
# that check every screen event (the full-party release list is the real menus/party.c, through party_fake.c);
# make runtest && build/runtest [runs] [first]
RW := ../../reward-core
CCORE := ../../custom-core
OBS_SRCS := ../source/combat_observer.c ../source/custom_core_build.c
RUN_CPPFLAGS := $(CPPFLAGS) -I$(CCORE)/include -I../menus -I../gen -I$(GC)/include -I$(GC)/gen/out -I$(RC)/include -I$(RC)/gen/out -I$(RW)/include -I$(RW)/gen/out -I$(APP)/include
# egg_flow_plant.sh builds runtest from a planted copy of run_screen.c, into build/eggflow (both set before RUN_SRCS, which := expands at once)
RUNSCREEN ?= ../source/run_screen.c
RUNTEST_OUT ?= build/runtest
RUN_SRCS := me_fake.c ../source/field_panel_state.c ../source/game_settings.c ../source/egsummary_feed.c ../source/achv_hooks.c ../source/achv_toast_text.c ../source/up_achv_text.c ../source/daily_clears.c ../gen/gm_trainer_art.c runtest.c snd_fake.c ../menus/item_ui.c ../gen/gm_item_ui.c ../source/bgm.c ../source/bgm_choose.c ../source/bgm_player.c ../gen/gm_bgm_data.c party_fake.c ../menus/party.c ../menus/menus_names.c ../menus/move_names.c ../menus/menus_data.c ../source/starter_data.c $(RUNSCREEN) ../source/events_host.c ../source/battle_event_store.c ../source/battle_events.c ../source/run_saves.c ../source/run_history.c ../source/history_record.c ../source/run_text.c ../source/custom_run.c ../source/custom_store.c ../source/profile_tx.c ../source/system_data.c $(OBS_SRCS) $(APP)/source/save.c ../gen/gm_enum_names.c $(wildcard $(GC)/src/*.c) $(wildcard $(GC)/gen/out/*.c) $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(RW)/src/*.c) $(RW)/gen/out/reward_data.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
$(RUNTEST_OUT): $(RUN_SRCS)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) -I$(GC)/src -I../source $(CFLAGS) $(RUN_SRCS) -Wl,--wrap=gc_ev_battle -Wl,--wrap=gc_ev_battle_chunk -Wl,--wrap=bgm_on_mystery -Wl,--wrap=bgm_on_trainer_defeated -lm -o $@
runtest: build/runtest
.PHONY: runtest

# the run's save slots (run_saves.c + the app's save.c) over real game-core runs; make saves_test && build/saves_test
SAVES_SRCS := saves_test.c ../source/run_saves.c $(APP)/source/save.c $(wildcard $(GC)/src/*.c) $(wildcard $(GC)/gen/out/*.c) $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(RW)/src/*.c) $(RW)/gen/out/reward_data.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/saves_test: $(SAVES_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) $(SAVES_SRCS) -lm -o $@
saves_test: build/saves_test
.PHONY: saves_test

# the run history (run_history.c + history_record.c + the app's save.c) over a real game-core run; make run_history_test && build/run_history_test
HIST_SRCS := run_history_test.c ../source/run_history.c ../source/history_record.c $(APP)/source/save.c $(wildcard $(GC)/src/*.c) $(wildcard $(GC)/gen/out/*.c) $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(RW)/src/*.c) $(RW)/gen/out/reward_data.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/run_history_test: $(HIST_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(HIST_SRCS) -lm -o $@
run_history_test: build/run_history_test
.PHONY: run_history_test

# the Hall of Fame (halloffame.c + halloffame_record.c + the app's save.c) over a real game-core run; make halloffame_test && build/halloffame_test
# (halloffame_plant.sh builds it over planted copies: make HOF_C=<halloffame.c> HOF_REC_C=<halloffame_record.c> HOF_OUT=<exe> <exe>)
HOF_C ?= ../source/halloffame.c
HOF_REC_C ?= ../source/halloffame_record.c
HOF_OUT ?= build/halloffame_test
HOF_SRCS := halloffame_test.c $(HOF_C) $(HOF_REC_C) ../source/run_history.c ../source/history_record.c $(APP)/source/save.c $(wildcard $(GC)/src/*.c) $(wildcard $(GC)/gen/out/*.c) $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(RW)/src/*.c) $(RW)/gen/out/reward_data.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
$(HOF_OUT): $(HOF_SRCS)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(HOF_SRCS) -lm -o $@
halloffame_test: $(HOF_OUT)
.PHONY: halloffame_test

# what a Classic win gave (win_gains.c) against the real game-core's system data changes; make win_gains_test && build/win_gains_test
WG_SRCS := win_gains_test.c ../source/win_gains.c $(wildcard $(GC)/src/*.c) $(wildcard $(GC)/gen/out/*.c) $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(RW)/src/*.c) $(RW)/gen/out/reward_data.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/win_gains_test: $(WG_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(WG_SRCS) -lm -o $@
win_gains_test: build/win_gains_test
.PHONY: win_gains_test

# the run driver with saving: every save point is written and the slot loads back as the run; with `resume` the run is also dropped and
# continued from its slot at every 4th save point, and the same seed must end the same way (wave and score) with and without it
runtest-save: build/runtest
	RUNTEST_SAVE=1 build/runtest 100 0
	RUNTEST_SAVE=resume build/runtest 100 0
	@for n in 0 1 2 3 4 5 6 7 8 9; do a=$$(RUNTEST_SAVE=1 build/runtest 1 $$n | grep -o 'digest [0-9a-f]*'); b=$$(RUNTEST_SAVE=resume build/runtest 1 $$n | grep -o 'digest [0-9a-f]*'); if [ "$$a" != "$$b" ] || [ -z "$$a" ]; then echo "seed $$n: the resumed run ended differently ($$a / $$b)"; exit 1; fi; done; echo "10 seeds: a run resumed at every 4th save point ends at the same wave and score: OK"
.PHONY: runtest-save

# the app's screen flow (app_flow.c) with fake screens and a fake run driver, over the real save slots; make flowtest && build/flowtest
FLOW_SRCS := flowtest.c ../source/app_flow.c ../source/game_settings.c ../source/achv_toast_text.c ../source/run_settings.c ../source/win_gains.c ../source/run_history.c ../source/history_record.c ../source/halloffame.c ../source/halloffame_record.c ../source/custom_run.c ../source/profile_tx.c ../source/custom_store.c $(OBS_SRCS) ../source/run_saves.c ../source/system_data.c ../source/starter_data.c ../menus/menus_data.c $(APP)/source/save.c $(wildcard $(GC)/src/*.c) $(wildcard $(GC)/gen/out/*.c) $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(RW)/src/*.c) $(RW)/gen/out/reward_data.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/flowtest: $(FLOW_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) $(FLOW_SRCS) -lm -o $@
flowtest: build/flowtest
.PHONY: flowtest

# selected New Game mode persistence, including compatibility with the previous two-byte settings file
build/run_settings_test: run_settings_test.c ../source/run_settings.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I$(GC)/include -I$(RC)/include -I$(RC)/gen/out -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined $^ -lm -o $@
run_settings_test: build/run_settings_test
.PHONY: run_settings_test

# a run save one turn away from game over or from clearing the run, for looking at those screens on a real build (see mkfixture.c);
# make mkfixture && (cd /some/folder && /path/to/build/mkfixture clear)
build/mkfixture: mkfixture.c ../source/run_saves.c ../source/run_history.c ../source/history_record.c $(APP)/source/save.c $(wildcard $(GC)/src/*.c) $(wildcard $(GC)/gen/out/*.c) $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(RW)/src/*.c) $(RW)/gen/out/reward_data.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) $^ -lm -o $@
mkfixture: build/mkfixture
.PHONY: mkfixture

# the starter select screen's input rules (menus/starter_model.c), button by button; no game-core in it
build/startertest: startertest.c ../menus/starter_model.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../menus -I$(APP)/include $(CFLAGS) -fsanitize=address,undefined $^ -lm -o $@
# the same rules built with upstream's 9 x 9 grid (-DSM_UPSTREAM_GRID): the checks taken from upstream's numbers
build/startertest_upstream: startertest.c ../menus/starter_model.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) -DSM_UPSTREAM_GRID -I../menus -I$(APP)/include $(CFLAGS) -fsanitize=address,undefined $^ -lm -o $@
startertest: build/startertest build/startertest_upstream
.PHONY: startertest

# the starter select's data (starter_data.c) and the system data on the SD card (system_data.c) over real game-core and the real
# save.c; make starter_data_test && build/starter_data_test [random systems]
CORE_SRCS := $(wildcard $(GC)/src/*.c) $(wildcard $(GC)/gen/out/*.c) $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(RW)/src/*.c) $(RW)/gen/out/reward_data.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
SDATA_SRCS := starter_data_test.c ../source/starter_data.c ../source/starter_filter.c ../source/system_data.c ../menus/menus_data.c $(APP)/source/save.c $(CORE_SRCS)
build/starter_data_test: $(SDATA_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(SDATA_SRCS) -lm -o $@
starter_data_test: build/starter_data_test
.PHONY: starter_data_test

# the starter select screen itself (menus/starter.c, the host and the data) with a fake drawing layer, over real game-core;
# make starter_ui_test && build/starter_ui_test [fuzz sessions]
SUI_SRCS := starter_ui_test.c ../menus/starter.c ../menus/starter_model.c ../menus/menus_data.c ../menus/menus_names.c ../menus/move_names.c ../source/starter_host.c ../source/starter_filter.c ../source/starter_data.c ../source/challenge_model.c $(CORE_SRCS)
build/starter_ui_test: $(SUI_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(SUI_SRCS) -lm -o $@
starter_ui_test: build/starter_ui_test
.PHONY: starter_ui_test

# the challenge screen (source/challenge_screen.c) with a fake UI stack and drawing layer; make challenge_screen_test && build/challenge_screen_test
CHS_SRCS := challenge_screen_test.c ../source/challenge_screen.c ../source/challenge_model.c $(CORE_SRCS)
build/challenge_screen_test: $(CHS_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined $(CHS_SRCS) -lm -o $@
challenge_screen_test: build/challenge_screen_test
.PHONY: challenge_screen_test

# Classic (Fusion)'s Fusion Modifiers screen (source/fusion_modifiers.c, with the challenge screen's parts), the same way
FMS_SRCS := fusion_modifiers_test.c ../source/fusion_modifiers.c ../source/challenge_screen.c ../source/challenge_model.c $(CORE_SRCS)
build/fusion_modifiers_test: $(FMS_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined $(FMS_SRCS) -lm -o $@
fusion_modifiers_test: build/fusion_modifiers_test
.PHONY: fusion_modifiers_test

# the challenge screen's model (source/challenge_model.c) over real game-core; make challenge_model_test && build/challenge_model_test
CHM_SRCS := challenge_model_test.c ../source/challenge_model.c $(CORE_SRCS)
build/challenge_model_test: $(CHM_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(CHM_SRCS) -lm -o $@
challenge_model_test: build/challenge_model_test
.PHONY: challenge_model_test

# the combat observer (source/combat_observer.c over custom-core's reducer) on literal event fixtures; make observer_test && build/observer_test
OBSERVER_CPPFLAGS := $(CPPFLAGS) -I$(CCORE)/include -I$(GC)/include -I$(RC)/include
build/observer_test: observer_test.c $(OBS_SRCS)
	@mkdir -p build
	$(CC) $(OBSERVER_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined observer_test.c $(OBS_SRCS) -o $@
observer_test: build/observer_test
.PHONY: observer_test

# the post-mortem screen and the result screen's way to it, over the real observer and reducer, with a fake drawing layer
PM_CPPFLAGS := $(CPPFLAGS) -I$(CCORE)/include -I$(GC)/include -I$(RC)/include -I../gen -I$(APP)/include
PM_SRCS := postmortem_test.c ../source/postmortem_screen.c ../source/result_screen.c ../source/achv_toast.c ../gen/gm_enum_names.c $(OBS_SRCS)
build/postmortem_test: $(PM_SRCS)
	@mkdir -p build
	$(CC) $(PM_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(PM_SRCS) -lm -o $@
postmortem_test: build/postmortem_test
.PHONY: postmortem_test

# the result screen's pages and bars for what a Classic win gave (source/result_screen.c with win_gains.h's items), with a fake UI stack and drawing layer
RG_SRCS := result_gains_test.c ../source/result_screen.c ../source/achv_toast.c ../gen/gm_enum_names.c
build/result_gains_test: $(RG_SRCS)
	@mkdir -p build
	$(CC) $(PM_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(RG_SRCS) -lm -o $@
result_gains_test: build/result_gains_test
.PHONY: result_gains_test

# source/fusion_palette.c (a fused Pokemon's sprite colours) against the real Pokemon.updateFusionPalette: fixtures/fusion-palette.native.txt.gz
# is a trace of the upstream run (game/tools/fusionpalettediff.sh makes a new one and replays it)
FP_SRCS := fusion_palette_test.c ../source/fusion_palette.c $(BC)/src/rng.c
build/fusion_palette_test: $(FP_SRCS)
	@mkdir -p build
	$(CC) -I../include -I$(BC)/include $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(FP_SRCS) -lm -o $@
fusion_palette_test: build/fusion_palette_test
.PHONY: fusion_palette_test

# fp_rrt_first_frame on a sheet made by the pipeline's own encoder (tile order, palette); fixtures/rrt-first-frame.txt comes from game/tools/make_rrt_fixture.py
build/rrt_first_frame_test: rrt_first_frame_test.c ../source/fusion_palette.c $(BC)/src/rng.c
	@mkdir -p build
	$(CC) -I../include -I$(BC)/include $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $^ -lm -o $@
rrt_first_frame_test: build/rrt_first_frame_test
.PHONY: rrt_first_frame_test

# menus/ifpak.c (the optional Infinite Fusion sprite pack) on a pack made by assets-pipeline/if_pack.py: fixtures/ifpak.txt from game/tools/make_ifpak_fixture.py
build/ifpak_test: ifpak_test.c ../menus/ifpak.c ../source/fusion_palette.c $(BC)/src/rng.c
	@mkdir -p build
	$(CC) -I../include -I../menus -I$(BC)/include $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $^ -lm -o $@
ifpak_test: build/ifpak_test
.PHONY: ifpak_test

# upstream's CharSprite (source/char_sprite.c) with a fake drawing layer
CS_SRCS := char_sprite_test.c ../source/char_sprite.c
build/char_sprite_test: $(CS_SRCS)
	@mkdir -p build
	$(CC) $(PM_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(CS_SRCS) -lm -o $@
char_sprite_test: build/char_sprite_test
.PHONY: char_sprite_test

# the message box (source/ui_widgets.c): typing, pages and the @c / @d / @s markers, over a fake text and drawing layer
MB_SRCS := msgbox_test.c ../source/ui_widgets.c
build/msgbox_test: $(MB_SRCS)
	@mkdir -p build
	$(CC) $(PM_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(MB_SRCS) -lm -o $@
msgbox_test: build/msgbox_test
.PHONY: msgbox_test

# the Yes / No box passes SELECT (the stat changes) on to the screen under it (source/ui_widgets.c), over a fake text and drawing layer
CST_UIW ?= ../source/ui_widgets.c
CST_OUT ?= build/confirm_stats_test
$(CST_OUT): confirm_stats_test.c $(CST_UIW)
	@mkdir -p $(dir $@)
	$(CC) $(PM_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined confirm_stats_test.c $(CST_UIW) -lm -o $@
confirm_stats_test: $(CST_OUT)
.PHONY: confirm_stats_test

# which of the enemy's items the foe bar shows (source/run_foe_items.h: those of the Pokemon on the field, and the tokens); make foe_items_test && build/foe_items_test
FI_HDR ?= ../source/run_foe_items.h
FI_OUT ?= build/foe_items_test
$(FI_OUT): foe_items_test.c $(FI_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(PM_CPPFLAGS) -I$(GC)/src $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined -DFI_HEADER='"$(FI_HDR)"' foe_items_test.c -lm -o $@
foe_items_test: $(FI_OUT)
.PHONY: foe_items_test

# the Nemesis Radar (source/radar_screen.c) over custom-core's real validators, with a fake drawing layer; make radar_test && build/radar_test [fuzz sessions]
RADAR_CPPFLAGS := $(CPPFLAGS) -I$(CCORE)/include -I$(CCORE)/tests -I../gen -I$(APP)/include
RADAR_SRCS := radar_test.c ../source/radar_screen.c ../source/custom_core_build.c ../gen/gm_enum_names.c
build/radar_test: $(RADAR_SRCS)
	@mkdir -p build
	$(CC) $(RADAR_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(RADAR_SRCS) -o $@
radar_test: build/radar_test
.PHONY: radar_test

# the Achievements list (source/achv_screen.c) over game-core's real achievement table, with a fake drawing layer; make achv_screen_test && build/achv_screen_test
ACHV_SRCS := achv_screen_test.c ../source/achv_screen.c ../source/up_achv_text.c ../source/custom_core_build.c $(CORE_SRCS)
build/achv_screen_test: $(ACHV_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(ACHV_SRCS) -lm -o $@
achv_screen_test: build/achv_screen_test
.PHONY: achv_screen_test
# the same test over another copy of the screen, linked against the prebuilt core library so a planted bug builds in seconds (achv_screen_plant.sh):
# make ACS_SCREEN=<screen.c> ACS_OUT=<exe> <exe>
ACS_SCREEN ?= ../source/achv_screen.c
ACS_OUT ?= build/achv_screen_test
ifneq ($(ACS_OUT),build/achv_screen_test)
$(ACS_OUT): achv_screen_test.c $(ACS_SCREEN) ../source/up_achv_text.c ../source/custom_core_build.c build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined achv_screen_test.c $(ACS_SCREEN) ../source/up_achv_text.c ../source/custom_core_build.c build/ptx_core.a -lm -o $@
endif

# a Mystery Encounter's question and picks (source/me_screen.c, source/me_flow.c) over game-core's real option checks and battle-core's formatter, with a fake drawing layer; make me_screen_test && build/me_screen_test
ME_SRCS := ../gen/gm_trainer_art.c me_screen_test.c ../source/me_screen.c ../source/me_flow.c ../menus/item_ui.c ../gen/gm_item_ui.c $(CORE_SRCS)
build/me_screen_test: $(ME_SRCS) fixtures/mystery-encounters-en.inc ../../game-core/tests/challengers.native.inc
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(ME_SRCS) -lm -o $@
me_screen_test: build/me_screen_test
.PHONY: me_screen_test

# the achievement hooks of the run driver (source/achv_hooks.c) over real game-core system data; make achv_hooks_test && build/achv_hooks_test
HOOK_SRCS := achv_hooks_test.c ../source/achv_hooks.c $(CORE_SRCS)
build/achv_hooks_test: $(HOOK_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(HOOK_SRCS) -lm -o $@
achv_hooks_test: build/achv_hooks_test
.PHONY: achv_hooks_test
# the same test over another copy of the hooks, linked against the prebuilt core library so a planted bug builds in seconds (achv_hooks_plant.sh):
# make AHK_SRC=<hooks.c> AHK_OUT=<exe> <exe>
AHK_SRC ?= ../source/achv_hooks.c
AHK_OUT ?= build/achv_hooks_test
ifneq ($(AHK_OUT),build/achv_hooks_test)
$(AHK_OUT): achv_hooks_test.c $(AHK_SRC) build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined achv_hooks_test.c $(AHK_SRC) build/ptx_core.a -lm -o $@
endif

# the achievement bar (source/achv_toast.c, achv_toast_text.c): its queue and timing, and the words and art of the custom achievements' bars; make achv_toast_test && build/achv_toast_test
TOAST_SRCS := achv_toast_test.c ../source/achv_toast.c ../source/achv_toast_text.c $(CORE_SRCS)
build/achv_toast_test: $(TOAST_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(TOAST_SRCS) -lm -o $@
achv_toast_test: build/achv_toast_test
.PHONY: achv_toast_test

# the capsule-machine presentation (source/capsule_model.c + capsule_screen.c) with a fake drawing layer; make capsule_test && build/capsule_test [fuzz sessions]
CAPSULE_SRCS := capsule_test.c ../source/capsule_model.c ../source/capsule_screen.c
build/capsule_test: $(CAPSULE_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I$(APP)/include $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(CAPSULE_SRCS) -lm -o $@
capsule_test: build/capsule_test
.PHONY: capsule_test

# a custom.sav with remembered enemies, for looking at the Radar on a real build (see mkcustom.c); make mkcustom && (cd /some/folder && /path/to/build/mkcustom few)
build/mkcustom: mkcustom.c ../source/custom_core_build.c $(APP)/source/save.c
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I$(CCORE)/include -I$(APP)/include $(CFLAGS) mkcustom.c ../source/custom_core_build.c $(APP)/source/save.c -o $@
mkcustom: build/mkcustom
.PHONY: mkcustom

# a system.sav with chosen vouchers and eggs, for looking at the Capsule Machine on a real build (see mksystem.c); make mksystem && (cd /some/folder && /path/to/build/mksystem 12 3 2 1)
build/mksystem: mksystem.c $(APP)/source/save.c build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) mksystem.c $(APP)/source/save.c build/ptx_core.a -lm -o $@
mksystem: build/mksystem
.PHONY: mksystem

# the music: the chooser (source/bgm_choose.c) against upstream's own Battle.getBgmOverride (bgm_expected.c, dumped by tools/dump-bgm.test.ts:
# every wave, every species and form, every trainer), then the player (bgm_player.c) and the scene calls (bgm.c) over a fake DSP (snd_fake.c);
# make bgmtest && build/bgmtest [BGM_TRACKS=<one track name per line>]
BGM_PLAYER ?= ../source/bgm_player.c
BGM_SCENES ?= ../source/bgm.c
BGM_OUT ?= build/bgmtest
BGM_SRCS := bgmtest.c snd_fake.c bgm_expected.c ../source/game_settings.c $(APP)/source/save.c ../source/bgm_choose.c $(BGM_SCENES) $(BGM_PLAYER) ../gen/gm_bgm_data.c ../gen/gm_enum_names.c $(wildcard $(RC)/src/*.c) $(wildcard $(RC)/gen/out/*.c) $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c)
$(BGM_OUT): $(BGM_SRCS)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(BGM_SRCS) -lm -o $@
bgmtest: build/bgmtest
.PHONY: bgmtest

# the 3DS sound code's looping voices: the real assets-pipeline/app-src/source/snd.c over a fake DSP (ndsp_fake/3ds.h); make snd_loop_test && build/snd_loop_test
# (snd_loop_plant.sh changes one thing in a copy of snd.c at a time: every copy must fail)
SND_LOOP_C ?= $(APP)/source/snd.c
SND_LOOP_OUT ?= build/snd_loop_test
$(SND_LOOP_OUT): snd_loop_test.c $(SND_LOOP_C) ndsp_fake/3ds.h $(APP)/include/snd.h
	@mkdir -p $(dir $@)
	$(CC) -I ndsp_fake -I$(APP)/include -O1 -g -std=gnu11 -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined snd_loop_test.c $(SND_LOOP_C) -lm -o $@
snd_loop_test: build/snd_loop_test
.PHONY: snd_loop_test

# the real screen stack (source/ui.c: pushes, pops and fades) over a fake libctru (ui_stack_fake/3ds.h); make ui_stack_test && build/ui_stack_test
# (ui_stack_plant.sh builds it over changed copies of ui.c: make UI_STACK_C=<ui.c copy> UI_STACK_OUT=<exe> <exe>)
UI_STACK_C ?= ../source/ui.c
UI_STACK_OUT ?= build/ui_stack_test
$(UI_STACK_OUT): ui_stack_test.c $(UI_STACK_C) ../include/ui.h ui_stack_fake/3ds.h
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) -I ui_stack_fake -O1 -g -std=gnu11 -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined ui_stack_test.c $(UI_STACK_C) -lm -o $@
ui_stack_test: build/ui_stack_test
.PHONY: ui_stack_test

# the menus' image cache rules (menus/img_cache.c) against fake loads: a failed load is not "missing", idle icon sheets are given back
# make img_cache_test && build/img_cache_test
build/img_cache_test: img_cache_test.c ../menus/img_cache.c ../menus/img_cache.h
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../menus -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined img_cache_test.c ../menus/img_cache.c -o $@
img_cache_test: build/img_cache_test
.PHONY: img_cache_test

# the profile transaction owner (profile_tx.c over system_data.c and custom_store.c, real game-core gacha and the real save.c) under fault
# injection; make profile_tx_test && build/profile_tx_test [fuzz scenarios]
PTX_SRCS := profile_tx_test.c ../source/profile_tx.c ../source/system_data.c ../source/custom_store.c ../source/custom_core_build.c $(APP)/source/save.c $(CORE_SRCS)
build/profile_tx_test: $(PTX_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(PTX_SRCS) -lm -o $@
profile_tx_test: build/profile_tx_test
.PHONY: profile_tx_test

# the list of Daily Runs won (source/daily_clears.c); make daily_clears_test && build/daily_clears_test
DCL_OWN := daily_clears_test.c ../source/daily_clears.c $(APP)/source/save.c
build/daily_clears_test: $(DCL_OWN) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(DCL_OWN) build/ptx_core.a -lm -o $@
daily_clears_test: build/daily_clears_test
.PHONY: daily_clears_test

# the Settings screen (source/settings_screen.c) over the real options and run settings, a fake card and drawing layer; make settings_screen_test && build/settings_screen_test
SSC_SRC ?= ../source/settings_screen.c
SSC_OUT ?= build/settings_screen_test
$(SSC_OUT): settings_screen_test.c $(SSC_SRC) ../source/game_settings.c ../source/run_settings.c
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined settings_screen_test.c $(SSC_SRC) ../source/game_settings.c ../source/run_settings.c -lm -o $@
settings_screen_test: build/settings_screen_test
.PHONY: settings_screen_test

# the message before a fusion (source/fusion_preview.c) with a fake game-core answer and drawing layer; make fusion_preview_test && build/fusion_preview_test
FPV_SRC ?= ../source/fusion_preview.c
FPV_OUT ?= build/fusion_preview_test
$(FPV_OUT): fusion_preview_test.c $(FPV_SRC) ../include/fusion_preview.h
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined fusion_preview_test.c $(FPV_SRC) -lm -o $@
fusion_preview_test: $(FPV_OUT)
.PHONY: fusion_preview_test

# the scene of a fusion (source/fusion_scene.c) over a fake drawing layer; make fusion_scene_test && build/fusion_scene_test
FSC_SRC ?= ../source/fusion_scene.c
FSC_OUT ?= build/fusion_scene_test
$(FSC_OUT): fusion_scene_test.c $(FSC_SRC) ../include/fusion_scene.h
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined fusion_scene_test.c $(FSC_SRC) -lm -o $@
fusion_scene_test: $(FSC_OUT)
.PHONY: fusion_scene_test

# Classic (Fusion)'s questions and PC (source/fusion_ops.c, source/pc_screen.c) over the real game-core; make fusion_ui_test && build/fusion_ui_test
FUI_SRC ?= ../source/fusion_ops.c ../source/pc_screen.c ../source/fusion_preview.c
FUI_OUT ?= build/fusion_ui_test
$(FUI_OUT): fusion_ui_test.c $(FUI_SRC) $(CORE_SRCS) ../include/fusion_ops.h ../include/pc_screen.h ../include/fusion_preview.h
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined fusion_ui_test.c $(FUI_SRC) $(CORE_SRCS) -lm -o $@
fusion_ui_test: $(FUI_OUT)
.PHONY: fusion_ui_test

# an Infinite Fusion picture in battle: its size, and its copies in a move animation; make fusion_look_test && build/fusion_look_test
FLK_VIEW ?= ../source/battle_view.c
FLK_ANIM ?= ../source/battle_anim.c
FLK_OUT ?= build/fusion_look_test
$(FLK_OUT): fusion_look_test.c $(FLK_VIEW) $(FLK_ANIM) ../include/battle_anim.h ../menus/menus.h ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p $(dir $@)
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -DBV_FILE='"$(FLK_VIEW)"' -ffunction-sections -fdata-sections fusion_look_test.c $(FLK_ANIM) ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -ljansson -lm -o $@
fusion_look_test: $(FLK_OUT)
.PHONY: fusion_look_test

# which Infinite Fusion picture a pair is drawn with (source/fusion_design.c) and its picker (source/fusion_design_screen.c) over the real pack reader and a
# pack of made-up pictures, a fake card and drawing layer; make fusion_design_test && build/fusion_design_test fixtures/ifpak.txt
FDES_SRC ?= ../source/fusion_design.c
FDSC_SRC ?= ../source/fusion_design_screen.c
FDES_OUT ?= build/fusion_design_test
$(FDES_OUT): fusion_design_test.c $(FDES_SRC) $(FDSC_SRC) ../menus/ifpak.c ../include/fusion_design.h ../include/fusion_design_screen.h
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined fusion_design_test.c $(FDES_SRC) $(FDSC_SRC) ../menus/ifpak.c -lm -o $@
fusion_design_test: $(FDES_OUT)
.PHONY: fusion_design_test

# a fused Pokemon whose second half is Wishiwashi is drawn with its "s" design while it schools (source/fusion_design.c); make fusion_school_test &&
# build/fusion_school_test fixtures/ifpak_school.txt
FSCH_OUT ?= build/fusion_school_test
$(FSCH_OUT): fusion_school_test.c $(FDES_SRC) ../menus/ifpak.c ../include/fusion_design.h
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined fusion_school_test.c $(FDES_SRC) ../menus/ifpak.c -lm -o $@
fusion_school_test: $(FSCH_OUT)
.PHONY: fusion_school_test

# the options the port obeys (source/game_settings.c); make game_settings_test && build/game_settings_test
GSET_SRC ?= ../source/game_settings.c
GSET_OUT ?= build/game_settings_test
$(GSET_OUT): game_settings_test.c $(GSET_SRC) $(APP)/source/save.c
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined game_settings_test.c $(GSET_SRC) $(APP)/source/save.c -o $@
game_settings_test: build/game_settings_test
.PHONY: game_settings_test

# the words and art of upstream's own achievements (source/up_achv_text.c); make up_achv_text_test && build/up_achv_text_test
UAT_SRC ?= ../source/up_achv_text.c
UAT_OUT ?= build/up_achv_text_test
$(UAT_OUT): up_achv_text_test.c $(UAT_SRC) build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined up_achv_text_test.c $(UAT_SRC) build/ptx_core.a -lm -o $@
up_achv_text_test: build/up_achv_text_test
.PHONY: up_achv_text_test

# the words and art of upstream's vouchers (source/voucher_text.c) over game-core's real table; make voucher_text_test && build/voucher_text_test
VTX_SRC ?= ../source/voucher_text.c
VTX_OUT ?= build/voucher_text_test
$(VTX_OUT): voucher_text_test.c $(VTX_SRC) build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined voucher_text_test.c $(VTX_SRC) build/ptx_core.a -lm -o $@
voucher_text_test: build/voucher_text_test
.PHONY: voucher_text_test

# the Field view's panel (source/field_panel.c + field_panel_state.c, upstream's arena flyout) with a fake text and window layer; make field_panel_test && build/field_panel_test
FPN_SRC ?= ../source/field_panel.c
FPN_OUT ?= build/field_panel_test
FPN_STATE ?= ../source/field_panel_state.c
# the tracker reads the move table's PP: battle-core's real data (1 MB of C), built once and without the sanitizers, not again for each of the plants
build/fpn_pr_data.o: $(BC)/gen/out/pr_data.c
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -c $< -o $@
$(FPN_OUT): field_panel_test.c $(FPN_SRC) $(FPN_STATE) ../gen/gm_enum_names.c build/fpn_pr_data.o
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined field_panel_test.c $(FPN_SRC) $(FPN_STATE) ../gen/gm_enum_names.c build/fpn_pr_data.o -lm -o $@
field_panel_test: build/field_panel_test
.PHONY: field_panel_test

# the Vouchers page (source/vouchers_screen.c) over game-core's real table and the real words, with a fake drawing layer; make vouchers_screen_test && build/vouchers_screen_test
VSC_SRC ?= ../source/vouchers_screen.c
VSC_OUT ?= build/vouchers_screen_test
$(VSC_OUT): vouchers_screen_test.c $(VSC_SRC) ../source/voucher_text.c build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined vouchers_screen_test.c $(VSC_SRC) ../source/voucher_text.c build/ptx_core.a -lm -o $@
vouchers_screen_test: build/vouchers_screen_test
.PHONY: vouchers_screen_test

# the play-time counter of Game Stats (system_data.c: sysd_play_tick, folded into the profile at sysd_save); make play_time_test && build/play_time_test
PLAYT_OWN := play_time_test.c ../source/system_data.c $(APP)/source/save.c
build/play_time_test: $(PLAYT_OWN) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(PLAYT_OWN) build/ptx_core.a -lm -o $@
play_time_test: build/play_time_test
.PHONY: play_time_test

# the compiled-in texts of lorenzo's own content (include/own_texts.h: Special Order, the ability of Mega Tatsugiri)
own_texts_test: build/own_texts_test
build/own_texts_test: own_texts_test.c ../include/own_texts.h
	@mkdir -p build
	$(CC) -I../include $(CFLAGS) $< -o $@
.PHONY: own_texts_test

# what the Game Stats screen shows (source/gamestats_model.c) against upstream's own handler (fixtures/game-stats-screen.native.txt.gz, made by
# gamestats-screen.producer.test.ts); make gamestats_model_test && build/gamestats_model_test fixtures/game-stats-screen.native.txt.gz
GSM_OWN := gamestats_model_test.c ../source/gamestats_model.c
build/gamestats_model_test: $(GSM_OWN) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(GSM_OWN) build/ptx_core.a -lm -o $@
gamestats_model_test: build/gamestats_model_test
.PHONY: gamestats_model_test
# the same test built over another copy of the model (gamestats_model_plant.sh): make GSM_MODEL=<model.c> BUILD_OUT=<exe> <exe>
GSM_MODEL ?= ../source/gamestats_model.c
BUILD_OUT ?= build/gamestats_model_test
ifneq ($(BUILD_OUT),build/gamestats_model_test)
$(BUILD_OUT): gamestats_model_test.c $(GSM_MODEL) build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined gamestats_model_test.c $(GSM_MODEL) build/ptx_core.a -lm -o $@
endif

# the Game Stats screen (source/gamestats_screen.c) over the real model and a fake drawing layer; make gamestats_screen_test && build/gamestats_screen_test
GSS_OWN := gamestats_screen_test.c ../source/gamestats_screen.c ../source/gamestats_model.c
build/gamestats_screen_test: $(GSS_OWN) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(GSS_OWN) build/ptx_core.a -lm -o $@
gamestats_screen_test: build/gamestats_screen_test
.PHONY: gamestats_screen_test
# the same test built over another copy of the screen (gamestats_screen_plant.sh): make GSS_SCREEN=<screen.c> GSS_OUT=<exe> <exe>
GSS_SCREEN ?= ../source/gamestats_screen.c
GSS_OUT ?= build/gamestats_screen_test
ifneq ($(GSS_OUT),build/gamestats_screen_test)
$(GSS_OUT): gamestats_screen_test.c $(GSS_SCREEN) ../source/gamestats_model.c build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined gamestats_screen_test.c $(GSS_SCREEN) ../source/gamestats_model.c build/ptx_core.a -lm -o $@
endif

# the same test with game-core compiled once into an archive: only the files under test are rebuilt (profile_tx_mutations.py uses it)
PTX_OWN := profile_tx_test.c ../source/profile_tx.c ../source/system_data.c ../source/custom_store.c ../source/custom_core_build.c $(APP)/source/save.c
CORE_HEADERS := $(wildcard $(GC)/include/gc/*.h $(RC)/include/pr/*.h $(RW)/include/pr/*.h $(BC)/include/pr/*.h $(AI)/include/pr/*.h $(BC)/gen/out/*.h)
build/ptx_core.a: $(CORE_SRCS) $(CORE_HEADERS)
	@mkdir -p build/ptxobj
	@for f in $(CORE_SRCS); do o=build/ptxobj/$$(echo $$f | tr '/.' '__').o; $(CC) $(RUN_CPPFLAGS) $(CFLAGS) -c $$f -o $$o || exit 1; done
	ar rcs $@ build/ptxobj/*.o
build/profile_tx_test_fast: $(PTX_OWN) build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(PTX_OWN) build/ptx_core.a -lm -o $@
profile_tx_test_fast: build/profile_tx_test_fast
.PHONY: profile_tx_test_fast

# the capsule machine (task C09). gacha_host_test: the purchase logic (gacha_host.c over profile_tx.c, system_data.c and the real save.c, real
# game-core gacha) under fault injection; gacha_screen_test: the menu (gacha_screen.c) driven by buttons over the real capsule screen, with a fake
# drawing layer. Both link the game-core archive built once for profile_tx_test_fast (only the files under test are rebuilt; the test files are
# sanitized): make gacha_host_test gacha_screen_test && build/gacha_host_test [states] && build/gacha_screen_test [fuzz steps]
GH_OWN := gacha_host_test.c ../source/gacha_host.c ../source/capsule_model.c ../source/profile_tx.c ../source/system_data.c ../source/custom_store.c ../source/custom_core_build.c $(APP)/source/save.c
GS_OWN := gacha_screen_test.c ../source/gacha_screen.c ../source/capsule_screen.c $(wordlist 2,99,$(GH_OWN))
build/gacha_host_test: $(GH_OWN) build/ptx_core.a gacha_test_common.h
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(GH_OWN) build/ptx_core.a -lm -o $@
gacha_host_test: build/gacha_host_test
build/gacha_screen_test: $(GS_OWN) build/ptx_core.a gacha_test_common.h
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(GS_OWN) build/ptx_core.a -lm -o $@
gacha_screen_test: build/gacha_screen_test
.PHONY: gacha_host_test gacha_screen_test

# the optional Nemesis rematch of a custom run (task C10): custom_run.c over the real game-core run (through ptx_core.a), the real store,
# profile_tx, run_saves and observer, with a mini driver that mirrors run_screen.c; make custom_run_test && build/custom_run_test [seeds]
CR_OWN := custom_run_test.c ../source/custom_run.c ../source/custom_store.c ../source/profile_tx.c ../source/system_data.c ../source/run_saves.c ../source/combat_observer.c ../source/custom_core_build.c $(APP)/source/save.c
build/custom_run_test: $(CR_OWN) build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) -I$(GC)/src $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(CR_OWN) build/ptx_core.a -lm -o $@
custom_run_test: build/custom_run_test
.PHONY: custom_run_test

# the custom content metadata on the SD card (custom_store.c + custom-core's codec, over the app's real save.c); make store_test && build/store_test
STORE_SRCS := store_test.c ../source/custom_store.c ../source/custom_core_build.c $(APP)/source/save.c
build/store_test: $(STORE_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I$(CCORE)/include -I$(GC)/include -I$(GC)/gen/out -I$(RC)/include -I$(RC)/gen/out -I$(APP)/include $(CFLAGS) -fsanitize=address,undefined $(STORE_SRCS) -lm -o $@
store_test: build/store_test
.PHONY: store_test

# the shadows source/ui_text.c draws with, over a fake rr; make text_tone_test && build/text_tone_test
TONE_SRCS := text_tone_test.c ../source/ui_text.c
build/text_tone_test: $(TONE_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined $(TONE_SRCS) -lm -o $@
text_tone_test: build/text_tone_test
.PHONY: text_tone_test

# the save slot list (source/slot_screen.c) with a fake UI stack and drawing layer; make slot_screen_test && build/slot_screen_test
SLOT_SCREEN_SRCS := slot_screen_test.c ../source/slot_screen.c
build/slot_screen_test: $(SLOT_SCREEN_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined $(SLOT_SCREEN_SRCS) -lm -o $@
slot_screen_test: build/slot_screen_test
.PHONY: slot_screen_test

# the Run History (source/history_screen.c) with a fake UI stack, drawing layer and Summary screen; make history_screen_test && build/history_screen_test
HIST_SCREEN_SRCS := history_screen_test.c ../source/history_screen.c ../menus/menus_names.c $(BC)/gen/out/pr_data.c
build/history_screen_test: $(HIST_SCREEN_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(HIST_SCREEN_SRCS) -lm -o $@
history_screen_test: build/history_screen_test
.PHONY: history_screen_test

# the Hall of Fame screen (source/halloffame_screen.c) with a fake UI stack, drawing layer, sprite loader and Summary screen; make halloffame_screen_test && build/halloffame_screen_test
# (halloffame_plant.sh: make HOFS_C=<halloffame_screen.c> HOFS_OUT=<exe> <exe>)
HOFS_C ?= ../source/halloffame_screen.c
HOFS_OUT ?= build/halloffame_screen_test
$(HOFS_OUT): halloffame_screen_test.c $(HOFS_C)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined halloffame_screen_test.c $(HOFS_C) -lm -o $@
halloffame_screen_test: $(HOFS_OUT)
.PHONY: halloffame_screen_test

# the text entry screen (source/name_entry.c) with a fake UI stack and drawing layer; make name_entry_test && build/name_entry_test
NAME_ENTRY_SRCS := name_entry_test.c ../source/name_entry.c
build/name_entry_test: $(NAME_ENTRY_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../include -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined $(NAME_ENTRY_SRCS) -lm -o $@
name_entry_test: build/name_entry_test
.PHONY: name_entry_test

# the in-run menu (source/run_menu.c) with a fake UI stack and drawing layer; make run_menu_test && build/run_menu_test
RUN_MENU_SRCS := run_menu_test.c ../source/run_menu.c
build/run_menu_test: $(RUN_MENU_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../include -I../../assets-pipeline/app-src/include $(CFLAGS) -fsanitize=address,undefined $(RUN_MENU_SRCS) -lm -o $@
run_menu_test: build/run_menu_test
.PHONY: run_menu_test

# the START + SELECT exit (include/quit_chord.h); make quit_chord_test && build/quit_chord_test
build/quit_chord_test: quit_chord_test.c ../include/quit_chord.h
	@mkdir -p build
	$(CC) -I../include $(CFLAGS) -fsanitize=address,undefined quit_chord_test.c -o $@
quit_chord_test: build/quit_chord_test
.PHONY: quit_chord_test

# Real item-party adapter + real menus: TM labels, filtering and both ways to back out.
# (party_move_edit_plant.sh and party_swap_plant.sh build the test with a changed copy of party_screen.c / menus/party.c through PARTY_SCREEN_C, PARTY_C and PARTY_ITEM_OUT)
PARTY_SCREEN_C ?= ../source/party_screen.c
PARTY_C ?= ../menus/party.c
PARTY_ITEM_OUT ?= build/party_item_test
PARTY_ITEM_SRCS := party_item_test.c party_fake.c ../menus/item_ui.c $(PARTY_SCREEN_C) ../source/summary_starter.c ../source/starter_colors.c $(PARTY_C) ../menus/menus_names.c ../menus/move_names.c ../menus/menus_data.c ../gen/gm_item_ui.c $(CORE_SRCS)
$(PARTY_ITEM_OUT): $(PARTY_ITEM_SRCS)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined $(PARTY_ITEM_SRCS) -lm -o $@
party_item_test: $(PARTY_ITEM_OUT)
.PHONY: party_item_test

# Actual battle-view draw paths with captured GPU calls; discard unrelated UI.
build/trainer_render_test: trainer_render_test.c ../source/battle_view.c ../source/tween.c ../../battle-core/gen/out/pr_data.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections trainer_render_test.c ../source/tween.c ../../battle-core/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
trainer_render_test: build/trainer_render_test
.PHONY: trainer_render_test

build/egg_hatch_ui_test: egg_hatch_ui_test.c ../source/egg_hatch_screen.c
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) egg_hatch_ui_test.c -lm -o $@
egg_hatch_ui_test: build/egg_hatch_ui_test
.PHONY: egg_hatch_ui_test

build/battle_stat_panels_test: battle_stat_panels_test.c ../source/battle_view.c ../source/tween.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections battle_stat_panels_test.c ../source/tween.c -Wl,--gc-sections -lm -o $@
battle_stat_panels_test: build/battle_stat_panels_test
.PHONY: battle_stat_panels_test

persistent_item_bar_test: build/persistent_item_bar_test
PIB_SRC ?= ../source/battle_view.c
PIB_OUT ?= build/persistent_item_bar_test
# also: the same test over a copy of battle_view.c with one line changed (tests/foe_bar_plant.sh)
$(PIB_OUT): persistent_item_bar_test.c $(PIB_SRC)
	@mkdir -p $(dir $@)
	$(CC) $(MAP_CPPFLAGS) -I../gen -I../source $(CFLAGS) -ffunction-sections -fdata-sections -DBV_FILE='"$(PIB_SRC)"' $< -Wl,--gc-sections -lm -o $@
.PHONY: persistent_item_bar_test

item_description_test: build/item_description_test
build/item_description_test: item_description_test.c ../source/battle_view.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections $< -Wl,--gc-sections -lm -o $@
.PHONY: item_description_test

hud_name_room_test: build/hud_name_room_test
HNR_SRC ?= ../source/battle_view.c
HNR_OUT ?= build/hud_name_room_test
# also: the same test over a copy of battle_view.c with one line changed (tests/hud_name_room_plant.sh)
$(HNR_OUT): hud_name_room_test.c $(HNR_SRC)
	@mkdir -p $(dir $@)
	$(CC) $(MAP_CPPFLAGS) -I../gen -I../source $(CFLAGS) -ffunction-sections -fdata-sections -DBV_FILE='"$(HNR_SRC)"' $< -Wl,--gc-sections -lm -o $@
.PHONY: hud_name_room_test

tera_button_test: build/tera_button_test
build/tera_button_test: tera_button_test.c ../source/battle_view.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections $< -Wl,--gc-sections -lm -o $@
.PHONY: tera_button_test

bottom_view_test: build/bottom_view_test
build/bottom_view_test: bottom_view_test.c ../source/battle_view.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections $< -Wl,--gc-sections -lm -o $@
.PHONY: bottom_view_test

tera_icon_test: build/tera_icon_test
build/tera_icon_test: tera_icon_test.c ../source/battle_view.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections $< -Wl,--gc-sections -lm -o $@
.PHONY: tera_icon_test

tera_sprite_test: build/tera_sprite_test
build/tera_sprite_test: tera_sprite_test.c ../source/battle_view.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections $< -Wl,--gc-sections -lm -o $@
.PHONY: tera_sprite_test

build/battle_feedback_test: battle_feedback_test.c ../source/battle_view.c $(BC)/gen/out/pr_data.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections battle_feedback_test.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
battle_feedback_test: build/battle_feedback_test
.PHONY: battle_feedback_test

build/charge_visibility_test: charge_visibility_test.c ../source/battle_events.c build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined charge_visibility_test.c ../source/battle_events.c build/ptx_core.a -lm -o $@
charge_visibility_test: build/charge_visibility_test
.PHONY: charge_visibility_test

EVENT_STORE_OWN := event_store_test.c ../source/battle_event_store.c ../source/battle_events.c
build/event_store_test: $(EVENT_STORE_OWN) $(BC)/tests/trace-capacity-test.c $(BC)/tests/trace-capacity.native.inc build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -DEVENT_STORE_LEGACY_SAVE='"$(abspath $(GC)/tests/fixtures/held-form.pr399.save)"' $(EVENT_STORE_OWN) build/ptx_core.a -Wl,--wrap=pr_phase_run -Wl,--wrap=realloc -lm -o $@
event_store_test: build/event_store_test
.PHONY: event_store_test

# Weird Dream's transformation timeline (source/dream_anim.c) against upstream's particle loops (fixtures/dream-anim.txt)
build/dream_anim_test: dream_anim_test.c ../include/dream_anim.h ../source/tween.c
	@mkdir -p build
	$(CC) $(CFLAGS) -I../include dream_anim_test.c ../source/tween.c -lm -o $@
dream_anim_test: build/dream_anim_test
.PHONY: dream_anim_test

build/boss_panel_test: boss_panel_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections boss_panel_test.c ../source/tween.c ../gen/gm_enum_names.c -Wl,--gc-sections -lm -o $@
boss_panel_test: build/boss_panel_test
.PHONY: boss_panel_test

# the final boss' second phase on the battle screen: the player's side in two columns, the boss not moved (BEV_DOUBLES)
build/final_boss_double_layout_test: final_boss_double_layout_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections final_boss_double_layout_test.c ../source/tween.c ../gen/gm_enum_names.c -Wl,--gc-sections -lm -o $@
final_boss_double_layout_test: build/final_boss_double_layout_test
.PHONY: final_boss_double_layout_test

LONE_EVENTS_SRCS := lone_player_events_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/lone_player_events_test: $(LONE_EVENTS_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(LONE_EVENTS_SRCS) -lm -o $@
lone_player_events_test: build/lone_player_events_test
.PHONY: lone_player_events_test

# which encounter lines wait for a press (include/me_pacing.h), and the boss lines through battle_events.c
ME_PACING_SRCS := me_pacing_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/me_pacing_test: $(ME_PACING_SRCS) ../include/me_pacing.h
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(ME_PACING_SRCS) -lm -o $@
me_pacing_test: build/me_pacing_test
.PHONY: me_pacing_test

# an enemy switch-in whose Pokemon the next wave has already replaced (the converter's kept enemy party)
ESI_EVENTS ?= ../source/battle_events.c
ESI_OUT ?= build/enemy_switch_in_test
ESI_SRCS = enemy_switch_in_test.c battle_setup.c $(ESI_EVENTS) $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
$(ESI_OUT): enemy_switch_in_test.c battle_setup.c $(ESI_EVENTS) $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(ESI_SRCS) -lm -o $@
enemy_switch_in_test: $(ESI_OUT)
.PHONY: enemy_switch_in_test

PERFECT_EVENTS_SRCS := perfect_being_events_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/perfect_being_events_test: $(PERFECT_EVENTS_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(PERFECT_EVENTS_SRCS) -lm -o $@
perfect_being_events_test: build/perfect_being_events_test
.PHONY: perfect_being_events_test
OVER_HEAVEN_EVENTS_SRCS := over_heaven_events_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/over_heaven_events_test: $(OVER_HEAVEN_EVENTS_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(OVER_HEAVEN_EVENTS_SRCS) -lm -o $@
over_heaven_events_test: build/over_heaven_events_test
.PHONY: over_heaven_events_test

# a lone Pokemon of the player's in a double battle: centred platform + singles bar (BEV_PLAYER_CENTRE)
build/lone_player_layout_test: lone_player_layout_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections lone_player_layout_test.c ../source/tween.c ../gen/gm_enum_names.c -Wl,--gc-sections -lm -o $@
lone_player_layout_test: build/lone_player_layout_test
.PHONY: lone_player_layout_test

# the grey behind a dialogue's portrait (showFieldOverlay) covers the whole 400x240 top screen, bands included
build/field_overlay_test: field_overlay_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections field_overlay_test.c ../source/tween.c ../gen/gm_enum_names.c -Wl,--gc-sections -lm -o $@
field_overlay_test: build/field_overlay_test
.PHONY: field_overlay_test

# the target choice of a single-target move in a double: the cursor's start, the D-pad, the flash and the bob on the top screen, the tiles' taps
build/target_select_test: target_select_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections target_select_test.c ../source/tween.c ../gen/gm_enum_names.c -Wl,--gc-sections -lm -o $@
target_select_test: build/target_select_test
.PHONY: target_select_test

# the foes' side of a double battle on the top screen: platform raised (up) with the foes, trainer and doll on their marks, smaller field
build/doubles_layout_test: doubles_layout_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections doubles_layout_test.c ../source/tween.c ../gen/gm_enum_names.c -Wl,--gc-sections -lm -o $@
doubles_layout_test: build/doubles_layout_test
.PHONY: doubles_layout_test

# which Pokemon an animation hides: the battle view asks ba_hidden about the battler a sprite belongs to (a double battle's second column went with
# the first). A plant runs this test over a changed copy of the view: make BVH_SRC=<battle_view.c> BVH_OUT=<exe> <exe> (tests/anim_hide_plant.sh)
BVH_SRC ?= ../source/battle_view.c
BVH_OUT ?= build/anim_hide_test
ifneq ($(BVH_OUT),build/anim_hide_test)
$(BVH_OUT): anim_hide_test.c $(BVH_SRC) ../source/tween.c ../gen/gm_enum_names.c
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -DBV_FILE='"$(BVH_SRC)"' -ffunction-sections -fdata-sections anim_hide_test.c ../source/tween.c ../gen/gm_enum_names.c -Wl,--gc-sections -lm -o $@
else
build/anim_hide_test: anim_hide_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections anim_hide_test.c ../source/tween.c ../gen/gm_enum_names.c -Wl,--gc-sections -lm -o $@
endif
anim_hide_test: build/anim_hide_test
.PHONY: anim_hide_test

# the design change reloading the field's fusions (battle_view.c bv_fusion_design_changed); make FDV_SRC=<battle_view.c> FDV_OUT=<exe> <exe> (tests/fusion_design_view_plant.sh)
FDV_SRC ?= ../source/battle_view.c
FDV_OUT ?= build/fusion_design_view_test
$(FDV_OUT): fusion_design_view_test.c $(FDV_SRC) ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p $(dir $@)
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -DBV_FILE='"$(FDV_SRC)"' -ffunction-sections -fdata-sections fusion_design_view_test.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
fusion_design_view_test: build/fusion_design_view_test
.PHONY: fusion_design_view_test

# a Pokemon's sprite speed with a status condition (battle_view.c: the rate table, BEV_STATUS, set_mon); make SFPS_SRC=<battle_view.c> SFPS_OUT=<exe> <exe> (tests/sprite_status_fps_plant.sh)
SFPS_SRC ?= ../source/battle_view.c
SFPS_OUT ?= build/sprite_status_fps_test
$(SFPS_OUT): sprite_status_fps_test.c $(SFPS_SRC) ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p $(dir $@)
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -DBV_FILE='"$(SFPS_SRC)"' -ffunction-sections -fdata-sections sprite_status_fps_test.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
sprite_status_fps_test: build/sprite_status_fps_test
.PHONY: sprite_status_fps_test

# the clock a Pokemon's sprite frames are read from in battle: real time (ui_real_now through bv_set_real_clock), not the game speed's. A plant runs this
# test over a changed copy of the view: make SCLK_SRC=<battle_view.c> SCLK_OUT=<exe> <exe> (tests/sprite_clock_plant.sh)
SCLK_SRC ?= ../source/battle_view.c
SCLK_OUT ?= build/sprite_clock_test
ifneq ($(SCLK_OUT),build/sprite_clock_test)
$(SCLK_OUT): sprite_clock_test.c $(SCLK_SRC) ../source/tween.c ../gen/gm_enum_names.c
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -DBV_FILE='"$(SCLK_SRC)"' -ffunction-sections -fdata-sections sprite_clock_test.c ../source/tween.c ../gen/gm_enum_names.c -Wl,--gc-sections -lm -o $@
else
build/sprite_clock_test: sprite_clock_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections sprite_clock_test.c ../source/tween.c ../gen/gm_enum_names.c -Wl,--gc-sections -lm -o $@
endif
sprite_clock_test: build/sprite_clock_test
.PHONY: sprite_clock_test

# the final boss' second phase in the battle screen's events: PR_EV_DOUBLE_START -> BEV_DOUBLES against battle-core's real wave 200
FINAL_DOUBLE_SRCS := final_boss_double_events_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/final_boss_double_events_test: $(FINAL_DOUBLE_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(FINAL_DOUBLE_SRCS) -lm -o $@
final_boss_double_events_test: build/final_boss_double_events_test
.PHONY: final_boss_double_events_test

# a boss's shields in the battle screen's events: BEV_BOSS_SHIELD against battle-core's real boss fights
BOSS_SHIELD_SRCS := boss_shield_events_test.c battle_setup.c ../source/battle_events.c $(wildcard $(BC)/src/*.c $(BC)/gen/out/*.c) $(wildcard $(AI)/src/*.c $(AI)/gen/out/*.c)
build/boss_shield_events_test: $(BOSS_SHIELD_SRCS)
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) $(BOSS_SHIELD_SRCS) -lm -o $@
boss_shield_events_test: build/boss_shield_events_test
.PHONY: boss_shield_events_test

build/final_boss_dialogue_events_test: final_boss_dialogue_events_test.c battle_setup.c ../source/battle_events.c build/ptx_core.a
	@mkdir -p build
	$(CC) $(CPPFLAGS) -I../gen -I../../assets-pipeline/app-src/include $(CFLAGS) final_boss_dialogue_events_test.c battle_setup.c ../source/battle_events.c build/ptx_core.a -lm -o $@
final_boss_dialogue_events_test: build/final_boss_dialogue_events_test
.PHONY: final_boss_dialogue_events_test

build/final_boss_dialogue_playback_test: final_boss_dialogue_playback_test.c ../source/battle_view.c ../source/ui_widgets.c ../source/tween.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections final_boss_dialogue_playback_test.c ../source/ui_widgets.c ../source/tween.c -Wl,--gc-sections -lm -o $@
final_boss_dialogue_playback_test: build/final_boss_dialogue_playback_test
.PHONY: final_boss_dialogue_playback_test

# DIO's time stop and its sounds (se/the_world, se/the_world_resume): the real BEV_WORLD steps
build/the_world_sound_test: the_world_sound_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections the_world_sound_test.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
the_world_sound_test: build/the_world_sound_test
.PHONY: the_world_sound_test

# Settings' options in the battle view (bv_set_options): HP and EXP bar speeds, move animations. A plant runs it over a changed copy of the view:
# make BO_SRC=<battle_view.c> BO_OUT=<exe> <exe> (tests/battle_options_plant.sh)
BO_SRC ?= ../source/battle_view.c
BO_OUT ?= build/battle_options_test
$(BO_OUT): battle_options_test.c $(BO_SRC) ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p $(dir $@)
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -DBV_FILE='"$(BO_SRC)"' -ffunction-sections -fdata-sections battle_options_test.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
battle_options_test: build/battle_options_test
.PHONY: battle_options_test

# The type icons on the battle info boxes and Settings' Type Icons (bv_set_type_icons). A plant runs it over a changed copy of the view:
# make TI_SRC=<battle_view.c> TI_OUT=<exe> <exe> (tests/type_icons_plant.sh)
TI_SRC ?= ../source/battle_view.c
TI_OUT ?= build/type_icons_test
$(TI_OUT): type_icons_test.c $(TI_SRC) ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p $(dir $@)
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -DBV_FILE='"$(TI_SRC)"' -ffunction-sections -fdata-sections type_icons_test.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
type_icons_test: build/type_icons_test
.PHONY: type_icons_test

# Which species show their female icon (menus/icon.c, getIconId). A plant runs it over a changed copy of the file:
# make IC_SRC=<icon.c> IC_OUT=<exe> <exe> (tests/icon_female_plant.sh)
IC_SRC ?= ../menus/icon.c
IC_OUT ?= build/icon_female_test
$(IC_OUT): icon_female_test.c $(IC_SRC)
	@mkdir -p $(dir $@)
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -DIC_FILE='"$(IC_SRC)"' icon_female_test.c $(BC)/gen/out/pr_data.c -lm -o $@
icon_female_test: build/icon_female_test
.PHONY: icon_female_test

# the final boss' Eternamax change on the battle screen: the white tween and the field zoom that keeps the 1.5x sprite inside the screen
build/final_boss_form_anim_test: final_boss_form_anim_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections final_boss_form_anim_test.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
final_boss_form_anim_test: build/final_boss_form_anim_test
.PHONY: final_boss_form_anim_test
build/jobin_view_test: jobin_view_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections jobin_view_test.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
jobin_view_test: build/jobin_view_test
.PHONY: jobin_view_test
build/perfect_being_view_test: perfect_being_view_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections perfect_being_view_test.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
perfect_being_view_test: build/perfect_being_view_test
.PHONY: perfect_being_view_test
build/nemesis_intro_view_test: nemesis_intro_view_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections nemesis_intro_view_test.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
nemesis_intro_view_test: build/nemesis_intro_view_test
.PHONY: nemesis_intro_view_test
build/over_heaven_view_test: over_heaven_view_test.c ../source/battle_view.c ../source/tween.c ../gen/gm_enum_names.c
	@mkdir -p build
	$(CC) $(MAP_CPPFLAGS) -I../gen $(CFLAGS) -ffunction-sections -fdata-sections over_heaven_view_test.c ../source/tween.c ../gen/gm_enum_names.c $(BC)/gen/out/pr_data.c -Wl,--gc-sections -lm -o $@
over_heaven_view_test: build/over_heaven_view_test
.PHONY: over_heaven_view_test

# the app's timed-events source (source/events_host.c): the console's clock as the module's seconds, and the shipped table's effects; make events_host_test && build/events_host_test
EVH_SRCS := events_host_test.c ../source/events_host.c ../source/custom_core_build.c
build/events_host_test: $(EVH_SRCS)
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(EVH_SRCS) -lm -o $@
events_host_test: build/events_host_test
.PHONY: events_host_test

# what the title screen says about the timed events (source/events_view.c) on the shipped table; make events_view_test && build/events_view_test
EVV_VIEW ?= ../source/events_view.c
EVV_OUT ?= build/events_view_test
EVV_SRCS := events_view_test.c $(EVV_VIEW) ../source/custom_core_build.c
$(EVV_OUT): $(EVV_SRCS)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(EVV_SRCS) -lm -o $@
events_view_test: $(EVV_OUT)
.PHONY: events_view_test

# the title screen with the events banner and panel (source/title_screen.c) over the real table and clock adapter, with a fake drawing layer; make title_events_test && build/title_events_test
TEV_TITLE ?= ../source/title_screen.c
TEV_VIEW ?= ../source/events_view.c
TEV_OUT ?= build/title_events_test
TEV_SRCS := title_events_test.c $(TEV_TITLE) $(TEV_VIEW) ../source/events_host.c ../source/custom_core_build.c
$(TEV_OUT): $(TEV_SRCS)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(TEV_SRCS) -lm -o $@
title_events_test: $(TEV_OUT)
.PHONY: title_events_test

# the title's Infinite Fusion animation (source/title_fusion.c) over fake packs and drawing; make title_fusion_test && build/title_fusion_test
build/title_fusion_test: title_fusion_test.c ../source/title_fusion.c ../include/title_fusion.h
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined title_fusion_test.c ../source/title_fusion.c -lm -o $@
title_fusion_test: build/title_fusion_test
.PHONY: title_fusion_test

# the Egg List's model (source/egglist_model.c, source/scroll_grid.c) against upstream's own EggListUiHandler (fixtures/egg-list.native.txt.gz, made by
# egglist.producer.test.ts); make egglist_model_test && build/egglist_model_test fixtures/egg-list.native.txt.gz
EGM_OWN := egglist_model_test.c ../source/egglist_model.c ../source/scroll_grid.c
build/egglist_model_test: $(EGM_OWN) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined $(EGM_OWN) build/ptx_core.a -lm -o $@
egglist_model_test: build/egglist_model_test
.PHONY: egglist_model_test
# the same test built over another copy of the model files (egglist_model_plant.sh): make EGM_MODEL=<egglist_model.c> EGM_GRID=<scroll_grid.c> EGM_OUT=<exe> <exe>
EGM_MODEL ?= ../source/egglist_model.c
EGM_GRID ?= ../source/scroll_grid.c
EGM_OUT ?= build/egglist_model_test
ifneq ($(EGM_OUT),build/egglist_model_test)
$(EGM_OUT): egglist_model_test.c $(EGM_MODEL) $(EGM_GRID) build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined egglist_model_test.c $(EGM_MODEL) $(EGM_GRID) build/ptx_core.a -lm -o $@
endif

# the Egg Summary's model (source/egsummary_model.c, source/scroll_grid.c) against upstream's own EggSummaryUiHandler (fixtures/egg-summary.native.txt.gz,
# made by egg-summary.producer.test.ts); make egsummary_model_test && build/egsummary_model_test fixtures/egg-summary.native.txt.gz
ESM_OWN := egsummary_model_test.c ../source/egsummary_model.c ../source/scroll_grid.c
build/egsummary_model_test: $(ESM_OWN) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined $(ESM_OWN) build/ptx_core.a -lm -o $@
egsummary_model_test: build/egsummary_model_test
.PHONY: egsummary_model_test
# the same test built over another copy of the model files (egsummary_model_plant.sh): make ESM_MODEL=<egsummary_model.c> ESM_GRID=<scroll_grid.c> ESM_EXE=<exe> <exe>
ESM_MODEL ?= ../source/egsummary_model.c
ESM_GRID ?= ../source/scroll_grid.c
ESM_EXE ?= build/egsummary_model_test
ifneq ($(ESM_EXE),build/egsummary_model_test)
$(ESM_EXE): egsummary_model_test.c $(ESM_MODEL) $(ESM_GRID) build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined egsummary_model_test.c $(ESM_MODEL) $(ESM_GRID) build/ptx_core.a -lm -o $@
endif

# the data behind the Egg Summary (source/egsummary_feed.c: egg tier, abilities, egg moves, form text) against upstream's, over the model's fixture;
# make egsummary_feed_test && build/egsummary_feed_test fixtures/egg-summary.native.txt.gz
ESF_OWN := egsummary_feed_test.c ../source/egsummary_feed.c ../source/egsummary_model.c ../source/scroll_grid.c ../gen/gm_enum_names.c
build/egsummary_feed_test: $(ESF_OWN) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined $(ESF_OWN) build/ptx_core.a -lm -o $@
egsummary_feed_test: build/egsummary_feed_test
.PHONY: egsummary_feed_test

# the same test built over another copy of the feed (egsummary_feed_plant.sh): make ESF_FEED=<egsummary_feed.c> ESF_EXE=<exe> <exe>
ESF_FEED ?= ../source/egsummary_feed.c
ESF_EXE ?= build/egsummary_feed_test
ifneq ($(ESF_EXE),build/egsummary_feed_test)
$(ESF_EXE): egsummary_feed_test.c $(ESF_FEED) build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined egsummary_feed_test.c $(ESF_FEED) ../source/egsummary_model.c ../source/scroll_grid.c ../gen/gm_enum_names.c build/ptx_core.a -lm -o $@
endif

# the Egg Summary screen (source/egsummary_screen.c) over the real model and data feed and a fake drawing layer; make egsummary_screen_test && build/egsummary_screen_test
ESS_DEPS := ../source/egsummary_model.c ../source/egsummary_feed.c ../source/scroll_grid.c ../gen/gm_enum_names.c
build/egsummary_screen_test: egsummary_screen_test.c ../source/egsummary_screen.c $(ESS_DEPS) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined egsummary_screen_test.c ../source/egsummary_screen.c $(ESS_DEPS) build/ptx_core.a -lm -o $@
egsummary_screen_test: build/egsummary_screen_test
.PHONY: egsummary_screen_test

# the same test built over another copy of the screen (egsummary_screen_plant.sh): make ESS_SCREEN=<egsummary_screen.c> ESS_OUT=<exe> <exe>
ESS_SCREEN ?= ../source/egsummary_screen.c
ESS_OUT ?= build/egsummary_screen_test
ifneq ($(ESS_OUT),build/egsummary_screen_test)
$(ESS_OUT): egsummary_screen_test.c $(ESS_SCREEN) $(ESS_DEPS) build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined egsummary_screen_test.c $(ESS_SCREEN) $(ESS_DEPS) build/ptx_core.a -lm -o $@
endif

# the Egg List screen (source/egglist_screen.c) over the real model and a fake drawing layer; make egglist_screen_test && build/egglist_screen_test
ELS_OWN := egglist_screen_test.c ../source/egglist_screen.c ../source/egglist_model.c ../source/scroll_grid.c
build/egglist_screen_test: $(ELS_OWN) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined $(ELS_OWN) build/ptx_core.a -lm -o $@
egglist_screen_test: build/egglist_screen_test
.PHONY: egglist_screen_test
# the same test built over another copy of the screen (egglist_screen_plant.sh): make ELS_SCREEN=<screen.c> ELS_OUT=<exe> <exe>
ELS_SCREEN ?= ../source/egglist_screen.c
ELS_OUT ?= build/egglist_screen_test
ifneq ($(ELS_OUT),build/egglist_screen_test)
$(ELS_OUT): egglist_screen_test.c $(ELS_SCREEN) ../source/egglist_model.c ../source/scroll_grid.c build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined egglist_screen_test.c $(ELS_SCREEN) ../source/egglist_model.c ../source/scroll_grid.c build/ptx_core.a -lm -o $@
endif

# the Pokedex list's model (source/pokedex_model.c) against upstream's own PokedexUiHandler (fixtures/pokedex-list.native.txt.gz, made by
# pokedex-list.producer.test.ts); make pokedex_model_test && build/pokedex_model_test fixtures/pokedex-list.native.txt.gz
PXM_OWN := pokedex_model_test.c ../source/pokedex_model.c
build/pokedex_model_test: $(PXM_OWN) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined $(PXM_OWN) build/ptx_core.a -lm -o $@
pokedex_model_test: build/pokedex_model_test
.PHONY: pokedex_model_test
# the same test built over another copy of the model (pokedex_model_plant.sh): make PXM_MODEL=<model.c> PXM_OUT=<exe> <exe>
PXM_MODEL ?= ../source/pokedex_model.c
PXM_OUT ?= build/pokedex_model_test
ifneq ($(PXM_OUT),build/pokedex_model_test)
$(PXM_OUT): pokedex_model_test.c $(PXM_MODEL) build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined pokedex_model_test.c $(PXM_MODEL) build/ptx_core.a -lm -o $@
endif

# the species page's Fusions screen (source/pokedex_fusions.c) over the real species list and pack reader; make pokedex_fusions_test && build/pokedex_fusions_test fixtures/ifpak.txt
PXF_OWN := pokedex_fusions_test.c ../source/pokedex_fusions.c ../source/pokedex_model.c ../menus/ifpak.c
build/pokedex_fusions_test: $(PXF_OWN) ../include/pokedex_fusions.h build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined $(PXF_OWN) build/ptx_core.a -lm -o $@
pokedex_fusions_test: build/pokedex_fusions_test
.PHONY: pokedex_fusions_test

# the Pokedex list screen (source/pokedex_screen.c) over the real model and a fake drawing layer; make pokedex_screen_test && build/pokedex_screen_test
PXS_OWN := pokedex_screen_test.c ../source/pokedex_screen.c ../source/scroll_bar.c ../source/pokedex_filter_menu.c ../source/pokedex_model.c
build/pokedex_screen_test: $(PXS_OWN) build/ptx_core.a
	@mkdir -p build
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined $(PXS_OWN) build/ptx_core.a -lm -o $@
pokedex_screen_test: build/pokedex_screen_test
.PHONY: pokedex_screen_test
# the same test built over another copy of the screen or of the filter menu (pokedex_screen_plant.sh, pokedex_filter_menu_plant.sh):
# make PXS_SCREEN=<screen.c> PXS_MENU=<menu.c> PXS_OUT=<exe> <exe>
PXS_SCREEN ?= ../source/pokedex_screen.c
PXS_MENU ?= ../source/pokedex_filter_menu.c
PXS_OUT ?= build/pokedex_screen_test
ifneq ($(PXS_OUT),build/pokedex_screen_test)
$(PXS_OUT): pokedex_screen_test.c $(PXS_SCREEN) $(PXS_MENU) ../source/scroll_bar.c ../source/pokedex_model.c build/ptx_core.a
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined pokedex_screen_test.c $(PXS_SCREEN) $(PXS_MENU) ../source/scroll_bar.c ../source/pokedex_model.c build/ptx_core.a -lm -o $@
endif

# the "Music: <track>" bar (source/bgm_bar.c, upstream's BgmBar) over a fake locale, music player and drawing layer, and upstream's own string functions' output
# (fixtures/bgm-bar-reference.txt, from tools/bgm-bar-reference.mjs); make bgm_bar_test && build/bgm_bar_test
BGMBAR_SRC ?= ../source/bgm_bar.c
BGMBAR_OUT ?= build/bgm_bar_test
$(BGMBAR_OUT): bgm_bar_test.c $(BGMBAR_SRC)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined bgm_bar_test.c $(BGMBAR_SRC) -lm -o $@
bgm_bar_test: build/bgm_bar_test
.PHONY: bgm_bar_test

# the candy bar (source/candy_bar.c, upstream's CandyBar) over fakes of the sound, the starters' tints and the drawing layer; make candy_bar_test && build/candy_bar_test
CANDYBAR_SRC ?= ../source/candy_bar.c
CANDYBAR_OUT ?= build/candy_bar_test
$(CANDYBAR_OUT): candy_bar_test.c $(CANDYBAR_SRC)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined candy_bar_test.c $(CANDYBAR_SRC) -lm -o $@
candy_bar_test: build/candy_bar_test
.PHONY: candy_bar_test

# the starters' candy tints (source/starter_colors.c, upstream's getStarterColors over starter-colors.json); make starter_colors_test && build/starter_colors_test
# (given the file and a list made from it, as the comment in the test says, it checks every starter too)
STARTERCOLORS_SRC ?= ../source/starter_colors.c
STARTERCOLORS_OUT ?= build/starter_colors_test
$(STARTERCOLORS_OUT): starter_colors_test.c $(STARTERCOLORS_SRC)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined starter_colors_test.c $(STARTERCOLORS_SRC) -o $@
starter_colors_test: build/starter_colors_test
.PHONY: starter_colors_test

# Phaser's Bounce.Out in source/tween.c against Phaser's own (fixtures/bounce-reference.txt, from tools/bounce-reference.mjs); make tween_test && build/tween_test
TWEEN_SRC ?= ../source/tween.c
TWEEN_OUT ?= build/tween_test
$(TWEEN_OUT): tween_test.c $(TWEEN_SRC)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined tween_test.c $(TWEEN_SRC) -lm -o $@
tween_test: build/tween_test
.PHONY: tween_test

# the time-of-day widget (source/tod_widget.c, upstream's TimeOfDayWidget) over a fake clock and drawing layer, and the real tween.c; make tod_widget_test && build/tod_widget_test
TODWIDGET_SRC ?= ../source/tod_widget.c
TODWIDGET_OUT ?= build/tod_widget_test
$(TODWIDGET_OUT): tod_widget_test.c $(TODWIDGET_SRC) ../source/tween.c
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined tod_widget_test.c $(TODWIDGET_SRC) ../source/tween.c -lm -o $@
tod_widget_test: build/tod_widget_test
.PHONY: tod_widget_test

# the candy row's data of a Pokemon the Summary shows (source/summary_starter.c) over game-core's real species and starter data and the real starter_colors.c; make summary_starter_test && build/summary_starter_test
SUMSTARTER_SRC ?= ../source/summary_starter.c
SUMSTARTER_OUT ?= build/summary_starter_test
$(SUMSTARTER_OUT): summary_starter_test.c $(SUMSTARTER_SRC) ../source/starter_colors.c $(CORE_SRCS)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined summary_starter_test.c $(SUMSTARTER_SRC) ../source/starter_colors.c $(CORE_SRCS) -lm -o $@
summary_starter_test: build/summary_starter_test
.PHONY: summary_starter_test

# text_style and mui_style are ints in every file: with the console's -fshort-enums an enum is 1 byte, and a struct holding one (optlist) was two
# sizes in the files that included mui.h first. Built here with that flag and both include orders (the host's enums are int-sized and hid it).
build/text_style_abi_test: text_style_abi_test.c text_style_abi_a.c text_style_abi_b.c
	@mkdir -p build
	$(CC) $(CFLAGS) -fshort-enums -D__3DS__ -I../include -I../menus -I../../assets-pipeline/app-src/include -I../../football-core/tests/stubs $^ -o $@
text_style_abi_test: build/text_style_abi_test
.PHONY: text_style_abi_test

# the image cache (img_get in source/ui_widgets.c): a failed load is asked for again after a drop or enough lookups, a full table gives up an entry with no image
IR_SRCS := img_retry_test.c ../source/ui_widgets.c
build/img_retry_test: $(IR_SRCS)
	@mkdir -p build
	$(CC) $(PM_CPPFLAGS) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined $(IR_SRCS) -lm -o $@
img_retry_test: build/img_retry_test
.PHONY: img_retry_test

# the species page's main view (source/pokedexpage_model.c) against upstream's own PokedexPageUiHandler (fixtures/pokedex-page.native.txt.gz, made by
# pokedex-page.producer.test.ts); make pokedexpage_model_test && build/pokedexpage_model_test [fixture]
PPM_MODEL ?= ../source/pokedexpage_model.c
PPM_EXE ?= build/pokedexpage_model_test
$(PPM_EXE): pokedexpage_model_test.c $(PPM_MODEL) ../include/pokedexpage_model.h build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined pokedexpage_model_test.c $(PPM_MODEL) ../gen/gm_pokedex_forms.c ../gen/gm_enum_names.c build/ptx_core.a -lm -o $@
pokedexpage_model_test: build/pokedexpage_model_test
.PHONY: pokedexpage_model_test

# the Pokedex species page screen (source/pokedexpage_screen.c) over the real model and a fake drawing layer; make pokedexpage_screen_test && build/pokedexpage_screen_test
PPS_SCREEN ?= ../source/pokedexpage_screen.c
PPS_OUT ?= build/pokedexpage_screen_test
PPS_DEPS := ../source/pokedexpage_model.c ../source/pokedexpage_text.c ../source/egsummary_feed.c ../gen/gm_pokedex_forms.c ../gen/gm_enum_names.c
$(PPS_OUT): pokedexpage_screen_test.c $(PPS_SCREEN) $(PPS_DEPS) ../include/pokedexpage_model.h ../include/pokedexpage_screen.h build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined pokedexpage_screen_test.c $(PPS_SCREEN) $(PPS_DEPS) build/ptx_core.a -lm -o $@
pokedexpage_screen_test: build/pokedexpage_screen_test
.PHONY: pokedexpage_screen_test

# the species page's base stats, abilities and natures against upstream's real handler (pokedex-panels.producer.test.ts);
# make pokedexpage_panels_test && build/pokedexpage_panels_test [fixture]
PPP_MODEL ?= ../source/pokedexpage_model.c
PPP_EXE ?= build/pokedexpage_panels_test
$(PPP_EXE): pokedexpage_panels_test.c $(PPP_MODEL) ../include/pokedexpage_model.h build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined pokedexpage_panels_test.c $(PPP_MODEL) ../gen/gm_pokedex_forms.c ../gen/gm_enum_names.c build/ptx_core.a -lm -o $@
pokedexpage_panels_test: build/pokedexpage_panels_test
.PHONY: pokedexpage_panels_test

# its level moves and egg moves (pokedex-moves.producer.test.ts); make pokedexpage_moves_test && build/pokedexpage_moves_test [fixture]
PPV_MODEL ?= ../source/pokedexpage_model.c
PPV_EXE ?= build/pokedexpage_moves_test
$(PPV_EXE): pokedexpage_moves_test.c $(PPV_MODEL) ../include/pokedexpage_model.h build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined pokedexpage_moves_test.c $(PPV_MODEL) ../gen/gm_pokedex_forms.c ../gen/gm_enum_names.c build/ptx_core.a -lm -o $@
pokedexpage_moves_test: build/pokedexpage_moves_test
.PHONY: pokedexpage_moves_test

# its biomes and evolutions (pokedex-biomes.producer.test.ts); make pokedexpage_biomes_test && build/pokedexpage_biomes_test [fixture]
PPB_MODEL ?= ../source/pokedexpage_model.c
PPB_TEXT ?= ../source/pokedexpage_text.c
PPB_EXE ?= build/pokedexpage_biomes_test
$(PPB_EXE): pokedexpage_biomes_test.c $(PPB_MODEL) $(PPB_TEXT) ../include/pokedexpage_model.h ../include/pokedexpage_text.h ../gen/gm_pokedex_forms.c build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined pokedexpage_biomes_test.c $(PPB_MODEL) $(PPB_TEXT) ../source/egsummary_feed.c ../gen/gm_pokedex_forms.c ../gen/gm_enum_names.c build/ptx_core.a -lm -o $@
pokedexpage_biomes_test: build/pokedexpage_biomes_test
.PHONY: pokedexpage_biomes_test
PPR_MODEL ?= ../source/pokedexpage_model.c
PPR_TEXT ?= ../source/pokedexpage_text.c
PPR_EXE ?= build/pokedexpage_ribbons_test
$(PPR_EXE): pokedexpage_ribbons_test.c $(PPR_MODEL) $(PPR_TEXT) ../include/pokedexpage_model.h ../include/pokedexpage_text.h ../gen/gm_pokedex_forms.c build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined pokedexpage_ribbons_test.c $(PPR_MODEL) $(PPR_TEXT) ../source/egsummary_feed.c ../gen/gm_pokedex_forms.c ../gen/gm_enum_names.c build/ptx_core.a -lm -o $@
pokedexpage_ribbons_test: build/pokedexpage_ribbons_test
.PHONY: pokedexpage_ribbons_test
PPC_MODEL ?= ../source/pokedexpage_model.c
PPC_TEXT ?= ../source/pokedexpage_text.c
PPC_EXE ?= build/pokedexpage_candy_test
$(PPC_EXE): pokedexpage_candy_test.c $(PPC_MODEL) $(PPC_TEXT) ../include/pokedexpage_model.h ../include/pokedexpage_text.h ../gen/gm_pokedex_forms.c build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined pokedexpage_candy_test.c $(PPC_MODEL) $(PPC_TEXT) ../source/egsummary_feed.c ../gen/gm_pokedex_forms.c ../gen/gm_enum_names.c build/ptx_core.a -lm -o $@
pokedexpage_candy_test: build/pokedexpage_candy_test
.PHONY: pokedexpage_candy_test
# the species page's moves between pages and view toggles (pdp_nav_*, the IV chart, the back sprite, the cries) against upstream's own PokedexPageUiHandler
# (fixtures/pokedex-nav.native.txt.gz, made by pokedex-nav.producer.test.ts); the cry keys are menu_cry_key's; make pokedexpage_nav_test && build/pokedexpage_nav_test [fixture]
PPN_MODEL ?= ../source/pokedexpage_model.c
PPN_EXE ?= build/pokedexpage_nav_test
$(PPN_EXE): pokedexpage_nav_test.c $(PPN_MODEL) ../include/pokedexpage_model.h ../menus/menus_data.c ../gen/gm_pokedex_forms.c build/ptx_core.a
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) $(CFLAGS) -I../include -fsanitize=address,undefined -fno-sanitize-recover=undefined pokedexpage_nav_test.c $(PPN_MODEL) ../menus/menus_data.c ../gen/gm_pokedex_forms.c ../gen/gm_enum_names.c build/ptx_core.a -lm -o $@
pokedexpage_nav_test: build/pokedexpage_nav_test
.PHONY: pokedexpage_nav_test

# Settings > Sprite Set: which sheet and colour map menus/sprite.c loads, over a fake pack (needs libjansson; SPS_SRC / SPS_OUT for the plants)
SPS_SRC ?= ../menus/sprite.c
SPS_OUT ?= build/sprite_set_test
$(SPS_OUT): sprite_set_test.c $(SPS_SRC)
	@mkdir -p $(dir $@)
	$(CC) $(RUN_CPPFLAGS) -I../../assets-pipeline/app-src/include $(CFLAGS) -DSPRITE_FILE='"$(SPS_SRC)"' -ffunction-sections -fdata-sections sprite_set_test.c -Wl,--gc-sections -ljansson -o $@
sprite_set_test: build/sprite_set_test
.PHONY: sprite_set_test
