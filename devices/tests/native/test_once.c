/* A radio of this device is in the list once, although the archive knows it as a
 * device too: the real radios and the real things behind the real shell. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../../devices.h"

extern int g_ui_attached;
void history_set(const char *key, const char *answer);
void cap_clear(void);
const char *cap_last(const char *s);
void event_push(const char *t, const char *d);

static const char *g_state = "{\"supported\":true,\"radios\":[]}";
int32_t hal_radio_scan(void) { return 1; }
int32_t hal_radio_state(char *o, uint32_t cap)
{
    int32_t n = (int32_t)strlen(g_state);
    if ((uint32_t)n > cap) return -n;
    memcpy(o, g_state, n);
    return n;
}
int32_t hal_radio_set(const char *j, uint32_t n, char *w, uint32_t c) { (void)j; (void)n; (void)w; (void)c; return 0; }
int32_t hal_xprs_post(const char *j, uint32_t n, char *o, uint32_t c) { (void)j; (void)n; (void)o; (void)c; return 0; }

int main(void)
{
    int bad = 0;
    g_ui_attached = 1;
    history_set("\"types\":[\"identity\"]",
                "[{\"id\":\"i1\",\"ts\":1788990000,\"from\":\"X4HACK\",\"type\":\"identity\","
                "\"sig\":\"verified\",\"packet\":{\"t\":\"identity\",\"f\":\"X4HACK\",\"k\":\"npub1hack\",\"nick\":\"HackRF-One\"}}]");
    g_state = "{\"supported\":true,\"radios\":[{\"call\":\"X4HACK\",\"name\":\"HackRF One\",\"model\":\"HackRF One\",\"plugged\":true}]}";
    module_init();
    const char *l = cap_last("\"field\":\"devices\"");
    if (!l || !strstr(l, "Radios on this device") || strstr(l, "HackRF-One")) { bad++; printf("FAILED there from the beginning: %s\n", l ? l : ""); }

    /* Seen before it was plugged in, and plugged in now. */
    g_state = "{\"supported\":true,\"radios\":[]}";
    dv_reset();
    cap_clear();
    module_init();
    l = cap_last("\"field\":\"devices\"");
    if (!l || !strstr(l, "HackRF-One")) { bad++; printf("FAILED known before: %s\n", l ? l : ""); }
    g_state = "{\"supported\":true,\"radios\":[{\"call\":\"X4HACK\",\"name\":\"HackRF One\",\"model\":\"HackRF One\",\"plugged\":true}]}";
    cap_clear();
    event_push("core.radio", "{\"rev\":1}");
    module_handle_event();
    module_tick();
    l = cap_last("\"field\":\"devices\"");
    if (!l || strstr(l, "HackRF-One")) { bad++; printf("FAILED plugged in later: %s\n", l ? l : ""); }
    printf("once: 3 checks, %d failed\n", bad);
    return bad != 0;
}
