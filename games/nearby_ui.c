/*
 * nearby_ui.c -- the race with the people around, on a phone (nearby_ui.h).
 *
 * The three packets of a table are ordinary XPRS (docs/plan-nearby.md): a
 * poll, votes and a signed reply, all `scope:local`, so they stay on
 * Bluetooth and the local network. The core airs, signs and repeats them; the
 * wapp names keys and values. It listens only while its page is open.
 */
#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_i18n.h"
#include "../sdk/wapp_cli.h"
#include "../sdk/wapp_xprs.h"
#include "nearby.h"
#include "nearby_ui.h"

#define LANE 14                 /* steps of the track */
#define RUN_MS 9000             /* how long the rats run */

static int g_open, g_in, g_shown = -1;
static char g_was[2400], g_pts[1400];

static long long now(void) { return (long long)hal_time_ms(); }

static unsigned rnd(unsigned n) {
  unsigned char b[4] = {0, 0, 0, 0};
  hal_crypto_random((char *)b, 4);
  unsigned v = (unsigned)b[0] | ((unsigned)b[1] << 8) | ((unsigned)b[2] << 16) | ((unsigned)b[3] << 24);
  return n ? v % n : 0;
}

static void num(char *o, unsigned cap, int v) {
  char t[12];
  int i = 11;
  unsigned u = v < 0 ? 0u : (unsigned)v;
  t[i] = 0;
  do { t[--i] = (char)('0' + u % 10); u /= 10; } while (u && i);
  cli__cat(o, cap, t + i);
}

/* ---- the air ---- */

/* YYYY-MM-DD_HH:MM:SS, UTC (XPRS.md 4.8). */
static void stamp(char *o, unsigned long long epoch) {
  unsigned s = (unsigned)(epoch % 86400ULL);
  long z = (long)(epoch / 86400ULL) + 719468;
  long era = z / 146097;
  unsigned long doe = (unsigned long)(z - era * 146097);
  unsigned long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  unsigned long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned long mp = (5 * doy + 2) / 153;
  unsigned v[6];
  v[2] = (unsigned)(doy - (153 * mp + 2) / 5 + 1);
  v[1] = (unsigned)(mp < 10 ? mp + 3 : mp - 9);
  v[0] = (unsigned)((long)yoe + era * 400) + (v[1] <= 2);
  v[3] = s / 3600; v[4] = s / 60 % 60; v[5] = s % 60;
  static const char after[] = "--_::";
  char *p = o;
  for (int d = 1000; d; d /= 10) *p++ = (char)('0' + v[0] / (unsigned)d % 10);
  for (int i = 1; i < 6; i++) {
    *p++ = after[i - 1];
    *p++ = (char)('0' + v[i] / 10);
    *p++ = (char)('0' + v[i] % 10);
  }
  *p = 0;
}

static int say(const char *kind, const char *r, const char *vote, const char *m, int until, char id[8]) {
  static char p[900];
  char ts[24], me[24] = "";
  unsigned long long t = hal_time_epoch();
  uint32_t n = hal_identity(me, sizeof me - 1);
  me[n < sizeof me ? n : sizeof me - 1] = 0;
  if (!me[0]) return 0;
  stamp(ts, t);
  p[0] = 0;
  pkt_put(p, sizeof p, "t", kind);
  pkt_put(p, sizeof p, "f", me);
  pkt_put(p, sizeof p, "d", NB_GROUP);
  pkt_put(p, sizeof p, "scope", "local");
  pkt_put(p, sizeof p, "ts", ts);
  if (r[0]) pkt_put(p, sizeof p, "r", r);
  if (vote[0]) pkt_put(p, sizeof p, "vote", vote);
  if (cli__eq(kind, "poll")) {
    char opt[64] = "";
    for (int i = 1; i <= NB_RATS; i++) { if (i > 1) cli__cat(opt, sizeof opt, ","); cli__cat(opt, sizeof opt, nb_rat(i)); }
    pkt_put(p, sizeof p, "opt", opt);
    stamp(ts, t + (unsigned)until);
    pkt_put(p, sizeof p, "until", ts);
  }
  if (m[0]) pkt_put(p, sizeof p, "m", m);
  unsigned l = pkt_end(p, sizeof p);
  return hal_xprs_send(p, l, id, 8) == 0;
}

void nbui_events(void) {
  static char topic[40], row[4096];
  while (hal_event_available() > 0) {
    char kind[16], from[24], id[12], r[12], vote[16], sig[16];
    static char m[600];
    uint32_t n = hal_event_recv(topic, sizeof topic - 1, row, sizeof row - 1);
    if (!n) break;
    row[n < sizeof row ? n : sizeof row - 1] = 0;
    char to[24] = "", ts[24] = "", old[24];
    pkt_get(row, "d", to, sizeof to);
    if (!cli__eq(to, NB_GROUP)) continue;
    kind[0] = from[0] = id[0] = r[0] = vote[0] = m[0] = sig[0] = 0;
    row_get(row, "sig", sig, sizeof sig);
    if (cli__eq(sig, "forged")) continue;
    row_get(row, "id", id, sizeof id);
    pkt_get(row, "t", kind, sizeof kind);
    pkt_get(row, "f", from, sizeof from);
    pkt_get(row, "r", r, sizeof r);
    pkt_get(row, "vote", vote, sizeof vote);
    pkt_get(row, "m", m, sizeof m);
    /* A race of this morning, handed on by a station that kept it. Minutes of
     * room, because a phone without internet may have its clock wrong. */
    pkt_get(row, "ts", ts, sizeof ts);
    stamp(old, hal_time_epoch() - 300);
    unsigned k = 0;
    while (ts[k] && ts[k] == old[k]) k++;
    if (ts[k] < old[k]) continue;
    nb_heard(kind, from, id, r, vote, m, ts, now());
  }
}

/* ---- the screen ---- */

static void set(const char *field, const char *value, int quoted) {
  static char o[2800];
  o[0] = 0;
  cli__cat(o, sizeof o, "{\"type\":\"ui.field.set\",\"field\":\"");
  cli__cat(o, sizeof o, field);
  cli__cat(o, sizeof o, quoted ? "\",\"value\":\"" : "\",\"value\":");
  cli__cat(o, sizeof o, value);
  cli__cat(o, sizeof o, quoted ? "\"}" : "}");
  hal_msg_send(o, cli__len(o));
}
static void show(const char *name, int on) {
  char f[40] = "";
  cli__cat(f, sizeof f, name);
  cli__cat(f, sizeof f, "__hidden");
  set(f, on ? "false" : "true", 0);
}

static const char *name_of(int rat) {
  static const char *const N[] = {"", "Bolt", "Biscuit", "Duchess", "Pickle", "Old Tom"};
  return N[rat];
}

static char g_v[2400];
static void v(const char *t) { cli__cat(g_v, sizeof g_v, t); }
static void v_esc(const char *t) { cli__esc(g_v, sizeof g_v, t); }
static void v_num(int n) { num(g_v, sizeof g_v, n); }
static int g_items, g_secs;
static void section(const char *title) {
  if (g_secs) v("]},");
  v("{\"title\":\"");
  v_esc(title);
  v("\",\"items\":[");
  g_secs++;
  g_items = 0;
}
static void item(const char *label, int mono) {
  if (g_items++) v(",");
  v("{\"label\":\"");
  v_esc(label);
  v(mono ? "\",\"mono\":true,\"value\":\"" : "\",\"value\":\"");
}
static void item_end(void) { v("\"}"); }

/* Where a rat is [ms] into the race: place 0 is home at two thirds of the
 * time, the last just at its end. A little unevenness, the same on every
 * phone, so that the lead changes. */
static int step_of(int place, int rat, int ms, const char *poll) {
  int home = RUN_MS * (62 + 9 * place) / 100;
  if (ms >= home) return LANE;
  int at = ms * LANE / home;
  int k = ms / 2000 + rat * 3 + poll[place % 6];
  if (ms > 1500 && home - ms > 1500) at += (k * 7 % 5) - 2;
  return at < 0 ? 0 : at >= LANE ? LANE - 1 : at;
}

static void lanes(const nb_table *t) {
  long long in = now() - t->since;
  int ms = in > RUN_MS || t->phase == NB_OVER ? RUN_MS : (int)in;
  for (int rat = 1; rat <= NB_RATS; rat++) {
    int place = 0;
    while (place < NB_RATS - 1 && t->order[place] != rat) place++;
    int at = step_of(place, rat, ms, t->poll);
    char l[32] = "";
    if (rat == t->mine) cli__cat(l, sizeof l, "* ");
    cli__cat(l, sizeof l, name_of(rat));
    item(l, 1);
    for (int i = 0; i < LANE; i++) v(i < at ? "-" : i == at ? ">" : ".");
    v("|");
    if (at >= LANE) { v(" "); v_num(place + 1); }
    item_end();
  }
}

static void bets(const nb_table *t) {
  for (int rat = 1; rat <= NB_RATS; rat++) {
    int k = 0;
    item(name_of(rat), 0);
    for (int i = 0; i < t->n; i++) {
      if (t->p[i].rat != rat) continue;
      if (k++) v(", ");
      v_esc(t->p[i].call);
    }
    if (!k) v("-");
    item_end();
  }
}

static void points(const nb_table *t) {
  int done[NB_PLAYERS] = {0};
  if (!t->n) return;
  section(wtr("nb.points", "Points"));
  for (int k = 0; k < t->n && k < 12; k++) {
    int best = -1;
    for (int i = 0; i < t->n; i++) if (!done[i] && (best < 0 || t->p[i].points > t->p[best].points)) best = i;
    done[best] = 1;
    item(t->p[best].call, 0);
    v_num(t->p[best].points);
    item_end();
  }
}

/* While this person is at a table the page is live: the host keeps the radio
 * attentive, and lets it go by itself when the page is left. */
static void live(void) {
  static int was;
  int on = g_in && nb_now()->phase != NB_NONE && nb_now()->phase != NB_OVER;
  if (on == was) return;
  was = on;
  const char *m = on ? "{\"type\":\"page.live\",\"on\":true}" : "{\"type\":\"page.live\",\"on\":false}";
  hal_msg_send(m, cli__len(m));
}

static void draw(void) {
  live();
  const nb_table *t = nb_now();
  int view = !g_in ? (t->phase == NB_NONE || t->phase == NB_OVER ? 0 : 1)
             : t->phase == NB_BETS ? 2 : t->phase == NB_NONE ? 4 : t->phase == NB_OVER ? 5 : 3;
  char title[200] = "";
  g_v[0] = 0;
  g_items = g_secs = 0;
  v("[");
  if (view == 0) {
    section(wtr("nb.title", "Rat Race with people nearby"));
    item(wtr("nb.now", "Right now"), 0);
    v_esc(wtr("nb.none", "No race nearby. Start one and the phones around you can join."));
    item_end();
  } else if (view == 1) {
    section(wtr("nb.title", "Rat Race with people nearby"));
    item(wtr("nb.open", "A race is open"), 0);
    v_esc(t->at);
    item_end();
  } else if (view == 4) {
    section(wtr("nb.title", "Rat Race with people nearby"));
    item(wtr("nb.now", "Right now"), 0);
    v_esc(wtr("nb.gone", "The host cannot be heard any more. You can start a new race."));
    item_end();
  } else {
    cli__cat(title, sizeof title, wtr("nb.race", "Race"));
    cli__cat(title, sizeof title, " ");
    num(title, sizeof title, t->race);
    cli__cat(title, sizeof title, "/");
    num(title, sizeof title, NB_RACES);
    cli__cat(title, sizeof title, ". ");
    int in = (int)(now() - t->since);
    if (view == 2) {
      cli__cat(title, sizeof title, t->mine ? wtr("nb.bet_on", "Your rat is") : wtr("nb.pick", "Pick your rat"));
      if (t->mine) { cli__cat(title, sizeof title, " "); cli__cat(title, sizeof title, name_of(t->mine)); }
      cli__cat(title, sizeof title, ". ");
      num(title, sizeof title, nb_left(now()));
      cli__cat(title, sizeof title, " s");
    } else if (t->phase == NB_CLOSED) {
      cli__cat(title, sizeof title, wtr("nb.closed", "The bets are closed"));
    } else if (t->phase == NB_RACE && in < RUN_MS) {
      cli__cat(title, sizeof title, wtr("nb.run", "They are off!"));
    } else {
      int me = -1;
      char mine[24] = "";
      uint32_t n = hal_identity(mine, sizeof mine - 1);
      mine[n < sizeof mine ? n : sizeof mine - 1] = 0;
      for (int i = 0; i < t->n; i++) if (cli__eq(t->p[i].call, mine)) me = i;
      cli__cat(title, sizeof title, name_of(t->order[0]));
      cli__cat(title, sizeof title, " ");
      cli__cat(title, sizeof title, wtr("nb.wins", "wins"));
      cli__cat(title, sizeof title, ". ");
      if (t->mine && (me < 0 || !t->p[me].counted)) cli__cat(title, sizeof title, wtr("nb.unheard", "Your bet did not reach the host."));
      else if (t->mine && t->mine == t->order[0]) {
        cli__cat(title, sizeof title, wtr("nb.you_win", "Points for you"));
        cli__cat(title, sizeof title, ": ");
        num(title, sizeof title, nb_pays(t->mine));
      }
    }
    section(title);
    if (t->phase == NB_RACE || t->phase == NB_OVER) lanes(t);
    else bets(t);
  }
  v("]}]");
  if (view != g_shown) {
    g_shown = view;
    show("nb_start", view == 0 || view == 4 || view == 5);
    show("nb_join", view == 1);
    show("nb_leave", view >= 2);
    static char b[] = "nb_rat1";
    for (int i = 1; i <= NB_RATS; i++) { b[6] = (char)('0' + i); show(b, view == 2); }
    show("game_log", view < 2);
    show("game_input", view < 2);
    show("game_send", view < 2);
    g_was[0] = 0;
  }
  if (!cli__eq(g_v, g_was)) {
    g_was[0] = 0;
    cli__cat(g_was, sizeof g_was, g_v);
    set("nb_view", g_v, 0);
  }
  /* The points stand under the buttons, so that these never move. Nobody
   * reads who won before the rats are home. */
  if (t->phase == NB_RACE && now() - t->since < RUN_MS && view >= 2) return;
  g_v[0] = 0;
  g_items = g_secs = 0;
  v("[");
  if (view >= 2 && view != 4) points(t);
  v(g_secs ? "]}]" : "]");
  if (cli__eq(g_v, g_pts)) return;
  g_pts[0] = 0;
  cli__cat(g_pts, sizeof g_pts, g_v);
  set("nb_points", g_v, 0);
}

void nbui_open(void) {
  if (g_open) return;
  g_open = 1;
  char me[24] = "";
  uint32_t n = hal_identity(me, sizeof me - 1);
  me[n < sizeof me ? n : sizeof me - 1] = 0;
  nb_begin(me, say, rnd);
  hal_event_subscribe("xprs.poll", 9);
  hal_event_subscribe("xprs.reaction", 13);
  hal_event_subscribe("xprs.message", 12);
  draw();
}

int nbui_command(const char *c) {
  if (cli__eq(c, "nb_start")) { g_in = 1; nb_start(now()); }
  else if (cli__eq(c, "nb_join")) g_in = 1;
  else if (cli__eq(c, "nb_leave")) { g_in = 0; if (nb_now()->host) nb_leave(); }
  else if (cli__pre(c, "nb_rat") && c[6] >= '1' && c[6] <= '5' && !c[7]) nb_bet(c[6] - '0', now());
  else return 0;
  draw();
  return 1;
}

void nbui_tick(void) {
  if (!g_open) return;
  nbui_events();
  nb_tick(now());
  draw();
}
