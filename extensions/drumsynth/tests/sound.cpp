// Extension checks with the platform voice adapter provided by
// python sdk.py test --extension <folder>. Stock drumline renders only on the
// device, so the host checks the patch, the model control, the display and the
// callback contract; listen on the device for sound.
#include "../extension.cpp"
#include "../display.cpp"
#include "../envelope.cpp"
#include <opxy/testing/ControlInteraction.hpp>
#include <cstdio>
#include <cstring>

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}

// The middle of choice i of the model enum, as the device stores it.
static opxy::i32 choice(opxy::u32 i) {
    return static_cast<opxy::i32>((((i * 2 + 1) << 15) / (2 * drumsynth::models)) << 16);
}

int main() {
    opxy::testing::setControlInteractionSource(true);  // the host reports touches
    for (opxy::u32 i = 0; i < drumsynth::models; ++i) check(drumsynth::modelOf(choice(i)) == i, "model choice");
    check(drumsynth::modelOf(0) == 0 && drumsynth::modelOf(0x7fffffff) == drumsynth::models - 1,
          "model range ends");

    // Six saved choices per model: each of the enum's choices belongs to its model.
    for (opxy::u32 c = 0; c < drumsynth::models * 6; ++c) {
        const opxy::u32 total = drumsynth::models * 6;
        const opxy::i32 middle = static_cast<opxy::i32>((((c * 2 + 1) << 15) / (2 * total)) << 16);
        check(drumsynth::modelOf(middle) == c / 6, "six choices per model");
    }

    check(drumsynth::modelOf(-1) == 0, "negative model input clamps to kick");
    for (opxy::u32 i = 0; i < drumsynth::models; ++i)
        check(drumsynth::stockModel(i) == (i < 7 ? i : i + 1), "skip FM slap");

    // Loop: any value above 0; the tempo loop is a loop of its own setting.
    // Knob 1's three choices as stock's editor stores them (bucket centres).
    check(!opxy::stock_drumline::looping(0) && !opxy::stock_drumline::looping(0x15555555) && opxy::stock_drumline::looping(0x40000000) &&
          !opxy::stock_drumline::tempoSynced(0x40000000), "one-shot, then loop");
    check(opxy::stock_drumline::looping(opxy::stock_drumline::tempoLoop) && opxy::stock_drumline::tempoSynced(opxy::stock_drumline::tempoLoop) &&
          opxy::stock_drumline::tempoSynced(0x7fffffff), "sync, the top third");
    // Tempo divisions: 1/16 at 120 BPM is 5512 samples; a time picks its nearest
    // division, and the last one holds near a bound.
    check(opxy::stock_drumline::divisionSamples(4, 1200) == 5512, "a 16th at 120 BPM");
    check(opxy::stock_drumline::divisionSamples(14, 1200) == 352800, "4 bars at 120 BPM");
    check(opxy::stock_drumline::divisionPeriod(4, 1200) == 5512u * 256 + 128, "a 16th at 120 BPM keeps its half sample");
    check(opxy::stock_drumline::nearestDivision(24 * 16, 0) == 4 && opxy::stock_drumline::nearestDivision(1, 0) == 0 &&
          opxy::stock_drumline::nearestDivision(100000, 0) == opxy::stock_drumline::tempoDivisions - 1, "nearest division");
    check(opxy::stock_drumline::nearestDivision(450, 0) == 5 && opxy::stock_drumline::nearestDivision(450, 5) == 4,
          "the last division holds just past a bound");
    // A synced loop's repeat time is kept per sound. With random off, a hit's draws
    // change nothing, so every hit is the same sound; with it on, each hit's draws
    // make it a sound of its own, so a time random shortened or lengthened is never
    // kept once random is off (the length stuck until turned again).
    {
        const opxy::u32 first[4] = {1, 2, 3, 4}, second[4] = {5, 6, 7, 8};
        using opxy::stock_drumline::loopSound;
        check(loopSound(9, 10, 11, 0, 0, 0, first) !=
              loopSound(9, 10, 11, 0x40000000, 0x40000000, 0, first),
              "moving attack and length together invalidates a measured loop");
        check(loopSound(9, 10, 11, 12, 13, 0, first) == loopSound(9, 10, 11, 12, 13, 0, second), "random off: draws ignored");
        check(loopSound(9, 10, 11, 12, 13, 0x100000, first) != loopSound(9, 10, 11, 12, 13, 0x100000, second),
              "random on: each hit its own sound");
        check(loopSound(9, 10, 11, 12, 13, 0x100000, first) != loopSound(9, 10, 11, 12, 13, 0, first) &&
              loopSound(9, 10, 11, 12, 13, 0x100000, first) != loopSound(9, 10, 11, 12, 13, 0x200000, first),
              "random's amount is part of the sound");
        check(loopSound(9, 10, 11, 12, 13, 0, first) != loopSound(9, 10, 11, 12, 14, 0, first), "length is part of the sound");
    }
    // Short repeats play the key's own pitch: its longest octave under 1/64
    // ("key"), an octave up for each octave shorter the knob's time is, the step
    // following the time alone, at least a block, holding near an edge. At 120 BPM
    // 1/64's bound is 1119.7 samples: C4 (168.6) is under it two octaves down.
    const opxy::u32 c4 = opxy::stock_drumline::keyPeriod(opxy::stock_drumline::c4Increment);
    check(c4 == 43151 && opxy::stock_drumline::keyPeriod(opxy::stock_drumline::c4Increment * 2) / 2 == 10787,
          "the key's period follows its pitch");
    const opxy::u32 bound = opxy::stock_drumline::keyBound(1200);
    check(bound / 256 == 1119 && opxy::stock_drumline::keyRoot(c4, bound) == c4 * 4 &&
          opxy::stock_drumline::keyRoot(c4 * 8, bound) == c4 * 4, "key: the longest octave under 1/64");
    check(opxy::stock_drumline::keyStep(700 << 8, bound, 0) == 64 && opxy::stock_drumline::keyStep(300 << 8, bound, 0) == 65 &&
          opxy::stock_drumline::keyStep(170 << 8, bound, 0) == 66 && opxy::stock_drumline::keyStep(100 << 8, bound, 0) == 67,
          "key, +key, +2key, +3key by time alone");
    check(opxy::stock_drumline::keyStep(40 << 8, bound, 0) == 67 &&
          opxy::stock_drumline::octavePeriod(opxy::stock_drumline::keyRoot(c4 * 2, bound), 67) >= (64u << 8),
          "no step shorter than a block for any key");
    check(opxy::stock_drumline::keyStep(540 << 8, bound, 0) == 65 && opxy::stock_drumline::keyStep(540 << 8, bound, 64) == 64,
          "the last step holds near an edge");
    check(opxy::stock_drumline::nearestDivision(1292, 3) == 8 && opxy::stock_drumline::nearestDivision(1292, 0) == 8,
          "only the last division's own bounds hold");
    check(opxy::stock_drumline::nearestDivision(opxy::stock_drumline::samplesToTicks16(5504, 1200), 0) == 4,
          "a repeat of 5504 samples at 120 BPM is a 16th");
    // Sync compares a repeat time's product against scaled bounds instead of dividing
    // it: the same division and the same key-mode cut-off as the divided time, for
    // every time and division held, across tempos.
    {
        bool same = true;
        const opxy::u32 tempos[] = {200, 455, 600, 900, 1200, 1375, 1745, 2000, 3000, 9990};
        for (opxy::u32 bpm : tempos)
            for (opxy::u32 samples = 0; samples < (1u << 21) && same; samples += 1 + samples / 97) {
                const opxy::u32 ticks = opxy::stock_drumline::samplesToTicks16(samples, bpm),
                                product = opxy::stock_drumline::ticks16Product(samples, bpm);
                same = (ticks < opxy::stock_drumline::noteSyncBound) ==
                       opxy::stock_drumline::ticks16Below(product, opxy::stock_drumline::noteSyncBound);
                for (opxy::u32 held = 0; held <= opxy::stock_drumline::tempoDivisions && same; ++held)
                    same = opxy::stock_drumline::nearestDivision(ticks, held) ==
                           opxy::stock_drumline::nearestDivisionProduct(product, held);
            }
        check(same, "sync's undivided comparisons match the divided ones");
    }
    // Gate: 0 fades nothing; more fades faster, with every step a fade.
    const opxy::i32 quarter = 0x20000000, half = 0x40000000, most = 0x7fffffff;
    check(opxy::stock_drumline::fadeStep(0) == 0, "gate 0 rings out");
    check(opxy::stock_drumline::fadeStep(quarter) > 0 && opxy::stock_drumline::fadeStep(quarter) < opxy::stock_drumline::fadeStep(half) &&
          opxy::stock_drumline::fadeStep(half) < opxy::stock_drumline::fadeStep(most), "gate fades faster as it rises");
    check(opxy::stock_drumline::fadeStep(most) <= opxy::stock_drumline::fastestFade, "fastest fade stays a fade");
    // Release: one ramp from full level to exactly silence, falling all the way, with
    // no step at either end and none between samples of the fastest ramp.
    check(opxy::stock_drumline::releaseLevel(0) == opxy::stock_drumline::released &&
          opxy::stock_drumline::releaseLevel(opxy::stock_drumline::released) == 0, "release runs from full level to silence");
    {
        const opxy::i32 step = opxy::stock_drumline::fadeStep(most);
        opxy::i32 p = 0, level = opxy::stock_drumline::releaseLevel(0), largest = 0, first = 0, last = 0;
        bool falling = true;
        for (int n = 0; p < opxy::stock_drumline::released; ++n) {
            p = p > opxy::stock_drumline::released - step ? opxy::stock_drumline::released : p + step;
            const opxy::i32 next = opxy::stock_drumline::releaseLevel(p);
            if (next > level) falling = false;
            if (level - next > largest) largest = level - next;
            if (n == 0) first = level - next;
            last = level - next;
            level = next;
        }
        check(falling && level == 0, "release falls to silence");
        // The middle of a 441-sample smoothstep falls 1.5/441 a sample; its ends far less.
        check(largest < 0x00a00000 && first < 0x00010000 && last < 0x00020000, "release has no steps");
    }
    // The quiet hold: longer than the fastest release by the OP-XY's ~0.2 s and then some,
    // fading in and out by whole power-of-two blocks, and its level times the fade's
    // length in samples fits the 32 bits the binding multiplies them in.
    {
        const opxy::i32 blocks = opxy::stock_drumline::releaseHoldBlocks, fade = opxy::stock_drumline::releaseHoldFade;
        check(blocks * 64 >= 44100 && 2 * fade <= blocks && (fade & (fade - 1)) == 0, "hold outlasts the release and fades");
        check(static_cast<unsigned long long>(opxy::stock_drumline::releaseHoldLevel) * fade * 64 < 0x100000000ull &&
                  opxy::stock_drumline::releaseHoldLevel < 0x00040000,
              "hold is quiet and its fade can't overflow");
    }

    const opxy::i32 parameters[8] = {choice(4), 0x20000000, 0x30000000, 0x50000000, 0};
    const opxy::stock_drumline::Patch p = drumsynth::patch(parameters);
    check(p.model == 4 && p.random == 0x20000000, "model and random knobs");
    // Choices 0..6 are stock's own numbers; tom, tambourine and resonator are stock's 8, 9 and 10.
    const opxy::u32 stock[drumsynth::models] = {0, 1, 2, 3, 4, 5, 6, 8, 9, 10};
    for (opxy::u32 i = 0; i < drumsynth::models; ++i) {
        const opxy::i32 chosen[8] = {choice(i)};
        check(drumsynth::patch(chosen).model == stock[i], "each choice plays its stock model");
    }
    check(p.controls[0] == drumsynth::nominal && p.controls[1] == drumsynth::nominal, "pitch and length nominal");
    check(p.controls[2] == 0x30000000 && p.controls[3] == 0x50000000, "model controls from knobs 3 and 4");
    check(p.keepPitch, "random alone keeps the pitch");
    const opxy::i32 pitched[8] = {choice(4), 0x10000000, 0x30000000, 0x50000000, 0x60000000};
    check(!drumsynth::patch(pitched).keepPitch && drumsynth::patch(pitched).random == 0x10000000, "rnd+ptch: the same amount, with pitch");

    // Tuning: unity keeps an increment; each factor moves C4 by its measured cents.
    const opxy::u32 same = drumsynth::tuned(25480119u, drumsynth::unity_q30);
    check(same + 1 >= 25480119u && same <= 25480119u, "unity tuning, within the lowest bit");
    const opxy::u32 kick = drumsynth::tuned(25480119u, drumsynth::tuning_q30[0]);
    check(kick > 34264300u && kick < 34264550u, "kick tuning factor");  // 25480119 * 1443915618 / 2^30 = 34264420
    check(drumsynth::tuned(0x7fffffffu, drumsynth::tuning_q30[0]) == 0x7fffffffu, "tuning saturates");
    // The binding applies the tuning: each model's patch carries its own factor.
    {
        bool carried = true;
        for (opxy::u32 c = 0; c < drumsynth::models; ++c) {
            opxy::i32 chosen[5] = {choice(c), 0, 0x40000000, 0x40000000, 0};
            carried = carried && drumsynth::patch(chosen).tuning == drumsynth::tuning_q30[c];
        }
        check(carried, "each model's patch carries its tuning");
    }

    static drumsynth::Voice voice;
    static drumsynth::Shared shared;
    opxy::u32 pitch[opxy::block_frames];
    for (unsigned i = 0; i < opxy::block_frames; ++i) pitch[i] = 25480119u;  // C4 at 44.1 kHz
    opxy::i32 output[opxy::block_frames];
    drumsynth::initialize(voice, shared, 1);
    drumsynth::start(voice, shared, 1);
    bool bounded = true;
    for (unsigned block = 0; block < 690; ++block) {  // one second
        drumsynth::render(voice, shared, 1, output, parameters, pitch);
        for (unsigned i = 0; i < opxy::block_frames; ++i)
            bounded = bounded && output[i] >= -1073741824 && output[i] <= 1073741824;  // outputPeakQ31
    }
    check(bounded, "output within the declared peak");

    static drumsynth::DisplayState state;
    static drumsynth::Frame frame;
    using drumsynth::Frame;
    const opxy::u32 models = drumsynth::models;
    auto screen = [&](const opxy::draw::Input& raw) {
        return opxy::SynthScreenInput{raw, false, {}, {}, {}};
    };
    opxy::draw::Input input = {};
    for (opxy::u32 i = 0; i < 4; ++i) input.shown[i] = static_cast<opxy::u8>(i);
    input.slots[0] = choice(8);
    input.elapsed = 16;
    drumsynth::display_reset(state);
    drumsynth::display(state, screen(input), frame);
    check(opxy::draw::valid(frame), "valid frame");
    for (opxy::u32 i = 0; i < models; ++i) {
        const bool shown = frame.nodes[i].x == 0 && frame.nodes[i].y == 0;
        check(shown == (i == 8), "only the selected model is shown, at rest");
    }

    // Knob 1's stock value is blanked, and its box holds the arrow, centred and still.
    check(std::strcmp(frame.header[0], " ") == 0, "knob 1's value box is blank");
    check(frame.nodes[drumsynth::play_mode].x == opxy::draw::hidden_x * opxy::draw::unit, "the play-mode glyphs are hidden");
    check(frame.nodes[drumsynth::unused_drawing].x == opxy::draw::hidden_x * opxy::draw::unit, "the drawing not offered is hidden");
    const opxy::draw::Node& arrow = frame.nodes[drumsynth::arrow];
    check(arrow.x == 60 * opxy::draw::unit && arrow.y == -154 && arrow.scale == opxy::draw::unit, "the arrow centred in the box");

    // Knobs 2 to 4 keep stock's value text, which the SDK captions 00..99:
    // the screen writes nothing over it, so nothing else shows between frames.
    const opxy::i32 values[4] = {choice(8), 0, 0x40000000, 0x7fffffff};
    for (opxy::u32 i = 0; i < 4; ++i) input.parameters[i] = values[i];
    drumsynth::display(state, screen(input), frame);
    for (opxy::u32 i = 1; i < 4; ++i) check(frame.header[i][0] == 0, "knobs 2 to 4 keep stock's value");
    input.slots[4] = 0x60000000;
    drumsynth::display(state, screen(input), frame);
    check(frame.header[1][0] == 0, "rnd+ptch keeps it too");
    input.slots[4] = 0;
    input.parameters[1] = 0;

    // The name: not there until the model encoder turns, then full size at stock's
    // place for 2 s without change, then gone. The arrow never moves.
    const opxy::draw::Text& name = frame.texts[0];
    check(name.x == opxy::draw::hidden_x * opxy::draw::unit, "no name before a turn");
    // The value moving without a turn, as the sequencer or a lock moves it: no name.
    input.slots[0] = choice(8) + 0x10000;
    drumsynth::display(state, screen(input), frame);
    check(name.x == opxy::draw::hidden_x * opxy::draw::unit, "no name when the value moves without a turn");
    input.slots[0] = choice(0);
    input.note_serial += 1;
    drumsynth::display(state, screen(input), frame);
    check(name.x == opxy::draw::hidden_x * opxy::draw::unit, "no name when a played step changes the model");
    input.slots[0] = choice(8);
    opxy::testing::submitControlInteraction(input.track, 1, 1, 0);  // another encoder: no name
    drumsynth::display(state, screen(input), frame);
    check(name.x == opxy::draw::hidden_x * opxy::draw::unit, "no name when another encoder turns");
    opxy::testing::submitControlInteraction(input.track, 0, 0, input.slots[0]);  // a model encoder turn
    drumsynth::display(state, screen(input), frame);
    check(std::strcmp(name.chars, "tambourine") == 0, "the model's name");
    check(name.scale == opxy::draw::unit && name.x == 70 * opxy::draw::unit && name.y == 120 * opxy::draw::unit, "where stock puts it");
    int frames = 0;
    while (name.x != opxy::draw::hidden_x * opxy::draw::unit && frames < 1000) {
        check(name.scale == opxy::draw::unit && name.x == 70 * opxy::draw::unit, "full size until it goes");
        check(arrow.x == 60 * opxy::draw::unit && arrow.scale == opxy::draw::unit, "the arrow does not move");
        drumsynth::display(state, screen(input), frame);
        ++frames;
    }
    check(frames * 16 >= drumsynth::name_hold - 32 && frames * 16 <= drumsynth::name_hold + 32, "held for 2 s, then gone");

    // Congas as stock: the struck one alone, each skin straight down, its top
    // furthest (22 pixels), its foot still; the next hit strikes the other.
    input.slots[0] = choice(5);
    input.note_serial = 0;
    drumsynth::display_reset(state);
    drumsynth::display(state, screen(input), frame);
    input.note_serial = 1;
    input.elapsed = 0;
    drumsynth::display(state, screen(input), frame);
    input.elapsed = 16;
    const opxy::u32 one = drumsynth::conga_skins + 10, other = drumsynth::conga_skins;
    check(frame.nodes[one + 9].y == 22 * opxy::draw::unit && frame.nodes[one].y == 0, "the struck conga's top sinks furthest");
    for (opxy::u32 i = 0; i < 10; ++i)
        check(frame.nodes[one + i].x == 0 && frame.nodes[other + i].y == 0 && (i == 0 || frame.nodes[one + i].y > frame.nodes[one + i - 1].y),
              "straight down, the other conga still, more towards the top");
    input.note_serial = 2;
    drumsynth::display(state, screen(input), frame);
    check(frame.nodes[other + 9].y > 0 && frame.nodes[one + 9].y == 0, "hits alternate");

    // Every model: a hit moves something, every frame is valid, and it returns to rest.
    for (opxy::u32 m = 0; m < models; ++m) {
        input.slots[0] = choice(m);
        drumsynth::display_reset(state);
        drumsynth::display(state, screen(input), frame);
        const Frame at_rest = frame;
        input.note_serial += 1;
        bool moved = false, valid = true;
        for (int f = 0; f < 200; ++f) {  // over 3 s
            drumsynth::display(state, screen(input), frame);
            valid = valid && opxy::draw::valid(frame);
            for (opxy::u32 n = 0; n < Frame::node_count; ++n)
                moved = moved || frame.nodes[n].x != at_rest.nodes[n].x || frame.nodes[n].y != at_rest.nodes[n].y ||
                        frame.nodes[n].scale != at_rest.nodes[n].scale || frame.nodes[n].sin != at_rest.nodes[n].sin;
        }
        check(moved, "a hit moves the drawing");
        check(valid, "every frame of a hit is valid");
        bool settled = true;
        for (opxy::u32 n = 0; n < Frame::node_count; ++n)
            settled = settled && frame.nodes[n].x == at_rest.nodes[n].x && frame.nodes[n].y == at_rest.nodes[n].y &&
                      frame.nodes[n].scale == at_rest.nodes[n].scale && frame.nodes[n].sin == at_rest.nodes[n].sin;
        check(settled, "the drawing returns to rest");
        // Fast hits and late frames stay valid too.
        input.elapsed = 500;
        for (int f = 0; f < 50; ++f) {
            input.note_serial += 1;
            drumsynth::display(state, screen(input), frame);
            check(opxy::draw::valid(frame), "valid under fast hits and late frames");
            input.elapsed = f % 2 ? 500 : 16;
        }
        input.elapsed = 16;
        // Reduced motion: no hit.
        input.reduced_motion = 1;
        drumsynth::display_reset(state);
        drumsynth::display(state, screen(input), frame);
        const Frame still = frame;
        input.note_serial += 1;
        drumsynth::display(state, screen(input), frame);
        bool same = true;
        for (opxy::u32 n = 0; n < Frame::node_count; ++n)
            same = same && frame.nodes[n].x == still.nodes[n].x && frame.nodes[n].y == still.nodes[n].y;
        check(same, "reduced motion keeps it still");
        input.reduced_motion = 0;
    }
    // The M2 page: gate's label follows its dot down the fall until it is level with
    // the attack and length labels, then stays put while the dot goes on down.
    {
        drumsynth::envelope::DisplayState env;
        drumsynth::envelope::display_reset(env);
        drumsynth::envelope::Frame page = {};
        opxy::draw::Input m2 = {};
        const opxy::i32 unit = opxy::draw::unit, level = drumsynth::envelope::label_y * unit;
        opxy::i32 parked_x = 0;
        bool followed = false, parked = false;
        for (opxy::i32 step = 16; step >= 0; --step) {  // gate from the top down to 0
            m2.parameters[2] = step == 16 ? 0x7fffffff : step * 0x08000000;
            drumsynth::envelope::display(env, screen(m2), page);
            const opxy::draw::Text& label = page.texts[drumsynth::envelope::gate_label];
            const opxy::draw::Node& dot = page.nodes[drumsynth::envelope::dot_gate];
            check(label.y <= level, "gate's label never below attack's and length's");
            if (dot.y + 7 * unit <= level) {
                check(label.y == dot.y + 7 * unit && label.x == dot.x + 16 * unit, "gate's label follows its dot");
                followed = true;
            } else {
                check(label.y == level, "gate's label parks level with the others");
                if (parked) check(label.x == parked_x, "a parked label doesn't slide right");
                check(label.x <= dot.x + 16 * unit, "the dot goes on past the label");
                parked_x = label.x;
                parked = true;
            }
        }
        check(followed && parked, "a sweep both follows and parks");
    }
    return failures ? 1 : 0;
}
