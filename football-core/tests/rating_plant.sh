#!/bin/sh
# The F to S grades (football_rating.c): show rating_test can fail. Each plant changes one thing in the rating code (restored afterwards, even on an interrupt), rebuilds the
# test and runs it; every changed copy must fail it (a non-zero exit from a test that built). After tests/rating_calibrate.c gives a new table, the two plants that name table
# rows (table-*) need their text updated, and nothing else.
# Usage: football-core/tests/rating_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
R="$ROOT/football-core/src/football_rating.c"
WORK=${WORK:-/tmp/rating-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$R" "$WORK/rating.orig"
restore() { cp "$WORK/rating.orig" "$R"; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name old new
  NAME=$1; OLD=$2; NEW=$3
  if [ -n "${ONLY:-}" ] && ! echo " $ONLY " | grep -q " $NAME "; then return; fi   # ONLY="name name": try just those while writing a plant
  restore
  python3 -I - "$R" "$OLD" "$NEW" <<'PY' || { echo "$NAME: the change didn't apply exactly once"; exit 2; }
import sys
p, old, new = sys.argv[1:4]
s = open(p).read()
if s.count(old) != 1:
    sys.exit(1)
open(p, "w").write(s.replace(old, new))
PY
  rm -rf "$WORK/build"
  make -C "$ROOT/football-core" BUILD="$WORK/build" rating-test >"$WORK/out.txt" 2>&1
  st=$?
  if grep -q 'error:' "$WORK/out.txt"; then echo "$NAME: the changed copy doesn't build"; grep 'error:' "$WORK/out.txt" | head -3; exit 2; fi
  total=$((total + 1))
  echo "$NAME: exit $st, $(grep -m1 'Assertion\|Abort\|got ' "$WORK/out.txt" | cut -c1-140)"
  [ "$st" != 0 ] || fails=$((fails + 1))
}
# what each thing is worth
plant worth-pass-yard      'P_PASS_YARD_DIV=2' 'P_PASS_YARD_DIV=3'
plant worth-pass-td        'P_PASS_TD=40' 'P_PASS_TD=41'
plant worth-pass-int       'P_PASS_INT=-40' 'P_PASS_INT=-41'
plant worth-sacked         'P_SACKED=-10' 'P_SACKED=-11'
plant worth-completion     'P_COMPLETION=3' 'P_COMPLETION=4'
plant worth-incompletion   'P_INCOMPLETION=-2' 'P_INCOMPLETION=-3'
plant worth-rush-yard      'P_RUSH_YARD=1' 'P_RUSH_YARD=2'
plant worth-rush-td        'P_RUSH_TD=60' 'P_RUSH_TD=61'
plant worth-fumble         'P_FUMBLE=-30' 'P_FUMBLE=-31'
plant worth-rec-yard       'P_REC_YARD=1' 'P_REC_YARD=2'
plant worth-rec-td         'P_REC_TD=60' 'P_REC_TD=61'
plant worth-catch          'P_CATCH=5' 'P_CATCH=6'
plant worth-return-yard    'P_RETURN_YARD_DIV=2' 'P_RETURN_YARD_DIV=3'
plant worth-return-td      'P_RETURN_TD=60' 'P_RETURN_TD=61'
plant worth-fg-made        'P_FG_MADE=30' 'P_FG_MADE=31'
plant worth-fg-missed      'P_FG_MISSED=-20' 'P_FG_MISSED=-21'
plant worth-xp-made        'P_XP_MADE=10' 'P_XP_MADE=11'
plant worth-xp-missed      'P_XP_MISSED=-20' 'P_XP_MISSED=-21'
plant worth-punt-yard      'P_PUNT_YARD_DIV=4' 'P_PUNT_YARD_DIV=5'
plant worth-block-won      'P_BLOCK_WON=1' 'P_BLOCK_WON=2'
plant worth-block-lost     'P_BLOCK_LOST=-1' 'P_BLOCK_LOST=-2'
plant worth-tackle         'P_TACKLE=10' 'P_TACKLE=11'
plant worth-tackle-loss    'P_TACKLE_LOSS=15' 'P_TACKLE_LOSS=16'
plant worth-sack           'P_SACK=30' 'P_SACK=31'
plant worth-int            'P_INT=60' 'P_INT=61'
plant worth-pass-defended  'P_PASS_DEFENDED=20' 'P_PASS_DEFENDED=21'
plant worth-forced-fumble  'P_FORCED_FUMBLE=40' 'P_FORCED_FUMBLE=41'
plant worth-def-td         'P_DEF_TD=60' 'P_DEF_TD=61'
plant worth-rush-won       'P_RUSH_WON=1' 'P_RUSH_WON=2'
# the right field for each
plant field-pass-yards-multiply 'l->pass_yds/P_PASS_YARD_DIV' 'l->pass_yds*P_PASS_YARD_DIV'
plant field-completions    '(long)l->pass_cmp*P_COMPLETION' '(long)l->pass_att*P_COMPLETION'
plant field-incomplete-all '(long)(l->pass_att-l->pass_cmp)*P_INCOMPLETION' '(long)l->pass_att*P_INCOMPLETION'
plant field-fg-missed-all  '(long)(l->fg_att-l->fg_made)*P_FG_MISSED' '(long)l->fg_att*P_FG_MISSED'
plant field-xp-missed-all  '(long)(l->xp_att-l->xp_made)*P_XP_MISSED' '(long)l->xp_att*P_XP_MISSED'
plant field-rush-yards     '(long)l->rush_yds*P_RUSH_YARD' '(long)l->rec_yds*P_RUSH_YARD'
plant field-rec-yards      '(long)l->rec_yds*P_REC_YARD' '(long)l->rush_yds*P_REC_YARD'
plant field-catches        '(long)l->catches*P_CATCH' '(long)l->carries*P_CATCH'
plant field-sacks          '(long)l->sacks*P_SACK' '(long)l->tackles*P_SACK'
plant field-interceptions  '(long)l->ints*P_INT' '(long)l->pass_int*P_INT'
plant field-def-td         '(long)l->def_td*P_DEF_TD' '(long)l->ret_td*P_DEF_TD'
plant field-return-td      '(long)l->ret_td*P_RETURN_TD' '(long)l->def_td*P_RETURN_TD'
plant field-forced-fumbles '(long)l->forced_fumbles*P_FORCED_FUMBLE' '(long)l->fumbles*P_FORCED_FUMBLE'
plant field-punt-yards     'l->punt_yds/P_PUNT_YARD_DIV' 'l->ret_yds/P_PUNT_YARD_DIV'
plant field-return-yards   'l->ret_yds/P_RETURN_YARD_DIV' 'l->punt_yds/P_RETURN_YARD_DIV'
plant term-sacked-left-out '+(long)l->sacked*P_SACKED' ''
plant term-block-lost-left-out '+(long)l->blocks_lost*P_BLOCK_LOST' ''
plant term-pass-defended-left-out '+(long)l->pass_defended*P_PASS_DEFENDED' ''
plant term-fumble-left-out '+(long)l->fumbles*P_FUMBLE' ''
plant term-rushes-won-left-out '+(long)l->rushes_won*P_RUSH_WON' ''
plant term-tackle-loss-left-out '+(long)l->tackles_loss*P_TACKLE_LOSS' ''
plant clamp-high-left-out  'return (int)(p<-30000?-30000:p>30000?30000:p);' 'return (int)(p<-30000?-30000:p);'
plant clamp-low-left-out   'return (int)(p<-30000?-30000:p>30000?30000:p);' 'return (int)(p>30000?30000:p);'
plant null-line-scored     'if(!l)return 0;
    long p=0;' 'long p=0;if(!l)return 1;'
# the positions
plant group-qb             'slot==0?FB_GROUP_QB' 'slot==1?FB_GROUP_QB'
plant group-rb             'slot==1?FB_GROUP_RB' 'slot==2?FB_GROUP_RB'
plant group-receivers-end  'slot<6?FB_GROUP_RECEIVER' 'slot<5?FB_GROUP_RECEIVER'
plant group-receivers-long 'slot<6?FB_GROUP_RECEIVER' 'slot<7?FB_GROUP_RECEIVER'
plant group-ol-end         'slot<11?FB_GROUP_OL' 'slot<10?FB_GROUP_OL'
plant group-ol-long        'slot<11?FB_GROUP_OL' 'slot<12?FB_GROUP_OL'
plant group-dl-end         'slot<15?FB_GROUP_DL' 'slot<14?FB_GROUP_DL'
plant group-dl-long        'slot<15?FB_GROUP_DL' 'slot<16?FB_GROUP_DL'
plant group-lb-end         'slot<18?FB_GROUP_LB' 'slot<17?FB_GROUP_LB'
plant group-lb-long        'slot<18?FB_GROUP_LB' 'slot<19?FB_GROUP_LB'
plant group-cb-end         'slot<20?FB_GROUP_CB' 'slot<19?FB_GROUP_CB'
plant group-cb-long        'slot<20?FB_GROUP_CB' 'slot<21?FB_GROUP_CB'
plant group-safety         ':FB_GROUP_S;' ':FB_GROUP_CB;'
# where a score falls among the usual matches of its position
plant place-below-first    'if(points<quantiles[0])return 0;' 'if(points<=quantiles[0])return 0;'
plant place-above-last     'if(points>quantiles[QUANTILES-1])return 1000;' 'if(points>=quantiles[QUANTILES-1])return 1000;'
plant place-below-gives-1  'if(points<quantiles[0])return 0;' 'if(points<quantiles[0])return 1;'
plant place-above-gives-999 'if(points>quantiles[QUANTILES-1])return 1000;' 'if(points>quantiles[QUANTILES-1])return 999;'
plant place-middle-of-ties '(first+last)*25' '(first+last)*24'
plant place-first-tie      'if(first<0)first=i;last=i;' 'first=i;last=i;'
plant place-last-tie       'if(first<0)first=i;last=i;' 'if(first<0)first=i;'
plant place-step           'return i*50+' 'return i*49+'
plant place-line           '50L*(points-quantiles[i])' '40L*(points-quantiles[i])'
plant place-line-floor     '/(quantiles[i+1]-quantiles[i]));' '/(quantiles[i+1]-quantiles[i])+1);'
plant place-skips-last-gap 'for(int i=0;i+1<QUANTILES;++i)' 'for(int i=0;i+2<QUANTILES;++i)'
plant standing-ignores-group 'usual[(unsigned)group<FB_GROUP_COUNT?group:FB_GROUP_QB]' 'usual[(unsigned)group<FB_GROUP_COUNT?FB_GROUP_QB:FB_GROUP_QB]'
plant standing-bad-group-ol 'usual[(unsigned)group<FB_GROUP_COUNT?group:FB_GROUP_QB]' 'usual[(unsigned)group<FB_GROUP_COUNT?group:FB_GROUP_OL]'
plant standing-groups-swapped 'usual[(unsigned)group<FB_GROUP_COUNT?group:FB_GROUP_QB]' 'usual[(unsigned)group<FB_GROUP_COUNT?(group^1):FB_GROUP_QB]'
plant table-qb-is-lb       '{-104,-15,19,46,61,76,97,117,146,177,214,245,275,304,331,357,386,414,448,497,678}, /* QB' '{-13,1,8,12,16,20,22,27,31,34,39,42,48,54,60,68,78,87,101,126,306}, /* QB'
plant table-s-is-dl        '{-22,11,16,20,24,27,31,35,38,41,44,48,52,57,62,69,77,87,101,139,389}, /* S,' '{-18,1,10,16,22,26,32,37,43,49,56,64,72,82,94,108,128,152,185,235,504}, /* S,'
# the letters
plant cut-e                'cut[FB_GRADE_COUNT-1]={50,150,350,650,850,950}' 'cut[FB_GRADE_COUNT-1]={51,150,350,650,850,950}'
plant cut-d                'cut[FB_GRADE_COUNT-1]={50,150,350,650,850,950}' 'cut[FB_GRADE_COUNT-1]={50,151,350,650,850,950}'
plant cut-c                'cut[FB_GRADE_COUNT-1]={50,150,350,650,850,950}' 'cut[FB_GRADE_COUNT-1]={50,150,351,650,850,950}'
plant cut-b                'cut[FB_GRADE_COUNT-1]={50,150,350,650,850,950}' 'cut[FB_GRADE_COUNT-1]={50,150,350,649,850,950}'
plant cut-a                'cut[FB_GRADE_COUNT-1]={50,150,350,650,850,950}' 'cut[FB_GRADE_COUNT-1]={50,150,350,650,851,950}'
plant cut-s                'cut[FB_GRADE_COUNT-1]={50,150,350,650,850,950}' 'cut[FB_GRADE_COUNT-1]={50,150,350,650,850,949}'
plant cut-strict           'if(standing>=cut[i])g=i+1;' 'if(standing>cut[i])g=i+1;'
plant cut-off-by-one       'if(standing>=cut[i])g=i+1;' 'if(standing>=cut[i])g=i;'
plant grade-floor-is-e     'unsigned g=FB_GRADE_F;' 'unsigned g=FB_GRADE_E;'
plant letters-a-s-swapped  '{"F","E","D","C","B","A","S"}' '{"F","E","D","C","B","S","A"}'
plant letters-f-e-swapped  '{"F","E","D","C","B","A","S"}' '{"E","F","D","C","B","A","S"}'
plant letter-out-of-range  ':"F";' ':"S";'
plant letter-guard-gone    '(unsigned)grade<FB_GRADE_COUNT?letters[grade]:"F"' 'letters[grade]'
# a unit and its MVP
plant unit-follows-slot-not-lineup 'member=m->lineup[side][slot];' 'member=slot;'
plant unit-defense-slots   '(unit==FB_UNIT_DEFENSE?11u:0u)+i' '0u+i'
plant unit-offense-slots   '(unit==FB_UNIT_DEFENSE?11u:0u)+i' '(unit==FB_UNIT_DEFENSE?11u:1u)+i'
plant unit-wrong-side      'member=m->lineup[side][slot];' 'member=m->lineup[0][slot];'
plant unit-lines-wrong-side 'm->lines[side][member]:NULL' 'm->lines[0][member]:NULL'
plant unit-row-slot        'r->slot=(uint8_t)slot;' 'r->slot=(uint8_t)i;'
plant unit-row-member      'r->member=(uint8_t)member;' 'r->member=(uint8_t)slot;'
plant unit-row-group       'r->group=(uint8_t)football_rating_group(slot);' 'r->group=(uint8_t)football_rating_group(i);'
plant unit-row-points      'r->points=(int16_t)football_rating_points(l);' 'r->points=(int16_t)football_rating_points(l)/2;'
plant unit-row-grade       'r->grade=(uint8_t)football_rating_grade(r->standing);' 'r->grade=(uint8_t)football_rating_grade(r->points);'
plant unit-row-standing    'football_rating_standing((FootballGroup)r->group,r->points)' 'football_rating_standing(FB_GROUP_QB,r->points)'
plant unit-count           'if(best)*best=top;
    return 11;' 'if(best)*best=top;
    return 10;'
plant unit-best-null       'if(best)*best=top;' '*best=top;'
plant unit-best-lowest     'if(r->standing>rows[top].standing ||' 'if(r->standing<rows[top].standing ||'
plant unit-best-last-on-tie 'if(r->standing>rows[top].standing ||' 'if(r->standing>=rows[top].standing ||'
plant unit-tie-fewer-td    'touchdowns(l)>touchdowns(b)' 'touchdowns(l)<touchdowns(b)'
plant unit-tie-equal-td    'touchdowns(l)>touchdowns(b)' 'touchdowns(l)>=touchdowns(b)'
plant unit-tie-never       '(r->standing==rows[top].standing && touchdowns(l)>touchdowns(b))' '(r->standing==rows[top].standing && touchdowns(l)>touchdowns(b) && 0)'
plant unit-first-skipped   'if(i && l){' 'if(i>1 && l){'
plant unit-null-line-skipped 'if(i && l){' 'if(i){'
plant td-rush              'return (unsigned)l->rush_td+l->rec_td+l->def_td+l->ret_td;' 'return (unsigned)l->rec_td+l->def_td+l->ret_td;'
plant td-rec               'return (unsigned)l->rush_td+l->rec_td+l->def_td+l->ret_td;' 'return (unsigned)l->rush_td+l->def_td+l->ret_td;'
plant td-def               'return (unsigned)l->rush_td+l->rec_td+l->def_td+l->ret_td;' 'return (unsigned)l->rush_td+l->rec_td+l->ret_td;'
plant td-ret               'return (unsigned)l->rush_td+l->rec_td+l->def_td+l->ret_td;' 'return (unsigned)l->rush_td+l->rec_td+l->def_td;'
plant td-pass-counted-too  'return (unsigned)l->rush_td+l->rec_td+l->def_td+l->ret_td;' 'return (unsigned)l->rush_td+l->rec_td+l->def_td+l->ret_td+l->pass_td;'
plant unit-side-unchecked  '(unsigned)side>1 || ' ''
plant unit-unit-unchecked  ' || (unsigned)unit>1)return 0;' ')return 0;'
plant unit-rows-unchecked  '!m || !rows || ' '!m || '
plant unit-bad-member-read 'const FootballLine *l=member<22?&m->lines[side][member]:NULL;' 'const FootballLine *l=&m->lines[side][member%22];'
# the figures beside each Pokemon
plant text-completions-swapped 'add(&t,"%u/%u",l->pass_cmp,l->pass_att);' 'add(&t,"%u/%u",l->pass_att,l->pass_cmp);'
plant text-pass-yards      'add(&t,"%dy",l->pass_yds);' 'add(&t,"%dy",l->rush_yds);'
plant text-pass-td-always  'if(l->pass_td)add' 'if(1)add'
plant text-pass-td-never   'if(l->pass_td)add' 'if(0)add'
plant text-pass-int-always 'if(l->pass_int)add' 'if(1)add'
plant text-pass-int-never  'if(l->pass_int)add' 'if(0)add'
plant text-qb-rush-always  'if(l->carries)add(&t,"%u CAR %dy",l->carries,l->rush_yds);
        if(l->fg_att)' 'if(1)add(&t,"%u CAR %dy",l->carries,l->rush_yds);
        if(l->fg_att)'
plant text-qb-rush-never   'if(l->carries)add(&t,"%u CAR %dy",l->carries,l->rush_yds);
        if(l->fg_att)' 'if(0)add(&t,"%u CAR %dy",l->carries,l->rush_yds);
        if(l->fg_att)'
plant text-fg-always       'if(l->fg_att)add' 'if(1)add'
plant text-fg-never        'if(l->fg_att)add' 'if(0)add'
plant text-fg-swapped      '"FG %u/%u",l->fg_made,l->fg_att' '"FG %u/%u",l->fg_att,l->fg_made'
plant text-punts-always    'if(l->punts)add' 'if(1)add'
plant text-punts-never     'if(l->punts)add' 'if(0)add'
plant text-sacked-always   'if(l->sacked)add' 'if(1)add'
plant text-sacked-never    'if(l->sacked)add' 'if(0)add'
plant text-rb-carries-always 'if(group==FB_GROUP_RB || l->carries)' 'if(1)'
plant text-rb-carries-never  'if(group==FB_GROUP_RB || l->carries)' 'if(l->carries)'
plant text-receiver-carries-always 'if(group==FB_GROUP_RB || l->carries)' 'if(group!=FB_GROUP_QB)'
plant text-catches         'add(&t,"%u REC %dy",l->catches,l->rec_yds);' 'add(&t,"%u REC %dy",l->carries,l->rec_yds);'
plant text-scored-always   'if(scored)add' 'if(1)add'
plant text-scored-never    'if(scored)add' 'if(0)add'
plant text-scored-rush-left-out 'const unsigned scored=l->rush_td+l->rec_td+l->ret_td+l->def_td;' 'const unsigned scored=l->rec_td+l->ret_td+l->def_td;'
plant text-scored-rec-left-out  'const unsigned scored=l->rush_td+l->rec_td+l->ret_td+l->def_td;' 'const unsigned scored=l->rush_td+l->ret_td+l->def_td;'
plant text-scored-ret-left-out  'const unsigned scored=l->rush_td+l->rec_td+l->ret_td+l->def_td;' 'const unsigned scored=l->rush_td+l->rec_td+l->def_td;'
plant text-scored-def-left-out  'const unsigned scored=l->rush_td+l->rec_td+l->ret_td+l->def_td;' 'const unsigned scored=l->rush_td+l->rec_td+l->ret_td;'
plant text-back-returns-always 'if(l->returns)add(&t,"%u RET %dy",l->returns,l->ret_yds);
        if(l->fumbles)' 'if(1)add(&t,"%u RET %dy",l->returns,l->ret_yds);
        if(l->fumbles)'
plant text-back-returns-never 'if(l->returns)add(&t,"%u RET %dy",l->returns,l->ret_yds);
        if(l->fumbles)' 'if(0)add(&t,"%u RET %dy",l->returns,l->ret_yds);
        if(l->fumbles)'
plant text-fumbles-always  'if(l->fumbles)add' 'if(1)add'
plant text-fumbles-never   'if(l->fumbles)add' 'if(0)add'
plant text-blocks-swapped  'add(&t,"%u-%u BLOCKS",l->blocks_won,l->blocks_lost);' 'add(&t,"%u-%u BLOCKS",l->blocks_lost,l->blocks_won);'
plant text-ol-carries-always 'add(&t,"%u-%u BLOCKS",l->blocks_won,l->blocks_lost);
        if(l->carries)' 'add(&t,"%u-%u BLOCKS",l->blocks_won,l->blocks_lost);
        if(1)'
plant text-ol-carries-never 'add(&t,"%u-%u BLOCKS",l->blocks_won,l->blocks_lost);
        if(l->carries)' 'add(&t,"%u-%u BLOCKS",l->blocks_won,l->blocks_lost);
        if(0)'
plant text-ol-tackles-always 'if(l->tackles)add' 'if(1)add'
plant text-ol-tackles-never  'if(l->tackles)add' 'if(0)add'
plant text-tackles         'add(&t,"%u TKL",l->tackles);
        if(l->sacks)' 'add(&t,"%u TKL",l->sacks);
        if(l->sacks)'
plant text-sacks-always    'if(l->sacks)add' 'if(1)add'
plant text-sacks-never     'if(l->sacks)add' 'if(0)add'
plant text-tfl-always      'if(l->tackles_loss)add' 'if(1)add'
plant text-tfl-never       'if(l->tackles_loss)add' 'if(0)add'
plant text-ints-always     'if(l->ints)add' 'if(1)add'
plant text-ints-never      'if(l->ints)add' 'if(0)add'
plant text-pd-always       'if(l->pass_defended)add' 'if(1)add'
plant text-pd-never        'if(l->pass_defended)add' 'if(0)add'
plant text-ff-always       'if(l->forced_fumbles)add' 'if(1)add'
plant text-ff-never        'if(l->forced_fumbles)add' 'if(0)add'
plant text-def-td-only     'if(l->def_td || l->ret_td)add' 'if(l->def_td)add'
plant text-ret-td-only     'if(l->def_td || l->ret_td)add' 'if(l->ret_td)add'
plant text-def-td-sum      '(unsigned)l->def_td+l->ret_td' '(unsigned)l->def_td'
plant text-rush-everyone   'if(l->rushes_won && group==FB_GROUP_DL)' 'if(l->rushes_won)'
plant text-rush-nobody     'if(l->rushes_won && group==FB_GROUP_DL)' 'if(0)'
plant text-rush-always     'if(l->rushes_won && group==FB_GROUP_DL)' 'if(group==FB_GROUP_DL)'
plant text-defense-returns-always 'if(l->returns)add(&t,"%u RET %dy",l->returns,l->ret_yds);
        break;
    }' 'if(1)add(&t,"%u RET %dy",l->returns,l->ret_yds);
        break;
    }'
plant text-defense-returns-never 'if(l->returns)add(&t,"%u RET %dy",l->returns,l->ret_yds);
        break;
    }' 'if(0)add(&t,"%u RET %dy",l->returns,l->ret_yds);
        break;
    }'
plant text-fits-off-by-one 'n+(n?1:0)+k+1>t->capacity' 'n+(n?1:0)+k>t->capacity'
plant text-fits-too-strict 'n+(n?1:0)+k+1>t->capacity' 'n+(n?1:0)+k+2>t->capacity'
plant text-space-not-counted 'n+(n?1:0)+k+1>t->capacity' 'n+k+1>t->capacity'
plant text-keeps-adding    'if(n+(n?1:0)+k+1>t->capacity){t->full=1;return;}' 'if(n+(n?1:0)+k+1>t->capacity)return;'
plant text-never-stops     'if(t->full || !k)return;' 'if(!k)return;'
plant text-no-space        'if(n)t->out[n]=' 'if(0)t->out[n]='
plant text-no-capacity-check 'if(!out || !capacity)return;' 'if(!out)return;'
plant text-no-out-check    'if(!out || !capacity)return;' 'if(!capacity)return;'
plant text-null-line       'if(!l)return;
    Text t' 'Text t'
plant text-not-cleared     'out[0]=0;
    if(!l)return;' 'if(!l)return;'
echo "$fails of $total planted changes survived" >/dev/null
if [ "$fails" = 0 ]; then echo "$total of $total planted changes were caught"; else echo "$fails of $total planted changes were NOT caught"; exit 1; fi
