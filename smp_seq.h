/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER – the sequencer: 16 patterns of 16 TRACKS (MPC-style: a track records any pad and any key), each track loops
 * on its own length (1-8 bars), all played sample-exact (the audio block is split at every event).
 *   PLAY           play / stop · REC + PLAY (or SHIFT + PLAY): record – pads and keys go into the SELECTED track,
 *                  quantised, where you heard them (SDK 5: vibe_event_heard) · while it runs SHIFT + PLAY switches recording
 *   STEP           the pads are the 16 steps of a bar of the selected track, for the selected sound
 *   NOTE REPEAT    hold SEQ (K5) and a pad: it repeats at the REPEAT rate, swung, in time (and is recorded) ·
 *                  SHIFT + SEQ: repeat stays on (latch)
 *   SWING          the off sixteenths later (50 % = straight, 66 % = triplet feel)
 *   SONG           a chain of patterns, each played n times (smp_ui.h: the SONG page)
 *   MUTE           a track muted (JJOS-style: in TRACKS mode pad n mutes / unmutes track n)
 *   TRACK TYPE     SEQ: plays what was recorded into it · SAMPLE: one pad's sound, started by hand (TRACKS mode: its pad) ·
 *                  MIDI (2.0): plays nothing here – its notes go out on its MIDI channel (another synth, a drum machine)
 *   LAUNCH         NOW: a pattern change or a mute happens at once · BAR: on the next bar's one
 * A pattern's pass is as long as its longest track; a shorter track loops inside it (3 against 4 drifts on, Koala-like).
 * Time: PPQ ticks a quarter note; pos counts on from the pattern's start, every track has its own loop start (tbase). */

#define PPQ 96
#define NPAT 16
#define MAXEV 1024                               /* a pattern, all its tracks together */
#define MAXBARS 8
#define NSONG 32
enum { EVF_SKIP = 1, EVF_SEL = 2 };              /* SKIP: recorded ahead of the playhead in this pass: heard already, not again · SEL: selected on the track page */
typedef struct { uint16_t tick, len; uint8_t slot, vel, note, flags, trk, pad; } ev_t;   /* tick: in its track's loop · note 0: the pad, 1..127: a key */
/* automation: a track's channel knob (VOLUME FILTER DELAY REVERB PAN) as points in its loop, straight lines between
 * them (round the loop's end to the first). Recorded while REC runs and a knob turns: a point every 1/32, what was there
 * since the last one goes (touch – let go and the old line plays on). Edited on the track page, F5 AUTO. */
#define MAXAP 1024
#define AP_Q (PPQ / 8)
typedef struct { uint16_t tick; uint8_t trk, prm; float v; } ap_t;
enum { AP_VOL, AP_CUT, AP_DLY, AP_REV, AP_PAN, AP_N };
static const char *const AP_NAME[AP_N] = {"VOLUME", "FILTER", "DELAY", "REVERB", "PAN"};
static const float AP_LO[AP_N] = {-40, -1, 0, 0, -1}, AP_HI[AP_N] = {6, 1, 1, 1, 1};
typedef struct { uint8_t bars[NTRK]; uint16_t n, tempo; ev_t ev[MAXEV]; uint16_t na, pad2; ap_t ap[MAXAP]; } pat_t;   /* tempo: its own, in 0.1 BPM (Sven: each SEQ its tempo) · 0 = the one playing */
typedef struct { uint8_t pat, reps; } song_t;

static pat_t PATS[NPRJ][NPAT], UNDO; static int undo_of = -1;
static song_t SONGS[NPRJ][NSONG]; static int nsong = 1, song_on, song_at, song_rep;
#define PAT (PATS[prj])                          /* (the playing project's – smp_core.h) */
#define SONG (SONGS[prj])
static int playing, recording, pat, pat_next = -1, trk_sel;
static double pos;                               /* ticks since the pattern began playing */
static double pat_base;                          /* where its current pass began */
static double tbase[NTRK], tprev[NTRK];          /* each track: where its loop began, how far it has played (in its loop) */
static double clk;                               /* ticks since PLAY (or a free clock while stopped: note repeat, metronome) */
static float swing = 55, quant = 3, repeat = 3, metro = 1;   /* quant, repeat: index into Q_TICKS · metro 0 off 1 recording 2 always */
static int step_mode, step_bar, repeat_held, repeat_latch, seq_dirty;
static int mute_mode, launch_bar = 1;                /* MUTE: the pads mute tracks · launch_bar: 0 NOW (at once), 1 BAR (next bar), 2 START (next bar, a track
                                                 * switched on from its first bar – wherever its loop would be: variations) */
static uint16_t mute_m, mute_want;               /* the stopped tracks (their SEQ does not play, by hand they still do) · toggles waiting for the bar */
static long long seq_bar;                        /* the bar the playhead is in (a new one: what waits happens) */
static const char *const LAUNCH_NAME[3] = {"NOW", "BAR", "START"};
static const char *const LAUNCH_SAY[3] = {"NOW – CHANGES AT ONCE", "BAR – CHANGES ON THE NEXT BAR", "START – ON THE NEXT BAR, A TRACK FROM ITS FIRST BAR"};
enum { TT_SEQ, TT_SAMPLE, TT_MIDI, TT_LEVELS };  /* (2.7) TT_LEVELS: a sequence of one sound (tslot), its pads play it in 16 semitones – everywhere else a TT_SEQ · TT_MIDI: tslot = its channel 0..15 */
static uint8_t TTYPE[NPRJ][NTRK], TSLOT[NPRJ][NTRK];   /* a track's type, and a SAMPLE track's pad (the tracks are the same in every SEQ) */
#define ttype (TTYPE[prj])
#define tslot (TSLOT[prj])
/* a MIDI track's target (2.0, Sven: "MIDI-Spur, dann Synth-Engine wählen, wenn man eine will, sonst extern"): out on
 * its channel, or OberVave inside (obv.c) – four OberVave tracks at once, each with its program, cutoff and reso */
/* (tob_t, TOBS, TOB: smp_media.h) dest 0 MIDI out (tslot = the channel), 1 SYNTH (OberVave) · own: v = its own sound */
static int trk_midi(int t) { return t >= 0 && t < NTRK && ttype[t] == TT_MIDI; }
static int obv_part(int t)                       /* an OberVave track's part: the n-th such track (-1: a fifth) */
{
    int n = 0; for (int i = 0; i < t; i++) if (ttype[i] == TT_MIDI && TOB[i].dest) n++;
    return n < OB_PARTS ? n : -1;
}
static int trk_ch(int t)                         /* where a MIDI track's notes go: 0..15 a channel, 16 + n OberVave part n, -1 nowhere */
{
    if (!trk_midi(t)) return -1;
    if (TOB[t].dest) { int p = obv_part(t); return p < 0 ? -1 : 16 + p; }
    return tslot[t] & 15;
}
static const char *const Q_NAME[7] = {"OFF", "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T"};
static const int Q_TICKS[7] = {1, PPQ, PPQ / 2, PPQ / 4, PPQ / 8, PPQ / 3, PPQ / 6};
static const char *const METRO_NAME[3] = {"OFF", "REC", "ON"};
/* GROOVE: the swing presets of the old drum machines, as feels (no brand names) – 16th swing, 50 % straight, 66.7 % = triplets */
enum { GROOVE_N = 6 };
static const float GROOVE_PCT[GROOVE_N] = {50, 54, 58, 62, 66, 67};
static const char *const GROOVE_NAME[GROOVE_N] = {"STRAIGHT", "LIGHT", "CLASSIC", "HEAVY", "DEEP", "TRIPLET"};
static const char *groove_name(float sw) { for (int i = 0; i < GROOVE_N; i++) if (sw > GROOVE_PCT[i] - 0.5f && sw < GROOVE_PCT[i] + 0.5f) return GROOVE_NAME[i]; return 0; }

static int trk_len(int p, int t) { return PAT[p].bars[t] * 4 * PPQ; }
static uint16_t trk_used(int p) { uint16_t m = 0; for (int j = 0; j < PAT[p].n; j++) m |= (uint16_t)(1u << PAT[p].ev[j].trk); return m; }
static int pat_len(int p)                        /* a pass: the longest track with something in it (or the selected one) */
{
    uint16_t m = trk_used(p); if (p == pat) m |= (uint16_t)(1u << trk_sel);
    int b = 0; for (int t = 0; t < NTRK; t++) if (m >> t & 1u && PAT[p].bars[t] > b) b = PAT[p].bars[t];
    return (b ? b : 1) * 4 * PPQ;
}
static int pat_bars(int p) { return pat_len(p) / (4 * PPQ); }
static double host_rate = 1.0;                   /* (2.4) following a clock or a DAW: our pace against theirs, a little faster or slower (host_sync) */
static double tpf(void) { return (double)bpm * PPQ / 60.0 / (double)SR * host_rate; }   /* ticks per frame */
/* swing: inside each eighth (PPQ / 2 ticks) the first half is stretched, the second squeezed – the off sixteenths come later */
static double swung(double t)
{
    double e = PPQ / 2.0, base = (double)(long long)(t / e) * e, p = t - base, s = swing / 100.0;
    return base + (p < e / 2 ? p * (2 * s) : e * s + (p - e / 2) * (2 * (1 - s)));
}
static unsigned seq_gen;                         /* counts every change (the track page keeps a sorted view of its notes) */
static void seq_changed(void) { seq_dirty = 1; seq_gen++; kit_changed(); }

/* ---- what plays: voices started by the sequencer end after their length (gate pads, keys) ----------------------- */
#define NREL 64
static struct { double at; int slot, note, ch; } REL[NREL]; static int nrel;   /* ch: a MIDI track's note (-1: a voice) */
static void rel_add_ch(double at, int slot, int note, int ch) { if (nrel < NREL) { REL[nrel].at = at; REL[nrel].slot = slot; REL[nrel].note = note; REL[nrel].ch = ch; nrel++; } }
static void rel_add(double at, int slot, int note) { rel_add_ch(at, slot, note, -1); }

/* ---- MIDI tracks (2.0, Sven: "MIDI out pro Spur"): a pad goes out as note 36 + pad (the map the pads come in on,
 * channel 10's drums), a key as itself; from the audio sample-exact (seq_off: the frame seq_fire is at) ----------- */
static int seq_off = -1;
static int trk_ch(int t);                        /* (below: needs ttype) */
static int trk_midi(int t);
static int midi_nn(int slot, int note) { return note ? note : 36 + slot; }
static void midi_note(int ch, int on, int nn, int vel)
{
    uint8_t st = (uint8_t)((on ? 0x90 : 0x80) | (ch & 15)), d1 = (uint8_t)(nn & 127), d2 = (uint8_t)(on ? (vel < 1 ? 1 : vel > 127 ? 127 : vel) : 0);
    if (ch >= 16) { ob_note(ch - 16, on, d1, d2, seq_off >= 0 ? seq_off : 0); return; }   /* (OberVave inside) */
    if (ch < 0) return;
    if (seq_off >= 0) vibe_midi_send_at(st, d1, d2, seq_off); else vibe_midi_send(st, d1, d2);
}
static void rel_one(int i) { if (REL[i].ch >= 0) midi_note(REL[i].ch, 0, midi_nn(REL[i].slot, REL[i].note), 0); else voice_release(REL[i].slot, REL[i].note != 0, REL[i].note); }
static void rel_midi_all(void) { for (int i = 0; i < nrel; i++) if (REL[i].ch >= 0) rel_one(i); }   /* (before the list is dropped: no note hangs) */

/* the metronome: a short blip, the bar's first beat higher */
static float met_ph, met_env, met_f; static double met_last = -1;
static void met_hit(int accent) { met_env = 0.35f; met_f = accent ? 1760.0f : 1320.0f; met_ph = 0; }

/* ---- held pads (note repeat) and the live hits --------------------------------------------------------------- */
static float held_vel[NSLOT]; static uint8_t held[NSLOT];
static double rep_next[NSLOT];

static void undo_keep(void) { UNDO = PAT[pat]; undo_of = pat; }
static int ev_add(int p, int t, uint16_t tick, int slot, int vel, int note, uint16_t len)   /* its index, -1 = full */
{
    pat_t *P = &PAT[p];
    if (P->n >= MAXEV) { say("SEQ FULL"); return -1; }
    P->ev[P->n] = (ev_t){ tick, len, (uint8_t)slot, (uint8_t)vel, (uint8_t)note, 0, (uint8_t)t, 0 };
    return P->n++;
}
static void ev_delete(int p, int j) { pat_t *P = &PAT[p]; for (int k = j; k + 1 < P->n; k++) P->ev[k] = P->ev[k + 1]; P->n--; }

/* where a track is now, in its loop */
static double trk_pos(int t) { double Lt = trk_len(pat, t), tp = pos - tbase[t]; while (tp < 0) tp += Lt; while (tp >= Lt) tp -= Lt; return tp; }

/* ---- automation ------------------------------------------------------------------------------------------------- */
static float *ch_field(chan_t *C, int prm) { return prm == AP_VOL ? &C->vol : prm == AP_CUT ? &C->cut : prm == AP_DLY ? &C->dsend : prm == AP_REV ? &C->rsend : &C->pan; }
static int ap_add(int p, int t, int prm, int tick, float v)   /* its index, -1 = full */
{
    pat_t *P = &PAT[p];
    if (P->na >= MAXAP) { say("AUTOMATION FULL"); return -1; }
    P->ap[P->na] = (ap_t){ (uint16_t)tick, (uint8_t)t, (uint8_t)prm, vd_clamp(v, AP_LO[prm], AP_HI[prm]) };
    return P->na++;
}
static void ap_delete(int p, int j) { pat_t *P = &PAT[p]; for (int k = j; k + 1 < P->na; k++) P->ap[k] = P->ap[k + 1]; P->na--; }
static int ap_has(int p, int t, int prm) { const pat_t *P = &PAT[p]; for (int j = 0; j < P->na; j++) if (P->ap[j].trk == t && P->ap[j].prm == prm) return 1; return 0; }
static int ap_at(int p, int t, int prm, double tp, float *v)   /* the line's value at tick tp of the loop – 0: no points */
{
    const pat_t *P = &PAT[p]; int Lt = trk_len(p, t), a = -1, b = -1, first = -1, last = -1;
    for (int j = 0; j < P->na; j++) {
        const ap_t *A = &P->ap[j]; if (A->trk != t || A->prm != prm || A->tick >= Lt) continue;
        if (first < 0 || A->tick < P->ap[first].tick) first = j;
        if (last < 0 || A->tick > P->ap[last].tick) last = j;
        if (A->tick <= tp && (a < 0 || A->tick > P->ap[a].tick)) a = j;
        if (A->tick > tp && (b < 0 || A->tick < P->ap[b].tick)) b = j;
    }
    if (first < 0) return 0;
    double ta, tb;
    if (a < 0) { a = last; ta = (double)P->ap[a].tick - Lt; } else ta = P->ap[a].tick;
    if (b < 0) { b = first; tb = (double)P->ap[b].tick + Lt; } else tb = P->ap[b].tick;
    float va = P->ap[a].v, vb = P->ap[b].v;
    *v = tb > ta ? va + (vb - va) * (float)((tp - ta) / (tb - ta)) : va;
    return 1;
}
static int at_trk = -1, at_prm, at_tick; static uint32_t at_ms;   /* the knob being recorded (touch) */
static int at_touch(int t, int prm) { return recording && at_trk == t && at_prm == prm && ms_now - at_ms < 400u; }
static void auto_apply(void)                     /* once a block: the channels as heard – the lines where there are some */
{
    for (int t = 0; t < NTRK; t++) CHE[t] = CH[t];
    if (!playing || !PAT[pat].na) return;
    uint8_t lanes[NTRK] = {0}; const pat_t *P = &PAT[pat];
    for (int j = 0; j < P->na; j++) lanes[P->ap[j].trk] |= (uint8_t)(1u << P->ap[j].prm);
    for (int t = 0; t < NTRK; t++) for (int k = 0; k < AP_N; k++) {
        float v; if (lanes[t] >> k & 1u && !at_touch(t, k) && ap_at(pat, t, k, trk_pos(t), &v)) *ch_field(&CHE[t], k) = v;
    }
}
static int ap_between(int a, int b, int k, int Lt) { int d = (k - a + Lt) % Lt, e = (b - a + Lt) % Lt; return d > 0 && d <= e; }
static void auto_touch(int t, int prm)           /* a channel knob turned: recording – a point here, what was there since the last one goes */
{
    if (playing && !recording && ap_has(pat, t, prm)) { say("AUTOMATED – REC TO RECORD IT AGAIN · F5 AUTO ON ITS TRACK"); return; }
    if (!playing || !recording) return;
    pat_t *P = &PAT[pat]; int Lt = trk_len(pat, t), tk = (int)trk_pos(t) / AP_Q * AP_Q; if (tk >= Lt) tk = 0;
    int cont = at_touch(t, prm);
    for (int j = P->na - 1; j >= 0; j--) {
        const ap_t *A = &P->ap[j]; if (A->trk != t || A->prm != prm) continue;
        if (A->tick == tk || A->tick >= Lt || (cont && ap_between(at_tick, tk, A->tick, Lt))) ap_delete(pat, j);
    }
    ap_add(pat, t, prm, tk, *ch_field(&CH[t], prm));
    at_trk = t; at_prm = prm; at_tick = tk; at_ms = ms_now | 1u; seq_changed();
}

/* a live hit while recording: where it was heard, quantised, into the selected track */
static int rec_open[NSLOT]; static uint16_t rec_open_tick[NSLOT]; static double rec_open_pos[NSLOT], key_pos[128];   /* (_pos: where it was pressed, not quantised) */
static double heard_pos(void)
{
    double p = pos; uint64_t f;
    if (ev_heard(&f) && f <= frames_done) p -= (double)(frames_done - f) * tpf();   /* (2.1: as it came, queued with the event) */
    return p;
}
static void rec_hit(int slot, float vel, int note, double at)
{
    if (!playing || !recording || ttype[trk_sel] == TT_SAMPLE) return;   /* (a SAMPLE track records nothing) */
    int t = trk_sel; double Lt = trk_len(pat, t), q = Q_TICKS[(int)quant];
    double tp = at - tbase[t]; while (tp < 0) tp += Lt; while (tp >= Lt) tp -= Lt;
    double tq = (int)quant ? (double)(long long)((tp + q / 2) / q) * q : tp;
    while (tq >= Lt) tq -= Lt;
    int j = ev_add(pat, t, (uint16_t)tq, slot, (int)(vel * 127.0f + 0.5f), note, (uint16_t)(PPQ / 8));
    if (j < 0) return;
    if (swung(tq) > tprev[t]) PAT[pat].ev[j].flags |= EVF_SKIP;   /* (still ahead in this pass: heard it live already) */
    if (!note) { rec_open[slot] = 1; rec_open_tick[slot] = (uint16_t)tq; rec_open_pos[slot] = tp; } else key_pos[note & 127] = tp;
    seq_changed();
}
static void rec_unhit(int slot, int note)        /* the length of a held pad / key */
{
    if (!playing || !recording) return;
    pat_t *P = &PAT[pat]; int t = trk_sel; double Lt = trk_len(pat, t);
    for (int j = P->n - 1; j >= 0; j--) {
        ev_t *E = &P->ev[j];
        if (E->trk != t || E->slot != slot || E->note != note || E->len != PPQ / 8) continue;
        if (!note && (!rec_open[slot] || E->tick != rec_open_tick[slot])) continue;
        double d = trk_pos(t) - (note ? key_pos[note & 127] : rec_open_pos[slot]); while (d < 0) d += Lt;   /* (as long as it was held: a hit quantised later than it was pressed made a stripe over the whole loop) */
        E->len = (uint16_t)(d < 6 ? 6 : d > Lt ? Lt : d);
        break;
    }
    if (!note) rec_open[slot] = 0;
}

static void seq_place(double at)                 /* playing: the pattern from tick `at` of a pass, every track at its place */
{
    pos = at; pat_base = 0;
    for (int t = 0; t < NTRK; t++) { double Lt = trk_len(pat, t); tbase[t] = (double)(long long)(at / Lt) * Lt; tprev[t] = at - tbase[t] - 1e-6; }
    for (int j = 0; j < PAT[pat].n; j++) PAT[pat].ev[j].flags &= (uint8_t)~EVF_SKIP;   /* (the selection stays) */
    seq_bar = (long long)(at / (4 * PPQ) + 1e-6);
}
/* a DAW that plays (the plugin, vibe_transport): the pattern sits on its bars – started, it begins where the DAW is
 * (bar 5 of the song = bar 1 of a 4-bar pattern again), and a jump there (its loop, a click in the timeline) jumps here
 * too. Our own PLAY while the DAW plays: on its grid as well. A song (SONG) starts from its top as before. */
/* each SEQ its tempo (Sven): a SEQ that comes (by hand, the bar, the song, a project) brings its own – one never set
 * keeps the one playing; the tempo knob sets the playing SEQ's. A DAW or a MIDI clock still leads. */
static int tempo_pat = -1, tempo_prj = -1;
static void seq_tempo(void)
{
    if (pat == tempo_pat && prj == tempo_prj) return;
    tempo_pat = pat; tempo_prj = prj;
    int t = PAT[pat].tempo; if (t >= 400 && t <= 2400 && !bpm_host) bpm = t / 10.0f;
}
static int host_place, cnt_on; static double host_exp = -1;
static void host_sync(int n)
{
    const vibe_transport_info *T = vibe_transport();
    if (!T || !T->has || !T->playing || !playing || cnt_on) { host_exp = -1; host_place = 0; host_rate = 1.0; return; }
    double h = T->beat * PPQ, e = host_exp >= 0 ? h - host_exp : 0;   /* e: how far the master is ahead of where we are */
    int jump = e > PPQ / 16 || e < -PPQ / 16;
    if (!song_on && (host_place || jump)) {
        double L = pat_len(pat), c = h - (double)(long long)(h / L) * L; if (c < 0) c += L;
        pat_next = -1; seq_place(c);
    }
    if (host_exp < 0 || host_place || jump) { host_exp = h; e = 0; }
    host_place = 0;
    /* (2.4, 11.12.2026) the drift: two devices never count the same seconds (their sound cards' clocks; the tempo of a MIDI clock
       comes in tenths) – a VIBE and a VIBE Micro were a 64th apart after eight bars. Our pace follows the master's position:
       up to 3 % faster or slower, gone within a third of a second; a jump (above) is still a jump. host_exp is where we are, in
       the master's beats. */
    double r = e / (PPQ * 0.5); host_rate = 1.0 + (r > 0.03 ? 0.03 : r < -0.03 ? -0.03 : r);
    host_exp += n * tpf();
}
/* the count-in: recording from a stop waits one bar of metronome (METRO REC / ON; OFF = at once). Hits in its last
 * eighth belong to the first beat – they are recorded there once it runs. */
static int cnt_on; static double cnt_len = 4 * PPQ;
#define NEARLY 8
static struct { int slot, note; float vel; } EARLY[NEARLY]; static int nearly;
static void seq_go(int rec);
static int cnt_off;                              /* (9.12., the MPC's SHIFT + PAD 4 COUNT-IN) 1 = recording starts at once, the metronome or not */
static int seq_start(int rec)                    /* 1: the count-in began (or was cancelled) – it says so itself */
{
    if (cnt_on) { cnt_on = 0; if (rec) { say("COUNT-IN STOPPED"); return 1; } }
    if (rec && metro >= 1 && !cnt_off) { cnt_on = 1; nearly = 0; clk = 0; met_last = -1; rel_midi_all(); nrel = 0; say("COUNT-IN  1"); return 1; }
    seq_go(rec); return 0;
}
static void seq_go(int rec)
{
    rel_midi_all(); playing = 1; recording = rec; clk = 0; nrel = 0; pf_clk = 0; met_last = -1;
    mute_m ^= mute_want; mute_want = 0;
    if (song_on) { song_at = 0; song_rep = 0; pat = SONG[0].pat; }
    seq_place(0); host_place = 1;              /* (a DAW that plays: onto its bars, host_sync) */
    if (rec) undo_keep();
    vibe_transport_out(1);
}
static void rec_hit(int slot, float vel, int note, double at);
static void cnt_fire(void)                       /* the count-in's beats, then the start */
{
    if (clk >= cnt_len - 1e-6) {
        cnt_on = 0; seq_go(1); say("RECORDING");
        for (int i = 0; i < nearly; i++) rec_hit(EARLY[i].slot, EARLY[i].vel, EARLY[i].note, 0);
        nearly = 0; return;
    }
    double b = (double)(long long)(clk / PPQ + 1e-6) * PPQ;
    if (clk - b < tpf() * 1.01 + 1e-9 && b != met_last) {
        int k = (int)(b / PPQ + 0.5); met_hit(k == 0); met_last = b;
        char m[16] = "COUNT-IN  "; char t[4] = { (char)('1' + k), 0 }; scat(m, t, sizeof m); say(m);
    }
}
static void cnt_early(int slot, float vel, int note)   /* a hit just before the count-in ends: onto the first beat */
{
    if (!cnt_on || clk < cnt_len - PPQ / 2 || nearly >= NEARLY) return;
    EARLY[nearly].slot = slot; EARLY[nearly].vel = vel; EARLY[nearly].note = note; nearly++;
}
static void seq_stop(void)
{
    if (cnt_on) { cnt_on = 0; say("COUNT-IN STOPPED"); }
    if (!playing) { pos = 0; pat_base = 0; return; }
    playing = 0; recording = 0; pat_next = -1;
    for (int i = 0; i < nrel; i++) rel_one(i);
    nrel = 0;
    vibe_transport_out(0);
}
static void pat_choose(int p)                    /* stopped: at once · playing: NOW at once (same place), BAR on the next bar */
{
    if (p < 0) p = 0; if (p >= NPAT) p = NPAT - 1;
    if (!playing) { pat = p; pos = 0; pat_base = 0; return; }
    if (p == pat) { pat_next = -1; return; }
    if (launch_bar || song_on) { pat_next = p; return; }
    double c = pos - pat_base; pat_next = -1; pat = p;
    double L = pat_len(p); while (c >= L) c -= L;
    seq_place(c);
}
static void mute_release(uint16_t m) { voices_cut_trk(m); }   /* tracks just stopped: what they play now ends */
static void trk_trigger(int t, float vel)        /* a SAMPLE track started by hand: its pad, into its channel */
{
    if (ttype[t] != TT_SAMPLE || (mute_m >> t & 1u)) return;
    vo_trk = t; voice_start(tslot[t], vel, 0, 0);
}
static void mute_toggle(uint16_t m)              /* tracks muted / back: NOW at once, BAR on the next bar */
{
    if (!playing || !launch_bar) { mute_m ^= m; mute_release(m & mute_m); }
    else mute_want ^= m;
    seq_changed();
}

static void rec_bar(int off);                    /* smp_rec.h: RESAMPLE waits for a pattern's start */
static int prj_next = -1;                        /* a project waiting for this SEQ's pass to end (smp_prj.h) */
static void prj_switch(int k);

/* ---- the audio: what is due now, how long until the next thing --------------------------------------------- */
static void ev_play(ev_t *E)
{
    if (E->flags & EVF_SKIP) { E->flags &= (uint8_t)~EVF_SKIP; return; }
    if (mute_m >> E->trk & 1u || ttype[E->trk] == TT_SAMPLE) return;
    if (trk_midi(E->trk)) {                      /* out, or OberVave: never a sample */
        int ch = trk_ch(E->trk);
        if (ch >= 0) { midi_note(ch, 1, midi_nn(E->slot, E->note), E->vel); rel_add_ch(clk + (E->len ? E->len : PPQ / 8), E->slot, E->note, ch); }
        return;
    }
    vo_trk = E->trk; voice_start(E->slot, E->vel / 127.0f, E->note != 0, E->note);
    if (E->note || PAD[E->slot].mode != MODE_ONESHOT) rel_add(clk + E->len, E->slot, E->note);
}
static void seq_fire(int off)
{
    seq_off = off;
    if (cnt_on) cnt_fire();
    double L = pat_len(pat);
    if (playing && pos - pat_base >= L - 1e-6) { /* a pass ends: the next (song, a chosen one) or this one on */
        int np = pat;
        if (prj_next >= 0) {                     /* the next project: from its start (its SEQ, or its song) */
            double r = pos - pat_base - L; if (r < 0) r = 0;
            prj_switch(prj_next); seq_place(r);
        } else {
            if (song_on && nsong > 0) {
                if (++song_rep >= SONG[song_at].reps) { song_rep = 0; song_at = (song_at + 1) % nsong; }
                np = SONG[song_at].pat; pat_next = -1;
            } else if (pat_next >= 0) { np = pat_next; pat_next = -1; }
            if (np != pat || song_on) { double r = pos - pat_base - L; if (r < 0) r = 0; pat = np; seq_place(r); }
            else pat_base += L;                  /* (the same again: the tracks run on – a 3-bar track drifts over a 4-bar one) */
        }
        rec_bar(off);
    }
    if (playing) {                               /* a new bar: the mutes and the pattern that waited for it (BAR) */
        long long b = (long long)(pos / (4 * PPQ) + 1e-6);
        if (b != seq_bar) {
            seq_bar = b;
            if (mute_want) {
                uint16_t m = mute_want; mute_want = 0; mute_m ^= m; mute_release(m & mute_m);
                if (launch_bar == 2) for (int t = 0; t < NTRK; t++) if (m >> t & 1u && !(mute_m >> t & 1u)) {   /* START: on from its first bar, now */
                    tbase[t] = (double)b * 4 * PPQ; tprev[t] = -1e-6;   /* (its loop begins at this bar: its tick 0 is due) */
                }
            }
            if (pat_next >= 0 && !song_on && b > 0) { int n = pat_next; pat_next = -1; pat = n; seq_place(pos - (double)b * 4 * PPQ); rec_bar(off); }
        }
    }
    if (playing) {
        pat_t *P = &PAT[pat];
        double hi[NTRK]; uint16_t wrap = 0;
        for (int t = 0; t < NTRK; t++) {         /* a track at its loop's end: play its tail, then from its start */
            double Lt = trk_len(pat, t), tp = pos - tbase[t];
            if (tp >= Lt - 1e-6) wrap |= (uint16_t)(1u << t);
            hi[t] = tp + 1e-6;
        }
        if (wrap) {
            for (int j = 0; j < P->n; j++) { ev_t *E = &P->ev[j]; double s = swung(E->tick);
                if (wrap >> E->trk & 1u && E->tick < trk_len(pat, E->trk) && s > tprev[E->trk]) ev_play(E); }
            for (int t = 0; t < NTRK; t++) if (wrap >> t & 1u) {
                double Lt = trk_len(pat, t);
                while (pos - tbase[t] >= Lt - 1e-6) tbase[t] += Lt;
                tprev[t] = -1e-6; hi[t] = pos - tbase[t] + 1e-6;
            }
            for (int j = 0; j < P->n; j++) if (wrap >> P->ev[j].trk & 1u) P->ev[j].flags &= (uint8_t)~EVF_SKIP;
        }
        for (int j = 0; j < P->n; j++) {
            ev_t *E = &P->ev[j]; int t = E->trk; double s = swung(E->tick);
            if (E->tick < trk_len(pat, t) && s > tprev[t] && s <= hi[t]) ev_play(E);
        }
        for (int t = 0; t < NTRK; t++) tprev[t] = hi[t];
    }
    for (int i = 0; i < nrel; i++) if (REL[i].at <= clk + 1e-6) { rel_one(i); REL[i--] = REL[--nrel]; }
    /* note repeat: held pads, on the repeat grid of the clock, swung */
    if (repeat_held || repeat_latch) {
        double q = Q_TICKS[(int)repeat < 1 ? 3 : (int)repeat];
        for (int s = 0; s < NSLOT; s++) {
            if (!held[s] || rep_next[s] > clk + 1e-6) continue;
            if (trk_midi(trk_sel)) { int ch = trk_ch(trk_sel); if (ch >= 0) { midi_note(ch, 1, midi_nn(s, 0), (int)(held_vel[s] * 127)); rel_add_ch(clk + q * 0.5, s, 0, ch); } }
            else voice_start(s, held_vel[s], 0, 0);
            if (playing && recording) { rec_hit(s, held_vel[s], 0, pos); rec_open[s] = 0; }
            double k = (double)(long long)(clk / q + 1e-6) + 1; rep_next[s] = swung(k * q);
            if (rep_next[s] <= clk) rep_next[s] = clk + q;
        }
    }
    /* the metronome, on the beats */
    if ((metro >= 2 && playing) || (metro >= 1 && playing && recording)) {
        double b = (double)(long long)(pos / PPQ + 1e-6) * PPQ;
        if (pos - b < tpf() * 1.01 + 1e-9 && b != met_last) { met_hit(((int)((b - pat_base) / PPQ)) % 4 == 0); met_last = b; }
    }
}
static int seq_until(int max)                    /* frames until the next thing that must happen exactly */
{
    double t = tpf(), next = 1e18;
    if (playing) {
        const pat_t *P = &PAT[pat];
        for (int j = 0; j < P->n; j++) {
            const ev_t *E = &P->ev[j]; double s = swung(E->tick);
            if (s > tprev[E->trk] && E->tick < trk_len(pat, E->trk)) { double d = s - (pos - tbase[E->trk]); if (d < next) next = d; }
        }
        for (int k = 0; k < NTRK; k++) { double e = trk_len(pat, k) - (pos - tbase[k]); if (e < next) next = e; }
        double e = pat_len(pat) - (pos - pat_base); if (e < next) next = e;
        double b = (double)((long long)(pos / PPQ) + 1) * PPQ - pos; if (b < next) next = b;
    }
    if (cnt_on) { double b = (double)((long long)(clk / PPQ + 1e-6) + 1) * PPQ - clk; if (b < next) next = b; }
    for (int i = 0; i < nrel; i++) if (REL[i].at - clk < next) next = REL[i].at - clk;
    if (repeat_held || repeat_latch) for (int s = 0; s < NSLOT; s++) if (held[s] && rep_next[s] - clk < next) next = rep_next[s] - clk;
    double f = next / t;
    if (f < 1) return 1;
    return f < max ? (int)(f + 0.999) : max;
}
static void seq_advance(int n) { double d = n * tpf(); clk += d; if (playing) pos += d; }

static void met_render(float *l, float *r, int n)
{
    if (met_env < 0.0005f) return;
    float dc = vd_coef(0.025f, SR);
    for (int i = 0; i < n; i++) { float x = vd_sin(met_ph) * met_env; met_ph += met_f / SR; if (met_ph >= 1) met_ph -= 1; met_env *= dc; l[i] += x; r[i] += x; }
}

/* ---- the pads and keys, through the sequencer (recording, repeat) ----------------------------------------- */
static uint8_t hit_to[NSLOT];                    /* where a held pad's hit went: 0 not known · 1 a voice · 3 + trk_ch (a MIDI / SYNTH track) */
static void hit(int slot, float vel)
{
    held[slot] = 1; held_vel[slot] = vel;
    if (repeat_held || repeat_latch) {           /* the first one at once, the next on the grid */
        double q = Q_TICKS[(int)repeat < 1 ? 3 : (int)repeat], k = (double)(long long)(clk / q + 1e-6) + 1;
        rep_next[slot] = swung(k * q);
    }
    if (hit_to[slot] >= 2) midi_note(hit_to[slot] - 3, 0, midi_nn(slot, 0), 0);   /* (again before let go) */
    if (trk_midi(trk_sel)) { hit_to[slot] = (uint8_t)(trk_ch(trk_sel) + 3); midi_note(trk_ch(trk_sel), 1, midi_nn(slot, 0), (int)(vel * 127)); }   /* (a MIDI track: played out there, not here) */
    else { hit_to[slot] = 1; voice_start(slot, vel, 0, 0); }
    rec_hit(slot, vel, 0, heard_pos()); cnt_early(slot, vel, 0);
}
static void unhit(int slot)                      /* the off goes where the hit went: the track may be another by then */
{
    held[slot] = 0;
    int to = hit_to[slot] ? hit_to[slot] : trk_midi(trk_sel) ? trk_ch(trk_sel) + 3 : 1;
    if (to == 1) voice_release(slot, 0, 0); else midi_note(to - 3, 0, midi_nn(slot, 0), 0);
    hit_to[slot] = 0; rec_unhit(slot, 0);
}
static void key_hit(int note, float vel) { if (trk_midi(trk_sel)) midi_note(trk_ch(trk_sel), 1, note, (int)(vel * 127)); else voice_start(sel, vel, 1, note); rec_hit(sel, vel, note, heard_pos()); cnt_early(sel, vel, note); }
static void key_unhit(int note) { if (trk_midi(trk_sel)) midi_note(trk_ch(trk_sel), 0, note, 0); else for (int p = 0; p < NSLOT; p++) voice_release(p, 1, note); rec_unhit(sel, note); }

/* ---- edits (on the selected track) -------------------------------------------------------------------------- */
static int step_find(int step, int slot)
{
    int t0 = step_bar * 4 * PPQ + step * (PPQ / 4); const pat_t *P = &PAT[pat];
    for (int j = 0; j < P->n; j++) { const ev_t *E = &P->ev[j]; if (E->trk == trk_sel && E->slot == slot && !E->note && E->tick >= t0 && E->tick < t0 + PPQ / 4) return j; }
    return -1;
}
static void step_toggle(int step, float vel)     /* STEP: the selected sound on step `step` of the bar shown */
{
    int j = step_find(step, sel);
    if (j >= 0) ev_delete(pat, j);
    else ev_add(pat, trk_sel, (uint16_t)(step_bar * 4 * PPQ + step * (PPQ / 4)), sel, (int)(vel * 127.0f + 0.5f), 0, PPQ / 4);
    seq_changed();
}
static int step_on(int step, int slot) { return step_find(step, slot) >= 0; }
static void pat_erase_slot(int slot) { undo_keep(); for (int j = PAT[pat].n - 1; j >= 0; j--) if (PAT[pat].ev[j].trk == trk_sel && PAT[pat].ev[j].slot == slot) ev_delete(pat, j); seq_changed(); }
static void trk_solo(void)                       /* only the selected track (the others muted) – again: all back */
{
    uint16_t others = (uint16_t)(0xFFFFu & ~(1u << trk_sel)), em = mute_m ^ mute_want;
    if (em == others) { mute_toggle(em); say("SOLO OFF"); }
    else { char m[24] = "SOLO T", t[4]; scat(m, vg_itoa(trk_sel + 1, t), sizeof m); mute_toggle((uint16_t)(em ^ others)); say(m); }
}
static int trk_soloed(void) { return (mute_m ^ mute_want) == (uint16_t)(0xFFFFu & ~(1u << trk_sel)); }
static void trk_clear(void)
{
    undo_keep(); for (int j = PAT[pat].n - 1; j >= 0; j--) if (PAT[pat].ev[j].trk == trk_sel) ev_delete(pat, j);
    for (int j = PAT[pat].na - 1; j >= 0; j--) if (PAT[pat].ap[j].trk == trk_sel) ap_delete(pat, j);   /* (its automation too) */
    seq_changed();
}
static void pat_clear(void) { undo_keep(); PAT[pat].n = 0; PAT[pat].na = 0; seq_changed(); }
static void pat_undo(void)
{
    if (undo_of != pat) { say("NOTHING TO UNDO"); return; }
    static pat_t t; t = PAT[pat]; PAT[pat] = UNDO; UNDO = t;   /* (static: 16 KB with the automation, not on the stack) */
    for (int j = 0; j < PAT[pat].n; j++) PAT[pat].ev[j].flags = 0;
    say("UNDONE (AGAIN = REDO)"); seq_changed();
}
static void pat_copy(void)                       /* into the next empty pattern, which then plays */
{
    for (int k = 1; k < NPAT; k++) {
        int q = (pat + k) % NPAT;
        if (PAT[q].n == 0 && PAT[q].na == 0) { PAT[q] = PAT[pat]; pat_choose(q); char m[24] = "COPIED TO SEQ "; char t[4]; scat(m, vg_itoa(q + 1, t), sizeof m); say(m); seq_changed(); return; }
    }
    say("NO EMPTY SEQ");
}
static int playing_now(void) { return playing; }
static int song_ticks(void)                      /* one pass of the beat: the pattern, or the whole song */
{
    if (!song_on) return pat_len(pat);
    int t = 0; for (int i = 0; i < nsong; i++) t += SONG[i].reps * pat_len(SONG[i].pat);
    return t;
}
static int beat_has_notes(void) { if (!song_on) return PAT[pat].n > 0; for (int i = 0; i < nsong; i++) if (PAT[SONG[i].pat].n) return 1; return 0; }
static void seq_init(void) { for (int i = 0; i < NPAT; i++) for (int t = 0; t < NTRK; t++) PAT[i].bars[t] = 2; SONG[0] = (song_t){0, 1}; nsong = 1; }

/* ---- the demo: two patterns and a song for the demo kit (smp_media.h: demo_kit) ----------------------------- */
static void demo_beat(void)
{
    const int S16 = PPQ / 4;
    pat_t *A = &PAT[0], *B = &PAT[1];
    A->n = 0; B->n = 0;
    static const int8_t TR[NSLOT] = { 0, 1, 1, 2, 2, 3, -1, -1, 4, -1, 5, 6, -1, -1, 3 };   /* the demo's tracks: KICK SNARE HATS PERC 808 CHORD STAB */
#define ev_insert(p, tick, slot, vel, note, len) ev_add(p, TR[slot], tick, slot, vel, note, len)
    for (int bar = 0; bar < 2; bar++) {
        int o = bar * 16;
        int kicks[] = {0, 7, 10}; for (int k = 0; k < 3; k++) ev_insert(0, (uint16_t)((o + kicks[k]) * S16), 0, 120, 0, S16);
        if (bar) ev_insert(0, (uint16_t)((o + 13) * S16), 0, 90, 0, S16);
        ev_insert(0, (uint16_t)((o + 4) * S16), 1, 112, 0, S16); ev_insert(0, (uint16_t)((o + 12) * S16), 1, 118, 0, S16);
        for (int k = 0; k < 16; k += 2) ev_insert(0, (uint16_t)((o + k) * S16), k == 14 && bar ? 4 : 3, k % 4 ? 70 : 96, 0, S16);
        ev_insert(0, (uint16_t)((o + 3) * S16), 5, 60, 0, S16);
        /* the 808: C, then Eb / G (keys: note 60 = as sampled) */
        ev_insert(0, (uint16_t)(o * S16), 8, 110, 60, (uint16_t)(6 * S16));
        ev_insert(0, (uint16_t)((o + 10) * S16), 8, 100, bar ? 67 : 63, (uint16_t)(4 * S16));
        ev_insert(0, (uint16_t)(o * S16), 10, 80, 0, (uint16_t)(16 * S16));
    }
    *B = *A;                                     /* B: the same with the clap, the stab and an open hat more */
    for (int bar = 0; bar < 2; bar++) {
        int o = bar * 16;
        ev_insert(1, (uint16_t)((o + 12) * S16), 2, 100, 0, S16);
        ev_insert(1, (uint16_t)((o + 6) * S16), 11, 85, 0, S16); ev_insert(1, (uint16_t)((o + 14) * S16), 11, 70, 0, S16);
        ev_insert(1, (uint16_t)((o + 6) * S16), 4, 70, 0, S16);
    }
    ev_insert(1, (uint16_t)(30 * S16), 14, 90, 0, S16);
#undef ev_insert
    SONG[0] = (song_t){0, 2}; SONG[1] = (song_t){1, 2}; SONG[2] = (song_t){0, 1}; SONG[3] = (song_t){1, 1}; nsong = 4;
    bpm = 92; swing = 56; pat = 0;
    PAD[3].choke = 1; PAD[4].choke = 1; PAD[8].gain = -3;          /* the hats: closed cuts open */
    PAD[8].rsend = 0.1f; PAD[10].rsend = 0.35f; PAD[10].dsend = 0.15f; PAD[11].dsend = 0.3f; PAD[1].rsend = 0.15f; PAD[2].rsend = 0.25f;
    seq_changed();
}

/* ---- saved: the patterns, the song, the tempo (seq.bin – written with the kit, smp_media.h) ------------------- *
 * SEQ2: a header, then per pattern its track lengths, its count and only the events it has. SEQ1 (1.0-1.2: one sound a
 * row) is read too: every sound of an old pattern becomes a track of its own. */
#define SEQ_MAGIC 0x34514553u                    /* "SEQ4": + the automation, after each pattern's events (1.14) */
#define SEQ3_MAGIC 0x33514553u                   /* "SEQ3": + the tracks' channels and types (1.6) */
#define SEQ2_MAGIC 0x32514553u
#define SEQ1_MAGIC 0x31514553u
typedef struct { uint32_t magic, size; float bpm, swing, quant, repeat, metro; int32_t pat, song_on, nsong, launch, mute; song_t song[NSONG]; } seq_head2;
typedef struct { seq_head2 h; chan_t ch[NTRK]; uint8_t type[NTRK], slot[NTRK]; } seq_head;
typedef struct { uint16_t tick, len; uint8_t slot, vel, note, flags; } ev1_t;
typedef struct { uint8_t bars, pad1; uint16_t n; ev1_t ev[512]; } pat1_t;
typedef struct { uint32_t magic, size; float bpm, swing, quant, repeat, metro; int32_t pat, song_on, nsong; song_t song[NSONG]; pat1_t p[NPAT]; } seq1_file;
static uint8_t SQB[sizeof(seq_head) + NPAT * (NTRK + 4 + MAXEV * sizeof(ev_t) + 4 + MAXAP * sizeof(ap_t)) + 16];
static void seq_write(void)
{
    if (!seq_dirty) return;
    seq_head H = { { SEQ_MAGIC, 0, bpm, swing, quant, repeat, metro, pat, song_on, nsong, launch_bar, (int32_t)(mute_m ^ mute_want), {{0}} }, {{0}}, {0}, {0} };
    for (int i = 0; i < NSONG; i++) H.h.song[i] = SONG[i];
    for (int t = 0; t < NTRK; t++) { H.ch[t] = CH[t]; H.type[t] = ttype[t]; H.slot[t] = tslot[t]; }
    uint32_t at = sizeof H;
    for (int p = 0; p < NPAT; p++) {
        for (int t = 0; t < NTRK; t++) SQB[at++] = PAT[p].bars[t];
        SQB[at++] = (uint8_t)PAT[p].n; SQB[at++] = (uint8_t)(PAT[p].n >> 8); SQB[at++] = (uint8_t)PAT[p].tempo; SQB[at++] = (uint8_t)(PAT[p].tempo >> 8);   /* (its tempo: 2.0, where 1.x left 0) */
        for (int j = 0; j < PAT[p].n; j++) { ev_t E = PAT[p].ev[j]; E.flags = 0; __builtin_memcpy(SQB + at, &E, sizeof E); at += sizeof E; }   /* (2.1: memcpy – it runs in the audio flow) */
        SQB[at++] = (uint8_t)PAT[p].na; SQB[at++] = (uint8_t)(PAT[p].na >> 8); at += 2;
        __builtin_memcpy(SQB + at, PAT[p].ap, (size_t)PAT[p].na * sizeof(ap_t)); at += (uint32_t)PAT[p].na * sizeof(ap_t);
    }
    H.h.size = at; for (uint32_t k = 0; k < sizeof H; k++) SQB[k] = ((uint8_t *)&H)[k];
    st_write("seq.bin", SQB, (int)at);
    seq_dirty = 0;
}
static void seq_common(float b, float sw, float q, float r, float m, int p, int so, int ns, const song_t *sg)
{
    bpm = vd_clamp(b, 40, 240); swing = sw; quant = q; repeat = r; metro = m;
    pat = p >= 0 && p < NPAT ? p : 0; song_on = so; nsong = ns > 0 && ns <= NSONG ? ns : 1;
    for (int i = 0; i < NSONG; i++) { SONG[i] = sg[i]; if (SONG[i].pat >= NPAT) SONG[i].pat = 0; }
}
static int seq_read(void)
{
    int got = st_read("seq.bin", SQB, sizeof SQB);
    if (got < 8) return 0;
    uint32_t magic = *(uint32_t *)SQB;
    if (magic == SEQ1_MAGIC && got == (int)sizeof(seq1_file)) {   /* 1.0-1.2: a sound a row – a track each */
        const seq1_file *F = (const seq1_file *)SQB;
        if (F->size != sizeof(seq1_file)) return 0;
        seq_common(F->bpm, F->swing, F->quant, F->repeat, F->metro, F->pat, F->song_on, F->nsong, F->song);
        for (int p = 0; p < NPAT; p++) {
            const pat1_t *O = &F->p[p]; int8_t map[NSLOT]; int nt = 0; int n = O->n <= 512 ? O->n : 0;
            for (int s = 0; s < NSLOT; s++) map[s] = -1;
            for (int s = 0; s < NSLOT; s++) for (int j = 0; j < n; j++) if (O->ev[j].slot == s) { map[s] = (int8_t)(nt < NTRK - 1 ? nt++ : NTRK - 1); break; }
            int bars = O->bars >= 1 && O->bars <= 4 ? O->bars : 2;
            for (int t = 0; t < NTRK; t++) PAT[p].bars[t] = (uint8_t)bars;
            PAT[p].n = 0; PAT[p].na = 0;
            for (int j = 0; j < n; j++) { const ev1_t *E = &O->ev[j]; if (E->slot < NSLOT && map[E->slot] >= 0) ev_add(p, map[E->slot], E->tick, E->slot, E->vel, E->note, E->len); }
        }
        seq_dirty = 1;                           /* (written back as SEQ4) */
        return 1;
    }
    if ((magic != SEQ_MAGIC && magic != SEQ3_MAGIC && magic != SEQ2_MAGIC) || got < (int)sizeof(seq_head2)) return 0;
    const seq_head2 *H = (const seq_head2 *)SQB;
    if (H->size != (uint32_t)got) return 0;
    seq_common(H->bpm, H->swing, H->quant, H->repeat, H->metro, H->pat, H->song_on, H->nsong, H->song);
    launch_bar = H->launch >= 0 && H->launch <= 2 ? H->launch : 1; mute_m = (uint16_t)H->mute;
    uint32_t at = sizeof(seq_head2);
    if (magic != SEQ2_MAGIC) {                   /* SEQ3 / SEQ4: the channels and the types too */
        if (got < (int)sizeof(seq_head)) return 0;
        const seq_head *H3 = (const seq_head *)SQB;
        for (int t = 0; t < NTRK; t++) { CH[t] = H3->ch[t]; ttype[t] = H3->type[t] <= TT_LEVELS ? H3->type[t] : TT_SEQ; tslot[t] = H3->slot[t] < NSLOT ? H3->slot[t] : 0; }
        at = sizeof(seq_head);
    } else seq_dirty = 1;
    for (int p = 0; p < NPAT; p++) {
        if (at + NTRK + 4 > (uint32_t)got) return 0;
        for (int t = 0; t < NTRK; t++) { int b = SQB[at++]; PAT[p].bars[t] = (uint8_t)(b >= 1 && b <= MAXBARS ? b : 2); }
        int n = SQB[at] | SQB[at + 1] << 8, tp = SQB[at + 2] | SQB[at + 3] << 8; at += 4;
        PAT[p].tempo = (uint16_t)(tp >= 400 && tp <= 2400 ? tp : 0);
        if (n > MAXEV || at + (uint32_t)n * sizeof(ev_t) > (uint32_t)got) return 0;
        for (int j = 0; j < n; j++) { ev_t *E = &PAT[p].ev[j]; for (uint32_t k = 0; k < sizeof *E; k++) ((uint8_t *)E)[k] = SQB[at + k]; at += sizeof *E; if (E->trk >= NTRK) E->trk = NTRK - 1; if (E->slot >= NSLOT) E->slot = 0; }
        PAT[p].n = (uint16_t)n; PAT[p].na = 0;
        if (magic == SEQ_MAGIC) {                /* SEQ4: its automation */
            if (at + 4 > (uint32_t)got) return 0;
            int na = SQB[at] | SQB[at + 1] << 8; at += 4;
            if (na > MAXAP || at + (uint32_t)na * sizeof(ap_t) > (uint32_t)got) return 0;
            for (int j = 0; j < na; j++) {
                ap_t A; for (uint32_t k = 0; k < sizeof A; k++) ((uint8_t *)&A)[k] = SQB[at + k]; at += sizeof A;
                if (A.trk < NTRK && A.prm < AP_N && A.v == A.v) { A.v = vd_clamp(A.v, AP_LO[A.prm], AP_HI[A.prm]); PAT[p].ap[PAT[p].na++] = A; }
            }
        } else seq_dirty = 1;                    /* (written back as SEQ4) */
    }
    return 1;
}

/* ---- OberVave tracks (2.0): each block the parts follow the tracks (which track, its program, cutoff, reso), the
 * engine renders, and each part's sound goes into its track's bus – the track's channel (volume, pan, filter, sends)
 * as for a sample ------------------------------------------------------------------------------------------------ */
/* SAVE SOUND (Sven): the user's sounds, programs 71-99 after OberVave's and the VIBE's – the ZVAMPLER's own file, so
 * every project has them (a track that takes one keeps its values: a project never changes with the list) */
#define NUSER 29
#define USND_MAGIC 0x444E5355u                   /* "USND" */
typedef struct { uint32_t magic, size; uint8_t used[NUSER], spare[3]; char name[NUSER][12]; uint8_t v[NUSER][OB_NV]; } usnd_t;
static usnd_t USND;
static void usnd_read(void) { if (vibe_store_read("sounds.bin", &USND, sizeof USND) != (int)sizeof USND || USND.magic != USND_MAGIC || USND.size != sizeof USND) __builtin_memset(&USND, 0, sizeof USND); }
static int usnd_write(void) { USND.magic = USND_MAGIC; USND.size = sizeof USND; return sw_put("sounds.bin", &USND, sizeof USND); }   /* (2.1: the control flow writes it) */
static int nprog(void) { return ob_nprog() + NUSER; }
static int prog_user(int prog) { int u = prog - ob_nprog(); return u >= 0 && u < NUSER ? u : -1; }
static void prog_name(int prog, char *out, int max)   /* a user's place: its name, or USER and its number */
{
    int u = prog_user(prog);
    if (u < 0) { ob_prog_name(prog, out, max); return; }
    if (USND.used[u]) { scopy(out, USND.name[u], max); return; }
    char t[4]; scopy(out, "USER ", max); scat(out, vg_itoa(prog + 1, t), max);
}
static void prog_values(int prog, uint8_t *v)    /* (an empty user's place: INIT) */
{
    int u = prog_user(prog);
    if (u >= 0 && USND.used[u]) __builtin_memcpy(v, USND.v[u], OB_NV); else ob_prog_values(prog, v);
}
static int ob_key[OB_PARTS] = {-1, -1, -1, -1};  /* which project's track the part plays: prj * NTRK + t, -1 none */
static uint8_t ob_progn[OB_PARTS];
static float OBB[OB_PARTS][2][VIBE_MAX_BLOCK];
static void obv_sync(void)
{
    int map[OB_PARTS] = {-1, -1, -1, -1};
    for (int t = 0; t < NTRK; t++) if (trk_midi(t) && TOB[t].dest) { int p = obv_part(t); if (p >= 0) map[p] = t; }
    for (int p = 0; p < OB_PARTS; p++) {
        int t = map[p], key = t >= 0 ? prj * NTRK + t : -1;
        if (key != ob_key[p] || (t >= 0 && TOB[t].prog != ob_progn[p])) {
            if (ob_key[p] >= 0) ob_off(p);
            if (t >= 0) { ob_program(p, TOB[t].prog); ob_progn[p] = TOB[t].prog; }
            ob_key[p] = key;
        }
        if (t >= 0 && TOB[t].own) ob_patch(p, TOB[t].v);   /* the track's own sound (the SYNTH page) over the program's */
        else if (t >= 0 && prog_user(TOB[t].prog) >= 0 && USND.used[prog_user(TOB[t].prog)]) ob_patch(p, USND.v[prog_user(TOB[t].prog)]);
    }
}
/* worker jobs (SDK 17, Protokoll 8): parts 1-3 on cores 1-3, part 0 here meanwhile – a part touches only its own
   (obv.c), the mix into the tracks' buses comes after vibe_jobs_wait. A host without workers runs them in line. */
static int ob_frames, ob_used[OB_PARTS], ob_live[OB_PARTS];
static void obv_render1(int p)                   /* (a job's body too: no vibe_* in here) */
{
    for (int c = 0; c < 2; c++) for (int i = 0; i < ob_frames; i++) OBB[p][c][i] = 0;
    ob_used[p] = ob_render_part(p, ob_frames, OBB[p][0], OBB[p][1]);
}
VIBE_JOBS(3)
void vibe_on_job(int k, int frames) { (void)frames; if (ob_live[k + 1]) obv_render1(k + 1); }
static void obv_run(int n)                       /* from vibe_on_audio, after the voices, before the channels */
{
    obv_sync();
    unsigned mask = 0; int any = 0;
    for (int p = 0; p < OB_PARTS; p++) {         /* a part plays a track, or still rings out after one */
        ob_live[p] = ob_key[p] >= 0 || ob_busy(p); ob_used[p] = 0; any |= ob_live[p];
        if (p && ob_live[p]) mask |= 1u << (p - 1);
    }
    if (!any) return;                            /* (no OberVave track: the engine sleeps) */
    ob_tempo(bpm); ob_frames = n;
    if (mask) vibe_jobs_begin(mask, n);
    if (ob_live[0]) obv_render1(0);
    if (mask) vibe_jobs_wait();
    for (int p = 0; p < OB_PARTS; p++) {
        int t = ob_key[p] >= 0 ? ob_key[p] % NTRK : -1;
        if (!ob_used[p] || t < 0) continue;     /* (a stopped track: its SEQ is quiet, played by hand it sounds – ev_play skips it) */
        for (int i = 0; i < n; i++) { TB[t][0][i] += OBB[p][0][i]; TB[t][1][i] += OBB[p][1][i]; }
        tb_on |= (uint16_t)(1u << t);
    }
}
