/*
 * Derived message ids. See thread.h.
 *
 * Pure: no HAL, no globals, no allocation, so tests/test_thread.c can pin it
 * down.
 */
#include <stdint.h>
#include "thread.h"


/* ── SHA-1 (RFC 3174) — only for short, stable message ids ────────────────
 * A reply references its parent by a 4-hex-char id both sender and receiver
 * derive from the same content (from|text), so threads work across APRS-IS,
 * BLE and radio without any extra wire fields. Inputs are short (<~220B); a
 * fixed buffer is plenty. */
static uint32_t sha1_rol(uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }
static void sha1(const unsigned char *msg, unsigned len, unsigned char out[20]) {
  uint32_t h[5] = { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u };
  unsigned char buf[384];
  if (len > 256) len = 256;
  for (unsigned i = 0; i < len; i++) buf[i] = msg[i];
  uint64_t ml = (uint64_t)len * 8u;
  unsigned n = len;
  buf[n++] = 0x80;
  while ((n % 64u) != 56u) buf[n++] = 0;
  for (int i = 7; i >= 0; i--) buf[n++] = (unsigned char)((ml >> (i * 8)) & 0xffu);
  for (unsigned off = 0; off < n; off += 64) {
    uint32_t w[80];
    for (int i = 0; i < 16; i++)
      w[i] = ((uint32_t)buf[off + i*4] << 24) | ((uint32_t)buf[off + i*4 + 1] << 16) |
             ((uint32_t)buf[off + i*4 + 2] << 8) | (uint32_t)buf[off + i*4 + 3];
    for (int i = 16; i < 80; i++) w[i] = sha1_rol(w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16], 1);
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; i++) {
      uint32_t f, k;
      if (i < 20)      { f = (b & c) | ((~b) & d);            k = 0x5A827999u; }
      else if (i < 40) { f = b ^ c ^ d;                       k = 0x6ED9EBA1u; }
      else if (i < 60) { f = (b & c) | (b & d) | (c & d);     k = 0x8F1BBCDCu; }
      else             { f = b ^ c ^ d;                       k = 0xCA62C1D6u; }
      uint32_t t = sha1_rol(a, 5) + f + e + k + w[i];
      e = d; d = c; c = sha1_rol(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
  }
  for (int i = 0; i < 5; i++) {
    out[i*4]   = (unsigned char)(h[i] >> 24);
    out[i*4+1] = (unsigned char)(h[i] >> 16);
    out[i*4+2] = (unsigned char)(h[i] >> 8);
    out[i*4+3] = (unsigned char)(h[i]);
  }
}

void msg_id(const char *from, const char *text, char out[5]) {
  unsigned char in[280]; unsigned n = 0;
  for (const char *p = from; *p && n < 270; p++) in[n++] = (unsigned char)*p;
  in[n++] = '|';
  for (const char *p = text; *p && n < 279; p++) in[n++] = (unsigned char)*p;
  unsigned char d[20]; sha1(in, n, d);
  static const char hx[] = "0123456789abcdef";
  out[0] = hx[d[0] >> 4]; out[1] = hx[d[0] & 15];
  out[2] = hx[d[1] >> 4]; out[3] = hx[d[1] & 15]; out[4] = 0;
}
