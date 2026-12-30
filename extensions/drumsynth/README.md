# Drum Synth extension

Select **Drum Synth** on an instrument track to play ten OP-XY Drumline models across the keyboard as one chromatic synth.
All keys share the same sound. The pitched models retain the original
per-model tuning offsets, so C4 lands near a C in the model's own register.
Shaker and clap remain unpitched.

## M1

| Encoder | Turn | Press |
| --- | --- | --- |
| 1 | Select the model | Advance one model, wrapping to kick |
| 2 | Set per-hit variation | Switch between random and rnd+ptch |
| 3 | Adjust the first model-specific parameter, such as kick punch | |
| 4 | Adjust the second, such as kick tone | |

The models are kick, snare, hihat, shaker, clap, congas, FM, pitch,
tambourine and resonator. The model control keeps the existing 60 saved
choices, six per model. Knobs 3 and 4 use the stock titles for the active
model. Random leaves pitch alone until you enable rnd+ptch. This toggle
is saved with the project and cannot be step-locked. Both modes use the
same amount.

## M2

| Encoder | Behavior |
| --- | --- |
| 1 | Choose one-shot, loop or sync |
| 2 | Set attack |
| 3 | Set gate release. Turn clockwise for more ring |
| 4 | Set length. 50 is nominal |

Loop retriggers a held note as the hit decays. Sync snaps that interval
to a division from 1/64 to four bars, including triplets. Very short
intervals follow the played pitch in octave steps. An encoder click
switches to the filter envelope.

At gate zero a hit rings out. At maximum gate it fades over about 10 ms
after key-up. The latest gated release can keep one voice active for
another 1.25 seconds. Its alternating signal at 22.05 kHz and about
−80 dBFS reduces output shutdown clicks. It can appear in recordings.

## Playback code

The extension computes repeat intervals in [timing.h](timing.h) and schedules
each hit in [repeat.h](repeat.h). [delay.h](delay.h) aligns the next hit to
the fractional sample and fades the old tail. [release.h](release.h) handles
the gate and quiet hold. The SDK passes envelope levels and variation values
to the scheduler and performs the requested restart on the device.

## Build and test

Use the [combined review branch](https://github.com/johnnywagner/open-xy/tree/feature/drum-synth-extension)
and the [pinned tools](../../docs/build.md) for OS 1.2.1. Run these from the SDK root.

```sh
python3 sdk.py test --extension extensions/drumsynth --firmware
python3 sdk.py build --extension extensions/drumsynth --profiling on --sweep on \
  --stock-os /path/to/stock-1.2.1/os.ldr --out /path/outside/checkouts/drumsynth-001
```

For an existing collection, replace the former Drum Synth machine with this
extension. Keep your other machines and extensions and pass the previous
`layout.json` using `--layout`. This preserves the instrument ID and page used
by saved projects. The command above builds only Drum Synth.

The [native adapter](../../docs/extensions.md#drum-synth) handles the stock
renderer, M2 page and artwork. The OP-XY supplies the sounds and graphics.
Browser kits and loadable files are unsupported. Host tests use silent voices.
The prior Combo 008 results describe the earlier machine build. Run the
[device checks](QA.md) and [profiling](../../docs/profiling.md) on the extension
release before publishing it. Keep firmware and device data private.

[License](LICENSE)
