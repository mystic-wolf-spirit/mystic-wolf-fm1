/* SPDX-License-Identifier: MPL-2.0 */
/* Mystic Wolf: the sound. Everything is made here from sines, saws and noise, there are no recordings.
 * A block (up to 256 frames) goes: the panel's queue and the clock write down what starts when (sub-blocks of 64); the voices, the flute that
 * plays by itself and the drone are one job (the second core's on the FM-1); drums, nature and animals the other; then the effects. */
#include "eng.h"
#include "plat.h"
#include "fastmath.h"
#define SR 44100.0f
#define SUB 64
#define MAXN 256
#define NV 16                                    /* voices, and one more for the flute */
#define KS 720
song_t S, S_in; viz_t Z;

static uint32_t rs_ = 12345, rj_ = 54321;        /* noise: one for each core */
static inline uint32_t rnd(void) { rs_ ^= rs_ << 13; rs_ ^= rs_ >> 17; rs_ ^= rs_ << 5; return rs_; }
static inline float nz(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (float)(int32_t)*s * (1.0f / 2147483648.0f); }
static inline float rf(void) { return (float)(rnd() >> 8) * (1.0f / 16777216.0f); }
static float ST[4097];                           /* a sine */
static inline float sn(float p) { p -= (float)(int32_t)p; if (p < 0) p += 1.0f; return ST[(int32_t)(p * 4096.0f)]; }     /* p in turns */
static inline float wrap(float p) { return p >= 1.0f ? p - 1.0f : p; }
static inline float hz(float note) { return 440.0f * fm_exp2f((note - 69.0f) * (1.0f / 12.0f)); }
static inline float saw(float p, float d)
{
    float s = 2.0f * p - 1.0f, x;
    if (p < d) { x = p / d; s -= x + x - x * x - 1.0f; } else if (p > 1.0f - d) { x = (p - 1.0f) / d; s -= x * x + x + x + 1.0f; }
    return s;
}
typedef struct { float a, b; } svf_t;            /* a filter's state; its numbers for one sub-block */
typedef struct { float a1, a2, a3, k; } svc_t;
static inline svc_t svc(float f, float q)
{
    svc_t c; float g; f = fm_clampf(f, 20.0f, 15000.0f); g = fm_tanf(FM_PI * f / SR); c.k = 1.0f / q; c.a1 = 1.0f / (1.0f + g * (g + c.k)); c.a2 = g * c.a1; c.a3 = g * c.a2; return c;
}
static inline float lp(svf_t *s, const svc_t *c, float x) { float v3 = x - s->b, v1 = c->a1 * s->a + c->a2 * v3, v2 = s->b + c->a2 * s->a + c->a3 * v3; s->a = 2.0f * v1 - s->a; s->b = 2.0f * v2 - s->b; return v2; }
static inline float bp(svf_t *s, const svc_t *c, float x) { float v3 = x - s->b, v1 = c->a1 * s->a + c->a2 * v3, v2 = s->b + c->a2 * s->a + c->a3 * v3; s->a = 2.0f * v1 - s->a; s->b = 2.0f * v2 - s->b; return v1 * c->k; }
static inline float hp(svf_t *s, const svc_t *c, float x) { float v3 = x - s->b, v1 = c->a1 * s->a + c->a2 * v3, v2 = s->b + c->a2 * s->a + c->a3 * v3; s->a = 2.0f * v1 - s->a; s->b = 2.0f * v2 - s->b; return x - c->k * v1 - v2; }
static inline float sqrtf_(float x) { float y = .5f * (1.0f + x); int i; for (i = 0; i < 4; i++) y = .5f * (y + x / y); return y; }      /* for 1..10; the FM-1 has no sqrtf */
static inline float sat(float x) { x = fm_clampf(x, -3.0f, 3.0f); return x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }

/* ---------------------------------------------------------------- the moods: only notes that fit */
static const uint8_t SC_N[NMOOD] = {5, 5, 5, 5, 5, 5};
static const int8_t SC[NMOOD][7] = {{0, 3, 5, 7, 10}, {0, 2, 4, 7, 9}, {0, 3, 5, 8, 10}, {0, 2, 5, 7, 10}, {0, 2, 5, 7, 9}, {0, 2, 4, 7, 9}};
static const int8_t FULL[NMOOD][7] = {{0, 2, 3, 5, 7, 8, 10}, {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 9, 10}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 4, 6, 7, 9, 11}};      /* all seven notes, for the chords */
static const int8_t ROOT[NMOOD][4] = {{0, 0, -4, -2}, {0, -3, 5, 0}, {0, 0, -4, 0}, {0, -2, 0, -5}, {0, 0, -2, 0}, {0, 2, 0, 2}};
static int deg(int d) { int n = SC_N[S.mood], o = 0; while (d < 0) d += n, o -= 12; while (d >= n) d -= n, o += 12; return 50 + S.key + o + SC[S.mood][d]; }
int eng_note(int w) { int n = deg(w) + 12 * S.oct; return n < 24 ? 24 : n > 108 ? 108 : n; }

/* one key, one chord, from the notes of the mood. Simple keeps the played note on top; the others are spread wide, no two notes ever a semitone apart */
void eng_chord_info(int note, int *pcp, int *third, int *fifth, int *sev, int *nine)
{
    const int8_t *F = FULL[S.mood]; int pc = ((note - 50 - S.key) % 12 + 12) % 12, i, k = 0; for (i = 0; i < 7; i++) if (F[i] == pc) k = i;
    *pcp = pc; *third = (F[(k + 2) % 7] - pc + 12) % 12; *fifth = (F[(k + 4) % 7] - pc + 12) % 12; *sev = (F[(k + 6) % 7] - pc + 12) % 12; *nine = (F[(k + 1) % 7] - pc + 12) % 12;
}
static int chord(int n, uint8_t *o)
{
    int pc, a, b, c, d, i, j, k = 0, v[5], lo; eng_chord_info(n, &pc, &a, &b, &c, &d);
    switch (S.fl) {
    case 0: lo = n - 24; while (lo < 41) lo += 12; if (lo < n) v[k++] = lo; v[k++] = n - 12 + a; v[k++] = n - 12 + b; v[k++] = n; break;
    case 1: v[k++] = n - 12; v[k++] = n - 12 + b; v[k++] = n - 12 + c; v[k++] = n + a; break;
    case 2: v[k++] = n - 12; v[k++] = n - 12 + a; v[k++] = n - 12 + c; v[k++] = d == 2 ? n + 2 : n + b; break;
    case 3: v[k++] = n - 12; v[k++] = n - 12 + b; v[k++] = n; v[k++] = d == 2 ? n + 2 : n + b; break;
    default: if (n - 24 >= 36) v[k++] = n - 24; v[k++] = n - 12; v[k++] = n - 12 + b; v[k++] = n; v[k++] = n + a; break;
    }
    for (i = 1; i < k; i++) for (j = i; j && v[j] < v[j - 1]; j--) { lo = v[j]; v[j] = v[j - 1]; v[j - 1] = lo; }
    for (i = 0; i < k; i++) o[i] = (uint8_t)(v[i] < 24 ? v[i] + 12 : v[i] > 112 ? v[i] - 12 : v[i]); return k;
}

/* ---------------------------------------------------------------- the drum loops: 9 loud, 1 soft; the tongue drum's letters are notes of the mood */
enum { D_BIG, D_TOM, D_HAND, D_STICK, D_RATTLE, D_BELL, D_KICK, D_CLAP, D_HAT, D_FRAME, D_BASS, D_LOW, D_TONE, D_SLAP, D_UDU, D_LOG, D_SHAKE, D_TNG, D_TNG2, D_TNG3, ND };
const uint16_t LOOP_BPM[NLOOP] = {80, 66, 84, 76, 72, 96, 112, 126, 70, 86, 120, 168};
typedef struct { uint8_t tps, n; float swing; const char *p[D_TNG + 1]; } dl_t;
static const dl_t DL[NLOOP] = {
  /* Fire circle */ {3, 32, 0.14f, {[D_FRAME] = "8.......4.....5.8.......4.......", [D_LOW] = "......5.....5.........5.....5.6.", [D_TONE] = "..4..4....5..4....4..4....5.4.4.", [D_SLAP] = "............4...............4...", [D_SHAKE] = "4.2.3.2.4.2.3.2.4.2.3.2.4.2.3.22", [D_LOG] = "...3.....3.3.......3.....3.3...."}},
  /* Heartbeat */ {3, 32, 0.10f, {[D_FRAME] = "8..6............8..6............", [D_UDU] = ".........4.................4.4..", [D_LOW] = "..............3...........4...3.", [D_SHAKE] = "....3.......3.......3.......3.2."}},
  /* Clay pots */ {3, 32, 0.16f, {[D_UDU] = "7...5..6..5...4.7...5..6..5..4.5", [D_FRAME] = "7...............6.........4.....", [D_TONE] = "......3...3...........3...3..33.", [D_LOG] = "..4..4....4..4....4..4....4.4...", [D_SHAKE] = "3.2.4.2.3.2.4.2.3.2.4.2.3.2.4.2."}},
  /* Rain hands */ {4, 24, 0.00f, {[D_FRAME] = "8...........6....5......", [D_TONE] = "..3.43..3.44..3.43..3444", [D_LOW] = "5..3.....4..5..3........", [D_LOG] = ".....3.....3.....3.....3", [D_SHAKE] = "3.23.23.23.23.23.23.23.2"}},
  /* Night drums */ {3, 32, 0.08f, {[D_FRAME] = "7...............7.....4.........", [D_UDU] = "..........4...............4.....", [D_SHAKE] = "..2...3...2...3...2...3...2...3.", [D_LOW] = "......3...............3.........", [D_LOG] = "4.....3...4.....4.....3...3...4."}},
  /* Gathering */ {3, 32, 0.10f, {[D_BASS] = "8.....6.7.......8.....6.7...5...", [D_TONE] = "..4.45....4.4.4...4.45....4.4.44", [D_SLAP] = "....5.......5.......5.......5...", [D_LOW] = ".......4.........4.....4........", [D_SHAKE] = "4.234.234.234.234.234.234.234.23", [D_BELL] = "2.......2.......2.......2......."}},
  /* Wild horses */ {4, 24, 0.00f, {[D_BASS] = "8.....6.....8.....6..5..", [D_TONE] = ".34.34.34.34.34.34.34344", [D_SLAP] = "......4...........4.....", [D_LOW] = "...5.....5.....5.....5.5", [D_SHAKE] = "4.34.34.34.34.34.34.34.3"}},
  /* Buffalo run */ {3, 32, 0.00f, {[D_BIG] = "7...5...7..5....7...5...7..5..5.", [D_LOW] = "..55..55..5.5.55..55..55..5.5.55", [D_TONE] = "3.333.333.333.333.333.333.333343", [D_SLAP] = "....5.......5.......5.......5...", [D_SHAKE] = "..4...4...4...4...4...4...4...4."}},
  /* Moon trap */ {3, 32, 0.06f, {[D_KICK] = "8.....6...7.....8..6......7.....", [D_UDU] = "....4.......5.......4.....5..4..", [D_SLAP] = "........6...............6.......", [D_HAT] = "4.2.4.2.4.224.2.4.2.4.2.42224.22", [D_LOG] = "......3...........3...........3."}},
  /* Dust groove */ {3, 32, 0.20f, {[D_KICK] = "7......5..6.....7......5..6.....", [D_TONE] = "...3..4..3.3..4....3..4..3.3.4.3", [D_SLAP] = "....5.......5.......5.......5..3", [D_LOG] = "..4.....4.....4...4.....4.....4.", [D_SHAKE] = "4.3.4.3.4.3.4.3.4.3.4.3.4.3.4.33"}},
  /* Trance dance */ {3, 32, 0.04f, {[D_KICK] = "7...7...7...7...7...7...7...7...", [D_TONE] = "..4..4....4.4.4...4..4....4.4.44", [D_LOW] = "......5........5......5.....5...", [D_SLAP] = "............4...............4...", [D_SHAKE] = "3.4.3.4.3.4.3.4.3.4.3.4.3.4.3.44"}},
  /* Thunder */ {3, 32, 0.04f, {[D_KICK] = "8.........7.....8.........7..5..", [D_SLAP] = "....7.......7..3....7..3....7...", [D_TONE] = "..3..3....3..3....3..3.3..3..3.3", [D_LOW] = "......4..4............4..4......", [D_HAT] = "4.3.4.3.4.3.4.3.4.3.4.3.4.3.4.33"}}};

/* ---------------------------------------------------------------- what starts in this block */
typedef struct { uint8_t sub, on, inst, src; int16_t life; float note, vel; } vev_t;      /* life: sub-blocks until it lets go, -1 when the key does */
typedef struct { int16_t w; uint8_t k; float vel, note; } dev_t;           /* w: sub-blocks still to wait */
#define NVE 48
#define NDE 48
static vev_t ve[NVE]; static dev_t de[NDE]; static uint32_t nve, nde, nsub;
static float bend_, bendm = 1.0f;                                                       /* MELT: how far everything has sunk, in semitones; the same as a factor */
static float sub_s;                                                                      /* a tick's length in sub-blocks */
static void animal(int w, float g);
static void v_on(uint32_t sub, int inst, float note, float vel, int src, float ticks)
{
    float l = ticks * sub_s; if (inst == ANIMALS) { animal((int)note & 15, vel); return; } if (nve >= NVE) return;
    ve[nve++] = (vev_t){(uint8_t)sub, 1, (uint8_t)inst, (uint8_t)src, ticks < 0 ? (int16_t)-1 : (int16_t)(l < 1.0f ? 1.0f : l > 30000.0f ? 30000.0f : l), note, vel};
    if (src == 19 || src == 24) return;
    Z.note[Z.nn & 15u] = (uint8_t)note; Z.src[Z.nn & 15u] = (uint8_t)src; Z.nn++;
}
static void v_off(uint32_t sub, float note, int src) { if (nve < NVE) ve[nve++] = (vev_t){(uint8_t)sub, 0, 0, (uint8_t)src, 0, note, 0}; }
static void d_at(uint32_t sub, int k, float vel, float note) { if (nde < NDE) de[nde++] = (dev_t){(int16_t)sub, (uint8_t)k, vel, note}; }
static void d_on(uint32_t sub, int k, float vel) { d_at(sub, k, vel, 0); }
enum { SRC_ARP = 16, SRC_LOOP, SRC_FLUTE, SRC_BASS, SRC_TRK, SRC_LEFT = SRC_TRK + NTRK };
#define OWN(src) ((src) < SRC_FLUTE || (src) >= SRC_TRK)      /* played by a person, now or in a loop */
const uint8_t LEFT_IN[NLEFT] = {0, 27, 26, 24, 3, BASS};
/* notes that start a little later: a strum */
static struct { int16_t w; uint8_t inst, src; float note, vel; } pv[24]; static uint32_t npv;
static void v_late(uint32_t w, int inst, float note, float vel, int src) { if (!w) v_on(0, inst, note, vel, src, -1.0f); else if (npv < 24u) { pv[npv].w = (int16_t)w; pv[npv].inst = (uint8_t)inst; pv[npv].src = (uint8_t)src; pv[npv].note = note; pv[npv].vel = vel; npv++; } }
static void v_later(uint32_t sub) { uint32_t i, k = 0; for (i = 0; i < npv; i++) { if (--pv[i].w <= 0) v_on(sub, pv[i].inst, pv[i].note, pv[i].vel, pv[i].src, -1.0f); else pv[k++] = pv[i]; } npv = k; }
static void v_never(int src) { uint32_t i, k = 0; for (i = 0; i < npv; i++) if (pv[i].src != src) pv[k++] = pv[i]; npv = k; }

/* ---------------------------------------------------------------- the panel's queue */
typedef struct { uint8_t what; int8_t a; } q_t;
static q_t q[64]; static volatile uint32_t q_in, q_out;
int eng_put(int what, int a) { if (q_in - q_out >= 64u) return 0; q[q_in & 63u] = (q_t){(uint8_t)what, (int8_t)a}; eng_sync(); q_in++; return 1; }

static uint8_t held[16]; static uint8_t wnote[16], winst[16], wstep[16]; static uint32_t wtick[16]; static uint8_t wch[16][8], wci[16][8], wcn[16]; static int lastw;      /* the white keys that are down */
static uint32_t T, hold, idle_t; static float tph; static uint32_t arp_i, arp_t;                         /* T: ticks since PLAY; hold: black keys down */
static float held_t;                                                                                     /* PORTAL: seconds held */
static void creature(int f, float gain);

/* the flute that plays by itself: a phrase, the same again a little different, another one, a rest */
typedef struct { uint8_t t, len; int8_t d; } fn_t;
static fn_t mot[2][12]; static uint8_t mn[2];
static void motif(int m)
{
    static const uint8_t LEN[8] = {6, 6, 9, 12, 12, 18, 24, 30}; static const int8_t STEP[8] = {-2, -1, -1, -1, 1, 1, 2, 3};
    int n = SC_N[S.mood], t = (rnd() >> 9 & 1u) ? 0 : 6, d = n + (int)(rnd() >> 7 & 3u); mn[m] = 0;
    while (t < 66 && mn[m] < 11) {
        int l = LEN[rnd() >> 11 & 7u]; mot[m][mn[m]++] = (fn_t){(uint8_t)t, (uint8_t)l, (int8_t)d}; t += l; if ((rnd() >> 5 & 7u) == 0) t += 6;
        d += STEP[rnd() >> 13 & 7u]; if (d < n - 2) d += 3; if (d > 2 * n + 1) d -= 3;
    }
    mot[m][mn[m]++] = (fn_t){(uint8_t)t, 30, (int8_t)((rnd() >> 6 & 1u) ? n : m ? n + n - 2 : n)};
}
static const uint8_t FLT[5] = {0, 1, 11, 12, 10};      /* which flute lives where */
static void flute_tick(uint32_t sub)
{
    uint32_t bar2 = T / 96u, at = T % 96u, form = bar2 & 3u; int i, m = form == 2u;
    if (at == 0 && (bar2 & 7u) == 0) { motif(0); motif(1); }
    if (form == 3u) return;
    for (i = 0; i < mn[m]; i++) if (mot[m][i].t == at) {
        int d = mot[m][i].d; if (form == 1u && i == mn[m] - 1) d -= 1;
        if (idle_t < 30u) return;                                                        /* somebody is playing: it listens, and answers when they stop */
        v_on(sub, FLT[S.place % 5u], (float)(deg(d) + (S.place % 5u == 4 ? 0 : 12)), .62f + .2f * rf(), SRC_FLUTE, (float)mot[m][i].len * .92f);
    }
}
static uint32_t rec_from;                        /* notes that were just played in are not played again until the loop comes round */
static uint32_t rec_at[NLP + NLQ];
int eng_filled(int trk) { int i, n = 0; for (i = 0; i < S.nlp; i++) n += LP(&S, i)->t >> 6 == trk; return n; }
static void rec_note(int note, int inst, uint32_t t0, uint32_t t1)
{
    uint32_t st = ((t0 + 1u) / 3u) & 63u, ln = (t1 - t0 + 1u) / 3u, i; if (ln < 1u) ln = 1u; if (ln >= 60u) ln = 64u, st = 0;      /* held for all of the loop: it never stops */
    st |= (uint32_t)S.cur << 6; for (i = 0; i < S.nlp; i++) if (LP(&S, i)->t == st && LP(&S, i)->note == note) return;
    if (S.nlp >= NLP + NLQ) return;
    *LP(&S, S.nlp) = (lev_t){(uint8_t)st, (uint8_t)note, (uint8_t)ln, (uint8_t)inst}; rec_at[S.nlp] = T; S.nlp++; S.loopon = 1;
}
static void wipe(int trk) { int i, k = 0; for (i = 0; i < S.nlp; i++) if (trk >= 0 && LP(&S, i)->t >> 6 != trk) { *LP(&S, k) = *LP(&S, i); k++; } S.nlp = (uint8_t)k; }
/* the left hand: the five lowest keys, one note at a time, and it can stay on by itself */
static struct { uint8_t on, w, note, inst; uint32_t t; } lh;
static void left_end(void) { if (!lh.on) return; lh.on = 0; v_off(0, 0, SRC_LEFT); if (Z.rec && Z.playing) rec_note(lh.note, lh.inst, lh.t, T); }
static void left_key(int w, int on)
{
    int n; if (!on) { if (!S.keep && lh.on && lh.w == w) left_end(); return; }
    if (lh.on && S.keep && lh.w == w) { left_end(); return; }
    left_end(); n = deg(w) - 12 + 12 * S.loct; while (n < 28) n += 12; if (S.left == 5) while (n > 45) n -= 12;
    lh.on = 1; lh.w = (uint8_t)w; lh.note = (uint8_t)n; lh.inst = LEFT_IN[S.left]; lh.t = T; idle_t = 0; v_on(0, lh.inst, (float)n, .8f, SRC_LEFT, -1.0f);
}
/* the circle: everybody has a part, comes in one after the other, is never quite on the dot, and sits out a phrase now and then */
static uint32_t sits, tngn;
static void circle(uint32_t sub)
{
    static const uint32_t CORE = 1u << D_FRAME | 1u << D_BASS | 1u << D_KICK | 1u << D_BIG | 1u << D_UDU, NEXT = 1u << D_SHAKE | 1u << D_LOW | 1u << D_TNG | 1u << D_HAT;
    const dl_t *L = &DL[S.drum]; uint32_t st, i, in = T < 96u ? CORE | 1u << D_SHAKE : T < 192u ? CORE | NEXT : ~0u, late;
    if (T % 192u == 0) { sits = 0; if (T / 192u & 1u) for (i = 0; i < 2u; i++) { static const uint8_t W[8] = {D_TONE, D_LOG, D_LOW, D_SLAP, D_TNG, D_SHAKE, D_LOG, D_TONE}; sits |= 1u << W[rnd() >> 9 & 7u]; } }
    if (S.busy == 1) in &= CORE | 1u << D_SHAKE | 1u << D_LOW | 1u << D_TONE; else if (S.busy == 2) in &= CORE | 1u << D_SHAKE;
    if (T % L->tps) return;
    st = (T / L->tps) % L->n; late = sub + (st & 1u ? (uint32_t)((L->swing + (float)S.swing * .0028f) * (float)L->tps * sub_s) : 0);
    for (i = 0; i <= D_TNG; i++) if (L->p[i] && (in & ~sits) >> i & 1u) {
        char c = L->p[i][st]; float v = (float)(c - '0') * (1.0f / 9.0f); uint32_t w = late + (i == D_KICK || i == D_HAT ? 0 : rnd() >> 10 & 3u);
        if (i == D_TNG) { if (c >= 'a') { d_at(w, D_TNG + (int)(tngn++ % 3u), .34f + .16f * rf(), (float)(deg(c - 'a') + 12)); } continue; }
        if (c > '0') d_at(w, (int)i, v * v * (.8f + .4f * rf()) * (i == D_KICK ? .68f : 1.0f), .985f + .03f * rf());
        else if (i == D_TONE && rf() < .07f) d_at(w, D_TONE, .05f + .06f * rf(), 1);       /* fingers that cannot sit still */
    }
    if ((T / 48u & 3u) == 3u && T >= 192u && !(sits >> D_TONE & 1u) && rf() < ((T / 192u & 1u) ? .42f : .16f)) { static const uint8_t A[4] = {D_TONE, D_LOW, D_TONE, D_SLAP}; d_at(late + (rnd() >> 9 & 3u), A[rnd() >> 12 & 3u], .10f + .22f * rf() * (float)(T % 48u) * (1.0f / 48.0f) + .05f, .97f + .08f * rf()); }      /* somebody answers at the end of four bars */
}
static float bass_note(void) { int n = wnote[lastw]; while (n > 44) n -= 12; while (n < 33) n += 12; return (float)n; }
static void bass_tick(uint32_t sub)              /* PULSE and GROOVE: only while something is held */
{
    static const char G[17] = "9..5..8.4..7..63"; uint32_t t = Z.playing ? T + 47u : arp_t, i, n = 0; if (S.bass < 2 || S.inst == ANIMALS) return; for (i = 0; i < 16u; i++) n += held[i]; if (!n) return;
    if (S.bass == 2) { if (t % 6u == 0) v_on(sub, BASS, bass_note(), t % 12u ? .55f : .8f, SRC_BASS, 4.5f); }
    else if (t % 3u == 0) { char c = G[t % 48u / 3u]; if (c > '0') v_on(sub, BASS, bass_note() + (c == '4' || c == '6' ? 12.0f : 0), .3f + (float)(c - '0') * .06f, SRC_BASS, 2.6f); }
}
static void tick(uint32_t sub)
{
    uint32_t i;
    if (idle_t < 9999u) idle_t++;
    if (Z.playing) {
        if (S.layers & L_DRUM) circle(sub);
        if (S.layers & L_FLUTE) flute_tick(sub); else if (T % 768u == 0) { motif(0); motif(1); }
        if (T % 3u == 0) {
            uint32_t st = (T / 3u) & 63u;
            if (S.loopon) for (i = 0; i < S.nlp; i++) { const lev_t *l = LP(&S, i); int k = l->t >> 6; if ((l->t & 63u) == st && !(S.mute >> k & 1u) && !(rec_from <= i && T - rec_at[i] < 150u)) v_on(sub, l->inst, (float)(l->note + (l->inst == ANIMALS ? 0 : 12 * S.to[k])), .75f, SRC_TRK + k, (float)l->len * 3.0f + (l->len > 60 ? 2.0f : 0)); }
        }
        T++; Z.tick = T;
    }
    arp_t++; bass_tick(sub);
    if (ARPING && arp_t % (S.arp == 2 ? 3u : 6u) == 0) {
        uint32_t k[16], n = 0; for (i = 0; i < 16u; i++) if (held[i]) k[n++] = i;
        if (n) {
            uint32_t j = S.arp == 3 ? rnd() >> 8 : arp_i; int oct = S.arp == 3 ? 12 * (int)((rnd() >> 9) % 3u) : 12 * (int)((j / n) % 2u);
            if (S.arp != 3 || (rnd() >> 6 & 3u)) v_on(sub, S.inst, (float)(S.inst == ANIMALS ? (int)k[j % n] : eng_note((int)k[j % n]) + oct), arp_i % 4u ? .55f : .8f, SRC_ARP, S.arp == 3 ? 12.0f : S.arp == 2 ? 2.5f : 5.0f);
            arp_i++; idle_t = 0;
        }
    }
}
static void key(int w, int on)
{
    if (w < 0 || w > 15) return;
    if (S.left && w < 5 && !held[w]) { left_key(w, on); return; }
    if (on) {
        if (held[w]) return;
        if (!held[0] && ARPING) { uint32_t i, n = 0; for (i = 0; i < 16u; i++) n += held[i]; if (!n) { arp_i = 0; arp_t = 0xFFFFFFFFu; if (tph < .5f) tph = 1.0f; } }
        held[w] = 1; wnote[w] = (uint8_t)(S.inst == ANIMALS ? w : eng_note(w)); winst[w] = S.inst; wtick[w] = T; idle_t = 0;
        lastw = w; wcn[w] = 1; wch[w][0] = wnote[w]; wci[w][0] = S.inst;
        if (!ARPING) {
            int i, n = 1; uint32_t gap = 0; if (S.inst != ANIMALS && S.arp == CHORDS) { n = chord(wnote[w], wch[w]); gap = S.strum == 1 ? 10u : S.strum == 2 ? 42u : S.strum == 3 ? (uint32_t)(3.0f * sub_s) : 0; }
            v_never(w); for (i = 0; i < n; i++) { wci[w][i] = S.inst; v_late(gap * (uint32_t)i, S.inst, (float)wch[w][i], n > 1 ? .68f : .82f, w); }
            if (S.layer && S.inst != ANIMALS) { static const uint8_t LI[6] = {0, 0, 5, 3, 8, 24}; static const float LV[6] = {0, .62f, .34f, .60f, .62f, .55f}; int m = wnote[w], in = S.layer == 1 ? S.inst : LI[S.layer]; if (S.layer == 1) m -= n > 1 ? 24 : 12; else if (S.layer > 2) { while (m > 69) m -= 12; while (m < 53) m += 12; } while (m < 36) m += 12;
                wch[w][n] = (uint8_t)m; wci[w][n] = (uint8_t)in; v_on(0, in, (float)m, LV[S.layer], w, -1.0f); n++; }
            wcn[w] = (uint8_t)n;
        }
        if (S.bass == 1 && S.inst != ANIMALS) { v_off(0, 0, SRC_BASS); v_on(0, BASS, bass_note(), .8f, SRC_BASS, -1.0f); }
        wstep[w] = !ARPING;
    } else if (held[w]) {
        held[w] = 0; idle_t = 0; v_never(w); v_off(0, (float)wnote[w], w); { int i, n = 0; for (i = 0; i < 16; i++) n += held[i]; if (!n) v_off(0, 0, SRC_BASS); }
        if (Z.rec && Z.playing && wstep[w]) { int i; for (i = 0; i < wcn[w]; i++) rec_note(wch[w][i], wci[w][i], wtick[w], T); }
    }
}
static void all_up(void) { int i; for (i = 0; i < 16; i++) if (held[i]) { held[i] = 0; v_off(0, (float)wnote[i], i); } npv = 0; v_off(0, 0, SRC_BASS); }
static volatile uint32_t shed;
static uint8_t killall;
static float ncool = 6.0f;                       /* seconds until the next animal */
static void q_run(void)
{
    uint32_t k;
    for (k = 0; k < 24u && q_out != q_in; k++) {
        q_t e = q[q_out & 63u]; int a = e.a; q_out++;
        switch (e.what) {
        case Q_ON: key(a, 1); break;
        case Q_OFF: key(a, 0); break;
        case Q_FXON: hold |= 1u << a; if (a < F_FREEZE) creature(a, 1.0f); if (a == F_PORTAL) held_t = 0; Z.cre[Z.nc & 15u] = (uint8_t)a; Z.nc++; break;
        case Q_FXOFF: hold &= ~(1u << a); if (a == F_PORTAL && held_t > .25f) { d_on(0, D_BIG, 1.4f); d_on(0, D_KICK, 1.1f); Z.flash = 1.0f; if (held_t > 1.5f) creature(F_THUNDER, .8f); } break;
        case Q_PLAY: Z.playing = !Z.playing; if (!Z.playing) lh.on = 0; if (Z.playing) { T = 0; Z.tick = 0; tph = 1.0f; } else { Z.rec = 0; killall = 1; } break;
        case Q_REC: if (Z.rec) {
                int w, i; for (w = 0; w < 16; w++) if (held[w] && wstep[w]) { for (i = 0; i < wcn[w]; i++) rec_note(wch[w][i], wci[w][i], wtick[w], T); wstep[w] = 0; }      /* what is still held belongs to it */
                if (lh.on) { uint32_t was = S.nlp; if (S.keep) lh.t = T - 192u;      /* left on: it fills the loop */
                    left_end(); if (S.nlp > was) { const lev_t *l = LP(&S, was); int left = (int)(l->t & 63u) + l->len - (int)(T / 3u & 63u); if (left <= 0) left += 64; v_on(0, l->inst, (float)l->note, .75f, SRC_TRK + S.cur, (float)left * 3.0f + 2.0f); } }      /* the loop takes the note over */
                Z.rec = 0; rec_from = 255u; if (eng_filled(S.cur)) for (i = 0; i < NTRK; i++) if (!eng_filled(i)) { S.cur = (uint8_t)i; break; }      /* the next one goes on the next empty layer */
            } else { Z.rec = 1; rec_from = S.nlp; S.loopon = 1; if (!Z.playing) { Z.playing = 1; T = 0; Z.tick = 0; tph = 1.0f; } } break;
        case Q_CLEAR: wipe(a); rec_from = Z.rec ? S.nlp : 255u; if (a < 0) { S.cur = 0; S.mute = 0; } for (a = a < 0 ? 0 : a; a < NTRK; a++) { v_off(0, 0, SRC_TRK + a); if (S.nlp) break; } break;
        case Q_MUTE: S.mute ^= (uint8_t)(1u << (a & 3)); if (S.mute >> (a & 3) & 1u) v_off(0, 0, SRC_TRK + (a & 3)); break;
        case Q_LEFT: left_end(); break;
        case Q_LOAD: all_up(); { int i; for (i = 0; i <= NTRK; i++) v_off(0, 0, SRC_TRK + i); } lh.on = 0; S = S_in; Z.rec = 0; rec_from = 255u; break;
        case Q_QUIET: all_up(); if (a) left_end(); break;
        case Q_CALL: ncool = 0; break;
        }
    }
}

/* ---------------------------------------------------------------- the voices (one job) */
typedef struct {
    uint8_t on, gate, inst, src; int16_t life; float note, from, vel, e, e2, t, bright, pan, lf; float p[4]; svf_t f[3]; uint32_t seed, w; float klen, kz; uint32_t age;
} voice_t;
static voice_t vo[NV + 1]; static float ks[NV + 1][KS] PLAT_POOL; static uint32_t vage; static float last_note = 57.0f;
static float sL[MAXN] PLAT_POOL, sR[MAXN] PLAT_POOL;
/* attack, how fast it falls to sustain, sustain, release: seconds; loudness */
typedef struct { float a, d, s, r, g, send; } ins_t;
static const ins_t IN[NINST + 1] = {
    {.035f, .6f, .85f, .30f, .30f, 0}, {.05f, .8f, .85f, .38f, .25f, 0}, {.07f, .7f, .85f, .45f, .30f, 0}, {.45f, 2.0f, .8f, 1.6f, .20f, 0}, {.004f, .45f, .40f, .24f, .25f, 0},
    {.002f, 1.6f, .0f, 1.2f, .27f, 0}, {.006f, .8f, .7f, .42f, .22f, 0}, {.003f, 1.4f, .4f, .3f, .85f, 0}, {.22f, 1.5f, .85f, .9f, .42f, 0}, {.001f, 9.0f, 1.0f, .35f, .5f, 0},
    {.02f, .5f, .8f, .26f, .20f, 0}, {.07f, .9f, .85f, .42f, .36f, 0}, {.012f, .5f, .6f, .36f, .30f, 0},
    {.002f, 2.2f, 0, 1.6f, .34f, 0}, {.003f, 1.8f, .18f, .5f, .32f, 0}, {.002f, .45f, .10f, .7f, .30f, 0}, {.012f, .8f, .8f, .46f, .24f, 0}, {.05f, 1.0f, .9f, .9f, .26f, 0}, {.01f, 1, 1, .1f, 0, 0}, 
    /* guitar, thumb piano, harp, marimba, lute, chant, high chant, throat, drone */
    {.001f, 9, 1, 1.5f, .86f, 0}, {.001f, 1.2f, 0, 1.4f, .42f, 0}, {.001f, 9, 1, 2.6f, .80f, 0}, {.001f, .8f, 0, .8f, .46f, 0}, {.001f, 9, 1, .9f, .84f, 0},
    {.03f, .8f, .85f, .24f, .62f, 0}, {.04f, .8f, .85f, .28f, .66f, 0}, {.22f, 1, .9f, .7f, .50f, 0}, {1.0f, 2, 1, 2.4f, .34f, 0}, {.006f, .7f, .7f, .10f, .46f, 0}};
/* the plucked ones: where the string is plucked, how hard, the finger's noise, how bright it stays, seconds it rings (at A), the body */
static const float PK[3][6] = {{.17f, .60f, .10f, .76f, 6.0f, 1.1f}, {.30f, .34f, .04f, .82f, 8.0f, .35f}, {.10f, .95f, .16f, .90f, 4.0f, .7f}};
#define PLK(in) ((in) == 19 ? 0 : (in) == 21 ? 1 : 2)
#define STR(in) ((in) == 9 || (in) == 19 || (in) == 21 || (in) == 23)
static uint32_t syl;                             /* the chant's next syllable */
static float lfoT;                               /* seconds, for all the slow things */
static float jobtrip, jobcut, jobroot[4], jobdrone, jobflute, jobsyn, jpoly = 1.0f, jobfin, jobfout, jobtv[NTRK + 1]; static uint32_t jobsubs;
static void vstart(voice_t *v, const vev_t *e)
{
    int i; v->on = v->gate = 1; v->inst = e->inst; v->src = e->src; v->life = e->life; v->note = e->note; v->vel = e->vel; v->from = (e->inst == 2 || e->inst == 16) && S.arp != CHORDS && e->src < SRC_ARP ? last_note : e->note; v->e = v->on && v->e > .3f ? .3f : 0; v->e2 = 1.0f; v->t = 0; v->age = ++vage; v->seed = vage * 2654435761u;
    v->pan = .5f + .22f * sn(e->note * .37f); v->lf = e->note * .13f;
    for (i = 0; i < 4; i++) v->p[i] = (float)i * .23f; for (i = 0; i < 3; i++) v->f[i].a = v->f[i].b = 0;
    if (OWN(e->src)) last_note = e->note;
    if (e->inst == 24 || e->inst == 25) { v->w = syl++; v->kz = 1; } if (e->inst == 26) v->kz = 8.0f;
    if (STR(v->inst) && v->inst != 9) {          /* never plucked twice in quite the same way */
        const float *q = PK[PLK(v->inst)]; float *b = ks[v - vo], f = hz(e->note), pk = q[0] * (1.0f + .22f * nz(&v->seed)), z = 0, c = fm_clampf(q[1] * (.45f + .9f * e->vel), .15f, 1), n; int j; v->vel *= 1.0f + .10f * nz(&v->seed);
        v->klen = SR / f; while (v->klen > KS - 6) v->klen *= .5f; n = v->klen; v->lf = fm_exp2f(-9.97f * n / SR / (q[4] * fm_exp2f((57.0f - e->note) * (1.0f / 22.0f)))); v->klen = n - (1.0f - q[3]) / q[3]; v->w = 0; v->kz = 0;
        for (j = 0; j < 2; j++) for (i = 0; i < KS; i++) { float k = (float)(i - KS + (int)n) / n, x = k < 0 ? 0 : (k < pk ? 1.0f - pk : -pk) + q[2] * nz(&v->seed); if (j) { z += (x - z) * c; b[i] = z; } else if (i > KS - 60) z += (x - z) * c; }
    }
    if (v->inst == 9) {
        float *b = ks[v - vo], z = 0, f = hz(e->note), c = fm_clampf(.25f + e->vel * .5f, 0, 1); v->klen = SR / f - .5f; while (v->klen > KS - 3) v->klen *= .5f; v->w = 0; v->kz = 0;
        for (i = 0; i < KS; i++) { z += (nz(&v->seed) - z) * c; { float k = (float)(i - KS + 1 + (int)v->klen) / v->klen; b[i] = k < 0 ? 0 : (k < .22f ? k / .22f : (1.0f - k) / .78f) * 1.1f - .55f + .45f * z; } }
    }
}
static void vrender(voice_t *v, float *L, float *R)
{
    const ins_t *I = &IN[v->inst]; int i; float bd = bend_ + jobtrip * jobtrip * .14f * sn(lfoT * .37f), g = I->g * v->vel * jpoly * fm_clampf(fm_exp2f((62.0f - v->note) * (1.0f / 42.0f)), .6f, 1.2f), note = v->note, f, d, ca, cd, tgt, dt = SUB / SR, pl, pr, cut = jobcut * (.6f + .5f * v->vel);
    if (v->life > 0 && --v->life == 0) v->gate = 0;
    g *= v->src == SRC_FLUTE ? jobflute : v->src >= SRC_TRK ? jobtv[v->src - SRC_TRK] : jobsyn; v->t += dt; v->from += (note - v->from) * .06f;
    { float fi = OWN(v->src) ? jobfin : 0, fo = OWN(v->src) ? jobfout : 0; ca = 1.0f - fm_expf(-1.0f / ((I->a + fi * fi * 1.4f) * SR * .5f)); cd = 1.0f - fm_expf(-1.0f / (I->d * (1.0f + 2.0f * fo) * SR)); { float cr = 1.0f - fm_expf(-1.0f / (I->r * (1.0f + 9.0f * fo * fo) * SR * .6f)); if (!v->gate) ca = cr; } }
    v->e2 += (I->s - v->e2) * fm_minf(1.0f, cd * SUB); tgt = v->gate ? v->e2 : 0;
    pl = 1.0f - v->pan; pr = v->pan; pl *= 1.4f * g; pr *= 1.4f * g;
#define ENV() (v->e += (tgt - v->e) * ca)
    switch (v->inst) {
    case 0: case 1: case 10: case 11: case 12: { /* the flutes: a few sines, breath, a scoop up into the note, vibrato that comes in late */
        /* cedar, spirit, bone whistle, river (low), pan pipes: octave, 2nd, 3rd, breath, the puff at the start, the second pipe and how loud, vibrato, scoop */
        static const float FL[5][9] = {{0, .30f, .16f, .30f, .9f, 1.0025f, .2f, .16f, .9f}, {0, .16f, .05f, .55f, .9f, .5f, .28f, .16f, .9f}, {12, .10f, .03f, .22f, .5f, 1.006f, .12f, .32f, 2.2f}, {-12, .42f, .22f, .75f, 1.2f, 1.003f, .3f, .12f, 1.2f}, {0, .08f, .26f, .60f, 2.6f, 1.0015f, .1f, .05f, .25f}};
        const float *q = FL[v->inst > 1 ? v->inst - 8 : v->inst]; float vib = fm_clampf((v->t - .3f) * 1.6f, 0, 1), am = 1.0f + vib * .12f * sn(v->t * 5.1f), h2 = q[1], h3 = q[2], br = q[3] + q[4] * fm_expf(-v->t * 22.0f); svc_t c;
        f = hz(note + q[0] + bd + vib * q[7] * sn(v->t * 5.1f + .2f) - q[8] * fm_expf(-v->t * 26.0f)); d = f / SR; c = svc(f * 2.0f, 2.2f); h2 *= fm_clampf(jobcut / 2500.0f, .4f, 1.5f); h3 *= fm_clampf(jobcut / 2500.0f, .2f, 1.8f);
        { float q0 = v->p[0], q1 = v->p[1], d1 = d * q[5];
          for (i = 0; i < SUB; i++) { float e = ENV() * am, x; q0 = wrap(q0 + d); q1 = wrap(q1 + d1); x = sn(q0) + h2 * sn(2.0f * q0) + h3 * sn(3.0f * q0) + q[6] * sn(q1) + br * bp(&v->f[0], &c, nz(&v->seed)); x *= e; L[i] += x * pl; R[i] += x * pr; }
          v->p[0] = q0; v->p[1] = q1; } break; }
    case 2: {                                    /* the howl: slides from note to note, a throat that opens */
        float vib = fm_clampf((v->t - .25f) * 1.5f, 0, 1), o = fm_expf(-v->t * 5.0f); svc_t c, c2;
        f = hz(v->from + bd - 4.0f * fm_expf(-v->t * 9.0f) + vib * .16f * sn(v->t * 4.7f)); d = f / SR; c = svc(f * (1.4f + 1.2f * (1.0f - o)) * fm_clampf(cut / 2200.0f, .5f, 3.0f), 1.2f); c2 = svc(1100.0f + 500.0f * vib, 4.0f);
        { float q0 = v->p[0]; for (i = 0; i < SUB; i++) { float e = ENV(), x, s; q0 = wrap(q0 + d); s = .16f * saw(q0, d) + .9f * sn(q0) + (.12f + .10f * vib) * sn(2.0f * q0) + .05f * nz(&v->seed); x = lp(&v->f[0], &c, s) + .30f * bp(&v->f[1], &c2, s); x *= e; L[i] += x * pl; R[i] += x * pr; } v->p[0] = q0; } break; }
    case 3: {                                    /* northern lights: four saws that drift apart, a filter that breathes */
        float d0, d1, d2, d3, w = .05f + .06f * jobtrip; svc_t c = svc(cut * (.55f + .35f * sn(lfoT * .11f + v->lf)) + 180.0f, 1.3f);
        f = hz(note + bd) / SR; d0 = f * (1 + .06f * w); d1 = f * (1 - .055f * w); d2 = f * 2.0f * (1 + .04f * w); d3 = f * 2.0f * (1 - .045f * w);
        for (i = 0; i < SUB; i++) { float e = ENV(), a, b; v->p[0] = wrap(v->p[0] + d0); v->p[1] = wrap(v->p[1] + d1); v->p[2] = wrap(v->p[2] + d2); v->p[3] = wrap(v->p[3] + d3);
            a = saw(v->p[0], d0) + .45f * saw(v->p[2], d2); b = saw(v->p[1], d1) + .45f * saw(v->p[3], d3); L[i] += lp(&v->f[0], &c, a) * e * g; R[i] += lp(&v->f[1], &c, b) * e * g; } break; }
    case 4: {                                    /* the snake: a saw and a filter that bites */
        svc_t c = svc(cut * (.18f + 1.5f * fm_expf(-v->t * 6.0f) + .15f * sn(lfoT * .23f)), 7.0f); d = hz(note - 12.0f + bd) / SR;
        for (i = 0; i < SUB; i++) { float e = ENV(), x; v->p[0] = wrap(v->p[0] + d); v->p[1] = wrap(v->p[1] + d * .5f); x = saw(v->p[0], d) + (v->p[1] < .5f ? .35f : -.35f); x = sat(1.5f * lp(&v->f[0], &c, x)) * e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 5: {                                    /* crystal: bells, one sine shaking another */
        float ix = (.35f + .4f * fm_clampf(jobcut / 2500.0f, .2f, 2.0f)) * fm_expf(-v->t * 2.6f), ix2 = .3f * fm_expf(-v->t * 14.0f), tr = .5f + .32f * sn(v->t * 4.3f + v->lf); d = hz(note + 12.0f + bd) / SR; pl = 1.5f * g * (1.0f - tr); pr = 1.5f * g * tr;
        for (i = 0; i < SUB; i++) { float e = ENV(), x; v->p[0] = wrap(v->p[0] + d); v->p[1] = wrap(v->p[1] + d * 2.003f); v->p[2] += d * 3.5f; if (v->p[2] >= 1) v->p[2] -= (float)(int32_t)v->p[2]; x = sn(v->p[0] + 1.0f + ix * .3f * sn(v->p[1]) + ix2 * .3f * sn(v->p[2])) + .4f * sn(v->p[0] * .5f + .25f * ix * sn(v->p[0])); x *= e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 6: {                                    /* liquid: the filter wobbles in time with the drums */
        float r = (float)(Z.playing ? T : arp_t) * (1.0f / 8.0f) + tph * .125f, w = .5f + .5f * sn(r + .75f); svc_t c = svc(cut * (.12f + 1.5f * w * w), 4.5f); d = hz(note - 12.0f + bd) / SR;
        for (i = 0; i < SUB; i++) { float e = ENV(), x; v->p[0] = wrap(v->p[0] + d); v->p[1] = wrap(v->p[1] + d * 1.007f); x = (v->p[0] < .5f ? .6f : -.6f) + .7f * saw(v->p[1], d); x = sat(1.2f * lp(&v->f[0], &c, x)) * e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 7: {                                    /* the mouth harp: one low string, and a mouth that picks out its overtones */
        float o = .5f + .5f * sn(v->t * (1.3f + .4f * sn(v->lf)) + .75f + v->lf); svc_t c = svc((500.0f + 2100.0f * o) * fm_clampf(jobcut / 2500.0f, .5f, 1.8f), 9.0f), c2 = svc((1500.0f + 1500.0f * (1 - o)), 8.0f); d = hz(note - 24.0f + bd) / SR; while (d * SR < 50.0f) d *= 2.0f;
        for (i = 0; i < SUB; i++) { float e = ENV(), s, x; v->p[0] = wrap(v->p[0] + d); s = saw(v->p[0], d); x = .12f * lp(&v->f[2], &c2, s) + 2.6f * bp(&v->f[0], &c, s) + 1.2f * bp(&v->f[1], &c2, s); x = sat(x) * e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 8: {                                    /* ghost choir: saws through a mouth that moves from oo to ah */
        float o = .5f + .5f * sn(lfoT * .13f + v->lf), b = fm_clampf(jobcut / 2500.0f, .6f, 1.5f); svc_t c0 = svc((350.0f + 400.0f * o) * b, 5.0f), c1 = svc((800.0f + 400.0f * o) * b, 7.0f), c2 = svc(2600.0f * b, 7.0f); float vb = .12f * sn(v->t * 4.7f); d = hz(note + bd + vb) / SR;
        for (i = 0; i < SUB; i++) { float e = ENV(), s, x; v->p[0] = wrap(v->p[0] + d * 1.004f); v->p[1] = wrap(v->p[1] + d * .996f); s = saw(v->p[0], d) + saw(v->p[1], d) + .15f * nz(&v->seed); x = 1.1f * bp(&v->f[0], &c0, s) + .8f * bp(&v->f[1], &c1, s) + .3f * bp(&v->f[2], &c2, s); x *= e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 13: {                                   /* the handpan: a dented steel note, its octave and its twelfth */
        float k2 = .55f * fm_expf(-v->t * 1.7f), k3 = .38f * fm_expf(-v->t * 3.6f) * fm_clampf(jobcut / 2500.0f, .4f, 1.7f), nn = .8f * v->vel * fm_expf(-v->t * 85.0f); svc_t c = svc(1100.0f, 1.0f); d = hz(note + bd) / SR;
        for (i = 0; i < SUB; i++) { float e = ENV(), x, y; v->p[0] = wrap(v->p[0] + d); v->p[1] = wrap(v->p[1] + d * 2.004f); v->p[2] = wrap(v->p[2] + d * 2.997f); x = sn(v->p[0]) + nn * lp(&v->f[0], &c, nz(&v->seed)); y = k2 * sn(v->p[1]); x += k3 * sn(v->p[2]); L[i] += (x + y * 1.3f) * e * pl; R[i] += (x + y * .7f) * e * pr; } break; }
    case 14: {                                   /* dream keys: an electric piano that sways from side to side */
        float ix = (.10f + .22f * v->vel * fm_expf(-v->t * 2.2f)) * fm_clampf(jobcut / 2500.0f, .3f, 1.8f), ti = .22f * v->vel * fm_expf(-v->t * 16.0f), tr = .5f + .28f * sn(v->t * 3.1f); d = hz(note + bd + .05f * sn(v->t * .9f + v->lf)) / SR; if (d * 7.0f > .4f) ti = 0; pl = 1.5f * g * (1 - tr); pr = 1.5f * g * tr;
        for (i = 0; i < SUB; i++) { float e = ENV(), x; v->p[0] = wrap(v->p[0] + d); v->p[1] = wrap(v->p[1] + d * 1.003f); x = sn(v->p[0] + 1.0f + ix * sn(v->p[0])) + .5f * sn(v->p[1] + 1.0f + ix * .6f * sn(2.0f * v->p[1])) + ti * sn(7.0f * v->p[0]); x *= e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 15: {                                   /* firefly: a bright pluck that closes at once, wide */
        svc_t c = svc(cut * (.16f + 2.0f * fm_expf(-v->t * 8.5f)) + 120.0f, 2.6f); float d1; d = hz(note + 12.0f + bd) / SR; d1 = d * 1.008f;
        for (i = 0; i < SUB; i++) { float e = ENV(), a, b, m; v->p[0] = wrap(v->p[0] + d); v->p[1] = wrap(v->p[1] + d1); v->p[2] = wrap(v->p[2] + d * .5f); m = .5f * sn(v->p[2]); a = saw(v->p[0], d) + m; b = saw(v->p[1], d1) + m; L[i] += lp(&v->f[0], &c, a) * e * g; R[i] += lp(&v->f[1], &c, b) * e * g; } break; }
    case 16: {                                   /* cosmic lead: glides from note to note, a pulse that breathes */
        float vib = fm_clampf((v->t - .35f) * 1.4f, 0, 1), w = .5f + .32f * sn(v->t * .55f + v->lf); svc_t c = svc(cut * (.55f + .9f * fm_expf(-v->t * 3.0f) + .25f * sn(lfoT * .17f)) + 200.0f, 2.8f); d = hz(v->from + bd + vib * .22f * sn(v->t * 5.4f)) / SR;
        for (i = 0; i < SUB; i++) { float e = ENV(), x, q; v->p[0] = wrap(v->p[0] + d); v->p[1] = wrap(v->p[1] + d * .497f); q = wrap(v->p[0] + w); x = .7f * (saw(v->p[0], d) - saw(q, d)) + .5f * saw(v->p[0], d) + .55f * sn(v->p[1]); x = sat(1.1f * lp(&v->f[0], &c, x)) * e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 17: {                                   /* pulse: hold it, and it dances with the drums */
        static const float G[8] = {1, .15f, .55f, .25f, .85f, .12f, .7f, .4f}; float rr_ = ((float)((Z.playing ? T : arp_t) % 24u) + tph) * (1.0f / 3.0f), fr = rr_ - (float)(int32_t)rr_, tg = G[(int32_t)rr_ & 7] * (1.0f - .75f * fr), d0, d1; svc_t c = svc(cut * (.25f + 1.1f * v->klen) + 150.0f, 1.8f); d = hz(note + bd) / SR; d0 = d * 1.004f; d1 = d * .996f; if (v->t < .003f) v->klen = tg;
        for (i = 0; i < SUB; i++) { float e = ENV(), a, b, o; v->klen += (tg - v->klen) * .006f; v->p[0] = wrap(v->p[0] + d0); v->p[1] = wrap(v->p[1] + d1); v->p[2] = wrap(v->p[2] + d * .5f); e *= v->klen; o = .6f * sn(v->p[2]); a = saw(v->p[0], d0) + o; b = saw(v->p[1], d1) + o; L[i] += lp(&v->f[0], &c, a) * e * g * 1.5f; R[i] += lp(&v->f[1], &c, b) * e * g * 1.5f; } break; }
    case BASS: {                                 /* the bass: round, with enough overtones for a small speaker */
        svc_t c = svc(260.0f + 900.0f * fm_expf(-v->t * 9.0f), 1.1f); d = hz(note + bend_) / SR; pl = pr = .8f * g;
        for (i = 0; i < SUB; i++) { float e = ENV(), x; v->p[0] = wrap(v->p[0] + d); x = sn(v->p[0]) + .34f * sn(2.0f * v->p[0]) + .5f * lp(&v->f[0], &c, saw(v->p[0], d)); x = sat(1.2f * x) * e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 19: case 21: case 23: {                 /* guitar, harp, lute: a string, a finger and a wooden body */
        const float *q = PK[PLK(v->inst)]; float *b = ks[v - vo], ln = fm_clampf(v->klen * fm_exp2f(-bd * (1.0f / 12.0f)), 8.0f, KS - 3.0f), br = q[3], fr, bo = q[5], dm = v->lf; uint32_t li = (uint32_t)ln; svc_t c0 = svc(108.0f, 3.0f), c1 = svc(228.0f, 4.0f), c2 = svc(jobcut * 2.2f + 600.0f, .8f); fr = ln - (float)li;
        for (i = 0; i < SUB; i++) { uint32_t r0 = v->w + KS - li, r1; float a, e = ENV(); if (r0 >= KS) r0 -= KS; r1 = r0 ? r0 - 1u : KS - 1u; a = b[r0] + (b[r1] - b[r0]) * fr; v->kz += (a - v->kz) * br; b[v->w] = v->kz * dm; if (++v->w >= KS) v->w = 0; a = lp(&v->f[2], &c2, a); a = (a + bo * (.5f * bp(&v->f[0], &c0, a) + .4f * bp(&v->f[1], &c1, a))) * e; L[i] += a * pl; R[i] += a * pr; } break; }
    case 20: case 22: {                          /* thumb piano, marimba: a bar that rings, two overtones that are soon gone, the touch */
        static const float MB[2][8] = {{2.0f, .22f, 5.0f, 5.42f, .30f, 26, 2600, .9f}, {3.93f, .34f, 9.0f, 9.4f, .10f, 34, 900, 1.5f}}; const float *q = MB[v->inst == 22]; float up = fm_exp2f((v->note - 60.0f) * (1.0f / 30.0f)), k1 = fm_expf(-v->t * 1.1f * up), k2 = q[1] * fm_expf(-v->t * q[2] * up), k3 = q[4] * v->vel * fm_clampf(jobcut / 2500.0f, .4f, 1.7f) * fm_expf(-v->t * q[5]), nn = q[7] * v->vel * fm_expf(-v->t * 160.0f); svc_t c = svc(q[6], 1.2f); d = hz(note + (v->inst == 20 ? 12.0f : 0) + bd) / SR; if (d * q[3] > .42f) k3 = 0; if (d * q[0] > .42f) k2 = 0;
        for (i = 0; i < SUB; i++) { float e = ENV(), x; v->p[0] = wrap(v->p[0] + d); v->p[1] = wrap(v->p[1] + d * q[0]); v->p[2] = wrap(v->p[2] + d * q[3]); x = (k1 * sn(v->p[0]) + k2 * sn(v->p[1]) + k3 * sn(v->p[2]) + nn * bp(&v->f[0], &c, nz(&v->seed))) * e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 24: case 25: {                          /* the chant: three people on one note, made-up syllables, a push on every beat */
        static const float VW[5][3] = {{720, 1150, 2500}, {500, 1750, 2500}, {330, 2100, 2900}, {520, 880, 2450}, {350, 780, 2300}}; static const uint8_t SY[6][2] = {{1, 2}, {2, 0}, {3, 4}, {4, 1}, {0, 0}, {2, 3}};
        const float *A = VW[SY[v->w % 6u][0]], *B = VW[SY[v->w % 6u][1]]; float m = fm_clampf((v->t - .05f) * 5.0f, 0, 1), hi = v->inst == 25 ? 1.18f : 1.0f, vib = fm_clampf((v->t - .35f) * 1.5f, 0, 1), ph_ = ((float)((Z.playing ? T : arp_t) % 12u) + tph) * (1.0f / 12.0f), am, h = .55f * fm_expf(-v->t * 30.0f) + .035f, no = note + (v->inst == 25 ? 12.0f : 0) + bd - 1.9f * fm_expf(-v->t * 13.0f) - (v->gate ? 0 : 1.2f), d1, d2; svc_t c0, c1, c2; m = m * m * (3 - 2 * m);
        am = 1.0f - .34f * fm_clampf((v->t - .3f) * 2.0f, 0, 1) * ph_; v->kz += (am - v->kz) * .12f; am = v->kz;
        c0 = svc((A[0] + (B[0] - A[0]) * m) * hi, 5.0f); c1 = svc((A[1] + (B[1] - A[1]) * m) * hi, 8.0f); c2 = svc((A[2] + (B[2] - A[2]) * m) * hi, 8.0f);
        d = hz(no + vib * .16f * sn(v->t * 5.1f + v->lf)) / SR; d1 = hz(no + .13f * sn(v->t * .7f + v->lf) + vib * .14f * sn(v->t * 4.6f) + .07f) / SR; d2 = hz(no - .11f + .12f * sn(v->t * .53f + v->lf * 2.0f) + vib * .18f * sn(v->t * 5.7f)) / SR;
        for (i = 0; i < SUB; i++) { float e = ENV() * am, s, x; v->p[0] = wrap(v->p[0] + d); v->p[1] = wrap(v->p[1] + d1); v->p[2] = wrap(v->p[2] + d2); s = saw(v->p[0], d) + .8f * saw(v->p[1], d1) + .8f * saw(v->p[2], d2) + h * 2.0f * nz(&v->seed); x = .95f * bp(&v->f[0], &c0, s) + .75f * bp(&v->f[1], &c1, s) + .30f * bp(&v->f[2], &c2, s) + .22f * sn(v->p[0]); x = sat(1.1f * x) * e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 26: {                                   /* throat song: one deep voice, and a whistle that walks over its overtones */
        static const uint8_t HN[8] = {8, 9, 10, 12, 10, 9, 8, 6}; float nn = note - 12.0f, w; svc_t c0, c1, c2; while (nn > 52.0f) nn -= 12.0f; while (nn < 33.0f) nn += 12.0f; d = hz(nn + bd + .06f * sn(v->t * 4.1f) - 1.2f * fm_expf(-v->t * 14.0f)) / SR; w = HN[(uint32_t)(v->t * .9f + v->lf) & 7u]; v->kz += (w - v->kz) * .02f;
        c0 = svc(420.0f, 2.2f); c1 = svc(d * SR * v->kz, 22.0f); c2 = svc(d * SR * v->kz, 14.0f);
        for (i = 0; i < SUB; i++) { float e = ENV(), s, x; v->p[0] = wrap(v->p[0] + d); s = saw(v->p[0], d) + .10f * nz(&v->seed); x = .8f * lp(&v->f[0], &c0, s) + 1.9f * bp(&v->f[2], &c2, bp(&v->f[1], &c1, s) * 1.6f); x = sat(x) * e; L[i] += x * pl; R[i] += x * pr; } break; }
    case 27: {                                   /* the drone: a deep string with its fifth and its octave, always moving */
        float mo = .5f + .5f * sn(lfoT * .09f + v->lf), d1, d2, d3; svc_t c = svc((260.0f + 620.0f * mo) * fm_clampf(jobcut / 2500.0f, .4f, 2.6f), 1.8f), c2 = svc((880.0f - 560.0f * mo) * fm_clampf(jobcut / 2500.0f, .4f, 2.6f), 1.8f); d = hz(note + bd) / SR; d1 = d * 1.0035f; d2 = d * 1.4966f; d3 = d * 2.004f;
        for (i = 0; i < SUB; i++) { float e = ENV(), a, b, o; v->p[0] = wrap(v->p[0] + d); v->p[1] = wrap(v->p[1] + d1); v->p[2] = wrap(v->p[2] + d2); v->p[3] = wrap(v->p[3] + d3); o = .55f * sn(v->p[0]); a = saw(v->p[0], d) + .45f * saw(v->p[2], d2); b = saw(v->p[1], d1) + .35f * saw(v->p[3], d3); L[i] += (lp(&v->f[0], &c, a) + o) * e * g; R[i] += (lp(&v->f[1], &c2, b) + o) * e * g; } break; }
    default: {                                   /* the sky string: a plucked one */
        float *b = ks[v - vo], ln = v->klen * fm_exp2f(-bd / 12.0f), damp = v->gate ? .9975f : .985f, br = fm_clampf(.35f + .25f * jobcut / 2500.0f, .3f, .85f); uint32_t li; float fr; ln = fm_clampf(ln, 8.0f, KS - 3.0f); li = (uint32_t)ln; fr = ln - (float)li;
        for (i = 0; i < SUB; i++) { uint32_t r0 = v->w + KS - li, r1; float a, x, e = ENV(); if (r0 >= KS) r0 -= KS; r1 = r0 ? r0 - 1u : KS - 1u; a = b[r0] + (b[r1] - b[r0]) * fr; v->kz += (a - v->kz) * br; x = v->kz * damp; b[v->w] = x; if (++v->w >= KS) v->w = 0; a *= e; L[i] += a * pl; R[i] += a * pr; } break; }
    }
    if (v->e < .0005f && (!v->gate || I->s == 0) && v->t > .05f) { v->on = 0; v->e = 0; }
    if (STR(v->inst) && v->t > 8.0f) v->gate = 0;
}
static float dp[7], droot = 45.0f, dlev; static svf_t df[2];
static void drone(float *L, float *R, float root)
{
    int i, k; float a = jobdrone, d[7]; static const float RT[7] = {-12, 0, .09f, 7.02f, 6.95f, 12.05f, 19.0f}; svc_t c = svc((260.0f + 190.0f * sn(lfoT * .07f) + 120.0f * sn(lfoT * .19f + .3f)) * fm_clampf(jobcut / 2500.0f, .4f, 2.4f) + 120.0f, 1.6f);
    droot += (root - droot) * .02f; if (a < .001f && dlev < .001f) return;
    for (k = 0; k < 7; k++) d[k] = hz(droot + RT[k] + bend_ + jobtrip * .15f * sn(lfoT * .21f + (float)k * .3f)) / SR;
    for (i = 0; i < SUB; i++) {
        float l, r, s; dlev += (a - dlev) * .0001f; for (k = 0; k < 7; k++) dp[k] = wrap(dp[k] + d[k]);
        s = .9f * sn(dp[0]); l = saw(dp[1], d[1]) + .7f * saw(dp[3], d[3]) + .35f * saw(dp[5], d[5]); r = saw(dp[2], d[2]) + .7f * saw(dp[4], d[4]) + .35f * saw(dp[6], d[6]);
        L[i] += (lp(&df[0], &c, l) * .30f + s * .2f) * dlev; R[i] += (lp(&df[1], &c, r) * .30f + s * .2f) * dlev;
    }
}
static void voices_job(uint32_t arg)
{
    uint32_t s, i, k; (void)arg;
    for (i = 0; i < jobsubs * SUB; i++) sL[i] = sR[i] = 0;
    if (killall) for (i = 0; i <= NV; i++) if (vo[i].src >= SRC_ARP) vo[i].gate = 0;
    if (shed) { voice_t *o = 0; shed = 0; for (i = 0; i < NV; i++) if (vo[i].on && !vo[i].gate && (!o || vo[i].e < o->e)) o = &vo[i]; if (!o) for (i = 0; i < NV; i++) if (vo[i].on && (!o || vo[i].age < o->age)) o = &vo[i]; if (o) o->on = 0; }
    for (s = 0; s < jobsubs; s++) {
        for (k = 0; k < nve; k++) if (ve[k].sub == s) {
            const vev_t *e = &ve[k]; voice_t *v = 0;
            if (!e->on) { for (i = 0; i < NV; i++) if (vo[i].on && vo[i].gate && vo[i].src == e->src) vo[i].gate = 0; continue; }
            if (e->src == SRC_FLUTE) v = &vo[NV];
            else { for (i = 0; i < NV && !v; i++) if (vo[i].on && vo[i].note == e->note && vo[i].inst == e->inst && vo[i].src == e->src) v = &vo[i];      /* the same note again: its own voice */
                for (i = 0; i < NV && !v; i++) if (!vo[i].on) v = &vo[i];
                if (!v) for (i = 0; i < NV; i++) if (!vo[i].gate && (!v || vo[i].e < v->e)) v = &vo[i];
                if (!v) { float lo = 99; for (i = 0; i < NV; i++) { float q = IN[vo[i].inst].a >= .2f ? vo[i].e + 1.0f : vo[i].e * fm_expf(-vo[i].t * .8f) + (vo[i].t < .05f ? 1.0f : 0); if (q < lo) { lo = q; v = &vo[i]; } } } }      /* the faintest pluck, a drone last */
            if (e->src >= SRC_TRK && v->on && v->gate && v->src == e->src && v->note == e->note && v->inst == e->inst && IN[v->inst].a >= .2f) { v->life = e->life; continue; }      /* a long note goes round the loop without a new start */
            vstart(v, e);
        }
        { float n = 0; for (i = 0; i < NV; i++) if (vo[i].on) n += vo[i].gate ? 1.0f : fm_minf(1.0f, vo[i].e * 1.4f); jpoly += (1.0f / sqrtf_(1.0f + .30f * fm_maxf(0, n - 1.0f)) - jpoly) * .12f; }      /* more notes, each a little softer: chords stay clean */
        for (i = 0; i <= NV; i++) if (vo[i].on) vrender(&vo[i], sL + s * SUB, sR + s * SUB);
        drone(sL + s * SUB, sR + s * SUB, jobroot[s]); lfoT += SUB / SR;
    }
}

/* ---------------------------------------------------------------- the drums */
static struct { float lev, t, p, p2, p3, fq, ol, or_, rl, rr; svf_t f; } dr[ND];
/* the hand drums, as a few ringing notes of a skin and the touch of a hand: note, how far it sinks and how fast, ring; 2nd and 3rd ring: where, how loud, how short; the hand: bright, loud, short; loudness, place in the circle */
typedef struct { float f, drop, dr, d1, r2, l2, d2, r3, l3, d3, nf, nl, nd, g, pan; } skin_t;
static const skin_t SK[ND - D_FRAME] = {
    /* frame drum */ {64, .30f, 26, 3.6f, 1.59f, .32f, 7, 2.14f, .14f, 12, 420, 1.5f, 48, .80f, .50f}, /* bass */ {76, .45f, 42, 7.5f, 1.6f, .25f, 15, 2.3f, .10f, 24, 500, 1.4f, 60, .85f, .44f},
    /* low hand */ {128, .16f, 40, 8.5f, 1.52f, .34f, 15, 2.06f, .16f, 24, 900, .9f, 85, .86f, .27f}, /* open hand */ {204, .10f, 55, 12, 1.51f, .40f, 19, 2.02f, .22f, 30, 1500, .8f, 105, .80f, .70f},
    /* slap */ {318, .06f, 70, 23, 1.72f, .60f, 30, 2.84f, .42f, 42, 2900, 2.2f, 62, .62f, .62f}, /* clay pot */ {92, -.42f, 15, 8.0f, 2.7f, .16f, 17, 5.1f, .10f, 34, 700, .8f, 60, .85f, .34f},
    /* log */ {392, .03f, 80, 21, 2.41f, .30f, 38, 4.2f, .10f, 60, 1800, .5f, 150, .62f, .80f}, /* shaker */ {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, .55f, .20f},
    /* tongue drum */ {0, 0, 1, 2.3f, 2.0f, .30f, 4.2f, 3.0f, .12f, 9, 900, .35f, 90, .62f, .38f}, {0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, .52f}, {0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, .66f}}; static float pumpe, pumpb[MAXN / SUB]; static float drL[MAXN] PLAT_POOL, drR[MAXN] PLAT_POOL;
static void drums(uint32_t s, float *OL, float *OR)
{
    float L[SUB], R[SUB];
    uint32_t k; int i; const float dt = 1.0f / SR; float bm = bendm;
    uint32_t w = 0; (void)s;
    for (k = 0; k < nde; k++) { int j = de[k].k; if (de[k].w > 0) { de[k].w--; de[w++] = de[k]; continue; }
        dr[j].lev = de[k].vel; dr[j].t = 0; dr[j].p = dr[j].p2 = dr[j].p3 = 0; dr[j].rl = dr[j].ol; dr[j].rr = dr[j].or_; dr[j].fq = j >= D_TNG ? hz(de[k].note) : de[k].note;
        if (j == D_BIG || j == D_KICK || j == D_FRAME || j == D_BASS) { Z.kick = fm_minf(1.0f, .35f + de[k].vel * .8f); pumpe = fm_maxf(pumpe, fm_minf(1.0f, .3f + de[k].vel)); } else if (Z.kick < .3f) Z.kick = .3f; }
    nde = w; pumpb[s] = pumpe; pumpe *= .9872f;
    for (k = 0; k < ND; k++) if (dr[k].lev > .0001f) {
        float g = dr[k].lev, t = dr[k].t, p = dr[k].p, p2 = dr[k].p2; svf_t *f = &dr[k].f; svc_t c; float e0, f0, m; for (i = 0; i < SUB; i++) L[i] = R[i] = 0;
#define DEC(tau) fm_expf(-SUB * dt / (tau))
        switch (k) {
        case D_BIG: case D_TOM: {                /* a big skin drum: a low note that sinks, the skin's own overtone, a soft beater */
            float base = (k == D_BIG ? 58.0f : 92.0f) * bm, m0 = fm_expf(-t * 4.6f), m1 = DEC(1.0f / 4.6f), n0 = fm_expf(-t * 55.0f), n1 = DEC(1.0f / 55.0f), a = 1.0f, da = (m1 - 1.0f) / SUB, dn = (n1 - 1.0f) / SUB; c = svc(k == D_BIG ? 480.0f : 800.0f, .8f); f0 = base * (1.0f + .7f * fm_expf(-t * 28.0f)) * dt;
            m = 1.0f; for (i = 0; i < SUB; i++) { float x; p = wrap(p + f0); p2 = wrap(p2 + f0 * 1.59f); x = sn(p) * m0 * a + .45f * sn(p2) * m0 * a * m0 + 2.3f * lp(f, &c, nz(&rs_)) * n0 * m; a += da; m += dn; x = sat(1.7f * x * g) * .62f; L[i] += x; R[i] += x; } if (t > 1.6f) dr[k].lev = 0; break; }
        case D_HAND: { e0 = fm_expf(-t * 15.0f); m = DEC(1.0f / 15.0f); f0 = 205.0f * bm * (1.0f + .5f * fm_expf(-t * 60.0f)) * dt; c = svc(1500.0f, 1.2f); { float n = fm_expf(-t * 70.0f), a = 1, da = (m - 1) / SUB; for (i = 0; i < SUB; i++) { float x; p = wrap(p + f0); x = (sn(p) + .35f * sn(p * 2.0f)) * e0 * a + 1.2f * bp(f, &c, nz(&rs_)) * n; a += da; x *= g * .55f; L[i] += x * .8f; R[i] += x * 1.15f; } } if (t > .45f) dr[k].lev = 0; break; }
        case D_STICK: { e0 = fm_expf(-t * 45.0f); f0 = 1450.0f * bm * dt; m = (DEC(1.0f / 45.0f) - 1) / SUB; { float a = 1; for (i = 0; i < SUB; i++) { float x; p = wrap(p + f0); p2 = wrap(p2 + f0 * 1.47f); x = (sn(p) + .6f * sn(p2)) * e0 * a * g * .4f; a += m; L[i] += x * 1.2f; R[i] += x * .7f; } } if (t > .15f) dr[k].lev = 0; break; }
        case D_RATTLE: { float a0 = fm_minf(1.0f, t * 55.0f) * fm_expf(-t * 22.0f), t1 = t + SUB * dt, a1 = fm_minf(1.0f, t1 * 55.0f) * fm_expf(-t1 * 22.0f), st = (a1 - a0) / SUB; c = svc(5600.0f, 1.1f); for (i = 0; i < SUB; i++) { float n = nz(&rs_), x; n = n > .55f || n < -.55f ? n * 1.8f : n * .3f; x = bp(f, &c, n) * a0 * g * 1.1f; a0 += st; L[i] += x * .7f; R[i] += x * 1.2f; } if (t > .28f) dr[k].lev = 0; break; }
        case D_BELL: { e0 = fm_expf(-t * 5.0f); m = (DEC(.2f) - 1) / SUB; f0 = 2950.0f * bm * dt; { float a = 1; for (i = 0; i < SUB; i++) { float x; p = wrap(p + f0); p2 = wrap(p2 + f0 * 1.383f); x = (sn(p) * sn(p2 * 2.0f) + .5f * sn(p2)) * e0 * a * (.7f + .3f * nz(&rs_)) * g * .3f; a += m; L[i] += x * 1.1f; R[i] += x * .9f; } } if (t > 1.1f) dr[k].lev = 0; break; }
        case D_KICK: { float r = hz((float)(28 + (S.key + 10) % 12)) * bm; e0 = fm_expf(-t * 3.4f); m = (DEC(1.0f / 3.4f) - 1) / SUB; f0 = (r + 190.0f * fm_expf(-t * 42.0f)) * dt; { float a = 1; for (i = 0; i < SUB; i++) { float x; p = wrap(p + f0); x = sat(2.1f * sn(p) * e0 * a) * g * .72f; a += m; L[i] += x; R[i] += x; } } if (t > 1.5f) dr[k].lev = 0; break; }
        case D_CLAP: { float b = t < .03f ? .5f + .5f * sn(t * 90.0f) : 1.0f; e0 = b * fm_expf(-t * 17.0f); c = svc(1700.0f, .9f); for (i = 0; i < SUB; i++) { float x, y = nz(&rs_); p = wrap(p + 185.0f * bm * dt); x = 1.25f * bp(f, &c, y) + .3f * sn(p) * fm_maxf(0, 1.0f - t * 9.0f); x *= e0 * g * .75f; L[i] += x * 1.05f; R[i] += x * .95f; } if (t > .4f) dr[k].lev = 0; break; }
        case D_HAT: { e0 = fm_expf(-t * 60.0f); m = (DEC(1.0f / 60.0f) - 1) / SUB; c = svc(8200.0f, .8f); { float a = 1; for (i = 0; i < SUB; i++) { float x = hp(f, &c, nz(&rs_)) * e0 * a * g * .32f; a += m; L[i] += x * .85f; R[i] += x * 1.1f; } } if (t > .12f) dr[k].lev = 0; break; }
        case D_SHAKE: { float t1 = t + SUB * dt, a0 = fm_minf(1.0f, t * 70.0f) * fm_expf(-t * 30.0f), a1 = fm_minf(1.0f, t1 * 70.0f) * fm_expf(-t1 * 30.0f), st = (a1 - a0) / SUB; c = svc(5200.0f + 1800.0f * g, .8f); for (i = 0; i < SUB; i++) { float x = bp(f, &c, nz(&rs_)) * a0 * g * 1.5f; a0 += st; L[i] = x * 1.25f; R[i] = x * .6f; } if (t > .25f) dr[k].lev = 0; break; }
        default: {                               /* a skin, a pot, a log, a tongue of steel */
            const skin_t *M = &SK[(k >= D_TNG ? D_TNG : k) - D_FRAME]; const float h = SUB * dt; float pn = SK[k - D_FRAME].pan, p3 = dr[k].p3, a1 = fm_expf(-t * M->d1), a2 = M->l2 * fm_expf(-t * M->d2), a3 = M->l3 * fm_expf(-t * M->d3), an = M->nl * (.45f + g) * fm_expf(-t * M->nd);
            float b1 = a1 * (fm_expf(-h * M->d1) - 1) / SUB, b2 = a2 * (fm_expf(-h * M->d2) - 1) / SUB, b3 = a3 * (fm_expf(-h * M->d3) - 1) / SUB, bn = an * (fm_expf(-h * M->nd) - 1) / SUB, gl = g * M->g * (1.35f - pn), gr = g * M->g * (.35f + pn), f2, f3; int hand = an > .002f;
            f0 = (k >= D_TNG ? dr[k].fq : M->f * dr[k].fq) * bm * (1.0f + M->drop * fm_expf(-t * M->dr)) * dt; f2 = f0 * M->r2; f3 = f0 * M->r3; c = svc(M->nf * (.7f + .6f * g), .9f);
            for (i = 0; i < SUB; i++) { float x; p = wrap(p + f0); p2 = wrap(p2 + f2); p3 = wrap(p3 + f3); x = sn(p) * a1 + sn(p2) * a2 + sn(p3) * a3; if (hand) x += lp(f, &c, nz(&rs_)) * an; a1 += b1; a2 += b2; a3 += b3; an += bn; L[i] = x * gl; R[i] = x * gr; }
            dr[k].p3 = p3; if (a1 * g < .0012f) dr[k].lev = 0; }
        }
        { float ql = dr[k].rl, qr = dr[k].rr; dr[k].rl = dr[k].rr = 0; for (i = 0; i < SUB; i++) { float z = 1.0f - (float)i * (1.0f / SUB); OL[i] += L[i] += ql * z; OR[i] += R[i] += qr * z; } if (dr[k].lev > 0) { dr[k].ol = L[SUB - 1]; dr[k].or_ = R[SUB - 1]; } else dr[k].ol = dr[k].or_ = 0; }      /* struck again while it rings: the old ring fades, no click */
        dr[k].t = t + SUB * dt; dr[k].p = p; dr[k].p2 = p2;
    }
}

/* ---------------------------------------------------------------- animals and weather */
/* a throat: a note that follows a curve (semitones), some overtones, some breath. Howls, hoots, screams, chirps, grunts */
typedef struct { float dur, pts[8], h[4], vr, vd, nz_, rough, att; } cry_t;
enum { C_HOWL, C_YIP, C_EAGLE, C_HOOT, C_BIRD, C_GRUNT, C_ALIEN, C_COY, C_CAW, C_LOON, C_ELK, C_NEIGH, C_FROG, C_TOCK, C_HAWK, NCRY };
static const cry_t CRY[NCRY] = {
    {3.0f, {-10, -2.5f, 0, .2f, .3f, 0, -1.2f, -7}, {1, .55f, .22f, .10f}, 5.2f, .22f, .05f, 0, .10f},
    {1.5f, {-7, 1, 2, 0, 1.5f, 0, -3, -9}, {1, .6f, .3f, .15f}, 7.0f, .4f, .06f, 0, .05f},
    {1.1f, {-3, 1, 2, 1.5f, 0, -2, -4, -7}, {1, .5f, .35f, .2f}, 26.0f, .5f, .25f, .25f, .04f},
    {.42f, {-1.5f, 0, .2f, .2f, 0, -.3f, -1, -2.5f}, {1, .18f, .04f, 0}, 6.0f, .05f, .10f, 0, .06f},
    {.16f, {-5, 3, 6, 2, -2, 4, 7, 0}, {1, .1f, 0, 0}, 0, 0, .02f, 0, .02f},
    {.55f, {0, 2, 3, 2, 1, 0, -2, -4}, {1, .9f, .8f, .6f}, 23.0f, 1.2f, .5f, .6f, .05f},
    {3.4f, {0, 7, 3, 12, 8, 15, 5, -5}, {1, .35f, .3f, .2f}, 3.0f, .8f, .03f, .1f, .5f},
    {.34f, {-6, 2, 5, 3, 0, 4, 1, -8}, {1, .7f, .4f, .25f}, 9.0f, .5f, .08f, .1f, .02f},
    {.36f, {-2, 0, 1, 1, .5f, 0, -1, -3}, {.7f, .8f, .9f, .8f}, 47.0f, 1.1f, .8f, .7f, .02f},
    {1.9f, {0, 0, .2f, 5, 5.2f, 5, 4.6f, -1}, {1, .22f, .06f, .02f}, 5.0f, .12f, .03f, 0, .08f},
    {2.8f, {-14, -5, 3, 7, 7.2f, 7, 6, -9}, {1, .5f, .3f, .2f}, 7.0f, .18f, .12f, .08f, .12f},
    {1.5f, {3, 6, 5, 3, 1, -2, -5, -10}, {.9f, .8f, .6f, .5f}, 12.0f, 1.5f, .30f, .45f, .04f},
    {.24f, {0, 1, 2, 2, 1, 1, 0, -1}, {.6f, .9f, 1, .7f}, 31.0f, .8f, .15f, .8f, .02f},
    {.035f, {6, 2, 0, 0, 0, 0, 0, 0}, {1, .5f, .4f, .3f}, 0, 0, .5f, 0, .001f},
    {1.6f, {1, 2, 2, 1, 0, -2, -4, -8}, {1, .35f, .3f, .1f}, 34.0f, .3f, .35f, .2f, .05f}};
typedef struct { uint8_t on, c; float t, note, g, pan, p, lp; } throat_t;
#define NTH 16
static throat_t th[NTH];
static void cry(int c, float at, float note, float g, float pan)
{
    int i, b = -1; for (i = 0; i < NTH; i++) if (!th[i].on) { b = i; break; } if (b < 0) return;
    th[b] = (throat_t){1, (uint8_t)c, -at, note, g, pan, 0, 0};
}
/* a wolf: nearly a pure note with a little throat and breath in it. It climbs, may break upwards, holds and wanders, and falls away at the end; mostly heard from the hills (hwB goes to the echo and the hall) */
typedef struct { uint8_t on; float t, dur, note, g, pan, brk, p, dr, dg, am, last; svf_t f[3]; } howl_t;
#define NHW 8
static howl_t hw[NHW]; static float hwB[MAXN] PLAT_POOL;
static void howl(float at, float note, float dur, float g, float pan, float brk)
{
    int i, b = 0; howl_t z = {0}; for (i = 0; i < NHW; i++) { if (!hw[i].on) { b = i; break; } if (hw[i].last < hw[b].last) b = i; }
    z.on = 1; z.t = -at; z.dur = dur; z.note = note + .5f * rf() - .25f; z.g = g; z.pan = pan; z.brk = brk; z.dg = rf() - .5f; hw[b] = z;
}
static float ease(float x) { x = fm_clampf(x, 0, 1); return x * x * (3.0f - 2.0f * x); }
static void howls(float *L, float *R, float *B)
{
    const float dt = SUB / SR; int k, i; for (i = 0; i < SUB; i++) B[i] = 0;
    for (k = 0; k < NHW; k++) if (hw[k].on) {
        howl_t *h = &hw[k]; float x, st, a, b, f, s, ds, gl, gr; svc_t c0, c1, c2; h->t += dt; if (h->t < 0) continue; x = h->t / h->dur; if (x >= 1.0f) { h->on = 0; continue; }
        if (rf() < .012f) h->dg = rf() - .5f; h->dr += (h->dg - h->dr) * .012f; h->am += (rf() - .5f - h->am) * .05f;
        st = -8.0f * fm_expf(-h->t * (h->dur < 1 ? 16.0f : 4.6f)) + .8f * sn(x * .5f) + 1.1f * h->dr + .09f * x * sn(h->t * 4.3f + h->dr) - 6.0f * ease((x - .76f) / .24f) * ease((x - .70f) / .30f);
        if (h->brk > 0) st += h->brk * ease((h->t - .75f) / .10f) * (1.0f - ease((h->t - 1.25f) / .75f));
        a = ease(h->t / (h->dur * .16f)) * (1.0f - ease((x - .62f) / .38f)) * (.92f + .5f * h->am); b = a * a; f = hz(h->note + st + bend_) / SR; c0 = svc(780.0f + 260.0f * b, 1.8f); c1 = svc(f * SR * 2.0f, 1.4f); c2 = svc(1500.0f + 1500.0f * b, .7f);
        s = h->last; ds = (a * h->g - s) / SUB; gl = .72f * (1.3f - h->pan); gr = .72f * (.3f + h->pan);
        for (i = 0; i < SUB; i++) { float y, n = nz(&rs_); h->p = wrap(h->p + f); y = sn(h->p) + (.07f + .20f * b) * sn(2.0f * h->p) + (.02f + .12f * b) * sn(3.0f * h->p) + .05f * b * sn(4.0f * h->p) + .10f * bp(&h->f[1], &c1, n); y = lp(&h->f[2], &c2, y + .45f * bp(&h->f[0], &c0, y)); s += ds; y *= s; L[i] += y * gl; R[i] += y * gr; B[i] += y; }
        h->last = s;
    }
}
static float herd_g = 1, soft_; static float herd_t, thunder_t = 99, thunder_g, rattle_t = 99, stick_t = 99; static float rootn(int lo) { int n = lo + ((S.key + 50 - lo) % 12 + 12) % 12; return (float)n; }     /* the key's home note at or above lo */
static void creature(int f, float g)
{
    float r = rootn(62); int i;
    switch (f) {
    case F_WOLF: r = rootn(60); howl(0, r, 4.4f + 1.2f * rf(), .40f * g, .45f, rnd() >> 9 & 1u ? 4.0f : 0); howl(3.4f + rf(), r + 3.0f, 3.6f, .11f * g, .85f, 0); break;      /* and one far away answers */
    case F_PACK: r = rootn(58); howl(0, r, 5.0f, .30f * g, .5f, 0); howl(.7f, r + 7.0f, 4.2f, .20f * g, .15f, 3.0f); howl(1.3f, r - 5.0f, 4.8f, .22f * g, .85f, 0); howl(2.1f, r + 3.4f, 3.8f, .15f * g, .3f, 5.0f); howl(2.9f, r + 10.0f, 2.6f, .10f * g, .7f, 0); howl(4.2f, r + 12.0f, .5f, .08f * g, .25f, 0); howl(4.6f, r + 13.0f, .4f, .07f * g, .3f, 0); break;
    case F_BUFFALO: if (herd_t <= 0) { herd_t = 6.0f; herd_g = .62f * g; } else { herd_t = fm_maxf(herd_t, 3.5f); herd_g = fm_maxf(herd_g, .62f * g); } cry(C_GRUNT, 1.4f, 38.0f, .16f * g, .3f); cry(C_GRUNT, 3.3f, 35.0f, .14f * g, .7f); break;
    case F_EAGLE: cry(C_EAGLE, 0, 98.0f, .20f * g, .6f); cry(C_EAGLE, 1.0f, 97.0f, .13f * g, .7f); cry(C_EAGLE, 1.7f, 96.0f, .09f * g, .75f); break;
    case F_OWL: { static const float A[5] = {0, .55f, .82f, 1.5f, 2.1f}; for (i = 0; i < 5; i++) cry(C_HOOT, A[i], rootn(60), (i == 1 ? .26f : .36f) * g, .35f); break; }
    case F_THUNDER: thunder_t = 0; thunder_g = g; Z.flash = fm_maxf(Z.flash, g); break;
    case F_RATTLE: rattle_t = 0; break;
    case F_BOOM: d_on(0, D_BIG, 1.25f * g); d_on(0, D_TOM, .5f * g); break;
    }
}
/* the sixteen white keys of the Animals sound */
enum { A_WOLF, A_COYOTE, A_PACK, A_LOON, A_OWL, A_RAVEN, A_EAGLE, A_HAWK, A_BUFFALO, A_ELK, A_HORSE, A_FROG, A_PECKER, A_STICK, A_RATTLE, A_THUNDER };
static void animal(int w, float g)
{
    static const uint8_t F[16] = {F_WOLF, F_WOLF, F_PACK, 99, F_OWL, F_EAGLE, F_EAGLE, F_EAGLE, F_BUFFALO, 99, 99, 99, 99, F_RATTLE, F_RATTLE, F_THUNDER}; int i; float r = rootn(62), p = .25f + .5f * rf();
    if (F[w] < NFX) { Z.cre[Z.nc & 15u] = F[w]; Z.nc++; }
    switch (w) {
    case A_WOLF: creature(F_WOLF, g); break;       case A_PACK: creature(F_PACK, g); break;      case A_OWL: creature(F_OWL, g); break;
    case A_EAGLE: creature(F_EAGLE, g); break;     case A_BUFFALO: creature(F_BUFFALO, g); break; case A_RATTLE: creature(F_RATTLE, g); break; case A_THUNDER: creature(F_THUNDER, g); break;
    case A_COYOTE: for (i = 0; i < 4; i++) howl((float)i * .24f + .05f * rf(), r + 9.0f + 3.0f * rf(), .26f, .15f * g, p, 0); howl(1.05f, r + 12.0f, 2.0f, .19f * g, p, 4.0f); break;
    case A_LOON: cry(C_LOON, 0, r, .36f * g, p); cry(C_LOON, 2.1f, r + 5.0f, .18f * g, 1 - p); break;
    case A_RAVEN: for (i = 0; i < 3; i++) cry(C_CAW, (float)i * .5f, 71.0f, .20f * g, p); break;
    case A_HAWK: cry(C_HAWK, 0, 100.0f, .20f * g, p); break;
    case A_ELK: cry(C_ELK, 0, r + 12.0f, .24f * g, p); for (i = 0; i < 3; i++) cry(C_GRUNT, 2.9f + (float)i * .4f, 45.0f, .2f * g, p); break;
    case A_HORSE: cry(C_NEIGH, 0, 79.0f, .22f * g, p); break;
    case A_FROG: for (i = 0; i < 4; i++) cry(C_FROG, (float)i * .33f, i & 1 ? 52.0f : 48.0f, .26f * g, p); break;
    case A_PECKER: for (i = 0; i < 10; i++) cry(C_TOCK, (float)i * .062f, 81.0f, .5f * g, p); break;
    case A_STICK: stick_t = 0; break;
    }
}
static float naL[MAXN] PLAT_POOL, naR[MAXN] PLAT_POOL;
typedef struct { float wind, wq, wf, fire, water, rain, bird, alien; } nat_t;
static const nat_t NAT[NPLACE] = {      /* wind, how much it whistles, its note, fire, water, rain, birds, spirits */
    {.12f, .8f, 260, 1.0f, 0, 0, 0, 0}, {.6f, 3.0f, 620, 0, 0, 0, 0, .25f}, {.55f, .8f, 450, 0, 0, 0, .8f, 0}, {.55f, 5.0f, 520, 0, 0, 0, .3f, 0},
    {.8f, 2.2f, 480, 0, 0, 0, 0, 0}, {.15f, .8f, 400, 0, 1.0f, 0, 1.0f, 0}, {.7f, 1.2f, 350, 0, 0, 1.0f, 0, 0}, {.3f, 8.0f, 700, 0, .15f, 0, 0, 1.0f},
    {.8f, 4.0f, 700, 0, .25f, 0, .1f, .1f}, {.6f, 6.0f, 430, 0, 0, 0, .1f, .2f}, {.35f, .8f, 520, 0, .3f, 0, 1.0f, 0}};
static nat_t N; static svf_t wf[2], rf_[2], hf[3], tf[2]; static float nT, crack[4], brown, brown2, hoof[4], hoofp[4], hooff[4];
static struct { float p, f, df, e, d, pan; } blip[8];
static void add_blip(float f, float df, float e, float tau, float pan) { int i, b = 0; for (i = 1; i < 8; i++) if (blip[i].e < blip[b].e) b = i; blip[b].p = 0; blip[b].f = f; blip[b].df = df; blip[b].e = e; blip[b].d = 1.0f - 1.0f / (tau * SR); blip[b].pan = pan; }
static void nature(float *L, float *R)
{
    const float dt = SUB / SR; int i, k; float on = (S.layers & L_NATURE) ? 1.0f : 0, night = S.tod >= 5 ? 1.0f : S.tod == 0 || S.tod == 4 ? .4f : 0, day = S.tod <= 3 ? 1.0f : 0; const nat_t *W = &NAT[S.place];
    nT += dt; if (nT > 4000.0f) nT -= 4000.0f;
    { float *a = (float *)&N; const float *b = (const float *)W; for (k = 0; k < (int)(sizeof N / 4); k++) a[k] += (b[k] * (k == 1 || k == 2 ? 1.0f : on) - a[k]) * .004f; }       /* one place melts into the next */
    if (N.wind > .004f) {                        /* wind */
        float gu = .55f + .45f * sn(nT * .071f) * sn(nT * .113f + .3f), f = N.wf * (1.0f + .5f * sn(nT * .053f + .1f) + .25f * sn(nT * .171f)); svc_t c = svc(f, N.wq), c2 = svc(f * 1.31f, N.wq); float g = N.wind * gu * (.75f + .11f * N.wq);
        for (i = 0; i < SUB; i++) { L[i] += bp(&wf[0], &c, nz(&rs_)) * g; R[i] += bp(&wf[1], &c2, nz(&rs_)) * g; }
    }
    if (N.fire > .01f) {                         /* fire: a soft roar and wood that snaps */
        if (rf() < .016f) crack[rnd() >> 8 & 3u] = N.fire * (.15f + .9f * rf() * rf()); { static svf_t kf[2]; svc_t c = svc(210.0f, .7f), ck = svc(620.0f, .9f); float g = N.fire * (.30f + .1f * sn(nT * 1.7f) * sn(nT * 2.9f));
        for (i = 0; i < SUB; i++) { float w = nz(&rs_), x = lp(&rf_[0], &c, w) * g; for (k = 0; k < 4; k++) { crack[k] *= .985f - .012f * (float)k; } L[i] += x + lp(&kf[0], &ck, w * (crack[0] + crack[1] * .4f + crack[2])) * .9f; R[i] += x + lp(&kf[1], &ck, w * (crack[3] + crack[1] + crack[2] * .3f)) * .9f; } }
    }
    if (N.water > .01f || N.rain > .01f) {       /* a river, rain */
        svc_t c = svc(900.0f + 250.0f * sn(nT * .31f), .8f); float g = N.water * .10f, h = N.rain * .13f;
        for (i = 0; i < SUB; i++) { float a = nz(&rs_), b = nz(&rs_); L[i] += bp(&rf_[1], &c, a) * g * 2.0f + (a - brown2) * h * .55f; R[i] += bp(&rf_[1], &c, a) * g * 1.7f + b * h * .5f; brown2 = a; }
        if (rf() < N.water * .06f) { float f = 380.0f + 900.0f * rf(); add_blip(f, f * 7.0f, N.water * (.03f + .07f * rf()), .022f, rf()); }
        if (rf() < N.rain * .10f) add_blip(1800.0f + 2600.0f * rf(), -9000.0f, N.rain * .05f * rf(), .006f, rf());
    }
    { float bi = N.bird * day;                  /* (no crickets: two steady high tones all night were unbearable) */
      if (bi > .05f && rf() < .0016f) { int n = 2 + (int)(rnd() >> 9 & 3u); float b0 = 86.0f + 8.0f * rf(), pn = rf(); for (i = 0; i < n; i++) cry(C_BIRD, (float)i * .19f, b0 + (float)(i & 1) * 2.0f, .030f * bi, pn); } }
    if (N.alien > .05f && rf() < .0009f * N.alien) cry(C_ALIEN, 0, (float)(eng_note((int)(rnd() >> 9 & 7u))), .04f, rf());
    for (k = 0; k < 8; k++) if (blip[k].e > .0005f) { float f = blip[k].f / SR, df = blip[k].df / SR / SR, e = blip[k].e, p = blip[k].p, a = blip[k].pan; for (i = 0; i < SUB; i++) { float x; p = wrap(p + f); f += df; e *= blip[k].d; x = sn(p) * e; L[i] += x * (1 - a); R[i] += x * a; } blip[k].f = fm_clampf(f * SR, 100.0f, 9000.0f); blip[k].e = e; blip[k].p = p; }
    /* an animal now and then, by the place and the hour */
    if (S.place == 0 || !S.anoft) ncool = 6.0f;              /* the camp by the fire is quiet: animals only when their keys are pressed */
    if (on > 0 && (ncool -= dt) < 0) { static const uint8_t DAY[NPLACE][3] = {{A_EAGLE, A_HORSE, A_RAVEN}, {A_WOLF, A_EAGLE, A_ELK}, {A_BUFFALO, A_HAWK, A_HORSE}, {A_EAGLE, A_HAWK, A_RATTLE}, {A_WOLF, A_RAVEN, A_HAWK}, {A_LOON, A_EAGLE, A_FROG}, {A_THUNDER, A_THUNDER, A_BUFFALO}, {A_WOLF, A_STICK, A_RAVEN}, {A_EAGLE, A_LOON, A_ELK}, {A_HAWK, A_RATTLE, A_HORSE}, {A_PECKER, A_RAVEN, A_ELK}},
        NIG[NPLACE][3] = {{A_WOLF, A_OWL, A_COYOTE}, {A_WOLF, A_PACK, A_ELK}, {A_BUFFALO, A_COYOTE, A_OWL}, {A_COYOTE, A_WOLF, A_RATTLE}, {A_WOLF, A_PACK, A_OWL}, {A_LOON, A_FROG, A_FROG}, {A_THUNDER, A_THUNDER, A_WOLF}, {A_WOLF, A_PACK, A_STICK}, {A_LOON, A_WOLF, A_LOON}, {A_COYOTE, A_COYOTE, A_RATTLE}, {A_OWL, A_FROG, A_WOLF}}; uint32_t j = (rnd() >> 8) % 3u; ncool = (11.0f + 16.0f * rf()) * (S.anoft == 1 ? 1.7f : .6f); { uint32_t c = Z.nc; { int w = night > .5f ? NIG[S.place][j] : DAY[S.place][j]; animal(w, w == A_EAGLE || w == A_HAWK || w == A_HORSE || w == A_RATTLE ? .22f : .4f); } Z.nc = c; } }
}
static void animals(float *L, float *R)
{
    const float dt = SUB / SR; int i, k;
    for (k = 0; k < NTH; k++) if (th[k].on) {
        throat_t *o = &th[k]; const cry_t *c = &CRY[o->c]; float x, fr, st, e, f; int j; float br = 0;
        if (o->t < 0) { o->t += dt; continue; }
        x = o->t / c->dur; if (x >= 1.0f) { o->on = 0; continue; }
        x *= 7.0f; j = (int)x; if (j > 6) j = 6; fr = x - (float)j; fr = fr * fr * (3.0f - 2.0f * fr); st = c->pts[j] + (c->pts[j + 1] - c->pts[j]) * fr;
        e = fm_minf(1.0f, o->t / fm_minf(c->att + .4f * soft_, fm_maxf(c->att, c->dur * .4f))) * fm_minf(1.0f, (c->dur - o->t) / (c->dur * .35f)); if (c->rough > 0) e *= 1.0f - c->rough * (1.0f - .6f * soft_) * (.5f + .5f * sn(o->t * c->vr * 1.7f)); br = c->nz_;
        f = hz(o->note + st + bend_ + c->vd * fm_minf(1.0f, o->t * 2.0f) * sn(o->t * c->vr)) / SR; e *= o->g;
        { float s0 = o->lp, s1 = e, ds = (s1 - s0) / SUB; for (i = 0; i < SUB; i++) { float y; o->p = wrap(o->p + f); y = c->h[0] * sn(o->p) + c->h[1] * sn(2 * o->p) + c->h[2] * sn(3 * o->p) + c->h[3] * sn(4 * o->p) + br * nz(&rs_); s0 += ds; y *= s0; L[i] += y * (1.3f - o->pan); R[i] += y * (.3f + o->pan); } o->lp = s1; }
        o->t += dt;
    }
    if (herd_t > 0) {                            /* the herd: hooves by the dozen and the ground under them */
        float a = fm_minf(1.0f, herd_t * .45f) * fm_minf(1.0f, (6.0f - herd_t) * (.7f - .4f * soft_)); svc_t c = svc(130.0f, 1.0f), c2 = svc(520.0f, 1.2f); if (a < 0) a = 0; Z.herd = a * herd_g; a *= herd_g; if (rf() < .09f) { int j = (int)(rnd() >> 8 & 3u); hoof[j] = a * (.25f + .5f * rf()); hooff[j] = 62.0f + 60.0f * rf(); hoofp[j] = 0; }
        for (i = 0; i < SUB; i++) { float w = nz(&rs_), x = lp(&hf[0], &c, w) * a * 1.3f, y = bp(&hf[1], &c2, w) * (hoof[0] + hoof[1] + hoof[2] + hoof[3]) * .8f, l = 0, r = 0; for (k = 0; k < 4; k++) { float z; hoofp[k] = wrap(hoofp[k] + hooff[k] / SR); hoof[k] *= .99935f; z = sn(hoofp[k]) * hoof[k]; if (k & 1) l += z; else r += z; } L[i] += x + y + l * .8f + r * .4f; R[i] += x + y + r * .8f + l * .4f; }
        herd_t -= dt; if (herd_t <= 0) Z.herd = 0;
    }
    if (thunder_t < 6.0f) {                      /* thunder: a crack, then it rolls away */
        float t = thunder_t, a = fm_expf(-t * 7.0f) * (t < .3f ? 1.0f : 1.2f), r = fm_minf(1.0f, t * 5.0f) * fm_expf(-t * .75f) * (.6f + .4f * sn(t * 1.9f) * sn(t * 3.3f + .2f)); svc_t c = svc(2600.0f * fm_expf(-t * 4.0f) + 180.0f, .8f), c2 = svc(105.0f + 50.0f * sn(t * .7f), 1.0f); a *= thunder_g; r *= thunder_g;
        for (i = 0; i < SUB; i++) { float w = nz(&rs_), x; brown = brown * .995f + w * .06f; x = lp(&tf[0], &c, w) * a * .75f + lp(&tf[1], &c2, w + brown * 2.0f) * r * 1.9f; L[i] += x; R[i] += x * .92f; } thunder_t += dt;
    }
    if (stick_t < 2.6f) { float a = fm_minf(1, stick_t * 3) * fm_minf(1, (2.6f - stick_t)); if (rf() < .5f * a) add_blip(2200.0f + 3400.0f * rf() - stick_t * 500.0f, -6000.0f, .09f * a * (.3f + rf()), .007f, rf()); stick_t += dt; }      /* a rain stick */
    if (rattle_t < 1.6f || (hold >> F_RATTLE & 1u)) {      /* a rattle, for as long as it is held */
        float t = rattle_t, a = (hold >> F_RATTLE & 1u) ? fm_minf(1.0f, .35f + t * .8f) : fm_maxf(0, 1.0f - t * 1.1f), sh = .5f + .5f * sn(t * 13.0f); svc_t c = svc(5200.0f + 900.0f * sh, 1.4f); a *= .22f + .5f * sh * sh;
        for (i = 0; i < SUB; i++) { float n = nz(&rs_), x; n = n > .7f || n < -.7f ? n * 1.8f : n * .15f; x = bp(&hf[2], &c, n) * a; L[i] += x * .8f; R[i] += x * 1.1f; } rattle_t += dt; if ((hold >> F_RATTLE & 1u) && rattle_t > .8f) rattle_t -= 1.0f / 13.0f;
    }
}

/* ---------------------------------------------------------------- the effects */
#define ECN 32768u
static int16_t ecL[ECN] PLAT_POOL, ecR[ECN] PLAT_POOL; static uint32_t ew; static float el, er, ehl, ehr, etime = 16000.0f;
static const uint16_t RL[8] = {1103, 1277, 1493, 1699, 1931, 2179, 2477, 2803}; static float rb[14962] PLAT_POOL; static uint32_t rw[8]; static float rz[8], rol, ror; static float ap1[347], ap2[113]; static uint32_t aw1, aw2;
static float shb[2048] PLAT_POOL; static uint32_t shw; static float shp, shz; static float ph[2][6], phf[2];
static float dc[2], dci[2]; static svf_t mh[2]; static float kport, gate_ = 1.0f, gnow, t_trip, t_space, kfr;
static float f_noise; static svf_t pn; static float cb[2][1024] PLAT_POOL; static uint32_t cw;
static void effects(int32_t *lr, uint32_t n, float master)
{
    uint32_t i, k, s; const float trip = t_trip, sp = t_space; float port = kport, rt = .7f + 9.0f * sp * sp, g[8], wet = .10f + .75f * sp, fr = kfr;
    float et = fm_clampf(sub_s * SUB * 9.0f, 3000.0f, 31000.0f), efb = fm_minf(.86f, .34f + .36f * trip + .25f * port), esend = .17f + .45f * trip + .3f * port, damp = .55f + .15f * (1 - trip), room = .04f + .0053f * (float)S.room, wd = (float)S.wide * .01f, pmp = (float)S.pump * .0085f; static float cd0 = 400, cd1 = 400, gp = 1; float ce0 = 420.0f + 190.0f * sn(nT * .53f), ce1 = 420.0f + 190.0f * sn(nT * .53f + .31f), ci0 = (ce0 - cd0) / (float)n, ci1 = (ce1 - cd1) / (float)n;
    { uint32_t o = 0; (void)o; for (k = 0; k < 8u; k++) { float x = fm_exp2f(-9.97f * (float)RL[k] / (22050.0f * rt)); g[k] = x + (.99995f - x) * fr; } }
    for (s = 0; s < n; s += SUB) {
        svc_t c = svc(18.0f + 1100.0f * port * port, .8f); float pl = .5f + .5f * sn(nT * .13f), pr = .5f + .5f * sn(nT * .13f + .25f), al, ar, pm = fm_minf(1.0f, trip * 1.3f + port) , wob = trip * trip * 45.0f; svc_t cn = svc(300.0f + 5000.0f * port * port, 2.5f);
        { float a = fm_tanf(FM_PI * (220.0f + 2600.0f * pl * pl) / SR), b = fm_tanf(FM_PI * (220.0f + 2600.0f * pr * pr) / SR); al = (a - 1) / (a + 1); ar = (b - 1) / (b + 1); }
        etime += (et + wob * sn(nT * .41f) - etime) * .08f;
        for (i = s; i < s + SUB; i++) {
            float x = sL[i], y = sR[i], l, r, a, b, inl, inr, f;
            if (pm > .01f) {                     /* the phaser, on what is played and the drone */
                a = x + phf[0] * .55f * pm; b = y + phf[1] * .55f * pm; for (k = 0; k < 6u; k++) { float z = al * a + ph[0][k]; ph[0][k] = a - al * z; a = z; z = ar * b + ph[1][k]; ph[1][k] = b - ar * z; b = z; } phf[0] = a = fm_clampf(a, -2, 2); phf[1] = b = fm_clampf(b, -2, 2); x += (a - x * .15f) * .7f * pm; y += (b - y * .15f) * .7f * pm;
            }
            {                                    /* width: each side hears the other a moment later, always moving; and the pump: everything ducks when the big drum falls */
                float q, z0, z1; uint32_t k0; cb[0][cw] = x; cb[1][cw] = y; cd0 += ci0; cd1 += ci1; q = (float)(cw + 1024u) - cd0; k0 = (uint32_t)q; q -= (float)k0; z0 = cb[1][k0 & 1023u] + (cb[1][(k0 + 1u) & 1023u] - cb[1][k0 & 1023u]) * q; q = (float)(cw + 1024u) - cd1; k0 = (uint32_t)q; q -= (float)k0; z1 = cb[0][k0 & 1023u] + (cb[0][(k0 + 1u) & 1023u] - cb[0][k0 & 1023u]) * q; cw = (cw + 1u) & 1023u;
                x = x * (1.0f - .22f * wd) + z0 * .62f * wd; y = y * (1.0f - .22f * wd) + z1 * .62f * wd; gp += (1.0f - pmp * pumpb[s / SUB] - gp) * .012f; x *= gp; y *= gp;
            }
            /* the echo: from side to side, in time */
            { float rd = (float)ew - etime; uint32_t r0, r1; if (rd < 0) rd += (float)ECN; r0 = (uint32_t)rd; f = rd - (float)r0; r0 &= ECN - 1u; r1 = (r0 + 1u) & (ECN - 1u); l = ((float)ecL[r0] + (float)(ecL[r1] - ecL[r0]) * f) * (1.0f / 16384.0f); r = ((float)ecR[r0] + (float)(ecR[r1] - ecR[r0]) * f) * (1.0f / 16384.0f); }
            el += (l - el) * damp; er += (r - er) * damp; ehl += (el - ehl) * .02f; ehr += (er - ehr) * .02f; l = el - ehl; r = er - ehr;
            inl = (x * esend + hwB[i] * .34f + drL[i] * .16f * (trip + port)) * gate_; inr = (y * esend + hwB[i] * .20f + drR[i] * .16f * (trip + port)) * gate_;
            a = sat(inl + r * efb) * 16000.0f; b = sat(inr + l * efb) * 16000.0f; ecL[ew] = (int16_t)a; ecR[ew] = (int16_t)b; ew = (ew + 1u) & (ECN - 1u);
            x += l * .8f; y += r * .8f;
            /* the hall runs at half speed */
            if (i & 1u) {
                float in = ((x + y) * .5f + (drL[i] + drR[i]) * room + (naL[i] + naR[i]) * .22f + hwB[i] * .62f) * (1.0f - fr), d[8], sum = 0; uint32_t o = 0; float w2 = shp, sh0, sh1, sm;
                /* shimmer: the hall an octave up, back into the hall */
                shb[shw] = rol + ror; { uint32_t p0 = (shw + (uint32_t)w2) & 2047u, p1 = (p0 + 1024u) & 2047u; float q0 = w2 * (1.0f / 2048.0f), q1; q1 = q0 + .5f; if (q1 >= 1) q1 -= 1; sh0 = shb[p0]; sh1 = shb[p1]; sm = sh0 * (1.0f - fm_fabsf(2.0f * q0 - 1.0f)) + sh1 * (1.0f - fm_fabsf(2.0f * q1 - 1.0f)); } shw = (shw + 1u) & 2047u; shp += 1.0f; if (shp >= 2048.0f) shp = 0; shz += (sm - shz) * .35f; in += shz * .16f * trip * (1.0f - fr);
                { float z = ap1[aw1], v = in - .6f * z; ap1[aw1] = v; if (++aw1 >= 347u) aw1 = 0; in = z + .6f * v; z = ap2[aw2]; v = in - .6f * z; ap2[aw2] = v; if (++aw2 >= 113u) aw2 = 0; in = z + .6f * v; }
                for (k = 0; k < 8u; k++) { float v = rb[o + rw[k]] * g[k]; rz[k] += (v - rz[k]) * (.55f + .45f * fr); d[k] = rz[k]; sum += d[k]; o += RL[k]; }
                sum *= .25f; o = 0; for (k = 0; k < 8u; k++) { rb[o + rw[k]] = d[k] - sum + (k & 1u ? in : -in) * .35f; if (++rw[k] >= RL[k]) rw[k] = 0; o += RL[k]; }
                a = d[0] + d[2] - d[4] + d[6]; b = d[1] - d[3] + d[5] + d[7]; l = .5f * (rol + a); r = .5f * (ror + b); rol = a; ror = b;
            } else { l = rol; r = ror; }
            f = wet + fr * .5f; x += l * f + drL[i] + naL[i]; y += r * f + drR[i] + naR[i];
            if (port > .002f) { float w = bp(&pn, &cn, nz(&rs_)) * port * .5f; x = hp(&mh[0], &c, x) + w; y = hp(&mh[1], &c, y) + w; } else { mh[0].a = mh[1].a = 0; mh[0].b = x; mh[1].b = y; }
            a = x - dci[0] + .9985f * dc[0]; dci[0] = x; dc[0] = a; b = y - dci[1] + .9985f * dc[1]; dci[1] = y; dc[1] = b;
            gnow += (master - gnow) * .002f; a = sat(a * 1.05f); b = sat(b * 1.05f); f = fm_fabsf(a); if (f > Z.level) Z.level = f; a *= gnow; b *= gnow;
            lr[2u * i] = (int32_t)(a * 7900000.0f); lr[2u * i + 1u] = (int32_t)(b * 7900000.0f);
        }
    }
    (void)f_noise;
}

/* ---------------------------------------------------------------- a block */
void eng_render(int32_t *lr, uint32_t n, uint32_t gain)
{
    uint32_t s, i; int here; static const float TB[NTOD] = {-.15f, .1f, .3f, .15f, 0, -.2f, -.35f, -.45f}; static float cut = 2500.0f; const float dt = SUB / SR; float tr = (float)S.trip * .01f;
    if (n > MAXN) n = MAXN;
    nsub = n / SUB; nve = 0; q_run();
    for (s = 0; s < nsub; s++) {
        float sp; bend_ += (((hold >> F_MELT & 1u) ? -14.0f : 0) - bend_) * ((hold >> F_MELT & 1u) ? .004f : .02f); sp = fm_exp2f(bend_ * (1.0f / 12.0f)); bendm = sp;
        { float tps = (float)S.bpm * .2f * dt; sub_s = 1.0f / tps; tph += tps * (.25f + .75f * sp); } if (tph >= 1.0f) { tph -= 1.0f; if (tph >= 1.0f) tph = 0; tick(s); }
        v_later(s);
        jobroot[s] = (float)(45 + (S.key + 5) % 12 + ROOT[S.mood][Z.playing ? (T / 96u) & 3u : 0]);
        if (hold >> F_PORTAL & 1u) { held_t += dt; kport += (1.0f - kport) * .0009f + .00012f; if (kport > 1) kport = 1; } else kport *= .93f;
        kfr += (((hold >> F_FREEZE & 1u) ? 1.0f : 0) - kfr) * .04f; t_trip += (tr - t_trip) * .02f; t_space += ((float)S.space * .01f - t_space) * .02f;
    }
    cut += (2500.0f * fm_exp2f(((float)S.tone - 50.0f) * .055f + TB[S.tod]) - cut) * .15f; jobcut = cut; jobtrip = t_trip; jobsubs = nsub; jobfin = (float)S.fin * .01f; jobfout = (float)S.fout * .01f;
    jobsyn = (float)S.vol[V_SYNTH] * .02f; for (i = 0; i < NTRK; i++) jobtv[i] = (float)S.tv[i] * .02f; jobtv[NTRK] = (float)S.lvol * .02f; jobflute = (float)S.vol[V_FLUTE] * .02f; jobdrone = (S.layers & L_DRONE) && Z.playing ? (float)S.vol[V_DRONE] * .016f : 0;
    here = !eng_par(voices_job, 0);
    if (here) voices_job(0);
    for (i = 0; i < n; i++) drL[i] = drR[i] = naL[i] = naR[i] = 0;
    for (s = 0; s < nsub; s++) { drums(s, drL + s * SUB, drR + s * SUB); nature(naL + s * SUB, naR + s * SUB); { float nv = (float)S.vol[V_NATURE] * .02f; for (i = s * SUB; i < (s + 1) * SUB; i++) { naL[i] *= nv; naR[i] *= nv; } } 
        {                                        /* the animals: their own volume, and Smooth: rounder, further away, more of the hall */
            static float ag = .8f; static svf_t sf[2]; float al[SUB], ar[SUB], *B = hwB + s * SUB; svc_t c; for (i = 0; i < SUB; i++) al[i] = ar[i] = 0; soft_ = (float)S.ansoft * .01f; animals(al, ar); howls(al, ar, B); c = svc(13000.0f * fm_exp2f(-2.4f * soft_), .7f);
            for (i = 0; i < SUB; i++) { float x, y, k = ag * (1.0f - .45f * soft_); ag += ((float)S.anvol * .02f - ag) * .002f; x = lp(&sf[0], &c, sat(al[i])) * k; y = lp(&sf[1], &c, sat(ar[i])) * k; naL[s * SUB + i] += x; naR[s * SUB + i] += y; B[i] = B[i] * ag * (1.0f - .3f * soft_) + (x + y) * .5f * soft_; }
        } }
    { float dv = (float)S.vol[V_DRUM] * .0185f; for (i = 0; i < n; i++) { drL[i] *= dv; drR[i] *= dv; } }
    if (!here && eng_join() != 0) for (i = 0; i < n; i++) sL[i] = sR[i] = 0;                    /* the second core gave up: this block goes without its voices */
    killall = 0; Z.level *= .9f; Z.kick *= .93f; Z.flash *= .955f; Z.portal = kport; Z.melt = -bend_ * (1.0f / 14.0f);
    effects(lr, n, (float)gain * (1.0f / 4096.0f));
}
void eng_shed(void) { shed = 1; }
void eng_extras(song_t *s) { s->fl = 1; s->strum = 1; s->bass = s->layer = s->fin = s->busy = s->swing = s->rsv = 0; s->fout = 15; s->wide = 40; s->pump = 25; s->room = 30;
    s->left = 0; s->keep = 1; s->lvol = 50; s->loct = 0; s->anvol = 40; s->ansoft = 35; s->anoft = 1; s->cur = s->mute = 0; { int i; for (i = 0; i < NTRK; i++) s->tv[i] = 50, s->to[i] = 0; for (i = 0; i < 3; i++) s->pad[i] = 0; } }
void eng_defaults(song_t *s)
{
    uint8_t *p = (uint8_t *)s; uint32_t i; for (i = 0; i < sizeof *s; i++) p[i] = 0;
    s->magic = 0x4D573031u; s->place = 0; s->tod = 6; s->look = 0; s->key = 7; s->drum = 0; s->layers = L_DRUM | L_NATURE; s->tone = 50; s->trip = 35; s->space = 50; s->bpm = LOOP_BPM[0]; for (i = 0; i < NVOL; i++) s->vol[i] = 50; s->loopon = 1; eng_extras(s);
}
int eng_ok(const song_t *s)
{
    uint32_t i; if (s->magic != 0x4D573031u || s->place >= NPLACE || s->tod >= NTOD || s->mood >= NMOOD || s->key > 11 || s->inst >= NINST || s->drum >= NLOOP || s->arp > CHORDS || s->oct < -2 || s->oct > 2 || s->tone > 100 || s->trip > 100 || s->space > 100 || s->nlp > NLP + NLQ || s->left >= NLEFT || s->keep > 1 || s->lvol > 100 || s->loct < -1 || s->loct > 1 || s->anvol > 100 || s->ansoft > 100 || s->anoft > 2 || s->cur >= NTRK || s->mute > 15 || s->look > 2 || s->fl >= NFLAV || s->strum > 3 || s->bass > 3 || s->layer > 5 || s->fin > 100 || s->fout > 100 || s->wide > 100 || s->busy > 2 || s->pump > 100 || s->swing > 100 || s->room > 100 || s->preset > 99 || s->bpm < 40 || s->bpm > 220) return 0;
    for (i = 0; i < NVOL; i++) if (s->vol[i] > 100) return 0;
    for (i = 0; i < s->nlp; i++) { const lev_t *l = LP(s, i); if (l->note > 127 || l->inst > BASS || !l->len || l->len > 64) return 0; }
    for (i = 0; i < NTRK; i++) if (s->tv[i] > 100 || s->to[i] < -1 || s->to[i] > 1) return 0;
    return 1;
}
void eng_init(uint32_t seed)
{
    int i; for (i = 0; i <= 4096; i++) ST[i] = fm_sinf((float)i * (FM_TWO_PI / 4096.0f)); rs_ = seed | 1u; rj_ = seed * 7u + 1u; for (i = 0; i < 9; i++) rnd(); motif(0); motif(1); idle_t = 9999u;
    for (i = 0; i <= NV; i++) vo[i].on = 0; for (i = 0; i < NTH; i++) th[i].on = 0; for (i = 0; i < NHW; i++) hw[i].on = 0; for (i = 0; i < ND; i++) dr[i].lev = dr[i].ol = dr[i].or_ = 0; nde = 0; npv = 0; lh.on = 0; herd_t = 0; thunder_t = rattle_t = stick_t = 99; Z.playing = Z.rec = 0; Z.herd = 0; q_out = q_in; hold = 0;
}
