#pragma once
#include <opxy/hardware/AudioFormat.hpp>
#include <opxy_generated/drumsynth/parameters.hpp>

namespace drumsynth {
// Whether random varies pitch: knob 2's press toggle, an off/on enum.
inline bool random_pitch(opxy::i32 value) { return value >= 0x40000000; }

// The model control: an enum of the models the extension offers, in stock order.
// Each press advances six saved choices, matching the width of a stock model.
const opxy::u32 models = 10;
inline opxy::u32 modelOf(opxy::i32 value) {
    if (value <= 0) return 0;
    const opxy::u32 index = ((static_cast<opxy::u32>(value) >> 16) * models) >> 15;
    return index < models ? index : models - 1;
}
// The stock engine's number for a choice: choices from 7 on are one further along.
inline opxy::u32 stockModel(opxy::u32 choice) { return choice < 7 ? choice : choice + 1; }
}
