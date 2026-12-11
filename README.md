<p align="center"><img src="icon.png" alt="ZVAMPLER" width="640"></p>

# ZVAMPLER

A sampler firmware for [VIBE FM](https://thefirmwarehub.com/platform/). It also runs on the Akai MPC Sample, on that
device's own buttons, pads and display.

The workflow borrows from two things I like: JJOS on the MPC 1000 (pads first, a track view, mutes, 16 levels) and
Ableton Live (tracks you switch on and off while everything keeps running). A synth engine is built in, so a beat can
have a bass line or chords without another instrument. It is a small hobby project, not a replacement for either.
Things are missing and some are rough.

## What it does

**Sampling**

- Record from the input onto a pad, or load WAV and MP3 files
- 4 banks of 16 pads: the header shows A B C D, the one that is on filled (2.5)
- CHOP: cut a sample into slices by transients, in equal parts or by hand
- Resample the running pattern onto a pad, export WAV
- LOAD · FILL BANK (2.5): a folder is a kit – its first 16 sounds go onto the 16 pads of the bank, in the list's order
  (a leading number as in `01 Kick.wav` only orders them)

**A synth is built in**

- OberVave's virtual analog engine comes with it: oscillators, filters, envelopes, LFO, an arpeggiator and 70 factory
  programs
- Up to four synth tracks at once, eight voices each
- A SYNTH page on the track to pick a program and shape the sound
- The track's type is knob 4 of its TRACK page (2.6): SEQUENCE · SAMPLE · MIDI OUT · SYNTH; SYNTH is the next page
- The SYNTH page names its 14 pages, the open one filled (DATA steps, a tap takes one), and shows four dials (2.6)

**Sequencing**

- 16 tracks, each one of five types: a pad sequence, 16 LEVELS, a single sample, the built-in synth, or MIDI out to
  another instrument
- 16 LEVELS (2.7): a track of one sound – on its TRACK page the 16 pads play it in semitones, pad 1 as sampled
- Note repeat, swing, count-in, knob automation
- A track page: switch tracks on and off, solo, mute groups
- SEQ · PADS (2.5): the bank's 16 pads with their sounds, to play while the tracks run
- A song mode

**Effects**

- Per pad and per track, plus delay, reverb, glue and tape on the mix
- PERFORM, the first page of FX: effects on the pads to play by hand, and four knobs over the whole mix (2.5):
  FILTER, CRUSH, ECHO, GATE

## Where it runs

| Device | Controls | Status |
|---|---|---|
| VIBE FM | six areas on K1–K6, each with pages | the main target |
| Akai MPC Sample | the MPC's own keys, pads, knobs and 320 × 240 display | since 2.2 |
| VIBE Micro and other touch displays | the display: see below | since 2.3 |

**On a touch display (2.3)**

- Tap the area's name or the pad map in the header: the 16 pads, the six areas, REC PLAY STOP, SHIFT and the bank
- SAMPLE: take START or END by its line and drag it sideways; zoomed in, push the waveform with a finger
- CHOP: drag a cut; zoomed in, push the view
- Drag up or down in a column: that column's knob, as before
- Encoder A steps through the pads. Encoder B turns the knob whose column you tapped (marked "B"), knob 1 at first
- 2.4: a tap just beside a key still takes it, a finger that slips a little is still a tap, and what the tap took
  lights up for a moment

**Two encoders (2.7)**

- Encoder B turns the marked knob on TRACK, SYNTH, MIX and SENDS too; A takes what B did there (SYNTH and SENDS:
  the track, MIX: the row VOL PAN FILTER)
- Encoder A at the end of a bank: three clicks further go on into the next bank. SHIFT + A changes the bank at once

**SEQ: what a track is doing (2.4)**

- The whole tile flashes green: it starts on the next bar. It flashes red: it stops on the next bar
- A green frame and foot: it runs. Dark with "OFF": it is switched off
- Without a touch display, encoder B takes the knob you turned last
- Following a MIDI clock, the sequencer keeps to the master's position instead of drifting away over many bars

On the MPC Sample it installs with the other VIBE FM firmwares from
[The Firmware Hub](https://thefirmwarehub.com/mpc-sample/). It runs from the microSD card and leaves Akai's software as
it is.

## Documentation

- `manual.html`: the manual – every page and control, with pictures
  ([online](https://thefirmwarehub.com/mpc-sample/zvampler/manual/))
- `guide.html`: a short guide with learning paths
- `cheatsheet.html`: every key (German: `cheatsheet-de.html`)
- `KONZEPT.md`: the design notebook, in German

## Build

The firmware is built with the VIBE FM SDK. Put this repository at `firmware/sampler/` in the SDK, then:

```
tools/build.sh sampler                      # build/sampler.wasm (+ sampler.vibe.aot for the device)
node tools/vibe-check.mjs build/sampler.wasm
tools/deploy-device.sh sampler              # onto a VIBE
python3 firmware/sampler/demo/mkdemo.py     # the demo kit for the browser
```

It needs 320 MB of memory (`"memory_mb"` in `firmware.json`, SDK protocol section 3).

## License

GNU General Public License 3.0 or later – see `LICENSE` and `NOTICE`. Name the author, Sven Trogus (zvenson), keep
`NOTICE` with every copy, and pass on the source of what you build on it under the same license. The name ZVAMPLER is
not part of the license.

MPC and Akai are trademarks of inMusic, Ableton Live is a trademark of Ableton AG, JJOS is the work of JJ. ZVAMPLER is
not affiliated with any of them and contains none of their code.
