/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER 2.1 – two flows (Protokoll 6.2, VIBE_PARALLEL_AUDIO; Sven 11.11.2026: "auf jeden Fall eigene Audio Thread").
 *
 * Who owns what:
 *   AUDIO flow    the whole model – pads, samples, the pool, the SEQs, the projects, the browser's place, the saver's and
 *                 the project file's steps. It handles every event (queued by the control flow, in order, at the start
 *                 of its block) and does what md_work did, a small piece per block.
 *   CONTROL flow  vibe_on_event (FOCUS, the hit test of a click, the dropped files' paths – then queued), vibe_on_draw
 *                 (draws, never writes the model) and every host call the audio flow may not make: the store, the
 *                 media (the card, sticks), requests, the input's mode. And the loader's slow half: it reads a WAV / MP3
 *                 and decodes it into a FIFO the audio flow writes into the pool.
 * Between them only (Protokoll 6.2): values one flow writes, single-writer/single-reader queues, VIBE_RELEASE before a
 * counter or flag, VIBE_ACQUIRE after it. Nothing waits for the other flow – a host call the audio flow asked for answers
 * VIBE_MEDIA_PENDING until the control flow has made it (the code already asked again on PENDING).
 * A host that calls everything in one flow (6.1) runs the same code: the queues just never hold more than a moment. */

static int in_init = 1;                          /* vibe_on_init runs alone: its host calls are made directly */

/* ---- 1. events: control → audio, in order, each with the frame it was heard at (SDK 5) --------------------------- */
enum { CMD_HIT = 0xE0, CMD_DROPS, CMD_DRAG };              /* (queued types of our own: a click's target · dropped files waiting) */
typedef struct { vibe_event e; uint32_t hlo, hhi; uint8_t heard; } qev_t;
#define EQN 512
static qev_t evq[EQN];
static volatile uint32_t evq_w, evq_r, evq_lost;
static void q_push(const vibe_event *e)          /* the control flow: the only writer of evq_w */
{
    uint32_t w = evq_w, r = evq_r; VIBE_ACQUIRE(); if (w - r >= EQN) { evq_lost++; return; }   /* (acquire: the reader is done with the slot) */
    qev_t *q = &evq[w & (EQN - 1)]; uint64_t f = 0;
    q->e = *e; q->heard = (uint8_t)vibe_event_heard(&f); q->hlo = (uint32_t)f; q->hhi = (uint32_t)(f >> 32);
    VIBE_RELEASE(); evq_w = w + 1;
}
static void q_cmd(int type, int id, float value) { vibe_event c; __builtin_memset(&c, 0, sizeof c); c.type = (uint8_t)type; c.id = (uint8_t)id; c.down = 1; c.value = value; q_push(&c); }
static int cur_heard; static uint64_t cur_heard_f; /* (audio: the event being handled – where it was heard) */
static int ev_heard(uint64_t *f) { if (!cur_heard) return 0; *f = cur_heard_f; return 1; }

/* ---- 2. dropped files (SDK 14): control → audio, their paths ------------------------------------------------------ */
#define DQN 16
static struct { int pad; char path[VIBE_MEDIA_PATH]; } DQ[DQN];
static volatile uint32_t dq_w, dq_r;

/* ---- 3. what only the control flow may ask the host: counters the audio flow moves on --------------------------- */
static volatile uint32_t want_input, want_in_mode;

/* ---- 4. the own store: audio → control, a byte ring of {len, name, bytes} written in order ----------------------- */
#define SWN (2u << 20)
typedef struct { uint32_t len; char name[28]; } sw_head;   /* len 0xFFFFFFFF: skip to the ring's start */
static uint8_t SWB[SWN];
static volatile uint32_t sw_w, sw_r;             /* bytes, ever counting: audio writes sw_w, control sw_r */
static uint32_t sw_room(void) { uint32_t r = sw_r; VIBE_ACQUIRE(); return SWN - (sw_w - r); }
static int sw_put(const char *name, const void *d, int n)   /* 0 = queued, -1 = no room (the caller keeps it dirty) */
{
    if (in_init) return vibe_store_write(name, d, n) < 0 ? -1 : 0;
    uint32_t need = (uint32_t)sizeof(sw_head) + (((uint32_t)n + 3u) & ~3u), w = sw_w, off = w % SWN;
    if (off + need > SWN) {                      /* (does not fit before the end: a skip mark, then from the start) */
        if (sw_room() < (SWN - off) + need) return -1;
        sw_head S; S.len = 0xFFFFFFFFu; S.name[0] = 0;
        if (SWN - off >= sizeof S) __builtin_memcpy(SWB + off, &S, sizeof S);
        w += SWN - off; off = 0;
    } else if (sw_room() < need) return -1;
    sw_head H; H.len = (uint32_t)n; __builtin_memset(H.name, 0, sizeof H.name); scopy(H.name, name, sizeof H.name);
    __builtin_memcpy(SWB + off, &H, sizeof H); __builtin_memcpy(SWB + off + sizeof H, d, (size_t)n);
    VIBE_RELEASE(); sw_w = w + need;
    return 0;
}
static void sw_flush(void)                       /* the control flow: into the store, in order */
{
    uint32_t w = sw_w; VIBE_ACQUIRE();
    uint32_t r = sw_r;
    while (r != w) {
        uint32_t off = r % SWN;
        if (SWN - off < sizeof(sw_head)) { r += SWN - off; continue; }
        sw_head H; __builtin_memcpy(&H, SWB + off, sizeof H);
        if (H.len == 0xFFFFFFFFu) { r += SWN - off; continue; }
        vibe_store_write(H.name, SWB + off + sizeof H, (int)H.len);
        r += (uint32_t)sizeof H + ((H.len + 3u) & ~3u);
    }
    VIBE_RELEASE(); sw_r = r;
}

/* ---- 5. media calls from the audio flow: one slot per client (each a sequence of steps that asks again on PENDING),
 *         made by the control flow. A call answers PENDING until it was made, then once its result. ---------------- */
enum { RPC_BROWSE, RPC_SAVE, RPC_FILE, RPC_N };
enum { OP_SOURCES = 1, OP_LIST, OP_STAT, OP_READ, OP_CREATE, OP_APPEND };
#define RPC_PAY 131072
typedef struct {
    volatile uint32_t req, done;                 /* audio writes req (after the arguments), control done (after the result) */
    int fresh;                                   /* (audio) its result not taken yet */
    int op, n; int64_t a; void *dst; char s[VIBE_MEDIA_PATH];
    int r; uint64_t ou; char os[VIBE_MEDIA_PATH];
    uint8_t pay[RPC_PAY];                        /* OP_APPEND: the bytes, copied when asked */
} rpc_t;
static rpc_t RPC[RPC_N];
static int rpc_poll(int c, int op, const char *s, int64_t a, int n, void *dst, const void *pay)
{
    rpc_t *R = &RPC[c];
    uint32_t d = R->done; VIBE_ACQUIRE();
    if (R->req != d) return VIBE_MEDIA_PENDING;  /* (one on its way) */
    if (R->fresh && R->op == op && R->a == a && R->n == n && R->dst == dst && !__builtin_strcmp(R->s, s)) { R->fresh = 0; return R->r; }
    if (op == OP_APPEND && (n < 0 || n > RPC_PAY)) return -1;
    R->op = op; R->a = a; R->n = n; R->dst = dst; scopy(R->s, s, sizeof R->s);
    if (pay && n > 0) __builtin_memcpy(R->pay, pay, (size_t)n);
    R->fresh = 1; VIBE_RELEASE(); R->req = d + 1;
    return VIBE_MEDIA_PENDING;
}
/* closing: control → after the slots, in order (never answered) */
#define CQN 32
static struct { int h, ok; } CQ[CQN];
static volatile uint32_t cq_w, cq_r;
static void a_close(int h, int ok)
{
    if (in_init) { vibe_media_close(h, ok); return; }
    uint32_t w = cq_w, r = cq_r; VIBE_ACQUIRE(); if (w - r >= CQN) return;   /* (32 waiting: cannot happen – one per file) */
    CQ[w % CQN].h = h; CQ[w % CQN].ok = ok; VIBE_RELEASE(); cq_w = w + 1;
}
static int a_sources(char *b, int max) { return in_init ? vibe_media_sources(b, max) : rpc_poll(RPC_BROWSE, OP_SOURCES, "", 0, max, b, 0); }
static int a_list(const char *dir, int from, char *b, int max) { return in_init ? vibe_media_list(dir, from, b, max) : rpc_poll(RPC_BROWSE, OP_LIST, dir, from, max, b, 0); }
static int a_create(int c, const char *name, char *path, int max)
{
    if (in_init) return vibe_media_create(name, path, max);
    int r = rpc_poll(c, OP_CREATE, name, 0, 0, 0, 0);
    if (r != VIBE_MEDIA_PENDING && r >= 0) scopy(path, RPC[c].os, max);
    return r;
}
static int a_append(int c, int h, const void *b, int n) { return in_init ? vibe_media_append(h, b, n) : rpc_poll(c, OP_APPEND, "", h, n, (void *)b, b); }
static int a_stat(int c, const char *p, uint64_t *bytes) { int r = rpc_poll(c, OP_STAT, p, 0, 0, 0, 0); if (r != VIBE_MEDIA_PENDING) *bytes = RPC[c].ou; return r; }
static int a_read(int c, const char *p, uint64_t off, void *b, int n) { return rpc_poll(c, OP_READ, p, (int64_t)off, n, b, 0); }   /* (the control flow writes b) */

/* ---- 6. the writable source's folder ("<source>/VIBE FM/sampler"): the control flow keeps it, the audio flow reads -- */
static char wd_b[2][96]; static volatile uint32_t wd_i;
static const char *write_dir(void) { uint32_t i = wd_i; VIBE_ACQUIRE(); return wd_b[i & 1u]; }
