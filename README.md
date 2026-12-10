# ZVAMPLER

A sampler firmware for VIBE FM: record from IN 1 or load WAV / MP3, 4 × 16 pads, CHOP, a sequencer with 16 tracks,
note repeat, swing and knob automation, a song, pad FX, delay, reverb, glue, tape, performance FX, resample and export.

The controls: six areas on K1–K6, each with its pages – the same K key again (or TAP TEMPO on a controller) is the next
page. `cheatsheet.html` lists every key, `KONZEPT.md` is the design notebook (German).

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
