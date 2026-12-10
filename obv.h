/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/* ZVAMPLER 2.0 – OberVave's synth as an engine for MIDI tracks (obv.c, its own translation unit: its names stay its own).
 * Four parts (four tracks at once), each with its program; notes with the frame of the block they belong to. */
#define OB_PARTS 4
void ob_init(float sr);
int ob_nprog(void);                              /* the factory programs: 64 OberVave + 6 VIBE (drums, keys) */
void ob_prog_name(int prog, char *out, int max);
void ob_program(int part, int prog);             /* the part's sound becomes that program */
void ob_set(int part, int param, int v);         /* one parameter of the part's sound (OB_CUTOFF, OB_RESO) */
int ob_get(int part, int param);
void ob_note(int part, int on, int note, int vel, int frame);   /* frame: in the coming ob_render_part's block (0 = its start) */
void ob_off(int part);                           /* its notes, its arp: off (a project switch, a track changed) */
void ob_tempo(float bpm);                        /* the arps follow it */
int ob_render_part(int part, int n, float *l, float *r);   /* n frames of one part, added into l / r: 1 = it sounded. Touches
                                                 * only that part – the four may run at once (worker jobs) */
int ob_busy(int part);                           /* a voice of it still sounds */
int ob_cutoff_id(void);
int ob_reso_id(void);
/* a track's own sound (the SYNTH page): all of a program's values, set as a whole each block */
#define OB_NV 64                                 /* (OberVave's NPARAM, 63, and room) */
void ob_prog_values(int prog, unsigned char *v); /* the program's values, OB_NV of them */
void ob_patch(int part, const unsigned char *v); /* the part plays these values (the program's notes stay) */
/* the SYNTH page: OberVave's pages of four (an id -1: no knob · OB_PROG: the program) */
#define OB_PROG 1000
int ob_npage(void);
const char *ob_page(int pg, int id[4]);          /* its title, its four ids */
const char *ob_param_name(int id);
int ob_param_max(int id);
void ob_param_text(int id, int v, char *out, int max);   /* as OberVave shows it: 1.2k, -3, SAW, 40% ... */
