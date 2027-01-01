/*
 * scene.h -- a `$type:"scene"` page put together in C (app
 * lib/wapp/geoui/widgets/scene_field.dart lists the blocks). No libc.
 *
 *   sc_begin("table-3", "#1D4ED8");
 *   sc_block("text"); sc_str("text", "Right!"); sc_str("tone", "good"); sc_end();
 *   sc_block("choices"); sc_num("cols", 2);
 *     sc_items();
 *       sc_item(); sc_str("id", "c1"); sc_str("label", "Higher");
 *       sc_item(); ...
 *   sc_end();
 *   sc_dock();                       the blocks from here stay at the bottom
 *   ...
 *   sc_show("game");                 sets the field
 */
#ifndef GAMES_SCENE_H
#define GAMES_SCENE_H
extern int sc_after;                /* blocks from now on wait so many ms */
void sc_begin(const char *key, const char *color);
void sc_block(const char *k);
void sc_items(void);
void sc_item(void);
void sc_end(void);
void sc_str(const char *k, const char *v);
void sc_num(const char *k, long long v);
void sc_yes(const char *k);
void sc_text(const char *text, const char *tone);
void sc_dock(void);
void sc_show(const char *field);
/* What is always within reach: small buttons under the dock. [back]: the id the
 * system back of a phone taps, [again]: the line that leads to this page. */
void sc_bar(void);
void sc_send(const char *back, const char *again);   /* to whoever plays through the station (wapp_cli.h) */
/* Pieces of JSON, for what the calls above do not cover. */
void sc_raw(const char *s);
void sc_esc(const char *s);
void sc_int(long long v);
#endif
