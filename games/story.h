/*
 * story.h -- Storycraft: games written as one text file (Markdown), played by
 * choosing numbered lines. docs/storycraft.md is the guide for writers.
 *
 * The engine knows nothing of the HAL: a script goes in, lines of text come
 * out through a function, the state is a short text to keep. So it runs the
 * same in the wapp and in a native test.
 *
 * A script cannot do anything but calculate: its statements set numbers, say
 * a line, or go to a scene. There is no program of the writer's to run.
 */
#ifndef GAMES_STORY_H
#define GAMES_STORY_H

typedef void (*story_out)(const char *line);

/* Read a script. 0 when it can be played, or the line that cannot be read
 * (story_error says why). The text is copied. */
int story_load(const char *text);
const char *story_error(void);
const char *story_title(void);
const char *story_about(void);

/* Where lines go, random numbers come from (0..n-1), and the player's name. */
void story_io(story_out out, unsigned (*rnd)(unsigned n), const char *name);

/* How many columns the screen has (0: not known, 80 is taken). A drawing
 * that does not fit is left out, and the two fighters stand side by side
 * only where there is room. */
void story_cols(int cols);

/* Other players. What everybody who plays this story on one machine shares
 * is kept by the host as short texts under short keys: [get] writes the text
 * of [key] into [out] and returns its length (0: none), [put] keeps one.
 * With these a story can list the players, let one attack another who is
 * away, leave them word of it, and keep the news and the talk of a place.
 * Without them the character is alone and those parts show nothing. */
typedef int (*story_get)(const char *key, char *out, unsigned cap);
typedef void (*story_put)(const char *key, const char *value);
void story_shared(story_get get, story_put put);
/* The time now in seconds: how long a player has been away. */
void story_clock(long long now);
/* A line the player writes where the scene has a `## Talk:`. 0 when it has none. */
int story_write(const char *text);

/* A screen instead of a terminal: what the story shows is handed over in
 * parts, and nothing goes to [out]. [kind] is
 *   "draw"    a drawing, its lines in one text
 *   "line"    a line of the scene ("" ends a paragraph)
 *   "good", "bad"   a line said with `say+` or `say-` (`>+`, `>-`)
 *   "view"    a line of a `## View:` block with its values filled in
 *   "top"     the same of the `# Screen` block: what stands on every page
 *   "row"     a player of the board, a piece of news
 *   "meter"   name|value|full: who is in the fight
 *   "choice"  the words of the next choice (they are numbered from 1)
 *   "ask"     from|to|words: a number is waited for
 *   "end"     the story is over
 * Null goes back to text. */
typedef void (*story_view)(const char *kind, const char *text);
void story_viewer(story_view view);
/* 1 where many people play on one machine (the default), 0 on a phone of
 * one's own: the word `shared` in a story, for what needs other players. */
void story_shared_place(int shared);

/* A new character at the first scene. */
void story_begin(void);
/* The character kept by story_save; 0 when the text is not one of this script. */
int story_restore(const char *saved);
int story_save(char *out, unsigned cap);

/* A new day (any number that changes once a day): runs the script's Daily
 * block when the character has not seen this day. */
void story_day(long long day);

/* Show where the character is, with the choices. */
void story_look(void);
/* Pick choice [n] (from 1), or give the number the scene asks for. 0 when
 * there is no such choice. */
int story_choose(int n);
/* 1 where the scene waits for a number (`## Ask:`) and not for a choice. */
int story_asking(void);
/* 0 when the script says `# Restart: no`: it has no character to begin again. */
int story_restarts(void);
void story_stats(void);
/* 1 when the story came to its end: the next play begins a new character. */
int story_over(void);

/* A value of the character (0 when unknown), for a list of games. */
long long story_value(const char *name);

/* The words the engine says itself, for translation: [en] when none. */
const char *story_tr(const char *key, const char *en);

#endif
