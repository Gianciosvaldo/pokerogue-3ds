#!/usr/bin/env python3
"""Actual Trace dispatch as ability and as passive (upstream 1.12.3.0 a47918151): target passive, summonData.passiveAbility, gain, RNG."""
from pathlib import Path
import sys
r=Path(__file__).resolve().parents[1]
s=(r/'tests/keldeo-forms.producer.test.ts').read_text().split('// Only scene assets')[0]
s+='''
import { applyAbAttrs, applyOnGainAbAttrs } from "#abilities/apply-ab-attrs";
it("native Trace as ability and as passive",async()=>{
 const N=Number(process.env.TRACE_PASSIVE_N??24576),seed=Number(process.env.TRACE_PASSIVE_SEED??777),native=BattleScene.prototype.randBattleSeedInt;
 if(!process.versions.node.startsWith("22.")||!Number.isSafeInteger(N)||N<2048)throw Error("Node22, N>=2048");
 const g=new GameManager(new Phaser.Game({type:Phaser.HEADLESS}));g.override.battleStyle("double").ability(AbilityId.BALL_FETCH).enemyAbility(AbilityId.BALL_FETCH).enemySpecies(SpeciesId.RATTATA).moveset(MoveId.SPLASH).enemyMoveset(MoveId.SPLASH).disableTrainerWaves().mysteryEncounterChance(0);
 await g.classicMode.startBattle(SpeciesId.BULBASAUR,SpeciesId.CHARMANDER);BattleScene.prototype.randBattleSeedInt=native;
 g.override.ability(AbilityId.NONE).enemyAbility(AbilityId.NONE).moveset([]).enemyMoveset([]);
 const scene:any=g.scene,battle:any=scene.currentBattle,pm:any=scene.phaseManager;
 const actors:any[]=[...scene.getPlayerField(),...scene.getEnemyField(),...Array.from({length:2},()=>scene.addPlayerPokemon(speciesDataRegistry.getSpecies(SpeciesId.PIDGEY),50)),...Array.from({length:2},()=>scene.addEnemyPokemon(speciesDataRegistry.getSpecies(SpeciesId.PIDGEY),50,TrainerSlot.NONE))];
 for(const p of actors.slice(4,6))scene.getPlayerParty().push(p);
 for(const p of actors.slice(6))scene.getEnemyParty().push(p);
 const fd=fs.openSync(process.env.TRACE_PASSIVE_OUT??"/tmp/trace-passive.txt","w"),write=(rows:string[])=>fs.writeSync(fd,rows.join("\\n")+"\\n");
 const attr=allAbilities[AbilityId.TRACE].getAttrs("PostSummonAbAttr")[0],counts=[0,0];
 vi.spyOn(attr,"apply").mockImplementation(function(this:any,params:any){if(!params.simulated)counts[+!!params.passive]++;return (attr.constructor.prototype as any).apply.call(this,params);});
 const queues=()=>{const rows:string[]=[];pm.phaseQueue.levels.forEach((lv:any[],l:number)=>lv.forEach((p:any,j:number)=>{
  const name=p.phaseName;
  if(!["PokemonHealPhase","MessagePhase","ShowAbilityPhase","HideAbilityPhase"].includes(name))throw Error(`unexpected queue ${name}`);
  const heal=name==="PokemonHealPhase",show=name==="ShowAbilityPhase";
  const flags=heal?(+(p.message!==undefined)|(+!p.showFullHpMessage<<1)|(+p.skipAnim<<2)|(+p.revive<<3)|(+p.healStatus<<4)|(+p.preventFullHeal<<5)|(+p.fullRestorePP<<6)):0;
  const text=heal?hex(p.message??""):name==="MessagePhase"?hex(p.text):show?hex(p.pokemonName??"")+"."+hex(p.abilityName??""):"-";
  rows.push(`P ${l} ${j} ${name} ${heal||show?p.battlerIndex:-1} ${show?+p.passive:-1} ${name==="MessagePhase"?+!!p.prompt:-1} ${text} ${heal?p.hpHealed:0} ${flags}`);
 }));return [`Q ${rows.length} ${pm.phaseQueue.levels.length} ${pm.phaseQueue.currentLevel} ${+pm.phaseQueue.deferredActive}`,...rows];};
 // what the foes and the user can hold: abilities the copy may find (the copiable flag reads the ability only), passives it may find (copied whatever their flag);
 // nothing that queues a phase other than a message, a heal or an ability bar, no NONE or Trace as a passive (upstream copies those without end)
 const foeAbility=[AbilityId.BALL_FETCH,AbilityId.OVERGROW,AbilityId.PRESSURE,AbilityId.UNNERVE,AbilityId.HOSPITALITY,AbilityId.CURIOUS_MEDICINE,AbilityId.INSOMNIA,AbilityId.LEVITATE,AbilityId.MOLD_BREAKER,AbilityId.WONDER_GUARD,AbilityId.POWER_OF_ALCHEMY,AbilityId.RECEIVER,AbilityId.TRACE];
 const foePassive=[AbilityId.BALL_FETCH,AbilityId.OVERGROW,AbilityId.PRESSURE,AbilityId.UNNERVE,AbilityId.HOSPITALITY,AbilityId.CURIOUS_MEDICINE,AbilityId.INSOMNIA,AbilityId.LEVITATE,AbilityId.MOLD_BREAKER,AbilityId.WONDER_GUARD,AbilityId.RECEIVER,AbilityId.POWER_OF_ALCHEMY];
 // [ability, passive id, passive enabled, suppressed]
 const shapes:any[]=[[AbilityId.TRACE,AbilityId.BALL_FETCH,0,0],[AbilityId.BALL_FETCH,AbilityId.TRACE,1,0],[AbilityId.TRACE,AbilityId.TRACE,1,0],[AbilityId.BALL_FETCH,AbilityId.TRACE,0,0],
  [AbilityId.PRESSURE,AbilityId.TRACE,1,0],[AbilityId.TRACE,AbilityId.OVERGROW,1,0],[AbilityId.BALL_FETCH,AbilityId.TRACE,1,1],[AbilityId.TRACE,AbilityId.TRACE,1,1]];
 let st=seed;const rnd=(n:number)=>{st=(Math.imul(st,1103515245)+12345)>>>0;return(st>>>8)%n;};
 write([`TRACE_PASSIVE 1 ${N} ${seed}`]);let changed=0,passiveChanged=0,abilityChanged=0,shows=0;
 for(let i=0;i<N;i++){
  const shape=i%8,single=!!(Math.floor(i/8)%2),u0=Math.floor(i/16)%4,u=single?(u0%2)*2:u0,simulated=!!(Math.floor(i/64)%2),mode=Math.floor(i/128)%3;
  st=Math.imul(seed+1,2654435761)^Math.imul(i+1,40503);
  battle.double=!single;scene.gameMode=getGameMode(GameModes.CLASSIC);
  for(let k=0;k<8;k++){
   const p=actors[k],mine=k===u;
   p.resetSummonData();p.resetTurnData();p.resetBattleAndWaveData();p.species=speciesDataRegistry.getSpecies([SpeciesId.BULBASAUR,SpeciesId.BLISSEY,SpeciesId.SHUCKLE,SpeciesId.CHARMANDER][k%4]);p.formIndex=0;p.fusionSpecies=null;
   p.customPokemonData.ability=mine?shapes[shape][0]:foeAbility[rnd(foeAbility.length)];
   p.passive=mine?!!shapes[shape][2]:rnd(3)>0;p.customPokemonData.passive=mine?shapes[shape][1]:foePassive[rnd(foePassive.length)];
   p.abilityIndex=0;p.level=[1,50,256,1000000][Math.floor(i/1024)%4];p.gender=-1;p.isTerastallized=false;p.calculateStats();p.hp=p.getMaxHp();p.status=null;p.moveset=[new PokemonMove(MoveId.SPLASH)];p.visible=false;p.switchOutStatus=false;p.summonData.abilitySuppressed=mine&&!!shapes[shape][3];p.summonData.addedType=null;
   p.summonData.statStages=[1,-2,3,-4,5,-6,6].map((v,j)=>(i+k+j)%3? v:0);p.generateName();
  }
  const ally=actors[u].getAlly();if(ally&&i%5===0)ally.hp=Math.max(1,Math.floor(ally.hp/2));
  pm.clearAllPhases();pm.pushNew("MessagePhase","anchor");pm.currentPhase=pm.create("MovePhase",actors[0],[2],new PokemonMove(MoveId.SPLASH),MoveUseMode.NORMAL);
  battle.battleSeed=`trace-passive-${seed}-${i}`;battle.battleSeedState=null;Phaser.Math.RND.sow([`trace-passive-${seed}-${i}`]);battle.randSeedInt(2);
  const before=actors.map(p=>snapshot(p).join(" ")).join(";"),a0=actors[u].getAbility().id,p0=actors[u].hasPassive()?actors[u].getPassiveAbility().id:0;
  write([`C ${i} ${u} ${+simulated} ${mode} ${+single}`,`W ${scene.waveSeed}`,`R ${rng(Phaser.Math.RND.state())}`,`B ${rng(battle.battleSeedState)}`,...actors.map((p,k)=>`I ${k} ${snapshot(p).join(" ")}`)]);
  if(mode===1)applyOnGainAbAttrs({pokemon:actors[u],simulated,passive:false});else if(mode===2)applyOnGainAbAttrs({pokemon:actors[u],simulated,passive:true});else applyAbAttrs("PostSummonAbAttr",{pokemon:actors[u],simulated});
  changed+=+(before!==actors.map(p=>snapshot(p).join(" ")).join(";"));abilityChanged+=+(a0!==actors[u].getAbility().id);passiveChanged+=+(p0!==(actors[u].hasPassive()?actors[u].getPassiveAbility().id:0));
  shows+=pm.phaseQueue.levels.flat().filter((p:any)=>p.phaseName==="ShowAbilityPhase"&&p.passive).length;
  write([...actors.map((p,k)=>`O ${k} ${snapshot(p).join(" ")}`),...queues(),`RO ${rng(Phaser.Math.RND.state())}`,`BO ${rng(battle.battleSeedState)}`,"E"]);
 }
 const need=N/64;if(counts[0]<need||counts[1]<need||changed<4*need||abilityChanged<need||passiveChanged<need||shows<need)throw Error(`coverage ${counts}/${changed}/${abilityChanged}/${passiveChanged}/${shows}`);
 write([`TRACE_PASSIVE_COMPLETE ${N}`]);fs.closeSync(fd);console.log(`TRACE_PASSIVE applies=${counts} changed=${changed} ability=${abilityChanged} passive=${passiveChanged} passiveBars=${shows}`);
},900000);
'''
Path(sys.argv[1]).write_text(s)
