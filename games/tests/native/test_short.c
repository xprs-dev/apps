/*
 * The short games (higher, rats, guess) played by the engine itself, many
 * times, and the parts of Storycraft they use: a typed number, a word picked
 * by a number, a text repeated, the board with places. run.sh runs it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "story.h"

const char *story_tr(const char *k, const char *en) { (void)k; return en; }

static int g_fail, g_checks;
static char g_last[32768];
static void out(const char *l) {
  if (strlen(g_last) + strlen(l) + 2 < sizeof g_last) { strcat(g_last, l); strcat(g_last, "\n"); }
}
static unsigned g_seed = 7;
static unsigned rnd(unsigned n) { g_seed = g_seed * 1103515245u + 12345u; return n ? (g_seed >> 8) % n : 0; }
static void ok(int c, const char *what) {
  g_checks++;
  if (!c) { g_fail++; printf("FAILED: %s\n---\n%s---\n", what, g_last); }
}
static int said(const char *w) { return strstr(g_last, w) != NULL; }
static int pick(int n) { g_last[0] = 0; return story_choose(n); }

static struct { char k[40]; char v[4200]; } g_all[40];
static int g_nall;
static int all_get(const char *k, char *o, unsigned cap) {
  for (int i = 0; i < g_nall; i++) if (!strcmp(g_all[i].k, k)) { snprintf(o, cap, "%s", g_all[i].v); return (int)strlen(o); }
  return 0;
}
static void all_put(const char *k, const char *v) {
  int i = 0;
  while (i < g_nall && strcmp(g_all[i].k, k)) i++;
  if (i == g_nall) { if (g_nall >= 40) return; snprintf(g_all[g_nall++].k, 40, "%s", k); }
  snprintf(g_all[i].v, sizeof g_all[i].v, "%s", v);
}

static char *g_text;
static void open_story(const char *path, const char *who) {
  FILE *f = fopen(path, "r");
  if (!f) { perror(path); exit(2); }
  fseek(f, 0, SEEK_END);
  long size = ftell(f);
  rewind(f);
  free(g_text);
  g_text = malloc((size_t)size + 1);
  g_text[fread(g_text, 1, (size_t)size, f)] = 0;
  fclose(f);
  int bad = story_load(g_text);
  if (bad) { printf("%s line %d: %s\n", path, bad, story_error()); exit(1); }
  g_nall = 0;
  story_io(out, rnd, who);
  story_shared(all_get, all_put);
  story_clock(1000000);
  story_begin();
  story_day(1);
  g_last[0] = 0;
  story_look();
}
/* The game put away and taken up again, as between two commands of a login. */
static char g_save[16384];
static void again(void) {
  ok(story_save(g_save, sizeof g_save) > 0, "it can be kept");
  ok(story_restore(g_save), "and taken up again");
  g_last[0] = 0;
  story_look();
}

static void mini(const char *what, const char *text, const char *error) {
  int bad = story_load(text);
  g_last[0] = 0;
  if (bad) out(story_error());
  ok(error ? bad && said(error) : !bad, what);
}

int main(void) {
  /* the parts */
  mini("an ask and a choice in one scene are refused",
       "# Scene: a\n## Ask: Guess 1 to 9\n- [x](#scene-a)\n## Choice:\n- [y](#scene-a)\n", "not both");
  mini("an ask without a range is refused", "# Scene: a\n## Ask: Guess\n- [x](#scene-a)\n", "an ask reads");
  mini("an ask leads to a scene", "# Scene: a\n## Ask: Guess 1 to 9\n- [x](#end)\n", "leads to a scene");
  mini("words by number and repeated text",
       "# Title: t\n# Scene: a\n## Do:\n- N = 3\n> [{N: one|two|three}] [{N + 9: one}] [{\"ab\" * N}] [{\"x\" * (N - 5)}] [{N}] [{1:  A| B}]\n## Choice:\n- [x](#scene-a)\n", 0);
  story_io(out, rnd, "X1AAAA");
  story_begin(); story_look();
  ok(said("[three] [] [ababab] [] [3] [ A]"), "words by number and repeated text: what is shown");

  /* Guess the Number: halving the range finds about 31 of 100 */
  open_story("stories/guess.md", "X1AAAA");
  ok(story_choose(9) == 0, "no such choice");
  ok(!story_restarts(), "it has nothing to begin again");
  int found = 0, rounds = 3000;
  pick(1);
  for (int g = 0; g < rounds; g++) {
    ok(story_asking() && said("Tries left: 5"), "a number is asked for");
    if (g == 0) {
      pick(0); ok(said("not in the range 1 - 100") && story_value("Tries") == 5, "0 costs no try");
      pick(101); ok(said("not in the range") && story_asking(), "101 costs no try");
      ok(!strstr(g_last, "Secret"), "the secret is not told");
      again(); ok(story_asking() && said("Tries left: 5") && said("[#########################]"), "still asking after a new login");
      g_last[0] = 0; story_stats(); ok(!said("Secret"), "stats do not tell the number");
      ok(story_save(g_save, sizeof g_save) > 0, "kept");
      for (int i = 0; i < g_nall; i++) ok(!strstr(g_all[i].v, "Secret"), "nor does the card others see");
    }
    int t = 0;
    while (story_asking() && t++ < 6) pick((int)((story_value("Low") + story_value("High")) / 2));
    ok(t <= 5, "five tries at most");
    ok(said("it is!") != said("The number was"), "found or told");
    found += said("it is!");
    if (g == 9) ok(story_value("Rounds") == 10 && said("last round"), "the tenth round is the last that counts");
    if (g == 60) ok(story_value("Found") <= 10, "later rounds do not count");
    pick(1);
  }
  printf("guess: %d of %d found\n", found, rounds);
  ok(found > rounds * 27 / 100 && found < rounds * 35 / 100, "about 31 of 100");

  /* Higher or Lower, by the best rule */
  open_story("stories/higher.md", "X1AAAA");
  long long right = 0, runs = 0, longest = 0, late = 0;
  pick(1);
  while (runs < 3000) {
    long long card = story_value("Card"), row = story_value("Streak");
    ok(card >= 1 && card <= 13, "a card of the pack");
    int up = card <= 7;
    pick(up ? 1 : 2);
    long long now = story_value("Card");
    int good = now == card || (now > card) == up;
    ok(good ? said("On the table") : said("Wrong."), "right goes on and wrong ends");
    if (good) { ok(story_value("Streak") == row + 1, "one more"); continue; }
    right += row; if (row > longest) longest = row;
    runs++;
    if (runs == 10) { late = story_value("Best"); ok(said("last streak"), "ten rows count"); }
    pick(1);
  }
  ok(story_value("Best") == late && story_value("Today") == late, "later rows do not count");
  printf("higher: %.1f in a row, longest %lld\n", (double)right / (double)runs, longest);
  again(); ok(said("On the table"), "the card is still there after a new login");

  /* Rat Race: every rat wins about as often as its price says */
  open_story("stories/rats.md", "X1AAAA");
  static const int pays[6] = {0, 3, 4, 5, 6, 8};
  int won[6] = {0};
  int day = 1;
  for (int g = 0; g < 20000; g++) {
    if (story_value("Races") >= 10 || story_value("Coins") == 0) {
      long long had = story_value("Coins"), races = story_value("Races");
      if (g % 50 == 0) { pick(1); ok(!story_asking() && story_value("Coins") == had && story_value("Races") == races, "cheering costs nothing"); }
      story_day(++day);
      ok(story_value("Coins") == 100 && story_value("Races") == 0, "a new day, a hundred coins");
    }
    int rat = 1 + (int)rnd(5);
    long long c = story_value("Coins"), bet = 1 + rnd((unsigned)(c > 50 ? 50 : c));
    pick(rat);
    ok(story_asking(), "how many coins");
    if (g == 0) {
      pick(101); ok(said("not in the range 0 - 100") && story_asking(), "not more than there is");
      again(); ok(story_asking(), "still asking after a new login");
      pick(0); ok(story_value("Races") == 0 && said("Which rat"), "0 goes back");
      pick(rat);
    }
    pick((int)bet);
    int w = (int)story_value("Won");
    won[w]++;
    ok(story_value("Coins") == c - bet + (w == rat ? bet * pays[w] : 0), "paid what was promised");
    /* The winner alone is at the line. */
    const char *f = strstr(g_last, "The finish!");
    int at = 0, first = 0, named = 0;
    for (int k = 0; f && k < 11; k++) {
      const char *e = strchr(f, '\n');
      if (k && e) {
        char l[80]; snprintf(l, sizeof l, "%.*s", (int)(e - f), f);
        /* The name stands above its track, never behind it. */
        if (k % 2) { ok(!strchr(l, '|'), "the name has a line of its own"); if (strstr(l, "1st")) named = (k + 1) / 2; }
        else {
          if (strstr(l, "~~~(_^>|")) { at++; if (k / 2 == w) first = named == w; }
          ok(strchr(l, '|') && strrchr(l, '|') - strchr(l, '|') == 26, "every track is as long");
        }
        ok(strlen(l) <= 38, "it fits a phone");
      }
      f = e ? e + 1 : 0;
    }
    ok(at == 1 && first, "one winner, the one that is paid");
  }
  printf("rats:");
  for (int k = 1; k < 6; k++) {
    double back = (double)won[k] * pays[k] / 20000.0;
    printf(" %d won %d, gives back %.2f;", k, won[k], back);
    ok(back > 0.80 && back < 1.06, "no rat is a gift");
  }
  printf("\n");

  /* The board: places, the best ten, the reader below them, nobody who never scored */
  open_story("stories/guess.md", "X1ZZZZ");
  pick(2);
  ok(said("Nobody is on the board yet"), "an empty board says so");
  char list[400] = "", k[40], v[80];
  for (int i = 0; i < 14; i++) {
    snprintf(k, sizeof k, "p.X1AA%02d", i);
    snprintf(v, sizeof v, "seen=1;Best=%d;Found=%d;Day=%d", i, i, i == 13 ? 0 : 1);
    all_put(k, v);
    strcat(list, k + 2); strcat(list, ",");
  }
  all_put("players", list);
  story_restore("story=Guess the Number\nscene=door\nv=Best=1\nv=Day=1\n");
  story_look(); pick(2);
  ok(said("  1. X1AA12: 12 found today, best day 12"), "the best of today first");
  ok(said(" 10. X1AA03") && !said("X1AA02:"), "ten are shown");
  ok(!said("X1AA00"), "nobody without a number found");
  ok(!said("X1AA13: 13"), "yesterday is not today");
  ok(said(". X1ZZZZ: 0 found today, best day 1"), "the one who reads sees their own place");

  /* A script of a million lines: 142,857 scenes in a chain, each with seven lines.
   * It loads, is walked from the first scene to one far away, and a small script
   * loads after it. One line more is refused. */
  {
    enum { SCENES = 142857 };
    char *big = malloc((size_t)SCENES * 120 + 64), *p = big;
    for (int i = 0; i < SCENES; i++)
      p += sprintf(p, "# Scene: s%d\n> You are in room %d.\n## Do:\n- Steps += 1\n## Choice:\n- [On](#scene-s%d)\n\n",
                   i, i, (i + 1) % SCENES);
    int lines = 0;
    for (char *q = big; *q; q++) lines += *q == '\n';
    ok(lines == 999999, "the long script has a million lines with its last one");
    ok(story_load(big) == 0, "a script of a million lines loads");
    story_io(out, rnd, "X1LONG");
    story_begin();
    story_look();
    for (int i = 0; i < 5000; i++) pick(1);
    ok(said("You are in room 5000."), "and is played far into it");
    ok(story_value("Steps") == 5001, "with every scene on the way");
    char kept[400];
    ok(story_save(kept, sizeof kept) > 0 && strstr(kept, "scene=s5000"), "the place is kept");
    strcpy(p, "\n\n");
    ok(story_load(big) != 0, "one line more than a million is refused");
    free(big);
    ok(story_load("# Scene: a\n> small\n## Choice:\n- [go](#scene-a)\n") == 0, "a small script loads after the long one");
    story_begin(); g_last[0] = 0; story_look();
    ok(said("small"), "and is played");
  }

  printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail != 0;
}
