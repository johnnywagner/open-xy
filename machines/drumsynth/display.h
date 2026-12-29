#pragma once
#include <opxy/ui/Drawing.hpp>
#include <opxy/ui/MachineScreen.hpp>

namespace drumsynth {
// Matches resources.display in definition.json: the stock drumline artwork's
// model drawings and the parts of them that move, the Shift overlay's arrow and
// play-mode glyphs, its model name as a text slot, and one palette entry.
using Frame = opxy::draw::Frame<0, 0, 62, 1, 1>;
struct DisplayState {
    opxy::u32 ready;         // 0 until a frame has adopted the note count and model
    opxy::u32 notes;         // the note-start count last seen
    opxy::i32 since;         // time since the hit, Q10 seconds, held at hit_rest
    opxy::u32 touched;       // the last control interaction's serial seen
    opxy::u32 model;         // the model drawn last
    opxy::i32 name_age;      // time since the model encoder last turned, Q10 seconds
    opxy::i32 tilt, tilt_v;  // the fm drawing's spring: tilt and scale, with velocities
    opxy::i32 bulge, bulge_v;
};
}
