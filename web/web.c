/* SPDX-License-Identifier: MPL-2.0 */
/* Mystic Wolf in a browser: the FM-1's own app.c, with just as much of an FM-1 around it as it asks for (a clock, the keys, the lights, a
 * screen and a flash in memory). The sound and the pictures are linked in beside it (../app/eng.c, ../app/scene.c), the same sources as on the FM-1. */
#include <stdint.h>
#include <stddef.h>
void *memcpy(void *, const void *, size_t); void *memset(void *, int, size_t); int memcmp(const void *, const void *, size_t); int strcmp(const char *, const char *);
#include "app.h"
#include "fm1b_config.h"
#define RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
static inline uint16_t swap16(uint16_t v) { return (uint16_t)(v << 8 | v >> 8); }

static double ms_; static uint32_t held_btn, held_keys, master = 2900, lit[4]; static int32_t enc[NE];
static uint16_t fb[240 * 240]; static uint32_t dirty;                             /* dirty: which sixths of the screen changed */
static struct { int32_t n; uint8_t b[PLAT_STORE_MAX]; } ob[OBJ_NOBJ]; static uint32_t ob_new[4]; static uint8_t io[PLAT_STORE_MAX];
uint32_t plat_ms(void) { return (uint32_t)ms_ + 1000u; }
uint32_t plat_ticks24(void) { return (uint32_t)(int64_t)(ms_ * 24000.0) + 77u; }
uint32_t plat_buttons(void) { return held_btn; }
uint32_t plat_keys(void) { return held_keys; }
int32_t plat_enc(int r) { int32_t v = enc[r]; enc[r] = 0; return v; }
void plat_lights(uint32_t b, uint32_t k, uint32_t db, uint32_t dk, int glow) { (void)glow; lit[0] = b; lit[1] = k; lit[2] = db; lit[3] = dk; }
uint32_t plat_lock(void) { return 0; }
void plat_unlock(uint32_t f) { (void)f; }
int plat_cpu2_set(int on) { (void)on; return -1; }                                 /* one core here */
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t a) { (void)fn; (void)a; return 0; }
int plat_cpu2_wait(void) { return 0; }
void plat_cpu2_sync(void) {}
int plat_store_load(uint32_t o, void *p, uint32_t max) { uint32_t n; if (o >= OBJ_NOBJ || ob[o].n <= 0) return -1; n = (uint32_t)ob[o].n; if (n > max) return -1; memcpy(p, ob[o].b, n); return (int)n; }
int plat_store_save(uint32_t o, const void *p, uint32_t n) { if (o >= OBJ_NOBJ || n > PLAT_STORE_MAX) return -1; memcpy(ob[o].b, p, n); ob[o].n = (int32_t)n; ob_new[o >> 5] |= 1u << (o & 31u); return 0; }
typedef struct { uint8_t h, pad, first, last; const uint8_t *adv, *bw; const uint16_t *off; const uint8_t *data; } felucca_font_t;
#include "felucca_font.h"
static uint32_t glyph(const felucca_font_t *f, uint32_t ch) { if (ch >= 'a' && ch <= 'z' && f->last < 'a') ch -= 32u; if (ch < f->first || ch > f->last || (ch >= 127u && ch < 160u)) ch = '?'; return ch - f->first; }
static int32_t text_w(const felucca_font_t *f, const char *s) { int32_t w = 0; for (; *s; s++) w += f->adv[glyph(f, (uint8_t)*s)]; return w; }
static void lcd_sync(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t j; for (j = 0; j < h && y + j < 240u; j++) { uint16_t *t = fb + (y + j) * 240u + x; if (memcmp(t, p + j * w, w * 2u)) { memcpy(t, p + j * w, w * 2u); dirty |= 1u << ((y + j) / 40u); } }
}
#include "app.c"

static int32_t blk[256]; static float L[128], R[128]; static double due;
__attribute__((export_name("web_boot"))) void web_boot(void) { app_splash(); app_init(); app_ui_init(); }
__attribute__((export_name("web_render"))) void web_render(void)                                 /* 128 frames, and the panel as often as on the FM-1 */
{
    uint32_t i; app_render(blk, 128u, APP_GAIN(master)); for (i = 0; i < 128u; i++) { L[i] = (float)blk[2u * i] / 8388608.0f; R[i] = (float)blk[2u * i + 1u] / 8388608.0f; }
    ms_ += 128.0 * 1000.0 / 44100.0; if (ms_ >= due) { due = ms_ + 16.0; app_frame(); } else app_input_only(); app_loop();
}
__attribute__((export_name("web_left"))) float *web_left(void) { return L; }
__attribute__((export_name("web_right"))) float *web_right(void) { return R; }
__attribute__((export_name("web_buttons"))) void web_buttons(uint32_t m) { held_btn = m; }
__attribute__((export_name("web_keys"))) void web_keys(uint32_t m) { held_keys = m; }
__attribute__((export_name("web_enc"))) void web_enc(int r, int n) { if (r >= 0 && r < NE) enc[r] += n; }
__attribute__((export_name("web_master"))) void web_master(uint32_t v) { master = v > 4096u ? 4096u : v; }
__attribute__((export_name("web_screen"))) uint16_t *web_screen(void) { return fb; }
__attribute__((export_name("web_dirty"))) uint32_t web_dirty(void) { uint32_t m = dirty; dirty = 0; return m; }
__attribute__((export_name("web_lights"))) uint32_t *web_lights(void) { return lit; }
__attribute__((export_name("web_io"))) uint8_t *web_io(void) { return io; }
__attribute__((export_name("web_put"))) void web_put(uint32_t o, uint32_t n) { if (o < OBJ_NOBJ && n <= PLAT_STORE_MAX) { memcpy(ob[o].b, io, n); ob[o].n = (int32_t)n; } }      /* before web_boot: what was kept last time */
__attribute__((export_name("web_new"))) int web_new(void) { uint32_t o; for (o = 0; o < OBJ_NOBJ; o++) if (ob_new[o >> 5] >> (o & 31u) & 1u) { ob_new[o >> 5] &= ~(1u << (o & 31u)); return (int)o; } return -1; }      /* an object that was saved since, or -1 */
__attribute__((export_name("web_get"))) uint32_t web_get(uint32_t o) { memcpy(io, ob[o].b, (uint32_t)ob[o].n); return (uint32_t)ob[o].n; }
__attribute__((export_name("web_ask"))) int web_ask(void) { int v = -9999; return app_expect((const char *)io, &v) ? v : -9999; }                                            /* the checks: a name in io */
int strcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (int)(uint8_t)*a - (int)(uint8_t)*b; }
int memcmp(const void *a, const void *b, size_t n) { const uint8_t *p = a, *q = b; for (; n; n--, p++, q++) if (*p != *q) return (int)*p - (int)*q; return 0; }
void *memcpy(void *d, const void *s, size_t n) { __builtin_memcpy(d, s, n); return d; }      /* one instruction each here (bulk memory) */
void *memset(void *d, int v, size_t n) { __builtin_memset(d, v, n); return d; }
