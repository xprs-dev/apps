/* wapp_utf8.h -- UTF-8 uppercase and open group names, for C wapps.
 *
 * An open group's name (XPRS.md 7.3, 7.5.3) is letters and digits of any
 * script, `-` and `_`, 1 to 16 characters and at most 32 bytes, and the group
 * is the name in uppercase: `#русский` is `РУССКИЙ`. The host (Dart) and the
 * web page (JavaScript) uppercase with the full Unicode tables; a wapp has
 * none, so this covers the cased scripts people write group names in: Latin
 * (with Latin-1, Extended-A and Vietnamese), Greek, Cyrillic and Armenian.
 * Scripts without case (Chinese, Japanese, Arabic, Hindi, ...) are kept as
 * written, as the spec says.
 *
 *   wu_upper(in, out, cap)       the text in uppercase
 *   wu_group_name(typed, out, cap)  1 and the group's name ("#" left out,
 *                                spaces dropped, uppercase), or 0 when what
 *                                was typed is no group name
 *
 * Header only, every function static. */
#ifndef WAPP_UTF8_H
#define WAPP_UTF8_H

/* One code point from [s]; *len is its byte count (1 for a broken byte). */
static __attribute__((unused)) unsigned wu_decode(const char *s, unsigned *len) {
  const unsigned char *u = (const unsigned char *)s;
  if (u[0] < 0x80) { *len = 1; return u[0]; }
  if ((u[0] & 0xE0) == 0xC0 && (u[1] & 0xC0) == 0x80) {
    *len = 2; return ((u[0] & 0x1Fu) << 6) | (u[1] & 0x3Fu);
  }
  if ((u[0] & 0xF0) == 0xE0 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80) {
    *len = 3; return ((u[0] & 0x0Fu) << 12) | ((u[1] & 0x3Fu) << 6) | (u[2] & 0x3Fu);
  }
  if ((u[0] & 0xF8) == 0xF0 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80 &&
      (u[3] & 0xC0) == 0x80) {
    *len = 4;
    return ((u[0] & 0x07u) << 18) | ((u[1] & 0x3Fu) << 12) | ((u[2] & 0x3Fu) << 6) | (u[3] & 0x3Fu);
  }
  *len = 1; return 0xFFFD;
}

/* [cp] written into [out]; its byte count, 0 when [room] is too small. */
static __attribute__((unused)) unsigned wu_encode(unsigned cp, char *out, unsigned room) {
  if (cp < 0x80) { if (room < 1) return 0; out[0] = (char)cp; return 1; }
  if (cp < 0x800) {
    if (room < 2) return 0;
    out[0] = (char)(0xC0 | (cp >> 6)); out[1] = (char)(0x80 | (cp & 0x3F)); return 2;
  }
  if (cp < 0x10000) {
    if (room < 3) return 0;
    out[0] = (char)(0xE0 | (cp >> 12)); out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[2] = (char)(0x80 | (cp & 0x3F)); return 3;
  }
  if (room < 4) return 0;
  out[0] = (char)(0xF0 | (cp >> 18)); out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
  out[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); out[3] = (char)(0x80 | (cp & 0x3F)); return 4;
}

/* The uppercase of one code point, as Unicode's simple mapping has it. */
static __attribute__((unused)) unsigned wu_up(unsigned c) {
  if (c >= 'a' && c <= 'z') return c - 32;
  if (c < 0xB5) return c;
  if (c == 0xB5) return 0x39C;
  if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 0x20;
  if (c == 0xFF) return 0x178;
  if (c == 0x131) return 'I';
  if (c == 0x17F) return 'S';
  if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) return (c & 1) ? c - 1 : c;
  if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return (c & 1) ? c : c - 1;
  if (c == 0x3AC) return 0x386;
  if (c >= 0x3AD && c <= 0x3AF) return c - 0x25;
  if (c == 0x3C2) return 0x3A3;
  if (c >= 0x3B1 && c <= 0x3CB) return c - 0x20;
  if (c == 0x3CC) return 0x38C;
  if (c == 0x3CD || c == 0x3CE) return c - 0x3F;
  if (c >= 0x430 && c <= 0x44F) return c - 0x20;
  if (c >= 0x450 && c <= 0x45F) return c - 0x50;
  if ((c >= 0x460 && c <= 0x481) || (c >= 0x48A && c <= 0x4BF) || (c >= 0x4D0 && c <= 0x52F))
    return (c & 1) ? c - 1 : c;
  if (c >= 0x4C1 && c <= 0x4CE) return (c & 1) ? c : c - 1;
  if (c == 0x4CF) return 0x4C0;
  if (c >= 0x561 && c <= 0x586) return c - 0x30;
  if (c >= 0x1E00 && c <= 0x1EFF && !(c >= 0x1E96 && c <= 0x1E9F)) return (c & 1) ? c - 1 : c;
  return c;
}

/* [in] in uppercase into [out] (always terminated; a character that does
 * not fit is left out whole). [out] may be [in]: no uppercase here is longer
 * than its lowercase. */
static __attribute__((unused)) void wu_upper(const char *in, char *out, unsigned cap) {
  unsigned n = 0, len;
  if (!cap) return;
  while (*in) {
    unsigned w = wu_encode(wu_up(wu_decode(in, &len)), out + n, cap - 1 - n);
    if (!w) break;
    n += w; in += len;
  }
  out[n] = 0;
}

/* May [c] stand in a group's name? ASCII letters and digits, `-` and `_`
 * past the first, and any other script's letters: what is plainly
 * punctuation, a symbol or an emoji is refused (the core judges the rest). */
static __attribute__((unused)) int wu_name_char(unsigned c, int first) {
  if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return 1;
  if (c == '-' || c == '_') return !first;
  if (c < 0xC0 || c == 0xD7 || c == 0xF7 || c == 0xFFFD) return 0;
  if ((c >= 0x2000 && c <= 0x2BFF) || (c >= 0x3000 && c <= 0x303F) ||
      (c >= 0xFE00 && c <= 0xFE6F) || (c >= 0xFF00 && c <= 0xFF20) || c >= 0x1F000)
    return 0;
  return 1;
}

static __attribute__((unused)) int wu_group_name(const char *typed, char *out, unsigned cap) {
  unsigned n = 0, chars = 0, len;
  if (cap < 2) return 0;
  out[0] = 0;
  for (const char *t = typed; *t; t += len) {
    unsigned c = wu_up(wu_decode(t, &len));
    if (c == '#' || c == ' ') continue;
    if (!wu_name_char(c, chars == 0)) return 0;
    if (++chars > 16) return 0;
    unsigned w = wu_encode(c, out + n, cap - 1 - n);
    if (!w || n + w > 32) return 0;
    n += w;
  }
  out[n] = 0;
  return chars > 0;
}

#endif
