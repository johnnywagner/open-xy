# Drum Synth

An Open-XY synth, ID `drumsynth`: the OP-XY's own drumline drum models played
like any other synth. All 24 keys share one engine; the played note sets the
pitch (C4 is the model's own tuning), so brain, transpose and modulation work
as on the stock synths.

The envelope page plays as loop, attack, gate and length, on knobs 1 to 4,
instead of an amp envelope. Loop steps through one-shot, loop and sync, ten
detents a step. Loop re-hits a held note each time it falls to about -30 dB, as
stock's loop mode does, so length sets the rate. Sync does the same, but each
gap snaps to the tempo division nearest that time (1/64 to 4 bars, with
triplets), or, shorter than 1/64, to the played key, so very short repeats play
the key's note and follow the keys: the key's longest octave under 1/64, and an
octave up for each octave shorter the length goes, the same step for every key
(so a key low enough to cross under 1/64 sits an octave up from its neighbours).
Each repeat is timed from the last, as in loop, so turning length steps through
divisions or octaves. "sync" under the
loop glyph lights while it is on.
Attack and length are drumline's own, with its ranges (length 50 is nominal).
Gate releases the hit once the key goes up: at 0 a hit plays out as a one-shot,
and higher values release sooner, in one smooth ramp to silence, 10 ms at the
maximum; its knob turns the other way, clockwise toward a longer ring, and moves
half as far again a click as other knobs (locks and LFOs keep the full range).
Turned to 0 while a hit is fading, gate holds it at the level it reached.
A quickly stopped hit would make the OP-XY pop as its output switches off after
silence (stock drumline's gate pops the same way), so the latest released note
stays open for 1.25 s under a 22 kHz tone at -80 dB: inaudible, but recordings
will show it.

M2 is the machine's own page (`envelope.cpp`, `envelope.svg.fragment`): attack
leans the rise and length the fall, both upright at 00, gate's dot travels down
the fall (at its foot for 0), and the one-shot and loop glyphs show the mode,
the other one grey. Labels fade in while their knob turns and out after, as on
stock's pages; an encoder click shows stock's filter envelope. The dots
and glyphs are the device's own drawings, which the SDK copies from its stock
drumline artwork when the page starts; the build ships none of them.

| Knob | Control |
| --- | --- |
| 1 | Model: kick, snare, hihat, shaker, clap, congas, fm, pitch, tambourine, resonator; press for the next model (resonator wraps to kick) |
| 2 | Random: stock's per-hit variation without pitch. Press to switch to rnd+ptch, stock's random with pitch, and back; both share the one amount. The press is saved with the project and can't be locked |
| 3 | Param 1: the model's first own control, titled as stock drumline titles it (kick punch, snare snare, hihat era, ...) |
| 4 | Param 2: the model's second own control, likewise (kick tone, snare punch, hihat tone, ...) |

The sound and the page artwork are the device's own: the machine runs stock
drumline voices through the SDK's [stock voices](../../docs/api.md#stock-voices)
and draws on stock's drumline artwork through
[stock artwork](../../docs/display.md#stock-artwork).
This repository holds no Teenage Engineering code, data or artwork, only the
machine's own code and the stock element IDs it binds. It needs SDK 1.10. On the
host (tests, preview, CPU estimate) the voices are silent; listen on the device.

Drum Synth plays as many notes as stock allows any synth: 27 at once across all
tracks, 8 on each track. Each voice costs more than a stock drumline voice (it runs
through the synth path so it can play chromatically): about 3.3% of the audio
budget a voice playing or looping, about 4% in sync at its shortest lengths, so a
project with many notes starting together can reach the CPU limit sooner than the
same project on Drumline.

## Where this lives

This folder rides on the `feature/drum-synth` review branch beside the SDK work
it needs, so the two can be reviewed and built together. Open-XY keeps machines
in their own repositories; it can move to one, and reach the builder through
`catalog/machines.json`, once the SDK side is settled.

## Test and build

From the repository root:

```sh
python sdk.py test --machine machines/drumsynth
python sdk.py preview --machine machines/drumsynth --out ../previews/drumsynth-001
```

The preview and tests run silent voices (see above). For the device, build
firmware with `--machine machines/drumsynth` as in the
[firmware build guide](../../docs/build.md).

[LICENSE](LICENSE) covers this machine.
