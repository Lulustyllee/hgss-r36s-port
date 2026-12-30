/*
 * ui_draw.h - small anti-aliased 2D drawing kit for the port's own menus (Port menu, battle panel and
 * main menu designs). CPU only, RGBA words (R | G<<8 | B<<16 | A<<24, straight alpha). Works on opaque
 * and on transparent canvases (overlays that gfx_pc.c blends over the game).
 */
#ifndef PHG_UI_DRAW_H
#define PHG_UI_DRAW_H

#include <stdbool.h>
#include <stdint.h>

typedef struct { uint32_t *px; int w, h; } UiCv;

#define UI_RGBA(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)
#define UI_RGB(r, g, b)     UI_RGBA(r, g, b, 255)

/* same order as ICONS in tools/ui/bake_ui.py */
enum {
    UI_I_DEX, UI_I_BALL, UI_I_BAG, UI_I_GEAR, UI_I_CARD, UI_I_SAVE, UI_I_OPTS, UI_I_EXIT,   /* = the wheel slots */
    UI_I_FIGHT, UI_I_RUN, UI_I_BACK, UI_I_BAIT, UI_I_MUD, UI_I_GAME, UI_I_LOOK, UI_I_SCREEN, UI_I_CUBE, UI_I_KEYS,
    UI_I_STAR, UI_I_CHECK, UI_I_CHEV_R, UI_I_CHEV_L, UI_I_UP, UI_I_DOWN, UI_I_CLOCK, UI_I_WARN, UI_I_POWER, UI_I_PLAY, UI_I_SWAP,
};

/* the palette shared by every design */
#define UI_INK    UI_RGB(34, 38, 50)
#define UI_WHITE  UI_RGB(255, 255, 255)
#define UI_PAPER  UI_RGB(246, 247, 243)
#define UI_GOLD   UI_RGB(255, 203, 62)
#define UI_RED    UI_RGB(226, 62, 60)
#define UI_ORANGE UI_RGB(232, 148, 34)
#define UI_GREEN  UI_RGB(72, 168, 74)
#define UI_BLUE   UI_RGB(46, 134, 214)

uint32_t ui_mix(uint32_t a, uint32_t b, int pct);   /* pct of b, 0..100 */
uint32_t ui_alpha(uint32_t c, int a);               /* same colour, alpha a (0..255) */

void ui_fill(UiCv *cv, int x, int y, int w, int h, uint32_t c);
/* rounded rectangle, vertical gradient top -> bottom */
void ui_box(UiCv *cv, float x, float y, float w, float h, float r, uint32_t top, uint32_t bottom);
/* outline of width lw drawn inside the same rectangle */
void ui_line_box(UiCv *cv, float x, float y, float w, float h, float r, float lw, uint32_t c);
/* soft shadow / glow around the rectangle (nothing inside it) */
void ui_glow(UiCv *cv, float x, float y, float w, float h, float r, float blur, uint32_t c);
void ui_disc(UiCv *cv, float cx, float cy, float r, uint32_t c);
void ui_ring(UiCv *cv, float cx, float cy, float r, float lw, uint32_t c);
void ui_tri(UiCv *cv, float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c);
void ui_icon(UiCv *cv, int icon, float cx, float cy, int size, uint32_t c);   /* nearest baked size: 18 22 26 32 40 */

/* Text (UTF-8). size: 15 17 19 21 24 28, 48 (digits). ymid = middle of the capital letters.
 * align: -1 left, 0 centred, 1 right of x. Returns the width. */
int  ui_text(UiCv *cv, int x, int ymid, const char *s, int size, int align, uint32_t c);
int  ui_text_shadow(UiCv *cv, int x, int ymid, const char *s, int size, int align, uint32_t c, uint32_t shadow);
int  ui_text_w(const char *s, int size);
int  ui_fit(const char *s, int size, int maxw);       /* biggest size <= `size` that fits maxw (15 at least) */
/* word wrap; draws up to maxlines (the last one cut with ...), returns the lines used; cv NULL = measure only */
int  ui_wrap(UiCv *cv, int x, int ymid, int maxw, int maxlines, int step, const char *s, int size, uint32_t c);

/* round badge with a button letter ("A", "B", "X", "Y") or a pill for longer names ("L1"); returns its width */
int  ui_badge(UiCv *cv, int x, int ymid, const char *name, int d, uint32_t fill, uint32_t ink);

#endif
