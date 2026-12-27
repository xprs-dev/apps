/*
 * tools.xprs.emails — Emails: an inbox for the person's e-mail address.
 *
 * Everything that moves bytes is the core's (app docs/architecture.md):
 * mail arrives as an ordinary message on xprs.message with "network":
 * "email" (an e-mail gateway carried it in, sealed to this person), and a
 * mail is sent with hal_xprs_post to the address. One packet each way: a
 * mail that did not fit one arrives as a notice naming the mail file
 * ("file"), which hal_email downloads and opens: a mail up to AUTO_MAX as it
 * arrives, a larger one when the person asks. A picture in an open mail is
 * shown in it; any other attachment is fetched when it is tapped.
 *
 * This wapp keeps the mail it was handed in its own database (folders:
 * Inbox, Sent, Outbox, Spam, Trash and the person's own) and draws it. It
 * has no clock: it is told of new mail (xprs.message) and of a download
 * that moved (core.email, only while one is asked for). The mail page is the
 * host's `letter` field: this file says what is in the letter, not how a
 * letter looks.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_json.h"
#include "../sdk/wapp_cli.h"

/* The longest text the Write screen sends; more is refused, never cut. */
#define BODY_MAX (64 * 1024)

/* Mail and pictures up to this size are fetched without asking (the owner,
 * 2026-12-23). The core keeps the same bound and stays off a shared radio. */
#define AUTO_MAX (1024 * 1024)

/* How much of the mail answered goes below an answer. */
#define QUOTE_MAX (16 * 1024)

/* ── small helpers ─────────────────────────────────────────────────── */

static int eq(const char *a, const char *b) { return strcmp(a, b) == 0; }

static void cpy(char *d, const char *s, size_t cap)
{
    size_t n = strlen(s);
    if (n >= cap) n = cap - 1;
    memcpy(d, s, n);
    d[n] = 0;
}

static void say(const sb_t *b) { hal_msg_send(sb_str(b), (uint32_t)b->n); }

static void say_z(const char *s) { hal_msg_send(s, (uint32_t)strlen(s)); }

static void log_z(const char *s) { hal_log(1, s, (uint32_t)strlen(s)); }

static void put_num(sb_t *b, long long v)
{
    char t[24];
    int i = 0, neg = v < 0;
    unsigned long long u = neg ? (unsigned long long)(-v) : (unsigned long long)v;
    do { t[i++] = (char)('0' + u % 10); u /= 10; } while (u && i < 22);
    if (neg) sb_putc(b, '-');
    while (i) sb_putc(b, t[--i]);
}

/* The string at key [k] of the object [o..e] into [out] (cleared first). */
static int get_s(const char *o, const char *e, const char *k, sb_t *out)
{
    sb_clear(out);
    const char *v = j_get(o, e, k);
    return v ? j_str(v, e, out) : 0;
}

static long long get_n(const char *o, const char *e, const char *k)
{
    const char *v = j_get(o, e, k);
    if (!v) return 0;
    v = j_ws(v, e);
    if (v < e && *v == '"') v++;
    /* 64 bits: a time in milliseconds does not fit j_num's long (32 bits
     * in WebAssembly). */
    long long n = 0;
    while (v < e && *v >= '0' && *v <= '9') n = n * 10 + (*v++ - '0');
    return n;
}

static int get_b(const char *o, const char *e, const char *k)
{
    const char *v = j_get(o, e, k);
    if (!v) return 0;
    v = j_ws(v, e);
    return v + 4 <= e && memcmp(v, "true", 4) == 0;
}

/* A command's field value (what the person typed), cut at [cap]. The host
 * sends {"command":..,"fields":{name: value, ...}}. */
/* The field [name] into [out]; 0 when it did not fit (and was cut). */
static int field(const char *msg, const char *name, char *out, size_t cap)
{
    int whole = 1;
    sb_t t = {0};
    const char *e = msg + strlen(msg);
    const char *f = j_get(msg, e, "fields");
    out[0] = 0;
    if (get_s(f ? f : msg, e, name, &t)) {
        whole = t.n < cap;
        cpy(out, sb_str(&t), cap);
    }
    sb_free(&t);
    return whole;
}

/* hal_ui_attached() is 2 in a terminal, which draws no screen of ours: its
 * commands are in terminal.h. */
static int in_terminal(void) { return hal_ui_attached() == 2; }
static int on_screen(void) { int a = hal_ui_attached(); return a && a != 2; }

static void snack(const char *text)
{
    if (in_terminal()) { cli_print(text); return; }
    sb_t b = {0};
    sb_puts(&b, "{\"type\":\"ui.snack\",\"text\":");
    sb_jsonz(&b, text);
    sb_putc(&b, '}');
    say(&b);
    sb_free(&b);
}

static void set_field(const char *name, const char *value)
{
    sb_t b = {0};
    sb_puts(&b, "{\"type\":\"ui.field.set\",\"field\":");
    sb_jsonz(&b, name);
    sb_puts(&b, ",\"value\":");
    sb_jsonz(&b, value);
    sb_putc(&b, '}');
    say(&b);
    sb_free(&b);
}

static void set_flag(const char *name, int on)
{
    sb_t b = {0};
    sb_puts(&b, "{\"type\":\"ui.field.set\",\"field\":");
    sb_jsonz(&b, name);
    sb_puts(&b, on ? ",\"value\":true}" : ",\"value\":false}");
    say(&b);
    sb_free(&b);
}

static void open_screen(const char *name, const char *title)
{
    sb_t b = {0};
    sb_puts(&b, "{\"type\":\"ui.screen.open\",\"name\":");
    sb_jsonz(&b, name);
    sb_puts(&b, ",\"title\":");
    sb_jsonz(&b, title);
    sb_putc(&b, '}');
    say(&b);
    sb_free(&b);
}

/* ── dates ─────────────────────────────────────────────────────────── */

static void civil(long long days, int *y, int *m, int *d)
{
    /* Howard Hinnant's days-to-civil. */
    days += 719468;
    long long era = (days >= 0 ? days : days - 146096) / 146097;
    unsigned doe = (unsigned)(days - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long yy = (long long)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yy + (*m <= 2));
}

static const char *MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                               "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static void two(sb_t *b, int v)
{
    sb_putc(b, (char)('0' + v / 10 % 10));
    sb_putc(b, (char)('0' + v % 10));
}

/* [ts] (epoch seconds) as a list shows it: the time today, else the day. */
static void when(sb_t *b, long long ts, int full)
{
    if (ts <= 0) return;
    long long off = (long long)hal_time_utc_offset() * 60;
    long long now = (long long)hal_time_epoch() + off;
    long long t = ts + off;
    int y, m, d, ny, nm, nd;
    civil(t / 86400, &y, &m, &d);
    civil(now / 86400, &ny, &nm, &nd);
    int today = y == ny && m == nm && d == nd;
    if (!today || full) {
        put_num(b, d);
        sb_putc(b, ' ');
        sb_puts(b, MONTHS[(m - 1) % 12]);
        if (y != ny) {
            sb_putc(b, ' ');
            put_num(b, y);
        }
        if (!full) return;
        sb_putc(b, ' ');
    }
    two(b, (int)(t % 86400 / 3600));
    sb_putc(b, ':');
    two(b, (int)(t % 3600 / 60));
}

static void size_text(sb_t *b, long long n)
{
    if (n < 1024) { put_num(b, n); sb_puts(b, " B"); return; }
    if (n < 1024 * 1024) { put_num(b, (n + 512) / 1024); sb_puts(b, " KB"); return; }
    long long t = n * 10 / (1024 * 1024);
    put_num(b, t / 10);
    sb_putc(b, '.');
    put_num(b, t % 10);
    sb_puts(b, " MB");
}

/* ── the database ──────────────────────────────────────────────────── */

static int32_t g_db = -1;

static int db_exec(const char *sql, const sb_t *params)
{
    if (g_db < 0) return -1;
    int r = hal_db_exec(g_db, sql, (uint32_t)strlen(sql),
                        params ? sb_str(params) : 0, params ? (uint32_t)params->n : 0);
    if (r < 0) {
        char err[200];
        uint32_t n = hal_db_error(g_db, err, sizeof err - 1);
        err[n < sizeof err ? n : sizeof err - 1] = 0;
        log_z(err);
    }
    return r;
}

/* Rows of [sql] as a JSON array into [out]; 1 on success. */
static int db_query(const char *sql, const sb_t *params, sb_t *out)
{
    sb_clear(out);
    if (g_db < 0) return 0;
    size_t cap = 4096;
    for (int tries = 0; tries < 6; tries++) {
        sb_reserve(out, cap);
        int r = hal_db_query(g_db, sql, (uint32_t)strlen(sql),
                             params ? sb_str(params) : 0,
                             params ? (uint32_t)params->n : 0, out->p, (uint32_t)cap);
        if (r >= 0) {
            out->n = (size_t)r;
            out->p[out->n] = 0;
            return 1;
        }
        if (r != -2) return 0;
        cap *= 4;
    }
    return 0;
}

/* Walk the objects of a JSON array: *p at '[' first, then each object. */
static const char *next_obj(const char **p, const char *e)
{
    const char *q = j_ws(*p, e);
    if (q < e && (*q == '[' || *q == ',')) q = j_ws(q + 1, e);
    if (q >= e || *q != '{') return 0;
    const char *end = j_skip(q, e);
    if (!end) return 0;
    *p = end;
    return q;
}

static void db_init(void)
{
    static const char path[] = "emails.db";
    g_db = hal_db_open(path, sizeof path - 1);
    if (g_db < 0) { log_z("[emails] no database"); return; }
    db_exec("CREATE TABLE IF NOT EXISTS mail (id TEXT PRIMARY KEY, folder TEXT,"
            " peer TEXT, me TEXT, subject TEXT, body TEXT, file TEXT,"
            " size INTEGER, gateway TEXT, ts INTEGER, unread INTEGER,"
            " whole INTEGER, atts TEXT)", 0);
    db_exec("CREATE TABLE IF NOT EXISTS folders (name TEXT PRIMARY KEY, ts INTEGER)", 0);
    /* A folder listed newest first, the unread counts, the To suggestions
     * and a mail found by its file: keyed lookups, not scans
     * (performance.md 8.7). */
    db_exec("CREATE INDEX IF NOT EXISTS mail_folder_ts ON mail (folder, ts)", 0);
    db_exec("CREATE INDEX IF NOT EXISTS mail_unread ON mail (unread, folder)", 0);
    db_exec("CREATE INDEX IF NOT EXISTS mail_ts ON mail (ts)", 0);
    db_exec("CREATE INDEX IF NOT EXISTS mail_file ON mail (file)", 0);
    /* Beside the first columns, for older tables too: the name of the writer,
     * who it was written to, its Message-ID and where answers go; of ours,
     * the mail it answers ("r:<id>") or passes on ("f:<id>") and why it did
     * not go; and how often a mail was asked for. The first of them missing
     * is a table without any. */
    {
        sb_t rows = {0};
        if (!db_query("SELECT name FROM mail LIMIT 1", 0, &rows)) {
            static const char *more[] = {"name", "rcpt", "mid", "answer", "parent", "why"};
            char sql[80];
            for (int i = 0; i < 6; i++) {
                cpy(sql, "ALTER TABLE mail ADD COLUMN ", sizeof sql);
                strncat(sql, more[i], sizeof sql - strlen(sql) - 1);
                strncat(sql, " TEXT NOT NULL DEFAULT ''", sizeof sql - strlen(sql) - 1);
                db_exec(sql, 0);
            }
            db_exec("ALTER TABLE mail ADD COLUMN tries INTEGER NOT NULL DEFAULT 0", 0);
        }
        sb_free(&rows);
    }
    /* Where a mail of ours stands: "sending" from Send until the e-mail
     * server says it is out. */
    {
        sb_t rows = {0};
        if (!db_query("SELECT state FROM mail LIMIT 1", 0, &rows))
            db_exec("ALTER TABLE mail ADD COLUMN state TEXT NOT NULL DEFAULT ''", 0);
        sb_free(&rows);
    }
    db_exec("CREATE INDEX IF NOT EXISTS mail_whole ON mail (whole, ts)", 0);
    /* A new start may reach what the last one could not. */
    db_exec("UPDATE mail SET tries = 0 WHERE whole = 0 AND tries > 0", 0);
}

/* ── state ─────────────────────────────────────────────────────────── */

enum { SC_LIST, SC_MAIL, SC_WRITE, SC_FOLDERS, SC_NEWFOLDER, SC_ACCOUNT };

static int g_screen = SC_LIST;
static char g_folder[40] = "inbox";
static char g_sel[24];            /* the mail open on the Mail screen */
static int g_move;                /* Folders opened to move g_sel */
static int g_write_from_mail;     /* Write opened from a mail (a reply) */
static char g_parent[32];         /* what is written answers "r:<id>" or
                                   * passes on "f:<id>", "" for neither */
static char g_outbox_id[24];      /* the Outbox mail being written again */
static int g_watching;            /* subscribed to core.email */
static char g_fetching[96];       /* the mail file the person waits for */
static char g_auto[96];           /* the mail file fetched unasked */
static char g_failed[96];         /* the mail file that could not be had */
static char g_att_file[96];       /* the attachment asked for */
/* A command carries the whole text being written (up to 64 KB, escaped). */
static char g_msg[160 * 1024];
static char g_query[96];          /* the search box, "" for the folder */
static char g_ids[6144];          /* mails picked on the list, comma joined */

static const char *folder_title(const char *f)
{
    if (eq(f, "inbox")) return "Inbox";
    if (eq(f, "sent")) return "Sent";
    if (eq(f, "outbox")) return "Outbox";
    if (eq(f, "drafts")) return "Drafts";
    if (eq(f, "spam")) return "Spam";
    if (eq(f, "trash")) return "Trash";
    return strncmp(f, "f:", 2) == 0 ? f + 2 : f;
}

static const char *folder_icon(const char *f)
{
    if (eq(f, "inbox")) return "inbox";
    if (eq(f, "sent")) return "sent";
    if (eq(f, "outbox")) return "outbox";
    if (eq(f, "drafts")) return "edit";
    if (eq(f, "spam")) return "spam";
    if (eq(f, "trash")) return "delete";
    return "folder";
}

static void watch(int on)
{
    static const char t[] = "core.email";
    if (on && !g_watching) hal_event_subscribe(t, sizeof t - 1);
    if (!on && g_watching) hal_event_unsubscribe(t, sizeof t - 1);
    g_watching = on;
}

/* The bridge state from the core: {address, enabled, may_send, ...}. */
static void bridge_state(sb_t *out)
{
    static const char req[] = "{\"op\":\"state\"}";
    sb_clear(out);
    sb_reserve(out, 2048);
    int n = hal_email(req, sizeof req - 1, out->p, 2048);
    out->n = n > 0 ? (size_t)n : 0;
    out->p[out->n] = 0;
}

/* A person is looking: the core asks the e-mail server what is new. */
static void check_mail(void)
{
    static const char req[] = "{\"op\":\"check\"}";
    hal_email(req, sizeof req - 1, 0, 0);
}

/* ── the list ──────────────────────────────────────────────────────── */

/* The first line of [s] that has words, cut to [max] bytes. */
/* The first words of a message as plain text, the way a mail list shows
 * them: lines joined by a space, Markdown's marks left out (emphasis,
 * code, headings, quotes, list bullets), a link shown by its words. */
static void first_words(sb_t *out, const char *s, size_t max)
{
    int line_start = 1, space = 0;
    while (*s && out->n < max) {
        unsigned char c = (unsigned char)*s;
        if (c == '\r' || c == '\n' || c == ' ' || c == '\t') {
            if (c == '\n') line_start = 1;
            space = out->n > 0;
            s++;
            continue;
        }
        if (line_start) {
            while (*s == '#' || *s == '>') s++;
            if ((*s == '-' || *s == '+') && s[1] == ' ') s++;
            while (*s == ' ') s++;
            line_start = 0;
            continue;
        }
        if (c == '*' || c == '`' || (c == '~' && s[1] == '~') ||
            (c == '_' && (s[1] == '_' || out->n == 0 || space ||
                          !s[1] || strchr(" \n\r.,;:!?)", s[1])))) {
            s += (c == '~') ? 2 : 1;
            continue;
        }
        if (c == ']' && s[1] == '(') {
            const char *e = strchr(s, ')');
            if (e) { s = e + 1; continue; }
        }
        if (c == '[') { s++; continue; }
        if (space) { sb_putc(out, ' '); space = 0; }
        sb_putc(out, (char)c);
        s++;
    }
    /* cut at max: never inside a UTF-8 character */
    if (((unsigned char)*s & 0xC0) == 0x80) {
        while (out->n && ((unsigned char)out->p[out->n - 1] & 0xC0) == 0x80)
            out->n--;
        if (out->n) out->n--;
    }
}

/* A mail we wrote (our address in `me`; older rows only by the folder). */
static int is_ours(const char *o, const char *e)
{
    sb_t me = {0}, f = {0};
    get_s(o, e, "me", &me);
    get_s(o, e, "folder", &f);
    int out = me.n > 0 || eq(sb_str(&f), "sent") ||
              eq(sb_str(&f), "outbox") || eq(sb_str(&f), "drafts");
    sb_free(&me);
    sb_free(&f);
    return out;
}

/* Where the mails handed to the core stand (hal_email "sending"), as last
 * said: {writing:[id], waiting:[id], near:bool, sent:[{id, ms}]}. */
static sb_t g_standing;

static int stands(const char *key, const char *id)
{
    const char *o = sb_str(&g_standing), *e = o + g_standing.n;
    const char *v = g_standing.n ? j_get(o, e, key) : 0;
    if (!v || *v != '[') return 0;
    const char *end = memchr(v, ']', (size_t)(e - v));
    size_t n = strlen(id);
    for (const char *c = v; end && c + n + 2 <= end; c += 1)
        if (*c == '"' && c[n + 1] == '"' && memcmp(c + 1, id, n) == 0) return 1;
    return 0;
}

/* What is true of a mail on its way, in words. */
static const char *standing_words(const char *id)
{
    if (stands("writing", id)) return "Sending";
    if (stands("waiting", id)) {
        const char *o = sb_str(&g_standing);
        return get_b(o, o + g_standing.n, "near")
            ? "Sending: waiting for the e-mail server to collect it"
            : "Waiting: the e-mail server is not in reach. It is sent when it is.";
    }
    return "Handed over for sending";
}

static void draw_list(void)
{
    if (!on_screen()) return;
    sb_t p = {0}, rows = {0}, b = {0}, t = {0};
    sb_putc(&p, '[');
    if (g_query[0]) {
        /* A search looks in every folder: who, the subject and the text. */
        sb_t like = {0};
        sb_putc(&like, '%');
        sb_puts(&like, g_query);
        sb_putc(&like, '%');
        for (int i = 0; i < 3; i++) {
            if (i) sb_putc(&p, ',');
            sb_jsonz(&p, sb_str(&like));
        }
        sb_free(&like);
        sb_putc(&p, ']');
        db_query("SELECT id, folder, me, peer, subject, substr(body, 1, 400) AS body, file, size, ts, unread, whole, name, why, state FROM mail"
                 " WHERE peer LIKE ? OR subject LIKE ? OR body LIKE ?"
                 " ORDER BY ts DESC LIMIT 300", &p, &rows);
    } else {
        sb_jsonz(&p, g_folder);
        sb_putc(&p, ']');
        db_query("SELECT id, folder, me, peer, subject, substr(body, 1, 400) AS body, file, size, ts, unread, whole, name, why, state FROM mail"
                 " WHERE folder = ? ORDER BY ts DESC LIMIT 300", &p, &rows);
    }
    sb_puts(&b, "{\"type\":\"ui.people.set\",\"field\":\"mails\",\"sections\":[{\"title\":");
    sb_jsonz(&b, g_query[0] ? "Found" : folder_title(g_folder));
    sb_puts(&b, ",\"items\":[");
    const char *it = sb_str(&rows), *e = it + rows.n, *o;
    int first = 1;
    while ((o = next_obj(&it, e)) != 0) {
        int sent = is_ours(o, e);
        if (!first) sb_putc(&b, ',');
        first = 0;
        sb_puts(&b, "{\"id\":");
        get_s(o, e, "id", &t);
        sb_jsonz(&b, sb_str(&t));
        get_s(o, e, "peer", &t);
        sb_puts(&b, ",\"call\":");
        sb_jsonz(&b, sb_str(&t));
        sb_puts(&b, ",\"title\":");
        if (sent) {
            sb_t to = {0};
            sb_puts(&to, "To: ");
            sb_puts(&to, sb_str(&t));
            sb_jsonz(&b, sb_str(&to));
            sb_free(&to);
        } else {
            /* The name the writer goes by; the address is on the mail. */
            sb_t nm = {0};
            get_s(o, e, "name", &nm);
            sb_jsonz(&b, nm.n ? sb_str(&nm) : sb_str(&t));
            sb_free(&nm);
        }
        get_s(o, e, "subject", &t);
        sb_puts(&b, ",\"subtitle\":");
        sb_jsonz(&b, t.n ? sb_str(&t) : "(no subject)");
        get_s(o, e, "body", &t);
        sb_t snip = {0};
        {
            sb_t why = {0}, f = {0};
            get_s(o, e, "why", &why);
            get_s(o, e, "folder", &f);
            if (why.n && eq(sb_str(&f), "outbox")) {
                sb_puts(&snip, "Not sent: ");
                sb_puts(&snip, sb_str(&why));
            } else if (eq(sb_str(&f), "outbox")) {
                sb_t st = {0}, id = {0};
                get_s(o, e, "state", &st);
                get_s(o, e, "id", &id);
                sb_puts(&snip, eq(sb_str(&st), "sending") ? standing_words(sb_str(&id))
                                                         : "Not sent yet. Open it to send.");
                sb_free(&st);
                sb_free(&id);
            }
            sb_free(&why);
            sb_free(&f);
        }
        if (!snip.n) first_words(&snip, sb_str(&t), 160);
        int has_file = 0;
        {
            sb_t f = {0};
            has_file = get_s(o, e, "file", &f) && f.n > 0;
            sb_free(&f);
        }
        if (!snip.n && has_file && !get_n(o, e, "whole")) {
            sb_t f = {0};
            get_s(o, e, "file", &f);
            int now = eq(g_auto, sb_str(&f)) || eq(g_fetching, sb_str(&f));
            sb_free(&f);
            sb_puts(&snip, now ? "Downloading, " : "Not downloaded, ");
            size_text(&snip, get_n(o, e, "size"));
        }
        sb_puts(&b, ",\"detail\":");
        sb_jsonz(&b, sb_str(&snip));
        sb_free(&snip);
        sb_t w = {0};
        when(&w, get_n(o, e, "ts"), 0);
        sb_puts(&b, ",\"time\":");
        sb_jsonz(&b, sb_str(&w));
        sb_free(&w);
        sb_puts(&b, ",\"unread\":");
        sb_puts(&b, get_n(o, e, "unread") ? "true" : "false");
        sb_putc(&b, '}');
    }
    sb_puts(&b, "]}]}");
    say(&b);
    sb_free(&p);
    sb_free(&rows);
    sb_free(&b);
    sb_free(&t);
}

/* The options menu: the folders with what is unread in each, then what
 * is done with folders, then the address. Said again whenever the list is
 * drawn, so the counts and the folder in use stay true. */
static void menu_item(sb_t *b, int *first, const char *label, const char *icon,
                      const char *command, const char *id, const char *detail,
                      int checked, int danger)
{
    if (!*first) sb_putc(b, ',');
    *first = 0;
    sb_puts(b, "{\"label\":");
    sb_jsonz(b, label);
    sb_puts(b, ",\"icon\":");
    sb_jsonz(b, icon);
    sb_puts(b, ",\"command\":");
    sb_jsonz(b, command);
    sb_puts(b, ",\"id\":");
    sb_jsonz(b, id);
    if (detail && detail[0]) {
        sb_puts(b, ",\"detail\":");
        sb_jsonz(b, detail);
    }
    if (checked) sb_puts(b, ",\"checked\":true");
    if (danger) sb_puts(b, ",\"danger\":true");
    sb_putc(b, '}');
}

static long long unread_in(const sb_t *counts, const char *folder)
{
    const char *it = sb_str(counts), *e = it + counts->n, *o;
    sb_t f = {0};
    long long n = 0;
    while ((o = next_obj(&it, e)) != 0) {
        get_s(o, e, "folder", &f);
        if (eq(sb_str(&f), folder)) n = get_n(o, e, "n");
    }
    sb_free(&f);
    return n;
}

static const char *FIXED[] = {"inbox", "drafts", "sent", "outbox", "spam", "trash"};

static void draw_menu(void)
{
    if (!on_screen()) return;
    sb_t counts = {0}, own = {0}, b = {0}, t = {0}, id = {0}, num = {0};
    db_query("SELECT folder, COUNT(*) AS n FROM mail WHERE unread = 1 GROUP BY folder", 0, &counts);
    db_query("SELECT name FROM folders ORDER BY name", 0, &own);
    sb_puts(&b, "{\"type\":\"ui.menu.set\",\"items\":[");
    int first = 1;
    for (unsigned i = 0; i < sizeof FIXED / sizeof FIXED[0]; i++) {
        sb_clear(&num);
        long long n = unread_in(&counts, FIXED[i]);
        /* Everything in the Outbox waits for something: all of it counts. */
        if (eq(FIXED[i], "outbox")) {
            sb_t w = {0};
            db_query("SELECT COUNT(*) AS n FROM mail WHERE folder = 'outbox'", 0, &w);
            const char *wi = sb_str(&w), *we = wi + w.n, *wo = next_obj(&wi, we);
            n = wo ? get_n(wo, we, "n") : 0;
            sb_free(&w);
        }
        if (n) put_num(&num, n);
        menu_item(&b, &first, folder_title(FIXED[i]), folder_icon(FIXED[i]), "go_folder",
                  FIXED[i], sb_str(&num), !g_query[0] && eq(g_folder, FIXED[i]), 0);
    }
    const char *it = sb_str(&own), *e = it + own.n, *o;
    while ((o = next_obj(&it, e)) != 0) {
        get_s(o, e, "name", &t);
        sb_clear(&id);
        sb_puts(&id, "f:");
        sb_puts(&id, sb_str(&t));
        sb_clear(&num);
        long long n = unread_in(&counts, sb_str(&id));
        if (n) put_num(&num, n);
        menu_item(&b, &first, sb_str(&t), "folder", "go_folder", sb_str(&id), sb_str(&num),
                  !g_query[0] && eq(g_folder, sb_str(&id)), 0);
    }
    sb_puts(&b, ",{\"divider\":true}");
    menu_item(&b, &first, "New folder", "create_new_folder", "f_new", "", 0, 0, 0);
    if (strncmp(g_folder, "f:", 2) == 0) {
        sb_t l = {0};
        sb_puts(&l, "Delete folder ");
        sb_puts(&l, g_folder + 2);
        menu_item(&b, &first, sb_str(&l), "folder_delete", "f_delete_here", g_folder, 0, 0, 1);
        sb_free(&l);
    }
    sb_puts(&b, ",{\"divider\":true}");
    menu_item(&b, &first, "Address and server", "alternate_email", "account", "", 0, 0, 0);
    sb_puts(&b, "]}");
    say(&b);
    sb_free(&counts);
    sb_free(&own);
    sb_free(&b);
    sb_free(&t);
    sb_free(&id);
    sb_free(&num);
}

static void show_list(void)
{
    g_screen = SC_LIST;
    g_sel[0] = 0;
    draw_list();
    if (hal_ui_attached()) draw_menu();
}

/* ── receiving ─────────────────────────────────────────────────────── */

/* A message the core handed over: kept if it is e-mail. */
static void auto_next(void);
static void column(const char *id, const char *col, sb_t *out);
static int marked(const char *id, char *folder, size_t cap);

static void take_row(const char *row, size_t n)
{
    const char *e = row + n;
    sb_t net = {0}, id = {0}, from = {0}, content = {0}, file = {0}, gw = {0};
    get_s(row, e, "network", &net);
    if (!eq(sb_str(&net), "email")) goto done;
    get_s(row, e, "id", &id);
    get_s(row, e, "call", &from);
    get_s(row, e, "content", &content);
    get_s(row, e, "file", &file);
    get_s(row, e, "gateway", &gw);
    if (!id.n || !from.n) goto done;
    {
        sb_t p = {0}, rows = {0};
        sb_putc(&p, '[');
        sb_jsonz(&p, sb_str(&id));
        sb_putc(&p, ']');
        db_query("SELECT id FROM mail WHERE id = ?", &p, &rows);
        int known = rows.n > 2;
        sb_free(&p);
        sb_free(&rows);
        if (known) {
            /* The engine that runs without a screen files mail in the same
             * database and may be first: what is on the screen is still
             * without it. */
            if (g_screen == SC_LIST && (eq(g_folder, "inbox") || eq(g_folder, "sent"))) draw_list();
            goto done;
        }
    }
    {
        /* The gateway writes the subject first; words follow a blank line,
         * a notice lists the attachments on the next lines. One line with
         * no file is words without a subject. */
        const char *c = sb_str(&content);
        /* Not opened yet (the key of the gateway was not known): what the
         * core says instead of the words is not a subject. The mail has it. */
        if (file.n && strncmp(c, "[sealed", 7) == 0) c = "";
        const char *nl = strchr(c, '\n');
        sb_t subject = {0}, body = {0};
        if (nl) {
            sb_putn(&subject, c, (size_t)(nl - c));
            while (*nl == '\n') nl++;
            sb_puts(&body, nl);
        } else if (file.n) {
            sb_puts(&subject, c);
        } else {
            sb_puts(&body, c);
        }
        long long ts = get_n(row, e, "ts");
        if (ts > 100000000000LL) ts /= 1000;
        if (ts <= 0) ts = (long long)hal_time_epoch();
        sb_t p = {0};
        sb_putc(&p, '[');
        sb_jsonz(&p, sb_str(&id));
        sb_putc(&p, ',');
        sb_jsonz(&p, sb_str(&from));
        sb_putc(&p, ',');
        sb_jsonz(&p, sb_str(&subject));
        sb_putc(&p, ',');
        sb_jsonz(&p, sb_str(&body));
        sb_putc(&p, ',');
        sb_jsonz(&p, sb_str(&file));
        sb_putc(&p, ',');
        put_num(&p, get_n(row, e, "size"));
        sb_putc(&p, ',');
        sb_jsonz(&p, sb_str(&gw));
        sb_putc(&p, ',');
        put_num(&p, ts);
        /* One we wrote, handed over by the archive: a sent mail. And what was
         * done with it at an earlier login, in a terminal. */
        int ours = get_b(row, e, "own");
        char folder[40] = "";
        int seen = in_terminal() && marked(sb_str(&id), folder, sizeof folder);
        sb_t me = {0};
        if (ours) {
            sb_t st = {0};
            bridge_state(&st);
            get_s(sb_str(&st), sb_str(&st) + st.n, "address", &me);
            sb_free(&st);
        }
        sb_putc(&p, ',');
        sb_jsonz(&p, folder[0] ? folder : ours ? "sent" : "inbox");
        sb_puts(&p, seen || ours ? ",0," : ",1,");
        sb_jsonz(&p, sb_str(&me));
        sb_putc(&p, ']');
        db_exec("INSERT OR IGNORE INTO mail (id, peer, subject, body, file,"
                " size, gateway, ts, folder, unread, me, whole) VALUES"
                " (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0)", &p);
        sb_free(&p);
        sb_free(&me);
        if (in_terminal() && !ours && !get_b(row, e, "history")) {
            sb_t b = {0};
            sb_puts(&b, "New e-mail from ");
            sb_puts(&b, sb_str(&from));
            sb_puts(&b, ": ");
            sb_puts(&b, subject.n ? sb_str(&subject) : "(no subject)");
            cli_print(sb_str(&b));
            sb_free(&b);
        } else if (!ours && !get_b(row, e, "history")) {
            sb_t b = {0}, title = {0};
            sb_puts(&title, "New e-mail from ");
            sb_puts(&title, sb_str(&from));
            sb_puts(&b, "{\"type\":\"notify\",\"level\":\"info\",\"title\":");
            sb_jsonz(&b, sb_str(&title));
            sb_puts(&b, ",\"body\":");
            sb_jsonz(&b, subject.n ? sb_str(&subject) : sb_str(&body));
            sb_putc(&b, '}');
            say(&b);
            sb_free(&b);
            sb_free(&title);
        }
        sb_free(&subject);
        sb_free(&body);
    }
    auto_next();
    if (g_screen == SC_LIST && (eq(g_folder, "inbox") || eq(g_folder, "sent"))) draw_list();
done:
    sb_free(&net);
    sb_free(&id);
    sb_free(&from);
    sb_free(&content);
    sb_free(&file);
    sb_free(&gw);
}

/* ── reading ───────────────────────────────────────────────────────── */

/* Words as markdown shows them: every line break kept. */
static void as_markdown(sb_t *out, const char *s)
{
    for (; *s; s++) {
        if (*s == '\r') continue;
        if (*s == '\n') sb_puts(out, "  ");
        sb_putc(out, *s);
    }
}

static void ask_state(const char *op, const char *file, sb_t *out);

static int ends_with(const char *s, const char *end)
{
    size_t n = strlen(s), k = strlen(end);
    if (n < k) return 0;
    for (size_t i = 0; i < k; i++) {
        char c = s[n - k + i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (c != end[i]) return 0;
    }
    return 1;
}

/* An attachment shown in its mail: a picture the page can draw. */
static int is_picture(const char *name, const char *type)
{
    return eq(type, "image/jpeg") || eq(type, "image/png") ||
           (strncmp(type, "image/", 6) != 0 &&
            (ends_with(name, ".jpg") || ends_with(name, ".jpeg") || ends_with(name, ".png")));
}

/* Asks the core for the attachment [a..ae]: to be seen ([view]), or only
 * made readable, for a picture in the mail. */
static void ask_attachment(const char *a, const char *ae, int view)
{
    sb_t b = {0}, v = {0}, gw = {0};
    column(g_sel, "gateway", &gw);
    static const char *keys[] = {"file", "sha256", "name", "type"};
    sb_puts(&b, "{\"op\":\"attachment\"");
    for (int i = 0; i < 4; i++) {
        get_s(a, ae, keys[i], &v);
        sb_putc(&b, ',');
        sb_jsonz(&b, keys[i]);
        sb_putc(&b, ':');
        sb_jsonz(&b, sb_str(&v));
    }
    sb_puts(&b, ",\"gateway\":");
    sb_jsonz(&b, sb_str(&gw));
    sb_puts(&b, ",\"size\":");
    put_num(&b, get_n(a, ae, "size"));
    sb_puts(&b, view ? ",\"view\":true}" : ",\"view\":false}");
    watch(1);
    hal_email(sb_str(&b), (uint32_t)b.n, 0, 0);
    sb_free(&b);
    sb_free(&v);
    sb_free(&gw);
}

/* The files of the mail, as the letter field takes them. */
static void put_files(sb_t *b, const char *atts, size_t n)
{
    const char *ai = atts, *ae = atts + n, *a;
    sb_t nm = {0}, af = {0}, ty = {0}, s = {0}, st = {0}, state = {0}, path = {0};
    int i = 0;
    while ((a = next_obj(&ai, ae)) != 0) {
        get_s(a, ae, "name", &nm);
        get_s(a, ae, "file", &af);
        get_s(a, ae, "type", &ty);
        long long size = get_n(a, ae, "size");
        int picture = is_picture(sb_str(&nm), sb_str(&ty));
        ask_state("attachment_state", sb_str(&af), &st);
        get_s(sb_str(&st), sb_str(&st) + st.n, "state", &state);
        if (picture && size <= AUTO_MAX && i < 20 && eq(sb_str(&state), "none")) {
            ask_attachment(a, ae, 0);
            ask_state("attachment_state", sb_str(&af), &st);
            get_s(sb_str(&st), sb_str(&st) + st.n, "state", &state);
        }
        get_s(sb_str(&st), sb_str(&st) + st.n, "path", &path);
        int busy = eq(sb_str(&state), "fetching") || eq(sb_str(&state), "opening");
        if (i) sb_putc(b, ',');
        sb_puts(b, "{\"id\":\"");
        put_num(b, i);
        sb_puts(b, "\",\"icon\":");
        sb_jsonz(b, picture ? "image" : "attachment");
        sb_puts(b, ",\"name\":");
        sb_jsonz(b, nm.n ? sb_str(&nm) : "file");
        sb_clear(&s);
        size_text(&s, size);
        sb_puts(b, ",\"detail\":");
        sb_jsonz(b, sb_str(&s));
        if (picture && path.n) {
            sb_puts(b, ",\"picture\":");
            sb_jsonz(b, sb_str(&path));
        }
        sb_puts(b, busy ? ",\"busy\":true}" : "}");
        i++;
    }
    sb_free(&nm);
    sb_free(&af);
    sb_free(&ty);
    sb_free(&s);
    sb_free(&st);
    sb_free(&state);
    sb_free(&path);
}

static void draw_mail(void)
{
    if (!g_sel[0] || !on_screen()) return;
    sb_t p = {0}, rows = {0}, t = {0}, b = {0}, me = {0}, peer = {0}, w = {0}, file = {0};
    sb_putc(&p, '[');
    sb_jsonz(&p, g_sel);
    sb_putc(&p, ']');
    db_query("SELECT * FROM mail WHERE id = ?", &p, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n;
    const char *o = next_obj(&it, e);
    if (!o) goto done;
    int ours = is_ours(o, e);
    get_s(o, e, "me", &me);
    if (!strchr(sb_str(&me), '@')) {
        sb_t st = {0};
        bridge_state(&st);
        get_s(sb_str(&st), sb_str(&st) + st.n, "address", &me);
        sb_free(&st);
    }
    get_s(o, e, "peer", &peer);
    get_s(o, e, "subject", &t);
    sb_puts(&b, "{\"type\":\"ui.field.set\",\"field\":\"letter\",\"value\":{\"subject\":");
    sb_jsonz(&b, t.n ? sb_str(&t) : "(no subject)");
    sb_puts(&b, ",\"address\":");
    sb_jsonz(&b, sb_str(ours ? &me : &peer));
    get_s(o, e, "name", &t);
    if (!ours && t.n) {
        sb_puts(&b, ",\"name\":");
        sb_jsonz(&b, sb_str(&t));
    }
    when(&w, get_n(o, e, "ts"), 1);
    sb_puts(&b, ",\"time\":");
    sb_jsonz(&b, sb_str(&w));
    /* Who it went to: what the mail says, or else our own address. */
    get_s(o, e, "rcpt", &t);
    sb_clear(&w);
    sb_puts(&w, "to ");
    sb_puts(&w, ours ? sb_str(&peer) : t.n ? sb_str(&t) : sb_str(&me));
    sb_puts(&b, ",\"line\":");
    sb_jsonz(&b, sb_str(&w));
    get_s(o, e, "body", &t);
    sb_puts(&b, ",\"text\":");
    if (ours) {
        /* Written in the editor: formatted text with its pictures. */
        sb_t md = {0};
        as_markdown(&md, sb_str(&t));
        sb_jsonz(&b, sb_str(&md));
        sb_puts(&b, ",\"markdown\":true");
        sb_free(&md);
    } else {
        sb_jsonz(&b, sb_str(&t));
    }
    get_s(o, e, "file", &file);
    if (file.n && !get_n(o, e, "whole")) {
        if (eq(g_fetching, sb_str(&file)) || eq(g_auto, sb_str(&file))) {
            sb_puts(&b, ",\"busy\":\"Downloading the message\"");
        } else {
            int failed = eq(g_failed, sb_str(&file));
            if (failed)
                sb_puts(&b, ",\"notice\":\"The message could not be downloaded. The e-mail server may be out of reach.\"");
            sb_clear(&w);
            sb_puts(&w, failed ? "Try again, " : "Download, ");
            size_text(&w, get_n(o, e, "size"));
            sb_puts(&b, ",\"fetch\":{\"command\":\"m_download\",\"label\":");
            sb_jsonz(&b, sb_str(&w));
            sb_putc(&b, '}');
        }
    }
    {
        sb_t st = {0};
        get_s(o, e, "state", &st);
        if (eq(sb_str(&st), "sending")) {
            sb_puts(&b, ",\"busy\":");
            sb_jsonz(&b, standing_words(g_sel));
        }
        sb_free(&st);
    }
    get_s(o, e, "atts", &t);
    sb_puts(&b, ",\"files\":[");
    if (get_n(o, e, "whole")) put_files(&b, sb_str(&t), t.n);
    sb_puts(&b, "],\"actions\":[");
    if (!ours) sb_puts(&b, "{\"command\":\"m_reply\",\"label\":\"Reply\",\"icon\":\"reply\"},");
    sb_puts(&b, "{\"command\":\"m_forward\",\"label\":\"Forward\",\"icon\":\"forward\"}]}}");
    say(&b);
done:
    sb_free(&p);
    sb_free(&rows);
    sb_free(&t);
    sb_free(&b);
    sb_free(&me);
    sb_free(&peer);
    sb_free(&w);
    sb_free(&file);
}

static void open_outbox(const char *id);

static void set_one(const char *sql, const char *id)
{
    sb_t p = {0};
    sb_putc(&p, '[');
    sb_jsonz(&p, id);
    sb_putc(&p, ']');
    db_exec(sql, &p);
    sb_free(&p);
}

/* One column of the mail [id] into [out]. */
static void column(const char *id, const char *col, sb_t *out)
{
    sb_t p = {0}, rows = {0};
    char sql[96];
    cpy(sql, "SELECT ", sizeof sql);
    strncat(sql, col, sizeof sql - strlen(sql) - 1);
    strncat(sql, " AS v FROM mail WHERE id = ?", sizeof sql - strlen(sql) - 1);
    sb_putc(&p, '[');
    sb_jsonz(&p, id);
    sb_putc(&p, ']');
    db_query(sql, &p, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n, *o = next_obj(&it, e);
    sb_clear(out);
    if (o) {
        const char *v = j_get(o, e, "v");
        v = v ? j_ws(v, e) : 0;
        if (v && *v == '"') j_str(v, e, out);
        else if (v) {
            const char *end = j_skip(v, e);
            if (end) sb_putn(out, v, (size_t)(end - v));
        }
    }
    sb_free(&p);
    sb_free(&rows);
}

static void download(void);

static void open_mail(const char *id)
{
    cpy(g_sel, id, sizeof g_sel);
    sb_t folder = {0};
    column(id, "folder", &folder);
    sb_t state = {0};
    column(id, "state", &state);
    int on_its_way = eq(sb_str(&state), "sending");
    sb_free(&state);
    /* On its way: read, not written on (sending it again would send two). */
    if (!on_its_way && (eq(sb_str(&folder), "outbox") || eq(sb_str(&folder), "drafts"))) {
        /* Not sent yet: it opens to be written on and sent. */
        sb_free(&folder);
        open_outbox(id);
        return;
    }
    sb_free(&folder);
    set_one("UPDATE mail SET unread = 0 WHERE id = ?", id);
    g_screen = SC_MAIL;
    /* The subject is on the page; the bar says where the mail is. */
    {
        sb_t f = {0};
        column(id, "folder", &f);
        open_screen("Mail", folder_title(sb_str(&f)));
        sb_free(&f);
    }
    /* A mail not here yet is fetched by opening it; only a large one waits
     * to be asked for. */
    sb_t whole = {0}, file = {0}, size = {0};
    column(id, "whole", &whole);
    column(id, "file", &file);
    column(id, "size", &size);
    int ask = file.n && !atoi(sb_str(&whole)) && atoi(sb_str(&size)) <= AUTO_MAX;
    sb_free(&whole);
    sb_free(&file);
    sb_free(&size);
    if (ask) download();
    else draw_mail();
}

/* The full mail, asked of the core. */
static void on_email_event(void);

static void download(void)
{
    sb_t file = {0}, gw = {0}, size = {0}, b = {0};
    column(g_sel, "file", &file);
    column(g_sel, "gateway", &gw);
    column(g_sel, "size", &size);
    if (!file.n) goto done;
    cpy(g_fetching, sb_str(&file), sizeof g_fetching);
    g_failed[0] = 0;
    watch(1);
    sb_puts(&b, "{\"op\":\"open\",\"file\":");
    sb_jsonz(&b, sb_str(&file));
    sb_puts(&b, ",\"gateway\":");
    sb_jsonz(&b, sb_str(&gw));
    sb_puts(&b, ",\"size\":");
    sb_puts(&b, size.n ? sb_str(&size) : "0");
    sb_putc(&b, '}');
    hal_email(sb_str(&b), (uint32_t)b.n, 0, 0);
    /* Already on this device: no event will say so. */
    on_email_event();
    draw_mail();
done:
    sb_free(&file);
    sb_free(&gw);
    sb_free(&size);
    sb_free(&b);
}

static void open_attachment(int index)
{
    sb_t atts = {0}, af = {0};
    column(g_sel, "atts", &atts);
    const char *ai = sb_str(&atts), *ae = ai + atts.n, *a = 0;
    for (int i = 0; i <= index; i++) a = next_obj(&ai, ae);
    if (a && get_s(a, ae, "file", &af) && af.n) {
        cpy(g_att_file, sb_str(&af), sizeof g_att_file);
        ask_attachment(a, ae, 1);
        draw_mail();
    }
    sb_free(&atts);
    sb_free(&af);
}

/* Where an asked-for mail or attachment stands: {state, mail|path}. */
static void ask_state(const char *op, const char *file, sb_t *out)
{
    sb_t b = {0};
    sb_puts(&b, "{\"op\":");
    sb_jsonz(&b, op);
    sb_puts(&b, ",\"file\":");
    sb_jsonz(&b, file);
    sb_putc(&b, '}');
    size_t cap = 8192;
    sb_clear(out);
    for (int tries = 0; tries < 6; tries++) {
        sb_reserve(out, cap);
        int n = hal_email(sb_str(&b), (uint32_t)b.n, out->p, (uint32_t)cap);
        if (n >= 0) {
            out->n = (size_t)n;
            out->p[out->n] = 0;
            break;
        }
        cap = (size_t)(-n) + 16;
    }
    sb_free(&b);
}

/* core.email: something asked for moved. */
/* Mails the core could not send go back to the Outbox, and say why. */
static void take_unsent(void)
{
    sb_t got = {0}, id = {0}, why = {0};
    ask_state("unsent", "", &got);
    const char *it = sb_str(&got), *e = it + got.n, *o;
    int n = 0;
    while ((o = next_obj(&it, e)) != 0) {
        if (!get_s(o, e, "id", &id) || !id.n) continue;
        get_s(o, e, "why", &why);
        sb_t p = {0};
        sb_putc(&p, '[');
        sb_jsonz(&p, sb_str(&why));
        sb_putc(&p, ',');
        sb_jsonz(&p, sb_str(&id));
        sb_putc(&p, ']');
        db_exec("UPDATE mail SET folder = 'outbox', state = '', why = ? WHERE id = ?", &p);
        sb_free(&p);
        n++;
    }
    if (n) {
        sb_t s = {0};
        sb_puts(&s, "A message was not sent and is in the Outbox: ");
        sb_puts(&s, sb_str(&why));
        sb_putc(&s, '.');
        snack(sb_str(&s));
        sb_free(&s);
        if (g_screen == SC_LIST) draw_list();
    }
    sb_free(&got);
    sb_free(&id);
    sb_free(&why);
}

static void draw_menu(void);

/* Where the mails on their way stand now. One the e-mail server said is
 * out moves from the Outbox to Sent, and its writer is told. */
static void take_sending(void)
{
    sb_t id = {0}, peer = {0};
    ask_state("sending", "", &g_standing);
    const char *o = sb_str(&g_standing), *e = o + g_standing.n;
    const char *it = g_standing.n ? j_get(o, e, "sent") : 0, *m;
    int n = 0;
    while (it && (m = next_obj(&it, e)) != 0) {
        if (!get_s(m, e, "id", &id) || !id.n) continue;
        if (!n) column(sb_str(&id), "peer", &peer);
        sb_t p = {0};
        sb_putc(&p, '[');
        put_num(&p, (long long)hal_time_epoch());
        sb_putc(&p, ',');
        sb_jsonz(&p, sb_str(&id));
        sb_putc(&p, ']');
        db_exec("UPDATE mail SET folder = 'sent', state = '', why = '', ts = ?"
                " WHERE id = ? AND state = 'sending'", &p);
        sb_free(&p);
        n += 1;
    }
    if (n) {
        sb_t s = {0};
        sb_puts(&s, n > 1 ? "Messages sent." : "Message sent");
        if (n == 1 && peer.n) { sb_puts(&s, " to "); sb_puts(&s, sb_str(&peer)); sb_putc(&s, '.'); }
        else if (n == 1) sb_putc(&s, '.');
        snack(sb_str(&s));
        sb_free(&s);
        draw_menu();
    }
    if (g_screen == SC_LIST) draw_list();
    sb_free(&id);
    sb_free(&peer);
}

/* The addresses of a JSON list, as a line. An address has no quotes. */
static void address_line(sb_t *out, const char *o, const char *e, const char *key)
{
    sb_clear(out);
    const char *v = j_get(o, e, key);
    v = v ? j_ws(v, e) : 0;
    const char *end = v ? j_skip(v, e) : 0;
    if (!end) return;
    for (; v < end && out->n < 400; v++) {
        if (*v == '[' || *v == ']' || *v == '"' || *v == ' ' || *v == '\n') continue;
        sb_putc(out, *v);
        if (*v == ',') sb_putc(out, ' ');
    }
}

/* The opened mail [m..e] of [file] kept: from now on it is read from here. */
static void keep_mail(const char *file, const char *m, const char *e)
{
    static const char *keys[] = {"text", "subject", "subject", "from_name", "message_id", "reply_to"};
    sb_t p = {0}, t = {0};
    sb_putc(&p, '[');
    for (int i = 0; i < 6; i++) {
        get_s(m, e, keys[i], &t);
        sb_jsonz(&p, sb_str(&t));
        sb_putc(&p, ',');
    }
    address_line(&t, m, e, "to");
    sb_jsonz(&p, sb_str(&t));
    sb_putc(&p, ',');
    const char *a = j_get(m, e, "attachments");
    const char *ae = a ? j_skip(a, e) : 0;
    sb_clear(&t);
    if (a && ae) sb_putn(&t, a, (size_t)(ae - a));
    sb_jsonz(&p, t.n ? sb_str(&t) : "[]");
    sb_putc(&p, ',');
    sb_jsonz(&p, file);
    sb_putc(&p, ']');
    db_exec("UPDATE mail SET body = ?,"
            " subject = CASE WHEN ? = '' THEN subject ELSE ? END,"
            " name = ?, mid = ?, answer = ?, rcpt = ?, atts = ?, whole = 1"
            " WHERE file = ?", &p);
    sb_free(&p);
    sb_free(&t);
}

/* Where [file] stands: 1 it was kept, 0 still coming, -1 not to be had. */
static int take_mail(const char *file)
{
    sb_t st = {0}, s = {0};
    int r = 0;
    ask_state("mail", file, &st);
    const char *o = sb_str(&st), *e = o + st.n;
    get_s(o, e, "state", &s);
    if (eq(sb_str(&s), "ready")) {
        const char *m = j_get(o, e, "mail");
        if (m) keep_mail(file, m, e);
        r = m ? 1 : -1;
    } else if (eq(sb_str(&s), "failed") || eq(sb_str(&s), "none")) {
        r = -1;
    }
    sb_free(&st);
    sb_free(&s);
    return r;
}

/* The newest mail not here yet and small enough is fetched, one at a time;
 * three tries a run, then it waits to be opened. Started by a mail arriving,
 * a start of the app and the one before it being done, never by a clock. */
static void auto_next(void)
{
    /* In a terminal a mail is fetched when somebody reads it: the module goes
     * with the login, and would fetch everything again at the next one. Only
     * one whose notice had no room for the whole subject is, for the list to
     * name it: the newest, not a whole year of them. */
    int nameless = in_terminal();
    static int named;
    if (nameless && !g_auto[0] && named++ > 25) return;
    /* What is already on the device is ready at once: a few in one go. */
    for (int guard = 0; guard < 20 && !g_auto[0]; guard++) {
        sb_t rows = {0}, file = {0}, gw = {0}, b = {0};
        db_query(nameless
                 ? "SELECT file, gateway, size FROM mail WHERE whole = 0 AND file <> ''"
                   " AND size > 0 AND size <= 1048576 AND tries < 3 AND (subject = '' OR subject LIKE '%...')"
                   " AND folder NOT IN ('trash', 'spam', 'x') ORDER BY ts DESC LIMIT 1"
                 : "SELECT file, gateway, size FROM mail WHERE whole = 0 AND file <> ''"
                 " AND size > 0 AND size <= 1048576 AND tries < 3"
                 " AND folder NOT IN ('trash', 'spam') ORDER BY ts DESC LIMIT 1", 0, &rows);
        const char *it = sb_str(&rows), *e = it + rows.n, *o = next_obj(&it, e);
        if (o) {
            get_s(o, e, "file", &file);
            get_s(o, e, "gateway", &gw);
            cpy(g_auto, sb_str(&file), sizeof g_auto);
            sb_t p = {0};
            sb_putc(&p, '[');
            sb_jsonz(&p, g_auto);
            sb_putc(&p, ']');
            db_exec("UPDATE mail SET tries = tries + 1 WHERE file = ?", &p);
            sb_free(&p);
            watch(1);
            sb_puts(&b, "{\"op\":\"open\",\"auto\":true,\"file\":");
            sb_jsonz(&b, g_auto);
            sb_puts(&b, ",\"gateway\":");
            sb_jsonz(&b, sb_str(&gw));
            sb_puts(&b, ",\"size\":");
            put_num(&b, get_n(o, e, "size"));
            sb_putc(&b, '}');
            hal_email(sb_str(&b), (uint32_t)b.n, 0, 0);
            if (take_mail(g_auto) != 0) g_auto[0] = 0;
        }
        sb_free(&rows);
        sb_free(&file);
        sb_free(&gw);
        sb_free(&b);
        if (!o) break;
    }
    /* Without a screen there is nothing else to hear about. */
    if (!g_auto[0] && !g_fetching[0] && !hal_ui_attached()) watch(0);
}

static void terminal_event(void);

static void on_email_event(void)
{
    if (hal_ui_attached()) { take_unsent(); take_sending(); }
    int listed = 0;
    if (g_auto[0]) {
        int r = take_mail(g_auto);
        if (r != 0) {
            g_auto[0] = 0;
            listed = 1;
            auto_next();
        }
    }
    if (g_fetching[0]) {
        int r = take_mail(g_fetching);
        if (r < 0) cpy(g_failed, g_fetching, sizeof g_failed);
        if (r != 0) g_fetching[0] = 0;
    }
    sb_t st = {0}, s = {0};
    if (in_terminal()) terminal_event();
    else if (g_att_file[0]) {
        ask_state("attachment_state", g_att_file, &st);
        const char *o = sb_str(&st), *e = o + st.n;
        get_s(o, e, "state", &s);
        if (eq(sb_str(&s), "ready")) {
            g_att_file[0] = 0;
        } else if (eq(sb_str(&s), "failed")) {
            g_att_file[0] = 0;
            snack("The file could not be opened. Try again later.");
        }
    }
    if (g_screen == SC_MAIL) draw_mail();
    if (listed && g_screen == SC_LIST) draw_list();
    sb_free(&st);
    sb_free(&s);
}

static void move_to(const char *id, const char *folder)
{
    sb_t p = {0};
    sb_putc(&p, '[');
    sb_jsonz(&p, folder);
    sb_putc(&p, ',');
    sb_jsonz(&p, id);
    sb_putc(&p, ']');
    db_exec("UPDATE mail SET folder = ? WHERE id = ?", &p);
    sb_free(&p);
}

/* ── writing ───────────────────────────────────────────────────────── */

/* The addresses mail came from or went to, newest first, for the To line
 * to offer while typing. */
static void known_addresses(void)
{
    sb_t rows = {0}, b = {0}, t = {0}, seen = {0};
    db_query("SELECT peer FROM mail ORDER BY ts DESC LIMIT 500", 0, &rows);
    sb_puts(&b, "{\"type\":\"ui.field.set\",\"field\":\"c_to_known\",\"value\":[");
    sb_putc(&seen, '\n');
    int first = 1, n = 0;
    const char *it = sb_str(&rows), *e = it + rows.n, *o;
    while ((o = next_obj(&it, e)) != 0 && n < 200) {
        get_s(o, e, "peer", &t);
        if (!strchr(sb_str(&t), '@')) continue;
        sb_t key = {0};
        sb_putc(&key, '\n');
        sb_puts(&key, sb_str(&t));
        sb_putc(&key, '\n');
        int dup = strstr(sb_str(&seen), sb_str(&key)) != 0;
        if (!dup) {
            sb_puts(&seen, sb_str(&t));
            sb_putc(&seen, '\n');
            if (!first) sb_putc(&b, ',');
            first = 0;
            sb_jsonz(&b, sb_str(&t));
            n++;
        }
        sb_free(&key);
    }
    sb_puts(&b, "]}");
    say(&b);
    sb_free(&rows);
    sb_free(&b);
    sb_free(&t);
    sb_free(&seen);
}

static void open_write(const char *to, const char *subject, const char *body)
{
    const char *title = g_parent[0] == 'r' ? "Reply" : g_parent[0] == 'f' ? "Forward"
                        : g_outbox_id[0] ? "Edit message" : "New message";
    sb_t st = {0}, addr = {0};
    bridge_state(&st);
    const char *o = sb_str(&st), *e = o + st.n;
    get_s(o, e, "address", &addr);
    g_screen = SC_WRITE;
    open_screen("Write", title);
    set_field("c_from", sb_str(&addr));
    set_field("c_to", to);
    set_field("c_subject", subject);
    set_field("c_body", body);
    known_addresses();
    /* The mail answered goes below the answer when it is sent, not into the
     * editor: it is somebody else's text, and the page stays the writer's. */
    int re = g_parent[0] == 'r', fw = g_parent[0] == 'f';
    /* A line under the text only when there is something to say. */
    int note = 1;
    set_flag("c_quote__hidden", !re);
    if (re) set_flag("c_quote", 1);
    if (fw) {
        sb_t atts = {0};
        column(g_parent + 2, "atts", &atts);
        set_field("c_note", strchr(sb_str(&atts), '{')
            ? "The message is added below what you write. Its attachments are not forwarded."
            : "The message is added below what you write.");
        sb_free(&atts);
    } else if (!get_b(o, e, "enabled"))
        set_field("c_note", "E-mail is off. Turn it on in Settings, Bridges, E-mail.");
    else if (!get_b(o, e, "may_send"))
        set_field("c_note", "Sending is not available: it is off, or the server has not answered yet.");
    else
        note = 0;
    set_flag("c_note__hidden", !note);
    sb_free(&st);
    sb_free(&addr);
}

static void open_outbox(const char *id)
{
    sb_t peer = {0}, subj = {0}, body = {0};
    column(id, "peer", &peer);
    column(id, "subject", &subj);
    column(id, "body", &body);
    cpy(g_outbox_id, id, sizeof g_outbox_id);
    g_write_from_mail = 0;
    {
        sb_t par = {0};
        column(id, "parent", &par);
        cpy(g_parent, sb_str(&par), sizeof g_parent);
        sb_free(&par);
    }
    open_write(sb_str(&peer), sb_str(&subj), sb_str(&body));
    sb_free(&peer);
    sb_free(&subj);
    sb_free(&body);
}

static int looks_like_address(const char *a)
{
    const char *at = strchr(a, '@');
    if (!at || at == a || strchr(at + 1, '@')) return 0;
    const char *dot = strrchr(at, '.');
    if (!dot || dot == at + 1 || !dot[1]) return 0;
    for (; *a; a++)
        if (*a == ' ' || *a == ',' || *a == ';' || *a == '<' || *a == '>') return 0;
    return 1;
}

/* Keep a mail in a folder of our own (Sent, Outbox). */
static void keep_out(const char *id, const char *folder, const char *to,
                     const char *subject, const char *body)
{
    /* `me` holds our own address: a mail we wrote is shown as ours
     * ("To: ...") in whatever folder it is moved to. */
    sb_t p = {0}, st = {0}, me = {0};
    bridge_state(&st);
    get_s(sb_str(&st), sb_str(&st) + st.n, "address", &me);
    sb_putc(&p, '[');
    sb_jsonz(&p, id);
    sb_putc(&p, ',');
    sb_jsonz(&p, folder);
    sb_putc(&p, ',');
    sb_jsonz(&p, to);
    sb_putc(&p, ',');
    sb_jsonz(&p, subject);
    sb_putc(&p, ',');
    sb_jsonz(&p, body);
    sb_putc(&p, ',');
    put_num(&p, (long long)hal_time_epoch());
    sb_putc(&p, ',');
    sb_jsonz(&p, me.n ? sb_str(&me) : "me");
    sb_putc(&p, ',');
    sb_jsonz(&p, g_parent);
    sb_putc(&p, ']');
    db_exec("INSERT OR REPLACE INTO mail (id, folder, peer, subject, body, file,"
            " size, gateway, ts, unread, whole, me, parent)"
            " VALUES (?, ?, ?, ?, ?, '', 0, '', ?, 0, 1, ?, ?)",
            &p);
    sb_free(&p);
    sb_free(&st);
    sb_free(&me);
}

/* A name of our own for a mail that has none yet. */
static void own_id(char *out, unsigned max)
{
    sb_t t = {0};
    sb_puts(&t, "o");
    put_num(&t, (long long)hal_time_ms());
    cpy(out, sb_str(&t), max);
    sb_free(&t);
}

/* The Write screen is left without sending: what was written is kept in
 * Drafts, under the name it was opened by. Nothing written, nothing kept;
 * an Outbox mail or a draft emptied by its writer stays as it was. */
static void keep_draft(void)
{
    static char to[128], subject[400], body[BODY_MAX];
    field(g_msg, "c_to", to, sizeof to);
    field(g_msg, "c_subject", subject, sizeof subject);
    field(g_msg, "c_body", body, sizeof body);
    /* A reply opened and left has its address and subject from us. */
    if (g_write_from_mail ? !body[0] : (!to[0] && !subject[0] && !body[0])) return;
    char id[24];
    if (g_outbox_id[0]) cpy(id, g_outbox_id, sizeof id);
    else own_id(id, sizeof id);
    keep_out(id, "drafts", to, subject, body);
    snack("Saved in Drafts.");
}

/* The mail answered or passed on, as it goes below what was written; its
 * Message-ID into [mid] for an answer. */
static void add_parent(sb_t *text, sb_t *mid, int quote)
{
    sb_clear(mid);
    if (!g_parent[0]) return;
    int fw = g_parent[0] == 'f';
    const char *id = g_parent + 2;
    sb_t body = {0}, peer = {0}, name = {0}, ts = {0}, t = {0};
    if (!fw) column(id, "mid", mid);
    if (!fw && !quote) goto done;
    column(id, "body", &body);
    column(id, "peer", &peer);
    column(id, "name", &name);
    column(id, "ts", &ts);
    if (!body.n) goto done;
    long long at = 0;
    for (const char *c = sb_str(&ts); *c >= '0' && *c <= '9'; c++) at = at * 10 + (*c - '0');
    if (fw) {
        sb_puts(text, "\n\n---------- Forwarded message ----------\nFrom: ");
        if (name.n) { sb_puts(text, sb_str(&name)); sb_puts(text, " <"); }
        sb_puts(text, sb_str(&peer));
        if (name.n) sb_putc(text, '>');
        sb_puts(text, "\nDate: ");
        when(text, at, 1);
        sb_puts(text, "\nSubject: ");
        column(id, "subject", &t);
        sb_puts(text, sb_str(&t));
        sb_puts(text, "\n\n");
        sb_puts(text, sb_str(&body));
        goto done;
    }
    sb_puts(text, "\n\nOn ");
    when(text, at, 1);
    sb_puts(text, ", ");
    sb_puts(text, name.n ? sb_str(&name) : sb_str(&peer));
    sb_puts(text, " wrote:\n");
    /* Cut at a line, and said so. */
    {
        const char *q = sb_str(&body);
        size_t used = 0;
        while (*q) {
            size_t n = strcspn(q, "\n");
            if (used && used + n > QUOTE_MAX) { sb_puts(text, "> [...]\n"); break; }
            sb_puts(text, *q == '>' ? ">" : "> ");
            sb_putn(text, q, n);
            sb_putc(text, '\n');
            used += n + 1;
            q += n;
            if (*q == '\n') q++;
        }
    }
done:
    sb_free(&body);
    sb_free(&peer);
    sb_free(&name);
    sb_free(&ts);
    sb_free(&t);
}

/* The mail to [to] handed over, with the one it answers below it when
 * [quote]: 1 it is on its way, -1 it is in the Outbox, 0 it is no mail (said). */
static int post_mail(char *to, char *subject, const char *body, int quote)
{
    for (char *c = subject; *c; c++) if (*c == '\n' || *c == '\r') *c = ' ';
    sb_t text = {0}, j = {0}, mid = {0};
    if (subject[0]) {
        sb_puts(&text, subject);
        sb_puts(&text, "\n\n");
    }
    sb_puts(&text, body);
    add_parent(&text, &mid, quote);
    sb_puts(&j, "{\"to\":");
    sb_jsonz(&j, to);
    sb_puts(&j, ",\"text\":");
    sb_jsonz(&j, sb_str(&text));
    if (mid.n) {
        sb_puts(&j, ",\"r\":");
        sb_jsonz(&j, sb_str(&mid));
    }
    sb_putc(&j, '}');
    sb_free(&mid);
    char id[24] = "";
    int r = hal_xprs_post(sb_str(&j), (uint32_t)j.n, id, sizeof id);
    sb_free(&text);
    sb_free(&j);
    if (r == 0) {
        snack("Not sent. Check the address and try again.");
        return 0;
    }
    if (r < 0) {
        /* Kept to send later: sending is off or the server is not known. */
        char oid[24];
        if (g_outbox_id[0]) cpy(oid, g_outbox_id, sizeof oid);
        else own_id(oid, sizeof oid);
        keep_out(oid, "outbox", to, subject, body);
        if (!in_terminal())
            snack("Not sent: sending is off or the server is not reachable. Kept in Outbox.");
    } else {
        if (g_outbox_id[0]) set_one("DELETE FROM mail WHERE id = ?", g_outbox_id);
        /* In the Outbox, on its way, until the e-mail server says it is out:
         * then it moves to Sent and its writer is told (take_sending). */
        keep_out(id[0] ? id : to, "outbox", to, subject, body);
        set_one("UPDATE mail SET state = 'sending', why = '' WHERE id = ?", id[0] ? id : to);
        if (!in_terminal())
            snack("Sending. The message is in the Outbox until the e-mail server has it.");
    }
    return r < 0 ? -1 : 1;
}

static void send_mail(void)
{
    /* The text is a mail now, kept as a file: no packet limit. */
    static char to[128], subject[400], body[BODY_MAX];
    if (!field(g_msg, "c_to", to, sizeof to)) { snack("The address is too long."); return; }
    if (!field(g_msg, "c_subject", subject, sizeof subject)) { snack("The subject is too long."); return; }
    if (!field(g_msg, "c_body", body, sizeof body)) { snack("The message is too long. The limit is 64 KB of text."); return; }
    /* An address is written in lower case (XPRS.md 3.2) and has no spaces:
     * a phone keyboard puts one after a dot ("maria. lopes@..."). */
    {
        char *w = to;
        for (const char *r = to; *r; r++) {
            if (*r == ' ' || *r == '\t') continue;
            *w++ = (*r >= 'A' && *r <= 'Z') ? (char)(*r + 32) : *r;
        }
        *w = 0;
    }
    if (!looks_like_address(to)) { snack("Enter an e-mail address, such as name@example.org."); return; }
    if (!subject[0] && !body[0] && g_parent[0] != 'f') { snack("Write a subject or a message."); return; }
    const char *me = g_msg + strlen(g_msg);
    const char *f = j_get(g_msg, me, "fields");
    if (!post_mail(to, subject, body, get_b(f ? f : g_msg, me, "c_quote"))) return;
    g_outbox_id[0] = 0;
    g_parent[0] = 0;
    say_z("{\"type\":\"ui.screen.close\"}");
    show_list();
}

static int has_prefix(const char *s, const char *pre)
{
    for (; *pre; s++, pre++) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (c != *pre) return 0;
    }
    return 1;
}

static void parent_is(char how)
{
    g_parent[0] = how;
    g_parent[1] = ':';
    cpy(g_parent + 2, g_sel, sizeof g_parent - 2);
}

static void forward(void)
{
    sb_t subj = {0}, fw = {0};
    column(g_sel, "subject", &subj);
    if (!has_prefix(sb_str(&subj), "fwd:") && !has_prefix(sb_str(&subj), "fw:"))
        sb_puts(&fw, "Fwd: ");
    sb_puts(&fw, sb_str(&subj));
    g_write_from_mail = 1;
    g_outbox_id[0] = 0;
    parent_is('f');
    open_write("", sb_str(&fw), "");
    sb_free(&subj);
    sb_free(&fw);
}

static void reply(void)
{
    sb_t peer = {0}, subj = {0}, re = {0};
    /* Where the writer wants answers, when the mail says so. */
    column(g_sel, "answer", &peer);
    if (!peer.n) column(g_sel, "peer", &peer);
    column(g_sel, "subject", &subj);
    if (!has_prefix(sb_str(&subj), "re:") && subj.n) sb_puts(&re, "Re: ");
    sb_puts(&re, sb_str(&subj));
    g_write_from_mail = 1;
    g_outbox_id[0] = 0;
    parent_is('r');
    open_write(sb_str(&peer), sb_str(&re), "");
    sb_free(&peer);
    sb_free(&subj);
    sb_free(&re);
}

/* ── folders ───────────────────────────────────────────────────────── */

static void folder_row(sb_t *b, int *first, const char *id, const sb_t *counts, int custom)
{
    /* Moving: not to the Outbox or Drafts, and not where the mail already is. */
    if (g_move && (eq(id, "outbox") || eq(id, "drafts") || eq(id, g_folder))) return;
    if (!*first) sb_putc(b, ',');
    *first = 0;
    sb_puts(b, "{\"id\":");
    sb_jsonz(b, id);
    sb_puts(b, ",\"icon\":");
    sb_jsonz(b, folder_icon(id));
    sb_puts(b, ",\"title\":");
    sb_jsonz(b, folder_title(id));
    long long unread = 0;
    const char *it = sb_str(counts), *e = it + counts->n, *o;
    sb_t f = {0};
    while ((o = next_obj(&it, e)) != 0) {
        get_s(o, e, "folder", &f);
        if (eq(sb_str(&f), id)) unread = get_n(o, e, "n");
    }
    sb_free(&f);
    sb_t s = {0};
    if (unread) { put_num(&s, unread); sb_puts(&s, " unread"); }
    sb_puts(b, ",\"subtitle\":");
    sb_jsonz(b, sb_str(&s));
    sb_free(&s);
    if (custom && !g_move)
        sb_puts(b, ",\"menu\":[{\"label\":\"Delete folder\",\"value\":\"f_delete\"}]");
    sb_putc(b, '}');
}

static void draw_folders(void)
{
    if (!on_screen()) return;
    sb_t counts = {0}, own = {0}, b = {0}, t = {0};
    db_query("SELECT folder, COUNT(*) AS n FROM mail WHERE unread = 1 GROUP BY folder", 0, &counts);
    db_query("SELECT name FROM folders ORDER BY name", 0, &own);
    sb_puts(&b, "{\"type\":\"ui.people.set\",\"field\":\"folders\",\"sections\":[{\"title\":");
    sb_jsonz(&b, g_move ? "Move to" : "Folders");
    sb_puts(&b, ",\"items\":[");
    int first = 1;
    for (unsigned i = 0; i < sizeof FIXED / sizeof FIXED[0]; i++)
        folder_row(&b, &first, FIXED[i], &counts, 0);
    const char *it = sb_str(&own), *e = it + own.n, *o;
    while ((o = next_obj(&it, e)) != 0) {
        get_s(o, e, "name", &t);
        sb_t id = {0};
        sb_puts(&id, "f:");
        sb_puts(&id, sb_str(&t));
        folder_row(&b, &first, sb_str(&id), &counts, 1);
        sb_free(&id);
    }
    sb_puts(&b, "]}]}");
    say(&b);
    sb_free(&counts);
    sb_free(&own);
    sb_free(&b);
    sb_free(&t);
}

static void open_folders(int move)
{
    g_move = move;
    g_screen = SC_FOLDERS;
    open_screen("Folders", move ? "Move to folder" : "Folders");
    draw_folders();
}

static void create_folder(void)
{
    char name[40];
    field(g_msg, "f_name", name, 25);
    size_t n = strlen(name);
    while (n && name[n - 1] == ' ') name[--n] = 0;
    char *s = name;
    while (*s == ' ') s++;
    if (!*s) { snack("Enter a name."); return; }
    for (unsigned i = 0; i < sizeof FIXED / sizeof FIXED[0]; i++)
        if (eq(folder_title(FIXED[i]), s)) { snack("That folder exists already."); return; }
    sb_t p = {0};
    sb_putc(&p, '[');
    sb_jsonz(&p, s);
    sb_putc(&p, ',');
    put_num(&p, (long long)hal_time_epoch());
    sb_putc(&p, ']');
    db_exec("INSERT OR IGNORE INTO folders (name, ts) VALUES (?, ?)", &p);
    sb_free(&p);
    if (g_move) { open_folders(1); return; }
    /* From the menu: the new folder is the one shown. */
    say_z("{\"type\":\"ui.screen.close\"}");
    sb_t id = {0};
    sb_puts(&id, "f:");
    sb_puts(&id, s);
    cpy(g_folder, sb_str(&id), sizeof g_folder);
    sb_free(&id);
    g_query[0] = 0;
    snack("Folder created.");
    show_list();
}

static void delete_folder(const char *id)
{
    if (strncmp(id, "f:", 2) != 0) return;
    sb_t p = {0};
    sb_putc(&p, '[');
    sb_jsonz(&p, id);
    sb_putc(&p, ']');
    db_exec("UPDATE mail SET folder = 'inbox' WHERE folder = ?", &p);
    sb_clear(&p);
    sb_putc(&p, '[');
    sb_jsonz(&p, id + 2);
    sb_putc(&p, ']');
    db_exec("DELETE FROM folders WHERE name = ?", &p);
    sb_free(&p);
    if (eq(g_folder, id)) cpy(g_folder, "inbox", sizeof g_folder);
    snack("Folder deleted. Its messages are in the Inbox.");
    draw_folders();
}

/* ── the address and the server ────────────────────────────────────── */

static void detail(sb_t *b, int *first, const char *label, const char *value)
{
    if (!value[0]) return;
    if (!*first) sb_putc(b, ',');
    *first = 0;
    sb_puts(b, "{\"label\":");
    sb_jsonz(b, label);
    sb_puts(b, ",\"value\":");
    sb_jsonz(b, value);
    sb_putc(b, '}');
}

static void open_account(void)
{
    sb_t st = {0}, b = {0}, t = {0}, status = {0};
    bridge_state(&st);
    const char *o = sb_str(&st), *e = o + st.n;
    g_screen = SC_ACCOUNT;
    open_screen("Account", "Address and server");
    sb_puts(&b, "{\"type\":\"ui.field.set\",\"field\":\"a_info\",\"value\":[{\"title\":\"Your address\",\"items\":[");
    int first = 1;
    get_s(o, e, "address", &t);
    detail(&b, &first, "Address", sb_str(&t));
    detail(&b, &first, "E-mail", get_b(o, e, "enabled") ? "On" : "Off");
    detail(&b, &first, "Receive", get_b(o, e, "receive") ? "On" : "Off");
    detail(&b, &first, "Send", get_b(o, e, "send") ? "On" : "Off");
    sb_puts(&b, "]},{\"title\":\"Server\",\"items\":[");
    first = 1;
    get_s(o, e, "domain", &t);
    detail(&b, &first, "Domain", sb_str(&t));
    get_s(o, e, "gateway", &t);
    detail(&b, &first, "Archive", sb_str(&t));
    const char *sv = j_get(o, e, "status");
    if (sv) {
        detail(&b, &first, "Domain", get_b(sv, e, "reachable") ? "Reachable" : "Not reachable");
        if (get_b(sv, e, "reachable")) {
            detail(&b, &first, "Receiving", get_b(sv, e, "receives") ? "Allowed" : "Not allowed");
            get_s(sv, e, "sends", &status);
            detail(&b, &first, "Sending",
                   eq(sb_str(&status), "on") ? "Allowed"
                   : eq(sb_str(&status), "mock") ? "Test mode: recorded, not delivered"
                   : "Not allowed");
        }
        sb_t w = {0};
        when(&w, get_n(sv, e, "checked") / 1000, 1);
        detail(&b, &first, "Checked", sb_str(&w));
        sb_free(&w);
    }
    sb_puts(&b, "]},{\"title\":\"\",\"items\":[");
    first = 1;
    detail(&b, &first, "Change", "Settings, Bridges, E-mail");
    sb_puts(&b, "]}]}");
    say(&b);
    sb_free(&st);
    sb_free(&b);
    sb_free(&t);
    sb_free(&status);
}

/* ── several picked on the list ────────────────────────────────────── */

/* Runs "[head] id IN (?, ...)" over the mails in g_ids, with [first] as the
 * statement's first value when given. One statement, one commit, however
 * many were picked. Returns how many ids there were. */
static int on_picked(const char *head, const char *first)
{
    sb_t sql = {0}, p = {0};
    sb_puts(&sql, head);
    sb_puts(&sql, " id IN (");
    sb_putc(&p, '[');
    if (first) sb_jsonz(&p, first);
    int n = 0;
    const char *q = g_ids;
    while (*q) {
        size_t k = strcspn(q, ",");
        if (k && k < 24) {
            char one[24];
            memcpy(one, q, k);
            one[k] = 0;
            if (n || first) sb_putc(&p, ',');
            sb_jsonz(&p, one);
            sb_puts(&sql, n ? ",?" : "?");
            n++;
        }
        q += k;
        if (*q == ',') q++;
    }
    sb_putc(&sql, ')');
    sb_putc(&p, ']');
    if (n) db_exec(sb_str(&sql), &p);
    sb_free(&sql);
    sb_free(&p);
    return n;
}

static void picked(const char *cmd)
{
    field(g_msg, "mails_ids", g_ids, sizeof g_ids);
    if (!g_ids[0]) return;
    if (eq(cmd, "sel_move")) {
        g_sel[0] = 0;
        open_folders(1);
        return;
    }
    if (eq(cmd, "sel_read")) {
        on_picked("UPDATE mail SET unread = 0 WHERE", 0);
    } else if (eq(cmd, "sel_unread")) {
        on_picked("UPDATE mail SET unread = 1 WHERE", 0);
    } else if (eq(cmd, "sel_spam")) {
        int n = on_picked("UPDATE mail SET folder = ? WHERE", "spam");
        snack(n == 1 ? "Moved to Spam." : "Moved to Spam, all of them.");
    } else if (eq(cmd, "sel_delete")) {
        /* What is in the Trash goes for good, the rest goes to the Trash. */
        on_picked("DELETE FROM mail WHERE folder = 'trash' AND", 0);
        int n = on_picked("UPDATE mail SET folder = ? WHERE", "trash");
        snack(eq(g_folder, "trash") && !g_query[0] ? "Deleted."
              : n == 1 ? "Moved to Trash." : "Moved to Trash, all of them.");
    }
    g_ids[0] = 0;
    show_list();
}

#include "terminal.h"

/* ── commands ──────────────────────────────────────────────────────── */

static void on_command(void)
{
    const char *e = g_msg + strlen(g_msg);
    sb_t c = {0};
    get_s(g_msg, e, "command", &c);
    char cmd[48];
    cpy(cmd, sb_str(&c), sizeof cmd);
    sb_free(&c);
    if (terminal_command(cmd)) return;
    char id[64];

    if (eq(cmd, "screen_closed") || eq(cmd, "back")) {
        if (g_screen == SC_WRITE) { keep_draft(); g_parent[0] = 0; }
        if (eq(cmd, "back")) say_z("{\"type\":\"ui.screen.close\"}");
        if (g_screen == SC_WRITE && g_write_from_mail && g_sel[0]) { g_write_from_mail = 0; open_mail(g_sel); return; }
        if (g_screen == SC_FOLDERS && g_move && g_sel[0]) { g_move = 0; open_mail(g_sel); return; }
        if (g_screen == SC_NEWFOLDER && g_move) { open_folders(1); return; }
        g_outbox_id[0] = 0;
        g_ids[0] = 0;
        g_move = 0;
        show_list();
        return;
    }
    if (eq(cmd, "compose")) { g_write_from_mail = 0; g_outbox_id[0] = 0; g_parent[0] = 0; open_write("", "", ""); return; }
    if (eq(cmd, "folders")) { open_folders(0); return; }
    if (eq(cmd, "account")) { open_account(); return; }
    if (eq(cmd, "mails_tap")) {
        field(g_msg, "mails_id", id, sizeof id);
        if (id[0]) open_mail(id);
        return;
    }
    if (eq(cmd, "c_send")) { send_mail(); return; }
    if (eq(cmd, "folders_tap")) {
        field(g_msg, "folders_id", id, sizeof id);
        if (!id[0]) return;
        if (g_move && g_ids[0]) {
            /* Picked on the list: all of them in one statement. */
            int n = on_picked("UPDATE mail SET folder = ? WHERE", id);
            g_ids[0] = 0;
            g_move = 0;
            say_z("{\"type\":\"ui.screen.close\"}");
            snack(n == 1 ? "Moved." : "Moved them.");
            show_list();
            return;
        }
        if (g_move && g_sel[0]) {
            move_to(g_sel, id);
            g_move = 0;
            say_z("{\"type\":\"ui.screen.close\"}");
            snack("Moved.");
            show_list();
            return;
        }
        cpy(g_folder, id, sizeof g_folder);
        say_z("{\"type\":\"ui.screen.close\"}");
        show_list();
        return;
    }
    if (eq(cmd, "go_folder")) {
        field(g_msg, "menu_id", id, sizeof id);
        if (!id[0]) return;
        cpy(g_folder, id, sizeof g_folder);
        g_query[0] = 0;
        say_z("{\"type\":\"ui.field.set\",\"field\":\"mails_query\",\"value\":\"\"}");
        if (g_screen != SC_LIST) say_z("{\"type\":\"ui.screen.close\"}");
        g_move = 0;
        show_list();
        return;
    }
    if (eq(cmd, "f_delete_here")) {
        field(g_msg, "menu_id", id, sizeof id);
        delete_folder(id);
        show_list();
        return;
    }
    if (eq(cmd, "mails_search")) {
        field(g_msg, "mails_query", g_query, sizeof g_query);
        draw_list();
        if (hal_ui_attached()) draw_menu();
        return;
    }
    if (strncmp(cmd, "sel_", 4) == 0) { picked(cmd); return; }
    if (eq(cmd, "f_delete")) {
        field(g_msg, "folders_id", id, sizeof id);
        delete_folder(id);
        return;
    }
    if (eq(cmd, "f_new")) {
        g_screen = SC_NEWFOLDER;
        open_screen("New folder", "New folder");
        set_field("f_name", "");
        return;
    }
    if (eq(cmd, "f_create")) { create_folder(); return; }

    if (!g_sel[0]) return;
    if (eq(cmd, "m_reply")) { reply(); return; }
    if (eq(cmd, "m_forward")) { forward(); return; }
    if (eq(cmd, "m_move")) { open_folders(1); return; }
    if (eq(cmd, "m_download")) { download(); return; }
    if (eq(cmd, "m_att")) {
        field(g_msg, "letter_id", id, sizeof id);
        open_attachment(atoi(id));
        return;
    }
    if (eq(cmd, "m_delete") || eq(cmd, "m_spam") || eq(cmd, "m_unread")) {
        sb_t folder = {0};
        column(g_sel, "folder", &folder);
        if (eq(cmd, "m_unread")) {
            set_one("UPDATE mail SET unread = 1 WHERE id = ?", g_sel);
        } else if (eq(cmd, "m_spam")) {
            move_to(g_sel, "spam");
            snack("Moved to Spam.");
        } else if (eq(sb_str(&folder), "trash")) {
            set_one("DELETE FROM mail WHERE id = ?", g_sel);
            snack("Deleted.");
        } else {
            move_to(g_sel, "trash");
            snack("Moved to Trash.");
        }
        sb_free(&folder);
        say_z("{\"type\":\"ui.screen.close\"}");
        show_list();
        return;
    }
}

/* ── lifecycle ─────────────────────────────────────────────────────── */

void module_init(void)
{
    db_init();
    if (in_terminal()) marks_load();
    static const char t[] = "xprs.message";
    hal_event_subscribe(t, sizeof t - 1);
    show_list();
    if (hal_ui_attached()) {
        watch(1);
        take_unsent();
        take_sending();
        check_mail();
    }
    auto_next();
}

void module_tick(void) {}

void module_destroy(void) { watch(0); }

uint32_t module_tick_interval_ms(void) { return 0; }

void module_handle_event(void)
{
    static char topic[48];
    for (int guard = 0; guard < 64 && hal_event_available(); guard++) {
        memset(topic, 0, sizeof topic);
        uint32_t n = hal_event_recv(topic, sizeof topic - 1, g_msg, sizeof g_msg - 1);
        if (n == 0) break;
        g_msg[n] = 0;
        if (eq(topic, "xprs.message")) take_row(g_msg, (size_t)n);
        else if (eq(topic, "core.email")) on_email_event();
    }
    while (hal_msg_available()) {
        uint32_t n = hal_msg_recv(g_msg, sizeof g_msg - 1);
        if (n == 0) break;
        g_msg[n] = 0;
        on_command();
    }
}
