#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_i18n.h"
#include "../sdk/wapp_cli.h"
#include "../sdk/wapp_cli_said.h"
#include "cli.h"

#define POSTS 128
static status_row g_rows[POSTS];

static int cli_said_on(const char *room, const char *day) {
  (void)room;
  int n = status_posts(g_rows, POSTS), k = 0;
  for (int i = 0; i < n && k < CLI_SAID_MAX; i++) {
    cli_moment at = cli_moment_of(g_rows[i].ts);
    if (day[0] && !cli__eq(at.day, day)) continue;
    cli_said *s = &cli__said[k++];
    cli__cpy(s->mid, g_rows[i].mid, sizeof(s->mid));
    cli__cpy(s->who, g_rows[i].who, sizeof(s->who));
    cli__cpy(s->body, g_rows[i].body, sizeof(s->body));
    s->mine = g_rows[i].mine;
    s->at = at;
  }
  return k;
}

/* As the page's fields come: escaped. */
static const char *esc(const char *words) {
  static char e[2 * CLI_ARGS_MAX];
  e[0] = 0;
  cli__esc(e, sizeof(e), words);
  return e;
}

/* `show 13:23:59`: a post, what it answers and everything under it, by the
 * host, which holds the words. */
static void show(const char *mid) {
  static char m[4000];
  int n = status_posts(g_rows, POSTS), k = 0;
  /* Up to the first post of the conversation. */
  for (int up = 0; up < 20; up++) {
    const char *parent = "";
    for (int i = 0; i < n; i++) if (cli__eq(g_rows[i].mid, mid)) parent = g_rows[i].parent;
    int held = 0;
    for (int i = 0; i < n && parent[0]; i++) if (cli__eq(g_rows[i].mid, parent)) { mid = g_rows[i].mid; held = 1; break; }
    if (!held) break;
  }
  static const char *in[POSTS];
  in[k++] = mid;
  for (int grew = 1; grew;) {
    grew = 0;
    for (int i = 0; i < n; i++) {
      int has = 0, under = 0;
      for (int j = 0; j < k; j++) {
        if (cli__eq(in[j], g_rows[i].mid)) has = 1;
        if (g_rows[i].parent[0] && cli__eq(in[j], g_rows[i].parent)) under = 1;
      }
      if (under && !has && k < POSTS) { in[k++] = g_rows[i].mid; grew = 1; }
    }
  }
  m[0] = 0;
  cli__cat(m, sizeof(m), "{\"type\":\"cli.show\",\"mids\":[");
  for (int j = 0; j < k; j++) {
    cli__cat(m, sizeof(m), j ? ",\"" : "\"");
    cli__cat(m, sizeof(m), in[j]);
    cli__cat(m, sizeof(m), "\"");
  }
  cli__cat(m, sizeof(m), "]}");
  hal_msg_send(m, cli__len(m));
  if (k == 1) cli_print(wtr("cli.no_replies", "Nobody replied to this post yet."));
}

static void tab(const cli_t *c) {
  char day[11], time[9]; const char *rest = "";
  int whole = cli_when(c->args, day, time, &rest) && rest[0];
  cli_tab_begin();
  if (cli__eq(c->name, "like") || cli__eq(c->name, "unlike") || cli__eq(c->name, "show")) cli_offer_said("", c->args, 0);
  else if (cli__eq(c->name, "delete")) cli_offer_said("", c->args, 1);
  else if (cli__eq(c->name, "reply") || cli__eq(c->name, "edit")) {
    cli_offer_said("", c->args, cli__eq(c->name, "edit"));
    if (whole) cli_offer_people("", c->args);
  }
  else if (cli__eq(c->name, "post")) cli_offer_people("", c->args);
  cli_tab_end();
}

static void run(const cli_t *c) {
  char mid[20]; const char *rest = "";
  const char *words = "Please add your text. Example: reply 13:23:59 I agree";
  if (cli__eq(c->name, "post")) {
    if (c->args[0]) status_post(esc(c->args));
    else cli_print(wtr("cli.post_what", "Please add your text. Example: post Good morning from the hill"));
  }
  else if (cli__eq(c->name, "reply")) {
    if (!cli_find_said(c, 0, mid, sizeof(mid), &rest)) return;
    if (rest[0]) status_reply(mid, esc(rest));
    else cli_print(wtr("cli.words", words));
  }
  else if (cli__eq(c->name, "edit")) {
    if (!cli_find_said(c, 1, mid, sizeof(mid), &rest)) return;
    if (rest[0]) status_edit(mid, esc(rest));
    else cli_print(wtr("cli.words", words));
  }
  else if (cli__eq(c->name, "like")) { if (cli_find_said(c, 0, mid, sizeof(mid), &rest)) status_like(mid, 0); }
  else if (cli__eq(c->name, "unlike")) { if (cli_find_said(c, 0, mid, sizeof(mid), &rest)) status_like(mid, 1); }
  else if (cli__eq(c->name, "delete")) { if (cli_find_said(c, 1, mid, sizeof(mid), &rest)) status_unsend(mid); }
  else if (cli__eq(c->name, "show")) { if (cli_find_said(c, 0, mid, sizeof(mid), &rest)) show(mid); }
  else if (cli__eq(c->name, "find")) {
    if (c->args[0]) status_find(c->args);
    else cli_print(wtr("cli.find_what", "Type a word or a callsign. Example: find antenna"));
  }
}

int social_cli(const char *msg) {
  static cli_t c;
  if (!cli_read(msg, &c)) return 0;
  if (c.tab) tab(&c); else run(&c);
  return 1;
}
