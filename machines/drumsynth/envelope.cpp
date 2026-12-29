// The M2 page: loop, attack, gate and length (the track's words 8..11) drawn as an
// envelope. Attack leans the rise and length the fall, both upright at 00, and gate's
// dot travels down the fall: at 0 the hit rings out (the dot sits at the bottom),
// higher values fade it sooner after key-up. The one-shot and loop glyphs show the
// mode; the inactive one is grey. Each label fades in while its knob turns and out
// after, as stock's pages do (the SDK applies stock's fade).
#include "envelope.h"
#include <opxy/synth/StockDrumline.hpp>

namespace drumsynth { namespace envelope {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;

enum Part : u32 {
    rise = 0, top_left, top_right, fall,  // mutable paths, drawn at node scale 2
    attack_mark, length_mark,
    dot_start, dot_attack, dot_length, dot_end, dot_gate,
    oneshot_shaft, oneshot_head, oneshot_bar,
    loop_body, loop_head,
    node_count
};
static_assert(node_count == Frame::node_count, "Node order matches definition.json");
// Text slot i fades with knob i (loop, attack, gate, length).
enum Label : u32 { loop_label = 0, attack_label, gate_label, length_label, sync_lit, sync_grey };
enum Shade : u32 { active = 0, inactive = 1 };

// Pixels; geometry is Q10 (unit). At 00 attack's rise and length's fall are
// upright, as on stock drumline's page; turned up, each leans out by up to `lean`.
// The top is two lines, each within a path's reach (2 x 64 pixels either side).
const i32 base_y = 206, top_y = 31;
const i32 start_x = 106, end_x = 400, lean = 130;
const i32 label_y = 196, label_gap = 12;
// Gate's label sits gate_label_drop pixels below its dot, and follows it down the
// fall only until it is level with attack's and length's labels (their baseline);
// from there the label stays put while the dot goes on down.
const i32 gate_label_drop = 7, gate_label_lowest = label_y;
// About 9 pixels a letter at 20 px UniversNextPro-Light, to right-align length's label.
const i32 letter = 9;
// The borrowed glyphs keep the stock artwork's coordinates less 64 in x (their
// borrow origin, so their nodes stay right of node_left); drawn at 1.5x, their node
// puts the one-shot glyph's top-left corner (2.664, 2.5: its shaft's and bar's
// ends) and the loop's (3.1, 2.4) here. The one-shot glyph sits as far from the
// top of the screen as from its left; the loop glyph below shares its left.
const i32 glyph_scale = unit * 3 / 2;
const i32 glyph_x = 14, oneshot_y = 11, loop_y = 37;
// "sync", 16 px UniversNextPro-Light (33.33 pixels wide by the font's advances),
// centred under the loop glyph (its outline spans 3.34..29.93 in x, so its centre
// is 16.635 in, at 1.5x) with its baseline here.
const i32 sync_half_width = unit * 3333 / 200, sync_y = 75;
// A control's share of span, in Q10 pixels: 32-bit only.
inline i32 along(i32 word, i32 span) { return (word < 0 ? 0 : word >> 16) * span / 32; }
inline i32 lerp(i32 from, i32 to, i32 t10) { return from + (to - from) / 4 * t10 / 256; }

inline void display_reset(DisplayState& state) { state = DisplayState(); }

// A line from a to b (Q10 pixels), as stock draws one: an open two-point path,
// stroked only. Its node sits at the midpoint at scale 2, so the path's points
// (within 64 units of it) reach 128 pixels either side.
inline void line(Frame& frame, u32 node, Point a, Point b, u32 key) {
    place(frame, node, (a.x + b.x) / 2, (a.y + b.y) / 2, 2 * unit, 0, Paint::keep);
    const i32 dx = (b.x - a.x) / 4, dy = (b.y - a.y) / 4;
    auto& path = frame.paths[node];
    path.key = key;
    path.points[0] = {-dx, -dy};
    path.points[1] = {dx, dy};
}

inline void display(DisplayState& state, const opxy::SynthScreenInput& input, Frame& frame) {
    const i32 word[] = {input.position(0), input.position(1), input.position(2), input.position(3)};  // M2's knobs: loop, attack, gate, length
    if (!state.ready || word[1] != state.last[1] || word[3] != state.last[3]) {
        state.last[1] = word[1];
        state.last[3] = word[3];
        if (++state.key == 0) state.key = 1;
        state.ready = 1;
    }

    // The corners: attack leans the rise right, length leans the fall left.
    const i32 ax = start_x * unit + along(word[1], lean), lx = end_x * unit - along(word[3], lean);
    const Point start = {start_x * unit, base_y * unit}, peak = {ax, top_y * unit},
                middle = {(ax + lx) / 2, top_y * unit}, stop = {lx, top_y * unit}, end = {end_x * unit, base_y * unit};
    line(frame, rise, start, peak, state.key);
    line(frame, top_left, peak, middle, state.key);
    line(frame, top_right, middle, stop, state.key);
    line(frame, fall, stop, end, state.key);
    place(frame, attack_mark, ax, 0, unit, 0, Paint::keep);
    place(frame, length_mark, lx, 0, unit, 0, Paint::keep);
    place(frame, dot_start, start.x, start.y, unit, 0, Paint::keep);
    place(frame, dot_attack, peak.x, peak.y, unit, 0, Paint::keep);
    place(frame, dot_length, stop.x, stop.y, unit, 0, Paint::keep);
    place(frame, dot_end, end.x, end.y, unit, 0, Paint::keep);
    // Gate's dot: at the fall's foot for 0, rising toward its top as gate grows.
    const i32 t10 = 1023 - ((word[2] < 0 ? 0 : word[2]) >> 21);
    const Point gate = {lerp(stop.x, end.x, t10), lerp(stop.y, end.y, t10)};
    place(frame, dot_gate, gate.x, gate.y, unit, 0, Paint::keep);

    // The mode: one-shot on top, loop below; the one not playing is grey. The synced
    // loop lights the loop glyph and "sync" under it.
    const bool looping = opxy::stock_drumline::looping(word[0]), synced = opxy::stock_drumline::tempoSynced(word[0]);
    const i32 gx = glyph_x * unit - glyph_scale * 2664 / 1000, oy = oneshot_y * unit - glyph_scale * 25 / 10,
              ly = loop_y * unit - glyph_scale * 24 / 10;
    const i32 lgx = glyph_x * unit - glyph_scale * 31 / 10;
    for (u32 n = oneshot_shaft; n <= oneshot_bar; ++n)
        place(frame, n, gx, oy, glyph_scale, looping ? inactive : active, Paint::fill_and_stroke);
    for (u32 n = loop_body; n <= loop_head; ++n)
        place(frame, n, lgx, ly, glyph_scale, looping ? active : inactive, Paint::fill_and_stroke);
    const i32 sx = lgx + glyph_scale * 16635 / 1000 - sync_half_width;
    text(frame, synced ? sync_lit : sync_grey, sx, sync_y * unit, unit, "sync");
    text(frame, synced ? sync_grey : sync_lit, hidden_x * unit, hidden_y * unit, unit, "sync");

    // Labels, which the SDK fades with their knobs: attack right of its marker,
    // length left of its own, gate beside its dot but never down among them.
    text(frame, loop_label, hidden_x * unit, hidden_y * unit, unit, "");
    text(frame, attack_label, (ax / unit + label_gap) * unit, label_y * unit, unit, "attack");
    text(frame, length_label, (lx / unit - label_gap - 6 * letter) * unit, label_y * unit, unit, "length");
    // Past the level, the label holds where the dot was as it got there: the fall's
    // point at that height (pixels in the ratio, so the product stays in 32 bits).
    Point at = {gate.x, gate.y + gate_label_drop * unit};
    if (at.y > gate_label_lowest * unit) {
        const i32 park = gate_label_lowest - gate_label_drop;
        at = {stop.x + (end.x - stop.x) * (park - top_y) / (base_y - top_y), gate_label_lowest * unit};
    }
    text(frame, gate_label, at.x + 16 * unit, at.y, unit, "gate");
    for (u32 i = 0; i < 4; ++i) header(frame, i, "");
}
}}
