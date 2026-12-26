#!/bin/sh
# The stat lines of a match (FootballLine): show match_lines_test and match_lines_save_test can fail. Each plant changes one thing in the engine or the checkpoint code
# (restored afterwards, even on an interrupt), rebuilds the test that covers it and runs it; every changed copy must fail it (a non-zero exit from a test that built).
# Usage: football-core/tests/match_lines_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
SRC="$ROOT/football-core/src"
INC="$ROOT/football-core/include"
L="$SRC/football_live.c"; K="$SRC/football_live_special.c"; P="$SRC/football_live_physics.c"; V="$SRC/football_career_save.c"; H="$INC/football_live_systems.h"
WORK=${WORK:-/tmp/match-lines-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
for f in "$L" "$K" "$P" "$V" "$H"; do cp "$f" "$WORK/$(basename "$f").orig"; done
restore() { for f in "$L" "$K" "$P" "$V" "$H"; do cp "$WORK/$(basename "$f").orig" "$f"; done; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name file old new [target]
  NAME=$1; FILE=$2; OLD=$3; NEW=$4; TARGET=${5:-match-lines-test}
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
S=match-lines-save-test
# the helpers
plant count-wraps         "$H" 'if(field && *field<UINT16_MAX)++*field;' 'if(field)++*field;'
plant yards-wrap          "$H" 'int v=*field+yards;' 'int v=(int16_t)(*field+yards);'
plant yards-no-low-clamp  "$H" '*field=(int16_t)(v<INT16_MIN?INT16_MIN:v>INT16_MAX?INT16_MAX:v);' '*field=(int16_t)(v>INT16_MAX?INT16_MAX:v);'
plant yards-no-high-clamp "$H" '*field=(int16_t)(v<INT16_MIN?INT16_MIN:v>INT16_MAX?INT16_MAX:v);' '*field=(int16_t)(v<INT16_MIN?INT16_MIN:v);'
plant line-home-for-all   "$H" 'return member<22?&match->lines[actor<11?FB_HOME:FB_AWAY][member]:NULL;' 'return member<22?&match->lines[FB_HOME][member]:NULL;'
plant line-sides-swapped  "$H" 'return member<22?&match->lines[actor<11?FB_HOME:FB_AWAY][member]:NULL;' 'return member<22?&match->lines[actor<11?FB_AWAY:FB_HOME][member]:NULL;'
# (a slot past 21 or a member past 21 is caught by the compiler itself, -Werror=array-bounds, so those two are not planted)
plant line-by-slot        "$H" 'const unsigned member=match->actors[actor].roster;' 'const unsigned member=actor%11;'
# the credits
plant credit-sacks-lost   "$L" 'if(kind==FB_CREDIT_SACK)FB_LINE_COUNT(m,actor,sacks);' 'if(kind==FB_CREDIT_SACK){}'
plant credit-ints-lost    "$L" 'else if(kind==FB_CREDIT_INTERCEPTION)FB_LINE_COUNT(m,actor,ints);' 'else if(kind==FB_CREDIT_INTERCEPTION){}'
plant credit-sack-as-tackle "$L" 'if(kind==FB_CREDIT_SACK)FB_LINE_COUNT(m,actor,sacks);' 'if(kind==FB_CREDIT_SACK)FB_LINE_COUNT(m,actor,tackles_loss);'
plant credit-int-as-pd    "$L" 'else if(kind==FB_CREDIT_INTERCEPTION)FB_LINE_COUNT(m,actor,ints);' 'else if(kind==FB_CREDIT_INTERCEPTION)FB_LINE_COUNT(m,actor,pass_defended);'
# throws, catches, picks
plant throw-uncounted     "$L" 'm->flight_time=duration;m->flight=0;m->flying=m->thrown=true;m->target=(uint8_t)index;
    FB_LINE_COUNT(m,off,pass_att);' 'm->flight_time=duration;m->flight=0;m->flying=m->thrown=true;m->target=(uint8_t)index;'
plant throwaway-uncounted "$L" 'm->flight_time=.55f;m->flight=0;m->flying=m->thrown=true;m->target=(uint8_t)off;
    FB_LINE_COUNT(m,off,pass_att);' 'm->flight_time=.55f;m->flight=0;m->flying=m->thrown=true;m->target=(uint8_t)off;'
plant pick-not-qbs        "$L" 'FB_LINE_COUNT(m,offense_base(m),pass_int);' 'FB_LINE_COUNT(m,defender,pass_int);'
plant pick-uncounted      "$L" 'FB_LINE_COUNT(m,offense_base(m),pass_int); /* the QB'"'"'s, before a run-back changes who has the ball */' ';'
plant drop-no-defender    "$L" 'FB_LINE_COUNT(m,defender,pass_defended);' ';'
plant drop-the-receivers  "$L" 'FB_LINE_COUNT(m,defender,pass_defended);' 'FB_LINE_COUNT(m,receiver,pass_defended);'
plant catch-uncounted     "$L" 'FB_LINE_COUNT(m,receiver,catches);FB_LINE_COUNT(m,offense_base(m),pass_cmp);' 'FB_LINE_COUNT(m,offense_base(m),pass_cmp);'
plant completion-uncounted "$L" 'FB_LINE_COUNT(m,receiver,catches);FB_LINE_COUNT(m,offense_base(m),pass_cmp);' 'FB_LINE_COUNT(m,receiver,catches);'
plant catch-by-the-qb     "$L" 'FB_LINE_COUNT(m,receiver,catches);FB_LINE_COUNT(m,offense_base(m),pass_cmp);' 'FB_LINE_COUNT(m,offense_base(m),catches);FB_LINE_COUNT(m,offense_base(m),pass_cmp);'
# the yards of a play
plant rec-yards-lost      "$L" 'if(m->caught){FB_LINE_YARDS(m,carrier,rec_yds,yards);FB_LINE_YARDS(m,qb,pass_yds,yards);}' 'if(m->caught){FB_LINE_YARDS(m,qb,pass_yds,yards);}'
plant pass-yards-lost     "$L" 'if(m->caught){FB_LINE_YARDS(m,carrier,rec_yds,yards);FB_LINE_YARDS(m,qb,pass_yds,yards);}' 'if(m->caught){FB_LINE_YARDS(m,carrier,rec_yds,yards);}'
plant pass-yards-to-catcher "$L" 'if(m->caught){FB_LINE_YARDS(m,carrier,rec_yds,yards);FB_LINE_YARDS(m,qb,pass_yds,yards);}' 'if(m->caught){FB_LINE_YARDS(m,carrier,rec_yds,yards);FB_LINE_YARDS(m,carrier,pass_yds,yards);}'
plant catch-run-as-rush   "$L" 'if(m->caught){FB_LINE_YARDS(m,carrier,rec_yds,yards);FB_LINE_YARDS(m,qb,pass_yds,yards);}' 'if(0){}'
plant complete-rec-lost   "$L" 'case FB_RESULT_COMPLETE:FB_LINE_YARDS(m,carrier,rec_yds,yards);FB_LINE_YARDS(m,qb,pass_yds,yards);break;' 'case FB_RESULT_COMPLETE:FB_LINE_YARDS(m,qb,pass_yds,yards);break;'
plant complete-pass-lost   "$L" 'case FB_RESULT_COMPLETE:FB_LINE_YARDS(m,carrier,rec_yds,yards);FB_LINE_YARDS(m,qb,pass_yds,yards);break;' 'case FB_RESULT_COMPLETE:FB_LINE_YARDS(m,carrier,rec_yds,yards);break;'
plant carries-uncounted   "$L" 'else{FB_LINE_COUNT(m,carrier,carries);FB_LINE_YARDS(m,carrier,rush_yds,yards);}' 'else{FB_LINE_YARDS(m,carrier,rush_yds,yards);}'
plant rush-yards-lost     "$L" 'else{FB_LINE_COUNT(m,carrier,carries);FB_LINE_YARDS(m,carrier,rush_yds,yards);}' 'else{FB_LINE_COUNT(m,carrier,carries);}'
plant rush-yards-negated  "$L" 'FB_LINE_YARDS(m,carrier,rush_yds,yards);}' 'FB_LINE_YARDS(m,carrier,rush_yds,-yards);}'
plant rush-yards-to-qb    "$L" 'FB_LINE_YARDS(m,carrier,rush_yds,yards);}' 'FB_LINE_YARDS(m,qb,rush_yds,yards);}'
plant fumble-uncounted    "$L" 'if(kind!=FB_RESULT_RUN)FB_LINE_COUNT(m,carrier,fumbles);' ';'
plant tackle-is-fumble    "$L" 'if(kind!=FB_RESULT_RUN)FB_LINE_COUNT(m,carrier,fumbles);' 'FB_LINE_COUNT(m,carrier,fumbles);'
plant sack-uncounted      "$L" 'case FB_RESULT_SACK:FB_LINE_COUNT(m,carrier,sacked);break;' 'case FB_RESULT_SACK:break;'
plant sacked-the-sacker   "$L" 'case FB_RESULT_SACK:FB_LINE_COUNT(m,carrier,sacked);break;' 'case FB_RESULT_SACK:FB_LINE_COUNT(m,m->credited,sacked);break;'
plant runs-unrecorded     "$L" '    record_play(m,kind);' '    if(kind!=FB_RESULT_RUN)record_play(m,kind);'
plant passes-unrecorded   "$L" '    record_play(m,kind);' '    if(kind!=FB_RESULT_COMPLETE)record_play(m,kind);'
plant sacks-unrecorded    "$L" '    record_play(m,kind);' '    if(kind!=FB_RESULT_SACK)record_play(m,kind);'
plant fumbles-unrecorded  "$L" '    record_play(m,kind);' '    if(kind!=FB_RESULT_FUMBLE && kind!=FB_RESULT_FUMBLE_RECOVERED)record_play(m,kind);'

# touchdowns
plant td-rush-lost        "$L" 'else FB_LINE_COUNT(m,scorer,rush_td);' ';'
plant td-rec-lost         "$L" 'else if(m->caught){FB_LINE_COUNT(m,scorer,rec_td);FB_LINE_COUNT(m,m->snap_offense==FB_HOME?0u:11u,pass_td);}' 'else if(m->caught){FB_LINE_COUNT(m,m->snap_offense==FB_HOME?0u:11u,pass_td);}'
plant td-pass-lost        "$L" 'else if(m->caught){FB_LINE_COUNT(m,scorer,rec_td);FB_LINE_COUNT(m,m->snap_offense==FB_HOME?0u:11u,pass_td);}' 'else if(m->caught){FB_LINE_COUNT(m,scorer,rec_td);}'
plant td-pass-wrong-qb    "$L" 'FB_LINE_COUNT(m,m->snap_offense==FB_HOME?0u:11u,pass_td);' 'FB_LINE_COUNT(m,m->snap_offense==FB_HOME?11u:0u,pass_td);'
plant td-caught-is-rush   "$L" 'else if(m->caught){FB_LINE_COUNT(m,scorer,rec_td);' 'else if(0){FB_LINE_COUNT(m,scorer,rec_td);'
plant td-defender-is-rush "$L" 'if((scorer<11)!=(m->snap_offense==FB_HOME))FB_LINE_COUNT(m,scorer,def_td);' 'if(0)FB_LINE_COUNT(m,scorer,def_td);'
plant td-offense-is-def   "$L" 'if((scorer<11)!=(m->snap_offense==FB_HOME))FB_LINE_COUNT(m,scorer,def_td);' 'if((scorer<11)==(m->snap_offense==FB_HOME))FB_LINE_COUNT(m,scorer,def_td);'
plant pick-six-uncounted  "$L" '        FB_LINE_COUNT(m,m->carrier,def_td);
' ''
plant return-fumble-lost  "$L" 'if(lost)FB_LINE_COUNT(m,m->carrier,fumbles);' ';'
plant return-fumble-always "$L" 'if(lost)FB_LINE_COUNT(m,m->carrier,fumbles);' 'FB_LINE_COUNT(m,m->carrier,fumbles);'
# the tackle
plant tackle-uncounted    "$L" '                FB_LINE_COUNT(m,d,tackles);' ';'
plant tackle-by-the-carrier "$L" '                FB_LINE_COUNT(m,d,tackles);' '                FB_LINE_COUNT(m,m->carrier,tackles);'
plant loss-always         "$L" 'if(!m->turnover && !m->special && (int)roundf((spot-m->los)*dir)<0)FB_LINE_COUNT(m,d,tackles_loss);' 'FB_LINE_COUNT(m,d,tackles_loss);'
plant loss-at-the-line    "$L" '(int)roundf((spot-m->los)*dir)<0)FB_LINE_COUNT(m,d,tackles_loss);' '(int)roundf((spot-m->los)*dir)<=0)FB_LINE_COUNT(m,d,tackles_loss);'
plant loss-wrong-way      "$L" '(int)roundf((spot-m->los)*dir)<0)FB_LINE_COUNT(m,d,tackles_loss);' '(int)roundf((spot-m->los)*dir)>0)FB_LINE_COUNT(m,d,tackles_loss);'
plant loss-on-returns     "$L" 'if(!m->turnover && !m->special && (int)roundf' 'if(!m->turnover && (int)roundf'
plant loss-on-picks       "$L" 'if(!m->turnover && !m->special && (int)roundf' 'if(!m->special && (int)roundf'
plant loss-never          "$L" 'if(!m->turnover && !m->special && (int)roundf((spot-m->los)*dir)<0)FB_LINE_COUNT(m,d,tackles_loss);' ';'
plant forced-fumble-lost  "$L" 'FB_LINE_COUNT(m,d,forced_fumbles);' ';'
plant forced-by-carrier   "$L" 'FB_LINE_COUNT(m,d,forced_fumbles);' 'FB_LINE_COUNT(m,m->carrier,forced_fumbles);'
# kicks
plant punt-uncounted      "$K" 'FB_LINE_COUNT(m,kb,punts);FB_LINE_YARDS(m,kb,punt_yds,m->kick_yards);' 'FB_LINE_YARDS(m,kb,punt_yds,m->kick_yards);'
plant punt-yards-lost     "$K" 'FB_LINE_COUNT(m,kb,punts);FB_LINE_YARDS(m,kb,punt_yds,m->kick_yards);' 'FB_LINE_COUNT(m,kb,punts);'
plant punt-yards-doubled  "$K" 'FB_LINE_YARDS(m,kb,punt_yds,m->kick_yards);' 'FB_LINE_YARDS(m,kb,punt_yds,2*m->kick_yards);'
plant xp-uncounted        "$K" 'if(m->special==FB_SPECIAL_EXTRA_POINT){FB_LINE_COUNT(m,kb,xp_att);if(m->kick_good)FB_LINE_COUNT(m,kb,xp_made);}' 'if(m->special==FB_SPECIAL_EXTRA_POINT){if(m->kick_good)FB_LINE_COUNT(m,kb,xp_made);}'
plant xp-made-always      "$K" 'if(m->special==FB_SPECIAL_EXTRA_POINT){FB_LINE_COUNT(m,kb,xp_att);if(m->kick_good)FB_LINE_COUNT(m,kb,xp_made);}' 'if(m->special==FB_SPECIAL_EXTRA_POINT){FB_LINE_COUNT(m,kb,xp_att);FB_LINE_COUNT(m,kb,xp_made);}'
plant xp-made-never       "$K" 'FB_LINE_COUNT(m,kb,xp_att);if(m->kick_good)FB_LINE_COUNT(m,kb,xp_made);}' 'FB_LINE_COUNT(m,kb,xp_att);}'
plant fg-uncounted        "$K" 'else{FB_LINE_COUNT(m,kb,fg_att);if(m->kick_good)FB_LINE_COUNT(m,kb,fg_made);}' 'else{if(m->kick_good)FB_LINE_COUNT(m,kb,fg_made);}'
plant fg-made-always      "$K" 'else{FB_LINE_COUNT(m,kb,fg_att);if(m->kick_good)FB_LINE_COUNT(m,kb,fg_made);}' 'else{FB_LINE_COUNT(m,kb,fg_att);FB_LINE_COUNT(m,kb,fg_made);}'
plant fg-made-never       "$K" 'else{FB_LINE_COUNT(m,kb,fg_att);if(m->kick_good)FB_LINE_COUNT(m,kb,fg_made);}' 'else{FB_LINE_COUNT(m,kb,fg_att);}'
plant fg-counted-as-xp    "$K" 'else{FB_LINE_COUNT(m,kb,fg_att);if(m->kick_good)FB_LINE_COUNT(m,kb,fg_made);}' 'else{FB_LINE_COUNT(m,kb,xp_att);if(m->kick_good)FB_LINE_COUNT(m,kb,xp_made);}'
plant block-goal-uncounted "$K" 'if(goal){if(m->special==FB_SPECIAL_EXTRA_POINT)FB_LINE_COUNT(m,kb,xp_att);else FB_LINE_COUNT(m,kb,fg_att);}' 'if(goal){}'
plant block-extra-point   "$K" 'if(goal){if(m->special==FB_SPECIAL_EXTRA_POINT)FB_LINE_COUNT(m,kb,xp_att);else FB_LINE_COUNT(m,kb,fg_att);}' 'if(goal){FB_LINE_COUNT(m,kb,fg_att);}'
plant block-field-goal    "$K" 'if(goal){if(m->special==FB_SPECIAL_EXTRA_POINT)FB_LINE_COUNT(m,kb,xp_att);else FB_LINE_COUNT(m,kb,fg_att);}' 'if(goal){if(m->special==FB_SPECIAL_EXTRA_POINT)FB_LINE_COUNT(m,kb,xp_att);}'
plant block-punt-uncounted "$K" 'else FB_LINE_COUNT(m,kb,punts);' ';'
plant block-counts-punt   "$K" 'if(goal){if(m->special==FB_SPECIAL_EXTRA_POINT)FB_LINE_COUNT(m,kb,xp_att);else FB_LINE_COUNT(m,kb,fg_att);}' 'if(1){if(m->special==FB_SPECIAL_EXTRA_POINT)FB_LINE_COUNT(m,kb,xp_att);else FB_LINE_COUNT(m,kb,fg_att);}'
# returns
plant return-uncounted    "$K" 'if(line){fb_count(&line->returns);fb_yards(&line->ret_yds,m->return_yards);}' 'if(line){fb_yards(&line->ret_yds,m->return_yards);}'
plant return-yards-lost   "$K" 'if(line){fb_count(&line->returns);fb_yards(&line->ret_yds,m->return_yards);}' 'if(line){fb_count(&line->returns);}'
plant return-yards-flipped "$K" 'fb_yards(&line->ret_yds,m->return_yards);' 'fb_yards(&line->ret_yds,-m->return_yards);'
plant return-td-lost      "$K" 'if(line)fb_count(&line->ret_td);' ';'
plant return-fumble-lost2 "$K" 'if(line)fb_count(&line->fumbles);}' '}'
plant returner-after-dead-ball "$K" 'FootballLine *line=football_live_line(m,m->carrier); /* the returner'"'"'s, found before the dead ball can line anyone up again */' 'FootballLine *line=NULL;'
# (not planted, equivalent: a record_play that skips a try for two, since finish returns before it; an unchecked line pointer for a returner who is always somebody; and a
#  header version of 7 slipping past `version>6`, since the version word is already bounded at 6 when it is read)
# the duels
IF='if(edge>=0){FB_LINE_COUNT(m,i,blocks_won);FB_LINE_COUNT(m,peer,rushes_lost);}'
EL='else{FB_LINE_COUNT(m,peer,rushes_won);FB_LINE_COUNT(m,i,blocks_lost);}'
plant duel-block-won-lost "$P" "$IF" 'if(edge>=0){FB_LINE_COUNT(m,peer,rushes_lost);}'
plant duel-rush-lost-lost "$P" "$IF" 'if(edge>=0){FB_LINE_COUNT(m,i,blocks_won);}'
plant duel-winner-flipped "$P" "$IF" 'if(edge<0){FB_LINE_COUNT(m,i,blocks_won);FB_LINE_COUNT(m,peer,rushes_lost);}'
plant duel-else-lost      "$P" "$EL" ';'
plant duel-block-lost-lost "$P" "$EL" 'else{FB_LINE_COUNT(m,peer,rushes_won);}'
plant duel-rush-won-lost  "$P" "$EL" 'else{FB_LINE_COUNT(m,i,blocks_lost);}'
plant duel-rusher-wins    "$P" "$EL" 'else{FB_LINE_COUNT(m,i,blocks_won);FB_LINE_COUNT(m,peer,rushes_lost);}'
plant duel-same-man       "$P" "$IF" 'if(edge>=0){FB_LINE_COUNT(m,i,blocks_won);FB_LINE_COUNT(m,i,rushes_lost);}'
plant duel-roles-swapped  "$P" "$IF" 'if(edge>=0){FB_LINE_COUNT(m,i,rushes_won);FB_LINE_COUNT(m,peer,blocks_lost);}'
# the checkpoint
plant save-counts-lost    "$V" 'FB_LINE_COUNT_FIELDS(LINE_COUNT) FB_LINE_YARD_FIELDS(LINE_YARDS)' 'FB_LINE_YARD_FIELDS(LINE_YARDS)' $S
plant save-yards-lost     "$V" 'FB_LINE_COUNT_FIELDS(LINE_COUNT) FB_LINE_YARD_FIELDS(LINE_YARDS)' 'FB_LINE_COUNT_FIELDS(LINE_COUNT)' $S
plant save-yards-unsigned "$V" '(unsigned)((int)l->f+32768)' '(unsigned)(int)l->f' $S
plant save-yards-offset   "$V" 'l->f=(int16_t)((int)v-32768);' 'l->f=(int16_t)((int)v-32767);' $S
plant save-yards-max      "$V" '{unsigned v=(unsigned)((int)l->f+32768);N(v,UINT16_MAX);' '{unsigned v=(unsigned)((int)l->f+32768);N(v,INT16_MAX);' $S
plant save-count-max      "$V" '#define LINE_COUNT(f) N(l->f,UINT16_MAX);' '#define LINE_COUNT(f) N(l->f,INT16_MAX);' $S
plant save-away-too       "$V" 'FootballLine *l=&m->lines[FB_HOME][i];' 'FootballLine *l=&m->lines[FB_AWAY][i];' $S
plant save-wrong-member   "$V" 'FootballLine *l=&m->lines[FB_HOME][i];' 'FootballLine *l=&m->lines[FB_HOME][21-i];' $S
plant save-all-versions   "$V" 'if(s->version>=6){
            /* The stat lines' 'if(s->version>=1){
            /* The stat lines' $S
plant save-never          "$V" 'if(s->version>=6){
            /* The stat lines' 'if(s->version>=7){
            /* The stat lines' $S
plant save-stays-v5       "$V" 'Stream header={buffer,8,20,false,true,6};number(&header,6,6);' 'Stream header={buffer,8,20,false,true,6};number(&header,5,6);' $S
plant save-v6-refused     "$V" 'unsigned version=number(&s,0,6),' 'unsigned version=number(&s,0,5),' $S
plant save-stream-v5      "$V" 'Stream s={buffer,20,capacity,false,true,6};state(&s,c);' 'Stream s={buffer,20,capacity,false,true,5};state(&s,c);' $S
plant check-catches       "$V" 'if(l->pass_cmp+l->pass_int>l->pass_att ||' 'if(l->pass_cmp>l->pass_att ||' $S
plant check-picks         "$V" 'if(l->pass_cmp+l->pass_int>l->pass_att ||' 'if(l->pass_int>l->pass_att ||' $S
plant check-loss          "$V" ' l->tackles_loss>l->tackles ||' ' ' $S
plant check-fg            "$V" ' l->fg_made>l->fg_att ||' ' ' $S
plant check-xp            "$V" ' || l->xp_made>l->xp_att)s->ok=false;' ')s->ok=false;' $S
plant check-never         "$V" 'l->xp_made>l->xp_att)s->ok=false;' 'l->xp_made>l->xp_att)s->ok=s->ok;' $S
echo "$((total - fails)) of $total planted changes were caught"
[ "$fails" = 0 ]
