#ifndef CHAT_THREAD_H
#define CHAT_THREAD_H
/*
 * Derived message ids. Pure, with no HAL dependency, kept out of main.c so
 * tests/test_thread.c can cover them directly.
 *
 * A message with no section 5 identifier from the core (rare: a foreign LXMF
 * one) gets a derived one: 4 hex characters from "<from>|<text>".
 */

/* First 4 hex chars of sha1("<from>|<text>") — a message's thread id.
 * [from] must be something both sides agree on: the sender's callsign --
 * on a group and on a 1:1 alike (a conversation is keyed by callsign). */
void msg_id(const char *from, const char *text, char out[5]);

#endif /* CHAT_THREAD_H */
