/* SPDX-License-Identifier: MPL-2.0 */
/* Mystic Wolf: the pictures. Eight places under one sky that turns with the time of day, drawn in ten strips; the music moves them */
#include "eng.h"
#include "plat.h"
#include "fastmath.h"
#include "scene.h"
#include "art.h"
typedef struct { float r, g, b; } col_t;
typedef struct { uint8_t c[4][3]; uint8_t star; } day_t;
static const day_t DAYS[NTOD] = {
    {{{58, 52, 116}, {255, 164, 140}, {122, 88, 130}, {38, 28, 54}}, 70}, {{{62, 134, 214}, {255, 224, 186}, {118, 138, 170}, {38, 56, 60}}, 0},
    {{{24, 104, 216}, {150, 214, 246}, {94, 138, 164}, {36, 70, 48}}, 0}, {{{70, 100, 176}, {255, 194, 92}, {184, 116, 84}, {66, 40, 30}}, 0},
    {{{74, 28, 110}, {255, 104, 48}, {132, 44, 78}, {38, 14, 34}}, 40}, {{{18, 18, 64}, {164, 64, 132}, {60, 36, 92}, {18, 10, 32}}, 160},
    {{{3, 6, 26}, {22, 46, 96}, {18, 32, 66}, {5, 8, 18}}, 255}, {{{18, 2, 42}, {74, 14, 112}, {46, 14, 84}, {10, 3, 22}}, 255}};
enum { TOP, HOR, FAR, NEAR };
static uint16_t px[SW * SH] PLAT_POOL; static int Y0; static float t_, dt_, tod_ = 6, trip_, jolt, beat_, lvl; static col_t C[4]; static float star_; static uint32_t ms_, frame_; static int title_; static float flash_, portal_, melt_;
static int pix, tint; static col_t fg_, bg_;
/* pixels with colours: beside the greys, every dot knows its ink. 0 the place's own light; 1 flame 2 ember 3 moon 4 pine 5 water 6 hide; 8..15 the animals' rainbow; 16..18 northern lights */
static uint8_t tg[SH / 2][SW / 2] PLAT_POOL; static uint16_t IK[24]; static int ink_, rb_ = -1;
#define TG(yy, xx, t) (tg[((yy) - Y0) >> 1][(xx) >> 1] = (uint8_t)(t))
static uint8_t hg[3][SW + 8]; static int hplace = -1; static uint8_t pa[60][60] PLAT_POOL, pr[60][60] PLAT_POOL;
static float ST_[257]; static inline float si(float p) { p -= fm_floorf(p); return ST_[(int)(p * 256.0f)]; }      /* p in turns */
static uint32_t rs = 77; static uint32_t rn(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs >> 4; }
static inline uint16_t pk(int r, int g, int b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
static inline int ci(float v) { return v < 0 ? 0 : v > 255 ? 255 : (int)v; }
static inline uint16_t pc(col_t c) { return pk(ci(c.r), ci(c.g), ci(c.b)); }
static inline col_t mixc(col_t a, col_t b, float k) { return (col_t){a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k}; }
static inline col_t mulc(col_t a, float k) { return (col_t){a.r * k, a.g * k, a.b * k}; }
static col_t hue(float h, float s, float v) { col_t c; float a = si(h), b = si(h + .3333f), d = si(h + .6667f); c.r = v * (1 - s + s * (.5f + .5f * a)); c.g = v * (1 - s + s * (.5f + .5f * b)); c.b = v * (1 - s + s * (.5f + .5f * d)); return c; }
static col_t spin(col_t c, float k) { float a = k, w = .3333f * (1 - si(a + .25f)), s = .57735f * si(a), co = si(a + .25f); return (col_t){c.r * (co + w) + c.g * (w - s) + c.b * (w + s), c.r * (w + s) + c.g * (co + w) + c.b * (w - s), c.r * (w - s) + c.g * (w + s) + c.b * (co + w)}; }      /* a colour turned round the wheel, k in turns */
static inline void add(uint16_t *p, int r, int g, int b) { uint32_t v = *p, R = (v >> 11) + (uint32_t)(r >> 3), G = (v >> 5 & 63) + (uint32_t)(g >> 2), B = (v & 31) + (uint32_t)(b >> 3); if (R > 31) R = 31; if (G > 63) G = 63; if (B > 31) B = 31; *p = (uint16_t)(R << 11 | G << 5 | B); }
static inline void mix(uint16_t *p, uint16_t c, uint32_t a) { uint32_t v = *p, i = 16 - a, r = ((v >> 11) * i + (c >> 11) * a) >> 4, g = ((v >> 5 & 63) * i + (c >> 5 & 63) * a) >> 4, b = ((v & 31) * i + (c & 31) * a) >> 4; *p = (uint16_t)(r << 11 | g << 5 | b); }      /* a: 0..16 */
static void glow(int cx, int cy, int r, col_t c, float k)
{
    int x, y, y0 = cy - r, y1 = cy + r, x0 = cx - r, x1 = cx + r, r2 = r * r, R, G, B; if (r < 1 || k <= .01f) return; R = ci(c.r * k); G = ci(c.g * k); B = ci(c.b * k); if (y0 < Y0) y0 = Y0; if (y1 > Y0 + SH - 1) y1 = Y0 + SH - 1; if (x0 < 0) x0 = 0; if (x1 > SW - 1) x1 = SW - 1;
    { int inv = 65536 / r2; for (y = y0; y <= y1; y++) { uint16_t *p = px + (y - Y0) * SW; for (x = x0; x <= x1; x++) { int d = (x - cx) * (x - cx) + (y - cy) * (y - cy); if (d < r2) { int m = 256 - (d * inv >> 8); m = m * m >> 8; add(p + x, R * m >> 8, G * m >> 8, B * m >> 8); if (ink_ && m > 70) TG(y, x, ink_); } } } }
}
static void disc(int cx, int cy, int r, uint16_t c)
{
    int y, x; for (y = cy - r; y <= cy + r; y++) if (y >= Y0 && y < Y0 + SH) { int w = (int)fm_sqrtf((float)(r * r - (y - cy) * (y - cy))); for (x = cx - w; x <= cx + w; x++) if (x >= 0 && x < SW) { px[(y - Y0) * SW + x] = c; TG(y, x, ink_); } }
}
static void ring(int cx, int cy, int r, int w, col_t c, float k)
{
    int x, y, o = r + w, i = r - w; int R = ci(c.r * k), G = ci(c.g * k), B = ci(c.b * k); if (i < 0) i = 0; if (R + G + B < 12) return;
    for (y = cy - o; y <= cy + o; y++) if (y >= Y0 && y < Y0 + SH) { int dy = (y - cy) * (y - cy), a = (int)fm_sqrtf((float)(o * o - dy)), b = dy < i * i ? (int)fm_sqrtf((float)(i * i - dy)) : 0; uint16_t *p = px + (y - Y0) * SW; for (x = b; x <= a; x++) { if (cx + x >= 0 && cx + x < SW) { add(p + cx + x, R, G, B); if (ink_) TG(y, cx + x, ink_); } if (x && cx - x >= 0 && cx - x < SW) { add(p + cx - x, R, G, B); if (ink_) TG(y, cx - x, ink_); } } }
}
/* an animal: x, y its left top; z: 256 is its own size; how: 0 painted, 1 light */
static void spr(int id, int x, int y, int z, int flip, uint16_t c, int a, int how)
{
    const spr_t *s = &SPR[id]; int w = s->w * z >> 8, h = s->h * z >> 8, i, j, st = 65536 / z, bw = (s->w + 1) >> 1; int R = (c >> 11) << 3, G = (c >> 5 & 63) << 2, B = (c & 31) << 3; if (y >= Y0 + SH || y + h <= Y0 || a < 1) return;
    int tn = tint && pix ? id == S_PINE ? 4 : ink_ : 0; if (tn == 4 && !how) c = pk(74, 74, 74);
    for (j = 0; j < h; j++) { int yy = y + j, sy; const uint8_t *d; uint16_t *p; if (yy < Y0 || yy >= Y0 + SH) continue; if (rb_ >= 0) { tn = 8 + ((rb_ + j * 5 / h) & 7); if (!how) { int q = 250 - 120 * j / h; c = pk(q, q, q); } } sy = j * st >> 8; if (sy >= s->h) sy = s->h - 1; d = s->d + sy * bw; p = px + (yy - Y0) * SW;
        for (i = 0; i < w; i++) { int xx = x + i, sx = i * st >> 8, v; if ((uint32_t)xx >= SW) continue; if (sx >= s->w) sx = s->w - 1; if (flip) sx = s->w - 1 - sx; v = d[sx >> 1]; v = sx & 1 ? v & 15 : v >> 4; if (!v) continue; if (!how || (rb_ >= 0 && v > 5)) TG(yy, xx, tn); v = (v * a + 7) / 15; if (how) add(p + xx, R * v >> 4, G * v >> 4, B * v >> 4); else if (v >= 16) p[xx] = c; else mix(p + xx, c, (uint32_t)v); } }
}
static void beast(int id, int x, int y, int z, int flip, uint16_t c)      /* an animal with a light edge, and its own piece of the rainbow */
{
    if (pix) { ink_ = 0; spr(id, x - 2, y, z, flip, 0xffff, 16, 0); spr(id, x + 2, y, z, flip, 0xffff, 16, 0); spr(id, x, y - 2, z, flip, 0xffff, 16, 0); c = 0; if (tint) rb_ = (z / 9 + id * 2 + (int)(t_ * .35f)) & 7; } spr(id, x, y, z, flip, c, 16, 0); rb_ = -1; }
static void line(float x0, float y0, float x1, float y1, float w, uint16_t c)      /* a thick line, by rows */
{
    int y, a = (int)(y0 < y1 ? y0 : y1), b = (int)(y0 < y1 ? y1 : y0) + 1; float dy = y1 - y0; if (fm_fabsf(dy) < 1) dy = 1; if (a < Y0) a = Y0; if (b > Y0 + SH) b = Y0 + SH;
    for (y = a; y < b; y++) { float k = fm_clampf(((float)y - y0) / dy, 0, 1), x = x0 + (x1 - x0) * k; int i = (int)(x - w * .5f), e = (int)(x + w * .5f); if (i < 0) i = 0; if (e > SW - 1) e = SW - 1; for (; i <= e; i++) { px[(y - Y0) * SW + i] = c; TG(y, i, ink_); } }
}

static void eagle_(int id, int x, int y, int z, int flip, uint16_t c) { spr(id, x, y, z, flip, c, 16, 0); }
/* ---- things */
static float day_k(void) { float d = tod_; return d < 4 ? 1 - .25f * fm_fabsf(d - 2) * .5f : d < 6 ? fm_maxf(0, 1 - (d - 3.4f) * .5f) : d > 7.3f ? (d - 7.3f) * .7f : 0; }
static void teepee(int cx, int by, int h, float lit, float hh)
{
    int y, x; float w = (float)h * .47f; col_t hide = mixc(mulc(mixc(C[HOR], (col_t){235, 205, 165}, .6f), .25f + .72f * day_k()), (col_t){255, 150, 52}, lit * .8f), dark = mulc(hide, .35f), red = mixc(mulc((col_t){196, 58, 40}, .35f + .6f * day_k()), (col_t){200, 40, 10}, lit * .7f), blue = mixc(mulc((col_t){40, 120, 150}, .35f + .6f * day_k()), (col_t){110, 40, 60}, lit * .6f); uint16_t pole = pc(mulc(C[NEAR], .6f));
    float tw = trip_ * .35f; if (tw > .02f) { hide = spin(hide, tw * si(t_ * .05f + hh)); red = spin(red, tw * si(t_ * .07f + hh)); }
    if (pix) { hide = (col_t){250, 250, 250}; red = dark = (col_t){0, 0, 0}; blue = (col_t){110, 110, 110}; pole = 0xffff; }
    if (by < Y0 || by - h * 5 / 4 > Y0 + SH) return;
    if (pix) {                                   /* pixels: a clean light cone, dark round the edge, a door, two bands */
        for (x = -1; x <= 1; x++) line((float)cx, (float)(by - h + 6), (float)(cx + x * h / 9), (float)by - (float)h * 1.2f, 2.4f, pole);
        for (y = by - h - 4; y < by; y++) if (y >= Y0 && y < Y0 + SH) {
            int yy = y - by + h, a = yy < 0 ? 0 : 2 + (int)(w * (float)yy / (float)h), o = a + 5, dr = yy > h * 58 / 100 ? (yy - h * 58 / 100) * 2 / 5 : -1, band = (yy >= h * 30 / 100 && yy < h * 30 / 100 + 2) || (yy >= h * 40 / 100 && yy < h * 40 / 100 + 2); uint16_t *p = px + (y - Y0) * SW, sh = pc((col_t){120, 120, 120});
            if (yy < 0) continue; if (tint) { for (x = -o; x <= o; x++) if ((uint32_t)(cx + x) < SW) { int door = dr >= 0 && x >= -dr && x <= dr; TG(y, cx + x, door ? 1 : band ? 2 : 6); p[cx + x] = x < -a || x > a ? 0 : door ? (lit > .25f ? sh : 0) : band ? 0xffff : x > a / 3 ? sh : 0xffff; } continue; }
            for (x = -o; x <= o; x++) if ((uint32_t)(cx + x) < SW) p[cx + x] = x < -a || x > a ? 0 : (dr >= 0 && x >= -dr && x <= dr) || band ? 0 : x > a / 3 ? sh : 0xffff;
        }
        return;
    }
    for (x = -2; x <= 2; x++) line((float)cx, (float)(by - h + 4), (float)cx + (float)x * (float)h * .055f, (float)by - (float)h * 1.17f, 1.3f, pole);
    for (y = by - h; y < by; y++) if (y >= Y0 && y < Y0 + SH) {
        float k = (float)(y - by + h) / (float)h, hw = 2 + w * k; int a = (int)hw, yy = y - by + h; uint16_t *p = px + (y - Y0) * SW, q[4]; q[0] = pc(mulc(hide, .72f + .28f * k)); q[1] = pc(red); q[2] = pc(blue); q[3] = pc(dark);
        for (x = -a; x <= a; x++) if ((uint32_t)(cx + x) < SW) {
            int i = 0, z = h / 9 + 1, m = (x + 4 * z * 8) % (2 * z); float kk = k; if (m >= z) m = 2 * z - m;
            if (k < .2f) i = 1; else if (k > .66f && k < .7f) i = 2; else if (k > .70f && yy - h * 70 / 100 < m) i = 1; else if (k > .92f) i = 2; else if (k > .3f && k < .56f) { int d = (x - (int)(hw * .5f)) * (x - (int)(hw * .5f)) + (yy - h * 43 / 100) * (yy - h * 43 / 100), r = h * h / 190; if (d < r) i = d < r / 3 ? 0 : 2; }
            if (k > .62f && fm_fabsf((float)x + hw * .18f) < (kk - .62f) * w * .42f) i = 3; p[cx + x] = q[i]; if (x < -a * 2 / 3 && !(i == 3)) mix(p + cx + x, 0, pix ? 8 : 3);
        }
    }
}
#define FW 30
#define FH 34
static uint8_t fi[FH][FW]; static uint16_t fp[37];
static void fire_step(void) { int x, y; int hot = 26 + (int)(10.0f * fm_minf(1, beat_ * 1.2f)); for (x = 4; x < FW - 4; x++) fi[FH - 1][x] = (uint8_t)(hot - (rn() & 3)); for (y = 0; y < FH - 1; y++) for (x = 0; x < FW; x++) { uint32_t r = rn(); int v = fi[y + 1][x] - (int)(r & 1) - ((r & 30) < 10 ? 1 : 0) - (x < 7 || x > FW - 8 ? 1 : 0), dx = x + (int)(r >> 6 & 3) - 1; if (dx > x + 1) dx = x; if (dx < 0) dx = 0; if (dx >= FW) dx = FW - 1; fi[y][dx] = (uint8_t)(v < 0 ? 0 : v); } }
static void fire(int cx, int by)
{
    int i, j; col_t f = {255, 120, 30}; if (trip_ > .3f) f = spin(f, (trip_ - .3f) * .6f * si(t_ * .06f)); glow(cx, by - 14, 74, f, .30f + .10f * si(t_ * 1.9f) + .35f * beat_);
    for (j = 0; j < FH * 2; j++) { int y = by - FH * 2 + j; if (y >= Y0 && y < Y0 + SH) for (i = 0; i < FW * 2; i++) { int v = fi[j >> 1][i >> 1], x = cx - FW + i; if (v > 3) TG(y, x, tint ? v > 21 ? 1 : 2 : 0); if (v > 3) px[(y - Y0) * SW + x] = pix ? (v > 13 ? 0xffff : 0) : fp[v > 36 ? 36 : v]; } }
    { uint16_t w = pc(mulc((col_t){110, 60, 34}, .6f)); line((float)cx - 22, (float)by - 1, (float)cx + 18, (float)by + 7, 9, w); line((float)cx + 22, (float)by - 1, (float)cx - 18, (float)by + 7, 9, pc((col_t){44, 22, 16})); }
}
static uint8_t sd[3][SW];                        /* 1: the side of a hill that lies in the shade */
static void hills(int l, col_t c, float shade)
{
    int x, y; if (pix && l) { for (y = 0; y < SH; y++) { int yy = Y0 + y; uint16_t *p = px + y * SW, a = pc(mulc((col_t){255, 255, 255}, .24f - .10f * (float)l)), b = 0; for (x = 0; x < SW; x++) { int d = yy - hg[l][x]; if (d >= 0) { p[x] = d < 2 ? 0xffff : d < 16 ? a : b; TG(yy, x, 0); } } } return; }
    for (y = 0; y < SH; y++) { int yy = Y0 + y; float k = (float)yy / 240.0f; uint16_t *p = px + y * SW, v, w; col_t d = mulc(c, 1.0f - shade * (k - .4f)), e; if (pix) d = mulc(d, 1.15f - .55f * fm_clampf((float)(yy - 120) / 80.0f, 0, 1)); if (trip_ > .25f) d = spin(d, (trip_ - .25f) * .5f * si((float)yy * .006f + t_ * .05f + (float)l * .2f)); e = mulc(d, pix ? .40f : .84f); v = pc(d); w = pc(e);
        for (x = 0; x < SW; x++) if (yy >= hg[l][x]) { p[x] = sd[l][x] ? w : v; TG(yy, x, 0); } }
}
static float nzr(float x, int s) { return .5f * si(x * .0043f + (float)s * .37f) + .28f * si(x * .0113f + (float)s * .71f) + .14f * si(x * .027f + (float)s * .13f) + .08f * si(x * .071f + (float)s * .57f); }
static void heights(int pl)
{
    int x, l; static const uint8_t B[NPLACE][3] = {{132, 160, 184}, {138, 170, 196}, {150, 166, 186}, {128, 156, 196}, {140, 176, 214}, {128, 150, 172}, {156, 172, 192}, {240, 240, 240}, {128, 166, 240}, {146, 172, 200}, {120, 150, 196}}; static const uint8_t A[NPLACE][3] = {{34, 12, 5}, {46, 18, 6}, {12, 10, 4}, {0, 0, 6}, {40, 22, 0}, {42, 16, 5}, {14, 10, 6}, {0, 0, 0}, {60, 14, 0}, {26, 20, 14}, {30, 12, 5}};
    for (l = 0; l < 3; l++) for (x = 0; x < SW; x++) {
        float v = nzr((float)x * (l == 0 ? 1.6f : 1.0f), pl * 3 + l), y; if (pl == 9) { float k = (float)x * (.006f + .002f * (float)l) + (float)l * .31f; k -= fm_floorf(k); v = 1 - 2 * (k < .68f ? k / .68f : (1 - k) / .32f); } else if (l == 0 && pl != 2 && pl != 6) { float k = si((float)x * .0123f + (float)pl * .19f); v = v * .45f - .75f * fm_fabsf(k) + .35f; }      /* peaks */
        y = (float)B[pl][l] + (float)A[pl][l] * v;
        if (pl == 3 && l < 2) { static const int16_t M[2][4][3] = {{{36, 24, 50}, {112, 17, 34}, {204, 30, 58}, {160, 9, 20}}, {{10, 26, 44}, {74, 13, 28}, {232, 34, 66}, {150, 20, 24}}}; int i; y = (float)B[pl][l] + 6 * v + (l ? 14 : 10); for (i = 0; i < 4; i++) { int d = x - M[l][i][0]; if (d < 0) d = -d; if (d < M[l][i][1]) { float e = (float)(M[l][i][1] - d), z = (float)B[pl][l] + 12 - fm_minf((float)M[l][i][2], 4 + e * 6.5f) + 1.5f * si((float)x * .09f); if (z < y) y = z; } } }
        if (pl == 4 && l == 2) { float k = (float)x; y = k < 60 ? 226 - k * .25f : k < 150 ? 211 - (k - 60) * .42f + 2 * si(k * .05f) : 173 + (k - 150) * (k < 172 ? 1.6f : .42f); if (k >= 172) y += 23; y = fm_minf(y, 238); }      /* the rock the wolf sits on */
        hg[l][x] = (uint8_t)fm_clampf(y, 0, 240);
    }
    for (l = 0; l < 3; l++) for (x = 0; x < SW; x++) { int a = x > 3 ? x - 4 : 0, b = x < SW - 4 ? x + 4 : SW - 1; sd[l][x] = hg[l][b] > hg[l][a] + (l ? 2 : 1); }
}
static void sky(void)
{
    static const uint8_t D[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}}; int x, y;
    for (y = 0; y < SH; y++) { int yy = Y0 + y; float k = fm_clampf((float)yy / 176.0f, 0, 1); col_t c = mixc(C[TOP], C[HOR], k * k * (1.6f - .6f * k)); uint16_t q[4], *p = px + y * SW; if (trip_ > .08f) c = spin(c, (trip_ - .08f) * (.35f * si((float)yy * .0045f - t_ * .045f) + .1f * si(t_ * .021f)));
        for (x = 0; x < 4; x++) { float d = (float)D[yy & 3][x] * .5f - 3.7f; q[x] = pk(ci(c.r + d), ci(c.g + d * .5f), ci(c.b + d)); } for (x = 0; x < SW; x += 4) { p[x] = q[0]; p[x + 1] = q[1]; p[x + 2] = q[2]; p[x + 3] = q[3]; } }
}
static void stars(void)
{
    int i; uint32_t h = 9781; if (star_ < .05f) return; for (i = 0; i < 110; i++) { int x, y, v; h = h * 1664525u + 1013904223u; x = (int)(h >> 20) % 240; y = (int)(h >> 8 & 1023) % 168; if (y < Y0 || y >= Y0 + SH) continue; v = (int)(star_ * (float)(90 + (h >> 5 & 127)) * (.62f + .38f * si(t_ * (.15f + (float)(i & 7) * .07f) + (float)i * .13f))); add(px + (y - Y0) * SW + x, v, v, v + 20); if ((i & 15) == 0) { int k; for (k = -2; k <= 2; k++) { if ((uint32_t)(x + k) < SW) add(px + (y - Y0) * SW + x + k, v / 2, v / 2, v / 2); if (y + k >= Y0 && y + k < Y0 + SH) add(px + (y + k - Y0) * SW + x, v / 2, v / 2, v / 2); } } }
}
static void sunmoon(int big)
{
    float d = tod_; if (d > 7.6f) d -= 8; if (d < 4.75f) { float k = (d + .35f) / 5.0f; int x = 16 + (int)(208 * k), y = 150 - (int)(112 * si(k * .5f)); col_t c = mixc((col_t){255, 246, 200}, (col_t){255, 120, 60}, fm_clampf(fm_fabsf(d - 2) * .55f - .25f, 0, 1)); glow(x, y, 58, c, .5f + .2f * beat_); ink_ = tint ? 3 : 0; disc(x, y, 13, pc(c)); ink_ = 0; }
    if (d > 4.6f) { float k = (tod_ - 4.4f) / 3.6f; int x = big ? 138 : 24 + (int)(190 * k), y = big ? 92 + (int)(80 * fm_maxf(0, 5.6f - tod_)) : 150 - (int)(104 * si(k * .5f)), r = big ? 50 : 15; col_t c = {238, 240, 226}, e; if (trip_ > .5f) c = spin(c, 0), c = mixc(c, hue(t_ * .03f, .8f, 255), (trip_ - .5f) * .9f); e = mulc(c, .84f); glow(x, y, r + 34, mixc(c, C[HOR], .5f), .34f + .3f * beat_); if (y + r >= Y0 && y - r < Y0 + SH) { ink_ = tint ? 3 : 0; disc(x, y, r, pc(c)); disc(x - r / 3, y - r / 4, r / 4, pc(e)); disc(x + r / 4, y + r / 3, r / 5, pc(e)); disc(x + r / 3, y - r / 3, r / 7, pc(e)); disc(x - r / 6, y + r / 2, r / 8, pc(e)); ink_ = 0; } }
}
static void aurora(float k)
{
    int x, n; if (k < .04f || Y0 > 168) return; k *= .75f + .5f * lvl; if (pix) k *= 2.2f;
    for (n = 0; n < 3; n++) { float u = t_ * (.031f + .009f * (float)n) + (float)n * .37f; col_t lo = hue(.36f - .08f * (float)n + trip_ * .8f * si(t_ * .02f + (float)n * .2f), .85f, 255), hi = hue(.86f + .1f * (float)n + trip_ * si(t_ * .017f), .8f, 210);
        for (x = 0; x < SW; x += 2) { float fx = (float)x, b = 112 - 26 * (float)n + 22 * si(fx * .0034f + u) + 11 * si(fx * .0091f - u * 1.7f), hgt = 66 + 22 * si(fx * .0062f + u * 1.3f), ry = .5f + .28f * si(fx * .031f + 2 * u + .3f * si(fx * .004f + u)) + .22f * si(fx * .083f - u * 3), a = k * ry * (.65f + .35f * si(fx * .0029f - u * .8f + (float)n * .3f)); int y, y0 = (int)(b - hgt), y1 = (int)b + 7; if (a < .05f || y1 < Y0 || y0 >= Y0 + SH) continue; if (y0 < Y0) y0 = Y0; if (y1 > Y0 + SH) y1 = Y0 + SH;
            for (y = y0; y < y1; y++) { float v = (b - (float)y) / hgt, m; if (v < 0) m = 1 + v * hgt / 7.0f; else m = (1 - v) * (1 - v); m *= a; { col_t c = mixc(lo, hi, fm_clampf(v * 1.3f, 0, 1)); int R = (int)(c.r * m), G = (int)(c.g * m), B = (int)(c.b * m); uint16_t *p = px + (y - Y0) * SW + x; add(p, R, G, B); add(p + 1, R, G, B); if (tint && m > .10f && tg[(y - Y0) >> 1][x >> 1] != 3) TG(y, x, 16 + (n + (v > .55f)) % 3); } } } }
}
static void cloud(float x, int y, int n, float k)
{
    int i; uint16_t c = pc(mixc(C[HOR], (col_t){255, 252, 240}, k)), d = pc(mixc(C[HOR], (col_t){255, 252, 240}, k * .45f)); if (y + 24 < Y0 || y - 42 > Y0 + SH) return; x -= fm_floorf(x / 380.0f) * 380.0f; x -= 80;
    for (i = 0; i < n; i++) disc((int)x + i * 15, y + 3, 11 + (i * 5 % 7), d); for (i = 0; i < n; i++) { int e = i < n - 1 - i ? i : n - 1 - i; disc((int)x + i * 15 - 3, y - 4 - e * 5, 9 + (i * 5 % 7) + e * 2, c); }
}
static void lake(int top, col_t deep)            /* the peaks again, upside down and rippling */
{
    int i, x; uint16_t q = pc(deep), h = pc(mulc(C[FAR], .72f)), l = pc(mixc(C[HOR], C[FAR], .7f)); for (i = 0; i < SH; i++) { int y = Y0 + i, m = 2 * top - y + (int)(3 * si((float)y * .09f + t_ * .3f)); uint16_t *p = px + i * SW; if (y < top) continue; for (x = 0; x < SW; x++) { int g = ST_[(x * 5 + y * 37 + (int)(t_ * 40)) & 255] * ST_[(x * 2 - y * 61 - (int)(t_ * 26)) & 255] > .62f, u = x + (int)(3 * ST_[(y * 19 + (int)(t_ * 60)) & 255]); if (u < 0) u = 0; if (u > SW - 1) u = SW - 1; p[x] = g || y < top + 2 ? l : m >= hg[0][u] && ((y >> 1) + (x >> 3)) % 3 ? h : q; TG(y, x, tint ? 5 : 0); } }
}
static void grass(float sc, col_t c)
{
    int i; uint16_t q = pc(c); for (i = 0; i < 60; i++) { uint32_t h = (uint32_t)i * 2654435761u; float x = (float)(h >> 16 & 511) - sc * (.7f + (float)(i & 3) * .2f); int xx, yy = 188 + (int)(h >> 9 & 47), k, l = 5 + (int)(h & 7) + (yy - 188) / 6; x -= fm_floorf(x / 280.0f) * 280.0f; xx = (int)x - 20; if (yy - l > Y0 + SH || yy < Y0) continue; for (k = -1; k <= 1; k++) line((float)xx, (float)yy, (float)xx + (float)k * 3 + 3 * si(t_ * .4f + (float)i * .1f), (float)(yy - l), 1, q); }
}
static float run_, herdx; static float bufs = 1;
static void herd(float run, uint16_t c, int y, int n, float x0, float gap)
{
    int i; for (i = 0; i < n; i++) { int z = 150 + (i * 53 % 5) * 26, h = 72 * z >> 8, f = (int)(run * 2.2f + (float)i * 1.3f) & 3, x = (int)(x0 - (float)i * gap + 9 * si(run * .021f + (float)i * .31f)); beast(S_BUF0 + f, x, y + (i * 37 % 4) * 7 - h - (f == 2 ? 3 : 0), z, 0, c); }
}
static struct { float t; int x; uint8_t n, s; } dot[12]; static uint32_t seen_n, seen_c, dn; static float fx_t[NFX]; static int bolt[9]; static float shake;

void scene_jolt(void) { jolt = 1; }
void scene_title(int on) { title_ = on; }
void scene_init(void)
{
    int x, y; for (x = 0; x <= 256; x++) ST_[x] = fm_sinf((float)x * (FM_TWO_PI / 256.0f));
    for (y = 0; y < 60; y++) for (x = 0; x < 60; x++) { float fx = (float)x + .5f, fy = (float)y + .5f, r = fm_sqrtf(fx * fx + fy * fy), a = fy / (fx + fy); a = a + .0f * a * (1 - a); pa[y][x] = (uint8_t)(a * 63.9f); pr[y][x] = (uint8_t)fm_clampf(fm_log2f(r + 1.5f) * 38.0f, 0, 255); }
    for (x = 0; x < 37; x++) { float k = (float)x / 36.0f; fp[x] = pk(ci(k * 640), ci((k - .28f) * 420), ci((k - .72f) * 800)); } for (x = 0; x < NFX; x++) fx_t[x] = 99; for (x = 0; x < 12; x++) dot[x].t = 99; tod_ = S.tod; hplace = -1; seen_n = Z.nn; seen_c = Z.nc;
}
void scene_step(uint32_t ms)
{
    float d, a, b; int i, k; static uint32_t fire_t; float el = fm_clampf((float)(ms - ms_) * .001f, 0, .2f), sp = 1.0f - .97f * (float)(fx_t[F_FREEZE] < .15f), bpmr; ms_ = ms; frame_++; flash_ = Z.flash; portal_ = Z.portal; melt_ = Z.melt; sp *= 1 - .8f * Z.melt; dt_ = el * sp; t_ += dt_ * (1 + trip_ * .8f); if (t_ > 20000) t_ = 0;
    if (hplace != S.place) { hplace = S.place; heights(hplace); }
    d = (float)S.tod - tod_; if (d > 4) d -= 8; if (d < -4) d += 8; tod_ += d * fm_minf(1, el * 2.6f); if (tod_ < 0) tod_ += 8; if (tod_ >= 8) tod_ -= 8;
    i = (int)tod_ & 7; k = (i + 1) & 7; a = tod_ - (float)(int)tod_; for (int j = 0; j < 4; j++) { const uint8_t *p = DAYS[i].c[j], *q = DAYS[k].c[j]; C[j] = (col_t){p[0] + (float)(q[0] - p[0]) * a, p[1] + (float)(q[1] - p[1]) * a, p[2] + (float)(q[2] - p[2]) * a}; } star_ = ((float)DAYS[i].star + (float)(DAYS[k].star - DAYS[i].star) * a) / 255.0f;
    if (S.place == 6) { star_ = 0; C[TOP] = mixc(mulc(C[TOP], .5f), (col_t){24, 28, 40}, .5f); C[HOR] = mixc(mulc(C[HOR], .5f), (col_t){60, 66, 84}, .5f); C[FAR] = mulc(C[FAR], .6f); C[NEAR] = mulc(C[NEAR], .7f); }
    if (S.place == 3) { float dk = day_k(); C[FAR] = mixc(C[FAR], (col_t){214 * dk + 50, 88 * dk + 18, 52 * dk + 40}, .62f); C[NEAR] = mixc(C[NEAR], (col_t){150 * dk + 22, 52 * dk + 8, 34 * dk + 20}, .6f); }
    if (S.place == 1 || S.place == 4) C[FAR] = mixc(C[FAR], mixc(C[HOR], (col_t){200, 220, 240}, .4f), .35f);
    pix = S.look != 1; tint = S.look == 0; if (pix) {                    /* pixels: greys to draw with, and two inks */
        static const uint8_t G[NTOD][4] = {{0, 110, 240, 60}, {40, 125, 255, 66}, {50, 110, 255, 70}, {10, 140, 250, 56}, {0, 145, 235, 46}, {0, 74, 225, 44}, {0, 12, 245, 46}, {0, 26, 225, 40}}, K[NTOD][6] = {{255, 218, 196, 44, 26, 64}, {242, 246, 230, 28, 70, 108}, {252, 250, 224, 18, 82, 98}, {255, 222, 132, 84, 36, 20}, {255, 172, 92, 62, 14, 50}, {246, 178, 224, 26, 14, 62}, {234, 232, 214, 8, 10, 26}, {172, 255, 204, 26, 4, 46}};
        float w = S.place == 6 ? .85f : 1, tw; for (int j = 0; j < 4; j++) { float v = ((float)G[i][j] + (float)(G[k][j] - G[i][j]) * a) * w; C[j] = (col_t){v, v, v}; }
        fg_ = mixc((col_t){K[i][0], K[i][1], K[i][2]}, (col_t){K[k][0], K[k][1], K[k][2]}, a); bg_ = mixc((col_t){K[i][3], K[i][4], K[i][5]}, (col_t){K[k][3], K[k][4], K[k][5]}, a); tw = trip_ > .45f ? (trip_ - .45f) * 1.4f : 0; if (tw > 0) { tw = fm_minf(1, tw * 2.2f); fg_ = mixc(fg_, hue(t_ * .035f, .62f, 255), tw); bg_ = mixc(bg_, hue(t_ * .035f + .42f, .95f, 58), tw); } }
    { static const uint8_t I[7][3] = {{0, 0, 0}, {255, 196, 40}, {255, 84, 32}, {255, 236, 150}, {70, 214, 120}, {70, 176, 255}, {255, 214, 160}}; static const uint8_t N[3][3] = {{70, 255, 150}, {60, 214, 255}, {214, 110, 255}};
      for (k = 0; k < 24; k++) { col_t c = k == 0 || k == 7 || k > 18 ? fg_ : k < 7 ? (col_t){I[k][0], I[k][1], I[k][2]} : k < 16 ? hue((float)(k - 8) * .125f, .82f, 255) : (col_t){N[k - 16][0], N[k - 16][1], N[k - 16][2]}; uint16_t v; if (trip_ > .5f && k > 7) c = spin(c, (trip_ - .5f) * si(t_ * .05f)); v = pc(c); IK[k] = (uint16_t)(v >> 8 | v << 8); } }
    b = (float)S.trip * .01f; trip_ += (b - trip_) * fm_minf(1, el * 5); jolt = fm_maxf(0, jolt - el * 1.7f); beat_ += (Z.kick - beat_) * fm_minf(1, el * 22); lvl += (Z.level - lvl) * fm_minf(1, el * 7); shake = Z.herd * .4f;
    if (ms - fire_t > 33u) { fire_t = ms; if (sp > .5f) fire_step(); }
    bpmr = Z.playing ? (float)S.bpm / 100.0f : .75f; run_ += dt_ * 5.0f * bpmr * bufs; if (run_ > 40000) run_ = 0;
    for (i = 0; i < NFX; i++) fx_t[i] += el;
    if (Z.nc - seen_c > 8u) seen_c = Z.nc - 8u; while (seen_c != Z.nc) { k = Z.cre[seen_c++ & 15u]; if (k < NFX) { fx_t[k] = 0; if (k == F_THUNDER) { int x = 40 + (int)(rn() % 160u); for (i = 0; i < 9; i++) { bolt[i] = x; x += (int)(rn() % 37u) - 18; } } if (k == F_BUFFALO) herdx = 0; } }
    if (Z.nn - seen_n > 12u) seen_n = Z.nn - 12u; while (seen_n != Z.nn) { int n = Z.note[seen_n & 15u]; dot[dn].t = 0; dot[dn].n = (uint8_t)n; dot[dn].s = Z.src[seen_n & 15u]; dot[dn].x = 14 + ((n - 40) * 211 / 60 + 424) % 212; dn = (dn + 1) % 12; seen_n++; }
    for (i = 0; i < 12; i++) if (dot[i].t < 90) dot[i].t += el * (1 - .75f * Z.melt);
}
static void tunnel(float rad, float face)
{
    uint16_t q[64]; int i, x, y; float v = t_ * 16.0f; int tw = (int)(t_ * 9.0f), lim = rad >= 1 ? 256 : (int)(fm_log2f(rad * 86 + 1.5f) * 38.0f); (void)face;
    for (i = 0; i < 64; i++) { float k = (float)i / 64.0f; col_t c = mixc(hue(k * (.5f + trip_) + t_ * .03f, .85f, 235), C[HOR], .35f - .2f * trip_); if (pix) { float u = 300 * (.5f + .5f * si(k * 2)) * (.62f + .4f * beat_) - 20; c = (col_t){u, u, u}; q[i] = pc(c); continue; } q[i] = pc(mulc(c, .16f + .75f * (.5f + .5f * si(k * 2)) * (.7f + .5f * beat_))); }
    for (y = Y0; y < Y0 + SH; y += 2) { int cy = y / 2 - 60, qy = cy < 0 ? -1 - cy : cy; uint16_t *p = px + (y - Y0) * SW; for (x = 0; x < 120; x++) { int cx = x - 60, qx = cx < 0 ? -1 - cx : cx, r = pr[qy][qx], a = pa[qy][qx], z; uint16_t c; if (r > lim) continue; if ((cx < 0) != (cy < 0)) a = 63 - a; z = (r >> 1) * 3 - (int)v + ((a * 4 + tw) & 63) / 2 + (int)(5.0f * ST_[(r * 3 + tw * 2) & 255]); c = q[z & 63]; if (tint) TG(y, 2 * x, 8 + ((z & 63) >> 3)); p[2 * x] = p[2 * x + 1] = p[SW + 2 * x] = p[SW + 2 * x + 1] = c; } }
}
static void face(int cx, int cy, int z, float k, int solid)
{
    int w = 100 * z >> 8, x = cx - w / 2, y = cy - w / 2; col_t e = hue(t_ * .05f + .15f, .7f, 255); if (solid) { spr(S_FACE, x, y, z, 0, pix ? 0 : pc(mulc(C[NEAR], .7f)), 16, 0); if (pix && tint) rb_ = (int)(t_ * .8f) & 7; spr(S_MASK, x, y, z, 0, pc(pix ? (col_t){255, 255, 255} : hue(t_ * .035f + .5f, .75f, 190 + 60 * beat_)), 14, 0); rb_ = -1; spr(S_EYES, x, y, z, 0, pix ? 0 : pc(mixc(e, (col_t){255, 255, 255}, .4f)), 16, 0); if (pix) return; glow(cx - w * 16 / 100, cy + w * 2 / 100, w / 9, e, .5f + .6f * lvl); glow(cx + w * 16 / 100, cy + w * 2 / 100, w / 9, e, .5f + .6f * lvl); }
    else { col_t c = hue(t_ * .04f + .5f, .55f, 255); if (pix && tint) rb_ = (int)(t_ * .8f) & 7; spr(S_FACE, x, y, z, 0, pc(mulc(c, .45f * k)), 16, 1); spr(S_MASK, x, y, z, 0, pc(mulc(c, .6f * k)), 16, 1); rb_ = -1; spr(S_EYES, x, y, z, 0, pc(mulc((col_t){255, 250, 210}, k)), 16, 1); }
}
static void place(void)
{
    uint16_t ink = pix ? 0 : pc(mulc(C[NEAR], .45f)); int i, pl = S.place; float dk = day_k(), night = 1 - dk;
    if (pl == 7) { tunnel(1, 1); stars(); face(120, 116 + (int)(4 * si(t_ * .11f)), 330 + (int)(30 * beat_), 1, 1); return; }
    sky(); stars(); if (pl != 6) sunmoon(pl == 4); aurora(pl == 1 ? .35f + .75f * night : (tod_ > 5.6f ? .55f * trip_ : 0) + (pl == 4 ? .3f * night : 0));
    if (pl == 6) { for (i = 0; i < 9; i++) { int x = (int)((float)(i * 37 + 400) + 30 * si(t_ * .01f + (float)i * .3f)) % 280 - 20; glow(x, 18 + (i * 29 % 40), 44, (col_t){92, 98, 120}, .28f + .9f * flash_); } }
    if (pl == 8 || pl == 5 || pl == 9 || (pl == 3 && dk > .5f)) { float ck = pix ? 1 : .35f + .5f * dk; cloud(t_ * 2.2f + (float)pl * 47, 74, 7, ck); cloud(t_ * 1.3f + 210, 42, 4, ck * .8f); }
    hills(0, C[FAR], .25f);
    switch (pl) {
    case 0: hills(1, mixc(C[FAR], C[NEAR], .6f), .5f); for (i = 0; i < 11; i++) spr(S_PINE, i * 25 - 22 + (i * 7 % 9), 118 + (i * 13 % 11) - (i > 3 && i < 7 ? -8 : 0), 230 + (i * 31 % 60), i & 1, pc(mixc(C[FAR], C[NEAR], .85f)), 16, 0); hills(2, C[NEAR], .4f); teepee(42, 190, 74, night * .75f, .1f); teepee(198, 192, 84, night * .85f, .5f); teepee(118, 178, 44, night * .55f, .8f); fire(120, 212); break;
    case 1: hills(1, mixc(C[FAR], C[NEAR], .45f), .6f); hills(2, mixc(mulc(C[HOR], .55f), (col_t){150, 176, 210}, .35f), .9f); for (i = 0; i < 5; i++) spr(S_PINE, i * 17 - 14, 150 + (i * 11 % 14), 250 - i * 12, i & 1, ink, 16, 0); for (i = 0; i < 4; i++) spr(S_PINE, 176 + i * 18, 158 - (i * 7 % 12), 220 + i * 14, i & 1, ink, 16, 0); teepee(150, 214, 58, night * .9f, .3f); beast(S_WOLF, 62, 140, 224, 0, ink); break;
    case 2: hills(1, mixc(mixc(C[FAR], C[NEAR], .5f), C[HOR], .12f + .3f * night), .5f); hills(2, mixc(C[NEAR], C[HOR], .06f + .3f * night), .3f); herd(run_, pc(mulc(mixc(C[NEAR], C[FAR], .25f), .8f)), 188, 5, 214, 48); grass(run_ * 14, mixc(C[NEAR], C[HOR], .3f)); herd(run_ * 1.07f + 2, ink, 218, 3, 176, 84); break;
    case 3: hills(1, mixc(C[FAR], C[NEAR], .55f), .7f); hills(2, C[NEAR], .3f); { uint16_t g = pc(mulc(mixc(C[NEAR], (col_t){30, 90, 60}, .4f), .7f)); line(40, 224, 40, 176, 8, g); line(26, 206, 26, 190, 6, g); line(26, 206, 40, 208, 10, g); line(54, 198, 54, 184, 6, g); line(54, 198, 40, 201, 10, g); } (pix && tint ? beast : eagle_)(S_EAG0 + ((int)(t_ * 1.3f) % 5 == 0), 110 + (int)(58 * si(t_ * .031f)), 44 + (int)(16 * si(t_ * .047f)), 256, 0, ink); break;
    case 4: hills(1, mixc(C[FAR], C[NEAR], .6f), .6f); for (i = 0; i < 6; i++) spr(S_PINE, 150 + i * 17, 166 + (i * 13 % 16), 210 + (i * 41 % 70), i & 1, pc(mulc(C[NEAR], .8f)), 16, 0); hills(2, mulc(C[NEAR], .55f), .2f); beast(S_WOLF, 92, 84, 256, 0, ink); break;
    case 5: hills(1, mixc(C[FAR], C[NEAR], .5f), .4f); for (i = 0; i < 6; i++) spr(S_PINE, i * 15 - 18, 122 + (i * 11 % 17), 240 - i * 10, i & 1, ink, 16, 0); for (i = 0; i < 5; i++) spr(S_PINE, 178 + i * 15, 128 - (i * 7 % 13), 220 + i * 10, i & 1, ink, 16, 0); hills(2, C[NEAR], .3f);
        for (i = 0; i < SH; i++) { int y = Y0 + i, x; if (y > 176) { float w = 20 + (float)(y - 176) * 1.7f, m = 122 + 20 * si((float)y * .011f + .2f); col_t c = mixc(C[HOR], C[TOP], .35f + .25f * si((float)y * .02f)); uint16_t *p = px + i * SW; int a = (int)(m - w), b = (int)(m + w); if (trip_ > .1f) c = spin(c, trip_ * .5f * si((float)y * .013f - t_ * .14f)); if (a < 0) a = 0; if (b > SW) b = SW; for (x = a; x < b; x++) { int s = (int)(38 * ST_[(x * 3 + (int)(t_ * 90) + y * 41) & 255] * ST_[(x + y * 23 - (int)(t_ * 50)) & 255]); p[x] = pk(ci(c.r * .8f + (float)s), ci(c.g * .8f + (float)s), ci(c.b * .85f + (float)s)); TG(y, x, tint ? 5 : 0); } } } break;
    case 8: hills(1, mixc(C[FAR], C[NEAR], .55f), .4f); for (i = 0; i < 12; i++) spr(S_PINE, i * 22 - 14, 158 - (i * 7 % 9) - 14, 90 + (i * 37 % 60), i & 1, ink, 16, 0); lake(178, mulc(mixc(C[TOP], C[HOR], .3f), .6f)); break;
    case 9: hills(1, mixc(C[FAR], C[NEAR], .4f), .4f); teepee(176, 178, 34, night * .8f, .4f); hills(2, mixc(C[FAR], C[NEAR], .75f), .4f); for (i = 0; i < 4; i++) { int x = (int)(run_ * 2) % 420 - i * 34 - 20; beast(S_BUF0 + ((int)(run_ * 1.4f + (float)i) & 3), x, 178 - (i * 5 % 7), 86, 0, ink); } break;
    case 10: for (i = 0; i < 12; i++) spr(S_PINE, i * 23 - 20, 84 + (i * 13 % 15), 330, i & 1, pc(mixc(C[FAR], C[NEAR], .55f)), 16, 0); hills(1, mixc(C[FAR], C[NEAR], .8f), .4f); hills(2, C[NEAR], .4f); for (i = 0; i < 5; i++) { static const int16_t X[5] = {-34, 14, 168, 204, 134}; spr(S_PINE, X[i], i == 4 ? 118 : 40 + i * 9, i == 4 ? 300 : 620 - i * 30, i & 1, ink, 16, 0); } beast(S_WOLF, 84, 158, 150, 0, ink); glow(118, 178, 40, C[HOR], .35f * night); for (i = 0; i < 9; i++) glow(20 + (i * 53 + (int)(14 * si(t_ * .07f + (float)i * .3f))) % 210, 120 + (i * 31 % 80), 6, (col_t){220, 255, 120}, night * fm_maxf(0, si(t_ * .21f + (float)i * .17f))); break;
    case 6: hills(1, mixc(C[FAR], C[NEAR], .5f), .5f); hills(2, C[NEAR], .4f); teepee(178, 204, 66, .55f + .3f * night, .2f); beast(S_BUF1, 34, 150, 240, 0, ink); { uint16_t c = pk(120, 134, 160); for (i = 0; i < 70; i++) { uint32_t h = (uint32_t)i * 2654435761u; int y = (int)((h >> 8 & 255) + (uint32_t)(t_ * (260 + (float)(h & 63)))) % 256 - 8, x = ((int)(h >> 20) % 270) - y / 6 + 20, k; for (k = 0; k < 9; k++) if (y + k >= Y0 && y + k < Y0 + SH && (uint32_t)(x - k / 5) < SW) mix(px + (y + k - Y0) * SW + x - k / 5, c, 7); } } break;
    }
}
static void visions(void)                        /* what the keys call up */
{
    int i; float w; uint16_t ink = pix ? 0 : pc(mulc(C[NEAR], .3f));
    for (i = 0; i < 12; i++) if (dot[i].t < 1.9f) { float t = dot[i].t, k = 1 - t / 1.9f; col_t c = hue((float)(dot[i].n % 12) / 12.0f + (float)dot[i].s * .01f, .75f, 255); int fl = dot[i].s == 18, x = dot[i].x + (int)((fl ? 26 : 12) * si(t * .5f + (float)i * .3f) * t), y = (fl ? 150 : 206) - (int)(t * (fl ? 48 : 74)); ink_ = tint ? 8 + dot[i].n % 8 : 0; glow(x, y, 9 + (int)(9 * k), c, .9f * k); if (t < .8f) ring(x, y, 6 + (int)(t * (30 + 50 * trip_)), 1, c, .5f * (1 - t * 1.25f)); ink_ = 0; }
    w = fx_t[F_WOLF] < 3 ? fx_t[F_WOLF] : 99; if (w < 3 && S.place != 7) { float k = fm_minf(1, w * 2) * fm_minf(1, (3 - w)); face(120, 84 - (int)(w * 5), 250 + (int)(w * 26), k * .8f, 0); }
    w = fx_t[F_PACK]; if (w < 4) { float k = fm_minf(1, w * 2) * fm_minf(1, 4 - w); for (i = 0; i < 3; i++) face(46 + i * 74, 88 - (i == 1 ? 26 : 0) - (int)(w * 3), 170 + (i == 1 ? 60 : 0), k * .75f, 0); }
    if (fx_t[F_BUFFALO] < 6.5f) herd(fx_t[F_BUFFALO] * 6, ink, 226, 5, fx_t[F_BUFFALO] * 98 - 60, 66);
    w = fx_t[F_EAGLE]; if (w < 4.5f) (pix && tint ? beast : eagle_)(S_EAG0 + ((int)(w * 5) & 1), (int)(250 - w * 78), 40 + (int)(26 * si(w * .28f)), 420, 1, ink);
    w = fx_t[F_OWL]; if (w < 3 && si(w * 1.1f + .2f) > -.86f) for (i = -1; i <= 1; i += 2) { int x = 120 + i * 17; glow(x, 96, 26, (col_t){255, 190, 40}, .6f * fm_minf(1, 3 - w)); ink_ = tint ? 1 : 0; disc(x, 96, 12, pk(255, 206, 60)); ink_ = 0; disc(x, 96, 6, 0); disc(x + 3, 93, 2, 0xffff); }
    if (fx_t[F_THUNDER] < .5f && si(fx_t[F_THUNDER] * 7) > -.3f) for (i = 0; i < 8; i++) { line((float)bolt[i], (float)(i * 22), (float)bolt[i + 1], (float)(i * 22 + 22), 5 - (float)i * .4f, pk(190, 200, 255)); line((float)bolt[i], (float)(i * 22), (float)bolt[i + 1], (float)(i * 22 + 22), 2, 0xffff); }
    w = fx_t[F_RATTLE]; if (w < 1) for (i = 0; i < 26; i++) { uint32_t h = (uint32_t)(i + (int)(w * 14) * 31) * 2654435761u; glow((int)(h >> 24) * 240 / 256, (int)(h >> 14 & 255) * 200 / 256, 5, hue((float)i * .07f, .4f, 255), 1 - w); }
    w = fx_t[F_BOOM]; if (w < 1) ring(120, 120, (int)(w * 170), 3, hue(t_ * .1f, .7f, 255), .8f * (1 - w));
    if (portal_ > .01f) { float r = portal_; if (S.place != 7) tunnel(fm_minf(.99f, r * 1.05f), 0); ring(120, 120, (int)(r * 172), 3, hue(t_ * .3f, .5f, 255), .9f); }
    if (flash_ > .02f) { int v = (int)(flash_ * flash_ * 210), n = SW * SH; if (v > 3) for (i = 0; i < n; i++) add(px + i, v, v, v); }
}
void scene_strip(int k, uint16_t *out)
{
    int y, x; float am = trip_ * trip_ * 9 + 26 * jolt * jolt + 14 * melt_ + 2.4f * shake; int mir = trip_ > .88f, ice = fx_t[F_FREEZE] < .15f; Y0 = k * SH; ink_ = 0; rb_ = -1; { uint8_t *q = tg[0]; int i; for (i = 0; i < (SH / 2) * (SW / 2); i++) q[i] = 0; }
    if (title_) { for (y = 0; y < SW * SH; y++) px[y] = 0; tunnel(.99f, 1); for (y = 0; y < SW * SH; y++) mix(px + y, 0, 10); face(120, 98, 330, 1, 1); } else { place(); visions(); }
    if (pix) {                                   /* pixels: two inks, big dots */
        static const uint8_t D[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}}; col_t f = ice ? (col_t){190, 240, 255} : fg_, g = ice ? (col_t){10, 40, 70} : bg_; uint16_t a = pc(f), b = pc(g); a = (uint16_t)(a >> 8 | a << 8); b = (uint16_t)(b >> 8 | b << 8);
        for (y = 0; y < SH; y += 2) { int yy = Y0 + y, cy = yy >> 1, s = title_ ? 0 : 2 * (int)(.5f * am * (si((float)yy * .011f + t_ * .21f) + .45f * si((float)yy * .029f - t_ * .33f))); const uint16_t *p = px + y * SW; uint16_t *o = out + y * SW; const uint8_t *m = tg[y >> 1];
            for (x = 0; x < SW; x += 2) { int u = (mir && x > 119 ? 238 - x : x) + s; uint32_t v, l; if (u < 0) u = -u; if (u > 239) u = 478 - u; v = p[u]; l = (v >> 11) * 10u + (v >> 5 & 63u) * 9u + (v & 31u) * 4u; { uint16_t c = l > 34u + 58u * D[cy & 3][x >> 1 & 3] ? tint && !ice && m[u >> 1] ? IK[m[u >> 1]] : a : b; o[x] = o[x + 1] = o[x + SW] = o[x + SW + 1] = c; } } }
        return;
    }
    for (y = 0; y < SH; y++) {
        int yy = Y0 + y, s = title_ ? 0 : (int)(am * (si((float)yy * .011f + t_ * .21f) + .45f * si((float)yy * .029f - t_ * .33f)) + (shake > .05f && (frame_ & 1) ? shake * 2 : 0)); const uint16_t *p = px + y * SW; uint16_t *o = out + y * SW;
        for (x = 0; x < SW; x++) { int u = (mir && x > 119 ? 239 - x : x) + s; uint32_t v; if (u < 0) u = -u; if (u > 239) u = 478 - u; v = p[u]; if (ice) v = ((v >> 12 & 15) << 11) | ((v >> 6 & 31) + 12) << 5 | ((v & 31) >> 1) + 15; o[x] = (uint16_t)(v >> 8 | v << 8); }
    }
}
