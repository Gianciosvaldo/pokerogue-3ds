/* The time-of-day widget (upstream's src/ui/containers/time-of-day-widget.ts): a small 16 x 16 icon on the header of the arena flyout (the Field view's panel) that
 * shows the time of day, three layers (bg, mg, fg) of images/ui/<dawn|day|dusk|night>_icon_<layer>. When the time changes at the start of a wave the icon of the
 * new time turns in (its middle layer from -90 degrees to 0, Bounce.easeOut over 2000 ms) while the icon of the time before fades away (800 ms, linear, its
 * middle layer turning on to 90 degrees); the time before is the one before in the list dawn, day, dusk, night, as upstream takes it (previousTime = current - 1,
 * and night before dawn), which is the real one except after a jump of biome (the Abyss is always night).
 *
 * The widget keeps what upstream's keeps over the whole session: the time of the last wave (none until the first), so a new run or a loaded one that starts at
 * the same time does not play it again. The animation runs in real time (upstream's fixedInt durations ignore the game speed), starts when the widget is first
 * drawn after the change (upstream makes its tweens paused while the flyout is not shown and resumes them when it is) and then goes on, drawn or not.
 *
 * Not ported: the settings showTimeOfDayWidget (on) and timeOfDayAnimation (Bounce; the Back variant, 1500 ms and 500 ms, is not here); the 125 ms of the flyout's own
 * slide before upstream's tweens resume. */
#ifndef GM_TOD_WIDGET_H
#define GM_TOD_WIDGET_H

/* the times, as run-core's TIME_OF_DAY_* (upstream's TimeOfDay) */
enum { TOD_DAWN, TOD_DAY, TOD_DUSK, TOD_NIGHT, TOD_COUNT };

/* the time of the wave that begins (EncounterPhase); a time that is not the one the widget has restarts the animation, any other call does nothing */
void tod_set(int time);
/* draws the widget with its middle at (cx, cy) on the screen being drawn; nothing before the first tod_set */
void tod_draw(float cx, float cy);

#endif
