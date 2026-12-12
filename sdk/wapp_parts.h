/*
 * wapp_parts.h -- a split packet made whole again (XPRS.md 6.6, 7.6), and
 * its section 5 identifier.
 *
 * hal_xprs_history hands back the parts of a long post as separate rows,
 * each with its own "id". The post itself is the packet they reassemble
 * into: the head's fields in wire order without n:, sig: and via:, then m:
 * with the parts' texts joined by one space. That packet's identifier is the
 * one a reply, a correction or a withdrawal names (section 5, "A split
 * message is the one place to be careful"), never a part's.
 *
 * Include after wapp_xprs.h. Header-only: every function is static inline.
 */
#ifndef WAPP_PARTS_H
#define WAPP_PARTS_H

#include "wapp_xprs.h"

/* ── SHA-256, for the identifier ──────────────────────────────────────── */
static const unsigned int wparts__k[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,
    0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,
    0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,
    0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,
    0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,
    0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,
    0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,
    0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,
    0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
#define WPARTS__ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static inline void wparts__block(unsigned int h[8], const unsigned char b[64])
{
    unsigned int w[64];
    for (int t = 0; t < 16; t++)
        w[t] = ((unsigned int)b[t*4] << 24) | ((unsigned int)b[t*4+1] << 16) |
               ((unsigned int)b[t*4+2] << 8) | b[t*4+3];
    for (int t = 16; t < 64; t++) {
        unsigned int s0 = WPARTS__ROR(w[t-15], 7) ^ WPARTS__ROR(w[t-15], 18) ^ (w[t-15] >> 3);
        unsigned int s1 = WPARTS__ROR(w[t-2], 17) ^ WPARTS__ROR(w[t-2], 19) ^ (w[t-2] >> 10);
        w[t] = w[t-16] + s0 + w[t-7] + s1;
    }
    unsigned int a=h[0], bb=h[1], c=h[2], d=h[3], e=h[4], f=h[5], g=h[6], hh=h[7];
    for (int t = 0; t < 64; t++) {
        unsigned int t1 = hh + (WPARTS__ROR(e,6) ^ WPARTS__ROR(e,11) ^ WPARTS__ROR(e,25)) +
                          ((e & f) ^ (~e & g)) + wparts__k[t] + w[t];
        unsigned int t2 = (WPARTS__ROR(a,2) ^ WPARTS__ROR(a,13) ^ WPARTS__ROR(a,22)) +
                          ((a & bb) ^ (a & c) ^ (bb & c));
        hh = g; g = f; f = e; e = d + t1; d = c; c = bb; bb = a; a = t1 + t2;
    }
    h[0]+=a; h[1]+=bb; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
}

/* The section 5 identifier of [len] wire bytes (sig: and via: already
 * removed): the first six lowercase hex digits of their SHA-256. */
static inline void wparts_id(const char *wire, unsigned len, char out[7])
{
    unsigned int h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                          0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
    const unsigned char *m = (const unsigned char *)wire;
    unsigned i = 0;
    while (len - i >= 64) { wparts__block(h, m + i); i += 64; }
    unsigned char blk[64];
    unsigned n = 0;
    while (i < len) blk[n++] = m[i++];
    blk[n++] = 0x80;
    if (n > 56) { while (n < 64) blk[n++] = 0; wparts__block(h, blk); n = 0; }
    while (n < 56) blk[n++] = 0;
    unsigned long long bits = (unsigned long long)len * 8;
    for (int t = 7; t >= 0; t--) blk[n++] = (unsigned char)(bits >> (t * 8));
    wparts__block(h, blk);
    static const char hx[] = "0123456789abcdef";
    for (int t = 0; t < 3; t++) {
        unsigned char byte = (unsigned char)(h[0] >> (24 - 8 * t));
        out[t*2] = hx[byte >> 4];
        out[t*2+1] = hx[byte & 15];
    }
    out[6] = 0;
}

/* ── Parts ────────────────────────────────────────────────────────────── */
static inline unsigned wparts__len(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static inline int wparts__eq(const char *a, const char *b)
{ while (*a && *a == *b) { a++; b++; } return *a == *b; }
static inline void wparts__cat(char *d, unsigned *o, unsigned cap, const char *s)
{ while (*s && *o + 1 < cap) d[(*o)++] = *s++; d[*o] = 0; }

/* Which part a row is: [k] of [of], from its n: ("2/3"); 1 of 1 without. */
static inline int wparts_index(const char *row, int *k, int *of)
{
    char n[8];
    *k = 1; *of = 1;
    if (!pkt_get(row, "n", n, sizeof n)) return 1;
    if (n[0] < '1' || n[0] > '9' || n[1] != '/' || n[2] < '1' || n[2] > '9' || n[3]) return 0;
    *k = n[0] - '0'; *of = n[2] - '0';
    return *k <= *of;
}

/*
 * [head] is a row of the JSON array [rows] (hal_xprs_history's answer): a
 * whole packet or the first part of one. Writes the whole text to [text] and
 * the whole packet's identifier to [id]. Returns 1, or 0 when [head] is a
 * later part, a part is missing (a post with a hole is never shown, 6.6) or
 * a buffer is too small. Parts belong together by their author and ts:.
 * A row's own "id" is taken for an unsplit packet: the core computed it from
 * the bytes as they came.
 */
static inline int wparts_whole(const char *rows, const char *head,
                               char *text, unsigned tcap, char id[7])
{
    int k, of;
    text[0] = 0; id[0] = 0;
    if (!wparts_index(head, &k, &of) || k != 1) return 0;
    if (of == 1) {
        pkt_get(head, "m", text, tcap);
        char rid[16];
        if (!pkt__str(pkt__member(head, "id"), rid, sizeof rid) || wparts__len(rid) != 6) return 0;
        for (int i = 0; i < 7; i++) id[i] = rid[i];
        return 1;
    }
    char ts[32] = "", f[24] = "";
    pkt_get(head, "ts", ts, sizeof ts);
    pkt_get(head, "f", f, sizeof f);
    static char part[1024];
    unsigned o = 0;
    for (int want = 1; want <= of; want++) {
        int found = 0;
        for (const char *p = pkt__ws(rows); *p; ) {
            if (*p == '[' || *p == ',') { p = pkt__ws(p + 1); continue; }
            if (*p != '{') break;
            char pts[32] = "", pf[24] = "";
            int pk, pof;
            if (pkt_get(p, "ts", pts, sizeof pts) && wparts__eq(pts, ts) &&
                pkt_get(p, "f", pf, sizeof pf) && wparts__eq(pf, f) &&
                wparts_index(p, &pk, &pof) && pk == want && pof == of) {
                part[0] = 0;
                pkt_get(p, "m", part, sizeof part);
                if (want > 1) wparts__cat(text, &o, tcap, " ");
                wparts__cat(text, &o, tcap, part);
                found = 1;
                break;
            }
            p = pkt__ws(json_skip(p));
        }
        if (!found || o + 1 >= tcap) { text[0] = 0; return 0; }
    }
    /* The reassembled wire: the head's fields in order, n:, sig:, via: and
     * m: left out, then m: with the joined text (4.10, 7.6). */
    static char wire[4096];
    static char key[24], val[1024];
    unsigned w = 0;
    const char *pk = pkt_obj(head);
    if (!pk) { text[0] = 0; return 0; }
    for (const char *q = pk; (q = pkt_next(q, key, sizeof key, val, sizeof val)); ) {
        if (wparts__eq(key, "n") || wparts__eq(key, "sig") ||
            wparts__eq(key, "via") || wparts__eq(key, "m")) continue;
        if (w) wparts__cat(wire, &w, sizeof wire, " ");
        wparts__cat(wire, &w, sizeof wire, key);
        wparts__cat(wire, &w, sizeof wire, ":");
        wparts__cat(wire, &w, sizeof wire, val);
    }
    wparts__cat(wire, &w, sizeof wire, " m:");
    wparts__cat(wire, &w, sizeof wire, text);
    if (w + 1 >= sizeof wire) { text[0] = 0; return 0; }
    wparts_id(wire, w, id);
    return 1;
}

#endif
