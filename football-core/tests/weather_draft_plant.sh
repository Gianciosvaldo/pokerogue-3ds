#!/bin/sh
# The draft's weather dots and ability picker: show weather_draft_test and live_screen_test can fail. Each plant changes one thing in football-core/src (football_weather.c,
# football_weather_draft.c, football_roster.c) or game/source/football_draft.c and football_live_screen.c (all restored afterwards, even on an interrupt), rebuilds the test that covers it and
# runs it; every changed copy must fail it (a non-zero exit from a test that built). The Makefile's weather-draft-test and live-screen-test targets are the ones it runs.
# Usage: football-core/tests/weather_draft_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
S="$ROOT/game/source/football_live_screen.c"
DR="$ROOT/game/source/football_draft.c"
D="$ROOT/football-core/src/football_weather_draft.c"
W="$ROOT/football-core/src/football_weather.c"
R="$ROOT/football-core/src/football_roster.c"
WORK=${WORK:-/tmp/weather-draft-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$S" "$WORK/screen.orig"; cp "$D" "$WORK/draft.orig"; cp "$W" "$WORK/weather.orig"; cp "$R" "$WORK/roster.orig"; cp "$DR" "$WORK/draft_screen.orig"
restore() { cp "$WORK/draft_screen.orig" "$DR"; cp "$WORK/screen.orig" "$S"; cp "$WORK/draft.orig" "$D"; cp "$WORK/weather.orig" "$W"; cp "$WORK/roster.orig" "$R"; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name file old new target
  NAME=$1; FILE=$2; OLD=$3; NEW=$4; TARGET=$5
  if [ -n "${ONLY:-}" ] && ! echo " $ONLY " | grep -q " $NAME "; then return; fi   # ONLY="name name": try just those while writing a plant
  restore
  python3 -I - "$FILE" "$OLD" "$NEW" <<'PY' || { echo "$NAME: the change didn't apply exactly once"; exit 2; }
import sys
p, old, new = sys.argv[1:4]
s = open(p).read()
if s.count(old) != 1:
    sys.exit(1)
open(p, "w").write(s.replace(old, new))
PY
  rm -rf "$WORK/build"
  make -C "$ROOT/football-core" BUILD="$WORK/build" "$TARGET" >"$WORK/out.txt" 2>&1
  st=$?
  if grep -q 'error:' "$WORK/out.txt"; then echo "$NAME: the changed copy doesn't build"; grep 'error:' "$WORK/out.txt" | head -3; exit 2; fi
  total=$((total + 1))
  echo "$NAME: exit $st, $(grep -m1 'Assertion\|Abort\|got ' "$WORK/out.txt" | cut -c1-140)"
  [ "$st" != 0 ] || fails=$((fails + 1))
}
WD=weather-draft-test; LS=live-screen-test
# What an ability brings
plant role-sets-as-uses   "$W" '            role=FB_ROLE_SETS;' '            role=FB_ROLE_USES;' $WD
plant role-clears-as-sets "$W" 'role=FB_ROLE_CLEARS;p="Clears the weather";t="Clear";' 'role=FB_ROLE_SETS;p="Clears the weather";t="Clear";' $WD
plant role-uses-lost      "$W" '{role=FB_ROLE_USES;p=uses[i].phrase;t=uses[i].tag;break;}' '{role=FB_ROLE_NONE;p=uses[i].phrase;t=uses[i].tag;break;}' $WD
plant phrase-sets         "$W" '"Sets %s"' '"Set %s"' $WD
plant phrase-clear        "$W" 'p="Clears the weather"' 'p="Clears weather"' $WD
plant tag-swift-swim      "$W" '{ABILITY_ID_SWIFT_SWIM,"Faster in Rain","Rain"}' '{ABILITY_ID_SWIFT_SWIM,"Faster in Rain","Sun"}' $WD
plant tag-terrain         "$W" '"","Electric","Grassy","Misty","Psychic"' '"","Grassy","Electric","Misty","Psychic"' $WD
plant tag-weather         "$W" '"","Sun","Rain","Sand","Snow","Wind"' '"","Rain","Sun","Sand","Snow","Wind"' $WD
plant uses-no-levitate    "$W" '{ABILITY_ID_LEVITATE,"Ignores every terrain","Terrain"},' '' $WD
plant uses-no-rain-dish   "$W" '{ABILITY_ID_RAIN_DISH,"Tougher in Rain","Rain"},' '' $WD
plant uses-no-solar-power "$W" '{ABILITY_ID_SOLAR_POWER,"Shrugs off the sun","Sun"},' '' $WD
plant uses-no-protosynthesis "$W" '{ABILITY_ID_PROTOSYNTHESIS,"Best attribute up in Harsh sunlight","Sun"},' '' $WD
plant uses-no-quark-drive "$W" '{ABILITY_ID_QUARK_DRIVE,"Best attribute up on Electric Terrain","Electric"},' '' $WD
plant uses-flash-fire-back "$W" '{ABILITY_ID_WELL_BAKED_BODY,"Shrugs off the sun","Sun"},' '{ABILITY_ID_WELL_BAKED_BODY,"Shrugs off the sun","Sun"},{ABILITY_ID_FLASH_FIRE,"Shrugs off the sun","Sun"},' $WD
plant text-not-cut        "$W" 'if(phrase && psize)snprintf(phrase,psize,"%s",p);' 'if(phrase && psize)snprintf(phrase,psize+8,"%s",p);' $WD
plant text-no-tag         "$W" 'if(tag && tsize)snprintf(tag,tsize,"%s",t);' 'if(tag && tsize)snprintf(tag,tsize,"%s",t[0]?"":t);' $WD
# Which ability a slot is, and which ones can be drafted
plant slot-no-hidden      "$W" 'return !f?0:slot==2 && f->ability_hidden?f->ability_hidden:slot>=1 && f->ability2?f->ability2:f->ability1;' 'return !f?0:slot>=1 && f->ability2?f->ability2:f->ability1;' $WD
plant slot-no-second      "$W" 'return !f?0:slot==2 && f->ability_hidden?f->ability_hidden:slot>=1 && f->ability2?f->ability2:f->ability1;' 'return !f?0:slot==2 && f->ability_hidden?f->ability_hidden:f->ability1;' $WD
plant starter-slot-zero   "$R" 'starter.ability_index=(uint8_t)slot;' 'starter.ability_index=(uint8_t)0;' $WD
plant starter-first-only  "$R" 'for(unsigned slot=0;slot<3;++slot)if(football_roster_starter_slot' 'for(unsigned slot=0;slot<1;++slot)if(football_roster_starter_slot' $WD
plant starter-bad-slot    "$R" '!profile || !out || slot>2 ||' '!profile || !out ||' $WD
plant abilities-repeat    "$D" '        if(seen)continue;' '        if(seen&&0)continue;' $WD
plant abilities-no-slot   "$D" '        gc_starter starter;
        if(!football_roster_starter_slot(profile,species,slot,&starter))continue;' '        gc_starter starter;
        if(0&&!football_roster_starter_slot(profile,species,slot,&starter))continue;' $WD
plant abilities-from-form "$D" 'football_weather_slot_ability(species,0,slot);
        bool seen' 'football_weather_slot_ability(species,0,0);
        bool seen' $WD
# What it evolves into
plant later-one-step      "$D" '    if(depth>=4)return;' '    if(depth>=1)return;' $WD
plant later-wrong-slot    "$D" 'e->evo_form>0?(unsigned)e->evo_form:0,slot,passive,' 'e->evo_form>0?(unsigned)e->evo_form:0,0,passive,' $WD
plant later-weakest       "$D" 'if(role>out->later){' 'if(role<out->later){' $WD
plant later-not-deeper    "$D" '            later(e->species,slot,passive,depth+1,out);' '' $WD
plant note-no-now         "$D" 'out->now=(uint8_t)best_of(species,0,slot,passive,&ability,&is_passive);' 'out->now=0;best_of(species,0,slot,passive,&ability,&is_passive);' $WD
plant summary-first-slot  "$D" '    for(unsigned i=0;i<n;++i){
        FootballWeatherNote note;' '    for(unsigned i=0;i<1 && i<n;++i){
        FootballWeatherNote note;' $WD
plant summary-no-later    "$D" '        if(note.later>out->later){' '        if(0&&note.later>out->later){' $WD
plant summary-no-now      "$D" '        if(note.now>out->now){' '        if(0&&note.now>out->now){' $WD
# The list's weather dots (the role of each species: its own ability, and what it evolves into)
plant role-never          "$DR" 'e->role=note.now>note.later?note.now:note.later;' 'e->role=0;' $LS
plant role-no-later       "$DR" 'e->role=note.now>note.later?note.now:note.later;' 'e->role=note.now;' $LS
plant role-no-now         "$DR" 'e->role=note.now>note.later?note.now:note.later;' 'e->role=note.later;' $LS
plant role-weakest        "$DR" 'e->role=note.now>note.later?note.now:note.later;' 'e->role=note.now<note.later?note.now:note.later;' $LS
plant role-wrong-summary  "$DR" 'football_weather_draft_summary(profile,id,&note);' 'football_weather_draft_summary(profile,150,&note);' $LS
# The ability picker
plant cycle-stays         "$DR" 'D.ability_slot=slots[(pick+1)%n];' 'D.ability_slot=slots[pick];' $LS
plant cycle-no-wrap       "$DR" 'D.ability_slot=slots[(pick+1)%n];' 'D.ability_slot=slots[pick+1<n?pick+1:pick];' $LS
plant cycle-single        "$DR" '    if(n<2)return false;' '    if(n<1)return false;' $LS
plant cycle-forgotten     "$DR" 'D.ability_for=species;D.ability_slot' 'D.ability_for=0;D.ability_slot' $LS
plant pick-ignored        "$DR" 'return football_roster_starter_slot(D.profile,species,slots[pick],out);' 'return football_roster_starter_slot(D.profile,species,slots[0],out);' $LS
plant pick-any-species    "$DR" 'if(D.ability_for==species)for(unsigned i=0;i<n;++i)' 'if(1)for(unsigned i=0;i<n;++i)' $LS
plant select-only         "$DR" 'case BTN_STATS:case BTN_CYCLE_ABILITY:return cycle_ability()' 'case BTN_STATS:return cycle_ability()' $LS
plant zr-only             "$DR" 'case BTN_STATS:case BTN_CYCLE_ABILITY:return cycle_ability()' 'case BTN_CYCLE_ABILITY:return cycle_ability()' $LS
plant cycle-silent        "$S" 'else if(r==FD_REFUSED)sound(FB_SND_UI_ERROR);' 'else if(r==FD_REFUSED)sound(FB_SND_UI_MOVE);' $LS
plant tap-ability-ignored "$DR" 'if(inside(x,y,ABILITY_X,BAND_Y,ABILITY_W,BAND_H))return cycle_ability()' 'if(0&&inside(x,y,ABILITY_X,BAND_Y,ABILITY_W,BAND_H))return cycle_ability()' $LS
plant button-no-count     "$DR" '        if(n>1)snprintf(text,sizeof text,"%s (%u/%u)",name && name[0]?name:"Ability",pick+1,n);' '        if(0&&n>1)snprintf(text,sizeof text,"%s (%u/%u)",name && name[0]?name:"Ability",pick+1,n);' $LS
plant button-wrong-number "$DR" '"%s (%u/%u)",name && name[0]?name:"Ability",pick+1,n)' '"%s (%u/%u)",name && name[0]?name:"Ability",pick,n)' $LS
plant button-wrong-ability "$DR" 'const char *name=n?i18n_ability_name(abilities[pick]):NULL;' 'const char *name=n?i18n_ability_name(abilities[0]):NULL;' $LS
plant line-never          "$DR" '    if(n){
        const char *name=i18n_ability_name(abilities[pick]);' '    if(0&&n){
        const char *name=i18n_ability_name(abilities[pick]);' $LS
plant line-no-count       "$DR" '        if(n>1)snprintf(text,sizeof text,"Ability: %s (%u/%u)"' '        if(0&&n>1)snprintf(text,sizeof text,"Ability: %s (%u/%u)"' $LS
plant line-wrong-number   "$DR" '"Ability: %s (%u/%u)",name && name[0]?name:"?",pick+1,n)' '"Ability: %s (%u/%u)",name && name[0]?name:"?",pick,n)' $LS
plant line-wrong-ability  "$DR" '        const char *name=i18n_ability_name(abilities[pick]);' '        const char *name=i18n_ability_name(abilities[0]);' $LS
# The tip
plant tip-never           "$DR" '    if(n && (note.now || note.later)){' '    if(0&&n && (note.now || note.later)){' $LS
plant tip-no-now          "$DR" '        else if(note.now)snprintf(tip,' '        else if(0&&note.now)snprintf(tip,' $LS
plant tip-no-later        "$DR" '        else snprintf(tip,sizeof tip,"As %.14s' '        else if(0)snprintf(tip,sizeof tip,"As %.14s' $LS
plant tip-no-once         "$DR" 'once_later=note.later==FB_ROLE_USES?"":", once a game";' 'once_later="";' $LS
plant tip-later-once-always "$DR" 'once_later=note.later==FB_ROLE_USES?"":", once a game";' 'once_later=", once a game";' $LS
plant tip-uses-once       "$DR" 'const char *once_now=note.now==FB_ROLE_USES?"":", once a game",' 'const char *once_now=", once a game",' $LS
plant tip-set-no-once     "$DR" 'const char *once_now=note.now==FB_ROLE_USES?"":", once a game",' 'const char *once_now="",' $LS
plant tip-wrong-species   "$DR" '            later_name,passive_later,after?after:"",later,once_later);
        else if(note.now)' '            e->name,passive_later,after?after:"",later,once_later);
        else if(note.now)' $LS
plant tip-later-species   "$DR" '"As %.14s (%s%.14s): %.40s%s.",later_name,' '"As %.14s (%s%.14s): %.40s%s.",e->name,' $LS
plant tip-other-slot      "$DR" 'football_weather_draft_note(id,slots[pick],football_roster_passive_on(D.profile,id),&note);' 'football_weather_draft_note(id,slots[0],football_roster_passive_on(D.profile,id),&note);' $LS
# The passive (lorenzo 2026-12-20): on when unlocked AND enabled, carried by the drafted Pokemon, shown in the notes and the tip, offered by a member only
# when its own ability does nothing to the field, read from the roster mon for the home team only.
plant passive-not-drafted     "$R" '    starter.passive=football_roster_passive_on(profile,species);' '    starter.passive=false;' $WD
plant passive-needs-enabled   "$R" '(profile->starters[species].passive_attr&1u)==1u' '(profile->starters[species].passive_attr&3u)==3u' $WD
plant passive-enabled-only    "$R" '(profile->starters[species].passive_attr&1u)==1u' '(profile->starters[species].passive_attr&2u)==2u' $WD
plant passive-any-bit         "$R" '(profile->starters[species].passive_attr&1u)==1u' '(profile->starters[species].passive_attr&3u)!=0u' $WD
plant passive-always-on       "$R" 'return profile && species<=GC_MAX_SPECIES_ID && (profile->starters[species].passive_attr&1u)==1u;' 'return profile && species<=GC_MAX_SPECIES_ID;' $WD
plant note-ignores-passive    "$D" '    if(passive){ /* the passive shows' '    if(0&&passive){ /* the passive shows' $WD
plant note-passive-ties       "$D" 'if(other_role>role){id=other;' 'if(other_role>=role){id=other;' $WD
plant note-passive-lower      "$D" 'if(other_role>role){id=other;' 'if(other_role<role){id=other;' $WD
plant note-now-flag-lost      "$D" 'out->now_ability=(uint16_t)ability;out->now_passive=is_passive;' 'out->now_ability=(uint16_t)ability;out->now_passive=0;' $WD
plant note-later-flag-lost    "$D" 'out->later_species=e->species;out->later_passive=is_passive;' 'out->later_species=e->species;out->later_passive=0;' $WD
plant summary-passive-off     "$D" '    const bool passive=football_roster_passive_on(profile,species);' '    const bool passive=false;' $WD
plant summary-now-flag-lost   "$D" 'out->now_ability=note.now_ability;out->now_passive=note.now_passive;' 'out->now_ability=note.now_ability;' $WD
plant summary-later-flag-lost "$D" 'out->later_species=note.later_species;out->later_passive=note.later_passive;' 'out->later_species=note.later_species;' $WD
plant form-passive-none       "$W" '    return f?pr_species_passive(f->species,f->passive):0;' '    return 0*(f?1u:0u);' $WD
plant prepare-no-passive      "$W" 'm->passive[FB_HOME][i]=r->mon[i].b.passive_flag?pr_get_passive_ability(&r->mon[i].b):0;' 'm->passive[FB_HOME][i]=0;' $WD
plant prepare-passive-flag-ignored "$W" 'm->passive[FB_HOME][i]=r->mon[i].b.passive_flag?pr_get_passive_ability' 'm->passive[FB_HOME][i]=1?pr_get_passive_ability' $WD
plant away-has-passive        "$W" "m->passive[FB_AWAY][i]=0; /* the opponent's Pokemon have none */" 'm->passive[FB_AWAY][i]=m->passive[FB_HOME][i];' $WD
plant summoner-passive-never  "$W" '    if(m->passive[side][member] && football_field_ability(m->passive[side][member],&o)){o.passive=1;' '    if(0 && football_field_ability(m->passive[side][member],&o)){o.passive=1;' $WD
plant summoner-passive-unmarked "$W" 'football_field_ability(m->passive[side][member],&o)){o.passive=1;' 'football_field_ability(m->passive[side][member],&o)){o.passive=0;' $WD
plant summoner-passive-first  "$W" '    if(football_field_ability(m->ability[side][member],&o)){if(out)*out=o;return true;}' '    if(0 && football_field_ability(m->ability[side][member],&o)){if(out)*out=o;return true;}' $WD
plant options-ability-only    "$W" '|| !football_weather_summoner(m,side,i,&o))continue;' '|| !football_field_ability(m->ability[side][i],&o))continue;' $WD
plant tip-passive-not-said    "$DR" 'const char *passive_now=note.now_passive?"Passive ":"",' 'const char *passive_now="",' $LS
plant tip-passive-flag        "$DR" 'football_weather_draft_note(id,slots[pick],football_roster_passive_on(D.profile,id),&note);' 'football_weather_draft_note(id,slots[pick],false,&note);' $LS
plant row-passive-not-said    "$S" 'op->passive?"%s (%s, passive): %s":"%s (%s): %s"' '"%s (%s): %s"' $LS
# Steam Engine, Sand Veil and Sand Force on the draft, and the pieces an effect is told in (his card, 2026-12-22)
plant uses-no-steam-engine             "$W" '{ABILITY_ID_STEAM_ENGINE,"Faster in Rain and sun","Rain"},' '' $WD
plant uses-no-sand-veil                "$W" '{ABILITY_ID_SAND_VEIL,"Elusive in a Sandstorm","Sand"},' '' $WD
plant uses-no-sand-force               "$W" '{ABILITY_ID_SAND_FORCE,"Stronger in a Sandstorm","Sand"},' '' $WD
plant phrase-steam-engine              "$W" '"Faster in Rain and sun"' '"Faster in Rain"' $WD
plant tag-sand-veil                    "$W" '{ABILITY_ID_SAND_VEIL,"Elusive in a Sandstorm","Sand"}' '{ABILITY_ID_SAND_VEIL,"Elusive in a Sandstorm","Rain"}' $WD
plant standout-two-points              "$D" 'STANDS_OUT=3' 'STANDS_OUT=2' $WD
plant standout-four-points             "$D" 'STANDS_OUT=3' 'STANDS_OUT=4' $WD
plant standout-first-only              "$D" 'for(unsigned k=1;k<5;++k)if(magnitude(effect->delta[k])>magnitude(effect->delta[top]))top=k;' '' $WD
plant standout-signed                  "$D" 'static int magnitude(int8_t d){return d<0?-d:d;}' 'static int magnitude(int8_t d){return d;}' $WD
plant standout-not-skipped             "$D" '"Physical",effect->delta,0,5,skip);' '"Physical",effect->delta,0,5,8);' $WD
plant standout-label                   "$D" 'skip<8?"Other physical":"Physical"' '"Physical"' $WD
plant standout-not-first               "$D" 'if(magnitude(effect->delta[top])-second>=STANDS_OUT){alone(&out[n++],top,effect->delta[top]);skip=top;}
        group(&out[n++],skip<8?"Other physical":"Physical",effect->delta,0,5,skip);from=5;' 'group(&out[n++],"Physical",effect->delta,0,5,8+0*skip);from=5;' $WD
plant alone-sign                       "$D" 'snprintf(out->text,sizeof out->text,"%s %+d",labels[k],delta);out->sign=delta<0?-1:1;' 'snprintf(out->text,sizeof out->text,"%s %+d",labels[k],delta);out->sign=1;' $WD
plant others-at-four                   "$D" 'if(every && most>=5){' 'if(every && most>=4){' $WD
plant others-at-six                    "$D" 'if(every && most>=5){' 'if(every && most>=6){' $WD
plant others-with-a-zero               "$D" 'for(unsigned i=0;i<8;++i)every&=effect->delta[i]!=0;' '' $WD
plant others-sign                      "$D" 'snprintf(out[n].text,sizeof out[n].text,"Others %+d",common);out[n].sign=common<0?-1:1;' 'snprintf(out[n].text,sizeof out[n].text,"Others %+d",common);out[n].sign=1;' $WD
plant others-label                     "$D" '"Others %+d"' '"Rest %+d"' $WD
plant others-odd-ones-lost             "$D" 'for(unsigned i=0;i<8;++i)if(effect->delta[i]!=common)alone(&out[n++],i,effect->delta[i]);' '' $WD
echo "$((total - fails)) of $total plants were caught"
[ "$fails" = 0 ]
