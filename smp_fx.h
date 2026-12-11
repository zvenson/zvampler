/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER – the effects after the voices (each voice's own filter, drive and crush are in smp_voice.h):
 *   sends    every pad sends to a tempo delay (ping-pong) and a reverb; the tracks also to MOD (chorus or flanger) and
 *            PHASER (2.0 – SEQ · SENDS, the send board). A crusher is an insert: per pad (SOUND · CRUSH, smp_voice.h)
 *   master   bus compressor (one knob: glue), TAPE (saturation, wow and flutter, a little crackle and hiss), volume
 *   perform  pads 9-16 while PERFORM is on, held = on, over everything (also what RESAMPLE records):
 *            STUTTER 1/4 1/8 1/16 1/32 · TAPE STOP · REVERSE · FILTER (sweeps down) · GATE (sixteenths) */

typedef struct { float dtime, dfb, rsize, rdamp, comp, tape, vol; } master_t;
static const master_t MF0 = { 2, 0.35f, 0.6f, 0.4f, 0.2f, 0, 0 };   /* dtime: index into DLY_NAME · a new project's master */
static master_t MFS[NPRJ];
#define MF (MFS[prj])
static const char *const DLY_NAME[6] = {"1/16", "1/8", "3/16", "1/4", "3/8", "1/2"};
static const float DLY_BEATS[6] = {0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};

static float BUS_D[2][VIBE_MAX_BLOCK], BUS_R[2][VIBE_MAX_BLOCK];  /* the sends of this block (the voices add into them) */
static float comp_gr;                            /* the compressor's gain reduction in dB (the display) */

/* ---- delay: ping-pong, the feedback darkened, the time in beats -------------------------------------------------- */
#define DLY_MAX (2 * 96000 + 8)
static float DL[2][DLY_MAX]; static int dw; static float d_lp[2], d_len;
static void delay_run(float *l, float *r, int n)
{
    float want = DLY_BEATS[(int)MF.dtime] * 60.0f / bpm * SR; if (want > DLY_MAX - 4) want = DLY_MAX - 4;
    if (d_len <= 0) d_len = want;
    float lpc = 1.0f - vd_exp2(-6.0f * 4500.0f / SR);
    for (int i = 0; i < n; i++) {
        d_len += (want - d_len) * 0.0005f;       /* (a tempo change glides, no click) */
        float rp = (float)dw - d_len; while (rp < 0) rp += DLY_MAX;
        int a = (int)rp; float t = rp - (float)a; int b = a + 1 >= DLY_MAX ? 0 : a + 1;
        float yl = DL[0][a] + (DL[0][b] - DL[0][a]) * t, yr = DL[1][a] + (DL[1][b] - DL[1][a]) * t;
        d_lp[0] += (yl - d_lp[0]) * lpc; d_lp[1] += (yr - d_lp[1]) * lpc;
        float inl = BUS_D[0][i], inr = BUS_D[1][i];
        DL[0][dw] = (inl + inr) * 0.5f + d_lp[1] * MF.dfb;   /* the left gets the input, the right echoes the left: ping-pong */
        DL[1][dw] = d_lp[0] * MF.dfb;
        if (++dw >= DLY_MAX) dw = 0;
        l[i] += yl; r[i] += yr;
    }
}

/* ---- reverb: eight combs and four all-passes a side (the classic Schroeder/Moorer way), lengths fitted to the rate -- */
#define CMB_MAX 3700
static const int CMB_LEN[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617}, AP_LEN[4] = {556, 441, 341, 225};
static float CB[2][8][CMB_MAX], AB[2][4][1300], c_lp[2][8]; static int c_n[2][8], a_n[2][4], c_i[2][8], a_i[2][4];
static void reverb_init(void)
{
    float k = SR / 44100.0f;
    for (int c = 0; c < 2; c++) {
        for (int j = 0; j < 8; j++) { c_n[c][j] = (int)((CMB_LEN[j] + 23 * c) * k); if (c_n[c][j] > CMB_MAX) c_n[c][j] = CMB_MAX; }
        for (int j = 0; j < 4; j++) { a_n[c][j] = (int)((AP_LEN[j] + 23 * c) * k); if (a_n[c][j] > 1300) a_n[c][j] = 1300; }
    }
}
static void reverb_run(float *l, float *r, int n)
{
    float fb = 0.7f + 0.28f * MF.rsize, damp = 0.05f + 0.6f * MF.rdamp;
    for (int i = 0; i < n; i++) {
        float in = (BUS_R[0][i] + BUS_R[1][i]) * 0.015f;
        for (int c = 0; c < 2; c++) {
            float acc = 0;
            for (int j = 0; j < 8; j++) {
                float y = CB[c][j][c_i[c][j]];
                c_lp[c][j] = y + (c_lp[c][j] - y) * damp;
                CB[c][j][c_i[c][j]] = in + c_lp[c][j] * fb;
                if (++c_i[c][j] >= c_n[c][j]) c_i[c][j] = 0;
                acc += y;
            }
            for (int j = 0; j < 4; j++) {
                float b = AB[c][j][a_i[c][j]], y = b - acc;
                AB[c][j][a_i[c][j]] = acc + b * 0.5f;
                if (++a_i[c][j] >= a_n[c][j]) a_i[c][j] = 0;
                acc = y;
            }
            if (c) r[i] += acc; else l[i] += acc;
        }
    }
}

/* ---- 2.0: two more send effects, the classics – MOD (a chorus, or a flanger) and a PHASER. Only the tracks send to
 * them (SEQ · SENDS); they come back wet, the dry track beside them makes the sweep. ------------------------------- */
typedef struct { float mtype, mrate, mdepth, mfb, prate, pdepth, pfb, pstage; } fx2_t;   /* mtype 0 CHORUS 1 FLANGER · pstage 0 4, 1 6, 2 8 stages */
static const fx2_t FX20 = { 0, 0.35f, 0.5f, 0.2f, 0.25f, 0.7f, 0.5f, 1 };
enum { SND_MOD, SND_PHASER, SND_N };             /* a track's new sends (TSND) */
static fx2_t FX2S[NPRJ];
#define FX2 (FX2S[prj])                          /* (the playing project's – smp_core.h) */
static const char *const MOD_NAME[2] = {"CHORUS", "FLANGER"};
static float BUS_M[2][VIBE_MAX_BLOCK], BUS_P[2][VIBE_MAX_BLOCK];   /* the tracks' sends to MOD and PHASER this block */
static uint8_t snd_on; static uint64_t snd_last[SND_N];   /* which got a send this block (chan_run) · when it last did */
static int snd_live(int k, int n)                /* runs while sent to and 3 s after (its tail rings out) – else it sleeps */
{
    if (snd_on >> k & 1u) snd_last[k] = frames_done + (uint64_t)n;
    return frames_done < snd_last[k] + (uint64_t)(3 * SR);
}
static float fx_hz(float r) { return 0.05f * vd_exp2(r * 6.0f); }   /* RATE 0..1: 0.05 .. 3.2 Hz */
static float wrap1(float p) { return p - (float)(int)p; }

#define MOD_N 2048
static float MB[2][MOD_N]; static int mw; static float m_ph;
static void mod_run(float *l, float *r, int n)   /* a delay line swept by a slow sine, the right a quarter turn behind */
{
    if (!snd_live(SND_MOD, n)) return;
    int fl = FX2.mtype > 0.5f;
    float base = (fl ? 0.0012f : 0.011f) * SR, depth = (fl ? 0.0035f : 0.007f) * SR * FX2.mdepth;
    float fb = fl ? FX2.mfb * 0.9f : FX2.mfb * 0.5f, inc = fx_hz(FX2.mrate) / SR;
    for (int i = 0; i < n; i++) {
        m_ph = wrap1(m_ph + inc);
        for (int c = 0; c < 2; c++) {
            float d = base + depth * (0.5f + 0.5f * vd_sin(wrap1(m_ph + 0.25f * (float)c)));
            float rp = (float)mw - d; while (rp < 0) rp += MOD_N;
            int a = (int)rp; float t = rp - (float)a; int b = a + 1 >= MOD_N ? 0 : a + 1;
            float y = MB[c][a] + (MB[c][b] - MB[c][a]) * t;
            MB[c][mw] = BUS_M[c][i] + y * fb;
            if (c) r[i] += y; else l[i] += y;
        }
        if (++mw >= MOD_N) mw = 0;
    }
}
static float ph_x1[2][8], ph_y1[2][8], p_ph, p_fbs[2];
static void phaser_run(float *l, float *r, int n)   /* 4 / 6 / 8 first-order all-passes swept 200 Hz .. 3.2 kHz, with feedback */
{
    if (!snd_live(SND_PHASER, n)) return;
    int ns = 4 + 2 * (int)FX2.pstage; if (ns > 8) ns = 8;
    float inc = fx_hz(FX2.prate) / SR, fb = FX2.pfb * 0.85f;
    for (int i = 0; i < n; i++) {
        p_ph = wrap1(p_ph + inc);
        for (int c = 0; c < 2; c++) {
            float lfo = 0.5f + 0.5f * vd_sin(wrap1(p_ph + 0.25f * (float)c));
            float w = 3.14159265f * 200.0f * vd_exp2(lfo * FX2.pdepth * 4.0f) / SR, a = (1.0f - w) / (1.0f + w);
            float x = BUS_P[c][i] + p_fbs[c] * fb;
            for (int k = 0; k < ns; k++) { float y = -a * x + ph_x1[c][k] + a * ph_y1[c][k]; ph_x1[c][k] = x; ph_y1[c][k] = y; x = y; }
            p_fbs[c] = x;
            if (c) r[i] += x; else l[i] += x;
        }
    }
}

/* ---- the master: compressor, tape, volume ------------------------------------------------------------------------ */
static float cmp_env, tp_lp[2], tp_ph, tp_ph2; static vd_noise tp_nz;
#define WOW_N 512
static float WB[2][WOW_N]; static int wb_w;
static void master_run(float *l, float *r, int n)
{
    if (MF.comp > 0.01f) {                       /* feed-forward, peak: attack 5 ms, release 150 ms, 4:1, made up */
        float thr = -4.0f - 22.0f * MF.comp, make = db2lin(MF.comp * 9.0f), at = vd_coef(0.005f, SR), rl = vd_coef(0.15f, SR), gr = 0;
        for (int i = 0; i < n; i++) {
            float x = vd_maxf(vd_absf(l[i]), vd_absf(r[i]));
            cmp_env = x > cmp_env ? x + (cmp_env - x) * at : x + (cmp_env - x) * rl;
            float db = 6.0206f * vd_log2(cmp_env + 1e-9f), over = db - thr, g = over > 0 ? -over * 0.75f : 0;
            float k = db2lin(g) * make; l[i] *= k; r[i] *= k; if (g < gr) gr = g;
        }
        comp_gr = gr;
    } else comp_gr = 0;
    if (MF.tape > 0.01f) {
        float a = MF.tape, drive = 1.0f + 2.5f * a, norm = 1.0f / vd_tanh(drive), lpc = 1.0f - vd_exp2(-6.0f * (18000.0f - 11000.0f * a) / SR);
        float depth = (0.0004f + 0.0016f * a) * SR;   /* wow: up to 2 ms of a slowly moving delay */
        for (int i = 0; i < n; i++) {
            WB[0][wb_w] = l[i]; WB[1][wb_w] = r[i];
            tp_ph += 0.55f / SR; if (tp_ph >= 1) tp_ph -= 1; tp_ph2 += 6.3f / SR; if (tp_ph2 >= 1) tp_ph2 -= 1;
            float d = 2.0f + depth * (0.5f + 0.4f * vd_sin(tp_ph) + 0.1f * vd_sin(tp_ph2));
            float rp = (float)wb_w - d; while (rp < 0) rp += WOW_N;
            int i0 = (int)rp; float t = rp - (float)i0; int i1 = (i0 + 1) % WOW_N;
            for (int c = 0; c < 2; c++) {
                float x = WB[c][i0] + (WB[c][i1] - WB[c][i0]) * t;
                x = vd_tanh(x * drive) * norm;
                tp_lp[c] += (x - tp_lp[c]) * lpc; x = tp_lp[c];
                x += vd_noise_next(&tp_nz) * 0.002f * a;                  /* hiss */
                if ((vd_rand() & 0xFFFF) < (uint32_t)(a * 6.0f)) x += vd_noise_next(&tp_nz) * 0.25f * a;   /* crackle */
                if (c) r[i] = x; else l[i] = x;
            }
            if (++wb_w >= WOW_N) wb_w = 0;
        }
    }
    if (MF.vol != 0) { float g = db2lin(MF.vol); for (int i = 0; i < n; i++) { l[i] *= g; r[i] *= g; } }
}

/* ---- performance FX ------------------------------------------------------------------------------------------------ */
enum { PF_ST4, PF_ST8, PF_ST16, PF_ST32, PF_TSTOP, PF_REV, PF_FILTER, PF_GATE, PF_N };
static const char *const PF_NAME[PF_N] = {"STUT 1/4", "STUT 1/8", "STUT 1/16", "STUT 1/32", "TAPE STOP", "REVERSE", "FILTER", "GATE"};
static const uint32_t PF_RGB[PF_N] = {0xFF5A8A, 0xFF5A8A, 0xFF5A8A, 0xFF5A8A, 0xFFB020, 0xB38CFF, 0x3FA9F5, 0x6EE7A8};
static int perform;                              /* PERFORM on: pads 9-16 are the performance FX */
static uint8_t pf_held[PF_N];
#define PR_N (4 * 96000)
static float PR[2][PR_N]; static int pr_w;
static struct { int on, kind; int start; float len, rd, speed, mix; } BF;   /* the buffer effect (stutter, tape stop, reverse) */
static vd_svf pf_f[2]; static float pf_cut = 20000, pf_gate_ph, pf_gate_g = 1;
static double pf_clk;                            /* the gate's clock in beats (the sequencer sets it when it plays) */
/* (2.5, Sven 11.12.2026: "PERFORM an erster Stelle ... auch die 4 Drehknöppe") the four knobs of PERFORM, over everything
   as the pads: FILTER (left of the middle a low-pass closes, right a high-pass), CRUSH, ECHO (a dotted eighth, more =
   more of it and longer), GATE (how deep the sixteenths are cut). They stay where they are turned, also on other pages;
   RETURN on PERFORM sets all four back (pk_reset). */
static float pk_filt, pk_crush, pk_echo, pk_gate;
static vd_svf pk_f[2]; static float pk_cut_lp = 20000, pk_cut_hp = 20, pk_hold[2], pk_cnt, pk_e_s;
#define PE_N 96000
static float PE[2][PE_N]; static int pe_w, pe_tail;
static void pk_reset(void) { pk_filt = pk_crush = pk_echo = pk_gate = 0; }
static int pk_any(void) { return pk_filt < -0.02f || pk_filt > 0.02f || pk_crush > 0.005f || pk_echo > 0.005f || pk_gate > 0.005f; }

static void perf_press(int k, int down)
{
    pf_held[k] = (uint8_t)down;
    if (k <= PF_REV) {
        if (down) {
            BF.on = 1; BF.kind = k; BF.start = pr_w; BF.rd = (float)pr_w; BF.speed = 1;
            BF.len = k <= PF_ST32 ? 60.0f / bpm * SR / (float)(1 << k) : 0;
        } else if (BF.kind == k) BF.on = 0;      /* (it fades back to the live sound) */
    }
}
static inline float pr_at(int c, float p) { while (p < 0) p += PR_N; while (p >= PR_N) p -= PR_N; int a = (int)p; float t = p - (float)a; int b = a + 1 >= PR_N ? 0 : a + 1; return PR[c][a] + (PR[c][b] - PR[c][a]) * t; }
static void perf_run(float *l, float *r, int n)
{
    float fade = 1.0f / (0.005f * SR);
    float down = vd_exp2(-1.0f / (0.6f * SR) * 3.0f), up = vd_exp2(1.0f / (0.12f * SR) * 3.0f);   /* filter: ~2 s down, fast back */
    for (int i = 0; i < n; i++) {
        PR[0][pr_w] = l[i]; PR[1][pr_w] = r[i];
        float wl = l[i], wr = r[i];
        if (BF.on || BF.mix > 0) {
            float el = wl, er = wr;
            if (BF.kind <= PF_ST32) {            /* the first `len` frames live (and kept), then they loop */
                int since = pr_w - BF.start; if (since < 0) since += PR_N;
                if ((float)since >= BF.len) {
                    float ph = (float)since - (float)(int)((float)since / BF.len) * BF.len;
                    float w = vd_minf(1.0f, vd_minf(ph, BF.len - ph) / (0.002f * SR));   /* 2 ms edges: no click */
                    el = pr_at(0, (float)BF.start + ph) * w; er = pr_at(1, (float)BF.start + ph) * w;
                }
            } else if (BF.kind == PF_TSTOP) {
                if (BF.on) BF.speed = vd_maxf(0, BF.speed - 1.0f / (0.7f * SR));
                BF.rd += BF.speed; el = pr_at(0, BF.rd) * BF.speed; er = pr_at(1, BF.rd) * BF.speed;
            } else {                             /* REVERSE: from the press backwards */
                if (BF.on) BF.rd -= 1.0f;
                el = pr_at(0, BF.rd); er = pr_at(1, BF.rd);
            }
            BF.mix = BF.on ? vd_minf(1, BF.mix + fade) : vd_maxf(0, BF.mix - fade);
            wl += (el - wl) * BF.mix; wr += (er - wr) * BF.mix;
        }
        if (++pr_w >= PR_N) pr_w = 0;
        if (pf_held[PF_FILTER]) pf_cut = vd_maxf(250, pf_cut * down); else pf_cut = vd_minf(20000, pf_cut * up);
        if (pf_cut < 19000) {
            wl = vd_svf_run(&pf_f[0], wl, pf_cut, 1.4f, SR).lp; wr = vd_svf_run(&pf_f[1], wr, pf_cut, 1.4f, SR).lp;
        }
        {                                        /* the four knobs */
            float tl = pk_filt < -0.02f ? 20000.0f * vd_exp2(7.0f * pk_filt) : 20000.0f, th = pk_filt > 0.02f ? 20.0f * vd_exp2(8.5f * pk_filt) : 20.0f;
            pk_cut_lp += (tl - pk_cut_lp) * 0.002f; pk_cut_hp += (th - pk_cut_hp) * 0.002f;
            if (pk_cut_lp < 19000) { wl = vd_svf_run(&pk_f[0], wl, pk_cut_lp, 1.6f, SR).lp; wr = vd_svf_run(&pk_f[1], wr, pk_cut_lp, 1.6f, SR).lp; }
            else if (pk_cut_hp > 24) { wl = vd_svf_run(&pk_f[0], wl, pk_cut_hp, 1.6f, SR).hp; wr = vd_svf_run(&pk_f[1], wr, pk_cut_hp, 1.6f, SR).hp; }
            if (pk_crush > 0.005f) {             /* fewer samples a second and fewer bits */
                float step = 1.0f + pk_crush * pk_crush * 40.0f * (SR / 48000.0f), q = vd_exp2(15.0f - 11.0f * pk_crush);
                pk_cnt += 1.0f; if (pk_cnt >= step) { pk_cnt -= step; pk_hold[0] = (float)(int)(wl * q) / q; pk_hold[1] = (float)(int)(wr * q) / q; }
                wl = pk_hold[0]; wr = pk_hold[1];
            }
            pk_e_s += (pk_echo - pk_e_s) * 0.001f;
            if (pk_e_s > 0.003f || pe_tail > 0) {
                int dl = (int)(60.0f / bpm * 0.75f * SR); if (dl >= PE_N) dl = PE_N - 1; if (dl < 64) dl = 64;
                int rd = pe_w - dl; if (rd < 0) rd += PE_N;
                float el = PE[0][rd], er = PE[1][rd], fb = 0.25f + 0.5f * pk_e_s, in = pk_e_s > 0.003f ? vd_minf(1, pk_e_s * 1.5f) : 0;
                PE[0][pe_w] = wl * in + er * fb; PE[1][pe_w] = wr * in + el * fb;   /* (crossed: it wanders left and right) */
                if (++pe_w >= PE_N) pe_w = 0;
                wl += el * 0.45f; wr += er * 0.45f;
                if (pk_e_s > 0.003f) pe_tail = (int)(8 * SR); else if (--pe_tail == 0) { __builtin_memset(PE, 0, sizeof PE); }
            }
        }
        if (pf_held[PF_GATE] || pf_gate_g < 1 || pk_gate > 0.005f) {
            pf_clk += (double)(bpm / 60.0f / SR);
            double s16 = pf_clk * 4.0; float ph = (float)(s16 - (double)(long long)s16);
            float want = pf_held[PF_GATE] ? (ph < 0.5f ? 1.0f : 0.0f) : ph < 0.5f ? 1.0f : 1.0f - pk_gate;
            pf_gate_g += (want - pf_gate_g) * 0.01f;
            wl *= pf_gate_g; wr *= pf_gate_g;
        }
        l[i] = wl; r[i] = wr;
    }
}

static void fx_init(void) { reverb_init(); tp_nz.s = 12345; for (int k = 0; k < NPRJ; k++) { MFS[k] = MF0; FX2S[k] = FX20; } }
