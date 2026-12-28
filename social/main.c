/*
 * social — the XPRS feed. Everything you read here was heard on the air.
 *
 *   Activity  ($type:"chat")    t:status packets (section 27) this station
 *                               heard, plus the ones it sent
 *   Following ($type:"people")  callsigns you follow; the Following tab is
 *                               this feed narrowed to them
 *   Search                      the local spool, by words and by callsign
 *
 * There is NO internet here and no NOSTR. A post becomes a `t:status` on
 * every bearer the core has active, and the feed is built from what the
 * station archived (`hal_xprs_history`). The wapp supplies words and reads
 * rows; it does not know or choose how bytes travel.
 *
 * Two consequences worth stating, because they are design and not omission:
 *
 *  - A like is a t:reaction (section 6.5) and a reply is a status carrying
 *    r: (section 27) — both real packets, aired here. A repost has no XPRS
 *    packet, so that command is answered with a note in the log rather than
 *    pretending to work.
 *  - Identity is a callsign, not an npub. A callsign is a label (section 3),
 *    so the `sig` the archive verified travels with every post and the feed
 *    says which ones are signed.
 *
 * Build: cd apps/social && WASI_SDK_PATH=~/wasi-sdk make
 */
#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_i18n.h"
#include "../sdk/wapp_xprs.h"
#include "cli.h"

/* ── String helpers ──────────────────────────────────────────────────── */
static unsigned str_len(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
static int str_eq(const char *a, const char *b) { while (*a && *b && *a == *b) { a++; b++; } return *a == *b; }
static int str_cmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static void str_copy(char *d, const char *s, unsigned m) { unsigned i = 0; while (i < m - 1 && s[i]) { d[i] = s[i]; i++; } d[i] = '\0'; }
static void str_cat(char *d, const char *s, unsigned m) { unsigned l = str_len(d); unsigned i = 0; while (l + i < m - 1 && s[i]) { d[l + i] = s[i]; i++; } d[l + i] = '\0'; }

static int json_raw(const char *json, const char *key, char *out, unsigned m) {
    char pat[48];
    str_copy(pat, "\"", sizeof(pat));
    str_cat(pat, key, sizeof(pat));
    str_cat(pat, "\":", sizeof(pat));
    unsigned pl = str_len(pat);
    for (const char *p = json; *p; p++) {
        /* A row's "packet" is the core's parse of it and has keys of its own
         * (sig:, ts:, via:): a row field is never read out of it. */
        if (p[0] == '"' && p != json && (p[-1] == '{' || p[-1] == ',')) {
            static const char pk[] = "\"packet\":";
            unsigned k = 0;
            while (pk[k] && p[k] == pk[k]) k++;
            if (!pk[k]) {
                const char *after = json_skip(p + k);
                if (!after) break;
                p = after - 1;
                continue;
            }
        }
        unsigned i = 0;
        while (i < pl && p[i] == pat[i]) i++;
        if (i != pl) continue;
        p += pl;
        unsigned o = 0;
        int instr = 0;
        if (*p == '"') { instr = 1; p++; }
        while (*p && o < m - 1) {
            if (instr) {
                if (*p == '\\' && p[1]) { out[o++] = *p++; if (o < m - 1) out[o++] = *p++; continue; }
                if (*p == '"') break;
            } else if (*p == ',' || *p == '}' || *p == ']') break;
            out[o++] = *p++;
        }
        out[o] = '\0';
        return 1;
    }
    return 0;
}

static void send_msg(const char *json) { hal_msg_send(json, str_len(json)); }

static char lc(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static char uc(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }

static int contains_ci(const char *hay, const char *needle) {
    if (!needle[0]) return 1;
    for (const char *h = hay; *h; h++) {
        const char *a = h, *b = needle;
        while (*a && *b && lc(*a) == lc(*b)) { a++; b++; }
        if (!*b) return 1;
    }
    return 0;
}

static void fmt_hhmm(const char *unix_s, char *out) {
    long v = 0;
    for (const char *p = unix_s; *p >= '0' && *p <= '9'; p++) v = v * 10 + (*p - '0');
    int hh = (int)((v / 3600) % 24), mm = (int)((v / 60) % 60);
    out[0] = '0' + hh / 10; out[1] = '0' + hh % 10; out[2] = ':';
    out[3] = '0' + mm / 10; out[4] = '0' + mm % 10; out[5] = '\0';
}

/* Append the display-time fields the host feed wants: "time" (HH:MM clock) +
 * "t" (absolute epoch, MILLISECONDS) so older posts get a date prefix. */
static void cat_time_fields(char *dst, const char *ts, unsigned m) {
    str_cat(dst, "\"time\":\"", m);
    if (ts[0]) { char hm[8]; fmt_hhmm(ts, hm); str_cat(dst, hm, m); }
    str_cat(dst, "\",\"t\":", m);
    str_cat(dst, ts[0] ? ts : "0", m);
    str_cat(dst, "000", m); /* seconds → ms */
}

/* ── Walking a JSON array of objects ─────────────────────────────────── */

/* Copy the next top-level {...} out of [s] starting at *pos into [out].
 * Brace-counting that respects strings and escapes, so words containing a
 * brace cannot end the object early. Returns 1 when one was copied. */
static int next_obj(const char *s, unsigned *pos, char *out, unsigned cap) {
    unsigned i = *pos;
    while (s[i] && s[i] != '{') i++;
    if (!s[i]) return 0;
    unsigned depth = 0, o = 0;
    int instr = 0;
    for (; s[i]; i++) {
        char c = s[i];
        if (o < cap - 1) out[o++] = c;
        if (instr) {
            if (c == '\\' && s[i + 1]) { if (o < cap - 1) out[o++] = s[++i]; continue; }
            if (c == '"') instr = 0;
            continue;
        }
        if (c == '"') { instr = 1; continue; }
        if (c == '{') depth++;
        else if (c == '}') { depth--; if (!depth) { i++; break; } }
    }
    out[o] = '\0';
    *pos = i;
    return o > 0;
}

/* ── Reading an XPRS packet ──────────────────────────────────────────── */

/* A wapp never reads the wire text: every row carries "packet", the packet
 * parsed by the core in its JSON form (XPRS.md 4.10), and pkt_get (the SDK's,
 * sdk/wapp_xprs.h) reads a field of it. One codec, in the core (2026-12-08). */

/* The text of [row]'s "packet" object into [out]; "" when it has none. */
static void row_packet(const char *row, char *out, unsigned cap) {
    if (!pkt_copy(row, out, cap)) out[0] = '\0';
}

/* The words of [pkt] (its m:, which the core gives without sig: or via:),
 * JSON-escaped, as the feed has always carried them. 1 when there are any. */
static int pkt_words(const char *pkt, char *out, unsigned cap) {
    char m[1100];
    out[0] = '\0';
    pkt_get(pkt, "m", m, sizeof(m));
    jesc(out, cap, m);
    return out[0] != '\0';
}

/* What a status says, for the feed: its words, and the picture it carries.
 *
 * A picture is a `file:` FIELD beside `m:` (XPRS.md 7.7.7), not caption text,
 * and a status may be a picture with no words at all. The host draws an
 * attachment from a `file:` token in the text, so put the reference back there,
 * once, after the words. Statuses from before the field carried the token in
 * the text already, and keep it. The bytes are the core's to fetch; this only
 * names them. Returns 0 when there is neither words nor picture. */
static void add_file_ref(const char *pkt, char *out, unsigned cap) {
    char ref[80] = "";
    if (pkt_get(pkt, "file", ref, sizeof(ref)) && ref[0]) {
        char tok[90] = "file:";
        str_cat(tok, ref, sizeof(tok));
        if (!contains_ci(out, tok)) {
            if (out[0]) str_cat(out, " ", cap);
            str_cat(out, tok, cap);
        }
    }
}

static int status_text(const char *pkt, char *out, unsigned cap) {
    pkt_words(pkt, out, cap);
    add_file_ref(pkt, out, cap);
    return out[0] ? 1 : 0;
}

/* ── State ───────────────────────────────────────────────────────────── */
#define SEEN_MAX    512
#define FOLLOW_MAX   64
#define CALL_MAX     16
#define NOTIFY_MAX_AGE_S (7ULL * 86400ULL)
#define PART_MAX      8

static char g_hist[160000];             /* one hal_xprs_history reply        */
static char g_row[2048];                /* one row out of it                 */
static char g_msg[16384];               /* outbound UI message               */
static char g_seen[SEEN_MAX][40];       /* ids and post keys shown (ring)    */
static int  g_nseen = 0;
static int  g_fill_pending = 0;        /* catch up on the first event       */
static char g_follow[FOLLOW_MAX][CALL_MAX];
static int  g_nfollow = 0;
static char g_query[128] = "";          /* Search box                        */
static char g_kind[16] = "all";         /* Search: posts, people or all      */
static char g_when[16] = "any";         /* Search: day, week, month or any   */

/* The conversations we are part of: every status of OURS, by id, and the
 * parent it answered. A reply naming one of these is somebody talking to us,
 * which is what makes it worth a notification -- and it is a CONTENT question,
 * so it is answered here rather than in the core. */
#define MINE_MAX 64
static char g_mine[MINE_MAX][20];
static int  g_nmine = 0;
static char g_kv[1600];                 /* follow list as stored             */

/* Multi-part statuses (section 6.6) arrive as separate packets sharing a head.
 * Hold the pieces until the set is complete, keyed by sender + ts. */
typedef struct {
    char from[CALL_MAX];
    char ts[24];
    int  total;
    int  have;
    char part[9][260];
} group_t;
static group_t g_grp[PART_MAX];
static int g_ngrp = 0;


/* ── Corrections and withdrawals (XPRS.md 7.8) ───────────────────────────
 *
 * A status is corrected by a status that names it in edit:, and withdrawn by
 * one that names it in r: with remove:status. Neither is a post of its own,
 * and neither counts unless its signature verified (an edit that can be forged
 * is a way to put words in a signed mouth). The feed shows the newest valid
 * version in place, says `edited`, and keeps the original in the archive for
 * the history.
 *
 * The spool is read newest first, so a correction is met before the post it
 * corrects: they are collected first, then applied as posts are drawn. Only the
 * newest version of each post is held here; the history reads the spool. */
#define ED_MAX    24
#define DRAWN_MAX 128
typedef struct {
    char root[20];                      /* the original's identifier        */
    char person[CALL_MAX];              /* who wrote the correction         */
    char ts[24];                        /* its epoch, as text               */
    char vid[20];                       /* its own identifier               */
    int  del;                           /* withdrawn: no words survive      */
    int  said;                          /* the host was told                */
    char text[1100];                    /* JSON-escaped, as the feed wants  */
} ed_t;
static ed_t g_ed[ED_MAX];
static int  g_ned = 0;

/* Posts drawn so far, so a correction that arrives live can be checked against
 * its original (same author, later) and re-sent with the original's thread. */
typedef struct { char mid[20]; char person[CALL_MAX]; char ts[24]; char parent[20]; char body[80]; } drawn_t;
static drawn_t g_drawn[DRAWN_MAX];
static int g_ndrawn = 0;

static unsigned long long num(const char *s) {
    unsigned long long v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (unsigned long long)(*s++ - '0');
    return v;
}

static void person_of(const char *from, char *out, unsigned cap) {
    unsigned o = 0;
    for (const char *p = from; *p && *p != '-' && o < cap - 1; p++) out[o++] = uc(*p);
    out[o] = '\0';
}

static int sig_verified(const char *row) {
    char sig[16] = "";
    json_raw(row, "sig", sig, sizeof(sig));
    return str_eq(sig, "verified");
}

static drawn_t *drawn_find(const char *mid) {
    for (int i = 0; i < g_ndrawn && i < DRAWN_MAX; i++)
        if (str_eq(g_drawn[i].mid, mid)) return &g_drawn[i];
    return 0;
}

/* [esc]: its words, JSON-escaped; the beginning is kept, to name it by in a
 * terminal. */
static void drawn_note(const char *mid, const char *person, const char *ts, const char *parent,
                       const char *esc) {
    drawn_t *d = drawn_find(mid);
    if (!d) { d = &g_drawn[g_ndrawn % DRAWN_MAX]; g_ndrawn++; }
    str_copy(d->mid, mid, sizeof(d->mid));
    str_copy(d->person, person, sizeof(d->person));
    str_copy(d->ts, ts, sizeof(d->ts));
    str_copy(d->parent, parent, sizeof(d->parent));
    unsigned o = 0;
    for (const char *p = esc; *p && o < sizeof(d->body) - 1; p++) {
        if (*p == '\\' && p[1]) { p++; if (*p == 'n' || *p == 't') { d->body[o++] = ' '; continue; } }
        d->body[o++] = *p;
    }
    d->body[o] = '\0';
}

/* Remember a correction ([del] 0) or a withdrawal ([del] 1) of [root]. Newest
 * wins, a tie going to the smaller identifier; a withdrawal is final. Returns
 * 1 when this changed what is known. */
static int ed_note(const char *root, const char *person, const char *ts,
                   const char *vid, const char *text, int del) {
    ed_t *e = 0;
    for (int i = 0; i < g_ned && i < ED_MAX; i++)
        if (str_eq(g_ed[i].root, root) && str_eq(g_ed[i].person, person)) { e = &g_ed[i]; break; }
    if (e) {
        if (e->del) return 0;
        if (!del) {
            unsigned long long a = num(ts), b = num(e->ts);
            if (a < b || (a == b && str_len(vid) && str_cmp(vid, e->vid) >= 0)) return 0;
        }
    } else {
        e = &g_ed[g_ned % ED_MAX];
        g_ned++;
    }
    str_copy(e->root, root, sizeof(e->root));
    str_copy(e->person, person, sizeof(e->person));
    str_copy(e->ts, ts, sizeof(e->ts));
    str_copy(e->vid, vid, sizeof(e->vid));
    e->del = del;
    e->said = 0;
    if (del) e->text[0] = '\0';
    else str_copy(e->text, text, sizeof(e->text));
    return 1;
}

/* What the post [mid] by [person], written at epoch [ots], shows now. */
static void ed_apply(const char *mid, const char *person, const char *ots,
                     char *body, unsigned cap, int *edited, int *deleted) {
    for (int i = 0; i < g_ned && i < ED_MAX; i++) {
        const ed_t *e = &g_ed[i];
        if (!str_eq(e->root, mid) || !str_eq(e->person, person)) continue;
        if (e->del) { *deleted = 1; body[0] = '\0'; return; }
        unsigned long long now = hal_time_epoch();
        if (num(e->ts) > num(ots) && (!now || num(e->ts) <= now + 300ULL)) {
            str_copy(body, e->text, cap);
            *edited = 1;
        }
        g_ed[i].said = 1;               /* the post goes out as it reads now */
    }
}

/* ── Seen ring ───────────────────────────────────────────────────────── */
static int seen(const char *id) {
    for (int i = 0; i < g_nseen && i < SEEN_MAX; i++)
        if (str_eq(g_seen[i], id)) return 1;
    return 0;
}
static void mark_seen(const char *id) {
    str_copy(g_seen[g_nseen % SEEN_MAX], id, sizeof(g_seen[0]));
    g_nseen++;
}

/* One status is one (author, ts) (XPRS.md 7.6 keys a set on `(f, ts)`): the
 * packet as sent, the same packet rebuilt from its parts, and a copy heard
 * again all carry it, while their packet ids differ. The key goes in the seen
 * ring beside the ids ("X1ABC@2026-11-18_17:24:59" never looks like an id),
 * so whichever copy arrives first is the one drawn. */
static void post_key(const char *person, const char *pkt, char *key, unsigned cap) {
    char t[24] = "";
    pkt_get(pkt, "ts", t, sizeof(t));
    str_copy(key, person, cap);
    str_cat(key, "@", cap);
    str_cat(key, t, cap);
}

/* The parts of a set joined as 7.6 says: in order, ONE space between them
 * (a sender splits only at a space, and no part begins or ends with one). */
static void join_parts(const group_t *g, char *out, unsigned cap) {
    out[0] = '\0';
    for (int i = 0; i < g->total; i++) {
        if (i > 0) str_cat(out, " ", cap);
        str_cat(out, g->part[i], cap);
    }
}

/* ── Our own threads ─────────────────────────────────────────────────── */
static int my_thread(const char *id) {
    if (!id || !id[0]) return 0;
    for (int i = 0; i < g_nmine && i < MINE_MAX; i++)
        if (str_eq(g_mine[i], id)) return 1;
    return 0;
}
static int g_mine_dirty = 0;
static void mark_mine(const char *id) {
    if (!id || !id[0] || my_thread(id)) return;
    str_copy(g_mine[g_nmine % MINE_MAX], id, 20);
    g_nmine++;
    g_mine_dirty = 1;
}

/* The ring OUTLIVES this engine, which is why it is written down.
 *
 * A page engine and the background one do not share memory: closing Social
 * hands over to a fresh headless engine that knows nothing, and a post made a
 * minute earlier may not even be in the zx store yet (the archive flushes every
 * 20 s). A reply to it then arrived at an engine that had never heard of the
 * conversation, and the operator was told nothing. */
#define MINE_KEY "xprs.mine.ids"
static void mine_load(void) {
    uint32_t n = hal_kv_get(MINE_KEY, str_len(MINE_KEY), g_kv, sizeof(g_kv) - 1);
    if (n == 0 || n >= sizeof(g_kv)) return;
    g_kv[n] = '\0';
    char one[20]; unsigned o = 0;
    for (const char *p = g_kv; ; p++) {
        if (*p && *p != ',') { if (o < sizeof(one) - 1) one[o++] = *p; continue; }
        one[o] = '\0';
        if (one[0] && g_nmine < MINE_MAX) {
            str_copy(g_mine[g_nmine % MINE_MAX], one, 20);
            g_nmine++;
        }
        o = 0;
        if (!*p) break;
    }
    g_mine_dirty = 0;
}
static void mine_save(void) {
    if (!g_mine_dirty) return;
    g_mine_dirty = 0;
    g_kv[0] = '\0';
    int n = g_nmine < MINE_MAX ? g_nmine : MINE_MAX;
    for (int i = 0; i < n; i++) {
        if (i) str_cat(g_kv, ",", sizeof(g_kv));
        str_cat(g_kv, g_mine[i], sizeof(g_kv));
    }
    hal_kv_set(MINE_KEY, str_len(MINE_KEY), g_kv, str_len(g_kv));
}

/* ── Speaking on the air ─────────────────────────────────────────────────
 * Likes and replies go OUT from here: a like is a reaction (section 6.5) on
 * the status's section-5 id (hal_xprs_post), a reply is itself a status
 * carrying r: (section 27, hal_xprs_status). The core composes and signs
 * both and picks the bearers; this wapp only says what. */
static char g_call[CALL_MAX] = "";
static const char *my_call(void) {
    if (!g_call[0]) {
        unsigned n = hal_identity(g_call, sizeof(g_call) - 1);
        if (n >= sizeof(g_call)) n = sizeof(g_call) - 1;
        g_call[n] = '\0';
        for (int i = 0; g_call[i]; i++) g_call[i] = uc(g_call[i]);
    }
    return g_call;
}

/* Epoch -> "YYYY-MM-DD_hh:mm:ss" UTC (section 4.8). Same civil-date
 * arithmetic the chat wapp uses; exact for any date this will ever stamp. */
static void two(char *d, int v) { d[0] = (char)('0' + (v / 10) % 10); d[1] = (char)('0' + v % 10); }
/* Now, as the seconds the feed sorts by. `ts` in a row from the spool is the
 * unix time (cat_time_fields divides and multiplies it); the packet's
 * "YYYY-MM-DD_hh:mm:ss" is a different thing and putting one where the other
 * belongs produced `"t":2026-08-29_10:40:00000`, which is not JSON — the whole
 * append was dropped by the host and the post never appeared. */
static void epoch_now(char *out, unsigned cap) {
    unsigned long long e = (unsigned long long)hal_time_epoch();
    char tmp[24]; int n = 0;
    if (e == 0) { str_copy(out, "0", cap); return; }
    while (e && n < (int)sizeof(tmp)) { tmp[n++] = (char)('0' + (int)(e % 10)); e /= 10; }
    int o = 0;
    while (n > 0 && o < (int)cap - 1) out[o++] = tmp[--n];
    out[o] = '\0';
}

/* "YYYY-MM-DD_hh:mm:ss" (section 4.8) -> unix seconds, as text.
 *
 * The two doors a post arrives through do not agree about `ts`: a row out of
 * the spool carries the epoch, and a packet delivered live carries the packet's
 * civil timestamp. The feed sorts on the epoch, and a civil timestamp put
 * where it belongs produced `"t":2026-09-10_08:32:06000` -- not JSON, so the
 * host dropped the whole append and a post that HAD arrived never appeared.
 * Converted here, where the difference is known, so one shape reaches the UI.
 */
static void epoch_from_ts(const char *ts, char *out, unsigned cap) {
    long y = 0, mo = 0, d = 0, hh = 0, mi = 0, ss = 0;
    const char *p = ts;
    while (*p >= '0' && *p <= '9') y = y * 10 + (*p++ - '0');
    if (*p == '-') p++;
    while (*p >= '0' && *p <= '9') mo = mo * 10 + (*p++ - '0');
    if (*p == '-') p++;
    while (*p >= '0' && *p <= '9') d = d * 10 + (*p++ - '0');
    if (*p == '_') p++;
    while (*p >= '0' && *p <= '9') hh = hh * 10 + (*p++ - '0');
    if (*p == ':') p++;
    while (*p >= '0' && *p <= '9') mi = mi * 10 + (*p++ - '0');
    if (*p == ':') p++;
    while (*p >= '0' && *p <= '9') ss = ss * 10 + (*p++ - '0');
    if (y < 1970 || mo < 1 || mo > 12 || d < 1 || d > 31) {
        str_copy(out, "0", cap);
        return;
    }
    /* days_from_civil (the inverse of the one stamp_now uses). */
    long yy = y - (mo <= 2 ? 1 : 0);
    long era = (yy >= 0 ? yy : yy - 399) / 400;
    long yoe = yy - era * 400;
    long doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    long days = era * 146097 + doe - 719468;
    long long e = (long long)days * 86400 + hh * 3600 + mi * 60 + ss;
    if (e < 0) e = 0;
    char tmp[24]; int n = 0;
    if (e == 0) { str_copy(out, "0", cap); return; }
    while (e && n < (int)sizeof(tmp)) { tmp[n++] = (char)('0' + (int)(e % 10)); e /= 10; }
    int o = 0;
    while (n > 0 && o < (int)cap - 1) out[o++] = tmp[--n];
    out[o] = '\0';
}

static void stamp_of(unsigned long long e, char *out, unsigned cap) {
    if (cap < 20) { out[0] = '\0'; return; }
    long z = (long)(e / 86400ULL);
    unsigned s = (unsigned)(e % 86400ULL);
    z += 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned long doe = (unsigned long)(z - era * 146097);
    unsigned long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long yy = (long)yoe + era * 400;
    unsigned long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned long mp = (5 * doy + 2) / 153;
    unsigned long dd = doy - (153 * mp + 2) / 5 + 1;
    unsigned long mm = mp < 10 ? mp + 3 : mp - 9;
    int y = (int)(yy + (mm <= 2 ? 1 : 0));
    out[0] = (char)('0' + (y / 1000) % 10);
    out[1] = (char)('0' + (y / 100) % 10);
    out[2] = (char)('0' + (y / 10) % 10);
    out[3] = (char)('0' + y % 10);
    out[4] = '-'; two(out + 5, (int)mm);
    out[7] = '-'; two(out + 8, (int)dd);
    out[10] = '_'; two(out + 11, (int)(s / 3600));
    out[13] = ':'; two(out + 14, (int)((s / 60) % 60));
    out[16] = ':'; two(out + 17, (int)(s % 60));
    out[19] = '\0';
}


/* Tell the host one like vote landed on one post: it tallies per liker in
 * the core activity archive (idempotent), so replays cost nothing. */
static void push_react(const char *mid, const char *from, int like, int mine) {
    str_copy(g_msg, "{\"type\":\"ui.activity.react\",\"mid\":\"", sizeof(g_msg));
    str_cat(g_msg, mid, sizeof(g_msg));
    str_cat(g_msg, "\",\"from\":\"", sizeof(g_msg));
    str_cat(g_msg, from, sizeof(g_msg));
    str_cat(g_msg, "\",\"like\":", sizeof(g_msg));
    str_cat(g_msg, like ? "true" : "false", sizeof(g_msg));
    str_cat(g_msg, ",\"mine\":", sizeof(g_msg));
    str_cat(g_msg, mine ? "true" : "false", sizeof(g_msg));
    str_cat(g_msg, "}", sizeof(g_msg));
    send_msg(g_msg);
}

/* ── Follows (callsigns, kept in host kv) ────────────────────────────── */
#define FOLLOW_KEY "xprs.follow.calls"

static void follows_load(void) {
    g_nfollow = 0;
    uint32_t n = hal_kv_get(FOLLOW_KEY, str_len(FOLLOW_KEY), g_kv, sizeof(g_kv) - 1);
    if (n == 0 || n >= sizeof(g_kv)) { g_kv[0] = '\0'; return; }
    g_kv[n] = '\0';
    /* Stored as "CALL,CALL,CALL" — a list this small does not need JSON. */
    char one[CALL_MAX]; unsigned o = 0;
    for (const char *p = g_kv; ; p++) {
        if (*p && *p != ',') { if (o < sizeof(one) - 1) one[o++] = uc(*p); continue; }
        one[o] = '\0';
        if (one[0] && g_nfollow < FOLLOW_MAX) str_copy(g_follow[g_nfollow++], one, CALL_MAX);
        o = 0;
        if (!*p) break;
    }
}

static void follows_save(void) {
    g_kv[0] = '\0';
    for (int i = 0; i < g_nfollow; i++) {
        if (i) str_cat(g_kv, ",", sizeof(g_kv));
        str_cat(g_kv, g_follow[i], sizeof(g_kv));
    }
    hal_kv_set(FOLLOW_KEY, str_len(FOLLOW_KEY), g_kv, str_len(g_kv));
}

static int followed(const char *call) {
    for (int i = 0; i < g_nfollow; i++) if (str_eq(g_follow[i], call)) return 1;
    return 0;
}

/* Is this a callsign at all (section 3)? `X` or `CT`-style prefix, then
 * letters and digits, 4..9 characters.
 *
 * Guarded because two of the host's profile screens hand over whatever the
 * card was keyed by, which for a NOSTR-authored row is an `npub1…`. Stored as
 * a "callsign" it would sit in the follow list forever, matching no post and
 * telling the operator they follow somebody they do not. */
static int callsign_shaped(const char *c) {
    int n = 0;
    for (const char *p = c; *p; p++, n++) {
        int alnum = (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9');
        if (!alnum) return 0;
    }
    if (n < 4 || n > 9) return 0;
    /* A callsign starts with a letter and carries at least one digit. */
    if (!(c[0] >= 'A' && c[0] <= 'Z')) return 0;
    for (const char *p = c; *p; p++)
        if (*p >= '0' && *p <= '9') return 1;
    return 0;
}

/* Defined with the other UI pushes; the follow list edits below announce
 * themselves through it. */
static void push_followstate(const char *call, int on);

static void follow_add_call(const char *raw) {
    char call[CALL_MAX]; unsigned o = 0;
    /* A suffix names a device; following is a person (section 3.1). */
    for (const char *p = raw; *p && *p != '-' && o < sizeof(call) - 1; p++) {
        if (*p == ' ') continue;
        call[o++] = uc(*p);
    }
    call[o] = '\0';
    if (!call[0] || !callsign_shaped(call) || followed(call) ||
        g_nfollow >= FOLLOW_MAX) {
        if (call[0] && !callsign_shaped(call))
            hal_log(4, "[social] not a callsign — not followed", 39);
        return;
    }
    str_copy(g_follow[g_nfollow++], call, CALL_MAX);
    follows_save();
    push_followstate(call, 1);
}

static void follow_remove_call(const char *raw) {
    char call[CALL_MAX]; unsigned o = 0;
    for (const char *p = raw; *p && *p != '-' && o < sizeof(call) - 1; p++) call[o++] = uc(*p);
    call[o] = '\0';
    for (int i = 0; i < g_nfollow; i++) {
        if (!str_eq(g_follow[i], call)) continue;
        for (int j = i; j + 1 < g_nfollow; j++) str_copy(g_follow[j], g_follow[j + 1], CALL_MAX);
        g_nfollow--;
        follows_save();
        push_followstate(call, 0);
        return;
    }
}

/* ── Notifications (app/docs/notifications.md) ───────────────────────────
 * There is no hal_notify: a notification is a message TYPE on the outbox, and
 * the host routes it. `tag` is the packet's section 5 identifier, which the
 * notification service dedupes once ever and across restarts -- so a backfill
 * cannot replay yesterday's replies as today's buzzes. */
/* [thread] is the post the notification is ABOUT — the conversation to open
 * when it is tapped, as `post:<id>`. Without it the tap lands on the feed and
 * the person has to go and find what they were just told about. */
static void notify_about(const char *tag, const char *who, const char *what,
                         const char *scope, const char *thread) {
    /* Rare by construction — a reply or a like naming something of ours — so
     * one line each is a record of what the operator was told, not chatter. */
    {
        char l[96];
        str_copy(l, "[social] notify ", sizeof(l));
        str_cat(l, who, sizeof(l));
        str_cat(l, what, sizeof(l));
        hal_log(6, l, str_len(l));
    }
    str_copy(g_msg, "{\"type\":\"notify\",\"level\":\"info\",\"title\":\"", sizeof(g_msg));
    str_cat(g_msg, wtr("app.title", "Status"), sizeof(g_msg));
    str_cat(g_msg, "\",\"body\":\"", sizeof(g_msg));
    str_cat(g_msg, who, sizeof(g_msg));
    str_cat(g_msg, what, sizeof(g_msg));
    str_cat(g_msg, "\",\"tag\":\"", sizeof(g_msg));
    str_cat(g_msg, tag, sizeof(g_msg));
    str_cat(g_msg, "\",\"scope\":\"", sizeof(g_msg));
    str_cat(g_msg, scope, sizeof(g_msg));
    if (thread && thread[0]) {
        str_cat(g_msg, "\",\"view\":\"post:", sizeof(g_msg));
        str_cat(g_msg, thread, sizeof(g_msg));
    }
    str_cat(g_msg, "\"}", sizeof(g_msg));
    send_msg(g_msg);
}

/* Say a status through the one door (hal_xprs_post, kind "status"): a post,
 * a reply ([r]), a correction ([edit]) or a withdrawal ([withdraw]). [esc] is
 * the words as the host sent them, already JSON-escaped. The core composes,
 * signs and airs it and writes its section 5 id into [id]. 1 said, 0 refused. */
static char g_say[13000];
static int status_say(const char *esc, const char *r, const char *edit,
                      const char *withdraw, char *id, unsigned cap) {
    str_copy(g_say, "{\"kind\":\"status\"", sizeof(g_say));
    const char *k[4] = {"text", "r", "edit", "withdraw"};
    const char *v[4] = {esc, r, edit, withdraw};
    for (int i = 0; i < 4; i++) {
        if (!v[i] || !v[i][0]) continue;
        str_cat(g_say, ",\"", sizeof(g_say)); str_cat(g_say, k[i], sizeof(g_say));
        str_cat(g_say, "\":\"", sizeof(g_say)); str_cat(g_say, v[i], sizeof(g_say));
        str_cat(g_say, "\"", sizeof(g_say));
    }
    str_cat(g_say, "}", sizeof(g_say));
    id[0] = '\0';
    return hal_xprs_post(g_say, str_len(g_say), id, cap - 1) > 0 && id[0];
}

/* ── The feed ────────────────────────────────────────────────────────── */

/* Said of a post the host may hold and this engine never drew: it corrects
 * what is there and adds nothing. */
static int g_held_only = 0;

/* One post into a chat field. [body] is already JSON-escaped (it came out of
 * the archive's JSON and goes straight back into ours). */
static void feed_append(const char *field, const char *from, const char *body,
                        const char *mid, const char *parent, const char *ts,
                        const char *sig, const char *bearer, int own,
                        const char *source, int edited, int deleted) {
    if (str_eq(field, "activity") && !deleted && !g_held_only) drawn_note(mid, from, ts, parent, body);
    if (str_eq(field, "activity") && deleted) { drawn_t *d = drawn_find(mid); if (d) d->mid[0] = '\0'; }
    str_copy(g_msg, "{\"type\":\"ui.chat.append\",\"field\":\"", sizeof(g_msg));
    str_cat(g_msg, field, sizeof(g_msg));
    str_cat(g_msg, "\",\"message\":{\"dir\":\"", sizeof(g_msg));
    str_cat(g_msg, own ? "out" : "in", sizeof(g_msg));
    str_cat(g_msg, "\",\"from\":\"", sizeof(g_msg));
    str_cat(g_msg, from, sizeof(g_msg));
    str_cat(g_msg, "\",\"author\":\"", sizeof(g_msg));
    str_cat(g_msg, from, sizeof(g_msg));
    str_cat(g_msg, "\",\"text\":\"", sizeof(g_msg));
    str_cat(g_msg, body, sizeof(g_msg));           /* already escaped */
    str_cat(g_msg, "\",\"mid\":\"", sizeof(g_msg));
    str_cat(g_msg, mid, sizeof(g_msg));
    /* A reply to a status is itself a status carrying r: (section 27) — the
     * parent is that id, and the host threads on it. */
    str_cat(g_msg, "\",\"parent\":\"", sizeof(g_msg));
    str_cat(g_msg, parent, sizeof(g_msg));
    str_cat(g_msg, "\",\"pop\":0,\"source\":\"", sizeof(g_msg));
    str_cat(g_msg, source, sizeof(g_msg));
    str_cat(g_msg, "\"", sizeof(g_msg));
    /* 7.8: the host shows `edited` beside the time and a place saying the post
     * was deleted. A post it never held is not drawn as a deleted one. */
    if (edited) str_cat(g_msg, ",\"edited\":true", sizeof(g_msg));
    if (deleted) str_cat(g_msg, ",\"deleted\":true", sizeof(g_msg));
    if (g_held_only) str_cat(g_msg, ",\"held\":true", sizeof(g_msg));
    /* Whether the archive could check the signature is part of the post: a
     * callsign is a label, so "who said this" is the signature's answer. */
    if (sig[0]) {
        str_cat(g_msg, ",\"tags\":[\"", sizeof(g_msg));
        str_cat(g_msg, sig, sizeof(g_msg));
        if (bearer[0]) { str_cat(g_msg, "\",\"", sizeof(g_msg)); str_cat(g_msg, bearer, sizeof(g_msg)); }
        str_cat(g_msg, "\"]", sizeof(g_msg));
    }
    str_cat(g_msg, ",", sizeof(g_msg));
    cat_time_fields(g_msg, ts, sizeof(g_msg));
    str_cat(g_msg, "}}", sizeof(g_msg));
    send_msg(g_msg);
}

/* Find (or start) the part-group a multi-part status belongs to. */
static group_t *group_for(const char *from, const char *ts, int total) {
    for (int i = 0; i < g_ngrp; i++)
        if (str_eq(g_grp[i].from, from) && str_eq(g_grp[i].ts, ts)) return &g_grp[i];
    group_t *g = &g_grp[g_ngrp % PART_MAX];
    if (g_ngrp < PART_MAX) g_ngrp++;
    str_copy(g->from, from, CALL_MAX);
    str_copy(g->ts, ts, sizeof(g->ts));
    g->total = total; g->have = 0;
    for (int i = 0; i < 9; i++) g->part[i][0] = '\0';
    return g;
}



/* Tell the host a post it holds now reads differently: send the same post
 * again with the newest valid words and the flags (it replaces them in place).
 * A withdrawal is sent even for a post not drawn this session, because the
 * host may hold it from an earlier one. */
static void revise(const char *root) {
    drawn_t *d = drawn_find(root);
    ed_t *e = 0;
    for (int i = 0; i < g_ned && i < ED_MAX; i++) {
        if (!str_eq(g_ed[i].root, root)) continue;
        /* A post drawn here belongs to its author: only theirs counts. */
        if (d && !str_eq(g_ed[i].person, d->person)) continue;
        e = &g_ed[i];
        break;
    }
    if (!e) return;
    e->said = 1;
    if (e->del) {
        /* The author is named so the host can check it holds THEIR post. */
        feed_append("activity", e->person, "", root, "", "1", "", "", 0, "xprs", 0, 1);
        return;
    }
    if (!d) {
        /* A post from before this engine started: the host holds it, or
         * nobody here does. It checks the author and that the correction is
         * the later of the two. */
        unsigned long long now = hal_time_epoch();
        if (now && num(e->ts) > now + 300ULL) return;
        g_held_only = 1;
        feed_append("activity", e->person, e->text, root, "", e->ts, "", "", 0, "xprs", 1, 0);
        g_held_only = 0;
        return;
    }
    char body[1100] = "";
    int edited = 0, deleted = 0;
    ed_apply(root, d->person, d->ts, body, sizeof(body), &edited, &deleted);
    if (!edited) return;
    feed_append("activity", d->person, body, root, d->parent, d->ts, "", "",
                str_eq(d->person, my_call()), "xprs", 1, 0);
}

/* The words of a correction, once whole. A correction is split like any
 * status (6.6) and repeats its head in every part, so it is gathered the way a
 * long post is. Returns 1 with the text when complete. */
static int edit_text(const char *pkt, const char *person, char *out, unsigned cap) {
    char nfield[12] = "";
    if (pkt_get(pkt, "n", nfield, sizeof(nfield)) && nfield[0]) {
        int idx = 0, tot = 0; const char *p = nfield;
        while (*p >= '0' && *p <= '9') idx = idx * 10 + (*p++ - '0');
        if (*p == '/') { p++; while (*p >= '0' && *p <= '9') tot = tot * 10 + (*p++ - '0'); }
        if (idx >= 1 && idx <= 9 && tot >= 1 && tot <= 9) {
            char pts[24] = ""; pkt_get(pkt, "ts", pts, sizeof(pts));
            group_t *g = group_for(person, pts, tot);
            char words[1100] = ""; pkt_words(pkt, words, sizeof(words));
            if (!g->part[idx - 1][0]) { str_copy(g->part[idx - 1], words, sizeof(g->part[0])); g->have++; }
            if (g->have < g->total) return 0;
            out[0] = '\0';
            for (int i = 0; i < g->total; i++) str_cat(out, g->part[i], cap);
            add_file_ref(pkt, out, cap);
            return out[0] ? 1 : 0;
        }
    }
    return status_text(pkt, out, cap);
}

/* A correction or a withdrawal met in the spool or on the air: remember it if
 * it verified. Returns 1 when [row] was one (whether or not it counted), so
 * the caller does not draw it as a post. */
static int note_version(const char *row, int *changed, char *root_out) {
    char pkt[1100] = "", from[CALL_MAX] = "", id[20] = "", target[20] = "", root[20] = "";
    row_packet(row, pkt, sizeof(pkt));
    json_raw(row, "from", from, sizeof(from));
    json_raw(row, "id", id, sizeof(id));
    int gone = pkt_get(pkt, "remove", target, sizeof(target));
    int fix = pkt_get(pkt, "edit", root, sizeof(root)) && root[0];
    if (!gone && !fix) return 0;
    *changed = 0;
    if (!sig_verified(row) || !from[0]) return 1;
    char person[CALL_MAX]; person_of(from, person, sizeof(person));
    char wts[24] = "", ets[24] = "";
    pkt_get(pkt, "ts", wts, sizeof(wts));
    epoch_from_ts(wts, ets, sizeof(ets));
    if (gone) {
        if (!str_eq(target, "status")) return 1;
        char r[20] = "";
        if (!pkt_get(pkt, "r", r, sizeof(r)) || !r[0]) return 1;
        *changed = ed_note(r, person, ets, id, "", 1);
        str_copy(root_out, r, 20);
        return 1;
    }
    char text[1100];
    if (!edit_text(pkt, person, text, sizeof(text))) return 1;
    *changed = ed_note(root, person, ets, id, text, 0);
    str_copy(root_out, root, 20);
    return 1;
}

/* Everything in [g_hist] that corrects or withdraws, before any post is drawn.
 * A withdrawal is also told to the host for every post it names: the original
 * may be gone from the spool by now, and the host's own copy still holds the
 * words. */
static void collect_versions(const char *field) {
    unsigned pos = 0;
    int base = g_ngrp;
    (void)base;
    while (next_obj(g_hist, &pos, g_row, sizeof(g_row))) {
        char type[24] = "";
        json_raw(g_row, "type", type, sizeof(type));
        if (!str_eq(type, "status")) continue;
        int changed = 0; char root[20] = "";
        note_version(g_row, &changed, root);
    }
    g_ngrp = 0;                       /* the pieces were only for the above */
    if (!str_eq(field, "activity")) return;
    for (int i = 0; i < g_ned && i < ED_MAX; i++) {
        if (!g_ed[i].del) continue;
        feed_append(field, g_ed[i].person, "", g_ed[i].root, "", "1", "", "", 0,
                    "xprs", 0, 1);
    }
}

/* Read the spool and push anything new into [field].
 *
 * Every status goes out once. A post from a followed callsign is labelled
 * `source:"following"`, everything else `source:"xprs"` -- the host files
 * those into its two archives and the Activity tabs read them, so the
 * narrowing lives where the tabs already are rather than being duplicated
 * here. [match] narrows by words (Search); pass "" for none. */
static void feed_from_spool(const char *field, const char *query,
                            const char *match) {
    int n = hal_xprs_history(query, str_len(query), g_hist, sizeof(g_hist) - 1);
    if (n <= 0) return;                 /* negative = our buffer is too small */
    g_hist[n] = '\0';
    collect_versions(field);

    /* The statuses the spool holds whole (our own as sent, or one a station
     * kept joined): a set of parts with the same (author, ts) is that status
     * again, so it is never drawn a second time from its pieces. */
    static char whole_keys[64][40];
    int nwhole = 0;
    {
        unsigned q = 0;
        while (nwhole < 64 && next_obj(g_hist, &q, g_row, sizeof(g_row))) {
            char t[24] = "", f[CALL_MAX] = "", w[1100] = "", x[12] = "";
            json_raw(g_row, "type", t, sizeof(t));
            if (!str_eq(t, "status")) continue;
            json_raw(g_row, "from", f, sizeof(f));
            row_packet(g_row, w, sizeof(w));
            if (!w[0] || pkt_get(w, "n", x, sizeof(x))) continue;
            char who[CALL_MAX]; unsigned o = 0;
            for (const char *c = f; *c && *c != '-' && o < sizeof(who) - 1; c++) who[o++] = uc(*c);
            who[o] = '\0';
            post_key(who, w, whole_keys[nwhole++], sizeof(whole_keys[0]));
        }
    }

    /* The spool is newest first; walk it backwards is not possible in one
     * pass over a flat string, so collect ids first and emit oldest-last —
     * the host feed sorts by "t" anyway, so order here only affects which
     * ones win the seen-ring when the window is larger than the ring. */
    unsigned pos = 0;
    while (next_obj(g_hist, &pos, g_row, sizeof(g_row))) {
        char type[24] = "";
        json_raw(g_row, "type", type, sizeof(type));
        /* A reaction (6.5) is a tally on a post, never a row of its own. */
        if (str_eq(type, "reaction")) {
            char rid[20] = "", rfrom[CALL_MAX] = "", rpkt[600] = "";
            json_raw(g_row, "id", rid, sizeof(rid));
            json_raw(g_row, "from", rfrom, sizeof(rfrom));
            row_packet(g_row, rpkt, sizeof(rpkt));
            if (!rid[0] || !rfrom[0] || seen(rid)) continue;
            char tgt[12] = "", act[12] = "";
            pkt_get(rpkt, "r", tgt, sizeof(tgt));
            int add = pkt_get(rpkt, "add", act, sizeof(act)) && str_eq(act, "like");
            int rem = !add && pkt_get(rpkt, "remove", act, sizeof(act)) && str_eq(act, "like");
            if (!tgt[0] || (!add && !rem)) continue;
            mark_seen(rid);
            char person[CALL_MAX]; unsigned o = 0;
            for (const char *p = rfrom; *p && *p != '-' && o < sizeof(person) - 1; p++) person[o++] = uc(*p);
            person[o] = '\0';
            push_react(tgt, person, add, str_eq(person, my_call()));
            continue;
        }
        if (!str_eq(type, "status")) continue;

        char id[20] = "", from[CALL_MAX] = "", ts[24] = "", sig[16] = "",
             bearer[12] = "", pkt[1100] = "", own[8] = "";
        json_raw(g_row, "id", id, sizeof(id));
        json_raw(g_row, "from", from, sizeof(from));
        json_raw(g_row, "ts", ts, sizeof(ts));
        json_raw(g_row, "sig", sig, sizeof(sig));
        json_raw(g_row, "bearer", bearer, sizeof(bearer));
        json_raw(g_row, "own", own, sizeof(own));
        row_packet(g_row, pkt, sizeof(pkt));
        if (!id[0] || !pkt[0]) continue;
        {   /* A correction or a withdrawal is a version, never a post (7.8). */
            char x[12] = "";
            if (pkt_get(pkt, "edit", x, sizeof(x)) || pkt_get(pkt, "remove", x, sizeof(x))) continue;
        }

        /* The bare callsign is the person (section 3.1). */
        char person[CALL_MAX]; unsigned o = 0;
        for (const char *p = from; *p && *p != '-' && o < sizeof(person) - 1; p++) person[o++] = uc(*p);
        person[o] = '\0';

        const char *source = followed(person) ? "following" : "xprs";

        char body[1100] = "";
        if (!status_text(pkt, body, sizeof(body))) continue;
        int edited = 0, deleted = 0;
        ed_apply(id, person, ts, body, sizeof(body), &edited, &deleted);
        if (deleted && !str_eq(field, "activity")) continue;
        if (match[0]) {
            /* Find: posts (the words), people (who wrote), or either. */
            int people = str_eq(g_kind, "people"), posts = str_eq(g_kind, "posts");
            int hit = (!people && contains_ci(body, match)) ||
                      (!posts && contains_ci(person, match));
            if (!hit) continue;
        }

        /* r: names the status this one replies to (section 27). */
        char parent[12] = "";
        pkt_get(pkt, "r", parent, sizeof(parent));

        /* Section 6.6: `n:i/k` means this is one piece of a longer status. */
        char nfield[12] = "";
        if (pkt_get(pkt, "n", nfield, sizeof(nfield)) && nfield[0]) {
            int idx = 0, tot = 0; const char *p = nfield;
            while (*p >= '0' && *p <= '9') idx = idx * 10 + (*p++ - '0');
            if (*p == '/') { p++; while (*p >= '0' && *p <= '9') tot = tot * 10 + (*p++ - '0'); }
            if (idx >= 1 && idx <= 9 && tot >= 1 && tot <= 9) {
                char pts[24] = ""; pkt_get(pkt, "ts", pts, sizeof(pts));
                group_t *g = group_for(person, pts, tot);
                /* Every part repeats `file:` (7.7.7): keep the words of each
                 * part and name the picture once, on the whole. */
                char words[1100] = ""; pkt_words(pkt, words, sizeof(words));
                if (!g->part[idx - 1][0]) { str_copy(g->part[idx - 1], words, sizeof(g->part[0])); g->have++; }
                if (g->have < g->total) continue;    /* still incomplete */
                if (seen(id)) continue;
                char key[40];
                post_key(person, pkt, key, sizeof(key));
                if (seen(key)) continue;
                int held_whole = 0;
                for (int i = 0; i < nwhole && !held_whole; i++)
                    held_whole = str_eq(whole_keys[i], key);
                if (held_whole) continue;   /* drawn from the whole packet */
                mark_seen(key);
                char whole[2200] = "";
                join_parts(g, whole, sizeof(whole));
                add_file_ref(pkt, whole, sizeof(whole));
                int wed = 0, wdel = 0;
                ed_apply(id, person, ts, whole, sizeof(whole), &wed, &wdel);
                if (wdel && !str_eq(field, "activity")) continue;
                mark_seen(id);
                if (str_eq(own, "true")) { mark_mine(id); mark_mine(parent); }
                feed_append(field, person, whole, id, parent, ts, sig, bearer, str_eq(own, "true"), source, wed, wdel);
                continue;
            }
        }

        if (seen(id)) continue;
        {
            char key[40];
            post_key(person, pkt, key, sizeof(key));
            if (seen(key)) continue;
            mark_seen(key);
        }
        mark_seen(id);
        if (str_eq(own, "true")) { mark_mine(id); mark_mine(parent); }
        feed_append(field, person, body, id, parent, ts, sig, bearer, str_eq(own, "true"), source, edited, deleted);
    }
}

/* ── One packet, live ────────────────────────────────────────────────────
 *
 * The core publishes every packet it accepts on a topic named after its type
 * (`xprs.status`, `xprs.reaction`), the moment it has it. That is the same
 * post the spool will hand back at the next flush, so the row is built the
 * same way and marked seen under the same section 5 identifier -- whichever
 * copy arrives first wins, and the other one is a no-op.
 *
 * The event carries `packet` (the core's parse), as a spool row does, so the
 * reading below is the reading feed_from_spool already does; nothing about a
 * packet is read two different ways here.
 *
 * [live] is 1 for a packet arriving now and 0 for the backfill. It decides one
 * thing only: whether this may raise a notification. A restart re-reads sixty
 * rows, and a person who opens Social should not be told sixty times.
 *
 * It is drawn whether or not a page is attached: a host with no page puts the
 * row in the feed's store, so opening the page has nothing to copy.
 */
/* Does [text] name this station, `@` + our callsign (XPRS.md 7.5.2)? The
 * callsign ends at the first character that is not one; `-` or `/` and an
 * SSID after it are still us. */
static int is_call_char(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}
static int mentions_me(const char *text) {
    const char *me = my_call();
    unsigned ml = str_len(me);
    if (!ml) return 0;
    for (const char *p = text; *p; p++) {
        if (*p != '@' || (p != text && is_call_char(p[-1]))) continue;
        unsigned i = 0;
        while (i < ml && p[1 + i] == me[i]) i++;
        if (i == ml && !is_call_char(p[1 + ml])) return 1;
    }
    return 0;
}

static void row_from_event(const char *row, int live) {
    char type[24] = "";
    json_raw(row, "type", type, sizeof(type));

    /* An archive hands over what was said while this device was away, up to a
     * month of it the first time. An answer from yesterday is still news; one
     * from weeks ago is drawn and not announced. */
    {
        char wts[24] = "", ets[24] = "";
        json_raw(row, "ts", wts, sizeof(wts));
        epoch_from_ts(wts, ets, sizeof(ets));
        unsigned long long said = (unsigned long long)num(ets), now = hal_time_epoch();
        if (said && now > said + NOTIFY_MAX_AGE_S) live = 0;
    }

    char id[20] = "", from[CALL_MAX] = "", pkt[1100] = "";
    json_raw(row, "id", id, sizeof(id));
    json_raw(row, "from", from, sizeof(from));
    row_packet(row, pkt, sizeof(pkt));
    if (!id[0] || !from[0] || !pkt[0]) return;

    /* The bare callsign is the person (section 3.1). */
    char person[CALL_MAX]; unsigned o = 0;
    for (const char *p = from; *p && *p != '-' && o < sizeof(person) - 1; p++)
        person[o++] = uc(*p);
    person[o] = '\0';
    const int ours = str_eq(person, my_call());

    if (str_eq(type, "reaction")) {
        char tgt[20] = "", act[12] = "";
        pkt_get(pkt, "r", tgt, sizeof(tgt));
        if (pkt_get(pkt, "add", act, sizeof(act)) && str_eq(act, "repost")) {
            /* Somebody passed a post of ours on (7.5.1). */
            if (tgt[0] && !seen(id)) {
                mark_seen(id);
                if (live && !ours && my_thread(tgt))
                    notify_about(id, person, wtr("msg.reposted_your_post", " reposted your post"), "app", tgt);
            }
            return;
        }
        int add = pkt_get(pkt, "add", act, sizeof(act)) && str_eq(act, "like");
        int rem = !add && pkt_get(pkt, "remove", act, sizeof(act)) && str_eq(act, "like");
        if (!tgt[0] || (!add && !rem) || seen(id)) return;
        mark_seen(id);
        push_react(tgt, person, add, ours);
        /* Somebody liked something of ours. A card, not a buzz in a pocket. */
        if (live && add && !ours && my_thread(tgt))
            notify_about(id, person, wtr("msg.liked_your_post", " liked your post"), "app", tgt);
        return;
    }
    if (!str_eq(type, "status")) return;
    {   /* 7.8: a correction or a withdrawal, never a post of its own. */
        int changed = 0; char root[20] = "";
        if (note_version(row, &changed, root)) {
            if (changed) revise(root);
            return;
        }
    }
    if (seen(id)) return;

    char wts[24] = "", ts[24] = "", sig[16] = "", bearer[12] = "", body[2200] = "";
    json_raw(row, "ts", wts, sizeof(wts));
    epoch_from_ts(wts, ts, sizeof(ts));
    json_raw(row, "sig", sig, sizeof(sig));
    json_raw(row, "bearer", bearer, sizeof(bearer));

    /* 7.6: a part is never a post. It joins its set; the set is drawn once,
     * complete, joined with single spaces -- as the spool walk does. */
    char nfield[12] = "";
    if (pkt_get(pkt, "n", nfield, sizeof(nfield)) && nfield[0]) {
        int idx = 0, tot = 0; const char *p = nfield;
        while (*p >= '0' && *p <= '9') idx = idx * 10 + (*p++ - '0');
        if (*p == '/') { p++; while (*p >= '0' && *p <= '9') tot = tot * 10 + (*p++ - '0'); }
        if (idx < 1 || idx > 9 || tot < 1 || tot > 9 || idx > tot) return;
        char pts[24] = ""; pkt_get(pkt, "ts", pts, sizeof(pts));
        group_t *g = group_for(person, pts, tot);
        char words[1100] = ""; pkt_words(pkt, words, sizeof(words));
        if (!g->part[idx - 1][0]) { str_copy(g->part[idx - 1], words, sizeof(g->part[0])); g->have++; }
        if (g->have < g->total) return;     /* still incomplete: held */
        join_parts(g, body, sizeof(body));
        add_file_ref(pkt, body, sizeof(body));
    } else if (!status_text(pkt, body, sizeof(body))) {
        return;
    }
    {
        char key[40];
        post_key(person, pkt, key, sizeof(key));
        if (seen(key)) return;               /* this status is already drawn */
        mark_seen(key);
    }

    char parent[20] = "";
    pkt_get(pkt, "r", parent, sizeof(parent));

    mark_seen(id);
    /* Ours: this post, and the conversation it was an answer in. Somebody who
     * replies to either is replying to us. */
    if (ours) { mark_mine(id); mark_mine(parent); }
    /* A correction that was heard first is applied now (7.8.1); a post that
     * was already withdrawn is not drawn at all. */
    int edited = 0, deleted = 0;
    ed_apply(id, person, ts, body, sizeof(body), &edited, &deleted);
    if (!deleted)
        feed_append("activity", person, body, id, parent, ts, sig, bearer, ours,
                    followed(person) ? "following" : "xprs", edited, 0);

    /* Somebody answered in a conversation we are part of. */
    /* The thread is the parent's: opening it shows what was said and the
     * answer under it, which is the exchange the person was told about. */
    if (live && !ours && my_thread(parent))
        notify_about(id, person, wtr("msg.replied_to_you", " replied to you"), "both", parent);
    /* Named in it (7.5.2): `@` and our callsign. The thread to open is
     * this post's own. */
    else if (live && !ours && mentions_me(body))
        notify_about(id, person, wtr("msg.mentioned_you", " mentioned you"), "both", id);
}

/* Which conversations are ours, learned from the spool at startup.
 *
 * Draws nothing and marks nothing as seen: a background engine has no page,
 * and the ring that decides what has been SHOWN must stay empty so opening
 * Social still fills the feed. What this fills is the OTHER ring — the posts
 * of ours a reply could name — without which a station that was restarted
 * knows none of its own conversations and quietly stops telling its operator
 * that somebody answered.
 *
 * One read of forty rows, once, when the engine starts. */
static void mine_from_spool(void) {
    static const char *q = "{\"limit\":40,\"types\":[\"status\"]}";
    int n = hal_xprs_history(q, str_len(q), g_hist, sizeof(g_hist) - 1);
    if (n <= 0) return;
    g_hist[n] = '\0';
    unsigned pos = 0;
    while (next_obj(g_hist, &pos, g_row, sizeof(g_row))) {
        char own[8] = "", id[20] = "", pkt[1100] = "";
        json_raw(g_row, "own", own, sizeof(own));
        if (!str_eq(own, "true")) continue;
        json_raw(g_row, "id", id, sizeof(id));
        row_packet(g_row, pkt, sizeof(pkt));
        if (!id[0]) continue;
        mark_mine(id);
        char parent[20] = "";
        if (pkt[0] && pkt_get(pkt, "r", parent, sizeof(parent)))
            mark_mine(parent);
    }
}

/* ── Following panel ─────────────────────────────────────────────────── */
/* Tell the host we follow (or no longer follow) [call].
 *
 * The list is OURS — following is local and never a packet (XPRS.md 16.2) —
 * but the feed the host renders has a "Following" tab, and it cannot narrow
 * anything by a list it has never been shown. The host keeps its copy in
 * memory only, so this is re-sent on every `ready`: after a restart it knew
 * nobody, and the tab was empty however many people were followed here. */
static void push_followstate(const char *call, int on) {
    str_copy(g_msg, "{\"type\":\"social.followstate\",\"callsign\":\"", sizeof(g_msg));
    str_cat(g_msg, call, sizeof(g_msg));
    str_cat(g_msg, "\",\"on\":", sizeof(g_msg));
    str_cat(g_msg, on ? "true" : "false", sizeof(g_msg));
    str_cat(g_msg, "}", sizeof(g_msg));
    send_msg(g_msg);
}

static void push_follows(void) {
    for (int i = 0; i < g_nfollow; i++) push_followstate(g_follow[i], 1);

    str_copy(g_msg, "{\"type\":\"ui.people.set\",\"field\":\"follows_list\",\"sections\":"
                    "[{\"title\":\"", sizeof(g_msg));
    str_cat(g_msg, wtr("section.following", "Following"), sizeof(g_msg));
    str_cat(g_msg, " (", sizeof(g_msg));
    char cnt[8]; int v = g_nfollow, o = 0; char tmp[8];
    if (!v) { cnt[0] = '0'; cnt[1] = '\0'; }
    else { while (v) { tmp[o++] = (char)('0' + v % 10); v /= 10; } int k = 0; while (o) cnt[k++] = tmp[--o]; cnt[k] = '\0'; }
    str_cat(g_msg, cnt, sizeof(g_msg));
    str_cat(g_msg, ")\",\"items\":[", sizeof(g_msg));
    for (int i = 0; i < g_nfollow; i++) {
        if (i) str_cat(g_msg, ",", sizeof(g_msg));
        str_cat(g_msg, "{\"id\":\"", sizeof(g_msg));
        str_cat(g_msg, g_follow[i], sizeof(g_msg));
        str_cat(g_msg, "\",\"title\":\"", sizeof(g_msg));
        str_cat(g_msg, g_follow[i], sizeof(g_msg));
        str_cat(g_msg, "\",\"subtitle\":\"", sizeof(g_msg));
        str_cat(g_msg, wtr("row.heard_over_the_air", "heard over the air"), sizeof(g_msg));
        str_cat(g_msg, "\"}", sizeof(g_msg));
    }
    str_cat(g_msg, "]}]}", sizeof(g_msg));
    send_msg(g_msg);
}

static void clear_field(const char *field) {
    str_copy(g_msg, "{\"type\":\"ui.chat.clear\",\"field\":\"", sizeof(g_msg));
    str_cat(g_msg, field, sizeof(g_msg));
    str_cat(g_msg, "\"}", sizeof(g_msg));
    send_msg(g_msg);
}

/* ── Module ──────────────────────────────────────────────────────────── */
int32_t module_init(void) {
    hal_log(6, "[social] up — XPRS only", 24);
    /* The feed's source is the spool, and the core says when the spool grew --
     * once per flush, which is also once per burst. This used to be a database
     * read every 2.8 seconds on a 700ms clock, whose answer on a quiet radio
     * is always the same sixty rows. */
    {
        /* Live, per packet type (section 4.2): the core publishes a status the
         * moment it accepts one, so a post from anybody is on the timeline
         * without waiting for the archive's flush. */
        static const char *live = "xprs.status";
        hal_event_subscribe(live, str_len(live));
        static const char *react = "xprs.reaction";
        hal_event_subscribe(react, str_len(react));
        /* And the backfill: what a restart missed, and the parts that only
         * become a post once the whole set has arrived. */
        static const char *t = "core.archive";
        hal_event_subscribe(t, str_len(t));
    }
    follows_load();
    /* Say who we follow, HERE.
     *
     * Not a ui.* message — the host reads this whether or not a page has
     * attached, and drains the outbox immediately after init. It cannot wait
     * for `ready`: nothing in the host sends that command, so the branch that
     * handles it has never run, and the host's copy of the follow list (memory
     * only) stayed empty through every launch — which is what emptied the
     * Following tab. */
    for (int i = 0; i < g_nfollow; i++) push_followstate(g_follow[i], 1);
    /* Which threads are ours, so a reply arriving before anybody opens the
     * page is still recognised as somebody answering us. What we wrote down
     * first (it survives the handover between this engine and the page's),
     * then the spool for anything older than the note. */
    mine_load();
    mine_from_spool();
    mine_save();
    {
        char l[64];
        str_copy(l, "[social] up, threads of mine: ", sizeof(l));
        char n[8]; int v = g_nmine, o = 0;
        if (v == 0) n[o++] = '0';
        else { char t[8]; int k = 0; while (v && k < 7) { t[k++] = (char)('0' + v % 10); v /= 10; }
               while (k > 0) n[o++] = t[--k]; }
        n[o] = '\0';
        str_cat(l, n, sizeof(l));
        hal_log(6, l, str_len(l));
    }
    /* Nothing is pushed here: init runs before the page's first frame, which
     * waits for it. The first event after it catches up ([catch_up]): the
     * page sends one once that frame is up, a background engine gets one with
     * the first packet or when the spool grew. */
    g_fill_pending = 1;
    return 0;
}

/* The newest [limit] posts, then the newest [limit] likes. Read apart: in one
 * window a busy week of likes left no room for the posts themselves. */
static void feed_window(int limit) {
    static const char *kinds[2] = { "status", "reaction" };
    for (int i = 0; i < 2; i++) {
        char q[96];
        str_copy(q, limit > 60 ? "{\"limit\":120,\"types\":[\"" : "{\"limit\":60,\"types\":[\"", sizeof(q));
        str_cat(q, kinds[i], sizeof(q));
        str_cat(q, "\"]}", sizeof(q));
        feed_from_spool("activity", q, "");
    }
}

/* The newest hundred of each, from the spool. What a host is given that has
 * no feed of its own yet: the first time ever, a spool made anew, and a
 * terminal, which holds nothing between two logins. */
static void fill_page(void) {
    g_nseen = 0;
    g_ngrp = 0;
    feed_window(120);
}

/* ── Only what is new ────────────────────────────────────────────────────
 *
 * The host keeps the feed, so opening the page has nothing to copy. What was
 * filed in the spool since this wapp last read it is read once and handed on:
 * the packets that came between two engines, and those a restart left unread.
 * The place is kept in kv; the engine of the page and the one in the
 * background go on from the same one.
 *
 * This used to be the newest hundred and twenty posts and as many likes, read,
 * taken apart, sent and written again at every opening: 200 to 330 ms of the
 * thread that draws, for a page that had not changed (TANK2, 2026-12-28). */
#define PLACE_KEY "xprs.feed.after"
#define CATCH_UP_S 600ULL               /* nobody looking: at most this often */
static unsigned long long g_caught_at = 0;

static long long place_load(void) {
    char v[24] = "";
    uint32_t n = hal_kv_get(PLACE_KEY, str_len(PLACE_KEY), v, sizeof(v) - 1);
    if (n == 0 || n >= sizeof(v)) return -1;
    v[n] = '\0';
    return v[0] >= '0' && v[0] <= '9' ? (long long)num(v) : -1;
}
static void digits(char *out, unsigned cap, unsigned long long v) {
    char t[24]; int k = 0; unsigned o = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 23);
    while (k > 0 && o < cap - 1) out[o++] = t[--k];
    out[o] = '\0';
}

/* The answer's last element, `{"next":N,...}`; 0 when there is none, which is
 * a host that does not keep places. */
static int answer_place(unsigned long long *next, int *more, int *reset) {
    unsigned pos = 0;
    char v[24] = "";
    int got = 0;
    while (next_obj(g_hist, &pos, g_row, sizeof(g_row))) {
        /* A row has an id; the place has not. */
        char id[20] = "";
        if (json_raw(g_row, "id", id, sizeof(id))) continue;
        if (!json_raw(g_row, "next", v, sizeof(v))) continue;
        *next = num(v);
        v[0] = '\0'; json_raw(g_row, "more", v, sizeof(v)); *more = str_eq(v, "true");
        v[0] = '\0'; json_raw(g_row, "reset", v, sizeof(v)); *reset = str_eq(v, "true");
        got = 1;
    }
    return got;
}

/* [ask]: the person is looking, so the archives are asked for news too; it
 * comes as events. [fresh]: the host was given nothing yet by this engine. */
static void catch_up(int ask, int fresh) {
    g_caught_at = (unsigned long long)hal_time_epoch();
    for (int round = 0; round < 3; round++) {
        long long at = place_load();
        char q[140] = "{\"limit\":", n[24];
        str_cat(q, at < 0 ? "1" : "60", sizeof(q));
        str_cat(q, ",\"types\":[\"status\",\"reaction\"],\"after\":", sizeof(q));
        if (at < 0) str_cat(q, "-1", sizeof(q));
        else { digits(n, sizeof(n), (unsigned long long)at); str_cat(q, n, sizeof(q)); }
        if (ask && round == 0) str_cat(q, ",\"ask\":true", sizeof(q));
        str_cat(q, "}", sizeof(q));
        /* With no place yet the question is only where the spool ends. */
        if (at >= 0) feed_from_spool("activity", q, "");
        else {
            int k = hal_xprs_history(q, str_len(q), g_hist, sizeof(g_hist) - 1);
            g_hist[k > 0 ? k : 0] = '\0';
        }
        unsigned long long next = 0; int more = 0, reset = 0;
        if (!answer_place(&next, &more, &reset)) {
            if (fresh) fill_page(); else feed_window(60);
            return;
        }
        if (reset) fill_page();
        /* A correction whose post was not among these rows. */
        for (int i = 0; i < g_ned && i < ED_MAX; i++)
            if (!g_ed[i].said) revise(g_ed[i].root);
        digits(n, sizeof(n), next);
        hal_kv_set(PLACE_KEY, str_len(PLACE_KEY), n, str_len(n));
        if (reset || !more) return;
    }
    /* More than that: the next time the spool grows, or the page opens. */
}

/* Something happened: a packet arrived, or the spool grew.
 *
 * A live packet is appended on its own -- one row, no query. The spool is
 * read when it grew, and then only what is new in it: a person watching sees
 * what an archive sent at once, and with nobody looking it is a look every
 * ten minutes for what no event brought. */
static void drain_core_events(void) {
    static char topic[48];
    /* A delivered packet, not a counter: the row carries the packet, the
     * provenance and the signature verdict. 256 bytes held none of it. */
    static char data[4096];
    int grew = 0;
    for (int guard = 0; guard < 16; guard++) {
        if (hal_event_available() == 0) break;
        if (hal_event_recv(topic, sizeof(topic) - 1, data, sizeof(data) - 1) == 0)
            break;
        if (str_eq(topic, "core.archive")) { grew = 1; continue; }
        if (str_eq(topic, "xprs.status") || str_eq(topic, "xprs.reaction"))
            row_from_event(data, 1);
    }
    if (grew && (hal_ui_attached() ||
                 (unsigned long long)hal_time_epoch() >= g_caught_at + CATCH_UP_S))
        catch_up(0, 0);
    mine_save();
}


/* ── The versions of one post, back to the original ──────────────────────
 * Read from the spool at the moment it is asked for: the feed holds only the
 * newest version, and the archive keeps every one (7.8.1). */
#define HV_MAX 12
typedef struct {
    char ets[24];                       /* epoch of the version, as text    */
    char wts[24];                       /* its ts:, as the packet says it   */
    int  orig;
    int  total, have;
    char part[9][260];
} hv_t;
static hv_t g_hv[HV_MAX];
static int  g_nhv;

static hv_t *hv_for(const char *wts, int orig, int total) {
    for (int i = 0; i < g_nhv; i++)
        if (g_hv[i].orig == orig && str_eq(g_hv[i].wts, wts)) return &g_hv[i];
    if (g_nhv >= HV_MAX) return 0;
    hv_t *h = &g_hv[g_nhv++];
    str_copy(h->wts, wts, sizeof(h->wts));
    epoch_from_ts(wts, h->ets, sizeof(h->ets));
    h->orig = orig;
    h->total = total;
    h->have = 0;
    for (int i = 0; i < 9; i++) h->part[i][0] = '\0';
    return h;
}

static void push_history(const char *mid) {
    drawn_t *d = drawn_find(mid);
    if (!mid[0] || !d) return;
    char who[CALL_MAX];
    str_copy(who, d->person, sizeof(who));
    char q[96];
    str_copy(q, "{\"limit\":200,\"types\":[\"status\"],\"from\":\"", sizeof(q));
    str_cat(q, who, sizeof(q));
    str_cat(q, "\"}", sizeof(q));
    int n = hal_xprs_history(q, str_len(q), g_hist, sizeof(g_hist) - 1);
    if (n <= 0) return;
    g_hist[n] = '\0';
    g_nhv = 0;
    unsigned pos = 0;
    while (next_obj(g_hist, &pos, g_row, sizeof(g_row))) {
        char from[CALL_MAX] = "", pkt[1100] = "", id[20] = "", person[CALL_MAX];
        json_raw(g_row, "from", from, sizeof(from));
        row_packet(g_row, pkt, sizeof(pkt));
        json_raw(g_row, "id", id, sizeof(id));
        person_of(from, person, sizeof(person));
        if (!str_eq(person, who) || !pkt[0]) continue;
        char x[20] = "", wts[24] = "", ets[24] = "";
        pkt_get(pkt, "ts", wts, sizeof(wts));
        epoch_from_ts(wts, ets, sizeof(ets));
        int is_edit = pkt_get(pkt, "edit", x, sizeof(x)) && str_eq(x, mid);
        int is_orig = 0;
        if (!is_edit) {
            char y[12] = "";
            if (pkt_get(pkt, "edit", y, sizeof(y)) || pkt_get(pkt, "remove", y, sizeof(y))) continue;
            is_orig = str_eq(id, mid) || str_eq(ets, d->ts);
            if (!is_orig) continue;
        } else if (num(ets) <= num(d->ts)) {
            continue;                    /* not later than the original: discarded */
        }
        int idx = 1, tot = 1;
        char nf[12] = "";
        if (pkt_get(pkt, "n", nf, sizeof(nf)) && nf[0]) {
            idx = 0; tot = 0; const char *p = nf;
            while (*p >= '0' && *p <= '9') idx = idx * 10 + (*p++ - '0');
            if (*p == '/') { p++; while (*p >= '0' && *p <= '9') tot = tot * 10 + (*p++ - '0'); }
            if (idx < 1 || idx > 9 || tot < 1 || tot > 9) continue;
        }
        hv_t *h = hv_for(wts, is_orig, tot);
        if (!h) continue;
        char words[1100] = ""; pkt_words(pkt, words, sizeof(words));
        if (!h->part[idx - 1][0]) { str_copy(h->part[idx - 1], words, sizeof(h->part[0])); h->have++; }
    }

    str_copy(g_msg, "{\"type\":\"ui.convo.history\",\"id\":\"activity\",\"mid\":\"", sizeof(g_msg));
    str_cat(g_msg, mid, sizeof(g_msg));
    str_cat(g_msg, "\",\"versions\":[", sizeof(g_msg));
    int first = 1;
    const int off = hal_time_utc_offset();
    int used[HV_MAX] = { 0 };
    for (;;) {
        int best = -1;
        for (int i = 0; i < g_nhv; i++) {
            if (used[i] || g_hv[i].have < g_hv[i].total) continue;
            if (best < 0 || num(g_hv[i].ets) < num(g_hv[best].ets)) best = i;
        }
        if (best < 0 || str_len(g_msg) > 13000) break;
        used[best] = 1;
        const hv_t *h = &g_hv[best];
        char st[24];
        stamp_of((unsigned long long)((long long)num(h->ets) + (long long)off * 60), st, sizeof(st));
        if (!first) str_cat(g_msg, ",", sizeof(g_msg));
        first = 0;
        str_cat(g_msg, "{\"text\":\"", sizeof(g_msg));
        for (int i = 0; i < h->total; i++) str_cat(g_msg, h->part[i], sizeof(g_msg));
        str_cat(g_msg, "\",\"date\":\"", sizeof(g_msg));
        char date[12]; str_copy(date, st, sizeof(date)); date[10] = '\0';
        str_cat(g_msg, date, sizeof(g_msg));
        str_cat(g_msg, "\",\"time\":\"", sizeof(g_msg));
        char clock[8] = { st[11], st[12], ':', st[14], st[15], 0 };
        str_cat(g_msg, clock, sizeof(g_msg));
        str_cat(g_msg, "\",\"by\":\"", sizeof(g_msg));
        str_cat(g_msg, who, sizeof(g_msg));
        str_cat(g_msg, "\",\"role\":\"author\"}", sizeof(g_msg));
    }
    str_cat(g_msg, "]}", sizeof(g_msg));
    send_msg(g_msg);
}

/* No clock: a feed changes when a packet is spooled, and the core says so. */
int32_t module_tick(void) {
    return 0;
}

/* ── What a person does, for the page's buttons and for a terminal's commands
 * (cli.c) alike. Words come JSON-escaped, as the host sends them. 1 done. ── */

/* The post is drawn now, keyed on the section 5 identifier the core hands back:
 * the copy that returns off the air or out of the spool carries the same one and
 * the seen-ring swallows it. */
int status_post(const char *esc) {
    if (!esc[0]) return 0;
    char mid[24] = "";
    unsigned long long t0 = (unsigned long long)hal_time_epoch();
    if (!status_say(esc, 0, 0, 0, mid, sizeof(mid))) {
        hal_log(4, "[social] post refused by the core", 33);
        notify_about("", "", wtr("msg.could_not_post", "Could not post"), "app", "");
        return 0;
    }
    char ts[24]; epoch_now(ts, sizeof(ts));
    mark_seen(mid);
    mark_mine(mid);
    /* A long post goes out in parts (7.6), and those parts come back with ids of
     * their own. The core stamped the packet while it was composing it, between
     * t0 and now: mark this post's (author, ts) for each of those seconds (one
     * or two), so its parts never draw it a second time. */
    unsigned long long t1 = (unsigned long long)hal_time_epoch();
    for (unsigned long long t = t0; t0 && t <= t1 && t <= t0 + 2; t++) {
        char st[24], key[40];
        stamp_of(t, st, sizeof(st));
        str_copy(key, my_call(), sizeof(key));
        str_cat(key, "@", sizeof(key));
        str_cat(key, st, sizeof(key));
        mark_seen(key);
    }
    feed_append("activity", my_call(), esc, mid, "", ts, "verified", "", 1, "xprs", 0, 0);
    return 1;
}

/* A like (6.5), or taking it back, on the status's id, said to everybody. The
 * vote is in the tally now, not after the spool round trip. */
int status_like(const char *mid, int unlike) {
    if (!mid[0] || !my_call()[0]) return 0;
    char j[120] = "{\"scope\":\"global\",\"react\":\"";
    str_cat(j, unlike ? "unlike" : "like", sizeof(j));
    str_cat(j, "\",\"r\":\"", sizeof(j)); str_cat(j, mid, sizeof(j));
    str_cat(j, "\"}", sizeof(j));
    char rid[8];
    if (hal_xprs_post(j, str_len(j), rid, sizeof(rid)) <= 0) {
        hal_log(4, "[social] like refused by the core", 34);
        return 0;
    }
    push_react(mid, my_call(), !unlike, 1);
    return 1;
}

/* A reply is a status with the parent named (section 27): the core builds
 * `t:status ... r:<parent>`, signs it and splits it if it has to. */
int status_reply(const char *mid, const char *esc) {
    if (!mid[0] || !esc[0]) return 0;
    char rid[24] = "";
    if (!status_say(esc, mid, 0, 0, rid, sizeof(rid))) {
        hal_log(4, "[social] reply refused by the core", 34);
        return 0;
    }
    char ts[24]; epoch_now(ts, sizeof(ts));
    mark_seen(rid);
    mark_mine(rid);
    mark_mine(mid);      /* we are in this conversation now */
    feed_append("activity", my_call(), esc, rid, mid, ts, "verified", "", 1, "xprs", 0, 0);
    return 1;
}

/* XPRS.md 7.8.1: correct one of OUR posts. The new words show at once, keyed on
 * the original, which stays in the archive. */
int status_edit(const char *mid, const char *esc) {
    drawn_t *d = drawn_find(mid);
    if (!mid[0] || !esc[0] || !d || !str_eq(d->person, my_call())) return 0;
    char vid[24] = "";
    /* An edit repeats the whole packet (7.8.1): a reply stays one. */
    if (!status_say(esc, d->parent, mid, 0, vid, sizeof(vid))) {
        hal_log(4, "[social] edit refused by the core", 33);
        return 0;
    }
    char ets[24]; epoch_now(ets, sizeof(ets));
    if (num(ets) <= num(d->ts)) {          /* the same second */
        unsigned long long t = num(d->ts) + 1;
        int n = 0; char tmp[24];
        while (t) { tmp[n++] = (char)('0' + (int)(t % 10)); t /= 10; }
        int o = 0; while (n) ets[o++] = tmp[--n];
        ets[o] = '\0';
    }
    ed_note(mid, my_call(), ets, vid, esc, 0);
    revise(mid);
    return 1;
}

/* XPRS.md 7.8.2: `r:<id> remove:status`. Every holder is asked to destroy the
 * words of every version, and it cannot itself be withdrawn. */
int status_unsend(const char *mid) {
    drawn_t *d = drawn_find(mid);
    if (!mid[0] || !d || !str_eq(d->person, my_call())) return 0;
    char wid[24] = "";
    if (!status_say(0, 0, 0, mid, wid, sizeof(wid))) {
        hal_log(4, "[social] withdrawal refused by the core", 38);
        return 0;
    }
    ed_note(mid, my_call(), "1", "", "", 1);
    revise(mid);
    return 1;
}

/* The spool searched for g_query, into its own field. */
static void search_run(void) {
    clear_field("search_results");
    int keep = g_nseen; g_nseen = 0;   /* search has its own field */
    /* When: a window on the packet's own ts:, asked of the core. */
    char q[120] = "{\"limit\":200,\"types\":[\"status\"]";
    unsigned long long back = str_eq(g_when, "day") ? 86400ULL
                            : str_eq(g_when, "week") ? 7 * 86400ULL
                            : str_eq(g_when, "month") ? 30 * 86400ULL : 0;
    unsigned long long now = (unsigned long long)hal_time_epoch();
    if (back && now > back) {
        char since[24]; stamp_of(now - back, since, sizeof(since));
        str_cat(q, ",\"since\":\"", sizeof(q)); str_cat(q, since, sizeof(q));
        str_cat(q, "\"", sizeof(q));
    }
    str_cat(q, "}", sizeof(q));
    feed_from_spool("search_results", q, g_query);
    g_nseen = keep;
}
void status_find(const char *words) {
    str_copy(g_query, words, sizeof(g_query));
    str_copy(g_kind, "all", sizeof(g_kind));
    str_copy(g_when, "any", sizeof(g_when));
    search_run();
}

/* The posts on the page, newest first. */
int status_posts(status_row *out, int max) {
    int n = 0;
    for (int i = 0; i < g_ndrawn && i < DRAWN_MAX; i++) {
        const drawn_t *d = &g_drawn[i];
        if (!d->mid[0]) continue;
        int at = n < max ? n++ : max - 1;
        if (at == max - 1 && n == max && num(d->ts) < out[at].ts) continue;
        while (at > 0 && out[at - 1].ts < num(d->ts)) { out[at] = out[at - 1]; at--; }
        out[at].mid = d->mid; out[at].who = d->person; out[at].parent = d->parent;
        out[at].body = d->body; out[at].ts = num(d->ts);
        out[at].mine = str_eq(d->person, my_call());
    }
    return n;
}

int32_t module_handle_event(void) {
    /* The host bundles EVERY scalar field into each command message, so this
     * buffer sizes the whole field map and not the one value we want. At 6 KB
     * a long-enough map pushed `activity_input` past the end and the post was
     * read as empty: no status, no error, nothing anywhere. Sized for the map
     * with room to spare, and a truncated read is now visible rather than
     * silently short. */
    /* The first event after the start catches up (module_init). */
    if (g_fill_pending) {
        g_fill_pending = 0;
        if (hal_ui_attached()) { follows_load(); push_follows(); }
        catch_up(hal_ui_attached(), 1);
    }
    drain_core_events();
    static char buf[24576];
    uint32_t n = hal_msg_recv(buf, sizeof(buf) - 1);
    if (n == 0) return 0;
    if (n >= sizeof(buf) - 1) hal_log(4, "[social] event truncated", 25);
    buf[n] = '\0';

    /* Another wapp asks who this person follows (people.following,
     * apps/wapp-interfaces.md 5): the list is this wapp's (XPRS.md 16.2),
     * so it answers from it and nothing else holds a copy. */
    {
        char ty[32] = "";
        if (json_raw(buf, "type", ty, sizeof(ty)) && str_eq(ty, "widget.request")) {
            char w[48] = "", rid[64] = "";
            json_raw(buf, "widget", w, sizeof(w));
            json_raw(buf, "req_id", rid, sizeof(rid));
            str_copy(g_msg, "{\"type\":\"widget.response\",\"req_id\":\"", sizeof(g_msg));
            str_cat(g_msg, rid, sizeof(g_msg));
            if (str_eq(w, "people.following")) {
                follows_load();
                str_cat(g_msg, "\",\"result\":{\"calls\":[", sizeof(g_msg));
                for (int i = 0; i < g_nfollow; i++) {
                    if (i) str_cat(g_msg, ",", sizeof(g_msg));
                    str_cat(g_msg, "\"", sizeof(g_msg));
                    str_cat(g_msg, g_follow[i], sizeof(g_msg));
                    str_cat(g_msg, "\"", sizeof(g_msg));
                }
                str_cat(g_msg, "]}}", sizeof(g_msg));
            } else {
                str_cat(g_msg, "\",\"error\":\"unknown: not provided here\"}", sizeof(g_msg));
            }
            send_msg(g_msg);
            return 0;
        }
    }

    if (social_cli(buf)) { mine_save(); return 0; }

    char cmd[64] = "";
    if (!json_raw(buf, "command", cmd, sizeof(cmd))) return 0;

    if (str_eq(cmd, "ready") || str_eq(cmd, "refresh") ||
        str_eq(cmd, "activity_refresh")) {
        follows_load();
        push_follows();
        catch_up(1, 1);

    } else if (str_eq(cmd, "activity_send")) {
        /* The post, twice over: on the screen now, on the air in the core's
         * own time.
         *
         * hal_xprs_post composes and signs before it returns and hands back
         * the section 5 identifier, so the row can be drawn immediately and
         * keyed on the name the packet already has. The copy that comes back
         * -- off the air, or out of the spool at the next flush -- carries the
         * same id and the seen-ring swallows it, so the feed shows it once.
         *
         * This used to be aired by the host instead, because a post from here
         * once vanished. The cause was a 6 KB event buffer that truncated the
         * text to empty (the buffer above is 24 KB now), not the round trip.
         * The core still owns every transport decision; this asks it to
         * publish and says so on screen. */
        char text[6000] = "";
        if (json_raw(buf, "activity_input", text, sizeof(text))) status_post(text);

    } else if (str_eq(cmd, "clear_feed")) {
        g_nseen = 0;
        clear_field("activity");

    } else if (str_eq(cmd, "search_go") || str_eq(cmd, "search_input_changed") ||
               str_eq(cmd, "search_kind_changed") ||
               str_eq(cmd, "search_when_changed")) {
        json_raw(buf, "search_input", g_query, sizeof(g_query));
        json_raw(buf, "search_kind", g_kind, sizeof(g_kind));
        json_raw(buf, "search_when", g_when, sizeof(g_when));
        search_run();

    } else if (str_eq(cmd, "follow_add")) {
        /* The host names an action's companion input after the field. */
        char v[64] = "";
        if (json_raw(buf, "follow_input", v, sizeof(v)) && v[0]) follow_add_call(v);
        push_follows();

    } else if (str_eq(cmd, "profile_follow") || str_eq(cmd, "profile_unfollow")) {
        /* The Follow button on a post's author. For an XPRS feed the author
         * IS the callsign, so there is no short-key to resolve back. */
        char v[64] = "";
        if (json_raw(buf, "profile_target", v, sizeof(v)) && v[0]) {
            if (str_eq(cmd, "profile_follow")) follow_add_call(v);
            else follow_remove_call(v);
        }
        push_follows();

    } else if (str_eq(cmd, "follows_list_unfollow")) {
        char v[64] = "";
        if (json_raw(buf, "follows_list_id", v, sizeof(v)) && v[0]) follow_remove_call(v);
        push_follows();

    } else if (str_eq(cmd, "follows_list")) {
        push_follows();

    } else if (str_eq(cmd, "activity_like")) {
        /* A like on a post: a reaction (6.5) on its id; retracting one
         * removes it. The core composes and signs it and picks the bearers; the vote
         * also lands in the local tally NOW rather than after the spool
         * round trip. */
        char mid[20] = "", set[8] = "";
        json_raw(buf, "activity_mid", mid, sizeof(mid));
        json_raw(buf, "activity_set", set, sizeof(set));
        status_like(mid, set[0] == '0');

    } else if (str_eq(cmd, "activity_reply")) {
        /* A reply is itself a status carrying r: (section 27). */
        /* A reply is one packet like a post; its words arrive JSON-escaped,
         * so the buffers hold the escaped form of a whole packet. */
        char mid[24] = "", esc[1200] = "";
        json_raw(buf, "activity_target_mid", mid, sizeof(mid));
        json_raw(buf, "activity_input", esc, sizeof(esc));
        status_reply(mid, esc);

    } else if (str_eq(cmd, "activity_edit")) {
        /* XPRS.md 7.8.1: correct one of OUR posts. The core builds
         * `edit:<id>` (and splits and signs it); the new words show at once,
         * keyed on the original. The original stays in the archive. */
        char mid[24] = "", esc[1200] = "";
        json_raw(buf, "activity_mid", mid, sizeof(mid));
        json_raw(buf, "activity_input", esc, sizeof(esc));
        status_edit(mid, esc);

    } else if (str_eq(cmd, "activity_unsend")) {
        /* XPRS.md 7.8.2: `r:<id> remove:status`, composed by the core. A withdrawal asks every
         * holder to destroy the words of every version, and cannot itself be
         * withdrawn. */
        char mid[24] = "";
        json_raw(buf, "activity_mid", mid, sizeof(mid));
        status_unsend(mid);

    } else if (str_eq(cmd, "activity_history")) {
        char mid[24] = "";
        json_raw(buf, "activity_mid", mid, sizeof(mid));
        push_history(mid);

    } else if (str_eq(cmd, "activity_repost")) {
        /* XPRS.md 7.5.1: passing a post on is `add:repost`, a reaction;
         * the core also re-airs the original, signature untouched. Taking
         * it back (`activity_set` "0") is `remove:repost`, like an unlike. */
        char mid[20] = "", set[4] = "1";
        json_raw(buf, "activity_mid", mid, sizeof(mid));
        json_raw(buf, "activity_set", set, sizeof(set));
        if (mid[0] && my_call()[0]) {
            char j[120] = "{\"scope\":\"global\",\"react\":\"";
            str_cat(j, str_eq(set, "0") ? "unrepost" : "repost", sizeof(j));
            str_cat(j, "\",\"r\":\"", sizeof(j));
            str_cat(j, mid, sizeof(j));
            str_cat(j, "\"}", sizeof(j));
            char rid[8];
            if (hal_xprs_post(j, str_len(j), rid, sizeof(rid)) <= 0)
                hal_log(4, "[social] repost refused by the core", 35);
        }
    }
    /* Once per pass, and only when something changed. */
    mine_save();
    return 0;
}

/* 0 = no clock: see module_tick. */
int32_t module_tick_interval_ms(void) { return 0; }

void module_destroy(void) {}
