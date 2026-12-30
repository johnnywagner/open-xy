// Exercise the real release and repeat helpers without calling firmware.
#include "../delay.h"
#include "../release.h"
#include "../repeat.h"

#include <cassert>

int main()
{
    using namespace drumsynth;
    assert(log2Q8(kLoopLevel) == kFloorLevel);
    for (i32 level = kFloorLevel + 1; level < 8192 - 64; ++level) {
        for (i32 peak = level + 64; peak < 8192; peak += 41) {
            for (u32 blocks = 0; blocks < 32768; blocks = blocks * 2 + 1) {
                const u32 n = (level - kFloorLevel) * (blocks ? blocks : 1);
                const u32 d = peak - level;
                const u32 original = (n / d) * 64 + ((n % d) * 64) / d;
                assert(remainingSamples(level, peak, blocks) == original);
            }
        }
    }
    Playback voice{};
    voice.peakAt = voice.measured = voice.division = voice.sound = voice.exact = 7;
    restart(&voice);
    assert(!voice.peakAt && !voice.measured && !voice.division && !voice.sound && !voice.exact);
    remember(42, 5512);
    assert(tempoRehit(&voice, 1200, 42, true, 0x40000000, true, c4Increment) == -1);
    assert(voice.exact && voice.measured == 5512);
    assert(tempoRehit(&voice, 1200, 43, false, 0x40000000, true, c4Increment) == -1);
    assert(!voice.exact);
    assert(periodOf(4, 1200) == 5512 * 256 + 128);
    assert(periodOf(4, 600) == 11025 * 256);

    voice.release = released;
    voice.releaseOrder = ++latestRelease;
    constexpr i32 frames = opxy::block_frames;
    constexpr i32 fade = releaseHoldFade * frames;
    constexpr i32 end = releaseHoldBlocks * frames;
    for (i32 block = 0; block < releaseHoldBlocks; ++block) {
        assert(holding(&voice));
        i32 output[frames];
        for (i32 i = 0; i < frames; ++i) {
            output[i] = 17 - i;
        }
        addHold(&voice, output);
        for (i32 i = 0; i < frames; ++i) {
            const i32 at = block * frames + i;
            const i32 k = at < fade ? at : end - at < fade ? end - at : fade;
            const i32 level = (releaseHoldLevel * k) / fade;
            assert(output[i] == 17 - i + (i & 1 ? -level : level));
        }
    }
    assert(!holding(&voice));
    ++latestRelease;
    voice.hold = 8;
    i32 output[frames] = {};
    addHold(&voice, output);
    assert(voice.hold == releaseHoldBlocks - 7);
    assert(output[0] == releaseHoldLevel / 8);
    // Switching back into sync restarts once and reusing a voice clears all history.
    assert(schedule(&voice, nullptr) == -1);
    Hit hit{};
    hit.bpmX10 = 1200;
    hit.ready = true;
    hit.increment = c4Increment;
    assert(schedule(&voice, &hit) == 0);
    restart(&voice);
    assert(!releasedOut(&voice) && !holding(&voice) && !voice.delay && !voice.priorDelay);
    applyGate(&voice, output, 0);
    assert(voice.release == 0);
    applyGate(&voice, output, released);
    assert(voice.release > 0 && voice.hold == 1);
    const auto position = voice.release;
    applyGate(&voice, output, 0);
    assert(voice.release == position);
    for (int i = 0; i < 7; ++i) {
        applyGate(&voice, output, released);
    }
    assert(releasedOut(&voice));

    // A hit delayed by one and a half samples starts halfway through sample one.
    restart(&voice);
    for (auto& sample : output) {
        sample = 0;
    }
    finishBlock(&voice, output, true, 384);
    assert(voice.fresh && voice.delay == 384);
    output[0] = 65536;
    finishBlock(&voice, output, false, -1);
    assert(!voice.fresh && output[0] == 0 && output[1] == 32768 && output[2] == 32768);
}
