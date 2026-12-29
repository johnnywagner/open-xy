#include "core.h"
#include <opxy/math/Q31.hpp>

namespace drumsynth {
// The model's first control is its pitch or colour: held at the model's own
// tuning, so the played note sets the pitch. Its second is its length: held at
// the model's nominal length, which the envelope page's length moves shorter or
// longer (the SDK passes it to drumline as its length).
const opxy::i32 nominal = 0x40000000;

// Each model's tuning to the keyboard: the factor (Q30) that moves its pitch at
// C4, with its own controls at 50, to the nearest C, keeping the model's octave.
// Measured from recordings of the device (C3, C4 and C5 land exact octaves), then
// corrected by tuner readings of each model's C on the device; shaker and clap
// have no pitch to tune.
const opxy::i32 unity_q30 = 1 << 30;
const opxy::i32 tuning_q30[models] = {
    1443915618,  // kick: G#1 -46 cents, +446 to C2; +66.4 cents measured on the device
    983740994,   // snare: D3 -45 cents, -155 to C3; +2.9 cents measured on the device
    // hihat: -8, -31, -2 cents measured on the device, up 5 semitones +4 cents, down 5
    // semitones, then +6.3 cents (best fit of its 808-ratio partials: the C pair's
    // centre and the top partial, G, each within 4.3 cents)
    1054868975,
    unity_q30,   // shaker
    unity_q30,   // clap
    772738963,   // congas: F3 +5 cents, -505 to C3; -57.2, then -7.7 cents measured on the device
    878695089,   // fm: E3 -44 cents, -357 to C3; +17.1, then -7.7 cents measured on the device
    772366781,   // pitch: F#3 -31 cents, -569 to C3; +7.6, -7.7, then -1 cent measured on the device
    // tambourine: A -23 cents (its tone, clearest on low notes), +323 to C; -11 cents
    // measured on the device, then +1.05 (its second resonator exactly on C)
    1286563037,
    1351569397,  // resonator: G#3 +1 cent, +399 to C4; +8.4, -7.7, then -1 cent measured on the device
};

// A pitch increment scaled by a Q30 factor, saturating: the binding applies the
// patch's tuning this way to each sample.
inline opxy::u32 tuned(opxy::u32 increment, opxy::i32 factorQ30) { return opxy::stock_drumline::tuned(increment, factorQ30); }

// The four knobs: model, random, then the model's two own controls.
inline opxy::stock_drumline::Patch patch(opxy::Parameters parameters) {
    opxy::stock_drumline::Patch p;
    const params::Values values{parameters};
    const auto family = model_of(values.normalized(params::Id::ModelControl).toQ31());
    p.model = stock_model(family);
    p.random = values.random().toQ31();
    p.controls[0] = nominal;
    p.controls[1] = nominal;
    p.controls[2] = values.param1().toQ31();
    p.controls[3] = values.param2().toQ31();
    // Knob 2's press: rnd+ptch is stock's random as it is; random leaves the pitch alone.
    p.keepPitch = values.rndpitch() == params::Rndpitch::Off;
    // The model's tuning, applied by the binding to each sample's pitch.
    p.tuning = tuning_q30[family];
    return p;
}

// Param 1 and 2 are the model's third and fourth controls, so they take the
// names stock drumline gives them for the selected track's model (kick: punch,
// tone; snare: snare, punch; ...) on the engine page and the LFO's destinations.
inline const char* parameter_title(opxy::u32 index) {
    if (index != 2 && index != 3) return nullptr;
    return opxy::stock_drumline::controlName(stock_model(model_of(opxy::stock_drumline::selectedWord(0))), index);
}

// Callbacks run serially per voice; owner is a stable nonzero voice ID.
inline void initialize(Voice& voice, Shared&, opxy::u32) { opxy::stock_drumline::construct(voice.drum); }
inline void start(Voice& voice, Shared&, opxy::u32) {
    opxy::stock_drumline::start(voice.drum);
}
// The key going up (releaseCallback) starts the gate's release, or ends a loop.
inline void release(Voice& voice, Shared&, opxy::u32) { opxy::stock_drumline::noteOff(voice.drum); }
// A voice given up ends its note in stock's slot, which would otherwise stay held open.
inline void destroy(Voice& voice, Shared&, opxy::u32) { opxy::stock_drumline::end(voice.drum); }

inline void render(Voice& voice, Shared&, opxy::u32, opxy::Output output,
                   opxy::Parameters parameters, opxy::Pitch pitch) {
    opxy::stock_drumline::render(voice.drum, patch(parameters), output, parameters, pitch);
}
}
