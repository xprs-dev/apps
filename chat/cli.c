#include "cli.h"
#include "db.h"
#include "room.h"
#include "xprs_wasm_hal.h"
#include "../sdk/wapp_i18n.h"
#include "../sdk/wapp_xprs.h"
#include "../sdk/wapp_cli.h"

/* What was said in the room, newest first. */
typedef struct {
  char mid[12], who[24], body[80];
  int mine;
  cli_moment at;
} said_t;
#define SAID_MAX 200
static said_t g_said[SAID_MAX];

/* The messages of [day] ("" for any day) into g_said; how many. */
static int said_on(const char *room, const char *day) {
  static char rows[60000];
  unsigned long long from = 0, to = 0;
  if (day[0]) { from = cli_day_start(day); if (!from) return 0; to = from + 86400; }
  if (room_said(room, from, to, SAID_MAX, rows, sizeof(rows)) <= 0) return 0;
  const char *cur = rows; static char o[600];
  int n = 0;
  while (n < SAID_MAX && next_object(&cur, o, sizeof(o))) {
    said_t *s = &g_said[n++];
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

static const char *today(void) {
  static cli_moment m;
  m = cli_moment_of(hal_time_epoch());
  return m.day;
}

/* Two were said in the same second: then who said it is part of the name. */
static int doubled(int n, int i) {
  for (int k = 0; k < n; k++)
    if (k != i && s_eq(g_said[k].at.time, g_said[i].at.time) && s_eq(g_said[k].at.day, g_said[i].at.day)) return 1;
  return 0;
}

static void name_of(int n, int i, int dated, char *out, unsigned m) {
  out[0] = 0;
  if (dated) { s_cpy(out, g_said[i].at.day, m); s_cat(out, " ", m); }
  s_cat(out, g_said[i].at.time, m);
  if (doubled(n, i)) { s_cat(out, " ", m); s_cat(out, g_said[i].who, m); }
}

/* Tab: the messages whose name begins with what is typed. A clock is today's
 * and a date any day's; with nothing typed today's, or the last ones when
 * nobody said anything today. */
#define SHOWN 30
static void offer_said(const char *room, const char *typed, int mine_only) {
  char day[11] = "";
  int by_date = 0;
  for (const char *p = typed; *p && *p != ' '; p++) if (*p == '-') by_date = 1;
  if (by_date && s_len(typed) >= 10) { for (int i = 0; i < 10; i++) day[i] = typed[i]; day[10] = 0; }
  int n = said_on(room, by_date ? day : today());
  if (!n && !by_date) { n = said_on(room, ""); by_date = 1; }
  static int at[SHOWN]; int k = 0;
  char v[48];
  for (int i = 0; i < n && k < SHOWN; i++) {
    if (mine_only && !g_said[i].mine) continue;
    name_of(n, i, by_date, v, sizeof(v));
    if (cli__pre(v, typed)) at[k++] = i;
  }
  /* A date of another day as well, while what is typed could be either. */
  if (!k && !by_date && typed[0]) {
    n = said_on(room, "");
    for (int i = 0; i < n && k < SHOWN; i++) {
      if (mine_only && !g_said[i].mine) continue;
      name_of(n, i, 1, v, sizeof(v));
      if (cli__pre(v, typed)) at[k++] = i;
    }
    by_date = 1;
  }
  while (k-- > 0) {   /* the newest last, next to the line being typed */
    name_of(n, at[k], by_date, v, sizeof(v));
    cli_tab_add(v, g_said[at[k]].who, g_said[at[k]].body);
  }
}

/* The message [args] names, into [mid]; what follows it in [rest]. Says why
 * when there is none. */
static int find_said(const cli_t *c, int mine_only, char *mid, unsigned m, const char **rest) {
  char day[11], time[9];
  if (!cli_when(c->args, day, time, rest)) {
    cli_print(wtr("cli.when", "Which message? Name it by its time, 13:23:59, or 2026-12-21 13:23:59 for another day. Tab shows them."));
    return 0;
  }
  int n = said_on(c->room, day[0] ? day : today());
  int hits = 0, hit = -1, named = -1;
  for (int i = 0; i < n; i++) {
    if (!s_pre(g_said[i].at.time, time) || (mine_only && !g_said[i].mine)) continue;
    hits++; hit = i;
    unsigned l = s_len(g_said[i].who);
    if (named < 0 && cli__pre(*rest, g_said[i].who) && ((*rest)[l] == 0 || (*rest)[l] == ' ')) named = i;
  }
  if (hits > 1 && named >= 0) {
    *rest += s_len(g_said[named].who);
    while (**rest == ' ') (*rest)++;
    hit = named; hits = 1;
  }
  if (hits == 1) { s_cpy(mid, g_said[hit].mid, m); return 1; }
  if (!hits) {
    cli_print(mine_only ? wtr("cli.none_mine", "You said nothing here at that time.")
                        : wtr("cli.none", "Nobody said anything here at that time."));
    return 0;
  }
  cli_print(wtr("cli.several", "Several match:"));
  for (int i = n - 1; i >= 0; i--) {
    if (!s_pre(g_said[i].at.time, time) || (mine_only && !g_said[i].mine)) continue;
    char l[160] = "  ", v[48];
    name_of(n, i, day[0] != 0, v, sizeof(v));
    s_cat(l, v, sizeof(l)); s_cat(l, "  ", sizeof(l)); s_cat(l, g_said[i].body, sizeof(l));
    cli_print(l);
  }
  return 0;
}

/* `@` and a few letters: who was heard in this room. */
static void offer_people(const char *room, const char *typed) {
  const char *w = typed;
  for (const char *p = typed; *p; p++) if (*p == ' ') w = p + 1;
  if (*w != '@') return;
  int n = said_on(room, "");
  static char v[CLI_ARGS_MAX];
  for (int i = 0, k = 0; i < n && k < SHOWN; i++) {
    int seen = g_said[i].mine || !cli__pre(g_said[i].who, w + 1);
    for (int j = 0; j < i && !seen; j++) seen = s_eq(g_said[j].who, g_said[i].who);
    if (seen) continue;
    unsigned lead = (unsigned)(w - typed);
    s_cpy(v, typed, lead + 1 < sizeof(v) ? lead + 1 : sizeof(v));
    s_cat(v, "@", sizeof(v)); s_cat(v, g_said[i].who, sizeof(v));
    cli_tab_add(v, g_said[i].who, ""); k++;
  }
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

static void tab(const cli_t *c) {
  char day[11], time[9]; const char *rest = "";
  int whole = cli_when(c->args, day, time, &rest) && rest[0];
  cli_tab_begin();
  if (s_eq(c->name, "like") || s_eq(c->name, "unlike")) offer_said(c->room, c->args, 0);
  else if (s_eq(c->name, "delete")) offer_said(c->room, c->args, 1);
  else if (s_eq(c->name, "reply") || s_eq(c->name, "edit")) {
    offer_said(c->room, c->args, s_eq(c->name, "edit"));
    if (whole) offer_people(c->room, c->args);
  }
  else if (s_eq(c->name, "say")) offer_people(c->room, c->args);
  else if (s_eq(c->name, "open") || s_eq(c->name, "find")) offer_named(c->args);
  cli_tab_end();
}

static void run(const cli_t *c) {
  char mid[12]; const char *rest = "";
  if (s_eq(c->name, "say")) { if (c->args[0]) send_message(c->room, c->args, ""); }
  else if (s_eq(c->name, "reply")) {
    if (!find_said(c, 0, mid, sizeof(mid), &rest)) return;
    if (rest[0]) send_message(c->room, rest, mid);
    else cli_print(wtr("cli.words", "And the words? For example: reply 13:23:59 I agree"));
  }
  else if (s_eq(c->name, "edit")) {
    if (!find_said(c, 1, mid, sizeof(mid), &rest)) return;
    if (rest[0]) edit_message(c->room, mid, rest);
    else cli_print(wtr("cli.words", "And the words? For example: reply 13:23:59 I agree"));
  }
  else if (s_eq(c->name, "like")) { if (find_said(c, 0, mid, sizeof(mid), &rest)) like_message(c->room, mid, 0); }
  else if (s_eq(c->name, "unlike")) { if (find_said(c, 0, mid, sizeof(mid), &rest)) like_message(c->room, mid, 1); }
  else if (s_eq(c->name, "delete")) { if (find_said(c, 1, mid, sizeof(mid), &rest)) unsend_message(c->room, mid); }
  else if (s_eq(c->name, "read")) {
    unsigned n = 0;
    for (const char *p = c->args; *p >= '0' && *p <= '9' && n < 1000; p++) n = n * 10 + (unsigned)(*p - '0');
    char m[140] = "{\"type\":\"ui.convo.show\",\"id\":\"", nb[12];
    jesc(m, sizeof(m), c->room);
    s_cat(m, "\",\"last\":", sizeof(m)); u_itoa(n ? n : 15, nb); s_cat(m, nb, sizeof(m)); s_cat(m, "}", sizeof(m));
    hal_msg_send(m, s_len(m));
  }
  else if (s_eq(c->name, "who")) {
    if (c->room[0] != '#') {
      char l[80]; s_cpy(l, wtr("cli.who_two", "You and "), sizeof(l)); s_cat(l, c->room, sizeof(l));
      cli_print(l);
    } else if (s_pre(c->room, "#X5")) members_open(c->room);
    else cli_print(wtr("cli.who_all", "Everybody can read and write here."));
  }
  else if (s_eq(c->name, "find")) find_named(c->args);
  else if (s_eq(c->name, "open")) {
    char t[48]; s_cpy(t, c->args, sizeof(t));
    for (int i = 0; t[i]; i++) { if (t[i] == ' ') { t[i] = 0; break; } t[i] = s_up(t[i]); }
    if (t[0] && room_renderable(t)) open_target(t);
    else cli_print(wtr("cli.open_what", "Open whom? A callsign such as x1abcd, or a group such as #portugal. find looks for a name."));
  }
}

int chat_cli(const char *msg) {
  static cli_t c;
  if (!cli_read(msg, &c)) return 0;
  if (c.tab) tab(&c); else run(&c);
  return 1;
}
