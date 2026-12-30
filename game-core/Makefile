# Host build of game-core + its PC text driver. It links run-core's, ai-core's and battle-core's
# libraries and never changes them; the 3DS build compiles the same sources.
CC ?= gcc
CFLAGS ?= -O2 -g -std=c99 -Wall -Wextra -Wno-unused-parameter -ffp-contract=off
BATTLE_CORE ?= ../battle-core
RUN_CORE ?= ../run-core
AI_CORE ?= ../ai-core
REWARD_CORE ?= ../reward-core
CPPFLAGS += -Iinclude -I$(RUN_CORE)/include -I$(AI_CORE)/include -I$(REWARD_CORE)/include -I$(REWARD_CORE)/gen/out -I$(BATTLE_CORE)/include -I$(BATTLE_CORE)/gen/out
BUILD ?= build
RUN_LIB := $(BUILD)/run-core/librun.a
CORE_LIB := $(BUILD)/run-core/battle-core/libprcore.a
AI_LIB := $(BUILD)/ai-core/libai.a
REWARD_LIB := $(BUILD)/reward-core/libreward.a
SRCS := src/gc_chest.c src/gc_strong.c src/gc_teleport.c src/gc_fiery.c src/gc_breed.c src/gc_breeder.c src/gc_superfan.c src/gc_dance.c src/gc_trash.c src/gc_fusion.c src/gc_fusion_mode.c src/gc_form_items.c src/gc_football.c src/gc_egg_hatch.c src/gc_custom.c src/gc_events.c src/gc_gacha.c src/gc_achv.c gen/out/gc_egg_pool.c src/gc_classic.c src/gc_challenge.c src/gc_multi.c src/gc_wide.c src/gc_orb_add.c src/gc_soothe.c src/gc_lure.c src/gc_temp.c src/gc_moveset.c src/gc_fungames.c src/gc_movegen.c gen/out/gc_movegen_data.c src/gc_gts.c src/gc_delibirdy.c src/gc_pillar.c src/gc_darby.c src/gc_jobin.c src/gc_tonio.c src/gc_darkdeal.c src/gc_daily.c src/gc_fof.c src/gc_snorlax.c src/gc_training.c src/gc_berries.c src/gc_avarice.c src/gc_safari.c src/gc_winstrate.c src/gc_trtest.c src/gc_clown.c src/gc_weird.c gen/out/gc_traders.c src/gc_up_achv.c gen/out/gc_achvs.c src/gc_voucher_query.c gen/out/gc_vouchers.c src/gc_run.c src/gc_phases.c src/gc_mon.c src/gc_items.c src/gc_encounter.c src/gc_battle.c src/gc_save.c src/gc_stubs.c src/gc_system.c src/gc_gamestats.c src/gc_mystery.c src/gc_reward.c src/gc_reward_lifecycle.c src/gc_learnset.c src/gc_catch.c gen/out/gc_evolutions.c gen/out/gc_biome_fields.c gen/out/gc_starters.c gen/out/gc_trainers.c gen/out/gc_dex.c gen/out/gc_learnsets.c
OBJS := $(SRCS:%.c=$(BUILD)/%.o)

all: $(BUILD)/transform_host_test
test: transform-host-test
transform-host-test: $(BUILD)/transform_host_test
	$(BUILD)/transform_host_test
$(BUILD)/transform_host_test: tests/transform_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: transform-host-test

test: temp-host-test temp-raw-guards
temp-raw-guards: $(BUILD)/temp_diff_test
	$(BUILD)/temp_diff_test --selftest
temp-host-test: $(BUILD)/temp_caller_test
	$(BUILD)/temp_caller_test --selftest

test: wide-acquire-host wide-raw-guards
wide-acquire-host: $(BUILD)/wide_acquire_host_test
	$(BUILD)/wide_acquire_host_test
wide-raw-guards: $(BUILD)/wide_raw_test
	$(BUILD)/wide_raw_test --selftest
all: $(BUILD)/wide_acquire_host_test
$(BUILD)/wide_acquire_host_test: tests/wide_acquire_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/wide_raw_test
$(BUILD)/wide_raw_test: tests/wide_raw_test.c tests/wide-raw-bridge.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/wide_raw_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

all: $(BUILD)/wide_acquire_diff_test
$(BUILD)/wide_acquire_diff_test: tests/wide_acquire_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/temp_caller_test
$(BUILD)/temp_caller_test: tests/temp_caller_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/temp_diff_test
$(BUILD)/temp_diff_test: tests/temp_diff_test.c tests/temp-replay-bridge.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/temp_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

all: $(BUILD)/multi_diff_test $(BUILD)/multi_host_test
$(BUILD)/multi_diff_test: tests/multi_diff_test.c $(BATTLE_CORE)/tests/multi-lens-replay.inc $(BATTLE_CORE)/tests/multilens-guards.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/multi_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=pr_apply_multi_hit_count_modifiers -Wl,--wrap=pr_apply_multi_hit_damage_modifiers -lm -o $@
$(BUILD)/multi_host_test: tests/multi_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -Wl,--wrap=pr_apply_multi_hit_count_modifiers -lm -o $@
test: rival-dialogue-host-test
rival-dialogue-host-test: $(BUILD)/rival_dialogue_host_test
	$(BUILD)/rival_dialogue_host_test
$(BUILD)/rival_dialogue_host_test: tests/rival_dialogue_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: rival-dialogue-host-test

test: multi-host-test
multi-host-test: $(BUILD)/multi_host_test
	$(BUILD)/multi_host_test

all: $(BUILD)/golden_diff_test $(BUILD)/golden_host_test
$(BUILD)/golden_diff_test: tests/golden_diff_test.c $(BATTLE_CORE)/tests/golden-punch-replay.inc $(BATTLE_CORE)/tests/golden-guards.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/golden_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
$(BUILD)/golden_host_test: tests/golden_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: golden-host-test
golden-host-test: $(BUILD)/golden_host_test
	$(BUILD)/golden_host_test

all: $(BUILD)/lens_diff_test $(BUILD)/lens_host_test
$(BUILD)/lens_diff_test: tests/lens_diff_test.c $(BATTLE_CORE)/tests/wide-lens-replay.inc $(BATTLE_CORE)/tests/widelens-guards.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/lens_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
$(BUILD)/lens_host_test: tests/lens_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: lens-host-test
lens-host-test: $(BUILD)/lens_host_test
	$(BUILD)/lens_host_test

all: $(BUILD)/seed_diff_test $(BUILD)/seed_host_test
$(BUILD)/seed_diff_test: tests/seed_diff_test.c $(BATTLE_CORE)/tests/turntest.c $(BATTLE_CORE)/tests/reviverseed-guards.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/seed_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
$(BUILD)/seed_host_test: tests/seed_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: seed-host-test
seed-host-test: $(BUILD)/seed_host_test
	$(BUILD)/seed_host_test

all: $(BUILD)/money_diff_test $(BUILD)/money_host_test
$(BUILD)/money_diff_test: tests/money_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/money_host_test: tests/money_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/payday_diff_test
$(BUILD)/payday_diff_test: tests/payday_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/biome_fields_diff_test
$(BUILD)/biome_fields_diff_test: tests/biome_fields_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/starters_host_test
$(BUILD)/starters_host_test: tests/starters_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: starters-host-test
starters-host-test: $(BUILD)/starters_host_test
	$(BUILD)/starters_host_test
.PHONY: starters-host-test
all: $(BUILD)/starters_diff_test
$(BUILD)/starters_diff_test: tests/starters_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/challenge_starters_diff_test
$(BUILD)/challenge_starters_diff_test: tests/challenge_starters_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/moveset_randomizer_diff_test
$(BUILD)/moveset_randomizer_diff_test: tests/moveset_randomizer_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/ability_randomizer_diff_test
$(BUILD)/ability_randomizer_diff_test: tests/ability_randomizer_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/flee_diff_test
$(BUILD)/flee_diff_test: tests/flee_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_actions_diff_test
$(BUILD)/mystery_actions_diff_test: tests/mystery_actions_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_trip_diff_test
$(BUILD)/mystery_trip_diff_test: tests/mystery_trip_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_lost_diff_test
$(BUILD)/mystery_lost_diff_test: tests/mystery_lost_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_timer_diff_test
$(BUILD)/mystery_timer_diff_test: tests/mystery_timer_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_offer_diff_test
$(BUILD)/mystery_offer_diff_test: tests/mystery_offer_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_darkdeal_diff_test
$(BUILD)/mystery_darkdeal_diff_test: tests/mystery_darkdeal_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_fof_diff_test
$(BUILD)/mystery_fof_diff_test: tests/mystery_fof_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_avarice_diff_test
$(BUILD)/mystery_avarice_diff_test: tests/mystery_avarice_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_trtest_diff_test
$(BUILD)/mystery_trtest_diff_test: tests/mystery_trtest_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_clown_diff_test
$(BUILD)/mystery_clown_diff_test: tests/mystery_clown_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_weird_diff_test
$(BUILD)/mystery_weird_diff_test: tests/mystery_weird_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
# the mystery encounters' selection rules against the pinned upstream (tests/mystery-rules.producer.test.ts at 8555c08), replayed without upstream; regenerate with tools/rulesdiff.sh
all: $(BUILD)/mystery_rules_diff_test
$(BUILD)/mystery_rules_diff_test: tests/mystery_rules_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: mystery-rules-replay
mystery-rules-replay: $(BUILD)/mystery_rules_diff_test tests/fixtures/mystery-rules.native.txt
	$(BUILD)/mystery_rules_diff_test tests/fixtures/mystery-rules.native.txt
.PHONY: mystery-rules-replay
# Weird Dream against the pinned upstream (tests/mystery-weird.producer.test.ts at 8555c08, seed 777), replayed without upstream; regenerate with tools/weirddiff.sh
test: mystery-weird-replay
mystery-weird-replay: $(BUILD)/mystery_weird_diff_test tests/fixtures/mystery-weird.native.txt.gz
	gzip -dc tests/fixtures/mystery-weird.native.txt.gz > $(BUILD)/mystery-weird.replay.txt
	$(BUILD)/mystery_weird_diff_test $(BUILD)/mystery-weird.replay.txt
.PHONY: mystery-weird-replay
# Ability Randomizer against the pin with the overlays (tests/ability-randomizer.producer.test.ts, seed 777, 100 runs), replayed without upstream; regenerate with tools/abrdiff.sh
test: ability-randomizer-replay
ability-randomizer-replay: $(BUILD)/ability_randomizer_diff_test tests/fixtures/ability-randomizer.native.txt.gz
	gzip -dc tests/fixtures/ability-randomizer.native.txt.gz > $(BUILD)/ability-randomizer.replay.txt
	$(BUILD)/ability_randomizer_diff_test $(BUILD)/ability-randomizer.replay.txt
.PHONY: ability-randomizer-replay
all: $(BUILD)/mystery_winstrate_diff_test
$(BUILD)/mystery_winstrate_diff_test: tests/mystery_winstrate_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_safari_diff_test
$(BUILD)/mystery_safari_diff_test: tests/mystery_safari_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_strong_diff_test
$(BUILD)/mystery_strong_diff_test: tests/mystery_strong_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_chest_diff_test
$(BUILD)/mystery_chest_diff_test: tests/mystery_chest_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_snorlax_diff_test
$(BUILD)/mystery_snorlax_diff_test: tests/mystery_snorlax_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_training_diff_test
$(BUILD)/mystery_training_diff_test: tests/mystery_training_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_delibirdy_test
$(BUILD)/mystery_delibirdy_test: tests/mystery_delibirdy_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: delibirdy-host-test
delibirdy-host-test: $(BUILD)/mystery_delibirdy_test
	$(BUILD)/mystery_delibirdy_test
.PHONY: delibirdy-host-test
all: $(BUILD)/gym_e4_diff_test $(BUILD)/gym_e4_test
$(BUILD)/gym_e4_diff_test: tests/gym_e4_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/gym_e4_test: tests/gym_e4_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: gym-e4-host-test
gym-e4-host-test: $(BUILD)/gym_e4_test
	$(BUILD)/gym_e4_test
.PHONY: gym-e4-host-test
all: $(BUILD)/tera_command_test $(BUILD)/tera_command_diff_test
$(BUILD)/tera_command_test: tests/tera_command_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/tera_command_diff_test: tests/tera_command_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/trainer_tera_test
$(BUILD)/trainer_tera_test: tests/trainer_tera_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: trainer-tera-host-test
trainer-tera-host-test: $(BUILD)/trainer_tera_test
	$(BUILD)/trainer_tera_test
.PHONY: trainer-tera-host-test
all: $(BUILD)/trainer_tera_diff_test
$(BUILD)/trainer_tera_diff_test: tests/trainer_tera_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: tera-command-host-test
tera-command-host-test: $(BUILD)/tera_command_test
	$(BUILD)/tera_command_test
.PHONY: tera-command-host-test
all: $(BUILD)/mystery_delibirdy_diff_test
$(BUILD)/mystery_delibirdy_diff_test: tests/mystery_delibirdy_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_berries_diff_test
$(BUILD)/mystery_berries_diff_test: tests/mystery_berries_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/achv_test
$(BUILD)/achv_test: tests/achv_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: achv-host-test
achv-host-test: $(BUILD)/achv_test
	$(BUILD)/achv_test
.PHONY: achv-host-test
all: $(BUILD)/up_achv_test
$(BUILD)/up_achv_test: tests/up_achv_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: up-achv-host-test
up-achv-host-test: $(BUILD)/up_achv_test
	$(BUILD)/up_achv_test
.PHONY: up-achv-host-test
all: $(BUILD)/vouchers_test
$(BUILD)/vouchers_test: tests/vouchers_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: vouchers-host-test
vouchers-host-test: $(BUILD)/vouchers_test
	$(BUILD)/vouchers_test
.PHONY: vouchers-host-test
all: $(BUILD)/up_achv_events_test
$(BUILD)/up_achv_events_test: tests/up_achv_events_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: up-achv-events-test
up-achv-events-test: $(BUILD)/up_achv_events_test
	$(BUILD)/up_achv_events_test
.PHONY: up-achv-events-test
all: $(BUILD)/evo_weight_host_test
$(BUILD)/evo_weight_host_test: tests/evo_weight_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: evo-weight-host-test
evo-weight-host-test: $(BUILD)/evo_weight_host_test
	$(BUILD)/evo_weight_host_test
.PHONY: evo-weight-host-test
all: $(BUILD)/up_achv_diff_test
$(BUILD)/up_achv_diff_test: tests/up_achv_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_gts_test
$(BUILD)/mystery_gts_test: tests/mystery_gts_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: gts-host-test
gts-host-test: $(BUILD)/mystery_gts_test
	$(BUILD)/mystery_gts_test
.PHONY: gts-host-test
all: $(BUILD)/mystery_reach_test
$(BUILD)/mystery_reach_test: tests/mystery_reach_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: reach-host-test
reach-host-test: $(BUILD)/mystery_reach_test
	$(BUILD)/mystery_reach_test
.PHONY: reach-host-test
all: $(BUILD)/mystery_pillar_test
$(BUILD)/mystery_pillar_test: tests/mystery_pillar_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: pillar-host-test
pillar-host-test: $(BUILD)/mystery_pillar_test
	$(BUILD)/mystery_pillar_test
.PHONY: pillar-host-test
all: $(BUILD)/mystery_darby_test
$(BUILD)/mystery_darby_test: tests/mystery_darby_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: darby-host-test
darby-host-test: $(BUILD)/mystery_darby_test
	$(BUILD)/mystery_darby_test
.PHONY: darby-host-test
all: $(BUILD)/mystery_jobin_test
$(BUILD)/mystery_jobin_test: tests/mystery_jobin_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: jobin-host-test
jobin-host-test: $(BUILD)/mystery_jobin_test
	$(BUILD)/mystery_jobin_test
.PHONY: jobin-host-test
all: $(BUILD)/mystery_tonio_test
$(BUILD)/mystery_tonio_test: tests/mystery_tonio_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: tonio-host-test
tonio-host-test: $(BUILD)/mystery_tonio_test
	$(BUILD)/mystery_tonio_test
.PHONY: tonio-host-test
all: $(BUILD)/mystery_challengers_test
$(BUILD)/mystery_challengers_test: tests/mystery_challengers_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: challengers-host-test
challengers-host-test: $(BUILD)/mystery_challengers_test
	$(BUILD)/mystery_challengers_test
.PHONY: challengers-host-test
all: $(BUILD)/fusion_diff_test $(BUILD)/fusion_host_test
$(BUILD)/fusion_diff_test: tests/fusion_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/fusion_host_test: tests/fusion_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: fusion-host-test
fusion-host-test: $(BUILD)/fusion_host_test
	$(BUILD)/fusion_host_test
.PHONY: fusion-host-test
all: $(BUILD)/fusion_sparkle_host_test
$(BUILD)/fusion_sparkle_host_test: tests/fusion_sparkle_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: fusion-sparkle-host-test
fusion-sparkle-host-test: $(BUILD)/fusion_sparkle_host_test
	$(BUILD)/fusion_sparkle_host_test
.PHONY: fusion-sparkle-host-test
all: $(BUILD)/fusion_mode_host_test
$(BUILD)/fusion_mode_host_test: tests/fusion_mode_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: fusion-mode-host-test
fusion-mode-host-test: $(BUILD)/fusion_mode_host_test
	$(BUILD)/fusion_mode_host_test
.PHONY: fusion-mode-host-test
all: $(BUILD)/fusion_after_host_test
$(BUILD)/fusion_after_host_test: tests/fusion_after_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: fusion-after-host-test
fusion-after-host-test: $(BUILD)/fusion_after_host_test
	$(BUILD)/fusion_after_host_test
.PHONY: fusion-after-host-test
# the 600 cases upstream's PlayerPokemon.fuse() produced (tests/fusion.producer.test.ts at 8555c08, seed 777), replayed without upstream
test: fusion-replay
fusion-replay: $(BUILD)/fusion_diff_test tests/fixtures/fusion-splicers.native.txt.gz
	gzip -dc tests/fixtures/fusion-splicers.native.txt.gz | $(BUILD)/fusion_diff_test /dev/stdin
.PHONY: fusion-replay
# a form index kept by an evolution into a species with fewer forms (Burmy's cloaks -> Mothim) must survive a save and a load
all: $(BUILD)/retained_form_save_test
$(BUILD)/retained_form_save_test: tests/retained_form_save_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: retained-form-save-test
retained-form-save-test: $(BUILD)/retained_form_save_test
	$(BUILD)/retained_form_save_test
.PHONY: retained-form-save-test
# nicknames: the text check, the setter, a starter's, the save (none written when nobody has one, a damaged one dropped), the messages
all: $(BUILD)/nickname_host_test
$(BUILD)/nickname_host_test: tests/nickname_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: nickname-host-test
nickname-host-test: $(BUILD)/nickname_host_test
	$(BUILD)/nickname_host_test
.PHONY: nickname-host-test
# the party screen's Swap on Check Team between waves: the party order, the field it recalls, who may swap, the save
all: $(BUILD)/party_swap_host_test
$(BUILD)/party_swap_host_test: tests/party_swap_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: party-swap-host-test
party-swap-host-test: $(BUILD)/party_swap_host_test
	$(BUILD)/party_swap_host_test
.PHONY: party-swap-host-test
# the Summary's move page between waves: swapping two moves and Forget Move on a run's Pokemon, and the save
all: $(BUILD)/move_edit_host_test
$(BUILD)/move_edit_host_test: tests/move_edit_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: move-edit-host-test
move-edit-host-test: $(BUILD)/move_edit_host_test
	$(BUILD)/move_edit_host_test
.PHONY: move-edit-host-test
# a starter's nickname kept in the system profile: the table, the save (no section when nobody has one, a damaged one dropped), the full table
all: $(BUILD)/starter_nickname_host_test
$(BUILD)/starter_nickname_host_test: tests/starter_nickname_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: starter-nickname-host-test
starter-nickname-host-test: $(BUILD)/starter_nickname_host_test
	$(BUILD)/starter_nickname_host_test
.PHONY: starter-nickname-host-test
# Memory Mushroom / TM learning against upstream's LearnMovePhase.learnMove and SelectModifierPhase.applyModifier
# (tests/memory-learn.producer.test.ts at 8555c08, replayed without upstream; regenerate with tools/memorylearndiff.sh)
all: $(BUILD)/memory_learn_diff_test
$(BUILD)/memory_learn_diff_test: tests/memory_learn_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: memory-learn-replay
memory-learn-replay: $(BUILD)/memory_learn_diff_test tests/fixtures/memory-learn.native.txt
	$(BUILD)/memory_learn_diff_test tests/fixtures/memory-learn.native.txt
.PHONY: memory-learn-replay
all: $(BUILD)/mystery_gts_diff_test
$(BUILD)/mystery_gts_diff_test: tests/mystery_gts_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_salesman_diff_test
$(BUILD)/mystery_salesman_diff_test: tests/mystery_salesman_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_fungames_test
$(BUILD)/mystery_fungames_test: tests/mystery_fungames_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: fungames-host-test
fungames-host-test: $(BUILD)/mystery_fungames_test
	$(BUILD)/mystery_fungames_test
.PHONY: fungames-host-test
all: $(BUILD)/mystery_strong_test
$(BUILD)/mystery_strong_test: tests/mystery_strong_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: strong-host-test
strong-host-test: $(BUILD)/mystery_strong_test
	$(BUILD)/mystery_strong_test
.PHONY: strong-host-test
all: $(BUILD)/mystery_breed_diff_test
$(BUILD)/mystery_breed_diff_test: tests/mystery_breed_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_breeder_diff_test
$(BUILD)/mystery_breeder_diff_test: tests/mystery_breeder_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_superfan_diff_test
$(BUILD)/mystery_superfan_diff_test: tests/mystery_superfan_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_superfan_fight_diff_test
$(BUILD)/mystery_superfan_fight_diff_test: tests/mystery_superfan_fight_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_dance_diff_test
$(BUILD)/mystery_dance_diff_test: tests/mystery_dance_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_fiery_diff_test
$(BUILD)/mystery_fiery_diff_test: tests/mystery_fiery_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_teleport_diff_test
$(BUILD)/mystery_teleport_diff_test: tests/mystery_teleport_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_chest_diff_test
$(BUILD)/mystery_chest_diff_test: tests/mystery_chest_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_snorlax_diff_test
$(BUILD)/mystery_snorlax_diff_test: tests/mystery_snorlax_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_training_diff_test
$(BUILD)/mystery_training_diff_test: tests/mystery_training_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_delibirdy_test
$(BUILD)/mystery_delibirdy_test: tests/mystery_delibirdy_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: delibirdy-host-test
delibirdy-host-test: $(BUILD)/mystery_delibirdy_test
	$(BUILD)/mystery_delibirdy_test
.PHONY: delibirdy-host-test
all: $(BUILD)/gym_e4_diff_test $(BUILD)/gym_e4_test
$(BUILD)/gym_e4_diff_test: tests/gym_e4_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/gym_e4_test: tests/gym_e4_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: gym-e4-host-test
gym-e4-host-test: $(BUILD)/gym_e4_test
	$(BUILD)/gym_e4_test
.PHONY: gym-e4-host-test
all: $(BUILD)/tera_command_test $(BUILD)/tera_command_diff_test
$(BUILD)/tera_command_test: tests/tera_command_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/tera_command_diff_test: tests/tera_command_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/trainer_tera_test
$(BUILD)/trainer_tera_test: tests/trainer_tera_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: trainer-tera-host-test
trainer-tera-host-test: $(BUILD)/trainer_tera_test
	$(BUILD)/trainer_tera_test
.PHONY: trainer-tera-host-test
all: $(BUILD)/trainer_tera_diff_test
$(BUILD)/trainer_tera_diff_test: tests/trainer_tera_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: tera-command-host-test
tera-command-host-test: $(BUILD)/tera_command_test
	$(BUILD)/tera_command_test
.PHONY: tera-command-host-test
all: $(BUILD)/mystery_delibirdy_diff_test
$(BUILD)/mystery_delibirdy_diff_test: tests/mystery_delibirdy_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_berries_diff_test
$(BUILD)/mystery_berries_diff_test: tests/mystery_berries_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/achv_test
$(BUILD)/achv_test: tests/achv_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: achv-host-test
achv-host-test: $(BUILD)/achv_test
	$(BUILD)/achv_test
.PHONY: achv-host-test
all: $(BUILD)/mystery_gts_test
$(BUILD)/mystery_gts_test: tests/mystery_gts_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: gts-host-test
gts-host-test: $(BUILD)/mystery_gts_test
	$(BUILD)/mystery_gts_test
.PHONY: gts-host-test
all: $(BUILD)/mystery_reach_test
$(BUILD)/mystery_reach_test: tests/mystery_reach_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: reach-host-test
reach-host-test: $(BUILD)/mystery_reach_test
	$(BUILD)/mystery_reach_test
.PHONY: reach-host-test
all: $(BUILD)/mystery_pillar_test
$(BUILD)/mystery_pillar_test: tests/mystery_pillar_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: pillar-host-test
pillar-host-test: $(BUILD)/mystery_pillar_test
	$(BUILD)/mystery_pillar_test
.PHONY: pillar-host-test
all: $(BUILD)/mystery_challengers_test
$(BUILD)/mystery_challengers_test: tests/mystery_challengers_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: challengers-host-test
challengers-host-test: $(BUILD)/mystery_challengers_test
	$(BUILD)/mystery_challengers_test
.PHONY: challengers-host-test
all: $(BUILD)/fusion_diff_test $(BUILD)/fusion_host_test
$(BUILD)/fusion_diff_test: tests/fusion_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/fusion_host_test: tests/fusion_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: fusion-host-test
fusion-host-test: $(BUILD)/fusion_host_test
	$(BUILD)/fusion_host_test
.PHONY: fusion-host-test
all: $(BUILD)/fusion_after_host_test
$(BUILD)/fusion_after_host_test: tests/fusion_after_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: fusion-after-host-test
fusion-after-host-test: $(BUILD)/fusion_after_host_test
	$(BUILD)/fusion_after_host_test
.PHONY: fusion-after-host-test
# the 600 cases upstream's PlayerPokemon.fuse() produced (tests/fusion.producer.test.ts at 8555c08, seed 777), replayed without upstream
test: fusion-replay
fusion-replay: $(BUILD)/fusion_diff_test tests/fixtures/fusion-splicers.native.txt.gz
	gzip -dc tests/fixtures/fusion-splicers.native.txt.gz | $(BUILD)/fusion_diff_test /dev/stdin
.PHONY: fusion-replay
all: $(BUILD)/mystery_gts_diff_test
$(BUILD)/mystery_gts_diff_test: tests/mystery_gts_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_salesman_diff_test
$(BUILD)/mystery_salesman_diff_test: tests/mystery_salesman_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_fungames_test
$(BUILD)/mystery_fungames_test: tests/mystery_fungames_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: fungames-host-test
fungames-host-test: $(BUILD)/mystery_fungames_test
	$(BUILD)/mystery_fungames_test
.PHONY: fungames-host-test
all: $(BUILD)/mystery_teleport_test
$(BUILD)/mystery_teleport_test: tests/mystery_teleport_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: teleport-host-test
teleport-host-test: $(BUILD)/mystery_teleport_test
	$(BUILD)/mystery_teleport_test
.PHONY: teleport-host-test
all: $(BUILD)/mystery_breed_test
$(BUILD)/mystery_breed_test: tests/mystery_breed_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: breed-host-test
breed-host-test: $(BUILD)/mystery_breed_test
	$(BUILD)/mystery_breed_test
.PHONY: breed-host-test
all: $(BUILD)/mystery_breeder_test
$(BUILD)/mystery_breeder_test: tests/mystery_breeder_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: breeder-host-test
breeder-host-test: $(BUILD)/mystery_breeder_test
	$(BUILD)/mystery_breeder_test
.PHONY: breeder-host-test
all: $(BUILD)/mystery_superfan_test
$(BUILD)/mystery_superfan_test: tests/mystery_superfan_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: superfan-host-test
superfan-host-test: $(BUILD)/mystery_superfan_test
	$(BUILD)/mystery_superfan_test
.PHONY: superfan-host-test
all: $(BUILD)/mystery_dance_test
$(BUILD)/mystery_dance_test: tests/mystery_dance_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: dance-host-test
dance-host-test: $(BUILD)/mystery_dance_test
	$(BUILD)/mystery_dance_test
.PHONY: dance-host-test
all: $(BUILD)/mystery_fiery_test
$(BUILD)/mystery_fiery_test: tests/mystery_fiery_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: fiery-host-test
fiery-host-test: $(BUILD)/mystery_fiery_test
	$(BUILD)/mystery_fiery_test
.PHONY: fiery-host-test
all: $(BUILD)/mystery_chest_test
$(BUILD)/mystery_chest_test: tests/mystery_chest_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: chest-host-test
chest-host-test: $(BUILD)/mystery_chest_test
	$(BUILD)/mystery_chest_test
.PHONY: chest-host-test
all: $(BUILD)/mystery_snorlax_test
$(BUILD)/mystery_snorlax_test: tests/mystery_snorlax_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: snorlax-host-test
snorlax-host-test: $(BUILD)/mystery_snorlax_test
	$(BUILD)/mystery_snorlax_test
.PHONY: snorlax-host-test
all: $(BUILD)/mystery_training_test
$(BUILD)/mystery_training_test: tests/mystery_training_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: training-host-test
training-host-test: $(BUILD)/mystery_training_test
	$(BUILD)/mystery_training_test
.PHONY: training-host-test
all: $(BUILD)/mystery_berries_test
$(BUILD)/mystery_berries_test: tests/mystery_berries_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: berries-host-test
berries-host-test: $(BUILD)/mystery_berries_test
	$(BUILD)/mystery_berries_test
.PHONY: berries-host-test
all: $(BUILD)/mystery_texts_test
$(BUILD)/mystery_texts_test: tests/mystery_texts_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: texts-host-test
texts-host-test: $(BUILD)/mystery_texts_test
	$(BUILD)/mystery_texts_test
.PHONY: texts-host-test
all: $(BUILD)/mystery_fungames_diff_test
$(BUILD)/mystery_fungames_diff_test: tests/mystery_fungames_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/movegen_diff_test
$(BUILD)/movegen_diff_test: tests/movegen_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/mystery_shady_diff_test
$(BUILD)/mystery_shady_diff_test: tests/mystery_shady_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/item_evolution_test
$(BUILD)/item_evolution_test: tests/item_evolution_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: money-host-test
money-host-test: $(BUILD)/money_host_test
	$(BUILD)/money_host_test

# replays the upstream trace of tools/trainervictorydiff.sh; run by hand, it needs the trace
all: $(BUILD)/trainer_victory_diff_test
$(BUILD)/trainer_victory_diff_test: tests/trainer_victory_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

# replays the upstream trace of tools/voucherapplydiff.sh; run by hand, it needs the trace
all: $(BUILD)/voucher_apply_diff_test
$(BUILD)/voucher_apply_diff_test: tests/voucher_apply_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/orb_diff_test $(BUILD)/orb_host_test $(BUILD)/mint_diff_test $(BUILD)/mint_host_test

all: $(BUILD)/vitamin_diff_test $(BUILD)/vitamin_host_test
$(BUILD)/vitamin_diff_test: tests/vitamin_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/vitamin_host_test: tests/vitamin_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: vitamin-host-test
vitamin-host-test: $(BUILD)/vitamin_host_test
	$(BUILD)/vitamin_host_test

$(BUILD)/orb_diff_test: tests/orb_diff_test.c $(BATTLE_CORE)/tests/status-orb-replay.inc $(BATTLE_CORE)/tests/statusorb-guards.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/orb_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

$(BUILD)/orb_host_test: tests/orb_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

test: orb-host-test
orb-host-test: $(BUILD)/orb_host_test
	$(BUILD)/orb_host_test

$(BUILD)/mint_diff_test: tests/mint_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/mint_host_test: tests/mint_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

test: mint-host-test
mint-host-test: $(BUILD)/mint_host_test
	$(BUILD)/mint_host_test

all: $(BUILD)/enemy_moveset_test $(BUILD)/reward_lifecycle_host_test $(BUILD)/reward_lifecycle_test $(BUILD)/resume_test $(BUILD)/itembridge_test $(BUILD)/libgc.a $(BUILD)/gcplay $(BUILD)/savetest $(BUILD)/system_save_test $(BUILD)/dextest $(BUILD)/dexupdatetest $(BUILD)/level_evo_test $(BUILD)/biome_test $(BUILD)/voucher_egg_test $(BUILD)/mystery_test $(BUILD)/mystery_diff_test $(BUILD)/reward_test $(BUILD)/reward_diff_test $(BUILD)/switch_prompt_test $(BUILD)/turn_tail_test $(BUILD)/custom_hooks_test $(BUILD)/custom_trainer_test $(BUILD)/boss_segments_test $(BUILD)/catch_test $(BUILD)/critical_capture_test $(BUILD)/healing_charm_test $(BUILD)/events_test $(BUILD)/catch_diff_test $(BUILD)/reward_apply_test $(BUILD)/reward_apply_diff_test $(BUILD)/flee_test $(BUILD)/lapse_test $(BUILD)/starter_unlock_test $(BUILD)/candy_hook_test

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

# run-core builds battle-core's library into its own build folder
$(RUN_LIB) $(CORE_LIB): FORCE
	$(MAKE) -s -C $(RUN_CORE) BUILD=$(abspath $(BUILD))/run-core $(abspath $(RUN_LIB)) $(abspath $(CORE_LIB))

# reward-core's library alone (the run and the tables come from run-core's and battle-core's)
$(REWARD_LIB): FORCE
	$(MAKE) -s -C $(REWARD_CORE) BUILD=$(abspath $(BUILD))/reward-core $(abspath $(REWARD_LIB))

# ai-core's library alone (its battle-core copy isn't needed: game-core links run-core's)
$(AI_LIB): FORCE
	$(MAKE) -s -C $(AI_CORE) BUILD=$(abspath $(BUILD))/ai-core $(abspath $(AI_LIB))

$(BUILD)/libgc.a: $(OBJS)
	ar rcs $@ $^

$(BUILD)/gcplay: tools/gcplay.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/savetest: tools/savetest.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/system_save_test: tests/system_save_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/dextest: tests/dextest.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/dexupdatetest: tests/dexupdatetest.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/gamestats_diff_test: tests/gamestats_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/gamestats_host_test: tests/gamestats_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

test: gamestats-host-test
gamestats-host-test: $(BUILD)/gamestats_host_test
	$(BUILD)/gamestats_host_test

$(BUILD)/level_evo_test: tests/level_evo_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/biome_test: tests/biome_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/voucher_egg_test: tests/voucher_egg_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/mystery_test: tests/mystery_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/mystery_diff_test: tests/mystery_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/reward_test: tests/reward_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/reward_diff_test: tests/reward_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/switch_prompt_test: tests/switch_prompt_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/turn_tail_test: tests/turn_tail_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/custom_hooks_test: tests/custom_hooks_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/custom_trainer_test: tests/custom_trainer_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/boss_segments_test: tests/boss_segments_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/catch_test: tests/catch_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/healing_charm_test: tests/healing_charm_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/critical_capture_test: tests/critical_capture_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/events_test: tests/events_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

# replays the upstream trace of tools/catchdiff.sh; run by hand, it needs the trace
$(BUILD)/catch_diff_test: tests/catch_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/reward_lifecycle_host_test: tests/reward_lifecycle_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/reward_lifecycle_test: tests/reward_lifecycle_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/reward_apply_test: tests/reward_apply_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/reward_apply_diff_test: tests/reward_apply_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/itembridge_test: tests/itembridge_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/flee_test: tests/flee_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/lapse_test: tests/lapse_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/starter_unlock_test: tests/starter_unlock_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/candy_hook_test: tests/candy_hook_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/resume_test: tests/resume_test.c tools/gcplay.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/resume_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

$(BUILD)/enemy_moveset_test: tests/enemy_moveset_test.c tests/fixtures/wild-movesets.native.inc tests/fixtures/wild-boss-movesets.native.inc tests/fixtures/adapter-legacy.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

# the save checks, level/evo tests, biome tests, voucher/egg tests, then 200 soak runs twice: with a save/load round trip at every save point, the runs'
# digest must come out the same; then 300 runs that reach the late waves (--deep: the party healed and the foes at 1 HP), the same way
test: all
	$(BUILD)/enemy_moveset_test
	$(BUILD)/reward_lifecycle_host_test
	$(BUILD)/resume_test
	$(BUILD)/itembridge_test
	$(BUILD)/savetest
	$(BUILD)/system_save_test
	$(BUILD)/level_evo_test
	$(BUILD)/biome_test
	$(BUILD)/voucher_egg_test
	$(BUILD)/mystery_test
	$(BUILD)/mystery_diff_test
	$(BUILD)/reward_test
	$(BUILD)/switch_prompt_test
	$(BUILD)/turn_tail_test
	$(BUILD)/custom_hooks_test
	$(BUILD)/custom_trainer_test
	$(BUILD)/boss_segments_test
	$(BUILD)/catch_test
	$(BUILD)/critical_capture_test
	$(BUILD)/healing_charm_test
	$(BUILD)/events_test
	$(BUILD)/flee_test
	$(BUILD)/lapse_test
	$(BUILD)/reward_apply_test
	$(BUILD)/starter_unlock_test
	$(BUILD)/candy_hook_test
	@a=$$($(BUILD)/gcplay --auto 200 --jobs 8 | grep digest); b=$$($(BUILD)/gcplay --auto 200 --jobs 8 --save-test | grep digest); \
	echo "without saves: $$a"; echo "with saves:    $$b"; [ "$$a" = "$$b" ]
	@a=$$($(BUILD)/gcplay --auto 300 --jobs 8 --deep --ask-switch | grep digest); b=$$($(BUILD)/gcplay --auto 300 --jobs 8 --deep --ask-switch --save-test | grep digest); \
	echo "deep, without saves: $$a"; echo "deep, with saves:    $$b"; [ -n "$$a" ] && [ "$$a" = "$$b" ]

clean:
	rm -rf $(BUILD)

FORCE:
.PHONY: multi-host-test all clean test FORCE mint-host-test orb-host-test vitamin-host-test money-host-test seed-host-test lens-host-test golden-host-test
-include $(OBJS:.o=.d)

# Separate canonical Multi Lens caller fixtures; established checks stay intact.
all: $(BUILD)/multi_acquire_host_test $(BUILD)/multi_acquire_raw_test $(BUILD)/multi_acquire_diff_test
test: multi-acquire-host multi-acquire-raw-guards
multi-acquire-host: $(BUILD)/multi_acquire_host_test
	$(BUILD)/multi_acquire_host_test
multi-acquire-raw-guards: $(BUILD)/multi_acquire_raw_test
	$(BUILD)/multi_acquire_raw_test --selftest
$(BUILD)/multi_acquire_host_test: tests/multi_acquire_host_test.c tests/multi-fallback.native.inc tests/fixtures/multi-fallback-legacy.save $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DMULTI_FALLBACK_LEGACY='"$(abspath tests/fixtures/multi-fallback-legacy.save)"' tests/multi_acquire_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
$(BUILD)/multi_acquire_diff_test: tests/multi_acquire_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/multi_acquire_raw_test: tests/multi_acquire_raw_test.c tests/multi-acquire-raw-bridge.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/multi_acquire_raw_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

all: $(BUILD)/classic_win_diff_test
$(BUILD)/classic_win_diff_test: tests/classic_win_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: ability-randomizer-host
ability-randomizer-host: $(BUILD)/ability_randomizer_host_test
	$(BUILD)/ability_randomizer_host_test
$(BUILD)/ability_randomizer_host_test: tests/ability_randomizer_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: ability-randomizer-host
all: $(BUILD)/ability_randomizer_host_test
test: challenge-host
challenge-host: $(BUILD)/challenge_host_test
	$(BUILD)/challenge_host_test
$(BUILD)/challenge_host_test: tests/challenge_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: challenge-host
all: $(BUILD)/challenge_host_test
test: challenge-me-moveset-host
challenge-me-moveset-host: $(BUILD)/challenge_me_moveset_test
	$(BUILD)/challenge_me_moveset_test
$(BUILD)/challenge_me_moveset_test: tests/challenge_me_moveset_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: challenge-me-moveset-host
all: $(BUILD)/challenge_me_moveset_test
test: trainer-level-moves-host
trainer-level-moves-host: $(BUILD)/trainer_level_moves_test
	$(BUILD)/trainer_level_moves_test
$(BUILD)/trainer_level_moves_test: tests/trainer_level_moves_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: trainer-level-moves-host
all: $(BUILD)/trainer_level_moves_test

all: $(BUILD)/classic_win_host_test
test: classic-win-host
classic-win-host: $(BUILD)/classic_win_host_test
	$(BUILD)/classic_win_host_test
$(BUILD)/classic_win_host_test: tests/classic_win_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/gcstress
$(BUILD)/gcstress: tools/gcstress.c tools/endgame-diagnostic.h $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tools/gcstress.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

test: endgame-diagnostic-test
endgame-diagnostic-test: $(BUILD)/endgame_diagnostic_test $(BUILD)/gcstress
	$(BUILD)/endgame_diagnostic_test
	python3 tests/endgame_diagnostic_checks.py $(BUILD)/gcstress
$(BUILD)/endgame_diagnostic_test: tests/endgame_diagnostic_test.c tools/gcstress.c tools/endgame-diagnostic.h $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/endgame_diagnostic_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

all: $(BUILD)/egg_gacha_diff_test
$(BUILD)/egg_gacha_diff_test: tests/egg_gacha_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

test: egg-gacha-host
all: $(BUILD)/egg_gacha_host_test
egg-gacha-host: $(BUILD)/egg_gacha_host_test
	$(BUILD)/egg_gacha_host_test
$(BUILD)/egg_gacha_host_test: tests/egg_gacha_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/orb_acquisition_diff_test $(BUILD)/orb_acquisition_host_test
test: orb-acquisition-host
orb-acquisition-host: $(BUILD)/orb_acquisition_host_test
	$(BUILD)/orb_acquisition_host_test
$(BUILD)/orb_acquisition_diff_test: tests/orb_acquisition_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/orb_acquisition_host_test: tests/orb_acquisition_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/soothe_acquisition_diff_test $(BUILD)/soothe_acquisition_host_test
test: soothe-acquisition-host
soothe-acquisition-host: $(BUILD)/soothe_acquisition_host_test
	$(BUILD)/soothe_acquisition_host_test
$(BUILD)/soothe_acquisition_diff_test: tests/soothe_acquisition_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
$(BUILD)/soothe_acquisition_host_test: tests/soothe_acquisition_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/soothe_battle_test
$(BUILD)/soothe_battle_test: tests/soothe_battle_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/soothe_battle_host_test
$(BUILD)/soothe_battle_host_test: tests/soothe_battle_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: soothe-battle-host
soothe-battle-host: $(BUILD)/soothe_battle_host_test
	$(BUILD)/soothe_battle_host_test

all: $(BUILD)/lure_acquisition_test
$(BUILD)/lure_acquisition_test: tests/lure_acquisition_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/lure_acquisition_host_test
$(BUILD)/lure_acquisition_host_test: tests/lure_acquisition_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: lure-acquisition-host
lure-acquisition-host: $(BUILD)/lure_acquisition_host_test
	$(BUILD)/lure_acquisition_host_test

all: $(BUILD)/lure_lapse_test
$(BUILD)/lure_lapse_test: tests/lure_lapse_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/lure_lapse_host_test
$(BUILD)/lure_lapse_host_test: tests/lure_lapse_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: lure-lapse-host
lure-lapse-host: $(BUILD)/lure_lapse_host_test
	$(BUILD)/lure_lapse_host_test

all: $(BUILD)/lure_encounter_test
$(BUILD)/lure_encounter_test: tests/lure_encounter_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -Wl,--wrap=pr_run_new_battle -Wl,--wrap=pr_rng_seed_int -lm -o $@

all: $(BUILD)/lure_encounter_host_test
$(BUILD)/lure_encounter_host_test: tests/lure_encounter_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -Wl,--wrap=pr_run_new_battle -lm -o $@
test: lure-encounter-host
lure-encounter-host: $(BUILD)/lure_encounter_host_test
	$(BUILD)/lure_encounter_host_test

all: $(BUILD)/berry_history_host_test
test: berry-history-host-test
berry-history-host-test: $(BUILD)/berry_history_host_test
	$(BUILD)/berry_history_host_test
$(BUILD)/berry_history_host_test: tests/berry_history_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: berry-history-host-test

all: $(BUILD)/receiver_save_host_test
test: receiver-save-host-test
receiver-save-host-test: $(BUILD)/receiver_save_host_test
	$(BUILD)/receiver_save_host_test
$(BUILD)/receiver_save_host_test: tests/receiver_save_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: receiver-save-host-test

all: $(BUILD)/ability_lookup_host_test
test: ability-lookup-host-test
ability-lookup-host-test: $(BUILD)/ability_lookup_host_test
	$(BUILD)/ability_lookup_host_test
$(BUILD)/ability_lookup_host_test: tests/ability_lookup_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: ability-lookup-host-test

all: $(BUILD)/form_lifecycle_host_test
test: form-lifecycle-host-test
form-lifecycle-host-test: $(BUILD)/form_lifecycle_host_test
	$(BUILD)/form_lifecycle_host_test
$(BUILD)/form_lifecycle_host_test: tests/form_lifecycle_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: form-lifecycle-host-test

all: $(BUILD)/battle_bond_host_test
test: battle-bond-host-test
battle-bond-host-test: $(BUILD)/battle_bond_host_test
	$(BUILD)/battle_bond_host_test
$(BUILD)/battle_bond_host_test: tests/battle_bond_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: battle-bond-host-test

all: $(BUILD)/copying_host_test
test: copying-host-test
copying-host-test: $(BUILD)/copying_host_test
	$(BUILD)/copying_host_test
$(BUILD)/copying_host_test: tests/copying_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: copying-host-test

all: $(BUILD)/native_form_host_test
test: native-form-host-test
native-form-host-test: $(BUILD)/native_form_host_test
	$(BUILD)/native_form_host_test
$(BUILD)/native_form_host_test: tests/native_form_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: native-form-host-test

all: $(BUILD)/arena_cleanup_host_test
test: arena-cleanup-host-test
arena-cleanup-host-test: $(BUILD)/arena_cleanup_host_test
	$(BUILD)/arena_cleanup_host_test
$(BUILD)/arena_cleanup_host_test: tests/arena_cleanup_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: arena-cleanup-host-test

test: arena-capacity-host-test
arena-capacity-host-test: $(BUILD)/arena_capacity_host_test
	$(BUILD)/arena_capacity_host_test
$(BUILD)/arena_capacity_host_test: tests/arena_capacity_host_test.c tests/fixtures/arena-capacity.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: arena-capacity-host-test

all: $(BUILD)/stance_change_host_test
test: stance-change-host-test
stance-change-host-test: $(BUILD)/stance_change_host_test
	$(BUILD)/stance_change_host_test
$(BUILD)/stance_change_host_test: tests/stance_change_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: stance-change-host-test

all: $(BUILD)/transform_restriction_host_test
test: transform-restriction-host-test
transform-restriction-host-test: $(BUILD)/transform_restriction_host_test
	$(BUILD)/transform_restriction_host_test
$(BUILD)/transform_restriction_host_test: tests/transform_restriction_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: transform-restriction-host-test

all: $(BUILD)/weather_form_host_test
test: weather-form-host-test
weather-form-host-test: $(BUILD)/weather_form_host_test
	$(BUILD)/weather_form_host_test
$(BUILD)/weather_form_host_test: tests/weather_form_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: weather-form-host-test

all: $(BUILD)/pending_heal_host_test
test: pending-heal-host-test
pending-heal-host-test: $(BUILD)/pending_heal_host_test
	$(BUILD)/pending_heal_host_test
$(BUILD)/pending_heal_host_test: tests/pending_heal_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: pending-heal-host-test

all: $(BUILD)/stat_order_host_test
test: stat-order-host-test
stat-order-host-test: $(BUILD)/stat_order_host_test
	$(BUILD)/stat_order_host_test
$(BUILD)/stat_order_host_test: tests/stat_order_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: stat-order-host-test

all: $(BUILD)/fusion_name_host_test
test: fusion-name-host-test
fusion-name-host-test: $(BUILD)/fusion_name_host_test
	$(BUILD)/fusion_name_host_test
$(BUILD)/fusion_name_host_test: tests/fusion_name_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: fusion-name-host-test

all: $(BUILD)/interlude_host_test
test: interlude-host-test
interlude-host-test: $(BUILD)/interlude_host_test
	$(BUILD)/interlude_host_test
$(BUILD)/interlude_host_test: tests/interlude_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: interlude-host-test

all: $(BUILD)/boss_pp_host_test
test: boss-pp-host-test
boss-pp-host-test: $(BUILD)/boss_pp_host_test
	$(BUILD)/boss_pp_host_test
$(BUILD)/boss_pp_host_test: tests/boss_pp_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: boss-pp-host-test

all: $(BUILD)/item_transfer_host_test
test: item-transfer-host-test
item-transfer-host-test: $(BUILD)/item_transfer_host_test
	$(BUILD)/item_transfer_host_test
$(BUILD)/item_transfer_host_test: tests/item_transfer_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: item-transfer-host-test

all: $(BUILD)/helping_hand_host_test
test: helping-hand-host-test
helping-hand-host-test: $(BUILD)/helping_hand_host_test
	$(BUILD)/helping_hand_host_test
$(BUILD)/helping_hand_host_test: tests/helping_hand_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: helping-hand-host-test

all: $(BUILD)/acupressure_host_test
test: acupressure-host-test
acupressure-host-test: $(BUILD)/acupressure_host_test
	$(BUILD)/acupressure_host_test
$(BUILD)/acupressure_host_test: tests/acupressure_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: acupressure-host-test

all: $(BUILD)/suppression_host_test
test: suppression-host-test
suppression-host-test: $(BUILD)/suppression_host_test
	$(BUILD)/suppression_host_test
$(BUILD)/suppression_host_test: tests/suppression_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: suppression-host-test

all: $(BUILD)/wide_level_host_test
test: wide-level-host-test
wide-level-host-test: $(BUILD)/wide_level_host_test
	$(BUILD)/wide_level_host_test
$(BUILD)/wide_level_host_test: tests/wide_level_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: wide-level-host-test

all: $(BUILD)/flame_burst_host_test
test: flame-burst-host-test
flame-burst-host-test: $(BUILD)/flame_burst_host_test
	$(BUILD)/flame_burst_host_test
$(BUILD)/flame_burst_host_test: tests/flame_burst_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: flame-burst-host-test

all: $(BUILD)/partner_cures_host_test
test: partner-cures-host-test
partner-cures-host-test: $(BUILD)/partner_cures_host_test
	$(BUILD)/partner_cures_host_test
$(BUILD)/partner_cures_host_test: tests/partner_cures_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: partner-cures-host-test

all: $(BUILD)/attention_host_test
test: attention-host-test
attention-host-test: $(BUILD)/attention_host_test
	$(BUILD)/attention_host_test
$(BUILD)/attention_host_test: tests/attention_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: attention-host-test

all: $(BUILD)/commander_host_test
test: commander-host-test
commander-host-test: $(BUILD)/commander_host_test
	$(BUILD)/commander_host_test
$(BUILD)/commander_host_test: tests/commander_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: commander-host-test

all: $(BUILD)/wide_progression_diff_test
$(BUILD)/wide_progression_diff_test: tests/wide_progression_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/wide_progression_host_test
test: wide-progression-host-test
wide-progression-host-test: $(BUILD)/wide_progression_host_test
	$(BUILD)/wide_progression_host_test
$(BUILD)/wide_progression_host_test: tests/wide_progression_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: wide-progression-host-test

all: $(BUILD)/move_theft_host_test
test: move-theft-host-test
move-theft-host-test: $(BUILD)/move_theft_host_test
	$(BUILD)/move_theft_host_test
$(BUILD)/move_theft_host_test: tests/move_theft_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: move-theft-host-test

all: $(BUILD)/move_theft_tier_diff_test
$(BUILD)/move_theft_tier_diff_test: tests/move_theft_tier_diff_test.c tests/move_theft_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/move_theft_tier_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

all: $(BUILD)/berry_moves_host_test
test: berry-moves-host-test
berry-moves-host-test: $(BUILD)/berry_moves_host_test
	$(BUILD)/berry_moves_host_test
$(BUILD)/berry_moves_host_test: tests/berry_moves_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: berry-moves-host-test

all: $(BUILD)/wide_exp_phase_diff_test
$(BUILD)/wide_exp_phase_diff_test: tests/wide_exp_phase_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/wide_exp_phase_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

$(BUILD)/wide_exp_phase_diff_test: ../game/source/run_exp.h

test: wide-exp-phase-host-test
wide-exp-phase-host-test: $(BUILD)/wide_exp_phase_diff_test
	$(BUILD)/wide_exp_phase_diff_test --selftest
.PHONY: wide-exp-phase-host-test

all: $(BUILD)/wide_combat_save_host_test
test: wide-combat-save-host-test
wide-combat-save-host-test: $(BUILD)/wide_combat_save_host_test
	$(BUILD)/wide_combat_save_host_test
$(BUILD)/wide_combat_save_host_test: tests/wide_combat_save_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: wide-combat-save-host-test

all: $(BUILD)/zero_to_hero_host_test
test: zero-to-hero-host-test
zero-to-hero-host-test: $(BUILD)/zero_to_hero_host_test
	$(BUILD)/zero_to_hero_host_test
$(BUILD)/zero_to_hero_host_test: tests/zero_to_hero_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: zero-to-hero-host-test

all: $(BUILD)/shell_side_arm_contact_host_test
test: shell-side-arm-contact-host-test
shell-side-arm-contact-host-test: $(BUILD)/shell_side_arm_contact_host_test
	$(BUILD)/shell_side_arm_contact_host_test
$(BUILD)/shell_side_arm_contact_host_test: tests/shell_side_arm_contact_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: shell-side-arm-contact-host-test

all: $(BUILD)/tera_move_category_host_test
test: tera-move-category-host-test
tera-move-category-host-test: $(BUILD)/tera_move_category_host_test
	$(BUILD)/tera_move_category_host_test
$(BUILD)/tera_move_category_host_test: tests/tera_move_category_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: tera-move-category-host-test

all: $(BUILD)/conversion2_host_test
test: conversion2-host-test
conversion2-host-test: $(BUILD)/conversion2_host_test
	$(BUILD)/conversion2_host_test
$(BUILD)/conversion2_host_test: tests/conversion2_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: conversion2-host-test

all: $(BUILD)/rollout_host_test
test: rollout-host-test
rollout-host-test: $(BUILD)/rollout_host_test
	$(BUILD)/rollout_host_test
$(BUILD)/rollout_host_test: tests/rollout_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: rollout-host-test

all: $(BUILD)/uproar_host_test
test: uproar-host-test
uproar-host-test: $(BUILD)/uproar_host_test
	$(BUILD)/uproar_host_test
$(BUILD)/uproar_host_test: tests/uproar_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: uproar-host-test

all: $(BUILD)/dragon_darts_host_test
test: dragon-darts-host-test
dragon-darts-host-test: $(BUILD)/dragon_darts_host_test
	$(BUILD)/dragon_darts_host_test
$(BUILD)/dragon_darts_host_test: tests/dragon_darts_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: dragon-darts-host-test

all: $(BUILD)/pursuit_host_test
test: pursuit-host-test
pursuit-host-test: $(BUILD)/pursuit_host_test
	$(BUILD)/pursuit_host_test
$(BUILD)/pursuit_host_test: tests/pursuit_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: pursuit-host-test
all: $(BUILD)/sky_drop_host_test
test: sky-drop-host-test
sky-drop-host-test: $(BUILD)/sky_drop_host_test
	$(BUILD)/sky_drop_host_test
$(BUILD)/sky_drop_host_test: tests/sky_drop_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: sky-drop-host-test

all: $(BUILD)/mega_abilities_host_test
test: mega-abilities-host-test
mega-abilities-host-test: $(BUILD)/mega_abilities_host_test
	$(BUILD)/mega_abilities_host_test
$(BUILD)/mega_abilities_host_test: tests/mega_abilities_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: mega-abilities-host-test

all: $(BUILD)/enemy_zero_to_hero_host_test
test: enemy-zero-to-hero-host-test
enemy-zero-to-hero-host-test: $(BUILD)/enemy_zero_to_hero_host_test
	$(BUILD)/enemy_zero_to_hero_host_test
$(BUILD)/enemy_zero_to_hero_host_test: tests/enemy_zero_to_hero_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: enemy-zero-to-hero-host-test

all: $(BUILD)/illusion_host_test
test: illusion-host-test
illusion-host-test: $(BUILD)/illusion_host_test
	$(BUILD)/illusion_host_test
$(BUILD)/illusion_host_test: tests/illusion_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: illusion-host-test

all: $(BUILD)/switch_pending_test
test: switch-pending-test
switch-pending-test: $(BUILD)/switch_pending_test
	$(BUILD)/switch_pending_test
$(BUILD)/switch_pending_test: tests/switch_pending_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: switch-pending-test

all: $(BUILD)/fusion_abilities_host_test
test: fusion-abilities-host-test
fusion-abilities-host-test: $(BUILD)/fusion_abilities_host_test
	$(BUILD)/fusion_abilities_host_test
$(BUILD)/fusion_abilities_host_test: tests/fusion_abilities_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: fusion-abilities-host-test

all: $(BUILD)/kyurem_items_host_test
test: kyurem-items-host-test
kyurem-items-host-test: $(BUILD)/kyurem_items_host_test
	$(BUILD)/kyurem_items_host_test
$(BUILD)/kyurem_items_host_test: tests/kyurem_items_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: kyurem-items-host-test

all: $(BUILD)/fusion_form_items_host_test
test: fusion-form-items-host-test
fusion-form-items-host-test: $(BUILD)/fusion_form_items_host_test
	$(BUILD)/fusion_form_items_host_test
$(BUILD)/fusion_form_items_host_test: tests/fusion_form_items_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: fusion-form-items-host-test

all: $(BUILD)/aftermath_host_test
test: aftermath-host-test
aftermath-host-test: $(BUILD)/aftermath_host_test
	$(BUILD)/aftermath_host_test
$(BUILD)/aftermath_host_test: tests/aftermath_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: aftermath-host-test

all: $(BUILD)/tera_shift_host_test
test: tera-shift-host-test
tera-shift-host-test: $(BUILD)/tera_shift_host_test
	$(BUILD)/tera_shift_host_test
$(BUILD)/tera_shift_host_test: tests/tera_shift_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: tera-shift-host-test
all: $(BUILD)/meloetta_forms_host_test
test: meloetta-forms-host-test
meloetta-forms-host-test: $(BUILD)/meloetta_forms_host_test
	$(BUILD)/meloetta_forms_host_test
$(BUILD)/meloetta_forms_host_test: tests/meloetta_forms_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: meloetta-forms-host-test

all: $(BUILD)/revival_blessing_host_test
test: revival-blessing-host-test
revival-blessing-host-test: $(BUILD)/revival_blessing_host_test
	$(BUILD)/revival_blessing_host_test
$(BUILD)/revival_blessing_host_test: tests/revival_blessing_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: revival-blessing-host-test

all: $(BUILD)/ball_fetch_host_test
test: ball-fetch-host-test
ball-fetch-host-test: $(BUILD)/ball_fetch_host_test
	$(BUILD)/ball_fetch_host_test
$(BUILD)/ball_fetch_host_test: tests/ball_fetch_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: ball-fetch-host-test

all: $(BUILD)/gulp_missile_host_test
test: gulp-missile-host-test
gulp-missile-host-test: $(BUILD)/gulp_missile_host_test
	$(BUILD)/gulp_missile_host_test
$(BUILD)/gulp_missile_host_test: tests/gulp_missile_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: gulp-missile-host-test

all: $(BUILD)/tera_host_test
test: tera-host-test
tera-host-test: $(BUILD)/tera_host_test
	$(BUILD)/tera_host_test
$(BUILD)/tera_host_test: tests/tera_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: tera-host-test

all: $(BUILD)/manage_items_host_test
test: manage-items-host-test
manage-items-host-test: $(BUILD)/manage_items_host_test
	$(BUILD)/manage_items_host_test
$(BUILD)/manage_items_host_test: tests/manage_items_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: manage-items-host-test
all: $(BUILD)/keldeo_host_test
test: keldeo-host-test
keldeo-host-test: $(BUILD)/keldeo_host_test
	$(BUILD)/keldeo_host_test
$(BUILD)/keldeo_host_test: tests/keldeo_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: keldeo-host-test

all: $(BUILD)/keldeo_wild_diff_test
$(BUILD)/keldeo_wild_diff_test: tests/keldeo_wild_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
all: $(BUILD)/keldeo_wild_host_test
test: keldeo-wild-host-test
keldeo-wild-host-test: $(BUILD)/keldeo_wild_host_test
	$(BUILD)/keldeo_wild_host_test
$(BUILD)/keldeo_wild_host_test: tests/keldeo_wild_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: keldeo-wild-host-test

all: $(BUILD)/keldeo_learn_test
$(BUILD)/keldeo_learn_test: tests/keldeo_learn_test.c $(BATTLE_CORE)/build/wide-substitute-frame.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) -I$(BATTLE_CORE)/build $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
$(BATTLE_CORE)/build/wide-substitute-frame.inc:
	$(MAKE) -C $(BATTLE_CORE) build/wide-substitute-frame.inc

all: $(BUILD)/double_chance_host_test
$(BUILD)/double_chance_host_test: tests/double_chance_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -Wl,--wrap=pr_run_new_battle -lm -o $@
test: double-chance-host-test
double-chance-host-test: $(BUILD)/double_chance_host_test
	$(BUILD)/double_chance_host_test
.PHONY: double-chance-host-test

all: $(BUILD)/sync_nature_test
$(BUILD)/sync_nature_test: tests/sync_nature_test.c $(BATTLE_CORE)/tests/double-chance-test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(MAKE) -s -C $(BATTLE_CORE) build/wide-substitute-frame.inc
	$(CC) $(CPPFLAGS) -I$(BATTLE_CORE)/build $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

all: $(BUILD)/sync_nature_host_test
$(BUILD)/sync_nature_host_test: tests/sync_nature_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -Wl,--wrap=pr_run_new_battle -Wl,--wrap=gc_mon_new_enemy -lm -o $@
test: sync-nature-host-test
sync-nature-host-test: $(BUILD)/sync_nature_host_test
	$(BUILD)/sync_nature_host_test
.PHONY: sync-nature-host-test

all: $(BUILD)/wide_money_test
$(BUILD)/wide_money_test: tests/wide_money_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(MAKE) -s -C $(BATTLE_CORE) build/wide-substitute-frame.inc
	$(CC) $(CPPFLAGS) -I$(BATTLE_CORE)/build $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

all: $(BUILD)/honey_money_host_test
test: honey-money-host-test
honey-money-host-test: $(BUILD)/honey_money_host_test
	$(BUILD)/honey_money_host_test
$(BUILD)/honey_money_host_test: tests/honey_money_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: honey-money-host-test

all: $(BUILD)/endless_terminal_test
$(BUILD)/endless_terminal_test: tests/endless_terminal_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(MAKE) -s -C $(BATTLE_CORE) build/wide-substitute-frame.inc
	$(CC) $(CPPFLAGS) -I$(BATTLE_CORE)/build $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=pr_prepare_post_battle_money -lm -o $@

all: $(BUILD)/battle_end_flee_host_test
test: battle-end-flee-host-test
battle-end-flee-host-test: $(BUILD)/battle_end_flee_host_test
	$(BUILD)/battle_end_flee_host_test
$(BUILD)/battle_end_flee_host_test: tests/battle_end_flee_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: battle-end-flee-host-test

all: $(BUILD)/endless_terminal_host_test
test: endless-terminal-host-test
endless-terminal-host-test: $(BUILD)/endless_terminal_host_test
	$(BUILD)/endless_terminal_host_test
$(BUILD)/endless_terminal_host_test: tests/endless_terminal_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: endless-terminal-host-test

all: $(BUILD)/command_stack_host_test
test: command-stack-host-test
command-stack-host-test: $(BUILD)/command_stack_host_test
	$(BUILD)/command_stack_host_test
$(BUILD)/command_stack_host_test: tests/command_stack_host_test.c ../game/include/runtime_limits.h $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -pthread -lm -o $@
.PHONY: command-stack-host-test

$(BUILD)/tm_compat_diff_test: tests/tm_compat_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/grip_claw_host_test
test: grip-claw-host-test
grip-claw-host-test: $(BUILD)/grip_claw_host_test
	$(BUILD)/grip_claw_host_test
$(BUILD)/grip_claw_host_test: tests/grip_claw_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: grip-claw-host-test

all: $(BUILD)/baton_host_test
test: baton-host-test
baton-host-test: $(BUILD)/baton_host_test
	$(BUILD)/baton_host_test
$(BUILD)/baton_host_test: tests/baton_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: baton-host-test

all: $(BUILD)/egg_hatch_diff_test
$(BUILD)/egg_hatch_diff_test: tests/egg_hatch_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

all: $(BUILD)/egg_hatch_host_test
test: egg-hatch-host-test
egg-hatch-host-test: $(BUILD)/egg_hatch_host_test
	$(BUILD)/egg_hatch_host_test
$(BUILD)/egg_hatch_host_test: tests/egg_hatch_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: egg-hatch-host-test

test: starter-options-test
starter-options-test: $(BUILD)/starter_options_test
	$(BUILD)/starter_options_test tests/fixtures/starter-options.native.txt
$(BUILD)/starter_options_test: tests/starter_options_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: starter-options-test

test: shared-type-host-test
shared-type-host-test: $(BUILD)/shared_type_host_test
	$(BUILD)/shared_type_host_test
$(BUILD)/shared_type_host_test: tests/shared_type_host_test.c tests/item_transfer_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/shared_type_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: shared-type-host-test

$(BUILD)/species_egg_test: tests/species_egg_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
species-egg-test: $(BUILD)/species_egg_test
	$(BUILD)/species_egg_test tests/fixtures/species-eggs.native.txt
test: species-egg-test
.PHONY: species-egg-test

$(BUILD)/egg_pity_host_test: tests/egg_pity_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
egg-pity-host-test: $(BUILD)/egg_pity_host_test
	$(BUILD)/egg_pity_host_test
test: egg-pity-host-test
.PHONY: egg-pity-host-test
$(BUILD)/src/gc_gacha.o: gen/out/gc_species_egg_info.inc

$(BUILD)/doubles_host_test: tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
doubles-host-test: $(BUILD)/doubles_host_test
	$(BUILD)/doubles_host_test
test: doubles-host-test
.PHONY: doubles-host-test

$(BUILD)/doubles_encounter_test: tests/doubles_encounter_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=pr_run_new_battle -Wl,--wrap=pr_run_generate_enemy_items -Wl,--wrap=gc_enemy_moveset -lm -o $@
doubles-encounter-test: $(BUILD)/doubles_encounter_test
	$< tests/fixtures/doubles-encounter.native.txt
test: doubles-encounter-test
.PHONY: doubles-encounter-test

$(BUILD)/hardware_feedback_test: tests/hardware_feedback_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
hardware-feedback-test: $(BUILD)/hardware_feedback_test
	$(BUILD)/hardware_feedback_test tests/fixtures/starter-feedback.native.txt tests/fixtures/sacrifice-hp.native.txt
test: hardware-feedback-test
.PHONY: hardware-feedback-test

$(BUILD)/chain_waves_test: tests/chain_waves_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
chain-waves-test: $(BUILD)/chain_waves_test
	$(BUILD)/chain_waves_test tests/fixtures/chain-power.native.txt
test: chain-waves-test
.PHONY: chain-waves-test

$(BUILD)/pokerus_trap_test: tests/pokerus_trap_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
pokerus-trap-test: $(BUILD)/pokerus_trap_test
	$< tests/fixtures/pokerus-trap.native.txt
test: pokerus-trap-test
.PHONY: pokerus-trap-test

$(BUILD)/pickup_host_test: tests/pickup_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
pickup-host-test: $(BUILD)/pickup_host_test
	$<
.PHONY: pickup-host-test
test: pickup-host-test

$(BUILD)/stat_loot_host_test: tests/stat_loot_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
stat-loot-host-test: $(BUILD)/stat_loot_host_test
	$< tests/fixtures/stat-loot-save.native.txt
test: stat-loot-host-test
.PHONY: stat-loot-host-test

$(BUILD)/fused_held_host_test: tests/fused_held_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
fused-held-host-test: $(BUILD)/fused_held_host_test
	$<
test: fused-held-host-test
.PHONY: fused-held-host-test

$(BUILD)/inventory_capacity_host_test: tests/inventory_capacity_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
inventory-capacity-host-test: $(BUILD)/inventory_capacity_host_test
	$< tests/fixtures/inventory-capacity.native.txt
test: inventory-capacity-host-test
.PHONY: inventory-capacity-host-test

$(BUILD)/last_resort_history_host_test: tests/last_resort_history_host_test.c tests/doubles_host_test.c ../battle-core/tests/last-resort-history-fixture.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
last-resort-history-host-test: $(BUILD)/last_resort_history_host_test
	$< tests/fixtures/last-resort-history.native.txt
test: last-resort-history-host-test
.PHONY: last-resort-history-host-test

$(BUILD)/evo_tracker_host_test: tests/evo_tracker_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
evo-tracker-host-test: $(BUILD)/evo_tracker_host_test
	$< tests/fixtures/evo-tracker.native.txt
test: evo-tracker-host-test
.PHONY: evo-tracker-host-test

$(BUILD)/evo_tracker_turn_host_test: tests/evo_tracker_turn_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
evo-tracker-turn-host-test: $(BUILD)/evo_tracker_turn_host_test
	$<
test: evo-tracker-turn-host-test
.PHONY: evo-tracker-turn-host-test

$(BUILD)/held_lock_host_test: tests/held_lock_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
held-lock-host-test: $(BUILD)/held_lock_host_test
	$< tests/fixtures/held-lock.native.txt
test: held-lock-host-test
.PHONY: held-lock-host-test

all: $(BUILD)/macho_brace_host_test
$(BUILD)/macho_brace_host_test: tests/macho_brace_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: macho-brace-host-test
macho-brace-host-test: $(BUILD)/macho_brace_host_test
	$(BUILD)/macho_brace_host_test tests/fixtures/macho-brace.native.txt

all: $(BUILD)/held_form_items_host_test
$(BUILD)/held_form_items_host_test: tests/held_form_items_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/held_form_items_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

.PHONY: held-form-items-host-test
held-form-items-host-test: $(BUILD)/held_form_items_host_test
	python3 tools/check-held-form-state-proof.py

test: held-form-items-host-test

$(BUILD)/form_item_menu_host_test: tests/form_item_menu_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/form_item_phase_host_test: tests/form_item_phase_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

$(BUILD)/form_item_acquisition_host_test: tests/form_item_acquisition_host_test.c tests/form_item_phase_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/form_item_acquisition_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@

$(BUILD)/form_item_owner_guards_test: tests/form_item_owner_guards_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@

.PHONY: form-item-owner-host-test
form-item-owner-host-test: $(BUILD)/form_item_menu_host_test $(BUILD)/form_item_phase_host_test $(BUILD)/form_item_acquisition_host_test $(BUILD)/form_item_owner_guards_test
	python3 tools/check-form-item-owner-proof.py
test: form-item-owner-host-test

$(BUILD)/encounter_intro_test: tests/encounter_intro_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -Wl,--wrap=gc_battle_setup_field -lm -o $@
.PHONY: encounter-intro-test
encounter-intro-test: $(BUILD)/encounter_intro_test
	$(BUILD)/encounter_intro_test
test: encounter-intro-test

$(BUILD)/nonvirtual_history_host_test: tests/nonvirtual_history_host_test.c tests/doubles_host_test.c ../battle-core/tests/nonvirtual-history-fixture.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
nonvirtual-history-host-test: $(BUILD)/nonvirtual_history_host_test
	$< tests/fixtures/nonvirtual-history.native.txt
test: nonvirtual-history-host-test
.PHONY: nonvirtual-history-host-test

$(BUILD)/protect_history_host_test: tests/protect_history_host_test.c tests/doubles_host_test.c ../battle-core/tests/protect-history-fixture.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
protect-history-host-test: $(BUILD)/protect_history_host_test
	$(MAKE) -C $(BATTLE_CORE) build/protect-history-test build/protect-history-guards-test
	python3 ../battle-core/tools/check-protect-history-proof.py --run-only
test: protect-history-host-test
.PHONY: protect-history-host-test

$(BUILD)/two_turn_end_host_test: tests/two_turn_end_host_test.c tests/doubles_host_test.c tests/fixtures/two-turn-end.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=gc_battle_end_cleanup -lm -o $@
two-turn-end-host-test: $(BUILD)/two_turn_end_host_test
	$<
test: two-turn-end-host-test
.PHONY: two-turn-end-host-test

two-turn-end-faults: $(BUILD)/two_turn_end_host_test
	python3 tools/check-two-turn-end-faults.py
test: two-turn-end-faults
.PHONY: two-turn-end-faults

$(BUILD)/remaining_history_host_test: tests/remaining_history_host_test.c tests/doubles_host_test.c ../battle-core/tests/remaining-history-test.c ../battle-core/tests/remaining-history.native.inc ../battle-core/src/phases.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/remaining_history_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
remaining-history-host-test: $(BUILD)/remaining_history_host_test
	$(BUILD)/remaining_history_host_test
test: remaining-history-host-test
.PHONY: remaining-history-host-test

$(BUILD)/faint_history_host_test: tests/faint_history_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/faint_history_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
faint-history-host-test: $(BUILD)/faint_history_host_test
	$(BUILD)/faint_history_host_test
all: $(BUILD)/frenzy_end_host_test
$(BUILD)/frenzy_end_host_test: tests/frenzy_end_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
frenzy-end-host-test: $(BUILD)/frenzy_end_host_test
	$(BUILD)/frenzy_end_host_test
test: frenzy-end-host-test
test: faint-history-host-test
.PHONY: faint-history-host-test

$(BUILD)/received_history_host_test: tests/received_history_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/received_history_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
received-history-host-test: $(BUILD)/received_history_host_test
	$(BUILD)/received_history_host_test

test: received-history-host-test
.PHONY: received-history-host-test

$(BUILD)/turn_order_host_test: tests/turn_order_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
turn-order-host-test: $(BUILD)/turn_order_host_test
	$(BUILD)/turn_order_host_test
test: turn-order-host-test
.PHONY: turn-order-host-test

$(BUILD)/turn_actors_host_test: tests/turn_actors_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
turn-actors-host-test: $(BUILD)/turn_actors_host_test
	$(BUILD)/turn_actors_host_test
test: turn-actors-host-test
.PHONY: turn-actors-host-test

$(BUILD)/event_delivery_host_test: tests/event_delivery_host_test.c tests/doubles_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
event-delivery-host-test: $(BUILD)/event_delivery_host_test
	$(BUILD)/event_delivery_host_test
test: event-delivery-host-test
.PHONY: event-delivery-host-test

$(BUILD)/fusion_evolution_host_test: tests/fusion_evolution_host_test.c tests/doubles_host_test.c tests/fusion-evolution-save-guards.inc tests/fixtures/fusion-evolution.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
fusion-evolution-host-test: $(BUILD)/fusion_evolution_host_test
	$<
test: fusion-evolution-host-test
.PHONY: fusion-evolution-host-test

$(BUILD)/enemy_fusion_host_test: tests/enemy_fusion_host_test.c tests/fixtures/enemy-fusion.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
enemy-fusion-host-test: $(BUILD)/enemy_fusion_host_test
	$(BUILD)/enemy_fusion_host_test
test: enemy-fusion-host-test
.PHONY: enemy-fusion-host-test

$(BUILD)/wild_movesets_host_test: tests/wild_movesets_host_test.c tests/fixtures/wild-movesets.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=pr_calculate_stats -lm -o $@
wild-movesets-host-test: $(BUILD)/wild_movesets_host_test
	$(BUILD)/wild_movesets_host_test
test: wild-movesets-host-test
.PHONY: wild-movesets-host-test

$(BUILD)/wild_boss_movesets_host_test: tests/wild_boss_movesets_host_test.c tests/fixtures/wild-boss-movesets.native.inc tests/fixtures/wild-movesets.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=pr_calculate_stats -lm -o $@
wild-boss-movesets-host-test: $(BUILD)/wild_boss_movesets_host_test
	$(BUILD)/wild_boss_movesets_host_test
test: wild-boss-movesets-host-test
.PHONY: wild-boss-movesets-host-test

$(BUILD)/fusion_variable_types_host_test: tests/fusion_variable_types_host_test.c tests/fixtures/fusion-variable-types.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
fusion-variable-types-host-test: $(BUILD)/fusion_variable_types_host_test
	$(BUILD)/fusion_variable_types_host_test
test: fusion-variable-types-host-test
.PHONY: fusion-variable-types-host-test

$(BUILD)/fusion_power_host_test: tests/fusion_power_host_test.c tests/fixtures/fusion-power.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/fusion_power_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
fusion-power-host-test: $(BUILD)/fusion_power_host_test
	$(BUILD)/fusion_power_host_test
test: fusion-power-host-test
.PHONY: fusion-power-host-test

$(BUILD)/fused_boss_owner_host_test: tests/fused_boss_owner_host_test.c tests/fixtures/fusion-power.native.inc tests/fixtures/fused-boss-owner.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/fused_boss_owner_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=pr_calculate_stats -lm -o $@
fused-boss-owner-host-test: $(BUILD)/fused_boss_owner_host_test
	$(BUILD)/fused_boss_owner_host_test
test: fused-boss-owner-host-test
.PHONY: fused-boss-owner-host-test

$(BUILD)/fusion_item_evolution_host_test: tests/fusion_item_evolution_host_test.c tests/fixtures/fusion-item-evolution.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/fusion_item_evolution_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
fusion-item-evolution-host-test: $(BUILD)/fusion_item_evolution_host_test
	$(BUILD)/fusion_item_evolution_host_test
test: fusion-item-evolution-host-test
.PHONY: fusion-item-evolution-host-test

$(BUILD)/tm_history_host_test: tests/tm_history_host_test.c tests/fixtures/tm-history.native.inc tests/fixtures/tm-history.legacy-64.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/tm_history_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
tm-history-host-test: $(BUILD)/tm_history_host_test
	$(BUILD)/tm_history_host_test
test: tm-history-host-test
.PHONY: tm-history-host-test

# Actual pinned Nincada extra-party owner, live TM aliases and JSON save boundary.
$(BUILD)/shedinja_host_test: tests/shedinja_host_test.c tests/fixtures/shedinja.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/shedinja_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
shedinja-host-test: $(BUILD)/shedinja_host_test
	$(BUILD)/shedinja_host_test
test: shedinja-host-test
.PHONY: shedinja-host-test

$(BUILD)/iv_alias_host_test: tests/iv_alias_host_test.c tests/fixtures/iv-alias.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/iv_alias_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
iv-alias-host-test: $(BUILD)/iv_alias_host_test
	$(BUILD)/iv_alias_host_test
test: iv-alias-host-test
.PHONY: iv-alias-host-test

$(BUILD)/manual_eviolite_host_test: tests/manual_eviolite_host_test.c tests/fixtures/manual-eviolite.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/manual_eviolite_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
manual-eviolite-host-test: $(BUILD)/manual_eviolite_host_test
	$(BUILD)/manual_eviolite_host_test
test: manual-eviolite-host-test
.PHONY: manual-eviolite-host-test

$(BUILD)/constructor-finish.native.inc: tests/fixtures/constructor-finish.native.json.gz tests/fixtures/fusion-power.constructors.json.gz tools/build-constructor-finish-proof.py
	@mkdir -p $(BUILD)
	python3 tools/build-constructor-finish-proof.py $< $@
$(BUILD)/constructor_finish_host_test: tests/constructor_finish_host_test.c $(BUILD)/constructor-finish.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) -I$(BUILD) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=pr_rng_seed_int -lm -o $@
constructor-finish-host-test: $(BUILD)/constructor_finish_host_test
	$(BUILD)/constructor_finish_host_test
test: constructor-finish-host-test
.PHONY: constructor-finish-host-test

$(BUILD)/tera-shard.native.txt: tests/fixtures/tera-shards.native.txt.gz
	@mkdir -p $(BUILD)
	gzip -dc $< > $@
$(BUILD)/tera_shard_host_test: tests/tera_shard_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
tera-shard-host-test: $(BUILD)/tera_shard_host_test $(BUILD)/tera-shard.native.txt
	$(BUILD)/tera_shard_host_test $(BUILD)/tera-shard.native.txt
test: tera-shard-host-test
.PHONY: tera-shard-host-test

$(BUILD)/trash.native.inc: tests/fixtures/trash.native.json.gz tools/build-trash-proof.py
	@mkdir -p $(BUILD)
	python3 tools/build-trash-proof.py $< $@
$(BUILD)/trash_host_test: tests/trash_host_test.c $(BUILD)/trash.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) -I$(BUILD) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
trash-host-test: $(BUILD)/trash_host_test
	$(BUILD)/trash_host_test
test: trash-host-test
.PHONY: trash-host-test

$(BUILD)/trash_flow_test: tests/trash_flow_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
trash-flow-test: $(BUILD)/trash_flow_test
	$(BUILD)/trash_flow_test
test: trash-flow-test
.PHONY: trash-flow-test

# Verify all frozen fallback observations, including corruption rejection.
test: multi-fallback-capture
multi-fallback-capture:
	python3 tests/multi_fallback_capture_test.py
.PHONY: multi-fallback-capture

# The native/save checks must detect broken acquisition, repair and damage.
test: multi-fallback-faults
multi-fallback-faults: $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	python3 tools/check_multi_fallback_faults.py --build $(abspath $(BUILD))
.PHONY: multi-fallback-faults

all: $(BUILD)/challengers_test
$(BUILD)/challengers_test: tests/challengers_test.c tests/challengers.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/challengers_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=gc_gen_trainer_party -lm -o $@
test: native-challengers-host-test
native-challengers-host-test: $(BUILD)/challengers_test
	$(BUILD)/challengers_test
.PHONY: native-challengers-host-test

.PHONY: pair-trainer-boundary
pair-trainer-boundary: $(RUN_LIB) $(CORE_LIB)
	$(MAKE) -C $(RUN_CORE) BUILD=$(abspath $(BUILD)/run-core) BATTLE_CORE=$(abspath $(BATTLE_CORE)) pair-trainer-host-test
test: pair-trainer-boundary

$(BUILD)/challengers_flow_test: tests/challengers_flow_test.c tests/challengers.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
challengers-flow-test: $(BUILD)/challengers_flow_test
	$(BUILD)/challengers_flow_test
test: challengers-flow-test
.PHONY: challengers-flow-test

.PHONY: challengers-capture
challengers-capture:
	python3 tests/challengers_capture_test.py
test: challengers-capture

.PHONY: challengers-faults
challengers-faults: $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	python3 tools/check_challengers_faults.py --build $(abspath $(BUILD))
test: challengers-faults

$(BUILD)/post_fusion_cleanup_test: tests/post_fusion_cleanup_test.c tests/fusion_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: post-fusion-cleanup-test
post-fusion-cleanup-test: $(BUILD)/post_fusion_cleanup_test
	$(BUILD)/post_fusion_cleanup_test
test: post-fusion-cleanup-test

# Native ordinary trainer constructors, with moves and finish inside each member seed.
$(BUILD)/trainer-constructor.native.inc: tests/fixtures/trainer-constructor.native.json.gz tools/build-trainer-constructor-proof.py
	@mkdir -p $(BUILD)
	python3 tools/build-trainer-constructor-proof.py $< $@
$(BUILD)/trainer_constructor_test: tests/trainer_constructor_test.c $(BUILD)/trainer-constructor.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) -I$(BUILD) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=pr_run_enemy_pokemon_base,--wrap=gc_generate_moveset,--wrap=pr_run_enemy_pokemon_finish,--wrap=pr_calculate_stats -lm -o $@
trainer-constructor-test: $(BUILD)/trainer_constructor_test
	$(BUILD)/trainer_constructor_test
test: trainer-constructor-test
.PHONY: trainer-constructor-test
trainer-constructor-capture:
	python3 tools/check_trainer_constructor_capture.py
trainer-constructor-faults: $(BUILD)/trainer-constructor.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	python3 tools/check_trainer_constructor_faults.py --build $(BUILD)
test: trainer-constructor-capture trainer-constructor-faults
.PHONY: trainer-constructor-capture trainer-constructor-faults

$(BUILD)/gym-egg.native.inc: tests/fixtures/gym-egg.native.json.gz tools/build-gym-egg-proof.py
	@mkdir -p $(BUILD)
	python3 tools/build-gym-egg-proof.py $< $@
$(BUILD)/gym_egg_constructor_test: tests/gym_egg_constructor_test.c $(BUILD)/gym-egg.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) -I$(BUILD) $(CFLAGS) $< $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=pr_run_enemy_pokemon_base,--wrap=gc_generate_moveset,--wrap=pr_run_enemy_pokemon_finish,--wrap=pr_calculate_stats -lm -o $@
gym-egg-constructor-test: $(BUILD)/gym_egg_constructor_test
	$(BUILD)/gym_egg_constructor_test
test: gym-egg-constructor-test
.PHONY: gym-egg-constructor-test
gym-egg-capture:
	python3 tools/check_gym_egg_capture.py
gym-egg-faults: $(BUILD)/gym-egg.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	python3 tools/check_gym_egg_faults.py --build $(BUILD)
test: gym-egg-capture gym-egg-faults
.PHONY: gym-egg-capture gym-egg-faults

all: $(BUILD)/endless_journey_host_test
test: endless-journey-host-test
endless-journey-host-test: $(BUILD)/endless_journey_host_test
	$(BUILD)/endless_journey_host_test
$(BUILD)/endless_journey_host_test: tests/endless_journey_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
.PHONY: endless-journey-host-test

all: $(BUILD)/endless_lifecycle_host_test
test: endless-lifecycle-host-test
endless-lifecycle-host-test: $(BUILD)/endless_lifecycle_host_test
	$(BUILD)/endless_lifecycle_host_test
$(BUILD)/endless_lifecycle_host_test: tests/endless_lifecycle_host_test.c tests/endless_journey_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/endless_lifecycle_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
.PHONY: endless-lifecycle-host-test

$(BUILD)/grunt.native.inc: tests/fixtures/grunt-constructor.native.json.gz tools/build-grunt-constructor-proof.py
	@mkdir -p $(BUILD)
	python3 tools/build-grunt-constructor-proof.py $< $@
$(BUILD)/grunt_constructor_test: tests/grunt_constructor_test.c $(BUILD)/grunt.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) -I$(BUILD) $(CFLAGS) tests/grunt_constructor_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -Wl,--wrap=pr_run_enemy_pokemon_base,--wrap=gc_generate_moveset,--wrap=pr_run_enemy_pokemon_finish,--wrap=pr_calculate_stats -lm -o $@
grunt-constructor-test: $(BUILD)/grunt_constructor_test
	$(BUILD)/grunt_constructor_test
test: grunt-constructor-test
.PHONY: grunt-constructor-test

grunt-constructor-capture:
	python3 tools/check_grunt_constructor_capture.py
grunt-constructor-faults: $(BUILD)/grunt.native.inc $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	python3 tools/check_grunt_constructor_faults.py --build $(BUILD)
test: grunt-constructor-capture grunt-constructor-faults
.PHONY: grunt-constructor-capture grunt-constructor-faults

all: $(BUILD)/mystery_avarice_test
$(BUILD)/mystery_avarice_test: tests/mystery_avarice_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: avarice-host-test
avarice-host-test: $(BUILD)/mystery_avarice_test
	$(BUILD)/mystery_avarice_test
.PHONY: avarice-host-test

all: $(BUILD)/mystery_winstrate_test
$(BUILD)/mystery_winstrate_test: tests/mystery_winstrate_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: winstrate-host-test
winstrate-host-test: $(BUILD)/mystery_winstrate_test
	$(BUILD)/mystery_winstrate_test
.PHONY: winstrate-host-test
all: $(BUILD)/mystery_safari_test
$(BUILD)/mystery_safari_test: tests/mystery_safari_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: safari-host-test
safari-host-test: $(BUILD)/mystery_safari_test
	$(BUILD)/mystery_safari_test
.PHONY: safari-host-test

all: $(BUILD)/mystery_weird_test
$(BUILD)/mystery_weird_test: tests/mystery_weird_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: weird-host-test
weird-host-test: $(BUILD)/mystery_weird_test
	$(BUILD)/mystery_weird_test
.PHONY: weird-host-test
all: $(BUILD)/debug_force_mystery_test
$(BUILD)/debug_force_mystery_test: tests/debug_force_mystery_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: debug-force-mystery-test
debug-force-mystery-test: $(BUILD)/debug_force_mystery_test
	$(BUILD)/debug_force_mystery_test
.PHONY: debug-force-mystery-test
# an encounter's one save, at its first question: the host test (every upstream encounter the fixed run can be given) and the soak (a save and a load at every
# encounter's question over whole runs, forced one type at a time: the digests with and without the round trips must be the same, and the question must have been saved)
all: $(BUILD)/mystery_save_test
$(BUILD)/mystery_save_test: tests/mystery_save_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/mystery_save_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB) -lm -o $@
test: mystery-save-test
mystery-save-test: $(BUILD)/mystery_save_test
	$(BUILD)/mystery_save_test
test: me-save-soak
ME_SOAK_TYPES ?= 31
ME_SOAK_RUNS ?= 12
ME_SOAK_MIN ?= 300
me-save-soak: $(BUILD)/gcplay
	@fail=0; total=0; for t in $$(seq 0 $$(( $(ME_SOAK_TYPES) - 1 ))); do \
	  a=$$($(BUILD)/gcplay --auto $(ME_SOAK_RUNS) --jobs 8 --force-mystery $$t | grep -E "digest|STUCK|CRASH|TIMEOUT"); \
	  c=$$($(BUILD)/gcplay --auto $(ME_SOAK_RUNS) --jobs 8 --save-test --force-mystery $$t); \
	  b=$$(echo "$$c" | grep -E "digest|STUCK|CRASH|TIMEOUT"); \
	  n=$$(echo "$$c" | grep -o "[0-9]* of them" | cut -d' ' -f1); \
	  [ "$$a" = "$$b" ] || { echo "encounter $$t: the runs changed with a save and a load at its question"; echo "$$a"; echo "$$b"; fail=1; }; \
	  echo "$$a" | grep -q "STUCK\|CRASH\|TIMEOUT" && { echo "encounter $$t: a run got stuck"; fail=1; }; \
	  total=$$(( total + n )); done; \
	  echo "encounter-question saves: $$total over $(ME_SOAK_TYPES) encounters x $(ME_SOAK_RUNS) runs"; \
	  [ $$fail = 0 ] && [ $$total -ge $(ME_SOAK_MIN) ]
.PHONY: mystery-save-test me-save-soak
all: $(BUILD)/mystery_clown_test
$(BUILD)/mystery_clown_test: tests/mystery_clown_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: clown-host-test
clown-host-test: $(BUILD)/mystery_clown_test
	$(BUILD)/mystery_clown_test
.PHONY: clown-host-test
all: $(BUILD)/mystery_trtest_test
$(BUILD)/mystery_trtest_test: tests/mystery_trtest_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: trtest-host-test
trtest-host-test: $(BUILD)/mystery_trtest_test
	$(BUILD)/mystery_trtest_test
.PHONY: trtest-host-test
all: $(BUILD)/daily_start_diff_test
$(BUILD)/daily_start_diff_test: tests/daily_start_diff_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
all: $(BUILD)/daily_start_host_test
$(BUILD)/daily_start_host_test: tests/daily_start_host_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: daily-start-host-test
daily-start-host-test: $(BUILD)/daily_start_host_test
	$(BUILD)/daily_start_host_test
.PHONY: daily-start-host-test
all: $(BUILD)/dex_level_moves_test
$(BUILD)/dex_level_moves_test: tests/dex_level_moves_test.c $(BUILD)/libgc.a $(REWARD_LIB) $(AI_LIB) $(RUN_LIB) $(CORE_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
test: dex-level-moves-host-test
dex-level-moves-host-test: $(BUILD)/dex_level_moves_test
	$(BUILD)/dex_level_moves_test
.PHONY: dex-level-moves-host-test
