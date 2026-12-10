/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER – the core: the sample memory, the samples, the pads, small helpers. Everything else builds on this file.
 *
 * The model (meant to be built on):
 *   POOL     one big block of 16-bit audio, filled from the end (recording, loading); a sample that goes leaves a hole,
 *            closed a piece per audio block (pool_gc: the samples after it move down while they play)
 *   SM[]     the samples: where they lie in the pool, frames, channels (1/2), their own rate, a peak per 256 frames
 *   PAD[]    the 64 pads: which sample, and how it is played (start, end, pitch, envelope, gain, pan, mode, reverse).
 *            Several pads may share one sample (CHOP, stage 2): a sample lives while a pad uses it.
 *   prj      2.0: several projects in memory at once (smp_prj.h), each with its own pads, SEQs, song, channels and
 *            master. PAD, PAT, SONG, CH, MF … are the playing project's (PADS[prj] …); the samples are shared – one
 *            used by two projects lies in the pool once.
 * Two flows (2.1, smp_flows.h): the audio flow owns all of this – the events are handled there, the pool moves there.
 * The control flow only reads it to draw (a moving sample may draw a wrong pixel for a frame, nothing worse). */
#include "vibe.h"
#include "vibe_gfx.h"
#include "vibe_dsp.h"
#include "obv.h"                                 /* 2.0: OberVave's synth for MIDI tracks (obv.c) */

#define NPADS 16
#define NBANK 4                                  /* A-D: 4 x 16 pads (a CHOP goes onto the next empty bank) */
#define NSLOT (NPADS * NBANK)
#define NPRJ 8                                   /* projects in memory at once (smp_prj.h) */
#define MAXSMP 128
#define POOL (128u << 20)                        /* 128 M values of 16 bit = 256 MB: 23 min stereo / 46 min mono at 48 kHz (firmware.json: memory_mb) */
#define GC_STEP (64u << 10)                      /* values the pool moves per audio block (128 KB: well under a block of 64) */
#define PK 256                                   /* frames per peak (the waveform's coarse view) */
#define PKPOOL (POOL / PK + 4 * MAXSMP)
#define MAX_SEC 300                              /* one sample: at most 5 minutes */

typedef struct {
    uint32_t off, frames;                        /* in POOL: frames * ch values from off */
    uint32_t pk_off, pk_n;                       /* in PKS: one peak (0..255, the louder channel) per PK frames */
    float rate;                                  /* its own sample rate (a recording: the device's) */
    uint8_t ch, used;
    uint32_t id;                                 /* never the same twice (a writer checks it is still the same sample) */
    uint32_t mv, dst;                            /* moving down (pool_gc): values below mv are at dst already, the rest still at off */
} sample_t;
static uint32_t smp_serial;

enum { MODE_ONESHOT, MODE_GATE, MODE_LOOP, MODE_N };
static const char *const MODE_NAME[MODE_N] = {"1-SHOT", "GATE", "LOOP"};

typedef struct {
    int smp;                                     /* -1 = empty */
    uint32_t start, end;                         /* frames into the sample, start < end */
    float pitch, fine;                           /* semitones -24..24, cents -50..50 */
    float att, rel;                              /* ms */
    float gain, pan;                             /* dB -24..+12, -1..1 */
    float cut, res, drive, crush;                /* FX: filter -1 (low-pass) .. 0 (off) .. +1 (high-pass), resonance, drive, crush 0..1 */
    float dsend, rsend;                          /* sends to the master's delay and reverb, 0..1 */
    uint8_t mode, rev, dirty;                    /* dirty: only in memory, not saved as a file yet */
    uint8_t choke;                               /* 0 none, 1-4: a pad cuts the others of its group (hats open / closed) */
    uint8_t qual;                                /* QUALITY: 0 as it is, else fewer bits and a lower rate (QL_ in smp_voice.h: 12 bit / 26 kHz for a snare) */
    char name[32];
    char path[VIBE_MEDIA_PATH];                  /* the file it came from or was saved to ("" = none) */
} pad_t;

static int16_t POOLM[POOL];
static uint8_t PKS[PKPOOL];
static uint32_t pool_used, pk_used;
static sample_t SM[MAXSMP];
static int prj;                                  /* the playing project: the arrays below are its */
static pad_t PADS[NPRJ][NSLOT];
#define PAD (PADS[prj])
static int sel, bank;                            /* the selected pad (0..63: bank * 16 + pad), the bank the pads show */
/* the last CHOP (smp_chop.h): which sample, its region before, the name and file it came from */
static struct { int s, base; uint32_t id, a, b; char name[24], path[VIBE_MEDIA_PATH]; uint8_t dirty; } CS = { -1 };

static float SR = 48000.0f;
static float bpm = 92.0f;                        /* the tempo (the sequencer, note repeat, the delay, the performance FX) */
static int bpm_host;                             /* a DAW or a MIDI clock gives the tempo (SDK 7 TRANSPORT) */
static uint32_t ms_now;                          /* milliseconds, counted by the audio */
static uint64_t frames_done;

/* ---- colours (the OberVave 3 style: dark, big, one colour per area) ------------------------------------------------ */
#define BG 0x0B0D12
#define FG 0xE6EAF2
#define DIM 0x8A93A6
#define MUTED 0x5B6577
#define CELL 0x141A26
#define CELL2 0x24314A
#define SEP 0x1C2333
#define RED 0xFF4040
#define GREEN 0x6EE7A8
#define AMBER 0xFFB020
static const uint32_t PAD_RGB[4] = {0xFFB020, 0xFF5A8A, 0x3FA9F5, 0x6EE7A8};   /* one colour per row of pads */
static uint32_t pad_rgb(int p) { return PAD_RGB[(p % NPADS) / 4]; }
static const char BANK_NAME[NBANK + 1] = "ABCD";

/* ---- small helpers (no libc) ------------------------------------------------------------------------------------ */
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void scopy(char *d, const char *s, int max) { int i = 0; for (; s[i] && i < max - 1; i++) d[i] = s[i]; d[i] = 0; }
static void scat(char *d, const char *s, int max) { int n = slen(d); scopy(d + n, s, max - n); }
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int has_ext(const char *n, const char *e) { int a = slen(n), b = slen(e); if (a <= b) return 0; for (int i = 0; i < b; i++) if (lower(n[a - b + i]) != e[i]) return 0; return 1; }
static uint32_t le16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | le16(p + 2) << 16; }
static void put16(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *b, uint32_t v) { put16(b, v); put16(b + 2, v >> 16); }
static int eq4(const uint8_t *p, const char *s) { return p[0] == s[0] && p[1] == s[1] && p[2] == s[2] && p[3] == s[3]; }
static float db2lin(float db) { return vd_exp2(db * 0.16609640474f); }
static inline int16_t to16(float x) { float v = x * 32767.0f; return (int16_t)(v > 32767 ? 32767 : v < -32767 ? -32767 : v); }

/* the file's name without folders and extension, as a pad's name (the font knows ASCII and äöüß – others become '?') */
static void name_from_path(const char *p, char *out, int max)
{
    const char *f = p; for (const char *c = p; *c; c++) if (*c == '/') f = c + 1;
    int n = slen(f), e = n; while (e > 0 && f[e - 1] != '.') e--; if (e > 1) n = e - 1;
    int k = 0;
    for (int i = 0; i < n && k < max - 1; i++) {
        unsigned char c = (unsigned char)f[i];
        if (c < 0x80) out[k++] = (char)c;
        else if (c == 0xC3 && i + 1 < n && k < max - 2) { unsigned char d = (unsigned char)f[i + 1];
            if (d == 0xA4 || d == 0xB6 || d == 0xBC || d == 0x84 || d == 0x96 || d == 0x9C || d == 0x9F) { out[k++] = (char)c; out[k++] = (char)d; } else out[k++] = '?';
            i++; }
        else if (c >= 0xC0) { out[k++] = '?'; while (i + 1 < n && ((unsigned char)f[i + 1] & 0xC0) == 0x80) i++; }
    }
    out[k] = 0;
}

#include "smp_flows.h"                          /* 2.1: the two flows – queues, the store ring, media calls */

/* the playing project's files in the own storage: "p1/kit.bin" … (prj_old: the one set of files before 2.0) */
static int prj_old;
static const char *prj_file(const char *f)
{
    static char b[32];
    if (prj_old) return f;
    b[0] = 'p'; b[1] = (char)('1' + prj); b[2] = '/'; b[3] = 0; scat(b, f, sizeof b);
    return b;
}

/* a project's files packed into one blob (smp_prj.h: a project or a set saved as a file): while arc_on, st_write adds a
   section {name, length, bytes} and st_read finds one – kit_write / kit_read and the SEQ's write and read do not know */
typedef struct { char name[16]; uint32_t len; } arc_sec;
static uint8_t *arc; static uint32_t arc_len, arc_max; static int arc_on, arc_full, st_fail;   /* st_fail: a write found no room */
static void arc_begin(uint8_t *b, uint32_t max) { arc = b; arc_len = 0; arc_max = max; arc_on = 1; arc_full = 0; }
static void st_write(const char *f, const void *d, int n)
{
    if (!arc_on) { if (sw_put(prj_file(f), d, n) < 0) st_fail = 1; return; }   /* (2.1: the control flow writes it) */
    if (arc_len + sizeof(arc_sec) + (uint32_t)n + 4 > arc_max) { arc_full = 1; return; }
    arc_sec S; __builtin_memset(&S, 0, sizeof S); scopy(S.name, f, sizeof S.name); S.len = (uint32_t)n;
    __builtin_memcpy(arc + arc_len, &S, sizeof S); arc_len += sizeof S;
    __builtin_memcpy(arc + arc_len, d, (size_t)n); arc_len += ((uint32_t)n + 3u) & ~3u;
}
static int st_read(const char *f, void *d, int max)
{
    if (!arc_on) return vibe_store_read(prj_file(f), d, max);
    for (uint32_t at = 0; at + sizeof(arc_sec) <= arc_len; ) {
        arc_sec S; __builtin_memcpy(&S, arc + at, sizeof S); at += sizeof S;
        if (S.len > arc_len - at) return -1;
        if (!__builtin_strncmp(S.name, f, sizeof S.name)) { int n = (int)S.len < max ? (int)S.len : max; __builtin_memcpy(d, arc + at, (size_t)n); return n; }
        at += (S.len + 3u) & ~3u;
    }
    return -1;
}

static const char *toast; static uint32_t toast_t; static char toast_buf[64];
static void say(const char *s) { scopy(toast_buf, s, sizeof toast_buf); toast = toast_buf; toast_t = ms_now; }

/* ---- the pool ---------------------------------------------------------------------------------------------------- */
static uint32_t pool_free(void) { return POOL - pool_used; }

static void pad_defaults(pad_t *p)
{
    p->smp = -1; p->start = p->end = 0; p->pitch = p->fine = 0; p->att = 0; p->rel = 30; p->gain = 0; p->pan = 0;
    p->mode = MODE_ONESHOT; p->rev = 0; p->dirty = 0; p->name[0] = 0; p->path[0] = 0;
    p->cut = 0; p->res = 0.2f; p->drive = 0; p->crush = 0; p->qual = 0; p->dsend = 0; p->rsend = 0; p->choke = 0;
}

static void voices_forget(int s);                /* smp_voice.h: no voice may play a sample that goes */

static inline int16_t smp_v(const sample_t *S, uint32_t v)   /* the sample's value v (frame * ch + channel), also while it moves */
{
    return POOLM[(v < S->mv ? S->dst : S->off) + v];
}

/* a sample goes: it leaves a hole; pool_gc closes it a piece per block (moving 256 MB at once would be a dropout) */
static int gc_need, gc_s = -1;
static void smp_free(int s)
{
    if (s < 0 || !SM[s].used) return;
    voices_forget(s);
    SM[s].used = 0; SM[s].mv = 0;
    if (gc_s == s) gc_s = -1;
    gc_need = 1;
}
/* closing the holes: the first sample above a hole moves down, GC_STEP values per call (the end of vibe_on_audio). Copying
   upward from its start, a value it has passed is at dst, one it has not still at off (the copy only overwrites values
   already passed) – smp_v reads either. The peaks are small and move at once. A recording or a load writes from its own
   base (W.base) above everything, untouched by this. */
static void pool_gc(void)
{
    if (gc_s < 0) {
        if (!gc_need) return;
        int ord[MAXSMP], no = 0, found = -1;     /* the samples in the pool's order */
        for (int i = 0; i < MAXSMP; i++) if (SM[i].used) {
            int j = no++; while (j > 0 && SM[ord[j - 1]].off > SM[i].off) { ord[j] = ord[j - 1]; j--; } ord[j] = i;
        }
        uint32_t at = 0, pa = 0;                 /* where the next one belongs: the first one elsewhere moves */
        for (int k = 0; k < no; k++) { const sample_t *S = &SM[ord[k]]; if (S->off != at || S->pk_off != pa) { found = ord[k]; break; } at += S->frames * S->ch; pa += S->pk_n; }
        if (found < 0) {                         /* no hole left: the pool ends after the last sample */
            pool_used = at; pk_used = pa; gc_need = 0; return;
        }
        sample_t *S = &SM[found];
        if (S->pk_off != pa) { __builtin_memmove(PKS + pa, PKS + S->pk_off, S->pk_n); S->pk_off = pa; }
        if (S->off == at) return;                /* (only its peaks had to move) */
        S->dst = at; S->mv = 0; gc_s = found;
    }
    sample_t *S = &SM[gc_s];
    uint32_t n = S->frames * S->ch, k = n - S->mv; if (k > GC_STEP) k = GC_STEP;
    __builtin_memmove(POOLM + S->dst + S->mv, POOLM + S->off + S->mv, (size_t)k * sizeof POOLM[0]);
    S->mv += k;
    if (S->mv >= n) { S->off = S->dst; S->mv = 0; gc_s = -1; }
}
static int smp_refs(int s) { int n = 0; for (int k = 0; k < NPRJ; k++) for (int i = 0; i < NSLOT; i++) n += PADS[k][i].smp == s; return n; }   /* (every project's pads) */
static void pad_set_sample_in(int k, int p, int s)   /* project k's pad gets sample s (or -1); an old sample nobody uses any more goes */
{
    int old = PADS[k][p].smp;
    PADS[k][p].smp = s;
    if (old >= 0 && old != s && !smp_refs(old)) smp_free(old);
}
static void pad_set_sample(int p, int s) { pad_set_sample_in(prj, p, s); }
static int smp_new(void) { for (int i = 0; i < MAXSMP; i++) if (!SM[i].used) return i; return -1; }

/* the writer at the end of the pool – recording and loading use it (never both at once) */
static struct { uint32_t base, pk_base, n, pk_n; int ch, acc, accn; } W;   /* base: where it writes (pool_gc may lower pool_used meanwhile) */
static void w_begin(int ch) { W.base = pool_used; W.pk_base = pk_used; W.n = 0; W.pk_n = 0; W.ch = ch; W.acc = 0; W.accn = 0; }
static uint32_t w_room(void) { return ((POOL - W.base) / (uint32_t)W.ch) - W.n; }   /* frames that still fit */
static inline void w_put(int16_t l, int16_t r)   /* one frame (r ignored for mono) */
{
    int16_t *d = POOLM + W.base + W.n * (uint32_t)W.ch;
    d[0] = l; if (W.ch > 1) d[1] = r;
    int a = l < 0 ? -l : l, b = r < 0 ? -r : r; if (W.ch < 2) b = 0; if (b > a) a = b;
    if (a > W.acc) W.acc = a;
    W.n++;
    if (++W.accn == PK) { if (W.pk_base + W.pk_n < PKPOOL) PKS[W.pk_base + W.pk_n++] = (uint8_t)(W.acc >> 7); W.acc = 0; W.accn = 0; }
}
static int w_end(float rate)                     /* the written frames become a sample: its index, -1 = none free */
{
    if (W.accn && W.pk_base + W.pk_n < PKPOOL) { PKS[W.pk_base + W.pk_n++] = (uint8_t)(W.acc >> 7); W.accn = 0; }
    int s = smp_new(); if (s < 0) return -1;
    SM[s] = (sample_t){ W.base, W.n, W.pk_base, W.pk_n, rate, (uint8_t)W.ch, 1, ++smp_serial, 0, 0 };
    pool_used = W.base + W.n * (uint32_t)W.ch; pk_used = W.pk_base + W.pk_n;
    gc_need = 1;                                 /* (pool_gc may have closed holes meanwhile: one below it now) */
    return s;
}
/* where a fresh sample should start playing: just before its first sound (a recording begins with silence) */
static uint32_t first_sound(int s)
{
    const sample_t *S = &SM[s];
    for (uint32_t b = 0; b * PK < S->frames; b++) {   /* (2.1: the peaks skip the silence – a long quiet take costs no block) */
        if (b < S->pk_n && PKS[S->pk_off + b] < 2) continue;   /* (peak < 2: every value of the bin below 256 – none > 330) */
        uint32_t e = (b + 1) * PK < S->frames ? (b + 1) * PK : S->frames;
        for (uint32_t i = b * PK; i < e; i++) {
            int v = smp_v(S, i * S->ch); if (v < 0) v = -v;
            if (v > 330) { uint32_t back = (uint32_t)(0.003f * S->rate); return i > back ? i - back : 0; }   /* -40 dB, 3 ms before */
        }
    }
    return 0;
}
/* a pad with a new sample: start/end over all of it, the way of playing stays as it was set */
static void pad_take(int p, int s, int trim)
{
    pad_set_sample(p, s);
    PAD[p].start = trim ? first_sound(s) : 0; PAD[p].end = SM[s].frames;
}
static void pad_fresh(int p, int s, int trim)    /* a new sample on a pad: its settings start over */
{
    int old = PAD[p].smp; pad_defaults(&PAD[p]); PAD[p].smp = old;
    pad_take(p, s, trim);
}
