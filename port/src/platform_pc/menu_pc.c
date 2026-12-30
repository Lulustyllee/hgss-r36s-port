/*
 * menu_pc.c - the Port menu: an overlay over the (frozen) game with the options that belong to the
 * port, not to the game. Opened with the R36S Fn button (SDL "guide") or F1; the game is paused
 * (this function does not return until the menu closes, so no frame, timer or sound runs), the
 * last game image is shown dimmed behind a semi-transparent panel.
 *
 * Seven tabs (L1 / R1, or up to the tab bar), no scrolling, one sentence about the highlighted option at the
 * bottom. Everything is drawn on the CPU (ui_draw.c) into a 640x480 image, only when something changes,
 * then presented through pc_gfx_present_image(). Settings apply live where possible and go to config.ini.
 *
 * Test hooks: PHG_MENU_SCRIPT="N:UP,N:DOWN,N:A,N:B,N:LEFT,N:RIGHT,N:L,N:R,N:X,N:MENU,N:KEYF5,N:PADback+rightshoulder,
 * N:@name" (N = menu frame since opening; @name saves the image as <PHG_MENU_SHOT_DIR or .>/name.png).
 */
#include "platform_pc.h"
#include "ui_styles.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <SDL.h>

#ifdef SOULSILVER
#define QOL_OTHER_POKEMON "Pokémon do HeartGold"
#define QOL_TOWER_QUEST   "Missão: Kyogre"
#else
#define QOL_OTHER_POKEMON "Pokémon do SoulSilver"
#define QOL_TOWER_QUEST   "Missão: Groudon"
#endif

#define MW 640
#define MH 480

#define RGB(r, g, b) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | 0xFF000000u)

static uint32_t s_game[MW * MH];   /* the game image, as it was */
static uint32_t s_base[MW * MH];   /* the same, blurred and dark */
static uint32_t s_img[MW * MH];    /* what is shown */

/* ------------------------------------------------------------------ font */
/* 5x7, rows top to bottom, bit 4 = leftmost column. ASCII 32..126. Used by the original wheel (wheel_pc.c). */
static const uint8_t k_font[95][7] = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 },   /*   ! */
    { 0x0A, 0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00 }, { 0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A },   /* " # */
    { 0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04 }, { 0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03 },   /* $ % */
    { 0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D }, { 0x0C, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00 },   /* & ' */
    { 0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02 }, { 0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08 },   /* ( ) */
    { 0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00 }, { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 },   /* * + */
    { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08 }, { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 },   /* , - */
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C }, { 0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00 },   /* . / */
    { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E }, { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E },   /* 0 1 */
    { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F }, { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E },   /* 2 3 */
    { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 }, { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E },   /* 4 5 */
    { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E }, { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 },   /* 6 7 */
    { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E }, { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C },   /* 8 9 */
    { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 }, { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08 },   /* : ; */
    { 0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02 }, { 0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00 },   /* < = */
    { 0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08 }, { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04 },   /* > ? */
    { 0x0E, 0x11, 0x17, 0x15, 0x17, 0x10, 0x0E }, { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 },   /* @ A */
    { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E }, { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E },   /* B C */
    { 0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C }, { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F },   /* D E */
    { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 }, { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F },   /* F G */
    { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 }, { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E },   /* H I */
    { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C }, { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 },   /* J K */
    { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F }, { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 },   /* L M */
    { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 }, { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },   /* N O */
    { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 }, { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D },   /* P Q */
    { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 }, { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E },   /* R S */
    { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 }, { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },   /* T U */
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 }, { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A },   /* V W */
    { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 }, { 0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04 },   /* X Y */
    { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F }, { 0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E },   /* Z [ */
    { 0x00, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00 }, { 0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E },   /* \ ] */
    { 0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00 }, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F },   /* ^ _ */
    { 0x08, 0x04, 0x02, 0x00, 0x00, 0x00, 0x00 }, { 0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F },   /* ` a */
    { 0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x1E }, { 0x00, 0x00, 0x0E, 0x10, 0x10, 0x11, 0x0E },   /* b c */
    { 0x01, 0x01, 0x0D, 0x13, 0x11, 0x11, 0x0F }, { 0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0E },   /* d e */
    { 0x06, 0x09, 0x08, 0x1C, 0x08, 0x08, 0x08 }, { 0x00, 0x0F, 0x11, 0x11, 0x0F, 0x01, 0x0E },   /* f g */
    { 0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x11 }, { 0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E },   /* h i */
    { 0x02, 0x00, 0x06, 0x02, 0x02, 0x12, 0x0C }, { 0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12 },   /* j k */
    { 0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E }, { 0x00, 0x00, 0x1A, 0x15, 0x15, 0x11, 0x11 },   /* l m */
    { 0x00, 0x00, 0x16, 0x19, 0x11, 0x11, 0x11 }, { 0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E },   /* n o */
    { 0x00, 0x00, 0x1E, 0x11, 0x1E, 0x10, 0x10 }, { 0x00, 0x00, 0x0D, 0x13, 0x0F, 0x01, 0x01 },   /* p q */
    { 0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10 }, { 0x00, 0x00, 0x0F, 0x10, 0x0E, 0x01, 0x1E },   /* r s */
    { 0x08, 0x08, 0x1C, 0x08, 0x08, 0x09, 0x06 }, { 0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0D },   /* t u */
    { 0x00, 0x00, 0x11, 0x11, 0x11, 0x0A, 0x04 }, { 0x00, 0x00, 0x11, 0x11, 0x15, 0x15, 0x0A },   /* v w */
    { 0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11 }, { 0x00, 0x00, 0x11, 0x11, 0x0F, 0x01, 0x0E },   /* x y */
    { 0x00, 0x00, 0x1F, 0x02, 0x04, 0x08, 0x1F }, { 0x02, 0x04, 0x04, 0x08, 0x04, 0x04, 0x02 },   /* z { */
    { 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 }, { 0x08, 0x04, 0x04, 0x02, 0x04, 0x04, 0x08 },   /* | } */
    { 0x00, 0x00, 0x08, 0x15, 0x02, 0x00, 0x00 },                                                  /* ~ */
};

/* accented letters: base letter + mark (a acute, g grave, c circumflex, t tilde, d diaeresis, z cedilla) */
static const struct { uint16_t cp; char base, acc; } k_accents[] = {
    { 0xE1, 'a', 'a' }, { 0xE0, 'a', 'g' }, { 0xE2, 'a', 'c' }, { 0xE3, 'a', 't' }, { 0xE4, 'a', 'd' },
    { 0xE9, 'e', 'a' }, { 0xE8, 'e', 'g' }, { 0xEA, 'e', 'c' }, { 0xEB, 'e', 'd' },
    { 0xED, 'i', 'a' }, { 0xEC, 'i', 'g' }, { 0xEE, 'i', 'c' }, { 0xEF, 'i', 'd' },
    { 0xF3, 'o', 'a' }, { 0xF2, 'o', 'g' }, { 0xF4, 'o', 'c' }, { 0xF5, 'o', 't' }, { 0xF6, 'o', 'd' },
    { 0xFA, 'u', 'a' }, { 0xF9, 'u', 'g' }, { 0xFB, 'u', 'c' }, { 0xFC, 'u', 'd' }, { 0xE7, 'c', 'z' }, { 0xF1, 'n', 't' },
    { 0xC1, 'A', 'a' }, { 0xC0, 'A', 'g' }, { 0xC2, 'A', 'c' }, { 0xC3, 'A', 't' }, { 0xC9, 'E', 'a' },
    { 0xCA, 'E', 'c' }, { 0xCD, 'I', 'a' }, { 0xD3, 'O', 'a' }, { 0xD4, 'O', 'c' }, { 0xD5, 'O', 't' },
    { 0xDA, 'U', 'a' }, { 0xC7, 'C', 'z' },
};

/* The 5x11 cell of a glyph (2 rows above, 7, 2 below; bit 4 = leftmost) for wheel_pc.c. */
void pc_font_rows(int cp, uint8_t rows[11]) {
    char base = '?', acc = 0;
    if (cp >= 32 && cp < 127) base = (char)cp;
    else {
        for (unsigned i = 0; i < sizeof k_accents / sizeof k_accents[0]; i++)
            if (k_accents[i].cp == cp) { base = k_accents[i].base; acc = k_accents[i].acc; }
    }
    memset(rows, 0, 11);
    memcpy(rows + 2, k_font[base - 32], 7);
    if (acc != 0 && acc != 'z') {
        if (base == 'i') rows[2] = 0;   /* dotless */
        bool low = (rows[2] | rows[3]) == 0;
        int r0 = low ? 1 : 0;
        uint8_t m0 = 0, m1 = 0;
        switch (acc) {
        case 'a': m0 = 0x04; m1 = 0x08; break;   /* acute */
        case 'g': m0 = 0x08; m1 = 0x04; break;   /* grave */
        case 'c': m0 = 0x04; m1 = 0x0A; break;   /* circumflex */
        case 't': m0 = 0x0A; m1 = 0x14; break;   /* tilde */
        case 'd': m0 = 0x0A; m1 = 0x00; break;   /* diaeresis */
        }
        rows[r0] |= m0;
        rows[r0 + 1] |= m1;
    } else if (acc == 'z') {
        rows[9] = 0x04;
        rows[10] = 0x0C;
    }
}

/* ---------------------------------------------------------------- canvas */
static UiCv s_cv = { s_img, MW, MH };

#define TXT   UI_RGB(240, 243, 250)
#define SOFT  UI_RGB(172, 181, 204)
#define FAINT UI_RGB(118, 128, 154)
#define CARD  UI_RGBA(255, 255, 255, 16)

/* The frozen game behind everything: blurred and dark, so the text over it is always readable. */
static void build_base(void) {
    enum { K = 8, BW = MW / K, BH = MH / K };
    static uint16_t a[BH][BW][3], b[BH][BW][3];
    pc_gfx_snapshot(s_game, MW, MH);
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            uint32_t s[3] = { 0, 0, 0 };
            for (int j = 0; j < K; j += 2)
                for (int i = 0; i < K; i += 2) {
                    uint32_t p = s_game[(y * K + j) * MW + x * K + i];
                    for (int c = 0; c < 3; c++) s[c] += p >> (8 * c) & 255;
                }
            for (int c = 0; c < 3; c++) a[y][x][c] = (uint16_t)(s[c] * 16 / (K * K / 4));
        }
    for (int pass = 0; pass < 2; pass++) {   /* 5x5 box, twice */
        for (int y = 0; y < BH; y++)
            for (int x = 0; x < BW; x++)
                for (int c = 0; c < 3; c++) {
                    uint32_t s = 0;
                    for (int j = -2; j <= 2; j++)
                        for (int i = -2; i <= 2; i++) {
                            int yy = y + j < 0 ? 0 : y + j >= BH ? BH - 1 : y + j, xx = x + i < 0 ? 0 : x + i >= BW ? BW - 1 : x + i;
                            s += a[yy][xx][c];
                        }
                    b[y][x][c] = (uint16_t)(s / 25);
                }
        memcpy(a, b, sizeof a);
    }
    static const int dark[3] = { 20, 24, 38 };
    for (int y = 0; y < MH; y++) {
        int fy = y * 2 + 1 - K, y0 = fy < 0 ? 0 : fy / (2 * K), y1 = y0 + 1 < BH ? y0 + 1 : BH - 1, ty = fy < 0 ? 0 : fy % (2 * K);
        for (int x = 0; x < MW; x++) {
            int fx = x * 2 + 1 - K, x0 = fx < 0 ? 0 : fx / (2 * K), x1 = x0 + 1 < BW ? x0 + 1 : BW - 1, tx = fx < 0 ? 0 : fx % (2 * K);
            uint32_t o = 0xFF000000u;
            for (int c = 0; c < 3; c++) {
                int top = a[y0][x0][c] * (2 * K - tx) + a[y0][x1][c] * tx, bot = a[y1][x0][c] * (2 * K - tx) + a[y1][x1][c] * tx;
                int v = (top * (2 * K - ty) + bot * ty) / (4 * K * K * 16);
                o |= (uint32_t)((v * 24 + dark[c] * 76) / 100) << (8 * c);
            }
            s_base[y * MW + x] = o;
        }
    }
}

/* ------------------------------------------------------------ menu model */
/* Seven tabs of at most eight rows, nothing scrolls. PG_LOOK (the designs) has its own layout, the clock and
 * the confirmations are boxes over the page. */
typedef enum { PG_GAME, PG_LOOK, PG_SCREEN, PG_GFX, PG_KEYS, PG_EXTRA, PG_HELP, PG_COUNT } Page;
static const struct { const char *name; int icon; } k_tabs[PG_COUNT] = {
    { "Jogo", UI_I_GAME }, { "Visual", UI_I_LOOK }, { "Tela", UI_I_SCREEN }, { "Gráficos", UI_I_CUBE }, { "Atalhos", UI_I_KEYS }, { "Extras", UI_I_STAR }, { "Ajuda", -1 },
};
enum { R_RESUME, R_FFMAX, R_SOUND, R_LANG, R_CLOCK, R_FLIP, R_QUIT,
       R_SCALE, R_FULL, R_UPS, R_VSYNC, R_FPS, R_TEMP,
       R_HIRES, R_AA, R_TEX, R_FRAMES, R_FSKIP,
       K_FF, K_RUN, K_FLIP, K_RESET,
       Q_EXP, Q_HG, Q_KYO, Q_LATI, Q_CELEBI, Q_ARCEUS, Q_DEX,
       V_MENU, V_BATTLE = V_MENU + MN_STYLES, V_END = V_BATTLE + BM_STYLES,
       C_MODE, C_HOUR, C_MIN, C_DAY, H_TOPIC };   /* H_TOPIC last: one id per help topic */
enum { T_TOGGLE, T_SEG, T_LINK, T_ACTION, T_BIND, T_PICK };
typedef struct {
    int id, type;
    const char *label, *hint;
    const char *opt[4];        /* T_SEG */
    int nopt, cur;             /* T_SEG: chosen option (-1 none); T_TOGGLE / T_PICK: on */
    bool off;                  /* shown, but cannot be changed now */
    char v1[40], v2[40];       /* T_LINK: value; T_BIND: key and button */
} Row;

static Page s_page;
static int  s_sel[PG_COUNT];   /* the cursor of each tab; -1 = on the tab bar */
enum { BOX_NONE, BOX_QUIT, BOX_CLOCK, BOX_HELP };
static int  s_box, s_clockSel;
static bool s_speed_dirty;
static char s_msg[96];
static int  s_msg_ttl;

static const char *k_scale_cfg[3] = { "1", "2", "2.5" };   /* scale10 = 10, 20, 25 */
static const char *k_lang_codes[2] = { "pt", "en" };
static const char *const k_menu_cfg[MN_STYLES] = { "wheel", "ring", "list", "grid" };
static const char *const k_battle_cfg[BM_STYLES] = { "classic", "cards", "direct", "list" };
static const int k_frames[4] = { 0, 4, 1, 2 };             /* pc_frame_limit() of 60, 45, 30, 20 */

/* In-game clock: the system time plus the [clock] offset (what rtc_nitro_pc.c hands to the game). */
static void clock_now(struct tm *out) {
    const char *fixed = getenv("PHG_TEST_CLOCK");   /* screen tests: the hour shown does not move */
    time_t raw = (fixed != NULL ? (time_t)atol(fixed) : time(NULL)) + (time_t)pc_clock_offset_minutes() * 60;
#if defined(_WIN32)
    localtime_s(out, &raw);
#else
    localtime_r(&raw, out);
#endif
}

static const char *k_wday[7] = { "Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sáb" };

static void clock_text(char *out, size_t n) {
    struct tm t;
    clock_now(&t);
    snprintf(out, n, "%02d:%02d  %s %02d/%02d", t.tm_hour, t.tm_min, k_wday[t.tm_wday], t.tm_mday, t.tm_mon + 1);
}

static Row *add(Row *rows, int *n, int id, int type, const char *label, const char *hint) {
    Row *r = &rows[(*n)++];
    memset(r, 0, sizeof *r);
    r->id = id, r->type = type, r->label = label, r->hint = hint;
    return r;
}
static void add_toggle(Row *rows, int *n, int id, const char *label, bool on, const char *hint) {
    add(rows, n, id, T_TOGGLE, label, hint)->cur = on;
}
static Row *add_seg(Row *rows, int *n, int id, const char *label, int cur, const char *hint, const char *a, const char *b, const char *c, const char *d) {
    Row *r = add(rows, n, id, T_SEG, label, hint);
    r->opt[0] = a, r->opt[1] = b, r->opt[2] = c, r->opt[3] = d;
    r->nopt = d != NULL ? 4 : c != NULL ? 3 : 2;
    r->cur = cur;
    return r;
}

static int legend(int x, const char *key, uint32_t c, const char *what);
#include "menu_help_pc.inc"

static int build_rows(Row *rows) {
    const PcConfig *c = pc_config();
    int n = 0;
    switch (s_page) {
    case PG_GAME: {
        static char ff[96];
        char b[40];
        pc_padbind_str(&c->padFF, b, sizeof b, true);
        snprintf(ff, sizeof ff, "Cada toque em %s acelera mais um pouco, até este limite. Depois volta a 1x.", b);
        add(rows, &n, R_RESUME, T_ACTION, "Voltar ao jogo", "Fecha este menu e continua de onde parou.");
        add_seg(rows, &n, R_FFMAX, "Velocidade máxima", c->ffMaxX100 / 100 - 2, ff, "2x", "3x", "4x", "5x");
        add_seg(rows, &n, R_SOUND, "Som", pc_snd_quality() ? 0 : 1, "Suave: música mais limpa. Original: o som cru do DS.", "Suave", "Original", NULL, NULL);
        int lang = strcmp(c->language, "pt") == 0 || (strcmp(c->language, "auto") == 0 && pc_lang_is_pt()) ? 0 : 1;
        add_seg(rows, &n, R_LANG, "Idioma", lang, "Muda na próxima vez que você abrir o jogo.", "Português", "English", NULL, NULL);
        Row *r = add(rows, &n, R_CLOCK, T_LINK, "Relógio do jogo", "Muda a hora e o dia: noite, Pokégear e eventos seguem este relógio.");
        clock_text(r->v1, sizeof r->v1);
        add(rows, &n, R_FLIP, T_ACTION, "Mostrar a outra tela do DS", "Troca entre a tela de cima e a de baixo e volta ao jogo.");
        add(rows, &n, R_QUIT, T_ACTION, "Sair do jogo", "Fecha o jogo. Salve antes pelo menu do jogo.");
        break;
    }
    case PG_LOOK: {
        static const char *const mn[MN_STYLES][2] = {
            { "Roda clássica", "Segure SELECT, aponte com o direcional e solte. É a roda original." },
            { "Círculos", "Funciona como a roda: segure SELECT, aponte e solte. O nome e os dados ficam no centro." },
            { "Lista lateral", "SELECT abre e fecha. Cima e baixo escolhem, A entra. O mapa continua visível." },
            { "Grade", "SELECT abre e fecha. O direcional escolhe, A entra. Mostra dinheiro, insígnias e tempo." } };
        static const char *const bt[BM_STYLES][2] = {
            { "Clássico", "Os botões coloridos originais. Esquerda e direita escolhem." },
            { "Cartões", "Cartões claros no estilo das caixas de HP. Esquerda e direita escolhem." },
            { "Botões diretos", "Sem cursor: A luta, X abre a bolsa, Y a equipe e B foge (pede confirmação)." },
            { "Lista lateral", "Cima e baixo escolhem. Nos golpes, mostra poder, precisão e PP." } };
        for (int i = 0; i < MN_STYLES; i++) add(rows, &n, V_MENU + i, T_PICK, mn[i][0], mn[i][1])->cur = c->menuStyle == i;
        for (int i = 0; i < BM_STYLES; i++) add(rows, &n, V_BATTLE + i, T_PICK, bt[i][0], bt[i][1])->cur = c->battleStyle == i;
        break;
    }
    case PG_SCREEN:
        add_toggle(rows, &n, R_FULL, "Tela cheia", pc_gfx_fill(), "Estica a imagem até as bordas, sem deformar.");
        add_seg(rows, &n, R_SCALE, "Tamanho da imagem", pc_gfx_scale() >= 25 ? 2 : pc_gfx_scale() >= 20 ? 1 : 0,
                pc_gfx_fill() ? "Desligue a Tela cheia para escolher o tamanho." : "Quanto a imagem do DS é ampliada, com bordas pretas em volta.", "1x", "2x", "2,5x", NULL)->off = pc_gfx_fill();
        add_seg(rows, &n, R_UPS, "Contorno dos pixels", c->upscaleSharp ? 1 : 0, "Suave: a imagem treme menos quando o mapa se move. Nítido: pixels mais marcados.", "Suave", "Nítido", NULL, NULL);
        add_toggle(rows, &n, R_VSYNC, "Sincronia vertical", pc_gfx_vsync(), "VSync: evita cortes na imagem. Não muda a velocidade do jogo.");
        add_toggle(rows, &n, R_FPS, "Mostrar FPS", pc_gfx_fps(), "Quadros por segundo no canto da tela.");
        add_toggle(rows, &n, R_TEMP, "Mostrar temperatura", pc_gfx_temp(), "Temperatura do aparelho, junto do FPS.");
        break;
    case PG_GFX: {
        const bool hi = pc_gfx_hires3d() == 1;
        int fr = 0;
        for (int i = 0; i < 4; i++) if (k_frames[i] == pc_frame_limit()) fr = i;
        add_toggle(rows, &n, R_HIRES, "3D em alta resolução", hi, "Cenários 3D com o dobro da nitidez. Exige mais do aparelho.");
        if (pc_gfx_aa3d_available()) {   /* hidden once the GPU refused the MSAA target */
            add_toggle(rows, &n, R_AA, "Suavizar bordas do 3D", !hi && c->aa3d, hi ? "Indisponível com o 3D em alta resolução." : "Antisserrilhado 4x: tira os degraus das bordas.");
            rows[n - 1].off = hi;
        }
        add_seg(rows, &n, R_TEX, "Texturas do 3D", !hi && c->texFilter3d ? 1 : 0, hi ? "Indisponível com o 3D em alta resolução." : "Original: pixels nítidos, como no DS. Suave: cintila menos.", "Original", "Suave", NULL, NULL)->off = hi;
        add_seg(rows, &n, R_FRAMES, "Quadros por segundo", fr, "Menos quadros gastam menos bateria. A velocidade do jogo não muda.", "60", "45", "30", "20");
        add_toggle(rows, &n, R_FSKIP, "Pular quadros atrasados", pc_frameskip_auto(), "Se o aparelho não acompanhar, pula o desenho para o jogo não ficar lento.");
        break;
    }
    case PG_KEYS: {
        static const struct { int id; const char *label; int hk; const char *hint; } defs[3] = {
            { K_FF, "Acelerar o jogo", PC_HOTKEY_FF_CYCLE, "Cada toque aumenta a velocidade." },
            { K_RUN, "Tênis de corrida", PC_HOTKEY_RUN_TOGGLE, "Liga e desliga a corrida." },
            { K_FLIP, "Mostrar a outra tela", PC_HOTKEY_FLIP_SCREEN, "Troca entre as duas telas do DS." },
        };
        const PcPadBind *pads[3] = { &c->padFF, &c->padRun, &c->padFlip };
        for (int i = 0; i < 3; i++) {
            Row *r = add(rows, &n, defs[i].id, T_BIND, defs[i].label, defs[i].hint);
            if (c->hotkeys[defs[i].hk][0] != 0) pc_key_str(c->hotkeys[defs[i].hk][0], r->v1, sizeof r->v1);
            if (pads[i]->a >= 0) pc_padbind_str(pads[i], r->v2, sizeof r->v2, true);
        }
        add(rows, &n, K_RESET, T_ACTION, "Restaurar atalhos", "Volta aos atalhos que vieram com o jogo.");
        break;
    }
    case PG_HELP:
        for (int i = help_first(); i < HELP_TOPICS; i++)
            help_progress(i, add(rows, &n, H_TOPIC + i, T_LINK, k_help[i].name, k_help[i].hint)->v1, sizeof rows[0].v1);
        break;
    default:
        add_toggle(rows, &n, Q_EXP, "Exp. Share cedo", c->qolExpShare, "O Prof. Elm envia um Exp. Share logo no começo, uma única vez.");
        if (c->qolPure) break;   /* "SS" / "HG" editions of the port maker: only the Mix has these */
        add_toggle(rows, &n, Q_HG, QOL_OTHER_POKEMON, c->qolHgExcl, "Os exclusivos da outra versão também aparecem na grama.");
        add_toggle(rows, &n, Q_KYO, QOL_TOWER_QUEST, c->qolKyogre, "O orbe chega com 8 insígnias. A torre exige Rock Climb.");
        add_toggle(rows, &n, Q_LATI, "Missão: Latias e Latios", c->qolLati, "Começa depois de vencer o Campeão.");
        add_toggle(rows, &n, Q_CELEBI, "Missão: Celebi", c->qolCelebi, "Acontece no santuário da Ilex Forest.");
        add_toggle(rows, &n, Q_ARCEUS, "Missão: Arceus", c->qolArceus, "Começa depois de vencer o Campeão e o Red.");
        add_toggle(rows, &n, Q_DEX, "Pokédex completa", c->qolDex, "Dá para ter os 493 em um só save. Veja como em Ajuda.");
        break;
    }
    return n;
}

static void save(const char *section, const char *key, const char *value, const char *comment) {
    if (!pc_config_save_value(section, key, value, comment)) pc_warn("menu: cannot write config.ini (%s)", key);
}

static void say(const char *m) {
    snprintf(s_msg, sizeof s_msg, "%s", m);
    s_msg_ttl = 150;
}

/* next option of n: the arrows stop at the ends, A (dir 0) goes round */
static int step_opt(int cur, int dir, int n) {
    if (dir == 0) return (cur + 1) % n;
    cur += dir;
    return cur < 0 ? 0 : cur >= n ? n - 1 : cur;
}

static void change(int id, int dir) {
    PcConfig *c = pc_config_mut();
    char v[16];
    if (id >= V_MENU && id < V_BATTLE) {
        c->menuStyle = id - V_MENU;
        save("display", "menu_style", k_menu_cfg[c->menuStyle], "main menu (SELECT): wheel, ring, list or grid (Port menu > Visual)");
        say("Menu principal trocado.");
        return;
    }
    if (id >= V_BATTLE && id < V_END) {
        c->battleStyle = id - V_BATTLE;
        save("display", "battle_style", k_battle_cfg[c->battleStyle], "battle buttons: classic, cards, direct or list (Port menu > Visual)");
        pc_bmenu_restyle();
        say("Botões de batalha trocados.");
        return;
    }
    switch (id) {
    case R_SCALE: {
        static const int v10[3] = { 10, 20, 25 };
        int m = step_opt(pc_gfx_scale() >= 25 ? 2 : pc_gfx_scale() >= 20 ? 1 : 0, dir, 3);
        pc_gfx_set_scale(v10[m]);
        c->scale10 = v10[m];
        save("display", "scale", k_scale_cfg[m], "single layout: size of the DS image, 1 / 2 / 2.5 (Port menu)");
        save("display", "fullscreen", pc_gfx_fill() ? "1" : "0", "single layout: stretch to the window keeping 4:3 (Port menu)");
        break;
    }
    case R_FULL:
        pc_gfx_set_fill(!pc_gfx_fill());
        c->fullFill = pc_gfx_fill();
        c->scale10 = pc_gfx_scale();
        save("display", "scale", pc_gfx_scale() >= 25 ? "2.5" : pc_gfx_scale() >= 20 ? "2" : "1", "single layout: size of the DS image, 1 / 2 / 2.5 (Port menu)");
        save("display", "fullscreen", pc_gfx_fill() ? "1" : "0", "single layout: stretch to the window keeping 4:3 (Port menu)");
        break;
    case R_HIRES:
        pc_gfx_set_hires3d(pc_gfx_hires3d() != 1);
        c->hires3d = pc_gfx_hires3d() == 1;
        save("display", "hires_3d", c->hires3d ? "1" : "0", "3D at 2x internal resolution (Port menu)");
        break;
    case R_SOUND: {
        int q = step_opt(pc_snd_quality() ? 0 : 1, dir, 2) == 0;
        if (q == pc_snd_quality()) break;
        pc_audio_lock();
        pc_snd_set_quality(q);
        pc_audio_unlock();
        c->soundQuality = pc_snd_quality();
        save("options", "sound_quality", c->soundQuality ? "smooth" : "original", "smooth = interpolated + gentle low-pass, original = raw DS mixer (Port menu)");
        break;
    }
    case R_VSYNC:
        pc_gfx_set_vsync(!pc_gfx_vsync());
        c->vsync = pc_gfx_vsync();
        save("display", "vsync", pc_gfx_vsync() ? "1" : "0", "vsync on the swap only; game speed is still the DS clock x fast-forward (Port menu)");
        break;
    case R_FPS:
        pc_gfx_set_fps(!pc_gfx_fps());
        c->showFps = pc_gfx_fps();
        save("display", "show_fps", pc_gfx_fps() ? "1" : "0", "FPS meter on screen (Port menu)");
        break;
    case R_TEMP:
        pc_gfx_set_temp(!pc_gfx_temp());
        c->showTemp = pc_gfx_temp();
        save("display", "show_temp", pc_gfx_temp() ? "1" : "0", "CPU/GPU temperature on screen (Port menu)");
        break;
    case R_LANG: {
        int cur = strcmp(c->language, "pt") == 0 || (strcmp(c->language, "auto") == 0 && pc_lang_is_pt()) ? 0 : 1;
        int idx = step_opt(cur, dir, 2);
        if (idx == cur) break;
        SDL_strlcpy(c->language, k_lang_codes[idx], sizeof c->language);
        save("options", "language", c->language, NULL);
        say("O idioma novo vale ao reiniciar o jogo.");
        break;
    }
    case C_MODE:
        c->clockAdjusted = !c->clockAdjusted;
        save("clock", "mode", c->clockAdjusted ? "adjusted" : "real", "in-game clock: real (system time) or adjusted (system time + offset_minutes) (Port menu)");
        break;
    case C_HOUR: case C_MIN: case C_DAY: {
        /* shift the offset; hour and minute wrap inside the day (the date does not move) */
        struct tm t;
        int delta;
        clock_now(&t);
        if (id == C_HOUR) delta = ((t.tm_hour + dir + 24) % 24 - t.tm_hour) * 60;
        else if (id == C_MIN) delta = (t.tm_min + dir + 60) % 60 - t.tm_min;
        else delta = dir * 1440;
        c->clockAdjusted = 1;
        c->clockOffsetMin += delta;
        save("clock", "mode", "adjusted", NULL);
        snprintf(v, sizeof v, "%d", c->clockOffsetMin);
        save("clock", "offset_minutes", v, "minutes added to the system time while mode = adjusted (Port menu)");
        break;
    }
    case R_UPS: {
        int s = step_opt(c->upscaleSharp ? 1 : 0, dir, 2);
        if (s == (c->upscaleSharp ? 1 : 0)) break;
        c->upscaleSharp = s;
        save("display", "upscaler", c->upscaleSharp ? "sharp" : "smooth", "non-integer zoom: smooth (less shimmer) or sharp (old) (Port menu)");
        break;
    }
    case R_FRAMES: {
        static const char *const cfg[4] = { "60", "45", "30", "20" };
        int idx = 0;
        for (int i = 0; i < 4; i++) if (k_frames[i] == pc_frame_limit()) idx = i;
        idx = step_opt(idx, dir, 4);
        pc_set_frame_limit(k_frames[idx]);
        c->frameLimit = k_frames[idx];
        save("display", "frame_limit", cfg[idx], "frames drawn: 60 / 45 / 30 / 20; game speed unchanged (Port menu)");
        break;
    }
    case R_FSKIP: {
        const bool on = !pc_frameskip_auto();
        pc_set_frameskip_auto(on);
        c->frameskipAuto = on;
        save("display", "frameskip_auto", on ? "1" : "0", "skip drawing a frame after a late one (Port menu)");
        break;
    }
    case R_AA:
        if (pc_gfx_hires3d() == 1 || !pc_gfx_aa3d_available()) break;
        c->aa3d = !c->aa3d;
        pc_gfx_apply_3d_quality();
        save("display", "antialias_3d", c->aa3d ? "1" : "0", "4x anti-aliasing of the 3D scene, GLES 3D only (Port menu)");
        break;
    case R_TEX: {
        if (pc_gfx_hires3d() == 1) break;
        int t = step_opt(c->texFilter3d ? 1 : 0, dir, 2);
        if (t == (c->texFilter3d ? 1 : 0)) break;
        c->texFilter3d = t;
        pc_gfx_apply_3d_quality();
        save("display", "texture_filter_3d", c->texFilter3d ? "1" : "0", "1 bilinear 3D textures, 0 nearest like the DS (Port menu)");
        break;
    }
    case Q_EXP:
        c->qolExpShare = !c->qolExpShare;
        save("qol", "exp_share_early", c->qolExpShare ? "1" : "0", "Prof. Elm gives an Exp. Share once the starter is owned (Port menu)");
        break;
    case Q_HG:
        c->qolHgExcl = !c->qolHgExcl;
        save("qol", "hg_exclusives", c->qolHgExcl ? "1" : "0", "the other version's exclusives appear in the wild (non-legendaries, from the start) (Port menu)");
        break;
    case Q_KYO: c->qolKyogre = !c->qolKyogre; save("qol", "quest_kyogre", c->qolKyogre ? "1" : "0", "Kyogre quest: Blue Orb after 8 badges (Port menu)"); break;
    case Q_LATI: c->qolLati = !c->qolLati; save("qol", "quest_latis", c->qolLati ? "1" : "0", "Latias and Latios quest after the Champion (Port menu)"); break;
    case Q_CELEBI: c->qolCelebi = !c->qolCelebi; save("qol", "quest_celebi", c->qolCelebi ? "1" : "0", "Celebi quest at the Ilex Forest shrine (Port menu)"); break;
    case Q_DEX: c->qolDex = !c->qolDex; save("qol", "complete_dex", c->qolDex ? "1" : "0", "every species in one save (Port menu)"); break;
    case Q_ARCEUS: c->qolArceus = !c->qolArceus; save("qol", "quest_arceus", c->qolArceus ? "1" : "0", "Arceus quest after Champion and Red (Port menu)"); break;
    case R_FFMAX: {
        int m = step_opt(c->ffMaxX100 / 100 - 2, dir, 4) + 2;
        c->ffMaxX100 = m * 100;
        snprintf(v, sizeof v, "%d", m);
        save("options", "fast_forward_cycle_max", v, "fast-forward button cycle: highest speed, 2..5 times (Port menu)");
        s_speed_dirty = true;
        break;
    }
    }
}

/* ------------------------------------------------------------ rebinding */
typedef struct {
    bool active;
    int  id, ttl, n;
    bool armed;
    int  btn[2];
} Capture;
static Capture s_cap;

static const char *hk_key_name(int id) { return id == K_FF ? "FastForwardCycle" : id == K_RUN ? "RunToggle" : "FlipScreen"; }
static const char *hk_pad_name(int id) { return id == K_FF ? "FastForwardCyclePad" : id == K_RUN ? "RunTogglePad" : "FlipScreenPad"; }
static int hk_index(int id) { return id == K_FF ? PC_HOTKEY_FF_CYCLE : id == K_RUN ? PC_HOTKEY_RUN_TOGGLE : PC_HOTKEY_FLIP_SCREEN; }
static PcPadBind *hk_pad(int id) {
    PcConfig *c = pc_config_mut();
    return id == K_FF ? &c->padFF : id == K_RUN ? &c->padRun : &c->padFlip;
}

static void store_pad(int id, PcPadBind b) {
    char s[64];
    *hk_pad(id) = b;
    pc_padbind_str(&b, s, sizeof s, false);
    save("hotkeys", hk_pad_name(id), s, NULL);
}

static void store_key(int id, int32_t key) {
    PcConfig *c = pc_config_mut();
    if (key != 0) {   /* a key does one thing: take it from the other shortcuts */
        for (int h = 0; h < PC_HOTKEY_COUNT; h++) {
            if (h == hk_index(id)) continue;
            for (int j = 0; j < PC_MAX_BINDINGS; j++) if (c->hotkeys[h][j] == key) c->hotkeys[h][j] = 0;
        }
    }
    memset(c->hotkeys[hk_index(id)], 0, sizeof c->hotkeys[0]);
    c->hotkeys[hk_index(id)][0] = key;
    char s[64] = "";
    if (key != 0) snprintf(s, sizeof s, "%s", SDL_GetKeyName((SDL_Keycode)key));
    save("hotkeys", hk_key_name(id), s, NULL);
}

static void reset_keys(void) {
    store_key(K_FF, SDLK_F5);
    store_key(K_RUN, 0);
    store_key(K_FLIP, SDLK_F6);
    store_pad(K_FF, (PcPadBind){ PC_PAD_TRIGGER_RIGHT, -1 });
    store_pad(K_RUN, (PcPadBind){ SDL_CONTROLLER_BUTTON_LEFTSTICK, -1 });
    store_pad(K_FLIP, (PcPadBind){ SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER });
}

/* Returns true when the capture ended. */
static bool capture_step(int32_t key, uint32_t pad) {
    if (--s_cap.ttl <= 0) { say("Tempo esgotado."); return true; }
    if (key == pc_config()->hotkeys[PC_HOTKEY_MENU][0]) key = 0;   /* the menu key stays the menu key */
    if (key != 0) {
        if (key == SDLK_ESCAPE) { say("Cancelado."); return true; }
        store_key(s_cap.id, key);
        say("Tecla salva.");
        return true;
    }
    if (!s_cap.armed) {   /* wait for the buttons used to start the capture to be let go */
        if (pad == 0) s_cap.armed = true;
        return false;
    }
    if (pad != 0) {
        for (int b = 0; b < 32; b++) {
            if (!(pad >> b & 1)) continue;
            int btn = b == 30 ? PC_PAD_TRIGGER_LEFT : b == 31 ? PC_PAD_TRIGGER_RIGHT : b;
            if (s_cap.n < 2 && btn != s_cap.btn[0]) s_cap.btn[s_cap.n++] = btn;
        }
        return false;
    }
    if (s_cap.n > 0) {
        store_pad(s_cap.id, (PcPadBind){ s_cap.btn[0], s_cap.n > 1 ? s_cap.btn[1] : -1 });
        say("Botão salvo.");
        return true;
    }
    return false;
}

/* ---------------------------------------------------------- test script */
typedef struct { int frame, type; uint16_t mask; int32_t key; uint32_t pad; char name[64]; } MEvent;
enum { ME_BUTTONS, ME_KEY, ME_PAD, ME_SHOT, ME_MENU };
static MEvent s_ev[128];
static int    s_nev = -1;

static uint16_t menu_keys(const char *s) {
    static const struct { const char *n; uint16_t b; } t[] = { { "UP", PC_PAD_UP }, { "DOWN", PC_PAD_DOWN }, { "LEFT", PC_PAD_LEFT },
        { "RIGHT", PC_PAD_RIGHT }, { "A", PC_PAD_A }, { "B", PC_PAD_B }, { "X", PC_PAD_X }, { "L", PC_PAD_L }, { "R", PC_PAD_R }, { "START", PC_PAD_START } };
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) if (strcmp(s, t[i].n) == 0) return t[i].b;
    return 0;
}

static void read_script(void) {
    s_nev = 0;
    const char *e = getenv("PHG_MENU_SCRIPT");
    if (e == NULL || e[0] == '\0') return;
    char buf[2048];
    SDL_strlcpy(buf, e, sizeof buf);
    char *sp1; for (char *tok = strtok_r(buf, ",", &sp1); tok != NULL && s_nev < 128; tok = strtok_r(NULL, ",", &sp1)) {
        char *colon = strchr(tok, ':');
        if (colon == NULL) continue;
        MEvent *m = &s_ev[s_nev];
        memset(m, 0, sizeof *m);
        m->frame = atoi(tok);
        const char *a = colon + 1;
        if (a[0] == '@') { m->type = ME_SHOT; SDL_strlcpy(m->name, a + 1, sizeof m->name); }
        else if (strcmp(a, "MENU") == 0) m->type = ME_MENU;
        else if (strncmp(a, "KEY", 3) == 0) { m->type = ME_KEY; m->key = (int32_t)SDL_GetKeyFromName(a + 3); }
        else if (strncmp(a, "PAD", 3) == 0) {
            m->type = ME_PAD;
            char pb[64];
            SDL_strlcpy(pb, a + 3, sizeof pb);
            char *sp2; for (char *t2 = strtok_r(pb, "+", &sp2); t2 != NULL; t2 = strtok_r(NULL, "+", &sp2)) {
                int bt = strcmp(t2, "lefttrigger") == 0 ? 30 : strcmp(t2, "righttrigger") == 0 ? 31 : (int)SDL_GameControllerGetButtonFromString(t2);
                if (bt >= 0 && bt < 32) m->pad |= 1u << bt;
            }
        } else { m->type = ME_BUTTONS; char kb[32]; SDL_strlcpy(kb, a, sizeof kb);
            char *sp3; for (char *t2 = strtok_r(kb, "+", &sp3); t2 != NULL; t2 = strtok_r(NULL, "+", &sp3)) m->mask |= menu_keys(t2); }
        s_nev++;
    }
    pc_log("menu script: %d events", s_nev);
}

/* ------------------------------------------------------------------ run */
static void leave_game(void) {
    pc_log("menu: quitting the game");
    pc_save_flush();
    exit(0);
}

static void shot(const char *name) {
    const char *dir = getenv("PHG_MENU_SHOT_DIR");
    char path[600];
    snprintf(path, sizeof path, "%s/%s.png", dir != NULL && dir[0] != '\0' ? dir : ".", name);
    if (pc_write_png(path, s_img, MW, MH)) pc_log("menu: shot %s", path);
}

static bool nav_fire(int *cnt, bool down) {
    if (!down) { *cnt = 0; return false; }
    (*cnt)++;
    return *cnt == 1 || (*cnt > 18 && (*cnt - 18) % 5 == 0);
}

/* ------------------------------------------------------------- previews */
/* A battle to show the panel on when the game is not in one. */
static void scene_battle(uint32_t *out) {
    UiCv cv = { out, MW, MH };
    ui_box(&cv, 0, 0, MW, 200, 0, UI_RGB(118, 190, 236), UI_RGB(214, 238, 246));
    ui_box(&cv, 0, 200, MW, 280, 0, UI_RGB(150, 206, 120), UI_RGB(96, 164, 84));
    ui_box(&cv, 340, 176, 280, 62, 31, UI_RGB(186, 222, 142), UI_RGB(128, 184, 98));
    ui_box(&cv, -40, 318, 380, 90, 45, UI_RGB(186, 222, 142), UI_RGB(118, 176, 92));
    static const int ball[2][3] = { { 480, 148, 58 }, { 150, 284, 84 } };
    for (int i = 0; i < 2; i++) {      /* Poke Balls in place of the Pokemon */
        int x = ball[i][0], y = ball[i][1], r = ball[i][2];
        ui_disc(&cv, x, y, r, UI_RGB(40, 44, 56));
        ui_box(&cv, x - r + 5, y - r + 5, 2 * r - 10, 2 * r - 10, r - 5, UI_RGB(240, 92, 84), UI_RGB(214, 52, 52));
        for (int j = y; j < y + r - 4; j++)       /* lower half white */
            for (int k = x - r; k < x + r; k++) {
                int dx = k - x, dy = j - y;
                if (dx * dx + dy * dy < (r - 6) * (r - 6) && j >= 0 && k >= 0) out[j * MW + k] = UI_RGB(246, 247, 250);
            }
        ui_fill(&cv, x - r + 4, y - r / 14 - 1, 2 * r - 8, r / 7 + 2, UI_RGB(40, 44, 56));
        ui_disc(&cv, x, y, r * .3f, UI_RGB(40, 44, 56));
        ui_disc(&cv, x, y, r * .19f, UI_WHITE);
    }
    static const struct { int x, y; const char *name, *lv; float hp; } hud[2] = { { 0, 44, "HOOTHOOT", "Lv. 12", 1.f }, { 336, 236, "TOTODILE", "Lv. 14", .62f } };
    for (int i = 0; i < 2; i++) {
        ui_box(&cv, hud[i].x - 20, hud[i].y, 324, 84, 16, UI_RGB(52, 58, 72), UI_RGB(52, 58, 72));
        ui_box(&cv, hud[i].x - 16, hud[i].y + 4, 316, 76, 13, UI_PAPER, UI_RGB(218, 222, 226));
        ui_text(&cv, hud[i].x + 16, hud[i].y + 28, hud[i].name, 28, -1, UI_INK);
        ui_text(&cv, hud[i].x + 284, hud[i].y + 28, hud[i].lv, 24, 1, UI_INK);
        ui_box(&cv, hud[i].x + 16, hud[i].y + 53, 268, 14, 7, UI_RGB(70, 76, 92), UI_RGB(70, 76, 92));
        ui_box(&cv, hud[i].x + 18, hud[i].y + 55, 264 * hud[i].hp, 10, 5, UI_RGB(96, 208, 104), UI_RGB(60, 176, 78));
    }
}

/* area average of a MW x MH image into w x h at (x, y) of the menu */
static void shrink(const uint32_t *src, int x, int y, int w, int h) {
    for (int j = 0; j < h; j++) {
        int y0 = j * MH * 16 / h, y1 = (j + 1) * MH * 16 / h;
        for (int i = 0; i < w; i++) {
            int x0 = i * MW * 16 / w, x1 = (i + 1) * MW * 16 / w;
            uint32_t s[3] = { 0, 0, 0 }, tot = 0;
            for (int sy = y0 >> 4; sy << 4 < y1; sy++) {
                int wy = ((sy + 1) << 4 < y1 ? (sy + 1) << 4 : y1) - (sy << 4 > y0 ? sy << 4 : y0);
                for (int sx = x0 >> 4; sx << 4 < x1; sx++) {
                    int k = wy * (((sx + 1) << 4 < x1 ? (sx + 1) << 4 : x1) - (sx << 4 > x0 ? sx << 4 : x0));
                    uint32_t p = src[sy * MW + sx];
                    s[0] += (p & 255) * (uint32_t)k, s[1] += (p >> 8 & 255) * (uint32_t)k, s[2] += (p >> 16 & 255) * (uint32_t)k;
                    tot += (uint32_t)k;
                }
            }
            s_img[(y + j) * MW + x + i] = RGB(s[0] / tot, s[1] / tot, s[2] / tot);
        }
    }
}

/* the real drawing code of the design, over the paused game (or the sample battle) */
static void draw_preview(int id, int x, int y, int w, int h) {
    static uint32_t scene[MW * MH], over[MW * MH];
    if (id >= V_BATTLE) {
        if (pc_bmenu_visible()) memcpy(scene, s_game, sizeof scene);
        else scene_battle(scene);
        pc_bmenu_preview(id - V_BATTLE, scene + MW * 360);
    } else {
        memcpy(scene, s_game, sizeof scene);
        pc_wheel_preview(id - V_MENU, over);
        for (int i = 0; i < MW * MH; i++) {
            uint32_t p = over[i], a = p >> 24, d = scene[i];
            if (a == 0) continue;
            scene[i] = RGB(((p & 255) * a + (d & 255) * (255 - a)) / 255, ((p >> 8 & 255) * a + (d >> 8 & 255) * (255 - a)) / 255,
                           ((p >> 16 & 255) * a + (d >> 16 & 255) * (255 - a)) / 255);
        }
    }
    ui_glow(&s_cv, x - 4, y - 2, w + 8, h + 8, 10, 14, UI_RGBA(0, 0, 0, 150));
    shrink(scene, x, y, w, h);
    ui_line_box(&s_cv, x - 4, y - 4, w + 8, h + 8, 10, 5, UI_RGB(246, 247, 250));
}

/* ----------------------------------------------------------------- draw */
#define ROW_X 24
#define ROW_W 592
static int s_rowH = 42;   /* 42 up to seven rows; an eighth (Ajuda) makes them all shorter */
#define ROW_H s_rowH
#define ROW_Y 86

static void draw_tabs(void) {
    bool focus = s_sel[s_page] < 0;
    const int x0 = 57, w = (MW - 2 * x0) / PG_COUNT;
    ui_box(&s_cv, 12, 10, MW - 24, 60, 20, UI_RGBA(10, 12, 22, 130), UI_RGBA(10, 12, 22, 130));
    ui_badge(&s_cv, 21, 40, "L1", 24, UI_RGBA(255, 255, 255, 38), SOFT);
    ui_badge(&s_cv, MW - 21 - (ui_text_w("R1", 17) + 14), 40, "R1", 24, UI_RGBA(255, 255, 255, 38), SOFT);
    for (int i = 0; i < PG_COUNT; i++) {
        int cx = x0 + i * w + w / 2;
        bool on = i == (int)s_page;
        if (on) {
            ui_box(&s_cv, cx - w / 2 + 2, 14, w - 4, 52, 16, UI_RGB(255, 214, 92), UI_RGB(250, 190, 48));
            if (focus) ui_line_box(&s_cv, cx - w / 2, 12, w, 56, 18, 3, UI_WHITE);
        }
        if (k_tabs[i].icon >= 0) ui_icon(&s_cv, k_tabs[i].icon, cx, 31, 22, on ? UI_INK : SOFT);
        else {
            ui_ring(&s_cv, cx, 31, 11, 2, on ? UI_INK : SOFT);
            ui_text(&s_cv, cx, 31, "?", 17, 0, on ? UI_INK : SOFT);
        }
        ui_text(&s_cv, cx, 54, k_tabs[i].name, 15, 0, on ? UI_INK : SOFT);
    }
}

static int chip(int right, int mid, const char *s, uint32_t fill, uint32_t ink) {   /* right aligned; returns its left */
    int w = ui_text_w(s, 17) + 22;
    ui_box(&s_cv, right - w, mid - 14, w, 28, 9, fill, fill);
    ui_text(&s_cv, right - w / 2, mid, s, 17, 0, ink);
    return right - w;
}

static void draw_row(const Row *r, int y, bool sel) {
    const int mid = y + ROW_H / 2, right = ROW_X + ROW_W - 14;
    uint32_t ink = sel ? UI_INK : TXT;
    if (sel) {
        ui_glow(&s_cv, ROW_X, y + 3, ROW_W, ROW_H - 2, 13, 7, UI_RGBA(0, 0, 0, 80));
        ui_box(&s_cv, ROW_X, y + 1, ROW_W, ROW_H - 2, 13, UI_WHITE, UI_RGB(238, 241, 246));
    }
    if (r->off) ink = sel ? UI_RGB(140, 146, 160) : FAINT;
    if (r->id == R_QUIT) ink = sel ? UI_RGB(206, 44, 44) : UI_RGB(255, 142, 134);
    int x = ROW_X + 18;
    if (r->type == T_ACTION) {
        int icon = r->id == R_RESUME ? UI_I_PLAY : r->id == R_QUIT ? UI_I_POWER : r->id == R_FLIP ? UI_I_SWAP : UI_I_BACK;
        ui_icon(&s_cv, icon, x + 10, mid, 22, ink);
        x += 30;
    }
    ui_text(&s_cv, x, mid, r->label, 19, -1, ink);
    switch (r->type) {
    case T_TOGGLE: {
        uint32_t t = r->off ? UI_RGBA(140, 148, 168, 110) : r->cur ? UI_RGB(62, 174, 92) : sel ? UI_RGB(176, 183, 197) : UI_RGBA(255, 255, 255, 58);
        ui_box(&s_cv, right - 50, mid - 13, 50, 26, 13, t, t);
        ui_disc(&s_cv, r->cur ? right - 13 : right - 37, mid, 10, r->off ? UI_RGB(196, 201, 212) : UI_WHITE);
        ui_text(&s_cv, right - 60, mid, r->cur ? "Ligado" : "Desligado", 15, 1, r->off ? ink : sel ? UI_RGB(96, 103, 120) : SOFT);
        break;
    }
    case T_SEG: {
        int w[4], tot = 0;
        for (int i = 0; i < r->nopt; i++) {
            w[i] = ui_text_w(r->opt[i], 17) + 26;
            if (w[i] < 52) w[i] = 52;
            tot += w[i];
        }
        int sx = right - tot;
        uint32_t t = sel ? UI_RGB(218, 223, 232) : UI_RGBA(10, 12, 22, 110);
        ui_box(&s_cv, sx - 3, mid - 16, tot + 6, 32, 11, t, t);
        for (int i = 0; i < r->nopt; i++) {
            bool on = i == r->cur;
            if (on) {
                uint32_t c = r->off ? UI_RGBA(140, 148, 168, 150) : sel ? UI_BLUE : UI_RGBA(255, 255, 255, 62);
                ui_box(&s_cv, sx, mid - 13, w[i], 26, 9, c, c);
            }
            ui_text(&s_cv, sx + w[i] / 2, mid, r->opt[i], 17, 0, on ? UI_WHITE : r->off ? ink : sel ? UI_RGB(92, 99, 116) : SOFT);
            sx += w[i];
        }
        break;
    }
    case T_LINK:
        ui_icon(&s_cv, UI_I_CHEV_R, right - 8, mid, 26, sel ? UI_BLUE : SOFT);
        ui_text(&s_cv, right - 26, mid, r->v1, 17, 1, sel ? UI_BLUE : UI_GOLD);
        break;
    case T_BIND: {
        uint32_t fill = sel ? UI_BLUE : UI_RGBA(255, 255, 255, 44), key = sel ? UI_RGB(218, 223, 232) : UI_RGBA(10, 12, 22, 110);
        int xr = right;
        if (r->v2[0] != '\0') xr = chip(xr, mid, r->v2, fill, UI_WHITE) - 8;
        if (r->v1[0] != '\0') chip(xr, mid, r->v1, key, sel ? UI_RGB(92, 99, 116) : SOFT);
        if (r->v1[0] == '\0' && r->v2[0] == '\0') ui_text(&s_cv, right, mid, "Sem atalho", 17, 1, sel ? UI_RGB(130, 137, 152) : FAINT);
        break;
    }
    }
}

static void draw_look(const Row *rows, int n, int sel) {
    const int x = 20, w = 206, rh = 29;
    int y = 82;
    ui_box(&s_cv, x, y, w, 302, 18, CARD, CARD);
    for (int i = 0; i < n; i++) {
        if (i == 0 || i == MN_STYLES) {
            if (i != 0) ui_fill(&s_cv, x + 16, y + 8, w - 32, 1, UI_RGBA(255, 255, 255, 36));
            y += i != 0 ? 9 : 2;
            ui_text(&s_cv, x + 16, y + 13, i == 0 ? "MENU PRINCIPAL" : "BATALHA", 15, -1, UI_GOLD);
            y += 26;
        }
        bool on = i == sel;
        int mid = y + rh / 2;
        if (on) ui_box(&s_cv, x + 6, y, w - 12, rh, 10, UI_WHITE, UI_RGB(238, 241, 246));
        ui_text(&s_cv, x + 18, mid, rows[i].label, 17, -1, on ? UI_INK : TXT);
        if (rows[i].cur) {
            ui_disc(&s_cv, x + w - 24, mid, 10, UI_RGB(62, 174, 92));
            ui_icon(&s_cv, UI_I_CHECK, x + w - 24, mid, 18, UI_WHITE);
        }
        y += rh;
    }
    int id = -1;
    for (int i = 0; i < n; i++)
        if (sel < 0 ? rows[i].cur && id < 0 : i == sel) id = rows[i].id;
    draw_preview(id < 0 ? V_MENU : id, 240, 88, 384, 288);
}

/* footer: what each button does now */
static int legend(int x, const char *key, uint32_t c, const char *what) {
    x += ui_badge(&s_cv, x, 460, key, 22, c, UI_WHITE) + 6;
    return x + ui_text(&s_cv, x, 460, what, 15, -1, SOFT) + 18;
}

static void draw_page(void) {
    Row rows[12];
    int n = build_rows(rows), sel = s_sel[s_page];
    memcpy(s_img, s_base, sizeof s_img);
    draw_tabs();
    if (s_page == PG_LOOK) {
        draw_look(rows, n, sel);
    } else {
        s_rowH = n > 7 ? 294 / n : 42;
        ui_box(&s_cv, ROW_X - 6, ROW_Y - 6, ROW_W + 12, n * ROW_H + 12, 18, CARD, CARD);
        for (int i = 0; i < n; i++) {
            if (i > 0 && i != sel && i - 1 != sel) ui_fill(&s_cv, ROW_X + 18, ROW_Y + i * ROW_H, ROW_W - 36, 1, UI_RGBA(255, 255, 255, 20));
            if (i != sel) draw_row(&rows[i], ROW_Y + i * ROW_H, false);
        }
        if (sel >= 0) draw_row(&rows[sel], ROW_Y + sel * ROW_H, true);
    }
    /* what the highlighted option does, or the last result */
    if (s_msg_ttl > 0) {
        ui_disc(&s_cv, 40, 411, 11, UI_RGB(62, 174, 92));
        ui_icon(&s_cv, UI_I_CHECK, 40, 411, 18, UI_WHITE);
        ui_text(&s_cv, 60, 411, s_msg, 19, -1, UI_WHITE);
    } else {
        const char *h = sel < 0 ? "Esquerda e direita trocam de aba. Baixo entra nas opções." : rows[sel].hint;
        ui_wrap(&s_cv, 30, ui_wrap(NULL, 0, 0, 580, 2, 0, h, 17, 0) > 1 ? 401 : 411, 580, 2, 22, h, 17, TXT);
    }
    ui_fill(&s_cv, 24, 438, MW - 48, 1, UI_RGBA(255, 255, 255, 36));
    int x = 26, type = sel < 0 ? -1 : rows[sel].type;
    if (type >= 0 && !rows[sel].off)
        x = legend(x, "A", UI_RED, type == T_BIND ? "Trocar botão" : type == T_PICK ? "Usar" : type == T_ACTION || type == T_LINK ? "Abrir" : "Mudar");
    if (type == T_BIND) x = legend(x, "X", UI_ORANGE, "Remover");
    x = legend(x, "B", UI_BLUE, "Voltar ao jogo");
    char cl[48];
    clock_text(cl, sizeof cl);
    int w = ui_text(&s_cv, MW - 26, 460, cl, 15, 1, SOFT);
    ui_icon(&s_cv, UI_I_CLOCK, MW - 26 - w - 15, 460, 18, SOFT);
}

/* ---------------------------------------------------------- boxes over the page */
static void box(int w, int h, int *x, int *y) {
    ui_fill(&s_cv, 0, 0, MW, MH, UI_RGBA(8, 10, 18, 178));
    *x = (MW - w) / 2, *y = (MH - h) / 2;
    ui_glow(&s_cv, *x, *y + 6, w, h, 24, 26, UI_RGBA(0, 0, 0, 170));
    ui_box(&s_cv, *x, *y, w, h, 24, UI_RGB(54, 61, 84), UI_RGB(36, 41, 58));
    ui_line_box(&s_cv, *x, *y, w, h, 24, 2, UI_RGBA(255, 255, 255, 40));
}

static void draw_quit(void) {
    int x, y;
    box(440, 214, &x, &y);
    ui_disc(&s_cv, MW / 2, y + 42, 22, UI_RED);
    ui_icon(&s_cv, UI_I_POWER, MW / 2, y + 42, 26, UI_WHITE);
    ui_text(&s_cv, MW / 2, y + 88, "Sair do jogo?", 24, 0, UI_WHITE);
    ui_text(&s_cv, MW / 2, y + 118, "O que você não salvou será perdido.", 17, 0, SOFT);
    ui_box(&s_cv, x + 24, y + 148, 190, 44, 14, UI_RGB(240, 90, 84), UI_RED);
    int lw = 28 + 9 + ui_text_w("Sair", 19), lx = x + 24 + (190 - lw) / 2;
    ui_badge(&s_cv, lx, y + 170, "A", 28, UI_WHITE, UI_RED);
    ui_text(&s_cv, lx + 37, y + 170, "Sair", 19, -1, UI_WHITE);
    ui_box(&s_cv, x + 226, y + 148, 190, 44, 14, UI_RGBA(255, 255, 255, 46), UI_RGBA(255, 255, 255, 46));
    lw = 28 + 9 + ui_text_w("Continuar", 19), lx = x + 226 + (190 - lw) / 2;
    ui_badge(&s_cv, lx, y + 170, "B", 28, UI_WHITE, UI_BLUE);
    ui_text(&s_cv, lx + 37, y + 170, "Continuar", 19, -1, UI_WHITE);
}

static void draw_clock(void) {
    int x, y;
    char b[16];
    struct tm t;
    const bool adj = pc_config()->clockAdjusted != 0;
    clock_now(&t);
    box(472, 306, &x, &y);
    ui_text(&s_cv, MW / 2, y + 34, "Relógio do jogo", 24, 0, UI_WHITE);
    /* real / adjusted */
    int sx = MW / 2 - 130;
    if (s_clockSel == 0) ui_line_box(&s_cv, sx - 8, y + 60, 276, 48, 17, 3, UI_GOLD);
    ui_box(&s_cv, sx - 3, y + 65, 266, 38, 13, UI_RGBA(10, 12, 22, 120), UI_RGBA(10, 12, 22, 120));
    for (int i = 0; i < 2; i++) {
        bool on = adj == (i == 1);
        if (on) ui_box(&s_cv, sx + i * 130, y + 68, 130, 32, 11, UI_BLUE, UI_BLUE);
        ui_text(&s_cv, sx + i * 130 + 65, y + 84, i == 0 ? "Hora real" : "Ajustado", 17, 0, on ? UI_WHITE : SOFT);
    }
    /* hour : minute   day */
    static const int fx[3] = { 26, 132, 250 }, fw[3] = { 88, 88, 196 };
    for (int i = 0; i < 3; i++) {
        bool on = s_clockSel == i + 1;
        int bx = x + fx[i], mid = y + 174;
        ui_box(&s_cv, bx, mid - 34, fw[i], 68, 16, on ? UI_WHITE : UI_RGBA(10, 12, 22, 120), on ? UI_RGB(236, 239, 245) : UI_RGBA(10, 12, 22, 120));
        if (on) {
            ui_icon(&s_cv, UI_I_UP, bx + fw[i] / 2.f, mid - 44, 26, UI_GOLD);
            ui_icon(&s_cv, UI_I_DOWN, bx + fw[i] / 2.f, mid + 45, 26, UI_GOLD);
        }
        if (i < 2) {
            snprintf(b, sizeof b, "%02d", i == 0 ? t.tm_hour : t.tm_min);
            ui_text(&s_cv, bx + fw[i] / 2, mid, b, 48, 0, on ? UI_INK : UI_WHITE);
        } else {
            snprintf(b, sizeof b, "%s %02d/%02d", k_wday[t.tm_wday], t.tm_mday, t.tm_mon + 1);
            ui_text(&s_cv, bx + fw[i] / 2, mid, b, 28, 0, on ? UI_INK : UI_WHITE);
        }
    }
    ui_text(&s_cv, x + 123, y + 172, ":", 48, 0, UI_WHITE);
    const char *h = s_clockSel == 0 ? (adj ? "O jogo usa a hora escolhida abaixo." : "O jogo segue a hora do aparelho.")
                  : s_clockSel == 3 ? "Avançar o dia pode disparar os eventos diários." : "Cima e baixo mudam. Esquerda e direita escolhem.";
    ui_text(&s_cv, MW / 2, y + 250, h, 17, 0, TXT);
    int lw = 22 + 6 + ui_text_w("Pronto", 15);
    int lx = MW / 2 - lw / 2;
    ui_badge(&s_cv, lx, y + 282, "B", 22, UI_BLUE, UI_WHITE);
    ui_text(&s_cv, lx + 28, y + 282, "Pronto", 15, -1, SOFT);
}

static void draw_capture(int ttl) {
    int x, y;
    char b[32];
    box(460, 202, &x, &y);
    ui_text(&s_cv, MW / 2, y + 40, "Aperte o novo botão", 24, 0, UI_WHITE);
    ui_text(&s_cv, MW / 2, y + 76, "Vale uma tecla, um botão ou dois botões juntos.", 17, 0, TXT);
    ui_text(&s_cv, MW / 2, y + 100, "Para dois, segure os dois e solte.", 17, 0, SOFT);
    ui_box(&s_cv, x + 40, y + 134, 380, 8, 4, UI_RGBA(10, 12, 22, 130), UI_RGBA(10, 12, 22, 130));
    ui_box(&s_cv, x + 40, y + 134, 380.f * (ttl / 60 + 1) / 9.f, 8, 4, UI_GOLD, UI_GOLD);
    snprintf(b, sizeof b, "Cancela em %d s", ttl / 60 + 1);
    ui_text(&s_cv, MW / 2, y + 168, b, 15, 0, SOFT);
}

/* ------------------------------------------------------------------ input */
/* the page itself (no box open) */
static void menu_input(bool a, bool b, bool up, bool dn, bool lf, bool rt, uint16_t pressed, bool *closing) {
    Row rows[12];
    int n = build_rows(rows), *sel = &s_sel[s_page];
    int tab = (pressed & PC_PAD_R) ? 1 : (pressed & PC_PAD_L) ? -1 : 0;
    if (b) { *closing = true; return; }
    if (*sel < 0 && (lf || rt)) tab = rt ? 1 : -1;
    if (tab != 0) {
        bool bar = *sel < 0 && (lf || rt);
        s_page = (Page)((s_page + tab + PG_COUNT) % PG_COUNT);
        s_sel[s_page] = bar ? -1 : 0;
        return;
    }
    if (up) { *sel = *sel < 0 ? n - 1 : *sel - 1; return; }      /* above the first row: the tabs */
    if (dn) { *sel = *sel == n - 1 ? -1 : *sel + 1; return; }
    if (*sel < 0) {
        if (a) *sel = 0;
        return;
    }
    const Row *r = &rows[*sel];
    switch (r->type) {
    case T_TOGGLE:
    case T_SEG:
        if (!r->off && (lf || rt || a)) change(r->id, a ? 0 : lf ? -1 : 1);
        break;
    case T_PICK:
        if (rt && *sel < MN_STYLES) *sel += MN_STYLES;           /* menu <-> battle */
        else if (lf && *sel >= MN_STYLES) *sel -= MN_STYLES;
        else if (a) change(r->id, 0);
        break;
    case T_LINK:
        if (r->id >= H_TOPIC) {
            if (a || rt) s_box = BOX_HELP, s_help = r->id - H_TOPIC, s_helpPage = 0;
        } else if (a || rt) s_box = BOX_CLOCK, s_clockSel = 0;
        break;
    case T_BIND:
        if (a) {
            s_cap = (Capture){ true, r->id, 60 * 8, 0, false, { -1, -1 } };
            (void)pc_input_take_raw_key();
        } else if (pressed & PC_PAD_X) {
            store_key(r->id, 0);
            store_pad(r->id, (PcPadBind){ -1, -1 });
            say("Atalho removido.");
        }
        break;
    default:
        if (!a) break;
        if (r->id == R_RESUME) *closing = true;
        else if (r->id == R_FLIP) { pc_gfx_single_flip(); *closing = true; }
        else if (r->id == R_QUIT) s_box = BOX_QUIT;
        else if (r->id == K_RESET) { reset_keys(); say("Atalhos restaurados."); }
        break;
    }
}

void pc_menu_run(void) {
    if (s_nev < 0) read_script();
    build_base();
    for (int i = 0; i < PG_COUNT; i++) s_sel[i] = 0;
    s_page = PG_GAME;
    s_box = BOX_NONE;
    s_speed_dirty = false;
    s_cap.active = false;
    s_msg_ttl = 0;

    pc_log("menu: open (game paused)");
    pc_input_set_menu_mode(true);
    pc_audio_pause(true);
    pc_os_pause_begin();

    uint16_t prev = 0xFFFF;   /* buttons held when opening do not count as presses */
    int rep[4] = { 0, 0, 0, 0 };
    bool closing = false, dirty = true;
    int close_wait = 0, minute = -1, cap_sec = -1;
    for (int mf = 0;; mf++) {
        pc_watchdog_kick();
        if (!pc_input_poll()) {
            pc_log("window closed: exiting");
            pc_save_flush();
            exit(0);
        }
        uint16_t held = pc_input_buttons();
        uint32_t padraw = pc_input_pad_raw();
        int32_t key = pc_input_take_raw_key();
        bool toggle = pc_input_take_menu_request();
        const char *shot_name[8] = { 0 };
        int nshot = 0;
        for (int i = 0; i < s_nev; i++) {   /* scripted input */
            const MEvent *m = &s_ev[i];
            if (m->type == ME_BUTTONS && mf >= m->frame && mf < m->frame + 3) held |= m->mask;
            else if (m->type == ME_PAD && mf >= m->frame && mf < m->frame + 4) padraw |= m->pad;
            else if (m->type == ME_KEY && mf == m->frame) key = m->key;
            else if (m->type == ME_MENU && mf == m->frame) toggle = true;
            else if (m->type == ME_SHOT && mf == m->frame && nshot < 8) shot_name[nshot++] = m->name;
        }
        uint16_t pressed = (uint16_t)(held & ~prev);
        prev = held;

        if (closing) {
            /* wait until nothing is held, so the game does not see the closing press */
            if ((held == 0 && padraw == 0) || ++close_wait > 90) break;
        } else if (s_cap.active) {
            if (capture_step(key, padraw)) s_cap.active = false, dirty = true;
        } else {
            if (key == SDLK_ESCAPE) pressed |= PC_PAD_B;
            if (key == SDLK_RETURN) pressed |= PC_PAD_A;
            const bool up = nav_fire(&rep[0], held & PC_PAD_UP), dn = nav_fire(&rep[1], held & PC_PAD_DOWN);
            const bool lf = nav_fire(&rep[2], held & PC_PAD_LEFT), rt = nav_fire(&rep[3], held & PC_PAD_RIGHT);
            const bool a = (pressed & PC_PAD_A) != 0, b = (pressed & PC_PAD_B) != 0;
            if (pressed != 0 || up || dn || lf || rt || toggle) dirty = true, s_msg_ttl = 0;
            if (toggle) closing = true;
            else if (s_box == BOX_QUIT) {
                if (a) leave_game();
                if (b) s_box = BOX_NONE;
            } else if (s_box == BOX_CLOCK) {
                if (a && s_clockSel == 0) change(C_MODE, 1);
                else if (a || b) s_box = BOX_NONE;
                else if (lf && s_clockSel > 0) s_clockSel--;
                else if (rt && s_clockSel < 3) s_clockSel++;
                else if (up || dn) change(C_MODE + s_clockSel, up ? 1 : -1);
            } else if (s_box == BOX_HELP) {
                const bool next = rt || a || (pressed & PC_PAD_R), back = lf || (pressed & PC_PAD_L);
                if (b) s_box = BOX_NONE;
                else if (next && s_helpPage < k_help[s_help].n - 1) s_helpPage++;
                else if (back && s_helpPage > 0) s_helpPage--;
            } else {
                menu_input(a, b, up, dn, lf, rt, pressed, &closing);
            }
        }

        /* redraw only what changed: idle frames just show the same picture */
        struct tm t;
        clock_now(&t);
        if (t.tm_min != minute) minute = t.tm_min, dirty = true;
        if (s_msg_ttl > 0 && --s_msg_ttl == 0) dirty = true;
        if (s_cap.active && s_cap.ttl / 60 != cap_sec) cap_sec = s_cap.ttl / 60, dirty = true;
        if (dirty) {
            if (s_box == BOX_HELP) draw_help();
            else draw_page();
            if (s_box == BOX_QUIT) draw_quit();
            if (s_box == BOX_CLOCK) draw_clock();
            if (s_cap.active) draw_capture(s_cap.ttl);
            dirty = false;
        }
        for (int i = 0; i < nshot; i++) shot(shot_name[i]);

        if (!pc_gfx_present_image(s_img, MW, MH)) {
            pc_warn("menu: this display backend cannot show the menu");
            break;
        }
        pc_os_wait_vblank();
    }

    pc_input_set_menu_mode(false);
    pc_os_pause_end();
    pc_audio_pause(false);
    pc_input_reset_run_toggle();
    pc_input_apply_speed();
    pc_log("menu: closed");
}

/* ---------------------------------------------------------- QoL message box
 * Modal message used by the quality-of-life features (the game is paused, like in the menu): the last
 * game image dimmed, a box with the text (wrapped), closed with A / B / Enter. Test hook:
 * PHG_MENU_SHOT_DIR + PHG_QOL_SHOT=name saves the box as <name>.png; PHG_TURBO / PHG_INPUT_SCRIPT runs auto-close after 90 frames. */
int pc_qol_exp_share_enabled(void) { return pc_config()->qolExpShare; }
int pc_qol_hg_excl_enabled(void) { return pc_config()->qolHgExcl && !pc_config()->qolPure; }
/* PHG_QOL_ALL=1 (tests) forces the legendary quests ON. */
int pc_qol_kyogre_enabled(void) { return (pc_config()->qolKyogre && !pc_config()->qolPure) || getenv("PHG_QOL_ALL") != NULL; }
int pc_qol_lati_enabled(void) { return (pc_config()->qolLati && !pc_config()->qolPure) || getenv("PHG_QOL_ALL") != NULL; }
int pc_qol_dex_enabled(void) { return (pc_config()->qolDex && !pc_config()->qolPure) || getenv("PHG_QOL_ALL") != NULL; }
int pc_qol_celebi_enabled(void) { return (pc_config()->qolCelebi && !pc_config()->qolPure) || getenv("PHG_QOL_ALL") != NULL; }
int pc_qol_arceus_enabled(void) { return (pc_config()->qolArceus && !pc_config()->qolPure) || getenv("PHG_QOL_ALL") != NULL; }

void pc_qol_message(const char *msg) {
    pc_gfx_snapshot(s_img, MW, MH);
    for (int i = 0; i < MW * MH; i++) {
        uint32_t p = s_img[i];
        s_img[i] = RGB((p & 255) * 3 / 5, (p >> 8 & 255) * 3 / 5, (p >> 16 & 255) * 3 / 5);
    }
    const int bw = MW - 80, lines = ui_wrap(NULL, 0, 0, bw - 56, 5, 28, msg, 21, 0), bh = 28 * lines + 84, bx = 40, by = MH - bh - 32;
    ui_glow(&s_cv, bx, by + 4, bw, bh, 22, 20, UI_RGBA(0, 0, 0, 150));
    ui_box(&s_cv, bx, by, bw, bh, 22, UI_RGB(54, 61, 84), UI_RGB(36, 41, 58));
    ui_line_box(&s_cv, bx, by, bw, bh, 22, 2, UI_RGBA(255, 255, 255, 40));
    ui_wrap(&s_cv, bx + 28, by + 34, bw - 56, 5, 28, msg, 21, UI_WHITE);
    ui_badge(&s_cv, bx + bw - 84, by + bh - 28, "A", 26, UI_RED, UI_WHITE);
    ui_text(&s_cv, bx + bw - 52, by + bh - 28, "OK", 17, -1, UI_WHITE);

    pc_input_set_menu_mode(true);
    pc_audio_pause(true);
    pc_os_pause_begin();
    uint16_t prev = 0xFFFF;
    const char *shotname = getenv("PHG_QOL_SHOT");
    for (int f = 0;; f++) {
        pc_watchdog_kick();
        if (!pc_input_poll()) { pc_save_flush(); exit(0); }
        uint16_t held = pc_input_buttons();
        int32_t key = pc_input_take_raw_key();
        (void)pc_input_take_menu_request();
        uint16_t pressed = (uint16_t)(held & ~prev);
        prev = held;
        if (f == 10 && shotname != NULL && shotname[0] != '\0') shot(shotname);
        if ((pressed & (PC_PAD_A | PC_PAD_B)) || key == SDLK_RETURN || key == SDLK_ESCAPE) break;
        if ((getenv("PHG_TURBO") != NULL || getenv("PHG_INPUT_SCRIPT") != NULL) && f > 90) break;   /* robot runs */
        if (!pc_gfx_present_image(s_img, MW, MH)) break;
        pc_os_wait_vblank();
    }
    for (int f = 0; f < 90 && (pc_input_buttons() != 0); f++) { (void)pc_input_poll(); pc_os_wait_vblank(); }
    pc_input_set_menu_mode(false);
    pc_os_pause_end();
    pc_audio_pause(false);
    if (getenv("PHG_TURBO") == NULL) pc_input_apply_speed();   /* tests stay uncapped */
}
