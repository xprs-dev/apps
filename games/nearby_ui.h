/* nearby_ui.h -- the race with the people around, on the page of a phone:
 * what the rules (nearby.h) need from the HAL, and what a person sees. */
#ifndef GAMES_NEARBY_UI_H
#define GAMES_NEARBY_UI_H
void nbui_open(void);                    /* the page is there: listen */
int  nbui_command(const char *command);  /* a button; 1 when it was one of ours */
void nbui_events(void);                  /* read what was heard */
void nbui_tick(void);
#endif
