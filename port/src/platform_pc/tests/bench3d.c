/*
 * bench3d.c - synthetic field-like 3D scene for timing / hashing the software
 * rasteriser (gpu3d_pc.c). Not part of the game.
 * Usage: phg_bench3d [frames] [disp3dcnt-hex]   (PHG_THREADS selects the pool size)
 * Prints ms per pc_gpu3d_render() and an FNV hash of the colour+alpha image.
 */
#include "nitro_pc.h"
#include "vram_pc.h"
#include "gpu3d_pc.h"
#include "platform_pc.h"
#include "gpu3d_gl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "global.h"
#include "filesystem.h"
#include "heap.h"

void GF_AssertFail(void) {}
BOOL CommState_Exists(void) { return FALSE; }
void PrintErrorMessageAndReset(void) {}

static u32 s_rng = 12345;
static u32 rnd(void) { s_rng = s_rng * 1664525u + 1013904223u; return s_rng >> 8; }

#define G(a, v) pc_g3_write((a), (v))

static void vtx(float x, float y, float z, u16 col, float s, float t) {
    G(0x04000480, col);
    G(0x04000488, (u16)(int)(s * 16) | ((u32)(u16)(int)(t * 16) << 16));
    G(0x0400048C, (u16)(s16)(int)(x * 4096) | ((u32)(u16)(s16)(int)(y * 4096) << 16));
    G(0x0400048C, (u16)(s16)(int)(z * 4096));
}

static void quad(u32 attr, u32 tex, u32 pltt, float x0, float y0, float z0, float x1, float y1, float z1, float x2, float y2, float z2,
                 float x3, float y3, float z3, u16 col, float ts) {
    G(0x040004A4, attr);
    G(0x040004A8, tex);
    G(0x040004AC, pltt);
    G(0x04000500, 1);
    vtx(x0, y0, z0, col, 0, 0);
    vtx(x1, y1, z1, col, ts, 0);
    vtx(x2, y2, z2, col, ts, ts);
    vtx(x3, y3, z3, col, 0, ts);
    G(0x04000504, 0);
}

static void tm(u32 fmt, u32 off, u32 sz, BOOL rep, BOOL c0) {
    (void)fmt; (void)off; (void)sz; (void)rep; (void)c0;
}

static u32 texp(u32 fmt, u32 off, u32 size_code, int rep, int c0) {
    return (off >> 3) | (rep ? 3u << 16 : 0) | (size_code << 20) | (size_code << 23) | (fmt << 26) | (c0 ? 1u << 29 : 0);
}

int main(int argc, char **argv) {
    int frames = argc > 1 ? atoi(argv[1]) : 100;
    u32 dcnt = argc > 2 ? (u32)strtoul(argv[2], NULL, 16) : 0x0009;
    (void)tm;
    bool gw = false;
    if (getenv("PHG_GPU3D") != NULL && atoi(getenv("PHG_GPU3D")) != 0) {   /* GLES 3 back end: compare with software */
        gw = pc_gl3d_init_test_window();
        if (!gw) {
            fprintf(stderr, "bench3d: GL back end unavailable\n");
            return 3;
        }
    }
    if (!pc_os_init() || !pc_nitro_init(getenv("PHG_BENCH_DATA"), PHG_DEFAULT_LANG, "bench_save.bin")) return 2;
    /* texture slot 0 = bank A, texture palette = bank E */
    *(vu8 *)0x04000240 = 0x80; *(vu8 *)0x04000244 = 0x80; pc_vram_sync();
    u8 *ta = (u8 *)0x06800000; u16 *pe = (u16 *)0x06880000;
    for (int i = 0; i < 0x20000; i++) ta[i] = (u8)(rnd() >> 3);
    for (int i = 0; i < 0x8000; i++) pe[i] = (u16)(rnd() & 0x7FFF);
    *(vu8 *)0x04000240 = 0x83; *(vu8 *)0x04000244 = 0x83; pc_vram_sync();

    *(vu16 *)0x04000060 = (u16)dcnt;
    *(vu32 *)0x04000350 = 0x1F000000 | ((getenv("BENCH_CLEAR_ALPHA") ? (u32)atoi(getenv("BENCH_CLEAR_ALPHA")) : 15u) << 16) | 0x7FFF; /* clear: alpha (default 15), id 31 */
    *(vu16 *)0x04000354 = 0x7FFF;
    for (int i = 0; i < 8; i++) ((vu16 *)0x04000330)[i] = (u16)(0x0020 * (i + 1) | (31 - i * 4));   /* EDGE_COLOR */
    *(vu16 *)0x04000340 = 0;
    for (int i = 0; i < 32; i++) ((vu16 *)0x04000380)[i] = (u16)(i * 0x421);
    /* projection: x'=x, y'=1.33y, z' = a z + b, w = z (near .5, far 8) */
    G(0x04000440, 0); G(0x04000454, 0);
    {
        s32 m[16] = {0};
        m[0] = 4096; m[5] = 5461; m[10] = (s32)(8.5f / 7.5f * 4096); m[11] = 4096; m[14] = (s32)(-8.0f / 7.5f * 4096);
        for (int i = 0; i < 16; i++) G(0x04000458, (u32)m[i]);
    }
    G(0x04000440, 2); G(0x04000454, 0);
    const u32 base = 0xC0 | (31u << 16) | (getenv("BENCH_FOG") ? 0x8000u : 0);
    if (getenv("BENCH_FOG")) {   /* fog: blue, density ramps with depth */
        *(vu32 *)0x04000358 = 0x7C00;
        *(vu16 *)0x0400035C = 0;
        for (int i = 0; i < 32; i++) ((vu8 *)0x04000360)[i] = (u8)(i * 4);
    }
    /* sky (far) */
    quad(base | (1u << 24), texp(7, 0x10000, 3, 1, 0), 0, -9, -9, 7.9f, 9, -9, 7.9f, 9, 9, 7.9f, -9, 9, 7.9f, 0x7FFF, 64);
    /* ground */
    for (int j = 0; j < 14; j++) {
        for (int i = -26; i < 26; i++) {
            float z0 = 0.6f + j * j * 0.04f + j * 0.12f, z1 = 0.6f + (j + 1) * (j + 1) * 0.04f + (j + 1) * 0.12f;
            float x0 = i * 0.25f, x1 = x0 + 0.25f;
            u32 f = (i + j) % 3 == 0 ? 4 : (i + j) % 3 == 1 ? 3 : 2;
            quad(base | (2u << 24), texp(f, (f - 2) * 0x4000, 3, 1, 0), (f - 2) * 16, x0, -0.4f, z0, x1, -0.4f, z0, x1, -0.4f, z1, x0, -0.4f, z1,
                 (u16)(0x4210 + ((i & 3) << 6)), 64);
        }
    }
    /* trees / houses: upright quads, cut-out and translucent-texture */
    for (int k = 0; k < 70; k++) {
        float z = 0.8f + (rnd() % 600) / 100.0f + k * 0.0123f, x = ((int)(rnd() % 400) - 200) / 100.0f * z * 0.5f;
        float w = 0.25f + (rnd() % 30) / 100.0f, h = 0.5f + (rnd() % 60) / 100.0f;
        int fm = k % 3 == 0 ? 1 : 4;
        quad(base | ((3u + k % 20) << 24), texp(fm, fm == 1 ? 0xC000 : 0, 3, 0, fm == 4), 0, x - w, -0.4f, z, x + w, -0.4f, z, x + w, -0.4f + h, z,
             x - w, -0.4f + h, z, 0x7FFF, 64);
    }
    /* big translucent overlays (shadows / water) */
    for (int k = 0; k < 10; k++) {
        u32 al = 8 + k;
        quad(0xC0 | (al << 16) | ((40u + k) << 24), 0, 0, -0.5f + k * 0.1f, -0.4f, 0.8f, 0.5f + k * 0.1f, -0.4f, 0.8f, 0.5f + k * 0.1f, -0.4f, 3.0f,
             -0.5f + k * 0.1f, -0.4f, 3.0f, 0x03E0, 0);
    }
    if (argc > 3 && atoi(argv[3]) != 0) {
        /* feature grid (arg 3): every texture format x polygon mode x alpha x repeat/flip, in front of the scene */
        static const int fm[8] = { 1, 2, 3, 4, 5, 6, 7, 4 };
        for (int row = 0; row < 6; row++) {
            for (int col = 0; col < 10; col++) {
                int n = row * 10 + col, f = fm[col % 8];
                u32 mode = (u32)(row % 3), alpha = (row / 3) ? 16 : 31;
                u32 attr = 0xC0 | (mode << 4) | (alpha << 16) | ((u32)(1 + n) << 24);
                int wrap = (col >> 1) % 3;   /* 0 clamp, 1 repeat, 2 repeat+flip */
                u32 tp = (u32)(((0x4000 + (n % 4) * 0x1000) >> 3) | (wrap ? (1u << 16) | (1u << 17) : 0) | (wrap == 2 ? (3u << 18) : 0) |
                               (3u << 20) | (3u << 23) | ((u32)f << 26) | ((col % 3 == 0) ? 1u << 29 : 0));
                float x = -0.65f + col * 0.145f, y = -0.45f + row * 0.15f, z = 0.7f, d = 0.13f;
                quad(attr, tp, (u32)(n % 8) * 8, x, y, z, x + d, y, z, x + d, y + d, z, x, y + d, z, (u16)(0x7FFF - n * 0x0222), 112);
            }
        }
    }
    G(0x04000540, 0);
    pc_g3_flush();
    static u16 sw_c[192][256], gl_c[192][256];
    static u8 sw_a[192][256], gl_a[192][256];
    for (int pass = 0; pass < (gw ? 2 : 1); pass++) {
        if (gw) pc_gl3d_enable(pass == 1);
        pc_gpu3d_render();   /* warm up */
        u64 t0 = pc_os_ms();
        for (int f = 0; f < frames; f++) pc_gpu3d_render();
        u64 t1 = pc_os_ms();
        u64 h = 1469598103934665603ull;
        for (int y = 0; y < 192; y++) {
            const u16 *c = pc_gpu3d_line_color(y);
            const u8 *a = pc_gpu3d_line_alpha(y);
            memcpy(pass ? gl_c[y] : sw_c[y], c, sizeof sw_c[y]);
            memcpy(pass ? gl_a[y] : sw_a[y], a, sizeof sw_a[y]);
            for (int x = 0; x < 256; x++) {
                h = (h ^ c[x]) * 1099511628211ull;
                h = (h ^ a[x]) * 1099511628211ull;
            }
        }
        printf("bench3d%s: %.3f ms/frame  hash %016llx\n", gw ? (pass ? " [gpu]" : " [sw]") : "", (double)(t1 - t0) / frames,
               (unsigned long long)h);
    }
    if (gw) {
        double sum = 0;
        long diff = 0, big = 0, adiff = 0;
        static u32 img[3][192 * 256];
        for (int y = 0; y < 192; y++) {
            for (int x = 0; x < 256; x++) {
                int a = sw_c[y][x], b = gl_c[y][x];
                if (sw_a[y][x] == 0 && gl_a[y][x] == 0) a = b = 0;   /* colour of an empty pixel is not used */
                int d = abs((a & 31) - (b & 31)) + abs(((a >> 5) & 31) - ((b >> 5) & 31)) + abs(((a >> 10) & 31) - ((b >> 10) & 31));
                sum += d / 3.0;
                if (d) diff++;
                if (d > 6) big++;
                if (sw_a[y][x] != gl_a[y][x]) adiff++;
                for (int k = 0; k < 2; k++) {
                    int c = k ? b : a;
                    img[k][y * 256 + x] = 0xFF000000u | ((c & 31) << 3) | (((c >> 5) & 31) << 11) | (((c >> 10) & 31) << 19);
                }
                int dd = d * 12 > 255 ? 255 : d * 12;
                img[2][y * 256 + x] = 0xFF000000u | dd | (dd << 8) | (dd << 16);
            }
        }
        printf("compare: mean abs diff %.4f levels (0..31), pixels differing %.2f%%, differing by >2 levels/channel avg %.2f%%, alpha mismatch %.2f%%\n",
               sum / (192 * 256), diff * 100.0 / (192 * 256), big * 100.0 / (192 * 256), adiff * 100.0 / (192 * 256));
        if (argc > 3 && atoi(argv[3]) != 0) {   /* per-cell stats of the feature grid: mean level diff / alpha mismatches */
            for (int row = 5; row >= 0; row--) {
                for (int col = 0; col < 10; col++) {
                    float x = -0.65f + col * 0.145f, y = -0.45f + row * 0.15f, z = 0.7f, d = 0.13f;
                    int x0 = (int)((x / z + 1) * 128) + 1, x1 = (int)(((x + d) / z + 1) * 128) - 1;
                    int y1 = 192 - (int)((1.3333f * y / z + 1) * 96) - 1, y0 = 192 - (int)((1.3333f * (y + d) / z + 1) * 96) + 1;
                    double cs = 0; int am = 0, cnt = 0;
                    for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) {
                        if (xx < 0 || yy < 0 || xx > 255 || yy > 191) continue;
                        int a = sw_c[yy][xx], b = gl_c[yy][xx];
                        cs += (abs((a & 31) - (b & 31)) + abs(((a >> 5) & 31) - ((b >> 5) & 31)) + abs(((a >> 10) & 31) - ((b >> 10) & 31))) / 3.0;
                        am += sw_a[yy][xx] != gl_a[yy][xx]; cnt++;
                    }
                    printf("%5.2f/%-3d", cnt ? cs / cnt : 0, am);
                }
                printf("\n");
            }
        }
        if (getenv("BENCH_ROW")) {
            int yy = atoi(getenv("BENCH_ROW")), x0 = getenv("BENCH_X") ? atoi(getenv("BENCH_X")) : 0;
            for (int xx = x0; xx < x0 + 24; xx++) printf("x%d sw %04x/%d gl %04x/%d\n", xx, sw_c[yy][xx], sw_a[yy][xx], gl_c[yy][xx], gl_a[yy][xx]);
        }
        if (getenv("BENCH_ROW")) {
            int yy = atoi(getenv("BENCH_ROW")), x0 = getenv("BENCH_X") ? atoi(getenv("BENCH_X")) : 0;
            for (int xx = x0; xx < x0 + 24; xx++) printf("x%d sw %04x/%d gl %04x/%d\n", xx, sw_c[yy][xx], sw_a[yy][xx], gl_c[yy][xx], gl_a[yy][xx]);
        }
        if (getenv("BENCH_VERBOSE")) {
            int shown = 0;
            for (int yy = 0; yy < 192 && shown < 12; yy++) for (int xx = 0; xx < 256 && shown < 12; xx++)
                if (sw_a[yy][xx] != gl_a[yy][xx]) { printf("alpha mismatch (%d,%d): sw %d col %04x  gl %d col %04x\n", xx, yy, sw_a[yy][xx], sw_c[yy][xx], gl_a[yy][xx], gl_c[yy][xx]); shown++; }
        }
        pc_write_png("bench_sw.png", img[0], 256, 192);
        pc_write_png("bench_gl.png", img[1], 256, 192);
        pc_write_png("bench_diff.png", img[2], 256, 192);
        pc_gl3d_shutdown();
    }
    return 0;
}
