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
static int g_term;          /* 1 in a terminal, 0 on a screen */

const char *story_tr(const char *key, const char *en) { return wtr(key, en); }

/* ---- out ---- */

static void out(const char *line) {
  if (g_term) cli_print(line);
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

/* ---- keeping ---- */

static char g_save[6000];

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
    static char now[6000];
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
  story_namer(known);
  story_shared_place(g_term);
  story_art(g_stories[i].art);
  g_cur = i;
  was_called(i);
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
  out(story_title());
  out("");
  story_day(today());
  story_look();
  keep();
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
static void next(void) {
  char keys[16], label[120];
  if (g_cur < 0 || story_over()) return;
  const char *bye = goodbye();
  if (story_asking()) { cli_next_line(wtr("cli.number", "Number: "), "choose", bye); return; }
  if (!story_keys(keys, sizeof keys)) return;
  cli__cat(keys, sizeof keys, story_talks() ? "slt" : "sl");
  label[0] = 0;
  cli__cat(label, sizeof label, story_talks() ? wtr("cli.keys_talk", "s stats, l look, t talk, 0 leave") : wtr("cli.keys", "s stats, l look, 0 leave"));
  cli__cat(label, sizeof label, " > ");
  out("");
  cli_next_key(keys, "choose", label, bye);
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
  if (*args == 's') { out(""); story_stats(); return; }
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
  story_clock((long long)hal_time_epoch());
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
    if (!args[0]) { out(wtr("cli.say_what", "Add your words. Example: say good evening to all")); next(); return; }
    else if (!story_write(args)) out(wtr("cli.say_where", "Nobody would hear you here. Find a place where people talk, like the long table in the tavern."));
    keep();
  }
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
  uint32_t n = hal_msg_recv(buf, sizeof buf - 1);
  if (n == 0) return 0;
  buf[n < sizeof buf ? n : sizeof buf - 1] = 0;
  if (cli_read(buf, &c)) {
    if (c.ls) list(c.args);
    else if (c.tab) tab(&c);
    else {
      story_size(c.cols, c.rows);
      story_painter(c.colors ? out_ink : 0);
      story_pauser(cli_pause);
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
