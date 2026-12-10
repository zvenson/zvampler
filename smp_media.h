/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER – files (SDK 13 media, docs/protokoll.md 13a): the browser over the host's sources, loading WAV and MP3 onto a
 * pad, saving a pad's sample as a WAV into "VIBE FM/sampler/", and the kit (which file on which pad, how it plays) in the
 * firmware's own storage, so the pads come back after a restart.
 * 2.1, two flows (smp_flows.h): the steps (md_work) run in the audio flow, a small piece per block – the model is its.
 * Their host calls go through the control flow (a_sources, a_create … answer VIBE_MEDIA_PENDING until it made them, as
 * the host itself does when it has not fetched something yet); the loader reads and decodes in the control flow. */
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#include "minimp3.h"

/* ---------------------------------------------------------------- the browser ----------------------------------- */
#define MAXE 256
typedef struct { uint8_t dir; uint32_t bytes; char name[200], label[48]; } entry_t;   /* label: a source's name ("VIBE", the stick's) */
static entry_t ENT[MAXE];
static int nent, b_sel, b_top, b_want = 1, b_more, has_media = -1;
static char b_cur[VIBE_MEDIA_PATH];             /* "" = the sources */
static char srcs[2048], b_back[200];          /* b_back: the folder we came up from (selected again) */

static int playable(const char *n) { return has_ext(n, ".wav") || has_ext(n, ".mp3"); }
static int is_proj(const char *n) { return has_ext(n, ".zvp") || has_ext(n, ".zvs"); }   /* a project, a set (smp_prj.h) */
static int b_proj;                               /* the browser looks for projects and sets, not sounds */

/* the firmware's own storage as one more source, "@own" (the browser puts the demo kit there: runtime/web/firmware/
   sampler.seed). Its files read at once – no PENDING. */
#define OWN "@own/"
static int is_own(const char *p) { return p[0] == '@' && p[1] == 'o' && p[2] == 'w' && p[3] == 'n' && p[4] == '/'; }
static int md_read(const char *p, uint64_t off, void *b, int n) { if (!is_own(p)) return vibe_media_read(p, off, b, n); int r = vibe_store_read_at(p + 5, (int)off, b, n); return r < 0 ? -1 : r; }
static int md_stat(const char *p, uint64_t *bytes) { if (!is_own(p)) { int64_t mt; return vibe_media_stat(p, bytes, &mt); } int r = vibe_store_size(p + 5); if (r < 0) return -1; *bytes = (uint64_t)r; return 1; }
/* (2.1) the own storage's sounds, listed once at the start (vibe_on_init, alone – the store is the control flow's later;
   its sounds are the demo kit the host put there, ours are only .bin files) */
static struct { char name[200]; uint32_t bytes; } OWNS[64]; static int nown;
static void own_scan(void)
{
    static char b[8192]; int r = vibe_store_list(b, sizeof b - 1); if (r < 0) r = 0; b[r] = 0; nown = 0;
    for (char *p = b; *p && nown < 64; ) {
        char *nl = p; while (*nl && *nl != '\n') nl++; char c = *nl; *nl = 0;
        if (playable(p)) { scopy(OWNS[nown].name, p, sizeof OWNS[nown].name); int sz = vibe_store_size(p); OWNS[nown].bytes = sz > 0 ? (uint32_t)sz : 0; nown++; }
        *nl = c; p = c ? nl + 1 : nl;
    }
}
static int own_has_sound(void) { return nown > 0; }

static void b_open_dir(const char *p) { scopy(b_cur, p, sizeof b_cur); nent = 0; b_more = 0; b_sel = b_top = 0; b_want = 1; b_back[0] = 0; }
static void b_up(void)
{
    int n = slen(b_cur); while (n > 0 && b_cur[n - 1] != '/') n--;
    scopy(b_back, b_cur + n, sizeof b_back);
    if (n > 0) b_cur[n - 1] = 0; else b_cur[0] = 0;
    nent = 0; b_more = 0; b_sel = b_top = 0; b_want = 1;
}
static void b_step(void)
{
    if (!b_want) return;
    static char buf[8192];
    if (b_cur[0] && !nent) {                     /* in a folder: first ".." = one up (the MPK has no RETURN) – a fresh folder points at what is in it */
        entry_t *E = &ENT[nent++]; scopy(E->name, "..", sizeof E->name); scopy(E->label, "BACK", sizeof E->label); E->dir = 1; E->bytes = 0;
        if (!b_back[0]) b_sel = 1;
    }
    if (!b_cur[0]) {                             /* the sources: one line each, "<key>\t<flags>\t<label>" */
        int r = a_sources(srcs, sizeof srcs - 1);
        if (r == VIBE_MEDIA_PENDING) return;     /* (2.1: the control flow asks the host – the next block) */
        has_media = r >= 0; b_want = 0; nent = 0;
        if (!b_proj && own_has_sound()) { entry_t *E = &ENT[nent++]; scopy(E->name, "@own", sizeof E->name); scopy(E->label, "DEMOS & OWN", sizeof E->label); E->dir = 1; E->bytes = 0; if (b_back[0] && !__builtin_strcmp(b_back, "@own")) b_sel = 0; }
        if (r <= 0) return;
        srcs[r] = 0;
        for (char *p = srcs; *p && nent < MAXE; ) {
            char *nl = p; while (*nl && *nl != '\n') nl++;
            char *t = p; while (t < nl && *t != '\t') t++;
            entry_t *E = &ENT[nent++]; int k = 0;
            for (char *c = p; c < t && k < (int)sizeof E->name - 1; c++) E->name[k++] = *c;
            E->name[k] = 0; E->dir = 1; E->bytes = 0;
            const char *lb = t < nl ? t + 1 : nl; while (lb < nl && *lb != '\t') lb++; if (lb < nl) lb++;
            k = 0; while (lb < nl && k < (int)sizeof E->label - 1) E->label[k++] = *lb++;
            E->label[k] = 0; if (!k) scopy(E->label, E->name, sizeof E->label);
            if (b_back[0] && !__builtin_strcmp(E->name, b_back)) b_sel = nent - 1;
            p = *nl ? nl + 1 : nl;
        }
        return;
    }
    if (!__builtin_strcmp(b_cur, "@own")) {     /* the own storage: every sound, with its folders in the name */
        b_want = 0;
        for (int i = 0; i < nown && nent < MAXE; i++) { entry_t *E = &ENT[nent++]; E->dir = 0; scopy(E->name, OWNS[i].name, sizeof E->name); E->label[0] = 0; E->bytes = OWNS[i].bytes; }
        return;
    }
    for (int guard = 0; guard < 8 && b_want; guard++) {   /* page after page, folders and our files only */
        int r = a_list(b_cur, b_more, buf, sizeof buf - 1);
        if (r == VIBE_MEDIA_PENDING) return;
        if (r < 0) { say("FOLDER GONE"); b_up(); return; }
        if (r == 0) { b_want = 0; return; }
        buf[r] = 0;
        for (char *p = buf; *p; ) {
            char *nl = p; while (*nl && *nl != '\n') nl++;
            *nl = 0; b_more++;
            const char *f1 = p + 2, *f2 = f1; while (*f2 && *f2 != '\t') f2++; if (*f2) f2++;
            if (nent < MAXE && (p[0] == 'd' || (b_proj ? is_proj(f2) : playable(f2)))) {
                entry_t *E = &ENT[nent++]; E->dir = p[0] == 'd';
                E->bytes = 0; for (const char *c = f1; *c >= '0' && *c <= '9'; c++) E->bytes = E->bytes * 10 + (uint32_t)(*c - '0');
                scopy(E->name, f2, sizeof E->name); E->label[0] = 0;
                if (b_back[0] && !__builtin_strcmp(E->name, b_back)) b_sel = nent - 1;
            }
            p = nl + 1; if (p > buf + r) break;
        }
        if (nent >= MAXE) b_want = 0;
    }
}
static void b_refresh(void) { nent = 0; b_more = 0; b_want = 1; }
static void wd_refresh(void)                     /* the control flow: where this firmware's files are written, "<source>/VIBE FM/sampler"
                                                 * ("" = the sources) – write_dir() (smp_flows.h) gives it to the audio flow */
{
    static char sb[2048]; char *d = wd_b[(wd_i + 1u) & 1u]; d[0] = 0;
    int r = vibe_media_sources(sb, sizeof sb - 1); if (r == VIBE_MEDIA_PENDING) return;
    if (r < 0) r = 0; sb[r] = 0;
    for (char *p = sb; *p; ) {
        char *nl = p; while (*nl && *nl != '\n') nl++;
        char *t = p; while (t < nl && *t != '\t') t++;
        int w = 0; for (char *c = t + 1; c < nl && *c != '\t'; c++) if (*c == 'w') w = 1;
        if (w && t - p < 60) { int k = 0; for (char *c = p; c < t; c++) d[k++] = *c; d[k] = 0; scat(d, "/VIBE FM/sampler", 96); break; }
        p = *nl ? nl + 1 : nl;
    }
    if (!__builtin_strcmp(d, wd_b[wd_i & 1u])) return;
    VIBE_RELEASE(); wd_i = wd_i + 1u;
}

/* ---------------------------------------------------------------- loading ---------------------------------------- *
 * 2.1, two flows: the control flow reads the file and decodes it (ld_ctl: WAV / MP3 into the FIFO PQ – the host's media,
 * the slow part), the audio flow takes the frames into the pool (ld_audio: w_put, a piece per block) and makes the pad
 * of them (ld_finish). One load at a time: the audio flow asks (ld_req), the control flow answers with the format
 * (ld_fmt) and at the end (ld_end); a load the audio flow cut short (the pool full, 5 minutes) says ld_stop and waits for
 * the end before the next one (what is still in the FIFO goes). */
#define LBN 65536
static uint8_t LB[LBN];
static int16_t mp3pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];   /* (minimp3 gives 16 bit: the pool's format) */
static mp3dec_t mp3;
static struct {                                  /* the control flow's: the file being read */
    int on, kind, head;                          /* kind 1 WAV 2 MP3 */
    char path[VIBE_MEDIA_PATH];
    uint64_t off, end, size;                     /* the file: read up to off, its audio ends at end */
    int h, t;                                    /* LB[h, t) read, not used yet */
    int fmt, bits, ch, align, began; float rate; uint32_t maxf, sent; uint64_t hp;
} LD;
/* the audio flow's: the load it asked for (written while none is on, read by the control flow after ld_req) */
static struct { int pad, prj, keep; char path[VIBE_MEDIA_PATH]; } LQ;
static int ld_busy, ld_wopen, ld_drain; static uint32_t ld_drain_n, ld_cur;   /* (ld_cur: the control flow's – the request it works on) */
static volatile uint32_t ld_req, ld_stop;        /* audio → control */
static volatile uint32_t ld_fmt, ld_end;         /* control → audio: request n's format is known · request n ended */
static int ld_fch, ld_err; static float ld_frate; static uint32_t ld_fmaxf; static char ld_msg[48];   /* (written before ld_fmt / ld_end) */
#define PQN (1u << 17)                           /* frames in the FIFO (always two values: mono leaves the second) */
static int16_t PQ[PQN * 2];
static volatile uint32_t pq_w, pq_r;             /* frames, ever counting: control writes pq_w, audio pq_r */
#define LD_PER_BLOCK 8192u                       /* frames the audio flow takes per block (~6 M a second at 64) */
static int lq[NPRJ * NSLOT], nlq;                /* pads waiting for their file (a kit coming back): project * NSLOT + pad */

static int busy_loading(void) { return ld_busy || ld_drain; }
static int busy(void) { return busy_loading() || rs != RS_OFF; }

/* -- the control flow's half -- */
static int ld_fill(void)                         /* more bytes into LB: >0 read, 0 the end, -1 gone, PENDING */
{
    if (LD.h > 0) { __builtin_memmove(LB, LB + LD.h, (size_t)(LD.t - LD.h)); LD.t -= LD.h; LD.h = 0; }
    if (LD.off >= LD.end) return 0;
    int want = LBN - LD.t; if ((uint64_t)want > LD.end - LD.off) want = (int)(LD.end - LD.off);
    if (want <= 0) return 1;
    int r = md_read(LD.path, LD.off, LB + LD.t, want);
    if (r > 0) { LD.t += r; LD.off += (uint64_t)r; }
    return r;
}
static void ld_end_c(int err, const char *why)   /* this load is over: 0 the whole file, 1 cut (5 minutes), -1 failed */
{
    LD.on = 0; ld_err = err; scopy(ld_msg, why ? why : "", sizeof ld_msg);
    VIBE_RELEASE(); ld_end = ld_cur;
}
static void ld_fail(const char *why) { ld_end_c(-1, why); }   /* (what the audio flow wrote at the pool's end is just not kept) */
static void ld_format(int ch, float rate)        /* the audio flow may begin: so many channels, this rate */
{
    LD.ch = ch; LD.rate = rate; LD.maxf = (uint32_t)(MAX_SEC * (rate > 0 ? rate : 48000)); LD.began = 1; LD.sent = 0;
    ld_fch = ch > 1 ? 2 : 1; ld_frate = rate; ld_fmaxf = LD.maxf;
    VIBE_RELEASE(); ld_fmt = ld_cur;
}
static uint32_t pq_room(void) { uint32_t r = pq_r; VIBE_ACQUIRE(); return PQN - (pq_w - r); }
static inline void pq_put(int16_t l, int16_t r) { uint32_t i = (pq_w % PQN) * 2u; PQ[i] = l; PQ[i + 1] = r; }   /* (pq_w moved by pq_done) */
static void pq_done(uint32_t n) { VIBE_RELEASE(); pq_w = pq_w + n; LD.sent += n; }
static int16_t wav16(const uint8_t *s)
{
    switch (LD.bits) {
        case 8: return (int16_t)(((int)s[0] - 128) << 8);
        case 16: return (int16_t)le16(s);
        case 24: return (int16_t)((int)s[1] | (int)(int8_t)s[2] << 8);
        default: if (LD.fmt == 3) { union { uint32_t u; float f; } v; v.u = le32(s); return to16(v.f); } return (int16_t)(le32(s) >> 16);
    }
}
static int ld_at(uint64_t abs, int n)            /* LB holds [abs, abs + n): its index; VIBE_MEDIA_PENDING; -1 = not there */
{
    for (int g = 0; g < 8; g++) {
        uint64_t base = LD.off - (uint64_t)LD.t;  /* (the head is read with h = 0: LB[0] is the file at base) */
        if (abs >= base && abs + (uint64_t)n <= LD.off) return (int)(abs - base);
        if (abs < base || abs + (uint64_t)n > base + LBN) { LD.h = LD.t = 0; LD.off = abs; }
        int r = ld_fill(); if (r == VIBE_MEDIA_PENDING) return r; if (r <= 0) return -1;
    }
    return -1;
}
static int ld_head(void)                         /* 1 = ready to read the audio, 0 = not yet, -1 = failed */
{
    int i = ld_at(0, 16);
    if (i == VIBE_MEDIA_PENDING) return 0;
    if (i < 0) { ld_fail("CANNOT READ FILE"); return -1; }
    if (eq4(LB + i, "RIFF") && eq4(LB + i + 8, "WAVE")) {
        if (!LD.hp) LD.hp = 12;
        for (;;) {                               /* the chunks, one after the other, until "data" */
            int j = ld_at(LD.hp, 8);
            if (j == VIBE_MEDIA_PENDING) return 0;
            if (j < 0) { ld_fail("WAV WITHOUT AUDIO"); return -1; }
            uint32_t len = le32(LB + j + 4);
            if (eq4(LB + j, "fmt ")) {
                int k = ld_at(LD.hp, 8 + (len < 40 ? (int)len : 40));
                if (k == VIBE_MEDIA_PENDING) return 0;
                if (k < 0 || len < 16) { ld_fail("WAV FORMAT NOT SUPPORTED"); return -1; }
                const uint8_t *f = LB + k + 8;
                LD.fmt = (int)le16(f); LD.ch = (int)le16(f + 2); LD.rate = (float)le32(f + 4); LD.align = (int)le16(f + 12); LD.bits = (int)le16(f + 14);
                if (LD.fmt == 0xFFFE && len >= 26) LD.fmt = (int)le16(f + 24);   /* WAVE_FORMAT_EXTENSIBLE: the sub format */
            }
            if (eq4(LB + j, "data")) {
                uint64_t a = LD.hp + 8;
                if (len && a + len < LD.end) LD.end = a + len;
                LD.h = LD.t = 0; LD.off = a;
                break;
            }
            LD.hp += 8 + (uint64_t)len + (len & 1);
        }
        if (!LD.align || LD.rate < 4000 || LD.ch < 1 || !(LD.fmt == 1 || LD.fmt == 3) || !(LD.bits == 8 || LD.bits == 16 || LD.bits == 24 || LD.bits == 32)) { ld_fail("WAV FORMAT NOT SUPPORTED"); return -1; }
        LD.kind = 1;
        ld_format(LD.ch, LD.rate);
    } else {
        LD.kind = 2;
        uint64_t a = 0;
        if (LB[i] == 'I' && LB[i + 1] == 'D' && LB[i + 2] == '3')   /* the ID3 tag (with a cover it can be big): skipped */
            a = 10 + ((uint64_t)(LB[i + 6] & 127) << 21 | (uint64_t)(LB[i + 7] & 127) << 14 | (uint64_t)(LB[i + 8] & 127) << 7 | (LB[i + 9] & 127)) + ((LB[i + 5] & 0x10) ? 10 : 0);
        LD.h = LD.t = 0; LD.off = a;
        mp3dec_init(&mp3);
    }
    LD.head = 0;
    return 1;
}
static void ld_step(void)                        /* the control flow (the draw): a piece of the file into the FIFO */
{
    if (!LD.on) return;
    if (LD.head) {
        if (!LD.size) {                          /* its size first (the end of the audio, ID3v1 at the end of an MP3) */
            uint64_t sz = 0; int r = md_stat(LD.path, &sz);
            if (r == VIBE_MEDIA_PENDING) return;
            if (r != 1) { ld_fail("FILE GONE"); return; }
            LD.size = sz; LD.end = sz;
        }
        if (ld_head() <= 0) return;
    }
    for (int budget = 0; budget < 64; budget++) {
        if (LD.kind == 1) {
            int fr = (LD.t - LD.h) / LD.align;
            if (fr <= 0) {
                int r = ld_fill(); if (r == VIBE_MEDIA_PENDING) return; if (r < 0) { ld_fail("FILE GONE"); return; }
                if (r == 0) { ld_end_c(0, 0); return; }
                continue;
            }
            int cut = 0;
            if (LD.sent + (uint32_t)fr > LD.maxf) { fr = (int)(LD.maxf - LD.sent); cut = 1; }
            if ((uint32_t)fr > pq_room()) { fr = (int)pq_room(); cut = 0; if (!fr) return; }   /* (the FIFO full: the next draw) */
            int bps = LD.bits / 8;
            for (int i = 0; i < fr; i++) { const uint8_t *s = LB + LD.h + i * LD.align; uint32_t k = ((pq_w + (uint32_t)i) % PQN) * 2u; PQ[k] = wav16(s); PQ[k + 1] = LD.ch > 1 ? wav16(s + bps) : 0; }
            LD.h += fr * LD.align; pq_done((uint32_t)fr);
            if (cut) { ld_end_c(1, 0); return; }
            if (budget >= 3) return;             /* WAV: up to ~64 K frames a call */
        } else {
            if (pq_room() < MINIMP3_MAX_SAMPLES_PER_FRAME) return;   /* (a frame must fit whole: the next draw) */
            if (LD.t - LD.h < 16384 && LD.off < LD.end) {
                int r = ld_fill(); if (r == VIBE_MEDIA_PENDING) return; if (r < 0) { ld_fail("FILE GONE"); return; }
            }
            int avail = LD.t - LD.h;
            if (avail <= 0) { if (LD.began) ld_end_c(0, 0); else ld_fail("NOT AN MP3 / WAV"); return; }
            mp3dec_frame_info_t fi;
            int n = mp3dec_decode_frame(&mp3, LB + LD.h, avail, mp3pcm, &fi);
            if (!fi.frame_bytes) { if (LD.off >= LD.end) { if (LD.began) ld_end_c(0, 0); else ld_fail("NOT AN MP3 / WAV"); return; } LD.h = LD.t; continue; }
            LD.h += fi.frame_bytes;
            if (n <= 0) continue;
            if (!LD.began) ld_format(fi.channels, (float)fi.hz);
            int cut = 0;
            if (LD.sent + (uint32_t)n > LD.maxf) { n = (int)(LD.maxf - LD.sent); cut = 1; }
            for (int i = 0; i < n; i++) { uint32_t k = ((pq_w + (uint32_t)i) % PQN) * 2u; PQ[k] = mp3pcm[i * fi.channels]; PQ[k + 1] = fi.channels > 1 ? mp3pcm[i * fi.channels + 1] : 0; }
            pq_done((uint32_t)n);
            if (cut) { ld_end_c(1, 0); return; }
            if (budget >= 12) return;            /* MP3: 12 frames a call (~0.3 s of sound) – the keys wait for the control flow */
        }
    }
}
static void ld_ctl(void)                         /* the control flow: a new load asked for, one cut short, then a piece */
{
    uint32_t q = ld_req; VIBE_ACQUIRE();
    if (q != ld_cur) {
        if (LD.on) { ld_end_c(-1, ""); }         /* (cannot happen: the audio flow asks one at a time) */
        ld_cur = q; __builtin_memset(&LD, 0, sizeof LD);
        LD.on = 1; LD.head = 1; LD.end = ~0ull; scopy(LD.path, LQ.path, sizeof LD.path);
    }
    if (LD.on && ld_stop == ld_cur) { ld_end_c(1, 0); return; }   /* (the audio flow has all it can take) */
    ld_step();
}
static float ld_progress(void) { return LD.end && LD.end != ~0ull ? (float)LD.off / (float)LD.end : 0; }

/* -- the audio flow's half -- */
static void kit_changed(void);
/* the waiting pads (any project) whose file is sample s now: they take it, each with its own start and end */
static void lq_same(int s)
{
    for (int i = 0; i < nlq; i++) {
        pad_t *Q = &PADS[lq[i] / NSLOT][lq[i] % NSLOT];
        if (!__builtin_strcmp(Q->path, LQ.path)) {
            uint32_t a = Q->start, b = Q->end; pad_set_sample_in(lq[i] / NSLOT, lq[i] % NSLOT, s);
            Q->start = a < SM[s].frames ? a : 0; Q->end = b && b <= SM[s].frames && b > Q->start ? b : SM[s].frames; Q->dirty = 0;
            lq[i--] = lq[--nlq];
        }
    }
}
static void ld_start(int pad, const char *path, int keep)
{
    if (rs != RS_OFF) { say("WAIT – STILL RECORDING"); return; }
    if (busy_loading()) { say("WAIT – STILL LOADING"); return; }
    LQ.pad = pad % NSLOT; LQ.prj = keep ? pad / NSLOT : prj; LQ.keep = keep;   /* (keep: pad = project * NSLOT + pad) */
    scopy(LQ.path, path, sizeof LQ.path);
    ld_busy = 1; ld_wopen = 0;
    VIBE_RELEASE(); ld_req = ld_req + 1;
}
static void ld_finish(int cut)                   /* the frames in the pool become the pad's sample (was ld_done) */
{
    int s = w_end(ld_frate);
    ld_busy = 0; ld_wopen = 0;
    if (s < 0) { say("TOO MANY SAMPLES"); return; }
    int keep_prj = prj; prj = LQ.prj;            /* (PAD: the loading pad's project – it may not be the playing one) */
    pad_t *P = &PAD[LQ.pad];
    if (LQ.keep) {                               /* the kit: the pad as it was, and every waiting pad with the same file */
        uint32_t st = P->start, en = P->end;
        pad_set_sample(LQ.pad, s);
        P->start = st < SM[s].frames ? st : 0; P->end = en && en <= SM[s].frames && en > P->start ? en : SM[s].frames;
        lq_same(s);
    } else {
        pad_fresh(LQ.pad, s, 0);
        name_from_path(LQ.path, P->name, sizeof P->name);
        scopy(P->path, LQ.path, sizeof P->path);
        say(cut ? "LOADED – CUT TO WHAT FITS" : "LOADED");
        kit_changed();
    }
    P->dirty = 0;
    prj = keep_prj;
}
static void ld_audio(void)                       /* every block: the FIFO's frames into the pool, the end */
{
    if (ld_drain) {                              /* a load cut short: wait for its end, what is left in the FIFO goes */
        uint32_t e = ld_end; VIBE_ACQUIRE();
        if (e != ld_drain_n) return;
        uint32_t w = pq_w; VIBE_ACQUIRE(); VIBE_RELEASE(); pq_r = w; ld_drain = 0;
        return;
    }
    if (!ld_busy) return;
    uint32_t e = ld_end; VIBE_ACQUIRE(); int ended = e == ld_req;
    if (!ld_wopen) {
        uint32_t f = ld_fmt; VIBE_ACQUIRE();
        if (f != ld_req) {                       /* no format yet: still reading the head – or it failed */
            if (ended) { ld_busy = 0; uint32_t w = pq_w; VIBE_ACQUIRE(); VIBE_RELEASE(); pq_r = w; say(ld_msg[0] ? ld_msg : "CANNOT READ FILE"); }
            return;
        }
        w_begin(ld_fch); ld_wopen = 1;
    }
    uint32_t w = pq_w; VIBE_ACQUIRE();
    uint32_t r = pq_r, k = w - r, room = w_room(); int cut = 0;
    if (k > LD_PER_BLOCK) k = LD_PER_BLOCK;
    if (W.n + k > ld_fmaxf) { k = ld_fmaxf - W.n; cut = 1; }
    if (k > room) { k = room; cut = 1; }
    for (uint32_t i = 0; i < k; i++) { uint32_t j = ((r + i) % PQN) * 2u; w_put(PQ[j], PQ[j + 1]); }
    VIBE_RELEASE(); pq_r = r + k;
    if (cut && !(ended && r + k == w)) {         /* the pool full / 5 minutes: done with what is in, the control flow stops */
        ld_finish(1);
        if (ended) { VIBE_RELEASE(); pq_r = w; } else { ld_drain = 1; ld_drain_n = ld_req; VIBE_RELEASE(); ld_stop = ld_req; }
        return;
    }
    if (ended && r + k == w) {                   /* all of it in */
        if (ld_err < 0) { ld_busy = 0; ld_wopen = 0; say(ld_msg[0] ? ld_msg : "FILE GONE"); return; }
        ld_finish(ld_err == 1 || cut);
    }
}

/* ---------------------------------------------------------------- saving ---------------------------------------- */
static struct { int on, s, h, hdr, wait; uint32_t id, at; char path[VIBE_MEDIA_PATH], name[48]; } SV;
static int sq[MAXSMP], nsq;                      /* samples waiting to be saved */

static void sv_queue(int s) { if (s < 0) return; for (int i = 0; i < nsq; i++) if (sq[i] == s) return; if (SV.on && SV.s == s) return; if (nsq < MAXSMP) sq[nsq++] = s; }
static const pad_t *pad_any(int s)               /* a pad with sample s – the playing project's first, then any (a project saved while another plays) */
{
    if (PAD[sel].smp == s) return &PAD[sel];
    for (int i = 0; i < NSLOT; i++) if (PAD[i].smp == s) return &PAD[i];
    for (int k = 0; k < NPRJ; k++) for (int i = 0; i < NSLOT; i++) if (PADS[k][i].smp == s) return &PADS[k][i];
    return 0;
}
static int sv_budget;                            /* bytes a md_work may still write (a big export must not stall the draw) */
static void sv_step(void)
{
    static uint8_t b[RPC_PAY];                  /* (2.1: a piece per answer of the control flow – 128 KB, ~4 MB a second) */
    if (SV.wait) return;                         /* (closed: the host says WRITTEN when the file is there) */
    for (int guard = 0; guard < 64 && sv_budget > 0; guard++) {
        if (!SV.on) {
            if (!nsq) return;
            SV.s = sq[0]; for (int i = 1; i < nsq; i++) sq[i - 1] = sq[i]; nsq--;
            const pad_t *Q = pad_any(SV.s); if (!Q || !SM[SV.s].used) continue;
            SV.on = 1; SV.h = 0; SV.hdr = 0; SV.at = 0; SV.id = SM[SV.s].id;
            const char *nm = SV.s == CS.s && SM[SV.s].id == CS.id ? CS.name : Q->name;   /* chopped: the name before the chop */
            scopy(SV.name, nm[0] ? nm : "sample", 40); scat(SV.name, ".wav", sizeof SV.name);
        }
        const sample_t *S = &SM[SV.s];
        if (!S->used || S->id != SV.id) { if (SV.h) a_close(SV.h, 0); SV.on = 0; continue; }   /* (it went meanwhile) */
        if (!SV.h) {
            int h = a_create(RPC_SAVE, SV.name, SV.path, sizeof SV.path);
            if (h == VIBE_MEDIA_PENDING) return;
            if (h < 0) { SV.on = 0; nsq = 0; say(has_media ? "NO PLACE TO SAVE" : "NO FILES HERE (SDK 13)"); return; }
            SV.h = h; continue;
        }
        int n, fr = 0;
        if (!SV.hdr) {                           /* RIFF, fmt (PCM, 16 bit), data */
            uint32_t bytes = S->frames * S->ch * 2u;
            const char *ri = "RIFF", *wa = "WAVEfmt ", *da = "data";
            for (int i = 0; i < 4; i++) { b[i] = (uint8_t)ri[i]; b[36 + i] = (uint8_t)da[i]; } for (int i = 0; i < 8; i++) b[8 + i] = (uint8_t)wa[i];
            put32(b + 4, 36 + bytes); put32(b + 16, 16); put16(b + 20, 1); put16(b + 22, S->ch);
            put32(b + 24, (uint32_t)S->rate); put32(b + 28, (uint32_t)S->rate * S->ch * 2u); put16(b + 32, S->ch * 2u); put16(b + 34, 16); put32(b + 40, bytes);
            n = 44;
        } else if (SV.at < S->frames) {
            fr = (int)(S->frames - SV.at); if (fr > (int)sizeof b / 4) fr = (int)sizeof b / 4;
            uint32_t v0 = SV.at * S->ch;
            for (int i = 0; i < fr * S->ch; i++) put16(b + 2 * i, (uint16_t)smp_v(S, v0 + (uint32_t)i));
            n = fr * S->ch * 2;
        } else { a_close(SV.h, 1); SV.h = 0; SV.wait = 1; return; }   /* WRITTEN says when it is there */
        int r = a_append(RPC_SAVE, SV.h, b, n);
        if (r == VIBE_MEDIA_PENDING) return;
        if (r < 0) { a_close(SV.h, 0); SV.h = 0; SV.on = 0; say("SAVING FAILED"); return; }
        if (!SV.hdr) SV.hdr = 1; else SV.at += (uint32_t)fr;
        sv_budget -= n;
    }
}
static void sv_written(int ok)
{
    if (!SV.wait) return;
    SV.wait = 0; SV.on = 0;
    if (!ok) { say("SAVING FAILED"); return; }
    const sample_t *S = &SM[SV.s];
    if (S->used && S->id == SV.id) for (int k = 0; k < NPRJ; k++) for (int i = 0; i < NSLOT; i++) if (PADS[k][i].smp == SV.s) { scopy(PADS[k][i].path, SV.path, sizeof PADS[k][i].path); PADS[k][i].dirty = 0; }   /* (every project that has it) */
    const char *f = SV.path; for (const char *p = SV.path; *p; p++) if (*p == '/') f = p + 1;
    char t[64] = "SAVED "; scat(t, f, sizeof t); say(t);
    kit_changed();
}
static int saving(void) { return SV.on || nsq > 0; }

/* ---------------------------------------------------------------- the kit (own storage) ------------------------- */
#define KIT_MAGIC 0x33544B53u                    /* "SKT3" (2: four banks, 3: FX and the master) */
typedef struct { uint32_t start, end; float pitch, fine, att, rel, gain, pan, cut, res, drive, crush, dsend, rsend;
                 uint8_t mode, rev, choke, pad2; char name[32]; char path[VIBE_MEDIA_PATH]; } kit_pad;
typedef struct { uint32_t magic, size; input_t in; int32_t full_level, sel; float chop[4]; master_t mf; kit_pad p[NSLOT]; } kit_t;
static void seq_write(void);                     /* smp_seq.h: the patterns and the song (seq.bin) */
static void prj_save(void);                      /* smp_prj.h */
static void fx_write(void);                      /* (below: fx.bin) */
static void pf_step(void);                       /* smp_prj.h: a project or a set into a file, or out of one */
static kit_t KIT;
static int kit_dirty; static uint32_t kit_t0;
static float chop_mode = 0, chop_n = 16, chop_sens = 50;   /* smp_chop.h */

static void kit_changed(void) { kit_dirty = 1; kit_t0 = ms_now; }
static void kit_write(void)
{
    if (!arc_on && sw_room() < (512u << 10)) return;   /* (2.1: the store ring has no room for a whole kit + SEQs yet: later, still dirty) */
    st_fail = 0;
    __builtin_memset(&KIT, 0, sizeof KIT);
    KIT.magic = KIT_MAGIC; KIT.size = sizeof KIT; KIT.in = IN; KIT.full_level = full_level; KIT.sel = sel;
    KIT.chop[0] = chop_mode; KIT.chop[1] = chop_n; KIT.chop[2] = chop_sens; KIT.mf = MF;
    for (int i = 0; i < NSLOT; i++) {
        const pad_t *P = &PAD[i]; kit_pad *K = &KIT.p[i];
        int keep = P->smp >= 0 && P->path[0] && !P->dirty;   /* only what a file holds comes back */
        K->start = P->start; K->end = P->end; K->pitch = P->pitch; K->fine = P->fine; K->att = P->att; K->rel = P->rel;
        K->gain = P->gain; K->pan = P->pan; K->mode = P->mode; K->rev = P->rev;
        K->cut = P->cut; K->res = P->res; K->drive = P->drive; K->crush = P->crush; K->dsend = P->dsend; K->rsend = P->rsend; K->choke = P->choke; K->pad2 = P->qual;
        scopy(K->name, P->name, sizeof K->name); if (keep) scopy(K->path, P->path, sizeof K->path);
    }
    st_write("kit.bin", &KIT, sizeof KIT);
    fx_write();
    seq_write();
    kit_dirty = st_fail;
}
/* fx.bin (2.0): the project's MOD and PHASER and its tracks' sends to them – a file of its own, the kit and the SEQ
   files stay as they were */
#define FXB_MAGIC 0x32425846u                    /* "FXB2" (FXB1: with a send crusher, 31.10. – gone) */
typedef struct { uint32_t magic, size; fx2_t fx; float ts[NTRK][SND_N]; } fxb_t;
#define OBB_MAGIC 0x3242424Fu                    /* "OBB2": a SYNTH track's own sound (OBB1: program, cutoff, reso – still read) */
#define OBB1_MAGIC 0x3142424Fu
typedef struct tob_s { uint8_t dest, prog, own, spare; uint8_t v[OB_NV]; } tob_t;   /* (smp_seq.h: a MIDI track's target – here first, the files need it) · own: v is the
                                                 * track's sound (the SYNTH page turned something), else the program as it is */
typedef struct { uint32_t magic, size; tob_t t[NTRK]; } obb_t;
typedef struct { uint32_t magic, size; struct { uint8_t dest, prog, cut, res; } t[NTRK]; } obb1_t;
static tob_t TOBS[NPRJ][NTRK];
#define TOB (TOBS[prj])
static void fx_write(void)
{
    fxb_t F; __builtin_memset(&F, 0, sizeof F); F.magic = FXB_MAGIC; F.size = sizeof F; F.fx = FX2;
    __builtin_memcpy(F.ts, TSND, sizeof F.ts);
    st_write("fx.bin", &F, sizeof F);
    static obb_t O; O.magic = OBB_MAGIC; O.size = sizeof O; __builtin_memcpy(O.t, TOB, sizeof O.t);
    st_write("obv.bin", &O, sizeof O);           /* the MIDI tracks' targets (SYNTH or a channel), programs, their own sounds */
}
static void fx_read(void)
{
    fxb_t F;
    if (st_read("fx.bin", &F, sizeof F) != (int)sizeof F || F.magic != FXB_MAGIC || F.size != sizeof F) return;
    FX2 = F.fx; __builtin_memcpy(TSND, F.ts, sizeof F.ts);
}
static void obb_read(void)
{
    static obb_t O; int n = st_read("obv.bin", &O, sizeof O);
    if (n == (int)sizeof O && O.magic == OBB_MAGIC && O.size == sizeof O) { __builtin_memcpy(TOB, O.t, sizeof O.t); return; }
    const obb1_t *O1 = (const obb1_t *)&O;       /* OBB1 (31.10.): its cutoff / reso over the program become the track's sound */
    if (n != (int)sizeof *O1 || O1->magic != OBB1_MAGIC || O1->size != sizeof *O1) return;
    for (int t = 0; t < NTRK; t++) {
        tob_t *T = &TOB[t]; T->dest = O1->t[t].dest; T->prog = O1->t[t].prog; T->own = 0;
        if (O1->t[t].cut == 255 && O1->t[t].res == 255) continue;
        ob_prog_values(T->prog, T->v); T->own = 1;
        if (O1->t[t].cut != 255) T->v[ob_cutoff_id()] = O1->t[t].cut;
        if (O1->t[t].res != 255) T->v[ob_reso_id()] = O1->t[t].res;
    }
}
static int kit_read(void)                         /* 1 = there was a kit */
{
    fx_read(); obb_read();
    if (st_read("kit.bin", &KIT, sizeof KIT) != (int)sizeof KIT || KIT.magic != KIT_MAGIC || KIT.size != sizeof KIT) return 0;
    if (!arc_on) { IN = KIT.in; full_level = KIT.full_level; }   /* (a project from a file: the input stays the device's) */
    sel = KIT.sel >= 0 && KIT.sel < NSLOT ? KIT.sel : 0; bank = sel / NPADS;
    chop_mode = KIT.chop[0]; chop_n = KIT.chop[1]; chop_sens = KIT.chop[2]; MF = KIT.mf;
    for (int i = 0; i < NSLOT; i++) {
        pad_t *P = &PAD[i]; const kit_pad *K = &KIT.p[i];
        if (!K->path[0]) continue;
        P->start = K->start; P->end = K->end; P->pitch = K->pitch; P->fine = K->fine; P->att = K->att; P->rel = K->rel;
        P->gain = K->gain; P->pan = K->pan; P->mode = K->mode < MODE_N ? K->mode : 0; P->rev = K->rev;
        P->cut = K->cut; P->res = K->res; P->drive = K->drive; P->crush = K->crush; P->dsend = K->dsend; P->rsend = K->rsend; P->choke = K->choke; P->qual = K->pad2 < QL_N ? K->pad2 : 0;
        scopy(P->name, K->name, sizeof P->name); scopy(P->path, K->path, sizeof P->path);
        lq[nlq++] = prj * NSLOT + i;             /* its file is read when the host has it */
    }
    return 1;
}

/* the first start, no kit yet: the demo kit onto the pads, if the host gave it (the browser: sampler.seed) */
static const char *const DEMO[NPADS][2] = {
    {"01-kick.wav", "KICK"}, {"02-snare.wav", "SNARE"}, {"03-clap.wav", "CLAP"}, {"04-hat.wav", "HAT"},
    {"05-openhat.wav", "OPEN HAT"}, {"06-rim.wav", "RIM"}, {"07-tom.wav", "TOM"}, {"08-shaker.wav", "SHAKER"},
    {"09-808.wav", "808"}, {"10-bass.wav", "BASS"}, {"11-chord.wav", "CHORD"}, {"12-stab.wav", "STAB"},
    {"13-break-92.wav", "BREAK 92"}, {"14-atmo.wav", "ATMO"}, {"15-zap.wav", "ZAP"}, {"16-song-124.mp3", "SONG 124"},
};
static int demo_kit(void)                        /* 1 = the demo kit is coming */
{
    for (int i = 0; i < NPADS; i++) {
        char f[64] = "demo/"; scat(f, DEMO[i][0], sizeof f);
        if (vibe_store_size(f) <= 0) continue;
        pad_t *P = &PAD[i];
        scopy(P->path, OWN, sizeof P->path); scat(P->path, f, sizeof P->path); scopy(P->name, DEMO[i][1], sizeof P->name);
        lq[nlq++] = prj * NSLOT + i;
    }
    if (nlq) kit_changed();
    return nlq > 0;
}

/* ---------------------------------------------------------------- drag & drop (SDK 14) ------------------------- */
/* (2.1) the control flow takes the paths at once (vibe_media_dropped is the host's) and queues them: DQ, smp_flows.h */
static void drop_take(void)                      /* the oldest one onto its pad: the one it was let go on, else the selected pad (a full one: the next empty one of the bank) */
{
    uint32_t qw = dq_w; VIBE_ACQUIRE();
    if (qw == dq_r || busy()) return;
    static char p[VIBE_MEDIA_PATH]; int pad = DQ[dq_r % DQN].pad;
    scopy(p, DQ[dq_r % DQN].path, sizeof p); VIBE_RELEASE(); dq_r = dq_r + 1;
    int t = pad >= 0 && pad < NPADS ? bank * NPADS + pad : sel;
    if (pad < 0 && PAD[t].smp >= 0) for (int i = 0; i < NPADS; i++) { int q = bank * NPADS + (sel % NPADS + i) % NPADS; if (PAD[q].smp < 0) { t = q; break; } }
    sel = t; bank = t / NPADS;
    if (PAD[t].smp >= 0) voice_release(t, 0, 0);
    char m[48] = "DROPPED ONTO ", n[8]; n[0] = BANK_NAME[t / NPADS]; n[1] = 0; scat(n, vg_itoa(t % NPADS + 1, m + 40), sizeof n); scat(m, n, sizeof m); say(m);
    ld_start(t, p, 0);
}

/* a waiting pad whose file another pad (any project) already holds: it shares that sample – no second copy in the pool */
static int lq_share(int g)
{
    pad_t *Q = &PADS[g / NSLOT][g % NSLOT];
    for (int k = 0; k < NPRJ; k++) for (int i = 0; i < NSLOT; i++) {
        const pad_t *P = &PADS[k][i];
        if (P != Q && P->smp >= 0 && SM[P->smp].used && !P->dirty && P->path[0] && !__builtin_strcmp(P->path, Q->path)) {
            int s = P->smp; uint32_t a = Q->start, b = Q->end;
            pad_set_sample_in(g / NSLOT, g % NSLOT, s);
            Q->start = a < SM[s].frames ? a : 0; Q->end = b && b <= SM[s].frames && b > Q->start ? b : SM[s].frames; Q->dirty = 0;
            return 1;
        }
    }
    return 0;
}

/* ---------------------------------------------------------------- the work, from events and the draw ------------ */
static void md_work(void)                        /* (2.1) the audio flow, every block: a step of each (their host calls: smp_flows.h) */
{
    sv_budget = RPC_PAY;
    ld_audio();                                  /* the loader's frames into the pool, its end */
    b_step();
    if (!b_want && nent && b_sel >= nent) b_sel = nent - 1;   /* (the list got shorter: the last line – the draw did this before 2.1) */
    if (!busy_loading() && nlq && rs == RS_OFF) { int g = lq[0]; for (int k = 1; k < nlq; k++) lq[k - 1] = lq[k]; nlq--; if (!lq_share(g)) ld_start(g, PADS[g / NSLOT][g % NSLOT].path, 1); }
    if (!busy_loading()) drop_take();            /* (the next dropped file, once the one before is in) */
    sv_step();
    pf_step();
    if (!busy_loading() && !nlq) prj_save();     /* (smp_prj.h: every project's files, once its pads are all in) */
}
