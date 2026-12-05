// Stock OS 1.2.1 instrument-track encoders for synths with alternate controls.
// Each hook replaces a CALL.A of a C function, so stock calls it with the C
// ABI. A press of an owned synth's encoder selects the position's next
// parameter; a turn edits the selected one, an enum one choice per detent; the
// track menu's scramble also randomizes the alternates. Everything else reaches stock as before.
#include "synth_controls.hpp"
#include <opxy/stock_drumline.hpp>
#include <opxy/effect.hpp>
#include "shift_row.hpp"
#include "stock.hpp"
#include "drum_machines.hpp"
#include "drum_storage.hpp"

extern "C" {
void sdk_synth_press(opxy::u32) __asm__("sdk_synth_press");
opxy::u32 sdk_synth_turn(opxy::u32, opxy::u32, opxy::u32, opxy::u32) __asm__("sdk_synth_turn");
opxy::u32 sdk_effect_turn(opxy::u32, opxy::u32, opxy::u32, opxy::u32) __asm__("sdk_effect_turn");
opxy::u32 sdk_synth_scramble(opxy::u32, opxy::u32, opxy::u32, opxy::i32) __asm__("sdk_synth_scramble");
const char* sdk_fx_title(opxy::u32, opxy::u32) __asm__("sdk_fx_title");
const char* sdk_synth_title(opxy::u32, opxy::u32) __asm__("sdk_synth_title");
}
opxy::u32 (*sdk_aux_engine)(opxy::u32) = nullptr;
bool (*sdk_aux_owns_page)(opxy::u32) = nullptr;

namespace {
using opxy::u32;
using opxy::u8;
using opxy::platform::SynthControls;
using namespace opxy::platform;

// Tracks 0..7 show the instrument track controller (GUI screen 0); its page
// word is 0 on the engine page and 1..3 on the other three pages.
const u32 kInstrumentController = 0x8400dff8;  // its vtable
const u32 kInstrumentPage = 0x080238bc;
// The auxiliary-track controller, which shows a send track's FX page: its
// vtable, laid out as the instrument controller's (its turn handler at entry 6).
const u32 kAuxController = 0x0803fb6c;
const u32 kAuxTab = 0x0801eae4;  // the aux page shown: M1..M4 as 0..3
const u32 kSendTracks = 14;  // send tracks 14 and 15
const u32 kAllTracks = 16;
u32 aux_engine(u32 track) { return sdk_aux_engine ? sdk_aux_engine(track) : 0; }
// The controller on top of the GUI stack, which receives key events.
u32 top_controller_vtable() { return *stock<const u32*()>(0x8c0944b0)(); }

const SynthControls* owned(u32 engine, bool effect = false) {
    for (u32 i = 0; i < sdk_synth_control_count; ++i) {
        const SynthControls& m = sdk_synth_controls[i];
        if (m.engine() == engine && m.effect == effect) return m.ready() == 1 ? &m : nullptr;
    }
    return nullptr;
}

// The slot each position shows, per track, while the track keeps an owned
// engine: an instrument track's, or the machine holding an aux track. Engine 0
// is never a synth, so zeroed state starts on slots 0..3.
struct Track { u32 engine; u8 slots[opxy::page_controls]; u8 turns[opxy::page_controls]; };
Track tracks[kAllTracks];
// The same for the effects on the two send tracks, and whether an owned effect
// newly on a send still has its controls 5..8 to store (sdk_send_refresh).
Track sends[2];
bool unstored[2];

Track* state(u32 track, u32 engine) {
    if (track >= kAllTracks) return nullptr;
    Track& t = tracks[track];
    if (t.engine != engine) {
        t.engine = engine;
        for (u32 i = 0; i < opxy::page_controls; ++i) {
            t.slots[i] = static_cast<u8>(i);
            t.turns[i] = 0;
        }
    }
    return &t;
}

// Whether the track's drum kit, if it is one, names a slot in 4..7 for the
// selected key's model. Any other machine has its second row.
bool second_row(u32 engine, u32 track) {
    const DrumMachine* drum = sdk_drum_machine(engine);
    u8 model, values[kDrumControlCount];
    if (!drum || !sdk_drum_values(track, &model, values)) return true;
    for (u32 slot = opxy::page_controls; slot < 2 * opxy::page_controls; ++slot)
        if (drum->used(model, slot)) return true;
    return false;
}

// The owned machine on the track and its state, or null. Any other engine
// clears the track's selection.
const SynthControls* machine(u32 track, Track*& t) {
    if (track >= kAllTracks) return nullptr;
    const u32 engine = track < kTracks ? track_engine(track) : aux_engine(track);
    if (track >= kTracks && !engine) return nullptr;
    const SynthControls* m = owned(engine);
    t = state(track, m ? engine : 0);
    // A drum key whose model names nothing in slots 4..7 has one row: its
    // encoders stay on (or return to) slots 0..3.
    if (m && t->slots[0] >= opxy::page_controls && !second_row(engine, track))
        for (u32 i = 0; i < opxy::page_controls; ++i) t->slots[i] = static_cast<u8>(i);
    return m;
}

// The owned synth on instrument track 0..7, or null.
const SynthControls* synth(u32 track) { return track < kTracks ? owned(track_engine(track)) : nullptr; }

// The owned synth on instrument track 0..7 or holding an aux track, or the
// owned effect on send track 14 or 15: the machines whose parameters stock
// edits by slot.
const SynthControls* editor(u32 track) {
    if (track < kTracks) return synth(track);
    if (const u32 engine = aux_engine(track)) return owned(engine);
    return track == 14 || track == 15 ? owned(track_engine(track), true) : nullptr;
}

// The owned effect on a send track and its selection, or null. Any other
// effect clears the selection.
const SynthControls* send_effect(u32 track, Track*& t) {
    if (track != kSendTracks && track != kSendTracks + 1) return nullptr;
    const u32 effect = track_engine(track);
    const SynthControls* m = owned(effect, true);
    t = &sends[track - kSendTracks];
    if (t->engine != (m ? effect : 0)) {
        t->engine = m ? effect : 0;
        for (u32 i = 0; i < opxy::page_controls; ++i) t->slots[i] = static_cast<u8>(i);
        unstored[track - kSendTracks] = m != nullptr;
    }
    return m;
}

// A send track's current value of a control: stock's editor reads and writes
// these (0x8d5ad5bc), all eight words of every track. GUI only: the track
// object's getter follows the GUI's pattern state.
opxy::i32 current_value(u32 track, u32 slot) {
    return *reinterpret_cast<const volatile opxy::i32*>(stock<u32(u32)>(0x8d587708)(track) + 0x3864 + slot * 4);
}
// The GUI's project, as the send page's controller passes it to stock's editor
// (8c08fad6), and a track's stored word in it: what a project saves.
const u32 kProject = 0x86bd027c;
opxy::i32 stored_value(u32 track, u32 slot) {
    return *reinterpret_cast<const volatile opxy::i32*>(kProject + 0x4080 + track * 0xe8 + slot * 4);
}

// A toggle's values: its two-choice enum's centres, as a stepped edit stores them.
const opxy::i32 kToggleOff = 0x20000000, kToggleOn = 0x60000000;
bool toggle_on(opxy::i32 value) { return value >= 0x40000000; }

// A press on a position: its next slot, or a toggle's flip. A toggle is written
// only here, never through stock's editor, so a step can't lock it: the stored
// word a project saves, then stock's set, which publishes it to the voices.
void press_position(const SynthControls* m, Track* t, u32 track, u32 position) {
    const u32 next = m->next[t->slots[position]];
    if (next >= opxy::parameter_slots) return;
    if (!(m->toggles >> next & 1)) {
        t->slots[position] = static_cast<u8>(next);
        return;
    }
    const u32 current = stock<u32(u32)>(0x8d587708)(track) + 0x3864 + next * 4;
    const opxy::i32 value = toggle_on(*reinterpret_cast<const volatile opxy::i32*>(current)) ? kToggleOff : kToggleOn;
    *reinterpret_cast<volatile opxy::i32*>(current) = value;
    set_parameter(kProject, track, next, value);
}

// A press step: the position's enum moves press_steps choices on through stock's
// editor (8d5ad5bc), so a held step locks it as a turn would. For a stepped
// parameter stock's encoder step (8d5ad2e8) moves event[1] detents at speed 0
// (event[2]), one choice each, clamped to the first and last; event[0] is the
// continuous step, carried too in case a caller checks it. When the press leaves
// its group of choices where it was (the editor stopped at the last), it wraps
// to the first choice. The value is read as the page shows it (8d5ac9dc: a held
// step's lock, else live or base) and as the editor stores it.
void press_step(const SynthControls* m, u32 track, u32 slot) {
    const u32 count = m->steps[slot], step = m->press_steps[slot];
    if (count < 2 || !step) return;
    const auto edit = stock<u32(u32, u32, u32, const opxy::i32*)>(0x8d5ad5bc);
    const auto shown = stock<opxy::i32(u32, u32, u32, u32)>(0x8d5ac9dc);
    const opxy::i32 forward[3] = {static_cast<opxy::i32>(step), static_cast<opxy::i32>(step), 0},
                    back[3] = {-static_cast<opxy::i32>(count), -static_cast<opxy::i32>(count), 0};
    const u32 page = control_choice(shown(kProject, track, slot, 1), count) / step,
              stored = control_choice(current_value(track, slot), count) / step;
    edit(kProject, track, slot, forward);
    if (control_choice(shown(kProject, track, slot, 1), count) / step != page ||
        control_choice(current_value(track, slot), count) / step != stored)
        return;
    edit(kProject, track, slot, back);
}
}

void sdk_synth_shown(u32 track, u8* slots) {
    Track* t;
    const SynthControls* m = machine(track, t);
    for (u32 i = 0; i < opxy::page_controls; ++i) slots[i] = m ? t->slots[i] : static_cast<u8>(i);
}

void sdk_synth_turns(u32 track, u8* turns) {
    Track* t;
    const SynthControls* m = machine(track, t);
    for (u32 i = 0; i < opxy::page_controls; ++i) turns[i] = m ? t->turns[i] : 0;
}

// Reads only the selection the screen shell refreshed for this frame.
u32 sdk_synth_title_slot(u32 engine, u32 index) {
    const u32 track = byte(kSelectedTrack);
    if (track >= kAllTracks || index >= opxy::page_controls || !engine || tracks[track].engine != engine) return index;
    const u32 slot = tracks[track].slots[index];
    // A toggle that is on titles its position.
    if (const SynthControls* m = owned(engine)) {
        const u32 next = m->next[slot];
        if (next < opxy::parameter_slots && (m->toggles >> next & 1) && toggle_on(current_value(track, next))) return next;
    }
    return slot;
}

// 8d5466f6: only the engine screen's four titles follow alternate selection.
// The record callback itself keeps real slot names for modulation destinations.
// Stock asks for the selected track's engine, which on an aux track a machine
// holds is the machine's.
const char* sdk_synth_title(u32 engine, u32 index) {
    if (const u32 held = aux_engine(byte(kSelectedTrack))) engine = held;
    return stock<const char*(u32, u32)>(0x8d506c4c)(engine, sdk_synth_title_slot(engine, index));
}

// 8c0b5b72: the GUI's key dispatcher records the click of encoder 0..3 (key
// codes 10..13, released without a turn and without shift) before passing it
// to the top controller; the instrument controller's engine page ignores it
// for every engine with alternates. On that page of an owned synth the click
// also selects the position's next parameter, or every position's on a paged synth.
void sdk_synth_press(u32 encoder) {
    stock<void(u32)>(0x8d51f1fc)(encoder);
    Track* t;
    const SynthControls* m;
    if (encoder >= opxy::page_controls) return;
    const u32 controller = top_controller_vtable();
    if (controller == kInstrumentController && word(kInstrumentPage) == 0 && (m = machine(byte(kSelectedTrack), t))) {
        // A press step moves its own position's enum (it has no alternates).
        const u32 own = t->slots[encoder];
        if (own < opxy::parameter_slots && m->press_steps[own]) {
            press_step(m, byte(kSelectedTrack), own);
            // Counted as a turn of the position, so a display shows what it shows
            // while that encoder turns (the new choice's name, say).
            ++t->turns[encoder];
            return;
        }
        // A paged synth's or a drum kit's press moves the whole row; a slot the
        // selected key's model leaves unnamed shows blank. A key whose model has
        // no second row stays on its first.
        if (!second_row(m->engine(), byte(kSelectedTrack))) return;
        for (u32 i = 0; i < opxy::page_controls; ++i) {
            if (i != encoder && !m->page) continue;
            press_position(m, t, byte(kSelectedTrack), i);
        }
    } else if (controller == kAuxController && sdk_aux_owns_page && sdk_aux_owns_page(byte(kSelectedTrack)) &&
               (m = machine(byte(kSelectedTrack), t))) {
        // The page of a machine holding an aux track, as on an instrument track.
        for (u32 i = 0; i < opxy::page_controls; ++i) {
            if (i != encoder && !m->page) continue;
            press_position(m, t, byte(kSelectedTrack), i);
        }
    } else if (controller == kAuxController && (m = send_effect(selected_track(), t))) {
        // An owned effect's send page: the click selects the position's next
        // parameter, or every position's on a paged effect.
        for (u32 i = 0; i < opxy::page_controls; ++i) {
            if (i != encoder && !m->page) continue;
            const u32 next = m->next[t->slots[i]];
            if (next < opxy::parameter_slots) t->slots[i] = static_cast<u8>(next);
        }
    }
}

// 8d5ad306: stock's encoder step 8d5ad2e8, which plain and lock edits share,
// asks 8c0b2468(track, index, &scale) for a parameter's step count, or -1 when
// it is continuous. It then moves scale * count buckets, one per detent (two
// when turned fast), and stores the bucket's centre. An owned machine's enum
// slot answers its choice count with scale 1: one choice per detent; so does a
// stock-voice synth's M2 loop word (8).
u32 sdk_param_steps(u32 track, u32 index, u32* scale) {
    // A stock-voice synth's M2 loop word: its three choices, one per detent.
    if (index == 8) {
        const SynthControls* d = editor(track);
        if (d && d->stock_drumline) {
            *scale = 1;
            return opxy::drumline::loop_choices;
        }
    }
    const SynthControls* m = index < opxy::parameter_slots ? editor(track) : nullptr;
    if (m && m->steps[index]) {
        *scale = 1;
        return m->steps[index];
    }
    // Stock's step table covers a send's four shown positions only, so a turn
    // would not move an owned effect's continuous slots 4..7: answer
    // "continuous" (-1) with scale left at its preset (tested on hardware).
    if (m && index >= opxy::page_controls && (track == kSendTracks || track == kSendTracks + 1))
        return 0xffffffffu;
    return stock<u32(u32, u32, u32*)>(0x8c0b2468)(track, index, scale);
}

// 8c0b15aa: the instrument controller's encoder turn edits parameter `index`
// of the selected track through stock, which owns stepping, parameter locks
// and publication. Indices 0..3 come only from the engine page's unshifted
// encoders, so an owned synth's position edits the parameter it shows.
// A stock-voice synth's M2 loop word (8) has three choices (one-shot, loop,
// sync; sdk_param_steps). It moves one choice per kLoopDetents detents the same
// way, counted per track; turns past either end do nothing. The move is one
// detent through stock's editor, so a held step locks it as any edit would.
namespace {
const u32 kLoopWord = 8, kGateWord = 10;
// Gate's continuous step a detent, as a fraction of stock's: 3/2.
const opxy::i32 kGateTurnMultiplier = 3, kGateTurnDivisor = 2;
// The M2 page's toggle word: 0 while a stock-voice synth shows its own M2 page
// (stock_drumline.cpp), set while an encoder click shows stock's envelope pages.
const u32 kM2Toggle = 0x8400dfe0;
// Knob 1 steps through one-shot, loop and tempo loop, ten detents a step, so a
// mode doesn't change at a nudge; detents past either end are spent.
const int kLoopDetents = 10;
signed char loop_detents[opxy::platform::kTracks];
u32 loop_turn(u32 project, u32 track, u32 event) {
    const opxy::i32* source = reinterpret_cast<const opxy::i32*>(event);
    // The choice as the page shows it: a held step's lock, else the track's.
    const opxy::i32 shown = stock<opxy::i32(u32, u32, u32, u32)>(0x8d5ac9dc)(kProject, track, kLoopWord, 1);
    const int setting = opxy::drumline::tempo_synced(shown) ? 2 : opxy::drumline::looping(shown) ? 1 : 0;
    int count = loop_detents[track] + (source[0] > 0 ? 1 : source[0] < 0 ? -1 : 0);
    if ((setting == 2 && count > 0) || (setting == 0 && count < 0)) count = 0;
    opxy::i32 step = 0;
    if (count >= kLoopDetents || count <= -kLoopDetents) {
        step = count > 0 ? 1 : -1;
        count = 0;
    }
    loop_detents[track] = static_cast<signed char>(count);
    // Every detent goes to stock's editor, those that move no choice as a turn of
    // none: with a step held, the editor (8d5ad42c) writes the step's lock
    // (8d586f40) on every call, so a nudge locks the step at its shown choice, as a
    // wavetable synth's knob 1 does.
    const opxy::i32 turn[3] = {step, step, 0};
    return stock<u32(u32, u32, u32, const opxy::i32*)>(0x8d5ad5bc)(project, track, kLoopWord, turn);
}
}

u32 sdk_synth_turn(u32 project, u32 track, u32 index, u32 event) {
    Track* t;
    if (event && (index == kLoopWord || index == kGateWord) && track < opxy::platform::kTracks &&
        word(kInstrumentPage) == 1 && !*reinterpret_cast<const volatile u32*>(kM2Toggle)) {
        const SynthControls* owner = machine(track, t);
        if (owner && owner->stock_drumline) {
            if (index == kLoopWord) return loop_turn(project, track, event);
            // Gate turns the other way: clockwise lowers it, moving its dot down the
            // fall toward a longer ring, and moves half as far again a detent
            // (kGateTurnMultiplier / kGateTurnDivisor), so its range takes two thirds
            // of the detents. Only the knob's travel changes: the word, locks and LFOs
            // keep its full range.
            // Stock's add after it saturates and clamps at 0, so a fast turn can't wrap.
            // Stock's editor makes the edit, locks included.
            const opxy::i32* source = reinterpret_cast<const opxy::i32*>(event);
            const opxy::i32 reversed[3] = {-(source[0] / kGateTurnDivisor * kGateTurnMultiplier), source[1], source[2]};
            return stock<u32(u32, u32, u32, const opxy::i32*)>(0x8d5ad5bc)(project, track, index, reversed);
        }
    }
    // The instrument controller maps Shift's engine-page row to slots 4..7.
    // Reinterpret it as fine editing of the same visible position, including
    // an alternate selected by a click. Other pages keep stock routing.
    const bool fine_turn = index >= 4 && index < 8 && word(kInstrumentPage) == 0 && shift_held();
    const u32 original_index = index;
    if (fine_turn) index -= 4;
    const SynthControls* m = index < opxy::page_controls ? machine(track, t) : nullptr;
    if (m) {
        if (event) ++t->turns[index];
        index = t->slots[index];
        // An absent slot (an empty placeholder) turns nothing: stock gets a turn of no detents.
        if (event && index < opxy::parameter_slots && (m->absent & (1u << index))) {
            const opxy::i32 still[3] = {0, 0, 0};
            return stock<u32(u32, u32, u32, const opxy::i32*)>(0x8d5ad5bc)(project, track, index, still);
        }
        if (event && (m->continuous & (1u << index)) && fine_turn) {
            // Stock consumes all three words synchronously; keep detents and
            // acceleration intact for its parameter-lock/quantized paths.
            const opxy::i32* source = reinterpret_cast<const opxy::i32*>(event);
            const opxy::i32 fine[3] = {source[0] / 10, source[1], source[2]};
            return stock<u32(u32, u32, u32, const opxy::i32*)>(0x8d5ad5bc)(project, track, index, fine);
        }
    } else index = original_index;
    return stock<u32(u32, u32, u32, u32)>(0x8d5ad5bc)(project, track, index, event);
}

// 8c08fade: auxiliary-track page, including send FX tracks 14/15. Its controller
// folds Shift into the same 0..3 positions before this call, unlike instruments.
// Ownership is checked against the FX registry, not the synth registry, except
// for a machine holding an aux track, whose page (tab 0) edits it as a synth.
u32 sdk_effect_turn(u32 project, u32 track, u32 index, u32 event) {
    Track* t;
    const SynthControls* m = nullptr;
    if (index < opxy::page_controls) m = aux_engine(track) ? machine(track, t) : send_effect(track, t);
    // With Shift, an effect's shift row: one choice per detent, packed into
    // the send track's shift-row word through stock's set.
    if (m && m->shift && shift_held()) {
        if (index >= m->shift || !event) return 1;
        const opxy::i32 delta = reinterpret_cast<const opxy::i32*>(event)[0];
        u32 fields[shift_row::kControls];
        shift_row::decode(current_value(track, shift_row::kWord), m->shift_choices, m->shift, fields);
        if (delta > 0 && fields[index] + 1 < m->shift_choices[index]) ++fields[index];
        if (delta < 0 && fields[index] > 0) --fields[index];
        stock<void(u32, u32, u32, opxy::i32)>(0x8d5acf28)(project, track, shift_row::kWord,
                                                          shift_row::encode(fields, m->shift_choices, m->shift));
        return 1;
    }
    if (m) index = t->slots[index];  // the position's shown parameter
    // On an aux track, as on tracks 1-8, an absent slot turns nothing.
    if (m && event && aux_engine(track) && index < opxy::parameter_slots && (m->absent & (1u << index))) {
        const opxy::i32 still[3] = {0, 0, 0};
        return stock<u32(u32, u32, u32, const opxy::i32*)>(0x8d5ad5bc)(project, track, index, still);
    }
    if (m && event && (m->continuous & (1u << index)) && shift_held()) {
        const opxy::i32* source = reinterpret_cast<const opxy::i32*>(event);
        const opxy::i32 fine[3] = {source[0] / 10, source[1], source[2]};
        return stock<u32(u32, u32, u32, const opxy::i32*)>(0x8d5ad5bc)(project, track, index, fine);
    }
    return stock<u32(u32, u32, u32, u32)>(0x8d5ad5bc)(project, track, index, event);
}

// 8d53b636: the send page sets each position's value text (stock's "%02i" of
// the word) with 0x8d6011f0(widget, text). An owned effect on a send track may
// name the value instead; the text is copied before this returns.
// The page then draws its bars from the vector at [P5 + 4]. While any position
// shows an alternate, or Shift shows a shift row, the call for position 0 returns
// a stand-in vector of the shown words, which the hook stub puts in P5 for the
// rest of that draw, so the bars follow them too. Zero keeps stock's vector, which
// is never written.
namespace {
struct ShownVector { u32 allocator, begin, end, capacity; };
opxy::i32 shown_words[opxy::parameter_slots];
ShownVector shown_vector;
}
u32 sdk_fx_value_text(u32 widget, const char* text, u32 index, opxy::i32 value) {
    static char caption[16];
    Track* t;
    const u32 track = selected_track();
    const SynthControls* m = index < opxy::page_controls ? send_effect(track, t) : nullptr;
    // While Shift is held, the shift row's choices, in the captions and the bars.
    const bool row = m && m->shift && shift_held();
    u32 fields[shift_row::kControls];
    if (row) shift_row::decode(current_value(track, shift_row::kWord), m->shift_choices, m->shift, fields);
    u32 stand_in = 0;
    if (m && index == 0) {
        bool alternate = row;
        for (u32 i = 0; i < opxy::page_controls; ++i) {
            const opxy::i32 word = !row ? current_value(track, t->slots[i])
                                 : i < m->shift ? shift_row::midpoint(fields[i], m->shift_choices[i]) : 0;
            shown_words[i] = shown_words[i + opxy::page_controls] = word;
            alternate = alternate || t->slots[i] != i;
        }
        if (alternate) {
            shown_vector.allocator = 0;
            shown_vector.begin = static_cast<u32>(reinterpret_cast<Address>(shown_words));
            shown_vector.end = shown_vector.capacity = shown_vector.begin + sizeof(shown_words);
            stand_in = static_cast<u32>(reinterpret_cast<Address>(&shown_vector));
        }
    }
    if (row) {
        caption[0] = 0;
        if (index < m->shift)
            m->format(8 + index, shift_row::midpoint(fields[index], m->shift_choices[index]), caption);
        // The stub takes a nonzero result as the vector, so never the text call's own.
        stock<u32(u32, const char*)>(0x8d6011f0)(widget, caption);
        return stand_in;
    }
    if (m) {
        // A position showing an alternate reads its current value.
        const u32 slot = t->slots[index];
        if (slot != index) value = current_value(track, slot);
        if (m->format(slot, value, caption)) {
            text = caption;
        } else if (slot != index) {
            // Stock's caption: the word as 00..99.
            const u32 n = value < 0 ? 0 : (static_cast<u32>(value) >> 8) * 100 >> 23;
            caption[0] = static_cast<char>('0' + n / 10 % 10);
            caption[1] = static_cast<char>('0' + n % 10);
            caption[2] = 0;
            text = caption;
        }
    }
    stock<u32(u32, const char*)>(0x8d6011f0)(widget, text);
    return stand_in;
}


// 8d53b642: the send page names each position through the effect record's
// parameter-name callback (0x8d506c90). An owned effect's position names its
// shown parameter; the record itself keeps naming raw slots.
const char* sdk_fx_title(u32 effect, u32 index) {
    Track* t;
    const SynthControls* m = index < opxy::page_controls ? send_effect(selected_track(), t) : nullptr;
    if (m && m->engine() == effect && m->shift && shift_held()) return index < m->shift ? m->shift_titles[index] : "";
    if (m && m->engine() == effect) index = t->slots[index];
    return stock<const char*(u32, u32)>(0x8d506c90)(effect, index);
}

bool sdk_send_view(u32 track, SendView* view) {
    Track* t;
    const SynthControls* m = send_effect(track, t);
    if (!m) return false;
    // Stock's send page (8d53b594) draws a send's four controls from
    // 8d4d72a8(track), as a synth's page does: each word from
    // 8d5ac9dc(project, track, i, 0), as an LFO modulates it (tracks up to 7
    // read 8d4d7a38 instead). The page follows them too; the alternates, which
    // no LFO reaches, and a missing vector read stock's editor's current values.
    struct Vector { u32 owner, begin, end; };
    const Vector* live = stock<const Vector*(u32)>(0x8d4d72a8)(track);
    const bool whole = live && live->begin && !(live->begin & 3) && live->end >= live->begin + 4 * opxy::page_controls;
    for (u32 slot = 0; slot < opxy::parameter_slots; ++slot)
        view->slots[slot] = whole && slot < opxy::page_controls ? reinterpret_cast<const opxy::i32*>(live->begin)[slot]
                                                                 : current_value(track, slot);
    u32 fields[shift_row::kControls] = {};
    if (m->shift) shift_row::decode(current_value(track, shift_row::kWord), m->shift_choices, m->shift, fields);
    for (u32 i = 0; i < shift_row::kControls; ++i) view->choices[i] = static_cast<u8>(fields[i]);
    view->shift = m->shift && shift_held();
    for (u32 i = 0; i < opxy::page_controls; ++i) {
        const u32 slot = t->slots[i];
        char* text = view->texts[i];
        view->shown[i] = static_cast<u8>(slot);
        view->values[i] = view->slots[slot];
        text[0] = 0;
        if (view->shift) {
            view->titles[i] = i < m->shift ? m->shift_titles[i] : "";
            if (i < m->shift) m->format(8 + i, shift_row::midpoint(fields[i], m->shift_choices[i]), text);
            continue;
        }
        view->titles[i] = stock<const char*(u32, u32)>(0x8d506c90)(m->engine(), slot);
        if (!m->format(slot, view->values[i], text)) {
            // Stock's caption: the word as 00..99.
            const opxy::i32 value = view->values[i];
            const u32 n = value < 0 ? 0 : (static_cast<u32>(value) >> 8) * 100 >> 23;
            text[0] = static_cast<char>('0' + n / 10 % 10);
            text[1] = static_cast<char>('0' + n % 10);
            text[2] = 0;
        }
    }
    return true;
}

// 8c0b541c: the track menu's scramble (hold the track key) randomizes the
// selected track's parameters 0..3 and its other preset groups, but never 4..7,
// where an owned synth keeps its alternates; this is its last write, through
// stock's set. After it, give every alternate (a slot 4..7 that
// a press reaches, so next[s] != s) except an empty placeholder a value from
// stock's own generator (8c0b5230), as stock does for slots 0..3.
u32 sdk_synth_scramble(u32 project, u32 track, u32 index, opxy::i32 value) {
    const u32 result = set_parameter(project, track, index, value);
    const SynthControls* m = synth(track);
    if (!m) return result;
    for (u32 s = opxy::page_controls; s < opxy::parameter_slots; ++s)
        if (m->next[s] != s && !((m->absent | m->toggles) & (1u << s)))
            set_parameter(project, track, s, stock<opxy::i32(u32, u32)>(0x8c0b5230)(s, 0));
    return result;
}

bool sdk_synth_value(u32 track, u32 slot, opxy::i32 value, char* text) {
    Track* t;
    const SynthControls* m = machine(track, t);
    return m && m->format(slot, value, text);
}

// Once a frame on the GUI: when an owned effect is new on a send, its controls
// 5..8 that stock has not stored, through stock's set. Only then: a parameter
// lock may later move a current value away
// from the stored one on purpose.
void sdk_send_refresh() {
    for (u32 s = 0; s < 2; ++s) {
        Track* t;
        const u32 track = kSendTracks + s;
        if (!send_effect(track, t) || !unstored[s]) continue;
        unstored[s] = false;
        for (u32 slot = opxy::page_controls; slot < opxy::parameter_slots; ++slot) {
            const opxy::i32 current = current_value(track, slot);
            if (stored_value(track, slot) != current)
                set_parameter(kProject, track, slot, current);
        }
    }
}

namespace opxy { namespace platform {
void control_tenths(char* text, u32 tenths, const char* suffix) {
    u32 n = 0, whole = tenths / 10;
    char reverse[10];
    do { reverse[n++] = static_cast<char>('0' + whole % 10); whole /= 10; } while (whole);
    while (n) *text++ = reverse[--n];
    *text++ = '.';
    *text++ = static_cast<char>('0' + tenths % 10);
    while (*suffix) *text++ = *suffix++;
    *text = 0;
}
void control_division(char* text, i32 value) {
    static const char* const names[8] = {"1/32", "1/32 dotted", "1/16", "1/16 dotted",
                                         "1/8", "1/8 dotted", "1/4", "1/2"};
    for (const char* name = names[division(value)]; (*text = *name); ++text, ++name) {}
}
void control_label(char* text, i32 value, const char* const* labels, u32 count) {
    for (const char* label = labels[control_choice(value, count)]; (*text = *label); ++text, ++label) {}
}
u32 control_ratio(i32 value, const u32* anchors, u32 count) {
    const u32 q15 = value < 0 ? 0 : static_cast<u32>(value) >> 16;
    const u32 position = q15 * (count - 1), index = position >> 15;
    return anchors[index] + ((anchors[index + 1] - anchors[index]) * (position & 32767) + 16384) / 32768;
}
}}

// A track's word as stock's pages show it, for an M2 page's controls (words 8..11,
// screen_drawing.hpp): stock's displayed value 8d5ac9dc(project, track, index, 1),
// a held step's lock, else the live value while the sequencer plays (its locks),
// else the base, plus any LFO amount, so the page moves with locks and LFOs as
// stock's own pages do. (The audio core's parameter block reads as zeros here.)
opxy::i32 sdk_track_word(opxy::u32 track, opxy::u32 index) __asm__("sdk_track_word");
opxy::i32 sdk_track_word(opxy::u32 track, opxy::u32 index) {
    return track < opxy::platform::kTracks ? stock<opxy::i32(u32, u32, u32, u32)>(0x8d5ac9dc)(kProject, track, index, 1) : 0;
}

// Stock's activity level for knob 0..3 (8d5210d8: 0 while an overlay holds the
// screen, else the knob's level, 0..1024), by which its pages fade their titles.
opxy::u32 sdk_knob_fade(opxy::u32 knob) __asm__("sdk_knob_fade");
opxy::u32 sdk_knob_fade(opxy::u32 knob) { return stock<u32(u32, u32)>(0x8d5210d8)(knob, 0); }

// The LFO's names for a stock-voice synth's envelope words 8..11, as its voice
// plays them (loop, attack, gate, length); null for any other engine.
const char* sdk_synth_envelope_label(opxy::u32 engine, opxy::u32 slot) __asm__("sdk_synth_envelope_label");
const char* sdk_synth_envelope_label(opxy::u32 engine, opxy::u32 slot) {
    static const char* const names[4] = {"loop", "attack", "gate", "length"};
    const SynthControls* m = slot < 4 ? owned(engine) : nullptr;
    return m && m->stock_drumline ? names[slot] : nullptr;
}
