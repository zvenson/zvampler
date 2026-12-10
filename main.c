/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/*
 * ZVAMPLER (Zven + Sampler, the name since 30.10.2026; firmware id stays sampler) – a sampler for VIBE FM: from a sound to a playable pad in a second, a loop chopped onto the
 * pads with one key, a beat in a minute. firmware/sampler/KONZEPT.md: record from IN 1, load WAV / MP3, 4 x 16 pads with
 * start, end, pitch, envelope and FX, CHOP, a sequencer (live with note repeat and swing, or step), a song, the master's
 * delay, reverb, glue and tape, performance FX, RESAMPLE and EXPORT into "VIBE FM/sampler/".
 *
 * Open on purpose (GPL-3.0-or-later, NOTICE: name the author, what is built on it stays open): a base for other samplers,
 * drum machines, loopers. The parts:
 *   smp_core.h   the sample memory, samples and pads – the model everything else uses
 *   smp_fx.h     the master (delay, reverb, compressor, tape) and the performance FX
 *   smp_voice.h  the voices (pads and keys), envelope, pitch, Hermite reading, the pad's filter / drive / crush, the
 *                tracks' channels (volume, pan, filter, sends)
 *   smp_rec.h    recording from IN 1 (threshold, monitor), RESAMPLE / EXPORT of the output
 *   smp_media.h  the browser, WAV / MP3 loading, WAV saving, the kit in the own storage (SDK 13 media)
 *   smp_chop.h   CHOP: hits or even slices, one per pad
 *   smp_seq.h    patterns, live / step recording, note repeat, swing, metronome, song, the demo beat
 *   smp_prj.h    2.0: up to eight projects in memory at once, switched when a SEQ's pass ends; their storage
 *   smp_ui.h     the controls and the display
 *   smp_flows.h  2.1: the two flows – the queues between them, the host calls the audio flow may not make
 * Rules (docs/protokoll.md): no files from the audio, the whole memory taken at the start, TWO flows since 2.1 (Sven
 * 11.11.2026, every VIBE firmware: the sound in its own realtime thread – one flow crackled on the VIBE): the audio flow
 * owns the model and handles the events, the control flow draws and makes the host calls (smp_flows.h). A sample that
 * goes leaves a hole the pool closes a piece per audio block – see smp_core.h.
 */
#include "smp_core.h"
#include "smp_fx.h"
#include "smp_voice.h"
#include "smp_rec.h"
#include "smp_media.h"
#include "smp_chop.h"
#include "smp_seq.h"
#include "smp_prj.h"
#include "smp_mpc.h"                            /* SDK 30: on the Akai MPC Sample's own panel – the lights (before smp_ui.h) */
#include "smp_ui.h"
#include "smp_mpc_ui.h"                         /* … its buttons, its 320 x 240 display */

VIBE_PARALLEL_AUDIO                              /* (2.1) Protokoll 6.2: vibe_on_audio may run while events and the draw run */

void vibe_on_init(float sample_rate)
{
    SR = sample_rate;
    { vibe_device_info d; vibe_device(&d); mpc = d.native == 1 && d.display_w == MPC_W && d.display_h == MPC_H; }   /* (SDK 30) */
    prj_init();
    vibe_notes(VIBE_NOTES);                      /* the keys and MIDI as notes (MIDI channel 10, notes 36-99 = the pads) */
    vibe_areas(PG_N);                            /* (SDK 12: a controller's BANK − / + = the six pages, never an F key) */
    vibe_extras_own(1);                          /* (SDK 19 extras, 8.11.2026: X1-X4 – encoder pushes – are ours: TRACKS, smp_ui.h) */
    vf_mode(VF_ON_HOLD);                         /* DATA and ENTER stay ours (zoom, list, CHOP) – hold for FOCUS */
    fx_init(); seq_init(); ob_init(sample_rate); usnd_read();
    if (!set_read()) {                           /* no set yet: a kit from before 2.0 becomes project 1, or the demo */
        prj_old = 1;
        if (kit_read()) seq_read();
        else if (demo_kit()) { demo_beat(); scopy(PV[0].name, "DEMO", sizeof PV[0].name); }   /* the very first start: the demo kit and its beat (if the host has them) */
        prj_old = 0; kit_changed(); seq_dirty = 1; set_dirty = 1;   /* (written as p1/ and set.bin – the old files stay) */
    }
    vibe_clock_out(!mpc); vibe_tempo_set(bpm);   /* (the MPC: its only MIDI out is its own panel – no clock to it) */      /* MIDI clock out at our tempo (silent while a host leads) */
    vibe_input_mode(0, IN.mode < 2.5f ? (int)IN.mode : 0);
    vibe_media_dropped(0, 0, 0, 0, 0);           /* SDK 14: this firmware takes files dropped onto the host's window (onto a pad) */
    own_scan();                                  /* (2.1) the own storage's sounds, once – the store is the control flow's from now on */
    wd_refresh();
    md_work();                                   /* the sources (this also asks for VIBE_EV_MEDIA), the kit's files */
    in_init = 0;                                 /* (from here: two flows) */
}

/* ---- the control flow (2.1): FOCUS, a click's target, the dropped files – everything else queued for the audio flow -- */
static int drops_wait;
static void ctl_work(void);
static void drops_take(void)                     /* the host's dropped files: their paths into DQ, at once */
{
    for (;;) {
        uint32_t r = dq_r; VIBE_ACQUIRE(); if (dq_w - r >= DQN) return;
        char p[VIBE_MEDIA_PATH]; int pad = -1, x, y;
        if (vibe_media_dropped(p, sizeof p, &pad, &x, &y) != 1) { drops_wait = 0; return; }
        uint32_t w = dq_w; DQ[w % DQN].pad = pad; scopy(DQ[w % DQN].path, p, sizeof DQ[w % DQN].path);
        VIBE_RELEASE(); dq_w = w + 1;
    }
}
void vibe_on_event(const vibe_event *e)
{
    if (mpc && e->type == VIBE_EV_MIDI && e->id == 1) { mpc_in(e); return; }   /* (SDK 30) the MPC's panel: its buttons as ours */
    if (e->type == VIBE_EV_TOUCH) { touch(e); return; }   /* SDK 18: a click into the display (plugin, browser) – its target queued */
    if (e->type == VIBE_EV_BUTTON && e->down && e->id >= VB_F1 && e->id <= VB_F6) tp_on = 0;   /* (2.2) a soft key: its page, not the touch panel over it */
    int fid, r = vf_event(e, &fid);              /* (FOCUS: its stand-in keys come back here and are queued) */
    if (r == VF_MOVED) return;
    if (r == VF_PRESS || r == VF_CHANGED) return;
    if (e->type == VIBE_EV_MEDIA) {
        if (e->id == VIBE_MEDIA_EV_DROPPED) { drops_wait = 1; drops_take(); return; }
        if (e->id == VIBE_MEDIA_EV_READY) { ctl_work(); return; }   /* (the host has what it said PENDING for: our calls again – the audio flow asks every block) */
        if (e->id == VIBE_MEDIA_EV_SOURCES) wd_refresh();
    }
    q_push(e);
    ctl_work();                                  /* (also from the events: a host may stop drawing – the plugin's window closed, Protokoll 9) */
}
static void rpc_service(void)                    /* the host calls the audio flow asked for (smp_flows.h) */
{
    for (int c = 0; c < RPC_N; c++) {
        rpc_t *R = &RPC[c]; uint32_t q = R->req; VIBE_ACQUIRE();
        if (q == R->done) continue;
        int r = -1;
        switch (R->op) {
            case OP_SOURCES: r = vibe_media_sources((char *)R->dst, R->n); break;
            case OP_LIST: r = vibe_media_list(R->s, (int)R->a, (char *)R->dst, R->n); break;
            case OP_STAT: r = md_stat(R->s, &R->ou); break;
            case OP_READ: r = md_read(R->s, (uint64_t)R->a, R->dst, R->n); break;
            case OP_CREATE: r = vibe_media_create(R->s, R->os, sizeof R->os); break;
            case OP_APPEND: r = vibe_media_append((int)R->a, R->pay, R->n); break;
        }
        R->r = r; VIBE_RELEASE(); R->done = q;
    }
    uint32_t w = cq_w; VIBE_ACQUIRE();
    for (uint32_t i = cq_r; i != w; i++) vibe_media_close(CQ[i % CQN].h, CQ[i % CQN].ok);
    VIBE_RELEASE(); cq_r = w;
}
static void ctl_work(void)                       /* the draw: what the audio flow asked the host for, the loader's reading */
{
    static uint32_t d_in, d_mode, tick;
    uint32_t a = want_input, b = want_in_mode; VIBE_ACQUIRE();
    if (a != d_in) { d_in = a; vibe_request(VIBE_REQ_AUDIO_INPUT); }
    if (b != d_mode) { d_mode = b; vibe_input_mode(0, IN.mode < 2.5f ? (int)IN.mode : 0); }
    rpc_service();
    sw_flush();
    ld_ctl();
    if (drops_wait) drops_take();
    if (++tick % 64u == 0) wd_refresh();         /* (the writable source: now and then – a stick's SOURCES event also does it) */
}

/* ---- the audio flow: the queued events, the files' steps, the sound ---------------------------------------------- */
static void handle(const qev_t *q)
{
    const vibe_event *e = &q->e;
    cur_heard = q->heard; cur_heard_f = (uint64_t)q->hhi << 32 | q->hlo;
    if (e->type == CMD_MPC) { mpc_do(e->id, e->down, e->value); return; }
    if (e->type == CMD_DRAG) { drag_do(e->id, (uint32_t)e->down | (uint32_t)e->midi[0] << 8 | (uint32_t)e->midi[1] << 16 | (uint32_t)e->midi[2] << 24); return; }
    if (e->type == CMD_HIT) { hit_do(e->id, (int)(e->value + (e->value < 0 ? -0.5f : 0.5f))); return; }

    if (e->type == VIBE_EV_MEDIA) {
        if (e->id == VIBE_MEDIA_EV_SOURCES) {    /* a stick came or went: the list again (a folder of a gone one: back to the top) */
            if (!e->down && b_cur[0]) { int n = 0; while (b_cur[n] && b_cur[n] != '/') n++; char k[64]; scopy(k, b_cur, n + 1 < 64 ? n + 1 : 64); b_cur[0] = 0; (void)k; }
            if (!b_cur[0]) b_refresh();
        }
        if (e->id == VIBE_MEDIA_EV_WRITTEN) {      /* a sample's WAV, or a project's file (the handle tells, if both wait) */
            if (PF.wait && (!SV.wait || (int)(e->value + 0.5f) == PF.h)) pf_written(e->down); else sv_written(e->down);
        }
        return;
    }
    ui_event(e);
}

void vibe_on_audio(const float *in, float *l, float *r, int n)
{
    { uint32_t w = evq_w; VIBE_ACQUIRE();         /* (2.1) the queued events, in order */
      for (uint32_t q = evq_r; q != w; q++) { qev_t ev = evq[q & (EQN - 1)]; handle(&ev); VIBE_RELEASE(); evq_r = q + 1; } }
    cur_heard = 0;
    if (rs == RS_FULL) rec_stop();               /* (a recording that filled up: made a sample) */
    md_work();                                   /* the files' steps: loading into the pool, the browser, saving, the projects' files */
    if (page == PG_CHOP && !ov) chop_watch();    /* (CHOP's cuts for the draw) */
    for (int i = 0; i < n; i++) { l[i] = r[i] = 0; BUS_D[0][i] = BUS_D[1][i] = BUS_R[0][i] = BUS_R[1][i] = BUS_M[0][i] = BUS_M[1][i] = BUS_P[0][i] = BUS_P[1][i] = 0; }
    for (int i = 0; i < NSLOT; i++) pad_hot[i] = 0;
    static int tb_n; int cn = n > tb_n ? n : tb_n; tb_n = n;   /* (the buses used last block: empty again) */
    for (int t = 0; t < NTRK; t++) if (tb_on >> t & 1u) for (int i = 0; i < cn; i++) TB[t][0][i] = TB[t][1][i] = 0;
    tb_on = 0;
    seq_tempo();                                 /* a SEQ that just came: its tempo */
    host_sync(n);                                /* a DAW that plays: on its bars, its jumps */
    auto_apply();                                /* the tracks' channels as heard this block: the automation over the knobs */
    /* the record source (12.11.): IN 1 · IN 1+2 · the computer's USB (the host's "USB L" / "USB R") */
    const float *src_l = in, *src_r = 0;
    if (IN.mode > 3.5f) { int u = usb_input(); src_l = u >= 0 ? vibe_input(u) : 0; src_r = u >= 0 ? vibe_input(u + 1) : 0; }
    else if (IN.mode > 2.5f) src_r = vibe_input(1);
    /* the voices, the block split where the sequencer needs a frame exactly (a note, a repeat, a pattern's end) */
    for (int done = 0; done < n; ) {
        seq_fire(done);
        int k = seq_until(n - done);
        rec_audio(src_l ? src_l + done : 0, src_r ? src_r + done : 0, l + done, r + done, k);
        voices_render(k, done);
        met_render(l + done, r + done, k);
        seq_advance(k);
        done += k;
    }
    seq_off = -1;                                /* (MIDI from the events again: at once) */
    obv_run(n);                                  /* 2.0: the OberVave tracks into their buses */
    chan_run(l, r, n);                           /* the tracks' channels: volume, pan, filter, their sends */
    delay_run(l, r, n);
    reverb_run(l, r, n);
    mod_run(l, r, n);
    phaser_run(l, r, n);
    master_run(l, r, n);
    perf_run(l, r, n);
    float pl = 0, pr = 0;
    for (int i = 0; i < n; i++) {                /* headroom, then a soft limit: hits stacked on each other stay clean */
        float a = l[i] * 0.5f, b = r[i] * 0.5f;
        if (a > 0.8f) a = 0.8f + 0.2f * vd_tanh((a - 0.8f) * 5.0f); else if (a < -0.8f) a = -0.8f - 0.2f * vd_tanh((-a - 0.8f) * 5.0f);
        if (b > 0.8f) b = 0.8f + 0.2f * vd_tanh((b - 0.8f) * 5.0f); else if (b < -0.8f) b = -0.8f - 0.2f * vd_tanh((-b - 0.8f) * 5.0f);
        l[i] = a; r[i] = b;
        if (vd_absf(a) > pl) pl = vd_absf(a); if (vd_absf(b) > pr) pr = vd_absf(b);
    }
    rec_capture_out(l, r, n);                    /* RESAMPLE / EXPORT: what you hear */
    if (mpc) { float v = mpc_vol; for (int i = 0; i < n; i++) { l[i] *= v; r[i] *= v; } }   /* (the MPC's MAIN VOLUME – after RESAMPLE: it takes the mix as made) */
    lvl_l = pl > lvl_l ? pl : lvl_l * 0.9f; lvl_r = pr > lvl_r ? pr : lvl_r * 0.9f;
    pool_gc();                                   /* a hole in the sample memory: closed a piece per block */
    frames_done += (uint64_t)n;
    ms_now = (uint32_t)(frames_done * 1000u / (uint64_t)SR);
}

void vibe_on_draw(uint16_t *fb)                  /* (2.1) the control flow: the host's calls, then the picture – it writes no model */
{
    ctl_work();
    if (mpc) { mpc_draw(fb); mpc_send(); return; }   /* (SDK 30) the MPC's 320 x 240 and its lights */
    vg_begin(fb);
    ui_draw();
    if (help) vg_controls("ZVAMPLER", HELP, sizeof HELP / sizeof HELP[0] / 2);   /* HOME (Protokoll 3.2) */
}
