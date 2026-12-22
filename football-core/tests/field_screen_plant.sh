#!/bin/sh
# The Field page and the summon messages: show live_screen_test and live_art_test can fail. Each plant changes one thing in game/source/football_live_screen.c
# or football_live_art.c (restored afterwards, even on an interrupt), rebuilds the test that covers it and runs it; every changed copy must fail it (a
# non-zero exit from a test that built). The Makefile's live-screen-test and live-art-test targets are the ones it runs.
# Usage: football-core/tests/field_screen_plant.sh   (from any folder; needs the game-core libraries built, as make -C football-core test does)
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
S="$ROOT/game/source/football_live_screen.c"
A="$ROOT/game/source/football_live_art.c"
WORK=${WORK:-/tmp/field-screen-plant}
rm -rf "$WORK"; mkdir -p "$WORK"
cp "$S" "$WORK/screen.orig"; cp "$A" "$WORK/art.orig"
restore() { cp "$WORK/screen.orig" "$S"; cp "$WORK/art.orig" "$A"; }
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
LS=live-screen-test; LA=live-art-test
# Which pages there are
plant page-always        "$S" 'return m->field.weather || m->field.terrain || football_weather_options(m,FB_HOME,o)>0;' 'return (void)o,true;' $LS
plant page-never         "$S" 'return m->field.weather || m->field.terrain || football_weather_options(m,FB_HOME,o)>0;' 'return (void)o,false;' $LS
plant page-in-force-only "$S" 'return m->field.weather || m->field.terrain || football_weather_options(m,FB_HOME,o)>0;' 'return (void)o,m->field.weather || m->field.terrain;' $LS
plant page-options-only  "$S" 'return m->field.weather || m->field.terrain || football_weather_options(m,FB_HOME,o)>0;' 'return football_weather_options(m,FB_HOME,o)>0;' $LS
plant page-on-the-try    "$S" 'if(m->phase!=FB_LIVE_CALL || (m->rules.offense==FB_HOME && m->conversion==1))return false;' 'if(m->phase!=FB_LIVE_CALL)return false;' $LS
plant offense-not-counted "$S" 'return offensive_pages()+(m->conversion?0:1)+field;' 'return offensive_pages()+(m->conversion?0:1)+field*0;' $LS
plant defense-not-counted "$S" 'return (FB_DEF_COUNT+3)/4+field;' 'return (FB_DEF_COUNT+3)/4+field*0;' $LS
plant field-before-special "$S" 'static bool special_page(void){return L.career.live.rules.offense==FB_HOME&&!L.career.live.conversion&&L.play_page==offensive_pages();}' 'static bool special_page(void){return L.career.live.rules.offense==FB_HOME&&!L.career.live.conversion&&L.play_page==offensive_pages()+(field_wanted()?1:0);}' $LS
plant empty-page-no-cursor "$S" 'const unsigned n=field_options(o)?field_options(o):1;' 'const unsigned n=field_options(o);' $LS
# Arming
plant arm-never-off      "$S" 'm->field.pending[FB_HOME]==member+1u?-1:(int)member' '(int)member' $LS
plant arm-first-row      "$S" 'const unsigned member=o[L.cursor].member;' 'const unsigned member=o[0].member;' $LS
plant arm-info-page-ok   "$S" '    if(L.cursor>=n)return false;
    const unsigned member' '    if(L.cursor>=n)return true;
    const unsigned member' $LS
plant call-with-field    "$S" '            if(field_page())return field_use();' '            if(field_page()&&0)return field_use();' $LS
plant armed-not-shown    "$S" 'if(f->pending[FB_HOME]==op->member+1u){r->value="Armed";' 'if(0&&f->pending[FB_HOME]==op->member+1u){r->value="Armed";' $LS
plant tap-row-ignored    "$S" 'if(option<field_options(o)){L.cursor=option;choose_sound();}}' 'if(option<field_options(o)){L.cursor=option;}}' $LS
plant tap-bar-ignored    "$S" 'else if(y>=FM_FOOT_Y-2){L.play_page=(L.play_page+1)%pages();L.cursor=0;sound(FB_SND_UI_MOVE);}
            return true;' 'return true;' $LS
# The messages
plant no-message         "$S" '            announce_begin();
            L.ignore_keys=true;' '            if(0)announce_begin();
            L.ignore_keys=true;' $LS
plant snap-not-held      "$S" 'football_career_tick(c,framing || telling?0:ms,controls);' 'football_career_tick(c,framing || (telling&&0)?0:ms,controls);' $LS
plant a-does-not-skip    "$S" 'skip=(controls->pressed&FB_LIVE_ACTION)!=0;' 'skip=false;' $LS
plant b-ignored          "$S" 'if(undo && football_live_undo(m)){L.field_ms=0;return false;}' 'if(0 && undo && football_live_undo(m)){L.field_ms=0;return false;}' $LS
plant never-goes-by      "$S" 'if(skip || ms>=L.field_ms){' 'if(skip){' $LS
plant too-short          "$S" 'enum { FIELD_NOTE_MS=1600,FLASH_MS=500 };' 'enum { FIELD_NOTE_MS=800,FLASH_MS=500 };' $LS
plant too-long           "$S" 'enum { FIELD_NOTE_MS=1600,FLASH_MS=500 };' 'enum { FIELD_NOTE_MS=3200,FLASH_MS=500 };' $LS
plant input-leaks        "$S" 'controls->pressed=0;controls->receiver=-1;
    if(undo' 'controls->receiver=-1;
    if(undo' $LS
plant second-never       "$S" 'if(L.field_note+1<m->field.notes)field_say(L.field_note+1);else L.field_ms=0;' 'L.field_ms=0;' $LS
plant first-again        "$S" 'field_say(L.field_note+1);else L.field_ms=0;' 'field_say(0);else L.field_ms=0;' $LS
plant old-notes-told     "$S" 'if(m->phase==FB_LIVE_SET && m->field.notes)field_say(0);' 'if(m->phase==FB_LIVE_SET)field_say(0);' $LS
plant opponent-unmarked  "$S" 'n->side==FB_HOME?"":"Opposing "' '""' $LS
plant own-marked         "$S" 'n->side==FB_HOME?"":"Opposing "' '"Opposing "' $LS
plant wrong-team-name    "$S" 'const unsigned species=n->side==FB_HOME?L.career.roster.mon[n->member%22].b.species:m->away_species[n->member%22];' 'const unsigned species=n->side==FB_HOME?m->away_species[n->member%22]:L.career.roster.mon[n->member%22].b.species;' $LS
plant locked-plain       "$S" 'locked?"made the sunlight extremely harsh"' 'false?"made the sunlight extremely harsh"' $LS
plant rain-words         "$S" '"summoned the rain"' '"summoned the rainfall"' $LS
plant clear-words        "$S" 'return "cleared the weather";' 'return "changed the weather";' $LS
plant terrain-words      "$S" 'case FB_TERRAIN_ELECTRIC:return "charged the field with electricity";' 'case FB_TERRAIN_ELECTRIC:return "changed the field";' $LS
plant help-not-changed   "$S" '    if(telling)help=football_live_can_undo(m)?"A: go on     B: choose another play":"A: go on";' '    if(telling&&0)help="A: go on";' $LS
plant button-not-changed "$S" 'const char *action=telling?"A: Go on":' 'const char *action=' $LS
plant notice-not-drawn   "$S" 'L.renderer.message=held?L.field_text:NULL;' 'L.renderer.message=NULL;' $LS
plant status-not-shown   "$S" 'football_menu_text(TS_WINDOW,FM_PX_SMALL,FM_LIST_X+14,y+8,FM_LIST_W-28,f->locked?"Nothing can change this weather.":"None of your Pokemon can change the field now.");' 'football_menu_text(TS_WINDOW,FM_PX_SMALL,FM_LIST_X+14,y+8,FM_LIST_W-28,"None of your Pokemon can change the field now.");' $LS
plant half-wrong         "$S" 'const char *until=f->half==1?"until halftime":"until the end of the game";' 'const char *until="until halftime";' $LS
# The top screen
plant tag-left           "$A" 'label(r,tag,392-(float)strlen(tag)*6.5f,24,.40f,HUD_WHITE);' 'label(r,tag,12,24,.40f,HUD_WHITE);' $LA
plant tag-no-terrain     "$A" 'snprintf(out,size,"%s",w?w:t?t:"")' 'snprintf(out,size,"%s",w?w:"")' $LA
plant tag-no-weather     "$A" 'if(w && t)snprintf(out,size,"%s + %s",w,t);else snprintf(out,size,"%s",w?w:t?t:"");' 'if(w && t)snprintf(out,size,"%s + %s",t,w);else snprintf(out,size,"%s",w?w:t?t:"");' $LA
plant tag-never          "$A" 'if(tag[0])label(r,tag,392-(float)strlen(tag)*6.5f,24,.40f,HUD_WHITE);' 'if(0)label(r,tag,392-(float)strlen(tag)*6.5f,24,.40f,HUD_WHITE);' $LA
plant tag-name           "$A" '[FB_WEATHER_RAIN]="RAIN"' '[FB_WEATHER_RAIN]="WET"' $LA
plant notice-too-wide    "$A" 'if(width>SCOREBOARD_TEXT_W)scale*=SCOREBOARD_TEXT_W/width;' 'if(0)scale*=SCOREBOARD_TEXT_W/width;' $LA
plant notice-window-wide "$A" '#define SCOREBOARD_TEXT_W 368.0f' '#define SCOREBOARD_TEXT_W 400.0f' $LA
plant notice-off-centre  "$A" 'label_runs(r,s,200-shown/2,(44-30*scale)/2,scale);' 'label_runs(r,s,190-shown/2,(44-30*scale)/2,scale);' $LA
plant notice-centred-unshrunk "$A" 'const float shown=label_runs_at(r,s,0,0,scale,false);' 'const float shown=width;' $LA
plant notice-low         "$A" 'label_runs(r,s,200-shown/2,(44-30*scale)/2,scale);' 'label_runs(r,s,200-shown/2,44-30*scale,scale);' $LA
plant notice-small       "$A" 'float scale=.6f;
    const float width=label_runs_at' 'float scale=.5f;
    const float width=label_runs_at' $LA
plant notice-drawn-twice "$A" '        if(draw)C2D_DrawText(&t,C2D_WithColor,x+(float)a*space,y,.9f,scale,scale,color);' '        if(draw || 1)C2D_DrawText(&t,C2D_WithColor,x+(float)a*space,y,.9f,scale,scale,color);' $LA
plant notice-never-drawn "$A" '        if(draw)C2D_DrawText(&t,C2D_WithColor,x+(float)a*space,y,.9f,scale,scale,color);' '        if(draw && 0)C2D_DrawText(&t,C2D_WithColor,x+(float)a*space,y,.9f,scale,scale,color);' $LA
plant notice-empty       "$A" 'const char *message=r->message && r->message[0]?r->message:' 'const char *message=r->message?r->message:' $LA
plant notice-ignored     "$A" 'const char *message=r->message && r->message[0]?r->message:' 'const char *message=false?r->message:' $LA
plant notice-score-too   "$A" '    if(message){scoreboard_message(r,message);return;}' '    if(message)scoreboard_message(r,message);' $LA
plant notice-no-window   "$A" '    hud_window(false,0,0,400,44,.8f);
    const char *message' '    const char *message' $LA
plant plain-floats       "$A" '    if(has_banner && big_moment(m)){' '    if(has_banner){' $LA
plant plain-not-shown    "$A" 'has_banner && !big_moment(m)?line:NULL;' 'has_banner && !big_moment(m) && 0?line:NULL;' $LA
plant big-on-scoreboard  "$A" 'has_banner && !big_moment(m)?line:NULL;' 'has_banner?line:NULL;' $LA
plant big-never-floats   "$A" '    if(has_banner && big_moment(m)){' '    if(has_banner && big_moment(m) && 0){' $LA
plant big-touchdown      "$A" 'return m->event==FB_EVENT_TOUCHDOWN || m->event==FB_EVENT_INTERCEPTION' 'return m->event==FB_EVENT_INTERCEPTION' $LA
plant big-interception   "$A" 'm->event==FB_EVENT_TOUCHDOWN || m->event==FB_EVENT_INTERCEPTION || m->event==FB_EVENT_SACK' 'm->event==FB_EVENT_TOUCHDOWN || m->event==FB_EVENT_SACK' $LA
plant big-sack           "$A" 'm->event==FB_EVENT_INTERCEPTION || m->event==FB_EVENT_SACK || m->event==FB_EVENT_FUMBLE' 'm->event==FB_EVENT_INTERCEPTION || m->event==FB_EVENT_FUMBLE' $LA
plant big-fumble         "$A" 'm->event==FB_EVENT_SACK || m->event==FB_EVENT_FUMBLE;' 'm->event==FB_EVENT_SACK;' $LA
plant big-any-event      "$A" 'return m->event==FB_EVENT_TOUCHDOWN ||' 'return m->event==FB_EVENT_PUNT || m->event==FB_EVENT_TOUCHDOWN ||' $LA
plant notice-stays       "$S" 'L.renderer.message=held?L.field_text:NULL;' 'L.renderer.message=L.field_text;' $LS
# The base colours before the snap
plant base-home-only     "$S" 'for(unsigned i=0;i<FB_RENDER_ACTOR_CAP;++i)L.renderer.base[i]' 'for(unsigned i=0;i<11;++i)L.renderer.base[i]' $LS
plant base-away-only     "$S" 'for(unsigned i=0;i<FB_RENDER_ACTOR_CAP;++i)L.renderer.base[i]' 'for(unsigned i=11;i<FB_RENDER_ACTOR_CAP;++i)L.renderer.base[i]' $LS
plant base-inverted      "$S" '(int8_t)(before_snap?football_weather_actor_trend(m,i):0)' '(int8_t)(before_snap?-football_weather_actor_trend(m,i):0)' $LS
plant base-over-message  "$S" '(m->phase==FB_LIVE_CALL || m->phase==FB_LIVE_SET) && !L.field_ms;' '(m->phase==FB_LIVE_CALL || m->phase==FB_LIVE_SET);' $LS
plant base-in-play       "$S" '(m->phase==FB_LIVE_CALL || m->phase==FB_LIVE_SET) && !L.field_ms;' '(m->phase==FB_LIVE_CALL || m->phase==FB_LIVE_SET || m->phase==FB_LIVE_PLAY) && !L.field_ms;' $LS
plant base-not-at-call   "$S" '(m->phase==FB_LIVE_CALL || m->phase==FB_LIVE_SET) && !L.field_ms;' '(m->phase==FB_LIVE_SET) && !L.field_ms;' $LS
plant base-not-set       "$S" '(m->phase==FB_LIVE_CALL || m->phase==FB_LIVE_SET) && !L.field_ms;' '(m->phase==FB_LIVE_CALL) && !L.field_ms;' $LS
plant base-never         "$S" '            field_look();
' '            if(0)field_look();
' $LS
plant legend-green       "$S" 'football_menu_text(TS_SUMMARY_GREEN,FM_PX_SMALL,FM_LIST_X+14,y+40,FM_LIST_W-28,"Green base: the conditions help that player");' '' $LS
plant legend-red         "$S" 'football_menu_text(TS_SUMMARY_RED,FM_PX_SMALL,FM_LIST_X+14,y+58,FM_LIST_W-28,"Red base: they hurt him");' '' $LS
plant art-colours-swapped "$A" 'r->base[i]>0?BASE_HELPED:BASE_HURT' 'r->base[i]>0?BASE_HURT:BASE_HELPED' $LA
plant art-red-missing    "$A" 'if(r->base[i]!=0)rect(' 'if(r->base[i]>0)rect(' $LA
plant art-green-missing  "$A" 'if(r->base[i]!=0)rect(' 'if(r->base[i]<0)rect(' $LA
plant art-base-same-size "$A" 'rect(x-shadow/2-2,y+7,shadow+4,6,.10f,' 'rect(x-shadow/2,y+8,shadow,4,.10f,' $LA
plant art-base-ignored   "$A" 'if(r->base[i]!=0)rect(' 'if(0)rect(' $LA
plant art-dark-lost      "$A" 'else rect(x-shadow/2,y+8,shadow,4,.10f,C2D_Color32(15,50,23,220));' 'else rect(x-shadow/2,y+8,shadow,4,.10f,C2D_Color32(15,50,23,200));' $LA
# What the field shows: the old field under a message, the weather and terrain over it, lightning
plant look-no-hold       "$S" 'const FootballField *shown=held?&m->undo_field:&m->field;' 'const FootballField *shown=(held&&0)?&m->undo_field:&m->field;' $LS
plant look-held-wrong    "$S" 'const FootballField *shown=held?&m->undo_field:&m->field;' 'const FootballField *shown=held?&m->field:&m->undo_field;' $LS
plant look-weather-lost  "$S" 'L.renderer.weather=shown->weather;' 'L.renderer.weather=0;' $LS
plant look-terrain-lost  "$S" 'L.renderer.terrain=shown->terrain;' 'L.renderer.terrain=0;' $LS
plant flash-never        "$S" 'if(!L.zapped){L.zapped=true;L.flash_ms=FLASH_MS;}' 'if(!L.zapped){L.zapped=true;L.flash_ms=0;}' $LS
plant flash-repeats      "$S" 'if(!L.zapped){L.zapped=true;L.flash_ms=FLASH_MS;}' 'if(1){L.zapped=true;L.flash_ms=FLASH_MS;}' $LS
plant flash-stays        "$S" '    L.flash_ms=L.flash_ms>ms?L.flash_ms-ms:0;
' '' $LS
plant flash-next-play    "$S" '}else L.zapped=false;' '}' $LS
plant flash-short        "$S" 'FIELD_NOTE_MS=1600,FLASH_MS=500' 'FIELD_NOTE_MS=1600,FLASH_MS=100' $LS
plant flash-not-scaled   "$S" 'L.renderer.flash=(float)L.flash_ms/FLASH_MS;' 'L.renderer.flash=L.flash_ms?1.0f:0.0f;' $LS
plant tag-ignores-hold   "$A" 'field_tag(r->weather,r->terrain,tag,sizeof tag);' 'field_tag(0,0,tag,sizeof tag);' $LA
plant rain-no-tint       "$A" 'case FB_WEATHER_RAIN:tint(30,50,90,70);' 'case FB_WEATHER_RAIN:' $LA
plant terrain-no-tint    "$A" 'case FB_TERRAIN_PSYCHIC:ground_tint(&pitch,200,60,240,140);' 'case FB_TERRAIN_PSYCHIC:' $LA
# A terrain is on the ground (lorenzo 2026-12-20): under the lines at .04 and the bases at .10, over the turf, on the pitch only; weather stays over everything.
plant terrain-over-pokemon "$A" '#define TERRAIN_TINT_Z .035f' '#define TERRAIN_TINT_Z .44f' $LA
plant terrain-specks-over  "$A" '#define TERRAIN_SPECK_Z .0355f' '#define TERRAIN_SPECK_Z .46f' $LA
plant terrain-over-lines   "$A" '#define TERRAIN_TINT_Z .035f' '#define TERRAIN_TINT_Z .0452f' $LA
plant terrain-specks-lines "$A" '#define TERRAIN_SPECK_Z .0355f' '#define TERRAIN_SPECK_Z .0452f' $LA
plant terrain-whole-screen "$A" '    Pitch p={football_camera_x(cam,10),football_camera_y(cam,0),football_camera_x(cam,110),football_camera_y(cam,53.333f)};' '    Pitch p={0*football_camera_x(cam,0),44,400,240};' $LA
plant terrain-pitch-length "$A" 'football_camera_x(cam,110),football_camera_y(cam,53.333f)};' 'football_camera_x(cam,100),football_camera_y(cam,53.333f)};' $LA
plant terrain-pitch-width  "$A" 'football_camera_x(cam,110),football_camera_y(cam,53.333f)};' 'football_camera_x(cam,110),football_camera_y(cam,50)};' $LA
# The end zones keep their own colours, and the terrain is drawn before anything of a greater depth (lorenzo 2026-12-22)
plant terrain-in-near-end-zone "$A" 'Pitch p={football_camera_x(cam,10),' 'Pitch p={football_camera_x(cam,0),' $LA
plant terrain-in-far-end-zone  "$A" 'football_camera_x(cam,110),football_camera_y(cam,53.333f)};' 'football_camera_x(cam,120),football_camera_y(cam,53.333f)};' $LA
plant terrain-after-higher-depth "$A" '    terrain_on_ground(r,cam,ms); /* before anything of a greater depth, or it is hidden where that was drawn */
' '    rect(0,44,1,1,.2f,C2D_Color32(0,0,0,0));
    terrain_on_ground(r,cam,ms);
' $LA
plant terrain-after-the-players "$A" '    field_effects(r,m,cam,ms);
    char line[40];' '    terrain_on_ground(r,cam,ms);
    field_effects(r,m,cam,ms);
    char line[40];' $LA
plant terrain-gone-with-weather "$A" '    switch(r->terrain){
    case FB_TERRAIN_ELECTRIC:' '    if(r->weather)return;
    switch(r->terrain){
    case FB_TERRAIN_ELECTRIC:' $LA
plant terrain-tint-twice   "$A" 'case FB_TERRAIN_GRASSY:ground_tint(&pitch,70,210,80,70);' 'case FB_TERRAIN_GRASSY:ground_tint(&pitch,70,210,80,70);ground_tint(&pitch,70,210,80,70);' $LA
plant terrain-no-specks    "$A" 'case FB_TERRAIN_GRASSY:ground_tint(&pitch,70,210,80,70);ground_specks(&pitch,TERRAIN_PARTICLES,6,' 'case FB_TERRAIN_GRASSY:ground_tint(&pitch,70,210,80,70);ground_specks(&pitch,0,6,' $LA
plant terrain-specks-frozen "$A" 'ground_specks(&pitch,TERRAIN_PARTICLES,5,30,-20,2,2,C2D_Color32(255,250,150,240),t,3,true)' 'ground_specks(&pitch,TERRAIN_PARTICLES,5,30,-20,2,2,C2D_Color32(255,250,150,240),0,3,true)' $LA
plant terrain-too-many     "$A" 'ground_specks(&pitch,TERRAIN_PARTICLES,8,6,-30,' 'ground_specks(&pitch,TERRAIN_PARTICLES*3,8,6,-30,' $LA
plant misty-fog            "$A" 'ground_tint(&pitch,255,90,180,150)' 'ground_tint(&pitch,255,150,210,40)' $LA
plant misty-pale           "$A" 'ground_tint(&pitch,255,90,180,150)' 'ground_tint(&pitch,255,150,210,150)' $LA
plant psychic-fog          "$A" 'ground_tint(&pitch,200,60,240,140)' 'ground_tint(&pitch,170,90,230,40)' $LA
plant electric-faint       "$A" 'ground_tint(&pitch,255,230,40,110)' 'ground_tint(&pitch,255,230,60,40)' $LA
plant grassy-faint         "$A" 'ground_tint(&pitch,70,210,80,70)' 'ground_tint(&pitch,80,200,90,38)' $LA
plant weather-on-ground    "$A" 'static void tint(unsigned r,unsigned g,unsigned b,unsigned a){rect(0,44,400,196,.44f,' 'static void tint(unsigned r,unsigned g,unsigned b,unsigned a){rect(0,44,400,196,.035f,' $LA
plant weather-specks-ground "$A" '        rect(x,y,w,h,.46f,color);' '        rect(x,y,w,h,.0355f,color);' $LA
plant too-many-particles "$A" 'enum { WEATHER_PARTICLES=36,TERRAIN_PARTICLES=14 };' 'enum { WEATHER_PARTICLES=90,TERRAIN_PARTICLES=14 };' $LA
plant particles-frozen   "$A" 'const float t=(float)(ms%100000u)*.001f;
    switch(r->weather){' 'const float t=0*(float)(ms%100000u);
    switch(r->weather){' $LA
plant terrain-particles-frozen "$A" 'const float t=(float)(ms%100000u)*.001f;
    const Pitch pitch=pitch_on_screen(cam);' 'const float t=0*(float)(ms%100000u);
    const Pitch pitch=pitch_on_screen(cam);' $LA
plant no-particles-snow  "$A" 'drift(WEATHER_PARTICLES,3,10,48,2,2,' 'drift(0,3,10,48,2,2,' $LA
plant sun-no-glare       "$A" 'rect(352,44,48,26,.45f,C2D_Color32(255,250,200,40));' '' $LA
plant sun-particles      "$A" 'rect(280,44,120,70,.45f,C2D_Color32(255,240,170,26));' 'drift(4,9,0,0,2,2,C2D_Color32(255,255,255,255),t,0,false);rect(280,44,120,70,.45f,C2D_Color32(255,240,170,26));' $LA
plant no-flash           "$A" 'if(r->flash>0 && m->zap_actor<22){' 'if(0 && r->flash>0 && m->zap_actor<22){' $LA
plant flash-at-rest      "$A" 'if(r->flash>0 && m->zap_actor<22){' 'if(m->zap_actor<22){' $LA
plant flash-no-fade      "$A" '(unsigned)(190*(r->flash>1?1:r->flash))' '190' $LA
plant bolt-short         "$A" 'for(unsigned i=0;i<5;++i){
            const float nx=x+zig[i];' 'for(unsigned i=0;i<4;++i){
            const float nx=x+zig[i];' $LA
plant marker-never       "$A" 'const FootballLiveActor *a=&m->actors[i];if(!a->zap)continue;' 'const FootballLiveActor *a=&m->actors[i];if(1||!a->zap)continue;' $LA
plant marker-words       "$A" 'a->zap==2?"OVERCHARGED":"PARALYZED"' 'a->zap==2?"PARALYZED":"OVERCHARGED"' $LA
echo "$((total - fails)) of $total plants were caught"
[ "$fails" = 0 ]
