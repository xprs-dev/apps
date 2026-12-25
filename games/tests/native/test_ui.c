/*
 * The games as a person plays them on a phone: every tap goes through the
 * wapp itself (main.c and all), and every page it draws is read back. A page
 * must be well formed JSON, offer something to tap, and never ask for typing.
 * With a folder as argument the pages are kept there, for a look at them
 * (app: test/scene_field_test.dart draws such pages). run.sh runs it.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../hal/xprs_wasm_hal.h"

/* ---- the HAL this wapp uses ---- */
static char box[40000];
static int have;
static char page[2][40000];           /* the last value of home and of play */
static char opened[200];
static int attached = 1, checks, fails;
static uint64_t ms = 1000;
static unsigned seed = 5;
static struct { char k[80], v[7000]; int n; } kv[60];
static int nkv;
static void ok(int c, const char *w) { checks++; if (!c && fails++ < 20) printf("FAILED: %s\n", w); }

int32_t hal_ui_attached(void) { return attached; }
uint64_t hal_time_ms(void) { return ms; }
uint64_t hal_time_epoch(void) { return 1798200000ull + ms / 1000; }
int32_t hal_time_utc_offset(void) { return 0; }
uint32_t hal_identity(char *b, uint32_t n) { snprintf(b, n, "X1TEST"); return 6; }
static void rnd_fill(char *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) { seed = seed * 1103515245u + 12345u; b[i] = (char)(seed >> 16); } }
#include "ui_hal.h"

/* A plain JSON reader: the end of one whole value, or null. */
static const char *js(const char *s) {
  while (*s == ' ') s++;
  if (*s == '"') { for (s++; *s && *s != '"'; s++) if (*s == '\\') s++; return *s ? s + 1 : 0; }
  if (*s == '{' || *s == '[') {
    char end = *s == '{' ? '}' : ']';
    int obj = *s++ == '{';
    if (*s == end) return s + 1;
    for (;;) {
      if (obj) { if (*s != '"' || !(s = js(s)) || *s++ != ':') return 0; }
      if (!(s = js(s))) return 0;
      if (*s == end) return s + 1;
      if (*s++ != ',') return 0;
    }
  }
  const char *a = s;
  while ((*s >= '0' && *s <= '9') || *s == '-' || (*s >= 'a' && *s <= 'z')) s++;
  return s > a ? s : 0;
}
static const char *folder;
static int shots;
static void keep(const char *name) {
  char f[300];
  if (!folder) return;
  snprintf(f, sizeof f, "%s/%02d-%s.json", folder, shots++, name);
  FILE *o = fopen(f, "w");
  if (!o) return;
  fputs(!strncmp(name, "home", 4) ? page[0] : page[1], o);
  fclose(o);
}
void hal_msg_send(const char *j, uint32_t n) {
  static char m[40000];
  if (n >= sizeof m) abort();
  memcpy(m, j, n);
  m[n] = 0;
  const char *e = js(m);
  ok(e && !*e, "what the wapp sends is JSON");
  for (int i = 0; i < 2; i++) {
    const char *h = i ? "{\"type\":\"ui.field.set\",\"field\":\"play\",\"value\":" : "{\"type\":\"ui.field.set\",\"field\":\"home\",\"value\":";
    if (!strncmp(m, h, strlen(h))) { strcpy(page[i], m + strlen(h)); page[i][strlen(page[i]) - 1] = 0; }
  }
  if (strstr(m, "ui.screen.open")) snprintf(opened, sizeof opened, "%.190s", m);
}

int32_t module_init(void);
int32_t module_tick(void);
int32_t module_handle_event(void);

static void tap(const char *cmd, const char *id, int n) {
  snprintf(box, sizeof box, "{\"command\":\"%s\",\"fields\":{\"home_id\":\"%s\",\"play_id\":\"%s\",\"play_n\":\"%d\"}}", cmd, id, id, n);
  have = 1;
  module_handle_event();
}
static void play(const char *id, int n) { tap("play_tap", id, n); }
static int on(const char *w) { return strstr(page[1], w) != 0; }
static int offers(void) { return on("\"id\":\"c") || on("\"id\":\"n\"") || on("\"id\":\"again\"") || on("\"id\":\"start\""); }
/* A number of the picker on the page. */
static long val(const char *k) { const char *p = strstr(page[1], "\"id\":\"n\""); p = p ? strstr(p, k) : 0; return p ? atol(p + strlen(k)) : -1; }

/* Taps at random, as somebody who is only trying things out. */
static void wander(const char *game, int taps) {
  char id[8];
  tap("home_tap", game, 0);
  for (int i = 0; i < taps; i++) {
    ok(offers(), "every page has something to tap");
    ok(!strstr(page[1], "Type ") && !strstr(page[1], "type say"), "no page asks for typing");
    if (on("\"id\":\"n\"")) { long lo = val("\"min\":"), hi = val("\"max\":"); play("n", (int)(lo + rand() % (hi - lo + 1))); continue; }
    if (on("\"id\":\"again\"")) { play("again", 0); continue; }
    int n = 0;
    for (const char *p = page[1]; (p = strstr(p, "\"id\":\"c")); p++) n++;
    snprintf(id, sizeof id, "c%d", 1 + rand() % (n ? n : 1));
    play(id, 0);
  }
  tap("screen_closed", "", 0);
}

int main(int argc, char **argv) {
  folder = argc > 1 ? argv[1] : 0;
  module_init();
  module_handle_event();
  ok(strstr(page[0], "Higher or Lower") && strstr(page[0], "Cinder Peak") && strstr(page[0], "\"near\""), "the page shows the games");
  keep("home");

  /* Which tile is which: by the titles, in order. */
  static char g[4][4];
  const char *T[4] = {"Cinder Peak", "Guess the Number", "Higher or Lower", "\"Rat Race\""};
  for (int i = 0; i < 4; i++) {
    int at = 0;
    const char *t = strstr(page[0], T[i]);
    for (const char *p = page[0]; (p = strstr(p, "\"id\":\"g")) && p < t; p++) at++;
    snprintf(g[i], 4, "g%d", (at - 1) % 10);
  }

  tap("home_tap", g[2], 0);
  ok(strstr(opened, "Higher or Lower") != 0, "a tap opens the game under its name");
  keep("higher-door");
  play("c1", 0);
  ok(on("\"cards\"") && on("\"back\":true") && on("Higher") && on("Lower"), "a card is open and two buttons ask");
  keep("higher-deal");
  int right = 0, wrong = 0;
  for (int k = 0; k < 200 && !(right && wrong); k++) {
    play(k % 2 ? "c1" : "c2", 0);
    if (on("Right!") && !right++) keep("higher-right");
    if (on("Wrong.")) { if (!wrong++) keep("higher-wrong"); play("c1", 0); }
  }
  ok(right && wrong, "both ends of a guess are seen");
  tap("screen_closed", "", 0);

  tap("home_tap", g[1], 0);
  play("c1", 0);
  ok(on("\"number\"") && on("\"value\":50"), "the first guess stands in the middle");
  keep("guess-first");
  for (int k = 0; k < 6 && on("\"id\":\"n\""); k++) {
    play("n", (int)val("\"value\":"));
    if (k == 1 && on("\"id\":\"n\"")) keep("guess-third");
  }
  ok(on("it is!") || on("last try"), "five tries end the round");
  keep("guess-end");
  tap("screen_closed", "", 0);

  tap("home_tap", g[3], 0);
  keep("rats-pick");
  ok(on("Pays 4 times") && on("\"color\":\"#0E7490\""), "a rat has its odds and its colour");
  play("c3", 0);
  ok(on("\"quick\"") && on("Place the bet") && on("Pick another rat"), "the bet is picked, not typed");
  keep("rats-bet");
  play("n", 25);
  ok(on("\"race\"") && on("\"me\":true") && on("\"after\":6150"), "the race runs before its end is told");
  ok(strstr(page[1], "\"chips\"") > strstr(page[1], "\"race\""), "the coins do not tell the end either");
  keep("rats-race");
  tap("screen_closed", "", 0);

  tap("home_tap", g[0], 0);
  keep("cinder-start");
  play("c1", 0);
  keep("cinder-square");
  play("c1", 0);
  keep("cinder-wood");
  for (int k = 0; k < 300 && !on("\"label\":\"You\""); k++) {
    if (on("Look for a fight")) { play("c1", 0); continue; }
    tap("restart", "", 0);
    play("again", 0); play("c1", 0); play("c1", 0);
  }
  ok(on("\"label\":\"You\""), "a fight shows both healths");
  keep("cinder-fight");
  play("c1", 0);
  keep("cinder-round");
  tap("restart", "", 0);
  ok(on("will be lost"), "beginning again is asked twice");
  play("stay", 0);
  tap("screen_closed", "", 0);
  ok(strstr(page[0], "Go on where you stopped") != 0, "a game in progress says so");
  keep("home-later");

  tap("home_tap", "near", 0);
  keep("near-none");
  play("start", 0);
  play("r2", 0);
  keep("near-bets");
  int raced = 0, over = 0;
  for (int k = 0; k < 600 && !over; k++) {
    ms += 1000;
    module_tick();
    if (on("\"race\"") && !raced++) keep("near-race");
    if (k % 40 == 5) play("r3", 0);
    over = on("New game");
  }
  ok(raced && over, "eight races are run and a new game is offered");
  keep("near-over");
  tap("screen_closed", "", 0);

  srand(4);
  for (int k = 0; k < 12; k++) for (int i = 0; i < 4; i++) wander(g[i], 400);
  printf("ui: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
