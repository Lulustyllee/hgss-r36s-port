/*
 * gpu3d_gl.h - optional GPU (OpenGL ES 3.0) back end of the DS 3D engine.
 *
 * gpu3d_pc.c keeps the geometry stage and the software rasteriser; when this
 * back end is active it hands the swapped polygon list (clip-space vertices)
 * to pc_gl3d_render(), which draws it into a private FBO and reads the image
 * back. gpu3d_pc.c turns the RGBA pixels into the 15-bit colour + 5-bit alpha
 * layer the 2D compositor already consumes, so nothing downstream changes.
 *
 * This header must not include Nitro headers (gpu3d_gl.c includes SDL.h).
 */
#ifndef PHG_GPU3D_GL_H
#define PHG_GPU3D_GL_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float x, y, z, w;   /* clip space */
    float r, g, b;      /* 0..31 */
    float s, t;         /* texels */
} Vtx;

#define MAX_POLY_VTX 10   /* a quad clipped by 6 planes */

typedef struct {
    Vtx      v[MAX_POLY_VTX];
    int      n;
    uint32_t attr;      /* POLYGON_ATTR */
    uint32_t tex;       /* TEXIMAGE_PARAM */
    uint32_t pltt;      /* PLTT_BASE */
    int      vx1, vy1, vx2, vy2;   /* viewport */
} Poly;

/* Per-frame state read from the 3D registers. */
typedef struct {
    uint32_t disp3dcnt;
    bool     wbuffer;
    uint16_t clear_color;     /* 15-bit */
    uint8_t  clear_alpha;     /* 0..31 */
    bool     clear_fog;       /* rear plane is fogged (CLEAR_COLOR bit 15) */
    uint16_t clear_depth;     /* 15-bit (0x7FFF = far) */
    uint8_t  clear_id;        /* rear plane polygon ID (0..63) */
    uint16_t edge_color[8];   /* EDGE_COLOR table (rgb15) */
    uint8_t  alpha_ref;
    uint16_t toon[32];
    uint8_t  fog_table[32];
    uint32_t fog_color;       /* FOG_COLOR: rgb15 | alpha << 16 */
    uint16_t fog_offset;
    uint32_t frame;           /* increases every call */
} Gl3dFrame;

/* Creates the GLES context for `window` (an SDL_Window*, already OpenGL
 * capable, e.g. after SDL_CreateRenderer(opengles2)). Safe to call once; false
 * = unavailable (software rasteriser stays in charge). Main thread only. */
bool pc_gl3d_init(void *window);
void pc_gl3d_shutdown(void);
bool pc_gl3d_init_test_window(void);       /* hidden window + init (tests, no SDL_Renderer) */
bool pc_gl3d_active(void);                 /* init succeeded and not disabled */
void pc_gl3d_enable(bool on);              /* runtime switch (tests) */
/* Draws the frame; false = failed (caller rasterises in software). */
bool pc_gl3d_render(const Poly *polys, int n, const Gl3dFrame *f);
/* RGBA8, 256x192, row 0 = bottom, colour premultiplied by alpha; alpha =
 * (A + 1) / 32 where A is the DS alpha (0 = no 3D pixel). */
const uint8_t *pc_gl3d_pixels(void);
/* Done with pc_gl3d_pixels() (unmaps the read-back buffer it may point into). */
void pc_gl3d_release_pixels(void);
/* Async read-back: maps the previous frame's image before this frame's pc_gl3d_render (true: pc_gl3d_pixels() is it). */
bool pc_gl3d_fetch_prev(uint32_t frame);
/* Image quality (Port menu): msaa = samples for the 3D scene (0/1 off, 4 = 4x; not on frames with edge marking),
 * subpixel = keep vertex positions sub-pixel (false: snap to whole DS pixels like the DS), bilinear = smooth texels. */
void pc_gl3d_set_quality(int msaa, bool subpixel, bool bilinear);
int pc_gl3d_scale(void);

/* "3D em alta resolucao": render at 2x (512x384) and compose on the GPU. The CPU still reads back the
 * native-size image (point sampled), so the software 2D compositor is unchanged; the final picture takes the
 * high-res pixels wherever the 3D layer is what the compositor shows (alpha 0xFE marks those pixels). */
bool pc_gl3d_hires_can(void);              /* contexts share objects: the mode is available */
bool pc_gl3d_set_hires(bool on);           /* returns the resulting state; renderer context must be current */
bool pc_gl3d_hires_on(void);
bool pc_gl3d_msaa_broken(void);           /* MSAA failed once on this GPU: the option is hidden */
/* scr: 256x192 RGBA; sdl_tex: SDL_Texture* (render target, dw x dh) that receives the composed image;
 * serial changes when that texture is re-created; mode 0 nearest, 1 sharp bilinear, 2 linear. */
bool pc_gl3d_make_current(void);
bool pc_gl3d_hires_compose_fb(const uint32_t *scr, int x, int y, int w, int h, int dh, int mode);
bool pc_gl3d_hires_compose(const uint32_t *scr, void *sdl_tex, int serial, int dw, int dh, int mode);                   /* internal resolution factor (1 = native) */

/* Texture hooks, registered by gpu3d_pc.c (VRAM snapshots live there; registering instead of
 * linking keeps the library order phg_nitro -> phg_platform one-way). */
typedef uint64_t (*Gl3dTexSigFn)(uint32_t param, uint32_t pltt, uint32_t frame);
typedef void (*Gl3dTexDecodeFn)(uint32_t param, uint32_t pltt, uint32_t *rgba, int *w, int *h);
void pc_gl3d_set_tex_hooks(Gl3dTexSigFn sig, Gl3dTexDecodeFn decode);

#endif
