/*
 * Games -- text games played by choosing numbered lines, written in Storycraft
 * (story.h, docs/storycraft.md). One program for the terminal and the phone:
 * a line comes in (`play dragon`, `2`, `look`), lines of text go out.
 *
 * The wapp keeps one character per game in its own storage, and says nothing
 * of it to anybody. The one thing that goes on the air is the race with the
 * people nearby, on a phone and only when a person starts or joins one
 * (nearby_ui.c, docs/plan-nearby.md).
 */
#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_i18n.h"
#include "../sdk/wapp_cli.h"
#include "story.h"
#include "stories.h"
#include "game_ui.h"

static int g_cur = -1;      /* the story that is loaded, or none */
static void letters_with(const char *who);
static long long letter_last(const char *who, char *o, unsigned cap);
static void letters_ask(void);
static int letter_auto(const char *to, const char *text);
static int g_nlet;                 /* letters of players kept in memory */
static int g_reading;              /* the station is telling them */
static int g_post;                 /* the scene shows letters */
static void page_more(void);
static int g_known;                /* what the station had is here */
static char g_seen[60];            /* who wrote last, when they were asked for */
static int g_sure, g_left;  /* 0 was pressed once where it leaves; the game was left */
static int g_term;          /* 1 in a terminal, 0 on a screen */
static int g_scenes;        /* 1: whoever is at the station has a screen with buttons (game_ui.c) */
static int g_page;          /* what its page is for (PAGE_...) */

const char *story_tr(const char *key, const char *en) { return wtr(key, en); }

static void num(char *d, unsigned cap, long long v) {
  char t[24];
  int i = 23;
  t[i] = 0;
  if (v < 0) v = 0;
  do { t[--i] = (char)('0' + v % 10); v /= 10; } while (v && i);
  cli__cat(d, cap, t + i);
}

/* ---- out ---- */

static void out(const char *line) {
  if (g_scenes) gui_part("line", line);
  else if (g_term) cli_print(line);
}
static void out_ink(const char *line, const char *ink) { if (g_term) cli_print_ink(line, ink); }
static unsigned rnd(unsigned n) {
  unsigned char b[4] = {0, 0, 0, 0};
  hal_crypto_random((char *)b, 4);
  unsigned v = (unsigned)b[0] | ((unsigned)b[1] << 8) | ((unsigned)b[2] << 16) | ((unsigned)b[3] << 24);
  return n ? v % n : 0;
}

/* The day as the person's clock has it: a new one begins at their midnight. */
static long long today(void) {
  long long s = (long long)hal_time_epoch() + (long long)hal_time_utc_offset() * 60;
  return s / 86400;
}

/* ---- what all players of a game on this station share ----
 * Keys that begin with `all/` are kept by the station for everybody who uses
 * the wapp there (wapps.md); on a phone they are the owner's alone. */
static void all_key(char *k, unsigned cap, const char *key) {
  k[0] = 0;
  cli__cat(k, cap, "all/");
  cli__cat(k, cap, g_cur >= 0 ? g_stories[g_cur].id : "");
  cli__cat(k, cap, "/");
  cli__cat(k, cap, key);
}
static int all_get(const char *key, char *o, unsigned cap) {
  char k[96];
  all_key(k, sizeof k, key);
  uint32_t n = hal_kv_get(k, cli__len(k), o, cap);
  if (n >= cap) n = 0;
  o[n] = 0;
  return (int)n;
}
static void all_put(const char *key, const char *value) {
  char k[96];
  all_key(k, sizeof k, key);
  hal_kv_set(k, cli__len(k), value, cli__len(value));
}

/* A player as people know them: the nickname of their profile with the
 * callsign, which is what two people never share. Asked once for each. */
static const char *known(const char *call) {
  static struct { char call[24], name[64]; } seen[48];
  static int next;
  static char rows[1200];
  char q[64] = "{\"q\":\"", key[48] = "\"call\":\"", nick[28];
  for (int i = 0; i < 48; i++) if (cli__eq(seen[i].call, call)) return seen[i].name;
  int at = next++ % 48;
  seen[at].call[0] = seen[at].name[0] = 0;
  cli__cat(seen[at].call, sizeof seen[at].call, call);
  cli__cat(seen[at].name, sizeof seen[at].name, call);
  cli__cat(q, sizeof q, call); cli__cat(q, sizeof q, "\",\"limit\":6}");
  int n = hal_xprs_names(q, cli__len(q), rows, sizeof rows - 1);
  if (n <= 0 || n >= (int)sizeof rows) return seen[at].name;
  rows[n] = 0;
  cli__cat(key, sizeof key, call); cli__cat(key, sizeof key, "\"");
  for (const char *p = rows; *p; p++) {
    unsigned k = 0;
    while (key[k] && p[k] == key[k]) k++;
    if (key[k]) continue;
    /* The row it stands in ends with the next brace. */
    char row[200];
    unsigned l = 0;
    for (const char *r = p; *r && *r != '}' && l + 1 < sizeof row; r++) row[l++] = *r;
    row[l] = 0;
    cli__str(row, "nick", nick, sizeof nick);
    if (nick[0] && !cli__eq(nick, call)) {
      seen[at].name[0] = 0;
      cli__cat(seen[at].name, sizeof seen[at].name, nick);
      cli__cat(seen[at].name, sizeof seen[at].name, " (");
      cli__cat(seen[at].name, sizeof seen[at].name, call);
      cli__cat(seen[at].name, sizeof seen[at].name, ")");
    }
    break;
  }
  return seen[at].name;
}

/* ---- the points of everybody, for the billboard of the station ----
 * `all/board/GAME` (wapps.md 6.1): a title, then a line for each person with
 * callsign, points, points of that day and the day. */
static long long g_before = -1;   /* the points when the game was opened or at the last turn */
static void board(void) {
  static char was[7000], now[7000];
  char k[64] = "all/board/", mine[24] = "board.", me[24] = "", line[80], v[64];
  long long score = story_score(), day = (long long)hal_time_epoch() / 86400, from = 0, on = 0;
  if (!g_term || g_cur < 0 || score < 0) return;
  uint32_t n = hal_identity(me, sizeof me - 1);
  me[n < sizeof me ? n : 0] = 0;
  if (!me[0]) return;
  /* What today began with: kept for the person. */
  cli__cat(mine, sizeof mine, g_stories[g_cur].id);
  n = hal_kv_get(mine, cli__len(mine), v, sizeof v - 1);
  v[n < sizeof v ? n : 0] = 0;
  const char *p = v;
  while (*p >= '0' && *p <= '9') on = on * 10 + (*p++ - '0');
  if (*p == ' ') p++;
  while (*p >= '0' && *p <= '9') from = from * 10 + (*p++ - '0');
  if (on != day || from > score) {
    from = g_before >= 0 && g_before < score ? g_before : score;
    v[0] = 0;
    num(v, sizeof v, day); cli__cat(v, sizeof v, " "); num(v, sizeof v, from);
    hal_kv_set(mine, cli__len(mine), v, cli__len(v));
  }
  line[0] = 0;
  cli__cat(line, sizeof line, me); cli__cat(line, sizeof line, " ");
  num(line, sizeof line, score); cli__cat(line, sizeof line, " ");
  num(line, sizeof line, score - from); cli__cat(line, sizeof line, " ");
  num(line, sizeof line, day);
  cli__cat(k, sizeof k, g_stories[g_cur].id);
  n = hal_kv_get(k, cli__len(k), was, sizeof was - 1);
  was[n < sizeof was ? n : 0] = 0;
  now[0] = 0;
  cli__cat(now, sizeof now, story_title());
  cli__cat(now, sizeof now, "\n");
  cli__cat(now, sizeof now, line);
  /* The others behind, who played last first: the oldest fall off the end. */
  int rows = 1;
  const char *r = was;
  while (*r && *r != '\n') r++;
  while (*r == '\n' && rows < 150) {
    r++;
    char one[80];
    unsigned l = 0;
    while (*r && *r != '\n') { if (l + 1 < sizeof one) one[l++] = *r; r++; }
    one[l] = 0;
    if (!l || (cli__pre(one, me) && one[cli__len(me)] == ' ')) continue;
    cli__cat(now, sizeof now, "\n");
    cli__cat(now, sizeof now, one);
    rows++;
  }
  if (!cli__eq(now, was)) hal_kv_set(k, cli__len(k), now, cli__len(now));
  g_before = score;
}

static int all_drop(const char *key) {
  char k[96];
  all_key(k, sizeof k, key);
  return hal_kv_delete(k, cli__len(k)) == 0;
}

/* ---- keeping ---- */

/* A character with all its values. A station keeps 24 KB for one person and
 * wapp, written as base64: 16,000 characters fit. */
static char g_save[16000];

static void key_of(char *k, unsigned cap, int i) {
  k[0] = 0;
  cli__cat(k, cap, "save.");
  cli__cat(k, cap, g_stories[i].id);
}
static int saved(int i) {
  char k[64];
  key_of(k, sizeof k, i);
  char first[8];
  return hal_kv_get(k, cli__len(k), first, sizeof first) > 0;
}
static void keep(void) {
  char k[64];
  if (g_cur < 0) return;
  key_of(k, sizeof k, g_cur);
  if (story_over()) { hal_kv_delete(k, cli__len(k)); return; }
  int n = story_save(g_save, sizeof g_save);
  if (n > 0) hal_kv_set(k, cli__len(k), g_save, (uint32_t)n);
  board();
}

/* A game that got another name keeps its players: `# Was: cinder` in its
 * script. What was kept under the old name moves to the new one, once. */
static void was_called(int i) {
  static const char tag[] = "\n# Was: ";
  static char v[4200];
  char old[24], k[64], to[96], title[80];
  const char *p = g_stories[i].text;
  unsigned n = 0, j;
  for (int lines = 0; *p && lines < 12; p++) {
    for (j = 0; tag[j] && p[j] == tag[j]; j++) {}
    if (!tag[j]) break;
    if (*p == '\n') lines++;
  }
  for (j = 0; tag[j] && p[j] == tag[j]; j++) {}
  if (tag[j]) return;
  for (p += j; *p && *p != '\n' && n + 1 < sizeof old; p++) old[n++] = *p;
  old[n] = 0;
  /* The character: its first line names the game. */
  k[0] = 0; cli__cat(k, sizeof k, "save."); cli__cat(k, sizeof k, old);
  n = hal_kv_get(k, cli__len(k), g_save, sizeof g_save - 1);
  if (n > 0 && n < sizeof g_save && !saved(i)) {
    static char now[sizeof g_save];
    g_save[n] = 0;
    title[0] = 0;
    cli__cat(title, sizeof title, "story=");
    p = g_stories[i].text + 9;                 /* behind "# Title: " */
    for (j = cli__len(title); *p && *p != '\n' && j + 2 < sizeof title; p++) title[j++] = *p;
    title[j++] = '\n'; title[j] = 0;
    now[0] = 0;
    cli__cat(now, sizeof now, title);
    p = g_save;
    while (*p && *p != '\n') p++;
    cli__cat(now, sizeof now, *p ? p + 1 : p);
    key_of(to, sizeof to, i);
    hal_kv_set(to, cli__len(to), now, cli__len(now));
    hal_kv_delete(k, cli__len(k));
  }
  /* The list of players, the card and the letters of each of them. */
  static char list[2400];
  if (all_get("players", v, sizeof v) > 0) return;
  k[0] = 0; cli__cat(k, sizeof k, "all/"); cli__cat(k, sizeof k, old); cli__cat(k, sizeof k, "/players");
  n = hal_kv_get(k, cli__len(k), list, sizeof list - 1);
  if (n == 0 || n >= sizeof list) return;
  list[n] = 0;
  all_put("players", list);
  for (p = list; *p;) {
    char name[24];
    for (n = 0; *p && *p != ','; p++) if (n + 1 < sizeof name) name[n++] = *p;
    name[n] = 0;
    if (*p) p++;
    for (int kind = 0; kind < 2; kind++) {
      k[0] = 0; cli__cat(k, sizeof k, "all/"); cli__cat(k, sizeof k, old); cli__cat(k, sizeof k, kind ? "/m." : "/p."); cli__cat(k, sizeof k, name);
      n = hal_kv_get(k, cli__len(k), v, sizeof v - 1);
      if (n == 0 || n >= sizeof v) continue;
      v[n] = 0;
      to[0] = 0; cli__cat(to, sizeof to, kind ? "m." : "p."); cli__cat(to, sizeof to, name);
      all_put(to, v);
    }
  }
}

/* ---- the commands ---- */

/* The game [name] names: its whole name, or the only one that begins so. */
static int which(const char *name) {
  int found = -1, n = 0;
  for (int i = 0; i < STORIES; i++) {
    if (cli__eq(g_stories[i].id, name)) return i;
    if (name[0] && cli__pre(g_stories[i].id, name)) { found = i; n++; }
  }
  if (!name[0] && STORIES == 1) return 0;
  return n == 1 ? found : -1;
}

static int load(int i) {
  if (g_cur == i) return 1;
  g_cur = -1;
  int bad = story_load(g_stories[i].text);
  if (bad) {
    char t[240] = "";
    cli__cat(t, sizeof t, wtr("cli.broken", "This game cannot be read"));
    cli__cat(t, sizeof t, ": ");
    cli__cat(t, sizeof t, story_error());
    out(t);
    return 0;
  }
  char me[40] = "";
  uint32_t n = hal_identity(me, sizeof me - 1);
  me[n < sizeof me ? n : sizeof me - 1] = 0;
  story_io(out, rnd, me);
  story_shared(all_get, all_put);
  story_dropper(all_drop);
  story_namer(known);
  story_letters(g_term ? letters_with : 0, g_term ? letter_last : 0);
  story_poster(g_term ? letter_auto : 0);
  story_shared_place(g_term);
  story_art(g_stories[i].art);
  g_cur = i;
  g_nlet = g_known = 0;
  g_seen[0] = 0;
  was_called(i);
  letters_ask();
  return 1;
}

static void play(const char *name, int anew) {
  char last[40] = "";
  if (!name[0] && g_cur < 0) {
    /* No name: the game this person played last. */
    uint32_t l = hal_kv_get("last", 4, last, sizeof last - 1);
    last[l < sizeof last ? l : 0] = 0;
    if (last[0] && which(last) >= 0) name = last;
  }
  if (!name[0] && STORIES != 1 && g_cur < 0) { out(wtr("cli.which", "Please add the name of a game. Example: play dragon")); return; }
  int i = name[0] || g_cur < 0 ? which(name) : g_cur;
  if (i < 0) { out(wtr("cli.unknown", "There is no game with this name. Type ls to see the games.")); return; }
  if (!load(i)) return;
  if (anew && !story_restarts()) { out(wtr("cli.no_restart", "This game has no character to begin again. Type play to go on.")); return; }
  hal_kv_set("last", 4, g_stories[i].id, cli__len(g_stories[i].id));
  char k[64];
  key_of(k, sizeof k, i);
  uint32_t n = anew ? 0 : hal_kv_get(k, cli__len(k), g_save, sizeof g_save - 1);
  g_save[n < sizeof g_save ? n : 0] = 0;
  if (!n || !story_restore(g_save)) story_begin();
  g_before = story_score();
  if (!g_scenes) { out(story_title()); out(""); }
  story_day(today());
  story_look();
  keep();
}

/* ---- letters between players: private XPRS messages ----
 * Each is a sealed message between two people, which Chat shows too. A letter of
 * the game has the labels `game` and the name of the game (`tag:`, XPRS.md 4.5),
 * and only those and the answers to them are shown here: the rest of the person's
 * mail is theirs to read in Chat. They are kept in memory while the game is open, never written.
 * The station is asked for them when a game is opened, when somebody wrote and in
 * the post office; `core.mail` says that all it has were told. */
typedef struct { char who[24], id[12], text[400]; unsigned long long ts; int mine; } letter;
enum { LETTERS = 100, SHOWN = 10 };
static letter g_let[LETTERS];      /* the oldest first */

/* Something more stands on the page that is shown. */
static void page_more(void) {
  if (g_scenes && g_cur >= 0) gui_page(g_page, g_cur, 0);
}

static void letters_ask(void) {
  if (!g_term || g_reading) return;
  g_reading = 1;
  hal_event_subscribe("xprs.message", 12);
}
/* Told: from here on the station announces a message again as everywhere else. */
static void letters_told(void) {
  if (!g_reading) return;
  int first = !g_known;
  g_reading = 0;
  g_known = 1;
  hal_event_unsubscribe("xprs.message", 12);
  /* A page that said they are being fetched is drawn again with them. */
  if (g_scenes && first && g_post && g_cur >= 0 && (g_page == PAGE_GAME || g_page == PAGE_LETTER)) {
    gui_gather();
    story_look();
    gui_page(g_page, g_cur, 0);
  }
}
/* Has somebody written since? The story keeps who did under `a.` and the name. */
static void letters_check(void) {
  char k[40] = "a.", v[60];
  if (!g_term || g_cur < 0) return;
  uint32_t n = hal_identity(k + 2, sizeof k - 3);
  k[2 + (n < sizeof k - 2 ? n : 0)] = 0;
  int l = all_get(k, v, sizeof v - 1);
  v[l > 0 && l < (int)sizeof v ? l : 0] = 0;
  g_post = story_mailroom();
  if (g_post) {
    if (!g_known) out(wtr("cli.letters_wait", "Your letters are still being fetched. Please look here again in a moment."));
    letters_ask();
  }
  if (!v[0] || cli__eq(v, g_seen)) return;
  g_seen[0] = 0;
  cli__cat(g_seen, sizeof g_seen, v);
  letters_ask();
}
static const char *after(const char *s, const char *what) {
  for (; *s; s++) {
    unsigned k = 0;
    while (what[k] && s[k] == what[k]) k++;
    if (!what[k]) return s + k;
  }
  return 0;
}
static int find_in(const char *s, const char *what) { return after(s, what) != 0; }
/* The labels of the letters of this game: `game,dragon`. */
static const char *game_tag(void) {
  static char t[40];
  t[0] = 0;
  cli__cat(t, sizeof t, "game,");
  cli__cat(t, sizeof t, g_cur >= 0 ? g_stories[g_cur].id : "");
  return t;
}
/* Is the name of this game among the labels [tag]? */
static int of_game(const char *tag) {
  const char *id = g_stories[g_cur].id;
  unsigned n = cli__len(id);
  for (const char *p = tag; *p;) {
    if (cli__pre(p, id) && (!p[n] || p[n] == ',')) return 1;
    while (*p && *p != ',') p++;
    if (*p) p++;
  }
  return 0;
}
/* What the game writes in somebody's name begins with "Dragon: " for who reads it
 * in Chat. Here everything is of the game, so it is not said again. */
static const char *words_of(const char *text) {
  const char *t = story_title();
  if (!t[0] || !cli__pre(text, t) || text[cli__len(t)] != ':') return text;
  text += cli__len(t) + 1;
  while (*text == ' ') text++;
  return text;
}
static int letter_at(const char *id) {
  for (int i = 0; id[0] && i < g_nlet; i++) if (cli__eq(g_let[i].id, id)) return i;
  return -1;
}
/* Into its place by time: 0 when it is there already. */
static int letter_keep(const letter *l) {
  if (letter_at(l->id) >= 0) return 0;
  /* One said here from a visitor's own device has no id yet when it is kept. */
  for (int i = 0; i < g_nlet; i++) {
    letter *o = &g_let[i];
    unsigned long long d = o->ts > l->ts ? o->ts - l->ts : l->ts - o->ts;
    if (!o->id[0] && l->mine && o->mine && d < 300 && cli__eq(o->who, l->who) && cli__eq(o->text, l->text)) {
      cli__cat(o->id, sizeof o->id, l->id);
      return 0;
    }
  }
  if (g_nlet == LETTERS) {
    if (l->ts <= g_let[0].ts) return 0;
    for (int i = 1; i < g_nlet; i++) g_let[i - 1] = g_let[i];
    g_nlet--;
  }
  int at = g_nlet++;
  for (; at > 0 && g_let[at - 1].ts > l->ts; at--) g_let[at] = g_let[at - 1];
  g_let[at] = *l;
  return 1;
}
/* 14:05 Benny: Shall we rob the camp tonight? */
static void letter_line(const letter *l) {
  static char t[620];
  cli_moment m = cli_moment_of(l->ts);
  t[0] = 0;
  cli__cat(t, sizeof t, m.time);
  t[5] = 0;                                    /* no seconds */
  cli__cat(t, sizeof t, " ");
  unsigned at = cli__len(t);
  cli__cat(t, sizeof t, l->mine ? wtr("story.you", "You") : story_named(l->who));
  /* The callsign stands in the list: here the name is enough. */
  for (unsigned i = at; t[i]; i++) if (t[i] == ' ' && t[i + 1] == '(') { t[i] = 0; break; }
  cli__cat(t, sizeof t, ": ");
  cli__cat(t, sizeof t, l->text);
  if (g_scenes) gui_part(l->mine ? "myrow" : "row", t); else out(t);
}
static void letter_came(const char *row) {
  static letter l;
  static char text[440], tag[120];
  char re[12];
  if (g_cur < 0 || !find_in(row, "\"sealed\":true")) return;
  cli__str(row, "remove", re, sizeof re);
  int old = letter_at(re);
  if (re[0]) {
    if (old < 0) return;
    for (int i = old + 1; i < g_nlet; i++) g_let[i - 1] = g_let[i];
    g_nlet--;
    return;
  }
  cli__str(row, "content", text, sizeof text);
  const char *words = words_of(text);
  cli__str(row, "edit", re, sizeof re);
  if (re[0]) {
    old = letter_at(re);
    if (old >= 0) { g_let[old].text[0] = 0; cli__cat(g_let[old].text, sizeof g_let[old].text, words); }
    return;
  }
  cli__str(row, "r", re, sizeof re);
  cli__str(row, "tag", tag, sizeof tag);
  if (!words[0] || (!of_game(tag) && letter_at(re) < 0)) return;   /* or an answer from Chat */
  l.text[0] = 0;
  cli__cat(l.text, sizeof l.text, words);
  cli__str(row, "from", l.who, sizeof l.who);
  cli__str(row, "id", l.id, sizeof l.id);
  l.mine = find_in(row, "\"own\":true");
  l.ts = 0;
  const char *p = after(row, "\"ts\":");
  while (p && *p >= '0' && *p <= '9') l.ts = l.ts * 10 + (unsigned long long)(*p++ - '0');
  if (l.ts > 100000000000ull) l.ts /= 1000;
  if (!l.who[0] || !letter_keep(&l) || !g_known || !g_post || l.mine) return;
  /* It came while they stand in the post office: one line, or, where they are in
   * the conversation with that player, what it says. */
  if (cli__eq(story_writing(), l.who)) { letter_line(&l); page_more(); return; }
  char t[120] = "";
  cli__cat(t, sizeof t, wtr("cli.letter_new", "A new letter came from")); cli__cat(t, sizeof t, " ");
  cli__cat(t, sizeof t, story_named(l.who)); cli__cat(t, sizeof t, ".");
  out(t);
  page_more();
}
/* What was said last with [who]: when, and the words in [o]. */
static long long letter_last(const char *who, char *o, unsigned cap) {
  for (int i = g_nlet - 1; i >= 0; i--) {
    if (!cli__eq(g_let[i].who, who)) continue;
    o[0] = 0;
    if (g_let[i].mine) { cli__cat(o, cap, wtr("story.you", "You")); cli__cat(o, cap, ": "); }
    cli__cat(o, cap, g_let[i].text);
    return (long long)g_let[i].ts;
  }
  return 0;
}
/* The conversation with [who]: its newest letters. */
static void letters_with(const char *who) {
  char day[11] = "";
  int from = g_nlet, n = 0;
  while (from > 0 && n < SHOWN) if (cli__eq(g_let[--from].who, who)) n++;
  if (!n) { out(wtr("cli.letters_none", "There are no letters between you yet.")); return; }
  for (int i = from; i < g_nlet; i++) {
    const letter *l = &g_let[i];
    if (!cli__eq(l->who, who)) continue;
    cli_moment m = cli_moment_of(l->ts);
    if (!cli__eq(day, m.day)) { day[0] = 0; cli__cat(day, sizeof day, m.day); out(day); if (g_scenes) out(""); }
    letter_line(l);
  }
}
static int letter_post(const char *to, const char *text) {
  static char j[2600];
  static letter l;
  char id[16] = "";
  j[0] = 0;
  cli__cat(j, sizeof j, "{\"to\":\""); cli__cat(j, sizeof j, to);
  cli__cat(j, sizeof j, "\",\"want\":3,\"tag\":\""); cli__cat(j, sizeof j, game_tag());
  cli__cat(j, sizeof j, "\",\"text\":\""); cli__esc(j, sizeof j, text);
  cli__cat(j, sizeof j, "\"}");
  int r = hal_xprs_post(j, cli__len(j), id, sizeof id);
  if (r != 1 && r != 4) return 0;
  const char *words = words_of(text);
  l.who[0] = l.id[0] = l.text[0] = 0;
  cli__cat(l.who, sizeof l.who, to); cli__cat(l.id, sizeof l.id, id);
  cli__cat(l.text, sizeof l.text, words);
  l.ts = hal_time_epoch();
  l.mine = 1;
  letter_keep(&l);
  return 1;
}
static int letter_send(const char *words) {
  const char *to = story_writing();
  int ok = letter_post(to, words);
  if (ok) {
    char t[160] = "";
    cli__cat(t, sizeof t, wtr("cli.letter_sent", "Your letter is on its way to")); cli__cat(t, sizeof t, " ");
    cli__cat(t, sizeof t, story_named(to)); cli__cat(t, sizeof t, ".");
    out(t);
  } else out(wtr("cli.letter_not", "Your letter was not sent."));
  if (!g_scenes) cli_pause(1500, 0);
  return ok;
}
/* A letter the game writes for the player, who is told of it. In one day three
 * to the same player and twenty in all: `sent` keeps the day and to whom. */
static int letter_auto(const char *to, const char *text) {
  static char v[600];
  char day[24] = "", t[200] = "";
  int same = 0, all = 0;
  num(day, sizeof day, (long long)hal_time_epoch() / 86400);
  uint32_t n = hal_kv_get("sent", 4, v, sizeof v - 1);
  v[n < sizeof v ? n : 0] = 0;
  if (!cli__pre(v, day)) { v[0] = 0; cli__cat(v, sizeof v, day); }
  for (const char *p = v; *p; p++) if (*p == ' ') { all++; if (cli__pre(p + 1, to) && (p[1 + cli__len(to)] == ' ' || !p[1 + cli__len(to)])) same++; }
  if (same >= 3 || all >= 20 || !letter_post(to, text)) return 0;
  cli__cat(v, sizeof v, " "); cli__cat(v, sizeof v, to);
  hal_kv_set("sent", 4, v, cli__len(v));
  cli__cat(t, sizeof t, story_named(to)); cli__cat(t, sizeof t, " ");
  cli__cat(t, sizeof t, wtr("cli.letter_auto", "gets a private letter from you about this."));
  out(t);
  return 1;
}

/* What the person can press now: a choice is one key, a number is a line. */
static const char *goodbye(void) {
  static char bye[200];
  bye[0] = 0;
  cli__cat(bye, sizeof bye, wtr("cli.left", "Your game is saved. To go on, type: play"));
  cli__cat(bye, sizeof bye, " ");
  cli__cat(bye, sizeof bye, g_stories[g_cur].id);
  return bye;
}
/* The page with everything that was said, and what its buttons are for. */
static void next_page(void) {
  if (g_left || g_cur < 0) { gui_games(); return; }
  const char *bye = goodbye();
  if (!story_over() && g_page == PAGE_GAME && story_writing()[0]) g_page = PAGE_LETTER;
  gui_page(g_page, g_cur, 1);
  cli_next_line("> ", g_page == PAGE_TALK || g_page == PAGE_LETTER ? "say" : "choose", bye);
}
static void next(void) {
  char keys[20], label[160];
  label[0] = 0;
  if (g_scenes) { next_page(); return; }
  if (g_left || g_cur < 0 || story_over()) return;
  const char *bye = goodbye();
  if (story_writing()[0]) {
    cli__cat(label, sizeof label, wtr("cli.letter", "Your private letter to")); cli__cat(label, sizeof label, " ");
    cli__cat(label, sizeof label, story_named(story_writing())); cli__cat(label, sizeof label, " (Enter alone: go back): ");
    cli_next_line(label, "say", bye);
    return;
  }
  if (story_asking()) { cli_next_line(wtr("cli.number", "Number: "), "choose", bye); return; }
  if (!story_keys(keys, sizeof keys)) return;
  /* What each key does stands in the menu, never here. */
  cli__cat(keys, sizeof keys, story_talks() ? "xlt0q" : "xl0q");
  out("");
  cli_next_key(keys, "choose", wtr("cli.pick", "Your choice: "), bye);
}

static int open_game(void) {
  if (g_cur >= 0) return 1;
  out(wtr("cli.first", "No game is open. Type play with the name of a game. Example: play dragon"));
  return 0;
}

static void choose(const char *args) {
  int n = 0;
  while (*args == ' ') args++;
  if (!open_game()) return;
  if (*args == '0' || *args == 'q') {
    story_day(today());
    if (story_back()) keep();
    else if (story_home() || g_sure || g_scenes) { out(goodbye()); g_left = 1; }
    else { out(wtr("cli.sure", "Press 0 again to leave the game. Any other key goes on.")); g_sure = 1; }
    return;
  }
  g_sure = 0;
  if (g_scenes) {
    if (*args == 'x') { g_page = PAGE_STATS; story_stats(); return; }
    if (*args == 'r' && story_restarts()) { g_page = PAGE_SURE; return; }
    if (cli__eq(args, "again")) { play(g_stories[g_cur].id, 1); return; }
    if (cli__eq(args, "zero")) { story_day(today()); story_choose(0); keep(); return; }
  }
  if (*args == 'x') { out(""); story_stats(); story_menu(); return; }
  if (*args == 'l') { story_day(today()); story_look(); keep(); return; }
  if (*args == 't' && story_talks()) return;   /* run() asks for the words */
  for (int k = 0; k < 9 && *args >= '0' && *args <= '9'; k++) n = n * 10 + (*args++ - '0');
  if (story_over()) { out(wtr("cli.again", "The story is over. Type play to begin again.")); return; }
  story_day(today());
  if (!story_choose(n)) out(wtr("cli.no_choice", "There is no choice with this number. Type look to see the choices."));
  keep();
}

static void run(const char *name, const char *args) {
  while (*args == ' ') args++;
  g_left = 0;
  g_page = PAGE_GAME;
  if (g_scenes) gui_gather();
  if (!cli__eq(name, "choose")) g_sure = 0;
  story_clock((long long)hal_time_epoch());
  if (g_scenes && cli__eq(name, "choose") && args[0] == 't' && g_cur >= 0 && story_talks()) {
    story_look();
    g_page = PAGE_TALK;
    next();
    return;
  }
  /* The back of a phone where words are written: "." alone. */
  if (g_scenes && cli__eq(name, "say") && args[0] == '.' && !args[1]) args++;
  if (cli__eq(name, "choose") && args[0] == 't' && g_cur >= 0 && story_talks()) {
    cli_next_line(wtr("cli.words", "Your words: "), "say", goodbye());
    return;
  }
  if (cli__eq(name, "play")) play(args, 0);
  else if (cli__eq(name, "restart")) {
    if (!args[0] && g_cur < 0 && STORIES != 1) out(wtr("cli.which", "Please add the name of a game. Example: play dragon"));
    else play(args, 1);
  }
  else if (cli__eq(name, "choose")) choose(args);
  else if (cli__eq(name, "look")) { if (open_game()) { story_day(today()); story_look(); keep(); } }
  else if (cli__eq(name, "stats")) { if (open_game()) story_stats(); }
  else if (cli__eq(name, "say")) {
    if (!open_game()) return;
    if (story_writing()[0]) {
      story_written(args[0] ? letter_send(args) : 0);
      if (!story_back()) story_look();
      keep();
      letters_check();
      next();
      return;
    }
    if (!args[0] && g_scenes) { story_look(); next(); return; }
    if (!args[0]) { out(wtr("cli.say_what", "Add your words. Example: say good evening to all")); next(); return; }
    else if (!story_write(args)) out(wtr("cli.say_where", "Nobody would hear you here. Find a place where people talk, like the long table in the tavern."));
    keep();
  }
  letters_check();
  next();
}

/* The games as files of the folder: `ls` shows each with what it is. */
static void list(const char *path) {
  if (path[0]) { cli_ls_none(); return; }
  static char info[400];
  cli_ls_begin();
  for (int i = 0; i < STORIES; i++) {
    int was = g_cur;
    info[0] = 0;
    /* Title and About are in the first lines of the script. */
    const char *t = g_stories[i].text;
    for (int k = 0; k < 2; k++) {
      const char *tag = k ? "# About: " : "# Title: ";
      const char *p = t;
      while (*p) {
        unsigned j = 0;
        while (tag[j] && p[j] == tag[j]) j++;
        if (!tag[j]) {
          p += j;
          unsigned l = cli__len(info);
          if (k && l) { cli__cat(info, sizeof info, ". "); l += 2; }
          while (*p && *p != '\n' && l + 1 < sizeof info) info[l++] = *p++;
          info[l] = 0;
          break;
        }
        while (*p && *p != '\n') p++;
        if (*p) p++;
      }
    }
    if (saved(i)) {
      cli__cat(info, sizeof info, " (");
      cli__cat(info, sizeof info, wtr("cli.going", "in progress"));
      cli__cat(info, sizeof info, ")");
    }
    (void)was;
    cli_ls_add(g_stories[i].id, 0, wtr("cli.kind", "game"), "", info);
  }
  cli_ls_end();
}

static void tab(const cli_t *c) {
  cli_tab_begin();
  if (cli__eq(c->name, "play") || cli__eq(c->name, "restart"))
    for (int i = 0; i < STORIES; i++)
      if (cli__pre(g_stories[i].id, c->args)) cli_tab_add(g_stories[i].id, "", "");
  cli_tab_end();
}

/* ---- for the page of a phone (game_ui.c) ---- */

int game_count(void) { return STORIES; }
const char *game_text(int i) { return g_stories[i].text; }
const char *game_id(int i) { return g_stories[i].id; }
int game_saved(int i) { return saved(i); }
int game_load(int i) { return load(i); }
/* Into the game that is loaded: where the person stopped, or from the start. */
void game_enter(int anew) {
  char k[64];
  key_of(k, sizeof k, g_cur);
  uint32_t n = anew ? 0 : hal_kv_get(k, cli__len(k), g_save, sizeof g_save - 1);
  g_save[n < sizeof g_save ? n : 0] = 0;
  if (!n || !story_restore(g_save)) story_begin();
  story_clock((long long)hal_time_epoch());
  story_day(today());
  story_look();
  keep();
}
void game_pick(int n) {
  story_clock((long long)hal_time_epoch());
  story_day(today());
  story_choose(n);
  keep();
}

/* ---- the wapp ---- */

int32_t module_init(void) {
  g_term = hal_ui_attached() == 2;
  return 0;
}

int32_t module_tick(void) { gui_tick(); return 0; }

int32_t module_handle_event(void) {
  static char buf[8192];
  static cli_t c;
  g_term = hal_ui_attached() == 2;
  if (hal_ui_attached() == 1) { gui_open(); gui_tick(); }
  char topic[40];
  for (int guard = 0; guard < 16 && hal_event_available(); guard++) {
    uint32_t e = hal_event_recv(topic, sizeof topic - 1, buf, sizeof buf - 1);
    if (!e || e >= sizeof buf) break;
    buf[e] = 0;
    if (cli__eq(topic, "xprs.message")) letter_came(buf);
    else if (cli__eq(topic, "core.mail")) letters_told();
  }
  uint32_t n = hal_msg_recv(buf, sizeof buf - 1);
  if (n == 0) return 0;
  buf[n < sizeof buf ? n : sizeof buf - 1] = 0;
  if (cli_read(buf, &c)) {
    g_scenes = c.scenes && g_term;
    if (c.open) { if (g_scenes) gui_games(); }
    else if (c.ls) list(c.args);
    else if (c.tab) tab(&c);
    else {
      story_size(c.cols, c.rows);
      story_painter(c.colors ? out_ink : 0);
      story_pauser(g_scenes ? 0 : cli_pause);
      run(c.name, c.args);
    }
    return 0;
  }
  if (g_term) return 0;
  char what[32], id[32] = "", n10[16] = "";
  cli__str(buf, "command", what, sizeof what);
  cli__str(buf, cli__pre(what, "home") ? "home_id" : "play_id", id, sizeof id);
  long long v = 0;
  cli__str(buf, "play_n", n10, sizeof n10);
  for (const char *p = n10; *p >= '0' && *p <= '9'; p++) v = v * 10 + (*p - '0');
  gui_command(what, id, v);
  return 0;
}

void module_destroy(void) {}

/* A game moves when the person does, and a terminal has no clock at all. The
 * race with the people nearby counts down and runs while its page is open. */
int32_t module_tick_interval_ms(void) { return hal_ui_attached() == 1 ? 1000 : 0; }
