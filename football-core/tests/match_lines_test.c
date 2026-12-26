#include "football_live_systems.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* The stat lines of a match (football_live.h, FootballLine): what each Pokemon did, kept by side and member. They are a record only: nothing in the match reads them, and they draw
 * no random number (tests/match_lines_plant.sh breaks each hook in turn and this must notice). */
typedef struct {
#define SUM_FIELD(f) long f;
    FB_LINE_COUNT_FIELDS(SUM_FIELD) FB_LINE_YARD_FIELDS(SUM_FIELD)
#undef SUM_FIELD
} Sum;
static FootballRoster roster;
static FootballLive m;
static FootballLiveInput idle(void){return (FootballLiveInput){.receiver=-1};}
static Sum sum(const FootballLine lines[2][22],int side)
{
    Sum s;memset(&s,0,sizeof s);
    for(unsigned t=0;t<2;++t)for(unsigned i=0;i<22;++i){
        if(side>=0 && (unsigned)side!=t)continue;
        const FootballLine *l=&lines[t][i];
#define ADD(f) s.f+=l->f;
        FB_LINE_COUNT_FIELDS(ADD) FB_LINE_YARD_FIELDS(ADD)
#undef ADD
    }
    return s;
}
static Sum minus(Sum a,Sum b)
{
#define SUB(f) a.f-=b.f;
    FB_LINE_COUNT_FIELDS(SUB) FB_LINE_YARD_FIELDS(SUB)
#undef SUB
    return a;
}
static Sum one(const FootballLine *l)
{
    Sum s;memset(&s,0,sizeof s);
#define ONE(f) s.f=l->f;
    FB_LINE_COUNT_FIELDS(ONE) FB_LINE_YARD_FIELDS(ONE)
#undef ONE
    return s;
}
/* What changed in the line of the member who is `actor` now (the actors are not lined up again until the next call). */
static Sum delta(const FootballLine before[2][22],unsigned actor)
{
    const unsigned side=actor<11?FB_HOME:FB_AWAY,member=m.actors[actor].roster;
    return minus(one(&m.lines[side][member]),one(&before[side][member]));
}
static unsigned fresh(FootballFxKind kind)
{
    unsigned n=0;
    for(unsigned i=0;i<FB_FX_COUNT;++i)n+=m.fx[i].kind==kind && m.fx[i].step==m.steps;
    return n;
}
static const FootballFx *newest(FootballFxKind kind)
{
    const FootballFx *found=NULL;
    for(unsigned i=0;i<FB_FX_COUNT;++i)if(m.fx[i].kind==kind && (!found || m.fx[i].step>=found->step))found=&m.fx[i];
    return found;
}
static bool zero(const FootballLine *l){static const FootballLine none;return !memcmp(l,&none,sizeof none);}
/* A kick set up for the human (HOME) from a call, and a rusher put on the kicker before the foot meets the ball (the way special_test blocks one). */
static void kick_setup(FootballSpecial kind)
{
    assert(football_live_begin(&m,&roster,5,1));
    const unsigned ball=kind==FB_SPECIAL_PUNT?40:88;
    m.rules.offense=FB_HOME;m.rules.down=4;m.rules.ball=(uint8_t)ball;m.rules.first_down_at=(uint8_t)(ball+10>100?100:ball+10);
    m.phase=FB_LIVE_CALL;m.special=FB_SPECIAL_NONE;
    assert(football_live_call(&m,FB_PASS_SLANTS));m.phase=FB_LIVE_CALL;m.special=FB_SPECIAL_NONE;
    if(kind==FB_SPECIAL_EXTRA_POINT){m.conversion=1;m.after_side=FB_HOME;m.next_offense=FB_AWAY;}
    assert(football_live_special(&m,kind) && m.special==kind);
}
static void block_it(void)
{
    football_live_tick(&m,17,(FootballLiveInput){.pressed=FB_LIVE_ACTION,.receiver=-1});
    m.actors[16].x=m.actors[0].x+1.0f;m.actors[16].y=m.actors[0].y;
    for(unsigned i=0;i<4;++i)football_live_tick(&m,17,idle());
    assert(m.phase==FB_LIVE_DEAD && m.event==FB_EVENT_BLOCKED);
}
int main(void)
{
    assert(football_roster_init(&roster));roster.count=22;
    for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){(uint8_t)(45+(i*7)%40),(uint8_t)(50+(i*11)%40),(uint8_t)(48+(i*5)%40),(uint8_t)(52+(i*13)%40),(uint8_t)(46+(i*3)%40),(uint8_t)(55+(i*9)%35),(uint8_t)(50+(i*17)%35),(uint8_t)(49+(i*19)%35)};
    assert(football_live_begin(&m,&roster,3,1));

    /* A new match starts every line at zero, and the helper names the member who stands in a slot: slots 0..10 are the human's, 11..21 the opponent's, 22 and up are nobody. */
    for(unsigned t=0;t<2;++t)for(unsigned i=0;i<22;++i)assert(zero(&m.lines[t][i]));
    assert(football_live_line(&m,0)==&m.lines[FB_HOME][m.actors[0].roster] && football_live_line(&m,10)==&m.lines[FB_HOME][m.actors[10].roster]);
    assert(football_live_line(&m,11)==&m.lines[FB_AWAY][m.actors[11].roster] && football_live_line(&m,21)==&m.lines[FB_AWAY][m.actors[21].roster]);
    assert(!football_live_line(&m,22) && !football_live_line(&m,255) && !football_live_line(NULL,0));
    m.actors[4].roster=17;assert(football_live_line(&m,4)==&m.lines[FB_HOME][17]);m.actors[4].roster=22;assert(!football_live_line(&m,4)); /* a bench slot that is nobody */
    assert(football_live_begin(&m,&roster,3,1));

    /* Counts stop at 65535 instead of wrapping, and yards at the ends of an int16_t. */
    {
        FootballLine *l=football_live_line(&m,2);l->tackles=UINT16_MAX-1;FB_LINE_COUNT(&m,2,tackles);assert(l->tackles==UINT16_MAX);FB_LINE_COUNT(&m,2,tackles);assert(l->tackles==UINT16_MAX);
        l->rush_yds=INT16_MAX-3;FB_LINE_YARDS(&m,2,rush_yds,2);assert(l->rush_yds==INT16_MAX-1);FB_LINE_YARDS(&m,2,rush_yds,100);assert(l->rush_yds==INT16_MAX);
        l->rush_yds=INT16_MIN+3;FB_LINE_YARDS(&m,2,rush_yds,-100);assert(l->rush_yds==INT16_MIN);FB_LINE_YARDS(&m,2,rush_yds,-1);assert(l->rush_yds==INT16_MIN);
        FB_LINE_COUNT(&m,22,tackles);FB_LINE_YARDS(&m,200,rush_yds,5);                     /* nobody: no crash, nothing written */
        for(unsigned t=0;t<2;++t)for(unsigned i=0;i<22;++i)if(&m.lines[t][i]!=l)assert(zero(&m.lines[t][i]));
    }

    /* A blocked kick is an attempt that never left the foot (a blocked punt a punt of no yards); the kicker is the human's, slot 0. */
    {
        static const FootballLine nobody[2][22];
        kick_setup(FB_SPECIAL_PUNT);block_it();
        {Sum k=delta(nobody,0),all=minus(sum(m.lines,-1),sum(nobody,-1));assert(k.punts==1 && k.punt_yds==0 && k.fg_att==0 && k.xp_att==0 && all.punts==1 && all.fg_att==0 && all.xp_att==0 && all.returns==0 && all.tackles==0);}
        kick_setup(FB_SPECIAL_FIELD_GOAL);block_it();
        {Sum k=delta(nobody,0),all=minus(sum(m.lines,-1),sum(nobody,-1));assert(k.fg_att==1 && k.fg_made==0 && k.punts==0 && k.xp_att==0 && all.fg_att==1 && all.xp_att==0 && all.punts==0);}
        kick_setup(FB_SPECIAL_EXTRA_POINT);block_it();
        {Sum k=delta(nobody,0),all=minus(sum(m.lines,-1),sum(nobody,-1));assert(k.xp_att==1 && k.xp_made==0 && k.fg_att==0 && k.punts==0 && all.xp_att==1 && all.fg_att==0 && all.punts==0);}
    }
    /* A defender's touchdown on a fumble in the end zone of the offense that lost it (seen about once in 2000 plays from the one yard line): it is the defender's, nobody else's. */
    {
        unsigned found=0;
        for(uint32_t seed=1;seed<=8000 && found<2;++seed){
            assert(football_live_begin(&m,&roster,seed,1));m.autoplay=1;
            m.rules.offense=(uint8_t)(seed&1);m.rules.ball=1;m.rules.down=1;m.rules.first_down_at=11;m.phase=FB_LIVE_CALL;
            assert(football_live_call(&m,FB_RUN_DIVE));
            const unsigned snaps=m.snaps;unsigned guard=0;
            while(m.snaps==snaps){assert(++guard<3000);football_live_tick(&m,16,(FootballLiveInput){.receiver=-1,.pressed=m.phase==FB_LIVE_SET?FB_LIVE_ACTION:0u});}
            if(m.result.kind!=FB_RESULT_FUMBLE || !m.rules.last.touchdown)continue;
            static const FootballLine nobody[2][22];
            const Sum all=minus(sum(m.lines,-1),sum(nobody,-1)),scoring=minus(sum(m.lines,m.rules.offense==FB_HOME?FB_AWAY:FB_HOME),sum(nobody,m.rules.offense==FB_HOME?FB_AWAY:FB_HOME));
            assert(all.def_td==1 && all.rush_td==0 && all.rec_td==0 && all.ret_td==0 && scoring.def_td==1 && all.fumbles==1 && all.forced_fumbles==1);
            ++found;
        }
        assert(found>=1);
    }

    /* Whole games: the lines add up. Each pass has one thrower and one catcher, an interception is the thrower's and a defender's, and the credits the career pays candy for are the same
     * numbers the lines carry. After every play the lines changed by exactly what that play was. */
    unsigned long plays=0,rushes=0,passes=0,sacksN=0,picks=0,fumblesN=0,tds[4]={0},punts=0,returns=0,fgs=0,fg_made=0,xps=0,xp_made=0,duels=0,defended=0,losses=0,kick_tds=0,two_points=0;
    for(uint32_t seed=1;seed<=30;++seed){
        assert(football_live_begin(&m,&roster,seed,1));m.autoplay=1;
        unsigned guard=0,tackle_fx=0,fumble_fx=0;
        FootballLine before[2][22];memset(before,0,sizeof before);
        while(m.phase!=FB_LIVE_END){
            assert(++guard<300000);
            if(m.phase==FB_LIVE_CALL)assert(football_live_defend(&m,FB_DEF_MAN));
            const unsigned snaps=m.snaps,special=m.special,conversion=m.conversion;const bool turnover=m.turnover,caught=m.caught;
            const unsigned blockers=m.rules.offense==FB_HOME?0u:11u;uint8_t peer_before[22];FootballLine tick_before[2][22];
            for(unsigned i=0;i<22;++i)peer_before[i]=m.actors[i].block_peer;
            memcpy(tick_before,m.lines,sizeof tick_before);
            football_live_tick(&m,16,idle());
            {   /* Every new engagement of a blocker and a rusher gives its winner (the blocker when the edge is not negative) a win and its loser a loss, in the role each had: the blocker's blocks, the rusher's rushes, to those two Pokemon and nobody else. */
                long bw[2][22]={{0}},bl[2][22]={{0}},rw[2][22]={{0}},rl[2][22]={{0}};
                for(unsigned i=blockers+1;i<blockers+11;++i){
                    if(peer_before[i]<22 || m.actors[i].block_peer>=22)continue;
                    const unsigned peer=m.actors[i].block_peer,bs=i<11?FB_HOME:FB_AWAY,rs=peer<11?FB_HOME:FB_AWAY,bm=m.actors[i].roster,rm=m.actors[peer].roster;
                    if(m.actors[i].block_edge>=0){++bw[bs][bm];++rl[rs][rm];}else{++bl[bs][bm];++rw[rs][rm];}
                }
                for(unsigned t=0;t<2;++t)for(unsigned k=0;k<22;++k)
                    assert(m.lines[t][k].blocks_won-tick_before[t][k].blocks_won==bw[t][k] && m.lines[t][k].blocks_lost-tick_before[t][k].blocks_lost==bl[t][k] &&
                           m.lines[t][k].rushes_won-tick_before[t][k].rushes_won==rw[t][k] && m.lines[t][k].rushes_lost-tick_before[t][k].rushes_lost==rl[t][k]);
            }
            if(m.snaps==snaps)continue;
            ++plays;
            const Sum d=minus(sum(m.lines,-1),sum(before,-1));
            const FootballResultKind kind=m.result.kind;const int yards=m.result.yards;
            /* Whatever the play was: the credits are the lines' interceptions, sacks and touchdowns, one for one. */
            long credit_td=0,credit_int=0,credit_sack=0;
            for(unsigned i=0;i<m.credit_count;++i){const FootballCredit *c=&m.credits[i];credit_td+=c->kind==FB_CREDIT_TOUCHDOWN;credit_int+=c->kind==FB_CREDIT_INTERCEPTION;credit_sack+=c->kind==FB_CREDIT_SACK;}
            assert(d.ints==credit_int && d.sacks==credit_sack && d.rush_td+d.rec_td+d.def_td+d.ret_td==credit_td && d.pass_td<=1);
            assert(d.rec_td==d.pass_td && d.catches==d.pass_cmp && d.pass_yds==d.rec_yds);
            assert(d.tackles==(long)(fresh(FB_FX_TACKLE)+fresh(FB_FX_SACK)) && d.forced_fumbles==(long)fresh(FB_FX_FUMBLE) && d.tackles_loss<=d.tackles);
            tackle_fx+=fresh(FB_FX_TACKLE)+fresh(FB_FX_SACK);fumble_fx+=fresh(FB_FX_FUMBLE);
            assert(d.blocks_won==d.rushes_lost && d.blocks_lost==d.rushes_won);
            assert(d.punts==0 || special==FB_SPECIAL_PUNT);assert(d.fg_att==0 || special==FB_SPECIAL_FIELD_GOAL);assert(d.xp_att==0 || special==FB_SPECIAL_EXTRA_POINT);
            assert(d.returns==0 || special==FB_SPECIAL_PUNT || special==FB_SPECIAL_KICKOFF);
            assert(d.pass_att>=d.pass_cmp+d.pass_int && d.pass_att<=1);                          /* one throw a play at most */
            assert(d.pass_defended==0 || kind==FB_RESULT_INCOMPLETE);
            /* The same credits, by member: the Pokemon a credit names is the one whose line changed. */
            for(unsigned i=0;i<m.credit_count;++i){
                const FootballCredit *c=&m.credits[i];const Sum cd=minus(one(&m.lines[c->side][c->member]),one(&before[c->side][c->member]));
                if(c->kind==FB_CREDIT_INTERCEPTION)assert(cd.ints>=1);
                if(c->kind==FB_CREDIT_SACK)assert(cd.sacks>=1);
                if(c->kind==FB_CREDIT_TOUCHDOWN)assert(cd.rush_td+cd.rec_td+cd.def_td+cd.ret_td>=1);
            }
            /* The tackle and the fumble are the defender's and the carrier's own, as the motion record names them. */
            {
                const FootballFx *t=fresh(FB_FX_SACK)?newest(FB_FX_SACK):newest(FB_FX_TACKLE);
                if(d.tackles){assert(t && t->step==m.steps && delta(before,t->actor).tackles==1);}
                const FootballFx *f=newest(FB_FX_FUMBLE);
                if(d.forced_fumbles){assert(f && f->step==m.steps && delta(before,f->other).forced_fumbles==1 && delta(before,f->actor).fumbles==1 && d.fumbles>=1);}
            }
            /* Whose line: on a scrimmage play the offense's side carried, threw and caught, the defense's tackled, rushed, intercepted and defended. */
            const unsigned so=m.snap_offense,sd=1-so,qb=so==FB_HOME?0u:11u;
            const Sum dO=minus(sum(m.lines,(int)so),sum(before,(int)so)),dD=minus(sum(m.lines,(int)sd),sum(before,(int)sd));
            if(!special){
                assert(dD.pass_att==0 && dD.pass_cmp==0 && dD.catches==0 && dD.carries==0 && dD.sacked==0 && dD.rush_td==0 && dD.rec_td==0 && dD.pass_td==0 && dD.pass_yds==0 && dD.rush_yds==0 && dD.rec_yds==0);
                assert(dD.punts==0 && dD.fg_att==0 && dD.xp_att==0 && dD.returns==0 && dO.ints==0 && dO.sacks==0 && dO.pass_defended==0 && dO.forced_fumbles==0 && dO.def_td==0 && dO.tackles_loss==0);
                if(kind!=FB_RESULT_INTERCEPTION)assert(dO.tackles==0 && dD.fumbles==0);
                /* every duel is between the two sides, blocker against rusher (not after a pick: the run-back is blocked by the team that took the ball) */
                if(kind!=FB_RESULT_INTERCEPTION)assert(dO.blocks_won==dD.rushes_lost && dO.blocks_lost==dD.rushes_won && dO.rushes_won==0 && dO.rushes_lost==0 && dD.blocks_won==0 && dD.blocks_lost==0);
            }
            if(special){
                /* A kick: the kicker's attempt, and the runner-back's return. Nobody throws or rushes, so there are no yards but the kick's and the return's. */
                assert(d.pass_att==0 && d.carries==0 && d.rush_yds==0 && d.rec_yds==0 && d.pass_yds==0 && d.sacked==0 && d.catches==0);
                if(special==FB_SPECIAL_PUNT){
                    assert(d.fg_att==0 && d.xp_att==0 && d.punts<=1 && d.punt_yds==(d.punts?m.kick_yards:0));punts+=(unsigned long)d.punts;
                }else{assert(d.punts==0 && d.punt_yds==0);}
                if(special==FB_SPECIAL_FIELD_GOAL){assert(d.fg_att==1 && d.fg_made==(m.event==FB_EVENT_FIELD_GOAL) && d.xp_att==0 && d.returns==0);++fgs;fg_made+=(unsigned long)d.fg_made;}
                if(special==FB_SPECIAL_EXTRA_POINT){assert(d.xp_att==1 && d.xp_made==(m.event==FB_EVENT_EXTRA_POINT) && d.fg_att==0 && d.returns==0);++xps;xp_made+=(unsigned long)d.xp_made;}
                assert(d.fg_made<=d.fg_att && d.xp_made<=d.xp_att);
                assert(d.returns<=1 && d.ret_yds==(d.returns?m.return_yards:0) && d.ret_td==(d.returns && m.event==FB_EVENT_TOUCHDOWN && (special==FB_SPECIAL_PUNT || special==FB_SPECIAL_KICKOFF)));
                assert(d.rush_td==0 && d.rec_td==0 && d.def_td==0 && d.tackles_loss==0);   /* a tackle of a returner is not a tackle for a loss */
                {   /* The kicking side kicks and the other side returns; the kicker and the returner are the ones whose lines changed. */
                    const unsigned ks=m.kick_side,kr=1-ks,kicker=ks==FB_HOME?0u:11u;
                    const Sum dK=minus(sum(m.lines,(int)ks),sum(before,(int)ks)),dR=minus(sum(m.lines,(int)kr),sum(before,(int)kr)),k=delta(before,kicker);
                    assert(dR.punts==0 && dR.fg_att==0 && dR.xp_att==0 && dR.fg_made==0 && dR.xp_made==0 && dK.returns==0 && dK.ret_yds==0 && dK.ret_td==0 && dR.returns==d.returns);
                    assert(k.punts==d.punts && k.punt_yds==d.punt_yds && k.fg_att==d.fg_att && k.fg_made==d.fg_made && k.xp_att==d.xp_att && k.xp_made==d.xp_made);
                    if(d.returns){const Sum r=delta(before,m.carrier);assert(r.returns==1 && r.ret_yds==d.ret_yds && r.ret_td==d.ret_td && (m.carrier<11)==(kr==FB_HOME));}
                }
                returns+=(unsigned long)d.returns;kick_tds+=(unsigned long)d.ret_td;
            }else{
                assert(d.punts==0 && d.fg_att==0 && d.xp_att==0 && d.returns==0 && d.ret_td==0 && d.ret_yds==0 && d.punt_yds==0);
                if(conversion==2){
                    /* The try for two counts like any play, except that its yards and its touchdown are not counted. */
                    assert(d.rush_yds==0 && d.rec_yds==0 && d.pass_yds==0 && d.rush_td==0 && d.rec_td==0 && d.pass_td==0 && d.def_td==0 && d.carries==0);
                    ++two_points;
                }else if(turnover || kind==FB_RESULT_INTERCEPTION){
                    assert(kind==FB_RESULT_INTERCEPTION);assert(d.pass_int==1 && d.ints==1 && d.pass_att==1);++picks;
                    assert(delta(before,qb).pass_int==1 && delta(before,qb).pass_att==1 && dO.pass_int==1 && dD.ints==1);
                    assert(d.def_td<=1 && d.rush_td==0 && d.rec_td==0 && d.sacked==0);tds[3]+=(unsigned long)d.def_td;
                    assert(d.catches==0 && d.tackles_loss==0);   /* nor is the tackle of the defender who picked it off */
                }else switch(kind){
                case FB_RESULT_SACK:
                    assert(d.sacked==1 && d.sacks==1 && d.tackles==1 && d.tackles_loss==(yards<0) && d.pass_att==0 && d.rush_yds==0 && d.carries==0 && d.rec_yds==0 && d.catches==0 && d.fumbles==0);++sacksN;
                    assert(m.carrier==qb && delta(before,qb).sacked==1 && dO.sacked==1);
                    break;
                case FB_RESULT_INCOMPLETE:
                    assert(d.pass_att==1 && d.pass_cmp==0 && d.pass_int==0 && d.catches==0 && d.pass_yds==0 && d.rec_yds==0 && d.carries==0 && d.rush_yds==0 && d.tackles==0 && d.sacked==0);
                    defended+=(unsigned long)d.pass_defended;++passes;
                    {const FootballFx *drop=newest(FB_FX_INCOMPLETE);assert(drop && drop->step==m.steps);
                     assert(delta(before,qb).pass_att==1 && (drop->other<22?delta(before,drop->other).pass_defended==1 && (drop->other<11)==(sd==FB_HOME):d.pass_defended==0));}
                    break;
                case FB_RESULT_FUMBLE:case FB_RESULT_FUMBLE_RECOVERED:
                    assert(d.fumbles==1 && d.forced_fumbles==1 && d.tackles==0 && d.sacked==0 && d.def_td<=1);++fumblesN;
                    if(caught){assert(d.catches==1 && d.pass_cmp==1 && d.pass_att==1 && d.rec_yds==yards && d.pass_yds==yards && d.carries==0 && d.rush_yds==0);
                        assert(delta(before,m.carrier).catches==1 && delta(before,m.carrier).rec_yds==yards && delta(before,qb).pass_cmp==1 && delta(before,qb).pass_yds==yards && delta(before,qb).pass_att==1);}
                    else{assert(d.carries==1 && d.rush_yds==yards && d.rec_yds==0 && d.pass_att==0);assert(delta(before,m.carrier).carries==1 && delta(before,m.carrier).rush_yds==yards);}
                    break;
                case FB_RESULT_RUN:case FB_RESULT_COMPLETE:
                    if(kind==FB_RESULT_COMPLETE || caught){
                        assert(d.catches==1 && d.pass_cmp==1 && d.pass_att==1 && d.rec_yds==yards && d.pass_yds==yards && d.carries==0 && d.rush_yds==0 && d.fumbles==0);++passes;
                        assert(delta(before,m.carrier).catches==1 && delta(before,m.carrier).rec_yds==yards && delta(before,qb).pass_cmp==1 && delta(before,qb).pass_yds==yards && delta(before,qb).pass_att==1 && dO.pass_cmp==1);
                        assert(d.rush_td==0 && d.def_td==0);
                    }else{
                        assert(d.carries==1 && d.rush_yds==yards && d.rec_yds==0 && d.pass_yds==0 && d.pass_att==0 && d.catches==0 && d.fumbles==0);++rushes;
                        assert(delta(before,m.carrier).carries==1 && delta(before,m.carrier).rush_yds==yards && dO.carries==1);
                        assert(d.rec_td==0 && d.pass_td==0 && d.def_td==0);
                    }
                    assert(d.tackles<=1 && d.tackles_loss==(d.tackles && yards<0));
                    tds[0]+=(unsigned long)d.rush_td;tds[1]+=(unsigned long)d.rec_td;
                    break;
                default:assert(0 && "a scrimmage play ended another way");
                }
            }
            losses+=(unsigned long)d.tackles_loss;duels+=(unsigned long)(d.blocks_won+d.blocks_lost);
            memcpy(before,m.lines,sizeof before);
        }
        /* The whole game, by side: a pass is caught on the side that threw it, an interception or a sack is one side's and the other's, and the career's candy credits are the same numbers. */
        const Sum h=sum(m.lines,FB_HOME),a=sum(m.lines,FB_AWAY),all=sum(m.lines,-1);
        assert(h.catches==h.pass_cmp && a.catches==a.pass_cmp && h.pass_yds==h.rec_yds && a.pass_yds==a.rec_yds && h.pass_td==h.rec_td && a.pass_td==a.rec_td);
        assert(h.pass_int==a.ints && a.pass_int==h.ints && h.sacked==a.sacks && a.sacked==h.sacks);
        assert(all.blocks_won==all.rushes_lost && all.blocks_lost==all.rushes_won && all.blocks_won>0 && all.blocks_lost>0);
        assert(all.tackles==(long)tackle_fx && all.forced_fumbles==(long)fumble_fx && all.fumbles==all.forced_fumbles);
        for(unsigned t=0;t<2;++t)for(unsigned i=0;i<22;++i){
            const FootballLine *l=&m.lines[t][i];const uint8_t *credit=m.stats[t][i];
            assert(l->ints==credit[FB_CREDIT_INTERCEPTION-1] && l->sacks==credit[FB_CREDIT_SACK-1] && l->rush_td+l->rec_td+l->def_td+l->ret_td==credit[FB_CREDIT_TOUCHDOWN-1]);
            assert(l->pass_cmp+l->pass_int<=l->pass_att && l->tackles_loss<=l->tackles && l->fg_made<=l->fg_att && l->xp_made<=l->xp_att && l->sacks<=l->tackles);
            assert(l->pass_td<=l->pass_cmp && l->rec_td<=l->catches && l->rush_td<=l->carries);
        }
    }
    printf("match lines: 30 games, %lu plays: %lu rushes, %lu passes (%lu defended), %lu sacks, %lu interceptions, %lu fumbles, rushing/receiving/defensive touchdowns %lu/%lu/%lu and %lu on a return, %lu punts, %lu returns, %lu of %lu field goals, %lu of %lu extra points, %lu tackles for a loss, %lu duels, %lu tries for two\n",
        plays,rushes,passes,defended,sacksN,picks,fumblesN,tds[0],tds[1],tds[3],kick_tds,punts,returns,fg_made,fgs,xp_made,xps,losses,duels,two_points);
    fflush(stdout);
    assert(plays>2000 && rushes>300 && passes>300 && sacksN>20 && picks>5 && fumblesN>0 && tds[0]>10 && tds[1]>10 && tds[3]+kick_tds>0 && punts>50 && returns>50 && fgs>10 && fg_made>5 && xps>30 && xp_made>20 && duels>10000 && defended>50 && losses>50 && two_points>0);
    puts("football match lines tests passed");
    return 0;
}
