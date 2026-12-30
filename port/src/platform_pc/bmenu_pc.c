/*
 * bmenu_pc.c - the battle command panel (single-screen build): a 640x120 opaque overlay over the
 * message box area (bottom quarter of the game screen), drawn by gfx_pc.c after the game image.
 *
 * The game (battle_input.c, TopMenu_*) reports the state and hands over text it printed with the
 * game font (4bpp window bitmaps: 1 = glyph, 2 = shadow) and the party icon, so nothing extracted from the
 * game is stored here. Re-rendered only when something changes; other frames are one textured quad.
 *
 * This file holds the original design (style 0) and the state; the other designs, which use the texts as UTF-8,
 * are in bmenu_styles_pc.c. The player picks one in the Port menu > Visual ([display] battle_style).
 */
#include "platform_pc.h"
#include "ui_styles.h"

#include <stdint.h>
#include <string.h>

void pc_font_rows(int cp, uint8_t rows[11]);   /* menu_pc.c */

#define W 640
#define H 120
#define NTEXT 14          /* 0-3 labels, 4-7 PP numbers, 8-11 type names, 12 cancel, 13 "PP" */
#define TW 224
#define TH 16
#define MW 320
#define MH 32
#define RGB(r, g, b) (0xFF000000u | (uint32_t)(b) << 16 | (uint32_t)(g) << 8 | (uint32_t)(r))

enum { K_MAIN = 1, K_PAL, K_FIGHT, K_TWO, K_TARGET };   /* = TOPMENU_KIND_* */

typedef struct { uint8_t px[TH][TW]; int x0, x1, y0, y1; } Text;   /* px: 1 where the glyph is */
static uint32_t s_out[W * H];
static Text     s_text[NTEXT];
static uint8_t  s_msg[MH][MW];
static int      s_msgLines, s_msgW;   /* lines / rightmost ink of the text as drawn */
static uint8_t  s_raw[MH][MW];           /* the game window as last seen */
static uint32_t s_icon[32 * 32];
static bool     s_hasIcon, s_visible, s_dirty;
static int      s_kind, s_sel, s_ttl, s_serial;
static struct { bool on; int color; int pp, ppMax; } s_item[4];
/* the same as text, for the other designs */
static char     s_u8[NTEXT][48], s_msgU8[256];
static struct { int icon, power, accuracy, category; } s_more[4];
static int      s_back;
static bool     s_armed;

static const uint32_t k_type[18] = {
    RGB(168, 168, 136), RGB(208, 64, 48),  RGB(136, 152, 248), RGB(168, 72, 168), RGB(216, 176, 88), RGB(184, 152, 64),
    RGB(152, 184, 32),  RGB(112, 88, 168), RGB(152, 160, 184), RGB(88, 152, 136), RGB(240, 104, 48), RGB(64, 136, 240),
    RGB(88, 192, 64),   RGB(240, 200, 32), RGB(248, 88, 136),  RGB(88, 208, 216), RGB(112, 72, 240), RGB(104, 80, 64),
};
static const uint32_t k_main[4] = { RGB(236, 57, 57), RGB(226, 153, 41), RGB(90, 178, 40), RGB(40, 146, 205) };

static uint32_t mix(uint32_t a, uint32_t b, int t /* 0..100 of b */) {
    uint32_t o = 0xFF000000u;
    for (int s = 0; s < 24; s += 8) o |= (((a >> s & 255) * (100 - t) + (b >> s & 255) * t) / 100) << s;
    return o;
}

static void rect(int x, int y, int w, int h, uint32_t c) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < H; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < W; i++) s_out[j * W + i] = c;
}

static bool ink(const Text *t, int x, int y) { return x >= 0 && y >= 0 && x < TW && y < TH && t->px[y][x] == 1; }
static int text_w(int id, int sc) { return s_text[id].x1 < s_text[id].x0 ? 0 : (s_text[id].x1 - s_text[id].x0 + 1) * sc; }

/* glyph pixels with a one-pixel dark outline; (x, y) = left of the ink / top of the 16px line */
static void text(int id, int x, int y, int sc, uint32_t fg, uint32_t outline) {
    const Text *t = &s_text[id];
    for (int j = -1; j <= TH; j++)
        for (int i = t->x0 - 1; i <= t->x1 + 1; i++) {
            bool on = ink(t, i, j), near = on;
            for (int k = 0; k < 9 && !near; k++) near = ink(t, i + k % 3 - 1, j + k / 3 - 1);
            if (near) rect(x + (i - t->x0) * sc, y + j * sc, sc, sc, on ? fg : outline);
        }
}

/* two-tone button: bright top, muted bottom, outline `b` px of colour `line` */
static void button(int x, int y, int w, int h, int b, uint32_t line, uint32_t top, uint32_t bot) {
    int cut = (h - 2 * b) * 48 / 100;
    rect(x, y, w, h, line);
    rect(x + b, y + b, w - 2 * b, cut, top);
    rect(x + b, y + b + cut, w - 2 * b, 6, mix(top, bot, 50));
    rect(x + b, y + b + cut + 6, w - 2 * b, h - 2 * b - cut - 6, bot);
}

static const uint32_t DARK = RGB(16, 18, 24), PANEL = RGB(32, 37, 46), WHITE = RGB(255, 250, 240), INK = RGB(56, 52, 60), GREY = RGB(74, 78, 90);

static void command_button(int i, int x, int y, int w, int h, uint32_t c, bool icon) {
    bool sel = i == s_sel;
    if (sel) button(x - 4, y - 4, w + 8, h + 8, 6, mix(c, WHITE, 25), c, mix(c, GREY, 55));
    else     button(x, y, w, h, 2, DARK, mix(c, DARK, 12), mix(c, GREY, 72));
    int sc = text_w(i, 2) <= w - 16 ? 2 : 1, tw = text_w(i, sc);
    int iw = icon && s_hasIcon ? 72 : 0;
    int tx = x + (w - tw - iw) / 2 + iw;
    int mid = (s_text[i].y0 + s_text[i].y1 + 1) * sc / 2;
    text(i, tx, y + h / 2 - mid, sc, WHITE, INK);
    if (iw)
        for (int j = 0; j < 64; j++)
            for (int k = 0; k < 64; k++) {
                uint32_t p = s_icon[(j / 2) * 32 + k / 2];
                int py = y + h / 2 - 38 + j, px = tx - 72 + k;
                if ((p >> 24) != 0 && py >= 0 && py < H && px >= 0 && px < W) s_out[py * W + px] = p;
            }
}

static void move_button(int i, int x, int y, int w, int h) {
    if (!s_item[i].on) {
        button(x, y, w, h, 2, DARK, mix(PANEL, WHITE, 6), mix(PANEL, WHITE, 3));
        return;
    }
    uint32_t c = k_type[s_item[i].color % 18];
    if (i == s_sel) {
        rect(x - 3, y - 3, w + 6, h + 6, WHITE);
        button(x, y, w, h, 5, c, mix(c, WHITE, 18), mix(c, GREY, 35));
    } else {
        button(x, y, w, h, 5, c, mix(c, PANEL, 62), mix(c, PANEL, 78));
    }
    int pp = s_item[i].pp, mx = s_item[i].ppMax;
    uint32_t pc = pp == 0 ? RGB(255, 88, 72) : pp * 4 <= mx ? RGB(255, 152, 56) : pp * 2 <= mx ? RGB(255, 224, 80) : WHITE;
    int nw = text_w(4 + i, 2), sc = text_w(i, 2) <= w - 40 - nw ? 2 : 1;
    text(i, x + 14, y + (sc == 2 ? 3 : 10), sc, WHITE, INK);
    text(8 + i, x + 14, y + 33, 1, mix(c, WHITE, 70), INK);
    text(4 + i, x + w - 14 - nw, y + 3, 2, pc, INK);
    text(13, x + w - 14 - text_w(13, 1), y + 33, 1, WHITE, INK);
}

static void compose_classic(void) {
    rect(0, 0, W, H, PANEL);
    rect(0, 0, W, 2, RGB(92, 98, 112));
    if (s_kind == K_FIGHT || s_kind == K_TARGET) {
        for (int i = 0; i < 4; i++) {
            /* moves: 0 1 / 2 3.  targets (CURSOR_INPUT_TARGET_*): foes 3 1 above, allies 0 2 below */
            int col = s_kind == K_FIGHT ? i % 2 : (i == 1 || i == 2), row = s_kind == K_FIGHT ? i / 2 : (i == 0 || i == 2);
            int x = 8 + col * 316, y = 6 + row * 57;
            if (s_kind == K_FIGHT) move_button(i, x, y, 308, 52);
            else if (s_item[i].on) command_button(i, x, y, 308, 52, row == 0 ? k_main[0] : k_main[3], false);
        }
        if (s_sel == -2) {   /* the cursor is on CANCEL */
            int tw = text_w(12, 2) + 40;
            button((W - tw) / 2, 38, tw, 44, 4, WHITE, k_main[3], mix(k_main[3], GREY, 40));
            text(12, (W - tw) / 2 + 20, 44, 2, WHITE, INK);
        }
        return;
    }
    int by = 48, bh = 64;
    if (s_msgLines > 0) {
        int mh = s_msgLines * 32 + 4;
        if (s_msgLines > 1) by = 78, bh = 36;
        int mw = s_msgW * 2 + 28 > 400 ? s_msgW * 2 + 28 : 400;
        if (mw > 626) mw = 626;
        rect(6, 4, mw + 4, mh, DARK);
        rect(8, 6, mw, mh - 4, RGB(252, 252, 252));
        for (int y = 0; y < s_msgLines * 16; y++)
            for (int x = 0; x < 306; x++)
                if (s_msg[y][x] == 1 || s_msg[y][x] == 2) rect(16 + x * 2, 6 + y * 2, 2, 2, s_msg[y][x] == 1 ? RGB(80, 80, 88) : RGB(184, 180, 192));
    }
    if (s_kind == K_MAIN) {
        static const short bx[4] = { 30, 246, 368, 492 }, bw[4] = { 206, 112, 114, 118 };
        for (int i = 0; i < 4; i++) command_button(i, bx[i], by, bw[i], bh, k_main[i], i == 0);
    } else {
        command_button(0, 12, by, 302, bh, s_kind == K_PAL ? k_main[0] : k_main[2], false);
        command_button(1, 326, by, 302, bh, k_main[3], false);
    }
}

void pc_bmenu_begin(int kind);

static BmView view(void) {
    BmView v = { s_kind, s_sel, s_back, s_armed, pc_ui_pt(), s_msgLines > 0 ? s_msgU8 : "", s_u8[12], s_hasIcon ? s_icon : NULL, { { 0 } } };
    for (int i = 0; i < 4; i++) {
        bool on = s_kind == K_FIGHT || s_kind == K_TARGET ? s_item[i].on : s_u8[i][0] != '\0';
        v.item[i].on = on, v.item[i].label = s_u8[i], v.item[i].type = s_u8[8 + i], v.item[i].icon = s_more[i].icon;
        v.item[i].color = s_item[i].color, v.item[i].pp = s_item[i].pp, v.item[i].ppMax = s_item[i].ppMax;
        v.item[i].power = s_more[i].power, v.item[i].accuracy = s_more[i].accuracy, v.item[i].category = s_more[i].category;
    }
    return v;
}

static void compose(void) {
    s_dirty = false;
    s_serial++;
    if (pc_battle_style() == BM_CLASSIC) {
        compose_classic();
    } else {
        BmView v = view();
        bm_style_draw(pc_battle_style(), &v, s_out);
    }
}

/* ---- called by the Port menu ---- */
bool pc_bmenu_visible(void) { return s_visible; }
void pc_bmenu_restyle(void) { s_dirty = true; }

/* a label in the port's 5x7 font as if the game had printed it (sample of the original design) */
static void sample_text(int id, const char *str) {
    Text *t = &s_text[id];
    memset(t, 0, sizeof *t);
    t->y0 = 3, t->y1 = 11, t->x1 = -1;
    for (int x = 0; *str != '\0'; x += 6) {
        uint8_t rows[11];
        const unsigned char *c = (const unsigned char *)str;
        int cp = c[0];
        if (cp >= 0x80) cp = (c[0] & 0x1F) << 6 | (c[1] & 0x3F), str++;
        str++;
        pc_font_rows(cp, rows);
        for (int r = 0; r < 11; r++)
            for (int k = 0; k < 5; k++)
                if (rows[r] >> (4 - k) & 1) t->px[r + 2][x + k] = 1, t->x1 = x + k;
    }
}

void pc_bmenu_preview(int style, uint32_t *out) {
    static const char *const label[4] = { "LUTAR", "BOLSA", "POKéMON", "FUGIR" };
    static const int icon[4] = { UI_I_FIGHT, UI_I_BAG, UI_I_BALL, UI_I_RUN };
    static const char msg[] = "O que TOTODILE vai fazer?";
    if (s_visible && style != BM_CLASSIC) {
        BmView v = view();
        bm_style_draw(style, &v, out);
    } else if (s_visible) {
        compose_classic();
        memcpy(out, s_out, sizeof s_out);
        s_dirty = true;
    } else if (style != BM_CLASSIC) {
        BmView v = { .kind = BMK_MAIN, .sel = 0, .back = -1, .pt = true, .msg = msg, .cancel = "" };
        for (int i = 0; i < 4; i++) v.item[i].on = true, v.item[i].label = label[i], v.item[i].type = "", v.item[i].icon = icon[i];
        bm_style_draw(style, &v, out);
    } else {
        /* closed: the state is set again by pc_bmenu_begin(), so it can be used for the sample */
        pc_bmenu_begin(K_MAIN);
        s_visible = false;
        for (int i = 0; i < 4; i++) sample_text(i, label[i]);
        sample_text(13, msg);
        for (int y = 0; y < TH; y++)
            for (int x = 0; x < TW; x++) s_msg[y][x] = s_text[13].px[y][x];
        s_msgLines = 1, s_msgW = s_text[13].x1, s_sel = 0;
        compose_classic();
        memcpy(out, s_out, sizeof s_out);
    }
}

/* game string (charmap.txt codes) -> UTF-8; line breaks become \n, commands are skipped */
void pc_ds_to_utf8(const uint16_t *src, char *dst, int cap) {
    static const struct { uint16_t c, cp; } k[] = {
        { 0x1A9, 0xA1 }, { 0x1AA, 0xBF }, { 0x1AB, '!' }, { 0x1AC, '?' }, { 0x1AD, ',' }, { 0x1AE, '.' }, { 0x1AF, 0x2026 }, { 0x1B0, 0xB7 },
        { 0x1B1, '/' }, { 0x1B2, 0x2018 }, { 0x1B3, 0x2019 }, { 0x1B4, 0x201C }, { 0x1B5, 0x201D }, { 0x1B9, '(' }, { 0x1BA, ')' },
        { 0x1BB, 0x2642 }, { 0x1BC, 0x2640 }, { 0x1BD, '+' }, { 0x1BE, '-' }, { 0x1BF, '*' }, { 0x1C0, '#' }, { 0x1C1, '=' }, { 0x1C2, '&' },
        { 0x1C3, '~' }, { 0x1C4, ':' }, { 0x1C5, ';' }, { 0x1D0, '@' }, { 0x1D2, '%' }, { 0x1E8, 0xB0 }, { 0x1E9, '_' },
        { 0x001, ' ' }, { 0x1DE, ' ' }, { 0x1E2, ' ' }, { 0xE000, '\n' }, { 0x25BC, '\n' }, { 0x25BD, '\n' },
    };
    int n = 0;
    while (*src != 0xFFFF && n < cap - 4) {
        unsigned c = *src++, cp = '?';
        if (c == 0xFFFE) {   /* command, argument count, arguments */
            if (src[0] == 0xFFFF) break;
            src += 2 + src[1];
            continue;
        }
        if (c >= 0x121 && c <= 0x12A) cp = '0' + (c - 0x121);
        else if (c >= 0x12B && c <= 0x144) cp = 'A' + (c - 0x12B);
        else if (c >= 0x145 && c <= 0x15E) cp = 'a' + (c - 0x145);
        else if (c >= 0x15F && c <= 0x19E) cp = 0xC0 + (c - 0x15F);
        else
            for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++)
                if (k[i].c == c) cp = k[i].cp;
        if (cp < 0x80) {
            dst[n++] = (char)cp;
        } else if (cp < 0x800) {
            dst[n++] = (char)(0xC0 | cp >> 6);
            dst[n++] = (char)(0x80 | (cp & 0x3F));
        } else {
            dst[n++] = (char)(0xE0 | cp >> 12);
            dst[n++] = (char)(0x80 | (cp >> 6 & 0x3F));
            dst[n++] = (char)(0x80 | (cp & 0x3F));
        }
    }
    dst[n] = '\0';
}

/* ---- called by battle_input.c ---- */
void pc_bmenu_begin(int kind) {
    memset(s_text, 0, sizeof s_text);
    for (int i = 0; i < NTEXT; i++) s_text[i].x1 = -1;
    memset(s_item, 0, sizeof s_item);
    memset(s_msg, 0, sizeof s_msg);
    memset(s_raw, 0, sizeof s_raw);
    s_msgLines = s_msgW = 0;
    s_hasIcon = false;
    memset(s_u8, 0, sizeof s_u8);
    memset(s_more, 0, sizeof s_more);
    s_msgU8[0] = '\0';
    s_back = -1;
    s_armed = false;
    s_kind = kind;
    s_sel = -1;
    s_ttl = 30;
    s_visible = s_dirty = true;
}

static uint8_t px4(const uint8_t *b, int wt, int x, int y) {
    uint8_t v = b[((y >> 3) * wt + (x >> 3)) * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
    return (x & 1) ? v >> 4 : v & 15;
}

void pc_bmenu_text(int id, const void *pix, int wt, int ht) {
    if (id < 0 || id >= NTEXT || pix == NULL) return;
    Text *t = &s_text[id];
    t->x0 = TW, t->x1 = -1, t->y0 = TH, t->y1 = -1;
    for (int y = 0; y < TH && y < ht * 8; y++)
        for (int x = 0; x < TW && x < wt * 8; x++) {
            t->px[y][x] = px4(pix, wt, x, y) == 1;
            if (!t->px[y][x]) continue;
            if (x < t->x0) t->x0 = x;
            if (x > t->x1) t->x1 = x;
            if (y < t->y0) t->y0 = y;
            if (y > t->y1) t->y1 = y;
        }
    if (t->x1 < 0) t->x0 = t->y0 = 0;
    s_dirty = true;
}

/* what the other designs need besides the bitmaps: the texts and a few facts */
void pc_bmenu_label(int id, const uint16_t *str) {
    if (id < 0 || id >= NTEXT) return;
    pc_ds_to_utf8(str, s_u8[id], sizeof s_u8[id]);
    s_dirty = true;
}

void pc_bmenu_message(const uint16_t *str) {
    char now[sizeof s_msgU8];
    pc_ds_to_utf8(str, now, sizeof now);
    for (char *p = now; *p != '\0'; p++)
        if (*p == '\n') *p = ' ';   /* the designs wrap it themselves */
    if (strcmp(now, s_msgU8) == 0) return;
    strcpy(s_msgU8, now);
    s_dirty = true;
}

enum { ACT_FIGHT, ACT_BAG, ACT_POKEMON, ACT_RUN, ACT_BACK, ACT_BALL, ACT_BAIT, ACT_MUD, ACT_YES };   /* = TOPMENU_ACT_* */
void pc_bmenu_action(int i, int act) {
    static const int icon[] = { UI_I_FIGHT, UI_I_BAG, UI_I_BALL, UI_I_RUN, UI_I_BACK, UI_I_BALL, UI_I_BAIT, UI_I_MUD, UI_I_CHECK };
    if (i >= 0 && i < 4 && act >= 0 && act <= ACT_YES) s_more[i].icon = icon[act];
}

void pc_bmenu_move(int i, int power, int accuracy, int category) {
    if (i < 0 || i >= 4) return;
    s_more[i].power = power, s_more[i].accuracy = accuracy, s_more[i].category = category;
}

void pc_bmenu_back(int item) { s_back = item; }           /* what the B button picks */

void pc_bmenu_arm(int on) {                               /* direct buttons: waiting for the second B */
    if (s_armed != (on != 0)) s_armed = on != 0, s_dirty = true;
}

void pc_bmenu_item(int i, int color, int pp, int ppMax) {
    if (i < 0 || i >= 4) return;
    s_item[i].on = true, s_item[i].color = color, s_item[i].pp = pp, s_item[i].ppMax = ppMax;
    s_dirty = true;
}

void pc_bmenu_icon(const void *tiles, const uint16_t *pal) {
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            uint8_t v = px4(tiles, 4, x, y);
            uint16_t c = pal[v];
            s_icon[y * 32 + x] = v == 0 ? 0 : RGB((c & 31) * 255 / 31, (c >> 5 & 31) * 255 / 31, (c >> 10 & 31) * 255 / 31);
        }
    s_hasIcon = s_dirty = true;
}

/* every frame while the menu waits for input: selection (-1 none, -2 cancel) + the message window's bitmap */
void pc_bmenu_sync(int sel, const void *msg, int wt, int ht) {
    static uint8_t now[MH][MW];
    s_ttl = 30;
    if (sel != s_sel) s_sel = sel, s_dirty = true;
    if (msg == NULL) return;
    memset(now, 0, sizeof now);
    int last = -1;
    for (int y = 0; y < MH && y < ht * 8; y++)
        for (int x = 0; x < MW && x < wt * 8; x++)
            if ((now[y][x] = px4(msg, wt, x, y)) == 1) last = y;
    if (memcmp(now, s_raw, sizeof now) != 0) {
        const bool had = s_msgLines > 0;
        memcpy(s_raw, now, sizeof now);
        memcpy(s_msg, now, sizeof now);
        s_msgLines = last < 0 ? 0 : last < 16 ? 1 : 2;
        int end[2] = { -1, -1 }, beg = MW;
        for (int y = 0; y < MH; y++)
            for (int x = 0; x < MW; x++)
                if (now[y][x] == 1) {
                    if (x > end[y / 16]) end[y / 16] = x;
                    if (y >= 16 && x < beg) beg = x;
                }
        s_msgW = end[0] > end[1] ? end[0] : end[1];
        /* the panel is wider than the DS window: join two short lines so the buttons get the full height */
        if (s_msgLines == 2 && end[0] + 6 + end[1] - beg <= 296) {
            for (int y = 0; y < 16; y++)
                for (int x = beg; x <= end[1] + 1 && x < MW; x++)
                    if (now[y + 16][x] == 1 || now[y + 16][x] == 2) s_msg[y][end[0] + 6 + x - beg] = now[y + 16][x];
            s_msgLines = 1;
            s_msgW = end[0] + 6 + end[1] - beg;
        }
        /* letter by letter only the original design changes: the others show the whole text at once */
        if (pc_battle_style() == BM_CLASSIC || had != (s_msgLines > 0)) s_dirty = true;
    }
}

void pc_bmenu_close(void) { s_visible = false; }

/* ---- called by gfx_pc.c once per presented frame ---- */
const uint32_t *pc_bmenu_pixels(int *w, int *h, int *serial) {
    if (!s_visible) return NULL;
    if (s_ttl-- <= 0) { s_visible = false; return NULL; }   /* the battle went away without closing it (soft reset) */
    if (s_dirty) compose();
    *w = W, *h = H, *serial = s_serial;
    return s_out;
}
