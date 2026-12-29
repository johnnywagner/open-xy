#pragma once
#include <opxy/ui/Drawing.hpp>
#include <opxy/ui/MachineScreen.hpp>

namespace drumsynth { namespace envelope {
// Matches resources.envelopeDisplay in definition.json: the M2 page's four envelope
// lines (rise, the top in two halves, fall), the attack and length markers, five dots, the one-shot
// glyph (3 parts) and the loop glyph (2 parts), whose outlines the SDK borrows from
// the device's own artwork; four labels, one per knob (the first, loop's, empty),
// which fade with their knob as stock's titles do; the synced loop's "sync" under
// the loop glyph, lit and grey (one shown, the other parked); two palette entries.
using Frame = opxy::draw::Frame<4, 2, 16, 6, 2>;
struct DisplayState {
    opxy::u32 ready;      // 0 until a frame has adopted the controls
    opxy::i32 last[4];    // attack and length as last drawn (others unused)
    opxy::u32 key;        // the outlines' geometry key, nonzero
};
}}
