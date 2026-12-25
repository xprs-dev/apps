/*
 * nearby.h -- a rat race with the people in the room (docs/plan-nearby.md).
 *
 * The rules alone: no radio, no screen and no clock in here. What was heard
 * goes in, what is to be said comes out through a function, and the time is
 * handed over. So the same code plays on a phone and in a simulated room.
 *
 * One phone is the host. A race is a poll (XPRS.md 17), a bet is a vote for
 * it (17.3) and the result is the signed reply of the host (17.4). A packet
 * may be missed by anybody at any time: a lost bet costs one race, a lost
 * result is made good by the next one, and nothing waits for a phone that
 * has gone.
 */
#ifndef GAMES_NEARBY_H
#define GAMES_NEARBY_H

#define NB_GROUP   "RATRACE"  /* the open group the table speaks in */
#define NB_RATS    5
#define NB_RACES   8          /* races in one game */
#define NB_PLAYERS 24
#define NB_BET_MS   20000     /* how long the host takes bets */
#define NB_LATE_MS   5000     /* bets still on their way after that */
#define NB_GUEST_MS 15000     /* how long the others can bet, from hearing of
                               * the race: hearing late and being heard late
                               * may take ten seconds together */
#define NB_SHOW_MS  14000     /* the race itself, and reading who won */
#define NB_QUIET_MS 60000     /* a host not heard for so long has gone */

enum {
  NB_NONE,      /* no table: nobody nearby races, or not heard yet */
  NB_BETS,      /* bets are taken */
  NB_CLOSED,    /* the time is over, the result is not here yet */
  NB_RACE,      /* the rats run, then the points stand */
  NB_OVER       /* the last race of the game is run */
};

typedef struct {
  char call[12];
  int points;
  int rat;       /* the bet of this race, 1..5; 0 none */
  int counted;   /* 1 when the result named this player */
} nb_player;

typedef struct {
  int phase;
  int host;                    /* 1 when this phone runs the table */
  char at[12];                 /* the callsign of the host */
  char poll[8];                /* the identifier of this race */
  char said[24];               /* when the host said it, as written in ts: */
  int race;                    /* 1..NB_RACES */
  int mine;                    /* my bet, 1..5; 0 none */
  int order[NB_RATS];          /* how they came in: order[0] won */
  long long since;             /* when this phase began */
  long long heard;             /* the last word of the host */
  int n;
  nb_player p[NB_PLAYERS];
} nb_table;

/* What the table says. [kind] is the packet's type: "poll" (m: the words,
 * [until] in seconds from now), "reaction" ([rat] is the vote, [r] the poll),
 * "message" ([m] the result, [r] the poll). Returns the packet's identifier
 * in [id] (a poll's is its race). 0 when it could not be sent. */
typedef int (*nb_say)(const char *kind, const char *r, const char *vote,
                      const char *m, int until, char id[8]);

void nb_begin(const char *me, nb_say say, unsigned (*rnd)(unsigned n));
const nb_table *nb_now(void);
const char *nb_rat(int rat);        /* "bolt" .. "old-tom", as on the wire */
int nb_pays(int rat);

/* The person. */
void nb_start(long long now);       /* run a table here, or the next game */
int  nb_bet(int rat, long long now);/* 0 when no bet can be placed now */
void nb_leave(void);

/* The air: one packet of the group, by its fields. Stations hand old packets
 * on (a history answer), so a race the host said before the one we know is
 * nothing new: [ts] is compared as text, which sorts by time. */
void nb_heard(const char *kind, const char *from, const char *id, const char *r,
              const char *vote, const char *m, const char *ts, long long now);

/* Time went by. 1 when something changed that a screen shows. */
int  nb_tick(long long now);
int  nb_left(long long now);        /* seconds until the bets close */
#endif
