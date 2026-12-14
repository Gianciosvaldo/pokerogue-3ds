/*
 * bgmtest: the music chooser (game/source/bgm_choose.c) against what upstream's own Battle.getBgmOverride answered
 * (bgm_expected.c, dumped by game/tools/dump-bgm.test.ts from the pinned upstream 8555c08):
 *   - every wave of a Classic run (a wild Magikarp),
 *   - every species and form, both music preferences, in the End and away from it, at wave 100 and at the final wave,
 *   - every trainer type, variant and preference before and after the battle starts,
 *   - a mystery encounter in its default mode,
 * and the parts that are not upstream's answers to a question: the biome music, the trainer victory music, the title date.
 * Every track the chooser can name is also checked against the pack's track list when BGM_TRACKS names a file with one track
 * per line (the 178 names in bgm.pak: `git ls-tree` of the assets pin's audio/bgm, without the extension).
 *
 * Then the player (bgm_player.c) and the scene calls (bgm.c) over a fake DSP (snd_fake.c): a track plays once however often it is asked
 * for, a fade ends in silence and is cancelled by asking for the track again, a track the pack lacks leaves silence, a wave, a trainer
 * (encounter music, battle music at its first send-out, victory music) and the end of a run play and change what upstream's would.
 *
 *   make bgmtest && build/bgmtest [BGM_TRACKS=file]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "bgm.h"
#include "bgm_choose.h"
#include "bgm_expected.h"
#include "game_settings.h"
#include "gm_enum_names.h"
#include "pr_data.h"
#include "pr_enums.h"
#include "snd_fake.h"

static int checks, fails;
static char (*tracks)[80];
static int n_tracks;

#define CHECK(cond, ...)              \
  do {                                \
    checks++;                         \
    if (!(cond)) {                    \
      if (fails++ < 40) {             \
        printf("FAIL: " __VA_ARGS__); \
        printf("\n");                 \
      }                               \
    }                                 \
  } while (0)

static const char* show(const char* s) { return s ? s : "(none)"; }
static bool only_a(const char* key) { return !strcmp(key, "audio/bgm/a"); }

/* the project's own tracks: the JoJo trainer on screen (bgm_set_foe_source), and which "custom/..." tracks the pack has (the rest of the pack is whole) */
static const char* test_foe;
static const char* foe_of(const gc_run* run) {
  (void)run;
  return test_foe;
}
static const char* custom_in_pack[4];
static bool has_custom(const char* key) {
  if (strncmp(key, "audio/bgm/custom/", 17)) return true;
  for (int i = 0; i < 4; i++)
    if (custom_in_pack[i] && !strcmp(key + 17, custom_in_pack[i])) return true;
  return false;
}
static bool same(const char* a, const char* b) { return (!a && !b) || (a && b && !strcmp(a, b)); }

/* every name the chooser returns is a track of the pack (when a track list was given) */
static int named_seen, player_checks, scene_checks;
static void note(const char* name) {
  if (!name) return;
  named_seen++;
  if (!n_tracks) return;
  for (int i = 0; i < n_tracks; i++)
    if (!strcmp(tracks[i], name)) return;
  CHECK(0, "track \"%s\" is not in the pack's track list", name);
}

static bgm_scene wild(int wave, int biome, bool all_gens, bool final_boss, int species, int form) {
  bgm_scene s;
  memset(&s, 0, sizeof s);
  s.wave = wave;
  s.biome = biome;
  s.battle_type = BATTLE_TYPE_WILD;
  s.all_gens = all_gens;
  s.final_boss = final_boss;
  s.trainer_type = -1;
  s.enemy[0].species = (uint16_t)species;
  s.enemy[0].form = (uint8_t)form;
  s.n_enemy = 1;
  return s;
}

static void load_tracks(const char* path) {
  FILE* f = fopen(path, "r");
  if (!f) {
    printf("cannot read the track list %s\n", path);
    exit(2);
  }
  tracks = calloc(400, sizeof *tracks);
  char line[80];
  while (n_tracks < 400 && fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = 0;
    if (line[0]) snprintf(tracks[n_tracks++], sizeof tracks[0], "%s", line);
  }
  fclose(f);
}

int main(int argc, char** argv) {
  const char* list = getenv("BGM_TRACKS");
  for (int i = 1; i < argc; i++)
    if (!strncmp(argv[i], "BGM_TRACKS=", 11)) list = argv[i] + 11;
  if (list && *list) load_tracks(list);
  char buf[BGM_NAME_LEN];

  /* ---- every wave of a Classic run */
  for (int w = 0; w <= 200; w++) {
    const bgm_scene s = wild(w, BIOME_ID_PLAINS, true, w == 200, 129, 0);
    const char* got = bgm_battle_override(&s, buf);
    CHECK(same(got, bgm_expected_wave[w]), "wave %d: got %s, upstream %s", w, show(got), show(bgm_expected_wave[w]));
    note(got);
  }

  /* ---- every species and form, in the same order the dump made them: the table is walked, so a case the chooser has no
   * species or form for is a leftover, and a combination with no case must answer "no override" */
  int cur = 0, cur_final = 0, combos = 0;
  for (int i = 0; i < PR_SPECIES_COUNT; i++) {
    const pr_species* sp = &pr_species_table[i];
    const int nforms = sp->nforms > 0 ? sp->nforms : 1;
    for (int f = 0; f < nforms; f++) {
      for (int all = 0; all < 2; all++)
        for (int end = 0; end < 2; end++) {
          const bgm_scene s = wild(100, end ? BIOME_ID_END : BIOME_ID_PLAINS, all, false, sp->id, f);
          const char* got = bgm_battle_override(&s, buf);
          const char* want = NULL;
          if (cur < bgm_expected_wild_count) {
            const bgm_wild_case* c = &bgm_expected_wild[cur];
            if (c->species == sp->id && c->form == f && c->all_gens == all && c->end_biome == end) {
              want = c->expect;
              cur++;
            }
          }
          CHECK(same(got, want), "species %d form %d all_gens %d end %d: got %s, upstream %s", sp->id, f, all, end, show(got), show(want));
          note(got);
          combos++;
        }
      const bgm_scene fin = wild(200, BIOME_ID_END, true, true, sp->id, f);
      const char* got = bgm_battle_override(&fin, buf);
      const char* want = "battle_final_encounter";
      if (cur_final < bgm_expected_final_count) {
        const bgm_wild_case* c = &bgm_expected_final[cur_final];
        if (c->species == sp->id && c->form == f) {
          want = c->expect;
          cur_final++;
        }
      }
      CHECK(same(got, want), "final boss, species %d form %d: got %s, upstream %s", sp->id, f, show(got), show(want));
      note(got);
    }
  }
  CHECK(cur == bgm_expected_wild_count, "%d of upstream's %d wild cases name a species or form the chooser's table does not have",
        bgm_expected_wild_count - cur, bgm_expected_wild_count);
  CHECK(cur_final == bgm_expected_final_count, "%d of upstream's %d final boss cases were not reached",
        bgm_expected_final_count - cur_final, bgm_expected_final_count);

  /* ---- trainers */
  CHECK(gm_trainer_bgm_count > 200, "the trainer table has %d rows", gm_trainer_bgm_count);
  int trainer_cases = 0;
  for (int i = 0; i < gm_trainer_bgm_count; i++) {
    const gm_trainer_bgm* t = &gm_trainer_bgms[i];
    for (int v = 0; v < 3; v++)
      for (int all = 0; all < 2; all++)
        for (int started = 0; started < 2; started++) {
          bgm_scene s;
          memset(&s, 0, sizeof s);
          s.wave = 50;
          s.biome = BIOME_ID_PLAINS;
          s.battle_type = BATTLE_TYPE_TRAINER;
          s.trainer_type = t->trainer_type;
          s.trainer_variant = v;
          s.started = started;
          s.all_gens = all;
          const char* got = bgm_battle_override(&s, buf);
          const char* want = bgm_expected_trainer[i][v * 4 + all * 2 + started];
          CHECK(same(got, want), "trainer %d variant %d all_gens %d started %d: got %s, upstream %s", t->trainer_type, v, all, started,
                show(got), show(want));
          note(got);
          trainer_cases++;
        }
    note(t->victory);
    note(bgm_trainer_victory(t->trainer_type));
  }

  /* ---- a mystery encounter in its default mode */
  {
    bgm_scene s = wild(30, BIOME_ID_PLAINS, true, false, 129, 0);
    s.battle_type = BATTLE_TYPE_MYSTERY_ENCOUNTER;
    s.me_default = true;
    const char* got = bgm_battle_override(&s, buf);
    CHECK(same(got, bgm_expected_me_default), "mystery encounter: got %s, upstream %s", show(got), show(bgm_expected_me_default));
  }

  /* ---- the biome music is the lower-case biome name, for every biome the game has */
  int biomes = 0;
  for (int b = 0; b < 100; b++) {
    const char* name = gm_enum_name(GM_E_BIOME_ID, b);
    if (!name) continue;
    char want[64];
    for (int k = 0; (want[k] = (char)(name[k] >= 'A' && name[k] <= 'Z' ? name[k] + 32 : name[k])); k++) {
    }
    const char* got = bgm_arena_track(b, buf);
    CHECK(!strcmp(got, want), "biome %d: got %s, want %s", b, got, want);
    note(got);
    biomes++;
  }
  CHECK(biomes == 35, "%d biomes", biomes);
  /* a scene with no override plays the biome's music; an override wins */
  {
    const bgm_scene plain = wild(30, BIOME_ID_FOREST, true, false, 129, 0);
    CHECK(!strcmp(bgm_scene_track(&plain, buf), "forest"), "wave 30 in the forest plays %s", bgm_scene_track(&plain, buf));
    const bgm_scene early = wild(3, BIOME_ID_FOREST, true, false, 129, 0);
    CHECK(!strcmp(bgm_scene_track(&early, buf), "battle_wild"), "wave 3 plays %s", bgm_scene_track(&early, buf));
    const bgm_scene bad = wild(30, 77, true, false, 129, 0);
    CHECK(!strcmp(bgm_scene_track(&bad, buf), "plains"), "an unknown biome plays %s", bgm_scene_track(&bad, buf));
  }

  /* ---- the title music: src/phases/title-phase.ts:42, now.getMonth() === 11 || (getMonth() === 0 && getDate() <= 15) */
  for (int m = 0; m < 12; m++)
    for (int d = 1; d <= 31; d++) {
      const char* want = (m == 11 || (m == 0 && d <= 15)) ? "winter_title" : "title";
      CHECK(!strcmp(bgm_title_track(m, d), want), "title music on %d/%d is %s", m + 1, d, bgm_title_track(m, d));
    }
  note("title");
  note("winter_title");
  note("menu");

  /* ---- Football Playoffs: every track is one a gym leader, Elite Four member, Champion or evil team trainer fights to (so the pack has it), the
   * seven rounds of any career play seven different ones, and every track gets played by some career */
  {
    const unsigned n = bgm_football_track_count();
    CHECK(n >= 24 && !bgm_football_track_at(n), "football music has %u tracks", n);
    for (unsigned i = 0; i < n; i++) {
      const char* t = bgm_football_track_at(i);
      bool ours = false;
      for (int k = 0; k < gm_trainer_bgm_count && !ours; k++)
        ours = (gm_trainer_bgms[k].battle && !strcmp(gm_trainer_bgms[k].battle, t)) || (gm_trainer_bgms[k].mixed && !strcmp(gm_trainer_bgms[k].mixed, t));
      CHECK(ours, "football track %s is not a trainer's battle music", t);
      CHECK(!strncmp(t, "battle_", 7), "football track %s", t);
      note(t);
    }
    bool played[64] = {false};
    for (unsigned seed = 0; seed < 400; seed++) {
      const char* seen[7];
      for (unsigned round = 1; round <= 7; round++) {
        seen[round - 1] = bgm_football_track(seed * 7717u + 1, round);
        for (unsigned j = 0; j + 1 < round; j++) CHECK(strcmp(seen[j], seen[round - 1]), "seed %u repeats %s", seed, seen[j]);
        for (unsigned i = 0; i < n; i++) if (!strcmp(bgm_football_track_at(i), seen[round - 1])) played[i] = true;
      }
    }
    for (unsigned i = 0; i < n; i++) CHECK(played[i], "football track %s is never played", bgm_football_track_at(i));
  }

  /* ---- the unknown trainer and the default victory music */
  CHECK(bgm_trainer_of(99999) == NULL, "a trainer type that is not in the table was found");
  CHECK(!strcmp(bgm_trainer_victory(99999), "bw/victory_trainer"), "default victory music");

  /* ---- the player, over the fake DSP */
  {
    const int before = checks;
    snd_fake_reset();
    bgm_play("title");
    CHECK(!strcmp(SND.key, "audio/bgm/title") && SND.starts == 1 && !strcmp(bgm_current(), "title") && SND.volume == 1.0f,
          "play: %s, %d starts", SND.key, SND.starts);
    bgm_play("title");
    CHECK(SND.starts == 1, "the track already playing was started again (%d starts)", SND.starts);
    bgm_play("menu");
    CHECK(!strcmp(SND.key, "audio/bgm/menu") && SND.starts == 2 && !strcmp(bgm_current(), "menu"), "switch: %s, %d starts", SND.key,
          SND.starts);
    bgm_stop();
    CHECK(!SND.key[0] && !bgm_current()[0], "stop: %s / %s", SND.key, bgm_current());
    bgm_play("menu");
    bgm_play(NULL);
    CHECK(!SND.key[0] && !bgm_current()[0], "play(NULL) did not stop the music");
    bgm_play("menu");
    bgm_play("");
    CHECK(!SND.key[0] && !bgm_current()[0], "play(\"\") did not stop the music");

    /* the Settings' volumes (game_settings.h): the music plays at Master x Music, a fade is that share of it, and a change while it plays is heard at once */
    {
      gset_set_sound_hook(NULL);
      gset_values v;
      gset_defaults(&v);
      v.master = 5;
      v.music = 4;  /* 0.5 x 0.4 = 0.2 */
      gset_set(&v);
      snd_fake_reset();
      bgm_play("a");
      CHECK(SND.volume > 0.199f && SND.volume < 0.201f, "play at Master 5 x Music 4: volume %f", SND.volume);
      bgm_fade_out(100);
      bgm_tick(50);
      CHECK(SND.volume > 0.099f && SND.volume < 0.101f, "half way through a fade at gain 0.2: volume %f", SND.volume);
      bgm_refresh_volume();
      CHECK(SND.volume > 0.099f && SND.volume < 0.101f, "refresh during a fade changed its share: volume %f", SND.volume);
      v.music = 10;  /* 0.5 */
      gset_set(&v);
      bgm_refresh_volume();
      CHECK(SND.volume > 0.249f && SND.volume < 0.251f, "refresh at gain 0.5 half way through a fade: volume %f", SND.volume);
      bgm_play("a");  /* asked for again while it fades: it stays, at the full gain */
      CHECK(SND.volume > 0.499f && SND.volume < 0.501f, "the fading track asked for again: volume %f", SND.volume);
      bgm_refresh_volume();
      CHECK(SND.volume > 0.499f && SND.volume < 0.501f, "refresh with no fade: volume %f", SND.volume);
      v.music = 0;
      gset_set(&v);
      bgm_refresh_volume();
      CHECK(SND.volume == 0.0f && !strcmp(bgm_current(), "a"), "Music 0: volume %f, track %s", SND.volume, bgm_current());
      bgm_stop();
      CHECK(SND.volume == 0.0f, "the volume after a stop at Music 0: %f", SND.volume);
      /* a quarter of the way through a fade (the share is not symmetric as at half way): the refresh keeps it */
      v.master = 5;
      v.music = 10;
      gset_set(&v);
      bgm_play("c");
      bgm_fade_out(100);
      bgm_tick(25);
      CHECK(SND.volume > 0.374f && SND.volume < 0.376f, "a quarter of the way through a fade at gain 0.5: volume %f", SND.volume);
      v.music = 6;   /* 0.5 x 0.6 = 0.3 */
      gset_set(&v);
      bgm_refresh_volume();
      CHECK(SND.volume > 0.224f && SND.volume < 0.226f, "refreshed a quarter of the way through a fade at gain 0.3: volume %f", SND.volume);
      bgm_stop();
      v.music = 10;
      v.master = 10;
      gset_set(&v);
      bgm_play("b");
      CHECK(SND.volume == 1.0f, "default volumes: %f", SND.volume);
      bgm_stop();
    }

    /* a fade: the volume falls linearly, then the track is dropped and the volume is back for the next one */
    bgm_play("a");
    bgm_fade_out(100);
    bgm_tick(50);
    CHECK(SND.key[0] && SND.volume > 0.49f && SND.volume < 0.51f, "half way through a fade the volume is %f", SND.volume);
    bgm_tick(60);
    CHECK(!SND.key[0] && !bgm_current()[0] && SND.volume == 1.0f, "after a fade: %s, volume %f", SND.key, SND.volume);
    bgm_tick(1000);
    bgm_play("a");
    bgm_tick(1000);
    CHECK(!strcmp(bgm_current(), "a"), "a track started after a fade was cut by it");
    /* a fade with nothing playing does nothing, and does not cut what starts next */
    bgm_stop();
    bgm_fade_out(100);
    bgm_play("a");
    bgm_tick(1000);
    CHECK(!strcmp(bgm_current(), "a"), "a fade asked while silent cut the next track");
    /* asking for the track that is fading out keeps it, at full volume */
    bgm_fade_out(100);
    bgm_tick(50);
    bgm_play("a");
    CHECK(SND.volume == 1.0f && !strcmp(bgm_current(), "a"), "asking for the fading track: volume %f", SND.volume);
    bgm_tick(1000);
    CHECK(!strcmp(bgm_current(), "a") && SND.key[0], "the fade went on after the track was asked for again");
    /* a different track while one fades: the new one plays at full volume and nothing cuts it */
    bgm_fade_out(100);
    bgm_tick(50);
    bgm_play("b");
    CHECK(!strcmp(SND.key, "audio/bgm/b") && SND.volume == 1.0f, "a new track over a fade: %s, volume %f", SND.key, SND.volume);
    bgm_tick(1000);
    CHECK(!strcmp(bgm_current(), "b") && SND.key[0], "the old fade cut the new track");
    bgm_fade_out(0);
    CHECK(!SND.key[0] && !bgm_current()[0], "a fade of 0 ms did not stop the music");
    /* bgm_play_faded (AudioManager.playBgm(name, true) with fadeDuration 500): the old track fades, the new one starts 750 ms after the call */
    {
      snd_fake_reset();
      bgm_stop();
      bgm_play("a");
      const int starts = SND.starts;
      bgm_play_faded("b", 500, 750);
      CHECK(!strcmp(bgm_current(), "a") && SND.starts == starts, "faded play: the new track started at once");
      bgm_tick(250);
      CHECK(!strcmp(bgm_current(), "a") && SND.volume > 0.49f && SND.volume < 0.51f, "faded play: half way the volume is %f", SND.volume);
      bgm_tick(300);
      CHECK(!SND.key[0] && !bgm_current()[0], "faded play: the old track is not gone after 550 ms (%s)", SND.key);
      bgm_tick(150);
      CHECK(!SND.key[0], "faded play: the new track started at 700 ms (%s)", SND.key);
      bgm_tick(100);
      CHECK(!strcmp(SND.key, "audio/bgm/b") && !strcmp(bgm_current(), "b") && SND.volume == 1.0f && SND.starts == starts + 1,
            "faded play: after 800 ms %s, volume %f, %d starts", SND.key, SND.volume, SND.starts);
      /* the track playing: nothing, however often it is asked */
      bgm_play_faded("b", 500, 750);
      bgm_tick(2000);
      CHECK(!strcmp(bgm_current(), "b") && SND.volume == 1.0f && SND.starts == starts + 1, "faded play of the playing track restarted it");
      /* silence: it starts at once (previous?.isPlaying is false) */
      bgm_stop();
      bgm_play_faded("c", 500, 750);
      CHECK(!strcmp(bgm_current(), "c"), "faded play from silence did not start at once");
      /* asked twice during the wait: the fade is not started over */
      bgm_play_faded("d", 500, 750);
      bgm_tick(300);
      bgm_play_faded("d", 500, 750);
      bgm_tick(260);
      CHECK(!SND.key[0], "faded play asked twice: the fade began again (%s)", SND.key);
      bgm_tick(300);
      CHECK(!strcmp(bgm_current(), "d"), "faded play asked twice: never arrived");
      /* another scene's music during the wait wins, and a fade of its own drops the waiting track */
      bgm_play_faded("e", 500, 750);
      bgm_tick(100);
      bgm_play("f");
      bgm_tick(2000);
      CHECK(!strcmp(bgm_current(), "f"), "faded play: the waiting track overrode the scene's (%s)", bgm_current());
      bgm_play_faded("g", 500, 750);
      bgm_tick(100);
      bgm_fade_out(100);
      bgm_tick(2000);
      CHECK(!bgm_current()[0] && !SND.key[0], "faded play: the waiting track started after a fade of its own (%s)", bgm_current());
    }
    /* the encounters that start a track when their visuals begin (the four upstream files), 500 ms fade, 750 ms wait */
    CHECK(!strcmp(bgm_mystery_track(GC_ME_WEIRD_DREAM, true), "mystery_encounter_weird_dream"), "Weird Dream's track");
    CHECK(!strcmp(bgm_mystery_track(GC_ME_DELIBIRDY, true), "mystery_encounter_delibirdy"), "Delibirdy-y's track");
    CHECK(!strcmp(bgm_mystery_track(GC_ME_FUN_AND_GAMES, true), "mystery_encounter_fun_and_games"), "Fun and Games' track");
    CHECK(!strcmp(bgm_mystery_track(GC_ME_GLOBAL_TRADE_SYSTEM, true), "mystery_encounter_gen_6_gts"), "the GTS track with every generation");
    CHECK(!strcmp(bgm_mystery_track(GC_ME_GLOBAL_TRADE_SYSTEM, false), "mystery_encounter_gen_5_gts"), "the GTS track of generation 5");
    for (int t = 0; t < GC_ME_COUNT; t++)
      if (t != GC_ME_WEIRD_DREAM && t != GC_ME_DELIBIRDY && t != GC_ME_FUN_AND_GAMES && t != GC_ME_GLOBAL_TRADE_SYSTEM)
        CHECK(bgm_mystery_track(t, true) == NULL, "encounter %d starts a track upstream does not", t);
    CHECK(bgm_mystery_track(-1, true) == NULL && bgm_mystery_track(GC_ME_COUNT, true) == NULL, "out of range types");
    {
      snd_fake_reset();
      bgm_stop();
      bgm_play("plains");
      bgm_on_mystery(GC_ME_SHADY_VITAMIN_DEALER);
      bgm_tick(2000);
      CHECK(!strcmp(bgm_current(), "plains"), "an encounter with no track changed the music (%s)", bgm_current());
      bgm_on_mystery(GC_ME_WEIRD_DREAM);
      bgm_tick(800);
      CHECK(!strcmp(bgm_current(), "mystery_encounter_weird_dream"), "Weird Dream's music after its fade (%s)", bgm_current());
    }
    /* a track the pack lacks: silence (the old track is gone too), and the next track that exists plays */
    snd_fake_reset();
    {
      SND.has = only_a;
      bgm_stop();
      bgm_play("a");
      bgm_play("missing");
      CHECK(!SND.key[0] && !bgm_current()[0] && SND.refused == 1, "a missing track left %s / %s (%d refused)", SND.key, bgm_current(),
            SND.refused);
      bgm_play("a");
      CHECK(!strcmp(SND.key, "audio/bgm/a"), "a track after a missing one did not play");
      SND.has = NULL;
    }
    /* no DSP: nothing plays and nothing is remembered, so the call is made again when it comes back */
    snd_fake_reset();
    bgm_stop();
    SND.ready = false;
    bgm_play("a");
    CHECK(!SND.key[0] && !bgm_current()[0] && !SND.starts, "music without a DSP: %s / %s", SND.key, bgm_current());
    SND.ready = true;
    bgm_play("a");
    CHECK(!strcmp(SND.key, "audio/bgm/a"), "music did not play once the DSP was ready");
    bgm_stop();
    player_checks = checks - before;
  }

  /* ---- the scene calls, over the same fake DSP and a run built by hand */
  {
    const int before = checks;
    static gc_run R;
    memset(&R, 0, sizeof R);
    R.run.mode = GAME_MODES_CLASSIC;
    R.trainer_type = -1;
    snd_fake_reset();
    bgm_stop();

    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    bgm_on_title();
    CHECK(!strcmp(bgm_current(), bgm_title_track(tm.tm_mon, tm.tm_mday)), "title music %s on %d/%d", bgm_current(), tm.tm_mon + 1,
          tm.tm_mday);
    bgm_on_starter_select();
    CHECK(!strcmp(bgm_current(), "menu"), "starter select music %s", bgm_current());
    /* a football match swaps in its battle music, once; the title music comes back after it */
    bgm_on_football_match(7, 3);
    CHECK(!strcmp(bgm_current(), bgm_football_track(7, 3)) && !strncmp(bgm_current(), "battle_", 7), "football music %s", bgm_current());
    bgm_on_football_match(7, 4);
    CHECK(!strcmp(bgm_current(), bgm_football_track(7, 4)), "next round's football music %s", bgm_current());
    bgm_on_title();
    CHECK(!strcmp(bgm_current(), bgm_title_track(tm.tm_mon, tm.tm_mday)), "title music after football %s", bgm_current());
    bgm_on_starter_select();

    /* a wild wave 3 in the plains: the menu music fades with the screen, the wave's music starts at black */
    R.battle_type = BATTLE_TYPE_WILD;
    R.n_enemy = 1;
    R.enemy[0].b.species = 129;
    bgm_on_wave_coming(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_tick(300);
    CHECK(!bgm_current()[0], "the old music did not fade out before the new wave (%s)", bgm_current());
    bgm_on_wave(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    CHECK(!strcmp(bgm_current(), "battle_wild"), "wave 3: %s", bgm_current());
    /* wave 4 is the same music: not restarted, not faded */
    int starts = SND.starts;
    bgm_on_wave_coming(&R, 4, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_tick(1000);
    bgm_on_wave(&R, 4, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    CHECK(SND.starts == starts && !strcmp(bgm_current(), "battle_wild") && SND.key[0], "wave 4 restarted or cut the music");
    /* wave 5 is the biome's */
    bgm_on_wave_coming(&R, 5, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_tick(300);
    bgm_on_wave(&R, 5, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    CHECK(!strcmp(bgm_current(), "plains"), "wave 5: %s", bgm_current());
    /* the next wave in the same biome: the same music, uninterrupted */
    starts = SND.starts;
    bgm_on_wave_coming(&R, 6, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_tick(1000);
    bgm_on_wave(&R, 6, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    CHECK(SND.starts == starts && !strcmp(bgm_current(), "plains") && SND.key[0], "wave 6 restarted or cut the biome's music");
    /* a trainer's first send-out is only the first, and a wild Pokemon's is none */
    bgm_on_foe_sent_out(&R);
    CHECK(SND.starts == starts, "a wild battle's send-out changed the music");

    /* a trainer with encounter music (and the dialogue it needs): the encounter music, then the battle music at its first send-out */
    const gm_trainer_bgm* enc = NULL;
    const gm_trainer_bgm* plain = NULL;
    for (int i = 0; i < gm_trainer_bgm_count; i++) {
      const gm_trainer_bgm* t = &gm_trainer_bgms[i];
      if (!enc && t->has_encounter && (t->has_messages & 1) && t->encounter[0] && t->mixed) enc = t;
      if (!plain && !t->has_encounter && t->mixed) plain = t;
    }
    CHECK(enc && plain, "no trainer with / without encounter music in the table");
    if (enc && plain) {
      R.battle_type = BATTLE_TYPE_TRAINER;
      R.trainer_type = enc->trainer_type;
      R.trainer_variant = 0;
      R.n_enemy = 2;
      R.enemy[0].b.species = 25;
      R.enemy[1].b.species = 26;
      bgm_on_wave_coming(&R, 10, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
      bgm_tick(300);
      bgm_on_wave(&R, 10, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
      char want[BGM_NAME_LEN];
      snprintf(want, sizeof want, "encounter_%s", enc->encounter[0]); /* Battle.getBgmOverride: `encounter_${getEncounterBgm()}` */
      CHECK(!strcmp(bgm_current(), want), "trainer %d's encounter music: %s, upstream %s", enc->trainer_type, bgm_current(), want);
      bgm_on_foe_sent_out(&R);
      CHECK(!strcmp(bgm_current(), enc->mixed), "trainer %d's battle music: %s, upstream %s", enc->trainer_type, bgm_current(),
            show(enc->mixed));
      starts = SND.starts;
      bgm_on_foe_sent_out(&R); /* its second Pokemon */
      CHECK(SND.starts == starts, "the trainer's second Pokemon restarted the music");
      bgm_on_trainer_defeated(R.trainer_type, false);
      CHECK(!strcmp(bgm_current(), bgm_trainer_victory(enc->trainer_type)), "victory music %s, want %s", bgm_current(),
            bgm_trainer_victory(enc->trainer_type));

      /* a trainer with no encounter music: the battle music from the start, and the send-out changes nothing */
      R.trainer_type = plain->trainer_type;
      bgm_on_wave_coming(&R, 20, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
      bgm_tick(300);
      bgm_on_wave(&R, 20, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
      CHECK(!strcmp(bgm_current(), plain->mixed), "trainer %d's battle music: %s, upstream %s", plain->trainer_type, bgm_current(),
            show(plain->mixed));
      starts = SND.starts;
      bgm_on_foe_sent_out(&R);
      CHECK(SND.starts == starts, "the send-out restarted the music of a trainer with no encounter music");

      /* the JoJo themes (the builder's extra-audio folder, "custom/<id>") */
      bgm_set_foe_source(foe_of);
      SND.has = has_custom;
      R.trainer_type = enc->trainer_type;
      char want2[BGM_NAME_LEN];
      snprintf(want2, sizeof want2, "encounter_%s", enc->encounter[0]);
      struct { const char *foe, *pack0, *pack1, *want; } theme[] = {
          {"jotaro", "jotaro", NULL, "custom/jotaro"},           /* his own track, from the wave's start to its end */
          {"jotaro", NULL, NULL, want2},                         /* no track in the pack: the class's encounter music as always */
          {"jotaro", "dio", "pillar_men", want2},                /* other characters' tracks, and the Pillar Men's, are not his */
          {"wamuu", "pillar_men", NULL, "custom/pillar_men"},    /* the three Pillar Men share one */
          {"esidisi", "pillar_men", "esidisi", "custom/esidisi"},/* unless one has a track of his own */
          {"kars", "pillar_men", NULL, "custom/pillar_men"},
          {"wamuu", NULL, NULL, want2},
          {"dioheaven", "dio", NULL, "custom/dio"},             /* DIO Over Heaven plays DIO's (lorenzo's spec 2026-11-30) */
          {"dioheaven", "dio", "dioheaven", "custom/dioheaven"},/* unless he has a track of his own */
          {"dioheaven", NULL, NULL, want2},
          {"dio", "dioheaven", NULL, want2},                     /* and DIO never plays his */
          {"akira", NULL, NULL, "battle_star_boss"},             /* Akira plays the game's Team Star boss music (lorenzo 2026-12-02) */
          {"akira", "akira", NULL, "custom/akira"},              /* unless he has a track of his own */
          {"jotaro", "akira", NULL, want2},                      /* and nobody else plays it */
          {NULL, "jotaro", "pillar_men", want2},                 /* not a JoJo battle: tracks in the pack change nothing */
      };
      for (unsigned i = 0; i < sizeof theme / sizeof *theme; i++) {
        test_foe = theme[i].foe;
        custom_in_pack[0] = theme[i].pack0;
        custom_in_pack[1] = theme[i].pack1;
        bgm_stop();
        bgm_on_wave_coming(&R, 30, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
        bgm_tick(300);
        bgm_on_wave(&R, 30, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
        CHECK(!strcmp(bgm_current(), theme[i].want), "theme case %u (%s): %s, want %s", i, show(theme[i].foe), bgm_current(), theme[i].want);
        starts = SND.starts;
        bgm_on_foe_sent_out(&R);
        const bool themed = strcmp(theme[i].want, want2) != 0;   /* a character's theme (custom/ or Akira's game track), not the class's music */
        if (themed) CHECK(SND.starts == starts && !strcmp(bgm_current(), theme[i].want), "theme case %u: the send-out changed the theme", i);
        else CHECK(!strcmp(bgm_current(), enc->mixed), "theme case %u: the send-out gave %s", i, bgm_current());
        /* the win (lorenzo 2026-12-01): a character with a theme keeps it playing until the next wave; one without has the class's victory music */
        starts = SND.starts;
        bgm_on_trainer_defeated(R.trainer_type, theme[i].foe != NULL);
        if (themed) CHECK(SND.starts == starts && !strcmp(bgm_current(), theme[i].want), "theme case %u: the win changed the theme to %s", i, bgm_current());
        else CHECK(!strcmp(bgm_current(), bgm_trainer_victory(enc->trainer_type)), "theme case %u: victory music %s", i, bgm_current());
      }
      /* a custom team on a rival wave (DIO Over Heaven, wave 195) with no theme in the pack: the rival's victory music is TrainerConfig's default,
       * the ordinary trainer one, not a track of Ivy's (lorenzo 2026-12-01: no Ivy music) */
      custom_in_pack[0] = custom_in_pack[1] = NULL;
      bgm_on_trainer_defeated(TRAINER_TYPE_RIVAL_6, true);
      CHECK(!strcmp(bgm_current(), "bw/victory_trainer"), "a custom team on a rival wave: victory music %s, want bw/victory_trainer", bgm_current());
      /* the second wave of the same character does not fade or restart the theme */
      test_foe = "jotaro";
      custom_in_pack[0] = "jotaro";
      custom_in_pack[1] = NULL;
      bgm_stop();
      bgm_on_wave_coming(&R, 30, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
      bgm_tick(300);
      bgm_on_wave(&R, 30, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
      starts = SND.starts;
      bgm_on_wave_coming(&R, 30, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
      bgm_tick(300);
      CHECK(SND.starts == starts && SND.volume == 1.0f && !strcmp(bgm_current(), "custom/jotaro"), "the theme faded when asked for again");

      /* a Bizarre run's gym wave (lorenzo 2026-11-30): a character on a gym leader's wave keeps his theme, from the wave's start through the
       * send-out (the trainer type stays the gym leader's, whose class has its own gym music) */
      {
        const int ordinary_type = R.trainer_type;
        R.trainer_type = TRAINER_TYPE_BROCK;
        test_foe = "giorno";
        custom_in_pack[0] = "giorno";
        custom_in_pack[1] = NULL;
        bgm_stop();
        bgm_on_wave_coming(&R, 20, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
        bgm_tick(300);
        bgm_on_wave(&R, 20, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
        CHECK(!strcmp(bgm_current(), "custom/giorno"), "a character on a gym wave plays %s, want custom/giorno", bgm_current());
        starts = SND.starts;
        bgm_on_foe_sent_out(&R);
        CHECK(SND.starts == starts && !strcmp(bgm_current(), "custom/giorno"), "the gym wave's send-out changed the theme to %s", bgm_current());
        test_foe = NULL;
        bgm_stop();
        bgm_on_wave(&R, 20, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
        bgm_on_foe_sent_out(&R);
        CHECK(strncmp(bgm_current(), "custom/", 7), "the gym leader himself plays his class's music, not %s", bgm_current());
        R.trainer_type = ordinary_type;
      }

      /* the Pillar Men encounter (the offer screen), with and without the track */
      custom_in_pack[0] = "pillar_men";
      bgm_play("a");
      bgm_on_mystery(GC_ME_PILLAR_MEN);
      bgm_tick(300);
      bgm_tick(600);
      CHECK(!strcmp(bgm_current(), "custom/pillar_men"), "the Pillar Men offer plays %s", bgm_current());
      custom_in_pack[0] = NULL;
      bgm_play("a");
      bgm_on_mystery(GC_ME_PILLAR_MEN);
      bgm_tick(900);
      CHECK(!strcmp(bgm_current(), "a"), "the Pillar Men offer without a track changed the music to %s", bgm_current());

      bgm_set_foe_source(NULL);
      SND.has = NULL;
      test_foe = NULL;
      custom_in_pack[0] = custom_in_pack[1] = NULL;
    }

    /* the Classic final boss */
    R.battle_type = BATTLE_TYPE_WILD;
    R.trainer_type = -1;
    R.n_enemy = 1;
    R.enemy[0].b.species = 129;
    bgm_on_wave_coming(&R, 200, BIOME_ID_END, BATTLE_TYPE_WILD);
    bgm_tick(300);
    bgm_on_wave(&R, 200, BIOME_ID_END, BATTLE_TYPE_WILD);
    CHECK(!strcmp(bgm_current(), "battle_final_encounter"), "wave 200: %s", bgm_current());

    /* the end of a run: 10 s after a win, 5 s after a loss */
    bgm_on_run_end(true);
    bgm_tick(5001);
    CHECK(SND.key[0] && SND.volume > 0.4f && SND.volume < 0.6f, "5 s into the win's fade: volume %f", SND.volume);
    bgm_tick(5000);
    CHECK(!SND.key[0], "the win's fade did not end after 10 s");
    bgm_play("a");
    bgm_on_run_end(false);
    bgm_tick(2500);
    CHECK(SND.key[0] && SND.volume > 0.4f && SND.volume < 0.6f, "2.5 s into the loss's fade: volume %f", SND.volume);
    bgm_tick(2600);
    CHECK(!SND.key[0], "the loss's fade did not end after 5 s");
    scene_checks = checks - before;
  }

  /* ---- the Settings' Enable Audio and Uninterrupted Music (upstream's AudioManager: isAudioEnabled, isBiomeBgmLocked) */
  int audio_checks = 0;
  {
    const int before = checks;
    static gc_run R;
    memset(&R, 0, sizeof R);
    R.run.mode = GAME_MODES_CLASSIC;
    R.trainer_type = -1;
    R.battle_type = BATTLE_TYPE_WILD;
    R.n_enemy = 1;
    R.enemy[0].b.species = 129;
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    gset_values g;
    gset_defaults(&g);
    gset_set(&g);
    snd_fake_reset();
    bgm_stop();
    bgm_on_starter_select();
    bgm_tick(16);

    /* Enable Audio Off: what plays is stopped, nothing is started (not loaded either), and the track the scene wanted comes back when it is On again */
    g.audio = false;
    gset_set(&g);
    bgm_tick(16);
    CHECK(!SND.key[0] && !bgm_current()[0], "Audio Off stops the music (%s)", SND.key);
    int starts = SND.starts;
    bgm_on_title();
    bgm_play("a");
    bgm_play_faded("b", 500, 750);
    bgm_tick(2000);
    CHECK(SND.starts == starts && !SND.key[0] && !bgm_current()[0], "Audio Off: no track is started (%d starts, %s)", SND.starts - starts, SND.key);
    g.audio = true;
    gset_set(&g);
    bgm_tick(16);
    CHECK(!strcmp(bgm_current(), "b") && !strcmp(SND.key, "audio/bgm/b"), "Audio On again: the track the scene last asked for plays (%s)", bgm_current());
    bgm_on_title();
    CHECK(!strcmp(bgm_current(), bgm_title_track(tm.tm_mon, tm.tm_mday)), "and the scenes after it play as ever (%s)", bgm_current());

    /* Uninterrupted Music On: outside a run nothing changes; in a run the biome's track plays whatever the battle is */
    g.uninterrupted_bgm = true;
    gset_set(&g);
    bgm_on_starter_select();
    CHECK(!strcmp(bgm_current(), "menu"), "the lock does not reach the menus (%s)", bgm_current());
    char arena[BGM_NAME_LEN], arena2[BGM_NAME_LEN];
    snprintf(arena, sizeof arena, "%s", bgm_arena_track(BIOME_ID_PLAINS, arena2));
    bgm_on_wave_coming(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_tick(300);
    bgm_on_wave(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    CHECK(!strcmp(bgm_current(), arena) && strcmp(arena, "battle_wild"), "locked, wave 3: the biome's track %s (not the battle's)", bgm_current());
    starts = SND.starts;
    bgm_on_wave_coming(&R, 4, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_tick(1000);
    bgm_on_wave(&R, 4, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    CHECK(SND.starts == starts && !strcmp(bgm_current(), arena) && SND.key[0], "locked, wave 4: the same music, not restarted or cut");
    /* a trainer, his send-out, his defeat, an encounter, the first boss stage: none changes it */
    R.battle_type = BATTLE_TYPE_TRAINER;
    R.trainer_type = 1;
    R.n_enemy = 2;
    bgm_on_wave_coming(&R, 10, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
    bgm_tick(1000);
    bgm_on_wave(&R, 10, BIOME_ID_PLAINS, BATTLE_TYPE_TRAINER);
    bgm_on_foe_sent_out(&R);
    bgm_on_trainer_defeated(R.trainer_type, false);
    bgm_on_mystery(GC_ME_WEIRD_DREAM);
    bgm_on_final_boss_stage_one_down();
    bgm_tick(5000);
    CHECK(SND.starts == starts && !strcmp(bgm_current(), arena) && SND.key[0] && SND.volume > 0.99f, "locked: a trainer, his send-out, his defeat, an encounter and the boss's first stage leave the music alone (%s, volume %f)",
          bgm_current(), SND.volume);
    /* a new biome: the old music goes down with the screen and the new biome's starts */
    R.battle_type = BATTLE_TYPE_WILD;
    R.n_enemy = 1;
    bgm_on_wave_coming(&R, 11, BIOME_ID_CAVE, BATTLE_TYPE_WILD);
    bgm_tick(300);
    CHECK(!bgm_current()[0], "a new biome: the old music faded with the screen (%s)", bgm_current());
    bgm_on_wave(&R, 11, BIOME_ID_CAVE, BATTLE_TYPE_WILD);
    snprintf(arena, sizeof arena, "%s", bgm_arena_track(BIOME_ID_CAVE, arena2));
    CHECK(!strcmp(bgm_current(), arena), "locked, a new biome: its track %s, wanted %s", bgm_current(), arena);
    /* the end of a run is not held back by the lock (fadeOutBgm's force) */
    bgm_on_run_end(false);
    bgm_tick(2500);
    CHECK(SND.key[0] && SND.volume > 0.4f && SND.volume < 0.6f, "the run's end fades the music out despite the lock: volume %f", SND.volume);
    bgm_tick(2600);
    CHECK(!SND.key[0], "and it ends");
    /* the title leaves the lock; the stage-one fade works without it */
    bgm_on_title();
    CHECK(!strcmp(bgm_current(), bgm_title_track(tm.tm_mon, tm.tm_mday)), "the title's music plays with the lock On (%s)", bgm_current());
    g.uninterrupted_bgm = false;
    gset_set(&g);
    bgm_settings_tick();
    R.battle_type = BATTLE_TYPE_WILD;
    bgm_on_wave_coming(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_tick(300);
    bgm_on_wave(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    CHECK(!strcmp(bgm_current(), "battle_wild"), "unlocked again: wave 3 is the battle's (%s)", bgm_current());
    bgm_on_final_boss_stage_one_down();
    bgm_tick(1000);
    CHECK(SND.key[0] && SND.volume > 0.4f && SND.volume < 0.6f, "unlocked: the first boss stage fades the music out over 2 s (volume %f)", SND.volume);
    bgm_tick(1100);
    CHECK(!SND.key[0], "and it ends");
    bgm_on_wave(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    /* the setting changed during a run: the music the scene now allows takes over with a fade (BattleScene.setSetting) */
    g.uninterrupted_bgm = true;
    gset_set(&g);
    bgm_settings_tick();
    bgm_tick(600);
    bgm_tick(300);
    snprintf(arena, sizeof arena, "%s", bgm_arena_track(BIOME_ID_PLAINS, arena2));
    CHECK(!strcmp(bgm_current(), arena), "turned On in a run: the biome's track %s takes over", bgm_current());
    g.uninterrupted_bgm = false;
    gset_set(&g);
    bgm_settings_tick();
    bgm_tick(600);
    bgm_tick(300);
    CHECK(!strcmp(bgm_current(), "battle_wild"), "turned Off in a run: the battle's music comes back (%s)", bgm_current());
    starts = SND.starts;
    bgm_settings_tick();
    bgm_tick(2000);
    CHECK(SND.starts == starts, "nothing happens when the setting did not change");
    bgm_settings_tick();
    bgm_tick(100);
    CHECK(SND.key[0] && SND.volume > 0.99f && !strcmp(bgm_current(), "battle_wild"), "an unchanged setting starts no fade (volume %f)", SND.volume);
    /* a change is a fade (500 ms out, 750 ms before the new one), not a cut */
    g.uninterrupted_bgm = true;
    gset_set(&g);
    bgm_settings_tick();
    bgm_tick(300);
    CHECK(!strcmp(bgm_current(), "battle_wild") && SND.volume < 0.99f && SND.volume > 0.0f, "turned On in a run: 300 ms in the old music still fades (%s, volume %f)", bgm_current(), SND.volume);
    bgm_tick(2000);
    CHECK(!strcmp(bgm_current(), arena), "and then the biome's track plays (%s)", bgm_current());

    /* the title and the starter select are outside a run: the lock does not reach them, and a change of the setting there does nothing */
    bgm_on_title();
    const char* title = bgm_title_track(tm.tm_mon, tm.tm_mday);
    g.uninterrupted_bgm = false;
    gset_set(&g);
    bgm_settings_tick();
    bgm_tick(2500);
    CHECK(!strcmp(bgm_current(), title) && SND.volume > 0.99f, "Uninterrupted Music changed on the title: the title's music stays (%s)", bgm_current());
    g.uninterrupted_bgm = true;
    gset_set(&g);
    bgm_settings_tick();
    bgm_tick(2500);
    CHECK(!strcmp(bgm_current(), title) && SND.volume > 0.99f, "and when turned On there too (%s)", bgm_current());
    const char* me_track = bgm_mystery_track(GC_ME_WEIRD_DREAM, true);
    CHECK(me_track && me_track[0], "the Weird Dream has a track of its own");
    bgm_on_mystery(GC_ME_WEIRD_DREAM);
    bgm_tick(300);
    bgm_tick(1200);
    CHECK(me_track && !strcmp(bgm_current(), me_track), "locked on the title screen: an encounter's music still plays (%s, wanted %s)", bgm_current(), me_track ? me_track : "");
    bgm_on_wave_coming(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_tick(300);
    bgm_on_wave(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_on_starter_select();
    bgm_tick(16);
    bgm_on_mystery(GC_ME_WEIRD_DREAM);
    bgm_tick(300);
    bgm_tick(1200);
    CHECK(me_track && !strcmp(bgm_current(), me_track), "locked after the run was left for the starter select: an encounter's music plays (%s)", bgm_current());

    /* a tick with no change of the setting leaves what the scene put on (an encounter's track over the battle's) alone */
    g.uninterrupted_bgm = false;
    gset_set(&g);
    bgm_settings_tick();
    bgm_on_wave_coming(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_tick(300);
    bgm_on_wave(&R, 3, BIOME_ID_PLAINS, BATTLE_TYPE_WILD);
    bgm_on_mystery(GC_ME_WEIRD_DREAM);
    bgm_tick(300);
    bgm_tick(1200);
    CHECK(me_track && !strcmp(bgm_current(), me_track), "unlocked, an encounter's music plays (%s)", bgm_current());
    bgm_settings_tick();
    bgm_tick(2000);
    CHECK(me_track && !strcmp(bgm_current(), me_track) && SND.volume > 0.99f, "and an unchanged setting does not take it away (%s)", bgm_current());

    /* Audio Off cuts what a scene asks for even before bgm_tick has seen the setting */
    g.uninterrupted_bgm = false;
    gset_set(&g);
    bgm_tick(16);
    bgm_play("a");
    CHECK(SND.key[0], "a track plays before Audio goes Off");
    g.audio = false;
    gset_set(&g);
    bgm_play("x");
    CHECK(!SND.key[0] && !bgm_current()[0], "Audio Off: a scene's call stops the music at once (%s)", SND.key);
    audio_checks = checks - before;
    g.uninterrupted_bgm = false;
    g.audio = true;
    gset_set(&g);
  }

  printf(
      "bgmtest: %d checks (%d waves, %d species x form x preference x biome, %d trainer cases, %d biomes, %d track names%s; %d player, %d "
      "scene, %d audio settings), %d failed\n",
      checks, 201, combos, trainer_cases, biomes, named_seen, n_tracks ? " all in the pack" : "; no track list given", player_checks,
      scene_checks, audio_checks, fails);
  return fails ? 1 : 0;
}
