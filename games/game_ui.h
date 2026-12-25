/* game_ui.h -- the Games page and the play screen of a phone: every game by
 * tapping, nothing to type. The rules stay in the stories. */
#ifndef GAMES_GAME_UI_H
#define GAMES_GAME_UI_H
void gui_open(void);                               /* the page is there */
int  gui_command(const char *command, const char *id, long long n); /* 1 when ours */
void gui_tick(void);
/* What main.c does for it: the story by its number, loaded and kept. */
int  game_count(void);
const char *game_text(int i);
int  game_saved(int i);
int  game_load(int i);
void game_enter(int anew);
void game_pick(int n);
#endif
