/* nearby_ui.h -- the race with the people around, on the page of a phone:
 * what the rules (nearby.h) need from the HAL, and what a person sees. */
#ifndef GAMES_NEARBY_UI_H
#define GAMES_NEARBY_UI_H
void nbui_open(void);             /* the page is there: listen */
void nbui_draw(void);             /* the play screen */
int  nbui_tap(const char *id);
void nbui_leave(void);            /* the play screen was closed */
void nbui_events(void);           /* read what was heard */
void nbui_tick(void);
#endif
