#!/bin/sh
# The draft's list model, grid screen and effects panel: show draft_list_test, live_screen_test and weather_draft_test can fail. Each plant changes one thing in
# football-core/src/football_draft_list.c, football-core/src/football_weather_draft.c or game/source/football_draft.c (all restored afterwards, even on an interrupt), rebuilds the test
# that covers it and runs it; every changed copy must fail it (a non-zero exit from a test that built). The Makefile's draft-list-test, weather-draft-test and live-screen-test targets
# are the ones it runs. weather_draft_plant.sh does the same for the ability picker and the weather notes.
# Usage: football-core/tests/draft_screen_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
# ONLY="name name" tries just those plants (while writing one); a run takes about six seconds a plant.
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
DR="$ROOT/game/source/football_draft.c"
DL="$ROOT/football-core/src/football_draft_list.c"
D="$ROOT/football-core/src/football_weather_draft.c"
WORK=${WORK:-/tmp/draft-screen-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$DR" "$WORK/screen.orig"; cp "$DL" "$WORK/list.orig"; cp "$D" "$WORK/effects.orig"
restore() { cp "$WORK/screen.orig" "$DR"; cp "$WORK/list.orig" "$DL"; cp "$WORK/effects.orig" "$D"; }
trap 'restore' EXIT
trap 'restore; exit 130' INT TERM HUP PIPE
fails=0; total=0
plant() { # name file old new target
  NAME=$1; FILE=$2; OLD=$3; NEW=$4; TARGET=$5
  if [ -n "${ONLY:-}" ] && ! echo " $ONLY " | grep -q " $NAME "; then return; fi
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
DT=draft-list-test; WD=weather-draft-test; LS=live-screen-test
# The filter: which Pokemon are in the list
plant fit-position-ignored "$DL" '    if(!((f->positions>>e->position)&1u))return false;' '' $DT
plant fit-type-both        "$DL" 'if(!t1 && !t2)return false;' 'if(!t1 || !t2)return false;' $DT
plant fit-type-first-only  "$DL" 'if(!t1 && !t2)return false;' 'if(!t1 && !(t2 && 0))return false;' $DT
plant fit-type-second-only "$DL" 'if(!t1 && !t2)return false;' 'if(!t2 && !(t1 && 0))return false;' $DT
plant fit-type-last-lost   "$DL" 'e->type1>=0 && e->type1<18 &&' 'e->type1>=0 && e->type1<17 &&' $DT
plant fit-gen-off-by-one   "$DL" '((f->generations>>(e->generation-1))&1u)' '((f->generations>>(e->generation))&1u)' $DT
plant fit-gen-nine-lost    "$DL" 'e->generation>9' 'e->generation>8' $DT
plant fit-rarity-swapped   "$DL" 'rarity==1?2u:rarity==2?4u:rarity==4?8u:1u' 'rarity==1?4u:rarity==2?2u:rarity==4?8u:1u' $DT
plant fit-rarity-mythical  "$DL" 'rarity==4?8u:1u' 'rarity==4?4u:1u' $DT
plant fit-rarity-ignored   "$DL" 'if(!(f->rarity&rarity_bit(e->rarity)))return false;' 'if(!(f->rarity&rarity_bit(e->rarity)) && 0)return false;' $DT
plant fit-sets-threshold   "$DL" 'if(e->role<2)return false;' 'if(e->role<1)return false;' $DT
plant fit-uses-threshold   "$DL" 'if(e->role!=1)return false;' 'if(e->role<1)return false;' $DT
plant fit-either-threshold "$DL" 'if(!e->role)return false;' 'if(e->role>1)return false;' $DT
plant fit-picked-shown     "$DL" 'f->picked==FB_DRAFT_PICKED_HIDE && picked)' 'f->picked==FB_DRAFT_PICKED_HIDE && 0)' $DT
plant fit-picked-always    "$DL" 'f->picked==FB_DRAFT_PICKED_HIDE && picked)' 'picked)' $DT
plant fit-afford-off       "$DL" 'if(f->affordable && !picked &&' 'if(0 && !picked &&' $DT
plant fit-afford-picked    "$DL" 'if(f->affordable && !picked &&' 'if(f->affordable &&' $DT
plant fit-afford-edge      "$DL" '(double)e->cost>left+1e-6' '(double)e->cost>=left' $DT
plant fit-afford-lenient   "$DL" '(double)e->cost>left+1e-6' '(double)e->cost>left+0.3' $DT
plant fit-null-entry       "$DL" '    if(!e || !f)return false;' '' $DT
# The order
plant sort-tie-desc        "$DL" '    return a->species<b->species;
}' '    return a->species>b->species;
}' $DT
plant sort-descending      "$DL" '    if(f->descending)c=-c;' '' $DT
plant sort-number-dir      "$DL" 'c=a->species<b->species?-1:a->species>b->species;break;' 'c=a->species>b->species?-1:a->species<b->species;break;' $DT
plant sort-cost-dir        "$DL" 'c=a->cost<b->cost?-1:a->cost>b->cost;break;' 'c=a->cost>b->cost?-1:a->cost<b->cost;break;' $DT
plant sort-name-ignored    "$DL" 'c=strcmp(x,y);c=c<0?-1:c>0;break;' 'c=0*strcmp(x,y);break;' $DT
plant sort-name-null       "$DL" 'const char *x=a->name?a->name:"",*y=b->name?b->name:"";' 'const char *x=a->name,*y=b->name;' $DT
plant sort-spd-agi         "$DL" 'case FB_DRAFT_SORT_SPD:return a->spd;case FB_DRAFT_SORT_AGI:return a->agi;' 'case FB_DRAFT_SORT_SPD:return a->agi;case FB_DRAFT_SORT_AGI:return a->spd;' $DT
plant sort-str-tak         "$DL" 'case FB_DRAFT_SORT_STR:return a->str;case FB_DRAFT_SORT_TAK:return a->tak;' 'case FB_DRAFT_SORT_STR:return a->tak;case FB_DRAFT_SORT_TAK:return a->str;' $DT
plant sort-sta-thp         "$DL" 'case FB_DRAFT_SORT_STA:return a->sta;case FB_DRAFT_SORT_THP:return a->thp;' 'case FB_DRAFT_SORT_STA:return a->thp;case FB_DRAFT_SORT_THP:return a->sta;' $DT
plant sort-tha-cth         "$DL" 'case FB_DRAFT_SORT_THA:return a->tha;case FB_DRAFT_SORT_CTH:return a->cth;' 'case FB_DRAFT_SORT_THA:return a->cth;case FB_DRAFT_SORT_CTH:return a->tha;' $DT
plant sort-insertion-first "$DL" 'while(at>0 && before(' 'while(at>1 && before(' $DT
plant apply-picked-ignored "$DL" 'football_draft_fits(&all[i],f,picked && picked[i],left)' 'football_draft_fits(&all[i],f,picked && 0,left)' $DT
# The names, the reset and the count on the Filter button
plant name-sort-power      "$DL" '"Throw power","Throw accuracy"' '"Throw accuracy","Throw power"' $DT
plant name-weather         "$DL" '"Sets or clears a condition","Uses a condition"' '"Uses a condition","Sets or clears a condition"' $DT
plant reset-picked         "$DL" 'f->picked=FB_DRAFT_PICKED_SHOW;' 'f->picked=FB_DRAFT_PICKED_HIDE;' $DT
plant reset-weather        "$DL" 'f->weather=FB_DRAFT_WEATHER_ANY;' 'f->weather=FB_DRAFT_WEATHER_SETS;' $DT
plant reset-sort-order     "$DL" 'f->sort=FB_DRAFT_SORT_NUMBER;f->descending=0;' 'f->sort=FB_DRAFT_SORT_COST;f->descending=0;' $DT
plant active-weather       "$DL" 'n+=f->weather!=FB_DRAFT_WEATHER_ANY;' '' $DT
plant active-afford        "$DL" 'n+=f->affordable!=0;' '' $DT
plant active-sort-counted  "$DL" 'n+=f->affordable!=0;' 'n+=f->affordable!=0;n+=f->sort!=FB_DRAFT_SORT_NUMBER;' $DT
plant active-order-counted "$DL" 'n+=f->affordable!=0;' 'n+=f->affordable!=0;n+=f->descending;' $DT
plant active-rarity        "$DL" 'n+=f->rarity!=FB_DRAFT_RARITY_ALL;' '' $DT
plant active-picked        "$DL" 'n+=f->picked!=FB_DRAFT_PICKED_SHOW;' '' $DT
# What the conditions do to a species
plant effects-no-sun       "$D" 'for(unsigned c=1;c<FB_WEATHER_COUNT+FB_TERRAIN_COUNT-1;++c){' 'for(unsigned c=2;c<FB_WEATHER_COUNT+FB_TERRAIN_COUNT-1;++c){' $WD
plant effects-no-last      "$D" 'c<FB_WEATHER_COUNT+FB_TERRAIN_COUNT-1;++c){' 'c<FB_WEATHER_COUNT+FB_TERRAIN_COUNT-2;++c){' $WD
plant effects-terrain-id   "$D" 'c-(FB_WEATHER_COUNT-1)' 'c-FB_WEATHER_COUNT' $WD
plant effects-unchanged    "$D" '        if(!changed)continue;' '' $WD
plant effects-gains-only   "$D" 'changed|=d[i]!=0;' 'changed|=d[i]>0;' $WD
plant effects-losses-only  "$D" 'changed|=d[i]!=0;' 'changed|=d[i]<0;' $WD
plant effects-kind         "$D" 'e->kind=weather?1:2;' 'e->kind=weather?2:1;' $WD
plant effects-attr-swap    "$D" '(int)now.tha-base->tha,(int)now.cth-base->cth}' '(int)now.cth-base->cth,(int)now.tha-base->tha}' $WD
plant effects-null-out     "$D" '    if(!base || !out)return 0;' '' $WD
plant effects-name-kind    "$D" 'return effect->kind==1?football_weather_name(effect->value):effect->kind==2?football_terrain_name(effect->value):"";' 'return effect->kind==2?football_weather_name(effect->value):effect->kind==1?football_terrain_name(effect->value):"";' $WD
plant deltas-all-short     "$D" 'if(one_way(effect->delta,0,8)){' 'if(one_way(effect->delta,0,7)){' $WD
plant deltas-physical-short "$D" 'if(one_way(effect->delta,0,5)){' 'if(one_way(effect->delta,0,4)){' $WD
plant deltas-physical-from "$D" 'from=5;}' 'from=4;}' $WD
plant deltas-sign          "$D" 'const int sign=delta[from]<0?-1:1;' 'const int sign=delta[from]<0?1:-1;' $WD
plant deltas-no-range      "$D" 'if(lo==hi)snprintf' 'if(1)snprintf' $WD
plant deltas-range-ends    "$D" 'if(a<lo)lo=a;if(a>hi)hi=a;' 'if(a<lo)lo=a;if(a>hi)hi=a;hi=lo;' $WD
plant deltas-range-swap    "$D" 'name,sign*lo,sign*hi);' 'name,sign*hi,sign*lo);' $WD
plant deltas-oneway-zero   "$D" 'if(!delta[i] || (delta[i]<0)!=(delta[from]<0))return false;' 'if((delta[i]<0)!=(delta[from]<0))return false;' $WD
plant deltas-oneway-sign   "$D" 'if(!delta[i] || (delta[i]<0)!=(delta[from]<0))return false;' 'if(!delta[i])return false;' $WD
plant deltas-zero-shown    "$D" '        if(!effect->delta[i])continue;' '' $WD
plant deltas-labels        "$D" 'static const char *const labels[8]={"SPD","AGI","STR","TAK","STA","THP","THA","CTH"};
    if(!effect' 'static const char *const labels[8]={"SPD","AGI","STR","TAK","STA","THA","THP","CTH"};
    if(!effect' $WD
plant deltas-sign-field    "$D" 'out[n].sign=effect->delta[i]<0?-1:1;++n;' 'out[n].sign=1;++n;' $WD
# The grid: moving about
plant move-right-wrap      "$DR" 'case BTN_RIGHT:D.cursor=(D.cursor+1)%n;break;' 'case BTN_RIGHT:D.cursor=D.cursor+1<n?D.cursor+1:n-1;break;' $LS
plant move-left-wrap       "$DR" 'case BTN_LEFT:D.cursor=(D.cursor+n-1)%n;break;' 'case BTN_LEFT:D.cursor=D.cursor>0?D.cursor-1:0;break;' $LS
plant move-down-step       "$DR" 'if(D.cursor+COLS<n)D.cursor+=COLS;' 'if(D.cursor+COLS<n)D.cursor+=1;' $LS
plant move-down-short      "$DR" 'else if(D.cursor/COLS<last_row)D.cursor=n-1;' 'else if(0)D.cursor=n-1;' $LS
plant move-down-wrap       "$DR" 'else D.cursor=col;   ' 'else D.cursor=0;   ' $LS
plant move-up-step        "$DR" 'if(D.cursor>=COLS)D.cursor-=COLS;' 'if(D.cursor>=COLS)D.cursor-=1;' $LS
plant move-up-wrap         "$DR" 'unsigned target=last_row*COLS+col;if(target>=n)target=last_row?target-COLS:n-1;D.cursor=target;' 'unsigned target=n-1;D.cursor=target;' $LS
plant move-up-short        "$DR" 'if(target>=n)target=last_row?target-COLS:n-1;' 'if(target>=n)target=n-1;' $LS
plant move-up-column       "$DR" 'unsigned target=last_row*COLS+col;' 'unsigned target=last_row*COLS;' $LS
plant move-page-up         "$DR" 'D.cursor>=ROWS*COLS?D.cursor-ROWS*COLS:0;break;' 'D.cursor>=ROWS*COLS?D.cursor-ROWS*COLS:D.cursor;break;' $LS
plant move-page-down       "$DR" 'D.cursor+ROWS*COLS<n?D.cursor+ROWS*COLS:n-1;break;' 'D.cursor+ROWS*COLS<n?D.cursor+ROWS*COLS:D.cursor;break;' $LS
plant move-page-size       "$DR" 'D.cursor+ROWS*COLS<n?D.cursor+ROWS*COLS:n-1;break;' 'D.cursor+COLS*3<n?D.cursor+COLS*3:n-1;break;' $LS
plant move-refused-end     "$DR" 'return D.cursor!=before?FD_MOVED:FD_REFUSED;' 'return D.cursor!=before || D.cursor==before?FD_MOVED:FD_REFUSED;' $LS
plant move-empty-list      "$DR" 'BTN_CYCLE_SHINY?FD_REFUSED:FD_NONE;' 'BTN_CYCLE_SHINY?FD_NONE:FD_NONE;' $LS
plant view-no-follow-down  "$DR" '    if(row>=D.view_row+ROWS)D.view_row=row-ROWS+1;' '' $LS
plant view-no-follow-up    "$DR" '    if(row<D.view_row)D.view_row=row;' '' $LS
plant view-no-end-clamp    "$DR" 'if(rows<=ROWS)D.view_row=0;else if(D.view_row>rows-ROWS)D.view_row=rows-ROWS;' 'if(rows<=ROWS)D.view_row=0;' $LS
plant view-short-list      "$DR" 'if(rows<=ROWS)D.view_row=0;else if' 'if(0)D.view_row=0;else if' $LS
# The list after a change
plant keep-cursor-lost     "$DR" 'if(keep && D.entry[D.shown[i]].species==keep){D.cursor=i;break;}' 'if(0 && D.entry[D.shown[i]].species==keep){D.cursor=i;break;}' $LS
plant keep-cursor-place    "$DR" 'D.cursor=old_cursor<D.shown_count?old_cursor:D.shown_count?D.shown_count-1:0;' 'D.cursor=0*old_cursor;' $LS
plant keep-cursor-last     "$DR" 'D.cursor=old_cursor<D.shown_count?old_cursor:D.shown_count?D.shown_count-1:0;' 'D.cursor=old_cursor<D.shown_count?old_cursor:0;' $LS
plant sort-keeps-cursor    "$DR" 'rebuild(0,0);D.view_row=0;return FD_MOVED; /* a new order' 'rebuild(football_draft_species(),D.cursor);D.view_row=0;return FD_MOVED; /* a new order' $LS
plant filter-keeps-cursor  "$DR" '        ui_play_select();rebuild(0,0);D.view_row=0;menu_show(MENU_TOP);return;' '        ui_play_select();rebuild(football_draft_species(),D.cursor);D.view_row=0;menu_show(MENU_TOP);return;' $LS
plant changed-cursor-reset "$DR" 'rebuild(football_draft_species(),D.cursor);clamp_view();}' 'rebuild(0,0);clamp_view();}' $LS
plant rebuild-picked-stale "$DR" 'for(unsigned i=0;i<D.total;++i)D.picked[i]=is_picked(D.entry[i].species);' 'for(unsigned i=0;i<D.total;++i)D.picked[i]=is_picked(D.entry[i].species) && 0;' $LS
plant rebuild-points       "$DR" 'football_draft_apply(D.entry,D.total,&D.filter,D.picked,points_left(),D.shown)' 'football_draft_apply(D.entry,D.total,&D.filter,D.picked,FB_ROSTER_BUDGET,D.shown)' $LS
plant cheapest-reuse       "$DR" '        used[best]=1;sum+=D.entry[best].cost;' '        sum+=D.entry[best].cost;' $LS
plant cheapest-dearest     "$DR" 'D.entry[i].cost<D.entry[best].cost))best=(int)i;' 'D.entry[i].cost>D.entry[best].cost))best=(int)i;' $LS
plant open-cost            "$DR" 'e->cost=(float)gc_starter_value(profile,id);' 'e->cost=(float)gc_starter_costs[i].cost;' $LS
# The filter menu
plant menu-weather-cycle   "$DR" 'f->weather=(uint8_t)((f->weather+1)%4);' 'f->weather=(uint8_t)((f->weather+1)%3);' $LS
plant menu-picked-toggle   "$DR" 'f->picked=f->picked==FB_DRAFT_PICKED_SHOW?FB_DRAFT_PICKED_HIDE:FB_DRAFT_PICKED_SHOW;break;' 'f->picked=FB_DRAFT_PICKED_HIDE;break;' $LS
plant menu-afford-toggle   "$DR" 'case ROW_AFFORD:f->affordable=!f->affordable;break;' 'case ROW_AFFORD:f->affordable=1;break;' $LS
plant menu-sort-step       "$DR" 'case ROW_SORT:f->sort=(uint8_t)((f->sort+1)%FB_DRAFT_SORT_COUNT);break;' 'case ROW_SORT:f->sort=(uint8_t)((f->sort+1)%(FB_DRAFT_SORT_COUNT-1));break;' $LS
plant menu-order-toggle    "$DR" 'case ROW_ORDER:f->descending=!f->descending;break;' 'case ROW_ORDER:f->descending=1;break;' $LS
plant menu-reset-lost      "$DR" 'case ROW_RESET:football_draft_filter_reset(f);break;' 'case ROW_RESET:break;' $LS
plant menu-no-rebuild      "$DR" '        ui_play_select();rebuild(0,0);D.view_row=0;menu_show(MENU_TOP);return;' '        ui_play_select();D.view_row=0;menu_show(MENU_TOP);return;' $LS
plant menu-toggle-no-rebuild "$DR" '    ui_play_select();rebuild(0,0);D.view_row=0;menu_show(mode);' '    ui_play_select();D.view_row=0;menu_show(mode);' $LS
plant menu-position-last-on "$DR" 'if(m)f->positions=m;}' 'f->positions=m;}' $LS
plant menu-type-last-on    "$DR" 'if(m)f->types=m;}' 'f->types=m;}' $LS
plant menu-gen-last-on     "$DR" 'if(m)f->generations=m;}' 'f->generations=m;}' $LS
plant menu-rarity-last-on  "$DR" 'if(m)f->rarity=m;}' 'f->rarity=m;}' $LS
plant menu-position-on-only "$DR" 'f->positions^(1u<<v)' 'f->positions|(1u<<v)' $LS
plant menu-type-on-only    "$DR" 'f->types^(1u<<v)' 'f->types|(1u<<v)' $LS
plant menu-gen-on-only     "$DR" 'f->generations^(1u<<v)' 'f->generations|(1u<<v)' $LS
plant menu-rarity-on-only  "$DR" 'f->rarity^(1u<<v)' 'f->rarity|(1u<<v)' $LS
plant menu-back-lost       "$DR" 'if(v<0){menu_show(MENU_TOP);return;}' 'if(v<0){return;}' $LS
plant menu-b-top-reopens   "$DR" 'if(mode!=MENU_TOP)menu_show(MENU_TOP);return;}' 'menu_show(MENU_TOP);return;}' $LS
plant menu-b-column-closes "$DR" 'if(mode!=MENU_TOP)menu_show(MENU_TOP);return;}' 'return;}' $LS
plant menu-count-all       "$DR" 'if(multi[i].on==multi[i].all)' 'if(multi[i].on>=multi[i].all-1)' $LS
plant menu-types-count     "$DR" '{ROW_TYPE,"Type",bits(f->types),18}' '{ROW_TYPE,"Type",bits(f->types),17}' $LS
plant menu-gens-count      "$DR" '{ROW_GENERATION,"Generation",bits(f->generations),9}' '{ROW_GENERATION,"Generation",bits(f->generations),8}' $LS
plant menu-bits            "$DR" 'for(;v;v>>=1)n+=v&1u;' 'for(;v;v>>=1)n+=1;' $LS
plant menu-position-names  "$DR" '{"Quarterback","Wide receiver","Running back","Linemen","Linebacker","Tight end or safety"}' '{"Quarterback","Running back","Wide receiver","Linemen","Linebacker","Tight end or safety"}' $LS
plant menu-rarity-names    "$DR" '{"Ordinary","Sub-legendary","Legendary","Mythical"}' '{"Ordinary","Legendary","Sub-legendary","Mythical"}' $LS
plant menu-gen-label       "$DR" '"%s Gen %d",(f->generations>>g)&1u?"[x]":"[ ]",g+1' '"%s Gen %d",(f->generations>>g)&1u?"[x]":"[ ]",g' $LS
plant menu-type-names      "$DR" 'football_type_name(t));menu_add(t,label);' 'football_type_name(17-t));menu_add(t,label);' $LS
plant menu-rows-cap        "$DR" '#define MENU_ROWS 24' '#define MENU_ROWS 12' $LS
# Touch and keys on the grid
plant touch-filter-button  "$DR" '    if(inside(x,y,FILTER_X,BAND_Y,FILTER_W,BAND_H))return open_menu();' '' $LS
plant touch-sort-button    "$DR" '    if(inside(x,y,SORT_X,BAND_Y,SORT_W,BAND_H))return step_sort();' '' $LS
plant touch-ability-button "$DR" 'if(inside(x,y,ABILITY_X,BAND_Y,ABILITY_W,BAND_H))return cycle_ability()?FD_MOVED:FD_REFUSED;' '' $LS
plant touch-ability-refused "$DR" 'if(inside(x,y,ABILITY_X,BAND_Y,ABILITY_W,BAND_H))return cycle_ability()?FD_MOVED:FD_REFUSED;' 'if(inside(x,y,ABILITY_X,BAND_Y,ABILITY_W,BAND_H))return cycle_ability()?FD_MOVED:FD_MOVED;' $LS
plant touch-pick-second    "$DR" '    if(at==D.cursor)return FD_PICK;' '    if(0)return FD_PICK;' $LS
plant touch-pick-first     "$DR" '    if(at==D.cursor)return FD_PICK;' '    if(1)return FD_PICK;' $LS
plant touch-past-list      "$DR" '    if(at>=D.shown_count)return FD_NONE;' '' $LS
plant touch-row-offset     "$DR" 'row=D.view_row+(unsigned)((y-GRID_Y)/CELL_H)' 'row=(unsigned)((y-GRID_Y)/CELL_H)' $LS
plant touch-column         "$DR" 'col=(unsigned)((x-GRID_X)/CELL_W)' 'col=(unsigned)((x-GRID_X+CELL_W/2)/CELL_W)' $LS
plant touch-outside        "$DR" '    if(!inside(x,y,GRID_X,GRID_Y,COLS*CELL_W,ROWS*CELL_H))return FD_NONE;' '' $LS
plant key-filter           "$DR" '    case BTN_CYCLE_TERA:return open_menu();' '' $LS
plant key-sort             "$DR" '    case BTN_CYCLE_NATURE:return step_sort();' '' $LS
plant sort-step            "$DR" 'D.filter.sort=(uint8_t)((D.filter.sort+1)%FB_DRAFT_SORT_COUNT);' 'D.filter.sort=(uint8_t)((D.filter.sort+2)%FB_DRAFT_SORT_COUNT);' $LS
plant sort-step-wrap       "$DR" 'D.filter.sort=(uint8_t)((D.filter.sort+1)%FB_DRAFT_SORT_COUNT);' 'D.filter.sort=(uint8_t)((D.filter.sort+1)%(FB_DRAFT_SORT_COUNT-1));' $LS
# What is drawn
plant draw-filter-count    "$DR" 'if(active)snprintf(text,sizeof text,"Filter (%u)",active);' 'if(0)snprintf(text,sizeof text,"Filter (%u)",active);' $LS
plant draw-filter-number   "$DR" '"Filter (%u)",active)' '"Filter (%u)",active+1)' $LS
plant draw-sort-desc       "$DR" 'D.filter.descending?" (desc)":""' '""' $LS
plant draw-sort-name       "$DR" '"Sort: %s%s",football_draft_sort_name(D.filter.sort)' '"Sort: %s%s",football_draft_sort_name(0)' $LS
plant draw-none-fit        "$DR" 'D.total?"No Pokemon fit the filter.":"No Pokemon can be drafted."' '"No Pokemon can be drafted."' $LS
plant draw-picked-label    "$DR" 'if(picked)football_menu_pixel_center(x+CELL_W*.5f,y+30,CELL_W-1,FM_GREEN,"Picked");' 'if(0)football_menu_pixel_center(x+CELL_W*.5f,y+30,CELL_W-1,FM_GREEN,"Picked");' $LS
plant draw-cost-zeros      "$DR" "    while(n>0 && out[n-1]=='0')out[--n]=0;" '' $LS
plant draw-cost-point      "$DR" "    if(n>0 && out[n-1]=='.')out[--n]=0;" '' $LS
plant draw-cost-places     "$DR" 'snprintf(out,size,"%.2f",cost);' 'snprintf(out,size,"%.1f",cost);' $LS
plant draw-points-left     "$DR" 'cost_text((float)(left<0?0:left),cost,sizeof cost);' 'cost_text((float)FB_ROSTER_BUDGET,cost,sizeof cost);' $LS
plant draw-points-count    "$DR" 'football_slot_titles[slot],cost,FB_ROSTER_BUDGET,D.shown_count);' 'football_slot_titles[slot],cost,FB_ROSTER_BUDGET,D.total);' $LS
plant draw-slot-title      "$DR" 'const unsigned slot=D.roster->count<FB_ROSTER_SIZE?D.roster->count:FB_ROSTER_SIZE-1;' 'const unsigned slot=0;' $LS
plant draw-note            "$DR" '    if(note && note[0])football_menu_pixel(FOOT_X+8,FOOT_Y+14,FOOT_W-16,FM_RED,note);' '    if(0)football_menu_pixel(FOOT_X+8,FOOT_Y+14,FOOT_W-16,FM_RED,note);' $LS
plant draw-keys-line       "$DR" '"A: pick   B: undo   X: filter   Y: sort"' '"A: pick   B: undo"' $LS
plant draw-keys-line-2     "$DR" '"SELECT: ability   L / R: page   START: menu"' '"SELECT: ability   START: menu"' $LS
plant draw-cursor          "$DR" '    if(D.shown_count){ /* the cursor:' '    if(0){ /* the cursor:' $LS
plant draw-scroll-bar      "$DR" '    if(rows>ROWS){ /* the scroll bar */' '    if(0){ /* the scroll bar */' $LS
plant draw-role-dot        "$DR" '        if(e->role){ /* a dot' '        if(0){ /* a dot' $LS
plant draw-icon-all        "$DR" '        if(at>=D.shown_count)break;
        const unsigned index' '        if(at>=D.shown_count+1)break;
        const unsigned index' $LS
# The top screen
plant top-nothing          "$DR" '    if(!id){
        football_menu_text(TS_WINDOW,FM_PX_BODY,RIGHT_X+16' '    if(0){
        football_menu_text(TS_WINDOW,FM_PX_BODY,RIGHT_X+16' $LS
plant top-nothing-tip      "$DR" 'D.total?"No Pokemon fit the filter. Press X to change it.":"Nothing to draft."' '"Nothing to draft."' $LS
plant top-best-at          "$DR" 'position_names[p.position<FB_POSITION_COUNT?p.position:0]' 'position_names[0]' $LS
plant top-type-percent     "$DR" 'const int percent=(int)lroundf((scalar-1.0f)*100.0f);' 'const int percent=(int)lroundf((1.0f-scalar)*100.0f);' $LS
plant top-type-zero        "$DR" '    if(percent){snprintf(text,sizeof text,"Type %+d%% as %s"' '    if(1){snprintf(text,sizeof text,"Type %+d%% as %s"' $LS
plant top-type-never       "$DR" '    if(percent){snprintf(text,sizeof text,"Type %+d%% as %s"' '    if(0){snprintf(text,sizeof text,"Type %+d%% as %s"' $LS
plant top-type-position    "$DR" 'percent,football_position_label(p.position));' 'percent,football_position_label(0));' $LS
plant top-type-scalar      "$DR" 'football_stats_type_scalar(&p,p.position)' 'football_stats_type_scalar(&p,0)' $LS
plant top-second-type      "$DR" 'if(p.secondary_type>=0 && p.secondary_type!=p.primary_type)pxa_type' 'if(0)pxa_type' $LS
plant top-cost             "$DR" 'football_menu_text_right(TS_SUMMARY_GOLD,FM_PX_BODY,RIGHT_X+RIGHT_W-8,RIGHT_Y+4,60,cost);' '' $LS
plant top-attributes       "$DR" 'const unsigned values[8]={a->spd,a->agi,a->str,a->tak,a->sta,a->thp,a->tha,a->cth};' 'const unsigned values[8]={a->agi,a->spd,a->str,a->tak,a->sta,a->thp,a->tha,a->cth};' $LS
plant top-attribute-labels "$DR" '"SPD","AGI","STR","TAK","STA","THP","THA","CTH"};
    const FootballAttributes *a' '"SPD","AGI","STR","TAK","STA","THA","THP","CTH"};
    const FootballAttributes *a' $LS
plant top-effects-header   "$DR" '"On the field:"' '"On the field"' $LS
plant top-effects-order    "$DR" 'weight(&effects[k-1])<weight(&t)' 'weight(&effects[k-1])>weight(&t)' $LS
plant top-effects-weight   "$DR" 'for(unsigned i=0;i<8;++i)s+=(unsigned)abs(e->delta[i]);' 'for(unsigned i=0;i<8;++i)s+=(unsigned)e->delta[i];' $LS
plant top-effects-lines    "$DR" 'const unsigned lines=count<=4?count:3;' 'const unsigned lines=count<=4?count:4;' $LS
plant top-effects-lines-few "$DR" 'const unsigned lines=count<=4?count:3;' 'const unsigned lines=count<=3?count:3;' $LS
plant top-effects-more     "$DR" 'snprintf(text,sizeof text,"+%u more conditions",count-lines);' 'snprintf(text,sizeof text,"+%u more conditions",count);' $LS
plant top-effects-name     "$DR" 'FM_GOLD,football_weather_draft_effect_name(e))' 'FM_GOLD,football_weather_draft_effect_name(NULL))' $LS
plant top-effects-ability  "$DR" 'football_weather_draft_effects(a,p.primary_type,p.secondary_type,shown_ability,passive,effects)' 'football_weather_draft_effects(a,p.primary_type,p.secondary_type,shown_ability*0,passive*0,effects)' $LS
plant top-effects-types    "$DR" 'football_weather_draft_effects(a,p.primary_type,p.secondary_type,shown_ability,passive,effects)' 'football_weather_draft_effects(a,p.primary_type,p.primary_type,shown_ability,passive,effects)' $LS
plant top-tip-default      "$DR" '"Choose who plays %s. It costs %s %s."' '"Choose who plays %s. It costs %s %s"' $LS
plant top-tip-plural       "$DR" '!strcmp(cost,"1")?"point":"points"' '"points"' $LS
plant top-tip-slot         "$DR" 'football_slot_titles[D.roster->count<FB_ROSTER_SIZE?D.roster->count:FB_ROSTER_SIZE-1],cost,' 'football_slot_titles[0],cost,' $LS
plant top-ability-line     "$DR" 'snprintf(text,sizeof text,"Ability: %s (%u/%u)",name && name[0]?name:"?",pick+1,n);' 'snprintf(text,sizeof text,"Ability: %s",name && name[0]?name:"?");' $LS
echo "$((total - fails)) of $total plants were caught"
[ "$fails" = 0 ] || { echo "$fails plants were NOT caught"; exit 1; }
