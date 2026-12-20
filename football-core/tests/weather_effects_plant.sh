#!/bin/sh
# Weather and terrain effects: show weather_effects_test can fail. Each plant changes one thing in football-core/src/football_weather.c, football_live.c or
# football_live_special.c (restored afterwards, even on an interrupt), rebuilds weather_effects_test and runs it; every changed copy must fail the test
# (a non-zero exit from a test that built). The Makefile's weather-effects-test target is the one it runs.
# Usage: football-core/tests/weather_effects_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
W="$ROOT/football-core/src/football_weather.c"
L="$ROOT/football-core/src/football_live.c"
S="$ROOT/football-core/src/football_live_special.c"
WORK=${WORK:-/tmp/weather-effects-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$W" "$WORK/weather.orig"; cp "$L" "$WORK/live.orig"; cp "$S" "$WORK/special.orig"
restore() { cp "$WORK/weather.orig" "$W"; cp "$WORK/live.orig" "$L"; cp "$WORK/special.orig" "$S"; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name file old new
  NAME=$1; FILE=$2; OLD=$3; NEW=$4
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
  make -C "$ROOT/football-core" BUILD="$WORK/build" weather-effects-test >"$WORK/out.txt" 2>&1
  st=$?
  if grep -q 'error:' "$WORK/out.txt"; then echo "$NAME: the changed copy doesn't build"; grep 'error:' "$WORK/out.txt" | head -3; exit 2; fi
  total=$((total + 1))
  echo "$NAME: exit $st, $(grep -m1 'Assertion\|Abort\|got ' "$WORK/out.txt" | cut -c1-140)"
  [ "$st" != 0 ] || fails=$((fails + 1))
}
# Attributes of the weather
plant sun-water-raised          "$W" 'all_points(x,-t->sun_water_points);' 'all_points(x,t->sun_water_points);'
plant sun-water-fire-hit        "$W" ' && !is_type(m,s,i,POKEMON_TYPE_FIRE) && !sun_proof(m,s,i))' ' && !sun_proof(m,s,i))'
plant sun-proof-ignored         "$W" ' && !sun_proof(m,s,i))all_points' ' && (sun_proof(m,s,i) || 1))all_points'
plant chlorophyll-missing       "$W" 'if(has_ability(m,s,i,ABILITY_ID_CHLOROPHYLL))percent(x,A_SPD,t->speed_ability);' ''
plant dry-skin-sun-gains        "$W" 'percent(x,A_TAK,-t->heal_ability);percent(x,A_STA,-t->heal_ability);' 'percent(x,A_TAK,t->heal_ability);percent(x,A_STA,t->heal_ability);'
plant rain-fire-water-hit       "$W" ' && !is_type(m,s,i,POKEMON_TYPE_WATER))all_points(x,-t->rain_fire_points);' ')all_points(x,-t->rain_fire_points);'
plant swift-swim-missing        "$W" 'if(has_ability(m,s,i,ABILITY_ID_SWIFT_SWIM))percent(x,A_SPD,t->speed_ability);' ''
plant rain-dish-missing         "$W" 'if(has_ability(m,s,i,ABILITY_ID_RAIN_DISH) || has_ability(m,s,i,ABILITY_ID_DRY_SKIN)){' 'if(has_ability(m,s,i,ABILITY_ID_DRY_SKIN)){'
plant sand-steel-hit            "$W" 'else if(!is_type(m,s,i,POKEMON_TYPE_STEEL)){' 'else{'
plant sand-bonus-too-wide       "$W" 'for(unsigned k=A_SPD;k<=A_STA;++k)percent(x,k,t->sand_bonus);' 'for(unsigned k=A_SPD;k<=A_CTH;++k)percent(x,k,t->sand_bonus);'
plant sand-rush-missing         "$W" 'if(has_ability(m,s,i,ABILITY_ID_SAND_RUSH))percent(x,A_SPD,t->speed_ability);' ''
plant snow-ice-slowed           "$W" 'else percent(x,A_SPD,-t->snow_others_speed);' 'percent(x,A_SPD,-t->snow_others_speed);'
plant slush-rush-missing        "$W" 'if(has_ability(m,s,i,ABILITY_ID_SLUSH_RUSH))percent(x,A_SPD,t->speed_ability);' ''
plant ice-body-missing          "$W" 'if(has_ability(m,s,i,ABILITY_ID_ICE_BODY)){' 'if(0){'
plant winds-flying-slower       "$W" 'percent(x,A_SPD,t->winds_flying_speed);' 'percent(x,A_SPD,-t->winds_flying_speed);'
# Terrain
plant terrain-ungrounded-hit    "$W" 'if(!m->field.terrain || !grounded(m,s,i))return;' 'if(!m->field.terrain || !(grounded(m,s,i) || 1))return;'
plant levitate-grounded         "$W" 'return !is_type(m,side,member,POKEMON_TYPE_FLYING) && !has_ability(m,side,member,ABILITY_ID_LEVITATE);' 'return !is_type(m,side,member,POKEMON_TYPE_FLYING);'
plant grass-not-faster          "$W" 'percent(x,A_SPD,is_type(m,s,i,POKEMON_TYPE_GRASS)?t->grassy:-t->grassy);' 'percent(x,A_SPD,-t->grassy);'
plant electric-type-same        "$W" 'const float p=is_type(m,s,i,POKEMON_TYPE_ELECTRIC)?t->electric_type:t->electric_all;' 'const float p=t->electric_all;'
plant surge-surfer-missing      "$W" 'if(has_ability(m,s,i,ABILITY_ID_SURGE_SURFER))percent(x,A_SPD,t->speed_ability);' ''
plant misty-fairy-percent       "$W" 'all_points(x,t->misty_points);' 'all_percent(x,t->misty_points);'
plant misty-dragon-spared       "$W" 'if(is_type(m,s,i,POKEMON_TYPE_DRAGON))all_percent(x,-t->misty_dragon);' 'if(is_type(m,s,i,POKEMON_TYPE_DRAGON))all_percent(x,0);'
plant psychic-wrong-attribute   "$W" 'percent(x,A_CTH,t->psychic);percent(x,A_THA,t->psychic);' 'percent(x,A_CTH,t->psychic);percent(x,A_AGI,t->psychic);'
# The arithmetic and what is shown
plant floor-at-zero             "$W" '*v=(uint8_t)(f<1?1:f>99?99:f);' '*v=(uint8_t)(f<0?0:f>99?99:f);'
plant no-rounding               "$W" 'floorf(*v*x.mul[k]+.5f)' 'floorf(*v*x.mul[k])'
plant trend-upside-down         "$W" 'return sum>0?1:sum<0?-1:0;' 'return sum>0?-1:sum<0?1:0;'
# Lightning
plant lightning-not-for-electric "$W" 'is_type(m,side,a->roster,POKEMON_TYPE_ELECTRIC) || ' ''
plant lightning-without-rain    "$W" 'if(m->field.weather!=FB_WEATHER_RAIN || m->special)return;' 'if(m->special)return;'
plant lightning-on-kicks        "$W" 'if(m->field.weather!=FB_WEATHER_RAIN || m->special)return;' 'if(m->field.weather!=FB_WEATHER_RAIN)return;'
plant lightning-in-the-air      "$W" '|| m->special || m->flying || m->elapsed<m->zap_at' '|| m->special || m->elapsed<m->zap_at'
plant lightning-twice           "$W" 'if(m->zap_at<0 || m->zap_actor<22 ||' 'if(m->zap_at<0 ||'
plant paralysis-too-mild        "$W" 'return zap==1?football_weather_tuning.paralysis:zap==2?football_weather_tuning.overcharge:1.0f;' 'return zap==1?football_weather_tuning.overcharge:zap==2?football_weather_tuning.paralysis:1.0f;'
plant snap-not-rolled           "$L" 'm->undo_valid=false;football_weather_snap(m);' 'm->undo_valid=false;'
plant strike-not-stepped        "$L" '    football_weather_step(m);
' ''
plant zap-not-slowing           "$L" '*football_weather_zap_scale(a->zap);' ';'
# The slick ball, the kicks and the throws
plant water-slips-too           "$W" 'return m->field.weather==FB_WEATHER_RAIN && !is_type(m,a->home?FB_HOME:FB_AWAY,a->roster,POKEMON_TYPE_WATER);' 'return m->field.weather==FB_WEATHER_RAIN && (a->home || 1);'
plant fumble-base-moved         "$W" 'football_weather_tuning.rain_fumble:8u;' 'football_weather_tuning.rain_fumble:9u;'
plant fumble-hook-removed       "$L" '<football_weather_fumble(m,carrier)' '<8'
plant drop-hook-removed         "$L" '+football_weather_contested_drop(m,&m->actors[receiver])' ''
plant fg-yards-ignored          "$W" 'return slick(m,kicker)?football_weather_tuning.rain_fg_yards:0;' 'return slick(m,kicker)?0:0;'
plant fg-range-kept             "$S" '(float)football_live_fg_distance(m)+football_weather_fg_yards(m,&m->actors[base(m->rules.offense)])<=FG_MAX_DISTANCE' '(float)football_live_fg_distance(m)<=FG_MAX_DISTANCE'
plant extra-point-in-rain       "$S" 'make_chance(m,20,false)' 'make_chance(m,20,true)'
plant sun-scatter-fire-qb       "$W" ' && !is_type(m,qb->home?FB_HOME:FB_AWAY,qb->roster,POKEMON_TYPE_FIRE))error+=' ' && (qb->home || 1))error+='
plant deep-starts-at-zero       "$W" 'if(range<t->deep_yards)return error;' 'if(range<0)return error;'
plant winds-pass-plain          "$W" 'error=error*(1+t->winds_pass_scale)+range*t->winds_pass_extra;' 'error=error*(1+t->winds_pass_scale);'
plant throw-hook-removed        "$L" '    error=football_weather_pass_error(m,qb,range,error);
' ''
plant goal-wind-ignored         "$S" ')+swing;' ')+swing*0;'
plant punt-wind-ignored         "$S" 'jitter(m)*4+swing,22,68);' 'jitter(m)*4+swing*0,22,68);'
plant wind-draws-always         "$W" 'float football_weather_goal_swing(FootballLive *m)
{
    if(m->field.weather!=FB_WEATHER_WINDS)return 0;' 'float football_weather_goal_swing(FootballLive *m)
{'
plant apply-not-called          "$L" '    football_weather_apply(m);          /* the field'"'"'s changes first, then Film Study'"'"'s on the defense */
' ''
# Protosynthesis, Quark Drive and Flash Fire (his card, 2026-12-20)
plant protosynthesis-missing    "$W" '        if(has_ability(m,s,i,ABILITY_ID_PROTOSYNTHESIS))percent(x,best_attribute(m,s,i),t->best_ability);
' ''
plant protosynthesis-wrong-size "$W" 'if(has_ability(m,s,i,ABILITY_ID_PROTOSYNTHESIS))percent(x,best_attribute(m,s,i),t->best_ability);' 'if(has_ability(m,s,i,ABILITY_ID_PROTOSYNTHESIS))percent(x,best_attribute(m,s,i),t->heal_ability);'
plant protosynthesis-speed-only "$W" 'if(has_ability(m,s,i,ABILITY_ID_PROTOSYNTHESIS))percent(x,best_attribute(m,s,i),t->best_ability);' 'if(has_ability(m,s,i,ABILITY_ID_PROTOSYNTHESIS))percent(x,A_SPD,t->best_ability);'
plant drive-boosts-in-sun       "$W" 'if(has_ability(m,s,i,ABILITY_ID_PROTOSYNTHESIS))percent' 'if(has_ability(m,s,i,ABILITY_ID_PROTOSYNTHESIS) || has_ability(m,s,i,ABILITY_ID_QUARK_DRIVE))percent'
plant protosynthesis-exempt     "$W" 'ABILITY_ID_FLOWER_GIFT,
        ABILITY_ID_HEATPROOF' 'ABILITY_ID_FLOWER_GIFT,ABILITY_ID_PROTOSYNTHESIS,
        ABILITY_ID_HEATPROOF'
plant flash-fire-exempt         "$W" 'ABILITY_ID_THICK_FAT,ABILITY_ID_WELL_BAKED_BODY};' 'ABILITY_ID_THICK_FAT,ABILITY_ID_FLASH_FIRE,ABILITY_ID_WELL_BAKED_BODY};'
plant best-is-lowest            "$W" 'if(*attr(&base,k)>*attr(&base,best))best=k;' 'if(*attr(&base,k)<*attr(&base,best))best=k;'
plant best-is-last-of-a-tie     "$W" 'if(*attr(&base,k)>*attr(&base,best))best=k;' 'if(*attr(&base,k)>=*attr(&base,best))best=k;'
plant best-skips-throwing       "$W" 'for(unsigned k=A_AGI;k<A_COUNT;++k)if(*attr(&base,k)' 'for(unsigned k=A_AGI;k<A_THP;++k)if(*attr(&base,k)'
plant quark-drive-missing       "$W" '    if(m->field.terrain==FB_TERRAIN_ELECTRIC && has_ability(m,s,i,ABILITY_ID_QUARK_DRIVE))percent(x,best_attribute(m,s,i),t->best_ability);
' ''
plant quark-drive-wrong-size    "$W" 'ABILITY_ID_QUARK_DRIVE))percent(x,best_attribute(m,s,i),t->best_ability);' 'ABILITY_ID_QUARK_DRIVE))percent(x,best_attribute(m,s,i),t->heal_ability);'
plant quark-drive-any-terrain   "$W" 'if(m->field.terrain==FB_TERRAIN_ELECTRIC && has_ability(m,s,i,ABILITY_ID_QUARK_DRIVE))' 'if(m->field.terrain && has_ability(m,s,i,ABILITY_ID_QUARK_DRIVE))'
plant quark-drive-grounded-only "$W" '    if(m->field.terrain==FB_TERRAIN_ELECTRIC && has_ability(m,s,i,ABILITY_ID_QUARK_DRIVE))percent(x,best_attribute(m,s,i),t->best_ability);
    if(!m->field.terrain || !grounded(m,s,i))return;' '    if(!m->field.terrain || !grounded(m,s,i))return;
    if(m->field.terrain==FB_TERRAIN_ELECTRIC && has_ability(m,s,i,ABILITY_ID_QUARK_DRIVE))percent(x,best_attribute(m,s,i),t->best_ability);'
# A passive does what the same ability does (lorenzo 2026-12-20): every place the effects read an ability reads the passive too.
plant passive-ignored         "$W" 'return m->ability[side][member]==ability || m->passive[side][member]==ability;}' 'return m->ability[side][member]==ability;}'
plant passive-only            "$W" 'return m->ability[side][member]==ability || m->passive[side][member]==ability;}' 'return m->passive[side][member]==ability;}'
plant passive-wrong-slot      "$W" 'return m->ability[side][member]==ability || m->passive[side][member]==ability;}' 'return m->ability[side][member]==ability || m->passive[side][0]==ability;}'
plant passive-chlorophyll     "$W" 'if(has_ability(m,s,i,ABILITY_ID_CHLOROPHYLL))' 'if(m->ability[s][i]==ABILITY_ID_CHLOROPHYLL)'
plant passive-protosynthesis  "$W" 'if(has_ability(m,s,i,ABILITY_ID_PROTOSYNTHESIS))' 'if(m->ability[s][i]==ABILITY_ID_PROTOSYNTHESIS)'
plant passive-swift-swim      "$W" 'if(has_ability(m,s,i,ABILITY_ID_SWIFT_SWIM))' 'if(m->ability[s][i]==ABILITY_ID_SWIFT_SWIM)'
plant passive-rain-dish       "$W" 'if(has_ability(m,s,i,ABILITY_ID_RAIN_DISH) ||' 'if(m->ability[s][i]==ABILITY_ID_RAIN_DISH ||'
plant passive-dry-skin-rain   "$W" '|| has_ability(m,s,i,ABILITY_ID_DRY_SKIN)){' '|| m->ability[s][i]==ABILITY_ID_DRY_SKIN){'
plant passive-dry-skin-sun    "$W" 'if(has_ability(m,s,i,ABILITY_ID_DRY_SKIN)){percent(x,A_TAK,-t->heal_ability)' 'if(m->ability[s][i]==ABILITY_ID_DRY_SKIN){percent(x,A_TAK,-t->heal_ability)'
plant passive-sand-rush       "$W" 'if(has_ability(m,s,i,ABILITY_ID_SAND_RUSH))' 'if(m->ability[s][i]==ABILITY_ID_SAND_RUSH)'
plant passive-slush-rush      "$W" 'if(has_ability(m,s,i,ABILITY_ID_SLUSH_RUSH))' 'if(m->ability[s][i]==ABILITY_ID_SLUSH_RUSH)'
plant passive-ice-body        "$W" 'if(has_ability(m,s,i,ABILITY_ID_ICE_BODY)){' 'if(m->ability[s][i]==ABILITY_ID_ICE_BODY){'
plant passive-surge-surfer    "$W" 'if(has_ability(m,s,i,ABILITY_ID_SURGE_SURFER))' 'if(m->ability[s][i]==ABILITY_ID_SURGE_SURFER)'
plant passive-quark-drive     "$W" 'm->field.terrain==FB_TERRAIN_ELECTRIC && has_ability(m,s,i,ABILITY_ID_QUARK_DRIVE)' 'm->field.terrain==FB_TERRAIN_ELECTRIC && m->ability[s][i]==ABILITY_ID_QUARK_DRIVE'
plant passive-levitate        "$W" '&& !has_ability(m,side,member,ABILITY_ID_LEVITATE);' '&& m->ability[side][member]!=ABILITY_ID_LEVITATE;'
plant passive-sun-proof       "$W" 'if(has_ability(m,side,member,list[i]))return true;' 'if(m->ability[side][member]==list[i])return true;'
plant passive-lightning-rod   "$W" 'has_ability(m,side,a->roster,ABILITY_ID_LIGHTNING_ROD) ||' 'm->ability[side][a->roster]==ABILITY_ID_LIGHTNING_ROD ||'
plant passive-volt-absorb     "$W" '|| has_ability(m,side,a->roster,ABILITY_ID_VOLT_ABSORB);' '|| m->ability[side][a->roster]==ABILITY_ID_VOLT_ABSORB;'
echo "$((total - fails)) of $total planted changes were caught"
[ "$fails" = 0 ]
