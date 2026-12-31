/*
 * xprs.c -- addresses, time and the section 5 identifier (see xprs.h).
 *
 * The format is docs/XPRS.md in the aurora repo. Only the keys that document
 * already defines are used here; nothing is invented.
 */
#include "xprs.h"
#include "xprs_wasm_hal.h"

/* ── file-local libc (static, so nothing clashes with main.c's) ────────── */
static unsigned x_len(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static int x_digit(char c) { return c >= '0' && c <= '9'; }
static void x_two(char *d, int v) { d[0] = (char)('0' + (v / 10) % 10); d[1] = (char)('0' + v % 10); }

/* ── Time, XPRS section 4.8: YYYY-MM-DD_HH:MM:SS, always UTC ───────────── */

/* Days since 1970-01-01 -> civil date. Howard Hinnant's days_from_civil in
 * reverse; exact for every date this format will ever carry, and no libc. */
static void civil_from_days(long z, int *y, int *m, int *d) {
  z += 719468;
  long era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned long doe = (unsigned long)(z - era * 146097);
  unsigned long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long yy = (long)yoe + era * 400;
  unsigned long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned long mp = (5 * doy + 2) / 153;
  unsigned long dd = doy - (153 * mp + 2) / 5 + 1;
  unsigned long mm = mp < 10 ? mp + 3 : mp - 9;
  *y = (int)(yy + (mm <= 2 ? 1 : 0));
  *m = (int)mm;
  *d = (int)dd;
}

static long days_from_civil(int y, int m, int d) {
  y -= m <= 2 ? 1 : 0;
  long era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long)doe - 719468;
}

void xprs_stamp(char *out, unsigned max, unsigned long long epoch) {
  if (max < 20) { out[0] = 0; return; }
  long days = (long)(epoch / 86400ULL);
  int secs = (int)(epoch % 86400ULL);
  int y = 1970, m = 1, d = 1;
  civil_from_days(days, &y, &m, &d);
  int i = 0;
  out[i++] = (char)('0' + (y / 1000) % 10);
  out[i++] = (char)('0' + (y / 100) % 10);
  out[i++] = (char)('0' + (y / 10) % 10);
  out[i++] = (char)('0' + y % 10);
  out[i++] = '-'; x_two(out + i, m); i += 2;
  out[i++] = '-'; x_two(out + i, d); i += 2;
  out[i++] = '_'; x_two(out + i, secs / 3600); i += 2;
  out[i++] = ':'; x_two(out + i, (secs / 60) % 60); i += 2;
  out[i++] = ':'; x_two(out + i, secs % 60); i += 2;
  out[i] = 0;
}

unsigned long long xprs_parse_stamp(const char *s) {
  /* 0123456789...  YYYY-MM-DD_HH:MM:SS */
  if (!s) return 0;
  for (int i = 0; i < 19; i++) if (!s[i]) return 0;
  for (int i = 0; i < 19; i++) {
    int sep = (i == 4 || i == 7 || i == 10 || i == 13 || i == 16);
    if (sep ? x_digit(s[i]) : !x_digit(s[i])) return 0;
  }
  int y = (s[0]-'0')*1000 + (s[1]-'0')*100 + (s[2]-'0')*10 + (s[3]-'0');
  int mo = (s[5]-'0')*10 + (s[6]-'0');
  int d  = (s[8]-'0')*10 + (s[9]-'0');
  int hh = (s[11]-'0')*10 + (s[12]-'0');
  int mi = (s[14]-'0')*10 + (s[15]-'0');
  int ss = (s[17]-'0')*10 + (s[18]-'0');
  if (mo < 1 || mo > 12 || d < 1 || d > 31 || hh > 23 || mi > 59 || ss > 60) return 0;
  long days = days_from_civil(y, mo, d);
  if (days < 0) return 0;
  return (unsigned long long)days * 86400ULL + (unsigned long long)(hh * 3600 + mi * 60 + ss);
}

/* ── Addresses ─────────────────────────────────────────────────────────── */

/* Is this address a callsign (a person, a station, a device, a closed group,
 * or a node of another network) rather than an open group's name? The core
 * decides, by its one rule (hal_xprs_kind, XPRS.md 3, 3.2, 7.3); this wapp
 * used to keep a prefix test of its own, which read the Meshtastic node
 * MTA1B2C3D4 as a group. The answer for a string never changes, so the last
 * few are remembered: this is asked for every row a room renders. */
#define KIND_MEMO 16
static struct { char addr[24]; signed char station; } g_kind[KIND_MEMO];
static unsigned g_kind_next;

int xprs_is_station(const char *addr) {
  if (!addr || !addr[0]) return 0;
  unsigned n = x_len(addr);
  if (n >= sizeof g_kind[0].addr) n = sizeof g_kind[0].addr - 1;
  for (unsigned i = 0; i < KIND_MEMO; i++) {
    if (!g_kind[i].addr[0]) continue;
    unsigned k = 0;
    while (k < n && g_kind[i].addr[k] == addr[k]) k++;
    if (k == n && g_kind[i].addr[n] == 0) return g_kind[i].station;
  }
  char kind[32];   /* `foreign:meshtastic` is the longest the core writes */
  int32_t got = hal_xprs_kind(addr, n, kind, sizeof kind - 1);
  if (got < 0) got = 0;
  kind[got] = 0;
  int station = got > 0 && !(kind[0] == 'o' && kind[1] == 'p');   /* "open" */
  unsigned slot = g_kind_next++ % KIND_MEMO;
  for (unsigned k = 0; k < n; k++) g_kind[slot].addr[k] = addr[k];
  g_kind[slot].addr[n] = 0;
  g_kind[slot].station = (signed char)station;
  return station;
}

/* The network a callsign belongs to, for the bubble's tag beside the bearer:
 * "Meshtastic"/"MeshCore"/"Telegram"/"another network" for a `foreign:` kind, "" for one
 * of ours. Memoised like xprs_is_station: emit_msg asks it for every row a
 * room draws, including a full history replay, and the answer never changes. */
#define NET_MEMO 16
static struct { char addr[24]; const char *net; } g_net[NET_MEMO];
static unsigned g_net_next;

const char *xprs_network_name(const char *addr) {
  if (!addr || !addr[0]) return "";
  unsigned n = x_len(addr);
  if (n >= sizeof g_net[0].addr) n = sizeof g_net[0].addr - 1;
  for (unsigned i = 0; i < NET_MEMO; i++) {
    if (!g_net[i].addr[0]) continue;
    unsigned k = 0;
    while (k < n && g_net[i].addr[k] == addr[k]) k++;
    if (k == n && g_net[i].addr[n] == 0) return g_net[i].net;
  }
  const char *net = "";
  char kind[24];
  int32_t got = hal_xprs_kind(addr, n, kind, sizeof kind - 1);
  if (got > 0) {
    kind[got] = 0;
    /* `foreign:<network>`; anything without the colon is one of ours. */
    const char *colon = kind;
    while (*colon && *colon != ':') colon++;
    if (*colon == ':') {
      colon++;
      if (colon[0] == 'm' && colon[1] == 'e' && colon[2] == 's' &&
          colon[3] == 'h' && colon[4] == 't') net = "Meshtastic";
      else if (colon[0] == 'm' && colon[1] == 'e' && colon[2] == 's' &&
               colon[3] == 'h' && colon[4] == 'c') net = "MeshCore";
      else if (colon[0] == 't' && colon[1] == 'e' && colon[2] == 'l') net = "Telegram";
      else if (colon[0] == 'p' && colon[1] == 'a' && colon[2] == 'g') net = "Pager";
      else net = "another network";
    }
  }
  unsigned slot = g_net_next++ % NET_MEMO;
  for (unsigned k = 0; k < n; k++) g_net[slot].addr[k] = addr[k];
  g_net[slot].addr[n] = 0;
  g_net[slot].net = net;
  return net;
}

/* ── Message identifier, XPRS section 5 ─────────────────────────────────
 * id = first 6 lowercase hex of sha256(wire minus sig:/via:). The wires this
 * wapp BUILDS carry neither key (the host signs after us), so the caller
 * hashes exactly the bytes it is about to send. */
static const unsigned int xk[64] = {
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
#define XROR(x,n) (((x) >> (n)) | ((x) << (32 - (n))))
static void x_sha_block(unsigned int h[8], const unsigned char blk[64]) {
  unsigned int w[64], a, b, c, d, e, f, g, hh;
  for (int t = 0; t < 16; t++)
    w[t] = ((unsigned int)blk[t*4] << 24) | ((unsigned int)blk[t*4+1] << 16)
         | ((unsigned int)blk[t*4+2] << 8) | blk[t*4+3];
  for (int t = 16; t < 64; t++) {
    unsigned int s0 = XROR(w[t-15],7) ^ XROR(w[t-15],18) ^ (w[t-15] >> 3);
    unsigned int s1 = XROR(w[t-2],17) ^ XROR(w[t-2],19) ^ (w[t-2] >> 10);
    w[t] = w[t-16] + s0 + w[t-7] + s1;
  }
  a=h[0]; b=h[1]; c=h[2]; d=h[3]; e=h[4]; f=h[5]; g=h[6]; hh=h[7];
  for (int t = 0; t < 64; t++) {
    unsigned int S1 = XROR(e,6) ^ XROR(e,11) ^ XROR(e,25);
    unsigned int ch = (e & f) ^ (~e & g);
    unsigned int t1 = hh + S1 + ch + xk[t] + w[t];
    unsigned int S0 = XROR(a,2) ^ XROR(a,13) ^ XROR(a,22);
    unsigned int mj = (a & b) ^ (a & c) ^ (b & c);
    unsigned int t2 = S0 + mj;
    hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
  }
  h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
}
static void x_sha256(const unsigned char *msg, unsigned len,
                     unsigned char out[32]) {
  unsigned int h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                        0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
  unsigned i = 0;
  while (len - i >= 64) { x_sha_block(h, msg + i); i += 64; }
  unsigned char blk[64];
  unsigned n = 0;
  while (i < len) blk[n++] = msg[i++];
  blk[n++] = 0x80;
  if (n > 56) {                       /* padding spills into a second block */
    while (n < 64) blk[n++] = 0;
    x_sha_block(h, blk);
    n = 0;
  }
  while (n < 56) blk[n++] = 0;
  unsigned long long bits = (unsigned long long)len * 8;
  for (int t = 7; t >= 0; t--) blk[n++] = (unsigned char)(bits >> (t*8));
  x_sha_block(h, blk);
  for (int t = 0; t < 8; t++) {
    out[t*4]   = (unsigned char)(h[t] >> 24);
    out[t*4+1] = (unsigned char)(h[t] >> 16);
    out[t*4+2] = (unsigned char)(h[t] >> 8);
    out[t*4+3] = (unsigned char)(h[t]);
  }
}

void xprs_id(const char *wire, unsigned len, char out[7]) {
  unsigned char d[32];
  x_sha256((const unsigned char *)wire, len, d);
  static const char hx[] = "0123456789abcdef";
  for (int i = 0; i < 3; i++) {
    out[i*2]   = hx[d[i] >> 4];
    out[i*2+1] = hx[d[i] & 15];
  }
  out[6] = 0;
}
