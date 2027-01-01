/* The Torrents wapp in a terminal (apps/wapps.md 6.1): included by main.c, whose
 * strings, JSON and requests it uses. On a phone this file does nothing.
 *
 * The wapp's own folder is the list of torrents, one line each, the newest at
 * the bottom; each is a folder, gone into by its number, and what is in it is
 * listed the same way. A torrent that is not here is looked into by its address
 * or by its number in what was found, and nothing of it is loaded by that.
 *
 * Everything is asked of the core (hal_collections, the requests of a terminal:
 * core torrent_desk_io.dart). An answer that takes its time comes as an event;
 * the terminal waits for it (cli_wait, cli_over), and Ctrl-C ends the wait. */

#include "../sdk/wapp_cli.h"

static char t_rows[131072];       /* the torrents here (op rows) */
static char t_level[262144];      /* one folder of one torrent (op level) */
static char t_level_id[12], t_level_path[512];
static char t_found[65536];       /* what a search found */
static char t_ans[262144];        /* an answer */
static int t_numbers_found;       /* the numbers mean what was found, not the list */
static char t_id[12], t_path[512], t_name[96];   /* where the person is */
/* The first name of a way, and the torrent it was: a number means what the list
 * said when it was gone into, though the list has changed since. */
static char t_was[600], t_was_id[12], t_was_path[512];
static char t_here[600];          /* the way to where the person is, as typed */
static int t_cols = 80, t_colors, t_most;
static int t_waits;               /* the terminal waits for us */
static char t_tag[16];            /* the answer that is waited for */
static int t_then;                /* what is done with it */
static cli_t t_cmd;               /* the command being run */
static int t_next;                /* it answers a question of ours */
static char t_job[12];            /* our own torrent whose folder is being read */
static char t_added[300];         /* what was put into it, when it is that */
static char t_get[1100];          /* a get that waits for the folder to be chosen */
static int t_why;                 /* which command that is: W_GET ... */
enum { W_GET, W_PLAY, W_HOST, W_ALLOW };
static char t_device[16];         /* another computer that is asked to keep one */
static char t_to[1024];           /* the folder being chosen */
static char t_target[12], t_target_name[420];
static char t_looked[12], t_looked_name[96];  /* one that is not in the list, by its address */

enum { T_NONE, T_WALK, T_RERUN, T_FIND, T_LOOK_GET, T_FETCH, T_PLACE_GET, T_PLACE, T_MOVE, T_WHOLE_ON,
       T_WHOLE_OFF, T_DROP, T_GIVE, T_ADDRESS, T_GIVEN, T_COPIES, T_ADD, T_PRIVACY, T_INVITE, T_OPEN,
       T_PLAY, T_ELSE_ON, T_ELSE_OFF, T_SEND, T_TAKE, T_CHANGE, T_HISTORY, T_UNDO_WHICH, T_TEAM, T_REQS, T_NAMED, T_SENDING, T_STOPPED, T_PACK, T_UNPACK, T_EXPORT, T_IMPORT, T_ROOM, T_SENT };
/* The torrent files are read for now, to add or send them; what a change did to
 * it; its history and requests as they were shown last, for their numbers. */
static char t_offer[12], t_first[60], t_did[160], t_past_of[12], t_reqs_of[12];
static int t_undo;

/* ── lines ─────────────────────────────────────────────────────────────── */

static char l_text[1200], l_ink[1200];
static unsigned l_n;              /* characters so far */
static void l_begin(void) { l_text[0] = 0; l_ink[0] = 0; l_n = 0; }
static unsigned u_len(const char *s)
{
    unsigned n = 0;
    for (; *s; s++) if (((unsigned char)*s & 0xC0) != 0x80) n++;
    return n;
}
/* [s] in [width] columns (0: as wide as it is), at the right when [right], cut
 * with ".." when it is longer, in the colour [ink] (two hex digits). */
static void l_put(const char *s, unsigned width, int right, const char *ink)
{
    unsigned n = u_len(s), shown = n, i;
    if (width && n > width) shown = width > 2 ? width - 2 : width;
    if (width && right) for (i = shown + (n > shown ? 2 : 0); i < width; i++) { b_cat(l_text, " ", sizeof l_text); b_cat(l_ink, "00", sizeof l_ink); }
    unsigned at = b_len(l_text), k = 0;
    for (; *s && at + 4 < sizeof l_text; s++) {
        if (((unsigned char)*s & 0xC0) != 0x80 && k++ == shown) break;
        l_text[at++] = *s;
    }
    l_text[at] = 0;
    for (i = 0; i < shown; i++) b_cat(l_ink, ink, sizeof l_ink);
    if (n > shown) { b_cat(l_text, "..", sizeof l_text); b_cat(l_ink, "f8f8", sizeof l_ink); shown += 2; }
    if (width && !right) for (i = shown; i < width; i++) { b_cat(l_text, " ", sizeof l_text); b_cat(l_ink, "00", sizeof l_ink); }
    l_n += width ? width : shown;
}
static void l_end(void)
{
    unsigned n = b_len(l_text);
    /* No spaces at the end: a narrow terminal would begin a new row for them. */
    while (n && l_text[n - 1] == ' ') { l_text[--n] = 0; l_ink[b_len(l_ink) - 2] = 0; }
    cli_print_ink(l_text, l_ink);
}
static void t_num(char *d, unsigned v, unsigned cap) { d[0] = 0; b_num(d, v, cap); }
static void place_name(const char *text)
{
    static char m[300];
    b_cpy(m, "{\"type\":\"cli.at\",\"text\":\"", sizeof m);
    b_jesc(m, text, sizeof m);
    b_cat(m, "\"}", sizeof m);
    say(m);
}

/* ── asking ────────────────────────────────────────────────────────────── */

static void t_ask(int then, const char *op, const char *const *kv, int n, const char *say_so)
{
    ask_kv(t_tag, op, kv, n);
    if (!t_tag[0]) { cli_bad("This did not work. Please try again."); return; }
    t_then = then;
    if (!t_waits) {
        t_waits = 1;
        cli_wait(say_so);
    } else if (say_so[0]) {
        cli_print(say_so);
    }
}
static void t_over(void)
{
    if (!t_waits) return;
    t_waits = 0;
    cli_over();
}
/* At once: the answer in [buf]. */
static int t_now(const char *op, const char *const *kv, int n, char *buf, unsigned cap)
{
    char req[1400] = "{\"op\":\"";
    b_cat(req, op, sizeof req);
    for (int i = 0; i < n; i++) {
        b_cat(req, "\",\"", sizeof req);
        b_cat(req, kv[2 * i], sizeof req);
        b_cat(req, "\":\"", sizeof req);
        b_jesc(req, kv[2 * i + 1], sizeof req);
    }
    b_cat(req, "\"}", sizeof req);
    int r = hal_collections(req, b_len(req), buf, cap - 1);
    buf[r > 0 ? r : 0] = 0;
    return r > 0;
}
/* On a station torrents are only looked at; what is downloaded goes to the
 * computer of the person. */
static int o_yes(const char *p, const char *k);
static int t_only_looks(void)
{
    char can[64];
    return t_now("caps", 0, 0, can, sizeof can) && !o_yes(can, "write");
}
static void t_load(void) { t_now("rows", 0, 0, t_rows, sizeof t_rows); }

/* ── the torrents here ─────────────────────────────────────────────────── */

static int is_digits(const char *s) { if (!*s) return 0; for (; *s; s++) if (*s < '0' || *s > '9') return 0; return 1; }
static int is_x6(const char *s) { return (s[0] == 'X' || s[0] == 'x') && s[1] == '6' && b_len(s) >= 6; }
static int has_name(const char *s, const char *words)
{
    if (!*words) return 0;
    for (; *s; s++) {
        unsigned k = 0;
        for (; words[k]; k++) {
            char a = s[k], b = words[k];
            if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
            if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
            if (a != b) break;
        }
        if (!words[k]) return 1;
    }
    return 0;
}
static const char *nth(const char *arr, unsigned n)
{
    const char *p = a_first(arr);
    while (p && n--) p = a_next(p);
    return p;
}
static const char *row_of(const char *id)
{
    char i[12];
    for (const char *p = a_first(t_rows); p; p = a_next(p))
        if (o_get(p, "id", i, sizeof i) && b_eq(i, id)) return p;
    return 0;
}
static unsigned long long o_num(const char *p, const char *k) { char v[24]; o_get(p, k, v, sizeof v); return b_atoll(v); }
static int o_yes(const char *p, const char *k) { char v[8]; o_get(p, k, v, sizeof v); return b_eq(v, "true"); }

static void percent(char *d, unsigned long long have, unsigned long long of, unsigned cap)
{
    unsigned long long p = of ? have * 100 / of : 100;
    if (p >= 100 && have < of) p = 99;
    d[0] = 0;
    b_num(d, (unsigned)p, cap);
    b_cat(d, "%", cap);
}
static void count_files(char *d, unsigned long long n, unsigned cap)
{
    d[0] = 0;
    b_num64(d, n, cap);
    b_cat(d, n == 1 ? " file" : " files", cap);
}

/* A phone held upright: a name needs the room more than whole words do. */
static int narrow(void) { return t_cols < 64; }

/* What is said of the torrent [p], and its colour. */
static const char *state_text(const char *p, char *d, unsigned cap)
{
    char s[16], t[200];
    unsigned long long have = o_num(p, "have"), size = o_num(p, "size"), speed = o_num(p, "speed");
    const char *ink = "00";
    d[0] = 0;
    o_get(p, "state", s, sizeof s);
    if (b_eq(s, "reading")) {
        b_cpy(d, "reading ", cap);
        b_num64(d, o_num(p, "done"), cap);
        b_cat(d, " of ", cap);
        b_num64(d, o_num(p, "of"), cap);
        ink = "0b";
    } else if (b_eq(s, "own")) {
        b_cpy(d, "yours", cap);
        ink = "0a";
    } else if (o_get(p, "for", t, sizeof t)) {
        b_cpy(d, narrow() ? "for " : "kept for ", cap);
        b_cat(d, t, cap);
        return "0a";
    } else if (o_get(p, "list", t, sizeof t)) {
        b_cpy(d, narrow() ? "looking" : "looking for its list", cap);
        ink = "0b";
    } else if (b_eq(s, "whole")) {
        b_cpy(d, "whole", cap);
        ink = "0a";
    } else if (b_eq(s, "part") && narrow()) {
        percent(d, have, o_num(p, "bytes"), cap);
        ink = "0a";
    } else if (b_eq(s, "part")) {
        b_num64(d, o_num(p, "done"), cap);
        b_cat(d, " of ", cap);
        count_files(t, o_num(p, "files"), sizeof t);
        b_cat(d, t, cap);
        ink = "0a";
    } else if (b_eq(s, "checking")) {
        b_cpy(d, "checking", cap);
        ink = "0b";
    } else if (b_eq(s, "loading")) {
        percent(d, have, size, cap);
        if (speed) { b_cat(d, "  ", cap); t[0] = 0; b_size(t, speed, sizeof t); b_cat(d, t, cap); b_cat(d, "/s", cap); }
        ink = "0e";
    } else if (b_eq(s, "finding")) {
        percent(d, have, size, cap);
        b_cat(d, narrow() ? "  waits" : "  finding sources", cap);
        ink = "0b";
    } else if (b_eq(s, "paused")) {
        percent(t, have, size, sizeof t);
        b_cpy(d, narrow() ? "paused " : "paused at ", cap);
        b_cat(d, t, cap);
        ink = "f8";
    } else if (b_eq(s, "failed") && narrow()) {
        b_cpy(d, "stopped", cap);
        ink = "09";
    } else if (b_eq(s, "failed")) {
        o_get(p, "error", t, sizeof t);
        b_cpy(d, "stopped, ", cap);
        b_cat(d, t[0] ? t : "disk error", cap);
        ink = "09";
    } else {
        b_cpy(d, "not loaded", cap);
        ink = "f8";
    }
    if (o_yes(p, "shared") && !(narrow() && b_eq(s, "loading"))) b_cat(d, ", shared", cap);
    return ink;
}

/* One line: number, name, size, what is said of it. [wide]: the widest of the
 * last ones. */
static unsigned t_widest;         /* of the names that are shown */
static void line_of(unsigned number, const char *name, int dir, unsigned long long bytes, const char *state,
                    const char *ink, unsigned wide)
{
    char n[12], size[24] = "", nm[300];
    unsigned room = t_cols > (int)(16 + wide + 8) ? (unsigned)t_cols - 16 - wide : 8;
    if (t_widest && room > t_widest + 1) room = t_widest + 1;
    t_num(n, number, sizeof n);
    if (bytes || !dir || state[0]) b_size(size, bytes, sizeof size);
    b_cpy(nm, name, sizeof nm);
    if (dir) b_cat(nm, "/", sizeof nm);
    l_begin();
    l_put(n, 3, 1, "0b");
    l_put("  ", 2, 0, "00");
    l_put(nm, room, 0, dir ? "0c" : "00");
    l_put(size, 9, 1, "f8");
    if (state[0]) { l_put("  ", 2, 0, "00"); l_put(state, 0, 0, ink); }
    l_end();
}

static void draw_top(void)
{
    char st[240], nm[96];
    unsigned n = 0, wide = 0, i = 0;
    t_load();
    t_widest = 0;
    t_numbers_found = 0;
    t_id[0] = t_path[0] = t_was[0] = t_here[0] = 0;
    for (const char *p = a_first(t_rows); p; p = a_next(p), n++) {
        state_text(p, st, sizeof st);
        unsigned l = u_len(st);
        if (l > wide) wide = l < 26 ? l : 26;
        o_get(p, "name", nm, sizeof nm);
        if (u_len(nm) > t_widest) t_widest = u_len(nm);
    }
    if (!n) {
        if (t_only_looks())
            cli_print("find WORDS looks for torrents, cd 1 looks into the first one found. To download, type xprs torrents on your own computer.");
        else
            cli_print("There are no torrents here yet. find WORDS looks for some, share FOLDER gives one of yours to others.");
        return;
    }
    unsigned from = t_most ? (n > (unsigned)t_most ? n - (unsigned)t_most : 0) : n > 40 ? n - 40 : 0;
    if (from) {
        char m[80];
        t_num(m, from, sizeof m);
        b_cat(m, " older ones. ls -", sizeof m);
        b_num(m, n, sizeof m);
        b_cat(m, " shows all.", sizeof m);
        cli_print(m);
    }
    for (const char *p = a_first(t_rows); p; p = a_next(p), i++) {
        if (i < from) continue;
        const char *ink = state_text(p, st, sizeof st);
        o_get(p, "name", nm, sizeof nm);
        line_of(i + 1, nm, 1, o_num(p, "bytes"), st, ink, wide);
    }
}

/* ── one folder of a torrent ───────────────────────────────────────────── */

static int level_is(const char *id, const char *path) { return b_eq(t_level_id, id) && b_eq(t_level_path, path); }

/* Entry [i] of the level: folders first, then files. */
static const char *e_at;
static const char *entry(unsigned i, int *dir)
{
    /* Asked for one after another: it goes on from the last one. From the start each
     * time, a folder of 120 files used up what a module may compute. */
    const char *at = e_at;
    static unsigned was;
    static int was_dir;
    static char of_id[12], of_path[512];
    if (!at || i < was || !t_level[0] || !b_eq(of_id, t_level_id) || !b_eq(of_path, t_level_path) || at < t_level || at >= t_level + sizeof t_level || *at != '{') {
        at = a_first(o_arr(t_level, "folders"));
        was = 0;
        was_dir = 1;
        if (!at) { at = a_first(o_arr(t_level, "files")); was_dir = 0; }
        b_cpy(of_id, t_level_id, sizeof of_id);
        b_cpy(of_path, t_level_path, sizeof of_path);
    }
    while (at && was < i) {
        const char *n = a_next(at);
        if (!n && was_dir) { n = a_first(o_arr(t_level, "files")); was_dir = 0; }
        at = n;
        was++;
    }
    if (at) *dir = was_dir;
    return e_at = at;
}
/* The level was read anew: nothing of the old one is gone on from. */
static void level_new(void) { e_at = 0; }
static int word(const char **s, char *out, unsigned cap);
/* A name a person or a script put in quotes, without them. */
static const char *bare(const char *what)
{
    static char b[2][600];
    static int k;
    const char *s = what;
    if (*what != '\'' && *what != '"') return what;
    k ^= 1;
    word(&s, b[k], sizeof b[k]);
    while (*s == ' ') s++;
    return *s ? what : b[k];
}
/* The entry a person means with [what]: its number, its name, or words of it. */
static const char *entry_of(const char *what, int *dir)
{
    char nm[300];
    what = bare(what);
    if (is_digits(what) && b_len(what) < 7) { unsigned n = b_atoi(what); return n ? entry(n - 1, dir) : 0; }
    for (int pass = 0; pass < 3; pass++)
        for (unsigned i = 0;; i++) {
            const char *p = entry(i, dir);
            if (!p) break;
            o_get(p, "name", nm, sizeof nm);
            if (pass == 0 ? b_eq(nm, what) : pass == 1 ? has_name(nm, what) && b_len(nm) == b_len(what) : has_name(nm, what)) return p;
        }
    return 0;
}
static const char *entry_state(const char *p, int dir, char *d, unsigned cap)
{
    char v[300], s[16];
    d[0] = 0;
    if (dir) {
        unsigned long long have = o_num(p, "have"), of = o_num(p, "bytes");
        if (!have) return "00";
        if (have >= of) { b_cpy(d, "whole", cap); return "0a"; }
        percent(d, have, of, cap);
        return "0e";
    }
    const char *dl = wapp_ai__get(p, j_end(p), "dl");
    if (!dl || *dl != '{') return "00";
    o_get(dl, "state", s, sizeof s);
    o_get(dl, "percent", v, sizeof v);
    if (b_eq(s, "done")) { b_cpy(d, "whole", cap); return "0a"; }
    if (b_eq(s, "paused")) { b_cpy(d, "paused at ", cap); b_cat(d, v, cap); b_cat(d, "%", cap); return "f8"; }
    if (b_eq(s, "failed")) { b_cpy(d, "stopped", cap); return "09"; }
    if (b_eq(s, "checking")) { b_cpy(d, "checking", cap); return "0b"; }
    b_cpy(d, v, cap);
    b_cat(d, "%", cap);
    return "0e";
}
static void draw_level(void)
{
    char st[60], nm[300];
    unsigned n = 0, wide = 0;
    int dir;
    const char *p;
    t_widest = 0;
    t_numbers_found = 0;
    for (; (p = entry(n, &dir)); n++) {
        entry_state(p, dir, st, sizeof st);
        unsigned l = u_len(st);
        if (l > wide) wide = l;
        o_get(p, "name", nm, sizeof nm);
        if (u_len(nm) > t_widest) t_widest = u_len(nm);
    }
    if (!n) { cli_print("There is nothing in this folder."); return; }
    for (unsigned i = 0; i < n; i++) {
        p = entry(i, &dir);
        const char *ink = entry_state(p, dir, st, sizeof st);
        o_get(p, "name", nm, sizeof nm);
        line_of(i + 1, nm, dir, o_num(p, dir ? "bytes" : "size"), st, ink, wide);
    }
    if (o_yes(t_level, "more")) cli_print("There is more here than can be shown. get loads all of it.");
}

/* ── a way a person typed ──────────────────────────────────────────────── */

/* `2/1/Films`: where it leads is found step by step, since a number stands for a
 * line in the folder before it, and each folder is asked for. */
static char w_typed[600], w_id[12], w_path[512];
static unsigned w_at;
static int w_for;                 /* 0: which names are there, 1: draw it */
static int w_fresh;               /* the folder it ends in is read anew */

static void walk_end(int found)
{
    char nm[300], st[60];
    int dir;
    const char *p;
    if (w_for == 0) {
        if (!found) cli_ls_none();
        else if (!w_id[0]) {
            cli_ls_begin();
            t_load();
            for (p = a_first(t_rows); p; p = a_next(p)) {
                o_get(p, "name", nm, sizeof nm);
                state_text(p, st, sizeof st);
                cli_ls_row(nm, 1, "torrent", "", st, 0);
            }
            cli_ls_end();
        } else {
            cli_ls_begin();
            for (unsigned i = 0; (p = entry(i, &dir)); i++) {
                char size[24] = "";
                b_size(size, o_num(p, dir ? "bytes" : "size"), sizeof size);
                o_get(p, "name", nm, sizeof nm);
                cli_ls_row(nm, dir, dir ? "folder" : "file", "", size, 0);
            }
            cli_ls_end();
        }
        return;
    }
    if (!found) { cli_bad("This is not here any more. Type cd / to see the list."); return; }
    if (!w_id[0]) { place_name(""); draw_top(); return; }
    b_cpy(t_id, w_id, sizeof t_id);
    b_cpy(t_path, w_path, sizeof t_path);
    b_cpy(t_here, w_typed, sizeof t_here);
    t_load();
    p = row_of(t_id);
    if (p) o_get(p, "name", t_name, sizeof t_name);
    else b_cpy(t_name, b_eq(t_looked, t_id) ? t_looked_name : t_id, sizeof t_name);
    const char *last = t_path;
    for (const char *q = t_path; *q; q++) if (*q == '/') last = q + 1;
    place_name(*last ? last : t_name);
    draw_level();
}

/* 1: the level of [id] at [path] is in t_level; 0: it was asked for. */
static int level_here(const char *id, const char *path, int fresh)
{
    if (!fresh && level_is(id, path)) return 1;
    const char *kv[4] = {"id", id, "path", path};
    t_ask(T_WALK, "level", kv, 2, "");
    b_cpy(t_level_id, id, sizeof t_level_id);
    b_cpy(t_level_path, path, sizeof t_level_path);
    t_level[0] = 0;
    return 0;
}

/* What was typed up to here is this torrent, from now on. */
static void walk_is(void)
{
    b_cpy(t_was, w_typed, w_at + 1 < sizeof t_was ? w_at + 1 : sizeof t_was);
    b_cpy(t_was_id, w_id, sizeof t_was_id);
    b_cpy(t_was_path, w_path, sizeof t_was_path);
}

static void walk(void)
{
    char part[300];
    for (;;) {
        while (w_typed[w_at] == '/') w_at++;
        if (!w_typed[w_at]) {
            if (w_id[0] && !level_here(w_id, w_path, w_fresh)) { w_fresh = 0; return; }
            walk_end(1);
            t_over();
            return;
        }
        unsigned n = 0;
        while (w_typed[w_at + n] && w_typed[w_at + n] != '/') n++;
        if (n >= sizeof part) n = sizeof part - 1;
        for (unsigned i = 0; i < n; i++) part[i] = w_typed[w_at + i];
        part[n] = 0;
        if (!w_id[0]) {
            const char *p = 0;
            t_load();
            if (is_x6(part) || (t_numbers_found && is_digits(part))) {
                char ref[600];
                /* An address with its place in it is one thing: the rest of the way. */
                if (is_x6(part)) b_cpy(ref, w_typed + w_at, sizeof ref);
                else {
                    const char *f = nth(o_arr(t_found, "rows"), b_atoi(part) - 1);
                    if (!f || !b_atoi(part)) { walk_end(0); t_over(); return; }
                    o_get(f, "address", ref, sizeof ref);
                }
                const char *kv[2] = {"ref", ref};
                t_ask(T_WALK, "look", kv, 1, "Looking for it");
                w_at = is_x6(part) ? b_len(w_typed) : w_at + n;
                return;
            }
            if (is_digits(part)) p = b_atoi(part) ? nth(t_rows, b_atoi(part) - 1) : 0;
            for (int pass = 0; !p && pass < 2; pass++)
                for (const char *q = a_first(t_rows); q && !p; q = a_next(q)) {
                    char nm[96];
                    o_get(q, "name", nm, sizeof nm);
                    if (pass ? has_name(nm, part) : b_eq(nm, part)) p = q;
                }
            if (!p) { walk_end(0); t_over(); return; }
            o_get(p, "id", w_id, sizeof w_id);
            w_at += n;
            walk_is();
            continue;
        }
        if (!level_here(w_id, w_path, 0)) return;
        int dir;
        char nm[300];
        const char *p = entry_of(part, &dir);
        if (!p || !dir) { walk_end(0); t_over(); return; }
        o_get(p, "name", nm, sizeof nm);
        if (w_path[0]) b_cat(w_path, "/", sizeof w_path);
        b_cat(w_path, nm, sizeof w_path);
        w_at += n;
    }
}
static void walk_to(const char *typed, int draw)
{
    b_cpy(w_typed, typed, sizeof w_typed);
    w_at = 0;
    w_id[0] = w_path[0] = 0;
    unsigned n = b_len(t_was);
    if (n && b_starts(w_typed, t_was) && (!w_typed[n] || w_typed[n] == '/')) {
        b_cpy(w_id, t_was_id, sizeof w_id);
        b_cpy(w_path, t_was_path, sizeof w_path);
        w_at = n;
    }
    w_for = draw;
    w_fresh = draw;
    walk();
}

/* ── commands ──────────────────────────────────────────────────────────── */

/* The next word of [*s], quotes taken off, into [out]; 0 when there is none. */
static int word(const char **s, char *out, unsigned cap)
{
    unsigned o = 0;
    char q = 0;
    while (**s == ' ') (*s)++;
    if (!**s) { out[0] = 0; return 0; }
    for (; **s && (q || **s != ' '); (*s)++) {
        char c = **s;
        if (q) { if (c == q) { q = 0; continue; } }
        else if (c == '\'' || c == '"') { q = c; continue; }
        else if (c == '\\' && (*s)[1]) c = *++(*s);
        if (o + 1 < cap) out[o++] = c;
    }
    out[o] = 0;
    return 1;
}

/* Which torrent [what] is, into t_target: its number, its name or its address in
 * the list; nothing: the one they are in. 0: said why not. */
static int target(const char *what)
{
    const char *p = 0;
    char nm[96], id[12];
    what = bare(what);
    /* In a torrent the numbers on the screen are its files. */
    if (t_id[0] && is_digits(what)) {
        cli_bad("Here the numbers are files. Without a number this is about the torrent you are in, cd / shows all of them.");
        return 0;
    }
    t_load();
    if (!what[0]) {
        if (!t_id[0]) { cli_bad("Which torrent? Type its number, or go into it first with cd."); return 0; }
        p = row_of(t_id);
        b_cpy(t_target, t_id, sizeof t_target);
        b_cpy(t_target_name, t_name, sizeof t_target_name);
        if (p) return 1;
        cli_bad("This torrent is not in your list. get loads it.");
        return 0;
    }
    if (is_digits(what)) p = b_atoi(what) && !t_numbers_found ? nth(t_rows, b_atoi(what) - 1) : 0;
    else for (int pass = 0; !p && pass < 3; pass++)
        for (const char *q = a_first(t_rows); q && !p; q = a_next(q)) {
            o_get(q, "name", nm, sizeof nm);
            o_get(q, "id", id, sizeof id);
            if (pass == 0 ? b_eq(nm, what) || (is_x6(what) && has_name(what, id)) : pass == 1 && has_name(nm, what)) p = q;
        }
    if (!p) { cli_bad("There is no such torrent in your list. Type ls to see it."); return 0; }
    o_get(p, "id", t_target, sizeof t_target);
    o_get(p, "name", t_target_name, sizeof t_target_name);
    return 1;
}
static void said(const char *before, const char *after)
{
    static char m[560];
    b_cpy(m, before, sizeof m);
    b_cat(m, t_target_name, sizeof m);
    b_cat(m, after, sizeof m);
    cli_print(m);
}

static void fetch(const char *id, const char *path, const char *to)
{
    const char *kv[6] = {"id", id, "path", path, "to", to};
    t_ask(T_FETCH, "fetch", kv, 3, "");
}

/* What [what] is in the torrent they are in, as a path; "" is the folder itself.
 * 0: said why not, or asked first (the command runs again then). */
static int path_here(const char *what, char *path, unsigned cap)
{
    int dir;
    char nm[300];
    b_cpy(path, t_path, cap);
    if (!what[0]) return 1;
    if (!level_is(t_id, t_path)) { level_here(t_id, t_path, 0); t_then = T_RERUN; return 0; }
    const char *p = entry_of(what, &dir);
    if (!p) { cli_bad("There is no such file or folder here. Type ls to see it."); return 0; }
    o_get(p, "name", nm, sizeof nm);
    if (path[0]) b_cat(path, "/", cap);
    b_cat(path, nm, cap);
    return 1;
}
/* What is said about it: "Boats of Pier songs", or the torrent alone. */
static void name_here(const char *path, const char *torrent)
{
    const char *last = path;
    for (const char *c = path; *c; c++) if (*c == '/') last = c + 1;
    t_target_name[0] = 0;
    if (path[0]) {
        b_cpy(t_target_name, last, 300);
        b_cat(t_target_name, " of ", sizeof t_target_name);
    }
    b_cat(t_target_name, torrent, sizeof t_target_name);
}

/* get [2 | NAME | ADDRESS] [--to DIR] */
static void do_get(const char *args)
{
    static char what[700], to[1024], w[1024];
    const char *s = args;
    what[0] = to[0] = 0;
    while (word(&s, w, sizeof w)) {
        if (b_eq(w, "--to") || b_eq(w, "-o")) {
            if (!word(&s, to, sizeof to)) { cli_bad("--to takes a folder."); return; }
        } else {
            if (what[0]) b_cat(what, " ", sizeof what);
            b_cat(what, w, sizeof what);
        }
    }
    if (!what[0] && !t_id[0]) { cli_bad("What shall be loaded? Type its number, or an address that begins with X6."); return; }
    /* Nobody is asked for a folder for what is not there. */
    if (!is_x6(what) && !t_id[0] && !(t_numbers_found && is_digits(what)) && !target(what)) return;
    /* Where to, asked once in a life. */
    if (!to[0] && !t_get[0]) {
        b_cpy(t_get, args, sizeof t_get);
        if (!t_get[0]) b_cpy(t_get, " ", sizeof t_get);
        t_why = W_GET;
        t_ask(T_PLACE_GET, "place", 0, 0, "");
        return;
    }
    t_get[0] = 0;
    b_cpy(t_to, to, sizeof t_to);
    if (is_x6(what) || (t_numbers_found && is_digits(what))) {
        static char ref[700];
        b_cpy(ref, what, sizeof ref);
        if (!is_x6(what)) {
            const char *f = b_atoi(what) ? nth(o_arr(t_found, "rows"), b_atoi(what) - 1) : 0;
            if (!f) { cli_bad("There is no such number in what was found."); return; }
            o_get(f, "address", ref, sizeof ref);
        }
        const char *kv[2] = {"ref", ref};
        t_ask(T_LOOK_GET, "look", kv, 1, "Looking for it");
        return;
    }
    if (t_id[0]) {
        static char path[900];
        if (!path_here(what, path, sizeof path)) return;
        b_cpy(t_target, t_id, sizeof t_target);
        name_here(path, t_name);
        fetch(t_id, path, to);
        return;
    }
    if (target(what)) fetch(t_target, "", to);
}

static void hold_one(const char *id, const char *path, int on, unsigned *n)
{
    const char *kv[6] = {"id", id, "path", path, "on", on ? "true" : "false"};
    if (t_now("hold", kv, 3, t_ans, sizeof t_ans)) *n += (unsigned)o_num(t_ans, "files");
}
static void do_hold(const char *args, int on)
{
    unsigned n = 0;
    char id[12], m[200];
    if (b_eq(args, "all") || (!args[0] && !t_id[0])) {
        t_load();
        for (const char *p = a_first(t_rows); p; p = a_next(p)) if (o_get(p, "id", id, sizeof id)) hold_one(id, "", on, &n);
        b_cpy(t_target_name, "all torrents", sizeof t_target_name);
    } else if (t_id[0]) {
        static char path[900];
        if (!path_here(args, path, sizeof path)) return;
        name_here(path, t_name);
        hold_one(t_id, path, on, &n);
    } else {
        if (!target(args)) return;
        hold_one(t_target, "", on, &n);
    }
    if (!n) { said(on ? "Nothing is on its way in " : "Nothing is paused in ", "."); return; }
    b_cpy(m, on ? "Paused " : "Going on with ", sizeof m);
    char c[40];
    count_files(c, n, sizeof c);
    b_cat(m, c, sizeof m);
    b_cat(m, " of ", sizeof m);
    said(m, ".");
}

/* The last word of [args] when it is one of [a], [b], [c]; the rest stays in [what]. */
static int last_word(const char *args, char *what, unsigned cap, char *out, unsigned oc)
{
    unsigned n = b_len(args);
    b_cpy(what, args, cap);
    while (n && what[n - 1] == ' ') what[--n] = 0;
    unsigned at = n;
    while (at && what[at - 1] != ' ') at--;
    b_cpy(out, what + at, oc);
    while (at && what[at - 1] == ' ') at--;
    what[at] = 0;
    return out[0] != 0;
}
static int own_target(const char *what);
static void capitals(char *s);
/* X3ABCD and the like: a device, not a number or on and off. */
static int is_device(const char *s) { return (s[0] == 'X' || s[0] == 'x') && s[1] == '3' && b_len(s) >= 6 && b_len(s) <= 12; }
static void do_keep(const char *args)
{
    static char line[300];
    char what[200], w[16];
    last_word(args, what, sizeof what, w, sizeof w);
    if (is_device(w)) {
        /* keep 2 on X3ABCD: another computer, whose owner gives room for it */
        char device[16];
        b_cpy(device, w, sizeof device);
        for (char *q = device; *q; q++) if (*q >= 'a' && *q <= 'z') *q = (char)(*q - 32);
        b_cpy(line, what, sizeof line);
        last_word(line, what, sizeof what, w, sizeof w);
        if (!b_eq(w, "on") && !b_eq(w, "off")) { cli_bad("Type keep on X3ABCD, or keep off X3ABCD."); return; }
        if (!own_target(what)) return;
        b_cpy(t_device, device, sizeof t_device);
        const char *dk[6] = {"id", t_target, "device", device, "on", b_eq(w, "on") ? "true" : "false"};
        t_ask(b_eq(w, "on") ? T_ELSE_ON : T_ELSE_OFF, "keep_on", dk, 3, "Asking it");
        return;
    }
    if (!b_eq(w, "on") && !b_eq(w, "off")) { cli_bad("Type keep on, or keep off. In the list: keep 2 on."); return; }
    if (!target(what)) return;
    char role[12];
    o_get(row_of(t_target), "role", role, sizeof role);
    if (b_eq(role, "own")) { cli_print("This torrent is your own: all of it is here, and it is shared."); return; }
    const char *kv[4] = {"id", t_target, "on", b_eq(w, "on") ? "true" : "false"};
    t_ask(b_eq(w, "on") ? T_WHOLE_ON : T_WHOLE_OFF, "whole", kv, 2, "");
}
static void do_updates(const char *args)
{
    char what[200], w[16], mode[12];
    last_word(args, what, sizeof what, w, sizeof w);
    int on = b_eq(w, "on"), tell = b_eq(w, "notify");
    if (!on && !tell) { b_cpy(what, args, sizeof what); }
    if (!target(what)) return;
    const char *p = row_of(t_target);
    o_get(p, "role", mode, sizeof mode);
    if (b_eq(mode, "own")) { cli_print("This torrent is your own. refresh takes in what changed in its folder."); return; }
    if (on || tell) {
        const char *kv[6] = {"id", t_target, "prefix", "", "mode", on ? "any" : "notify"};
        t_now("mode", kv, 3, t_ans, sizeof t_ans);
        said(on ? "New files are loaded by themselves: " : "You are told of new files: ", ".");
        return;
    }
    o_get(p, "mode", mode, sizeof mode);
    said(b_eq(mode, "any") ? "New files are loaded by themselves: " : "You are told of new files: ", ". Change it with updates on, or updates notify.");
}

static void drop(int files)
{
    const char *kv[4] = {"id", t_target, "files", files ? "true" : "false"};
    if (b_eq(t_id, t_target)) t_id[0] = t_path[0] = 0;
    t_ask(T_DROP, "drop", kv, 2, "");
}
static void do_remove(const char *args)
{
    char what[200], w[16], role[12];
    last_word(args, what, sizeof what, w, sizeof w);
    int files = b_eq(w, "files"), list = b_eq(w, "list");
    if (!files && !list) b_cpy(what, args, sizeof what);
    if (!target(what)) return;
    if (files || list) { drop(files); return; }
    static char m[700];
    o_get(row_of(t_target), "role", role, sizeof role);
    int own = b_eq(role, "own");
    b_cpy(m, "{\"type\":\"ui.prompt\",\"id\":\"t_drop\",\"title\":\"", sizeof m);
    b_jesc(m, own ? "Stop sharing " : "Remove ", sizeof m);
    b_jesc(m, t_target_name, sizeof m);
    b_cat(m, "?\"", sizeof m);
    b_cat(m, own ? ",\"body\":\"The folder and its files stay as they are.\",\"confirm\":\"Stop sharing\"}"
                 : ",\"chips\":[{\"value\":\"list\",\"label\":\"Take it off the list, its files stay\"},"
                   "{\"value\":\"files\",\"label\":\"Delete its files too\"}]}", sizeof m);
    say(m);
}

static void ask_place(int then, const char *to, const char *move)
{
    const char *kv[4] = {"to", to, "move", move};
    t_ask(then, "place", kv, move[0] ? 2 : to[0] ? 1 : 0, "");
}
static void do_folder(const char *args)
{
    static char dir[1024];
    const char *s = args;
    /* The rest of the line is the folder, however it is written. */
    word(&s, dir, sizeof dir);
    while (*s == ' ') s++;
    if (*s) b_cpy(dir, args, sizeof dir);
    if (t_next && !dir[0]) b_cpy(dir, t_to, sizeof dir);
    b_cpy(t_to, dir, sizeof t_to);
    ask_place(T_PLACE, dir, "");
}

static void do_find(const char *q)
{
    if (b_len(q) < 2) { cli_bad("What shall be looked for? Type some words, or the name of a picture on this computer."); return; }
    const char *kv[2] = {"q", q};
    t_ask(T_FIND, "find", kv, 1, "Asking the archives");
}
static int draw_hits(const char *arr, unsigned from)
{
    char nm[300], in[96], of[60];
    unsigned i = from, wide = 0;
    t_widest = 0;
    for (const char *p = a_first(arr); p; p = a_next(p)) {
        o_get(p, "path", nm, sizeof nm);
        o_get(p, "name", in, sizeof in);
        if (nm[0]) { unsigned l = u_len(in) + 3; if (l > wide) wide = l < 24 ? l : 24; }
        else if (wide < 11) wide = 11;
        const char *last = nm[0] ? nm : in;
        for (const char *c = nm; *c; c++) if (*c == '/') last = c + 1;
        if (u_len(last) > t_widest) t_widest = u_len(last);
    }
    for (const char *p = a_first(arr); p; p = a_next(p), i++) {
        o_get(p, "path", nm, sizeof nm);
        o_get(p, "name", in, sizeof in);
        if (nm[0]) {
            char w[110] = "in ";
            const char *last = nm;
            for (const char *c = nm; *c; c++) if (*c == '/') last = c + 1;
            b_cat(w, in, sizeof w);
            line_of(i + 1, last, 0, o_num(p, "size"), w, "f8", wide);
        } else {
            of[0] = 0; /* a list nobody has read yet says nothing of its size */
            if (o_num(p, "files")) count_files(of, o_num(p, "files"), sizeof of);
            line_of(i + 1, in, 1, o_num(p, "bytes"), of, "f8", wide);
        }
    }
    return (int)(i - from);
}

/* A folder or a file of this computer: the rest of the line, however it is written. */
static void rest_of(const char *args, char *out, unsigned cap)
{
    const char *s = args;
    word(&s, out, cap);
    while (*s == ' ') s++;
    if (*s) b_cpy(out, args, cap);
}
static void do_share(const char *args)
{
    static char dir[1024], line[1100];
    static const char flag[] = "--private";
    unsigned n = sizeof flag - 1, l = b_len(args);
    int priv = 0;
    b_cpy(line, args, sizeof line);
    if (b_starts(args, flag) && (!args[n] || args[n] == ' ')) {
        priv = 1;
        b_cpy(line, args + n + (args[n] == ' '), sizeof line);
    } else if (l > n && l < sizeof line && b_eq(line + l - n, flag) && line[l - n - 1] == ' ') {
        priv = 1;
        line[l - n - 1] = 0;
    }
    rest_of(line, dir, sizeof dir);
    if (!dir[0]) { cli_bad("Which folder of this computer? Example: share ~/Music"); return; }
    const char *kv[4] = {"folder", dir, "private", priv ? "true" : "false"};
    t_added[0] = 0;
    t_ask(T_GIVE, "give", kv, 2, t_only_looks() ? "" : "Reading the folder");
}

/* A torrent of their own, into t_target. */
static int own_target(const char *what)
{
    char role[12];
    if (!target(what)) return 0;
    o_get(row_of(t_target), "role", role, sizeof role);
    if (b_eq(role, "own")) return 1;
    cli_bad("This works for a torrent of your own.");
    return 0;
}
/* The torrent and the rest: in one of them all of [args] is the rest, in the list
 * its first word says which. */
static int torrent_and_rest(const char *args, char *rest, unsigned cap)
{
    static char what[200];
    what[0] = 0;
    if (!t_id[0]) {
        word(&args, what, sizeof what);
        while (*args == ' ') args++;
        if (!what[0]) { cli_bad("Which torrent? Type its number first, or go into it with cd."); return 0; }
    }
    b_cpy(rest, args, cap);
    return target(what);
}
static int own_and_rest(const char *args, char *rest, unsigned cap)
{
    if (!torrent_and_rest(args, rest, cap)) return 0;
    char role[12] = "";
    o_get(row_of(t_target), "role", role, sizeof role);
    if (b_eq(role, "own")) return 1;
    cli_bad("This works for a torrent of your own.");
    return 0;
}

/* add ~/film.mp4, or in the list: add 2 ~/film.mp4 */
static void do_add(const char *args)
{
    static char rest[1100], from[1024];
    if (!torrent_and_rest(args, rest, sizeof rest)) return;
    rest_of(rest, from, sizeof from);
    if (!from[0]) { cli_bad("Which file or folder of this computer? Example: add ~/film.mp4"); return; }
    const char *kv[6] = {"id", t_target, "from", from, "at", t_id[0] ? t_path : ""};
    t_ask(T_ADD, "add", kv, 3, "Reading it");
}
static void added_text(void)
{
    static char m[400];
    b_cpy(m, t_added, sizeof m);
    b_cat(m, " is in ", sizeof m);
    t_added[0] = 0;
    said(m, " now. It is read from where it is, so leave it there.");
}

/* ── what people send to a torrent ─────────────────────────────────────── */

/* The files were read and are in, or were sent: what the core says of it. */
static void t_offered(void)
{
    static char m[500];
    char of[40], left[16];
    if (!t_offer[0]) return;
    char id[12];
    o_get(g_ev, "added", id, sizeof id);
    if (!b_eq(id, t_offer)) return;
    t_offer[0] = 0;
    o_get(g_ev, "name", m, sizeof m);
    count_files(of, o_num(g_ev, "files"), sizeof of);
    b_cat(m, " (", sizeof m);
    b_cat(m, of, sizeof m);
    b_cat(m, o_yes(g_ev, "waiting") ? ") was sent to " : ") is in ", sizeof m);
    said(m, o_yes(g_ev, "waiting") ? ". Leave it where it is: it is read from there. sent shows what becomes of it."
                                   : " now. Leave it where it is: it is read from there.");
    if (o_get(g_ev, "left", left, sizeof left)) {
        b_cat(left, " ", sizeof left);
        b_cpy(m, left, sizeof m);
        b_cat(m, "were left out, their names are not accepted in a torrent.", sizeof m);
        cli_print(m);
    }
    t_over();
}

/* One string of an array: "a\"b". */
static void a_str(const char *p, char *out, unsigned cap)
{
    unsigned n = 0;
    if (p && *p == '"')
        for (p++; *p && *p != '"' && n + 1 < cap; p++) {
            if (*p == '\\' && p[1]) p++;
            out[n++] = *p;
        }
    out[n] = 0;
}

/* ── changing it, as its owner, a moderator or a contributor ───────────── */

/* delete 3: out of the torrent */
static void do_delete(const char *args)
{
    static char path[900];
    if (!t_id[0]) { cli_bad("Go into the torrent first with cd, then delete 3."); return; }
    if (!args[0]) { cli_bad("Which file or folder? Type its number."); return; }
    if (!path_here(args, path, sizeof path)) return;
    name_here(path, t_name);
    b_cpy(t_did, " was taken out. undo brings it back.", sizeof t_did);
    const char *kv[4] = {"id", t_id, "path", path};
    t_ask(T_CHANGE, "take_out", kv, 2, "");
}
/* move 3 to Videos/, move 3 to another name.mp4 */
static void do_move(const char *args)
{
    static char path[900], what[400], to[600], full[900];
    unsigned at = 0;
    if (!t_id[0]) { cli_bad("Go into the torrent first with cd, then move 3 to Videos/."); return; }
    for (unsigned i = 1; args[i]; i++) if (b_starts(args + i, " to ")) { at = i; break; }
    if (!at) { cli_bad("Where to? Example: move 3 to Videos/, or move 3 to another name.mp4"); return; }
    b_cpy(what, args, sizeof what);
    if (at < sizeof what) what[at] = 0;
    b_cpy(to, args + at + 4, sizeof to);
    if (!path_here(what, path, sizeof path)) return;
    /* From the folder they are in, unless it starts at the top with a '/'. */
    full[0] = 0;
    if (to[0] != '/' && t_path[0]) { b_cpy(full, t_path, sizeof full); b_cat(full, "/", sizeof full); }
    b_cat(full, to[0] == '/' ? to + 1 : to, sizeof full);
    if (!full[0]) b_cpy(full, "/", sizeof full);
    name_here(path, t_name);
    b_cpy(t_did, " was moved.", sizeof t_did);
    const char *kv[6] = {"id", t_id, "path", path, "to", full};
    t_ask(T_CHANGE, "move", kv, 3, "");
}
static void changed_text(void)
{
    char some[300];
    t_level_id[0] = 0;
    if (o_num(t_ans, "skipped")) {
        const char *p = a_first(o_arr(t_ans, "some"));
        some[0] = 0;
        a_str(p, some, sizeof some);
        cli_bad("Not all of it was changed:");
        cli_print(some);
        return;
    }
    said("", t_did);
}
static void who_line(const char *p)
{
    char who[24], by[24], why[300], n[24];
    static const char *names[4][2] = {{"added", "added "}, {"removed", "removed "}, {"moved", "moved "}, {"described", "described "}};
    o_get(p, "who", who, sizeof who);
    l_put(who, 8, 0, "0b");
    int some = 0;
    for (int i = 0; i < 4; i++) {
        if (!o_num(p, names[i][0])) continue;
        if (some++) l_put(", ", 0, 0, "08");
        l_put(names[i][1], 0, 0, "f8");
        n[0] = 0;
        b_num64(n, o_num(p, names[i][0]), sizeof n);
        l_put(n, 0, 0, "f8");
    }
    if (!some) l_put("nothing could be changed", 0, 0, "08");
    if (o_get(p, "undoes", why, sizeof why) && why[0]) l_put(" (taken back)", 0, 0, "08");
    if (o_get(p, "by", by, sizeof by) && by[0]) { l_put(", accepted by ", 0, 0, "08"); l_put(by, 0, 0, "0b"); }
    if (o_get(p, "why", why, sizeof why) && why[0]) { l_put("  ", 0, 0, "08"); l_put(why, 0, 0, "08"); }
}
static void do_history(const char *args)
{
    if (!target(args)) return;
    const char *kv[2] = {"id", t_target};
    t_ask(T_HISTORY, "history", kv, 1, "");
}
/* The newest at the bottom; 1 is the last thing that happened. */
static void history_text(void)
{
    const char *rows[20];
    char no[8], when[24];
    int n = 0;
    b_cpy(t_past, t_ans, sizeof t_past);
    b_cpy(t_past_of, t_target, sizeof t_past_of);
    for (const char *p = a_first(o_arr(t_past, "rows")); p && n < 20; p = a_next(p)) rows[n++] = p;
    if (!n) { said("Nobody has changed ", " yet. What its owner adds from a folder is not listed here."); return; }
    for (int i = n - 1; i >= 0; i--) {
        no[0] = 0;
        b_num(no, (unsigned long long)i + 1, sizeof no);
        o_get(rows[i], "when", when, sizeof when);
        l_begin();
        l_put(no, 3, 1, "08");
        l_put("  ", 0, 0, "08");
        l_put(when, 17, 0, "08");
        who_line(rows[i]);
        l_end();
    }
    cli_print("undo 1 takes back the last one.");
}
/* undo, undo 2: by the numbers of history */
static void undo_which(void)
{
    static char change[80];
    const char *p = a_first(o_arr(t_past, "rows"));
    for (int i = 1; p && i < t_undo; i++) p = a_next(p);
    if (!p) { cli_bad("There is nothing with this number. changes shows them."); return; }
    if (!o_yes(p, "undo")) { cli_bad("This cannot be taken back."); return; }
    o_get(p, "id", change, sizeof change);
    b_cpy(t_did, " is as it was before.", sizeof t_did);
    const char *kv[4] = {"id", t_target, "change", change};
    t_ask(T_CHANGE, "undo", kv, 2, "");
}
static void do_undo(const char *args)
{
    if (!t_id[0]) { cli_bad("Go into the torrent first with cd, then undo."); return; }
    if (!target("")) return;
    t_undo = args[0] ? b_atoi(args) : 1;
    if (args[0] && b_eq(t_past_of, t_target)) { undo_which(); return; }
    const char *kv[2] = {"id", t_target};
    t_ask(T_UNDO_WHICH, "history", kv, 1, "");
}

/* ── who works on it ───────────────────────────────────────────────────── */

static void team_text(void)
{
    char c[24], role[16], me[16];
    int n = 0;
    o_get(t_ans, "me", me, sizeof me);
    for (const char *p = a_first(o_arr(t_ans, "rows")); p; p = a_next(p), n++) {
        o_get(p, "call", c, sizeof c);
        o_get(p, "role", role, sizeof role);
        l_begin();
        l_put(c, 12, 0, "0b");
        l_put(role, 0, 0, o_num(p, "until") ? "08" : "f8");
        if (o_num(p, "until")) l_put(", not any more", 0, 0, "08");
        else if (o_yes(p, "asked")) l_put(", asked and not answered yet", 0, 0, "0e");
        l_end();
    }
    for (const char *p = a_first(o_arr(t_ans, "stopped")); p; p = a_next(p)) {
        a_str(p, c, sizeof c);
        l_begin();
        l_put(c, 12, 0, "0b");
        l_put("nothing is taken from them", 0, 0, "09");
        l_end();
    }
    int own = b_eq(me, "owner");
    if (!n) said("Nobody but its owner changes ", own ? ". moderator X1ABCD or contributor X1ABCD names somebody." : ".");
    else if (!own && !b_eq(me, "none")) {
        static char m[60];
        b_cpy(m, "You are a ", sizeof m);
        b_cat(m, me, sizeof m);
        b_cat(m, " of ", sizeof m);
        said(m, ".");
    }
    said(o_yes(t_ans, "open") ? "Everybody may send files to " : "Nobody else may send files to ",
         !own ? "." : o_yes(t_ans, "open") ? ". sending off ends that." : ". sending on allows it.");
}
/* moderator X1ABCD, contributor X1ABCD, dismiss X1ABCD; in the list with its number */
static void do_name(const char *args, const char *role)
{
    static char who[100];
    if (!torrent_and_rest(args, who, sizeof who)) return;
    if (!who[0]) { cli_bad("Whom? Type their callsign, like X1ABCD."); return; }
    capitals(who);
    b_cpy(t_device, who, sizeof t_device);
    if (!role[0]) {
        const char *kv[4] = {"id", t_target, "who", who};
        t_now("dismiss", kv, 2, t_ans, sizeof t_ans);
        static char m[140];
        b_cpy(m, who, sizeof m);
        b_cat(m, " does not change ", sizeof m);
        said(m, " any more. What they did stays; changes and undo take it back.");
        return;
    }
    const char *kv[6] = {"id", t_target, "who", who, "role", role};
    b_cpy(t_did, b_eq(role, "mod") ? " is asked to be a moderator of " : " is a contributor of ", sizeof t_did);
    t_ask(T_NAMED, "appoint", kv, 3, "");
}
static void do_stop(const char *args)
{
    static char who[100];
    if (!torrent_and_rest(args, who, sizeof who)) return;
    if (!who[0]) { cli_bad("Whom? Type their callsign, like X1ABCD."); return; }
    capitals(who);
    b_cpy(t_device, who, sizeof t_device);
    const char *kv[4] = {"id", t_target, "who", who};
    t_ask(T_STOPPED, "stop_sender", kv, 2, "");
}
static void do_sending(const char *args)
{
    char what[200], w[16];
    last_word(args, what, sizeof what, w, sizeof w);
    int on = b_eq(w, "on"), off = b_eq(w, "off");
    if (!on && !off) { cli_bad("Type sending on, and everybody may send files, or sending off."); return; }
    if (!own_target(what)) return;
    b_cpy(t_did, on ? " now. requests shows what came; nothing is in it before you accept it." : " any more.", sizeof t_did);
    b_cpy(t_first, on ? "Everybody may send files to " : "Nobody may send files to ", sizeof t_first);
    const char *kv[4] = {"id", t_target, "on", on ? "true" : "false"};
    t_ask(T_SENDING, "sending", kv, 2, "");
}

/* ── where its files are kept, and the torrent as one file ─────────────── */

/* pack 1, unpack 1: in ZX archives, or in folders again */
static void do_pack(const char *args, int on)
{
    if (!target(args)) return;
    const char *kv[4] = {"id", t_target, "zx", on ? "true" : "false"};
    t_ask(on ? T_PACK : T_UNPACK, "keep_files", kv, 2, "");
}
static void do_room(const char *args)
{
    if (!target(args)) return;
    const char *kv[2] = {"id", t_target};
    t_ask(T_ROOM, "free_room", kv, 1, "Looking at its archives");
}
/* export ~/Stick, in the list: export 1 ~/Stick/talks.zx */
static void do_export(const char *args)
{
    static char rest[1100], to[1024];
    if (!torrent_and_rest(args, rest, sizeof rest)) return;
    rest_of(rest, to, sizeof to);
    if (!to[0]) { cli_bad("Where to? Name a folder or a file of this computer: export 1 ~/Stick"); return; }
    const char *kv[4] = {"id", t_target, "to", to};
    t_ask(T_EXPORT, "save_as_one", kv, 2, "Writing it");
}
static void do_import(const char *args)
{
    static char from[1024];
    rest_of(args, from, sizeof from);
    if (!from[0]) { cli_bad("Which file? Example: import ~/Stick/talks.zx"); return; }
    const char *kv[2] = {"from", from};
    t_ask(T_IMPORT, "open_one", kv, 1, "Reading and checking it");
}
static void kept_text(int then)
{
    static char m[1300];
    char sz[24] = "", n[40];
    if (then == T_PACK) {
        b_size(sz, o_num(t_ans, "bytes"), sizeof sz);
        if (!o_num(t_ans, "bytes")) said("The files of ", " are kept in ZX archives from now on.");
        else { b_cat(sz, " of ", sizeof sz); said(sz, " are packed into ZX archives now. This goes on by itself, and everything works meanwhile. Your own files stay where they are."); }
        return;
    }
    if (then == T_UNPACK) { said("The files of ", " are taken out of their archives now. Then the archives are deleted; a file you imported stays."); return; }
    if (then == T_ROOM) {
        b_size(sz, o_num(t_ans, "freed"), sizeof sz);
        b_cpy(m, o_num(t_ans, "freed") ? sz : "Nothing", sizeof m);
        b_cat(m, " could be freed in the archives of ", sizeof m);
        said(m, ".");
        return;
    }
    if (then == T_EXPORT) {
        o_get(t_ans, "file", m, 1100);
        count_files(n, o_num(t_ans, "files"), sizeof n);
        b_cat(m, " has the whole list and ", sizeof m);
        b_cat(m, n, sizeof m);
        b_cat(m, ". import opens it on another computer, without any network.", sizeof m);
        cli_print(m);
        if (o_num(t_ans, "missing")) {
            count_files(n, o_num(t_ans, "missing"), sizeof n);
            b_cat(n, " of it are not here and not in it.", sizeof n);
            cli_print(n);
        }
        return;
    }
    o_get(t_ans, "name", t_target_name, sizeof t_target_name);
    count_files(n, o_num(t_ans, "files"), sizeof n);
    b_cat(n, " of ", sizeof n);
    said(n, " are here and checked. They are read from this file, so leave it where it is.");
    if (a_first(o_arr(t_ans, "wrong"))) cli_bad("Some files in it are not what the torrent lists. They were not taken.");
    t_load();
}

/* ── sending to it, and deciding ───────────────────────────────────────── */

/* send ~/talk.mp4, into the folder they are in; in the list: send 2 ~/talk.mp4 */
static void do_send(const char *args)
{
    static char what[200], rest[1100], from[1024], role[12];
    what[0] = 0;
    if (!t_id[0]) {
        word(&args, what, sizeof what);
        while (*args == ' ') args++;
        if (!what[0]) { cli_bad("To which torrent? Type its number first, or go into it with cd."); return; }
    }
    b_cpy(rest, args, sizeof rest);
    if (!target(what)) return;
    role[0] = 0;
    o_get(row_of(t_target), "role", role, sizeof role);
    if (b_eq(role, "own")) { cli_bad("This torrent is your own. add puts a file into it."); return; }
    rest_of(rest, from, sizeof from);
    if (!from[0]) { cli_bad("Which file or folder of this computer? Example: send ~/talk.mp4"); return; }
    const char *kv[6] = {"id", t_target, "from", from, "at", t_id[0] ? t_path : ""};
    t_ask(T_SEND, "send", kv, 3, "Reading it");
}
/* sent: what they sent, and what became of it */
static void do_sent(const char *args)
{
    (void)args;
    const char *kv[2] = {"id", t_id[0] ? t_id : ""};
    t_ask(T_SENT, "sent_now", kv, 1, "");
}
static void sent_text(void)
{
    char nm[200], tn[96], st[20], size[24], why[200];
    const char *p = a_first(o_arr(t_ans, "rows"));
    if (!p) { cli_print("You have sent nothing. send FILE offers a file to a torrent of somebody else."); return; }
    for (; p; p = a_next(p)) {
        o_get(p, "name", nm, sizeof nm);
        o_get(p, "torrent", tn, sizeof tn);
        o_get(p, "state", st, sizeof st);
        size[0] = 0;
        b_size(size, o_num(p, "size"), sizeof size);
        l_begin();
        l_put(nm, 24, 0, "f8");
        l_put(size, 9, 1, "08");
        l_put("  ", 0, 0, "08");
        l_put(b_eq(st, "waiting") ? "waits" : b_eq(st, "part") ? "in part" : st, 9, 0,
              b_eq(st, "accepted") || b_eq(st, "part") ? "0a" : b_eq(st, "refused") ? "09" : "0e");
        if (!t_id[0]) { l_put(" ", 0, 0, "08"); l_put(tn, 0, 0, "08"); }
        if (o_get(p, "why", why, sizeof why)) { l_put("  ", 0, 0, "08"); l_put(why, 0, 0, "08"); }
        if (b_eq(st, "accepted") || b_eq(st, "part"))
            l_put(o_yes(p, "safe") ? "  others have it too" : "  only here so far, keep it", 0, 0, "08");
        l_end();
    }
}
/* requests: what waits for a decision */
static void do_requests(const char *args)
{
    if (!target(args)) return;
    const char *kv[2] = {"id", t_target};
    t_ask(T_REQS, "requests", kv, 1, "");
}
static void requests_text(void)
{
    char nm[300], from[24], size[24], m[300], no[8];
    int n = 0;
    b_cpy(t_reqs, t_ans, sizeof t_reqs);
    b_cpy(t_reqs_of, t_target, sizeof t_reqs_of);
    for (const char *p = a_first(o_arr(t_reqs, "rows")); p; p = a_next(p)) {
        int change = o_yes(p, "change");
        o_get(p, "from", from, sizeof from);
        no[0] = size[0] = 0;
        b_num(no, (unsigned long long)++n, sizeof no);
        l_begin();
        l_put(no, 3, 1, "08");
        l_put("  ", 0, 0, "08");
        l_put(from, 8, 0, "0b");
        if (change && !o_num(p, "files")) {
            l_put("is still on its way here", 0, 0, "0e");
            l_end();
            continue;
        }
        if (change) count_files(nm, o_num(p, "files"), sizeof nm);
        else {
            o_get(p, "name", nm, sizeof nm);
            for (char *c = nm; *c; c++) if (*c == '_') *c = ' ';
        }
        b_size(size, o_num(p, change ? "bytes" : "size"), sizeof size);
        l_put(nm, change ? 10 : 24, 0, "f8");
        l_put(size, 9, 1, "08");
        l_put("  ", 0, 0, "08");
        if (o_yes(p, "taking")) {
            char pc[8] = "0", why[200];
            o_get(p, "percent", pc, sizeof pc);
            b_cat(pc, "%", sizeof pc);
            if (o_get(p, "error", why, sizeof why) && why[0]) l_put(why, 0, 0, "09");
            else { l_put("loading ", 0, 0, "0e"); l_put(pc, 0, 0, "0e"); }
        } else {
            o_get(p, change ? "words" : "m", m, sizeof m);
            l_put(m, 0, 0, "08");
        }
        l_end();
        int k = 0;
        for (const char *f = a_first(o_arr(p, "rows")); f && k < 12; f = a_next(f), k++) {
            o_get(f, "path", nm, sizeof nm);
            size[0] = no[0] = 0;
            b_size(size, o_num(f, "size"), sizeof size);
            b_num(no, (unsigned long long)k + 1, sizeof no);
            l_begin();
            l_put("", 5, 0, "08");
            l_put(no, 2, 1, "08");
            l_put("  ", 0, 0, "08");
            l_put(nm, 40, 0, "f8");
            l_put(size, 9, 1, "08");
            if (o_get(f, "here", m, sizeof m)) l_put("  is in it already", 0, 0, "0e");
            l_end();
        }
        if (o_num(p, "files") > 12) cli_print("       and more");
    }
    if (!n) said("Nothing waits for a decision in ", ".");
    else cli_print("accept 1 puts all of it into the torrent, accept 1 files 2,3 only those. refuse 1 says no, with your words behind it.");
}
/* accept 1, accept 1 files 2,3, accept 1 to Videos, refuse 1 we have it already;
 * in the list with the number of the torrent first */
static void do_decide(const char *args, int yes)
{
    static char rest[400], sub[24], only[200], at[300];
    if (!torrent_and_rest(args, rest, sizeof rest)) return;
    if (!b_eq(t_reqs_of, t_target)) { cli_bad("Look at them first: requests shows their numbers."); return; }
    unsigned want = 0;
    const char *c = rest;
    for (; *c >= '0' && *c <= '9'; c++) want = want * 10 + (unsigned)(*c - '0');
    while (*c == ' ') c++;
    const char *p = a_first(o_arr(t_reqs, "rows"));
    for (unsigned i = 1; p && i < want; i++) p = a_next(p);
    if (!want || !p) { cli_bad("Which one? requests shows their numbers."); return; }
    o_get(p, "sub", sub, sizeof sub);
    if (!yes) {
        const char *kv[6] = {"id", t_target, "sub", sub, "note", c};
        b_cpy(t_did, "Refused.", sizeof t_did);
        t_now("refuse", kv, 3, t_ans, sizeof t_ans);
        cli_print("Refused.");
        t_reqs_of[0] = 0;
        return;
    }
    only[0] = at[0] = 0;
    if (b_starts(c, "files ")) {
        /* They count from 1 on the screen. */
        unsigned v = 0, in = 0;
        for (c += 6;; c++) {
            if (*c >= '0' && *c <= '9') { v = v * 10 + (unsigned)(*c - '0'); in = 1; continue; }
            if (in && v) { if (only[0]) b_cat(only, ",", sizeof only); b_num(only, v - 1, sizeof only); }
            v = in = 0;
            if (*c != ',' && *c != ' ') break;
            if (b_starts(c, " to ")) break;
        }
        while (*c == ' ') c++;
    }
    if (b_starts(c, "to ")) b_cpy(at, c + 3, sizeof at);
    const char *kv[8] = {"id", t_target, "sub", sub, "only", only, "at", at};
    t_ask(T_TAKE, "accept", kv, 4, "");
}

/* ── who may see it ────────────────────────────────────────────────────── */

static int is_private(void) { return o_yes(row_of(t_target), "private"); }
static void capitals(char *s) { for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 32); }

static void do_private(const char *args)
{
    char what[200], w[16];
    last_word(args, what, sizeof what, w, sizeof w);
    int on = b_eq(w, "on"), off = b_eq(w, "off");
    if (!on && !off) b_cpy(what, args, sizeof what);
    if (!own_target(what)) return;
    if (!on && !off) {
        if (is_private()) said("Only the people you let in see ", ". private off opens it to everybody.");
        else said("Everybody can find and load ", ". private on closes it.");
        return;
    }
    const char *kv[4] = {"id", t_target, "private", on ? "true" : "false"};
    t_ask(T_PRIVACY, "privacy", kv, 2, "");
}
static void do_people(const char *args)
{
    char c[24], under[300];
    int n = 0;
    if (!target(args)) return;
    const char *kv[2] = {"id", t_target};
    char role[12] = "";
    o_get(row_of(t_target), "role", role, sizeof role);
    if (!is_private() || !b_eq(role, "own")) { t_ask(T_TEAM, "team", kv, 1, ""); return; }
    t_now("members", kv, 1, t_ans, sizeof t_ans);
    for (const char *p = a_first(o_arr(t_ans, "members")); p; p = a_next(p), n++) {
        o_get(p, "call", c, sizeof c);
        l_begin();
        l_put(c, 12, 0, "0b");
        l_put(o_get(p, "under", under, sizeof under) ? under : "all of it", 0, 0, "f8");
        l_end();
    }
    if (!n) cli_print("Nobody but you sees it yet. invite CALLSIGN lets somebody in.");
    for (const char *p = a_first(o_arr(t_ans, "asked")); p; p = a_next(p)) {
        o_get(p, "call", c, sizeof c);
        l_begin();
        l_put(c, 12, 0, "0b");
        l_put("asks to see it", 0, 0, "0e");
        l_end();
    }
    if (n) t_ask(T_TEAM, "team", kv, 1, "");
}
/* invite CALLSIGN, in the list invite 2 CALLSIGN; in a folder that folder alone */
static void do_invite(const char *args)
{
    static char who[100];
    if (!own_and_rest(args, who, sizeof who)) return;
    if (!who[0]) { cli_bad("Whom? Type their callsign: invite X1ABCD"); return; }
    if (!is_private()) { said("Everybody can load ", " already. private on closes it, then invite lets people in."); return; }
    const char *kv[6] = {"id", t_target, "who", who, "under", t_id[0] ? t_path : ""};
    t_ask(T_INVITE, "invite", kv, 3, "");
}
static void invited_text(void)
{
    static char m[400];
    char note[300];
    o_get(t_ans, "call", m, sizeof m);
    int group = b_starts(m, "X5");
    b_cat(m, " may see ", sizeof m);
    if (t_id[0] && t_path[0]) name_here(t_path, t_name);
    if (o_get(t_ans, "note", note, sizeof note)) said(m, " now. The message with its address goes as soon as their key is known here.");
    else said(m, group ? " now, everybody who is in that group." : " now, and gets a message with its address.");
}
static void do_uninvite(const char *args)
{
    static char who[100], m[200];
    char c[24];
    if (!own_and_rest(args, who, sizeof who)) return;
    if (!who[0]) { cli_bad("Whom? people shows who is in."); return; }
    capitals(who);
    const char *kv[4] = {"id", t_target, "who", who};
    t_now("members", kv, 1, t_ans, sizeof t_ans);
    for (const char *p = a_first(o_arr(t_ans, "members")); p; p = a_next(p)) {
        o_get(p, "call", c, sizeof c);
        if (!b_eq(c, who)) continue;
        t_now("uninvite", kv, 2, t_ans, sizeof t_ans);
        b_cpy(m, who, sizeof m);
        b_cat(m, " is out of ", sizeof m);
        said(m, ". What they loaded before stays with them.");
        return;
    }
    cli_bad("Nobody of that name is in. people shows who is.");
}

/* ── room for others ───────────────────────────────────────────────────── */

/* "10 GB", "500MB", "1.5 TB", "off": megabytes, GB when no unit is said; -1: none. */
static long long megabytes(const char *s)
{
    unsigned long long n = 0, unit = 1000, part = 0, tenth = 1;
    if (b_eq(s, "off") || b_eq(s, "none")) return 0;
    if (*s < '0' || *s > '9') return -1;
    for (; *s >= '0' && *s <= '9'; s++) if (n < 100000000ull) n = n * 10 + (unsigned)(*s - '0');
    if (*s == '.' || *s == ',')
        for (s++; *s >= '0' && *s <= '9'; s++) if (tenth < 1000) { part = part * 10 + (unsigned)(*s - '0'); tenth *= 10; }
    while (*s == ' ') s++;
    char u = *s >= 'a' ? (char)(*s - 32) : *s;
    if (u == 'T') unit = 1000000;
    else if (u == 'M') unit = 1;
    else if (u && u != 'G') return -1;
    return (long long)(n * unit + part * unit / tenth);
}

/* What is kept for others lies in the folder of torrents too: chosen first, once.
 * 1: the command runs again when that is known. */
static int place_first(const char *args, int why)
{
    if (t_get[0]) { t_get[0] = 0; return 0; }
    b_cpy(t_get, args, sizeof t_get);
    t_why = why;
    t_ask(T_PLACE_GET, "place", 0, 0, "");
    return 1;
}
static void do_host(const char *args)
{
    char v[24] = "", size[24] = "", used[24] = "";
    static char m[300];
    if (args[0]) {
        long long mb = megabytes(args);
        if (mb < 0) { cli_bad("How much? Example: host 10 GB, or host off."); return; }
        if (mb && place_first(args, W_HOST)) return;
        b_num64(v, (unsigned long long)mb, sizeof v);
        const char *kv[4] = {"on", mb ? "true" : "false", "mb", v};
        t_now("sharing", kv, mb ? 2 : 1, t_ans, sizeof t_ans);
    } else {
        t_now("sharing", 0, 0, t_ans, sizeof t_ans);
    }
    if (!o_yes(t_ans, "on") || !o_num(t_ans, "mb")) {
        cli_print("This computer gives others what you load and what you share. host 10 GB also takes files of the torrents in your list, for others to load from here.");
        return;
    }
    b_size(size, o_num(t_ans, "mb") * 1000000ull, sizeof size);
    b_size(used, o_num(t_ans, "used"), sizeof used);
    b_cpy(m, "Up to ", sizeof m);
    b_cat(m, size, sizeof m);
    b_cat(m, " here are for others, ", sizeof m);
    b_cat(m, used, sizeof m);
    b_cat(m, " of it is used: files of the torrents in your list, taken so that others can load them from this computer. host off ends it.", sizeof m);
    cli_print(m);
}
static void do_allow(const char *args)
{
    char me[24], c[24], size[24], who[24];
    static char m[400];
    const char *s = args;
    if (word(&s, who, sizeof who)) {
        while (*s == ' ') s++;
        long long mb = *s ? megabytes(s) : -1;
        capitals(who);
        if (mb < 0) { cli_bad("How much? Example: allow X1ABCD 5 GB, or allow X1ABCD off."); return; }
        if (mb && place_first(args, W_ALLOW)) return;
        char gb[32] = "", x[2] = "0";
        b_num64(gb, (unsigned long long)mb / 1000, sizeof gb);
        b_cat(gb, ".", sizeof gb);
        for (unsigned d = 100, r = (unsigned)(mb % 1000); d; d /= 10) { x[0] = (char)('0' + r / d % 10); b_cat(gb, x, sizeof gb); }
        const char *kv[4] = {"call", who, "gb", gb};
        t_now("sharing", kv, 2, t_ans, sizeof t_ans);
        int is_in = 0;
        for (const char *p = a_first(o_arr(t_ans, "allowed")); p; p = a_next(p)) if (o_get(p, "call", c, sizeof c) && b_eq(c, who)) is_in = 1;
        if (mb && !is_in) { cli_bad("That is not a callsign."); return; }
        b_cpy(m, who, sizeof m);
        if (!mb) { b_cat(m, " gets no more room here. What is kept for them already stays.", sizeof m); cli_print(m); return; }
        size[0] = 0;
        b_size(size, (unsigned long long)mb * 1000000ull, sizeof size);
        o_get(t_ans, "me", me, sizeof me);
        b_cat(m, " may have up to ", sizeof m);
        b_cat(m, size, sizeof m);
        b_cat(m, " of torrents of theirs kept here. They ask for it in their Torrents, where this computer is called ", sizeof m);
        b_cat(m, me, sizeof m);
        b_cat(m, ".", sizeof m);
        cli_print(m);
        return;
    }
    t_now("sharing", 0, 0, t_ans, sizeof t_ans);
    int n = 0;
    for (const char *p = a_first(o_arr(t_ans, "allowed")); p; p = a_next(p), n++) {
        unsigned long long used = 0;
        char f[24];
        o_get(p, "call", c, sizeof c);
        for (const char *k = a_first(o_arr(t_ans, "kept")); k; k = a_next(k)) if (o_get(k, "for", f, sizeof f) && b_eq(f, c)) used += o_num(k, "bytes");
        size[0] = 0;
        b_size(size, used, sizeof size);
        b_cpy(m, size, sizeof m);
        b_cat(m, " of ", sizeof m);
        size[0] = 0;
        b_size(size, o_num(p, "bytes"), sizeof size);
        b_cat(m, size, sizeof m);
        l_begin();
        l_put(c, 12, 0, "0b");
        l_put(m, 0, 0, "f8");
        l_end();
    }
    if (!n) { cli_print("Nobody has room here yet. allow X1ABCD 5 GB lets them have torrents of theirs kept whole on this computer."); return; }
    o_get(t_ans, "me", me, sizeof me);
    b_cpy(m, "In their Torrents this computer is called ", sizeof m);
    b_cat(m, me, sizeof m);
    b_cat(m, ".", sizeof m);
    cli_print(m);
}

/* ── a file, with a program of this computer ───────────────────────────── */

static void do_show(const char *args, int plays)
{
    static char path[900];
    int dir = 0;
    if (!t_id[0]) { cli_bad(plays ? "Go into the torrent first with cd, then play 1." : "Go into the torrent first with cd, then open 1."); return; }
    if (!args[0]) { cli_bad(plays ? "Which film or song? Type its number." : "Which file? Type its number."); return; }
    if (!path_here(args, path, sizeof path)) return;
    entry_of(args, &dir);
    if (dir) { cli_bad("That is a folder. cd goes into it."); return; }
    if (plays) {
        char role[12] = "";
        t_load();
        const char *p = row_of(t_id);
        if (p) o_get(p, "role", role, sizeof role);
        /* It is loaded, so it needs a place, as a get does. */
        if (!b_eq(role, "own") && !t_get[0]) {
            b_cpy(t_get, args, sizeof t_get);
            t_why = W_PLAY;
            t_ask(T_PLACE_GET, "place", 0, 0, "");
            return;
        }
        t_get[0] = 0;
    }
    name_here(path, "");
    unsigned l = b_len(t_target_name);
    if (l > 4) t_target_name[l - 4] = 0; /* " of " */
    const char *kv[4] = {"id", t_id, "path", path};
    t_ask(plays ? T_PLAY : T_OPEN, plays ? "play" : "open", kv, 2, "");
}
static void again(void)
{
    static char a[1100];
    b_cpy(a, t_get, sizeof a);
    if (t_why == W_PLAY) do_show(a, 1);
    else if (t_why == W_HOST) do_host(a);
    else if (t_why == W_ALLOW) do_allow(a);
    else do_get(a);
}
static void do_refresh(const char *args)
{
    char role[12];
    if (!target(args)) return;
    o_get(row_of(t_target), "role", role, sizeof role);
    if (!b_eq(role, "own")) { cli_bad("This works for a torrent of your own: its folder is read again."); return; }
    const char *kv[4] = {"id", t_target, "asked", "true"};
    t_now("rescan", kv, 2, t_ans, sizeof t_ans);
    said("Reading the folder of ", " again.");
}
static void do_address(const char *args)
{
    static char path[900];
    path[0] = 0;
    if (t_id[0]) {
        b_cpy(t_target, t_id, sizeof t_target);
        b_cpy(path, t_path, sizeof path);
        if (args[0]) {
            int dir;
            char nm[300];
            if (!level_is(t_id, t_path)) { level_here(t_id, t_path, 0); t_then = T_RERUN; return; }
            const char *p = entry_of(args, &dir);
            if (!p) { cli_bad("There is no such file or folder here. Type ls to see it."); return; }
            o_get(p, "name", nm, sizeof nm);
            if (path[0]) b_cat(path, "/", sizeof path);
            b_cat(path, nm, sizeof path);
        }
    } else if (!target(args)) return;
    const char *kv[4] = {"id", t_target, "path", path};
    t_ask(T_ADDRESS, "reference", kv, 2, "");
}
static void do_copies(const char *args)
{
    if (!target(args)) return;
    const char *kv[2] = {"id", t_target};
    t_ask(T_COPIES, "copies", kv, 1, "Asking who has it");
}

/* A number alone: into it, or a word on the file. */
static void do_go(const char *args)
{
    static char m[900], way[700];
    way[0] = 0;
    if (t_numbers_found) {
        const char *f = b_atoi(args) ? nth(o_arr(t_found, "rows"), b_atoi(args) - 1) : 0;
        if (!f) { cli_bad("There is no such number in what was found."); return; }
        o_get(f, "address", way, sizeof way);
    } else if (t_id[0]) {
        int dir;
        char nm[300], size[24] = "", at[600], st[60];
        if (!level_is(t_id, t_path)) { level_here(t_id, t_path, 0); t_then = T_RERUN; return; }
        const char *p = entry_of(args, &dir);
        if (!p) { cli_bad("There is no such number here. Type ls to see the list."); return; }
        if (!dir) {
            o_get(p, "name", nm, sizeof nm);
            b_size(size, o_num(p, "size"), sizeof size);
            entry_state(p, 0, st, sizeof st);
            b_cpy(m, nm, sizeof m);
            b_cat(m, ", ", sizeof m);
            b_cat(m, size, sizeof m);
            if (o_get(p, "at", at, sizeof at)) {
                b_cat(m, ", is here: ", sizeof m);
                b_cat(m, at, sizeof m);
            } else if (st[0]) {
                b_cat(m, ", ", sizeof m);
                b_cat(m, st, sizeof m);
            } else {
                b_cat(m, ". get ", sizeof m);
                b_cat(m, args, sizeof m);
                b_cat(m, " loads it.", sizeof m);
            }
            cli_print(m);
            return;
        }
        b_cpy(way, t_here, sizeof way);
        b_cat(way, "/", sizeof way);
    }
    if (!t_numbers_found) b_cat(way, args, sizeof way);
    b_cpy(m, "{\"type\":\"cli.cd\",\"path\":\"", sizeof m);
    b_jesc(m, way, sizeof m);
    b_cat(m, "\"}", sizeof m);
    say(m);
}

static void t_run(void)
{
    const char *c = t_cmd.name, *a = t_cmd.args;
    while (*a == ' ') a++;
    static const char *home[] = {"add", "private", "people", "invite", "uninvite", "host", "allow", "open", "play", "send", "sent", "requests", "accept", "refuse",
                                 "pack", "unpack", "export", "import", "cleanup", "delete", "move", "undo", "moderator", "contributor", "dismiss", "stop", "sending"};
    for (unsigned i = 0; i < sizeof home / sizeof *home; i++)
        if (b_eq(c, home[i]) && t_only_looks()) { cli_bad("This works on your own computer. Type xprs torrents there."); return; }
    if (b_eq(c, "go")) do_go(a);
    else if (b_eq(c, "find")) do_find(a);
    else if (b_eq(c, "get")) do_get(a);
    else if (b_eq(c, "pause")) do_hold(a, 1);
    else if (b_eq(c, "resume")) do_hold(a, 0);
    else if (b_eq(c, "keep")) do_keep(a);
    else if (b_eq(c, "updates")) do_updates(a);
    else if (b_eq(c, "remove")) do_remove(a);
    else if (b_eq(c, "folder")) do_folder(a);
    else if (b_eq(c, "share")) do_share(a);
    else if (b_eq(c, "refresh")) do_refresh(a);
    else if (b_eq(c, "address")) do_address(a);
    else if (b_eq(c, "copies")) do_copies(a);
    else if (b_eq(c, "add")) do_add(a);
    else if (b_eq(c, "private")) do_private(a);
    else if (b_eq(c, "send")) do_send(a);
    else if (b_eq(c, "sent")) do_sent(a);
    else if (b_eq(c, "requests")) do_requests(a);
    else if (b_eq(c, "accept")) do_decide(a, 1);
    else if (b_eq(c, "refuse")) do_decide(a, 0);
    else if (b_eq(c, "pack")) do_pack(a, 1);
    else if (b_eq(c, "unpack")) do_pack(a, 0);
    else if (b_eq(c, "cleanup")) do_room(a);
    else if (b_eq(c, "export")) do_export(a);
    else if (b_eq(c, "import")) do_import(a);
    else if (b_eq(c, "delete")) do_delete(a);
    else if (b_eq(c, "move")) do_move(a);
    else if (b_eq(c, "changes")) do_history(a);
    else if (b_eq(c, "undo")) do_undo(a);
    else if (b_eq(c, "moderator")) do_name(a, "mod");
    else if (b_eq(c, "contributor")) do_name(a, "member");
    else if (b_eq(c, "dismiss")) do_name(a, "");
    else if (b_eq(c, "stop")) do_stop(a);
    else if (b_eq(c, "sending")) do_sending(a);
    else if (b_eq(c, "people")) do_people(a);
    else if (b_eq(c, "invite")) do_invite(a);
    else if (b_eq(c, "uninvite")) do_uninvite(a);
    else if (b_eq(c, "host")) do_host(a);
    else if (b_eq(c, "allow")) do_allow(a);
    else if (b_eq(c, "open")) do_show(a, 0);
    else if (b_eq(c, "play")) do_show(a, 1);
}

/* What may follow [get], [cd]: the names here. */
static void t_tab(void)
{
    char nm[300], st[60];
    int dir;
    const char *typed = t_cmd.args, *p;
    cli_tab_begin();
    if (t_id[0] && level_is(t_id, t_path) && (b_eq(t_cmd.name, "get") || b_eq(t_cmd.name, "address") ||
        b_eq(t_cmd.name, "open") || b_eq(t_cmd.name, "play") || b_eq(t_cmd.name, "delete") || b_eq(t_cmd.name, "move"))) {
        for (unsigned i = 0; (p = entry(i, &dir)); i++) {
            o_get(p, "name", nm, sizeof nm);
            if (typed[0] && !cli__pre(nm, typed)) continue;
            entry_state(p, dir, st, sizeof st);
            cli_tab_add(nm, "", st);
        }
    } else if (!t_id[0] && !b_eq(t_cmd.name, "find") && !b_eq(t_cmd.name, "share") && !b_eq(t_cmd.name, "folder") &&
               !b_eq(t_cmd.name, "host") && !b_eq(t_cmd.name, "allow")) {
        t_load();
        for (p = a_first(t_rows); p; p = a_next(p)) {
            o_get(p, "name", nm, sizeof nm);
            if (typed[0] && !cli__pre(nm, typed)) continue;
            state_text(p, st, sizeof st);
            cli_tab_add(nm, "", st);
        }
    } else if (t_id[0] && (b_eq(t_cmd.name, "keep") || b_eq(t_cmd.name, "private") || b_eq(t_cmd.name, "sending"))) {
        cli_tab_add("on", "", "");
        cli_tab_add("off", "", "");
    }
    cli_tab_end();
}

/* ── answers ───────────────────────────────────────────────────────────── */

static void loading_text(void)
{
    char c[40], size[24] = "", under[600];
    static char m[900];
    unsigned long long n = o_num(t_ans, "files"), here = o_num(t_ans, "here");
    o_get(t_ans, "under", under, sizeof under);
    if (!n) {
        b_cpy(m, here ? "All of it is here already" : "There is nothing to load", sizeof m);
    } else {
        b_size(size, o_num(t_ans, "bytes"), sizeof size);
        count_files(c, n, sizeof c);
        b_cpy(m, "Loading ", sizeof m);
        b_cat(m, t_target_name, sizeof m);
        b_cat(m, ": ", sizeof m);
        b_cat(m, c, sizeof m);
        b_cat(m, ", ", sizeof m);
        b_cat(m, size, sizeof m);
        if (here) { b_cat(m, ", ", sizeof m); b_num64(m, here, sizeof m); b_cat(m, " here already", sizeof m); }
    }
    if (under[0]) { b_cat(m, ", in ", sizeof m); b_cat(m, under, sizeof m); }
    b_cat(m, ".", sizeof m);
    cli_print(m);
}

static void copies_text(void)
{
    char c[24], v[24];
    static char m[200];
    unsigned long long of = o_num(t_ans, "of");
    const char *here = wapp_ai__get(t_ans, j_end(t_ans), "here");
    b_cpy(m, "This computer: ", sizeof m);
    if (here && o_yes(here, "whole")) b_cat(m, "whole", sizeof m);
    else { b_num64(m, here ? o_num(here, "files") : 0, sizeof m); b_cat(m, " of ", sizeof m); count_files(v, of, sizeof v); b_cat(m, v, sizeof m); }
    cli_print(m);
    int n = 0;
    for (const char *p = a_first(o_arr(t_ans, "rows")); p; p = a_next(p), n++) {
        o_get(p, "call", c, sizeof c);
        b_cpy(m, c, sizeof m);
        b_cat(m, ": ", sizeof m);
        char code[8] = "";
        o_get(p, "answer", code, sizeof code);
        if (o_yes(p, "whole")) b_cat(m, "whole", sizeof m);
        else if (o_num(p, "files")) { b_num64(m, o_num(p, "files"), sizeof m); b_cat(m, " of ", sizeof m); count_files(v, of, sizeof v); b_cat(m, v, sizeof m); }
        else if (b_eq(code, "202")) b_cat(m, "is loading all of it", sizeof m);
        else if (b_eq(code, "403")) b_cat(m, "gives you no room", sizeof m);
        else if (b_eq(code, "429")) b_cat(m, "has too little room for it", sizeof m);
        else if (b_eq(code, "0")) b_cat(m, "is asked, no answer yet", sizeof m);
        else b_cat(m, o_yes(p, "away") ? "does not answer" : "nothing of it yet", sizeof m);
        cli_print(m);
    }
    if (!n) cli_print("Nobody else was found who has it.");
}

/* The folder of torrents, as the core has it now. */
static void place_text(int then)
{
    static char f[1024], m[1300];
    char from[600];
    o_get(t_ans, "folder", f, sizeof f);
    if (then == T_PLACE_GET) {
        if (f[0]) { again(); return; }
        o_get(t_ans, "suggested", f, sizeof f);
        b_cpy(t_to, f, sizeof t_to);
        if (!t_colors) { ask_place(T_PLACE, f, ""); return; } /* a script: nobody to ask */
        cli_print("Where should torrents be kept?");
        b_cpy(m, "Folder [", sizeof m);
        b_cat(m, f, sizeof m);
        b_cat(m, "]: ", sizeof m);
        cli_next_line(m, "folder", "Nothing is loaded.");
        return;
    }
    if (!f[0]) {
        o_get(t_ans, "suggested", f, sizeof f);
        b_cpy(m, "No folder was chosen yet. folder ", sizeof m);
        b_cat(m, f, sizeof m);
        b_cat(m, " would keep them there.", sizeof m);
        cli_print(m);
        return;
    }
    if (then == T_MOVE) {
        count_files(m, o_num(t_ans, "moved"), sizeof m);
        b_cat(m, " moved.", sizeof m);
    } else {
        b_cpy(m, "Torrents are kept in ", sizeof m);
        b_cat(m, f, sizeof m);
    }
    cli_print(m);
    for (const char *p = a_first(o_arr(t_ans, "left")); p; p = a_next(p)) {
        char w[700] = "Not moved: ";
        unsigned n = b_len(w);
        const char *q = p + 1;
        while (*q && *q != '"' && n + 1 < sizeof w) { if (*q == '\\' && q[1]) q++; w[n++] = *q++; }
        w[n] = 0;
        cli_bad(w);
    }
    if (then != T_MOVE && o_num(t_ans, "move")) {
        char c[40], size[24] = "";
        o_get(t_ans, "from", from, sizeof from);
        count_files(c, o_num(t_ans, "move"), sizeof c);
        b_size(size, o_num(t_ans, "bytes"), sizeof size);
        b_cpy(m, "{\"type\":\"ui.prompt\",\"id\":\"t_move\",\"title\":\"Move ", sizeof m);
        b_jesc(m, c, sizeof m);
        b_jesc(m, " (", sizeof m);
        b_jesc(m, size, sizeof m);
        b_cat(m, ") there?\",\"body\":\"They are in ", sizeof m);
        b_jesc(m, from, sizeof m);
        b_cat(m, "\",\"confirm\":\"Move them\"}", sizeof m);
        say(m);
    }
    if (t_get[0]) again();
}

/* An answer came. 1: it was for the terminal. */
static int t_ready(const char *tag)
{
    char e[600];
    if (!t_tag[0] || !b_eq(tag, t_tag)) return 0;
    int then = t_then;
    t_tag[0] = 0;
    t_then = T_NONE;
    if (!take(tag, t_ans, sizeof t_ans)) b_cpy(t_ans, "{\"error\":\"no answer\"}", sizeof t_ans);
    if (o_get(t_ans, "error", e, sizeof e)) {
        static char m[700];
        if (then == T_WALK) { t_level_id[0] = 0; if (w_for == 0) cli_ls_none(); }
        t_get[0] = 0;
        b_cpy(m, e, sizeof m);
        if (m[0] >= 'a' && m[0] <= 'z') m[0] = (char)(m[0] - 32);
        /* One that ends with a line of its own (an address) gets no full stop. */
        unsigned ml = b_len(m);
        if (ml && m[ml - 1] == '\n') m[ml - 1] = 0;
        else b_cat(m, ".", sizeof m);
        cli_bad(m);
        t_over();
        return 1;
    }
    switch (then) {
    case T_WALK:
        if (o_arr(t_ans, "folders")) { b_cpy(t_level, t_ans, sizeof t_level); level_new(); }
        else {
            o_get(t_ans, "id", w_id, sizeof w_id);
            o_get(t_ans, "path", w_path, sizeof w_path);
            b_cpy(t_looked, w_id, sizeof t_looked);
            o_get(t_ans, "name", t_looked_name, sizeof t_looked_name);
            walk_is();
        }
        walk();
        return 1;
    case T_RERUN:
        b_cpy(t_level, t_ans, sizeof t_level);
        level_new();
        t_run();
        break;
    case T_FIND: {
        b_cpy(t_found, t_ans, sizeof t_found);
        t_numbers_found = 1;
        int n = draw_hits(o_arr(t_found, "rows"), 0);
        const char *alike = wapp_ai__get(t_ans, j_end(t_ans), "alike");
        if (alike && *alike == '{' && a_first(o_arr(alike, "rows"))) {
            cli_print("Pictures that look like it:");
            /* They are numbered on, and found by those numbers. */
            unsigned at = b_len(t_found), k = 0;
            const char *rows = o_arr(alike, "rows");
            const char *end = o_arr(t_found, "rows");
            if (end && at) {
                static char all[65536];
                const char *mine = o_arr(t_found, "rows"), *me = j_end(mine), *re = j_end(rows);
                b_cpy(all, "{\"rows\":", sizeof all);
                k = b_len(all);
                for (const char *q = mine; q < me - 1 && k + 1 < sizeof all; q++) all[k++] = *q;
                if (n) all[k++] = ',';
                for (const char *q = rows + 1; q < re && k + 2 < sizeof all; q++) all[k++] = *q;
                all[k++] = '}';
                all[k] = 0;
                draw_hits(rows, (unsigned)n);
                b_cpy(t_found, all, sizeof t_found);
            }
            n++;
        }
        if (!n) {
            if (o_num(t_ans, "answered")) cli_print("Nothing was found.");
            else cli_bad("No archive answered. Is this computer online?");
        } else {
            cli_print(t_only_looks() ? "1 looks into the first one, get 1 says how to load it on your own computer."
                                     : "get 1 loads the first one, 1 alone looks into it.");
        }
        break;
    }
    case T_LOOK_GET: {
        static char path[600];
        o_get(t_ans, "id", t_target, sizeof t_target);
        char nm[96];
        o_get(t_ans, "name", nm, sizeof nm);
        o_get(t_ans, "path", path, sizeof path);
        name_here(path, nm);
        fetch(t_target, path, t_to);
        break;
    }
    case T_FETCH: loading_text(); break;
    case T_PLACE_GET: case T_PLACE: case T_MOVE: place_text(then); break;
    case T_WHOLE_ON:
        if (is_private()) { said("A whole copy of ", " stays here and follows every change. It is private, so nobody gets it from this computer."); break; }
        said("A whole copy of ", " stays here and follows every change. Others can load it from this computer."); break;
    case T_WHOLE_OFF: said("Of ", " only what is here stays. It does not follow changes any more."); break;
    case T_DROP:
        if (o_yes(t_ans, "own")) said("", " is not shared any more. Its folder stays as it is.");
        else said("", " is off your list.");
        break;
    case T_GIVE: {
        o_get(t_ans, "id", t_target, sizeof t_target);
        o_get(t_ans, "name", t_target_name, sizeof t_target_name);
        t_load();
        char st[16] = "";
        const char *p = row_of(t_target);
        if (p) o_get(p, "state", st, sizeof st);
        if (b_eq(st, "reading")) { b_cpy(t_job, t_target, sizeof t_job); return 1; } /* its end is told */
        const char *kv[4] = {"id", t_target, "path", ""};
        t_ask(T_GIVEN, "reference", kv, 2, "");
        break;
    }
    case T_GIVEN: case T_ADDRESS: {
        static char m[900];
        char a[800];
        o_get(t_ans, "address", a, sizeof a);
        if (then == T_GIVEN) {
            said("Shared: ", ". It stays shared until you remove it. Others get it with this address:");
        }
        b_cpy(m, a, sizeof m);
        cli_print(m);
        break;
    }
    case T_COPIES: copies_text(); break;
    case T_ADD: {
        o_get(t_ans, "name", t_added, sizeof t_added);
        t_load();
        char st[16] = "";
        const char *p = row_of(t_target);
        if (p) o_get(p, "state", st, sizeof st);
        t_level_id[0] = 0;
        if (o_yes(t_ans, "reading")) { t_added[0] = 0; b_cpy(t_offer, t_target, sizeof t_offer); return 1; }
        if (b_eq(st, "reading")) { b_cpy(t_job, t_target, sizeof t_job); return 1; } /* its end is told */
        added_text();
        break;
    }
    case T_SEND: b_cpy(t_offer, t_target, sizeof t_offer); return 1; /* its end is told */
    case T_TAKE: {
        static char m[600];
        char at[512];
        t_reqs_of[0] = 0;
        t_level_id[0] = 0;
        if (!o_get(t_ans, "path", at, sizeof at)) {
            b_cpy(t_did, " has it now.", sizeof t_did);
            changed_text();
            break;
        }
        b_cpy(m, at, sizeof m);
        b_cat(m, o_yes(t_ans, "already") ? " is in the torrent already." : " is loaded now and then put into the torrent.", sizeof m);
        cli_print(m);
        break;
    }
    case T_CHANGE: t_past_of[0] = 0; changed_text(); break;
    case T_HISTORY: history_text(); break;
    case T_UNDO_WHICH:
        b_cpy(t_past, t_ans, sizeof t_past);
        undo_which();
        break;
    case T_TEAM: team_text(); break;
    case T_SENT: sent_text(); break;
    case T_PACK: case T_UNPACK: case T_EXPORT: case T_IMPORT: case T_ROOM: kept_text(then); break;
    case T_REQS: requests_text(); break;
    case T_NAMED: {
        static char m[120];
        b_cpy(m, t_device, sizeof m);
        b_cat(m, t_did, sizeof m);
        said(m, ".");
        break;
    }
    case T_STOPPED: {
        static char m[120];
        b_cpy(m, "Nothing is taken from ", sizeof m);
        b_cat(m, t_device, sizeof m);
        b_cat(m, " any more in ", sizeof m);
        said(m, ".");
        break;
    }
    case T_SENDING: said(t_first, t_did); break;
    case T_PRIVACY:
        t_load();
        if (is_private()) said("Only the people you let in see ", " now. invite CALLSIGN lets somebody in.");
        else said("Everybody can find and load ", " now.");
        break;
    case T_INVITE: invited_text(); break;
    case T_ELSE_ON: case T_ELSE_OFF: {
        static char m[80];
        b_cpy(m, t_device, sizeof m);
        b_cat(m, then == T_ELSE_ON ? " is asked to keep all of " : " is told to give up its copy of ", sizeof m);
        said(m, then == T_ELSE_ON ? ". copies shows what it says." : ".");
        break;
    }
    case T_OPEN: said("", " is open in another program."); break;
    case T_PLAY: said("", " plays in another program."); break;
    }
    if (!t_tag[0]) t_over();
    return 1;
}

/* A folder of ours is being read, or was: only the one just shared is waited for. */
static void t_progress(const char *id)
{
    char state[16];
    o_get(g_ev, "state", state, sizeof state);
    if (t_offer[0] && b_eq(id, t_offer) && b_eq(state, "failed")) {
        static char why[400];
        t_offer[0] = 0;
        if (!o_get(g_ev, "error", why, sizeof why)) b_cpy(why, "It could not be read", sizeof why);
        if (why[0] >= 'a' && why[0] <= 'z') why[0] = (char)(why[0] - 32);
        b_cat(why, ".", sizeof why);
        cli_bad(why);
        t_over();
        return;
    }
    if (!t_job[0] || !b_eq(id, t_job)) return;
    if (b_eq(state, "running") || b_eq(state, "queued")) return;
    t_job[0] = 0;
    if (b_eq(state, "failed")) { t_added[0] = 0; cli_bad("It could not be read."); t_over(); return; }
    if (t_added[0]) { added_text(); t_over(); return; }
    const char *kv[4] = {"id", id, "path", ""};
    t_ask(T_GIVEN, "reference", kv, 2, "");
}

/* A torrent that was on its way is all here: said once, whatever is typed. */
static void t_loaded(void)
{
    static char going[2048];
    char id[12], st[16], mark[16], nm[96], m[140];
    o_get(g_ev, "state", st, sizeof st);
    o_get(g_ev, "id", id, sizeof id);
    b_cpy(mark, id, sizeof mark);
    b_cat(mark, " ", sizeof mark);
    if (t_then == T_DROP) { /* its last word on the way out is no news */
        for (char *w = going; *w; w++)
            if (b_starts(w, mark)) { b_cpy(w, w + b_len(mark), sizeof going - (unsigned)(w - going)); break; }
        return;
    }
    if (!b_eq(st, "done")) {
        if (has_word(going, id)) return;
        if (b_len(going) + 16 > sizeof going) going[0] = 0;
        b_cat(going, mark, sizeof going);
        return;
    }
    if (!has_word(going, id)) return;
    t_load();
    const char *p = row_of(id);
    if (!p) return;
    o_get(p, "state", st, sizeof st);
    if (!b_eq(st, "whole") && !b_eq(st, "part")) return;
    for (char *w = going; *w; w++)
        if (b_starts(w, mark)) { b_cpy(w, w + b_len(mark), sizeof going - (unsigned)(w - going)); break; }
    o_get(p, "name", nm, sizeof nm);
    b_cpy(m, "* ", sizeof m);
    b_cat(m, nm, sizeof m);
    b_cat(m, " is here.", sizeof m);
    cli_print(m);
}

/* An event for a terminal. */
static void t_event(void)
{
    char v[80];
    if (o_get(g_ev, "ready", v, sizeof v)) { t_ready(v); return; }
    if (o_get(g_ev, "progress", v, sizeof v)) { t_progress(v); return; }
    if (o_get(g_ev, "added", v, sizeof v)) { t_offered(); return; }
    if (o_get(g_ev, "download", v, sizeof v)) t_loaded();
}

/* A message for a terminal. 1: it was one. */
static int t_message(void)
{
    char cmd[24], v[1100];
    if (!m_get(g_msg, "command", cmd, sizeof cmd)) return 0;
    if (b_eq(cmd, "cli.stop")) {
        t_tag[0] = t_job[0] = t_get[0] = t_added[0] = t_offer[0] = 0;
        t_then = T_NONE;
        t_waits = 0;
        return 1;
    }
    if (b_eq(cmd, "cli.open")) {
        t_cols = cli__num(g_msg, "cols");
        if (t_cols < 30) t_cols = 80;
        t_most = cli__num(g_msg, "most");
        cli__str(g_msg, "colors", v, sizeof v);
        t_colors = b_atoi(v) > 0;
        cli__str(g_msg, "args", v, sizeof v);
        walk_to(v, 1);
        return 1;
    }
    if (b_eq(cmd, "prompt")) {
        char id[24], val[24];
        m_get(g_msg, "prompt_id", id, sizeof id);
        m_get(g_msg, "prompt_value", val, sizeof val);
        if (b_eq(id, "t_drop") && val[0]) drop(b_eq(val, "files"));
        if (b_eq(id, "t_move") && val[0]) { cli_print("Moving."); ask_place(T_MOVE, t_to, "true"); }
        return 1;
    }
    static cli_t c;
    if (!cli_read(g_msg, &c)) return 0;
    if (c.cols >= 30) t_cols = c.cols;
    t_colors = c.colors > 0;
    if (c.ls) { walk_to(c.args, 0); return 1; }
    t_cmd = c;
    if (c.tab) { t_tab(); return 1; }
    cli__str(g_msg, "next", v, sizeof v);
    t_next = v[0] == '1';
    if (!t_next) t_get[0] = 0;
    t_run();
    return 1;
}
