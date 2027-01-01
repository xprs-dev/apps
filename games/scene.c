/* scene.c -- the pages of scene.h. */
#include "../hal/xprs_wasm_hal.h"
#include "scene.h"

#define SC_MAX 30000
static char sc_b[SC_MAX];
static unsigned sc_l;
static int sc_nb, sc_ni, sc_in;     /* blocks of this list, items, 1 in items */
int sc_after;

void sc_raw(const char *s) { while (*s && sc_l + 1 < SC_MAX) sc_b[sc_l++] = *s++; sc_b[sc_l] = 0; }
void sc_esc(const char *s) {
  for (; *s && sc_l + 7 < SC_MAX; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { sc_b[sc_l++] = '\\'; sc_b[sc_l++] = (char)c; }
    else if (c == '\n') { sc_b[sc_l++] = '\\'; sc_b[sc_l++] = 'n'; }
    else if (c >= 32) sc_b[sc_l++] = (char)c;
  }
  sc_b[sc_l] = 0;
}
void sc_int(long long v) {
  char t[24];
  int i = 23;
  unsigned long long u = v < 0 ? (unsigned long long)-v : (unsigned long long)v;
  t[i] = 0;
  do { t[--i] = (char)('0' + u % 10); u /= 10; } while (u);
  if (v < 0) t[--i] = '-';
  sc_raw(t + i);
}
void sc_str(const char *k, const char *v) { sc_raw(",\""); sc_raw(k); sc_raw("\":\""); sc_esc(v); sc_raw("\""); }
void sc_num(const char *k, long long v) { sc_raw(",\""); sc_raw(k); sc_raw("\":"); sc_int(v); }
void sc_yes(const char *k) { sc_raw(",\""); sc_raw(k); sc_raw("\":true"); }
void sc_begin(const char *key, const char *color) {
  sc_l = 0; sc_nb = sc_ni = sc_in = sc_after = 0;
  sc_raw("{\"key\":\""); sc_esc(key); sc_raw("\"");
  sc_str("color", color);
  sc_raw(",\"blocks\":[");
}
void sc_block(const char *k) {
  sc_raw(sc_nb++ ? ",{\"k\":\"" : "{\"k\":\""); sc_raw(k); sc_raw("\"");
  if (sc_after > 0) sc_num("after", sc_after);
}
void sc_items(void) { sc_raw(",\"items\":["); sc_ni = 0; sc_in = 1; }
void sc_item(void) { sc_raw(sc_ni++ ? "},{\"i\":" : "{\"i\":"); sc_int(sc_ni); }
void sc_end(void) { if (sc_in) sc_raw(sc_ni ? "}]" : "]"); sc_in = 0; sc_raw("}"); }
void sc_text(const char *text, const char *tone) {
  if (!text[0]) return;
  sc_block("text"); sc_str("text", text); if (tone[0]) sc_str("tone", tone); sc_end();
}
void sc_dock(void) { sc_raw("],\"dock\":["); sc_nb = 0; }
void sc_bar(void) { sc_raw("],\"bar\":["); sc_nb = 0; sc_after = 0; }
void sc_send(const char *back, const char *again) {
  static char m[SC_MAX + 80];
  static const char a[] = "{\"type\":\"cli.scene\",\"value\":";
  unsigned l = 0;
  sc_raw("]"); sc_str("back", back); sc_str("again", again); sc_raw("}");
  for (const char *p = a; *p;) m[l++] = *p++;
  for (unsigned i = 0; sc_b[i]; i++) m[l++] = sc_b[i];
  m[l++] = '}';
  hal_msg_send(m, l);
}
void sc_show(const char *field) {
  static char m[SC_MAX + 80], was[SC_MAX];
  static char last;
  sc_raw("]}");
  unsigned i = 0;
  while (sc_b[i] && sc_b[i] == was[i]) i++;
  if (sc_b[i] == was[i] && last == field[0]) return;      /* nothing moved */
  last = field[0];
  for (i = 0; (was[i] = sc_b[i]); i++) {}
  static const char a[] = "{\"type\":\"ui.field.set\",\"field\":\"", b[] = "\",\"value\":";
  unsigned l = 0;
  for (const char *p = a; *p;) m[l++] = *p++;
  while (*field) m[l++] = *field++;
  for (const char *p = b; *p;) m[l++] = *p++;
  for (i = 0; sc_b[i]; i++) m[l++] = sc_b[i];
  m[l++] = '}';
  hal_msg_send(m, l);
}
