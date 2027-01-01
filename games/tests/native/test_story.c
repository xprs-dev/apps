/* Native test of the Storycraft engine with the bundled game: every line of
 * the script leads somewhere, a character can be kept and brought back, and
 * a player that picks at random for a long time breaks nothing. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../story.h"

static int g_fail, g_checks, g_quiet = 1, g_lines;
static char g_last[16384];
#define CHECK(c, what) do { g_checks++; if (!(c)) { g_fail++; printf("FAIL %s\n", what); } } while (0)

static void out(const char *l) {
  g_lines++;
  if (strlen(g_last) + strlen(l) + 2 < sizeof g_last) { strcat(g_last, l); strcat(g_last, "\n"); }
  if (!g_quiet) printf("%s\n", l);
}
static unsigned g_seed = 1;
static unsigned rnd(unsigned n) { g_seed = g_seed * 1103515245u + 12345u; return n ? (g_seed >> 8) % n : 0; }
const char *story_tr(const char *k, const char *en) { (void)k; return en; }

static char *slurp(const char *p) {
  FILE *f = fopen(p, "rb");
  if (!f) { printf("cannot read %s\n", p); exit(2); }
  static char *b;
  fseek(f, 0, SEEK_END);
  long size = ftell(f);
  rewind(f);
  free(b);
  b = malloc((size_t)size + 1);
  size_t n = fread(b, 1, (size_t)size, f);
  b[n] = 0;
  fclose(f);
  return b;
}
/* How many numbered choices the last screen ended with. */
static int stolen, left;
static const char *nick(const char *n) { return !strcmp(n, "X1AAAA") ? "Benny (X1AAAA)" : 0; }
static char g_waits[200];
static void waited(int ms, int again) { char t[32]; snprintf(t, sizeof t, "%d/%d ", ms, again); strncat(g_waits, t, sizeof g_waits - strlen(g_waits) - 1); }
static char g_post_to[40], g_post_all[8000];
static int g_posts;
static int posted(const char *to, const char *text) {
  g_posts++;
  snprintf(g_post_to, sizeof g_post_to, "%s", to);
  if (strlen(g_post_all) + strlen(text) + 60 < sizeof g_post_all) { strcat(g_post_all, to); strcat(g_post_all, "<"); strcat(g_post_all, text); strcat(g_post_all, "\n"); }
  return 1;
}
static char g_mailed[24];
static void nomail(const char *who) { strcpy(g_mailed, who); out("(the conversation)"); }
/* One player there are letters with, whose last one is longer than a line. */
static const char *g_words = "";
static long long saidlast(const char *who, char *o, unsigned cap) {
  if (!g_words[0] || strcmp(who, "X1HALB")) return 0;
  snprintf(o, cap, "%s", g_words);
  return 9000000;
}
static int choices(void) {
  int n = 0;
  for (char *p = g_last; *p; p++) {
    if ((p == g_last || p[-1] == '\n') && p[0] == ' ' && p[1] == ' ' && atoi(p + 2) == n + 1) n++;
  }
  return n;
}
static void look(void) { g_last[0] = 0; story_look(); }
static int g_friend;             /* 1: the test itself answers who told them about the game */
static int pick(int n) {
  g_last[0] = 0;
  int ok = story_choose(n);
  if (!g_friend && strstr(g_last, "Who told you about this place")) { g_last[0] = 0; story_choose(1); }
  return ok;
}
/* The number of the choice whose label has [words], 0 when none. */
static int find(const char *words) {
  for (int part = 0; part < 4; part++) {
    for (char *p = g_last; (p = strstr(p, words)); p++) {
      char *q = p;
      while (q > g_last && q[-1] != '\n') q--;
      if (q[0] == ' ' && q[1] == ' ' && atoi(q + 2) > 0) return atoi(q + 2);
    }
    if (!strstr(g_last, "  9. More choices") && !strstr(g_last, "  9. Back to the first")) break;
    g_last[0] = 0;
    story_choose(9);                    /* the next part of a long list */
  }
  return 0;
}
static int said(const char *words) { return strstr(g_last, words) != NULL; }

/* What two players share, as a station keeps it. */
static struct { char k[60]; char v[4200]; } g_all[600];
static int g_nall;
static int all_get(const char *k, char *o, unsigned cap) {
  for (int i = 0; i < g_nall; i++)
    if (!strcmp(g_all[i].k, k)) { size_t n = strlen(g_all[i].v); if (n >= cap) return 0; strcpy(o, g_all[i].v); return (int)n; }
  return 0;
}
static void all_put(const char *k, const char *v) {
  for (int i = 0; i < g_nall; i++) if (!strcmp(g_all[i].k, k)) { strcpy(g_all[i].v, v); return; }
  strcpy(g_all[g_nall].k, k);
  strcpy(g_all[g_nall++].v, v);
}
static int all_drop(const char *k) {
  char t[8];
  for (int i = 0; i < g_nall; i++) if (!strcmp(g_all[i].k, k) && g_all[i].v[0]) { g_all[i].v[0] = 0; return 1; }
  (void)t; return 0;
}
static unsigned rnd0(unsigned n) { (void)n; return 0; }
/* One of two players takes the seat: what the other kept is put away. */
static char g_seat[2][8000];
static const char *g_names[2] = {"X1AAAA", "X1BBBB"};
static int g_at = -1;
static void out(const char *line);
static void seat(int who) {
  if (g_at >= 0) story_save(g_seat[g_at], sizeof g_seat[0]);
  story_io(out, rnd0, g_names[who]);
  if (g_seat[who][0]) story_restore(g_seat[who]); else story_begin();
  g_at = who;
}

/* The first line with stars behind a name, and its ink: two hex digits a character. */
static char g_inkline[400], g_inkof[800];
static int g_inkat = -1;
static void inked(const char *line, const char *ink) {
  const char *p = strstr(line, " (");
  out(line);
  while (p && (p[2] < '0' || p[2] > '9')) p = strstr(p + 1, " (");
  if (!p || g_inkline[0]) return;
  snprintf(g_inkline, sizeof g_inkline, "%s", line);
  snprintf(g_inkof, sizeof g_inkof, "%s", ink);
  g_inkat = (int)(p + 1 - line);
}

int main(int argc, char **argv) {
  const char *path = argc > 1 ? argv[1] : "stories/dragon.md";
  if (argc > 2) g_quiet = 0;
  int bad = story_load(slurp(path));
  if (bad) printf("line %d: %s\n", bad, story_error());
  CHECK(bad == 0, "the script loads");
  CHECK(strlen(story_title()) > 3, "it has a title");
  story_io(out, rnd, "X1TEST");

  /* a formula language that only calculates */
  CHECK(story_load("# Scene: a\n> hi\n## Choice:\n- [go](#scene-nowhere)\n") == 4, "a choice to a missing scene is told with its line");
  CHECK(story_load("# Scene: a\n## Do:\n- X = 7; y = X * 2\n- if y == 14: say fourteen\n- if y == 15: say fifteen\n> {2 + 3 * 4} {max(3, 9)} {10 / 0} {not 0 and 2 > 1} {Name}\n## Choice:\n- [more {X}](#scene-a) if X > 5 do X -= 5\n- [never](#scene-a) if X > 100\n") == 0, "a small script loads");
  story_begin(); look();
  CHECK(said("14 9 0 1 X1TEST"), "formulas: order, max, division by zero, logic, the name");
  CHECK(said("fourteen") && !said("fifteen"), "if runs only when true");
  CHECK(choices() == 1 && find("more 7") == 1, "a choice whose condition fails is not offered");
  pick(1);
  CHECK(story_value("X") == 7, "entering a scene runs its Do list again");

  /* a scene that is a fight, a random line with a condition, and what counts as a prize */
  CHECK(story_load("# Scene: a\n## Fight:\n- [it comes](#scene-a)\n") == 3, "a fight line that leads to a scene is refused");
  CHECK(story_load("# Player\n- Health: 10\n- Attack: 5\n# Scene: a\n## Choice:\n- [walk](#scene-w)\n"
                   "# Scene: w\n## Random:\n- 100% [a chapter](#scene-tale) if Seen == 0 and Ready\n"
                   "## Fight:\n- [It comes at you.](#opponent-rat) -> win:#scene-won; lose:#scene-a; flee:#scene-a\n"
                   "# Scene: tale\n## Do:\n- Seen = 1\n> once\n## Choice:\n- [back](#scene-a)\n"
                   "# Scene: won\n> won {Gold}\n## Choice:\n- [back](#scene-a) do Ready = 1\n"
                   "# Opponent: rat\n- Health: 9\n- Attack: 1\n- Gold: 3\n"
                   "# Action: hit\n- Label: Hit\n## Do:\n- B.Health -= Attack\n- B.Mark = 4\n"
                   "# Action: bite\n- Who: opponent\n## Do:\n- Health -= 1\n") == 0, "a script with a fight scene loads");
  story_begin(); look();
  pick(1);
  CHECK(said("It comes at you.") && find("Hit") == 1, "the scene is a fight at once, the chapter not yet due");
  pick(1); pick(1);
  CHECK(said("won 3") && story_value("Gold") == 3 && story_value("Mark") == 0, "the prize is what the opponent came with, not a note of the fight");
  pick(1); pick(1);
  CHECK(said("once") && story_value("Seen") == 1, "the chapter happens when its condition holds");
  pick(1); pick(1);
  CHECK(find("Hit") == 1, "and only once");

  /* the two fighters side by side, a shared drawing, a bar of health, a narrow screen */
  CHECK(story_load("# Player\n```\n O\n/|\\\n```\n- Health: 10\n- MaxHealth: 10\n- Attack: 2\n"
                   "# Scene: a\n```\n ~~wide~~wide~~wide~~wide~~\n```\n> here\n## Fight:\n- [It comes.](#opponent-rat) -> win:#scene-a; lose:#scene-a; flee:#scene-a\n"
                   "# Art: beast\n```\n  /\\_/\\\n ( o.o )\n  > ^ <\n```\n"
                   "# Opponent: rat\n- Name: Rat\n- Art: beast\n- Health: 9\n- Attack: 1\n"
                   "# Action: hit\n- Label: Hit\n## Do:\n- B.Health -= Attack\n"
                   "# Action: bite\n- Who: opponent\n## Do:\n- Health -= 1\n") == 0, "a script with drawings loads");
  story_size(80, 24);
  story_begin(); look();
  CHECK(said(" ~~wide~~") && said("\n         /\\_/\\\n O      ( o.o )\n/|\\      > ^ <\n"), "the character stands left of the opponent, feet on one line");
  CHECK(said("  You  [####################]  10/10\n  Rat  [####################]  9\n"), "a bar of health for each");
  pick(1);
  CHECK(said("  You  [##################--]  9/10\n  Rat  [################----]  7\n"), "the bars follow the fight");
  story_size(12, 24);
  look();
  CHECK(said("  /\\_/\\\n ( o.o )\n") && !said(" O\n") && !said("O      ("), "on a narrow screen the opponent stands alone");
  story_size(6, 24);
  story_begin(); look();
  CHECK(!said("wide") && !said("o.o") && find("Hit") == 1, "a drawing wider than the screen is left out");
  story_size(0, 0);

  /* two players on one station: the roll, an attack on one who is away, word left for them, news, talk */
  CHECK(story_load("# Player\n- Health: 10\n- MaxHealth: 10\n- Attack: 4\n- Gold: 100\n- Level: 1\n"
                   "# Players\n- Card: Level, MaxHealth, Attack, Gold, Struck\n- Rank: T.Gold\n- List: {T.Name} has {T.Gold}\n"
                   "# Scene: a\n> here {Gold}\n## Players:\n## News:\n## Talk:\n"
                   "## Attack:\n- [Rob {T.Name}](#opponent-sleeper) if T.Away >= 10 and T.Struck == 0 -> win:#scene-won; lose:#scene-a; flee:#scene-a\n"
                   "## Choice:\n- [wait](#scene-a)\n"
                   "# Scene: won\n## Do:\n- took = T.Gold / 2\n- Gold += took\n- T.Struck = 1\n"
                   "- tell Gold -= {took}; Struck = 1; say {Name} robbed you of {took}.\n- news {Name} robbed {T.Name}.\n"
                   "> took {took} from {T.Name}\n## Choice:\n- [back](#scene-a)\n"
                   "# Opponent: sleeper\n- Health: 1\n- Attack: 1\n"
                   "# Action: hit\n- Label: Hit\n## Do:\n- B.Health -= Attack\n"
                   "# Action: bite\n- Who: opponent\n## Do:\n- Health -= 1\n") == 0, "a script with other players loads");
  story_shared(all_get, all_put);
  story_clock(1000);
  seat(0); look(); seat(1); look();
  CHECK(said("X1AAAA has 100") && said("X1BBBB has 100") && said("Nothing has happened yet"), "the roll lists both, and there is no news yet");
  CHECK(choices() == 1, "one who was here a moment ago cannot be attacked");
  CHECK(!story_write("") && story_write("hello\x01 there"), "a line can be said where people talk");
  CHECK(said("X1BBBB: hello there"), "and is read there, without what is not text");
  story_clock(1000 + 900);
  look();
  CHECK(find("Rob X1AAAA") == 1 && choices() == 2 && !find("Rob X1BBBB"), "after a while away the other can be attacked, never oneself");
  pick(1);
  CHECK(said("X1AAAA") && find("Hit") == 1, "the fight is against that player by name");
  pick(1); pick(1); pick(1);
  if (!(said("You win against X1AAAA") && said("took 50 from X1AAAA"))) printf("----\n%s\n----\n", g_last);
  CHECK(said("You win against X1AAAA") && said("took 50 from X1AAAA") && story_value("Gold") == 150, "the story says what a win takes");
  pick(1);
  CHECK(said("X1BBBB robbed X1AAAA") && !find("Rob X1AAAA"), "it is in the news, and the card says at once that they were struck");
  seat(0); look();
  CHECK(said("X1BBBB robbed you of 50.") && story_value("Gold") == 50 && story_value("Struck") == 1, "the one robbed hears of it on coming back, and the gold is gone");
  CHECK(said("X1BBBB: hello there") && said("X1BBBB has 150") && said("X1AAAA has 50"), "and reads the talk and the roll as they are now");
  look();
  CHECK(!said("robbed you"), "word left is heard once");
  story_shared(0, 0);
  g_at = -1;

  /* stars behind a name, stronger monsters for them, things that are bound, boons that end
   * by themselves, the book of a player, who was met today, a new character */
  CHECK(story_load("# Player\n- Health: 20\n- MaxHealth: 20\n- Attack: 10\n- Level: 1\n- Gold: 5\n"
                   "# Players\n- Card: Level, MaxHealth, Attack, Stars\n- Star: Stars\n- Harder: Stars * 10\n- Rank: T.Level\n- List: {T.Name} is here\n"
                   "# Thing: medal\n- Name: Medal\n- Kind: prize\n- Bound: 1\n- Attack: +5\n"
                   "# Thing: coin\n- Name: Coin\n- Kind: junk\n- Luck: +1\n"
                   "# Item: sword\n- Name: Sword\n- Type: weapon\n- Price: 10\n- Attack: +3\n"
                   "# Scene: a\n> I am {Name}. A {Attack} boons {boons(Attack)} days {boondays(Attack)} bound {I.Bound}.\n"
                   "## Players:\n"
                   "## Attack:\n- [Meet {T.Name}](#opponent-sleeper) if T.Met == 0 do meet -> win:#scene-met; lose:#scene-a; flee:#scene-a\n"
                   "## Choice:\n- [boon](#scene-a) do boon Attack 7 Attack * 10 / 100\n- [star](#scene-a) do Stars += 1\n"
                   "- [rat](#opponent-rat) -> win:#scene-a; lose:#scene-a; flee:#scene-a\n"
                   "- [prize](#scene-a) do find prize\n- [junk](#scene-a) do find junk\n- [give](#scene-a) do hand\n"
                   "- [note](#scene-a) do note I had {Attack}.\n- [book](#scene-b)\n"
                   "- [renew](#scene-a) do renew Stars\n- [unboon](#scene-a) do unboon\n- [unarm](#scene-a) do unarm\n"
                   "# Scene: b\n## Book:\n## Choice:\n- [back](#scene-a)\n"
                   "# Scene: met\n## Do:\n- tell say {Name} met you.\n- tell note {Day}|{Name} met you.\n- hand\n> met {T.Name} gave {got}\n## Choice:\n- [back](#scene-a)\n"
                   "# Opponent: sleeper\n- Health: 1\n- Attack: 1\n"
                   "# Opponent: rat\n- Name: Rat\n- Health: 100\n- Attack: 10\n"
                   "# Action: hit\n- Label: Hit\n## Do:\n- B.Health -= Attack\n"
                   "# Action: bite\n- Who: opponent\n## Do:\n- Health -= 1\n") == 0, "a script with stars, boons and a book loads");
  story_shared(all_get, all_put);
  g_nall = 0;
  g_seat[0][0] = g_seat[1][0] = 0;
  story_clock(5000);
  seat(0); story_day(1); look();
  CHECK(said("I am X1AAAA. A 10 boons 0 days 0"), "no star, no boon at first");
  pick(find("boon"));
  CHECK(said("A 11 boons 1 days 7"), "a boon adds what its formula gives, for seven days");
  story_day(2); look();
  pick(find("boon"));
  CHECK(said("A 12 boons 2 days 6"), "a second one counts beside the first, and the first ends first");
  g_last[0] = 0; story_stats();
  CHECK(said("Attack +1, days left: 6") && said("Attack +1, days left: 7"), "each is listed with the days it has left");
  seat(1); story_day(2); look(); seat(0); look();
  CHECK(said("A 12 boons 2 days 6"), "boons are kept with the character");
  story_day(7); look();
  CHECK(said("A 12 boons 2 days 1") && !said("has ended"), "nothing ends before its day");
  g_last[0] = 0; story_day(8);
  CHECK(said("has ended: attack -1."), "on the eighth day the first one ends by itself, and it is said");
  look();
  CHECK(said("A 11 boons 1 days 1"), "the second does not");
  pick(find("boon"));
  CHECK(said("A 12 boons 2 days 1"), "a new one does not make the older one last longer");
  story_day(9); look();
  CHECK(said("A 11 boons 1 days 6"), "the second ends on its own day");
  pick(find("unboon"));
  CHECK(said("A 10 boons 0 days 0"), "all of them can be ended");
  pick(find("boon")); g_last[0] = 0; story_day(40);
  CHECK(said("has ended"), "after a long time away it has ended");
  look();
  CHECK(said("A 10 boons 0"), "and is gone");

  pick(find("prize")); pick(find("junk"));
  CHECK(story_value("Attack") == 15 && story_value("Luck") == 1, "things work in the bag, bound or not");
  { char b[200]; all_get("b.X1AAAA", b, sizeof b); CHECK(strstr(b, "coin") && !strstr(b, "medal"), "a bound thing is not shown to robbers"); }
  pick(find("rat"));
  CHECK(story_value("B.Health") == 100 && story_value("B.Attack") == 10, "without a star a monster is as written");
  while (find("Hit")) pick(find("Hit"));
  pick(find("star")); pick(find("star")); pick(find("star"));
  CHECK(said("I am X1AAAA (3*)."), "the stars stand behind the name");
  pick(find("rat"));
  CHECK(story_value("B.Health") == 130 && story_value("B.Attack") == 13, "three stars: every monster has 30% more health and attack");
  while (find("Hit")) pick(find("Hit"));
  pick(find("note"));
  pick(find("book"));
  CHECK(said("Today: I had 15."), "a note is in the book with its day");
  pick(1);

  story_clock(5000 + 900);
  seat(1); story_day(40); look();
  CHECK(said("X1AAAA (3*) is here") && find("Meet X1AAAA (3*)") > 0, "others see the stars in the list and in a choice");
  g_inkline[0] = 0; g_inkat = -1; story_painter(inked); look(); story_painter(0);
  CHECK(strstr(g_inkline, "X1AAAA (3*)") && g_inkat >= 0 && !strncmp(g_inkof + 2 * g_inkat, "0f0f0f0f", 8) && strncmp(g_inkof + 2 * g_inkat - 4, "0f", 2) && strncmp(g_inkof + 2 * g_inkat + 8, "0f", 2), "up to nine stars are white, and only the mark");
  pick(find("star"));
  pick(find("Meet X1AAAA"));
  CHECK(story_value("B.Health") == 20 && story_value("B.Attack") == 15, "another player is never made stronger by the stars of the one who attacks");
  while (find("Hit")) pick(find("Hit"));
  CHECK(said("met X1AAAA") && said("gave 0"), "nothing is handed over from an empty bag");
  pick(1);
  CHECK(!find("Meet X1AAAA"), "who was met today is not offered again today");
  seat(0); look();
  CHECK(said("News for you:") && said("X1BBBB (1*) met you."), "what happened while away is told under a heading");
  pick(find("book"));
  CHECK(said("Today: I had 15.") && said("Today: X1BBBB (1*) met you."), "and is written in the book, after the older line");
  pick(1);
  seat(1); look();
  CHECK(!find("Meet X1AAAA"), "also after a new login");
  story_day(41); look();
  CHECK(find("Meet X1AAAA") > 0, "the next day they can be met again");
  seat(0); story_day(41); look();
  pick(find("book"));
  CHECK(said("Yesterday: X1BBBB (1*) met you."), "the book says how long ago");
  pick(1);
  /* a bound thing is never handed over, robbed or lost with the rest */
  pick(find("give")); CHECK(story_value("Luck") == 0 && story_value("Attack") == 15, "what is handed over is the thing that is not bound");
  pick(find("give")); CHECK(story_value("Attack") == 15, "the bound thing stays");
  { static char sv[8000];
    story_save(sv, sizeof sv);
    strcat(sv, "chest=sword\nchest=medal\n");
    CHECK(story_restore(sv), "a chest with a weapon and a bound thing");
    look(); pick(find("unarm"));
    story_save(sv, sizeof sv);
    CHECK(!strstr(sv, "chest=sword") && strstr(sv, "chest=medal"), "unarm takes the weapons out of the chest, nothing else"); }
  pick(find("boon")); pick(find("renew"));
  CHECK(said("I am X1AAAA (3*). A 10 boons 0 days 0") && story_value("Gold") == 5 && story_value("Day") == 41 && story_value("Luck") == 0, "a new character keeps the values named and the day, nothing else");
  { static char sv[8000]; story_save(sv, sizeof sv); CHECK(!strstr(sv, "bag=") && !strstr(sv, "chest=") && !strstr(sv, "boon="), "no bag, no chest, no boon"); }
  for (int i = 0; i < 12; i++) pick(find("star"));
  g_inkline[0] = 0; g_inkat = -1; story_painter(inked); look(); story_painter(0);
  CHECK(strstr(g_inkline, "X1AAAA (15*)") && !strncmp(g_inkof + 2 * g_inkat, "0c0c0c0c0c", 10), "from ten stars on they are blue");
  for (int i = 0; i < 10; i++) pick(find("star"));
  g_inkline[0] = 0; g_inkat = -1; story_painter(inked); look(); story_painter(0);
  CHECK(strstr(g_inkline, "X1AAAA (25*)") && !strncmp(g_inkof + 2 * g_inkat, "0a0a0a0a0a", 10), "from twenty on green");
  story_shared(0, 0);
  g_at = -1;
  g_seat[0][0] = g_seat[1][0] = 0;
  story_io(out, rnd, "X1TEST");

  CHECK(story_load(slurp(path)) == 0, "the game loads again");
  story_begin();
  story_day(100);
  look();
  CHECK(said("What kind of fighter"), "the first scene is shown");
  CHECK(story_value("Fights") == 15, "the first day gives its fights");
  CHECK(choices() == 3, "three paths to choose from");
  pick(1);
  CHECK(said("You are in the town"), "the square after choosing a path");
  CHECK(story_value("Attack") == 12, "the Warrior begins with attack 12");
  CHECK(!find("old mine") && !find("The mountain"), "the mine and the peak are closed at level 1");

  pick(find("weapon shop"));
  pick(find("Knife"));
  CHECK(said("You do not have enough gold"), "60 gold does not buy a knife of 80");
  CHECK(story_value("Gold") == 60 && story_value("Attack") == 12, "and nothing changed");
  pick(find("Go back to town"));

  pick(find("The forest"));
  CHECK(find("Look for") > 0, "the wood offers a fight");
  g_seed = 99;
  pick(find("Look for"));
  CHECK(story_value("Fights") == 14, "looking for a fight costs one");
  for (int i = 0; i < 20 && !find("Hit"); i++) {        /* past any event of the wood */
    int c = find("Look for");
    pick(c ? c : 1);
  }
  CHECK(find("Hit") == 1 && find("Run away") > 0, "the fight offers its actions");
  CHECK(find("Power hit") > 0 && !find("Shield hit") && !find("Steal the gold"), "only the skill of the chosen path");
  CHECK(!find("potion"), "no potion offered without one");
  static char saved[8192];
  CHECK(story_save(saved, sizeof saved) > 0, "the character is kept");
  long long hp = story_value("Health");
  story_begin();
  CHECK(story_restore(saved) == 1, "and brought back");
  look();
  CHECK(story_value("Health") == hp && find("Hit") == 1, "in the same fight, with the same health");
  CHECK(story_restore("story=Another game\nscene=x\n") == 0, "a character of another game is refused");
  CHECK(story_restore(saved) == 1, "brought back again");
  look();
  int won = 0;
  for (int i = 0; i < 60 && find("Hit") == 1; i++) { pick(1); if (said("You win against")) won = 1; }
  CHECK(won || said("Everything is black"), "the fight ends");
  if (won) CHECK(said("You gain") && story_value("Experience") > 0, "a won fight pays gold and experience");

  /* a new day only once */
  long long f = story_value("Fights");
  story_day(100);
  CHECK(story_value("Fights") == f, "the same day changes nothing");
  story_day(101);
  CHECK(story_value("Fights") == 15, "the next day gives the fights back");

  /* a player that picks at random for a long time */
  int stuck = 0, over = 0, negative = 0;
  for (int run = 0; run < 30; run++) {
    g_seed = 1000u + (unsigned)run;
    story_begin();
    long long day = 1;
    story_day(day);
    look();
    for (int step = 0; step < 5000 && !story_over(); step++) {
      int c = choices();
      if (!c && !story_asking()) { stuck++; break; }
      pick(c ? 1 + (int)rnd((unsigned)c) : (int)rnd(200));
      if (story_value("Gold") < 0 || story_value("Bank") < 0 || story_value("Fights") < 0 || story_value("Potions") < 0) negative++;
      if (step % 120 == 119) { story_day(++day); look(); }
    }
    if (story_over()) over++;
  }
  CHECK(!stuck, "a scene always has a choice");
  CHECK(!over, "the world does not end by itself");
  CHECK(!negative, "gold, bank, fights and potions never go below zero");

  /* gold: all that is carried is lost, what is in the bank never is */
  g_nall = 0;
  g_at = -1;
  g_seat[0][0] = g_seat[1][0] = 0;
  story_shared(all_get, all_put);
  story_clock(100000);
  seat(0); story_day(5); look(); pick(1);
  pick(find("The bank")); pick(find("Put some gold")); 
  CHECK(story_asking(), "the bank asks how much");
  pick(1000); CHECK(story_asking() && story_value("Bank") == 0, "not more than is carried");
  pick(45);
  CHECK(story_value("Gold") == 15 && story_value("Bank") == 45 && said("THE BANK OF"), "a sum is put in the bank");
  pick(find("Take some gold")); pick(5);
  CHECK(story_value("Gold") == 20 && story_value("Bank") == 40, "and a sum is taken out");
  pick(find("Go back to town"));
  seat(1); story_clock(100000 + 3600); story_day(5); look(); pick(1);
  long long own = story_value("Gold");
  pick(find("The camp"));
  CHECK(find("Rob X1AAAA. Level 1, carries 20 gold") > 0, "one sees what a sleeper carries");
  pick(find("Rob X1AAAA"));
  for (int i = 0; i < 80 && find("Hit") == 1; i++) { pick(find("Guard")); if (find("Hit") == 1) pick(find("Power hit") ? find("Power hit") : 1); }
  int robbed = said("You take all the gold of X1AAAA");
  CHECK(robbed || said("You lose all the gold you carried"), "the robbery ends one way or the other");
  CHECK(story_value("Gold") == (robbed ? own + 20 : 0), "the winner has it all");
  seat(0); look();
  if (robbed) CHECK(said("X1BBBB robbed you") && story_value("Gold") == 0 && story_value("Bank") == 40, "all that was carried is gone, the bank is untouched");
  else CHECK(story_value("Gold") == 20 + own && story_value("Bank") == 40, "the purse of the robber is yours");
  /* Things stay in the bag of both, whoever wins. */
  for (int turn = 0; turn < 12; turn++) {
    g_nall = 0; g_at = -1; g_seat[0][0] = g_seat[1][0] = 0;
    g_seed = 300u + (unsigned)turn;
    story_clock(100000);
    seat(0); story_day(5); look(); pick(1);
    all_put("m.X1AAAA", "gain goat-bell"); look();
    all_put("m.X1AAAA", "gain red-scarf"); look();
    long long luck = story_value("Luck");
    seat(1); story_clock(100000 + 3600); story_day(5); look(); pick(1);
    all_put("m.X1BBBB", "gain copper-ring"); look();
    if (turn % 3 == 2) { all_put("m.X1BBBB", "Health = 1"); look(); }
    long long mine = story_value("Luck"), crit = story_value("Crit"), hits = story_value("Attack");
    pick(find("The camp")); pick(find("Rob "));
    for (int i = 0; i < 80 && find("Hit") == 1; i++) { pick(find("Guard")); if (find("Hit") == 1) pick(find("Power hit") ? find("Power hit") : 1); }
    if (said("You take all the gold of")) {
      CHECK(!said("out of the bag") && story_value("Luck") == mine && story_value("Crit") == crit, "a robber takes the gold, never a thing");
      seat(0); look();
      CHECK(!said("out of your bag") && story_value("Luck") == luck, "and the sleeper keeps what is in the bag");
      stolen++;
    } else if (said("You lose all the gold you carried")) {
      CHECK(!said("out of your bag") && story_value("Attack") == hits, "a robber who loses keeps their things too");
      seat(0); long long a = story_value("Attack"); look();
      CHECK(!said("lost something") && story_value("Attack") == a, "and the sleeper gets gold only");
      left++;
    }
  }
  CHECK(stolen > 0, "somebody was robbed");
  printf("  the camp: %d robbed, %d robbers lost\n", stolen, left);
  /* A player is shown as people know them. */
  g_nall = 0; g_at = -1; g_seat[0][0] = g_seat[1][0] = 0;
  story_namer(nick);
  story_clock(100000);
  seat(0); story_day(5); look(); pick(1);
  seat(1); story_clock(100000 + 3600); story_day(5); look(); pick(1);
  pick(find("The camp"));
  CHECK(find("Rob Benny (X1AAAA). Level 1") > 0, "a nickname with the callsign behind it");
  story_namer(0);
  story_shared(0, 0);
  g_at = -1;
  story_io(out, rnd, "X1TEST");

  /* The five wonders: one of each, one for each, and back to the mountain. */
  {
    static char s1[16384], text[16384];
    char *const wins[] = {"scene=hoard"};
    (void)wins;
    g_nall = 0;
    story_shared(all_get, all_put);
    for (int p = 0; p < 6; p++) {
      char who[8]; snprintf(who, sizeof who, "X1WIN%c", 'A' + p);
      story_io(out, rnd, who);
      story_clock(1000000 + p * 60);
      story_begin(); story_day(5); look(); pick(1);
      story_save(s1, sizeof s1);
      strcpy(text, s1); { char *a = strstr(text, "scene="), *b = strchr(a, '\n'); memmove(a + 11, b, strlen(b) + 1); memcpy(a, "scene=hoard", 11); }
      CHECK(story_restore(text), "in the cave"); look();
      if (p < 5) {
        CHECK(find("Take ") == 1, "one can be taken");
        pick(1);
        CHECK(said("is yours. There is only one"), "taken");
        CHECK(story_value("Candle") + story_value("Counts") + story_value("Tear") + story_value("Crown") + story_value("Hand") == 1, "one power");
        story_save(s1, sizeof s1);
        strcpy(text, s1); { char *a = strstr(text, "scene="), *b = strchr(a, '\n'); memmove(a + 11, b, strlen(b) + 1); memcpy(a, "scene=hoard", 11); }
        story_restore(text); look();
        CHECK(!find("Take ") && said("Nobody may have two"), "never a second one");
        story_save(g_seat[0], sizeof g_seat[0]);
        if (p == 0) strcpy(g_seat[1], g_seat[0]);
      } else CHECK(!find("Take ") && said("X1WINA"), "all five have an owner, and one sees who");
    }
    /* A week later the one who has been away the longest may lose it. */
    for (int p = 1; p < 5; p++) { char k[16], v[200]; snprintf(k, sizeof k, "p.X1WIN%c", 'A' + p); all_get(k, v, sizeof v); all_put(k, "seen=1604000;Level=1"); }
    story_clock(1000000 + 7 * 86400 + 600); look();
    CHECK(find("Take ") == 1 && find("Take ") + 1 == find("Go back to where"), "after a week one of them moves on");
    pick(1);
    CHECK(said("is yours"), "to the next one who killed the dragon");
    story_save(s1, sizeof s1);
    story_io(out, rnd, "X1WINA"); CHECK(story_restore(g_seat[1]), "the first one comes back"); look();
    CHECK(said("has left you while you were away") && story_value("Candle") + story_value("Counts") + story_value("Tear") + story_value("Crown") + story_value("Hand") == 0, "and has it no longer");
    /* A month without a sign: back on the mountain, whoever looks. */
    story_io(out, rnd, "X1WINF"); story_restore(s1); story_save(s1, sizeof s1);
    story_clock(1000000 + 45 * 86400);
    story_io(out, rnd, "X1LOOK"); story_begin(); story_day(50); look(); pick(1);
    pick(find("The news board")); pick(find("The five wonders"));
    { int free_ = 0; for (const char *q = g_last; (q = strstr(q, "waits on the mountain")); q++) free_++; CHECK(free_ == 5, "after a month all five wait again"); }
    pick(find("Back to the news")); CHECK(said("is back on the mountain"), "and it is in the news");
    story_io(out, rnd, "X1WINF"); CHECK(story_restore(s1), "back after a month"); look();
    CHECK(said("has left you"), "its spirit did not wait");
    /* What each can do. */
    const char *power[5] = {"Candle", "Counts", "Tear", "Crown", "Hand"};
    for (int w = 0; w < 5; w++) {
      story_shared(0, 0); g_seed = 40;
      story_begin(); story_day(1); look(); pick(1); pick(find("The forest"));
      for (int i = 0; i < 30 && !find("Hit"); i++) { int c = find("Look for"); pick(c ? c : 1); }
      story_save(s1, sizeof s1); strcat(s1, "v="); strcat(s1, power[w]); strcat(s1, "=1\nv=Health=");
      strcat(s1, w ? "15\nb=Health=900\nb=Full=900\n" : "1\nb=Health=900\nb=Attack=60\n");
      story_restore(s1); look();
      int seen = 0;
      for (int i = 0; i < 3 && find("Hit"); i++) { pick(find("Hit"));
        seen |= said(w == 0 ? "somebody lights a candle" : w == 1 ? "four times as hard" : w == 2 ? "The Tear is warm" : w == 3 ? "sees nobody" : "You hit"); }
      CHECK(seen, power[w]);
    }
    story_shared(0, 0);
  }

  /* The market: own prices, one buyer for each thing, the gold in the bank. */
  {
    static char sv[3][16384], t[16384];
    const char *nm[3] = {"X1SELL", "X1BUYA", "X1BUYB"};
    int at = -1;
#define SEAT(i) do { if (at >= 0) story_save(sv[at], sizeof sv[0]); at = i; story_io(out, rnd, nm[i]); CHECK(story_restore(sv[i]), "seated"); look(); } while (0)
#define PUT(i, more) do { strcat(sv[i], more); } while (0)
#define AT(i, sc) do { char *a = strstr(sv[i], "scene="), *b = strchr(a, '\n'); strcpy(t, b); strcpy(a, "scene=" sc); strcat(a, t); } while (0)
    g_nall = 0;
    story_shared(all_get, all_put); story_dropper(all_drop);
    for (int i = 0; i < 3; i++) {
      story_io(out, rnd, nm[i]); story_clock(5000000); story_begin(); story_day(5); look(); pick(1); story_save(sv[i], sizeof sv[0]);
      PUT(i, "v=Level=4\nv=Gold=3000\nv=Chest=1\nv=Owe=0\n");
    }
    PUT(0, "chest=spur\nchest=goat-bell\nchest=longsword\n");
    for (int i = 0; i < 3; i++) AT(i, "market");
    SEAT(0);
    CHECK(!find("My offers") && find("Sell something"), "a market with nothing in it");
    pick(find("Sell something")); pick(find("Spur of a knight"));
    CHECK(said("worth about 1500"), "what it is worth");
    pick(find("Offer it")); CHECK(story_asking(), "at which price"); pick(2000);
    CHECK(said("in the market now, for 2000 gold"), "offered");
    pick(find("Sell something else")); pick(find("Goat bell")); pick(find("Offer it")); pick(1);
    CHECK(said("for 10 gold"), "never below a quarter");
    pick(find("Sell something else")); pick(find("Long sword")); pick(find("Offer it")); pick(1600);
    pick(find("Go back to the market")); CHECK(find("My offers (3 of 5)"), "three offers");
    long long bank = story_value("Bank");
    SEAT(1);
    CHECK(find("Spur of a knight for 2000 gold") && find("From X1SELL"), "the others see them");
    pick(find("Spur of a knight for"));
    SEAT(2); pick(find("Spur of a knight for")); pick(find("Buy it"));
    long long at0 = story_value("Attack");
    CHECK(said("Spur of a knight is yours. It is in your bag") && story_value("Gold") == 1000, "one buys it");
    SEAT(1); pick(find("Buy it"));
    CHECK(said("Somebody was faster") && story_value("Gold") == 3000, "the other one does not, and pays nothing");
    pick(find("Go back to the market")); CHECK(!find("Spur of a knight for"), "it is gone from the market");
    pick(find("Long sword for")); pick(find("Buy it"));
    CHECK(said("in your chest") && story_value("Gold") == 1400, "a sword goes into the chest");
    long long hit = story_value("Attack");
    story_save(sv[1], sizeof sv[0]); AT(1, "chest"); at = -1; SEAT(1);
    pick(find("Take something out")); pick(find("Take out: Long sword")); CHECK(story_value("Attack") == hit + 52 && said("You fight with it now: Long sword"), "and is worn from there");
    SEAT(0);
    CHECK(said("X1BUYB bought this from you in the market: Spur of a knight") && story_value("Bank") == bank + 1800 + 1440, "nine tenths for each, in the bank");
    CHECK(find("My offers (1 of 5)"), "one is left");
    pick(find("My offers")); pick(find("Take back: Goat bell")); CHECK(said("in your chest again"), "taken back");
    pick(find("Go back to the market")); CHECK(!find("My offers"), "no offers");
    pick(find("Sell something")); pick(find("Goat bell")); pick(find("Sell it to the trader"));
    CHECK(said("The trader gives you 10 gold"), "or to the trader");
    (void)at0;
    /* Sending gold: to the bank of the other, with a limit for a day. */
    story_save(sv[0], sizeof sv[0]); AT(0, "bank"); PUT(0, "v=Gold=9000\n"); at = -1; SEAT(0);
    pick(find("Send gold")); pick(find("X1BUYA, level 4")); CHECK(said("At most 2000 at once"), "a limit"); pick(1500);
    CHECK(said("You sent 1500 gold to X1BUYA") && story_value("Gold") == 7500, "sent");
    pick(find("Go back to the bank")); pick(find("Send gold")); pick(find("X1BUYA")); pick(1500);
    CHECK(said("You sent 500 gold"), "no more than the limit of the day");
    SEAT(1); CHECK(said("X1SELL sent you 1500 gold") && story_value("Bank") == 2000, "it came");
    /* A chest nobody pays for: a yard sale after a week, the rest comes back or is lost. */
    story_save(sv[1], sizeof sv[0]); at = -1;
    PUT(1, "v=Bank=0\nv=Gold=0\nv=Owe=0\nv=Ahead=0\nchest=spur\nchest=tin-medal\nchest=toll-coin\n");
    SEAT(1); SEAT(2); story_clock(5000000 + 9 * 86400); story_day(14);
    story_save(sv[2], sizeof sv[0]); AT(2, "market"); at = -1; SEAT(2);
    CHECK(find("Tin medal for 30 gold"), "a tenth of the price");
    long long g0 = story_value("Gold");
    pick(find("Tin medal for")); pick(find("Buy it")); CHECK(story_value("Gold") == g0 - 30, "a bargain");
    SEAT(1);
    CHECK(said("there was a yard sale. Things that are left: ") && story_value("Bank") == 27, "the owner comes back to what is left");
    story_save(sv[1], sizeof sv[0]); CHECK(strstr(sv[1], "chest=spur") && !strstr(sv[1], "chest=tin-medal"), "without what was sold");
    at = -1; story_io(out, rnd, nm[2]); story_restore(sv[2]); AT(2, "market"); at = -1; SEAT(2);
    CHECK(find("Spur of a knight for"), "who comes back and does not pay sees the sale go on");
#undef SEAT
#undef PUT
#undef AT
    story_dropper(0); story_shared(0, 0);
  }

  /* The Hall of Heroes, the letters of the game, who brought whom, the gate. */
  {
    static char sv[3][16384], t[16384], rec[8000];
    const char *nm[3] = {"X1HALA", "X1HALB", "X1HALC"};
#define LOAD(i, sc, more) do { story_io(out, rnd, nm[i]); strcpy(t, sv[i]); { char *a = strstr(t, "scene="), *b = strchr(a, '\n'); char rest[16384]; strcpy(rest, b); strcpy(a, "scene=" sc); strcat(a, rest); } strcat(t, more); CHECK(story_restore(t), "loaded"); look(); } while (0)
#define KEEP(i) story_save(sv[i], sizeof sv[0])
    g_nall = 0; g_posts = 0; g_post_all[0] = 0; g_friend = 1;
    story_shared(all_get, all_put); story_dropper(all_drop); story_poster(posted); story_letters(nomail, saidlast);
    story_clock(9000000);
    story_io(out, rnd, nm[0]); story_begin(); story_day(5); look(); pick(1);
    CHECK(said("GREENHILL"), "the first player of all is not asked who sent them"); KEEP(0);
    story_io(out, rnd, nm[1]); story_begin(); story_day(5); look(); pick(1);
    CHECK(said("Who told you about this place"), "the second one is"); all_put("p.X1OLDT", "seen=8999999;Level=2;Kills=9"); all_put("players", "X1HALA,X1HALB,X1OLDT"); pick(2); CHECK(!find("X1OLDT"), "who played before there were days is not offered"); pick(find("X1HALA"));
    CHECK(said("Good friends") && strstr(g_post_all, "X1HALA<Dragon: I am in Greenhill now"), "and the friend hears of it");
    pick(1); KEEP(1);
    CHECK(!said("Nobody else"), "in town");
    LOAD(0, "square", "v=Kills=10\n");
    CHECK(said("X1HALB came to town because of you"), "told in the game too");
    CHECK(said("Hall of Heroes: you have place 1. Most fights won: 10"), "a place in the hall");
    CHECK(find("Answer the letter from X1HALB"), "and it can be answered");
    CHECK(find("The Hall of Heroes") > 0, "the way to the hall"); pick(find("Answer the letter"));
    CHECK(!strcmp(story_writing(), "X1HALB"), "a line to them is waited for"); story_written(1); look();
    pick(find("Go back to town")); CHECK(!find("Answer the letter"), "once answered it is gone"); KEEP(0);
    g_posts = 0; g_post_all[0] = 0;
    story_clock(9000000 + 60);
    LOAD(1, "square", "v=Kills=11\n");
    CHECK(said("X1HALA wrote you a private letter"), "a letter is announced");
    CHECK(said("Most fights won: 11. You passed X1HALA"), "passed");
    CHECK(g_posts == 1 && strstr(g_post_all, "X1HALA<Dragon: I passed you in the Hall of Heroes."), "one letter, not one for each wall");
    KEEP(1);
    LOAD(1, "square", "v=Kills=2\n"); KEEP(1); all_get("h.fights", rec, sizeof rec);
    CHECK(strstr(rec, "X1HALB 11") == rec, "a place stays when the score falls");
    LOAD(1, "hall-fights", "v=Kills=2\n"); CHECK(said("1. X1HALB, 11") && said("2. X1HALA, 10"), "the wall");
    LOAD(0, "hall-fights", ""); CHECK(said("To pass the next one you need 2 more: X1HALB"), "how far it is");
    LOAD(0, "hall", ""); if (getenv("SHOW")) printf("%s\n%s\n", g_last, g_post_all); CHECK(said("Most fights won: X1HALB, 11") && said("Best thief, in stolen gold: nobody yet"), "the first of each");
    /* Years later the names still stand there. */
    story_clock(9000000 + 900 * 86400ll); LOAD(0, "hall-fights", ""); CHECK(said("1. X1HALB, 11"), "no time takes a name away"); KEEP(0);
    /* Who does not come is left in peace: five letters, one about the hall. */
    story_clock(9000000 + 900 * 86400ll + 3600);
    g_posts = 0; g_post_all[0] = 0;
    for (int i = 0; i < 8; i++) { LOAD(0, "bank", "v=Gold=500\nv=Level=9\n"); pick(find("Send gold")); pick(find("X1HALB")); pick(1); KEEP(0); }
    CHECK(g_posts == 5 && strstr(g_post_all, "X1HALB<Dragon: I sent you 1 gold"), "five and no more");
    LOAD(1, "post", ""); CHECK(said("sent you 1 gold"), "it all came");
    pick(find("Stop the letters")); KEEP(1); g_posts = 0;
    LOAD(0, "bank", "v=Gold=500\nv=Level=9\n"); pick(find("Send gold")); pick(find("X1HALB")); pick(1); KEEP(0);
    CHECK(g_posts == 0, "and none at all to who does not want them");
    /* The post office: one line for each player there are letters with, and inside the conversation. */
    LOAD(0, "post", ""); CHECK(said("You have no letters from players yet") && !find("X1HALB"), "no letters, nobody in the list");
    g_words = "You: Sch\xc3\xb6nen Abend! Shall we rob the camp tonight, or do we go down into the mine and look for gems together?";
    story_size(46, 24);
    LOAD(0, "post", ""); CHECK(find("X1HALB: You: Sch\xc3\xb6nen Abend!") == 1, "the player and what was said last");
    { const char *p = strstr(g_last, "X1HALB: You"); while (p[-1] != '\n') p--; int w = 0; for (; *p != '\n'; p++) if (((unsigned char)*p & 0xC0) != 0x80) w++;
      CHECK(w == 46 && p[-1] == '.' && strstr(p, "\n  2. Write to another player") == p, "on one line, cut where the screen ends"); }
    pick(1); CHECK(!strcmp(g_mailed, "X1HALB") && said("(the conversation)") && !strcmp(story_writing(), "X1HALB"), "inside: the conversation, and a line to them");
    story_written(0); CHECK(story_back() && find("X1HALB: You") == 1, "Enter alone goes back to the list");
    pick(find("Write to another player")); CHECK(find("X1HALB, level"), "the others by name"); pick(find("X1HALB, level")); CHECK(!strcmp(story_writing(), "X1HALB"), "to somebody new");
    story_written(0); story_back(); pick(find("Stop the letters")); CHECK(said("does not write to you any more") && find("Send me the letters"), "stopped, and said");
    pick(find("Send me the letters")); KEEP(0); story_size(0, 0); g_words = "";
    /* Gifts do not make anybody rich in the hall. */
    LOAD(1, "square", ""); long long e0 = story_value("Earned"); KEEP(1);
    LOAD(0, "bank", "v=Gold=500\nv=Level=9\n"); pick(find("Send gold")); pick(find("X1HALB")); pick(400); KEEP(0);
    LOAD(1, "square", ""); KEEP(1); CHECK(said("sent you 400 gold") && story_value("Earned") == e0, "a gift is not earned");
    LOAD(1, "bank", "v=Gold=100\n"); long long e1 = story_value("Earned"); pick(1); KEEP(1); CHECK(story_value("Earned") <= e1 + 1, "the bank neither");
    /* Level 3 of who was brought here. */
    LOAD(0, "square", ""); long long gems = story_value("Gems"); KEEP(0);
    LOAD(1, "raised", "fresh=1\nv=Level=2\n"); CHECK(said("LEVEL 3"), "level 3"); KEEP(1);
    LOAD(0, "square", ""); CHECK(said("is level 3 now. You get a gem") && story_value("Gems") == gems + 1 && story_value("Invited") == 1, "thanked");
    KEEP(0); LOAD(1, "raised", "fresh=1\nv=Level=2\n"); KEEP(1); LOAD(0, "square", ""); CHECK(story_value("Invited") == 1, "once");
    /* The gate. */
    for (int i = 0; i < 9; i++) { char k[24], v[80]; snprintf(k, sizeof k, "p.X1GAT%d", i); snprintf(v, sizeof v, "seen=%lld;Level=1;Days=1;Kills=3", 9000000 + 900 * 86400ll); all_put(k, v); }
    { char l[200]; all_get("players", l, sizeof l); for (int i = 0; i < 7; i++) { char x[24]; snprintf(x, sizeof x, ",X1GAT%d", i); strcat(l, x); } all_put("players", l);
      LOAD(0, "gate", "fresh=1\n"); CHECK(said("9 of 10 players"), "nine this week");
      strcat(l, ",X1GAT7"); all_put("players", l); LOAD(0, "wood-won", "fresh=1\nv=Chain=0\n"); }
    LOAD(0, "board", ""); CHECK(said("The first lock of the old gate is open"), "the tenth opens it");
    story_clock(9000000 + 990 * 86400ll); LOAD(0, "gate", "fresh=1\n"); CHECK(said("of 20 players") && said("stays open"), "and it stays open");
    /* The arena: the same level or above, each once a day, five a day; nothing is taken, both are paid. */
    {
      LOAD(1, "square", "v=Level=4\nv=Attack=50\nv=Defense=8\nv=MaxHealth=160\nv=Health=160\nv=Gold=700\nv=Days=3\n"); KEEP(1);
      LOAD(0, "arena", "v=Level=3\nv=Attack=80\nv=Defense=10\nv=MaxHealth=240\nv=Health=77\nv=Gold=50\nv=Duels=5\nv=Days=3\n");
      CHECK(find("Challenge X1HALB") && said("Level 4") && !find("Challenge X1GAT") && !find("Challenge X1OLDT"), "only players of the same level or above");
      pick(find("Challenge X1HALB")); for (int i = 0; i < 200 && find("Hit"); i++) pick(find("Hit"));
      CHECK(said("The arena pays you 1600 gold") && story_value("Gold") == 1650 && story_value("Wins") == 1 && story_value("Duels") == 4 && story_value("Health") == 77, "the winner is paid and has the health they came with");
      CHECK(find("Strength: attack +2 for 7 days. You have 0 of 5") && find("Defense: defense +1") && find("Luck: luck +2"), "a blessing to choose");
      pick(find("Strength")); CHECK(said("your attack is 82") && story_value("Attack") == 82, "three percent");
      pick(find("Go back to the arena")); CHECK(!find("Challenge") && said("strength 1 of 5"), "each player once a day");
      KEEP(0);
      long long dy = story_value("Day");
      story_day(dy + 6); CHECK(story_value("Attack") == 82 && story_value("Duels") == 5, "six days later it holds, and there are five fights again");
      g_last[0] = 0; story_day(dy + 7); CHECK(said("has ended") && story_value("Attack") == 80, "after seven days it ends by itself");
      LOAD(0, "arena", "fresh=1\nv=Duels=0\n"); CHECK(!find("Challenge") && said("You fought 5 times today"), "five a day");
      LOAD(1, "square", ""); CHECK(said("News for you") && said("challenged you in the arena, and won. You lost nothing") && story_value("Gold") == 700, "who was challenged reads it, and keeps everything");
      pick(find("The arena")); CHECK(!find("Challenge"), "nobody below is offered");
      pick(find("Your fight book")); CHECK(said("Today: ") && said("challenged you, and won."), "it stands in the book"); KEEP(1);
      LOAD(0, "square", "v=Level=6\nv=Attack=500\nv=Defense=80\nv=MaxHealth=900\n"); long long bank = story_value("Bank"); KEEP(0);
      LOAD(1, "arena", "v=Attack=1\nv=Defense=0\nv=MaxHealth=10\nv=Health=10\nv=Gold=0\n");
      pick(find("Challenge X1HALA")); for (int i = 0; i < 200 && find("Hit"); i++) pick(find("Hit"));
      CHECK(said("the arena pays you 360 gold") && story_value("Gold") == 360 && story_value("Health") == 10 && story_value("Wins") == 0, "who loses gets a tenth, and loses nothing");
      KEEP(1);
      LOAD(0, "square", ""); CHECK(said("and lost. The arena puts 720 gold into your bank account") && story_value("Bank") == bank + 720, "who won while away is paid into the bank");
      KEEP(0);
    }
    /* After the dragon nobody is sent back: three roads. */
    {
      LOAD(0, "victory", "fresh=1\nv=Level=12\nv=Path=1\nv=Renown=0\nv=Dragons=0\nv=Done=0\nv=M1=0\nv=M2=0\nv=M3=0\nv=Stars=0\nv=Gold=5000\nv=Bank=300\nv=Saga=20\nv=Heart=6\nv=Love=1\nv=Met=1\nv=Trust=50\n");
      CHECK(story_value("Done") == 1 && story_value("M1") == 1 && story_value("Classes") == 1 && story_value("Level") == 12, "the dragon is dead, and nothing is taken");
      pick(find("Go down to the town")); CHECK(find("Three roads begin") && !find("Fight the dragon") && story_value("Gold") == 5000, "the first road: stay as you are");
      pick(find("Three roads begin")); CHECK(said("Classes mastered: 1 of 3") && find("Stay in Greenhill") && find("another kind of fighter") && find("The hard road"), "three roads");
      KEEP(0);
      pick(find("another kind of fighter")); pick(find("Yes. Begin again"));
      CHECK(!find("Warrior") && find("Guardian") && find("Thief"), "a class not mastered yet");
      CHECK(story_value("Level") == 1 && story_value("Gold") == 100 && story_value("Bank") == 0 && story_value("Saga") == 20 && story_value("Heart") == 6 && story_value("Stars") == 0, "level and gold go, the friends stay");
      pick(find("Guardian")); CHECK(story_value("Path") == 2 && said("GREENHILL") && find("Fight the dragon") == 0, "a guardian now, at level 1");
      LOAD(0, "reborn", "fresh=1\nv=M1=1\nv=M2=1\nv=M3=1\nv=Classes=3\n"); CHECK(find("Warrior") && find("Guardian") && find("Thief"), "who mastered all three chooses freely");
      LOAD(0, "hard", "fresh=1\n"); CHECK(said("every monster is 10% stronger"), "ten percent a star");
      pick(find("Take the hard road"));
      CHECK(story_value("Stars") == 1 && story_value("Level") == 1 && story_value("Bank") == 0 && story_value("Gold") < 1000 && story_value("Saga") == 0 && story_value("Heart") == 0 && story_value("Met") == 0 && story_value("M1") == 1, "everything goes, the star and the mastered class stay");
      pick(find("Warrior")); CHECK(said("You are on the hard road"), "the town says it");
      pick(find("The Hall of Heroes")); pick(find("Star heroes")); CHECK(said("X1HALA (1*)") && said("You carry 1 star."), "the star stands behind the name in the hall");
      KEEP(0); LOAD(0, "inn", "fresh=1\n"); pick(find("Talk to Lucia"));
      CHECK(said("Have we met"), "and Lucia does not know them any more");
    }
#undef LOAD
#undef KEEP
    g_friend = 0; story_letters(0, 0); story_poster(0); story_dropper(0); story_shared(0, 0); story_clock(0);
  }

  /* 0 goes back, one step at a time, and no menu is a dead end. */
  story_begin(); story_day(5); look(); CHECK(!story_has_back() && !story_home(), "a first question wants an answer"); pick(1);
  CHECK(said("GREENHILL") && story_home() && !story_has_back(), "the town is where one leaves");
  pick(find("The news board")); CHECK(story_has_back() && !story_home(), "a menu has a way back");
  pick(find("See all players")); g_last[0] = 0; CHECK(story_back() && said("THE NEWS BOARD"), "one step");
  pick(find("The Hall of Heroes")); pick(find("Most gold")); g_last[0] = 0; CHECK(story_back() && said("THE HALL OF HEROES"), "from a wall to the hall");
  g_last[0] = 0; CHECK(story_back() && said("GREENHILL"), "and to the town");
  CHECK(said("  7. ") && said("  8. ") && said("  9. More"), "the keys run through"); pick(find("The weapon shop")); g_last[0] = 0; CHECK(story_back() && said("GREENHILL"), "also from a long list");
  pick(find("The forest"));
  for (int i = 0; i < 40 && !find("Hit"); i++) pick(find("Look for") ? find("Look for") : 1);
  CHECK(said("  0. Leave the game") && !said("  s. "), "the way out of a fight stands in its menu");
  CHECK(find("Hit") && !story_has_back() && !story_home(), "a fight is not left by one key");

  /* Lucia: whoever looks at what she is doing wins her heart, to the wedding */
  for (int love = 1; love < 3; love++) {
    g_seed = 11;
    story_begin();
    long long d = 10;
    int parts = 0, guard = 0;
    for (; story_value("Married") == 0 && guard < 60; guard++) {
      static char s2[8192];
      story_day(++d);
      if (story_save(s2, sizeof s2) > 0) { strcat(s2, "v=Gold=9000\nv=Path=1\nv=Attack=900\nv=Defense=200\nv=Health=5000\nv=MaxHealth=5000\nv=Level=10\n"); char *sc = strstr(s2, "scene="); memmove(sc + 9, strchr(sc, '\n'), strlen(strchr(sc, '\n')) + 1); memcpy(sc, "scene=inn", 9); story_restore(s2); }
      look();
      pick(find(love == 1 ? "Talk to Lucia" : "Talk to Daniel"));
      CHECK(choices() == 5, "four things to say, or go");
      long long was = story_value("Heart"), mood = story_value("Mood");
      if (guard == 3) mood = mood % 4 + 1;          /* once the wrong one */
      pick((int)mood);
      if (story_value("Heart") > was) parts++;
      if (love == 1) CHECK(!strstr(g_last, "Daniel"), "it is about her");
      if (find("Fight him")) { pick(find("Fight him")); for (int i = 0; i < 60 && find("Hit") == 1; i++) pick(1); CHECK(said("hat") || said("under a table"), "the man in black"); }
      if (find("Quietly")) { pick(find("Quietly")); CHECK(said("Your half is") || said("one shoe"), "the job ends well or badly"); }
      if (find("Will you marry me")) { pick(find("Will you marry me")); CHECK(said("Yes. Of course yes."), "yes"); }
    }
    CHECK(parts >= 7 && story_value("Married") == 1 && story_value("Partner") == 1, "eight evenings to the wedding");
    printf("  %s: married after %d evenings\n", love == 1 ? "Lucia" : "Daniel", guard);
    story_day(++d);
    CHECK(story_value("Fights") == 18 && story_value("Help") == 1, "a home: three more fights, and somebody to call");
  }

  /* At the bar: everything is tried, as lover and as friend, to the sea and the night before the mountain.
     Runs 0 to 3 play all of it at level 12. The others stay at one level, and the story waits for them there. */
  for (int run = 0; run < 8; run++) {
    static const int lvs[8] = {12, 12, 12, 12, 1, 2, 4, 7};
    static char s3[16384];
    int love = 1 + run % 2, friends = (run / 2) % 2, lv = lvs[run], whole = run < 4;
    g_seed = 40 + (unsigned)run * 3;
    story_begin();
    long long d = 10;
    int guard = 0, wrong = 0, big = 0, hinted = 0, held = 0, days = whole ? 220 : 50;
    for (; guard < days && !(whole && story_value("Saga") == 33 && story_value("Told") == 14 && story_value("Deep") == 22 && (story_value("Married") || story_value("Home"))); guard++) {
      story_day(++d);
      if (story_save(s3, sizeof s3) > 0) {
        char more[200];
        if ((int)strlen(s3) > big) big = (int)strlen(s3);
        snprintf(more, sizeof more, "v=Gold=9000\nv=Path=1\nv=Attack=900\nv=Defense=200\nv=Health=5000\nv=MaxHealth=5000\nv=Level=%d\nv=Flowers=2\n", lv);
        strcat(s3, more);
        char *sc = strstr(s3, "scene="); memmove(sc + 9, strchr(sc, '\n'), strlen(strchr(sc, '\n')) + 1); memcpy(sc, "scene=inn", 9);
        story_restore(s3);
      }
      look();
      if (find(love == 1 ? "Talk to Lucia" : "Talk to Daniel")) {
        pick(find(love == 1 ? "Talk to Lucia" : "Talk to Daniel"));
        pick((int)story_value("Mood"));
        if (said("To come closer to")) held = 1;
        if (find("Kiss")) pick(find(friends ? "best friend" : "Kiss"));
        if (find("Then this is my home")) pick(find("Then this is my home"));
        if (find("Will you marry me")) pick(find("Will you marry me"));
        for (int i = 0; i < 60 && !find("Sit at the bar"); i++) pick(find("Fight him") ? find("Fight him") : find("The tavern") ? find("The tavern") : 1);
      }
      pick(find("Sit at the bar"));
      for (int i = 0; i < 90 && !said("You are in the town"); i++) {
        if (strchr(g_last, '{') || strchr(g_last, '}') || strstr(g_last, love == 1 ? "Daniel" : "Lucia")) { if (!wrong++) printf("BAD TEXT: %s\n", g_last); }
        if (said("Come back when Old Ben calls you a")) hinted = 1;
        if (said("Become a ")) held = 1;
        int n = choices(), c = 0;
        if (n < 1) break;
        if (find("Go with h")) c = find("Go with h");
        else if (find("Read the paper")) c = find("Read the paper");
        else if (said("first letter")) c = 2;
        else if (find("Hit")) c = find("Hit");
        else if (find("Stay at the bar")) c = i > 70 ? find("Stay at the bar") : 1 + (int)(rnd(100) % (unsigned)n);
        else if (find("Go back to the others")) c = i > 60 ? find("Go back to the others") : 1 + i % n;
        else c = 1 + (int)(rnd(100) % (unsigned)n);
        pick(c);
        if (story_value("Health") < 30) { story_save(s3, sizeof s3); strcat(s3, "v=Health=5000\n"); story_restore(s3); look(); }
      }
    }
    long long saga = story_value("Saga"), heart = story_value("Heart"), told = story_value("Told"), deep = story_value("Deep");
    CHECK(!wrong, "no open brackets, and it is about the right one");
    CHECK(big < 9000, "the character still fits where it is kept");
    if (whole) {
      CHECK(saga == 33 && story_value("Road") == 6 && told == 14 && deep == 22, "the whole story with them can be played, up to the night before the mountain");
      CHECK(friends ? story_value("Home") && !story_value("Married") : story_value("Married") && !story_value("Home"), "friends for life, or married");
      CHECK(story_value("Nick") >= 1 && story_value("Boat") >= 1 && story_value("Present") == 2, "a name, a boat and two presents");
      printf("  %s, %s: all of it after %d days, friendship %lld, %d characters kept\n", love == 1 ? "Lucia" : "Daniel", friends ? "friends" : "lovers", guard, story_value("Trust"), big);
    } else {
      /* what a level opens: 3 chapters, a heart, some stories, two deep talks */
      long long hcap = lv >= 10 ? 8 : lv >= 9 ? 7 : lv >= 7 ? 6 : lv >= 5 ? 5 : lv;
      long long tcap = 1 + 2 * (lv >= 2) + (lv >= 3) + 2 * (lv >= 4) + (lv >= 5) + (lv >= 6) + (lv >= 7);
      CHECK(saga == 3 * lv - 1, "the chapters of a level, and not one more");
      CHECK(heart <= hcap && heart >= 1, "a heart needs a level");
      CHECK(told <= tcap && deep <= 2 * (lv - 1) && told + deep >= 1, "so do the stories");
      CHECK(story_value("Trained") <= (lv > 3 ? lv - 3 : 0), "and the training");
      CHECK(story_value("Road") == (lv >= 7 ? 4 : 0), "the road waits for its level");
      CHECK(hinted && held, "they say which level they wait for");
      CHECK(!story_value("Married"), "nobody marries a beginner");
      printf("  %s at level %d for %d days: chapter %lld, hearts %lld, stories %lld + %lld, friendship %lld\n", love == 1 ? "Lucia" : "Daniel", lv, guard, saga, heart, told, deep, story_value("Trust"));
    }
  }

  /* Lucia between the chapters: a week away, a new level, a lost fight, the deep cave, and those who were further. */
  {
    static char s4[16384], t4[16384];
#define AT4(sc, more) do { strcpy(t4, s4); { char *a = strstr(t4, "scene="), *b = strchr(a, '\n'); char rest[16384]; strcpy(rest, b); strcpy(a, "scene=" sc); strcat(a, rest); } strcat(t4, "fresh=1\n" more); CHECK(story_restore(t4), "loaded"); look(); } while (0)
    g_seed = 5; story_begin(); story_day(50); look(); pick(1); story_save(s4, sizeof s4);
    /* What comes at later levels is found out, never listed. */
    AT4("together", "v=Met=1\nv=Love=1\nv=Level=1\nv=Saga=0\n");
    CHECK(find("Stay at the bar") && !said("From level") && !said("ancing") && !said("Dance") && !said("river") && !said("roof") && !said("hunting") && !said("Nico"), "nothing of later levels is told");
    AT4("together", "v=Met=1\nv=Love=1\nv=Level=8\nv=Saga=0\n");
    CHECK(find("Dance") && find("Walk by the river") && !said("roof") && !said("From level"), "what is possible now is offered, and no more");
    AT4("bar", "v=Met=1\nv=Love=1\nv=Heart=3\nv=Trust=30\nv=BarDay=41\nv=Present=1\n");
    CHECK(said("9 days") && story_value("Cold") == 1, "a week away, and she is angry"); pick(1);
    CHECK(story_value("Cold") == 0, "it is made up the same evening");
    AT4("bar", "v=Met=1\nv=Love=1\nv=Heart=1\nv=BarDay=41\nv=Present=1\n"); CHECK(story_value("Cold") == 0 && !find("should have sent a word"), "nobody is angry with a stranger");
    AT4("raised", "v=Met=1\nv=Love=1\nv=Level=1\nv=Trust=10\n");
    CHECK(said("LEVEL 2") && said("A Walker") && said("Lucia is proud of you") && story_value("Trust") == 12, "she is there at every new level");
    AT4("raised", "v=Level=1\n"); CHECK(!said("Lucia") && !said("Daniel"), "who never met them hears nothing of them");
    AT4("humbled", "v=Met=1\nv=Love=2\n"); CHECK(said("Daniel puts something cold on your eye") && said("crit +10"), "after a lost test they help");
    AT4("slain", "v=Met=1\nv=Love=1\n"); CHECK(story_value("Fell") == 50, "a lost fight is known at the bar");
    AT4("bar", "v=Met=1\nv=Love=1\nv=Fell=50\nv=BarDay=50\nv=Health=3\nv=MaxHealth=40\nv=Present=1\n"); CHECK(said("A bowl of hot soup") && story_value("Health") == 20, "soup after a lost fight");
    /* who was further before the levels counted keeps it, and skips the road already walked */
    AT4("bar", "v=Met=1\nv=Love=1\nv=Level=3\nv=Heart=8\nv=Married=1\nv=Partner=1\nv=Road=6\nv=Told=14\nv=Trust=90\nv=Saga=11\nv=BarDay=50\nv=Present=2\n");
    CHECK(story_value("Saga") == 12 && story_value("Heart") == 8 && story_value("Married") == 1 && story_value("Road") == 6, "what was reached stays");
    CHECK(said("Come back when Old Ben calls you a Soldier") && !find("Go with h"), "the next new chapter waits for its level");
    /* the deep cave, after the dragon */
    AT4("after", "v=Met=1\nv=Love=1\nv=Level=12\nv=Done=1\nv=Path=1\nv=Saga=32\nv=Trust=90\nv=Heart=8\nv=Married=1\nv=Partner=1\nv=MaxHealth=500\nv=Luck=3\n");
    CHECK(!find("deep cave"), "the cave is found from the bar first");
    AT4("bar", "v=Met=1\nv=Love=1\nv=Level=12\nv=Done=1\nv=Path=1\nv=Saga=32\nv=Trust=90\nv=Heart=8\nv=Married=1\nv=Partner=1\nv=MaxHealth=500\nv=Luck=3\nv=BarDay=50\nv=Present=2\nv=Cheered=1\n");
    CHECK(story_value("Saga") == 33 && find("Go with h"), "with the dragon dead the night before is passed over");
    pick(find("Go with h")); int fish = said("Look for the fish"), open4 = strchr(g_last, '{') != NULL;
    for (int i = 0; i < 12 && story_value("Saga") < 34; i++) { pick(1); fish |= said("Look for the fish"); open4 |= strchr(g_last, '{') != NULL; }
    CHECK(story_value("Saga") == 34 && story_value("MaxHealth") == 520 && story_value("Luck") == 8, "the deep cave is the end of their story");
    CHECK(fish && !open4, "and it is told whole");
    /* the mountain: who fights side by side is called twice */
    AT4("square", "v=Met=1\nv=Love=1\nv=Partner=1\nv=Saga=29\n"); story_day(51); CHECK(story_value("Help") == 2, "two calls a day from chapter ten");
#undef AT4
  }
  story_begin();

  /* a sensible player: how many days to each level */
  g_seed = 7;
  story_begin();
  long long day = 1;
  story_day(day);
  look();
  pick(1);
  int lastlv = 1, phase = 0, deaths = 0;
  for (int guard = 0; guard < 400000 && day < 120 && story_value("Renown") == 0; guard++) {
    int c = 0;
    long long h = story_value("Health"), mx = story_value("MaxHealth"), lv = story_value("Level");
    if (said("Everything is black")) deaths++;
    if (lv != lastlv) {
      printf("  level %lld on day %lld: attack %lld defense %lld health %lld gold %lld deaths %d\n", lv, day,
             story_value("Attack"), story_value("Defense"), mx, story_value("Gold"), deaths);
      lastlv = (int)lv;
    }
    if (find("Hit") == 1) {
      if (said("Guard now")) c = find("Guard");
      else if (h * 3 < mx && find("Drink a healing potion")) c = find("Drink a healing potion");
      else if (find("Power hit")) c = find("Power hit");
      else if (h * 4 < mx && !said("The dragon")) c = find("Run away");
      else c = 1;
    } else if (said("You are in the town")) {
      if (phase == 0) { c = find("The bank"); phase = 10; }
      else if (phase == 10) { c = find("The healer"); phase = 1; }
      else if (phase == 1) { c = find("weapon shop"); phase = 2; }
      else if (phase == 2) { c = find("armour shop"); phase = 3; }
      else if (phase == 3) { c = find("Old Ben"); phase = 4; }
      else if (phase == 4) { c = find("news board"); phase = 11; }
      else if (phase == 11) { c = find("The bank"); phase = 5; }
      else if (phase == 5 && find("The mountain") && h == mx && story_value("Potions") >= 4) { c = find("The mountain"); phase = 6; }
      else if (phase <= 6 && story_value("Fights") > 0 && h * 2 >= mx) { c = find("The forest"); phase = 0; }
      else { story_day(++day); phase = 0; look(); continue; }
    }
    else if (said("THE BANK OF")) {
      c = phase == 10 ? find("Take all my gold out") : find("Put all my gold");
      if (!c) c = find("Go back to town");
      else { pick(c); c = find("Go back to town"); }
    }
    else if ((c = find("Heal me completely"))) {}
    else if ((c = find("Heal me for all"))) {}
    else if (said("THE HEALER") && lv >= 2 && (c = find("Buy a healing potion"))) {}
    else if ((c = find("Fight the teacher"))) {}
    else if ((c = find("Take the money"))) {}
    else if ((c = find("Fight the dragon"))) {}
    else if (said("THE WEAPON SHOP") || said("THE ARMOUR SHOP")) {
      /* the dearest one that can be paid */
      int n = choices(), got = 0;
      for (int i = n - 1; i >= 1 && !got; i--) {
        pick(i);
        if (said("You now have") || said("have this already")) got = 1;
      }
      c = find("Go back to town");
    }
    else if (h * 2 >= mx && (c = find("Look for"))) {}
    else if ((c = find("Go back to town"))) {}
    else c = 1;
    if (c < 1) c = 1;
    pick(c);
  }
  if (getenv("STORY_LAST")) printf("---- the last screen:\n%s\n----\n", g_last);
  printf("  after %lld days: level %lld, renown %lld, kills %lld, deaths %d\n", day, story_value("Level"),
         story_value("Renown"), story_value("Kills"), deaths);
  CHECK(story_value("Level") >= 8, "a sensible player reaches level 8 within 120 days");

  /* The healer of Dragon: five times a day, a potion always. */
  {
    static char kept[16384], hurt[16384];
    story_load(slurp(path)); story_begin(); story_day(1); look(); pick(1);
    int heals = 0;
    for (int day = 1; day < 3; day++) {
      story_day(day); look();
      for (heals = 0; heals < 9; heals++) {
        /* Hurt again, and rich: the numbers of the kept character. */
        story_save(kept, sizeof kept);
        hurt[0] = 0;
        for (char *l = strtok(kept, "\n"); l; l = strtok(0, "\n")) {
          strcat(hurt, !strncmp(l, "v=Health=", 9) ? "v=Health=3" : !strncmp(l, "v=Gold=", 7) ? "v=Gold=5000" : l);
          strcat(hurt, "\n");
        }
        CHECK(story_restore(hurt), "the hurt character is read");
        look();
        if (find("The healer")) pick(find("The healer"));
        if (!find("Heal me completely")) break;
        pick(find("Heal me completely"));
        CHECK(story_value("Health") == story_value("MaxHealth"), "healed");
        CHECK(said("You are healed completely"), "the healer says that it is done");
        if (heals == 1) {
          static char now[16384];
          story_save(now, sizeof now);
          story_restore(hurt);
          g_last[0] = 0; story_day(day);
          CHECK(story_value("Health") == 3 && !said("full health"), "the same day heals nobody");
          g_last[0] = 0; story_day(day + 50);
          CHECK(story_value("Health") == story_value("MaxHealth") && said("You have full health"), "a new day heals completely");
          story_restore(now);
        }
      }
      look();
      CHECK(heals == 5 && said("Left today: 0") && said("needs rest") && find("Buy a healing potion"), "the healer heals five times a day, and still sells potions");
    }
  }

  /* The wise man: every trade is told, and he asks again afterwards. */
  {
    static char kept[16384], rich[16384];
    story_shared(0, 0);
    CHECK(story_load(slurp(path)) == 0, "the game with the wise man is read");
    story_io(out, rnd, "X1TEST");
    story_begin(); story_day(1); look(); pick(1);
    story_save(kept, sizeof kept);
    rich[0] = 0;
    for (char *l = strtok(kept, "\n"); l; l = strtok(0, "\n")) {
      strcat(rich, !strncmp(l, "v=Gems=", 7) ? "v=Gems=6" : !strncmp(l, "v=Level=", 8) ? "v=Level=4" : l);
      strcat(rich, "\n");
    }
    CHECK(story_restore(rich), "a character with gems is read");
    look();
    if (find("The wise man")) pick(find("The wise man"));
    static const char *const ask[] = { "One gem for attack", "One gem for defense", "One gem for health", "Three gems for luck" };
    static const char *const now[] = { "Attack", "Defense", "MaxHealth", "Luck" };
    static const char *const told[] = { "You traded a gem for attack +2", "You traded a gem for defense +1", "You traded a gem for health +6", "You traded three gems for luck +2" };
    static const int more[] = { 2, 1, 6, 2 };
    for (int i = 0; i < 4; i++) {
      long long was = story_value(now[i]);
      CHECK(find(ask[i]), "the wise man offers it");
      if (find(ask[i])) pick(find(ask[i]));
      CHECK(story_value(now[i]) == was + more[i], "a gem makes stronger");
      CHECK(said(told[i]) && said("THE WISE MAN"), "the trade is told, and the wise man asks again");
    }
    CHECK(story_value("Gems") == 0 && !find("One gem for"), "all six gems are traded");
  }

  /* The bag: eight things that work, one of each, from their level on. */
  {
    static char kept[16384];
    story_shared(0, 0);
    CHECK(story_load(slurp(path)) == 0, "the game with things is read");
    g_seed = 5;
    story_io(out, rnd, "X1TEST");
    story_begin(); story_day(1); look(); pick(1);
    long long at = story_value("Attack"), de = story_value("Defense"), hp = story_value("MaxHealth");
    CHECK(story_save(kept, sizeof kept) > 0, "kept");
    /* As if they had come in one after the other. */
#define GIVE(id) do { story_save(kept, sizeof kept); g_nall = 0; story_shared(all_get, all_put); \
      all_put("m.X1TEST", "gain " id); look(); story_shared(0, 0); } while (0)
    GIVE("copper-ring");
    CHECK(story_value("Attack") == at + 2, "a ring works at once");
    GIVE("copper-ring");
    CHECK(story_value("Attack") == at + 2, "the same twice works once");
    GIVE("baker-glove");
    CHECK(story_value("MaxHealth") == hp + 4 && story_value("Health") == hp + 4, "health grows with it");
    GIVE("tin-medal");
    CHECK(story_value("Defense") == de, "a thing of level 4 does nothing at level 1");
    CHECK(story_save(kept, sizeof kept) > 0 && strstr(kept, "bag=copper-ring") && strstr(kept, "idle=tin-medal"), "the bag is kept");
    story_begin();
    CHECK(story_restore(kept) && story_value("Attack") == at + 2 && story_value("MaxHealth") == hp + 4, "and comes back, counted once");
    look();
    CHECK(story_value("Attack") == at + 2, "looking adds nothing");
    pick(find("Your bag"));
    CHECK(said("You have 4 of 8 things") && find("Copper ring. attack +2"), "the bag shows what is in it");
    pick(find("Copper ring"));
    CHECK(said("scratched it out again") && find("Throw it away"), "a thing has its story");
    pick(find("Throw it away"));
    CHECK(said("You throw it away: Copper ring") && story_value("Attack") == at + 2, "one ring gone, the other works now");
    pick(find("Look at the other")); pick(find("Tin medal"));
    CHECK(said("It works from level 4"), "it says from when it works");
    pick(find("Look at the other")); pick(find("Copper ring")); pick(find("Throw it away"));
    CHECK(story_value("Attack") == at, "without a ring all is as before");
    pick(find("Look at the other")); pick(find("Glove of a baker")); pick(find("Throw it away"));
    CHECK(story_value("MaxHealth") == hp && story_value("Health") == hp, "and the health too");
    GIVE("goat-bell"); GIVE("rope-belt"); GIVE("wolf-tooth"); GIVE("toll-coin"); GIVE("crow-feather"); GIVE("spur"); GIVE("ember-ring");
    CHECK(story_value("Luck") == 1 && story_value("Crit") == 2 && story_value("Defense") == de + 1, "eight things, three of them for this level");
    GIVE("copper-ring");
    CHECK(story_value("Attack") == at, "no room for a ninth");
    pick(find("Look at the other"));
    CHECK(find("Your bag is full") == 1, "it waits, and says so");
    pick(1);
    CHECK(said("You hold it in your hand: Copper ring") && find("Leave this behind: Goat bell"), "what is left behind can be chosen");
    CHECK(story_save(kept, sizeof kept) > 0 && story_restore(kept), "kept in the middle of it");
    look();
    pick(find("Leave this behind: Goat bell"));
    CHECK(story_value("Luck") == 0 && story_value("Attack") == at + 2 && said("Goat bell"), "the bell for the ring");
    GIVE("goat-bell");
    pick(find("Look at the other")); pick(1); pick(find("Leave the new one"));
    CHECK(story_value("Luck") == 0 && story_value("Attack") == at + 2 && said("Goat bell"), "or the new one stays behind");
    pick(find("Look at the other"));
    CHECK(!find("Your bag is full"), "nothing waits any more");
    /* The chest: safe, asleep, and paid for every day. */
    story_begin(); story_day(1); look(); pick(1);
    at = story_value("Attack");
    GIVE("copper-ring"); GIVE("goat-bell");
    pick(find("The tavern")); pick(find("Rent a chest"));
    CHECK(said("one very old woman") && find("The first day costs 10 gold"), "a chest is offered");
    pick(find("Take the chest"));
    CHECK(story_value("Chest") == 1 && story_value("Gold") == 50 && said("0 of 30 things"), "and rented");
    CHECK(said("The chest is yours") && said("Your bag and your chest") && find("Put something into the chest") == 1, "and says at once how it is used");
    pick(find("Put something into the chest")); pick(find("Put in: Copper ring"));
    CHECK(said("It is in the chest now: Copper ring. 1 of 30") && find("Put in: Goat bell"), "one key for each thing, and the list again");
    pick(find("That is all"));
    CHECK(story_value("Attack") == at && said("1 of 30 things in your chest, and 1 of 8"), "what lies there does nothing");
    pick(find("Take something out")); CHECK(find("Take out: Copper ring") > 0, "and it can be taken out");
    CHECK(story_save(kept, sizeof kept) > 0 && strstr(kept, "chest=copper-ring") && story_restore(kept), "and is kept");
    look();
    CHECK(find("Take out: Copper ring") > 0, "it still lies there");
    pick(find("Take out: Copper ring"));
    CHECK(story_value("Attack") == at + 2 && said("It is in your bag now: Copper ring") && !find("Take something out"), "back in the bag it works");
    pick(find("Put something into the chest")); pick(find("Put in: Copper ring")); pick(find("That is all"));
    CHECK(!find("Give the chest back"), "a chest with something in it is not given back");
    g_last[0] = 0; story_day(3); look();
    CHECK(story_value("Owe") == 0 && story_value("Gold") == 30 + 15 * 0, "two days cost twenty");
    pick(find("Go back to the bar")); pick(find("Go back to town")); pick(find("The bank")); pick(find("Put all my gold"));
    story_day(5); look();
    CHECK(story_value("Bank") == 10 && story_value("Gold") == 0, "it is taken from the bank");
    story_day(12); look();
    CHECK(story_value("Bank") == 0 && story_value("Owe") == 6, "until there is no more");
    pick(find("Go back to town")); pick(find("The tavern")); pick(find("Your chest upstairs"));
    CHECK(said("It is locked") && !find("Take something out") && !find("Put something in"), "then it is locked");
    CHECK(story_save(kept, sizeof kept) > 0, "kept");
    { static char rich[16384]; strcpy(rich, kept); strcat(rich, "v=Gold=500\n"); CHECK(story_restore(rich), "with gold again"); look();
      pick(find("Pay what I owe"));
      CHECK(story_value("Owe") == 0 && story_value("Gold") == 440 && find("Take something out"), "paid, it opens");
      pick(find("Pay one week ahead"));
      CHECK(story_value("Ahead") == 7 && story_value("Gold") == 370, "a week ahead");
      story_day(17); look();
      CHECK(story_value("Ahead") == 2 && story_value("Gold") >= 370, "and nothing more to pay in it"); }
    story_restore(kept); g_last[0] = 0; story_day(21); look();
    CHECK(story_value("Chest") == 0 && !find("Take something out"), "after two weeks without rent all is gone");
    /* A full bag: the new thing, or an old one, goes to the chest from where one stands. */
    story_begin(); story_day(1); look(); pick(1);
    story_save(kept, sizeof kept);
    { static char full[16384]; strcpy(full, kept);
      strcat(full, "scene=bagfull\nv=Chest=1\nv=Chain=2\nv=Fights=9\nbag=copper-ring\nidle=copper-ring\nbag=goat-bell\nbag=toll-coin\nbag=tin-medal\nbag=spur\nidle=spur\nidle=spur\nleft=hair-pin\n");
      strcat(full, "fresh=1\n");        /* the scene is entered, not only looked at */
      CHECK(story_restore(full), "a full bag, and one more found"); look();
      CHECK(said("Your chest in the tavern has room: 0 of 30") && find("Send the new one to your chest: Lucky hair pin") == 1, "the chest is offered first");
      pick(1);
      CHECK(said("It is in your chest now: Lucky hair pin. 1 of 30") && said("8 of 8 in your bag") && find("Go on in the forest"), "sent, and on in the forest");
      CHECK(story_restore(full), "again"); look();
      pick(find("Take it, and send something else")); CHECK(find("Send this to your chest: Copper ring. attack +2 (does nothing now)") == 2, "what does nothing is marked");
      pick(2);
      CHECK(said("It is in your chest now: Copper ring") && said("8 of 8 in your bag"), "the new one took its place");
      pick(find("Look into your bag")); CHECK(find("Lucky hair pin") && find("Your chest. Put things in or take them out (1 of 30)"), "in the bag, and the way to the chest stands there");
      strcpy(kept, full); strcat(kept, "v=Chest=0\n"); CHECK(story_restore(kept), "without a chest"); look();
      CHECK(said("With a chest in the tavern you could keep") && find("Leave this behind: Goat bell") && !find("Send the new one"), "it says what would help"); }
#undef GIVE
    /* One's own numbers: every fight, every day, and the year as a picture. */
    story_begin(); story_day(20800); look(); pick(1);
    CHECK(find("Your statistics. 1 day in a row"), "the statistics stand in the town");
    pick(find("Your statistics"));
    CHECK(said("This is the first day of your first run") && said("You fought 0 times") && said("Mon ") && said("Sun "), "a first day");
    story_day(20801); story_day(20802); story_day(20803); look();
    CHECK(said("in a row: ") || said("Your longest run: 4 days, from 13 December 2026 to 16 December 2026"), "four days, with their dates");
    CHECK(said("That is the one you are in now"), "and it is the one now");
    story_day(20806); look();
    CHECK(said("You have been here 1 day in a row") && said("Your longest run: 4 days, from 13 December") && said("4 more days in a row"), "a missed day begins a new one, the longest stays");
    CHECK(story_save(kept, sizeof kept) > 0 && strstr(kept, "year=20806:1111001\n"), "one sign for each day");
    { static char old[16384]; strcpy(old, kept);
      CHECK(story_restore(kept), "kept"); g_last[0] = 0; story_look(); CHECK(said("Your longest run: 4 days"), "and read again");
      /* Somebody who played before the counting began. */
      *strstr(old, "year=") = 'X';
      strcat(old, "scene=square\nfresh=1\nv=V3=0\nv=Best=0\nv=Kills=40\nv=Wins=3\nv=Streak=12\nv=Days=30\n");
      CHECK(story_restore(old), "an old character"); look(); pick(find("Your statistics"));
      CHECK(said("Your longest run: 12 days") && said("before 19 December 2026: won 40") && said("is written down since 19 December 2026"), "their days in a row and their fights count");
      CHECK(story_save(kept, sizeof kept) > 0 && strstr(kept, "year=20806:111111111111\n"), "and stand in the year"); }
  }

  /* A story that takes its time: told in order, and never on a screen. */
  {
    static const char slow[] = "# Title: Slow\n# Scene: a\n## Do:\n- N = 1\n- frame\n>| one\n## Do:\n- pause 2.5 again\n>| two\n"
      "## Do:\n- pause 1\n- if N == 2: pause 9\n- say three\n## Choice:\n- [on](#scene-a)\n# Stats:\n- N: 0\n";
    g_waits[0] = 0;
    CHECK(story_load(slow) == 0, "a story with pauses is read");
    story_pauser(waited);
    story_begin(); look();
    CHECK(!strcmp(g_waits, "0/0 2500/1 1000/0 "), "frame, 2.5 seconds again, one second; none for a condition that is false");
    story_pauser(0);
  }

  /* The shops buy: what is worn, and what lies in the chest. */
  {
    static const char shop[] = "# Title: Shop\n# Scene: a\n> Shop.\n## Choice:\n- [Sell](#scene-s) if owned(weapon) > 0\n"
      "- [Axe](#item-axe)\n- [Coat](#item-coat)\n- [Club](#item-club)\n-< [out](#scene-a)\n"
      "# Scene: s\n> Which?\n## Worn:\n- [Worn {I.Name}](#scene-d) if I.weapon\n## Chest:\n- [Kept {I.Name}](#scene-d) if I.weapon and Owe == 0\n"
      "## Choice:\n-< [back](#scene-a)\n"
      "# Scene: d\n## Do:\n- scrap\n- if got: Gold += I.Price / 2\n- go #scene-a\n"
      "# Item: axe\n- Name: Axe\n- Type: weapon\n- Price: 100\n- Attack: +5\n"
      "# Item: club\n- Name: Club\n- Type: weapon\n- Price: 40\n- Attack: +2\n"
      "# Item: coat\n- Name: Coat\n- Type: armour\n- Price: 60\n- Defense: +3\n"
      "# Player\n- Gold: 1000\n- Attack: 1\n- Defense: 1\n- Chest: 1\n- Owe: 0\n";
    CHECK(story_load(shop) == 0, "the shop loads");
    story_begin(); look();
    CHECK(!find("Sell"), "nothing to sell, no such choice");
    pick(find("Coat"));
    CHECK(!find("Sell"), "a coat is nothing for the weapon shop");
    pick(find("Axe")); pick(find("Sell"));
    CHECK(find("Worn Axe") == 1 && !find("Coat") && !find("Kept"), "only the weapon is offered");
    pick(find("Worn Axe"));
    CHECK(story_value("Gold") == 890 && story_value("Attack") == 1 && story_value("Defense") == 4 && !find("Sell"),
          "half the price, and what it gave is gone");
    pick(find("Axe")); pick(find("Club")); pick(find("Sell"));
    CHECK(find("Worn Club") && find("Kept Axe"), "worn and in the chest");
    pick(find("Kept Axe"));
    CHECK(story_value("Gold") == 890 - 140 + 50 && story_value("Attack") == 3, "out of the chest, the worn one stays");
    pick(find("Sell"));
    CHECK(find("Worn Club") && !find("Kept"), "it is sold only once");
  }

  /* A shop says what is worn now, and marks it in its list. */
  {
    static const char shop[] = "# Title: Shop\n# Scene: a\n> Shop.\n"
      ">+ {worn(weapon): In your hand: }{Worn.weapon}{worn(weapon): , }{Worn.weapon.Gives}{1 - worn(weapon): Bare hands}.\n"
      "> Coat: [{Worn.armour}] [{Worn.armour.Gives}]\n"
      "## Choice:\n- [Axe ({1 + worn(axe): 100 gold|yours})](#item-axe)\n- [Club ({1 + worn(club): 40 gold|yours})](#item-club)\n"
      "- [Ring ({1 + worn(ring-mail): 60 gold|yours})](#item-ring-mail)\n-< [out](#scene-a)\n"
      "# Item: axe\n- Name: Axe\n- Type: weapon\n- Price: 100\n- Attack: +5\n- Luck: +1\n"
      "# Item: club\n- Name: Club\n- Type: weapon\n- Price: 40\n- Attack: +2\n"
      "# Item: ring-mail\n- Name: Ring armour\n- Type: armour\n- Price: 60\n- Defense: +3\n"
      "# Player\n- Gold: 1000\n- Attack: 1\n- Defense: 1\n- Luck: 0\n- Chest: 1\n- Owe: 0\n";
    CHECK(story_load(shop) == 0, "the shop with what is worn loads");
    story_begin(); look();
    CHECK(said("Bare hands.") && !said("In your hand") && said("Coat: [] []"), "nothing is worn: the shop says so");
    CHECK(find("Axe (100 gold)") && find("Club (40 gold)") && find("Ring (60 gold)"), "every price is shown");
    pick(find("Club")); look();
    CHECK(said("In your hand: Club, attack +2.") && !said("Bare hands"), "the weapon in the hand, with what it gives");
    CHECK(find("Club (yours)") && find("Axe (100 gold)") && said("Coat: [] []"), "it is marked in the list, the others are not");
    pick(find("Axe")); look();
    CHECK(said("In your hand: Axe, attack +5, luck +1.") && find("Axe (yours)") && find("Club (40 gold)"),
          "a new weapon takes its place: the old one in the chest is not worn");
    pick(find("Ring")); look();
    CHECK(said("Coat: [Ring armour] [defense +3]") && find("Ring (yours)") && find("Axe (yours)"), "one of each type, an id with a hyphen too");
    CHECK(story_value("Gold") == 1000 - 40 - 100 - 60, "asking what is worn costs nothing");
  }

  /* One key for each choice, however many there are. */
  {
    static const char many[] = "# Title: Many\n# Scene: a\n> Pick.\n## Choice:\n"
      "- [c1](#scene-a) do N = 1\n- [c2](#scene-a) do N = 2\n- [c3](#scene-a) do N = 3\n- [c4](#scene-a) do N = 4\n"
      "- [c5](#scene-a) do N = 5\n- [c6](#scene-a) do N = 6\n- [c7](#scene-a) do N = 7\n- [c8](#scene-a) do N = 8\n"
      "- [c9](#scene-a) do N = 9\n- [c10](#scene-a) do N = 10\n-< [out](#scene-a) do N = 99\n"
      "# Stats:\n- N: 0\n";
    char k[16];
    story_load(many);
    story_begin(); look();
    CHECK(story_keys(k, sizeof k) == 9 && find("c8") == 8 && !strstr(g_last, "c9") && strstr(g_last, "  9. More choices\n  x. Look at your character\n  0. out"), "eleven choices: eight and the rest");
    CHECK(pick(9) && find("c9") == 1 && find("out") == 3 && story_keys(k, sizeof k) == 4 && !strcmp(k, "1239") && !strstr(g_last, "  0."), "9 shows the rest");
    CHECK(!pick(4), "a key without a choice does nothing");
    CHECK(pick(1) && story_value("N") == 9 && find("c1") == 1, "the rest can be chosen, and the next page begins at the start");
    g_last[0] = 0; CHECK(story_has_back() && story_back() && story_value("N") == 99, "0 is the way out, also when it stands on the next page");
    CHECK(pick(9) && pick(9) && strstr(g_last, "  1. c1"), "9 again comes back to the first");
  }

  printf("%d checks, %d failed, %d lines written\n", g_checks, g_fail, g_lines);
  return g_fail ? 1 : 0;
}
