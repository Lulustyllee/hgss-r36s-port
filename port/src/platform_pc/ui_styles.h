/*
 * ui_styles.h - the selectable designs of the battle panel and of the main menu (single-screen build).
 * Style 0 of each is the original one and stays in bmenu_pc.c / wheel_pc.c; 1..3 are drawn by
 * bmenu_styles_pc.c / menu_styles_pc.c. These functions only draw what the view describes, so the Port
 * menu uses them for its previews too.
 */
#ifndef PHG_UI_STYLES_H
#define PHG_UI_STYLES_H

#include "ui_draw.h"

enum { BM_CLASSIC, BM_CARDS, BM_DIRECT, BM_LIST, BM_STYLES };       /* [display] battle_style */
enum { MN_WHEEL, MN_RING, MN_LIST, MN_GRID, MN_STYLES };            /* [display] menu_style */

/* ---- battle panel, 640 x 120 ---- */
enum { BMK_MAIN = 1, BMK_PAL, BMK_FIGHT, BMK_TWO, BMK_TARGET };     /* = TOPMENU_KIND_* */
typedef struct {
    int kind, sel;                 /* sel: item, -1 none, -2 cancel */
    int back;                      /* item chosen by the B button, -1 none */
    bool armed;                    /* direct buttons: B pressed once, waiting for the second press to run */
    bool pt;
    const char *msg, *cancel;
    const uint32_t *mon;           /* 32x32 party icon, NULL none */
    struct {
        bool on;
        const char *label, *type;
        int icon;                  /* UI_I_* */
        int color, pp, ppMax;      /* moves: color = type */
        int power, accuracy, category;
    } item[4];
} BmView;
void bm_style_draw(int style, const BmView *v, uint32_t *out);

/* ---- main menu, 640 x 480 transparent overlay ---- */
typedef struct {
    char name[32], lead[32];
    unsigned money;
    int badges, hours, minutes, party, leadLv, dexOwn;
} MnInfo;
typedef struct {
    int sel;                       /* slot, -1 none */
    unsigned avail;                /* bit per slot */
    const char (*labels)[32];
    const MnInfo *info;
    bool pt;
} MnView;
void mn_style_draw(int style, const MnView *v, uint32_t *out);

#endif
