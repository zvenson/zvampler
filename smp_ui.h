/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER – the controls and the display (480 x 320, the OberVave 3 style: a header, the page over the full width, the
 * soft keys below). The idea: no menu between a sound and a pad, and a beat in a minute.
 *
 *   PADS        play (and select) · CHOP: pad n plays from cut n (the selected pad stays) · SHIFT + pad: select only (SEQ TRACKS: the track) · STOP held + pad, twice: the pad empty
 *   REC + PAD   SAMPLE page (and INPUT) only: hold both – that pad records IN 1 · REC alone: the selected pad (a full one:
 *               twice) · on every other page REC records the BEAT into the selected track (never a sample)
 *   SHIFT + REC RESAMPLE: the beat (one pass) or the output onto the next empty pad
 *   PLAY        play / stop the beat · REC + PLAY or SHIFT + PLAY: record into the pattern · STOP: stop (twice: to the top)
 *   K1-K6       six areas with their pages (VIEWS, 1.18): SAMPLE (EDIT LOAD RECORD PAD) · SOUND (ENV FILTER SEND) ·
 *               FX (PERFORM DELAY REVERB MOD PHASER MASTER) · CHOP · SEQ (TRACKS PADS TRACK MIX AUTO) · SONG (SONG PROJECT SETUP) – the same K again = the next
 *               page (K4 again = CHOP!) · K5 held + pads = NOTE REPEAT · SHIFT + K1-K6 = pads 1-6, tapped on SEQ = the next page
 *               (SDK 12 areas: a controller's BANK − / + steps through the six areas and never presses an F key)
 *               · its TAP (MPK: TAP TEMPO) = the same K once more: the area's next page · SHIFT + TAP = the next bank (as MENU)
 *   SHIFT       held alone: nothing (no help card, no panel – SEQ · SETUP has the panel) · big steps ask first (EXPORT, RESAMPLE, CLEAR, STOP + pad: twice)
 *   X1-X4       (SDK 19 extras – the VIBE Box's encoder 1-4 pushes) SEQ · TRACKS: the selected track's row, its 4 tracks on / off
 *   ENC 1-4     the four values of the page (SHIFT: finer) · A = the next / previous pad · B = the knob whose column was tapped, knob 1 at first (2.3; SEQ: PATTERN, BARS; the MPC Sample: ATTACK, RELEASE) · DATA: zoom,
 *               slice, list, the bar (STEP), the song step
 *   F1-F6       per page – SAMPLE / ENV / CHOP: LOAD INPUT MODE REVERSE SAVE FULL-LEVEL · FX: (none – the knobs)
 *               PERFORM · SEQ: STEP TRACKS UNDO CLEAR SEQS ERASE · SONG: SONG INSERT DELETE RESAMPLE EXPORT
 *   TRACK PAGE  SEQ: ENTER (or DATA pressed) on a track = its own page (JJOS-like): the notes on a time line, one lane
 *               per sound · DATA = a note, then F1 widens it (SOUND · BAR · ALL) · A = move · B = velocity · ENC 1-4
 *               LENGTH VELOCITY SOUND GRID · F2 QUANT · F3 UNDO · F4 COPY · F5 DONE · F6 DELETE · nothing selected: F6 QUANT ALL (the whole track) · ENC 1 BARS,
 *               2-4 its channel · F1 STEP (tap a step: on / off · hold it + a knob: edit it) · F2 SOLO · F3 UNDO · F4 CLEAR ·
 *               F5 AUTO (TYPE: SEQ · SETUP F3) · the pads play through it, REC records into it · RETURN = the selection off, then back
 *   AUTO        the track page's F5: the channel knobs' automation (VOLUME FILTER DELAY REVERB PAN) – REC + a knob turned
 *               records it (touch: overwrites while turning) · ENC 1 which knob · DATA a point · A when · B / 2 how much ·
 *               4 GRID · F1 ADD F2 DELETE F3 UNDO F4 CLEAR (twice) F5 DONE F6 SMOOTH · RETURN = the notes
 *   ◀ ▶         the pad before / after · MENU: the next bank (A-D; SHIFT: the one before) · keys:
 *               F6 KEYS PAD: a key per pad (CHOP: per cut) · KEYS MEL: the selected
 *               pad chromatic (C4 = as it was sampled) · SHIFT + F6 FULL · MIDI notes 36-99 on channel 10: the 64 pads
 *   PERFORM     pads 9-16 = STUTTER 1/4 1/8 1/16 1/32 · TAPE STOP · REVERSE · FILTER · GATE (held = on) */

enum { PG_SAMPLE, PG_ENV, PG_FX, PG_CHOP, PG_SEQ, PG_SONG, PG_N };
static const char *const PG_NAME[PG_N] = {"SAMPLE", "SOUND", "FX", "CHOP", "SEQ", "SONG"};   /* (the K keys: the six areas – see VIEWS) */
static const uint32_t PG_RGB[PG_N] = {0xFFB020, 0x6EE7A8, 0x3FA9F5, 0xFF5A8A, 0xB38CFF, 0xFF6A1A};
enum { OV_NONE, OV_LOAD, OV_INPUT };
static int page, ov;
static int rec_samples(void) { return (page == PG_SAMPLE && !ov) || ov == OV_INPUT; }   /* the pages where REC samples IN 1 */
static int prjpage, prj_cur, prj_browse;         /* SONG · PROJECT: its own view · the slot DATA points at · F5 LOAD: the browser on it */
static int help;                                     /* HOME: the controls (vg_controls) */
static const char *const HELP[] = {
    "K1 - K6", "SAMPLE SOUND FX CHOP SEQ SONG \xC2\xB7 again: next page",
    "ENCODER 1 - 4", "the four values on screen", "DATA", "zoom, a slice, a note, the row \xE2\x80\x93 per page",
    "PADS", "play \xC2\xB7 on SEQ: tracks on / off \xC2\xB7 9-16 on PERFORM: effects",
    "REC + PAD", "on SAMPLE: IN 1 onto that pad \xC2\xB7 else REC: the beat",
    "PLAY", "the beat \xC2\xB7 SHIFT: record pads and keys", "SHIFT + REC", "resample one pass onto a free pad",
    "K5 HELD + PADS", "note repeat \xC2\xB7 SHIFT + K1-K6: pads 1-6", "MENU", "bank A - D", "\xE2\x97\x80 \xE2\x96\xB6 \xC2\xB7 ENTER", "pad \xC2\xB7 hear it / open",
    "\xE2\x86\xA9", "back a level" };
static int browsing(void) { return ov == OV_LOAD || prj_browse; }
static void seq_choose(int p);
static void song_by_page(void) { if (!playing) song_on = page == PG_SONG && !prjpage; }   /* PLAY on SONG plays the song, elsewhere the SEQ */
/* SONG · PROJECT: project k plays – stopped at once, playing when this SEQ's pass ends (its pad again: it stays) */
static void prj_go(int k)
{
    char m[48];
    if (!PV[k].used) { say("EMPTY SLOT – F1 NEW · F2 COPIES THE PLAYING ONE HERE"); return; }
    if (k == prj) { if (prj_next >= 0) { prj_next = -1; say("STAYS"); } else say("PLAYING ALREADY"); return; }
    prj_choose(k);
    scopy(m, PV[k].name, sizeof m); scat(m, playing ? " – WHEN THIS SEQ ENDS" : " – PLAYING NOW", sizeof m); say(m);
}
static int seq_setup, padmenu, pm_sel;          /* SEQ · SETUP and SAMPLE · PAD: views of their own (see VIEWS) */
static int erase_held, seqs_mode, trk_in;       /* trk_in: the chosen track's own page is open – the pads play (and REC records) there */
static int setup_row;
#define NAME_MAX 16                              /* PROJECT: a name edited letter by letter – knob 2 where, knob 3 which */
static int mix_row;                              /* MIX (Sven): the row B chose – knobs 1-4 turn it for the frame's four tracks (VOL PAN FILTER) */
static int mix_first(void) { return trk_sel > NTRK - 4 ? NTRK - 4 : trk_sel; }   /* the frame: the selected track and the three after it */
static int name_at = -1; static uint32_t name_t;                           /* SEQ · SETUP: which row the knobs 1-4 turn (DATA) – 0 tempo, swing, quant, repeat · 1 SEQ, bars, metro, launch */
static int syn_on, syn_pg;                      /* the track page's SYNTH view (a SYNTH track: its OberVave sound), its page of four */
static int ss_on, ss_slot, ss_at = -1; static char ss_name[12];   /* SAVE SOUND (F4 on SYNTH): on, the user's place (0 = 71), its name, the letter edited */
static int trk_synth(int t) { return t >= 0 && t < NTRK && ttype[t] == TT_MIDI && TOB[t].dest; }
static int trk_cur = -1, trk_kept;               /* the track page: the note DATA points at (an index into PAT[pat].ev) · its first edit kept for UNDO */
static int seq_pads;                             /* (2.5) SEQ · PADS: the 16 pads with what is on them – they play, they switch no track */
static int trk_pads(void)                        /* SEQ: the pads are the tracks – F2 TRACKS, or by itself while it plays (not recording, not in a track) */
{
    if (page != PG_SEQ || ov || step_mode || seqs_mode || erase_held || seq_pads) return 0;
    return mute_mode || (playing && !recording && !trk_in);
}
static int shift, shift_used, shift_taken, stop_held, rec_btn, rec_btn_stopped; static uint32_t rec_btn_t, shift_t, shift_tap;   /* shift_tap: SHIFT tapped alone (as the DJ): the next pad or F key within 1.5 s has it */
static int tapped(void) { int t = shift_tap && ms_now - shift_tap < 1500u; shift_tap = 0; return t; }
static int zoom_lv, zoom_end;                    /* SAMPLE: zoom 2^zoom_lv around START (zoom_end: END) */
static volatile int vw_fix; static volatile uint32_t vw_a; static int vw_sel, vw_zoom;   /* (2.3) … or where a finger pushed it (till a knob moves START / END) */
static int seq_field, seq_edit, seq_pick;        /* seq_pick: the SEQ DATA points at (pressed: it comes) */                  /* SEQ, JJOS-style: DATA's cursor on the SEQ field at the top · ENTER: DATA chooses the SEQ */
enum { FS_FILTER, FS_SEND, FS_DELAY, FS_MASTER, FS_MIX, FS_CRUSH, FS_MOD, FS_PHASER, FS_SENDS, FS_REVERB };   /* fx_sub: what the FX page shows (FILTER CRUSH SEND: the pad's) */
static int fx_sub, song_cur, stop_t; static uint32_t seq_peek_t;   /* seq_peek_t: a SEQ knob turned (its values shown a moment) */   /* fx_sub: FS_ above · SONG: the step chosen */

/* ---------------------------------------------------------------- big steps ask first ---------------------------- */
enum { SURE_EXPORT = 1, SURE_RESAMPLE, SURE_CLEAR, SURE_AUTO, SURE_PRJ, SURE_SYN, SURE_SND, SURE_KIT, SURE_PAD = 100 };
static int sure_what; static uint32_t sure_t;
static int asking(int what) { return sure_what == what && ms_now - sure_t < 2500u; }
static int sure(int what, const char *ask)       /* once: asks (the key says SURE?) · the same again within 2.5 s: does it */
{
    if (asking(what)) { sure_what = 0; return 1; }
    sure_what = what; sure_t = ms_now; say(ask); return 0;
}

/* ---------------------------------------------------------------- values ---------------------------------------- */
static void pad_name(int p, char *b) { char t[4]; b[0] = BANK_NAME[p / NPADS]; b[1] = 0; scat(b, vg_itoa(p % NPADS + 1, t), 8); }   /* "A3" */
static float stepf(float v, float d, float lo, float hi) { v += d; return v < lo ? lo : v > hi ? hi : v; }
static int name_edit(char *N, int max, int *at, int letter, float d)   /* a name letter by letter (PROJECT, SAVE SOUND): knob 2 where, knob 3 which · 1 = changed */
{
    int n = (int)slen(N);
    if (*at < 0) *at = n < max ? n : max - 1;    /* (first touch: at its end) */
    if (!letter) { *at = (int)stepf((float)*at, d > 0 ? 1 : -1, 0, (float)(n < max ? n : max - 1)); return 0; }
    static const char CS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.";
    int k = 0, ncs = (int)sizeof CS - 1; char ch = *at < n ? N[*at] : ' ';
    for (int i = 0; i < ncs; i++) if (CS[i] == ch) k = i;
    k = (k + (d > 0 ? 1 : -1) + ncs) % ncs;
    if (*at >= n) { N[n] = ' '; N[n + 1] = 0; n++; }
    N[*at] = CS[k];
    while (n > 1 && N[n - 1] == ' ' && *at < n - 1) N[--n] = 0;   /* (spaces at its end go – not under the cursor) */
    return 1;
}
/* a loop's tempo (a pad of a second or more): its length from START to END as 1-16 whole bars – the count that
   gives a tempo of 70-180, nearest the SEQ's and no more than 1.4 x off it – and as it plays: PITCH and FINE make it faster or slower with the pitch.
   0 = not a loop */
static float loop_bpm_of(int smp, uint32_t a, uint32_t b_, float semis, int *beats, float *as_played)
{
    if (smp < 0 || b_ <= a) return 0;
    float sec = (float)(b_ - a) / SM[smp].rate; if (sec < 1.3f) return 0;   /* (a bar at 180 at least: a hit is no loop) */
    float best = 0, bd = 1e9f; int bb = 0;
    for (int b = 4; b <= 64; b += 4) {           /* whole bars: 1-16 (3 and 6 too) */
        float t = 60.0f * (float)b / sec; if (t < 70.0f || t >= 180.0f) continue;
        float dist = vd_absf(vd_log2(t / bpm)); if (dist < bd) { bd = dist; best = t; bb = b; }
    }
    if (!bb || bd > 0.5f) return 0;              /* (more than 1.4 x off the SEQ's tempo: a hit, not a loop) */
    if (beats) *beats = bb;
    if (as_played) *as_played = best * vd_exp2(semis / 12.0f);
    return best;
}
static float loop_bpm(const pad_t *P, int *beats, float *as_played) { return loop_bpm_of(P->smp, P->start, P->end, P->pitch + P->fine * 0.01f, beats, as_played); }
static void loop_badge(float now, float orig, int beats, int right)   /* "2 BARS · 92.0 BPM (97.9)" in the wave's corner */
{
    char b[64], u[16];
    scopy(b, vg_itoa(beats / 4, u), sizeof b); scat(b, beats >= 8 ? " BARS · " : " BAR · ", sizeof b);
    scat(b, vg_ftoa(now, 1, u), sizeof b); scat(b, " BPM", sizeof b);
    if (vd_absf(now - orig) >= 0.05f) { scat(b, " (", sizeof b); scat(b, vg_ftoa(orig, 1, u), sizeof b); scat(b, ")", sizeof b); }
    int w = vg_text_width(b, VG_BOLD) + 12, x = right ? 466 - w : 14;
    vg_round(x, 46, w, 20, 5, 0x0B0E16);
    vg_text(b, x + 6, 48, VG_BOLD, vd_absf(now - bpm) < 0.05f ? GREEN : FG, VG_LEFT);   /* (green: the SEQ's tempo) */
}
static void say_loop(const pad_t *P)             /* PITCH / FINE turned: the pitch, and a loop's tempo with it */
{
    char m[64], t[16]; float now;
    scopy(m, "PITCH ", sizeof m); scat(m, P->pitch > 0 ? "+" : "", sizeof m); scat(m, vg_itoa((int)P->pitch, t), sizeof m);
    scat(m, P->fine >= 0 ? " +" : " ", sizeof m); scat(m, vg_ftoa(P->fine, P->fine == (float)(int)P->fine ? 0 : 1, t), sizeof m); scat(m, " CT", sizeof m);
    if (loop_bpm(P, 0, &now)) { scat(m, " · LOOP ", sizeof m); scat(m, vg_ftoa(now, 1, t), sizeof m); scat(m, " BPM", sizeof m); }
    say(m);
}
static float time_step(float ms, float d) { float s = ms < 10 ? 1 : ms < 100 ? 5 : ms < 1000 ? 25 : 100; return ms + d * s; }
static void view_of(int s, uint32_t *v0, uint32_t *v1)   /* the part of the sample the SAMPLE page shows */
{
    uint32_t fr = SM[s].frames, w = fr >> zoom_lv; if (w < 64) w = 64; if (w > fr) w = fr;
    uint32_t c = zoom_end ? PAD[sel].end : PAD[sel].start, a = c > w / 2 ? c - w / 2 : 0;
    if (vw_fix && vw_sel == sel && vw_zoom == zoom_lv) a = vw_a;
    if (a + w > fr) a = fr - w;
    *v0 = a; *v1 = a + w;
}

/* ---- the track page: the selected track's notes in time order, a cursor on one of them ------------------------- */
static uint16_t tidx[MAXEV]; static int ntidx; static unsigned tidx_gen = ~0u; static int tidx_pat = -1, tidx_trk = -1;
static void trk_index(void)                      /* (rebuilt only after a change) */
{
    if (tidx_gen == seq_gen && tidx_pat == pat && tidx_trk == trk_sel) return;
    tidx_gen = seq_gen; tidx_pat = pat; tidx_trk = trk_sel; ntidx = 0;
    const pat_t *P = &PAT[pat];
    for (int j = 0; j < P->n; j++) {
        if (P->ev[j].trk != trk_sel) continue;
        int k = ntidx++; while (k > 0 && P->ev[tidx[k - 1]].tick > P->ev[j].tick) { tidx[k] = tidx[k - 1]; k--; }
        tidx[k] = (uint16_t)j;
    }
}
static int trk_cur_pat = -1;                     /* (the SEQ the note DATA points at is in – another SEQ came: no note) */
static int trk_cur_ok(void) { if (trk_cur_pat != pat || trk_cur < 0 || trk_cur >= PAT[pat].n || PAT[pat].ev[trk_cur].trk != trk_sel) trk_cur = -1; return trk_cur; }
static int trk_cur_pos(void) { trk_index(); for (int k = 0; k < ntidx; k++) if (tidx[k] == trk_cur) return k; return -1; }
/* the selection (EVF_SEL on the notes): DATA chooses a note, F1 SELECT widens it – the notes of its sound, of its bar, all ·
 * the knobs then change all of them at once · STEP: a set step held is selected (as in sloopDX: held + a knob = edited,
 * let go untouched = cleared) */
enum { SC_NOTE, SC_SOUND, SC_BAR, SC_ALL, SC_N };
static const char *const SCOPE_NAME[SC_N] = {"NOTE", "SOUND", "BAR", "ALL"};
static int trk_scope, step_edit; static uint16_t step_held;   /* step_held: the set steps held (STEP) · step_edit: a knob turned meanwhile */
static int trk_nsel(void) { int n = 0; const pat_t *P = &PAT[pat]; for (int j = 0; j < P->n; j++) n += P->ev[j].trk == trk_sel && (P->ev[j].flags & EVF_SEL); return n; }
static void sel_none(void) { pat_t *P = &PAT[pat]; for (int j = 0; j < P->n; j++) P->ev[j].flags &= (uint8_t)~EVF_SEL; }
static void sel_mark(void)                       /* the selection: the note DATA points at, widened by the scope */
{
    sel_none(); if (trk_cur_ok() < 0) return;
    pat_t *P = &PAT[pat]; const ev_t C = P->ev[trk_cur]; int bar = C.tick / (4 * PPQ);
    for (int j = 0; j < P->n; j++) {
        ev_t *E = &P->ev[j]; if (E->trk != trk_sel) continue;
        if (trk_scope == SC_ALL || j == trk_cur || (trk_scope == SC_SOUND && E->slot == C.slot && E->note == C.note) || (trk_scope == SC_BAR && E->tick / (4 * PPQ) == bar)) E->flags |= EVF_SEL;
    }
}
static void sel_off(void) { sel_none(); trk_cur = -1; trk_kept = 0; trk_scope = SC_NOTE; }
static void trk_note_step(int dd)                /* DATA on the track page: the note before / after */
{
    trk_cur_ok(); trk_index();
    if (!ntidx) { trk_cur = -1; say("NO NOTES IN IT YET"); return; }
    int k = trk_cur_pos(); k = k < 0 ? (dd > 0 ? 0 : ntidx - 1) : (int)stepf((float)k, dd, 0, ntidx - 1);
    trk_cur = tidx[k]; trk_cur_pat = pat; trk_kept = 0; sel_mark();
}
static void trk_note_edit(void) { if (!trk_kept) { undo_keep(); trk_kept = 1; } if (step_held) step_edit = 1; seq_changed(); }   /* (the first edit: UNDO goes back to before it) */
static int need_note(void) { if (trk_cur_ok() >= 0) return 1; say("TURN DATA: CHOOSE A NOTE FIRST"); return 0; }
static int grid_i(void) { return (int)quant ? (int)quant : 3; }   /* the grid edits use: the quantise setting (OFF: 1/16) */
static void say_n(int n, const char *what)       /* "12 NOTES QUANTISED (F3 = UNDO)" */
{
    char m[48], t[8]; scopy(m, vg_itoa(n, t), sizeof m); scat(m, n == 1 ? " NOTE " : " NOTES ", sizeof m); scat(m, what, sizeof m); scat(m, " (F3 = UNDO)", sizeof m); say(m);
}
static void trk_note_del(void)                   /* F6: the selected notes gone */
{
    if (!need_note()) return;
    int k = trk_cur_pos(), n = 0; undo_keep();
    for (int j = PAT[pat].n - 1; j >= 0; j--) if (PAT[pat].ev[j].trk == trk_sel && (PAT[pat].ev[j].flags & EVF_SEL)) { ev_delete(pat, j); n++; }
    seq_changed(); trk_index();
    trk_scope = SC_NOTE; trk_cur = ntidx ? tidx[k < ntidx ? k : ntidx - 1] : -1; trk_kept = 0; sel_mark();
    say_n(n, "DELETED");
}
static void trk_quantise(void)                   /* F2: the selected notes onto the grid (two landing on one place: the louder stays) */
{
    if (!need_note()) return;
    pat_t *P = &PAT[pat]; int q = Q_TICKS[grid_i()], Lt = trk_len(pat, trk_sel), n = 0; undo_keep();
    for (int j = 0; j < P->n; j++) {
        ev_t *E = &P->ev[j]; if (E->trk != trk_sel || !(E->flags & EVF_SEL)) continue;
        int nt = (E->tick + q / 2) / q * q; if (nt >= Lt) nt -= Lt;
        if (nt != E->tick) { E->tick = (uint16_t)nt; n++; }
    }
    for (int j = P->n - 1; j >= 0; j--) {        /* (doubles: the same sound on the same tick) */
        const ev_t *E = &P->ev[j]; if (E->trk != trk_sel || !(E->flags & EVF_SEL)) continue;
        for (int i = 0; i < P->n; i++) {
            const ev_t *F = &P->ev[i];
            if (i == j || F->trk != trk_sel || F->tick != E->tick || F->slot != E->slot || F->note != E->note) continue;
            if (F->vel > E->vel || (F->vel == E->vel && i < j)) { if (trk_cur == j) trk_cur = i; ev_delete(pat, j); if (trk_cur > j) trk_cur--; break; }
        }
    }
    trk_kept = 1; seq_changed();
    char m[48] = "QUANTISED TO "; scat(m, Q_NAME[grid_i()], sizeof m);
    if (!n) scat(m, " – ON IT ALREADY", sizeof m); else { char t[8]; scat(m, " · ", sizeof m); scat(m, vg_itoa(n, t), sizeof m); scat(m, " MOVED", sizeof m); }
    say(m);
}
static void trk_quant_all(void)                  /* F6 QUANT ALL (nothing selected): the whole track onto the grid, one press */
{
    int j = 0; while (j < PAT[pat].n && PAT[pat].ev[j].trk != trk_sel) j++;
    if (j >= PAT[pat].n) { say("NO NOTES IN THIS TRACK"); return; }
    trk_cur = j; trk_cur_pat = pat; trk_scope = SC_ALL; sel_mark(); trk_quantise(); sel_off();
}
static void trk_copy(void)                       /* F4: the selected notes once more right after them (the track grows when it must, up to 8 bars) */
{
    if (!need_note()) return;
    pat_t *P = &PAT[pat]; int t = trk_sel, b0 = MAXBARS, b1 = 0, n0 = P->n;
    for (int j = 0; j < n0; j++) if (P->ev[j].trk == t && (P->ev[j].flags & EVF_SEL)) { int b = P->ev[j].tick / (4 * PPQ); if (b < b0) b0 = b; if (b > b1) b1 = b; }
    int span = b1 - b0 + 1, need = b1 + 1 + span; uint8_t *B = &P->bars[t];
    if (need > *B && need > MAXBARS && span >= *B) { say("NO ROOM – THE TRACK HAS 8 BARS"); return; }
    undo_keep();
    if (need > *B && need <= MAXBARS) *B = (uint8_t)need;
    int Lt = trk_len(pat, t), off = span * 4 * PPQ, n = 0, cur = trk_cur;
    for (int j = 0; j < n0; j++) {
        ev_t E = P->ev[j]; if (E.trk != t || !(E.flags & EVF_SEL)) continue;
        int k = ev_add(pat, t, (uint16_t)((E.tick + off) % Lt), E.slot, E.vel, E.note, E.len); if (k < 0) break;
        P->ev[j].flags &= (uint8_t)~EVF_SEL; P->ev[k].flags = EVF_SEL; if (j == cur) trk_cur = k; n++;
    }
    trk_kept = 1; seq_changed();
    char m[48], tt[8]; scopy(m, vg_itoa(n, tt), sizeof m); scat(m, n == 1 ? " NOTE COPIED +" : " NOTES COPIED +", sizeof m); scat(m, vg_itoa(span, tt), sizeof m); scat(m, span > 1 ? " BARS (AGAIN = ONCE MORE)" : " BAR (AGAIN = ONCE MORE)", sizeof m); say(m);
}
static void trk_scope_next(void)                 /* F1 SELECT: NOTE -> SOUND -> BAR -> ALL */
{
    if (!need_note()) return;
    trk_scope = (trk_scope + 1) % SC_N; sel_mark();
    char m[48] = "SELECT "; scat(m, SCOPE_NAME[trk_scope], sizeof m); scat(m, " – ", sizeof m); char t[8]; scat(m, vg_itoa(trk_nsel(), t), sizeof m); scat(m, " NOTES", sizeof m); say(m);
}
static void step_hold(int st, int down)          /* STEP on the track page: a set step held = selected · let go untouched = cleared */
{
    uint16_t bit = (uint16_t)(1u << st);
    if (down) {
        int j = step_find(st, sel); if (j < 0) return;
        if (!step_held) { sel_none(); step_edit = 0; trk_kept = 0; trk_scope = SC_NOTE; }
        step_held |= bit; PAT[pat].ev[j].flags |= EVF_SEL; trk_cur = j; trk_cur_pat = pat;
        return;
    }
    step_held &= (uint16_t)~bit;
    if (!step_edit) { int j = step_find(st, sel); if (j >= 0) { ev_delete(pat, j); seq_changed(); } }
    if (!step_held) { sel_off(); step_edit = 0; }
}
/* (2.6, Sven 11.12.2026: "die Art der Spur – sehr umständlich umzustellen ... bei Track anstatt Reverb würde ich Type
   machen") the type as a value: 0 SEQUENCE · 1 SAMPLE (the selected pad) · 2 MIDI OUT · 3 SYNTH – knob 4 of the track page */
static int auto_on;
static const char *const TT_LABEL[5] = {"SEQUENCE", "16 LEVELS", "SAMPLE", "MIDI OUT", "SYNTH"};   /* (2.7, Sven: "a new type – 16 levels? Then it plays simply") */
static int trk_type_now(int t) { return ttype[t] == TT_SEQ ? 0 : ttype[t] == TT_LEVELS ? 1 : ttype[t] == TT_SAMPLE ? 2 : TOB[t].dest ? 4 : 3; }
static int trk_levels(void) { return ttype[trk_sel] == TT_LEVELS && page == PG_SEQ && !ov && trk_in && !auto_on && !step_mode && !seq_pads; }   /* the pads are 16 semitones of the track's sound: on its TRACK page */
static void trk_type_set(int k)
{
    int t = trk_sel, was = trk_type_now(t); char m[56] = "T", n[8]; scat(m, vg_itoa(t + 1, n), sizeof m);
    if (k == was) return;
    if ((k == 1 || k == 2) && PAD[sel].smp < 0) { say(k == 1 ? "16 LEVELS: SELECT A PAD WITH A SOUND FIRST" : "SAMPLE TRACK: SELECT A PAD WITH A SOUND FIRST"); return; }
    if (was >= 3) rel_midi_all();
    if (k == 1) { ttype[t] = TT_LEVELS; tslot[t] = (uint8_t)sel; TOB[t].dest = 0; syn_on = 0; scat(m, " = 16 LEVELS ", sizeof m); pad_name(sel, n); scat(m, n, sizeof m); scat(m, " – THE PADS PLAY IT IN TUNE", sizeof m); }
    else if (k == 0) { ttype[t] = TT_SEQ; TOB[t].dest = 0; syn_on = 0; scat(m, " = SEQUENCE", sizeof m); }
    else if (k == 2) { ttype[t] = TT_SAMPLE; tslot[t] = (uint8_t)sel; TOB[t].dest = 0; syn_on = 0; scat(m, " = SAMPLE ", sizeof m); pad_name(sel, n); scat(m, n, sizeof m); }
    else if (k == 3) { if (ttype[t] != TT_MIDI) tslot[t] = 0; ttype[t] = TT_MIDI; TOB[t].dest = 0; syn_on = 0; scat(m, " = MIDI OUT (MIX: THE CHANNEL)", sizeof m); }
    else {
        if (ttype[t] != TT_MIDI) tslot[t] = 0;
        ttype[t] = TT_MIDI; TOB[t].dest = 1;
        scat(m, obv_part(t) < 0 ? " = SYNTH – 4 AT MOST, THIS ONE STAYS SILENT" : " = SYNTH (K5: ITS SYNTH PAGE)", sizeof m);
    }
    voices_cut_trk((uint16_t)(1u << t)); seq_changed(); say(m);
}
static void trk_type_toggle(void)                /* F5: the selected track's next type (those that need a sound are skipped without one) */
{
    int k = trk_type_now(trk_sel);
    for (int i = 0; i < 5; i++) { k = (k + 1) % 5; if ((k == 1 || k == 2) && PAD[sel].smp < 0) continue; trk_type_set(k); return; }
}
/* ---- the track page's SYNTH view: a SYNTH track's OberVave sound, a page of four at a time (DATA: the page) ------ */
static int syn_val(int t, int id)                /* the track's value: its own sound, or its program's */
{
    if (id == OB_PROG) return TOB[t].prog;
    if (id < 0 || id >= OB_NV) return 0;
    if (TOB[t].own) return TOB[t].v[id];
    uint8_t pv[OB_NV]; prog_values(TOB[t].prog, pv);
    return pv[id];
}
static int syn_edited(int t)                     /* turned away from its program (the * after its name) */
{
    if (!TOB[t].own) return 0;
    uint8_t pv[OB_NV]; prog_values(TOB[t].prog, pv);
    for (int i = 0; i < OB_NV; i++) if (pv[i] != TOB[t].v[i]) return 1;
    return 0;
}
static void syn_take(tob_t *O)                   /* the track's sound becomes its program: a user's sound is copied (the project keeps it) */
{
    int u = prog_user(O->prog);
    if (u >= 0 && USND.used[u]) { __builtin_memcpy(O->v, USND.v[u], OB_NV); O->own = 1; } else O->own = 0;
}
static void ss_open(void)                        /* F4 on SYNTH: SAVE SOUND – DATA the place, knobs 2 / 3 the name, F4 saves */
{
    const tob_t *O = &TOB[trk_sel]; if (!trk_synth(trk_sel)) { say("NOT A SYNTH TRACK – TRACK PAGE: KNOB 4 TYPE"); return; }
    int u = prog_user(O->prog);
    if (u < 0) { u = 0; while (u < NUSER - 1 && USND.used[u]) u++; }   /* (a factory sound: the first free place) */
    ss_slot = u; ss_at = -1; prog_name(O->prog, ss_name, 11);
    ss_on = 1; say("SAVE SOUND – DATA = THE PLACE · KNOBS 2 / 3 = THE NAME · F4 = SAVE");
}
static void ss_save(void)
{
    char m[48], t[4]; int prog = ob_nprog() + ss_slot;
    if (USND.used[ss_slot] && prog != TOB[trk_sel].prog) {
        scopy(m, "F4 AGAIN = REPLACE ", sizeof m); scat(m, USND.name[ss_slot], sizeof m);
        if (!sure(SURE_SND, m)) return;
    }
    int n = (int)slen(ss_name); while (n > 0 && ss_name[n - 1] == ' ') ss_name[--n] = 0;
    if (!n) scopy(ss_name, "SOUND", sizeof ss_name);
    for (int i = 0; i < OB_NV; i++) USND.v[ss_slot][i] = (uint8_t)syn_val(trk_sel, i);
    scopy(USND.name[ss_slot], ss_name, sizeof USND.name[0]); USND.used[ss_slot] = 1;
    tob_t *O = &TOB[trk_sel]; O->prog = (uint8_t)prog; syn_take(O); ss_on = 0; seq_changed();
    if (usnd_write()) { say("NOT SAVED – THE STORE IS FULL?"); return; }
    scopy(m, "SAVED AS ", sizeof m); scat(m, vg_itoa(prog + 1, t), sizeof m); scat(m, " ", sizeof m); scat(m, ss_name, sizeof m); say(m);
}
static int knob_sel;                             /* (declared here: the track and synth pages ask for it; defined below) */
static void syn_encoder(int id, float d)
{
    int dd = d > 0 ? 1 : -1, t = trk_sel; tob_t *O = &TOB[t];
    if (ss_on) {                                 /* SAVE SOUND: DATA / knob 1 the place, knob 2 where in the name, knob 3 the letter */
        if (id == VE_DATA || id == VE_1) { ss_slot = (int)stepf((float)ss_slot, dd, 0, NUSER - 1); if (USND.used[ss_slot]) scopy(ss_name, USND.name[ss_slot], sizeof ss_name); ss_at = -1; }
        if (id == VE_2 || id == VE_3) { name_edit(ss_name, 10, &ss_at, id == VE_3, d); name_t = ms_now; }
        return;
    }
    if (id == VE_DATA) { syn_pg = (int)stepf((float)syn_pg, dd, 0, ob_npage() - 1); int ids[4]; say(ob_page(syn_pg, ids)); return; }
    if (!mpc && id == VE_B) id = VE_1 + knob_sel;   /* (2.6.1) B = the marked knob, A = the track (the MPC: B the track, as it was) */
    else if (!mpc && id == VE_A) id = VE_B;
    if (id == VE_B) {                            /* the track: the next SYNTH track that way (2.7 – before: any track, and the page was gone) */
        int n = trk_sel; do n += dd; while (n >= 0 && n < NTRK && !trk_synth(n));
        if (n < 0 || n >= NTRK) say("NO OTHER SYNTH TRACK THAT WAY"); else { trk_sel = n; char m[24] = "SYNTH TRACK T", q[4]; scat(m, vg_itoa(n + 1, q), sizeof m); say(m); }
        return;
    }
    if (id < VE_1 || id > VE_4) return;
    if (!trk_synth(t)) { say("NOT A SYNTH TRACK – TRACK PAGE: KNOB 4 TYPE"); return; }
    int ids[4]; ob_page(syn_pg, ids); int k = ids[id - VE_1]; if (k < 0) return;
    char m[40], nm[16];
    if (k == OB_PROG) {                          /* a program: the track's sound becomes it (its own goes) */
        O->prog = (uint8_t)stepf(O->prog, dd, 0, nprog() - 1); syn_take(O);
        scopy(m, vg_itoa(O->prog + 1, nm), sizeof m); scat(m, " ", sizeof m); prog_name(O->prog, nm, sizeof nm); scat(m, nm, sizeof m); say(m);
    } else {
        if (!O->own) { prog_values(O->prog, O->v); O->own = 1; }
        int mx = ob_param_max(k), st = (int)(d + (d > 0 ? 0.5f : -0.5f));   /* (a 0-127 knob: as fast as turned, SHIFT: one; a choice: one) */
        if (mx <= 24 || shift || !st) st = dd;
        O->v[k] = (uint8_t)stepf(O->v[k], (float)st, 0, (float)mx);
    }
    seq_changed();
}
static void syn_reload(void)                     /* F6: back to the program as it is */
{
    tob_t *O = &TOB[trk_sel]; if (!trk_synth(trk_sel)) { say("NOT A SYNTH TRACK – TRACK PAGE: KNOB 4 TYPE"); return; }
    if (!syn_edited(trk_sel)) { say("IT IS THE PROGRAM ALREADY"); return; }
    if (sure(SURE_SYN, "F6 AGAIN = BACK TO THE PROGRAM")) { syn_take(O); seq_changed(); say("THE PROGRAM AS IT IS"); }
}
/* ---- the track page's AUTO view: a knob's line, its points (DATA a point, A its time, B its value) --------------- */
static int auto_on, auto_prm, auto_cur = -1;     /* auto_cur: an index into PAT[pat].ap */
static int auto_list(int *idx)                   /* the lane's points, by time */
{
    const pat_t *P = &PAT[pat]; int n = 0;
    for (int j = 0; j < P->na; j++) if (P->ap[j].trk == trk_sel && P->ap[j].prm == auto_prm) {
        int k = n++; while (k > 0 && P->ap[idx[k - 1]].tick > P->ap[j].tick) { idx[k] = idx[k - 1]; k--; } idx[k] = j;
    }
    return n;
}
static int auto_ok(void) { const pat_t *P = &PAT[pat]; if (auto_cur < 0 || auto_cur >= P->na || P->ap[auto_cur].trk != trk_sel || P->ap[auto_cur].prm != auto_prm) auto_cur = -1; return auto_cur; }
static void auto_first(void) { static int idx[MAXAP]; auto_cur = auto_list(idx) ? idx[0] : -1; }
static void ap_str(int prm, float v, char *b, int n)   /* "+1.5 dB", "LP 40", "35 %", "L20" */
{
    char t[16];
    if (prm == AP_VOL) { scopy(b, v > 0 ? "+" : "", n); scat(b, vg_ftoa(v, 1, t), n); scat(b, " dB", n); }
    else if (prm == AP_CUT) { if (v > -0.02f && v < 0.02f) scopy(b, "OFF", n); else { scopy(b, v < 0 ? "LP " : "HP ", n); scat(b, vg_itoa((int)(vd_absf(v) * 100 + 0.5f), t), n); } }
    else if (prm == AP_PAN) { if (v > -0.025f && v < 0.025f) scopy(b, "C", n); else { scopy(b, v < 0 ? "L" : "R", n); scat(b, vg_itoa((int)(vd_absf(v) * 100 + 0.5f), t), n); } }
    else { scopy(b, vg_itoa((int)(v * 100 + 0.5f), t), n); scat(b, " %", n); }
}
static void auto_enter(int on)
{
    auto_on = on; sel_off(); step_mode = 0; step_held = 0;
    if (!on) { say("NOTES"); return; }
    auto_first();
    char m[64] = "AUTO "; scat(m, AP_NAME[auto_prm], sizeof m); scat(m, " – ENC 1 = WHICH KNOB · REC + KNOB = RECORD", sizeof m); say(m);
}
static void auto_add(void)                       /* F1: a point – at the playhead, or a step after the chosen one, or at the start */
{
    pat_t *P = &PAT[pat]; int t = trk_sel, Lt = trk_len(pat, t), q = Q_TICKS[grid_i()], tk = 0, cur = auto_ok();
    if (playing) tk = ((int)trk_pos(t) + q / 2) / q * q % Lt;
    else if (cur >= 0) tk = P->ap[cur].tick + q;
    for (;;) {
        if (tk >= Lt) { say("NO ROOM AFTER IT – CHOOSE AN EARLIER POINT"); return; }
        int taken = 0; for (int j = 0; j < P->na; j++) if (P->ap[j].trk == t && P->ap[j].prm == auto_prm && P->ap[j].tick == tk) taken = 1;
        if (!taken) break; tk += q;
    }
    float v; if (!ap_at(pat, t, auto_prm, tk, &v)) v = *ch_field(&CH[t], auto_prm);
    undo_keep(); int j = ap_add(pat, t, auto_prm, tk, v); if (j < 0) return;
    auto_cur = j; seq_changed(); say("POINT ADDED – A = WHEN · KNOB 2 = HOW MUCH");
}
static void auto_del(void)                       /* F2: the chosen point */
{
    static int idx[MAXAP]; if (auto_ok() < 0) { say("TURN DATA: CHOOSE A POINT FIRST"); return; }
    int n = auto_list(idx), k = 0; while (k < n && idx[k] != auto_cur) k++;
    int keep = k + 1 < n ? idx[k + 1] : k > 0 ? idx[k - 1] : -1;   /* (the next one is chosen then) */
    undo_keep(); ap_delete(pat, auto_cur); if (keep > auto_cur) keep--; auto_cur = keep; seq_changed(); say("POINT DELETED (F3 = UNDO)");
}
static void auto_clear(void)                     /* F4 twice: the whole line of this knob */
{
    undo_keep(); for (int j = PAT[pat].na - 1; j >= 0; j--) if (PAT[pat].ap[j].trk == trk_sel && PAT[pat].ap[j].prm == auto_prm) ap_delete(pat, j);
    auto_cur = -1; seq_changed(); char m[48] = "AUTO "; scat(m, AP_NAME[auto_prm], sizeof m); scat(m, " CLEARED (F3 = UNDO)", sizeof m); say(m);
}
static void auto_smooth(void)                    /* F6: the line rounded (each point toward its neighbours), then the points it needs no more go */
{
    static int idx[MAXAP]; static float nv[MAXAP]; pat_t *P = &PAT[pat];
    int n = auto_list(idx); if (n < 3) { say("SMOOTH NEEDS 3 POINTS OR MORE"); return; }
    undo_keep();
    for (int k = 0; k < n; k++) nv[k] = k == 0 || k == n - 1 ? P->ap[idx[k]].v : 0.25f * P->ap[idx[k - 1]].v + 0.5f * P->ap[idx[k]].v + 0.25f * P->ap[idx[k + 1]].v;
    for (int k = 0; k < n; k++) P->ap[idx[k]].v = nv[k];
    float tol = (AP_HI[auto_prm] - AP_LO[auto_prm]) * 0.01f; int gone = 0, a = 0;
    for (int k = 1; k + 1 < n; k++) {             /* (a point on the straight line between the last kept one and the next: not needed) */
        const ap_t *A = &P->ap[idx[a]], *B = &P->ap[idx[k]], *C = &P->ap[idx[k + 1]];
        float lin = A->v + (C->v - A->v) * (float)(B->tick - A->tick) / (float)(C->tick - A->tick);
        if (vd_absf(lin - B->v) < tol) { P->ap[idx[k]].trk = 0xFF; gone++; } else a = k;
    }
    for (int j = P->na - 1; j >= 0; j--) if (P->ap[j].trk == 0xFF) ap_delete(pat, j);
    auto_first(); seq_changed();
    char m[48] = "SMOOTHED", t[8]; if (gone) { scat(m, " · ", sizeof m); scat(m, vg_itoa(gone, t), sizeof m); scat(m, " POINTS LESS", sizeof m); } scat(m, " (F3 = UNDO)", sizeof m); say(m);
}
static void auto_encoder(int id, float d)        /* AUTO: 1 which knob · 2 / B the value · 4 GRID · DATA a point · A its time */
{
    static int idx[MAXAP]; int dd = d > 0 ? 1 : -1, t = trk_sel, Lt = trk_len(pat, t); float fine = shift ? 0.2f : 1.0f; pat_t *P = &PAT[pat];
    if (!mpc && id == VE_B) id = VE_1 + knob_sel;   /* (2.7) B = the marked knob here too (VALUE is knob 2) */
    if (id == VE_3) id = VE_A;                   /* (knob 3 shows WHEN: it turns it, as A) */
    if (id == VE_1) { auto_prm = (auto_prm + dd + AP_N) % AP_N; auto_first(); say(AP_NAME[auto_prm]); return; }
    if (id == VE_4) { quant = stepf(quant, dd, 0, 6); char m[24] = "GRID "; scat(m, Q_NAME[grid_i()], sizeof m); say(m); seq_changed(); return; }
    int n = auto_list(idx), cur = auto_ok(), k = 0; while (k < n && idx[k] != cur) k++;
    if (id == VE_DATA) { if (!n) { say("NO POINTS – F1 = ADD ONE · OR REC + TURN THE KNOB"); return; } k = cur < 0 ? 0 : k + dd; if (k < 0) k = 0; if (k >= n) k = n - 1; auto_cur = idx[k]; return; }
    if (cur < 0) { say(n ? "TURN DATA: CHOOSE A POINT FIRST" : "NO POINTS – F1 = ADD ONE"); return; }
    ap_t *A = &P->ap[cur];
    if (id == VE_A) {                            /* its time: on the grid (SHIFT: a 64th), between its neighbours */
        int q = shift ? PPQ / 16 : Q_TICKS[grid_i()], lo = k > 0 ? P->ap[idx[k - 1]].tick + 1 : 0, hi = k + 1 < n ? P->ap[idx[k + 1]].tick - 1 : Lt - 1;
        int nt = shift ? A->tick + dd * q : (dd > 0 ? (A->tick / q + 1) * q : (A->tick - 1) / q * q);
        if (A->tick == 0 && dd < 0) nt = 0;
        if (nt < lo) nt = lo; if (nt > hi) nt = hi; A->tick = (uint16_t)nt;
    } else if (id == VE_B || id == VE_2) {
        float st = auto_prm == AP_VOL ? 0.5f : 0.02f; A->v = stepf(A->v, d * st * fine, AP_LO[auto_prm], AP_HI[auto_prm]);
    } else { say("AUTO: 1 = KNOB · 2 = VALUE · A = TIME · 4 = GRID"); return; }
    seq_changed();
}

static void trk_enter(int in)                    /* ENTER / DATA on a track: its page · again, or RETURN: back to the 16 */
{
    trk_in = in; sel_off(); step_held = 0; seq_edit = 0; auto_on = 0; syn_on = 0; ss_on = 0; seq_pads = 0;
    if (in) { mute_mode = 0; seqs_mode = 0; char m[48] = "T", t[4]; scat(m, vg_itoa(trk_sel + 1, t), sizeof m); scat(m, " – DATA = A NOTE · THE PADS PLAY INTO IT", sizeof m); say(m); }
    else say("THE 16 TRACKS");
}
static void trk_encoder(int id, float d)         /* the track page – nothing selected: 1 BARS 2 VOL 3 FILTER 4 TYPE · notes selected: 1 LENGTH 2 VELOCITY 3 SOUND 4 GRID · DATA = a note · A = move · B = velocity */
{
    int dd = d > 0 ? 1 : -1, t = trk_sel; float fine = shift ? 0.2f : 1.0f; chan_t *C = &CH[t];
    if (auto_on) { auto_encoder(id, d); return; }
    if (id == VE_DATA) { if (step_mode) step_bar = (int)stepf((float)step_bar, dd, 0, PAT[pat].bars[t] - 1); else trk_note_step(dd); return; }
    if (!mpc && id == VE_B) id = VE_1 + knob_sel;   /* (2.6.1, Sven on the Micro: "B should turn what is marked B") – before: velocity, and without a note only a message */
    if (trk_cur_ok() < 0) {
        if (id == VE_1) { uint8_t *B = &PAT[pat].bars[t]; *B = (uint8_t)stepf(*B, dd, 1, MAXBARS); if (step_bar >= *B) step_bar = *B - 1; seq_changed(); return; }
        if (id == VE_2) { C->vol = stepf(C->vol, d * 0.5f * fine, -40, 6); auto_touch(t, AP_VOL); seq_changed(); return; }
        if (id == VE_3) { C->cut = stepf(C->cut, d * 0.02f * fine, -1, 1); auto_touch(t, AP_CUT); seq_changed(); return; }
        if (id == VE_4) { static float acc; acc += d; int k = (int)acc; if (!k) return; acc = 0; trk_type_set((int)stepf((float)trk_type_now(t), k > 0 ? 1 : -1, 0, 4)); return; }   /* (2.6: TYPE – the reverb send is on SENDS) */
        need_note(); return;
    }
    if (id == VE_4) { quant = stepf(quant, dd, 0, 6); char m[24] = "GRID "; scat(m, Q_NAME[(int)quant], sizeof m); say(m); seq_changed(); return; }
    pat_t *P = &PAT[pat]; int Lt = trk_len(pat, t), q = shift ? PPQ / 16 : Q_TICKS[grid_i()], to = -1;
    if (id == VE_3) {                            /* SOUND: all of them onto the next / the previous pad with a sound */
        to = P->ev[trk_cur].slot; do to = (to + dd + NSLOT) % NSLOT; while (PAD[to].smp < 0 && to != P->ev[trk_cur].slot);
    }
    for (int j = 0; j < P->n; j++) {
        ev_t *E = &P->ev[j]; if (E->trk != t || !(E->flags & EVF_SEL)) continue;
        if (id == VE_A) { int nt = E->tick + dd * q; while (nt < 0) nt += Lt; while (nt >= Lt) nt -= Lt; E->tick = (uint16_t)nt; }   /* move: the grid (SHIFT: a 64th) */
        else if (id == VE_B || id == VE_2) E->vel = (uint8_t)stepf(E->vel, dd * (shift ? 1 : 5), 1, 127);
        else if (id == VE_1) { int nl = dd > 0 ? (E->len / q + 1) * q : (E->len - 1) / q * q; E->len = (uint16_t)(nl < 6 ? 6 : nl > Lt ? Lt : nl); }   /* length: to the next grid line */
        else if (id == VE_3) E->slot = (uint8_t)to;
    }
    if (id == VE_3) { char m[32] = "SOUND ", tt[8]; pad_name(to, tt); scat(m, tt, sizeof m); if (PAD[to].smp >= 0) { scat(m, " ", sizeof m); scat(m, PAD[to].name, sizeof m); } say(m); }
    trk_note_edit();
}

static void bank_say(void); static int shf(void);
static void pad_step(float d)                    /* (2.3, Sven 10.12.2026) A pages through the pads – before: ATTACK, unseen (that is SOUND · ENV's knob 1) */
{
    static float acc; acc += d; int k = (int)acc; if (!k) return; acc -= (float)k;
    if (shf()) { bank = (bank + (k > 0 ? 1 : NBANK - 1)) % NBANK; sel = bank * NPADS + sel % NPADS; vw_fix = 0; bank_say(); return; }   /* (2.6.1, Sven: "and how do I change the bank?") SHIFT + A = the bank */
    int p = sel % NPADS + k;
    {   /* (2.6.1, Sven: "how do I change the bank?" – the big VIBE's A is SHIFT + knob 1 already, and it has no touch)
           A stops at the bank's end; three clicks further against the end go on into the next bank, and say so */
        static int over; int nb = -1;
        if (p < 0) { over = over < 0 ? over - 1 : -1; if (over <= -3 && bank > 0) nb = bank - 1; }
        else if (p >= NPADS) { over = over > 0 ? over + 1 : 1; if (over >= 3 && bank < NBANK - 1) nb = bank + 1; }
        else over = 0;
        if (nb >= 0) { over = 0; sel = nb * NPADS + (nb > bank ? 0 : NPADS - 1); bank = nb; vw_fix = 0; bank_say(); return; }
    }
    if (p < 0) p = 0; if (p >= NPADS) p = NPADS - 1;   /* (2.5, Sven: "die Bank springt") A stays in the bank – the bank is MENU's, or a tap on its letter */
    sel = bank * NPADS + p; vw_fix = 0;
    { char m[48], t[16]; pad_name(sel, m); scat(m, "  ", sizeof m); scat(m, PAD[sel].smp >= 0 ? PAD[sel].name : "empty", sizeof m); (void)t; say(m); }
}
static void bank_say(void)                       /* (2.5) the bank changed by hand: its letter and what is in it */
{
    char m[40] = "BANK ", t[4]; char k[2] = { BANK_NAME[bank], 0 }; int n = 0;
    for (int i = 0; i < NPADS; i++) if (PAD[bank * NPADS + i].smp >= 0) n++;
    scat(m, k, sizeof m); scat(m, n ? " · " : " · EMPTY", sizeof m); if (n) { scat(m, vg_itoa(n, t), sizeof m); scat(m, n == 1 ? " SOUND" : " SOUNDS", sizeof m); }
    say(m);
}
static int knob_sel;                             /* the knob B turns (0-3) – chosen by a tap on its column */
static void encoder(int id, float d)
{
    /* (2.3, Sven 10.12.2026: "A and B are without a function almost everywhere – a waste when two is all you have")
       B turns one of the four knobs of the page: the one tapped on the display (its column is marked). Where B has a
       job of its own it keeps it: SEQ, CHOP (the cut), FX · SENDS / MIX, a dialog. */
    if (!mpc && !ov && id == VE_A && shf() && page != PG_CHOP && !(page == PG_SEQ && trk_in && !syn_on && !auto_on && trk_cur_ok() >= 0)) {   /* (CHOP: SHIFT + A is the cut's fine move) */   /* (2.7, Sven: "SHIFT + A should change the bank in the track pages too") everywhere – but a selected note's fine move */
        static float acc; acc += d; int k = (int)acc; if (!k) return; acc = 0;
        bank = (bank + (k > 0 ? 1 : NBANK - 1)) % NBANK; sel = bank * NPADS + sel % NPADS; vw_fix = 0; bank_say(); shift_used = 1; return;
    }
    if (!mpc && !ov && page == PG_CHOP) {         /* (2.7) CHOP: B = the marked knob as everywhere, A moves the chosen cut (before: B the cut, A the pads) */
        if (id == VE_B) id = VE_1 + knob_sel; else if (id == VE_A) id = VE_B;
    }
    if (!mpc && !ov && page == PG_FX && (fx_sub == FS_SENDS || fx_sub == FS_MIX)) {   /* (2.6.1, Sven: "B does not work in MIX either") B = the marked knob here too; its old job (MIX: the row, SENDS: the track) is A's */
        if (id == VE_B) id = VE_1 + knob_sel; else if (id == VE_A) id = VE_B;
    }
    if (!mpc && id == VE_A && !ov && page != PG_SEQ && page != PG_ENV && page != PG_SONG && !(page == PG_FX && fx_sub == 4)) { pad_step(d); return; }   /* (… and A the pads, wherever it had nothing to do) */
    if (!mpc && id == VE_B && !ov && page != PG_SEQ && page != PG_CHOP && !(page == PG_FX && (fx_sub == FS_SENDS || fx_sub == FS_MIX))) id = VE_1 + knob_sel;
    else if (!mpc && id >= VE_1 && id <= VE_4) knob_sel = id - VE_1;   /* (11.12.2026: without a touch display – B takes the knob turned last) */
    pad_t *P = &PAD[sel]; int s = P->smp;
    float fine = shift ? 0.1f : 1.0f;
    if (page == PG_SEQ && !ov && trk_in && syn_on) { syn_encoder(id, d); return; }
    if (page == PG_SEQ && !ov && trk_in) { trk_encoder(id, d); return; }
    if (page == PG_SEQ && !ov) {                 /* the sequencer: A pattern, B bars, 1-4 tempo swing quantise repeat */
        int dd = d > 0 ? 1 : -1; fine = 1;        /* (SHIFT shows the settings here: no fine steps) */
        if (seq_setup && id == VE_DATA) { setup_row = dd > 0 ? 1 : 0; return; }   /* SETUP: DATA = the row the knobs turn */
        if (seq_setup && setup_row == 1) {       /* the second row: SEQ · TRACK BARS · METRO · LAUNCH on the knobs (A, B, F1, F2 still do it) */
            if (id == VE_1) id = VE_A; else if (id == VE_2) id = VE_B;
            else if (id == VE_3) { metro = stepf(metro, dd, 0, 2); char m[24] = "METRONOME "; scat(m, METRO_NAME[(int)metro], sizeof m); say(m); seq_changed(); return; }
            else if (id == VE_4) { int was = launch_bar; launch_bar = (int)stepf((float)launch_bar, dd, 0, 2); if (launch_bar != was) say(LAUNCH_SAY[launch_bar]); seq_changed(); return; }
        }
        if (id != VE_DATA) seq_peek_t = ms_now | 1u;
        if (id == VE_A) pat_choose((playing && pat_next >= 0 ? pat_next : pat) + dd);
        if (id == VE_B) {                        /* the selected track's loop: 1-8 bars */
            uint8_t *B = &PAT[pat].bars[trk_sel]; *B = (uint8_t)stepf(*B, dd, 1, MAXBARS); if (step_bar >= *B) step_bar = *B - 1;
        }
        if (id == VE_1) {                        /* the tempo: whole BPM, SHIFT a tenth (a loop's 97.9 fits) */
            if (bpm_host) say("THE TEMPO COMES FROM THE HOST");
            else { bpm = stepf(bpm, shift ? (d > 0 ? 0.1f : -0.1f) : d, 40, 240); bpm = (float)(int)(bpm * 10.0f + 0.5f) / 10.0f; PAT[pat].tempo = (uint16_t)(bpm * 10.0f + 0.5f); }   /* (the playing SEQ's tempo – the draw tells the clock, 2.1) */
        }
        if (id == VE_2) { swing = stepf(swing, d * fine, 50, 75); if (groove_name(swing)) { char m[32] = "SWING "; char t[8]; scat(m, vg_itoa((int)(swing + 0.5f), t), sizeof m); scat(m, " % – ", sizeof m); scat(m, groove_name(swing), sizeof m); say(m); } }
        if (id == VE_3) quant = stepf(quant, dd, 0, 6);
        if (id == VE_4) repeat = stepf(repeat, dd, 1, 6);
        if (id == VE_DATA && step_mode) step_bar = (int)stepf((float)step_bar, dd, 0, PAT[pat].bars[trk_sel] - 1);
        else if (id == VE_DATA && seq_edit) {    /* on the SEQ field, ENTER pressed: DATA points at a SEQ – nothing changes until pressed */
            seq_pick = (int)stepf((float)seq_pick, dd, 0, NPAT - 1); return;
        } else if (id == VE_DATA) {              /* DATA: the cursor – the SEQ field at the top, then the tracks T1-T16 */
            if (seq_field) { if (dd > 0) { seq_field = 0; trk_sel = 0; } return; }
            if (trk_sel == 0 && dd < 0) { seq_field = 1; return; }
            trk_sel = (int)stepf((float)trk_sel, dd, 0, NTRK - 1); if (step_bar >= PAT[pat].bars[trk_sel]) step_bar = 0; return;
        }
        seq_changed(); return;
    }
    if (page == PG_SONG && !ov && prjpage) {        /* PROJECT: DATA / knob 1 = the slot · knob 2 = where in its name, knob 3 = the letter there */
        if (id == VE_1 || id == VE_DATA) { prj_cur = (int)stepf((float)prj_cur, d > 0 ? 1 : -1, 0, NPRJ - 1); name_at = -1; }
        if ((id == VE_2 || id == VE_3) && PV[prj_cur].used) { if (name_edit(PV[prj_cur].name, NAME_MAX, &name_at, id == VE_3, d)) set_dirty = 1; name_t = ms_now; }
        return;
    }
    if (page == PG_SONG && !ov) {
        int dd = d > 0 ? 1 : -1;
        if (id == VE_1 || id == VE_DATA) song_cur = (int)stepf((float)song_cur, dd, 0, nsong - 1);
        if (id == VE_2) SONG[song_cur].pat = (uint8_t)stepf(SONG[song_cur].pat, dd, 0, NPAT - 1);
        if (id == VE_3) SONG[song_cur].reps = (uint8_t)stepf(SONG[song_cur].reps, dd, 1, 16);
        if (id == VE_1 || id == VE_DATA) return;
        seq_changed(); return;
    }
    if (page == PG_FX && !ov && id >= VE_1 && id <= VE_4) {
        int k = id - VE_1, dd = d > 0 ? 1 : -1;
        if (perform) {                           /* (2.5) PERFORM: FILTER · CRUSH · ECHO · GATE, over everything (smp_fx.h) */
            if (k == 0) { pk_filt = stepf(pk_filt, d * 0.03f * fine, -1, 1); if (pk_filt > -0.015f && pk_filt < 0.015f) pk_filt = 0; }
            if (k == 1) pk_crush = stepf(pk_crush, d * 0.03f * fine, 0, 1);
            if (k == 2) pk_echo = stepf(pk_echo, d * 0.03f * fine, 0, 1);
            if (k == 3) pk_gate = stepf(pk_gate, d * 0.04f * fine, 0, 1);
            return;
        }
        if (fx_sub == 0 && P->smp >= 0) {
            if (k == 0) P->cut = stepf(P->cut, d * 0.02f * fine, -1, 1);
            if (k == 1) P->res = stepf(P->res, d * 0.02f * fine, 0, 1);
            if (k == 2) P->drive = stepf(P->drive, d * 0.02f * fine, 0, 1);
        } else if (fx_sub == FS_CRUSH && P->smp >= 0) {   /* the pad's crusher, an insert: the old machines' stages, and free */
            if (k == 0) { P->qual = (uint8_t)stepf(P->qual, dd, 0, QL_N - 1); char m[32] = "QUALITY "; scat(m, QL_NAME[P->qual], sizeof m); say(m); }
            if (k == 1) P->crush = stepf(P->crush, d * 0.02f * fine, 0, 1);
        } else if (fx_sub == 1 && P->smp >= 0) {
            if (k == 0) P->dsend = stepf(P->dsend, d * 0.02f * fine, 0, 1);
            if (k == 1) P->rsend = stepf(P->rsend, d * 0.02f * fine, 0, 1);
            if (k == 2) P->choke = (uint8_t)stepf(P->choke, dd, 0, 8);
        } else if (fx_sub == 4) {               /* the mixer: knob n = the frame's track n, the row B chose (REC running: into its automation) */
            int t = mix_first() + k; chan_t *C = &CH[t];
            if (ttype[t] == TT_MIDI && !TOB[t].dest) {   /* a MIDI OUT track: its channel (a SYNTH track: a channel as a sample's) */
                if (mix_row) return;
                int nv = (int)stepf((float)tslot[t], dd, 0, 15); if (nv != tslot[t]) { rel_midi_all(); tslot[t] = (uint8_t)nv; }
            }
            else if (mix_row == 0) { C->vol = stepf(C->vol, d * 0.5f * fine, -40, 6); auto_touch(t, AP_VOL); }
            else if (mix_row == 1) { C->pan = stepf(C->pan, d * 0.05f * fine, -1, 1); auto_touch(t, AP_PAN); }
            else { C->cut = stepf(C->cut, d * 0.02f * fine, -1, 1); auto_touch(t, AP_CUT); }
            seq_changed(); return;
        } else if (fx_sub == FS_SENDS) {        /* the send board: the selected track's DELAY REVERB MOD PHASER (Sven: per channel, not a frame) */
            chan_t *C = &CH[trk_sel];
            if (k == 0) { C->dsend = stepf(C->dsend, d * 0.02f * fine, 0, 1); auto_touch(trk_sel, AP_DLY); }
            if (k == 1) { C->rsend = stepf(C->rsend, d * 0.02f * fine, 0, 1); auto_touch(trk_sel, AP_REV); }
            if (k == 2) TSND[trk_sel][SND_MOD] = stepf(TSND[trk_sel][SND_MOD], d * 0.02f * fine, 0, 1);
            if (k == 3) TSND[trk_sel][SND_PHASER] = stepf(TSND[trk_sel][SND_PHASER], d * 0.02f * fine, 0, 1);
            seq_changed(); return;
        } else if (fx_sub == FS_MOD) {
            if (k == 0) FX2.mtype = stepf(FX2.mtype, dd, 0, 1);
            if (k == 1) FX2.mrate = stepf(FX2.mrate, d * 0.02f * fine, 0, 1);
            if (k == 2) FX2.mdepth = stepf(FX2.mdepth, d * 0.02f * fine, 0, 1);
            if (k == 3) FX2.mfb = stepf(FX2.mfb, d * 0.02f * fine, 0, 1);
        } else if (fx_sub == FS_PHASER) {
            if (k == 0) FX2.prate = stepf(FX2.prate, d * 0.02f * fine, 0, 1);
            if (k == 1) FX2.pdepth = stepf(FX2.pdepth, d * 0.02f * fine, 0, 1);
            if (k == 2) FX2.pfb = stepf(FX2.pfb, d * 0.02f * fine, 0, 1);
            if (k == 3) FX2.pstage = stepf(FX2.pstage, dd, 0, 2);
        } else if (fx_sub == FS_DELAY) {
            if (k == 0) MF.dtime = stepf(MF.dtime, dd, 0, 5);
            if (k == 1) MF.dfb = stepf(MF.dfb, d * 0.02f * fine, 0, 0.9f);
        } else if (fx_sub == FS_REVERB) {
            if (k == 0) MF.rsize = stepf(MF.rsize, d * 0.02f * fine, 0, 1);
            if (k == 1) MF.rdamp = stepf(MF.rdamp, d * 0.02f * fine, 0, 1);
        } else if (fx_sub == FS_MASTER) {
            if (k == 0) MF.comp = stepf(MF.comp, d * 0.02f * fine, 0, 1);
            if (k == 1) MF.tape = stepf(MF.tape, d * 0.02f * fine, 0, 1);
            if (k == 2) MF.vol = stepf(MF.vol, d * 0.5f * fine, -12, 6);
        }
        kit_changed(); return;
    }
    if (page == PG_FX && !ov && (id == VE_DATA || (fx_sub == FS_SENDS && id == VE_B)) && (fx_sub == FS_SENDS || fx_sub == FS_MIX)) { trk_sel = (int)stepf((float)trk_sel, d > 0 ? 1 : -1, 0, NTRK - 1); return; }   /* (DATA, SENDS also B: the track – MIX's frame goes with it) */
    if (page == PG_FX && !ov && fx_sub == FS_MIX && id == VE_B) { static const char *const R[3] = {"VOLUME", "PAN", "FILTER"}; mix_row = (int)stepf((float)mix_row, d > 0 ? 1 : -1, 0, 2); char m[32] = "KNOBS 1-4 = "; scat(m, R[mix_row], sizeof m); say(m); return; }
    if (page == PG_FX && !ov && id == VE_DATA) return;   /* (the pages are on K3 / TAP now) */
    if (page == PG_FX && !ov && fx_sub == 4 && id == VE_A) { CH[trk_sel].pan = stepf(CH[trk_sel].pan, d * 0.05f * fine, -1, 1); auto_touch(trk_sel, AP_PAN); seq_changed(); return; }
    if (page == PG_ENV && !ov && id == VE_A && s >= 0) { P->pan = stepf(P->pan, d * 0.05f * fine, -1, 1); kit_changed(); return; }
    if (page == PG_CHOP && !ov && id == VE_B) {   /* CHOP: B moves the chosen cut (before A / B = ATTACK / RELEASE took it, it never got here) */
        chop_move(d > 0 ? 1 : -1, shift);
        if (chop_live() && !busy()) chop_apply(); else chop_calc();
        kit_changed(); return;
    }
    if (id == VE_A && !mpc) { pad_step(d); return; }
    if (id == VE_A) { P->att = vd_clamp(time_step(P->att, d), 0, 2000); kit_changed(); return; }   /* (the MPC Sample: SHIFT + KNOB 1 / 2 stay ATTACK / RELEASE) */
    if (id == VE_B) { P->rel = vd_clamp(time_step(P->rel, d), 0, 4000); kit_changed(); return; }
    if (ov == OV_INPUT) {
        if (id == VE_1) { IN.mode = stepf(IN.mode, d > 0 ? 1 : -1, 0, IN_MODES - 1); want_in_mode++; }   /* (2.1: the control flow tells the host) */
        if (id == VE_2) IN.gain = stepf(IN.gain, d * fine, -12, 36);
        if (id == VE_3) IN.thresh = stepf(IN.thresh, d * fine, -61, -6);
        if (id == VE_4) IN.monitor = d > 0 ? 1 : 0;
        kit_changed(); return;
    }
    if (page == PG_CHOP) {
        if (id == VE_DATA) { chop_calc(); chop_cur = (int)stepf((float)chop_cur, d > 0 ? 1 : -1, 0, ncut ? ncut - 1 : 0); return; }   /* DATA: the cut */
        if (id == VE_1) { chop_mode = stepf(chop_mode, d > 0 ? 1 : -1, 0, CH_N - 1); chop_auto(); }
        if (id == VE_2) { chop_n = stepf(chop_n, d > 0 ? 1 : -1, 2, NPADS); chop_auto(); }
        if (id == VE_3) { chop_sens = stepf(chop_sens, d * 2 * fine, 0, 100); chop_auto(); }
        if (id == VE_4) { chop_zoom = (int)stepf((float)chop_zoom, d > 0 ? 1 : -1, 0, 10); return; }   /* ZOOM: around the chosen cut */
        if (chop_live() && !busy()) chop_apply(); else chop_calc();
        kit_changed(); return;
    }
    if (s < 0) return;
    if (page == PG_SAMPLE) {
        uint32_t v0, v1; view_of(s, &v0, &v1);
        float per = (float)(v1 - v0) / 230.0f * fine; if (per < 1) per = 1;
        int64_t delta = (int64_t)(d * per);
        if (!delta) delta = d > 0 ? 1 : -1;
        if (id == VE_1) { int64_t v = (int64_t)P->start + delta; if (v < 0) v = 0; if (v > (int64_t)P->end - 32) v = (int64_t)P->end - 32; if (v < 0) v = 0; P->start = (uint32_t)v; zoom_end = 0; vw_fix = 0; }
        if (id == VE_2) { int64_t v = (int64_t)P->end + delta; if (v > SM[s].frames) v = SM[s].frames; if (v < (int64_t)P->start + 32) v = P->start + 32; P->end = (uint32_t)v; zoom_end = 1; vw_fix = 0; }
        if (id == VE_3) { P->pitch = stepf(P->pitch, d > 0 ? 1 : -1, -24, 24); say_loop(P); }
        if (id == VE_4) {                        /* FINE: a cent a step, SHIFT a tenth */
            P->fine = stepf(P->fine, d * fine, -50, 50); P->fine = (float)(int)(P->fine * 10.0f + (P->fine < 0 ? -0.5f : 0.5f)) / 10.0f;
            say_loop(P);
        }
        if (id == VE_DATA) zoom_lv = (int)stepf((float)zoom_lv, d > 0 ? 1 : -1, 0, 12);
    } else if (page == PG_ENV) {
        if (id == VE_1) P->att = vd_clamp(time_step(P->att, d), 0, 2000);
        if (id == VE_2) P->rel = vd_clamp(time_step(P->rel, d), 0, 4000);
        if (id == VE_3) P->gain = stepf(P->gain, d * 0.5f * fine, -24, 12);
        if (id == VE_4) { P->choke = (uint8_t)stepf(P->choke, d > 0 ? 1 : -1, 0, 8); kit_changed(); return; }   /* MUTE GROUP */
    }
    kit_changed();
}

/* ---------------------------------------------------------------- pads and keys ------------------------------- */
static void pad_clear(int p)
{
    if (busy()) { say("WAIT – BUSY"); return; }
    if (PAD[p].smp < 0) return;
    voices_forget(PAD[p].smp);
    pad_set_sample(p, -1); pad_defaults(&PAD[p]);
    say("PAD CLEARED"); kit_changed();
}
/* CHOP: pad n (or the key for it) plays the selected pad's sample from cut n to the next – chopped or not, the selected
 * pad stays (SHIFT + pad: choose another pad to chop) */
static int16_t chop_heard[NPADS];                /* 1 + the pad whose sample a pad is playing from a cut · 0 none */
static int chop_hear(int i, float vel)           /* 1 = taken */
{
    chop_calc(); if (ncut <= 0) return 0;
    if (i >= ncut) { char m[32] = "ONLY ", t[8]; scat(m, vg_itoa(ncut, t), sizeof m); scat(m, " CUTS", sizeof m); say(m); return 1; }
    chop_cur = i;
    voice_t *V = voice_start(sel, vel, 0, 0);
    if (V) { V->ra = cut[i]; V->rb = cut[i + 1]; V->pos = V->dir < 0 ? (double)V->rb - 1 : (double)V->ra; chop_heard[i] = (int16_t)(sel + 1); }
    return 1;
}
static int k5_in, k5_used; static uint32_t k5_t;   /* K5: tapped = SEQ's next page, held with pads = note repeat */
static int copy_from = -1; static uint32_t copy_t;   /* LOAD · COPY THIS PAD: the next pad hit gets it (20 s: time for a bank change) */
static int copying(void) { return copy_from >= 0 && ms_now - copy_t < 20000u && PAD[copy_from].smp >= 0; }
static uint8_t lev_key[128]; static uint8_t lev_note[NPADS];                  /* (2.7) 16 LEVELS: the note a held pad started (1 + it) */
static void pad_down(int p, float vel)          /* p: the slot (bank * 16 + pad) */
{
    if (copying()) {
        char m[40], t[8];
        if (p == copy_from) { copy_from = -1; say("COPY CANCELLED"); return; }
        if (PAD[p].smp >= 0) { scopy(m, "AGAIN = REPLACE ", sizeof m); pad_name(p, t); scat(m, t, sizeof m); if (!sure(SURE_PAD + p, m)) { copy_t = ms_now; return; } }
        if (busy()) { say("WAIT – BUSY"); return; }
        if (PAD[p].smp >= 0 && PAD[p].smp != PAD[copy_from].smp) voices_forget(PAD[p].smp);
        pad_set_sample(p, -1); PAD[p] = PAD[copy_from];   /* (the same sample, its START / END and settings) */
        scopy(m, "COPIED TO ", sizeof m); pad_name(p, t); scat(m, t, sizeof m); say(m);
        copy_from = -1; sel = p; bank = p / NPADS; kit_changed();
        return;
    }
    if (page == PG_FX && !ov && !perform && (fx_sub == FS_MIX || fx_sub == FS_SENDS)) {   /* the boards: pad n = track n (as on the channel strips of a desk) */
        trk_sel = p % NPADS; char m[24] = "T", t[4]; scat(m, vg_itoa(trk_sel + 1, t), sizeof m); say(m); return;
    }
    if (stop_held) {                             /* STOP + pad, twice: the pad empty */
        char m[40] = "AGAIN = CLEAR PAD ", t[8]; pad_name(p, t); scat(m, t, sizeof m);
        if (PAD[p].smp >= 0 && sure(SURE_PAD + p, m)) pad_clear(p);
        return;
    }
    if (rec_btn && rec_samples()) {              /* SAMPLE: REC + pad – that pad records while it is held */
        if (rs != RS_OFF) rec_cancel();
        rec_start(p); rec_by_pad = 1; rec_btn_stopped = 1;
        return;
    }
    if (page == PG_SEQ && !ov && erase_held) { pat_erase_slot(p); char m[32] = "ERASED "; char t[8]; pad_name(p, t); scat(m, t, sizeof m); scat(m, " FROM T", sizeof m); scat(m, vg_itoa(trk_sel + 1, t), sizeof m); say(m); return; }
    if (page == PG_SEQ && !ov && seqs_mode) {     /* SEQS: pad n = SEQ n – at once (MPC) or on the next bar (BAR) */
        int n = p % NPADS; char m[32] = "SEQ ", t[4]; scat(m, vg_itoa(n + 1, t), sizeof m);
        pat_choose(n); if (playing && pat_next == n) scat(m, " – NEXT BAR", sizeof m);
        say(m); return;
    }
    if (page == PG_SONG && !ov && prjpage) {      /* PROJECT: pad n = project n (playing: when the SEQ's pass ends) */
        int n = p % NPADS; if (n < NPRJ) { prj_cur = n; prj_go(n); }
        return;
    }
    if (page == PG_SONG && !ov) {                 /* SONG: pad n = the chosen step plays SEQ n */
        SONG[song_cur].pat = (uint8_t)(p % NPADS); seq_changed();
        char m[32] = "STEP ", t[4]; scat(m, vg_itoa(song_cur + 1, t), sizeof m); scat(m, " = SEQ ", sizeof m); scat(m, vg_itoa(p % NPADS + 1, t), sizeof m); say(m);
        return;
    }
    if (shift && (trk_pads() || (page == PG_SEQ && !ov && !trk_in && !step_mode && !seqs_mode && !erase_held && !seq_pads))) {   /* TRACKS: SHIFT + pad n = track n selected, nothing switched (Sven; a SAMPLE track's STOP: MIX F1) */
        trk_sel = p % NPADS; seq_field = 0; if (step_bar >= PAT[pat].bars[trk_sel]) step_bar = 0;
        char m[8] = "T", t[4]; scat(m, vg_itoa(trk_sel + 1, t), sizeof m); say(m); return;
    }
    if (trk_levels() && !shift) {                /* (2.7) a 16 LEVELS track, on its page: pad 1 = the sound as sampled, each pad a semitone up – recorded as notes */
        int k = p % NPADS; sel = tslot[trk_sel]; lev_note[k] = (uint8_t)(60 + k + 1); key_hit(60 + k, vel); return;
    }
    if (trk_pads()) {                             /* TRACKS (JJOS), or playing: pad n = track n – a SEQ track on / off (stopped: its SEQ is quiet, by hand it plays), a SAMPLE track plays */
        int t = p % NPADS; trk_sel = t;
        if (ttype[t] == TT_SAMPLE) { trk_trigger(t, vel); return; }
        mute_toggle((uint16_t)(1u << t));
        return;
    }
    if (page == PG_CHOP && !ov && !shift && chop_hear(p % NPADS, vel)) return;
    if (page == PG_SEQ && !ov && step_mode && !shift) {
        if (trk_in && step_find(p % NPADS, sel) >= 0) { step_hold(p % NPADS, 1); return; }   /* (the track page: a set step is held – edited or, let go, cleared) */
        step_toggle(p % NPADS, full_level ? 1 : vel); return;
    }
    sel = p;
    if (!shift) hit(p, vel);
}
static void pad_up(int p)
{
    if (lev_note[p % NPADS]) { int n = lev_note[p % NPADS] - 1; lev_note[p % NPADS] = 0; sel = tslot[trk_sel]; key_unhit(n); return; }
    if (step_held >> (p % NPADS) & 1u) { step_hold(p % NPADS, 0); return; }
    if (chop_heard[p % NPADS]) { voice_release(chop_heard[p % NPADS] - 1, 0, 0); chop_heard[p % NPADS] = 0; return; }
    if (trk_pads()) { int t = p % NPADS; if (ttype[t] == TT_SAMPLE) voice_release(tslot[t], 0, 0); if (held[p]) unhit(p); return; }
    if (rec_by_pad && rs != RS_OFF && p == rec_pad) { rec_stop(); rec_by_pad = 0; return; }
    if (held[p] || PAD[p].smp >= 0) unhit(p);
}
static void phys_pad(int i, int down, float vel)
{
    if (i < 0 || i >= NPADS) return;              /* (a host may send anything: never past the pads) */
    if (repeat_held && down) k5_used = 1;
    if (perform && i >= 8) { perf_press(i - 8, down); return; }   /* PERFORM: the lower two rows are effects */
    if (down) { int was = shift; if (tapped()) shift = 1; pad_down(bank * NPADS + i, vel); shift = was; }   /* (SHIFT tapped just before: as if held) */
    else pad_up(bank * NPADS + i);
}
/* the keys (the VIBE's and a keyboard's – MIDI on any channel but 10): KEYS PAD (F6, the default) – a key per pad of the
 * bank, as it is (C3 = pad 1, C#3 = pad 2 … every 16 semitones again), on CHOP a key per cut, heard from it to the next
 * (the selected pad stays) · KEYS MEL – the selected pad in tune (C4 = as it was sampled: lower is slower) */
static int keys_mel;
static int8_t key_on[128];                       /* the pad a key started (1 + it) · 0 nothing */
static int keys_pad(int note, int down, float vel)   /* 1 = taken (KEYS PAD): as the pad (CHOP: its cut) */
{
    if (keys_mel || note < 0 || note > 127) return 0;
    if (!down) { if (key_on[note]) phys_pad(key_on[note] - 1, 0, 0); key_on[note] = 0; return 1; }
    int i = ((note - 48) % NPADS + NPADS) % NPADS;
    key_on[note] = (int8_t)(i + 1); phys_pad(i, 1, vel);
    return 1;
}

static void rec_button(int down)
{
    if (down && shift) { if (rs != RS_OFF) rec_stop(); else { song_by_page(); resample_start(0); } rec_btn_stopped = 1; return; }   /* SHIFT + REC: RESAMPLE */
    int beat = !rec_samples();                   /* only SAMPLE (and INPUT) sample – everywhere else REC records the beat */
    if (down) {
        rec_btn = 1; rec_btn_t = ms_now; rec_btn_stopped = 0;
        if (rs != RS_OFF) { rec_stop(); rec_by_pad = 0; rec_btn_stopped = 1; return; }
        rec_by_pad = 0;
        if (beat) return;                        /* (decided when let go: REC + pad still samples onto that pad) */
        if (PAD[sel].smp >= 0) {                 /* a pad with a sound: only on purpose */
            char m[40] = "REC AGAIN = REPLACE ", t[8]; pad_name(sel, t); scat(m, t, sizeof m);
            if (!sure(SURE_PAD + sel, m)) { rec_btn_stopped = 1; return; }
        }
        rec_start(sel);
        return;
    }
    rec_btn = 0;
    if (rec_btn_stopped || rec_by_pad) return;
    if (beat) {                                  /* REC tapped on SEQ / SONG: the beat records (or stops recording) */
        song_by_page();
        if (!playing) { if (!seq_start(1)) say("RECORDING INTO THE TRACK"); }
        else { recording ^= 1; if (recording) undo_keep(); say(recording ? "RECORDING ON" : "RECORDING OFF"); }
        return;
    }
    if (rs != RS_OFF && !rsrc && ms_now - rec_btn_t > 500u) rec_stop();   /* held: done when let go · tapped: on until REC / STOP */
}
static void play_button(void)
{
    song_by_page();
    if (rec_btn || shift) {                      /* REC + PLAY / SHIFT + PLAY: record into the pattern */
        if (rec_btn && rs != RS_OFF && !rsrc) rec_cancel();   /* (REC began a sample a moment ago: that was meant for the beat) */
        rec_btn_stopped = 1;
        if (!playing) { if (!seq_start(1)) say("RECORDING THE BEAT"); }
        else { recording ^= 1; if (recording) undo_keep(); say(recording ? "RECORDING ON" : "RECORDING OFF"); }
        return;
    }
    if (playing) seq_stop(); else seq_start(0);
}
static void stop_button(void)
{
    voices_stop();
    if (rs != RS_OFF) rec_stop();
    if (playing || cnt_on) seq_stop(); else if (ms_now - (uint32_t)stop_t < 450u) { pos = 0; pat_base = 0; pat_next = -1; song_at = 0; song_rep = 0; }
    stop_t = (int)ms_now;
}

/* ---------------------------------------------------------------- the browser's keys ------------------------- */
static void load_enter(void)
{
    if (b_sel >= nent) return;
    entry_t *E = &ENT[b_sel];
    if (!__builtin_strcmp(E->name, "..")) { b_up(); return; }
    char p[VIBE_MEDIA_PATH]; scopy(p, b_cur, sizeof p);
    if (p[0]) scat(p, "/", sizeof p);
    scat(p, E->name, sizeof p);
    if (E->dir) { b_open_dir(p); return; }
    if (b_proj) {                                /* PROJECT · LOAD: a project into the chosen slot, or a set */
        if (pf_kit) {                            /* KIT ONLY: its pads into the chosen project (it may play: its SEQs go on) */
            if (!has_ext(p, ".zvp")) { say("KIT ONLY: CHOOSE A PROJECT (.ZVP)"); return; }
            if (!PV[prj_cur].used) { say("KIT ONLY: CHOOSE A SLOT WITH A PROJECT"); return; }
            if (!sure(SURE_PRJ, "ENTER AGAIN = ITS PADS REPLACE THIS PROJECT'S PADS")) return;
            pf_target = prj_cur; pf_load(p); prj_browse = 0; return;
        }
        if (has_ext(p, ".zvp") && prj_cur == prj && playing) { say("THIS ONE PLAYS – CHOOSE ANOTHER SLOT, OR STOP"); return; }
        if (has_ext(p, ".zvs") && playing) { say("STOP FIRST – A SET REPLACES ALL PROJECTS"); return; }
        if (has_ext(p, ".zvp") && PV[prj_cur].used && !sure(SURE_PRJ, "ENTER AGAIN = REPLACE THE PROJECT IN THIS SLOT")) return;
        if (has_ext(p, ".zvs") && !sure(SURE_PRJ, "ENTER AGAIN = THIS SET REPLACES ALL PROJECTS")) return;
        pf_target = prj_cur; pf_load(p); prj_browse = 0; return;
    }
    if (busy()) { say("WAIT – BUSY"); return; }
    ld_start(sel, p, 0);
}


/* ---------------------------------------------------------------- VIEWS ----------------------------------------- */
/* Sven, 30.10.2026: everything on the six K keys, each with its pages, as on OberVave – the same K key again (the
 * MPK: TAP TEMPO) = its next page, the pages as chips in the header. No overlays, no SHIFT layers to know.
 *   K1 SAMPLE  EDIT · LOAD · RECORD · PAD (mode, reverse, keys, level, save, copy, empty)
 *   K2 SOUND   ENV · FILTER · CRUSH · SEND (the pad's)        K3 FX  PERFORM · DELAY · REVERB · MOD · PHASER · MASTER        K4 CHOP (again: chop)
 *   K5 SEQ     TRACKS · TRACK · MIX · SENDS (the boards) · SYNTH (a SYNTH track) · AUTO · SETUP        K6 SONG · PROJECT (2.0: the projects in memory)
 * The state stays where it was (page, ov, fx_sub, trk_in …): a view is read from it and set into it. */
enum { V_EDIT, V_LOAD, V_REC, V_PAD, V_ENV, V_FILTER, V_CRUSH, V_SEND, V_PERFORM, V_DELAY, V_REVERB, V_MOD, V_PHASER, V_MASTER, V_CHOP,   /* (2.5: PERFORM first in FX) */
       V_TRACKS, V_PADS, V_TRACK, V_SYNTH, V_AUTO, V_MIX, V_SENDS, V_SONG, V_PROJECT, V_SETUP, V_N };   /* (2.5, Sven: SETUP – tempo, swing, metronome, launch – with SONG and PROJECT) */
static const char *const V_NAME[V_N] = {"EDIT", "LOAD", "RECORD", "PAD", "ENV", "FILTER", "CRUSH", "SEND", "PERFORM", "DELAY", "REVERB", "MOD", "PHASER", "MASTER",
       "CHOP", "TRACKS", "PADS", "TRACK", "SYNTH", "AUTO", "MIX", "SENDS", "SONG", "PROJECT", "SETUP"};
static const uint8_t V_AREA[V_N] = {0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5};
static int view_shown(int v) { return v != V_SYNTH || trk_synth(trk_sel); }   /* (SYNTH: only for a SYNTH track) */
static const uint8_t AREA_FIRST[PG_N + 1] = {V_EDIT, V_ENV, V_PERFORM, V_CHOP, V_TRACKS, V_SONG, V_N};
static int area_last[PG_N] = {V_EDIT, V_ENV, V_PERFORM, V_CHOP, V_TRACKS, V_SONG};   /* each area comes back where it was left */
static int view_now(void)
{
    switch (page) {
    case PG_SAMPLE: return ov == OV_LOAD ? V_LOAD : ov == OV_INPUT ? V_REC : padmenu ? V_PAD : V_EDIT;
    case PG_ENV: return V_ENV;
    case PG_FX: {
        static const uint8_t FV[] = {V_FILTER, V_SEND, V_DELAY, V_MASTER, V_MIX, V_CRUSH, V_MOD, V_PHASER, V_SENDS, V_REVERB};
        return perform ? V_PERFORM : FV[fx_sub >= 0 && fx_sub <= FS_REVERB ? fx_sub : FS_MIX]; }
    case PG_CHOP: return V_CHOP;
    case PG_SEQ: return seq_pads ? V_PADS : seq_setup ? V_SETUP : trk_in && auto_on ? V_AUTO : trk_in && syn_on ? V_SYNTH : trk_in ? V_TRACK : V_TRACKS;
    default: return prjpage ? V_PROJECT : V_SONG;
    }
}
static int area_now(void) { return V_AREA[view_now()]; }
static void view_go(int v)
{
    int was = view_now();
    if (was == V_PERFORM && v != V_PERFORM) { for (int i = 0; i < PF_N; i++) if (pf_held[i]) perf_press(i, 0); perform = 0; }
    ov = OV_NONE; padmenu = 0; seq_setup = 0; seq_pads = 0; seq_edit = 0; shift_tap = 0; prjpage = 0; prj_browse = 0; syn_on = 0; ss_on = 0;
    if (trk_in && v != V_TRACK && v != V_AUTO && v != V_SYNTH) { trk_enter(0); toast = 0; }   /* (its "THE 16 TRACKS" would name the wrong page) */
    switch (v) {
    case V_EDIT: page = PG_SAMPLE; break;
    case V_LOAD: page = PG_SAMPLE; ov = OV_LOAD; if (b_proj) { b_proj = 0; b_cur[0] = 0; nent = 0; } if (!nent || !b_cur[0]) b_refresh(); break;
    case V_REC: page = PG_SAMPLE; ov = OV_INPUT; input_ask(); break;
    case V_PAD: page = PG_SAMPLE; padmenu = 1; break;
    case V_ENV: page = PG_ENV; break;
    case V_FILTER: page = PG_FX; fx_sub = FS_FILTER; break;
    case V_SEND: page = PG_FX; fx_sub = FS_SEND; break;
    case V_DELAY: page = PG_FX; fx_sub = FS_DELAY; break;
    case V_REVERB: page = PG_FX; fx_sub = FS_REVERB; break;
    case V_CRUSH: page = PG_FX; fx_sub = FS_CRUSH; break;
    case V_MOD: page = PG_FX; fx_sub = FS_MOD; break;
    case V_PHASER: page = PG_FX; fx_sub = FS_PHASER; break;
    case V_MASTER: page = PG_FX; fx_sub = FS_MASTER; break;
    case V_MIX: page = PG_FX; fx_sub = FS_MIX; break;
    case V_SENDS: page = PG_FX; fx_sub = FS_SENDS; break;
    case V_PERFORM: page = PG_FX; perform = 1; break;
    case V_CHOP: page = PG_CHOP; chop_calc(); break;
    case V_TRACKS: page = PG_SEQ; break;
    case V_PADS: page = PG_SEQ; seq_pads = 1; break;
    case V_TRACK: page = PG_SEQ; if (!trk_in) trk_enter(1); else if (auto_on) auto_enter(0); break;
    case V_SYNTH: page = PG_SEQ; if (!trk_in) trk_enter(1); else if (auto_on) auto_enter(0); syn_on = 1; { int ids[4]; char m[48] = "SYNTH · "; scat(m, ob_page(syn_pg, ids), sizeof m); scat(m, " – DATA = THE PAGE", sizeof m); say(m); } break;
    case V_AUTO: page = PG_SEQ; if (!trk_in) trk_enter(1); auto_enter(1); break;
    case V_SETUP: page = PG_SEQ; seq_setup = 1; break;
    case V_PROJECT: page = PG_SONG; prjpage = 1; prj_cur = prj_next >= 0 ? prj_next : prj; break;
    default: page = PG_SONG; break;
    }
    area_last[V_AREA[v]] = v;
    if (v == V_PERFORM) say("PERFORM – PADS 9-16 = FX · 4 KNOBS = FX");
}
static void view_next(void)                      /* the same K key again / TAP: the area's next page */
{
    int v = view_now(), a = V_AREA[v], n = v;
    do { n++; if (n >= AREA_FIRST[a + 1]) n = AREA_FIRST[a]; } while (!view_shown(n) && n != v);
    if (n != v) view_go(n);
}
static void area_go(int a) { view_go(area_last[a]); }

/* SAMPLE · PAD: what is done to the selected pad, as a list (DATA + ENTER – nothing to know by heart) */
enum { PM_MODE, PM_DIR, PM_KEYS, PM_LEVEL, PM_SAVE, PM_SAVE_ALL, PM_COPY, PM_EMPTY, PM_N };
static void pm_value(int i, char *b, int n)
{
    const pad_t *P = &PAD[sel];
    static const char *const NAME[PM_N] = {"MODE", "DIRECTION", "KEYS", "LEVEL", "SAVE THIS PAD", "SAVE ALL NEW", "COPY TO ANOTHER PAD", "EMPTY THIS PAD"};
    scopy(b, NAME[i], n);
    const char *v = i == PM_MODE ? MODE_NAME[P->mode] : i == PM_DIR ? (P->rev ? "REVERSE" : "FORWARD") : i == PM_KEYS ? (keys_mel ? "MELODIC" : "ONE PER PAD")
                  : i == PM_LEVEL ? (full_level ? "FULL" : "NORMAL") : i == PM_SAVE ? (P->smp >= 0 && P->dirty ? "NOT SAVED YET" : "") : 0;
    if (v && v[0]) { scat(b, "\t", n); scat(b, v, n); }
}
static void pm_enter(void)
{
    pad_t *P = &PAD[sel]; char m[40], t[8];
    switch (pm_sel) {
    case PM_MODE: if (P->smp >= 0) { P->mode = (uint8_t)((P->mode + 1) % MODE_N); say(MODE_NAME[P->mode]); kit_changed(); } break;
    case PM_DIR: if (P->smp >= 0) { P->rev ^= 1; say(P->rev ? "REVERSE" : "FORWARD"); kit_changed(); } break;
    case PM_KEYS: keys_mel ^= 1; say(keys_mel ? "KEYS MELODIC – THE PAD IN TUNE (C4 = AS SAMPLED)" : "KEYS = THE PADS (C3 = PAD 1, C#3 = PAD 2 …)"); break;
    case PM_LEVEL: full_level ^= 1; say(full_level ? "FULL LEVEL ON" : "FULL LEVEL OFF"); kit_changed(); break;
    case PM_SAVE: if (P->smp >= 0) { sv_queue(P->smp); say("SAVING ..."); } else say("EMPTY PAD"); break;
    case PM_SAVE_ALL: { int n = 0; for (int i = 0; i < NSLOT; i++) if (PAD[i].smp >= 0 && PAD[i].dirty) { sv_queue(PAD[i].smp); n++; } say(n ? "SAVING ALL NEW" : "NOTHING NEW TO SAVE"); } break;
    case PM_COPY: if (P->smp < 0) { say("EMPTY PAD"); break; } copy_from = sel; copy_t = ms_now; say("HIT THE PAD TO COPY TO"); break;
    case PM_EMPTY:
        if (P->smp < 0) { say("EMPTY ALREADY"); break; }
        if (busy()) { say("WAIT – BUSY"); break; }
        scopy(m, "ENTER AGAIN = EMPTY PAD ", sizeof m); pad_name(sel, t); scat(m, t, sizeof m);
        if (sure(SURE_PAD + sel, m)) { pad_clear(sel); scopy(m, "PAD ", sizeof m); scat(m, t, sizeof m); scat(m, " EMPTY", sizeof m); say(m); }
        break;
    }
}

static int shf(void) { return shift || (shift_tap && ms_now - shift_tap < 1500u); }   /* the F keys' SHIFT layer: SHIFT held, or tapped just before (a controller reaches F1-F6 only through SHIFT + DATA, which lets SHIFT go) */
/* (2.5, Sven 11.12.2026: "kannst du aus den Samples Programme bauen? auf die 16 Pads legen?") LOAD · F6 FILL BANK: the
   folder's first 16 sounds, in the list's order, onto the 16 pads of the bank – a folder is a kit. A name's leading
   number ("01 Kick") only orders the files, the pad is called without it. They come one after the other (lq). */
static void kit_folder(void)
{
    if (b_proj || !b_cur[0] || b_want) { say(b_want ? "WAIT – READING THE FOLDER" : "FILL BANK: OPEN A FOLDER WITH SOUNDS FIRST"); return; }
    if (busy() || nlq) { say("WAIT – BUSY"); return; }
    int have = 0; for (int i = 0; i < nent; i++) if (!ENT[i].dir) have++;
    if (!have) { say("NO SOUNDS IN THIS FOLDER"); return; }
    { char m[56] = "F6 AGAIN = THIS FOLDER REPLACES BANK ", t[2] = { BANK_NAME[bank], 0 }; scat(m, t, sizeof m); if (!sure(SURE_KIT, m)) return; }
    int n = 0, own = !__builtin_strcmp(b_cur, "@own");
    for (int i = 0; i <= nent && n < NPADS; i++) {
        int t = bank * NPADS + n; pad_t *P = &PAD[t];
        if (i < nent && ENT[i].dir) continue;
        if (P->smp >= 0) { voices_forget(P->smp); pad_set_sample(t, -1); }
        pad_defaults(P);
        if (i >= nent) { n++; i--; continue; }  /* (fewer than 16: the rest of the bank is empty) */
        if (own) scopy(P->path, OWN, sizeof P->path); else { scopy(P->path, b_cur, sizeof P->path); scat(P->path, "/", sizeof P->path); }
        scat(P->path, ENT[i].name, sizeof P->path);
        const char *nm = ENT[i].name; int d = 0; while (nm[d] >= '0' && nm[d] <= '9') d++;
        if (d && d <= 3 && (nm[d] == ' ' || nm[d] == '-' || nm[d] == '_') && nm[d + 1]) nm += d + 1;
        name_from_path(nm, P->name, sizeof P->name);
        lq[nlq++] = prj * NSLOT + t; n++;
    }
    kit_changed(); sel = bank * NPADS; ov = OV_NONE;
    { char m[40] = "LOADING ", t[4]; scat(m, vg_itoa(have > NPADS ? NPADS : have, t), sizeof m); scat(m, " SOUNDS ONTO THE BANK", sizeof m); say(m); }
}
static void fkey(int k)                          /* F1-F6: what they are on this page */
{
    if (ov == OV_LOAD && k == 5 && !shf()) { shift_tap = 0; kit_folder(); return; }
    int sl = shf(); shift_tap = 0;               /* (a tapped SHIFT counts for one F key) */
    pad_t *P = &PAD[sel];
    if (!ov && (page == PG_FX || page == PG_ENV) && !(page == PG_FX && fx_sub == FS_MIX) && !(page == PG_FX && fx_sub == FS_SENDS)) return;   /* (SOUND, FX: their pages are K2 / K3 again, or TAP) */
    if (!ov && page == PG_FX) {                  /* MIX, SENDS (the boards): STOP · SOLO the selected track */
        if (k == 0) { mute_toggle((uint16_t)(1u << trk_sel)); char m[32] = "T", t[4]; scat(m, vg_itoa(trk_sel + 1, t), sizeof m); scat(m, (mute_m ^ mute_want) >> trk_sel & 1u ? " STOPPED" : " PLAYS", sizeof m); say(m); }
        if (k == 1) trk_solo();
        return;
    }
    if (!ov && page == PG_SEQ && seq_setup) {    /* SEQ · SETUP: METRO · LAUNCH · TYPE · CLEAR ALL · COPY · GROOVE */
        switch (k) {
        case 0: metro = (float)(((int)metro + 1) % 3); { char m[24] = "METRONOME "; scat(m, METRO_NAME[(int)metro], sizeof m); say(m); } seq_changed(); return;
        case 1: launch_bar = (launch_bar + 1) % 3; say(LAUNCH_SAY[launch_bar]); seq_changed(); return;
        case 2: trk_type_toggle(); return;       /* TYPE: the selected track SEQ <-> SAMPLE (the selected pad's sound) */
        case 3: if (sure(SURE_CLEAR, "F4 AGAIN = CLEAR THE WHOLE SEQ")) { pat_clear(); say("SEQ CLEARED"); } return;
        case 4: pat_copy(); return;
        case 5: {                                /* GROOVE: the next swing preset */
            int g = 0; for (int i = 0; i < GROOVE_N; i++) if (swing >= GROOVE_PCT[i] - 0.5f) g = i;
            g = (g + 1) % GROOVE_N; swing = GROOVE_PCT[g];
            char m[32] = "SWING ", t[8]; scat(m, vg_itoa((int)(swing + 0.5f), t), sizeof m); scat(m, " % – ", sizeof m); scat(m, GROOVE_NAME[g], sizeof m); say(m); seq_changed();
        } return;
        }
        return;
    }
    if (!ov && page == PG_SEQ && trk_in && auto_on) {   /* the track page's AUTO: ADD · DELETE · UNDO · CLEAR · DONE · SMOOTH */
        switch (k) {
        case 0: auto_add(); return;
        case 1: auto_del(); return;
        case 2: pat_undo(); auto_ok(); return;
        case 3: { char m[48] = "F4 AGAIN = CLEAR ALL OF "; scat(m, AP_NAME[auto_prm], sizeof m); if (sure(SURE_AUTO, m)) auto_clear(); } return;
        case 4: auto_enter(0); return;
        case 5: auto_smooth(); return;
        }
        return;
    }
    if (!ov && page == PG_SEQ && trk_in && syn_on) {   /* the SYNTH view: STEP · SOLO · UNDO · CLR TRK · TYPE · RELOAD (the program as it is) */
        switch (k) {
        case 0: step_mode ^= 1; step_held = 0; say(step_mode ? "STEP – TAP A STEP: ON / OFF" : "LIVE – THE PADS AND KEYS PLAY"); return;
        case 1: trk_solo(); return;
        case 2: pat_undo(); return;
        case 3: if (ss_on) ss_save(); else ss_open(); return;   /* (CLR TRK: on the TRACK page) */
        case 4: ss_on = 0; trk_type_toggle(); if (!trk_synth(trk_sel)) view_go(V_TRACK); return;
        case 5: syn_reload(); return;
        }
        return;
    }
    if (!ov && page == PG_SEQ && trk_in && !step_mode && trk_cur_ok() >= 0) {   /* the track page, notes selected: SELECT · QUANT · UNDO · COPY · DONE · DELETE */
        switch (k) {
        case 0: trk_scope_next(); return;
        case 1: trk_quantise(); return;
        case 2: pat_undo(); sel_off(); return;
        case 3: trk_copy(); return;
        case 4: sel_off(); say("SELECTION OFF"); return;
        case 5: trk_note_del(); return;
        }
        return;
    }
    if (!ov && page == PG_SEQ && trk_in) {       /* the track page: STEP · SOLO · UNDO · CLEAR · TYPE · QUANT ALL (AUTO: K5 / TAP) */
        switch (k) {
        case 0: step_mode ^= 1; sel_off(); step_held = 0; say(step_mode ? "STEP – TAP A STEP: ON / OFF · HOLD IT + A KNOB: EDIT IT" : "LIVE – THE PADS PLAY"); return;
        case 1: trk_solo(); return;
        case 2: pat_undo(); sel_off(); return;
        case 3: { char m[40] = "TRACK ", t[4]; scat(m, vg_itoa(trk_sel + 1, t), sizeof m); scat(m, " CLEARED (UNDO: F3)", sizeof m); trk_clear(); trk_cur = -1; say(m); } return;
        case 4: trk_type_toggle(); return;       /* TYPE here too (SEQ · SETUP F3): SEQ · SAMPLE · MIDI · SYNTH */
        case 5: trk_quant_all(); return;
        }
        return;
    }
    if (!ov && page == PG_SEQ) {
        switch (k) {
        case 0: step_mode ^= 1; mute_mode = 0; seqs_mode = 0; say(step_mode ? "STEP – THE PADS ARE THE STEPS" : "LIVE"); return;
        case 1: mute_mode ^= 1; step_mode = 0; seqs_mode = 0; say(mute_mode ? "TRACKS – PAD = TRACK: STOP / SAMPLE PLAYS" : "TRACKS OFF – THE PADS PLAY"); return;
        case 2: pat_undo(); return;
        case 3: { char m[40] = "TRACK ", t[4]; scat(m, vg_itoa(trk_sel + 1, t), sizeof m); scat(m, " CLEARED (UNDO: F3)", sizeof m); trk_clear(); say(m); } return;
        case 4: seqs_mode ^= 1; step_mode = 0; mute_mode = 0; say(seqs_mode ? "SEQS – PAD 1-16 STARTS SEQ 1-16" : "SEQS OFF – THE PADS PLAY"); return;
        }
        return;
    }
    if (!ov && page == PG_SONG && prjpage && prj_browse) {   /* the project browser: F5 closes it · F6 KIT ONLY */
        if (k == 4) prj_browse = 0;
        if (k == 5) { pf_kit ^= 1; say(pf_kit ? "KIT ONLY – ENTER: ONLY ITS PADS" : "THE WHOLE PROJECT"); }
        return;
    }
    if (!ov && page == PG_SONG && prjpage) {
        switch (k) {
        case 0: if (PV[prj_cur].used) say("THIS SLOT HAS A PROJECT – CHOOSE AN EMPTY ONE"); else { prj_new(prj_cur); say("NEW PROJECT – ENTER OR ITS PAD = PLAY IT"); } return;
        case 1: if (PV[prj_cur].used) say("CHOOSE AN EMPTY SLOT TO COPY INTO"); else { prj_copy(prj, prj_cur); say("COPIED – THE SAMPLES ARE SHARED"); } return;
        case 2:
            if (!PV[prj_cur].used) return;
            if (prj_cur == prj) { say("THIS ONE PLAYS – SWITCH TO ANOTHER FIRST"); return; }
            if (sure(SURE_PRJ, "F3 AGAIN = CLEAR THIS PROJECT")) { prj_clear(prj_cur); say("PROJECT CLEARED"); }
            return;
        case 3: if (!PV[prj_cur].used) say("EMPTY SLOT"); else pf_save(prj_cur, 0); return;
        case 4: prj_browse = 1; b_proj = 1; b_open_dir(write_dir()); return;
        case 5: pf_save(prj, 1); return;
        }
        return;
    }
    if (!ov && page == PG_SONG) {
        switch (k) {
        case 0: if (nsong < NSONG) { for (int i = nsong; i > song_cur + 1; i--) SONG[i] = SONG[i - 1]; SONG[song_cur + 1] = SONG[song_cur]; nsong++; song_cur++; seq_changed(); } else say("SONG FULL (32)"); return;
        case 1: if (nsong > 1) { for (int i = song_cur; i + 1 < nsong; i++) SONG[i] = SONG[i + 1]; nsong--; if (song_cur >= nsong) song_cur = nsong - 1; if (song_at >= nsong) song_at = 0; seq_changed(); } return;
        case 3: if (rs != RS_OFF) rec_stop(); else if (sure(SURE_RESAMPLE, "AGAIN = RESAMPLE THE SONG ONTO A PAD")) { song_by_page(); resample_start(0); } return;
        case 4: if (rs != RS_OFF) rec_stop(); else if (sure(SURE_EXPORT, "AGAIN = EXPORT THE SONG AS A WAV")) { song_by_page(); resample_start(1); } return;
        }
        return;
    }
    if (!ov && page == PG_CHOP && k < 3) {       /* CHOP: the cuts by hand */
        if (k == 0) chop_add(); else if (k == 1) chop_del(); else { if (!chop_manual) { say("THE CUTS ARE AUTOMATIC ALREADY"); return; } chop_auto(); }
        if (chop_live() && !busy()) chop_apply(); else chop_calc();
        kit_changed(); return;
    }
    switch (k) {
    case 0: view_go(view_now() == V_LOAD ? V_EDIT : V_LOAD); break;   /* (the same as K1's pages) */
    case 1: view_go(view_now() == V_REC ? V_EDIT : V_REC); break;
    case 2: if (P->smp >= 0) { P->mode = (uint8_t)((P->mode + 1) % MODE_N); say(MODE_NAME[P->mode]); kit_changed(); } break;
    case 3: if (P->smp >= 0) { P->rev ^= 1; say(P->rev ? "REVERSE" : "FORWARD"); kit_changed(); } break;
    case 4:
        if (sl) { int n = 0; for (int i = 0; i < NSLOT; i++) if (PAD[i].smp >= 0 && PAD[i].dirty) { sv_queue(PAD[i].smp); n++; } say(n ? "SAVING ALL NEW" : "NOTHING NEW TO SAVE"); }
        else if (P->smp >= 0) { sv_queue(P->smp); say("SAVING ..."); }
        else say("EMPTY PAD");
        break;
    case 5:
        if (sl) { full_level ^= 1; say(full_level ? "FULL LEVEL ON" : "FULL LEVEL OFF"); kit_changed(); break; }
        keys_mel ^= 1; say(keys_mel ? "KEYS MELODIC – THE PAD IN TUNE (C4 = AS SAMPLED)" : page == PG_CHOP ? "KEYS = THE CUTS (C3 = CUT 1, C#3 = CUT 2 …)" : "KEYS = THE PADS (C3 = PAD 1, C#3 = PAD 2 …)");
        break;
    }
}

static int key_oct; static uint8_t key_sent[128]; static int8_t key_sent_ch[128];   /* a MIDI / SYNTH track's keys: OCT -/+ (-3..+3), the note each key sent (1 + it) and where to (its off goes there: the track may be another by then) */
static void ui_event(const vibe_event *e)
{
    vo_live = trk_sel;                           /* (pads played by hand sound through the selected track's channel) */
    int id = e->id;
    switch (e->type) {
    case VIBE_EV_PAD: if (shift) shift_used = 1; phys_pad(id, e->down, e->value); break;
    case VIBE_EV_NOTE:
        /* MIDI channel 10 (the drums), notes 36-99: the 64 pads · every other channel (a keyboard, the MPK's keys): the selected pad in tune */
        if (e->midi[1] == VIBE_NOTE_MIDI && e->midi[0] == 9 && id >= 36 && id < 36 + NSLOT) { if (e->down) { sel = id - 36; hit(sel, e->value); } else unhit(id - 36); }
        else if (trk_midi(trk_sel) || (!e->down && key_sent[id & 127])) {   /* a MIDI / SYNTH track: a key is its note (never a pad), OCT -/+ moves it */
            if (e->down) { int n = id + 12 * key_oct; if (n < 0 || n > 127) break; if (key_sent[id & 127]) midi_note(key_sent_ch[id & 127], 0, key_sent[id & 127] - 1, 0); key_sent[id & 127] = (uint8_t)(n + 1); key_sent_ch[id & 127] = (int8_t)trk_ch(trk_sel); key_hit(n, e->value); }
            else if (key_sent[id & 127]) { midi_note(key_sent_ch[id & 127], 0, key_sent[id & 127] - 1, 0); rec_unhit(sel, key_sent[id & 127] - 1); key_sent[id & 127] = 0; }
        }
        else if (trk_levels() || (!e->down && lev_key[id & 127])) {   /* (2.7) a 16 LEVELS track, on its page: the keys play its sound in tune, all of them */
            sel = tslot[trk_sel]; if (e->down) { lev_key[id & 127] = 1; key_hit(id, e->value); } else { lev_key[id & 127] = 0; key_unhit(id); }
        }
        else if (keys_pad(id, e->down, e->value)) break;
        else if (e->down) key_hit(id, e->value); else key_unhit(id);
        break;
    case VIBE_EV_ENCODER:
        if (shift && !(page == PG_SEQ && !ov && !trk_in)) shift_used = 1;   /* (SEQ: the knobs turned while SHIFT shows them) */
        if ((browsing() || (padmenu && page == PG_SAMPLE)) && id >= VE_1 && id <= VE_4) {   /* (2.2) a list dragged on a touch display – the host turns
                                                    knob 1-4 by it: the list goes with the finger, 20 px a line (before: START / END moved unseen) */
            static float acc; acc += e->value; int n = (int)(acc / 4); if (!n) break; acc -= (float)(n * 4);
            if (browsing()) b_sel = (int)stepf((float)b_sel, (float)n, 0, nent > 0 ? nent - 1 : 0); else pm_sel = (int)stepf((float)pm_sel, (float)n, 0, PM_N - 1);
            break;
        }
        if (browsing() && id == VE_DATA) { b_sel = (int)stepf((float)b_sel, e->value > 0 ? 1 : -1, 0, nent > 0 ? nent - 1 : 0); break; }
        if (padmenu && page == PG_SAMPLE && id == VE_DATA) { pm_sel = (int)stepf((float)pm_sel, e->value > 0 ? 1 : -1, 0, PM_N - 1); break; }
        encoder(id, e->value);
        break;
    case VIBE_EV_TRANSPORT:                      /* SDK 7: a DAW or a MIDI clock leads */
        if (id == VIBE_TRANSPORT_TEMPO) { bpm_host = e->value > 0; if (e->value > 0) bpm = vd_clamp(e->value, 40, 240); }
        else if (e->down) { if (!playing) { song_by_page(); seq_start(0); } } else seq_stop();
        break;
    case VIBE_EV_AREA:                           /* SDK 12: a controller's BANK − / + (MPK mini) = the six pages, nothing else */
        if (e->value > 0.5f || e->value < -0.5f) {
            area_go((area_now() + (e->value > 0 ? 1 : PG_N - 1)) % PG_N);
        } else if (shf()) {                      /* SHIFT + TAP: the next bank, as MENU (the MPK has no MENU) */
            shift_used = 1; shift_tap = 0;
            bank = (bank + 1) % NBANK; sel = bank * NPADS + sel % NPADS; bank_say();
        } else if (area_now() == PG_CHOP) { if (!busy()) chop_apply(); }   /* TAP = the same K key once more (the VIBE's standard): CHOP chops … */
        else view_next();                        /* … every other area: its next page */
        break;
    case VIBE_EV_BUTTON:
        if (id == VB_SHIFT) {                    /* tapped alone: the F keys' SHIFT layer for one press */
            if (e->value < 0) { shift = 0; shift_taken = 1; break; }   /* (−1: the host's F-key frame took SHIFT – the real release that follows is no tap) */
            shift = e->down;
            if (e->down) { shift_t = ms_now; shift_used = 0; shift_taken = 0; }
            else if (!shift_used && !shift_taken && ms_now - shift_t < 450u) {   /* (as the DJ) – tapped again: off */
                if (shift_tap && ms_now - shift_tap < 1500u) { shift_tap = 0; say("SHIFT OFF"); }
                else { shift_tap = ms_now | 1u; say("SHIFT FOR ONE KEY · TAP AGAIN = OFF"); }
            }
            break;
        }
        if (shift && !(page == PG_SEQ && !ov && id >= VB_F1 && id <= VB_F6)) shift_used = 1;   /* (SEQ: SHIFT + F keys keep its panel) */
        if (id == VB_REC) { rec_button(e->down); break; }
        if (id == VB_STOP) { stop_held = e->down; if (e->down) stop_button(); break; }
        if (id >= VB_K1 && id <= VB_K6) {        /* (12.11.2026, Sven: "SHIFT + K = pads 1-6") playing without pads or a keyboard */
            static uint8_t k_pad[6];             /* 1 = this K key plays its pad (let go: the pad is let go, SHIFT or not) */
            int k = id - VB_K1;
            if (!e->down && k_pad[k]) { k_pad[k] = 0; phys_pad(k, 0, 0); break; }
            if (e->down && shift) {              /* (held SHIFT only; the pad as hit, not SHIFT + pad) */
                uint32_t st = shift_tap; shift = 0; shift_tap = 0; phys_pad(k, 1, 0.9f); shift = 1; shift_tap = st;
                k_pad[k] = 1; break;
            }
        }
        if (id == VB_K5) {                       /* SEQ: held = note repeat (with pads) – (its SHIFT latch gave way to SHIFT + K5 = pad 5) */
            repeat_held = e->down;
            if (e->down) { k5_t = ms_now; k5_in = area_now() == PG_SEQ; k5_used = 0; if (!k5_in) area_go(PG_SEQ); }
            else if (k5_in && !k5_used && ms_now - k5_t < 450u) view_next();   /* (tapped on SEQ: its next page · held with pads: note repeat) */
            break;
        }
        if (page == PG_SEQ && !ov && !trk_in && !seq_setup && id == VB_F6) { erase_held = e->down; if (e->down) say("ERASE – HIT THE PADS TO DELETE"); break; }
        if (id >= VB_X1 && id < VB_X1 + 4) {     /* (8.11.2026, Sven) a device's extra buttons X1-X4 – the VIBE Box's encoder 1-4 pushes:
                                                    TRACKS: the four tracks of the selected one's row on / off (row 2: T5-T8), as the pads in TRACKS */
            static int x_trig[4] = { -1, -1, -1, -1 };   /* a SAMPLE track's sound started by it – let go on release, as pad_up does */
            int k = id - VB_X1;
            if (!e->down) { if (x_trig[k] >= 0) { voice_release(tslot[x_trig[k]], 0, 0); x_trig[k] = -1; } break; }
            if (page == PG_SEQ && !ov && !trk_in && !seq_setup) {
                int t = trk_sel / 4 * 4 + k;
                if (ttype[t] == TT_SAMPLE) { trk_trigger(t, 0.9f); x_trig[k] = t; break; }
                mute_toggle((uint16_t)(1u << t));
                char m[32] = "T", n[4]; scat(m, vg_itoa(t + 1, n), sizeof m); scat(m, (mute_m ^ mute_want) >> t & 1u ? " STOPPED" : " PLAYS", sizeof m); say(m);
            }
            break;
        }
        if (!e->down) break;
        if (id >= VB_K1 && id <= VB_K6) {
            int a = id - VB_K1;
            if (a == PG_CHOP && area_now() == PG_CHOP) { chop_apply(); break; }   /* K4 twice: zack */
            if (a == area_now()) view_next(); else area_go(a);   /* the same K again: the next page */
            break;
        }
        if (id >= VB_F1 && id <= VB_F6) { fkey(id - VB_F1); break; }
        switch (id) {
        case VB_LEFT: sel = bank * NPADS + (sel % NPADS + NPADS - 1) % NPADS; break;
        case VB_RIGHT: sel = bank * NPADS + (sel % NPADS + 1) % NPADS; break;
        case VB_OCT_DOWN: case VB_OCT_UP: {     /* the keys' octave (a MIDI / SYNTH track) */
            key_oct = (int)stepf((float)key_oct, id == VB_OCT_UP ? 1 : -1, -3, 3);
            char m[24] = "OCTAVE ", t[4]; scat(m, key_oct > 0 ? "+" : "", sizeof m); scat(m, vg_itoa(key_oct, t), sizeof m); say(m); } break;
        case VB_MENU: bank = (bank + (shift ? NBANK - 1 : 1)) % NBANK; sel = bank * NPADS + sel % NPADS; bank_say(); break;
        case VB_PLAY: play_button(); break;
        case VB_ENTER: case VB_DATA_PUSH:
            if (browsing()) load_enter();
            else if (padmenu && page == PG_SAMPLE) pm_enter();
            else if (page == PG_CHOP && !ov) chop_apply();
            else if (page == PG_SEQ && seq_setup) view_go(V_SONG);
            else if (page == PG_SONG && prjpage && !ov) prj_go(prj_cur);
            else if (page == PG_SEQ && !ov && seq_field) {   /* 1st press: choose · 2nd: that SEQ comes (playing: on the next bar) */
                if (!seq_edit) { seq_edit = 1; seq_pick = pat_next >= 0 ? pat_next : pat; say("TURN DATA, PRESS TO SWITCH"); }
                else {
                    seq_edit = 0;
                    seq_choose(seq_pick);
                }
            }
            else if (page == PG_SEQ && !ov) trk_enter(!trk_in);   /* the chosen track's own page – and back */
            else voice_start(sel, 1, 0, 0);       /* (everywhere else: hear the pad – ENTER never changes anything) */
            break;
        case VB_RETURN:
            if (help) help = 0;
            else if (copying()) { copy_from = -1; say("COPY CANCELLED"); }
            else if (browsing() && b_cur[0]) b_up();
            else if (prj_browse) prj_browse = 0;
            else if (page == PG_FX && !ov && perform && pk_any()) { pk_reset(); say("PERFORM KNOBS OFF"); }   /* (2.5) */
            else if (page == PG_SEQ && !ov && trk_in && auto_on) auto_enter(0);
            else if (page == PG_SEQ && !ov && trk_in && syn_on && ss_on) { ss_on = 0; say("NOT SAVED"); }
            else if (page == PG_SEQ && !ov && trk_in && syn_on) view_go(V_TRACK);
            else if (page == PG_SEQ && !ov && trk_in && trk_cur_ok() >= 0) { sel_off(); say("SELECTION OFF – RETURN AGAIN = THE 16 TRACKS"); }   /* (first the selection, then the page) */
            else if (padmenu || seq_setup || seq_pads || ov) view_go(seq_setup ? V_SONG : page == PG_SEQ ? V_TRACKS : V_EDIT);
            else if (view_now() == V_MIX) view_go(V_TRACKS);
            else if (page == PG_SEQ && !ov && trk_in) view_go(V_TRACKS);
            break;
        case VB_HOME: help = !help; break;     /* HOME = what every control does (Protokoll 3.2, 3.11.2026) */
        }
        break;
    }
}

/* ---------------------------------------------------------------- drawing ------------------------------------- */
static int blink(void) { return (int)(ms_now / 250u) & 1; }
/* (11.12.2026, Sven: "nur ein gelber Rahmen, das ist noch nicht gut") a track's state on its tile, at a glance: a strip
 * under its lane – green = its SEQ plays (dim while the beat stands), none = stopped. Waiting for the bar it blinks, strip
 * and frame: green = about to start, red = about to stop – and its corner says START / STOP. */
static void trk_state(int x, int y, int w, int h, int muted, int pend)
{
    /* (11.12.2026, Sven: "noch nicht deutlich genug") the whole tile says it: about to start = it flashes green,
       about to stop = it flashes red, running = a green frame and a thick green foot, off = dark */
    uint32_t dim = vg_mix(CELL, GREEN, 0.4f);
    if (pend) {
        uint32_t c = muted ? GREEN : RED;
        vg_round(x, y, w, h, 5, vg_mix(CELL, c, blink() ? 0.7f : 0.25f));
        vg_frame(x, y, w, h, 3, c);
        return;
    }
    if (muted) return;
    if (playing) vg_frame(x + 2, y + 2, w - 4, h - 4, 2, GREEN);
    vg_rect(x + 2, y + h - 6, w - 4, 4, playing ? GREEN : dim);
}
static void fmt_time(float sec, char *b)          /* "0.250 s" / "12.4 s" / "1:05" */
{
    char t[16]; b[0] = 0;
    if (sec < 10) { scat(b, vg_ftoa(sec, 3, t), 16); scat(b, " s", 16); }
    else if (sec < 60) { scat(b, vg_ftoa(sec, 1, t), 16); scat(b, " s", 16); }
    else { int m = (int)sec / 60, s = (int)sec % 60; scat(b, vg_itoa(m, t), 16); scat(b, s < 10 ? ":0" : ":", 16); scat(b, vg_itoa(s, t), 16); }
}

/* a waveform: frames [v0, v1) of S over w columns; [a, b) bright, the rest dim */
static void wave(const sample_t *S, uint32_t v0, uint32_t v1, int x, int y, int w, int h, uint32_t col, uint32_t a, uint32_t b)
{
    vg_rect(x, y, w, h, CELL);
    int cy = y + h / 2;
    vg_rect(x, cy, w, 1, SEP);
    if (!S || !S->frames || v1 <= v0) return;
    uint32_t dim = vg_mix(CELL, col, 0.35f);
    for (int c = 0; c < w; c++) {
        uint32_t f0 = v0 + (uint32_t)((uint64_t)(v1 - v0) * (uint64_t)c / (uint64_t)w), f1 = v0 + (uint32_t)((uint64_t)(v1 - v0) * (uint64_t)(c + 1) / (uint64_t)w);
        if (f1 <= f0) f1 = f0 + 1;
        int pk = 0;
        if (f1 - f0 >= PK) { for (uint32_t i = f0 / PK; i < f1 / PK && i < S->pk_n; i++) if (PKS[S->pk_off + i] > pk) pk = PKS[S->pk_off + i]; pk <<= 7; }
        else for (uint32_t f = f0; f < f1 && f < S->frames; f++) for (int k = 0; k < S->ch; k++) { int v = smp_v(S, f * S->ch + (uint32_t)k); if (v < 0) v = -v; if (v > pk) pk = v; }
        float m = pk * (1.0f / 32768.0f); m = vd_sqrt(m) * 0.6f + m * 0.4f;   /* (quiet parts stay visible) */
        int hh = (int)(m * (h / 2 - 2)); if (hh < 1) hh = 1;
        vg_rect(x + c, cy - hh, 1, 2 * hh, f0 >= a && f0 < b ? col : dim);
    }
}
static int fx_of(uint32_t f, uint32_t v0, uint32_t v1, int x, int w) { if (f < v0 || f > v1 || v1 <= v0) return -1; return x + (int)((uint64_t)(f - v0) * (uint64_t)w / (uint64_t)(v1 - v0)); }
static void playheads(int s, uint32_t v0, uint32_t v1, int x, int y, int w, int h)
{
    for (int k = 0; k < NVOICE; k++) if (VO[k].on && VO[k].smp == s) { int px = fx_of((uint32_t)VO[k].pos, v0, v1, x, w); if (px >= 0) vg_rect(px, y, 2, h, FG); }
}

/* ---- clicks into the display (SDK 18, the plugin's and the browser's window – the VIBE has none): what is drawn as
 * something to choose leaves its place here while it is drawn; a click (let go where it began) does what its key, pad
 * or DATA does – the same functions, so a click and the hardware never differ. The soft keys stay the SDK's (F1-F6). */
enum { HK_VIEW, HK_PAD, HK_SEL, HK_SEQ, HK_ROW, HK_NOTE, HK_CUT, HK_SETUP, HK_TRK,
       HK_TP, HK_AREA, HK_BTN, HK_KNOB, HK_SPAGE };                 /* (2.2) the touch panel: open / close it · an area (K1-K6) · a key tapped */
static int tp_on;                                /* (2.2) the touch panel is up – the control flow's (touch sets it, the draw shows it) */
#define NHIT 96
static struct { int16_t x, y, w, h; uint8_t k; int16_t a; } HIT[NHIT];
static int nhit, tdown_x = -1, tdown_y;
/* (11.12.2026, Sven on the VIBE Micro: "man trifft oft das Falsche") what a tap took lights up for a moment (tap_fl), a
 * tap just beside a key still takes it (TAP_SLOP), and a finger that slips a little while tapping is a tap, not a knob */
static struct { int16_t x, y, w, h; uint32_t t; } tap_fl;
#define TAP_SLOP 10
static void hit_at(int x, int y, int w, int h, int k, int a)
{
    if (nhit >= NHIT) return;
    HIT[nhit].x = (int16_t)x; HIT[nhit].y = (int16_t)y; HIT[nhit].w = (int16_t)w; HIT[nhit].h = (int16_t)h; HIT[nhit].k = (uint8_t)k; HIT[nhit].a = (int16_t)a; nhit++;
}
static void ui_event(const vibe_event *e);
static void seq_choose(int p)                    /* that SEQ comes (playing: as LAUNCH says) – the SEQ field's ENTER, a click on it */
{
    if (p == pat && pat_next < 0) return;
    char m[32] = "SEQ ", t[4]; scat(m, vg_itoa(p + 1, t), sizeof m); pat_choose(p); if (playing && pat_next == p) scat(m, " – NEXT BAR", sizeof m); say(m);
}
static void tap(int type, int id)                /* a pad or a key: pressed and let go, as the hardware sends it */
{
    vibe_event e = {0}; e.type = type; e.id = id; e.down = 1; e.value = type == VIBE_EV_PAD ? 0.8f : 1.0f; ui_event(&e);
    e.down = 0; e.value = 0; ui_event(&e);
}
static int row_now(void)                         /* the list a row click chooses in: which line is chosen now (-1: none) */
{
    if (padmenu && page == PG_SAMPLE) return pm_sel;
    if (browsing()) return b_sel;
    if (page == PG_SONG && !ov) return prjpage ? prj_cur : song_cur;
    return -1;
}
/* (2.3, Sven 10.12.2026: "on touch you push the waveform and move the start points") the display's own drags –
 * firmware.json says "touch": "drag", so every drag is ours. What is drawn as something to take hold of leaves its place
 * here (as HIT does for clicks): START, END, a cut, the zoomed wave itself. A drag that begins sideways on one of them
 * moves it with the finger; any other drag is the knob of its column, as the host did it before (up = more, 5 px a step). */
enum { DG_NONE, DG_START, DG_END, DG_VIEW, DG_CUT, DG_CVIEW, DG_KNOB };
#define NDRG 24
static struct { int16_t x, y, w, h; uint8_t k; int16_t a; } DRG[NDRG];
static int ndrg; static uint32_t dg_v0, dg_v1;   /* (the frames the wave shows, 460 px from x 10) */
static volatile int cv_fix; static uint32_t cv_a; static int cv_cur, cv_zoom;   /* CHOP: the view held while a cut is dragged, or pushed */
static void drag_at(int x, int y, int w, int h, int k, int a)
{
    if (ndrg >= NDRG) return;
    DRG[ndrg].x = (int16_t)x; DRG[ndrg].y = (int16_t)y; DRG[ndrg].w = (int16_t)w; DRG[ndrg].h = (int16_t)h; DRG[ndrg].k = (uint8_t)k; DRG[ndrg].a = (int16_t)a; ndrg++;
}
static void q_drag(int k, uint32_t f)            /* a frame for the audio flow (whole: a float holds 24 bits) */
{
    vibe_event c; __builtin_memset(&c, 0, sizeof c); c.type = CMD_DRAG; c.id = (uint8_t)k;
    c.down = (uint8_t)f; c.midi[0] = (uint8_t)(f >> 8); c.midi[1] = (uint8_t)(f >> 16); c.midi[2] = (uint8_t)(f >> 24); q_push(&c);
}
static void touch(const vibe_event *e)            /* (2.1) the control flow: what was clicked – the HIT table is the draw's */
{
    static int cand, cand_a, grab, moved, ly, col; static float acc; static uint32_t f0, a0, span;
    int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e);
    if (e->id == VIBE_TOUCH_DOWN) {
        tdown_x = x; tdown_y = y; moved = 0; grab = DG_NONE; cand = DG_NONE; ly = y; acc = 0; col = (x - 10) / 115; if (col > 3) col = 3; if (col < 0) col = 0;
        if (!tp_on && !ov && !browsing() && !padmenu) {
            int best = 1 << 20;
            for (int i = 0; i < ndrg; i++) {     /* (a marker before the wave under it; of two markers the nearer) */
                if (x < DRG[i].x || x >= DRG[i].x + DRG[i].w || y < DRG[i].y || y >= DRG[i].y + DRG[i].h) continue;
                int view = DRG[i].k == DG_VIEW || DRG[i].k == DG_CVIEW, d = view ? 1 << 19 : x - (DRG[i].x + DRG[i].w / 2); if (d < 0) d = -d;
                if (d < best) { best = d; cand = DRG[i].k; cand_a = DRG[i].a; }
            }
        }
        a0 = dg_v0; span = dg_v1 - dg_v0;
        f0 = cand == DG_START ? PAD[sel].start : cand == DG_END ? PAD[sel].end : cand == DG_CUT && cand_a < ncut ? cut[cand_a] : 0;
        return;
    }
    if (tdown_x < 0) return;
    if (e->id == VIBE_TOUCH_MOVE) {
        int dx = x - tdown_x, dy = y - tdown_y;
        if (!moved) {
            int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            if (ax < 9 && ay < 9) return;
            if (cand && ax >= ay) grab = cand;   /* (a marker, the wave: sideways) */
            else if (ay >= 16 && ay > ax && tdown_y >= 40 && tdown_x >= 10 && tdown_x < 470) { grab = DG_KNOB; ly = y; }   /* (the column's knob: clearly up or down – from here, no jump) */
            else if (ax < 24 && ay < 24) return;   /* (the finger slipped a little: still a tap) */
            else grab = DG_NONE;
            moved = 1;
            if (grab == DG_START || grab == DG_END || grab == DG_VIEW) { vw_a = a0; vw_sel = sel; vw_zoom = zoom_lv; vw_fix = 1; }   /* (the wave stays put under the finger) */
            if (grab == DG_CUT) { cv_a = a0; cv_cur = cand_a; cv_zoom = chop_zoom; cv_fix = 1; q_cmd(CMD_HIT, HK_CUT, (float)cand_a); }
            if (grab == DG_CVIEW) { cv_a = a0; cv_cur = cand_a; cv_zoom = chop_zoom; cv_fix = 1; }
        }
        if (grab == DG_KNOB) {
            acc += (float)(ly - y) / 5; ly = y;
            if (acc >= 0.25f || acc <= -0.25f) { vibe_event k; __builtin_memset(&k, 0, sizeof k); k.type = VIBE_EV_ENCODER; k.id = (uint8_t)(VE_1 + col); k.value = acc; acc = 0; q_push(&k); }
        } else if (grab == DG_VIEW || grab == DG_CVIEW) {   /* the wave goes with the finger */
            int64_t a = (int64_t)a0 - (int64_t)dx * (int64_t)span / 460; if (a < 0) a = 0;
            if (grab == DG_VIEW) vw_a = (uint32_t)a; else cv_a = (uint32_t)a;
        } else if (grab != DG_NONE) {            /* START, END, a cut: where the finger is, inside what is shown */
            int64_t f = (int64_t)f0 + (int64_t)dx * (int64_t)span / 460;
            if (f < (int64_t)a0) f = a0; if (f > (int64_t)a0 + span) f = (int64_t)a0 + span;
            q_drag(grab, (uint32_t)f);
        }
        return;
    }
    if (e->id != VIBE_TOUCH_UP) return;
    x = tdown_x; y = tdown_y; tdown_x = -1;
    if (moved) return;                           /* (a drag is no click) */
    int hit = -1, hd = TAP_SLOP + 1;
    for (int i = nhit - 1; i >= 0; i--) {        /* (the last drawn lies on top; beside every key: the nearest within TAP_SLOP) */
        int ddx = x < HIT[i].x ? HIT[i].x - x : x >= HIT[i].x + HIT[i].w ? x - (HIT[i].x + HIT[i].w - 1) : 0;
        int ddy = y < HIT[i].y ? HIT[i].y - y : y >= HIT[i].y + HIT[i].h ? y - (HIT[i].y + HIT[i].h - 1) : 0, d = ddx > ddy ? ddx : ddy;
        if (d < hd) { hd = d; hit = i; }
    }
    for (int i = hit; i >= 0; i = -1) {
        tap_fl.x = HIT[i].x; tap_fl.y = HIT[i].y; tap_fl.w = HIT[i].w; tap_fl.h = HIT[i].h; tap_fl.t = ms_now;
        if (HIT[i].k == HK_TP) { tp_on = HIT[i].a ? !tp_on : 0; return; }   /* (2.2: the panel is the picture's, nothing to do for the audio flow) */
        if (HIT[i].k == HK_TP || HIT[i].k == HK_AREA) tap_fl.t = 0;   /* (the picture changes: that is the answer) */
        if (HIT[i].k == HK_AREA || HIT[i].k == HK_VIEW) tp_on = 0;   /* (an area or a page chosen: there it is) */
        q_cmd(CMD_HIT, HIT[i].k, (float)HIT[i].a);   /* the audio flow does it (hit_do) */
        return;
    }
}
static void drag_do(int k, uint32_t f)           /* (2.3) the audio flow: START, END or the chosen cut to that frame */
{
    if (k == DG_START || k == DG_END) {
        pad_t *P = &PAD[sel]; int s = P->smp; if (s < 0 || page != PG_SAMPLE) return;
        if (k == DG_START) { if (f + 32 > P->end) f = P->end > 32 ? P->end - 32 : 0; P->start = f; zoom_end = 0; }
        else { if (f > SM[s].frames) f = SM[s].frames; if (f < P->start + 32) f = P->start + 32; P->end = f; zoom_end = 1; }
        kit_changed(); return;
    }
    if (k == DG_CUT && page == PG_CHOP) {
        uint32_t a, b; int s = chop_region(&a, &b); if (s < 0) return;
        chop_calc(); if (!chop_cur_ok() || chop_cur == 0) return;
        uint32_t lo = cut[chop_cur - 1] + 64, hi = cut[chop_cur + 1] > 64 ? cut[chop_cur + 1] - 64 : 0; if (hi < lo) return;
        cut[chop_cur] = f < lo ? lo : f > hi ? hi : f; chop_keep(s);
        if (chop_live() && !busy()) chop_apply(); else chop_calc();
        kit_changed();
    }
}
static void hit_do(int k, int a)                 /* (2.1) the audio flow: a click's target, as the keys would */
{
    {
        switch (k) {
        case HK_VIEW: if (a != view_now()) view_go(a); break;
        case HK_PAD: tap(VIBE_EV_PAD, a); break;
        case HK_TRK:                             /* a track tile (Sven): the first click selects it, a click on the selected one = its pad */
            if (a == trk_sel && !seq_field) { tap(VIBE_EV_PAD, a); break; }
            { char m[8] = "T", t[4]; seq_field = 0; seq_edit = 0; trk_sel = a; if (step_bar >= PAT[pat].bars[trk_sel]) step_bar = 0; scat(m, vg_itoa(a + 1, t), sizeof m); say(m); }
            break;
        case HK_SEL: if (bank != a / NPADS) { bank = a / NPADS; sel = a; bank_say(); } else sel = a; break;                       /* (the map in the header: MENU + the pad, without hearing it) */
        case HK_SEQ: seq_edit = 0; seq_choose(a); break;                    /* (the SEQ field: DATA there, pressed) */
        case HK_ROW:
            if (a == row_now()) { tap(VIBE_EV_BUTTON, VB_ENTER); break; }   /* the chosen line again = ENTER */
            if (padmenu && page == PG_SAMPLE) pm_sel = a; else if (browsing()) b_sel = a;
            else if (prjpage) { prj_cur = a; name_at = -1; } else song_cur = a;
            break;
        case HK_NOTE: trk_cur = a; trk_cur_pat = pat; trk_kept = 0; sel_mark(); break;   /* (DATA walked to it) */
        case HK_CUT: chop_cur = a; break;
        case HK_SPAGE: if (a >= 0 && a < ob_npage()) syn_pg = a; break;   /* (2.6) a page of the SYNTH view */
        case HK_KNOB: knob_sel = a; break;               /* (2.3) the knob B turns */
        case HK_SETUP: setup_row = a; break;
        case HK_AREA: if (a != area_now()) tap(VIBE_EV_BUTTON, VB_K1 + a); break;   /* (the area it is in: nothing – K4 twice would chop) */
        case HK_BTN: tap(VIBE_EV_BUTTON, a); break;                               /* REC, PLAY, STOP, SHIFT, MENU: pressed and let go */
        }
    }
}
static void header(void)                         /* two rows: the area, the bank, the pad, the transport · the area's pages as chips */
{
    int v = view_now(), a = V_AREA[v]; uint32_t ac = PG_RGB[a];
    vg_round(6, 1, 68, 17, 4, tp_on ? ac : CELL2);   /* (2.2) the area's name is a key: the touch panel (a device without keys) */
    vg_text(PG_NAME[a], 12, 2, VG_BOLD, tp_on ? 0x111214 : ac, VG_LEFT);
    hit_at(0, 0, 76, 18, HK_TP, 1);
    /* the 16 pads as a map: filled = a sample, the selected one underlined, red = recording */
    for (int i = 0; i < NPADS; i++) {
        int p = bank * NPADS + i, x = 134 + (i % 4) * 10 + (i / 4) * 42, y = 4;
        uint32_t c = PAD[p].smp >= 0 ? pad_rgb(p) : CELL2;
        if (pad_hot[p]) c = FG;
        if (rs != RS_OFF && p == rec_pad) c = blink() ? RED : CELL2;
        vg_rect(x, y, 8, 9, c);
        if (p == sel) vg_rect(x, y + 11, 8, 2, FG);
    }
    hit_at(76, 0, 220, 18, HK_TP, 1);            /* (2.3, Sven: "very very small up there") the map is a key too: the pads, big (the touch panel) */
    for (int k = 0; k < NBANK; k++) {            /* (2.5, Sven: "man weiß nie genau, welche Bank aktiv ist") all the banks, the one that is on filled – a tap takes it */
        char bk[2] = { BANK_NAME[k], 0 }; int x = 78 + k * 13, any = 0;
        for (int i = 0; i < NPADS; i++) if (PAD[k * NPADS + i].smp >= 0) any = 1;
        if (k == bank) vg_round(x, 1, 12, 17, 3, FG);
        vg_text(bk, x + 6, 2, VG_BOLD, k == bank ? 0x111214 : any ? FG : MUTED, VG_CENTER);
        hit_at(x, 0, 13, 18, HK_SEL, k * NPADS + sel % NPADS);
    }
    char b[48];
    const pad_t *P = &PAD[sel];
    if (area_now() == PG_SEQ && !ov) {           /* SEQ (MIX and SENDS too): the pattern, where it is (bar.beat), the tempo */
        char t[16]; double c = pos - pat_base; int br = playing ? (int)(c / (4 * PPQ)) + 1 : 1, bt = playing ? (int)(c / PPQ) % 4 + 1 : 1;
        scopy(b, song_on && playing ? "SONG " : "SEQ", sizeof b); scat(b, vg_itoa(pat + 1, t), sizeof b); scat(b, " ", sizeof b);
        scat(b, vg_itoa(br, t), sizeof b); scat(b, ".", sizeof b); scat(b, vg_itoa(bt, t), sizeof b);
        vg_text(b, 300, 1, VG_MED, PG_RGB[PG_SEQ], VG_LEFT);
        scopy(b, vg_ftoa(bpm, (bpm - (int)bpm) > 0.05f ? 1 : 0, t), sizeof b); scat(b, " BPM", sizeof b);
        vg_text(b, 437, 1, VG_MED, bpm_host ? GREEN : FG, VG_RIGHT);
    } else {
        pad_name(sel, b); scat(b, " ", sizeof b); scat(b, rs != RS_OFF && rec_pad == sel ? "recording" : P->smp >= 0 ? P->name : "empty", sizeof b);
        if (P->smp >= 0 && P->dirty) scat(b, " *", sizeof b);
        b[16] = 0;                               /* (room for the transport) */
        vg_text(b, 300, 1, VG_MED, P->smp >= 0 ? pad_rgb(sel) : MUTED, VG_LEFT);
    }
    if (cnt_on) vg_circle(448, 9, 5, blink() ? AMBER : 0x805010);   /* (the count-in) */
    else if (playing) { if (recording) vg_circle(448, 9, 5, blink() ? RED : 0x802020); else vg_tri(443, 4, 453, 9, 443, 14, GREEN); }
    /* the area's pages: the one shown filled · the same K key (TAP) = the next */
    int n = 0, x = 12, tw = 0;
    for (int k = AREA_FIRST[a]; k < AREA_FIRST[a + 1]; k++) if (view_shown(k)) { n++; tw += vg_text_width(V_NAME[k], VG_MED); }
    if (n > 1) {                                 /* the pages over the whole width, as big as they fit (the same K / TAP = the next) */
        int even = (438 - 5 * (n - 1)) / n, padw = tw + 16 * n + 5 * (n - 1) <= 438 ? 16 : (438 - 5 * (n - 1) - tw) / n;   /* (seven pages: the room shared out) */
        if (padw < 4) padw = 4;
        for (int k = AREA_FIRST[a]; k < AREA_FIRST[a + 1]; k++) {
            if (!view_shown(k)) continue;
            int w = vg_text_width(V_NAME[k], VG_MED) + padw; if (w < even && padw == 16) w = even;
            vg_round(x, 21, w, 19, 5, k == v ? ac : CELL2);   /* (4 px under the first row: they stand apart) */
            hit_at(x - 2, 18, w + 5, 24, HK_VIEW, k);
            vg_text(V_NAME[k], x + w / 2, 21, VG_MED, k == v ? 0x111214 : FG, VG_CENTER);
            x += w + 5;
        }
    } else if (a == PG_CHOP) vg_text("K4 again / TAP = CHOP IT", 12, 21, VG_SMALL, DIM, VG_LEFT);
    /* the output, left and right */
    float lv[2] = { lvl_l, lvl_r };
    for (int c = 0; c < 2; c++) {
        float l = lv[c] > 0.00001f ? 1.0f + vd_log2(lv[c]) / 8.0f : 0.0f; int m = (int)(l * 28); if (m < 0) m = 0; if (m > 28) m = 28;
        vg_rect(458 + c * 7, 4, 5, 28, CELL); vg_rect(458 + c * 7, 32 - m, 5, m, lv[c] > 0.89f ? RED : lv[c] > 0.5f ? 0xFFC828 : GREEN);
    }
    vg_rect(10, 41, 460, 1, SEP);
}
static void columns(const char *const *lab, char val[4][20], uint32_t col)
{
    for (int i = 0; i < 4; i++) {
        if (!lab[i]) continue;
        int cx = 10 + i * 115 + 57;
        if (i == knob_sel && !mpc) { vg_round(cx - 55, 184, 110, 58, 6, CELL); vg_text("B", cx - 49, 186, VG_SMALL, AMBER, VG_LEFT); }   /* (2.3) the one B turns · a tap chooses */
        hit_at(cx - 55, 184, 110, 58, HK_KNOB, i);
        vg_text(lab[i], cx, 190, VG_MED, DIM, VG_CENTER);
        vg_text(val[i], cx, 212, VG_BIG, col, VG_CENTER);
        vf_encoder(VE_1 + i, cx - 55, 186, 110, 54);
    }
}
static void softkeys(void)
{
    const pad_t *P = &PAD[sel];
    const char *f[6] = { "LOAD", "INPUT", MODE_NAME[P->mode], P->rev ? "REV" : "FWD", "SAVE", keys_mel ? "KEYS MEL" : "KEYS PAD" };
    uint32_t on = (ov == OV_LOAD) | (ov == OV_INPUT) << 1 | (uint32_t)(P->rev != 0) << 3 | (uint32_t)(saving() != 0) << 4 | (uint32_t)(keys_mel != 0) << 5;
    if (ov == OV_LOAD) { f[5] = asking(SURE_KIT) ? "SURE?" : "FILL BANK"; on = (on & ~32u) | (uint32_t)(asking(SURE_KIT) != 0) << 5; }
    else if (shf() && !mpc) { f[4] = "SAVE ALL"; f[5] = "FULL"; on = (on & ~32u) | (uint32_t)(full_level != 0) << 5; }
    if (!ov && page == PG_CHOP) { f[0] = "ADD CUT"; f[1] = "DEL CUT"; f[2] = "AUTO"; on = (uint32_t)(!chop_manual) << 2 | (on & ~7u); }
    if (!ov && (page == PG_FX || page == PG_ENV)) {
        for (int i = 0; i < 6; i++) f[i] = "";
        on = 0;
        if (page == PG_FX && (fx_sub == FS_MIX || fx_sub == FS_SENDS)) { f[0] = "STOP"; f[1] = "SOLO"; on = (uint32_t)((mute_m ^ mute_want) >> trk_sel & 1u) | (uint32_t)trk_soloed() << 1; }
    } else if (!ov && page == PG_SEQ && seq_setup) {
        f[0] = (int)metro == 0 ? "METRO OFF" : (int)metro == 1 ? "METRO REC" : "METRO ON"; f[1] = launch_bar == 2 ? "FROM START" : launch_bar ? "AT THE BAR" : "AT ONCE"; f[2] = "TYPE"; f[3] = asking(SURE_CLEAR) ? "SURE?" : "CLR ALL"; f[4] = "COPY"; f[5] = "GROOVE";
        on = (uint32_t)asking(SURE_CLEAR) << 3;   /* (the settings say their state; lit keys looked held) */
    } else if (!ov && page == PG_SEQ && trk_in && auto_on) {
        f[0] = "ADD"; f[1] = "DELETE"; f[2] = "UNDO"; f[3] = asking(SURE_AUTO) ? "SURE?" : "CLEAR"; f[4] = "DONE"; f[5] = "SMOOTH";
        on = (uint32_t)asking(SURE_AUTO) << 3;
    } else if (!ov && page == PG_SEQ && trk_in && syn_on) {
        f[0] = "STEP"; f[1] = "SOLO"; f[2] = "UNDO"; f[3] = ss_on ? (asking(SURE_SND) ? "SURE?" : "SAVE") : "SAVE SND"; f[4] = "TYPE"; f[5] = asking(SURE_SYN) ? "SURE?" : "RELOAD";
        on = (uint32_t)(step_mode != 0) | (uint32_t)trk_soloed() << 1 | (uint32_t)(ss_on != 0) << 3 | (uint32_t)asking(SURE_SYN) << 5;
    } else if (!ov && page == PG_SEQ && trk_in && !step_mode && trk_cur_ok() >= 0) {
        f[0] = SCOPE_NAME[trk_scope]; f[1] = "QUANT"; f[2] = "UNDO"; f[3] = "COPY"; f[4] = "DONE"; f[5] = "DELETE";
        on = 1u;
    } else if (!ov && page == PG_SEQ && trk_in) {
        f[0] = "STEP"; f[1] = "SOLO"; f[2] = "UNDO"; f[3] = "CLR TRK"; f[4] = "TYPE"; f[5] = "QUANT ALL";
        on = (uint32_t)(step_mode != 0) | (uint32_t)trk_soloed() << 1;
    } else if (!ov && page == PG_SEQ) {
        f[0] = "STEP"; f[1] = "TRACKS"; f[2] = "UNDO"; f[3] = "CLR TRK"; f[4] = "SEQS"; f[5] = "ERASE";
        on = (uint32_t)(step_mode != 0) | (uint32_t)(mute_mode != 0) << 1 | (uint32_t)(seqs_mode != 0) << 4 | (uint32_t)(erase_held != 0) << 5;
    } else if (!ov && page == PG_SONG && prjpage) {
        for (int i = 0; i < 6; i++) f[i] = "";
        f[0] = "NEW"; f[1] = "COPY HERE"; f[2] = asking(SURE_PRJ) && !prj_browse ? "SURE?" : "CLEAR"; f[3] = "SAVE"; f[4] = "LOAD"; f[5] = "SAVE SET";
        on = (uint32_t)(asking(SURE_PRJ) && !prj_browse) << 2 | (uint32_t)(PF.on != 0) << 3 | (uint32_t)(prj_browse != 0) << 4;
        if (prj_browse) { for (int i = 0; i < 4; i++) f[i] = ""; f[5] = "KIT ONLY"; on = 1u << 4 | (uint32_t)(pf_kit != 0) << 5; }
    } else if (!ov && page == PG_SONG) {
        f[0] = "INSERT"; f[1] = "DELETE"; f[2] = ""; f[5] = "";
        f[3] = asking(SURE_RESAMPLE) ? "SURE?" : rs != RS_OFF && rsrc && !rec_export ? "STOP" : "RESMPL";
        f[4] = asking(SURE_EXPORT) ? "SURE?" : rs != RS_OFF && rsrc && rec_export ? "STOP" : "EXPORT";
        on = (uint32_t)((rs != RS_OFF && rsrc && !rec_export) || asking(SURE_RESAMPLE)) << 3 | (uint32_t)((rs != RS_OFF && rsrc && rec_export) || asking(SURE_EXPORT)) << 4;
    }
    vg_rect(0, 282, VIBE_SCREEN_W, 38, 0x0E1220);
    if (shf() && !mpc) {                         /* the SHIFT layer, marked: tapped = a line running out */
        uint32_t left = shift ? 1500u : 1500u - (ms_now - shift_tap);
        vg_rect(0, 282, (int)(VIBE_SCREEN_W * left / 1500u), 3, AMBER);
    }
    for (int i = 0; i < 6; i++) {
        int x = 40 + i * 80, lit = on >> i & 1u;
        vg_round(x - 37, 286, 74, 30, 5, lit ? AMBER : CELL2);
        vg_text(f[i], x, 293, VG_MED, lit ? 0x111214 : FG, VG_CENTER);
        vibe_label(VB_F1 + i, f[i]);
        vf_key(VB_F1 + i, x - 37, 286, 74, 30);
    }
    for (int i = 0; i < PG_N; i++) vibe_label(VB_K1 + i, PG_NAME[i]);
}
static void status_line(const char *s, uint32_t c) { vg_text(s, 240, 258, VG_SMALL, c, VG_CENTER); }
static void busy_line(void)
{
    char b[96], t[16];
    if (rs == RS_ARMED) { status_line(rsrc ? "RESAMPLE STARTS WITH THE NEXT PATTERN" : "WAITING FOR SOUND – PLAY SOMETHING", blink() ? RED : FG); return; }
    if (rs != RS_OFF && rsrc) { scopy(b, rec_export ? "EXPORTING " : "RESAMPLING ", sizeof b); fmt_time((float)W.n / SR, t); scat(b, t, sizeof b); if (rec_target) { scat(b, " / ", sizeof b); fmt_time((float)rec_target / SR, t); scat(b, t, sizeof b); } status_line(b, RED); return; }
    if (rs != RS_OFF) { scopy(b, "RECORDING PAD ", sizeof b); pad_name(rec_pad, t); scat(b, t, sizeof b); scat(b, "  ", sizeof b); fmt_time((float)W.n / SR, t); scat(b, t, sizeof b); status_line(b, RED); return; }
    if (ld_busy) { scopy(b, "LOADING ", sizeof b); scat(b, vg_itoa((int)(ld_progress() * 100), t), sizeof b); scat(b, " %", sizeof b); status_line(b, AMBER); return; }
    if (nlq) { status_line("BRINGING THE KIT BACK ...", AMBER); return; }
    if (SV.on) { status_line("SAVING ...", AMBER); return; }
}

static const sample_t *live_rec(void)            /* the recording as it grows, for the waveform */
{
    static sample_t T;
    if (rs != RS_REC && rs != RS_FULL) return 0;
    T = (sample_t){ W.base, W.n, W.pk_base, W.pk_n, SR, (uint8_t)W.ch, 1, 0, 0, 0 };
    return &T;
}

static void zoom_map(uint32_t a, uint32_t b, uint32_t v0, uint32_t v1, uint32_t col)   /* zoomed: where the view lies in the whole, a strip under the wave */
{
    if (b <= a || (v0 <= a && v1 >= b)) return;
    int x0 = 10 + (int)((uint64_t)(v0 - a) * 460u / (b - a)), x1 = 10 + (int)((uint64_t)(v1 - a) * 460u / (b - a));
    vg_rect(10, 175, 460, 3, CELL2); vg_rect(x0, 175, x1 - x0 < 2 ? 2 : x1 - x0, 3, col);
}
static void draw_sample(void)
{
    const pad_t *P = &PAD[sel]; int s = P->smp;
    const sample_t *R = live_rec();
    if (R && rec_pad == sel) {
        uint32_t span = (uint32_t)(4 * SR); while (span < R->frames) span *= 2;
        wave(R, 0, span, 10, 42, 460, 136, RED, 0, R->frames);
    } else if (s < 0) {
        vg_rect(10, 42, 460, 136, CELL);
        vg_text("EMPTY PAD", 240, 80, VG_BIG, MUTED, VG_CENTER);
        vg_text("hold REC + this pad and make a sound", 240, 118, VG_SMALL, DIM, VG_CENTER);
        vg_text("or F1 LOAD a WAV / MP3", 240, 136, VG_SMALL, DIM, VG_CENTER);
    } else {
        uint32_t v0, v1; view_of(s, &v0, &v1);
        wave(&SM[s], v0, v1, 10, 42, 460, 136, pad_rgb(sel), P->start, P->end);
        int xs = fx_of(P->start, v0, v1, 10, 460), xe = fx_of(P->end, v0, v1, 10, 460);
        if (xs >= 0) { vg_rect(xs, 42, 2, 136, GREEN); vg_tri((float)xs, 42, (float)xs + 9, 42, (float)xs, 51, GREEN); }
        if (xe >= 0) { vg_rect(xe - 2, 42, 2, 136, RED); vg_tri((float)xe, 42, (float)xe - 9, 42, (float)xe, 51, RED); }
        dg_v0 = v0; dg_v1 = v1;                   /* (2.3) a finger: the zoomed wave pushed, START and END taken by their lines */
        if (zoom_lv) drag_at(10, 42, 460, 136, DG_VIEW, 0);
        if (xs >= 0) drag_at(xs - 16, 42, 32, 136, DG_START, 0);
        if (xe >= 0) drag_at(xe - 16, 42, 32, 136, DG_END, 0);
        playheads(s, v0, v1, 10, 42, 460, 136);
        if (zoom_lv) { char t[16] = "ZOOM x"; char u[8]; scat(t, vg_itoa(1 << zoom_lv, u), sizeof t); vg_text(t, 464, 158, VG_BOLD, FG, VG_RIGHT); zoom_map(0, SM[s].frames, v0, v1, pad_rgb(sel)); }
        int beats; float now, orig = loop_bpm(P, &beats, &now);
        if (orig) loop_badge(now, orig, beats, 1);   /* a loop: how many bars, its tempo as it plays (and as it was, if pitched) */
    }
    static const char *const lab[4] = {"START", "END", "PITCH", "FINE"};
    char v[4][20]; char t[8];
    float rate = s >= 0 ? SM[s].rate : SR;
    fmt_time(P->start / rate, v[0]); fmt_time(P->end / rate, v[1]);
    scopy(v[2], P->pitch > 0 ? "+" : "", 20); scat(v[2], vg_itoa((int)P->pitch, t), 20);
    scopy(v[3], P->fine > 0 ? "+" : "", 20); scat(v[3], vg_ftoa(P->fine, P->fine == (float)(int)P->fine ? 0 : 1, t), 20); scat(v[3], " ct", 20);
    columns(lab, v, s >= 0 ? FG : MUTED);
}
static void draw_env(void)
{
    const pad_t *P = &PAD[sel]; int s = P->smp;
    /* the shape: attack, the sample's length (at its pitch), release */
    vg_rect(10, 42, 460, 136, CELL);
    float len = s >= 0 ? (float)(P->end - P->start) / SM[s].rate / vd_exp2((P->pitch + P->fine * 0.01f) / 12.0f) * 1000.0f : 500;
    float total = P->att + len + P->rel; if (total < 1) total = 1;
    float k = 440.0f / total, x0 = 20, xa = x0 + P->att * k, xh = xa + vd_maxf(len - P->att, 0) * k, xr = xh + P->rel * k;
    float top = 66, bot = 168; uint32_t c = PG_RGB[PG_ENV];
    vg_line(x0, bot, xa, top, 3, c);
    vg_line(xa, top, xh, top, 3, c);
    for (int i = 0; i < 16; i++) { float t0 = i / 16.0f, t1 = (i + 1) / 16.0f; vg_line(xh + (xr - xh) * t0, bot - (bot - top) * vd_exp2(-5 * t0), xh + (xr - xh) * t1, bot - (bot - top) * vd_exp2(-5 * t1), 3, c); }
    vg_text(P->mode == MODE_ONESHOT ? "1-SHOT: plays to the end" : P->mode == MODE_GATE ? "GATE: plays while held" : "LOOP: loops while held", 460, 48, VG_SMALL, DIM, VG_RIGHT);
    static const char *const lab[4] = {"ATTACK", "RELEASE", "GAIN", "MUTE GRP"};
    char v[4][20], t[16];
    scopy(v[0], vg_itoa((int)P->att, t), 20); scat(v[0], " ms", 20);
    scopy(v[1], vg_itoa((int)P->rel, t), 20); scat(v[1], " ms", 20);
    scopy(v[2], P->gain > 0 ? "+" : "", 20); scat(v[2], vg_ftoa(P->gain, 1, t), 20); scat(v[2], " dB", 20);
    if (P->choke) { scopy(v[3], "GROUP ", 20); scat(v[3], vg_itoa(P->choke, t), 20); } else scopy(v[3], "OFF", 20);
    columns(lab, v, s >= 0 ? FG : MUTED);
    { char b[48]; scopy(b, "A: PAN ", sizeof b);       /* (pan on A here – the 4th knob is the mute group) */
      if (P->pan > -0.025f && P->pan < 0.025f) scat(b, "C", sizeof b); else { scat(b, P->pan < 0 ? "L" : "R", sizeof b); scat(b, vg_itoa((int)(vd_absf(P->pan) * 100 + 0.5f), t), sizeof b); }
      if (P->choke) scat(b, " · MUTE GRP: pads of a group cut each other", sizeof b);
      vg_text(b, 20, 48, VG_SMALL, DIM, VG_LEFT); }
}
static void draw_chop(void)
{
    uint32_t a, b; int s = chop_region(&a, &b); uint32_t c = PG_RGB[PG_CHOP];
    uint32_t ra = a, rb = b;                     /* (the region; a .. b: what is shown, zoomed around the chosen cut) */
    int cc = chop_cur >= ncut ? ncut - 1 : chop_cur; if (cc < 0) cc = 0;   /* (2.1: the draw writes no model – the audio flow keeps the cuts, chop_watch) */
    if (s >= 0 && chop_zoom) {
        uint32_t w = (rb - ra) >> chop_zoom; if (w < 64) w = 64; if (w > rb - ra) w = rb - ra;
        uint32_t m = ncut ? cut[cc] : ra, v0 = m > ra + w / 2 ? m - w / 2 : ra; if (v0 + w > rb) v0 = rb - w;
        if (cv_fix && cv_cur == cc && cv_zoom == chop_zoom) { v0 = cv_a < ra ? ra : cv_a; if (v0 + w > rb) v0 = rb - w; }   /* (2.3: held under a finger) */
        a = v0; b = v0 + w;
    }
    if (s >= 0) { dg_v0 = a; dg_v1 = b; if (chop_zoom) drag_at(10, 42, 460, 136, DG_CVIEW, cc); }
    if (s < 0) {
        vg_rect(10, 42, 460, 136, CELL);
        vg_text("NOTHING TO CHOP YET", 240, 86, VG_BIG, MUTED, VG_CENTER);
        vg_text("sample or load something on a pad, then K4 again", 240, 124, VG_SMALL, DIM, VG_CENTER);
    } else {
        wave(&SM[s], a, b, 10, 42, 460, 136, c, a, b);
        for (int i = 0; i < ncut; i++) {
            int x = fx_of(cut[i], a, b, 10, 460); if (x < 0) continue;
            int on = chop_live() && CS.base + i == sel, cur = i == cc;
            hit_at(x - 6, 42, 12, 136, HK_CUT, i);
            if (i) drag_at(x - 14, 42, 28, 136, DG_CUT, i);   /* (the first one is the start) */
            vg_rect(x, 42, cur ? 2 : on ? 2 : 1, 136, cur ? AMBER : on ? FG : vg_mix(CELL, FG, 0.6f));
            if (cur) vg_tri((float)x - 5, (float)42, (float)x + 6, (float)42, (float)x, (float)50, AMBER);   /* (the cut DATA points at) */
            char t[4]; vg_text(vg_itoa(i + 1, t), x + 3, 52, VG_SMALL, cur ? AMBER : on ? FG : DIM, VG_LEFT);
        }
        playheads(s, a, b, 10, 42, 460, 136);
        zoom_map(ra, rb, a, b, c);
        { int beats; float now, orig = loop_bpm_of(s, ra, rb, 0, &beats, &now); if (orig) loop_badge(now, orig, beats, 0); }   /* (what is chopped: a loop's tempo) */
        if (!chop_live()) { vg_round(150, 146, 180, 26, 6, c); vg_text("ENTER / K4 = CHOP!", 240, 151, VG_MED, 0x111214, VG_CENTER); }
    }
    static const char *const lab[4] = {"MODE", "SLICES", "SENS", "ZOOM"};
    char v[4][20], t[8];
    scopy(v[0], CHOP_NAME[(int)chop_mode], 20); scopy(v[1], vg_itoa((int)chop_n, t), 20);
    scopy(v[3], "x", 20); scat(v[3], vg_itoa(1 << chop_zoom, t), 20);
    if ((int)chop_mode == CH_HITS) { scopy(v[2], vg_itoa((int)chop_sens, t), 20); scat(v[2], " %", 20); } else scopy(v[2], "-", 20);
    columns(lab, v, s >= 0 ? FG : MUTED);
    if (s >= 0 && ((int)chop_mode == CH_HITS || chop_manual)) { char m[40]; scopy(m, vg_itoa(ncut, t), sizeof m); scat(m, ncut == 1 ? " slice" : " slices", sizeof m); if (chop_manual) scat(m, " · BY HAND", sizeof m); int w = vg_text_width(m, VG_BOLD) + 12; vg_round(466 - w, 46, w, 20, 5, 0x0B0E16); vg_text(m, 460, 48, VG_BOLD, chop_manual ? AMBER : FG, VG_RIGHT); }
    if (s >= 0 && ncut && rs == RS_OFF && !ld_busy && !nlq && !SV.on) {   /* the chosen cut: where it is */
        char m[80], tm[16]; scopy(m, "CUT ", sizeof m); scat(m, vg_itoa(cc + 1, t), sizeof m); scat(m, " AT ", sizeof m);
        fmt_time((float)(cut[cc] - ra) / (float)SM[s].rate, tm); scat(m, tm, sizeof m);
        scat(m, cc ? (mpc ? " · B = MOVE (SHIFT: FINE) · F1 ADD · F2 DEL · ENTER = TO THE PADS" : " · A = MOVE (SHIFT: FINE) · F1 ADD · F2 DEL") : " · DATA = THE NEXT CUT · F1 ADDS ONE · ENTER = TO THE PADS", sizeof m);
        status_line(m, chop_manual ? AMBER : c);
    }
}
/* ---- SEQ: 16 blocks = 16 tracks (MPC): each records any pad, loops on its own length, shows what lies in it -------- */
static int trk_main(int t, int *kinds)           /* the sound a track uses most (its name and colour), how many sounds it has */
{
    static uint16_t cnt[NSLOT]; for (int s = 0; s < NSLOT; s++) cnt[s] = 0;
    const pat_t *P = &PAT[pat]; for (int j = 0; j < P->n; j++) if (P->ev[j].trk == t) cnt[P->ev[j].slot]++;
    int best = -1, k = 0; for (int s = 0; s < NSLOT; s++) if (cnt[s]) { k++; if (best < 0 || cnt[s] > cnt[best]) best = s; }
    *kinds = k; return best;
}
static void draw_seq_strip(int y)                /* SEQ 1-16 across the top: the one playing, the one next, the empty ones dim */
{
    uint32_t c = PG_RGB[PG_SEQ];
    for (int i = 0; i < NPAT; i++) {
        int x = 10 + i * 460 / NPAT, w = 460 / NPAT - 2, cur = i == pat, nx = i == pat_next, has = PAT[i].n > 0;
        vg_round(x, y, w, 15, 3, nx && blink() ? AMBER : cur ? c : has ? vg_mix(CELL, c, 0.35f) : CELL);
        hit_at(x, y - 1, w + 2, 17, HK_SEQ, i);
        if (seq_edit && i == seq_pick) vg_frame(x - 1, y - 1, w + 2, 17, 2, FG);   /* (where DATA points – press: it comes) */
        char t[4]; vg_text(vg_itoa(i + 1, t), x + w / 2, y, VG_SMALL, cur || (nx && blink()) ? 0x111214 : has ? FG : MUTED, VG_CENTER);
    }
}
static void tick_str(int tick, char *b, int n)   /* "1.2.3" = bar.beat.16th (+ ticks off the grid) */
{
    char t[8]; scopy(b, vg_itoa(tick / (4 * PPQ) + 1, t), n); scat(b, ".", n); scat(b, vg_itoa(tick % (4 * PPQ) / PPQ + 1, t), n);
    scat(b, ".", n); scat(b, vg_itoa(tick % PPQ / (PPQ / 4) + 1, t), n);
    if (tick % (PPQ / 4)) { scat(b, "+", n); scat(b, vg_itoa(tick % (PPQ / 4), t), n); }
}
static void len_str(int len, char *b, int n)    /* a note's length: "1/16", "3/32", "2 BARS" (off the 64ths: in 16ths) */
{
    char t[16];
    if (len % (4 * PPQ) == 0) { scopy(b, vg_itoa(len / (4 * PPQ), t), n); scat(b, len == 4 * PPQ ? " BAR" : " BARS", n); return; }
    if (len % (PPQ / 16)) { scopy(b, vg_ftoa(len / (float)(PPQ / 4), 2, t), n); scat(b, "/16", n); return; }
    int a = len / (PPQ / 16), q = 64; while (!(a & 1) && q > 1) { a >>= 1; q >>= 1; }
    scopy(b, vg_itoa(a, t), n); scat(b, "/", n); scat(b, vg_itoa(q, t), n);
}
/* the track page (JJOS-like): the track's notes on a time line, a lane per sound, bar and beat lines, the playhead;
 * DATA walks the notes, A moves one, B its velocity · below: BARS and the track's channel */
static void draw_auto(void)                      /* the track page's AUTO: the knobs on the left, the chosen one's line over the loop */
{
    static int idx[MAXAP]; const pat_t *Pt = &PAT[pat]; uint32_t c = PG_RGB[PG_SEQ]; int t = trk_sel, bars = Pt->bars[t], Lt = trk_len(pat, t);
    const int X0 = 64, X1 = 470, Y0 = 66, Y1 = 180, W = X1 - X0, H = Y1 - Y0; char b[96], tt[16];
    float lo = AP_LO[auto_prm], hi = AP_HI[auto_prm]; int n = auto_list(idx), cur = auto_ok();
    scopy(b, "TRACK T", sizeof b); scat(b, vg_itoa(t + 1, tt), sizeof b); scat(b, " · AUTO · ", sizeof b); scat(b, AP_NAME[auto_prm], sizeof b);
    vg_text(b, 12, 43, VG_MED, GREEN, VG_LEFT);
    scopy(b, vg_itoa(n, tt), sizeof b); scat(b, n == 1 ? " POINT" : " POINTS", sizeof b); if (recording) scat(b, " · REC", sizeof b);
    vg_text(b, 468, 43, VG_MED, recording && blink() ? RED : DIM, VG_RIGHT);
    for (int k = 0; k < bars; k++) vg_text(vg_itoa(k + 1, tt), X0 + k * W / bars + 3, 54, VG_SMALL, DIM, VG_LEFT);
    vg_rect(10, Y0, 460, H, 0x0B0E16);
    for (int k = 0; k <= bars * 4; k++) { int x = X0 + k * W / (bars * 4); if (x >= X1) x = X1 - 1; vg_rect(x, Y0, 1, H, k % 4 ? SEP : vg_mix(SEP, FG, 0.35f)); }
    for (int k = 0; k < AP_N; k++) {             /* the knobs: the chosen one lit, a dot where there is a line */
        int y = Y0 + k * H / AP_N; uint32_t kc = k == auto_prm ? AMBER : ap_has(pat, t, k) ? FG : MUTED;
        if (k == auto_prm) vg_rect(10, y, X0 - 12, H / AP_N, vg_mix(CELL, AMBER, 0.25f));
        vg_text(AP_NAME[k], 14, y + 4, VG_SMALL, kc, VG_LEFT);
    }
    #define AY(v) (Y1 - 3 - (int)(((v) - lo) / (hi - lo) * (H - 6)))
    if (lo < 0) vg_rect(X0, AY(0), W, 1, vg_mix(SEP, FG, 0.25f));   /* (FILTER, PAN: the middle = off / centre) */
    if (!n) {
        float v = *ch_field((chan_t *)&CH[t], auto_prm); int y = AY(v);
        for (int x = X0; x < X1; x += 8) vg_rect(x, y, 4, 1, DIM);
        vg_text("NO POINTS – F1 ADDS ONE", 260, Y0 + 26, VG_MED, MUTED, VG_CENTER);
        vg_text("or REC and turn the knob: it is recorded", 260, Y0 + 52, VG_SMALL, DIM, VG_CENTER);
    } else {
        int px = -1, py = 0;
        for (int x = X0; x <= X1; x += 2) {      /* the line, as it plays */
            float v; ap_at(pat, t, auto_prm, (double)(x - X0) * Lt / W, &v); int y = AY(v);
            if (px >= 0) vg_line(px, py, x, y, 2, c); px = x; py = y;
        }
        for (int k = 0; k < n; k++) {            /* the points */
            const ap_t *A = &Pt->ap[idx[k]]; int x = X0 + (int)((long long)A->tick * W / Lt), y = AY(A->v);
            vg_rect(x - 2, y - 2, 5, 5, idx[k] == cur ? AMBER : FG);
            if (idx[k] == cur) vg_frame(x - 5, y - 5, 11, 11, 2, blink() ? FG : AMBER);
        }
    }
    #undef AY
    if (playing) vg_rect(X0 + (int)(trk_pos(t) * W / Lt), Y0, 1, H, recording ? RED : FG);
    static const char *const lab[4] = {"KNOB", "VALUE", "WHEN", "GRID"}; char v[4][20];
    scopy(v[0], AP_NAME[auto_prm], 20);
    if (cur >= 0) { ap_str(auto_prm, Pt->ap[cur].v, v[1], 20); tick_str(Pt->ap[cur].tick, v[2], 20); }
    else { ap_str(auto_prm, *ch_field((chan_t *)&CH[t], auto_prm), v[1], 20); scopy(v[2], "-", 20); }
    scopy(v[3], Q_NAME[grid_i()], 20);
    columns(lab, v, cur >= 0 ? AMBER : FG);
    if (rs == RS_OFF && !ld_busy && !nlq && !SV.on)
        status_line(recording ? "REC: TURN THE KNOB – IT IS RECORDED (FX TRACK: DELAY, PAN TOO)" : "DATA = A POINT · A = WHEN · 2 = HOW MUCH · 1 = KNOB · RETURN = THE NOTES", recording ? RED : c);
}
static void draw_synth(void)                     /* the track page's SYNTH view: the program, a page of four of its sound, the notes over the loop */
{
    uint32_t c = PG_RGB[PG_SEQ]; int t = trk_sel, muted = (int)(mute_m >> t & 1u);
    char b[96], tt[24];
    scopy(b, "TRACK T", sizeof b); scat(b, vg_itoa(t + 1, tt), sizeof b);
    if (!trk_synth(t)) {
        scat(b, " · NOT A SYNTH", sizeof b); vg_text(b, 12, 43, VG_MED, GREEN, VG_LEFT);
        vg_text("TRACK page: knob 4 TYPE = SYNTH", 240, 110, VG_BIG, MUTED, VG_CENTER);
        return;
    }
    const tob_t *O = &TOB[t]; int part = obv_part(t);
    scat(b, " · SYNTH · ", sizeof b); scat(b, vg_itoa(O->prog + 1, tt), sizeof b); scat(b, " ", sizeof b); prog_name(O->prog, tt, sizeof tt); scat(b, tt, sizeof b);
    if (syn_edited(t)) scat(b, " *", sizeof b);         /* (its own sound: turned from the program) */
    if (trk_soloed()) scat(b, " · SOLO", sizeof b); else if (muted) scat(b, " · STOPPED", sizeof b);
    if (recording) scat(b, " · REC", sizeof b);
    vg_text(b, 12, 43, VG_MED, part < 0 ? MUTED : GREEN, VG_LEFT);
    int ids[4], np = ob_npage(); const char *ttl = ob_page(syn_pg, ids);
    if (!ss_on) {                                /* (2.6, Sven: "show the pages more clearly") every page by its name, two rows, the open one filled: DATA steps, a tap takes one */
        int per = (np + 1) / 2;
        for (int i = 0; i < np; i++) {
            int ids2[4], r = i / per, k = i % per, x = 10 + k * 460 / per, w = 460 / per - 3, y = 60 + r * 20, on = i == syn_pg;
            vg_round(x, y, w, 17, 4, on ? c : CELL2);
            vg_text(ob_page(i, ids2), x + w / 2, y + 3, VG_SMALL, on ? 0x111214 : 0xC4CBDA, VG_CENTER);
            hit_at(x, y - 1, w + 3, 20, HK_SPAGE, i);
        }
    } else vg_text(ttl, 240, 70, VG_BOLD, FG, VG_CENTER);
    if (ss_on) {                                 /* SAVE SOUND: the place and the name, the letter being edited underlined */
        char nm[16], v4[4][20]; int prog = ob_nprog() + ss_slot;
        vg_rect(10, 92, 460, 86, 0x0B0E16);
        scopy(b, "SAVE AS ", sizeof b); scat(b, vg_itoa(prog + 1, tt), sizeof b); vg_text(b, 240, 98, VG_SMALL, DIM, VG_CENTER);
        vg_text(ss_name, 240, 110, VG_BIG, FG, VG_CENTER);   /* (above the messages, which sit lower) */
        if (ss_at >= 0 && ms_now - name_t < 8000u) {
            char pre[16]; scopy(pre, ss_name, sizeof pre); if (ss_at < (int)sizeof pre) pre[ss_at] = 0;
            int x = 240 - vg_text_width(ss_name, VG_BIG) / 2 + vg_text_width(pre, VG_BIG), w = 14;
            if (ss_at < (int)slen(ss_name)) { char one[2] = { ss_name[ss_at], 0 }; w = vg_text_width(one, VG_BIG); if (w < 8) w = 14; }
            vg_rect(x, 140, w, 2, blink() ? AMBER : CELL);
        }
        static const char *const SL[4] = {"PLACE", "WHERE", "LETTER", 0};
        scopy(v4[0], vg_itoa(prog + 1, tt), 20); scat(v4[0], USND.used[ss_slot] ? " " : " FREE", 20);
        if (USND.used[ss_slot]) { scopy(nm, USND.name[ss_slot], sizeof nm); nm[6] = 0; scat(v4[0], nm, 20); }
        int at = ss_at < 0 ? (int)slen(ss_name) : ss_at; scopy(v4[1], vg_itoa(at + 1, tt), 20);
        v4[2][0] = at < (int)slen(ss_name) && ss_name[at] != ' ' ? ss_name[at] : '_'; v4[2][1] = 0; v4[3][0] = 0;
        columns(SL, v4, FG);
        if (rs == RS_OFF && !ld_busy && !nlq && !SV.on)
            status_line(USND.used[ss_slot] && prog != O->prog ? "F4 = SAVE – REPLACES THIS ONE · RETURN = NOT SAVED" : "F4 = SAVE · RETURN = NOT SAVED · IN EVERY PROJECT", c);
        return;
    }
    /* (2.6) the four knobs as OberVave draws them: a dial each, its arc the value */
    for (int i = 0; i < 4; i++) {
        if (ids[i] < 0) continue;
        int mx = ob_param_max(ids[i]), val = ids[i] == OB_PROG ? O->prog : syn_val(t, ids[i]), cx = 10 + i * 115 + 57, cy = 142, r = 30;
        float v = mx > 0 ? (float)val / (float)mx : 0, px = 0, py = 0; if (v > 1) v = 1;
        uint32_t dc = part < 0 ? MUTED : c;
        for (int k = 0; k <= 40; k++) {
            float u = k / 40.0f, an = 0.625f - 0.75f * u, x = cx + vd_sin(wrap1(an + 0.25f)) * r, y = cy - vd_sin(wrap1(an)) * r;
            if (k) vg_line(px, py, x, y, 4.0f, u <= v ? dc : CELL2);
            px = x; py = y;
        }
        float an = 0.625f - 0.75f * v;
        vg_circle((float)cx, (float)cy, r - 9.0f, CELL2);
        vg_line((float)cx, (float)cy, cx + vd_sin(wrap1(an + 0.25f)) * (r - 11), cy - vd_sin(wrap1(an)) * (r - 11), 3.0f, FG);
        vf_encoder(VE_1 + i, cx - 55, 104, 110, 78);
    }
    /* the four knobs */
    const char *lab[4]; char v[4][20];
    for (int i = 0; i < 4; i++) {
        lab[i] = ids[i] < 0 ? 0 : ob_param_name(ids[i]); v[i][0] = 0;
        if (ids[i] == OB_PROG) { prog_name(O->prog, v[i], 11); }
        else if (ids[i] >= 0) ob_param_text(ids[i], syn_val(t, ids[i]), v[i], 20);
    }
    columns(lab, v, part < 0 ? MUTED : FG);
    if (rs == RS_OFF && !ld_busy && !nlq && !SV.on)
        status_line(part < 0 ? "4 SYNTH TRACKS AT MOST – THIS ONE STAYS SILENT" : step_mode ? "STEP: TAP = ON / OFF · F1 = LIVE" : mpc ? "DATA = THE PAGE · B = THE TRACK · KEYS AND PADS PLAY · REC = RECORD" : "DATA = THE PAGE · A = THE TRACK · B = THE MARKED KNOB · KEYS PLAY", part < 0 ? RED : recording ? RED : c);
}
static void draw_trk(void)
{
    if (auto_on) { draw_auto(); return; }
    if (syn_on) { draw_synth(); return; }
    const pat_t *Pt = &PAT[pat]; uint32_t c = PG_RGB[PG_SEQ]; int t = trk_sel, muted = (int)(mute_m >> t & 1u), smp = ttype[t] == TT_SAMPLE;
    int bars = PAT[pat].bars[t], Lt = trk_len(pat, t); char b[96], tt[16];
    const int X0 = 64, X1 = 470, Y0 = 66, Y1 = 180, W = X1 - X0, H = Y1 - Y0;
    int kinds = 1, m = smp || ttype[t] == TT_LEVELS ? tslot[t] : trk_main(t, &kinds); uint32_t tc = m >= 0 ? pad_rgb(m) : MUTED;
    scopy(b, "TRACK T", sizeof b); scat(b, vg_itoa(t + 1, tt), sizeof b); scat(b, smp ? " · SAMPLE" : ttype[t] == TT_LEVELS ? " · 16 LEVELS" : ttype[t] == TT_MIDI ? (TOB[t].dest ? " · SYNTH" : " · MIDI OUT") : " · SEQUENCE", sizeof b);
    if (trk_synth(t)) { scat(b, " · ", sizeof b); prog_name(TOB[t].prog, tt, sizeof tt); scat(b, tt, sizeof b); }
    else if (m >= 0 && PAD[m].smp >= 0) { scat(b, " · ", sizeof b); scat(b, PAD[m].name, sizeof b); if (!smp && kinds > 1) { scat(b, " +", sizeof b); scat(b, vg_itoa(kinds - 1, tt), sizeof b); } }
    vg_text(b, 12, 43, VG_MED, GREEN, VG_LEFT);
    scopy(b, vg_itoa(bars, tt), sizeof b); scat(b, bars > 1 ? " BARS" : " BAR", sizeof b);
    if (trk_soloed()) scat(b, " · SOLO", sizeof b); else if (muted) scat(b, " · STOPPED", sizeof b);
    { int a = 0; for (int k = 0; k < AP_N; k++) a |= ap_has(pat, t, k); if (a) scat(b, " · AUTO", sizeof b); }
    if (recording) scat(b, " · REC", sizeof b);
    int nsel = trk_cur_ok() >= 0 ? trk_nsel() : 0;
    if (nsel && !recording) { scopy(b, vg_itoa(nsel, tt), sizeof b); scat(b, nsel == 1 ? " NOTE" : " NOTES", sizeof b); if (!step_held) { scat(b, " · ", sizeof b); scat(b, SCOPE_NAME[trk_scope], sizeof b); } }
    vg_text(b, 468, 43, VG_MED, recording && blink() ? RED : nsel && !recording ? AMBER : muted ? RED : DIM, VG_RIGHT);
    if (smp) {                                   /* a SAMPLE track: its pad's sound, large */
        vg_rect(10, Y0 - 12, 460, H + 12, 0x0B0E16);
        if (PAD[m].smp >= 0) { const pad_t *Q = &PAD[m]; wave(&SM[Q->smp], Q->start, Q->end, 14, Y0 - 8, 452, H + 4, muted ? MUTED : tc, Q->start, Q->end); playheads(Q->smp, Q->start, Q->end, 14, Y0 - 8, 452, H + 4); }
        else vg_text("ITS PAD IS EMPTY", 240, Y0 + 40, VG_BIG, MUTED, VG_CENTER);
    } else {
        int lane[8], nl = 0; static uint16_t cnt[NSLOT];
        for (int s = 0; s < NSLOT; s++) cnt[s] = 0;
        for (int j = 0; j < Pt->n; j++) if (Pt->ev[j].trk == t) cnt[Pt->ev[j].slot]++;
        for (; nl < 8; nl++) {                   /* the lanes: the sounds in it, the most used first */
            int best = -1; for (int s = 0; s < NSLOT; s++) if (cnt[s] && (best < 0 || cnt[s] > cnt[best])) best = s;
            if (best < 0) break; lane[nl] = best; cnt[best] = 0;
        }
        for (int k = 0; k <= bars * 4; k++) {    /* the bars (numbered) and the beats */
            int x = X0 + k * W / (bars * 4);
            if (k % 4 == 0 && k < bars * 4) vg_text(vg_itoa(k / 4 + 1, tt), x + 3, 54, VG_SMALL, DIM, VG_LEFT);
        }
        vg_rect(10, Y0, 460, H, 0x0B0E16);
        if (step_mode) vg_rect(X0 + step_bar * W / bars, Y0, W / bars, H, vg_mix(0x0B0E16, c, 0.18f));   /* (STEP: the bar the pads are) */
        for (int k = 0; k <= bars * 4; k++) { int x = X0 + k * W / (bars * 4); if (x >= X1) x = X1 - 1; vg_rect(x, Y0, 1, H, k % 4 ? SEP : vg_mix(SEP, FG, 0.35f)); }
        int lh = nl ? H / nl : H;
        for (int l = 0; l < nl; l++) {           /* each lane: the pad and its name on the left, a line under it */
            int y = Y0 + l * lh, s = lane[l]; uint32_t pc = pad_rgb(s);
            if (l) vg_rect(10, y, 460, 1, SEP);
            if (step_mode && s == sel) vg_rect(10, y, X0 - 12, lh, vg_mix(CELL, pc, 0.3f));
            pad_name(s, tt); vg_text(tt, 14, y + 2, VG_SMALL, muted ? MUTED : pc, VG_LEFT);
            if (lh >= 26) { char n[8]; scopy(n, PAD[s].smp >= 0 ? PAD[s].name : "?", 7); vg_text(n, 14, y + 13, VG_SMALL, muted ? MUTED : FG, VG_LEFT); }
        }
        int cur = trk_cur_ok();
        for (int j = 0; j < Pt->n; j++) {        /* the notes: where, how long, how hard (the height) */
            const ev_t *E = &Pt->ev[j]; if (E->trk != t || E->tick >= Lt) continue;
            int l = 0; while (l < nl && lane[l] != E->slot) l++; if (l >= nl) continue;
            int ex = X0 + (int)((long long)E->tick * W / Lt), ew = (int)((long long)E->len * W / Lt), eh = lh / 3 + E->vel * (lh - lh / 3 - 3) / 127, ly = Y0 + l * lh;
            if (!E->note && PAD[E->slot].mode == MODE_ONESHOT) ew = 3;   /* (a one-shot: a hit, its length does nothing) */
            if (ew < 3) ew = 3; if (ex + ew > X1) ew = X1 - ex;
            uint32_t ec = pad_rgb(E->slot); if (E->note) ec = vg_mix(ec, 0xFFFFFF, 0.4f); if (muted) ec = vg_mix(CELL, MUTED, 0.6f);
            vg_rect(ex, ly + lh - 1 - eh, ew, eh, ec);
            hit_at(ex - 3, ly, ew + 6, lh, HK_NOTE, j);
            if (j == cur) vg_frame(ex - 2, ly + 1, ew + 4, lh - 2, 2, blink() ? FG : AMBER);
            else if (E->flags & EVF_SEL) vg_frame(ex - 2, ly + 1, ew + 4, lh - 2, 1, AMBER);   /* (selected with it) */
        }
        if (playing) vg_rect(X0 + (int)(trk_pos(t) * W / Lt), Y0, 1, H, recording ? RED : FG);
        if (!nl) {
            vg_text("NOTHING IN IT YET", 240, Y0 + 30, VG_BIG, MUTED, VG_CENTER);
            vg_text("SHIFT + PLAY records the pads into it · F1 STEP: pad = a step", 240, Y0 + 66, VG_SMALL, DIM, VG_CENTER);
        }
    }
    static const char *const lab[4] = {"BARS", "VOL", "FILTER", "TYPE"}, *const nlab[4] = {"LENGTH", "VELOCITY", "SOUND", "GRID"};
    const chan_t *C = &CHE[t]; char v[4][20];   /* (as heard: the automation in it) */
    if (nsel) {                                  /* notes selected: the knobs are theirs (the values of the one DATA points at) */
        const ev_t *E = &Pt->ev[trk_cur];
        len_str(E->len, v[0], 20); scopy(v[1], vg_itoa(E->vel, tt), 20); pad_name(E->slot, v[2]); scopy(v[3], (int)quant ? Q_NAME[(int)quant] : "1/16", 20);
        columns(nlab, v, AMBER);
    } else {
        scopy(v[0], vg_itoa(bars, tt), 20);
        scopy(v[1], C->vol > 0 ? "+" : "", 20); scat(v[1], vg_ftoa(C->vol, 1, tt), 20); scat(v[1], " dB", 20);
        if (C->cut > -0.02f && C->cut < 0.02f) scopy(v[2], "OFF", 20); else { scopy(v[2], C->cut < 0 ? "LP " : "HP ", 20); scat(v[2], vg_itoa((int)(vd_absf(C->cut) * 100 + 0.5f), tt), 20); }
        scopy(v[3], TT_LABEL[trk_type_now(t)], 20);
        columns(lab, v, FG);
    }
    if (rs == RS_OFF && !ld_busy && !nlq && !SV.on) {
        int cur = trk_cur_ok();
        if (cur >= 0) {                          /* the note DATA points at */
            const ev_t *E = &Pt->ev[cur]; char p[16]; tick_str(E->tick, p, sizeof p);
            pad_name(E->slot, tt); scopy(b, tt, sizeof b); if (PAD[E->slot].smp >= 0) { scat(b, " ", sizeof b); scat(b, PAD[E->slot].name, sizeof b); }
            if (E->note) { scat(b, " KEY ", sizeof b); scat(b, vg_itoa(E->note, tt), sizeof b); }
            scat(b, " · AT ", sizeof b); scat(b, p, sizeof b);
            if (step_held) scat(b, " · A = MOVE · LET GO UNTOUCHED = CLEAR", sizeof b);
            else scat(b, nsel > 1 ? " · A = MOVE ALL · F1 = WIDER · RETURN = DONE" : " · A = MOVE · F1 = WIDER · RETURN = DONE", sizeof b);
            status_line(b, AMBER);
        } else if (step_mode) { scopy(b, "STEP: TAP = ON/OFF · HOLD + KNOB = EDIT · BAR ", sizeof b); scat(b, vg_itoa(step_bar + 1, tt), sizeof b); scat(b, " (DATA) · ", sizeof b); pad_name(sel, tt); scat(b, tt, sizeof b); status_line(b, c); }
        else status_line(smp ? "THE PADS PLAY · F5 TYPE = A SEQUENCE INSTEAD · K5 = AUTO · RETURN = THE 16 TRACKS" : trk_synth(t) ? "DATA = A NOTE · K5 = ITS SYNTH PAGE · REC = RECORD · RETURN = THE 16 TRACKS" : ttype[t] == TT_LEVELS ? "THE PADS = ITS SOUND IN 16 SEMITONES · REC = RECORD · DATA = A NOTE" : "DATA = A NOTE · PADS PLAY INTO IT · REC = RECORD · RETURN = THE 16 TRACKS", recording ? RED : c);
    }
}
static void draw_seq(void)
{
    const pat_t *Pt = &PAT[pat]; uint32_t c = PG_RGB[PG_SEQ];
    if (trk_in) { draw_trk(); return; }
    draw_seq_strip(44);
    if (seq_field) vg_frame(8, 42, 464, 19, 2, seq_edit ? AMBER : FG);   /* (the cursor on the SEQ field; amber: DATA chooses) */
    for (int i = 0; i < NTRK; i++) {
        int x = 10 + (i % 4) * 115, y = 61 + (i / 4) * 48, w = 111, h = 45;
        char t[16];
        hit_at(x, y, w + 4, h + 3, step_mode ? HK_PAD : HK_TRK, i);   /* (a click: STEP its step · else select, again = its pad) */
        if (step_mode) {                         /* STEP: the blocks are the 16 steps of a bar of the track, for the selected sound */
            int on = step_on(i, sel), here = playing && (int)(trk_pos(trk_sel) / (PPQ / 4)) == step_bar * 16 + i;
            vg_round(x, y, w, h, 5, on ? pad_rgb(sel) : i % 4 ? CELL : CELL2);
            if (here) vg_frame(x, y, w, h, 2, FG);
            vg_text(vg_itoa(i + 1, t), x + 8, y + 6, VG_SMALL, on ? 0x111214 : DIM, VG_LEFT);
            continue;
        }
        int muted = (int)(mute_m >> i & 1u), pend = (int)(mute_want >> i & 1u);
        if (ttype[i] == TT_SAMPLE) {             /* a SAMPLE track: its pad's waveform, a play mark – pressed in TRACKS mode it plays */
            int sl = tslot[i], has = PAD[sl].smp >= 0, hot = 0; uint32_t pc = has ? pad_rgb(sl) : MUTED;
            for (int k = 0; k < NVOICE; k++) if (VO[k].on && VO[k].trk == i) hot = 1;
            vg_round(x, y, w, h, 5, muted ? CELL : hot ? vg_mix(CELL, pc, 0.5f) : vg_mix(CELL, pc, 0.22f));
            vg_frame(x, y, w, h, 1, muted ? CELL2 : pc);
            if (i == trk_sel) vg_frame(x, y, w, h, 2, seq_field ? vg_mix(CELL, FG, 0.4f) : FG);
            trk_state(x, y, w, h, muted || !has, pend);   /* (an empty one plays nothing: no strip) */
            scopy(t, "T", sizeof t); scat(t, vg_itoa(i + 1, t + 8), sizeof t);
            vg_text(t, x + 6, y + 4, VG_SMALL, muted ? MUTED : pc, VG_LEFT);
            char n[16]; scopy(n, has ? PAD[sl].name : "-", 7); vg_text(n, x + 30, y + 4, VG_SMALL, muted ? MUTED : FG, VG_LEFT);
            if (pend) vg_text(muted ? "START" : "STOP", x + w - 6, y + 4, VG_SMALL, FG, VG_RIGHT);
            else if (muted) vg_text("OFF", x + w - 6, y + 4, VG_SMALL, vg_mix(CELL, RED, 0.75f), VG_RIGHT);
            else if (PAD[sl].choke) { scopy(t, "G", sizeof t); scat(t, vg_itoa(PAD[sl].choke, t + 8), sizeof t); vg_text(t, x + w - 6, y + 4, VG_SMALL, AMBER, VG_RIGHT); }
            else vg_text("SMP", x + w - 6, y + 4, VG_SMALL, DIM, VG_RIGHT);
            vg_tri((float)x + 7, (float)y + 22, (float)x + 17, (float)y + 30, (float)x + 7, (float)y + 38, muted ? MUTED : pc);
            if (has) { const pad_t *Q = &PAD[sl]; wave(&SM[Q->smp], Q->start, Q->end, x + 22, y + 20, w - 27, 20, muted ? MUTED : pc, Q->start, Q->end); }
            continue;
        }
        int kinds, m = trk_main(i, &kinds);
        int Lt = trk_len(pat, i), hot = 0;
        uint32_t tc = m >= 0 ? pad_rgb(m) : MUTED;
        if (m >= 0) for (int j = 0; j < Pt->n && !hot; j++) if (Pt->ev[j].trk == i && pad_hot[Pt->ev[j].slot]) hot = 1;
        vg_round(x, y, w, h, 5, hot && !muted ? vg_mix(CELL, tc, 0.4f) : m >= 0 ? vg_mix(CELL, tc, muted ? 0.04f : 0.14f) : CELL);
        if (i == trk_sel) vg_frame(x, y, w, h, 2, recording && blink() ? RED : seq_field ? vg_mix(CELL, FG, 0.4f) : FG);
        trk_state(x, y, w, h, muted || (m < 0 && !trk_synth(i) && ttype[i] != TT_MIDI), pend);   /* (plays · stopped · BAR: waits for the bar to start / to stop) */
        scopy(t, "T", sizeof t); scat(t, vg_itoa(i + 1, t + 8), sizeof t);
        vg_text(t, x + 6, y + 4, VG_SMALL, muted ? MUTED : m >= 0 ? tc : DIM, VG_LEFT);
        char n[24] = "";
        if (trk_synth(i)) prog_name(TOB[i].prog, n, 8);   /* (a SYNTH track: its program) */
        else if (m >= 0) { scopy(n, PAD[m].smp >= 0 ? PAD[m].name : "?", kinds > 1 ? 6 : ttype[i] == TT_MIDI ? 7 : 9); if (kinds > 1) { scat(n, " +", sizeof n); scat(n, vg_itoa(kinds - 1, t), sizeof n); } }
        vg_text(n, x + 30, y + 4, VG_SMALL, muted ? MUTED : FG, VG_LEFT);
        if (pend) vg_text(muted ? "START" : "STOP", x + w - 6, y + 4, VG_SMALL, FG, VG_RIGHT);
        else if (muted) vg_text("OFF", x + w - 6, y + 4, VG_SMALL, vg_mix(CELL, RED, 0.75f), VG_RIGHT);   /* (its SEQ stopped – by hand it plays) */
        else if (ttype[i] == TT_MIDI && TOB[i].dest) vg_text("SYN", x + w - 6, y + 4, VG_SMALL, AMBER, VG_RIGHT);   /* a SYNTH track (OberVave) */
        else if (ttype[i] == TT_MIDI) { scopy(t, "MIDI ", sizeof t); scat(t, vg_itoa(tslot[i] + 1, t + 12), sizeof t); vg_text(t, x + w - 6, y + 4, VG_SMALL, AMBER, VG_RIGHT); }   /* a MIDI track: its channel */
        else { scopy(t, vg_itoa(PAT[pat].bars[i], t + 8), sizeof t); vg_text(t, x + w - 6, y + 4, VG_SMALL, DIM, VG_RIGHT); }   /* its length in bars */
        int tx = x + 5, ty = y + 20, tw = w - 10, th = 20;   /* what lies in it, over its own loop, each hit in its pad's colour */
        vg_rect(tx, ty, tw, th, 0x0B0E16);
        for (int k = 1; k < PAT[pat].bars[i]; k++) vg_rect(tx + k * tw / PAT[pat].bars[i], ty, 1, th, SEP);
        for (int j = 0; j < Pt->n; j++) {
            const ev_t *E = &Pt->ev[j]; if (E->trk != i || E->tick >= Lt) continue;
            int ex = tx + (int)((long long)E->tick * tw / Lt), ew = (int)((long long)E->len * tw / Lt), eh = 4 + E->vel * (th - 4) / 127;
            if (!E->note && PAD[E->slot].mode == MODE_ONESHOT) ew = 2;   /* (a one-shot plays out whatever its length: a hit, no stripe) */
            if (ew < 2) ew = 2; if (ex + ew > tx + tw) ew = tx + tw - ex;
            uint32_t ec = pad_rgb(E->slot);
            vg_rect(ex, ty + th - eh, ew, eh, muted ? vg_mix(CELL, MUTED, 0.6f) : E->note ? vg_mix(ec, 0xFFFFFF, 0.4f) : ec);
        }
        if (playing && (m >= 0 || i == trk_sel)) vg_rect(tx + (int)(trk_pos(i) * tw / Lt), ty, 1, th, recording && i == trk_sel ? RED : FG);
    }
    if (rs == RS_OFF && !ld_busy && !nlq && !SV.on) {
        char b[96], t[16]; scopy(b, "T", sizeof b); scat(b, vg_itoa(trk_sel + 1, t), sizeof b); scat(b, " · ", sizeof b);
        scat(b, vg_itoa(PAT[pat].bars[trk_sel], t), sizeof b); scat(b, PAT[pat].bars[trk_sel] > 1 ? " BARS" : " BAR", sizeof b);
        if (recording) scat(b, " · RECORDING INTO IT", sizeof b);
        if (pat_next >= 0) { scat(b, " · NEXT SEQ ", sizeof b); scat(b, vg_itoa(pat_next + 1, t), sizeof b); }
        if (step_mode) { scat(b, " · STEP BAR ", sizeof b); scat(b, vg_itoa(step_bar + 1, t), sizeof b); scat(b, " · ", sizeof b); pad_name(sel, t); scat(b, t, sizeof b); }
        if (trk_pads()) scat(b, mute_mode ? " · TRACKS: PAD = TRACK" : " · PAD = ON/OFF · ENTER = ITS PAGE", sizeof b);
        if (seqs_mode) scat(b, " · SEQS: PAD = SEQ", sizeof b);
        if (song_on) scat(b, " · SONG", sizeof b);
        if (repeat_held || repeat_latch) scat(b, " · REPEAT", sizeof b);
        if (!Pt->n && !step_mode) scopy(b, "DATA: choose a track, press = its page · SHIFT + PLAY: record into it", sizeof b);
        if (seq_field) scopy(b, seq_edit ? "TURN DATA = CHOOSE · PRESS DATA = SWITCH (PLAYING: AT THE BAR)" : "SEQ FIELD · PRESS DATA, TURN, PRESS AGAIN = ANOTHER SEQ", sizeof b);
        status_line(b, recording ? RED : c);
    }
}
/* SEQ with SHIFT held (or a knob turned): the tempo and the rest, turned right there */
static void draw_seq_panel(void)
{
    uint32_t c = PG_RGB[PG_SEQ]; char v[8][20], t[16];
    vg_round(10, 40, 460, 238, 8, 0x0E1220);
    static const char *const lab[8] = {"BPM", "SWING", "QUANT", "REPEAT", "SEQ", "TRACK BARS", "METRO", "LAUNCH"};
    int row = seq_setup ? setup_row : 0;
    vg_round(14, 44 + row * 64, 452, 58, 6, vg_mix(0x0E1220, c, 0.16f));   /* (the row the knobs turn – DATA: the other) */
    if (seq_setup) for (int k = 0; k < 2; k++) hit_at(14, 44 + k * 64, 452, 60, HK_SETUP, k);
    scopy(v[0], vg_ftoa(bpm, (bpm - (int)bpm) > 0.05f ? 1 : 0, t), 20);
    scopy(v[1], vg_itoa((int)(swing + 0.5f), t), 20); scat(v[1], " %", 20); if (groove_name(swing)) { scat(v[1], " ", 20); scat(v[1], groove_name(swing), 20); }
    scopy(v[2], Q_NAME[(int)quant], 20); scopy(v[3], Q_NAME[(int)repeat], 20);
    scopy(v[4], vg_itoa((pat_next >= 0 ? pat_next : pat) + 1, t), 20); scopy(v[5], "T", 20); scat(v[5], vg_itoa(trk_sel + 1, t), 20); scat(v[5], ": ", 20); scat(v[5], vg_itoa(PAT[pat].bars[trk_sel], t), 20);
    scopy(v[6], METRO_NAME[(int)metro], 20); scopy(v[7], LAUNCH_NAME[launch_bar], 20);
    for (int i = 0; i < 8; i++) {
        int cx = 10 + (i % 4) * 115 + 57, y = 50 + (i / 4) * 64;
        vg_text(lab[i], cx, y, VG_SMALL, DIM, VG_CENTER);
        vg_text(v[i], cx, y + 18, i == 1 && groove_name(swing) ? VG_MED : VG_BIG, i == 0 && bpm_host ? GREEN : i / 4 == row ? FG : DIM, VG_CENTER);
        if (i / 4 == row) vf_encoder(VE_1 + i % 4, cx - 55, y - 4, 110, 56);
    }
    vg_rect(24, 182, 432, 1, SEP);
    vg_text(seq_setup ? "DATA: the row the knobs 1-4 turn · TRACK BARS: the selected track" : "DATA: choose a track · SHIFT + PLAY: record any pads into it", 240, 192, VG_SMALL, FG, VG_CENTER);
    vg_text("F3 TYPE: SEQUENCE · 16 LEVELS · SAMPLE · MIDI · SYNTH · F4 clear the whole SEQ", 240, 212, VG_SMALL, FG, VG_CENTER);
    vg_text("F5 copy the SEQ · F6 GROOVE: swing presets · ENTER / RETURN = the tracks", 240, 232, VG_SMALL, FG, VG_CENTER);
    vg_text(launch_bar == 2 ? "START: on the next bar, a track switched on plays from its first bar" : launch_bar ? "BAR: SEQ and tracks change on the next bar" : "NOW: SEQ and tracks change at once", 240, 254, VG_SMALL, c, VG_CENTER);
}

/* ---- FX: the pad's effects and sends, the master's space and glue -------------------------------------------- */
static void bar_h(int x, int y, int w, float v, uint32_t c) { vg_rect(x, y, w, 8, CELL2); vg_rect(x, y, (int)(w * vd_clamp(v, 0, 1)), 8, c); }
static void draw_fx(void)
{
    const pad_t *P = &PAD[sel]; uint32_t c = PG_RGB[PG_FX]; char v[4][20], t[16];
    vg_rect(10, 42, 460, 136, CELL);
    if (perform) {                               /* the performance pads, as they lie */
        for (int i = 0; i < PF_N; i++) {
            int x = 14 + (i % 4) * 114, y = 76 + (i / 4) * 50;
            vg_round(x, y, 108, 44, 6, pf_held[i] ? PF_RGB[i] : vg_mix(CELL, PF_RGB[i], 0.3f));
            hit_at(x, y, 114, 50, HK_PAD, i + 8);
            char n[4]; vg_text(vg_itoa(i + 9, n), x + 6, y + 4, VG_SMALL, pf_held[i] ? 0x111214 : DIM, VG_LEFT);
            vg_text(PF_NAME[i], x + 54, y + 18, VG_BOLD, pf_held[i] ? 0x111214 : FG, VG_CENTER);
        }
    } else if (fx_sub == 4) {                    /* the mixer: 16 tracks as the send board – a fader each (as heard: with its automation), pan, filter */
        uint16_t used = trk_used(pat); char n[8];
        const int FY = 64, FH = 84;              /* the faders: -40 dB at the bottom, +6 at the top */
        int y0 = FY + FH - (int)(40.0f / 46.0f * FH);   /* (0 dB) */
        for (int t = 0; t < NTRK; t++) {
            const chan_t *C = &CHE[t]; int x = 84 + t * 24, sel_t = t == trk_sel, out = ttype[t] == TT_MIDI && !TOB[t].dest;
            uint32_t tc = sel_t ? FG : (used >> t & 1u) ? DIM : MUTED, fc = sel_t ? c : vg_mix(CELL, c, (used >> t & 1u) ? 0.6f : 0.3f);
            if (sel_t) vg_round(x - 2, 46, 24, 130, 4, CELL2);
            hit_at(x - 2, 44, 24, 134, HK_PAD, t);
            vg_text(vg_itoa(t + 1, n), x + 10, 49, VG_SMALL, mute_m >> t & 1u ? RED : tc, VG_CENTER);
            if (out) {                           /* a MIDI OUT track: no sound here, its channel */
                vg_text("CH", x + 10, FY + 24, VG_SMALL, DIM, VG_CENTER); vg_text(vg_itoa(tslot[t] + 1, n), x + 10, FY + 40, VG_SMALL, tc, VG_CENTER);
                continue;
            }
            int h = (int)(vd_clamp((C->vol + 40) / 46.0f, 0, 1) * FH);
            vg_rect(x + 5, FY, 6, FH, BG);
            vg_rect(x + 5, FY + FH - h, 6, h, fc);
            {                                    /* its level, as the master's meter: green, yellow, red near full */
                float lv = tlvl[t], q = lv > 0.00001f ? 1.0f + vd_log2(lv) / 8.0f : 0.0f; int m = (int)(vd_clamp(q, 0, 1) * FH);
                vg_rect(x + 14, FY, 3, FH, BG);
                if (m) vg_rect(x + 14, FY + FH - m, 3, m, lv > 0.89f ? RED : lv > 0.5f ? 0xFFC828 : GREEN);
            }
            vg_rect(x + 2, y0, 12, 1, sel_t ? FG : SEP);   /* (0 dB) */
            vg_rect(x + 2, FY + FH - h - 2, 12, 4, sel_t ? FG : vg_mix(CELL, FG, 0.5f));   /* the fader's cap */
            int px = x + 10 + (int)(vd_clamp(C->pan, -1, 1) * 9);   /* pan: a mark on a short line */
            vg_rect(x + 1, 157, 18, 2, CELL2); vg_rect(px - 1, 154, 3, 8, sel_t ? FG : DIM);
            if (C->cut < -0.02f || C->cut > 0.02f) vg_text(C->cut < 0 ? "LP" : "HP", x + 10, 164, VG_SMALL, sel_t ? AMBER : vg_mix(CELL, AMBER, 0.6f), VG_CENTER);
        }
        vg_text("VOL", 74, FY + 44, VG_SMALL, mix_row == 0 ? c : DIM, VG_RIGHT); vg_text("0 dB", 74, y0 - 6, VG_SMALL, DIM, VG_RIGHT);
        vg_text("PAN", 74, 151, VG_SMALL, mix_row == 1 ? c : DIM, VG_RIGHT); vg_text("FILTER", 74, 164, VG_SMALL, mix_row == 2 ? c : DIM, VG_RIGHT);
        { static const int RY[3][2] = {{60, 92}, {149, 14}, {162, 15}}; int fx0 = 84 + mix_first() * 24 - 4;   /* the frame: the four the knobs turn, the row lit */
          vg_frame(fx0, 44, 4 * 24 + 4, 134, 2, c); vg_frame(fx0 + 2, RY[mix_row][0], 4 * 24, RY[mix_row][1], 1, vg_mix(CELL, c, 0.7f)); }
    } else if (fx_sub == FS_SENDS) {             /* the send board: 16 tracks, four sends each */
        static const char *const SN[4] = {"DELAY", "REVERB", "MOD", "PHASER"};
        static const uint32_t SC[4] = {0x3FA9F5, 0xB38CFF, 0x6EE7A8, 0xFFB020};
        uint16_t used = trk_used(pat); char n[4];
        for (int t = 0; t < NTRK; t++) {
            int x = 84 + t * 24; uint32_t tc = t == trk_sel ? FG : (used >> t & 1u) ? DIM : MUTED;
            if (t == trk_sel) vg_round(x - 2, 46, 24, 130, 4, CELL2);
            hit_at(x - 2, 44, 24, 134, HK_PAD, t);
            vg_text(vg_itoa(t + 1, n), x + 10, 49, VG_SMALL, mute_m >> t & 1u ? RED : tc, VG_CENTER);
            for (int f = 0; f < 4; f++) {
                float v = f == 0 ? CH[t].dsend : f == 1 ? CH[t].rsend : TSND[t][f - 2];
                int y = 72 + f * 26, h = (int)(vd_clamp(v, 0, 1) * 20);
                vg_rect(x + 2, y, 16, 20, BG);
                if (h) vg_rect(x + 2, y + 20 - h, 16, h, t == trk_sel ? SC[f] : vg_mix(CELL, SC[f], 0.6f));
            }
        }
        for (int f = 0; f < 4; f++) vg_text(SN[f], 74, 74 + f * 26, VG_SMALL, SC[f], VG_RIGHT);
    } else if (fx_sub == FS_MOD || fx_sub == FS_PHASER) {
        int m = fx_sub == FS_MOD;
        vg_text(m ? "CHORUS thickens, FLANGER sweeps (more feedback: the jet)" : "a phaser: 4 / 6 / 8 stages swept up and down, feedback makes it sing", 240, 62, VG_SMALL, DIM, VG_CENTER);
        vg_text("tracks send to it on SEQ · SENDS", 240, 80, VG_SMALL, c, VG_CENTER);
        float rate = m ? FX2.mrate : FX2.prate, dep = m ? FX2.mdepth : FX2.pdepth, cyc = 0.6f + rate * 5.0f;   /* the sweep: its rate and depth */
        for (int x = 0; x < 420; x += 2) { float sn = vd_sin(wrap1(x / 420.0f * cyc)); int y = 138 - (int)(sn * dep * 34); vg_rect(30 + x, y, 2, 3, c); }
    } else if (fx_sub == FS_CRUSH) {             /* the pad's crusher: the steps a sine becomes */
        vg_text("QUALITY: the old 12 / 8 bit machines · CRUSH: fewer bits, free", 240, 62, VG_SMALL, DIM, VG_CENTER);
        if (P->smp < 0) vg_text("EMPTY PAD", 240, 120, VG_BIG, MUTED, VG_CENTER);
        else {
            int ql = P->qual < QL_N ? P->qual : 0, hold = P->crush > 0.01f ? 1 + (int)(P->crush * P->crush * 24.0f) : 1;
            float q = vd_exp2((float)QL_BITS[ql] - 1.0f); if (P->crush > 0.01f) { float q2 = vd_exp2(15.0f - 12.0f * P->crush); if (q2 < q) q = q2; }
            if (q > 64) q = 64;                  /* (the drawing: finer than this looks smooth anyway) */
            int step = 2 * hold * (ql ? (int)(48000.0f / QL_RATE[ql]) : 1); if (step > 60) step = 60;
            for (int x = 0; x < 420; x += 2) { int xs = x / step * step; float sn = vd_sin(xs / 420.0f * 2.0f); sn = (float)(int)(sn * q + (sn >= 0 ? 0.5f : -0.5f)) / q; int h = (int)(sn * 34); vg_rect(30 + x, h > 0 ? 138 - h : 138, 2, h > 0 ? h : -h + 1, vg_mix(CELL, c, 0.8f)); }
        }
    } else if (fx_sub <= 1) {
        vg_text(fx_sub ? "what the pad sends to delay and reverb · MUTE GRP: a group cuts itself (hi-hats)" : "per pad: filter (left low-pass, right high-pass), resonance, drive",
                240, fx_sub ? 62 : 80, VG_SMALL, DIM, VG_CENTER);
        if (P->smp < 0) vg_text("EMPTY PAD", 240, 120, VG_BIG, MUTED, VG_CENTER);
        else if (!fx_sub) {                      /* the filter's shape */
            float hz = cut_hz(P->cut); int on = P->cut < -0.01f || P->cut > 0.01f;
            for (int x = 0; x < 440; x += 2) {
                float f = 20.0f * vd_pow(1000.0f, x / 440.0f), g = 1;
                if (on) { float r = f / hz; g = P->cut < 0 ? 1.0f / vd_sqrt(1 + r * r * r * r) : 1.0f / vd_sqrt(1 + 1.0f / (r * r * r * r)); float pk = 1 + P->res * 3 * (1.0f / (1 + (r - 1) * (r - 1) * 40)); g *= pk; }
                int h = (int)(vd_clamp(g, 0, 2) * 34); vg_rect(20 + x, 168 - h, 2, h, vg_mix(CELL, c, 0.7f));
            }
        } else { bar_h(40, 110, 400, P->dsend, c); vg_text("DELAY", 40, 94, VG_SMALL, DIM, VG_LEFT); bar_h(40, 146, 400, P->rsend, c); vg_text("REVERB", 40, 130, VG_SMALL, DIM, VG_LEFT); }
    } else if (fx_sub == FS_DELAY) {             /* the echoes: in time, each quieter */
        vg_text("a ping-pong delay in time · pads: SOUND · SEND, tracks: SEQ · SENDS", 240, 62, VG_SMALL, DIM, VG_CENTER);
        float beats = DLY_BEATS[(int)MF.dtime]; float a = 1;
        for (int k = 0; k < 8; k++) { int x = 40 + (int)(k * beats * 100); if (x > 450) break; int h = (int)(a * 60); vg_rect(x, 168 - h, 6, h, k % 2 ? vg_mix(CELL, c, 0.6f) : c); a *= MF.dfb > 0.01f ? MF.dfb : 0; }
    } else if (fx_sub == FS_REVERB) {            /* the tail: longer with SIZE, darker with DAMP */
        vg_text("a reverb · pads: SOUND · SEND, tracks: SEQ · SENDS", 240, 62, VG_SMALL, DIM, VG_CENTER);
        float len = 0.25f + 0.75f * MF.rsize;
        for (int x = 0; x < 420; x += 2) { float e = 1.0f - (float)x / (420.0f * len); if (e <= 0) break; e = e * e; int h = (int)(e * 70); vg_rect(30 + x, 168 - h, 2, h, vg_mix(CELL, c, 0.35f + 0.65f * (1.0f - MF.rdamp * (float)x / 420.0f))); }
    } else {
        vg_text("the master: glue (compressor), tape (warmth, wow, crackle), volume", 240, 80, VG_SMALL, DIM, VG_CENTER);
        vg_text("GAIN REDUCTION", 40, 112, VG_SMALL, DIM, VG_LEFT);
        bar_h(40, 128, 400, -comp_gr / 12.0f, 0xFFC828);
    }
    static const char *const LAB[10][4] = {{"FILTER", "RESO", "DRIVE", 0}, {"DELAY", "REVERB", "MUTE GRP", 0}, {"TIME", "FEEDBACK", 0, 0}, {"GLUE", "TAPE", "VOLUME", 0}, {"VOLUME", "FILTER", "DELAY", "REVERB"},
        {"QUALITY", "CRUSH", 0, 0}, {"TYPE", "RATE", "DEPTH", "FEEDBACK"}, {"RATE", "DEPTH", "FEEDBACK", "STAGES"}, {"DELAY", "REVERB", "MOD", "PHASER"}, {"SIZE", "DAMP", 0, 0}};
    for (int i = 0; i < 4; i++) v[i][0] = 0;
    if (perform) {                               /* (2.5) the four knobs of PERFORM */
        static const char *const PL[4] = {"FILTER", "CRUSH", "ECHO", "GATE"};
        if (pk_filt > -0.02f && pk_filt < 0.02f) scopy(v[0], "OFF", 20); else { scopy(v[0], pk_filt < 0 ? "LP " : "HP ", 20); scat(v[0], vg_itoa((int)((pk_filt < 0 ? -pk_filt : pk_filt) * 100 + 0.5f), t), 20); scat(v[0], " %", 20); }
        for (int k = 1; k < 4; k++) { float x = k == 1 ? pk_crush : k == 2 ? pk_echo : pk_gate; if (x < 0.005f) scopy(v[k], "OFF", 20); else { scopy(v[k], vg_itoa((int)(x * 100 + 0.5f), t), 20); scat(v[k], " %", 20); } }
        columns(PL, v, FG); return;
    }
    if (fx_sub == 0) {
        if (P->cut > -0.01f && P->cut < 0.01f) scopy(v[0], "OFF", 20); else { scopy(v[0], P->cut < 0 ? "LP " : "HP ", 20); float hz = cut_hz(P->cut); if (hz >= 1000) { scat(v[0], vg_ftoa(hz / 1000, 1, t), 20); scat(v[0], "k", 20); } else scat(v[0], vg_itoa((int)hz, t), 20); }
        for (int k = 1; k < 3; k++) { float x = k == 1 ? P->res : P->drive; scopy(v[k], vg_itoa((int)(x * 100 + 0.5f), t), 20); scat(v[k], " %", 20); }
    } else if (fx_sub == 1) {
        scopy(v[0], vg_itoa((int)(P->dsend * 100 + 0.5f), t), 20); scat(v[0], " %", 20);
        scopy(v[1], vg_itoa((int)(P->rsend * 100 + 0.5f), t), 20); scat(v[1], " %", 20);
        if (P->choke) { scopy(v[2], "GROUP ", 20); scat(v[2], vg_itoa(P->choke, t), 20); } else scopy(v[2], "OFF", 20);
    } else if (fx_sub == 4) {                    /* the frame's four tracks, the row B chose */
        for (int k = 0; k < 4; k++) {
            int tr = mix_first() + k; const chan_t *C = &CHE[tr];
            if (ttype[tr] == TT_MIDI && !TOB[tr].dest) { if (mix_row) scopy(v[k], "–", 20); else { scopy(v[k], "CH ", 20); scat(v[k], vg_itoa(tslot[tr] + 1, t), 20); } }
            else if (mix_row == 0) { scopy(v[k], C->vol > 0 ? "+" : "", 20); scat(v[k], vg_ftoa(C->vol, 1, t), 20); scat(v[k], " dB", 20); }
            else if (mix_row == 1) { int pp = (int)(C->pan * 50 + (C->pan < 0 ? -0.5f : 0.5f)); if (!pp) scopy(v[k], "C", 20); else { scopy(v[k], pp < 0 ? "L" : "R", 20); scat(v[k], vg_itoa(pp < 0 ? -pp : pp, t), 20); } }
            else if (C->cut > -0.01f && C->cut < 0.01f) scopy(v[k], "OFF", 20);
            else { scopy(v[k], C->cut < 0 ? "LP " : "HP ", 20); float hz = cut_hz(C->cut); if (hz >= 1000) { scat(v[k], vg_ftoa(hz / 1000, 1, t), 20); scat(v[k], "k", 20); } else scat(v[k], vg_itoa((int)hz, t), 20); }
        }
    } else if (fx_sub == FS_SENDS) {
        float x[4] = {CH[trk_sel].dsend, CH[trk_sel].rsend, TSND[trk_sel][SND_MOD], TSND[trk_sel][SND_PHASER]};
        for (int k = 0; k < 4; k++) { scopy(v[k], vg_itoa((int)(x[k] * 100 + 0.5f), t), 20); scat(v[k], " %", 20); }
    } else if (fx_sub == FS_CRUSH) {
        scopy(v[0], QL_NAME[P->qual < QL_N ? P->qual : 0], 20);
        if (P->crush < 0.01f) scopy(v[1], "OFF", 20); else { scopy(v[1], vg_itoa((int)(P->crush * 100 + 0.5f), t), 20); scat(v[1], " %", 20); }
    } else if (fx_sub == FS_MOD || fx_sub == FS_PHASER) {
        int m = fx_sub == FS_MOD; float rate = m ? FX2.mrate : FX2.prate, dep = m ? FX2.mdepth : FX2.pdepth, fb = m ? FX2.mfb : FX2.pfb;
        int a = m ? 1 : 0;
        if (m) scopy(v[0], MOD_NAME[FX2.mtype > 0.5f], 20);
        scopy(v[a], vg_ftoa(fx_hz(rate), fx_hz(rate) < 1 ? 2 : 1, t), 20); scat(v[a], " Hz", 20);
        scopy(v[a + 1], vg_itoa((int)(dep * 100 + 0.5f), t), 20); scat(v[a + 1], " %", 20);
        scopy(v[a + 2], vg_itoa((int)(fb * 100 + 0.5f), t), 20); scat(v[a + 2], " %", 20);
        if (!m) scopy(v[3], FX2.pstage < 0.5f ? "4" : FX2.pstage < 1.5f ? "6" : "8", 20);
    } else if (fx_sub == FS_DELAY) {
        scopy(v[0], DLY_NAME[(int)MF.dtime], 20);
        scopy(v[1], vg_itoa((int)(MF.dfb * 100 + 0.5f), t), 20); scat(v[1], " %", 20);
    } else if (fx_sub == FS_REVERB) {
        scopy(v[0], vg_itoa((int)(MF.rsize * 100 + 0.5f), t), 20); scat(v[0], " %", 20);
        scopy(v[1], vg_itoa((int)(MF.rdamp * 100 + 0.5f), t), 20); scat(v[1], " %", 20);
    } else {
        scopy(v[0], vg_itoa((int)(MF.comp * 100 + 0.5f), t), 20); scat(v[0], " %", 20);
        scopy(v[1], vg_itoa((int)(MF.tape * 100 + 0.5f), t), 20); scat(v[1], " %", 20);
        scopy(v[2], MF.vol > 0 ? "+" : "", 20); scat(v[2], vg_ftoa(MF.vol, 1, t), 20); scat(v[2], " dB", 20);
    }
    if (fx_sub == FS_MIX) {                      /* the mixer: the knobs are the frame's tracks */
        static const char *const RN[3] = {"VOL", "PAN", "FILTER"};
        static char lb[4][16]; const char *lp[4];
        for (int k = 0; k < 4; k++) { scopy(lb[k], "T", 16); scat(lb[k], vg_itoa(mix_first() + k + 1, t), 16); scat(lb[k], " ", 16); scat(lb[k], RN[mix_row], 16); lp[k] = lb[k]; }
        columns(lp, v, FG); return;
    }
    columns(LAB[fx_sub], v, (fx_sub <= 1 || fx_sub == FS_CRUSH) && P->smp < 0 ? MUTED : FG);
}

/* ---- SONG: the chain of patterns ----------------------------------------------------------------------------- */
static void draw_song(void)
{
    uint32_t c = PG_RGB[PG_SONG]; char b[48], t[16];
    vg_rect(10, 42, 460, 136, CELL);
    int top = song_cur > 4 ? song_cur - 4 : 0;
    for (int i = top; i < nsong && i < top + 6; i++) {
        int y = 46 + (i - top) * 22;
        if (i == song_cur) vg_round(14, y - 2, 452, 21, 4, CELL2);
        hit_at(14, y - 2, 452, 22, HK_ROW, i);
        if (song_on && playing && i == song_at) vg_tri(20, y + 2, 30, y + 8, 20, y + 14, GREEN);
        scopy(b, vg_itoa(i + 1, t), sizeof b); vg_text(b, 58, y, VG_MED, DIM, VG_RIGHT);
        scopy(b, "SEQ ", sizeof b); scat(b, vg_itoa(SONG[i].pat + 1, t), sizeof b); vg_text(b, 74, y, VG_MED, PAT[SONG[i].pat].n ? FG : MUTED, VG_LEFT);
        scopy(b, "× ", sizeof b); scat(b, vg_itoa(SONG[i].reps, t), sizeof b); vg_text(b, 260, y, VG_MED, c, VG_LEFT);
        scopy(b, vg_itoa(pat_bars(SONG[i].pat) * SONG[i].reps, t), sizeof b); scat(b, " bars", sizeof b); vg_text(b, 460, y + 2, VG_SMALL, DIM, VG_RIGHT);
    }
    int bars = 0; for (int i = 0; i < nsong; i++) bars += pat_bars(SONG[i].pat) * SONG[i].reps;
    static const char *const lab[4] = {"STEP", "SEQ", "TIMES", "LENGTH"};
    char v[4][20];
    scopy(v[0], vg_itoa(song_cur + 1, t), 20); scat(v[0], "/", 20); scat(v[0], vg_itoa(nsong, t), 20);
    scopy(v[1], vg_itoa(SONG[song_cur].pat + 1, t), 20); scopy(v[2], vg_itoa(SONG[song_cur].reps, t), 20);
    fmt_time(bars * 4 * 60.0f / bpm, v[3]);
    columns(lab, v, FG);
    if (rs == RS_OFF && !SV.on && !ld_busy && !nlq) status_line("PLAY here plays the song · PAD 1-16 = this step plays SEQ 1-16", c);
}

/* SONG · PROJECT: the eight slots – the playing one, the next one, what each takes of the sample memory */
static void draw_project(void)
{
    uint32_t c = PG_RGB[PG_SONG]; char b[48], t[16];
    vg_rect(10, 42, 460, 184, CELL);
    for (int k = 0; k < NPRJ; k++) {
        int y = 45 + k * 22; const prj_v *V = &PV[k];
        if (k == prj_cur) vg_round(14, y - 1, 452, 21, 4, CELL2);
        hit_at(14, y - 1, 452, 22, HK_ROW, k);
        if (k == prj) vg_tri(20, y + 3, 30, y + 9, 20, y + 15, playing ? GREEN : FG);
        else if (k == prj_next) vg_tri(20, y + 3, 30, y + 9, 20, y + 15, blink() ? AMBER : CELL);
        scopy(b, vg_itoa(k + 1, t), sizeof b); vg_text(b, 50, y, VG_MED, DIM, VG_RIGHT);
        if (!V->used) { vg_text("empty", 62, y, VG_MED, MUTED, VG_LEFT); continue; }
        vg_text(V->name, 62, y, VG_MED, k == prj ? c : FG, VG_LEFT);
        if (k == prj_cur && name_at >= 0 && ms_now - name_t < 8000u) {   /* (being named: the letter under the cursor) */
            char pre[24]; scopy(pre, V->name, sizeof pre); if (name_at < (int)sizeof pre) pre[name_at] = 0;
            int x = 62 + vg_text_width(pre, VG_MED), w = 10;
            if (name_at < (int)slen(V->name)) { char one[2] = { V->name[name_at], 0 }; w = vg_text_width(one, VG_MED); if (w < 6) w = 10; }
            vg_rect(x, y + 18, w, 2, blink() ? AMBER : CELL);
        }
        float bp = k == prj ? bpm : V->bpm;
        scopy(b, vg_ftoa(bp, (bp - (int)bp) > 0.05f ? 1 : 0, t), sizeof b); scat(b, " BPM", sizeof b); vg_text(b, 330, y + 2, VG_SMALL, DIM, VG_RIGHT);
        scopy(b, vg_itoa((int)prj_mb(k), t), sizeof b); scat(b, " MB", sizeof b); vg_text(b, 460, y + 2, VG_SMALL, DIM, VG_RIGHT);
    }
    uint32_t used = 0; int ns = 0; for (int s = 0; s < MAXSMP; s++) if (SM[s].used) { used += SM[s].frames * SM[s].ch; ns++; }
    scopy(b, "SAMPLE MEMORY ", sizeof b); scat(b, vg_itoa((int)((used * 2u + (1u << 19)) >> 20), t), sizeof b); scat(b, " OF ", sizeof b);
    scat(b, vg_itoa((int)(POOL * 2u >> 20), t), sizeof b); scat(b, " MB · ", sizeof b); scat(b, vg_itoa(ns, t), sizeof b); scat(b, " SAMPLES", sizeof b);
    vg_text(b, 240, 232, VG_SMALL, DIM, VG_CENTER);
    if (rs == RS_OFF && !SV.on && !ld_busy && !nlq) status_line(prj_next >= 0 ? "the next project comes when this SEQ ends · its pad again = stay" : "PAD 1-8 / ENTER = play it · KNOB 2 = where in its name, 3 = the letter", c);
}

static void draw_input(void)
{
    vg_rect(10, 42, 460, 136, CELL);
    /* IN 1: the level (60 dB over the width), the threshold as a line */
    float v = in_hold > 0.00001f ? 1.0f + vd_log2(in_hold) / 10.0f : 0; if (v < 0) v = 0; if (v > 1) v = 1;
    vg_rect(30, 90, 420, 30, CELL2);
    vg_rect(30, 90, (int)(420 * v), 30, in_hold > 0.89f ? RED : GREEN);
    if (IN.thresh > -60.5f) { int x = 30 + (int)(420 * (1.0f + IN.thresh / 60.0f)); vg_rect(x, 84, 3, 42, AMBER); }
    { int usb = IN.mode > 3.5f, st = IN.mode > 2.5f;
      const char *h = usb ? (usb_input() < 0 ? "USB – THIS HOST HAS NO COMPUTER INPUT" : input_on ? "USB – THE COMPUTER, STEREO" : "USB – NOT ON YET (the host asks for it)")
                    : input_on ? (st ? "IN 1+2 – STEREO" : "IN 1") : "IN 1 – NOT ON YET (the host asks for it)";
      vg_text(h, 30, 62, VG_MED, input_on && (!usb || usb_input() >= 0) ? FG : RED, VG_LEFT); }
    char b[48], t[8]; scopy(b, "REC records onto pad ", sizeof b); pad_name(sel, t); scat(b, t, sizeof b);
    vg_text(b, 240, 140, VG_SMALL, DIM, VG_CENTER);
    static const char *const lab[4] = {"SOURCE", "GAIN", "THRESH", "MONITOR"};
    char val[4][20];
    scopy(val[0], IN_MODE[(int)(IN.mode + 0.5f) < IN_MODES ? (int)(IN.mode + 0.5f) : 0], 20);
    scopy(val[1], IN.gain > 0 ? "+" : "", 20); scat(val[1], vg_ftoa(IN.gain, 1, t), 20); scat(val[1], " dB", 20);
    if (IN.thresh < -60.5f) scopy(val[2], "OFF", 20); else { scopy(val[2], vg_itoa((int)IN.thresh, t), 20); scat(val[2], " dB", 20); }
    scopy(val[3], IN.monitor > 0.5f ? "ON" : "OFF", 20);
    columns(lab, val, FG);
}
static void draw_padmenu(void)                   /* SAMPLE · PAD: DATA = a line, ENTER = do it / switch it */
{
    char b[64], t[8];
    scopy(b, "pad ", sizeof b); pad_name(sel, t); scat(b, t, sizeof b);
    vg_text(b, 466, 43, VG_SMALL, pad_rgb(sel), VG_RIGHT);
    vg_text("DATA = choose · ENTER = do it", 12, 43, VG_SMALL, DIM, VG_LEFT);
    for (int i = 0; i < PM_N; i++) {
        int y = 60 + i * 24;
        if (i == pm_sel) vg_round(8, y - 3, 464, 23, 4, CELL2);
        hit_at(8, y - 3, 464, 24, HK_ROW, i);
        pm_value(i, b, sizeof b);
        char *tab = b; while (*tab && *tab != '\t') tab++;
        const char *val = 0; if (*tab) { *tab = 0; val = tab + 1; }
        int danger = i == PM_EMPTY, armed = danger && asking(SURE_PAD + sel);
        vg_text(b, 24, y, VG_MED, armed ? RED : FG, VG_LEFT);
        if (val) vg_text(val, 462, y, VG_MED, PG_RGB[PG_SAMPLE], VG_RIGHT);
        else if (danger) vg_text(armed ? "ENTER AGAIN" : "ENTER twice", 462, y + 2, VG_SMALL, armed ? RED : DIM, VG_RIGHT);
        else if (i == PM_COPY) vg_text("then hit the pad it goes to", 462, y + 2, VG_SMALL, DIM, VG_RIGHT);
    }
}
static void draw_load(void)
{
    char b[64], t[16];
    if (b_proj) { scopy(b, "a project into slot ", sizeof b); scat(b, vg_itoa(prj_cur + 1, t), sizeof b); scat(b, " · a set: all", sizeof b); vg_text(b, 466, 43, VG_SMALL, PG_RGB[PG_SONG], VG_RIGHT); }
    else { scopy(b, "into pad ", sizeof b); pad_name(sel, t); scat(b, t, sizeof b); vg_text(b, 466, 43, VG_SMALL, pad_rgb(sel), VG_RIGHT); }
    const char *where = b_cur[0] ? b_cur : "SOURCES";
    int wl = slen(where); vg_text(wl > 52 ? where + wl - 52 : where, 12, 43, VG_SMALL, DIM, VG_LEFT);
    if (has_media == 0) { vg_text("this host has no media (SDK 13)", 240, 140, VG_MED, MUTED, VG_CENTER); return; }
    if (!nent) { vg_text(b_want ? "reading ..." : b_cur[0] ? b_proj ? "no projects here (.zvp, .zvs)" : "no WAV / MP3 here" : "no sources – a stick, the card, a folder", 240, 140, VG_MED, MUTED, VG_CENTER); return; }
    int bs = b_sel >= nent ? nent - 1 : b_sel; static int d_top;   /* (2.1: the draw writes no model – its own scroll) */
    if (bs < d_top) d_top = bs; if (bs >= d_top + 9) d_top = bs - 8; if (d_top < 0) d_top = 0;
    for (int i = d_top; i < nent && i < d_top + 9; i++) {
        int y = 61 + (i - d_top) * 24; const entry_t *E = &ENT[i];
        if (i == bs) vg_round(8, y - 3, 464, 23, 4, CELL2);
        hit_at(8, y - 3, 464, 24, HK_ROW, i);
        int up = !__builtin_strcmp(E->name, "..");
        vg_text(up ? "◀" : E->dir ? "▶" : "●", 18, y, VG_MED, up ? DIM : E->dir ? 0x3FA9F5 : AMBER, VG_LEFT);
        char n[64]; scopy(n, E->label[0] ? E->label : E->name, 50); vg_text(n, 38, y, VG_MED, FG, VG_LEFT);
        if (up) vg_text("one folder up (or RETURN)", 462, y + 2, VG_SMALL, DIM, VG_RIGHT);
        if (!E->dir) { if (E->bytes >= 1048576) { scopy(t, vg_ftoa(E->bytes / 1048576.0f, 1, b), sizeof t); scat(t, " MB", sizeof t); } else { scopy(t, vg_itoa((int)(E->bytes / 1024), b), sizeof t); scat(t, " KB", sizeof t); } vg_text(t, 462, y + 2, VG_SMALL, DIM, VG_RIGHT); }
    }
    if (ld_busy) { vg_rect(10, 274, 460, 4, CELL2); vg_rect(10, 274, (int)(460 * ld_progress()), 4, AMBER); }
}
/* (2.2, Sven 5.12.2026: the VIBE Micro – a display and nothing else) the touch panel, opened by a tap on the area's name:
   what a device without keys lacks – the 16 pads, the six areas (K1-K6), REC PLAY STOP, SHIFT, the bank. Each a tap
   (pressed and let go, as the clicks are); knobs 1-4 stay the host's (dragged on the page), F1-F6 its soft key row. */
static void tp_key(int x, int y, int w, int h, const char *s, uint32_t col, int lit, int k, int a)
{
    vg_round(x, y, w, h, 6, lit ? col : CELL2);
    vg_text(s, x + w / 2, y + h / 2 - 8, VG_MED, lit ? 0x111214 : col, VG_CENTER);
    hit_at(x, y, w, h, k, a);
}
static void draw_touch(void)
{
    char b[48], t[16];
    for (int i = 0; i < NPADS; i++) {            /* the pads, pad 1 top left */
        int p = bank * NPADS + i, x = 10 + (i % 4) * 57, y = 46 + (i / 4) * 57, has = PAD[p].smp >= 0;
        uint32_t c = pad_hot[p] ? FG : rs != RS_OFF && p == rec_pad ? RED : has ? pad_rgb(p) : CELL;
        vg_round(x, y, 54, 54, 6, c);
        if (p == sel) { vg_rect(x + 6, y + 47, 42, 3, has || pad_hot[p] ? 0x111214 : FG); }
        vg_text(vg_itoa(i + 1, t), x + 6, y + 4, VG_SMALL, has || pad_hot[p] ? 0x111214 : MUTED, VG_LEFT);
        if (has) { scopy(b, PAD[p].name, 8); vg_text(b, x + 27, y + 22, VG_SMALL, 0x111214, VG_CENTER); }
        hit_at(x - 1, y - 1, 57, 57, HK_PAD, i);
    }
    for (int i = 0; i < PG_N; i++)               /* the six areas */
        tp_key(246 + (i % 3) * 76, 46 + (i / 3) * 44, 72, 40, PG_NAME[i], PG_RGB[i], i == area_now(), HK_AREA, i);
    int rec = rs != RS_OFF || recording;
    tp_key(246, 136, 72, 60, "REC", RED, rs == RS_ARMED ? blink() : rec, HK_BTN, VB_REC);
    tp_key(322, 136, 72, 60, "PLAY", GREEN, playing, HK_BTN, VB_PLAY);
    tp_key(398, 136, 72, 60, "STOP", FG, 0, HK_BTN, VB_STOP);
    vg_text(rec_samples() ? "a sample" : "the beat", 282, 176, VG_SMALL, rec && rs != RS_ARMED ? 0x111214 : DIM, VG_CENTER);
    char bk[8] = "BANK "; bk[5] = BANK_NAME[bank]; bk[6] = 0;
    tp_key(246, 202, 72, 40, "SHIFT", AMBER, shf(), HK_BTN, VB_SHIFT);
    tp_key(322, 202, 72, 40, bk, FG, 0, HK_BTN, VB_MENU);
    tp_key(398, 202, 72, 40, "CLOSE", DIM, 0, HK_TP, 0);
    /* what goes on: the recording, else the selected pad */
    uint32_t c = RED;
    if (rs == RS_ARMED) scopy(b, rsrc ? "RESAMPLE WAITS FOR THE SEQ" : "WAITING FOR SOUND", sizeof b);
    else if (rs != RS_OFF) { scopy(b, rsrc ? "RESAMPLING " : "RECORDING ", sizeof b); if (!rsrc) { pad_name(rec_pad, t); scat(b, t, sizeof b); scat(b, "  ", sizeof b); } fmt_time((float)W.n / SR, t); scat(b, t, sizeof b); }
    else if (recording) scopy(b, "RECORDING THE BEAT", sizeof b);
    else { pad_name(sel, b); scat(b, "  ", sizeof b); scat(b, PAD[sel].smp >= 0 ? PAD[sel].name : "empty", sizeof b); b[30] = 0; c = PAD[sel].smp >= 0 ? pad_rgb(sel) : MUTED; }
    vg_text(b, 358, 254, VG_SMALL, c, VG_CENTER);
}
static void toast_draw(void)
{
    if (!toast || ms_now - toast_t > 1500u) return;
    int w = vg_text_width(toast, VG_MED) + 32;
    vg_round(240 - w / 2, 136, w, 32, 6, AMBER);   /* (over the waveform's lower half: the values stay readable) */
    vg_text(toast, 240, 143, VG_MED, 0x111214, VG_CENTER);
}

static void lights(void)
{
    for (int i = 0; i < NPADS; i++) {
        int p = bank * NPADS + i;
        if (perform && i >= 8) { vibe_led_pad(i, PF_RGB[i - 8], pf_held[i - 8] ? 1.0f : 0.25f); continue; }
        if (page == PG_SONG && !ov && prjpage) {    /* PROJECT: pad n = project n · bright = playing, blinking = next, dim = there */
            uint32_t c = PG_RGB[PG_SONG];
            if (i >= NPRJ) { vibe_led_pad(i, CELL2, 0.0f); continue; }
            vibe_led_pad(i, i == prj_next ? AMBER : c, i == prj_next ? (blink() ? 1.0f : 0.2f) : i == prj ? 1.0f : PV[i].used ? 0.3f : 0.03f);
            continue;
        }
        if (page == PG_SEQ && !ov && seqs_mode) {   /* SEQS: pad n = SEQ n · bright = playing, blinking = next, dim = has notes */
            uint32_t c = PG_RGB[PG_SEQ];
            vibe_led_pad(i, i == pat_next ? AMBER : c, i == pat_next ? (blink() ? 1.0f : 0.2f) : i == pat ? 1.0f : PAT[i].n ? 0.3f : 0.03f);
            continue;
        }
        if (trk_pads()) {                           /* TRACKS: pad n = track n · red = muted, blinking = waits for the bar */
            int m = (int)((mute_m ^ mute_want) >> i & 1u), w = (int)(mute_want >> i & 1u), k, s = ttype[i] == TT_SAMPLE ? tslot[i] : trk_main(i, &k);
            vibe_led_pad(i, m ? RED : s >= 0 ? pad_rgb(s) : CELL2, s < 0 ? 0.03f : w ? (blink() ? 1.0f : 0.2f) : m ? 0.3f : 0.75f);
            continue;
        }
        if (page == PG_SEQ && !ov && step_mode) {   /* the steps of the selected sound, the playhead white */
            int on = step_on(i, sel), here = playing && (int)(trk_pos(trk_sel) / (PPQ / 4)) == step_bar * 16 + i;
            vibe_led_pad(i, here ? 0xFFFFFF : pad_rgb(sel), here ? 0.8f : on ? 0.9f : 0.05f);
            continue;
        }
        uint32_t c = pad_rgb(p); float l = PAD[p].smp >= 0 ? 0.3f : 0.04f;
        if (p == sel) l = PAD[p].smp >= 0 ? 0.75f : 0.25f;
        if (pad_hot[p]) l = 1;
        if (rs != RS_OFF && p == rec_pad) { c = RED; l = rs == RS_ARMED ? (blink() ? 1.0f : 0.2f) : 1.0f; }
        if (page == PG_CHOP && chop_live() && p >= CS.base && p < CS.base + ncut && p != sel && !pad_hot[p]) l = 0.45f;
        vibe_led_pad(i, c, l);
    }
    for (int i = 0; i < PG_N; i++) vibe_led_button(VB_K1 + i, PG_RGB[i], i == area_now() ? 1.0f : 0.2f);
    vibe_led_button(VB_REC, RED, rs == RS_ARMED ? (blink() ? 1.0f : 0.2f) : rs != RS_OFF || recording ? 1.0f : 0.15f);
    vibe_led_button(VB_PLAY, GREEN, playing ? (ms_now / 125u % 4u == 0 ? 1.0f : 0.5f) : 0.15f);
    vibe_led_button(VB_K5, PG_RGB[PG_SEQ], repeat_latch || repeat_held || area_now() == PG_SEQ ? 1.0f : 0.2f);
    vibe_led_button(VB_F1, AMBER, ov == OV_LOAD ? 1 : 0.2f);
    vibe_led_button(VB_F2, RED, ov == OV_INPUT ? 1 : 0.2f);
    vibe_led_button(VB_F4, AMBER, PAD[sel].rev ? 1 : 0.2f);
    vibe_led_button(VB_F6, AMBER, full_level ? 1 : 0.2f);
}

static const char *const HINT[PG_N] = {
    "PAD = play · REC + PAD = record · DATA = ZOOM", "the selected pad's sound · K2 again (TAP) = the next page",
    "the project's effects · K3 again (TAP) = the next page", 0, 0, 0 };

/* (2.5, Sven 11.12.2026: "eine weitere Pille, wo man die 16 Pads sieht, was drauf ist ... dass man die Samples abfeuern
   kann") SEQ · PADS: the bank's 16 pads with their sounds – a hit (or a tap) plays, and records while REC runs */
static void draw_seq_pads(void)
{
    char b[24];
    for (int i = 0; i < NPADS; i++) {
        int p = bank * NPADS + i, x = 10 + (i % 4) * 115, y = 46 + (i / 4) * 51, w = 111, h = 47, has = PAD[p].smp >= 0;
        uint32_t ink = has || pad_hot[p] ? 0x111214 : MUTED;
        vg_round(x, y, w, h, 6, pad_hot[p] ? FG : has ? pad_rgb(p) : CELL);
        if (p == sel) vg_frame(x, y, w, h, 2, FG);
        pad_name(p, b); vg_text(b, x + 7, y + 4, VG_SMALL, ink, VG_LEFT);
        if (has) { scopy(b, PAD[p].name, 14); vg_text(b, x + w / 2, y + 24, VG_SMALL, ink, VG_CENTER); }
        if (PAD[p].choke) { char g[6] = "G", t[4]; scat(g, vg_itoa(PAD[p].choke, t), sizeof g); vg_text(g, x + w - 7, y + 4, VG_SMALL, ink, VG_RIGHT); }
        hit_at(x - 2, y - 2, 115, 51, HK_PAD, i);
    }
    status_line("the pads play their sounds · REC + PLAY = record them", PG_RGB[PG_SEQ]);
}
static void ui_draw(void)
{
    vg_clear(BG);
    nhit = 0; ndrg = 0;
    { static float sent; if (bpm != sent && !bpm_host) { sent = bpm; vibe_tempo_set(bpm); } }   /* (a SEQ's or a project's tempo: the MIDI clock out follows) */
    vf_begin();
    header();
    int panel = page == PG_SEQ && !ov && (seq_setup || (!trk_in && seq_peek_t && ms_now - seq_peek_t < 1500u));   /* (SETUP, or a knob turned on TRACKS) */
    if (tp_on) draw_touch();
    else if (panel) draw_seq_panel();
    else if (page == PG_SEQ && !ov && seq_pads) draw_seq_pads();
    else if (padmenu && page == PG_SAMPLE) draw_padmenu();
    else if (browsing()) draw_load();
    else if (ov == OV_INPUT) draw_input();
    else switch (page) {
        case PG_SAMPLE: draw_sample(); break;
        case PG_ENV: draw_env(); break;
        case PG_CHOP: draw_chop(); break;
        case PG_FX: draw_fx(); break;
        case PG_SEQ: draw_seq(); break;
        case PG_SONG: if (prjpage) draw_project(); else draw_song(); break;
    }
    if (!tp_on && !browsing() && !panel) {
        busy_line();
        const char *hint = page == PG_FX && perform ? "pads 9-16 held = FX · the knobs stay · RETURN = knobs off" : page == PG_FX && fx_sub == FS_SENDS ? (mpc ? "PAD / DATA / B = the track · knobs 1-4 = its sends · F1 STOP F2 SOLO" : "DATA / A = the track · B = the marked send · F1 STOP F2 SOLO") : page == PG_FX && fx_sub == FS_MIX ? (mpc ? "PAD / DATA = the frame · B = VOL PAN FILTER · F1 STOP F2 SOLO" : "DATA = the frame · A = VOL PAN FILTER · B = the marked knob") : page == PG_FX && fx_sub <= 1 ? HINT[PG_ENV] : page == PG_FX && fx_sub == FS_CRUSH ? HINT[PG_ENV] : HINT[page];
        if (!ov && hint && rs == RS_OFF && !ld_busy && !nlq && !SV.on) status_line(hint, DIM);
    }
    softkeys();
    if (copying()) {                             /* the copy waits for its pad: said for as long as it waits */
        char m[48] = "COPY ", t[8]; pad_name(copy_from, t); scat(m, t, sizeof m); scat(m, " – HIT THE PAD IT GOES TO", sizeof m);
        int w = vg_text_width(m, VG_SMALL) + 20; vg_round(240 - w / 2, 252, w, 24, 5, GREEN); vg_text(m, 240, 257, VG_SMALL, 0x111214, VG_CENTER);
    }
    if (tap_fl.t && ms_now - tap_fl.t < 200u && tap_fl.w > 0) vg_frame(tap_fl.x, tap_fl.y, tap_fl.w, tap_fl.h, 2, 0xFFFFFF);   /* (what the tap took) */
    toast_draw();
    vf_end(PG_RGB[page]);
    lights();
}

/* (2.1) CHOP's cuts, kept by the audio flow while the page is up: before, the draw cut again each frame – now it only
   shows them. Cut again when what they come from changed (the pad, its sample, its region, MODE / SLICES / SENS). */
static void chop_watch(void)
{
    static uint32_t sig[8]; uint32_t a = 0, b = 0; int s = chop_region(&a, &b);
    uint32_t n[8] = { (uint32_t)sel, (uint32_t)s, s >= 0 ? SM[s].id : 0, a, b,
                      (uint32_t)chop_mode * 1000000u + (uint32_t)chop_n * 1000u + (uint32_t)chop_sens, (uint32_t)chop_manual, mc_id };
    int same = 1; for (int i = 0; i < 8; i++) if (n[i] != sig[i]) same = 0;
    if (same) return;
    for (int i = 0; i < 8; i++) sig[i] = n[i];
    chop_calc(); chop_cur_ok();
}
