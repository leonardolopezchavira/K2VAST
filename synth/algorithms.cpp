#include "algorithms.h"
#include <cstddef>

namespace kv::synth {
using std::size_t;
namespace {
/** where the signal of each stage comes from: 0 is the sample, 1 to 3 a stage. These are the wires of chapter 26 */
constexpr char Wires[32][5] = { "0000", "0021", "0022", "0021", "0023", "0022", "0021", "0012", "0123", "0122", "0012", "0112", "0121", "0122", "0012", "0112",
    "0121", "0121", "0022", "0022", "0023", "0022", "0012", "0022", "0022", "0012", "0122", "0123", "0122", "0012", "0021", "0012" };
/** what a function puts into its stages, and into stage 4 if it uses the last amplifier too */
struct Function { int code; Op ops[4]; int count; };
constexpr Function Functions[] = {
    { 1, { Op::Gain }, 1 }, { 18, { Op::Gain }, 1 }, { 38, { Op::Gain }, 1 }, { 39, { Op::Gain }, 1 }, { 40, { Op::Gain }, 1 }, { 60, { Op::Gain }, 1 }, { 61, { Op::Gain }, 1 }, { 62, { Op::Gain }, 1 }, { 63, { Op::Gain }, 1 }, { 255, { Op::Gain }, 1 },
    { 2, { Op::First, Op::Lowpass2 }, 2 }, { 3, { Op::First, Op::Bandpass }, 2 }, { 4, { Op::First, Op::Notch }, 2 }, { 5, { Op::First, Op::Allpass2 }, 2 },
    { 8, { Op::Lowpass, Op::Boost }, 2 }, { 9, { Op::Highpass, Op::Boost }, 2 }, { 51, { Op::First, Op::BoostMid }, 2 }, { 64, { Op::First, Op::EvenOdd }, 2 },
    { 10, { Op::Lowpass, Op::Rest, Op::Add }, 3 }, { 11, { Op::Highpass, Op::Rest, Op::Add }, 3 },
    { 12, { Op::First, Op::Stimulate, Op::Edge, Op::Add }, 4 }, { 13, { Op::First, Op::Bandpass, Op::Rest, Op::Add }, 4 }, { 14, { Op::First, Op::Lowpass2, Op::Rest, Op::Add }, 4 },
    { 50, { Op::First, Op::Lowpass2, Op::First, Op::LowpassTwice }, 4 }, { 54, { Op::First, Op::Lowpass2, Op::First, Op::HighpassTwice }, 4 },
    { 55, { Op::First, Op::Allpass2, Op::First, Op::BandpassTwice }, 4 }, { 56, { Op::First, Op::Allpass2, Op::First, Op::NotchTwice }, 4 },
    { 15, { Op::Lowpass }, 1 }, { 16, { Op::Highpass }, 1 }, { 17, { Op::Allpass }, 1 }, { 70, { Op::Clip }, 1 }, { 19, { Op::Shape }, 1 }, { 20, { Op::Distort }, 1 }, { 22, { Op::Offset }, 1 }, { 31, { Op::Wrap }, 1 },
    { 23, { Op::Sine }, 1 }, { 24, { Op::Sine }, 1 }, { 27, { Op::Saw }, 1 }, { 28, { Op::Saw }, 1 }, { 29, { Op::Square }, 1 }, { 30, { Op::Square }, 1 },
    { 25, { Op::SawShape }, 1 }, { 26, { Op::SawAdd }, 1 }, { 53, { Op::SawDistort }, 1 }, { 71, { Op::SineAdd }, 1 }, { 76, { Op::Noise }, 1 }, { 33, { Op::SyncMaster }, 1 }, { 34, { Op::SyncSlave }, 1 },
    { 35, { Op::First, Op::BandpassTwice }, 2 }, { 36, { Op::First, Op::NotchTwice }, 2 }, { 37, { Op::First, Op::LowpassTwice }, 2 }, { 57, { Op::First, Op::LowpassTwice }, 2 }, { 69, { Op::First, Op::LowpassTwice }, 2 },
    { 52, { Op::First, Op::HighpassTwice }, 2 }, { 73, { Op::First, Op::Resonant }, 2 }, { 74, { Op::First, Op::ShapeTwice }, 2 },
    { 41, { Op::Multiply }, 1 }, { 42, { Op::Add }, 1 }, { 43, { Op::Crossfade }, 1 }, { 44, { Op::Modulate }, 1 }, { 48, { Op::Multiply }, 1 }, { 49, { Op::Add }, 1 }, { 75, { Op::AddShape }, 1 },
    { 66, { Op::Multiply, Op::First, Op::ShapeOscillator }, 3 }, { 67, { Op::Add, Op::First, Op::ShapeOscillator }, 3 }, { 68, { Op::Gain, Op::First, Op::ShapeOscillator }, 3 }, { 72, { Op::Gain, Op::First, Op::AmpOscillator }, 3 },
};
}
bool makeChain(int algorithm, const std::array<int, 5>& functions, DspChain& to) {
    to = {}; if (algorithm < 1 || algorithm > 31) return false;
    for (size_t i = 0; i < 4; ++i) to.stages[i].from = int8_t(Wires[algorithm][i] - '0');
    for (int a : { 2, 3, 13, 14, 15, 24, 25, 26, 31 }) to.two |= a == algorithm;
    if (algorithm == 16) to.stages[3].op = Op::Add; // also without a function in block 2: it then plays 6 dB louder
    auto none = [&](int block) { int c = functions[size_t(block)]; return !c || (c >= 60 && c <= 63) || c == 255; };
    bool all = algorithm != 19 || !(none(1) || none(2)), taken[5] = {};
    // the first function of algorithm 19 has two stages, and the oscillator always the other two. Without one of the two functions, the original makes an odd sound that no factory program uses, and that is not made here
    if (algorithm == 19) { to.stages[2].op = Op::First; to.stages[3].op = Op::ShapeOscillator; taken[2] = taken[3] = taken[4] = true; }
    for (int b = 1; b <= 4; ++b) {
        int code = functions[size_t(b)]; if (!code || taken[b]) continue;
        const Function* f = nullptr; for (auto& x : Functions) if (x.code == code) f = &x;
        if (!f) { all = false; continue; }
        if (algorithm == 16 && b == 4) continue;
        for (int i = 0; i < f->count && b + i <= 4; ++i) { to.stages[size_t(b + i - 1)].op = f->ops[i]; taken[b + i] = taken[b + i] || i > 0; }
    }
    // NOISE+ right before ! AMP becomes a whistle in the original, as if the two shared a memory cell. Two layers of Gremlin Group have it; it is not made here
    return all && !(functions[3] == 76 && functions[4] == 75);
}
}
