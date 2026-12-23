/*
 * cli.h -- Status in a terminal: its commands (sdk/wapp_cli.h), after Chat's. Each
 * does what the page's button does; only finding the post is different, by when
 * it was written.
 */
#ifndef SOCIAL_CLI_H
#define SOCIAL_CLI_H

/* A message from the host: 1 when it was a command or a Tab. */
int social_cli(const char *msg);

/* One post of the page. */
typedef struct {
    const char *mid, *who, *parent, *body;
    unsigned long long ts;
    int mine;
} status_row;

/* Shared with main.c: the acts behind the buttons. Words are JSON-escaped. */
int status_post(const char *esc);
int status_like(const char *mid, int unlike);
int status_reply(const char *mid, const char *esc);
int status_edit(const char *mid, const char *esc);
int status_unsend(const char *mid);
void status_find(const char *words);
int status_posts(status_row *out, int max);

#endif
