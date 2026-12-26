#!/bin/sh
# The halftime card (game/source/football_half.c), its wiring in football_live_screen.c and the career call that starts the second half: show live_screen_test can fail. Each plant changes one thing
# (restored afterwards, even on an interrupt), rebuilds the test and runs it; every changed copy must fail it (a non-zero exit from a test that built).
# Not planted, because the change cannot be told from the original: football_half_hit's isfinite guard (a NaN or an infinity falls through every comparison to "nothing" anyway), and the second
# half's resets that are done twice on purpose (half_stage, asset_offense, mvp_loaded: the update and the first press of the lineup screen each do them too), arming a match that is armed
# or done already (the same state again), the lineup list's cursor reset when the card opens (the card keeps its own cursor), and a held Pokemon let go at the second half
# (a phase change clears it before the lineup screen is next drawn); and the career call's own "is it waiting" and "22 members" checks, which the match's continue repeats (it
# refuses a match that is not waiting and a lineup that is not 22 different members).
# Usage: football-core/tests/halftime_screen_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
H="$ROOT/game/source/football_half.c"; S="$ROOT/game/source/football_live_screen.c"; C="$ROOT/football-core/src/football_career.c"
WORK=${WORK:-/tmp/halftime-screen-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
for f in "$H" "$S" "$C"; do cp "$f" "$WORK/$(basename "$f").orig"; done
restore() { for f in "$H" "$S" "$C"; do cp "$WORK/$(basename "$f").orig" "$f"; done; }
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
plant fill-round                 "$H" 'h->round=round;h->score[0]' 'h->round=round*0;h->score[0]'
plant fill-score-home            "$H" 'h->score[0]=m->rules.score[0];' 'h->score[0]=m->rules.score[1];'
plant fill-score-away            "$H" 'h->score[1]=m->rules.score[1];' 'h->score[1]=m->rules.score[0];'
plant fill-kicker-home           "$H" 'h->kicker=m->after_side==FB_AWAY?FB_AWAY:FB_HOME;' 'h->kicker=FB_HOME;'
plant fill-kicker-away           "$H" 'h->kicker=m->after_side==FB_AWAY?FB_AWAY:FB_HOME;' 'h->kicker=FB_AWAY;'
plant fill-kicker-swapped        "$H" 'h->kicker=m->after_side==FB_AWAY?FB_AWAY:FB_HOME;' 'h->kicker=m->after_side==FB_AWAY?FB_HOME:FB_AWAY;'
plant fill-kicker-raw            "$H" 'h->kicker=m->after_side==FB_AWAY?FB_AWAY:FB_HOME;' 'h->kicker=m->after_side;'
plant fill-cursor                "$H" 'h->cursor=1;
    if(!m)return;' 'h->cursor=0;
    if(!m)return;'
plant fill-null-crash            "$H" '    if(!m)return;
    h->round=round;' '    h->round=round;'
plant fill-away-lines            "$H" 'const FootballLine *l=&m->lines[FB_HOME][i];' 'const FootballLine *l=&m->lines[FB_AWAY][i];'
plant fill-members               "$H" 'for(unsigned i=0;i<22;++i){
        const FootballLine' 'for(unsigned i=0;i<11;++i){
        const FootballLine'
plant fill-sum-pass-att          "$H" 'pass_att+=l->pass_att;' 'pass_att+=0*l->pass_att;'
plant fill-sum-pass-cmp          "$H" 'pass_cmp+=l->pass_cmp;' 'pass_cmp+=0*l->pass_cmp;'
plant fill-sum-pass-yds          "$H" 'pass_yds+=l->pass_yds;' 'pass_yds+=0*l->pass_yds;'
plant fill-sum-pass-td           "$H" 'pass_td+=l->pass_td;' 'pass_td+=0*l->pass_td;'
plant fill-sum-pass-int          "$H" 'pass_int+=l->pass_int;' 'pass_int+=0*l->pass_int;'
plant fill-sum-carries           "$H" 'carries+=l->carries;' 'carries+=0*l->carries;'
plant fill-sum-rush-yds          "$H" 'rush_yds+=l->rush_yds;' 'rush_yds+=0*l->rush_yds;'
plant fill-sum-rush-td           "$H" 'rush_td+=l->rush_td;' 'rush_td+=0*l->rush_td;'
plant fill-sum-catches           "$H" 'catches+=l->catches;' 'catches+=0*l->catches;'
plant fill-sum-rec-yds           "$H" 'rec_yds+=l->rec_yds;' 'rec_yds+=0*l->rec_yds;'
plant fill-sum-rec-td            "$H" 'rec_td+=l->rec_td;' 'rec_td+=0*l->rec_td;'
plant fill-sum-tackles           "$H" 'tackles+=l->tackles;' 'tackles+=0*l->tackles;'
plant fill-sum-sacks             "$H" 'sacks+=l->sacks;' 'sacks+=0*l->sacks;'
plant fill-sum-ints              "$H" 'ints+=l->ints;' 'ints+=0*l->ints;'
plant fill-sum-fg-att            "$H" 'fg_att+=l->fg_att;' 'fg_att+=0*l->fg_att;'
plant fill-sum-fg-made           "$H" 'fg_made+=l->fg_made;' 'fg_made+=0*l->fg_made;'
plant fill-sum-xp-att            "$H" 'xp_att+=l->xp_att;' 'xp_att+=0*l->xp_att;'
plant fill-sum-xp-made           "$H" 'xp_made+=l->xp_made;' 'xp_made+=0*l->xp_made;'
plant fill-sum-punts             "$H" 'punts+=l->punts;' 'punts+=0*l->punts;'
plant fill-sum-fumbles           "$H" 'fumbles+=l->fumbles;' 'fumbles+=0*l->fumbles;'
plant fill-passing-order         "$H" 'pass_cmp,pass_att,pass_yds,pass_td,pass_int);' 'pass_att,pass_cmp,pass_yds,pass_td,pass_int);'
plant fill-giveaways-fumbles     "$H" '"%ld INT  %ld FUM",pass_int,fumbles);' '"%ld INT  %ld FUM",ints,fumbles);'
plant fill-kicking-order         "$H" 'fg_made,fg_att,xp_made,xp_att,punts);' 'fg_att,fg_made,xp_att,xp_made,punts);'
plant label-passing              "$H" '"Passing");' '"Passes");'
plant label-giveaways            "$H" '"Giveaways");' '"Turnovers");'
plant move-sticks                "$H" 'h->cursor^=1u;' 'h->cursor=1;'
plant top-score-text             "$H" '"Home %u - %u Away",h->score[0],h->score[1]' '"Home %u - %u Away",h->score[1],h->score[0]'
plant top-title                  "$H" '"Halftime");
    snprintf(line' '"Half time");
    snprintf(line'
plant top-first-half             "$H" '"First half");' '"1st half");'
plant top-stripe-odd             "$H" 'if(i%2==0)rr_rect(ROW_X,y,ROW_W,ROW_PITCH' 'if(i%2==1)rr_rect(ROW_X,y,ROW_W,ROW_PITCH'
plant top-line-missing           "$H" '        rr_rect(ROW_X,y+ROW_PITCH-1,ROW_W,1,RR_RGBA(0,0,0,48));
' ''
plant top-row-pitch              "$H" 'ROW_Y=62,ROW_PITCH=24' 'ROW_Y=62,ROW_PITCH=22'
plant top-row-y                  "$H" 'ROW_Y=62,ROW_PITCH=24' 'ROW_Y=64,ROW_PITCH=24'
plant top-value-column           "$H" 'COL_VALUE=128' 'COL_VALUE=132'
plant top-label-column           "$H" 'COL_LABEL=24' 'COL_LABEL=26'
plant top-values-label-swapped   "$H" 'football_menu_text(TS_WINDOW,FM_PX_BODY,COL_VALUE,y+5,VALUE_W,h->value[i]);' 'football_menu_text(TS_WINDOW,FM_PX_BODY,COL_VALUE,y+5,VALUE_W,h->label[i]);'
plant top-kick-swapped           "$H" 'h->kicker==FB_HOME?"You kick off the second half":"The opponent kicks off the second half"' 'h->kicker==FB_HOME?"The opponent kicks off the second half":"You kick off the second half"'
plant top-background             "$H" 'football_menu_top_bg(h->round);' 'football_menu_top_bg(0);'
plant bottom-cursor-change       "$H" '"Change positions",h->cursor==0,true' '"Change positions",h->cursor==1,true'
plant bottom-cursor-continue     "$H" '"Second half",h->cursor==1,true' '"Second half",h->cursor==0,true'
plant bottom-foot                "$H" 'football_menu_foot("A: select");' 'football_menu_foot("A: go");'
plant bottom-head                "$H" 'football_menu_head("Halftime",NULL);' 'football_menu_head("Match",NULL);'
plant bottom-note-missing        "$H" '    football_menu_pixel_wrap(NOTE_X+NOTE_PAD,NOTE_Y+NOTE_PAD,NOTE_W-2*NOTE_PAD,5,0,"CHOOSE' '    football_menu_pixel_wrap(NOTE_X+NOTE_PAD,NOTE_Y+NOTE_PAD,NOTE_W-2*NOTE_PAD,5,0,"Choose'
plant hit-left-edge              "$H" 'x<BUTTON_X || x>=BUTTON_X+BUTTON_W' 'x<=BUTTON_X || x>=BUTTON_X+BUTTON_W'
plant hit-right-edge             "$H" 'x<BUTTON_X || x>=BUTTON_X+BUTTON_W' 'x<BUTTON_X || x>BUTTON_X+BUTTON_W'
plant hit-change-top             "$H" 'y>=CHANGE_Y && y<CHANGE_Y+BUTTON_H' 'y>CHANGE_Y && y<CHANGE_Y+BUTTON_H'
plant hit-change-bottom          "$H" 'y>=CHANGE_Y && y<CHANGE_Y+BUTTON_H' 'y>=CHANGE_Y && y<=CHANGE_Y+BUTTON_H'
plant hit-continue-top           "$H" 'y>=CONTINUE_Y && y<CONTINUE_Y+BUTTON_H' 'y>CONTINUE_Y && y<CONTINUE_Y+BUTTON_H'
plant hit-continue-bottom        "$H" 'y>=CONTINUE_Y && y<CONTINUE_Y+BUTTON_H' 'y>=CONTINUE_Y && y<=CONTINUE_Y+BUTTON_H'
plant hit-swapped                "$H" 'return HALF_HIT_CHANGE;
    if(y>=CONTINUE_Y' 'return HALF_HIT_CONTINUE;
    if(y>=CONTINUE_Y'
plant arm-never                  "$S" 'football_live_halftime_arm(&c->live); /* a match started' '(void)0; /* a match started'
plant arm-outside-match          "$S" 'if(c->phase==FB_CAREER_MATCH && c->live.halftime==FB_HALFTIME_OFF)football_live_halftime_arm' 'if(c->live.halftime==FB_HALFTIME_OFF)football_live_halftime_arm'
plant card-outside-match         "$S" 'if(c->phase==FB_CAREER_MATCH && football_live_halftime_waiting(&c->live)){
        if(!L.half_stage)' 'if(football_live_halftime_waiting(&c->live)){
        if(!L.half_stage)'
plant card-never                 "$S" 'if(!L.half_stage){football_half_fill(&L.half,&c->live,c->round);L.half_stage=1;' 'if(!L.half_stage){football_half_fill(&L.half,&c->live,c->round);L.half_stage=0;'
plant card-round                 "$S" 'football_half_fill(&L.half,&c->live,c->round);L.half_stage=1;' 'football_half_fill(&L.half,&c->live,0);L.half_stage=1;'
plant card-refilled              "$S" 'if(!L.half_stage){football_half_fill(' 'if(1){football_half_fill('
plant lineup-picture-never      "$S" 'if(L.half_stage==2)preview(); /* the picture' 'if(L.half_stage==2){} /* the picture'
plant top-card-never             "$S" 'if(L.half_stage==1){football_half_draw_top(&L.half);return;}' 'if(L.half_stage==9){football_half_draw_top(&L.half);return;}'
plant top-lineup-never           "$S" 'if(L.half_stage==2){const FootballCareerPhase real=c->phase;c->phase=FB_CAREER_LINEUP;top_menu();c->phase=real;return;}' 'if(L.half_stage==9){const FootballCareerPhase real=c->phase;c->phase=FB_CAREER_LINEUP;top_menu();c->phase=real;return;}'
plant top-lineup-phase-kept      "$S" 'c->phase=FB_CAREER_LINEUP;top_menu();c->phase=real;return;}' 'c->phase=FB_CAREER_LINEUP;top_menu();(void)real;return;}'
plant bottom-card-never          "$S" 'if(L.half_stage==1){football_half_draw_bottom(&L.half);return;}' 'if(L.half_stage==9){football_half_draw_bottom(&L.half);return;}'
plant bottom-lineup-never        "$S" 'if(L.half_stage==2){const FootballCareerPhase real=c->phase;c->phase=FB_CAREER_LINEUP;football_menu_bottom();bottom_menu();c->phase=real;return;}' 'if(L.half_stage==9){const FootballCareerPhase real=c->phase;c->phase=FB_CAREER_LINEUP;football_menu_bottom();bottom_menu();c->phase=real;return;}'
plant bottom-lineup-phase-kept   "$S" 'c->phase=FB_CAREER_LINEUP;football_menu_bottom();bottom_menu();c->phase=real;return;}' 'c->phase=FB_CAREER_LINEUP;football_menu_bottom();bottom_menu();(void)real;return;}'
plant lineup-head-plain          "$S" 'football_menu_head(L.half_stage?"Second half":"Lineup",L.half_stage?"A: pick up    B: back":"A: pick up    B: ready");' 'football_menu_head("Lineup","A: pick up    B: ready");'
plant lineup-head-hint           "$S" 'L.half_stage?"A: pick up    B: back":"A: pick up    B: ready"' '"A: pick up    B: ready"'
plant lineup-button              "$S" 'buttons(L.editing?"Cancel":"Auto-assign",L.half_stage?"Second half":"Ready",true);' 'buttons(L.editing?"Cancel":"Auto-assign","Ready",true);'
plant key-card-move              "$S" 'if(button==BTN_UP || button==BTN_DOWN){football_half_move(&L.half);sound(FB_SND_UI_MOVE);}' 'if(button==BTN_UP || button==BTN_DOWN){football_half_move(&L.half);}'
plant key-card-move-left-right   "$S" 'if(button==BTN_UP || button==BTN_DOWN){football_half_move(&L.half);sound(FB_SND_UI_MOVE);}' 'if(button==BTN_UP || button==BTN_DOWN || button==BTN_LEFT){football_half_move(&L.half);sound(FB_SND_UI_MOVE);}'
plant key-card-choose            "$S" 'else if(button==BTN_ACTION || button==BTN_SUBMIT)half_choose(L.half.cursor);' 'else if(button==BTN_ACTION)half_choose(L.half.cursor);'
plant key-card-choose-cancel     "$S" 'else if(button==BTN_ACTION || button==BTN_SUBMIT)half_choose(L.half.cursor);' 'else if(button==BTN_ACTION || button==BTN_SUBMIT || button==BTN_CANCEL)half_choose(L.half.cursor);'
plant choose-swapped             "$S" 'if(button==0){L.half_stage=2;L.cursor=0;L.editing=false;sound(FB_SND_UI_CHOOSE);}else half_continue();' 'if(button==1){L.half_stage=2;L.cursor=0;L.editing=false;sound(FB_SND_UI_CHOOSE);}else half_continue();'
plant choose-silent              "$S" 'if(button==0){L.half_stage=2;L.cursor=0;L.editing=false;sound(FB_SND_UI_CHOOSE);}' 'if(button==0){L.half_stage=2;L.cursor=0;L.editing=false;}'
plant choose-editing             "$S" 'if(button==0){L.half_stage=2;L.cursor=0;L.editing=false;' 'if(button==0){L.half_stage=2;L.cursor=0;L.editing=true;'
plant continue-error-silent      "$S" 'if(!football_career_halftime_continue(&L.career)){sound(FB_SND_UI_ERROR);return;}' 'if(!football_career_halftime_continue(&L.career)){return;}'
plant continue-error-goes-on     "$S" 'if(!football_career_halftime_continue(&L.career)){sound(FB_SND_UI_ERROR);return;}' 'if(!football_career_halftime_continue(&L.career)){sound(FB_SND_UI_ERROR);}'
plant continue-silent            "$S" 'L.mvp_loaded=-1; /* the second half'\''s players stand in new places: the sprites are loaded again */
    sound(FB_SND_UI_CHOOSE);' 'L.mvp_loaded=-1;
    '
plant continue-cursor-kept       "$S" 'L.half_stage=0;L.cursor=0;L.editing=false;L.asset_offense=-1;' 'L.half_stage=0;L.editing=false;L.asset_offense=-1;'
plant lineup-b-leaves            "$S" 'if(button==BTN_CANCEL){if(L.editing)L.editing=false;else{L.half_stage=1;L.cursor=0;}sound(FB_SND_UI_BACK);return true;}' 'if(button==BTN_CANCEL){L.editing=false;L.half_stage=1;L.cursor=0;sound(FB_SND_UI_BACK);return true;}'
plant lineup-b-silent            "$S" 'else{L.half_stage=1;L.cursor=0;}sound(FB_SND_UI_BACK);return true;}' 'else{L.half_stage=1;L.cursor=0;}return true;}'
plant lineup-b-stays             "$S" 'if(L.editing)L.editing=false;else{L.half_stage=1;L.cursor=0;}sound(FB_SND_UI_BACK);return true;}' 'if(L.editing)L.editing=false;else{L.cursor=0;}sound(FB_SND_UI_BACK);return true;}'
plant lineup-b-card-cursor       "$S" 'if(L.editing)L.editing=false;else{L.half_stage=1;L.cursor=0;}sound(FB_SND_UI_BACK);return true;}' 'if(L.editing)L.editing=false;else{L.half_stage=1;L.cursor=0;football_half_fill(&L.half,&L.career.live,L.career.round);}sound(FB_SND_UI_BACK);return true;}'
plant lineup-keys-phase          "$S" 'const FootballCareerPhase real=L.career.phase;L.career.phase=FB_CAREER_LINEUP;
    const bool handled=input_phase(button);' 'const FootballCareerPhase real=L.career.phase;
    const bool handled=input_phase(button);'
plant lineup-keys-phase-kept     "$S" 'const bool handled=input_phase(button);
    L.career.phase=real;return handled;' 'const bool handled=input_phase(button);
    (void)real;return handled;'
plant keys-half-first            "$S" '    if(L.half_stage)return half_input(button);
    return input_phase(button);' '    if(L.half_stage==9)return half_input(button);
    return input_phase(button);'
plant keys-menu-after-half       "$S" '    if(button==BTN_MENU){pause_menu();return true;}
    if(L.half_stage)return half_input(button);' '    if(L.half_stage)return half_input(button);
    if(button==BTN_MENU){pause_menu();return true;}'
plant touch-card-swapped         "$S" 'L.half.cursor=hit==HALF_HIT_CHANGE?0:1;half_choose(L.half.cursor);' 'L.half.cursor=hit==HALF_HIT_CHANGE?1:0;half_choose(L.half.cursor);'
plant touch-card-cursor          "$S" '{L.half.cursor=hit==HALF_HIT_CHANGE?0:1;half_choose(L.half.cursor);}' '{half_choose(hit==HALF_HIT_CHANGE?0:1);}'
plant touch-card-anywhere        "$S" 'if(hit!=HALF_HIT_NONE){L.half.cursor' 'if(1){L.half.cursor'
plant touch-foot-edge            "$S" 'if(y>=FM_FOOT_Y-4){sound(FB_SND_UI_CHOOSE);if(x<160){if(L.editing)L.editing=false;else football_roster_autofill(&L.career.roster);}else half_continue();return true;}' 'if(y>=FM_FOOT_Y-6){sound(FB_SND_UI_CHOOSE);if(x<160){if(L.editing)L.editing=false;else football_roster_autofill(&L.career.roster);}else half_continue();return true;}'
plant touch-foot-edge-down       "$S" 'if(y>=FM_FOOT_Y-4){sound(FB_SND_UI_CHOOSE);if(x<160){if(L.editing)L.editing=false;else football_roster_autofill' 'if(y>=FM_FOOT_Y-2){sound(FB_SND_UI_CHOOSE);if(x<160){if(L.editing)L.editing=false;else football_roster_autofill'
plant touch-foot-silent          "$S" 'if(y>=FM_FOOT_Y-4){sound(FB_SND_UI_CHOOSE);if(x<160){if(L.editing)L.editing=false;else football_roster_autofill' 'if(y>=FM_FOOT_Y-4){if(x<160){if(L.editing)L.editing=false;else football_roster_autofill'
plant touch-foot-split           "$S" 'if(x<160){if(L.editing)L.editing=false;else football_roster_autofill(&L.career.roster);}else half_continue();return true;}' 'if(x<164){if(L.editing)L.editing=false;else football_roster_autofill(&L.career.roster);}else half_continue();return true;}'
plant touch-foot-left-cancel     "$S" 'if(x<160){if(L.editing)L.editing=false;else football_roster_autofill(&L.career.roster);}else half_continue();return true;}' 'if(x<160){football_roster_autofill(&L.career.roster);}else half_continue();return true;}'
plant touch-foot-left-always-cancel "$S" 'if(x<160){if(L.editing)L.editing=false;else football_roster_autofill(&L.career.roster);}else half_continue();return true;}' 'if(x<160){L.editing=false;}else half_continue();return true;}'
plant touch-foot-right-ready     "$S" 'else football_roster_autofill(&L.career.roster);}else half_continue();return true;}' 'else football_roster_autofill(&L.career.roster);}else{L.half_stage=1;}return true;}'
plant touch-rows-phase           "$S" '        const FootballCareerPhase real=L.career.phase;L.career.phase=FB_CAREER_LINEUP;
        const bool handled=touch_phase(x,y);' '        const FootballCareerPhase real=L.career.phase;
        const bool handled=touch_phase(x,y);'
plant touch-rows-phase-kept      "$S" 'const bool handled=touch_phase(x,y);
        L.career.phase=real;return handled;' 'const bool handled=touch_phase(x,y);
        (void)real;return handled;'
plant touch-half-first           "$S" '    (void)s;
    if(L.half_stage==1){
        const FootballHalfHit hit' '    (void)s;
    if(L.half_stage==9){
        const FootballHalfHit hit'
plant career-any-phase           "$C" 'if(!c || c->phase!=FB_CAREER_MATCH || c->roster.count!=22 || !football_live_halftime_waiting(&c->live))return false;' 'if(!c || c->roster.count!=22 || !football_live_halftime_waiting(&c->live))return false;'
plant career-lineup-ignored      "$C" 'return football_live_halftime_continue(&c->live,c->roster.lineup);' 'return football_live_halftime_continue(&c->live,NULL);'
plant career-null-crash          "$C" 'if(!c || c->phase!=FB_CAREER_MATCH || c->roster.count!=22 || !football_live_halftime_waiting' 'if(c->phase!=FB_CAREER_MATCH || c->roster.count!=22 || !football_live_halftime_waiting'
echo "$((total - fails)) of $total planted changes were caught"
[ "$fails" = 0 ]
