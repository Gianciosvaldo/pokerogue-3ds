#ifndef FOOTBALL_CAREER_H
#define FOOTBALL_CAREER_H
#include "football_live.h"
#include "gc/achv.h"
typedef enum { FB_CAREER_DRAFT,FB_CAREER_LINEUP,FB_CAREER_READY,FB_CAREER_MATCH,FB_CAREER_RESULT,FB_CAREER_EXP,FB_CAREER_EVOLVE,FB_CAREER_LEARN /* unused: level-up moves are learned without a prompt; kept so saved phase numbers stay valid */,FB_CAREER_SHOP,FB_CAREER_END,FB_CAREER_ERROR } FootballCareerPhase;
/* An evolution item for sale, bound to the member who can use it now. Offer numbers for football_career_buy: 0 Carbos, 1 Protein, the two mega
 * stones (2 and 3), then the other vitamins (4 HP Up, 5 Iron, 6 Calcium, 7 Zinc), and FB_SHOP_FIXED + n is evo[n]. */
#define FB_SHOP_EVO_MAX 8
#define FB_SHOP_FIXED 8
#define FB_SHOP_STONES 2 /* mega stones on offer each round: offers 2 and 3 */
/* A shop (one round) sells at most this many vitamins in all, of any kinds, for one member or several (lorenzo 2026-11-15: "a limit of 3x
 * boosters per round", and then "3 in total"; before it each of the two vitamins was sold once). One purchase is +2 of its attribute, up to
 * FB_BOOST_MAX for a member. */
#define FB_VITAMIN_LIMIT 3
/* The boost (FootballBoost) a vitamin offer gives, or -1 for an offer that is not a vitamin; its name ("Iron"), and how many are left to buy. */
int football_career_offer_boost(unsigned offer);
const char *football_career_offer_name(unsigned offer);
/* The playoff is FB_CAREER_ROUNDS (13) matches, one against each Kanto Gym Leader, Elite Four member and the Champion (football_opponent.h).
 * Beating a trainer pays one Egg Voucher into the profile, of the kind that trainer's rank pays (lorenzo 2026-11-09): a Regular one for each
 * Gym Leader, a Plus one for each Elite Four member and a Premium one for the Champion. It is due the moment the win is counted and reaches
 * the profile with the next checkpoint, like the candy. */
#define FB_VOUCHER_PER_WIN 1u
/* The kind of voucher the round's win pays: GC_VOUCHER_REGULAR, GC_VOUCHER_PLUS or GC_VOUCHER_PREMIUM (-1 outside the playoff), and its name. */
int football_career_round_voucher(unsigned round);
const char *football_voucher_name(int voucher);
/* Cash for a won round, and the price of a Carbos or Protein in the shop after it. */
#define FB_CAREER_WIN_PAY(round) (500u+125u*(round))
#define FB_CAREER_VITAMIN_PRICE(round) (80u+15u*(round))
typedef enum { FB_EVO_OFFER,FB_EVO_SOLD,FB_EVO_VOID /* the member has evolved with another item */ } FootballEvoState;
typedef struct { uint8_t member,item,state;uint16_t species,price; } FootballEvoOffer; /* item: the classic EvolutionItem id, above 50 rare; species: what it brings */
typedef struct {
    FootballRoster roster;
    FootballLive live;
    gc_run *scratch;
    gc_system *profile;
    FootballCareerPhase phase;
    unsigned round,wins,wallet,seed,exp_member,evolution_count;
    /* Species candy earned in this match (not serialized, for the result screen), counted in candy points (FB_CANDY_*): plays as
     * they happen, then the match bonus for everyone. A point is a small step of the species' candy bar, not a candy (see
     * FB_CANDY_FRIENDSHIP_PER_POINT), and the *_milli fields are what the points are worth in thousandths of a candy, for display.
     * The points wait in candy_pending per member until football_career_flush_candy moves them to the profile with a checkpoint,
     * so they are never in the profile without the checkpoint that knows about them. seen_snaps is how many dead balls have been
     * looked at for credits. */
    unsigned candy_plays,candy_team,seen_snaps,candy_pending[22],candy_plays_milli,candy_team_milli;
    /* Egg vouchers due for the profile (not serialized): a win adds them, football_career_flush_vouchers moves them over. A resumed career
     * starts at zero, because the checkpoint it resumes from is older than the win that earned them or newer than their payment. */
    unsigned vouchers_regular,vouchers_plus,vouchers_premium;
    /* Football achievements due for the profile (not serialized, like the vouchers): the matches won, titles, shutouts and blowouts that
     * football_career_flush_achievements counts into the profile and evaluates. achv_new keeps what that unlocked, for the screen to tell
     * (achv_told is how many of them it has told). */
    unsigned achv_wins,achv_titles,achv_shutouts,achv_blowouts,achv_told;gc_achv_new achv_new;
    uint16_t evolutions[GC_FOOTBALL_MAX_EVOLUTIONS];
    unsigned prices[FB_SHOP_FIXED];bool sold[FB_SHOP_FIXED];uint8_t bought[FB_SHOP_FIXED]; /* bought: vitamins bought this round; sold is set when none is left (or the stone is bought) */ int stone_target,stone_item,stone2_target,stone2_item,mega; /* stone*: the first mega stone offer (offer 2), stone2*: the second (offer 3) */
    unsigned evo_count;FootballEvoOffer evo[FB_SHOP_EVO_MAX];
    char message[160];
} FootballCareer;
/* The holder and stone of mega stone offer 2 or 3 (-1 when there is none). */
int football_career_stone_target(const FootballCareer *c,unsigned offer);
int football_career_stone_item(const FootballCareer *c,unsigned offer);
bool football_career_new(FootballCareer *c,gc_run *scratch,gc_system *profile,unsigned seed);
bool football_career_start(FootballCareer *c);
void football_career_tick(FootballCareer *c,unsigned ms,FootballLiveInput input);
bool football_career_continue(FootballCareer *c);
/* The second half, when the match is waiting at the half (football_live_halftime_waiting): the roster's lineup, which the human may have rearranged
 * with football_roster_assign, is the one the match plays on, and so the one a checkpoint of the second half keeps. False when it is not waiting. */
bool football_career_halftime_continue(FootballCareer *c);
bool football_career_evolve(FootballCareer *c,int choice);
/* The move slot a level-up move replaces when four are known: the lowest power (status moves count 0), the earliest slot on a tie; -1 with no moves. */
int football_career_forget_slot(const pr_pokemon *p);
/* member is the target of Carbos and Protein; an evolution offer is bound to its own member. An evolution runs the real evolution and
 * move-learning phases on the member and refreshes the roster; the result is told in c->message. */
bool football_career_buy(FootballCareer *c,unsigned offer,unsigned member);
/* How many vitamins (of any kind) can still be bought this round, as seen from a vitamin offer (0 for any other offer). */
unsigned football_career_vitamins_left(const FootballCareer *c,unsigned offer);
/* Whether an evolution offer still holds against the roster (the member can use that item and it brings that species). */
bool football_career_evo_valid(FootballCareer *c,const FootballEvoOffer *offer);
/* The player an evolution offer would make of its member (its attributes with the boosts it carries), without buying: the shop shows
 * these beside today's. The roster and the scratch run are left as they were. */
bool football_career_evo_preview(FootballCareer *c,unsigned offer,FootballPlayer *out);
/* Safe checkpoints: lineup, round hub, playcall, shop and final result. */
bool football_career_save_ready(const FootballCareer *c);
/* Gives the profile the candy points that are waiting (to the species each member started as, as steps of its candy bar) and
 * returns how many whole candies that made; the screen calls this when it saves a checkpoint, just before it saves the profile. */
unsigned football_career_flush_candy(FootballCareer *c);
/* Gives the profile the egg vouchers that are due (Regular and Premium) and returns how many that was. The screen calls it right after the
 * checkpoint that records the wins is written, and before it saves the profile, so a voucher is never in the profile for a win the
 * checkpoint does not know about. A career with no profile pays nothing. */
unsigned football_career_flush_vouchers(FootballCareer *c);
/* Counts the matches won since the last call into the profile's football achievements, unlocks what is met (their rewards go into the profile
 * too) and returns how many were unlocked now; they are appended to c->achv_new. The screen calls it with the vouchers, after the checkpoint. */
unsigned football_career_flush_achievements(FootballCareer *c);
/* What candy points are worth for a member, in thousandths of a candy: the bar of the species it started as is as long as its
 * friendship cap in the classic game, so the same play is worth far less to a legendary than to a common Pokemon. */
unsigned football_candy_milli(const FootballCareer *c,unsigned member,unsigned points);
/* What the match bonus (played, and won) comes to for the whole team, in thousandths of a candy, before it is paid. */
unsigned football_career_team_candy_milli(const FootballCareer *c,bool won);
#define FB_CAREER_SAVE_MAX (512u*1024u)
size_t football_career_save(FootballCareer *c,void *bytes,size_t capacity);
bool football_career_load(FootballCareer *c,gc_run *scratch,gc_system *profile,const void *bytes,size_t length);
#endif
