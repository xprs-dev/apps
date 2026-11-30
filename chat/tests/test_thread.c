/*
 * Derived message ids -- unit tests.
 *
 * Run via the App Creator "Run tests" action, or: make tests
 */
#include "wapp_test.h"
#include "../thread.c"

/* ── Message ids: derived, never assigned ────────────────────────── */

WAPP_TEST(mid_is_four_lowercase_hex) {
  char id[5];
  msg_id("X16JK8", "hello", id);
  WAPP_EXPECT_INT_EQ((int)strlen(id), 4);
  for (int i = 0; i < 4; i++) {
    char c = id[i];
    WAPP_EXPECT_TRUE((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
  }
}

WAPP_TEST(mid_is_stable_for_the_same_input) {
  char a[5], b[5];
  msg_id("X16JK8", "hello", a);
  msg_id("X16JK8", "hello", b);
  WAPP_EXPECT_STR_EQ(a, b);
}

/* The whole point: sender and receiver derive the SAME id, so a reply or a
 * heart can name its target with nothing extra on the wire. */
WAPP_TEST(mid_agrees_across_both_ends) {
  const char *dest = "85cdc0319f2a4d1e7b0c5a6d8e9f0123";
  char sender_side[5], receiver_side[5];
  msg_id(dest, "TABLET-WORKS-1", sender_side);     /* our echo, from our dest */
  msg_id(dest, "TABLET-WORKS-1", receiver_side);   /* their drain, from `from` */
  WAPP_EXPECT_STR_EQ(sender_side, receiver_side);
}

WAPP_TEST(mid_separates_sender_from_text) {
  char a[5], b[5];
  msg_id("AB", "CD", a);
  msg_id("A", "BCD", b);   /* would collide without the "|" separator */
  WAPP_EXPECT_TRUE(!wapp__streq(a, b));
}

WAPP_TEST(mid_differs_by_text) {
  char a[5], b[5];
  msg_id("X16JK8", "hello", a);
  msg_id("X16JK8", "hellO", b);
  WAPP_EXPECT_TRUE(!wapp__streq(a, b));
}

/* ── Reply markers ───────────────────────────────────────────────── */
