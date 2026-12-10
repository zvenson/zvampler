/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER 2.0 – the projects: up to eight in memory at once, as on the old MPCs. A project is everything a song needs:
 * its 64 pads (which sample, how it plays), 16 SEQs, the song, the tracks' channels, the master, the tempo. The samples
 * are shared – a sound two projects use lies in the pool once (smp_media.h: lq_share).
 *   playing  the arrays are PADS[prj] … (smp_core.h: PAD = PADS[prj]); the rest of a project – tempo, swing, the SEQ
 *            it is on … – lies in the globals while it plays and in PV[k] while it waits (prj_keep / prj_take)
 *   switch   stopped: at once · playing: when the SEQ's pass ends (prj_next, smp_seq.h: seq_fire), the new one from its
 *            start; what the old one plays rings out with its own pads (voice_t.prj), held notes are let go
 *   saved    each in the own storage as p<n>/kit.bin + p<n>/seq.bin, the set (which are there, their names, the playing
 *            one) as set.bin; a ZVAMPLER before 2.0 had kit.bin + seq.bin – they become project 1 */

typedef struct {
    uint8_t used, kit_dirty, seq_dirty, pad0;
    char name[24];
    float bpm, swing, quant, repeat, metro, chop_mode, chop_n, chop_sens;
    int32_t launch_bar, nsong, pat, sel, bank, trk_sel;
    uint16_t mute_m, pad1;
} prj_v;
static prj_v PV[NPRJ];
static int prj_tempo, set_dirty;                 /* prj_tempo: a switch – the host hears the new tempo (from the draw) */

static void prj_keep(void)                       /* the playing project's globals into its PV */
{
    prj_v *V = &PV[prj];
    V->bpm = bpm; V->swing = swing; V->quant = quant; V->repeat = repeat; V->metro = metro;
    V->chop_mode = chop_mode; V->chop_n = chop_n; V->chop_sens = chop_sens;
    V->launch_bar = launch_bar; V->nsong = nsong; V->pat = pat; V->sel = sel; V->bank = bank; V->trk_sel = trk_sel;
    V->mute_m = mute_m; V->kit_dirty = (uint8_t)kit_dirty; V->seq_dirty = (uint8_t)seq_dirty;
}
static void prj_take(int k)                      /* project k's PV into the globals: it is the playing one now */
{
    const prj_v *V = &PV[k]; prj = k;
    bpm = V->bpm; swing = V->swing; quant = V->quant; repeat = V->repeat; metro = V->metro;
    chop_mode = V->chop_mode; chop_n = V->chop_n; chop_sens = V->chop_sens;
    launch_bar = V->launch_bar; nsong = V->nsong; pat = V->pat; sel = V->sel; bank = V->bank; trk_sel = V->trk_sel;
    mute_m = V->mute_m; kit_dirty = V->kit_dirty; seq_dirty = V->seq_dirty;
}
static void prj_name_default(int k) { scopy(PV[k].name, "PROJECT ", sizeof PV[k].name); char t[4]; scat(PV[k].name, vg_itoa(k + 1, t), sizeof PV[k].name); }
static void prj_defaults(int k)                  /* an empty project (nothing loaded – its pads hold no samples) */
{
    prj_v *V = &PV[k];
    __builtin_memset(V, 0, sizeof *V);
    V->bpm = 92; V->swing = 55; V->quant = 3; V->repeat = 3; V->metro = 1; V->chop_n = 16; V->chop_sens = 50;
    V->launch_bar = 1; V->nsong = 1;
    prj_name_default(k);
    for (int i = 0; i < NSLOT; i++) pad_defaults(&PADS[k][i]);
    __builtin_memset(PATS[k], 0, sizeof PATS[k]);
    for (int i = 0; i < NPAT; i++) for (int t = 0; t < NTRK; t++) PATS[k][i].bars[t] = 2;
    __builtin_memset(SONGS[k], 0, sizeof SONGS[k]); SONGS[k][0] = (song_t){0, 1};
    __builtin_memset(CHS[k], 0, sizeof CHS[k]); __builtin_memset(TTYPE[k], 0, NTRK); __builtin_memset(TSLOT[k], 0, NTRK);
    MFS[k] = MF0; FX2S[k] = FX20; __builtin_memset(TSNDS[k], 0, sizeof TSNDS[k]);
    for (int t = 0; t < NTRK; t++) TOBS[k][t] = (tob_t){0};
}
static void prj_init(void) { for (int k = 0; k < NPRJ; k++) prj_defaults(k); PV[0].used = 1; prj_take(0); }
static int prj_count(void) { int n = 0; for (int k = 0; k < NPRJ; k++) n += PV[k].used; return n; }

/* the switch itself (from seq_fire at a pass's end, or at once when stopped) – the caller places the new SEQ */
static void prj_switch(int k)
{
    if (k < 0 || k >= NPRJ || k == prj || !PV[k].used) { prj_next = -1; return; }
    for (int i = 0; i < NVOICE; i++) {           /* the old one rings out: held notes and loops are let go */
        voice_t *V = &VO[i];
        if (V->on && V->prj == prj && (V->from_key || PAD[V->pad].mode != MODE_ONESHOT)) V->stage = 3;
    }
    rel_midi_all(); nrel = 0; repeat_held = 0; __builtin_memset(held, 0, sizeof held);
    prj_keep(); prj_take(k);
    undo_of = -1; CS.s = -1; pat_next = -1; mute_want = 0; prj_next = -1;
    song_at = 0; song_rep = 0; if (song_on) pat = SONG[0].pat;
    prj_tempo = 1; set_dirty = 1;
}
static void prj_choose(int k)                    /* the UI: stopped at once, playing when the SEQ's pass ends */
{
    if (k < 0 || k >= NPRJ || !PV[k].used) return;
    if (k == prj) { prj_next = -1; return; }
    if (!playing) { prj_switch(k); pos = 0; pat_base = 0; return; }
    prj_next = k;
}
static void prj_new(int k)                       /* an empty project in slot k */
{
    prj_defaults(k); PV[k].used = 1; PV[k].kit_dirty = PV[k].seq_dirty = 1; set_dirty = 1;
}
static void prj_copy(int from, int k)            /* project `from` into slot k – the samples are shared, nothing is loaded */
{
    if (from == prj) prj_keep();
    for (int i = 0; i < NSLOT; i++) { int s = PADS[from][i].smp; PADS[k][i] = PADS[from][i]; PADS[k][i].smp = -1; pad_set_sample_in(k, i, s); }
    __builtin_memcpy(PATS[k], PATS[from], sizeof PATS[k]); __builtin_memcpy(SONGS[k], SONGS[from], sizeof SONGS[k]);
    __builtin_memcpy(CHS[k], CHS[from], sizeof CHS[k]); __builtin_memcpy(TTYPE[k], TTYPE[from], NTRK); __builtin_memcpy(TSLOT[k], TSLOT[from], NTRK);
    MFS[k] = MFS[from]; FX2S[k] = FX2S[from]; __builtin_memcpy(TSNDS[k], TSNDS[from], sizeof TSNDS[k]); __builtin_memcpy(TOBS[k], TOBS[from], sizeof TOBS[k]); PV[k] = PV[from];
    char nm[24]; scopy(nm, PV[from].name, 18); scat(nm, " COPY", sizeof nm); scopy(PV[k].name, nm, sizeof PV[k].name);
    PV[k].used = 1; PV[k].kit_dirty = PV[k].seq_dirty = 1; set_dirty = 1;
}
static void prj_clear(int k)                     /* slot k empty: its samples go, if no other project has them */
{
    if (k == prj) return;
    if (prj_next == k) prj_next = -1;
    for (int i = 0; i < NSLOT; i++) pad_set_sample_in(k, i, -1);
    prj_defaults(k); set_dirty = 1;
    for (int i = 0; i < nlq; i++) if (lq[i] / NSLOT == k) lq[i--] = lq[--nlq];   /* (still waiting for its files: not any more) */
}
static uint32_t prj_mb(int k)                    /* what its samples take in the pool, in MB (shared ones counted fully) */
{
    uint8_t seen[MAXSMP] = {0}; uint32_t v = 0;
    for (int i = 0; i < NSLOT; i++) { int s = PADS[k][i].smp; if (s >= 0 && SM[s].used && !seen[s]) { seen[s] = 1; v += SM[s].frames * SM[s].ch; } }
    return (v * 2u + (1u << 19)) >> 20;
}

/* ---- the own storage ------------------------------------------------------------------------------------------- */
#define SET_MAGIC 0x31544553u                    /* "SET1" */
typedef struct { uint32_t magic, size; int32_t cur; uint8_t used[NPRJ]; char name[NPRJ][24]; } set_t;
static void set_write(void)
{
    set_t S; __builtin_memset(&S, 0, sizeof S);
    S.magic = SET_MAGIC; S.size = sizeof S; S.cur = prj;
    for (int k = 0; k < NPRJ; k++) { S.used[k] = PV[k].used; scopy(S.name[k], PV[k].name, 24); }
    if (sw_put("set.bin", &S, sizeof S) == 0) set_dirty = 0;   /* (2.1: the control flow writes it) */
}
static void prj_read_one(int k) { prj_take(k); if (kit_read()) seq_read(); prj_keep(); }
static int set_read(void)                        /* 1 = there was a set: every project of it read (their files load meanwhile) */
{
    set_t S;
    if (vibe_store_read("set.bin", &S, sizeof S) != (int)sizeof S || S.magic != SET_MAGIC || S.size != sizeof S) return 0;
    int cur = S.cur >= 0 && S.cur < NPRJ && S.used[S.cur] ? S.cur : 0;
    for (int k = 0; k < NPRJ; k++) if (S.used[k]) { PV[k].used = 1; scopy(PV[k].name, S.name[k], sizeof PV[k].name); }
    PV[cur].used = 1;
    for (int k = 0; k < NPRJ; k++) if (PV[k].used && k != cur) prj_read_one(k);
    prj_read_one(cur);                           /* (the playing one last: its input settings are the ones that count) */
    prj_take(cur);
    return 1;
}
/* written from md_work (smp_media.h), the kit's files all in: the playing project a moment after its last change, the
   waiting ones at once (they changed before a switch), then the set */
static void prj_save(void)                       /* (2.1: the audio flow, every block – one project's files at most per block) */
{
    if (kit_dirty && ms_now - kit_t0 > 1500u) { kit_write(); return; }
    for (int k = 0; k < NPRJ; k++) if (k != prj && PV[k].used && (PV[k].kit_dirty || PV[k].seq_dirty)) {
        int cur = prj; prj_keep(); prj_take(k);
        kit_dirty = 1; seq_dirty = 1; kit_write();
        prj_keep(); prj_take(cur);
        return;
    }
    if (set_dirty) set_write();
}

/* ---- a project or the whole set as a file: "VIBE FM/sampler/<name>.zvp" / ".zvs" on the host's writing source ------ *
 * The project's own-storage files (kit.bin, fx.bin, seq.bin) packed into one blob (smp_core.h: arc), the samples by
 * their paths – a sample only in memory (recorded, chopped, resampled) is saved as a WAV first. Loading puts the
 * project into a slot and its files come as a kit's do (lq, shared when another project has them already). */
#define ZVP_MAGIC 0x3150565Au                    /* "ZVP1" */
#define ZVS_MAGIC 0x3153565Au                    /* "ZVS1" */
typedef struct { uint32_t magic, size; char name[24]; uint32_t len; } zvp_head;   /* + len bytes: the blob */
typedef struct { uint32_t magic, size, n, cur; } zvs_head;                         /* + n × (u32 slot, zvp_head, blob) */
#define FBN (6u << 20)
static uint8_t FB[FBN];                          /* the file, as written or read */
static struct {
    int on, set, k, stage, h, wait;              /* stage: 0 its samples into WAVs, then the file built (a set: a project a
                                                    block) · 3 the file made · 1 the file written · 2 waits for WRITTEN */
    int ex, nset, chk;                           /* (2.1) building a set: the next project, how many are in, checked */
    uint32_t len, at; uint64_t size;             /* reading: what is in FB, the file's size */
    char path[VIBE_MEDIA_PATH], name[48];
} PF;

static int prj_unsaved(int k)                    /* a pad of project k plays a sample no file holds */
{
    for (int i = 0; i < NSLOT; i++) { const pad_t *P = &PADS[k][i]; if (P->smp >= 0 && SM[P->smp].used && (P->dirty || !P->path[0])) return 1; }
    return 0;
}
static void prj_wipe(int k)                      /* slot k empty, the playing one too (a set coming) */
{
    if (prj_next == k) prj_next = -1;
    for (int i = 0; i < NSLOT; i++) pad_set_sample_in(k, i, -1);
    prj_defaults(k);
    for (int i = 0; i < nlq; i++) if (lq[i] / NSLOT == k) lq[i--] = lq[--nlq];
}
static uint32_t prj_export(int k, uint8_t *dst, uint32_t max)   /* project k's files into dst: their length (0 = too big) */
{
    int cur = prj; prj_keep(); prj_take(k);
    int kd = kit_dirty, sd = seq_dirty; uint32_t kt = kit_t0;
    arc_begin(dst, max); seq_dirty = 1; kit_write(); arc_on = 0;
    kit_dirty = kd; seq_dirty = sd; kit_t0 = kt;
    prj_keep(); prj_take(cur);
    return arc_full ? 0 : arc_len;
}
static void prj_import(int k, const char *name, uint8_t *a, uint32_t n)   /* a project's files into slot k */
{
    int cur = prj, so = song_on; prj_keep();
    prj_wipe(k); PV[k].used = 1; scopy(PV[k].name, name, sizeof PV[k].name);
    prj_take(k);
    arc = a; arc_len = n; arc_on = 1;
    if (kit_read()) seq_read();
    arc_on = 0;
    kit_dirty = 1; seq_dirty = 1; kit_t0 = ms_now;   /* (into the own storage too, as it is now) */
    prj_keep(); prj_take(cur); song_on = so; set_dirty = 1;
}

static void kit_import(int k, uint8_t *a, uint32_t n)   /* KIT ONLY: a project file's pads (samples, their settings) into
                                                 * project k – its SEQs, tracks, effects and master stay */
{
    int cur = prj, so = song_on; prj_keep(); prj_take(k);
    for (int i = 0; i < NSLOT; i++) pad_set_sample_in(k, i, -1);
    for (int i = 0; i < nlq; i++) if (lq[i] / NSLOT == k) lq[i--] = lq[--nlq];
    master_t mf = MF; fx2_t fx = FX2; float ts[NTRK][SND_N]; tob_t tob[NTRK];
    __builtin_memcpy(ts, TSND, sizeof ts); __builtin_memcpy(tob, TOB, sizeof tob);
    float ch[3] = { chop_mode, chop_n, chop_sens };
    arc = a; arc_len = n; arc_on = 1; kit_read(); arc_on = 0;
    MF = mf; FX2 = fx; __builtin_memcpy(TSND, ts, sizeof ts); __builtin_memcpy(TOB, tob, sizeof tob);
    chop_mode = ch[0]; chop_n = ch[1]; chop_sens = ch[2];
    kit_dirty = 1; kit_t0 = ms_now; PV[k].used = 1;
    prj_keep(); prj_take(cur); song_on = so; set_dirty = 1;
}
static int pf_kit;                               /* PROJECT · LOAD: KIT ONLY (F6) – a .zvp's pads into the chosen project */
static void pf_save(int k, int set)              /* the UI: project k (or the set) into a file */
{
    if (PF.on) { say("WAIT – STILL ON A FILE"); return; }
    __builtin_memset(&PF, 0, sizeof PF); PF.on = 1; PF.set = set; PF.k = k;
    int n = 0;
    for (int j = 0; j < NPRJ; j++) if (PV[j].used && (set || j == k)) for (int i = 0; i < NSLOT; i++) {
        const pad_t *P = &PADS[j][i]; if (P->smp >= 0 && SM[P->smp].used && (P->dirty || !P->path[0])) { sv_queue(P->smp); n++; }
    }
    say(n ? "SAVING ITS NEW SAMPLES FIRST ..." : "SAVING ...");
}
static void pf_load(const char *path)            /* the UI: a .zvp into slot prj_cur … (smp_ui.h), a .zvs as the whole set */
{
    if (PF.on) { say("WAIT – STILL ON A FILE"); return; }
    __builtin_memset(&PF, 0, sizeof PF); PF.on = 1; PF.stage = 10; scopy(PF.path, path, sizeof PF.path);
    say("READING ...");
}
static int pf_target;                            /* the slot a .zvp goes into (the UI sets it) */
static void pf_done(const char *m) { PF.on = 0; if (m) say(m); }
static void pf_parse(void)                       /* the file is in FB: into its slot, or the whole set */
{
    uint32_t magic; __builtin_memcpy(&magic, FB, 4);
    if (magic == ZVP_MAGIC && PF.len >= sizeof(zvp_head)) {
        zvp_head H; __builtin_memcpy(&H, FB, sizeof H);
        if (H.len > PF.len - sizeof H) { pf_done("NOT A ZVAMPLER PROJECT"); return; }
        H.name[23] = 0;
        if (pf_kit) { kit_import(pf_target, FB + sizeof H, H.len); char m[48]; scopy(m, "KIT OF ", sizeof m); scat(m, H.name, sizeof m); scat(m, " LOADED", sizeof m); pf_done(m); return; }
        prj_import(pf_target, H.name, FB + sizeof H, H.len);
        char m[48]; scopy(m, H.name, sizeof m); scat(m, " LOADED", sizeof m); pf_done(m); return;
    }
    if (magic == ZVS_MAGIC && pf_kit) { pf_done("KIT ONLY: CHOOSE A PROJECT (.ZVP), NOT A SET"); return; }
    if (magic == ZVS_MAGIC && PF.len >= sizeof(zvs_head)) {
        if (playing) { pf_done("STOP FIRST – A SET REPLACES ALL PROJECTS"); return; }
        zvs_head S; __builtin_memcpy(&S, FB, sizeof S);
        for (int k = 0; k < NPRJ; k++) prj_wipe(k);
        uint32_t at = sizeof S; int first = -1;
        for (uint32_t e = 0; e < S.n && at + 4 + sizeof(zvp_head) <= PF.len; e++) {
            uint32_t slot; zvp_head H; __builtin_memcpy(&slot, FB + at, 4); __builtin_memcpy(&H, FB + at + 4, sizeof H); at += 4 + sizeof H;
            if (H.len > PF.len - at) break;
            H.name[23] = 0;
            if (slot < NPRJ) { prj_import((int)slot, H.name, FB + at, H.len); if (first < 0) first = (int)slot; }
            at += (H.len + 3u) & ~3u;
        }
        int cur = S.cur < NPRJ && PV[S.cur].used ? (int)S.cur : first >= 0 ? first : 0;
        PV[cur].used = 1; prj_take(cur); pos = 0; pat_base = 0; prj_tempo = 1; set_dirty = 1;
        pf_done("SET LOADED"); return;
    }
    pf_done("NOT A ZVAMPLER PROJECT OR SET");
}
static void pf_write_step(void)                  /* the file, a piece per answer of the control flow (2.1) */
{
    if (PF.at >= PF.len) { a_close(PF.h, 1); PF.stage = 2; PF.wait = 1; return; }
    int n = (int)(PF.len - PF.at); if (n > RPC_PAY) n = RPC_PAY;
    int r = a_append(RPC_FILE, PF.h, FB + PF.at, n);
    if (r == VIBE_MEDIA_PENDING) return;
    if (r < 0) { a_close(PF.h, 0); pf_done("SAVING FAILED – CARD FULL OR GONE"); return; }
    PF.at += (uint32_t)n;
}
static void pf_step(void)                        /* from md_work */
{
    if (!PF.on || PF.wait) return;
    if (PF.stage == 0) {                         /* its samples first: when the WAVs are written, every pad has a path */
        if (saving()) return;
        if (!PF.chk) {
            for (int j = 0; j < NPRJ; j++) if (PV[j].used && (PF.set || j == PF.k) && prj_unsaved(j)) { pf_done("A SAMPLE COULD NOT BE SAVED – NO CARD?"); return; }
            PF.chk = 1; PF.ex = 0; PF.nset = 0; PF.len = sizeof(zvs_head);
            return;                              /* (2.1: the file is built from the next block on – a piece per block) */
        }
        if (!PF.set) {
            zvp_head H; __builtin_memset(&H, 0, sizeof H); H.magic = ZVP_MAGIC; scopy(H.name, PV[PF.k].name, sizeof H.name);
            H.len = prj_export(PF.k, FB + sizeof H, FBN - sizeof H); if (!H.len) { pf_done("PROJECT TOO BIG"); return; }
            PF.len = sizeof H + H.len; H.size = PF.len; __builtin_memcpy(FB, &H, sizeof H);
            scopy(PF.name, PV[PF.k].name, 40); scat(PF.name, ".zvp", sizeof PF.name);
        } else {
            while (PF.ex < NPRJ && !PV[PF.ex].used) PF.ex++;
            if (PF.ex < NPRJ) {                  /* one project this block */
                int k = PF.ex++; uint32_t at = PF.len;
                zvp_head H; __builtin_memset(&H, 0, sizeof H); H.magic = ZVP_MAGIC; scopy(H.name, PV[k].name, sizeof H.name);
                if (at + 4 + sizeof H >= FBN) { pf_done("SET TOO BIG"); return; }
                H.len = prj_export(k, FB + at + 4 + sizeof H, FBN - at - 4 - sizeof H); if (!H.len) { pf_done("SET TOO BIG"); return; }
                uint32_t slot = (uint32_t)k; H.size = sizeof H + H.len;
                __builtin_memcpy(FB + at, &slot, 4); __builtin_memcpy(FB + at + 4, &H, sizeof H);
                PF.len = at + 4 + sizeof H + ((H.len + 3u) & ~3u); PF.nset++;
                return;
            }
            zvs_head S = { ZVS_MAGIC, PF.len, (uint32_t)PF.nset, (uint32_t)prj }; __builtin_memcpy(FB, &S, sizeof S);
            scopy(PF.name, "SET", sizeof PF.name); scat(PF.name, ".zvs", sizeof PF.name);
        }
        PF.stage = 3;
    }
    if (PF.stage == 3) {                         /* the file on the writing source */
        int h = a_create(RPC_FILE, PF.name, PF.path, sizeof PF.path);
        if (h == VIBE_MEDIA_PENDING) return;
        if (h < 0) { pf_done("NO PLACE TO SAVE"); return; }
        PF.h = h; PF.at = 0; PF.stage = 1;
    }
    if (PF.stage == 1) { pf_write_step(); return; }
    if (PF.stage == 10) {                        /* reading: how big */
        int r = a_stat(RPC_FILE, PF.path, &PF.size);
        if (r == VIBE_MEDIA_PENDING) return;
        if (r != 1 || PF.size < 8 || PF.size > FBN) { pf_done(r != 1 ? "CANNOT READ FILE" : "FILE TOO BIG"); return; }
        PF.len = 0; PF.stage = 11;
    }
    if (PF.stage == 11) {
        if (PF.len < PF.size) {                  /* (2.1: a piece per answer of the control flow) */
            int want = (int)(PF.size - PF.len); if (want > 65536) want = 65536;
            int r = a_read(RPC_FILE, PF.path, PF.len, FB + PF.len, want);
            if (r == VIBE_MEDIA_PENDING) return;
            if (r <= 0) { pf_done("CANNOT READ FILE"); return; }
            PF.len += (uint32_t)r;
        }
        if (PF.len >= PF.size) pf_parse();
    }
}
static void pf_written(int ok)                   /* the host: the file is there */
{
    PF.wait = 0;
    if (!ok) { pf_done("SAVING FAILED"); return; }
    const char *f = PF.path; for (const char *p = PF.path; *p; p++) if (*p == '/') f = p + 1;
    char m[64] = "SAVED "; scat(m, f, sizeof m); pf_done(m);
}
