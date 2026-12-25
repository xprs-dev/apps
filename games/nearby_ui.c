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
#include "scene.h"

#define RUN_MS 7000             /* how long the rats run */

static int g_open, g_in;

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

static const char *const NAME[] = {"", "Bolt", "Biscuit", "Duchess", "Pickle", "Old Tom"};
static const char *const COLOR[] = {"", "#C2410C", "#B45309", "#0E7490", "#4D7C0F", "#7E22CE"};

/* Everybody at the table, the best first. */
static void points(const nb_table *t) {
  int done[NB_PLAYERS] = {0};
  char me[24] = "", v[16];
  uint32_t n = hal_identity(me, sizeof me - 1);
  me[n < sizeof me ? n : sizeof me - 1] = 0;
  if (!t->n) return;
  sc_block("head"); sc_str("title", wtr("nb.points", "Points")); sc_end();
  sc_block("rows"); sc_items();
  for (int k = 0; k < t->n; k++) {
    int best = -1;
    for (int i = 0; i < t->n; i++) if (!done[i] && (best < 0 || t->p[i].points > t->p[best].points)) best = i;
    done[best] = 1;
    const nb_player *p = &t->p[best];
    v[0] = 0;
    num(v, sizeof v, p->points);
    sc_item(); sc_str("title", p->call); sc_str("trail", v);
    if (t->phase == NB_BETS && p->rat) sc_str("sub", NAME[p->rat]);
    if (cli__eq(p->call, me)) sc_yes("me");
  }
  sc_end();
}

static void one(const char *id, const char *label, int plain) {
  sc_block("choices"); sc_items();
  sc_item(); sc_str("id", id); sc_str("label", label);
  if (plain) sc_yes("plain");
  sc_end();
}

void nbui_draw(void) {
  const nb_table *t = nb_now();
  live();
  char key[32] = "nb", w[120] = "";
  int bets = t->phase == NB_BETS || t->phase == NB_CLOSED;
  num(key, sizeof key, g_in * 10 + (bets ? 1 : t->phase == NB_RACE || t->phase == NB_OVER ? 2 : 0));
  if (g_in) cli__cat(key, sizeof key, t->poll);
  sc_begin(key, "#7E22CE");
  if (!g_in || t->phase == NB_NONE) {
    int open = t->phase != NB_NONE && t->phase != NB_OVER;
    sc_block("pic"); sc_str("pic", "media/covers/nearby.svg"); sc_num("height", 180); sc_end();
    if (open) {
      cli__cat(w, sizeof w, t->at);
      cli__cat(w, sizeof w, " ");
      cli__cat(w, sizeof w, wtr("nb.runs", "has a race open"));
      sc_text(w, "big");
    } else sc_text(g_in ? wtr("nb.gone", "The host cannot be heard any more.") : wtr("nb.none", "No race nearby yet"), "big");
    sc_text(wtr("nb.how", "Everybody bets on the same five rats. The winning rat pays points, and after eight races the most points win."), "quiet");
    sc_dock();
    one(open ? "join" : "start", open ? wtr("ui.join", "Join the race") : wtr("ui.start", "Start a race"), 0);
    sc_show("play");
    return;
  }
  if (bets) {
    char left[12] = "", rat[24] = "-";
    num(left, sizeof left, nb_left(now()));
    if (t->mine) { rat[0] = 0; cli__cat(rat, sizeof rat, NAME[t->mine]); }
    char r[16] = "";
    num(r, sizeof r, t->race); cli__cat(r, sizeof r, "/"); num(r, sizeof r, NB_RACES);
    sc_block("chips"); sc_items();
    sc_item(); sc_str("value", r); sc_str("label", wtr("nb.race", "Race"));
    sc_item(); sc_str("value", left); sc_str("label", wtr("nb.secs", "Seconds left"));
    sc_item(); sc_str("value", rat); sc_str("label", wtr("nb.yours", "Your rat"));
    sc_end();
    sc_text(t->phase == NB_CLOSED ? wtr("nb.closed", "The bets are closed") : wtr("nb.pick", "Which rat is yours?"), "big");
    if (t->phase == NB_BETS) {
      sc_block("choices"); sc_items();
      for (int i = 1; i <= NB_RATS; i++) {
        char id[4] = "r0", x[24] = "+", who[80] = "";
        id[1] = (char)('0' + i);
        num(x, sizeof x, nb_pays(i));
        for (int k = 0; k < t->n; k++) if (t->p[k].rat == i) { if (who[0]) cli__cat(who, sizeof who, ", "); cli__cat(who, sizeof who, t->p[k].call); }
        sc_item(); sc_str("id", id); sc_str("label", NAME[i]); sc_str("trail", x); sc_str("color", COLOR[i]);
        if (who[0]) sc_str("sub", who);
        if (i != t->mine) sc_yes("plain");
      }
      sc_end();
    }
    points(t);
  } else {
    sc_block("race"); sc_num("ms", RUN_MS); sc_str("pic", "media/rat.svg");
    sc_items();
    for (int rat = 1; rat <= NB_RATS; rat++) {
      int place = 0;
      while (place < NB_RATS - 1 && t->order[place] != rat) place++;
      char pl[4] = "1.";
      pl[0] = (char)('1' + place);
      sc_item(); sc_str("title", NAME[rat]); sc_str("color", COLOR[rat]);
      sc_num("end", 74 + 6 * place); sc_str("place", pl);
      if (rat == t->mine) sc_yes("me");
    }
    sc_end();
    sc_after = RUN_MS + 150;
    int won = t->mine && t->mine == t->order[0], me = -1;
    char mine[24] = "";
    uint32_t n = hal_identity(mine, sizeof mine - 1);
    mine[n < sizeof mine ? n : sizeof mine - 1] = 0;
    for (int i = 0; i < t->n; i++) if (cli__eq(t->p[i].call, mine)) me = i;
    int unheard = t->mine && (me < 0 || !t->p[me].counted);
    char r[160] = "";
    cli__cat(r, sizeof r, NAME[t->order[0]]);
    cli__cat(r, sizeof r, " ");
    cli__cat(r, sizeof r, wtr("nb.wins", "wins"));
    cli__cat(r, sizeof r, ".");
    if (unheard) { cli__cat(r, sizeof r, " "); cli__cat(r, sizeof r, wtr("nb.unheard", "Your bet did not reach the host.")); }
    else if (won) { cli__cat(r, sizeof r, " +"); num(r, sizeof r, nb_pays(t->mine)); }
    sc_text(r, unheard || (t->mine && !won) ? "bad" : won ? "good" : "big");
    points(t);
  }
  sc_dock();
  if (t->phase == NB_OVER) one("start", wtr("ui.newgame", "New game"), 0);
  sc_show("play");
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
}

int nbui_tap(const char *id) {
  if (cli__eq(id, "start")) { g_in = 1; nb_start(now()); }
  else if (cli__eq(id, "join")) g_in = 1;
  else if (id[0] == 'r' && id[1] >= '1' && id[1] <= '5') nb_bet(id[1] - '0', now());
  nbui_draw();
  return 1;
}

/* The arrow of the page is the way out; a table without its host closes. */
void nbui_leave(void) {
  g_in = 0;
  if (nb_now()->host) nb_leave();
  live();
}

void nbui_tick(void) {
  if (!g_open) return;
  nbui_events();
  nb_tick(now());
}
