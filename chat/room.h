/*
 * room.h — every conversation this wapp holds, and the ONE door a message
 * comes in through.
 *
 * A room is a conversation: the Local room ("#LOCAL", always there), an open
 * group ("#NAME"), a closed group ("#X5ABCD", XPRS section 26) or a station
 * ("X16JK8"). Each room is its own database (a zx store) under rooms/, listed in
 * index.zx. Nothing else remembers a message: not a ring in RAM, not a
 * key in KV, not the host. The host's conversation widget is a VIEW that this
 * unit paints from the database -- ui.convo.* out, never in.
 *
 * room_admit() is the door. Live traffic, our own sends, the archive refill
 * and system notes all go through it, so blocking, hiding and "have I seen
 * this" are decided in exactly one place. "Seen" is the message id being the
 * table's primary key.
 */
#ifndef CHAT_ROOM_H
#define CHAT_ROOM_H
/* A room's title: a folder reads "Group › Folder", each name up to 64
 * bytes (XPRS.md 4.3 name). */
#define ROOM_TITLE_MAX 160

/* How big one message can be, everywhere in this wapp. A message is at most
 * nine parts of one packet each (XPRS.md 6.6), so its words run to about
 * 1,600 bytes, and the archive hands a long one over as ONE rejoined record
 * that long. Every buffer that holds words, a wire or a row is sized from
 * these: a 400-byte wire cut a 519-byte message at "The raspber" and drew it
 * as a second bubble (2026-12-01). tests/native: a_long_message_*. */
#define BODY_MAX 2000                          /* the words */
#define WIRE_MAX (BODY_MAX + 400)              /* the words and the fields */
#define ROW_MAX (2 * WIRE_MAX + 800)           /* an archive or db row, escaped */
#define MSG_JSON_MAX (2 * BODY_MAX + 1000)     /* a bubble to the host, escaped */

typedef struct {
  const char *room;     /* conversation id */
  const char *title;    /* used only when the room does not exist yet */
  const char *mid;      /* the message's id -- REQUIRED, it is the dedup */
  const char *dir;      /* "in" | "out" */
  const char *sender;   /* callsign; "" for a system note */
  const char *body;     /* <= BODY_MAX bytes */
  const char *parent;   /* id this replies to, or "" */
  const char *via;      /* bearer as the host spells it, or "" */
  const char *auth;     /* "verified" or "" */
  const char *rid;      /* 1:1 receipt id, or "" */
  const char *status;   /* "sent" | "delivered" | "read" | "" */
  unsigned long long ts;/* sender epoch; 0 = now */
  int enc;              /* body travelled sealed */
  int obf;              /* carries an xr: field (9.2.1): tap to reveal */
  int sys;              /* a system note, not words */
  int replay;           /* archive refill: store only -- no unread, no notify */
  const char *path;     /* section 13 relay chain (`via:` on the wire), or NULL:
                           who carried it here. Shown in the info dialog; live
                           only, not stored. */
  const char *origin;   /* the radio or the network it came from, in words
                           ("APRS \xc2\xb7 144.800 MHz"), or NULL */
} room_msg_t;

/* Open the index, create the schema, make sure "#LOCAL" exists. [self] is
 * this station's callsign (a bubble from it renders as ours). */
void room_init(const char *self);
void room_destroy(void);
/* Opens the index if it did not open at start; 1 when it opened now. */
int room_reopen(void);

/* A row for [id] in the index, created if missing. 1 created, 0 existed,
 * -1 refused (an id this wapp cannot render). No UI traffic. */
int room_ensure(const char *id, const char *title);
int room_known(const char *id);
/* An id this wapp can draw: "#..." or a station callsign. */
int room_renderable(const char *id);
int room_shares(const char *id);

/* THE DOOR. 1 stored and shown, 0 filtered or already held, -1 no database. */
int room_admit(const room_msg_t *m);
/* [from] is [to]'s conversation after all: its messages move there as
 * history and it leaves the rail. [title]: [to]'s name if it is new. */
void room_fold(const char *from, const char *to, const char *title);

/* Correcting and withdrawing what was said (XPRS.md 7.8, 10.4.1). Kinds: 0 an
 * author's edit, 1 an author's withdrawal, 2 a moderator's edit, 3 a
 * moderator's removal. 1 kept, 0 already held, -1 nothing could be done. The
 * original is never overwritten: what a message shows is worked out from it and
 * its versions each time it is drawn. */
enum { VER_EDIT = 0, VER_WITHDRAW = 1, VER_MOD_EDIT = 2, VER_MOD_REMOVE = 3 };
int room_version_add(const char *room, const char *root, const char *vid, int kind,
                     const char *sender, unsigned long long ts, const char *body,
                     int enc, const char *rid, const char *status, int srole);
/* The sender of [mid] in [room], 1 if it is held and not withdrawn. */
int room_message_sender(const char *room, const char *mid, char *sender, unsigned cap);
/* Fold in the moderators' acts of closed group [room] from the core. */
void room_moderation_sync(const char *room);
/* Send the versions of [mid] for the Info dialog. */
void room_history(const char *room, const char *mid);
/* A message that waited in the core's outbox for a key now has its real
 * identifier [mid] (sealed when [enc]): move its bubble there. 1 moved. */
int  room_rekey(const char *held, const char *mid, int enc);
/* A message said again, better, in place of the one it replaces (the core's
 * `replaces`): the old row takes the new identifier and words. 1 done. */
int  room_replace(const char *room, const char *old, const char *mid, const char *body);
/* Our messages in [room] still waiting for a key: rows {mid,body}. */
int  room_held(const char *room, char *out, unsigned cap);
/* One stored message and its versions, for the Info page:
 * {"row":{...},"versions":[...]}. 0 when it is not held. */
int  room_info(const char *room, const char *mid, char *out, unsigned cap);
/* We are a moderator or the admin of the open group (the host offers
 * moderation on other people's messages only then). */
void room_set_mod(int mod, int say);

/* Reveal a redacted message in the open room (9.2.1); transient, not stored. */
void room_reveal(const char *mid, const char *text);

/* The user opened [id]: repaint it from the database (clear + newest tail),
 * mark it read. */
void room_open(const char *id);
/* The user left the open conversation (nav_back). */
void room_left(void);
/* The person left the page: every room read, the open room's marks ended. */
void room_page_left(void);
const char *room_open_id(void);
/* Late words (room_admit marks them): the marks of room [id] to the host as
 * ui.convo.marks; [mids] seen (comma separated) drop theirs; the rows from
 * just above [mid] down to the foot; and the message the next room_open
 * should land on (a tapped notification, view "msg:<mid>"). */
void room_marks_emit(const char *id);
void room_seen(const char *id, const char *mids);
void room_around(const char *id, const char *mid);
/* The page before [mid] (TAIL rows), for a host scrolled up to it. */
void room_older(const char *id, const char *mid);
/* The newest rows of a room the list shows, ahead of a tap (room.c). */
void room_warm(const char *id);
void room_jump_to(const char *mid);
/* User action: make [id] exist, focus it on screen and paint it. */
void room_start(const char *id, const char *title);

/* Paint the whole view: the rail, one row per room, the blocked set, the
 * unread total. Called once at start by every engine. */
void room_hydrate(void);
/* Redraw the rail alone (the set or its order changed). */
void room_rail(void);
/* The Local room's switch in Settings. Off = off the rail, not counted. */
void room_set_local_enabled(int on);

void room_react(const char *id, const char *mid, const char *who, int remove, int mine);
/* Remember which room a 1:1 we sent belongs to, so a later tick finds it. */
void room_tx_note(const char *rid, const char *room);
void room_status(const char *rid, const char *state);
void room_close(const char *id);
/* The person archived [id] (on=1) or brought it back (on=0). */
void room_archive(const char *id, int on);
int room_mark_read(const char *id);
/* A room's notifications switch: 1 when a new message here notifies and
 * counts in the launcher badge (default: every room but the Global one). */
int  room_notifies(const char *id);
int  room_set_notify(const char *id, int on);
/* The person deleted [id]: its messages go, and nothing older than this
 * moment comes back from an archive refill. The Local room stays on the
 * rail, empty; any other conversation leaves the index until it is used
 * again. */
void room_delete(const char *id);
void room_forget(const char *id);
int room_ids(char *out, unsigned cap);
/* What was said in [id] from [from] to before [to] (0, 0: ever), newest first:
 * rows {mid,dir,sender,ts,body}, the words cut short. How many bytes, 0 none. */
int room_said(const char *id, unsigned long long from, unsigned long long to,
              unsigned max, char *out, unsigned cap);
void room_set_hint(const char *id, const char *line);
void room_unhint(const char *id, const char *line);
/* room_version_add's [srole] for a correction that waits for its message
 * instead of standing in for it. */
#define VER_WAITS 99
int room_carried_by(const char *room, const char *mid, const char *path,
                    unsigned long long ts, char *from, unsigned cap);
int room_joinreq_add(const char *gid, const char *call, const char *body,
                     long long mts);
void room_joinreq_del(const char *gid, const char *call);
int room_joinreq_list(const char *gid, char *out, unsigned cap);
int room_kids_list(const char *parent, char *out, unsigned cap);
/* The Archived screen's list (people field "archived"). */
void room_archived_publish(void);
/* The conversations whose id or title contains [q], as one people-field
 * section ("Chats") written into [out], or an empty string when none match. */
void room_search_section(const char *q, char *out, unsigned cap);
void room_search_messages(const char *q, char *out, unsigned cap);

int  room_set_private(const char *id, int on);
int  room_is_private(const char *id);
void room_hide(const char *id, const char *mid);
void room_set_title(const char *id, const char *title);
/* Whether this station cannot write in [id] now (a member of a group closed
 * to new posts, XPRS.md 10.4.2). The wapp's groups know; main.c answers. */
int room_no_post(const char *id);
/* State [id]'s row to the host again, after something on it changed. */
void room_restate(const char *id);
void room_bump(const char *id);
/* One more unread in [id] for something that waits for an answer. */
void room_unread_add(const char *id);
void room_bump_idle(const char *id);
unsigned long long room_max_ts(const char *id);

int  is_blocked(const char *call);
/* main.c: opening a 1:1 with somebody blocked says so and offers Unblock. */
void blocked_offer(const char *room);
int  block_add(const char *call);      /* 1 blocked now, 0 no change */
int  block_remove(const char *call);
void blocked_publish(void);

/* Mentions (XPRS.md 7.5.2) and group names (7.5.3): whether a message names
 * this person, the callsigns whose mentions are muted (`ui.chat.mutes`),
 * and the composer's completions for an `@` / `#` word (`ui.chat.suggest`). */
int  mentions_me(const char *body);
int  mention_muted(const char *call);
int  mention_mute_set(const char *call, int on);   /* 1 changed, 0 not */
void mutes_publish(void);
void room_suggest(const char *room, const char *q);

/* Where [id] hangs on the rail: a folder inside a closed group (XPRS.md
 * 10.2) writes its parent's room id into [parent] and returns how deep it
 * sits below its root; any other room returns 0 with [parent] empty.
 * Defined in main.c, which holds the core's answer. */
int room_tree(const char *id, char *parent, unsigned cap);
/* [id] is a folder of [parent] (the core's `in`): kept on its row, and the
 * parent's own row made so the folder has somewhere to hang. */
void room_set_parent(const char *id, const char *parent);

/* May this station add a folder below room [id] (the admin of a closed
 * group not yet five levels deep)? Stated on its rail entry as `nest`, so the host
 * offers "New folder" there. Defined in main.c. */
int room_may_nest(const char *id);

/* Does [id] have a page of its own to open (a closed group's members, name
 * and picture)? Stated on its rail entry as `page`. Defined in main.c. */
int room_has_page(const char *id);

/* Is [id] a Telegram group's room that folds into the XPRS group stating it
 * (its words are that group's conversation)? Left off the rail and out of
 * search. Defined in main.c. */
int room_folded(const char *id);
/* The room [id] is shown inside (see room_folded), into [out]; 0 for none. */
int room_fold_into(const char *id, char *out, unsigned cap);

/* Shared with main.c */
void fmt_time_at(char *b, unsigned long long epoch);
/* YYYY-MM-DD in the reader's local time, for the host's day separators. */
void fmt_date_at(char *b, unsigned long long epoch);
void log1(const char *line);

#endif /* CHAT_ROOM_H */
