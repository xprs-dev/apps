/*
 * wapp_cli.h -- a wapp's own commands in a terminal (apps/wapps.md 6.1).
 *
 * The host has a shell: folders, `ls`, `cd`, history, the line being typed.
 * What can be DONE in a wapp is the wapp's: it declares its commands in
 * screens/terminal.ui.json and runs them itself, so the phone and the terminal
 * are one program. Two messages come in and one or more go out:
 *
 *   {"command":"cli.run","cli":"like","args":"13:23:59","room":"#GLOBAL"}
 *       the person typed `like 13:23:59` and pressed Enter
 *   {"command":"cli.tab","cli":"like","args":"13:2","room":"#GLOBAL"}
 *       the person pressed Tab: answer at once, inside this call, with
 *       cli_tab_begin, cli_tab_add (one per way to go on), cli_tab_end
 *
 *   {"command":"cli.ls","cli":"nodes","args":"internet/X1ABCD"}
 *       the wapp gives folders of its own (`"folders": true`): say what is in
 *       this one, inside this call, with cli_ls_begin, cli_ls_add, cli_ls_end;
 *       cli_ls_none when there is no such folder. "" is the wapp's own folder.
 *       The same rows in answer to cli.run are shown as `ls` shows a folder.
 *
 *   cli_print("...")    a line of answer
 *   cli_next_key("123l", "choose", "Your choice: ", "")
 *                       one key goes on from here, without Enter: the key that
 *                       is pressed comes back as `cli.run` of that command.
 *                       0, q and Ctrl-C leave. Said again in each answer:
 *                       when it is not, the command line is back
 *   cli_next_line("Your bet: ", "choose", "")   the same with a whole line
 *                       What answers either has "next":"1", so a wapp in the
 *                       middle of something can tell it from a command typed
 *                       anew after the person left
 *   cli_wait("Looking for it")
 *                       the answer comes after this call, when an event brings
 *                       it: printed then, and cli_over() says that this was all.
 *                       The person waits that long, or gives up with Ctrl-C
 *                       ("command":"cli.stop": ask for nothing more)
 *   cli_bad("...")      a line that says it did not work: a script that ran the
 *                       command sees an error
 *   everything a screen is sent (ui.people.set, ui.prompt, ui.convo.*, notify)
 *   is drawn as text by the host
 *
 * A person may be there with a screen of pictures and buttons instead of a
 * terminal: the app shows such a page for a field `"$type": "terminal"` with
 * `"scenes": true`. A wapp that draws pages for one says `"scenes": true` beside
 * `"folders"`. Then `scenes` is set in each command, `{"command":"cli.open"}`
 * comes when they go in, and the wapp answers with
 *   {"type":"cli.scene","value":{...}}      the value of a `$type:"scene"` field
 *                       (app lib/wapp/geoui/widgets/scene_field.dart lists the
 *                       blocks). The `id` of what is tapped comes back as a
 *                       typed line, so cli_next_line stays as it is; `again` in
 *                       the value is the line that leads here when the session
 *                       was lost
 *
 * Things said or done at a moment (a message, a post, a check-in) are named by
 * that moment, never by a number that means something else tomorrow:
 *
 *   13:23:59                  today
 *   2026-12-21 13:23:59       that day
 *   13:23:59 X1ABCD           when two people did it in the same second
 *
 * cli_when_* read and write these the same way in every wapp.
 *
 * Header-only: every function is static inline. Needs hal_msg_send.
 */
#ifndef WAPP_CLI_H
#define WAPP_CLI_H

#include <stdint.h>
#include "xprs_wasm_hal.h"

#ifndef CLI_ARGS_MAX
#define CLI_ARGS_MAX 2100
#endif

typedef struct {
  int tab;                  /* 1: Tab was pressed, 0: run it */
  int ls;                   /* 1: what is in the folder [args] */
  char name[24];            /* the command */
  char room[48];            /* the conversation the person is in, or "" */
  char args[CLI_ARGS_MAX];  /* the rest of the line, exactly as typed */
  int cols, rows;           /* how large the terminal is, 0 when not said */
  int open;                 /* 1: they went in (`cli.open`) */
  int scenes;               /* 1: the person has a screen with pictures and buttons:
                             * answer with cli_scene instead of lines */
  int colors;               /* 256 when lines may be printed with cli_print_ink, else 0 */
} cli_t;

static inline unsigned cli__len(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static inline void cli__cat(char *d, unsigned m, const char *s) {
  unsigned l = cli__len(d);
  while (*s && l + 1 < m) d[l++] = *s++;
  d[l] = 0;
}
/* Appended with JSON escaping; what does not fit is left off whole. */
static inline void cli__esc(char *d, unsigned m, const char *s) {
  unsigned l = cli__len(d);
  for (; *s && l + 7 < m; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { d[l++] = '\\'; d[l++] = (char)c; }
    else if (c == '\n') { d[l++] = '\\'; d[l++] = 'n'; }
    else if (c >= 32) d[l++] = (char)c;
  }
  d[l] = 0;
}
static inline int cli__eq(const char *a, const char *b) {
  while (*a && *a == *b) { a++; b++; }
  return *a == *b;
}
/* [s] begins with [pre], letters in any case. */
static inline int cli__pre(const char *s, const char *pre) {
  for (; *pre; s++, pre++) {
    char a = *s, b = *pre;
    if (a >= 'a' && a <= 'z') a = (char)(a - 32);
    if (b >= 'a' && b <= 'z') b = (char)(b - 32);
    if (a != b) return 0;
  }
  return 1;
}
static inline int cli__str(const char *buf, const char *key, char *out, unsigned m) {
  out[0] = 0;
  unsigned kl = cli__len(key);
  for (const char *p = buf; *p; p++) {
    if (*p != '"') continue;
    unsigned i = 0;
    while (i < kl && p[1 + i] == key[i]) i++;
    if (i < kl || p[1 + kl] != '"' || p[2 + kl] != ':' || p[3 + kl] != '"') continue;
    p += 4 + kl;
    unsigned l = 0;
    while (*p && *p != '"' && l + 1 < m) {
      if (*p == '\\' && p[1]) { p++; out[l++] = *p == 'n' || *p == 't' ? ' ' : *p; p++; }
      else out[l++] = *p++;
    }
    out[l] = 0;
    return 1;
  }
  return 0;
}

static inline int cli__num(const char *msg, const char *key) {
  char w[8];
  int v = 0;
  cli__str(msg, key, w, sizeof w);
  for (const char *p = w; *p >= '0' && *p <= '9'; p++) v = v * 10 + (*p - '0');
  return v;
}

/* Is [msg] one of the two? Then it is in [c]. */
static inline int cli_read(const char *msg, cli_t *c) {
  char what[12];
  cli__str(msg, "command", what, sizeof what);
  c->tab = cli__eq(what, "cli.tab");
  c->ls = cli__eq(what, "cli.ls");
  c->open = cli__eq(what, "cli.open");
  if (!c->tab && !c->ls && !c->open && !cli__eq(what, "cli.run")) return 0;
  cli__str(msg, "cli", c->name, sizeof c->name);
  cli__str(msg, "room", c->room, sizeof c->room);
  cli__str(msg, "args", c->args, sizeof c->args);
  c->cols = cli__num(msg, "cols");
  c->rows = cli__num(msg, "rows");
  c->colors = cli__num(msg, "colors");
  c->scenes = cli__num(msg, "scenes");
  return 1;
}

/* A line in colours, where cli_t.colors says so: [ink] has two hex digits for
 * each character of [text], one of the 256 colours of a terminal (`00`: the
 * colour the line would have). */
static inline void cli_print_ink(const char *text, const char *ink) {
  static char m[7600];
  m[0] = 0;
  cli__cat(m, sizeof m, "{\"type\":\"cli.print\",\"text\":\"");
  cli__esc(m, sizeof m - 3700, text);
  cli__cat(m, sizeof m, "\",\"ink\":\"");
  cli__cat(m, sizeof m - 4, ink);
  cli__cat(m, sizeof m, "\"}");
  hal_msg_send(m, cli__len(m));
}
static inline void cli_print(const char *text) {
  static char m[2400];
  m[0] = 0;
  cli__cat(m, sizeof m, "{\"type\":\"cli.print\",\"text\":\"");
  cli__esc(m, sizeof m - 4, text);
  cli__cat(m, sizeof m, "\"}");
  hal_msg_send(m, cli__len(m));
}

/* {"type":[type],"text":[text]} */
static inline void cli__say(const char *type, const char *text) {
  static char m[2400];
  m[0] = 0;
  cli__cat(m, sizeof m, "{\"type\":\"");
  cli__cat(m, sizeof m, type);
  cli__cat(m, sizeof m, "\",\"text\":\"");
  cli__esc(m, sizeof m - 4, text);
  cli__cat(m, sizeof m, "\"}");
  hal_msg_send(m, cli__len(m));
}
/* It did not work, and why. */
static inline void cli_bad(const char *text) { cli__say("cli.bad", text); }
/* The answer comes later (top of this file); [text] may be "". */
static inline void cli_wait(const char *text) { cli__say("cli.wait", text); }
static inline void cli_over(void) { cli__say("cli.over", ""); }

/* ---- Tab ---- */
static char cli__opts[8192];
static int cli__optn;

static inline void cli_tab_begin(void) {
  cli__opts[0] = 0; cli__optn = 0;
  cli__cat(cli__opts, sizeof cli__opts, "{\"type\":\"cli.tab\",\"options\":[");
}
/* [value] is the whole of the arguments as they would read. [who] (a callsign,
 * the host writes the name) and [label] are shown beside it; both may be "". */
static inline void cli_tab_add(const char *value, const char *who, const char *label) {
  if (cli__len(cli__opts) + 2 * cli__len(value) + 2 * cli__len(label) + 80 > sizeof cli__opts) return;
  cli__cat(cli__opts, sizeof cli__opts, cli__optn++ ? ",{\"value\":\"" : "{\"value\":\"");
  cli__esc(cli__opts, sizeof cli__opts, value);
  cli__cat(cli__opts, sizeof cli__opts, "\",\"who\":\"");
  cli__esc(cli__opts, sizeof cli__opts, who);
  cli__cat(cli__opts, sizeof cli__opts, "\",\"label\":\"");
  cli__esc(cli__opts, sizeof cli__opts, label);
  cli__cat(cli__opts, sizeof cli__opts, "\"}");
}
static inline void cli_tab_end(void) {
  cli__cat(cli__opts, sizeof cli__opts, "]}");
  hal_msg_send(cli__opts, cli__len(cli__opts));
}

/* ---- folders of the wapp's own ---- */
static char cli__rows[16384];
static int cli__rown;

static inline void cli__ls_open(void) {
  cli__rows[0] = 0; cli__rown = 0;
  cli__cat(cli__rows, sizeof cli__rows, "{\"type\":\"cli.ls\",\"rows\":[");
}
static inline void cli_ls_end(void) {
  cli__cat(cli__rows, sizeof cli__rows, "]}");
  hal_msg_send(cli__rows, cli__len(cli__rows));
}
static inline void cli_ls_begin(void) { cli__ls_open(); }
/* [dir]: a folder, else a file whose words are [info]. [type]: what it is, in a
 * word. [who]: a callsign whose name the host writes before [info], or "". A
 * long folder goes in several messages. [news] (cli_ls_row): something new is
 * in it. */
static inline void cli_ls_row(const char *name, int dir, const char *type, const char *who, const char *info, int news) {
  if (cli__len(cli__rows) + 2 * (cli__len(name) + cli__len(type) + cli__len(who) + cli__len(info)) + 120 > sizeof cli__rows) {
    cli_ls_end();
    cli__ls_open();
  }
  cli__cat(cli__rows, sizeof cli__rows, cli__rown++ ? ",{\"name\":\"" : "{\"name\":\"");
  cli__esc(cli__rows, sizeof cli__rows, name);
  cli__cat(cli__rows, sizeof cli__rows, dir ? "\",\"dir\":true,\"type\":\"" : "\",\"type\":\"");
  cli__esc(cli__rows, sizeof cli__rows, type);
  cli__cat(cli__rows, sizeof cli__rows, "\",\"who\":\"");
  cli__esc(cli__rows, sizeof cli__rows, who);
  cli__cat(cli__rows, sizeof cli__rows, "\",\"info\":\"");
  cli__esc(cli__rows, sizeof cli__rows, info);
  cli__cat(cli__rows, sizeof cli__rows, news ? "\",\"news\":true}" : "\"}");
}
static inline void cli_ls_add(const char *name, int dir, const char *type, const char *who, const char *info) {
  cli_ls_row(name, dir, type, who, info, 0);
}
static inline void cli_ls_none(void) {
  static const char m[] = "{\"type\":\"cli.ls\",\"none\":true}";
  hal_msg_send(m, sizeof m - 1);
}

/* ---- what the person does next ---- */
static inline void cli__next(const char *keys, const char *cmd, const char *label, const char *bye) {
  static char m[900];
  m[0] = 0;
  cli__cat(m, sizeof m, "{\"type\":\"cli.next\",\"keys\":\"");
  cli__esc(m, sizeof m, keys);
  cli__cat(m, sizeof m, "\",\"cli\":\"");
  cli__esc(m, sizeof m, cmd);
  cli__cat(m, sizeof m, "\",\"label\":\"");
  cli__esc(m, sizeof m, label);
  cli__cat(m, sizeof m, "\",\"bye\":\"");
  cli__esc(m, sizeof m, bye);
  cli__cat(m, sizeof m, "\"}");
  hal_msg_send(m, cli__len(m));
}
/* One key of [keys] is the argument of the next [cmd]. [bye] is said to the
 * person who leaves instead ("": nothing). */
static inline void cli_next_key(const char *keys, const char *cmd, const char *label, const char *bye) { cli__next(keys, cmd, label, bye); }
/* A line, ended with Enter, is the argument of the next [cmd]. */
static inline void cli_next_line(const char *label, const char *cmd, const char *bye) { cli__next("", cmd, label, bye); }

/* ---- time ---- */
/* The lines printed after this wait [ms] (10 s at most; any key goes on at
 * once). The wapp itself does not wait: it says everything in one answer, and
 * the terminal takes its time. [again]: then what was printed since cli_frame()
 * (or since the last pause) is taken off the screen, so what follows stands in
 * its place: a picture that moves. A terminal that only takes text does not
 * wait. */
static inline void cli_pause(int ms, int again) {
  static char m[80];
  char n[12];
  int i = 11;
  n[i] = 0;
  if (ms < 0) ms = 0;
  do { n[--i] = (char)('0' + ms % 10); ms /= 10; } while (ms && i);
  m[0] = 0;
  cli__cat(m, sizeof m, "{\"type\":\"cli.pause\",\"ms\":\"");
  cli__cat(m, sizeof m, n + i);
  cli__cat(m, sizeof m, again ? "\",\"again\":true}" : "\"}");
  hal_msg_send(m, cli__len(m));
}
/* A picture begins here (cli_pause with [again]). */
static inline void cli_frame(void) { cli_pause(0, 0); }

/* ---- naming by the moment ---- */
typedef struct { char day[11], time[9]; } cli_moment;   /* 2026-12-21, 13:23:59 */

static inline void cli__two(char *b, int v) { b[0] = (char)('0' + v / 10 % 10); b[1] = (char)('0' + v % 10); }

/* [epoch] on the person's clock. */
static inline cli_moment cli_moment_of(unsigned long long epoch) {
  cli_moment o;
  long long s = (long long)epoch + (long long)hal_time_utc_offset() * 60;
  long long z = s / 86400, r = s % 86400;
  if (r < 0) { r += 86400; z--; }
  cli__two(o.time, (int)(r / 3600)); o.time[2] = ':';
  cli__two(o.time + 3, (int)(r / 60 % 60)); o.time[5] = ':';
  cli__two(o.time + 6, (int)(r % 60)); o.time[8] = 0;
  z += 719468;                            /* days to a date (H. Hinnant) */
  long long era = (z >= 0 ? z : z - 146096) / 146097;
  long long doe = z - era * 146097;
  long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  long long mp = (5 * doy + 2) / 153;
  int d = (int)(doy - (153 * mp + 2) / 5 + 1), mo = (int)(mp < 10 ? mp + 3 : mp - 9);
  int y = (int)(yoe + era * 400) + (mo <= 2);
  cli__two(o.day, y / 100); cli__two(o.day + 2, y % 100); o.day[4] = '-';
  cli__two(o.day + 5, mo); o.day[7] = '-'; cli__two(o.day + 8, d); o.day[10] = 0;
  return o;
}

/* The moment [args] begins with. 1 when there is one: [day] is "" for today,
 * [time] is as much of the clock as was typed (at least 13:23), [rest] what
 * follows it. */
static inline int cli_when(const char *args, char day[11], char time[9], const char **rest) {
  const char *p = args;
  unsigned n = 0;
  day[0] = time[0] = 0;
  while (p[n] && p[n] != ' ') n++;
  if (n == 10 && p[4] == '-' && p[7] == '-') {
    for (unsigned i = 0; i < 10; i++) day[i] = p[i];
    day[10] = 0;
    p += n;
    while (*p == ' ') p++;
    n = 0;
    while (p[n] && p[n] != ' ') n++;
  }
  if ((n != 5 && n != 8) || p[2] != ':' || (n == 8 && p[5] != ':')) return 0;
  for (unsigned i = 0; i < n; i++) {
    if (i != 2 && i != 5 && (p[i] < '0' || p[i] > '9')) return 0;
    time[i] = p[i];
  }
  time[n] = 0;
  p += n;
  while (*p == ' ') p++;
  *rest = p;
  return 1;
}

/* The day 2026-12-21 begins at (epoch) on the person's clock; 0: no date. */
static inline unsigned long long cli_day_start(const char *day) {
  for (int i = 0; i < 10; i++)
    if (i == 4 || i == 7 ? day[i] != '-' : day[i] < '0' || day[i] > '9') return 0;
  int y = (day[0]-'0')*1000 + (day[1]-'0')*100 + (day[2]-'0')*10 + day[3]-'0';
  int m = (day[5]-'0')*10 + day[6]-'0', d = (day[8]-'0')*10 + day[9]-'0';
  if (y < 1970 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
  y -= m <= 2;
  long long era = y / 400, yoe = y - era * 400;
  long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  long long days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
  long long at = days * 86400 - (long long)hal_time_utc_offset() * 60;
  return at > 0 ? (unsigned long long)at : 0;
}

#endif /* WAPP_CLI_H */
