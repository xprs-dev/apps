/*
 * play.c -- play a Storycraft file on your own computer, to try a story
 * while writing it. Not part of the wapp.
 *
 *   sh tools/play.sh stories/dragon.md [save file]
 *
 * Type the number of a choice. Other words: look, stats, sleep (the next
 * day begins), new (a new character), say and a line, quit. With a save
 * file the character is kept between runs, as on a station.
 *
 * Several players: give each a name (PLAYER=X1AAAA), a save file of their
 * own and one folder they share (SHARED=/tmp/town). AHEAD=900 sets the clock
 * of this run 900 seconds ahead, so the others have been away for a while.
 *
 * COLUMNS and LINES say how large the terminal is, PLAIN=1 leaves the colours
 * out, SEED=7 plays the same luck again. The pictures come from the .art file
 * beside the story.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../story.h"

const char *story_tr(const char *k, const char *en) { (void)k; return en; }
static int g_w = 80;
static void hued(const char *s, const char *ink, int n) {
  char now[3] = "00";
  for (int i = 0; i < n; i++) {
    if (ink && strncmp(now, ink + 2 * i, 2)) {
      memcpy(now, ink + 2 * i, 2);
      if (!strcmp(now, "00")) printf("\033[0m"); else printf("\033[38;5;%ldm", strtol(now, 0, 16));
    }
    putchar(s[i]);
  }
  puts(strcmp(now, "00") ? "\033[0m" : "");
}
/* Lines are folded at spaces, as a station does. */
static void out_ink(const char *s, const char *ink) {
  while ((int)strlen(s) > g_w) {
    int cut = g_w;
    while (cut > 0 && s[cut] != ' ') cut--;
    if (!cut) break;
    hued(s, ink, cut);
    s += cut + 1;
    if (ink) ink += 2 * (cut + 1);
  }
  hued(s, ink, (int)strlen(s));
}
static void out(const char *s) { out_ink(s, 0); }
static unsigned rnd(unsigned n) { return n ? (unsigned)rand() % n : 0; }

static const char *g_dir;
static void path_of(char *p, size_t cap, const char *key) {
  snprintf(p, cap, "%s/%s", g_dir, key);
  for (char *q = p + strlen(g_dir) + 1; *q; q++) if (*q == '/') *q = '_';
}
static int sh_get(const char *key, char *o, unsigned cap) {
  char p[600];
  if (!g_dir) return 0;
  path_of(p, sizeof p, key);
  FILE *f = fopen(p, "r");
  if (!f) return 0;
  size_t n = fread(o, 1, cap, f);
  fclose(f);
  o[n < cap ? n : 0] = 0;
  return n < cap ? (int)n : 0;
}
static void sh_put(const char *key, const char *v) {
  char p[600];
  if (!g_dir) return;
  path_of(p, sizeof p, key);
  FILE *f = fopen(p, "w");
  if (!f) return;
  fputs(v, f);
  fclose(f);
}
static long long clock_now(void) { const char *a = getenv("AHEAD"); return (long long)time(0) + (a ? atoll(a) : 0); }

static char *g_text, g_save[16384];
static const char *g_file;
static long long g_day;

static void keep(void) {
  if (!g_file) return;
  FILE *f = fopen(g_file, "w");
  if (!f) return;
  if (!story_over() && story_save(g_save, sizeof g_save) > 0) fprintf(f, "day=%lld\n%s", g_day, g_save);
  fclose(f);
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "play <story.md> [save file]\n"); return 2; }
  FILE *f = fopen(argv[1], "r");
  if (!f) { perror(argv[1]); return 2; }
  fseek(f, 0, SEEK_END);
  long size = ftell(f);
  rewind(f);
  g_text = malloc((size_t)size + 1);
  if (!g_text) { fprintf(stderr, "%s is too long for this computer\n", argv[1]); return 2; }
  size_t n = fread(g_text, 1, (size_t)size, f);
  fclose(f);
  g_text[n] = 0;
  int bad = story_load(g_text);
  if (bad) { fprintf(stderr, "%s line %d: %s\n", argv[1], bad, story_error()); return 1; }
  const char *who = getenv("PLAYER");
  srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : (unsigned)time(0));
  if (getenv("COLUMNS")) g_w = atoi(getenv("COLUMNS"));
  story_size(g_w, getenv("LINES") ? atoi(getenv("LINES")) : 24);
  static char art[400000], file[600];
  snprintf(file, sizeof file, "%s", argv[1]);
  if (strlen(file) > 3) strcpy(file + strlen(file) - 3, ".art");
  if ((f = fopen(file, "r"))) { art[fread(art, 1, sizeof art - 1, f)] = 0; fclose(f); story_art(art); }
  if (!getenv("PLAIN")) story_painter(out_ink);
  story_io(out, rnd, who ? who : "you");
  g_dir = getenv("SHARED");
  story_shared(sh_get, sh_put);
  story_clock(clock_now());
  g_file = argc > 2 ? argv[2] : 0;
  g_day = (long long)(time(0) / 86400);
  int had = 0;
  if (g_file && (f = fopen(g_file, "r"))) {
    n = fread(g_save, 1, sizeof g_save - 1, f);
    fclose(f);
    g_save[n] = 0;
    char *body = g_save;
    if (!strncmp(g_save, "day=", 4)) {
      g_day = atoll(g_save + 4);
      body = strchr(g_save, '\n');
      body = body ? body + 1 : g_save + n;
    }
    static char copy[16384];
    strcpy(copy, body);
    had = *copy && story_restore(copy);
  }
  out(story_title());
  out(story_about());
  out("");
  if (!had) story_begin();
  story_day(g_day);
  story_look();
  char line[128];
  for (;;) {
    printf("\n> ");
    fflush(stdout);
    if (!fgets(line, sizeof line, stdin)) break;
    line[strcspn(line, "\r\n")] = 0;
    if (!*line) continue;
    if (!strcmp(line, "quit")) break;
    story_clock(clock_now());
    if (!strcmp(line, "look")) story_look();
    else if (!strcmp(line, "stats")) story_stats();
    else if (!strcmp(line, "sleep")) { printf("(the next day)\n"); story_day(++g_day); story_look(); }
    else if (!strcmp(line, "new")) { story_begin(); story_day(g_day); story_look(); }
    else if (!strncmp(line, "say ", 4)) { if (!story_write(line + 4)) printf("Nobody would hear you here.\n"); }
    else if (line[0] >= '0' && line[0] <= '9') {
      if (story_over()) { story_begin(); story_day(g_day); story_look(); }
      else if (!story_choose(atoi(line))) printf("There is no choice %s here.\n", line);
    } else printf("A number picks a choice. Or: look, stats, sleep, new, quit.\n");
    keep();
  }
  keep();
  return 0;
}
