/*
 * alert.c -- see alert.h.
 */
#include "alert.h"
#include "util.h"
#include "../sdk/wapp_xprs.h"

unsigned long long al_duration(const char *n)
{
    static const struct { const char *name; unsigned long long s; } d[] = {
        { "1d", 86400ULL },        { "2d", 2ULL * 86400ULL },
        { "1w", 7ULL * 86400ULL }, { "1m", 30ULL * 86400ULL },
        { "6m", 182ULL * 86400ULL }, { "1y", 365ULL * 86400ULL },
    };
    for (unsigned i = 0; i < sizeof d / sizeof d[0]; i++)
        if (al_eq(n, d[i].name)) return d[i].s;
    return 0;
}

static int one_of(const char *w, const char *const *list)
{
    for (; *list; list++) if (al_eq(w, *list)) return 1;
    return 0;
}

int al_kind_ok(const char *type, const char *kind)
{
    static const char *const warning[] = {
        "fire", "flood", "storm", "wind", "snow", "ice", "quake", "tsunami",
        "landslide", "chemical", "radiation", "outage", "road", "crowd",
        "animal", "other", 0 };
    static const char *const info[] = {
        "traffic", "stopped", "slow", "works", "closure", "rain", "snow",
        "ice", "fog", "wind", "debris", "animal", "crowd", "event", "other", 0 };
    if (al_eq(type, "warning")) return one_of(kind, warning);
    if (al_eq(type, "info")) return one_of(kind, info);
    return 0;
}

int al_sev_ok(const char *sev)
{
    static const char *const s[] = { "watch", "warning", "danger", 0 };
    return one_of(sev, s);
}

/* No newline and no other control character: the format carries none in a
 * field, and the core would refuse the packet. */
static int clean(const char *s)
{
    for (; s && *s; s++) if ((unsigned char)*s < 0x20) return 0;
    return 1;
}

static int pos_ok(const char *v)
{
    for (; *v; v++)
        if (!((*v >= '0' && *v <= '9') || *v == '.' || *v == ',' || *v == '-'))
            return 0;
    return 1;
}

static int rad_ok(const char *v)
{
    unsigned n = 0;
    while (v[n] >= '0' && v[n] <= '9') n++;
    if (!n) return 0;
    return al_eq(v + n, "m") || al_eq(v + n, "km");
}

/* A packet being built in its JSON form (XPRS.md 4.10), and how long its
 * wire will be: the core writes the wire, but the limit is the wire's, so
 * each field counts what it will take there ("key:value", a space between
 * fields). Measured from our own values; nothing here writes a wire. */
typedef struct { char *out; unsigned cap; unsigned size; } pk_t;

static void put(pk_t *k, const char *key, const char *value)
{
    if (!value || !value[0]) return;
    pkt_put(k->out, k->cap, key, value);
    k->size += (k->size ? 1 : 0) + al_len(key) + 1 + al_len(value);
}

/* Close it: the JSON's length, -1 when the wire would not fit signed or the
 * JSON does not fit [cap]. */
static int done(pk_t *k)
{
    if (k->size > AL_WIRE_UNSIGNED) { k->out[0] = 0; return -1; }
    unsigned n = pkt_end(k->out, k->cap);
    if (!n || n + 1 >= k->cap) { k->out[0] = 0; return -1; }
    return (int)n;
}

static void stamps(pk_t *k, unsigned long long now, unsigned long long until)
{
    char ts[24];
    put(k, "scope", "local");
    al_stamp(ts, sizeof ts, now);
    put(k, "ts", ts);
    al_stamp(ts, sizeof ts, until);
    put(k, "until", ts);
}

static int build(char *out, unsigned cap, const char *me, const char *type,
                 const char *kind, const char *sev, const char *pos,
                 const char *rad, unsigned long long now,
                 unsigned long long until, const char *m, const char *edit)
{
    if (cap) out[0] = 0;
    if (edit && edit[0] && al_len(edit) != 6) return -2;
    if (!al_kind_ok(type, kind)) return -2;
    int warn = al_eq(type, "warning");
    if (warn && !al_sev_ok(sev)) return -2;
    if (!me || !me[0] || !now || until <= now) return -2;
    if (!clean(m)) return -2;
    if (pos && pos[0] && !pos_ok(pos)) return -2;
    if (rad && rad[0] && (!pos || !pos[0] || !rad_ok(rad))) return -2;
    pk_t k = { out, cap, 0 };
    put(&k, "t", type);
    put(&k, "f", me);
    if (pos && pos[0]) {
        put(&k, "pos", pos);
        if (rad && rad[0]) put(&k, "rad", rad);
    }
    put(&k, "kind", kind);
    if (warn) put(&k, "sev", sev);
    stamps(&k, now, until);
    if (edit && edit[0]) put(&k, "edit", edit);
    /* The words; an empty one is left out rather than sent as "m:". */
    put(&k, "m", m);
    return done(&k);
}

int al_build(char *out, unsigned cap, const char *me, const char *type,
             const char *kind, const char *sev, const char *pos,
             const char *rad, unsigned long long now,
             unsigned long long until, const char *m)
{
    return build(out, cap, me, type, kind, sev, pos, rad, now, until, m, 0);
}

int al_build_edit(char *out, unsigned cap, const char *me, const char *type,
                  const char *kind, const char *sev, const char *pos,
                  const char *rad, unsigned long long now,
                  unsigned long long until, const char *m, const char *edit)
{
    if (!edit || al_len(edit) != 6) return -2;
    return build(out, cap, me, type, kind, sev, pos, rad, now, until, m, edit);
}

int al_build_withdraw(char *out, unsigned cap, const char *me,
                      const char *type, const char *id,
                      unsigned long long now, unsigned long long until)
{
    if (cap) out[0] = 0;
    if (!al_eq(type, "warning") && !al_eq(type, "info")) return -2;
    if (al_len(id) != 6 || !me || !me[0] || !now) return -2;
    pk_t k = { out, cap, 0 };
    put(&k, "t", type);
    put(&k, "f", me);
    /* The alert's own until:, so a station keeps this exactly as long as
     * the alert (25.3). An alert that named none gets a day from now. */
    stamps(&k, now, until ? until : now + AL_DEFAULT_LIFE);
    put(&k, "r", id);
    put(&k, "remove", type);
    return done(&k);
}

int al_parse(const char *pkt, al_alert_t *a)
{
    for (unsigned i = 0; i < sizeof *a; i++) ((char *)a)[i] = 0;
    char v[24];
    pkt_get(pkt, "t", v, sizeof v);
    if (al_eq(v, "warning") || al_eq(v, "info")) al_cpy(a->type, v, sizeof a->type);
    else return 0;
    if (!pkt_get(pkt, "f", a->from, sizeof a->from) || !a->from[0]) return 0;
    if (pkt_get(pkt, "ts", v, sizeof v)) a->ts = al_epoch(v);
    if (pkt_get(pkt, "until", v, sizeof v)) a->until = al_epoch(v);
    if (pkt_get(pkt, "remove", v, sizeof v)) {
        if (!pkt_get(pkt, "r", a->id, sizeof a->id) || al_len(a->id) != 6) return 0;
        return 2;
    }
    /* The id is the caller's: the host hands the section 5 id with the row. */
    if (pkt_get(pkt, "since", v, sizeof v)) a->since = al_epoch(v);
    pkt_get(pkt, "kind", a->kind, sizeof a->kind);
    pkt_get(pkt, "sev", a->sev, sizeof a->sev);
    pkt_get(pkt, "pos", a->pos, sizeof a->pos);
    pkt_get(pkt, "rad", a->rad, sizeof a->rad);
    pkt_get(pkt, "scope", a->scope, sizeof a->scope);
    if (pkt_get(pkt, "edit", a->edit, sizeof a->edit) && al_len(a->edit) != 6)
        a->edit[0] = 0;
    pkt_get(pkt, "m", a->m, sizeof a->m);
    return 1;
}

int al_row_get(const char *row, const char *key, char *out, unsigned cap)
{
    return row_get(row, key, out, cap);
}

int al_pkt_of(const char *row, char *out, unsigned cap)
{
    return (int)pkt_copy(row, out, cap);
}

int al_pkt_without(const char *pkt, const char *key, char *out, unsigned cap)
{
    if (cap) out[0] = 0;
    char k[24], v[AL_PKT_MAX];
    const char *q = pkt_obj(pkt);
    if (!q) return 0;
    while ((q = pkt_next(q, k, sizeof k, v, sizeof v)))
        if (!al_eq(k, key)) pkt_put(out, cap, k, v);
    return (int)pkt_end(out, cap);
}

int al_state(const al_alert_t *a, unsigned long long now)
{
    if (a->withdrawn) return AL_GONE;
    if (now) {
        unsigned long long end = a->until ? a->until
                               : (a->ts ? a->ts + AL_DEFAULT_LIFE : 0);
        if (end && now > end) return AL_GONE;
        /* 25.1: not shown as current before its since:. */
        if (a->since && now < a->since) return AL_PLANNED;
    }
    return AL_NOW;
}

/* "2 days", "5 hours", "20 minutes": a span as a person says it. From a
 * day and a half on it is days, rounded, so 47 hours reads "2 days". */
void al_span(char *out, unsigned cap, unsigned long long s)
{
    if (cap) out[0] = 0;
    unsigned long long n;
    const char *one, *many;
    if (s >= 129600ULL) { n = (s + 43200ULL) / 86400ULL; one = " day"; many = " days"; }
    else if (s >= 5400ULL) { n = (s + 1800ULL) / 3600ULL; one = " hour"; many = " hours"; }
    else { n = (s + 30ULL) / 60ULL; if (!n) n = 1; one = " minute"; many = " minutes"; }
    al_cat_u(out, n, cap);
    al_cat(out, n == 1 ? one : many, cap);
}

void al_left(char *out, unsigned cap, unsigned long long now,
             unsigned long long until)
{
    if (cap) out[0] = 0;
    if (!until || !now) return;
    if (now >= until) { al_cpy(out, "ended", cap); return; }
    al_span(out, cap, until - now);
    al_cat(out, " left", cap);
}

/* "Thu 17 Oct, 15:16" in the reader's own zone: [offset_min] east of UTC. */
void al_when(char *out, unsigned cap, unsigned long long epoch, int offset_min)
{
    if (cap) out[0] = 0;
    if (!epoch) return;
    long long t = (long long)epoch + (long long)offset_min * 60;
    if (t < 0) return;
    static const char *const wd[7] = { "Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed" };
    static const char *const mo[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    char st[24];
    al_stamp(st, sizeof st, (unsigned long long)t);
    int month = (st[5] - '0') * 10 + (st[6] - '0');
    al_cpy(out, wd[(t / 86400) % 7], cap);
    al_cat(out, " ", cap);
    char d[3] = { st[8] == '0' ? st[9] : st[8], st[8] == '0' ? 0 : st[9], 0 };
    al_cat(out, d, cap);
    al_cat(out, " ", cap);
    if (month >= 1 && month <= 12) al_cat(out, mo[month - 1], cap);
    al_cat(out, ", ", cap);
    char hm[6] = { st[11], st[12], ':', st[14], st[15], 0 };
    al_cat(out, hm, cap);
}

void al_deg(char *out, unsigned cap, long v)
{
    if (cap) out[0] = 0;
    unsigned long long a;
    if (v < 0) { al_cat(out, "-", cap); a = (unsigned long long)(-(long long)v); }
    else a = (unsigned long long)v;
    /* Round to four places: 1e7 per degree, so 1000 per step. */
    a = (a + 500ULL) / 1000ULL;
    al_cat_u(out, a / 10000ULL, cap);
    al_cat(out, ".", cap);
    char f[8];
    unsigned long long r = a % 10000ULL;
    for (int i = 3; i >= 0; i--) { f[i] = (char)('0' + r % 10); r /= 10; }
    f[4] = 0;
    al_cat(out, f, cap);
}
