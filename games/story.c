/*
 * story.c -- the Storycraft engine (story.h, docs/storycraft.md).
 *
 * A script is kept as its lines, cut into blocks by the `# Kind: id` headers.
 * Nothing is compiled: a scene is read line by line each time the character
 * enters it, so the engine is small and a script error is one line.
 */
#include "story.h"
#include <stdlib.h>

/* A script may be as long as a million lines. Nothing of that size is set
 * aside before one is read: story_load takes what the script in hand needs. */
#define SRC_MAX 64000000
#define LINES_MAX 1000000
#define VARS_MAX 1000
#define TMP_MAX 24
#define BV_MAX 40
#define CARD_MAX 40
#define BOONS 48           /* what makes a character stronger for some days */
#define MET 8             /* players faced today */
#define ROSTER_MAX 60
#define CH_MAX 48
#define SLOTS 8
#define BAG 8
#define CHEST 30
#define OFFER 5000       /* an offer of the market, among those places */
#define OFFERS 90
#define SALES 5          /* offers of one player at a time */
#define RELIC 1000       /* a relic by its block, among those places */
#define AWAY_MAX 2592000 /* 30 days in seconds: then a relic leaves who holds it */
#define AWAY_MOVE 604800 /* 7 days: then it may go to somebody new, when all are held */
#define IN_CHEST 100     /* a place in the chest, among places in the bag */
#define WORN 200         /* what is worn, among those places */
#define YEAR 371         /* days in the year that `## Year:` draws: 53 weeks */
#define ID_MAX 48
#define LINE_MAX 600

typedef struct { char kind; const char *id; int a, b; } block;
typedef struct { char name[24]; long long v; } var;

static char *g_src;
static char **g_ln;
static int g_nl;
static block *g_bl;
static int g_nb;
/* The parts by kind and name, so that a long script finds one at once:
 * places of g_bl, 0 for an empty one, twice as many as there are parts. */
static int *g_ix;
static unsigned g_nix;
static const char *g_title = "", *g_about = "", *g_start = "", *g_home = "";
static char g_err[120];

static var g_var[VARS_MAX], g_tmp[TMP_MAX], g_bv[BV_MAX];
static int g_nvar, g_ntmp, g_nbv;

static story_out g_out;
static unsigned (*g_rnd)(unsigned);
static char g_name[40];

static int g_scene = -1, g_fight = -1, g_from = -1, g_over, g_fresh;
static char g_win[ID_MAX], g_lose[ID_MAX], g_flee[ID_MAX];
static int g_slot[SLOTS];
/* The things carried in the bag, in the order they came; whether each works
 * now; the one a line is about; one that found the bag full. -1: none. */
static int g_bag[BAG], g_works[BAG], g_it = -1, g_itat = -1, g_left = -1;
static int g_chest[CHEST];       /* what lies in the chest and does nothing there */
static story_drop g_drop;
/* What was done on each day (`mark`), one sign for each: 0 nothing, 1 to 35 as
 * `1` to `9`, `a` to `z`. The last one is the day g_yday. */
static char g_year[YEAR + 1];
static long long g_yday;
typedef struct { char id[36], who[24]; int ti, yard; long long price, at; } offer;
static offer g_off, g_offs[OFFERS];
static int g_noffs;
static char g_sale[SALES][36];   /* what this character offers */
static int g_saleno, g_yard;     /* g_yard: the chest is written down for all */
static int g_relic = -1;         /* the relic held */
static char g_to[24];            /* a line to this player is waited for */
static story_mail g_mail;
static story_last g_last_said;
static story_post g_post;        /* a letter the game writes in the player's name */
#define HALL 10                  /* names on one board of the hall */
#define UNREAD 5                 /* letters of the game to somebody who does not come */
static int g_thing[CH_MAX];      /* the place in the bag a choice is about, or -1 */
static const char *g_ch[CH_MAX];
static int g_act[CH_MAX];
static int g_who[CH_MAX];        /* the player a choice is about, or -1 */
static int g_nch;
static int g_more;            /* a terminal shows nine choices at once: which part of them */
static const char *g_ask, *g_asked;   /* the `## Ask:` of the scene and its line, or none */
static int g_norestart;

/* Other players: the card each of them shows, and the one a line is about. */
typedef struct { char name[24]; var v[CARD_MAX]; int n; } card;
static card g_roster[ROSTER_MAX], g_tc;
static int g_nroster, g_tdirty, g_talk;
static char g_pvp[24];
static story_get g_get;
static long long prop_num(int bi, const char *key);
static int is_type(int bi, const char *type);
static int owned(const char *type);
static int worn_at(const char *what);
static int numeric(const char *s, long long *out);
static void ring_add(const char *key, const char *line, int keep);
static void key2(char *k, unsigned cap, const char *a, const char *b);
static void say_prose(const char *line);
static void hall_check(void);
static void hall_grow(void);
static int auto_letter(const char *text, int hall);
static story_put g_put;
static long long g_now;

/* ---- text ---- */

static unsigned s_len(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static int s_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int s_pre(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static void s_cpy(char *d, const char *s, unsigned cap) {
  unsigned i = 0;
  while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; }
  d[i] = 0;
}
static void s_cat(char *d, const char *s, unsigned cap) { unsigned l = s_len(d); if (l < cap) s_cpy(d + l, s, cap - l); }
static void s_num(char *d, long long v, unsigned cap) {
  char t[24]; int n = 0;
  unsigned long long u = v < 0 ? (unsigned long long)(-(v + 1)) + 1u : (unsigned long long)v;
  do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 22);
  if (v < 0) t[n++] = '-';
  unsigned l = s_len(d);
  while (n && l + 1 < cap) d[l++] = t[--n];
  d[l] = 0;
}
static const char *skip(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }
static int is_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static int is_digit(char c) { return c >= '0' && c <= '9'; }
static int is_id(char c) { return is_alpha(c) || is_digit(c) || c == '.'; }
/* [s] begins with the word [w]. */
static int word(const char *s, const char *w) { return s_pre(s, w) && !is_id(s[s_len(w)]); }

static story_view g_view;
static int g_place = 1;
void story_viewer(story_view v) { g_view = v; }
void story_shared_place(int shared) { g_place = shared; }
static void show(const char *kind, const char *text) { if (g_view) g_view(kind, text); }

static int stars_plain(const char *line);
static void say(const char *line) {
  if (g_view) { show("line", line); return; }
  if (stars_plain(line)) return;
  if (g_out) g_out(line);
}
static int g_cols, g_rows;
void story_size(int cols, int rows) { g_cols = cols; g_rows = rows; }
static int cols(void) { return g_cols > 0 ? g_cols : 80; }

/* ---- colours ---- */

#define YELLOW 11
#define GREEN 10
#define RED 9
#define GREY 245
static story_ink g_ink;
void story_painter(story_ink ink) { g_ink = ink; }

static char g_hue[2 * 1810];     /* the ink of the line being said */
static unsigned g_hl;
static void hue(int color) {
  static const char hex[] = "0123456789abcdef";
  if (g_hl + 3 > sizeof g_hue) return;
  g_hue[g_hl++] = hex[color >> 4 & 15];
  g_hue[g_hl++] = hex[color & 15];
  g_hue[g_hl] = 0;
}
/* One more byte of a character is not one more character. */
static int more_of(char c) { return ((unsigned char)c & 0xC0) == 0x80; }
/* The stars behind a name, `(12*)`: white up to nine, another colour for every
 * ten more. [have]: g_hue holds the ink of the line already. 1 when there are any. */
static int star_color(long long n) {
  static const int c[] = {15, 12, 10, 11, 208, 9, 13, 14};
  return c[n / 10 > 7 ? 7 : n / 10];
}
static int stars_paint(const char *line, int have) {
  int any = 0, ci = 0;
  for (const char *p = line; *p; p++) {
    if (more_of(*p)) continue;
    if (*p == '(' && is_digit(p[1]) && (p == line || p[-1] == ' ')) {
      const char *e = p + 1;
      long long n = 0;
      while (is_digit(*e) && e - p < 6) n = n * 10 + (*e++ - '0');
      if (e[0] == '*' && e[1] == ')' && n > 0) {
        e += 2;
        if (!any && !have) { g_hl = 0; for (const char *q = line; *q; q++) if (!more_of(*q)) hue(0); }
        any = 1;
        for (int k = 0; k < (int)(e - p); k++) {
          unsigned at = 2u * (unsigned)(ci + k);
          static const char hex[] = "0123456789abcdef";
          int c = star_color(n);
          if (at + 1 < g_hl) { g_hue[at] = hex[c >> 4 & 15]; g_hue[at + 1] = hex[c & 15]; }
        }
      }
    }
    ci++;
  }
  return any;
}
static int stars_plain(const char *line) {
  if (!g_ink || !stars_paint(line, 0)) return 0;
  g_ink(line, g_hue);
  return 1;
}
static void say_hued(const char *line) { if (g_ink) { stars_paint(line, 1); g_ink(line, g_hue); } else say(line); }
/* A line whose words go on under its own words: [in] is where they begin.
 * With [hued] its ink is in g_hue. */
static void say_folded(char *t, int in, int hued) {
  static char full[sizeof g_hue], part[700];
  int n = (int)s_len(t), at = 0;
  if (n <= cols() || cols() < 24) { if (hued) say_hued(t); else say(t); return; }
  if (hued) s_cpy(full, g_hue, sizeof full);
  while (at < n) {
    int lead = at ? in : 0, room = cols() - lead, to = n - at <= room ? n : at + room;
    if (to < n) { int k = to; while (k > at && t[k] != ' ') k--; if (k > at) to = k; }
    int l = 0;
    while (l < lead) part[l++] = ' ';
    for (int k = at; k < to; k++) part[l++] = t[k];
    part[l] = 0;
    if (hued) {
      g_hl = 0;
      for (int k = 0; k < lead; k++) hue(0);
      for (int k = 2 * at; k < 2 * to && g_hl + 2 < sizeof g_hue; k++) g_hue[g_hl++] = full[k];
      g_hue[g_hl] = 0;
      say_hued(part);
    } else say(part);
    at = to;
    while (at < n && t[at] == ' ') at++;
  }
}
/* [t] in [width] columns, with ... where it was cut. */
static void line_cut(char *t, int width) {
  int n = 0;
  char *at = t;
  for (char *p = t; *p; p++) {
    if (more_of(*p)) continue;
    if (n == width - 3) at = p;
    n++;
  }
  if (n <= width || width < 8) return;
  while (at > t && at[-1] == ' ') at--;
  s_cpy(at, "...", 4);
}
/* A row of a list: what does not fit goes on below it, a little to the right. */
static void say_row(const char *line, int color) {
  static char t[LINE_MAX];
  s_cpy(t, line, sizeof t);
  if (g_view) { say(t); return; }
  if (!g_ink || !color) { say_folded(t, 4, 0); return; }
  g_hl = 0;
  for (const char *p = t; *p; p++) if (!more_of(*p)) hue(color);
  say_folded(t, 4, 1);
}
/* A whole line in one colour. */
static void say_in(const char *line, int color) {
  if (g_view || !g_ink || !color) { say(line); return; }
  g_hl = 0;
  for (const char *p = line; *p; p++) if (!more_of(*p)) hue(color);
  say_hued(line);
}
/* Prose: what somebody says stands out from what is told. */
static void say_prose(const char *line) {
  int in = 0, any = 0;
  if (g_view || !g_ink) { say(line); return; }
  g_hl = 0;
  for (const char *p = line; *p; p++) {
    if (*p == '"') { if (!in) { hue(14); in = any = 1; continue; } hue(14); in = 0; continue; }
    if (!more_of(*p)) hue(in ? 14 : 0);
  }
  if (any) say_hued(line); else say(line);
}
/* `red`, `green`, ... at [s]: the colour, and [s] behind the word. */
static int color_word(const char **s) {
  static const struct { const char *w; int c; } t[] = {{"red", 9}, {"green", 10}, {"yellow", 11},
    {"blue", 12}, {"pink", 13}, {"cyan", 14}, {"orange", 208}, {"grey", 245}};
  for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
    unsigned n = s_len(t[i].w);
    if (s_pre(*s, t[i].w) && (*s)[n] == ' ') { *s += n; return t[i].c; }
  }
  return 0;
}

const char *story_error(void) { return g_err; }
const char *story_title(void) { return g_title; }
const char *story_about(void) { return g_about; }
int story_over(void) { return g_over; }
int story_asking(void) { return !g_over && g_fight < 0 && g_ask && g_asked; }
int story_restarts(void) { return !g_norestart; }

static story_wait g_wait;
void story_pauser(story_wait wait) { g_wait = wait; }

void story_io(story_out out, unsigned (*rnd)(unsigned), const char *name) {
  g_out = out;
  g_rnd = rnd;
  s_cpy(g_name, name ? name : "", sizeof g_name);
}

/* ---- values ---- */

static var *v_find(var *t, int n, const char *name, unsigned len) {
  for (int i = 0; i < n; i++) {
    unsigned k = 0;
    while (k < len && t[i].name[k] == name[k]) k++;
    if (k == len && !t[i].name[k]) return &t[i];
  }
  return 0;
}

/* The table a name lives in: `B.x` the opponent, a capital the character
 * (kept), small letters a note for this scene or round (forgotten). */
static var *v_at(const char *name, unsigned len, int make) {
  var *t = g_var; int *n = &g_nvar, max = VARS_MAX;
  if (len > 2 && name[1] == '.' && (name[0] == 'A' || name[0] == 'B' || name[0] == 'T')) {
    if (name[0] == 'B') { t = g_bv; n = &g_nbv; max = BV_MAX; }
    if (name[0] == 'T') { t = g_tc.v; n = &g_tc.n; max = CARD_MAX; if (make) g_tdirty = 1; }
    name += 2; len -= 2;
  } else if (!(name[0] >= 'A' && name[0] <= 'Z')) { t = g_tmp; n = &g_ntmp; max = TMP_MAX; }
  var *v = v_find(t, *n, name, len);
  if (v || !make || *n >= max || len >= sizeof v->name) return v;
  v = &t[(*n)++];
  for (unsigned i = 0; i < len; i++) v->name[i] = name[i];
  v->name[len] = 0;
  v->v = 0;
  return v;
}
static long long v_get(const char *name) { var *v = v_at(name, s_len(name), 0); return v ? v->v : 0; }
static void v_set(const char *name, long long x) { var *v = v_at(name, s_len(name), 1); if (v) v->v = x; }

long long story_value(const char *name) { return v_get(name); }

static int sales_count(void) { int n = 0; for (int i = 0; i < SALES; i++) if (g_sale[i][0]) n++; return n; }
static int chest_count(void) { int n = 0; for (int i = 0; i < CHEST; i++) if (g_chest[i] >= 0) n++; return n; }
static int bag_count(void) { int n = 0; for (int i = 0; i < BAG; i++) if (g_bag[i] >= 0) n++; return n; }

/* ---- formulas: whole numbers only ---- */

static const char *ep;
static int e_depth;
static long long e_or(void);
static long long boon_count(const char *name, int days);
static const char *find(const char *s, const char *what);
static int year_days(long long n);

static long long e_prim(void) {
  ep = skip(ep);
  if (++e_depth > 40) { e_depth--; return 0; }
  long long v = 0;
  if (*ep == '(') {
    ep++; v = e_or(); ep = skip(ep);
    if (*ep == ')') ep++;
  } else if (*ep == '-') {
    ep++; v = -e_prim();
  } else if (is_digit(*ep)) {
    while (is_digit(*ep)) v = v * 10 + (*ep++ - '0');
  } else if (is_alpha(*ep)) {
    const char *n = ep;
    while (is_id(*ep)) ep++;
    unsigned len = (unsigned)(ep - n);
    const char *after = skip(ep);
    if (*after == '(' && ((len == 5 && s_pre(n, "owned")) || (len == 4 && s_pre(n, "worn")))) {
      char k[24];                  /* `owned(weapon)`: worn or in the chest; `worn(weapon)`, `worn(knife)`: 1 when on */
      unsigned i = 0;
      for (ep = skip(after + 1); is_id(*ep) || *ep == '-'; ep++) if (i + 1 < sizeof k) k[i++] = *ep;
      k[i] = 0;
      ep = skip(ep);
      if (*ep == ')') ep++;
      v = len == 5 ? owned(k) : worn_at(k) >= 0;
    } else if (*after == '(' && ((len == 5 && s_pre(n, "boons")) || (len == 8 && s_pre(n, "boondays")))) {
      char k[24];                  /* `boons(Attack)`: how many work now; `boondays(Attack)`: until the next one ends */
      unsigned i = 0;
      for (ep = skip(after + 1); is_id(*ep); ep++) if (i + 1 < sizeof k) k[i++] = *ep;
      k[i] = 0;
      ep = skip(ep);
      if (*ep == ')') ep++;
      v = boon_count(k, len == 8);
    } else if (*after == '(') {
      long long a[2] = {0, 0}; int k = 0;
      ep = after + 1;
      for (;;) {
        long long x = e_or();
        if (k < 2) a[k++] = x;
        ep = skip(ep);
        if (*ep == ',') { ep++; continue; }
        if (*ep == ')') ep++;
        break;
      }
      if (len == 3 && s_pre(n, "min")) v = a[0] < a[1] ? a[0] : a[1];
      else if (len == 3 && s_pre(n, "max")) v = a[0] > a[1] ? a[0] : a[1];
      else if (len == 3 && s_pre(n, "abs")) v = a[0] < 0 ? -a[0] : a[0];
      else if (len == 6 && s_pre(n, "marked")) v = year_days(a[0]);   /* on how many of the last days there is a mark */
      else if (len == 6 && s_pre(n, "random"))
        v = a[1] < a[0] ? a[0] : a[0] + (g_rnd ? (long long)g_rnd((unsigned)(a[1] - a[0] + 1)) : 0);
    } else if (len > 2 && n[0] == 'I' && n[1] == '.') {
      char k[24];                  /* a number of the thing a line is about */
      unsigned i = 2;
      for (; i < len && i < sizeof k + 1; i++) k[i - 2] = n[i];
      k[i - 2] = 0;
      v = g_it < 0 ? 0 : s_eq(k, "Works") ? !(g_itat >= 0 && g_itat < BAG) || g_works[g_itat]
        : is_type(g_it, k) ? 1 : prop_num(g_it, k);      /* `I.Works`: 0 for one in the bag that does nothing now */
    } else if (len == 7 && s_pre(n, "O.Price")) v = g_off.price;
    else {
      var *x = v_at(n, len, 0);
      v = x ? x->v : len == 6 && s_pre(n, "shared") ? g_place
        : len == 6 && s_pre(n, "things") ? bag_count()         /* how many are in the bag */
        : len == 6 && s_pre(n, "stored") ? chest_count()       /* and in the chest */
        : len == 7 && s_pre(n, "selling") ? sales_count()    /* own offers in the market */
        : len == 7 && s_pre(n, "waiting") ? g_left >= 0 : 0;   /* one found the bag full */
    }
  }
  e_depth--;
  return v;
}
static long long e_mul(void) {
  long long v = e_prim();
  for (;;) {
    ep = skip(ep);
    char o = *ep;
    if (o != '*' && o != '/' && o != '%') return v;
    if (ep[1] == '=') return v;
    ep++;
    long long r = e_prim();
    v = o == '*' ? v * r : r == 0 ? 0 : o == '/' ? v / r : v % r;
  }
}
static long long e_add(void) {
  long long v = e_mul();
  for (;;) {
    ep = skip(ep);
    char o = *ep;
    if ((o != '+' && o != '-') || ep[1] == '=') return v;
    ep++;
    long long r = e_mul();
    v = o == '+' ? v + r : v - r;
  }
}
static long long e_cmp(void) {
  long long v = e_add();
  ep = skip(ep);
  int o = 0;
  if (ep[0] == '=' && ep[1] == '=') { o = 1; ep += 2; }
  else if (ep[0] == '!' && ep[1] == '=') { o = 2; ep += 2; }
  else if (ep[0] == '<' && ep[1] == '=') { o = 3; ep += 2; }
  else if (ep[0] == '>' && ep[1] == '=') { o = 4; ep += 2; }
  else if (ep[0] == '<') { o = 5; ep++; }
  else if (ep[0] == '>') { o = 6; ep++; }
  else if (ep[0] == '=') { o = 1; ep++; }
  if (!o) return v;
  long long r = e_add();
  return o == 1 ? v == r : o == 2 ? v != r : o == 3 ? v <= r : o == 4 ? v >= r : o == 5 ? v < r : v > r;
}
static long long e_not(void) {
  ep = skip(ep);
  if (word(ep, "not")) {
    if (++e_depth > 40) { e_depth--; return 0; }
    ep += 3;
    long long v = !e_not();
    e_depth--;
    return v;
  }
  return e_cmp();
}
static long long e_and(void) {
  long long v = e_not();
  for (;;) {
    ep = skip(ep);
    if (!word(ep, "and")) return v;
    ep += 3;
    long long r = e_not();
    v = v && r;
  }
}
static long long e_or(void) {
  long long v = e_and();
  for (;;) {
    ep = skip(ep);
    if (!word(ep, "or")) return v;
    ep += 2;
    long long r = e_and();
    v = v || r;
  }
}
static long long calc(const char *s) { ep = s; e_depth = 0; return e_or(); }

/* ---- blocks ---- */

static unsigned b_hash(char kind, const char *id) {
  unsigned h = 2166136261u ^ (unsigned char)kind;
  while (*id) h = (h ^ (unsigned char)*id++) * 16777619u;
  return h;
}
static int b_find(char kind, const char *id) {
  if (!g_nix) return -1;
  for (unsigned at = b_hash(kind, id) % g_nix; g_ix[at]; at = (at + 1) % g_nix) {
    int i = g_ix[at] - 1;
    if (g_bl[i].kind == kind && s_eq(g_bl[i].id, id)) return i;
  }
  return -1;
}
/* Only the first part of a name is found by it, as before. */
static void b_index(int i) {
  if (b_find(g_bl[i].kind, g_bl[i].id) >= 0) return;
  unsigned at = b_hash(g_bl[i].kind, g_bl[i].id) % g_nix;
  while (g_ix[at]) at = (at + 1) % g_nix;
  g_ix[at] = i + 1;
}

/* `- Key: value` of a block: the value, or null. */
static const char *prop(int bi, const char *key) {
  unsigned kl = s_len(key);
  int art = 0;
  for (int i = g_bl[bi].a; i < g_bl[bi].b; i++) {
    const char *l = g_ln[i];
    if (s_pre(l, "```")) { art = !art; continue; }
    if (art) continue;
    if (s_pre(l, "## ")) break;
    if (l[0] != '-') continue;
    l = skip(l + 1);
    if (s_pre(l, key) && l[kl] == ':') return skip(l + kl + 1);
  }
  return 0;
}
/* ---- drawings ---- */

/* The first drawing of block [bi]: its lines are [*a, *b). 0 when it has none. */
static int art_of(int bi, int *a, int *b) {
  for (int i = g_bl[bi].a; i < g_bl[bi].b; i++) {
    if (!s_pre(g_ln[i], "```")) continue;
    *a = i + 1;
    for (*b = *a; *b < g_bl[bi].b && !s_pre(g_ln[*b], "```"); (*b)++) {}
    return *b > *a;
  }
  return 0;
}
static int art_w(int a, int b) {
  unsigned w = 0;
  for (int i = a; i < b; i++) if (s_len(g_ln[i]) > w) w = s_len(g_ln[i]);
  return (int)w;
}
/* Shown as it is when the screen is wide enough, else not at all: a drawing
 * folded by the terminal is worse than none. */
static void draw(int a, int b) {
  if (g_view) {
    static char d[3000];
    d[0] = 0;
    for (int i = a; i < b; i++) { if (i > a) s_cat(d, "\n", sizeof d); s_cat(d, g_ln[i], sizeof d); }
    show("draw", d);
    return;
  }
  if (art_w(a, b) >= cols()) return;
  for (int i = a; i < b; i++) say(g_ln[i]);
}
/* [n] times [c] at the end of [t]. */
static void s_fill(char *t, char c, int n, unsigned cap) {
  unsigned l = s_len(t);
  while (n-- > 0 && l + 1 < cap) t[l++] = c;
  t[l] = 0;
}

static int numeric(const char *s, long long *out) {
  int neg = 0;
  if (*s == '+') s++; else if (*s == '-') { neg = 1; s++; }
  if (!is_digit(*s)) return 0;
  long long v = 0;
  while (is_digit(*s)) v = v * 10 + (*s++ - '0');
  if (*skip(s)) return 0;
  *out = neg ? -v : v;
  return 1;
}
static long long prop_num(int bi, const char *key) {
  const char *p = prop(bi, key);
  long long v = 0;
  return p && numeric(p, &v) ? v : 0;
}
/* `I.weapon` is 1 for an item of `- Type: weapon`. */
static int is_type(int bi, const char *type) { const char *t = prop(bi, "Type"); return t && s_eq(t, type); }
static int owned(const char *type) {
  int n = 0;
  for (int k = 0; k < SLOTS; k++) if (g_slot[k] >= 0 && is_type(g_slot[k], type)) n++;
  for (int k = 0; k < CHEST; k++) if (g_chest[k] >= 0 && is_type(g_chest[k], type)) n++;
  return n;
}
static const char *b_name(int bi) { const char *n = prop(bi, "Name"); return n ? n : g_bl[bi].id; }
/* The worn item of a type, or the worn item with this id: -1 when none is. */
static int worn_at(const char *what) {
  for (int k = 0; k < SLOTS; k++)
    if (g_slot[k] >= 0 && (is_type(g_slot[k], what) || s_eq(g_bl[g_slot[k]].id, what))) return g_slot[k];
  return -1;
}

/* Each `- Key: number` of a block, in order: 1 while there is one more. */
static int each_num(int bi, int *at, char *key, unsigned cap, long long *v) {
  int art = 0;
  for (int i = g_bl[bi].a; i < g_bl[bi].b; i++) {
    const char *l = g_ln[i];
    if (s_pre(l, "```")) { art = !art; continue; }
    if (art) continue;
    if (s_pre(l, "## ")) break;
    if (i < *at || l[0] != '-') continue;
    l = skip(l + 1);
    unsigned k = 0;
    while (is_alpha(l[k]) || is_digit(l[k])) k++;
    if (!k || l[k] != ':' || k >= cap || !numeric(skip(l + k + 1), v)) continue;
    for (unsigned j = 0; j < k; j++) key[j] = l[j];
    key[k] = 0;
    *at = i + 1;
    return 1;
  }
  return 0;
}

/* `#scene-cave` -> 'S' and "cave". 0 when it names no kind. */
static char target(const char *t, char *id) {
  static const struct { const char *pre; char kind; } k[] = {
    {"#scene-", 'S'}, {"#item-", 'I'}, {"#opponent-", 'O'}, {"#fight-", 'F'}};
  t = skip(t);
  for (unsigned i = 0; i < 4; i++)
    if (s_pre(t, k[i].pre)) {
      t += s_len(k[i].pre);
      unsigned n = 0;
      while (t[n] && t[n] != ')' && t[n] != ';' && t[n] != ' ' && n + 1 < ID_MAX) { id[n] = t[n]; n++; }
      id[n] = 0;
      return k[i].kind;
    }
  id[0] = 0;
  return word(t, "#end") ? 'E' : 0;
}

static story_known g_known;
void story_namer(story_known known) { g_known = known; }
/* `- Star: Stars` in `# Players`: the value that counts the stars of a player.
 * They stand behind the name wherever it is shown, as `(12*)`. */
static int g_my = -1;             /* the `# Players` block */
static const char *g_star, *g_harder;
static long long stars_of(const char *name);
static const char *named(const char *name) {
  static char buf[4][80];
  static int at;
  const char *n = g_known && name[0] ? g_known(name) : 0;
  if (!n || !n[0]) n = name;
  long long st = stars_of(name);
  if (st <= 0) return n;
  char *b = buf[at = (at + 1) & 3];
  s_cpy(b, n, 64);
  s_cat(b, " (", sizeof buf[0]);
  s_num(b, st, sizeof buf[0]);
  s_cat(b, "*)", sizeof buf[0]);
  return b;
}

/* Who the fight is against: another player by name, else the opponent. */
static const char *foe_name(void) { return g_pvp[0] ? named(g_pvp) : b_name(g_fight); }

/* ---- things ----
 * `# Thing: goat-bell` is something small that works while it is in the bag:
 * its numbers are added as those of an item are, from the character's
 * `Level` on, and only once where there are two of the same. */

static int gives_num(const char *k) { return !s_eq(k, "Price") && !s_eq(k, "Level") && !s_eq(k, "Bound"); }
/* `- Bound: 1`: it belongs to who has it, and cannot be sold, sent or robbed. */
static int is_bound(int ti) { return ti >= 0 && prop_num(ti, "Bound") > 0; }

/* ---- boons ----
 * `boon Attack 7 Attack * 3 / 100` adds that number to the value now and takes it
 * away again after seven days, by itself. Each has its own end. */
typedef struct { char name[24]; long long amt, end; int on; } boon;
static boon g_boon[BOONS];
static int g_nboon;
static void boon_work(int i, int on) {
  if (g_boon[i].on == on) return;
  g_boon[i].on = on;
  long long a = on ? g_boon[i].amt : -g_boon[i].amt;
  v_set(g_boon[i].name, v_get(g_boon[i].name) + a);
  if (s_eq(g_boon[i].name, "MaxHealth")) {
    if (on) v_set("Health", v_get("Health") + a);
    else if (v_get("Health") > v_get("MaxHealth")) v_set("Health", v_get("MaxHealth"));
  }
}
static long long boon_count(const char *name, int days) {
  long long n = 0, first = 0;
  for (int i = 0; i < g_nboon; i++) {
    if (!s_eq(g_boon[i].name, name)) continue;
    n++;
    if (!first || g_boon[i].end < first) first = g_boon[i].end;
  }
  return days ? (first ? first - v_get("Day") : 0) : n;
}
static void boon_add(const char *name, long long days, long long amt) {
  if (g_nboon >= BOONS || !amt || days < 1 || !name[0]) return;
  s_cpy(g_boon[g_nboon].name, name, sizeof g_boon[0].name);
  g_boon[g_nboon].amt = amt;
  g_boon[g_nboon].end = v_get("Day") + days;
  g_boon[g_nboon].on = 0;
  boon_work(g_nboon++, 1);
}
static void boon_out(int i) {
  boon_work(i, 0);
  for (int k = i; k + 1 < g_nboon; k++) g_boon[k] = g_boon[k + 1];
  g_nboon--;
}
static void works(int slot, int on) {
  int at = 0; char key[24]; long long v;
  if (g_bag[slot] < 0 || g_works[slot] == on) return;
  g_works[slot] = on;
  while (each_num(g_bag[slot], &at, key, sizeof key, &v)) {
    if (!gives_num(key)) continue;
    v_set(key, v_get(key) + (on ? v : -v));
    if (s_eq(key, "MaxHealth")) {
      if (on) v_set("Health", v_get("Health") + v);
      else if (v_get("Health") > v_get("MaxHealth")) v_set("Health", v_get("MaxHealth"));
    }
  }
}
/* Which of them work now: after a thing came or went, or the level changed. */
static void bag_fit(void) {
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < BAG; i++) {
      if (g_bag[i] < 0) continue;
      int on = v_get("Level") >= prop_num(g_bag[i], "Level");
      for (int k = 0; k < i; k++) if (g_bag[k] == g_bag[i]) on = 0;
      if (on == pass) works(i, on);          /* first what stops, then what begins */
    }
  for (int i = 0; i < g_nboon; i++) boon_work(i, 1);
}
static void thing_is(int ti, int slot) { g_it = ti; g_itat = slot; if (slot >= OFFER && slot < OFFER + OFFERS) g_off = g_offs[slot - OFFER]; }
static int bag_add(int ti) {
  for (int i = 0; i < BAG; i++)
    if (g_bag[i] < 0) { g_bag[i] = ti; g_works[i] = 0; bag_fit(); return 1; }
  return 0;
}
static void bag_drop(int slot) {
  works(slot, 0);
  for (int i = slot; i + 1 < BAG; i++) { g_bag[i] = g_bag[i + 1]; g_works[i] = g_works[i + 1]; }
  g_bag[BAG - 1] = -1;
  g_works[BAG - 1] = 0;
  bag_fit();
}
static int thing_at(int at) { return at >= OFFER ? g_offs[at - OFFER].ti : at >= RELIC ? at - RELIC : at >= WORN ? g_slot[at - WORN] : at >= IN_CHEST ? g_chest[at - IN_CHEST] : g_bag[at]; }
static int bag_at(int ti) { for (int i = 0; i < BAG; i++) if (g_bag[i] == ti) return i; return -1; }

/* `attack +2, luck +1`: what a thing gives, in words. */
static void gives(char *d, unsigned cap, int ti) {
  static const struct { const char *k, *w; } t[] = {{"MaxHealth", "health"}, {"Crit", "perfect hits"}};
  int at = 0; char key[24]; long long v;
  d[0] = 0;
  while (each_num(ti, &at, key, sizeof key, &v)) {
    if (!gives_num(key)) continue;
    if (d[0]) s_cat(d, ", ", cap);
    const char *w = 0;
    for (unsigned i = 0; i < sizeof t / sizeof *t; i++) if (s_eq(key, t[i].k)) w = t[i].w;
    if (!w) { if (key[0] >= 'A' && key[0] <= 'Z') key[0] = (char)(key[0] + 32); w = key; }
    s_cat(d, w, cap);
    s_cat(d, v < 0 ? " " : " +", cap);
    s_num(d, v, cap);
    if (s_eq(w, "perfect hits")) s_cat(d, "%", cap);
  }
}

/* ---- the days ---- */

/* The sign of each day moves to the left until the last one is [day]. */
static void year_to(long long day) {
  long long by = day - g_yday;
  if (by <= 0) return;
  for (int i = 0; i < YEAR; i++) g_year[i] = i + by < YEAR && g_year[i + by] ? g_year[i + by] : '0';
  g_year[YEAR] = 0;
  g_yday = day;
}
static int year_at(long long day) {
  long long i = YEAR - 1 - (g_yday - day);
  if (i < 0 || i >= YEAR || !g_year[i]) return 0;
  return g_year[i] <= '9' ? g_year[i] - '0' : g_year[i] - 'a' + 10;
}
/* `mark 1`: one more on today; `mark 1, 5`: on each of the last five days. */
static void year_mark(long long n, long long days) {
  long long today = v_get("Day");
  year_to(today);
  if (today != g_yday) return;
  for (long long d = 0; d < days && d < YEAR; d++) {
    long long v = year_at(today - d) + n;
    v = v < 0 ? 0 : v > 35 ? 35 : v;
    g_year[YEAR - 1 - d] = (char)(v < 10 ? '0' + v : 'a' + v - 10);
  }
}
static int year_days(long long n) {
  int c = 0;
  for (long long d = 0; d < n && d < YEAR; d++) c += year_at(v_get("Day") - d) > 0;
  return c;
}
/* Day, month (from 0) and year of a day counted from 1 January 1970. */
static void day_date(long long day, int *d, int *m, long long *y) {
  long long z = day + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
  int doe = (int)(z - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  *d = doy - (153 * mp + 2) / 5 + 1;
  *m = mp < 10 ? mp + 2 : mp - 10;
  *y = yoe + era * 400 + (*m < 2);
}
/* The word with the number [n] (from 0) of a list `January|February`. */
static void word_no(char *d, unsigned cap, const char *list, int n) {
  while (*list && n) if (*list++ == '|') n--;
  unsigned l = s_len(d);
  while (*list && *list != '|' && l + 1 < cap) d[l++] = *list++;
  d[l] = 0;
}
static void say_hued(const char *line);
/* The last weeks as a picture: a row for each day of the week, Monday first, a
 * column for each week, the newest on the right. Two places wide for each
 * week until the marks go back further than that shows. */
static void year_show(void) {
  if (g_view) {
    /* The host draws it: today, and how much on each day up to it. */
    char v[YEAR + 40] = "year ";
    year_to(v_get("Day"));
    s_num(v, g_yday, sizeof v); s_cat(v, " ", sizeof v); s_cat(v, g_year, sizeof v);
    show("view", v);
    return;
  }
  static const char sign[] = ".-+*#";
  static const int ink[] = {240, 28, 34, 40, 46};
  long long today = v_get("Day"), last = today - (today + 3) % 7;    /* the Monday of this week */
  int room = (cols() - 1 < 120 ? cols() - 1 : 120) - 5, step = 2, weeks;
  char row[130];
  long long first = today;
  for (int d = 0; d < YEAR; d++) if (year_at(today - d)) first = today - d;
  weeks = room / 2;
  if (first < last - 7 * (weeks - 1)) { step = 1; weeks = room; }
  if (weeks > YEAR / 7) weeks = YEAR / 7;
  if (weeks < 4) return;
  long long from = last - 7 * (weeks - 1);
  /* The months over the weeks in which they begin. */
  int at = 5, was = -1, n = 0;
  s_cpy(row, "", sizeof row);
  s_fill(row, ' ', 5 + weeks * step, sizeof row);
  for (int w = 0; w < weeks; w++) {
    int d, m; long long y;
    day_date(from + 7 * w + 6, &d, &m, &y);
    if (m == was) continue;
    int here = 5 + w * step, next = m;
    /* The month the picture begins in has its name only when there is room before the next. */
    if (was < 0) day_date(from + 7 * (4 / step - 1) + 6, &d, &next, &y);
    if (next == m && here >= at && here + 3 <= 5 + weeks * step) {
      char t[24] = "";
      word_no(t, sizeof t, story_tr("story.mon", "Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec"), m);
      for (int k = 0; t[k] && here + k < 5 + weeks * step; k++) row[here + k] = t[k];
      at = here + (int)s_len(t) + 1;
    }
    was = m;
  }
  for (n = (int)s_len(row); n && row[n - 1] == ' ';) row[--n] = 0;
  say_in(row, GREY);
  for (int wd = 0; wd < 7; wd++) {
    row[0] = 0;
    word_no(row, sizeof row, story_tr("story.week", "Mon|Tue|Wed|Thu|Fri|Sat|Sun"), wd);
    while (s_len(row) < 5) s_cat(row, " ", sizeof row);
    g_hl = 0;
    for (const char *p = row; *p; p++) if (!more_of(*p)) hue(GREY);
    for (int w = 0; w < weeks; w++) {
      long long day = from + 7 * w + wd;
      int v = year_at(day), k = !v ? 0 : v < 2 ? 1 : v < 7 ? 2 : v < 15 ? 3 : 4;
      char c[3] = {day > today ? ' ' : sign[k], 0, 0};
      if (step == 2 && w + 1 < weeks) c[1] = ' ';
      s_cat(row, c, sizeof row);
      hue(ink[k]);
      if (c[1]) hue(0);
    }
    if (g_ink) say_hued(row);
    else say(row);
  }
  say_in(story_tr("story.yearkey", ". not here  - here  + * # more"), GREY);
}

/* ---- text with {values} ---- */

static void fmt(char *d, unsigned cap, const char *s) {
  unsigned l = 0;
  d[0] = 0;
  while (*s && l + 1 < cap) {
    const char *e = s + 1;
    if (*s == '{') while (*e && *e != '}' && *e != '{') e++;
    if (*s != '{' || *e != '}' || e - s > 480) { d[l++] = *s++; d[l] = 0; continue; }
    char in[484];
    unsigned n = (unsigned)(e - s - 1);
    for (unsigned i = 0; i < n; i++) in[i] = s[1 + i];
    in[n] = 0;
    const char *t = skip(in);
    if (s_eq(t, "B.Name")) s_cat(d, g_fight >= 0 ? foe_name() : "", cap);
    else if (s_eq(t, "T.Name")) s_cat(d, named(g_tc.name), cap);
    else if (s_eq(t, "Name") || s_eq(t, "A.Name")) s_cat(d, named(g_name), cap);
    else if (s_eq(t, "O.Seller")) s_cat(d, named(g_off.who), cap);
    else if (s_eq(t, "I.Name") || s_eq(t, "I.Id") || s_eq(t, "I.Story") || s_eq(t, "I.Gives")) {
      char g[160];
      const char *st = g_it >= 0 ? prop(g_it, "Story") : 0;
      if (g_it < 0) {}
      else if (s_eq(t, "I.Name")) s_cat(d, b_name(g_it), cap);
      else if (s_eq(t, "I.Id")) s_cat(d, g_bl[g_it].id, cap);
      else if (s_eq(t, "I.Story")) s_cat(d, st ? st : "", cap);
      else if (s_eq(t, "I.Gives") && prop(g_it, "Gives")) s_cat(d, prop(g_it, "Gives"), cap);
      else if (s_eq(t, "I.Gives")) { gives(g, sizeof g, g_it); s_cat(d, g, cap); }
    }
    else if (s_pre(t, "Worn.")) {
      /* `{Worn.weapon}`: the name of the weapon that is worn; `{Worn.weapon.Gives}`: what it gives. */
      char k[24], g[160];
      unsigned i = 0;
      for (t += 5; *t && *t != '.' && *t != ' '; t++) if (i + 1 < sizeof k) k[i++] = *t;
      k[i] = 0;
      int wi = worn_at(k);
      if (wi < 0) {}
      else if (!*t) s_cat(d, b_name(wi), cap);
      else if (s_eq(t, ".Gives") && prop(wi, "Gives")) s_cat(d, prop(wi, "Gives"), cap);
      else if (s_eq(t, ".Gives")) { gives(g, sizeof g, wi); s_cat(d, g, cap); }
    }
    else if (word(t, "date") && *skip(t + 4) && !find(t, ":")) {
      /* `{date Day}`: 3 December 2026. */
      int dd, mm; long long yy;
      day_date(calc(t + 4), &dd, &mm, &yy);
      s_num(d, dd, cap); s_cat(d, " ", cap);
      word_no(d, cap, story_tr("story.months", "January|February|March|April|May|June|July|August|September|October|November|December"), mm);
      s_cat(d, " ", cap); s_num(d, yy, cap);
    }
    else if (*t == '"') {
      /* `{"-" * Gold}`: a text as many times as the number says. */
      const char *q = ++t;
      while (*q && *q != '"') q++;
      const char *x = *q ? skip(q + 1) : q;
      long long times = *x == '*' ? calc(x + 1) : 1;
      for (long long k = 0; k < times && k < 80; k++)
        for (const char *c = t; c < q && l + 1 < cap; c++) { d[l++] = *c; d[l] = 0; }
    } else {
      long long v = calc(in);
      ep = skip(ep);
      if (*ep != ':') s_num(d, v, cap);
      else {
        /* `{Card: ace|two|three}`: the word with this number, from 1. */
        const char *w = ep[1] == ' ' ? ep + 2 : ep + 1;
        while (*w && v > 1) if (*w++ == '|') v--;
        while (v == 1 && *w && *w != '|' && l + 1 < cap) { d[l++] = *w++; d[l] = 0; }
      }
    }
    l = s_len(d);
    s = e + 1;
  }
}
static void say_fmt(const char *s) { char t[LINE_MAX]; fmt(t, sizeof t, s); say(t); }

/* A line with a tone: `+` good news, `-` bad news, `|` only for a terminal
 * (a picture made of letters, where a screen has a `## View:`), with a
 * colour when its first word is one. */
/* `>|yellow THE FOREST`: a screen has it as the name of its page. */
static void heading(const char *s) {
  char t[LINE_MAX];
  int caps = 0;
  if (!color_word(&s)) return;
  fmt(t, sizeof t, s);
  const char *p = t;
  while (*p == ' ' || *p == '*') p++;
  unsigned l = s_len(t);
  while (l && (t[l - 1] == ' ' || t[l - 1] == '*')) t[--l] = 0;
  for (const char *q = p; *q; q++) {
    if (*q >= 'a' && *q <= 'z') return;
    caps += *q >= 'A' && *q <= 'Z';
  }
  if (caps > 2) show("head", p);
}
static void say_toned(const char *s) {
  char t[LINE_MAX];
  char tone = *s == '+' || *s == '-' || *s == '|' ? *s++ : 0;
  if (tone == '|' && g_view) { heading(s); return; }
  int c = tone == '+' ? GREEN : tone == '-' ? RED : tone == '|' ? color_word(&s) : 0;
  if (*s == ' ') s++;
  fmt(t, sizeof t, s);
  if (g_view && (tone == '+' || tone == '-')) show(tone == '+' ? "good" : "bad", t);
  else if (tone) say_in(t, c);
  else say_prose(t);
}

/* ---- pictures ---- */

static const char *g_art;
static int g_turns, g_again;       /* choices made; 1: show the picture whatever was seen */
static struct { char name[24]; int at; } g_seen[12];
void story_art(const char *art) { g_art = art; }

static const char *line_end(const char *p) { while (*p && *p != '\n') p++; return *p ? p + 1 : p; }
static int num_of(const char **p) { int v = 0; *p = skip(*p); while (is_digit(**p)) v = v * 10 + (*(*p)++ - '0'); return v; }
static int hex1(char c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; }

/* `photo dragon/town`: on a screen media/dragon/town.svg, in a terminal the
 * picture of that name in letters: the large one where there is room for it.
 * A place seen a few steps ago is not drawn again, a fight always is. */
static void photo(const char *what, int always) {
  char t[LINE_MAX];
  const char *name = what, *best = 0;
  if (g_view) {
    s_cpy(t, "photo media/", sizeof t);
    s_cat(t, what, sizeof t);
    s_cat(t, ".svg", sizeof t);
    show("view", t);
    return;
  }
  for (const char *p = what; *p; p++) if (*p == '/') name = p + 1;
  unsigned n = s_len(name);
  for (const char *p = g_art; p && *p; p = line_end(p)) {
    if (*p != '@' || !s_pre(p + 1, name) || p[1 + n] != ' ') continue;
    const char *q = p + 1 + n;
    int w = num_of(&q), h = num_of(&q);
    if (w <= cols() && (!best || h + 16 <= g_rows)) best = p;
  }
  if (!best) return;
  int at = 0;
  for (int i = 0; i < 12; i++) {
    if (s_eq(g_seen[i].name, name)) { at = i; break; }
    if (g_seen[i].at < g_seen[at].at) at = i;
  }
  int known = s_eq(g_seen[at].name, name) && g_turns - g_seen[at].at < 12;
  if (known && !always && !g_again) return;
  s_cpy(g_seen[at].name, name, sizeof g_seen[at].name);
  g_seen[at].at = g_turns;
  /* `@name w h`, the colours, then two lines a row: the signs and their ink. */
  const char *q = best + 1 + n;
  num_of(&q);
  int h = num_of(&q);
  const char *pal = line_end(best), *row = line_end(pal);
  for (int k = 0; k < h; k++) {
    const char *in = line_end(row);
    unsigned l = 0;
    g_hl = 0;
    if (!row[1] || row[1] == '\n') t[l++] = ' ';
    for (const char *a = row + 1, *b = in + 1; *a && *a != '\n' && l + 1 < sizeof t; a++) {
      t[l++] = *a;
      int c = 0;
      if (*b && *b != '\n') {
        /* The ink letters are the signs from 0 to z without those a text file dislikes. */
        int i = *b - '0' - (*b > '\\') - (*b > '`');
        if (*b != ' ') c = hex1(pal[2 * i]) * 16 + hex1(pal[2 * i + 1]);
        b++;
      }
      hue(c);
    }
    t[l] = 0;
    say_hued(t);
    row = line_end(in);
  }
}

/* A line of a `## View:` or `# Screen` block, `if` and all. */
static void view_line(const char *kind, const char *l) {
  char t[LINE_MAX];
  l = skip(l + 1);
  if (word(l, "if")) {
    long long c = calc(l + 2);
    ep = skip(ep);
    if (*ep != ':' || !c) return;
    l = skip(ep + 1);
  }
  fmt(t, sizeof t, l);
  if (word(t, "photo")) photo(skip(t + 5), 0);
  else if (g_view) show(kind, t);
}
/* What stands on every page (`# Screen`). */
static void view_top(void) {
  for (int i = 0; i < g_nb && g_view; i++)
    if (g_bl[i].kind == 'V')
      for (int k = g_bl[i].a; k < g_bl[i].b; k++) if (g_ln[k][0] == '-') view_line("top", g_ln[k]);
}

/* ---- statements ---- */

/* Everything carried is laid down, and what it added is taken off again. The
 * bag stays: what is in it works again as soon as the level is right. */
static void drop_all(void) {
  for (int k = 0; k < BAG; k++) works(k, 0);
  for (int k = 0; k < g_nboon; k++) boon_work(k, 0);
  for (int k = 0; k < SLOTS; k++) {
    if (g_slot[k] < 0) continue;
    int at = 0; char key[24]; long long v;
    while (each_num(g_slot[k], &at, key, sizeof key, &v))
      if (!s_eq(key, "Price")) v_set(key, v_get(key) - v);
    g_slot[k] = -1;
  }
}

/* ---- other players ---- */

void story_shared(story_get get, story_put put) { g_get = get; g_put = put; }
void story_clock(long long now) { g_now = now; }
void story_dropper(story_drop drop) { g_drop = drop; }

static char g_big[4200];

static void key2(char *k, unsigned cap, const char *a, const char *b) { s_cpy(k, a, cap); s_cat(k, b, cap); }

static int card_read(const char *name, card *c);
static long long card_get(const card *c, const char *name);
static long long stars_of(const char *name) {
  static struct { char name[24]; long long v, at; } seen[16];
  static int next;
  static card c;
  if (!g_star || !name[0]) return 0;
  if (s_eq(name, g_name)) return v_get(g_star);
  if (s_eq(name, g_tc.name)) return card_get(&g_tc, g_star);
  for (int i = 0; i < 16; i++) if (seen[i].at == g_now && g_now && s_eq(seen[i].name, name)) return seen[i].v;
  long long v = card_read(name, &c) ? card_get(&c, g_star) : 0;
  s_cpy(seen[next].name, name, sizeof seen[0].name);
  seen[next].v = v;
  seen[next].at = g_now;
  next = (next + 1) & 15;
  return v;
}

/* What lies in the bags of all, for the one who robs them: `b.NAME` is a list
 * of things by id. */
static void bag_publish(void) {
  char k[40], t[500], was[500];
  if (!g_put || !g_name[0]) return;
  t[0] = 0;
  /* `Safe`: nobody finds this bag. */
  for (int i = 0; i < BAG && v_get("Safe") <= 0; i++) {
    if (g_bag[i] < 0 || is_bound(g_bag[i])) continue;
    if (t[0]) s_cat(t, ",", sizeof t);
    s_cat(t, g_bl[g_bag[i]].id, sizeof t);
  }
  key2(k, sizeof k, "b.", g_name);
  int n = g_get ? g_get(k, was, sizeof was - 1) : 0;
  was[n > 0 ? n : 0] = 0;
  if (!s_eq(was, t)) g_put(k, t);
}
/* One thing out of the bag of the player a line is about, by chance: it is
 * gone from their list at once, `tell lose` takes it from them. -1: none. */
static int bag_steal(void) {
  char k[40], t[500], rest[500];
  int ids[BAG], n = 0;
  if (!g_get || !g_put || !g_tc.name[0]) return -1;
  key2(k, sizeof k, "b.", g_tc.name);
  int l = g_get(k, t, sizeof t - 1);
  if (l <= 0) return -1;
  t[l] = 0;
  for (char *p = t; *p && n < BAG;) {
    char *q = p;
    while (*q && *q != ',') q++;
    char c = *q;
    *q = 0;
    int ti = b_find('T', p);
    if (ti >= 0) ids[n++] = ti;
    p = c ? q + 1 : q;
  }
  if (!n) return -1;
  int one = g_rnd ? (int)g_rnd((unsigned)n) : 0;
  rest[0] = 0;
  for (int i = 0; i < n; i++) {
    if (i == one) continue;
    if (rest[0]) s_cat(rest, ",", sizeof rest);
    s_cat(rest, g_bl[ids[i]].id, sizeof rest);
  }
  g_put(k, rest);
  return ids[one];
}

/* `seen=17;Level=3;Gold=40` -> a card. */
static int card_read(const char *name, card *c) {
  char k[40], t[900];
  key2(k, sizeof k, "p.", name);
  if (!g_get || g_get(k, t, sizeof t - 1) <= 0) return 0;
  s_cpy(c->name, name, sizeof c->name);
  c->n = 0;
  for (char *p = t; *p && c->n < CARD_MAX;) {
    char *e = p, *q = p;
    while (*e && *e != ';') e++;
    while (q < e && *q != '=') q++;
    char was = *e;
    *e = 0;
    long long num = 0;
    if (*q == '=' && (unsigned)(q - p) < sizeof c->v[0].name && numeric(q + 1, &num)) {
      *q = 0;
      s_cpy(c->v[c->n].name, p, sizeof c->v[0].name);
      c->v[c->n++].v = num;
    }
    p = was ? e + 1 : e;
  }
  return 1;
}
static void card_write(const card *c) {
  char k[40], t[900];
  if (!g_put) return;
  t[0] = 0;
  for (int i = 0; i < c->n; i++) {
    if (s_eq(c->v[i].name, "Away") || s_eq(c->v[i].name, "Met")) continue;
    if (t[0]) s_cat(t, ";", sizeof t);
    s_cat(t, c->v[i].name, sizeof t);
    s_cat(t, "=", sizeof t);
    s_num(t, c->v[i].v, sizeof t);
  }
  key2(k, sizeof k, "p.", c->name);
  g_put(k, t);
}
static long long card_get(const card *c, const char *name) {
  for (int i = 0; i < c->n; i++) if (s_eq(c->v[i].name, name)) return c->v[i].v;
  return 0;
}
static void card_set(card *c, const char *name, long long v) {
  for (int i = 0; i < c->n; i++) if (s_eq(c->v[i].name, name)) { c->v[i].v = v; return; }
  if (c->n >= CARD_MAX) return;
  s_cpy(c->v[c->n].name, name, sizeof c->v[0].name);
  c->v[c->n++].v = v;
}
/* The one a line is about: `T.x` reads this card, `Away` is minutes since seen. */
static char g_met[MET][24];     /* who was faced today (`meet`): `T.Met` is 1 for them */
static long long g_metday;
static int met(const char *name) {
  if (g_metday != v_get("Day")) return 0;
  for (int i = 0; i < MET; i++) if (g_met[i][0] && s_eq(g_met[i], name)) return 1;
  return 0;
}
static void meet(const char *name) {
  if (g_metday != v_get("Day")) { g_metday = v_get("Day"); for (int i = 0; i < MET; i++) g_met[i][0] = 0; }
  if (!name[0] || met(name)) return;
  for (int i = 0; i < MET; i++) if (!g_met[i][0]) { s_cpy(g_met[i], name, sizeof g_met[i]); return; }
}
static void target_set(const card *c) {
  g_tc = *c;
  card_set(&g_tc, "Met", met(c->name));
  card_set(&g_tc, "Away", g_now > 0 ? (g_now - card_get(c, "seen")) / 60 : 0);
  g_tdirty = 0;
}
/* What a statement changed on that card is shown to everybody at once. */
static void target_flush(void) {
  if (g_tdirty && g_tc.name[0]) card_write(&g_tc);
  g_tdirty = 0;
}
/* Everybody who plays, self too. */
static void roster_load(void) {
  g_nroster = 0;
  if (!g_get || g_get("players", g_big, sizeof g_big - 1) <= 0) return;
  for (char *p = g_big; *p && g_nroster < ROSTER_MAX;) {
    char *e = p;
    while (*e && *e != ',') e++;
    char was = *e, name[24];
    *e = 0;
    s_cpy(name, p, sizeof name);
    p = was ? e + 1 : e;
    if (name[0] && card_read(name, &g_roster[g_nroster])) g_nroster++;
  }
}
/* ---- relics ----
 * `# Thing:` with `Kind: relic` exists once for everybody. `w.ID` names who
 * holds it, and nobody holds two. Who has done nothing in the game for 30 days
 * holds it no longer. */
static int is_relic(int i) { const char *k = g_bl[i].kind == 'T' ? prop(i, "Kind") : 0; return k && s_eq(k, "relic"); }
/* Seconds since [name] did something; a very long time for somebody unknown. */
static long long away_of(const char *name) {
  static card c;
  if (s_eq(name, g_name)) return 0;
  return card_read(name, &c) ? g_now - card_get(&c, "seen") : AWAY_MAX + 1;
}
/* Who holds relic [i], into [who]: 0 when it waits on the mountain. */
static int relic_holder(int i, char *who, unsigned cap) {
  char k[60], t[40];
  who[0] = 0;
  key2(k, sizeof k, "w.", g_bl[i].id);
  int n = g_get ? g_get(k, t, sizeof t - 1) : 0;
  if (n <= 0) return 0;
  t[n] = 0;
  if (away_of(t) > AWAY_MAX) {
    char line[LINE_MAX];
    g_put(k, "");
    s_cpy(line, b_name(i), sizeof line);
    s_cat(line, " ", sizeof line);
    s_cat(line, story_tr("story.relicback", "is back on the mountain. The one who had it was away for a month:"), sizeof line);
    s_cat(line, " ", sizeof line); s_cat(line, named(t), sizeof line);
    ring_add("news", line, 24);
    return 0;
  }
  s_cpy(who, t, cap);
  return 1;
}
static void relic_works(int i, int on) {
  int at = 0; char key[24]; long long v;
  while (each_num(i, &at, key, sizeof key, &v)) if (gives_num(key)) v_set(key, v_get(key) + (on ? v : -v));
}
/* Is it still theirs? Said when it is not. [away]: how long they were gone. */
static void relic_check(long long away) {
  char k[60], t[40], line[LINE_MAX];
  if (g_relic < 0 || !g_get || !g_put) return;
  key2(k, sizeof k, "w.", g_bl[g_relic].id);
  int n = g_get(k, t, sizeof t - 1);
  t[n > 0 ? n : 0] = 0;
  int gone = away > AWAY_MAX;
  if (s_eq(t, g_name) && !gone) return;
  if (s_eq(t, g_name)) g_put(k, "");
  s_cpy(line, b_name(g_relic), sizeof line);
  s_cat(line, " ", sizeof line);
  s_cat(line, story_tr("story.relicgone", "has left you while you were away. Its spirit does not wait."), sizeof line);
  if (g_view) show("bad", line); else say_in(line, RED);
  relic_works(g_relic, 0);
  g_relic = -1;
}
/* Can this one be taken now: free, or, when every one is held, in the hands
 * of the one who has been away the longest, a week at least. */
static int relic_open(int i) {
  char who[40];
  int best = -1, any = 0;
  long long most = AWAY_MOVE;
  for (int k = 0; k < g_nb; k++) {
    if (!is_relic(k)) continue;
    if (!relic_holder(k, who, sizeof who)) { any = 1; if (k == i) return 1; continue; }
    long long a = away_of(who);
    if (a >= most) { most = a; best = k; }
  }
  return !any && best == i;
}
static void relics_show(void) {
  char t[LINE_MAX], who[40];
  for (int i = 0; i < g_nb; i++) {
    if (!is_relic(i)) continue;
    int held = relic_holder(i, who, sizeof who);
    s_cpy(t, "  ", sizeof t);
    s_cat(t, b_name(i), sizeof t);
    s_cat(t, ": ", sizeof t);
    s_cat(t, held ? named(who) : story_tr("story.relicfree", "waits on the mountain"), sizeof t);
    if (g_view) show("row", t + 2); else say_row(t, held ? YELLOW : GREY);
  }
}

/* ---- the market ----
 * An offer is a shared text of its own, `o.ID` with ID = SELLER-number:
 * `thing price time yard`. Whoever deletes it has it (story_dropper), so nothing is
 * sold twice. The buyer leaves the gold under `c.ID`, where the seller finds it.
 * `market` is only the list of the ids. The chest of everybody who rents
 * one is written down under `y.NAME` with the day until which it is paid: a
 * week after that, whoever comes to the market puts it up for a yard sale. */
static int any_find(const char *id) { int i = b_find('T', id); return i >= 0 ? i : b_find('I', id); }
static long long day_now(void) { return v_get("Day"); }
static int shared_read(const char *a, const char *b, char *t, unsigned cap) {
  char k[60];
  key2(k, sizeof k, a, b);
  int n = g_get ? g_get(k, t, cap - 1) : 0;
  t[n > 0 ? n : 0] = 0;
  return n > 0;
}
static void shared_write(const char *a, const char *b, const char *t) { char k[60]; key2(k, sizeof k, a, b); if (g_put) g_put(k, t); }
static int shared_drop(const char *a, const char *b) { char k[60]; key2(k, sizeof k, a, b); return g_drop && g_drop(k); }
/* The word at [*p], cut at spaces; [*p] behind it. */
static void word_at(const char **p, char *o, unsigned cap) {
  unsigned n = 0;
  while (**p == ' ') (*p)++;
  while (**p && **p != ' ') { if (n + 1 < cap) o[n++] = **p; (*p)++; }
  o[n] = 0;
}
static long long num_at(const char **p) { char t[24]; long long v = 0; word_at(p, t, sizeof t); numeric(t, &v); return v; }
static int offer_read(const char *id, offer *o) {
  char t[160], w[ID_MAX];
  const char *p = t;
  if (!shared_read("o.", id, t, sizeof t)) return 0;
  word_at(&p, w, sizeof w);
  o->ti = any_find(w);
  o->price = num_at(&p);
  o->at = num_at(&p);
  o->yard = (int)num_at(&p);
  s_cpy(o->id, id, sizeof o->id);
  unsigned n = 0;
  while (id[n] && id[n] != '-' && n + 1 < sizeof o->who) { o->who[n] = id[n]; n++; }
  o->who[n] = 0;
  return o->ti >= 0;
}
static void offer_write(const char *id, int ti, long long price, int yard) {
  char t[160];
  s_cpy(t, g_bl[ti].id, sizeof t);
  s_cat(t, " ", sizeof t); s_num(t, price, sizeof t);
  s_cat(t, " ", sizeof t); s_num(t, g_now, sizeof t);
  s_cat(t, yard ? " 1" : " 0", sizeof t);
  shared_write("o.", id, t);
}
static void market_add(const char *id) {
  int n = g_get("market", g_big, sizeof g_big - 40);
  g_big[n > 0 ? n : 0] = 0;
  if (g_big[0]) s_cat(g_big, "\n", sizeof g_big);
  s_cat(g_big, id, sizeof g_big);
  const char *from = g_big;
  while (s_len(from) > sizeof g_big - 80) { while (*from && *from != '\n') from++; if (*from) from++; }
  g_put("market", from);
}
/* The chests nobody paid for a week: up for sale, once. */
static void yards_open(void) {
  roster_load();
  for (int i = 0; i < g_nroster; i++) {
    char t[1200], id[ID_MAX], no[36];
    const char *p = t;
    if (s_eq(g_roster[i].name, g_name) || !shared_read("y.", g_roster[i].name, t, sizeof t)) continue;
    long long until = num_at(&p);
    if (!until || day_now() <= until + 7 || !shared_drop("y.", g_roster[i].name)) continue;
    if (day_now() > until + 14) continue;             /* too late for a sale */
    for (int k = 0; *p && k < CHEST; k++) {
      word_at(&p, id, sizeof id);
      int ti = any_find(id);
      if (ti < 0) continue;
      s_cpy(no, g_roster[i].name, sizeof no); s_cat(no, "-y", sizeof no); s_num(no, k, sizeof no);
      long long price = prop_num(ti, "Price") / 10;
      offer_write(no, ti, price > 0 ? price : 1, 1);
      market_add(no);
    }
    char line[LINE_MAX];
    s_cpy(line, story_tr("story.yard", "Yard sale in the market! The chest was not paid for:"), sizeof line);
    s_cat(line, " ", sizeof line); s_cat(line, named(g_roster[i].name), sizeof line);
    ring_add("news", line, 24);
  }
}
/* What is for sale, the newest first. [mine]: only one's own, else the others'. */
static void offers_load(int mine) {
  static char list[4200], keep[4200];
  g_noffs = 0;
  if (!g_get || !g_put || !g_drop) return;
  yards_open();
  int n = g_get("market", list, sizeof list - 1), gone = 0;
  list[n > 0 ? n : 0] = 0;
  keep[0] = 0;
  for (char *p = list; *p;) {
    char *q = p;
    while (*q && *q != '\n') q++;
    char c = *q;
    *q = 0;
    offer o;
    int is = offer_read(p, &o);
    for (int k = 0; k < g_noffs; k++) if (s_eq(g_offs[k].id, p)) is = 0;      /* named twice */
    if (is && o.yard && g_now - o.at > AWAY_MOVE) { shared_drop("o.", p); is = 0; }   /* nobody wanted it */
    if (is) {
      if (keep[0]) s_cat(keep, "\n", sizeof keep);
      s_cat(keep, p, sizeof keep);
      if ((s_eq(o.who, g_name) != 0) == mine) {
        if (g_noffs == OFFERS) { for (int i = 1; i < OFFERS; i++) g_offs[i - 1] = g_offs[i]; g_noffs--; }
        g_offs[g_noffs++] = o;
      }
    } else gone = 1;
    p = c ? q + 1 : q;
  }
  if (gone) g_put("market", keep);
  for (int i = 0; i < g_noffs / 2; i++) { offer t = g_offs[i]; g_offs[i] = g_offs[g_noffs - 1 - i]; g_offs[g_noffs - 1 - i] = t; }
}
/* What the character sold since, and what a yard sale left of the chest. */
static void sales_check(void) {
  char t[200], line[LINE_MAX];
  if (!g_get || !g_put || !g_drop) return;
  if (g_yard && g_name[0] && !shared_read("y.", g_name, t, sizeof t)) {
    /* It was opened for a sale: the rest comes back, still locked. */
    int left = 0, own[CHEST];
    for (int k = 0; k < CHEST; k++) { own[k] = is_bound(g_chest[k]) ? g_chest[k] : -1; g_chest[k] = -1; }
    for (int k = 0; k < CHEST; k++) if (own[k] >= 0) g_chest[left++] = own[k];
    for (int k = 0; k < CHEST; k++) {
      char no[36];
      offer o;
      s_cpy(no, g_name, sizeof no); s_cat(no, "-y", sizeof no); s_num(no, k, sizeof no);
      if (offer_read(no, &o) && shared_drop("o.", no)) g_chest[left++] = o.ti;
      else if (shared_read("c.", no, t, sizeof t) && shared_drop("c.", no)) { const char *p = t; v_set("Bank", v_get("Bank") + num_at(&p)); }
    }
    g_yard = 0;
    s_cpy(line, story_tr("story.yardleft", "The rent for your chest was not paid, and there was a yard sale. Things that are left:"), sizeof line);
    s_cat(line, " ", sizeof line); s_num(line, left, sizeof line); s_cat(line, ".", sizeof line);
    if (g_view) show("bad", line); else say_in(line, RED);
  }
  for (int i = 0; i < SALES; i++) {
    offer o;
    if (!g_sale[i][0] || offer_read(g_sale[i], &o)) continue;
    if (shared_read("c.", g_sale[i], t, sizeof t) && shared_drop("c.", g_sale[i])) {
      char who[24], id[ID_MAX];
      const char *p = t;
      long long gold = num_at(&p);
      word_at(&p, who, sizeof who); word_at(&p, id, sizeof id);
      int ti = any_find(id);
      v_set("Bank", v_get("Bank") + gold);
      s_cpy(line, named(who), sizeof line);
      s_cat(line, " ", sizeof line); s_cat(line, story_tr("story.bought", "bought this from you in the market:"), sizeof line);
      s_cat(line, " ", sizeof line); s_cat(line, ti >= 0 ? b_name(ti) : "", sizeof line); s_cat(line, ". ", sizeof line);
      s_cat(line, story_tr("story.tobank", "Gold for your bank account:"), sizeof line);
      s_cat(line, " ", sizeof line); s_num(line, gold, sizeof line); s_cat(line, ".", sizeof line);
      if (g_view) show("good", line); else say_in(line, GREEN);
    }
    g_sale[i][0] = 0;
  }
}
/* The chest for everybody to see who may have to sell it one day. */
static void yard_publish(void) {
  static char t[1200], was[1200];
  long long lv = v_get("Level"), rent = 10 * lv * lv;
  if (!g_put || !g_drop || !g_name[0]) return;
  if (!v_get("Chest") || !chest_count()) { if (g_yard) { shared_drop("y.", g_name); g_yard = 0; } return; }
  t[0] = 0;
  s_num(t, v_get("Day") - v_get("Owe") + v_get("Ahead") + (v_get("Bank") + v_get("Gold")) / (rent > 0 ? rent : 1), sizeof t);
  for (int i = 0; i < CHEST; i++) if (g_chest[i] >= 0 && !is_bound(g_chest[i])) { s_cat(t, " ", sizeof t); s_cat(t, g_bl[g_chest[i]].id, sizeof t); }
  shared_read("y.", g_name, was, sizeof was);
  if (!s_eq(t, was)) shared_write("y.", g_name, t);
  g_yard = 1;
}

static int my_block(void) { return g_my; }
static void unread_clear(void);
static void answer_note(const char *to);
/* The character's own card: the values the `# Players` block names. */
static void publish(void) {
  int bi = my_block();
  if (bi < 0 || !g_put || !g_name[0]) return;
  card c;
  s_cpy(c.name, g_name, sizeof c.name);
  c.n = 0;
  card_set(&c, "seen", g_now);
  hall_grow();
  unread_clear();
  const char *l = prop(bi, "Card");
  while (l && *l) {
    char n[24]; unsigned k = 0;
    l = skip(l);
    while (is_id(*l) && k + 1 < sizeof n) n[k++] = *l++;
    n[k] = 0;
    if (k) card_set(&c, n, v_get(n));
    while (*l && *l != ',') l++;
    if (*l) l++;
  }
  card_write(&c);
  bag_publish();
  yard_publish();
  /* In the list of players once. */
  int n = g_get ? g_get("players", g_big, sizeof g_big - 30) : 0;
  if (n < 0) n = 0;
  g_big[n] = 0;
  unsigned nl = s_len(g_name);
  for (const char *p = g_big; *p;) {
    if (s_pre(p, g_name) && (p[nl] == ',' || !p[nl])) return;
    while (*p && *p != ',') p++;
    if (*p) p++;
  }
  if (g_big[0]) s_cat(g_big, ",", sizeof g_big);
  s_cat(g_big, g_name, sizeof g_big);
  g_put("players", g_big);
}
/* ---- the hall ----
 * `# Hall: gold` is a board of ten names: `- Name:`, `- Score:` (a formula) and
 * `- Letter:` for whoever is passed. `h.ID` keeps a line `NAME points` for
 * each. A name moves down only when somebody passes it: neither time nor
 * a score that falls takes a place away. */
typedef struct { char name[24]; long long v; } place;
static int hall_read(int bi, place *b) {
  static char t[HALL * 48];
  int n = 0;
  shared_read("h.", g_bl[bi].id, t, sizeof t);
  for (const char *p = t; *p && n < HALL;) {
    char w[24];
    word_at(&p, w, sizeof w);
    b[n].v = num_at(&p);
    s_cpy(b[n].name, w, sizeof b[n].name);
    if (w[0]) n++;
    while (*p == '\n' || *p == ' ') p++;
  }
  return n;
}
static void hall_write(int bi, const place *b, int n) {
  static char t[HALL * 48];
  t[0] = 0;
  for (int i = 0; i < n; i++) {
    s_cat(t, b[i].name, sizeof t); s_cat(t, " ", sizeof t);
    s_num(t, b[i].v, sizeof t); s_cat(t, " \n", sizeof t);
  }
  shared_write("h.", g_bl[bi].id, t);
}
static int hall_at(const place *b, int n, const char *name) {
  for (int i = 0; i < n; i++) if (s_eq(b[i].name, name)) return i;
  return -1;
}
/* [name] with [v] into the board, behind whoever had as much before. */
static int hall_put(place *b, int n, const char *name, long long v) {
  int at = hall_at(b, n, name);
  if (at >= 0) { for (int i = at; i + 1 < n; i++) b[i] = b[i + 1]; n--; }
  for (at = 0; at < n && b[at].v >= v; at++) {}
  if (at >= HALL) return n;
  if (n < HALL) n++;
  for (int i = n - 1; i > at; i--) b[i] = b[i - 1];
  s_cpy(b[at].name, name, sizeof b[at].name);
  b[at].v = v;
  return n;
}
/* `- Total: Earned = Gold + Bank` of `# Players`: Earned grows with every gain of
 * the formula and never falls. */
static void hall_grow(void) {
  int bi = my_block();
  const char *l = bi >= 0 ? prop(bi, "Total") : 0;
  char n[24], was[24];
  unsigned k = 0;
  if (!l) return;
  l = skip(l);
  while (is_id(*l) && k + 4 < sizeof n) n[k++] = *l++;
  n[k] = 0;
  l = skip(l);
  if (!k || *l != '=') return;
  long long now = calc(l + 1);
  s_cpy(was, n, sizeof was); s_cat(was, "At", sizeof was);
  if (now > v_get(was)) v_set(n, v_get(n) + now - v_get(was));
  if (now != v_get(was)) v_set(was, now);
}
/* What the character has reached goes on the boards, and who is passed hears of it. */
static void hall_check(void) {
  static place b[HALL], old[HALL];
  if (!g_get || !g_put || !g_name[0] || !g_place) return;
  hall_grow();
  card keep = g_tc;
  int dirty = g_tdirty, told = 0;
  for (int bi = 0; bi < g_nb; bi++) {
    const char *f = g_bl[bi].kind == 'H' ? prop(bi, "Score") : 0;
    if (!f) continue;
    int n = hall_read(bi, b);
    long long v = calc(f);
    int at = hall_at(b, n, g_name), had = n;
    if (v <= 0 || (at >= 0 && b[at].v >= v)) continue;
    if (at < 0) at = n;
    for (int i = 0; i < n; i++) old[i] = b[i];
    n = hall_put(b, n, g_name, v);
    int now = hall_at(b, n, g_name);
    if (now < 0) continue;
    hall_write(bi, b, n);
    if (now == at && had) continue;           /* the last place, or the same as before */
    char t[LINE_MAX], num[24];
    for (int i = now; i < at && i < had; i++) {
      static card c;
      if (!card_read(old[i].name, &c)) continue;
      target_set(&c);
      v_set("mine", v); v_set("theirs", old[i].v);
      if (prop(bi, "Letter")) { fmt(t, sizeof t, prop(bi, "Letter")); auto_letter(t, 1); }
    }
    s_cpy(t, story_tr("story.hall", "Hall of Heroes: you have place"), sizeof t);
    num[0] = 0; s_num(num, now + 1, sizeof num);
    s_cat(t, " ", sizeof t); s_cat(t, num, sizeof t); s_cat(t, ". ", sizeof t);
    s_cat(t, b_name(bi), sizeof t); s_cat(t, ": ", sizeof t); s_num(t, v, sizeof t); s_cat(t, ".", sizeof t);
    if (now < had) {
      s_cat(t, " ", sizeof t); s_cat(t, story_tr("story.passed", "You passed"), sizeof t);
      s_cat(t, " ", sizeof t); s_cat(t, named(old[now].name), sizeof t); s_cat(t, ".", sizeof t);
    }
    if (g_view) show("good", t); else say_in(t, GREEN);
    told = 1;
  }
  if (told) say("");
  g_tc = keep;
  g_tdirty = dirty;
}
/* `## Hall: gold` shows the ten of one board, `## Hall:` the first of each. */
static void hall_show(const char *id) {
  static place b[HALL];
  char t[LINE_MAX];
  int one = *id ? b_find('H', id) : -1;
  for (int bi = 0; bi < g_nb; bi++) {
    if (g_bl[bi].kind != 'H' || (*id && bi != one)) continue;
    int n = hall_read(bi, b), me = hall_at(b, n, g_name);
    for (int i = 0; i < (one >= 0 ? n : 1); i++) {
      s_cpy(t, "  ", sizeof t);
      if (one >= 0) { s_num(t, i + 1, sizeof t); s_cat(t, ". ", sizeof t); }
      else { s_cat(t, b_name(bi), sizeof t); s_cat(t, ": ", sizeof t); }
      if (i < n) { s_cat(t, named(b[i].name), sizeof t); s_cat(t, ", ", sizeof t); s_num(t, b[i].v, sizeof t); }
      else s_cat(t, story_tr("story.nohero", "nobody yet"), sizeof t);
      if (g_view) show(i < n && i == me ? "myrow" : "row", t + 2); else say_row(t, i < n && i == me ? YELLOW : 0);
    }
    if (one < 0 || me == 0) continue;
    /* How far it is to the next place. */
    long long v = prop(bi, "Score") ? calc(prop(bi, "Score")) : 0;
    int next = me > 0 ? me - 1 : n - 1;
    if (me < 0 && n < HALL) continue;
    if (me >= 0 && b[me].v > v) v = b[me].v;
    if (next < 0 || b[next].v < v) continue;
    s_cpy(t, "  ", sizeof t);
    s_cat(t, story_tr("story.you", "You"), sizeof t); s_cat(t, ": ", sizeof t); s_num(t, v, sizeof t); s_cat(t, ". ", sizeof t);
    s_cat(t, story_tr("story.next", "To pass the next one you need"), sizeof t); s_cat(t, " ", sizeof t);
    s_num(t, b[next].v + 1 - v, sizeof t); s_cat(t, " ", sizeof t); s_cat(t, story_tr("story.tonext", "more:"), sizeof t);
    s_cat(t, " ", sizeof t); s_cat(t, named(b[next].name), sizeof t); s_cat(t, ".", sizeof t);
    if (g_view) show("row", t + 2); else say_row(t, YELLOW);
  }
}

/* ---- letters of the game ----
 * `letter text` goes to the player a line is about as a private message from the
 * one who plays, so it can be answered. Who does not come gets UNREAD of them
 * at most, and one about the hall; `n.NAME` keeps how many, and when the last one
 * about the hall was. `Quiet` on the card of a player: none at all. */
static int auto_letter(const char *text, int hall) {
  char t[60];
  if (!g_post || !g_tc.name[0] || s_eq(g_tc.name, g_name) || card_get(&g_tc, "Quiet")) return 0;
  shared_read("n.", g_tc.name, t, sizeof t);
  const char *p = t;
  long long many = num_at(&p), at = num_at(&p);
  if (many >= UNREAD || (hall && at && (g_now - at < 86400 || card_get(&g_tc, "seen") <= at))) return 0;
  if (!g_post(g_tc.name, text)) return 0;
  t[0] = 0;
  s_num(t, many + 1, sizeof t); s_cat(t, " ", sizeof t); s_num(t, hall ? g_now : at, sizeof t);
  shared_write("n.", g_tc.name, t);
  answer_note(g_tc.name);
  return 1;
}
/* `a.NAME` is who wrote to them last: `## Answer:` offers a choice for that one. */
static void answer_note(const char *to) {
  char t[60];
  s_cpy(t, g_name, sizeof t); s_cat(t, " ", sizeof t); s_num(t, g_now, sizeof t);
  shared_write("a.", to, t);
}
static int answer_who(void) {
  char t[60], w[24];
  const char *p = t;
  if (!shared_read("a.", g_name, t, sizeof t)) return -1;
  word_at(&p, w, sizeof w);
  if (g_now - num_at(&p) > AWAY_MOVE) return -1;
  roster_load();
  for (int i = 0; i < g_nroster; i++) if (s_eq(g_roster[i].name, w)) return i;
  return -1;
}
static void unread_clear(void) {
  char t[60], o[40] = "0 ";
  if (!shared_read("n.", g_name, t, sizeof t) || t[0] == '0') return;
  const char *p = t;
  num_at(&p);
  s_num(o, num_at(&p), sizeof o);
  shared_write("n.", g_name, o);
}

/* `count`: `players` is how many others there are, `heroes` how many players for whom `- Active:` holds did something
 * in the last 7 days, `most` the highest it ever was and `was` that number before. */
static void heroes_count(void) {
  int bi = my_block();
  const char *cond = bi >= 0 ? prop(bi, "Active") : 0;
  char t[24];
  const char *p = t;
  long long n = 0, others = 0;
  card keep = g_tc;
  int dirty = g_tdirty;
  publish();
  roster_load();
  for (int i = 0; i < g_nroster; i++) {
    if (!s_eq(g_roster[i].name, g_name)) others++;
    if (g_now - card_get(&g_roster[i], "seen") > AWAY_MOVE) continue;
    target_set(&g_roster[i]);
    if (!cond || calc(cond)) n++;
  }
  g_tc = keep;
  g_tdirty = dirty;
  shared_read("most", "", t, sizeof t);
  long long was = num_at(&p);
  v_set("players", others); v_set("heroes", n); v_set("was", was); v_set("most", n > was ? n : was);
  if (n > was) { t[0] = 0; s_num(t, n, sizeof t); shared_write("most", "", t); }
}
/* `remember`: the player a line is about brought this one here, said once and for
 * all. `recall`: the lines are about that player now. `forget`: nobody. Kept
 * under `i.NAME`, so that beginning again does not ask or thank twice. */
static void patron(int which) {
  char t[40];
  static card c;
  int has = shared_read("i.", g_name, t, sizeof t);
  if (which == 0) { if (!has && g_tc.name[0] && !s_eq(g_tc.name, g_name)) { shared_write("i.", g_name, g_tc.name); v_set("got", 1); } else v_set("got", 0); }
  else if (which == 2) shared_write("i.", g_name, "-");
  else {
    int ok = has && card_read(t, &c);
    if (ok) target_set(&c);
    v_set("got", ok); v_set("asked", has);
  }
}
/* One more line under [key], the newest [keep] of them kept. */
static void ring_add(const char *key, const char *line, int keep) {
  if (!g_put) return;
  int n = g_get ? g_get(key, g_big, sizeof g_big - LINE_MAX - 2) : 0;
  if (n < 0) n = 0;
  g_big[n] = 0;
  if (n) s_cat(g_big, "\n", sizeof g_big);
  s_cat(g_big, line, sizeof g_big);
  int lines = 1;
  for (const char *p = g_big; *p; p++) if (*p == '\n') lines++;
  const char *from = g_big;
  while (lines > keep || s_len(from) > sizeof g_big - LINE_MAX - 8) {
    while (*from && *from != '\n') from++;
    if (!*from) break;
    from++;
    lines--;
  }
  g_put(key, from);
}
static void ring_show(const char *key, const char *lead, const char *none) {
  int n = g_get ? g_get(key, g_big, sizeof g_big - 1) : 0;
  char t[LINE_MAX];
  if (n <= 0) { if (none[0]) say(none); return; }
  g_big[n] = 0;
  for (char *p = g_big; *p;) {
    char *e = p;
    while (*e && *e != '\n') e++;
    char was = *e;
    *e = 0;
    s_cpy(t, lead, sizeof t);
    s_cat(t, p, sizeof t);
    if (g_view) show("row", p); else say_row(t, 0);
    p = was ? e + 1 : e;
  }
}
/* `note text`: a line in the book of the character, with its day; `## Book:` shows
 * the last twenty. A note left for another player (`tell note 20500|text`) names
 * the day it is about before a `|`. */
static void book_add(const char *text) {
  char k[40], t[LINE_MAX];
  const char *p = text;
  long long day = 0;
  if (!g_name[0]) return;
  while (is_digit(*p)) day = day * 10 + (*p++ - '0');
  if (*p == '|' && p > text) text = p + 1; else day = day_now();
  t[0] = 0;
  s_num(t, day, sizeof t); s_cat(t, "|", sizeof t); s_cat(t, skip(text), sizeof t);
  key2(k, sizeof k, "l.", g_name);
  ring_add(k, t, 20);
}
static void book_show(void) {
  char k[40], t[LINE_MAX];
  key2(k, sizeof k, "l.", g_name);
  int n = g_get && g_name[0] ? g_get(k, g_big, sizeof g_big - 1) : 0;
  if (n <= 0) { say(story_tr("story.nobook", "  Nothing is written here yet.")); return; }
  g_big[n] = 0;
  for (char *p = g_big; *p;) {
    char *e = p;
    long long day = 0;
    while (*e && *e != '\n') e++;
    char was = *e;
    *e = 0;
    while (is_digit(*p)) day = day * 10 + (*p++ - '0');
    if (*p == '|') p++;
    long long ago = day_now() - day;
    s_cpy(t, "  ", sizeof t);
    if (ago <= 0) s_cat(t, story_tr("story.today", "Today"), sizeof t);
    else if (ago == 1) s_cat(t, story_tr("story.yesterday", "Yesterday"), sizeof t);
    else { s_num(t, ago, sizeof t); s_cat(t, " ", sizeof t); s_cat(t, story_tr("story.daysago", "days ago"), sizeof t); }
    s_cat(t, ": ", sizeof t); s_cat(t, p, sizeof t);
    if (g_view) show("row", t + 2); else say_row(t, 0);
    p = was ? e + 1 : e;
  }
}
/* The players, the best first, each as the `- List:` line of `# Players` says. */
static void players_show(void) {
  int bi = my_block();
  const char *line = bi >= 0 ? prop(bi, "List") : 0, *rank = bi >= 0 ? prop(bi, "Rank") : 0;
  const char *cond = bi >= 0 ? prop(bi, "If") : 0;
  long long top = bi >= 0 ? prop_num(bi, "Top") : 0;
  int shown = 0;
  static long long score[ROSTER_MAX];
  static int done[ROSTER_MAX];
  char t[LINE_MAX];
  if (!line) return;
  publish();                      /* the one who reads is on the roll too, as they are now */
  roster_load();
  for (int i = 0; i < g_nroster; i++) {
    target_set(&g_roster[i]);
    score[i] = rank ? calc(rank) : 0;
    done[i] = cond && !calc(cond);
    if (!done[i]) shown++;
  }
  for (int k = 0; k < shown; k++) {
    int best = -1;
    for (int i = 0; i < g_nroster; i++) if (!done[i] && (best < 0 || score[i] > score[best])) best = i;
    done[best] = 1;
    /* Below the `Top` only the one who reads, with their own place. */
    if (top > 0 && k >= top && !s_eq(g_roster[best].name, g_name)) continue;
    target_set(&g_roster[best]);
    v_set("place", k + 1);
    s_cpy(t, "  ", sizeof t);
    fmt(t + 2, sizeof t - 2, line);
    int me = s_eq(g_roster[best].name, g_name);
    if (g_view) show(me ? "myrow" : "row", t + 2); else say_row(t, me ? YELLOW : 0);
  }
  if (g_nroster && !shown) say(story_tr("story.noplace", "  Nobody is on the board yet."));
  if (!g_nroster) say(story_tr("story.nobody", "  Nobody else has come yet."));
}
/* What others left for this character while it was away: statements, run now. */
static int exec(const char *s);
static void inbox_run(void) {
  char k[40];
  static char mail[4200];
  static card me;
  if (!g_get || !g_put || !g_name[0]) return;
  sales_check();
  if (g_relic >= 0) relic_check(card_read(g_name, &me) ? g_now - card_get(&me, "seen") : 0);
  key2(k, sizeof k, "m.", g_name);
  int n = g_get(k, mail, sizeof mail - 1);
  if (n <= 0) { hall_check(); return; }
  mail[n] = 0;
  g_put(k, "");
  if (g_view) show("line", story_tr("story.foryou", "News for you:")); else say_in(story_tr("story.foryou", "News for you:"), YELLOW);
  for (char *p = mail; *p;) {
    char *e = p;
    while (*e && *e != '\n') e++;
    char was = *e;
    *e = 0;
    exec(p);
    p = was ? e + 1 : e;
  }
  say("");
  hall_check();
}

enum { X_OK, X_STOP, X_GO, X_END };
static void renew(const char *keep);
static char g_go[ID_MAX];
static int g_endk;

/* A thing by chance: of this `Kind` and for this level, best one that suits the
 * character now, and none that is in the bag already. */
static int thing_pick(const char *kind) {
  long long lv = v_get("Level");
  for (int wide = 0; wide < 2; wide++) {
    int n = 0, got = -1;
    for (int i = 0; i < g_nb; i++) {
      const char *k = g_bl[i].kind == 'T' ? prop(i, "Kind") : 0;
      long long l = k ? prop_num(i, "Level") : 0;
      if (!k || !word(kind, k) || l > lv || (!wide && l + 4 < lv) || bag_at(i) >= 0) continue;
      n++;
      if (!g_rnd || g_rnd((unsigned)n) == 0) got = i;
    }
    if (got >= 0) return got;
  }
  return -1;
}
static void chest_out(int at) {
  for (int i = at; i + 1 < CHEST; i++) g_chest[i] = g_chest[i + 1];
  g_chest[CHEST - 1] = -1;
}
/* Item [ii] on, in place of the one of its type, which goes into the chest. */
static void wear(int ii) {
  const char *type = prop(ii, "Type");
  int slot = -1;
  for (int k = 0; k < SLOTS; k++) {
    const char *t = g_slot[k] >= 0 ? prop(g_slot[k], "Type") : 0;
    if (type && t && s_eq(t, type)) slot = k;
  }
  for (int k = 0; k < SLOTS && slot < 0; k++) if (g_slot[k] < 0) slot = k;
  if (slot < 0) return;
  if (g_slot[slot] >= 0) { relic_works(g_slot[slot], 0); if (chest_count() < CHEST) g_chest[chest_count()] = g_slot[slot]; }
  g_slot[slot] = ii;
  relic_works(ii, 1);
}
static void thing_got(int ti, int slot) {
  thing_is(ti, slot);
  v_set("got", ti >= 0);
}
/* Into the bag, or kept in the hand when it is full. 1: it is in the bag. */
static int thing_take(int ti) {
  int in = bag_add(ti);
  if (!in) g_left = ti;
  thing_got(ti, in ? bag_count() - 1 : -1);
  return in;
}
/* `find rare`, `gain goat-bell`, `lose goat-bell`, `throw`, `steal`, `hand`,
 * `hold`: things come and go. Each leaves `got` (1 when there was one) and what
 * {I.Name} is. 0 when [s] is none of these; else [s] is behind it. */
static int thing_word(const char **s) {
  static const char *const w[] = {"find", "gain", "lose", "throw", "steal", "hand", "hold", "store", "fetch", "empty", "claim", "offer", "buy", "back", "scrap"};
  int which = -1, ti = -1;
  for (int i = 0; i < 15; i++) if (word(*s, w[i]) && *skip(*s + s_len(w[i])) != '=') which = i;
  if (which < 0) return 0;
  const char *p = skip(*s + s_len(w[which]));
  char id[ID_MAX];
  unsigned n = 0;
  while (*p && *p != ';' && *p != ' ' && n + 1 < sizeof id) id[n++] = *p++;
  id[n] = 0;
  while (*p && *p != ';') p++;
  *s = p;
  if (which == 0) {
    char t[LINE_MAX], g[160];
    ti = thing_pick(id);
    if (ti < 0) { thing_got(-1, -1); return 1; }
    int in = thing_take(ti);
    gives(g, sizeof g, ti);
    s_cpy(t, story_tr("story.find", "You find something"), sizeof t);
    s_cat(t, ": ", sizeof t); s_cat(t, b_name(ti), sizeof t);
    s_cat(t, " (", sizeof t); s_cat(t, g, sizeof t); s_cat(t, ").", sizeof t);
    if (g_view) show("good", t); else say_in(t, YELLOW);
    if (prop(ti, "Story")) say_prose(prop(ti, "Story"));
    say(in ? story_tr("story.inbag", "It is in your bag now, and it works.")
           : story_tr("story.bagfull", "But your bag is full. Choose what you leave behind."));
  } else if (which == 1) {
    ti = b_find('T', id);
    if (ti >= 0) thing_take(ti); else thing_got(-1, -1);
  } else if (which == 2) {
    int at = b_find('T', id);
    at = at >= 0 ? bag_at(at) : -1;
    ti = at >= 0 ? g_bag[at] : -1;
    if (at >= 0) bag_drop(at);
    thing_got(ti, -1);
  } else if (which == 3) {
    /* The one a choice was about; without one, what waits in the hand. What
     * waited takes its place. */
    int was = g_it, at = g_itat;
    if (at >= 0 && at < BAG && g_bag[at] == was) {
      bag_drop(at);
      if (g_left >= 0) { bag_add(g_left); g_left = -1; }
    } else g_left = -1;
    thing_got(was, -1);
  } else if (which == 4) {
    ti = bag_steal();
    if (ti >= 0) thing_take(ti); else thing_got(-1, -1);
  } else if (which == 14 && g_itat >= WORN && g_itat < WORN + SLOTS) {
    /* `scrap` of what is worn: it is taken off, and what it gave is gone. */
    int at = g_itat - WORN;
    ti = g_it >= 0 && g_slot[at] == g_it ? g_it : -1;
    if (ti >= 0) { relic_works(ti, 0); g_slot[at] = -1; }
    thing_got(ti, -1);
  } else if (which == 11 || which == 14) {
    /* Out of the chest: for sale at `Want` gold, or gone (`scrap`). */
    int at = g_itat - IN_CHEST, no = -1;
    for (int i = SALES - 1; i >= 0; i--) if (!g_sale[i][0]) no = i;
    ti = at >= 0 && at < CHEST && g_chest[at] == g_it && (which == 14 || (no >= 0 && g_drop && v_get("Want") > 0 && !is_bound(g_it))) ? g_it : -1;
    if (ti >= 0) {
      chest_out(at);
      if (which == 11) {
        s_cpy(g_sale[no], g_name, sizeof g_sale[no]);
        s_cat(g_sale[no], "-", sizeof g_sale[no]);
        s_num(g_sale[no], ++g_saleno, sizeof g_sale[no]);
        offer_write(g_sale[no], ti, v_get("Want"), 0);
        market_add(g_sale[no]);
      }
    }
    thing_got(ti, -1);
  } else if (which == 12 || which == 13) {
    /* `buy`: the offer a choice was about, for its price, into the bag or the
     * chest. `back`: one's own is taken out of the market. */
    offer o = g_off;
    int buy = which == 12, inbag, room;
    ti = g_itat >= OFFER ? o.ti : -1;
    inbag = buy && ti >= 0 && g_bl[ti].kind == 'T' && bag_count() < BAG;
    room = inbag || ((v_get("Chest") || !buy) && v_get("Owe") <= 0 && chest_count() < CHEST);
    if (ti < 0 || !room || (buy ? s_eq(o.who, g_name) || v_get("Gold") < o.price : !s_eq(o.who, g_name))) ti = -1;
    if (ti >= 0 && !shared_drop("o.", o.id)) ti = -1;       /* somebody was faster */
    if (ti >= 0) {
      if (inbag) bag_add(ti); else g_chest[chest_count()] = ti;
      if (buy) {
        char t[120];
        long long gets = o.price - o.price / 10;
        v_set("Gold", v_get("Gold") - o.price);
        t[0] = 0;
        s_num(t, gets > 0 ? gets : 1, sizeof t);
        s_cat(t, " ", sizeof t); s_cat(t, g_name, sizeof t);
        s_cat(t, " ", sizeof t); s_cat(t, g_bl[ti].id, sizeof t);
        shared_write("c.", o.id, t);
        static card c;
        target_flush();
        if (!o.yard && card_read(o.who, &c)) target_set(&c); else g_tc.name[0] = 0;
      } else for (int i = 0; i < SALES; i++) if (s_eq(g_sale[i], o.id)) g_sale[i][0] = 0;
    }
    thing_got(ti, -1);
    v_set("inbag", inbag);
  } else if (which == 10) {
    /* The relic a choice was about, if it can still be had. */
    ti = g_it >= 0 && is_relic(g_it) && g_relic < 0 && g_put && relic_open(g_it) ? g_it : -1;
    if (ti >= 0) {
      char k[60], who[40];
      static card c;
      target_flush();
      g_tc.name[0] = 0;
      if (relic_holder(ti, who, sizeof who) && card_read(who, &c)) target_set(&c);
      key2(k, sizeof k, "w.", g_bl[ti].id);
      g_put(k, g_name);
      g_relic = ti;
      relic_works(ti, 1);
    }
    thing_got(ti, -1);
  } else if (which == 7) {
    /* Out of the bag into the chest: the one a choice was about. */
    /* or the one that found no room in it (`hold` makes it the one). */
    int at = g_itat, n = chest_count();
    ti = at >= 0 && at < BAG && g_bag[at] == g_it && n < CHEST ? g_it : -1;
    if (at < 0 && g_it >= 0 && g_it == g_left && n < CHEST) {
      ti = g_chest[n] = g_left;
      g_left = -1;
    } else if (ti >= 0) {
      bag_drop(at);
      g_chest[n] = ti;
      if (g_left >= 0) { bag_add(g_left); g_left = -1; }
    }
    thing_got(ti, -1);
  } else if (which == 8) {
    int at = g_itat - IN_CHEST;
    ti = at >= 0 && at < CHEST && g_chest[at] == g_it && (g_bl[g_it].kind == 'I' || bag_count() < BAG) ? g_it : -1;
    /* A weapon or an armour is worn at once, and the old one lies down here. */
    if (ti >= 0) { chest_out(at); if (g_bl[ti].kind == 'T') bag_add(ti); else wear(ti); }
    thing_got(ti, -1);
  } else if (which == 9) {
    for (int i = 0; i < CHEST; i++) g_chest[i] = -1;
    v_set("got", 1);
  } else if (which == 6) {
    thing_got(g_left, -1);               /* what waits is what the lines are about */
  } else {
    int free[BAG], c = 0;
    for (int i = 0; i < BAG; i++) if (g_bag[i] >= 0 && !is_bound(g_bag[i])) free[c++] = i;
    int at = c ? free[g_rnd ? (int)g_rnd((unsigned)c) : 0] : -1;
    ti = at >= 0 ? g_bag[at] : -1;
    if (at >= 0) bag_drop(at);
    thing_got(ti, -1);
  }
  return 1;
}

/* `renew A, B`: everything the character has and is goes: values, what is worn,
 * the bag, the chest, a relic (back to the mountain), boons. Only the values
 * named and the day stay, and what `# Player` gives a new character. */
static void renew(const char *keep) {
  static var kept[48];
  int n = 0;
  s_cpy(kept[n].name, "Day", sizeof kept[0].name);
  kept[n++].v = v_get("Day");
  while (*keep && n < 48) {
    unsigned k = 0;
    keep = skip(keep);
    while (is_id(*keep) && k + 1 < sizeof kept[0].name) kept[n].name[k++] = *keep++;
    kept[n].name[k] = 0;
    if (k) { kept[n].v = v_get(kept[n].name); n++; }
    while (*keep && *keep != ',') keep++;
    if (*keep) keep++;
  }
  if (g_relic >= 0 && g_put) {
    char k[60];
    key2(k, sizeof k, "w.", g_bl[g_relic].id);
    g_put(k, "");
  }
  g_relic = -1;
  g_nboon = 0;
  g_nvar = 0;
  for (int k = 0; k < SLOTS; k++) g_slot[k] = -1;
  for (int k = 0; k < BAG; k++) { g_bag[k] = -1; g_works[k] = 0; }
  for (int k = 0; k < CHEST; k++) g_chest[k] = -1;
  g_left = -1;
  thing_is(-1, -1);
  for (int i = 0; i < g_nb; i++) {
    if (g_bl[i].kind != 'P') continue;
    int at = 0; char key[24]; long long v;
    while (each_num(i, &at, key, sizeof key, &v)) v_set(key, v);
  }
  for (int i = 0; i < n; i++) v_set(kept[i].name, kept[i].v);
}

/* `Gold += 5; if Gold > 100: Gold = 100`: sets numbers, says a line, goes to a
 * scene, ends a fight. Nothing else exists. */
static int exec(const char *s) {
  for (int guard = 0; guard < 40; guard++) {
    s = skip(s);
    if (!*s) return X_OK;
    if (word(s, "if")) {
      ep = s + 2; e_depth = 0;
      long long c = e_or();
      ep = skip(ep);
      if (*ep != ':' || !c) return X_OK;
      s = ep + 1;
      continue;
    }
    if (word(s, "say")) { s += 3; say_toned(*s == ' ' ? skip(s) : s); return X_OK; }
    if (word(s, "pair")) { char t[LINE_MAX] = "  "; fmt(t + 2, sizeof t - 2, skip(s + 4)); say(t); return X_OK; }
    /* `news text`: a line everybody reads. `tell statements`: left for the
     * player the line is about, and run for them when they come back. */
    if (word(s, "news")) { char t[LINE_MAX]; fmt(t, sizeof t, skip(s + 4)); ring_add("news", t, 24); return X_OK; }
    if (word(s, "tell")) {
      char t[LINE_MAX], k[40];
      if (!g_tc.name[0]) return X_OK;
      fmt(t, sizeof t, skip(s + 4));
      key2(k, sizeof k, "m.", g_tc.name);
      ring_add(k, t, 30);
      return X_OK;
    }
    /* `letter text`: a private message to that player, in the name of this one. */
    if (word(s, "letter")) { char t[LINE_MAX]; fmt(t, sizeof t, skip(s + 6)); auto_letter(t, 0); return X_OK; }
    int who = word(s, "remember") ? 0 : word(s, "recall") ? 1 : word(s, "forget") ? 2 : word(s, "count") ? 3 : -1;
    if (who >= 0) {
      if (who == 3) heroes_count(); else patron(who);
      while (*s && *s != ';') s++;
      if (!*s) return X_OK;
      s++;
      continue;
    }
    /* `frame`, `pause 2.5`, `pause 2.5 again`: a terminal takes its time
     * (story_pauser). A screen has its own ways to move. */
    if (word(s, "frame")) { if (g_wait && !g_view) g_wait(0, 0); return X_OK; }
    if (word(s, "pause")) {
      int ms = 0, unit = 1000;
      for (s = skip(s + 5); *s >= '0' && *s <= '9' && ms < 100000; s++) ms = ms * 10 + (*s - '0') * 1000;
      if (*s == '.') for (s++; *s >= '0' && *s <= '9'; s++) { unit /= 10; ms += (*s - '0') * unit; }
      if (g_wait && !g_view && ms > 0) g_wait(ms, word(skip(s), "again"));
      return X_OK;
    }
    /* `boon Attack 7 FORMULA`: stronger for seven days. `unboon`: all of them end now. */
    if (word(s, "boon")) {
      char name[24];
      unsigned k = 0;
      long long days = 0;
      for (s = skip(s + 4); is_id(*s); s++) if (k + 1 < sizeof name) name[k++] = *s;
      name[k] = 0;
      for (s = skip(s); is_digit(*s); s++) days = days * 10 + (*s - '0');
      ep = s; e_depth = 0;
      long long amt = e_or();
      boon_add(name, days, amt);
      s = skip(ep);
      if (*s != ';') return X_OK;
      s++;
      continue;
    }
    if (word(s, "unboon")) { while (g_nboon) boon_out(0); return X_OK; }
    /* `meet`: the player a line is about was faced today (`T.Met`). */
    if (word(s, "meet") && *skip(s + 4) != '=') {
      meet(g_tc.name);
      card_set(&g_tc, "Met", 1);
      s = skip(s + 4);
      if (*s != ';') return X_OK;
      s++;
      continue;
    }
    /* `mark 1`: something was done today (`## Year:`). `mark 1, 5`: on each of the last 5 days. */
    if (word(s, "mark") && *skip(s + 4) != '=') {
      long long days = 1, n;
      ep = s + 4; e_depth = 0;
      n = e_or();
      ep = skip(ep);
      if (*ep == ',') { ep++; days = e_or(); }
      year_mark(n, days);
      s = skip(ep);
      if (*s != ';') return X_OK;
      s++;
      continue;
    }
    if (word(s, "note")) { char t[LINE_MAX]; fmt(t, sizeof t, skip(s + 4)); book_add(t); return X_OK; }
    /* `renew Stars, Days`: a new character that keeps only the values named. */
    if (word(s, "renew")) { renew(skip(s + 5)); return X_OK; }
    /* `write`: a line to the player this is about. */
    if (word(s, "write")) { if (g_mail) s_cpy(g_to, g_tc.name, sizeof g_to); return X_OK; }
    if (word(s, "stop")) return X_STOP;
    if (word(s, "drop")) { drop_all(); return X_OK; }
    /* `unarm`: the weapons and armour kept in the chest are gone. */
    if (word(s, "unarm")) {
      for (int k = CHEST - 1; k >= 0; k--) if (g_chest[k] >= 0 && g_bl[g_chest[k]].kind == 'I') chest_out(k);
      return X_OK;
    }
    if (word(s, "go")) { return target(s + 2, g_go) == 'S' ? X_GO : X_OK; }
    if (word(s, "end")) {
      s = skip(s + 3);
      g_endk = word(s, "win") ? 1 : word(s, "lose") ? 2 : 3;
      return X_END;
    }
    if (thing_word(&s)) { if (*s != ';') return X_OK; s++; continue; }
    if (!is_alpha(*s)) return X_OK;
    const char *n = s;
    while (is_id(*s)) s++;
    unsigned len = (unsigned)(s - n);
    s = skip(s);
    char op = *s;
    if (op != '=') { if (!op || s[1] != '=') return X_OK; s++; }
    s++;
    ep = s; e_depth = 0;
    long long r = e_or();
    var *v = v_at(n, len, 1);
    if (v) v->v = op == '=' ? r : op == '+' ? v->v + r : op == '-' ? v->v - r : op == '*' ? v->v * r
                 : op == '/' ? (r ? v->v / r : 0) : v->v;
    s = skip(ep);
    if (*s != ';') return X_OK;
    s++;
  }
  return X_OK;
}

/* ---- a choice line ---- */

typedef struct {
  char label[200], id[ID_MAX], cond[240], doo[320];
  char win[ID_MAX], lose[ID_MAX], flee[ID_MAX];
  char kind;
} choice;

static const char *find(const char *s, const char *what) {
  for (; *s; s++) if (s_pre(s, what)) return s;
  return 0;
}
static void cut(char *d, unsigned cap, const char *a, const char *b) {
  unsigned n = 0;
  while (a < b && n + 1 < cap) d[n++] = *a++;
  while (n && (d[n - 1] == ' ' || d[n - 1] == '\t')) n--;
  d[n] = 0;
}

/* `[Label](#scene-x) if Gold > 5 do Gold -= 5 -> win:#scene-a; lose:#scene-b` */
static int parse_choice(const char *l, choice *c) {
  l = skip(l);
  if (*l == '-') l = skip(l + 1 + (l[1] == '<'));       /* `-<` is the way back */
  if (*l != '[') return 0;
  const char *m = find(l, "](");
  if (!m) return 0;
  cut(c->label, sizeof c->label, l + 1, m);
  c->kind = target(m + 2, c->id);
  const char *r = m + 2;
  while (*r && *r != ')') r++;
  if (!*r || !c->kind) return 0;
  r++;
  const char *end = r + s_len(r);
  c->win[0] = c->lose[0] = c->flee[0] = c->cond[0] = c->doo[0] = 0;
  const char *arrow = find(r, "->");
  if (arrow) {
    for (const char *p = arrow + 2; *p;) {
      p = skip(p);
      char *to = word(p, "win") ? c->win : word(p, "lose") ? c->lose : word(p, "flee") ? c->flee : 0;
      while (*p && *p != ':' && *p != ';') p++;
      if (*p == ':' && to) target(p + 1, to);
      while (*p && *p != ';') p++;
      if (*p == ';') p++;
    }
    end = arrow;
  }
  r = skip(r);
  const char *doo = word(r, "do") ? r : find(r, " do ");
  if (doo && doo < end) {
    const char *d = skip(doo);
    cut(c->doo, sizeof c->doo, d + 2, end);
    end = doo;
  }
  if (word(r, "if")) cut(c->cond, sizeof c->cond, r + 2, end);
  return 1;
}

/* ---- loading ---- */

static int fail(int line, const char *why, const char *what) {
  s_cpy(g_err, why, sizeof g_err);
  s_cat(g_err, what, sizeof g_err);
  return line + 1;
}

int story_load(const char *text) {
  unsigned n = 0;
  g_nl = g_nb = 0;
  g_title = g_about = g_start = g_home = "";
  g_err[0] = 0;
  g_scene = g_fight = g_from = -1;
  g_nvar = g_ntmp = g_nbv = g_over = g_nch = g_norestart = 0;
  g_ask = g_asked = 0;
  g_turns = 0;
  for (int i = 0; i < 12; i++) { g_seen[i].name[0] = 0; g_seen[i].at = -100; }
  unsigned lines = 1, parts = 0;
  while (text[n] && n + 1 < SRC_MAX) {
    if (text[n] == '\n') { lines++; if (text[n + 1] == '#' && text[n + 2] == ' ') parts++; }
    n++;
  }
  if (text[0] == '#') parts++;
  free(g_src); free(g_ln); free(g_bl); free(g_ix);
  g_src = 0; g_ln = 0; g_bl = 0; g_ix = 0; g_nix = 0;
  g_my = -1; g_star = g_harder = 0;
  if (text[n]) return fail(0, "the script is too long", "");
  if (lines > LINES_MAX) return fail(LINES_MAX - 1, "the script has too many lines", "");
  g_nix = parts * 2 + 1;
  g_src = malloc(n + 1);
  g_ln = malloc((lines + 1) * sizeof *g_ln);
  g_bl = malloc((parts + 1) * sizeof *g_bl);
  g_ix = calloc(g_nix, sizeof *g_ix);
  if (!g_src || !g_ln || !g_bl || !g_ix) { g_nix = 0; return fail(0, "there is no room for a script this long", ""); }
  for (unsigned i = 0; i < n; i++) g_src[i] = text[i];
  g_src[n] = 0;
  for (char *p = g_src; *p;) {
    char *e = p;
    while (*e && *e != '\n') e++;
    char *next = *e ? e + 1 : e;
    while (e > p && (e[-1] == ' ' || e[-1] == '\r' || e[-1] == '\t')) e--;
    *e = 0;
    g_ln[g_nl++] = p;
    p = next;
  }
  int art = 0;
  for (int i = 0; i < g_nl; i++) {
    char *l = g_ln[i];
    if (s_pre(l, "```")) { art = !art; continue; }
    if (art || l[0] != '#' || l[1] != ' ') continue;
    if (g_nb) g_bl[g_nb - 1].b = i;
    l = (char *)skip(l + 2);
    char *v = l;
    while (*v && *v != ':') v++;
    const char *id = "";
    if (*v) { *v = 0; id = skip(v + 1); }
    char kind = s_eq(l, "Scene") ? 'S' : s_eq(l, "Item") ? 'I' : s_eq(l, "Opponent") ? 'O'
              : s_eq(l, "Action") ? 'A' : s_eq(l, "Player") ? 'P' : s_eq(l, "Daily") ? 'D'
              : s_eq(l, "Thing") ? 'T' : s_eq(l, "Art") ? 'R' : s_eq(l, "Players") ? 'L' : s_eq(l, "Screen") ? 'V' : s_eq(l, "Sheet") ? 'M' : s_eq(l, "Hall") ? 'H' : '?';
    if (s_eq(l, "Title")) g_title = id;
    else if (s_eq(l, "About")) g_about = id;
    else if (s_eq(l, "Start")) g_start = id;
    else if (s_eq(l, "Home")) g_home = id;
    else if (s_eq(l, "Restart")) g_norestart = word(id, "no");
    if (kind != '?' && kind != 'P' && kind != 'D' && b_find(kind, id) >= 0) return fail(i, "this name is used twice: ", id);
    g_bl[g_nb].kind = kind;
    g_bl[g_nb].id = id;
    g_bl[g_nb].a = i + 1;
    g_bl[g_nb].b = g_nl;
    b_index(g_nb);
    g_nb++;
  }
  g_my = -1;
  for (int i = 0; i < g_nb && g_my < 0; i++) if (g_bl[i].kind == 'L') g_my = i;
  g_star = g_my >= 0 ? prop(g_my, "Star") : 0;
  g_harder = g_my >= 0 ? prop(g_my, "Harder") : 0;
  int first = -1;
  for (int i = 0; i < g_nb && first < 0; i++) if (g_bl[i].kind == 'S') first = i;
  if (first < 0) return fail(0, "the script has no scene", "");
  if (!g_start[0]) g_start = g_bl[first].id;
  if (b_find('S', g_start) < 0) return fail(0, "the first scene does not exist: ", g_start);
  /* Every place a line leads to exists, said now and not in the middle of a game. */
  for (int bi = 0; bi < g_nb; bi++) {
    if (g_bl[bi].kind != 'S') continue;
    int mode = 0, asks = 0, picks = 0;
    art = 0;
    for (int i = g_bl[bi].a; i < g_bl[bi].b; i++) {
      const char *l = g_ln[i];
      if (s_pre(l, "```")) { art = !art; continue; }
      if (art) continue;
      if (s_pre(l, "## ")) {
        mode = s_pre(l + 3, "Choice") ? 1 : s_pre(l + 3, "Random") ? 2 : s_pre(l + 3, "Fight") ? 4 :
               s_pre(l + 3, "Attack") ? 5 : s_pre(l + 3, "Ask:") ? 6 : s_pre(l + 3, "Bag") ? 8 : s_pre(l + 3, "Chest") ? 9 : s_pre(l + 3, "Write") ? 10 : s_pre(l + 3, "Take") ? 11 : s_pre(l + 3, "Offers") ? 12 :
               s_pre(l + 3, "Mine") ? 13 : s_pre(l + 3, "Player:") ? 14 : s_pre(l + 3, "Answer") ? 15 : s_pre(l + 3, "Worn") ? 16 : s_pre(l + 3, "Mailbox") ? 17 : 0;
        if (mode == 1 || mode == 5 || mode >= 8) picks = 1;
        if (mode == 6) {
          const char *a = skip(l + 7);
          asks++;
          if (!(*a >= 'A' && *a <= 'Z') || !find(a, " to ")) return fail(i, "an ask reads ## Ask: Guess 1 to 100, not: ", l);
        }
        if (asks > 1 || (asks && picks)) return fail(i, "a scene asks one number or offers choices, not both: ", g_bl[bi].id);
        continue;
      }
      if (l[0] != '-' || !mode) continue;
      const char *at = find(l, "[");
      static choice c;
      if (!at || !parse_choice(at, &c)) return fail(i, "this line is not a choice: ", l);
      if (mode == 2 && c.kind != 'S') return fail(i, "a random line leads to a scene: ", l);
      if (mode == 6 && c.kind != 'S') return fail(i, "an ask line leads to a scene: ", l);
      if (mode == 4 && c.kind != 'O' && c.kind != 'F') return fail(i, "a fight line leads to an opponent: ", l);
      if (mode == 5 && c.kind != 'O') return fail(i, "an attack line leads to an opponent: ", l);
      if ((mode == 10 || mode == 15 || mode == 17) && c.kind != 'S') return fail(i, "a write line leads to a scene: ", l);
      if (c.kind == 'F') {
        int any = 0;
        for (int k = 0; k < g_nb; k++) {
          const char *g = g_bl[k].kind == 'O' ? prop(k, "Group") : 0;
          if (g && s_eq(g, c.id)) any = 1;
        }
        if (!any) return fail(i, "no opponent is in the group: ", c.id);
      } else if (c.kind != 'E' && b_find(c.kind, c.id) < 0) return fail(i, "this does not exist: ", c.id);
      const char *to[3] = {c.win, c.lose, c.flee};
      for (int k = 0; k < 3; k++)
        if (to[k][0] && b_find('S', to[k]) < 0) return fail(i, "this scene does not exist: ", to[k]);
    }
  }
  return 0;
}

/* ---- playing ---- */

/* In a terminal one key is one choice. With more than nine of them the keys 1
 * to 8 are a part of the list and 9 shows the next part. */
enum { PART = 8, KEY_MORE = 9 };
static int parts(void) { return g_view || g_nch <= 9 ? 1 : (g_nch + PART - 1) / PART; }
/* The choice behind [key], or -1. */
static int choice_of(int key) {
  if (parts() == 1) return key >= 1 && key <= g_nch ? key - 1 : -1;
  int i = g_more * PART + key - 1;
  return key >= 1 && key <= PART && i < g_nch ? i : -1;
}
int story_keys(char *out, unsigned cap) {
  int n = 0;
  if (!g_over && !story_asking())
    for (int k = 1; k <= 9 && (unsigned)n + 1 < cap; k++)
      if (choice_of(k) >= 0 || (k == KEY_MORE && parts() > 1)) out[n++] = (char)('0' + k);
  out[n] = 0;
  return n;
}
int story_talks(void) { return !g_over && g_fight < 0 && g_talk && g_put; }
/* The character is looked at in a menu, not in the middle of a fight. */
int story_shows(void) { return !g_over && g_fight < 0 && !g_norestart; }

/* Everything a key does here stands in the menu: the choices by number, what
 * a letter does, and 0 where the way out is not among them. */
static int back_at(void);
static void show_choices(void) {
  char t[LINE_MAX];
  static choice c;
  static const char keys[] = "123456789tx0";
  if (!g_view) say("");
  for (int at = 0; at < (g_view ? g_nch : (int)sizeof keys - 1); at++) {
    int key = at + 1, extra = !g_view && at >= 9 ? keys[at] : 0;
    int i = g_view ? at : extra ? (extra == '0' ? back_at() - 1 : -1) : choice_of(key);
    int next = !g_view && !extra && key == KEY_MORE && parts() > 1;
    if (i < 0 && !next && !extra) continue;
    if (extra == '0' && i >= 0 && (parts() == 1 || (i >= g_more * PART && i < (g_more + 1) * PART))) continue;
    if (extra == 't' && !story_talks()) continue;
    /* A moment that wants an answer (no way back, not at home) offers no more. */
    if (extra == 'x' && (!story_shows() || !(back_at() || story_home()))) continue;
    t[0] = 0;
    s_cat(t, "  ", sizeof t);
    if (extra) { char one[2] = {(char)extra, 0}; s_cat(t, one, sizeof t); }
    else s_num(t, key, sizeof t);
    s_cat(t, ". ", sizeof t);
    unsigned l = s_len(t);
    if (extra && i < 0) {
      s_cat(t, extra == 't' ? story_tr("story.talk", "Say something to the others") :
               extra == 'x' ? story_tr("story.me", "Look at your character") : story_tr("story.leave", "Leave the game"), sizeof t);
    } else if (next) {
      s_cat(t, g_more + 1 < parts() ? story_tr("story.more", "More choices") : story_tr("story.first", "Back to the first choices"), sizeof t);
    } else if (g_fight >= 0) {
      const char *lab = prop(g_act[i], "Label");
      fmt(t + l, sizeof t - l, lab ? lab : g_bl[g_act[i]].id);
    } else if (parse_choice(g_ch[i], &c)) {
      if (g_who[i] >= 0) target_set(&g_roster[g_who[i]]);
      if (g_thing[i] >= 0) thing_is(thing_at(g_thing[i]), g_thing[i]);
      fmt(t + l, sizeof t - l, c.label);
    }
    if (g_view) {
      if (i >= 0 && g_thing[i] == -4) {
        static char words[200];
        words[0] = 0;
        g_last_said(g_roster[g_who[i]].name, words, sizeof words);
        s_cat(t, ": ", sizeof t); s_cat(t, words, sizeof t);
      }
      show("choice", t + l);
      continue;
    }
    if (!extra && !next && i >= 0 && g_thing[i] == -4) {
      /* The player and what was said last: one line, and never a second one. */
      static char words[200];
      words[0] = 0;
      g_last_said(g_roster[g_who[i]].name, words, sizeof words);
      unsigned name = s_len(t);
      s_cat(t, ": ", sizeof t); s_cat(t, words, sizeof t);
      line_cut(t, cols());
      g_hl = 0;
      for (const char *p = t; *p; p++) if (!more_of(*p)) hue(p < t + l ? YELLOW : p < t + name ? 0 : GREY);
      say_hued(t);
      continue;
    }
    if (!g_ink) { say_folded(t, (int)l, 0); continue; }
    /* The number, what it is, and a word more about it. */
    int more = 0, quoted = t[l] == '"';
    g_hl = 0;
    for (const char *p = t; *p; p++) {
      if (p > t + l && ((*p == '(' && p[-1] == ' ') || (*p == ' ' && p[-1] == '.' && p > t + l + 1 && !quoted))) more = 1;
      if (!more_of(*p)) hue(p < t + l ? YELLOW : more ? GREY : 0);
    }
    say_folded(t, (int)l, 1);
  }
  view_top();
}

/* `## Ask: Guess 1 to 100`: the words of its line, and a number is waited for. */
static void ask_range(long long *lo, long long *hi) {
  const char *a = g_ask;
  while (is_id(*a)) a++;
  *lo = *hi = calc(a);
  ep = skip(ep);
  if (word(ep, "to")) *hi = calc(ep + 2);
}
static void ask_show(void) {
  static choice c;
  if (g_view) {
    char t[LINE_MAX], w[LINE_MAX];
    long long lo, hi;
    if (!parse_choice(g_asked, &c)) return;
    ask_range(&lo, &hi);
    t[0] = 0;
    s_num(t, lo, sizeof t);
    s_cat(t, "|", sizeof t);
    s_num(t, hi, sizeof t);
    s_cat(t, "|", sizeof t);
    fmt(w, sizeof w, c.label);
    s_cat(t, w, sizeof t);
    show("ask", t);
    view_top();
    return;
  }
  say("");
  if (parse_choice(g_asked, &c)) { char t[LINE_MAX]; fmt(t, sizeof t, c.label); say_in(t, YELLOW); }
}

static void ended(void) {
  g_over = 1;
  g_nch = 0;
  if (g_view) { show("end", story_tr("story.end", "THE END")); view_top(); return; }
  say("");
  say(story_tr("story.end", "THE END"));
}

/* Enter [si] ([act]: its Do and Random lines run) or only show it again. */
static void fight_start(int oi, const choice *c);
static int pick(const char *g);

/* In a terminal the lines of a paragraph run together and are broken where
 * the terminal ends, however the writer broke them. */
static char g_par[1800];
static void par_end(void) { if (g_par[0]) { say_prose(g_par); g_par[0] = 0; } }
static void par_line(const char *s) {
  char t[LINE_MAX];
  int free = *s == '+' || *s == '-' || *s == '|' || !*skip(s) || (s[0] == ' ' && s[1] == ' ');
  if (g_view || free) { par_end(); say_toned(s); return; }
  fmt(t, sizeof t, *s == ' ' ? s + 1 : s);
  if (s_len(g_par) + s_len(t) + 2 > sizeof g_par) par_end();
  if (g_par[0]) s_cat(g_par, " ", sizeof g_par);
  s_cat(g_par, t, sizeof g_par);
}

static void scene(int si, int act) {
  static choice c, fc;
  int foe = -1;
  for (int hops = 0; hops < 20; hops++) {
    int mode = 0, next = -1, acc = 0, roll = -1, viewed = 0;
    foe = -1;
    for (int i = g_bl[si].a; i < g_bl[si].b; i++) if (s_pre(g_ln[i], "## View")) viewed = 1;
    g_scene = si;
    g_fight = -1;
    g_nch = g_more = 0;
    g_ask = g_asked = 0;
    g_talk = 0;
    if (act) g_ntmp = 0;          /* shown again, its notes still count */
    for (int i = g_bl[si].a; i < g_bl[si].b && next < 0; i++) {
      const char *l = g_ln[i];
      if (l[0] == '>') { par_line(l + 1); continue; }
      par_end();
      if (s_pre(l, "```")) {
        int e = i + 1;
        while (e < g_bl[si].b && !s_pre(g_ln[e], "```")) e++;
        if (!g_view || !viewed) draw(i + 1, e);
        i = e;
        continue;
      }
      if (s_pre(l, "## ")) {
        mode = s_pre(l + 3, "Choice") ? 1 : s_pre(l + 3, "Random") ? 2 : s_pre(l + 3, "Do") ? 3 :
               s_pre(l + 3, "Fight") ? 4 : s_pre(l + 3, "Attack") ? 5 : s_pre(l + 3, "Ask:") ? 6 : s_pre(l + 3, "View") ? 7 : s_pre(l + 3, "Bag") ? 8 :
               s_pre(l + 3, "Chest") ? 9 : s_pre(l + 3, "Write") ? 10 : s_pre(l + 3, "Take") ? 11 : s_pre(l + 3, "Offers") ? 12 :
               s_pre(l + 3, "Mine") ? 13 : s_pre(l + 3, "Player:") ? 14 : s_pre(l + 3, "Answer") ? 15 : s_pre(l + 3, "Worn") ? 16 : s_pre(l + 3, "Mailbox") ? 17 : s_pre(l + 3, "Show") ? 18 : 0;
        if (mode == 6) g_ask = skip(l + 7);
        if (s_pre(l + 3, "Players")) players_show();
        else if (s_pre(l + 3, "News")) ring_show("news", "  * ", story_tr("story.nonews", "  Nothing has happened yet."));
        else if (s_pre(l + 3, "Talk")) { ring_show("wall", "  ", ""); g_talk = 1; }
        else if (s_pre(l + 3, "Relics")) relics_show();
        else if (s_pre(l + 3, "Hall:")) hall_show(skip(l + 8));
        else if (s_pre(l + 3, "Book")) book_show();
        else if (s_pre(l + 3, "Year")) year_show();
        else if (s_pre(l + 3, "Letters")) {
          if (g_mail && g_tc.name[0]) g_mail(g_tc.name);
          else if (!g_tc.name[0]) say(story_tr("story.noletter", "Choose at the post office whose letters you want to read."));
        }
        else if (mode == 5 || mode == 10 || mode == 14 || mode == 17) roster_load();
        continue;
      }
      if (l[0] != '-') continue;
      if (mode == 7) { view_line("view", l); continue; }
      if (mode == 18) exec(l + 1);        /* what is said whenever the page is shown */
      else if (mode == 3 && act) {
        if (exec(l + 1) == X_GO) next = b_find('S', g_go);
      } else if (mode == 2 && act) {
        const char *p = skip(l + 1);
        int pct = 0;
        while (is_digit(*p)) pct = pct * 10 + (*p++ - '0');
        if (roll < 0) roll = g_rnd ? (int)g_rnd(100) + 1 : 100;
        const char *at = find(p, "[");
        if (!at || !parse_choice(at, &c)) continue;
        /* A line with a condition that does not hold is not in the draw. */
        if (c.cond[0] && !calc(c.cond)) continue;
        acc += pct;
        if (roll <= acc) {
          say_fmt(c.label);
          next = b_find('S', c.id);
          roll = 1000;
        }
      } else if (mode == 4 && act && foe < 0) {
        /* The scene is a fight: it begins at once, with no choice to pick. */
        if (parse_choice(l, &fc) && (!fc.cond[0] || calc(fc.cond)))
          foe = fc.kind == 'O' ? b_find('O', fc.id) : pick(fc.id);
        if (foe >= 0 && fc.doo[0]) exec(fc.doo);
      } else if (mode == 5 && parse_choice(l, &c)) {
        /* One choice for every other player the condition lets be attacked. */
        for (int k = 0; k < g_nroster && g_nch < CH_MAX - 4; k++) {
          if (s_eq(g_roster[k].name, g_name)) continue;
          target_set(&g_roster[k]);
          if (c.cond[0] && !calc(c.cond)) continue;
          g_thing[g_nch] = -1;
          g_who[g_nch] = k;
          g_ch[g_nch++] = l;
        }
      } else if ((mode == 12 || mode == 13) && parse_choice(l, &c)) {
        int it = g_it, itat = g_itat;
        offer was = g_off;
        offers_load(mode == 13);
        for (int k = 0; k < g_noffs && g_nch < CH_MAX - 4; k++) {
          thing_is(g_offs[k].ti, OFFER + k);
          if (c.cond[0] && !calc(c.cond)) continue;
          g_who[g_nch] = -1;
          g_thing[g_nch] = OFFER + k;
          g_ch[g_nch++] = l;
        }
        thing_is(it, itat);
        g_off = was;
      } else if (mode == 11 && parse_choice(l, &c)) {
        int it = g_it, itat = g_itat;
        for (int k = 0; k < g_nb && g_nch < CH_MAX - 4; k++) {
          if (!is_relic(k) || !relic_open(k)) continue;
          thing_is(k, RELIC + k);
          if (c.cond[0] && !calc(c.cond)) continue;
          g_who[g_nch] = -1;
          g_thing[g_nch] = RELIC + k;
          g_ch[g_nch++] = l;
        }
        thing_is(it, itat);
      } else if (mode == 17 && g_last_said && parse_choice(l, &c)) {
        /* One choice, on one line, for each player there are letters with: the newest first. */
        static char words[200];
        long long at[ROSTER_MAX];
        int any = 0;
        for (int k = 0; k < g_nroster; k++) at[k] = s_eq(g_roster[k].name, g_name) ? 0 : g_last_said(g_roster[k].name, words, sizeof words);
        while (g_nch < 24) {
          int best = -1;
          for (int k = 0; k < g_nroster; k++) if (at[k] > 0 && (best < 0 || at[k] > at[best])) best = k;
          if (best < 0) break;
          at[best] = 0;
          any = 1;
          g_thing[g_nch] = -4;
          g_who[g_nch] = best;
          g_ch[g_nch++] = l;
        }
        if (!any) say(story_tr("story.noletters", "You have no letters from players yet."));
      } else if (mode == 15 && g_mail && parse_choice(l, &c)) {
        /* One choice for the player who wrote last. */
        int k = answer_who();
        if (k >= 0 && g_nch < CH_MAX) { g_thing[g_nch] = -3; g_who[g_nch] = k; g_ch[g_nch++] = l; }
      } else if ((mode == 14 || (mode == 10 && g_mail)) && parse_choice(l, &c)) {
        /* One choice for each other player, who was here last first. */
        char done[ROSTER_MAX] = {0};
        for (int n = 0; n < ROSTER_MAX && g_nch < 24; n++) {
          int best = -1;
          for (int k = 0; k < g_nroster; k++)
            if (!done[k] && !s_eq(g_roster[k].name, g_name) &&
                (best < 0 || card_get(&g_roster[k], "seen") > card_get(&g_roster[best], "seen"))) best = k;
          if (best < 0) break;
          done[best] = 1;
          target_set(&g_roster[best]);
          if (c.cond[0] && !calc(c.cond)) continue;
          g_thing[g_nch] = mode == 14 ? -2 : -1;      /* -2: about the player, no letter */
          g_who[g_nch] = best;
          g_ch[g_nch++] = l;
        }
      } else if ((mode == 8 || mode == 9 || mode == 16) && parse_choice(l, &c)) {
        /* One choice for each thing in the bag, in the chest or worn. What the scene is about is
         * still that afterwards. */
        int it = g_it, itat = g_itat;
        for (int k = 0; k < (mode == 9 ? CHEST : mode == 16 ? SLOTS : BAG) && g_nch < CH_MAX - 4; k++) {
          int at = mode == 9 ? IN_CHEST + k : mode == 16 ? WORN + k : k, ti = thing_at(at);
          if (ti < 0) continue;
          thing_is(ti, at);
          if (c.cond[0] && !calc(c.cond)) continue;
          g_who[g_nch] = -1;
          g_thing[g_nch] = at;
          g_ch[g_nch++] = l;
        }
        thing_is(it, itat);
      } else if (mode == 6 && !g_asked) {
        g_asked = l;
      } else if (mode == 1 && g_nch < CH_MAX && parse_choice(l, &c)) {
        if (!c.cond[0] || calc(c.cond)) { g_who[g_nch] = g_thing[g_nch] = -1; g_ch[g_nch++] = l; }
      }
    }
    par_end();
    if (next < 0) break;
    si = next;
    act = 1;
    say("");
  }
  if (foe >= 0) { if (fc.label[0]) say_fmt(fc.label); fight_start(foe, &fc); return; }
  if (story_asking()) ask_show();
  else if (g_to[0] && g_nch) view_top();        /* a line is written first */
  else if (g_nch) show_choices();
  else ended();
}

static void bar(char *t, long long v, long long full, int w, unsigned cap);

static void fight_menu(void) {
  char t[LINE_MAX];
  /* Two lines, the bars under each other:
   *   You         [##########------]  45/62
   *   Grey wolf   [####------------]  9        */
  const char *you = story_tr("story.you", "You"), *foe = foe_name();
  if (g_view) {
    for (int side = 0; side < 2; side++) {
      long long v = v_get(side ? "B.Health" : "Health"), full = v_get(side ? "B.Full" : "MaxHealth");
      s_cpy(t, side ? foe : you, sizeof t);
      s_cat(t, "|", sizeof t);
      s_num(t, v < 0 ? 0 : v, sizeof t);
      s_cat(t, "|", sizeof t);
      s_num(t, full, sizeof t);
      show("meter", t);
    }
  }
  int w = cols() >= 60 ? 20 : 10, nw = (int)(s_len(you) > s_len(foe) ? s_len(you) : s_len(foe));
  if (nw > cols() - w - 16) nw = cols() - w - 16;
  if (nw < 3) nw = 3;
  if (!g_view) say("");
  for (int side = 0; side < 2 && !g_view; side++) {
    const char *n = side ? foe : you;
    long long v = v_get(side ? "B.Health" : "Health"), full = v_get(side ? "B.Full" : "MaxHealth");
    t[0] = 0;
    s_cat(t, "  ", sizeof t);
    for (int k = 0; k < nw && n[k]; k++) { char one[2] = {n[k], 0}; s_cat(t, one, sizeof t); }
    s_fill(t, ' ', nw + 2 - ((int)s_len(t) - 2), sizeof t);
    if (full > 0) { bar(t, v, full, w, sizeof t); s_cat(t, "  ", sizeof t); }
    s_num(t, v, sizeof t);
    if (!side && full > 0) { s_cat(t, "/", sizeof t); s_num(t, full, sizeof t); }
    g_hl = 0;
    for (const char *p = t; *p; p++)
      if (!more_of(*p)) hue(*p == '#' ? (side ? 13 : v * 4 <= full ? RED : v * 2 <= full ? YELLOW : GREEN) : *p == '-' ? GREY : 0);
    say_hued(t);
  }
  g_nch = g_more = 0;
  for (int i = 0; i < g_nb && g_nch < CH_MAX; i++) {
    if (g_bl[i].kind != 'A') continue;
    const char *who = prop(i, "Who"), *cond = prop(i, "If");
    if (who && (s_eq(who, "opponent") || s_eq(who, "rescue"))) continue;
    if (cond && !calc(cond)) continue;
    g_act[g_nch++] = i;
  }
  show_choices();
}

/* The character on the left and the opponent on the right, feet on one line,
 * when both have a drawing and the screen has the room; else the opponent
 * alone; else nothing. An opponent draws itself or names a shared `# Art:`. */
static void versus(int oi) {
  const char *ph = prop(oi, "Photo");
  if (ph && (g_view || g_art)) { photo(ph, 1); return; }
  int pa = 0, pb = 0, oa = 0, ob = 0, pi = -1, src = oi;
  const char *an = prop(oi, "Art");
  if (an && b_find('R', an) >= 0) src = b_find('R', an);
  if (!art_of(src, &oa, &ob)) return;
  for (int i = 0; i < g_nb && pi < 0; i++) if (g_bl[i].kind == 'P') pi = i;
  int ow = art_w(oa, ob), pw = pi >= 0 && art_of(pi, &pa, &pb) ? art_w(pa, pb) : 0;
  if (g_view || !pw || pw + 4 + ow >= cols()) { draw(oa, ob); return; }
  int fh = pb - pa, oh = ob - oa, h = fh > oh ? fh : oh;
  char t[LINE_MAX];
  for (int r = 0; r < h; r++) {
    const char *l = r >= h - fh ? g_ln[pa + r - (h - fh)] : "";
    const char *o = r >= h - oh ? g_ln[oa + r - (h - oh)] : "";
    s_cpy(t, l, sizeof t);
    if (*o) { s_fill(t, ' ', pw + 4 - (int)s_len(l), sizeof t); s_cat(t, o, sizeof t); }
    /* never an empty line in the middle of a drawing, and never one that begins with no space */
    if (!t[0]) s_cpy(t, " ", sizeof t);
    say(t);
  }
}

/* `[########------]`: [v] of [full] on a bar [w] wide. */
static void bar(char *t, long long v, long long full, int w, unsigned cap) {
  if (full < 1) full = 1;
  if (v < 0) v = 0;
  if (v > full) v = full;
  int on = (int)((v * w + full - 1) / full);
  s_cat(t, "[", cap);
  s_fill(t, '#', on, cap);
  s_fill(t, '-', w - on, cap);
  s_cat(t, "]", cap);
}

static void fight_start(int oi, const choice *c) {
  g_from = g_scene;
  g_fight = oi;
  s_cpy(g_win, c->win, sizeof g_win);
  s_cpy(g_lose, c->lose, sizeof g_lose);
  s_cpy(g_flee, c->flee, sizeof g_flee);
  g_nbv = 0;
  int at = 0; char key[24]; long long v;
  while (each_num(oi, &at, key, sizeof key, &v)) {
    char n[28] = "B.";
    s_cat(n, key, sizeof n);
    v_set(n, v);
  }
  if (!g_pvp[0] && g_harder) {
    /* `- Harder: Stars * 10` in `# Players`: so many percent more health and attack. */
    long long pct = calc(g_harder);
    if (pct > 0) {
      v_set("B.Health", v_get("B.Health") + v_get("B.Health") * pct / 100);
      v_set("B.Attack", v_get("B.Attack") + v_get("B.Attack") * pct / 100);
    }
  }
  if (g_pvp[0]) {
    /* Another player: the card is the opponent, at full health. */
    for (int i = 0; i < g_tc.n; i++) {
      char n[28] = "B.";
      s_cat(n, g_tc.v[i].name, sizeof n);
      v_set(n, g_tc.v[i].v);
    }
    if (card_get(&g_tc, "MaxHealth") > 0) v_set("B.Health", card_get(&g_tc, "MaxHealth"));
  }
  v_set("B.Full", v_get("B.Health"));
  versus(oi);
  int art = 0;
  for (int i = g_bl[oi].a; i < g_bl[oi].b; i++) {
    const char *l = g_ln[i];
    if (s_pre(l, "```")) { art = !art; continue; }
    if (!art && l[0] == '>') say_fmt(l[1] == ' ' ? l + 2 : l + 1);
  }
  const char *d = prop(oi, "Description");
  if (d) say_toned(d);
  fight_menu();
}

/* One of the group [g] at the character's Level, or the nearest below. */
static int pick(const char *g) {
  long long lv = v_get("Level"), best = -1;
  int n = 0, found = -1;
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < g_nb; i++) {
      const char *og = g_bl[i].kind == 'O' ? prop(i, "Group") : 0;
      if (!og || !s_eq(og, g)) continue;
      long long l = prop_num(i, "Level");
      if (!pass) { if (l <= lv && l > best) best = l; if (found < 0) found = i; continue; }
      if (l != best) continue;
      n++;
      if (!g_rnd || g_rnd((unsigned)n) == 0) found = i;
    }
    if (best < 0) return found;
  }
  return found;
}

static void go_or_back(const char *id, int act) {
  int si = id[0] ? b_find('S', id) : -1;
  if (si >= 0) scene(si, 1);
  else if (g_from >= 0) scene(g_from, act);
  else ended();
}

static void fight_end(int kind) {
  char t[LINE_MAX];
  int oi = g_fight;
  t[0] = 0;
  if (kind == 1) {
    s_cat(t, story_tr("story.won", "You win against"), sizeof t);
    s_cat(t, " ", sizeof t);
    s_cat(t, foe_name(), sizeof t);
    s_cat(t, ".", sizeof t);
    say_in(t, GREEN);
    /* What it carried is the character's now: every number of the opponent
     * that is not its fighting strength. */
    t[0] = 0;
    for (int i = 0; i < g_nbv; i++) {
      const char *k = g_bv[i].name;
      if (s_eq(k, "Health") || s_eq(k, "Attack") || s_eq(k, "Defense") || s_eq(k, "Level") || g_bv[i].v <= 0) continue;
      /* Only what the opponent came with: a note made during the fight is no prize. */
      { int at = 0, own = 0; char key[24]; long long v;
        while (each_num(oi, &at, key, sizeof key, &v)) if (s_eq(key, k)) own = 1;
        if (!own) continue; }
      v_set(k, v_get(k) + g_bv[i].v);
      s_cat(t, t[0] ? ", " : "", sizeof t);
      s_num(t, g_bv[i].v, sizeof t);
      s_cat(t, " ", sizeof t);
      s_cat(t, k, sizeof t);
    }
    if (t[0]) {
      char u[LINE_MAX];
      s_cpy(u, story_tr("story.gain", "You gain"), sizeof u);
      s_cat(u, ": ", sizeof u);
      s_cat(u, t, sizeof u);
      say_in(u, GREEN);
    }
  } else if (kind == 2) {
    s_cat(t, foe_name(), sizeof t);
    s_cat(t, " ", sizeof t);
    s_cat(t, story_tr("story.lost", "wins the fight."), sizeof t);
    say_in(t, RED);
  }
  g_fight = -1;
  g_nbv = 0;
  g_pvp[0] = 0;
  say("");
  if (kind == 1) go_or_back(g_win, 0);
  else if (kind == 2) { if (g_lose[0] && b_find('S', g_lose) >= 0) scene(b_find('S', g_lose), 1); else ended(); }
  else go_or_back(g_flee, 0);
}

/* The lines of an action: what is said, and its Do list. */
static int act_run(int ai) {
  int mode = 0;
  for (int i = g_bl[ai].a; i < g_bl[ai].b; i++) {
    const char *l = g_ln[i];
    if (s_pre(l, "## ")) { mode = s_pre(l + 3, "Do"); continue; }
    if (l[0] == '>') { say_fmt(l[1] == ' ' ? l + 2 : l + 1); continue; }
    if (l[0] != '-' || !mode) continue;
    int r = exec(l + 1);
    if (r == X_STOP) return X_OK;
    if (r == X_END) return X_END;
  }
  return X_OK;
}

/* `# Action:` with `Who: rescue`: what saves the character at the last moment. */
static int rescued(void) {
  for (int i = 0; i < g_nb; i++) {
    const char *who = g_bl[i].kind == 'A' ? prop(i, "Who") : 0, *cond = prop(i, "If");
    if (!who || !s_eq(who, "rescue") || (cond && !calc(cond))) continue;
    act_run(i);
    if (v_get("Health") > 0) return 1;
  }
  return 0;
}

static void fight_round(int ai) {
  int oi = g_fight;
  g_ntmp = 0;
  if (g_view) versus(oi); else say("");      /* a screen begins each round anew */
  if (act_run(ai) == X_END) return fight_end(g_endk);
  if (v_get("B.Health") <= 0) return fight_end(1);
  if (v_get("Health") <= 0 && !rescued()) return fight_end(2);
  const char *an = prop(oi, "Action");
  int ri = an ? b_find('A', an) : -1;
  for (int i = 0; i < g_nb && ri < 0; i++) {
    const char *who = g_bl[i].kind == 'A' ? prop(i, "Who") : 0;
    if (who && s_eq(who, "opponent")) ri = i;
  }
  if (ri >= 0 && act_run(ri) == X_END) return fight_end(g_endk);
  if (v_get("Health") <= 0 && !rescued()) return fight_end(2);
  if (v_get("B.Health") <= 0) return fight_end(1);
  fight_menu();
}

/* Take or buy an item: one of each Type is held, the old one goes back for
 * half its price. 1 when the character has it now. */
static int take(int ii) {
  char t[LINE_MAX];
  const char *type = prop(ii, "Type");
  long long price = prop_num(ii, "Price");
  int slot = -1;
  if (!type) type = "";
  for (int k = 0; k < SLOTS; k++) {
    if (g_slot[k] == ii) { say(story_tr("story.have", "You have this already.")); return 0; }
    const char *ot = g_slot[k] >= 0 ? prop(g_slot[k], "Type") : 0;
    if (g_slot[k] >= 0 && type[0] && ot && s_eq(ot, type)) slot = k;
  }
  if (v_get("Gold") < price) { say(story_tr("story.poor", "You do not have enough gold.")); return 0; }
  for (int k = 0; k < SLOTS && slot < 0; k++) if (g_slot[k] < 0) slot = k;
  if (slot < 0) { say(story_tr("story.full", "You cannot carry more.")); return 0; }
  int at = 0; char key[24]; long long v;
  if (g_slot[slot] >= 0) {
    int old = g_slot[slot];
    while (each_num(old, &at, key, sizeof key, &v))
      if (!s_eq(key, "Price")) v_set(key, v_get(key) - v);
    long long back = prop_num(old, "Price") / 2;
    if (v_get("Chest") > 0 && v_get("Owe") <= 0 && chest_count() < CHEST) {
      g_chest[chest_count()] = old;
      say(story_tr("story.oldchest", "Your old one is in your chest now. You can sell it here or in the market."));
    } else if (back > 0) {
      v_set("Gold", v_get("Gold") + back);
      s_cpy(t, story_tr("story.sold", "You hand back your old one and get gold"), sizeof t);
      s_cat(t, ": ", sizeof t);
      s_num(t, back, sizeof t);
      say(t);
    }
  }
  at = 0;
  while (each_num(ii, &at, key, sizeof key, &v))
    if (!s_eq(key, "Price")) v_set(key, v_get(key) + v);
  v_set("Gold", v_get("Gold") - price);
  g_slot[slot] = ii;
  s_cpy(t, story_tr("story.got", "You now have"), sizeof t);
  s_cat(t, ": ", sizeof t);
  s_cat(t, b_name(ii), sizeof t);
  say(t);
  return 1;
}

void story_begin(void) {
  g_ask = g_asked = 0;
  g_nvar = g_ntmp = g_nbv = g_over = g_nch = 0;
  g_fight = g_from = -1;
  g_pvp[0] = 0;
  g_tc.name[0] = 0;
  g_tc.n = g_tdirty = 0;
  for (int k = 0; k < SLOTS; k++) g_slot[k] = -1;
  for (int k = 0; k < BAG; k++) { g_bag[k] = -1; g_works[k] = 0; }
  for (int k = 0; k < CHEST; k++) g_chest[k] = -1;
  g_to[0] = 0;
  g_relic = -1;
  g_nboon = 0;
  g_metday = 0;
  g_yday = 0;
  for (int k = 0; k <= YEAR; k++) g_year[k] = 0;
  for (int k = 0; k < MET; k++) g_met[k][0] = 0;
  for (int k = 0; k < SALES; k++) g_sale[k][0] = 0;
  g_yard = 0;
  thing_is(-1, -1);
  g_left = -1;
  for (int i = 0; i < g_nb; i++) {
    if (g_bl[i].kind != 'P') continue;
    int at = 0; char key[24]; long long v;
    while (each_num(i, &at, key, sizeof key, &v)) v_set(key, v);
  }
  g_scene = b_find('S', g_start);
  g_fresh = 1;
}

void story_day(long long day) {
  if (g_over || v_get("Day") == day) return;
  v_set("Day", day);
  g_ntmp = 0;
  for (int i = 0; i < g_nboon;) {
    char t[LINE_MAX], w[24];
    if (g_boon[i].end > day) { i++; continue; }
    s_cpy(w, g_boon[i].name, sizeof w);
    if (s_eq(w, "MaxHealth")) s_cpy(w, "health", sizeof w);
    else if (w[0] >= 'A' && w[0] <= 'Z') w[0] = (char)(w[0] + 32);
    s_cpy(t, story_tr("story.boonend", "What made you stronger for a while has ended:"), sizeof t);
    s_cat(t, " ", sizeof t); s_cat(t, w, sizeof t); s_cat(t, " -", sizeof t); s_num(t, g_boon[i].amt, sizeof t); s_cat(t, ".", sizeof t);
    boon_out(i);
    if (g_view) show("line", t); else say_in(t, GREY);
  }
  for (int i = 0; i < g_nb; i++) {
    if (g_bl[i].kind != 'D') continue;
    for (int k = g_bl[i].a; k < g_bl[i].b; k++) {
      const char *l = g_ln[k];
      if (l[0] == '>') say_toned(l + 1);
      else if (l[0] == '-') exec(l + 1);
    }
  }
}

void story_look(void) {
  if (g_over) { ended(); return; }
  if (g_fight >= 0) { versus(g_fight); fight_menu(); return; }   /* coming back to a fight, the two stand there again */
  if (g_scene < 0) g_scene = b_find('S', g_start);
  int act = g_fresh;
  g_fresh = 0;
  inbox_run();
  g_again = 1;
  bag_fit();
  scene(g_scene, act);
  bag_fit();
  g_again = 0;
  target_flush();
}

int story_write(const char *text) {
  char t[200];
  if (g_over || g_fight >= 0 || !g_talk || !g_put) return 0;
  s_cpy(t, named(g_name), sizeof t);
  s_cat(t, ": ", sizeof t);
  unsigned l = s_len(t), any = 0;
  while (*text == ' ') text++;
  for (; *text && l + 1 < 160; text++) {
    unsigned char ch = (unsigned char)*text;
    if (ch < 32 || ch == 127) continue;
    t[l++] = (char)ch;
    any = 1;
  }
  t[l] = 0;
  if (!any) return 0;
  ring_add("wall", t, 14);
  scene(g_scene, 0);
  return 1;
}

static int choose_plain(const choice *cp);

void story_letters(story_mail show, story_last last) { g_mail = show; g_last_said = last; }
int story_mailroom(void) {
  if (g_over || g_fight >= 0 || g_scene < 0) return 0;
  for (int i = g_bl[g_scene].a; i < g_bl[g_scene].b; i++)
    if (s_pre(g_ln[i], "## Mailbox") || s_pre(g_ln[i], "## Letters")) return 1;
  return 0;
}
const char *story_writing(void) { return g_fight < 0 && !g_over ? g_to : ""; }
const char *story_named(const char *name) { return named(name); }
void story_poster(story_post post) { g_post = post; }
void story_written(int sent) {
  if (sent && g_to[0] && g_put) {
    char k[40], t[LINE_MAX];
    answer_note(g_to);
    s_cpy(t, "say|cyan ", sizeof t);
    s_cat(t, named(g_name), sizeof t); s_cat(t, " ", sizeof t);
    s_cat(t, story_tr("story.wrote", "wrote you a private letter. Read it in the post office."), sizeof t);
    key2(k, sizeof k, "m.", g_to);
    ring_add(k, t, 30);
  }
  g_to[0] = 0;
}
long long story_score(void) {
  int bi = my_block();
  const char *f = bi >= 0 ? prop(bi, "Score") : 0;
  return f ? calc(f) : -1;
}

/* The number typed where the scene asks for one: kept under its name when it
 * is in the range (a formula on each side), else asked again. */
static int answer(long long n) {
  static choice c;
  char name[24];
  unsigned k = 0;
  const char *a = g_ask;
  while (is_id(*a) && k + 1 < sizeof name) name[k++] = *a++;
  name[k] = 0;
  long long lo, hi;
  ask_range(&lo, &hi);
  if (!g_view) say("");
  if ((n < lo || n > hi) && g_view) { scene(g_scene, 0); return 1; }
  if (n < lo || n > hi) {
    char t[LINE_MAX];
    s_cpy(t, story_tr("story.ask_range", "That number is not in the range"), sizeof t);
    s_cat(t, " ", sizeof t);
    s_num(t, lo, sizeof t);
    s_cat(t, " - ", sizeof t);
    s_num(t, hi, sizeof t);
    s_cat(t, ".", sizeof t);
    say(t);
    ask_show();
    return 1;
  }
  if (!parse_choice(g_asked, &c)) return 0;
  inbox_run();
  v_set(name, n);
  return choose_plain(&c);
}

static int choose_at(int n);
int story_choose(int n) {
  g_to[0] = 0;
  g_turns++;
  if (story_asking()) { int ok = answer(n); target_flush(); return ok; }
  if (g_over) return 0;
  if (n == KEY_MORE && parts() > 1) {
    g_more = (g_more + 1) % parts();
    show_choices();
    target_flush();
    return 1;
  }
  n = g_view ? (n < 1 || n > g_nch ? 0 : n) : choice_of(n) + 1;
  return n < 1 ? 0 : choose_at(n);
}

/* The way back out of a scene: its choice written `-<`, or 0. */
static int back_at(void) {
  if (g_over || g_fight >= 0 || story_asking()) return 0;
  for (int i = 0; i < g_nch; i++) if (g_ch[i][1] == '<') return i + 1;
  return 0;
}
int story_has_back(void) { return back_at() > 0; }
int story_back(void) {
  int n = back_at();
  g_to[0] = 0;
  return n ? choose_at(n) : 0;
}
void story_menu(void) {
  if (g_over) return;
  if (story_asking()) ask_show();
  else if (g_nch) show_choices();
}
int story_home(void) {
  return !g_home[0] || (g_fight < 0 && g_scene >= 0 && s_eq(g_bl[g_scene].id, g_home));
}

static int choose_at(int n) {
  static choice c;
  g_more = 0;
  if (g_fight >= 0) { fight_round(g_act[n - 1]); bag_fit(); target_flush(); return 1; }
  if (!parse_choice(g_ch[n - 1], &c)) return 0;
  say("");
  inbox_run();
  int who = g_who[n - 1];
  if (who >= 0) {
    /* Still there, and still to be attacked? Others play at the same time. */
    static card fresh;
    int ok = card_read(g_roster[who].name, &fresh);
    if (ok) target_set(&fresh);
    if (!ok || (c.cond[0] && !calc(c.cond))) {
      say(story_tr("story.gone", "That one is no longer there."));
      scene(g_scene, 0);
      return 1;
    }
    if (c.kind == 'S') {
      /* A choice of `## Write:`: the line to them is waited for in that scene. */
      if (c.doo[0]) exec(c.doo);
      /* Their letters are on the screen now: the town no longer asks for an answer. */
      int last = g_thing[n - 1] == -2 ? -1 : answer_who();
      if (last >= 0 && s_eq(g_roster[last].name, g_tc.name)) shared_write("a.", g_name, "");
      if (g_thing[n - 1] != -2) s_cpy(g_to, g_tc.name, sizeof g_to);
      scene(b_find('S', c.id), 1);
      return 1;
    }
    int to = b_find('O', c.id);
    if (c.doo[0]) exec(c.doo);
    s_cpy(g_pvp, g_tc.name, sizeof g_pvp);
    if (to >= 0) fight_start(to, &c); else scene(g_scene, 0);
    target_flush();
    return 1;
  }
  if (g_thing[n - 1] >= 0) thing_is(thing_at(g_thing[n - 1]), g_thing[n - 1]);
  int done = choose_plain(&c);
  bag_fit();
  target_flush();
  return done;
}

static int choose_plain(const choice *cp) {
  static choice c;
  c = *cp;
  if (c.kind == 'E') { ended(); return 1; }
  if (c.kind == 'I') {
    int ii = b_find('I', c.id);
    if (ii >= 0 && take(ii) && c.doo[0]) exec(c.doo);
    if (g_wait && !g_view) g_wait(2000, 0);      /* read before the shop comes back */
    scene(g_scene, 0);
    return 1;
  }
  int to = -1;
  if (c.doo[0] && exec(c.doo) == X_GO) to = b_find('S', g_go);
  if (to >= 0) { scene(to, 1); return 1; }
  if (c.kind == 'S') {
    to = b_find('S', c.id);
    if (to >= 0) scene(to, 1); else scene(g_scene, 0);
    return 1;
  }
  to = c.kind == 'O' ? b_find('O', c.id) : pick(c.id);
  if (to >= 0) fight_start(to, &c); else scene(g_scene, 0);
  return 1;
}

/* A line of `# Sheet` that gives a number its name (`- pair Gold: {Gold}`), also behind an `if`. */
static int is_pair(const char *l) {
  for (; *l; l++) if (s_pre(l, " pair ")) return 1;
  return 0;
}
static int sheet(int pairs, int run) {
  int n = 0;
  for (int i = 0; i < g_nb; i++) {
    if (g_bl[i].kind != 'M') continue;
    for (int k = g_bl[i].a; k < g_bl[i].b; k++)
      if (g_ln[k][0] == '-' && is_pair(g_ln[k]) == pairs) { n++; if (run) exec(g_ln[k] + 1); }
  }
  return n;
}

void story_stats(void) {
  char t[LINE_MAX];
  int named = sheet(1, 1);         /* the story says what is shown, and in which words */
  for (int i = 0; i < g_nb && !named; i++) {
    if (g_bl[i].kind != 'P') continue;
    int at = 0; char key[24]; long long v;
    while (each_num(i, &at, key, sizeof key, &v)) {
      s_cpy(t, "  ", sizeof t);
      s_cat(t, key, sizeof t);
      s_cat(t, ": ", sizeof t);
      s_num(t, v_get(key), sizeof t);
      say(t);
    }
  }
  for (int k = 0; k < SLOTS; k++) {
    if (g_slot[k] < 0) continue;
    const char *type = prop(g_slot[k], "Type");
    s_cpy(t, "  ", sizeof t);
    s_cat(t, type ? type : "item", sizeof t);
    s_cat(t, ": ", sizeof t);
    s_cat(t, b_name(g_slot[k]), sizeof t);
    say(t);
  }
  for (int k = 0; k < g_nboon; k++) {
    s_cpy(t, "  ", sizeof t);
    s_cat(t, g_boon[k].name, sizeof t);
    s_cat(t, g_boon[k].amt < 0 ? " " : " +", sizeof t);
    s_num(t, g_boon[k].amt, sizeof t);
    s_cat(t, ", ", sizeof t);
    s_cat(t, story_tr("story.boonleft", "days left:"), sizeof t);
    s_cat(t, " ", sizeof t);
    s_num(t, g_boon[k].end - v_get("Day"), sizeof t);
    say(t);
  }
  for (int k = 0; k < BAG; k++) {
    char g[160];
    if (g_bag[k] < 0) continue;
    gives(g, sizeof g, g_bag[k]);
    s_cpy(t, "  ", sizeof t);
    s_cat(t, b_name(g_bag[k]), sizeof t);
    s_cat(t, ": ", sizeof t);
    s_cat(t, g, sizeof t);
    if (!g_works[k]) s_cat(t, story_tr("story.asleep", " (does nothing now)"), sizeof t);
    say(t);
  }
  sheet(0, 1);                     /* `# Sheet`: what the story adds here */
}

/* ---- keeping the character ---- */

static void put(char *o, unsigned cap, const char *k, const char *v) {
  s_cat(o, k, cap);
  s_cat(o, v, cap);
  s_cat(o, "\n", cap);
}

int story_save(char *o, unsigned cap) {
  char n[28];
  if (!g_over) publish();          /* first: it notes what is written down for all */
  o[0] = 0;
  put(o, cap, "story=", g_title);
  put(o, cap, "scene=", g_scene >= 0 ? g_bl[g_scene].id : "");
  if (g_over) put(o, cap, "over=", "1");
  if (g_fresh) put(o, cap, "fresh=", "1");
  for (int k = 0; k < SLOTS; k++) if (g_slot[k] >= 0) put(o, cap, "slot=", g_bl[g_slot[k]].id);
  for (int k = 0; k < BAG; k++) if (g_bag[k] >= 0) put(o, cap, g_works[k] ? "bag=" : "idle=", g_bl[g_bag[k]].id);
  for (int k = 0; k < CHEST; k++) if (g_chest[k] >= 0) put(o, cap, "chest=", g_bl[g_chest[k]].id);
  for (int k = 0; k < SALES; k++) if (g_sale[k][0]) put(o, cap, "sale=", g_sale[k]);
  if (g_saleno) { n[0] = 0; s_num(n, g_saleno, sizeof n); put(o, cap, "saleno=", n); }
  if (g_yard) put(o, cap, "yard=", "1");
  if (g_relic >= 0) put(o, cap, "relic=", g_bl[g_relic].id);
  for (int k = 0; k < g_nboon; k++) {
    char b[80];
    s_cpy(b, g_boon[k].name, sizeof b);
    s_cat(b, " ", sizeof b); s_num(b, g_boon[k].amt, sizeof b);
    s_cat(b, " ", sizeof b); s_num(b, g_boon[k].end, sizeof b);
    s_cat(b, g_boon[k].on ? " 1" : " 0", sizeof b);
    put(o, cap, "boon=", b);
  }
  if (g_metday == v_get("Day")) {
    n[0] = 0; s_num(n, g_metday, sizeof n); put(o, cap, "metday=", n);
    for (int k = 0; k < MET; k++) if (g_met[k][0]) put(o, cap, "met=", g_met[k]);
  }
  if (g_yday > 0) {
    /* `DAY:signs`, without the empty days before the first mark. */
    int k = 0;
    while (k < YEAR - 1 && (!g_year[k] || g_year[k] == '0')) k++;
    n[0] = 0; s_num(n, g_yday, sizeof n); s_cat(n, ":", sizeof n);
    s_cat(o, "year=", cap);
    put(o, cap, n, g_year + k);
  }
  if (g_left >= 0) put(o, cap, "left=", g_bl[g_left].id);
  if (g_it >= 0) { put(o, cap, "it=", g_bl[g_it].id); n[0] = 0; s_num(n, g_itat, sizeof n); put(o, cap, "itat=", n); }
  if (g_fight >= 0) {
    put(o, cap, "fight=", g_bl[g_fight].id);
    put(o, cap, "from=", g_from >= 0 ? g_bl[g_from].id : "");
    put(o, cap, "win=", g_win);
    put(o, cap, "lose=", g_lose);
    put(o, cap, "flee=", g_flee);
    if (g_pvp[0]) put(o, cap, "pvp=", g_pvp);
  }
  for (int pass = 0; pass < 3; pass++) {
    var *t = pass == 2 ? g_tmp : pass ? g_bv : g_var;
    int cnt = pass == 2 ? (g_fight >= 0 ? 0 : g_ntmp) : pass ? (g_fight >= 0 ? g_nbv : 0) : g_nvar;
    for (int i = 0; i < cnt; i++) {
      s_cat(o, pass == 2 ? "t=" : pass ? "b=" : "v=", cap);
      s_cat(o, t[i].name, cap);
      s_cat(o, "=", cap);
      n[0] = 0;
      s_num(n, t[i].v, sizeof n);
      put(o, cap, "", n);
    }
  }
  unsigned l = s_len(o);
  return l + 1 < cap ? (int)l : 0;
}

int story_restore(const char *s) {
  char line[YEAR + 60];
  int first = 1, fight = -1;
  story_begin();
  g_fresh = 0;
  while (*s) {
    unsigned n = 0;
    while (*s && *s != '\n') { if (n + 1 < sizeof line) line[n++] = *s; s++; }
    if (*s) s++;
    line[n] = 0;
    char *v = line;
    while (*v && *v != '=') v++;
    if (!*v) continue;
    *v++ = 0;
    if (first) {
      if (!s_eq(line, "story") || !s_eq(v, g_title)) { story_begin(); return 0; }
      first = 0;
    } else if (s_eq(line, "scene")) { int si = b_find('S', v); if (si >= 0) g_scene = si; }
    else if (s_eq(line, "over")) g_over = 1;
    else if (s_eq(line, "fresh")) g_fresh = 1;
    else if (s_eq(line, "slot")) {
      int ii = b_find('I', v);
      for (int k = 0; k < SLOTS && ii >= 0; k++) if (g_slot[k] < 0) { g_slot[k] = ii; break; }
    }
    else if (s_eq(line, "bag") || s_eq(line, "idle")) {
      /* What it adds is in the numbers that are kept, so it is only noted here. */
      int ti = b_find('T', v), k = bag_count();
      if (ti >= 0 && k < BAG) { g_bag[k] = ti; g_works[k] = line[0] == 'b'; }
    }
    else if (s_eq(line, "chest")) { int ti = any_find(v), k = chest_count(); if (ti >= 0 && k < CHEST) g_chest[k] = ti; }
    else if (s_eq(line, "sale")) { for (int k = 0; k < SALES; k++) if (!g_sale[k][0]) { s_cpy(g_sale[k], v, sizeof g_sale[k]); break; } }
    else if (s_eq(line, "saleno")) { long long at = 0; if (numeric(v, &at)) g_saleno = (int)at; }
    else if (s_eq(line, "yard")) g_yard = 1;
    else if (s_eq(line, "relic")) g_relic = b_find('T', v);
    else if (s_eq(line, "boon") && g_nboon < BOONS) {
      const char *p = v;
      word_at(&p, g_boon[g_nboon].name, sizeof g_boon[0].name);
      g_boon[g_nboon].amt = num_at(&p);
      g_boon[g_nboon].end = num_at(&p);
      g_boon[g_nboon].on = (int)num_at(&p);
      if (g_boon[g_nboon].name[0]) g_nboon++;
    }
    else if (s_eq(line, "metday")) { long long d = 0; if (numeric(v, &d)) g_metday = d; }
    else if (s_eq(line, "met")) { for (int k = 0; k < MET; k++) if (!g_met[k][0]) { s_cpy(g_met[k], v, sizeof g_met[k]); break; } }
    else if (s_eq(line, "year")) {
      const char *p = v;
      long long day = num_of(&p);
      int l = *p == ':' ? (int)s_len(++p) : 0;
      if (day > 0 && l > 0 && l <= YEAR) {
        for (int k = 0; k < YEAR; k++) {
          char c = k < YEAR - l ? '0' : p[k - (YEAR - l)];
          g_year[k] = is_digit(c) || (c >= 'a' && c <= 'z') ? c : '0';
        }
        g_yday = day;
      }
    }
    else if (s_eq(line, "left")) g_left = b_find('T', v);
    else if (s_eq(line, "it")) g_it = b_find('T', v);
    else if (s_eq(line, "itat")) { long long at = -1; if (numeric(v, &at) && at >= 0 && at < RELIC) g_itat = (int)at; }
    else if (s_eq(line, "fight")) fight = b_find('O', v);
    else if (s_eq(line, "from")) g_from = b_find('S', v);
    else if (s_eq(line, "win")) s_cpy(g_win, v, sizeof g_win);
    else if (s_eq(line, "lose")) s_cpy(g_lose, v, sizeof g_lose);
    else if (s_eq(line, "flee")) s_cpy(g_flee, v, sizeof g_flee);
    else if (s_eq(line, "pvp")) { s_cpy(g_pvp, v, sizeof g_pvp); static card c; if (card_read(v, &c)) target_set(&c); }
    else if (s_eq(line, "v") || s_eq(line, "b") || s_eq(line, "t")) {
      char *x = v;
      while (*x && *x != '=') x++;
      if (!*x) continue;
      *x++ = 0;
      long long num = 0;
      if (!numeric(x, &num)) continue;
      char nm[28] = "";
      if (line[0] == 'b') s_cpy(nm, "B.", sizeof nm);
      else if ((line[0] == 't') == (v[0] >= 'A' && v[0] <= 'Z')) continue;
      s_cat(nm, v, sizeof nm);
      v_set(nm, num);
    }
  }
  if (first) { story_begin(); return 0; }
  g_fight = fight;
  if (fight < 0) g_nbv = 0;
  return 1;
}
