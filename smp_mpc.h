/* SPDX-License-Identifier: GPL-3.0-or-later – Copyright 2026 Sven Trogus (zvenson) */
/*
 * smp_mpc.h – ZVAMPLER on the Akai MPC Sample's own panel (SDK 30, 9.12.2026). Part 1, before smp_ui.h: the state and
 * the lights. The firmware's card says "native": ["akai-mpc-sample"]; on that device vibe_device() answers native = 1,
 * the panel's messages come raw (VIBE_EV_MIDI, id 1) and the picture's top-left 320 x 240 is the display, 1:1.
 * Everything the ZVAMPLER does stays its own (smp_ui.h): this part only turns the MPC's buttons into its actions
 * (smp_mpc_ui.h) and its lights into the MPC's (the pads' RGB by SysEx, the buttons' LEDs by CC).
 * The panel: docs/sdk-30-native.md in the SDK.
 */
static int mpc;                                  /* 1 = on the MPC Sample's own panel (set in vibe_on_init) */
#define MPC_W 320
#define MPC_H 240

/* the lights smp_ui.h asks for (lights(), softkeys()), kept – sent to the panel after the draw (mpc_send) */
static uint32_t mpc_pad_rgb[VIBE_PADS]; static float mpc_pad_lv[VIBE_PADS];
static char mpc_lab[6][16];                      /* the soft keys' captions F1-F6 (B1-B3, SHIFT + B1-B3) */
static int mpc_lab_hold;                         /* (while the SHIFT layer shows: the captions of the plain layer stay) */
static void smp_led_pad(int pad, uint32_t rgb, float level)
{
    if (!mpc) { vibe_led_pad(pad, rgb, level); return; }
    if (pad >= 0 && pad < VIBE_PADS) { mpc_pad_rgb[pad] = rgb; mpc_pad_lv[pad] = level; }
}
static void smp_led_button(int b, uint32_t rgb, float level) { if (!mpc) vibe_led_button(b, rgb, level); }
static void smp_label(int b, const char *s)
{
    if (!mpc) { vibe_label(b, s); return; }
    if (b >= VB_F1 && b <= VB_F6 && !mpc_lab_hold) { int i = 0; for (; s[i] && i < 15; i++) mpc_lab[b - VB_F1][i] = s[i]; mpc_lab[b - VB_F1][i] = 0; }
}
#define vibe_led_pad smp_led_pad
#define vibe_led_button smp_led_button
#define vibe_label smp_label

/* the MPC's own modes, beside the ZVAMPLER's (the audio flow's) */
static int mpc_levels, mpc_levels_kept;          /* 16 LEVELS: the pads play the selected sound in 16 semitones (keys_mel as it was) */
static volatile float mpc_vol = 1.0f;            /* MAIN VOLUME (the knob is the firmware's on its own panel) */
