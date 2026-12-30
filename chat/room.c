#include "room.h"
#include "db.h"
#include "thread.h"
#include "xprs.h"
#include "xprs_wasm_hal.h"
#include "../sdk/wapp_i18n.h"

/* The three rooms by range (XPRS.md 9.11): what is said undirected, filed
 * by the scope its author gave it. Local is Bluetooth, ESP-NOW and the LAN;
 * Regional adds LoRa and radio; Global is everywhere, the internet too. */
#define LOCAL "#LOCAL"
#define REGIONAL "#REGIONAL"
#define GLOBAL "#GLOBAL"
static int scoped_room(const char *id) {
  return s_eq(id, LOCAL) || s_eq(id, REGIONAL) || s_eq(id, GLOBAL);
}
#define TAIL 50
/* Rows of one second a page may have to step over (see emit_newest_first). */
#define PAGE_TIES 24
/* Open room files kept: the rooms a list shows are read ahead (room_warm),
 * and the one tapped next should still be among them. */
#define ROOM_H_MAX 12
/* How much of a room is read ahead of a tap. */
#define WARM 30
/* Most late arrivals a room keeps a mark for, and most rows a jump to one
 * draws above the tail (room_around). */
#define MARKS_MAX 50
#define AROUND_MAX 200

static char g_self[16] = "";
static char g_open[48] = "";     /* the conversation on screen, or "" */
static char g_jump[24] = "";     /* late words a tapped notification asked for */
static char g_top[48] = "";      /* first row of the rail as last drawn */
static int  g_open_mod;          /* 1: a moderator or the admin of the open group; 2: may remove in the open public room */
static int  g_local_on = 1;
static int  g_idx = -1;
static int  g_said_nodb = 0;
static struct { char id[48]; int h; unsigned long long used; } g_rh[ROOM_H_MAX];
static unsigned long long g_tick;

/* One reply buffer for every query here: 50 rows of a 900-byte body with
 * JSON escaping is ~57 KB, so 64. Sized for the worst legitimate input, not
 * the median (docs/performance.md 8.9). */
static char g_q[65536];

void log1(const char *line) { hal_log(1, line, s_len(line)); }

/* ── ids ──────────────────────────────────────────────────────────── */
static void room_flush_reads(int h);

static int is_xgroup(const char *id) {
  return id[0] == '#' && id[1] == 'X' && id[2] == '5' && s_len(id) == 7;
}
/* Regional and Global: the rooms that belong to no station and no group,
 * whose moderators are the keys published at xprs.dev (XPRS.md 10.10.3).
 * The core names them together as the group "*". */
static int is_pubroom(const char *id) {
  return s_eq(id, "#REGIONAL") || s_eq(id, "#GLOBAL");
}
/* An open group (7.3, `#LISBOA`): not one of the rooms by range, not a
 * closed group's callsign. Its moderators are the public rooms' and whoever
 * a moderator of it appointed (10.10.4); the core keeps that record under
 * the group's own name. */
static int is_opengroup(const char *id) {
  return id[0] == '#' && id[1] && !is_xgroup(id) && !is_pubroom(id) && !s_eq(id, "#LOCAL");
}
/* A group that can be passed on as a link: `#X5...` (a closed or public
 * group, by its callsign) or `#NAME` (an open group). The three rooms by
 * range are no group and are everybody's already. */
int room_shares(const char *id) {
  if (!id || id[0] != '#' || !id[1]) return 0;
  if (s_eq(id, "#LOCAL") || s_eq(id, "#REGIONAL") || s_eq(id, "#GLOBAL")) return 0;
  for (const char *p = id + 1; *p; p += 1) {
    char ch = *p;
    /* Another script's letters too (7.3): bytes of UTF-8. */
    if ((unsigned char)ch >= 0x80) continue;
    if (!((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) return 0;
  }
  return 1;
}

int room_renderable(const char *id) {
  if (!id || !id[0]) return 0;
  if (id[0] == '#') return id[1] != 0;
  return xprs_is_station(id);
}
static const char *room_icon(const char *id) {
  if (s_eq(id, LOCAL)) return "campaign";
  if (s_eq(id, REGIONAL)) return "cell_tower";
  if (s_eq(id, GLOBAL)) return "public";
  if (is_xgroup(id)) return "group";
  if (id[0] == '#') return "tag";
  return "person";
}
/* Injective, never reversed, never renamed: an encrypted profile derives the
 * database key from the relative path, so a renamed file is unreadable. A
 * byte of another script (an open group named `#РУССКИЙ`, 7.3) is `_x` and
 * its two hex digits; every older name keeps its file. */
static int room_file(const char *id, char *out, unsigned cap) {
  static const char hx[] = "0123456789abcdef";
  s_cpy(out, "rooms/", cap);
  unsigned l = s_len(out);
  for (const char *p = id; *p; p++) {
    char c = *p;
    const char *rep = 0;
    if (c == '#') rep = "_h";
    else if (c == '*') rep = "_s";
    else if (c == '-') rep = "_d";
    else if (c == '_') rep = "__";
    else if ((unsigned char)c >= 0x80) {
      if (l + 5 >= cap) return 0;
      out[l++] = '_'; out[l++] = 'x';
      out[l++] = hx[(unsigned char)c >> 4]; out[l++] = hx[(unsigned char)c & 15];
      out[l] = 0;
      continue;
    }
    else if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
               (c >= '0' && c <= '9'))) return 0;
    if (l + 3 >= cap) return 0;
    if (rep) { out[l++] = rep[0]; out[l++] = rep[1]; }
    else out[l++] = c;
    out[l] = 0;
  }
  s_cat(out, ".zx", cap);
  return 1;
}

/* ── handles ──────────────────────────────────────────────────────── */
static int hexc(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }

/* Ids stored with a tail of stale bytes. The host wrote one's own id back
 * without a NUL (fixed in the engine, writeWappId), so "e46175" was stored as
 * "e46175essage" and the archive's copy of the same message, "e46175", was
 * drawn beside it (2026-12-02). Once per room: such a row takes back its six
 * characters, or, when the clean row is there already, gives it its words if
 * they are the longer and is dropped. */
static void heal_ids(int h) {
  if (db_int(h, "SELECT 1 AS n FROM meta WHERE k='ids_v1' LIMIT 1", 0, 0) == 1) return;
  int n = db_query(h, "SELECT mid,body FROM messages WHERE mid GLOB '???????*'", 0, g_q, sizeof(g_q));
  if (n > 0) {
    static char bad[16][48];
    static char words[16][BODY_MAX + 1];
    static char row[ROW_MAX];
    int k = 0;
    const char *cur = g_q;
    while (k < 16 && next_object(&cur, row, sizeof(row))) {
      char mid[48];
      jstr(row, "mid", mid, sizeof(mid));
      int ok = s_len(mid) > 6, tail = 0;
      for (int i = 0; ok && i < 6; i++) ok = hexc(mid[i]);
      for (int i = 6; ok && mid[i]; i++) if (!hexc(mid[i])) tail = 1;
      if (!ok || !tail) continue;
      s_cpy(bad[k], mid, sizeof(bad[k]));
      jstr(row, "body", words[k], sizeof(words[k]));
      k++;
    }
    for (int i = 0; i < k; i++) {
      char real[8];
      s_cpy(real, bad[i], 7);
      pj_t q; pj_init(&q); pj_str(&q, real);
      if (db_int(h, "SELECT 1 AS n FROM messages WHERE mid=? LIMIT 1", pj_done(&q), 0) == 1) {
        static char was[BODY_MAX + 1];
        was[0] = 0;
        pj_t r; pj_init(&r); pj_str(&r, real);
        if (db_query(h, "SELECT body FROM messages WHERE mid=? LIMIT 1", pj_done(&r), g_q, sizeof(g_q)) > 0) {
          const char *c = g_q;
          if (next_object(&c, row, sizeof(row))) jstr(row, "body", was, sizeof(was));
        }
        if (s_len(words[i]) > s_len(was)) {
          pj_t u; pj_init(&u); pj_str(&u, words[i]); pj_str(&u, real);
          db_exec(h, "UPDATE messages SET body=? WHERE mid=?", pj_done(&u));
        }
        pj_t d; pj_init(&d); pj_str(&d, bad[i]);
        db_exec(h, "DELETE FROM messages WHERE mid=?", pj_done(&d));
      } else {
        pj_t u; pj_init(&u); pj_str(&u, real); pj_str(&u, bad[i]);
        db_exec(h, "UPDATE messages SET mid=? WHERE mid=?", pj_done(&u));
      }
      pj_t rr; pj_init(&rr); pj_str(&rr, real); pj_str(&rr, bad[i]);
      db_exec(h, "UPDATE reactions SET mid=? WHERE mid=?", pj_done(&rr));
    }
  }
  db_exec(h, "INSERT OR REPLACE INTO meta(k,v) VALUES('ids_v1','1')", 0);
}

static int room_handle(const char *id) {
  int free_i = -1, lru = 0;
  for (int i = 0; i < ROOM_H_MAX; i++) {
    if (g_rh[i].h >= 0 && s_eq(g_rh[i].id, id)) { g_rh[i].used = ++g_tick; return g_rh[i].h; }
    if (g_rh[i].h < 0) { if (free_i < 0) free_i = i; }
    else if (g_rh[i].used < g_rh[lru].used) lru = i;
  }
  char file[160];
  if (!room_file(id, file, sizeof(file))) return -1;
  int h = db_open(file);
  if (h < 0) return -1;
  /* One keyed read for a file this build already brought up to date. */
  if (!db_room_current(h)) {
    db_init_room(h);
    heal_ids(h);
    db_room_mark(h);
  }
  int slot = free_i >= 0 ? free_i : lru;
  if (free_i < 0) db_close(g_rh[slot].h);
  s_cpy(g_rh[slot].id, id, sizeof(g_rh[slot].id));
  g_rh[slot].h = h;
  g_rh[slot].used = ++g_tick;
  return h;
}

/* When the person last deleted this conversation (epoch seconds), else 0.
 * Nothing stamped at or before it is admitted again from a replay. */
static unsigned long long room_cleared(int h) {
  return (unsigned long long)db_int(
      h, "SELECT CAST(v AS INTEGER) AS n FROM meta WHERE k='cleared' LIMIT 1", 0, 0);
}

static int room_is_archived(const char *id) {
  pj_t p; pj_init(&p); pj_str(&p, id);
  return db_int(g_idx, "SELECT archived AS n FROM rooms WHERE id=? LIMIT 1", pj_done(&p), 0) == 1;
}

/* MAY THIS ROOM ASK FOR ATTENTION: the one answer, for a notice, for the
 * launcher's count and for how the row is drawn. What the person chose for
 * the room; where they chose nothing, what holds for the room it belongs to
 * (a folder is its group's traffic, 10.2; a topic the core filed under a
 * room; a Telegram group folded into the XPRS group stating it, 9.11.5);
 * and for a room that belongs to nothing, on everywhere but Global. */
static int notifies_at(const char *id, int depth);
/* The rule, for a room whose own switch [own] (-1: none) and filed-under
 * parent [up] are already in hand. */
static int notifies_from(const char *id, long long own, const char *filed, int depth) {
  if (own >= 0) return own == 1;
  if (depth < 6) {
    char up[48] = "", by[48] = "";
    if (filed) s_cpy(up, filed, sizeof(up));
    room_tree(id, by, sizeof(by));
    if (!by[0]) room_fold_into(id, by, sizeof(by));
    if (by[0]) s_cpy(up, by, sizeof(up));
    if (up[0] && !s_eq(up, id)) return notifies_at(up, depth + 1);
  }
  return !s_eq(id, GLOBAL);
}
static int notifies_at(const char *id, int depth) {
  /* One keyed read per level: the room's own switch and the parent the core
   * filed it under. Who a folder or a folded room belongs to is in memory. */
  char row[160] = "", up[48] = "";
  pj_t p; pj_init(&p); pj_str(&p, id);
  long long own = -1;
  if (db_query(g_idx, "SELECT COALESCE(notify,-1) AS n,parent FROM rooms WHERE id=? LIMIT 1",
               pj_done(&p), row, sizeof(row)) > 0 && row[0] == '[' && row[1] == '{') {
    own = jint(row, "n");
    jstr(row, "parent", up, sizeof(up));
  }
  return notifies_from(id, own, up, depth);
}
int room_notifies(const char *id) { return notifies_at(id, 0); }

/* ── time ─────────────────────────────────────────────────────────── */
static int g_tz_min, g_tz_known;
void fmt_time_at(char *b, unsigned long long e) {
  if (!g_tz_known) { g_tz_min = hal_time_utc_offset(); g_tz_known = 1; }
  long long secs = (long long)e + (long long)g_tz_min * 60;
  long long day = secs % 86400;
  if (day < 0) day += 86400;
  int hh = (int)(day / 3600), mm = (int)((day / 60) % 60);
  b[0] = (char)('0' + hh / 10); b[1] = (char)('0' + hh % 10); b[2] = ':';
  b[3] = (char)('0' + mm / 10); b[4] = (char)('0' + mm % 10); b[5] = 0;
}

/* The calendar day a message belongs to, local time, as YYYY-MM-DD.
 *
 * A time alone tells the reader nothing about WHEN: scrolling back through a
 * conversation, "09:41" could be this morning or a month ago. The host draws a
 * day separator wherever this changes between one message and the next, the
 * way every chat application does, and says "Today" or "Yesterday" itself --
 * that is a rendering decision, and the wapp's job is only to say which day a
 * message fell on. It is the wapp's because only the wapp knows the reader's
 * offset from UTC, and the same instant is two different days either side of
 * midnight.
 *
 * Days-to-civil is the usual shifted-era arithmetic (era = 400 years), which
 * needs no library and no table and is exact for every date this format can
 * carry. There is no libc here to ask.
 */
void fmt_date_at(char *b, unsigned long long e) {
  if (!g_tz_known) { g_tz_min = hal_time_utc_offset(); g_tz_known = 1; }
  long long secs = (long long)e + (long long)g_tz_min * 60;
  long long z = secs / 86400;
  if (secs % 86400 < 0) z -= 1;          /* floor, not truncate */
  z += 719468;                            /* shift the epoch to 0000-03-01 */
  long long era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned long long doe = (unsigned long long)(z - era * 146097);
  unsigned long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long long y = (long long)yoe + era * 400;
  unsigned long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned long long mp = (5 * doy + 2) / 153;
  unsigned long long d = doy - (153 * mp + 2) / 5 + 1;
  unsigned long long mo = mp + (mp < 10 ? 3 : -9);
  if (mo <= 2) y += 1;
  b[0] = (char)('0' + (int)((y / 1000) % 10));
  b[1] = (char)('0' + (int)((y / 100) % 10));
  b[2] = (char)('0' + (int)((y / 10) % 10));
  b[3] = (char)('0' + (int)(y % 10));
  b[4] = '-';
  b[5] = (char)('0' + (int)(mo / 10));
  b[6] = (char)('0' + (int)(mo % 10));
  b[7] = '-';
  b[8] = (char)('0' + (int)(d / 10));
  b[9] = (char)('0' + (int)(d % 10));
  b[10] = 0;
}

/* ── the view (ui.* out) ──────────────────────────────────────────── */
/* How a message came, as main.c names it and as a row keeps it. */
static int said_on_aprs(const char *via) {
  return via && via[0] == 'a' && via[1] == 'p' && via[2] == 'r' && via[3] == 's' &&
         (!via[4] || via[4] == '~');
}

static const char *via_label(const char *via) {
  if (!via || !via[0]) return "";
  if (s_eq(via, "ble"))     return "BLE";
  if (s_eq(via, "lan"))     return "LAN";
  if (s_eq(via, "espnow"))  return "ESP-NOW";
  if (s_eq(via, "lora"))    return "LoRa";
  if (s_eq(via, "wifi"))    return "WiFi";
  if (s_eq(via, "vhf"))     return "VHF";
  if (s_eq(via, "aprs"))    return "APRS";
  if (s_eq(via, "uhf"))     return "UHF";
  if (s_eq(via, "hf"))      return "HF";
  if (s_eq(via, "rns"))     return "Reticulum";
  if (s_eq(via, "custody")) return wtr("label.carried", "Carried");
  return via;
}

/* One row of the index as the host's list row. */
static void emit_upsert(const char *id, int bump, int select) {
  pj_t p; pj_init(&p); pj_str(&p, id);
  static char row[700];
  if (db_query(g_idx, "SELECT title,unread,plain,last_line,activity_ts,kids_ts,kids_line "
                      "FROM rooms WHERE id=? LIMIT 1",
               pj_done(&p), row, sizeof(row)) <= 0) return;
  char title[ROOM_TITLE_MAX], last[140], own[140];
  jstr(row, "title", title, sizeof(title));
  jstr(row, "last_line", last, sizeof(last));
  /* A conversation with folders reads, on the list, as its newest folder
   * does; its own line is said apart, for its "General" inside. */
  s_cpy(own, last, sizeof(own));
  int lifted = jint(row, "kids_ts") > jint(row, "activity_ts");
  if (lifted) jstr(row, "kids_line", last, sizeof(last));
  char m[1000] = "{\"type\":\"ui.convo.upsert\",\"id\":\"";
  jesc(m, sizeof(m), id);
  s_cat(m, "\",\"title\":\"", sizeof(m)); jesc(m, sizeof(m), title);
  s_cat(m, "\",\"subtitle\":\"", sizeof(m)); jesc(m, sizeof(m), last);
  s_cat(m, "\",\"icon\":\"", sizeof(m)); s_cat(m, room_icon(id), sizeof(m));
  s_cat(m, "\",\"unread\":", sizeof(m));
  { char nb[16]; u_lltoa((unsigned long long)jint(row, "unread"), nb); s_cat(m, nb, sizeof(m)); }
  s_cat(m, ",\"closed\":false,\"private\":", sizeof(m));
  /* A group is never sealed (6.3: no single key); a 1:1 is, unless marked.
   * A chat on another network (a bridge) cannot be sealed at all: no lock
   * to offer, and its words go as that network carries them. */
  int foreign = id[0] != '#' && xprs_network_name(id)[0];
  s_cat(m, (id[0] != '#' && !foreign && !jint(row, "plain")) ? "true" : "false", sizeof(m));
  if (foreign) s_cat(m, ",\"sealable\":false", sizeof(m));
  /* Stated on every row: the host draws the switch, draws the count of a
   * silent room grey, and drops a notification for it in both engines
   * (ConversationStore.mayNotifyFor). */
  s_cat(m, ",\"muted\":", sizeof(m));
  s_cat(m, room_notifies(id) ? "false" : "true", sizeof(m));
  /* The host offers moderation on other people's messages only where we have
   * the authority (10.4.1). Whether an act binds is judged per message. */
  if (g_open_mod && s_eq(id, g_open) && is_xgroup(id)) s_cat(m, ",\"mod\":true", sizeof(m));
  /* In Regional and Global the authority is to remove, not to correct
   * (10.10.3): said as such, so the host offers Delete alone. */
  else if (g_open_mod == 2 && s_eq(id, g_open) && (is_pubroom(id) || is_opengroup(id))) s_cat(m, ",\"mod\":\"remove\"", sizeof(m));
  /* A group closed to new posts takes none from a member (10.4.2): the host
   * shows a note where the message box was. */
  if (room_no_post(id)) s_cat(m, ",\"nopost\":true", sizeof(m));
  if (jint(row, "kids_ts") > 0) {
    s_cat(m, ",\"ownLine\":\"", sizeof(m)); jesc(m, sizeof(m), own);
    s_cat(m, "\",\"ownTs\":", sizeof(m));
    { char nb[24]; u_lltoa((unsigned long long)jint(row, "activity_ts"), nb); s_cat(m, nb, sizeof(m)); }
  }
  (void)lifted;
  if (bump) s_cat(m, ",\"bump\":true", sizeof(m));
  if (select) s_cat(m, ",\"select\":true", sizeof(m));
  s_cat(m, "}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

/* ── versions: correcting and withdrawing (XPRS.md 7.8, 10.4.1) ──────────
 *
 * `messages.body` is the ORIGINAL and never changes. Everything done to it
 * since is a row in `versions`, keyed on the packet that did it, and what a
 * person sees is WORKED OUT from the two each time, in `ts` order, so the order
 * the packets arrived in cannot change the answer:
 *
 *   - the author's edits and withdrawal count while nobody with authority has
 *     acted, and only from the original's own author;
 *   - a moderator's or the admin's act counts when its signer outranks the
 *     author AS THE AUTHOR WAS AT THAT MOMENT (hal_xprs_group_role_at), and
 *     from then on the author cannot overrule it, only an equal or higher
 *     authority can (10.4.1);
 *   - a withdrawal that stands destroys the text of every version, here as it
 *     is asked to be everywhere (7.8.2). */
typedef struct {
  char text[BODY_MAX + 1];
  char by[24];        /* who wrote the words shown, when it is a moderator */
  char rid[40];       /* the newest version's receipt id: its ticks are the bubble's */
  char status[16];
  int edited, deleted, enc, by_mod;
} room_view_t;

static char g_vq[32768];     /* the versions of one message */
static char g_ht[16384];     /* scratch for trimming a history */

void room_set_mod(int mod, int say) {
  if (g_open_mod == mod) return;
  g_open_mod = mod;
  /* [say]: the room is already on screen, so its row is restated. Before a
   * room is opened it is not: the open itself states the row, once. */
  if (say && g_open[0]) emit_upsert(g_open, 0, 0);
}

/* A callsign without its device suffix, upper-cased: one person's two devices
 * are one author (3.1). */
static void bare_up(const char *in, char *out, unsigned cap) {
  unsigned n = 0;
  for (; *in && *in != '-' && n + 1 < cap; in++)
    out[n++] = (*in >= 'a' && *in <= 'z') ? (char)(*in - 32) : *in;
  out[n] = 0;
}
static int same_station(const char *a, const char *b) {
  char x[24], y[24];
  bare_up(a, x, sizeof(x)); bare_up(b, y, sizeof(y));
  return x[0] && s_eq(x, y);
}

/* What [call] was in closed group [room] at [ts]: 0 none .. 4 admin. A room
 * that is not a closed group has no roles, so nobody outranks anybody. */
static int role_at(const char *room, const char *call, unsigned long long ts) {
  if (!is_xgroup(room)) return 0;
  return (int)hal_xprs_group_role_at(room + 1, s_len(room + 1), call, s_len(call),
                                     (uint32_t)ts);
}

static void hist_add(char *hist, unsigned cap, const char *text,
                     unsigned long long ts, const char *by, const char *role) {
  if (!hist) return;
  char t[8], d[12]; fmt_time_at(t, ts); fmt_date_at(d, ts);
  char cut[404]; s_cpy(cut, text, sizeof(cut));
  if (hist[0]) s_cat(hist, ",", cap);
  s_cat(hist, "{\"text\":\"", cap); jesc(hist, cap, cut);
  s_cat(hist, "\",\"time\":\"", cap); s_cat(hist, t, cap);
  s_cat(hist, "\",\"date\":\"", cap); s_cat(hist, d, cap);
  s_cat(hist, "\",\"by\":\"", cap); jesc(hist, cap, by);
  s_cat(hist, "\",\"role\":\"", cap); s_cat(hist, role, cap); s_cat(hist, "\"}", cap);
}

/* Work out what [mid] shows. Returns -1 when there is no such row, 1 when
 * something changed it, 0 when it reads as the original. [hist], when given,
 * receives the versions oldest first as JSON objects; a viewer who is not a
 * moderator or the admin is not shown what a moderator's edit replaced. */
/* [now] is [was] with a link's card after it (a blank line and a quote,
 * core xprs_card_line.dart) and nothing else changed: the author's words are
 * as they were, so nothing is said to be edited. */
static int only_carded(const char *was, const char *now) {
  static const char sep[] = "\xE2\x80\xA8\xE2\x80\xA8> ";
  while (*was && *was == *now) { was++; now++; }
  if (*was) return 0;
  for (unsigned i = 0; sep[i]; i++) if (now[i] != sep[i]) return 0;
  return 1;
}
static int room_resolve(int h, const char *room, const char *mid, room_view_t *v,
                        char *hist, unsigned hcap, int viewer_mod) {
  static char orow[2800];
  { pj_t p; pj_init(&p); pj_str(&p, mid);
    if (db_query(h, "SELECT sender,ts,body,enc,rid,status,deleted,orphan FROM messages WHERE mid=? LIMIT 1",
                 pj_done(&p), orow, sizeof(orow)) <= 0) return -1; }
  char author[24] = ""; jstr(orow, "sender", author, sizeof(author));
  /* A placeholder made from a correction (7.8.1) does not know when the
   * original was written, so nothing is "before" it. */
  int orphan = jint(orow, "orphan") ? 1 : 0;
  unsigned long long ots = orphan ? 0 : (unsigned long long)jint(orow, "ts");
  v->text[0] = 0; v->rid[0] = 0; v->status[0] = 0; v->by[0] = 0;
  jstr(orow, "body", v->text, sizeof(v->text));
  jstr(orow, "rid", v->rid, sizeof(v->rid));
  jstr(orow, "status", v->status, sizeof(v->status));
  v->enc = (int)jint(orow, "enc");
  v->edited = v->deleted = v->by_mod = 0;
  if (hist) hist[0] = 0;
  if (jint(orow, "deleted")) { v->deleted = 1; v->text[0] = 0; return 1; }
  if (!orphan) hist_add(hist, hcap, v->text, ots, author, "author");
  { pj_t p; pj_init(&p); pj_str(&p, mid);
    if (db_query(h, "SELECT vid,kind,sender,ts,body,enc,srole,rid,status FROM versions "
                    "WHERE root=? ORDER BY ts ASC, vid ASC LIMIT 60",
                 pj_done(&p), g_vq, sizeof(g_vq)) <= 0) return 0; }
  const char *cur = g_vq;
  static char vr[2400];
  int locked = 0, top = 0, have_mod = 0, carded_view = 0;
  unsigned mod_off = 0;
  while (next_object(&cur, vr, sizeof(vr))) {
    int kind = (int)jint(vr, "kind");
    char sender[24] = ""; jstr(vr, "sender", sender, sizeof(sender));
    unsigned long long ts = (unsigned long long)jint(vr, "ts");
    if (kind <= VER_WITHDRAW) {
      /* The author's own: after the original, from the same station, and not
       * once a moderator has acted. */
      if (locked || ts <= ots || !same_station(sender, author)) continue;
      if (kind == VER_WITHDRAW) { v->deleted = 1; break; }
      static char words[BODY_MAX + 1];
      s_cpy(words, v->text, sizeof(words));
      jstr(vr, "body", v->text, sizeof(v->text));
      int carded = only_carded(words, v->text);
      v->enc = (int)jint(vr, "enc");
      v->rid[0] = 0; v->status[0] = 0;
      jstr(vr, "rid", v->rid, sizeof(v->rid));
      jstr(vr, "status", v->status, sizeof(v->status));
      if (carded) carded_view = 1; else v->edited = 1;
      v->by[0] = 0; v->by_mod = 0;
      hist_add(hist, hcap, v->text, ts, sender, "author");
    } else {
      int sr = (int)jint(vr, "srole");
      /* Strictly above the author at that moment, and not below whoever has
       * already acted. */
      if (sr < top || sr <= role_at(room, author, ts)) continue;
      locked = 1; top = sr;
      if (kind == VER_MOD_REMOVE) { v->deleted = 1; break; }
      jstr(vr, "body", v->text, sizeof(v->text));
      v->enc = 0;
      s_cpy(v->by, sender, sizeof(v->by));
      v->edited = 1; v->by_mod = 1;
      if (hist && !have_mod) { mod_off = s_len(hist) + (hist[0] ? 1u : 0u); }
      have_mod = 1;
      hist_add(hist, hcap, v->text, ts, sender, sr >= 4 ? "admin" : "moderator");
    }
  }
  if (v->deleted) { v->text[0] = 0; v->edited = 0; }
  if (hist && have_mod && !viewer_mod) {
    s_cpy(g_ht, hist + mod_off, sizeof(g_ht));
    s_cpy(hist, "{\"note\":\"", hcap);
    jesc(hist, hcap, wtr("label.mod_removed", "Earlier versions were removed by a moderator"));
    s_cat(hist, "\"},", hcap);
    s_cat(hist, g_ht, hcap);
  }
  return (v->edited || v->deleted || carded_view) ? 1 : 0;
}

static int has_sub(const char *hay, const char *needle) {
  if (!needle[0]) return 0;
  for (; *hay; hay++) {
    const char *a = hay, *b = needle;
    while (*a && *b && *a == *b) { a++; b++; }
    if (!*b) return 1;
  }
  return 0;
}

/* The line under a room's name. In a conversation with one peer the room is
 * already named after them: their words stand alone, and the person's own
 * read "You: ...". A room of many keeps who said it. (A Telegram group's
 * words carry their author inside, put there by the bridge.) */
/* What a shared file is called in a one-line preview, by its extension:
 * the list shows "Photo", never the token the host draws a bubble from. */
static const char *file_word(const char *ref, unsigned n) {
  const char *dot = 0;
  for (unsigned i = 0; i < n; i++) if (ref[i] == '.') dot = ref + i + 1;
  char ext[8] = "";
  if (dot) {
    unsigned k = 0;
    while (dot + k < ref + n && k + 1 < sizeof(ext)) {
      char c = dot[k];
      ext[k++] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
    }
    ext[k] = 0;
  }
  static const char *const photo[] = {"jpg", "jpeg", "png", "gif", "webp", "heic", "bmp", 0};
  static const char *const video[] = {"mp4", "webm", "mov", "mkv", "m4v", "3gp", 0};
  static const char *const audio[] = {"ogg", "oga", "opus", "mp3", "m4a", "wav", "flac", "aac", 0};
  for (int i = 0; photo[i]; i++) if (s_eq(ext, photo[i])) return wtr("preview.photo", "Photo");
  for (int i = 0; video[i]; i++) if (s_eq(ext, video[i])) return wtr("preview.video", "Video");
  for (int i = 0; audio[i]; i++) if (s_eq(ext, audio[i])) return wtr("preview.audio", "Audio");
  return wtr("preview.file", "File");
}

/* [body] onto [out] with every `file:<ref>` token said as a word. */
static void preview_words(char *out, unsigned cap, const char *body) {
  unsigned o = 0;
  while (out[o]) o++;
  for (const char *b = body; *b && o + 1 < cap;) {
    int start = (b == body || b[-1] == ' ' || b[-1] == '\n');
    if (start && b[0] == 'f' && b[1] == 'i' && b[2] == 'l' && b[3] == 'e' && b[4] == ':') {
      const char *r = b + 5;
      unsigned n = 0;
      while (r[n] && r[n] != ' ' && r[n] != '\n') n++;
      out[o] = 0;
      s_cat(out, file_word(r, n), cap);
      while (out[o]) o++;
      b = r + n;
      continue;
    }
    out[o++] = *b++;
  }
  out[o < cap ? o : cap - 1] = 0;
}

static void preview_line(char *out, unsigned cap, const char *room,
                         const char *dir, const char *sender, const char *body) {
  out[0] = 0;
  if (room[0] != '#') {
    if (s_eq(dir, "out")) {
      s_cpy(out, wtr("preview.you", "You"), cap);
      s_cat(out, ": ", cap);
    }
  } else if (sender[0]) {
    s_cpy(out, sender, cap);
    s_cat(out, ": ", cap);
  }
  preview_words(out, cap, body);
}

/* The conversation list's preview line is built from the last message, so it
 * still carries the words that were just corrected or withdrawn. A withdrawn
 * message must leave them nowhere, so the line is rewritten (or emptied) when
 * it held them. Call BEFORE the text is destroyed: it reads the original. */
static void relast(int h, const char *room, const char *mid, const room_view_t *v) {
  static char orow[1300], irow[400];
  static char body[BODY_MAX + 1];
  char sender[24] = "", dir[8] = "", last[140] = "";
  { pj_t p; pj_init(&p); pj_str(&p, mid);
    if (db_query(h, "SELECT sender,dir,body FROM messages WHERE mid=? LIMIT 1", pj_done(&p), orow, sizeof(orow)) <= 0) return; }
  jstr(orow, "sender", sender, sizeof(sender)); jstr(orow, "dir", dir, sizeof(dir)); body[0] = 0; jstr(orow, "body", body, sizeof(body));
  { pj_t p; pj_init(&p); pj_str(&p, room);
    if (db_query(g_idx, "SELECT last_line FROM rooms WHERE id=? LIMIT 1", pj_done(&p), irow, sizeof(irow)) <= 0) return; }
  jstr(irow, "last_line", last, sizeof(last));
  /* The line held the words as of whichever version was newest when it was
   * written: the original, or a correction already made. Any of them counts. */
  char probe[48]; s_cpy(probe, body, sizeof(probe));
  int held = has_sub(last, probe);
  if (!held) {
    pj_t p; pj_init(&p); pj_str(&p, mid);
    if (db_query(h, "SELECT body FROM versions WHERE root=? ORDER BY ts DESC LIMIT 60", pj_done(&p), g_vq, sizeof(g_vq)) > 0) {
      const char *cur = g_vq; static char vr[1100];
      while (!held && next_object(&cur, vr, sizeof(vr))) {
        static char vb[BODY_MAX + 1]; vb[0] = 0; jstr(vr, "body", vb, sizeof(vb));
        s_cpy(probe, vb, sizeof(probe));
        held = has_sub(last, probe);
      }
    }
  }
  if (!held) return;
  char now[140] = "";
  if (!v->deleted) preview_line(now, sizeof(now), room, dir, sender, v->text);
  pj_t p; pj_init(&p); pj_str(&p, now); pj_str(&p, room);
  db_exec(g_idx, "UPDATE rooms SET last_line=? WHERE id=?", pj_done(&p));
  emit_upsert(room, 0, 0);
}

/* A withdrawal that stands: the text goes, from the row and from every
 * version, and only the fact that it was withdrawn is kept. */
static void destroy_text(int h, const char *mid) {
  pj_t p; pj_init(&p); pj_str(&p, mid);
  db_exec(h, "UPDATE messages SET body='', deleted=1 WHERE mid=?", pj_done(&p));
  pj_init(&p); pj_str(&p, mid);
  db_exec(h, "DELETE FROM versions WHERE root=? AND kind IN (0,2)", pj_done(&p));
}

static void emit_remove(const char *id, const char *key);

/* What an already-drawn bubble should now show. A withdrawn or removed
 * message shows nothing: its bubble is taken away, not replaced by a line
 * saying it was deleted (a room a moderator cleaned of spam was a column of
 * those lines, which told the reader nothing). */
static void emit_view(const char *room, const char *mid, const room_view_t *v) {
  if (v->deleted) { emit_remove(room, mid); return; }
  static char m[1500];
  s_cpy(m, "{\"type\":\"ui.convo.edit\",\"id\":\"", sizeof(m)); jesc(m, sizeof(m), room);
  s_cat(m, "\",\"mid\":\"", sizeof(m)); jesc(m, sizeof(m), mid);
  s_cat(m, "\",\"text\":\"", sizeof(m)); jesc(m, sizeof(m), v->text);
  s_cat(m, "\"", sizeof(m));
  if (v->edited) s_cat(m, ",\"edited\":true", sizeof(m));
  if (v->edited && v->by[0]) { s_cat(m, ",\"by\":\"", sizeof(m)); jesc(m, sizeof(m), v->by); s_cat(m, "\"", sizeof(m)); }
  if (v->deleted) s_cat(m, ",\"deleted\":true", sizeof(m));
  if (v->enc) s_cat(m, ",\"enc\":true", sizeof(m));
  /* Clear text is worth a mark only where sealing was possible. */
  else if (room[0] != '#' && !xprs_network_name(room)[0]) s_cat(m, ",\"plain\":true", sizeof(m));
  if (v->rid[0]) { s_cat(m, ",\"rid\":\"", sizeof(m)); jesc(m, sizeof(m), v->rid); s_cat(m, "\"", sizeof(m)); }
  if (v->status[0]) { s_cat(m, ",\"status\":\"", sizeof(m)); jesc(m, sizeof(m), v->status); s_cat(m, "\"", sizeof(m)); }
  s_cat(m, "}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

/* One message as a bubble. Always backfill:true -- the host stores and draws,
 * and nothing else: unread, order and activity are this unit's, stated on the
 * row's upsert. */
static void emit_msg(const char *id, const char *mid, const char *dir,
                     const char *sender, unsigned long long ts, const char *body,
                     const char *parent, const char *via, const char *path,
                     const char *auth,
                     int enc, const char *rid, const char *status, int sys,
                     int priv, int obf, const room_view_t *v) {
  /* A message that has been corrected or withdrawn is drawn as it stands now:
   * the words, the lock and the ticks of its newest version, and whether it
   * was edited and by whom. */
  if (v) {
    /* Withdrawn or removed: no bubble, and one the host still holds goes. */
    if (v->deleted) { emit_remove(id, mid); return; }
    body = v->text; enc = v->enc; rid = v->rid; status = v->status;
  }
  /* A reply marker is never drawn: a row an older build stored with it still
   * in the words is shown as the reply it was (room_admit keeps new ones out). */
  char t[8]; fmt_time_at(t, ts);
  char dstr[12]; fmt_date_at(dstr, ts);
  /* A body doubles under escaping in the worst case, and the old 640
   * silently truncated the JSON, which the host then refused. */
  static char m[MSG_JSON_MAX];
  s_cpy(m, "{\"type\":\"ui.convo.msg\",\"id\":\"", sizeof(m));
  jesc(m, sizeof(m), id);
  s_cat(m, "\",\"dir\":\"", sizeof(m)); s_cat(m, dir, sizeof(m));
  s_cat(m, "\",\"from\":\"", sizeof(m)); jesc(m, sizeof(m), sender);
  s_cat(m, "\",\"text\":\"", sizeof(m));
  /* Said on APRS: drawn in front of the words and never part of them, so a
   * reply or a copy of the packet does not carry it on. */
  if (said_on_aprs(via)) jesc(m, sizeof(m), "[APRS] ");
  jesc(m, sizeof(m), body);
  s_cat(m, "\",\"time\":\"", sizeof(m)); s_cat(m, t, sizeof(m));
  s_cat(m, "\",\"date\":\"", sizeof(m)); s_cat(m, dstr, sizeof(m));
  s_cat(m, "\",\"key\":\"", sizeof(m)); jesc(m, sizeof(m), mid);
  s_cat(m, "\",\"mid\":\"", sizeof(m)); jesc(m, sizeof(m), mid);
  s_cat(m, "\"", sizeof(m));
  if (parent && parent[0]) { s_cat(m, ",\"parent\":\"", sizeof(m)); jesc(m, sizeof(m), parent); s_cat(m, "\"", sizeof(m)); }
  /* How it got here. A message a station carried in (a relay chain on the
   * wire) says who handed it over, "via X3ABCD": the bearer alone read
   * "LAN" on a message from somebody far away that a station at home had
   * repeated, as if its author were on the home network. */
  { char lab[48] = "";
    const char *last = path && path[0] ? path : "";
    for (const char *c = last; *c; c += 1) if (*c == ',' && c[1]) last = c + 1;
    /* as stored: "~X3ABCD", or "aprs~X3ABCD" */
    if (!last[0] && via && via[0] == '~') last = via + 1;
    if (!last[0] && said_on_aprs(via) && via[4] == '~') last = via + 5;
    if (last[0] && !s_eq(dir, "out")) {
      s_cpy(lab, wtr("label.via", "via"), sizeof(lab));
      s_cat(lab, " ", sizeof(lab)); s_cat(lab, last, sizeof(lab));
    } else if (via && via[0]) s_cpy(lab, via_label(via), sizeof(lab));
    /* A bridged network's own bearer (`telegram`) is the network tag below
     * again: one tag, not the same word twice. */
    { const char *net = xprs_network_name(sender);
      if (lab[0] && net && net[0]) {
        int same = 1;
        for (int i = 0; same; i++) {
          char x = lab[i], y = net[i];
          if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
          if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
          if (x != y) same = 0;
          else if (!x) break;
        }
        if (same) lab[0] = 0;
      } }
    if (lab[0]) { s_cat(m, ",\"via\":\"", sizeof(m)); jesc(m, sizeof(m), lab); s_cat(m, "\"", sizeof(m)); } }
  /* The network a foreign sender belongs to (Meshtastic/MeshCore), so a
   * bubble can wear a tag beside the bearer -- most people do not know an
   * MT callsign is a Meshtastic node bridged in. "" for one of ours. */
  { const char *net = xprs_network_name(sender);
    if (net && net[0]) { s_cat(m, ",\"net\":\"", sizeof(m)); jesc(m, sizeof(m), net); s_cat(m, "\"", sizeof(m)); } }
  /* The section 13 relay path (`via:` on the wire): who carried it here. For
   * a bridged Meshtastic message this names the bridge (e.g. your own
   * station). Live only -- not stored, so a reload shows the bearer but not
   * the hops. Shown in the message info dialog. */
  if (path && path[0]) { s_cat(m, ",\"path\":\"", sizeof(m)); jesc(m, sizeof(m), path); s_cat(m, "\"", sizeof(m)); }
  if (auth && auth[0]) { s_cat(m, ",\"auth\":\"", sizeof(m)); jesc(m, sizeof(m), auth); s_cat(m, "\"", sizeof(m)); }
  if (rid && rid[0]) { s_cat(m, ",\"rid\":\"", sizeof(m)); jesc(m, sizeof(m), rid); s_cat(m, "\"", sizeof(m)); }
  if (status && status[0]) { s_cat(m, ",\"status\":\"", sizeof(m)); jesc(m, sizeof(m), status); s_cat(m, "\"", sizeof(m)); }
  if (enc) s_cat(m, ",\"enc\":true", sizeof(m));
  else if (id[0] != '#' && !sys && !xprs_network_name(id)[0]) s_cat(m, ",\"plain\":true", sizeof(m));
  if (priv) s_cat(m, ",\"private\":true", sizeof(m));
  if (obf) { s_cat(m, ",\"obfuscated\":true,\"tip\":\"", sizeof(m)); jesc(m, sizeof(m), wtr("label.tap_reveal", "Tap to reveal hidden text")); s_cat(m, "\"", sizeof(m)); }
  if (sys) s_cat(m, ",\"sys\":true", sizeof(m));
  if (v && v->edited) s_cat(m, ",\"edited\":true", sizeof(m));
  if (v && v->edited && v->by[0]) { s_cat(m, ",\"by\":\"", sizeof(m)); jesc(m, sizeof(m), v->by); s_cat(m, "\"", sizeof(m)); }
  if (v && v->deleted) s_cat(m, ",\"deleted\":true", sizeof(m));
  /* The sender's epoch, beside the clock-face time: the host places a bubble
   * that arrives out of order (an archive replays newest first) by it. */
  { char tsn[24]; u_itoa((unsigned)ts, tsn); s_cat(m, ",\"ts\":", sizeof(m)); s_cat(m, tsn, sizeof(m)); }
  s_cat(m, ",\"backfill\":true}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

/* Reveal a redacted message's text in place, for the OPEN room only (9.2.1).
 * Transient: the stored row keeps its bars, so the message re-locks on the next
 * open -- the reader always taps, only the passphrase persists. */
void room_reveal(const char *mid, const char *text) {
  if (!mid || !mid[0] || !g_open[0]) return;
  static char m[MSG_JSON_MAX];
  s_cpy(m, "{\"type\":\"ui.convo.reveal\",\"id\":\"", sizeof(m));
  jesc(m, sizeof(m), g_open);
  s_cat(m, "\",\"mid\":\"", sizeof(m)); jesc(m, sizeof(m), mid);
  s_cat(m, "\",\"text\":\"", sizeof(m)); jesc(m, sizeof(m), text ? text : "");
  s_cat(m, "\"}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

static void emit_react(const char *id, const char *mid, const char *who, int remove, int mine) {
  char m[260] = "{\"type\":\"ui.convo.react\",\"id\":\"";
  jesc(m, sizeof(m), id);
  s_cat(m, "\",\"mid\":\"", sizeof(m)); jesc(m, sizeof(m), mid);
  s_cat(m, "\",\"from\":\"", sizeof(m)); jesc(m, sizeof(m), who);
  s_cat(m, "\"", sizeof(m));
  if (remove) s_cat(m, ",\"remove\":true", sizeof(m));
  if (mine) s_cat(m, ",\"mine\":true", sizeof(m));
  s_cat(m, "}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

static void emit_remove(const char *id, const char *key) {
  char m[200] = "{\"type\":\"ui.convo.remove\",\"id\":\"";
  jesc(m, sizeof(m), id);
  if (key && key[0]) { s_cat(m, "\",\"key\":\"", sizeof(m)); jesc(m, sizeof(m), key); }
  s_cat(m, "\"}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

/* The launcher badge: the unread of the rooms that may ask for attention
 * (room_notifies). Only rooms holding unread are read, never the index. */
static void unread_publish(void) {
  /* Runs at every message kept and every room opened, so it is ONE read: the
   * unread rooms with their own switch and parent. A room with no switch of
   * its own answers as the room it belongs to; twenty folders of one group
   * ask about that group once (the answer is kept for this pass). */
  long long n = 0;
  static char rows[32768];   /* 200 rows of two ids, a count and a switch, at their longest */
  if (g_idx >= 0 &&
      db_query(g_idx, "SELECT id,unread,COALESCE(notify,-1) AS n,parent FROM rooms "
                      "WHERE unread>0 AND closed=0 AND archived=0 LIMIT 200",
               0, rows, sizeof(rows)) > 0) {
    const char *cur = rows; char row[200];
    static char seen[8][48]; int said[8]; int k = 0;
    while (next_object(&cur, row, sizeof(row))) {
      char id[48], filed[48] = "", up[48] = "";
      jstr(row, "id", id, sizeof(id));
      if (!g_local_on && s_eq(id, LOCAL)) continue;
      long long own = jint(row, "n");
      int yes;
      if (own >= 0) yes = own == 1;
      else {
        jstr(row, "parent", filed, sizeof(filed));
        room_tree(id, up, sizeof(up));
        if (!up[0]) room_fold_into(id, up, sizeof(up));
        if (!up[0]) s_cpy(up, filed, sizeof(up));
        if (!up[0] || s_eq(up, id)) yes = !s_eq(id, GLOBAL);
        else {
          int at = -1;
          for (int i = 0; i < k; i++) if (s_eq(seen[i], up)) at = i;
          if (at < 0) {
            yes = notifies_at(up, 1);
            if (k < 8) { s_cpy(seen[k], up, sizeof(seen[0])); said[k] = yes; k++; }
          } else yes = said[at];
        }
      }
      /* A silent room does not pull attention app-wide; its count still
       * shows on its own row. */
      if (yes) n += jint(row, "unread");
    }
  }
  char m[96] = "{\"type\":\"unread\",\"intent\":\"chat\",\"count\":";
  char nb[24]; u_lltoa((unsigned long long)n, nb);
  s_cat(m, nb, sizeof(m)); s_cat(m, "}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

/* A closed group's words from before its room was made here (ten minutes'
 * grace): somebody let into a group gets its history, and forty old posts
 * are not forty notices (Embaixada, 2026-12-23). They count as unread. */
static int before_the_room(const char *room, unsigned long long ts) {
  if (room[0] != '#' || room[1] != 'X' || room[2] != '5') return 0;
  pj_t p; pj_init(&p); pj_str(&p, room);
  long long born = db_int(g_idx, "SELECT born AS n FROM rooms WHERE id=? LIMIT 1", pj_done(&p), 0);
  return born > 0 && (long long)ts + 600 < born;
}
/* What a notice calls a room: its name, or its id while it has none. */
static void room_shown(const char *room, char *out, unsigned osz) {
  char row[ROOM_TITLE_MAX + 40];
  out[0] = 0;
  pj_t p; pj_init(&p); pj_str(&p, room);
  if (db_query(g_idx, "SELECT title FROM rooms WHERE id=? LIMIT 1", pj_done(&p), row, sizeof(row)) > 0)
    jstr(row, "title", out, osz);
  if (!out[0]) s_cpy(out, room, osz);
}
/* A person cannot see this message: the app is in the background or they
 * are in another room. The host dedups on the tag across restarts, so the
 * room and the id are the tag. */
/* [late]: the words were said long before they got here, so the tap lands
 * on them rather than at the foot of the room (view.open "msg:<mid>",
 * room_jump_to). */
static void notify_msg(const char *room, const char *from, const char *body, const char *mid,
                       int late, int named) {
  char m[800] = "{\"type\":\"notify\",\"level\":\"info\",\"title\":\"";
  char shown[ROOM_TITLE_MAX]; room_shown(room, shown, sizeof(shown));
  if (named) {
    /* "X1ABC mentioned you in #LISBOA": being named is why it is here. */
    jesc(m, sizeof(m), from); s_cat(m, " ", sizeof(m));
    jesc(m, sizeof(m), wtr("notify.mentioned", "mentioned you"));
    if (room[0] == '#') { s_cat(m, " ", sizeof(m)); jesc(m, sizeof(m), wtr("notify.in", "in")); s_cat(m, " ", sizeof(m)); jesc(m, sizeof(m), shown); }
  } else {
    jesc(m, sizeof(m), room[0] == '#' ? shown : from);
  }
  s_cat(m, "\",\"body\":\"", sizeof(m));
  if (room[0] == '#') { jesc(m, sizeof(m), from); s_cat(m, ": ", sizeof(m)); }
  { char short_body[160]; s_cpy(short_body, body, sizeof(short_body)); jesc(m, sizeof(m), short_body); }
  s_cat(m, "\",\"convo\":\"", sizeof(m)); jesc(m, sizeof(m), room);
  s_cat(m, "\",\"tag\":\"chat:", sizeof(m)); jesc(m, sizeof(m), room);
  s_cat(m, ":", sizeof(m)); jesc(m, sizeof(m), mid);
  if (late) { s_cat(m, "\",\"view\":\"msg:", sizeof(m)); jesc(m, sizeof(m), mid); }
  /* Who said it: the host names them as people know them and shows their
   * picture (a bridged chat's number means nothing to anybody). */
  if (from && from[0]) { s_cat(m, "\",\"from\":\"", sizeof(m)); jesc(m, sizeof(m), from); }
  /* For the person, not the room's traffic: the host lets it through a
   * room silenced on its side too (ConversationStore.mayNotifyFor). */
  s_cat(m, named ? "\",\"personal\":true}" : "\"}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

void room_rail(void) {
  static char rail[16384];
  s_cpy(rail, "{\"type\":\"ui.rooms.set\",\"field\":\"rooms\",\"rooms\":[", sizeof(rail));
  /* The rail is stated whole and the host replaces what it shows with it, so
   * it is stated only from a read that worked. An index that did not open, or
   * a read that failed, sent an empty list here: Local, Regional, Global and
   * every chat gone from the screen until the next start. What is on screen
   * stays instead, and the next change states the rail again. */
  if (g_idx < 0) return;
  int n = db_query(g_idx, "SELECT id,title,CASE WHEN kids_ts>activity_ts THEN kids_ts ELSE activity_ts END AS activity_ts,parent FROM rooms WHERE closed=0 AND archived=0 "
                          "ORDER BY activity_ts DESC, id LIMIT 64", 0, g_q, sizeof(g_q));
  if (n < 0) { log1("[chat] rail: the index did not answer, the rail stays as drawn"); return; }
  char lg[900] = "[chat] rail:";
  int first = 1;
  g_top[0] = 0;
  if (n > 0) {
    const char *cur = g_q; char row[400];
    while (next_object(&cur, row, sizeof(row))) {
      char id[48], title[ROOM_TITLE_MAX];
      jstr(row, "id", id, sizeof(id));
      jstr(row, "title", title, sizeof(title));
      if (!g_local_on && s_eq(id, LOCAL)) continue;
      if (room_folded(id)) continue;
      if (!first) s_cat(rail, ",", sizeof(rail));
      if (first) s_cpy(g_top, id, sizeof(g_top));
      first = 0;
      s_cat(rail, "{\"id\":\"", sizeof(rail)); jesc(rail, sizeof(rail), id);
      s_cat(rail, "\",\"name\":\"", sizeof(rail)); jesc(rail, sizeof(rail), title);
      /* A folder is drawn under its group (10.2); the host orders the tree. */
      char up[32]; int depth = room_tree(id, up, sizeof(up));
      /* A folder the core named (`in`, a Telegram topic): read with the
       * row, not asked again per room. */
      if (!up[0]) { jstr(row, "parent", up, sizeof(up)); if (up[0]) depth = 1; }
      if (up[0]) {
        s_cat(rail, "\",\"parent\":\"", sizeof(rail)); jesc(rail, sizeof(rail), up);
      }
      s_cat(rail, "\",\"depth\":", sizeof(rail));
      { char nb[8]; u_itoa((unsigned)depth, nb); s_cat(rail, nb, sizeof(rail)); }
      /* Where a folder may be added below it (10.2): the host's "New folder". */
      if (room_may_nest(id)) s_cat(rail, ",\"nest\":true", sizeof(rail));
      /* A group, open or closed, can be passed on as a link: the host's
       * "Share link". Not the rooms by range (Local, Regional, Global),
       * which are no group, and not a person. */
      if (room_shares(id)) s_cat(rail, ",\"share\":true", sizeof(rail));
      /* Whether this room has a page of its own (members, name, picture):
       * stated either way, so the host offers "Group info" only where it
       * opens something. */
      s_cat(rail, room_has_page(id) ? ",\"page\":true" : ",\"page\":false", sizeof(rail));
      s_cat(rail, ",\"seen\":", sizeof(rail));
      { char nb[24]; u_lltoa((unsigned long long)jint(row, "activity_ts"), nb); s_cat(rail, nb, sizeof(rail)); }
      s_cat(rail, "}", sizeof(rail));
      s_cat(lg, " ", sizeof(lg)); s_cat(lg, id, sizeof(lg));
    }
  }
  /* The archived conversations are one row at the top of the host's list,
   * so it needs how many there are and how many of them hold unread. */
  /* One query for both figures: the rail is redrawn on arrivals. */
  { char row[96]; long long a = 0, u = 0;
    if (db_query(g_idx, "SELECT count(*) AS a, COALESCE(SUM(unread>0),0) AS u "
                        "FROM rooms WHERE closed=0 AND archived=1", 0, row, sizeof(row)) > 0) {
      a = jint(row, "a"); u = jint(row, "u");
    }
    char nb[24];
    s_cat(rail, "],\"archived\":", sizeof(rail));
    u_lltoa((unsigned long long)a, nb); s_cat(rail, nb, sizeof(rail));
    s_cat(rail, ",\"archived_unread\":", sizeof(rail));
    u_lltoa((unsigned long long)u, nb); s_cat(rail, nb, sizeof(rail)); }
  s_cat(rail, "}", sizeof(rail));
  hal_msg_send(rail, s_len(rail));
  /* Once per redraw, and a redraw is a set change, not a message. */
  log1(lg);
}

/* Search finds the person's own conversations first: the heard-stations
 * table forgets a station after the hour, and "x1me" has to find the X1MEZA
 * chat whether or not X1MEZA is in earshot. Archived ones too, as the
 * archive is still theirs. Groups and one-to-one chats are two sections so the
 * Search panel's tabs can tell them apart (a section's "tab" is its filter). */
static int search_like(const char *q, char *like, unsigned cap, int keep_space) {
  unsigned j = 0;
  if (cap < 4) return 0;
  like[j++] = '%';
  for (unsigned i = 0; q[i] && j < cap - 2; i++) {
    char c = q[i];
    if (c == '%' || c == '_' || (c == ' ' && !keep_space)) continue;
    like[j++] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
  }
  if (j == 1) return 0;
  like[j++] = '%'; like[j] = 0;
  return 1;
}

void room_search_section(const char *q, char *out, unsigned cap) {
  out[0] = 0;
  char like[32];
  if (!search_like(q, like, sizeof(like), 0)) return;
  pj_t p; pj_init(&p); pj_str(&p, like); pj_str(&p, like);
  /* The query is matched without its spaces, so the title is too: "bridge
   * test" finds "XPRS bridge test", and a name written with underscores
   * (a group nick, XPRS_bridge_test) the same way. */
  int n = db_query(g_idx, "SELECT id,title FROM rooms WHERE closed=0 "
                          "AND (upper(id) LIKE ? OR "
                          "replace(replace(upper(title),' ',''),'_','') LIKE ?) "
                          "ORDER BY activity_ts DESC LIMIT 24", pj_done(&p), g_q, sizeof(g_q));
  if (n <= 0) return;
  /* Section titles are words a person reads; the `tab` values are the raw
   * labels of the screen's `tabs` list, which the host matches byte for byte,
   * so they stay as written in home.ui.json. */
  const char *head[2] = { wtr("label.groups", "Groups"), wtr("label.chats", "Chats") };
  static const char *tab[2] = { "Groups", "People" };
  for (int pass = 0; pass < 2; pass++) {
    const char *cur = g_q; char row[400]; int any = 0;
    while (next_object(&cur, row, sizeof(row))) {
      char id[48], title[ROOM_TITLE_MAX];
      jstr(row, "id", id, sizeof(id));
      jstr(row, "title", title, sizeof(title));
      if (!id[0] || (!g_local_on && s_eq(id, LOCAL))) continue;
      if (room_folded(id)) continue;
      if ((id[0] == '#') != (pass == 0)) continue;
      if (!any) {
        if (out[0]) s_cat(out, ",", cap);
        s_cat(out, "{\"title\":\"", cap); s_cat(out, head[pass], cap);
        s_cat(out, "\",\"tab\":\"", cap); s_cat(out, tab[pass], cap);
        s_cat(out, "\",\"items\":[", cap);
      } else s_cat(out, ",", cap);
      any = 1;
      s_cat(out, "{\"id\":\"go:", cap); jesc(out, cap, id);
      s_cat(out, "\",\"title\":\"", cap); jesc(out, cap, title[0] ? title : id);
      s_cat(out, "\",\"subtitle\":\"", cap); jesc(out, cap, wtr("label.open_chat", "Open this chat")); s_cat(out, "\"", cap);
      if (id[0] == '#') s_cat(out, ",\"icon\":\"tag\"", cap);
      s_cat(out, "}", cap);
    }
    if (any) s_cat(out, "]}", cap);
  }
}

/* Messages that contain [q], newest conversations first, a few per room. Each
 * conversation is its own file, so this opens them one by one through the
 * same handle cache the rooms use. Blocked senders and messages the person
 * hid stay out, as they do in the room. Three letters at least: fewer match
 * everything. A tap opens the conversation.
 *
 * Only the ROOM_H_MAX most recent conversations are read. Each one is a file
 * the host opens (and, over the handle cache, closes again) on the UI isolate:
 * reading more than the cache holds reopens files on every keystroke and the
 * page stops answering. A search over all history wants its own index. */
#define MSG_HITS_MAX 24
void room_search_messages(const char *q, char *out, unsigned cap) {
  out[0] = 0;
  if (!q[0] || !q[1] || !q[2] || g_idx < 0) return;
  char like[48];
  if (!search_like(q, like, sizeof(like), 1)) return;
  static char rid[ROOM_H_MAX][48], rtitle[ROOM_H_MAX][ROOM_TITLE_MAX];
  int rooms = 0;
  { int n = db_query(g_idx, "SELECT id,title FROM rooms WHERE closed=0 "
                            "ORDER BY activity_ts DESC LIMIT 8", 0, g_q, sizeof(g_q));
    if (n <= 0) return;
    const char *cur = g_q; char row[400];
    while (rooms < ROOM_H_MAX && next_object(&cur, row, sizeof(row))) {
      jstr(row, "id", rid[rooms], sizeof(rid[0]));
      jstr(row, "title", rtitle[rooms], sizeof(rtitle[0]));
      if (!rid[rooms][0] || (!g_local_on && s_eq(rid[rooms], LOCAL))) continue;
      rooms++;
    }
  }
  int hits = 0;
  for (int r = 0; r < rooms && hits < MSG_HITS_MAX; r++) {
    int h = room_handle(rid[r]);
    if (h < 0) continue;
    pj_t p; pj_init(&p); pj_str(&p, like);
    int n = db_query(h, "SELECT mid,sender,substr(body,1,120) AS body FROM messages "
                        "WHERE sys=0 AND upper(body) LIKE ? ORDER BY ts DESC LIMIT 3",
                     pj_done(&p), g_q, sizeof(g_q));
    if (n <= 0) continue;
    const char *cur = g_q; char row[400];
    while (hits < MSG_HITS_MAX && next_object(&cur, row, sizeof(row))) {
      char mid[48], sender[16], body[130];
      jstr(row, "mid", mid, sizeof(mid));
      jstr(row, "sender", sender, sizeof(sender));
      jstr(row, "body", body, sizeof(body));
      if (!body[0] || s_pre(body, "((")) continue;
      if (sender[0] && is_blocked(sender)) continue;
      { pj_t hp; pj_init(&hp); pj_str(&hp, mid);
        if (db_int(g_idx, "SELECT 1 AS n FROM hidden WHERE mid=? LIMIT 1", pj_done(&hp), 0) == 1) continue; }
      if (!hits) s_cpy(out, "{\"title\":\"Messages\",\"tab\":\"Messages\",\"items\":[", cap);
      else s_cat(out, ",", cap);
      hits++;
      s_cat(out, "{\"id\":\"go:", cap); jesc(out, cap, rid[r]);
      s_cat(out, "\",\"title\":\"", cap); jesc(out, cap, body);
      s_cat(out, "\",\"subtitle\":\"", cap);
      if (sender[0]) { jesc(out, cap, sender); s_cat(out, " in ", cap); }
      jesc(out, cap, rtitle[r][0] ? rtitle[r] : rid[r]);
      s_cat(out, "\",\"icon\":\"chat\"}", cap);
    }
  }
  if (hits) s_cat(out, "]}", cap);
}

void blocked_publish(void) {
  char m[1200] = "{\"type\":\"ui.convo.blocked\",\"from\":[";
  int n = db_query(g_idx, "SELECT call FROM blocked LIMIT 64", 0, g_q, sizeof(g_q));
  /* Stated whole: a read that failed states nothing. */
  if (n < 0) return;
  int first = 1;
  if (n > 0) {
    const char *cur = g_q; char row[64];
    while (next_object(&cur, row, sizeof(row))) {
      char c[16]; jstr(row, "call", c, sizeof(c));
      if (!first) s_cat(m, ",", sizeof(m));
      first = 0;
      s_cat(m, "\"", sizeof(m)); jesc(m, sizeof(m), c); s_cat(m, "\"", sizeof(m));
    }
  }
  s_cat(m, "]}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

void room_hydrate(void) {
  if (g_idx < 0) return;
  room_rail();
  int n = db_query(g_idx, "SELECT id FROM rooms WHERE closed=0 AND archived=0 "
                          "ORDER BY activity_ts DESC LIMIT 64",
                   0, g_q, sizeof(g_q));
  if (n > 0) {
    /* emit_upsert queries the index too, so walk a copy of the id list. */
    static char ids[64][48]; int k = 0;
    const char *cur = g_q; char row[120];
    while (k < 64 && next_object(&cur, row, sizeof(row))) jstr(row, "id", ids[k++], 48);
    for (int i = 0; i < k; i++) emit_upsert(ids[i], 0, 0);
  }
  blocked_publish();
  mutes_publish();
  unread_publish();
}

void room_set_local_enabled(int on) {
  g_local_on = on ? 1 : 0;
  if (g_idx < 0) return;
  room_rail();
  unread_publish();
}

/* ── the index ────────────────────────────────────────────────────── */
int room_known(const char *id) {
  pj_t p; pj_init(&p); pj_str(&p, id);
  return db_int(g_idx, "SELECT 1 AS n FROM rooms WHERE id=? LIMIT 1", pj_done(&p), 0) == 1;
}

int room_ensure(const char *id, const char *title) {
  if (g_idx < 0 || !room_renderable(id)) return -1;
  char file[160];
  if (!room_file(id, file, sizeof(file))) return -1;
  pj_t p; pj_init(&p); pj_str(&p, id); pj_str(&p, file);
  pj_str(&p, (title && title[0]) ? title : id);
  pj_int(&p, (long long)hal_time_epoch());
  if (db_exec(g_idx, "INSERT OR IGNORE INTO rooms(id,file,title,born) VALUES(?,?,?,?)", pj_done(&p)) != 0)
    return -1;
  return db_int(g_idx, "SELECT changes() AS n", 0, 0) > 0 ? 1 : 0;
}

/* A folder the core filed under a conversation (a Telegram topic under its
 * group): the group's row says when the newest word inside it was said, and
 * what, as a messenger lists a group with topics. Redrawn on a change only. */
static void lift_parent(const char *id) {
  if (g_idx < 0) return;
  static char row[400];
  pj_t p; pj_init(&p); pj_str(&p, id);
  if (db_query(g_idx, "SELECT parent,activity_ts,last_line FROM rooms WHERE id=? LIMIT 1", pj_done(&p), row, sizeof(row)) <= 0) return;
  char up[32] = "", last[140] = "";
  jstr(row, "parent", up, sizeof(up));
  if (!up[0]) return;
  jstr(row, "last_line", last, sizeof(last));
  long long at = (long long)jint(row, "activity_ts");
  pj_init(&p); pj_int(&p, at); pj_str(&p, last); pj_str(&p, up); pj_int(&p, at);
  if (db_exec(g_idx, "UPDATE rooms SET kids_ts=?, kids_line=?, closed=0 WHERE id=? AND kids_ts<?", pj_done(&p)) != 0) return;
  if (db_int(g_idx, "SELECT changes() AS n", 0, 0) > 0) emit_upsert(up, 0, 0);
}

void room_set_parent(const char *id, const char *parent) {
  if (g_idx < 0 || !parent || !parent[0] || s_eq(id, parent)) return;
  room_ensure(parent, parent);
  room_ensure(id, id);
  pj_t p; pj_init(&p); pj_str(&p, parent); pj_str(&p, id); pj_str(&p, parent);
  if (db_exec(g_idx, "UPDATE rooms SET parent=? WHERE id=? AND parent IS NOT ?", pj_done(&p)) != 0) return;
  if (db_int(g_idx, "SELECT changes() AS n", 0, 0) > 0) room_rail();
}

void room_set_title(const char *id, const char *title) {
  if (!title || !title[0] || !room_known(id)) return;
  /* Called on every group refresh, so the rail is redrawn only when the
   * title actually changed. */
  pj_t p; pj_init(&p); pj_str(&p, title); pj_str(&p, id); pj_str(&p, title);
  if (db_exec(g_idx, "UPDATE rooms SET title=? WHERE id=? AND title IS NOT ?", pj_done(&p)) != 0) return;
  if (db_int(g_idx, "SELECT changes() AS n", 0, 0) <= 0) return;
  emit_upsert(id, 0, 0);
  room_rail();
}

/* The line under a room's name when it has no words of its own yet: an
 * invitation says so, rather than looking like a group already joined. An
 * empty [line] clears it. Redrawn only on a change. */
/* [line] off the row of [id], when that is what it says. */
void room_unhint(const char *id, const char *line) {
  pj_t p; pj_init(&p); pj_str(&p, id); pj_str(&p, line);
  if (db_int(g_idx, "SELECT 1 AS n FROM rooms WHERE id=? AND last_line=? LIMIT 1", pj_done(&p), 0) == 1)
    room_set_hint(id, "");
}
void room_set_hint(const char *id, const char *line) {
  if (!room_known(id)) return;
  const char *l = line ? line : "";
  pj_t p; pj_init(&p); pj_str(&p, l); pj_str(&p, id); pj_str(&p, l);
  if (db_exec(g_idx, "UPDATE rooms SET last_line=? WHERE id=? AND last_line IS NOT ?", pj_done(&p)) != 0) return;
  if (db_int(g_idx, "SELECT changes() AS n", 0, 0) <= 0) return;
  emit_upsert(id, 0, 0);
}

/* A room that just became ours (a group made, an invitation arriving, one
 * accepted) has no message yet, so its activity is 0 and the rail would sort
 * it under every old chat, where a new user never looks. Stamp it with now:
 * it is the newest thing that happened. Never lowers a later stamp. */
void room_bump(const char *id) {
  if (!room_known(id)) return;
  long long now = (long long)hal_time_epoch();
  pj_t p; pj_init(&p); pj_int(&p, now); pj_str(&p, id); pj_int(&p, now);
  db_exec(g_idx, "UPDATE rooms SET activity_ts=? WHERE id=? AND activity_ts<?", pj_done(&p));
}

/* Something in [id] waits for this person's answer (a request to join,
 * 10.3): counted as unread like a message, so the room is badged on the
 * rail and in the launcher, not only noted inside it. Not in the open room,
 * where it is already in front of them. */
void room_unread_add(const char *id) {
  if (!room_known(id) || s_eq(g_open, id)) return;
  pj_t p; pj_init(&p); pj_int(&p, (long long)hal_time_epoch()); pj_str(&p, id);
  db_exec(g_idx, "UPDATE rooms SET activity_ts=?, closed=0, unread=unread+1 WHERE id=?", pj_done(&p));
  emit_upsert(id, 1, 0);
  room_rail();
  unread_publish();
}

/* The same for a group room made before this stamp existed: it still has
 * activity 0 and no message. Once stamped it is never touched again. */
void room_bump_idle(const char *id) {
  if (!room_known(id)) return;
  pj_t p; pj_init(&p); pj_int(&p, (long long)hal_time_epoch()); pj_str(&p, id);
  db_exec(g_idx, "UPDATE rooms SET activity_ts=? WHERE id=? AND activity_ts=0", pj_done(&p));
  if (db_int(g_idx, "SELECT changes() AS n", 0, 0) > 0) room_rail();
}

/* Whose words a gateway carried in is worked out as they are handed over (the
 * XPRS person who states that account), and that can turn out wrong or change:
 * a statement withdrawn left "X1V7L6" on the messages of another person for
 * good (2026-12-23). Handed over again, the name follows, on the message, on
 * the gateway's own corrections of it (judged by the same author, 7.8.1) and
 * under the room's name. A signed message has the author it has. */
static void reauthor(int h, const room_msg_t *m) {
  if (!m->sender || !m->sender[0] || !m->auth || !s_pre(m->auth, "carried:")) return;
  static char row[2 * BODY_MAX + 200], body[BODY_MAX + 1];
  char was[24] = "", auth[32] = "", dir[8] = "";
  pj_t p; pj_init(&p); pj_str(&p, m->mid);
  if (db_query(h, "SELECT sender,auth,dir FROM messages WHERE mid=? LIMIT 1", pj_done(&p), row, sizeof(row)) <= 0) return;
  jstr(row, "sender", was, sizeof(was)); jstr(row, "auth", auth, sizeof(auth)); jstr(row, "dir", dir, sizeof(dir));
  if (!was[0] || s_eq(was, m->sender) || !s_pre(auth, "carried:")) return;
  pj_init(&p); pj_str(&p, m->sender); pj_str(&p, m->mid);
  db_exec(h, "UPDATE messages SET sender=? WHERE mid=?", pj_done(&p));
  pj_init(&p); pj_str(&p, m->sender); pj_str(&p, m->mid); pj_str(&p, was);
  db_exec(h, "UPDATE versions SET sender=? WHERE root=? AND sender=?", pj_done(&p));
  if (db_query(h, "SELECT mid,body FROM messages WHERE sys=0 ORDER BY ts DESC, seq DESC LIMIT 1", 0, row, sizeof(row)) <= 0) return;
  char top[24] = "", last[128] = "";
  jstr(row, "mid", top, sizeof(top));
  if (!s_eq(top, m->mid)) return;
  jstr(row, "body", body, sizeof(body));
  preview_line(last, sizeof(last), m->room, dir, m->sender, body);
  pj_init(&p); pj_str(&p, last); pj_str(&p, m->room);
  db_exec(g_idx, "UPDATE rooms SET last_line=? WHERE id=?", pj_done(&p));
}

/* ── THE DOOR ─────────────────────────────────────────────────────── */
int room_admit(const room_msg_t *m0) {
  if (!m0->room || !m0->mid || !m0->mid[0] || !m0->body) return 0;
  const room_msg_t *m = m0;
  if (!room_renderable(m->room)) return 0;
  int in = s_eq(m->dir, "in");
  if (in && !m->sys && is_blocked(m->sender)) return 0;
  if (g_idx < 0) {
    if (!g_said_nodb) { g_said_nodb = 1; log1("[chat] no index database -- nothing can be shown"); }
    return -1;
  }
  { pj_t p; pj_init(&p); pj_str(&p, m->mid);
    if (db_int(g_idx, "SELECT 1 AS n FROM hidden WHERE mid=? LIMIT 1", pj_done(&p), 0) == 1) return 0; }
  int h = room_handle(m->room);
  if (h < 0) {
    if (!g_said_nodb) { g_said_nodb = 1; log1("[chat] a room database would not open -- message dropped"); }
    return -1;
  }
  /* Deleted by the person: a refill must not bring back what they removed. */
  if (m->replay && m->ts && m->ts <= room_cleared(h)) return 0;
  /* Said again in full already (room_replace): this copy is the old one. */
  { pj_t p; pj_init(&p); pj_str(&p, m->mid);
    if (db_int(h, "SELECT 1 AS n FROM replaced WHERE mid=? LIMIT 1", pj_done(&p), 0) == 1) return 0; }
  /* "Have I seen this" is the primary key. A second copy off another bearer,
   * our own post echoed off the air, a refill re-reading last week: one row. */
  /* A placeholder made from a correction that arrived first (7.8.1) is filled
   * in with the real original now. The corrections already held are judged
   * again against it: one from somebody else's hand stops counting. */
  { pj_t p; pj_init(&p); pj_str(&p, m->mid);
    if (db_int(h, "SELECT orphan AS n FROM messages WHERE mid=? LIMIT 1", pj_done(&p), 0) == 1) {
      pj_t q; pj_init(&q);
      pj_str(&q, m->dir); pj_str(&q, m->sender ? m->sender : "");
      pj_int(&q, (long long)(m->ts ? m->ts : hal_time_epoch()));
      pj_str(&q, m->body); pj_str(&q, m->parent ? m->parent : "");
      pj_str(&q, m->via ? m->via : ""); pj_str(&q, m->auth ? m->auth : "");
      pj_int(&q, m->enc ? 1 : 0); pj_str(&q, m->rid ? m->rid : ""); pj_str(&q, m->status ? m->status : "");
      pj_int(&q, m->obf ? 1 : 0); pj_str(&q, m->mid);
      db_exec(h, "UPDATE messages SET dir=?,sender=?,ts=?,body=?,parent=?,via=?,auth=?,enc=?,rid=?,status=?,obf=?,orphan=0 WHERE mid=?",
              pj_done(&q));
      room_view_t v;
      if (room_resolve(h, m->room, m->mid, &v, 0, 0, 0) >= 0) {
        if (v.deleted) destroy_text(h, m->mid);
        emit_view(m->room, m->mid, &v);
      }
      return 1;
    } }
  { pj_t p; pj_init(&p); pj_str(&p, m->mid);
    if (db_int(h, "SELECT 1 AS n FROM messages WHERE mid=? LIMIT 1", pj_done(&p), 0) == 1) {
      reauthor(h, m);
      /* Already stored -- typically by the OTHER engine. Two engines each drain
       * their own copy of the inbound stream: the headless one commonly WINS the
       * insert (and its ui.convo.* is read by nobody), while the page engine,
       * which draws the open thread and holds g_open, gets here as a dup and USED
       * TO return without drawing anything -- so a message that arrived while you
       * were looking at the conversation did not appear until the view was next
       * refreshed. If this dup is a live inbound for the room ON SCREEN, the page
       * engine paints the bubble now and flushes the read receipt it is owed. */
      if (s_eq(m->dir, "in") && !m->replay && m->room[0] != '#' &&
          s_eq(m->room, g_open)) {
        emit_msg(m->room, m->mid, m->dir, m->sender ? m->sender : "",
                 m->ts ? m->ts : hal_time_epoch(), m->body,
                 m->parent ? m->parent : "", m->via ? m->via : "",
                 m->path ? m->path : "",
                 m->auth ? m->auth : "", m->enc, m->rid ? m->rid : "",
                 m->status ? m->status : "", m->sys, 0, m->obf, 0);
        /* The row is already stored (read_sent=0), so flushing acks it now --
         * the page engine is the one that knows it is being read on screen. */
        room_flush_reads(h);
      }
      /* The same message stored cut short: before every buffer was sized for
       * the longest message, a long one read from the archive was stored at
       * 399 bytes. A copy whose words are longer and begin with the stored
       * ones completes the row, and the bubble is drawn again whole. */
      { static char was[BODY_MAX + 1]; was[0] = 0;
        pj_t q; pj_init(&q); pj_str(&q, m->mid);
        int got = db_query(h, "SELECT body FROM messages WHERE mid=? LIMIT 1", pj_done(&q), g_q, sizeof(g_q));
        if (got > 0) { const char *c = g_q; static char row[ROW_MAX];
          if (next_object(&c, row, sizeof(row))) jstr(row, "body", was, sizeof(was)); }
        unsigned wl = s_len(was), nl = s_len(m->body);
        unsigned same = 0; while (same < wl && m->body[same] == was[same]) same++;
        if (wl && nl > wl && same == wl) {
          pj_t u; pj_init(&u); pj_str(&u, m->body); pj_str(&u, m->mid);
          db_exec(h, "UPDATE messages SET body=? WHERE mid=?", pj_done(&u));
          room_view_t v;
          if (room_resolve(h, m->room, m->mid, &v, 0, 0, 0) >= 0) emit_view(m->room, m->mid, &v);
        } }
      return 0;
    } }

  char body[BODY_MAX + 1]; s_cpy(body, m->body, sizeof(body));
  unsigned long long ts = m->ts ? m->ts : hal_time_epoch();
  const char *sender = m->sender ? m->sender : "";
  const char *parent = m->parent ? m->parent : "";
  const char *via = m->via ? m->via : "";
  /* Carried in by a station: what is kept is who handed it over ("~X3ABCD"),
   * so the bubble says the same after a reload as when it arrived. */
  char handed[24] = "";
  /* Heard on an amateur radio frequency and brought in by a gateway: kept
   * with it ("aprs~X3ABCD"), because the callsign alone does not say so. */
  int aprs = s_eq(via, "aprs");
  if (m->path && m->path[0] && !s_eq(m->dir, "out")) {
    const char *last = m->path;
    for (const char *c = last; *c; c += 1) if (*c == ',' && c[1]) last = c + 1;
    s_cpy(handed, aprs ? "aprs~" : "~", sizeof(handed));
    s_cat(handed, last, sizeof(handed));
    via = handed;
  }
  const char *auth = m->auth ? m->auth : "";
  const char *rid = m->rid ? m->rid : "";
  const char *status = m->status ? m->status : "";
  /* ARRIVING now is not being SAID now. There is no server here: a station
   * that kept words for days, a Reticulum path that opened late, hands them
   * over long after they were said, and the room draws them where they were
   * said, far up the history. They are news all the same -- counted, rung,
   * the room lifted -- but the line under the room's name stays with the
   * message at its foot, or the list names words the open room does not show
   * there (the Global chat said "X1LQ5E: Hi out there", five days up). Instead
   * the room keeps a MARK on it, and the view offers a jump to it until it has
   * been on screen (room_marks_emit, room_seen). Read before the INSERT, so
   * the newest is somebody else's. */
  int late = 0;
  if (!m->replay && !m->sys && in) {
    long long newest = db_int(h, "SELECT ts AS n FROM messages ORDER BY ts DESC LIMIT 1", 0, 0);
    if (newest > 0 && (long long)ts < newest) late = 1;
  }
  { pj_t p; pj_init(&p);
    pj_str(&p, m->mid); pj_str(&p, m->dir); pj_str(&p, sender); pj_int(&p, (long long)ts);
    pj_str(&p, body); pj_str(&p, parent); pj_str(&p, via); pj_str(&p, auth);
    pj_int(&p, m->enc ? 1 : 0); pj_str(&p, rid); pj_str(&p, status); pj_int(&p, m->sys ? 1 : 0);
    pj_int(&p, m->obf ? 1 : 0);
    if (db_exec(h, "INSERT INTO messages(mid,dir,sender,ts,body,parent,via,auth,enc,rid,status,sys,obf)"
                   " VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)", pj_done(&p)) != 0) return -1; }

  /* Corrections or a withdrawal that arrived BEFORE this original (7.8.1): the
   * row is born already corrected, or already gone. */
  room_view_t view; int viewed = 0;
  { pj_t p; pj_init(&p); pj_str(&p, m->mid);
    int held = db_int(h, "SELECT COUNT(*) AS n FROM versions WHERE root=?", pj_done(&p), 0);
    if (held > 0) {
      pj_init(&p); pj_int(&p, held); pj_str(&p, m->mid);
      db_exec(h, "UPDATE messages SET nver=? WHERE mid=?", pj_done(&p));
      if (room_resolve(h, m->room, m->mid, &view, 0, 0, 0) >= 0) {
        viewed = 1;
        if (view.deleted) destroy_text(h, m->mid);
      }
    } }
  int created = room_ensure(m->room, m->title);
  if (late) {
    pj_t p; pj_init(&p); pj_str(&p, m->mid); pj_int(&p, (long long)ts);
    db_exec(h, "INSERT OR IGNORE INTO marks(mid,kind,ts) VALUES(?,'late',?)", pj_done(&p));
  }
  int count = (!m->replay && in && !m->sys && !s_eq(m->room, g_open)) ? 1 : 0;
  if (m->replay) {
    pj_t p; pj_init(&p); pj_str(&p, m->room);
    db_exec(g_idx, "UPDATE rooms SET closed=0 WHERE id=?", pj_done(&p));
    /* The newest word of the room, even fetched late (a conversation's
     * history brought in when it was opened): the line under its name,
     * and its place on the rail by when it was said -- never later than a
     * live arrival already put it, nor than now. A conversation with one
     * peer only: a public room's refill keeps its place. */
    if (!m->sys && m->room[0] != '#') {
      long long top = db_int(h, "SELECT ts AS n FROM messages ORDER BY ts DESC LIMIT 1", 0, 0);
      long long now = (long long)hal_time_epoch();
      long long at = (long long)ts < now ? (long long)ts : now;
      if ((long long)ts >= top) {
        char last[128] = "";
        preview_line(last, sizeof(last), m->room, m->dir, sender, body);
        pj_init(&p); pj_str(&p, last); pj_int(&p, at);
        pj_str(&p, m->room); pj_int(&p, at);
        db_exec(g_idx, "UPDATE rooms SET last_line=?, activity_ts=? WHERE id=? AND activity_ts<=?",
                pj_done(&p));
      }
    }
  } else if (late) {
    /* News, but not the newest: counted and lifted, the line stays. */
    pj_t p; pj_init(&p); pj_int(&p, (long long)hal_time_epoch()); pj_int(&p, count); pj_str(&p, m->room);
    db_exec(g_idx, "UPDATE rooms SET activity_ts=?, closed=0, unread=unread+? WHERE id=?", pj_done(&p));
  } else {
    char last[128] = "";
    if (!m->sys) preview_line(last, sizeof(last), m->room, m->dir, sender, body);
    pj_t p; pj_init(&p);
    pj_int(&p, (long long)hal_time_epoch());
    /* One value per placeholder: a system line has no last_line slot. zx
     * refuses a statement with spare parameters, as the host does. */
    if (!m->sys) pj_str(&p, last);
    pj_int(&p, count); pj_str(&p, m->room);
    db_exec(g_idx, m->sys
        ? "UPDATE rooms SET activity_ts=?, closed=0, unread=unread+? WHERE id=?"
        : "UPDATE rooms SET activity_ts=?, last_line=?, closed=0, unread=unread+? WHERE id=?",
        pj_done(&p));
  }

  /* The row first, then the bubble: the host drops a bubble for a row it
   * holds as closed, and the row says closed:false. */
  emit_upsert(m->room, !m->replay, 0);
  if (!m->sys) lift_parent(m->room);
  emit_msg(m->room, m->mid, m->dir, sender, ts, body, parent, via,
           m->path ? m->path : "", auth,
           m->enc, rid, status, m->sys, 0, m->obf, viewed ? &view : 0);
  /* Hearts that arrived before the words they name: a member catching up is
   * replayed newest first, so a like can land ahead of its message. They are
   * already stored; draw them on the bubble now. */
  { pj_t p; pj_init(&p); pj_str(&p, m->mid);
    static char rq[1200];
    if (db_query(h, "SELECT who FROM reactions WHERE mid=? LIMIT 40", pj_done(&p), rq, sizeof(rq)) > 0) {
      const char *cur = rq; char r[64];
      while (next_object(&cur, r, sizeof(r))) {
        char who[24] = ""; jstr(r, "who", who, sizeof(who));
        if (who[0]) emit_react(m->room, m->mid, who, 0, s_eq(who, g_self));
      }
    } }
  if (late && s_eq(m->room, g_open)) room_marks_emit(m->room);
  if (!m->replay) {
    if (created > 0 || !s_eq(g_top, m->room)) room_rail();
    /* Not for an archived conversation: archiving is how a person says "do
     * not bother me with this one". */
    /* Named in it (XPRS.md 7.5.2): told in any room, a silenced or archived
     * one too -- a room is silenced for its traffic, and a mention is not
     * traffic -- unless the person muted whoever named them. */
    int named = in && !m->sys && mentions_me(body) && !mention_muted(sender);
    if (in && !m->sys &&
        (named || (!room_is_archived(m->room) && room_notifies(m->room) &&
                   !before_the_room(m->room, (unsigned long long)ts))))
      notify_msg(m->room, sender, body, m->mid, late, named);
    unread_publish();
    /* A live 1:1 we just heard owes its sender an s:read once a person opens
     * this room (XPRS.md 13.7). Recorded here, in the room's own database, so
     * the receipt survives the engine that opens the room being a different
     * one from the engine that stored this. The core applies 13.7.1's
     * exclusions when we ask, so queuing one that turns out not to qualify
     * costs nothing. Replays (archive refill) are not live arrivals and are
     * skipped, so reopening an old thread does not re-ack it. */
    /* Read RIGHT NOW if this is the conversation on screen: a reply that lands
     * while you are looking at the thread is read the instant it arrives, so its
     * s:read must fire now, not only when the thread is next opened. The row was
     * stored with read_sent=0 (the column default), and room_flush_reads acks
     * every inbound row still at 0 -- so nothing needs queuing here. */
    if (in && !m->sys && m->room[0] != '#' && s_eq(m->room, g_open)) {
      room_flush_reads(h);
    }
  } else if (created > 0) {
    room_rail();
  }
  return 1;
}

/* ── correcting and withdrawing: the doors (XPRS.md 7.8, 10.4.1) ───── */

/* Keep one version of [root] and redraw it. [kind] is VER_*; [sender] is who
 * made it (the author, or the moderator); [srole] is a moderator's rank, 3 mod
 * or 4 admin, and 0 for the author's own. Whether it COUNTS is not decided
 * here but each time the message is drawn, in room_resolve, so a version that
 * arrives before its original, or out of order, lands the same way.
 *
 * 1 = new and kept, 0 = already held, -1 = nothing could be done. */
/* Whether the gateway [path] starts with (its `via:`) may say message [mid]
 * of [room] again corrected: the message is held here and came in from
 * another network, and the gateway runs the group (its admin, or a
 * moderator, at [ts]). [from] then becomes the name the message is kept
 * under: the gateway vouches for its author, who may be shown by their XPRS
 * callsign since. 0 no, 1 yes, 2 yes and the message is not here yet. */
int room_carried_by(const char *room, const char *mid, const char *path,
                    unsigned long long ts, char *from, unsigned cap) {
  int h = room_handle(room);
  if (h < 0 || !path[0] || !mid[0]) return 0;
  char gw[16]; unsigned i = 0;
  while (path[i] && path[i] != ',' && i + 1 < sizeof(gw)) { gw[i] = path[i]; i++; }
  gw[i] = 0;
  if (role_at(room, gw, ts) < 3) return 0;
  static char row[400];
  pj_t p; pj_init(&p); pj_str(&p, mid);
  /* Not here yet (its page comes after): kept until it is, shown as nothing. */
  if (db_query(h, "SELECT sender,auth FROM messages WHERE mid=? LIMIT 1", pj_done(&p), row, sizeof(row)) <= 0) return 0;
  if (row[0] == '[' && row[1] == ']') return 2;
  char auth[32] = "", who[24] = "";
  jstr(row, "auth", auth, sizeof(auth)); jstr(row, "sender", who, sizeof(who));
  static const char c[] = "carried:";
  for (i = 0; c[i]; i++) if (auth[i] != c[i]) return 0;
  if (!who[0]) return 0;
  s_cpy(from, who, cap);
  return 1;
}
int room_version_add(const char *room, const char *root, const char *vid, int kind,
                     const char *sender, unsigned long long ts, const char *body,
                     int enc, const char *rid, const char *status, int srole) {
  if (!room_renderable(room) || !root || !root[0] || !vid || !vid[0]) return -1;
  if (g_idx < 0) return -1;
  int h = room_handle(room);
  if (h < 0) return -1;
  int exists;
  { pj_t p; pj_init(&p); pj_str(&p, root);
    exists = db_int(h, "SELECT 1 AS n FROM messages WHERE mid=? LIMIT 1", pj_done(&p), 0) == 1; }
  int made = 0;
  if (!exists && kind == VER_EDIT && srole != VER_WAITS) {
    /* A correction for something we never heard (7.8.1): shown as what it is,
     * a correction of a message this station does not hold, and replaced by
     * the original if that arrives (room_admit). Only an edit has anything to
     * show; a withdrawal or a moderator's act waits in `versions`. */
    pj_t p; pj_init(&p);
    pj_str(&p, root); pj_str(&p, "in"); pj_str(&p, sender);
    pj_int(&p, (long long)(ts ? ts : hal_time_epoch())); pj_str(&p, body);
    pj_int(&p, enc ? 1 : 0);
    if (db_exec(h, "INSERT INTO messages(mid,dir,sender,ts,body,enc,orphan) VALUES(?,?,?,?,?,?,1)",
                pj_done(&p)) == 0) {
      room_ensure(room, 0);
      exists = 1; made = 1;
    }
  }
  { pj_t p; pj_init(&p);
    pj_str(&p, vid); pj_str(&p, root); pj_int(&p, kind); pj_str(&p, sender);
    pj_int(&p, (long long)(ts ? ts : hal_time_epoch())); pj_str(&p, body ? body : "");
    pj_int(&p, enc ? 1 : 0); pj_int(&p, srole == VER_WAITS ? 0 : srole); pj_str(&p, rid ? rid : ""); pj_str(&p, status ? status : "");
    if (db_exec(h, "INSERT OR IGNORE INTO versions(vid,root,kind,sender,ts,body,enc,srole,rid,status)"
                   " VALUES(?,?,?,?,?,?,?,?,?,?)", pj_done(&p)) != 0) return -1; }
  if (db_int(h, "SELECT changes() AS n", 0, 0) <= 0) return 0;
  if (!exists) return 1;
  { pj_t p; pj_init(&p); pj_str(&p, root);
    db_exec(h, "UPDATE messages SET nver=nver+1 WHERE mid=?", pj_done(&p)); }
  room_view_t v;
  if (room_resolve(h, room, root, &v, 0, 0, 0) < 0) return 1;
  relast(h, room, root, &v);
  if (v.deleted) destroy_text(h, root);
  /* The host holds the bubbles of every room, not only the open one, so the
   * change is said whichever room is on screen. */
  if (made) {
    /* The bubble does not exist yet: draw it, then it can be corrected. */
    emit_upsert(room, 0, 0);
    emit_msg(room, root, "in", sender, ts ? ts : hal_time_epoch(), body, "", "", "", "", enc,
             "", "", 0, 0, 0, &v);
  } else {
    emit_view(room, root, &v);
  }
  return 1;
}

/* The message [mid] in [room], when it is ours to correct or withdraw:
 * 1 and its identifier's sender copied to [sender], else 0. */
int room_message_sender(const char *room, const char *mid, char *sender, unsigned cap) {
  int h = room_handle(room);
  if (h < 0) return 0;
  static char row[400];
  pj_t p; pj_init(&p); pj_str(&p, mid);
  if (db_query(h, "SELECT sender,deleted FROM messages WHERE mid=? LIMIT 1", pj_done(&p), row, sizeof(row)) <= 0)
    return 0;
  if (jint(row, "deleted")) return 0;
  jstr(row, "sender", sender, cap);
  return 1;
}

/* Pull the moderators' acts of closed group [room] from the core and fold in
 * the ones that concern messages held here (10.4.1). Idempotent: an act already
 * kept is skipped, and one the core no longer reports (the admin voided the
 * moderator) is dropped, so the version it replaced comes back into view. A
 * removal cannot come back: its text is already gone. */
void room_moderation_sync(const char *room) {
  int og = is_opengroup(room);
  int pub = is_pubroom(room) || og;
  if ((!is_xgroup(room) && !pub) || !room_known(room)) return;
  int h = room_handle(room);
  if (h < 0) return;
  static char buf[20000];
  /* The public rooms' acts are the core's verdict too (a listed key, at the
   * act's own date); they are removals only and nobody voids them. */
  /* The public rooms are "*"; an open group and a closed one go by name. */
  int n = (pub && !og) ? (int)hal_xprs_group_moderation("*", 1, buf, sizeof(buf) - 1)
                       : (int)hal_xprs_group_moderation(room + 1, s_len(room + 1), buf, sizeof(buf) - 1);
  if (n < 0 || n >= (int)sizeof(buf)) return;
  buf[n] = 0;
  static char seen[64][12]; int nseen = 0, over = 0;
  const char *cur = buf; static char row[1800];
  while (next_object(&cur, row, sizeof(row))) {
    char id[12] = "", kind[10] = "", target[12] = "", signer[24] = "", srole[10] = "";
    static char text[BODY_MAX + 1];
    jstr(row, "id", id, sizeof(id)); jstr(row, "kind", kind, sizeof(kind));
    jstr(row, "target", target, sizeof(target)); jstr(row, "signer", signer, sizeof(signer));
    jstr(row, "srole", srole, sizeof(srole)); text[0] = 0; jstr(row, "text", text, sizeof(text));
    unsigned long long ts = (unsigned long long)jint(row, "ts");
    if (!id[0] || !target[0]) continue;
    if (nseen < 64) s_cpy(seen[nseen++], id, sizeof(seen[0])); else over = 1;
    int exists;
    { pj_t p; pj_init(&p); pj_str(&p, target);
      exists = db_int(h, "SELECT 1 AS n FROM messages WHERE mid=? LIMIT 1", pj_done(&p), 0) == 1; }
    if (!exists) continue;
    room_version_add(room, target, id, s_eq(kind, "edit") ? VER_MOD_EDIT : VER_MOD_REMOVE,
                     signer, ts, text, 0, "", "", s_eq(srole, "admin") ? 4 : 3);
  }
  if (over || pub) return;   /* too many to tell what is missing: keep what we have */
  /* What we kept that the core no longer reports was voided. */
  static char held[8192];
  if (db_query(h, "SELECT vid,root FROM versions WHERE kind>=2", 0, held, sizeof(held)) <= 0) return;
  const char *hc = held; static char hr[200];
  while (next_object(&hc, hr, sizeof(hr))) {
    char vid[12] = "", root[12] = "";
    jstr(hr, "vid", vid, sizeof(vid)); jstr(hr, "root", root, sizeof(root));
    int found = 0;
    for (int i = 0; i < nseen; i++) if (s_eq(seen[i], vid)) { found = 1; break; }
    if (found || !vid[0]) continue;
    { pj_t p; pj_init(&p); pj_str(&p, vid);
      db_exec(h, "DELETE FROM versions WHERE vid=?", pj_done(&p)); }
    { pj_t p; pj_init(&p); pj_str(&p, root);
      db_exec(h, "UPDATE messages SET nver=nver-1 WHERE mid=? AND nver>0", pj_done(&p)); }
    room_view_t v;
    if (room_resolve(h, room, root, &v, 0, 0, 0) >= 0) emit_view(room, root, &v);
  }
}

/* The versions of [mid], oldest first, for the Info dialog: the original and
 * every correction that counts, who made each and when (7.8.1). A viewer who is
 * not a moderator or the admin of the group is told that earlier versions were
 * removed by a moderator rather than shown them (10.4.1). */
void room_history(const char *room, const char *mid) {
  int h = room_handle(room);
  if (h < 0) return;
  static char hist[14000];
  room_view_t v;
  if (room_resolve(h, room, mid, &v, hist, sizeof(hist), g_open_mod) < 0) return;
  static char m[15000];
  s_cpy(m, "{\"type\":\"ui.convo.history\",\"id\":\"", sizeof(m)); jesc(m, sizeof(m), room);
  s_cat(m, "\",\"mid\":\"", sizeof(m)); jesc(m, sizeof(m), mid);
  s_cat(m, "\",\"versions\":[", sizeof(m)); s_cat(m, hist, sizeof(m));
  s_cat(m, "]}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

/* The columns a bubble is drawn from (emit_stored). */
#define ROW_COLS "mid,dir,sender,ts,body,parent,via,auth,enc,rid,status,sys,obf,nver,deleted"
static void emit_stored(const char *id, int h, const char *row);

/* A message that waited in the core's outbox for its recipient's key went at
 * last, or the person sent it in the open instead: the bubble moves from the
 * held id to the identifier it is known by now, so a receipt naming that id
 * finds it. [enc] is whether it went sealed. 1 moved, 0 no such message. */
int room_rekey(const char *held, const char *mid, int enc) {
  if (!held[0] || !mid[0] || s_eq(held, mid)) return 0;
  char row[160], room[48] = "";
  { pj_t p; pj_init(&p); pj_str(&p, held);
    if (db_query(g_idx, "SELECT room FROM tx WHERE rid=? LIMIT 1", pj_done(&p), row, sizeof(row)) > 0)
      jstr(row, "room", room, sizeof(room)); }
  if (!room[0]) return 0;
  int h = room_handle(room);
  if (h < 0) return 0;
  { pj_t p; pj_init(&p); pj_str(&p, mid); pj_str(&p, mid); pj_int(&p, enc ? 1 : 0); pj_str(&p, held);
    if (db_exec(h, "UPDATE messages SET mid=?, rid=?, status='sent', enc=? WHERE mid=?", pj_done(&p)) != 0)
      return 0; }
  { pj_t p; pj_init(&p); pj_str(&p, mid); pj_str(&p, room);
    db_exec(g_idx, "INSERT OR REPLACE INTO tx(rid,room) VALUES(?,?)", pj_done(&p)); }
  { pj_t p; pj_init(&p); pj_str(&p, held);
    db_exec(g_idx, "DELETE FROM tx WHERE rid=?", pj_done(&p)); }
  if (s_eq(room, g_open)) {
    emit_remove(room, held);
    static char one[1600];
    pj_t p; pj_init(&p); pj_str(&p, mid);
    if (db_query(h, "SELECT " ROW_COLS " FROM messages WHERE mid=? LIMIT 1", pj_done(&p),
                 one, sizeof(one)) > 0) {
      const char *cur = one; static char obj[1500];
      if (next_object(&cur, obj, sizeof(obj))) emit_stored(room, h, obj);
    }
  }
  return 1;
}

/* The newest message said again (room_replace): the list's line, and the
 * group's line when this room is a folder under it, say it as it is now. */
static void relast_replaced(int h, const char *room, const char *mid, const char *body) {
  static char row[600];
  if (db_query(h, "SELECT mid,sender,dir FROM messages WHERE sys=0 ORDER BY ts DESC LIMIT 1",
               0, row, sizeof(row)) <= 0) return;
  char top[24] = "", sender[24] = "", dir[8] = "";
  jstr(row, "mid", top, sizeof(top));
  if (!s_eq(top, mid)) return;
  jstr(row, "sender", sender, sizeof(sender)); jstr(row, "dir", dir, sizeof(dir));
  char was[140] = "", up[32] = "", now[140] = "";
  { pj_t p; pj_init(&p); pj_str(&p, room);
    if (db_query(g_idx, "SELECT parent,last_line FROM rooms WHERE id=? LIMIT 1", pj_done(&p), row, sizeof(row)) <= 0) return; }
  jstr(row, "last_line", was, sizeof(was)); jstr(row, "parent", up, sizeof(up));
  preview_line(now, sizeof(now), room, dir, sender, body);
  if (s_eq(was, now)) return;
  { pj_t p; pj_init(&p); pj_str(&p, now); pj_str(&p, room);
    db_exec(g_idx, "UPDATE rooms SET last_line=? WHERE id=?", pj_done(&p)); }
  emit_upsert(room, 0, 0);
  if (!up[0]) return;
  { pj_t p; pj_init(&p); pj_str(&p, now); pj_str(&p, up); pj_str(&p, was);
    db_exec(g_idx, "UPDATE rooms SET kids_line=? WHERE id=? AND kids_line=?", pj_done(&p)); }
  if (db_int(g_idx, "SELECT changes() AS n", 0, 0) > 0) emit_upsert(up, 0, 0);
}

int room_replace(const char *room, const char *old, const char *mid, const char *body) {
  if (!room || !old[0] || !mid[0] || s_eq(old, mid)) return 0;
  int h = room_handle(room);
  if (h < 0) return 0;
  /* Noted whether or not the old copy is here: it may still come (read back
   * from what the core keeps), and must not stand beside the new one then. */
  { pj_t p; pj_init(&p); pj_str(&p, old); pj_str(&p, mid);
    db_exec(h, "INSERT OR REPLACE INTO replaced(mid,new_mid) VALUES(?,?)", pj_done(&p)); }
  { pj_t p; pj_init(&p); pj_str(&p, old);
    if (db_int(h, "SELECT 1 AS n FROM messages WHERE mid=? LIMIT 1", pj_done(&p), 0) != 1) return 0; }
  { pj_t p; pj_init(&p); pj_str(&p, mid);
    if (db_int(h, "SELECT 1 AS n FROM messages WHERE mid=? LIMIT 1", pj_done(&p), 0) == 1) {
      /* Both are here already: the old one goes. */
      pj_t q; pj_init(&q); pj_str(&q, old);
      db_exec(h, "DELETE FROM messages WHERE mid=?", pj_done(&q));
      if (s_eq(room, g_open)) emit_remove(room, old);
      return 1;
    } }
  { pj_t p; pj_init(&p); pj_str(&p, mid); pj_str(&p, body); pj_str(&p, old);
    if (db_exec(h, "UPDATE messages SET mid=?, body=? WHERE mid=?", pj_done(&p)) != 0) return 0; }
  relast_replaced(h, room, mid, body);
  if (s_eq(room, g_open)) {
    emit_remove(room, old);
    static char one[1600];
    pj_t p; pj_init(&p); pj_str(&p, mid);
    if (db_query(h, "SELECT " ROW_COLS " FROM messages WHERE mid=? LIMIT 1", pj_done(&p),
                 one, sizeof(one)) > 0) {
      const char *cur = one; static char obj[1500];
      if (next_object(&cur, obj, sizeof(obj))) emit_stored(room, h, obj);
    }
  }
  return 1;
}

/* Our messages in [room] still waiting for a key, oldest first, as rows
 * {mid,body} written into [out]. The number of bytes, or <= 0 for none. */
int room_held(const char *room, char *out, unsigned cap) {
  int h = room_handle(room);
  if (h < 0) return 0;
  return db_query(h, "SELECT mid,body FROM messages WHERE dir='out' AND status='key' "
                     "ORDER BY seq ASC LIMIT 8", 0, out, cap);
}

/* One stored message of [room] with its versions, for the Info page:
 * {"row":{...},"versions":[...]} written into [out]. 0 when there is none. */
int room_info(const char *room, const char *mid, char *out, unsigned cap) {
  int h = room_handle(room);
  if (h < 0) return 0;
  static char rowbuf[2000];
  pj_t p; pj_init(&p); pj_str(&p, mid);
  if (db_query(h, "SELECT mid,dir,sender,ts,body,parent,via,auth,enc,rid,status,sys,obf,nver,deleted,seq "
                  "FROM messages WHERE mid=? LIMIT 1", pj_done(&p), rowbuf, sizeof(rowbuf)) <= 0) return 0;
  const char *cur = rowbuf; static char obj[1900];
  if (!next_object(&cur, obj, sizeof(obj))) return 0;
  static char hist[9000]; hist[0] = 0;
  room_view_t v;
  if (jint(obj, "nver") > 0 || jint(obj, "deleted"))
    room_resolve(h, room, mid, &v, hist, sizeof(hist), g_open_mod);
  s_cpy(out, "{\"row\":", cap); s_cat(out, obj, cap);
  s_cat(out, ",\"versions\":[", cap); s_cat(out, hist, cap); s_cat(out, "]}", cap);
  return 1;
}

/* ── opening ──────────────────────────────────────────────────────── */

/* One stored row of room [id] (selected with ROW_COLS) as a bubble, drawn as
 * it stands now. */
static void emit_stored(const char *id, int h, const char *row) {
  char mid[40], dir[8], sender[24], parent[40], via[16], auth[32], rid[40], status[16];
  static char body[BODY_MAX + 1];
  jstr(row, "mid", mid, sizeof(mid)); jstr(row, "dir", dir, sizeof(dir));
  jstr(row, "sender", sender, sizeof(sender)); jstr(row, "body", body, sizeof(body));
  jstr(row, "parent", parent, sizeof(parent)); jstr(row, "via", via, sizeof(via));
  jstr(row, "auth", auth, sizeof(auth)); jstr(row, "rid", rid, sizeof(rid));
  jstr(row, "status", status, sizeof(status));
  /* Drawn as it stands: a message with corrections is resolved, one without
   * costs nothing, and a withdrawn one is a place saying so. */
  room_view_t view; int viewed = 0;
  if (jint(row, "nver") > 0 || jint(row, "deleted")) {
    if (room_resolve(h, id, mid, &view, 0, 0, 0) >= 0) viewed = 1;
  }
  emit_msg(id, mid, dir, sender, (unsigned long long)jint(row, "ts"), body, parent, via,
           "", auth, (int)jint(row, "enc"), rid, status, (int)jint(row, "sys"), 0,
           (int)jint(row, "obf"), viewed ? &view : 0);
}

/* Hearts on the bubbles just drawn: keyed reads of those ids (the primary
 * key of `reactions` starts with the message). Asked as "the hearts of the
 * newest fifty messages" this sorted the room a second time. */
static char g_drawn[TAIL][40];
static void emit_hearts(const char *id, int h, int n) {
  if (n <= 0) return;
  static char sql[96 + TAIL * 2];
  s_cpy(sql, "SELECT mid,who FROM reactions WHERE mid IN (", sizeof(sql));
  pj_t p; pj_init(&p);
  for (int i = 0; i < n; i++) {
    s_cat(sql, i ? ",?" : "?", sizeof(sql));
    pj_str(&p, g_drawn[i]);
  }
  s_cat(sql, ") LIMIT 200", sizeof(sql));
  if (db_query(h, sql, pj_done(&p), g_q, sizeof(g_q)) <= 0) return;
  const char *cur = g_q;
  char r[160];
  while (next_object(&cur, r, sizeof(r))) {
    char mid[40], who[24];
    jstr(r, "mid", mid, sizeof(mid)); jstr(r, "who", who, sizeof(who));
    emit_react(id, mid, who, 0, s_eq(who, g_self));
  }
}

/* The rows of a page read newest first, drawn oldest first: emission order
 * is delivery order. [skip_ts, skip_seq]: rows at that second whose seq is
 * not below skip_seq are not part of the page (the key of a page before a
 * message, asked as `ts<=?` so the index answers it); pass seq < 0 for none.
 * Returns how many were drawn, their ids left in g_drawn. */
static int emit_newest_first(const char *id, int h, long long skip_ts, long long skip_seq) {
  static const char *at[TAIL + PAGE_TIES];
  static char row[ROW_MAX];
  int k = 0;
  const char *cur = g_q;
  while (k < TAIL + PAGE_TIES) {
    const char *here = cur;
    if (!next_object(&cur, row, sizeof(row))) break;
    if (skip_seq >= 0 && jint(row, "ts") == skip_ts && jint(row, "seq") >= skip_seq) continue;
    at[k++] = here;
  }
  if (k > TAIL) k = TAIL;
  for (int i = k - 1; i >= 0; i--) {
    const char *c = at[i];
    if (!next_object(&c, row, sizeof(row))) continue;
    jstr(row, "mid", g_drawn[k - 1 - i], sizeof(g_drawn[0]));
    emit_stored(id, h, row);
  }
  return k;
}

static void emit_tail(const char *id, int h, int limit) {
  int n = -2;
  while (limit >= 12) {
    pj_t p; pj_init(&p); pj_int(&p, limit);
    /* In the order things were SAID, not the order they got here: an archive
     * replays newest first (XPRS.md 11.2.1), so a room filled by a catch-up
     * was drawn upside down when it followed seq. seq breaks ties, and still
     * orders a row that carries no sender time (ts is then its arrival).
     * Read straight down the (ts, seq) index: the newest [limit] rows and
     * nothing else, whatever the room holds. */
    n = db_query(h, "SELECT " ROW_COLS " FROM messages ORDER BY ts DESC, seq DESC LIMIT ?",
                 pj_done(&p), g_q, sizeof(g_q));
    if (n != -2) break;
    limit /= 2;
  }
  if (n == -2) { log1("[chat] open: the newest twelve messages do not fit the reply buffer"); return; }
  if (n <= 0) return;
  emit_hearts(id, h, emit_newest_first(id, h, 0, -1));
}

/* Every inbound 1:1 in [id] that still owes an s:read: hand each to the core
 * (which composes, signs and airs it down the arrival lane), then forget them.
 * Called from room_open only -- opening a thread is the one moment a person is
 * looking at it. Runs in whatever engine the user is driving; the pending set
 * was written by whatever engine heard the messages, because it lives in this
 * room's database rather than either engine's memory. */
static void room_flush_reads(int h) {
  /* Ask the core to ack read for every inbound message in THIS conversation not
   * yet acked -- older ones the first time it is opened, not only live arrivals.
   * Capped, so opening a long thread does not air a flood; the rest are
   * caught on the next open. The core resolves each id (its live pocket
   * or its persistent spool) and applies 13.7.1, so a group post or a stranger's
   * is a no-op there -- we still mark it done so it is not re-asked. */
  int n = db_query(h, "SELECT mid,dir,sys FROM messages INDEXED BY messages_owed WHERE read_sent=0 LIMIT 500", 0, g_q, sizeof(g_q));
  if (n <= 0) return;
  /* The rows still at 0, straight off their index (messages_owed). Our own
   * rows and notes are among them and owe nothing; they are settled with the
   * rest below, so the range stays as short as what arrived since. */
  const char *cur = g_q;
  static char row[96];
  int rows = 0;
  while (next_object(&cur, row, sizeof(row))) {
    char mid[40], dir[8];
    rows++;
    jstr(row, "dir", dir, sizeof(dir));
    if (!s_eq(dir, "in") || jint(row, "sys")) continue;
    if (jstr(row, "mid", mid, sizeof(mid)) && mid[0]) hal_xprs_read(mid, s_len(mid));
  }
  if (rows < 500) { db_exec(h, "UPDATE messages SET read_sent=1 WHERE read_sent=0", 0); return; }
  /* A full page: only these are settled, the rest at the next open. */
  cur = g_q;
  while (next_object(&cur, row, sizeof(row))) {
    char mid[40];
    if (!jstr(row, "mid", mid, sizeof(mid)) || !mid[0]) continue;
    pj_t p; pj_init(&p); pj_str(&p, mid);
    db_exec(h, "UPDATE messages SET read_sent=1 WHERE mid=?", pj_done(&p));
  }
}

void room_open(const char *id) {
  if (g_idx < 0) return;
  /* Not something a conversation can be with (a damaged link, a word that is
   * no callsign): the host already turned to it, so it is told there is no
   * such conversation and goes back to the list, instead of standing on an
   * empty pane titled with that word. */
  if (!room_renderable(id)) { if (id && id[0]) emit_remove(id, 0); return; }
  /* Moving to another room leaves this one: its visit is over. */
  if (g_open[0] && !s_eq(g_open, id)) room_left();
  s_cpy(g_open, id, sizeof(g_open));
  int created = room_ensure(id, 0);
  if (created < 0) return;
  { pj_t p; pj_init(&p); pj_str(&p, id);
    db_exec(g_idx, "UPDATE rooms SET closed=0, unread=0 WHERE id=?", pj_done(&p)); }
  /* Opened from outside -- a notification, the mesh graph -- before it had a
   * row: it is a conversation now, so it is on the rail. */
  if (created > 0) room_rail();
  /* The room's own file first: a room whose history cannot be read is left
   * as drawn, not cleared to an empty pane. */
  int h = room_handle(id);
  if (h < 0) { log1("[chat] open: the room's history did not open, left as drawn"); unread_publish(); return; }
  /* Clear removes the row on the host; the upsert right after brings it
   * back, and the tail fills it. Emission order is delivery order. */
  { char m[120] = "{\"type\":\"ui.convo.clear\",\"id\":\"";
    jesc(m, sizeof(m), id); s_cat(m, "\"}", sizeof(m)); hal_msg_send(m, s_len(m)); }
  emit_upsert(id, 0, 0);
  {
    emit_tail(id, h, TAIL);
    /* Groups never earn read receipts (13.7.1); only a 1:1 flushes. */
    if (id[0] != '#') room_flush_reads(h);
    room_marks_emit(id);
    /* Somebody blocked: their words are not here, and the room says so. */
    if (id[0] != '#' && is_blocked(id)) blocked_offer(id);
    /* A tapped notification for late words: draw down to them, then say where. */
    if (g_jump[0]) {
      char mid[24]; s_cpy(mid, g_jump, sizeof(mid)); g_jump[0] = 0;
      pj_t p; pj_init(&p); pj_str(&p, mid);
      if (db_int(h, "SELECT 1 AS n FROM messages WHERE mid=? LIMIT 1", pj_done(&p), 0) == 1) {
        room_around(id, mid);
        char m[120] = "{\"type\":\"ui.convo.jump\",\"id\":\"";
        jesc(m, sizeof(m), id); s_cat(m, "\",\"mid\":\"", sizeof(m));
        jesc(m, sizeof(m), mid); s_cat(m, "\"}", sizeof(m));
        hal_msg_send(m, s_len(m));
      }
    }
  }
  unread_publish();
}

/* READ AHEAD OF A TAP. The host names a room its list is showing
 * (`rooms_warm`, one room per call, in its idle turns, once per visit of the
 * page): its newest rows go over as they stand, so the tap that follows
 * finds them drawn. Nothing else happens: the room is not opened, nothing is
 * read, no receipt goes out, no mark is touched, and a room that is not on
 * the list is not made. What arrives afterwards reaches the host as it
 * always does, so the copy stays current; the open that follows states the
 * room again whole. */
void room_warm(const char *id) {
  if (g_idx < 0 || !id || !id[0] || !room_renderable(id) || s_eq(g_open, id)) return;
  pj_t p; pj_init(&p); pj_str(&p, id);
  if (db_int(g_idx, "SELECT 1 AS n FROM rooms WHERE id=? AND closed=0 LIMIT 1", pj_done(&p), 0) != 1) return;
  int h = room_handle(id);
  if (h < 0) return;
  emit_tail(id, h, WARM);
}

/* -- late words: the marks a room keeps on them -------------------------
 * A message said before the newest one already here is drawn up the history,
 * where nobody looking at the foot of the room sees it. The room marks it
 * (room_admit), the host offers a jump to each mark until its bubble has been
 * on screen (rooms_seen), and a jump to one outside the drawn tail asks for
 * the rows between it and the foot (rooms_around). */
void room_jump_to(const char *mid) { s_cpy(g_jump, mid ? mid : "", sizeof(g_jump)); }

void room_marks_emit(const char *id) {
  int h = room_handle(id);
  if (h < 0) return;
  static char m[MARKS_MAX * 48 + 160];
  s_cpy(m, "{\"type\":\"ui.convo.marks\",\"id\":\"", sizeof(m));
  jesc(m, sizeof(m), id); s_cat(m, "\",\"marks\":[", sizeof(m));
  pj_t p; pj_init(&p); pj_int(&p, MARKS_MAX);
  int n = db_query(h, "SELECT mid,kind FROM marks ORDER BY ts ASC LIMIT ?", pj_done(&p), g_q, sizeof(g_q));
  if (n > 0) {
    const char *cur = g_q; char row[120]; int first = 1;
    while (next_object(&cur, row, sizeof(row))) {
      char mid[24] = "", kind[12] = "";
      jstr(row, "mid", mid, sizeof(mid)); jstr(row, "kind", kind, sizeof(kind));
      if (!mid[0]) continue;
      if (!first) s_cat(m, ",", sizeof(m));
      first = 0;
      s_cat(m, "{\"mid\":\"", sizeof(m)); jesc(m, sizeof(m), mid);
      s_cat(m, "\",\"kind\":\"", sizeof(m)); jesc(m, sizeof(m), kind);
      s_cat(m, "\"}", sizeof(m));
    }
  }
  s_cat(m, "]}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

/* [mids]: comma separated, the marked bubbles the person has now seen. */
void room_seen(const char *id, const char *mids) {
  if (!room_renderable(id) || !mids || !mids[0]) return;
  int h = room_handle(id);
  if (h < 0) return;
  int gone = 0;
  const char *c = mids;
  while (*c) {
    char mid[24]; unsigned k = 0;
    while (*c && *c != ',') { if (k < sizeof(mid) - 1) mid[k++] = *c; c++; }
    mid[k] = 0;
    if (*c == ',') c++;
    if (!mid[0]) continue;
    pj_t p; pj_init(&p); pj_str(&p, mid);
    db_exec(h, "DELETE FROM marks WHERE mid=?", pj_done(&p));
    gone++;
  }
  if (gone) room_marks_emit(id);
}

/* Draw the rows from a little above [mid] down to the foot of the room, so a
 * jump lands inside an unbroken history. Rows the host already holds are
 * dropped there by mid. Capped at AROUND_MAX: a mark further up than that
 * gets the rows around it, and the date headings show the gap. */
void room_around(const char *id, const char *mid) {
  if (!room_renderable(id) || !mid || !mid[0]) return;
  int h = room_handle(id);
  if (h < 0) return;
  static char row[400];
  pj_t p; pj_init(&p); pj_str(&p, mid);
  if (db_query(h, "SELECT ts,seq FROM messages WHERE mid=? LIMIT 1", pj_done(&p), row, sizeof(row)) <= 0) return;
  long long ts = 0, seq = 0;
  { const char *cur = row; char o[120];
    if (next_object(&cur, o, sizeof(o))) { ts = jint(o, "ts"); seq = jint(o, "seq"); } }
  /* Ten rows of context above it. Asked as `ts<=?` so the index answers it;
   * the rows of that same second at or after the message are stepped over. */
  long long from_ts = ts, from_seq = seq;
  pj_init(&p); pj_int(&p, ts);
  if (db_query(h, "SELECT ts,seq FROM messages WHERE ts<=? ORDER BY ts DESC, seq DESC LIMIT 34",
               pj_done(&p), g_q, sizeof(g_q)) > 0) {
    const char *cur = g_q; char o[120]; int above = 0;
    while (above < 10 && next_object(&cur, o, sizeof(o))) {
      long long t = jint(o, "ts"), q = jint(o, "seq");
      if (t == ts && q >= seq) continue;
      from_ts = t; from_seq = q; above++;
    }
  }
  /* Keyset pages, oldest first, from (from_ts, from_seq) on: each a range of
   * the (ts, seq) index (`ts>=?`), the rows of the first second that came
   * before the key stepped over. A page that does not fit the reply buffer
   * is asked again at half the size, as emit_tail does. */
  int sent = 0, page = 25, first = 1;
  while (sent < AROUND_MAX) {
    pj_init(&p); pj_int(&p, from_ts); pj_int(&p, page + PAGE_TIES);
    int n = db_query(h, "SELECT seq," ROW_COLS " FROM messages WHERE ts>=? ORDER BY ts ASC, seq ASC LIMIT ?",
                     pj_done(&p), g_q, sizeof(g_q));
    if (n == -2) { if (page <= 3) break; page /= 2; continue; }
    if (n <= 0) break;
    const char *cur = g_q; static char r[ROW_MAX];
    int got = 0, read = 0;
    long long key_ts = from_ts, key_seq = from_seq;
    while (next_object(&cur, r, sizeof(r))) {
      long long t = jint(r, "ts"), q = jint(r, "seq");
      read++;
      if (t == key_ts && (first ? q < key_seq : q <= key_seq)) continue;
      emit_stored(id, h, r);
      from_ts = t; from_seq = q;
      got += 1; sent += 1;
      if (sent >= AROUND_MAX) break;
    }
    first = 0;
    /* Nothing new and the page was full: more rows in one second than a
     * page steps over. Leave it there; the room's foot is still a tap away. */
    if (got == 0 || read < page + PAGE_TIES) break;
  }
}

/* The page before [mid]: the TAIL rows said just before it, and their hearts.
 * The host asks when the person scrolls up to the oldest bubble it holds
 * (`rooms_older`), so a room opens on its newest TAIL and reads further back
 * a page at a time. Keyset on (ts, seq), the order emit_tail draws in; rows
 * the host already holds are dropped there by mid. */
void room_older(const char *id, const char *mid) {
  if (!room_renderable(id) || !mid || !mid[0]) return;
  int h = room_handle(id);
  if (h < 0) return;
  static char row[400];
  pj_t p; pj_init(&p); pj_str(&p, mid);
  if (db_query(h, "SELECT ts,seq FROM messages WHERE mid=? LIMIT 1", pj_done(&p), row, sizeof(row)) <= 0) return;
  long long ts = 0, seq = 0;
  { const char *cur = row; char o[120];
    if (next_object(&cur, o, sizeof(o))) { ts = jint(o, "ts"); seq = jint(o, "seq"); } }
  int limit = TAIL, n = -2;
  while (limit >= 6) {
    /* `ts<=?` is a range of the (ts, seq) index; the rows of that second at
     * or after the message are stepped over (emit_newest_first). */
    pj_init(&p); pj_int(&p, ts); pj_int(&p, limit + PAGE_TIES);
    n = db_query(h, "SELECT seq," ROW_COLS " FROM messages WHERE ts<=? "
                    "ORDER BY ts DESC, seq DESC LIMIT ?", pj_done(&p), g_q, sizeof(g_q));
    if (n != -2) break;
    limit /= 2;
  }
  if (n <= 0) return;
  emit_hearts(id, h, emit_newest_first(id, h, ts, seq));
}

/* The marks of late words are offered for one visit to the room: the
 * button over the list shows them while the person is in it, and leaving
 * the room ends them, whether each bubble came on screen or not. Kept until
 * seen, a mark whose bubble the view could not reach (a row outside what
 * the room drew, a jump that never landed) stayed on every visit (owner,
 * 2026-12-21). Says the empty list, so the host drops them too. */
static void room_marks_end(const char *id) {
  if (!id || !id[0] || !room_renderable(id)) return;
  int h = room_handle(id);
  if (h < 0) return;
  if (db_int(h, "SELECT COUNT(*) AS n FROM marks", 0, 0) <= 0) return;
  db_exec(h, "DELETE FROM marks", 0);
  room_marks_emit(id);
}

void room_left(void) {
  if (!g_open[0]) return;
  char id[48]; s_cpy(id, g_open, sizeof(id));
  g_open[0] = 0;
  room_marks_end(id);
}

/* The person left the chat's page (host.leave). The room that was open has
 * been read and ends its marks. A room never opened keeps its unread: what
 * was announced and not looked at is still there to find (2026-12-23; until
 * then every room went to zero here, and a message a notice had named was
 * unmarked by a visit to another room). */
void room_page_left(void) {
  room_left();
  if (g_idx < 0) return;
  unread_publish();
}
const char *room_open_id(void) { return g_open; }

void room_start(const char *id, const char *title) {
  if (room_ensure(id, title) < 0) return;
  emit_upsert(id, 1, 1);
  /* Focused is on screen, so paint it now. The host only moves its focus on
   * select:true; a room it is told to show and is never sent the history of
   * sat highlighted beside an empty pane. */
  room_open(id);
  room_rail();
}

/* ── the rest of the index ────────────────────────────────────────── */
void room_react(const char *id, const char *mid, const char *who, int remove, int mine) {
  if (!room_renderable(id) || !mid[0] || !who[0]) return;
  int h = room_handle(id);
  if (h < 0) return;
  pj_t p; pj_init(&p); pj_str(&p, mid); pj_str(&p, who);
  db_exec(h, remove ? "DELETE FROM reactions WHERE mid=? AND who=?"
                    : "INSERT OR REPLACE INTO reactions(mid,who,kind) VALUES(?,?,'like')",
          pj_done(&p));
  emit_react(id, mid, who, remove, mine);
}

void room_tx_note(const char *rid, const char *room) {
  if (!rid[0]) return;
  pj_t p; pj_init(&p); pj_str(&p, rid); pj_str(&p, room);
  db_exec(g_idx, "INSERT OR REPLACE INTO tx(rid,room) VALUES(?,?)", pj_done(&p));
}

void room_status(const char *rid, const char *state) {
  if (!rid[0] || !state[0]) return;
  char row[160], room[48] = "";
  { pj_t p; pj_init(&p); pj_str(&p, rid);
    if (db_query(g_idx, "SELECT room FROM tx WHERE rid=? LIMIT 1", pj_done(&p), row, sizeof(row)) > 0)
      jstr(row, "room", room, sizeof(room)); }
  if (room[0]) {
    int h = room_handle(room);
    if (h >= 0) {
      /* Never walk a tick backwards: `read` is terminal (a read implies the
       * ack), so a late `ack` arriving after it must not downgrade the bubble.
       * This matters now that a receipt with no outbox row still reaches here. */
      pj_t p; pj_init(&p); pj_str(&p, state); pj_str(&p, rid);
      db_exec(h, "UPDATE messages SET status=? WHERE rid=? AND status<>'read'",
              pj_done(&p));
      /* A correction is a packet of its own with its own receipt (7.8.1); the
       * bubble's ticks follow its newest version, which is what resolution
       * hands back, so the version keeps the tick too. */
      pj_init(&p); pj_str(&p, state); pj_str(&p, rid);
      db_exec(h, "UPDATE versions SET status=? WHERE rid=? AND status<>'read'",
              pj_done(&p));
    }
  }
  char m[120] = "{\"type\":\"ui.convo.status\",\"rid\":\"";
  jesc(m, sizeof(m), rid);
  s_cat(m, "\",\"status\":\"", sizeof(m)); jesc(m, sizeof(m), state);
  s_cat(m, "\"}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

void room_close(const char *id) {
  if (!room_known(id)) return;
  pj_t p; pj_init(&p); pj_str(&p, id);
  db_exec(g_idx, "UPDATE rooms SET closed=1, unread=0 WHERE id=?", pj_done(&p));
  if (s_eq(g_open, id)) room_left();
  emit_remove(id, 0);
  room_rail();
  unread_publish();
}

/* A 1:1 is sealed by default: privacy is the rule and clear text is the
 * person's exception, one conversation at a time. A group has no single key
 * to seal to (6.3), so it is never private here. */
int room_is_private(const char *id) {
  if (id[0] == '#') return 0;
  pj_t p; pj_init(&p); pj_str(&p, id);
  return db_int(g_idx, "SELECT plain AS n FROM rooms WHERE id=? LIMIT 1", pj_done(&p), 0) != 1;
}
int room_set_private(const char *id, int on) {
  if (id[0] == '#' || room_ensure(id, 0) < 0) return -1;
  pj_t p; pj_init(&p); pj_int(&p, on ? 0 : 1); pj_str(&p, id);
  db_exec(g_idx, "UPDATE rooms SET plain=? WHERE id=?", pj_done(&p));
  emit_upsert(id, 0, 0);
  return on ? 1 : 0;
}

void room_hide(const char *id, const char *mid) {
  if (!mid[0]) return;
  { pj_t p; pj_init(&p); pj_str(&p, mid);
    db_exec(g_idx, "INSERT OR IGNORE INTO hidden(mid) VALUES(?)", pj_done(&p)); }
  int h = room_handle(id);
  if (h >= 0) {
    pj_t p; pj_init(&p); pj_str(&p, mid);
    db_exec(h, "DELETE FROM messages WHERE mid=?", pj_done(&p));
    pj_init(&p); pj_str(&p, mid);
    db_exec(h, "DELETE FROM marks WHERE mid=?", pj_done(&p));
  }
  emit_remove(id, mid);
}

unsigned long long room_max_ts(const char *id) {
  int h = room_handle(id);
  if (h < 0) return 0;
  unsigned long long t =
      (unsigned long long)db_int(h, "SELECT ts AS n FROM messages ORDER BY ts DESC LIMIT 1", 0, 0);
  /* An emptied room refills from the moment it was emptied, not from zero. */
  unsigned long long c = room_cleared(h);
  return c > t ? c : t;
}

void room_archive(const char *id, int on) {
  if (!room_known(id)) return;
  pj_t p; pj_init(&p); pj_int(&p, on ? 1 : 0); pj_str(&p, id);
  db_exec(g_idx, "UPDATE rooms SET archived=? WHERE id=?", pj_done(&p));
  if (on && s_eq(g_open, id)) room_left();
  if (!on) emit_upsert(id, 0, 0);
  room_rail();
  unread_publish();
  room_archived_publish();
}

/* "Mark all as read" on a row of the list: the room, and what belongs to it
 * (its folders, a room folded into it), reads as seen without opening any.
 * Only rooms holding unread are read, as for the launcher's count. A 1:1
 * owes its read receipts as if it had been opened. Returns how many rooms
 * had something unread. */
int room_mark_read(const char *id) {
  if (g_idx < 0 || !room_known(id)) return 0;
  static char rows[32768];
  int done = 0;
  if (db_query(g_idx, "SELECT id,parent FROM rooms "
                      "WHERE unread>0 AND closed=0 AND archived=0 LIMIT 200",
               0, rows, sizeof(rows)) > 0) {
    const char *cur = rows; char row[200];
    while (next_object(&cur, row, sizeof(row))) {
      char kid[48] = "", up[48] = "";
      jstr(row, "id", kid, sizeof(kid));
      if (!kid[0]) continue;
      if (!s_eq(kid, id)) {
        room_tree(kid, up, sizeof(up));
        if (!up[0]) room_fold_into(kid, up, sizeof(up));
        if (!up[0]) jstr(row, "parent", up, sizeof(up));
        if (!s_eq(up, id)) continue;
      }
      pj_t p; pj_init(&p); pj_str(&p, kid);
      db_exec(g_idx, "UPDATE rooms SET unread=0 WHERE id=?", pj_done(&p));
      if (room_renderable(kid)) {
        if (kid[0] != '#') { int h = room_handle(kid); if (h >= 0) room_flush_reads(h); }
        if (!s_eq(g_open, kid)) room_marks_end(kid);
      }
      emit_upsert(kid, 0, 0);
      done++;
    }
  }
  if (done) unread_publish();
  return done;
}

/* Turn a room's notifications on or off. Returns the new state, -1 for an
 * unknown room. Off also takes the room out of the launcher badge. */
void room_restate(const char *id) {
  if (room_known(id)) emit_upsert(id, 0, 0);
}

int room_set_notify(const char *id, int on) {
  if (!room_known(id)) return -1;
  pj_t p; pj_init(&p); pj_int(&p, on ? 1 : 0); pj_str(&p, id);
  db_exec(g_idx, "UPDATE rooms SET notify=? WHERE id=?", pj_done(&p));
  emit_upsert(id, 0, 0);
  /* What follows this room (its folders, a room folded into it) is drawn
   * and counted by the same answer: said again, each as it now stands. */
  { static char rows[8192];
    if (db_query(g_idx, "SELECT id FROM rooms WHERE closed=0 AND id<>? LIMIT 200",
                 (pj_init(&p), pj_str(&p, id), pj_done(&p)), rows, sizeof(rows)) > 0) {
      const char *cur = rows; char row[80];
      while (next_object(&cur, row, sizeof(row))) {
        char kid[48], up[48] = ""; jstr(row, "id", kid, sizeof(kid));
        room_tree(kid, up, sizeof(up));
        if (!up[0]) room_fold_into(kid, up, sizeof(up));
        if (up[0]) emit_upsert(kid, 0, 0);
      }
    } }
  unread_publish();
  return on ? 1 : 0;
}

/* Requests to join a closed group this station may answer (10.3), one per
 * person, judged by when it was sent ([mts], the message's ts:, seconds). */
int room_joinreq_add(const char *gid, const char *call, const char *body,
                     long long mts) {
  /* An answer answers everything that person sent before it: a copy of an
   * old request that arrives after the accept or the decline (another
   * bearer, a history page) is not a new request. */
  { pj_t q; pj_init(&q); pj_str(&q, gid); pj_str(&q, call); pj_int(&q, mts);
    if (db_int(g_idx, "SELECT 1 AS n FROM jreq_done WHERE gid=? AND call=? AND mts>=? LIMIT 1",
               pj_done(&q), 0) == 1) return 0; }
  /* The request on file is as new or newer: this is a copy, or an older one. */
  { pj_t q; pj_init(&q); pj_str(&q, gid); pj_str(&q, call); pj_int(&q, mts);
    if (db_int(g_idx, "SELECT 1 AS n FROM jreq WHERE gid=? AND call=? AND mts>=? LIMIT 1",
               pj_done(&q), 0) == 1) return 0; }
  pj_t p; pj_init(&p); pj_str(&p, gid); pj_str(&p, call); pj_str(&p, body ? body : "");
  pj_int(&p, mts); pj_int(&p, (long long)hal_time_epoch());
  db_exec(g_idx, "INSERT OR REPLACE INTO jreq(gid, call, body, mts, ts) VALUES(?,?,?,?,?)",
          pj_done(&p));
  return 1;
}
void room_joinreq_del(const char *gid, const char *call) {
  long long now = (long long)hal_time_epoch();
  /* Answered up to the request on file, or up to now when none is (an
   * answer from a list drawn before it arrived): later words are new. */
  long long upto = now;
  { pj_t q; pj_init(&q); pj_str(&q, gid); pj_str(&q, call);
    long long m = db_int(g_idx, "SELECT mts AS n FROM jreq WHERE gid=? AND call=? LIMIT 1",
                         pj_done(&q), -1);
    if (m >= 0) upto = m; }
  { pj_t q; pj_init(&q); pj_str(&q, gid); pj_str(&q, call); pj_int(&q, upto); pj_int(&q, now);
    db_exec(g_idx, "INSERT OR REPLACE INTO jreq_done(gid, call, mts, ts) VALUES(?,?,?,?)",
            pj_done(&q)); }
  pj_t p; pj_init(&p); pj_str(&p, gid); pj_str(&p, call);
  db_exec(g_idx, "DELETE FROM jreq WHERE gid=? AND call=?", pj_done(&p));
}
/* The folders filed under [parent] (a Telegram group's topics), by name:
 * [{"id","title"}], at most 60. */
int room_kids_list(const char *parent, char *out, unsigned cap) {
  pj_t p; pj_init(&p); pj_str(&p, parent);
  return db_query(g_idx, "SELECT id,title FROM rooms WHERE parent=? ORDER BY title LIMIT 60",
                  pj_done(&p), out, cap);
}

int room_joinreq_list(const char *gid, char *out, unsigned cap) {
  pj_t p; pj_init(&p); pj_str(&p, gid);
  return db_query(g_idx, "SELECT call,body FROM jreq WHERE gid=? ORDER BY mts DESC LIMIT 20",
                  pj_done(&p), out, cap);
}

void room_delete(const char *id) {
  if (!room_known(id)) return;
  int h = room_handle(id);
  if (h >= 0) {
    db_exec(h, "DELETE FROM messages", 0);
    db_exec(h, "DELETE FROM reactions", 0);
    db_exec(h, "DELETE FROM marks", 0);
    pj_t p; pj_init(&p); pj_int(&p, (long long)hal_time_epoch());
    db_exec(h, "INSERT OR REPLACE INTO meta(k,v) VALUES('cleared',?)", pj_done(&p));
  }
  { pj_t p; pj_init(&p); pj_str(&p, id);
    db_exec(g_idx, "DELETE FROM tx WHERE room=?", pj_done(&p)); }
  int broadcast = scoped_room(id);
  { pj_t p; pj_init(&p); pj_str(&p, id);
    db_exec(g_idx, broadcast
        ? "UPDATE rooms SET unread=0, last_line='', archived=0 WHERE id=?"
        : "DELETE FROM rooms WHERE id=?", pj_done(&p)); }
  if (s_eq(g_open, id)) room_left();
  emit_remove(id, 0);
  if (broadcast) emit_upsert(id, 0, 0);
  room_rail();
  unread_publish();
  room_archived_publish();
}

/* A conversation that no longer comes here at all (a bridged group switched
 * off): gone from the rail like a deleted one, but not marked cleared, so
 * its history comes back whole if it is shown again. */
/* Every conversation's id, as rows {"id":...}: at most 300. */
int room_ids(char *out, unsigned cap) {
  if (g_idx < 0) return 0;
  return db_query(g_idx, "SELECT id FROM rooms LIMIT 300", 0, out, cap);
}

int room_said(const char *id, unsigned long long from, unsigned long long to,
              unsigned max, char *out, unsigned cap) {
  int h = room_handle(id);
  if (h < 0) return 0;
  for (; max >= 10; max /= 2) {   /* fewer when they do not fit */
    pj_t p; pj_init(&p);
    pj_int(&p, (long long)from); pj_int(&p, to ? (long long)to : 0x7fffffffffffLL); pj_int(&p, max);
    int n = db_query(h, "SELECT mid,dir,sender,ts,substr(body,1,60) AS body FROM messages "
                        "WHERE sys=0 AND deleted=0 AND ts>=? AND ts<? ORDER BY ts DESC, seq DESC LIMIT ?",
                     pj_done(&p), out, cap);
    if (n != -2) return n > 0 ? n : 0;
  }
  return 0;
}

void room_forget(const char *id) {
  if (!room_known(id)) return;
  room_delete(id);
  int h = room_handle(id);
  if (h >= 0) db_exec(h, "DELETE FROM meta WHERE k='cleared'", 0);
}

/* [from] turned out to be [to]'s conversation (an account of another network
 * that an XPRS callsign states as its own, 6.3.3): what was said there goes
 * into [to] as history, said by [to], and [from] leaves the rail. The
 * newest 500; one room once, never on a clock. */
void room_fold(const char *from, const char *to, const char *title) {
  if (!from || !to || !to[0] || s_eq(from, to) || !room_known(from)) return;
  static char row[2 * BODY_MAX + 800], body[BODY_MAX + 1];
  long long seq = 0;
  { int h = room_handle(from);
    if (h >= 0) seq = db_int(h, "SELECT COALESCE(MAX(seq),0)-500 AS n FROM messages", 0, 0); }
  if (seq < 0) seq = 0;
  for (int n = 0; n < 500; n++) {
    /* Asked for again each time: admitting into [to] can close this handle. */
    int h = room_handle(from);
    if (h < 0) break;
    pj_t p; pj_init(&p); pj_int(&p, seq);
    if (db_query(h, "SELECT seq,mid,dir,sender,ts,body,parent,via,auth,enc,status FROM messages "
                    "WHERE sys=0 AND seq>? ORDER BY seq LIMIT 1", pj_done(&p), row, sizeof(row)) <= 0) break;
    long long at = jint(row, "seq");
    if (at <= seq) break;
    seq = at;
    char mid[24] = "", dir[8] = "", sender[24] = "", parent[12] = "", via[16] = "", auth[32] = "", status[16] = "";
    jstr(row, "mid", mid, sizeof(mid)); jstr(row, "dir", dir, sizeof(dir));
    jstr(row, "sender", sender, sizeof(sender)); jstr(row, "parent", parent, sizeof(parent));
    jstr(row, "via", via, sizeof(via)); jstr(row, "auth", auth, sizeof(auth));
    jstr(row, "status", status, sizeof(status));
    body[0] = 0; jstr(row, "body", body, sizeof(body));
    if (!mid[0]) continue;
    room_msg_t m = {0};
    m.room = to; m.title = title && title[0] ? title : to; m.mid = mid; m.dir = dir;
    m.sender = s_eq(dir, "in") ? to : sender;
    m.body = body; m.parent = parent; m.via = via; m.auth = auth; m.rid = ""; m.status = status;
    m.ts = (unsigned long long)jint(row, "ts"); m.enc = (int)jint(row, "enc"); m.replay = 1;
    room_admit(&m);
  }
  room_forget(from);
}

void room_archived_publish(void) {
  static char o[8192];
  s_cpy(o, "{\"type\":\"ui.people.set\",\"field\":\"archived\",\"sections\":[", sizeof(o));
  int n = db_query(g_idx, "SELECT id,title,last_line,unread FROM rooms "
                          "WHERE closed=0 AND archived=1 ORDER BY activity_ts DESC LIMIT 64",
                   0, g_q, sizeof(g_q));
  if (n > 0) {
    s_cat(o, "{\"title\":\"Archived\",\"items\":[", sizeof(o));
    const char *cur = g_q; char row[600]; int first = 1;
    while (next_object(&cur, row, sizeof(row))) {
      char id[48], title[ROOM_TITLE_MAX], last[140];
      jstr(row, "id", id, sizeof(id));
      jstr(row, "title", title, sizeof(title));
      jstr(row, "last_line", last, sizeof(last));
      if (!first) s_cat(o, ",", sizeof(o));
      first = 0;
      s_cat(o, "{\"id\":\"arc:", sizeof(o)); jesc(o, sizeof(o), id);
      s_cat(o, "\",\"title\":\"", sizeof(o)); jesc(o, sizeof(o), title[0] ? title : id);
      s_cat(o, "\",\"subtitle\":\"", sizeof(o)); jesc(o, sizeof(o), last);
      s_cat(o, "\",\"icon\":\"", sizeof(o)); s_cat(o, room_icon(id), sizeof(o));
      s_cat(o, "\"}", sizeof(o));
    }
    s_cat(o, "]}", sizeof(o));
  }
  s_cat(o, "]}", sizeof(o));
  hal_msg_send(o, s_len(o));
}

/* ── blocking ─────────────────────────────────────────────────────── */
static void upcall(const char *call, char out[16]) {
  int j = 0;
  for (int i = 0; call[i] && j < 15; i++) out[j++] = s_up(call[i]);
  out[j] = 0;
}
int is_blocked(const char *call) {
  if (!call || !call[0] || g_idx < 0) return 0;
  char c[16]; upcall(call, c);
  pj_t p; pj_init(&p); pj_str(&p, c);
  return db_int(g_idx, "SELECT 1 AS n FROM blocked WHERE call=? LIMIT 1", pj_done(&p), 0) == 1;
}
int block_add(const char *call) {
  char c[16]; upcall(call, c);
  if (!c[0] || s_eq(c, g_self) || is_blocked(c)) return 0;
  pj_t p; pj_init(&p); pj_str(&p, c);
  db_exec(g_idx, "INSERT OR IGNORE INTO blocked(call) VALUES(?)", pj_done(&p));
  blocked_publish();
  return 1;
}
int block_remove(const char *call) {
  char c[16]; upcall(call, c);
  if (!is_blocked(c)) return 0;
  pj_t p; pj_init(&p); pj_str(&p, c);
  db_exec(g_idx, "DELETE FROM blocked WHERE call=?", pj_done(&p));
  blocked_publish();
  return 1;
}

/* ── mentions and group names (XPRS.md 7.5.2, 7.5.3) ──────────────── */
static int word_ch(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

/* Does [body] name this person, `@` and their callsign (an SSID or a
 * portable suffix still them) as 7.5.2 reads it: not inside a word (an
 * address), not the start of a longer callsign, not followed by lowercase. */
int mentions_me(const char *body) {
  char me[16]; bare_up(g_self, me, sizeof(me));
  unsigned n = s_len(me);
  if (!n || !body) return 0;
  for (const char *p = body; *p; p++) {
    if (*p != '@') continue;
    if (p > body && (word_ch(p[-1]) || p[-1] == '@')) continue;
    unsigned i = 0;
    while (i < n && p[1 + i] == me[i]) i++;
    if (i < n) continue;
    const char *a = p + 1 + n;
    if (*a == '-' && a[1] >= '0' && a[1] <= '9') { a++; while (*a >= '0' && *a <= '9') a++; }
    if ((*a >= 'A' && *a <= 'Z') || (*a >= 'a' && *a <= 'z') || (*a >= '0' && *a <= '9')) continue;
    return 1;
  }
  return 0;
}

int mention_muted(const char *call) {
  if (!call || !call[0] || g_idx < 0) return 0;
  char c[16]; bare_up(call, c, sizeof(c));
  pj_t p; pj_init(&p); pj_str(&p, c);
  return db_int(g_idx, "SELECT 1 AS n FROM mention_mutes WHERE call=? LIMIT 1", pj_done(&p), 0) == 1;
}

void mutes_publish(void) {
  char m[1200] = "{\"type\":\"ui.chat.mutes\",\"calls\":[";
  int n = db_query(g_idx, "SELECT call FROM mention_mutes LIMIT 64", 0, g_q, sizeof(g_q));
  /* Stated whole: a read that failed states nothing. */
  if (n < 0) return;
  int first = 1;
  if (n > 0) {
    const char *cur = g_q; char row[64];
    while (next_object(&cur, row, sizeof(row))) {
      char c[16]; jstr(row, "call", c, sizeof(c));
      if (!first) s_cat(m, ",", sizeof(m));
      first = 0;
      s_cat(m, "\"", sizeof(m)); jesc(m, sizeof(m), c); s_cat(m, "\"", sizeof(m));
    }
  }
  s_cat(m, "]}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

int mention_mute_set(const char *call, int on) {
  char c[16]; bare_up(call, c, sizeof(c));
  if (!c[0] || mention_muted(c) == !!on) return 0;
  pj_t p; pj_init(&p); pj_str(&p, c);
  db_exec(g_idx, on ? "INSERT OR IGNORE INTO mention_mutes(call) VALUES(?)"
                    : "DELETE FROM mention_mutes WHERE call=?", pj_done(&p));
  mutes_publish();
  return 1;
}

/* What the composer offers for the `@` or `#` word being typed ([q],
 * uppercase): for `@`, the people who wrote in this room lately, the
 * person's own conversations and groups, then everybody the core knows by
 * name (the archivers' too, hal_xprs_names); for `#`, the open groups and
 * rooms by range the person has. A row matches when it starts with what is
 * typed, or its name holds it. */
#define SUG_MAX 12
static struct { char v[40]; char l[40]; } g_sug[SUG_MAX];
static int g_sugn;

static int contains_ci(const char *hay, const char *needle) {
  if (!needle[0]) return 1;
  for (; *hay; hay++) {
    unsigned i = 0;
    while (needle[i] && hay[i] && s_up(hay[i]) == s_up(needle[i])) i++;
    if (!needle[i]) return 1;
  }
  return 0;
}

static void sug_add(const char *value, const char *label, const char *q) {
  if (g_sugn >= SUG_MAX || !value[0]) return;
  unsigned ql = s_len(q), i = 0;
  while (i < ql && value[i] == q[i]) i++;
  if (i < ql && !(ql > 1 && label && contains_ci(label, q + 1))) return;
  for (int k = 0; k < g_sugn; k++) if (s_eq(g_sug[k].v, value)) return;
  s_cpy(g_sug[g_sugn].v, value, sizeof(g_sug[0].v));
  s_cpy(g_sug[g_sugn].l, label ? label : "", sizeof(g_sug[0].l));
  g_sugn++;
}

void room_suggest(const char *room, const char *q) {
  static char rows[16384];
  char me[16]; bare_up(g_self, me, sizeof(me));
  g_sugn = 0;
  if (q[0] == '@') {
    /* Who wrote here lately, newest first. */
    int h = room && room[0] ? room_handle(room) : -1;
    if (h >= 0 && db_query(h, "SELECT sender FROM messages WHERE dir='in' AND sys=0 "
                              "ORDER BY ts DESC LIMIT 80", 0, rows, sizeof(rows)) > 0) {
      const char *cur = rows; char row[120];
      while (g_sugn < SUG_MAX && next_object(&cur, row, sizeof(row))) {
        char s[24], c[20], v[24] = "@";
        jstr(row, "sender", s, sizeof(s));
        bare_up(s, c, sizeof(c));
        if (!c[0] || s_eq(c, me) || !xprs_is_station(c)) continue;
        s_cat(v, c, sizeof(v));
        sug_add(v, "", q);
      }
    }
  }
  /* The person's own conversations: a 1:1 is a callsign, a closed group its
   * X5 callsign (both `@`), an open group or a room by range a `#` name. */
  if (db_query(g_idx, "SELECT id,title FROM rooms WHERE closed=0 "
                      "ORDER BY activity_ts DESC LIMIT 64", 0, rows, sizeof(rows)) > 0) {
    const char *cur = rows; char row[400];
    while (g_sugn < SUG_MAX && next_object(&cur, row, sizeof(row))) {
      char id[48], title[ROOM_TITLE_MAX], v[40];
      jstr(row, "id", id, sizeof(id));
      jstr(row, "title", title, sizeof(title));
      int x5 = is_xgroup(id);
      if (q[0] == '@') {
        if (id[0] == '#' && !x5) continue;
        s_cpy(v, "@", sizeof(v)); s_cat(v, x5 ? id + 1 : id, sizeof(v));
      } else {
        if (id[0] != '#' || x5) continue;
        s_cpy(v, id, sizeof(v));
      }
      sug_add(v, s_eq(title, id) || s_eq(title, id + 1) ? "" : title, q);
    }
  }
  if (q[0] == '@' && g_sugn < SUG_MAX) {
    /* Everybody known by name: people, stations and groups. */
    char nq[96] = "{\"limit\":30,\"q\":\"";
    jesc(nq, sizeof(nq), q + 1);
    s_cat(nq, "\"}", sizeof(nq));
    int n = hal_xprs_names(nq, s_len(nq), rows, sizeof(rows) - 1);
    if (n > 0 && n < (int)sizeof(rows)) {
      rows[n] = 0;
      const char *cur = rows; char row[400];
      while (g_sugn < SUG_MAX && next_object(&cur, row, sizeof(row))) {
        char c[20], nick[40], v[24] = "@";
        jstr(row, "call", c, sizeof(c));
        jstr(row, "nick", nick, sizeof(nick));
        if (!c[0] || s_eq(c, me)) continue;
        s_cat(v, c, sizeof(v));
        sug_add(v, nick, q);
      }
    }
  }
  static char m[2400];
  s_cpy(m, "{\"type\":\"ui.chat.suggest\",\"q\":\"", sizeof(m));
  jesc(m, sizeof(m), q);
  s_cat(m, "\",\"items\":[", sizeof(m));
  for (int k = 0; k < g_sugn; k++) {
    if (k) s_cat(m, ",", sizeof(m));
    s_cat(m, "{\"value\":\"", sizeof(m)); jesc(m, sizeof(m), g_sug[k].v);
    s_cat(m, "\",\"label\":\"", sizeof(m)); jesc(m, sizeof(m), g_sug[k].l);
    s_cat(m, "\"}", sizeof(m));
  }
  s_cat(m, "]}", sizeof(m));
  hal_msg_send(m, s_len(m));
}

/* ── lifecycle ────────────────────────────────────────────────────── */
/* The line under a one-to-one's name was written as "<sender>: words"
 * before preview_line said "You: " for one's own and nothing for the other
 * person's. Written once per room, it stayed so until the next message:
 * redone once, for every conversation whose line still holds its newest
 * message's words. */
static void previews_redo(void) {
  if (db_int(g_idx, "SELECT 1 AS n FROM meta WHERE k='preview_v2' LIMIT 1", 0, 0) == 1) return;
  static char rooms[16384];
  if (db_query(g_idx, "SELECT id,last_line FROM rooms WHERE last_line<>'' LIMIT 200", 0, rooms, sizeof(rooms)) > 0) {
    const char *cur = rooms; static char row[400];
    while (next_object(&cur, row, sizeof(row))) {
      char id[48] = "", last[140] = "";
      jstr(row, "id", id, sizeof(id)); jstr(row, "last_line", last, sizeof(last));
      if (!id[0] || id[0] == '#') continue;
      int h = room_handle(id);
      if (h < 0) continue;
      static char mrow[1300]; static char body[BODY_MAX + 1];
      if (db_query(h, "SELECT sender,dir,body FROM messages WHERE deleted=0 ORDER BY ts DESC LIMIT 1", 0, mrow, sizeof(mrow)) <= 0) continue;
      char sender[24] = "", dir[8] = ""; body[0] = 0;
      jstr(mrow, "sender", sender, sizeof(sender)); jstr(mrow, "dir", dir, sizeof(dir)); jstr(mrow, "body", body, sizeof(body));
      char probe[48]; s_cpy(probe, body, sizeof(probe));
      if (!probe[0] || !has_sub(last, probe)) continue;
      char now[140] = "";
      preview_line(now, sizeof(now), id, dir, sender, body);
      if (s_eq(now, last)) continue;
      pj_t p; pj_init(&p); pj_str(&p, now); pj_str(&p, id);
      db_exec(g_idx, "UPDATE rooms SET last_line=? WHERE id=?", pj_done(&p));
    }
  }
  db_exec(g_idx, "INSERT OR REPLACE INTO meta(k,v) VALUES('preview_v2','1')", 0);
}

/* A group with folders (a Telegram group's topics): one build wrote its
 * newest folder's line and time over the group's own, so its "General" read
 * a folder's words. Redone once: the folders' newest in kids_*, the group's
 * own line from its own newest message, or none. */
static void kids_redo(void) {
  if (db_int(g_idx, "SELECT 1 AS n FROM meta WHERE k='kids_v1' LIMIT 1", 0, 0) == 1) return;
  static char ups[4096];
  if (db_query(g_idx, "SELECT DISTINCT parent FROM rooms WHERE parent<>'' LIMIT 64", 0, ups, sizeof(ups)) > 0) {
    const char *cur = ups; char row[96];
    while (next_object(&cur, row, sizeof(row))) {
      char up[32] = ""; jstr(row, "parent", up, sizeof(up));
      if (!up[0]) continue;
      static char kid[400];
      pj_t p; pj_init(&p); pj_str(&p, up);
      if (db_query(g_idx, "SELECT activity_ts,last_line FROM rooms WHERE parent=? ORDER BY activity_ts DESC LIMIT 1",
                   pj_done(&p), kid, sizeof(kid)) > 0) {
        char kl[140] = ""; jstr(kid, "last_line", kl, sizeof(kl));
        pj_init(&p); pj_int(&p, (long long)jint(kid, "activity_ts")); pj_str(&p, kl); pj_str(&p, up);
        db_exec(g_idx, "UPDATE rooms SET kids_ts=?, kids_line=? WHERE id=?", pj_done(&p));
      }
      char own[140] = ""; long long at = 0;
      int h = room_handle(up);
      static char mrow[1300]; static char body[BODY_MAX + 1];
      if (h >= 0 && db_query(h, "SELECT sender,dir,body,ts FROM messages WHERE deleted=0 ORDER BY ts DESC LIMIT 1", 0, mrow, sizeof(mrow)) > 0) {
        char sender[24] = "", dir[8] = ""; body[0] = 0;
        jstr(mrow, "sender", sender, sizeof(sender)); jstr(mrow, "dir", dir, sizeof(dir)); jstr(mrow, "body", body, sizeof(body));
        preview_line(own, sizeof(own), up, dir, sender, body);
        at = (long long)jint(mrow, "ts");
      }
      pj_init(&p); pj_str(&p, own); pj_int(&p, at); pj_str(&p, up);
      db_exec(g_idx, "UPDATE rooms SET last_line=?, activity_ts=? WHERE id=?", pj_done(&p));
    }
  }
  db_exec(g_idx, "INSERT OR REPLACE INTO meta(k,v) VALUES('kids_v1','1')", 0);
}

void room_init(const char *self) {
  s_cpy(g_self, self ? self : "", sizeof(g_self));
  /* A fresh module has no conversation on screen. Reset it explicitly: g_open
   * is a static that outlives a module_destroy/init, and a stale value makes an
   * arriving message look "read on screen" when nothing is open. */
  g_open[0] = 0;
  for (int i = 0; i < ROOM_H_MAX; i++) { g_rh[i].h = -1; g_rh[i].id[0] = 0; }
  g_idx = db_open("index.zx");
  if (g_idx < 0) { log1("[chat] index.zx would not open"); return; }
  db_init_index(g_idx);
  /* Clean slate. Every key an older build kept is gone, once: the rooms and
   * their history live here now, and nothing is imported. */
  if (db_int(g_idx, "SELECT 1 AS n FROM meta WHERE k='kv_cleaned' LIMIT 1", 0, 0) != 1) {
    static const char *old[] = { "groups", "recent", "gseen", "blocked", "muted",
      "hidden", "lxnames", "pubkeys", "rnsdest", "xgrp", "cpriv", "grponly",
      "grpclean", "xglobal", "xlxmf", "follows", "igate", "aprsis", "nearby" };
    for (unsigned i = 0; i < sizeof(old) / sizeof(old[0]); i++)
      hal_kv_delete(old[i], s_len(old[i]));
    db_exec(g_idx, "INSERT OR REPLACE INTO meta(k,v) VALUES('kv_cleaned','1')", 0);
  }
  /* The global room was taken out once (meta global_gone) and is back: a
   * station that ran that removal still has the room's file, and the room
   * reopens on it. */
  int typed = hal_ui_attached() == 2; /* a terminal: their names are typed */
  room_ensure(LOCAL, typed ? "local" : "Local chat");
  room_ensure(REGIONAL, typed ? "regional" : "Regional chat");
  room_ensure(GLOBAL, typed ? "global" : "Global chat");
  previews_redo();
  kids_redo();
}

/* The index did not open at start (a profile not yet unlocked, a store busy
 * or briefly unreadable): every later call tries again, so the chats come
 * back with the next event instead of staying empty until a restart. Returns
 * 1 when it opened just now, and the caller then draws everything. */
int room_reopen(void) {
  if (g_idx >= 0) return 0;
  room_init(g_self);
  if (g_idx < 0) return 0;
  log1("[chat] index.zx opened on a later event");
  return 1;
}

void room_destroy(void) {
  for (int i = 0; i < ROOM_H_MAX; i++) { db_close(g_rh[i].h); g_rh[i].h = -1; }
  db_close(g_idx); g_idx = -1;
}
