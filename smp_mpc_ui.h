/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/*
 * smp_mpc_ui.h – ZVAMPLER on the Akai MPC Sample (SDK 30). Part 2, after smp_ui.h: the MPC's buttons as the
 * ZVAMPLER's actions, its lights, its 320 x 240 display. The buttons do what is written on them:
 *   SAMPLE / PAD FX / KNOB FX / CHOP / SEQ / LOOP   the six areas SAMPLE · SOUND · FX · CHOP · SEQ · SONG (again: the next page)
 *                  KNOB FX opens PERFORM first, the FX played by hand (2.2.1)
 *   SAMPLE SELECT  LOAD          SAMPLE RECORD  RECORD (again: record)     SEQ RECORD  record the beat
 *   MUTE           SEQ · TRACKS, the pads stop / start the tracks          16 LEVELS   the selected sound on 16 semitones
 *   PAD BANK       bank A-D (SHIFT: back)      NOTE REPEAT  held (SHIFT: latched)      TAP TEMPO  the tempo (held + the big encoder: BPM)
 *   ERASE          back · held on SEQ + pads: their notes go               − / +       the area's pages (SHIFT: octave)
 *   B1-B3          the soft keys F1-F3, with SHIFT F4-F6 (the display's bar shows both)
 *   knobs 1-3, fader  encoders 1-4 (SHIFT + knob 1 / 2: A / B) · the big encoder DATA, pressed ENTER · MAIN VOLUME the volume
 * SHIFT + PAD 1-16 and SHIFT + a button: what Akai printed there (mpc_shift_pad, mpc_shift_btn) – PROJECT on PAD 16,
 * RESAMPLE on 11, SONG on 12, FULL LEVEL on 1 …; what the ZVAMPLER does not have (yet) says so. SHIFT + STOP: the library.
 */
enum { CMD_MPC = 0xE8 };
enum { MA_AREA, MA_MUTE, MA_LEVELS, MA_LOAD, MA_SREC, MA_SEQREC, MA_REPEAT, MA_TAP, MA_ERASE, MA_PREV, MA_NEXT, MA_F, MA_SPAD, MA_SBTN, MA_OCT, MA_ABS, MA_BPM };

static void mpc_view_prev(void)
{
    int v = view_now(), a = V_AREA[v], n = v;
    do { n--; if (n < AREA_FIRST[a]) n = AREA_FIRST[a + 1] - 1; } while (!view_shown(n) && n != v);
    if (n != v) view_go(n);
}
/* SHIFT + PAD 1-16: what is printed under the pads (Akai's names), as the ZVAMPLER has it (Sven 9.12.2026: "das MÜSSEN wir nutzen") */
static void seq_len(int dbl)                     /* HALF SEQ / DOUBLE SEQ: every track of this SEQ (DOUBLE: its notes once more) */
{
    pat_t *P = &PAT[pat]; int n = 0; undo_keep();
    for (int t = 0; t < NTRK; t++) {
        int b = P->bars[t];
        if (!dbl) { if (b > 1) { P->bars[t] = (uint8_t)(b / 2); n++; } continue; }
        if (b * 2 > MAXBARS) continue;
        int L = trk_len(pat, t), n0 = P->n;
        for (int j = 0; j < n0; j++) { ev_t E = P->ev[j]; if (E.trk == t && ev_add(pat, t, (uint16_t)(E.tick + L), E.slot, E.vel, E.note, E.len) < 0) break; }
        P->bars[t] = (uint8_t)(b * 2); n++;
    }
    seq_changed();
    char m[40], k[8]; scopy(m, dbl ? "DOUBLE SEQ – " : "HALF SEQ – ", sizeof m); scat(m, vg_itoa(P->bars[trk_sel], k), sizeof m); scat(m, P->bars[trk_sel] == 1 ? " BAR" : " BARS", sizeof m);
    say(n ? m : dbl ? "NO ROOM – 8 BARS IS THE MOST" : "ONE BAR IS THE LEAST");
}
static void mpc_shift_pad(int k)                 /* k 0-15 = PAD 1-16 */
{
    shift_used = 1;
    switch (k) {
    case 0: full_level ^= 1; say(full_level ? "FULL LEVEL ON" : "FULL LEVEL OFF"); kit_changed(); break;
    case 1: seq_len(0); break;
    case 2: seq_len(1); break;
    case 3: cnt_off ^= 1; say(cnt_off ? "COUNT-IN OFF" : "COUNT-IN ON (WITH THE METRONOME)"); break;
    case 4: view_go(V_MASTER); say("COMPRESSOR – THE MASTER'S GLUE"); break;
    case 5: case 6: { float b = k == 5 ? bpm * 0.5f : bpm * 2.0f;
        if (b < 40 || b > 240 || bpm_host) { say("TEMPO OUT OF RANGE"); break; }
        bpm = b; seq_changed(); char m[24] = "TEMPO ", t[12]; scat(m, vg_ftoa(bpm, 1, t), sizeof m); say(m); break; }
    case 7: view_go(V_SETUP); say("MIDI – THE TRACK TYPE IS ON SETUP"); break;
    case 8: say("FADER = KNOB 4 OF EVERY PAGE"); break;
    case 9: { static float kept = 3; if ((int)quant) { kept = quant; quant = 0; } else quant = kept ? kept : 3;
        char m[24] = "REC QUANTIZE "; scat(m, Q_NAME[(int)quant], sizeof m); say(m); seq_changed(); break; }
    case 10: if (rs != RS_OFF) rec_stop(); else { song_by_page(); resample_start(0); } break;
    case 11: view_go(V_SONG); break;
    case 12: say("TRIM – SET START / END ON SAMPLE · EDIT"); view_go(V_EDIT); break;
    case 13: view_go(V_SETUP); say("TIME CORRECT – QUANT ON SETUP"); break;
    case 14: say("WARP – NOT YET IN ZVAMPLER"); break;
    case 15: view_go(V_PROJECT); say("PROJECT – SAVE SET = EVERYTHING"); break;
    }
}
static void mpc_shift_btn(int n)                 /* SHIFT + a button: its second name, printed on the MPC */
{
    shift_used = 1;
    switch (n) {
    case 6: view_go(V_REC); break;                                       /* INPUT CONFIG */
    case 36: { vibe_event f; (void)f; if (PAD[sel].smp >= 0) { sv_queue(PAD[sel].smp); say("SAVE SAMPLE ..."); } else say("EMPTY PAD"); } break;   /* SAVE SAMPLE */
    case 73: case 80: say("RECALL – NOT YET IN ZVAMPLER"); break;
    case 7: if (view_now() != V_TRACKS) view_go(V_TRACKS); step_mode ^= 1; mute_mode = 0; seqs_mode = 0; say(step_mode ? "STEP EDIT – THE PADS ARE THE STEPS" : "LIVE"); break;
    case 9: if (PAD[sel].smp < 0) { say("EMPTY PAD"); break; } copy_from = sel; copy_t = ms_now; break;   /* COPY: the next pad hit gets it */
    case 43: { uint16_t m = (uint16_t)(mute_m ^ mute_want); if (m) mute_toggle(m); say("UNMUTE ALL"); } break;
    case 74: if (PAD[sel].smp >= 0) { PAD[sel].rev ^= 1; say(PAD[sel].rev ? "REVERSE" : "FORWARD"); kit_changed(); } break;
    case 75: if (PAD[sel].smp >= 0) { PAD[sel].mode = (uint8_t)((PAD[sel].mode + 1) % MODE_N); say(MODE_NAME[PAD[sel].mode]); kit_changed(); } break;   /* NOTE ON: the mode */
    case 40: say("16 LEVELS: TUNE"); break;                              /* TYPE (the only one) */
    case 1: view_go(V_PERFORM); break;                                   /* FLEX BEAT: the performance FX on the pads */
    case 0: if (area_now() == PG_FX) view_next(); else area_go(PG_FX); break;   /* FX SELECT */
    case 53: metro = (float)(((int)metro + 1) % 3); { char m[24] = "METRONOME "; scat(m, METRO_NAME[(int)metro], sizeof m); say(m); } seq_changed(); break;
    case 11: { int r = (int)repeat; r = r == 2 ? 5 : r == 5 ? 2 : r == 3 ? 6 : r == 6 ? 3 : r == 4 ? 6 : 5; repeat = (float)r;
        char m[24] = "REPEAT "; scat(m, Q_NAME[r], sizeof m); say(m); seq_changed(); } break;   /* TRIPLET */
    case 82: if (!playing) seq_start(0); break;                          /* CONTINUE */
    case 81: vibe_request(VIBE_REQ_FIRMWARE_MENU); break;                /* (not printed) the library – BACK TO MPC is there */
    case 55: case 54: pat_undo(); break;                                 /* UNDO / REDO (undo again = redo) */
    }
}
/* the audio flow: an MPC action (queued by mpc_in) */
static void mpc_do(int act, int down, float v)
{
    static uint32_t taps[4]; static int ntap, srec_down;
    switch (act) {
    case MA_AREA: { int a = (int)v;
        if (a == PG_CHOP && area_now() == PG_CHOP) chop_apply();
        else if (a == area_now()) view_next();
        else if (a == PG_FX) view_go(V_PERFORM); /* (2.2.1, Sven: "wie kommt man auf die Performance-Effekte?") KNOB FX: the FX played by hand first, then DELAY, REVERB … */
        else area_go(a);
        break; }
    case MA_MUTE:
        if (view_now() != V_TRACKS) { view_go(V_TRACKS); mute_mode = 1; }
        else mute_mode ^= 1;
        step_mode = 0; seqs_mode = 0;
        say(mute_mode ? "MUTE – PAD = TRACK ON / OFF" : "MUTE OFF – THE PADS PLAY");
        break;
    case MA_LEVELS:
        mpc_levels ^= 1;
        if (mpc_levels) { mpc_levels_kept = keys_mel; keys_mel = 1; say("16 LEVELS – THE PADS PLAY THE SOUND IN TUNE"); }
        else { keys_mel = mpc_levels_kept; say("16 LEVELS OFF – THE PADS"); }
        break;
    case MA_LOAD: view_go(view_now() == V_LOAD ? V_EDIT : V_LOAD); break;
    case MA_SREC:                                /* the RECORD page first, then it records (held: until let go) */
        if (down) { if (view_now() != V_REC) { view_go(V_REC); srec_down = 0; } else { rec_button(1); srec_down = 1; } }
        else if (srec_down) { srec_down = 0; rec_button(0); }
        break;
    case MA_SEQREC:                              /* the beat records, wherever you are (REC on SAMPLE would sample) */
        if (rs != RS_OFF && !rsrc) { rec_stop(); break; }
        song_by_page();
        if (!playing) { if (!seq_start(1)) say("RECORDING THE BEAT"); }
        else { recording ^= 1; if (recording) undo_keep(); say(recording ? "RECORDING ON" : "RECORDING OFF"); }
        break;
    case MA_REPEAT:
        if (down && shift) { shift_used = 1; repeat_latch ^= 1; say(repeat_latch ? "NOTE REPEAT ON" : "NOTE REPEAT OFF"); }
        else repeat_held = down;
        break;
    case MA_TAP: {                               /* the tempo from the last taps (a pause of 2 s starts again) */
        uint32_t t = ms_now;
        if (ntap && t - taps[(ntap - 1) & 3] > 2000u) ntap = 0;
        taps[ntap & 3] = t; ntap++;
        if (ntap >= 2) {
            int k = ntap > 4 ? 4 : ntap; uint32_t span = t - taps[(ntap - k) & 3];
            float b = 60000.0f * (float)(k - 1) / (float)span;
            if (b >= 40 && b <= 240 && !bpm_host) { bpm = (float)(int)(b * 10.0f + 0.5f) / 10.0f; seq_changed();
                char m[24] = "TEMPO ", s[12]; scat(m, vg_ftoa(bpm, 1, s), sizeof m); say(m); }
        } else say("TAP AGAIN");
        break; }
    case MA_ERASE:                               /* held on SEQ: the pads hit delete their notes · tapped: back */
        if (down) { if (page == PG_SEQ && !ov) { erase_held = 1; say("ERASE – HIT THE PADS TO DELETE"); } }
        else { int was = erase_held; erase_held = 0;
               if (!(int)v) { vibe_event r; __builtin_memset(&r, 0, sizeof r); r.type = VIBE_EV_BUTTON; r.id = VB_RETURN; r.down = 1; ui_event(&r); }
               else if (was) toast = 0; }
        break;
    case MA_PREV: mpc_view_prev(); break;
    case MA_NEXT: view_next(); break;
    case MA_BPM:                                 /* TAP TEMPO held + the big encoder: the tempo in whole BPM (Sven 10.12.2026: the knobs end, the tempo was hard to set) */
        ntap = 0;                                /* (the press that held it was no tap) */
        if (bpm_host) { say("THE TEMPO COMES FROM THE HOST"); break; }
        bpm = vd_clamp((float)(int)(bpm + 0.5f) + v, 40, 240); seq_changed();
        { char m[24] = "TEMPO ", t2[12]; scat(m, vg_ftoa(bpm, 1, t2), sizeof m); say(m); }
        break;
    case MA_SPAD: mpc_shift_pad((int)v); break;
    case MA_ABS: {                               /* SAMPLE · EDIT: knob 1 / 2 stand for START / END over the whole sample (Sven: the MPC's knobs end) */
        pad_t *P = &PAD[sel]; int s = P->smp; if (s < 0) break;
        int64_t f = (int64_t)(v * (float)SM[s].frames + 0.5f);
        if (!down) { if (f > (int64_t)P->end - 32) f = (int64_t)P->end - 32; if (f < 0) f = 0; P->start = (uint32_t)f; zoom_end = 0; }
        else { if (f < (int64_t)P->start + 32) f = P->start + 32; if (f > SM[s].frames) f = SM[s].frames; P->end = (uint32_t)f; zoom_end = 1; }
        kit_changed(); break; }
    case MA_SBTN: mpc_shift_btn((int)v); break;
    case MA_OCT: { vibe_event c; __builtin_memset(&c, 0, sizeof c); c.type = VIBE_EV_BUTTON; c.id = (uint8_t)((int)v > 0 ? VB_OCT_UP : VB_OCT_DOWN); c.down = 1; int sh = shift; shift = 0; ui_event(&c); shift = sh; } break;
    case MA_F: {                                 /* a soft key: its caption on the bar – never the SHIFT layer's */
        int sh = shift; uint32_t st = shift_tap; shift = 0; shift_tap = 0;
        fkey((int)v);
        shift = sh; shift_tap = st; if (sh) shift_used = 1;
        break; }
    }
}

/* the control flow: a message of the panel → the ZVAMPLER's events (as if from the VIBE) or an MPC action */
static const uint8_t MPC_PAD_NOTE[16] = { 37, 36, 42, 82, 40, 38, 46, 44, 48, 47, 45, 43, 49, 55, 51, 53 };   /* MPC pad 1-16 (bottom left first) */
static int mpc_shift, mpc_erase, mpc_erase_used, mpc_tap_held; static int16_t mpc_cc[128];
static void mpc_ev(int type, int id, int down, float value)
{
    vibe_event c; __builtin_memset(&c, 0, sizeof c); c.type = (uint8_t)type; c.id = (uint8_t)id; c.down = (uint8_t)down; c.value = value;
    vibe_on_event(&c);
}
static void mpc_act(int act, int down, float v)
{
    vibe_event c; __builtin_memset(&c, 0, sizeof c); c.type = CMD_MPC; c.id = (uint8_t)act; c.down = (uint8_t)down; c.value = v;
    q_push(&c);
}
static void mpc_in(const vibe_event *e)
{
    int st = e->midi[0], kind = st & 0xF0, ch = st & 15, d1 = e->midi[1], d2 = e->midi[2];
    if ((kind == 0x90 || kind == 0x80) && ch == 9) {   /* a pad */
        int k = -1; for (int i = 0; i < 16; i++) if (MPC_PAD_NOTE[i] == d1) k = i;
        if (k < 0) return;
        int down = kind == 0x90 && d2 > 0, vp = (3 - k / 4) * 4 + k % 4;   /* (the VIBE counts from the top left) */
        if (down && mpc_erase) mpc_erase_used = 1;
        static uint8_t as_note[16];              /* (the release goes where the press went: 0 pad, 1 note, 2 SHIFT's) */
        if (down) as_note[k] = (uint8_t)(mpc_shift ? 2 : mpc_levels && !mpc_erase);
        if (as_note[k] == 2) { if (down) mpc_act(MA_SPAD, 1, (float)k); return; }   /* SHIFT + PAD n: printed under it */
        if (as_note[k]) { vibe_event c; __builtin_memset(&c, 0, sizeof c); c.type = VIBE_EV_NOTE; c.id = (uint8_t)(60 + k); c.down = (uint8_t)down;
                          c.value = down ? d2 / 127.0f : 0; c.midi[0] = 0; c.midi[1] = VIBE_NOTE_PADS; vibe_on_event(&c); }
        else mpc_ev(VIBE_EV_PAD, vp, down, down ? d2 / 127.0f : 0);
        return;
    }
    if ((kind == 0x90 || kind == 0x80) && ch == 0) {   /* a button */
        int down = kind == 0x90 && d2 > 0;
        static uint8_t sh_btn[128];              /* (pressed with SHIFT: its release is SHIFT's too) */
        if (d1 != 49 && d1 != 35 && (d1 < 12 || d1 > 14)) {
            if (down && mpc_shift) { sh_btn[d1] = 1; mpc_act(MA_SBTN, 1, (float)d1); return; }
            if (!down && sh_btn[d1]) { sh_btn[d1] = 0; return; }
        }
        switch (d1) {
        case 6: case 1: case 0: case 75: case 7: case 74:   /* SAMPLE PAD FX KNOB FX CHOP SEQ LOOP */
            if (down) mpc_act(MA_AREA, 1, (float)(d1 == 6 ? PG_SAMPLE : d1 == 1 ? PG_ENV : d1 == 0 ? PG_FX : d1 == 75 ? PG_CHOP : d1 == 7 ? PG_SEQ : PG_SONG));
            break;
        case 43: if (down) mpc_act(MA_MUTE, 1, 0); break;
        case 40: if (down) mpc_act(MA_LEVELS, 1, 0); break;
        case 36: if (down) mpc_act(MA_LOAD, 1, 0); break;
        case 73: mpc_act(MA_SREC, down, 0); break;
        case 80: if (down) mpc_act(MA_SEQREC, 1, 0); break;
        case 11: mpc_act(MA_REPEAT, down, 0); break;
        case 53: mpc_tap_held = down; if (down) mpc_act(MA_TAP, 1, 0); break;   /* (held: the big encoder is the tempo) */
        case 9: if (down) { mpc_erase = 1; mpc_erase_used = 0; } else mpc_erase = 0;
                mpc_act(MA_ERASE, down, down ? 0 : (float)mpc_erase_used); break;
        case 55: case 54:                        /* the pages · in 16 LEVELS the octave (SHIFT: UNDO / REDO, above) */
            if (down) { if (mpc_levels) mpc_act(MA_OCT, 1, d1 == 55 ? -1.0f : 1.0f); else mpc_act(d1 == 55 ? MA_PREV : MA_NEXT, 1, 0); }
            break;
        case 35: mpc_ev(VIBE_EV_BUTTON, VB_MENU, down, 0); break;   /* PAD BANK (SHIFT: back – the ZVAMPLER's own) */
        case 12: case 13: case 14: if (down) mpc_act(MA_F, 1, (float)(d1 - 12 + (mpc_shift ? 3 : 0))); break;
        case 49: mpc_shift = down; mpc_ev(VIBE_EV_BUTTON, VB_SHIFT, down, down ? 0 : -1.0f); break;   /* (let go as "taken": no SHIFT-for-one-key layer – it has its own button) */
        case 82: mpc_ev(VIBE_EV_BUTTON, VB_PLAY, down, 0); break;
        case 81: mpc_ev(VIBE_EV_BUTTON, VB_STOP, down, 0); break;
        case 111: mpc_ev(VIBE_EV_BUTTON, VB_ENTER, down, 0); break;
        }
        return;
    }
    if (kind == 0xB0 && ch == 0) {               /* knobs, the fader, the encoder, MAIN VOLUME */
        if (d1 == 100 && mpc_tap_held) { mpc_act(MA_BPM, 1, d2 < 64 ? (float)d2 : (float)(d2 - 128)); return; }
        if (d1 == 100) { mpc_ev(VIBE_EV_ENCODER, VE_DATA, 0, d2 < 64 ? (float)d2 : (float)(d2 - 128)); return; }
        if (d1 == 19) { float x = d2 / 127.0f; mpc_vol = x * x; return; }
        int last = mpc_cc[d1] - 1; mpc_cc[d1] = (int16_t)(d2 + 1);   /* (absolute: the turn since the last value) */
        if (last < 0 || d2 == last) return;
        if ((d1 == 16 || d1 == 17) && page == PG_SAMPLE && !ov && !padmenu) {   /* SAMPLE · EDIT: START / END where the knob stands (SHIFT: fine, as turned) */
            if (!mpc_shift) { mpc_act(MA_ABS, d1 == 17, d2 / 127.0f); return; }
            mpc_ev(VIBE_EV_ENCODER, d1 == 16 ? VE_1 : VE_2, 0, (float)(d2 - last)); return;
        }
        int id = d1 == 16 ? (mpc_shift ? VE_A : VE_1) : d1 == 17 ? (mpc_shift ? VE_B : VE_2) : d1 == 18 ? VE_3 : d1 == 20 ? VE_4 : -1;
        if (id >= 0) mpc_ev(VIBE_EV_ENCODER, id, 0, (float)(d2 - last));
    }
}

/* ---- the display: 320 x 240 ---------------------------------------------------------------------------------------- */
static uint16_t mpc_off[VIBE_SCREEN_W * VIBE_SCREEN_H];   /* the ZVAMPLER's 480 x 320 page, made smaller (pages not yet drawn for the MPC) */
#define MPC_BAR 52                               /* the soft keys' bar: the top 52 rows (B1-B3 sit above the display) */
static void mpc_shrink(uint16_t *fb, int rows)   /* the page's rows 0..rows-1 at 2 : 3 into fb, under the bar (each pixel the average it covers) */
{
    for (int oy = 0; oy * 3 / 2 < rows - 1; oy++) {
        int y0 = oy / 2 * 3 + (oy & 1), w0 = oy & 1 ? 1 : 2, w1 = oy & 1 ? 2 : 1;   /* (out 0: 2·row0 + row1 · out 1: row1 + 2·row2) */
        const uint16_t *a = mpc_off + y0 * VIBE_SCREEN_W, *b = a + VIBE_SCREEN_W;
        uint16_t *o = fb + (MPC_BAR + oy) * VIBE_SCREEN_W;
        for (int ox = 0; ox < MPC_W; ox++) {
            int x0 = ox / 2 * 3 + (ox & 1), u0 = ox & 1 ? 1 : 2, u1 = ox & 1 ? 2 : 1;
            uint16_t p[4] = { a[x0], a[x0 + 1], b[x0], b[x0 + 1] }; int wt[4] = { w0 * u0, w0 * u1, w1 * u0, w1 * u1 };
            int r = 0, g = 0, bl = 0;
            for (int i = 0; i < 4; i++) { r += (p[i] >> 11) * wt[i]; g += (p[i] >> 5 & 63) * wt[i]; bl += (p[i] & 31) * wt[i]; }
            o[ox] = (uint16_t)((r / 9) << 11 | (g / 9) << 5 | bl / 9);
        }
    }
}
static void mpc_bar(void)                        /* B1-B3: big, their SHIFT layer small under them – the held layer lit */
{
    vg_rect(0, 0, MPC_W, MPC_BAR, 0x0E1220);
    for (int i = 0; i < 3; i++) {
        int x = 3 + i * 106, w = 102; const char *top = mpc_lab[i], *low = mpc_lab[i + 3];
        int up = mpc_shift;                       /* (SHIFT held: the lower row is what the keys do) */
        vg_round(x, 2, w, 26, 5, up ? CELL2 : 0x2E3D5C);
        vg_text(top, x + w / 2, 7, VG_MED, up ? DIM : FG, VG_CENTER);
        if (low[0]) {
            if (up) vg_round(x, 29, w, 19, 4, AMBER);
            vg_text(low, x + w / 2, 31, VG_SMALL, up ? 0x111214 : DIM, VG_CENTER);
        }
    }
}
static void mpc_draw(uint16_t *fb)
{
    vg_begin(mpc_off);
    ui_draw();                                   /* the page as on the VIBE (its lights and captions kept, not sent) */
    vg_begin(fb);
    vg_clear(BG);
    mpc_shrink(fb, 282);                         /* (its own soft-key row stays off: the bar is ours) */
    mpc_bar();
}

/* ---- the lights: the pads' RGB (SysEx 0x65), the buttons' LEDs (CC <note>: single 0 / 1 / 2, two-colour 3·A + B) ---- */
#define MPC_BI_ON 6                              /* (two-colour LEDs: die A full / dim – which colour is which: to be seen on the device) */
#define MPC_BI_DIM 3
static int16_t mpc_led_sent[128]; static uint32_t mpc_pad_sent[16]; static uint32_t mpc_sent_t; static int mpc_sent_ok;
static void mpc_led(int note, int lv, int bi)    /* lv 0 off, 1 dim, 2 full */
{
    int v = bi ? (lv == 2 ? MPC_BI_ON : lv == 1 ? MPC_BI_DIM : 0) : lv;
    if (mpc_led_sent[note] == v + 1) return;
    mpc_led_sent[note] = (int16_t)(v + 1); vibe_panel_send(0xB0, (uint8_t)note, (uint8_t)v);
}
static void mpc_send(void)
{
    if (!mpc_sent_ok || ms_now - mpc_sent_t > 3000u) {   /* (now and then all again: the library may have lit them its way) */
        mpc_sent_ok = 1; mpc_sent_t = ms_now;
        for (int i = 0; i < 128; i++) mpc_led_sent[i] = 0;
        for (int i = 0; i < 16; i++) mpc_pad_sent[i] = 0xFFFFFFFFu;
    }
    for (int i = 0; i < 16; i++) {               /* VIBE pad i (top left first) = MPC pad (3 - row) · 4 + col */
        float l = mpc_pad_lv[i]; if (l < 0) l = 0; if (l > 1) l = 1;
        uint32_t c = mpc_pad_rgb[i];
        if (mpc_levels && !perform) c = pad_rgb(sel), l = (pad_hot[sel] ? 1.0f : 0.35f);
        uint8_t r = (uint8_t)((float)(c >> 17 & 127) * l), g = (uint8_t)((float)(c >> 9 & 127) * l), b = (uint8_t)((float)(c >> 1 & 127) * l);
        int k = (3 - i / 4) * 4 + i % 4; uint32_t s = (uint32_t)r << 16 | (uint32_t)g << 8 | b;
        if (mpc_levels && !perform && k == 0) s = 0x7F7F7F & (s | 0x404040);   /* (16 LEVELS: pad 1 = the sound as it is) */
        if (s == mpc_pad_sent[k]) continue;
        mpc_pad_sent[k] = s;
        uint8_t m[12] = { 0xF0, 0x47, 0x7F, 0x5C, 0x65, 0x00, 0x04, (uint8_t)k, (uint8_t)(s >> 16), (uint8_t)(s >> 8 & 127), (uint8_t)(s & 127), 0xF7 };
        vibe_panel_send_sysex(m, 12);
    }
    int a = area_now(), bl = blink();
    static const uint8_t AREA_BTN[PG_N] = { 6, 1, 0, 75, 7, 74 };   /* SAMPLE PAD FX KNOB FX CHOP SEQ LOOP */
    for (int i = 0; i < PG_N; i++) mpc_led(AREA_BTN[i], i == a ? 2 : 1, 1);
    mpc_led(43, mute_mode && trk_pads() ? 2 : 1, 1);
    mpc_led(40, mpc_levels ? 2 : 1, 1);
    mpc_led(36, view_now() == V_LOAD ? 2 : 1, 1);
    mpc_led(53, playing && (int)((pos - pat_base) / (PPQ / 4)) % 4 == 0 ? 2 : 1, 1);   /* TAP: the beat */
    mpc_led(9, erase_held ? 2 : 1, 1);
    mpc_led(73, rs == RS_ARMED ? (bl ? 2 : 0) : rs != RS_OFF && !rsrc ? 2 : 1, 0);
    mpc_led(80, cnt_on ? (bl ? 2 : 0) : recording ? 2 : 1, 0);
    mpc_led(82, playing ? 2 : 1, 0);
    mpc_led(81, 1, 0);
    mpc_led(49, shift ? 2 : 0, 0);
    mpc_led(35, bank ? 2 : 1, 0);
    mpc_led(11, repeat_held || repeat_latch ? 2 : 1, 0);
    { int n = 0; for (int k = AREA_FIRST[a]; k < AREA_FIRST[a + 1]; k++) n += view_shown(k); mpc_led(55, n > 1, 0); mpc_led(54, n > 1, 0); }
    for (int i = 0; i < 8; i++) mpc_led(57 + i, i == bank ? 2 : 0, 0);   /* (the row of eight: the bank, if it is that – a guess of the protocol's) */
}
