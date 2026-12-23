/*
 * wapp_cli_said.h -- things people said, named in a terminal by when they said
 * them: Tab offers them, and `like 13:23:59` finds the one meant. The same in
 * every wapp where people say things (Chat, Status).
 *
 * The wapp includes this once, after wapp_i18n.h and wapp_cli.h, and gives the
 * one thing only it can know:
 *
 *   static int cli_said_on(const char *room, const char *day);
 *       what was said in [room] on [day] ("" for any day), newest first, into
 *       cli__said (at most CLI_SAID_MAX); how many
 *
 * It uses the words cli.when, cli.none, cli.none_mine and cli.several of the
 * wapp's lang files.
 */
#ifndef WAPP_CLI_SAID_H
#define WAPP_CLI_SAID_H

typedef struct {
  char mid[20], who[24], body[80];
  int mine;
  cli_moment at;
} cli_said;
#define CLI_SAID_MAX 200
static cli_said cli__said[CLI_SAID_MAX];
static int cli_said_on(const char *room, const char *day);

static inline void cli__cpy(char *d, const char *s, unsigned m) { d[0] = 0; cli__cat(d, m, s); }

static inline const char *cli_today(void) {
  static cli_moment m;
  m = cli_moment_of(hal_time_epoch());
  return m.day;
}

/* Two were said in the same second: then who said it is part of the name. */
static inline int cli__doubled(int n, int i) {
  for (int k = 0; k < n; k++)
    if (k != i && cli__eq(cli__said[k].at.time, cli__said[i].at.time) && cli__eq(cli__said[k].at.day, cli__said[i].at.day)) return 1;
  return 0;
}

static inline void cli__name_of(int n, int i, int dated, char *out, unsigned m) {
  out[0] = 0;
  if (dated) { cli__cpy(out, cli__said[i].at.day, m); cli__cat(out, m, " "); }
  cli__cat(out, m, cli__said[i].at.time);
  if (cli__doubled(n, i)) { cli__cat(out, m, " "); cli__cat(out, m, cli__said[i].who); }
}

/* Tab: the messages whose name begins with what is typed. A clock is today's
 * and a date any day's; with nothing typed today's, or the last ones when
 * nobody said anything today. */
#define CLI_SHOWN 30
static inline void cli_offer_said(const char *room, const char *typed, int mine_only) {
  char day[11] = "";
  int by_date = 0;
  for (const char *p = typed; *p && *p != ' '; p++) if (*p == '-') by_date = 1;
  if (by_date && cli__len(typed) >= 10) { for (int i = 0; i < 10; i++) day[i] = typed[i]; day[10] = 0; }
  int n = cli_said_on(room, by_date ? day : cli_today());
  if (!n && !by_date) { n = cli_said_on(room, ""); by_date = 1; }
  static int at[CLI_SHOWN]; int k = 0;
  char v[48];
  for (int i = 0; i < n && k < CLI_SHOWN; i++) {
    if (mine_only && !cli__said[i].mine) continue;
    cli__name_of(n, i, by_date, v, sizeof(v));
    if (cli__pre(v, typed)) at[k++] = i;
  }
  /* A date of another day as well, while what is typed could be either. */
  if (!k && !by_date && typed[0]) {
    n = cli_said_on(room, "");
    for (int i = 0; i < n && k < CLI_SHOWN; i++) {
      if (mine_only && !cli__said[i].mine) continue;
      cli__name_of(n, i, 1, v, sizeof(v));
      if (cli__pre(v, typed)) at[k++] = i;
    }
    by_date = 1;
  }
  while (k-- > 0) {   /* the newest last, next to the line being typed */
    cli__name_of(n, at[k], by_date, v, sizeof(v));
    cli_tab_add(v, cli__said[at[k]].who, cli__said[at[k]].body);
  }
}

/* The message [args] names, into [mid]; what follows it in [rest]. Says why
 * when there is none. */
static inline int cli_find_said(const cli_t *c, int mine_only, char *mid, unsigned m, const char **rest) {
  char day[11], time[9];
  if (!cli_when(c->args, day, time, rest)) {
    cli_print(wtr("cli.when", "Which message? Type its time like 13:23:59 or add the date like 2026-12-21 13:23:59. Tab shows the messages."));
    return 0;
  }
  /* A clock alone is today's; when nothing was said then today, the day it was
   * said, if that is one. */
  int n = cli_said_on(c->room, day[0] ? day : cli_today()), dated = day[0] != 0;
  if (!dated) {
    int here = 0;
    for (int i = 0; i < n; i++) here |= cli__pre(cli__said[i].at.time, time) && (!mine_only || cli__said[i].mine);
    if (!here) { n = cli_said_on(c->room, ""); dated = 1; }
  }
  int hits = 0, hit = -1, named = -1;
  for (int i = 0; i < n; i++) {
    if (!cli__pre(cli__said[i].at.time, time) || (mine_only && !cli__said[i].mine)) continue;
    hits++; hit = i;
    unsigned l = cli__len(cli__said[i].who);
    if (named < 0 && cli__pre(*rest, cli__said[i].who) && ((*rest)[l] == 0 || (*rest)[l] == ' ')) named = i;
  }
  if (hits > 1 && named >= 0) {
    *rest += cli__len(cli__said[named].who);
    while (**rest == ' ') (*rest)++;
    hit = named; hits = 1;
  }
  if (hits == 1) { cli__cpy(mid, cli__said[hit].mid, m); return 1; }
  if (!hits) {
    cli_print(mine_only ? wtr("cli.none_mine", "You wrote nothing here at that time.")
                        : wtr("cli.none", "Nobody wrote anything here at that time."));
    return 0;
  }
  cli_print(wtr("cli.several", "More than one message matches:"));
  for (int i = n - 1; i >= 0; i--) {
    if (!cli__pre(cli__said[i].at.time, time) || (mine_only && !cli__said[i].mine)) continue;
    char l[160] = "  ", v[48];
    cli__name_of(n, i, dated, v, sizeof(v));
    cli__cat(l, sizeof(l), v); cli__cat(l, sizeof(l), "  "); cli__cat(l, sizeof(l), cli__said[i].body);
    cli_print(l);
  }
  return 0;
}

/* `@` and a few letters: who was heard in this room. */
static inline void cli_offer_people(const char *room, const char *typed) {
  const char *w = typed;
  for (const char *p = typed; *p; p++) if (*p == ' ') w = p + 1;
  if (*w != '@') return;
  int n = cli_said_on(room, "");
  static char v[CLI_ARGS_MAX];
  for (int i = 0, k = 0; i < n && k < CLI_SHOWN; i++) {
    int seen = cli__said[i].mine || !cli__pre(cli__said[i].who, w + 1);
    for (int j = 0; j < i && !seen; j++) seen = cli__eq(cli__said[j].who, cli__said[i].who);
    if (seen) continue;
    unsigned lead = (unsigned)(w - typed);
    cli__cpy(v, typed, lead + 1 < sizeof(v) ? lead + 1 : sizeof(v));
    cli__cat(v, sizeof(v), "@"); cli__cat(v, sizeof(v), cli__said[i].who);
    cli_tab_add(v, cli__said[i].who, ""); k++;
  }
}

#endif /* WAPP_CLI_SAID_H */
