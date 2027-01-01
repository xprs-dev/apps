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
static char page[3][40000];           /* the last value of home and of play, and of a page through the station */
static char nextc[20];                /* the command the next line is for (`cli.next`) */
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
int32_t hal_event_unsubscribe(const char *t, uint32_t n) { (void)t; (void)n; return 0; }
int32_t hal_xprs_post(const char *j, uint32_t n, char *o, uint32_t c) { (void)j; (void)n; if (attached != 2) return 0; snprintf(o, c, "abc%03d", checks % 1000); return 1; }
int32_t hal_xprs_names(const char *q, uint32_t n, char *o, uint32_t cap) { (void)q; (void)n; (void)o; (void)cap; return 0; }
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
  fputs(!strncmp(name, "far", 3) ? page[2] : !strncmp(name, "home", 4) ? page[0] : page[1], o);
  fclose(o);
}
void hal_msg_send(const char *j, uint32_t n) {
  static char m[40000];
  if (n >= sizeof m) abort();
  memcpy(m, j, n);
  m[n] = 0;
  const char *e = js(m);
  ok(e && !*e, "what the wapp sends is JSON");
  for (int i = 0; i < 3; i++) {
    const char *h = i == 2 ? "{\"type\":\"cli.scene\",\"value\":" : i ? "{\"type\":\"ui.field.set\",\"field\":\"play\",\"value\":" : "{\"type\":\"ui.field.set\",\"field\":\"home\",\"value\":";
    if (!strncmp(m, h, strlen(h))) { strcpy(page[i], m + strlen(h)); page[i][strlen(page[i]) - 1] = 0; }
  }
  const char *c = strstr(m, "cli.next") ? strstr(m, "\"cli\":\"") : 0;
  if (c) { snprintf(nextc, sizeof nextc, "%.15s", c + 7); *strchr(nextc, '"') = 0; }
  ok(attached != 2 || !strstr(m, "cli.print") || !page[2][0] || !strstr(box, "scenes"), "a page with buttons gets no lines beside it");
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

/* Through the station: a line goes up, a page comes down. */
static void line(const char *cmd, const char *cli, const char *args) {
  nextc[0] = page[2][0] = 0;
  snprintf(box, sizeof box, "{\"command\":\"%s\",\"cli\":\"%s\",\"args\":\"%s\",\"cols\":\"80\",\"rows\":\"24\",\"scenes\":\"1\"}", cmd, cli, args);
  have = 1;
  module_handle_event();
  ok(page[2][0] != 0, "every line is answered with a page");
}
static int at(const char *w) { return strstr(page[2], w) != 0; }
static void answer(const char *args) { char c[20]; strcpy(c, nextc); ok(c[0] != 0, "the page says what its buttons are for"); line("cli.run", c, args); }
/* The button with these words. */
static void press(const char *label) {
  char w[200], id[40] = "";
  snprintf(w, sizeof w, "\"label\":\"%s", label);
  const char *p = strstr(page[2], w), *i = 0;
  ok(p != 0, label);
  for (const char *q = page[2]; p && (q = strstr(q, "\"id\":\"")) && q < p; q++) i = q;
  if (!i) return;
  snprintf(id, sizeof id, "%.30s", i + 6);
  *strchr(id, '"') = 0;
  if (!strncmp(id, "play ", 5)) line("cli.run", "play", id + 5); else answer(id);
}
/* Everything that can be tapped, at random. */
static void far_wander(int taps) {
  for (int i = 0; i < taps; i++) {
    static char ids[80][40];
    int n = 0;
    if (!nextc[0]) { ok(at("\"k\":\"tiles\""), "no question only on the page of games"); line("cli.run", "play", rand() % 4 ? "dragon" : rand() % 2 ? "rats" : "guess"); continue; }
    ok(at("\"back\":\"") && at("\"again\":\"play "), "a page knows its way back");
    if (!at("\"k\":\"input\"")) ok(!at("Type ") && !at("type say"), "no page of the station asks for typing");
    for (const char *p = page[2]; (p = strstr(p, "\"id\":\"")) && n < 80; p++) { snprintf(ids[n], 40, "%.30s", p + 6); *strchr(ids[n++], '"') = 0; }
    ok(n > 0, "every page has a button");
    const char *id = ids[rand() % (n ? n : 1)];
    if (!strcmp(id, "n")) {
      const char *p = strstr(page[2], "\"id\":\"n\"");
      long lo = atol(strstr(p, "\"min\":") + 6), hi = atol(strstr(p, "\"max\":") + 6);
      char t[24];
      snprintf(t, sizeof t, "%ld", lo + rand() % (hi - lo + 1));
      answer(t);
    } else answer(!strcmp(id, "words") ? "good evening 2 you" : id);
  }
}

int main(int argc, char **argv) {
  folder = argc > 1 ? argv[1] : 0;
  module_init();
  module_handle_event();
  ok(strstr(page[0], "Higher or Lower") && strstr(page[0], "\"Dragon\"") && strstr(page[0], "\"near\""), "the page shows the games");
  keep("home");

  /* Which tile is which: by the titles, in order. */
  static char g[4][4];
  const char *T[4] = {"\"Dragon\"", "Guess the Number", "Higher or Lower", "\"Rat Race\""};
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
  keep("dragon-start");
  play("c1", 0);
  keep("dragon-square");
  play("c9", 0);
  ok(on("Days in a row") && on("\"k\":\"year\"") && on("You fought 0 times"), "one's own numbers, with the year as a drawing");
  keep("dragon-stats"); play("c1", 0);
  play("c1", 0);
  keep("dragon-wood");
  for (int k = 0; k < 300 && !on("\"label\":\"You\""); k++) {
    if (on("Look for a fight")) { play("c1", 0); continue; }
    tap("restart", "", 0);
    play("again", 0); play("c1", 0); play("c1", 0);
  }
  ok(on("\"label\":\"You\""), "a fight shows both healths");
  keep("dragon-fight");
  play("c1", 0);
  keep("dragon-round");
  /* The tavern, the bank and the race, by tapping only. */
  for (int k = 0; k < 40 && !on("Fight monsters for gold"); k++) play(on("Run away") ? "c4" : on("Go back to town") ? "c2" : "c1", 0);
  play("c2", 0); keep("dragon-bank"); play("c2", 0); ok(on("\"id\":\"n\"") || on("The bank"), "a sum is picked"); keep("dragon-sum"); play("zero", 0);
  tap("restart", "", 0); play("again", 0); play("c1", 0); play("c7", 0); keep("dragon-tavern");
  play("c1", 0); keep("dragon-lucia"); play("c2", 0); keep("dragon-answer"); play("c1", 0);
  play("c3", 0); keep("dragon-rats"); play("c2", 0); keep("dragon-bet"); play("n", 10); ok(on("\"race\""), "the same race as on the track"); keep("dragon-race");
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

  /* A game with a new name keeps its players: the character, and what all share. */
  {
    static const struct { const char *k, *v; } was[] = {
      {"save.cinder", "story=The Wyrm of Cinder Peak\nscene=square\nslot=knife\nv=Level=4\nv=Gold=77\nv=Bank=500\nv=Attack=44\nv=Health=30\nv=MaxHealth=60\nv=Day=1\nv=Love=1\nv=Heart=2\n"},
      {"all/cinder/players", "X1OLDA,X1OLDB"}, {"all/cinder/p.X1OLDA", "seen=5;Level=3;Gold=9"}, {"all/cinder/m.X1OLDB", "Gold -= 5; say hello"}};
    nkv = 0;
    for (int i = 0; i < 4; i++) hal_kv_set(was[i].k, (uint32_t)strlen(was[i].k), was[i].v, (uint32_t)strlen(was[i].v));
    /* The story in memory is this one already: another first, so that it is loaded again. */
    attached = 2;
    snprintf(box, sizeof box, "{\"command\":\"cli.run\",\"cli\":\"play\",\"args\":\"guess\",\"cols\":\"40\",\"rows\":\"24\",\"colors\":\"256\"}"); have = 1; module_handle_event();
    snprintf(box, sizeof box, "{\"command\":\"cli.run\",\"cli\":\"play\",\"args\":\"dragon\",\"cols\":\"40\",\"rows\":\"24\",\"colors\":\"256\"}"); have = 1; module_handle_event();
    char v[7000];
    uint32_t n = hal_kv_get("save.dragon", 11, v, sizeof v - 1); v[n] = 0;
    ok(!strncmp(v, "story=Dragon\nscene=square\nslot=knife\n", 37) && strstr(v, "v=Bank=525") && strstr(v, "v=Level=4") && strstr(v, "v=Heart=2"), "the character of Cinder goes on in Dragon");
    ok(hal_kv_get("save.cinder", 11, v, sizeof v) == 0, "and is not kept twice");
    n = hal_kv_get("all/dragon/players", 18, v, sizeof v - 1); v[n] = 0;
    ok(!strcmp(v, "X1OLDA,X1OLDB,X1TEST"), "the players are still on the list");
    ok(hal_kv_get("all/dragon/p.X1OLDA", 19, v, sizeof v) > 0 && hal_kv_get("all/dragon/m.X1OLDB", 19, v, sizeof v) > 0, "with their cards and letters");
    /* The same character by tapping, through the station. */
    line("cli.open", "games", "");
    ok(at("\"id\":\"play dragon\"") && at("\"big\":true") && !at("\"near\"") && !nextc[0], "going in shows the games");
    keep("far-games");
    line("cli.run", "play", "dragon");
    keep("far-town");
    ok(at("\"text\":\"GREENHILL\",\"tone\":\"title\"") && at("\"key\":\"12\"") && at("\"label\":\"Character\"") && at("\"label\":\"Leave\""), "the town has its name, a button for each option, x and 0");
    answer("x"); keep("far-stats");
    ok(at("\"title\":\"Gold\",\"trail\":\"77\"") && at("Begin again"), "x is the character");
    ok(at("\"title\":\"Health\",\"trail\":\"60 of 60\"") && at("\"title\":\"Gold in the bank\"") && !at("MaxHealth") && !at("Raids") && !at("Charm"), "in words, and without what the story counts for itself");
    press("Begin again"); ok(at("will be lost") && at("Go on playing"), "a new character is asked for twice"); keep("far-sure");
    press("Go on playing"); ok(at("GREENHILL"), "and nothing is lost");
    press("The bank"); keep("far-bank"); ok(at("\"label\":\"Back\""), "0 is the way back");
    press("Put some gold"); keep("far-sum"); ok(at("\"id\":\"zero\",\"key\":\"0\"") && at("How much gold do you want to put") && !at("Type 0"), "what is asked stands on the page");
    press("Go back"); answer("0"); ok(at("GREENHILL"), "0 goes back to the town");
    press("The tavern"); keep("far-tavern"); press("Sit down"); keep("far-table");
    ok(at("\"label\":\"Say something\""), "there is a button to talk");
    press("Say something"); keep("far-talk"); ok(at("\"k\":\"input\"") && !strcmp(nextc, "say"), "with a box for the words");
    answer("."); ok(!at("\"k\":\"input\"") && at("THE LONG TABLE"), "the way back says nothing");
    press("Say something"); answer("good evening to all"); keep("far-said"); ok(at("good evening to all") && at("\"k\":\"rows\""), "words are on the table");
    answer("0"); answer("0"); press("The post office"); keep("far-post"); press("Write to another player"); keep("far-who"); press("X1OLDA");
    keep("far-letter"); ok(at("\"k\":\"input\"") && at("Your letter") && !strcmp(nextc, "say"), "a letter has its box");
    answer("shall we rob the camp"); keep("far-sent"); ok(at("on its way") && at("shall we rob the camp"), "it is sent and shown");
    for (int k = 0; k < 5 && !at("GREENHILL"); k++) answer("0");
    press("Your statistics"); keep("far-year"); ok(at("\"k\":\"year\"") && at("\"marks\":\""), "the year is a picture"); answer("0");
    press("The forest"); keep("far-wood");
    for (int k = 0; k < 90 && !at("\"label\":\"You\""); k++) {
      if (!nextc[0]) line("cli.run", "play", "dragon");
      else answer(at("\"id\":\"n\"") ? "zero" : "1");        /* the first choice always leads on to the forest */
    }
    ok(at("\"cols\":2") && !at("\"label\":\"Character\"") && at("\"label\":\"Leave\""), "a fight has its buttons in pairs"); keep("far-fight");
    answer("0"); ok(at("\"k\":\"tiles\"") && !nextc[0], "0 leaves for the games at once");
    line("cli.run", "play", "dragon"); keep("far-again"); ok(at("\"label\":\"You\"") && at("media/dragon/"), "and the fight is still there");
    srand(9);
    far_wander(6000);
    page[2][0] = 0;
    attached = 1;
    tap("home_tap", g[1], 0);
    tap("screen_closed", "", 0);
  }

  srand(4);
  for (int k = 0; k < 12; k++) for (int i = 0; i < 4; i++) wander(g[i], 400);
  printf("ui: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
