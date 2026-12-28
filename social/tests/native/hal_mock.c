/*
 * Native mock HAL for the Social wapp tests.
 *
 * The interesting surface is small: what the wapp asks the core to publish
 * (hal_xprs_post), what it draws (hal_msg_send), what the
 * core tells it (the event queue), and what the spool answers
 * (hal_xprs_history). Everything else is canned.
 *
 * hal_xprs_post hands back a section 5 identifier the way the real core
 * does, because the whole point of the feature under test is that the wapp
 * can draw its own post before anything has been aired.
 */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* ── the core's codec, for the fixtures ─────────────────────────────────
 *
 * The fixtures write a packet the way the spec shows it, "wire":"t:status
 * f:X1FRND ... m:words". The host never hands a wapp that any more: it hands
 * "packet", the packet parsed by the core in its JSON form (XPRS.md 4.10).
 * So every row the tests feed in goes through this first, the way the
 * host's _packetRows does: "wire" dropped, "packet" in its place. m: runs to
 * the end (the fixtures put nothing after it). */
static unsigned put_esc(char *out, unsigned o, unsigned cap, const char *s, unsigned n) {
    for (unsigned i = 0; i < n && o + 3 < cap; i++) {
        if (s[i] == '"' || s[i] == '\\') out[o++] = '\\';
        out[o++] = s[i];
    }
    return o;
}

/* The JSON form of a spec-written packet [wire] into [out]. */
void mock_packet(const char *wire, char *out, unsigned cap) {
    unsigned o = 0;
    out[o++] = '{';
    const char *p = wire;
    int first = 1;
    while (*p && o + 8 < cap) {
        while (*p == ' ') p++;
        const char *k = p;
        while (*p && *p != ':' && *p != ' ') p++;
        if (*p != ':') { while (*p && *p != ' ') p++; continue; }
        unsigned kl = (unsigned)(p - k);
        p++;
        const char *v = p;
        int m = kl == 1 && k[0] == 'm';
        while (*p && (m || *p != ' ')) p++;
        if (!first) out[o++] = ',';
        out[o++] = '"';
        o = put_esc(out, o, cap, k, kl);
        out[o++] = '"'; out[o++] = ':'; out[o++] = '"';
        o = put_esc(out, o, cap, v, (unsigned)(p - v));
        out[o++] = '"';
        first = 0;
    }
    out[o++] = '}';
    out[o] = '\0';
}

/* [in] with every "wire":"..." member turned into "packet":{...}. */
static void core_rows(const char *in, char *out, unsigned cap) {
    static const char pat[] = "\"wire\":\"";
    unsigned o = 0;
    while (*in && o + 1 < cap) {
        if (strncmp(in, pat, sizeof(pat) - 1)) { out[o++] = *in++; continue; }
        in += sizeof(pat) - 1;
        char wire[4096]; unsigned w = 0;
        while (*in && *in != '"' && w + 1 < sizeof(wire)) {
            if (*in == '\\' && in[1]) in++;
            wire[w++] = *in++;
        }
        wire[w] = '\0';
        if (*in == '"') in++;
        char pk[8192];
        mock_packet(wire, pk, sizeof(pk));
        o += (unsigned)snprintf(out + o, cap - o, "\"packet\":%s", pk);
        if (o >= cap) o = cap - 1;
    }
    out[o] = '\0';
}

/* ── outbox capture (hal_msg_send) ─────────────────────────────────────── */
#define CAP_MAX 128
static char *g_cap[CAP_MAX];
static int   g_capn = 0;
void cap_clear(void) { for (int i = 0; i < g_capn; i++) free(g_cap[i]); g_capn = 0; }
int  cap_count(void) { return g_capn; }
const char *cap_find(const char *s) { for (int i = 0; i < g_capn; i++) if (strstr(g_cap[i], s)) return g_cap[i]; return ""; }
int  cap_contains(const char *s) {
    for (int i = 0; i < g_capn; i++) if (strstr(g_cap[i], s)) return 1;
    return 0;
}
/* How many captured messages contain [s] — a feed that shows one post twice
 * is the failure this whole change is about, so it has to be countable. */
int cap_count_of(const char *s) {
    int n = 0;
    for (int i = 0; i < g_capn; i++) if (strstr(g_cap[i], s)) n++;
    return n;
}
const char *cap_at(int i) { return (i >= 0 && i < g_capn) ? g_cap[i] : ""; }
/* Every `"t":` a captured message carries must be a NUMBER — the feed sorts on
 * it, and the host parses the whole message as JSON before it ever gets there.
 * A wire timestamp put where the epoch belongs made `"t":2026-08-29_10:40:00000`
 * and the host dropped the append silently: the post was published, and simply
 * never appeared. Substring assertions all passed while that was true. */
int cap_time_numeric(void) {
    for (int i = 0; i < g_capn; i++) {
        const char *p = g_cap[i];
        while ((p = strstr(p, "\"t\":")) != NULL) {
            p += 4;
            if (*p < '0' || *p > '9') return 0;
            while (*p >= '0' && *p <= '9') p++;
            if (*p != ',' && *p != '}') return 0;
        }
    }
    return 1;
}
void hal_msg_send(const char *json, uint32_t len) {
    if (g_capn >= CAP_MAX) return;
    char *c = (char *)malloc(len + 1);
    memcpy(c, json, len); c[len] = '\0';
    g_cap[g_capn++] = c;
}

/* ── injectable command inbox (hal_msg_recv) ───────────────────────────── */
static char g_inbox[8192];
static int  g_inbox_set = 0;
void inbox_set(const char *json) {
    snprintf(g_inbox, sizeof(g_inbox), "%s", json);
    g_inbox_set = 1;
}
int32_t hal_msg_available(void) { return g_inbox_set; }
int32_t hal_msg_recv(char *out, uint32_t cap) {
    if (!g_inbox_set) return 0;
    int n = (int)strlen(g_inbox);
    if (n > (int)cap) n = (int)cap;
    memcpy(out, g_inbox, n);
    g_inbox_set = 0;
    return n;
}

/* ── the core's event queue ────────────────────────────────────────────── */
#define EV_MAX 16
static char g_ev_topic[EV_MAX][48];
static char g_ev_data[EV_MAX][4096];
static int  g_evn = 0, g_evi = 0;
#define SUB_MAX 8
static char g_sub[SUB_MAX][48];
static int  g_subn = 0;
void events_clear(void) { g_evn = 0; g_evi = 0; }
void subs_clear(void) { g_subn = 0; }
int  subscribed(const char *topic) {
    for (int i = 0; i < g_subn; i++) if (!strcmp(g_sub[i], topic)) return 1;
    return 0;
}
void event_push(const char *topic, const char *data) {
    if (g_evn >= EV_MAX) return;
    snprintf(g_ev_topic[g_evn], sizeof(g_ev_topic[0]), "%s", topic);
    core_rows(data ? data : "", g_ev_data[g_evn], sizeof(g_ev_data[0]));
    g_evn++;
}
int32_t hal_event_subscribe(const char *topic, uint32_t len) {
    if (g_subn >= SUB_MAX) return -1;
    int n = (int)len < 47 ? (int)len : 47;
    memcpy(g_sub[g_subn], topic, n);
    g_sub[g_subn][n] = '\0';
    g_subn++;
    return 0;
}
int32_t hal_event_available(void) { return g_evi < g_evn; }
int32_t hal_event_recv(char *topic, uint32_t tcap, char *data, uint32_t dcap) {
    if (g_evi >= g_evn) return 0;
    snprintf(topic, tcap, "%s", g_ev_topic[g_evi]);
    snprintf(data, dcap, "%s", g_ev_data[g_evi]);
    g_evi++;
    return 1;
}

/* ── what the wapp asked the core to publish ───────────────────────────── */
static char g_last_text[6000];
static char g_last_reply[32];
static int  g_status_calls = 0;
static char g_last_wire[600];
static int  g_send_calls = 0;
static int  g_status_fail = 0;
static int  g_id_seq = 0;
static void mock_post_reset(void);
void publish_clear(void) {
    g_last_text[0] = g_last_reply[0] = g_last_wire[0] = '\0';
    g_status_calls = g_send_calls = 0;
    mock_post_reset();
}
void status_fails(int on) { g_status_fail = on; }
const char *last_status_text(void) { return g_last_text; }
const char *last_status_reply(void) { return g_last_reply; }
/* The identifier the core handed back for the last publish — what the wapp
 * keys its own row on, and what a reply to it must name. */
static char g_last_id[32];
const char *last_status_id(void) { return g_last_id; }
const char *last_wire(void) { return g_last_wire; }
int  status_calls(void) { return g_status_calls; }
int  send_calls(void) { return g_send_calls; }

/* A correction (XPRS.md 7.8.1): what the core was asked to compose. */
static char g_edit_text[6000], g_edit_orig[32], g_edit_reply[32];
static int  g_edit_calls = 0;
const char *last_edit_text(void) { return g_edit_text; }
const char *last_edit_orig(void) { return g_edit_orig; }
const char *last_edit_reply(void) { return g_edit_reply; }
int edit_calls(void) { return g_edit_calls; }
/* A withdrawal (7.8.2): the identifier the core was asked to take back. */
static char g_withdrawn[32];
const char *last_withdrawn(void) { return g_withdrawn; }

/* "key":"value" out of the JSON the wapp handed the door, escapes kept. */
static void jv(const char *json, const char *key, char *out, unsigned cap) {
    char pat[32]; snprintf(pat, sizeof(pat), "\"%s\":\"", key);
    out[0] = '\0';
    const char *p = strstr(json, pat);
    if (!p) return;
    p += strlen(pat);
    unsigned o = 0;
    while (*p && *p != '"' && o < cap - 1) {
        if (*p == '\\' && p[1]) { out[o++] = p[1]; p += 2; continue; }
        out[o++] = *p++;
    }
    out[o] = '\0';
}

/* The one door (hal_xprs_post): what the wapp asked to be said, verbatim. A
 * status ("kind":"status") is a post, a reply, an edit or a withdrawal, and
 * comes back with an identifier the way the real core does, because the
 * wapp draws its own post before anything has been aired. */
static int g_post_calls; static char g_last_post[13000];
static void mock_post_reset(void) { g_post_calls = 0; g_last_post[0] = 0; g_withdrawn[0] = 0; }
int post_calls(void) { return g_post_calls; }
const char *last_post(void) { return g_last_post; }
int32_t hal_xprs_post(const char *json, uint32_t len, char *id_out, uint32_t id_cap) {
    g_post_calls++;
    snprintf(g_last_post, sizeof(g_last_post), "%.*s", (int)len, json);
    if (strstr(g_last_post, "\"kind\":\"status\"")) {
        char text[6000], r[32], edit[32], gone[32];
        jv(g_last_post, "text", text, sizeof(text));
        jv(g_last_post, "r", r, sizeof(r));
        jv(g_last_post, "edit", edit, sizeof(edit));
        jv(g_last_post, "withdraw", gone, sizeof(gone));
        if (gone[0]) {
            snprintf(g_withdrawn, sizeof(g_withdrawn), "%s", gone);
        } else if (edit[0]) {
            g_edit_calls++;
            snprintf(g_edit_text, sizeof(g_edit_text), "%s", text);
            snprintf(g_edit_orig, sizeof(g_edit_orig), "%s", edit);
            snprintf(g_edit_reply, sizeof(g_edit_reply), "%s", r);
        } else {
            g_status_calls++;
            snprintf(g_last_text, sizeof(g_last_text), "%s", text);
            snprintf(g_last_reply, sizeof(g_last_reply), "%s", r);
        }
        if (g_status_fail || (!text[0] && !gone[0])) return 0;
        snprintf(g_last_id, sizeof(g_last_id), "%s%03d", edit[0] ? "edit" : "mine", ++g_id_seq);
        if (id_cap > 0) snprintf(id_out, id_cap, "%s", g_last_id);
        return 2;
    }
    if (id_cap > 0) snprintf(id_out, id_cap, "p%05d", ++g_id_seq);
    return 2;
}
/* The packet door, JSON form only (a wire is refused, as the host does).
 * Status never uses it: everything it says goes through hal_xprs_post. */
int32_t hal_xprs_send(const char *json, uint32_t len, char *id_out, uint32_t id_cap) {
    g_send_calls++;
    int n = (int)len < (int)sizeof(g_last_wire) - 1 ? (int)len : (int)sizeof(g_last_wire) - 1;
    memcpy(g_last_wire, json, n); g_last_wire[n] = '\0';
    if (!len || json[0] != '{') return -1;
    if (id_cap > 0) snprintf(id_out, id_cap, "s%05d", ++g_id_seq);
    return 0;
}

/* ── the spool ─────────────────────────────────────────────────────────── */
static char g_hist[16384] = "[]";
/* The query VERBATIM, exactly as many bytes as the wapp said it was handing
 * over. A length that does not match the string is invisible to a substring
 * assertion and fatal in the host, which parses the buffer as JSON and falls
 * back to "no filter" when it throws — so a read meant for statuses quietly
 * became the newest 200 rows of anything. */
static char g_last_query[256];
const char *last_query(void) { return g_last_query; }
void history_set(const char *json) { core_rows(json, g_hist, sizeof(g_hist)); }
/* A host that keeps places (XprsArchive.filedSince): the spool ends at
 * [end], and [json] is what was filed after [from]. */
static char g_new[16384] = "[]";
static int g_places = 0, g_place_from = 0, g_place_end = 0, g_place_asks = 0, g_full_asks = 0;
void places_off(void) { g_places = 0; }
void places_set(int from, int end, const char *json) {
    core_rows(json, g_new, sizeof(g_new));
    g_places = 1; g_place_from = from; g_place_end = end; g_place_asks = g_full_asks = 0;
}
int place_asks(void) { return g_place_asks; }
int full_asks(void) { return g_full_asks; }
int32_t hal_xprs_history(const char *query, uint32_t qlen, char *out, uint32_t cap) {
    if (g_places) {
        char q[256]; unsigned k = qlen < sizeof(q) - 1 ? qlen : sizeof(q) - 1;
        memcpy(q, query, k); q[k] = '\0';
        const char *a = strstr(q, "\"after\":");
        if (a) {
            int at = atoi(a + 8), reset = at < 0 || at > g_place_end;
            g_place_asks++;
            char body[16384];
            snprintf(body, sizeof(body), "%s", !reset && at <= g_place_from ? g_new : "[]");
            body[strlen(body) - 1] = '\0';
            int n = snprintf(out, cap, "%s%s{\"next\":%d,\"more\":false,\"reset\":%s}]", body,
                             strlen(body) > 1 ? "," : "", g_place_end, reset ? "true" : "false");
            memcpy(g_last_query, q, k + 1);
            return n;
        }
        if (strstr(q, "\"limit\":120")) g_full_asks++;
    }
    unsigned qn = qlen < sizeof(g_last_query) - 1 ? qlen : sizeof(g_last_query) - 1;
    memcpy(g_last_query, query, qn);
    g_last_query[qn] = '\0';
    int n = (int)strlen(g_hist);
    if (n > (int)cap) return -n;
    memcpy(out, g_hist, n);
    return n;
}

/* ── the rest of the surface ───────────────────────────────────────────── */
static int g_attached = 1;
void ui_attached(int on) { g_attached = on; }
int32_t hal_ui_attached(void) { return g_attached; }

int32_t hal_identity(char *out, uint32_t cap) {
    const char *j = "X1SELF";
    int n = (int)strlen(j);
    if (n > (int)cap) return -n;
    memcpy(out, j, n);
    return n;
}
static int64_t g_now = 1788000000;
void set_now(int64_t v) { g_now = v; }
int32_t hal_time_utc_offset(void) { return 0; }
int64_t hal_time_epoch(void) { return g_now; }
/* No lang/ in the harness: every wtr() falls back to its English literal. */
uint32_t hal_i18n_get(const char *k, uint32_t kl, char *o, uint32_t cap) { (void)k; (void)kl; (void)o; (void)cap; return 0; }
void hal_log(int32_t level, const char *msg, uint32_t len) {
    (void)level; (void)msg; (void)len;
}
/* Per KEY, because the wapp keeps two lists here (the follows and the threads
 * that are ours) and one shared slot would let each answer with the other's
 * value — which is not a bug the wapp could ever have. Survives a "restart"
 * in a test (module_init again) exactly as the host's store does. */
#define KV_MAX 8
static struct { char key[32]; char val[2048]; } g_kv[KV_MAX];
static int g_kvn = 0;
void kv_clear(void) { g_kvn = 0; }
int32_t hal_kv_get(const char *k, uint32_t klen, char *out, uint32_t cap) {
    char key[32];
    unsigned n = klen < sizeof(key) - 1 ? klen : sizeof(key) - 1;
    memcpy(key, k, n); key[n] = '\0';
    for (int i = 0; i < g_kvn; i++) {
        if (strcmp(g_kv[i].key, key) != 0) continue;
        int len = (int)strlen(g_kv[i].val);
        if (len > (int)cap) return -len;
        memcpy(out, g_kv[i].val, len);
        return len;
    }
    return 0;
}
int32_t hal_kv_set(const char *k, uint32_t klen, const char *v, uint32_t vlen) {
    char key[32];
    unsigned n = klen < sizeof(key) - 1 ? klen : sizeof(key) - 1;
    memcpy(key, k, n); key[n] = '\0';
    int slot = -1;
    for (int i = 0; i < g_kvn; i++) if (!strcmp(g_kv[i].key, key)) { slot = i; break; }
    if (slot < 0) { if (g_kvn >= KV_MAX) return -1; slot = g_kvn++; }
    snprintf(g_kv[slot].key, sizeof(g_kv[slot].key), "%s", key);
    unsigned m = vlen < sizeof(g_kv[0].val) - 1 ? vlen : sizeof(g_kv[0].val) - 1;
    memcpy(g_kv[slot].val, v, m); g_kv[slot].val[m] = '\0';
    return 0;
}
