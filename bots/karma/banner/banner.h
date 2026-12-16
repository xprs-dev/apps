/* Karma's banners (banner.c): a mood, a label and a message, as a JPEG. */
#ifndef KARMA_BANNER_H
#define KARMA_BANNER_H
#include <stdint.h>

enum { BANNER_NEUTRAL = 0, BANNER_HAPPY = 1, BANNER_SAD = 2 };

/* The banner of [mood] with [label] and [msg] (UTF-8) written in it, as
 * JPEG bytes in *out (malloc'd, the caller frees). 0, or -1. */
/* Decode the blank card of [mood] now, so a later banner_jpeg only draws
 * and encodes (each call into a script has a budget). 0, or -1. */
int banner_prepare(int mood);

/* Whether the blank card of [mood] is decoded already. */
int banner_ready(int mood);

int banner_jpeg(int mood, const char *label, const char *msg, uint8_t **out, int *out_len);

#endif
