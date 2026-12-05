// Retained drawing renderer: applies the machine's validated draw::Frame to its
// artwork's path outlines, node transforms and paint, text slots and header
// values. Include after the generated display_binding.hpp, which names the
// frame shape.
#pragma once
#include "retained_drawing.hpp"
#include "screen_header.hpp"
#include "note_activity.hpp"

extern "C" opxy::u32 sdk_screen_activation(opxy::u32, opxy::u32) __asm__("sdk_screen_activation");
// Refreshes opxy_sample_overview for a sample engine's own screen (sample_overview.cpp).
extern "C" void sdk_sample_overview_update(opxy::u32) __asm__("sdk_sample_overview_update");
// A page whose loaded artwork is a stock asset (registration_stock.cpp.in).
extern "C" const void* sdk_screen_with_asset(const char*) __asm__("sdk_screen_with_asset");
// A track's word as the GUI holds it, 8..11 a synth's envelope page, and stock's
// activity level for a knob (synth_controls.cpp).
extern "C" opxy::i32 sdk_track_word(opxy::u32, opxy::u32) __asm__("sdk_track_word");
extern "C" opxy::u32 sdk_knob_fade(opxy::u32) __asm__("sdk_knob_fade");

namespace opxy { namespace screen { namespace {
// A node of an M2 page that borrows the outline of stock asset `from`'s element
// `id` (resources.envelopeDisplay.borrow), moved so the element's point (x, y), Q10,
// is the node's origin.
struct Borrow { u32 node; const char* from; const char* id; i32 x, y; };
// Which borrowed outlines are in place, by entry; cleared when the artwork binds.
u32 borrowed;
// An M2 page's text slots 0..3 fade with knobs 0..3 as stock's pages fade their
// titles (Drumline's 8d532828): stock's activity level for the knob (8d5210d8,
// 0..1024: up while it turns, falling after) scales the text's colour, whose own
// bytes (leaf +0x68..+0x6b) are kept here at bind, and the fourth byte goes to
// 0xff as the colour goes to black.
const u32 kTextColour = 0x68, kFadeFull = 1024;
unsigned char text_colour[page_controls][4];
inline void fade_texts(Leaf* const* texts, u32 count) {
    for (u32 i = 0; i < count && i < page_controls; ++i) {
        unsigned char* colour = reinterpret_cast<unsigned char*>(texts[i]);
        if (!colour) continue;
        u32 level = sdk_knob_fade(i);
        if (level > kFadeFull) level = kFadeFull;
        // Faded out, the text leaves the screen rather than drawing black over the
        // lines; the frame puts it back in place before the next fade.
        if (!level) {
            const u32 at[6] = {0, 1, 3, 4, 6, 7};
            const i32 away[6] = {draw::unit, 0, 0, draw::unit, draw::hidden_x * draw::unit, draw::hidden_y * draw::unit};
            set_words(texts[i], at, away);
            continue;
        }
        const unsigned char* base = text_colour[i];
        colour[kTextColour] = static_cast<unsigned char>(base[0] * level >> 10);
        colour[kTextColour + 1] = static_cast<unsigned char>(base[1] * level >> 10);
        colour[kTextColour + 2] = static_cast<unsigned char>(base[2] * level >> 10);
        colour[kTextColour + 3] = static_cast<unsigned char>((0xff * (kFadeFull - level) + base[3] * level) >> 10);
    }
}
// One typed GUI state, input and frame; never accessed by audio callbacks.
binding::DisplayState display_state;
u32 display_activation;
draw::Input display_input;
binding::Frame display_frame;

// A drum kit's display is struck only by its selected pad's notes. Audio and
// GUI are separate roles, so this reads only GUI state: when stock's note
// counter moves, the pitches that started since the last frame (newly held,
// or released since) are mapped to their pads. A start no pitch accounts for
// strikes as before, so the screen never misses a hit it cannot place.
struct PadNotes { u32 track, valid, notes, serial; u8 held[128], released[128], now[128], now_released[128]; };
PadNotes pad_notes;
// A looping drumline voice restarts its hit without a note start, posting each
// re-hit instead (screen.hpp loop_hit); a re-hit on this track strikes as a note
// does, as stock Drumline's page re-triggers on it (8d530794).
struct LoopHits { u32 valid, last, count; };
LoopHits loop_hits;
u32 loop_rehits(u32 track) {
    const u32 hit = loop_hit();
    if (loop_hits.valid && hit != loop_hits.last && (hit >> 8 & 0xff) == track) ++loop_hits.count;
    loop_hits.last = hit;
    loop_hits.valid = 1;
    return loop_hits.count;
}
// Holding a step shows its locks in place of the track's values. When a step comes
// to be held (or another one is), each position whose shown value changed counts
// one turn, so a display shows what it shows while that encoder turns (a locked
// model's name, say). Only that moment counts: playback or an LFO under the
// hold moves nothing.
struct HeldTurns { u32 valid, track; i32 step, values[page_controls]; u8 turns[page_controls]; };
HeldTurns held_turns;
void count_held_turns(const Controls& controls) {
    HeldTurns& h = held_turns;
    const i32 step = held_step();
    if (h.valid && h.track == controls.track && step != h.step && step != -1)
        for (u32 i = 0; i < page_controls; ++i)
            if (controls.values[i] != h.values[i]) ++h.turns[i];
    for (u32 i = 0; i < page_controls; ++i) h.values[i] = controls.values[i];
    h.step = step;
    h.track = controls.track;
    h.valid = 1;
}
u32 display_note_serial(const Controls& controls) {
    if (controls.track >= 8) return 0;
    const u32 notes = note_serial(controls.track) + loop_rehits(controls.track);
    if (!controls.pad) {
        pad_notes.valid = 0;
        return notes;
    }
    PadNotes& s = pad_notes;
    sdk_note_pitches(controls.track, s.now, s.now_released);
    if (s.valid && s.track == controls.track && notes != s.notes) {
        bool placed = false, struck = false;
        for (u32 p = 0; p < 128 && !struck; ++p) {
            const bool released = s.now_released[p] != s.released[p];
            if (!(s.now[p] && !s.held[p]) && !(released && (s.now[p] || !s.held[p]))) continue;
            placed = true;
            struck = sdk_drum_pad(controls.track, p) == controls.pad;
        }
        if (struck || !placed) ++s.serial;
    }
    for (u32 p = 0; p < 128; ++p) {
        s.held[p] = s.now[p];
        s.released[p] = s.now_released[p];
    }
    s.track = controls.track;
    s.notes = notes;
    s.valid = 1;
    return s.serial;
}

// Machine: ids[] names the artwork's nodes (the first are the mutable paths),
// then its text slots, then its palette entries.
template <class Machine> struct Drawing {
    typedef binding::Frame Frame;
    enum { path_count = Frame::path_count, point_count = Frame::point_count, node_count = Frame::node_count,
           text_count = Frame::text_count, palette_count = Frame::palette_count };
    static_assert(sizeof(Machine::ids) / sizeof(Machine::ids[0]) == node_count + text_count + palette_count,
                  "Drawing artwork IDs");
    static_assert(Machine::borrow_count <= 32, "Borrowed outlines");
    using Renderer = RetainedDrawing<Frame>;
    using Object = typename Renderer::Object;
    static void init(Object* o) {
        clear(o);
        display_activation=0;
        binding::display_reset(&display_state,&display_frame);
        if(!o->base.svg)return;
        bind_controls(&o->base);
        Renderer::bind(o,Machine::ids,Machine::stock_artwork);
        borrowed = 0;
        if (Machine::envelope)
            for (u32 i = 0; i < text_count && i < page_controls; ++i)
                for (u32 b = 0; b < 4; ++b)
                    text_colour[i][b] = o->texts[i] ? reinterpret_cast<const unsigned char*>(o->texts[i])[kTextColour + b] : 0;
    }

    // Each borrowed outline once its stock asset is loaded; until then the node
    // keeps its authored outline.
    static void borrow(Object* o) {
        for (u32 i = 0; i < Machine::borrow_count; ++i) {
            if (borrowed >> i & 1) continue;
            const Borrow& b = Machine::borrow[i];
            const void* page = sdk_screen_with_asset(b.from);
            void* donor = page ? Renderer::element(static_cast<Base*>(const_cast<void*>(page)), b.id) : 0;
            if (donor && Renderer::borrow(o, b.node, donor, b.x, b.y)) borrowed |= 1u << i;
        }
    }

    static void animate(Object* o, const Controls& controls) {
        if (!controls.valid) return;
        const u32 activation = sdk_screen_activation(o->base.page, controls.track);
        if (activation && activation != display_activation) {
            binding::display_reset(&display_state, &display_frame);
            // A reset may reuse earlier nonzero geometry keys with new points.
            for (u32 p = 0; p < path_count; ++p) o->keys[p] = 0;
            display_activation = activation;
        }
        count_held_turns(controls);
        for (u32 i = 0; i < page_controls; ++i) {
            display_input.parameters[i] = controls.values[i];
            display_input.shown[i] = controls.shown[i];
            display_input.turns[i] = static_cast<u8>(controls.turns[i] + held_turns.turns[i]);
        }
        for (u32 i = 0; i < parameter_slots; ++i) display_input.slots[i] = controls.slots[i];
        // An M2 page: its four controls are the track's words 8..11, which stock's
        // M2 encoders edit, as stock shows them (locks and LFOs included); it has no
        // alternates and counts no engine turns.
        if (Machine::envelope)
            for (u32 i = 0; i < page_controls; ++i) {
                display_input.parameters[i] = sdk_track_word(controls.track, 8 + i);
                display_input.shown[i] = static_cast<u8>(i);
                display_input.turns[i] = 0;
            }
        display_input.model = controls.model;
        display_input.shift = controls.choosing ? 1 : controls.shift;
        for (u32 i = 0; i < 4; ++i) display_input.choices[i] = controls.choices[i];
        display_input.elapsed = o->delta;
        display_input.track = controls.track;
        display_input.note_serial = display_note_serial(controls);
        sdk_display_note_activity(controls.track, &display_input);
        // A sample engine's own screen reads its sample (opxy_sample_overview).
        if (Machine::sample) sdk_sample_overview_update(controls.track);
        display_input.reduced_motion = 0;
        binding::display_render(&display_state, &display_input, &display_frame);
        if (!binding::display_valid(&display_frame)) return;
        Renderer::apply(o,display_frame);
        if (Machine::envelope) fade_texts(o->texts, text_count);
        // Keep the drum Shift page blank; other screens share header overrides.
        if (!controls.choosing) apply_header(&o->base, display_frame);
        // An M2 page shows no numbers: stock's shell writes the four controls' titles
        // and values into the template's header each frame, so they are blanked after.
        if (Machine::envelope)
            for (u32 i = 0; i < page_controls; ++i) {
                set_text(o->base.titles[i], "");
                set_text(o->base.values[i], "");
            }
    }

    // Incoming elapsed time is the dispatcher's, in Q10 seconds.
    static void frame(Object* o, i32 elapsed) {
        o->delta = elapsed;
        Controls controls;
        if (!refresh_controls(&o->base, controls)) return;
        if (Machine::borrow_count && borrowed != (Machine::borrow_count == 32 ? ~0u : (1u << Machine::borrow_count) - 1))
            borrow(o);
        animate(o, controls);
        draw(&o->base);
    }
};
}}} // namespace opxy::screen::<unnamed>
