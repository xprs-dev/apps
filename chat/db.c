#include "db.h"
#include "xprs_wasm_hal.h"

/* ── strings ──────────────────────────────────────────────────────── */
unsigned s_len(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
int s_eq(const char *a, const char *b) {
  while (*a && *b && *a == *b) { a++; b++; }
  return *a == *b;
}
int s_pre(const char *s, const char *pre) {
  while (*pre) { if (*s != *pre) return 0; s++; pre++; }
  return 1;
}
void s_cpy(char *d, const char *s, unsigned m) {
  unsigned i = 0;
  if (m == 0) return;
  while (i < m - 1 && s[i]) { d[i] = s[i]; i++; }
  d[i] = 0;
}
void s_cat(char *d, const char *s, unsigned m) {
  unsigned l = s_len(d), i = 0;
  if (m == 0) return;
  while (l + i < m - 1 && s[i]) { d[l + i] = s[i]; i++; }
  d[l + i] = 0;
}
char s_up(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }
void u_lltoa(unsigned long long v, char *out) {
  char t[24]; int j = 0;
  if (v == 0) t[j++] = '0';
  while (v > 0) { t[j++] = (char)('0' + v % 10); v /= 10; }
  int k = 0; while (j > 0) out[k++] = t[--j]; out[k] = 0;
}
void u_itoa(unsigned v, char *out) { u_lltoa(v, out); }

/* ── JSON, read ───────────────────────────────────────────────────── */
static int jhexv(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
/* Find `"key":` and return a pointer just past the colon, or 0. */
static const char *jfind(const char *buf, const char *key) {
  char pat[80]; pat[0] = '"'; pat[1] = 0;
  s_cat(pat, key, sizeof(pat)); s_cat(pat, "\":", sizeof(pat));
  unsigned pl = s_len(pat);
  for (const char *p = buf; *p; p++) {
    /* A row's "packet" is the core's parse and has keys of its own (sig:,
     * scope:, via:, ts:): a row field is never found inside it. */
    if (*p == '"' && p != buf && (p[-1] == '{' || p[-1] == ',')) {
      static const char pk[] = "\"packet\":";
      unsigned k = 0;
      while (pk[k] && p[k] == pk[k]) k++;
      if (!pk[k] && !s_eq(key, "packet")) {
        const char *after = json_skip(p + k);
        if (!after) break;
        p = after - 1;
        continue;
      }
    }
    unsigned i = 0;
    while (i < pl && p[i] == pat[i]) i++;
    if (i == pl) return p + pl;
  }
  return 0;
}
/* Decode a JSON string body starting after its opening quote into out. */
static const char *jdecode(const char *p, char *out, unsigned m) {
  unsigned i = 0;
  while (*p && *p != '"' && i < m - 1) {
    if (*p == '\\' && p[1]) {
      p++;
      /* \uXXXX -> one byte. The host JSON-encodes received bytes, so the 0x1f
       * field separator arrives as . */
      if (*p == 'u' && jhexv(p[1]) >= 0 && jhexv(p[2]) >= 0 &&
          jhexv(p[3]) >= 0 && jhexv(p[4]) >= 0) {
        int v = (jhexv(p[1]) << 12) | (jhexv(p[2]) << 8) |
                (jhexv(p[3]) << 4) | jhexv(p[4]);
        p += 5;
        out[i++] = (char)(v & 0xff);
      } else if (*p == 'n') { out[i++] = '\n'; p++; }
      else if (*p == 't') { out[i++] = '\t'; p++; }
      else if (*p == 'r') { p++; }
      else { out[i++] = *p++; }
    } else out[i++] = *p++;
  }
  out[i] = 0;
  return p;
}
int jstr(const char *buf, const char *key, char *out, unsigned m) {
  out[0] = 0;
  const char *p = jfind(buf, key);
  if (!p) return 0;
  while (*p == ' ') p++;
  if (*p != '"') return 0;
  jdecode(p + 1, out, m);
  return 1;
}
long long jint(const char *buf, const char *key) {
  const char *p = jfind(buf, key);
  if (!p) return 0;
  while (*p == ' ') p++;
  int neg = 0;
  if (*p == '-') { neg = 1; p++; }
  long long v = 0;
  while (*p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; }
  return neg ? -v : v;
}
int jbool_def(const char *buf, const char *key, int def) {
  const char *p = jfind(buf, key);
  if (!p) return def;
  while (*p == ' ') p++;
  return *p == 't' || *p == '1';
}
int jbool(const char *buf, const char *key) { return jbool_def(buf, key, 0); }

unsigned jpacket(const char *row, char *out, unsigned cap) {
  return pkt_copy(row, out, cap);
}

unsigned jpacket_size(const char *row) {
  unsigned n = 0;
  static char k[32], v[4096];
  const char *q = pkt_obj(row);
  while (q && (q = pkt_next(q, k, sizeof(k), v, sizeof(v))))
    n += (n ? 1 : 0) + s_len(k) + 1 + s_len(v);
  return n;
}

int next_object(const char **cur, char *out, unsigned cap) {
  const char *p = *cur;
  while (*p && *p != '{') p++;
  if (*p != '{') { *cur = p; out[0] = 0; return 0; }
  unsigned i = 0; int instr = 0, depth = 0;
  while (*p) {
    char ch = *p;
    if (i < cap - 1) out[i++] = ch;
    if (instr) {
      if (ch == '\\' && p[1]) { if (i < cap - 1) out[i++] = p[1]; p += 2; continue; }
      if (ch == '"') instr = 0;
    } else {
      if (ch == '"') instr = 1;
      else if (ch == '{') depth++;
      else if (ch == '}') { depth--; p++; if (depth == 0) break; continue; }
    }
    p++;
  }
  out[i] = 0; *cur = p; return 1;
}

/* ── JSON, write: jesc is the SDK's (sdk/wapp_xprs.h) ─────────────── */
void pj_init(pj_t *p) { p->b[0] = '['; p->b[1] = 0; p->first = 1; }
static void pj_sep(pj_t *p) {
  if (!p->first) s_cat(p->b, ",", sizeof(p->b));
  p->first = 0;
}
void pj_str(pj_t *p, const char *s) {
  pj_sep(p);
  s_cat(p->b, "\"", sizeof(p->b));
  jesc(p->b, sizeof(p->b), s ? s : "");
  s_cat(p->b, "\"", sizeof(p->b));
}
void pj_int(pj_t *p, long long v) {
  pj_sep(p);
  char nb[24];
  if (v < 0) { s_cat(p->b, "-", sizeof(p->b)); u_lltoa((unsigned long long)(-v), nb); }
  else u_lltoa((unsigned long long)v, nb);
  s_cat(p->b, nb, sizeof(p->b));
}
const char *pj_done(pj_t *p) { s_cat(p->b, "]", sizeof(p->b)); return p->b; }

/* ── database ───────────────────────────────────────────────────────── */
int db_open(const char *relpath) {
  return hal_db_open(relpath, s_len(relpath));
}
void db_close(int h) { if (h >= 0) hal_db_close(h); }
/* How many statements this module has run: what a room open costs is this
 * number before and after (tests/native, statement budgets). */
static unsigned long g_db_calls;
unsigned long db_calls(void) { return g_db_calls; }
/* A listener for every statement (the tests ask zx how each one is answered,
 * so a read of a whole room fails there); null outside them. */
void (*db_on_sql)(int h, const char *sql, const char *params);

int db_exec(int h, const char *sql, const char *params) {
  g_db_calls++;
  if (db_on_sql) db_on_sql(h, sql, params);
  return hal_db_exec(h, sql, s_len(sql),
                         params ? params : "", params ? s_len(params) : 0);
}
int db_query(int h, const char *sql, const char *params, char *out, unsigned cap) {
  g_db_calls++;
  if (db_on_sql) db_on_sql(h, sql, params);
  int n = hal_db_query(h, sql, s_len(sql),
                           params ? params : "", params ? s_len(params) : 0,
                           out, cap - 1);
  if (n >= 0 && (unsigned)n < cap) out[n] = 0; else out[0] = 0;
  return n;
}
long long db_int(int h, const char *sql, const char *params, long long def) {
  char out[160];
  if (db_query(h, sql, params, out, sizeof(out)) <= 0) return def;
  /* [{"n":42}] -- the first number after the first colon. Null answers def:
   * a SUM over nothing is NULL, and max(ts) of an empty room is too. */
  const char *p = out;
  while (*p && *p != ':') p++;
  if (!*p) return def;
  p++;
  while (*p == ' ') p++;
  if (*p == 'n') return def;
  int neg = 0;
  if (*p == '-') { neg = 1; p++; }
  if (*p < '0' || *p > '9') return def;
  long long v = 0;
  while (*p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; }
  return neg ? -v : v;
}

void db_init_index(int h) {
  db_exec(h,
          "CREATE TABLE IF NOT EXISTS rooms("
          "id TEXT PRIMARY KEY,"           /* "#LOCAL", "#NAME", "X5ABCD", "X16JK8" */
          "file TEXT NOT NULL,"            /* rooms/<encoded>.zx, written once */
          "title TEXT NOT NULL DEFAULT '',"
          "activity_ts INTEGER NOT NULL DEFAULT 0,"
          "unread INTEGER NOT NULL DEFAULT 0,"
          "last_line TEXT NOT NULL DEFAULT '',"
          "closed INTEGER NOT NULL DEFAULT 0,"
          "private INTEGER NOT NULL DEFAULT 0)",
          0);
  db_exec(h, "CREATE INDEX IF NOT EXISTS rooms_act ON rooms(activity_ts DESC)", 0);
  /* Archived by the person: off the rail, out of the badge, no notification,
   * but still stored and still receiving, the way a messenger archives.
   * Unlike `closed`, a new message does not bring it back. ALTER for older
   * tables; the duplicate-column error is ignored (db_exec never throws). */
  db_exec(h, "ALTER TABLE rooms ADD COLUMN archived INTEGER NOT NULL DEFAULT 0", 0);
  /* The conversation this one is a folder of, when the core says so (a
   * Telegram group's topic: its group, delivered as `in`). An XPRS group's
   * folders come from hal_xprs_groups instead. */
  db_exec(h, "ALTER TABLE rooms ADD COLUMN parent TEXT NOT NULL DEFAULT ''", 0);
  /* For a conversation with folders: when its newest folder last spoke and
   * what was said there. Its own last_line/activity_ts stay its own (the
   * group's "General"); the rail lists it by whichever is newer. */
  db_exec(h, "ALTER TABLE rooms ADD COLUMN kids_ts INTEGER NOT NULL DEFAULT 0", 0);
  db_exec(h, "ALTER TABLE rooms ADD COLUMN kids_line TEXT NOT NULL DEFAULT ''", 0);
  /* A 1:1 is SEALED unless a person chose clear text for it. The old `private`
   * column said the opposite (0 = plain), so every conversation made before
   * this default would have stayed readable on the air; `plain` is 1 only
   * for a conversation somebody marked so, and every other row, old or new,
   * is sealed. */
  db_exec(h, "ALTER TABLE rooms ADD COLUMN plain INTEGER NOT NULL DEFAULT 0", 0);
  /* Whether a new message here raises a notification and counts in the
   * launcher badge. NULL is the room's default (room_notifies): the Global
   * room is too busy to interrupt anybody, every other room does. 0 or 1 is
   * what a person chose, and a later change of default leaves it alone. */
  db_exec(h, "ALTER TABLE rooms ADD COLUMN notify INTEGER", 0);
  /* When the room was made here (seconds), 0 for one made before this was
   * kept: what a group said before that is its history, not news. */
  db_exec(h, "ALTER TABLE rooms ADD COLUMN born INTEGER NOT NULL DEFAULT 0", 0);
  /* Statuses are the Status wapp's alone (2026-12-06): the strip that
   * headed the list, and the people it was kept for, are gone. */
  db_exec(h, "DROP TABLE IF EXISTS statuses", 0);
  db_exec(h, "DROP TABLE IF EXISTS people", 0);
  db_exec(h, "CREATE TABLE IF NOT EXISTS blocked(call TEXT PRIMARY KEY)", 0);
  /* Callsigns whose mentions of this person do not notify (XPRS.md 7.5.2:
   * anyone may mention anyone, so whoever is named may mute a callsign). */
  db_exec(h, "CREATE TABLE IF NOT EXISTS mention_mutes(call TEXT PRIMARY KEY)", 0);
  db_exec(h, "CREATE TABLE IF NOT EXISTS hidden(mid TEXT PRIMARY KEY)", 0);
  /* People asking to join a closed group this station moderates (10.3):
   * shown to its admin and moderators until accepted or declined. */
  db_exec(h, "CREATE TABLE IF NOT EXISTS joinreq(gid TEXT NOT NULL, call TEXT NOT NULL, "
             "body TEXT, ts INTEGER, PRIMARY KEY(gid, call))", 0);
  /* Requests already answered, so a late copy of one is not asked again. */
  db_exec(h, "CREATE TABLE IF NOT EXISTS joinreq_done(gid TEXT NOT NULL, call TEXT NOT NULL, "
             "body TEXT NOT NULL, ts INTEGER, PRIMARY KEY(gid, call, body))", 0);
  /* The same two, judged by WHEN a request was sent (mts, the message's own
   * ts:) instead of by its words. One person's requests are one request:
   * the newest is shown, a copy of an older one is not news, and an answer
   * answers everything that person sent before it. The tables above held
   * one row per person but deduplicated by the words, so a person who asked
   * three times had each request replace the others as copies arrived over
   * different bearers, each replacement wrote another note in the room, and
   * a decline marked only the words on screen at that moment as answered
   * (seen on the bench phone, 2026-11-23). */
  db_exec(h, "CREATE TABLE IF NOT EXISTS jreq(gid TEXT NOT NULL, call TEXT NOT NULL, "
             "body TEXT, mts INTEGER NOT NULL, ts INTEGER, PRIMARY KEY(gid, call))", 0);
  db_exec(h, "CREATE TABLE IF NOT EXISTS jreq_done(gid TEXT NOT NULL, call TEXT NOT NULL, "
             "mts INTEGER NOT NULL, ts INTEGER, PRIMARY KEY(gid, call))", 0);
  /* Pending requests of an older build carry over, once. */
  if (db_int(h, "SELECT 1 AS n FROM meta WHERE k='jreq_moved' LIMIT 1", 0, 0) != 1) {
    db_exec(h, "INSERT OR IGNORE INTO jreq(gid, call, body, mts, ts) "
               "SELECT gid, call, body, COALESCE(ts, 0), ts FROM joinreq", 0);
    db_exec(h, "INSERT OR REPLACE INTO meta(k, v) VALUES('jreq_moved', '1')", 0);
  }
  /* Which room a 1:1 we sent lives in, keyed by the receipt id the core
   * reports on xprs.status.tx -- so a tick can find its bubble after a
   * restart. */
  db_exec(h, "CREATE TABLE IF NOT EXISTS tx(rid TEXT PRIMARY KEY, room TEXT NOT NULL)", 0);
  db_exec(h, "CREATE TABLE IF NOT EXISTS meta(k TEXT PRIMARY KEY, v TEXT)", 0);
}

void db_init_room(int h) {
  db_exec(h,
          "CREATE TABLE IF NOT EXISTS messages("
          "seq INTEGER PRIMARY KEY AUTOINCREMENT,"   /* display order */
          "mid TEXT NOT NULL UNIQUE,"                /* THE dedup */
          "dir TEXT NOT NULL,"                       /* in | out */
          "sender TEXT NOT NULL,"
          "ts INTEGER NOT NULL,"                     /* sender epoch, else arrival */
          "body TEXT NOT NULL,"
          "parent TEXT NOT NULL DEFAULT '',"
          "via TEXT NOT NULL DEFAULT '',"
          "auth TEXT NOT NULL DEFAULT '',"
          "enc INTEGER NOT NULL DEFAULT 0,"
          "rid TEXT NOT NULL DEFAULT '',"
          "status TEXT NOT NULL DEFAULT '',"
          "sys INTEGER NOT NULL DEFAULT 0)",
          0);
  /* A room is drawn in (ts, seq) order, newest page first, and every arrival
   * asks for the newest (room_admit). ONE index answers all of it: the
   * newest page, the page before a message, the rows around a jump and the
   * list's line. The index on ts alone that was here made each of those
   * sort every row of the room (150 ms for 50,000 on a desktop, three times
   * per open; performance.md 8.51), and while it exists the planner takes it
   * for a ts range and sorts again, so it goes. */
  db_exec(h, "CREATE INDEX IF NOT EXISTS messages_ts_seq ON messages(ts, seq)", 0);
  db_exec(h, "DROP INDEX IF EXISTS messages_ts", 0);
  /* Words that arrived after newer ones were already here, drawn up the
   * history: kept until their bubble has been on screen (room_seen). */
  db_exec(h, "CREATE TABLE IF NOT EXISTS marks(mid TEXT PRIMARY KEY, kind TEXT NOT NULL, ts INTEGER NOT NULL)", 0);
  db_exec(h, "CREATE INDEX IF NOT EXISTS marks_ts ON marks(ts)", 0);
  db_exec(h, "CREATE TABLE IF NOT EXISTS reactions("
             "mid TEXT, who TEXT, kind TEXT, PRIMARY KEY(mid, who))", 0);
  /* Messages said again in full (room_replace: a bridged picture first said
   * as "[photo]"): the words-only copy's id, so a later replay of it (a
   * refill from the archive) is not a second row. */
  db_exec(h, "CREATE TABLE IF NOT EXISTS replaced(mid TEXT PRIMARY KEY, new_mid TEXT NOT NULL)", 0);
  db_exec(h, "CREATE TABLE IF NOT EXISTS meta(k TEXT PRIMARY KEY, v TEXT)", 0);
  /* Whether an inbound message has had its s:read sent (XPRS.md 13.7). A per-
   * message flag on the row itself, in the DATABASE not RAM, because the
   * message is stored by whichever engine hears it (often the headless one)
   * while the room is opened by the page engine -- the two share this file and
   * nothing else. Opening a room acks every inbound row still at 0, so OLDER
   * messages get read receipts too, not only ones that arrived live. Column is
   * added by ALTER for tables created before it existed; the duplicate-column
   * error on a table that already has it is ignored (db_exec never throws). */
  db_exec(h, "ALTER TABLE messages ADD COLUMN read_sent INTEGER NOT NULL DEFAULT 0", 0);
  /* The rows still at 0 are a short range of this index (room_flush_reads
   * settles them at each open); without it "what is owed" read every row. */
  db_exec(h, "CREATE INDEX IF NOT EXISTS messages_owed ON messages(read_sent)", 0);
  /* Whether this message carries an `xr:` field (9.2.1): its content is
   * partly obfuscated, so it renders tappable with a tip. ALTER for older
   * tables; the duplicate-column error is ignored (db_exec never throws). */
  db_exec(h, "ALTER TABLE messages ADD COLUMN obf INTEGER NOT NULL DEFAULT 0", 0);
  /* How words from a radio or another network got here, as the core said it:
   * "APRS \xc2\xb7 144.800 MHz". Not worked out again from the callsign, which
   * does not always say it. '' for everything else. */
  db_exec(h, "ALTER TABLE messages ADD COLUMN origin TEXT NOT NULL DEFAULT ''", 0);
  /* XPRS.md 7.8. A message is never overwritten: `body` stays the ORIGINAL
   * for good, and every correction, withdrawal and moderator act on it is a
   * row in `versions`, keyed on the packet that made it. What is shown is
   * worked out from the two, so a vote of the order they arrived in cannot
   * change the answer. `nver` is how many rows `versions` holds for it, so a
   * row with none costs no lookup when a room is drawn. `orphan` marks a
   * placeholder made from a correction whose original has not arrived (7.8.1),
   * to be filled in when it does. `deleted` is a withdrawal that stood: the
   * text is gone from here, as it is asked to be everywhere. */
  db_exec(h, "ALTER TABLE messages ADD COLUMN nver INTEGER NOT NULL DEFAULT 0", 0);
  db_exec(h, "ALTER TABLE messages ADD COLUMN orphan INTEGER NOT NULL DEFAULT 0", 0);
  db_exec(h, "ALTER TABLE messages ADD COLUMN deleted INTEGER NOT NULL DEFAULT 0", 0);
  /* kind 0 an author's edit, 1 an author's withdrawal, 2 a moderator's edit,
   * 3 a moderator's removal; `srole` is the moderator's rank (3 mod, 4 admin). */
  db_exec(h, "CREATE TABLE IF NOT EXISTS versions("
             "vid TEXT PRIMARY KEY,"
             "root TEXT NOT NULL,"
             "kind INTEGER NOT NULL,"
             "sender TEXT NOT NULL,"
             "ts INTEGER NOT NULL,"
             "body TEXT NOT NULL DEFAULT '',"
             "enc INTEGER NOT NULL DEFAULT 0,"
             "srole INTEGER NOT NULL DEFAULT 0,"
             "rid TEXT NOT NULL DEFAULT '',"
             "status TEXT NOT NULL DEFAULT '')", 0);
  db_exec(h, "CREATE INDEX IF NOT EXISTS versions_root ON versions(root)", 0);
}

/* A room file made or brought up to date by this build says so, and the next
 * handle on it asks one keyed read instead of the statements above (fourteen
 * at every first open of every room, in each engine). Raise the number with
 * any change to db_init_room. */
#define ROOM_SCHEMA 4
int db_room_current(int h) {
  return db_int(h, "SELECT CAST(v AS INTEGER) AS n FROM meta WHERE k='schema' LIMIT 1", 0, 0) == ROOM_SCHEMA;
}
void db_room_mark(int h) {
  pj_t p; pj_init(&p); pj_int(&p, ROOM_SCHEMA);
  db_exec(h, "INSERT OR REPLACE INTO meta(k,v) VALUES('schema',?)", pj_done(&p));

}
