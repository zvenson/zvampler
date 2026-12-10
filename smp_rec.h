/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER – recording from IN 1 straight onto a pad.
 *   REC held + a pad held: that pad records, letting go = done, playable at once (the fast way)
 *   REC tapped: the selected pad records until REC or STOP
 * With a THRESHOLD the recording waits for the first sound and keeps 20 ms from before it. A fresh recording starts
 * just before its first sound (pad START) – nothing is cut, turn START back to hear the silence.
 * The audio writes into the pool's end (smp_core.h: w_put); making it a sample happens in the events / the draw.
 *
 * RESAMPLE (SHIFT + REC): the output – the beat with all its effects, the performance FX too – onto the next empty pad
 * of the bank. With a pattern it takes exactly one pass of it (the song, when SONG is on), from its start: stopped, it
 * starts the beat itself. EXPORT (SONG page) does the same and saves it as a WAV at once. */

enum { RS_OFF, RS_ARMED, RS_REC, RS_FULL };
static int rs, rec_pad, rec_by_pad, rsrc, rec_export, rec_autoplay, rec_off, rec_reached;   /* rsrc 0 = IN 1, 1 = the output */
static uint32_t rec_target;              /* rec_by_pad: started with REC + a pad (letting the pad go ends it) */
static uint32_t rec_max;
static float in_lvl, in_hold;                    /* IN 1 after the gain, for the meter */
static int input_on;                             /* the host gives IN 1 (it was asked for) */
static int input_asked;

typedef struct { float mode, gain, thresh, monitor; } input_t;   /* mode 0 LINE 1 MIC 2 HI-Z (IN 1, mono) · 3 IN 1+2 stereo ·
                                                                    4 USB stereo (12.11.: the computer at the VIBE's USB cable,
                                                                    the host's inputs "USB L" / "USB R", SDK 26) · gain dB ·
                                                                    thresh dB (-61 = off) */
static input_t IN = { 1, 0, -61, 0 };
#define IN_MODES 5
static const char *const IN_MODE[IN_MODES] = {"LINE", "MIC", "HI-Z", "IN 1+2", "USB"};
static int in_stereo(void) { return IN.mode > 2.5f; }
static int usb_input(void)                       /* the host's "USB L" (its "USB R" next to it), -1 = this host has none */
{
    int n = vibe_input_count();
    for (int i = 2; i + 1 < n; i++) { const char *a = vibe_input_name(i); if (a[0] == 'U' && a[1] == 'S' && a[2] == 'B' && a[3] == ' ' && a[4] == 'L') return i; }
    return -1;
}

#define PRE 1024                                 /* 20 ms at 48 kHz kept from before the threshold */
static int16_t pre[PRE][2]; static uint32_t pre_w;

static int busy_loading(void);                   /* smp_media.h */
static void resample_done(void);
static void kit_changed(void);

static void input_ask(void) { if (!input_asked) { want_input++; input_asked = 1; } want_in_mode++; }   /* (2.1: the control flow asks the host) */

static void rec_start(int p)
{
    if (busy_loading()) { say("WAIT – STILL LOADING"); return; }
    if (rs != RS_OFF) return;
    input_ask();
    sel = p; rec_pad = p; w_begin(in_stereo() ? 2 : 1);
    rec_max = w_room(); if (rec_max > (uint32_t)(MAX_SEC * SR)) rec_max = (uint32_t)(MAX_SEC * SR);
    if (rec_max < (uint32_t)SR) { say("MEMORY FULL – CLEAR A PAD"); return; }
    pre_w = 0; rsrc = 0; rec_target = 0; rec_export = 0; rec_autoplay = 0; rec_reached = 0;
    rs = IN.thresh > -60.5f ? RS_ARMED : RS_REC;
    if (!input_on) say("IN 1 SWITCHED ON");
}
static void rec_cancel(void) { rs = RS_OFF; }
static void rec_stop(void)
{
    if (rs == RS_OFF) return;
    int was = rs; rs = RS_OFF;
    if (was == RS_ARMED) { say(rsrc ? "RESAMPLE CANCELLED" : "NOTHING HEARD"); return; }
    if (rsrc) { resample_done(); return; }
    if (W.n < (uint32_t)(0.03f * SR)) { say("TOO SHORT"); return; }
    int s = w_end(SR);
    if (s < 0) { say("TOO MANY SAMPLES"); return; }
    pad_t *P = &PAD[rec_pad];
    pad_fresh(rec_pad, s, 1);
    char t[8]; scopy(P->name, "REC ", sizeof P->name); scat(P->name, vg_itoa(rec_pad + 1, t), sizeof P->name);
    P->dirty = 1;
    say(was == RS_FULL ? "MEMORY FULL – KEPT WHAT FIT" : "RECORDED – PLAY IT");
    kit_changed();
}

/* ---- RESAMPLE ------------------------------------------------------------------------------------------------- */
static int pat_len(int p); static double tpf(void); static int seq_start(int rec); static void seq_stop(void);
static void sv_queue(int s);
static int song_ticks(void);
static int beat_has_notes(void);
static int playing_now(void);
static uint32_t beat_frames(void) { return (uint32_t)((double)song_ticks() / tpf() + 0.5); }
static int resample_start(int export)
{
    if (busy_loading()) { say("WAIT – STILL LOADING"); return 0; }
    if (rs != RS_OFF) return 0;
    int t = -1; for (int i = 0; i < NPADS && t < 0; i++) if (PAD[bank * NPADS + i].smp < 0) t = bank * NPADS + i;
    if (t < 0) { if (export) t = sel; else { say("NO EMPTY PAD IN THIS BANK"); return 0; } }
    rec_pad = t; w_begin(2); rsrc = 1; rec_export = export; rec_autoplay = 0; rec_off = 0; rec_reached = 0;
    rec_max = w_room(); if (rec_max > (uint32_t)(MAX_SEC * SR)) rec_max = (uint32_t)(MAX_SEC * SR);
    if (rec_max < (uint32_t)SR) { say("MEMORY FULL – CLEAR A PAD"); rsrc = 0; return 0; }
    rec_target = 0;
    if (beat_has_notes()) {
        if (!playing_now()) { seq_start(0); rec_autoplay = 1; rs = RS_REC; rec_target = beat_frames(); }
        else rs = RS_ARMED;                      /* from the next pattern start (rec_bar) */
    } else { if (export) { say("NO BEAT TO EXPORT"); rsrc = 0; return 0; } rs = RS_REC; }   /* nothing programmed: the output while REC */
    if (rec_target > rec_max) rec_target = rec_max;
    say(export ? "EXPORTING THE BEAT ..." : rs == RS_ARMED ? "RESAMPLE FROM THE NEXT PATTERN" : "RESAMPLING ...");
    return 1;
}
static void rec_bar(int off)                     /* (the audio) a pattern begins at frame `off` of this block */
{
    if (rs != RS_ARMED || !rsrc) return;
    rs = RS_REC; rec_off = off; rec_target = beat_frames(); if (rec_target > rec_max) rec_target = rec_max;
}
static void rec_capture_out(const float *l, const float *r, int n)   /* (the audio) after everything */
{
    if (!rsrc || rs != RS_REC) return;
    for (int i = rec_off; i < n; i++) {
        w_put(to16(l[i]), to16(r[i]));
        if ((rec_target && W.n >= rec_target) || W.n >= rec_max) { rs = RS_FULL; rec_reached = rec_target && W.n >= rec_target; break; }
    }
    rec_off = 0;
}
static void resample_done(void)
{
    rsrc = 0;
    if (rec_autoplay) seq_stop();
    if (W.n < (uint32_t)(0.03f * SR)) { say("TOO SHORT"); return; }
    int s = w_end(SR);
    if (s < 0) { say("TOO MANY SAMPLES"); return; }
    pad_fresh(rec_pad, s, 0);
    pad_t *P = &PAD[rec_pad]; char t[8];
    scopy(P->name, rec_export ? "BEAT " : "RESAMPLE ", sizeof P->name); scat(P->name, vg_itoa((int)(bpm + 0.5f), t), sizeof P->name);
    if (rec_export) scat(P->name, " BPM", sizeof P->name);
    P->dirty = 1;
    if (rec_export) { sv_queue(s); say("EXPORTING – SAVING THE WAV"); } else say(rec_reached ? "RESAMPLED – ON THE NEXT EMPTY PAD" : "RESAMPLED");
    sel = rec_pad;
    kit_changed();
}

/* the audio: the source (IN 1, IN 1+2 or the computer's USB) into the meter, the monitor, the recording.
   in / in2 = this part of the block's left and right (in2 NULL: mono) */
static void rec_audio(const float *in, const float *in2, float *l, float *r, int n)
{
    input_on = in != 0;
    float g = db2lin(IN.gain), pk = 0, th = IN.thresh > -60.5f ? db2lin(IN.thresh) : 0;
    for (int i = 0; i < n; i++) {
        float x = in ? in[i] * g : 0.0f, y = in2 ? in2[i] * g : x, a = vd_absf(x), b = vd_absf(y);
        if (b > a) a = b;
        if (a > pk) pk = a;
        if (IN.monitor > 0.5f) { l[i] += x; r[i] += y; }
        if (rsrc) continue;                      /* (RESAMPLE takes the output: rec_capture_out) */
        if (rs == RS_ARMED) {
            pre[pre_w & (PRE - 1)][0] = to16(x); pre[pre_w & (PRE - 1)][1] = to16(y); pre_w++;
            if (a >= th) {                       /* heard: what came just before goes first */
                uint32_t k = pre_w > PRE ? PRE : pre_w, keep = (uint32_t)(0.02f * SR); if (keep < k) k = keep;
                for (uint32_t j = pre_w - k; j != pre_w; j++) w_put(pre[j & (PRE - 1)][0], pre[j & (PRE - 1)][1]);
                rs = RS_REC;
            }
        } else if (rs == RS_REC) {
            w_put(to16(x), to16(y));
            if (W.n >= rec_max) rs = RS_FULL;    /* (made a sample from the events / the draw) */
        }
    }
    in_lvl = pk; if (pk > in_hold) in_hold = pk; else in_hold *= 0.97f;
}
