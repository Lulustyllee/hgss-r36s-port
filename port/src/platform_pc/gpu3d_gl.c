/*
 * gpu3d_gl.c - OpenGL ES 3.0 rasteriser for the DS 3D engine (optional).
 *
 * See gpu3d_gl.h. The polygons gpu3d_pc.c would rasterise in software are
 * drawn here into a 256x192 RGBA8 FBO (depth24/stencil8) and read back.
 *
 *  - Own GLES 3.0 context on the window, separate from SDL_Renderer's, so no
 *    GL state of the presentation path is disturbed; the previous context is
 *    made current again after every frame. All entry points are loaded with
 *    SDL_GL_GetProcAddress (no link-time dependency on libGLESv2/libEGL).
 *  - The fragment shader mirrors shade_px() of gpu3d_pc.c with integer
 *    arithmetic (modulate / decal / toon / highlight, 5-bit vertex colour,
 *    texel fetch with the DS repeat / flip / clamp rules, alpha test, fog).
 *  - DS textures are decoded on the CPU (same code as the software
 *    rasteriser) into RGBA8 textures cached by (address, size, format,
 *    palette) and validated against a hash of the VRAM they were built from.
 *  - Framebuffer colour is stored premultiplied by alpha a = (A+1)/32, with
 *    blending ONE / ONE_MINUS_SRC_ALPHA. This reproduces the DS blend
 *    (src*(A+1) + dst*(31-A))/32, and a translucent pixel over an empty one
 *    keeps its own colour, once un-premultiplied by the read-back.
 *  - Translucent polygons are drawn after the opaque ones in submission
 *    order (as the software path); the "same translucent polygon ID does not
 *    draw twice" rule uses the stencil buffer.
 * Not handled here (the caller falls back to software for the frame):
 * wireframe, shadow polygons and edge marking.
 */
#include "gpu3d_gl.h"
#include "platform_pc.h"

#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#define LO_W 256   /* native 3D size: what the CPU compositor reads back */
#define LO_H 192
static int s_k = 1;   /* internal resolution factor (1 native, 2 = "3D em alta resolucao") */
#define GL3_SCALE s_k
#define FB_W (LO_W * s_k)
#define FB_H (LO_H * s_k)

/* ------------------------------------------------------- minimal GLES 3 */

#ifdef _WIN32
#define GL3_API __stdcall
#else
#define GL3_API
#endif

typedef unsigned int GLenum, GLuint, GLbitfield;
typedef int GLint, GLsizei;
typedef float GLfloat;
typedef unsigned char GLboolean;
typedef char GLchar;
typedef intptr_t GLsizeiptr;

#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STREAM_DRAW 0x88E0
#define GL_FLOAT 0x1406
#define GL_UNSIGNED_SHORT 0x1403
#define GL_UNSIGNED_BYTE 0x1401
#define GL_TRIANGLES 0x0004
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_NEAREST 0x2600
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_RGBA 0x1908
#define GL_LINEAR 0x2601
#define GL_TEXTURE_BINDING_2D 0x8069
#define GL_RGBA8 0x8058
#define GL_FRAMEBUFFER 0x8D40
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_RENDERBUFFER 0x8D41
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_PIXEL_PACK_BUFFER 0x88EB
#define GL_STREAM_READ 0x88E1
#define GL_MAP_READ_BIT 1
#define GL_COLOR_ATTACHMENT1 0x8CE1
#define GL_COLOR 0x1800
#define GL_NONE 0
#define GL_R8UI 0x8232
#define GL_RED_INTEGER 0x8D94
#define GL_DEPTH_STENCIL 0x84F9
#define GL_UNSIGNED_INT_24_8 0x84FA
#define GL_TEXTURE1 0x84C1
#define GL_TEXTURE2 0x84C2
#define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#define GL_DEPTH24_STENCIL8 0x88F0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_DEPTH_TEST 0x0B71
#define GL_STENCIL_TEST 0x0B90
#define GL_BLEND 0x0BE2
#define GL_CULL_FACE 0x0B44
#define GL_POLYGON_OFFSET_FILL 0x8037
#define GL_SCISSOR_TEST 0x0C11
#define GL_DITHER 0x0BD0
#define GL_FRONT 0x0404
#define GL_BACK 0x0405
#define GL_FRONT_AND_BACK 0x0408
#define GL_CCW 0x0901
#define GL_LESS 0x0201
#define GL_LEQUAL 0x0203
#define GL_NOTEQUAL 0x0205
#define GL_ALWAYS 0x0207
#define GL_KEEP 0x1E00
#define GL_REPLACE 0x1E01
#define GL_ONE 1
#define GL_ZERO 0
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_DEPTH_BUFFER_BIT 0x0100
#define GL_STENCIL_BUFFER_BIT 0x0400
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_VERSION 0x1F02
#define GL_RENDERER 0x1F01
#define GL_TRUE 1
#define GL_FALSE 0

#define GL3_FUNCS(X)                                                                          \
    X(GLuint, glCreateShader, (GLenum))                                                       \
    X(void, glShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *))          \
    X(void, glCompileShader, (GLuint))                                                        \
    X(void, glGetShaderiv, (GLuint, GLenum, GLint *))                                         \
    X(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *))                       \
    X(void, glDeleteShader, (GLuint))                                                         \
    X(GLuint, glCreateProgram, (void))                                                        \
    X(void, glAttachShader, (GLuint, GLuint))                                                 \
    X(void, glLinkProgram, (GLuint))                                                          \
    X(void, glGetProgramiv, (GLuint, GLenum, GLint *))                                        \
    X(void, glGetProgramInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *))                      \
    X(void, glUseProgram, (GLuint))                                                           \
    X(void, glDeleteProgram, (GLuint))                                                        \
    X(GLint, glGetUniformLocation, (GLuint, const GLchar *))                                  \
    X(void, glUniform1i, (GLint, GLint))                                                      \
    X(void, glUniform4i, (GLint, GLint, GLint, GLint, GLint))                                 \
    X(void, glUniform1f, (GLint, GLfloat))                                                    \
    X(void, glUniform1iv, (GLint, GLsizei, const GLint *))                                    \
    X(void, glGenBuffers, (GLsizei, GLuint *))                                                \
    X(void, glDeleteBuffers, (GLsizei, const GLuint *))                                       \
    X(void, glBindBuffer, (GLenum, GLuint))                                                   \
    X(void, glBufferData, (GLenum, GLsizeiptr, const void *, GLenum))                         \
    X(void, glEnableVertexAttribArray, (GLuint))                                              \
    X(void, glVertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *)) \
    X(void, glGenTextures, (GLsizei, GLuint *))                                               \
    X(void, glDeleteTextures, (GLsizei, const GLuint *))                                      \
    X(void, glBindTexture, (GLenum, GLuint))                                                  \
    X(void, glTexParameteri, (GLenum, GLenum, GLint))                                         \
    X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    X(void, glActiveTexture, (GLenum))                                                        \
    X(void, glPixelStorei, (GLenum, GLint))                                                   \
    X(void, glGenFramebuffers, (GLsizei, GLuint *))                                           \
    X(void, glDeleteFramebuffers, (GLsizei, const GLuint *))                                  \
    X(void, glBindFramebuffer, (GLenum, GLuint))                                              \
    X(void, glGenRenderbuffers, (GLsizei, GLuint *))                                          \
    X(void, glDeleteRenderbuffers, (GLsizei, const GLuint *))                                 \
    X(void, glBindRenderbuffer, (GLenum, GLuint))                                             \
    X(void, glRenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei))                        \
    X(void, glFramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint))                      \
    X(GLenum, glCheckFramebufferStatus, (GLenum))                                             \
    X(void, glViewport, (GLint, GLint, GLsizei, GLsizei))                                     \
    X(void, glClear, (GLbitfield))                                                            \
    X(void, glClearColor, (GLfloat, GLfloat, GLfloat, GLfloat))                               \
    X(void, glClearDepthf, (GLfloat))                                                         \
    X(void, glClearStencil, (GLint))                                                          \
    X(void, glEnable, (GLenum))                                                               \
    X(void, glDisable, (GLenum))                                                              \
    X(void, glDepthFunc, (GLenum))                                                            \
    X(void, glDepthMask, (GLboolean))                                                         \
    X(void, glColorMask, (GLboolean, GLboolean, GLboolean, GLboolean))                        \
    X(void, glStencilFunc, (GLenum, GLint, GLuint))                                           \
    X(void, glStencilOp, (GLenum, GLenum, GLenum))                                            \
    X(void, glStencilMask, (GLuint))                                                          \
    X(void, glBlendFunc, (GLenum, GLenum))                                                    \
    X(void, glCullFace, (GLenum))                                                             \
    X(void, glFrontFace, (GLenum))                                                            \
    X(void, glPolygonOffset, (GLfloat, GLfloat))                                              \
    X(void, glDrawElements, (GLenum, GLsizei, GLenum, const void *))                          \
    X(void, glReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *))           \
    X(const unsigned char *, glGetString, (GLenum))                                           \
    X(void, glGenVertexArrays, (GLsizei, GLuint *))                                           \
    X(void, glDeleteVertexArrays, (GLsizei, const GLuint *))                                  \
    X(void, glBindVertexArray, (GLuint))                                                      \
    X(void, glDrawArrays, (GLenum, GLint, GLsizei))                                           \
    X(void, glDrawBuffers, (GLsizei, const GLenum *))                                         \
    X(void, glClearBufferuiv, (GLenum, GLint, const GLuint *))                                \
    X(void, glFramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint))                  \
    X(void, glGetIntegerv, (GLenum, GLint *))                                                 \
    X(void, glInvalidateFramebuffer, (GLenum, GLsizei, const GLenum *))                       \
    X(void, glFlush, (void))                                                                  \
    X(void, glTexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    X(void, glUniform2f, (GLint, GLfloat, GLfloat))                                           \
    X(void *, glMapBufferRange, (GLenum, intptr_t, GLsizeiptr, GLbitfield))                  \
    X(GLboolean, glUnmapBuffer, (GLenum))                                                     \
    X(void, glRenderbufferStorageMultisample, (GLenum, GLsizei, GLenum, GLsizei, GLsizei))   \
    X(void, glBlitFramebuffer, (GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum)) \
    X(void, glUniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat))                        \
    X(void, glReadBuffer, (GLenum))                                                           \
    X(GLenum, glGetError, (void))

#define GL3_DECL(ret, name, args) static ret(GL3_API *p_##name) args;
GL3_FUNCS(GL3_DECL)
#undef GL3_DECL
#define glCreateShader p_glCreateShader
#define glShaderSource p_glShaderSource
#define glCompileShader p_glCompileShader
#define glGetShaderiv p_glGetShaderiv
#define glGetShaderInfoLog p_glGetShaderInfoLog
#define glDeleteShader p_glDeleteShader
#define glCreateProgram p_glCreateProgram
#define glAttachShader p_glAttachShader
#define glLinkProgram p_glLinkProgram
#define glGetProgramiv p_glGetProgramiv
#define glGetProgramInfoLog p_glGetProgramInfoLog
#define glUseProgram p_glUseProgram
#define glDeleteProgram p_glDeleteProgram
#define glGetUniformLocation p_glGetUniformLocation
#define glUniform1i p_glUniform1i
#define glUniform4i p_glUniform4i
#define glUniform1iv p_glUniform1iv
#define glGenBuffers p_glGenBuffers
#define glDeleteBuffers p_glDeleteBuffers
#define glBindBuffer p_glBindBuffer
#define glBufferData p_glBufferData
#define glEnableVertexAttribArray p_glEnableVertexAttribArray
#define glVertexAttribPointer p_glVertexAttribPointer
#define glGenTextures p_glGenTextures
#define glDeleteTextures p_glDeleteTextures
#define glBindTexture p_glBindTexture
#define glTexParameteri p_glTexParameteri
#define glTexImage2D p_glTexImage2D
#define glActiveTexture p_glActiveTexture
#define glPixelStorei p_glPixelStorei
#define glGenFramebuffers p_glGenFramebuffers
#define glDeleteFramebuffers p_glDeleteFramebuffers
#define glBindFramebuffer p_glBindFramebuffer
#define glGenRenderbuffers p_glGenRenderbuffers
#define glDeleteRenderbuffers p_glDeleteRenderbuffers
#define glBindRenderbuffer p_glBindRenderbuffer
#define glRenderbufferStorage p_glRenderbufferStorage
#define glFramebufferRenderbuffer p_glFramebufferRenderbuffer
#define glCheckFramebufferStatus p_glCheckFramebufferStatus
#define glViewport p_glViewport
#define glClear p_glClear
#define glClearColor p_glClearColor
#define glClearDepthf p_glClearDepthf
#define glClearStencil p_glClearStencil
#define glEnable p_glEnable
#define glDisable p_glDisable
#define glDepthFunc p_glDepthFunc
#define glDepthMask p_glDepthMask
#define glColorMask p_glColorMask
#define glStencilFunc p_glStencilFunc
#define glStencilOp p_glStencilOp
#define glStencilMask p_glStencilMask
#define glBlendFunc p_glBlendFunc
#define glCullFace p_glCullFace
#define glFrontFace p_glFrontFace
#define glPolygonOffset p_glPolygonOffset
#define glDrawElements p_glDrawElements
#define glReadPixels p_glReadPixels
#define glGetString p_glGetString
#define glGetError p_glGetError
#define glMapBufferRange p_glMapBufferRange
#define glUnmapBuffer p_glUnmapBuffer
#define glUniform1f p_glUniform1f
#define glGenVertexArrays p_glGenVertexArrays
#define glDeleteVertexArrays p_glDeleteVertexArrays
#define glBindVertexArray p_glBindVertexArray
#define glDrawArrays p_glDrawArrays
#define glDrawBuffers p_glDrawBuffers
#define glClearBufferuiv p_glClearBufferuiv
#define glFramebufferTexture2D p_glFramebufferTexture2D
#define glGetIntegerv p_glGetIntegerv
#define glFlush p_glFlush
#define glInvalidateFramebuffer p_glInvalidateFramebuffer
#define glTexSubImage2D p_glTexSubImage2D
#define glUniform2f p_glUniform2f
#define glUniform4f p_glUniform4f
#define glRenderbufferStorageMultisample p_glRenderbufferStorageMultisample
#define glBlitFramebuffer p_glBlitFramebuffer
#define glReadBuffer p_glReadBuffer
#define GL_DEPTH_BUFFER_BIT_ 0x0100
#define GL_MAX_SAMPLES 0x8D57
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_COLOR_BUFFER_BIT_ 0x4000

static bool ms_target(void);
static bool load_gl(void) {
#define GL3_LOAD(ret, name, args)                                         \
    p_##name = (ret(GL3_API *) args)SDL_GL_GetProcAddress(#name);         \
    if (p_##name == NULL) {                                               \
        pc_warn("gpu3d-gl: function %s missing", #name);                  \
        return false;                                                     \
    }
    GL3_FUNCS(GL3_LOAD)
#undef GL3_LOAD
    return true;
}

/* ---------------------------------------------------------------- shaders */

static const char *const k_vs =
    "layout(location=0) in vec4 a_pos;\n"
    "layout(location=1) in vec3 a_col;\n"
    "layout(location=2) in vec2 a_st;\n"
    "layout(location=3) in vec4 a_p0;\n"
    "layout(location=4) in vec4 a_p1;\n"
    "out vec3 v_col;\n"
    "out vec2 v_st;\n"
    "flat out vec4 v_p0;\n"
    "flat out vec4 v_p1;\n"
    "uniform vec4 u_snap;\n"
    "void main() {\n"
    "    gl_Position = a_pos;\n"
    "    if (u_snap.z != 0.0 && a_pos.w > 0.0) {\n"
    "        vec2 px = floor((a_pos.xy / a_pos.w * 0.5 + 0.5) * u_snap.xy + 0.5);\n"
    "        gl_Position.xy = (px / u_snap.xy * 2.0 - 1.0) * a_pos.w;\n"
    "    }\n"
    "    v_col = a_col; v_st = a_st; v_p0 = a_p0; v_p1 = a_p1;\n"
    "}\n";

/* p0 = (alpha, mode, flags: 1 textured | 2 fog, -), p1 = (s shift, t shift, wrap: 1 rep S | 2 rep T | 4 flip S | 8 flip T, -) */
static const char *const k_fs =
    "precision highp float;\n"
    "precision highp int;\n"
    "precision highp sampler2D;\n"
    "in vec3 v_col;\n"
    "in vec2 v_st;\n"
    "flat in vec4 v_p0;\n"
    "flat in vec4 v_p1;\n"
    "layout(location=0) out vec4 o_color;\n"
    "layout(location=1) out uint o_id;\n"
    "uniform sampler2D u_tex;\n"
    "uniform ivec4 u_g0;\n"    /* x highlight, y alpha test, z alpha ref */
    "uniform ivec4 u_fog;\n"   /* x enable, y alpha only, z shift, w offset */
    "uniform ivec4 u_fogc;\n"  /* fog colour r g b a (0..31) */
    "uniform int u_toon[32];\n"
    "uniform int u_fogtab[32];\n"
    "int c5(float v) { return clamp(int(floor(v + 0.5)), 0, 31); }\n"
    "int wrap1(int s, int sh, int rep, int flip) {\n"
    "    int sz = 1 << sh;\n"
    "    if (rep == 0) return clamp(s, 0, sz - 1);\n"
    "    if (flip != 0 && ((s >> sh) & 1) != 0) return sz - 1 - (s & (sz - 1));\n"
    "    return s & (sz - 1);\n"
    "}\n"
    "void main() {\n"
    "    int R = c5(v_col.r), G = c5(v_col.g), B = c5(v_col.b);\n"
    "    int A = int(v_p0.x + 0.5);\n"
    "    int mode = int(v_p0.y + 0.5);\n"
    "    int fl = int(v_p0.z + 0.5);\n"
    "    if ((fl & 1) != 0) {\n"
    "        int ssh = int(v_p1.x + 0.5), tsh = int(v_p1.y + 0.5), wf = int(v_p1.z + 0.5);\n"
    "        int sw = 1 << ssh, th = 1 << tsh;\n"
    "        int s = int(floor(v_st.x)), t = int(floor(v_st.y));\n"
    "        if ((wf & 1) != 0) {\n"
    "            if ((wf & 4) != 0 && ((s >> ssh) & 1) != 0) s = sw - 1 - (s & (sw - 1)); else s = s & (sw - 1);\n"
    "        } else s = clamp(s, 0, sw - 1);\n"
    "        if ((wf & 2) != 0) {\n"
    "            if ((wf & 8) != 0 && ((t >> tsh) & 1) != 0) t = th - 1 - (t & (th - 1)); else t = t & (th - 1);\n"
    "        } else t = clamp(t, 0, th - 1);\n"
    "        vec4 tx = texelFetch(u_tex, ivec2(s, t), 0);\n"
    /* "Filtro de textura": colour from the 4 nearest texels weighted by their alpha (cut-out edges do not darken);
     * the alpha, so the cut-out shape, stays the nearest texel's */
    "        if (u_g0.w != 0 && tx.a > 0.0) {\n"
    "            vec2 q = v_st - 0.5;\n"
    "            ivec2 i0 = ivec2(floor(q));\n"
    "            vec2 fr = q - floor(q);\n"
    "            int s0 = wrap1(i0.x, ssh, wf & 1, wf & 4), s1 = wrap1(i0.x + 1, ssh, wf & 1, wf & 4);\n"
    "            int t0 = wrap1(i0.y, tsh, wf & 2, wf & 8), t1 = wrap1(i0.y + 1, tsh, wf & 2, wf & 8);\n"
    "            vec4 ta_ = texelFetch(u_tex, ivec2(s0, t0), 0), tb_ = texelFetch(u_tex, ivec2(s1, t0), 0);\n"
    "            vec4 tc_ = texelFetch(u_tex, ivec2(s0, t1), 0), td_ = texelFetch(u_tex, ivec2(s1, t1), 0);\n"
    "            float wa = (1.0 - fr.x) * (1.0 - fr.y) * ta_.a, wb = fr.x * (1.0 - fr.y) * tb_.a;\n"
    "            float wc = (1.0 - fr.x) * fr.y * tc_.a, wd = fr.x * fr.y * td_.a;\n"
    "            float ws = wa + wb + wc + wd;\n"
    "            if (ws > 0.0) tx.rgb = (ta_.rgb * wa + tb_.rgb * wb + tc_.rgb * wc + td_.rgb * wd) / ws;\n"
    "        }\n"
    "        int tr = int(tx.r * 31.0 + 0.5), tg = int(tx.g * 31.0 + 0.5), tb = int(tx.b * 31.0 + 0.5);\n"
    "        int ta = int(tx.a * 31.0 + 0.5);\n"
    "#ifndef NODISC\n"
    "        if (ta == 0) discard;\n"
    "#endif\n"
    "        if (mode == 1) {\n"
    "            R = (tr * ta + R * (31 - ta)) / 31;\n"
    "            G = (tg * ta + G * (31 - ta)) / 31;\n"
    "            B = (tb * ta + B * (31 - ta)) / 31;\n"
    "        } else if (mode == 2) {\n"
    "            int tcol = u_toon[R & 31];\n"
    "            int sr = tcol & 31, sg = (tcol >> 5) & 31, sb = (tcol >> 10) & 31;\n"
    "            if (u_g0.x == 0) {\n"
    "                R = ((tr + 1) * (sr + 1) - 1) / 32; G = ((tg + 1) * (sg + 1) - 1) / 32; B = ((tb + 1) * (sb + 1) - 1) / 32;\n"
    "            } else {\n"
    "                R = ((tr + 1) * (R + 1) - 1) / 32 + sr; G = ((tg + 1) * (R + 1) - 1) / 32 + sg; B = ((tb + 1) * (R + 1) - 1) / 32 + sb;\n"
    "                R = min(R, 31); G = min(G, 31); B = min(B, 31);\n"
    "            }\n"
    "            A = ((ta + 1) * (A + 1) - 1) / 32;\n"
    "        } else {\n"
    "            R = ((tr + 1) * (R + 1) - 1) / 32;\n"
    "            G = ((tg + 1) * (G + 1) - 1) / 32;\n"
    "            B = ((tb + 1) * (B + 1) - 1) / 32;\n"
    "            A = ((ta + 1) * (A + 1) - 1) / 32;\n"
    "        }\n"
    "    } else if (mode == 2) {\n"
    "        int tcol = u_toon[R & 31];\n"
    "        if (u_g0.x == 0) { R = tcol & 31; G = (tcol >> 5) & 31; B = (tcol >> 10) & 31; }\n"
    "    }\n"
    "#ifndef NODISC\n"
    "    if (A == 0) discard;\n"
    "    if (u_g0.y != 0 && A <= u_g0.z) discard;\n"
    "#endif\n"
    "    if (u_fog.x != 0 && (fl & 2) != 0) {\n"
    "#ifdef WBUF\n"
    "        int z15 = int((1.0 / gl_FragCoord.w) * 64.0);\n"
    "#else\n"
    "        int z15 = int(gl_FragCoord.z * 32767.0);\n"
    "#endif\n"
    "        int step = 0x400 >> u_fog.z;\n"
    "        int idx = step > 0 ? (z15 - u_fog.w) / step : 0;\n"
    "        int density = u_fogtab[clamp(idx, 0, 31)];\n"
    "        if (density >= 127) density = 128;\n"
    "        if (u_fog.y == 0) {\n"
    "            R = (u_fogc.x * density + R * (128 - density)) / 128;\n"
    "            G = (u_fogc.y * density + G * (128 - density)) / 128;\n"
    "            B = (u_fogc.z * density + B * (128 - density)) / 128;\n"
    "        }\n"
    "        A = min((u_fogc.w * density + A * (128 - density)) / 128, 31);\n"
    "    }\n"
    "    float a = float(A + 1) / 32.0;\n"
    "    o_color = vec4(vec3(float(R), float(G), float(B)) * (a / 31.0), a);\n"
    "    o_id = uint(int(v_p0.w + 0.5)) | (A < 31 ? 128u : 0u);\n"
    "#ifdef WBUF\n"
    /* w >= 1024 (far sea of the title screen) must stay nearer than the max clear depth 1.0, as on the DS */
    "    gl_FragDepth = clamp((1.0 / gl_FragCoord.w) / 1024.0, 0.0, 0.99999);\n"
    "#endif\n"
    "}\n";

/* Edge marking post pass (DISP3DCNT bit 5): rules of apply_edges() in gpu3d_pc.c. */
static const char *const k_post_vs =
    "void main() {\n"
    "    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
    "    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";
static const char *const k_post_fs =
    "precision highp float;\n"
    "precision highp int;\n"
    "precision highp sampler2D;\n"
    "precision highp usampler2D;\n"
    "uniform sampler2D u_col;\n"
    "uniform usampler2D u_id;\n"
    "uniform sampler2D u_dep;\n"
    "uniform ivec4 u_clr;\n"    /* x clear polygon ID, y 1 = clear depth is the far plane (screen border always farther) */
    "uniform float u_cdep;\n"
    "uniform int u_ec[8];\n"
    "out vec4 o;\n"
    "void main() {\n"
    "    ivec2 p = ivec2(gl_FragCoord.xy);\n"
    "    ivec2 sz = textureSize(u_col, 0);\n"
    "    vec4 c = texelFetch(u_col, p, 0);\n"
    "    o = c;\n"
    "    if (u_clr.z == 0) return;\n"   /* high-res pass-through: edge marking off */
    "    uint idr = texelFetch(u_id, p, 0).r;\n"
    "    if (c.a < 0.99 || (idr & 128u) != 0u) return;\n"
    "    int id = int(idr & 63u);\n"
    "    if (p.x > 0 && p.y > 0 && p.x < sz.x - 1 && p.y < sz.y - 1) {\n"
    "        uint m = texelFetch(u_id, p + ivec2(-1, 0), 0).r ^ idr;\n"
    "        m |= texelFetch(u_id, p + ivec2(1, 0), 0).r ^ idr;\n"
    "        m |= texelFetch(u_id, p + ivec2(0, -1), 0).r ^ idr;\n"
    "        m |= texelFetch(u_id, p + ivec2(0, 1), 0).r ^ idr;\n"
    "        if ((m & 63u) == 0u) return;\n"   /* no neighbour with another ID: no outline */
    "    }\n"
    "    float d = texelFetch(u_dep, p, 0).r;\n"
    "    bool edge = false;\n"
    "    for (int k = 0; k < 4; k++) {\n"
    "        ivec2 q = p + (k == 0 ? ivec2(-1, 0) : k == 1 ? ivec2(1, 0) : k == 2 ? ivec2(0, -1) : ivec2(0, 1));\n"
    "        int nid; float nd;\n"
    "        if (q.x < 0 || q.y < 0 || q.x >= sz.x || q.y >= sz.y) { nid = u_clr.x; nd = u_clr.y != 0 ? 2.0 : u_cdep; }\n"
    "        else {\n"
    "            nid = int(texelFetch(u_id, q, 0).r & 63u); nd = texelFetch(u_dep, q, 0).r;\n"
    /* a one-pixel hole (rasteriser crack at a T-junction, GPU fill-rule differences) is not an outline:
     * without this each crack makes its four neighbours black (a "+") */
    "            if (nid != id && texelFetch(u_col, q, 0).a < 0.01) {\n"
    "                ivec2 q2 = q + (q - p);\n"
    "                if (q2.x >= 0 && q2.y >= 0 && q2.x < sz.x && q2.y < sz.y && texelFetch(u_col, q2, 0).a > 0.5) continue;\n"
    "            }\n"
    "        }\n"
    "        if (nid != id && nd > d) edge = true;\n"
    "    }\n"
    "    if (edge) {\n"
    "        int ec = u_ec[id >> 3];\n"
    "        o = vec4(float(ec & 31), float((ec >> 5) & 31), float((ec >> 10) & 31), 31.0) / 31.0;\n"
    "    }\n"
    "}\n";

typedef struct {
    GLuint prog;
    GLint u_tex, u_g0, u_fog, u_fogc, u_toon, u_fogtab, u_snap;
} Prog;

static GLuint compile(GLenum type, const char *def, const char *src) {
    GLuint s = glCreateShader(type);
    const char *parts[3] = { "#version 300 es\n", def, src };
    glShaderSource(s, 3, parts, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof log, NULL, log);
        pc_warn("gpu3d-gl: shader compile error: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

/* v: 1 = w-buffer, 2 = no discard (a shader that can discard turns off Mali's early depth test and hidden
 * surface removal for its draws: every covered fragment of every layer was shaded, ~45% of the 3D GPU time) */
static bool make_prog(Prog *p, int v) {
    static const char *const defs[4] = { "\n", "#define WBUF\n", "#define NODISC\n", "#define WBUF\n#define NODISC\n" };
    const char *def = defs[v & 3];
    GLuint vs = compile(GL_VERTEX_SHADER, "\n", k_vs), fs = compile(GL_FRAGMENT_SHADER, def, k_fs);
    if (!vs || !fs) return false;
    p->prog = glCreateProgram();
    glAttachShader(p->prog, vs);
    glAttachShader(p->prog, fs);
    glLinkProgram(p->prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(p->prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(p->prog, sizeof log, NULL, log);
        pc_warn("gpu3d-gl: shader link error: %s", log);
        return false;
    }
    p->u_tex = glGetUniformLocation(p->prog, "u_tex");
    p->u_g0 = glGetUniformLocation(p->prog, "u_g0");
    p->u_fog = glGetUniformLocation(p->prog, "u_fog");
    p->u_fogc = glGetUniformLocation(p->prog, "u_fogc");
    p->u_toon = glGetUniformLocation(p->prog, "u_toon");
    p->u_fogtab = glGetUniformLocation(p->prog, "u_fogtab");
    p->u_snap = glGetUniformLocation(p->prog, "u_snap");
    return true;
}

/* ------------------------------------------------------------------ state */

static SDL_Window *s_win;
static SDL_GLContext s_ctx;
static bool s_ok, s_enabled = true;
static GLuint s_fbo, s_fbo2, s_tex_col, s_tex_id, s_tex_dep, s_rb2, s_vao_empty, s_vbo, s_ibo, s_dummy_tex;
static GLuint s_post;
static bool s_col_is_hi;   /* s_fbo colour attachment 0 is currently an s_hi texture */
/* high-resolution mode (s_k == 2): the edge pass writes the final image into one of two textures that
 * the GPU compositor samples later; a point-sampled native copy (s_fbo3) is what the CPU reads back */
static GLuint s_hi[2], s_lo_rb, s_fbo3, s_down, s_comp, s_scr_tex, s_fbo_comp;
static GLint s_down_u, s_comp_u[5];
static int s_hi_cur, s_hi_samp;   /* texture just written / texture matching s_px */
static bool s_share, s_hi_have;
static GLuint s_pbo[2];
static uint32_t s_pbo_frame[2];   /* frame whose image sits in each PBO (0 = none) */
static int s_async;
static const uint8_t *s_map;   /* mapped PBO holding the previous frame (until pc_gl3d_release_pixels) */
static GLuint s_map_buf;
static bool s_got_prev;   /* pc_gl3d_fetch_prev() mapped the previous frame for this one */
static int s_pbo_cur;
static GLint s_post_u[6];   /* col id dep clr cdep ec */
static Prog s_prog[4];
static bool s_prog_ready[4];
static uint8_t s_px[LO_W * LO_H * 4];
static int s_fallbacks_logged;
/* image quality options (Port menu): MSAA sample count (0 = off), sub-pixel vertices, bilinear textures */
static int s_msaa_want, s_msaa_max = -1, s_msaa_n;
static bool s_msaa_broken;   /* a multisampled target was incomplete once: never tried again */
static bool s_subpix = true, s_bilin;
static GLuint s_fbo_ms, s_rb_ms_col, s_rb_ms_dep, s_rb_ms_id;
static int s_ms_w, s_ms_h;

#define VTX_FLOATS 17
#define MAX_POLYS 4096
static float s_vbuf[MAX_POLYS * MAX_POLY_VTX * VTX_FLOATS];
static uint16_t s_ibuf[MAX_POLYS * (MAX_POLY_VTX - 2) * 3];

/* ----------------------------------------------------------- texture cache */

#define TE_SLOTS 1024
#define TE_PROBE 8

typedef struct {
    uint64_t key, sig;
    GLuint   id;
    uint32_t last_used, checked;
    int      w, h;
    bool     used;
    bool     holes;   /* some texel is not fully opaque (the shader may discard) */
} TexEnt;

static Gl3dTexSigFn s_sig_fn;
static Gl3dTexDecodeFn s_dec_fn;
void pc_gl3d_set_tex_hooks(Gl3dTexSigFn sig, Gl3dTexDecodeFn decode) {
    s_sig_fn = sig;
    s_dec_fn = decode;
}

static TexEnt s_te[TE_SLOTS];
static size_t s_te_bytes;
static uint32_t s_dec[1024 * 1024];
static uint32_t s_stat_decodes, s_stat_hits;

static void te_free(TexEnt *e) {
    if (!e->used) return;
    glDeleteTextures(1, &e->id);
    s_te_bytes -= (size_t)e->w * e->h * 4;
    memset(e, 0, sizeof *e);
}

static void te_upload(TexEnt *e, uint32_t param, uint32_t pltt, bool create) {
    int w, h;
    s_dec_fn(param, pltt, s_dec, &w, &h);
    if (create) {
        glGenTextures(1, &e->id);
    } else {
        s_te_bytes -= (size_t)e->w * e->h * 4;
    }
    glBindTexture(GL_TEXTURE_2D, e->id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, s_dec);
    {
        uint32_t a = 0xFF000000u;
        for (int i = 0; i < w * h; i++) a &= s_dec[i];
        e->holes = (a & 0xFF000000u) != 0xFF000000u;
    }
    e->w = w;
    e->h = h;
    s_te_bytes += (size_t)w * h * 4;
    s_stat_decodes++;
}

static GLuint tex_get(uint32_t param, uint32_t pltt, uint32_t frame, bool *holes) {
    int fmt = (param >> 26) & 7;
    if (fmt == 7) pltt = 0;
    uint64_t key = ((uint64_t)pltt << 32) | (param & 0x3FF0FFFFu);
    uint64_t hsh = key * 0x9E3779B97F4A7C15ull;
    uint32_t base = (uint32_t)(hsh >> 40) & (TE_SLOTS - 1);
    TexEnt *victim = NULL;
    for (int i = 0; i < TE_PROBE; i++) {
        TexEnt *e = &s_te[(base + (uint32_t)i) & (TE_SLOTS - 1)];
        if (e->used && e->key == key) {
            if (e->checked != frame) {
                uint64_t sig = s_sig_fn(param, pltt, frame);
                if (sig != e->sig) {
                    te_upload(e, param, pltt, false);
                    e->sig = sig;
                }
                e->checked = frame;
            }
            e->last_used = frame;
            s_stat_hits++;
            *holes = e->holes;
            return e->id;
        }
        if (!e->used) {
            if (victim == NULL || victim->used) victim = e;
        } else if (victim == NULL || (victim->used && e->last_used < victim->last_used)) {
            victim = e;
        }
    }
    if (victim->used) te_free(victim);
    victim->used = true;
    victim->key = key;
    victim->sig = s_sig_fn(param, pltt, frame);
    victim->last_used = victim->checked = frame;
    te_upload(victim, param, pltt, true);
    *holes = victim->holes;
    return victim->id;
}

static void te_trim(uint32_t frame) {
    if (pc_perf_on && frame % 600 == 0) {
        pc_log("gpu3d-gl: texture cache %u KB, %u decodes, %u hits (last 600 frames)", (unsigned)(s_te_bytes >> 10), s_stat_decodes, s_stat_hits);
        s_stat_decodes = s_stat_hits = 0;
    }
    if (frame % 64 != 0) return;
    uint32_t age = s_te_bytes > (48u << 20) ? 60 : 900;
    for (int i = 0; i < TE_SLOTS; i++) {
        if (s_te[i].used && frame - s_te[i].last_used > age) te_free(&s_te[i]);
    }
}

/* ------------------------------------------------------------------ setup */

static void destroy_resources(void) {
    for (int i = 0; i < TE_SLOTS; i++) te_free(&s_te[i]);
    if (s_dummy_tex) glDeleteTextures(1, &s_dummy_tex);
    if (s_vbo) glDeleteBuffers(1, &s_vbo);
    if (s_ibo) glDeleteBuffers(1, &s_ibo);
    if (s_fbo) glDeleteFramebuffers(1, &s_fbo);
    if (s_pbo[0]) glDeleteBuffers(2, s_pbo);
    s_pbo[0] = s_pbo[1] = 0;
    if (s_fbo2) glDeleteFramebuffers(1, &s_fbo2);
    if (s_rb2) glDeleteRenderbuffers(1, &s_rb2);
    if (s_vao_empty) glDeleteVertexArrays(1, &s_vao_empty);
    if (s_post) glDeleteProgram(s_post);
    if (s_hi[0]) glDeleteTextures(2, s_hi);
    if (s_lo_rb) glDeleteRenderbuffers(1, &s_lo_rb);
    if (s_fbo3) glDeleteFramebuffers(1, &s_fbo3);
    if (s_fbo_comp) glDeleteFramebuffers(1, &s_fbo_comp);
    if (s_scr_tex) glDeleteTextures(1, &s_scr_tex);
    if (s_down) glDeleteProgram(s_down);
    if (s_comp) glDeleteProgram(s_comp);
    s_hi[0] = s_hi[1] = s_lo_rb = s_fbo3 = s_fbo_comp = s_scr_tex = s_down = s_comp = 0;
    {
        GLuint t[3] = { s_tex_col, s_tex_id, s_tex_dep };
        glDeleteTextures(3, t);
    }
    for (int i = 0; i < 4; i++) {
        if (s_prog_ready[i]) glDeleteProgram(s_prog[i].prog);
        s_prog_ready[i] = false;
    }
    s_dummy_tex = s_vbo = s_ibo = s_fbo = s_fbo2 = s_rb2 = s_vao_empty = s_post = s_tex_col = s_tex_id = s_tex_dep = 0;
}

bool pc_gl3d_init(void *window) {
    if (s_ctx != NULL) return s_ok;
    SDL_Window *w = window;
    if (w == NULL || !(SDL_GetWindowFlags(w) & SDL_WINDOW_OPENGL)) {
        pc_warn("gpu3d-gl: window has no OpenGL support");
        return false;
    }
    SDL_GLContext prev = SDL_GL_GetCurrentContext();
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 0);
    /* share objects with the renderer's context: the high-res image is sampled by the composition pass */
    SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, prev != NULL ? 1 : 0);
    s_ctx = SDL_GL_CreateContext(w);
    s_share = s_ctx != NULL && prev != NULL;
    if (s_ctx == NULL && prev != NULL) {
        SDL_GL_MakeCurrent(w, prev);
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 0);
        s_ctx = SDL_GL_CreateContext(w);
    }
    if (s_ctx == NULL) {
        pc_warn("gpu3d-gl: GLES 3.0 context unavailable: %s", SDL_GetError());
        if (prev) SDL_GL_MakeCurrent(w, prev);
        return false;
    }
    s_win = w;
    bool ok = load_gl();
    if (ok) {
        const char *ver = (const char *)glGetString(GL_VERSION);
        ok = ver != NULL && strstr(ver, "OpenGL ES 3") != NULL;
        if (!ok) pc_warn("gpu3d-gl: need OpenGL ES 3.x, got '%s'", ver ? ver : "?");
        else pc_log("gpu3d-gl: %s / %s", (const char *)glGetString(GL_RENDERER), ver);
    }
    if (ok) ok = make_prog(&s_prog[0], 0);
    s_prog_ready[0] = ok;
    if (ok) {
        glGenFramebuffers(1, &s_fbo);
        glGenTextures(1, &s_tex_col);
        glGenTextures(1, &s_tex_id);
        glGenTextures(1, &s_tex_dep);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        for (int i = 0; i < 3; i++) {
            glBindTexture(GL_TEXTURE_2D, i == 0 ? s_tex_col : i == 1 ? s_tex_id : s_tex_dep);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        glBindTexture(GL_TEXTURE_2D, s_tex_col);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, FB_W, FB_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glBindTexture(GL_TEXTURE_2D, s_tex_id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, FB_W, FB_H, 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, NULL);
        glBindTexture(GL_TEXTURE_2D, s_tex_dep);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, FB_W, FB_H, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
        glBindFramebuffer(GL_FRAMEBUFFER, s_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_tex_col, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, s_tex_id, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, s_tex_dep, 0);
        {
            const GLenum bufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
            glDrawBuffers(2, bufs);
        }
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            pc_warn("gpu3d-gl: framebuffer incomplete");
            ok = false;
        }
        /* edge-marking output target + program */
        glGenFramebuffers(1, &s_fbo2);
        glGenRenderbuffers(1, &s_rb2);
        glBindRenderbuffer(GL_RENDERBUFFER, s_rb2);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, FB_W, FB_H);
        glBindFramebuffer(GL_FRAMEBUFFER, s_fbo2);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_rb2);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            pc_warn("gpu3d-gl: edge framebuffer incomplete");
            ok = false;
        }
        glGenVertexArrays(1, &s_vao_empty);
        {
            /* PHG_GPU3D_ASYNC=1: read the image back through two PBOs, one frame late (no GPU stall) */
            const char *as = getenv("PHG_GPU3D_ASYNC");
            s_async = as != NULL ? atoi(as) : 0;
            if (s_async == 1) {
                glGenBuffers(2, s_pbo);
                for (int i = 0; i < 2; i++) {
                    glBindBuffer(GL_PIXEL_PACK_BUFFER, s_pbo[i]);
                    glBufferData(GL_PIXEL_PACK_BUFFER, (GLsizeiptr)sizeof s_px, NULL, GL_STREAM_READ);
                }
                glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
                pc_log("gpu3d-gl: async read-back (PBO, 1 frame of latency)");
            }
        }
        {
            GLuint vs = compile(GL_VERTEX_SHADER, "\n", k_post_vs), fs = compile(GL_FRAGMENT_SHADER, "\n", k_post_fs);
            if (vs && fs) {
                s_post = glCreateProgram();
                glAttachShader(s_post, vs);
                glAttachShader(s_post, fs);
                glLinkProgram(s_post);
                GLint lk = 0;
                glGetProgramiv(s_post, GL_LINK_STATUS, &lk);
                if (!lk) {
                    char log[1024];
                    glGetProgramInfoLog(s_post, sizeof log, NULL, log);
                    pc_warn("gpu3d-gl: edge shader link error: %s", log);
                    ok = false;
                }
            } else {
                ok = false;
            }
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            if (ok) {
                static const char *const nm[6] = { "u_col", "u_id", "u_dep", "u_clr", "u_cdep", "u_ec" };
                for (int i = 0; i < 6; i++) s_post_u[i] = glGetUniformLocation(s_post, nm[i]);
            }
        }
    }
    if (ok) {
        glGenBuffers(1, &s_vbo);
        glGenBuffers(1, &s_ibo);
        glGenTextures(1, &s_dummy_tex);
        uint32_t white = 0xFFFFFFFFu;
        glBindTexture(GL_TEXTURE_2D, s_dummy_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &white);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        /* vertex layout is fixed: bind once (the VBO / IBO bindings are state of the default VAO) */
        glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s_ibo);
        const GLsizei stride = VTX_FLOATS * 4;
        static const int comps[5] = { 4, 3, 2, 4, 4 };
        int off = 0;
        for (int i = 0; i < 5; i++) {
            glEnableVertexAttribArray((GLuint)i);
            glVertexAttribPointer((GLuint)i, comps[i], GL_FLOAT, GL_FALSE, stride, (const void *)(intptr_t)(off * 4));
            off += comps[i];
        }
        glDisable(GL_DITHER);
        glDisable(GL_SCISSOR_TEST);
        glFrontFace(GL_CCW);
        if (glGetError() != 0) {
            pc_warn("gpu3d-gl: GL error during setup");
            ok = false;
        }
        if (ok) {
            /* try the anti-aliasing target now: a GPU that refuses it (Mali-G31) never shows the option, and no frame
             * is ever drawn into an incomplete target (that used to freeze the 3D picture) */
            const int want = s_msaa_want;
            s_msaa_want = 4;
            (void)ms_target();
            s_msaa_want = want;
            glBindFramebuffer(GL_FRAMEBUFFER, s_fbo);
        }
    }
    if (!ok) {
        destroy_resources();
        SDL_GL_DeleteContext(s_ctx);
        s_ctx = NULL;
    }
    if (prev) SDL_GL_MakeCurrent(w, prev);
    s_ok = ok;
    if (ok) pc_log("gpu3d-gl: enabled (FBO %dx%d)", FB_W, FB_H);
    return ok;
}

bool pc_gl3d_init_test_window(void) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return false;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_Window *w = SDL_CreateWindow("gpu3d", 0, 0, 256, 192, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    return w != NULL && pc_gl3d_init(w);
}

void pc_gl3d_shutdown(void) {
    if (s_ctx == NULL) return;
    SDL_GLContext prev = SDL_GL_GetCurrentContext();
    if (s_ok && SDL_GL_MakeCurrent(s_win, s_ctx) == 0) destroy_resources();
    SDL_GL_DeleteContext(s_ctx);
    s_ctx = NULL;
    s_ok = false;
    if (prev && prev != s_ctx) SDL_GL_MakeCurrent(s_win, prev);
}

bool pc_gl3d_active(void) { return s_ok && s_enabled; }

void pc_gl3d_set_quality(int msaa, bool subpixel, bool bilinear) {
    s_msaa_want = msaa;
    s_subpix = subpixel;
    s_bilin = bilinear;
}

/* Multisampled colour + depth/stencil target at FB_W x FB_H for the scene pass (context current). */
static bool ms_target(void) {
    if (s_msaa_max < 0) {
        GLint m = 0;
        glGetIntegerv(GL_MAX_SAMPLES, &m);
        s_msaa_max = m;
        pc_log("gpu3d-gl: up to %dx MSAA", m);
    }
    int n = s_msaa_want < s_msaa_max ? s_msaa_want : s_msaa_max;
    if (n < 2 || s_msaa_broken) return false;
    if (s_fbo_ms != 0 && s_ms_w == FB_W && s_ms_h == FB_H && s_msaa_n == n) return true;
    if (s_fbo_ms == 0) {
        glGenFramebuffers(1, &s_fbo_ms);
        glGenRenderbuffers(1, &s_rb_ms_col);
        glGenRenderbuffers(1, &s_rb_ms_dep);
        glGenRenderbuffers(1, &s_rb_ms_id);
    }
    glBindRenderbuffer(GL_RENDERBUFFER, s_rb_ms_col);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, n, GL_RGBA8, FB_W, FB_H);
    glBindRenderbuffer(GL_RENDERBUFFER, s_rb_ms_dep);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, n, GL_DEPTH24_STENCIL8, FB_W, FB_H);
    glBindRenderbuffer(GL_RENDERBUFFER, s_rb_ms_id);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, n, GL_R8UI, FB_W, FB_H);
    glBindFramebuffer(GL_FRAMEBUFFER, s_fbo_ms);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_rb_ms_col);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, s_rb_ms_dep);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_RENDERBUFFER, s_rb_ms_id);
    const GLenum b1[2] = { GL_COLOR_ATTACHMENT0, GL_NONE };
    glDrawBuffers(2, b1);
    s_ms_w = FB_W; s_ms_h = FB_H; s_msaa_n = n;
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        pc_warn("gpu3d-gl: %dx MSAA target incomplete, anti-aliasing off for good", n);
        s_msaa_want = 0;
        s_msaa_broken = true;
        glBindFramebuffer(GL_FRAMEBUFFER, s_fbo);   /* the scene is drawn into s_fbo instead (was left on the broken one) */
        glDeleteFramebuffers(1, &s_fbo_ms);
        glDeleteRenderbuffers(1, &s_rb_ms_col);
        glDeleteRenderbuffers(1, &s_rb_ms_dep);
        glDeleteRenderbuffers(1, &s_rb_ms_id);
        s_fbo_ms = s_rb_ms_col = s_rb_ms_dep = s_rb_ms_id = 0;
        s_ms_w = s_ms_h = s_msaa_n = 0;
        while (glGetError() != 0) {}
        return false;
    }
    pc_log("gpu3d-gl: %dx MSAA at %dx%d", n, FB_W, FB_H);
    return true;
}
void pc_gl3d_enable(bool on) { s_enabled = on; }
int pc_gl3d_scale(void) { return GL3_SCALE; }
const uint8_t *pc_gl3d_pixels(void) { return s_map != NULL ? s_map : s_px; }

void pc_gl3d_release_pixels(void) {
    if (s_map == NULL) return;
    SDL_GLContext prev = SDL_GL_GetCurrentContext();
    if (prev != s_ctx && SDL_GL_MakeCurrent(s_win, s_ctx) != 0) return;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, s_map_buf);
    glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    s_map = NULL;
    if (prev != NULL && prev != s_ctx) SDL_GL_MakeCurrent(s_win, prev);
}

/* ------------------------------------------------------------------ frame */

typedef struct {
    GLuint  tex;
    int     vp[4];
    uint8_t cull;        /* 0 none culled, 1 cull back, 2 cull front, 3 cull both */
    uint8_t depth_eq, depth_write, trans, stencil_ref, nodisc;
    int     first, count;   /* indices */
} Batch;

#define MAX_BATCHES MAX_POLYS
static Batch s_batch[MAX_BATCHES];

static bool batch_same(const Batch *a, const Batch *b) {
    return a->tex == b->tex && a->nodisc == b->nodisc && a->cull == b->cull && a->depth_eq == b->depth_eq && a->depth_write == b->depth_write &&
           a->trans == b->trans && a->stencil_ref == b->stencil_ref && memcmp(a->vp, b->vp, sizeof a->vp) == 0;
}

/* PHG_PERF split of the GPU 3D path (CPU side): build = vertex/batch arrays + texture cache, gl = GL calls,
 * read = read-back of the previous frame (map + copy) */
static uint64_t s_t_build, s_t_gl, s_t_read;
static int s_t_n;
static void t_report(void) {
    if (++s_t_n < 300) return;
    const double k = 1000.0 / (double)SDL_GetPerformanceFrequency() / (double)s_t_n;
    pc_log("perf: gpu3d split build %.3f | gl %.3f | map %.3f ms/frame", (double)s_t_build * k, (double)s_t_gl * k, (double)s_t_read * k);
    s_t_build = s_t_gl = s_t_read = 0;
    s_t_n = 0;
}

/* Async read-back, step 1 of a frame: maps frame N-1's PBO (pc_gl3d_pixels() then points into it) *before* frame N
 * is queued. Mapping after the draws makes a tile-based GPU (Mali) flush and finish frame N first (3.4 ms stall on
 * the RK3326); frame N-1 was flushed by the previous swap and is done by now. Returns true when the pixels are ready. */
bool pc_gl3d_fetch_prev(uint32_t frame) {
    s_got_prev = false;
    if (!pc_gl3d_active() || !s_async) return false;
    pc_gfx_swap_pending();
    SDL_GLContext pc = SDL_GL_GetCurrentContext();
    if (pc != s_ctx && SDL_GL_MakeCurrent(s_win, s_ctx) != 0) return false;
    pc_gl3d_release_pixels();
    uint64_t t0 = SDL_GetPerformanceCounter();
    const int prev = 1 - s_pbo_cur;
    if (s_pbo_frame[prev] == frame - 1) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, s_pbo[prev]);
        const void *m = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)sizeof s_px, GL_MAP_READ_BIT);
        if (m != NULL) {
            /* stays mapped: the converter reads it on all cores (the mapping is uncached memory: one core
             * copying it took 2.6 ms), then pc_gl3d_release_pixels() unmaps it */
            s_map = m;
            s_map_buf = s_pbo[prev];
            s_got_prev = true;
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    }
    s_t_read += SDL_GetPerformanceCounter() - t0;
    if (pc != NULL && pc != s_ctx) SDL_GL_MakeCurrent(s_win, pc);
    return s_got_prev;
}

static bool render_inner(const Poly *polys, int n, const Gl3dFrame *f) {
    uint64_t t0 = SDL_GetPerformanceCounter(), t1 = t0;
    bool got_prev = s_got_prev;
    s_got_prev = false;
    const int wbuf = f->wbuffer ? 1 : 0;
    for (int v = wbuf; v < 4; v += 2) {
        if (!s_prog_ready[v]) {
            s_prog_ready[v] = make_prog(&s_prog[v], v);
            if (!s_prog_ready[v]) return false;
        }
    }
    te_trim(f->frame);

    glBindFramebuffer(GL_FRAMEBUFFER, s_fbo);
    /* No edge marking: nothing reads the ID/depth planes afterwards. In high-res mode the scene is drawn straight
     * into the output texture (no 512x384 copy pass), and the planes are invalidated so a tile-based GPU
     * (Mali) never writes them back to memory. */
    const bool direct = s_k > 1 && !((f->disp3dcnt >> 5) & 1);
    if (direct) {
        s_hi_cur ^= 1;
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_hi[s_hi_cur], 0);
        s_col_is_hi = true;
    } else if (s_col_is_hi) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_tex_col, 0);
        s_col_is_hi = false;
    }
    const bool edge_on = (f->disp3dcnt >> 5) & 1;
    /* MSAA: the scene is drawn into the multisampled target and resolved into s_fbo's planes (with edge marking
     * the polygon ID and depth planes too: one sample each, the outlines themselves stay 1 pixel like the DS). */
    const bool ms = s_msaa_want > 1 && ms_target();
    if (ms) glBindFramebuffer(GL_FRAMEBUFFER, s_fbo_ms);
    glViewport(0, 0, FB_W, FB_H);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glStencilMask(0xFF);
    int cr = f->clear_color & 31, cg = (f->clear_color >> 5) & 31, cb = (f->clear_color >> 10) & 31, cA = f->clear_alpha;
    if (((f->disp3dcnt >> 7) & 1) && f->clear_fog) {
        /* the rear plane has one depth: fog it here on the CPU (same arithmetic as the shader) */
        int z15 = f->wbuffer ? (f->clear_depth == 0x7FFF ? 0x7FFFFF : f->clear_depth * 64) : f->clear_depth;
        int shift = (f->disp3dcnt >> 8) & 15, step = 0x400 >> shift;
        int idx = step > 0 ? (z15 - (f->fog_offset & 0x7FFF)) / step : 0;
        idx = idx < 0 ? 0 : idx > 31 ? 31 : idx;
        int density = f->fog_table[idx] & 127;
        if (density >= 127) density = 128;
        int fr = f->fog_color & 31, fg = (f->fog_color >> 5) & 31, fb = (f->fog_color >> 10) & 31, fa = (f->fog_color >> 16) & 31;
        if (!((f->disp3dcnt >> 6) & 1)) {
            cr = (fr * density + cr * (128 - density)) / 128;
            cg = (fg * density + cg * (128 - density)) / 128;
            cb = (fb * density + cb * (128 - density)) / 128;
        }
        cA = (fa * density + cA * (128 - density)) / 128;
        if (cA > 31) cA = 31;
    }
    float ca = cA > 0 ? (float)(cA + 1) / 32.0f : 0.0f;
    glClearColor((float)cr / 31.0f * ca, (float)cg / 31.0f * ca, (float)cb / 31.0f * ca, ca);
    float cd = f->wbuffer ? (f->clear_depth == 0x7FFF ? 1.0f : (float)f->clear_depth / 1024.0f) : (float)f->clear_depth / 32767.0f;
    glClearDepthf(cd > 1.0f ? 1.0f : cd);
    glClearStencil(0);
    {
        const GLenum b1[2] = { GL_COLOR_ATTACHMENT0, GL_NONE }, b2[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glDrawBuffers(2, b1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        if (edge_on) {
            const GLuint cid[4] = { f->clear_id & 63u, 0, 0, 0 };
            glDrawBuffers(2, b2);
            glClearBufferuiv(GL_COLOR, 1, cid);
        }
    }

    /* ---- geometry: vertices in submission order, indices per pass */
    if (n > MAX_POLYS) n = MAX_POLYS;
    const bool tex_on = f->disp3dcnt & 1;
    int nvert = 0;
    int nidx = 0, nb = 0;
    int vbase[MAX_POLYS];
    uint8_t trans[MAX_POLYS];
    for (int i = 0; i < n; i++) {
        const Poly *p = &polys[i];
        int alpha = (p->attr >> 16) & 31, fmt = (p->tex >> 26) & 7, mode = (p->attr >> 4) & 3;
        trans[i] = (alpha > 0 && alpha < 31) || fmt == 1 || fmt == 6;
        bool textured = tex_on && fmt != 0;
        float p0[4] = { (float)alpha, (float)mode, (float)((textured ? 1 : 0) | (((p->attr >> 15) & 1) ? 2 : 0)), (float)((p->attr >> 24) & 63) };
        float p1[4] = { (float)(3 + ((p->tex >> 20) & 7)), (float)(3 + ((p->tex >> 23) & 7)),
                        (float)(((p->tex >> 16) & 1) | (((p->tex >> 17) & 1) << 1) | (((p->tex >> 18) & 1) << 2) | (((p->tex >> 19) & 1) << 3)), 0 };
        vbase[i] = nvert;
        for (int k = 0; k < p->n; k++) {
            const Vtx *v = &p->v[k];
            float *o = &s_vbuf[(size_t)(nvert + k) * VTX_FLOATS];
            o[0] = v->x; o[1] = v->y; o[2] = v->z; o[3] = v->w;
            o[4] = v->r; o[5] = v->g; o[6] = v->b;
            o[7] = v->s; o[8] = v->t;
            memcpy(&o[9], p0, sizeof p0);
            memcpy(&o[13], p1, sizeof p1);
        }
        nvert += p->n;
    }
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < n; i++) {
            if (trans[i] != pass) continue;
            const Poly *p = &polys[i];
            if (p->n < 3) continue;
            Batch b;
            memset(&b, 0, sizeof b);
            int fmt = (p->tex >> 26) & 7;
            bool holes = false;
            b.tex = tex_on && fmt != 0 ? tex_get(p->tex, p->pltt, f->frame, &holes) : s_dummy_tex;
            {
                /* with every texel opaque the fragment's alpha is the polygon's (modulate/decal/toon with ta = 31),
                 * so whether the shader would discard is known here */
                int pa = (p->attr >> 16) & 31;
                b.nodisc = !holes && pa != 0 && !(((f->disp3dcnt >> 2) & 1) && pa <= f->alpha_ref);
            }
            b.vp[0] = p->vx1 * GL3_SCALE;
            b.vp[1] = p->vy1 * GL3_SCALE;
            b.vp[2] = (p->vx2 - p->vx1 + 1) * GL3_SCALE;
            b.vp[3] = (p->vy2 - p->vy1 + 1) * GL3_SCALE;
            bool front = (p->attr >> 7) & 1, back = (p->attr >> 6) & 1;
            b.cull = front && back ? 0 : front ? 1 : back ? 2 : 3;
            b.depth_eq = (p->attr >> 14) & 1;
            b.trans = (uint8_t)pass;
            b.depth_write = !pass || ((p->attr >> 11) & 1);
            b.stencil_ref = pass ? (uint8_t)(0x80 | ((p->attr >> 24) & 63)) : 0;
            if (nb == 0 || !batch_same(&s_batch[nb - 1], &b)) {
                if (nb >= MAX_BATCHES) return false;
                b.first = nidx;
                b.count = 0;
                s_batch[nb++] = b;
            }
            for (int k = 1; k + 1 < p->n; k++) {
                s_ibuf[nidx++] = (uint16_t)vbase[i];
                s_ibuf[nidx++] = (uint16_t)(vbase[i] + k);
                s_ibuf[nidx++] = (uint16_t)(vbase[i] + k + 1);
            }
            s_batch[nb - 1].count = nidx - s_batch[nb - 1].first;
        }
    }

    t1 = SDL_GetPerformanceCounter();
    s_t_build += t1 - t0;
    glBindBuffer(GL_ARRAY_BUFFER, s_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)nvert * VTX_FLOATS * 4, s_vbuf, GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s_ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)nidx * 2, s_ibuf, GL_STREAM_DRAW);

    glActiveTexture(GL_TEXTURE0);
    {
        GLint toon[32], fogt[32];
        for (int i = 0; i < 32; i++) toon[i] = f->toon[i] & 0x7FFF;
        for (int i = 0; i < 32; i++) fogt[i] = f->fog_table[i] & 127;
        for (int v = wbuf; v < 4; v += 2) {
            const Prog *q = &s_prog[v];
            glUseProgram(q->prog);
            glUniform1i(q->u_tex, 0);
            glUniform4i(q->u_g0, (f->disp3dcnt >> 1) & 1, (f->disp3dcnt >> 2) & 1, f->alpha_ref, s_bilin ? 1 : 0);
            glUniform4i(q->u_fog, (f->disp3dcnt >> 7) & 1, (f->disp3dcnt >> 6) & 1, (f->disp3dcnt >> 8) & 15, f->fog_offset & 0x7FFF);
            glUniform4i(q->u_fogc, f->fog_color & 31, (f->fog_color >> 5) & 31, (f->fog_color >> 10) & 31, (f->fog_color >> 16) & 31);
            glUniform1iv(q->u_toon, 32, toon);
            glUniform1iv(q->u_fogtab, 32, fogt);
        }
    }
    const Prog *pr = &s_prog[wbuf | 2];   /* bound last above */

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_STENCIL_TEST);
    glEnable(GL_CULL_FACE);
    const bool blend_on = (f->disp3dcnt >> 3) & 1;

    /* state cache (-1 = unknown) */
    GLuint cur_tex = (GLuint)-1;
    int cur_vp[4] = { -1, -1, -1, -1 };
    int cur_cull = -1, cur_eq = -1, cur_dw = -1, cur_trans = -1, cur_ref = -1, cur_nd = 1;
    for (int i = 0; i < nb; i++) {
        const Batch *b = &s_batch[i];
        if (b->nodisc != cur_nd) {
            cur_nd = b->nodisc;
            pr = &s_prog[wbuf | (cur_nd ? 2 : 0)];
            glUseProgram(pr->prog);
            cur_vp[0] = -1;   /* u_snap is per program */
        }
        if (b->tex != cur_tex) { glBindTexture(GL_TEXTURE_2D, b->tex); cur_tex = b->tex; }
        if (memcmp(cur_vp, b->vp, sizeof cur_vp) != 0) {
            glViewport(b->vp[0], b->vp[1], b->vp[2], b->vp[3]);
            memcpy(cur_vp, b->vp, sizeof cur_vp);
            glUniform4f(pr->u_snap, (float)(b->vp[2] / GL3_SCALE), (float)(b->vp[3] / GL3_SCALE), s_subpix ? 0.0f : 1.0f, 0.0f);
        }
        if (b->cull != cur_cull) {
            cur_cull = b->cull;
            if (b->cull == 0) glDisable(GL_CULL_FACE);
            else {
                glEnable(GL_CULL_FACE);
                glCullFace(b->cull == 1 ? GL_BACK : b->cull == 2 ? GL_FRONT : GL_FRONT_AND_BACK);
            }
        }
        if (b->depth_eq != cur_eq) {
            cur_eq = b->depth_eq;
            glDepthFunc(b->depth_eq ? GL_LEQUAL : GL_LESS);
            if (b->depth_eq) {
                glEnable(GL_POLYGON_OFFSET_FILL);
                glPolygonOffset(0.0f, -2000.0f);   /* DS "equal" tolerates a small depth difference */
            } else {
                glDisable(GL_POLYGON_OFFSET_FILL);
            }
        }
        if (b->depth_write != cur_dw) { cur_dw = b->depth_write; glDepthMask(b->depth_write ? GL_TRUE : GL_FALSE); }
        if (b->trans != cur_trans) {
            cur_trans = b->trans;
            if (b->trans && blend_on) {
                glEnable(GL_BLEND);
                glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            } else {
                glDisable(GL_BLEND);
            }
        }
        if (b->stencil_ref != cur_ref) {
            cur_ref = b->stencil_ref;
            if (b->trans) glStencilFunc(GL_NOTEQUAL, b->stencil_ref, 0xFF);   /* same translucent ID: not drawn */
            else glStencilFunc(GL_ALWAYS, 0, 0xFF);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        }
        glDrawElements(GL_TRIANGLES, b->count, GL_UNSIGNED_SHORT, (const void *)(intptr_t)(b->first * 2));
    }
    glDisable(GL_BLEND);
    glDisable(GL_POLYGON_OFFSET_FILL);

    if (ms) {
        /* resolve into s_fbo's colour image; the samples are never written back to memory */
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_fbo);
        {
            const GLenum b1[2] = { GL_COLOR_ATTACHMENT0, GL_NONE };   /* never the integer ID plane */
            glDrawBuffers(2, b1);
        }
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glBlitFramebuffer(0, 0, FB_W, FB_H, 0, 0, FB_W, FB_H, GL_COLOR_BUFFER_BIT_, GL_NEAREST);
        if (edge_on) {
            const GLenum b2[2] = { GL_NONE, GL_COLOR_ATTACHMENT1 };
            glDrawBuffers(2, b2);
            glReadBuffer(GL_COLOR_ATTACHMENT1);
            glBlitFramebuffer(0, 0, FB_W, FB_H, 0, 0, FB_W, FB_H, GL_COLOR_BUFFER_BIT_, GL_NEAREST);
            glBlitFramebuffer(0, 0, FB_W, FB_H, 0, 0, FB_W, FB_H, GL_DEPTH_BUFFER_BIT_, GL_NEAREST);
            glReadBuffer(GL_COLOR_ATTACHMENT0);
        }
        const GLenum inv[3] = { GL_COLOR_ATTACHMENT0, GL_DEPTH_STENCIL_ATTACHMENT, GL_COLOR_ATTACHMENT1 };
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_fbo_ms);
        glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 3, inv);
        glBindFramebuffer(GL_FRAMEBUFFER, s_fbo);
    }
    if (!edge_on) {
        const GLenum inv[2] = { GL_DEPTH_STENCIL_ATTACHMENT, GL_COLOR_ATTACHMENT1 };
        glInvalidateFramebuffer(GL_FRAMEBUFFER, 2, inv);
    }
    if (edge_on) {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glDisable(GL_CULL_FACE);
        glBindFramebuffer(GL_FRAMEBUFFER, s_fbo2);
        if (s_k > 1) {
            s_hi_cur ^= 1;
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_hi[s_hi_cur], 0);
        }
        glViewport(0, 0, FB_W, FB_H);
        glUseProgram(s_post);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_tex_col);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, s_tex_id);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, s_tex_dep);
        glUniform1i(s_post_u[0], 0);
        glUniform1i(s_post_u[1], 1);
        glUniform1i(s_post_u[2], 2);
        glUniform4i(s_post_u[3], f->clear_id & 63, f->clear_depth == 0x7FFF ? 1 : 0, edge_on ? 1 : 0, 0);
        glUniform1f(s_post_u[4], cd);
        GLint ec[8];
        for (int i = 0; i < 8; i++) ec[i] = f->edge_color[i] & 0x7FFF;
        glUniform1iv(s_post_u[5], 8, ec);
        glBindVertexArray(s_vao_empty);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glActiveTexture(GL_TEXTURE0);
    }
    if (s_k > 1) {
        /* native-size copy for the CPU compositor (point sample: the high-res image is the real output) */
        glBindFramebuffer(GL_FRAMEBUFFER, s_fbo3);
        glViewport(0, 0, LO_W, LO_H);
        glUseProgram(s_down);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_hi[s_hi_cur]);
        glUniform1i(s_down_u, 0);
        glBindVertexArray(s_vao_empty);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
    }
    s_hi_samp = s_hi_cur;
    s_hi_have = s_k > 1;
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    uint64_t t2 = SDL_GetPerformanceCounter();
    s_t_gl += t2 - t1;
    if (pc_perf_on) t_report();
    if (s_async) {
        /* frame N: start the copy into PBO[cur] (picked up at the start of frame N+1) */
        glBindBuffer(GL_PIXEL_PACK_BUFFER, s_pbo[s_pbo_cur]);
        glReadPixels(0, 0, LO_W, LO_H, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        s_pbo_frame[s_pbo_cur] = f->frame;
        s_pbo_cur = 1 - s_pbo_cur;
        s_t_gl += SDL_GetPerformanceCounter() - t2;
        if (got_prev) {
            s_hi_samp = s_hi_cur ^ 1;   /* the image in s_px is the previous frame's */
        } else {
            /* the previous frame did not come through here (software frame / first frame): no lag this once */
            uint64_t t3 = SDL_GetPerformanceCounter();
            glReadPixels(0, 0, LO_W, LO_H, GL_RGBA, GL_UNSIGNED_BYTE, s_px);
            s_t_read += SDL_GetPerformanceCounter() - t3;
        }
        return glGetError() == 0;
    }
    glReadPixels(0, 0, LO_W, LO_H, GL_RGBA, GL_UNSIGNED_BYTE, s_px);
    return glGetError() == 0;
}

bool pc_gl3d_render(const Poly *polys, int n, const Gl3dFrame *f) {
    if (!pc_gl3d_active() || s_sig_fn == NULL || s_dec_fn == NULL) return false;
    pc_gfx_swap_pending();
    SDL_GLContext prev = SDL_GL_GetCurrentContext();
    if (prev != s_ctx && SDL_GL_MakeCurrent(s_win, s_ctx) != 0) return false;
    bool ok = render_inner(polys, n, f);
    if (prev != NULL && prev != s_ctx) SDL_GL_MakeCurrent(s_win, prev);
    if (!ok && s_fallbacks_logged++ < 5) pc_warn("gpu3d-gl: frame failed, software fallback");
    return ok;
}


/* ------------------------------------------------- high-resolution 3D mode */

static const char *const k_down_fs =
    "precision highp float;\n"
    "uniform sampler2D u_t;\n"
    "out vec4 o;\n"
    "void main() { o = texelFetch(u_t, 2 * ivec2(gl_FragCoord.xy), 0); }\n";

/* All coordinate maths is affine over the full-screen triangle, so it runs per vertex (the interpolators do it for
 * free); the Mali-G31 is ALU-bound here (640x480 pixels per frame), the fragment shader keeps only the sampling. */
static const char *const k_comp_vs =
    "precision highp float;\n"
    "uniform ivec4 u_mode;\n"   /* x filter mode, y != 0: drawn into the window (row 0 = top) */
    "uniform vec2 u_dst;\n"     /* output size, pixels */
    "out vec2 v_texel;\n"       /* 2D texel coordinates (0..256, 0..192) */
    "out vec2 v_hi;\n"          /* high-res 3D texture coordinates */
    "flat out vec2 v_sh;\n"     /* sharp bilinear: x scale, y half-width of the flat part */
    "void main() {\n"
    "    vec2 g = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
    "    gl_Position = vec4(g * 2.0 - 1.0, 0.0, 1.0);\n"
    "    vec2 uv = u_mode.y != 0 ? vec2(g.x, 1.0 - g.y) : g;\n"
    "    v_texel = uv * vec2(256.0, 192.0);\n"
    "    v_hi = vec2(uv.x, 1.0 - uv.y);\n"
    "    float sc = max(u_dst.x / 256.0, 1.0);\n"
    "    v_sh = vec2(sc, 0.5 - 0.5 / sc);\n"
    "}\n";

/* 2D (native, with the 3D pixels it shows flagged by alpha 0xFE) + high-res 3D -> final image at the
 * on-screen size. Filtering of the 2D part mirrors the SDL scale modes (0 nearest, 1 sharp bilinear, 2 linear). */
static const char *const k_comp_fs =
    "precision highp float;\n"
    "precision highp int;\n"
    "uniform sampler2D u_scr;\n"
    "uniform sampler2D u_hi;\n"
    "uniform ivec4 u_mode;\n"
    "in vec2 v_texel;\n"
    "in vec2 v_hi;\n"
    "flat in vec2 v_sh;\n"
    "out vec4 o;\n"
    "const vec2 size = vec2(256.0, 192.0);\n"
    "void main() {\n"
    "    vec2 fl = min(floor(v_texel), size - 1.0);\n"
    "    vec4 m = texelFetch(u_scr, ivec2(fl), 0);\n"
    "    vec3 col;\n"
    "    if (u_mode.x == 0) col = m.rgb;\n"
    "    else if (u_mode.x == 2) col = texture(u_scr, v_texel * (1.0 / size)).rgb;\n"
    "    else {\n"
    "        vec2 c = v_texel - fl - 0.5;\n"
    "        vec2 f = (c - clamp(c, -v_sh.y, v_sh.y)) * v_sh.x + 0.5;\n"
    "        col = texture(u_scr, (fl + f) * (1.0 / size)).rgb;\n"
    "    }\n"
    "    if (m.a < 0.998) {\n"
    "        vec4 h = texture(u_hi, v_hi);\n"
    "        if (h.a > 0.99) col = h.rgb;\n"
    "    }\n"
    "    o = vec4(col, 1.0);\n"
    "}\n";

static GLuint link2(const char *vs_src, const char *fs_src, const char *what) {
    GLuint vs = compile(GL_VERTEX_SHADER, "\n", vs_src), fs = compile(GL_FRAGMENT_SHADER, "\n", fs_src);
    GLuint pr = 0;
    if (vs && fs) {
        pr = glCreateProgram();
        glAttachShader(pr, vs);
        glAttachShader(pr, fs);
        glLinkProgram(pr);
        GLint lk = 0;
        glGetProgramiv(pr, GL_LINK_STATUS, &lk);
        if (!lk) {
            pc_warn("gpu3d-gl: %s shader link error", what);
            glDeleteProgram(pr);
            pr = 0;
        }
    }
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return pr;
}

static void tex_params(GLuint t, GLint filt) {
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

/* (Re)sizes the render targets for s_k. Context must be current. */
static bool resize_targets(void) {
    glBindTexture(GL_TEXTURE_2D, s_tex_col);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, FB_W, FB_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindTexture(GL_TEXTURE_2D, s_tex_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, FB_W, FB_H, 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, NULL);
    glBindTexture(GL_TEXTURE_2D, s_tex_dep);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, FB_W, FB_H, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
    glBindRenderbuffer(GL_RENDERBUFFER, s_rb2);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, FB_W, FB_H);
    glBindFramebuffer(GL_FRAMEBUFFER, s_fbo2);
    if (s_k == 1) {
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_rb2);
        if (s_hi[0]) glDeleteTextures(2, s_hi);
        s_hi[0] = s_hi[1] = 0;
        return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    glGenTextures(2, s_hi);
    for (int i = 0; i < 2; i++) {
        tex_params(s_hi[i], GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, FB_W, FB_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    }
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_hi[0], 0);
    bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (s_lo_rb == 0) {
        glGenRenderbuffers(1, &s_lo_rb);
        glGenFramebuffers(1, &s_fbo3);
        glBindRenderbuffer(GL_RENDERBUFFER, s_lo_rb);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, LO_W, LO_H);
        glBindFramebuffer(GL_FRAMEBUFFER, s_fbo3);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_lo_rb);
        ok = ok && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    return ok;
}

bool pc_gl3d_set_hires(bool on) {
    const int k = on ? 2 : 1;
    if (!s_ok) return false;
    if (k == s_k) return on;
    if (on && !s_share) return false;
    SDL_GLContext prev = SDL_GL_GetCurrentContext();
    if (prev != s_ctx && SDL_GL_MakeCurrent(s_win, s_ctx) != 0) return false;
    const int old = s_k;
    s_k = k;
    bool ok = resize_targets();
    if (ok && on) {
        if (!s_down) s_down = link2(k_post_vs, k_down_fs, "down");
        if (!s_comp) s_comp = link2(k_comp_vs, k_comp_fs, "compose");
        ok = s_down && s_comp;
        if (ok) {
            s_down_u = glGetUniformLocation(s_down, "u_t");
            static const char *const nm[5] = { "u_scr", "u_hi", "u_mode", "u_dst", "" };
            for (int i = 0; i < 4; i++) s_comp_u[i] = glGetUniformLocation(s_comp, nm[i]);
        }
        if (ok && !s_scr_tex) {
            glGenTextures(1, &s_scr_tex);
            tex_params(s_scr_tex, GL_LINEAR);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, LO_W, LO_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            glGenFramebuffers(1, &s_fbo_comp);
        }
    }
    if (!ok) {
        pc_warn("gpu3d-gl: high-resolution targets failed, staying at native size");
        s_k = old;
        resize_targets();
    }
    s_pbo_frame[0] = s_pbo_frame[1] = 0;
    s_hi_have = false;
    s_hi_cur = 0;
    s_col_is_hi = true;   /* force the s_fbo colour attachment to be re-bound */
    if (glGetError() != 0) pc_warn("gpu3d-gl: GL error while resizing");
    if (prev != NULL && prev != s_ctx) SDL_GL_MakeCurrent(s_win, prev);
    pc_log("gpu3d-gl: internal resolution %dx%d", FB_W, FB_H);
    return s_k > 1;
}

bool pc_gl3d_hires_on(void) { return s_ok && s_k > 1; }
bool pc_gl3d_msaa_broken(void) { return s_msaa_broken; }
bool pc_gl3d_hires_can(void) { return s_ok && s_share; }

/* Makes the 3D context the current one (the presenter adopts it so 3D + composition + presentation never switch). */
bool pc_gl3d_make_current(void) {
    if (!s_ok || s_ctx == NULL) return false;
    return SDL_GL_GetCurrentContext() == s_ctx || SDL_GL_MakeCurrent(s_win, s_ctx) == 0;
}

/* Same composition, drawn straight into the default framebuffer at (x, y, w, h) of a window dh pixels high
 * (y from the top). The 3D context must be current (it is, when the presenter adopted it). */
bool pc_gl3d_hires_compose_fb(const uint32_t *scr, int x, int y, int w, int h, int dh, int mode) {
    if (!s_ok || s_k < 2 || !s_hi_have || s_comp == 0) return false;
    if (SDL_GL_GetCurrentContext() != s_ctx && SDL_GL_MakeCurrent(s_win, s_ctx) != 0) return false;
    const int gy = dh - y - h;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(x, gy, w, h);
    glUseProgram(s_comp);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_scr_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, LO_W, LO_H, GL_RGBA, GL_UNSIGNED_BYTE, scr);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, s_hi[s_hi_samp]);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(s_comp_u[0], 0);
    glUniform1i(s_comp_u[1], 1);
    glUniform4i(s_comp_u[2], mode, 1, x, gy);
    glUniform2f(s_comp_u[3], (float)w, (float)h);
    glBindVertexArray(s_vao_empty);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    return true;
}

/* Composes native 2D `scr` (256x192 RGBA, alpha 0xFE = the pixel is a plain 3D pixel) and the high-res 3D image
 * into the SDL render-target texture `sdl_tex` (dw x dh). Called with the renderer's context current. */
bool pc_gl3d_hires_compose(const uint32_t *scr, void *sdl_tex, int serial, int dw, int dh, int mode) {
    static void *c_tex;
    static int c_serial = -1;
    static GLuint c_id;
    if (!s_ok || s_k < 2 || !s_hi_have || s_comp == 0) return false;
    SDL_GLContext prev = SDL_GL_GetCurrentContext();
    if (prev == NULL) return false;
    if (c_tex != sdl_tex || c_serial != serial) {
        int tw, th;
        GLint b = 0;
        c_tex = NULL;
        if (SDL_GL_BindTexture((SDL_Texture *)sdl_tex, NULL, NULL) != 0) return false;
        (void)tw; (void)th;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &b);
        SDL_GL_UnbindTexture((SDL_Texture *)sdl_tex);
        if (b == 0) return false;
        c_tex = sdl_tex; c_serial = serial; c_id = (GLuint)b;
    }
    if (SDL_GL_MakeCurrent(s_win, s_ctx) != 0) return false;
    bool ok;
    glBindFramebuffer(GL_FRAMEBUFFER, s_fbo_comp);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, c_id, 0);
    ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (ok) {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glViewport(0, 0, dw, dh);
        glUseProgram(s_comp);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_scr_tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, LO_W, LO_H, GL_RGBA, GL_UNSIGNED_BYTE, scr);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, s_hi[s_hi_samp]);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(s_comp_u[0], 0);
        glUniform1i(s_comp_u[1], 1);
        glUniform4i(s_comp_u[2], mode, 0, 0, 0);
        glUniform2f(s_comp_u[3], (float)dw, (float)dh);
        glBindVertexArray(s_vao_empty);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        ok = glGetError() == 0;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glFlush();
    SDL_GL_MakeCurrent(s_win, prev);
    return ok;
}
