/*
 * present_gl.c - the GL presenter: everything that reaches the screen goes through here.
 *
 * One GLES 3.0 context does the 3D rendering (gpu3d_gl.c), the hi-res 2D+3D composition and the
 * presentation, so a frame needs no context switch at all (the old path switched between the
 * SDL_Renderer context, the 3D context and a third presenter context and flushed each time).
 * Per shown screen only the native 256x192 RGBA frame is uploaded (glTexSubImage2D into a persistent
 * texture; two textures per screen are used alternately so the GPU never reads the one being written),
 * and ONE shader draw scales it into the default framebuffer: nearest (texelFetch) for integer
 * factors, an edge-ramp (area) filter otherwise, "Suave" 1.5 px or "Nitida" 1 px. No CPU scaling, no glFinish, no readback (except the test dumps).
 * Overlays (FPS digits, field wheel, menu image) are extra blended quads of the same shader. The frame
 * is finished by the caller with SDL_GL_SwapWindow (swap interval = vsync).
 *
 * Not thread safe: main (present) thread only. Any init failure returns false and the caller keeps
 * its SDL_Renderer fallback path.
 */
#include "platform_pc.h"

#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#ifdef _WIN32
#define PGL_API __stdcall
#else
#define PGL_API
#endif

typedef unsigned int GLenum, GLuint, GLbitfield;
typedef int GLint, GLsizei;
typedef char GLchar;
typedef unsigned char GLboolean;
typedef float GLfloat;

#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_LINEAR 0x2601
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#define GL_UNSIGNED_BYTE 0x1401
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_TRIANGLE_STRIP 5
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_FRAMEBUFFER 0x8D40
#define GL_VERSION 0x1F02
#define GL_BLEND 0x0BE2
#define GL_DEPTH_TEST 0x0B71
#define GL_STENCIL_TEST 0x0B90
#define GL_CULL_FACE 0x0B44
#define GL_SCISSOR_TEST 0x0C11
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_ONE 1
#define GL_TRUE 1

#define PGL_FUNCS(X)                                                              \
    X(GLuint, glCreateShader, (GLenum))                                           \
    X(void, glShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *)) \
    X(void, glCompileShader, (GLuint))                                            \
    X(void, glGetShaderiv, (GLuint, GLenum, GLint *))                             \
    X(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *))           \
    X(void, glDeleteShader, (GLuint))                                             \
    X(GLuint, glCreateProgram, (void))                                            \
    X(void, glAttachShader, (GLuint, GLuint))                                     \
    X(void, glLinkProgram, (GLuint))                                              \
    X(void, glGetProgramiv, (GLuint, GLenum, GLint *))                            \
    X(void, glUseProgram, (GLuint))                                               \
    X(GLint, glGetUniformLocation, (GLuint, const GLchar *))                      \
    X(void, glUniform1i, (GLint, GLint))                                          \
    X(void, glUniform1f, (GLint, GLfloat))                                        \
    X(void, glUniform2f, (GLint, GLfloat, GLfloat))                               \
    X(void, glUniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat))             \
    X(void, glGenTextures, (GLsizei, GLuint *))                                   \
    X(void, glDeleteTextures, (GLsizei, const GLuint *))                          \
    X(void, glBindTexture, (GLenum, GLuint))                                      \
    X(void, glActiveTexture, (GLenum))                                            \
    X(void, glTexParameteri, (GLenum, GLenum, GLint))                             \
    X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    X(void, glTexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    X(void, glPixelStorei, (GLenum, GLint))                                       \
    X(void, glViewport, (GLint, GLint, GLsizei, GLsizei))                         \
    X(void, glClearColor, (GLfloat, GLfloat, GLfloat, GLfloat))                   \
    X(void, glClear, (GLbitfield))                                                \
    X(void, glDrawArrays, (GLenum, GLint, GLsizei))                               \
    X(void, glGenVertexArrays, (GLsizei, GLuint *))                               \
    X(void, glBindVertexArray, (GLuint))                                          \
    X(void, glBindFramebuffer, (GLenum, GLuint))                                  \
    X(void, glEnable, (GLenum))                                                   \
    X(void, glDisable, (GLenum))                                                  \
    X(void, glBlendFunc, (GLenum, GLenum))                                        \
    X(void, glColorMask, (GLboolean, GLboolean, GLboolean, GLboolean))            \
    X(void, glReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *)) \
    X(void, glFlush, (void))                                                      \
    X(const unsigned char *, glGetString, (GLenum))

#define PGL_DECL(ret, name, args) static ret(PGL_API *p_##name) args;
PGL_FUNCS(PGL_DECL)
#undef PGL_DECL

static SDL_Window   *s_win;
static SDL_GLContext s_ctx;
static bool          s_own_ctx;   /* the context was created here (else it is gpu3d's, adopted) */
static int           s_state;     /* 0 untried, 1 ready, -1 failed */
static GLuint        s_prog, s_vao;
static GLint         s_u_tex, s_u_rect, s_u_win, s_u_mode, s_u_size, s_u_col, s_u_aaw;
static GLuint        s_scr_tex[2][2];   /* [screen][phase] */
static int           s_phase;
static GLuint        s_ov_tex[3];
static int           s_ov_w[3], s_ov_h[3];
static int           s_dw, s_dh;

static const char *const k_vs =
    "#version 300 es\n"
    "uniform vec4 u_rect;\n"                        /* x, y (from the top), w, h in window pixels */
    "uniform vec2 u_win;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "    vec2 p = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));\n"
    "    v_uv = vec2(p.x, 1.0 - p.y);\n"            /* row 0 of the texture = top of the image */
    "    vec2 px = u_rect.xy + v_uv * u_rect.zw;\n"
    "    gl_Position = vec4(px.x / u_win.x * 2.0 - 1.0, 1.0 - px.y / u_win.y * 2.0, 0.0, 1.0);\n"
    "}\n";

static const char *const k_fs =
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform sampler2D u_tex;\n"
    "uniform vec4 u_rect;\n"
    "uniform int u_mode;\n"                         /* 0 nearest, 1 sharp bilinear, 2 plain RGBA (overlay), 3 solid colour */
    "uniform vec2 u_size;\n"                        /* source texture size */
    "uniform vec4 u_col;\n"
    "uniform float u_aaw;\n"                       /* mode 1: width of the edge ramp in window pixels */
    "in vec2 v_uv;\n"
    "out vec4 o;\n"
    "void main() {\n"
    "    if (u_mode == 3) { o = u_col; return; }\n"
    "    if (u_mode == 2) { o = texture(u_tex, v_uv); return; }\n"
    "    vec2 texel = v_uv * u_size;\n"
    "    if (u_mode == 0) { o = vec4(texelFetch(u_tex, ivec2(min(floor(texel), u_size - 1.0)), 0).rgb, 1.0); return; }\n"
    "    vec2 sc = max(u_rect.zw / u_size, vec2(1.0));\n"
    "    vec2 hw = min(0.5 * u_aaw / sc, vec2(0.5));\n"   /* half ramp width in source pixels */
    "    vec2 c = fract(texel) - 0.5;\n"
    "    vec2 r = 0.5 - hw;\n"                      /* flat (crisp) part of every source pixel */
    "    vec2 f = (c - clamp(c, -r, r)) * (0.5 / hw) + 0.5;\n"
    "    o = vec4(texture(u_tex, (floor(texel) + f) / u_size).rgb, 1.0);\n"
    "}\n";

static GLuint compile(GLenum type, const char *src) {
    GLuint s = p_glCreateShader(type);
    p_glShaderSource(s, 1, &src, NULL);
    p_glCompileShader(s);
    GLint ok = 0;
    p_glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        p_glGetShaderInfoLog(s, sizeof log, NULL, log);
        pc_warn("present-gl: shader error: %s", log);
        p_glDeleteShader(s);
        return 0;
    }
    return s;
}

static GLuint make_tex(int w, int h) {
    GLuint t = 0;
    p_glGenTextures(1, &t);
    p_glActiveTexture(GL_TEXTURE0);
    p_glBindTexture(GL_TEXTURE_2D, t);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    p_glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    return t;
}

/* Builds the resources in the CURRENT context. */
static bool setup_resources(void) {
    bool ok = true;
#define PGL_LOAD(ret, name, args)                                       \
    p_##name = (ret(PGL_API *) args)SDL_GL_GetProcAddress(#name);       \
    if (p_##name == NULL) ok = false;
    PGL_FUNCS(PGL_LOAD)
#undef PGL_LOAD
    if (ok) {
        const char *ver = (const char *)p_glGetString(GL_VERSION);
        ok = ver != NULL && strstr(ver, "OpenGL ES 3") != NULL;
        if (!ok) pc_warn("present-gl: need OpenGL ES 3.x, got \x27%s\x27", ver != NULL ? ver : "?");
    }
    if (ok) {
        GLuint vs = compile(GL_VERTEX_SHADER, k_vs), fs = compile(GL_FRAGMENT_SHADER, k_fs);
        ok = vs != 0 && fs != 0;
        if (ok) {
            s_prog = p_glCreateProgram();
            p_glAttachShader(s_prog, vs);
            p_glAttachShader(s_prog, fs);
            p_glLinkProgram(s_prog);
            GLint lk = 0;
            p_glGetProgramiv(s_prog, GL_LINK_STATUS, &lk);
            ok = lk != 0;
            if (!ok) pc_warn("present-gl: link error");
        }
        if (vs) p_glDeleteShader(vs);
        if (fs) p_glDeleteShader(fs);
    }
    if (ok) {
        s_u_tex = p_glGetUniformLocation(s_prog, "u_tex");
        s_u_rect = p_glGetUniformLocation(s_prog, "u_rect");
        s_u_win = p_glGetUniformLocation(s_prog, "u_win");
        s_u_mode = p_glGetUniformLocation(s_prog, "u_mode");
        s_u_size = p_glGetUniformLocation(s_prog, "u_size");
        s_u_col = p_glGetUniformLocation(s_prog, "u_col");
        s_u_aaw = p_glGetUniformLocation(s_prog, "u_aaw");
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++) s_scr_tex[i][j] = make_tex(PC_SCREEN_W, PC_SCREEN_H);
        p_glGenVertexArrays(1, &s_vao);
        p_glUseProgram(s_prog);
        p_glUniform1i(s_u_tex, 0);
    }
    return ok;
}

/* Prepares the presenter.
 *  adopt = true : the calling thread's current context (the GPU 3D one) is used, so 3D, composition and
 *                 presentation share one context and nothing is ever switched.
 *  adopt = false: a private GLES 3.0 context is created and made current for good.
 * The context stays current afterwards. */
bool pc_glp_init(void *window, bool adopt) {
    if (s_state != 0) return s_state == 1;
    const char *e = getenv("PHG_PRESENT_GL");
    SDL_Window *w = window;
    s_state = -1;
    if (e != NULL && e[0] != 0 && atoi(e) == 0) return false;
    if (w == NULL || !(SDL_GetWindowFlags(w) & SDL_WINDOW_OPENGL)) return false;
    SDL_GLContext prev = SDL_GL_GetCurrentContext();
    s_win = w;
    if (adopt) {
        if (prev == NULL) return false;
        s_ctx = prev;
        s_own_ctx = false;
    } else {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 0);
        s_ctx = SDL_GL_CreateContext(w);
        if (s_ctx == NULL) {
            pc_warn("present-gl: GLES 3.0 context unavailable: %s", SDL_GetError());
            if (prev != NULL) SDL_GL_MakeCurrent(w, prev);
            return false;
        }
        s_own_ctx = true;
    }
    if (!setup_resources()) {
        if (s_own_ctx) SDL_GL_DeleteContext(s_ctx);
        s_ctx = NULL;
        if (prev != NULL) SDL_GL_MakeCurrent(w, prev);
        return false;
    }
    s_state = 1;
    pc_log("present-gl: single %s context, one-pass shader presenter ready", s_own_ctx ? "private" : "shared (3D + present)");
    return true;
}

bool pc_glp_active(void) { return s_state == 1; }

/* Starts a frame: default framebuffer, full-window viewport, cleared to black. */
void pc_glp_begin(int dw, int dh) {
    s_dw = dw, s_dh = dh;
    s_phase ^= 1;
    p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
    p_glDisable(GL_DEPTH_TEST);
    p_glDisable(GL_STENCIL_TEST);
    p_glDisable(GL_CULL_FACE);
    p_glDisable(GL_SCISSOR_TEST);
    p_glDisable(GL_BLEND);
    p_glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    p_glViewport(0, 0, dw, dh);
    p_glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    p_glClear(GL_COLOR_BUFFER_BIT);
}

/* Edge ramp of the non-integer upscale, in window pixels: 1.0 = exact box filter (sharp, "Nitida"),
 * 1.5 = "Suave": each source-pixel edge is spread over 1.5 screen pixels, so when the picture scrolls
 * the 2-px / 3-px alternation of a 2.5x zoom fades instead of jumping. PHG_UPSCALE_W overrides (tests). */
static float s_aaw = 1.0f;

static void draw_quad(int mode, int x, int y, int w, int h, int tw, int th) {
    p_glViewport(0, 0, s_dw, s_dh);
    p_glUseProgram(s_prog);
    p_glUniform4f(s_u_rect, (GLfloat)x, (GLfloat)y, (GLfloat)w, (GLfloat)h);
    p_glUniform2f(s_u_win, (GLfloat)s_dw, (GLfloat)s_dh);
    p_glUniform1i(s_u_mode, mode);
    p_glUniform2f(s_u_size, (GLfloat)tw, (GLfloat)th);
    p_glUniform1f(s_u_aaw, s_aaw);
    p_glBindVertexArray(s_vao);
    p_glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    p_glBindVertexArray(0);
}

/* True when a w x h rectangle is a whole-number zoom of the 256x192 image (nearest is exact then). */
bool pc_glp_is_integer(int w, int h) {
    return w >= PC_SCREEN_W && h >= PC_SCREEN_H && w % PC_SCREEN_W == 0 && h % PC_SCREEN_H == 0 && w / PC_SCREEN_W == h / PC_SCREEN_H;
}

/* Uploads the native 256x192 RGBA frame `fb` of screen `scr` and draws it into (x, y, w, h), y from the top.
 * Integer zoom: nearest, otherwise sharp bilinear. */
void pc_glp_screen(int scr, const uint32_t *fb, int x, int y, int w, int h) {
    GLuint t = s_scr_tex[scr & 1][s_phase];
    p_glActiveTexture(GL_TEXTURE0);
    p_glBindTexture(GL_TEXTURE_2D, t);
    p_glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    p_glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, PC_SCREEN_W, PC_SCREEN_H, GL_RGBA, GL_UNSIGNED_BYTE, fb);
    p_glDisable(GL_BLEND);
    const char *e = getenv("PHG_UPSCALE_W");
    s_aaw = e != NULL ? (float)atof(e) : pc_config()->upscaleSharp ? 1.0f : 1.5f;
    if (s_aaw < 0.25f) s_aaw = 0.25f;
    draw_quad(pc_glp_is_integer(w, h) ? 0 : 1, x, y, w, h, PC_SCREEN_W, PC_SCREEN_H);
    s_aaw = 1.0f;
}

/* Blended RGBA overlay image `id` (0 wheel, 1 menu picture, 2 battle panel) of tw x th pixels; re-uploaded when `upload`. */
void pc_glp_overlay(int id, const uint32_t *px, int tw, int th, bool upload, bool blend, int x, int y, int w, int h) {
    if (id < 0 || id > 2) id = 0;
    p_glActiveTexture(GL_TEXTURE0);
    if (s_ov_tex[id] == 0 || s_ov_w[id] != tw || s_ov_h[id] != th) {
        if (s_ov_tex[id] != 0) p_glDeleteTextures(1, &s_ov_tex[id]);
        s_ov_tex[id] = make_tex(tw, th);
        s_ov_w[id] = tw, s_ov_h[id] = th;
        upload = true;
    }
    p_glBindTexture(GL_TEXTURE_2D, s_ov_tex[id]);
    if (upload) {
        p_glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        p_glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, tw, th, GL_RGBA, GL_UNSIGNED_BYTE, px);
    }
    if (blend) {
        p_glEnable(GL_BLEND);
        p_glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        p_glDisable(GL_BLEND);
    }
    draw_quad(blend ? 2 : ((w % tw == 0 && h % th == 0) ? 0 : 1), x, y, w, h, tw, th);
    p_glDisable(GL_BLEND);
}

/* Solid rectangle (FPS meter digits in the black bars). */
void pc_glp_fill(int x, int y, int w, int h, float r, float g, float b, float a) {
    p_glUseProgram(s_prog);
    p_glUniform4f(s_u_col, r, g, b, a);
    p_glDisable(GL_BLEND);
    draw_quad(3, x, y, w, h, 1, 1);
}

/* Reads the frame back (top row first), for the test dumps only. */
bool pc_glp_readback(uint32_t *out, int dw, int dh) {
    if (s_state != 1) return false;
    uint32_t *tmp = malloc((size_t)dw * dh * 4);
    if (tmp == NULL) return false;
    p_glPixelStorei(GL_PACK_ALIGNMENT, 4);
    p_glReadPixels(0, 0, dw, dh, GL_RGBA, GL_UNSIGNED_BYTE, tmp);
    for (int y = 0; y < dh; y++) memcpy(out + (size_t)y * dw, tmp + (size_t)(dh - 1 - y) * dw, (size_t)dw * 4);
    free(tmp);
    return true;
}

void pc_glp_flush(void) {
    if (s_state == 1) p_glFlush();
}

void pc_glp_shutdown(void) {
    if (s_state == 1 && s_own_ctx && s_ctx != NULL) SDL_GL_DeleteContext(s_ctx);   /* the program / textures die with it */
    s_ctx = NULL;
    s_state = -1;
}
