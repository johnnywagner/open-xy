#include "display.h"
#include <opxy/control_interaction.hpp>
#include "core.h"

namespace drumsynth {
using opxy::i32;
using opxy::u32;

// Node order follows definition.json's artwork IDs: the models in stock order,
// then each model's moving parts, then the Shift overlay's arrow and glyphs.
enum Node : u32 {
    kick = 0, snare, hat, shaker, clap, congas, fm, tom, tambourine, resonator,
    kick_rings = models,                  // 3
    kick_hammer = kick_rings + 3,
    snare_skins,                          // 6
    hat_cymbal = snare_skins + 6,
    hat_plates,                           // 2
    clap_left = hat_plates + 2,
    clap_right,
    clap_smack,
    conga_skins,                          // 2 x 10
    tom_shells = conga_skins + 20,        // 3
    tambourine_shingles = tom_shells + 3, // 6
    resonator_rings = tambourine_shingles + 6,  // 4
    arrow = resonator_rings + 4,
    play_mode,
    unused_drawing,  // a stock drawing this machine doesn't offer, kept out of view
    node_count
};
static_assert(node_count == Frame::node_count, "Node order matches definition.json");

// Stock's names, in stock order, as this machine's own strings.
static const char* const model_names[models] = {
    "kick", "snare", "hi-hat", "shaker", "clap", "congas", "fm", "tom", "tambourine", "resonator"};

// Times in Q10 seconds, as stock's dbox page sets them.
const i32 hit_rest = 4096;  // longer than every motion; the time since a hit stops here
const i32 kick_length = 307, snare_length = 163, hat_length = 307, shaker_length = 410, clap_length = 179,
          conga_length = 122, fm_length = 205, tom_length = 307,
          tambourine_length = 717, resonator_length = 717;
// The name stays 2 s after the model encoder last turned, then goes.
const i32 name_hold = 2048;
// Tenths of a degree per Q10 radian, for stock's small shears as turns.
const i32 tenths_per_radian = 573;
const i32 unit = opxy::draw::unit;

inline void display_reset(DisplayState& state) { state = DisplayState(); }

// A control's value as stock shows a whole amount: two digits, 00..99, no decimal.
inline void amount(char* text, i32 value) {
    const u32 n = ((static_cast<u32>(value < 0 ? 0 : value) >> 16) * 100) >> 15;
    const u32 shown = n > 99 ? 99 : n;
    text[0] = static_cast<char>('0' + shown / 10);
    text[1] = static_cast<char>('0' + shown % 10);
    text[2] = 0;
}

// 1 at the hit, falling to 0 after `length`.
inline i32 fall(i32 since, i32 length) { return since >= length ? 0 : unit - since * unit / length; }
// sin(radians_per_q10 * value), Q10, for a Q10 value.
inline i32 wave(i32 value, i32 radians) { return opxy::draw::sine(value * radians * tenths_per_radian / unit); }
// A note-keyed pseudo-random value, -unit .. unit - 1, the same for a whole hit.
inline i32 scatter(u32 notes, u32 index) {
    u32 x = notes * 2654435761u + index * 40503u;
    x ^= x >> 15;
    x *= 2246822519u;
    return static_cast<i32>((x >> 16) & 2047) - unit;
}

// Scales a node by `scale` and turns it by `tenths` about the pixel (cx, cy).
inline void pivot(Frame& frame, u32 node, i32 cx, i32 cy, i32 scale, i32 tenths) {
    const opxy::draw::Turn turn = opxy::draw::rotation(tenths);
    const i32 a = opxy::draw::floor_q10(scale * turn.cos), b = opxy::draw::floor_q10(scale * turn.sin);
    opxy::draw::place(frame, node, cx * unit - (a * cx - b * cy), cy * unit - (b * cx + a * cy), scale, 0,
                      opxy::draw::keep);
    opxy::draw::turn(frame, node, turn);
}
inline void rest(Frame& frame, u32 node) { opxy::draw::place(frame, node, 0, 0, unit, 0, opxy::draw::keep); }

// The fm drawing's spring, as stock's: stiffness 80, damping 4, resting when small.
inline void spring(i32& position, i32& velocity, i32 dt) {
    velocity += opxy::draw::floor_q10(dt * (-80 * position - 4 * velocity));
    position += opxy::draw::floor_q10(dt * velocity);
    if (position > -10 && position < 10 && velocity > -10 && velocity < 10) position = velocity = 0;
}

// Each model's motion on a hit, after stock's animators. Stock's shears and
// non-uniform scales become the turns and uniform scales a node can hold.
inline void animate(DisplayState& state, Frame& frame, u32 model) {
    using namespace opxy::draw;
    const i32 since = state.since;
    switch (model) {
        case kick: {  // The rings pull inward, innermost most; the hammer strikes the centre.
            const i32 e = fall(since, kick_length);
            for (i32 i = 0; i < 3; ++i)
                pivot(frame, kick_rings + i, 240, 120, unit - (i * e / 2) * 174 / unit, 0);
            place(frame, kick_hammer, 0, -e * 18855 / unit, unit, 0, keep);
            break;
        }
        case snare: {  // The stack of skins compresses from the top, with a fast attack.
            const i32 e = fall(since, snare_length), gone = unit - e;
            const i32 pulse = gone < 51 ? gone * unit / 51 : unit - (gone - 51) * unit / (unit - 51);
            for (i32 i = 0; i < 6; ++i) place(frame, snare_skins + i, 0, pulse * 4 * i, unit, 0, keep);
            break;
        }
        case hat: {  // The cymbal rocks, damped.
            const i32 e = fall(since, hat_length);
            const i32 k = (655 * e / unit) * wave(e, 30) / unit;
            // A turn this far about (240, 115) would need its origin above the node
            // bounds: the cymbal group lifts, and its two plates turn within it.
            place(frame, hat_cymbal, 0, node_top * unit, unit, 0, keep);
            for (u32 i = 0; i < 2; ++i) {
                pivot(frame, hat_plates + i, 240, 115, unit, k * tenths_per_radian / unit);
                frame.nodes[hat_plates + i].y -= node_top * unit;
            }
            break;
        }
        case shaker: {  // The whole shaker rocks about its foot.
            const i32 e = fall(since, shaker_length);
            const i32 k = (154 * e / unit) * wave(e, 25) / unit;
            pivot(frame, shaker, 240, 200, unit, k * tenths_per_radian / unit);
            break;
        }
        case clap: {  // The hands meet at the hit and part again; the smack flashes.
            const i32 t = since >= clap_length ? unit : since * unit / clap_length;
            place(frame, clap_left, (unit - t) * 44, 0, unit, 0, keep);
            place(frame, clap_right, (t - unit) * 44, 0, unit, 0, keep);
            if (t >= 204) hide(frame, clap_smack);
            break;
        }
        case congas: {  // The struck conga, alternating, sinks towards its foot, its top most.
            const i32 e = fall(since, conga_length);
            const i32 e2 = e * e / unit;
            const u32 struck = state.notes & 1;
            for (u32 i = 1; i < 10; ++i) {
                const i32 phase = static_cast<i32>(i) * unit / 9;
                place(frame, conga_skins + struck * 10 + i, 0, (phase * phase / unit) * e2 / unit * 22, unit, 0, keep);
            }
            break;
        }
        case fm: {  // Each hit kicks a spring that rocks and swells the drawing.
            const i32 e = fall(since, fm_length);
            pivot(frame, fm, 240, 120, unit - e * 82 / unit + state.bulge * 307 / unit,
                  state.tilt * tenths_per_radian / unit);
            break;
        }
        case tom: {  // The shells pull inward, innermost most.
            const i32 e = fall(since, tom_length);
            for (i32 i = 0; i < 3; ++i) {
                const i32 phase = i * unit / 2;
                const i32 reach = unit + phase - (3 * unit - phase) * 204 / unit;
                pivot(frame, tom_shells + i, 240, 120, unit - (e * 153 / unit) * reach / unit, 0);
            }
            break;
        }
        case tambourine: {  // The frame rocks and each shingle jingles about its pin.
            static const i32 pin[6][2] = {{258, 81}, {286, 105}, {292, 140}, {221, 81}, {195, 105}, {189, 140}};
            const i32 e = fall(since, tambourine_length);
            const i32 k = (123 * e / unit) * wave(since + unit * 2 / 44, 22) / unit;
            pivot(frame, tambourine, 240, 120, unit, k * tenths_per_radian / unit);
            const i32 squeeze = (wave(since, 17) < 0 ? -wave(since, 17) : wave(since, 17)) * 123 / unit;
            for (u32 i = 0; i < 6; ++i) {
                pivot(frame, tambourine_shingles + i, pin[i][0], pin[i][1], unit - squeeze * e / unit, 0);
                frame.nodes[tambourine_shingles + i].x +=
                    (floor_q10(scatter(state.notes, i) * e) * wave(since, 24) / unit) * 13 / 5;
            }
            break;
        }
        case resonator: {  // A ripple travels outward through the rings.
            static const i32 delay[4] = {56, 42, 27, 13}, swing[4] = {112, 150, 228, 473};
            for (u32 i = 0; i < 4; ++i) {
                const i32 v = since - delay[i];
                if (v <= 0 || v >= resonator_length) continue;
                const i32 left = unit - v * unit / resonator_length;
                // The largest scale whose origin stays within the node bounds.
                const i32 scale = unit + (swing[i] * (left * left / unit) / unit) * wave(v, 36) / unit;
                pivot(frame, resonator_rings + i, 240, 120, clamp(scale, 512, 1290), 0);
            }
            break;
        }
        default: break;
    }
}

// Shows the selected model's drawing with stock's hit motion and stock's arrow
// centred in knob 1's value box; while the model encoder turns, the model's name
// beside the drawing for 2 s. Knobs 2 to 4 read 0..99.
inline void display(DisplayState& state, const opxy::draw::Input& input, Frame& frame) {
    using namespace opxy::draw;
    const u32 model = model_of(input.slots[0]);
    // The first frame after a reset adopts the note count and model without
    // fabricating a hit or a turn.
    if (!state.ready) {
        state.ready = 1;
        state.notes = input.note_serial;
        state.since = hit_rest;
        state.touched = opxy::control_interaction::latest(input.track).serial;
        state.model = model;
        state.name_age = name_hold;
    }
    const i32 dt = clamp(input.elapsed, 0, 102);
    state.since = clamp(state.since + dt, 0, hit_rest);
    state.name_age = clamp(state.name_age + dt, 0, name_hold);
    // Only the model encoder's own turn or press shows the name; a value a lock or
    // the sequencer moves doesn't.
    const opxy::control_interaction::Event touch = opxy::control_interaction::latest(input.track);
    if (touch.serial != state.touched) {
        state.touched = touch.serial;
        if (touch.physical_knob == 0) state.name_age = 0;
    }
    if (model != state.model) {  // A hit belongs to the drawing it struck.
        state.model = model;
        state.since = hit_rest;
        state.tilt = state.tilt_v = state.bulge = state.bulge_v = 0;
    }
    if (input.note_serial != state.notes) {
        state.notes = input.note_serial;
        if (!input.reduced_motion) {
            state.since = 0;
            if (model == fm) {
                const i32 angle = (scatter(state.notes, 17) + unit) * 900 / unit;
                state.tilt_v -= sine(angle + 900) * 3 / 2;
                state.bulge_v -= sine(angle) * 3 / 2;
            }
        }
    }
    spring(state.tilt, state.tilt_v, dt);
    spring(state.bulge, state.bulge_v, dt);

    for (u32 i = 0; i < node_count; ++i) rest(frame, i);
    for (u32 i = 0; i < models; ++i)
        if (i != model) hide(frame, i);
    hide(frame, unused_drawing);
    animate(state, frame, model);

    hide(frame, play_mode);
    // Stock's arrow, its box's centre on the value box's: (30, 10.15) to (90, 10).
    place(frame, arrow, 60 * unit, -154, unit, 0, keep);

    // The name at stock's place.
    if (state.name_age >= name_hold) text(frame, 0, hidden_x * unit, hidden_y * unit, unit, "");
    else text(frame, 0, 70 * unit, 120 * unit, unit, model_names[model]);
    header(frame, 0, " ");
    for (u32 position = 1; position < 4; ++position) {
        char caption[header_capacity];
        amount(caption, input.parameters[position]);
        header(frame, position, caption);
    }
}
}
