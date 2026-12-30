// Gate and quiet hold. Audio thread only.
#pragma once
#include "timing.h"

namespace drumsynth {
using namespace timing;

/// A ramp's next point: `step` (above 0) on, clamped at the end without a branch
/// (both are under 2^31, so the sum doesn't wrap).
/// @param p Progress through the release in Q31.
/// @param step Q31 release progress per sample.
/// @return Next progress value, clamped at full scale.
inline i32 rampOn(i32 p, i32 step)
{
    const u32 next = static_cast<u32>(p) + static_cast<u32>(step);
    const u32 end = static_cast<u32>(released);
    return static_cast<i32>(next < end ? next : end);
}
/// releaseLevel's smoothstep for p above 0, without its branches: for p above 0 they
/// give what the formula gives (at the ramp's end rest, and so the level, is exactly 0).
/// @param p Progress through the release in Q31.
/// @return Remaining gain in Q31.
inline i32 smoothLevel(i32 p)
{
    const i32 rest = opxy::q31::multiply(released - p, released - p);
    return rest + 2 * opxy::q31::multiply(p, rest);
}
/// The gate's release over a block (releaseLevel): its ramp from voice->release by
/// `step` (0 or more) a sample.
/// @param voice Per-note state owned by the audio callback.
/// @param output One block of mono Q31 samples.
/// @param step Q31 release progress per sample.
static __attribute__((noinline)) void releaseBlock(Playback* voice, i32* output, i32 step)
{
    i32 p = voice->release;
    for (u32 i = 0; i < opxy::block_frames; ++i) {
        p = rampOn(p, step);
        output[i] = opxy::q31::multiply(output[i], smoothLevel(p));
    }
    voice->release = p;
}
/// Whether the gate's release has run out.
/// @param voice Per-note state owned by the audio callback.
/// @return True at the end of the release ramp.
static bool releasedOut(const Playback* voice)
{
    return voice->release == released;
}
/// Whether the quiet hold is still to play: the gate released the hit (its ramp has
/// begun) and the hold's blocks aren't through. A held key, or gate 0, never holds.
/// addHold adds this block of it to `output`: full level between a linear fade in
/// over its first releaseHoldFade blocks and out over its last. A hold that a later
/// gated release has overtaken (releaseOrder) fades out from now, from the level it
/// has reached, so its tone doesn't step.
/// @param voice Per-note state owned by the audio callback.
/// @return True while quiet hold blocks remain.
static bool holding(const Playback* voice)
{
    return voice->release > 0 && voice->hold < releaseHoldBlocks;
}
/// The count of gate releases begun, by every voice on every drumline-voice track: the
/// OP-XY's output stays on while any of them sounds, so only the latest one holds.
static u32 latestRelease = 0;
/// Mix one quiet alternating block, fading older holds early.
/// @param voice Per-note state owned by the audio callback.
/// @param output One block of mono Q31 samples.
static __attribute__((noinline)) void addHold(Playback* voice, i32* output)
{
    if (voice->hold > 0 && voice->releaseOrder != latestRelease) {
        const i32 in = voice->hold < releaseHoldFade ? voice->hold : releaseHoldFade;
        const i32 out = releaseHoldBlocks - in;
        if (voice->hold < out) {
            voice->hold = out;
        }
    }
    const i32 fade = releaseHoldFade * static_cast<i32>(opxy::block_frames);
    const i32 level = releaseHoldLevel;
    // Between fades the alternating level is constant for 733 of 861 blocks.
    if (voice->hold >= releaseHoldFade && voice->hold < releaseHoldBlocks - releaseHoldFade) {
        static_assert(opxy::block_frames % 2 == 0, "Alternating pairs need an even block");
        for (u32 i = 0; i < opxy::block_frames; i += 2) {
            output[i] += level;
            output[i + 1] -= level;
        }
        ++voice->hold;
        return;
    }
    const i32 start = voice->hold * static_cast<i32>(opxy::block_frames);
    const i32 end = releaseHoldBlocks * static_cast<i32>(opxy::block_frames);
    for (u32 i = 0; i < opxy::block_frames; ++i) {
        const i32 into = start + static_cast<i32>(i);
        const i32 left = end - into;
        const i32 k = into < fade ? into : left < fade ? left : fade;
        const i32 sample = static_cast<i32>((static_cast<u32>(level) * static_cast<u32>(k)) /
                                            static_cast<u32>(fade));
        output[i] += i & 1 ? -sample : sample;
    }
    ++voice->hold;
}

/// Apply the gated fade and the quiet hold after a key release.
static void applyGate(Playback* voice, i32* output, i32 gate)
{
    const i32 step = fadeStep(gate);
    if (step > 0 && voice->release == 0) {
        voice->releaseOrder = ++latestRelease;
    }
    // A release once begun is applied every block, whatever gate does next: gate turned
    // to 0 mid-release (or so low its step rounds to 0) holds the hit at the level
    // the ramp has reached instead of jumping back to full.
    if (step > 0 || voice->release > 0) {
        releaseBlock(voice, output, step);
    }
    if (holding(voice)) {
        addHold(voice, output);
    }
}
} // namespace drumsynth
