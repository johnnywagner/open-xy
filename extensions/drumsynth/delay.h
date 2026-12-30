// Crossfade the outgoing hit with the next, including sub-sample restarts.
#pragma once
#include "timing.h"

namespace drumsynth {
using namespace timing;

/// The old hit, restarted at the end of this block, fades to silence across it, as
/// stock's loop does: from full at its first sample to nothing at its last.
/// @param output One block of mono Q31 samples.
static void fadeTail(i32* output)
{
    const i32 frames = static_cast<i32>(opxy::block_frames);
    const i32 step = 0x7fffffff / (frames - 1);
    i32 gain = step * (frames - 1);
    for (i32 i = 0; i < frames; ++i, gain -= step) {
        output[i] = opxy::q31::multiply(output[i], gain);
    }
}

/// Linear interpolation between neighbouring samples x and y, `fraction` (0..255)
/// of the way from y back to x, as the delay has always worked it out.
/// @param x Input value.
/// @param y Second Q31 sample.
/// @param fraction Interpolation weight from 0 to 255.
/// @return Interpolated Q31 sample.
inline i32 lerp(i32 x, i32 y, i32 fraction)
{
    return x + ((y >> 8) - (x >> 8)) * fraction;
}

/// Delays the block by the hit's own offset (`delay`, samples, Q8), fractions by
/// linear interpolation, so a restart sounds on its exact sample. The block before
/// (`pending`) supplies what comes before. Just after a restart (`fresh`) that is
/// the old hit, `priorDelay` late, whose faded tail plays on over the new hit's
/// start rather than being cut short.
///
/// Sample i of a stream `delay` late reads the stream at i - delay: whole samples
/// back, plus a fraction. Each part of the block reads only the side it can reach:
/// the block before (the new hit's silence across a restart) up to the delay, this
/// block after it. The old hit's tail reads only the block before, so it reaches
/// just the first samples of this one; past them it adds nothing.
/// Out of line, as the passes above, so its loops are hardware loops; the block
/// copies go through copyBlock, which compiles to one (here it didn't).
/// @param to Destination block.
/// @param from Source block.
static __attribute__((noinline)) void copyBlock(i32* to, const i32* from)
{
    for (u32 i = 0; i < opxy::block_frames; ++i) {
        to[i] = from[i];
    }
}
/// Align the current and previous blocks to the fractional restart time.
/// @param voice Per-note state owned by the audio callback.
/// @param output One block of mono Q31 samples.
static __attribute__((noinline)) void delayBlock(Playback* voice, i32* output)
{
    const i32 d = static_cast<i32>(voice->delay);
    const i32 dp = static_cast<i32>(voice->priorDelay);
    const bool fresh = voice->fresh;
    voice->fresh = 0;
    if (!d && !dp) {
        return;
    }
    const i32 frames = static_cast<i32>(opxy::block_frames);
    static i32 now[opxy::block_frames]; // this block as rendered; one voice renders at a time
    i32* const before = voice->pending;
    copyBlock(now, output);
    // The new (or only) hit.
    {
        const i32 whole = d >> 8;
        const i32 part = d & 0xff;
        i32 i = 0;
        if (!part) {
            if (fresh) {
                for (; i < whole; ++i) {
                    output[i] = 0;
                }
            } else {
                for (; i < whole; ++i) {
                    output[i] = before[frames - whole + i];
                }
            }
            for (; i < frames; ++i) {
                output[i] = now[i - whole];
            }
        } else {
            // x at i - s, y the sample after it (s is at most a block).
            const i32 fraction = 256 - part;
            const i32 s = whole + 1;
            if (fresh) {
                for (; i < s - 1; ++i) {
                    output[i] = 0;
                }
            } else {
                for (; i < s - 1; ++i) {
                    output[i] = lerp(before[frames - s + i], before[frames - s + i + 1], fraction);
                }
            }
            output[i] = lerp(fresh ? 0 : before[frames - 1], now[0], fraction);
            for (++i; i < frames; ++i) {
                output[i] = lerp(now[i - s], now[i - s + 1], fraction);
            }
        }
    }
    // The old hit's tail, across a restart (at no delay it reads only this block,
    // where it is silent).
    if (fresh && dp) {
        const i32 whole = dp >> 8;
        const i32 part = dp & 0xff;
        if (!part) {
            for (i32 i = 0; i < whole; ++i) {
                output[i] += before[frames - whole + i];
            }
        } else {
            const i32 fraction = 256 - part;
            const i32 s = whole + 1;
            for (i32 i = 0; i < s - 1; ++i) {
                output[i] += lerp(before[frames - s + i], before[frames - s + i + 1], fraction);
            }
            output[s - 1] += lerp(before[frames - 1], 0, fraction);
        }
    }
    copyBlock(before, now);
}

/// Finish one block, scheduling a restart at a Q8 sample offset in the next.
static void finishBlock(Playback* voice, i32* output, bool restarted, i32 offset)
{
    const u32 delay = voice->delay;
    if (restarted) {
        fadeTail(output);
    }
    delayBlock(voice, output);
    voice->priorDelay = delay;
    if (restarted) {
        voice->delay = offset >= 0 ? static_cast<u32>(offset) : 0;
        voice->fresh = 1;
    }
}
} // namespace drumsynth
