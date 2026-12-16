/*
 * Karma's banners, drawn in her script: a blank card of the design (the
 * framed portrait of a mood above the empty dialog box, 576 x 624, the
 * shape a phone shows whole in a Telegram chat), the
 * label and the message written into the box in whatever language, and
 * the whole encoded as a JPEG for Telegram's sendPhoto.
 *
 * Colours and fonts are the design's (banner.css); gen_assets.py draws the
 * card. The label in IBM Plex Mono 15 px tracked 2.4 px, the message in
 * DotGothic16 28 px on 37 px lines, wrapped at the box, at most five lines,
 * centred in the box, an ellipsis when it does not fit. The glyphs come
 * rasterised from the fonts at build time (gen_assets.py), so drawing is
 * blending alpha masks: no font engine in the module.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "banner.h"
#include "../banner_assets.h"

#include "../vendor/stb_image.h"
#include "../vendor/stb_image_write.h"

#define W KB_W
#define H KB_H
#define TEXT_LEFT 50
#define TEXT_RIGHT 526
#define LABEL_TOP 368
#define BODY_TOP 390
#define BODY_BOTTOM 578
#define MSG_LINE 37
#define MSG_SIZE 28
#define LABEL_TRACK64 154 /* 2.4 px */
#define MAX_LINES ((BODY_BOTTOM - BODY_TOP) / MSG_LINE)

static const uint8_t TEXT_RGB[3] = {245, 237, 230};  /* #F5EDE6 */
static const uint8_t LABEL_RGB[3] = {232, 147, 90};  /* #E8935A */

typedef struct {
    const kb_glyph *g;
    int n;
    const uint8_t *alpha;
} font_t;

static const font_t MSG = {kb_msg_glyphs, KB_MSG_COUNT, kb_msg_alpha};
static const font_t LABEL = {kb_label_glyphs, KB_LABEL_COUNT, kb_label_alpha};

/* The next code point of UTF-8 [s] at *i; a broken byte reads as '?'. */
static uint32_t next_cp(const char *s, int *i)
{
    const uint8_t *u = (const uint8_t *)s + *i;
    uint32_t c = u[0];
    int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
    if (n == 0) { (*i)++; return '?'; }
    if (n == 1) { (*i)++; return c; }
    c &= 0xFF >> (n + 1);
    for (int k = 1; k < n; k++) {
        if ((u[k] & 0xC0) != 0x80) { (*i)++; return '?'; }
        c = (c << 6) | (u[k] & 0x3F);
    }
    *i += n;
    return c;
}

static const kb_glyph *glyph(const font_t *f, uint32_t cp)
{
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (f->g[mid].cp == cp) return &f->g[mid];
        if (f->g[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
    }
    return cp == '?' ? &f->g[0] : glyph(f, '?');
}

/* Width in 1/64 px of [n] bytes of [s]. */
static int32_t width64(const font_t *f, const char *s, int n)
{
    int32_t w = 0;
    for (int i = 0; i < n;) w += glyph(f, next_cp(s, &i))->adv64;
    return w;
}

static void blend(uint8_t *img, int x0, int y0, const font_t *f, const kb_glyph *g,
                  const uint8_t rgb[3])
{
    const uint8_t *a = f->alpha + g->at;
    for (int y = 0; y < g->h; y++) {
        int py = y0 + g->oy + y;
        if (py < 0 || py >= H) continue;
        for (int x = 0; x < g->w; x++) {
            int px = x0 + g->ox + x;
            unsigned al = a[y * g->w + x];
            if (px < 0 || px >= W || al == 0) continue;
            uint8_t *p = img + (py * W + px) * 3;
            for (int c = 0; c < 3; c++) p[c] = (uint8_t)((p[c] * (255 - al) + rgb[c] * al) / 255);
        }
    }
}

/* Draw [n] bytes of [s] with the pen at (x64/64, y); [track64] after each. */
static void draw(uint8_t *img, const font_t *f, const char *s, int n, int32_t x64, int y,
                 int32_t track64, const uint8_t rgb[3])
{
    for (int i = 0; i < n;) {
        const kb_glyph *g = glyph(f, next_cp(s, &i));
        blend(img, (int)((x64 + 32) / 64), y, f, g, rgb);
        x64 += g->adv64 + track64;
    }
}

typedef struct { const char *s; int n; } span_t;

/* [msg] wrapped at the box, as render_pillow does: words on spaces, a
 * newline starts a line, a word wider than the box stands alone. */
static int wrap(const char *msg, span_t *lines, int cap)
{
    const int32_t max = (TEXT_RIGHT - TEXT_LEFT) * 64;
    int count = 0;
    const char *p = msg;
    for (;;) {
        const char *end = p;
        while (*end && *end != '\n') end++;
        const char *ls = 0, *le = 0, *q = p;
        for (;;) {
            const char *we = q;
            while (we < end && *we != ' ') we++;
            if (!ls) {
                ls = q;
                le = we;
            } else if (width64(&MSG, ls, (int)(we - ls)) <= max) {
                le = we;
            } else {
                if (count >= cap) return count;
                lines[count++] = (span_t){ls, (int)(le - ls)};
                ls = q;
                le = we;
            }
            if (we >= end) break;
            q = we + 1;
        }
        if (count >= cap) return count;
        lines[count++] = (span_t){ls, (int)(le - ls)};
        if (!*end) return count;
        p = end + 1;
    }
}

typedef struct { uint8_t *b; int n, cap; } buf_t;

static void put(void *ctx, void *data, int size)
{
    buf_t *o = ctx;
    if (o->n + size > o->cap) {
        int cap = o->cap ? o->cap * 2 : 65536;
        while (cap < o->n + size) cap *= 2;
        uint8_t *b = realloc(o->b, (size_t)cap);
        if (!b) return;
        o->b = b;
        o->cap = cap;
    }
    memcpy(o->b + o->n, data, (size_t)size);
    o->n += size;
}

/* The blank cards, decoded once and kept. Decoding is a good part of a
 * banner, so banner_prepare can be called ahead (in a call of its own) and
 * the banner itself is then only the words and the JPEG. */
static uint8_t *blank[3];

int banner_ready(int mood) { return mood >= 0 && mood <= 2 && blank[mood] != 0; }

int banner_prepare(int mood)
{
    if (mood < 0 || mood > 2) return -1;
    if (blank[mood]) return 0;
    const uint8_t *png = mood == 1 ? kb_blank_happy : mood == 2 ? kb_blank_sad : kb_blank_neutral;
    int len = mood == 1 ? (int)sizeof kb_blank_happy
            : mood == 2 ? (int)sizeof kb_blank_sad
                        : (int)sizeof kb_blank_neutral;
    int w, h, ch;
    uint8_t *b = stbi_load_from_memory(png, len, &w, &h, &ch, 3);
    if (!b) return -1;
    if (w != W || h != H) { stbi_image_free(b); return -1; }
    blank[mood] = b;
    return 0;
}

int banner_jpeg(int mood, const char *label, const char *msg, uint8_t **out, int *out_len)
{
    *out = 0;
    *out_len = 0;
    const uint8_t *png = mood == BANNER_HAPPY ? kb_blank_happy
                       : mood == BANNER_SAD   ? kb_blank_sad
                                              : kb_blank_neutral;
    int len = mood == BANNER_HAPPY ? (int)sizeof kb_blank_happy
            : mood == BANNER_SAD   ? (int)sizeof kb_blank_sad
                                   : (int)sizeof kb_blank_neutral;
    int mi = mood == BANNER_HAPPY ? 1 : mood == BANNER_SAD ? 2 : 0;
    (void)png; (void)len;
    if (banner_prepare(mi) != 0) return -1;
    uint8_t *img = malloc((size_t)W * H * 3);
    if (!img) return -1;
    memcpy(img, blank[mi], (size_t)W * H * 3);

    if (label && *label) {
        draw(img, &LABEL, label, (int)strlen(label), TEXT_LEFT * 64, LABEL_TOP, LABEL_TRACK64,
             LABEL_RGB);
    }

    span_t lines[MAX_LINES + 1];
    int n = wrap(msg ? msg : "", lines, MAX_LINES + 1);
    static char last[512];
    int cut = n > MAX_LINES;
    if (cut) {
        /* Too long for the box: five lines, the last ending in an ellipsis. */
        n = MAX_LINES;
        span_t l = lines[n - 1];
        int k = l.n < (int)sizeof last - 4 ? l.n : (int)sizeof last - 4;
        while (k > 0 && (l.s[k - 1] == ' ' || l.s[k - 1] == '.' || l.s[k - 1] == ',')) k--;
        memcpy(last, l.s, (size_t)k);
        memcpy(last + k, "\xE2\x80\xA6", 3);
        lines[n - 1] = (span_t){last, k + 3};
    }
    int y = BODY_TOP + ((BODY_BOTTOM - BODY_TOP) - n * MSG_LINE) / 2;
    for (int i = 0; i < n; i++) {
        draw(img, &MSG, lines[i].s, lines[i].n, TEXT_LEFT * 64, y + (MSG_LINE - MSG_SIZE) / 2 - 5,
             0, TEXT_RGB);
        y += MSG_LINE;
    }

    buf_t o = {0, 0, 0};
    int ok = stbi_write_jpg_to_func(put, &o, W, H, 3, img, 85);
    free(img);
    if (!ok || o.n == 0) { free(o.b); return -1; }
    *out = o.b;
    *out_len = o.n;
    return 0;
}
