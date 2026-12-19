/*
 * bridge.h -- Karma as the bridge between a Telegram group and an XPRS
 * closed group (XPRS.md 9.11.5, 10.1). Included by karma.c after its
 * Telegram door; her private chats (on_telegram) do not pass here.
 *
 *   One X5 per Telegram group, the same everywhere: she asks which group
 *   already states the Telegram group's address (the oldest founding) and
 *   founds one, stating it, only when none does.
 *   Telegram to XPRS: each message goes into the X5 as the words of the
 *   sender's Telegram callsign (TG<user id>), unsigned, carried by her; the
 *   sender's name goes with it once a day. A sender who linked an X1 with
 *   her is let into the X5, so the same person can write there from XPRS.
 *   XPRS to Telegram: a post in the X5 is said in the Telegram group as
 *   "X1ABCD: words". What she carried in never goes back.
 *
 * Telegram tells a bot about a group's messages when it is an admin there
 * (or when privacy mode is off). She does not change privacy mode.
 */

static void bridge_post(post_t *p);

static void bridge_setup(void)
{
    db_exec("CREATE TABLE IF NOT EXISTS bridges(chat TEXT PRIMARY KEY, x5 TEXT, title TEXT)", 0);
    db_exec("CREATE TABLE IF NOT EXISTS named(tg TEXT PRIMARY KEY, day INTEGER)", 0);
    db_exec("CREATE TABLE IF NOT EXISTS joined(x5 TEXT, x1 TEXT, PRIMARY KEY(x5, x1))", 0);
    /* The groups she was removed from: their X5 kept, no longer stated. */
    db_exec("CREATE TABLE IF NOT EXISTS gone(chat TEXT PRIMARY KEY)", 0);
    bridge_groups(bridge_post);
}

/* A group chat's XPRS address: "-100<id>" (a supergroup) is TG<id>H,
 * "-<id>" (a basic group) TG<id>G. 0 for anything else. */
static int bridge_addr(const char *chat, const char *type, char *out, unsigned cap)
{
    out[0] = 0;
    if (chat[0] != '-') return 0;
    const char *id = chat + 1;
    char kind = 'G';
    if (same(type, "supergroup")) {
        if (!starts(id, "100")) return 0;
        id += 3;
        kind = 'H';
    } else if (!same(type, "group")) {
        return 0;
    }
    if (!*id || len_of(id) + 4 > cap) return 0;
    bot__cpy(out, "TG", cap);
    append(out, id, cap);
    unsigned n = len_of(out);
    out[n] = kind;
    out[n + 1] = 0;
    return 1;
}

static int bridge_of(const char *col, const char *value, char *out, unsigned cap)
{
    char p[96], rows[256];
    params1(p, sizeof p, value);
    if (same(col, "chat")) db_query("SELECT x5 AS v FROM bridges WHERE chat=?", p, rows, sizeof rows);
    else db_query("SELECT chat AS v FROM bridges WHERE x5=?", p, rows, sizeof rows);
    json_get(rows, "v", out, cap);
    return out[0] != 0;
}

/* 1 when she was removed from Telegram group [chat]. */
static int bridge_gone(const char *chat)
{
    char p[96], rows[128], v[32] = "";
    params1(p, sizeof p, chat);
    db_query("SELECT chat AS v FROM gone WHERE chat=?", p, rows, sizeof rows);
    json_get(rows, "v", v, sizeof v);
    return v[0] != 0;
}

/* The X5 of a Telegram group: the one known, the one some group already
 * states, or a new one she founds and states. 1 when there is one. */
static int bridge_open(const char *chat, const char *type, const char *title, char *x5, unsigned cap)
{
    if (bridge_of("chat", chat, x5, cap)) return 1;
    char addr[40];
    if (!bridge_addr(chat, type, addr, sizeof addr)) return 0;
    if (!group_stating("telegram", addr, x5, cap)) {
        if (!group_found(title[0] ? title : addr, x5, cap)) return 0;
        if (!group_state(x5, "telegram", addr)) return 0;
    }
    char p[300];
    p[0] = 0;
    append(p, "[\"", sizeof p); append_json(p, chat, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, x5, sizeof p);
    append(p, "\",\"", sizeof p); append_json(p, title, sizeof p);
    append(p, "\"]", sizeof p);
    db_exec("INSERT OR REPLACE INTO bridges(chat, x5, title) VALUES(?,?,?)", p);
    char l[96] = "bridge: ";
    append(l, addr, sizeof l);
    append(l, " is ", sizeof l);
    append(l, x5, sizeof l);
    bot_log(l);
    return 1;
}

/* Once a day per sender: the name they go by on Telegram. */
static void bridge_name(const char *tgcall, const char *name)
{
    char p[96], rows[128], day[24] = "";
    params1(p, sizeof p, tgcall);
    db_query("SELECT day FROM named WHERE tg=?", p, rows, sizeof rows);
    json_get(rows, "day", day, sizeof day);
    long d = 0;
    for (const char *c = day; *c >= '0' && *c <= '9'; c++) d = d * 10 + (*c - '0');
    if (day[0] && minute - d < 24 * 60) return;
    if (!carry_name(tgcall, name)) return;
    char now[24] = "";
    number(now, minute, sizeof now);
    params2(p, sizeof p, tgcall, now);
    db_exec("INSERT OR REPLACE INTO named(tg, day) VALUES(?,?)", p);
}

/* A sender with a linked X1 is let into the group, once. */
static void bridge_join(const char *x5, const char *tg)
{
    char t[32], tu[TG_USER_MAX], x1[16], p[96], rows[128], have[16];
    if (!link_of("tg", tg, t, sizeof t, tu, sizeof tu, x1, sizeof x1) || !x1[0]) return;
    params2(p, sizeof p, x5, x1);
    db_query("SELECT x1 FROM joined WHERE x5=? AND x1=?", p, rows, sizeof rows);
    json_get(rows, "x1", have, sizeof have);
    if (have[0] || !group_add(x5, x1)) return;
    db_exec("INSERT OR REPLACE INTO joined(x5, x1) VALUES(?,?)", p);
}

/* A message in a Telegram group she is in. */
static void bridge_from_tg(const char *m)
{
    const char *chat = j_get(m, "chat"), *from = j_get(m, "from");
    char type[16], chat_id[32], title[96], tg[32], first[48], last[48], bot[8], mid[24], text[1200];
    j_text(chat ? j_get(chat, "type") : 0, type, sizeof type);
    j_text(chat ? j_get(chat, "id") : 0, chat_id, sizeof chat_id);
    j_text(chat ? j_get(chat, "title") : 0, title, sizeof title);
    j_text(from ? j_get(from, "id") : 0, tg, sizeof tg);
    j_text(from ? j_get(from, "first_name") : 0, first, sizeof first);
    j_text(from ? j_get(from, "last_name") : 0, last, sizeof last);
    j_text(from ? j_get(from, "is_bot") : 0, bot, sizeof bot);
    char date[24];
    j_text(j_get(m, "message_id"), mid, sizeof mid);
    j_text(j_get(m, "date"), date, sizeof date);
    j_text(j_get(m, "text"), text, sizeof text);
    if (!tg[0] || same(bot, "true") || !text[0]) return;
    char x5[16];
    if (!bridge_open(chat_id, type, title, x5, sizeof x5)) return;
    char who[40] = "TG", name[100], zmid[64];
    append(who, tg, sizeof who);
    bot__cpy(name, first, sizeof name);
    if (last[0]) { append(name, " ", sizeof name); append(name, last, sizeof name); }
    bridge_name(who, name);
    bridge_join(x5, tg);
    /* Telegram's own id of the message, the chat's number and the
     * message's (9.11.5), and when it was said there: every copy of it,
     * whoever carries it, is then the same packet. */
    const char *num = chat_id[0] == '-' ? chat_id + 1 : chat_id;
    if (starts(chat_id, "-100")) num = chat_id + 4;
    bot__cpy(zmid, num, sizeof zmid);
    append(zmid, "-", sizeof zmid);
    append(zmid, mid, sizeof zmid);
    long long at = 0;
    for (const char *d = date; *d >= '0' && *d <= '9'; d += 1) at = at * 10 + (*d - '0');
    carry_post(x5, who, zmid, at, 0, text);
}

/* She was added to a group, or her place there changed. */
static void bridge_member(const char *cm)
{
    const char *chat = j_get(cm, "chat"), *now = j_get(cm, "new_chat_member");
    char type[16], chat_id[32], title[96], status[24];
    j_text(chat ? j_get(chat, "type") : 0, type, sizeof type);
    j_text(chat ? j_get(chat, "id") : 0, chat_id, sizeof chat_id);
    j_text(chat ? j_get(chat, "title") : 0, title, sizeof title);
    j_text(now ? j_get(now, "status") : 0, status, sizeof status);
    char p[96], x5[16], had[16];
    params1(p, sizeof p, chat_id);
    int known = bridge_of("chat", chat_id, had, sizeof had);
    if (same(status, "left") || same(status, "kicked")) {
        /* Out of the group: she can neither read nor write there, so
         * nothing is bridged. The X5 stops stating the group, so the
         * people there who are on XPRS write in it with their own
         * accounts again; she keeps the X5 for when she is back. */
        db_exec("INSERT OR REPLACE INTO gone(chat) VALUES(?)", p);
        if (known) group_state(had, "telegram", "-");
        return;
    }
    if (!same(status, "member") && !same(status, "administrator")) return;
    int back = bridge_gone(chat_id);
    if (back) {
        db_exec("DELETE FROM gone WHERE chat=?", p);
        char addr[40];
        if (known && bridge_addr(chat_id, type, addr, sizeof addr))
            group_state(had, "telegram", addr);
    }
    if (!bridge_open(chat_id, type, title, x5, sizeof x5) || (known && !back)) return;
    char html[200] = "Hi! This group is now on XPRS too, as <b>";
    append(html, x5, sizeof html);
    append(html, "</b>. I carry what is said here to XPRS and back.", sizeof html);
    tg_say_html(chat_id, html, "");
}

/* HTML-safe words for Telegram. */
static void bridge_html(char *out, unsigned cap, const char *in)
{
    unsigned o = 0;
    out[0] = 0;
    for (; *in && o + 6 < cap; in++) {
        const char *r = *in == '<' ? "&lt;" : *in == '>' ? "&gt;" : *in == '&' ? "&amp;" : 0;
        if (r) { while (*r) out[o++] = *r++; }
        else out[o++] = *in;
    }
    out[o] = 0;
}

/* A post in one of her X5 groups: said in its Telegram group. */
static void bridge_post(post_t *p)
{
    char chat[32];
    if (!bridge_of("x5", p->group, chat, sizeof chat) || bridge_gone(chat)) return;
    if (starts(p->from, "TG")) return; /* Telegram words never go back */
    static char html[1600];
    char words[1300];
    bridge_html(words, sizeof words, p->text);
    html[0] = 0;
    append(html, "<b>", sizeof html);
    append(html, p->from, sizeof html);
    append(html, "</b>: ", sizeof html);
    append(html, words, sizeof html);
    tg_say_html(chat, html, "");
}

/* On XPRS: "/join X5..." asks her into one of her bridged groups. She
 * invites the sender; the Chat offers them the invitation. 1 when the
 * message was this. */
static int bridge_command(msg_t *m, const char *cmd, const char *x1)
{
    if (!starts(cmd, "/join")) return 0;
    char sig[16] = "";
    field(m->row, "sig", sig, sizeof sig);
    if (!same(sig, "verified")) {
        /* Anybody can write a callsign; only its key proves it. */
        reply(m, "I could not check that this came from you, so I cannot let you in. Your app has to sign it.");
        return 1;
    }
    char x5[16] = "", chat[32];
    const char *a = j_ws(cmd + 5);
    unsigned k = 0;
    while (a[k] && a[k] != ' ' && k + 1 < sizeof x5) {
        char c = a[k];
        x5[k++] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
    }
    x5[k] = 0;
    if (!x5[0]) {
        reply(m, "Send /join with the group, for example /join X5ABCD.");
    } else if (!bridge_of("x5", x5, chat, sizeof chat) || bridge_gone(chat)) {
        reply(m, "I do not bridge that group, so I cannot let you in.");
    } else if (group_add(x5, x1)) {
        char t[200] = "Done, I invited you to ";
        append(t, x5, sizeof t);
        append(t, ". Accept the invitation in the Chat and write away: I carry it to Telegram.", sizeof t);
        reply(m, t);
    } else {
        reply(m, "Something went wrong on my side. Try again in a minute.");
    }
    return 1;
}
