/*
 * alert.h -- the packets of XPRS.md 24, 25 and 25.3, built and read, and
 * what a receiver shows of them. Pure, like util.c.
 *
 * An alert is no new type: a t:warning (with sev:) or a t:info, posted with
 * scope:local and until:, and withdrawn by naming it (25.2) with the same
 * until: (25.3). The wapp builds the packet's JSON form (XPRS.md 4.10) and
 * the core writes, signs and airs the wire; a wapp never reads or writes the
 * wire text. A builder still counts what the wire will take and refuses
 * anything that would not fit once " sig:" and 60 characters are added.
 */
#ifndef ALERTS_ALERT_H
#define ALERTS_ALERT_H

#define AL_WIRE_MAX       250
#define AL_SIG_ROOM       65
#define AL_WIRE_UNSIGNED  (AL_WIRE_MAX - AL_SIG_ROOM)
/* Room for one packet's JSON form: every value escaped, keys quoted. */
#define AL_PKT_MAX        512

/* A receiver's own end for a warning or notice that names none (25.1): a
 * day. Somebody else's packet with no until: is not a standing alert, and a
 * queue reported at eight is not still news at midnight. */
#define AL_DEFAULT_LIFE   86400ULL

typedef struct {
    char id[7];
    char type[8];                 /* warning | info */
    char from[16];
    char kind[12];
    char sev[8];                  /* a warning's; empty for a notice */
    char pos[28], rad[12];
    char scope[12];
    char m[160];
    unsigned long long ts, since, until;   /* epochs; until 0 = unstated */
    char edit[7];                 /* edit:<id> of the packet, empty for an original */
    int  withdrawn;
    int  mine;
    int  edited;                  /* a later version of the author's is shown */
    unsigned long long ts0;       /* when the original was written */
} al_alert_t;

/* What a row of the list is right now. */
enum { AL_GONE = 0, AL_PLANNED = 1, AL_NOW = 2 };

/* The durations the Post screen offers, in seconds: 1d 2d 1w 1m 6m 1y.
 * 0 for anything else. */
unsigned long long al_duration(const char *name);

/* Is [kind] one of section 24's (warning) or 25's (info) words? */
int al_kind_ok(const char *type, const char *kind);
/* Is [sev] one of watch, warning, danger? */
int al_sev_ok(const char *sev);

/* {"t":<type>,"f":<me>,["pos","rad",]"kind",["sev",]"scope":"local","ts",
 * "until",["m"]}: the packet's JSON form, for hal_xprs_send. [pos] and [rad]
 * may be empty. Returns the JSON's length, -1 when the wire would not fit
 * signed (or the JSON not in [cap]), -2 when a word is not the spec's. */
int al_build(char *out, unsigned cap, const char *me, const char *type,
             const char *kind, const char *sev, const char *pos,
             const char *rad, unsigned long long now,
             unsigned long long until, const char *m);

/* The same alert as a correction of [edit], the original's identifier (7.8.1):
 * the packet repeats whole with edit:<id> added, and its twelve bytes count
 * against the limit. -1 when it would not fit signed, -2 for a bad word. */
int al_build_edit(char *out, unsigned cap, const char *me, const char *type,
                  const char *kind, const char *sev, const char *pos,
                  const char *rad, unsigned long long now,
                  unsigned long long until, const char *m, const char *edit);

/* {"t":<type>,"f":<me>,"scope":"local","ts","until","r":<id>,
 * "remove":<type>} (25.2, 25.3), the same JSON form. */
int al_build_withdraw(char *out, unsigned cap, const char *me,
                      const char *type, const char *id,
                      unsigned long long now, unsigned long long until);

/* Read a heard packet: a row carrying "packet" (the core's parse, XPRS.md
 * 4.10) or that packet object itself. 1: an alert, in [a], with a->id left
 * for the caller (the host's section 5 id). 2: a withdrawal, the id it names
 * in a->id and its author in a->from. 0: neither. */
int al_parse(const char *pkt, al_alert_t *a);

/* A string member of the row itself (id, sig, ...), never one of its
 * packet's: a flat scan finds the packet's sig: before the row's verdict. */
int al_row_get(const char *row, const char *key, char *out, unsigned cap);

/* The text of a row's "packet" object (or of [row] when it is a packet
 * object itself) into [out]: its length, 0 when none or it does not fit. */
int al_pkt_of(const char *row, char *out, unsigned cap);

/* The packet object [pkt] less its member [key] into [out]: its length, 0
 * when it is not an object or does not fit. */
int al_pkt_without(const char *pkt, const char *key, char *out, unsigned cap);

/* AL_NOW, AL_PLANNED (since: still ahead) or AL_GONE (withdrawn, or past
 * its until:, or past a day when it named none). [now] 0 is "no clock":
 * then nothing is gone by time. */
int al_state(const al_alert_t *a, unsigned long long now);

/* "2 days", "5 hours", "20 minutes". */
void al_span(char *out, unsigned cap, unsigned long long seconds);

/* "Thu 17 Oct, 15:16": [epoch] in the zone [offset_min] east of UTC. */
void al_when(char *out, unsigned cap, unsigned long long epoch, int offset_min);

/* "3 days left", "2 hours left", "ended": the time to [until] from [now]. */
void al_left(char *out, unsigned cap, unsigned long long now,
             unsigned long long until);

/* Degrees times 1e7 as "38.7071", four places, which is eleven metres. */
void al_deg(char *out, unsigned cap, long v);

#endif
