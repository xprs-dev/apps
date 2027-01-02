/* A torrent several people build, on the screens of a phone or a window: who
 * works on it, what was sent and waits, what was changed and taking it back,
 * what this person sent. Included by main.c. Everything is asked of the core
 * (hal_collections: team, requests, accept, refuse, history, undo, move,
 * take_out, sending, stop_sender, sent), which decides what somebody may do. */

static int o_yes(const char *p, const char *k);
static void draw_items(void);
static void draw_file(void);
static void browse(void);
static void reopen_coll(void);
/* The requests and the changes of a torrent as they were read last. */
static char t_reqs[65536], t_past[32768];

static char g_team[8192], g_me[16];        /* who works on the open torrent; what this person is in it */
static int g_open_to_all;                  /* everybody may send files to it */
static unsigned g_n_reqs;                  /* requests waiting in it */
static const char *coll_title_top(void);
static char g_wait_leave[16], g_wait_olds[16], g_wait_team[16], g_wait_reqs[16], g_wait_past[16], g_wait_change[16], g_wait_say[16];
static char g_say_done[120];               /* said when what was asked for is done */
static char g_req[24], g_req_from[24];     /* the request that is open, who sent it */
static char g_req_off[201];                /* its files that are not wanted: '1' */
static char g_undo[80];

static int g_zx;               /* its files are kept in ZX archives here */
static int may_add(void) { return b_eq(g_me, "owner") || b_eq(g_me, "moderator") || b_eq(g_me, "contributor"); }
static int may_decide(void) { return b_eq(g_me, "owner") || b_eq(g_me, "moderator"); }

/* What this person may do with the open torrent, as the page shows it. */
static void team_actions(void)
{
    int own = b_eq(g_role, "own"), in = g_depth > 0 && !g_found;
    hidden("c_add", !own && !may_add());
    hidden("c_submit", own || may_add() || g_private || !g_open_to_all);
    hidden("c_mods", g_private);
    hidden("c_changes", g_private);
    hidden("c_sent", own);
    hidden("c_fmove", !in || g_private || !may_add());
    hidden("c_fremove", !in || g_private || !may_add());
}
static void team_ask(void)
{
    if (g_private || !g_id[0]) return;
    ask(g_wait_team, "team", "id", g_id, 0, 0, 0, 0);
}
/* Another torrent is opened. */
static void team_begin(void)
{
    g_team[0] = 0;
    g_n_reqs = 0;
    g_open_to_all = 0;
    b_cpy(g_me, b_eq(g_role, "own") ? "owner" : "none", sizeof g_me);
    team_actions();
    team_ask();
}

/* The sections of a list, built in g_io. */
static int s_first, s_rows;
static void s_begin(const char *field)
{
    b_cpy(g_io, "{\"type\":\"ui.people.set\",\"field\":\"", sizeof g_io);
    b_cat(g_io, field, sizeof g_io);
    b_cat(g_io, "\",\"sections\":[", sizeof g_io);
    s_first = 1;
}
static void s_title(const char *title)
{
    b_cat(g_io, s_first ? "{\"title\":\"" : "]},{\"title\":\"", sizeof g_io);
    b_jesc(g_io, title, sizeof g_io);
    b_cat(g_io, "\",\"items\":[", sizeof g_io);
    s_first = 0;
    s_rows = 0;
}
static int s_room(void) { return b_len(g_io) + 1500 < sizeof g_io; }
/* One row; [more] is JSON that follows (buttons, chevron), starting with ','. */
static void s_row(const char *id, const char *icon, const char *tint, const char *title, const char *sub, const char *more)
{
    b_cat(g_io, s_rows++ ? ",{\"id\":\"" : "{\"id\":\"", sizeof g_io);
    b_jesc(g_io, id, sizeof g_io);
    b_cat(g_io, "\",\"icon\":\"", sizeof g_io);
    b_cat(g_io, icon, sizeof g_io);
    b_cat(g_io, "\",\"tint\":\"", sizeof g_io);
    b_cat(g_io, tint, sizeof g_io);
    b_cat(g_io, "\",\"title\":\"", sizeof g_io);
    b_jesc(g_io, title, sizeof g_io);
    b_cat(g_io, "\",\"subtitle\":\"", sizeof g_io);
    b_jesc(g_io, sub, sizeof g_io);
    b_cat(g_io, "\"", sizeof g_io);
    b_cat(g_io, more, sizeof g_io);
    b_cat(g_io, "}", sizeof g_io);
}
static void s_end(void)
{
    b_cat(g_io, s_first ? "]}" : "]}]}", sizeof g_io);
    say(g_io);
}
static void s_more(char *d, const char *what, unsigned cap)
{
    if (!what[0]) return;
    if (d[0]) b_cat(d, "  ·  ", cap);
    b_cat(d, what, cap);
}

/* ── Who works on it ───────────────────────────────────────────────────── */

static void draw_mods(void)
{
    static const char *roles[2][3] = {{"moderator", "Moderators", "Moderator"}, {"contributor", "Contributors", "Contributor"}};
    int own = b_eq(g_me, "owner");
    hidden("m_add", !own);
    hidden("m_addc", !may_decide());
    s_begin("m_list");
    s_title("Submissions");
    s_row("open", g_open_to_all ? "groups" : "lock", g_open_to_all ? "teal" : "grey",
          g_open_to_all ? "Open to everyone" : "Disabled",
          g_open_to_all ? "Files require approval by the owner or a moderator" : own ? "Only the team can add files" : "Only the team can add files",
          own ? ",\"chevron\":true" : "");
    for (int r = 0; r < 2; r++) {
        int any = 0;
        for (const char *p = a_first(o_arr(g_team, "rows")); p; p = a_next(p)) {
            char call[24], role[16], until[24] = "", asked[8] = "";
            o_get(p, "call", call, sizeof call);
            o_get(p, "role", role, sizeof role);
            if (!b_eq(role, roles[r][0]) || o_get(p, "until", until, sizeof until) || !s_room()) continue;
            if (!any++) s_title(roles[r][1]);
            o_get(p, "asked", asked, sizeof asked);
            char more[200] = ",\"call\":\"";
            b_cat(more, call, sizeof more);
            b_cat(more, "\"", sizeof more);
            if (own || (may_decide() && r == 1))
                b_cat(more, ",\"buttons\":[{\"icon\":\"close\",\"action\":\"m_remove\",\"tip\":\"Remove\"}]", sizeof more);
            s_row(call, "person", "teal", call, b_eq(asked, "true") ? "Invitation pending" : roles[r][2], more);
        }
    }
    int any = 0;
    for (const char *t = a_first(o_arr(g_team, "stopped")); t; t = a_next(t)) {
        char call[24];
        if (*t != '"' || !wapp_ai__str(t, t + b_len(t), call, sizeof call) || !s_room()) continue;
        if (!any++) s_title("Blocked users");
        s_row("", "block", "orange", call, "Submissions are rejected", "");
    }
    s_end();
}

/* ── What was sent and waits ───────────────────────────────────────────── */

static void reqs_ask(void) { ask(g_wait_reqs, "requests", "id", g_id, 0, 0, 0, 0); }
static const char *req_row(const char *sub)
{
    char s[24];
    for (const char *p = a_first(o_arr(t_reqs, "rows")); p; p = a_next(p)) {
        o_get(p, "sub", s, sizeof s);
        if (b_eq(s, sub)) return p;
    }
    return 0;
}
static void draw_reqs(void)
{
    s_begin("rq_list");
    for (const char *p = a_first(o_arr(t_reqs, "rows")); p && s_room(); p = a_next(p)) {
        char sub[24], from[24], id[32] = "s:", n[16] = "", w[24] = "", words[300] = "", title[200] = "", line[500] = "", pc[8] = "";
        if (s_first) s_title("");
        o_get(p, "sub", sub, sizeof sub);
        o_get(p, "from", from, sizeof from);
        b_cat(id, sub, sizeof id);
        if (o_yes(p, "change")) {
            o_get(p, "files", n, sizeof n);
            o_get(p, "bytes", w, sizeof w);
            o_get(p, "words", words, sizeof words);
            const char *one = a_first(o_arr(p, "rows"));
            if (b_eq(n, "1") && one) {
                char path[300];
                o_get(one, "path", path, sizeof path);
                const char *last = path;
                for (const char *c = path; *c; c++) if (*c == '/' && c[1]) last = c + 1;
                b_cpy(title, last, sizeof title);
            } else if (n[0]) b_files(title, n, sizeof title);
            s_more(line, from, sizeof line);
            if (w[0]) { char sz[24] = ""; b_size(sz, b_atoll(w), sizeof sz); s_more(line, sz, sizeof line); }
            s_more(line, words, sizeof line);
            s_row(id, n[0] ? "folder" : "hourglass_empty", "amber", n[0] ? title : "Receiving", line,
                  n[0] ? ",\"chevron\":true" : "");
            continue;
        }
        /* A single file, as older versions send it. */
        o_get(p, "name", title, sizeof title);
        for (char *c = title; *c; c++) if (*c == '_') *c = ' ';
        o_get(p, "m", words, sizeof words);
        s_more(line, from, sizeof line);
        s_more(line, words, sizeof line);
        struct kind k = kind_of(title);
        if (o_yes(p, "taking")) {
            char more[160] = ",\"progress\":";
            o_get(p, "percent", pc, sizeof pc);
            b_cat(more, pc[0] ? pc : "0", sizeof more);
            b_cat(more, ",\"buttons\":[{\"icon\":\"close\",\"action\":\"s_refuse\",\"tip\":\"Cancel\"}]", sizeof more);
            s_more(line, "accepted, downloading", sizeof line);
            s_row(id, k.icon, k.tint, title, line, more);
        } else {
            s_row(id, k.icon, k.tint, title, line,
                  ",\"buttons\":[{\"icon\":\"check\",\"action\":\"s_accept\",\"tip\":\"Accept\"},"
                  "{\"icon\":\"close\",\"action\":\"s_refuse\",\"tip\":\"Reject\"}]");
        }
    }
    s_end();
}
/* One request: its files, each taken or not. */
static void draw_req(void)
{
    const char *p = req_row(g_req);
    char words[300] = "", n[16] = "", w[24] = "", sz[24] = "", title[60] = "", line[400] = "";
    s_begin("rs_list");
    if (p) {
        o_get(p, "words", words, sizeof words);
        o_get(p, "files", n, sizeof n);
        o_get(p, "bytes", w, sizeof w);
        b_files(title, n, sizeof title);
        b_size(sz, b_atoll(w), sizeof sz);
        s_more(line, sz, sizeof line);
        s_more(line, words, sizeof line);
        s_title("");
        char more[60] = ",\"call\":\"";
        b_cat(more, g_req_from, sizeof more);
        b_cat(more, "\"", sizeof more);
        s_row("", "person", "teal", g_req_from, line, more);
        s_title(title);
        unsigned i = 0;
        for (const char *f = a_first(o_arr(p, "rows")); f && i < 200 && s_room(); f = a_next(f), i++) {
            char path[300], size[24] = "", here[300] = "", id[16] = "r:", sub[500] = "";
            o_get(f, "path", path, sizeof path);
            o_get(f, "size", size, sizeof size);
            sz[0] = 0;
            b_size(sz, b_atoll(size), sizeof sz);
            b_num(id, i, sizeof id);
            const char *last = path;
            for (const char *c = path; *c; c++) if (*c == '/' && c[1]) last = c + 1;
            int off = g_req_off[i] == '1';
            s_more(sub, sz, sizeof sub);
            if (last != path) {
                static char in[300];
                b_cpy(in, "Folder: ", sizeof in);
                b_cat(in, path, sizeof in);
                unsigned at = b_len(in) - b_len(last);
                if (at) in[at - 1] = 0;
                s_more(sub, in, sizeof sub);
            }
            if (o_get(f, "here", here, sizeof here)) s_more(sub, "already in the torrent", sizeof sub);
            if (off) s_more(sub, "excluded", sizeof sub);
            struct kind k = kind_of(path);
            char thumb[600] = "", more[700] = "";
            if (off) b_cpy(more, ",\"dim\":true", sizeof more);
            else if (o_get(f, "thumb", thumb, sizeof thumb)) {
                b_cpy(more, ",\"picture\":\"", sizeof more);
                b_jesc(more, thumb, sizeof more);
                b_cat(more, "\"", sizeof more);
            }
            s_row(id, off ? "close" : k.icon, off ? "grey" : k.tint, last, sub, more);
        }
        if (b_atoi(n) > i) { s_title(""); s_row("", "info", "grey", "List truncated", "Accept applies to all files", ""); }
    }
    s_end();
}
static void open_reqs(void)
{
    g_screen = SC_REQS;
    open_screen("Requests", "Requests");
    nav("Requests");
    draw_reqs();
    reqs_ask();
}
static void open_req(const char *sub)
{
    const char *p = req_row(sub);
    char n[16] = "";
    if (!p || !o_get(p, "files", n, sizeof n)) return;
    b_cpy(g_req, sub, sizeof g_req);
    o_get(p, "from", g_req_from, sizeof g_req_from);
    for (unsigned i = 0; i < 200; i++) g_req_off[i] = '0';
    g_req_off[200] = 0;
    g_screen = SC_REQ;
    open_screen("Request", "Request");
    nav("Request");
    draw_req();
}
/* Accepts what is open: the files that are wanted, into [at] when that is said. */
static void req_accept(const char *at)
{
    static char only[1000];
    unsigned i = 0, off = 0;
    only[0] = 0;
    for (const char *f = a_first(o_arr(req_row(g_req), "rows")); f && i < 200; f = a_next(f), i++) {
        if (g_req_off[i] == '1') { off++; continue; }
        if (only[0]) b_cat(only, ",", sizeof only);
        b_num(only, i, sizeof only);
    }
    if (off == i && i) { snack("Select at least one file"); return; }
    const char *kv[8] = {"id", g_id, "sub", g_req, "only", off ? only : "", "at", at};
    b_cpy(g_say_done, "Added to the torrent", sizeof g_say_done);
    ask_kv(g_wait_change, "accept", kv, 4);
    open_reqs();
}

/* ── What was changed ──────────────────────────────────────────────────── */

static unsigned long long o_num(const char *p, const char *k) { char v[24]; o_get(p, k, v, sizeof v); return b_atoll(v); }
#define PAST_KINDS 5
static const char *past_kinds[PAST_KINDS] = {"added", "updated", "removed", "moved", "described"};
/* How many files the change [p] did that with. Those it replaced are counted
 * among the added ones as well. */
static unsigned long long past_n(const char *p, int kind)
{
    unsigned long long n = o_num(p, past_kinds[kind]);
    return kind ? n : n - o_num(p, "updated");
}
/* Who made it; the owner is named by the role. */
static void past_who(const char *p, char *out, unsigned cap)
{
    if (!o_get(p, "who", out, cap) || !out[0]) b_cpy(out, "Owner", cap);
}
static void past_line(const char *p, char *out, unsigned cap)
{
    char n[16];
    out[0] = 0;
    for (int i = 0; i < PAST_KINDS; i++) {
        unsigned long long some = past_n(p, i);
        if (!some) continue;
        n[0] = 0;
        b_num64(n, some, sizeof n);
        if (out[0]) b_cat(out, ", ", cap);
        b_cat(out, past_kinds[i], cap);
        b_cat(out, " ", cap);
        b_files(out, n, cap);
    }
    if (!out[0]) b_cat(out, "no changes applied", cap);
}
static void draw_past(void)
{
    s_begin("ch_list");
    for (const char *p = a_first(o_arr(t_past, "rows")); p && s_room(); p = a_next(p)) {
        char id[80], who[24], by[24], why[300], when[24], did[200], line[700] = "", title[240], undoes[80], skipped[12];
        if (s_first) s_title("");
        o_get(p, "id", id, sizeof id);
        past_who(p, who, sizeof who);
        o_get(p, "when", when, sizeof when);
        past_line(p, did, sizeof did);
        b_cpy(title, who, sizeof title);
        b_cat(title, " ", sizeof title);
        b_cat(title, did, sizeof title);
        s_more(line, when, sizeof line);
        if (o_yes(p, "folder")) s_more(line, "source folder", sizeof line);
        if (o_get(p, "undoes", undoes, sizeof undoes) && undoes[0]) s_more(line, "reverted a change", sizeof line);
        if (o_get(p, "by", by, sizeof by) && by[0]) { char t[50] = "accepted by "; b_cat(t, by, sizeof t); s_more(line, t, sizeof line); }
        if (o_get(p, "skipped", skipped, sizeof skipped)) { b_cat(skipped, " not applied", sizeof skipped); s_more(line, skipped, sizeof line); }
        if (o_get(p, "why", why, sizeof why)) s_more(line, why, sizeof line);
        if (o_yes(p, "waits")) s_more(line, "pending owner signature", sizeof line);
        s_row(id, "history", "grey", title, line,
              may_add() && o_yes(p, "undo") ? ",\"buttons\":[{\"icon\":\"undo\",\"action\":\"ch_undo\",\"tip\":\"Undo\"}]" : "");
    }
    s_end();
}
static void past_ask(void) { ask(g_wait_past, "history", "id", g_id, 0, 0, 0, 0); }

/* ── What this person sent ─────────────────────────────────────────────── */

static void draw_sent(void)
{
    static char list[16384];
    char req[160] = "{\"op\":\"sent\",\"id\":\"";
    b_cat(req, g_id, sizeof req);
    b_cat(req, "\"}", sizeof req);
    int n = hal_collections(req, b_len(req), list, sizeof list - 1);
    list[n > 0 ? n : 0] = 0;
    s_begin("sn_list");
    for (const char *p = a_first(list); p && s_room(); p = a_next(p)) {
        char name[200], st[16], size[24] = "", why[300], line[500] = "", files[16] = "", safe[8] = "";
        if (s_first) s_title("");
        o_get(p, "name", name, sizeof name);
        o_get(p, "state", st, sizeof st);
        o_get(p, "size", size, sizeof size);
        int yes = b_eq(st, "accepted") || b_eq(st, "part"), no = b_eq(st, "refused");
        s_more(line, b_eq(st, "part") ? "partially accepted" : yes ? "accepted" : no ? "rejected" : "pending review", sizeof line);
        if (o_get(p, "files", files, sizeof files)) { char t[40] = ""; b_files(t, files, sizeof t); s_more(line, t, sizeof line); }
        { char t[24] = ""; b_size(t, b_atoll(size), sizeof t); s_more(line, t, sizeof line); }
        if (o_get(p, "why", why, sizeof why)) s_more(line, why, sizeof line);
        if (yes) s_more(line, o_get(p, "safe", safe, sizeof safe) && b_eq(safe, "true") ? "available from other devices" : "only source, do not delete", sizeof line);
        s_row("", yes ? "check" : no ? "close" : "hourglass_empty", yes ? "green" : no ? "orange" : "amber", name, line, "");
    }
    s_end();
}

/* ── Changing it ───────────────────────────────────────────────────────── */

static char g_what[512];       /* the file or folder a question is about */
static void ask_move(const char *path)
{
    b_cpy(g_what, path, sizeof g_what);
    unsigned n = b_len(g_what);
    if (n && g_what[n - 1] == '/') g_what[n - 1] = 0;
    b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"mv_to\",\"title\":\"Rename or move\","
                "\"body\":\"Enter the path and name within the torrent. The change applies to all followers.\","
                "\"input\":{\"hint\":\"Folder/Name\",\"max\":400,\"value\":\"", sizeof g_io);
    b_jesc(g_io, g_what, sizeof g_io);
    b_cat(g_io, "\"},\"confirm\":\"Save\"}", sizeof g_io);
    say(g_io);
}
static void ask_remove(const char *path, int folder)
{
    b_cpy(g_what, path, sizeof g_what);
    b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"rm_ok\",\"title\":\"Remove from the torrent?\",\"body\":\"", sizeof g_io);
    b_cat(g_io, folder ? "The folder and its contents will be removed from the torrent. " : "The file will be removed from the torrent. ", sizeof g_io);
    b_cat(g_io, "Local files are not deleted. This change can be undone.\",\"confirm\":\"Remove\"}", sizeof g_io);
    say(g_io);
}

static void ask_keep(void)
{
    b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"kp_do\",\"title\":\"Storage\",\"body\":\"", sizeof g_io);
    b_cat(g_io, g_zx ? "Current format: ZX archives. Extraction temporarily requires additional disk space equal to the size of the torrent. The archives are deleted afterwards."
                     : "Current format: folders. Conversion to ZX archives requires additional disk space equal to the size of the torrent. Your original files are not deleted.", sizeof g_io);
    b_cat(g_io, " Export writes the complete torrent to a single file that can be imported on another device without a network connection.\",\"chips\":[", sizeof g_io);
    b_cat(g_io, g_zx ? "{\"label\":\"Extract to folders\",\"value\":\"folder\"},{\"label\":\"Free unused space\",\"value\":\"room\"},"
                     : "{\"label\":\"Convert to ZX archives\",\"value\":\"zx\"},", sizeof g_io);
    b_cat(g_io, "{\"label\":\"Export\",\"value\":\"save\"}]}", sizeof g_io);
    say(g_io);
}
static void pick(int why, const char *mode, const char *title);

/* ── Answers, events, commands ─────────────────────────────────────────── */

/* The list on the page of the torrent is older than what was changed since. */
static int g_stale;
static void reopen_coll(void);
static void back_to_coll(void)
{
    reopen_coll();
    if (g_stale) { g_stale = 0; browse(); }
}
static void team_reload(void)
{
    if (g_screen != SC_COLL) g_stale = 1;
    if (g_screen == SC_COLL && !g_wait_browse[0]) browse();
    else if (g_screen == SC_REQS && !g_wait_reqs[0]) reqs_ask();
    else if (g_screen == SC_CHANGES && !g_wait_past[0]) past_ask();
    else if (g_screen == SC_SENT) draw_sent();
    if (!g_wait_team[0]) team_ask();
}
/* 1: [tag] was one of these. */
static int team_ready(const char *tag)
{
    if (g_wait_team[0] && b_eq(tag, g_wait_team)) {
        g_wait_team[0] = 0;
        if (take(tag, g_team, sizeof g_team)) {
            char e[200];
            if (o_get(g_team, "error", e, sizeof e)) { g_team[0] = 0; return 1; }
            o_get(g_team, "me", g_me, sizeof g_me);
            g_open_to_all = o_yes(g_team, "open");
            if (g_screen == SC_COLL || g_screen == SC_FILE) team_actions();
            if (g_screen == SC_FILE) draw_file();
            if (g_screen == SC_MODS) draw_mods();
            if (may_decide() && !g_wait_reqs[0]) reqs_ask();
        }
        return 1;
    }
    if (g_wait_reqs[0] && b_eq(tag, g_wait_reqs)) {
        g_wait_reqs[0] = 0;
        if (take(tag, t_reqs, sizeof t_reqs) && !failed(t_reqs)) {
            unsigned was = g_n_reqs;
            g_n_reqs = 0;
            for (const char *p = a_first(o_arr(t_reqs, "rows")); p; p = a_next(p)) g_n_reqs++;
            if (g_screen == SC_REQS) draw_reqs();
            else if (g_screen == SC_COLL && was != g_n_reqs) draw_items();
        }
        return 1;
    }
    if (g_wait_leave[0] && b_eq(tag, g_wait_leave)) {
        char r[2048], n[12] = "", bytes[24] = "", sz[24] = "", files[40] = "";
        g_wait_leave[0] = 0;
        if (!take(tag, r, sizeof r) || failed(r)) return 1;
        int only = o_get(r, "only", n, sizeof n) && b_atoi(n) > 0, own = b_eq(g_role, "own");
        b_cpy(g_io, only ? "{\"type\":\"ui.prompt\",\"id\":\"zx_rm\",\"title\":\"Remove " :
                           "{\"type\":\"ui.prompt\",\"id\":\"zx_rmd\",\"title\":\"Remove ", sizeof g_io);
        b_jesc(g_io, coll_title_top(), sizeof g_io);
        b_cat(g_io, "?\",\"body\":\"", sizeof g_io);
        if (own) b_cat(g_io, "The torrent will no longer be shared from this device. ", sizeof g_io);
        if (only) {
            o_get(r, "only_bytes", bytes, sizeof bytes);
            b_size(sz, b_atoll(bytes), sizeof sz);
            b_files(files, n, sizeof files);
            b_cat(g_io, files, sizeof g_io);
            b_cat(g_io, " (", sizeof g_io);
            b_cat(g_io, sz, sizeof g_io);
            b_cat(g_io, b_eq(n, "1") ? ") is stored only in the ZX archives of this torrent. Extract writes it to the torrent folder first. Delete removes it permanently.\","
                                     : ") are stored only in the ZX archives of this torrent. Extract writes them to the torrent folder first. Delete removes them permanently.\",", sizeof g_io);
            b_cat(g_io, "\"chips\":[{\"label\":\"Extract and remove\",\"value\":\"extract\"},"
                        "{\"label\":\"Delete\",\"value\":\"delete\"}]}", sizeof g_io);
        } else {
            b_cat(g_io, "The ZX archives of the torrent will be deleted. The original files are not deleted.\",\"confirm\":\"Remove\"}", sizeof g_io);
        }
        say(g_io);
        return 1;
    }
    if (g_wait_olds[0] && b_eq(tag, g_wait_olds)) {
        static char r[16384];
        g_wait_olds[0] = 0;
        if (!take(tag, r, sizeof r) || failed(r)) return 1;
        const char *p = a_first(o_arr(r, "rows"));
        if (!p) { snack("No previous versions available"); return 1; }
        b_cpy(g_io, "{\"type\":\"ui.prompt\",\"id\":\"old_back\",\"title\":\"Version history\","
                    "\"body\":\"Select the version to restore. This change can be undone.\",\"chips\":[", sizeof g_io);
        for (int n = 0; p && n < 8; p = a_next(p), n++) {
            char sha[72], size[24], when[24], sz[24] = "";
            o_get(p, "sha", sha, sizeof sha);
            o_get(p, "size", size, sizeof size);
            o_get(p, "when", when, sizeof when);
            b_size(sz, b_atoll(size), sizeof sz);
            if (n) b_cat(g_io, ",", sizeof g_io);
            b_cat(g_io, "{\"label\":\"", sizeof g_io);
            b_cat(g_io, when, sizeof g_io);
            b_cat(g_io, "  \u00b7  ", sizeof g_io);
            b_cat(g_io, sz, sizeof g_io);
            b_cat(g_io, "\",\"value\":\"", sizeof g_io);
            b_cat(g_io, sha, sizeof g_io);
            b_cat(g_io, "\"}", sizeof g_io);
        }
        b_cat(g_io, "]}", sizeof g_io);
        say(g_io);
        return 1;
    }
    if (g_wait_past[0] && b_eq(tag, g_wait_past)) {
        g_wait_past[0] = 0;
        if (take(tag, t_past, sizeof t_past) && !failed(t_past) && g_screen == SC_CHANGES) draw_past();
        return 1;
    }
    if (g_wait_say[0] && b_eq(tag, g_wait_say)) {
        char r[400];
        g_wait_say[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) snack(g_say_done);
        load_list();
        if (g_screen == SC_LIST) draw_list();
        team_ask();
        return 1;
    }
    if (g_wait_change[0] && b_eq(tag, g_wait_change)) {
        static char r[4096];
        g_wait_change[0] = 0;
        if (take(tag, r, sizeof r) && !failed(r)) {
            char n[12] = "", one[300] = "";
            if (o_get(r, "skipped", n, sizeof n)) {
                const char *t = a_first(o_arr(r, "some"));
                if (t && *t == '"') wapp_ai__str(t, t + b_len(t), one, sizeof one);
                show_text("Some changes were not applied", one, one);
            } else {
                snack(g_say_done);
            }
            if (g_screen == SC_FILE && !g_wait_desc[0]) ask(g_wait_desc, "describe", "id", g_id, "path", g_fpath, 0, 0);
        }
        load_list();
        team_reload();
        return 1;
    }
    return 0;
}
/* 1: the event in g_ev was one of these. */
static int team_event(void)
{
    char id[80], name[200], n[16] = "", t[300];
    if (o_get(g_ev, "team", id, sizeof id)) {
        load_list();
        if (g_screen == SC_LIST) draw_list();
        else if (b_eq(id, g_id)) team_reload();
        return 1;
    }
    if (o_get(g_ev, "added", id, sizeof id) && o_get(g_ev, "name", name, sizeof name)) {
        o_get(g_ev, "files", n, sizeof n);
        t[0] = 0;
        b_cat(t, o_yes(g_ev, "waiting") ? "Submitted for approval: " : "Added: ", sizeof t);
        b_cat(t, name, sizeof t);
        b_cat(t, ", ", sizeof t);
        b_files(t, n, sizeof t);
        snack(t);
        if (b_eq(id, g_id)) team_reload();
        return 1;
    }
    if (o_get(g_ev, "sent", name, sizeof name) && o_get(g_ev, "state", n, sizeof n)) {
        if (g_screen == SC_SENT) draw_sent();
        return 1;
    }
    return 0;
}
static int is_team_screen(int s) { return s == SC_MODS || s == SC_REQS || s == SC_CHANGES || s == SC_SENT; }

/* 1: the prompt [id] was one of these. */
static int team_prompt(const char *id)
{
    char in[420] = "";
    m_get(g_msg, "prompt_input", in, sizeof in);
    if (b_eq(id, "m_who") || b_eq(id, "m_whoc")) {
        if (!in[0]) return 1;
        for (char *c = in; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
        const char *kv[6] = {"id", g_id, "who", in, "role", b_eq(id, "m_who") ? "mod" : "member"};
        b_cpy(g_say_done, b_eq(id, "m_who") ? "Invitation sent" : "Contributor added", sizeof g_say_done);
        ask_kv(g_wait_say, "appoint", kv, 3);
        return 1;
    }
    if (b_eq(id, "old_back")) {
        char sha[72] = "";
        m_get(g_msg, "prompt_value", sha, sizeof sha);
        if (!sha[0]) return 1;
        b_cpy(g_say_done, "Version restored", sizeof g_say_done);
        ask(g_wait_change, "bring_back", "id", g_id, "path", g_fpath, "sha", sha);
        return 1;
    }
    if (b_eq(id, "kp_do")) {
        char v[12] = "";
        m_get(g_msg, "prompt_value", v, sizeof v);
        if (b_eq(v, "save")) { pick(PICK_SAVE, "folder", "Select the destination folder"); return 1; }
        if (b_eq(v, "room")) {
            b_cpy(g_say_done, "Unused space released", sizeof g_say_done);
            ask(g_wait_say, "free_room", "id", g_id, 0, 0, 0, 0);
        } else if (v[0]) {
            b_cpy(g_say_done, b_eq(v, "zx") ? "Creating ZX archives" : "Extracting files", sizeof g_say_done);
            ask(g_wait_say, "keep_files", "id", g_id, "zx", b_eq(v, "zx") ? "true" : "false", 0, 0);
        }
        return 1;
    }
    if (b_eq(id, "sd_all")) {
        char v[12] = "";
        m_get(g_msg, "prompt_value", v, sizeof v);
        if (!v[0]) return 1;
        b_cpy(g_say_done, b_eq(v, "all") ? "Open to everyone" : "Disabled", sizeof g_say_done);
        ask(g_wait_say, "sending", "id", g_id, "on", b_eq(v, "all") ? "true" : "false", 0, 0);
        return 1;
    }
    if (b_eq(id, "rf_why")) {
        b_cpy(g_say_done, "Rejected", sizeof g_say_done);
        ask(g_wait_say, "refuse", "id", g_id, "sub", g_req, "note", in);
        open_reqs();
        return 1;
    }
    if (b_eq(id, "rs_at")) { req_accept(in); return 1; }
    if (b_eq(id, "rs_stop")) {
        b_cpy(g_say_done, "User blocked", sizeof g_say_done);
        ask(g_wait_say, "stop_sender", "id", g_id, "who", g_req_from, 0, 0);
        open_reqs();
        return 1;
    }
    if (b_eq(id, "un_ok")) {
        b_cpy(g_say_done, "Change reverted", sizeof g_say_done);
        ask(g_wait_change, "undo", "id", g_id, "change", g_undo, 0, 0);
        return 1;
    }
    if (b_eq(id, "mv_to")) {
        if (!in[0] || b_eq(in, g_what)) return 1;
        b_cpy(g_say_done, "Saved", sizeof g_say_done);
        ask(g_wait_change, "move", "id", g_id, "path", g_what, "to", in);
        reopen_coll();
        return 1;
    }
    if (b_eq(id, "rm_ok")) {
        b_cpy(g_say_done, "Removed from the torrent", sizeof g_say_done);
        ask(g_wait_change, "take_out", "id", g_id, "path", g_what, 0, 0);
        reopen_coll();
        return 1;
    }
    return 0;
}
/* 1: the command was one of these. */
static int team_command(const char *cmd)
{
    char id[90];
    if (b_eq(cmd, "c_mods")) {
        g_screen = SC_MODS;
        open_screen("Team", "Team");
        nav("Team");
        draw_mods();
        team_ask();
        return 1;
    }
    if (b_eq(cmd, "one_open")) { pick(PICK_OPEN, "file", "Select an exported torrent"); return 1; }
    if (b_eq(cmd, "c_changes")) {
        g_screen = SC_CHANGES;
        open_screen("Changes", "Changes");
        nav("Changes");
        t_past[0] = 0;
        draw_past();
        past_ask();
        return 1;
    }
    if (b_eq(cmd, "c_sent")) {
        g_screen = SC_SENT;
        open_screen("Sent", "My submissions");
        nav("My submissions");
        draw_sent();
        return 1;
    }
    if (b_eq(cmd, "c_fmove")) { ask_move(g_prefix); return 1; }
    if (b_eq(cmd, "c_fremove")) { ask_remove(g_prefix, 1); return 1; }
    if (b_eq(cmd, "f_move")) { ask_move(g_fpath); return 1; }
    if (b_eq(cmd, "f_remove")) { ask_remove(g_fpath, 0); return 1; }
    if (g_screen == SC_MODS) {
        if (b_eq(cmd, "m_list_tap") && m_get(g_msg, "m_list_id", id, sizeof id) && b_eq(id, "open") && b_eq(g_me, "owner")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"sd_all\",\"title\":\"Submissions\","
                "\"body\":\"Submitted files are listed under Requests and require approval by the owner or a moderator. Contributors can add files without approval.\","
                "\"chips\":[{\"label\":\"Disabled\",\"value\":\"none\"},{\"label\":\"Everyone\",\"value\":\"all\"}]}");
            return 1;
        }
        if (b_eq(cmd, "m_add")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"m_who\",\"title\":\"Add moderator\","
                "\"body\":\"Moderators can edit the torrent, review requests and add contributors. Enter the callsign.\","
                "\"input\":{\"hint\":\"X1...\",\"max\":20},\"confirm\":\"Add\"}");
            return 1;
        }
        if (b_eq(cmd, "m_addc")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"m_whoc\",\"title\":\"Add contributor\","
                "\"body\":\"Contributors can add files and edit the files they added. Enter the callsign.\","
                "\"input\":{\"hint\":\"X1...\",\"max\":20},\"confirm\":\"Add\"}");
            return 1;
        }
        if (b_eq(cmd, "m_remove") && m_get(g_msg, "m_list_id", id, sizeof id) && id[0]) {
            act("dismiss", "who", id);
            snack("Removed from the team");
            team_ask();
            return 1;
        }
    }
    if (g_screen == SC_REQS && m_get(g_msg, "rq_list_id", id, sizeof id) && b_starts(id, "s:")) {
        if (b_eq(cmd, "rq_list_tap")) { open_req(id + 2); return 1; }
        if (b_eq(cmd, "s_accept")) { ask(g_wait_accept, "accept", "id", g_id, "sub", id + 2, 0, 0); return 1; }
        if (b_eq(cmd, "s_refuse")) { act("refuse", "sub", id + 2); snack("Rejected"); reqs_ask(); return 1; }
    }
    if (g_screen == SC_REQ) {
        if (b_eq(cmd, "rs_list_tap") && m_get(g_msg, "rs_list_id", id, sizeof id) && b_starts(id, "r:")) {
            unsigned i = b_atoi(id + 2);
            if (i < 200) g_req_off[i] = g_req_off[i] == '1' ? '0' : '1';
            draw_req();
            return 1;
        }
        if (b_eq(cmd, "rs_yes")) { req_accept(""); return 1; }
        if (b_eq(cmd, "rs_into")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"rs_at\",\"title\":\"Accept into folder\","
                "\"body\":\"Enter the destination folder for the selected files.\","
                "\"input\":{\"hint\":\"Folder\",\"max\":300},\"confirm\":\"Accept\"}");
            return 1;
        }
        if (b_eq(cmd, "rs_no")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"rf_why\",\"title\":\"Reject request\","
                "\"body\":\"The sender is notified.\","
                "\"input\":{\"hint\":\"Reason (optional)\",\"max\":60,\"optional\":true},\"confirm\":\"Reject\"}");
            return 1;
        }
        if (b_eq(cmd, "rs_block")) {
            say("{\"type\":\"ui.prompt\",\"id\":\"rs_stop\",\"title\":\"Block user?\","
                "\"body\":\"Pending requests from this user are rejected and further submissions are ignored.\",\"confirm\":\"Block\"}");
            return 1;
        }
    }
    if (g_screen == SC_CHANGES && b_eq(cmd, "ch_undo") && m_get(g_msg, "ch_list_id", g_undo, sizeof g_undo) && g_undo[0]) {
        say("{\"type\":\"ui.prompt\",\"id\":\"un_ok\",\"title\":\"Undo this change?\","
            "\"body\":\"The previous state is restored, except for files that were modified later.\",\"confirm\":\"Undo\"}");
        return 1;
    }
    return 0;
}
