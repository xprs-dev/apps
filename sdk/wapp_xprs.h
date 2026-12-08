/*
 * wapp_xprs.h — XPRS packets for any wapp in C, WITHOUT touching a wire.
 *
 * A wapp never reads or writes the wire text (2026-12-08, the owner's rule:
 * one codec, in the core). The host hands every packet already parsed, as its
 * JSON form (XPRS.md 4.10) in the row's "packet" object, and takes a packet
 * back in the same form through hal_xprs_send. The core places t:, m:, sig:
 * and via:, signs, splits and airs; the wapp names keys and values.
 *
 * Everything is `static inline` and needs no libc, so a wapp built with
 * -nostartfiles includes it as it is and pays only for what it calls.
 *
 *   #include "../sdk/wapp_xprs.h"
 *
 *   pkt_get(row, "f", from, sizeof from);       // f: of the row's packet
 *   pkt_get(row, "m", words, sizeof words);     // its words (never sig:/via:)
 *
 *   char p[512] = "";                           // a packet to send:
 *   pkt_put(p, sizeof p, "t", "command");       //   {"t":"command",
 *   pkt_put(p, sizeof p, "d", station);         //    "d":"X3...", ...}
 *   unsigned n = pkt_end(p, sizeof p);
 *   hal_xprs_send(p, n, id, sizeof id);
 *
 *   const char *o = pkt_obj(row), *q = o;       // every field, in order:
 *   while (q && (q = pkt_next(q, k, sizeof k, v, sizeof v))) { ... }
 *
 *   jesc(json, sizeof json, words);             // append, JSON-escaped
 */
#ifndef WAPP_XPRS_H
#define WAPP_XPRS_H

static inline void jesc(char *dst, unsigned m, const char *src) {
  unsigned l = 0;
  while (dst[l]) l++;
  for (const char *p = src; *p && l + 6 < m; p++) {
    unsigned char c = (unsigned char)*p;
    if (c == '"' || c == '\\') { dst[l++] = '\\'; dst[l++] = (char)c; }
    else if (c == '\n') { dst[l++] = '\\'; dst[l++] = 'n'; }
    else if (c == '\t') { dst[l++] = '\\'; dst[l++] = 't'; }
    else if (c < 0x20) {
      static const char *H = "0123456789abcdef";
      dst[l++] = '\\'; dst[l++] = 'u'; dst[l++] = '0'; dst[l++] = '0';
      dst[l++] = H[c >> 4]; dst[l++] = H[c & 15];
    }
    else dst[l++] = (char)c;
  }
  dst[l] = 0;
}

/* ---- reading: the "packet" object the host put on a row ------------------ */

/* Past one JSON value starting at p (string, object, array, word). */
static inline const char *pkt__skip(const char *p) {
  if (*p == '"') {
    for (p++; *p && *p != '"'; p++) if (*p == '\\' && p[1]) p++;
    return *p ? p + 1 : p;
  }
  if (*p == '{' || *p == '[') {
    int depth = 0;
    do {
      if (*p == '"') { p = pkt__skip(p); continue; }
      if (*p == '{' || *p == '[') depth++;
      else if (*p == '}' || *p == ']') depth--;
      p++;
    } while (*p && depth > 0);
    return p;
  }
  while (*p && *p != ',' && *p != '}' && *p != ']') p++;
  return p;
}

static inline const char *pkt__ws(const char *p) {
  while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
  return p;
}

/* In the object at p ('{'), the value of member [key], or 0. */
static inline const char *pkt__member(const char *p, const char *key) {
  p = pkt__ws(p);
  if (*p != '{') return 0;
  p++;
  for (;;) {
    p = pkt__ws(p);
    if (*p != '"') return 0;
    const char *k = p + 1;
    unsigned i = 0;
    while (key[i] && k[i] == key[i]) i++;
    int hit = !key[i] && k[i] == '"';
    p = pkt__ws(pkt__skip(p));
    if (*p != ':') return 0;
    p = pkt__ws(p + 1);
    if (hit) return p;
    p = pkt__ws(pkt__skip(p));
    if (*p != ',') return 0;
    p++;
  }
}

static inline unsigned pkt__hex(const char *h) {
  unsigned v = 0;
  for (int i = 0; i < 4; i++) {
    char c = h[i];
    v = v * 16 + (unsigned)(c >= '0' && c <= '9' ? c - '0'
                         : c >= 'a' && c <= 'f' ? c - 'a' + 10
                         : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
  }
  return v;
}

/* Copy the JSON string at p (unescaped, UTF-8) into out. 1 when p held one. */
static inline int pkt__str(const char *p, char *out, unsigned cap) {
  unsigned o = 0;
  if (!cap) return 0;
  out[0] = 0;
  if (!p || *p != '"') return 0;
  for (p++; *p && *p != '"'; p++) {
    unsigned cp = (unsigned char)*p;
    if (*p == '\\' && p[1]) {
      p++;
      switch (*p) {
        case 'n': cp = '\n'; break;
        case 't': cp = '\t'; break;
        case 'r': cp = '\r'; break;
        case 'b': cp = '\b'; break;
        case 'f': cp = '\f'; break;
        case 'u':
          cp = pkt__hex(p + 1); p += 4;
          if (cp >= 0xD800 && cp < 0xDC00 && p[1] == '\\' && p[2] == 'u') {
            unsigned lo = pkt__hex(p + 3);
            if (lo >= 0xDC00 && lo < 0xE000) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); p += 6; }
          }
          break;
        default: cp = (unsigned char)*p;
      }
      char u[4]; unsigned n;
      if (cp < 0x80) { u[0] = (char)cp; n = 1; }
      else if (cp < 0x800) { u[0] = (char)(0xC0 | cp >> 6); u[1] = (char)(0x80 | (cp & 63)); n = 2; }
      else if (cp < 0x10000) { u[0] = (char)(0xE0 | cp >> 12); u[1] = (char)(0x80 | ((cp >> 6) & 63)); u[2] = (char)(0x80 | (cp & 63)); n = 3; }
      else { u[0] = (char)(0xF0 | cp >> 18); u[1] = (char)(0x80 | ((cp >> 12) & 63)); u[2] = (char)(0x80 | ((cp >> 6) & 63)); u[3] = (char)(0x80 | (cp & 63)); n = 4; }
      if (o + n >= cap) break;
      for (unsigned i = 0; i < n; i++) out[o++] = u[i];
      continue;
    }
    if (o + 1 >= cap) break;
    out[o++] = (char)cp;
  }
  out[o] = 0;
  return 1;
}

/* The value of [key] in the packet a row carries (its "packet" object, the
 * JSON form the core parsed), unescaped into out. [row] may also be the
 * packet object itself. 1 found, 0 absent (out empty). m: is the words alone:
 * the core has already taken sig: and via: off it. */
static inline int pkt_get(const char *row, const char *key, char *out, unsigned cap) {
  if (cap) out[0] = 0;
  if (!row) return 0;
  const char *obj = pkt__member(row, "packet");
  if (!obj) obj = row;
  return pkt__str(pkt__member(obj, key), out, cap);
}

/* A key of the ROW itself (top level: `id`, `sig` the verdict, `ts`, ...),
 * never one inside its "packet". String values only, unescaped. 1 found. */
static inline int row_get(const char *row, const char *key, char *out, unsigned cap) {
  if (cap) out[0] = 0;
  return row ? pkt__str(pkt__member(row, key), out, cap) : 0;
}

/* Past the JSON value at p (string, object, array, word): to step over a
 * member, e.g. a row's "packet", while reading the row's own keys. */
static inline const char *json_skip(const char *p) { return pkt__skip(pkt__ws(p)); }

/* ---- walking every field of a packet ------------------------------------ */

/* In the object at [p] ('{'), the next member from [p] on: its key and its
 * string value, unescaped. Returns where the one after starts, NULL at the
 * end. A value that is not a string is skipped. */
static inline const char *pkt_next(const char *p, char *key, unsigned kcap,
                                    char *val, unsigned vcap)
{
    for (;;) {
        p = pkt__ws(p);
        if (*p == '{' || *p == ',') p = pkt__ws(p + 1);
        if (*p != '"') return 0;
        if (!pkt__str(p, key, kcap)) return 0;
        p = pkt__ws(pkt__skip(p));
        if (*p != ':') return 0;
        p = pkt__ws(p + 1);
        int str = *p == '"';
        if (str) pkt__str(p, val, vcap);
        p = pkt__ws(pkt__skip(p));
        if (str) return p;
    }
}

/* The "packet" object of a row, or the row itself when it is a packet (it
 * names its t:). NULL when there is none: a row's own keys are never taken
 * for a packet's. */
static inline const char *pkt_obj(const char *row)
{
    if (!row) return 0;
    const char *o = pkt__member(row, "packet");
    if (!o) {
        o = pkt__ws(row);
        if (!pkt__member(o, "t")) return 0;
    }
    return *o == '{' ? o : 0;
}

/* The text of a row's packet object, copied into out: what hal_xprs_send
 * takes to re-send a packet as it came. Its length, 0 when there is none or
 * it does not fit. */
static inline unsigned pkt_copy(const char *row, char *out, unsigned cap) {
  if (cap) out[0] = 0;
  const char *o = pkt_obj(row);
  if (!o) return 0;
  const char *e = pkt__skip(o);
  unsigned n = (unsigned)(e - o);
  if (!n || n + 1 > cap) return 0;
  for (unsigned i = 0; i < n; i++) out[i] = o[i];
  out[n] = 0;
  return n;
}

/* ---- writing: a packet for hal_xprs_send, in its JSON form ---------------- */

/* Append "key":"value" to the object being built in dst (start it with an
 * empty string). An empty value is skipped: an absent key is the format's
 * "nothing here". Order is kept; the core puts t: first and m:, sig:, via:
 * last whatever the order here. */
static inline void pkt_put(char *dst, unsigned cap, const char *key, const char *value) {
  if (!value || !value[0] || cap < 8) return;
  unsigned l = 0;
  while (dst[l]) l++;
  if (l + 8 >= cap) return;
  char open = l ? ',' : '{';
  dst[l++] = open;
  dst[l++] = '"';
  dst[l] = 0;
  jesc(dst, cap, key);
  l = 0; while (dst[l]) l++;
  if (l + 4 >= cap) return;
  dst[l++] = '"'; dst[l++] = ':'; dst[l++] = '"'; dst[l] = 0;
  jesc(dst, cap - 1, value);
  l = 0; while (dst[l]) l++;
  dst[l++] = '"'; dst[l] = 0;
}

/* Close the object pkt_put built. Returns its length, 0 when nothing was put
 * or it did not fit (never send a truncated packet). */
static inline unsigned pkt_end(char *dst, unsigned cap) {
  unsigned l = 0;
  while (dst[l]) l++;
  if (!l || l + 2 > cap) return 0;
  dst[l++] = '}'; dst[l] = 0;
  return l;
}

#endif /* WAPP_XPRS_H */
