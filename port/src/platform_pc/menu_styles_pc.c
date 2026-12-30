/*
 * menu_styles_pc.c - main menu designs 1..3 (ui_styles.h): ring, side list and grid. 640x480 RGBA overlays
 * blended over the field. The parts that do not depend on the selection are kept, so moving the cursor only
 * redraws two items.
 */
#include "ui_styles.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define W 640
#define H 480
#define SLOTS 8
#define RETIRE 7      /* only exists in the Safari Zone, the contests...: hidden when it cannot be used */

static const uint32_t k_color[SLOTS] = {
    UI_RGB(222, 66, 64), UI_RGB(238, 108, 60), UI_RGB(228, 152, 34), UI_RGB(146, 96, 214),
    UI_RGB(38, 158, 126), UI_RGB(46, 134, 214), UI_RGB(106, 118, 142), UI_RGB(188, 78, 122),
};

#define TXT  UI_RGB(240, 243, 250)
#define SOFT UI_RGB(178, 186, 206)

static uint32_t lighter(uint32_t c, int p) { return ui_mix(c, UI_WHITE, p); }
static bool usable(const MnView *v, int i) { return (v->avail >> i & 1) != 0; }
static bool shown(const MnView *v, int i) { return i != RETIRE || usable(v, i); }
/* the game's own label, except the card: there it is only the player's name */
static const char *name_of(const MnView *v, int i) { return i == 4 ? (v->pt ? "CARTÃO" : "CARD") : v->labels[i]; }

static void money_text(unsigned m, char *out, size_t n) {   /* 10360 -> ₽ 10.360 */
    if (m >= 1000) snprintf(out, n, "₽ %u.%03u", m / 1000, m % 1000);
    else snprintf(out, n, "₽ %u", m);
}

static void badges_text(const MnView *v, char *out, size_t n) {
    int b = v->info->badges;
    snprintf(out, n, v->pt ? (b == 1 ? "%d insígnia" : "%d insígnias") : (b == 1 ? "%d badge" : "%d badges"), b);
}

/* two lines about a slot: what it is for, and something current */
static void describe(const MnView *v, int i, char *l1, char *l2, size_t n) {
    static const char *const what[2][SLOTS] = {
        { "Seen and caught Pokémon", "Team, items and Summary", "Items, Balls and TMs", "Map, phone and radio", "Your trainer card", "Save your progress", "Text, sound and battle", "Leave this place" },
        { "Pokémon vistos e capturados", "Equipe, itens e Resumo", "Itens, Balls e TMs", "Mapa, telefone e rádio", "Seu cartão de treinador", "Guarde seu progresso", "Texto, som e batalha", "Sair deste lugar" },
    };
    const MnInfo *f = v->info;
    snprintf(l1, n, "%s", what[v->pt][i]);
    l2[0] = '\0';
    switch (i) {
    case 0: snprintf(l2, n, v->pt ? "%d capturados" : "%d caught", f->dexOwn); break;
    case 1: if (f->party > 0) snprintf(l2, n, "%s  Lv. %d", f->lead, f->leadLv); break;
    case 2: money_text(f->money, l2, n); break;
    case 4: badges_text(v, l2, n); break;
    case 5: snprintf(l2, n, v->pt ? "Tempo: %d:%02d" : "Time: %d:%02d", f->hours, f->minutes); break;
    }
}

/* ------------------------------------------------------------------ 1: ring */
#define CX 320
#define CY 236
#define RAD 162

static void ring_pos(int i, float *x, float *y) {
    float a = (float)i * 0.78539816f;
    *x = CX + sinf(a) * RAD * 1.08f;
    *y = CY - cosf(a) * RAD;
}

static void ring_item(UiCv *cv, const MnView *v, int i, bool sel) {
    float x, y;
    ring_pos(i, &x, &y);
    bool ok = usable(v, i);
    uint32_t c = k_color[i];
    if (sel) {
        ui_glow(cv, x - 46, y - 46, 92, 92, 46, 16, ui_alpha(c, 170));
        ui_disc(cv, x, y, 46, UI_WHITE);
        ui_box(cv, x - 41, y - 41, 82, 82, 41, lighter(c, 18), c);
        ui_icon(cv, i, x, y, 40, UI_WHITE);
        return;
    }
    ui_glow(cv, x - 36, y - 34, 72, 72, 36, 9, UI_RGBA(0, 0, 0, 120));
    ui_box(cv, x - 36, y - 36, 72, 72, 36, UI_RGBA(48, 55, 74, 244), UI_RGBA(28, 32, 46, 244));
    ui_ring(cv, x, y, 36, 3, ok ? c : UI_RGBA(120, 128, 148, 120));
    ui_icon(cv, i, x, y, 32, ok ? TXT : UI_RGBA(200, 206, 220, 80));
}

static void ring_label(UiCv *cv, const MnView *v, int i) {
    float x, y;
    ring_pos(i, &x, &y);
    ui_text_shadow(cv, (int)x, (int)y + 50, name_of(v, i), 15, 0, usable(v, i) ? UI_WHITE : UI_RGBA(255, 255, 255, 110), UI_RGBA(0, 0, 0, 190));
}

static void ring_static(UiCv *cv, const MnView *v) {
    for (int y = 0; y < H; y++)        /* the field darkens towards the middle, where the menu is */
        for (int x = 0; x < W; x++) {
            float dx = (x - CX) / 300.f, dy = (y - CY) / 270.f, d = dx * dx + dy * dy;
            cv->px[y * W + x] = UI_RGBA(8, 10, 20, d >= 1.f ? 92 : (int)(92 + 84 * (1.f - d)));
        }
    for (int i = 0; i < SLOTS; i++)
        if (shown(v, i)) ring_item(cv, v, i, false);
}

static void ring_hub(UiCv *cv, const MnView *v) {
    char l1[64], l2[64];
    bool sel = v->sel >= 0;
    uint32_t c = sel ? k_color[v->sel] : UI_RGB(120, 130, 156);
    if (sel) {   /* pointer towards the choice */
        float a = (float)v->sel * 0.78539816f, s = sinf(a), k = -cosf(a);
        ui_tri(cv, CX + s * 103, CY + k * 103, CX + s * 78 - k * 13, CY + k * 78 + s * 13, CX + s * 78 + k * 13, CY + k * 78 - s * 13, c);
    }
    ui_glow(cv, CX - 84, CY - 82, 168, 168, 84, 14, UI_RGBA(0, 0, 0, 130));
    ui_box(cv, CX - 84, CY - 84, 168, 168, 84, UI_RGB(38, 43, 60), UI_RGB(22, 25, 37));
    ui_ring(cv, CX, CY, 84, 5, c);
    if (!sel) {
        money_text(v->info->money, l1, sizeof l1);
        badges_text(v, l2, sizeof l2);
        ui_text(cv, CX, CY - 24, v->info->name, ui_fit(v->info->name, 24, 136), 0, UI_WHITE);
        ui_text(cv, CX, CY + 6, l1, 17, 0, UI_GOLD);
        ui_text(cv, CX, CY + 30, l2, 15, 0, SOFT);
        return;
    }
    describe(v, v->sel, l1, l2, sizeof l1);
    int n = ui_wrap(NULL, 0, 0, 128, 2, 19, l1, 15, 0), y = CY - (l2[0] != '\0' ? 34 : 22);
    ui_text(cv, CX, y, name_of(v, v->sel), ui_fit(name_of(v, v->sel), 24, 138), 0, UI_WHITE);
    if (n == 1) ui_text(cv, CX, y + 30, l1, 15, 0, SOFT);
    else {       /* two centred lines */
        const char *cut = l1;
        for (const char *p = l1; *p != '\0'; p++)
            if (*p == ' ') {
                char t[64];
                memcpy(t, l1, (size_t)(p - l1));
                t[p - l1] = '\0';
                if (ui_text_w(t, 15) <= 128) cut = p;
            }
        char t[64];
        memcpy(t, l1, (size_t)(cut - l1));
        t[cut - l1] = '\0';
        ui_text(cv, CX, y + 27, t, 15, 0, SOFT);
        ui_text(cv, CX, y + 45, cut + 1, 15, 0, SOFT);
    }
    if (l2[0] != '\0') ui_text(cv, CX, y + (n == 1 ? 56 : 70), l2, ui_fit(l2, 17, 120), 0, UI_GOLD);
}

/* ------------------------------------------------------------------ 2: side list */
#define LX 412
#define LW 216

static void list_row_at(const MnView *v, int i, int *y, int *h) {
    int n = shown(v, RETIRE) ? 8 : 7;
    *h = n == 8 ? 55 : 63;
    *y = 14 + (452 - n * *h) / 2 + i * *h;
}

static void list_item(UiCv *cv, const MnView *v, int i, bool sel) {
    int y, h;
    list_row_at(v, i, &y, &h);
    int mid = y + h / 2;
    bool ok = usable(v, i);
    uint32_t c = k_color[i];
    if (sel) {
        ui_glow(cv, LX - 14, y + 4, LW + 4, h - 6, 16, 8, UI_RGBA(0, 0, 0, 90));
        ui_box(cv, LX - 14, y + 2, LW + 4, h - 4, 16, lighter(c, 14), c);
        ui_disc(cv, LX + 20, mid, 21, UI_WHITE);
        ui_icon(cv, i, LX + 20, mid, 26, c);
        ui_text(cv, LX + 52, mid, name_of(v, i), ui_fit(name_of(v, i), 24, LW - 74), -1, UI_WHITE);
        return;
    }
    ui_disc(cv, LX + 32, mid, 19, ok ? c : UI_RGB(208, 212, 218));
    ui_icon(cv, i, LX + 32, mid, 22, ok ? UI_WHITE : UI_RGB(240, 242, 245));
    ui_text(cv, LX + 62, mid, name_of(v, i), ui_fit(name_of(v, i), 21, LW - 74), -1, ok ? UI_INK : UI_RGB(172, 177, 186));
}

static void list_static(UiCv *cv, const MnView *v) {
    memset(cv->px, 0, W * H * 4);
    ui_glow(cv, LX, 10, LW, 464, 22, 14, UI_RGBA(0, 0, 0, 120));
    ui_box(cv, LX, 8, LW, 464, 22, UI_RGBA(255, 255, 255, 250), UI_RGBA(236, 239, 243, 250));
    for (int i = 0; i < SLOTS; i++)
        if (shown(v, i)) list_item(cv, v, i, false);
}

static void list_info(UiCv *cv, const MnView *v) {
    char l1[64], l2[64];
    if (v->sel < 0) return;
    describe(v, v->sel, l1, l2, sizeof l1);
    int h = l2[0] != '\0' ? 66 : 42, y = 472 - h, w = ui_text_w(l1, 17), w2 = ui_text_w(l2, 19);
    w = (w > w2 ? w : w2) + 44;
    ui_box(cv, 12, y, w, h, 14, UI_RGBA(32, 37, 52, 236), UI_RGBA(20, 23, 34, 236));
    ui_box(cv, 12, y + 12, 5, h - 24, 2.5f, k_color[v->sel], k_color[v->sel]);
    ui_text(cv, 32, y + 21, l1, 17, -1, TXT);
    if (l2[0] != '\0') ui_text(cv, 32, y + 46, l2, 19, -1, UI_GOLD);
}

/* ------------------------------------------------------------------ 3: grid */
#define GY 250

static void grid_item(UiCv *cv, const MnView *v, int i, bool sel) {
    int x = 13 + (i % 4) * 155, y = GY + 41 + (i / 4) * 93, w = 149, h = 87;
    uint32_t c = k_color[i];
    bool ok = usable(v, i);
    if (!shown(v, i)) {      /* the free place shows the play time (not a button) */
        char b[24];
        snprintf(b, sizeof b, "%d:%02d", v->info->hours, v->info->minutes);
        ui_text(cv, x + w / 2, y + 36, b, 24, 0, SOFT);
        ui_text(cv, x + w / 2, y + 60, v->pt ? "Tempo de jogo" : "Play time", 15, 0, UI_RGB(128, 138, 162));
        return;
    }
    if (sel) {
        x -= 3, y -= 3, w += 6, h += 6;
        ui_glow(cv, x, y, w, h, 17, 10, ui_alpha(c, 170));
        ui_box(cv, x, y, w, h, 17, UI_WHITE, UI_WHITE);
        ui_box(cv, x + 4, y + 4, w - 8, h - 8, 13, lighter(c, 18), c);
        ui_icon(cv, i, x + w / 2.f, y + 35, 40, UI_WHITE);
        ui_text(cv, x + w / 2, y + 72, name_of(v, i), ui_fit(name_of(v, i), 21, w - 20), 0, UI_WHITE);
        return;
    }
    ui_box(cv, x, y, w, h, 14, UI_RGBA(66, 74, 98, 255), UI_RGBA(48, 54, 74, 255));
    ui_icon(cv, i, x + w / 2.f, y + 34, 32, ok ? lighter(c, 32) : UI_RGB(104, 112, 134));
    ui_text(cv, x + w / 2, y + 68, name_of(v, i), ui_fit(name_of(v, i), 19, w - 16), 0, ok ? TXT : UI_RGB(124, 132, 154));
}

static void grid_static(UiCv *cv, const MnView *v) {
    char b[48];
    memset(cv->px, 0, W * H * 4);
    ui_glow(cv, 0, GY, W, H - GY + 40, 22, 16, UI_RGBA(0, 0, 0, 130));
    ui_box(cv, 0, GY, W, H - GY + 40, 22, UI_RGBA(38, 43, 60, 248), UI_RGBA(22, 25, 37, 248));
    int w = ui_text(cv, 24, GY + 21, v->info->name, 19, -1, UI_WHITE);
    badges_text(v, b, sizeof b);
    ui_disc(cv, 24 + w + 15, GY + 21, 2.5f, UI_RGB(120, 130, 156));
    ui_text(cv, 24 + w + 30, GY + 21, b, 17, -1, SOFT);
    money_text(v->info->money, b, sizeof b);
    ui_text(cv, W - 24, GY + 21, b, 19, 1, UI_GOLD);
    for (int i = 0; i < SLOTS; i++) grid_item(cv, v, i, false);
}

/* ------------------------------------------------------------------ */
void mn_style_draw(int style, const MnView *v, uint32_t *out) {
    static uint32_t s_static[W * H];
    static struct { int style; unsigned avail; char labels[SLOTS][32]; MnInfo info; bool pt; } s_key, key;
    memset(&key, 0, sizeof key);
    key.style = style, key.avail = v->avail, key.info = *v->info, key.pt = v->pt;
    memcpy(key.labels, v->labels, sizeof key.labels);
    if (memcmp(&key, &s_key, sizeof key) != 0) {
        UiCv st = { s_static, W, H };
        if (style == MN_RING) ring_static(&st, v);
        else if (style == MN_LIST) list_static(&st, v);
        else grid_static(&st, v);
        s_key = key;
    }
    UiCv cv = { out, W, H };
    memcpy(out, s_static, sizeof s_static);
    int s = v->sel;
    if (style == MN_RING) {
        for (int i = 0; i < SLOTS; i++)      /* the chosen one has its name in the middle */
            if (i != s && shown(v, i)) ring_label(&cv, v, i);
        if (s >= 0) ring_item(&cv, v, s, true);
        ring_hub(&cv, v);
    } else if (style == MN_LIST) {
        if (s >= 0) list_item(&cv, v, s, true);
        list_info(&cv, v);
    } else if (s >= 0) {
        grid_item(&cv, v, s, true);
    }
}
