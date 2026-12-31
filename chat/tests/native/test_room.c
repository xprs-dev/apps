/*
 * The chat wapp, end to end on the real database (zx): what enters through the one
 * door, what the host is told, and what survives an engine restart.
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include "room.h"
#include "db.h"
#include "../../../sdk/wapp_utf8.h"

/* What the core was asked to air, read as the JSON form it now takes: never
 * wire text (2026-12-08). */
static int wjson(const char *w) { return w && w[0] == '{'; }
static int whas(const char *w, const char *k) { char o[1200]; return wjson(w) && pkt_get(w, k, o, sizeof o); }
static int wis(const char *w, const char *k, const char *v) {
  char o[1200]; return wjson(w) && pkt_get(w, k, o, sizeof o) && !strcmp(o, v);
}

/* hal_mock.c */
void cap_clear(void); int cap_count(const char*); int cap_contains(const char*);
const char* cap_find(const char*); const char* cap_nth(int); int cap_n(void);
void inbox_set(const char*); void event_push(const char*, const char*);
/* XPRS.md 7.8: what the mock HAL was asked, and what it should answer. */
const char* mock_edit_ask(void); const char* mock_withdraw_ask(void); const char* mock_moderate_ask(void);
void mock_edit_clear(void); void mock_set_roles(const char*); void mock_set_moderation(const char*);
void mock_og_reset(int self_role); void mock_og_self(int role); void mock_og_mod(const char* call,const char* by); void mock_og_removed(const char* id); int mock_og_is_mod(const char* call); int mock_og_noted(const char* call); int mock_og_notes(void);
void mock_public_reset(int listed); void mock_public_removed(const char* id); const char* mock_moderate_ask(void);
int log_count(const char*); void log_clear(void);
void mock_set_time(uint64_t); void mock_kv_set(const char*, const char*); int mock_kv_exists(const char*);
const char* mock_last_wire(void); void mock_set_post_rc(int32_t); void mock_set_history(const char*); void mock_query_cap(uint32_t);
const char* mock_bcast_scope(void); void mock_bcast_scope_clear(void);
const char* mock_reads(void); int mock_reads_count(void); void mock_reads_clear(void);
void mock_set_groups(const char*);
void mock_set_roster(const char*);
const char* mock_created_nick(void); void mock_set_create_fail(int); const char* mock_created_as(void); const char* mock_names_query(void);
const char* mock_invited(void); void mock_set_invite_rc(int32_t);
const char* mock_removed(void); const char* mock_left(void); const char* mock_follow(void); const char* mock_private(void);
const char* mock_accepted(void); void mock_set_accept_rc(int32_t);
void mock_set_send_rc(int32_t);
void mock_clear_wire(void);
void mock_ui_attached(int);
void hal_db_zx_fail(int);
const char* room_open_id(void);
/* main.c */
void module_init(void); void module_handle_event(void); void module_destroy(void);

static int g_fail = 0, g_pass = 0;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_fail++; } else g_pass++; } while (0)
/* This station is a member of closed group [call]: what the core's
 * hal_xprs_groups says once the person has joined. */
static void member_of(const char *call) {
  char g[160];
  snprintf(g, sizeof(g), "[{\"call\":\"%s\",\"nick\":\"room\",\"role\":\"member\"}]", call);
  mock_set_groups(g);
  event_push("core.groups", "{}");
  module_handle_event();
}

/* After every test, whatever it was about: no bubble it produced shows wire
 * syntax (leak_scan, below). */
static int leak_scan(const char *where);
#define TEST(name) static void name(void); static void run_##name(void) { printf("%s\n", #name); cap_clear(); log_clear(); name(); if (leak_scan(#name)) { printf("  FAIL %s: a bubble shows wire syntax\n", #name); g_fail++; } } static void name(void)

static void fresh(void) {
  module_destroy();
  mock_clear_wire();
  system("rm -rf /tmp/chat_native_test");
  cap_clear(); log_clear();
  module_init(); module_handle_event();
  cap_clear(); log_clear();
}

/* A Local-room packet as WappDelivery.deliverPacket shapes it. */
static void local_packet(const char *from, const char *id, const char *text, const char *scope) {
  char row[1200];
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"%s\",\"to\":\"\",\"fields\":[[\"t\",\"message\"],[\"f\",\"%s\"],[\"ts\",\"2026-09-04_10:00:00\"]%s,[\"m\",\"%s\"]],\"forUs\":false,\"sealed\":false,\"scope\":\"%s\",\"bearer\":\"ble\",\"sig\":\"verified\"}",
    id, from, from, scope[0] ? "" : "", text, scope[0] ? scope : "global");
  event_push("xprs.message", row);
  module_handle_event();
}

/* The same, answering [r] in its `r:` field. */
static void local_reply(const char *from, const char *id, const char *text, const char *scope, const char *r) {
  char row[1200];
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"%s\",\"to\":\"\",\"fields\":[[\"t\",\"message\"],[\"f\",\"%s\"],[\"ts\",\"2026-09-04_10:00:00\"],[\"r\",\"%s\"],[\"m\",\"%s\"]],\"forUs\":false,\"sealed\":false,\"scope\":\"%s\",\"bearer\":\"ble\",\"sig\":\"verified\"}",
    id, from, from, r, text, scope);
  event_push("xprs.message", row);
  module_handle_event();
}

/* XPRS.md 9.11: the three rooms by range, and nothing else, by default. */
TEST(the_rooms_by_range_exist_by_default_and_nothing_else) {
  fresh();
  room_hydrate();
  const char *rail = cap_find("ui.rooms.set");
  CHECK(rail && strstr(rail, "\"id\":\"#LOCAL\""));
  CHECK(rail && strstr(rail, "\"id\":\"#REGIONAL\""));
  CHECK(rail && strstr(rail, "\"id\":\"#GLOBAL\""));
  CHECK(rail && !strstr(rail, "X5"));
  CHECK(room_known("#LOCAL") && room_known("#REGIONAL") && room_known("#GLOBAL"));
  CHECK(!room_known("#NEWS"));
}

/* A Local packet said at [ts] ("2026-09-04_10:00:00"). */
static void said_at(const char *from, const char *id, const char *text, const char *ts) {
  char row[1200];
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"%s\",\"to\":\"\",\"fields\":[[\"t\",\"message\"],[\"f\",\"%s\"],[\"ts\",\"%s\"],[\"scope\",\"local\"],[\"m\",\"%s\"]],\"forUs\":false,\"sealed\":false,\"scope\":\"local\",\"bearer\":\"rns\",\"sig\":\"verified\"}",
    id, from, from, ts, text);
  event_push("xprs.message", row);
  module_handle_event();
}

/* Words handed over days after they were said (there is no server: a station
 * kept them, a path opened late) are drawn where they were said, far up the
 * room. They are news all the same: counted, rung, the room lifted. But the
 * line under the room's name stays with the message at its foot, and the room
 * keeps a mark on them that the view offers to jump to until they have been
 * on screen. The Global chat once named "X1LQ5E: Hi out there" on the list
 * while the open room showed nothing new at its foot. */
TEST(late_words_are_news_and_the_room_marks_them) {
  fresh();
  said_at("X1PEER", "late01", "the newest", "2026-09-04_10:00:00");
  cap_clear();
  said_at("X1OLD", "late03", "hi out there", "2026-08-30_10:00:00");
  CHECK(cap_count("ui.convo.msg") == 1);                 /* stored and drawn */
  CHECK(cap_count("\"type\":\"notify\"") == 1);          /* rung */
  CHECK(cap_contains("\"view\":\"msg:late03\""));        /* the tap lands on it */
  CHECK(cap_contains("\"bump\":true"));                  /* the room is lifted */
  CHECK(cap_contains("\"count\":2"));                    /* and counted */
  CHECK(!cap_contains("\"subtitle\":\"X1OLD: hi out there\""));
  /* A message on time rings without a place to land: the foot is the place. */
  cap_clear();
  said_at("X1PEER", "late02", "on time", "2026-09-04_10:01:00");
  CHECK(cap_count("\"type\":\"notify\"") == 1);
  CHECK(!cap_contains("\"view\":\"msg:"));
  /* Opening the room: the line names the newest, the mark comes with it, and
   * the late words are drawn above the newest. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(cap_contains("\"subtitle\":\"X1PEER: on time\""));
  { const char *mk = cap_find("ui.convo.marks");
    CHECK(mk && strstr(mk, "\"mid\":\"late03\"") && strstr(mk, "\"kind\":\"late\""));
    CHECK(mk && !strstr(mk, "late01") && !strstr(mk, "late02")); }
  { int io = -1, in = -1;
    for (int i = 0; i < cap_n(); i++) {
      if (io < 0 && strstr(cap_nth(i), "\"text\":\"hi out there\"")) io = i;
      if (in < 0 && strstr(cap_nth(i), "\"text\":\"the newest\"")) in = i;
    }
    CHECK(io >= 0 && in >= 0 && io < in); }
  /* Late words arriving while the room is open are marked at once. */
  cap_clear();
  said_at("X1OLD", "late04", "also old", "2026-08-31_10:00:00");
  { const char *mk = cap_find("ui.convo.marks");
    CHECK(mk && strstr(mk, "late03") && strstr(mk, "late04")); }
  /* Seen on screen: the marks go, and stay gone after a reopen. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_seen\",\"rooms_convo\":\"#LOCAL\",\"rooms_seen\":\"late03,late04\"}");
  module_handle_event();
  { const char *mk = cap_find("ui.convo.marks");
    CHECK(mk && strstr(mk, "\"marks\":[]")); }
  inbox_set("{\"command\":\"nav_back\"}");
  module_handle_event();
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  { const char *mk = cap_find("ui.convo.marks");
    CHECK(mk && strstr(mk, "\"marks\":[]")); }
  inbox_set("{\"command\":\"nav_back\"}");
  module_handle_event();
}

/* The marks are offered for one visit: leaving the room ends them whether
 * or not their bubbles came on screen, and another room opened is a leave
 * too. The owner saw five old "late" words offered on every visit to Global
 * because their bubbles never reached the screen (2026-12-21). */
TEST(late_marks_last_one_visit) {
  fresh();
  said_at("X1PEER", "lv01", "the newest", "2026-09-04_10:00:00");
  said_at("X1OLD", "lv02", "said long ago", "2026-08-30_10:00:00");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  { const char *mk = cap_find("ui.convo.marks");
    CHECK(mk && strstr(mk, "\"mid\":\"lv02\"")); }
  /* Back to the list without the bubble on screen: the marks end. */
  cap_clear();
  inbox_set("{\"command\":\"nav_back\"}");
  module_handle_event();
  { const char *mk = cap_find("ui.convo.marks");
    CHECK(mk && strstr(mk, "\"marks\":[]")); }
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  { const char *mk = cap_find("ui.convo.marks");
    CHECK(mk && strstr(mk, "\"marks\":[]")); }
  /* New late words while in it, then straight to another room. */
  said_at("X1OLD", "lv03", "also long ago", "2026-08-31_10:00:00");
  CHECK(cap_contains("lv03"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#GLOBAL\"}");
  module_handle_event();
  { const char *mk = cap_find("\"type\":\"ui.convo.marks\",\"id\":\"#LOCAL\"");
    CHECK(mk && strstr(mk, "\"marks\":[]")); }
  inbox_set("{\"command\":\"nav_back\"}");
  module_handle_event();
}

/* Leaving the chat's page (host.leave) reads what was opened and nothing
 * else: the open room's marks end, and a room never opened keeps its unread
 * and its place in the launcher's count, so what a notice named is still
 * there to find. Until 2026-12-23 every room went to zero here. */
TEST(leaving_the_page_reads_only_what_was_opened) {
  fresh();
  said_at("X1PEER", "pl01", "the newest", "2026-09-04_10:00:00");
  said_at("X1PEER", "pl02", "and more", "2026-09-04_10:01:00");
  CHECK(cap_contains("\"intent\":\"chat\""));
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#REGIONAL\"}");
  module_handle_event();
  said_at("X1OLD", "pl03", "late in local", "2026-08-30_10:00:00");
  cap_clear();
  inbox_set("{\"type\":\"host.leave\"}");
  module_handle_event();
  /* Local was never opened: its three still count. */
  CHECK(cap_contains("\"type\":\"unread\",\"intent\":\"chat\",\"count\":3"));
  CHECK(room_open_id()[0] == 0);
  /* Opening it is what reads it. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(cap_contains("\"type\":\"unread\",\"intent\":\"chat\",\"count\":0"));
  inbox_set("{\"type\":\"host.leave\"}");
  module_handle_event();
  /* Something new after the leave counts again. */
  cap_clear();
  said_at("X1PEER", "pl04", "after you left", "2026-09-04_10:02:00");
  CHECK(cap_contains("\"type\":\"unread\",\"intent\":\"chat\",\"count\":1"));
}

/* A mark far up the room, past the tail an open draws: the jump asks for the
 * rows from just above it down to the foot, and a tapped notification lands
 * there by itself. A catch-up refill is history and marks nothing. */
TEST(a_jump_to_late_words_draws_down_to_them) {
  fresh();
  said_at("X1PEER", "j00000", "anchor", "2026-09-04_08:00:00");
  for (int i = 0; i < 70; i++) {
    char id[16], ts[32], text[24];
    snprintf(id, sizeof(id), "j%05d", i + 1);
    snprintf(ts, sizeof(ts), "2026-09-04_%02d:%02d:00", 9 + i / 60, i % 60);
    snprintf(text, sizeof(text), "line %d", i + 1);
    said_at("X1PEER", id, text, ts);
  }
  said_at("X1OLD", "jlate1", "said early", "2026-09-04_08:30:00");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(!cap_contains("\"text\":\"said early\""));       /* past the tail */
  CHECK(cap_contains("\"mid\":\"jlate1\""));             /* but marked */
  cap_clear();
  inbox_set("{\"command\":\"rooms_around\",\"rooms_convo\":\"#LOCAL\",\"rooms_around\":\"jlate1\"}");
  module_handle_event();
  CHECK(cap_contains("\"text\":\"said early\""));
  CHECK(cap_contains("\"text\":\"anchor\""));            /* context above it */
  CHECK(cap_contains("\"text\":\"line 70\""));           /* down to the foot */
  CHECK(cap_count("ui.convo.msg") == 72);
  /* The notification's way in: view.open names it, the open draws and jumps. */
  inbox_set("{\"command\":\"nav_back\"}");
  module_handle_event();
  cap_clear();
  inbox_set("{\"type\":\"view.open\",\"view\":\"msg:jlate1\"}");
  module_handle_event();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(cap_contains("\"text\":\"said early\""));
  { const char *j = cap_find("ui.convo.jump");
    CHECK(j && strstr(j, "\"mid\":\"jlate1\"") && strstr(j, "\"id\":\"#LOCAL\"")); }
  inbox_set("{\"command\":\"nav_back\"}");
  module_handle_event();
}

TEST(scrolling_up_to_the_oldest_bubble_draws_the_page_before_it) {
  fresh();
  for (int i = 0; i < 80; i++) {
    char id[16], ts[32], text[24];
    snprintf(id, sizeof(id), "o%05d", i + 1);
    snprintf(ts, sizeof(ts), "2026-09-05_%02d:%02d:00", 9 + i / 60, i % 60);
    snprintf(text, sizeof(text), "older %d", i + 1);
    said_at("X1PEER", id, text, ts);
  }
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 50);                /* the tail */
  CHECK(cap_contains("\"text\":\"older 31\""));
  CHECK(!cap_contains("\"text\":\"older 30\""));
  /* The host scrolled up to the oldest it holds: the page before it. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_older\",\"rooms_convo\":\"#LOCAL\",\"rooms_older\":\"o00031\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 30);
  CHECK(cap_contains("\"text\":\"older 1\""));
  CHECK(cap_contains("\"text\":\"older 30\""));
  CHECK(!cap_contains("\"text\":\"older 31\""));
  /* Nothing older than the first: nothing drawn. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_older\",\"rooms_convo\":\"#LOCAL\",\"rooms_older\":\"o00001\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 0);
  inbox_set("{\"command\":\"nav_back\"}");
  module_handle_event();
}

TEST(a_local_message_is_stored_and_shown_once) {
  fresh();
  local_packet("X1PEER", "aaa111", "hello room", "local");
  CHECK(cap_count("ui.convo.msg") == 1);
  CHECK(cap_contains("\"id\":\"#LOCAL\""));
  CHECK(cap_contains("\"text\":\"hello room\""));
  CHECK(cap_count("\"type\":\"notify\"") == 1);
  CHECK(cap_contains("\"count\":1"));
  cap_clear();
  /* The same packet off another bearer: one row, nothing said. */
  local_packet("X1PEER", "aaa111", "hello room", "local");
  CHECK(cap_count("ui.convo.msg") == 0);
  CHECK(cap_count("\"type\":\"notify\"") == 0);
}

/* Undirected traffic is filed by the scope its author wrote (9.11): local,
 * regional, and global for no scope or a country. An unknown scope word, or a
 * packet the core says was heard out of range, is in no room. */
static int last_msg_in(const char *room) {
  const char *m = cap_find("ui.convo.msg");
  char want[40]; snprintf(want, sizeof(want), "\"id\":\"%s\"", room);
  return m && strstr(m, want);
}
TEST(undirected_traffic_goes_to_the_room_its_scope_names) {
  fresh();
  local_packet("X1PEER", "bbb222", "global words", "global");
  CHECK(cap_count("ui.convo.msg") == 1 && last_msg_in("#GLOBAL"));
  cap_clear();
  local_packet("X1PEER", "bbb444", "country words", "country");
  CHECK(cap_count("ui.convo.msg") == 1 && last_msg_in("#GLOBAL"));
  cap_clear();
  local_packet("X1PEER", "bbb555", "valley words", "regional");
  CHECK(cap_count("ui.convo.msg") == 1 && last_msg_in("#REGIONAL"));
  cap_clear();
  local_packet("X1PEER", "bbb333", "local words", "local");
  CHECK(cap_count("ui.convo.msg") == 1 && last_msg_in("#LOCAL"));
  cap_clear();
  local_packet("X1PEER", "bbb666", "odd words", "unknown");
  CHECK(cap_count("ui.convo.msg") == 0);
  CHECK(log_count("bbb666") == 0);
  /* Heard out of range: a Local-room packet that came over the internet. */
  event_push("xprs.message",
    "{\"id\":\"bbb777\",\"type\":\"message\",\"from\":\"X1PEER\",\"to\":\"\",\"fields\":[[\"t\",\"message\"],[\"f\",\"X1PEER\"],[\"m\",\"from afar\"]],\"scope\":\"local\",\"inRange\":false,\"bearer\":\"rns\",\"sealed\":false}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 0);
  cap_clear();
  /* Addressed to a station: correspondence, not the room. */
  event_push("xprs.message",
    "{\"id\":\"ccc333\",\"type\":\"message\",\"from\":\"X1PEER\",\"to\":\"X1TEST\",\"fields\":[[\"t\",\"message\"],[\"f\",\"X1PEER\"],[\"d\",\"X1TEST\"],[\"m\",\"private words\"]],\"scope\":\"local\",\"sealed\":false}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 0);
}

/* Each room says things with its own scope, composed by the core or
 * hand-built for a vote (9.11): Local and Regional name theirs, Global is the
 * absent field. */
TEST(each_room_sends_with_its_own_scope) {
  fresh();
  mock_bcast_scope_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#REGIONAL\",\"rooms_input\":\"in the valley\"}");
  module_handle_event();
  CHECK(strcmp(mock_bcast_scope(), "regional") == 0);
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#GLOBAL\",\"rooms_input\":\"to everyone\"}");
  module_handle_event();
  CHECK(strcmp(mock_bcast_scope(), "global") == 0);
  local_packet("X1PEER", "vvv333", "worth one", "regional");
  inbox_set("{\"command\":\"rooms_like\",\"rooms_convo\":\"#REGIONAL\",\"rooms_mid\":\"vvv333\",\"rooms_on\":\"1\"}");
  module_handle_event();
  const char *w = mock_last_wire();
  CHECK(w && wis(w, "scope", "regional"));
  local_packet("X1PEER", "vvv444", "worth two", "global");
  inbox_set("{\"command\":\"rooms_like\",\"rooms_convo\":\"#GLOBAL\",\"rooms_mid\":\"vvv444\",\"rooms_on\":\"1\"}");
  module_handle_event();
  w = mock_last_wire();
  CHECK(w && wis(w, "t", "reaction") && !whas(w, "scope"));
}

/* The Local room sends with scope:local, composed by the core or hand-built
 * for a vote: a gateway must never carry it onto another network (9.11.3). */
TEST(the_local_room_sends_and_votes_with_scope_local) {
  fresh();
  mock_bcast_scope_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#LOCAL\",\"rooms_input\":\"in earshot\"}");
  module_handle_event();
  CHECK(strcmp(mock_bcast_scope(), "local") == 0);
  CHECK(cap_contains("\"id\":\"#LOCAL\""));
  local_packet("X1PEER", "vvv222", "worth one", "local");
  inbox_set("{\"command\":\"rooms_like\",\"rooms_convo\":\"#LOCAL\",\"rooms_mid\":\"vvv222\",\"rooms_on\":\"1\"}");
  module_handle_event();
  const char *w = mock_last_wire();
  CHECK(w && wis(w, "t", "reaction"));
  CHECK(w && wis(w, "scope", "local"));
}

/* An install whose index once had the global room taken out (meta
 * global_gone) gets it back: the room is one of the three again. */
TEST(an_index_that_lost_the_global_room_gets_it_back) {
  fresh();
  module_destroy();
  { int h = db_open("index.zx");
    db_exec(h, "DELETE FROM rooms WHERE id='#GLOBAL'", 0);
    db_exec(h, "INSERT OR REPLACE INTO meta(k,v) VALUES('global_gone','1')", 0);
    db_close(h); }
  cap_clear();
  module_init(); module_handle_event();
  CHECK(room_known("#GLOBAL"));
}

static void tg_in(const char *chat, const char *id, const char *content, long ts, int history);
/* A one-to-one whose line an older build wrote as "<sender>: words" reads
 * the way a new one does after the update: the other person's words alone. */
TEST(an_old_one_to_one_preview_is_redone_once) {
  fresh();
  tg_in("TG555666777", "tg0601", "see you there", 1700000000, 0);
  module_destroy();
  { int h = db_open("index.zx");
    db_exec(h, "UPDATE rooms SET last_line='TG555666777: see you there' WHERE id='TG555666777'", 0);
    db_exec(h, "DELETE FROM meta WHERE k='preview_v2'", 0);
    db_close(h); }
  cap_clear();
  module_init(); module_handle_event();
  { int h = db_open("index.zx");
    static char row[400];
    CHECK(db_query(h, "SELECT last_line FROM rooms WHERE id='TG555666777' LIMIT 1", 0, row, sizeof row) > 0);
    CHECK(strstr(row, "\"last_line\":\"see you there\"") != 0);
    db_close(h); }
}

TEST(a_group_line_a_folder_wrote_is_given_back_once) {
  fresh();
  event_push("xprs.message",
    "{\"id\":\"tg0901\",\"type\":\"message\",\"from\":\"\",\"call\":\"TG1352835624H57\",\"sig\":\"unsigned\",\"to\":\"\",\"content\":\"Ana: in a topic\",\"r\":\"\",\"title\":\"TG1352835624H57\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"telegram\",\"sealed\":false,\"in\":\"TG1352835624H\"}");
  module_handle_event();
  module_destroy();
  /* What one build left: the folder's words as the group's own. */
  { int h = db_open("index.zx");
    db_exec(h, "UPDATE rooms SET last_line='Ana: in a topic', activity_ts=1700000000, kids_ts=0, kids_line='' WHERE id='TG1352835624H'", 0);
    db_exec(h, "DELETE FROM meta WHERE k='kids_v1'", 0);
    db_close(h); }
  module_init(); module_handle_event();
  { int h = db_open("index.zx");
    static char r[400];
    CHECK(db_query(h, "SELECT last_line,kids_line FROM rooms WHERE id='TG1352835624H' LIMIT 1", 0, r, sizeof r) > 0);
    CHECK(strstr(r, "\"last_line\":\"\"") != 0);
    CHECK(strstr(r, "\"kids_line\":\"Ana: in a topic\"") != 0);
    db_close(h); }
}

TEST(own_broadcast_and_its_echo_are_one_bubble) {
  fresh();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#LOCAL\",\"rooms_input\":\"from me\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 1);
  CHECK(cap_contains("\"dir\":\"out\""));
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  const char *m = cap_find("ui.convo.msg");
  char mid[16] = ""; const char *p = strstr(m, "\"mid\":\""); if (p) sscanf(p + 7, "%15[^\"]", mid);
  cap_clear();
  /* The core hands our own packet back off the air under our callsign. */
  local_packet("X1TEST", mid, "from me", "local");
  CHECK(cap_count("ui.convo.msg") == 0);
}

TEST(open_repaints_from_the_database_newest_fifty) {
  fresh();
  for (int i = 0; i < 60; i++) {
    char id[16], t[32]; snprintf(id, sizeof(id), "id%04d", i); snprintf(t, sizeof(t), "msg %d", i);
    local_packet("X1PEER", id, t, "local");
  }
  CHECK(cap_contains("\"count\":60"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.clear") == 1);
  CHECK(cap_count("ui.convo.msg") == 50);
  /* Ascending: the first bubble is msg 10, the last is msg 59. */
  int first = -1, last = -1;
  for (int i = 0; i < cap_n(); i++) {
    const char *c = cap_nth(i);
    if (!strstr(c, "ui.convo.msg")) continue;
    const char *p = strstr(c, "\"text\":\"msg ");
    int v = p ? atoi(p + 12) : -1;
    if (first < 0) first = v;
    last = v;
  }
  CHECK(first == 10 && last == 59);
  /* The clear comes before the upsert, the upsert before the first bubble. */
  int i_clear = -1, i_up = -1, i_msg = -1;
  for (int i = 0; i < cap_n(); i++) {
    const char *c = cap_nth(i);
    if (i_clear < 0 && strstr(c, "ui.convo.clear")) i_clear = i;
    if (i_up < 0 && strstr(c, "ui.convo.upsert")) i_up = i;
    if (i_msg < 0 && strstr(c, "ui.convo.msg")) i_msg = i;
  }
  CHECK(i_clear < i_up && i_up < i_msg);
  CHECK(cap_contains("\"count\":0"));
}

/* WHAT AN OPEN MAY COST. Every statement the wapp runs is recorded, and zx is
 * asked how it answers each one that touches `messages`: none may read the
 * whole room (a bare SCAN) or sort it (a TEMP B-TREE). That is what made a
 * room slower to open the more it held: the newest page, its hearts and the
 * receipts owed each read every row (performance.md 8.51). And the number of
 * statements is bounded, whatever else is unread. */
int32_t hal_db_query(int32_t h, const char *sql, uint32_t sl, const char *par, uint32_t pl, char *out, uint32_t cap);
static struct { int h; char sql[360]; char par[200]; } g_sqls[600];
static int g_nsql;
static void sql_seen(int h, const char *sql, const char *par) {
  if (g_nsql >= 600) return;
  g_sqls[g_nsql].h = h;
  snprintf(g_sqls[g_nsql].sql, sizeof(g_sqls[0].sql), "%s", sql);
  snprintf(g_sqls[g_nsql].par, sizeof(g_sqls[0].par), "%s", par ? par : "");
  g_nsql++;
}
static int whole_room_reads(void) {
  int bad = 0;
  for (int i = 0; i < g_nsql; i++) {
    const char *q = g_sqls[i].sql;
    if (!strstr(q, "messages") || strncmp(q, "SELECT", 6)) continue;
    if (strlen(q) >= sizeof(g_sqls[0].sql) - 1) continue;   /* cut: not askable */
    char ask[420], out[2000];
    snprintf(ask, sizeof(ask), "EXPLAIN QUERY PLAN %s", q);
    int n = hal_db_query(g_sqls[i].h, ask, strlen(ask), g_sqls[i].par, strlen(g_sqls[i].par), out, sizeof(out) - 1);
    if (n <= 0) continue;
    out[n] = 0;
    const char *scan = strstr(out, "SCAN messages");
    int whole = scan && strncmp(scan + 13, " USING", 6) != 0;
    if (whole || strstr(out, "TEMP B-TREE")) { printf("  reads the whole room: %s\n    %s\n", q, out); bad++; }
  }
  return bad;
}
TEST(opening_a_room_reads_only_what_it_draws) {
  fresh();
  for (int i = 0; i < 60; i++) {
    char id[16], t[32]; snprintf(id, sizeof(id), "id%04d", i); snprintf(t, sizeof(t), "msg %d", i);
    local_packet("X1PEER", id, t, "local");
  }
  room_msg_t dm = { "X1PEER", 0, "dm0001", "in", "X1PEER", "to you", "", "", "verified", "", "", 1700000300ULL, 0, 0, 0, 0, 0 };
  room_admit(&dm);
  /* A new engine: every room file is opened again, as when Chat is entered. */
  module_destroy(); module_init(); module_handle_event();
  cap_clear();
  g_nsql = 0; db_on_sql = sql_seen;
  unsigned long c0 = db_calls();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  unsigned long cold = db_calls() - c0;
  CHECK(cap_count("ui.convo.msg") == 50);
  c0 = db_calls();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  unsigned long person = db_calls() - c0;
  CHECK(mock_reads_count() >= 1);
  c0 = db_calls();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  unsigned long warm = db_calls() - c0;
  /* The page before the oldest bubble drawn, and a jump up the history. */
  room_older("#LOCAL", "id0010");
  room_around("#LOCAL", "id0005");
  db_on_sql = 0;
  printf("  statements: first open %lu, a person %lu, open again %lu\n", cold, person, warm);
  CHECK(whole_room_reads() == 0);
  CHECK(cold <= 30);
  CHECK(person <= 30);
  CHECK(warm <= 20);
}

/* A room the list shows is read ahead of the tap: its newest rows go to the
 * host, and nothing else happens. It is not opened, its unread stays, no
 * receipt goes out, the host's copy is not cleared. */
TEST(a_listed_room_is_read_ahead_and_stays_unread) {
  fresh();
  for (int i = 0; i < 40; i++) {
    char id[16], t[32]; snprintf(id, sizeof(id), "id%04d", i); snprintf(t, sizeof(t), "msg %d", i);
    local_packet("X1PEER", id, t, "local");
  }
  room_msg_t dm = { "X1PEER", 0, "dm0001", "in", "X1PEER", "to you", "", "", "verified", "", "", 1700000300ULL, 0, 0, 0, 0, 0 };
  room_admit(&dm);
  module_destroy(); module_init(); module_handle_event();
  int reads = mock_reads_count();
  cap_clear();
  g_nsql = 0; db_on_sql = sql_seen;
  unsigned long c0 = db_calls();
  inbox_set("{\"command\":\"rooms_warm\",\"fields\":{\"rooms_warm\":\"#LOCAL\"}}");
  module_handle_event();
  unsigned long one = db_calls() - c0;
  inbox_set("{\"command\":\"rooms_warm\",\"fields\":{\"rooms_warm\":\"X1PEER\"}}");
  module_handle_event();
  db_on_sql = 0;
  printf("  statements: a room read ahead %lu\n", one);
  CHECK(one <= 8);
  CHECK(whole_room_reads() == 0);
  CHECK(cap_count("ui.convo.msg") == 31);          /* 30 of Local, the one of the person */
  CHECK(cap_count("ui.convo.clear") == 0);
  CHECK(cap_contains("\"text\":\"msg 39\"") && cap_contains("\"text\":\"msg 10\""));
  CHECK(!cap_contains("\"text\":\"msg 9\""));
  CHECK(mock_reads_count() == reads);              /* nothing was read */
  { int h = db_open("index.zx");
    char out[64] = "";
    db_query(h, "SELECT unread AS n FROM rooms WHERE id='X1PEER'", 0, out, sizeof(out));
    CHECK(strstr(out, "\"n\":1") != NULL);
    db_close(h); }
  /* A room that is not on the list is not made by asking for it. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_warm\",\"fields\":{\"rooms_warm\":\"X1NOBODY\"}}");
  module_handle_event();
  CHECK(cap_n() == 0);
}

TEST(a_message_for_the_open_room_does_not_count) {
  fresh();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  cap_clear();
  local_packet("X1PEER", "ddd444", "while open", "local");
  CHECK(cap_contains("\"unread\":0"));
  CHECK(cap_contains("\"count\":0"));
  /* Leave; the next one counts. */
  inbox_set("{\"command\":\"nav_back\"}");
  module_handle_event();
  cap_clear();
  local_packet("X1PEER", "eee555", "after leaving", "local");
  CHECK(cap_contains("\"unread\":1"));
}

/* A phone's back to the list says rooms_left (a room is closed, not swapped
 * for another): what lands in it afterwards counts again (2026-12-14). */
TEST(a_room_the_host_closed_counts_again) {
  fresh();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  /* Another room's close changes nothing. */
  inbox_set("{\"command\":\"rooms_left\",\"rooms_convo\":\"#GLOBAL\"}");
  module_handle_event();
  cap_clear();
  local_packet("X1PEER", "fff666", "still open", "local");
  CHECK(cap_contains("\"unread\":0"));
  inbox_set("{\"command\":\"rooms_left\",\"rooms_convo\":\"#local\"}");
  module_handle_event();
  cap_clear();
  local_packet("X1PEER", "ggg777", "after the host closed it", "local");
  CHECK(cap_contains("\"unread\":1"));
}

/* AN EMPTY ROOM NEVER ASKS THE ARCHIVE FROM THE BEGINNING (performance.md
 * 8.51): the room is not a key there, so an ask with no date reads every
 * message the device holds. Thirty days back the first time; afterwards from
 * the last answered ask less a week, so a message that arrives days late
 * under its own date is still found; never a date ahead of the clock. */
const char* mock_history_asks(void); void mock_history_asks_clear(void);
int32_t hal_kv_delete(const char* k, uint32_t kl);
void xprs_stamp(char *out, unsigned cap, unsigned long long epoch);
static int local_ask_since(char *out, unsigned cap) {
  /* The `since` of the newest ask for the Local room; 0 when it had none. */
  const char *all = mock_history_asks(), *hit = 0, *p = all;
  while ((p = strstr(p, "\"scope\":\"local\""))) { hit = p; p++; }
  out[0] = 0;
  if (!hit) return -1;
  const char *line = hit; while (line > all && line[-1] != '\n') line--;
  const char *end = strchr(hit, '\n');
  const char *s = strstr(line, "\"since\":\"");
  if (!s || (end && s > end)) return 0;
  s += 9; unsigned i = 0;
  while (i < cap - 1 && s[i] && s[i] != '"') { out[i] = s[i]; i++; }
  out[i] = 0;
  return 1;
}
TEST(an_empty_room_asks_the_archive_from_a_date_never_from_the_beginning) {
  fresh();
  char want[24], got[24];
  const unsigned long long T0 = 1800000000ULL;
  /* The first start: thirty days back. */
  mock_set_time(T0);
  module_destroy(); mock_history_asks_clear();
  hal_kv_delete("xfill.#LOCAL", 12);          /* as on a device that never asked */
  module_init(); module_handle_event();
  CHECK(local_ask_since(got, sizeof(got)) == 1);
  xprs_stamp(want, sizeof(want), T0 - 30ULL * 86400ULL);
  CHECK(strcmp(got, want) == 0);
  /* Two days on, still empty: from that answered ask less a week, which
   * covers a message written before it and filed after. */
  mock_set_time(T0 + 2 * 86400ULL);
  module_destroy(); mock_history_asks_clear();
  mock_set_history(
    "[{\"ts\":1799900000,\"bearer\":\"ble\",\"from\":\"X1PEER\",\"to\":\"\",\"type\":\"message\",\"id\":\"l80001\",\"own\":false,\"sig\":\"verified\",\"wire\":\"t:message f:X1PEER ts:2027-01-13_23:33:20 scope:local m:left with a station\"}]");
  log_clear(); cap_clear();
  module_init(); module_handle_event();
  CHECK(local_ask_since(got, sizeof(got)) == 1);
  xprs_stamp(want, sizeof(want), T0 - 7ULL * 86400ULL);
  CHECK(strcmp(got, want) == 0);
  CHECK(1799900000ULL > T0 - 7ULL * 86400ULL);       /* the late one is inside it */
  CHECK(cap_contains("left with a station"));
  mock_set_history("[]");
  /* The room holds a message now: its own newest date, as before. */
  mock_set_time(T0 + 3 * 86400ULL);
  module_destroy(); mock_history_asks_clear();
  module_init(); module_handle_event();
  CHECK(local_ask_since(got, sizeof(got)) == 1);
  xprs_stamp(want, sizeof(want), 1799900000ULL - 300);
  CHECK(strcmp(got, want) == 0);
  mock_set_time(1700000000ULL);
}
TEST(a_clock_set_back_leaves_no_date_ahead_of_now) {
  fresh();
  char want[24], got[24];
  const unsigned long long T0 = 1800000000ULL;
  mock_set_time(T0);
  module_destroy(); module_init(); module_handle_event();
  /* The clock goes back a year. */
  mock_set_time(T0 - 365ULL * 86400ULL);
  module_destroy(); mock_history_asks_clear();
  module_init(); module_handle_event();
  CHECK(local_ask_since(got, sizeof(got)) == 1);
  xprs_stamp(want, sizeof(want), T0 - 365ULL * 86400ULL - 7ULL * 86400ULL);
  CHECK(strcmp(got, want) == 0);
  mock_set_time(1700000000ULL);
  hal_kv_delete("xfill.#LOCAL", 12);
}

/* The first frame waits for module_init (the host runs it on the UI isolate),
 * so init draws the chats from the index and leaves the archive catch-up for
 * the first event, which the page sends once the frame is up. */
TEST(the_archive_catch_up_waits_for_the_first_event) {
  fresh();
  mock_set_history(
    "[{\"ts\":1700000000,\"bearer\":\"ble\",\"from\":\"X1PEER\",\"to\":\"\",\"type\":\"message\",\"id\":\"h10001\",\"own\":false,\"sig\":\"verified\",\"wire\":\"t:message f:X1PEER ts:2026-09-04_10:00:00 scope:local m:late\"}]");
  module_destroy(); cap_clear(); log_clear();
  module_init();
  CHECK(log_count("backfill: read=") == 0);
  CHECK(cap_count("ui.convo.msg") == 0);
  CHECK(cap_contains("\"type\":\"ui.convo.upsert\""));
  module_handle_event();
  CHECK(log_count("backfill: read=1 kept=1") == 1);
  CHECK(cap_count("ui.convo.msg") == 1);
  /* Once: a second event does not read the archive again. */
  log_clear();
  module_handle_event();
  CHECK(log_count("backfill: read=") == 0);
  mock_set_history("[]");   /* the next fresh() starts a module that reads it */
}

/* A room that out-talks another must not hide it. Sixty Regional rows newer
 * than the one Local row: one ask for all three rooms, newest first and
 * capped at sixty, never reached the Local row, and Local opened empty
 * although the archive held it (a Meshtastic channel bridged into Regional
 * at home, 2026-10-25). The refill asks a room at a time. */
TEST(a_busy_room_does_not_hide_a_quiet_one) {
  fresh();
  static char big[40000]; size_t n = 0;
  big[n++] = '[';
  for (int i = 0; i < 60; i++)
    n += (size_t)snprintf(big + n, sizeof(big) - n,
      "{\"ts\":%d,\"bearer\":\"lora\",\"from\":\"MT%06X\",\"to\":\"\",\"type\":\"message\","
      "\"id\":\"r%05d\",\"own\":false,\"sig\":\"none\","
      "\"wire\":\"t:message f:MT%06X ts:2026-09-04_11:%02d:00 scope:regional m:flood %d\"},",
      1700003600 - i * 60, i, i, i, 59 - (i % 60), i);
  n += (size_t)snprintf(big + n, sizeof(big) - n,
      "{\"ts\":1700000000,\"bearer\":\"ble\",\"from\":\"X1PEER\",\"to\":\"\",\"type\":\"message\","
      "\"id\":\"h00009\",\"own\":false,\"sig\":\"verified\","
      "\"wire\":\"t:message f:X1PEER ts:2026-09-04_10:00:00 scope:local m:quiet local\"}]");
  mock_set_history(big);
  module_destroy(); cap_clear(); log_clear();
  module_init(); module_handle_event();
  CHECK(log_count("backfill: read=61 kept=61") == 1);
  CHECK(cap_contains("\"text\":\"quiet local\""));
  mock_set_history("[]");
}

/* An archive replays NEWEST FIRST (XPRS.md 11.2.1), and a catch-up's rows
 * arrive live in that order. Drawn by arrival they stood upside down: the
 * phone at home showed the fetched week with the oldest message at the
 * bottom. A room is drawn in the order things were said. */
TEST(a_room_is_drawn_in_the_order_things_were_said) {
  fresh();
  static const char *when[] = { "10:02:00", "10:01:00", "10:00:00" };
  static const char *text[] = { "third", "second", "first" };
  for (int i = 0; i < 3; i++) {
    char row[600];
    snprintf(row, sizeof(row),
      "{\"id\":\"o%d\",\"type\":\"message\",\"from\":\"X1PEER\",\"to\":\"\","
      "\"fields\":[[\"t\",\"message\"],[\"f\",\"X1PEER\"],[\"ts\",\"2026-09-04_%s\"],[\"scope\",\"local\"],[\"m\",\"%s\"]],"
      "\"forUs\":false,\"sealed\":false,\"scope\":\"local\",\"bearer\":\"ble\",\"sig\":\"verified\"}",
      i, when[i], text[i]);
    event_push("xprs.message", row);
    module_handle_event();
  }
  cap_clear(); log_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  int ia = -1, ib = -1, ic = -1;
  for (int i = 0; i < cap_n(); i++) {
    if (ia < 0 && strstr(cap_nth(i), "\"text\":\"first\"")) ia = i;
    if (ib < 0 && strstr(cap_nth(i), "\"text\":\"second\"")) ib = i;
    if (ic < 0 && strstr(cap_nth(i), "\"text\":\"third\"")) ic = i;
  }
  CHECK(ia >= 0 && ib >= 0 && ic >= 0);
  CHECK(ia < ib && ib < ic);
}

TEST(replay_from_the_archive_is_silent) {
  fresh();
  mock_set_history(
    "[{\"ts\":1700000100,\"bearer\":\"ble\",\"from\":\"X1PEER\",\"to\":\"\",\"type\":\"message\",\"id\":\"h00002\",\"own\":false,\"sig\":\"verified\",\"wire\":\"t:message f:X1PEER ts:2026-09-04_10:01:00 scope:local m:second\"},"
    "{\"ts\":1700000000,\"bearer\":\"ble\",\"from\":\"X1PEER\",\"to\":\"\",\"type\":\"message\",\"id\":\"h00001\",\"own\":false,\"sig\":\"verified\",\"wire\":\"t:message f:X1PEER ts:2026-09-04_10:00:00 scope:local m:first\"},"
    "{\"ts\":1699999900,\"bearer\":\"ble\",\"from\":\"X1PEER\",\"to\":\"\",\"type\":\"message\",\"id\":\"h00000\",\"own\":false,\"sig\":\"verified\",\"wire\":\"t:message f:X1PEER ts:2026-09-04_09:59:00 m:unscoped\"}]");
  /* A restart reads it in. */
  module_destroy(); cap_clear(); log_clear();
  module_init(); module_handle_event();
  /* Three bubbles from three rows: two in Local, the unscoped one in
   * Global (9.11). */
  CHECK(cap_count("ui.convo.msg") == 3);
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  CHECK(!cap_contains("\"count\":1"));
  /* ONE pass, one line. */
  CHECK(log_count("backfill: read=3 kept=3") == 1);
  CHECK(log_count("backfill: read=") == 1);
  /* Oldest first on screen. */
  { int ia = -1, ib = -1;
    for (int i = 0; i < cap_n(); i++) {
      if (ia < 0 && strstr(cap_nth(i), "\"text\":\"first\"")) ia = i;
      if (ib < 0 && strstr(cap_nth(i), "\"text\":\"second\"")) ib = i;
    }
    CHECK(ia >= 0 && ib >= 0 && ia < ib); }
  /* A second read finds nothing new. */
  cap_clear(); log_clear();
  mock_set_time(1700000200);
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(log_count("backfill: read=3 kept=0") == 1);
  CHECK(cap_count("ui.convo.msg") == 2);       /* Local's own two, repainted */
}

#define BAR3 "\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88"   /* three U+2588 bars */

/* 6.2.1: a Local post carrying `xr:` is obfuscated, and the archive is the only
 * thing that says so after a restart -- the live path is told by the core. The
 * backfill used to admit every replayed row with obf=0, so the bars survived
 * but the tap that opens them did not. */
TEST(a_backfilled_redaction_keeps_its_bars) {
  fresh();
  mock_set_history(
    "[{\"ts\":1700000100,\"bearer\":\"ble\",\"from\":\"X1PEER\",\"to\":\"\",\"type\":\"message\",\"id\":\"h10001\",\"own\":false,\"sig\":\"verified\",\"wire\":\"t:message f:X1PEER ts:2026-09-04_10:01:00 scope:local xr:AAECAwQFBgcICQoLzz m:meet " BAR3 "\"},"
    "{\"ts\":1700000000,\"bearer\":\"ble\",\"from\":\"X1PEER\",\"to\":\"\",\"type\":\"message\",\"id\":\"h10000\",\"own\":false,\"sig\":\"verified\",\"wire\":\"t:message f:X1PEER ts:2026-09-04_10:00:00 scope:local m:plain one\"}]");
  module_destroy(); cap_clear(); log_clear();
  module_init(); module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 2);
  CHECK(cap_count("\"obfuscated\":true") == 1);   /* the redacted one, and only it */
  { int found = 0;
    for (int i = 0; i < cap_n(); i++)
      if (strstr(cap_nth(i), "\"obfuscated\":true") && strstr(cap_nth(i), "Tap to reveal"))
        found = 1;
    CHECK(found); }
}

TEST(a_blocked_sender_never_enters) {
  fresh();
  inbox_set("{\"command\":\"rooms_block\",\"rooms_blockcall\":\"x1spam\"}");
  module_handle_event();
  CHECK(cap_contains("\"ui.convo.blocked\",\"from\":[\"X1SPAM\"]"));
  cap_clear();
  local_packet("X1SPAM", "fff666", "buy now", "local");
  CHECK(cap_count("ui.convo.msg") == 0);
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  CHECK(is_blocked("X1SPAM"));
}

/* Opening a 1:1 with somebody blocked says so and offers the undo: the
 * room used to show only our own words, and a peer who answered every one
 * looked silent. Unblocking from there lets their next message in. */
TEST(a_blocked_conversation_says_so_and_unblocks) {
  fresh();
  event_push("xprs.message",
    "{\"id\":\"kkk100\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X2KARMA\",\"sig\":\"verified\",\"to\":\"\",\"content\":\"hello\",\"title\":\"X2KARMA\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"rns\"}");
  module_handle_event();
  inbox_set("{\"command\":\"profile_block\",\"profile_target\":\"X2KARMA\"}");
  module_handle_event();
  CHECK(is_blocked("X2KARMA"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X2KARMA\"}");
  module_handle_event();
  CHECK(cap_contains("\"id\":\"unblk:X2KARMA\""));
  CHECK(cap_contains("Blocked - their messages are hidden."));
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"kkk101\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X2KARMA\",\"sig\":\"verified\",\"to\":\"\",\"content\":\"answer one\",\"title\":\"X2KARMA\",\"ts\":1700000100,\"forUs\":true,\"bearer\":\"rns\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 0);
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"unblk:X2KARMA\",\"prompt_value\":\"keep\"}");
  module_handle_event();
  CHECK(is_blocked("X2KARMA"));
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"unblk:X2KARMA\",\"prompt_value\":\"unblock\"}");
  module_handle_event();
  CHECK(!is_blocked("X2KARMA"));
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"kkk102\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X2KARMA\",\"sig\":\"verified\",\"to\":\"\",\"content\":\"answer two\",\"title\":\"X2KARMA\",\"ts\":1700000200,\"forUs\":true,\"bearer\":\"rns\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 1);
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X2KARMA\"}");
  module_handle_event();
  CHECK(!cap_contains("unblk:"));
}

TEST(hide_forgets_a_message_for_good) {
  fresh();
  local_packet("X1PEER", "ggg777", "ugly", "local");
  cap_clear();
  inbox_set("{\"command\":\"rooms_hide\",\"rooms_convo\":\"#LOCAL\",\"rooms_hidekey\":\"ggg777\"}");
  module_handle_event();
  CHECK(cap_contains("ui.convo.remove"));
  cap_clear();
  local_packet("X1PEER", "ggg777", "ugly", "local");
  CHECK(cap_count("ui.convo.msg") == 0);
}

TEST(a_one_to_one_arrives_by_callsign_and_creates_its_room) {
  fresh();
  event_push("xprs.message",
    "{\"id\":\"hhh888\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X1PEER\",\"sig\":\"verified\",\"to\":\"\",\"content\":\"hi there\",\"title\":\"X1PEER\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"rns\",\"sealed\":true}");
  module_handle_event();
  CHECK(room_known("X1PEER"));
  CHECK(cap_contains("\"id\":\"X1PEER\""));
  CHECK(cap_contains("\"enc\":true"));
  CHECK(cap_count("ui.rooms.set") >= 1);
  const char *rail = cap_find("ui.rooms.set");
  CHECK(rail && strstr(rail, "X1PEER"));
  /* No callsign: not an XPRS station, nothing shown. */
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"\",\"type\":\"message\",\"from\":\"deadbeef\",\"call\":\"\",\"to\":\"\",\"content\":\"nomad words\",\"title\":\"\",\"bearer\":\"rns\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 0);
}

/* What the person wrote from another app of a bridged network, carried back
 * by the bridge (`own`): their side of the conversation, not a ring and not
 * unread; the other side's words stay theirs. */
TEST(own_words_from_elsewhere_are_on_my_side) {
  fresh();
  event_push("xprs.message",
    "{\"id\":\"own001\",\"type\":\"message\",\"from\":\"\",\"call\":\"X1PEER\",\"to\":\"\",\"content\":\"on my way\",\"title\":\"X1PEER\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"telegram\",\"own\":true,\"history\":true}");
  module_handle_event();
  { const char *m = cap_find("ui.convo.msg");
    CHECK(m && strstr(m, "\"dir\":\"out\"")); }
  CHECK(room_known("X1PEER"));
  /* Under the room's name: mine read "You: ...", never my callsign. */
  CHECK(cap_contains("\"subtitle\":\"You: on my way\""));
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"own002\",\"type\":\"message\",\"from\":\"\",\"call\":\"X1PEER\",\"to\":\"\",\"content\":\"see you\",\"title\":\"X1PEER\",\"ts\":1700000060,\"forUs\":true,\"bearer\":\"telegram\"}");
  module_handle_event();
  { const char *m = cap_find("ui.convo.msg");
    CHECK(m && strstr(m, "\"dir\":\"in\"")); }
  /* Theirs stand alone: the room is already named after them. */
  CHECK(cap_contains("\"subtitle\":\"see you\""));
}

/* A bridge that now keeps the file says the same message again: the old copy
 * had "[photo]" in its words, the new one the picture and no words, under
 * its own identifier. Both are handed over; the picture must show. */
TEST(a_bridged_picture_said_again_with_its_file_shows) {
  fresh();
  event_push("xprs.message",
    "{\"id\":\"ph0001\",\"type\":\"message\",\"from\":\"\",\"call\":\"TG1352835624H57\",\"to\":\"\",\"content\":\"[photo]\",\"title\":\"TG1352835624H57\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"telegram\",\"own\":true,\"history\":true,\"in\":\"TG1352835624H\"}");
  module_handle_event();
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"ph0002\",\"type\":\"message\",\"from\":\"\",\"call\":\"TG1352835624H57\",\"to\":\"\",\"content\":\"\",\"file\":\"abcdefghijklmnopqrstuvwxyz0123456789_-ABCDE.jpg\",\"title\":\"TG1352835624H57\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"telegram\",\"own\":true,\"history\":true,\"replaces\":\"ph0001\",\"in\":\"TG1352835624H\"}");
  module_handle_event();
  /* In the old one's place: one row, not "[photo]" and the picture. */
  { int h = db_open("rooms/TG1352835624H57.zx"); char r[200] = "";
    CHECK(h >= 0 && db_query(h, "SELECT COUNT(*) AS n FROM messages WHERE sys=0 LIMIT 1", 0, r, sizeof r) > 0);
    CHECK(strstr(r, "\"n\":1") != 0);
    CHECK(db_query(h, "SELECT mid FROM messages WHERE sys=0 LIMIT 1", 0, r, sizeof r) > 0 && strstr(r, "ph0002"));
    CHECK(db_query(h, "SELECT body FROM messages WHERE sys=0 LIMIT 1", 0, r, sizeof r) > 0
          && strstr(r, "file:abcdefghijklmnopqrstuvwxyz0123456789_-ABCDE.jpg"));
    db_close(h); }
  /* The list says what it is, never the token. */
  { int h = db_open("index.zx"); char r[300] = "";
    CHECK(h >= 0 && db_query(h, "SELECT last_line FROM rooms WHERE id='TG1352835624H57' LIMIT 1", 0, r, sizeof r) > 0);
    CHECK(strstr(r, "Photo") != 0);
    CHECK(strstr(r, "file:") == 0);
    db_close(h); }
  /* The words-only copy, replayed later (a refill from the archive), is the
   * message already shown: no second row, and the line still says Photo. */
  event_push("xprs.message",
    "{\"id\":\"ph0001\",\"type\":\"message\",\"from\":\"\",\"call\":\"TG1352835624H57\",\"to\":\"\",\"content\":\"[photo]\",\"title\":\"TG1352835624H57\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"telegram\",\"own\":true,\"history\":true,\"in\":\"TG1352835624H\"}");
  module_handle_event();
  { int h = db_open("rooms/TG1352835624H57.zx"); char r[600] = "";
    CHECK(h >= 0 && db_query(h, "SELECT COUNT(*) AS n FROM messages WHERE sys=0 LIMIT 1", 0, r, sizeof r) > 0);
    CHECK(strstr(r, "\"n\":1") != 0);
    db_close(h); }
  { int h = db_open("index.zx"); char r[300] = "";
    CHECK(h >= 0 && db_query(h, "SELECT last_line FROM rooms WHERE id='TG1352835624H57' LIMIT 1", 0, r, sizeof r) > 0);
    CHECK(strstr(r, "Photo") != 0);
    db_close(h); }
}

TEST(a_sent_one_to_one_carries_its_tick_and_the_tick_finds_it_after_restart) {
  fresh();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"X1PEER\",\"rooms_input\":\"yo\"}");
  module_handle_event();
  const char *m = cap_find("ui.convo.msg");
  char rid[16] = ""; { const char *p = m ? strstr(m, "\"rid\":\"") : 0; if (p) sscanf(p + 7, "%15[^\"]", rid); }
  CHECK(m && strstr(m, "\"status\":\"sent\"") && rid[0] == 'm');
  module_destroy(); module_init(); module_handle_event(); cap_clear();
  { char ev[128]; snprintf(ev, sizeof(ev), "{\"id\":\"%s\",\"state\":\"delivered\"}", rid);
    event_push("xprs.status.tx", ev); }
  module_handle_event();
  { char want[96]; snprintf(want, sizeof(want), "\"ui.convo.status\",\"rid\":\"%s\",\"status\":\"delivered\"", rid);
    CHECK(cap_contains(want)); }
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(cap_contains("\"status\":\"delivered\""));
}

/* A 1:1 is encrypted by default, clear text is a person's exception, and
 * every bubble says which it was. */
TEST(a_one_to_one_is_sealed_by_default_and_every_bubble_shows_its_lock) {
  fresh();
  /* No history, no choice made: sealed. A group is never sealed (6.3). */
  CHECK(room_is_private("X1PEER"));
  CHECK(!room_is_private("#X5GRPA"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(cap_contains("\"type\":\"ui.convo.upsert\"") && cap_contains("\"private\":true"));
  /* A message sent now goes out sealed: the bubble carries the lock. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"X1PEER\",\"rooms_input\":\"hello sealed\"}");
  module_handle_event();
  { const char *m = cap_find("ui.convo.msg");
    CHECK(m && strstr(m, "hello sealed") && strstr(m, "\"enc\":true") && !strstr(m, "\"plain\":true")); }
  /* The person clicks the lock: this conversation is now clear text, and the
   * next bubble says so. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_private\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(!room_is_private("X1PEER"));
  CHECK(cap_contains("\"private\":false"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"X1PEER\",\"rooms_input\":\"hello clear\"}");
  module_handle_event();
  { const char *m = cap_find("ui.convo.msg");
    CHECK(m && strstr(m, "hello clear") && strstr(m, "\"plain\":true") && !strstr(m, "\"enc\":true")); }
  /* No message claims the room-level mode as its own: a bubble's lock is what
   * the wire did, never what the switch says now. */
  CHECK(!cap_contains("\"private\":true,\"backfill\""));
  /* And back: the lock returns, for the next message only. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_private\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(room_is_private("X1PEER"));
}


/* ── XPRS.md 7.8 and 10.4.1: correcting and withdrawing what was said ──── */

/* A 1:1 as the core hands it over, already opened: `edit` names the original a
 * correction replaces, `remove` the one a withdrawal retracts. */
static const char *find_msg(const char *mid) {
  char needle[40]; snprintf(needle, sizeof(needle), "\"mid\":\"%s\"", mid);
  for (int i = cap_n() - 1; i >= 0; i--) {
    const char *m = cap_nth(i);
    if (strstr(m, "ui.convo.msg") && strstr(m, needle)) return m;
  }
  return 0;
}
/* A withdrawn or removed message is taken off the screen: a ui.convo.remove
 * naming it, after anything that drew it. */
static int removed(const char *mid) {
  char want[40]; snprintf(want, sizeof(want), "\"key\":\"%s\"", mid);
  char drawn[40]; snprintf(drawn, sizeof(drawn), "\"mid\":\"%s\"", mid);
  int gone = 0;
  for (int i = 0; i < cap_n(); i++) { const char *m = cap_nth(i);
    if (strstr(m, "ui.convo.remove") && strstr(m, want)) gone = 1;
    else if ((strstr(m, "ui.convo.msg") || strstr(m, "ui.convo.edit")) && strstr(m, drawn)) gone = 0; }
  return gone;
}
static void dm(const char *call, const char *id, const char *content, int sealed,
               const char *edit, const char *remove, const char *sig, long ts) {
  char row[1400];
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"\",\"call\":\"%s\",\"sig\":\"%s\",\"to\":\"\","
    "\"content\":\"%s\",\"title\":\"\",\"ts\":%ld,\"forUs\":true,\"bearer\":\"lan\",\"sealed\":%s,"
    "\"edit\":\"%s\",\"remove\":\"%s\"}",
    id, call, sig, content, ts, sealed ? "true" : "false", edit, remove);
  event_push("xprs.message", row);
  module_handle_event();
}

/* A post to a room by range, or to a group, as a packet, with the 7.8 fields. */
static void packet(const char *from, const char *id, const char *to, const char *text,
                   const char *edit, const char *remove, const char *target,
                   const char *sig, const char *ts) {
  char row[1500], extra[160] = "";
  if (edit[0]) snprintf(extra, sizeof(extra), ",[\"edit\",\"%s\"]", edit);
  else if (remove[0]) snprintf(extra, sizeof(extra), ",[\"r\",\"%s\"],[\"remove\",\"%s\"]", target, remove);
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"%s\",\"to\":\"%s\",\"fields\":[[\"t\",\"message\"],[\"f\",\"%s\"],[\"ts\",\"%s\"]%s%s%s%s],"
    "\"forUs\":false,\"sealed\":false,\"scope\":\"local\",\"bearer\":\"ble\",\"sig\":\"%s\"}",
    id, from, to, from, ts, extra, text[0] ? ",[\"m\",\"" : "", text, text[0] ? "\"]" : "", sig);
  event_push("xprs.message", row);
  module_handle_event();
}

TEST(a_correction_replaces_what_is_shown_and_keeps_the_original) {
  fresh();
  dm("X1PEER", "aaa111", "meet at six", 0, "", "", "verified", 1700000000);
  cap_clear();
  dm("X1PEER", "bbb222", "meet at seven", 1, "aaa111", "", "verified", 1700000100);
  { const char *m = cap_find("ui.convo.edit");
    CHECK(m && strstr(m, "\"mid\":\"aaa111\"") && strstr(m, "\"text\":\"meet at seven\""));
    CHECK(m && strstr(m, "\"edited\":true") && strstr(m, "\"enc\":true")); }
  CHECK(cap_count("ui.convo.msg") == 0);   /* a correction is not a new bubble */
  /* A second one names the SAME original; the newest stands. */
  dm("X1PEER", "ccc333", "meet at seven, bring the keys", 1, "aaa111", "", "verified", 1700000200);
  { const char *m = 0;
    for (int i = cap_n() - 1; i >= 0 && !m; i--) if (strstr(cap_nth(i), "ui.convo.edit")) m = cap_nth(i);
    CHECK(m && strstr(m, "bring the keys") && strstr(m, "\"edited\":true")); }
  /* Opening the room draws it as it stands now. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  { const char *m = find_msg("aaa111");
    CHECK(m && strstr(m, "bring the keys") && strstr(m, "\"edited\":true")); }
  /* The history is the original, then each version, oldest first. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_history\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"aaa111\"}");
  module_handle_event();
  { const char *m = cap_find("ui.convo.history");
    CHECK(m && strstr(m, "meet at six") && strstr(m, "meet at seven\"") && strstr(m, "bring the keys"));
    CHECK(m && strstr(m, "meet at six") < strstr(m, "meet at seven\"")
              && strstr(m, "meet at seven\"") < strstr(m, "bring the keys")); }
}

TEST(only_the_author_can_correct_and_only_if_verified_and_later) {
  fresh();
  packet("X1PEER", "aaa111", "", "the plan is at six", "", "", "", "verified", "2026-09-04_10:00:00");
  cap_clear();
  /* Somebody else in the same room cannot put words in the author's mouth. */
  packet("X1EVIL", "eee555", "", "the plan is at midnight", "aaa111", "", "", "verified", "2026-09-04_10:05:00");
  CHECK(!cap_contains("at midnight\"") || !cap_contains("\"edited\":true"));
  /* Nor can an unverified packet. */
  packet("X1PEER", "fff666", "", "forged edit", "aaa111", "", "", "unverified", "2026-09-04_10:06:00");
  CHECK(!cap_contains("forged edit"));
  /* An edit dated before the original is no edit. */
  packet("X1PEER", "ggg777", "", "from the past", "aaa111", "", "", "verified", "2026-09-04_09:00:00");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  { const char *m = find_msg("aaa111");
    CHECK(m && strstr(m, "the plan is at six") && !strstr(m, "\"edited\":true")); }
}

TEST(a_correction_that_arrives_first_waits_for_its_original) {
  fresh();
  cap_clear();
  dm("X1PEER", "bbb222", "meet at seven", 0, "aaa111", "", "verified", 1700000100);
  CHECK(cap_contains("meet at seven") && cap_contains("\"edited\":true"));   /* shown as what it is */
  cap_clear();
  dm("X1PEER", "aaa111", "meet at six", 0, "", "", "verified", 1700000000);
  { const char *m = cap_find("ui.convo.edit");
    CHECK(m && strstr(m, "\"mid\":\"aaa111\"") && strstr(m, "meet at seven")); }
  cap_clear();
  inbox_set("{\"command\":\"rooms_history\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"aaa111\"}");
  module_handle_event();
  { const char *m = cap_find("ui.convo.history");
    CHECK(m && strstr(m, "meet at six") && strstr(m, "meet at seven")); }
}

TEST(a_withdrawal_destroys_the_text_of_every_version) {
  fresh();
  dm("X1PEER", "aaa111", "a secret", 1, "", "", "verified", 1700000000);
  dm("X1PEER", "bbb222", "a different secret", 1, "aaa111", "", "verified", 1700000100);
  cap_clear();
  dm("X1PEER", "ddd444", "", 0, "", "aaa111", "verified", 1700000200);
  CHECK(removed("aaa111") && !cap_contains("\"deleted\":true"));
  /* Gone from the store too: opening draws nothing of it, no words. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(!find_msg("aaa111") && removed("aaa111") && !cap_contains("a secret"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_history\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"aaa111\"}");
  module_handle_event();
  CHECK(!cap_contains("a secret"));
  /* And it cannot be withdrawn: a later correction brings nothing back. */
  cap_clear();
  dm("X1PEER", "eee555", "back again", 0, "aaa111", "", "verified", 1700000300);
  CHECK(!cap_contains("back again\"") || removed("aaa111"));
}

TEST(a_withdrawal_must_be_verified_and_from_the_author) {
  fresh();
  packet("X1PEER", "aaa111", "", "stays", "", "", "", "verified", "2026-09-04_10:00:00");
  packet("X1EVIL", "ddd444", "", "", "", "message", "aaa111", "verified", "2026-09-04_10:05:00");
  packet("X1PEER", "ddd555", "", "", "", "message", "aaa111", "unverified", "2026-09-04_10:06:00");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  { const char *m = find_msg("aaa111");
    CHECK(m && strstr(m, "stays") && !strstr(m, "\"deleted\":true")); }
  packet("X1PEER", "ddd666", "", "", "", "message", "aaa111", "verified", "2026-09-04_10:07:00");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(!find_msg("aaa111") && removed("aaa111") && !cap_contains("stays"));
}

TEST(we_correct_and_withdraw_our_own_messages) {
  fresh();
  mock_edit_clear();
  mock_set_time(1700000000);
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"X1PEER\",\"rooms_input\":\"hello\"}");
  module_handle_event();
  mock_set_time(1700000060);   /* an edit is later than what it corrects */
  /* The mock names the message m00001's successor; read its id from the bubble. */
  const char *b = cap_find("ui.convo.msg");
  CHECK(b != 0);
  char mid[16] = ""; { const char *k = b ? strstr(b, "\"mid\":\"") : 0; if (k) { k += 7; int i = 0; while (*k && *k != '"' && i < 15) mid[i++] = *k++; mid[i] = 0; } }
  CHECK(mid[0]);
  cap_clear();
  char cmd[300];
  snprintf(cmd, sizeof(cmd), "{\"command\":\"rooms_edit\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"%s\",\"rooms_input\":\"hello there\"}", mid);
  inbox_set(cmd); module_handle_event();
  { char want[80]; snprintf(want, sizeof(want), "X1PEER|%s|hello there|1", mid);
    CHECK(strcmp(mock_edit_ask(), want) == 0); }   /* sealed, naming the ORIGINAL */
  { const char *m = cap_find("ui.convo.edit");
    CHECK(m && strstr(m, "hello there") && strstr(m, "\"edited\":true") && strstr(m, "\"enc\":true")); }
  cap_clear();
  snprintf(cmd, sizeof(cmd), "{\"command\":\"rooms_unsend\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"%s\"}", mid);
  inbox_set(cmd); module_handle_event();
  { char want[80]; snprintf(want, sizeof(want), "X1PEER|%s", mid);
    CHECK(strcmp(mock_withdraw_ask(), want) == 0); }
  CHECK(cap_contains("ui.convo.remove"));
}

TEST(somebody_elses_message_in_a_1to1_is_not_ours_to_correct) {
  fresh();
  mock_edit_clear();
  dm("X1PEER", "aaa111", "theirs", 0, "", "", "verified", 1700000000);
  cap_clear();
  inbox_set("{\"command\":\"rooms_edit\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"aaa111\",\"rooms_input\":\"mine now\"}");
  module_handle_event();
  CHECK(cap_contains("Only its author") && mock_edit_ask()[0] == 0);
  cap_clear();
  inbox_set("{\"command\":\"rooms_unsend\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"aaa111\"}");
  module_handle_event();
  CHECK(cap_contains("Only its author") && mock_withdraw_ask()[0] == 0);
}

TEST(a_group_post_is_corrected_with_a_wire_the_core_signs) {
  fresh();
  mock_set_groups("[{\"call\":\"X5GRPA\",\"nick\":\"grp\",\"role\":\"member\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  mock_clear_wire();
  mock_set_time(1700000000);
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#X5GRPA\",\"rooms_input\":\"original words\"}");
  module_handle_event();
  mock_set_time(1700000060);
  const char *b = cap_find("ui.convo.msg");
  char mid[16] = ""; { const char *k = b ? strstr(b, "\"mid\":\"") : 0; if (k) { k += 7; int i = 0; while (*k && *k != '"' && i < 15) mid[i++] = *k++; mid[i] = 0; } }
  CHECK(mid[0]);
  cap_clear(); mock_clear_wire();
  char cmd[300];
  snprintf(cmd, sizeof(cmd), "{\"command\":\"rooms_edit\",\"rooms_convo\":\"#X5GRPA\",\"rooms_mid\":\"%s\",\"rooms_input\":\"better words\"}", mid);
  inbox_set(cmd); module_handle_event();
  { const char *w = mock_last_wire();
    CHECK(w && wis(w, "d", "X5GRPA") && whas(w, "edit") && wis(w, "m", "better words"));
    CHECK(wis(w, "edit", mid)); }
  CHECK(cap_contains("better words") && cap_contains("\"edited\":true"));
  cap_clear(); mock_clear_wire();
  snprintf(cmd, sizeof(cmd), "{\"command\":\"rooms_unsend\",\"rooms_convo\":\"#X5GRPA\",\"rooms_mid\":\"%s\"}", mid);
  inbox_set(cmd); module_handle_event();
  { const char *w = mock_last_wire();
    CHECK(w && wis(w, "remove", "message") && whas(w, "r") && !whas(w, "m")); }
  CHECK(cap_contains("ui.convo.remove"));
  mock_set_groups("[]");
}

/* Let into a group: its history comes in as unread words, not as a notice
 * for each old post; what is said from then on is told, under the room's
 * name and not its id (Embaixada on a phone, 2026-12-23). */
TEST(a_group_joined_is_told_from_then_on) {
  fresh();
  mock_set_time(1788516000ULL);                          /* 2026-09-04 10:00 */
  mock_set_groups("[{\"call\":\"X5GRPA\",\"nick\":\"Economy\",\"role\":\"member\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  cap_clear();
  packet("X1PZ4Q", "old001", "X5GRPA", "said last week", "", "", "", "verified", "2026-08-28_10:00:00");
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  packet("X1PZ4Q", "new001", "X5GRPA", "said now", "", "", "", "verified", "2026-09-04_10:00:30");
  CHECK(cap_count("\"type\":\"notify\"") == 1);
  { const char *n = cap_find("\"type\":\"notify\"");
    CHECK(n && strstr(n, "Economy") && !strstr(n, "\"title\":\"#X5GRPA\"")); }
  mock_set_time(1700000000ULL);
  mock_set_groups("[]");
}

/* A link carried in bare from Telegram gets its card later (Embaixada was a
 * list of addresses, 2026-12-23): the gateway that runs the group says the
 * message again with it. Unsigned, as all another network's words are; not
 * "edited", for the author's words are as they were. */
static void carried_packet(const char *from, const char *id, const char *text,
                           const char *edit, const char *via, const char *ts) {
  char row[1600], ex[40] = "";
  if (edit[0]) snprintf(ex, sizeof(ex), ",[\"edit\",\"%s\"]", edit);
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"%s\",\"to\":\"X5GRPA\",\"carried\":\"telegram\",\"via\":\"%s\","
    "\"fields\":[[\"t\",\"message\"],[\"f\",\"%s\"],[\"ts\",\"%s\"]%s,[\"m\",\"%s\"]],"
    "\"forUs\":false,\"sealed\":false,\"scope\":\"global\",\"bearer\":\"rns\",\"sig\":\"unsigned\"}",
    id, from, via, from, ts, ex, text);
  event_push("xprs.message", row);
  module_handle_event();
}
#define CARD "https://a.example/x\xE2\x80\xA8\xE2\x80\xA8> Two held - Both of them."
TEST(a_link_from_telegram_gets_its_card_later) {
  fresh();
  mock_set_groups("[{\"call\":\"X5GRPA\",\"nick\":\"News\",\"role\":\"member\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  mock_set_roles("X1TEST=2,X2KARM=4,X1PZ4Q=2");
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}"); module_handle_event();
  carried_packet("TG1732480042", "aa1111", "https://a.example/x", "", "X2KARM,X3N5K5", "2026-09-04_10:00:00");
  /* A member who does not run the group changes nothing. */
  cap_clear();
  carried_packet("TG1732480042", "bb1111", CARD, "aa1111", "X1PZ4Q,X3N5K5", "2026-09-04_10:05:00");
  CHECK(!cap_contains("Two held"));
  /* The gateway does, in place, and nobody reads "edited". */
  cap_clear();
  carried_packet("TG1732480042", "cc1111", CARD, "aa1111", "X2KARM,X3N5K5", "2026-09-04_10:06:00");
  CHECK(cap_contains("Two held"));
  CHECK(!cap_contains("\"edited\":true"));
  CHECK(cap_count("ui.convo.msg") == 0);
  /* Other words are an edit, and say so. */
  cap_clear();
  carried_packet("TG1732480042", "dd1111", "something else", "aa1111", "X2KARM", "2026-09-04_10:07:00");
  CHECK(cap_contains("something else") && cap_contains("\"edited\":true"));
  /* The card before its message (a page that came first): nothing until the
   * message is here, then the message with it. */
  cap_clear();
  carried_packet("TG1732480042", "ab1111", CARD, "ab0000", "X2KARM", "2026-09-04_10:07:30");
  CHECK(!cap_contains("Two held"));
  carried_packet("TG1732480042", "ab0000", "https://a.example/x", "", "X2KARM,X3N5K5", "2026-09-04_09:00:00");
  CHECK(cap_contains("Two held"));
  CHECK(cap_count("ui.convo.msg") == 1);
  /* Whose account it is turned out to be another: handed over again, the
   * message names who it is now, and keeps its card. */
  carried_packet("X1WRNG", "ac0000", "https://a.example/x", "", "X2KARM", "2026-09-04_11:00:00");
  carried_packet("X1WRNG", "ac1111", CARD, "ac0000", "X2KARM", "2026-09-04_11:01:00");
  carried_packet("TG1732480042", "ac0000", "https://a.example/x", "", "X2KARM", "2026-09-04_11:00:00");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}"); module_handle_event();
  CHECK(!cap_contains("X1WRNG"));
  CHECK(cap_contains("ac0000") && cap_contains("Two held"));
  /* A message somebody signed is not a gateway's to change. */
  packet("X1PZ4Q", "ee1111", "X5GRPA", "my words", "", "", "", "verified", "2026-09-04_10:08:00");
  cap_clear();
  carried_packet("TG1732480042", "ff1111", "not my words", "ee1111", "X2KARM", "2026-09-04_10:09:00");
  CHECK(!cap_contains("not my words"));
  mock_set_roles("");
  mock_set_groups("[]");
}

/* A group of the person's own Telegram account that an X5 states reaches
 * the phone twice, from the account and from the group's gateway, and the
 * core says what it knows on the row (2026-12-24, the owner's phone and
 * Embaixada: their own words of three days before rang as somebody's news;
 * a link stayed without the card the gateway's copy has). */
static void marked_packet(const char *from, const char *id, const char *text,
                          const char *marks, const char *bearer, const char *ts) {
  char row[1600];
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"%s\",\"to\":\"X5GRPA\",\"carried\":\"telegram\",\"via\":\"X2KARM\","
    "\"fields\":[[\"t\",\"message\"],[\"f\",\"%s\"],[\"ts\",\"%s\"],[\"m\",\"%s\"]],"
    "\"forUs\":false,\"sealed\":false,\"scope\":\"global\",\"bearer\":\"%s\",\"sig\":\"unsigned\"%s}",
    id, from, from, ts, text, bearer, marks);
  event_push("xprs.message", row);
  module_handle_event();
}
TEST(my_own_words_from_telegram_in_a_group_ring_nothing) {
  fresh();
  mock_set_groups("[{\"call\":\"X5GRPA\",\"nick\":\"News\",\"role\":\"member\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  mock_set_roles("X1TEST=2,X2KARM=4");
  cap_clear();
  /* Somebody else, now: it rings (so the checks below mean something). */
  marked_packet("TG1732480042", "ba0001", "hello all", "", "rns", "2023-11-14_22:13:20");
  CHECK(cap_count("\"type\":\"notify\"") == 1);
  cap_clear();
  /* The person's own words, written on Telegram: theirs, no ring. */
  marked_packet("TG980000001", "ba0002", "It is a bridge", ",\"own\":true", "rns", "2023-11-14_22:13:21");
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  /* Said earlier, fetched now: no ring either, whoever wrote it. */
  marked_packet("TG1732480042", "ba0003", "said before", ",\"history\":true", "telegram", "2023-11-14_22:13:22");
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}"); module_handle_event();
  CHECK(cap_contains("It is a bridge") && cap_contains("said before"));
  { const char *b = cap_find("ba0002"); CHECK(b && strstr(b, "\"dir\":\"out\"")); }
  { const char *b = cap_find("ba0003"); CHECK(b && strstr(b, "\"dir\":\"in\"")); }
  mock_set_roles("");
  mock_set_groups("[]");
}
/* A notification link, or any door, naming something no conversation can be
 * with: the host has turned to it already, so it is told to leave, and no
 * room is made. A callsign nobody heard of is still a conversation. */
TEST(a_conversation_that_is_no_address_is_refused_not_left_empty) {
  fresh();
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"%ZZ\"}"); module_handle_event();
  { const char *b = cap_find("ui.convo.remove"); CHECK(b && strstr(b, "\"id\":\"%ZZ\"") && !strstr(b, "\"key\"")); }
  CHECK(!room_known("%ZZ"));
  CHECK(!cap_contains("ui.convo.upsert"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1NEWB\"}"); module_handle_event();
  CHECK(!cap_contains("ui.convo.remove"));
  CHECK(room_known("X1NEWB"));
}
/* A folder found after its words reached this station: its room is made
 * and takes them in from what the core keeps (group_refill). They were said
 * before, whether or not that room is the one on screen: nothing rings. */
static void sql_top(const char *what, unsigned long n) {
  printf("  %s: %lu statements\n", what, n);
  int used[600] = {0};
  for (int i = 0; i < g_nsql; i += 1) {
    if (used[i]) continue;
    int c = 0;
    for (int j = i; j < g_nsql; j += 1) if (!strcmp(g_sqls[i].sql, g_sqls[j].sql)) { used[j] = 1; c += 1; }
    if (c >= 4) printf("    %3d x %.110s\n", c, g_sqls[i].sql);
  }
}
/* Every change to any group is announced with the whole list (core.groups).
 * A group of twenty-one folders cost two hundred statements per announcement,
 * several a second while its traffic came in: 79,000 a minute on TANK2, the
 * screen held up to 0.6 s at a time (2026-12-24). */
TEST(a_groups_change_looks_after_only_the_groups_that_changed) {
  fresh();
  mock_set_roles("X1TEST=2,X2KARM=4");
  static char g[8000]; int n = 0;
  n += snprintf(g + n, sizeof(g) - n, "[{\"call\":\"X5GRPA\",\"nick\":\"Embassy\",\"role\":\"member\"}");
  for (int i = 0; i < 21; i += 1)
    n += snprintf(g + n, sizeof(g) - n, ",{\"call\":\"X5F%03d\",\"nick\":\"Folder %d\",\"role\":\"member\",\"parent\":\"X5GRPA\"}", i, i);
  snprintf(g + n, sizeof(g) - n, "]");
  mock_set_groups(g);
  event_push("core.groups", "{}"); module_handle_event();
  for (int i = 0; i < 40; i += 1) {
    char id[16], t[32]; snprintf(id, sizeof(id), "ea%04d", i); snprintf(t, sizeof(t), "word %d", i);
    marked_packet("TG1732480042", id, t, "", "rns", "2023-11-14_22:13:20");
  }
  cap_clear();
  g_nsql = 0; db_on_sql = sql_seen;
  unsigned long c0 = db_calls();
  event_push("core.groups", "{}"); module_handle_event();
  unsigned long same = db_calls() - c0;
  sql_top("a groups change, nothing new", same);
  CHECK(same <= 2);
  /* One folder renamed: that folder's room, not the other twenty-one. */
  { char *at = strstr(g, "Folder 7\""); CHECK(at != 0); if (at) memcpy(at, "Travel 7", 8); }
  mock_set_groups(g);
  g_nsql = 0; c0 = db_calls();
  event_push("core.groups", "{}"); module_handle_event();
  unsigned long one = db_calls() - c0;
  sql_top("a groups change, one folder renamed", one);
  CHECK(one >= 1 && one <= 16);
  CHECK(cap_contains("Travel 7"));
  g_nsql = 0; c0 = db_calls();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}"); module_handle_event();
  sql_top("open a group room", db_calls() - c0);
  g_nsql = 0; c0 = db_calls();
  marked_packet("TG1732480042", "eb0001", "a new word", "", "rns", "2023-11-14_22:14:20");
  sql_top("one message arrives", db_calls() - c0);
  printf("  outbox messages after all three: %d\n", cap_n());
  db_on_sql = 0;
  mock_set_roles(""); mock_set_groups("[]");
}
TEST(a_folder_found_later_takes_its_old_words_in_without_ringing) {
  fresh();
  mock_set_roles("X1TEST=2,X2KARM=4");
  mock_set_history(
    "[{\"ts\":1700000100,\"bearer\":\"rns\",\"from\":\"TG1732480042\",\"to\":\"X5FOLD\",\"type\":\"message\",\"id\":\"fa0001\",\"own\":false,\"sig\":\"unsigned\",\"carried\":\"telegram\",\"via\":\"X2KARM\",\"wire\":\"t:message f:TG1732480042 d:X5FOLD ts:2023-11-14_22:15:00 zmid:1-2 m:said days ago via:X2KARM\"}]");
  cap_clear();
  mock_set_groups("[{\"call\":\"X5GRPA\",\"nick\":\"News\",\"role\":\"member\"},"
                  "{\"call\":\"X5FOLD\",\"nick\":\"Memes\",\"role\":\"member\",\"parent\":\"X5GRPA\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  CHECK(room_known("#X5FOLD"));
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5FOLD\"}"); module_handle_event();
  CHECK(cap_contains("said days ago"));
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  mock_set_history("[]");
  mock_set_roles("");
  mock_set_groups("[]");
}
TEST(the_gateway_copy_with_the_card_takes_the_place_of_mine) {
  fresh();
  mock_set_groups("[{\"call\":\"X5GRPA\",\"nick\":\"News\",\"role\":\"member\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  mock_set_roles("X1TEST=2,X2KARM=4");
  marked_packet("TG1732480042", "ca0001", "https://a.example/x", "", "telegram", "2023-11-14_22:13:20");
  cap_clear();
  marked_packet("TG1732480042", "ca0002", CARD, ",\"replaces\":\"ca0001\"", "rns", "2023-11-14_22:13:20");
  CHECK(cap_count("\"type\":\"notify\"") == 0);          /* the same message */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}"); module_handle_event();
  CHECK(cap_contains("Two held"));
  CHECK(cap_contains("ca0002") && !cap_contains("ca0001"));
  CHECK(cap_count("ui.convo.msg") == 1);
  /* The gateway's copy first, mine read back from the archive after. */
  marked_packet("TG1732480042", "da0002", "second", ",\"replaces\":\"da0001\"", "rns", "2023-11-14_22:14:20");
  marked_packet("TG1732480042", "da0001", "second", ",\"history\":true", "telegram", "2023-11-14_22:14:20");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}"); module_handle_event();
  CHECK(cap_contains("da0002") && !cap_contains("da0001"));
  mock_set_roles("");
  mock_set_groups("[]");
}

/* 10.4.1: a moderator or the admin acting on somebody else's post. */
static void moderated_group(int my_role) {
  fresh();
  mock_set_groups("[{\"call\":\"X5GRPA\",\"nick\":\"grp\",\"role\":\"member\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  char roles[120];
  snprintf(roles, sizeof(roles), "X1TEST=%d,X1PZ4Q=2,X32DVA=3,X1MODB=3,X5GRPA=4", my_role);
  mock_set_roles(roles);
  mock_set_moderation("[]");
  mock_edit_clear();
  packet("X1PZ4Q", "ppp111", "X5GRPA", "call me on 912 345 678", "", "", "", "verified", "2026-09-04_10:00:00");
  packet("X1MODB", "ppp222", "X5GRPA", "a moderator speaking", "", "", "", "verified", "2026-09-04_10:01:00");
}

TEST(a_moderators_edit_replaces_the_text_and_says_who) {
  moderated_group(2);   /* we are an ordinary member */
  mock_set_moderation("[{\"id\":\"mod001\",\"kind\":\"edit\",\"target\":\"ppp111\",\"signer\":\"X32DVA\",\"srole\":\"mod\",\"ts\":1788516000,\"text\":\"[number removed by a moderator]\"}]");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}");
  module_handle_event();
  { /* the post as it stands, edited by the moderator */
    int found = 0;
    for (int i = 0; i < cap_n(); i++) { const char *m = cap_nth(i);
      if (strstr(m, "ui.convo.msg") && strstr(m, "\"mid\":\"ppp111\"")) {
        found = 1;
        CHECK(strstr(m, "number removed") && strstr(m, "\"edited\":true") && strstr(m, "\"by\":\"X32DVA\"")); } }
    CHECK(found); }
  /* An ordinary member is told earlier versions were removed, not shown them. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_history\",\"rooms_convo\":\"#X5GRPA\",\"rooms_mid\":\"ppp111\"}");
  module_handle_event();
  { const char *m = cap_find("ui.convo.history");
    CHECK(m && strstr(m, "removed by a moderator") && !strstr(m, "912 345 678")); }
  /* A moderator reads the whole record. */
  moderated_group(3);
  mock_set_moderation("[{\"id\":\"mod001\",\"kind\":\"edit\",\"target\":\"ppp111\",\"signer\":\"X32DVA\",\"srole\":\"mod\",\"ts\":1788516000,\"text\":\"[number removed by a moderator]\"}]");
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}");
  module_handle_event();
  cap_clear();
  inbox_set("{\"command\":\"rooms_history\",\"rooms_convo\":\"#X5GRPA\",\"rooms_mid\":\"ppp111\"}");
  module_handle_event();
  { const char *m = cap_find("ui.convo.history");
    CHECK(m && strstr(m, "912 345 678") && strstr(m, "number removed")); }
  mock_set_groups("[]");
}

/* 10.10.3: Regional and Global are moderated by the keys published at
 * xprs.dev. The core judges; the wapp shows what was removed, and offers
 * Delete on other people's messages to a listed moderator. */
static int row_says(const char *room, const char *what) {
  char want[40]; snprintf(want, sizeof(want), "\"id\":\"%s\"", room);
  for (int i = 0; i < cap_n(); i++) { const char *m = cap_nth(i);
    if (strstr(m, "ui.convo.upsert") && strstr(m, want) && strstr(m, what)) return 1; }
  return 0;
}
static int bubble_deleted(const char *mid) { return removed(mid); }
TEST(a_public_rooms_moderator_removes_and_everybody_sees_it_go) {
  fresh();
  mock_public_reset(0);
  mock_edit_clear();
  local_packet("X1PEER", "pub111", "buy my coins", "regional");
  local_packet("X1PEER", "pub222", "more coins", "global");
  local_packet("X1PEER", "pub333", "coins here too", "local");
  /* Not listed: no authority is offered, and the core refuses the act. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#REGIONAL\"}");
  module_handle_event();
  CHECK(!row_says("#REGIONAL", "\"mod\""));
  inbox_set("{\"command\":\"rooms_unsend\",\"rooms_convo\":\"#REGIONAL\",\"rooms_mid\":\"pub111\"}");
  module_handle_event();
  CHECK(strstr(mock_moderate_ask(), "*|pub111||2") != 0);
  CHECK(!bubble_deleted("pub111"));
  /* A listed moderator elsewhere removes it: the core says so, the bubble goes. */
  mock_public_removed("pub111");
  cap_clear();
  event_push("core.moderation", "{}"); module_handle_event();
  CHECK(bubble_deleted("pub111"));
  /* And it stays gone when the room is opened again. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#REGIONAL\"}");
  module_handle_event();
  CHECK(bubble_deleted("pub111"));
  /* Our key is put on the list: Delete is offered, removal only. */
  mock_public_reset(1);
  mock_public_removed("pub111");
  cap_clear();
  event_push("core.moderation", "{}"); module_handle_event();
  CHECK(row_says("#REGIONAL", "\"mod\":\"remove\""));
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#GLOBAL\"}");
  module_handle_event();
  CHECK(row_says("#GLOBAL", "\"mod\":\"remove\""));
  mock_edit_clear();
  cap_clear();
  inbox_set("{\"command\":\"rooms_unsend\",\"rooms_convo\":\"#GLOBAL\",\"rooms_mid\":\"pub222\"}");
  module_handle_event();
  CHECK(strstr(mock_moderate_ask(), "*|pub222||2") != 0);
  CHECK(bubble_deleted("pub222"));
  /* Correcting somebody else's words there is nobody's. */
  mock_edit_clear();
  inbox_set("{\"command\":\"rooms_edit\",\"rooms_convo\":\"#GLOBAL\",\"rooms_mid\":\"pub222\",\"rooms_input\":\"nicer words\"}");
  module_handle_event();
  CHECK(!mock_moderate_ask()[0]);
  /* The Local room is its station's: no authority there, and nothing asked. */
  cap_clear();
  mock_edit_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(!row_says("#LOCAL", "\"mod\""));
  inbox_set("{\"command\":\"rooms_unsend\",\"rooms_convo\":\"#LOCAL\",\"rooms_mid\":\"pub333\"}");
  module_handle_event();
  CHECK(!mock_moderate_ask()[0] && !bubble_deleted("pub333"));
  mock_public_reset(0);
}

/* 10.10.4: an open group is made by using it; its moderators are the public
 * rooms' and whoever a moderator of it appointed. The core keeps the record;
 * the wapp opens the group, shows what was removed, offers Delete to a
 * moderator, and looks after the list of moderators. */
static void group_packet(const char *from, const char *id, const char *group, const char *text) {
  packet(from, id, group, text, "", "", "", "verified", "2026-11-28_10:00:00");
}
static const char *prompt_with(const char *idpre) {
  for (int i = cap_n() - 1; i >= 0; i--) { const char *m = cap_nth(i);
    if (strstr(m, "ui.prompt") && strstr(m, idpre)) return m; }
  return 0;
}
TEST(a_group_is_one_room_in_any_case_and_its_link_is_xprs_dev_name) {
  fresh();
  mock_og_reset(0);
  inbox_set("{\"command\":\"rooms_newgroup\"}");
  module_handle_event();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgkind:\",\"prompt_value\":\"open\"}");
  module_handle_event();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ognew:\",\"prompt_input\":\"PortuGal\"}");
  module_handle_event();
  CHECK(room_known("#PORTUGAL"));
  /* A link or a host that names it in another case opens the same room. */
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#portugal\"}");
  module_handle_event();
  CHECK(!room_known("#portugal"));
  CHECK(room_known("#PORTUGAL"));
  /* Its link: the short xprs.dev/<name>, no /in/ and no /g/. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_share\",\"rooms_convo\":\"#PORTUGAL\"}");
  module_handle_event();
  { const char *m = prompt_with("xgshare:");
    CHECK(m && strstr(m, "https://xprs.dev/portugal") && !strstr(m, "/in/")); }
  /* A group named like a page of the site (xprs.dev/server) keeps /in/. */
  inbox_set("{\"command\":\"rooms_newgroup\"}");
  module_handle_event();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgkind:\",\"prompt_value\":\"open\"}");
  module_handle_event();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ognew:\",\"prompt_input\":\"Server\"}");
  module_handle_event();
  cap_clear();
  inbox_set("{\"command\":\"rooms_share\",\"rooms_convo\":\"#SERVER\"}");
  module_handle_event();
  { const char *m = prompt_with("xgshare:");
    CHECK(m && strstr(m, "https://xprs.dev/in/server")); }
}

/* ONE DOOR, every room kind (hal_xprs_post). A like and a reply are asked
 * for the same way in Local, Regional, Global, an open group, a closed group
 * and a 1:1, and only WHERE differs. The open group had no copy of its own
 * once, and its likes went on the air as the words "+like:<id>". */
static void open_lisboa(void) {
  inbox_set("{\"command\":\"rooms_newgroup\"}");
  module_handle_event();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgkind:\",\"prompt_value\":\"open\"}");
  module_handle_event();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ognew:\",\"prompt_input\":\"lisboa\"}");
  module_handle_event();
}
const char* mock_last_post(void);
TEST(a_like_and_a_reply_are_asked_for_one_way_in_every_room) {
  fresh();
  mock_og_reset(0);
  member_of("X5ROOM");
  open_lisboa();
  static const char *rooms[] = { "#LOCAL", "#REGIONAL", "#GLOBAL", "#LISBOA", "#X5ROOM", "X1PEER" };
  static const char *where[] = { "\"scope\":\"local\"", "\"scope\":\"regional\"", "\"scope\":\"global\"",
                                 "\"to\":\"LISBOA\"", "\"to\":\"X5ROOM\"", "\"to\":\"X1PEER\"" };
  for (int i = 0; i < 6; i++) {
    char c[400];
    cap_clear();
    snprintf(c, sizeof c, "{\"command\":\"rooms_like\",\"rooms_convo\":\"%s\",\"rooms_mid\":\"abc123\",\"rooms_on\":\"1\"}", rooms[i]);
    inbox_set(c); module_handle_event();
    const char *j = mock_last_post();
    CHECK(strstr(j, where[i]) && strstr(j, "\"react\":\"like\"") && strstr(j, "\"r\":\"abc123\""));
    CHECK(!strstr(j, "\"text\""));                /* a like has no words */
    CHECK(cap_contains("ui.convo.react"));        /* our own heart, at once */
    CHECK(cap_count("ui.convo.msg") == 0);        /* never a bubble */
    cap_clear();
    snprintf(c, sizeof c, "{\"command\":\"rooms_send\",\"rooms_convo\":\"%s\",\"rooms_parent\":\"abc123\",\"rooms_input\":\"see you there\"}", rooms[i]);
    inbox_set(c); module_handle_event();
    j = mock_last_post();
    CHECK(strstr(j, where[i]) && strstr(j, "\"r\":\"abc123\"") && strstr(j, "\"text\":\"see you there\""));
    CHECK(!strstr(j, "+abc123"));                 /* the parent is never words */
  }
  /* The open group's like, as the core composes it: a t:reaction to the
   * group's name, no words. */
  inbox_set("{\"command\":\"rooms_like\",\"rooms_convo\":\"#LISBOA\",\"rooms_mid\":\"abc123\",\"rooms_on\":\"0\"}");
  module_handle_event();
  const char *w = mock_last_wire();
  CHECK(wis(w, "t", "reaction") && wis(w, "d", "LISBOA") && wis(w, "remove", "like") && wis(w, "r", "abc123"));
  CHECK(!whas(w, "m"));
}

/* A like from anywhere -- the web page, another phone -- in an open group
 * counts on the post. Reactions were routed apart from messages and the open
 * group was not among their rooms. */
TEST(a_like_in_an_open_group_counts_wherever_it_came_from) {
  fresh();
  mock_og_reset(0);
  open_lisboa();
  cap_clear();
  event_push("xprs.reaction",
    "{\"id\":\"rx09\",\"type\":\"reaction\",\"from\":\"X1PEER\",\"to\":\"LISBOA\",\"fields\":[[\"t\",\"reaction\"],[\"f\",\"X1PEER\"],[\"d\",\"LISBOA\"],[\"r\",\"def456\"],[\"add\",\"like\"]],\"sealed\":false,\"bearer\":\"lan\",\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(cap_contains("ui.convo.react") && cap_contains("#LISBOA") && cap_contains("def456"));
}

/* Nothing in this wapp composes a packet that says something: that is the
 * core's, through hal_xprs_post. A copy per room kind is how one kind went
 * without, and this fails the day another appears. */
static int src_has(const char *file, const char *needle) {
  char path[600]; snprintf(path, sizeof path, "%s", __FILE__);
  char *cut = strstr(path, "tests/native/test_room.c");
  if (!cut) return -1;
  snprintf(cut, sizeof path - (size_t)(cut - path), "%s", file);
  FILE *f = fopen(path, "r"); if (!f) return -1;
  static char buf[400000]; size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = 0;
  return strstr(buf, needle) != 0;
}
TEST(no_wapp_source_composes_a_message_or_a_reaction) {
  static const char *files[] = { "main.c", "room.c", "db.c", "thread.c", "xprs.c", 0 };
  /* As code writes them: a literal ending where a field would follow. */
  static const char *forms[] = { "\"t:reaction f:", "\"t:message f:", "\" add:like", "\" remove:like",
                                 "\"+like:\"", "\"+unlike:\"", "hal_xprs_message(", "hal_xprs_broadcast(",
                                 "hal_xprs_edit(", "hal_xprs_withdraw(", "hal_xprs_redact(", 0 };
  for (int i = 0; files[i]; i++)
    for (int k = 0; forms[k]; k++) {
      int has = src_has(files[i], forms[k]);
      CHECK(has == 0);
      if (has) printf("  %s composes %s\n", files[i], forms[k]);
    }
}

/* 7.3, 7.5.3: an open group is named in any script, and the group is the
 * name in uppercase: `русский` and `#РУССКИЙ` are one room. */
TEST(an_open_group_is_named_in_any_script) {
  char u[64];
  wu_upper("русский ελλάδα ﬀ ñandú ı", u, sizeof(u));
  CHECK(strcmp(u, "РУССКИЙ ΕΛΛΆΔΑ ﬀ ÑANDÚ I") == 0);
  CHECK(wu_group_name("#русский", u, sizeof(u)) && strcmp(u, "РУССКИЙ") == 0);
  CHECK(wu_group_name("東京", u, sizeof(u)) && strcmp(u, "東京") == 0);
  CHECK(wu_group_name("ДДДДДДДДДДДДДДДД", u, sizeof(u)));           /* 16, 32 bytes */
  CHECK(!wu_group_name("ДДДДДДДДДДДДДДДДД", u, sizeof(u)));          /* 17 */
  CHECK(!wu_group_name("東京東京東京東京東京東", u, sizeof(u)));      /* 33 bytes */
  CHECK(!wu_group_name("привет!", u, sizeof(u)));
  CHECK(!wu_group_name("😀", u, sizeof(u)));
  CHECK(!wu_group_name("-рус", u, sizeof(u)));

  fresh();
  mock_og_reset(0);
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ognew:\",\"prompt_input\":\"русский\"}");
  module_handle_event();
  CHECK(room_known("#РУССКИЙ"));
  CHECK(strstr(mock_follow(), "РУССКИЙ:1") != 0);
  CHECK(room_shares("#РУССКИЙ"));
  /* Heard, written uppercase as the wire has it, or lowercase by an older
   * client: the same room. */
  group_packet("X1PEER", "ru1111", "РУССКИЙ", "привет всем");
  group_packet("X1PEER", "ru2222", "русский", "ещё раз");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#РУССКИЙ\"}");
  module_handle_event();
  CHECK(cap_contains("привет всем") && cap_contains("ещё раз"));
  /* Posting to it addresses the group by its name. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#РУССКИЙ\",\"rooms_input\":\"здравствуйте\"}");
  module_handle_event();
  CHECK(strstr(mock_last_post(), "РУССКИЙ") != 0);
}

TEST(an_open_group_is_made_by_naming_it_and_looks_after_itself) {
  fresh();
  mock_og_reset(0);
  mock_edit_clear();
  /* "New group" asks which kind; an open one needs only a name. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_newgroup\"}");
  module_handle_event();
  { const char *m = prompt_with("xgkind:"); CHECK(m && strstr(m, "\"value\":\"open\"") && strstr(m, "\"value\":\"members\"")); }
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgkind:\",\"prompt_value\":\"open\"}");
  module_handle_event();
  CHECK(prompt_with("ognew:") != 0);
  /* A name that is not one is refused, and nothing opens. */
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ognew:\",\"prompt_input\":\"bad name!\"}");
  module_handle_event();
  CHECK(!room_known("#BADNAME!"));
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ognew:\",\"prompt_input\":\"#lisboa\"}");
  module_handle_event();
  CHECK(room_known("#LISBOA"));
  CHECK(strstr(mock_follow(), "LISBOA:1") != 0);

  group_packet("X1PEER", "og1111", "LISBOA", "buy my coins");
  group_packet("X1PEER", "og2222", "LISBOA", "more coins");
  /* Nobody here: no Delete offered, and the core refuses the act. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LISBOA\"}");
  module_handle_event();
  CHECK(!row_says("#LISBOA", "\"mod\""));
  inbox_set("{\"command\":\"rooms_unsend\",\"rooms_convo\":\"#LISBOA\",\"rooms_mid\":\"og1111\"}");
  module_handle_event();
  CHECK(strstr(mock_moderate_ask(), "LISBOA|og1111||2") != 0);
  CHECK(!bubble_deleted("og1111"));
  /* A moderator elsewhere removes it: the core says so, the bubble goes. */
  mock_og_removed("og1111");
  cap_clear();
  event_push("core.moderation", "{}"); module_handle_event();
  CHECK(bubble_deleted("og1111"));

  /* We are made a moderator of this group: Delete, and only Delete. */
  mock_og_self(3);
  cap_clear();
  event_push("core.moderation", "{}"); module_handle_event();
  CHECK(row_says("#LISBOA", "\"mod\":\"remove\""));
  cap_clear();
  inbox_set("{\"command\":\"rooms_unsend\",\"rooms_convo\":\"#LISBOA\",\"rooms_mid\":\"og2222\"}");
  module_handle_event();
  CHECK(bubble_deleted("og2222"));

  /* The members button shows who looks after the group, and lets a
   * moderator add one. */
  mock_og_mod("X1ZOEE", "*");
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#LISBOA\"}");
  module_handle_event();
  { const char *m = prompt_with("ogm:#LISBOA");
    CHECK(m && strstr(m, "X1ZOEE") && strstr(m, "\"value\":\"add\""));
    /* Not of our line: no chip to dismiss her. */
    CHECK(m && !strstr(m, "\"value\":\"d:X1ZOEE\"")); }
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ogm:#LISBOA\",\"prompt_value\":\"add\"}");
  module_handle_event();
  CHECK(prompt_with("oga:#LISBOA") != 0);
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"oga:#LISBOA\",\"prompt_input\":\"x1anna\"}");
  module_handle_event();
  CHECK(mock_og_is_mod("X1ANNA"));
  /* Anna, whom we appointed, appointed Bobb: both are of our line. */
  mock_og_mod("X1BOBB", "X1ANNA");
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#LISBOA\"}");
  module_handle_event();
  { const char *m = prompt_with("ogm:#LISBOA");
    CHECK(m && strstr(m, "\"value\":\"d:X1ANNA\"") && strstr(m, "\"value\":\"d:X1BOBB\"")); }
  /* Dismissing Anna is asked once more, takes Bobb with her, and Bobb (not
   * Anna, not Zoee) is written to. */
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ogm:#LISBOA\",\"prompt_value\":\"d:X1ANNA\"}");
  module_handle_event();
  CHECK(prompt_with("ogd:#LISBOA|X1ANNA") != 0);
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ogd:#LISBOA|X1ANNA\",\"prompt_value\":\"no\"}");
  module_handle_event();
  CHECK(mock_og_is_mod("X1ANNA"));
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ogd:#LISBOA|X1ANNA\",\"prompt_value\":\"yes\"}");
  module_handle_event();
  CHECK(!mock_og_is_mod("X1ANNA") && !mock_og_is_mod("X1BOBB") && mock_og_is_mod("X1ZOEE"));
  CHECK(mock_og_notes() == 1 && mock_og_noted("X1BOBB"));

  /* A moderator of the public rooms dismisses anybody. */
  mock_og_self(4);
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#LISBOA\"}");
  module_handle_event();
  { const char *m = prompt_with("ogm:#LISBOA"); CHECK(m && strstr(m, "\"value\":\"d:X1ZOEE\"")); }
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"ogd:#LISBOA|X1ZOEE\",\"prompt_value\":\"yes\"}");
  module_handle_event();
  CHECK(!mock_og_is_mod("X1ZOEE"));

  /* The other kind of group is still one tap away. */
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgkind:\",\"prompt_value\":\"members\"}");
  module_handle_event();
  CHECK(prompt_with("xgnew:") != 0);
  mock_og_reset(0);
}

TEST(moderation_is_final_for_the_author_and_ranked) {
  moderated_group(2);
  /* The author tries to put the number back after the moderator edited it. */
  mock_set_moderation("[{\"id\":\"mod001\",\"kind\":\"edit\",\"target\":\"ppp111\",\"signer\":\"X32DVA\",\"srole\":\"mod\",\"ts\":1788516000,\"text\":\"[removed]\"}]");
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}");
  module_handle_event();
  packet("X1PZ4Q", "ppp333", "X5GRPA", "call me on 912 345 678 again", "ppp111", "", "", "verified", "2026-09-04_11:00:00");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}");
  module_handle_event();
  { int ok = 0;
    for (int i = 0; i < cap_n(); i++) { const char *m = cap_nth(i);
      if (strstr(m, "ui.convo.msg") && strstr(m, "\"mid\":\"ppp111\"")) ok = strstr(m, "[removed]") && !strstr(m, "again"); }
    CHECK(ok); }
  /* A moderator cannot act on another moderator's post. */
  mock_set_moderation("[{\"id\":\"mod002\",\"kind\":\"remove\",\"target\":\"ppp222\",\"signer\":\"X32DVA\",\"srole\":\"mod\",\"ts\":1788516100,\"text\":\"\"}]");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}");
  module_handle_event();
  { int ok = 0;
    for (int i = 0; i < cap_n(); i++) { const char *m = cap_nth(i);
      if (strstr(m, "ui.convo.msg") && strstr(m, "\"mid\":\"ppp222\"")) ok = strstr(m, "a moderator speaking") && !strstr(m, "\"deleted\":true"); }
    CHECK(ok); }
  /* The admin can. */
  mock_set_moderation("[{\"id\":\"mod003\",\"kind\":\"remove\",\"target\":\"ppp222\",\"signer\":\"X5GRPA\",\"srole\":\"admin\",\"ts\":1788516200,\"text\":\"\"}]");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}");
  module_handle_event();
  { int ok = 0;
    for (int i = 0; i < cap_n(); i++) { const char *m = cap_nth(i);
      (void)m; }
    ok = removed("ppp222") && !cap_contains("a moderator speaking");
    CHECK(ok); }
  mock_set_groups("[]");
}

TEST(a_voided_moderator_edit_brings_the_original_back_but_a_removal_stays_gone) {
  moderated_group(2);
  mock_set_moderation("[{\"id\":\"mod001\",\"kind\":\"edit\",\"target\":\"ppp111\",\"signer\":\"X32DVA\",\"srole\":\"mod\",\"ts\":1788516000,\"text\":\"[removed]\"},"
                      "{\"id\":\"mod002\",\"kind\":\"remove\",\"target\":\"ppp222\",\"signer\":\"X5GRPA\",\"srole\":\"admin\",\"ts\":1788516100,\"text\":\"\"}]");
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}");
  module_handle_event();
  /* The admin voids the moderator: the core stops reporting the edit. */
  mock_set_moderation("[{\"id\":\"mod002\",\"kind\":\"remove\",\"target\":\"ppp222\",\"signer\":\"X5GRPA\",\"srole\":\"admin\",\"ts\":1788516100,\"text\":\"\"}]");
  cap_clear();
  event_push("core.groups", "{}");
  module_handle_event();
  { int back = 0;
    for (int i = 0; i < cap_n(); i++) { const char *m = cap_nth(i);
      if (strstr(m, "ui.convo.edit") && strstr(m, "\"mid\":\"ppp111\"")) back = strstr(m, "912 345 678") && !strstr(m, "\"edited\":true"); }
    CHECK(back); }
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}");
  module_handle_event();
  CHECK(cap_contains("ui.convo.remove"));
  mock_set_groups("[]");
}

TEST(a_moderator_acts_through_the_core_and_a_member_cannot) {
  moderated_group(3);   /* we are a moderator */
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}");
  module_handle_event();
  CHECK(cap_contains("\"mod\":true"));
  cap_clear(); mock_edit_clear();
  inbox_set("{\"command\":\"rooms_edit\",\"rooms_convo\":\"#X5GRPA\",\"rooms_mid\":\"ppp111\",\"rooms_input\":\"[removed]\"}");
  module_handle_event();
  CHECK(strcmp(mock_moderate_ask(), "X5GRPA|ppp111|[removed]|1") == 0);
  cap_clear(); mock_edit_clear();
  inbox_set("{\"command\":\"rooms_unsend\",\"rooms_convo\":\"#X5GRPA\",\"rooms_mid\":\"ppp111\"}");
  module_handle_event();
  CHECK(strcmp(mock_moderate_ask(), "X5GRPA|ppp111||2") == 0);
  /* Not on another moderator's post: the same rank. */
  cap_clear(); mock_edit_clear();
  inbox_set("{\"command\":\"rooms_edit\",\"rooms_convo\":\"#X5GRPA\",\"rooms_mid\":\"ppp222\",\"rooms_input\":\"x\"}");
  module_handle_event();
  CHECK(cap_contains("cannot edit that message") && mock_moderate_ask()[0] == 0);
  /* A member is offered nothing and refused. */
  moderated_group(2);
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5GRPA\"}");
  module_handle_event();
  CHECK(!cap_contains("\"mod\":true"));
  cap_clear(); mock_edit_clear();
  inbox_set("{\"command\":\"rooms_edit\",\"rooms_convo\":\"#X5GRPA\",\"rooms_mid\":\"ppp111\",\"rooms_input\":\"x\"}");
  module_handle_event();
  CHECK(cap_contains("cannot edit that message") && mock_moderate_ask()[0] == 0);
  mock_set_groups("[]");
}


TEST(a_withdrawn_message_leaves_its_words_nowhere_not_even_in_the_list_preview) {
  fresh();
  dm("X1PEER", "aaa111", "my bank pin is 4321", 1, "", "", "verified", 1700000000);
  /* The list preview quotes the last message (theirs alone: the room is them). */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(cap_contains("\"subtitle\":\"my bank pin is 4321\""));
  /* A correction updates the preview to the words that stand. */
  cap_clear();
  dm("X1PEER", "bbb222", "my pin is a secret", 1, "aaa111", "", "verified", 1700000100);
  { const char *last = 0;
    for (int i = cap_n() - 1; i >= 0 && !last; i--)
      if (strstr(cap_nth(i), "ui.convo.upsert") && strstr(cap_nth(i), "\"id\":\"X1PEER\"")) last = cap_nth(i);
    CHECK(last && strstr(last, "my pin is a secret") && !strstr(last, "4321")); }
  /* A withdrawal takes the preview with it, whichever wording it held. */
  cap_clear();
  dm("X1PEER", "ccc333", "", 0, "", "aaa111", "verified", 1700000200);
  { const char *last = 0;
    for (int i = cap_n() - 1; i >= 0 && !last; i--)
      if (strstr(cap_nth(i), "ui.convo.upsert") && strstr(cap_nth(i), "\"id\":\"X1PEER\"")) last = cap_nth(i);
    CHECK(last && !strstr(last, "pin") && !strstr(last, "4321") && strstr(last, "\"subtitle\":\"\"")); }
  /* And not from the store either: nothing but the fact it was withdrawn. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_history\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"aaa111\"}");
  module_handle_event();
  CHECK(!cap_contains("4321") && !cap_contains("secret"));
}
/* XPRS.md 3.2 and 9.11.5: a Meshtastic node is a room like any other, is
 * never sealed to, and the person is told once that the words cross a public
 * channel. The verdicts are the core's (the mock mirrors them). */
TEST(a_meshtastic_contact_is_a_room_never_sealed_and_says_so_once) {
  fresh();
  CHECK(room_renderable("MTA1B2C3D4"));
  /* A 1:1 is sealed from its first message, with nothing to switch on. */
  CHECK(room_is_private("MTA1B2C3D4"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"MTA1B2C3D4\",\"rooms_input\":\"sealed?\"}");
  module_handle_event();
  CHECK(!cap_contains("\"status\":\"sent\""));
  CHECK(cap_contains("cannot open a sealed"));
  CHECK(!room_is_private("MTA1B2C3D4"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"MTA1B2C3D4\",\"rooms_input\":\"hello mesh\"}");
  module_handle_event();
  CHECK(cap_contains("\"status\":\"sent\""));
  CHECK(cap_count("public channel") == 1);
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"MTA1B2C3D4\",\"rooms_input\":\"again\"}");
  module_handle_event();
  CHECK(cap_contains("\"status\":\"sent\""));
  CHECK(cap_count("public channel") == 0);

  /* And the sentence names the network the core named, not Meshtastic by
   * habit: the same words to a MeshCore contact say MeshCore. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"MC00C0FFEE\",\"rooms_input\":\"hello core\"}");
  module_handle_event();
  CHECK(cap_contains("cannot open a sealed"));   /* sealed first, refused by the core */
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"MC00C0FFEE\",\"rooms_input\":\"hello core\"}");
  module_handle_event();
  CHECK(cap_contains("\"status\":\"sent\""));
  CHECK(cap_contains("gateway to MeshCore"));
  CHECK(!cap_contains("Meshtastic"));
}

TEST(a_read_receipt_is_asked_for_on_open_and_survives_the_other_engine) {
  /* THE BUG this guards: a live 1:1 is stored by whichever engine hears it
   * (often the headless one) while the room is opened by the page engine.
   * The read receipt must ride the room's DATABASE across that gap, not an
   * engine's RAM. So: hear it, wipe RAM (destroy+init = a fresh engine),
   * open, and the receipt must still be asked for -- exactly once. */
  fresh();
  mock_reads_clear();
  event_push("xprs.message",
    "{\"id\":\"rd0001\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X1PEER\",\"sig\":\"verified\",\"to\":\"\",\"content\":\"knock knock\",\"title\":\"X1PEER\",\"ts\":1700000100,\"forUs\":true,\"bearer\":\"rns\",\"sealed\":false}");
  module_handle_event();
  /* Heard, not opened: no receipt yet. */
  CHECK(mock_reads_count() == 0);

  /* A DIFFERENT engine opens the thread -- RAM gone, database kept. */
  module_destroy(); module_init(); module_handle_event();
  mock_reads_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(mock_reads_count() == 1);
  CHECK(strstr(mock_reads(), "[rd0001]") != 0);

  /* Opening again asks for nothing: the pending set was drained. */
  mock_reads_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(mock_reads_count() == 0);
}

TEST(rooms_survive_a_restart_and_kv_is_cleaned_once) {
  fresh();
  mock_kv_set("groups", "#NEWS;"); mock_kv_set("gseen", "x;"); mock_kv_set("chan", "1");
  local_packet("X1PEER", "iii999", "kept", "local");
  module_destroy(); cap_clear();
  module_init(); module_handle_event();
  CHECK(mock_kv_exists("chan"));
  /* fresh() already ran the clean-up on this profile: the keys set after it
   * are untouched, which is the point of doing it once. */
  CHECK(mock_kv_exists("groups"));
  CHECK(room_known("#LOCAL"));
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(cap_contains("\"text\":\"kept\""));
  /* And on a brand-new profile the legacy keys go. */
  module_destroy(); system("rm -rf /tmp/chat_native_test");
  mock_kv_set("recent", "a=1;");
  module_init(); module_handle_event();
  CHECK(!mock_kv_exists("recent"));
  CHECK(mock_kv_exists("chan"));
}

TEST(actions_reach_their_handlers) {
  fresh();
  inbox_set("{\"type\":\"action\",\"action\":\"rooms_search\"}");
  module_handle_event();
  CHECK(cap_contains("\"ui.screen.open\",\"name\":\"@screen.search\""));
  cap_clear();
  inbox_set("{\"command\":\"searchall_search\",\"searchall_query\":\"#news\"}");
  module_handle_event();
  CHECK(cap_contains("\"id\":\"go:#NEWS\""));
  /* The picker asks the core who it has heard on the air, and nothing
   * else: in earshot first, heard this hour after, our own callsign never,
   * and nothing from the mesh table or the Reticulum directory. */
  cap_clear();
  inbox_set("{\"type\":\"action\",\"action\":\"rooms_newchat\"}");
  module_handle_event();
  { const char *m = cap_find("ui.people.set");
    const char *near_s = m ? strstr(m, "\"Nearby\"") : 0;
    const char *rns_s = m ? strstr(m, "\"On Reticulum\"") : 0;
    const char *near = m ? strstr(m, "go:X1NEAR") : 0;
    const char *earlier = m ? strstr(m, "go:X1EARLIER") : 0;
    const char *far = m ? strstr(m, "go:X1FAR") : 0;
    /* Local first -- in earshot, then heard this hour -- then Reticulum. */
    CHECK(near_s && near && earlier && near_s < near && near < earlier);
    CHECK(rns_s && far && earlier < rns_s && rns_s < far);
    CHECK(m && strstr(m, "seen 20s ago - BLE") && strstr(m, "seen 40m ago - LAN") && strstr(m, "seen 3m ago - RNS"));
    CHECK(m && !strstr(m, "go:X1TEST"));
    CHECK(m && !strstr(m, "X1PEER")); }
  /* A search narrows both sections by callsign. */
  cap_clear();
  inbox_set("{\"command\":\"finduser_search\",\"finduser_query\":\"earl\"}");
  module_handle_event();
  { const char *m = cap_find("ui.people.set");
    CHECK(m && strstr(m, "go:X1EARLIER") && !strstr(m, "go:X1NEAR")); }
  cap_clear();
  inbox_set("{\"command\":\"searchall_tap\",\"searchall_id\":\"go:#NEWS\"}");
  module_handle_event();
  CHECK(room_known("#NEWS"));
  CHECK(cap_contains("\"select\":true"));
  /* Now a bulletin for it lands; one for a group we are not in does not. */
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"jjj000\",\"type\":\"message\",\"from\":\"X1PEER\",\"to\":\"NEWS\",\"fields\":[[\"t\",\"message\"],[\"f\",\"X1PEER\"],[\"d\",\"NEWS\"],[\"r\",\"9eb5a1\"],[\"m\",\"news words\"]],\"scope\":\"global\",\"bearer\":\"lan\"}");
  module_handle_event();
  CHECK(cap_contains("\"id\":\"#NEWS\"") && cap_contains("\"text\":\"news words\"") && cap_contains("\"parent\":\"9eb5a1\""));
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"kkk111\",\"type\":\"message\",\"from\":\"X1PEER\",\"to\":\"OTHER\",\"fields\":[[\"t\",\"message\"],[\"f\",\"X1PEER\"],[\"d\",\"OTHER\"],[\"m\",\"nope\"]],\"scope\":\"global\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 0);
  CHECK(!room_known("#OTHER"));
}

/* A time with no day is unreadable once you scroll: 09:41 could be this
 * morning or last month. Every message says which calendar day it fell on, in
 * the reader's own time, and the host draws a separator where that changes. */
/* The three-dots menu: archive takes a conversation off the list, keeps
 * storing what arrives in it without a buzz, and the Archived screen brings
 * it back. */
/* Search finds the person's own chats, not only the stations heard this
 * hour: "x1me" opens the X1MEZA conversation with X1MEZA out of earshot. */
TEST(search_finds_our_own_chats_first) {
  fresh();
  CHECK(room_ensure("X1MEZA", "X1MEZA") >= 0);
  cap_clear();
  inbox_set("{\"command\":\"searchall_search\",\"searchall_query\":\"x1me\"}");
  module_handle_event();
  { const char *p = cap_find("\"field\":\"searchall\"");
    CHECK(p && strstr(p, "{\"title\":\"Chats\""));
    CHECK(p && strstr(p, "\"id\":\"go:X1MEZA\""));
    CHECK(p && strstr(p, "Chats") < strstr(p, "Not heard yet")); }
  cap_clear();
  inbox_set("{\"command\":\"searchall_search\",\"searchall_query\":\"zzzq\"}");
  module_handle_event();
  { const char *p = cap_find("\"field\":\"searchall\"");
    CHECK(p && !strstr(p, "Chats")); }
  /* A tap on the row opens the chat it names. */
  cap_clear();
  inbox_set("{\"command\":\"searchall_tap\",\"searchall_id\":\"go:X1MEZA\"}");
  module_handle_event();
  CHECK(cap_contains("X1MEZA"));
}

/* Search returns people, stations and groups, and tags every section with
 * the filter tab the host shows it under. Messages are not searched here. */
TEST(search_tags_people_stations_and_groups_and_reads_no_messages) {
  fresh();
  CHECK(room_ensure("X1MEZA", "X1MEZA") >= 0);
  CHECK(room_ensure("#NEWS", "#NEWS") >= 0);
  local_packet("X1PEER", "srch01", "the antenna mast is up", "local");
  cap_clear();
  inbox_set("{\"command\":\"searchall_search\",\"searchall_query\":\"antenna\"}");
  module_handle_event();
  { const char *p = cap_find("\"field\":\"searchall\"");
    CHECK(p && !strstr(p, "\"title\":\"Messages\""));
    CHECK(p && !strstr(p, "the antenna mast is up")); }
  cap_clear();
  inbox_set("{\"command\":\"searchall_search\",\"searchall_query\":\"news\"}");
  module_handle_event();
  { const char *p = cap_find("\"field\":\"searchall\"");
    CHECK(p && strstr(p, "{\"title\":\"Groups\",\"tab\":\"Groups\""));
    CHECK(p && strstr(p, "\"id\":\"go:#NEWS\"")); }
  cap_clear();
  inbox_set("{\"command\":\"searchall_search\",\"searchall_query\":\"x1me\"}");
  module_handle_event();
  { const char *p = cap_find("\"field\":\"searchall\"");
    CHECK(p && strstr(p, "{\"title\":\"Chats\",\"tab\":\"People\""));
    /* Our own chat with X1MEZA is not offered again by name. */
    CHECK(p && !strstr(p, "Found by name")); }
  /* The heard stations go under Stations, the people under People. */
  cap_clear();
  inbox_set("{\"command\":\"searchall_search\",\"searchall_query\":\"\"}");
  module_handle_event();
  { const char *p = cap_find("\"field\":\"searchall\"");
    const char *st = p ? strstr(p, "\"tab\":\"Stations\"") : 0;
    CHECK(st && strstr(st, "go:X3STAT"));
    CHECK(p && strstr(p, "{\"title\":\"Nearby\",\"tab\":\"People\"")); }
}

/* Somebody, or a group, this device never heard is found by name: the core's
 * names (fed by its archivers) fill a "Found by name" section in each tab,
 * and the search asks the core to ask its archivers. */
TEST(search_finds_by_name_what_this_device_never_heard) {
  fresh();
  cap_clear();
  inbox_set("{\"type\":\"action\",\"action\":\"rooms_search\"}");
  module_handle_event();
  { const char *p = cap_find("\"field\":\"searchall\"");
    const char *g = p ? strstr(p, "{\"title\":\"Found by name\",\"tab\":\"Groups\"") : 0;
    CHECK(g && strstr(g, "\"id\":\"go:#X5BOOK\"") && strstr(g, "Book club (X5BOOK)"));
    CHECK(g && strstr(g, "Group - 2h"));
    const char *u = p ? strstr(p, "{\"title\":\"Found by name\",\"tab\":\"People\"") : 0;
    CHECK(u && strstr(u, "go:X1ANA") && strstr(u, "Ana (X1ANA)"));
    const char *s = p ? strstr(p, "{\"title\":\"Found by name\",\"tab\":\"Stations\"") : 0;
    CHECK(s && strstr(s, "go:X3MAST"));
    /* Heard already: listed once, under Nearby. */
    const char *first = p ? strstr(p, "go:X1NEAR") : 0;
    CHECK(first && !strstr(first + 1, "go:X1NEAR")); }
  CHECK(strstr(mock_names_query(), "\"ask\":true"));
  /* Typing narrows it by name, any case. */
  cap_clear();
  inbox_set("{\"command\":\"searchall_search\",\"searchall_query\":\"book\"}");
  module_handle_event();
  { const char *p = cap_find("\"field\":\"searchall\"");
    CHECK(p && strstr(p, "go:#X5BOOK") && !strstr(p, "go:X1ANA")); }
  /* Names arriving while Search is open redraw it. */
  cap_clear();
  event_push("core.names", "{}");
  module_handle_event();
  CHECK(cap_contains("\"field\":\"searchall\""));
  /* A tap opens the group, and Search stops redrawing. */
  inbox_set("{\"command\":\"searchall_tap\",\"searchall_id\":\"go:#X5BOOK\"}");
  module_handle_event();
  CHECK(room_known("#X5BOOK"));
  cap_clear();
  event_push("core.names", "{}");
  module_handle_event();
  CHECK(!cap_contains("\"field\":\"searchall\""));
}

TEST(archive_takes_a_room_off_the_list_and_keeps_it_quiet) {
  fresh();
  local_packet("X1PEER", "arc001", "before", "local");
  cap_clear();
  inbox_set("{\"command\":\"rooms_archive\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  { const char *rail = cap_find("ui.rooms.set");
    CHECK(rail && !strstr(rail, "\"id\":\"#LOCAL\""));
    CHECK(rail && strstr(rail, "\"archived\":1,")); }
  cap_clear();
  local_packet("X1PEER", "arc002", "while archived", "local");
  CHECK(cap_count("ui.convo.msg") == 1);           /* still stored */
  CHECK(cap_count("\"type\":\"notify\"") == 0);  /* but quiet */
  { const char *rail = cap_find("ui.rooms.set");
    CHECK(rail && !strstr(rail, "\"id\":\"#LOCAL\""));
    CHECK(rail && strstr(rail, "\"archived_unread\":1")); }
  cap_clear();
  inbox_set("{\"command\":\"rooms_archived\"}");
  module_handle_event();
  CHECK(cap_contains("\"field\":\"archived\""));
  CHECK(cap_contains("arc:#LOCAL"));
  CHECK(cap_contains("\"name\":\"@screen.archived\""));
  cap_clear();
  inbox_set("{\"command\":\"archived_tap\",\"archived_id\":\"arc:#LOCAL\"}");
  module_handle_event();
  /* Brought back and focused means painted: both messages are sent with it,
   * so the host never shows the room selected beside an empty pane. */
  CHECK(cap_contains("\"select\":true"));
  CHECK(cap_contains("\"text\":\"before\""));
  CHECK(cap_contains("\"text\":\"while archived\""));
  { const char *rail = cap_find("ui.rooms.set");
    CHECK(rail && strstr(rail, "\"id\":\"#LOCAL\""));
    CHECK(rail && strstr(rail, "\"archived\":0,")); }
}

/* Delete empties a conversation for good: the archive refill that fills the
 * broadcast rooms must not put back what the person removed, and a 1:1 leaves
 * the list altogether. */
TEST(delete_empties_a_room_and_a_refill_does_not_bring_it_back) {
  fresh();
  mock_set_history(
    "[{\"ts\":1700000000,\"bearer\":\"ble\",\"from\":\"X1PEER\",\"to\":\"\",\"type\":\"message\",\"id\":\"d00001\",\"own\":false,\"sig\":\"verified\",\"wire\":\"t:message f:X1PEER ts:2026-09-04_10:00:00 scope:local m:old news\"}]");
  module_destroy(); cap_clear(); log_clear();
  module_init(); module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 1);
  mock_set_time(1900000000);
  cap_clear();
  inbox_set("{\"command\":\"rooms_delete\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(cap_contains("ui.convo.remove"));
  CHECK(room_known("#LOCAL"));                     /* the room stays, empty */
  CHECK(room_max_ts("#LOCAL") >= 1900000000ULL);
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 0);
  mock_set_history("[]");

  CHECK(room_ensure("X1ABCD", "X1ABCD") == 1);
  inbox_set("{\"command\":\"rooms_delete\",\"rooms_convo\":\"X1ABCD\"}");
  module_handle_event();
  CHECK(!room_known("X1ABCD"));
}

/* A status (XPRS.md 27) as WappDelivery delivers it on xprs.status. */
static void status_packet(const char *from, const char *id, const char *ts, const char *text) {
  char row[800];
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"status\",\"from\":\"%s\",\"to\":\"\",\"fields\":[[\"t\",\"status\"],[\"f\",\"%s\"],[\"ts\",\"%s\"],[\"m\",\"%s\"]],\"sealed\":false,\"bearer\":\"ble\",\"sig\":\"verified\"}",
    id, from, from, ts, text);
  event_push("xprs.status", row);
  module_handle_event();
}

/* Statuses are the Status wapp's alone (2026-12-06): Chat draws no strip of
 * them and posts none, even for somebody it talks with. */
TEST(statuses_are_the_status_wapps_alone) {
  fresh();
  mock_set_time(1788520000);   /* 2026-09-04 11:06 */
  local_packet("X1PEER", "pp0001", "hi there", "local");
  cap_clear();
  status_packet("X1PEER", "s00001", "2026-09-04_10:30:00", "on the hill");
  CHECK(!cap_contains("ui.rooms.status"));
  CHECK(!cap_contains("on the hill"));
  inbox_set("{\"command\":\"rooms_status_post\",\"rooms_status_input\":\"out walking\"}");
  module_handle_event();
  CHECK(!strstr(mock_last_wire(), "out walking"));
}

TEST(a_message_says_which_day_it_belongs_to) {
  fresh();
  local_packet("X1PEER", "day001", "what day was this", "local");
  const char *m = cap_find("ui.convo.msg");
  CHECK(m && strstr(m, "\"time\":\"10:00\""));
  CHECK(m && strstr(m, "\"date\":\"2026-09-04\""));
}

/* The arithmetic, at the boundaries it is usually wrong at: the epoch itself,
 * either side of a midnight, the century leap day that is a leap year, an
 * ordinary leap day, and the turn of a year. */
TEST(the_calendar_date_is_exact_at_every_awkward_boundary) {
  char b[12];
  fmt_date_at(b, 0);          CHECK(strcmp(b, "1970-01-01") == 0);
  fmt_date_at(b, 86399);      CHECK(strcmp(b, "1970-01-01") == 0);
  fmt_date_at(b, 86400);      CHECK(strcmp(b, "1970-01-02") == 0);
  fmt_date_at(b, 951782400);  CHECK(strcmp(b, "2000-02-29") == 0);
  fmt_date_at(b, 1709164800); CHECK(strcmp(b, "2024-02-29") == 0);
  fmt_date_at(b, 1735689599); CHECK(strcmp(b, "2024-12-31") == 0);
  fmt_date_at(b, 1735689600); CHECK(strcmp(b, "2025-01-01") == 0);
  fmt_date_at(b, 1788516000); CHECK(strcmp(b, "2026-09-04") == 0);
}

TEST(a_reply_buffer_too_small_halves_the_tail) {
  fresh();
  for (int i = 0; i < 40; i++) {
    char id[16], t[900]; snprintf(id, sizeof(id), "big%04d", i);
    memset(t, 'x', 800); t[800] = 0;
    local_packet("X1PEER", id, t, "local");
  }
  cap_clear();
  mock_query_cap(30000);
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  mock_query_cap(0);
  CHECK(cap_count("ui.convo.msg") == 25);
}

TEST(a_room_file_name_is_safe_and_stable) {
  fresh();
  CHECK(room_ensure("#LOCAL", 0) == 0);
  CHECK(room_ensure("X1ABCD", "X1ABCD") == 1);
  CHECK(room_ensure("#X5ABCD", "grp") == 1);
  CHECK(room_ensure("bad/id", "x") == -1);
  CHECK(room_ensure("#a b", "x") == -1);
  CHECK(!room_renderable("nomad"));
  CHECK(access("/tmp/chat_native_test/rooms/_hLOCAL.zx", 0) == 0);
}

TEST(a_1to1_like_is_a_directed_reaction_65) {
  fresh();
  /* The heart on a 1:1 bubble rides rooms_send as a votemark; it must leave as
   * a DIRECTED t:reaction (XPRS.md 6.5), not a message and not a Local vote. */
  inbox_set("{\"command\":\"rooms_like\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"abc123\",\"rooms_on\":\"1\"}");
  module_handle_event();
  const char *w = mock_last_wire();
  CHECK(w && wis(w, "t", "reaction"));
  CHECK(w && wis(w, "d", "X1PEER"));
  CHECK(w && wis(w, "add", "like"));
  CHECK(w && wis(w, "r", "abc123"));
  CHECK(w && !wis(w, "scope", "local"));
  CHECK(cap_contains("ui.convo.react"));  /* local echo of our own like */
}

TEST(an_own_like_read_back_is_drawn_in_its_conversation) {
  fresh();
  /* Given at an earlier login of a terminal: the core says it is their own. */
  room_ensure("X1PEER", "X1PEER");
  cap_clear();
  event_push("xprs.reaction",
    "{\"id\":\"rx07\",\"type\":\"reaction\",\"from\":\"X1SELF\",\"to\":\"X1PEER\",\"own\":true,\"fields\":[[\"t\",\"reaction\"],[\"f\",\"X1SELF\"],[\"d\",\"X1PEER\"],[\"r\",\"abc123\"],[\"add\",\"like\"]],\"sealed\":false,\"bearer\":\"internet\",\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(cap_contains("ui.convo.react") && cap_contains("X1PEER") && cap_contains("abc123"));
  /* Heard live and not said to be read back: it was drawn as it was given. */
  cap_clear();
  event_push("xprs.reaction",
    "{\"id\":\"rx08\",\"type\":\"reaction\",\"from\":\"X1SELF\",\"to\":\"X1PEER\",\"fields\":[[\"t\",\"reaction\"],[\"f\",\"X1SELF\"],[\"d\",\"X1PEER\"],[\"r\",\"abc123\"],[\"add\",\"like\"]],\"sealed\":false,\"bearer\":\"internet\",\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(!cap_contains("ui.convo.react"));
}

TEST(a_closed_group_like_is_a_directed_reaction_with_a_local_echo_65) {
  fresh();
  member_of("X5ROOM");
  /* The heart on a closed-group bubble leaves as t:reaction d:<X5group>
   * (6.5), never as a message, and our own heart shows at once. */
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  cap_clear();
  inbox_set("{\"command\":\"rooms_like\",\"rooms_convo\":\"#X5ROOM\",\"rooms_mid\":\"abc123\",\"rooms_on\":\"1\"}");
  module_handle_event();
  const char *w = mock_last_wire();
  CHECK(w && wis(w, "t", "reaction") && wis(w, "d", "X5ROOM") && wis(w, "add", "like") && wis(w, "r", "abc123"));
  CHECK(w && !whas(w, "m"));
  CHECK(cap_contains("ui.convo.react"));      /* local echo */
  CHECK(cap_count("ui.convo.msg") == 0);      /* not a bubble */

  cap_clear();
  inbox_set("{\"command\":\"rooms_like\",\"rooms_convo\":\"#X5ROOM\",\"rooms_mid\":\"abc123\",\"rooms_on\":\"0\"}");
  module_handle_event();
  w = mock_last_wire();
  CHECK(w && wis(w, "remove", "like") && wis(w, "d", "X5ROOM"));

  /* And a member's reaction to a group post lands in that group's room. */
  cap_clear();
  event_push("xprs.reaction",
    "{\"id\":\"rx03\",\"type\":\"reaction\",\"from\":\"X1PEER\",\"to\":\"X5ROOM\",\"fields\":[[\"t\",\"reaction\"],[\"f\",\"X1PEER\"],[\"d\",\"X5ROOM\"],[\"r\",\"def456\"],[\"add\",\"like\"]],\"forUs\":false,\"sealed\":false,\"bearer\":\"lan\",\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(cap_contains("ui.convo.react") && cap_contains("#X5ROOM"));
  /* A reaction for a group we have no room for is nobody's. */
  cap_clear();
  event_push("xprs.reaction",
    "{\"id\":\"rx04\",\"type\":\"reaction\",\"from\":\"X1PEER\",\"to\":\"X5NONE\",\"fields\":[[\"t\",\"reaction\"],[\"f\",\"X1PEER\"],[\"d\",\"X5NONE\"],[\"r\",\"def456\"],[\"add\",\"like\"]],\"forUs\":false,\"sealed\":false,\"bearer\":\"lan\",\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(!cap_contains("ui.convo.react"));
}

TEST(utf8_in_the_composer_reaches_the_wire_untouched) {
  fresh();
  /* The host writes the inbox as UTF-8 now; the wapp must pass a 4-byte
   * emoji through jstr and onto the wire verbatim. */
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#X5ROOM\",\"rooms_input\":\"hi \xF0\x9F\x98\x80 there\"}");
  module_handle_event();
  const char *w = mock_last_wire();
  CHECK(w && wis(w, "m", "hi \xF0\x9F\x98\x80 there"));
}

TEST(a_1to1_reaction_addressed_to_us_is_applied_and_local_still_routes) {
  fresh();
  /* A peer likes our bubble: directed reaction (d: our callsign) -> applied in
   * the conversation with that peer. */
  event_push("xprs.reaction",
    "{\"id\":\"rx01\",\"type\":\"reaction\",\"from\":\"X1PEER\",\"to\":\"X1TEST\",\"fields\":[[\"t\",\"reaction\"],[\"f\",\"X1PEER\"],[\"d\",\"X1TEST\"],[\"r\",\"abc123\"],[\"add\",\"like\"]],\"forUs\":true,\"sealed\":false,\"bearer\":\"rns\",\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(cap_contains("ui.convo.react"));

  /* A Local-room vote (scope:local, no d:) still routes to #LOCAL, unchanged. */
  cap_clear();
  event_push("xprs.reaction",
    "{\"id\":\"rx02\",\"type\":\"reaction\",\"from\":\"X1PEER\",\"to\":\"\",\"fields\":[[\"t\",\"reaction\"],[\"f\",\"X1PEER\"],[\"r\",\"def456\"],[\"add\",\"like\"]],\"forUs\":false,\"scope\":\"local\",\"bearer\":\"ble\",\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(cap_contains("ui.convo.react"));
}

TEST(finding_a_group_opens_the_group_room_and_the_core_decides_posting) {
  fresh();
  /* Bug: tapping a group in Find opened a 1:1 with its X5 address, so a
   * non-member could send as correspondence. It must open the #GROUP room. */
  inbox_set("{\"command\":\"searchall_tap\",\"searchall_id\":\"go:X5ROOM\"}");
  module_handle_event();
  CHECK(room_known("#X5ROOM"));    /* opened the GROUP */
  CHECK(!room_known("X5ROOM"));    /* NOT a 1:1 with the group address */

  /* Whether we may post is the CORE's answer (26.7): -2 means "not a member".
   * This wapp airs nothing, keeps no bubble, and says why. */
  mock_set_send_rc(-2);
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#X5ROOM\",\"rooms_input\":\"let me in\"}");
  module_handle_event();
  CHECK(mock_last_wire() == 0 || !wis(mock_last_wire(), "d", "X5ROOM"));
  /* Somebody never invited is offered to send the words as a request to
   * join (10.3), and they are not drawn as if they had gone. */
  CHECK(cap_contains("xgask:#X5ROOM") && cap_contains("Ask to join"));
  CHECK(!cap_contains("ui.convo.msg"));
  /* Saying yes sends them as the request, past the membership door. */
  cap_clear(); mock_clear_wire();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgask:#X5ROOM\"}");
  mock_set_send_rc(0);
  module_handle_event();
  CHECK(cap_contains("Your request to join was sent"));

  /* And when the core says yes, the post goes out and the bubble is drawn. */
  mock_set_send_rc(0);
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#X5ROOM\",\"rooms_input\":\"hello all\"}");
  module_handle_event();
  CHECK(mock_last_wire() && wis(mock_last_wire(), "d", "X5ROOM"));
  /* Through the core's message door, which seals it to the group's reading
   * key: never a plain wire composed here. */
  CHECK(mock_last_wire() && wis(mock_last_wire(), "x", "sealed"));
  CHECK(cap_count("ui.convo.msg") == 1);
}

TEST(the_member_panel_lists_the_roster_when_the_people_button_is_tapped) {
  fresh();
  mock_set_roster(
    "[{\"call\":\"X1ARKL\",\"role\":\"admin\",\"state\":\"member\"},"
    " {\"call\":\"X16JK8\",\"role\":\"member\",\"state\":\"member\"},"
    " {\"call\":\"X1WATT\",\"role\":\"invited\",\"state\":\"invited\"}]");
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  /* Opening the room costs the panel nothing: it is read when asked for. */
  CHECK(!cap_find("ui.members.set"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  CHECK(cap_contains("\"ui.screen.open\",\"name\":\"@screen.group\""));
  const char *m = cap_find("ui.members.set");
  CHECK(m && strstr(m, "\"field\":\"members\""));
  CHECK(m && strstr(m, "X1ARKL") && strstr(m, "X16JK8") && strstr(m, "X1WATT"));
  /* Admins first, the invited last, and the chips count each kind. */
  CHECK(m && strstr(m, "X1ARKL") < strstr(m, "X16JK8") && strstr(m, "X16JK8") < strstr(m, "X1WATT"));
  CHECK(m && strstr(m, "\"label\":\"Invited\",\"count\":1"));
  CHECK(m && strstr(m, "\"total\":3"));
  mock_set_roster("[]");
}

/* Hundreds of members: the host asks a page at a time, and search and the
 * chips are answered here, so a name on a page not yet fetched is found. */
TEST(a_big_group_is_paged_and_searched_by_the_wapp) {
  fresh();
  static char roster[40000];
  char *w = roster; w += sprintf(w, "[");
  for (int i = 0; i < 300; i++)
    w += sprintf(w, "%s{\"call\":\"X1%c%c%02d\",\"role\":\"member\",\"state\":\"member\"}",
                 i ? "," : "", 'A' + i / 26 % 26, 'A' + i % 26, i % 100);
  w += sprintf(w, ",{\"call\":\"X1BOSS\",\"role\":\"admin\",\"state\":\"member\"}]");
  mock_set_roster(roster);
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  { const char *m = cap_find("ui.members.set");
    CHECK(m && strstr(m, "\"total\":301") && strstr(m, "X1BOSS"));
    CHECK(m && strlen(m) < 6200); }              /* one page, not 300 rows */
  cap_clear();
  inbox_set("{\"command\":\"members_page\",\"members_query\":\"\",\"members_filter\":\"\",\"members_offset\":40}");
  module_handle_event();
  { const char *m = cap_find("ui.members.set");
    CHECK(m && strstr(m, "\"offset\":40") && !strstr(m, "X1BOSS") && !strstr(m, "\"actions\"")); }
  /* The last page is short, and the offset past the end is empty. */
  cap_clear();
  inbox_set("{\"command\":\"members_page\",\"members_query\":\"\",\"members_filter\":\"\",\"members_offset\":280}");
  module_handle_event();
  { const char *m = cap_find("ui.members.set"); CHECK(m && strstr(m, "\"offset\":280")); }
  /* A search answers from the whole roster, case-insensitively. */
  cap_clear();
  inbox_set("{\"command\":\"members_page\",\"members_query\":\"boss\",\"members_filter\":\"\",\"members_offset\":0}");
  module_handle_event();
  { const char *m = cap_find("ui.members.set");
    CHECK(m && strstr(m, "\"total\":1") && strstr(m, "X1BOSS")); }
  cap_clear();
  inbox_set("{\"command\":\"members_page\",\"members_query\":\"\",\"members_filter\":\"admin\",\"members_offset\":0}");
  module_handle_event();
  { const char *m = cap_find("ui.members.set");
    CHECK(m && strstr(m, "\"total\":1") && strstr(m, "X1BOSS")); }
  mock_set_roster("[]");
}

TEST(a_group_we_belong_to_gets_a_room_the_moment_it_exists) {
  fresh();
  /* The user's bug: creating a group (or accepting into one) must surface a
   * chat room without waiting for the first message. A group we BELONG to
   * (admin/member/mod) gets a room, and so does an invitation (the place it
   * is accepted); a stranger's group does not. */
  mock_set_groups(
    "[{\"call\":\"X5MINE\",\"nick\":\"mine\",\"role\":\"admin\"},"
    " {\"call\":\"X5MEMB\",\"nick\":\"memb\",\"role\":\"member\"},"
    " {\"call\":\"X5OFFR\",\"nick\":\"offer\",\"role\":\"invited\"},"
    " {\"call\":\"X5STRG\",\"nick\":\"strange\",\"role\":\"none\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(room_known("#X5MINE"));   /* admin — ours */
  CHECK(room_known("#X5MEMB"));   /* member — ours */
  CHECK(room_known("#X5OFFR"));   /* invited — ours to answer */
  CHECK(!room_known("#X5STRG"));  /* a stranger's — not ours to open */
  mock_set_groups("[]");
}

TEST(new_group_asks_for_a_name_and_opens_the_room_the_core_minted) {
  fresh();
  /* The menu's New group asks for a name; the wapp mints nothing itself. */
  inbox_set("{\"type\":\"action\",\"action\":\"rooms_newgroup\"}");
  module_handle_event();
  /* It asks which kind first; a group with members is the second choice. */
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgkind:\",\"prompt_value\":\"members\"}");
  module_handle_event();
  CHECK(cap_contains("\"type\":\"ui.prompt\",\"id\":\"xgnew:\""));
  /* The answer goes to the core, and the room the core named opens at once
   * under the group's name, without waiting for core.groups. */
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgnew:\",\"prompt_value\":\"\",\"prompt_input\":\"lisboa-net\"}");
  module_handle_event();
  CHECK(strcmp(mock_created_nick(), "lisboa-net") == 0);
  CHECK(room_known("#X5NEWG"));
  CHECK(strcmp(room_open_id(), "#X5NEWG") == 0);
  CHECK(cap_contains("lisboa-net"));
  CHECK(cap_contains("Group created"));
  /* No profile open: the core says no, and the wapp says so. */
  cap_clear();
  mock_set_create_fail(1);
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgnew:\",\"prompt_value\":\"\",\"prompt_input\":\"x\"}");
  module_handle_event();
  CHECK(cap_contains("Could not create the group"));
  mock_set_create_fail(0);
  mock_set_groups("[]");
}

TEST(new_group_has_no_callsign_to_pick_the_founding_names_it) {
  fresh();
  inbox_set("{\"type\":\"action\",\"action\":\"rooms_newgroup\"}");
  module_handle_event();
  /* It asks which kind first; a group with members is the second choice. */
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgkind:\",\"prompt_value\":\"members\"}");
  module_handle_event();
  CHECK(!cap_contains("\"cycle\":{"));
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgnew:\",\"prompt_input\":\"Relay\"}");
  module_handle_event();
  CHECK(strcmp(mock_created_nick(), "Relay") == 0);
  CHECK(room_known("#X5NEWG"));
  CHECK(strcmp(room_open_id(), "#X5NEWG") == 0);
  CHECK(cap_contains("Group created"));
  mock_set_groups("[]");
}

const char* mock_handed(void);
void mock_set_handover_rc(int32_t rc);
TEST(the_admin_hands_the_group_over_and_the_one_named_takes_it) {
  fresh();
  mock_set_groups(
    "[{\"call\":\"X5MINE\",\"nick\":\"mine\",\"role\":\"admin\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  /* The confirm step names the next admin; the core signs the handover. */
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgmem:#X5MINE|X1BOBB\",\"prompt_value\":\"adm\"}");
  module_handle_event();
  CHECK(cap_contains("\"id\":\"xgho:#X5MINE|X1BOBB\""));
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgho:#X5MINE|X1BOBB\",\"prompt_value\":\"\"}");
  module_handle_event();
  CHECK(strcmp(mock_handed(), "X5MINE:X1BOBB") == 0);
  CHECK(cap_contains("Handover offered to"));
  /* The one named is asked once, and Accept signs accept:admin. */
  fresh();
  mock_set_groups(
    "[{\"call\":\"X5MINE\",\"nick\":\"mine\",\"role\":\"member\",\"offer\":\"admin\"}]");
  cap_clear();
  event_push("core.groups", "{}"); module_handle_event();
  CHECK(cap_contains("\"id\":\"xgadm:#X5MINE\""));
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgadm:#X5MINE\",\"prompt_value\":\"\"}");
  module_handle_event();
  CHECK(cap_contains("You are now the admin of this group"));
  /* An open invitation elsewhere does not hide it: the group handed over
   * is asked first (the desktop/TANK2 round, 2026-12-17). */
  fresh();
  mock_set_groups(
    "[{\"call\":\"X5OLDI\",\"nick\":\"old\",\"role\":\"invited\"},"
    " {\"call\":\"X5HAND\",\"nick\":\"hand\",\"role\":\"member\",\"offer\":\"admin\"}]");
  cap_clear();
  event_push("core.groups", "{}"); module_handle_event();
  CHECK(cap_contains("\"id\":\"xgadm:#X5HAND\""));
  mock_set_groups("[]");
}

TEST(the_admin_invites_from_the_member_panel_and_the_core_signs) {
  fresh();
  mock_set_invite_rc(0);
  mock_set_groups(
    "[{\"call\":\"X5MINE\",\"nick\":\"mine\",\"role\":\"admin\"},"
    " {\"call\":\"X5MEMB\",\"nick\":\"memb\",\"role\":\"member\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  /* Only the admin is offered Invite, New folder and Picture; a member gets
   * Share link, which anybody may use (chat 0.10.14), and their own door
   * out, Leave, and nothing else. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#X5MEMB\"}");
  module_handle_event();
  { const char *m = cap_find("ui.members.set");
    CHECK(m && strstr(m, "\"actions\":[{\"id\":\"share\"") && strstr(m, ",{\"id\":\"leave\"")
          && !strstr(m, "\"id\":\"inv\"")); }
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#X5MINE\"}");
  module_handle_event();
  { const char *m = cap_find("ui.members.set");
    CHECK(m && strstr(m, "\"id\":\"inv\"") && strstr(m, "\"label\":\"Invite\""));
    CHECK(m && strstr(m, "\"id\":\"fold\"") && strstr(m, "\"id\":\"pic\"")); }
  /* The button opens the station picker. */
  cap_clear();
  inbox_set("{\"command\":\"members_action\",\"members_id\":\"inv\"}");
  module_handle_event();
  CHECK(cap_contains("\"ui.screen.open\",\"name\":\"@screen.invite\""));
  { const char *m = cap_find("ui.people.set"); CHECK(m && strstr(m, "inviteuser") && strstr(m, "go:X1NEAR")); }
  /* People only, by the name they gave themselves: a station cannot sign an
   * acceptance, so it is not offered. */
  { const char *m = cap_find("ui.people.set");
    CHECK(m && strstr(m, "Near (X1NEAR)"));
    CHECK(m && !strstr(m, "X3STAT")); }
  /* A tap asks the core to offer membership, and says so. */
  cap_clear();
  inbox_set("{\"command\":\"inviteuser_tap\",\"inviteuser_id\":\"go:X1NEAR\"}");
  module_handle_event();
  CHECK(strcmp(mock_invited(), "X5MINE:X1NEAR") == 0);
  CHECK(cap_contains("Invited X1NEAR"));
  /* A group is not somebody to invite, typed or picked. */
  cap_clear();
  mock_set_invite_rc(0);
  inbox_set("{\"command\":\"inviteuser_tap\",\"inviteuser_id\":\"go:X5ABCD\"}");
  module_handle_event();
  CHECK(strcmp(mock_invited(), "") == 0);
  CHECK(cap_contains("A group cannot be invited"));
  /* The core refuses: the wapp says why. */
  cap_clear();
  mock_set_invite_rc(-1);
  inbox_set("{\"command\":\"inviteuser_tap\",\"inviteuser_id\":\"go:X1FAR\"}");
  module_handle_event();
  CHECK(cap_contains("Only the group's admin or a moderator can invite"));
  mock_set_invite_rc(0);
  mock_set_groups("[]");
}

/* Both new and accepted groups have no message yet, so they sorted under
 * every old chat. A new user never found them. */
TEST(a_group_that_becomes_ours_goes_to_the_top_of_the_rail) {
  fresh();
  mock_set_accept_rc(0);
  cap_clear();
  mock_set_groups("[{\"call\":\"X5TOPS\",\"nick\":\"crew\",\"role\":\"invited\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  { const char *m = cap_find("ui.rooms.set");
    const char *first = m ? strstr(m, "\"id\":\"") : 0;
    CHECK(first && strncmp(first + 6, "#X5TOPS", 7) == 0); }
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgjoin:#X5TOPS\",\"prompt_value\":\"\"}");
  module_handle_event();
  { const char *m = cap_find("ui.rooms.set");
    const char *first = m ? strstr(m, "\"id\":\"") : 0;
    CHECK(first && strncmp(first + 6, "#X5TOPS", 7) == 0); }
  mock_set_groups("[]");
}

/* A station's open rooms (10.10) have no member list: an appointment its
 * admin has not seen accepted reads "invited", and group_join cannot take
 * it. TANK2, 2026-12-15: a prompt for #X3XZTZ at every start, and Join and
 * Not now did nothing. */
TEST(a_station_is_never_offered_as_a_group_to_join) {
  fresh();
  cap_clear();
  mock_set_groups("[{\"call\":\"X3XZTZ\",\"role\":\"invited\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(!cap_contains("xgjoin:"));
  CHECK(!room_known("#X3XZTZ"));
  mock_set_groups("[]");
}

TEST(an_invitation_gets_a_room_and_a_join_prompt_and_the_core_signs) {
  fresh();
  mock_set_accept_rc(0);
  /* The invitation arrives: a room on the rail, and the question asked once. */
  cap_clear();
  mock_set_groups("[{\"call\":\"X5INVT\",\"nick\":\"crew\",\"role\":\"invited\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  { const char *m = cap_find("ui.rooms.set"); CHECK(m && strstr(m, "#X5INVT")); }
  CHECK(cap_contains("\"id\":\"xgjoin:#X5INVT\"") && cap_contains("\"confirm\":\"Join\""));
  /* Another refresh does not nag. */
  cap_clear();
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(!cap_contains("xgjoin:"));
  /* Opening the room asks again. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5INVT\"}");
  module_handle_event();
  CHECK(cap_contains("xgjoin:#X5INVT"));
  /* Join: the core signs, and the wapp says so. */
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgjoin:#X5INVT\",\"prompt_value\":\"\"}");
  module_handle_event();
  CHECK(strcmp(mock_accepted(), "X5INVT") == 0);
  CHECK(cap_contains("Joined crew (X5INVT)"));
  /* A member is not asked any more. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5INVT\"}");
  module_handle_event();
  CHECK(!cap_contains("xgjoin:"));
  /* A withdrawn offer: the core refuses and the wapp says why. */
  cap_clear();
  mock_set_accept_rc(-1);
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgjoin:#X5INVT\",\"prompt_value\":\"\"}");
  module_handle_event();
  CHECK(cap_contains("the invitation is no longer open"));
  mock_set_accept_rc(0);
  mock_set_groups("[]");
}

/* A public group's admin found no way to add a topic folder: it lived only in
 * the member panel. The rail now says where one may be added (`nest`), the
 * host offers "New folder" there, and rooms_new asks for its name. A member
 * is told it is the admin's to do. */
extern const char *g_rank_json;
/* XPRS.md 12.9.7: the chart icon opens public groups ranked three ways; a row
 * leads by what its tab ranks by, and opens the group (an open one as #NAME). */
TEST(public_groups_are_ranked_three_ways_and_a_row_opens_the_group) {
  fresh();
  g_rank_json = "{\"sources\":2,\"rows\":["
                "{\"g\":\"LISBOA\",\"name\":\"LISBOA\",\"open\":true,\"posts\":310,\"posters\":18},"
                "{\"g\":\"X5BOOK\",\"name\":\"Book club\",\"open\":false,\"members\":42,"
                "\"posts\":95,\"posters\":11,\"joins\":7}]}";
  cap_clear();
  inbox_set("{\"command\":\"rooms_rank\"}");
  module_handle_event();
  { const char *m = cap_find("\"field\":\"ranking\"");
    CHECK(m != 0);
    CHECK(m && strstr(m, "Most active") && strstr(m, "Most members") && strstr(m, "Growing"));
    CHECK(m && strstr(m, "\"title\":\"1. LISBOA\""));
    CHECK(m && strstr(m, "\"id\":\"go:#LISBOA\""));     /* an open group's room */
    CHECK(m && strstr(m, "\"id\":\"go:X5BOOK\""));
    CHECK(m && strstr(m, "~310 posts"));
    CHECK(m && strstr(m, "42 members"));
    CHECK(m && strstr(m, "+7 joined this month"));
    CHECK(m && strstr(m, "\"call\":\"X5BOOK\""));        /* its picture */
  }
  CHECK(cap_contains("\"name\":\"@screen.ranking\""));
  /* An index arriving while the page is open redraws it. */
  cap_clear();
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(cap_find("\"field\":\"ranking\"") != 0);
  /* A tap opens the group to read, and the page is no longer redrawn. */
  cap_clear();
  inbox_set("{\"command\":\"ranking_tap\",\"ranking_id\":\"go:#LISBOA\"}");
  module_handle_event();
  CHECK(cap_contains("#LISBOA"));
  cap_clear();
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(cap_find("\"field\":\"ranking\"") == 0);
  g_rank_json = "{\"sources\":0,\"rows\":[]}";
}

TEST(a_group_admin_is_offered_a_new_folder_from_the_group_itself) {
  fresh();
  mock_set_groups("[{\"call\":\"X5MEMB\",\"nick\":\"club\",\"role\":\"member\",\"public\":true}]");
  event_push("core.groups", "{}");
  module_handle_event();
  cap_clear();
  mock_set_groups("[{\"call\":\"X5PUBA\",\"nick\":\"town\",\"role\":\"admin\",\"public\":true},"
                  "{\"call\":\"X5MEMB\",\"nick\":\"club\",\"role\":\"member\",\"public\":true}]");
  event_push("core.groups", "{}");
  module_handle_event();
  { const char *m = cap_find("ui.rooms.set");
    const char *a = m ? strstr(m, "\"id\":\"#X5PUBA\"") : 0;
    const char *b = m ? strstr(m, "\"id\":\"#X5MEMB\"") : 0;
    CHECK(a && b);
    const char *ae = a ? strchr(a, '}') : 0, *be = b ? strchr(b, '}') : 0;
    const char *an = a ? strstr(a, "\"nest\":true") : 0, *bn = b ? strstr(b, "\"nest\":true") : 0;
    CHECK(an && an < ae);           /* the admin's public group: yes */
    CHECK(!(bn && bn < be)); }      /* a member's: no */
  cap_clear();
  inbox_set("{\"command\":\"rooms_new\",\"rooms_convo\":\"#X5PUBA\"}");
  module_handle_event();
  CHECK(cap_contains("\"id\":\"xgfold:#X5PUBA\"") && cap_contains("New folder"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_new\",\"rooms_convo\":\"#X5MEMB\"}");
  module_handle_event();
  CHECK(!cap_contains("xgfold:"));
  CHECK(cap_contains("Only the group's admin can add folders"));
  mock_set_groups("[]");
}

TEST(a_group_room_learns_its_name_when_it_arrives_after_the_room) {
  fresh();
  mock_set_groups("[{\"call\":\"X5LATE\",\"nick\":\"\",\"role\":\"member\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(room_known("#X5LATE"));
  cap_clear();
  mock_set_groups("[{\"call\":\"X5LATE\",\"nick\":\"late\",\"role\":\"member\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  { const char *m = cap_find("ui.rooms.set"); CHECK(m && strstr(m, "late (X5LATE)")); }
  /* Nothing changed: the rail is not redrawn. */
  cap_clear();
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(!cap_find("ui.rooms.set"));
  mock_set_groups("[]");
}

TEST(a_closed_group_post_renders_from_either_shape_the_core_delivers) {
  fresh();
  member_of("X5ROOM");
  /* 13.11.3: a closed group's post is a PLAIN BROADCAST, so it arrives as a
   * heard packet (fields, no `content`) and must render like an open-group
   * bulletin -- not be dropped as "the other shape". The sealed/reassembled
   * shape (`content`) renders too. WHO may post is the core's decision at its
   * receive door (26.7); for a member, whatever reaches this wapp, it shows. */
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();

  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"gp0001\",\"type\":\"message\",\"from\":\"X1PEER\",\"to\":\"X5ROOM\",\"fields\":[[\"t\",\"message\"],[\"f\",\"X1PEER\"],[\"d\",\"X5ROOM\"],[\"m\",\"plain post\"]],\"scope\":\"global\",\"bearer\":\"lan\",\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 1);

  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"gm0001\",\"type\":\"message\",\"from\":\"9f\",\"call\":\"X1PEER\",\"sig\":\"verified\",\"to\":\"\",\"content\":\"content post\",\"title\":\"#X5ROOM\",\"ts\":1700000400,\"forUs\":true,\"bearer\":\"rns\",\"sealed\":false}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 1);
}

TEST(the_host_can_open_a_1to1_with_a_station_and_name_it) {
  fresh();
  /* Tapping "Message" on a device in the Mesh screen deep-links here: open a
   * conversation with that callsign, creating it if it has never existed, and
   * name it. A station heard on a radio has no key and no LXMF address — the
   * callsign is the whole address (6.3, 13.7), and the thread must appear
   * ready to type into. `convo_name` used to fall off the end of the dispatch
   * chain and be discarded. */
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X3DCK0\"}");
  module_handle_event();
  inbox_set("{\"command\":\"convo_name\",\"convo_name_id\":\"X3DCK0\","
            "\"convo_name\":\"X3DCK0 (mast)\"}");
  module_handle_event();

  /* The newest rail frame, not the one the open produced. */
  const char *rail = cap_nth(cap_n() - 1);
  CHECK(cap_contains("X3DCK0 (mast)"));
  CHECK(rail != 0);

  /* And it is a real conversation: a message typed into it renders as ours
   * and goes out addressed to that callsign — no key, no LXMF address, just
   * the callsign. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"X3DCK0\","
            "\"rooms_input\":\"are you awake\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 1);
  CHECK(cap_contains("\"dir\":\"out\""));
  CHECK(cap_contains("are you awake"));
}

TEST(a_shared_file_reaches_the_bubble_on_both_shapes_and_only_once) {
  fresh();
  member_of("X5ROOM");
  /* 7.7.7: the reference travels as the `file:` FIELD, outside the caption, so
   * it survives a sealed 1:1. The host draws an attachment from a token in the
   * message text, so the wapp puts it back there -- once. The wapp never sees
   * a byte and never asks for one: the CORE fetches, stores and reports. */
  const char *ref = "abcdefghijklmnopqrstuvwxyz0123456789_-ABCDE.jpg";

  /* The decoded shape (a 1:1), caption and file. */
  cap_clear();
  { char row[640];
    snprintf(row, sizeof(row),
      "{\"id\":\"fl0001\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X1PEER\","
      "\"sig\":\"verified\",\"to\":\"\",\"content\":\"look at this\",\"file\":\"%s\","
      "\"size\":\"18kB\",\"name\":\"beach.jpg\",\"title\":\"X1PEER\",\"ts\":1700000500,"
      "\"forUs\":true,\"bearer\":\"rns\",\"sealed\":false}", ref);
    event_push("xprs.message", row); }
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 1);
  CHECK(cap_contains("file:abcdefghijklmnopqrstuvwxyz0123456789_-ABCDE.jpg"));

  /* A picture sent with NO caption is still a message: there is no `m:` at
   * all, and requiring one dropped it silently. */
  cap_clear();
  { char row[640];
    snprintf(row, sizeof(row),
      "{\"id\":\"fl0002\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X1PEER\","
      "\"sig\":\"verified\",\"to\":\"\",\"content\":\"\",\"file\":\"%s\","
      "\"title\":\"X1PEER\",\"ts\":1700000600,\"forUs\":true,\"bearer\":\"rns\","
      "\"sealed\":false}", ref);
    event_push("xprs.message", row); }
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 1);

  /* The heard-packet shape (a group post): the field arrives in `fields`. */
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  cap_clear();
  { char row[700];
    snprintf(row, sizeof(row),
      "{\"id\":\"fl0003\",\"type\":\"message\",\"from\":\"X1PEER\",\"to\":\"X5ROOM\","
      "\"fields\":[[\"t\",\"message\"],[\"f\",\"X1PEER\"],[\"d\",\"X5ROOM\"],"
      "[\"file\",\"%s\"],[\"size\",\"18kB\"],[\"m\",\"in the group\"]],"
      "\"scope\":\"global\",\"bearer\":\"lan\",\"sig\":\"verified\"}", ref);
    event_push("xprs.message", row); }
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 1);
  CHECK(cap_contains("file:abcdefghijklmnopqrstuvwxyz0123456789_-ABCDE.jpg"));

  /* An older build left the token in the caption. It must not end up twice. */
  cap_clear();
  { char row[700];
    snprintf(row, sizeof(row),
      "{\"id\":\"fl0004\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X1PEER\","
      "\"sig\":\"verified\",\"to\":\"\",\"content\":\"here file:%s\",\"file\":\"%s\","
      "\"title\":\"X1PEER\",\"ts\":1700000700,\"forUs\":true,\"bearer\":\"rns\","
      "\"sealed\":false}", ref, ref);
    event_push("xprs.message", row); }
  module_handle_event();
  { const char *t = cap_find("ui.convo.msg"); int n = 0;
    CHECK(t != 0);
    for (const char *h = strstr(t, "file:abcdefg"); h; h = strstr(h + 1, "file:abcdefg")) n++;
    CHECK(n == 1); }
}

TEST(a_message_read_live_in_the_open_room_flushes_its_receipt_now) {
  fresh();
  mock_reads_clear();
  /* Open the conversation, THEN a reply arrives while it is on screen. It is
   * read the instant it lands, so its s:read must fire now — not only on the
   * next open. */
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  mock_reads_clear();
  event_push("xprs.message",
    "{\"id\":\"rl0001\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X1PEER\",\"sig\":\"verified\",\"to\":\"\",\"content\":\"live one\",\"title\":\"X1PEER\",\"ts\":1700000200,\"forUs\":true,\"bearer\":\"rns\",\"sealed\":false}");
  module_handle_event();
  CHECK(mock_reads_count() == 1);
  CHECK(strstr(mock_reads(), "[rl0001]") != 0);

  /* A message for a DIFFERENT (not-open) room is not flushed on arrival. */
  mock_reads_clear();
  event_push("xprs.message",
    "{\"id\":\"rl0002\",\"type\":\"message\",\"from\":\"1234abcd\",\"call\":\"X3OTHR\",\"sig\":\"verified\",\"to\":\"\",\"content\":\"elsewhere\",\"title\":\"X3OTHR\",\"ts\":1700000300,\"forUs\":true,\"bearer\":\"rns\",\"sealed\":false}");
  module_handle_event();
  CHECK(mock_reads_count() == 0);
}

TEST(opening_a_thread_acks_read_for_older_unacked_messages_too) {
  fresh();
  mock_reads_clear();
  /* Three inbound messages arrive while the thread is CLOSED (older, unread). */
  const char *ids[3] = { "old001", "old002", "old003" };
  for (int i = 0; i < 3; i++) {
    char row[512];
    snprintf(row, sizeof(row),
      "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X1PEER\",\"sig\":\"verified\",\"to\":\"\",\"content\":\"m%d\",\"title\":\"X1PEER\",\"ts\":170000000%d,\"forUs\":true,\"bearer\":\"rns\",\"sealed\":false}",
      ids[i], i, i);
    event_push("xprs.message", row);
    module_handle_event();
  }
  CHECK(mock_reads_count() == 0);  /* closed: nothing acked yet */

  /* Opening the thread acks read for ALL of them, not just the last. */
  mock_reads_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(mock_reads_count() == 3);
  CHECK(strstr(mock_reads(), "[old001]") != 0);
  CHECK(strstr(mock_reads(), "[old002]") != 0);
  CHECK(strstr(mock_reads(), "[old003]") != 0);

  /* Reopening acks nothing: read_sent marks them done, no re-ask. */
  mock_reads_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(mock_reads_count() == 0);
}

/* A bridged Meshtastic message carries its network (for the tag beside the
 * bearer) and its §13 relay path (who carried it here, for the info dialog). */
TEST(a_bridged_meshtastic_message_carries_its_network_and_relay_path) {
  fresh();
  char row[1200];
  snprintf(row, sizeof(row),
    "{\"id\":\"mt0001\",\"type\":\"message\",\"from\":\"MT66B7F06F\",\"to\":\"\","
    "\"fields\":[[\"t\",\"message\"],[\"f\",\"MT66B7F06F\"],[\"ts\",\"2026-09-04_10:00:00\"],[\"m\",\"ola malta\"]],"
    "\"forUs\":false,\"sealed\":false,\"scope\":\"global\","
    "\"bearer\":\"ble\",\"via\":\"X3SEP2\",\"sig\":\"\"}");
  event_push("xprs.message", row);
  module_handle_event();
  const char *m = cap_find("ui.convo.msg");
  CHECK(m && strstr(m, "\"from\":\"MT66B7F06F\""));
  /* One label: the network. Who handed it over is on the Info page. */
  CHECK(m && !strstr(m, "\"via\":"));
  CHECK(m && strstr(m, "\"net\":\"Meshtastic\""));  /* the tag beside it */
  CHECK(m && strstr(m, "\"path\":\"X3SEP2\""));      /* who carried it here */
  /* One of ours carries no net tag and (heard direct) no path. */
  cap_clear();
  local_packet("X1PEER", "ours01", "hi", "global");
  const char *o = cap_find("ui.convo.msg");
  CHECK(o && !strstr(o, "\"net\":"));
}


/* ── A message that waits for its recipient's key (XPRS.md 6.2, 6.4) ───── */

extern int32_t (*g_hk_message)(const char*,uint32_t,const char*,uint32_t,uint32_t,char*,uint32_t);
static char g_nokey_last_priv[8];
/* The core with no key for X1PEER: asked to wait (bit 1), it keeps the words
 * and names them with a held id; asked for the open form, it sends. */
static int32_t nokey_message(const char* to,uint32_t tl,const char* t,uint32_t l,uint32_t priv,char* id,uint32_t cap){
  (void)to;(void)tl;(void)t;(void)l;
  snprintf(g_nokey_last_priv,sizeof(g_nokey_last_priv),"%u",priv);
  if (priv & 1) {
    if (!(priv & 2)) return -1;
    snprintf(id,cap,"hold01");
    return 4;
  }
  snprintf(id,cap,"plain1");
  return 2;
}

TEST(a_message_without_a_key_waits_in_the_outbox_and_moves_when_it_goes) {
  fresh();
  g_hk_message = nokey_message;
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"X1PEER\",\"rooms_input\":\"wait for me\"}");
  module_handle_event();
  /* Asked sealed, and asked to wait rather than be refused. */
  CHECK(strcmp(g_nokey_last_priv, "3") == 0);
  /* The words are on screen, marked as waiting -- never "not sent". */
  { const char *m = find_msg("hold01");
    CHECK(m && strstr(m, "wait for me") && strstr(m, "\"status\":\"key\"")); }
  CHECK(!cap_contains("NOT sent"));
  /* Said once, with the person's one choice offered. */
  CHECK(cap_contains("\"id\":\"keyplain:X1PEER\"") && cap_contains("\"value\":\"plain\""));
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"X1PEER\",\"rooms_input\":\"and me\"}");
  module_handle_event();
  CHECK(!cap_contains("keyplain:"));
  /* The key arrived and the core sealed and sent it: the bubble moves to the
   * identifier a receipt will name, sealed. */
  cap_clear();
  event_push("xprs.status.tx", "{\"id\":\"hold01\",\"peer\":\"X1PEER\",\"state\":\"sent\",\"newId\":\"abc123\",\"sealed\":true}");
  module_handle_event();
  CHECK(cap_contains("\"type\":\"ui.convo.remove\"") && cap_contains("\"key\":\"hold01\""));
  { const char *m = find_msg("abc123");
    CHECK(m && strstr(m, "wait for me") && strstr(m, "\"enc\":true") && strstr(m, "\"status\":\"sent\"")); }
  /* ...and a receipt naming the real id ticks it. */
  cap_clear();
  event_push("xprs.status.tx", "{\"id\":\"abc123\",\"peer\":\"X1PEER\",\"state\":\"delivered\"}");
  module_handle_event();
  CHECK(cap_contains("\"rid\":\"abc123\"") && cap_contains("\"status\":\"delivered\""));
  g_hk_message = 0;
}

TEST(a_waiting_message_can_be_sent_in_the_open_instead) {
  fresh();
  g_hk_message = nokey_message;
  mock_edit_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"X1PEER\",\"rooms_input\":\"go now\"}");
  module_handle_event();
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"keyplain:X1PEER\",\"prompt_value\":\"plain\"}");
  module_handle_event();
  /* Taken back from the core's outbox (nothing had been aired), then sent
   * in the open: still signed, readable by anyone who carries it. */
  CHECK(strcmp(mock_withdraw_ask(), "X1PEER|hold01") == 0);
  CHECK(strcmp(g_nokey_last_priv, "0") == 0);
  { const char *m = find_msg("plain1");
    CHECK(m && strstr(m, "go now") && strstr(m, "\"plain\":true") && !strstr(m, "\"enc\":true")); }
  CHECK(cap_contains("\"key\":\"hold01\""));
  /* Keeping the wait sends nothing. */
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"X1PEER\",\"rooms_input\":\"later\"}");
  module_handle_event();
  mock_edit_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"keyplain:X1PEER\",\"prompt_value\":\"wait\"}");
  module_handle_event();
  CHECK(mock_withdraw_ask()[0] == 0);
  /* And one message from its own menu. */
  inbox_set("{\"command\":\"rooms_sendplain\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"hold01\"}");
  module_handle_event();
  CHECK(strcmp(mock_withdraw_ask(), "X1PEER|hold01") == 0);
  g_hk_message = 0;
}

TEST(tapping_a_member_opens_a_conversation_not_a_block_prompt) {
  fresh();
  cap_clear();
  inbox_set("{\"command\":\"members_tap\",\"members_id\":\"go:X1PEER\"}");
  module_handle_event();
  CHECK(!cap_contains("\"id\":\"prof:"));
  CHECK(cap_contains("X1PEER"));
  /* The old profile command no longer answers with a Block-only prompt. */
  cap_clear();
  inbox_set("{\"command\":\"profile\",\"profile_call\":\"X1PEER\"}");
  module_handle_event();
  CHECK(!cap_contains("ui.prompt"));
}

TEST(the_admin_removes_a_member_after_asking_twice) {
  fresh();
  mock_set_groups("[{\"call\":\"X5MINE\",\"nick\":\"mine\",\"role\":\"admin\"},"
                  " {\"call\":\"X5SUB1\",\"nick\":\"sub\",\"role\":\"admin\",\"parent\":\"X5MINE\"}]");
  mock_set_roster("[{\"call\":\"X1PEER\",\"role\":\"member\",\"state\":\"member\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#X5MINE\"}");
  module_handle_event();
  /* The admin's tap on a member offers a choice, not a chat at once. */
  cap_clear();
  inbox_set("{\"command\":\"members_tap\",\"members_id\":\"go:X1PEER\"}");
  module_handle_event();
  { const char *m = cap_find("ui.prompt");
    CHECK(m && strstr(m, "xgmem:#X5MINE|X1PEER") && strstr(m, "Remove from group")); }
  /* Remove is asked again: it goes on the group's record. */
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgmem:#X5MINE|X1PEER\",\"prompt_value\":\"rm\"}");
  module_handle_event();
  { const char *m = cap_find("ui.prompt");
    CHECK(m && strstr(m, "xgrm:#X5MINE|X1PEER") && strstr(m, "\"confirm\":\"Remove\"")); }
  CHECK(mock_removed()[0] == 0);
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgrm:#X5MINE|X1PEER\"}");
  module_handle_event();
  /* The group, then its folder: the last call is the folder's. */
  CHECK(strcmp(mock_removed(), "X5SUB1:X1PEER") == 0);
  CHECK(cap_contains("Removed X1PEER"));
}

TEST(a_member_leaves_and_the_group_goes_from_the_list) {
  fresh();
  mock_set_groups("[{\"call\":\"X5MEMB\",\"nick\":\"memb\",\"role\":\"member\"}]");
  mock_set_roster("[{\"call\":\"X1SELF\",\"role\":\"member\",\"state\":\"member\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(room_known("#X5MEMB"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#X5MEMB\"}");
  module_handle_event();
  { const char *m = cap_find("ui.members.set");
    CHECK(m && strstr(m, "\"id\":\"leave\"") && !strstr(m, "\"id\":\"inv\"")); }
  cap_clear();
  inbox_set("{\"command\":\"members_action\",\"members_id\":\"leave\"}");
  module_handle_event();
  { const char *m = cap_find("ui.prompt"); CHECK(m && strstr(m, "xgleave:#X5MEMB")); }
  CHECK(mock_left()[0] == 0);
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgleave:#X5MEMB\"}");
  module_handle_event();
  CHECK(strcmp(mock_left(), "X5MEMB") == 0);
  CHECK(cap_contains("You left"));
}

TEST(a_removed_member_is_told_and_reads_only_what_is_public) {
  fresh();
  member_of("X5ROOM");
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  /* The admin removes us: the core's answer no longer lists us as a member. */
  cap_clear();
  mock_set_groups("[{\"call\":\"X5ROOM\",\"nick\":\"room\",\"role\":\"none\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(cap_contains("You are no longer a member of this group"));
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"gp0009\",\"type\":\"message\",\"from\":\"X1PEER\",\"to\":\"X5ROOM\",\"fields\":[[\"t\",\"message\"],[\"f\",\"X1PEER\"],[\"d\",\"X5ROOM\"],[\"m\",\"said in the open\"]],\"scope\":\"global\",\"bearer\":\"lan\",\"sig\":\"verified\"}");
  module_handle_event();
  /* A post in the clear is public (10.7.1): anybody reads it. */
  CHECK(cap_contains("said in the open"));
  /* A private group's post opened by the core reaches members only. */
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"gp0010\",\"type\":\"message\",\"call\":\"X1PEER\",\"from\":\"X1PEER\",\"title\":\"#X5ROOM\",\"to\":\"#X5ROOM\",\"content\":\"sealed words\",\"sig\":\"verified\",\"sealed\":true}");
  module_handle_event();
  CHECK(!cap_contains("sealed words"));
}

TEST(a_folder_names_its_group_and_an_invitation_says_so) {
  fresh();
  cap_clear();
  mock_set_groups("[{\"call\":\"X5FAMY\",\"nick\":\"Family\",\"role\":\"member\"},"
                  " {\"call\":\"X5TRVL\",\"nick\":\"Travel\",\"role\":\"member\",\"parent\":\"X5FAMY\"},"
                  " {\"call\":\"X5OTHR\",\"nick\":\"Choir\",\"role\":\"invited\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(cap_contains("Family \xE2\x80\xBA Travel"));
  CHECK(cap_contains("Invitation: tap to answer"));
  /* Joined, on another device or before a reinstall: the line goes. */
  cap_clear();
  mock_set_groups("[{\"call\":\"X5OTHR\",\"nick\":\"Choir\",\"role\":\"member\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  { const char *u = cap_find("\"id\":\"#X5OTHR\"");
    CHECK(u && !strstr(u, "Invitation: tap to answer")); }
  mock_set_groups("[]");
}

/* A folder is kept with its group's archives and belongs to the group's
 * people: nobody holds a role in it one by one. Its room is there for a
 * member of the group, who may post in it, and for somebody invited to the
 * group, who reads it like the group; an outsider's folder gets no room. */
TEST(a_folder_belongs_to_the_people_of_its_group) {
  fresh();
  mock_set_groups("[{\"call\":\"X5FAMY\",\"nick\":\"Family\",\"role\":\"member\"},"
                  " {\"call\":\"X5TRVL\",\"nick\":\"Travel\",\"role\":\"none\",\"parent\":\"X5FAMY\"},"
                  " {\"call\":\"X5CHOR\",\"nick\":\"Choir\",\"role\":\"invited\"},"
                  " {\"call\":\"X5SONG\",\"nick\":\"Songs\",\"role\":\"none\",\"parent\":\"X5CHOR\"},"
                  " {\"call\":\"X5STRA\",\"nick\":\"Club\",\"role\":\"none\"},"
                  " {\"call\":\"X5NEWS\",\"nick\":\"News\",\"role\":\"none\",\"parent\":\"X5STRA\"}]");
  /* A Telegram line carried into the folder before its room was made. */
  mock_set_history(
    "[{\"ts\":1700000000,\"bearer\":\"rns\",\"from\":\"TG512345678\",\"to\":\"X5TRVL\",\"type\":\"message\",\"id\":\"tg0001\",\"own\":false,\"sig\":\"unsigned\",\"carried\":\"telegram\",\"wire\":\"t:message f:TG512345678 d:X5TRVL ts:2026-12-19_10:00:00 m:train tickets booked\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(room_known("#X5TRVL"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5TRVL\"}");
  module_handle_event();
  CHECK(cap_contains("train tickets booked"));
  { const char *b = cap_find("ui.convo.msg"); CHECK(b && strstr(b, "train tickets booked") && strstr(b, "telegram")); }
  CHECK(room_known("#X5SONG"));
  CHECK(!room_known("#X5NEWS"));
  /* Its words land there. */
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"tr0001\",\"type\":\"message\",\"from\":\"X1BEA\",\"to\":\"X5SONG\",\"fields\":[[\"t\",\"message\"],[\"f\",\"X1BEA\"],[\"d\",\"X5SONG\"],[\"m\",\"rehearsal moved to friday\"]],\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(cap_contains("rehearsal moved to friday"));
}

/* A group silenced is silenced with its folders: the switch is the group's,
 * and a folder (a topic) is that group's traffic. A folder's words are
 * stored and counted on its own row, raise no notification and stay out of
 * the launcher badge. The folder keeps a switch of its own for the other way
 * round: a folder turned off in a group that notifies. */
TEST(a_silenced_group_is_silent_with_its_folders) {
  fresh();
  mock_set_groups("[{\"call\":\"X5FAMY\",\"nick\":\"Family\",\"role\":\"member\"},"
                  " {\"call\":\"X5TRVL\",\"nick\":\"Travel\",\"role\":\"none\",\"parent\":\"X5FAMY\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  CHECK(room_known("#X5FAMY") && room_known("#X5TRVL"));
  /* Both notify by default. */
  cap_clear();
  group_packet("X1BEA", "fam001", "X5TRVL", "tickets are booked");
  CHECK(cap_count("\"type\":\"notify\"") == 1);
  /* The person silences the group. */
  inbox_set("{\"command\":\"rooms_notify\",\"rooms_convo\":\"#X5FAMY\"}");
  module_handle_event();
  CHECK(!room_notifies("#X5FAMY"));
  cap_clear();
  group_packet("X1BEA", "fam002", "X5FAMY", "words in the group");
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  cap_clear();
  group_packet("X1BEA", "fam003", "X5TRVL", "words in its folder");
  CHECK(cap_count("ui.convo.msg") == 1);              /* kept and shown */
  CHECK(cap_count("\"type\":\"notify\"") == 0);       /* but quiet */
  { const char *u = 0;                  /* nothing of a silent room counts */
    for (int i = cap_n() - 1; i >= 0 && !u; i--) if (strstr(cap_nth(i), "\"type\":\"unread\"")) u = cap_nth(i);
    CHECK(u && strstr(u, "\"count\":0")); }
  { const char *u = cap_find("ui.convo.upsert");
    CHECK(u && strstr(u, "#X5TRVL") && strstr(u, "\"muted\":true")); }
  /* The folder's own switch, the other way: on again inside a silent group. */
  inbox_set("{\"command\":\"rooms_notify\",\"rooms_convo\":\"#X5TRVL\"}");
  module_handle_event();
  CHECK(room_notifies("#X5TRVL") && !room_notifies("#X5FAMY"));
  cap_clear();
  group_packet("X1BEA", "fam004", "X5TRVL", "the folder speaks again");
  CHECK(cap_count("\"type\":\"notify\"") == 1);
  /* The group turned on again: the folder follows it, as it follows a
   * group that was never touched. */
  inbox_set("{\"command\":\"rooms_notify\",\"rooms_convo\":\"#X5FAMY\"}");
  module_handle_event();
  CHECK(room_notifies("#X5FAMY") && room_notifies("#X5TRVL"));
}

/* "Mark all as read" on a row of the list: the group and its folders read
 * as seen without being opened, another group keeps what waits in it, and
 * the launcher's count follows. */
static const char *last_with(const char *a, const char *b) {
  for (int i = cap_n() - 1; i >= 0; i--)
    if (strstr(cap_nth(i), a) && strstr(cap_nth(i), b)) return cap_nth(i);
  return 0;
}
static int unread_said(void) {
  const char *u = last_with("\"type\":\"unread\"", "\"count\":");
  return u ? atoi(strstr(u, "\"count\":") + 8) : -1;
}
TEST(mark_all_as_read_clears_a_group_and_its_folders_only) {
  fresh();
  mock_set_groups("[{\"call\":\"X5FAMY\",\"nick\":\"Family\",\"role\":\"member\"},"
                  " {\"call\":\"X5TRVL\",\"nick\":\"Travel\",\"role\":\"none\",\"parent\":\"X5FAMY\"},"
                  " {\"call\":\"X5WORK\",\"nick\":\"Work\",\"role\":\"member\"}]");
  event_push("core.groups", "{}");
  module_handle_event();
  group_packet("X1BEA", "mr0001", "X5FAMY", "words in the group");
  group_packet("X1BEA", "mr0002", "X5TRVL", "words in its folder");
  group_packet("X1BEA", "mr0003", "X5TRVL", "more in its folder");
  group_packet("X1BEA", "mr0004", "X5WORK", "words somewhere else");
  int before = unread_said();
  CHECK(before >= 4);
  cap_clear();
  inbox_set("{\"command\":\"rooms_markread\",\"rooms_convo\":\"#X5FAMY\"}");
  module_handle_event();
  { const char *u = last_with("ui.convo.upsert", "\"id\":\"#X5FAMY\""); CHECK(u && strstr(u, "\"unread\":0")); }
  { const char *u = last_with("ui.convo.upsert", "\"id\":\"#X5TRVL\""); CHECK(u && strstr(u, "\"unread\":0")); }
  CHECK(!last_with("ui.convo.upsert", "\"id\":\"#X5WORK\""));       /* untouched */
  CHECK(unread_said() == 1);             /* only what waits somewhere else */
  /* Nothing waits there any more: a second time says nothing. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_markread\",\"rooms_convo\":\"#X5FAMY\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.upsert") == 0);
  /* The next words count from one again. */
  cap_clear();
  group_packet("X1BEA", "mr0005", "X5TRVL", "after the reading");
  { const char *u = last_with("ui.convo.upsert", "\"id\":\"#X5TRVL\""); CHECK(u && strstr(u, "\"unread\":1")); }
}

TEST(a_heart_that_came_before_its_message_shows_when_the_message_lands) {
  fresh();
  member_of("X5ROOM");
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  /* A late joiner's catch-up is newest first: the like arrives first. */
  event_push("xprs.reaction",
    "{\"id\":\"rx09\",\"type\":\"reaction\",\"from\":\"X1PEER\",\"to\":\"X5ROOM\",\"fields\":[[\"t\",\"reaction\"],[\"f\",\"X1PEER\"],[\"d\",\"X5ROOM\"],[\"r\",\"ab12cd\"],[\"add\",\"like\"]],\"sig\":\"verified\"}");
  module_handle_event();
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"ab12cd\",\"type\":\"message\",\"call\":\"X1BEA\",\"from\":\"X1BEA\",\"title\":\"#X5ROOM\",\"to\":\"#X5ROOM\",\"content\":\"lunch on sunday\",\"sig\":\"verified\",\"sealed\":true}");
  module_handle_event();
  CHECK(cap_contains("lunch on sunday"));
  { const char *r = cap_find("ui.convo.react"); CHECK(r && strstr(r, "ab12cd") && strstr(r, "X1PEER")); }
}

TEST(joining_an_open_group_follows_it_and_deleting_it_lets_go) {
  fresh();
  inbox_set("{\"command\":\"searchall_tap\",\"searchall_id\":\"go:#PICNIC\"}");
  module_handle_event();
  CHECK(room_known("#PICNIC"));
  CHECK(strcmp(mock_follow(), "PICNIC:1") == 0);
  inbox_set("{\"command\":\"rooms_delete\",\"rooms_convo\":\"#PICNIC\"}");
  module_handle_event();
  CHECK(strcmp(mock_follow(), "PICNIC:0") == 0);
  /* A room by range, or a closed group, is not followed this way. */
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(strcmp(mock_follow(), "PICNIC:0") == 0);
}

TEST(a_reply_in_an_open_group_names_its_parent_in_r_and_keeps_every_word) {
  fresh();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#PICNIC\"}");
  module_handle_event();
  cap_clear(); mock_clear_wire();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#PICNIC\",\"rooms_parent\":\"c51151\",\"rooms_input\":\"Great, I will bring a frisbee\"}");
  module_handle_event();
  const char *w = mock_last_wire();
  CHECK(w && wis(w, "d", "PICNIC") && wis(w, "r", "c51151"));
  CHECK(w && wis(w, "m", "Great, I will bring a frisbee"));
  CHECK(w && !strstr(w, "+c51151"));
  CHECK(cap_contains("Great, I will bring a frisbee"));
}

TEST(a_request_to_join_reaches_the_moderator_who_accepts_it) {
  fresh();
  mock_set_groups("[{\"call\":\"X5ROOM\",\"nick\":\"room\",\"role\":\"mod\",\"public\":true}]");
  event_push("core.groups", "{}");
  module_handle_event();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"rq0001\",\"type\":\"message\",\"from\":\"X1NEW\",\"to\":\"X5ROOM\",\"request\":true,\"fields\":[[\"t\",\"message\"],[\"f\",\"X1NEW\"],[\"d\",\"X5ROOM\"],[\"m\",\"may I join?\"]],\"scope\":\"global\",\"bearer\":\"lan\",\"sig\":\"verified\"}");
  module_handle_event();
  /* Not a post: a note, and a row in the member panel. */
  CHECK(cap_contains("X1NEW asks to join: may I join?"));
  /* The same request heard again (another bearer, a replay) is one request. */
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"rq0001\",\"type\":\"message\",\"from\":\"X1NEW\",\"to\":\"X5ROOM\",\"request\":true,\"fields\":[[\"t\",\"message\"],[\"f\",\"X1NEW\"],[\"d\",\"X5ROOM\"],[\"m\",\"may I join?\"]],\"scope\":\"global\",\"bearer\":\"rns\",\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(!cap_contains("asks to join"));
  mock_set_roster("[{\"call\":\"X1SELF\",\"role\":\"mod\",\"state\":\"member\"}]");
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  { const char *m = cap_find("ui.members.set");
    CHECK(m && strstr(m, "req:X1NEW") && strstr(m, "\"id\":\"inv\"") && strstr(m, "public: anyone reads")); }
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgreq:#X5ROOM|X1NEW\",\"prompt_value\":\"yes\"}");
  module_handle_event();
  CHECK(strcmp(mock_invited(), "X5ROOM:X1NEW") == 0);
  { const char *m = cap_find("ui.members.set"); CHECK(m && !strstr(m, "req:X1NEW")); }
  /* Answered, then a late copy of the same words: still answered. */
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"rq0002\",\"type\":\"message\",\"from\":\"X1NEW\",\"to\":\"X5ROOM\",\"request\":true,\"fields\":[[\"t\",\"message\"],[\"f\",\"X1NEW\"],[\"d\",\"X5ROOM\"],[\"m\",\"may I join?\"]],\"scope\":\"global\",\"bearer\":\"lan\",\"sig\":\"verified\"}");
  module_handle_event();
  CHECK(!cap_contains("asks to join"));
}

TEST(a_new_group_is_public_unless_the_toggle_says_private) {
  fresh();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgnew:\",\"prompt_input\":\"Choir\"}");
  module_handle_event();
  CHECK(mock_private()[0] == 0);
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgnew:\",\"prompt_input\":\"Secret\",\"prompt_toggle\":true}");
  module_handle_event();
  CHECK(strstr(mock_private(), ":1") != 0);
}

TEST(info_tells_the_words_versions_and_how_the_packet_travelled) {
  fresh();
  dm("X1PEER", "aa1111", "the first words", 1, "", "", "verified", 1700000000);
  dm("X1PEER", "aa2222", "the better words", 1, "aa1111", "", "verified", 1700000100);
  mock_set_history(
    "[{\"id\":\"aa1111\",\"ts\":1700000000,\"heardTs\":1700000042,\"bearer\":\"ble\",\"rssi\":-71,"
    "\"from\":\"X1PEER\",\"to\":\"X1SELF\",\"type\":\"message\",\"sig\":\"verified\",\"heard\":3,"
    "\"wire\":\"t:message f:X1PEER d:X1SELF ts:2023-11-14_22:13:20 via:X3RLY7,X32DVA n:1/2 sig:abc x:QQ\"}]");
  cap_clear();
  inbox_set("{\"command\":\"rooms_info\",\"rooms_convo\":\"X1PEER\",\"rooms_mid\":\"aa1111\"}");
  module_handle_event();
  const char *m = cap_find("\"type\":\"ui.convo.info\"");
  CHECK(m != 0);
  if (m) {
    CHECK(strstr(m, "\"mid\":\"aa1111\""));
    CHECK(strstr(m, "the first words"));              /* the original */
    CHECK(strstr(m, "the better words"));             /* and its correction */
    CHECK(strstr(m, "\"relays\":\"X3RLY7,X32DVA\""));  /* who carried it */
    CHECK(strstr(m, "\"bearer\":\"ble\"") && strstr(m, "\"rssi\":-71"));
    CHECK(strstr(m, "\"heard\":3"));
    CHECK(strstr(m, "\"parts\":\"1/2\""));
    CHECK(strstr(m, "\"signed\":true") && strstr(m, "\"sealedWire\":true"));
    /* Its size, counted from the core's parse: what the wire takes. */
    { char want[32]; snprintf(want, sizeof(want), "\"bytes\":%u",
        (unsigned)strlen("t:message f:X1PEER d:X1SELF ts:2023-11-14_22:13:20 via:X3RLY7,X32DVA n:1/2 sig:abc x:QQ"));
      CHECK(strstr(m, want)); }
    CHECK(!strstr(m, "\"wire\""));                    /* no wire reaches the wapp */
  }
  mock_set_history("[]");
}

/* Sent again (rooms_repeat): the archived packet goes back to the core as
 * the core parsed it, its JSON form, signature included; never a wire. */
/* XPRS.md 9.11.5: words a radio heard. The core says which network and which
 * frequency (carriedName, carriedFreq); the bubble wears it, the words stay the
 * sender's own, and a reload says the same. */
static void radio_packet(const char *id, const char *from, const char *more, const char *bearer) {
  static char row[900];
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"%s\",\"to\":\"\",\"scope\":\"regional\",\"inRange\":true,%s"
    "\"bearer\":\"%s\",\"sig\":\"unsigned\",\"forUs\":false,\"sealed\":false,"
    "\"fields\":[[\"t\",\"message\"],[\"f\",\"%s\"],[\"ts\",\"2026-12-30_12:00:00\"],[\"m\",\"on my way\"]]}", id, from, more, bearer, from);
  event_push("xprs.message", row);
  module_handle_event();
}
TEST(words_a_radio_heard_say_which_network_and_frequency) {
  fresh();
  radio_packet("ra0001", "CT1ABC-9", "\"carried\":\"aprs\",\"carriedName\":\"APRS\",\"carriedLink\":\"vhf\",\"carriedFreq\":\"144.800MHz\",\"via\":\"X3NODE\",", "lan");
  CHECK(cap_contains("\"net\":\"APRS\"") && !cap_contains("\"via\":\"via X3NODE\"") && !cap_contains("144.800"));
  CHECK(cap_contains("\"text\":\"on my way\""));
  cap_clear();
  /* One of ours, heard on the frequency itself: the band once, not twice. */
  radio_packet("ra0002", "CT7ME", "\"carried\":\"\",\"freq\":\"144.800MHz\",\"via\":\"\",", "vhf");
  CHECK(!cap_contains("\"net\":") && !cap_contains("\"via\":"));
  cap_clear();
  /* A network the callsign names, and no frequency: as before. */
  radio_packet("ra0003", "X1PEER", "\"carried\":\"\",\"via\":\"\",", "lan");
  CHECK(!cap_contains("\"net\":") && !cap_contains("\"via\":") && cap_contains("\"bearer\":\"lan\""));
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#REGIONAL\"}"); module_handle_event();
  CHECK(cap_contains("\"net\":\"APRS\"") && !cap_contains("\"net\":\"VHF\""));
  /* The Info page has the rest, for theirs and for ours alike. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_info\",\"rooms_convo\":\"#REGIONAL\",\"rooms_mid\":\"ra0001\"}"); module_handle_event();
  CHECK(cap_contains("ui.convo.info") && cap_contains("\"net\":\"APRS\"") && cap_contains("\"heardOn\":\"144.800 MHz\"") && cap_contains("\"carried\":true"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_info\",\"rooms_convo\":\"#REGIONAL\",\"rooms_mid\":\"ra0002\"}"); module_handle_event();
  CHECK(!cap_contains("\"net\":") && cap_contains("\"heardOn\":\"144.800 MHz \xc2\xb7 VHF\"") && !cap_contains("\"carried\":true"));
  /* A simulated radio says so. */
  radio_packet("ra0004", "CT1ABC-9", "\"carried\":\"aprs\",\"carriedName\":\"APRS\",\"carriedLink\":\"vhf\",\"carriedFreq\":\"144.800MHz\",\"carriedSim\":true,\"via\":\"X3NODE\",", "vhf");
  cap_clear();
  inbox_set("{\"command\":\"rooms_info\",\"rooms_convo\":\"#REGIONAL\",\"rooms_mid\":\"ra0004\"}"); module_handle_event();
  CHECK(cap_contains("\"heardOn\":\"144.800 MHz \xc2\xb7 simulated\""));
}

/* The core refuses an answer to somebody on licensed radio from a person with
 * no issued callsign: said in the room, in words, and nothing is shown as sent. */
TEST(an_answer_that_needs_a_licence_is_refused_with_the_reason) {
  fresh();
  radio_packet("ra0011", "CT1ABC-9", "\"carried\":\"aprs\",\"carriedOpen\":true,\"carriedName\":\"APRS\",\"carriedLink\":\"vhf\",\"carriedFreq\":\"144.800MHz\",\"via\":\"X3NODE\",", "lan");
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#REGIONAL\"}"); module_handle_event();
  cap_clear();
  mock_set_post_rc(-4);
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#REGIONAL\",\"rooms_input\":\"I am here\",\"rooms_parent\":\"ra0011\"}"); module_handle_event();
  mock_set_post_rc(0);
  CHECK(cap_contains("licensed callsign") && cap_contains("\"sys\":true"));
  CHECK(!cap_contains("\"text\":\"I am here\""));
}

/* Read back from the archive (a wapp newly installed, a room emptied), a message
 * says what it said when it arrived: the sender with the extension, the network,
 * the frequency, who heard it. */
TEST(a_radio_message_read_back_says_the_same) {
  fresh();
  mock_set_history(
    "[{\"id\":\"rb0001\",\"ts\":1700000000,\"bearer\":\"vhf\",\"from\":\"CT1ABC\",\"to\":\"\",\"type\":\"message\",\"own\":false,"
    "\"sig\":\"unsigned\",\"scope\":\"regional\",\"carried\":\"aprs\",\"carriedName\":\"APRS\",\"carriedOpen\":true,"
    "\"carriedLink\":\"vhf\",\"carriedFreq\":\"144.800MHz\","
    "\"wire\":\"t:message f:CT1ABC-9 ts:2023-11-14_22:13:20 scope:regional link:vhf freq:144.800MHz znet:aprs via:X3NODE m:on my way\"}]");
  module_destroy(); cap_clear();
  module_init(); module_handle_event();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#REGIONAL\"}"); module_handle_event();
  CHECK(cap_contains("\"mid\":\"rb0001\"") && cap_contains("\"from\":\"CT1ABC-9\""));
  CHECK(cap_contains("\"net\":\"APRS\"") && !cap_contains("\"via\":\"via X3NODE\"") && !cap_contains("144.800"));
  CHECK(!cap_contains("carried:aprs") && cap_contains("\"auth\":\"open:aprs\""));
  mock_set_history("[]");
}

/* A room file of an earlier build: it has messages, and says it is up to date.
 * The empty rooms of the tests above never see that (2026-12-30: a column was
 * added without raising ROOM_SCHEMA, every test passed, and on a real profile
 * each room was empty and took nothing in). */
TEST(a_room_of_an_earlier_build_keeps_its_words_and_takes_new_ones) {
  fresh();
  { int h = db_open("rooms/_hREGIONAL.zx");
    CHECK(h >= 0);
    db_exec(h, "CREATE TABLE messages(seq INTEGER PRIMARY KEY AUTOINCREMENT, mid TEXT NOT NULL UNIQUE,"
               "dir TEXT NOT NULL, sender TEXT NOT NULL, ts INTEGER NOT NULL, body TEXT NOT NULL,"
               "parent TEXT NOT NULL DEFAULT '', via TEXT NOT NULL DEFAULT '', auth TEXT NOT NULL DEFAULT '',"
               "enc INTEGER NOT NULL DEFAULT 0, rid TEXT NOT NULL DEFAULT '', status TEXT NOT NULL DEFAULT '',"
               "sys INTEGER NOT NULL DEFAULT 0)", 0);
    static const char *const later[] = { "read_sent", "obf", "nver", "orphan", "deleted" };
    for (unsigned i = 0; i < sizeof(later) / sizeof(later[0]); i++) {
      char q[120]; snprintf(q, sizeof(q), "ALTER TABLE messages ADD COLUMN %s INTEGER NOT NULL DEFAULT 0", later[i]);
      db_exec(h, q, 0);
    }
    db_exec(h, "CREATE TABLE IF NOT EXISTS meta(k TEXT PRIMARY KEY, v TEXT)", 0);
    db_exec(h, "INSERT INTO meta(k,v) VALUES('schema','3')", 0);
    db_exec(h, "INSERT INTO messages(mid,dir,sender,ts,body) VALUES('old001','in','X1PEER',1700000000,'said last year')", 0);
    db_close(h); }
  radio_packet("ra0009", "CT1ABC-9", "\"carried\":\"aprs\",\"carriedName\":\"APRS\",\"carriedLink\":\"vhf\",\"carriedFreq\":\"144.800MHz\",\"via\":\"X3NODE\",", "lan");
  CHECK(cap_contains("\"mid\":\"ra0009\""));
  cap_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#REGIONAL\"}"); module_handle_event();
  CHECK(cap_contains("said last year") && cap_contains("\"mid\":\"ra0009\""));
}

TEST(a_repeat_hands_the_core_the_packet_it_parsed) {
  fresh();
  mock_set_history(
    "[{\"id\":\"rp0001\",\"ts\":1700000000,\"bearer\":\"ble\",\"from\":\"X1SELF\",\"to\":\"\","
    "\"type\":\"message\",\"own\":true,\"sig\":\"verified\","
    "\"wire\":\"t:message f:X1SELF ts:2023-11-14_22:13:20 scope:local sig:abcdef m:same words, again\"}]");
  mock_clear_wire();
  inbox_set("{\"command\":\"rooms_repeat\",\"rooms_mid\":\"rp0001\"}");
  module_handle_event();
  const char *w = mock_last_wire();
  CHECK(wjson(w));
  CHECK(wis(w, "t", "message") && wis(w, "f", "X1SELF") && wis(w, "scope", "local"));
  CHECK(wis(w, "m", "same words, again") && wis(w, "sig", "abcdef"));
  CHECK(cap_contains("Sent again"));
  mock_set_history("[]");
}

/* The Global room is too busy to interrupt anybody: a message there is
 * stored and counted on its own row, but raises no notification and stays
 * out of the launcher badge, until a person turns it on. Local and Regional
 * notify by default, and the same switch silences any room. */
TEST(the_global_room_is_quiet_until_a_person_asks) {
  fresh();
  local_packet("X1PEER", "ntf001", "global chatter", "global");
  CHECK(cap_count("ui.convo.msg") == 1);
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  CHECK(cap_contains("\"count\":0"));
  CHECK(cap_contains("\"id\":\"#GLOBAL\"") && cap_contains("\"muted\":true"));
  CHECK(!room_notifies("#GLOBAL"));
  CHECK(room_notifies("#LOCAL") && room_notifies("#REGIONAL"));
  cap_clear();
  local_packet("X1PEER", "ntf002", "regional words", "regional");
  CHECK(cap_count("\"type\":\"notify\"") == 1);
  { const char *u = cap_find("ui.convo.upsert");
    CHECK(u && strstr(u, "\"muted\":false")); }
  /* Turned on: Global notifies and counts like any room. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_notify\",\"rooms_convo\":\"#GLOBAL\"}");
  module_handle_event();
  CHECK(room_notifies("#GLOBAL"));
  CHECK(cap_contains("\"muted\":false"));
  CHECK(cap_contains("Notifications on for "));
  cap_clear();
  local_packet("X1PEER", "ntf003", "global again", "global");
  CHECK(cap_count("\"type\":\"notify\"") == 1);
  /* And off again. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_notify\",\"rooms_convo\":\"#GLOBAL\"}");
  module_handle_event();
  CHECK(!room_notifies("#GLOBAL"));
  CHECK(cap_contains("\"muted\":true"));
}

/* XPRS.md 7.5.2: a message naming this person notifies in any room, the
 * silenced Global too, says who named them, and stops when the person mutes
 * that callsign. An address, a longer callsign or lowercase is no mention. */
TEST(a_mention_notifies_through_a_silenced_room_until_its_sender_is_muted) {
  fresh();
  CHECK(mentions_me("thanks @X1TEST!") && mentions_me("@X1TEST-2 is up") &&
        mentions_me("(@X1TEST)"));
  CHECK(!mentions_me("mail me@X1TEST") && !mentions_me("@X1TESTER") &&
        !mentions_me("@X1TESTs") && !mentions_me("no one"));
  local_packet("X1PEER", "men001", "global chatter", "global");
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  cap_clear();
  local_packet("X1PEER", "men002", "ask @X1TEST about it", "global");
  CHECK(cap_count("\"type\":\"notify\"") == 1);
  CHECK(cap_contains("X1PEER mentioned you in Global chat"));
  CHECK(cap_contains("\"personal\":true}"));
  /* Muted: still stored and shown, no longer rung. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_mutementions\",\"rooms_call\":\"x1peer-3\",\"rooms_on\":\"1\"}");
  module_handle_event();
  CHECK(mention_muted("X1PEER"));
  CHECK(cap_contains("{\"type\":\"ui.chat.mutes\",\"calls\":[\"X1PEER\"]}"));
  cap_clear();
  local_packet("X1PEER", "men003", "@X1TEST again", "global");
  CHECK(cap_count("ui.convo.msg") == 1);
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  /* And unmuted. */
  inbox_set("{\"command\":\"rooms_mutementions\",\"rooms_call\":\"X1PEER\",\"rooms_on\":\"0\"}");
  module_handle_event();
  CHECK(!mention_muted("X1PEER"));
  cap_clear();
  local_packet("X1PEER", "men004", "@X1TEST once more", "global");
  CHECK(cap_count("\"type\":\"notify\"") == 1);
}

/* The composer's completions (7.5.2, 7.5.3): for `@`, who wrote in this
 * room, then the person's own chats and groups, then names the core knows;
 * for `#`, the person's open groups and rooms by range. Never themselves. */
TEST(the_composer_is_offered_people_and_groups_for_an_at_or_hash_word) {
  fresh();
  local_packet("X1PEER", "sug001", "hello", "local");
  local_packet("X1TEST", "sug002", "me", "local");
  cap_clear();
  inbox_set("{\"command\":\"rooms_suggest\",\"rooms_convo\":\"#LOCAL\",\"rooms_q\":\"@x1\"}");
  module_handle_event();
  const char *a = cap_find("ui.chat.suggest");
  CHECK(a && strstr(a, "\"q\":\"@X1\""));
  CHECK(a && strstr(a, "{\"value\":\"@X1PEER\",\"label\":\"\"}"));
  CHECK(a && strstr(a, "{\"value\":\"@X1ANA\",\"label\":\"Ana\"}"));
  CHECK(a && !strstr(a, "@X1TEST\""));
  CHECK(a && !strstr(a, "@X3MAST"));
  /* By name too: "@an" finds Ana. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_suggest\",\"rooms_convo\":\"#LOCAL\",\"rooms_q\":\"@an\"}");
  module_handle_event();
  a = cap_find("ui.chat.suggest");
  CHECK(a && strstr(a, "\"value\":\"@X1ANA\""));
  /* `#`: the rooms by range a person has. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_suggest\",\"rooms_convo\":\"#LOCAL\",\"rooms_q\":\"#g\"}");
  module_handle_event();
  a = cap_find("ui.chat.suggest");
  CHECK(a && strstr(a, "\"value\":\"#GLOBAL\"") && !strstr(a, "#LOCAL\""));
}

TEST(any_room_can_be_silenced_with_the_same_switch) {
  fresh();
  local_packet("X1PEER", "ntf101", "hello", "local");
  cap_clear();
  inbox_set("{\"command\":\"rooms_notify\",\"rooms_convo\":\"#LOCAL\"}");
  module_handle_event();
  CHECK(!room_notifies("#LOCAL"));
  CHECK(cap_contains("\"count\":0"));      /* out of the badge at once */
  cap_clear();
  local_packet("X1PEER", "ntf102", "still here", "local");
  CHECK(cap_count("ui.convo.msg") == 1);    /* stored and shown */
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  CHECK(cap_contains("\"count\":0"));
  /* An unknown room is left alone. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_notify\",\"rooms_convo\":\"#NOSUCH\"}");
  module_handle_event();
  CHECK(!cap_contains("\"type\":\"notify\""));
}

/* ── What a bubble shows: the words a person typed, never wire syntax ────
 *
 * The chat box writes a reply as "+<id> <words>" (ChatViewField._send). Every
 * path that turns that into a bubble -- sent, received, sealed, plain, hidden
 * text, a group, a room, reopened from the database, a row an older build
 * stored with the marker still in it -- must show "<words>" and keep <id> as
 * the bubble's parent. "+117916 Two times" in a 1:1 (2026-11-29) was a path
 * nobody checked. leak_scan() reads EVERY bubble the host was given. */

/* The "text" of a captured ui.convo.msg / ui.convo.reveal, unescaped enough
 * to look at (quotes and backslashes only). */
static int bubble_text(const char *row, char *out, unsigned cap) {
  const char *p = strstr(row, "\"text\":\"");
  out[0] = 0;
  if (!p) return 0;
  p += 8;
  unsigned n = 0;
  while (*p && *p != '"' && n + 1 < cap) {
    if (*p == '\\' && p[1]) p++;
    out[n++] = *p++;
  }
  out[n] = 0;
  return 1;
}

static int is_hex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }

/* What must never be on a bubble. Returns why, or 0. */
static const char *leak_in(const char *t) {
  if (t[0] == '+') {               /* a reply marker: "+<4..64 hex> " */
    unsigned n = 0;
    while (is_hex(t[1 + n])) n++;
    if (t[1 + n] == ' ' && (n == 4 || n == 6 || n == 64)) return "a reply marker";
  }
  if (strstr(t, "+like:") || strstr(t, "+unlike:")) return "a vote marker";
  if (strstr(t, "((") || strstr(t, "))")) return "hidden-text brackets";
  static const char *wire[] = { "t:message", " r:", " xr:", " sig:", " root:", " am:", "x:sealed", 0 };
  for (int i = 0; wire[i]; i++) if (strstr(t, wire[i])) return "wire syntax";
  if (!strncmp(t, "xr:", 3) || !strncmp(t, "r:", 2)) return "wire syntax";
  return 0;
}

/* Every bubble the render tests checked, kept for the app's own test
 * (app/test/chat_bubbles_render_test.dart draws them): CHAT_BUBBLES names
 * the file, tests/native/bubbles.json. */
static char *g_bub[400]; static int g_bub_n;
static void bubbles_keep(const char *row) {
  for (int i = 0; i < g_bub_n; i++) if (!strcmp(g_bub[i], row)) return;
  if (g_bub_n < 400) g_bub[g_bub_n++] = strdup(row);
}
static void bubbles_write(void) {
  const char *path = getenv("CHAT_BUBBLES");
  if (!path || !g_bub_n) return;
  FILE *f = fopen(path, "w");
  if (!f) return;
  fprintf(f, "[\n");
  for (int i = 0; i < g_bub_n; i++) fprintf(f, "%s%s\n", g_bub[i], i + 1 < g_bub_n ? "," : "");
  fprintf(f, "]\n");
  fclose(f);
}

/* Every bubble the host was given since the last cap_clear(). */
static int leak_scan(const char *where) {
  int bad = 0;
  for (int i = 0; i < cap_n(); i++) {
    const char *row = cap_nth(i);
    if (!strstr(row, "\"ui.convo.msg\"") && !strstr(row, "\"ui.convo.reveal\"")) continue;
    char t[1000];
    if (!bubble_text(row, t, sizeof(t))) continue;
    if (strstr(row, "\"ui.convo.msg\"")) bubbles_keep(row);
    const char *why = leak_in(t);
    if (why) { printf("  LEAK (%s) %s: \"%s\"\n", where, why, t); bad++; }
  }
  return bad;
}

/* The newest bubble whose text contains [words]. */
static const char *bubble_with(const char *words) {
  for (int i = cap_n() - 1; i >= 0; i--) {
    const char *m = cap_nth(i);
    char t[1000];
    if (strstr(m, "\"ui.convo.msg\"") && bubble_text(m, t, sizeof(t)) && strstr(t, words)) return m;
  }
  return 0;
}

/* The bubble for [words] shows exactly [shown] and answers [parent] ("" for none). */
static int bubble_is(const char *words, const char *shown, const char *parent) {
  const char *m = bubble_with(words);
  if (!m) { printf("  no bubble with \"%s\"\n", words); return 0; }
  char t[1000]; bubble_text(m, t, sizeof(t));
  if (strcmp(t, shown)) { printf("  shows \"%s\", want \"%s\"\n", t, shown); return 0; }
  char want[40];
  snprintf(want, sizeof(want), "\"parent\":\"%s\"", parent);
  if (parent[0] && !strstr(m, want)) { printf("  \"%s\" lost its parent %s: %s\n", shown, parent, m); return 0; }
  if (!parent[0] && strstr(m, "\"parent\":")) { printf("  \"%s\" got a parent it never had: %s\n", shown, m); return 0; }
  return 1;
}

/* A 1:1 as the core hands it over, opened, answering [r] ("" for none). */
static void dm_in(const char *from, const char *id, const char *content, int sealed, int obf, const char *r) {
  char row[1400];
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"%s\",\"sig\":\"verified\",\"to\":\"\",\"content\":\"%s\",\"r\":\"%s\",\"title\":\"%s\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"rns\",\"sealed\":%s%s}",
    id, from, content, r, from, sealed ? "true" : "false", obf ? ",\"obfuscated\":true" : "");
  event_push("xprs.message", row);
  module_handle_event();
}

void mock_station_set(const char* call,const char* ans);
void mock_station_clear(void);
const char* mock_history_only(void);
void mock_history_only_clear(void);

/* A Telegram message as the bridge hands it over: from the chat's address,
 * on bearer `telegram`; [history] when fetched because the room opened. */
static void tg_in(const char *chat, const char *id, const char *content, long ts, int history) {
  char row[1400];
  snprintf(row, sizeof(row),
    "{\"id\":\"%s\",\"type\":\"message\",\"from\":\"\",\"call\":\"%s\",\"sig\":\"unsigned\",\"to\":\"\",\"content\":\"%s\",\"r\":\"\",\"title\":\"%s\",\"ts\":%ld,\"forUs\":true,\"bearer\":\"telegram\",\"sealed\":false%s}",
    id, chat, content, chat, ts, history ? ",\"history\":true" : "");
  event_push("xprs.message", row);
  module_handle_event();
}

/* A Telegram group split into topics: each topic is a folder of the group,
 * as the core says with `in`, and the rail draws it under the group. */
TEST(a_telegram_topic_is_a_folder_under_its_group) {
  fresh();
  char row[1400];
  snprintf(row, sizeof(row),
    "{\"id\":\"tg0501\",\"type\":\"message\",\"from\":\"\",\"call\":\"TG1352835624H57\",\"sig\":\"unsigned\",\"to\":\"\",\"content\":\"Ana: in a topic\",\"r\":\"\",\"title\":\"TG1352835624H57\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"telegram\",\"sealed\":false,\"in\":\"TG1352835624H\"}");
  event_push("xprs.message", row);
  module_handle_event();
  const char *rail = 0;
  for (int i = 0; i < cap_n(); i++)
    if (strstr(cap_nth(i), "ui.rooms.set")) rail = cap_nth(i);
  CHECK(rail != 0);
  /* The folder names its group and sits one level down; the group is there
   * too, so the folder has somewhere to hang. */
  const char *f = rail ? strstr(rail, "\"id\":\"TG1352835624H57\"") : 0;
  CHECK(f && strstr(f, "\"parent\":\"TG1352835624H\""));
  CHECK(f && strstr(f, "\"depth\":1"));
  CHECK(rail && strstr(rail, "\"id\":\"TG1352835624H\""));
  /* The words land in the folder, not in the group. */
  CHECK(last_msg_in("TG1352835624H57"));
  /* And the group's row says when and what its newest folder said. */
  { int h = db_open("index.zx");
    static char r[400];
    CHECK(db_query(h, "SELECT last_line,kids_line,kids_ts FROM rooms WHERE id='TG1352835624H' LIMIT 1", 0, r, sizeof r) > 0);
    CHECK(strstr(r, "\"kids_line\":\"Ana: in a topic\"") != 0);
    CHECK(strstr(r, "\"kids_ts\":0") == 0);
    /* Its own conversation ("General") said nothing: its own line stays. */
    CHECK(strstr(r, "\"last_line\":\"\"") != 0);
    db_close(h); }
  /* The list shows the folder's line, General inside shows its own. */
  { const char *u = 0;
    for (int i = 0; i < cap_n(); i++)
      if (strstr(cap_nth(i), "ui.convo.upsert") && strstr(cap_nth(i), "\"id\":\"TG1352835624H\"")) u = cap_nth(i);
    CHECK(u && strstr(u, "\"subtitle\":\"Ana: in a topic\"") && strstr(u, "\"ownLine\":\"\""));
    /* And the rail ranks the group by its folder's word, not at zero. */
    const char *rail = 0;
    for (int i = 0; i < cap_n(); i++) if (strstr(cap_nth(i), "ui.rooms.set")) rail = cap_nth(i);
    const char *g = rail ? strstr(rail, "\"id\":\"TG1352835624H\"") : 0;
    CHECK(g && !strstr(g, "\"seen\":0,") ); }
}

/* The same, fetched as history when the group is switched on: the folder
 * is made and filed under the group, nothing rings. */
TEST(a_telegram_topic_from_history_is_a_folder_too) {
  fresh();
  char row[1400];
  snprintf(row, sizeof(row),
    "{\"id\":\"tg0511\",\"type\":\"message\",\"from\":\"\",\"call\":\"TG2392110483H1234\",\"sig\":\"unsigned\",\"to\":\"\",\"content\":\"Ana: earlier\",\"r\":\"\",\"title\":\"TG2392110483H1234\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"telegram\",\"sealed\":false,\"history\":true,\"in\":\"TG2392110483H\"}");
  event_push("xprs.message", row);
  module_handle_event();
  const char *rail = 0;
  for (int i = 0; i < cap_n(); i++)
    if (strstr(cap_nth(i), "ui.rooms.set")) rail = cap_nth(i);
  const char *f = rail ? strstr(rail, "\"id\":\"TG2392110483H1234\"") : 0;
  CHECK(f && strstr(f, "\"parent\":\"TG2392110483H\""));
  CHECK(rail && strstr(rail, "\"id\":\"TG2392110483H\""));
}

/* A bridged message wears its network's tag once: the bearer is the same
 * word and is not shown beside it. */
TEST(a_telegram_message_wears_one_telegram_tag) {
  fresh();
  tg_in("TG19315837G", "tg0001", "Luis: Bem vindos", 1700000000, 0);
  const char *m = 0;
  for (int i = 0; i < cap_n(); i++)
    if (strstr(cap_nth(i), "ui.convo.msg") && strstr(cap_nth(i), "Bem vindos")) m = cap_nth(i);
  CHECK(m && strstr(m, "\"net\":\"Telegram\""));
  CHECK(m && !strstr(m, "\"via\":\"telegram\""));
  /* No lock: a Telegram chat cannot be sealed, so neither the clear-text
   * mark on each bubble nor the switch in the composer. */
  CHECK(m && !strstr(m, "\"plain\":true"));
  { const char *u = 0;
    for (int i = 0; i < cap_n(); i++)
      if (strstr(cap_nth(i), "ui.convo.upsert") && strstr(cap_nth(i), "TG19315837G")) u = cap_nth(i);
    CHECK(u && strstr(u, "\"sealable\":false") && strstr(u, "\"private\":false")); }
  CHECK(m && !strstr(m, "\"via\":\"Telegram\""));
}

/* History fetched when a room opened is filed where it was said: no ring,
 * no unread, and the line under the room's name is its newest word. */
TEST(telegram_history_is_filed_without_ringing) {
  fresh();
  tg_in("TG19315837G", "tg0101", "Ana: first", 1700000000, 1);
  tg_in("TG19315837G", "tg0102", "Rui: second", 1700000100, 1);
  CHECK(room_known("TG19315837G"));
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  CHECK(!cap_contains("\"unread\":1"));
  CHECK(cap_contains("Rui: second"));
}

/* A live bridged message rings, and says whom it is from, so the host can
 * name the chat and show its picture instead of the number. */
TEST(a_telegram_notification_says_whom_it_is_from) {
  fresh();
  tg_in("TG555666777", "tg0401", "hello there", 1700000000, 0);
  const char *n = cap_find("\"type\":\"notify\"");
  CHECK(n && strstr(n, "\"from\":\"TG555666777\""));
}

/* Opening a bridged conversation asks the core for it by name (the cue its
 * bridge answers with the recent messages); a room of ours does not. */
TEST(opening_a_telegram_room_cues_its_history) {
  fresh();
  tg_in("TG19315837G", "tg0201", "Ana: hi", 1700000000, 0);
  mock_history_only_clear();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"TG19315837G\"}");
  module_handle_event();
  CHECK(strstr(mock_history_only(), "TG19315837G") != 0);
}

/* A Telegram group found by search, never opened before: opening it is the
 * cue too (the bridge then switches it on and brings its words), or the room
 * is dropped as a group not carried. */
/* Words a gateway carried in from somebody of another network who is also an
 * XPRS person (the core names them in "person"): drawn as that person. */
TEST(carried_words_of_a_mapped_person_are_drawn_as_that_person) {
  fresh();
  room_hydrate();
  event_push("xprs.message",
    "{\"id\":\"ddd444\",\"type\":\"message\",\"from\":\"TG512345678\",\"person\":\"X1ANA0\",\"to\":\"\","
    "\"fields\":[[\"t\",\"message\"],[\"f\",\"TG512345678\"],[\"m\",\"from telegram\"]],\"scope\":\"local\","
    "\"via\":\"X2KARMA\",\"carried\":\"telegram\",\"bearer\":\"rns\",\"sealed\":false,\"sig\":\"unsigned\"}");
  module_handle_event();
  const char *m = cap_find("ui.convo.msg");
  CHECK(m && strstr(m, "X1ANA0") && !strstr(m, "TG512345678"));
  CHECK(m && strstr(m, "\"auth\":\"carried:telegram\""));
  cap_clear();
  /* Mapped to this station's own callsign: still shown, as carried. */
  event_push("xprs.message",
    "{\"id\":\"eee555\",\"type\":\"message\",\"from\":\"TG512345678\",\"person\":\"X1TEST\",\"to\":\"\","
    "\"fields\":[[\"t\",\"message\"],[\"f\",\"TG512345678\"],[\"m\",\"mine on telegram\"]],\"scope\":\"local\","
    "\"via\":\"X2KARMA\",\"bearer\":\"rns\",\"sealed\":false,\"sig\":\"unsigned\"}");
  module_handle_event();
  CHECK(cap_count("ui.convo.msg") == 1);
}

TEST(a_telegram_group_opened_from_search_cues_its_history) {
  fresh();
  mock_history_only_clear();
  inbox_set("{\"command\":\"searchall_tap\",\"searchall_id\":\"go:TG6022650135H\"}");
  module_handle_event();
  CHECK(strstr(mock_history_only(), "TG6022650135H") != 0);
  mock_history_only_clear();
  inbox_set("{\"command\":\"members_tap\",\"members_id\":\"open:TG6022650135H2\"}");
  module_handle_event();
  CHECK(strstr(mock_history_only(), "TG6022650135H2") != 0);
}

/* A bridged group switched off is taken off the rail when the names change;
 * one still carried, and one the core says nothing about, stay. */
TEST(a_telegram_group_switched_off_leaves_the_rail) {
  fresh();
  mock_station_clear();
  tg_in("TG19315837G", "tg0301", "Ana: hi", 1700000000, 0);
  tg_in("TG1352835624H", "tg0302", "Rui: ola", 1700000000, 0);
  tg_in("TG512345678", "tg0303", "hello", 1700000000, 0);
  CHECK(room_known("TG19315837G") && room_known("TG1352835624H") && room_known("TG512345678"));
  mock_station_set("TG19315837G", "{\"call\":\"TG19315837G\",\"kind\":\"foreign:telegram\",\"carried\":false}");
  mock_station_set("TG512345678", "{\"call\":\"TG512345678\",\"kind\":\"foreign:telegram\",\"carried\":true}");
  cap_clear();
  event_push("core.names", "{}");
  module_handle_event();
  CHECK(!room_known("TG19315837G"));
  CHECK(room_known("TG1352835624H"));
  CHECK(room_known("TG512345678"));
  /* Shown again: its history comes back, not refused as cleared. */
  mock_station_set("TG19315837G", "{\"call\":\"TG19315837G\",\"carried\":true}");
  tg_in("TG19315837G", "tg0304", "Ana: back", 1700000200, 1);
  CHECK(room_known("TG19315837G"));
  mock_station_clear();
}

static void open_room(const char *convo);
/* A bot (or a person) of Telegram who is on XPRS too: the chat of its
 * Telegram account, begun before its statement was known, becomes the one
 * conversation with its callsign. Never two entries for one of them. */
TEST(a_telegram_chat_of_somebody_on_xprs_is_their_one_conversation) {
  fresh();
  mock_station_clear();
  dm_in("X2KARM", "kx0001", "hello from xprs", 1700000100, 0, "");
  tg_in("TG9299246817", "kt0001", "hello from telegram", 1700000000, 0);
  tg_in("TG9299246817", "kt0002", "second line", 1700000050, 0);
  tg_in("TG512345678", "kt0003", "somebody else", 1700000000, 0);
  CHECK(room_known("TG9299246817") && room_known("X2KARM"));
  mock_station_set("TG9299246817", "{\"call\":\"TG9299246817\",\"kind\":\"foreign:telegram\",\"carried\":true,\"person\":\"X2KARM\"}");
  mock_station_set("TG512345678", "{\"call\":\"TG512345678\",\"kind\":\"foreign:telegram\",\"carried\":true}");
  cap_clear();
  event_push("core.names", "{}");
  module_handle_event();
  CHECK(!room_known("TG9299246817"));
  CHECK(room_known("X2KARM"));
  CHECK(room_known("TG512345678"));
  cap_clear();
  open_room("X2KARM");
  CHECK(cap_contains("hello from telegram"));
  CHECK(cap_contains("second line"));
  CHECK(cap_contains("hello from xprs"));
  /* With no conversation of the callsign yet, one is made. */
  tg_in("TG9299246818", "kt0010", "first words", 1700000300, 0);
  mock_station_set("TG9299246818", "{\"call\":\"TG9299246818\",\"carried\":true,\"person\":\"X2OTHR\"}");
  event_push("core.names", "{}");
  module_handle_event();
  CHECK(!room_known("TG9299246818"));
  CHECK(room_known("X2OTHR"));
  cap_clear();
  open_room("X2OTHR");
  CHECK(cap_contains("first words"));
  mock_station_clear();
}

/* The desktop case of 2026-12-07: a private chat silenced, its peer writes
 * once without a mention and once with one. */
TEST(a_mention_in_a_silenced_private_chat_notifies) {
  fresh();
  dm_in("X1PEER", "dmm001", "hello", 1, 0, "");
  inbox_set("{\"command\":\"rooms_notify\",\"rooms_convo\":\"X1PEER\"}");
  module_handle_event();
  CHECK(!room_notifies("X1PEER"));
  cap_clear();
  dm_in("X1PEER", "dmm002", "plain words", 1, 0, "");
  CHECK(cap_count("\"type\":\"notify\"") == 0);
  cap_clear();
  dm_in("X1PEER", "dmm003", "ping @X1TEST", 1, 0, "");
  CHECK(cap_count("\"type\":\"notify\"") == 1);
  CHECK(cap_contains("X1PEER mentioned you"));
  CHECK(cap_contains("\"personal\":true}"));
}

/* Words typed in [convo], answering [parent] ("" for none): two fields. */
static void send_in(const char *convo, const char *parent, const char *input) {
  char cmd[1200];
  snprintf(cmd, sizeof(cmd), "{\"command\":\"rooms_send\",\"rooms_convo\":\"%s\",\"rooms_parent\":\"%s\",\"rooms_input\":\"%s\"}", convo, parent, input);
  inbox_set(cmd);
  module_handle_event();
}

static void open_room(const char *convo) {
  char cmd[200];
  snprintf(cmd, sizeof(cmd), "{\"command\":\"rooms_open\",\"rooms_convo\":\"%s\"}", convo);
  inbox_set(cmd);
  module_handle_event();
}

/* The screenshot: a reply in a sealed 1:1, sent. */
TEST(a_sent_reply_in_a_sealed_one_to_one_shows_only_the_words) {
  fresh();
  open_room("X14TNT"); cap_clear();
  send_in("X14TNT", "117916", "Two times");
  CHECK(bubble_is("Two times", "Two times", "117916"));
  CHECK(leak_scan("sent, sealed 1:1") == 0);
}

TEST(a_sent_reply_in_a_plain_one_to_one_shows_only_the_words) {
  fresh();
  open_room("X14TNT");
  inbox_set("{\"command\":\"rooms_private\",\"rooms_convo\":\"X14TNT\"}");
  module_handle_event();
  CHECK(!room_is_private("X14TNT"));
  cap_clear();
  send_in("X14TNT", "117916", "Two times");
  CHECK(bubble_is("Two times", "Two times", "117916"));
  CHECK(leak_scan("sent, plain 1:1") == 0);
}

/* The other side of the screenshot: the same words arriving. */
TEST(a_received_reply_in_a_one_to_one_shows_only_the_words) {
  fresh();
  dm_in("X14TNT", "a00001", "Two times", 1, 0, "117916");
  CHECK(bubble_is("Two times", "Two times", "117916"));
  dm_in("X14TNT", "a00002", "plain reply", 0, 0, "117917");
  CHECK(bubble_is("plain reply", "plain reply", "117917"));
  CHECK(leak_scan("received 1:1") == 0);
}

/* Hidden text: the reply's marker is not part of what was hidden. */
TEST(a_hidden_text_reply_in_a_one_to_one_shows_its_bars_not_its_marker) {
  fresh();
  dm_in("X14TNT", "a00003", "meet at " BAR3, 1, 1, "117916");
  CHECK(bubble_is("meet at", "meet at " BAR3, "117916"));
  /* Our own: the core echoes the barred copy on xprs.redacted. */
  event_push("xprs.redacted", "{\"convo\":\"X14TNT\",\"id\":\"b00001\",\"m\":\"see you " BAR3 "\",\"parent\":\"117916\"}");
  module_handle_event();
  CHECK(bubble_is("see you", "see you " BAR3, "117916"));
  CHECK(leak_scan("hidden-text 1:1") == 0);
}

/* A hidden-text 1:1 goes out SEALED (the core seals its barred words to the
 * recipient, 2026-11-29): our own bubble carries the lock like any sealed
 * 1:1, not "plain", also after a reopen. And when the core cannot seal it,
 * nothing is shown as sent and the person is told why. */
static int cap_said(const char *needle) {
  for (int i = cap_n() - 1; i >= 0; i--) if (strstr(cap_nth(i), needle)) return 1;
  return 0;
}
TEST(a_hidden_text_one_to_one_is_sealed_or_not_sent) {
  fresh();
  event_push("xprs.redacted", "{\"convo\":\"X14TNT\",\"id\":\"b00002\",\"m\":\"pin " BAR3 "\",\"parent\":\"117916\",\"ok\":true,\"sealed\":true}");
  module_handle_event();
  const char *b = bubble_with("pin");
  CHECK(b && bubble_is("pin", "pin " BAR3, "117916"));
  CHECK(b && !strstr(b, "\"plain\":true"));
  CHECK(b && strstr(b, "\"obfuscated\":true"));
  CHECK(b && strstr(b, "\"status\":\"sent\""));
  CHECK(leak_scan("sealed hidden-text 1:1") == 0);
  /* It went with custody and a receipt: the receipt ticks it (bench
   * 2026-11-30: delivered and read reached the core, the bubble stayed
   * without ticks). */
  cap_clear();
  event_push("xprs.status.tx", "{\"id\":\"b00002\",\"peer\":\"X14TNT\",\"state\":\"delivered\"}");
  module_handle_event();
  CHECK(cap_contains("\"rid\":\"b00002\"") && cap_contains("\"status\":\"delivered\""));
  cap_clear();
  open_room("X14TNT");
  b = bubble_with("pin");
  CHECK(b && !strstr(b, "\"plain\":true"));
  CHECK(b && strstr(b, "\"status\":\"delivered\""));
  /* Refused: the key is not known yet, or it is too long once sealed. */
  cap_clear();
  event_push("xprs.redacted", "{\"convo\":\"X14TNT\",\"ok\":false,\"reason\":\"no_key\"}");
  module_handle_event();
  CHECK(cap_said("cannot be sealed"));
  CHECK(!cap_said("\"ui.convo.msg\""));
  cap_clear();
  event_push("xprs.redacted", "{\"convo\":\"X14TNT\",\"ok\":false,\"reason\":\"too_long\"}");
  module_handle_event();
  CHECK(cap_said("too long for a message with hidden text"));
  cap_clear();
  event_push("xprs.redacted", "{\"convo\":\"X14TNT\",\"ok\":false}");
  module_handle_event();
  CHECK(cap_said("Could not send"));
}

/* Reopening repaints from the database: nothing comes back with a marker. */
TEST(a_one_to_one_reopened_shows_the_same_words) {
  fresh();
  send_in("X14TNT", "117916", "Two times");
  dm_in("X14TNT", "a00004", "Good afternoon!", 1, 0, "117916");
  module_destroy(); module_init(); module_handle_event();
  cap_clear();
  open_room("X14TNT");
  CHECK(bubble_is("Two times", "Two times", "117916"));
  CHECK(bubble_is("Good afternoon!", "Good afternoon!", "117916"));
  CHECK(leak_scan("1:1 after restart") == 0);
}

/* Words that only look like a marker are words. */
TEST(words_that_look_like_a_marker_stay_as_typed) {
  fresh();
  dm_in("X14TNT", "a00005", "+1234567 back tomorrow", 1, 0, "");
  CHECK(bubble_is("back tomorrow", "+1234567 back tomorrow", ""));
  send_in("X14TNT", "", "+49 6221 123456 call me");
  CHECK(bubble_is("call me", "+49 6221 123456 call me", ""));
  dm_in("X14TNT", "a00006", "+ok see you", 1, 0, "");
  CHECK(bubble_is("see you", "+ok see you", ""));
}

/* Every other kind of conversation, sent and received. */

/* A long message (6.6), as the archive answers it: the rejoined record (519
 * bytes, longer than one packet) and its parts. Taken from the live archive
 * on 2026-12-01, where the Global chat showed it twice: once whole, once cut
 * at "The raspber" -- 399 bytes into the record. */
#define LONG_TEXT "The global chat here is a collection of messages on multiple servers (archivers) so messages don't get deleted unless flagged messages for spam/abuse.\xe2\x80\xa8\xe2\x80\xa8On smaller devices like the esp32 without memory card it can store about 4000 messages on the weakest model.\xe2\x80\xa8\xe2\x80\xa8The raspberry pi at X3PTZM is archiving half million misc messages (e.g. observations, pings) and used abou 50MB so storage isn't an issue."
static void long_history(const char *from, const char *id, int own) {
  static char h[8000];
  snprintf(h, sizeof h,
    "[{\"ts\":1796155883,\"bearer\":\"lan\",\"from\":\"%s\",\"to\":\"\",\"type\":\"message\",\"id\":\"%s\",\"own\":%s,\"sig\":\"verified\","
    "\"wire\":\"t:message f:%s ts:2026-12-01_20:11:23 r:4fb3d2 sig:c2crR9M-x7A2Q2oNokT640nnluhiOAeBhyadj1y1cdZMSrsD40mabcdefghij m:" LONG_TEXT "\"},"
    "{\"ts\":1796155883,\"bearer\":\"lan\",\"from\":\"%s\",\"to\":\"\",\"type\":\"message\",\"id\":\"cf4538\",\"own\":%s,\"sig\":\"unverified\","
    "\"wire\":\"t:message f:%s ts:2026-12-01_20:11:23 r:4fb3d2 n:3/4 m:weakest model.\\u2028\\u2028The raspberry pi at X3PTZM\"},"
    "{\"ts\":1796155883,\"bearer\":\"lan\",\"from\":\"%s\",\"to\":\"\",\"type\":\"message\",\"id\":\"e9e780\",\"own\":%s,\"sig\":\"unverified\","
    "\"wire\":\"t:message f:%s ts:2026-12-01_20:11:23 r:4fb3d2 n:1/4 m:The global chat here is a collection\"}]",
    from, id, own ? "true" : "false", from, from, own ? "true" : "false", from, from, own ? "true" : "false", from);
  mock_set_history(h);
}
/* Bubbles the host would draw with [needle]: it keys them on "mid", so the
 * same message sent again (the backfill, then opening the room) is one. */
static int bubbles_with(const char *needle) {
  static char seen[16][8]; int n = 0;
  for (int i = 0; i < cap_n(); i++) {
    const char *m = cap_nth(i);
    if (!strstr(m, "ui.convo.msg") || !strstr(m, needle)) continue;
    const char *k = strstr(m, "\"mid\":\""); char mid[8] = "";
    if (k) { k += 7; int j = 0; while (k[j] && k[j] != '"' && j < 7) { mid[j] = k[j]; j++; } mid[j] = 0; }
    int dup = 0;
    for (int j = 0; j < n; j++) if (!strcmp(seen[j], mid)) dup = 1;
    if (!dup && n < 16) { strcpy(seen[n], mid); n++; }
  }
  return n;
}

TEST(a_long_message_from_the_archive_shows_once_and_whole) {
  fresh();
  long_history("X1PEER", "e46175", 0);
  module_destroy(); cap_clear();
  module_init(); module_handle_event();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#GLOBAL\"}");
  module_handle_event();
  CHECK(bubbles_with("The global chat here") == 1);   /* not a part as well */
  CHECK(bubbles_with("storage isn't an issue.") == 1); /* not cut at 399 bytes */
  mock_set_history("[]");
}

TEST(my_long_message_read_back_from_the_archive_stays_one_bubble) {
  fresh();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#GLOBAL\",\"rooms_input\":\"" LONG_TEXT "\"}");
  module_handle_event();
  const char *m = cap_find("ui.convo.msg");
  CHECK(m != 0);
  char mid[8] = "";
  { const char *k = m ? strstr(m, "\"mid\":\"") : 0; if (k) { k += 7; int i = 0; while (k[i] && k[i] != '"' && i < 7) { mid[i] = k[i]; i++; } mid[i] = 0; } }
  CHECK(mid[0]);
  /* A restart: the room is drawn from its own store, then the archive's copy
   * of the same message (same section 5 id, filed as ours) is read back. */
  long_history("X1SELF", mid, 1);
  module_destroy(); cap_clear();
  module_init(); module_handle_event();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#GLOBAL\"}");
  module_handle_event();
  CHECK(bubbles_with("The global chat here") == 1);
  CHECK(bubbles_with("storage isn't an issue.") == 1);
  mock_set_history("[]");
}

/* A phone that stored the long message cut at 399 bytes (before 0.10.35)
 * completes it when the whole one is read again, under the same id. */
TEST(a_long_message_stored_cut_short_is_completed) {
  fresh();
  /* What an older build stored: the archive's record cut at 399 bytes. */
  mock_set_history("[{\"ts\":1796155883,\"bearer\":\"lan\",\"from\":\"X1PEER\",\"to\":\"\",\"type\":\"message\",\"id\":\"e46175\",\"own\":false,\"sig\":\"verified\","
    "\"wire\":\"t:message f:X1PEER ts:2026-12-01_20:11:23 r:4fb3d2 m:The global chat here is a collection of messages on multiple servers (archivers) so messages don't get deleted unless flagged messages for spam/abuse.\"}]");
  module_destroy(); cap_clear();
  module_init(); module_handle_event();
  /* Then the whole record, same id, on a later start. */
  long_history("X1PEER", "e46175", 0);
  module_destroy(); cap_clear();
  module_init();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#GLOBAL\"}");
  module_handle_event();
  module_handle_event();
  CHECK(bubbles_with("The global chat here") == 1);
  CHECK(bubbles_with("storage isn't an issue.") == 1);
  mock_set_history("[]");
}

/* The room as the phone that sent the long post kept it: its own bubble
 * under "e46175essage" (the id came back without a NUL) and the archive's
 * copy, cut, under "e46175". The repair leaves one bubble, whole, under the
 * real id. */
TEST(an_id_stored_with_stale_bytes_is_repaired) {
  fresh();
  room_msg_t own = { "#GLOBAL", 0, "e46175essage", "out", "X1SELF", LONG_TEXT, "4fb3d2", "", "verified", "", "", 1796155883ULL, 0, 0, 0, 0, 0 };
  room_admit(&own);
  room_msg_t cut = { "#GLOBAL", 0, "e46175", "out", "X1SELF",
    "The global chat here is a collection of messages on multiple servers (archivers) so messages don't get deleted unless flagged messages for spam/abuse.",
    "4fb3d2", "LAN", "verified", "", "", 1796155883ULL, 0, 0, 0, 1, 0 };
  room_admit(&cut);
  module_destroy();
  { int h = db_open("rooms/_hGLOBAL.zx"); db_exec(h, "DELETE FROM meta WHERE k IN ('ids_v1','schema')", 0); db_close(h); }   /* as an older build left it */
  cap_clear();
  module_init(); module_handle_event();
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#GLOBAL\"}");
  module_handle_event();
  CHECK(bubbles_with("The global chat here") == 1);
  CHECK(bubbles_with("storage isn't an issue.") == 1);
  CHECK(!cap_contains("e46175essage"));
}

TEST(a_reply_in_every_kind_of_room_shows_only_the_words) {
  fresh();
  /* Closed group. */
  member_of("X5GRPA");
  open_room("#X5GRPA"); cap_clear();
  send_in("#X5GRPA", "117916", "group out");
  CHECK(bubble_is("group out", "group out", "117916"));
  event_push("xprs.message",
    "{\"id\":\"g00001\",\"type\":\"message\",\"from\":\"9fe08ecd\",\"call\":\"X1PEER\",\"sig\":\"verified\",\"to\":\"X5GRPA\",\"content\":\"group in\",\"r\":\"117916\",\"title\":\"#X5GRPA\",\"ts\":1700000000,\"forUs\":true,\"bearer\":\"rns\",\"sealed\":true}");
  module_handle_event();
  CHECK(bubble_is("group in", "group in", "117916"));
  CHECK(leak_scan("closed group") == 0);
  /* Open group. */
  open_room("#PICNIC"); cap_clear();
  send_in("#PICNIC", "117916", "picnic out");
  CHECK(bubble_is("picnic out", "picnic out", "117916"));
  CHECK(leak_scan("open group") == 0);
  /* The rooms by range: sent, and heard with its parent in r:. */
  const char *rooms[] = { "#LOCAL", "#REGIONAL", "#GLOBAL" };
  const char *scopes[] = { "local", "regional", "global" };
  for (int i = 0; i < 3; i++) {
    open_room(rooms[i]); cap_clear();
    char words[40], id[8];
    snprintf(words, sizeof(words), "range out %d", i);
    send_in(rooms[i], "117916", words);
    CHECK(bubble_is(words, words, "117916"));
    snprintf(words, sizeof(words), "range in %d", i);
    snprintf(id, sizeof(id), "r0000%d", i);
    local_reply("X1PEER", id, words, scopes[i], "117916");
    CHECK(bubble_is(words, words, "117916"));
    CHECK(leak_scan(rooms[i]) == 0);
  }
}


/* The chat that came up empty. The rail is stated whole, so a read that
 * failed must state nothing: an index that would not open at start (a profile
 * not unlocked yet, a busy store) sent an empty rail and the chat stayed empty
 * until the next start. Now nothing empty is stated, and the next event opens
 * the index and draws every room. */
TEST(a_store_that_fails_at_start_never_empties_the_chat) {
  fresh();
  local_packet("X1PEER", "e00001", "before", "local");
  module_destroy(); cap_clear(); log_clear();
  hal_db_zx_fail(1);
  module_init();
  CHECK(log_count("index.zx would not open") >= 1);
  CHECK(!cap_contains("\"rooms\":[]"));
  CHECK(cap_count("ui.rooms.set") == 0);
  /* A read failing later leaves the rail as drawn too. */
  room_rail();
  CHECK(cap_count("ui.rooms.set") == 0);
  hal_db_zx_fail(0);
  module_handle_event();
  CHECK(log_count("index.zx opened on a later event") == 1);
  CHECK(cap_count("ui.rooms.set") >= 1);
  CHECK(cap_contains("\"id\":\"#REGIONAL\""));
  CHECK(cap_contains("\"id\":\"#GLOBAL\""));
  /* Once open, a failing read still states nothing empty. */
  cap_clear(); hal_db_zx_fail(1);
  room_rail();
  CHECK(cap_count("ui.rooms.set") == 0);
  CHECK(log_count("the rail stays as drawn") >= 1);
  hal_db_zx_fail(0);
}

/* A stranger writing to a private group whose record has not arrived: the
 * core holds the words for a key that will never come to a non-member (4).
 * They are taken back and offered as a request to join (10.3), not parked
 * as "waiting for the key" (Join test B, 2026-12-14). */
TEST(a_stranger_waiting_for_a_group_key_is_offered_to_ask_instead) {
  fresh();
  mock_set_groups("[]");
  mock_set_send_rc(4);
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#X5NOKY\",\"rooms_input\":\"please add me\"}");
  module_handle_event();
  CHECK(cap_contains("xgask:#X5NOKY"));
  CHECK(!cap_contains("ui.convo.msg"));
  CHECK(!cap_contains("has not reached this device"));
  /* A member still waits for the key, as before. */
  member_of("X5NOKY");
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5NOKY\"}");
  module_handle_event();
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#X5NOKY\",\"rooms_input\":\"waiting words\"}");
  module_handle_event();
  CHECK(cap_contains("has not reached this device"));
  CHECK(cap_contains("\"status\":\"key\""));
  mock_set_send_rc(0);
}

/* The core then learns the record and it does not list us ('notmember'):
 * the bubble is marked, the room says why, and the words become the ask. */
TEST(a_held_group_post_from_a_non_member_is_handed_back_as_an_ask) {
  fresh();
  member_of("X5NOKY");
  inbox_set("{\"command\":\"rooms_open\",\"rooms_convo\":\"#X5NOKY\"}");
  module_handle_event();
  mock_set_send_rc(4);
  cap_clear();
  inbox_set("{\"command\":\"rooms_send\",\"rooms_convo\":\"#X5NOKY\",\"rooms_input\":\"my held words\"}");
  module_handle_event();
  mock_set_send_rc(0);
  const char *b = 0;
  for (int i = 0; i < cap_n(); i++)
    if (strstr(cap_nth(i), "ui.convo.msg") && strstr(cap_nth(i), "my held words")) b = cap_nth(i);
  char mid[16] = "";
  { const char *k = b ? strstr(b, "\"mid\":\"") : 0;
    if (k) { k += 7; int i = 0; while (k[i] && k[i] != '"' && i < 15) { mid[i] = k[i]; i++; } mid[i] = 0; } }
  CHECK(mid[0]);
  /* The record arrived: we were never in it. */
  mock_set_groups("[]");
  event_push("core.groups", "{}"); module_handle_event();
  cap_clear();
  char ev[200];
  snprintf(ev, sizeof ev, "{\"id\":\"%s\",\"peer\":\"X5NOKY\",\"state\":\"notmember\"}", mid);
  event_push("xprs.status.tx", ev);
  module_handle_event();
  CHECK(cap_contains("\"status\":\"expired\""));
  CHECK(cap_contains("Not sent: you are not a member"));
  CHECK(cap_contains("xgask:#X5NOKY"));
  /* Yes sends the very words that waited. */
  cap_clear();
  inbox_set("{\"command\":\"prompt\",\"prompt_id\":\"xgask:#X5NOKY\"}");
  module_handle_event();
  CHECK(cap_contains("Your request to join was sent"));
  CHECK(strstr(mock_last_post(), "my held words") != 0);
}

/* A Telegram group's page: tapping its name says which chat it is, that no
 * XPRS group is mapped yet, and lists its topics, each opening its own
 * conversation. A detail is copied on a tap. */
TEST(a_telegram_group_page_shows_its_ids_and_topics) {
  fresh();
  room_ensure("TG1234567890H", "Bridge test");
  room_ensure("TG1234567890H57", "Bridge test \xe2\x80\xba Releases");
  room_set_parent("TG1234567890H57", "TG1234567890H");
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"TG1234567890H\"}");
  module_handle_event();
  CHECK(cap_contains("\"ui.screen.open\",\"name\":\"@screen.group\""));
  const char *m = cap_find("ui.members.set");
  CHECK(m && strstr(m, "\"subtitle\":\"-1001234567890\""));
  CHECK(m && strstr(m, "\"subtitle\":\"TG1234567890H\""));
  CHECK(m && strstr(m, "Not mapped to an XPRS group"));
  CHECK(m && strstr(m, "\"id\":\"open:TG1234567890H57\",\"title\":\"Releases\",\"subtitle\":\"Topic 57\""));
  CHECK(m && strstr(m, "Telegram group with topics - 1 topic"));
  /* What the bridge knows wins: the group's name, and topics that have not
   * spoken here yet. */
  mock_station_clear();
  mock_station_set("TG1234567890H", "{\"call\":\"TG1234567890H\",\"kind\":\"foreign:telegram\",\"name\":\"Bridge test\",\"carried\":true,\"folders\":[{\"call\":\"TG1234567890H57\",\"name\":\"Releases\"},{\"call\":\"TG1234567890H58\",\"name\":\"Field tests\"}]}");
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"TG1234567890H\"}");
  module_handle_event();
  m = cap_find("ui.members.set");
  CHECK(m && strstr(m, "\"title\":\"Bridge test\",\"subtitle\":\"Telegram group with topics - 2 topics\""));
  CHECK(m && strstr(m, "\"id\":\"open:TG1234567890H58\",\"title\":\"Field tests\""));
  mock_station_clear();
  /* Another page asked for is the same page. */
  cap_clear();
  inbox_set("{\"command\":\"members_page\",\"members_query\":\"\",\"members_filter\":\"\",\"members_offset\":0}");
  module_handle_event();
  CHECK(cap_find("ui.members.set") && strstr(cap_find("ui.members.set"), "-1001234567890"));
  cap_clear();
  inbox_set("{\"command\":\"members_tap\",\"members_id\":\"copy:-1001234567890\"}");
  module_handle_event();
  CHECK(cap_contains("\"copy\":\"-1001234567890\""));
  /* A topic's own page names the topic; a person has no page. */
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"TG1234567890H57\"}");
  module_handle_event();
  m = cap_find("ui.members.set");
  CHECK(m && strstr(m, "\"subtitle\":\"57\"") && strstr(m, "Topic of a Telegram group"));
  CHECK(!room_has_page("TG98000712") && room_has_page("TG4512345678G") && room_has_page("#X5ROOM"));
  /* A closed group's page starts with its ID. */
  cap_clear();
  mock_set_roster("[{\"call\":\"X1ARKL\",\"role\":\"admin\",\"state\":\"member\"}]");
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#X5ROOM\"}");
  module_handle_event();
  m = cap_find("ui.members.set");
  CHECK(m && strstr(m, "\"id\":\"copy:X5ROOM\",\"title\":\"Group ID\""));
  mock_set_roster("[]");
  /* Mapped: the X5 states the Telegram group (6.3.3), and each page names
   * the other, opening it on a tap. */
  mock_set_groups("[{\"call\":\"X5BRDG\",\"nick\":\"Bridge test\",\"role\":\"member\",\"telegram\":\"TG1234567890H\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"TG1234567890H\"}");
  module_handle_event();
  m = cap_find("ui.members.set");
  CHECK(m && strstr(m, "\"id\":\"open:#X5BRDG\"") && strstr(m, "X5BRDG - Bridge test"));
  CHECK(m && !strstr(m, "Not mapped"));
  cap_clear();
  inbox_set("{\"command\":\"rooms_members\",\"rooms_convo\":\"#X5BRDG\"}");
  module_handle_event();
  m = cap_find("ui.members.set");
  CHECK(m && strstr(m, "\"id\":\"open:TG1234567890H\",\"title\":\"Mapped to a Telegram group\""));
  cap_clear();
  inbox_set("{\"command\":\"members_tap\",\"members_id\":\"open:TG1234567890H\"}");
  module_handle_event();
  CHECK(cap_contains("ui.screen.close"));
  mock_set_groups("[]");
}

/* A Telegram group an XPRS group states is that group's conversation: its
 * Telegram room leaves the rail and search, a tap on it opens the group, and
 * what the person's own session reads of it opens the group's room. */
TEST(a_telegram_group_an_x5_states_folds_into_it) {
  fresh();
  room_hydrate();
  tg_in("TG1234567890H", "tg0901", "said before the mapping", 1700000000, 0);
  CHECK(room_known("TG1234567890H"));
  mock_set_groups("[{\"call\":\"X5BRDG\",\"nick\":\"Bridge test\",\"role\":\"member\",\"telegram\":\"TG1234567890H\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  CHECK(room_folded("TG1234567890H"));
  CHECK(!room_folded("TG4512345678G") && !room_folded("#X5BRDG"));
  /* A topic stays a room of its own until a folder states it. */
  CHECK(!room_folded("TG1234567890H57"));
  mock_set_groups("[{\"call\":\"X5BRDG\",\"nick\":\"Bridge test\",\"role\":\"member\",\"telegram\":\"TG1234567890H\"},"
                  "{\"call\":\"X5ANTN\",\"nick\":\"Antennas\",\"role\":\"member\",\"parent\":\"X5BRDG\",\"telegram\":\"TG1234567890H57\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  CHECK(room_folded("TG1234567890H57"));
  cap_clear();
  room_rail();
  const char *rail = cap_find("ui.rooms.set");
  CHECK(rail && !strstr(rail, "\"id\":\"TG1234567890H\""));
  /* What the person's own Telegram account read, filed to the group. */
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"fff666\",\"type\":\"message\",\"from\":\"TG42424242\",\"to\":\"X5BRDG\","
    "\"fields\":[[\"t\",\"message\"],[\"f\",\"TG42424242\"],[\"d\",\"X5BRDG\"],[\"m\",\"read with my account\"]],"
    "\"scope\":\"global\",\"via\":\"X3MINE\",\"carried\":\"telegram\",\"bearer\":\"telegram\",\"sealed\":false,\"sig\":\"unsigned\"}");
  module_handle_event();
  CHECK(room_known("#X5BRDG"));
  const char *m = cap_find("ui.convo.msg");
  CHECK(m && strstr(m, "read with my account") && strstr(m, "\"carried:telegram\""));
  /* A stranger's gateway does not open a room nobody asked for. */
  cap_clear();
  event_push("xprs.message",
    "{\"id\":\"aaa777\",\"type\":\"message\",\"from\":\"TG42424242\",\"to\":\"X5OTHR\","
    "\"fields\":[[\"t\",\"message\"],[\"f\",\"TG42424242\"],[\"d\",\"X5OTHR\"],[\"m\",\"elsewhere\"]],"
    "\"scope\":\"global\",\"via\":\"X2GATE\",\"carried\":\"telegram\",\"bearer\":\"rns\",\"sealed\":false,\"sig\":\"unsigned\"}");
  module_handle_event();
  CHECK(!room_known("#X5OTHR"));
  /* Found by words of its name typed with spaces; its Telegram room not. */
  { static char out[4096];
    room_search_section("bridge test", out, sizeof(out));
    CHECK(strstr(out, "go:#X5BRDG") && !strstr(out, "go:TG1234567890H")); }
  mock_set_groups("[]");
}

/* EVERY SITUATION OF "MAY THIS ROOM ASK FOR ATTENTION", as one table: the
 * room a message arrives in, the switches the person touched before it, and
 * the three things that must agree: a notice (or none), the launcher's count,
 * and how the row is stated. A new room kind or a new rule adds a line here. */
TEST(the_table_of_who_may_ask_for_attention) {
  enum { LOCAL_R, REGIONAL_R, GLOBAL_R, DIRECT_R, GROUP_R, FOLDER_R };
  static const struct {
    const char *what; int kind; const char *room;
    const char *flip1, *flip2;      /* rooms whose switch is flipped first */
    int loud;                       /* notice + counted + stated not muted */
  } T[] = {
    {"Local, untouched",                 LOCAL_R,    "#LOCAL",    0, 0, 1},
    {"Regional, untouched",              REGIONAL_R, "#REGIONAL", 0, 0, 1},
    {"Global, untouched: the one silent default", GLOBAL_R, "#GLOBAL", 0, 0, 0},
    {"Global, turned on",                GLOBAL_R,   "#GLOBAL",   "#GLOBAL", 0, 1},
    {"Local, muted",                     LOCAL_R,    "#LOCAL",    "#LOCAL", 0, 0},
    {"Regional, muted",                  REGIONAL_R, "#REGIONAL", "#REGIONAL", 0, 0},
    {"Local, muted and turned on again", LOCAL_R,    "#LOCAL",    "#LOCAL", "#LOCAL", 1},
    {"a person, untouched",              DIRECT_R,   "X1PEER",    0, 0, 1},
    {"a group, untouched",               GROUP_R,    "#X5FAMY",   0, 0, 1},
    {"a group, muted",                   GROUP_R,    "#X5FAMY",   "#X5FAMY", 0, 0},
    {"a folder, untouched",              FOLDER_R,   "#X5TRVL",   0, 0, 1},
    {"a folder of a muted group",        FOLDER_R,   "#X5TRVL",   "#X5FAMY", 0, 0},
    {"a folder turned on inside a muted group", FOLDER_R, "#X5TRVL", "#X5FAMY", "#X5TRVL", 1},
    {"a folder muted inside a group that notifies", FOLDER_R, "#X5TRVL", "#X5TRVL", 0, 0},
    {"a group that notifies beside its muted folder", GROUP_R, "#X5FAMY", "#X5TRVL", 0, 1},
  };
  for (unsigned t = 0; t < sizeof(T) / sizeof(T[0]); t++) {
    fresh();
    mock_set_groups("[{\"call\":\"X5FAMY\",\"nick\":\"Family\",\"role\":\"member\"},"
                    " {\"call\":\"X5TRVL\",\"nick\":\"Travel\",\"role\":\"none\",\"parent\":\"X5FAMY\"}]");
    event_push("core.groups", "{}");
    module_handle_event();
    const char *flips[2] = {T[t].flip1, T[t].flip2};
    for (int f = 0; f < 2; f++) if (flips[f]) {
      char cmd[120];
      snprintf(cmd, sizeof(cmd), "{\"command\":\"rooms_notify\",\"rooms_convo\":\"%s\"}", flips[f]);
      inbox_set(cmd);
      module_handle_event();
    }
    cap_clear();
    switch (T[t].kind) {
      case LOCAL_R:    local_packet("X1BEA", "tbl001", "words", "local"); break;
      case REGIONAL_R: local_packet("X1BEA", "tbl001", "words", "regional"); break;
      case GLOBAL_R:   local_packet("X1BEA", "tbl001", "words", "global"); break;
      case DIRECT_R:   dm_in("X1PEER", "tbl001", "words", 1, 0, ""); break;
      case GROUP_R:    group_packet("X1BEA", "tbl001", "X5FAMY", "words"); break;
      case FOLDER_R:   group_packet("X1BEA", "tbl001", "X5TRVL", "words"); break;
    }
    const char *count = 0, *row = 0;
    for (int i = cap_n() - 1; i >= 0; i--) {
      const char *c = cap_nth(i);
      if (!count && strstr(c, "\"type\":\"unread\"")) count = c;
      if (!row && strstr(c, "ui.convo.upsert") && strstr(c, T[t].room)) row = c;
    }
    int ok = cap_count("ui.convo.msg") == 1                       /* always kept and shown */
          && cap_count("\"type\":\"notify\"") == (T[t].loud ? 1 : 0)
          && count && strstr(count, T[t].loud ? "\"count\":1" : "\"count\":0")
          && row && strstr(row, T[t].loud ? "\"muted\":false" : "\"muted\":true")
          && strstr(row, "\"unread\":1")                          /* its own row counts it */
          && room_notifies(T[t].room) == T[t].loud;
    if (!ok) printf("    case: %s (notify %d, count %s)\n", T[t].what,
                    cap_count("\"type\":\"notify\""), count ? count : "none");
    CHECK(ok);
  }
  /* A Telegram group folded into an XPRS group answers as that group. */
  fresh();
  room_hydrate();
  tg_in("TG1234567890H", "tbl900", "said before the mapping", 1700000000, 0);
  mock_set_groups("[{\"call\":\"X5BRDG\",\"nick\":\"Bridge test\",\"role\":\"member\",\"telegram\":\"TG1234567890H\"}]");
  event_push("core.groups", "{}"); module_handle_event();
  CHECK(room_notifies("TG1234567890H") && room_notifies("#X5BRDG"));
  inbox_set("{\"command\":\"rooms_notify\",\"rooms_convo\":\"#X5BRDG\"}");
  module_handle_event();
  CHECK(!room_notifies("#X5BRDG") && !room_notifies("TG1234567890H"));
  mock_set_groups("[]");
}

int main(void) {
  run_a_sent_reply_in_a_sealed_one_to_one_shows_only_the_words();
  run_a_sent_reply_in_a_plain_one_to_one_shows_only_the_words();
  run_a_received_reply_in_a_one_to_one_shows_only_the_words();
  run_a_hidden_text_reply_in_a_one_to_one_shows_its_bars_not_its_marker();
  run_a_hidden_text_one_to_one_is_sealed_or_not_sent();
  run_a_one_to_one_reopened_shows_the_same_words();
  run_words_that_look_like_a_marker_stay_as_typed();
  run_a_reply_in_every_kind_of_room_shows_only_the_words();
  run_a_long_message_from_the_archive_shows_once_and_whole();
  run_my_long_message_read_back_from_the_archive_stays_one_bubble();
  run_a_long_message_stored_cut_short_is_completed();
  run_an_id_stored_with_stale_bytes_is_repaired();
  run_a_group_admin_is_offered_a_new_folder_from_the_group_itself();
  run_public_groups_are_ranked_three_ways_and_a_row_opens_the_group();
  run_the_global_room_is_quiet_until_a_person_asks();
  run_any_room_can_be_silenced_with_the_same_switch();
  run_a_mention_notifies_through_a_silenced_room_until_its_sender_is_muted();
  run_a_mention_in_a_silenced_private_chat_notifies();
  run_a_telegram_topic_is_a_folder_under_its_group();
  run_a_telegram_topic_from_history_is_a_folder_too();
  run_an_old_one_to_one_preview_is_redone_once();
  run_a_group_line_a_folder_wrote_is_given_back_once();
  run_a_telegram_message_wears_one_telegram_tag();
  run_telegram_history_is_filed_without_ringing();
  run_a_telegram_notification_says_whom_it_is_from();
  run_opening_a_telegram_room_cues_its_history();
  run_carried_words_of_a_mapped_person_are_drawn_as_that_person();
  run_a_telegram_group_opened_from_search_cues_its_history();
  run_a_telegram_group_an_x5_states_folds_into_it();
  run_a_telegram_group_switched_off_leaves_the_rail();
  run_a_telegram_chat_of_somebody_on_xprs_is_their_one_conversation();
  run_a_store_that_fails_at_start_never_empties_the_chat();
  run_a_stranger_waiting_for_a_group_key_is_offered_to_ask_instead();
  run_a_held_group_post_from_a_non_member_is_handed_back_as_an_ask();
  run_the_composer_is_offered_people_and_groups_for_an_at_or_hash_word();
  run_a_bridged_meshtastic_message_carries_its_network_and_relay_path();
  run_the_rooms_by_range_exist_by_default_and_nothing_else();
  run_a_local_message_is_stored_and_shown_once();
  run_late_words_are_news_and_the_room_marks_them();
  run_late_marks_last_one_visit();
  run_leaving_the_page_reads_only_what_was_opened();
  run_a_jump_to_late_words_draws_down_to_them();
  run_scrolling_up_to_the_oldest_bubble_draws_the_page_before_it();
  run_undirected_traffic_goes_to_the_room_its_scope_names();
  run_each_room_sends_with_its_own_scope();
  run_the_local_room_sends_and_votes_with_scope_local();
  run_an_index_that_lost_the_global_room_gets_it_back();
  run_own_broadcast_and_its_echo_are_one_bubble();
  run_open_repaints_from_the_database_newest_fifty();
  run_opening_a_room_reads_only_what_it_draws();
  run_a_listed_room_is_read_ahead_and_stays_unread();
  run_a_message_for_the_open_room_does_not_count();
  run_a_room_the_host_closed_counts_again();
  run_an_empty_room_asks_the_archive_from_a_date_never_from_the_beginning();
  run_a_clock_set_back_leaves_no_date_ahead_of_now();
  run_the_archive_catch_up_waits_for_the_first_event();
  run_a_room_is_drawn_in_the_order_things_were_said();
  run_replay_from_the_archive_is_silent();
  run_a_busy_room_does_not_hide_a_quiet_one();
  run_a_backfilled_redaction_keeps_its_bars();
  run_a_blocked_sender_never_enters();
  run_a_blocked_conversation_says_so_and_unblocks();
  run_hide_forgets_a_message_for_good();
  run_a_one_to_one_arrives_by_callsign_and_creates_its_room();
  run_own_words_from_elsewhere_are_on_my_side();
  run_a_bridged_picture_said_again_with_its_file_shows();
  run_a_sent_one_to_one_carries_its_tick_and_the_tick_finds_it_after_restart();
  run_a_one_to_one_is_sealed_by_default_and_every_bubble_shows_its_lock();
  run_a_group_joined_is_told_from_then_on();
  run_a_link_from_telegram_gets_its_card_later();
  run_my_own_words_from_telegram_in_a_group_ring_nothing();
  run_a_conversation_that_is_no_address_is_refused_not_left_empty();
  run_a_groups_change_looks_after_only_the_groups_that_changed();
  run_a_folder_found_later_takes_its_old_words_in_without_ringing();
  run_the_gateway_copy_with_the_card_takes_the_place_of_mine();
  run_a_station_is_never_offered_as_a_group_to_join();
  run_a_correction_replaces_what_is_shown_and_keeps_the_original();
  run_only_the_author_can_correct_and_only_if_verified_and_later();
  run_a_correction_that_arrives_first_waits_for_its_original();
  run_a_withdrawal_destroys_the_text_of_every_version();
  run_a_withdrawal_must_be_verified_and_from_the_author();
  run_we_correct_and_withdraw_our_own_messages();
  run_somebody_elses_message_in_a_1to1_is_not_ours_to_correct();
  run_a_group_post_is_corrected_with_a_wire_the_core_signs();
  run_a_moderators_edit_replaces_the_text_and_says_who();
  run_a_public_rooms_moderator_removes_and_everybody_sees_it_go();
  run_a_group_is_one_room_in_any_case_and_its_link_is_xprs_dev_name();
  run_an_open_group_is_named_in_any_script();
  run_a_like_and_a_reply_are_asked_for_one_way_in_every_room();
  run_a_like_in_an_open_group_counts_wherever_it_came_from();
  run_no_wapp_source_composes_a_message_or_a_reaction();
  run_an_open_group_is_made_by_naming_it_and_looks_after_itself();
  run_moderation_is_final_for_the_author_and_ranked();
  run_a_voided_moderator_edit_brings_the_original_back_but_a_removal_stays_gone();
  run_a_moderator_acts_through_the_core_and_a_member_cannot();
  run_a_withdrawn_message_leaves_its_words_nowhere_not_even_in_the_list_preview();
  run_a_meshtastic_contact_is_a_room_never_sealed_and_says_so_once();
  run_a_read_receipt_is_asked_for_on_open_and_survives_the_other_engine();
  run_a_1to1_like_is_a_directed_reaction_65();
  run_a_closed_group_like_is_a_directed_reaction_with_a_local_echo_65();
  run_utf8_in_the_composer_reaches_the_wire_untouched();
  run_a_1to1_reaction_addressed_to_us_is_applied_and_local_still_routes();
  run_finding_a_group_opens_the_group_room_and_the_core_decides_posting();
  run_the_member_panel_lists_the_roster_when_the_people_button_is_tapped();
  run_a_big_group_is_paged_and_searched_by_the_wapp();
  run_a_group_we_belong_to_gets_a_room_the_moment_it_exists();
  run_new_group_asks_for_a_name_and_opens_the_room_the_core_minted();
  run_new_group_has_no_callsign_to_pick_the_founding_names_it();
  run_the_admin_hands_the_group_over_and_the_one_named_takes_it();
  run_the_admin_invites_from_the_member_panel_and_the_core_signs();
  run_a_group_that_becomes_ours_goes_to_the_top_of_the_rail();
  run_an_invitation_gets_a_room_and_a_join_prompt_and_the_core_signs();
  run_a_group_room_learns_its_name_when_it_arrives_after_the_room();
  run_a_closed_group_post_renders_from_either_shape_the_core_delivers();
  run_the_host_can_open_a_1to1_with_a_station_and_name_it();
  run_a_shared_file_reaches_the_bubble_on_both_shapes_and_only_once();
  run_a_message_read_live_in_the_open_room_flushes_its_receipt_now();
  run_opening_a_thread_acks_read_for_older_unacked_messages_too();
  run_rooms_survive_a_restart_and_kv_is_cleaned_once();
  run_actions_reach_their_handlers();
  run_a_reply_buffer_too_small_halves_the_tail();
  run_a_room_file_name_is_safe_and_stable();
  run_search_finds_our_own_chats_first();
  run_search_tags_people_stations_and_groups_and_reads_no_messages();
  run_search_finds_by_name_what_this_device_never_heard();
  run_archive_takes_a_room_off_the_list_and_keeps_it_quiet();
  run_delete_empties_a_room_and_a_refill_does_not_bring_it_back();
  run_statuses_are_the_status_wapps_alone();
  run_a_message_says_which_day_it_belongs_to();
  run_the_calendar_date_is_exact_at_every_awkward_boundary();
  run_a_message_without_a_key_waits_in_the_outbox_and_moves_when_it_goes();
  run_a_waiting_message_can_be_sent_in_the_open_instead();
  run_tapping_a_member_opens_a_conversation_not_a_block_prompt();
  run_the_admin_removes_a_member_after_asking_twice();
  run_a_member_leaves_and_the_group_goes_from_the_list();
  run_a_removed_member_is_told_and_reads_only_what_is_public();
  run_a_folder_names_its_group_and_an_invitation_says_so();
  run_a_folder_belongs_to_the_people_of_its_group();
  run_a_silenced_group_is_silent_with_its_folders();
  run_mark_all_as_read_clears_a_group_and_its_folders_only();
  run_a_heart_that_came_before_its_message_shows_when_the_message_lands();
  run_joining_an_open_group_follows_it_and_deleting_it_lets_go();
  run_a_reply_in_an_open_group_names_its_parent_in_r_and_keeps_every_word();
  run_a_request_to_join_reaches_the_moderator_who_accepts_it();
  run_a_new_group_is_public_unless_the_toggle_says_private();
  run_info_tells_the_words_versions_and_how_the_packet_travelled();
  run_words_a_radio_heard_say_which_network_and_frequency();
  run_a_radio_message_read_back_says_the_same();
  run_a_room_of_an_earlier_build_keeps_its_words_and_takes_new_ones();
  run_a_repeat_hands_the_core_the_packet_it_parsed();
  run_a_telegram_group_page_shows_its_ids_and_topics();
  run_the_table_of_who_may_ask_for_attention();
  bubbles_write();
  printf("%d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}


