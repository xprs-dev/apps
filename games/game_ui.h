/* game_ui.h -- the Games page and the play screen of a phone: every game by
 * tapping, nothing to type. The rules stay in the stories. */
#ifndef GAMES_GAME_UI_H
#define GAMES_GAME_UI_H
void gui_open(void);                               /* the page is there */
int  gui_command(const char *command, const char *id, long long n); /* 1 when ours */
void gui_tick(void);
/* The same pages for somebody who plays through the station with a screen that
 * has buttons (`scenes`, sdk/wapp_cli.h). main.c gathers what an answer says,
 * between gui_gather and one of the pages; the id of a button is the line a
 * terminal would take there. */
enum { PAGE_GAME, PAGE_STATS, PAGE_TALK, PAGE_LETTER, PAGE_SURE };
void gui_gather(void);
void gui_part(const char *kind, const char *text);
void gui_games(void);                              /* the page of games */
void gui_page(int what, int story, int anew);      /* anew 0: the page there is, with more on it */
/* What main.c does for it: the story by its number, loaded and kept. */
int  game_count(void);
const char *game_text(int i);
const char *game_id(int i);
int  game_saved(int i);
int  game_load(int i);
void game_enter(int anew);
void game_pick(int n);
#endif
