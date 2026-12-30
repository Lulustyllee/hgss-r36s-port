/*
 * bmenu_styles_pc.c - battle panel designs 1..3 (ui_styles.h): cards, direct buttons and side list.
 * Everything stays inside the 640x120 panel (the bottom quarter of the screen).
 */
#include "ui_styles.h"

#include <stdio.h>
#include <string.h>

#define W 640
#define H 120

static const uint32_t k_type[18] = {
    UI_RGB(146, 148, 122), UI_RGB(206, 62, 52),  UI_RGB(112, 136, 232), UI_RGB(160, 72, 168), UI_RGB(204, 156, 62), UI_RGB(172, 142, 62),
    UI_RGB(134, 168, 30),  UI_RGB(108, 88, 164), UI_RGB(124, 132, 164), UI_RGB(76, 146, 128), UI_RGB(234, 98, 44),  UI_RGB(58, 128, 234),
    UI_RGB(72, 170, 60),   UI_RGB(222, 168, 12), UI_RGB(238, 82, 128),  UI_RGB(56, 172, 186), UI_RGB(104, 72, 226), UI_RGB(104, 82, 68),
};
static const uint32_t k_main[4] = { UI_RED, UI_ORANGE, UI_GREEN, UI_BLUE };

#define TXT  UI_RGB(238, 241, 248)
#define SOFT UI_RGB(170, 178, 198)
#define GREY UI_RGB(104, 110, 124)
#define DARK UI_RGB(16, 18, 26)

static uint32_t lighter(uint32_t c, int p) { return ui_mix(c, UI_WHITE, p); }
static uint32_t darker(uint32_t c, int p) { return ui_mix(c, DARK, p); }

static uint32_t item_color(const BmView *v, int i) {
    if (v->kind == BMK_FIGHT) return k_type[v->item[i].color % 18];
    if (v->kind == BMK_TARGET) return i == 1 || i == 3 ? UI_RED : UI_BLUE;
    if (v->kind == BMK_MAIN) return k_main[i];
    return i == 0 ? (v->kind == BMK_PAL ? UI_RED : UI_GREEN) : UI_BLUE;
}

static void background(UiCv *cv) {
    ui_box(cv, 0, 0, W, H, 0, UI_RGB(40, 46, 62), UI_RGB(23, 26, 37));
    ui_fill(cv, 0, 0, W, 2, UI_RGB(92, 102, 128));
}

static void mon_icon(UiCv *cv, const uint32_t *mon, int x, int y) {   /* 2x */
    for (int j = 0; j < 64; j++)
        for (int i = 0; i < 64; i++) {
            uint32_t p = mon[(j / 2) * 32 + i / 2];
            if ((p >> 24) != 0 && x + i >= 0 && x + i < W && y + j >= 0 && y + j < H) cv->px[(y + j) * W + x + i] = p;
        }
}

/* 2x2 grid cell of moves (0 1 / 2 3) and of targets (foes 3 1 above, allies 0 2 below) */
static void cell(const BmView *v, int i, int *col, int *row) {
    *col = v->kind == BMK_FIGHT ? i % 2 : (i == 1 || i == 2);
    *row = v->kind == BMK_FIGHT ? i / 2 : (i == 0 || i == 2);
}

static uint32_t pp_color(int pp, int mx, bool onPaper) {
    if (pp == 0) return onPaper ? UI_RGB(208, 38, 38) : UI_RGB(255, 132, 120);
    if (pp * 4 <= mx) return onPaper ? UI_RGB(206, 88, 8) : UI_RGB(255, 178, 96);
    if (pp * 2 <= mx) return onPaper ? UI_RGB(168, 118, 0) : UI_RGB(255, 226, 110);
    return onPaper ? UI_INK : UI_WHITE;
}

/* the message above the buttons; returns the first free line */
static int message_row(UiCv *cv, const BmView *v) {
    if (v->msg == NULL || v->msg[0] == '\0') return 8;
    if (ui_text_w(v->msg, 19) <= 608 && strchr(v->msg, '\n') == NULL) {
        ui_text(cv, 16, 19, v->msg, 19, -1, TXT);
        return 38;
    }
    ui_wrap(cv, 16, 15, 608, 2, 21, v->msg, 17, TXT);
    return 52;
}

/* label in one line, or in two smaller ones */
static void label(UiCv *cv, int x, int ymid, int maxw, const char *s, int size, int align, uint32_t c) {
    int f = ui_fit(s, size, maxw);
    if (ui_text_w(s, f) <= maxw || strchr(s, ' ') == NULL) {
        ui_text(cv, align == 0 ? x + maxw / 2 : x, ymid, s, f, align, c);
        return;
    }
    ui_wrap(cv, x, ymid - 9, maxw, 2, 18, s, 15, c);
}

/* ------------------------------------------------------------------ 1: cards */
/* paper card with a coloured, slanted end like the HP boxes; (strip = width of the coloured part) */
static void card(UiCv *cv, int x, int y, int w, int h, int strip, uint32_t c, bool sel) {
    if (sel) {
        x -= 2, y -= 2, w += 4, h += 4;
        ui_glow(cv, x, y, w, h, 13, 9, ui_alpha(UI_GOLD, 150));
    } else {
        ui_glow(cv, x, y + 2, w, h, 12, 5, UI_RGBA(0, 0, 0, 110));
        c = darker(c, 14);
    }
    uint32_t p0 = sel ? UI_WHITE : UI_RGB(206, 211, 219), p1 = sel ? UI_RGB(236, 239, 242) : UI_RGB(178, 184, 195);
    int slant = h / 6 + 2;
    ui_box(cv, x, y, w, h, 12, p0, p1);
    /* coloured end: rounded on the left, slanted on the right */
    for (int j = 0; j < h; j++) {
        UiCv row = { cv->px + (y + j) * cv->w, cv->w, 1 };
        float edge = strip + slant - (float)slant * 2.f * j / h, in = 0.f;
        if (j < 12) in = 12.f - __builtin_sqrtf(144.f - (11.5f - j) * (11.5f - j));
        if (j >= h - 12) in = 12.f - __builtin_sqrtf(144.f - (j - (h - 12) + .5f) * (j - (h - 12) + .5f));
        ui_box(&row, x + in, 0, edge - in, 1, 0, ui_mix(lighter(c, 16), c, j * 100 / h), ui_mix(lighter(c, 16), c, j * 100 / h));
    }
    if (sel) ui_line_box(cv, x - 1, y - 1, w + 2, h + 2, 13, 4, UI_GOLD);
}

static void cancel_pill(UiCv *cv, const BmView *v) {
    int w = ui_text_w(v->cancel, 21) + 74;
    ui_glow(cv, (W - w) / 2.f, 38, w, 44, 22, 14, UI_RGBA(0, 0, 0, 190));
    ui_box(cv, (W - w) / 2.f, 38, w, 44, 22, lighter(UI_BLUE, 14), UI_BLUE);
    ui_line_box(cv, (W - w) / 2.f, 38, w, 44, 22, 4, UI_GOLD);
    ui_icon(cv, UI_I_BACK, (W - w) / 2 + 28, 60, 22, UI_WHITE);
    ui_text(cv, (W - w) / 2 + 46, 60, v->cancel, 21, -1, UI_WHITE);
}

static void draw_cards(UiCv *cv, const BmView *v) {
    char b[24];
    if (v->kind == BMK_FIGHT || v->kind == BMK_TARGET) {
        for (int pass = 0; pass < 2; pass++)       /* the chosen one last: its glow goes over the others */
            for (int i = 0; i < 4; i++) {
                int col, row;
                bool sel = i == v->sel;
                if (sel != (pass == 1)) continue;
                cell(v, i, &col, &row);
                int x = 9 + col * 315, y = 8 + row * 55, w = 307, h = 49, mid = y + h / 2;
                if (!v->item[i].on) {
                    if (v->kind == BMK_FIGHT) ui_line_box(cv, x, y, w, h, 12, 2, UI_RGBA(255, 255, 255, 26));
                    continue;
                }
                uint32_t c = item_color(v, i);
                int strip = v->kind == BMK_FIGHT ? 94 : 42;
                card(cv, x, y, w, h, strip, c, sel);
                if (v->kind == BMK_TARGET) {
                    ui_icon(cv, UI_I_BALL, x + 22, mid, 26, UI_WHITE);
                    label(cv, x + strip + 20, mid, w - strip - 32, v->item[i].label, 21, -1, UI_INK);
                    continue;
                }
                ui_text(cv, x + 46, mid, v->item[i].type, 15, 0, UI_WHITE);
                snprintf(b, sizeof b, "%d/%d", v->item[i].pp, v->item[i].ppMax);
                int nw = ui_text(cv, x + w - 13, mid, b, 19, 1, pp_color(v->item[i].pp, v->item[i].ppMax, true));
                label(cv, x + strip + 15, mid, w - strip - 15 - 13 - nw - 8, v->item[i].label, 21, -1, UI_INK);
            }
        if (v->sel == -2) cancel_pill(cv, v);
        return;
    }
    int y = message_row(cv, v), h = H - 9 - y, n = v->kind == BMK_MAIN ? 4 : 2;
    int w = n == 4 ? 151 : 306, step = n == 4 ? 156 : 316, strip = n == 4 ? 38 : 42;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) {
            bool sel = i == v->sel;
            if (sel != (pass == 1)) continue;
            int x = (n == 4 ? 11 : 10) + i * step;
            card(cv, x, y, w, h, strip, item_color(v, i), sel);
            ui_icon(cv, v->item[i].icon, x + (n == 4 ? 20 : 22), y + h / 2.f, n == 4 ? 26 : 32, UI_WHITE);
            label(cv, x + strip + 8, y + h / 2, w - strip - 14, v->item[i].label, 21, 0, sel ? UI_INK : UI_RGB(58, 63, 77));
        }
}

/* ------------------------------------------------------------------ 2: direct buttons */
static void push_button(UiCv *cv, float x, float y, float w, float h, uint32_t c, bool gold) {   /* face with a darker lip */
    if (gold) ui_glow(cv, x, y, w, h, 15, 9, ui_alpha(UI_GOLD, 150));
    ui_box(cv, x, y, w, h, 14, darker(c, 34), darker(c, 46));
    ui_box(cv, x, y, w, h - 5, 14, lighter(c, 16), c);
    if (gold) ui_line_box(cv, x - 1, y - 1, w + 2, h + 2, 15, 3, UI_GOLD);
}

static void face_button(UiCv *cv, int x, int y, int w, int h, const char *key, uint32_t c, int icon, const char *text, int size, bool gold) {
    int d = h >= 80 ? 34 : 28, mid = y + (h - 5) / 2;
    push_button(cv, x, y, w, h, c, gold);
    if (h >= 80) {
        ui_icon(cv, icon, x + w / 2.f, y + 33, 40, UI_WHITE);
        int f = ui_fit(text, 24, w - 24 - d - 7), tw = ui_text_w(text, f), x0 = x + (w - d - 8 - tw) / 2;
        ui_badge(cv, x0, y + 74, key, d, UI_WHITE, darker(c, 10));
        ui_text(cv, x0 + d + 8, y + 74, text, f, -1, UI_WHITE);
        return;
    }
    ui_badge(cv, x + 10, mid, key, d, UI_WHITE, darker(c, 10));
    ui_text(cv, x + 10 + d + 8, mid, text, ui_fit(text, size, w - d - 24), -1, UI_WHITE);
}

static void draw_direct(UiCv *cv, const BmView *v) {
    static const char *const key[4] = { "A", "X", "Y", "B" };
    char b[24];
    if (v->kind == BMK_MAIN) {
        /* laid out like the buttons of the handheld: Y left, X above, B below, A right */
        static const short pos[4][4] = { { 494, 8, 138, 104 }, { 348, 8, 138, 49 }, { 186, 36, 154, 49 }, { 348, 63, 138, 49 } };
        for (int i = 0; i < 4; i++)
            face_button(cv, pos[i][0], pos[i][1], pos[i][2], pos[i][3], key[i], item_color(v, i), v->item[i].icon, v->item[i].label, 21, v->armed && i == 3);
        const char *m = v->armed ? (v->pt ? "Aperte B de novo para fugir." : "Press B again to run.") : v->msg != NULL ? v->msg : "";
        int n = ui_wrap(NULL, 0, 0, 164, 4, 24, m, 19, 0);
        if (v->mon != NULL && n <= 2) {
            mon_icon(cv, v->mon, 10, n == 2 ? -4 : 4);
            ui_wrap(cv, 16, n == 2 ? 74 : 88, 164, 4, 24, m, 19, v->armed ? UI_GOLD : TXT);
        } else {
            ui_wrap(cv, 16, 60 - (n - 1) * 12, 164, 4, 24, m, 19, v->armed ? UI_GOLD : TXT);
        }
        return;
    }
    if (v->kind == BMK_FIGHT || v->kind == BMK_TARGET) {
        for (int i = 0; i < 4; i++) {
            int col, row;
            cell(v, i, &col, &row);
            int x = 9 + col * 248, y = 8 + row * 55, w = 240, h = 49, mid = y + 22;
            bool sel = i == v->sel;
            if (!v->item[i].on) {
                if (v->kind == BMK_FIGHT) ui_line_box(cv, x, y, w, h, 14, 2, UI_RGBA(255, 255, 255, 26));
                continue;
            }
            uint32_t c = item_color(v, i);
            push_button(cv, x, y, w, h, sel ? c : ui_mix(c, UI_RGB(42, 47, 62), 52), sel);
            if (v->kind == BMK_TARGET) {
                label(cv, x + 16, mid, w - 32, v->item[i].label, 21, -1, UI_WHITE);
                continue;
            }
            snprintf(b, sizeof b, "%d/%d", v->item[i].pp, v->item[i].ppMax);
            uint32_t soft = sel ? UI_RGB(255, 255, 255) : UI_RGB(206, 212, 224);
            ui_text(cv, x + 14, y + 15, v->item[i].label, ui_fit(v->item[i].label, 21, w - 28), -1, UI_WHITE);
            ui_text(cv, x + 14, y + 34, v->item[i].type, 15, -1, soft);
            int nw = ui_text(cv, x + w - 13, y + 33, b, 17, 1, pp_color(v->item[i].pp, v->item[i].ppMax, false));
            ui_text(cv, x + w - 13 - nw - 5, y + 34, "PP", 15, 1, soft);
        }
        face_button(cv, 506, 8, 125, 49, "A", UI_RED, 0, v->pt ? "USAR" : "USE", 17, false);
        face_button(cv, 506, 63, 125, 49, "B", UI_BLUE, 0, v->pt ? "VOLTAR" : "BACK", 17, v->sel == -2);
        return;
    }
    int y = message_row(cv, v), h = H - 9 - y;
    for (int i = 0; i < 2; i++) {
        int x = 10 + i * 316, w = 304, tx = x + 16;
        bool sel = i == v->sel;
        uint32_t c = item_color(v, i);
        push_button(cv, x, y, w, h, sel ? c : ui_mix(c, UI_RGB(42, 47, 62), 40), sel);
        if (sel || i == v->back) tx += 8 + ui_badge(cv, x + 12, y + (h - 5) / 2, sel ? "A" : "B", 30, UI_WHITE, darker(c, 10));
        label(cv, tx, y + (h - 5) / 2, x + w - 14 - tx, v->item[i].label, 21, -1, UI_WHITE);
    }
}

/* ------------------------------------------------------------------ 3: side list */
static const char *describe(const BmView *v, int i) {
    if (i < 0 || i > 3) return "";
    switch (v->item[i].icon) {
    case UI_I_FIGHT: return v->pt ? "Escolha um golpe." : "Choose a move.";
    case UI_I_BAG:   return v->pt ? "Use um item da bolsa." : "Use an item.";
    case UI_I_BALL:  return i == 2 ? (v->pt ? "Veja ou troque a equipe." : "Check or switch your team.") : (v->pt ? "Tente capturar." : "Try to catch it.");
    case UI_I_RUN:   return v->pt ? "Tente sair da batalha." : "Try to get away.";
    case UI_I_BACK:  return v->pt ? "Volte à escolha anterior." : "Back to the previous choice.";
    case UI_I_BAIT:  return v->pt ? "Fica mais, mas é mais difícil." : "Stays longer, harder to catch.";
    case UI_I_MUD:   return v->pt ? "Mais fácil, mas pode fugir." : "Easier to catch, may flee.";
    }
    return "";
}

static void paper(UiCv *cv, int w) {
    ui_glow(cv, 8, 10, w, 102, 14, 5, UI_RGBA(0, 0, 0, 120));
    ui_box(cv, 8, 9, w, 102, 14, UI_WHITE, UI_RGB(233, 236, 240));
}

static void stat(UiCv *cv, int x, const char *name, int val, bool percent) {
    char b[16];
    if (val <= 1) snprintf(b, sizeof b, "—");
    else snprintf(b, sizeof b, percent ? "%d%%" : "%d", val);
    int w = ui_text(cv, x, 92, name, 17, -1, GREY);
    ui_text(cv, x + w + 8, 92, b, 21, -1, UI_INK);
}

/* rows from y 9 to 111; the chosen one is taller */
static void draw_rows(UiCv *cv, const BmView *v, int x, int w, int n) {
    const int gap = 3, tall = n == 4 ? 34 : (102 - gap) / 2, low = n == 4 ? 21 : tall;
    int sel = v->sel >= 0 && v->sel < n ? v->sel : -1, y = 9;
    if (sel < 0) y += (tall - low) / 2;
    for (int i = 0; i < n; i++) {
        bool on = i == sel;
        int h = on ? tall : low, mid = y + h / 2;
        uint32_t c = item_color(v, i);
        if (v->kind == BMK_FIGHT && !v->item[i].on) {
            ui_box(cv, x + 10, y, w - 10, h, 7, UI_RGBA(255, 255, 255, 10), UI_RGBA(255, 255, 255, 10));
            y += h + gap;
            continue;
        }
        if (on) {
            ui_tri(cv, x - 7, mid + .5f, x + 6, mid - 8.5f, x + 6, mid + 9.5f, c);
            ui_box(cv, x, y, w, h, 10, lighter(c, 14), c);
        } else {
            ui_box(cv, x + 10, y, w - 10, h, 7, UI_RGBA(255, 255, 255, 24), UI_RGBA(255, 255, 255, 24));
        }
        int ix = on ? x + 21 : x + 23, tx = ix + 19, size = on ? 21 : 17;
        if (v->kind == BMK_FIGHT) ui_disc(cv, ix, mid + (h & 1 ? .5f : 0), on ? 7 : 5, on ? UI_WHITE : lighter(c, 12));
        else ui_icon(cv, v->item[i].icon, ix, y + h / 2.f, on ? 26 : 18, on ? UI_WHITE : lighter(c, 22));
        label(cv, tx, mid, x + w - tx - 8, v->item[i].label, size, -1, on ? UI_WHITE : UI_RGB(214, 220, 232));
        y += h + gap;
    }
}

static void draw_list(UiCv *cv, const BmView *v) {
    char b[24];
    if (v->kind == BMK_TARGET) {
        paper(cv, 212);
        ui_wrap(cv, 26, 48, 180, 2, 25, v->pt ? "Em quem usar o golpe?" : "Use it on whom?", 19, UI_INK);
        for (int i = 0; i < 4; i++) {
            int col, row;
            cell(v, i, &col, &row);
            int x = 230 + col * 204, y = 9 + row * 53;
            if (!v->item[i].on) continue;
            bool sel = i == v->sel;
            uint32_t c = item_color(v, i);
            ui_box(cv, x, y, 198, 49, 12, sel ? lighter(c, 14) : UI_RGBA(255, 255, 255, 24), sel ? c : UI_RGBA(255, 255, 255, 24));
            ui_icon(cv, UI_I_BALL, x + 23, y + 24, sel ? 26 : 22, sel ? UI_WHITE : lighter(c, 22));
            label(cv, x + 44, y + 25, 146, v->item[i].label, 21, -1, sel ? UI_WHITE : UI_RGB(214, 220, 232));
        }
        if (v->sel == -2) cancel_pill(cv, v);
        return;
    }
    if (v->kind == BMK_FIGHT) {
        int s = v->sel;
        paper(cv, 372);
        draw_rows(cv, v, 394, 238, 4);
        if (s < 0 || !v->item[s].on) {
            ui_text(cv, 28, 60, v->sel == -2 ? v->cancel : describe(v, 0), 19, -1, UI_INK);
            return;
        }
        static const char *const cat[2][3] = { { "Physical", "Special", "Status" }, { "Físico", "Especial", "Status" } };
        uint32_t c = item_color(v, s);
        int pp = v->item[s].pp, mx = v->item[s].ppMax > 0 ? v->item[s].ppMax : 1;
        int tw = ui_text_w(v->item[s].type, 17) + 26;
        ui_box(cv, 24, 21, tw, 26, 13, lighter(c, 10), c);
        ui_text(cv, 24 + tw / 2, 34, v->item[s].type, 17, 0, UI_WHITE);
        ui_text(cv, 24 + tw + 12, 34, cat[v->pt][v->item[s].category % 3], 17, -1, GREY);
        snprintf(b, sizeof b, "%d/%d", pp, v->item[s].ppMax);
        int nw = ui_text(cv, 364, 34, b, 21, 1, pp_color(pp, mx, true));
        ui_text(cv, 364 - nw - 7, 35, "PP", 15, 1, GREY);
        ui_box(cv, 24, 58, 340, 8, 4, UI_RGB(212, 217, 224), UI_RGB(212, 217, 224));
        float bar = pp >= mx ? 340.f : 340.f * pp / mx < 8 ? 8 : 340.f * pp / mx;
        if (pp > 0) ui_box(cv, 24, 58, bar, 8, 4, pp * 2 <= mx ? pp_color(pp, mx, true) : UI_GREEN, pp * 2 <= mx ? pp_color(pp, mx, true) : UI_GREEN);
        stat(cv, 24, v->pt ? "Poder" : "Power", v->item[s].power, false);
        stat(cv, 176, v->pt ? "Precisão" : "Accuracy", v->item[s].accuracy, true);
        return;
    }
    bool main = v->kind == BMK_MAIN;
    int boxw = main ? 372 : 300, x = 24, right = 8 + boxw - 14;
    paper(cv, boxw);
    draw_rows(cv, v, boxw + 22, 632 - boxw - 22, main ? 4 : 2);
    if (main && v->mon != NULL) {
        mon_icon(cv, v->mon, 16, 22);
        x = 88;
    }
    const char *m = v->msg != NULL ? v->msg : "", *d = main ? describe(v, v->sel) : "";
    int size = ui_wrap(NULL, 0, 0, right - x, 4, 0, m, 19, 0) + (d[0] != '\0') > 3 ? 17 : 19, step = size + 5;
    int n = ui_wrap(NULL, 0, 0, right - x, 4, step, m, size, 0), extra = d[0] != '\0' ? 27 : 0;
    int y = 60 - ((n - 1) * step + extra) / 2;
    ui_wrap(cv, x, y, right - x, 4, step, m, size, UI_INK);
    if (extra) ui_text(cv, x, y + (n - 1) * step + extra, d, ui_fit(d, 17, right - x), -1, GREY);
}

void bm_style_draw(int style, const BmView *v, uint32_t *out) {
    UiCv cv = { out, W, H };
    background(&cv);
    if (style == BM_CARDS) draw_cards(&cv, v);
    else if (style == BM_DIRECT) draw_direct(&cv, v);
    else draw_list(&cv, v);
}
