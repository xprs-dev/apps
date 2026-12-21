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
static void bridge_offered_setup(void);

static void bridge_setup(void)
{
    db_exec("CREATE TABLE IF NOT EXISTS bridges(chat TEXT PRIMARY KEY, x5 TEXT, title TEXT)", 0);
    db_exec("CREATE TABLE IF NOT EXISTS named(tg TEXT PRIMARY KEY, day INTEGER)", 0);
    db_exec("CREATE TABLE IF NOT EXISTS joined(x5 TEXT, x1 TEXT, PRIMARY KEY(x5, x1))", 0);
    /* The groups she was removed from: their X5 kept, no longer stated. */
    db_exec("CREATE TABLE IF NOT EXISTS gone(chat TEXT PRIMARY KEY)", 0);
    /* A topic of a Telegram group is a folder of its X5 (10.2). */
    db_exec("CREATE TABLE IF NOT EXISTS topics(chat TEXT, thread TEXT, folder TEXT, PRIMARY KEY(chat, thread))", 0);
    /* What she said on Telegram from XPRS: which XPRS message each was,
     * so a reply to it there answers that message. */
    db_exec("CREATE TABLE IF NOT EXISTS posted(chat TEXT, msg TEXT, pid TEXT, PRIMARY KEY(chat, msg))", 0);
    bridge_offered_setup();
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

/* [x1] let into [x5] and every folder she made in it for a topic. */
/* A person let into the group. Its topic folders keep their messages with
 * the archivers the group chose, so a member reads them there: nobody is
 * added folder by folder. */
static int bridge_add(const char *x5, const char *x1)
{
    return group_add(x5, x1);
}

/* A sender with a linked X1 is let into the group, once. */
static void bridge_join(const char *x5, const char *tg)
{
    char t[32], tu[TG_USER_MAX], x1[16], p[96], rows[128], have[16];
    if (!link_of("tg", tg, t, sizeof t, tu, sizeof tu, x1, sizeof x1) || !x1[0]) return;
    params2(p, sizeof p, x5, x1);
    db_query("SELECT x1 FROM joined WHERE x5=? AND x1=?", p, rows, sizeof rows);
    json_get(rows, "x1", have, sizeof have);
    if (have[0] || !bridge_add(x5, x1)) return;
    db_exec("INSERT OR REPLACE INTO joined(x5, x1) VALUES(?,?)", p);
}

/* The folder of topic [thread] of Telegram group [chat] ([num] its
 * number), made inside [x5] when there is none yet and named [name]. 1 with
 * its callsign in [out]. */
static int bridge_topic(const char *chat, const char *num, const char *thread,
                        const char *name, const char *x5, char *out, unsigned cap)
{
    char p[128], rows[160];
    params2(p, sizeof p, chat, thread);
    db_query("SELECT folder FROM topics WHERE chat=? AND thread=?", p, rows, sizeof rows);
    json_get(rows, "folder", out, cap);
    if (out[0]) return 1;
    char addr[48] = "TG";
    append(addr, num, sizeof addr);
    append(addr, "H", sizeof addr);
    append(addr, thread, sizeof addr);
    if (!group_stating("telegram", addr, out, cap)) {
        char nick[64] = "";
        if (name[0]) bot__cpy(nick, name, sizeof nick);
        else { append(nick, "Topic ", sizeof nick); append(nick, thread, sizeof nick); }
        if (!group_folder(x5, nick, out, cap)) return 0;
        if (!group_state(out, "telegram", addr)) return 0;
    }
    char q[160];
    q[0] = 0;
    append(q, "[\"", sizeof q); append_json(q, chat, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, thread, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, out, sizeof q); append(q, "\"]", sizeof q);
    db_exec("INSERT OR REPLACE INTO topics(chat, thread, folder) VALUES(?,?,?)", q);
    return 1;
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
    /* A topic opened there: its folder at once, before anybody writes in
     * it (a topic is only in a supergroup). */
    const char *opened = j_get(m, "forum_topic_created");
    if (opened) {
        char thread[24] = "", tname[64] = "", x5o[16], folder[16];
        j_text(j_get(m, "message_thread_id"), thread, sizeof thread);
        j_text(j_get(opened, "name"), tname, sizeof tname);
        if (thread[0] && starts(chat_id, "-100") &&
            bridge_open(chat_id, type, title, x5o, sizeof x5o))
            bridge_topic(chat_id, chat_id + 4, thread, tname, x5o, folder, sizeof folder);
        return;
    }
    if (!tg[0] || same(bot, "true") || !text[0]) return;
    char x5[16];
    if (!bridge_open(chat_id, type, title, x5, sizeof x5)) return;
    /* The number Telegram knows the group by, in its ids of messages. */
    const char *num = chat_id[0] == '-' ? chat_id + 1 : chat_id;
    if (starts(chat_id, "-100")) num = chat_id + 4;
    /* What it answers. In a group split into topics a message that answers
     * nothing still points at its topic's first message: that one is no
     * message anybody wrote, and nothing is named. */
    const char *re = j_get(m, "reply_to_message");
    char rid[24] = "", r[64] = "", rbot[8] = "", topic_name[64] = "";
    if (re) {
        const char *made = j_get(re, "forum_topic_created");
        if (made) j_text(j_get(made, "name"), topic_name, sizeof topic_name);
        else {
            const char *rfrom = j_get(re, "from");
            j_text(j_get(re, "message_id"), rid, sizeof rid);
            j_text(rfrom ? j_get(rfrom, "is_bot") : 0, rbot, sizeof rbot);
        }
    }
    if (rid[0] && same(rbot, "true")) {
        /* Hers, said from XPRS: the XPRS message it was. */
        char p[96], rows[160];
        params2(p, sizeof p, chat_id, rid);
        db_query("SELECT pid FROM posted WHERE chat=? AND msg=?", p, rows, sizeof rows);
        json_get(rows, "pid", r, sizeof r);
    } else if (rid[0]) {
        bot__cpy(r, num, sizeof r);
        append(r, "-", sizeof r);
        append(r, rid, sizeof r);
    }
    /* A topic other than General: its folder. */
    char topic[16] = "", in[16];
    bot__cpy(in, x5, sizeof in);
    j_text(j_get(m, "is_topic_message"), topic, sizeof topic);
    if (same(topic, "true")) {
        char thread[24] = "";
        j_text(j_get(m, "message_thread_id"), thread, sizeof thread);
        if (thread[0] && !bridge_topic(chat_id, num, thread, topic_name, x5, in, sizeof in)) {
            bot_log("bridge: a topic has no folder, its words stay in the group");
            bot__cpy(in, x5, sizeof in);
        }
    }
    char who[40] = "TG", name[100], zmid[64];
    append(who, tg, sizeof who);
    bot__cpy(name, first, sizeof name);
    if (last[0]) { append(name, " ", sizeof name); append(name, last, sizeof name); }
    bridge_name(who, name);
    bridge_join(x5, tg);
    /* Telegram's own id of the message, the chat's number and the
     * message's (9.11.5), and when it was said there: every copy of it,
     * whoever carries it, is then the same packet. */
    bot__cpy(zmid, num, sizeof zmid);
    append(zmid, "-", sizeof zmid);
    append(zmid, mid, sizeof zmid);
    long long at = 0;
    for (const char *d = date; *d >= '0' && *d <= '9'; d += 1) at = at * 10 + (*d - '0');
    carry_post(in, who, zmid, at, r[0] ? r : 0, text);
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
/* What she just said on Telegram from XPRS, waiting for Telegram to name
 * the message it became. */
#define POSTED_MAX 8
static struct { char chat[32]; char pid[24]; } posted_q[POSTED_MAX];
static int posted_next;

static void posted_sent(int status, const char *body, int len, void *ctx)
{
    (void)len;
    int k = (int)(intptr_t)ctx;
    if (status != 200 || k < 0 || k >= POSTED_MAX) { sent(status, body, len, 0); return; }
    const char *res = j_get(body, "result");
    char mid[24] = "";
    j_text(res ? j_get(res, "message_id") : 0, mid, sizeof mid);
    if (!mid[0] || !posted_q[k].pid[0]) return;
    char q[160];
    q[0] = 0;
    append(q, "[\"", sizeof q); append_json(q, posted_q[k].chat, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, mid, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, posted_q[k].pid, sizeof q); append(q, "\"]", sizeof q);
    db_exec("INSERT OR REPLACE INTO posted(chat, msg, pid) VALUES(?,?,?)", q);
}

static void bridge_post(post_t *p)
{
    char chat[32], thread[24] = "";
    if (!bridge_of("x5", p->group, chat, sizeof chat)) {
        /* A folder: the topic it states. */
        char q[96], rows[160];
        params1(q, sizeof q, p->group);
        db_query("SELECT chat, thread FROM topics WHERE folder=?", q, rows, sizeof rows);
        json_get(rows, "chat", chat, sizeof chat);
        json_get(rows, "thread", thread, sizeof thread);
        if (!chat[0]) return;
    }
    if (bridge_gone(chat)) return;
    if (starts(p->from, "TG")) return; /* Telegram words never go back */
    /* Said there already: the server hands a group's posts again when it
     * starts, and a message goes to Telegram once. */
    if (p->id && p->id[0]) {
        char q[96], rows[128], had[24] = "";
        params2(q, sizeof q, chat, p->id);
        db_query("SELECT msg FROM posted WHERE chat=? AND pid=?", q, rows, sizeof rows);
        json_get(rows, "msg", had, sizeof had);
        if (had[0]) return;
    }
    static char html[1600];
    char words[1300];
    bridge_html(words, sizeof words, p->text);
    html[0] = 0;
    append(html, "<b>", sizeof html);
    append(html, p->from, sizeof html);
    append(html, "</b>: ", sizeof html);
    append(html, words, sizeof html);
    if (!token[0]) return;
    static char url[4000];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/sendMessage?parse_mode=HTML&chat_id=", sizeof url);
    url_add(url, chat, sizeof url);
    if (thread[0]) {
        append(url, "&message_thread_id=", sizeof url);
        url_add(url, thread, sizeof url);
    }
    /* An answer to something she said there: answered there too. */
    char r[24] = "";
    field(p->row, "r", r, sizeof r);
    if (r[0]) {
        char q[96], rows[160], msg[24] = "";
        params2(q, sizeof q, chat, r);
        db_query("SELECT msg FROM posted WHERE chat=? AND pid=?", q, rows, sizeof rows);
        json_get(rows, "msg", msg, sizeof msg);
        if (!msg[0]) {
            /* Words carried from Telegram: Telegram's own id of them. */
            char zmid[64], num[32];
            const char *n = chat[0] == '-' ? chat + 1 : chat;
            if (starts(chat, "-100")) n = chat + 4;
            bot__cpy(num, n, sizeof num);
            append(num, "-", sizeof num);
            if (group_held(p->group, r, "zmid", zmid, sizeof zmid) && starts(zmid, num))
                bot__cpy(msg, zmid + len_of(num), sizeof msg);
        }
        if (msg[0]) {
            append(url, "&reply_to_message_id=", sizeof url);
            url_add(url, msg, sizeof url);
        }
    }
    append(url, "&text=", sizeof url);
    url_add(url, html, sizeof url);
    int k = posted_next;
    posted_next = (posted_next + 1) % POSTED_MAX;
    bot__cpy(posted_q[k].chat, chat, sizeof posted_q[k].chat);
    bot__cpy(posted_q[k].pid, p->id ? p->id : "", sizeof posted_q[k].pid);
    if (http_get(url, posted_sent, (void *)(intptr_t)k) != 0) bot_log("telegram: no free slot to send");
}

/* The topics a group already had when she came. Telegram lists a group's
 * topics to a person's account and never to a bot, so a person in the group
 * hands them to her, from their own account, one of two ways:
 *
 *   on Telegram, in her private chat (Telegram says who sent it):
 *     /ztopics <group chat id>
 *     <topic id> <its name>
 *     ...
 *   on XPRS, from the app of somebody linked with her:
 *     t:command d:<her> cmd:ztopic arg:TG<group>H<topic> m:<its name>
 *
 * Either way the topics wait in "offered" until Telegram says that
 * account is in the group; then each gets its folder, as a topic somebody
 * writes in does. */
#define OFFER_MAX 8
static struct { char chat[32]; char tg[32]; char reply[32]; } offer_q[OFFER_MAX];
static int offer_next;

static void bridge_offered_setup(void)
{
    db_exec("CREATE TABLE IF NOT EXISTS offered(chat TEXT, thread TEXT, name TEXT, tg TEXT, PRIMARY KEY(chat, thread))", 0);
}

/* Keep topic [thread] named [name] of [chat], said by Telegram account [tg]. */
static void offer_keep(const char *chat, const char *thread, const char *name, const char *tg)
{
    char q[400];
    q[0] = 0;
    append(q, "[\"", sizeof q); append_json(q, chat, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, thread, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, name, sizeof q);
    append(q, "\",\"", sizeof q); append_json(q, tg, sizeof q); append(q, "\"]", sizeof q);
    db_exec("INSERT OR REPLACE INTO offered(chat, thread, name, tg) VALUES(?,?,?,?)", q);
}

static void offer_checked(int status, const char *body, int len, void *ctx)
{
    (void)len;
    int k = (int)(intptr_t)ctx;
    if (k < 0 || k >= OFFER_MAX || !offer_q[k].chat[0]) return;
    char st[24] = "", p[96];
    const char *res = status == 200 ? j_get(body, "result") : 0;
    j_text(res ? j_get(res, "status") : 0, st, sizeof st);
    params2(p, sizeof p, offer_q[k].chat, offer_q[k].tg);
    int made = 0, in = same(st, "creator") || same(st, "administrator") || same(st, "member");
    char x5[16];
    if (!in) {
        bot_log("bridge: topics offered by somebody not in their group");
    } else if (bridge_of("chat", offer_q[k].chat, x5, sizeof x5) && !bridge_gone(offer_q[k].chat)) {
        for (int i = 0; i < 100; i++) {
            char rows[300], thread[24] = "", name[64] = "", folder[16];
            db_query("SELECT thread, name FROM offered WHERE chat=? AND tg=? LIMIT 1", p, rows, sizeof rows);
            json_get(rows, "thread", thread, sizeof thread);
            json_get(rows, "name", name, sizeof name);
            if (!thread[0]) break;
            if (bridge_topic(offer_q[k].chat, offer_q[k].chat + 4, thread, name, x5, folder, sizeof folder)) made++;
            char d[96];
            params2(d, sizeof d, offer_q[k].chat, thread);
            db_exec("DELETE FROM offered WHERE chat=? AND thread=?", d);
        }
    }
    db_exec("DELETE FROM offered WHERE chat=? AND tg=?", p);
    if (offer_q[k].reply[0]) {
        char t[160];
        if (!in) bot__cpy(t, "Telegram says you are not in that group, so I made no folders.", sizeof t);
        else {
            t[0] = 0;
            append(t, "Done: ", sizeof t);
            number(t, made, sizeof t);
            append(t, made == 1 ? " folder made." : " folders made.", sizeof t);
        }
        tg_say_html(offer_q[k].reply, t, "");
    }
    offer_q[k].chat[0] = 0;
}

/* Ask Telegram whether account [tg] is in [chat], then make the folders it
 * offered. [reply]: her private chat with it, to say what was done, or "". */
static int offer_check(const char *chat, const char *tg, const char *reply)
{
    int k = offer_next;
    offer_next = (offer_next + 1) % OFFER_MAX;
    bot__cpy(offer_q[k].chat, chat, sizeof offer_q[k].chat);
    bot__cpy(offer_q[k].tg, tg, sizeof offer_q[k].tg);
    bot__cpy(offer_q[k].reply, reply, sizeof offer_q[k].reply);
    static char url[400];
    url[0] = 0;
    append(url, api, sizeof url);
    append(url, "/bot", sizeof url);
    append(url, token, sizeof url);
    append(url, "/getChatMember?chat_id=", sizeof url);
    url_add(url, chat, sizeof url);
    append(url, "&user_id=", sizeof url);
    url_add(url, tg, sizeof url);
    if (!token[0] || http_get(url, offer_checked, (void *)(intptr_t)k) != 0) {
        offer_q[k].chat[0] = 0;
        return 0;
    }
    return 1;
}

/* Digits of [s] into [out]; the rest of [s] after them. */
static const char *digits(const char *s, char *out, unsigned cap)
{
    unsigned n = 0;
    while (*s >= '0' && *s <= '9' && n + 1 < cap) out[n++] = *s++;
    out[n] = 0;
    return s;
}

/* "/ztopics <chat>" and a topic a line, in her private chat on Telegram. */
static int bridge_tg_topics(const char *reply, const char *tg, const char *text)
{
    const char *s = text + 8; /* past "/ztopics" */
    while (*s == ' ') s++;
    char chat[32] = "-", x5[16];
    if (*s == '-') s++;
    s = digits(s, chat + 1, sizeof chat - 1);
    if (!starts(chat, "-100") || !bridge_of("chat", chat, x5, sizeof x5) || bridge_gone(chat)) {
        tg_say_html(reply, "I do not bridge that group.", "");
        return 1;
    }
    int n = 0;
    while (*s) {
        while (*s == '\n' || *s == '\r' || *s == ' ') s++;
        char thread[24], name[64];
        s = digits(s, thread, sizeof thread);
        while (*s == ' ') s++;
        unsigned k = 0;
        while (*s && *s != '\n' && *s != '\r') {
            if (k + 1 < sizeof name) name[k++] = *s;
            s++;
        }
        name[k] = 0;
        if (thread[0] && !same(thread, "1")) { offer_keep(chat, thread, name, tg); n++; }
        else if (!thread[0]) while (*s && *s != '\n') s++;
    }
    if (!n) tg_say_html(reply, "Send /ztopics with the group and then one topic a line: its number and its name.", "");
    else if (!offer_check(chat, tg, reply)) tg_say_html(reply, "I am busy, ask again later.", "");
    return 1;
}

/* "cmd:ztopic": 1 when the command was this. */
static int bridge_offer(cmd_t *c)
{
    if (!same(c->word, "ztopic")) return 0;
    char num[24] = "", thread[24] = "";
    const char *a = c->arg;
    if (starts(a, "TG")) {
        const char *r = digits(a + 2, num, sizeof num);
        if (*r == 'H') r = digits(r + 1, thread, sizeof thread);
        if (*r) thread[0] = 0;
    }
    /* Topic 1 is General, which is the group itself. */
    if (!num[0] || !thread[0] || same(thread, "1")) {
        result(c, 400, "Name the topic as TG<group>H<topic>.");
        return 1;
    }
    char chat[32] = "-100", x5[16];
    append(chat, num, sizeof chat);
    if (!bridge_of("chat", chat, x5, sizeof x5) || bridge_gone(chat)) {
        result(c, 404, "I do not bridge that group.");
        return 1;
    }
    char p[96], rows[160], had[16] = "";
    params2(p, sizeof p, chat, thread);
    db_query("SELECT folder FROM topics WHERE chat=? AND thread=?", p, rows, sizeof rows);
    json_get(rows, "folder", had, sizeof had);
    if (had[0]) {
        result(c, 200, "That topic has its folder already.");
        return 1;
    }
    char tg[32], tu[TG_USER_MAX], x1[16];
    if (!link_of("x1", c->from, tg, sizeof tg, tu, sizeof tu, x1, sizeof x1)) {
        result(c, 403, "Link your Telegram account with me first: send me /link.");
        return 1;
    }
    offer_keep(chat, thread, c->text ? c->text : "", tg);
    if (!offer_check(chat, tg, "")) {
        result(c, 429, "I am busy, ask again later.");
        return 1;
    }
    result(c, 200, "Thanks, I will make its folder.");
    return 1;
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
    } else if (bridge_add(x5, x1)) {
        char t[200] = "Done, I invited you to ";
        append(t, x5, sizeof t);
        append(t, ". Accept the invitation in the Chat and write away: I carry it to Telegram.", sizeof t);
        reply(m, t);
    } else {
        reply(m, "Something went wrong on my side. Try again in a minute.");
    }
    return 1;
}
