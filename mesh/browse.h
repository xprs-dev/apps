/* mesh/browse.c: the stations as a list and what each offers. */
#ifndef MESH_BROWSE_H
#define MESH_BROWSE_H
void browse_init(void);
/* A core topic was published. */
void browse_changed(const char *topic);
/* 1 when it redrew something: the rest waits for the next tick. */
int browse_tick(void);
/* 1 when the command was this file's. */
int browse_command(const char *cmd, const char *full);
/* The host's setViewport: where the map was left, kept for the next visit. */
void browse_viewport(const char *msg);
/* A bearer as people call it, and those of a row's "bearers":[..]. */
const char *bearer_name(const char *b);
void cat_bearers(char *d, const char *row, unsigned cap);
/* mesh/cli.c: the terminal. 1 when [msg] was typed there. */
int mesh_cli(const char *msg);
#endif
