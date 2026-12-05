/*
 * tools.xprs.linkcard — link cards, for any wapp and for the host's chat box.
 *
 * Somebody shares a link. The people who receive it should see what it is
 * (the page's picture, its title, a few words) without their device ever
 * contacting the site: a preview fetched by each reader tells the site who
 * every reader is and where they are. So the card is made ONCE, by the
 * sender, and travels inside the message as the sender's own words plus an
 * ordinary picture (XPRS.md 7.7.7). This add-on provides it.
 *
 * It provides the functionality `link.card` (wapp-interfaces.md 5):
 *
 *   args:   {"url":"https://..."}
 *   result: {"url","title","summary","site","file"}
 *           file is the picture's media token ("file:<sha>.<ext>"), absent
 *           when the page names none or it could not be had
 *   error:  "off: ..."          link cards are switched off here
 *           "refused: ..."      not a public http(s) address
 *           "unreachable: ..."  the page did not answer, or not with 2xx
 *           "nothing: ..."      the page says nothing about itself
 *           "busy: ..."         too many cards being made at once
 *
 * The card itself is made by the core (hal_link_card: xprs_link_cards_io.dart
 * fetches the page and its picture, reads the head, keeps the small preview),
 * the one maker the server edition also answers the web chat page with. This
 * add-on is the switch and the answer: it holds no fetching or reading code
 * of its own any more.
 *
 * No clock: an answer arrives as {"type":"link.card.done","id":N,"result":{}}
 * (performance.md 8.4). The broker opens this add-on headless for a request
 * and closes it after, so nothing runs while nobody shares a link.
 *
 * On screen (System folder): one switch, Link cards on or off.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../hal/xprs_wasm_hal.h"
#include "../sdk/wapp_json.h"

#define SLOTS 8

typedef struct {
    int32_t id;  /* hal_link_card's, 0 when the slot is free */
    sb_t req_id; /* the broker's */
} slot_t;

static slot_t g_slots[SLOTS];

/* ── Switch ──────────────────────────────────────────────────────────── */

static int cards_on(void) {
    char b[4];
    uint32_t n = hal_kv_get("on", 2, b, sizeof(b) - 1);
    return n == 0 || b[0] != '0';
}

static void show_switch(void) {
    const char *v = cards_on() ? "true" : "false";
    sb_t b = {0};
    sb_puts(&b, "{\"type\":\"ui.field.set\",\"field\":\"cards_on\",\"value\":");
    sb_puts(&b, v);
    sb_putc(&b, '}');
    hal_msg_send(sb_str(&b), (uint32_t)b.n);
    sb_free(&b);
}

/* ── Answers ─────────────────────────────────────────────────────────── */

static void answer_error(const char *req_id, size_t n, const char *why, size_t wn) {
    sb_t b = {0};
    sb_puts(&b, "{\"type\":\"widget.response\",\"req_id\":");
    sb_json(&b, req_id, n);
    sb_puts(&b, ",\"error\":");
    sb_json(&b, why, wn);
    sb_putc(&b, '}');
    hal_msg_send(sb_str(&b), (uint32_t)b.n);
    sb_free(&b);
}

/* The card the core made, handed on as the functionality's result. */
static void answer(const char *req_id, size_t rn, const char *res, const char *e) {
    static const char *const keys[] = {"url", "title", "summary", "site", "file"};
    sb_t b = {0};
    sb_puts(&b, "{\"type\":\"widget.response\",\"req_id\":");
    sb_json(&b, req_id, rn);
    sb_puts(&b, ",\"result\":{");
    int first = 1;
    for (int i = 0; i < 5; i++) {
        sb_t v = {0};
        if (j_str(j_get(res, e, keys[i]), e, &v) && (v.n || i < 4)) {
            if (!first) sb_putc(&b, ',');
            first = 0;
            sb_jsonz(&b, keys[i]);
            sb_putc(&b, ':');
            sb_json(&b, sb_str(&v), v.n);
        }
        sb_free(&v);
    }
    sb_puts(&b, "}}");
    hal_msg_send(sb_str(&b), (uint32_t)b.n);
    sb_free(&b);
}

static void start(const char *req_id, size_t rn, const char *url, size_t un) {
    if (!cards_on()) {
        const char *why = "off: link cards are switched off";
        answer_error(req_id, rn, why, strlen(why));
        return;
    }
    slot_t *s = 0;
    for (int i = 0; i < SLOTS; i++)
        if (!g_slots[i].id) { s = &g_slots[i]; break; }
    if (!s) {
        const char *why = "busy: too many cards being made";
        answer_error(req_id, rn, why, strlen(why));
        return;
    }
    s->id = hal_link_card(url, (uint32_t)un);
    sb_putn(&s->req_id, req_id, rn);
}

static void done(int32_t id, const char *res, const char *e) {
    for (int i = 0; i < SLOTS; i++) {
        slot_t *s = &g_slots[i];
        if (!s->id || s->id != id) continue;
        const char *ok = res ? j_get(res, e, "ok") : 0;
        if (ok) ok = j_ws(ok, e);
        if (ok && ok < e && *ok == 't') {
            answer(sb_str(&s->req_id), s->req_id.n, res, e);
        } else {
            sb_t why = {0};
            if (!res || !j_str(j_get(res, e, "error"), e, &why) || !why.n)
                sb_puts(&why, "unreachable: no card");
            answer_error(sb_str(&s->req_id), s->req_id.n, sb_str(&why), why.n);
            sb_free(&why);
        }
        sb_free(&s->req_id);
        s->id = 0;
        return;
    }
}

/* ── Module ──────────────────────────────────────────────────────────── */

void module_init(void) { show_switch(); }

void module_tick(void) {}
int32_t module_tick_interval_ms(void) { return 0; }

static int is(const char *v, const char *e, const char *want) {
    sb_t s = {0};
    int ok = v && j_str(v, e, &s) && strcmp(sb_str(&s), want) == 0;
    sb_free(&s);
    return ok;
}

void module_handle_event(void) {
    static char buf[16384];
    while (hal_msg_available() > 0) {
        uint32_t n = hal_msg_recv(buf, sizeof(buf) - 1);
        if (n == 0) return;
        buf[n] = 0;
        const char *e = buf + n;
        const char *type = j_get(buf, e, "type");
        if (is(type, e, "link.card.done")) {
            done((int32_t)j_num(j_get(buf, e, "id"), e), j_get(buf, e, "result"), e);
            continue;
        }
        if (is(type, e, "widget.request")) {
            sb_t rid = {0}, url = {0};
            j_str(j_get(buf, e, "req_id"), e, &rid);
            const char *args = j_get(buf, e, "args");
            if (args) j_str(j_get(args, e, "url"), e, &url);
            if (!is(j_get(buf, e, "widget"), e, "link.card")) {
                const char *why = "unsupported: not link.card";
                answer_error(sb_str(&rid), rid.n, why, strlen(why));
            } else {
                start(sb_str(&rid), rid.n, sb_str(&url), url.n);
            }
            sb_free(&rid);
            sb_free(&url);
            continue;
        }
        /* The switch: {"command":"cards_apply","fields":{"cards_on":bool}} */
        if (is(j_get(buf, e, "command"), e, "cards_apply")) {
            const char *f = j_get(buf, e, "fields");
            const char *v = f ? j_get(f, e, "cards_on") : 0;
            if (v) {
                v = j_ws(v, e);
                int on = !(v < e && (*v == 'f' || *v == '0'));
                hal_kv_set("on", 2, on ? "1" : "0", 1);
            }
            show_switch();
        }
    }
}

void module_destroy(void) {
    for (int i = 0; i < SLOTS; i++) sb_free(&g_slots[i].req_id);
}
