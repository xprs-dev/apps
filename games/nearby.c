/* nearby.c -- the rules of a race with the people around: nearby.h. */
#include "nearby.h"

static nb_table T;
static char g_me[12];
static nb_say g_say;
static unsigned (*g_rnd)(unsigned);

static const char *const RAT[NB_RATS + 1] = {"", "bolt", "biscuit", "duchess", "pickle", "old-tom"};
static const int PAYS[NB_RATS + 1] = {0, 3, 4, 5, 6, 8};
static const int LUCK[NB_RATS + 1] = {0, 30, 24, 19, 15, 12};   /* of a hundred */

static int eq(const char *a, const char *b) {
  while (*a && *a == *b) { a++; b++; }
  return *a == *b;
}
static int less(const char *a, const char *b) {
  while (*a && *a == *b) { a++; b++; }
  return (unsigned char)*a < (unsigned char)*b;
}
static void cpy(char *d, const char *s, unsigned cap) {
  unsigned i = 0;
  while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; }
  d[i] = 0;
}
static void cat(char *d, const char *s, unsigned cap) {
  unsigned l = 0;
  while (d[l]) l++;
  if (l < cap) cpy(d + l, s, cap - l);
}
static void num(char *d, int v, unsigned cap) {
  char t[12];
  int i = 11;
  unsigned u = v < 0 ? 0u : (unsigned)v;
  t[i] = 0;
  do { t[--i] = (char)('0' + u % 10); u /= 10; } while (u && i);
  cat(d, t + i, cap);
}
static int read_num(const char **s) {
  int v = 0, k = 0;
  while (**s >= '0' && **s <= '9' && k++ < 6) v = v * 10 + (*(*s)++ - '0');
  return k ? v : -1;
}
static int rat_of(const char *w) {
  for (int i = 1; i <= NB_RATS; i++) if (eq(RAT[i], w)) return i;
  return 0;
}

const nb_table *nb_now(void) { return &T; }
const char *nb_rat(int r) { return r >= 1 && r <= NB_RATS ? RAT[r] : ""; }
int nb_pays(int r) { return r >= 1 && r <= NB_RATS ? PAYS[r] : 0; }

static nb_player *player(const char *call, int add) {
  for (int i = 0; i < T.n; i++) if (eq(T.p[i].call, call)) return &T.p[i];
  if (!add || T.n >= NB_PLAYERS || !call[0]) return 0;
  nb_player *p = &T.p[T.n++];
  cpy(p->call, call, sizeof p->call);
  p->points = p->rat = p->counted = 0;
  return p;
}

static void phase(int ph, long long now) { T.phase = ph; T.since = now; }

static void clear(void) {
  T.phase = NB_NONE;
  T.host = T.race = T.mine = T.n = 0;
  T.at[0] = T.poll[0] = T.said[0] = 0;
  T.since = T.heard = 0;
}

void nb_begin(const char *me, nb_say say, unsigned (*rnd)(unsigned n)) {
  clear();
  cpy(g_me, me, sizeof g_me);
  g_say = say;
  g_rnd = rnd;
}
void nb_leave(void) { clear(); }

/* ---- the host ---- */

static void new_bets(void) {
  T.mine = 0;
  for (int i = 0; i < T.n; i++) T.p[i].rat = T.p[i].counted = 0;
}

static void open_race(long long now) {
  char m[48] = "Race ";
  T.race++;
  num(m, T.race, sizeof m);
  cat(m, " of ", sizeof m);
  num(m, NB_RACES, sizeof m);
  cat(m, ". Pick your rat", sizeof m);
  new_bets();
  T.poll[0] = 0;
  T.heard = now;
  if (!g_say("poll", "", "", m, NB_BET_MS / 1000, T.poll)) { T.race--; clear(); return; }
  phase(NB_BETS, now);
}

void nb_start(long long now) {
  clear();
  T.host = 1;
  cpy(T.at, g_me, sizeof T.at);
  open_race(now);
}

static void draw(void) {
  int left[NB_RATS + 1];
  for (int i = 1; i <= NB_RATS; i++) left[i] = LUCK[i];
  for (int k = 0; k < NB_RATS; k++) {
    int sum = 0, i = 1;
    for (int j = 1; j <= NB_RATS; j++) sum += left[j];
    int at = (int)g_rnd((unsigned)sum);
    while (at >= left[i]) at -= left[i++];
    T.order[k] = i;
    left[i] = 0;
  }
}

/* The result as people can read it, and every phone too:
 * "Race 3 of 8: biscuit, old-tom, bolt, duchess, pickle. X1RD89 12, X1QZ3N 4"
 * Named are the players whose bets were heard, with all their points. */
static void close_race(long long now) {
  static char m[420];
  char id[8] = "";
  int first = 1;
  draw();
  cpy(m, "Race ", sizeof m);
  num(m, T.race, sizeof m);
  cat(m, " of ", sizeof m);
  num(m, NB_RACES, sizeof m);
  for (int k = 0; k < NB_RATS; k++) { cat(m, k ? ", " : ": ", sizeof m); cat(m, RAT[T.order[k]], sizeof m); }
  cat(m, ".", sizeof m);
  for (int i = 0; i < T.n; i++) {
    nb_player *p = &T.p[i];
    p->counted = p->rat != 0;
    if (!p->rat) continue;
    if (p->rat == T.order[0]) p->points += PAYS[p->rat];
    cat(m, first ? " " : ", ", sizeof m);
    first = 0;
    cat(m, p->call, sizeof m);
    cat(m, " ", sizeof m);
    num(m, p->points, sizeof m);
  }
  g_say("message", T.poll, "", m, 0, id);
  T.heard = now;
  phase(NB_RACE, now);
}

/* ---- the person ---- */

int nb_bet(int rat, long long now) {
  char id[8] = "";
  (void)now;
  if (T.phase != NB_BETS || rat < 1 || rat > NB_RATS) return 0;
  /* The host says its bet too: the others see it, and the race that is on
   * the air beside it reaches whoever missed it. */
  if (!g_say("reaction", T.poll, RAT[rat], "", 0, id) && !T.host) return 0;
  T.mine = rat;
  nb_player *p = player(g_me, 1);
  if (p) p->rat = rat;
  return 1;
}

/* ---- the air ---- */

static void heard_result(const char *m, long long now) {
  /* "Race N of M: a, b, c, d, e. CALL points, CALL points" */
  const char *s = m;
  int order[NB_RATS], k = 0, race, seen = 0;
  for (const char *w = "Race "; *w; w++) if (*s++ != *w) return;
  race = read_num(&s);
  if (race < 1 || race > NB_RACES) return;
  while (*s && *s != ':') s++;
  if (*s) s++;
  while (*s && k < NB_RATS) {
    char w[12];
    unsigned l = 0;
    while (*s == ' ' || *s == ',') s++;
    while (*s && *s != ',' && *s != '.' && *s != ' ') { if (l + 1 < sizeof w) w[l++] = *s; s++; }
    w[l] = 0;
    int r = rat_of(w);
    if (!r || (seen & (1 << r))) return;
    seen |= 1 << r;
    order[k++] = r;
  }
  if (k != NB_RATS) return;
  for (int i = 0; i < NB_RATS; i++) T.order[i] = order[i];
  for (int i = 0; i < T.n; i++) T.p[i].counted = 0;
  if (*s == '.') s++;
  while (*s) {
    char c[12];
    unsigned l = 0;
    while (*s == ' ' || *s == ',') s++;
    while (*s && *s != ' ' && *s != ',') { if (l + 1 < sizeof c) c[l++] = *s; s++; }
    c[l] = 0;
    while (*s == ' ') s++;
    int pts = read_num(&s);
    if (!l || pts < 0) break;
    nb_player *p = player(c, 1);
    if (p) { p->points = pts; p->counted = 1; }
  }
  T.race = race;
  phase(NB_RACE, now);
}

void nb_heard(const char *kind, const char *from, const char *id, const char *r,
              const char *vote, const char *m, const char *ts, long long now) {
  if (eq(from, g_me) || !from[0]) return;
  if (eq(kind, "poll")) {
    if (eq(id, T.poll) && T.poll[0]) return;
    if (eq(from, T.at) && !less(T.said, ts)) return;
    const char *s = m;
    while (*s && (*s < '0' || *s > '9')) s++;
    int race = read_num(&s);
    if (race < 1 || race > NB_RACES) return;
    if (T.phase != NB_NONE && !eq(from, T.at)) {
      /* Another table. Two people pressed Start at the same time, or two
       * groups met: near its beginning a table gives way to the one that is
       * further on, and on a tie to the host whose callsign comes first.
       * Everybody at it hears the same and decides the same. */
      int gone = T.phase == NB_OVER || (!T.host && now - T.heard >= NB_QUIET_MS);
      int yield = T.race <= 2 && (race > T.race || (race == T.race && less(from, T.at)));
      if (!gone && !yield) return;
      clear();
    }
    if (race <= T.race) T.n = 0;            /* a new game of the same host */
    cpy(T.at, from, sizeof T.at);
    cpy(T.poll, id, sizeof T.poll);
    cpy(T.said, ts, sizeof T.said);
    T.race = race;
    T.heard = now;
    new_bets();
    phase(NB_BETS, now);
    return;
  }
  if (!r[0] || !eq(r, T.poll)) {
    /* A result whose race was not heard: the table exists, and the points
     * are in it. */
    if (!eq(kind, "message") || T.host) return;
    if (T.phase != NB_NONE && !eq(from, T.at)) return;
    if (T.phase == NB_NONE) cpy(T.at, from, sizeof T.at);
    int was = T.race;
    int ph = T.phase;
    if (ph == NB_BETS) return;              /* late: a newer race is open */
    if (!less(T.said, ts)) return;
    T.mine = 0;
    heard_result(m, now);
    if (T.phase == NB_RACE && (T.race != was || ph == NB_NONE)) { T.heard = now; cpy(T.poll, r, sizeof T.poll); cpy(T.said, ts, sizeof T.said); }
    else if (ph == NB_NONE && T.phase != NB_RACE) clear();
    return;
  }
  if (eq(kind, "reaction")) {
    int rat = rat_of(vote);
    if (!rat || (T.phase != NB_BETS && T.phase != NB_CLOSED)) return;
    nb_player *p = player(from, 1);
    if (!p) return;
    p->rat = rat;
    return;
  }
  if (eq(kind, "message") && !T.host && eq(from, T.at) && (T.phase == NB_BETS || T.phase == NB_CLOSED)) {
    T.heard = now;
    heard_result(m, now);
  }
}

/* ---- the clock ---- */

int nb_left(long long now) {
  if (T.phase != NB_BETS) return 0;
  long long ms = (T.host ? NB_BET_MS : NB_GUEST_MS) - (now - T.since);
  return ms <= 0 ? 0 : (int)((ms + 999) / 1000);
}

int nb_tick(long long now) {
  long long in = now - T.since;
  switch (T.phase) {
    case NB_BETS:
      if (in >= (T.host ? NB_BET_MS : NB_GUEST_MS)) phase(NB_CLOSED, now);
      return 1;
    case NB_CLOSED:
      if (T.host && in >= NB_LATE_MS) { close_race(now); return 1; }
      break;
    case NB_RACE:
      if (in < NB_SHOW_MS) return 1;
      if (T.race >= NB_RACES) { phase(NB_OVER, now); return 1; }
      if (T.host) { open_race(now); return 1; }
      break;
    default: return 0;
  }
  if (!T.host && now - T.heard >= NB_QUIET_MS) { clear(); return 1; }
  return 0;
}
