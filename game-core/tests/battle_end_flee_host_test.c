/* BattleEndPhase's reward after a battle that was not won: none after a successful run, a kill earlier in the battle or not (upstream
 * 1.12.3.0, 86649c6b4: "the player won't get rewards when running after defeating an enemy"). The endless-terminal differential covers the same
 * rule at wave 5850; this one runs it in an ordinary Classic wave. */
#include "../src/internal.h"
#include <stdio.h>
#include <stdlib.h>
static gc_run run;
static int checks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"battle end flee host line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(void){
 for(int i=0;i<16;i++){
  const int victory=i&1,faints=!!(i&2),fled=!!(i&4),prior=!!(i&8);
  gc_run_new(&run,GAME_MODES_CLASSIC,"battle-end-flee",777);
  gc_starter starter={.species=SPECIES_ID_BULBASAUR,.tera_type=-1,.moves={MOVE_ID_SPLASH}};memset(starter.ivs,15,6);const char *why=NULL;
  CHECK(gc_run_set_starters(&run,&starter,1,&why));gc_event event;while(gc_run_next_event(&run,&event)){}
  run.wave=10;run.money=0;run.bt.money_scattered=0;run.bt.enemy_faints=faints;run.bt.successful_run=fled;
  gc_rq_clear(&run);gc_int(&run)->rq.waiting=false;gc_int(&run)->rq.current.type=RP_NONE;
  if(prior)gc_rq_push(&run,gc_rp(RP_SELECT_MODIFIER,0,0,0));   /* a reward already queued (a boss, a trainer's): nothing is added */
  gc_rphase phase=gc_rp(RP_BATTLE_END,victory,0,0);CHECK(gc_phase_start(&run,&phase));
  const bool has=gc_rq_has(&run,RP_SELECT_MODIFIER);
  /* upstream: !isVictory && no reward queued && !successfulRun -> a reward (the kills' one when an enemy fainted, else the stub one) */
  const bool want=prior||(!victory&&!fled);
  CHECK(has==want);
 }
 printf("Battle end after a run: %d checks passed\n",checks);return 0;
}
