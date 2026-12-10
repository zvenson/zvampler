<p align="center"><img src="icon.png" alt="ZVAMPLER" width="640"></p>

# ZVAMPLER

A sampler firmware for [VIBE FM](https://thefirmwarehub.com/platform/). It also runs on the Akai MPC Sample, on that
device's own buttons, pads and display.

The workflow borrows from two things I like: JJOS on the MPC 1000 (pads first, a track view, mutes, 16 levels) and
Ableton Live (tracks you switch on and off while everything keeps running). It is a small hobby sampler, not a
replacement for either. Things are missing and some are rough.

## What it does

- Record from the input onto a pad, or load WAV and MP3 files
- 4 banks of 16 pads
- CHOP: cut a sample into slices by transients, in equal parts or by hand
- A sequencer with 16 tracks: note repeat, swing, count-in, knob automation
- A track page: switch tracks on and off, solo, mute groups, effects per track
- A song mode
- Effects: pad FX, delay, reverb, glue, tape, and performance FX
- Resample the running pattern onto a pad, export WAV
- A built-in synth (OberVave's engine) for tracks that want notes instead of samples

## Where it runs

| Device | Controls | Status |
|---|---|---|
| VIBE FM | six areas on K1–K6, each with pages | the main target |
| Akai MPC Sample | the MPC's own keys, pads, knobs and 320 × 240 display | since 2.2 |

On the MPC Sample it installs with the other VIBE FM firmwares from
[The Firmware Hub](https://thefirmwarehub.com/mpc-sample/). It runs from the microSD card and leaves Akai's software as
it is.

## Documentation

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
