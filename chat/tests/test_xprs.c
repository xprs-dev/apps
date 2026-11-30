/*
 * Addresses and time as chat reads them -- unit tests. Chat builds and reads
 * no packet (the core does, hal_xprs_post); these are what it still decides
 * by itself: when something was said, and whether an address is somebody or
 * an open group.
 *
 * Run via the App Creator "Run tests" action, or: make tests
 */
#include "wapp_test.h"
#include "../xprs.c"

/* 2026-08-08 14:26:40 UTC — the timestamp docs/XPRS.md uses throughout. */
#define T0 1786199200ULL

/* ── Time, section 4.8 ───────────────────────────────────────────── */

WAPP_TEST(stamp_is_the_documented_shape) {
  char s[24];
  xprs_stamp(s, sizeof(s), T0);
  WAPP_EXPECT_STR_EQ(s, "2026-08-08_14:26:40");
}

WAPP_TEST(stamp_round_trips) {
  char s[24];
  xprs_stamp(s, sizeof(s), T0);
  WAPP_EXPECT_TRUE(xprs_parse_stamp(s) == T0);
}

WAPP_TEST(stamp_round_trips_across_a_leap_day) {
  /* 2024-02-29 00:00:00 UTC. A civil-date bug shows up here first. */
  char s[24];
  xprs_stamp(s, sizeof(s), 1709164800ULL);
  WAPP_EXPECT_STR_EQ(s, "2024-02-29_00:00:00");
  WAPP_EXPECT_TRUE(xprs_parse_stamp(s) == 1709164800ULL);
}

WAPP_TEST(a_malformed_stamp_is_zero_not_a_guess) {
  WAPP_EXPECT_TRUE(xprs_parse_stamp("2026-08-08") == 0);
  WAPP_EXPECT_TRUE(xprs_parse_stamp("not a time at all") == 0);
  WAPP_EXPECT_TRUE(xprs_parse_stamp("2026-13-08_14:26:40") == 0);
}

/* ── Addresses, section 6.3 ──────────────────────────────────────── */

WAPP_TEST(stations_are_told_from_groups) {
  WAPP_EXPECT_TRUE(xprs_is_station("X1RD89"));
  WAPP_EXPECT_TRUE(xprs_is_station("X3RLY7"));
  WAPP_EXPECT_TRUE(xprs_is_station("X5A3F2"));
  WAPP_EXPECT_TRUE(xprs_is_station("CT1ABC-9"));
  WAPP_EXPECT_TRUE(xprs_is_station("CT1ABC"));
  WAPP_EXPECT_TRUE(!xprs_is_station("LISBOA"));
  WAPP_EXPECT_TRUE(!xprs_is_station("FEED"));
  WAPP_EXPECT_TRUE(!xprs_is_station("NOSTR"));
  WAPP_EXPECT_TRUE(!xprs_is_station(""));
}

/* Section 3.2: a node of another network is somebody to talk to, never a
 * group, even with no digit where a licence has one. The rule is the core's
 * (hal_xprs_kind, tested in the app's xprs_presence_test); this checks the
 * wapp files conversations by it. */
WAPP_TEST(a_node_of_another_network_is_not_a_group) {
  WAPP_EXPECT_TRUE(xprs_is_station("MTA1B2C3D4"));
  WAPP_EXPECT_TRUE(xprs_is_station("MT0C39F654"));
  WAPP_EXPECT_TRUE(xprs_is_station("MCDEADBEEF"));
  WAPP_EXPECT_TRUE(!xprs_is_station("MTABCDEFGH"));
}
