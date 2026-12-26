#include "football_live_systems.h"
#include "football_rating.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* The F to S grades of the end-of-match screens (football_rating.h): what a line is worth, how a match is ranked among the matches of its position, the cuts between the
 * letters, the MVP of a unit and the few figures printed beside each Pokemon. tests/rating_plant.sh breaks each of those in turn and this must notice. */
static FootballRoster roster;
static FootballLive m;
static FootballLine zero;
static int worth(FootballLine l){return football_rating_points(&l);}
static void points(void)
{
    assert(football_rating_points(NULL)==0 && worth(zero)==0);
    /* each thing a Pokemon does, in tenths of a point; what is not listed is worth nothing alone */
    assert(worth((FootballLine){.pass_yds=100})==50 && worth((FootballLine){.pass_yds=99})==49 && worth((FootballLine){.pass_yds=-40})==-20);
    assert(worth((FootballLine){.pass_td=1})==40 && worth((FootballLine){.pass_int=1})==-40 && worth((FootballLine){.sacked=1})==-10);
    assert(worth((FootballLine){.pass_att=5,.pass_cmp=3})==3*3-2*2 && worth((FootballLine){.pass_att=4,.pass_cmp=0})==-8 && worth((FootballLine){.pass_att=4,.pass_cmp=4})==12);
    assert(worth((FootballLine){.rush_yds=7})==7 && worth((FootballLine){.rush_yds=-3})==-3 && worth((FootballLine){.rush_td=1})==60 && worth((FootballLine){.fumbles=1})==-30);
    assert(worth((FootballLine){.rec_yds=7})==7 && worth((FootballLine){.rec_td=1})==60 && worth((FootballLine){.catches=1})==5);
    assert(worth((FootballLine){.ret_yds=11})==5 && worth((FootballLine){.ret_yds=-11})==-5 && worth((FootballLine){.ret_td=1})==60);
    assert(worth((FootballLine){.fg_att=1,.fg_made=1})==30 && worth((FootballLine){.fg_att=1})==-20 && worth((FootballLine){.fg_att=3,.fg_made=1})==30-40);
    assert(worth((FootballLine){.xp_att=1,.xp_made=1})==10 && worth((FootballLine){.xp_att=1})==-20 && worth((FootballLine){.xp_att=3,.xp_made=2})==20-20);
    assert(worth((FootballLine){.punt_yds=9})==2 && worth((FootballLine){.punt_yds=44})==11);
    assert(worth((FootballLine){.blocks_won=1})==1 && worth((FootballLine){.blocks_lost=1})==-1 && worth((FootballLine){.blocks_won=31,.blocks_lost=9})==22);
    assert(worth((FootballLine){.tackles=1})==10 && worth((FootballLine){.tackles_loss=1})==15 && worth((FootballLine){.sacks=1})==30 && worth((FootballLine){.ints=1})==60);
    assert(worth((FootballLine){.pass_defended=1})==20 && worth((FootballLine){.forced_fumbles=1})==40 && worth((FootballLine){.def_td=1})==60 && worth((FootballLine){.rushes_won=1})==1);
    assert(worth((FootballLine){.carries=9,.punts=9,.returns=9,.rushes_lost=9,.forced_fumbles=0})==0);
    /* the sums are added, and a record that makes no sense neither wraps nor leaves the 16-bit row */
    assert(worth((FootballLine){.tackles=6,.sacks=2,.pass_defended=1})==6*10+2*30+20);
    FootballLine big;memset(&big,0xff,sizeof big);
    big.pass_yds=big.rush_yds=big.rec_yds=big.punt_yds=big.ret_yds=30000;
    assert(football_rating_points(&big)==30000);
    FootballLine bad=zero;bad.pass_int=65535;bad.pass_yds=-30000;
    assert(football_rating_points(&bad)==-30000);
}
static void groups(void)
{
    static const FootballGroup want[22]={FB_GROUP_QB,FB_GROUP_RB,FB_GROUP_RECEIVER,FB_GROUP_RECEIVER,FB_GROUP_RECEIVER,FB_GROUP_RECEIVER,
        FB_GROUP_OL,FB_GROUP_OL,FB_GROUP_OL,FB_GROUP_OL,FB_GROUP_OL,FB_GROUP_DL,FB_GROUP_DL,FB_GROUP_DL,FB_GROUP_DL,
        FB_GROUP_LB,FB_GROUP_LB,FB_GROUP_LB,FB_GROUP_CB,FB_GROUP_CB,FB_GROUP_S,FB_GROUP_S};
    for(unsigned s=0;s<22;++s)assert(football_rating_group(s)==want[s]);
}
static void place(void)
{
    int16_t rising[21],flat[21],steps[21];
    for(int i=0;i<21;++i){rising[i]=(int16_t)(-100+i*20);flat[i]=7;steps[i]=(int16_t)(i<5?0:i<9?10:i<10?50:i<15?60:100);}
    /* below, at and above the ends */
    assert(football_rating_place(rising,-101)==0 && football_rating_place(rising,-100)==0 && football_rating_place(rising,300)==1000 && football_rating_place(rising,301)==1000);
    /* on the line between the 5% points: halfway is 25 tenths of a percent more */
    assert(football_rating_place(rising,-90)==25 && football_rating_place(rising,-80)==50 && football_rating_place(rising,-70)==75 && football_rating_place(rising,0)==250 && football_rating_place(rising,299)==997);
    assert(football_rating_place(rising,-99)==2 && football_rating_place(rising,299)>football_rating_place(rising,298));
    /* a table that repeats a value: that value sits in the middle of the stretch (0 is 0..4: 100; 60 is 10..14: 300), the gaps between are straight lines */
    assert(football_rating_place(steps,0)==100 && football_rating_place(steps,10)==(5+8)*25 && football_rating_place(steps,50)==9*50 && football_rating_place(steps,60)==(10+14)*25 && football_rating_place(steps,100)==(15+20)*25);
    assert(football_rating_place(steps,30)==8*50+50*(30-10)/(50-10) && football_rating_place(steps,55)==9*50+50*5/10);
    assert(football_rating_place(flat,7)==500 && football_rating_place(flat,6)==0 && football_rating_place(flat,8)==1000);
    /* never going down, for every group, over every score a match can have */
    for(unsigned g=0;g<FB_GROUP_COUNT;++g){
        int last=-1;
        for(int p=-400;p<=1200;++p){int s=football_rating_standing((FootballGroup)g,p);assert(s>=last && s>=0 && s<=1000);last=s;}
        assert(football_rating_standing((FootballGroup)g,-30000)==0 && football_rating_standing((FootballGroup)g,30000)==1000);
    }
    assert(football_rating_standing(FB_GROUP_COUNT,50)==football_rating_standing(FB_GROUP_QB,50) && football_rating_standing((FootballGroup)99,50)==football_rating_standing(FB_GROUP_QB,50));
    /* the same points are worth more to a lineman than to a quarterback: each group is ranked among its own */
    assert(football_rating_standing(FB_GROUP_OL,100)>football_rating_standing(FB_GROUP_QB,100));
}
static void grades(void)
{
    static const struct { int from; FootballGrade grade; const char *letter; } cut[7]={
        {0,FB_GRADE_F,"F"},{50,FB_GRADE_E,"E"},{150,FB_GRADE_D,"D"},{350,FB_GRADE_C,"C"},{650,FB_GRADE_B,"B"},{850,FB_GRADE_A,"A"},{950,FB_GRADE_S,"S"}};
    for(unsigned i=0;i<7;++i){
        assert(football_rating_grade(cut[i].from)==cut[i].grade && !strcmp(football_grade_letter(cut[i].grade),cut[i].letter));
        if(i)assert(football_rating_grade(cut[i].from-1)==cut[i-1].grade);
        assert(football_rating_grade(i<6?cut[i+1].from-1:1000)==cut[i].grade);
    }
    assert(football_rating_grade(-5)==FB_GRADE_F && football_rating_grade(5000)==FB_GRADE_S);
    assert(!strcmp(football_grade_letter(FB_GRADE_COUNT),"F") && !strcmp(football_grade_letter((FootballGrade)99),"F"));
}
static unsigned tds(const FootballLine *l){return (unsigned)l->rush_td+l->rec_td+l->def_td+l->ret_td;}
static void unit(void)
{
    football_live_begin(&m,&roster,3,1);
    memset(m.lines,0,sizeof m.lines);
    /* a lineup that is not the identity, so the row of a slot must follow the lineup and not the slot number */
    for(unsigned side=0;side<2;++side)for(unsigned s=0;s<22;++s)m.lineup[side][s]=(uint8_t)((s*7+side*3+5)%22);
    for(unsigned side=0;side<2;++side)for(unsigned mem=0;mem<22;++mem){
        FootballLine *l=&m.lines[side][mem];
        l->tackles=(uint16_t)(mem*3+side);l->rush_yds=(int16_t)(mem*5);l->catches=(uint16_t)(mem%4);l->blocks_won=(uint16_t)(mem*2);l->blocks_lost=(uint16_t)(mem%5);
    }
    for(int side=0;side<2;++side)for(int u=0;u<2;++u){
        FootballRatingRow rows[11];unsigned best=99;
        assert(football_rating_unit(&m,(FootballSide)side,(FootballUnit)u,rows,&best)==11 && best<11);
        for(unsigned i=0;i<11;++i){
            const unsigned slot=(u?11u:0u)+i,member=m.lineup[side][slot];
            const FootballLine *l=&m.lines[side][member];
            assert(rows[i].slot==slot && rows[i].member==member && rows[i].group==football_rating_group(slot));
            assert(rows[i].points==football_rating_points(l) && rows[i].standing==football_rating_standing((FootballGroup)rows[i].group,rows[i].points));
            assert(rows[i].grade==football_rating_grade(rows[i].standing));
        }
        for(unsigned i=0;i<11;++i){
            assert(rows[i].standing<=rows[best].standing);
            if(rows[i].standing==rows[best].standing && i!=best)assert(tds(&m.lines[side][rows[i].member])<tds(&m.lines[side][rows[best].member]) || (tds(&m.lines[side][rows[i].member])==tds(&m.lines[side][rows[best].member]) && i>best));
        }
    }
    FootballRatingRow rows[11];unsigned best=7;
    /* best may be left out, and nothing is written for a bad argument */
    assert(football_rating_unit(&m,FB_HOME,FB_UNIT_OFFENSE,rows,NULL)==11);
    assert(football_rating_unit(NULL,FB_HOME,FB_UNIT_OFFENSE,rows,&best)==0 && football_rating_unit(&m,FB_HOME,FB_UNIT_OFFENSE,NULL,&best)==0);
    assert(football_rating_unit(&m,(FootballSide)2,FB_UNIT_OFFENSE,rows,&best)==0 && football_rating_unit(&m,FB_HOME,(FootballUnit)2,rows,&best)==0 && best==7);
    /* off the scale, the MVP is the one with more touchdowns, and at the same touchdowns the lower slot */
    memset(m.lines,0,sizeof m.lines);
    const unsigned qb=m.lineup[FB_HOME][0],rb=m.lineup[FB_HOME][1],wr=m.lineup[FB_HOME][2];
    m.lines[FB_HOME][qb].pass_yds=30000;m.lines[FB_HOME][rb].rush_yds=30000;m.lines[FB_HOME][wr].rec_yds=30000;
    assert(football_rating_unit(&m,FB_HOME,FB_UNIT_OFFENSE,rows,&best)==11 && rows[0].standing==1000 && rows[1].standing==1000 && rows[2].standing==1000 && best==0);
    m.lines[FB_HOME][rb].rec_td=1;
    football_rating_unit(&m,FB_HOME,FB_UNIT_OFFENSE,rows,&best);assert(best==1);
    m.lines[FB_HOME][wr].ret_td=1;
    football_rating_unit(&m,FB_HOME,FB_UNIT_OFFENSE,rows,&best);assert(best==1);
    m.lines[FB_HOME][wr].def_td=1;
    football_rating_unit(&m,FB_HOME,FB_UNIT_OFFENSE,rows,&best);assert(best==2);
    m.lines[FB_HOME][qb].rush_td=2;
    football_rating_unit(&m,FB_HOME,FB_UNIT_OFFENSE,rows,&best);assert(best==0);
    /* a pass touchdown is the receiver's too, so it is not counted twice for the passer */
    m.lines[FB_HOME][qb].rush_td=0;m.lines[FB_HOME][qb].pass_td=9;
    football_rating_unit(&m,FB_HOME,FB_UNIT_OFFENSE,rows,&best);assert(best==2);
    /* a lineup entry that is not a member reads as an empty line (every real member of that side has a line worth something, so reading one by mistake shows), and two of them
     * at the same standing neither crash nor become the MVP */
    for(unsigned mem=0;mem<22;++mem)m.lines[FB_AWAY][mem].rush_yds=40;
    m.lineup[FB_AWAY][3]=200;
    assert(football_rating_unit(&m,FB_AWAY,FB_UNIT_OFFENSE,rows,&best)==11 && rows[3].points==0 && rows[3].member==200 && rows[2].points==40);
    memset(m.lines,0,sizeof m.lines);
    m.lineup[FB_AWAY][6]=200;m.lineup[FB_AWAY][7]=200;
    assert(football_rating_unit(&m,FB_AWAY,FB_UNIT_OFFENSE,rows,&best)==11 && rows[6].standing==rows[7].standing && rows[6].standing>rows[1].standing && best==8); /* a row without a line is never the MVP, though its standing is the highest so far */
}
static void summary(void)
{
    char out[80];
    FootballLine qb={.pass_att=18,.pass_cmp=12,.pass_yds=214,.pass_td=2,.pass_int=1,.carries=3,.rush_yds=-4,.sacked=2,.fg_att=2,.fg_made=1,.punts=3};
    football_rating_summary(&qb,FB_GROUP_QB,out,sizeof out);
    assert(!strcmp(out,"12/18 214y 2TD 1INT 3 CAR -4y FG 1/2 3 PUNTS 2 SACKED"));
    football_rating_summary(&zero,FB_GROUP_QB,out,sizeof out);assert(!strcmp(out,"0/0 0y"));
    FootballLine rb={.carries=14,.rush_yds=71,.catches=3,.rec_yds=22,.rush_td=1,.fumbles=1,.returns=2,.ret_yds=40};
    football_rating_summary(&rb,FB_GROUP_RB,out,sizeof out);assert(!strcmp(out,"14 CAR 71y 3 REC 22y 1TD 2 RET 40y 1 FUM"));
    football_rating_summary(&zero,FB_GROUP_RB,out,sizeof out);assert(!strcmp(out,"0 CAR 0y 0 REC 0y"));
    FootballLine wr={.catches=5,.rec_yds=88,.rec_td=1,.ret_td=1};
    football_rating_summary(&wr,FB_GROUP_RECEIVER,out,sizeof out);assert(!strcmp(out,"5 REC 88y 2TD"));
    wr.carries=2;wr.rush_yds=9;
    football_rating_summary(&wr,FB_GROUP_RECEIVER,out,sizeof out);assert(!strcmp(out,"2 CAR 9y 5 REC 88y 2TD"));
    FootballLine ol={.blocks_won=31,.blocks_lost=9,.tackles=1};
    football_rating_summary(&ol,FB_GROUP_OL,out,sizeof out);assert(!strcmp(out,"31-9 BLOCKS 1 TKL"));
    football_rating_summary(&zero,FB_GROUP_OL,out,sizeof out);assert(!strcmp(out,"0-0 BLOCKS"));
    ol.carries=1;ol.rush_yds=3;
    football_rating_summary(&ol,FB_GROUP_OL,out,sizeof out);assert(!strcmp(out,"31-9 BLOCKS 1 CAR 3y 1 TKL"));
    ol.carries=0;ol.rush_yds=0;
    FootballLine back={.ret_td=1},both={.def_td=1,.ret_td=2};
    football_rating_summary(&back,FB_GROUP_S,out,sizeof out);assert(!strcmp(out,"0 TKL 1TD"));
    football_rating_summary(&both,FB_GROUP_LB,out,sizeof out);assert(!strcmp(out,"0 TKL 3TD"));
    football_rating_summary(&(FootballLine){.rushes_won=4},FB_GROUP_DL,out,sizeof out);assert(!strcmp(out,"0 TKL 4 RUSH"));
    football_rating_summary(&(FootballLine){.rushes_won=4},FB_GROUP_S,out,sizeof out);assert(!strcmp(out,"0 TKL"));
    FootballLine dl={.tackles=6,.sacks=2,.tackles_loss=1,.ints=1,.pass_defended=3,.forced_fumbles=1,.def_td=1,.rushes_won=12,.returns=1,.ret_yds=22};
    football_rating_summary(&dl,FB_GROUP_DL,out,sizeof out);assert(!strcmp(out,"6 TKL 2 SCK 1 TFL 1 INT 3 PD 1 FF 1TD 12 RUSH 1 RET 22y"));
    football_rating_summary(&dl,FB_GROUP_CB,out,sizeof out);assert(!strcmp(out,"6 TKL 2 SCK 1 TFL 1 INT 3 PD 1 FF 1TD 1 RET 22y"));
    football_rating_summary(&dl,FB_GROUP_LB,out,sizeof out);assert(strstr(out,"6 TKL") && !strstr(out,"RUSH"));
    football_rating_summary(&zero,FB_GROUP_S,out,sizeof out);assert(!strcmp(out,"0 TKL"));
    football_rating_summary(&zero,FB_GROUP_DL,out,sizeof out);assert(!strcmp(out,"0 TKL"));
    FootballLine pick={.def_td=1};
    football_rating_summary(&pick,FB_GROUP_RB,out,sizeof out);assert(!strcmp(out,"0 CAR 0y 0 REC 0y 1TD"));
    /* it always fits what it was given, ends with a zero, and a smaller space gives the front of the longer text */
    const FootballLine *all[6]={&qb,&rb,&wr,&ol,&dl,&zero};
    for(unsigned a=0;a<6;++a)for(unsigned g=0;g<FB_GROUP_COUNT;++g){
        char whole[200],part[200];
        football_rating_summary(all[a],(FootballGroup)g,whole,sizeof whole);
        for(size_t cap=1;cap<=strlen(whole)+3;++cap){
            memset(part,'#',sizeof part);
            football_rating_summary(all[a],(FootballGroup)g,part,cap);
            assert(strlen(part)<cap && part[cap]=='#' && !strncmp(part,whole,strlen(part)));
            if(cap>strlen(whole))assert(!strcmp(part,whole));
            /* whole pieces only: what is cut is cut at a space of the whole text (or is all of it) */
            assert(!part[0] || whole[strlen(part)]==0 || whole[strlen(part)]==' ');
        }
    }
    char guard[4]={'x','x','x','x'};
    football_rating_summary(&qb,FB_GROUP_QB,guard,0);assert(guard[0]=='x');
    football_rating_summary(NULL,FB_GROUP_QB,out,sizeof out);assert(out[0]==0);
    football_rating_summary(&qb,FB_GROUP_QB,NULL,10);
}
/* Whole matches the CPU plays against itself, with seeds the table was not measured on: grades must still be spread as the letters promise. */
static void held_out(void)
{
    unsigned count[FB_GRADE_COUNT]={0},total=0,perg[FB_GROUP_COUNT]={0};long sums[FB_GROUP_COUNT]={0};
    for(unsigned g=0;g<300;++g){
        assert(football_live_begin(&m,&roster,70000+g*17,1+g%13));
        m.autoplay=1;
        for(unsigned guard=0;m.phase!=FB_LIVE_END && guard<300000;++guard){
            if(m.phase==FB_LIVE_CALL)football_live_defend(&m,FB_DEF_MAN);
            football_live_tick(&m,16,(FootballLiveInput){.receiver=-1});
        }
        assert(m.phase==FB_LIVE_END);
        for(int side=0;side<2;++side)for(int u=0;u<2;++u){
            FootballRatingRow rows[11];unsigned best;
            assert(football_rating_unit(&m,(FootballSide)side,(FootballUnit)u,rows,&best)==11);
            for(unsigned i=0;i<11;++i){
                assert(rows[i].standing<=rows[best].standing && rows[i].grade<FB_GRADE_COUNT && rows[i].standing>=0 && rows[i].standing<=1000);
                ++count[rows[i].grade];++total;++perg[rows[i].group];sums[rows[i].group]+=rows[i].standing;
            }
        }
    }
    /* the nominal shares are F 5, E 10, D 20, C 30, B 20, A 10, S 5 percent; the limits are far wider than chance gives for 13200 players */
    static const unsigned lo[FB_GRADE_COUNT]={20,70,160,260,160,70,20},hi[FB_GRADE_COUNT]={90,140,260,340,260,140,90};   /* F E D C B A S, in tenths of a percent */
    for(unsigned g=0;g<FB_GRADE_COUNT;++g){const unsigned share=count[g]*1000/total;assert(share>=lo[g] && share<=hi[g]);}
    for(unsigned g=0;g<FB_GROUP_COUNT;++g){const long mean=sums[g]/perg[g];assert(mean>=450 && mean<=550);}
    printf("rating_test: %u players graded, S %u A %u B %u C %u D %u E %u F %u\n",total,count[FB_GRADE_S],count[FB_GRADE_A],count[FB_GRADE_B],count[FB_GRADE_C],count[FB_GRADE_D],count[FB_GRADE_E],count[FB_GRADE_F]);
}
int main(void)
{
    football_roster_init(&roster);roster.count=22;
    for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){(uint8_t)(45+(i*7)%40),(uint8_t)(50+(i*11)%40),(uint8_t)(48+(i*5)%40),(uint8_t)(52+(i*13)%40),(uint8_t)(46+(i*3)%40),(uint8_t)(55+(i*9)%35),(uint8_t)(50+(i*17)%35),(uint8_t)(49+(i*19)%35)};
    points();groups();place();grades();unit();summary();held_out();
    puts("rating_test passed");
    return 0;
}
