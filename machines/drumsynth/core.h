#pragma once
#include <opxy/audio.hpp>
#include <opxy/stock_drumline.hpp>

namespace drumsynth {
// One stock drumline voice per note; the OP-XY's own drumline code renders it.
struct Voice { opxy::stock_drumline::Voice drum; };
// State shared by every voice; empty when voices share nothing.
struct Shared {};

// Whether random varies pitch: knob 2's press toggle, an off/on enum.
inline bool random_pitch(opxy::i32 value) { return value >= 0x40000000; }

// The model control: an enum of the models this machine offers, in stock order.
// Each model spans six choices, so it takes six encoder detents, as stock's
// model encoder does: stock's value is six play modes for each model.
const opxy::u32 models = 10;
inline opxy::u32 model_of(opxy::i32 value) {
    const opxy::u32 index = ((static_cast<opxy::u32>(value) >> 16) * models) >> 15;
    return index < models ? index : models - 1;
}
// The stock engine's number for a choice: choices from 7 on are one further along.
inline opxy::u32 stock_model(opxy::u32 choice) { return choice < 7 ? choice : choice + 1; }
}
