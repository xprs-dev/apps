/*
 * The packets this wapp builds, against XPRS.md's own examples.
 *
 * 11.9 and 11.10 write out the claim, a setting and a new key. This wapp
 * hands them to the core in their JSON form (XPRS.md 4.10), which encodes,
 * signs and names them (section 5): the builders must name every key of the
 * documented packets, in the documented order, and never write a wire.
 *
 * Run via the App Creator "Run tests" action, or: make tests
 */
#include "wapp_test.h"
#include "../wire.c"

#define OWNER_NPUB "npub1qz3n7fu9j9uenmyva7ha6x9eqwymytv2847ccv4vxdmn45y50q7h7k5f"

WAPP_TEST(the_claim_is_11_9s_example) {
  char w[DV_PKT_MAX];
  int n = dv_claim(w, sizeof w, "X1QZ3N", "X3RLY7", "2026-08-08_14:26:50", OWNER_NPUB);
  WAPP_EXPECT_STR_EQ(w, "{\"t\":\"command\",\"f\":\"X1QZ3N\",\"d\":\"X3RLY7\","
                        "\"ts\":\"2026-08-08_14:26:50\",\"cmd\":\"set\",\"owner\":\"X1QZ3N\","
                        "\"k\":\"" OWNER_NPUB "\"}");
  WAPP_EXPECT_INT_EQ(n, (int)dv_len(w));
}

WAPP_TEST(a_setting_and_a_new_key_are_11_10s) {
  char w[DV_PKT_MAX];
  const char *kv[] = { "nick", "roof-north", "zone", "+01:00", "ap", "off", 0 };
  int n = dv_set(w, sizeof w, "X1QZ3N", "X3RLY7", "2026-08-08_14:32:00", kv);
  WAPP_EXPECT_STR_EQ(w, "{\"t\":\"command\",\"f\":\"X1QZ3N\",\"d\":\"X3RLY7\","
                        "\"ts\":\"2026-08-08_14:32:00\",\"cmd\":\"set\",\"nick\":\"roof-north\","
                        "\"zone\":\"+01:00\",\"ap\":\"off\"}");
  WAPP_EXPECT_TRUE(n > 0);
  const char *nk[] = { "key", "new", 0 };
  n = dv_set(w, sizeof w, "X1QZ3N", "X3RLY7", "2026-08-08_14:33:00", nk);
  WAPP_EXPECT_STR_EQ(w, "{\"t\":\"command\",\"f\":\"X1QZ3N\",\"d\":\"X3RLY7\","
                        "\"ts\":\"2026-08-08_14:33:00\",\"cmd\":\"set\",\"key\":\"new\"}");
  WAPP_EXPECT_TRUE(n > 0);
}

WAPP_TEST(an_ask_and_a_command_word) {
  char w[DV_PKT_MAX];
  dv_ask(w, sizeof w, "X1QZ3N", "X3RLY7", "2026-08-08_14:35:00", "policy");
  WAPP_EXPECT_STR_EQ(w, "{\"t\":\"request\",\"f\":\"X1QZ3N\",\"d\":\"X3RLY7\","
                        "\"ts\":\"2026-08-08_14:35:00\",\"q\":\"policy\"}");
  const char *kv[] = { "zd", "clear=others", 0 };
  dv_cmd(w, sizeof w, "X1QZ3N", "X3RLY7", "2026-08-08_14:36:00", "zstore", kv);
  WAPP_EXPECT_STR_EQ(w, "{\"t\":\"command\",\"f\":\"X1QZ3N\",\"d\":\"X3RLY7\","
                        "\"ts\":\"2026-08-08_14:36:00\",\"cmd\":\"zstore\",\"zd\":\"clear=others\"}");
  /* An empty value is an absent key. */
  const char *none[] = { "zd", "", 0 };
  dv_cmd(w, sizeof w, "X1QZ3N", "X3RLY7", "2026-08-08_14:36:00", "zcaps", none);
  WAPP_EXPECT_STR_EQ(w, "{\"t\":\"command\",\"f\":\"X1QZ3N\",\"d\":\"X3RLY7\","
                        "\"ts\":\"2026-08-08_14:36:00\",\"cmd\":\"zcaps\"}");
}

WAPP_TEST(a_command_said_again_keeps_all_but_its_stamp) {
  char w[DV_PKT_MAX], again[DV_PKT_MAX];
  dv_sealed(w, sizeof w, "X1QZ3N", "X3RLY7", "2026-08-08_14:34:00", "Qk7wQk7w");
  WAPP_EXPECT_TRUE(dv_pkt_restamp(w, "2026-08-08_14:34:09", again, sizeof again) > 0);
  WAPP_EXPECT_STR_EQ(again, "{\"t\":\"command\",\"f\":\"X1QZ3N\",\"d\":\"X3RLY7\","
                            "\"ts\":\"2026-08-08_14:34:09\",\"x\":\"Qk7wQk7w\"}");
}

WAPP_TEST(the_sealed_body_is_lines) {
  char b[128];
  const char *kv[] = { "ssid", "Casa do Mar", "pass", "sardinha na brasa 2026", 0 };
  int n = dv_body(b, sizeof b, kv);
  WAPP_EXPECT_STR_EQ(b, "cmd:set\nssid:Casa do Mar\npass:sardinha na brasa 2026");
  WAPP_EXPECT_INT_EQ(n, 52);                  /* 11.10: 52 bytes, 107 sealed */
  const char *bad[] = { "ssid", "two\nlines", 0 };
  WAPP_EXPECT_INT_EQ(dv_body(b, sizeof b, bad), -1);
}

WAPP_TEST(a_callsign_derives_from_its_key) {
  char c[12];
  dv_call_of(OWNER_NPUB, "X3", c, sizeof c);
  WAPP_EXPECT_STR_EQ(c, "X3QZ3N");
  WAPP_EXPECT_TRUE(dv_call_matches("X1QZ3N", OWNER_NPUB));
  WAPP_EXPECT_TRUE(dv_call_matches("X3QZ3N", OWNER_NPUB));
  WAPP_EXPECT_FALSE(dv_call_matches("X3QZ3X", OWNER_NPUB));
  WAPP_EXPECT_FALSE(dv_call_matches("X3QZ3NA", OWNER_NPUB));
}

WAPP_TEST(a_packet_is_read_off_the_row_the_core_hands_over) {
  char v[64];
  const char *row = "{\"id\":\"b4a13e\",\"from\":\"X3RLY7\",\"sig\":\"verified\","
                    "\"packet\":{\"t\":\"result\",\"f\":\"X3RLY7\",\"d\":\"X1QZ3N\",\"r\":\"b4a13e\","
                    "\"code\":\"500\",\"wifi\":\"failed\",\"m\":\"wrong password\",\"sig\":\"KKKK\"}}";
  WAPP_EXPECT_TRUE(pkt_get(row, "code", v, sizeof v));
  WAPP_EXPECT_STR_EQ(v, "500");
  WAPP_EXPECT_TRUE(pkt_get(row, "m", v, sizeof v));
  WAPP_EXPECT_STR_EQ(v, "wrong password");
  WAPP_EXPECT_FALSE(pkt_get(row, "ip", v, sizeof v));
  /* As this wapp's own list: m:, sig: and via: are not fields to fold. */
  char list[160];
  WAPP_EXPECT_TRUE(dv_pkt_list(row, list, sizeof list));
  WAPP_EXPECT_STR_EQ(list, "t:result f:X3RLY7 d:X1QZ3N r:b4a13e code:500 wifi:failed");
  /* A row that carries no packet is not one: its own keys are not fields. */
  WAPP_EXPECT_FALSE(dv_pkt_list("{\"id\":\"x\",\"from\":\"X3RLY7\"}", list, sizeof list));
  WAPP_EXPECT_STR_EQ(list, "");
}

WAPP_TEST(the_stamp_is_the_documented_shape) {
  char s[24];
  dv_stamp(s, sizeof s, 1786199200ULL);
  WAPP_EXPECT_STR_EQ(s, "2026-08-08_14:26:40");
}

/* ── Reading what the core hands over (the equipment half) ───────────── */

WAPP_TEST(a_field_is_matched_whole_never_by_its_tail) {
  const char *l = "intemp:21.5C temp:14.2C lifeload:12400Wh load:65W";
  char v[24];
  WAPP_EXPECT_TRUE(dv_kv(l, "temp", v, sizeof v));
  WAPP_EXPECT_STR_EQ(v, "14.2C");
  WAPP_EXPECT_TRUE(dv_kv(l, "load", v, sizeof v));
  WAPP_EXPECT_STR_EQ(v, "65W");
  WAPP_EXPECT_FALSE(dv_kv(l, "hum", v, sizeof v));
}

WAPP_TEST(a_kept_list_reads_back) {
  char list[64] = "";
  char v[16];
  dv_put(list, "state", "off", sizeof list);
  dv_put(list, "volt", "23.8V", sizeof list);
  WAPP_EXPECT_STR_EQ(list, "state:off volt:23.8V");
  WAPP_EXPECT_TRUE(dv_kv(list, "volt", v, sizeof v));
  WAPP_EXPECT_STR_EQ(v, "23.8V");
}

WAPP_TEST(a_top_level_array_of_strings) {
  char c[16];
  const char *p = dv_json_top("[\"X4PL3M\",\"X4DOOR\"]");
  p = dv_json_next_str(p, c, sizeof c);
  WAPP_EXPECT_STR_EQ(c, "X4PL3M");
  p = dv_json_next_str(p, c, sizeof c);
  WAPP_EXPECT_STR_EQ(c, "X4DOOR");
  WAPP_EXPECT_TRUE(dv_json_next_str(p, c, sizeof c) == 0);
}

WAPP_TEST(a_top_level_array_of_objects) {
  char o[64], v[16];
  const char *p = dv_json_top("[{\"from\":\"X4A\",\"m\":\"a}b\"},{\"from\":\"X4B\"}]");
  p = dv_json_next(p, o, sizeof o);
  WAPP_EXPECT_TRUE(dv_json(o, "from", v, sizeof v));
  WAPP_EXPECT_STR_EQ(v, "X4A");
  p = dv_json_next(p, o, sizeof o);
  WAPP_EXPECT_TRUE(dv_json(o, "from", v, sizeof v));
  WAPP_EXPECT_STR_EQ(v, "X4B");
  WAPP_EXPECT_TRUE(dv_json_next(p, o, sizeof o) == 0);
}
