/*
 * wire.h -- the packets of XPRS.md 11.9 and 11.10, built and read.
 *
 * Pure: no HAL, so the native tests exercise exactly what the wapp runs.
 * No wire text is read or written here (2026-12-08: one codec, in the
 * core). A packet is built in its JSON form (XPRS.md 4.10) for
 * hal_xprs_send, which encodes, signs, splits and airs it, and refuses one
 * that cannot fit; a packet heard arrives already parsed, as the "packet"
 * object of its row.
 */
#ifndef DEVICES_WIRE_H
#define DEVICES_WIRE_H

/* Room for one packet's JSON form, sealed x: included. */
#define DV_PKT_MAX        512
/* A sealed ssid and pass share one command while the body is at most this
 * (11.10): 79 bytes seal to 128 characters of x:. */
#define FW_BODY_ONE_MAX   79

/* ── Strings, no libc ─────────────────────────────────────────────────── */
unsigned dv_len(const char *s);
int      dv_eq(const char *a, const char *b);
int      dv_starts(const char *s, const char *prefix);
void     dv_cpy(char *d, const char *s, unsigned cap);
void     dv_cat(char *d, const char *s, unsigned cap);
void     dv_cat_u(char *d, unsigned long long v, unsigned cap);
char     dv_up(char c);

/* ── Section 5 and section 4.8 ────────────────────────────────────────── */
/* YYYY-MM-DD_HH:MM:SS, UTC. */
void dv_stamp(char *out, unsigned cap, unsigned long long epoch);

/* ── Reading ──────────────────────────────────────────────────────────── */
/* A packet as the host hands it over: [row] is a history row or an event
 * delivery carrying "packet" (or the packet object itself). Values are read
 * with pkt_get (sdk/wapp_xprs.h).
 * dv_pkt_list: its fields as this wapp's own "k:v k:v" list (dv_kv reads
 * it), m:, sig:, via: and any value holding a space left out. 1 when [row]
 * carries a packet.
 * dv_pkt_obj: the packet object's text, braces included, to keep or to
 * hand back to hal_xprs_send. 1 when it fits. */
int dv_pkt_list(const char *row, char *out, unsigned cap);
int dv_pkt_obj(const char *row, char *out, unsigned cap);
/* The same packet under a new ts: (a command said again, 11.4). Its length,
 * -1 when it does not fit [cap]. */
int dv_pkt_restamp(const char *pkt, const char *ts, char *out, unsigned cap);
/* The callsign a key derives to (section 3): the prefix, then the first
 * four characters after "npub1", uppercased (what a station names itself). */
void dv_call_of(const char *npub, const char *prefix, char *out, unsigned cap);
/* Does [call] derive from [npub], whatever its prefix digit? A callsign
 * takes two to five characters of the key, and says itself how many. */
int dv_call_matches(const char *call, const char *npub);

/* ── Building (the JSON form; the host encodes and signs) ─────────────── */
/* Each returns the packet's length, or -1 when it does not fit [cap]. [kv]
 * alternates key and value and ends with a NULL key; an empty value is left
 * out. Keys keep the order given, after t: f: d: ts: (and cmd:). */
int dv_claim(char *out, unsigned cap, const char *me, const char *station,
             const char *ts, const char *my_npub);
int dv_set(char *out, unsigned cap, const char *me, const char *station,
           const char *ts, const char *const *kv);
int dv_sealed(char *out, unsigned cap, const char *me, const char *station,
              const char *ts, const char *x);
/* Any other command word ("zdiag", "zcore", "update") and its fields. */
int dv_cmd(char *out, unsigned cap, const char *me, const char *station,
           const char *ts, const char *cmd, const char *const *kv);
/* A t:request with q:<what> to the station: "policy", "mail" (11.9, 9.12.3). */
int dv_ask(char *out, unsigned cap, const char *me, const char *station,
           const char *ts, const char *what);

/* A sealed body (11.4): `cmd:set` then one `key:value` line per field.
 * [kv] alternates key and value and ends with a NULL key. -1 when a value
 * holds a newline, which the line format cannot carry. */
int dv_body(char *out, unsigned cap, const char *const *kv);

/* Order two firmware versions: <0 when [a] is older than [b], 0 equal, >0
 * newer. Dotted numbers compare as numbers (0.10.0 is after 0.9.1), and a
 * pre-release ranks below its release (0.6.0-beta.9 < 0.6.0); two
 * pre-releases of one version compare by their last number. An empty
 * version is older than any other. */
int dv_ver_cmp(const char *a, const char *b);

/* ── JSON, the little of it the host speaks ───────────────────────────── */
/* Append [s] escaped for a JSON string. */
void dv_jesc(char *d, const char *s, unsigned cap);
/* "key":<value> in flat JSON; strings unescaped just enough (\" \\ \n). */
int dv_json(const char *json, const char *key, char *out, unsigned cap);
/* "key":[..] in flat JSON: the elements joined by ", ", quotes dropped. */
int dv_json_list(const char *json, const char *key, char *out, unsigned cap);
/* "key":{..}: the object's text, braces included, for dv_json to read. */
int dv_json_obj(const char *json, const char *key, char *out, unsigned cap);
/* "key":[{..},{..}]: the n-th object (from 0), braces included. 0 when
 * there is no such element. */
int dv_json_nth(const char *json, const char *key, int n, char *out, unsigned cap);
/* Walk "key":[{..},{..}] once: dv_json_arr finds the array (NULL when
 * absent), dv_json_next copies the object at [p] into [out] and returns
 * where the next one starts, NULL at the end. Linear in the array, where
 * dv_json_nth from 0 to n is quadratic. */
const char *dv_json_arr(const char *json, const char *key);
const char *dv_json_next(const char *p, char *out, unsigned cap);

/* ── The reading half Things brought ──────────────────────────────────── */
/* A decimal, leading digits only; 0 when there are none. */
unsigned long long dv_num(const char *s);
/* This wapp's own "k:v k:v" lists (records it keeps, readings it folds):
 * never a wire. dv_put appends " key:value"; dv_kv reads one value, up to
 * the next space, 1 when found. */
void dv_put(char *list, const char *key, const char *value, unsigned cap);
int  dv_kv(const char *list, const char *key, char *out, unsigned cap);
/* A top-level array: where its elements start, NULL when [json] is not one. */
const char *dv_json_top(const char *json);
/* Copy the string at [p] (a top-level array of strings) into [out] and
 * return where the next one starts, NULL at the end. */
const char *dv_json_next_str(const char *p, char *out, unsigned cap);
/* Standard base64 with padding, null-terminated. Returns the characters
 * written, or 0 when [cap] cannot hold the lot (nothing is written then). */
unsigned dv_b64(const unsigned char *in, unsigned n, char *out, unsigned cap);
/* The other way: decode [in] until its end or a character that is not
 * base64. Returns the bytes written, 0 when they would not fit. */
unsigned dv_b64_dec(const char *in, unsigned char *out, unsigned cap);

#endif

/* The owner's station API (firmware docs/station-api.md): its answers carry
 * `zd:<name>=<part>/<part>,...`. dv_zd_next reads the next item from *p
 * (advancing it): its name, and its raw value (parts still joined by `/`,
 * still escaped). 0 when there is none left. dv_zd_part copies part [idx]
 * of a raw value, unescaped (%XX); 0 when there is no such part. */
int dv_zd_next(const char **p, char *name, unsigned ncap, char *val, unsigned vcap);
int dv_zd_part(const char *val, int idx, char *out, unsigned cap);
/* A byte count as a person reads it: "812 KB", "4.2 MB", "118 GB". */
void dv_bytes_words(unsigned long long b, char *out, unsigned cap);
/* A decimal number at the start of [s], 0 when there is none. */
unsigned long long dv_ull(const char *s);
