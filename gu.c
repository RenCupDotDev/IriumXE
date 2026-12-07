/* GU renderer: 2D drawing on the PSP GPU with double buffering. */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <string.h>
#include "gu.h"
#include "font_atlas.h"

#define BUF_W 512
#define SCR_W 480
#define SCR_H 272
#define SEGS  24

static unsigned int __attribute__((aligned(64))) gu_list[262144];

/* cos/sin of 0..360 degrees in SEGS steps, precomputed (no libm needed). */
static const float COS_T[SEGS + 1] = { 1.000000f, 0.965926f, 0.866025f, 0.707107f, 0.500000f, 0.258819f, 0.000000f, -0.258819f, -0.500000f, -0.707107f, -0.866025f, -0.965926f, -1.000000f, -0.965926f, -0.866025f, -0.707107f, -0.500000f, -0.258819f, -0.000000f, 0.258819f, 0.500000f, 0.707107f, 0.866025f, 0.965926f, 1.000000f };
static const float SIN_T[SEGS + 1] = { 0.000000f, 0.258819f, 0.500000f, 0.707107f, 0.866025f, 0.965926f, 1.000000f, 0.965926f, 0.866025f, 0.707107f, 0.500000f, 0.258819f, 0.000000f, -0.258819f, -0.500000f, -0.707107f, -0.866025f, -0.965926f, -1.000000f, -0.965926f, -0.866025f, -0.707107f, -0.500000f, -0.258819f, -0.000000f };

typedef struct { uint32_t c; float x, y, z; } cvert_t;
typedef struct { float u, v; uint32_t c; float x, y, z; } tvert_t;

#define CVTYPE (GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D)
#define TVTYPE (GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D)

static void cv(cvert_t *v, uint32_t c, float x, float y)
{
    v->c = c; v->x = x; v->y = y; v->z = 0.0f;
}

static void tv(tvert_t *v, float u, float t, uint32_t c, float x, float y)
{
    v->u = u; v->v = t; v->c = c; v->x = x; v->y = y; v->z = 0.0f;
}

/* The GPU reads RAM directly, so the atlas is copied into an aligned RAM
 * buffer and the CPU cache is flushed before it is used. */
static uint32_t atlas_ram[FONT_W * FONT_H] __attribute__((aligned(64)));

static void atlas_upload(void)
{
    memcpy(atlas_ram, font_atlas_data, sizeof(atlas_ram));
    sceKernelDcacheWritebackInvalidateAll();
}

/* Full texture and blend state, set every frame so nothing is lost. */
static void tex_state(void)
{
    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
}

void rnd_init(void)
{
    atlas_upload();

    sceGuInit();
    sceGuStart(GU_DIRECT, gu_list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUF_W);
    sceGuDispBuffer(SCR_W, SCR_H, (void *)0x88000, BUF_W);
    sceGuDepthBuffer((void *)0x110000, BUF_W);
    sceGuOffset(2048 - (SCR_W / 2), 2048 - (SCR_H / 2));
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuShadeModel(GU_SMOOTH);
    tex_state();
    sceGuFinish();
    sceGuSync(0, 0);

    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void rnd_begin(uint32_t clear_colour)
{
    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(clear_colour);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    tex_state();
}

void rnd_end(void)
{
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

void rnd_rect(int x, int y, int w, int h, uint32_t c)
{
    cvert_t *v = sceGuGetMemory(6 * sizeof(cvert_t));
    float x0 = (float)x, y0 = (float)y;
    float x1 = (float)(x + w), y1 = (float)(y + h);

    cv(&v[0], c, x0, y0);
    cv(&v[1], c, x1, y0);
    cv(&v[2], c, x0, y1);
    cv(&v[3], c, x1, y0);
    cv(&v[4], c, x1, y1);
    cv(&v[5], c, x0, y1);

    sceGuDisable(GU_TEXTURE_2D);
    sceGuDrawArray(GU_TRIANGLES, CVTYPE, 6, NULL, v);
}

static void fan(float cx, float cy, float r, uint32_t c)
{
    cvert_t *v = sceGuGetMemory(SEGS * 3 * sizeof(cvert_t));
    int k;

    for (k = 0; k < SEGS; k++) {
        cv(&v[k * 3 + 0], c, cx, cy);
        cv(&v[k * 3 + 1], c, cx + r * COS_T[k], cy + r * SIN_T[k]);
        cv(&v[k * 3 + 2], c, cx + r * COS_T[k + 1], cy + r * SIN_T[k + 1]);
    }

    sceGuDisable(GU_TEXTURE_2D);
    sceGuDrawArray(GU_TRIANGLES, CVTYPE, SEGS * 3, NULL, v);
}

/* Rounded rectangle = centre bars + four corner discs (same colour, so overlap is fine). */
void rnd_round_rect(int x, int y, int w, int h, int r, uint32_t c)
{
    rnd_rect(x + r, y, w - 2 * r, h, c);
    rnd_rect(x, y + r, w, h - 2 * r, c);
    fan((float)(x + r),     (float)(y + r),     (float)r, c);
    fan((float)(x + w - r), (float)(y + r),     (float)r, c);
    fan((float)(x + r),     (float)(y + h - r), (float)r, c);
    fan((float)(x + w - r), (float)(y + h - r), (float)r, c);
}

/* Text as coloured rectangles: each run of lit pixels in the 8x8 font
 * becomes one rectangle. Uses the same path as the working shapes. */
static int glyph_on(unsigned int code, int col, int row)
{
    unsigned int cx = (code % 16) * 8, cy = (code / 16) * 8;
    return font_atlas_data[(cy + row) * FONT_W + cx + col] == 0xFFFFFFFFu;
}

void rnd_text_scaled(int x, int y, const char *s, int scale, uint32_t c)
{
    int n = (int)strlen(s), i, row, col, runs = 0;
    cvert_t *v;
    int k = 0;

    if (n == 0)
        return;

    /* Pass 1: count runs. */
    for (i = 0; i < n; i++) {
        unsigned int code = (unsigned char)s[i] & 0x7F;
        if (code < 32) code = ' ';
        for (row = 0; row < 8; row++)
            for (col = 0; col < 8; col++)
                if (glyph_on(code, col, row) && (col == 0 || !glyph_on(code, col - 1, row)))
                    runs++;
    }
    if (runs == 0)
        return;

    v = sceGuGetMemory(runs * 6 * sizeof(cvert_t));
    if (!v)
        return;

    /* Pass 2: emit one quad per run. */
    for (i = 0; i < n; i++) {
        unsigned int code = (unsigned char)s[i] & 0x7F;
        int px = x + i * 8 * scale;
        if (code < 32) code = ' ';
        for (row = 0; row < 8; row++) {
            col = 0;
            while (col < 8) {
                int start = col;
                if (!glyph_on(code, col, row)) {
                    col++;
                    continue;
                }
                while (col < 8 && glyph_on(code, col, row))
                    col++;
                {
                    float x0 = (float)(px + start * scale), x1 = (float)(px + col * scale);
                    float y0 = (float)(y + row * scale), y1 = y0 + (float)scale;
                    cv(&v[k * 6 + 0], c, x0, y0);
                    cv(&v[k * 6 + 1], c, x1, y0);
                    cv(&v[k * 6 + 2], c, x0, y1);
                    cv(&v[k * 6 + 3], c, x1, y0);
                    cv(&v[k * 6 + 4], c, x1, y1);
                    cv(&v[k * 6 + 5], c, x0, y1);
                    k++;
                }
            }
        }
    }

    sceGuDisable(GU_TEXTURE_2D);
    sceGuDrawArray(GU_TRIANGLES, CVTYPE, k * 6, NULL, v);
}

void rnd_text(int x, int y, const char *s, uint32_t c)
{
    rnd_text_scaled(x, y, s, 1, c);
}
