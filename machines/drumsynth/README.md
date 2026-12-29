# Drum Synth

Play ten OP-XY Drumline models across the keyboard as one chromatic synth.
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

## Build and test

The combined review branch is `johnnywagner/open-xy:feature/drum-synth-staging`.
The SDK changes are on `sdk/stock-drumline-voices`. From the combined
checkout, run the following commands with the [pinned tools](../../docs/build.md).

```sh
python3 sdk.py test --machine machines/drumsynth --firmware
python3 sdk.py build --machine machines/drumsynth --profiling on --sweep on \
  --stock-os /path/to/stock-1.2.1/os.ldr --out /path/outside/checkouts/drumsynth-001
```

Pass your previous `layout.json` using `--layout` when updating an existing
installation. Keep the stock OS and generated packages outside the repository.
This machine uses the experimental SDK 2 [stock voice binding](../../docs/machines/synth.md#stock-voices).
The device supplies Drumline audio and stock artwork. Host tests check timing,
parameters, drawing and voice callbacks with silent audio and placeholder
graphics. The host CPU estimate excludes the firmware renderer.

See [device QA](QA.md) and [profiling](../../docs/profiling.md) before a
catalog submission. This revision has no measured device CPU figures yet.

[License](LICENSE)
