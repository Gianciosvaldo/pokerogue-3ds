#include "football_career.h"
#include "gc/data.h"
#include "football_profile_fixture.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* The human's stat lines in a checkpoint (save version 6): they come back exactly, member by member, so the end-of-match screens after a resumed game still show the first half;
 * a line that no game could have made is refused; the opponent's are not kept; and a version 5 save (no lines) still loads, with every line at zero. */
static FootballCareer career,loaded;
static gc_run scratch,other;
static gc_system profile;
static unsigned char bytes[FB_CAREER_SAVE_MAX],again[FB_CAREER_SAVE_MAX];
static uint32_t crc(const unsigned char *p,size_t n){uint32_t v=~0u;while(n--){v^=*p++;for(unsigned i=0;i<8;++i)v=(v>>1)^(0xedb88320u & (0u-(v&1)));}return ~v;}
static void put32(unsigned offset,uint32_t value){for(unsigned i=0;i<4;++i)bytes[offset+i]=(unsigned char)(value>>(8*i));}
static void refresh(size_t n){put32(16,crc(bytes+20,n-20));}
/* The fields, numbered as the stream carries them: the counts in the order of FB_LINE_COUNT_FIELDS, then the yards. */
enum {
#define INDEX(f) WORD_##f,
    FB_LINE_COUNT_FIELDS(INDEX) COUNT_WORDS,
#undef INDEX
    LINE_WORDS=COUNT_WORDS+5
};
enum { WORD_pass_yds=COUNT_WORDS,WORD_rush_yds,WORD_rec_yds,WORD_punt_yds,WORD_ret_yds };
typedef char one_word_each[(sizeof(FootballLine)==LINE_WORDS*sizeof(uint16_t))?1:-1];
static unsigned member_word(size_t n,unsigned member,unsigned word){return (unsigned)(n-22u*LINE_WORDS*4u)+(member*LINE_WORDS+word)*4u;}
static bool same_lines(const FootballLive *a,const FootballLive *b,unsigned side){return !memcmp(a->lines[side],b->lines[side],sizeof a->lines[side]);}
static bool all_zero(const FootballLive *a,unsigned side){static const FootballLine none;for(unsigned i=0;i<22;++i)if(memcmp(&a->lines[side][i],&none,sizeof none))return false;return true;}
int main(void)
{
    football_test_unlock_all(&profile);
    assert(football_career_new(&career,&scratch,&profile,7));
    for(int i=0;i<gc_starter_cost_count && career.roster.count<22;++i){if(gc_starter_costs[i].cost>1)continue;gc_starter s={.species=gc_starter_costs[i].id,.tera_type=-1};football_roster_add(&career.roster,&scratch,&s,&profile,NULL);}
    assert(career.roster.count==22);football_roster_autofill(&career.roster);career.phase=FB_CAREER_READY;
    assert(football_career_start(&career));
    FootballLive *m=&career.live;
    assert(all_zero(m,FB_HOME) && all_zero(m,FB_AWAY));

    /* A match played a while (the CPU running both sides): the checkpoint at a call carries what the first plays did. */
    m->autoplay=1;
    for(unsigned guard=0;!(m->snaps>=14 && m->phase==FB_LIVE_CALL && !m->conversion);++guard){
        assert(guard<200000 && !m->rules.finished);
        if(m->phase==FB_LIVE_CALL)assert(football_live_defend(m,FB_DEF_MAN));
        football_live_tick(m,16,(FootballLiveInput){.receiver=-1});
    }
    long home_touches=0,away_touches=0;
    for(unsigned i=0;i<22;++i){home_touches+=m->lines[FB_HOME][i].tackles+m->lines[FB_HOME][i].carries+m->lines[FB_HOME][i].pass_att+m->lines[FB_HOME][i].blocks_won;
                               away_touches+=m->lines[FB_AWAY][i].tackles+m->lines[FB_AWAY][i].carries+m->lines[FB_AWAY][i].pass_att+m->lines[FB_AWAY][i].blocks_won;}
    assert(home_touches>20 && away_touches>20);
    size_t n=football_career_save(&career,bytes,sizeof bytes);assert(n);
    assert(!memcmp(bytes,"PRFBLIVE",8) && bytes[8]==6);
    assert(football_career_load(&loaded,&other,&profile,bytes,n));
    assert(same_lines(m,&loaded.live,FB_HOME) && all_zero(&loaded.live,FB_AWAY));            /* the human's, exactly; the opponent's are not kept */
    assert(loaded.live.rules.score[0]==m->rules.score[0] && loaded.live.snaps==m->snaps);
    {   /* Saved again, the same bytes. */
        size_t k=football_career_save(&loaded,again,sizeof again);assert(k==n && !memcmp(bytes,again,n));
    }

    /* Every field of every member, at the ends of its range. */
    {
        FootballLive *p=&career.live;
        for(unsigned i=0;i<22;++i){
            uint16_t *w=(uint16_t *)&p->lines[FB_HOME][i];
            for(unsigned k=0;k<COUNT_WORDS;++k)w[k]=(uint16_t)(3+i+k);
            FootballLine *l=&p->lines[FB_HOME][i];
            l->pass_att=UINT16_MAX;l->tackles=1000;l->fg_att=500;l->xp_att=600;
            l->pass_yds=(int16_t)(i==0?INT16_MIN:-(int)i);l->rush_yds=(int16_t)(i==0?INT16_MAX:(int)i*3);l->rec_yds=-1;l->punt_yds=0;l->ret_yds=(int16_t)(12000+i);
        }
        n=football_career_save(&career,bytes,sizeof bytes);assert(n);
        assert(football_career_load(&loaded,&other,&profile,bytes,n) && same_lines(p,&loaded.live,FB_HOME));
        assert(loaded.live.lines[FB_HOME][0].pass_att==UINT16_MAX && loaded.live.lines[FB_HOME][0].pass_yds==INT16_MIN && loaded.live.lines[FB_HOME][0].rush_yds==INT16_MAX && loaded.live.lines[FB_HOME][21].ret_yds==12021);
    }

    /* A save no match could have made is refused (the checksum made valid again): more catches and interceptions than throws, more tackles for a loss than tackles, more kicks made
     * than tried, a count or a yard total outside its sixteen bits. */
    {
        unsigned char good[FB_CAREER_SAVE_MAX];memcpy(good,bytes,n);
        static const struct { unsigned member,word;uint32_t value; } bad[]={
            {3,WORD_pass_cmp,UINT16_MAX},{3,WORD_pass_int,UINT16_MAX},{9,WORD_tackles_loss,1001},{9,WORD_tackles_loss,UINT16_MAX},{14,WORD_fg_made,501},{20,WORD_xp_made,601},
            {5,WORD_ints,0x10000},{5,WORD_rushes_lost,0x10000},{7,WORD_rush_yds,0x10000},{7,WORD_ret_yds,UINT32_MAX},{21,WORD_sacks,0x10000},
        };
        for(unsigned i=0;i<sizeof bad/sizeof *bad;++i){
            put32(member_word(n,bad[i].member,bad[i].word),bad[i].value);refresh(n);
            assert(!football_career_load(&loaded,&other,&profile,bytes,n));
            memcpy(bytes,good,n);
        }
        /* The limits themselves are fine. */
        put32(member_word(n,3,WORD_pass_cmp),UINT16_MAX);put32(member_word(n,3,WORD_pass_int),0);refresh(n);
        assert(football_career_load(&loaded,&other,&profile,bytes,n));memcpy(bytes,good,n);
        put32(member_word(n,9,WORD_tackles_loss),1000);refresh(n);assert(football_career_load(&loaded,&other,&profile,bytes,n));memcpy(bytes,good,n);
        put32(member_word(n,7,WORD_rush_yds),0xffff);refresh(n);assert(football_career_load(&loaded,&other,&profile,bytes,n) && loaded.live.lines[FB_HOME][7].rush_yds==INT16_MAX);memcpy(bytes,good,n);
        put32(member_word(n,7,WORD_rush_yds),0);refresh(n);assert(football_career_load(&loaded,&other,&profile,bytes,n) && loaded.live.lines[FB_HOME][7].rush_yds==INT16_MIN);memcpy(bytes,good,n);
        assert(football_career_load(&loaded,&other,&profile,bytes,n));
    }

    /* A version 5 save has no lines (they are the last words of the stream): it loads with every line at zero and everything else as it was. A version 7 is refused. */
    {
        unsigned char good[FB_CAREER_SAVE_MAX];memcpy(good,bytes,n);
        size_t old=n-22u*LINE_WORDS*4u;put32(8,5);put32(12,(uint32_t)old);refresh(old);
        assert(football_career_load(&loaded,&other,&profile,bytes,old));
        assert(all_zero(&loaded.live,FB_HOME) && all_zero(&loaded.live,FB_AWAY) && loaded.live.rng==career.live.rng && loaded.live.snaps==career.live.snaps && loaded.live.rules.score[0]==career.live.rules.score[0]);
        assert(!football_career_load(&loaded,&other,&profile,bytes,old+4));                  /* a stray word after a version 5 save */
        memcpy(bytes,good,n);put32(8,7);refresh(n);assert(!football_career_load(&loaded,&other,&profile,bytes,n));
        memcpy(bytes,good,n);put32(8,6);refresh(n);assert(football_career_load(&loaded,&other,&profile,bytes,n));
        /* A version 6 save with the lines cut short is refused. */
        put32(12,(uint32_t)(n-4));refresh(n-4);assert(!football_career_load(&loaded,&other,&profile,bytes,n-4));
    }
    puts("football match lines save: version 6 round trip, extremes, refusals and a version 5 save passed");
    return 0;
}
