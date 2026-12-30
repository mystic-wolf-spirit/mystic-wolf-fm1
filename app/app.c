/* SPDX-License-Identifier: MPL-2.0 */
/* Mystic Wolf: the panel, the lights and the words on the screen. The sound is eng.c, the pictures scene.c.
 * White keys play, always in the mood's scale. Black keys: animals and thunder, and three to hold: freeze, melt, portal.
 * PRESETS goes through the worlds, ALGORITHM turns the time of day, SELECT changes what you play. */
#include "eng.h"
#include "scene.h"
int eng_par(void (*fn)(uint32_t), uint32_t a) { return plat_cpu2_run(fn, a); }
int eng_join(void) { return plat_cpu2_wait(); }
void eng_sync(void) { plat_cpu2_sync(); }

static const char *const PLACE[NPLACE] = {"Teepee camp", "Northern lights", "Buffalo plains", "Red canyon", "Wolf ridge", "River", "Storm", "Spirit world", "Frost lake", "Dunes", "Deep forest"};
static const char *const TOD[NTOD] = {"Dawn", "Morning", "Noon", "Golden hour", "Sunset", "Dusk", "Night", "Spirit hour"};
static const char *const INST[NINST] = {"Cedar flute", "Spirit flute", "Howl", "Northern lights", "Snake", "Crystal cave", "Liquid sky", "Mouth harp", "Ghost choir", "Sky string", "Bone whistle", "River flute", "Pan pipes", "Handpan", "Dream keys", "Firefly", "Cosmic lead", "Pulse", "Animals", "Canyon guitar", "Thumb piano", "Harp", "Marimba", "Desert lute", "Chant", "High chant", "Throat song", "Drone"}; static const char *iname(int i) { return i == BASS ? "Bass" : INST[i]; }
/* the order SELECT goes through: flutes, plucks, keys and bells, voices, long ones, synths, animals */
static const uint8_t ORD[NINST] = {0, 1, 11, 12, 10, 19, 21, 23, 9, 7, 20, 22, 13, 14, 5, 24, 25, 26, 8, 2, 27, 3, 15, 17, 16, 6, 4, 18};
static const char *const BEAST[16] = {"Wolf", "Coyote", "Wolf pack", "Loon", "Owl", "Raven", "Eagle", "Hawk", "Buffalo", "Elk", "Wild horse", "Frogs", "Woodpecker", "Rain stick", "Rattle", "Thunder"};
static const char *const DRUM[NLOOP] = {"Fire circle", "Heartbeat", "Clay pots", "Rain hands", "Night drums", "Gathering", "Wild horses", "Buffalo run", "Moon trap", "Dust groove", "Trance dance", "Thunder"};
static const char *const MOOD[NMOOD] = {"Wolf", "Sunrise", "Shadow", "Vision", "Desert", "Dream"}, *const FEEL[NMOOD] = {"Deep and mystic", "Warm and hopeful", "Dark and deep", "Strange and sad", "Dusty and open", "Floating"};
static const char *const INSTD[NINST] = {"Soft wooden flute", "Airy and ghostly", "Slides like a wolf", "Wide shimmering pad", "Deep and biting", "Glassy bells", "Wobbles with the beat", "Twangy and strange", "Voices from far away", "Plucked string", "High and clear", "Low and warm", "Breathy pipes", "Ringing metal bowl", "Mellow electric piano", "Bright quick plucks", "Smooth gliding lead", "Hold it, it dances", "Every key is another one", "Warm fingers on nylon", "Little metal tongues", "Soft and ringing", "Warm wooden bars", "Quick and dusty", "A circle of voices", "Higher voices", "One voice, two notes", "Hold it, it moves by itself"};
static const char *const DRUMD[NLOOP] = {"Soft hand drum circle", "Slow and deep", "Round clay pots", "Rolling rain, in threes", "Low and sparse", "Big circle with a bell", "Galloping, in threes", "Fast and heavy", "Slow with a snap", "Laid back and dusty", "Steady dance beat", "Very fast"};
static const char *const FLAV[NFLAV] = {"Simple", "Dreamy", "Lush", "Open", "Big"}, *const STRUM[4] = {"Off", "Soft", "Slow", "Harp"}, *const BASSN[4] = {"Off", "Follow", "Pulse", "Groove"}, *const LAYN[6] = {"Nothing", "Low octave", "Sparkle", "Soft pad", "Choir", "Chant"}, *const LEFTN[NLEFT] = {"Off", "Drone", "Throat song", "Chant", "Soft pad", "Bass"}, *const KEEPN[2] = {"While held", "Stays on"}, *const OCTN[3] = {"Lower", "Middle", "Higher"}, *const OFTN[3] = {"Never", "Sometimes", "Often"}, *const ONN[2] = {"Off", "On"}, *const BUSY[3] = {"Everyone", "Half", "A few"};
static const uint8_t ARPO[5] = {0, CHORDS, 1, 2, 3};      /* the order ARP goes through */
static const char *const KEYN[12] = {"D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B", "C", "C#"};
static const char *const ARPN[5] = {"One note", "Ripple", "Rapids", "Stars", "Chords"}, *const LAYER[4] = {"Drums", "Flute", "Drone", "Nature"};
static const char *const FXN[NFX] = {"Wolf", "Wolf pack", "Buffalo", "Eagle", "Owl", "Thunder", "Rattle", "Big drum", "Freeze", "Melt", "Portal"};
static const char *const VOLN[NVOL] = {"Drums", "Flute", "Drone", "Nature", "Synth"};

/* the worlds, one turn of PRESETS each: where, when, mood, key, what you play, drums, layers, speed, trip, space, tone */
#define NPRE 24
static const struct { const char *name; uint8_t place, tod, mood, key, inst, drum, lay, bpm, trip, space, tone; } PRE[NPRE] = {
    {"First fire", 0, 6, 0, 7, 13, 0, 15, 80, 25, 50, 50},        {"Frost", 8, 6, 3, 7, 14, 1, 15, 66, 30, 75, 48},             {"Eagle rock", 3, 1, 0, 0, 10, 5, 15, 96, 20, 70, 55},      {"Stampede", 2, 4, 0, 0, 16, 7, 15, 126, 25, 40, 55},
    {"Aurora", 1, 6, 5, 5, 17, 4, 15, 72, 55, 80, 55},            {"Lone wolf", 4, 6, 0, 2, 2, 1, 15, 66, 30, 70, 50},          {"Animal talk", 10, 1, 0, 7, 18, 3, 9, 76, 15, 50, 50},     {"River song", 5, 0, 1, 0, 11, 2, 15, 84, 15, 60, 50},
    {"Moon trap", 0, 7, 2, 10, 5, 8, 15, 70, 40, 50, 45},        {"Dream dunes", 9, 3, 4, 2, 23, 9, 15, 86, 35, 60, 50},       {"Big storm", 6, 6, 2, 0, 8, 11, 15, 168, 40, 60, 50},       {"Spirit door", 7, 7, 3, 7, 15, 10, 15, 120, 80, 60, 55},
    {"Old forest", 10, 5, 0, 5, 20, 4, 15, 72, 25, 75, 45},       {"Wild horses", 2, 1, 1, 5, 9, 6, 15, 112, 15, 45, 60},       {"Night hunt", 4, 7, 2, 7, 7, 6, 15, 112, 45, 50, 45},      {"Ice cave", 8, 5, 5, 9, 5, 3, 15, 76, 45, 90, 55},
    {"Desert snake", 9, 4, 4, 0, 4, 10, 15, 120, 50, 45, 50},     {"Ghost camp", 0, 5, 3, 3, 24, 1, 15, 66, 50, 80, 42},         {"Loon lake", 8, 0, 1, 7, 21, 2, 15, 84, 10, 80, 50},        {"Canyon rain", 6, 5, 0, 9, 19, 3, 15, 76, 25, 65, 50},
    {"Sky dance", 1, 7, 0, 2, 17, 10, 15, 120, 75, 60, 55},        {"High noon", 3, 2, 4, 2, 22, 5, 15, 96, 20, 60, 55},          {"Buffalo moon", 2, 6, 0, 10, 26, 0, 15, 80, 30, 60, 48},    {"Way out", 7, 5, 5, 0, 3, 9, 15, 86, 100, 90, 60}};
static uint32_t pre_t, call_t;
static struct { uint32_t btn, keys; } in; static uint32_t slots, fps, frames, fps_t, intro_t; static uint8_t intro, home_used, save_used, quiet_, held_w; static uint32_t home_t, save_t, edit_t; static uint16_t wdown;
static char say_[28], sub_[32]; static uint32_t say_t, li_t; static int say_v = -1, li_k;
static song_t kept, seen; static uint32_t seen_t, chk_t;
static char *cat(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }
static char *num(char *o, int32_t v) { char t[8]; int n = 0; if (v < 0) *o++ = '-', v = -v; do t[n++] = (char)('0' + v % 10); while ((v /= 10) && n < 7); while (n) *o++ = t[--n]; *o = 0; return o; }
static void say(const char *a, const char *b, int v)
{
    int i; for (i = 0; i < 27 && a[i]; i++) say_[i] = a[i]; say_[i] = 0; for (i = 0; b && i < 31 && b[i]; i++) sub_[i] = b[i]; sub_[i] = 0; say_t = plat_ms(); say_v = v; li_t = 0;
#ifndef PLAT_WEB
    if (ann_on()) { char t[64], *o = cat(t, say_); if (*sub_) { *o++ = ' '; o = cat(o, sub_); } if (v >= 0) { *o++ = ' '; num(o, v); } ann_say(t, 0, ANN_NOW); }
#endif
}
static int saying(void) { return *say_ && plat_ms() - say_t < 1700u; }
static uint32_t rr = 1; static uint32_t rnd_(uint32_t n) { rr = rr * 1664525u + 1013904223u + plat_ticks24(); return (rr >> 11) % n; }
static int wrap_(int v, int n) { v %= n; return v < 0 ? v + n : v; }
static uint8_t knob(uint8_t v, int d) { return (uint8_t)clamp(v + d * (d > 2 || d < -2 ? 5 : 4), 0, 100); }

static int load_(uint32_t obj) { int n; eng_extras(&seen); n = plat_store_load(obj, &seen, sizeof seen); return (n == (int)sizeof seen || n == (int)SONG_7 || n == (int)SONG_6) && eng_ok(&seen); }      /* into seen; what version 6 kept opens too */
static void slots_look(void) { uint32_t i, m; slots = 0; for (i = 0; i < 16u; i++) if (load_(OBJ_SLOT + i)) slots |= 1u << i; (void)m; }
static void snap(song_t *d) { uint32_t f = plat_lock(); *d = S; plat_unlock(f); }
static void list(int k);
#define LI_WORLD 0
static void world(int n)                         /* a whole world at once; your own loop keeps its notes, so its mood and key stay */
{
    n = wrap_(n, NPRE); S.preset = (uint16_t)n; S.place = PRE[n].place; S.tod = PRE[n].tod; if (!S.nlp) { S.mood = PRE[n].mood; S.key = PRE[n].key; } S.inst = PRE[n].inst; S.drum = PRE[n].drum; S.layers = (uint8_t)((S.layers & (L_FLUTE | L_DRONE)) | (PRE[n].lay & (L_DRUM | L_NATURE)));      /* the flute and the drone only ever start when the player says so */
     S.bpm = PRE[n].bpm; S.trip = PRE[n].trip; S.space = PRE[n].space; S.tone = PRE[n].tone; if (S.arp != CHORDS) S.arp = 0; S.oct = 0;
    eng_put(Q_QUIET, 1); scene_jolt(); list(LI_WORLD); pre_t = plat_ms(); call_t = pre_t | 1u;
#ifndef PLAT_WEB
    if (ann_on()) ann_say(PRE[n].name, 0, ANN_NOW);
#endif
}
static void journey(void) { world(S.preset + 1 + (int)rnd_(NPRE - 1)); if (!Z.playing) eng_put(Q_PLAY, 0); }      /* HOME: somewhere else */
/* the lists: what was picked, with what comes before and after it */
#undef LI_WORLD
enum { LI_WORLD, LI_SOUND, LI_DRUM, LI_MOOD, LI_TIME, LI_PLACE, LI_KEYS, NLI };
static const char *const LIT[NLI] = {"WORLD", "YOUR SOUND", "DRUMS", "MOOD", "TIME OF DAY", "PLACE", "THE KEYS PLAY"};
static int arp_at(void) { int i; for (i = 0; i < 5; i++) if (ARPO[i] == S.arp) return i; return 0; }
static int ord_at(void) { int i; for (i = 0; i < NINST; i++) if (ORD[i] == S.inst) return i; return 0; }
static int li_n(void) { static const uint8_t N[NLI] = {NPRE, NINST, NLOOP, NMOOD, NTOD, NPLACE, 5}; return N[li_k]; }
static int li_at(void) { switch (li_k) { case LI_WORLD: return S.preset; case LI_SOUND: return ord_at(); case LI_DRUM: return S.drum; case LI_MOOD: return S.mood; case LI_TIME: return S.tod; case LI_PLACE: return S.place; default: return arp_at(); } }
static const char *li_name(int i) { switch (li_k) { case LI_WORLD: return PRE[i].name; case LI_SOUND: return INST[ORD[i]]; case LI_DRUM: return DRUM[i]; case LI_MOOD: return MOOD[i]; case LI_TIME: return TOD[i]; case LI_PLACE: return PLACE[i]; default: return ARPN[ARPO[i]]; } }
static void li_about(char *o, int i)
{
    switch (li_k) { case LI_WORLD: o = cat(o, INST[PRE[i].inst]); o = cat(o, " + "); cat(o, DRUM[PRE[i].drum]); break; case LI_SOUND: cat(o, INSTD[ORD[i]]); break; case LI_DRUM: cat(o, DRUMD[i]); break; case LI_MOOD: cat(o, FEEL[i]); break; case LI_TIME: cat(o, PLACE[S.place]); break; case LI_PLACE: cat(o, TOD[S.tod]); break; default: cat(o, i == 0 ? "One key, one note" : i == 1 ? "One key, a whole chord" : "Hold some keys"); }
}
static void list(int k)
{
    li_k = k; li_t = plat_ms() | 1u; say_[0] = 0;
#ifndef PLAT_WEB
    if (ann_on() && k != LI_WORLD) ann_say(li_name(li_at()), 0, ANN_NOW);
#endif
}
/* the pages: keep ARP, GLO or SEQ pressed; the page stays a while, so one hand is enough */
static uint8_t page_, hold_b, hold_used, hold_ed; static uint32_t page_t, hold_t;
static uint8_t step_(uint8_t v, int s, int n) { return (uint8_t)clamp((int)v + s, 0, n - 1); }
static void page_turn(int i, int d)
{
    int s = d > 0 ? 1 : -1; page_t = plat_ms();
    if (page_ == B_ARP) { if (i == 0) { if (S.arp == CHORDS) S.fl = step_(S.fl, s, NFLAV); S.arp = CHORDS; } else if (i == 1) { if (S.arp == CHORDS) S.strum = step_(S.strum, s, 4); S.arp = CHORDS; } else if (i == 2) { eng_put(Q_QUIET, 0); S.bass = step_(S.bass, s, 4); } else { eng_put(Q_QUIET, 0); S.arp = ARPO[clamp(arp_at() + s, 0, 4)]; } }
    else if (page_ == B_GLO) { if (i == 0) S.layer = step_(S.layer, s, 6); else if (i == 1) S.fin = knob(S.fin, d); else if (i == 2) S.fout = knob(S.fout, d); else S.wide = knob(S.wide, d); }
    else if (page_ == B_LFO) { if (i == 0) S.anvol = knob(S.anvol, d); else if (i == 1) S.ansoft = knob(S.ansoft, d); else if (i == 2) S.anoft = step_(S.anoft, s, 3); else S.vol[V_NATURE] = knob(S.vol[V_NATURE], d); }
    else if (page_ == B_ENV) { if (i == 0) { eng_put(Q_LEFT, 0); S.left = step_(S.left, s, NLEFT); } else if (i == 1) { if (s < 0) eng_put(Q_LEFT, 0); S.keep = s > 0; } else if (i == 2) { eng_put(Q_LEFT, 0); S.loct = (int8_t)clamp(S.loct + s, -1, 1); } else S.lvol = knob(S.lvol, d); }
    else if (page_ == B_REC) { if (i == 0) { if (!Z.rec) S.cur = step_(S.cur, s, NTRK); } else if (i == 1) S.tv[S.cur] = knob(S.tv[S.cur], d); else if (i == 2) { if ((s > 0) == (S.mute >> S.cur & 1)) eng_put(Q_MUTE, S.cur); } else S.to[S.cur] = (int8_t)clamp(S.to[S.cur] + s, -1, 1); }
    else { if (i == 0) S.busy = step_(S.busy, s, 3); else if (i == 1) S.pump = knob(S.pump, d); else if (i == 2) S.swing = knob(S.swing, d); else S.room = knob(S.room, d); }
}
static void flip(int i) { S.layers ^= (uint8_t)(1u << i); if (i == 0 && S.layers & 1) say(LAYER[0], DRUM[S.drum], -1); else say(LAYER[i], S.layers >> i & 1 ? (i < 3 && !Z.playing ? "On. Press PLAY" : "On") : "Off", -1); }
static char *lname(char *t) { char *o = cat(t, "Layer "); num(o, S.cur + 1); return t; }
static void tap(int b, int ed)
{
    if (b == B_ENV || b == B_LFO) { flip(b - B_FX); return; }
    if (b == B_REC) { char t[24], u[32]; if (Z.rec) say("Looping", "REC again adds a layer", -1); else { lname(t); cat(cat(u, eng_filled(S.cur) ? "Adding to " : "Recording "), t); say(u, "Play, then press REC", -1); } eng_put(Q_REC, 0); return; }
    if (b == B_ARP) { eng_put(Q_QUIET, 0); S.arp = ARPO[(arp_at() + 1) % 5]; list(LI_KEYS); }
    else if (b == B_GLO) { S.mood = (uint8_t)wrap_(S.mood + (ed ? -1 : 1), NMOOD); list(LI_MOOD); }
    else { S.drum = (uint8_t)wrap_(S.drum + (ed ? -1 : 1), NLOOP); S.bpm = LOOP_BPM[S.drum]; S.layers |= 1; list(LI_DRUM); }
}
static void chord_say(int w)                     /* the chord's name, as a musician would write it */
{
    char t[16], *o; int pc, a, b, c, d; eng_chord_info(eng_note(w), &pc, &a, &b, &c, &d); o = cat(t, KEYN[(S.key + pc) % 12]);
    if (S.fl == 3) cat(o, d == 2 ? "sus2" : "5"); else { if (a == 3) o = cat(o, " min"); if (S.fl == 1 || S.fl == 2) { if (c == 11) o = cat(o, " maj"); cat(o, S.fl == 2 && d == 2 ? "9" : "7"); } }
    say(t, FLAV[S.fl], -1);
}
static void turned(int e, int d, int ed)
{
    char t[24], *o = t; int s = d > 0 ? 1 : -1;
    if (page_ && e >= EN_K1 && e <= EN_K4) { page_turn(e - EN_K1, d); return; }
    page_ = 0;
    if (ed) edit_t = 0;
    switch (e) {
    case EN_SELECT: if (ed) { if (S.nlp) { say("Key stays", "Your loop is in it", -1); break; } S.key = (uint8_t)wrap_(S.key + s, 12); say(KEYN[S.key], "Key", -1); } else { S.inst = ORD[wrap_(ord_at() + s, NINST)]; list(LI_SOUND); } break;
    case EN_ALGO: if (ed) { S.place = (uint8_t)wrap_(S.place + s, NPLACE); scene_jolt(); list(LI_PLACE); break; } S.tod = (uint8_t)wrap_(S.tod + s, NTOD); list(LI_TIME); break;
    case EN_PRESET: if (ed) { S.vol[V_SYNTH] = knob(S.vol[V_SYNTH], d); say("Synth", "Volume", S.vol[V_SYNTH]); } else world(S.preset + s); break;
    case EN_K1: case EN_K2: case EN_K3: case EN_K4:
        if (ed) { int i = e - EN_K1; S.vol[i] = knob(S.vol[i], d); say(VOLN[i], "Volume", S.vol[i]); }
        else if (e == EN_K1) { S.bpm = (uint16_t)clamp(S.bpm + d * 2, 50, 200); o = num(o, S.bpm); say(t, "Speed", (S.bpm - 50) * 100 / 150); }
        else if (e == EN_K2) { S.tone = knob(S.tone, d); say("Tone", S.tone < 50 ? "Darker" : "Brighter", S.tone); }
        else if (e == EN_K3) { S.trip = knob(S.trip, d); say("Trip", S.trip > 88 ? "Way out there" : S.trip > 60 ? "Far out" : S.trip > 25 ? "Drifting" : "Feet on the ground", S.trip); }
        else { S.space = knob(S.space, d); say("Space", S.space > 80 ? "Endless" : S.space > 45 ? "A canyon" : "Close by", S.space); }
        break;
    }
}
static void pressed(int b, int ed)
{
    if (page_ && b != B_PLAY && b != B_REC && b != B_OCTDN && b != B_OCTUP) { int was = page_; page_ = 0; if (was == b) return; }
    switch (b) {
    case B_REC: if (ed) { char t[24]; edit_t = 0; if (S.nlp) { if (!eng_filled(S.cur)) S.cur = LP(&S, S.nlp - 1)->t >> 6; eng_put(Q_CLEAR, S.cur); say(lname(t), "Erased", -1); } else say("No loops yet", 0, -1); break; }      /* the layer in hand, or the last one played in; fall through */
    case B_ARP: case B_GLO: case B_SEQ: case B_ENV: case B_LFO: hold_b = (uint8_t)b; hold_t = plat_ms(); hold_used = 0; hold_ed = (uint8_t)ed; break;
    case B_FX: case B_SEL: flip(b - B_FX); break;
    case B_EDIT: edit_t = plat_ms() | 1u; break;
    case B_HOME: home_t = plat_ms(); home_used = 0; if (ed) { home_used = 1; edit_t = 0; S.look = (uint8_t)((S.look + 1) % 3); say(S.look == 1 ? "Painted" : S.look ? "Two colours" : "Pixels", "Picture", -1); } break;
    case B_SAVE: save_t = plat_ms(); save_used = 0; break;
    case B_PLAY: eng_put(Q_PLAY, 0); say(Z.playing ? "Stop" : "Play", 0, -1); break;
    case B_OCTDN: case B_OCTUP: { char t[4]; S.oct = (int8_t)clamp(S.oct + (b == B_OCTUP ? 1 : -1), -2, 2); t[0] = S.oct < 0 ? '-' : '+'; t[1] = (char)('0' + (S.oct < 0 ? -S.oct : S.oct)); t[2] = 0; eng_put(Q_QUIET, 0); say(t, S.oct < 0 ? "Lower" : S.oct ? "Higher" : "Middle", -1); break; }
    }
}
static void slot_key(int w, int save)
{
    char t[24], *o; if (save) { int r; snap(&seen); r = plat_store_save(OBJ_SLOT + (uint32_t)w, &seen, sizeof seen); o = cat(t, "Saved on "); num(o, w + 1); if (!r) { slots |= 1u << w; say(t, "HOME + this key opens it", -1); } else say("Didn't save", "Try again", -1); save_used = 1; }
    else { home_used = 1; if (load_(OBJ_SLOT + (uint32_t)w)) { S_in = seen; eng_put(Q_LOAD, 0); scene_jolt(); say(PLACE[seen.place], TOD[seen.tod], -1); } else say("Empty", "SAVE + a key fills it", -1); }
}
static void input(void)
{
    static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS; uint32_t b = plat_buttons(), k = plat_keys(), dn = b & ~in.btn, up = in.btn & ~b, i; int ed = b >> B_EDIT & 1u, d;
    if (intro && (dn || (k & ~in.keys))) intro = 0;
    in.btn = b; for (i = 0; i < NB; i++) if (dn >> i & 1u) pressed((int)i, ed);
    if (hold_b && !hold_used) { if (!(b >> hold_b & 1u)) { hold_used = 1; tap(hold_b, hold_ed); } else if (plat_ms() - hold_t > 350u) { hold_used = 1; page_ = hold_b; page_t = plat_ms(); li_t = 0; say_[0] = 0; } }
    if (page_) { if (b >> page_ & 1u) page_t = plat_ms(); else if (plat_ms() - page_t > 5000u) page_ = 0; }
    if (up >> B_HOME & 1u && !home_used) journey();
    if (up >> B_SAVE & 1u && !save_used) { snap(&seen); if (!plat_store_save(OBJ_NOW, &seen, sizeof seen)) { kept = seen; say("Saved", "It comes back when you turn it on", -1); } else say("Didn't save", "Try again", -1); }
    for (i = 0; i < 16u; i++) { uint32_t m = 1u << WK[i]; if (k & m && !(in.keys & m)) { if (b >> B_SAVE & 1u) slot_key((int)i, 1); else if (b >> B_HOME & 1u) slot_key((int)i, 0); else if (b >> B_REC & 1u && i < NTRK && !ed) { hold_used = 1; page_ = B_REC; page_t = plat_ms(); li_t = 0; say_[0] = 0; eng_put(Q_MUTE, (int)i); } else { eng_put(Q_ON, (int)i); if (page_) page_t = plat_ms(); else if (S.left && i < 5) say(LEFTN[S.left], S.keep ? "Same key again: off" : 0, -1); else if (S.inst == ANIMALS && !ARPING) say(BEAST[i], 0, -1); else if (S.arp == CHORDS) chord_say((int)i); wdown |= (uint16_t)(1u << i); } } else if (!(k & m) && in.keys & m && wdown >> i & 1u) { eng_put(Q_OFF, (int)i); wdown &= (uint16_t)~(1u << i); } }
    for (i = 0; i < 11u; i++) { uint32_t m = 1u << BK[i]; if (k & m && !(in.keys & m)) { eng_put(Q_FXON, (int)i); say(FXN[i], i >= F_FREEZE ? "While you hold it" : 0, -1); } else if (!(k & m) && in.keys & m) eng_put(Q_FXOFF, (int)i); }
    in.keys = k; for (i = 0; i < NE; i++) if ((d = plat_enc((int)i)) != 0) turned((int)i, d, ed);
}

/* ---------------------------------------------------------------- the words over the picture */
static uint16_t strip[2][SW * SH] PLAT_POOL; static uint8_t sbuf, part; static uint16_t *cvs; static int sy0;
static void txt(const felucca_font_t *f, int x, int y, const char *s, uint16_t c)
{
    uint32_t r = c >> 11, g = c >> 5 & 63u, b = c & 31u; if (y >= sy0 + SH || y + f->h <= sy0) return;
    for (; *s; s++) { uint32_t gi = glyph(f, (uint8_t)*s), w = f->bw[gi], bpr = (w + 1u) / 2u, gx, gy; const uint8_t *gd = f->data + f->off[gi];
        for (gy = 0; gy < f->h; gy++) { int py = y + (int)gy - sy0; if ((uint32_t)py >= SH) continue; for (gx = 0; gx < w; gx++) { uint32_t a = gd[gy * bpr + gx / 2u]; int xx = x - f->pad + (int)gx; uint16_t *p; a = gx & 1u ? a & 15u : a >> 4; if (!a || (uint32_t)xx >= SW) continue; p = &cvs[py * SW + xx]; if (a == 15u) *p = swap16(c); else { uint32_t v = swap16(*p), i = 15u - a; *p = swap16(((r * a + (v >> 11) * i) / 15u) << 11 | ((g * a + (v >> 5 & 63u) * i) / 15u) << 5 | (b * a + (v & 31u) * i) / 15u); } } }
        x += f->adv[gi]; }
}
static void shade(int x, int y, int w, int h) { int i, j; for (j = y; j < y + h; j++) if (j >= sy0 && j < sy0 + SH) for (i = x; i < x + w; i++) { uint16_t *p = &cvs[(j - sy0) * SW + i]; uint32_t v = swap16(*p); *p = swap16((v >> 2) & 0x39E7u); } }
static void box(int x, int y, int w, int h, uint16_t c) { int i, j; for (j = y; j < y + h; j++) if (j >= sy0 && j < sy0 + SH) for (i = x; i < x + w; i++) cvs[(j - sy0) * SW + i] = swap16(c); }
static void mid(const felucca_font_t *f, int y, const char *s, uint16_t c) { int x = 120 - text_w(f, s) / 2; txt(f, x + 1, y + 2, s, 0); txt(f, x, y, s, c); }
#define WHITE 0xFFFFu
#define SUN RGB(255, 208, 110)
static void frame_(int x, int y, int w, int h) { box(x, y, w, h, WHITE); box(x + 2, y + 2, w - 4, h - 4, RGB(8, 10, 26)); }
static void page_draw(void)
{
    static const char *const T[6] = {"CHORDS", "MAKE IT FULLER", "DRUM CIRCLE", "ANIMALS", "LEFT HAND", "LOOPS"}, *const N[6][4] = {{"Chord", "Strum", "Bass", "Keys play"}, {"Add", "Fade in", "Fade out", "Wide"}, {"Players", "Pump", "Swing", "Room"}, {"Animals", "Smooth", "How often", "Weather"}, {"5 low keys", "Drone", "Octave", "Volume"}, {"Layer", "Volume", "Plays", "Octave"}}, *const K[4] = {"KNOB1", "KNOB2", "KNOB3", "KNOB4"};
    static const uint16_t HUE[4] = {RGB(255, 120, 90), RGB(255, 208, 110), RGB(110, 230, 150), RGB(120, 190, 255)}; int p = page_ == B_ARP ? 0 : page_ == B_GLO ? 1 : page_ == B_LFO ? 3 : page_ == B_ENV ? 4 : page_ == B_REC ? 5 : 2, i; frame_(6, 6, 228, 208); txt(&FONT_M, 18, 13, T[p], WHITE);
    for (i = 0; i < 4; i++) {
        int y = 46 + i * 40, v = -1, at = 0, n = 0; const char *w = ""; box(18, y + 2, 5, 30, HUE[i]); txt(&FONT_XS, 30, y, K[i], HUE[i]); txt(&FONT_S, 30, y + 15, N[p][i], WHITE);
        if (p == 3) { if (i == 2) w = OFTN[at = S.anoft], n = 3; else v = i == 0 ? S.anvol : i == 1 ? S.ansoft : S.vol[V_NATURE]; }
        else if (p == 4) { if (i == 0) w = LEFTN[at = S.left], n = NLEFT; else if (i == 1) w = KEEPN[at = S.keep], n = 2; else if (i == 2) w = OCTN[at = S.loct + 1], n = 3; else v = S.lvol; }
        else if (p == 5) { int c = S.cur, k; if (i == 0) { w = "Empty"; for (k = S.nlp - 1; k >= 0; k--) if (LP(&S, k)->t >> 6 == c) { w = iname(LP(&S, k)->inst); break; } if (Z.rec) w = "Recording"; at = c; n = NTRK; } else if (i == 1) v = S.tv[c]; else if (i == 2) w = ONN[at = !(S.mute >> c & 1)], n = 2; else w = OCTN[at = S.to[c] + 1], n = 3; }
        else if (p == 0) { if (i == 0) w = FLAV[at = S.fl], n = NFLAV; else if (i == 1) w = STRUM[at = S.strum], n = 4; else if (i == 2) w = BASSN[at = S.bass], n = 4; else at = arp_at(), w = ARPN[S.arp], n = 5; } else if (i == 0) { if (p == 1) w = LAYN[at = S.layer], n = 6; else w = BUSY[at = S.busy], n = 3; } else v = p == 1 ? i == 1 ? S.fin : i == 2 ? S.fout : S.wide : i == 1 ? S.pump : i == 2 ? S.swing : S.room;
        if (v >= 0) { box(108, y + 11, 112, 10, RGB(60, 62, 90)); box(108, y + 11, v * 112 / 100, 10, HUE[i]); } else { int j; txt(&FONT_M, 108, y, w, HUE[i]); for (j = 0; j < n; j++) { box(108 + j * 14, y + 27, 11, 4, j == at ? HUE[i] : RGB(60, 62, 90)); if (p == 5 && i == 0) { int k = eng_filled(j); char t[2] = {(char)('1' + j), 0}; box(144 + j * 20, 14, 17, 18, k ? S.mute >> j & 1 ? RGB(70, 90, 80) : RGB(110, 230, 150) : RGB(40, 42, 64)); if (j == S.cur) box(144 + j * 20, 33, 17, 3, WHITE); txt(&FONT_S, 149 + j * 20, 14, t, k ? 0 : RGB(150, 150, 176)); } } }
    }
}
static void list_draw(void)
{
    char t[44], *o; int n = li_n(), at = li_at(), i; static const uint16_t HUE[NLI] = {RGB(255, 208, 110), RGB(110, 230, 150), RGB(255, 140, 90), RGB(220, 140, 255), RGB(255, 190, 80), RGB(120, 190, 255), RGB(110, 230, 150)}; uint16_t dim = RGB(150, 150, 176);
    frame_(6, 6, 228, 108); txt(&FONT_XS, 16, 11, LIT[li_k], HUE[li_k]); o = num(t, at + 1); *o++ = '/'; num(o, n); txt(&FONT_XS, 224 - text_w(&FONT_XS, t), 11, t, dim);
    txt(&FONT_S, 26, 25, li_name((at + n - 1) % n), dim); box(12, 43, 216, 28, HUE[li_k]); txt(&FONT_M, 22, 45, li_name(at), 0); txt(&FONT_S, 26, 72, li_name((at + 1) % n), dim); li_about(t, at); i = text_w(&FONT_S, t) > 204; txt(i ? &FONT_XS : &FONT_S, 16, i ? 94 : 92, t, WHITE);
}
static void words_(void)
{
    uint32_t now = plat_ms(); int i; static const char *const VK[NVOL] = {"KNOB1", "KNOB2", "KNOB3", "KNOB4", "PRESETS"};
    if (intro) { mid(&FONT_L, 176, APP_NAME, WHITE); mid(&FONT_S, 212, "Press any key", SUN); return; }
    if ((in.btn >> B_EDIT & 1u) && edit_t && now - edit_t > 350u) {      /* EDIT held: the volumes */
        shade(14, 14, 212, 200); txt(&FONT_B, 28, 24, "Hold EDIT and turn", WHITE); for (i = 0; i < NVOL; i++) { int y = 50 + i * 26; txt(&FONT_S, 28, y, VOLN[i], WHITE); txt(&FONT_XS, 162, y + 1, VK[i], SUN); box(84, y + 6, 70, 6, RGB(70, 60, 70)); box(84, y + 6, S.vol[i] * 70 / 100, 6, SUN); }
        txt(&FONT_S, 28, 182, "Key", WHITE); txt(&FONT_S, 84, 182, KEYN[S.key], SUN); txt(&FONT_XS, 162, 183, "SELECT", SUN); return;
    }
    if ((in.btn >> B_SAVE & 1u && now - save_t > 450u && !save_used) || (in.btn >> B_HOME & 1u && now - home_t > 450u && !home_used)) {      /* the 16 journeys */
        int sv = in.btn >> B_SAVE & 1u; shade(14, 66, 212, 100); mid(&FONT_B, 76, sv ? "White key: save it there" : "White key: open it", WHITE); for (i = 0; i < 16; i++) { int x = 25 + i * 12; box(x, 106, 9, 34, slots >> i & 1u ? SUN : RGB(80, 74, 90)); } mid(&FONT_XS, 146, "Yellow ones are taken", RGB(200, 196, 210)); return;
    }
    if (page_) { page_draw(); shade(0, 220, 240, 20); txt(&FONT_S, 8, 222, page_ == B_REC ? "REC + white key 1 to 4: on, off" : page_ == B_ENV && S.left ? "The 5 lowest keys play it" : "Play while you turn", WHITE); return; }
    if (li_t && now - li_t < 2000u) list_draw(); else if (saying()) { int y = 22; char u[28]; for (i = 0; say_[i]; i++) u[i] = (char)(say_[i] >= 'a' && say_[i] <= 'z' ? say_[i] - 32 : say_[i]); u[i] = 0; i = text_w(&FONT_L, u) < 232; mid(i ? &FONT_L : &FONT_M, i ? y : y + 5, u, WHITE); if (*sub_) mid(&FONT_B, y + 34, sub_, SUN); if (say_v >= 0) { box(59, y + 56, 122, 9, 0); box(60, y + 57, 120, 7, RGB(70, 60, 80)); box(60, y + 57, say_v * 120 / 100, 7, SUN); } }
    else { char u[28], *o = num(u, S.preset + 1); int nw = pre_t && now - pre_t < 1800u; const felucca_font_t *f = nw ? &FONT_M : &FONT_B; *o++ = ' '; o = cat(o, PRE[S.preset % NPRE].name); for (o = u; *o; o++) if (*o >= 'a' && *o <= 'z') *o = (char)(*o - 32); i = text_w(f, u); box(6, 6, i + 14, f->h + 6, WHITE); box(8, 8, i + 10, f->h + 2, nw ? SUN : RGB(8, 10, 26)); txt(f, 13, 9, u, nw ? 0 : WHITE); }      /* the world's name, in a corner */
    /* the foot: what you play, and what plays */
    shade(0, 220, 240, 20); { char u[40], *o = cat(u, INST[S.inst]); if (S.arp == CHORDS && S.inst != ANIMALS) cat(o, " chords"); txt(&FONT_S, 8, 222, u, WHITE); } { const char *r = !Z.playing ? "PLAY starts the loops" : S.layers & L_DRUM ? DRUM[S.drum] : ""; int x = 232 - text_w(&FONT_S, r); txt(&FONT_S, x, 222, r, SUN); if (Z.rec && now % 600u < 380u) { box(x - 16, 226, 9, 9, RGB(255, 50, 40)); } }
    if (Z.playing) { int b = (int)(Z.tick / 12u % 16u), n = S.nlp ? 16 : 0; for (i = 0; i < n; i++) box(8 + i * 14, 217, 12, 2, i == b ? WHITE : RGB(120, 80, 60)); }
}
static void draw_some(uint32_t n)
{
    uint32_t i; for (i = 0; i < n; i++) { if (!part) { uint32_t now = plat_ms(); scene_step(now); frames++; if (now - fps_t >= 1000u) { fps = frames * 1000u / (now - fps_t); frames = 0; fps_t = now; } }
        cvs = strip[sbuf]; sy0 = part * SH; scene_strip(part, cvs); words_(); lcd_sync(); lcd_blit(0, (uint32_t)sy0, SW, SH, cvs); sbuf ^= 1u; part = (uint8_t)((part + 1u) % NSTRIP); input(); }
}
static void lights(void)
{
    static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS; static const uint8_t SN[NMOOD] = {5, 5, 5, 5, 5, 5}; uint32_t now = plat_ms(), on = now % 640u < 320u, b = 0, k = in.keys, dk = 0, home = 0, i; int sl = in.btn & (1u << B_SAVE | 1u << B_HOME);
    for (i = 0; i < 4u; i++) if (S.layers >> i & 1u) b |= 1u << (B_FX + i);
    if (Z.playing) b |= 1u << B_PLAY | LED_PLAY_GREEN; else if (on) b |= 1u << B_PLAY; if (Z.rec ? on : S.nlp && Z.playing) b |= 1u << B_REC; if (S.arp) b |= 1u << B_ARP; b |= in.btn;
    for (i = 0; i < 16u; i++) { if (sl) { if (slots >> i & 1u) k |= 1u << WK[i]; } else if (i % SN[S.mood] == 0) home |= 1u << WK[i]; dk |= 1u << WK[i]; } for (i = 0; i < 11u; i++) dk |= 1u << BK[i];
    if (!sl) { static uint32_t nn, nt; static uint8_t nw; uint32_t c = Z.nn; if (c != nn) { int j; nn = c; for (j = 0; j < 16; j++) if (eng_note(j) == Z.note[(c - 1u) & 15u] || eng_note(j) + 12 == Z.note[(c - 1u) & 15u]) { nw = (uint8_t)j; nt = now; break; } } if (now - nt < 130u) k |= 1u << WK[nw]; }      /* what plays by itself shows on the keys */
    plat_lights(b, k, (1u << NB) - 1u, dk & ~k, 2);
#ifndef PLAT_WEB
    plat_lights_mid(0, home & ~k);
#else
    (void)home;
#endif
}

/* ---------------------------------------------------------------- the platform's calls */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { uint32_t i; if (quiet_) { for (i = 0; i < 2u * n; i++) lr[i] = 0; return; } eng_render(lr, n, master_q12); }
void app_overload(void) { eng_shed(); }
void app_panic(void) { quiet_ = 1; }
void app_init(void)
{
    quiet_ = 0; eng_defaults(&S); world(0); call_t = 0; li_t = 0; if (load_(OBJ_NOW)) S = seen; S.layers &= (uint8_t)~(L_FLUTE | L_DRONE); if (S.preset >= NPRE) S.preset = 0; slots_look(); seen = kept = S; rr = plat_ticks24(); eng_init(rr); scene_init(); plat_cpu2_set(1);
}
void app_splash(void) { uint32_t i; eng_defaults(&S); scene_init(); intro = 1; scene_title(1); for (i = 0; i < 2; i++) { uint32_t k; part = 0; for (k = 0; k < NSTRIP; k++) { if (!part) scene_step(plat_ms()); cvs = strip[sbuf]; sy0 = part * SH; scene_strip(part, cvs); words_(); lcd_sync(); lcd_blit(0, (uint32_t)sy0, SW, SH, cvs); sbuf ^= 1u; part = (uint8_t)((part + 1u) % NSTRIP); } } lcd_sync(); }
void app_ui_init(void) { in.btn = in.keys = 0; intro_t = plat_ms(); intro = 1; part = 0; }
void app_input_only(void) { input(); }
void app_frame(void) { input(); if (intro && plat_ms() - intro_t > 5000u) intro = 0; scene_title(intro); if (call_t && plat_ms() - call_t > 700u) { call_t = 0; eng_put(Q_CALL, 0); } lights(); draw_some(4); 
#ifndef PLAT_WEB
    ann_tick(plat_ms());
#endif
}
void app_loop(void)                              /* what is playing keeps itself, some seconds after the last change */
{
    uint32_t now = plat_ms(); if (now - chk_t < 400u) return; chk_t = now; if (Z.rec) { seen_t = now; return; }
    { static song_t c; snap(&c); if (memcmp(&c, &seen, sizeof c)) { seen = c; seen_t = now; return; } if (now - seen_t > 4000u && memcmp(&c, &kept, sizeof c)) { if (!plat_store_save(OBJ_NOW, &c, sizeof c)) kept = c; else seen_t = now; } }
}
void app_say(const char *a, const char *b) { say(a ? a : "", b, -1); }
#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
#define IS(n_, v_) if (!strcmp(what, n_)) { *got = (int)(v_); return 1; }
    IS("place", S.place) IS("preset", S.preset) IS("look", S.look) IS("tod", S.tod) IS("mood", S.mood) IS("key", S.key) IS("inst", S.inst) IS("drum", S.drum) IS("arp", S.arp) IS("fl", S.fl) IS("strum", S.strum) IS("bass", S.bass) IS("layer", S.layer) IS("left", S.left) IS("cur", S.cur) IS("mute", S.mute) IS("anvol", S.anvol) IS("l0", eng_filled(0)) IS("l1", eng_filled(1)) IS("l2", eng_filled(2)) IS("l3", eng_filled(3)) IS("busy", S.busy) IS("page", page_) IS("wide", S.wide) IS("layers", S.layers) IS("oct", S.oct) IS("tone", S.tone) IS("trip", S.trip) IS("space", S.space) IS("bpm", S.bpm) IS("notes", S.nlp) IS("playing", Z.playing) IS("rec", Z.rec) IS("tick", Z.tick) IS("sounded", Z.nn) IS("slots", slots) IS("fps", fps) IS("vol0", S.vol[0]) IS("vol4", S.vol[4]) IS("ok", eng_ok(&S)) IS("unsaved", memcmp(&S, &kept, sizeof S) != 0) IS("intro", intro)
    return 0;
}
#endif
