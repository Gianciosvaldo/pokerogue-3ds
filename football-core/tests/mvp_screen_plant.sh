#!/bin/sh
# The Offense and Defense grade pages (game/source/football_mvp.c and their wiring in football_live_screen.c): show live_screen_test can fail. Each plant changes one thing
# (restored afterwards, even on an interrupt), rebuilds the test and runs it; every changed copy must fail it (a non-zero exit from a test that built).
# Not planted, because the change cannot be told from the original: football_mvp_hit's isfinite guard (a NaN or an infinity falls through every comparison to "nothing" anyway).
# Usage: football-core/tests/mvp_screen_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
M="$ROOT/game/source/football_mvp.c"; S="$ROOT/game/source/football_live_screen.c"
WORK=${WORK:-/tmp/mvp-screen-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
for f in "$M" "$S"; do cp "$f" "$WORK/$(basename "$f").orig"; done
restore() { for f in "$M" "$S"; do cp "$WORK/$(basename "$f").orig" "$f"; done; }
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
  make -C "$ROOT/football-core" BUILD="$WORK/build" live-screen-test >"$WORK/out.txt" 2>&1
  st=$?
  if grep -q 'error:' "$WORK/out.txt"; then echo "$NAME: the changed copy doesn't build"; grep 'error:' "$WORK/out.txt" | head -3; exit 2; fi
  total=$((total + 1))
  echo "$NAME: exit $st, $(grep -m1 'Assertion\|Abort\|got ' "$WORK/out.txt" | cut -c1-140)"
  [ "$st" != 0 ] || fails=$((fails + 1))
}
# reading a match
plant fill-round            "$M" 'v->round=round;' 'v->round=round*0;'
plant fill-score-home       "$M" 'v->score[0]=m->rules.score[0];' 'v->score[0]=m->rules.score[1];'
plant fill-score-away       "$M" 'v->score[1]=m->rules.score[1];' 'v->score[1]=m->rules.score[0];'
plant fill-away-team        "$M" 'football_rating_unit(m,FB_HOME,(FootballUnit)u,v->rows[u],&best)' 'football_rating_unit(m,FB_AWAY,(FootballUnit)u,v->rows[u],&best)'
plant fill-other-unit       "$M" '(FootballUnit)u,v->rows[u]' '(FootballUnit)(u^1),v->rows[u]'
plant fill-best-lost        "$M" 'v->best[u]=best;' ''
plant fill-rows-unchecked   "$M" '!=MVP_ROWS)continue;' '!=MVP_ROWS+1)continue;'
plant fill-name-callback    "$M" 'name && r->member<22?name(r->member):NULL' 'name(r->member)'
plant fill-name-of-slot     "$M" 'name(r->member):NULL' 'name(r->slot):NULL'
plant fill-figures-away     "$M" '&m->lines[FB_HOME][r->member]' '&m->lines[FB_AWAY][r->member]'
plant fill-figures-of-slot  "$M" '&m->lines[FB_HOME][r->member]' '&m->lines[FB_HOME][r->slot]'
plant fill-figures-group    "$M" '(FootballGroup)r->group,v->figures' '(FootballGroup)FB_GROUP_QB,v->figures'
plant fill-cursor-first     "$M" 'v->cursor=v->best[0];
}' 'v->cursor=0;
}'
plant fill-no-match         "$M" 'if(!m)return;' ''
plant fill-not-cleared      "$M" 'memset(v,0,sizeof *v);' ''
# the cursor and the page
plant move-up-wrap          "$M" '(delta<0?MVP_ROWS-1:delta>0?1:0)' '(delta<0?MVP_ROWS-2:delta>0?1:0)'
plant move-down-two         "$M" '(delta<0?MVP_ROWS-1:delta>0?1:0)' '(delta<0?MVP_ROWS-1:delta>0?2:0)'
plant move-zero-moves       "$M" '(delta<0?MVP_ROWS-1:delta>0?1:0)' '(delta<0?MVP_ROWS-1:delta>0?1:1)'
plant unit-not-modulo       "$M" 'v->unit=unit%MVP_UNITS;v->cursor' 'v->unit=unit&3;v->cursor'
plant unit-cursor-first     "$M" 'v->cursor=v->best[v->unit];}' 'v->cursor=0;}'
plant row-always-offense    "$M" 'return &v->rows[v->unit%MVP_UNITS][v->cursor%MVP_ROWS];' 'return &v->rows[0][v->cursor%MVP_ROWS];'
plant row-cursor-lost       "$M" 'return &v->rows[v->unit%MVP_UNITS][v->cursor%MVP_ROWS];' 'return &v->rows[v->unit%MVP_UNITS][v->best[v->unit%MVP_UNITS]];'
# the top screen
plant top-title-swapped     "$M" 'u?"Defense":"Offense"' 'u?"Offense":"Defense"'
plant top-score-order       "$M" 'v->score[0],v->score[1]);' 'v->score[1],v->score[0]);'
plant top-score-words       "$M" '"Home %u - %u Away"' '"%u - %u"'
plant top-stripes-gone      "$M" 'if(i%2==0)rr_rect(' 'if(0)rr_rect('
plant top-stripes-all       "$M" 'if(i%2==0)rr_rect(' 'if(1)rr_rect('
plant top-stripes-odd       "$M" 'if(i%2==0)rr_rect(' 'if(i%2==1)rr_rect('
plant top-lines-gone        "$M" 'rr_rect(ROW_X,y+ROW_PITCH-1,ROW_W,1,' 'if(0)rr_rect(ROW_X,y+ROW_PITCH-1,ROW_W,1,'
plant top-lines-move        "$M" 'rr_rect(ROW_X,y+ROW_PITCH-1,ROW_W,1,' 'rr_rect(ROW_X,y+ROW_PITCH-2,ROW_W,1,'
plant top-cursor-on-mvp     "$M" 'if(i==v->cursor){' 'if(i==v->best[u]){'
plant top-cursor-row-height "$M" 'rr_rect(ROW_X,y,ROW_W,ROW_PITCH-1,RR_RGBA(255,255,255,34));' 'rr_rect(ROW_X,y,ROW_W,ROW_PITCH,RR_RGBA(255,255,255,34));'
plant top-cursor-arrow      "$M" 'ui_cursor(COL_CURSOR-4,y+ROW_PITCH/2-1);' ''
plant top-slot-of-row       "$M" 'COL_SLOT,y+1,SLOT_W,football_slot_names[r->slot%22]' 'COL_SLOT,y+1,SLOT_W,football_slot_names[i%22]'
plant top-name-offense      "$M" 'COL_NAME,y+1,NAME_W,v->name[u][i]' 'COL_NAME,y+1,NAME_W,v->name[0][i]'
plant top-figures-offense   "$M" 'FIGURES_W,0,v->figures[u][i]);' 'FIGURES_W,0,v->figures[0][i]);'
plant top-mvp-on-cursor     "$M" 'if(i==v->best[u])football_menu_pixel_right' 'if(i==v->cursor)football_menu_pixel_right'
plant top-mvp-everywhere    "$M" 'if(i==v->best[u])football_menu_pixel_right' 'if(1)football_menu_pixel_right'
plant top-mvp-column        "$M" 'MVP_RIGHT=336' 'MVP_RIGHT=346'
plant top-mvp-row           "$M" 'football_menu_pixel_right(MVP_RIGHT,y+4,28,FM_GOLD,"MVP")' 'football_menu_pixel_right(MVP_RIGHT,y+5,28,FM_GOLD,"MVP")'
plant top-grade-letter      "$M" 'COL_GRADE,y+1,GRADE_W,football_grade_letter((FootballGrade)r->grade)' 'COL_GRADE,y+1,GRADE_W,football_grade_letter((FootballGrade)(r->grade^1))'
plant top-unit-offense-rows "$M" 'const FootballRatingRow *r=&v->rows[u][i];
        const float y=ROW_Y' 'const FootballRatingRow *r=&v->rows[0][i];
        const float y=ROW_Y'
# the bottom screen
plant bottom-title-swapped  "$M" 'u?"Defense MVP":"Offense MVP"' 'u?"Offense MVP":"Defense MVP"'
plant bottom-title-name     "$M" 'v->name[u][v->best[u]]);' 'v->name[u][v->cursor%MVP_ROWS]);'
plant bottom-card-name      "$M" 'TEXT_X,CARD_Y+9,TEXT_W,v->name[u][v->cursor%MVP_ROWS]' 'TEXT_X,CARD_Y+9,TEXT_W,v->name[u][v->best[u]]'
plant bottom-card-slot      "$M" 'CARD_Y+30,44,football_slot_names[r->slot%22]' 'CARD_Y+30,44,football_slot_names[r->member%22]'
plant bottom-mvp-tag        "$M" 'if(v->cursor==v->best[u])football_menu_text(TS_SUMMARY_GOLD' 'if(v->cursor!=v->best[u])football_menu_text(TS_SUMMARY_GOLD'
plant bottom-mvp-tag-always "$M" 'if(v->cursor==v->best[u])football_menu_text(TS_SUMMARY_GOLD' 'if(1)football_menu_text(TS_SUMMARY_GOLD'
plant bottom-grade-letter   "$M" 'CARD_Y+54+FM_TEXT_PAD,36,football_grade_letter((FootballGrade)r->grade)' 'CARD_Y+54+FM_TEXT_PAD,36,football_grade_letter((FootballGrade)(r->grade^1))'
plant bottom-percent        "$M" 'r->standing/10,group_names' 'r->standing/100,group_names'
plant bottom-percent-points "$M" 'r->standing/10,group_names' 'r->points/10,group_names'
plant bottom-group-name     "$M" 'group_names[r->group%FB_GROUP_COUNT]' 'group_names[0]'
plant bottom-group-names    "$M" '{"QB","RB","WR/TE","OL","DL","LB","CB","S"}' '{"QB","RB","WR/TE","OL","DL","CB","LB","S"}'
plant bottom-figures        "$M" 'v->figures[u][v->cursor%MVP_ROWS]);' 'v->figures[0][v->cursor%MVP_ROWS]);'
plant bottom-platform-gone  "$M" 'ui_platform("plains",PLATFORM_X,PLATFORM_Y);' ''
plant bottom-platform-height "$M" 'PLATFORM_Y=146' 'PLATFORM_Y=140'
plant bottom-platform-column "$M" 'PLATFORM_X=70' 'PLATFORM_X=75'
plant bottom-sprite-gone    "$M" 'if(front && front->src_w && front->src_h){' 'if(0){'
plant bottom-sprite-scale   "$M" 'fminf(SPRITE_ROOM/(float)front->src_w,SPRITE_ROOM/(float)front->src_h)' 'fminf(SPRITE_ROOM/(float)front->src_h,SPRITE_ROOM/(float)front->src_h*2)'
plant bottom-sprite-room    "$M" 'SPRITE_ROOM=92' 'SPRITE_ROOM=96'
plant bottom-sprite-height  "$M" 'SPRITE_Y=98' 'SPRITE_Y=100'
plant bottom-sprite-column  "$M" 'SPRITE_X=70' 'SPRITE_X=72'
plant bottom-buttons-swapped "$M" 'u?"A: continue":"A: defense"' 'u?"A: defense":"A: continue"'
plant bottom-main-unframed  "$M" 'u?"A: continue":"A: defense",true,true' 'u?"A: continue":"A: defense",false,true'
plant bottom-step-height    "$M" 'STEP_Y=180' 'STEP_Y=184'
plant bottom-step-width     "$M" 'STEP_W=152' 'STEP_W=148'
plant bottom-step-labels    "$M" '"< previous"' '"previous"'
plant bottom-back-label     "$M" '"B: back"' '"back"'
# what a touch lands on
plant hit-previous-edge     "$M" 'x<CARD_X+STEP_W?MVP_HIT_PREVIOUS' 'x<=CARD_X+STEP_W?MVP_HIT_PREVIOUS'
plant hit-previous-start    "$M" 'x>=CARD_X && x<CARD_X+STEP_W' 'x>CARD_X && x<CARD_X+STEP_W'
plant hit-next-edge         "$M" 'x<STEP_RIGHT_X+STEP_W?MVP_HIT_NEXT' 'x<=STEP_RIGHT_X+STEP_W?MVP_HIT_NEXT'
plant hit-next-start        "$M" 'x>=STEP_RIGHT_X &&' 'x>STEP_RIGHT_X &&'
plant hit-step-bottom       "$M" 'y<STEP_Y+STEP_H)return' 'y<=STEP_Y+STEP_H)return'
plant hit-step-top          "$M" 'if(y>=STEP_Y && y<STEP_Y+STEP_H)' 'if(y>STEP_Y && y<STEP_Y+STEP_H)'
plant hit-foot-bottom       "$M" 'y<FM_FOOT_Y+FM_FOOT_H)return' 'y<=FM_FOOT_Y+FM_FOOT_H)return'
plant hit-foot-top          "$M" 'y>=FM_FOOT_Y && y<FM_FOOT_Y+FM_FOOT_H' 'y>FM_FOOT_Y && y<FM_FOOT_Y+FM_FOOT_H'
plant hit-back-edge         "$M" 'x<FM_FOOT_X+152?MVP_HIT_BACK' 'x<=FM_FOOT_X+152?MVP_HIT_BACK'
plant hit-main-edge         "$M" 'x<FM_FOOT_X+312?MVP_HIT_MAIN' 'x<=FM_FOOT_X+312?MVP_HIT_MAIN'
plant hit-main-start        "$M" 'x>=FM_FOOT_X+160 &&' 'x>FM_FOOT_X+160 &&'
plant hit-back-main-swapped "$M" 'x>=FM_FOOT_X && x<FM_FOOT_X+152?MVP_HIT_BACK:' 'x>=FM_FOOT_X && x<FM_FOOT_X+152?MVP_HIT_MAIN:'
plant hit-next-previous-swapped "$M" 'x>=CARD_X && x<CARD_X+STEP_W?MVP_HIT_PREVIOUS:' 'x>=CARD_X && x<CARD_X+STEP_W?MVP_HIT_NEXT:'
# the screen's wiring
plant screen-down-up        "$S" 'football_mvp_move(&L.mvp,button==BTN_DOWN?1:-1)' 'football_mvp_move(&L.mvp,button==BTN_DOWN?-1:1)'
plant screen-move-silent    "$S" 'football_mvp_move(&L.mvp,button==BTN_DOWN?1:-1);sound(FB_SND_UI_MOVE);' 'football_mvp_move(&L.mvp,button==BTN_DOWN?1:-1);'
plant screen-left-right     "$S" 'football_mvp_unit(&L.mvp,L.mvp.unit^1u);sound(FB_SND_UI_MOVE);' 'football_mvp_unit(&L.mvp,0);sound(FB_SND_UI_MOVE);'
plant screen-left-right-silent "$S" 'football_mvp_unit(&L.mvp,L.mvp.unit^1u);sound(FB_SND_UI_MOVE);' 'football_mvp_unit(&L.mvp,L.mvp.unit^1u);'
plant screen-back-defense   "$S" 'if(L.mvp.unit)football_mvp_unit(&L.mvp,0);else L.grades=false;' 'if(L.mvp.unit)football_mvp_unit(&L.mvp,1);else L.grades=false;'
plant screen-back-to-result "$S" 'if(L.mvp.unit)football_mvp_unit(&L.mvp,0);else L.grades=false;' 'if(L.mvp.unit)football_mvp_unit(&L.mvp,0);'
plant screen-back-silent    "$S" 'else L.grades=false; /* the field and its players come back with the result panel (update reloads them) */
        sound(FB_SND_UI_BACK);' 'else L.grades=false;'
plant screen-first-page     "$S" 'if(!L.grades){L.grades=true;football_mvp_unit(&L.mvp,0);}' 'if(!L.grades){L.grades=true;}'
plant screen-second-page    "$S" 'else if(L.mvp.unit==0)football_mvp_unit(&L.mvp,1);' 'else if(L.mvp.unit==0)football_mvp_unit(&L.mvp,0);'
plant screen-no-continue    "$S" 'else{football_career_continue(c);L.cursor=0;L.grades=false;' 'else{L.cursor=0;L.grades=false;'
plant screen-grades-stay    "$S" 'else{football_career_continue(c);L.cursor=0;L.grades=false;' 'else{football_career_continue(c);L.cursor=0;'
plant screen-keys-a-too     "$S" '&& L.grades && button!=BTN_ACTION && button!=BTN_SUBMIT){grades_input(button);return true;}' '&& L.grades){grades_input(button);return true;}'
plant screen-touch-previous "$S" 'if(hit==MVP_HIT_PREVIOUS)grades_input(BTN_UP);' 'if(hit==MVP_HIT_PREVIOUS)grades_input(BTN_DOWN);'
plant screen-touch-next     "$S" 'else if(hit==MVP_HIT_NEXT)grades_input(BTN_DOWN);' 'else if(hit==MVP_HIT_NEXT)grades_input(BTN_UP);'
plant screen-touch-back     "$S" 'else if(hit==MVP_HIT_BACK)grades_input(BTN_CANCEL);' 'else if(hit==MVP_HIT_BACK)grades_input(BTN_RIGHT);'
plant screen-touch-main     "$S" 'else if(hit==MVP_HIT_MAIN)choose_sound();' ''
plant screen-touch-anywhere "$S" 'if(c->phase==FB_CAREER_RESULT && L.grades){
        const FootballMvpHit hit' 'if(c->phase==FB_CAREER_RESULT){
        const FootballMvpHit hit'
plant screen-touch-card-goes-on "$S" 'else if(hit==MVP_HIT_MAIN)choose_sound();
        return true;' 'else if(hit==MVP_HIT_MAIN)choose_sound();else choose_sound();
        return true;'
plant screen-top-always     "$S" 'if(c->phase==FB_CAREER_RESULT && L.grades){football_mvp_draw_top(&L.mvp);return;}' 'if(c->phase==FB_CAREER_RESULT){football_mvp_draw_top(&L.mvp);return;}'
plant screen-top-never      "$S" 'if(c->phase==FB_CAREER_RESULT && L.grades){football_mvp_draw_top(&L.mvp);return;}' 'if(0){football_mvp_draw_top(&L.mvp);return;}'
plant screen-bottom-always  "$S" 'if(c->phase==FB_CAREER_RESULT && L.grades){achv_toast(true);football_mvp_draw_bottom' 'if(c->phase==FB_CAREER_RESULT){achv_toast(true);football_mvp_draw_bottom'
plant screen-bottom-never   "$S" 'if(c->phase==FB_CAREER_RESULT && L.grades){achv_toast(true);football_mvp_draw_bottom' 'if(0){achv_toast(true);football_mvp_draw_bottom'
plant screen-no-picture     "$S" 'football_mvp_draw_bottom(&L.mvp,football_render_front_frame(&L.renderer,0,L.ms));' 'football_mvp_draw_bottom(&L.mvp,NULL);'
plant screen-picture-slot   "$S" 'football_mvp_draw_bottom(&L.mvp,football_render_front_frame(&L.renderer,0,L.ms));' 'football_mvp_draw_bottom(&L.mvp,football_render_front_frame(&L.renderer,1,L.ms));'
plant screen-picture-again  "$S" 'if(member>=22 || (int)member==L.mvp_loaded)return;' 'if(member>=22)return;'
plant screen-picture-never  "$S" 'if(member>=22 || (int)member==L.mvp_loaded)return;' 'return;'
plant screen-picture-species "$S" 'menu_mon mon={.species=source->b.species,.form=source->b.form,.gender=source->b.gender,.shiny=source->b.shiny,.variant=source->variant};
    C3D_FrameSync();football_render_clear_sprites(&L.renderer);football_render_load_front' 'menu_mon mon={.species=source->b.species,.form=0,.gender=source->b.gender,.shiny=source->b.shiny,.variant=source->variant};
    C3D_FrameSync();football_render_clear_sprites(&L.renderer);football_render_load_front'
plant screen-picture-gender "$S" '.form=source->b.form,.gender=source->b.gender,.shiny=source->b.shiny,.variant=source->variant};
    C3D_FrameSync();football_render_clear_sprites(&L.renderer);football_render_load_front' '.form=source->b.form,.gender=-1,.shiny=source->b.shiny,.variant=source->variant};
    C3D_FrameSync();football_render_clear_sprites(&L.renderer);football_render_load_front'
plant screen-picture-shiny  "$S" '.shiny=source->b.shiny,.variant=source->variant};
    C3D_FrameSync();football_render_clear_sprites(&L.renderer);football_render_load_front' '.shiny=false,.variant=source->variant};
    C3D_FrameSync();football_render_clear_sprites(&L.renderer);football_render_load_front'
plant screen-picture-variant "$S" '.shiny=source->b.shiny,.variant=source->variant};
    C3D_FrameSync();football_render_clear_sprites(&L.renderer);football_render_load_front' '.shiny=source->b.shiny,.variant=0};
    C3D_FrameSync();football_render_clear_sprites(&L.renderer);football_render_load_front'
plant screen-picture-of-row "$S" 'const unsigned member=football_mvp_row(&L.mvp)->member;
    if(member>=22' 'const unsigned member=L.mvp.rows[0][L.mvp.best[0]].member;
    if(member>=22'
plant screen-field-sprites-lost "$S" 'if(L.mvp_loaded>=0 || (c->live.phase!=FB_LIVE_DEAD && c->live.phase!=FB_LIVE_END)){L.mvp_loaded=-1;assets();}' 'if(c->live.phase!=FB_LIVE_DEAD && c->live.phase!=FB_LIVE_END){L.mvp_loaded=-1;assets();}'
plant screen-grades-picture-skipped "$S" 'if(c->phase==FB_CAREER_RESULT && L.grades)mvp_picture();
    else if' 'if(0)mvp_picture();
    else if'
plant screen-fill-lost      "$S" 'football_mvp_fill(&L.mvp,&c->live,c->round,mvp_name);' '(void)mvp_name;'
plant screen-fill-round     "$S" 'football_mvp_fill(&L.mvp,&c->live,c->round,mvp_name);' 'football_mvp_fill(&L.mvp,&c->live,0,mvp_name);'
plant screen-fill-names     "$S" 'static const char *mvp_name(unsigned member){return member<22?name(L.career.roster.mon[member].b.species):"";}' 'static const char *mvp_name(unsigned member){(void)member;return "";}'
plant screen-fill-name-slot "$S" 'name(L.career.roster.mon[member].b.species):"";}' 'name(L.career.roster.mon[L.career.roster.lineup[member]].b.species):"";}'
plant screen-result-hint    "$S" '"A or tap: player grades"' '"A or tap: team progression"'
if [ "$fails" = 0 ]; then echo "$total of $total planted changes were caught"; else echo "$fails of $total planted changes were NOT caught"; exit 1; fi
