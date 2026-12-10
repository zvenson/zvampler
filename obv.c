/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER 2.0 – OberVave's synth (obv_*.h, from zvenson/obervave, its author's own code, GPL-3.0-or-later as there) as an engine:
 * the voices, oscillators, filters, envelopes, LFO, arpeggiator and the factory programs. Not taken along: OberVave's
 * sequencer, mixer, effects and MIDI out – the ZVAMPLER's tracks, channels and sends do that. The engine works in
 * blocks of CTL (16) frames: ob_render_part keeps what it made ahead and plays a note in the 16 frames it falls into;
 * each part only touches its own (voices, queue, arp, random) – the four render at once as worker jobs (smp_seq.h). */
#include "vibe.h"
#include <stdint.h>
#include "obv.h"

#define HALF_FRAMES 256u
static uint32_t obv_fs = 48000u, fx_fs = 48000u;
#define FS obv_fs
#include "obv_dsp.h"
#include "obv_params.h"
/* what the engine asks of the parts not taken along */
static inline int32_t sat16(int32_t v) { return v > 32767 ? 32767 : v < -32767 ? -32767 : v; }
static void fx_init(void) {}
static void fx_block(const patch_t *p, uint32_t quarter) { (void)p; (void)quarter; }
static void fx_process(int32_t *out, const int32_t *cs, const int32_t *ds, const int32_t *rs, uint32_t n) { (void)out; (void)cs; (void)ds; (void)rs; (void)n; }
static void drive_process(int32_t *out, const int32_t *vs, uint32_t n) { (void)out; (void)vs; (void)n; }
#include "obv_engine.h"
static int seq_phase(uint32_t *ph) { *ph = 0; return 0; }
static int seq_starting(void) { return 0; }
static void seq_tick(void) {}
static uint32_t seq_q8_now(uint32_t t) { (void)t; return 0xFFFFFFFFu; }
static void mo_note(uint32_t part, uint32_t note, uint32_t vel, uint32_t on) { (void)part; (void)note; (void)vel; (void)on; }
static void mo_all_off(uint32_t part) { (void)part; }
#include "obv_patches.h"

static const factory_t *ob_fact(int prog) { return prog < (int)NFACT ? &FACTORY[prog] : prog < (int)(NFACT + NVIBE) ? &FACT_VIBE[prog - NFACT] : &FACT_INIT; }
int ob_nprog(void) { return (int)(NFACT + NVIBE); }
void ob_prog_name(int prog, char *out, int max)
{
    const char *s = ob_fact(prog)->name; int i = 0;
    for (; s[i] && i < max - 1; i++) out[i] = s[i];
    out[i] = 0;
}
void ob_program(int part, int prog) { if (part >= 0 && part < OB_PARTS) patch_from_factory(&live_p[part], ob_fact(prog)); }
void ob_set(int part, int param, int v) { if (part >= 0 && part < OB_PARTS && param >= 0 && param < NPARAM) live_p[part].v[param] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v); }
int ob_get(int part, int param) { return part >= 0 && part < OB_PARTS && param >= 0 && param < NPARAM ? live_p[part].v[param] : 0; }
int ob_cutoff_id(void) { return P_CUTOFF; }
int ob_reso_id(void) { return P_RESO; }
#if NPARAM > OB_NV
#error "OberVave's parameters outgrew OB_NV"
#endif
void ob_prog_values(int prog, unsigned char *v)
{
    patch_t P; patch_from_factory(&P, ob_fact(prog));
    for (int i = 0; i < OB_NV; i++) v[i] = i < (int)NPARAM ? P.v[i] : 0;
}
void ob_patch(int part, const unsigned char *v)
{
    if (part < 0 || part >= OB_PARTS) return;
    for (int i = 0; i < (int)NPARAM; i++) live_p[part].v[i] = v[i] <= PDEF[i].max ? v[i] : PDEF[i].max;
}
/* the SYNTH page's pages: first what is played most, then OberVave's own (not its chorus, delay, reverb: the
   ZVAMPLER's sends do that) */
static const page_t SPAGE[] = {
    {"PLAY", {-2, P_CUTOFF, P_RESO, P_AR}},
    {"OSC 1", {P_O1_WAVE, P_O1_PW, P_O1_LVL, P_NOISE}}, {"OSC 2", {P_O2_WAVE, P_O2_PW, P_O2_LVL, P_O2_SEMI}},
    {"OSC MOD", {P_SYNC, P_XMOD, P_ENV_O2, P_O2_FINE}}, {"VOICE", {P_MODE, P_UNI_N, P_UNI_DET, P_GLIDE}},
    {"FILTER", {P_CUTOFF, P_RESO, P_FENV_AMT, P_FTYPE}}, {"FILTER +", {P_KEYTRK, P_DRIVE, P_VEL_FLT, P_FMORPH}},
    {"FILTER ENV", {P_FA, P_FD, P_FS, P_FR}}, {"AMP ENV", {P_AA, P_AD, P_AS, P_AR}},
    {"LFO", {P_LFO_SHAPE, P_LFO_RATE, P_LFO_DELAY, P_LFO_PHASE}}, {"LFO DEST", {P_LFO_PITCH, P_LFO_PWM, P_LFO_FLT, P_LFO_AMP}},
    {"LFO +", {P_LFO_PITCH_TO, P_LFO_PWM_TO, P_MOD_DEPTH, P_VEL_AMP}},
    {"ARP", {P_ARP_MODE, P_ARP_DIV, P_ARP_OCT, P_ARP_GATE}}, {"OUTPUT", {P_VINTAGE, P_SPREAD, P_BEND, P_VOLUME}},
};
int ob_npage(void) { return (int)(sizeof SPAGE / sizeof SPAGE[0]); }
const char *ob_page(int pg, int id[4])
{
    if (pg < 0 || pg >= ob_npage()) pg = 0;
    for (int i = 0; i < 4; i++) id[i] = SPAGE[pg].p[i] == -2 ? OB_PROG : SPAGE[pg].p[i];
    return SPAGE[pg].title;
}
const char *ob_param_name(int id) { return id == OB_PROG ? "PROGRAM" : id >= 0 && id < (int)NPARAM ? PDEF[id].name : ""; }
int ob_param_max(int id) { return id == OB_PROG ? ob_nprog() - 1 : id >= 0 && id < (int)NPARAM ? PDEF[id].max : 0; }
/* a value as OberVave's pages show it (o3_core.h's param_value) */
static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void scat(char *d, const char *s) { d += slen(d); while ((*d++ = *s++)) ; }
static void fmt_u(char *s, uint32_t v) { char b[12]; uint32_t i = 0, j = 0; do { b[i++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (i) s[j++] = b[--i]; s[j] = 0; }
static void fmt_ms(char *s, uint32_t ms_x10)
{
    char t[4];
    if (ms_x10 < 1000u) { fmt_u(s, ms_x10 / 10u); scat(s, "."); fmt_u(t, ms_x10 % 10u); scat(s, t); scat(s, "ms"); }
    else if (ms_x10 < 10000u) { fmt_u(s, ms_x10 / 10u); scat(s, "ms"); }
    else { fmt_u(s, ms_x10 / 10000u); scat(s, "."); fmt_u(t, (ms_x10 / 1000u) % 10u); scat(s, t); scat(s, "s"); }
}
void ob_param_text(int id, int vi, char *out, int max)
{
    char s[24], t[8]; uint32_t v = (uint32_t)(vi < 0 ? 0 : vi), p = (uint32_t)id;
    s[0] = 0;
    if (id == OB_PROG) { fmt_u(s, v + 1u); }
    else if (id >= 0 && id < (int)NPARAM) switch (PDEF[p].kind) {
    case K_BIP: if (v < 64u) { scat(s, "-"); fmt_u(t, 64u - v); } else { scat(s, v > 64u ? "+" : ""); fmt_u(t, v - 64u); } scat(s, t); break;
    case K_ONOFF: scat(s, v ? "ON" : "OFF"); break;
    case K_WAVE: scat(s, WAVE_NAME[v & 3u]); break;
    case K_FTYPE: scat(s, FTYPE_NAME[v % NFTYPE]); break;
    case K_MODE: scat(s, MODE_NAME[v & 3u]); break;
    case K_LSHAPE: scat(s, LSHAPE_NAME[v % 6u]); break;
    case K_LPHASE: scat(s, LPHASE_NAME[v % 3u]); break;
    case K_TO: scat(s, TO_NAME[v % 3u]); break;
    case K_ARP: scat(s, ARP_NAME[v % NARPMODE]); break;
    case K_DIV: scat(s, DIV_NAME[v % NDIV]); break;
    case K_DDIV: scat(s, DDIV_NAME[v % NDDIV]); break;
    case K_MORPH: if (v == 64u) scat(s, "NOTCH"); else { scat(s, v < 64u ? "LP " : "HP "); fmt_u(t, v < 64u ? 64u - v : v - 64u); scat(s, t); } break;
    case K_SEMI: if (v < 24u) { scat(s, "-"); fmt_u(t, 24u - v); } else { scat(s, v > 24u ? "+" : ""); fmt_u(t, v - 24u); } scat(s, t); break;
    case K_MS:
        if (p == P_GLIDE) { if (!v) scat(s, "OFF"); else { fmt_u(s, GLIDE_MS[v & 127u]); scat(s, "ms"); } }
        else fmt_ms(s, TIME_MS_X10[v & 127u]);
        break;
    case K_HZ: { uint32_t h = LFO_HZ_X100[v & 127u]; fmt_u(s, h / 100u); scat(s, "."); fmt_u(t, (h / 10u) % 10u); scat(s, t); scat(s, "Hz"); } break;
    case K_PCT: fmt_u(s, (v * 100u + 63u) / 127u); scat(s, "%"); break;
    case K_CUT: { uint32_t hz = CUT_HZ[(v + 8u) % 137u]; if (hz < 10000u) { fmt_u(s, hz); scat(s, "Hz"); } else { fmt_u(s, hz / 1000u); scat(s, "."); fmt_u(t, (hz / 100u) % 10u); scat(s, t); scat(s, "k"); } } break;
    case K_OCT: fmt_u(s, v); scat(s, " OCT"); break;
    default: fmt_u(s, v);
    }
    int i = 0; for (; s[i] && i < max - 1; i++) out[i] = s[i];
    out[i] = 0;
}
void ob_tempo(float bpm) { ctl_tempo = (uint32_t)(bpm + 0.5f); }

/* the notes of the coming block, with their frame – a queue per part (a part's job takes only its own) */
#define OBQ 64
typedef struct { int16_t frame; uint8_t on, note, vel; } obev_t;
static obev_t obq[OB_PARTS][OBQ]; static int nobq[OB_PARTS];
void ob_note(int part, int on, int note, int vel, int frame)
{
    if (part < 0 || part >= OB_PARTS || nobq[part] >= OBQ) return;
    obev_t *e = &obq[part][nobq[part]++];
    e->frame = (int16_t)frame; e->on = (uint8_t)(on != 0); e->note = (uint8_t)(note & 127); e->vel = (uint8_t)(vel < 1 ? 1 : vel > 127 ? 127 : vel);
}
void ob_off(int part) { if (part >= 0 && part < OB_PARTS) { nobq[part] = 0; parts_off((uint32_t)part); } }
int ob_busy(int part)                            /* a voice of it still sounds (a tail after its track went) */
{
    for (uint32_t v = PART_LO(part); v < PART_LO(part) + NV / NPART; v++) if (vc[v].ae.stage != E_IDLE || vc[v].gate) return 1;
    return nheld[part] != 0;
}

void ob_init(float sr)
{
    obv_fs = (uint32_t)(sr + 0.5f); fx_fs = obv_fs > 48000u ? 48000u : obv_fs;
    obv_tables_init(sr);
    for (int p = 0; p < OB_PARTS; p++) patch_from_factory(&live_p[p], ob_fact(0));
    engine_init();
}

/* a part, n frames: in blocks of CTL, what it made ahead first. Only its own: its voices, queue, arp, LFO, buffers –
   so the four can run at once (worker jobs: obv_run in smp_seq.h) */
static int32_t ahead[OB_PARTS][2u * CTL]; static int nahead[OB_PARTS];
int ob_render_part(int p, int n, float *l, float *r)   /* 1 = it sounded */
{
    const float k = 1.0f / 32768.0f;
    int used = 0, at = 0;
    while (at < n) {
        if (!nahead[p]) {                        /* a new block: its notes that fall into it, then the block */
            for (int i = 0; i < nobq[p]; i++) if (obq[p][i].frame < at + (int)CTL) {
                obev_t e = obq[p][i];
                for (int j = i; j + 1 < nobq[p]; j++) obq[p][j] = obq[p][j + 1];   /* (in order: an off after its on) */
                nobq[p]--; i--;
                if (e.on) ev_note_on((uint32_t)p, e.note, e.vel); else ev_note_off((uint32_t)p, e.note);
            }
            arp_tick((uint32_t)p);
            lfo_tick(&pt[p]); block_globals(&pt[p]);
            for (uint32_t i = 0; i < 2u * CTL; i++) ahead[p][i] = 0;
            for (uint32_t v = PART_LO(p); v < PART_LO(p) + NV / NPART; v++) {
                if (vc[v].ae.stage == E_IDLE && !vc[v].gate) { vc[v].amp0 = vc[v].amp1 = 0; continue; }
                used = 1;
                voice_block(&vc[v], v);
                voice_render(&vc[v], ahead[p]);
            }
            nahead[p] = CTL;
        }
        int take = n - at < nahead[p] ? n - at : nahead[p], from = (int)CTL - nahead[p];
        for (int i = 0; i < take; i++) { l[at + i] += (float)ahead[p][2 * (from + i)] * k; r[at + i] += (float)ahead[p][2 * (from + i) + 1] * k; }
        nahead[p] -= take; at += take;
    }
    for (int i = 0; i < nobq[p]; i++) obq[p][i].frame = (int16_t)(obq[p][i].frame - n);   /* (later than this block: the next one's) */
    return used;
}
