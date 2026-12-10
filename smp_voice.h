/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER – the voices: a pad or a key starts one, it reads its pad's sample from start to end (or back), at the pitch,
 * through an attack/release envelope, with the pad's gain and pan. The pad's settings are read live, so turning START,
 * END or PITCH changes what plays. A pad hit again cuts its last voice short (3 ms) – the way pads feel on a drum machine.
 * Keys play the selected pad chromatically (C4 = as recorded). Reading: 4-point Hermite between the frames.
 * Each voice then runs its pad's FX – filter (one knob: left low-pass, right high-pass), drive, crush (fewer bits and a
 * lower rate) – and sends to the master's delay and reverb (smp_fx.h). A pad of a choke group (MUTE GROUP) cuts the
 * others of it. Every voice belongs to a TRACK (T1-T16, smp_seq.h): it plays into that track's bus, and the track's
 * channel – volume, pan, filter, delay and reverb – runs over the bus once a block (chan_run). */

#define NTRK 16
typedef struct { float vol, pan, cut, dsend, rsend; } chan_t;   /* a track's channel: dB, -1..1, -1..1 (LP / HP), 0..1 */
static chan_t CHS[NPRJ][NTRK], CHE[NTRK];        /* CH: as set (per project) · CHE: as heard this block (the automation over it, smp_seq.h) */
#define CH (CHS[prj])
static float TSNDS[NPRJ][NTRK][SND_N];           /* 2.0: a track's sends to MOD and PHASER (SEQ · SENDS) */
#define TSND (TSNDS[prj])
static float TB[NTRK][2][VIBE_MAX_BLOCK]; static uint16_t tb_on;   /* the tracks' buses this block, which got sound */
static vd_svf TF[NTRK][2];
static int vo_trk = -1, vo_live;                 /* the track the next voice_start plays into (-1: vo_live, the selected one) */

#define NVOICE 24
typedef struct {
    int on, pad, smp, from_key, note, trk, prj;  /* prj: the project it was started in (a switch: it rings out with its pad) */
    double pos;                                  /* frames into the sample */
    float vel, env, stage;                       /* stage 1 attack, 2 hold, 3 release */
    float kill;                                  /* > 0: cut short (fades with this coefficient) */
    int dir;                                     /* +1 / -1 (reverse) */
    vd_svf f[2]; float hold_l, hold_r; int hold_n;   /* the filter, the crusher's held frame */
    float qph, ql_l, ql_r;                       /* QUALITY: the lower rate's phase, its held frame */
    uint32_t ra, rb;                             /* rb > 0: plays [ra, rb) of the sample instead of the pad's START-END (CHOP: a slice heard before it is chopped) */
} voice_t;
/* QUALITY per pad: fewer bits and a lower sample rate, as the old 12-bit machines (no brand names on the screen) */
enum { QL_N = 6 };
static const char *const QL_NAME[QL_N] = {"HI", "12 BIT 44K", "12 BIT 40K", "12 BIT 26K", "8 BIT 22K", "8 BIT 11K"};
static const float QL_RATE[QL_N] = {0, 44100, 40000, 26040, 22050, 11025};
static const int QL_BITS[QL_N] = {16, 12, 12, 12, 8, 8};
static voice_t VO[NVOICE];
static int full_level;                           /* FULL LEVEL: every hit at full velocity */
static float lvl_l, lvl_r;                       /* the output, for the meters */
static uint8_t pad_hot[NSLOT];                   /* a pad plays (lights, the screen) */

static void voices_forget(int s) { for (int i = 0; i < NVOICE; i++) if (VO[i].on && VO[i].smp == s) VO[i].on = 0; }

static voice_t *voice_start(int p, float vel, int from_key, int note)   /* the voice (0: none) */
{
    pad_t *P = &PAD[p];
    if (P->smp < 0 || !SM[P->smp].used || P->end <= P->start) return 0;
    if (!from_key) for (int i = 0; i < NVOICE; i++) if (VO[i].on && VO[i].pad == p && VO[i].prj == prj && !VO[i].from_key && VO[i].kill == 0) VO[i].kill = vd_coef(0.003f, SR);
    if (P->choke) for (int i = 0; i < NVOICE; i++) if (VO[i].on && VO[i].prj == prj && VO[i].pad != p && PAD[VO[i].pad].choke == P->choke && VO[i].kill == 0) VO[i].kill = vd_coef(0.005f, SR);
    int v = -1; float quiet = 9;
    for (int i = 0; i < NVOICE; i++) { if (!VO[i].on) { v = i; break; } float e = VO[i].env * (VO[i].kill ? 0.1f : 1); if (e < quiet) { quiet = e; v = i; } }
    voice_t *V = &VO[v];
    V->on = 1; V->pad = p; V->prj = prj; V->smp = P->smp; V->from_key = from_key; V->note = note;
    V->trk = vo_trk >= 0 && vo_trk < NTRK ? vo_trk : vo_live; vo_trk = -1;
    V->vel = full_level ? 1.0f : 0.15f + 0.85f * vel;
    V->dir = P->rev ? -1 : 1;
    V->pos = P->rev ? (double)P->end - 1 : (double)P->start;
    V->env = 0; V->stage = 1; V->kill = 0;
    V->f[0] = V->f[1] = (vd_svf){0, 0}; V->hold_n = 0; V->hold_l = V->hold_r = 0; V->qph = 1; V->ql_l = V->ql_r = 0;
    V->ra = V->rb = 0;
    return V;
}
static void voice_release(int p, int from_key, int note)
{
    for (int i = 0; i < NVOICE; i++) {
        voice_t *V = &VO[i];
        if (!V->on || V->pad != p || V->prj != prj || V->from_key != from_key || (from_key && V->note != note)) continue;
        if (PAD[p].mode != MODE_ONESHOT || from_key) V->stage = 3;
    }
}
static void voices_cut_trk(uint16_t m) { for (int i = 0; i < NVOICE; i++) if (VO[i].on && m >> VO[i].trk & 1u && VO[i].kill == 0) VO[i].kill = vd_coef(0.01f, SR); }   /* a track muted */
static void voices_stop(void) { for (int i = 0; i < NVOICE; i++) if (VO[i].on) VO[i].kill = vd_coef(0.01f, SR); }

static inline float smp_at(const sample_t *S, int i, int c)   /* one value, the edges held */
{
    if (i < 0) i = 0; if (i >= (int)S->frames) i = (int)S->frames - 1;
    return smp_v(S, (uint32_t)i * S->ch + (uint32_t)(S->ch > 1 ? c : 0)) * (1.0f / 32768.0f);
}
static inline float hermite(float xm1, float x0, float x1, float x2, float t)
{
    float c = (x1 - xm1) * 0.5f, v = x0 - x1, w = c + v, a = w + v + (x2 - x0) * 0.5f, b = w + a;
    return ((a * t - b) * t + c) * t + x0;
}

static float cut_hz(float c) { return c < 0 ? 18000.0f * vd_pow(80.0f / 18000.0f, -c) : 20.0f * vd_pow(8000.0f / 20.0f, c); }

/* n frames, from frame `off` of the block, into the voices' track buses (the pad's sends: BUS_D / BUS_R at off) */
static void voices_render(int n, int off)
{
    for (int k = 0; k < NVOICE; k++) {
        voice_t *V = &VO[k];
        if (!V->on) continue;
        const pad_t *P = &PADS[V->prj][V->pad];
        if (P->smp != V->smp || !SM[V->smp].used) { V->on = 0; continue; }
        const sample_t *S = &SM[V->smp];
        double a = V->rb ? V->ra : P->start, b = V->rb ? V->rb : P->end; if (b > S->frames) b = S->frames; if (b <= a) { V->on = 0; continue; }
        float semis = P->pitch + P->fine * 0.01f + (V->from_key ? (float)(V->note - 60) : 0.0f);
        double step = (double)(S->rate / SR) * (double)vd_exp2(semis / 12.0f) * V->dir;
        float g = db2lin(P->gain) * V->vel, pan = P->pan;
        float gl = (pan > 0 ? 1 - pan : 1) * g, gr = (pan < 0 ? 1 + pan : 1) * g;
        float att = P->att < 0.5f ? 0.5f : P->att, ainc = 1000.0f / (att * SR);
        float rc = vd_coef(P->rel * 0.001f + 0.001f, SR);
        float edge = 0.002f * S->rate;           /* 2 ms before the end: fade, no click */
        int loop = P->mode == MODE_LOOP && !V->from_key;
        int filt = P->cut < -0.01f || P->cut > 0.01f, hp = P->cut > 0; vd_svf_c fc;
        if (filt) vd_svf_set(&fc, cut_hz(P->cut), 0.6f + 7.0f * P->res, SR);
        float dg = 1.0f + 12.0f * P->drive, dnorm = 1.0f / vd_sqrt(dg);
        int hold = P->crush > 0.01f ? 1 + (int)(P->crush * P->crush * 24.0f) : 0;
        float q = hold ? vd_exp2(16.0f - 12.0f * P->crush) : 0, qi = hold ? 1.0f / q : 0;
        int ql = P->qual < QL_N ? P->qual : 0; float qinc = ql ? QL_RATE[ql] / (float)SR : 0, qq = ql ? (float)(1 << (QL_BITS[ql] - 1)) : 0, qqi = ql ? 1.0f / qq : 0;
        float tg = db2lin(CHE[V->trk].vol), ds = P->dsend * tg, rsd = P->rsend * tg;
        float *l = TB[V->trk][0] + off, *r = TB[V->trk][1] + off; tb_on |= (uint16_t)(1u << V->trk);
        for (int i = 0; i < n; i++) {
            if (V->stage == 1) { V->env += ainc; if (V->env >= 1) { V->env = 1; V->stage = 2; } }
            else if (V->stage == 3) { V->env *= rc; if (V->env < 0.0005f) { V->on = 0; break; } }
            if (V->kill) { V->env *= V->kill; if (V->env < 0.0005f) { V->on = 0; break; } }
            double left = V->dir > 0 ? b - V->pos : V->pos - a;
            if (left <= 0) {
                if (loop && V->stage != 3) { V->pos = V->dir > 0 ? a + (-left) : b - 1 - (-left); left = b - a; }
                else { V->on = 0; break; }
            }
            int ip = (int)V->pos; float t = (float)(V->pos - ip);
            float e = V->env * (!loop && left < edge ? (float)left / edge : 1.0f);
            float sl = hermite(smp_at(S, ip - 1, 0), smp_at(S, ip, 0), smp_at(S, ip + 1, 0), smp_at(S, ip + 2, 0), t);
            float sr2 = S->ch > 1 ? hermite(smp_at(S, ip - 1, 1), smp_at(S, ip, 1), smp_at(S, ip + 1, 1), smp_at(S, ip + 2, 1), t) : sl;
            if (ql) {                            /* QUALITY: a new frame only at the lower rate (held in between), fewer bits */
                V->qph += qinc;
                if (V->qph >= 1) { V->qph -= 1; V->ql_l = (float)(int)(sl * qq) * qqi; V->ql_r = (float)(int)(sr2 * qq) * qqi; }
                sl = V->ql_l; sr2 = V->ql_r;
            }
            if (hold) {                          /* crush: the frame held for `hold` frames, fewer bits */
                if (V->hold_n <= 0) { V->hold_n = hold; V->hold_l = (float)(int)(sl * q) * qi; V->hold_r = (float)(int)(sr2 * q) * qi; }
                V->hold_n--; sl = V->hold_l; sr2 = V->hold_r;
            }
            if (P->drive > 0.01f) { sl = vd_tanh(sl * dg) * dnorm; sr2 = vd_tanh(sr2 * dg) * dnorm; }
            if (filt) { vd_svf_out a = vd_svf_tick(&V->f[0], &fc, sl), b = vd_svf_tick(&V->f[1], &fc, sr2); sl = hp ? a.hp : a.lp; sr2 = hp ? b.hp : b.lp; }
            float ol = sl * e * gl, orr = sr2 * e * gr;
            l[i] += ol; r[i] += orr;
            if (ds > 0) { BUS_D[0][off + i] += ol * ds; BUS_D[1][off + i] += orr * ds; }
            if (rsd > 0) { BUS_R[0][off + i] += ol * rsd; BUS_R[1][off + i] += orr * rsd; }
            V->pos += step;
        }
        if (V->on && V->prj == prj) pad_hot[V->pad] = 1;
    }
}

/* the tracks' channels over their buses, into l / r and the master's sends (once a block, after the voices) */
static float tlvl[NTRK];                         /* each track's level after its channel, as the master's (MIX shows it) */
static void chan_run(float *l, float *r, int n)
{
    snd_on = 0;
    for (int t = 0; t < NTRK; t++) tlvl[t] *= 0.9f;
    for (int t = 0; t < NTRK; t++) {
        if (!(tb_on >> t & 1u)) continue;
        float pk = 0;
        for (int k = 0; k < SND_N; k++) if (TSND[t][k] > 0) snd_on |= (uint8_t)(1u << k);
        const chan_t *C = &CHE[t];
        float g = db2lin(C->vol), gl = (C->pan > 0 ? 1 - C->pan : 1) * g, gr = (C->pan < 0 ? 1 + C->pan : 1) * g;
        int filt = C->cut < -0.01f || C->cut > 0.01f, hp = C->cut > 0; vd_svf_c fc;
        if (filt) vd_svf_set(&fc, cut_hz(C->cut), 1.2f, SR);
        float *a = TB[t][0], *b = TB[t][1];
        for (int i = 0; i < n; i++) {
            float x = a[i], y = b[i];
            if (filt) { vd_svf_out u = vd_svf_tick(&TF[t][0], &fc, x), w = vd_svf_tick(&TF[t][1], &fc, y); x = hp ? u.hp : u.lp; y = hp ? w.hp : w.lp; }
            x *= gl; y *= gr;
            l[i] += x; r[i] += y;
            float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y; if (ax > pk) pk = ax; if (ay > pk) pk = ay;
            if (C->dsend > 0) { BUS_D[0][i] += x * C->dsend; BUS_D[1][i] += y * C->dsend; }
            if (C->rsend > 0) { BUS_R[0][i] += x * C->rsend; BUS_R[1][i] += y * C->rsend; }
            const float *S = TSND[t];
            if (S[SND_MOD] > 0) { BUS_M[0][i] += x * S[SND_MOD]; BUS_M[1][i] += y * S[SND_MOD]; }
            if (S[SND_PHASER] > 0) { BUS_P[0][i] += x * S[SND_PHASER]; BUS_P[1][i] += y * S[SND_PHASER]; }
        }
        if (pk > tlvl[t]) tlvl[t] = pk;
    }
}
