/*
 * wapp_xprs.h — reading an XPRS wire and writing JSON, for any wapp in C.
 *
 * Chat and Status each carried their own copy of these (2026-12-06); one now.
 * Everything is `static inline` and needs no libc, so a wapp built with
 * -nostartfiles includes it as it is and pays only for what it calls.
 *
 *   #include "../sdk/wapp_xprs.h"
 *
 *   wire_key(wire, "f", from, sizeof from);   // the value of f:
 *   wire_body(wire, words, sizeof words);     // the words of m: (no sig:/via:)
 *   jesc(json, sizeof json, words);           // append, JSON-escaped
 */
#ifndef WAPP_XPRS_H
#define WAPP_XPRS_H

/* The value of `key:` in a wire, up to the next space (XPRS.md section 4).
 * 1 found, 0 absent (out empty). */
static inline int wire_key(const char *wire, const char *key, char *out, unsigned cap) {
  out[0] = 0;
  unsigned kl = 0;
  while (key[kl]) kl++;
  for (const char *p = wire; *p; p++) {
    if (p != wire && p[-1] != ' ') continue;
    unsigned i = 0;
    while (i < kl && p[i] == key[i]) i++;
    if (i != kl || p[kl] != ':') continue;
    p += kl + 1;
    unsigned o = 0;
    while (*p && *p != ' ' && o < cap - 1) out[o++] = *p++;
    out[o] = 0;
    return 1;
  }
  return 0;
}

/* Where " <key>:" ends v[0..n) in its own shape (sig: 40 or more
 * characters, via: callsigns and commas), or -1. For wire_body. */
static inline int wire_tail_at(const char *v, unsigned n, const char *key) {
  for (unsigned j = n; j-- > 0;) {
    if (v[j] != ' ') continue;
    if (j + 5 > n || v[j + 1] != key[0] || v[j + 2] != key[1] ||
        v[j + 3] != key[2] || v[j + 4] != ':') return -1;
    unsigned vl = n - j - 5;
    if (key[0] == 's') return vl >= 40 ? (int)j : -1;
    if (!vl) return -1;
    for (unsigned i = j + 5; i < n; i++) {
      char c = v[i];
      if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == ',' || c == '-' || c == '/')) return -1;
    }
    return (int)j;
  }
  return -1;
}

/* The words: what follows `m:`, less the signature and `via:` that close a
 * packet (XPRS.md 4: m:<text> sig:<sig> via:<calls>; in the earlier order
 * they stood before m: and the words run to the end). Copied as it is (a
 * body read out of JSON stays JSON-escaped). 1 when there are words, 0 when
 * none. */
static inline int wire_body(const char *wire, char *out, unsigned cap) {
  out[0] = 0;
  for (const char *p = wire; *p; p++) {
    if (p != wire && p[-1] != ' ') continue;
    if (p[0] == 'm' && p[1] == ':') {
      const char *v = p + 2;
      unsigned n = 0;
      while (v[n]) n++;
      int at = wire_tail_at(v, n, "via");
      if (at >= 0) n = (unsigned)at;
      at = wire_tail_at(v, n, "sig");
      if (at >= 0) n = (unsigned)at;
      unsigned o = 0;
      for (; o < n && o < cap - 1; o++) out[o] = v[o];
      out[o] = 0;
      return o != 0;
    }
  }
  return 0;
}

/* Append [src] to [dst] (capacity [m]) JSON-escaped. A control byte becomes
 * \u00XX: the host's decoder refuses a raw one, and a refused message is a
 * bubble that never appears. */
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

#endif /* WAPP_XPRS_H */
