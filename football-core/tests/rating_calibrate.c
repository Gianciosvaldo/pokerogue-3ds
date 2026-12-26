#include "football_live_systems.h"
#include "football_rating.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
/* Measures what a Pokemon of each position group usually gets in a match (the table in src/football_rating.c): whole matches the CPU plays against itself, at every
 * round's opponent, and prints the quantiles of the points per group, and how the grades fall with the table that is in the source. Not a test: make -C football-core
 * rating-calibrate, and paste the numbers into the table (tests/rating_test.c checks they still describe the engine). Usage: rating_calibrate [games] */
static FootballRoster roster;
static FootballLive m;
static int by_value(const void *a,const void *b){return *(const int *)a-*(const int *)b;}
static void play(uint32_t seed,unsigned round)
{
    if(!football_live_begin(&m,&roster,seed,round)){puts("begin failed");return;}
    m.autoplay=1;
    for(unsigned guard=0;m.phase!=FB_LIVE_END && guard<300000;++guard){
        if(m.phase==FB_LIVE_CALL)football_live_defend(&m,FB_DEF_MAN);
        football_live_tick(&m,16,(FootballLiveInput){.receiver=-1});
    }
}
int main(int argc,char **argv)
{
    const unsigned games=argc>1?(unsigned)atoi(argv[1]):120;
    football_roster_init(&roster);roster.count=22;
    for(unsigned i=0;i<22;++i)roster.player[i].attributes=(FootballAttributes){(uint8_t)(45+(i*7)%40),(uint8_t)(50+(i*11)%40),(uint8_t)(48+(i*5)%40),(uint8_t)(52+(i*13)%40),(uint8_t)(46+(i*3)%40),(uint8_t)(55+(i*9)%35),(uint8_t)(50+(i*17)%35),(uint8_t)(49+(i*19)%35)};
    unsigned n[FB_GROUP_COUNT]={0};
    int *pts[FB_GROUP_COUNT];for(unsigned g=0;g<FB_GROUP_COUNT;++g)pts[g]=calloc(games*2*11,sizeof(int));
    for(unsigned g=0;g<games;++g){
        play(1000+g,1+g%13);
        for(unsigned side=0;side<2;++side)for(unsigned slot=0;slot<22;++slot){
            FootballGroup grp=football_rating_group(slot);
            int p=football_rating_points(&m.lines[side][m.lineup[side][slot]]);
            pts[grp][n[grp]++]=p;
        }
    }
    static const char *const names[FB_GROUP_COUNT]={"QB","RB","RECEIVER","OL","DL","LB","CB","S"};
    puts("table (paste into usual[] in src/football_rating.c: the points, in tenths, at 0%, 5% ... 100% of the matches of each group):");
    for(unsigned g=0;g<FB_GROUP_COUNT;++g){
        qsort(pts[g],n[g],sizeof(int),by_value);
        printf("    {");
        for(unsigned k=0;k<=20;++k){const unsigned at=k==20?n[g]-1:(unsigned)((unsigned long)k*n[g]/20);printf("%d%s",pts[g][at],k<20?",":"");}
        printf("}, /* %s, %u matches */\n",names[g],n[g]);
    }
    /* The grades the table gives (read from the functions: it is the table in the source that counts). */
    unsigned count[FB_GRADE_COUNT]={0},total=0,per_group[FB_GROUP_COUNT][FB_GRADE_COUNT];memset(per_group,0,sizeof per_group);
    for(unsigned g=0;g<FB_GROUP_COUNT;++g)for(unsigned i=0;i<n[g];++i){
        FootballGrade gr=football_rating_grade(football_rating_standing((FootballGroup)g,pts[g][i]));++count[gr];++per_group[g][gr];++total;
    }
    printf("grades:");for(int g=FB_GRADE_S;g>=0;--g)printf("  %s %.1f%%",football_grade_letter((FootballGrade)g),100.0*count[g]/total);puts("");
    for(unsigned g=0;g<FB_GROUP_COUNT;++g){printf("  %-8s",names[g]);for(int k=FB_GRADE_S;k>=0;--k)printf(" %s %4.1f%%",football_grade_letter((FootballGrade)k),100.0*per_group[g][k]/n[g]);puts("");}
    return 0;
}
