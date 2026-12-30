/* SPDX-License-Identifier: MPL-2.0 */
/* Mystic Wolf: what the panel (app.c) and the sound (eng.c) share */
#pragma once
#include <stdint.h>
#define NINST 28
#define ANIMALS 18                               /* the sound where every white key is another animal */
#define NLOOP 12
#define CHORDS 4                                 /* S.arp: every key is a whole chord */
#define ARPING (S.arp && S.arp != CHORDS)
#define NMOOD 6
#define NPLACE 11
#define NTOD 8
#define NLP 96                                   /* the first notes of the loops; the others are in lq */
#define NLQ 156
#define NTRK 4                                   /* loop layers */
#define BASS NINST                               /* the bass: a sound of its own, not in the list */
enum { L_DRUM = 1, L_FLUTE = 2, L_DRONE = 4, L_NATURE = 8 };
enum { V_DRUM, V_FLUTE, V_DRONE, V_NATURE, V_SYNTH, NVOL };
/* the black keys */
enum { F_WOLF, F_PACK, F_BUFFALO, F_EAGLE, F_OWL, F_THUNDER, F_RATTLE, F_BOOM, F_FREEZE, F_MELT, F_PORTAL, NFX };
typedef struct { uint8_t t, note, len, inst; } lev_t;             /* a note of the player's own loops: sixteenth 0..63, and the layer in the two top bits */
typedef struct {
    uint32_t magic;
    uint8_t place, tod, mood, key, inst, drum, arp, layers;
    int8_t oct; uint8_t tone, trip, space;                        /* 0..100 */
    uint8_t vol[NVOL], loopon, nlp, look;                          /* 0..100 */
    uint16_t bpm, preset;                                         /* look: 0 pixels with colours, 1 painted, 2 pixels in two colours */
    lev_t lp[NLP];
    uint8_t fl, strum, bass, layer, fin, fout, wide, busy, pump, swing, room, rsv;      /* since version 7, see eng_extras: chord flavour, strum, bass, a second sound; fades, width; how many drummers, pump, swing, room */
    uint8_t left, keep, lvol; int8_t loct; uint8_t anvol, ansoft, anoft, cur, mute, tv[NTRK]; int8_t to[NTRK]; uint8_t pad[3];      /* since version 8: the left hand's sound, stays on, volume, octave; the animals' volume, how soft, how often; the layer in hand, which are silent, their volumes and octaves */
    lev_t lq[NLQ];
} song_t;
#define NLEFT 6
#define LP(s_, i_) ((i_) < NLP ? &(s_)->lp[i_] : &(s_)->lq[(i_) - NLP])
#define SONG_6 412u                              /* what version 6 and older kept, and version 7 */
#define SONG_7 424u
extern const uint8_t LEFT_IN[NLEFT];
int eng_filled(int trk);                          /* how many notes a layer has */
#define NFLAV 5
void eng_extras(song_t *s);
void eng_chord_info(int note, int *pc, int *third, int *fifth, int *sev, int *nine);
extern song_t S, S_in;                                            /* S_in: a song to open, see Q_LOAD */
enum { Q_ON, Q_OFF, Q_FXON, Q_FXOFF, Q_PLAY, Q_REC, Q_CLEAR, Q_LOAD, Q_QUIET, Q_CALL, Q_MUTE, Q_LEFT };                                        /* Q_CALL: an animal of this place says hello */
int eng_put(int what, int a);
void eng_init(uint32_t seed);
void eng_defaults(song_t *s);
int eng_ok(const song_t *s);
void eng_render(int32_t *lr, uint32_t n, uint32_t gain_q12);
void eng_shed(void);
extern const uint16_t LOOP_BPM[NLOOP];
int eng_note(int white);                                          /* the MIDI note of a white key */
/* what the screen follows */
typedef struct {
    volatile uint8_t playing, rec;                                /* rec: 1 armed or recording */
    volatile uint32_t tick;                                       /* twelfths of a beat since PLAY */
    volatile float kick, level, flash, portal, melt, herd;        /* 0..1 */
    volatile uint32_t nn, nc; volatile uint8_t note[16], cre[16]; /* rings: the notes (0..127) and the animals (F_) that sounded, nn and nc counted up */
    volatile uint8_t src[16];
} viz_t;
extern viz_t Z;
/* the second core, or this one */
int eng_par(void (*fn)(uint32_t), uint32_t a);
int eng_join(void);
void eng_sync(void);
