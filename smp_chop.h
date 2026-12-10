/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER – CHOP: one sample cut into slices, one slice per pad, from pad 1 on. Sample in, CHOP, play.
 *   HITS   cuts where something starts (a drum hit, a word): SENS says how small a start still counts
 *   EVEN   N equal pieces (a loop in time: 16 = sixteenths of a bar)
 * The slices all play from the one sample (nothing is copied). After a chop the page stays live: turning SLICES, SENS or
 * the mode cuts again at once. The region is what the pad played before the chop (its START to END).
 *   BY HAND  DATA walks the cuts, A moves the chosen one (SHIFT: fine), F1 adds a cut (where the sample plays right now,
 *            else in the middle of the chosen slice), F2 removes it, F3 = AUTO again. Moved cuts stay for this sample until
 *            MODE, SLICES or SENS are turned. */

enum { CH_HITS, CH_EVEN, CH_N };
static const char *const CHOP_NAME[CH_N] = {"HITS", "EVEN"};
static uint32_t cut[NPADS + 1]; static int ncut; /* cut[0..ncut-1] = the slices' starts, cut[ncut] = the end */
static int chop_manual, chop_cur, mc_s = -1, nmcut; static uint32_t mc_id, mcut[NPADS + 1];   /* cuts moved by hand (for one sample) · chop_cur: the one DATA points at */

static int chop_region(uint32_t *a, uint32_t *b)   /* the sample of the selected pad, and its region; -1 = none */
{
    const pad_t *P = &PAD[sel]; int s = P->smp;
    if (s < 0 || !SM[s].used) return -1;
    if (CS.s == s && CS.id == SM[s].id) { *a = CS.a; *b = CS.b; }
    else { *a = P->start; *b = P->end; }
    if (*b > SM[s].frames) *b = SM[s].frames;
    return *b > *a + 64 ? s : -1;
}

static void chop_calc(void)
{
    uint32_t a, b; int s = chop_region(&a, &b);
    ncut = 0; if (s < 0) return;
    if (chop_manual && mc_s == s && mc_id == SM[s].id) {   /* cut by hand: as they were left */
        for (int i = 0; i < nmcut; i++) cut[i] = mcut[i] < a ? a : mcut[i] > b ? b : mcut[i];
        ncut = nmcut; cut[ncut] = b; return;
    }
    chop_manual = 0;
    int n = (int)chop_n; if (n < 2) n = 2; if (n > NPADS) n = NPADS;
    if ((int)chop_mode == CH_EVEN) {
        for (int i = 0; i < n; i++) cut[i] = a + (uint32_t)((uint64_t)(b - a) * (uint64_t)i / (uint64_t)n);
        ncut = n; cut[n] = b; return;
    }
    /* HITS: in the peaks (one per 256 frames), where it gets much louder than just before */
    const sample_t *S = &SM[s];
    static struct { uint32_t bin; float str; } cand[2048]; int nc = 0;
    uint32_t b0 = a / PK + 1, b1 = b / PK; if (b1 > S->pk_n) b1 = S->pk_n;
    float need = 1.25f + (100.0f - chop_sens) * 0.03f, floor = 4.0f + (100.0f - chop_sens) * 0.12f;
    float prev_str = 0; int wsum = 0; uint32_t wlo = b0 - 1;   /* (2.1: the 8 bins before as a running sum – it runs in the audio flow) */
    for (uint32_t j = wlo; j < b0 && j < b1; j++) wsum += PKS[S->pk_off + j];
    for (uint32_t i = b0; i < b1; i++) {
        uint32_t lo = i > b0 + 7 ? i - 8 : b0 - 1;
        while (wlo < lo) { wsum -= PKS[S->pk_off + wlo]; wlo++; }
        float e = PKS[S->pk_off + i], avg = (float)wsum; int k = (int)(i - lo);
        avg = k ? avg / (float)k : 0;
        float str = e < floor ? 0 : (e + 1.0f) / (avg + 3.0f);
        float next = 0;
        if (i + 1 < b1) { float e2 = PKS[S->pk_off + i + 1], av2 = (avg * (float)k + e - (k == 8 ? PKS[S->pk_off + i - 8] : 0)) / (float)(k == 8 ? 8 : k + 1); next = e2 < floor ? 0 : (e2 + 1.0f) / (av2 + 3.0f); }
        if (str >= need && str >= prev_str && str >= next && nc < 2048) { cand[nc].bin = i; cand[nc].str = str; nc++; }
        prev_str = str;
        wsum += PKS[S->pk_off + i];              /* (bin i joins the window of the next) */
    }
    /* the strongest first, at least 50 ms apart and from the start */
    uint32_t gap = (uint32_t)(0.05f * S->rate);
    cut[0] = a; ncut = 1;
    while (ncut < n) {
        int best = -1;
        for (int i = 0; i < nc; i++) if (cand[i].str > 0 && (best < 0 || cand[i].str > cand[best].str)) best = i;
        if (best < 0) break;
        uint32_t at = cand[best].bin * PK; cand[best].str = 0;
        /* exactly: the first frame in the bin before and this one that reaches half of this bin's peak, 1 ms earlier */
        int pk = PKS[S->pk_off + cand[best].bin] << 7, half = pk / 2;
        uint32_t f0 = at >= PK ? at - PK : 0, f1 = at + PK < S->frames ? at + PK : S->frames, x = at;
        for (uint32_t f = f0; f < f1; f++) { int v = smp_v(S, f * S->ch); if (v < 0) v = -v; if (v >= half) { x = f; break; } }
        uint32_t back = (uint32_t)(0.001f * S->rate); x = x > a + back ? x - back : a;
        int ok = x > a && x + gap < b;
        for (int i = 0; i < ncut && ok; i++) { uint32_t d = x > cut[i] ? x - cut[i] : cut[i] - x; if (d < gap) ok = 0; }
        if (ok) cut[ncut++] = x;
    }
    for (int i = 1; i < ncut; i++) for (int j = i; j > 0 && cut[j] < cut[j - 1]; j--) { uint32_t t = cut[j]; cut[j] = cut[j - 1]; cut[j - 1] = t; }
    cut[ncut] = b;
}

static void chop_keep(int s)                     /* the cuts as they are now are mine (this sample) */
{
    chop_manual = 1; mc_s = s; mc_id = SM[s].id; nmcut = ncut; for (int i = 0; i <= ncut; i++) mcut[i] = cut[i];
}
static void chop_auto(void) { if (chop_manual) { chop_manual = 0; say("AUTO – THE CUTS FOUND AGAIN"); } }
static int chop_cur_ok(void) { if (chop_cur < 0) chop_cur = 0; if (chop_cur >= ncut) chop_cur = ncut ? ncut - 1 : 0; return ncut > 0; }
static int chop_zoom;                            /* CHOP: zoom 2^chop_zoom around the chosen cut (knob 4) */
static void chop_move(int dd, int fine)          /* B: the chosen cut earlier / later (not past its neighbours) – a step of the view, zoomed finer */
{
    uint32_t a, b; int s = chop_region(&a, &b); if (s < 0) return;
    chop_calc(); if (!chop_cur_ok()) return;
    if (chop_cur == 0) { say("THE START – TURN DATA TO CHOOSE A CUT"); return; }
    uint32_t step = (uint32_t)((uint64_t)(b - a) / ((fine ? 4000u : 200u) << chop_zoom)); if (step < 1) step = 1;
    uint32_t lo = cut[chop_cur - 1] + 64, hi = cut[chop_cur + 1] > 64 ? cut[chop_cur + 1] - 64 : 0, x = cut[chop_cur];
    x = dd > 0 ? (x + step > hi ? hi : x + step) : (x < lo + step ? lo : x - step);
    cut[chop_cur] = x; chop_keep(s);
}
static void chop_add(void)                       /* F1: a cut where the sample plays right now, else in the middle of the chosen slice */
{
    uint32_t a, b; int s = chop_region(&a, &b); if (s < 0) { say("NOTHING TO CHOP – SAMPLE FIRST"); return; }
    chop_calc(); if (ncut >= NPADS) { say("16 SLICES – THAT IS THE LIMIT"); return; }
    if (!ncut) { cut[0] = a; ncut = 1; cut[1] = b; }
    chop_cur_ok();
    uint32_t x = 0; for (int k = 0; k < NVOICE; k++) if (VO[k].on && VO[k].smp == s && VO[k].pos > a + 64 && VO[k].pos < b - 64) x = (uint32_t)VO[k].pos;
    if (!x) x = cut[chop_cur] + (cut[chop_cur + 1] - cut[chop_cur]) / 2;
    int at = 0; while (at < ncut && cut[at] < x) at++;   /* (in order) */
    if (at == 0 || x < cut[at - 1] + 64 || x + 64 > cut[at]) { say("TOO CLOSE TO A CUT"); return; }
    for (int i = ncut; i >= at; i--) cut[i + 1] = cut[i];
    cut[at] = x; ncut++; chop_cur = at; chop_keep(s);
    char m[24] = "CUT ", t[4]; scat(m, vg_itoa(at + 1, t), sizeof m); scat(m, " ADDED", sizeof m); say(m);
}
static void chop_del(void)                       /* F2: the chosen cut away (its slice joins the one before) */
{
    uint32_t a, b; int s = chop_region(&a, &b); if (s < 0) return;
    chop_calc(); if (!chop_cur_ok() || ncut < 2) return;
    if (chop_cur == 0) { say("THE START STAYS – CHOOSE ANOTHER CUT (DATA)"); return; }
    for (int i = chop_cur; i < ncut; i++) cut[i] = cut[i + 1];
    ncut--; if (chop_cur >= ncut) chop_cur = ncut - 1; chop_keep(s); say("CUT REMOVED");
}
static int bank_empty(int k) { for (int i = 0; i < NPADS; i++) if (PAD[k * NPADS + i].smp >= 0) return 0; return 1; }
static void chop_apply(void)
{
    if (busy()) { say("WAIT – BUSY"); return; }
    uint32_t a, b; int s = chop_region(&a, &b);
    if (s < 0) { say("NOTHING TO CHOP – SAMPLE FIRST"); return; }
    int fresh = !(CS.s == s && CS.id == SM[s].id), replaced = 0;
    if (fresh) {                                 /* a new chop: remember what it came from, the slices go onto the next empty bank */
        int k = -1, home = sel / NPADS;
        for (int j = 1; j < NBANK && k < 0; j++) if (bank_empty((home + j) % NBANK)) k = (home + j) % NBANK;
        if (k < 0) { k = (home + 1) % NBANK; replaced = 1; }
        CS.s = s; CS.id = SM[s].id; CS.a = a; CS.b = b; CS.base = k * NPADS;
        scopy(CS.name, PAD[sel].name, 20); scopy(CS.path, PAD[sel].path, sizeof CS.path); CS.dirty = PAD[sel].dirty;
    }
    chop_calc();
    if (ncut < 1) return;
    for (int i = ncut; i < NPADS; i++) {        /* the rest of the bank: empty (a re-chop to fewer slices, a full bank replaced) */
        int q = CS.base + i;
        if (PAD[q].smp >= 0 && (PAD[q].smp == s || fresh)) { voice_release(q, 0, 0); pad_set_sample(q, -1); pad_defaults(&PAD[q]); }
    }
    for (int i = 0; i < ncut; i++) {
        int q = CS.base + i; pad_t *P = &PAD[q];
        int keep = P->smp == s;                  /* re-chopping: a slice keeps how it was set to play */
        if (!keep) pad_fresh(q, s, 0);
        P->start = cut[i]; P->end = cut[i + 1];
        char t[8]; scopy(P->name, CS.name, 20); scat(P->name, " ", sizeof P->name); scat(P->name, vg_itoa(i + 1, t), sizeof P->name);
        scopy(P->path, CS.path, sizeof P->path); P->dirty = CS.dirty;
    }
    if (fresh || sel / NPADS != CS.base / NPADS || sel - CS.base >= ncut) sel = CS.base;
    bank = sel / NPADS;
    if (fresh) { char m[40] = "CHOPPED ONTO BANK "; char k[2] = { BANK_NAME[CS.base / NPADS], 0 }; scat(m, k, sizeof m); if (replaced) scat(m, " (REPLACED)", sizeof m); say(m); }
    kit_changed();
}
static int chop_live(void) { return CS.s >= 0 && PAD[sel].smp == CS.s && SM[CS.s].used && SM[CS.s].id == CS.id; }
