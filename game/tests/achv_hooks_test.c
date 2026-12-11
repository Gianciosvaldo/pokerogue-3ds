/* achv_hooks_test: what the run driver tells the achievements (source/achv_hooks.c) over a bare game-core run and real system data. What an unlock
 * says is the ids it queues (ach_take_unlock); their words and art are the achievement bar's (achv_toast_test).
 *
 *   make achv_hooks_test && build/achv_hooks_test
 *
 * Checks: a challenger beaten (the reward screen after its battle) is reported once and unlocks its achievement with its messages; a
 * wave with no challenger, a defeat, a second look at the same reward screen, and a run with no system data report nothing; a win with a
 * fainted Pokemon is not "clean", one without is; the run's seed tells the runs apart for "three in one run"; ach_reset forgets a battle. */
#include <stdio.h>
#include <string.h>

#include "achv_hooks.h"
#include "gc/achv.h"
#include "gc/up_achv.h"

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

static gc_run R;
static gc_system S;

static void new_run(int wave, int seed_char)
{
  memset(&R, 0, sizeof R);
  R.sys = &S;
  R.wave = wave;
  R.n_party = 3;
  for (int i = 0; i < 3; i++) R.party[i].b.hp = 50;
  R.run.seed.len = 4;
  for (int i = 0; i < 4; i++) R.run.seed.u[i] = (uint16_t)(seed_char + i);
}

/* a battle against `jojo` that ends in `end` (a screen kind); returns what ach_on_screen said at the end */
static bool battle(int jojo, int end, int faint_during)
{
  ach_on_screen(&R, GC_SCREEN_COMMAND, jojo, true);
  for (int i = 0; i < faint_during; i++) R.party[i].b.hp = 0;
  return ach_on_screen(&R, end, jojo, true);
}

static int drain(void)
{
  int n = 0;
  while (ach_take_unlock() >= 0) n++;
  return n;
}

/* the next unlock must be `id`: its name and its reward are those of the table */
static bool next_is(int id, const char* name, const char* reward)
{
  const int got = ach_take_unlock();
  return got == id && got >= 0 && !strcmp(gc_achv_defs[got].name, name) && !strcmp(gc_achv_reward_name(&gc_achv_defs[got]), reward);
}

int main(void)
{
  gc_system_init_defaults(&S);
  ach_reset();

  /* a challenger beaten: reported, unlocked, told in two lines */
  new_run(10, 'a');
  CHECK(battle(GC_JOJO_DIO, GC_SCREEN_REWARD, 0), "the win is reported");
  CHECK(gc_achv_unlocked(&S, GC_JOJO_DIO), "DIO is unlocked");
  CHECK(gc_achv_unlocked(&S, 29), "and so is Untouched (nobody fainted)");
  CHECK(next_is(GC_JOJO_DIO, "The World Stands Still", "1 Egg Voucher"), "the first unlock is DIO with its reward");
  CHECK(next_is(29, "Untouched", "1 Egg Voucher Plus"), "the second is Untouched");
  CHECK(next_is(gc_achv_flawless_id(GC_JOJO_DIO), "The World Couldn't Touch You", "2 Egg Vouchers"), "the third is the clean win over DIO");
  CHECK(gc_achv_unlocked(&S, gc_achv_flawless_id(GC_JOJO_DIO)), "Flawless DIO is unlocked");
  CHECK(ach_take_unlock() == -1, "nothing more");
  const uint32_t battles = S.achv.jojo_battles;
  CHECK(!ach_on_screen(&R, GC_SCREEN_REWARD, GC_JOJO_DIO, true) && S.achv.jojo_battles == battles, "the reward screen seen again counts nothing");

  /* no challenger, a defeat, no system data */
  new_run(11, 'a');
  CHECK(!battle(-1, GC_SCREEN_REWARD, 0), "an ordinary wave reports nothing");
  new_run(12, 'a');
  battle(GC_JOJO_KARS, GC_SCREEN_GAME_OVER, 3);
  CHECK(!gc_achv_unlocked(&S, GC_JOJO_KARS) && S.achv.jojo_battles == 1, "a defeat counts no challenger and unlocks nothing");
  new_run(13, 'a');
  R.sys = NULL;
  CHECK(!battle(GC_JOJO_KARS, GC_SCREEN_REWARD, 0), "a run with no system data reports nothing");

  /* clean or not */
  gc_system_init_defaults(&S);
  new_run(20, 'b');
  CHECK(battle(GC_JOJO_GYRO, GC_SCREEN_REWARD, 1), "a win with a faint is reported");
  CHECK(S.achv.jojo_clean == 0 && !gc_achv_unlocked(&S, 29), "but it is not clean");
  drain();
  new_run(21, 'b');
  for (int i = 0; i < 3; i++) R.party[i].b.hp = 50;
  CHECK(battle(GC_JOJO_POLNAREFF, GC_SCREEN_CLEAR, 0), "the end of the run after the last wave counts as a win too");
  CHECK(S.achv.jojo_clean == 1 && gc_achv_unlocked(&S, 29), "and it was clean");
  drain();

  /* a faint that was already there when the battle began is not this battle's */
  gc_system_init_defaults(&S);
  new_run(30, 'c');
  R.party[2].b.hp = 0;
  CHECK(battle(GC_JOJO_JOSEPH, GC_SCREEN_REWARD, 0) && S.achv.jojo_clean == 1, "a Pokemon fainted before the battle does not spoil it");
  drain();

  /* three in one run, and a second run starts the count again */
  gc_system_init_defaults(&S);
  new_run(40, 'd');
  battle(GC_JOJO_KARS, GC_SCREEN_REWARD, 0);
  R.wave = 41;
  battle(GC_JOJO_GYRO, GC_SCREEN_REWARD, 0);
  drain();
  CHECK(!gc_achv_unlocked(&S, 27), "two in a run are not three");
  new_run(42, 'e');
  battle(GC_JOJO_DIAVOLO, GC_SCREEN_REWARD, 0);
  drain();
  CHECK(!gc_achv_unlocked(&S, 27) && S.achv.best_run_jojo == 2, "another run counts from one");
  R.wave = 43;
  battle(GC_JOJO_KIRA, GC_SCREEN_REWARD, 0);
  R.wave = 44;
  battle(GC_JOJO_PUCCI, GC_SCREEN_REWARD, 0);
  CHECK(gc_achv_unlocked(&S, 27), "three in that run");
  CHECK(drain() >= 1, "and it is told");

  /* ach_reset forgets the battle: its end is not a win any more */
  new_run(50, 'f');
  ach_on_screen(&R, GC_SCREEN_COMMAND, GC_JOJO_MISTA, true);
  ach_reset();
  CHECK(!ach_on_screen(&R, GC_SCREEN_REWARD, GC_JOJO_MISTA, true) && !gc_achv_unlocked(&S, GC_JOJO_MISTA), "after a reset the old battle is not counted");

  /* group B: waves, wins and feats, in a run with no challengers (Classic or Custom) */
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(49, 'g');
  CHECK(!ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) && S.achv.best_wave == 49 && !gc_achv_unlocked(&S, 37), "wave 49 is kept, nothing unlocked");
  R.wave = 50;
  CHECK(ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) && gc_achv_unlocked(&S, 37), "wave 50 unlocks Wave 50 and asks for a write");
  CHECK(next_is(37, "Wave 50", "2 Egg Vouchers"), "and queues it with its reward");
  R.wave = 20;
  ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false);
  CHECK(S.achv.best_wave == 50, "a lower wave in another run keeps the best");

  /* D'Arby beaten (game-core counts it when the hand is won): the next screen unlocks and queues his achievement, once (lorenzo 2026-11-18) */
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(60, 'd');
  ach_on_screen(&R, GC_SCREEN_MYSTERY, -1, true);   /* wave 60 is a new best: Wave 50 unlocks and queues */
  while (ach_take_unlock() >= 0) {}
  CHECK(!ach_on_screen(&R, GC_SCREEN_MYSTERY, -1, true) && !gc_achv_unlocked(&S, GC_ACHV_DARBY), "no win over D'Arby, nothing");
  gc_achv_darby_won(&S);
  CHECK(ach_on_screen(&R, GC_SCREEN_REWARD, -1, true) && gc_achv_unlocked(&S, GC_ACHV_DARBY), "his win unlocks the achievement and asks for a write");
  CHECK(next_is(GC_ACHV_DARBY, "Gambler's Downfall", "2 Egg Vouchers"), "and queues it with its reward");
  CHECK(!ach_on_screen(&R, GC_SCREEN_REWARD, -1, true) && ach_take_unlock() == -1, "told once");

  /* Jobin: the duel won, then his team beaten after he caught the player cheating; each is told once on the next screen, with its reward */
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(60, 'j');
  ach_on_screen(&R, GC_SCREEN_MYSTERY, -1, true);
  while (ach_take_unlock() >= 0) {}
  CHECK(!ach_on_screen(&R, GC_SCREEN_MYSTERY, -1, true) && !gc_achv_unlocked(&S, GC_ACHV_JOBIN) && !gc_achv_unlocked(&S, GC_ACHV_JOBIN_PUNISH), "no win over Jobin, nothing");
  gc_achv_jobin_won(&S);
  CHECK(ach_on_screen(&R, GC_SCREEN_REWARD, -1, true) && gc_achv_unlocked(&S, GC_ACHV_JOBIN) && !gc_achv_unlocked(&S, GC_ACHV_JOBIN_PUNISH), "the duel won unlocks its achievement alone");
  CHECK(next_is(GC_ACHV_JOBIN, "Not quite a lamborghini gallardo, but it will do", "1 Egg Voucher"), "and queues it with its reward");
  gc_achv_jobin_punish_won(&S);
  CHECK(ach_on_screen(&R, GC_SCREEN_REWARD, -1, true) && gc_achv_unlocked(&S, GC_ACHV_JOBIN_PUNISH), "his team beaten unlocks the other");
  CHECK(next_is(GC_ACHV_JOBIN_PUNISH, "cheated and got away with it", "2 Egg Vouchers"), "and queues it with its reward");
  CHECK(!ach_on_screen(&R, GC_SCREEN_REWARD, -1, true) && ach_take_unlock() == -1, "told once");

  /* a win: solo (one Pokemon ever fielded), no ball, six that can evolve */
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(200, 'h');
  R.n_party = 6;
  for (int i = 0; i < 6; i++) {
    R.party[i].b.hp = 50;
    R.party[i].b.species = 25;               /* Pikachu: can evolve */
  }
  R.party[0].b.on_field = true;
  ach_on_screen(&R, GC_SCREEN_COMMAND, -1, true);
  CHECK(ach_on_screen(&R, GC_SCREEN_CLEAR, -1, true), "the end of a won run asks for a write");
  CHECK(S.achv.custom_wins == 1 && (S.achv.feats & GC_FEAT_SOLO) && (S.achv.feats & GC_FEAT_NO_BALL) && (S.achv.feats & GC_FEAT_SIX_UNEVOLVED),
        "a Custom win with all three feats: %d", S.achv.feats);
  CHECK(gc_achv_unlocked(&S, 35) && gc_achv_unlocked(&S, 41) && gc_achv_unlocked(&S, 42) && gc_achv_unlocked(&S, 43), "and they unlock");
  CHECK(drain() >= 4, "and are told");
  CHECK(!ach_on_screen(&R, GC_SCREEN_CLEAR, -1, true) && S.achv.custom_wins == 1, "the end seen again counts nothing");

  /* a second Pokemon on the field, a ball thrown, a Pokemon that cannot evolve, a defeat, a resumed run */
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(200, 'i');
  R.n_party = 6;
  for (int i = 0; i < 6; i++) {
    R.party[i].b.hp = 50;
    R.party[i].b.species = 25;
  }
  R.party[5].b.species = 131;                /* Lapras: cannot evolve */
  R.party[0].b.on_field = true;
  ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false);
  R.party[0].b.on_field = false;
  R.party[1].b.on_field = true;
  R.wave = 201;
  ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false);
  ach_on_ball();
  ach_on_screen(&R, GC_SCREEN_CLEAR, -1, false);
  CHECK(S.achv.feats == 0 && S.achv.custom_wins == 0, "two fielded, a ball and a Lapras: no feat, and a Classic win is no Custom win (%d)", S.achv.feats);
  CHECK(S.stats.classic_wins == 0, "the hook never counts the Classic win itself (game-core does)");
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(30, 'j');
  ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false);
  ach_on_screen(&R, GC_SCREEN_GAME_OVER, -1, false);
  CHECK(S.achv.feats == 0 && S.achv.custom_wins == 0 && S.achv.best_wave == 30, "a defeat is no win; the wave counts");
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(200, 'l');
  R.n_party = 5;
  for (int i = 0; i < 5; i++) R.party[i].b.species = 25;
  ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false);
  ach_on_screen(&R, GC_SCREEN_CLEAR, -1, false);
  CHECK(!(S.achv.feats & GC_FEAT_SIX_UNEVOLVED), "five that can evolve are not six");
  gc_system_init_defaults(&S);
  ach_reset_loaded();
  new_run(200, 'k');
  R.n_party = 1;
  R.party[0].b.on_field = true;
  ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false);
  ach_on_screen(&R, GC_SCREEN_CLEAR, -1, false);
  CHECK(!(S.achv.feats & (GC_FEAT_SOLO | GC_FEAT_NO_BALL)), "a resumed run cannot earn the feats that need the whole run");

  /* group C: the Pokedex is read when a new wave starts (catches of the last wave, hatched eggs), and what it unlocks is told */
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(5, 'm');
  static gc_system base;
  gc_system_init_defaults(&base);
  int caught = 0;
  for (int id = 1; id <= 1025 && caught < 10; id++)
    if (!base.dex[id].caught_attr) {
      S.dex[id].caught_attr = 1;
      caught++;
    }
  CHECK(ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) && gc_achv_unlocked(&S, 44), "ten new species unlock Collector when the wave starts");
  CHECK(next_is(44, "Collector", "1 Egg Voucher"), "and it is told");
  CHECK(!ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false), "the same wave asks for nothing more");

  /* group E: a Gym Leader, an Elite Four member or a Champion beaten sets the profile's voucher bit during the wave; the next wave's first
   * command screen (a wave with no reward screen goes straight on) reads it and tells it, a Classic run and a Custom run alike */
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(20, 'n');
  ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false);
  CHECK(!gc_achv_unlocked(&S, 68), "nobody beaten yet");
  S.voucher_unlocks[TRAINER_TYPE_BROCK] = 1;      /* the wave-20 Gym Leader falls */
  R.wave = 21;
  CHECK(ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) && gc_achv_unlocked(&S, 68), "the next wave's command screen unlocks Gym Challenger and asks for a write");
  CHECK(next_is(68, "Gym Challenger", "1 Egg Voucher"), "and queues it with its reward");
  CHECK(ach_take_unlock() == -1, "one achievement, one unlock");
  S.voucher_unlocks[TRAINER_TYPE_LORELEI] = 1;    /* an Elite Four member, then the Champion, before the run ends */
  S.voucher_unlocks[TRAINER_TYPE_BLUE] = 1;
  CHECK(ach_on_screen(&R, GC_SCREEN_CLEAR, -1, true), "the end of the run reads them too");
  CHECK(gc_achv_unlocked(&S, 73) && gc_achv_unlocked(&S, 77), "Elite Challenger and Champion Slayer");
  CHECK(drain() >= 2, "and both are told");

  /* group F: upstream's own achievements (gc/up_achv.h): game-core sets their flag where upstream validates them, the hook tells what changed in the profile
   * since the run began (ach_watch) or since the screen before, as GC_ACHV_COUNT + the table's index */
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(5, 'u');
  ach_watch(&S);
  CHECK(!ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) && ach_take_unlock() == -1, "nothing unlocked, nothing told");
  CHECK(gc_up_achv_unlock(&S, GC_UACHV_SEE_SHINY), "game-core unlocks See Shiny");
  CHECK(ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false), "the next screen asks for a write");
  CHECK(ach_take_unlock() == GC_ACHV_COUNT + GC_UACHV_SEE_SHINY, "and queues it as GC_ACHV_COUNT + its index");
  CHECK(ach_take_unlock() == -1 && !ach_on_screen(&R, GC_SCREEN_REWARD, -1, false) && ach_take_unlock() == -1, "told once");
  /* two at once come in the table's order, on a screen that is not a command one too */
  gc_up_achv_unlock(&S, GC_UACHV_MAX_FRIENDSHIP);
  gc_up_achv_unlock(&S, GC_UACHV_HIDDEN_ABILITY);
  CHECK(ach_on_screen(&R, GC_SCREEN_REWARD, -1, false), "a reward screen tells them");
  CHECK(ach_take_unlock() == GC_ACHV_COUNT + GC_UACHV_MAX_FRIENDSHIP && ach_take_unlock() == GC_ACHV_COUNT + GC_UACHV_HIDDEN_ABILITY && ach_take_unlock() == -1,
        "both, in the table's order");
  /* the seven the Classic win tells itself (win_gains.c) are never told here, and do not hide the others */
  gc_up_achv_unlock(&S, GC_UACHV_CLASSIC_VICTORY);
  gc_up_achv_unlock(&S, GC_UACHV_UNEVOLVED_CLASSIC_VICTORY);
  for (int r = GC_UACHV_10_RIBBONS; r <= GC_UACHV_100_RIBBONS; r++) gc_up_achv_unlock(&S, r);
  CHECK(!ach_on_screen(&R, GC_SCREEN_REWARD, -1, false) && ach_take_unlock() == -1, "the victory, the unevolved one and the ribbons are not told by the hook");
  gc_up_achv_unlock(&S, GC_UACHV_10K_MONEY);
  CHECK(ach_on_screen(&R, GC_SCREEN_REWARD, -1, false) && ach_take_unlock() == GC_ACHV_COUNT + GC_UACHV_10K_MONEY && ach_take_unlock() == -1, "a money one beside them is");
  /* what the profile had before the watch began is not news, and a run begun without one notes it on its first screen */
  gc_system_init_defaults(&S);
  gc_up_achv_unlock(&S, GC_UACHV_MEGA_EVOLVE);
  ach_reset();
  new_run(5, 'v');
  ach_watch(&S);
  CHECK(!ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) && ach_take_unlock() == -1, "an achievement from before the run is not told");
  gc_up_achv_unlock(&S, GC_UACHV_GIGANTAMAX);
  ach_reset();            /* a new run: the watch is forgotten, the first screen only notes */
  CHECK(!ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) && ach_take_unlock() == -1, "without a watch the first screen notes the profile, tells nothing");
  gc_up_achv_unlock(&S, GC_UACHV_TERASTALLIZE);
  CHECK(ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) && ach_take_unlock() == GC_ACHV_COUNT + GC_UACHV_TERASTALLIZE && ach_take_unlock() == -1, "and the next one is told");
  ach_reset_loaded();     /* a resumed run: the same */
  ach_watch(&S);
  gc_up_achv_unlock(&S, GC_UACHV_STELLAR_TERASTALLIZE);
  CHECK(ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) && ach_take_unlock() == GC_ACHV_COUNT + GC_UACHV_STELLAR_TERASTALLIZE, "a resumed run tells too");
  drain();
  CHECK(ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) == false, "nothing left");
  ach_watch(NULL);        /* no profile: ignored */
  /* every one of them at once: the queue holds all (the seven are not among them), custom unlocks included */
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(5, 'w');
  ach_watch(&S);
  int expect = 0;
  for (int i = 0; i < GC_UACHV_COUNT; i++) {
    gc_up_achv_unlock(&S, i);
    if (gc_up_achv_slot(i) > GC_ACHV_100_RIBBONS) expect++;
  }
  CHECK(expect == GC_UACHV_COUNT - 7, "seven of the table are the win's own (%d)", expect);
  CHECK(ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false), "all at once");
  int got = 0, last = -1;
  bool ordered = true, inside = true;
  for (int id = ach_take_unlock(); id >= 0; id = ach_take_unlock()) {
    got++;
    ordered &= id > last;
    inside &= id >= GC_ACHV_COUNT && id < GC_ACHV_COUNT + GC_UACHV_COUNT;
    last = id;
  }
  CHECK(got == expect && ordered && inside, "every one told once, in order (%d of %d)", got, expect);
  CHECK(!ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false) && ach_take_unlock() == -1, "and no more");
  /* a custom unlock and an upstream one on the same screen: both are told */
  gc_system_init_defaults(&S);
  ach_reset();
  new_run(49, 'x');
  ach_watch(&S);
  ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false);
  drain();
  R.wave = 50;
  gc_up_achv_unlock(&S, GC_UACHV_250_DMG);
  CHECK(ach_on_screen(&R, GC_SCREEN_COMMAND, -1, false), "Wave 50 and 250 damage on one screen");
  const int first = ach_take_unlock(), second = ach_take_unlock();
  CHECK(first == GC_ACHV_COUNT + GC_UACHV_250_DMG && second == 37 && ach_take_unlock() == -1, "the upstream one first, then the custom one: %d %d", first, second);

  printf("achv_hooks_test: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}
