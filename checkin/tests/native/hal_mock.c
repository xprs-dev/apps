/*
 * A native HAL for the Check-in wapp's tests: an in-memory KV, captures of
 * what the wapp says, airs, messages and fetches, an event queue, a station
 * list, an archive answer, a clock and a position the test moves. The
 * callsign is switchable, so one process plays the station and the chaser.
 * hal_db_* is the real database: sdk/hal_db_zx.c, a zx store, as in the app.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

char g_mock_call[16] = "X1CHSR";
uint32_t hal_identity(char *b, uint32_t cap) { uint32_t n = strlen(g_mock_call); if (n > cap) n = cap; memcpy(b, g_mock_call, n); return n; }
char g_mock_dev[16] = "X3STN1";       /* this device's own station */
uint32_t hal_identity_device(char *b, uint32_t cap) { uint32_t n = strlen(g_mock_dev); if (n > cap) n = cap; memcpy(b, g_mock_dev, n); return n; }
char g_owned[200] = "[]";             /* hal_xprs_owned: the stations the person owns */
int32_t hal_xprs_owned(char *out, uint32_t cap) { uint32_t n = strlen(g_owned); if (n > cap) return -1; memcpy(out, g_owned, n); return (int32_t)n; }
void hal_log(int32_t level, const char *m, uint32_t n) { (void)level; (void)m; (void)n; }

uint64_t g_now = 1786960000ULL;          /* 2026-08-17_09:46:40 */
uint64_t hal_time_epoch(void) { return g_now; }
uint64_t hal_time_ms(void) { return g_now * 1000ULL; }
int32_t g_offset = 60;
int32_t hal_time_utc_offset(void) { return g_offset; }
int32_t g_lat = (int32_t)0x80000000, g_lon = (int32_t)0x80000000;
int32_t hal_sensor_gps_lat(void) { return g_lat; }
int32_t hal_sensor_gps_lon(void) { return g_lon; }

/* ── kv ── */
static struct { char k[32]; char v[512]; } kv[32];
uint32_t hal_kv_get(const char *k, uint32_t kl, char *out, uint32_t cap)
{
    for (int i = 0; i < 32; i++)
        if (strlen(kv[i].k) == kl && !memcmp(kv[i].k, k, kl)) {
            uint32_t n = strlen(kv[i].v);
            if (n > cap) n = cap;
            memcpy(out, kv[i].v, n);
            return n;
        }
    return 0;
}
int32_t hal_kv_set(const char *k, uint32_t kl, const char *v, uint32_t vl)
{
    int f = -1;
    for (int i = 0; i < 32; i++) {
        if (strlen(kv[i].k) == kl && !memcmp(kv[i].k, k, kl)) { f = i; break; }
        if (!kv[i].k[0] && f < 0) f = i;
    }
    if (f < 0) return -1;
    snprintf(kv[f].k, sizeof kv[0].k, "%.*s", (int)kl, k);
    snprintf(kv[f].v, sizeof kv[0].v, "%.*s", (int)vl, v);
    return 0;
}

/* ── what the wapp says, airs, messages, fetches ── */
char g_said[512][4096];
int  g_said_n;
void hal_msg_send(const char *j, uint32_t n)
{
    if (g_said_n < 512) snprintf(g_said[g_said_n++], sizeof g_said[0], "%.*s", (int)n, j);
}
/* What the wapp hands hal_xprs_send: the packet's JSON form, as the host
 * takes it. The mock plays the core's codec (mock_wire) only to give the
 * section 5 identifier back and to keep its own copy in the archive, as the
 * core does; a wire string is refused like the host refuses it. */
char g_aired[64][1600];
char g_aired_id[64][8];
int  g_aired_n;
int  g_aired_not_json;
static char g_kept[64][1600], g_kept_id[64][8];
int32_t g_send_rc;
void al_id(const char *wire, unsigned len, char out[7]);

/* The value of the JSON string at p into out; p past it. */
static const char *mock_str(const char *p, char *out, unsigned cap)
{
    unsigned o = 0;
    if (*p != '"') return 0;
    for (p++; *p && *p != '"'; p++) {
        char c = *p;
        if (c == '\\' && p[1]) {
            p++;
            c = *p == 'n' ? '\n' : *p == 't' ? '\t' : *p;
        }
        if (o + 1 < cap) out[o++] = c;
    }
    out[o] = 0;
    return *p ? p + 1 : 0;
}

/* The core's encoding of a JSON-form packet: t: first, m: last. */
int mock_wire(const char *json, char *out, unsigned cap)
{
    char keys[24][16], vals[24][1024];
    int n = 0;
    const char *p = json;
    out[0] = 0;
    while (*p == ' ') p++;
    if (*p != '{') return 0;
    p++;
    while (*p && *p != '}' && n < 24) {
        while (*p == ' ' || *p == ',') p++;
        if (!(p = mock_str(p, keys[n], sizeof keys[n]))) return 0;
        if (*p++ != ':') return 0;
        if (!(p = mock_str(p, vals[n], sizeof vals[n]))) return 0;
        n++;
    }
    for (int pass = 0; pass < 3; pass++)
        for (int i = 0; i < n; i++) {
            int t = !strcmp(keys[i], "t"), m = !strcmp(keys[i], "m");
            if ((pass == 0) != t || (pass == 2) != m) continue;
            if (!strcmp(keys[i], "sig") || !strcmp(keys[i], "via")) continue;
            size_t l = strlen(out);
            snprintf(out + l, cap - l, "%s%s:%s", l ? " " : "", keys[i], vals[i]);
        }
    return out[0] != 0;
}
void mock_id(const char *json, char out[7])
{
    char w[4096];
    out[0] = 0;
    if (mock_wire(json, w, sizeof w)) al_id(w, (unsigned)strlen(w), out);
}

int32_t hal_xprs_send(const char *w, uint32_t n, char *id_out, uint32_t id_cap)
{
    if (id_out && id_cap) id_out[0] = 0;
    if (g_send_rc) return g_send_rc;
    if (!n || w[0] != '{') { g_aired_not_json++; return -1; }
    if (g_aired_n < 64) {
        snprintf(g_aired[g_aired_n], sizeof g_aired[0], "%.*s", (int)n, w);
        mock_id(g_aired[g_aired_n], g_aired_id[g_aired_n]);
        if (id_out && id_cap >= 7) snprintf(id_out, id_cap, "%s", g_aired_id[g_aired_n]);
        g_aired_n++;
    }
    /* The core's own copy, which outlives what a test clears. */
    static int k;
    snprintf(g_kept[k % 64], sizeof g_kept[0], "%.*s", (int)n, w);
    mock_id(g_kept[k % 64], g_kept_id[k % 64]);
    k++;
    return 0;
}
char g_msg_to[16], g_msg_text[200];
int g_msg_n;
int32_t hal_xprs_message(const char *to, uint32_t tl, const char *t, uint32_t xl,
                         uint32_t priv, char *id, uint32_t cap)
{
    (void)priv;
    snprintf(g_msg_to, sizeof g_msg_to, "%.*s", (int)tl, to);
    snprintf(g_msg_text, sizeof g_msg_text, "%.*s", (int)xl, t);
    g_msg_n++;
    if (cap >= 7) memcpy(id, "abcdef", 7);
    return 2;
}
char g_fetched[16][96];
int g_fetched_n;
uint32_t hal_media_fetch(const char *t, uint32_t n)
{
    if (g_fetched_n < 16) snprintf(g_fetched[g_fetched_n++], 96, "%.*s", (int)n, t);
    return 1;
}
char g_put_token[96] = "file:Uc3nRw8kFa5xPd1qGz7mYb0tJe6vHs2iLoA9XfCqK4E.png";
uint32_t hal_media_put_file(const char *p, uint32_t pl, char *out, uint32_t cap)
{
    (void)p; (void)pl;
    uint32_t n = strlen(g_put_token);
    if (n > cap) return 0;
    memcpy(out, g_put_token, n);
    return n;
}
uint32_t hal_media_meta(const char *h, uint32_t hl, char *out, uint32_t cap)
{
    (void)h; (void)hl;
    const char *m = "{\"size\":640,\"ext\":\"png\"}";
    uint32_t n = strlen(m);
    if (n > cap) return 0;
    memcpy(out, m, n);
    return n;
}

/* ── commands in, events in ── */
char g_cmd[4096];
uint32_t hal_msg_recv(char *b, uint32_t cap)
{
    uint32_t n = strlen(g_cmd);
    if (!n) return 0;
    if (n > cap) n = cap;
    memcpy(b, g_cmd, n);
    g_cmd[0] = 0;
    return n;
}
uint32_t hal_msg_available(void) { return g_cmd[0] != 0; }
static struct { char t[64]; char e[4096]; } evq[32];
static int evn, evr;
char g_subs[16][64];
int32_t hal_event_subscribe(const char *t, uint32_t n)
{
    for (int i = 0; i < 16; i++) if (!g_subs[i][0]) { snprintf(g_subs[i], 64, "%.*s", (int)n, t); return 0; }
    return -1;
}
int32_t hal_event_unsubscribe(const char *t, uint32_t n)
{
    for (int i = 0; i < 16; i++)
        if (strlen(g_subs[i]) == n && !memcmp(g_subs[i], t, n)) { g_subs[i][0] = 0; return 0; }
    return -1;
}
int mock_subscribed(const char *t)
{
    for (int i = 0; i < 16; i++) if (!strcmp(g_subs[i], t)) return 1;
    return 0;
}
uint32_t hal_event_available(void) { return evr < evn; }
uint32_t hal_event_recv(char *t, uint32_t tc, char *e, uint32_t ec)
{
    if (evr >= evn) return 0;
    snprintf(t, tc, "%s", evq[evr].t);
    uint32_t n = strlen(evq[evr].e);
    if (n > ec) n = ec;
    memcpy(e, evq[evr].e, n);
    evr++;
    return n;
}
void mock_event(const char *topic, const char *json)
{
    if (evn >= 32) { evn = evr = 0; }
    snprintf(evq[evn].t, 64, "%s", topic);
    snprintf(evq[evn].e, 4096, "%s", json);
    evn++;
}

/* ── stations and the archive ── */
char g_stations[200000] = "[{\"title\":\"Heard over the air (0)\",\"items\":[]}]";
int32_t hal_xprs_stations(char *out, uint32_t cap)
{
    uint32_t n = strlen(g_stations);
    if (n > cap) return -(int32_t)n;
    memcpy(out, g_stations, n);
    return (int32_t)n;
}
/* The owner's shared position, as the core hands it over (empty: none). */
char g_shared[96] = "";
int32_t hal_xprs_position(char *out, uint32_t cap)
{
    uint32_t n = strlen(g_shared);
    if (n > cap) return -(int32_t)n;
    memcpy(out, g_shared, n);
    return (int32_t)n;
}
/* The stations followed by callsign, as the core lists them. */
char g_follow_list[2048] = "[]";
int32_t hal_xprs_follow(const char *c, uint32_t cl, int32_t on)
{
    char w[40], k[44], out[2048] = "[";
    if (!cl || cl >= 24) return -1;
    memcpy(w, c, cl); w[cl] = 0;
    snprintf(k, sizeof k, "\"%s\"", w);
    /* rebuild without it, then add when on */
    const char *p = g_follow_list;
    int first = 1;
    while ((p = strchr(p, '"')) != 0) {
        const char *e = strchr(p + 1, '"');
        if (!e) break;
        char item[44];
        snprintf(item, sizeof item, "%.*s", (int)(e - p + 1), p);
        if (strcmp(item, k)) { if (!first) strcat(out, ","); strcat(out, item); first = 0; }
        p = e + 1;
    }
    if (on) { if (!first) strcat(out, ","); strcat(out, k); }
    strcat(out, "]");
    strcpy(g_follow_list, out);
    return 0;
}
int32_t hal_xprs_followed(char *out, uint32_t cap)
{
    uint32_t n = (uint32_t)strlen(g_follow_list);
    if (n > cap) return -(int32_t)n;
    memcpy(out, g_follow_list, n);
    return (int32_t)n;
}
/* The types followed, comma-separated, in the order asked. */
char g_followed_kind[64] = "";
int32_t hal_xprs_follow_kind(const char *k, uint32_t kl, int32_t on)
{
    if (!kl || kl >= 24) return -1;
    char w[24];
    memcpy(w, k, kl); w[kl] = 0;
    if (on && !strstr(g_followed_kind, w)) {
        if (g_followed_kind[0]) strcat(g_followed_kind, ",");
        strcat(g_followed_kind, w);
    }
    return 0;
}
/* The archive's answer: identity rows for a query that asks for them
 * (g_identities; the last query is kept to check its window), everything
 * else from g_history. */
char g_history[8192] = "[]";
char g_identities[16384] = "[]";
char g_id_query[256];
int g_id_queries;
int32_t hal_xprs_history(const char *q, uint32_t ql, char *out, uint32_t cap)
{
    const char *src = g_history;
    /* One packet by its identifier: our own, kept when it was sent. */
    static char own[2048];
    const char *idq = memmem(q, ql, "\"id\":\"", 6);
    if (idq) {
        for (int i = 0; i < 64; i++)
            if (g_kept_id[i][0] && !strncmp(idq + 6, g_kept_id[i], 6)) {
                snprintf(own, sizeof own, "[{\"id\":\"%s\",\"mine\":true,\"packet\":%s}]", g_kept_id[i], g_kept[i]);
                src = own;
            }
    }
    if (ql < sizeof g_id_query && memmem(q, ql, "identity", 8)) {
        memcpy(g_id_query, q, ql); g_id_query[ql] = 0;
        g_id_queries++;
        src = g_identities;
    }
    uint32_t n = strlen(src);
    if (n > cap) return -(int32_t)n;
    memcpy(out, src, n);
    return (int32_t)n;
}

/* Names (hal_xprs_names) and one station heard this hour (hal_xprs_station). */
char g_names[2048] = "[]";
char g_station_one[2048] = "";
int32_t hal_xprs_names(const char *q, uint32_t ql, char *out, uint32_t cap)
{
    (void)q; (void)ql;
    uint32_t n = (uint32_t)strlen(g_names);
    if (n > cap) return -(int32_t)n;
    memcpy(out, g_names, n);
    return (int32_t)n;
}
int32_t hal_xprs_station(const char *call, uint32_t cl, char *out, uint32_t cap)
{
    (void)cl;
    if (!g_station_one[0] || !strstr(g_station_one, call)) return 0;
    uint32_t n = (uint32_t)strlen(g_station_one);
    if (n > cap) return -(int32_t)n;
    memcpy(out, g_station_one, n);
    return (int32_t)n;
}

/* hal.db is not mocked: sdk/hal_db_zx.c runs it on zx, the host's engine. */

void mock_clear(void)
{
    g_said_n = g_aired_n = 0;
    g_send_rc = 0;
    g_cmd[0] = 0;
    evn = evr = 0;
    g_fetched_n = 0;
    g_msg_n = 0;
}

/* sdk/wapp_stations.c reads the core's activity with it (Mesh only). */
int32_t hal_station_read(const char *req, uint32_t len, char *out, uint32_t cap) {
    (void)req; (void)len; (void)out; (void)cap;
    return 0;
}

/* No lang files in the native tests: every wtr() says its English. */
uint32_t hal_i18n_get(const char *key, uint32_t key_len, char *out, uint32_t out_cap)
{ (void)key; (void)key_len; (void)out; (void)out_cap; return 0; }

/* A page shows this copy of the wapp (1), or it runs with nobody looking. */
int32_t g_mock_ui;
int32_t hal_ui_attached(void) { return g_mock_ui; }
