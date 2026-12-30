#ifndef POKEHEARTGOLD_SINGLE_SCREEN_H
#define POKEHEARTGOLD_SINGLE_SCREEN_H

/*
 * Single-screen mode (cmake -DPHG_SINGLE_SCREEN=ON), PC port only.
 *
 * Signal to the frontend (src/platform_pc/gfx_pc.c, layout "single"): code that wants the touch
 * (bottom) screen on show calls SingleScreen_WantBottom() every frame it is active; the platform
 * consumes the request once per rendered frame and keeps it for a few frames. Without a request
 * the top screen is shown. SingleScreen_WantBoth() is for scenes that span both screens (shown
 * stacked). The idea (a build that publishes which screen matters) and the name SINGLE_SCREEN come
 * from ClickingMaster/pokeheartgold-single-screen (MIT), see CREDITS-SINGLE-SCREEN.md.
 */
#ifdef SINGLE_SCREEN
extern volatile unsigned char gPhgSingleReq;
extern int gPhgPenWant;
#define SingleScreen_WantPen()    (gPhgPenWant = 3)    /* touch-only screen: keep the pen on (every frame) */
#define SingleScreen_WantBottom() (gPhgSingleReq |= 1)
#define SingleScreen_WantBoth()   (gPhgSingleReq |= 2)
#define SingleScreen_WantTop()    (gPhgSingleReq |= 4)    /* wins over the automatic choice only (not over WantBottom) */
/* Same, by DS engine: the physical screen currently showing the sub (or main) 2D engine
 * (it depends on the display swap bit: GX_SetDispSelect / GfGfx_SwapDisplay). */
#define SingleScreen_WantSubEngine()  (gPhgSingleReq |= 8)
#define SingleScreen_WantMainEngine() (gPhgSingleReq |= 16)
/* Text window of the hidden screen (4bpp tile bitmap, width/height in tiles) drawn as a panel over the shown
 * screen (fg/sh = palette indices of text/shadow; dx = x shift). Call every frame it should stay up; atTop selects the panel edge.
 * Pure CPU blit of an existing RAM bitmap: the hidden engine is not rendered. */
void pc_gfx_text_overlay(const void *pix, int wTiles, int hTiles, int atTop, int fg, int sh, int dx);
void pc_gfx_text_overlay_wide(const void *pix, int wTiles, int hTiles, int atTop, int fg, int sh, int dx);
/* Both DS screens in one: left panel + title of an engine (0 main, 1 sub), right column of the main one, page dots. */
void pc_gfx_single_compose(int leftEngine, int nDots, int dot);
/* Choice list panel over the shown screen, above the message box. Call begin + every item each frame. */
void pc_gfx_choice_begin(int n, int sel);
void pc_gfx_choice_item(int i, const void *pix, int wTiles, int hTiles, int fg, int sh);
#define SingleScreen_ShowTopTextWide(pix, w, h, atTop, fg, sh, dx) pc_gfx_text_overlay_wide((pix), (w), (h), (atTop), (fg), (sh), (dx))
#define SingleScreen_ShowTopText(pix, w, h, atTop, fg, sh, dx) pc_gfx_text_overlay((pix), (w), (h), (atTop), (fg), (sh), (dx))
#else
#define SingleScreen_WantPen()    ((void)0)
#define SingleScreen_WantBottom() ((void)0)
#define SingleScreen_WantBoth()   ((void)0)
#define SingleScreen_WantTop()    ((void)0)
#define SingleScreen_WantSubEngine()  ((void)0)
#define SingleScreen_WantMainEngine() ((void)0)
#define SingleScreen_ShowTopText(pix, w, h, atTop, fg, sh, dx) ((void)0)
#define SingleScreen_ShowTopTextWide(pix, w, h, atTop, fg, sh, dx) ((void)0)
#endif

#endif // POKEHEARTGOLD_SINGLE_SCREEN_H
