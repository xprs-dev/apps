/*
 * game_ui.c -- the games as screens (game_ui.h): a page with a tile for each,
 * and one play screen that draws whatever the story shows.
 *
 * The engine hands over parts (story_viewer), this file lays them out: what
 * stands on every page on top, pictures and words in the middle, and what can
 * be done at the bottom, where the thumb is. It knows no game by name; what
 * is special about one (cards, a race) is a `## View:` line in its story.
 */
#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_i18n.h"
#include "../sdk/wapp_cli.h"
#include "story.h"
#include "game_ui.h"
#include "nearby.h"
#include "nearby_ui.h"
#include "scene.h"

enum { AT_HOME, AT_GAME, AT_NEAR };
static int g_opened, g_at, g_story = -1, g_turn;
static int g_far;                     /* 1: played through the station */
static char g_color[8];

/* ---- a story's own words about itself ---- */

/* `# Color: #9A3412` of a script: the text after [tag], "" when it has none. */
static void about(int i, const char *tag, char *o, unsigned cap) {
  const char *p = game_text(i);
  o[0] = 0;
  for (int lines = 0; *p && lines < 12; lines++) {
    unsigned k = 0, l = 0;
    while (tag[k] && p[k] == tag[k]) k++;
    if (!tag[k]) {
      for (p += k; *p && *p != '\n' && l + 1 < cap;) o[l++] = *p++;
      o[l] = 0;
      return;
    }
    while (*p && *p != '\n') p++;
    if (*p) p++;
  }
}

/* ---- what the engine showed, gathered ---- */

#define PARTS 160
typedef struct { char kind; const char *t; } part;    /* l good g bad b view v top t row r myrow R meter m draw d choice c ask a end e head h */
static part g_p[PARTS];
static int g_np;
static char g_pool[24000];
static unsigned g_pl;

static void gather(const char *kind, const char *text) {
  if (g_np >= PARTS) return;
  char k = cli__eq(kind, "line") ? 'l' : cli__eq(kind, "good") ? 'g' : cli__eq(kind, "bad") ? 'b' : cli__eq(kind, "view") ? 'v'
         : cli__eq(kind, "top") ? 't' : cli__eq(kind, "row") ? 'r' : cli__eq(kind, "myrow") ? 'R' : cli__eq(kind, "meter") ? 'm'
         : cli__eq(kind, "draw") ? 'd' : cli__eq(kind, "choice") ? 'c' : cli__eq(kind, "ask") ? 'a'
         : cli__eq(kind, "head") ? 'h' : 'e';
  unsigned n = cli__len(text);
  if (g_pl + n + 1 > sizeof g_pool) return;
  g_p[g_np].kind = k;
  g_p[g_np++].t = g_pool + g_pl;
  for (unsigned i = 0; i <= n; i++) g_pool[g_pl++] = text[i];
}

/* ---- small readers ---- */

static const char *sp(const char *s) { while (*s == ' ') s++; return s; }
static long long num_at(const char **s) {
  long long v = 0;
  int neg = 0;
  *s = sp(*s);
  if (**s == '-') { neg = 1; (*s)++; }
  while (**s >= '0' && **s <= '9') v = v * 10 + (*(*s)++ - '0');
  return neg ? -v : v;
}
/* The text up to [stop] (or the end), the spaces around it left off. */
static void upto(const char **s, char stop, char *o, unsigned cap) {
  unsigned l = 0;
  *s = sp(*s);
  while (**s && **s != stop) { if (l + 1 < cap) o[l++] = **s; (*s)++; }
  while (l && o[l - 1] == ' ') l--;
  o[l] = 0;
  if (**s) (*s)++;
}
/* The view line [word ...] of this page: what follows the word, or null. */
static const char *view(const char *w) {
  unsigned n = cli__len(w);
  for (int i = 0; i < g_np; i++)
    if (g_p[i].kind == 'v' && cli__pre(g_p[i].t, w) && (g_p[i].t[n] == ' ' || !g_p[i].t[n])) return sp(g_p[i].t + n);
  return 0;
}

/* ---- the blocks a View line can ask for ---- */

static int count(char kind);

static void chips(const char *s) {
  char v[40];
  sc_block("chips");
  sc_items();
  while (*s) {
    upto(&s, ',', v, sizeof v);
    const char *p = v;
    char val[24];
    upto(&p, ' ', val, sizeof val);
    sc_item(); sc_str("value", val); sc_str("label", p);
  }
  sc_end();
}
static void meters_one(const char *s, const char *color) {
  char n[48];
  upto(&s, '|', n, sizeof n);
  long long v = num_at(&s);
  if (*s == '|') s++;
  long long full = num_at(&s);
  sc_item(); sc_str("label", n); sc_num("value", v); sc_num("max", full); sc_str("color", color);
}
static void cards(const char *s) {
  char c[40];
  sc_block("cards");
  sc_items();
  while (*s) {
    upto(&s, ',', c, sizeof c);
    sc_item();
    if (cli__eq(c, "back")) { sc_yes("back"); continue; }
    const char *p = c;
    char rank[8];
    upto(&p, ' ', rank, sizeof rank);
    sc_str("rank", rank); sc_str("suit", p);
  }
  sc_end();
}
/* `race 6000 WON MINE #color Name, ...`: the winner first, the others in an
 * order of their own. Everything after it waits for the finish. */
static void race(const char *s) {
  long long ms = num_at(&s), won = num_at(&s), mine = num_at(&s);
  char name[8][24], col[8][8];
  int n = 0, place[8];
  while (*s && n < 8) {
    char one[48];
    upto(&s, ',', one, sizeof one);
    const char *p = one;
    upto(&p, ' ', col[n], sizeof col[n]);
    name[n][0] = 0;
    cli__cat(name[n], sizeof name[n], p);
    n++;
  }
  for (int i = 0; i < n; i++) place[i] = i + 1 == won ? 1 : 0;
  for (int k = 2; k <= n; k++) {
    unsigned char b = 0;
    hal_crypto_random((char *)&b, 1);
    int skip = b % (n - k + 1);
    for (int i = 0; i < n; i++) if (!place[i] && skip-- == 0) { place[i] = k; break; }
  }
  sc_block("race");
  sc_num("ms", ms);
  sc_str("pic", "media/rat.svg");
  sc_items();
  for (int i = 0; i < n; i++) {
    char pl[8] = "";
    pl[0] = (char)('0' + place[i]); pl[1] = '.'; pl[2] = 0;
    sc_item(); sc_str("title", name[i]); sc_str("color", col[i]);
    sc_num("end", 74 + 6 * (place[i] - 1));
    sc_str("place", pl);
    if (i + 1 == mine) sc_yes("me");
  }
  sc_end();
  sc_after = (int)ms + 150;
}
static void view_block(const char *l) {
  if (cli__pre(l, "chips ")) chips(sp(l + 6));
  else if (cli__pre(l, "meter ")) { sc_block("meters"); sc_items(); meters_one(sp(l + 6), "#DC2626"); sc_end(); }
  else if (cli__pre(l, "cards ")) cards(sp(l + 6));
  else if (cli__pre(l, "race ")) race(sp(l + 5));
  else if (cli__pre(l, "title ")) sc_text(sp(l + 6), "big");
  else if (cli__pre(l, "pic ")) {
    const char *s = l + 4;
    char file[60];
    upto(&s, ' ', file, sizeof file);
    sc_block("pic"); sc_str("pic", file); sc_num("height", 120);
    if (*s) sc_str("color", s);
    sc_end();
  }
  else if (cli__pre(l, "photo ")) { sc_block("pic"); sc_str("pic", sp(l + 6)); if (count('m')) sc_num("height", 170); else sc_yes("wide"); sc_end(); }
  else if (cli__pre(l, "year ")) {
    const char *s = l + 5;
    sc_block("year");
    sc_num("day", num_at(&s)); sc_str("marks", sp(s));
    sc_str("months", wtr("story.mon", "Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec"));
    sc_str("days", wtr("story.week", "Mon|Tue|Wed|Thu|Fri|Sat|Sun"));
    sc_str("less", wtr("ui.less", "Less")); sc_str("more", wtr("ui.more", "More"));
    sc_end();
  }
  else if (cli__pre(l, "range ")) {
    const char *s = l + 6;
    sc_block("range");
    sc_num("min", num_at(&s)); sc_num("max", num_at(&s)); sc_num("lo", num_at(&s)); sc_num("hi", num_at(&s));
    sc_end();
  } else if (cli__pre(l, "dots ")) {
    const char *s = l + 5;
    sc_block("dots");
    sc_num("n", num_at(&s)); sc_num("of", num_at(&s)); sc_str("label", sp(s));
    sc_end();
  }
}

/* ---- what can be done ---- */

static void choice_id(int n) {
  char id[8] = "c";
  int l = 1;
  if (n > 9) id[l++] = (char)('0' + n / 10);
  id[l++] = (char)('0' + n % 10);
  id[l] = 0;
  sc_str("id", g_far ? id + 1 : id);
  sc_str("key", id + 1);
}

/* "Biscuit. Pays 4 times" and "Guard (a blow hurts less)" are a label with a
 * line under it. */
static void choice_words(const char *t) {
  char a[200];
  int split = t[0] != '"';      /* what is said stays in one piece */
  unsigned n = cli__len(t);
  /* "The bank. Keep your gold safe (77 gold there now)": the sentence comes first. */
  for (unsigned i = 1; t[i] && n < sizeof a; i++) {
    if (split && (t[i] == '.' || t[i] == ':') && t[i + 1] == ' ') break;
    if (t[i] != '(' || t[i - 1] != ' ' || t[n - 1] != ')') continue;
    for (unsigned k = 0; k < i - 1; k++) a[k] = t[k];
    a[i - 1] = 0;
    sc_str("label", a);
    unsigned l = 0;
    for (unsigned k = i + 1; k + 1 < n; k++) a[l++] = t[k];
    a[l] = 0;
    if (a[0] >= 'a' && a[0] <= 'z') a[0] = (char)(a[0] - 32);
    sc_str("sub", a);
    return;
  }
  unsigned i = 0;
  while (split && t[i] && !((t[i] == '.' || t[i] == ':') && t[i + 1] == ' ') && i + 1 < sizeof a) { a[i] = t[i]; i++; }
  if (split && t[i] && i > 1) {
    a[i] = 0;
    sc_str("label", a);
    const char *s = sp(t + i + 1);
    char sub[200];
    unsigned l = 0;
    while (*s && l + 1 < sizeof sub) { sub[l] = *s++; l++; }
    if (l && sub[l - 1] == '.') l--;
    sub[l] = 0;
    if (sub[0] >= 'a' && sub[0] <= 'z') sub[0] = (char)(sub[0] - 32);
    sc_str("sub", sub);
  } else sc_str("label", t);
}

static int count(char kind) { int n = 0; for (int i = 0; i < g_np; i++) n += g_p[i].kind == kind; return n; }

static void choices(int fight) {
  int n = count('c'), k = 0, cols = 1, longest = 0;
  const char *btn = view("buttons"), *col = view("colors");
  for (int i = 0; i < g_np; i++) if (g_p[i].kind == 'c' && (int)cli__len(g_p[i].t) > longest) longest = (int)cli__len(g_p[i].t);
  if (btn) cols = (int)num_at(&btn);
  else if ((fight && (g_far || longest <= 26)) || (g_far && n > 6)) cols = 2;
  sc_block("choices");
  sc_num("cols", cols < 1 ? 1 : cols);
  sc_items();
  for (int i = 0; i < g_np; i++) {
    if (g_p[i].kind != 'c') continue;
    k++;
    sc_item();
    choice_id(k);
    choice_words(g_p[i].t);
    if (btn) { char ic[32]; upto(&btn, ' ', ic, sizeof ic); if (ic[0]) sc_str("icon", ic); }
    else if (k > 1 || n > 4) sc_yes("plain");
    if (col && *col) { char c[8]; upto(&col, ' ', c, sizeof c); sc_str("color", c); }
  }
  sc_end();
}

static void number(const char *ask) {
  long long lo = num_at(&ask);
  if (*ask == '|') ask++;
  long long hi = num_at(&ask), at = lo;
  if (*ask == '|') ask++;
  const char *v = view("number"), *q = view("quick"), *z = view("zero");
  if (v) at = num_at(&v);
  if (z && lo == 0) lo = 1;
  sc_block("number");
  sc_str("id", "n"); sc_num("min", lo); sc_num("max", hi); sc_num("value", at);
  sc_str("button", v && *sp(v) ? sp(v) : wtr("ui.ok", "OK"));
  if (q) {
    long long was = -1;
    int any = 0;
    sc_raw(",\"quick\":[");
    while (*q) {
      long long x = num_at(&q);
      q = sp(q);
      if (*q == ',') q++;
      if (x <= was) continue;
      sc_raw(any++ ? ",{\"label\":\"" : "{\"label\":\"");
      if (x == hi) sc_esc(wtr("ui.all", "All")); else sc_int(x);
      sc_raw("\",\"n\":"); sc_int(x); sc_raw("}");
      was = x;
    }
    sc_raw("]");
  }
  sc_end();
  if (z) {
    sc_block("choices"); sc_items();
    sc_item(); sc_str("id", "zero"); sc_str("label", z); sc_yes("plain");
    sc_end();
  }
}

/* ---- the play screen ---- */

static char g_para[3000];
static void para_flush(void) { sc_text(g_para, ""); g_para[0] = 0; }

/* What stands on every page (`# Screen`). */
static void top_draw(int fight) {
  for (int i = 0; i < g_np; i++) if (g_p[i].kind == 't' && !(fight && cli__pre(g_p[i].t, "meter "))) view_block(g_p[i].t);
}

/* `1|500|How much gold? Type 0 to go back.`: what is asked, where the page
 * does not say it in another way. There is a button to go back. */
static void asked(const char *t) {
  char w[300];
  if (view("title") || view("range")) return;
  for (int bars = 0; *t && bars < 2; t++) bars += *t == '|';
  unsigned l = 0;
  for (; t[l] && l + 1 < sizeof w && !cli__pre(t + l, " Type 0"); l++) w[l] = t[l];
  w[l] = 0;
  sc_text(w, "");
}

/* What is always within reach: the keys a terminal has beside the numbers. */
static void button(const char *id, const char *key, const char *icon, const char *label) {
  sc_item(); sc_str("id", id); sc_str("key", key); sc_str("icon", icon); sc_str("label", label);
}
static void bar(int what) {
  sc_bar();
  sc_block("choices"); sc_items();
  if (what == PAGE_GAME) {
    if (story_shows() && (story_has_back() || story_home())) button("x", "x", "person", wtr("ui.me", "Character"));
    if (story_talks()) button("t", "t", "chat", wtr("ui.talk", "Say something"));
    if (count('a') && view("zero")) button("zero", "0", "arrow_back", wtr("ui.back", "Back"));
    else if (story_has_back()) button("0", "0", "arrow_back", wtr("ui.back", "Back"));
    else button("0", "0", "logout", wtr("ui.leave", "Leave"));
  }
  sc_end();
}

/* A line of the character (`  Attack: 12`): the name and what it is worth. */
static int pair(const char *t, int open) {
  char a[80];
  unsigned l = 0;
  t = sp(t);
  while (t[l] && !(t[l] == ':' && t[l + 1] == ' ') && l + 1 < sizeof a) { a[l] = t[l]; l++; }
  a[l] = 0;
  if (a[0] >= 'a' && a[0] <= 'z') a[0] = (char)(a[0] - 32);      /* `weapon: Old sword` */
  if (!open) { sc_block("rows"); sc_yes("close"); sc_items(); }
  sc_item();
  if (t[l] == ':') { sc_str("title", a); sc_str("trail", sp(t + l + 1)); } else sc_str("title", t);
  return 1;
}

static void draw_page(int what, int anew) {
  char key[24] = "p";
  int fight = count('m') > 0, n = count('c'), ask = -1;
  unsigned l = 1;
  if (anew) g_turn++;
  for (int t = g_turn; t && l < 12; t /= 10) key[l++] = (char)('0' + t % 10);
  key[l] = 0;
  sc_begin(key, g_color);
  /* Before a race is run nobody reads in the numbers how it ends. */
  int raced = view("race") != 0, pairs = 0;
  for (int i = 0; i < g_np; i++) if (g_p[i].kind == 'h') { sc_text(g_p[i].t, "title"); break; }
  if (!raced) top_draw(fight);
  if (fight) {
    int k = 0;
    sc_block("meters"); sc_items();
    for (int i = 0; i < g_np; i++) if (g_p[i].kind == 'm') meters_one(g_p[i].t, k++ ? "#7C3AED" : "#DC2626");
    sc_end();
  }
  g_para[0] = 0;
  for (int i = 0; i < g_np; i++) {
    const char *t = g_p[i].t;
    if (what == PAGE_STATS && g_p[i].kind == 'l' && t[0]) { pairs = pair(t, pairs); continue; }
    if (pairs) { sc_end(); pairs = 0; }
    if (g_p[i].kind == 'l') {
      if (!t[0]) { para_flush(); continue; }
      /* A sentence of its own stands alone; lines of prose run together. */
      if (g_para[0]) cli__cat(g_para, sizeof g_para, " ");
      cli__cat(g_para, sizeof g_para, sp(t));
      if (i + 1 >= g_np || g_p[i + 1].kind != 'l') para_flush();
      continue;
    }
    switch (g_p[i].kind) {
      case 'g': sc_text(t, "good"); break;
      case 'b': sc_text(t, "bad"); break;
      case 'e': sc_text(t, "big"); break;
      case 'd': sc_block("draw"); sc_str("text", t); sc_end(); break;
      case 'v': view_block(t); break;
      case 'r': case 'R':
        sc_block("rows"); sc_items(); sc_item(); sc_str("title", t);
        if (g_p[i].kind == 'R') sc_yes("me");
        sc_end();
        break;
      case 'a': ask = i; break;
      default: break;
    }
  }
  if (pairs) sc_end();
  if (raced) top_draw(0);
  if (ask >= 0) asked(g_p[ask].t);
  /* A few choices stay under the thumb; a long list belongs to the page. */
  int below = what == PAGE_GAME && (n > 5 || (n == 5 && !fight && view("photo")));
  if (below) choices(fight);
  int held = sc_after;
  sc_dock();
  sc_after = held;
  if (what == PAGE_TALK || what == PAGE_LETTER) {
    sc_block("input"); sc_str("id", "words"); sc_num("max", what == PAGE_TALK ? 140 : 500);
    sc_str("hint", what == PAGE_TALK ? wtr("ui.words", "Your words") : wtr("ui.letter", "Your letter"));
    sc_str("button", wtr("ui.send", "Send"));
    sc_end();
    sc_block("choices"); sc_items();
    sc_item(); sc_str("id", ""); sc_str("key", "0"); sc_str("label", wtr("ui.back", "Back")); sc_yes("plain");
    sc_end();
  } else if (what == PAGE_STATS) {
    sc_block("choices"); sc_items();
    sc_item(); sc_str("id", "l"); sc_str("key", "0"); sc_str("label", wtr("ui.on", "Back to the game"));
    if (story_restarts()) { sc_item(); sc_str("id", "r"); sc_str("label", wtr("ui.anew", "Begin again")); sc_yes("plain"); }
    sc_end();
  } else if (what == PAGE_SURE) {
    sc_block("choices"); sc_items();
    sc_item(); sc_str("id", "l"); sc_str("key", "0"); sc_str("label", wtr("ui.stay", "Go on playing"));
    sc_item(); sc_str("id", "again"); sc_str("label", wtr("ui.anew", "Begin again")); sc_yes("plain");
    sc_end();
  }
  else if (ask >= 0) number(g_p[ask].t);
  else if (n && !below) choices(fight);
  else if (!n) {
    sc_block("choices"); sc_items();
    sc_item(); sc_str("id", "again"); sc_str("label", wtr("ui.again", "Play again"));
    sc_end();
  }
  if (!g_far) { sc_show("play"); return; }
  bar(what);
  char again[40] = "play ";
  cli__cat(again, sizeof again, game_id(g_story));
  sc_send(what == PAGE_GAME ? (count('a') && view("zero") ? "zero" : "0") : what == PAGE_TALK || what == PAGE_LETTER ? "." : "l", again);
}
static void play_draw(void) { draw_page(PAGE_GAME, 1); }

/* ---- through the station ---- */

void gui_gather(void) {
  g_far = 1;
  g_np = 0;
  g_pl = 0;
  story_viewer(gather);
}
void gui_part(const char *kind, const char *text) { gather(kind, text); }
void gui_page(int what, int story, int anew) {
  story_viewer(0);
  g_story = story;
  about(story, "# Color: ", g_color, sizeof g_color);
  if (what == PAGE_SURE) {
    gather("end", wtr("ui.sure", "Begin again?"));
    gather("line", wtr("ui.lost", "Your character will be lost."));
  }
  draw_page(what, anew);
}

static void look_at(void (*step)(int), int arg) {
  g_np = 0;
  g_pl = 0;
  story_viewer(gather);
  step(arg);
  story_viewer(0);
  play_draw();
}

/* ---- the page of games ---- */

static void send(const char *json) { hal_msg_send(json, cli__len(json)); }

static void home_draw(void) {
  char t[200], id[4] = "g0";
  sc_begin("home", "#B45309");
  sc_block("tiles"); sc_items();
  for (int i = 0; i < game_count() && i < 10; i++) {
    sc_item();
    id[1] = (char)('0' + i);
    if (g_far) {
      t[0] = 0;
      cli__cat(t, sizeof t, "play "); cli__cat(t, sizeof t, game_id(i));
      sc_str("id", t);
      if (!i) sc_yes("big");
    } else sc_str("id", id);
    about(i, "# Title: ", t, sizeof t); sc_str("title", t);
    about(i, "# Short: ", t, sizeof t); sc_str("sub", t);
    about(i, "# Picture: ", t, sizeof t); sc_str("pic", t);
    about(i, "# Color: ", t, sizeof t); sc_str("color", t);
    /* Only where there is something to go back to: a character. */
    about(i, "# Restart: ", t, sizeof t);
    if (game_saved(i) && !cli__eq(t, "no")) sc_str("note", wtr("ui.goon", "Go on where you stopped"));
  }
  sc_end();
  if (g_far) { sc_dock(); sc_bar(); sc_send("", ""); return; }
  sc_block("head"); sc_str("title", wtr("nb.head", "With people nearby")); sc_end();
  sc_block("tiles"); sc_items();
  sc_item(); sc_str("id", "near"); sc_str("title", wtr("nb.title", "Rat Race with people nearby"));
  sc_str("sub", wtr("nb.sub", "Everybody bets on the same race, over Bluetooth and without internet."));
  sc_str("pic", "media/covers/nearby.svg"); sc_str("color", "#7E22CE");
  if (nb_now()->phase != NB_NONE && nb_now()->phase != NB_OVER) sc_str("note", wtr("nb.open", "A race is open now"));
  sc_end();
  sc_show("home");
}

void gui_games(void) {
  story_viewer(0);
  g_far = 1;
  home_draw();
}

static void open_play(const char *title) {
  static char m[300];
  m[0] = 0;
  cli__cat(m, sizeof m, "{\"type\":\"ui.screen.open\",\"name\":\"play\",\"title\":\"");
  cli__esc(m, sizeof m, title);
  cli__cat(m, sizeof m, "\"}");
  send(m);
}
static void menu(int on) {
  send(on ? "{\"type\":\"ui.field.set\",\"field\":\"restart__hidden\",\"value\":false}"
          : "{\"type\":\"ui.field.set\",\"field\":\"restart__hidden\",\"value\":true}");
}

void gui_open(void) {
  if (g_opened) return;
  g_opened = 1;
  nbui_open();
  menu(0);
  home_draw();
}

int gui_command(const char *c, const char *id, long long n) {
  if (cli__eq(c, "home_tap")) {
    if (cli__eq(id, "near")) {
      g_at = AT_NEAR;
      menu(0);
      open_play(wtr("nb.short", "Rat Race"));
      nbui_draw();
      return 1;
    }
    int i = id[0] == 'g' ? id[1] - '0' : -1;
    if (i < 0 || i >= game_count() || !game_load(i)) return 1;
    g_at = AT_GAME;
    g_story = i;
    about(i, "# Color: ", g_color, sizeof g_color);
    menu(story_restarts());
    /* The title bar has room for a short name only. */
    char name[80];
    about(i, "# Name: ", name, sizeof name);
    open_play(name[0] ? name : story_title());
    look_at(game_enter, 0);
    return 1;
  }
  if (cli__eq(c, "screen_closed")) {
    if (g_at == AT_NEAR) nbui_leave();
    g_at = AT_HOME;
    home_draw();
    return 1;
  }
  if (cli__eq(c, "restart") && g_at == AT_GAME) {
    sc_begin("sure", g_color);
    sc_text(wtr("ui.sure", "Begin again?"), "big");
    sc_text(wtr("ui.lost", "Your character will be lost."), "");
    sc_dock();
    sc_block("choices"); sc_items();
    sc_item(); sc_str("id", "stay"); sc_str("label", wtr("ui.stay", "Go on playing"));
    sc_item(); sc_str("id", "again"); sc_str("label", wtr("ui.anew", "Begin again")); sc_yes("plain");
    sc_end();
    sc_show("play");
    return 1;
  }
  if (!cli__eq(c, "play_tap")) return 0;
  if (g_at == AT_NEAR) return nbui_tap(id);
  if (g_at != AT_GAME) return 1;
  if (cli__eq(id, "stay")) look_at(game_enter, 0);
  else if (cli__eq(id, "again")) look_at(game_enter, 1);
  else if (cli__eq(id, "zero")) look_at(game_pick, 0);
  else if (cli__eq(id, "n")) look_at(game_pick, (int)n);
  else if (id[0] == 'c') { const char *p = id + 1; look_at(game_pick, (int)num_at(&p)); }
  return 1;
}

void gui_tick(void) {
  nbui_tick();
  if (g_at == AT_NEAR) nbui_draw();
  else if (g_at == AT_HOME) home_draw();
}
