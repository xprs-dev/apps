/*
 * cli.h -- Chat in a terminal: its commands (sdk/wapp_cli.h). What each does is
 * what the screen's button does; only finding the message is different, by when
 * it was said.
 */
#ifndef CHAT_CLI_H
#define CHAT_CLI_H

/* A message from the host: 1 when it was a command or a Tab. */
int chat_cli(const char *msg);

/* Shared with main.c: the acts behind the buttons. */
/* 0 not sent (or asked about first), 1 sent, 2 waits for their key. */
int send_message(const char *id, const char *text, const char *parent);
void like_message(const char *id, const char *mid, int unlike);
void edit_message(const char *id, const char *orig, const char *text_in);
void unsend_message(const char *id, const char *orig);
void open_target(const char *target);
void find_named(const char *q);
void members_open(const char *gid);
int is_self_call(const char *c);

#endif
