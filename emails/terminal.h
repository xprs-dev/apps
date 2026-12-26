/* The Emails wapp in a terminal (apps/wapps.md 6.1): included by main.c, whose
 * mail, folders and sending it uses. The folders are the wapp's own; a mail is
 * named by when it came; a mail is written line by line and goes only after a
 * yes. What is read here is shown as it was written: Markdown stays Markdown,
 * and whoever gets a mail written here sees it formatted. */

/* ── what is kept between logins ───────────────────────────────────────
 *
 * The mails themselves are read back from the archives at each login. Kept
 * here is only what was done with them, a line each: the id of a mail, and its
 * folder when that is not where it arrived ("x": deleted for good). No
 * subject, no address, no words. */

static const char MARKS[] = "marks";
static sb_t g_marks;

static void marks_load(void)
{
    uint32_t n = hal_kv_size(MARKS, sizeof MARKS - 1);
    sb_clear(&g_marks);
    if (!n) return;
    sb_reserve(&g_marks, n + 1);
    n = hal_kv_get(MARKS, sizeof MARKS - 1, g_marks.p, n);
    g_marks.n = n;
    g_marks.p[n] = 0;
    /* A line that begins with + is a folder of the person's own. */
    for (const char *l = sb_str(&g_marks); *l;) {
        size_t k = strcspn(l, "\n");
        if (*l == '+' && k > 1) {
            sb_t nm = {0}, p = {0};
            sb_putn(&nm, l + 1, k - 1);
            sb_putc(&p, '[');
            sb_jsonz(&p, sb_str(&nm));
            sb_puts(&p, ",0]");
            db_exec("INSERT OR IGNORE INTO folders (name, ts) VALUES (?, ?)", &p);
            sb_free(&nm);
            sb_free(&p);
        }
        l += k;
        if (*l) l++;
    }
}

/* What was done with the mail [id]: 0 nothing, 1 read, with its folder in
 * [folder] when it is not where it arrived. */
static int marked(const char *id, char *folder, size_t cap)
{
    size_t n = strlen(id);
    folder[0] = 0;
    if (!n || !g_marks.n) return 0;
    for (const char *l = sb_str(&g_marks); *l;) {
        size_t k = strcspn(l, "\n");
        if (k >= n && memcmp(l, id, n) == 0 && (k == n || l[n] == ' ')) {
            if (k > n + 1) {
                size_t f = k - n - 1;
                if (f >= cap) f = cap - 1;
                memcpy(folder, l + n + 1, f);
                folder[f] = 0;
            }
            return 1;
        }
        l += k;
        if (*l) l++;
    }
    return 0;
}

static void marks_save(void)
{
    sb_t rows = {0}, b = {0}, t = {0}, f = {0}, me = {0};
    db_query("SELECT name FROM folders ORDER BY name LIMIT 50", 0, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n, *o;
    while ((o = next_obj(&it, e)) != 0) {
        get_s(o, e, "name", &t);
        sb_putc(&b, '+');
        sb_puts(&b, sb_str(&t));
        sb_putc(&b, '\n');
    }
    /* Only what an archive will hand over again (`gateway` is empty for what
     * was written here): a draft is not. */
    db_query("SELECT id, folder, me FROM mail WHERE gateway <> '' AND"
             " (unread = 0 OR folder <> 'inbox') ORDER BY ts DESC LIMIT 900", 0, &rows);
    it = sb_str(&rows);
    e = it + rows.n;
    while ((o = next_obj(&it, e)) != 0) {
        get_s(o, e, "id", &t);
        get_s(o, e, "folder", &f);
        get_s(o, e, "me", &me);
        sb_puts(&b, sb_str(&t));
        if (!eq(sb_str(&f), me.n ? "sent" : "inbox")) {
            sb_putc(&b, ' ');
            sb_puts(&b, sb_str(&f));
        }
        sb_putc(&b, '\n');
    }
    if (b.n) hal_kv_set(MARKS, sizeof MARKS - 1, sb_str(&b), (uint32_t)b.n);
    else hal_kv_delete(MARKS, sizeof MARKS - 1);
    sb_clear(&g_marks);
    sb_putn(&g_marks, sb_str(&b), b.n);
    sb_free(&rows);
    sb_free(&b);
    sb_free(&t);
    sb_free(&f);
    sb_free(&me);
}

/* ── printing ──────────────────────────────────────────────────────── */

/* [s] as lines, each whole however long: cli_print takes a couple of thousand
 * bytes, so a longer one is cut at a space. */
static void print_text(const char *s)
{
    for (;;) {
        size_t n = strcspn(s, "\n"), left = n;
        const char *p = s;
        do {
            size_t k = left;
            if (k > 1000) {
                k = 1000;
                while (k > 600 && p[k] != ' ') k--;
                if (p[k] != ' ') {
                    k = 1000;
                    while (k > 900 && ((unsigned char)p[k] & 0xC0) == 0x80) k--;
                }
            }
            char line[1004];
            memcpy(line, p, k);
            line[k] = 0;
            if (k && line[k - 1] == '\r') line[k - 1] = 0;
            cli_print(line);
            p += k;
            left -= k;
            if (left && *p == ' ') { p++; left--; }
        } while (left);
        s += n;
        if (!*s) return;
        s++;
    }
}

static void print_pair(const char *label, const char *value)
{
    if (!value[0]) return;
    sb_t b = {0};
    sb_puts(&b, label);
    sb_puts(&b, value);
    print_text(sb_str(&b));
    sb_free(&b);
}

/* When a mail came, as it is named: the time today, the day before it else. */
static void moment_name(sb_t *b, long long ts)
{
    cli_moment m = cli_moment_of((unsigned long long)ts);
    cli_moment now = cli_moment_of((unsigned long long)hal_time_epoch());
    if (!eq(m.day, now.day)) { sb_puts(b, m.day); sb_putc(b, ' '); }
    sb_puts(b, m.time);
}

/* "Ann Example: Lunch at nine?" */
static void mail_line(sb_t *b, const char *o, const char *e)
{
    sb_t t = {0}, why = {0}, f = {0};
    int ours = is_ours(o, e);
    get_s(o, e, "name", &t);
    if (ours || !t.n) get_s(o, e, "peer", &t);
    if (ours) sb_puts(b, "to ");
    sb_puts(b, t.n ? sb_str(&t) : "nobody yet");
    sb_puts(b, ": ");
    get_s(o, e, "subject", &t);
    if (t.n) {
        sb_puts(b, sb_str(&t));
    } else {
        sb_t w = {0};
        get_s(o, e, "body", &t);
        first_words(&w, sb_str(&t), 60);
        sb_puts(b, w.n ? sb_str(&w) : "(no subject)");
        sb_free(&w);
    }
    get_s(o, e, "why", &why);
    get_s(o, e, "folder", &f);
    if (why.n && eq(sb_str(&f), "outbox")) {
        sb_puts(b, " (not sent: ");
        sb_puts(b, sb_str(&why));
        sb_putc(b, ')');
    }
    sb_free(&why);
    sb_free(&f);
    sb_free(&t);
}

#define MAIL_COLUMNS "id, folder, me, peer, subject, substr(body, 1, 200) AS body, ts, unread, name, why"

/* ── folders ───────────────────────────────────────────────────────── */

static int same_name(const char *a, const char *b) { return has_prefix(a, b) && !a[strlen(b)]; }

/* The folder a person calls [name], as it is kept; "" for none. */
static void folder_called(const char *name, char *out, size_t cap)
{
    out[0] = 0;
    for (unsigned i = 0; i < sizeof FIXED / sizeof FIXED[0]; i++)
        if (same_name(name, FIXED[i])) { cpy(out, FIXED[i], cap); return; }
    sb_t rows = {0}, t = {0};
    db_query("SELECT name FROM folders ORDER BY name LIMIT 50", 0, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n, *o;
    while (!out[0] && (o = next_obj(&it, e)) != 0) {
        char low[40];
        get_s(o, e, "name", &t);
        cpy(low, sb_str(&t), sizeof low);
        for (char *p = low; *p; p++) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 32);
        if (!t.n || !same_name(name, low) || t.n + 3 > cap) continue;
        cpy(out, "f:", cap);
        strncat(out, sb_str(&t), cap - 3);
    }
    sb_free(&rows);
    sb_free(&t);
}

static void ls_folder(const char *id, const char *name, const sb_t *all, const sb_t *unread)
{
    sb_t b = {0};
    long long n = unread_in(all, id), u = unread_in(unread, id);
    if (u) { put_num(&b, u); sb_puts(&b, " unread, "); }
    put_num(&b, n);
    sb_puts(&b, n == 1 ? " message" : " messages");
    cli_ls_row(name, 1, "folder", "", sb_str(&b), u > 0);
    sb_free(&b);
}

static void ls_root(void)
{
    sb_t all = {0}, unread = {0}, own = {0}, t = {0}, id = {0};
    db_query("SELECT folder, COUNT(*) AS n FROM mail GROUP BY folder", 0, &all);
    db_query("SELECT folder, COUNT(*) AS n FROM mail WHERE unread = 1 GROUP BY folder", 0, &unread);
    db_query("SELECT name FROM folders ORDER BY name LIMIT 50", 0, &own);
    cli_ls_begin();
    for (unsigned i = 0; i < sizeof FIXED / sizeof FIXED[0]; i++)
        ls_folder(FIXED[i], FIXED[i], &all, &unread);
    const char *it = sb_str(&own), *e = it + own.n, *o;
    while ((o = next_obj(&it, e)) != 0) {
        get_s(o, e, "name", &t);
        sb_clear(&id);
        sb_puts(&id, "f:");
        sb_puts(&id, sb_str(&t));
        ls_folder(sb_str(&id), sb_str(&t), &all, &unread);
    }
    cli_ls_end();
    sb_free(&all);
    sb_free(&unread);
    sb_free(&own);
    sb_free(&t);
    sb_free(&id);
}

/* The mails in [rows], oldest first; [with_folder]: named with their folder. */
static int ls_mails(const sb_t *rows, int with_folder)
{
    sb_t nm = {0}, info = {0}, f = {0};
    const char *it = sb_str(rows), *e = it + rows->n, *o;
    int n = 0;
    cli_ls_begin();
    while ((o = next_obj(&it, e)) != 0) {
        int fresh = get_n(o, e, "unread") != 0;
        sb_clear(&nm);
        sb_clear(&info);
        if (with_folder) {
            get_s(o, e, "folder", &f);
            sb_puts(&nm, strncmp(sb_str(&f), "f:", 2) == 0 ? sb_str(&f) + 2 : sb_str(&f));
            sb_putc(&nm, '/');
        }
        moment_name(&nm, get_n(o, e, "ts"));
        mail_line(&info, o, e);
        cli_ls_row(sb_str(&nm), 0, fresh ? "new" : "read", "", sb_str(&info), fresh);
        n++;
    }
    cli_ls_end();
    sb_free(&nm);
    sb_free(&info);
    sb_free(&f);
    return n;
}

static void do_ls(const char *path)
{
    if (!path[0]) { ls_root(); return; }
    char folder[40];
    folder_called(path, folder, sizeof folder);
    if (!folder[0]) { cli_ls_none(); return; }
    if (eq(folder, "inbox")) check_mail();
    sb_t p = {0}, rows = {0};
    sb_putc(&p, '[');
    sb_jsonz(&p, folder);
    sb_putc(&p, ']');
    /* The newest last, where the eye is. */
    db_query("SELECT * FROM (SELECT " MAIL_COLUMNS " FROM mail WHERE folder = ?"
             " ORDER BY ts DESC LIMIT 100) ORDER BY ts", &p, &rows);
    ls_mails(&rows, 0);
    sb_free(&p);
    sb_free(&rows);
}

/* ── which mail ────────────────────────────────────────────────────── */

/* The mail [args] begins with ("13:23:59", "2026-12-21 13:23:59", with an
 * address after it when two came in that second): its id, and what follows in
 * [rest]. 0 when there is none, and it was said. */
static int which(const char *args, char *id, size_t cap, const char **rest)
{
    char day[11], time[9];
    id[0] = 0;
    if (!cli_when(args, day, time, rest)) {
        cli_print("Which message? Type its time like 13:23:59, or with the date like 2026-12-21 13:23:59. ls inbox shows them.");
        return 0;
    }
    if (!day[0]) cpy(day, cli_moment_of((unsigned long long)hal_time_epoch()).day, sizeof day);
    long long from = (long long)cli_day_start(day);
    if (!from) { cli_print("That is not a date."); return 0; }
    from += ((time[0] - '0') * 10 + time[1] - '0') * 3600 + ((time[3] - '0') * 10 + time[4] - '0') * 60;
    if (time[5]) from += (time[6] - '0') * 10 + time[7] - '0';
    sb_t p = {0}, rows = {0}, t = {0}, who = {0};
    sb_putc(&p, '[');
    put_num(&p, from);
    sb_putc(&p, ',');
    put_num(&p, from + (time[5] ? 1 : 60));
    sb_putc(&p, ']');
    db_query("SELECT " MAIL_COLUMNS " FROM mail WHERE ts >= ? AND ts < ? AND folder <> 'x'"
             " ORDER BY ts LIMIT 20", &p, &rows);
    /* An address after the time picks among them. */
    size_t k = strcspn(*rest, " ");
    if (memchr(*rest, '@', k)) sb_putn(&who, *rest, k);
    int n = 0, picked = 0;
    const char *it = sb_str(&rows), *e = it + rows.n, *o;
    while ((o = next_obj(&it, e)) != 0) {
        n++;
        get_s(o, e, "peer", &t);
        int fits = who.n && eq(sb_str(&t), sb_str(&who));
        if (!id[0] || (fits && !picked)) {
            get_s(o, e, "id", &t);
            cpy(id, sb_str(&t), cap);
            picked = fits;
        }
    }
    if (n > 1 && picked) {
        *rest += k;
        while (**rest == ' ') (*rest)++;
    } else if (n > 1) {
        cli_print("More than one message came at this time. Type the address after it, as in this list:");
        it = sb_str(&rows);
        while ((o = next_obj(&it, e)) != 0) {
            sb_t l = {0};
            moment_name(&l, get_n(o, e, "ts"));
            sb_putc(&l, ' ');
            get_s(o, e, "peer", &t);
            sb_puts(&l, sb_str(&t));
            sb_puts(&l, "  ");
            get_s(o, e, "subject", &t);
            sb_puts(&l, sb_str(&t));
            print_text(sb_str(&l));
            sb_free(&l);
        }
        id[0] = 0;
    } else if (!n) {
        cli_print("There is no message with that time. ls inbox shows them.");
    }
    sb_free(&p);
    sb_free(&rows);
    sb_free(&t);
    sb_free(&who);
    return id[0] != 0;
}

/* The mail a command without a time means: the one read last. */
static int which_or_last(const char *args, char *id, size_t cap, const char **rest)
{
    if (!args[0] && g_sel[0]) { cpy(id, g_sel, cap); *rest = args; return 1; }
    return which(args, id, cap, rest);
}

/* ── reading ───────────────────────────────────────────────────────── */

static char g_showing[24];        /* the mail to print once it is here */

static void print_attachments(const sb_t *atts)
{
    sb_t nm = {0}, b = {0};
    const char *ai = sb_str(atts), *ae = ai + atts->n, *a;
    int n = 0;
    while ((a = next_obj(&ai, ae)) != 0) {
        if (!n++) cli_print("Attachments:");
        get_s(a, ae, "name", &nm);
        sb_clear(&b);
        sb_puts(&b, "  ");
        put_num(&b, n);
        sb_puts(&b, "  ");
        sb_puts(&b, nm.n ? sb_str(&nm) : "file");
        sb_puts(&b, "  ");
        size_text(&b, get_n(a, ae, "size"));
        print_text(sb_str(&b));
    }
    if (n) cli_print("attachment 1 shows a text file. Other files open in the XPRS app.");
    sb_free(&nm);
    sb_free(&b);
}

static void print_mail(const char *id)
{
    sb_t p = {0}, rows = {0}, t = {0}, b = {0};
    sb_putc(&p, '[');
    sb_jsonz(&p, id);
    sb_putc(&p, ']');
    db_query("SELECT * FROM mail WHERE id = ?", &p, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n, *o = next_obj(&it, e);
    if (o) {
        int ours = is_ours(o, e);
        cli_print("");
        get_s(o, e, "name", &t);
        if (!ours && t.n) { sb_puts(&b, sb_str(&t)); sb_putc(&b, ' '); }
        get_s(o, e, "peer", &t);
        sb_puts(&b, sb_str(&t));
        print_pair(ours ? "To:      " : "From:    ", sb_str(&b));
        get_s(o, e, "rcpt", &t);
        if (!ours) print_pair("To:      ", sb_str(&t));
        cli_moment m = cli_moment_of((unsigned long long)get_n(o, e, "ts"));
        sb_clear(&b);
        sb_puts(&b, m.day);
        sb_putc(&b, ' ');
        sb_puts(&b, m.time);
        print_pair("Date:    ", sb_str(&b));
        get_s(o, e, "subject", &t);
        print_pair("Subject: ", t.n ? sb_str(&t) : "(no subject)");
        cli_print("");
        get_s(o, e, "body", &t);
        print_text(t.n ? sb_str(&t) : "(no text)");
        cli_print("");
        get_s(o, e, "atts", &t);
        print_attachments(&t);
    }
    sb_free(&p);
    sb_free(&rows);
    sb_free(&t);
    sb_free(&b);
}

static void do_read(const char *id)
{
    cpy(g_sel, id, sizeof g_sel);
    set_one("UPDATE mail SET unread = 0 WHERE id = ?", id);
    marks_save();
    sb_t whole = {0}, file = {0};
    column(id, "whole", &whole);
    column(id, "file", &file);
    if (atoi(sb_str(&whole)) || !file.n) {
        print_mail(id);
    } else {
        cpy(g_showing, id, sizeof g_showing);
        download();
        if (g_showing[0]) cli_print("The message is on its way and appears here in a moment.");
    }
    sb_free(&whole);
    sb_free(&file);
}

/* core.email moved: what was waited for is printed. */
static void terminal_event(void)
{
    if (g_showing[0]) {
        sb_t whole = {0}, file = {0};
        column(g_showing, "whole", &whole);
        column(g_showing, "file", &file);
        if (atoi(sb_str(&whole))) {
            char id[24];
            cpy(id, g_showing, sizeof id);
            g_showing[0] = 0;
            print_mail(id);
        } else if (eq(g_failed, sb_str(&file))) {
            g_showing[0] = 0;
            cli_print("The message could not be fetched. The e-mail server may be out of reach. Please try again later.");
        }
        sb_free(&whole);
        sb_free(&file);
    }
    if (g_att_file[0]) {
        sb_t st = {0}, s = {0};
        ask_state("attachment_state", g_att_file, &st);
        const char *o = sb_str(&st), *e = o + st.n;
        get_s(o, e, "state", &s);
        if (eq(sb_str(&s), "ready")) {
            g_att_file[0] = 0;
            get_s(o, e, "text", &s);
            cli_print("");
            print_text(sb_str(&s));
            cli_print("");
        } else if (eq(sb_str(&s), "failed")) {
            g_att_file[0] = 0;
            get_s(o, e, "why", &s);
            cli_print(eq(sb_str(&s), "not text") || eq(sb_str(&s), "too large")
                ? "This file cannot be shown in a terminal. Open the message in the XPRS app to see it."
                : "The file could not be fetched. Please try again later.");
        }
        sb_free(&st);
        sb_free(&s);
    }
}

static void do_attachment(const char *args)
{
    if (!g_sel[0]) { cli_print("Please read a message first."); return; }
    sb_t atts = {0}, af = {0};
    column(g_sel, "atts", &atts);
    int want = args[0] ? atoi(args) : 1, i = 0;
    const char *ai = sb_str(&atts), *ae = ai + atts.n, *a = 0;
    while (i < want && (a = next_obj(&ai, ae)) != 0) i++;
    if (want < 1 || !a) {
        cli_print("This message has no such attachment.");
    } else if (get_s(a, ae, "file", &af) && af.n) {
        cpy(g_att_file, sb_str(&af), sizeof g_att_file);
        ask_attachment(a, ae, 1);
        terminal_event();
        if (g_att_file[0]) cli_print("The file is on its way and appears here in a moment.");
    }
    sb_free(&atts);
    sb_free(&af);
}

/* ── writing ───────────────────────────────────────────────────────── */

enum { W_NONE, W_SUBJECT, W_BODY, W_CONFIRM };
static int g_step;
static char g_to[128], g_subject[400];
static sb_t g_body;

static const char KEPT[] = "It is kept in drafts.";

/* Left in the middle (Ctrl-C, or another command): what was written stays in
 * Drafts. */
static void settle(void)
{
    if (!g_step) return;
    g_step = W_NONE;
    if (g_body.n || g_subject[0]) {
        char id[24];
        if (g_outbox_id[0]) cpy(id, g_outbox_id, sizeof id);
        else own_id(id, sizeof id);
        keep_out(id, "drafts", g_to, g_subject, sb_str(&g_body));
    }
    g_outbox_id[0] = 0;
    g_parent[0] = 0;
    sb_clear(&g_body);
}

static void body_begins(void)
{
    g_step = W_BODY;
    cli_print("Write your message. Markdown is fine. A line with only a dot ends it.");
    cli_next_line("| ", "write", KEPT);
}

static void confirm(void)
{
    sb_t b = {0};
    g_step = W_CONFIRM;
    while (g_body.n && g_body.p[g_body.n - 1] == '\n') g_body.p[--g_body.n] = 0;
    cli_print("");
    print_pair("To:      ", g_to);
    print_pair("Subject: ", g_subject[0] ? g_subject : "(no subject)");
    if (g_parent[0] == 'r') sb_puts(&b, "The message you answer is added below your text.");
    if (g_parent[0] == 'f') sb_puts(&b, "The forwarded message is added below your text.");
    if (b.n) print_text(sb_str(&b));
    sb_free(&b);
    cli_next_key("yn", "write", "Send it now? y or n: ", KEPT);
}

static void begin(const char *to, const char *subject)
{
    cpy(g_to, to, sizeof g_to);
    cpy(g_subject, subject, sizeof g_subject);
    sb_clear(&g_body);
    print_pair("To:      ", g_to);
    if (subject[0]) {
        print_pair("Subject: ", g_subject);
        body_begins();
    } else {
        g_step = W_SUBJECT;
        cli_next_line("Subject: ", "write", "Nothing was sent.");
    }
}

/* [args] is what was asked for: the subject, a line, the yes. */
static void go_on(const char *args)
{
    if (g_step == W_SUBJECT) {
        if (strlen(args) >= sizeof g_subject) {
            cli_print("The subject is too long. Please make it shorter.");
            cli_next_line("Subject: ", "write", "Nothing was sent.");
            return;
        }
        cpy(g_subject, args, sizeof g_subject);
        body_begins();
        return;
    }
    if (g_step == W_BODY) {
        if (eq(args, ".")) {
            if (!g_body.n && !g_subject[0] && g_parent[0] != 'f') {
                g_step = W_NONE;
                cli_print("There is nothing to send.");
                return;
            }
            confirm();
            return;
        }
        if (g_body.n + strlen(args) + 2 > BODY_MAX) {
            cli_print("The message is as long as it can be (64 KB). The last line was left out.");
            confirm();
            return;
        }
        sb_puts(&g_body, args);
        sb_putc(&g_body, '\n');
        cli_next_line("| ", "write", KEPT);
        return;
    }
    if (!eq(args, "y")) {
        settle();
        cli_print("Not sent. It is kept in drafts. ls drafts shows it, and send with its time sends it.");
        return;
    }
    g_step = W_NONE;
    int r = post_mail(g_to, g_subject, sb_str(&g_body), 1);
    if (r > 0) cli_print("Sending. You are told here when it is out.");
    else if (r < 0) cli_print("Not sent. It is kept in the outbox. ls outbox shows it, and send with its time tries again.");
    sb_clear(&g_body);
    g_outbox_id[0] = 0;
    g_parent[0] = 0;
}

/* The address [s] is, as it is sent to (lower case), in [to]; 0 when it is
 * none. A callsign alone is somebody at our own domain. */
static int address_of(const char *s, char *to, size_t cap)
{
    size_t n = strcspn(s, " ");
    const char *more = s + n;
    while (*more == ' ') more++;
    if (*more || n >= cap) return 0;
    memcpy(to, s, n);
    to[n] = 0;
    for (char *p = to; *p; p++) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 32);
    if (to[0] == 'x' && !strchr(to, '@') && n >= 4) {
        sb_t st = {0}, d = {0};
        bridge_state(&st);
        get_s(sb_str(&st), sb_str(&st) + st.n, "domain", &d);
        if (d.n && n + d.n + 2 < cap) { strcat(to, "@"); strcat(to, sb_str(&d)); }
        sb_free(&st);
        sb_free(&d);
    }
    return looks_like_address(to);
}

static void do_write(const char *args)
{
    char to[128];
    if (!address_of(args, to, sizeof to)) {
        cli_print("To whom? Example: write name@example.org");
        return;
    }
    g_parent[0] = 0;
    g_outbox_id[0] = 0;
    begin(to, "");
}

static void do_reply(const char *id)
{
    sb_t to = {0}, subj = {0}, re = {0};
    cpy(g_sel, id, sizeof g_sel);
    column(id, "answer", &to);
    if (!to.n) column(id, "peer", &to);
    column(id, "subject", &subj);
    if (!has_prefix(sb_str(&subj), "re:")) sb_puts(&re, "Re: ");
    sb_puts(&re, sb_str(&subj));
    g_outbox_id[0] = 0;
    parent_is('r');
    if (looks_like_address(sb_str(&to))) begin(sb_str(&to), sb_str(&re));
    else cli_print("This message has no address to answer to.");
    sb_free(&to);
    sb_free(&subj);
    sb_free(&re);
}

static void do_forward(const char *id, const char *rest)
{
    char to[128];
    sb_t subj = {0}, fw = {0}, whole = {0}, atts = {0};
    column(id, "whole", &whole);
    if (!address_of(rest, to, sizeof to)) {
        cli_print("To whom? Example: forward 13:23:59 name@example.org");
    } else if (!atoi(sb_str(&whole))) {
        cli_print("Please read the message first. Then it is here to be passed on.");
    } else {
        cpy(g_sel, id, sizeof g_sel);
        column(id, "subject", &subj);
        if (!has_prefix(sb_str(&subj), "fwd:") && !has_prefix(sb_str(&subj), "fw:"))
            sb_puts(&fw, "Fwd: ");
        sb_puts(&fw, sb_str(&subj));
        g_outbox_id[0] = 0;
        parent_is('f');
        column(id, "atts", &atts);
        if (strchr(sb_str(&atts), '{')) cli_print("The attachments are not forwarded.");
        begin(to, sb_str(&fw));
    }
    sb_free(&subj);
    sb_free(&fw);
    sb_free(&whole);
    sb_free(&atts);
}

/* A draft, or one that did not go: shown again, and sent after a yes. */
static void do_send(const char *id)
{
    sb_t f = {0}, st = {0}, t = {0};
    column(id, "folder", &f);
    column(id, "state", &st);
    if (eq(sb_str(&st), "sending")) {
        cli_print("This message is on its way already.");
    } else if (!eq(sb_str(&f), "drafts") && !eq(sb_str(&f), "outbox")) {
        cli_print("Only a message in drafts or in the outbox can be sent. forward passes another one on.");
    } else {
        column(id, "peer", &t);
        cpy(g_to, sb_str(&t), sizeof g_to);
        column(id, "subject", &t);
        cpy(g_subject, sb_str(&t), sizeof g_subject);
        column(id, "body", &t);
        sb_clear(&g_body);
        sb_puts(&g_body, sb_str(&t));
        column(id, "parent", &t);
        cpy(g_parent, sb_str(&t), sizeof g_parent);
        cpy(g_outbox_id, id, sizeof g_outbox_id);
        cli_print("");
        print_text(sb_str(&g_body));
        confirm();
    }
    sb_free(&f);
    sb_free(&st);
    sb_free(&t);
}

/* ── the rest ──────────────────────────────────────────────────────── */

static void put_in(const char *id, const char *folder)
{
    sb_t b = {0};
    move_to(id, folder);
    marks_save();
    sb_puts(&b, "Moved to ");
    sb_puts(&b, folder_title(folder));
    sb_putc(&b, '.');
    cli_print(sb_str(&b));
    sb_free(&b);
}

static void do_delete(const char *id)
{
    sb_t f = {0}, gw = {0};
    column(id, "folder", &f);
    column(id, "gateway", &gw);
    if (!eq(sb_str(&f), "trash")) {
        put_in(id, "trash");
    } else {
        /* The archive keeps its copy and hands it over at the next login: it is
         * remembered as deleted, and not shown again. */
        if (gw.n) move_to(id, "x");
        else set_one("DELETE FROM mail WHERE id = ?", id);
        marks_save();
        cli_print("Deleted.");
    }
    if (eq(g_sel, id)) g_sel[0] = 0;
    sb_free(&f);
    sb_free(&gw);
}

static void do_find(const char *text)
{
    if (!text[0]) { cli_print("Search for what? Example: find invoice"); return; }
    sb_t p = {0}, like = {0}, rows = {0};
    sb_putc(&like, '%');
    sb_puts(&like, text);
    sb_putc(&like, '%');
    sb_putc(&p, '[');
    for (int i = 0; i < 4; i++) {
        if (i) sb_putc(&p, ',');
        sb_jsonz(&p, sb_str(&like));
    }
    sb_putc(&p, ']');
    db_query("SELECT * FROM (SELECT " MAIL_COLUMNS " FROM mail WHERE folder <> 'x' AND"
             " (peer LIKE ? OR name LIKE ? OR subject LIKE ? OR body LIKE ?)"
             " ORDER BY ts DESC LIMIT 50) ORDER BY ts", &p, &rows);
    if (rows.n > 2) ls_mails(&rows, 1);
    else cli_print("No message matches. The text of a message is searched once it was read.");
    sb_free(&p);
    sb_free(&like);
    sb_free(&rows);
}

static void do_folder(const char *args)
{
    char name[40], id[44];
    int gone = has_prefix(args, "remove ");
    if (gone) args += 7;
    while (*args == ' ') args++;
    cpy(name, args, 25);
    if (!name[0] || strchr(name, '/')) {
        cli_print("folder Invoices makes a folder. folder remove Invoices deletes it.");
        return;
    }
    folder_called(name, id, sizeof id);
    if (gone) {
        if (strncmp(id, "f:", 2) != 0) { cli_print("There is no folder of yours with that name."); return; }
        delete_folder(id);
        marks_save();
        return;
    }
    if (id[0]) { cli_print("That folder exists already."); return; }
    sb_t p = {0};
    sb_putc(&p, '[');
    sb_jsonz(&p, name);
    sb_putc(&p, ',');
    put_num(&p, (long long)hal_time_epoch());
    sb_putc(&p, ']');
    db_exec("INSERT OR IGNORE INTO folders (name, ts) VALUES (?, ?)", &p);
    sb_free(&p);
    marks_save();
    cli_print("Folder created. move 13:23:59 and its name puts a message there.");
}

static void do_address(void)
{
    sb_t st = {0}, t = {0};
    bridge_state(&st);
    const char *o = sb_str(&st), *e = o + st.n;
    get_s(o, e, "address", &t);
    print_pair("Your address:  ", sb_str(&t));
    get_s(o, e, "gateway", &t);
    print_pair("E-mail server: ", sb_str(&t));
    if (!get_b(o, e, "may_send"))
        cli_print("Sending is not possible at the moment: this station does not know the e-mail server yet.");
    sb_free(&st);
    sb_free(&t);
}

/* ── Tab ───────────────────────────────────────────────────────────── */

static void tab_mails(const char *args, const char *sql)
{
    sb_t rows = {0}, nm = {0}, info = {0};
    db_query(sql, 0, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n, *o;
    while ((o = next_obj(&it, e)) != 0) {
        sb_clear(&nm);
        sb_clear(&info);
        moment_name(&nm, get_n(o, e, "ts"));
        if (!cli__pre(sb_str(&nm), args)) continue;
        mail_line(&info, o, e);
        cli_tab_add(sb_str(&nm), "", sb_str(&info));
    }
    sb_free(&rows);
    sb_free(&nm);
    sb_free(&info);
}

static void tab_one(const char *before, const char *value, const char *typed)
{
    if (!cli__pre(value, typed)) return;
    sb_t v = {0};
    sb_puts(&v, before);
    sb_puts(&v, value);
    cli_tab_add(sb_str(&v), "", "");
    sb_free(&v);
}

/* The values of the column [key] in [rows], as ways to go on. */
static void tab_rows(const char *before, const char *typed, const sb_t *rows, const char *key)
{
    sb_t t = {0};
    const char *it = sb_str(rows), *e = it + rows->n, *o;
    while ((o = next_obj(&it, e)) != 0)
        if (get_s(o, e, key, &t) && t.n) tab_one(before, sb_str(&t), typed);
    sb_free(&t);
}

static void do_tab(const char *name, const char *args)
{
    char day[11], time[9];
    const char *rest = args;
    int after = cli_when(args, day, time, &rest) && rest > args && rest[-1] == ' ';
    sb_t lead = {0}, rows = {0};
    cli_tab_begin();
    if (after) sb_putn(&lead, args, (size_t)(rest - args));
    if (g_step) {
        /* A line of a mail is not completed. */
    } else if (eq(name, "write") || (eq(name, "forward") && after)) {
        db_query("SELECT DISTINCT peer FROM (SELECT peer FROM mail ORDER BY ts DESC LIMIT 200)", 0, &rows);
        tab_rows(sb_str(&lead), after ? rest : args, &rows, "peer");
    } else if (eq(name, "move") && after) {
        tab_one(sb_str(&lead), "inbox", rest);
        tab_one(sb_str(&lead), "spam", rest);
        tab_one(sb_str(&lead), "trash", rest);
        db_query("SELECT name FROM folders ORDER BY name LIMIT 50", 0, &rows);
        tab_rows(sb_str(&lead), rest, &rows, "name");
    } else if (eq(name, "send")) {
        tab_mails(args, "SELECT " MAIL_COLUMNS " FROM mail WHERE folder IN ('drafts', 'outbox') ORDER BY ts DESC LIMIT 20");
    } else if (eq(name, "read") || eq(name, "reply") || eq(name, "forward") || eq(name, "move") ||
               eq(name, "delete") || eq(name, "spam") || eq(name, "unread")) {
        tab_mails(args, "SELECT " MAIL_COLUMNS " FROM mail WHERE folder NOT IN ('x', 'trash') ORDER BY ts DESC LIMIT 20");
    }
    cli_tab_end();
    sb_free(&lead);
    sb_free(&rows);
}

/* ── the commands ──────────────────────────────────────────────────── */

/* The next mail not read, oldest first. */
static void read_next(void)
{
    sb_t rows = {0}, t = {0};
    db_query("SELECT id FROM mail WHERE folder = 'inbox' AND unread = 1 ORDER BY ts LIMIT 1", 0, &rows);
    const char *it = sb_str(&rows), *e = it + rows.n, *o = next_obj(&it, e);
    if (o && get_s(o, e, "id", &t) && t.n) do_read(sb_str(&t));
    else cli_print("Everything is read. To read a message again type its time, like read 13:23:59.");
    sb_free(&rows);
    sb_free(&t);
}

static void run_command(const char *name, const char *args)
{
    char id[24];
    const char *rest = "";
    if (eq(name, "write")) do_write(args);
    else if (eq(name, "read")) {
        if (!args[0]) read_next();
        else if (which(args, id, sizeof id, &rest)) do_read(id);
    } else if (eq(name, "reply")) {
        if (which_or_last(args, id, sizeof id, &rest)) do_reply(id);
    } else if (eq(name, "forward")) {
        if (which(args, id, sizeof id, &rest)) do_forward(id, rest);
    } else if (eq(name, "send")) {
        if (which(args, id, sizeof id, &rest)) do_send(id);
    } else if (eq(name, "attachment")) do_attachment(args);
    else if (eq(name, "delete")) {
        if (which_or_last(args, id, sizeof id, &rest)) do_delete(id);
    } else if (eq(name, "spam")) {
        if (which_or_last(args, id, sizeof id, &rest)) put_in(id, "spam");
    } else if (eq(name, "unread")) {
        if (which_or_last(args, id, sizeof id, &rest)) {
            set_one("UPDATE mail SET unread = 1 WHERE id = ?", id);
            marks_save();
            cli_print("Marked as unread.");
        }
    } else if (eq(name, "move")) {
        if (which(args, id, sizeof id, &rest)) {
            char folder[40];
            folder_called(rest, folder, sizeof folder);
            if (!folder[0] || eq(folder, "drafts") || eq(folder, "outbox") || eq(folder, "sent"))
                cli_print("Where to? Example: move 13:23:59 spam. folder and a name makes a new folder.");
            else put_in(id, folder);
        }
    } else if (eq(name, "find")) do_find(args);
    else if (eq(name, "folder")) do_folder(args);
    else if (eq(name, "check")) {
        check_mail();
        cli_print("Asking for new messages. They appear in the inbox.");
    } else if (eq(name, "address")) do_address();
}

/* A message of the terminal (sdk/wapp_cli.h); 0 when it is none. */
static int terminal_command(const char *cmd)
{
    if (strncmp(cmd, "cli.", 4) != 0) return 0;
    const char *e = g_msg + strlen(g_msg);
    sb_t name = {0}, line = {0}, next = {0};
    get_s(g_msg, e, "cli", &name);
    get_s(g_msg, e, "args", &line);
    get_s(g_msg, e, "next", &next);
    const char *args = sb_str(&line);
    if (eq(cmd, "cli.tab")) do_tab(sb_str(&name), args);
    else if (eq(cmd, "cli.ls")) { settle(); do_ls(args); }
    else if (next.n && g_step) go_on(args);
    else {
        settle();
        while (*args == ' ') args++;
        run_command(sb_str(&name), args);
    }
    sb_free(&name);
    sb_free(&line);
    sb_free(&next);
    return 1;
}
