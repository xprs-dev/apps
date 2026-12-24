#include "cli.h"
#include "db.h"
#include "room.h"
#include "xprs_wasm_hal.h"
#include "../sdk/wapp_i18n.h"
#include "../sdk/wapp_xprs.h"
#include "../sdk/wapp_cli.h"
#include "../sdk/wapp_cli_said.h"

/* The messages of [day] ("" for any day) into cli__said; how many. */
static int cli_said_on(const char *room, const char *day) {
  static char rows[60000];
  unsigned long long from = 0, to = 0;
  if (day[0]) { from = cli_day_start(day); if (!from) return 0; to = from + 86400; }
  if (room_said(room, from, to, CLI_SAID_MAX, rows, sizeof(rows)) <= 0) return 0;
  const char *cur = rows; static char o[600];
  int n = 0;
  while (n < CLI_SAID_MAX && next_object(&cur, o, sizeof(o))) {
    cli_said *s = &cli__said[n++];
    char dir[8];
    jstr(o, "mid", s->mid, sizeof(s->mid));
    jstr(o, "sender", s->who, sizeof(s->who));
    jstr(o, "body", s->body, sizeof(s->body));
    jstr(o, "dir", dir, sizeof(dir));
    s->mine = s_eq(dir, "out");
    s->at = cli_moment_of((unsigned long long)jint(o, "ts"));
  }
  return n;
}

/* `open` and `find`: the conversations here, and who is known by that name. */
static void offer_named(const char *typed) {
  static char rows[12000]; static char o[500];
  if (room_ids(rows, sizeof(rows)) > 0) {
    const char *cur = rows;
    while (next_object(&cur, o, sizeof(o))) {
      char id[48]; jstr(o, "id", id, sizeof(id));
      if (id[0] && cli__pre(id, typed)) cli_tab_add(id, id[0] == '#' ? "" : id, "");
    }
  }
  if (!typed[0] || typed[0] == '#') return;
  char q[120] = "{\"limit\":20,\"ask\":false,\"q\":\"";
  jesc(q, sizeof(q) - 4, typed); s_cat(q, "\"}", sizeof(q));
  int n = hal_xprs_names(q, s_len(q), rows, sizeof(rows) - 1);
  if (n <= 0 || n >= (int)sizeof(rows)) return;
  rows[n] = 0;
  const char *cur = rows;
  while (next_object(&cur, o, sizeof(o))) {
    char call[24], nick[48];
    jstr(o, "call", call, sizeof(call)); jstr(o, "nick", nick, sizeof(nick));
    if (call[0] && !room_known(call)) cli_tab_add(call, "", nick);
  }
}

static int s_has_space(const char *s) { for (; *s; s++) if (*s == ' ') return 1; return 0; }

/* ---- groups and people by name ---- */

/* The archivers' ranking (12.9.7), the page behind the chart icon: the rows
 * array of the answer, or 0. */
static const char *ranked(const char *by) {
  static char rb[16384];
  int n = hal_xprs_group_rank(by, s_len(by), rb, sizeof(rb) - 1);
  if (n <= 0 || n >= (int)sizeof(rb)) return 0;
  rb[n] = 0;
  for (int i = 0; rb[i]; i++)
    if (rb[i] == '"' && s_pre(rb + i, "\"rows\":[")) return rb + i + 8;
  return 0;
}

/* `groups`, `groups members`, `groups growing`: name and numbers, best first. */
static void groups_shown(const char *args) {
  const char *by = !args[0] || cli__pre("active", args) ? "active"
                 : cli__pre("members", args) ? "members" : cli__pre("growing", args) ? "growing" : 0;
  if (!by) { cli_print(wtr("cli.groups_how", "Type groups or groups members or groups growing.")); return; }
  cli_print(s_eq(by, "active") ? wtr("cli.groups_active", "Most active public groups")
          : s_eq(by, "members") ? wtr("cli.groups_members", "Public groups with the most members")
                                : wtr("cli.groups_growing", "Public groups that grow fastest"));
  const char *cur = ranked(by); char row[400]; int k = 0;
  while (cur && k < 20 && next_object(&cur, row, sizeof(row))) {
    char g[24], name[64], l[260], nb[24];
    jstr(row, "g", g, sizeof(g)); jstr(row, "name", name, sizeof(name));
    if (!g[0]) continue;
    long long posts = jint(row, "posts"), posters = jint(row, "posters");
    long long members = jint(row, "members"), joins = jint(row, "joins");
    k++;
    s_cpy(l, "  ", sizeof(l));
    if (jbool(row, "open")) s_cat(l, "#", sizeof(l));
    s_cat(l, name[0] ? name : g, sizeof(l)); s_cat(l, "  ", sizeof(l));
    if (s_eq(by, "growing")) {
      s_cat(l, "+", sizeof(l)); u_lltoa((unsigned long long)joins, nb); s_cat(l, nb, sizeof(l));
      s_cat(l, wtr("rank.joined", " joined this month"), sizeof(l));
    } else if (s_eq(by, "active")) {
      s_cat(l, "~", sizeof(l)); u_lltoa((unsigned long long)posts, nb); s_cat(l, nb, sizeof(l));
      s_cat(l, posts == 1 ? wtr("rank.post", " post") : wtr("rank.posts", " posts"), sizeof(l));
      s_cat(l, " / ", sizeof(l)); u_lltoa((unsigned long long)posters, nb); s_cat(l, nb, sizeof(l));
      s_cat(l, posters == 1 ? wtr("rank.person", " person") : wtr("rank.people", " people"), sizeof(l));
    }
    if (members > 0) {
      if (!s_eq(by, "members")) s_cat(l, " / ", sizeof(l));
      u_lltoa((unsigned long long)members, nb); s_cat(l, nb, sizeof(l));
      s_cat(l, members == 1 ? wtr("rank.member", " member") : wtr("rank.members", " members"), sizeof(l));
    }
    cli_print(l);
  }
  if (k) cli_print(wtr("cli.groups_open", "Type open and the name to enter a group."));
  else cli_print(wtr("cli.groups_none", "No public group was counted yet."));
}

/* The public groups whose name begins with what is typed. */
static void offer_groups(const char *typed) {
  const char *cur = ranked("active"); char row[400]; int k = 0;
  while (cur && k < 20 && next_object(&cur, row, sizeof(row))) {
    char name[66] = "";
    if (jbool(row, "open")) s_cpy(name, "#", sizeof(name));
    jstr(row, "name", name + s_len(name), sizeof(name) - 1);
    if (!name[0] || !cli__pre(name, typed)) continue;
    cli_tab_add(name, "", ""); k++;
  }
}

static int same(const char *a, const char *b) { return s_len(a) == s_len(b) && cli__pre(a, b); }

/* A callsign has a digit second (X1ABCD, CT1ABC); a name rarely does. */
static int callsign(const char *t) {
  int digit = 0, n = 0;
  for (; t[n]; n++) {
    char c = s_up(t[n]);
    if (c >= '0' && c <= '9') digit = 1;
    else if (!((c >= 'A' && c <= 'Z') || c == '-')) return 0;
  }
  return digit && n >= 4 && n <= 10;
}

typedef struct { char id[48], name[64]; } named_t;
static named_t g_hit[8];

/* [name] as one more thing [typed] may mean. Said whole it is that one alone. */
static int hit(int n, const char *typed, const char *id, const char *name) {
  if (n < 0 || !name[0] || !cli__pre(name, typed)) return n;
  for (int i = 0; i < n; i++) if (s_eq(g_hit[i].id, id)) return n;
  if (n >= 8) return n;
  s_cpy(g_hit[n].id, id, sizeof(g_hit[n].id)); s_cpy(g_hit[n].name, name, sizeof(g_hit[n].name));
  return n + 1;
}

/* Who or what [typed] names, into [id]: a callsign, a #group, or the name of a
 * group. A person is named by callsign alone: anybody may wear any name. 0, and
 * said why, when it is nothing or several. */
static int find_target(const char *typed, char *id, unsigned m) {
  if (typed[0] == '#' || callsign(typed)) {
    s_cpy(id, typed, m);
    for (int i = 0; id[i]; i++) if (id[i] == ' ') { id[i] = 0; break; } else id[i] = s_up(id[i]);
    return room_renderable(id);
  }
  int n = 0; static char rows[12000]; static char o[500];
  const char *cur = ranked("active");
  while (cur && next_object(&cur, o, sizeof(o))) {
    char g[26] = "", name[64];
    if (jbool(o, "open")) s_cpy(g, "#", sizeof(g));
    jstr(o, "g", g + s_len(g), sizeof(g) - 1); jstr(o, "name", name, sizeof(name));
    n = hit(n, typed, g, name);
  }
  char q[160] = "{\"limit\":40,\"ask\":true,\"kind\":\"group\",\"q\":\"";
  jesc(q, sizeof(q) - 4, typed); s_cat(q, "\"}", sizeof(q));
  int got = hal_xprs_names(q, s_len(q), rows, sizeof(rows) - 1);
  if (got > 0 && got < (int)sizeof(rows)) {
    rows[got] = 0; cur = rows;
    while (next_object(&cur, o, sizeof(o))) {
      char call[24], nick[64];
      jstr(o, "call", call, sizeof(call)); jstr(o, "nick", nick, sizeof(nick));
      n = hit(n, typed, call, nick);
    }
  }
  int whole = -1, many = 0;
  for (int i = 0; i < n; i++) if (same(g_hit[i].name, typed)) { whole = i; many++; }
  if (n == 1) whole = 0;
  else if (many != 1) whole = -1;
  if (whole >= 0) { s_cpy(id, g_hit[whole].id, m); return 1; }
  if (!n) { cli_print(wtr("cli.nobody", "No group is known by that name. Type find and a part of the name to search.")); return 0; }
  cli_print(wtr("cli.which", "More than one group has that name. Use the callsign:"));
  for (int i = 0; i < n; i++) {
    char l[140]; s_cpy(l, "  ", sizeof(l)); s_cat(l, g_hit[i].id, sizeof(l));
    s_cat(l, "  ", sizeof(l)); s_cat(l, g_hit[i].name, sizeof(l)); cli_print(l);
  }
  return 0;
}

/* The first word of [args], or what stands in quotes; the rest into [rest]. */
static void first_word(const char *args, char *out, unsigned m, const char **rest) {
  char end = ' '; unsigned n = 0;
  if (*args == '"' || *args == '\'') end = *args++;
  while (*args && *args != end) { if (n + 1 < m) out[n++] = *args; args++; }
  out[n] = 0;
  if (*args) args++;
  while (*args == ' ') args++;
  *rest = args;
}

/* `message CALLSIGN hello`, from anywhere: the words go to them and the person
 * stays where they are. Without words: into the conversation. */
static void message_one(const char *room, const char *args) {
  char who[64], id[48]; const char *words;
  first_word(args, who, sizeof(who), &words);
  if (!who[0]) { cli_print(wtr("cli.msg_what", "Type a callsign and your message. Example: message CALLSIGN hello")); return; }
  if (who[0] != '#' && !callsign(who)) { cli_print(wtr("cli.msg_call", "Please use a callsign. Type find and a name to see the callsigns of people with that name.")); return; }
  if (!find_target(who, id, sizeof(id))) return;
  if (id[0] == '#' || (id[0] == 'X' && id[1] == '5')) {
    cli_print(wtr("cli.msg_group", "That is a group. Type open and its name to write there.")); return;
  }
  if (is_self_call(id)) { cli_print(wtr("cli.msg_self", "That is you.")); return; }
  if (!words[0]) { open_target(id); return; }
  int sent = send_message(id, words, "");
  if (sent == 2) { cli_print(wtr("cli.waits", "The key of this person is not known yet. Your message waits and is sent as soon as the key arrives.")); return; }
  if (!sent || s_eq(room, id)) return;   /* in it already: it is on the screen */
  char l[200]; s_cpy(l, wtr("cli.sent", "Sent to "), sizeof(l)); s_cat(l, id, sizeof(l));
  s_cat(l, wtr("cli.sent_see", ". To see the conversation type message "), sizeof(l)); s_cat(l, id, sizeof(l));
  cli_print(l);
}

static void tab(const cli_t *c) {
  char day[11], time[9]; const char *rest = "";
  int whole = cli_when(c->args, day, time, &rest) && rest[0];
  cli_tab_begin();
  if (s_eq(c->name, "like") || s_eq(c->name, "unlike")) cli_offer_said(c->room, c->args, 0);
  else if (s_eq(c->name, "delete")) cli_offer_said(c->room, c->args, 1);
  else if (s_eq(c->name, "reply") || s_eq(c->name, "edit")) {
    cli_offer_said(c->room, c->args, s_eq(c->name, "edit"));
    if (whole) cli_offer_people(c->room, c->args);
  }
  else if (s_eq(c->name, "say")) cli_offer_people(c->room, c->args);
  else if (s_eq(c->name, "open") || s_eq(c->name, "find")) { offer_named(c->args); offer_groups(c->args); }
  else if (s_eq(c->name, "message") && !s_has_space(c->args)) offer_named(c->args);
  else if (s_eq(c->name, "groups")) {
    static const char *const by[] = {"active", "members", "growing"};
    for (int i = 0; i < 3; i++) if (cli__pre(by[i], c->args)) cli_tab_add(by[i], "", "");
  }
  cli_tab_end();
}

static void run(const cli_t *c) {
  char mid[12]; const char *rest = "";
  if (s_eq(c->name, "say")) { if (c->args[0]) send_message(c->room, c->args, ""); }
  else if (s_eq(c->name, "reply")) {
    if (!cli_find_said(c, 0, mid, sizeof(mid), &rest)) return;
    if (rest[0]) send_message(c->room, rest, mid);
    else cli_print(wtr("cli.words", "Please add your text. Example: reply 13:23:59 I agree"));
  }
  else if (s_eq(c->name, "edit")) {
    if (!cli_find_said(c, 1, mid, sizeof(mid), &rest)) return;
    if (rest[0]) edit_message(c->room, mid, rest);
    else cli_print(wtr("cli.words", "Please add your text. Example: reply 13:23:59 I agree"));
  }
  else if (s_eq(c->name, "like")) { if (cli_find_said(c, 0, mid, sizeof(mid), &rest)) like_message(c->room, mid, 0); }
  else if (s_eq(c->name, "unlike")) { if (cli_find_said(c, 0, mid, sizeof(mid), &rest)) like_message(c->room, mid, 1); }
  else if (s_eq(c->name, "delete")) { if (cli_find_said(c, 1, mid, sizeof(mid), &rest)) unsend_message(c->room, mid); }
  else if (s_eq(c->name, "who")) {
    if (c->room[0] != '#') {
      char l[80]; s_cpy(l, wtr("cli.who_two", "You and "), sizeof(l)); s_cat(l, c->room, sizeof(l));
      cli_print(l);
    } else if (s_pre(c->room, "#X5")) members_open(c->room);
    else cli_print(wtr("cli.who_all", "Everybody can read and write here."));
  }
  else if (s_eq(c->name, "find")) find_named(c->args);
  else if (s_eq(c->name, "groups")) groups_shown(c->args);
  else if (s_eq(c->name, "message")) message_one(c->room, c->args);
  else if (s_eq(c->name, "open")) {
    char t[80], id[48]; const char *rest;
    if (c->args[0] == '"' || c->args[0] == '\'') first_word(c->args, t, sizeof(t), &rest);
    else s_cpy(t, c->args, sizeof(t));
    if (t[0]) { if (find_target(t, id, sizeof(id))) open_target(id); }
    else cli_print(wtr("cli.open_what", "Type the name of a group or a callsign. Example: open portugal"));
  }
}

int chat_cli(const char *msg) {
  static cli_t c;
  if (!cli_read(msg, &c)) return 0;
  if (c.tab) tab(&c); else run(&c);
  return 1;
}
