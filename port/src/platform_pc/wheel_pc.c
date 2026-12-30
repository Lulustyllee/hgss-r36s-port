/*
 * wheel_pc.c - the field SELECT wheel (single-screen build), drawn by the port as a 480x480 RGBA
 * overlay on top of the presented game image (gfx_pc.c blends it, centred on the game screen, so it
 * follows the scale mode / letterbox). The game (start_menu.c) only reports the state: which slot is
 * aimed, which slots are available and their labels (UTF-8, taken from the game messages).
 *
 * Look: a dark translucent disc, 8 anti-aliased ring segments (icon + label each), the aimed one
 * brighter, outlined and slightly bigger, and the aimed option's name in the hub. Icons are small
 * vector shapes (signed distance fields), so no game graphics are extracted or stored.
 *
 * The overlay is re-rendered only when the aim / labels change (a few ms); every other frame it is
 * a single textured quad.
 *
 * That is the original design (style 0); the others cover the whole screen and are drawn by
 * menu_styles_pc.c. The player picks one in the Port menu > Visual ([display] menu_style).
 */
#include "platform_pc.h"
#include "ui_styles.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define S 480
#define CX 240.0f
#define CY 240.0f
#define SLOTS 8
#define DISC_R 236.0f
#define HUB_R 76.0f
#define SEG_RIN 88.0f
#define SEG_ROUT 226.0f
#define HI_RIN 84.0f
#define HI_ROUT 234.0f
#define PI_F 3.14159265f

void pc_font_rows(int cp, uint8_t rows[11]);

static uint32_t s_back[S * S];   /* disc only */
static uint32_t s_norm[S * S];   /* disc + hub + all segments in the normal state */
static uint32_t s_out[S * S];    /* what is shown */
static bool     s_visible;
static int      s_serial;
static int      s_sel = -2;
static unsigned s_avail;
static char     s_labels[SLOTS][32];
static bool     s_built;

/* ---------------------------------------------------------------- pixels */
typedef struct { float r, g, b, a; } Col;   /* straight alpha, 0..255 / 0..1 */

static float clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }

static void unpack(uint32_t p, Col *c) {
    c->r = (float)(p & 255); c->g = (float)(p >> 8 & 255); c->b = (float)(p >> 16 & 255); c->a = (float)(p >> 24) / 255.f;
}
static uint32_t pack(Col c) {
    return (uint32_t)(c.r + .5f) | (uint32_t)(c.g + .5f) << 8 | (uint32_t)(c.b + .5f) << 16 | (uint32_t)(clamp01(c.a) * 255.f + .5f) << 24;
}

/* d = d over (r,g,b) with coverage*alpha a */
static void over(uint32_t *d, float r, float g, float b, float a) {
    if (a <= 0.002f) return;
    Col c;
    unpack(*d, &c);
    float oa = a + c.a * (1.f - a);
    c.r = (r * a + c.r * c.a * (1.f - a)) / oa;
    c.g = (g * a + c.g * c.a * (1.f - a)) / oa;
    c.b = (b * a + c.b * c.a * (1.f - a)) / oa;
    c.a = oa;
    *d = pack(c);
}

/* premultiplied mix of two straight-alpha pixels */
static uint32_t mix(uint32_t pa, uint32_t pb, float t) {
    Col a, b, o;
    unpack(pa, &a);
    unpack(pb, &b);
    float aa = a.a * (1.f - t), ba = b.a * t;
    o.a = aa + ba;
    if (o.a <= 0.0001f) return 0;
    o.r = (a.r * aa + b.r * ba) / o.a;
    o.g = (a.g * aa + b.g * ba) / o.a;
    o.b = (a.b * aa + b.b * ba) / o.a;
    return pack(o);
}

/* ---------------------------------------------------------------- sectors */
static void unit(float deg, float *x, float *y) {
    float a = deg * PI_F / 180.f;
    *x = sinf(a);
    *y = -cosf(a);
}

/* coverage of sector k (centre direction k*45 deg clockwise from north) at pixel centre (px,py) */
static float sector_cov(int k, float px, float py, float rin, float rout, float hg) {
    float dx = px - CX, dy = py - CY, nx, ny;
    float r = sqrtf(dx * dx + dy * dy);
    unit((float)k * 45.f - 67.5f, &nx, &ny);
    float e1 = clamp01(dx * nx + dy * ny - hg + .5f);
    unit((float)k * 45.f + 67.5f, &nx, &ny);
    float e2 = clamp01(dx * nx + dy * ny - hg + .5f);
    return e1 * e2 * clamp01(r - rin + .5f) * clamp01(rout - r + .5f);
}

static void sector_bbox(int k, float rout, int *x0, int *y0, int *x1, int *y1) {
    float mnx = 1e9f, mny = 1e9f, mxx = -1e9f, mxy = -1e9f;
    for (int i = 0; i < 6; i++) {
        float deg = (float)k * 45.f + (float)(i % 3 - 1) * 22.5f, ux, uy;
        float r = i < 3 ? SEG_RIN - 8.f : rout + 2.f;
        unit(deg, &ux, &uy);
        float x = CX + ux * r, y = CY + uy * r;
        if (x < mnx) mnx = x;
        if (x > mxx) mxx = x;
        if (y < mny) mny = y;
        if (y > mxy) mxy = y;
    }
    *x0 = (int)mnx - 3; *x1 = (int)mxx + 4; *y0 = (int)mny - 3; *y1 = (int)mxy + 4;
    if (*x0 < 0) *x0 = 0;
    if (*y0 < 0) *y0 = 0;
    if (*x1 > S) *x1 = S;
    if (*y1 > S) *y1 = S;
}

/* normal: blend onto buf. highlighted: replace what is under the (bigger) shape with the backdrop + hi look */
static void draw_sector(uint32_t *buf, int k, bool hi, bool avail) {
    float rin = hi ? HI_RIN : SEG_RIN, rout = hi ? HI_ROUT : SEG_ROUT, hg = hi ? 1.2f : 2.6f;
    float lw = hi ? 3.2f : 1.4f;
    int x0, y0, x1, y1;
    sector_bbox(k, rout, &x0, &y0, &x1, &y1);
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            float px = x + .5f, py = y + .5f;
            float c = sector_cov(k, px, py, rin, rout, hg);
            if (c <= 0.f) continue;
            float ci = sector_cov(k, px, py, rin + lw, rout - lw, hg + lw);
            float stroke = c - ci;
            if (stroke < 0.f) stroke = 0.f;
            uint32_t *d = &buf[y * S + x];
            if (hi) {
                uint32_t t = s_back[y * S + x];
                over(&t, 242.f, 245.f, 255.f, 0.94f);
                over(&t, 255.f, 196.f, 40.f, stroke);
                *d = mix(*d, t, c);
            } else if (avail) {
                over(d, 12.f, 18.f, 34.f, 0.70f * c);
                over(d, 255.f, 255.f, 255.f, 0.20f * stroke);
            } else {
                over(d, 8.f, 10.f, 18.f, 0.42f * c);
                over(d, 255.f, 255.f, 255.f, 0.07f * stroke);
            }
        }
    }
}

/* ---------------------------------------------------------------- text */
static int next_cp(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    if (p[0] < 0x80) { (*s)++; return p[0]; }
    if ((p[0] & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) { *s += 2; return ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); }
    (*s)++;
    return '?';
}

static int text_len(const char *s) {
    int n = 0;
    while (*s != '\0') { next_cp(&s); n++; }
    return n;
}

static void rect_over(uint32_t *buf, int x, int y, int w, int h, float r, float g, float b, float a) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < S; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < S; i++) over(&buf[j * S + i], r, g, b, a);
}

/* centred at (cxp, cyp), pixel scale fs */
static void text_centered(uint32_t *buf, float cxp, float cyp, const char *s, int fs, Col col, bool shadow) {
    int n = text_len(s), cell = 6 * fs;
    int x = (int)(cxp - n * cell / 2.f + .5f), y = (int)(cyp - 11 * fs / 2.f + .5f);
    for (int pass = shadow ? 0 : 1; pass < 2; pass++) {
        const char *p = s;
        int gx = x;
        while (*p != '\0') {
            uint8_t rows[11];
            pc_font_rows(next_cp(&p), rows);
            for (int r = 0; r < 11; r++)
                for (int c = 0; c < 5; c++)
                    if (rows[r] >> (4 - c) & 1) {
                        if (pass == 0) rect_over(buf, gx + c * fs + fs, y + r * fs + fs, fs, fs, 0.f, 0.f, 0.f, 0.55f * col.a);
                        else rect_over(buf, gx + c * fs, y + r * fs, fs, fs, col.r, col.g, col.b, col.a);
                    }
            gx += cell;
        }
    }
}

/* ---------------------------------------------------------------- icons */
enum { OP_CIRCLE, OP_RRECT, OP_RRING, OP_CAP };
typedef struct { uint8_t type, sub; float a, b, c, d, e, f; } Op;
#define ADD 0
#define SUB 1
#define CIRCLE(s, x, y, r)            { OP_CIRCLE, s, x, y, r, 0, 0, 0 }
#define RRECT(s, x, y, hw, hh, rad)   { OP_RRECT, s, x, y, hw, hh, rad, 0 }
#define RRING(s, x, y, hw, hh, rad, w) { OP_RRING, s, x, y, hw, hh, rad, w }
#define CAP(s, x0, y0, x1, y1, r)     { OP_CAP, s, x0, y0, x1, y1, r, 0 }

static const Op k_dex[] = {
    RRECT(ADD, 0, 0, 17, 22, 3), CIRCLE(SUB, 0, -7, 9), CIRCLE(ADD, 0, -7, 5),
    CAP(SUB, -10, 9, 10, 9, 1.6f), CAP(SUB, -10, 15, 4, 15, 1.6f),
};
static const Op k_ball[] = {
    CIRCLE(ADD, 0, 0, 23), CAP(SUB, -24, 0, 24, 0, 2.6f), CIRCLE(SUB, 0, 0, 9.5f), CIRCLE(ADD, 0, 0, 5.5f),
};
static const Op k_bag[] = {
    RRING(ADD, 0, -11, 8, 7, 4, 3.4f), RRECT(ADD, 0, 6, 20, 15, 5), CAP(SUB, -20, 0, 20, 0, 1.5f), RRECT(SUB, 0, 0, 3.6f, 3.2f, 1.2f),
};
static const Op k_gear[] = {   /* Pokegear: handset with antenna */
    CAP(ADD, 13, -14, 13, -24, 2.2f), CIRCLE(ADD, 13, -25, 3), RRECT(ADD, 0, 4, 21, 17, 4),
    RRECT(SUB, -5, 4, 10, 10, 2), CIRCLE(SUB, 13, -1, 3.6f), CIRCLE(SUB, 13, 9, 3.6f),
};
static const Op k_card[] = {
    RRECT(ADD, 0, 0, 25, 17, 4), RRECT(SUB, -12, -1, 8.5f, 10, 1.5f), CIRCLE(ADD, -12, -4, 3.4f), RRECT(ADD, -12, 5, 6, 3, 1.4f),
    CAP(SUB, 0, -8, 18, -8, 1.5f), CAP(SUB, 0, -1, 18, -1, 1.5f), CAP(SUB, 0, 6, 12, 6, 1.5f),
};
static const Op k_save[] = {
    RRECT(ADD, 0, 0, 21, 21, 4), RRECT(SUB, 3, -13, 11, 6, 1), RRECT(ADD, 8, -13, 2.6f, 3.4f, .6f), RRECT(SUB, 0, 9, 13, 8, 1.5f),
};
static const Op k_opts[] = {
    CIRCLE(ADD, 0, 0, 15), CAP(ADD, 0, 0, 0, -21, 4.6f), CAP(ADD, 0, 0, 0, 21, 4.6f), CAP(ADD, 0, 0, -21, 0, 4.6f),
    CAP(ADD, 0, 0, 21, 0, 4.6f), CAP(ADD, 0, 0, 15, 15, 4.6f), CAP(ADD, 0, 0, -15, 15, 4.6f), CAP(ADD, 0, 0, 15, -15, 4.6f),
    CAP(ADD, 0, 0, -15, -15, 4.6f), CIRCLE(SUB, 0, 0, 7.5f),
};
static const Op k_exit[] = {
    RRING(ADD, -6, 0, 11, 21, 3, 3.6f), RRECT(SUB, 8, 0, 8, 10, 0), CAP(ADD, -4, 0, 21, 0, 2.7f), CAP(ADD, 21, 0, 11, -9, 2.7f), CAP(ADD, 21, 0, 11, 9, 2.7f),
};

#define ICON(a) { a, (int)(sizeof a / sizeof a[0]) }
static const struct { const Op *ops; int n; } k_icons[SLOTS] = {
    ICON(k_dex), ICON(k_ball), ICON(k_bag), ICON(k_gear), ICON(k_card), ICON(k_save), ICON(k_opts), ICON(k_exit),
};

static float sdf(const Op *o, float x, float y) {
    switch (o->type) {
    case OP_CIRCLE: return hypotf(x - o->a, y - o->b) - o->c;
    case OP_CAP: {
        float pax = x - o->a, pay = y - o->b, bax = o->c - o->a, bay = o->d - o->b;
        float h = clamp01((pax * bax + pay * bay) / (bax * bax + bay * bay));
        return hypotf(pax - bax * h, pay - bay * h) - o->e;
    }
    default: {   /* rrect / rring */
        float qx = fabsf(x - o->a) - o->c + o->e, qy = fabsf(y - o->b) - o->d + o->e;
        float d = hypotf(qx > 0 ? qx : 0, qy > 0 ? qy : 0) + (qx > qy ? (qx < 0 ? qx : 0) : (qy < 0 ? qy : 0)) - o->e;
        return o->type == OP_RRING ? fabsf(d) - o->f * .5f : d;
    }
    }
}

static void draw_icon(uint32_t *buf, int slot, float cxp, float cyp, float sc, Col col) {
    const Op *ops = k_icons[slot].ops;
    int n = k_icons[slot].n, ext = (int)(34.f * sc);
    for (int y = (int)cyp - ext; y <= (int)cyp + ext; y++) {
        for (int x = (int)cxp - ext; x <= (int)cxp + ext; x++) {
            if (x < 0 || y < 0 || x >= S || y >= S) continue;
            float lx = (x + .5f - cxp) / sc, ly = (y + .5f - cyp) / sc, cov = 0.f;
            for (int i = 0; i < n; i++) {
                float c = clamp01(.5f - sdf(&ops[i], lx, ly) * sc);
                cov = ops[i].sub ? cov * (1.f - c) : (c > cov ? c : cov);
            }
            over(&buf[y * S + x], col.r, col.g, col.b, cov * col.a);
        }
    }
}

/* ---------------------------------------------------------------- compose */
static void slot_point(int k, float *x, float *y) {
    float ux, uy, r = (SEG_RIN + SEG_ROUT) * .5f + 4.f;
    unit((float)k * 45.f, &ux, &uy);
    *x = CX + ux * r;
    *y = CY + uy * r;
}

static void draw_slot_content(uint32_t *buf, int k, bool hi, bool avail) {
    float px, py;
    slot_point(k, &px, &py);
    Col col = hi ? (Col){ 16.f, 20.f, 40.f, 1.f } : avail ? (Col){ 236.f, 241.f, 250.f, 1.f } : (Col){ 150.f, 158.f, 176.f, 0.40f };
    draw_icon(buf, k, px, py - (hi ? 25.f : 22.f), hi ? 1.14f : 1.0f, col);
    int fs = text_len(s_labels[k]) * 12 <= 118 ? 2 : 1;
    text_centered(buf, px, py + (hi ? 22.f : 20.f), s_labels[k], fs, col, !hi && avail);
}

static void build_static(void) {
    /* backdrop disc */
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            float dx = x + .5f - CX, dy = y + .5f - CY, r = sqrtf(dx * dx + dy * dy);
            float cov = clamp01(DISC_R - r + .5f);
            uint32_t p = 0;
            over(&p, 0.f, 0.f, 0.f, cov * (0.34f + 0.16f * (r / DISC_R)));
            over(&p, 255.f, 255.f, 255.f, clamp01(1.5f - fabsf(r - (DISC_R - 1.f))) * 0.10f);
            s_back[y * S + x] = p;
        }
    }
    memcpy(s_norm, s_back, sizeof s_norm);
    for (int k = 0; k < SLOTS; k++) draw_sector(s_norm, k, false, (s_avail >> k & 1) != 0);
    /* hub */
    for (int y = (int)(CY - HUB_R) - 3; y < (int)(CY + HUB_R) + 4; y++) {
        for (int x = (int)(CX - HUB_R) - 3; x < (int)(CX + HUB_R) + 4; x++) {
            float dx = x + .5f - CX, dy = y + .5f - CY, r = sqrtf(dx * dx + dy * dy);
            over(&s_norm[y * S + x], 6.f, 8.f, 16.f, clamp01(HUB_R - r + .5f) * 0.84f);
            over(&s_norm[y * S + x], 255.f, 255.f, 255.f, clamp01(1.6f - fabsf(r - HUB_R + 1.5f)) * 0.30f);
        }
    }
    for (int k = 0; k < SLOTS; k++) draw_slot_content(s_norm, k, false, (s_avail >> k & 1) != 0);
}

static void compose(void) {
    memcpy(s_out, s_norm, sizeof s_out);
    if (s_sel >= 0 && s_sel < SLOTS && (s_avail >> s_sel & 1)) {
        draw_sector(s_out, s_sel, true, true);
        draw_slot_content(s_out, s_sel, true, true);
        /* hub: gold ring + the aimed option's name */
        for (int y = (int)(CY - HUB_R) - 3; y < (int)(CY + HUB_R) + 4; y++)
            for (int x = (int)(CX - HUB_R) - 3; x < (int)(CX + HUB_R) + 4; x++) {
                float dx = x + .5f - CX, dy = y + .5f - CY, r = sqrtf(dx * dx + dy * dy);
                over(&s_out[y * S + x], 255.f, 196.f, 40.f, clamp01(1.8f - fabsf(r - HUB_R + 1.5f)) * 0.95f);
            }
        const char *name = s_labels[s_sel];
        int fs = text_len(name) * 12 <= 138 ? 2 : 1;
        text_centered(s_out, CX, CY, name, fs, (Col){ 255.f, 255.f, 255.f, 1.f }, true);
    } else {
        for (int y = (int)CY - 6; y < (int)CY + 6; y++)
            for (int x = (int)CX - 6; x < (int)CX + 6; x++) {
                float dx = x + .5f - CX, dy = y + .5f - CY;
                over(&s_out[y * S + x], 255.f, 255.f, 255.f, clamp01(4.5f - sqrtf(dx * dx + dy * dy)) * 0.45f);
            }
    }
    s_serial++;
}

/* ---------------------------------------------------------------- API */
#define FW 640
#define FH 480
static uint32_t s_full[FW * FH];   /* the other designs */
static int      s_style;
static MnInfo   s_info;

void pc_wheel_info(const char *name, unsigned money, int badges, int hours, int minutes, int party, const char *lead, int leadLv, int dexOwn) {
    memset(&s_info, 0, sizeof s_info);   /* compared as bytes by menu_styles_pc.c */
    snprintf(s_info.name, sizeof s_info.name, "%s", name);
    snprintf(s_info.lead, sizeof s_info.lead, "%s", lead);
    s_info.money = money, s_info.badges = badges, s_info.hours = hours, s_info.minutes = minutes;
    s_info.party = party, s_info.leadLv = leadLv, s_info.dexOwn = dexOwn;
}

void pc_wheel_set(int style, int selected, unsigned avail, const char *labels /* 8 x 32 */) {
    bool rebuild = !s_visible || !s_built || style != s_style || avail != s_avail || memcmp(labels, s_labels, sizeof s_labels) != 0;
    s_visible = true;
    if (rebuild) {
        s_style = style;
        s_avail = avail;
        memcpy(s_labels, labels, sizeof s_labels);
        if (style == MN_WHEEL) build_static();
        s_built = true;
    }
    if (rebuild || selected != s_sel) {
        s_sel = selected;
        if (style == MN_WHEEL) {
            compose();
        } else {
            MnView v = { selected, avail, (const char (*)[32])s_labels, &s_info, pc_ui_pt() };
            mn_style_draw(style, &v, s_full);
            s_serial++;
        }
    }
}

void pc_wheel_close(void) {
    s_visible = false;
    s_built = false;
    s_sel = -2;
}

bool pc_wheel_visible(void) { return s_visible; }

const uint32_t *pc_wheel_pixels(int *w, int *h, int *serial) {
    *w = s_style == MN_WHEEL ? S : FW;
    *h = s_style == MN_WHEEL ? S : FH;
    *serial = s_serial;
    return s_style == MN_WHEEL ? s_out : s_full;
}

/* sample for the Port menu, with the player's data once the menu was opened */
void pc_wheel_preview(int style, uint32_t *out) {
    static const char sample[SLOTS][32] = { "POKéDEX", "POKéMON", "BOLSA", "POKéGEAR", "CARTÃO", "SALVAR", "OPÇÕES", "RETIRAR" };
    static const MnInfo info = { "TREINADOR", "TOTODILE", 3000, 1, 4, 13, 3, 14, 12 };
    const bool known = s_labels[0][0] != '\0' && s_info.name[0] != '\0';
    if (style != MN_WHEEL) {
        MnView v = { 1, 0x7F, known ? (const char (*)[32])s_labels : sample, known ? &s_info : &info, pc_ui_pt() || !known };
        mn_style_draw(style, &v, out);
        return;
    }
    char labels[SLOTS][32];
    const int sel = s_sel;
    const unsigned avail = s_avail;
    memcpy(labels, s_labels, sizeof labels);
    if (!known) memcpy(s_labels, sample, sizeof s_labels);
    s_sel = 1, s_avail = 0x7F;
    build_static();
    compose();
    memset(out, 0, FW * FH * sizeof *out);
    for (int y = 0; y < S; y++) memcpy(out + y * FW + (FW - S) / 2, s_out + y * S, S * sizeof *out);
    memcpy(s_labels, labels, sizeof s_labels);
    s_sel = sel, s_avail = avail;
    if (s_visible && s_style == MN_WHEEL) {   /* it was open: put it back */
        build_static();
        compose();
    }
}
