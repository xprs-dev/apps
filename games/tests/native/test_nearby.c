/*
 * A room of phones playing nearby.c over an air that loses packets, delays
 * them and repeats some. Every phone runs the same rules as the wapp; the
 * test only plays the people and the radio. run.sh runs it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nearby.c"

#define MAXN 12
static struct { nb_table t; char me[12]; int away; } node[MAXN];
static int N, cur, loss;
static long long now;
static unsigned seed = 11;
static int checks, fails;
static unsigned rnd(unsigned n) { seed = seed * 1103515245u + 12345u; return n ? (seed >> 8) % n : 0; }
static void ok(int c, const char *w) { checks++; if (!c && fails++ < 20) printf("FAILED: %s\n", w); }

typedef struct { long long at; int to; char kind[10], from[12], id[8], r[8], vote[12], ts[24], m[420]; } pkt;
static pkt air[4000];
static int nair, sent, longest;
static unsigned nid;

static void in(int i) { cur = i; T = node[i].t; strcpy(g_me, node[i].me); }
static void done(void) { node[cur].t = T; }

static int say(const char *kind, const char *r, const char *vote, const char *m, int until, char id[8]) {
  (void)until;
  sprintf(id, "%06x", (++nid * 7919u) & 0xffffffu);
  sent++;
  if (!strcmp(kind, "message") && (int)strlen(m) > longest) longest = (int)strlen(m);
  for (int k = 0; k < N; k++) {
    if (k == cur || (int)rnd(100) < loss) continue;
    for (int copies = 1 + (rnd(4) == 0); copies; copies--) {
      if (nair >= 4000) continue;
      pkt *p = &air[nair++];
      p->at = now + 200 + rnd(4500);
      p->to = k;
      strcpy(p->kind, kind); strcpy(p->from, g_me); strcpy(p->id, id);
      strcpy(p->r, r); strcpy(p->vote, vote); strcpy(p->m, m); sprintf(p->ts, "%014lld", now);
    }
  }
  return 1;
}

static void step(int bets) {
  now += 250;
  for (int i = 0; i < nair; i++) {
    if (air[i].at > now) continue;
    pkt p = air[i];
    air[i--] = air[--nair];
    if (node[p.to].away) continue;
    in(p.to);
    nb_heard(p.kind, p.from, p.id, p.r, p.vote, p.m, p.ts, now);
    done();
  }
  for (int i = 0; i < N; i++) {
    if (node[i].away) continue;
    in(i);
    nb_tick(now);
    if (bets && T.phase == NB_BETS && !T.mine && rnd(20) == 0) nb_bet(1 + (int)rnd(5), now);
    done();
  }
}

static void room(int n, int l) {
  N = n; loss = l; nair = 0; sent = 0;
  for (int i = 0; i < n; i++) {
    static const char L[] = "ACDEFGHJKLMN";
    sprintf(node[i].me, "X1%c%cAA", L[i], L[i]);
    node[i].away = 0;
    in(i);
    nb_begin(node[i].me, say, rnd);
    done();
  }
}
static void start(int i) { in(i); nb_start(now); done(); }
static nb_player *who(int at, const char *call) {
  for (int i = 0; i < node[at].t.n; i++) if (!strcmp(node[at].t.p[i].call, call)) return &node[at].t.p[i];
  return 0;
}

/* One whole game; how many bets, how many of them the host counted. */
static void game(int n, int l, int *bets, int *counted, int *finished) {
  room(n, l);
  start(0);
  int last = 0;
  for (int k = 0; k < 4 * 400; k++) {
    int before = node[0].t.phase;
    step(1);
    if (before == NB_CLOSED && node[0].t.phase == NB_RACE) {
      last = node[0].t.race;
      for (int i = 1; i < n; i++) {
        nb_player *p = who(0, node[i].me);
        if (node[i].t.mine && !strcmp(node[i].t.poll, node[0].t.poll)) { (*bets)++; if (p && p->counted) (*counted)++; }
      }
    }
    if (node[0].t.phase == NB_OVER) {
      for (int j = 0; j < 12; j++) step(1);     /* the last result arrives */
      break;
    }
  }
  ok(last == NB_RACES, "a game has all its races");
  for (int i = 1; i < n; i++) if (node[i].t.phase == NB_RACE || node[i].t.phase == NB_OVER) (*finished)++;
}

int main(void) {
  char s[160];
  /* The luck of the rats, and that nobody can win by one habit alone. */
  int won[6] = {0};
  room(1, 0);
  for (int k = 0; k < 100000; k++) { draw(); won[T.order[0]]++; }
  for (int r = 1; r <= 5; r++) ok(abs(won[r] - LUCK[r] * 1000) < 700, "a rat wins as often as it should");

  /* Nothing lost: every phone ends with the points of the host. */
  for (int k = 0; k < 20; k++) for (int n = 2; n <= 10; n++) {
    int b = 0, c = 0, f = 0;
    game(n, 0, &b, &c, &f);
    ok(b == c && b >= (n - 1) * 6, "with nothing lost every bet counts");
    for (int i = 1; i < n; i++)
      for (int j = 0; j < node[0].t.n; j++) {
        nb_player *h = &node[0].t.p[j], *g = who(i, h->call);
        ok(g && g->points == h->points, "all phones show the same points");
      }
  }

  /* Packets are lost. */
  for (int l = 10; l <= 30; l += 10) {
    int b = 0, c = 0, f = 0, g = 0, wrong = 0, seen = 0;
    for (int n = 2; n <= 10; n++) for (int k = 0; k < 20; k++) {
      game(n, l, &b, &c, &f);
      g += n - 1;
      for (int i = 1; i < n; i++) for (int j = 0; j < node[i].t.n; j++) {
        nb_player *q = &node[i].t.p[j], *h = who(0, q->call);
        seen++;
        if (h ? q->points > h->points : q->points > 0) wrong++;
      }
    }
    sprintf(s, "%d percent lost: %d of %d bets counted, %d of %d phones saw the last race", l, c, b, f, g);
    puts(s);
    ok(c * 100 >= b * (100 - l - 4), "no more bets are lost than packets");
    ok(!wrong && seen, "a phone never shows more points than the host gave");
  }

  /* Somebody comes in at the third race, another goes away and returns. */
  room(4, 10);
  node[3].away = 1;
  start(0);
  for (int k = 0; k < 4 * 80; k++) step(1);
  node[3].away = 0; node[2].away = 1;
  for (int k = 0; k < 4 * 90; k++) step(1);
  ok(node[3].t.phase != NB_NONE && !strcmp(node[3].t.at, node[0].me), "who comes late is in the next race");
  node[2].away = 0;
  for (int k = 0; k < 4 * 90; k++) step(1);
  ok(!strcmp(node[2].t.at, node[0].me), "who went away is back at the table");

  /* A station hands old races on while a newer one is open. */
  room(2, 0);
  start(0);
  for (int k = 0; k < 4 * 100; k++) step(1);
  int race = node[1].t.race;
  in(1);
  nb_heard("poll", node[0].me, "0000aa", "", "", "Race 1 of 8. Pick your rat", "00000000000001", now);
  nb_heard("message", node[0].me, "0000ab", "0000aa", "", "Race 1 of 8: bolt, biscuit, duchess, pickle, old-tom.", "00000000000002", now);
  done();
  ok(race > 1 && node[1].t.race == race, "an old race changes nothing");

  /* The host walks out of reach. */
  room(3, 0);
  start(0);
  for (int k = 0; k < 4 * 50; k++) step(1);
  node[0].away = 1;
  for (int k = 0; k < 4 * 110; k++) step(1);
  ok(node[1].t.phase == NB_NONE && node[2].t.phase == NB_NONE, "a table without a host closes");
  start(1);
  for (int k = 0; k < 4 * 5; k++) step(1);
  ok(!strcmp(node[2].t.at, node[1].me), "somebody else can start the next one");

  /* Two press Start in the same moment, and a third listens. */
  int one = 0;
  for (int k = 0; k < 300; k++) {
    room(3, 10);
    start(1); start(0);
    for (int j = 0; j < 4 * 45; j++) step(1);
    if (!node[1].t.host && !strcmp(node[2].t.at, node[0].me)) one++;
  }
  sprintf(s, "two hosts at once: %d of 300 rooms became one table within 45 s", one);
  puts(s);
  ok(one >= 230, "two tables become one");

  /* Noise: packets that are nothing of ours, or broken. */
  room(2, 0);
  static const char *const K[] = {"poll", "reaction", "message", "observation", ""};
  static const char *const W[] = {"", "Race", "Race 3", "Race 3 of 8: bolt", "Race 99 of 8: x", "Race 2 of 8: bolt, bolt, bolt, bolt, bolt. X 1",
    "Race 2 of 8: bolt, biscuit, duchess, pickle, old-tom. X1AAAA 99999999999, , ,, 4 4", "bolt", "old-tom", "\xff\xfe", "Race -1", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"};
  for (int k = 0; k < 200000; k++) {
    char id[8], r[8];
    sprintf(id, "%06x", rnd(40)); sprintf(r, "%06x", rnd(40));
    in(0);
    now += rnd(3000);
    nb_heard(K[rnd(5)], rnd(9) ? "X1ZZZZ" : W[rnd(12)], id, rnd(3) ? T.poll : r, W[rnd(12)], W[rnd(12)], "x", now);
    if (!rnd(30)) nb_start(now);
    if (!rnd(9)) nb_bet((int)rnd(9) - 1, now);
    nb_tick(now);
    done();
    if (T.phase < 0 || T.phase > NB_OVER || T.n > NB_PLAYERS || T.race > NB_RACES) { ok(0, "noise breaks nothing"); break; }
  }
  checks++;

  sprintf(s, "longest result %d letters", longest);
  puts(s);
  printf("nearby: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
