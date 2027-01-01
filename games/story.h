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

/* How large the terminal is (0: not known, 80 by 24 is taken). A drawing that
 * does not fit is left out. */
void story_size(int cols, int rows);

/* Lines in colours, for a terminal that has them: [ink] is as long as the
 * line, two hex digits for each character, one of the 256 colours of a
 * terminal (`00`: its own). Null, or without this, lines go to [out]. */
typedef void (*story_ink)(const char *line, const char *ink);
void story_painter(story_ink ink);

/* The statement `pause 2.5` in a terminal: what follows waits [ms]. [again]
 * (`pause 2.5 again`): it then stands in the place of what was written since
 * `frame`, which calls this with 0 ms. Null: nothing waits. */
typedef void (*story_wait)(int ms, int again);
void story_pauser(story_wait wait);

/* The pictures made of letters a story names with `photo` (tools/art/make.py).
 * Not copied. Null when it has none. */
void story_art(const char *art);

/* Other players. What everybody who plays this story on one machine shares
 * is kept by the host as short texts under short keys: [get] writes the text
 * of [key] into [out] and returns its length (0: none), [put] keeps one.
 * With these a story can list the players, let one attack another who is
 * away, leave them word of it, and keep the news and the talk of a place.
 * Without them the character is alone and those parts show nothing. */
typedef int (*story_get)(const char *key, char *out, unsigned cap);
typedef void (*story_put)(const char *key, const char *value);
void story_shared(story_get get, story_put put);
/* Deletes [key]: 1 for the one who found it there, so that of two who buy the same
 * thing one gets it. Without it there is no market. */
typedef int (*story_drop)(const char *key);
void story_dropper(story_drop drop);
/* What stands where a player is named: [name] is the one the story keeps them
 * under (a callsign), the answer what people read ("Benny (X1ABCD)"). Null, or
 * an empty answer: the name itself. */
typedef const char *(*story_known)(const char *name);
void story_namer(story_known known);
/* Letters between players, which are the host's to carry. `## Letters:` in a
 * scene calls [show] with the player the scene is about, and `## Mailbox:` makes one
 * choice for each player [last] knows words of: when they were said, and the words
 * in [out]; 0 when there are none. `write` in a story, and a choice of `## Write:`, wait for
 * a line to one player: story_writing names them ("" when nobody), the host asks for the
 * line, sends it and calls story_written. Null: no letters. */
typedef void (*story_mail)(const char *who);
typedef long long (*story_last)(const char *who, char *out, unsigned cap);
void story_letters(story_mail show, story_last last);
const char *story_writing(void);
/* 1 where the scene shows letters (`## Letters:`, `## Mailbox:`). */
int story_mailroom(void);
const char *story_named(const char *name);
void story_written(int sent);
/* `letter` in a story and the hall: the host sends [text] to player [to] as a
 * private message of the one who plays. 1 when it went. Null: none are sent. */
typedef int (*story_post)(const char *to, const char *text);
void story_poster(story_post post);
/* The points of the character (`- Score:` of `# Players`); -1: this story has none. */
long long story_score(void);
/* The time now in seconds: how long a player has been away. */
void story_clock(long long now);
/* A line the player writes where the scene has a `## Talk:`. 0 when it has none. */
int story_write(const char *text);

/* A screen instead of a terminal: what the story shows is handed over in
 * parts, and nothing goes to [out]. [kind] is
 *   "draw"    a drawing, its lines in one text
 *   "line"    a line of the scene ("" ends a paragraph)
 *   "good", "bad"   a line said with `say+` or `say-` (`>+`, `>-`)
 *   "view"    a line of a `## View:` block with its values filled in, and
 *             `photo FILE` for the picture of an opponent, `year DAY SIGNS` for
 *             `## Year:`: how much on each of the days up to DAY (`0` to `z`)
 *   "top"     the same of the `# Screen` block: what stands on every page
 *   "head"    the name of the page (`>|yellow THE FOREST`)
 *   "row"     a player of the board, a piece of news, a line of talk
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
/* The keys that choose something now in a terminal, "1" to "9" (nine choices
 * at most stand on a page, the last key shows the rest); returns how many. */
int story_keys(char *out, unsigned cap);
/* What 0 does in a terminal: back out of the scene by its choice written `-<`
 * (0: it has none). Where there is none a game is left, and at `# Home: scene`
 * without asking twice; a story without that line is at home everywhere. */
int story_has_back(void);
int story_back(void);
int story_home(void);
/* 1 where a line of the player's own can be said (story_write). */
int story_talks(void);
/* 1 where the menu offers a look at the character (story_stats). */
int story_shows(void);
/* The menu alone, once more. */
void story_menu(void);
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
