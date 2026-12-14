import { BattleScene } from "#app/battle-scene";
import { speciesDataRegistry } from "#app/global-species-data-registry";
import { Egg } from "#data/egg";
import { getSameSpeciesEggCandyCounts } from "#balance/starters";
import { EggSourceType } from "#enums/egg-source-types";
import { variantData } from "#sprites/variant";
import { GameManager } from "#test/framework/game-manager";
import Phaser from "phaser";
import { expect,it,vi } from "vitest";
import * as fs from "node:fs";
it("native same-species prices and Egg constructor",async()=>{
 const native=BattleScene.prototype.randBattleSeedInt;
 const g=new GameManager(new Phaser.Game({type:Phaser.HEADLESS}));await g.classicMode.startBattle(1);const gd=(g.scene as any).gameData;
 BattleScene.prototype.randBattleSeedInt=native;
 Object.assign(variantData,JSON.parse(fs.readFileSync("assets/images/pokemon/variant/_masterlist.json","utf8")));
 const state=(r:any)=>r.state().replace(/^!rnd,/,"").split(",").map(Number).join(" ");
 const ids=speciesDataRegistry.getAllStarters().sort((a,b)=>a-b);expect(ids).toHaveLength(572);
 const out=["SPECIES_EGGS 1 572"],meta:string[]=[];let rows=0,shiny=0,variants=0,rare=0;
 const sceneBefore=state(Phaser.Math.RND);
 for(const id of ids){
  const cost=speciesDataRegistry.getStarterCost(id),tier=speciesDataRegistry.getEggTier(id),hasVariants=+speciesDataRegistry.getSpecies(id).hasVariants();
  out.push(`S ${id} ${tier} ${hasVariants}`);meta.push(` {${id},${tier},${hasVariants}},`);
  out.push(`P ${id} ${getSameSpeciesEggCandyCounts(cost)}`);
  for(let k=0;k<8;k++){
   const entropy=new Phaser.Math.RandomDataGenerator([`species-egg-${id}-${k}`]);let draws=0;
   vi.spyOn(Math,"random").mockImplementation(()=>{draws++;return entropy.frac();});
   /* the pity counters, the variants already caught and the variants waiting in eggs: a fixed mix per (species, sample) */
   const sc=Math.imul(id*8+k+1,2654435761)>>>0,p0=[0,14,15,18,19,20][sc%6],p1=[0,0,9,10,11,12][(sc>>>4)%6],caughtVar=[0,32,64,96][(sc>>>8)%4],inEggs=[0,1,2,3][(sc>>>12)%4];
   gd.starterData[id].pity=[p0,p1];gd.dexData[id].caughtAttr=BigInt(157|caughtVar);
   gd.eggs=[];if(inEggs&1)gd.eggs.push({species:id,variantTier:1});if(inEggs&2)gd.eggs.push({species:id,variantTier:2});
   const before=state(entropy),timestamp=1792627200000;
   const e=new Egg({species:id,sourceType:EggSourceType.SAME_SPECIES_EGG,timestamp});
   expect(state(Phaser.Math.RND)).toBe(sceneBefore);
   out.push(`E ${id} ${p0} ${p1} ${157|caughtVar} ${inEggs} ${before} ${e.id} ${e.hatchWaves} ${e.tier} ${e.species} ${e.sourceType} ${e.variantTier} ${+e.isShiny} ${e.eggMoveIndex} ${+e.overrideHiddenAbility} ${e.timestamp} ${state(entropy)} ${draws} ${gd.starterData[id].pity[0]} ${gd.starterData[id].pity[1]}`);
   rows++;shiny+=+e.isShiny;variants+=+(e.variantTier>0);rare+=+(e.eggMoveIndex===3);
   vi.restoreAllMocks();
  }
 }
 expect(rows).toBe(4576);expect(shiny&&variants&&rare).toBeGreaterThan(0);
 out.push(`COMPLETE ${ids.length} ${rows} ${shiny} ${variants} ${rare}`);
 fs.writeFileSync(process.env.SPECIES_EGG_META_OUT??"/tmp/species-egg-info.inc","/* Registry of upstream v1.12.3.0 (0b777a9); regenerate with species-egg.producer.test.ts. */\nstatic const struct {uint16_t species;uint8_t tier;bool variants;} species_egg_info[]={\n"+meta.join("\n")+"\n};\n");
 fs.writeFileSync(process.env.SPECIES_EGG_OUT??"/tmp/species-eggs.txt",out.join("\n")+"\n");
},120000);
