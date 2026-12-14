#!/usr/bin/env python3
"""Replay the retained Trace results (as ability and as passive) and the hand-worked host test; require compiled production faults to fail.
The retained file holds the message texts upstream's locales gave; they are compared only when TURNTEST_LOCALES names those locale files."""
from pathlib import Path
import gzip,os,subprocess,sys,tempfile
r=Path(__file__).resolve().parents[1]
env=os.environ.copy()
if 'TURNTEST_LOCALES' not in env: env['TRACE_PASSIVE_NO_TEXT']='1'
runner=r/'build/trace-passive-test';host=r/'build/trace-passive-host-test'
fixture=Path(sys.argv[1]) if len(sys.argv)>1 else r/'tests/fixtures/trace-passive.native.txt.gz'
sources={n:(r/'src'/n).read_text() for n in ['ab_attrs.c','pokemon.c','phases.c','engine.c']}
faults=[];needs_text=set()
def fault(name,file,old,new,text=False):
 assert sources[file].count(old)==1,(name,sources[file].count(old))
 faults.append((name,file,sources[file].replace(old,new,1)))
 if text: needs_text.add(name)
pick='c->trace_ability = c->passive && pr_has_passive(bt, tg[pick]) ? pr_get_passive_ability(tg[pick]) : tg[pick]->ability;'
fault('target-passive-ignored','ab_attrs.c',pick,'c->trace_ability = tg[pick]->ability;')
fault('target-passive-without-has-passive','ab_attrs.c','c->passive && pr_has_passive(bt, tg[pick]) ?','c->passive ?')
fault('passive-copied-as-ability','ab_attrs.c','c->trace_ability, c->passive);','c->trace_ability, false);')
fault('ability-copied-as-passive','ab_attrs.c','c->trace_ability, c->passive);','c->trace_ability, true);')
fault('lose-wrong-side','ab_attrs.c','pr_ab_params lose = {.pokemon = p, .move = -1, .only = passive ? 2 : 1};','pr_ab_params lose = {.pokemon = p, .move = -1, .only = 1};')
fault('gain-wrong-side','ab_attrs.c','.only = passive ? 2 : 1, .on_gain = true};','.only = 1, .on_gain = true};')
fault('gain-both-sides','ab_attrs.c','.only = passive ? 2 : 1, .on_gain = true};','.only = 0, .on_gain = true};')
fault('override-not-stored','ab_attrs.c','        p->passive_override = ability;\n','')
fault('passive-not-updated','ab_attrs.c','        p->passive = pr_get_passive_ability(p);                          /* a NONE override reads as undefined: the natural passive */\n','')
fault('message-names-target-ability','ab_attrs.c','c->msg_target ? c->trace_ability : 0','c->msg_target ? c->msg_target->ability : 0',text=True)
fault('guard-lost-none','ab_attrs.c','GATE(c->trace_ability != 0 && c->trace_ability != ABILITY_ID_TRACE);','GATE(c->trace_ability != ABILITY_ID_TRACE);')
fault('guard-lost-trace','ab_attrs.c','GATE(c->trace_ability != 0 && c->trace_ability != ABILITY_ID_TRACE);','GATE(c->trace_ability != 0);')
fault('guard-lost','ab_attrs.c','GATE(c->trace_ability != 0 && c->trace_ability != ABILITY_ID_TRACE);','GATE(true);')
fault('override-ignored','pokemon.c','    if (p->passive_override) return p->passive_override;                /* summonData.passiveAbility, before customPokemonData.passive */\n','')
fault('custom-before-override','pokemon.c','    if (p->passive_override) return p->passive_override;                /* summonData.passiveAbility, before customPokemonData.passive */\n    if (p->custom_passive >= 0) return (uint16_t)p->custom_passive;\n','    if (p->custom_passive >= 0) return (uint16_t)p->custom_passive;\n    if (p->passive_override) return p->passive_override;\n')
fault('reset-keeps-override','phases.c','        p->passive_override = 0;\n','')
fault('reset-keeps-passive','phases.c','        p->passive = pr_get_passive_ability(p);\n    }\n    p->temporary_fusion_species = 0;','    }\n    p->temporary_fusion_species = 0;')
fault('reset-never','phases.c','    if (p->passive_override) {                                          /* a passive gained by Trace is lost with the summon data */','    if (false) {')
fault('display-natural-passive','engine.c','e->pool[ph].anim = passive ? pr_get_passive_ability(p) : p->ability;','e->pool[ph].anim = passive ? (uint16_t)(p->custom_passive >= 0 ? p->custom_passive : pr_pokemon_base_form(p)->passive) : p->ability;')
flags=['-O2','-std=c99','-ffp-contract=off',*['-I'+str(r/p) for p in ['include','gen/out','build']]]
with tempfile.TemporaryDirectory(prefix='trace-passive-guards-') as tmp:
 d=Path(tmp);trace=d/'trace.txt';trace.write_bytes(gzip.decompress(fixture.read_bytes()))
 subprocess.run([runner,trace],check=True,env=env);subprocess.run([host],check=True)
 for name,file,changed in faults:
  src=d/file;src.write_text(changed);obj=d/'fault.o'
  subprocess.run(['gcc',*flags,'-c',src,'-o',obj],check=True,capture_output=True)
  caught=[]
  for label,test,args in [('replay',r/'tests/trace-passive-test.c',[trace]),('host',r/'tests/trace-passive-host-test.c',[])]:
   exe=d/('fault-'+label)
   extra=['-I'+str(d)] if label=='replay' else []
   subprocess.run(['gcc',*flags,*extra,test,obj,r/'build/libprcore.a','-lm','-o',exe],check=True,capture_output=True)
   p=subprocess.run([exe,*args],env=env,capture_output=True,timeout=300)
   if p.returncode!=0: caught.append(label)
  if not caught and name in needs_text and 'TURNTEST_LOCALES' not in env: print(name,'needs the locale files: skipped',flush=True);continue
  assert caught,name
  print(name,'caught by',','.join(caught),flush=True)
 data=trace.read_bytes();first,rest=data.split(b'\n',1);bad=d/'bad.txt';count=0
 def reject(name,changed):
  global count
  bad.write_bytes(changed);p=subprocess.run([runner,bad],env=env,capture_output=True);assert p.returncode==2,(name,p.returncode);count+=1;print(name,'rejected',flush=True)
 reject('version',first.replace(b'TRACE_PASSIVE 1 ',b'TRACE_PASSIVE 2 ')+b'\n'+rest)
 reject('small',b'TRACE_PASSIVE 1 2047 777\n'+rest)
 reject('footer',data.rsplit(b'TRACE_PASSIVE_COMPLETE ',1)[0]+b'TRACE_PASSIVE_COMPLETE 1\n')
 reject('trailing',data+b'JUNK\n')
 for name,prefix,col,value in [('fractional-case',b'C ',1,b'0.5'),('actor',b'C ',2,b'4'),('simulation',b'C ',3,b'2'),('mode',b'C ',4,b'3'),('single',b'C ',5,b'2')]:
  a=data.index(b'\nC '+prefix[2:])+1 if False else data.index(b'\n'+prefix)+1;b=data.index(b'\n',a);row=data[a:b].split();row[col]=value;reject(name,data[:a]+b' '.join(row)+data[b:])
 print(f'{len(faults)} compiled production faults caught; {count} malformed captures rejected')
