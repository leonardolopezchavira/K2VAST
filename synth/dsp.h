// The DSP part of a voice: four stages in a row, each with one function and one control number. A function with two or three
// parameters takes as many stages. What each function does to a signal was measured with sine waves, noise and steps at the
// inputs of the original system; the Musician's Guide (chapters 14 and 26) has the names, the ranges and the wires.
#pragma once
#include <array>
#include <cstdint>

namespace kv::synth {
enum class Op : uint8_t {
    Gain, Lowpass, Highpass, Allpass, Clip /* 12 dB louder, cut off, and a low-pass */, Distort, Shape, Wrap, Offset /* PWM */,
    Sine, SineAdd, Saw, SawAdd, SawShape, SawDistort, Square, Noise, SyncMaster, SyncSlave,
    Multiply, Add, AddShape, Crossfade, Modulate /* AMPMOD */, Boost /* other times (c - 1), and the signal */, Rest /* times (c - 1) */, Edge /* the second difference */,
    // these work together with the stage before, which is First and lets the signal through
    First, Lowpass2, Bandpass, Notch, Allpass2, BoostMid, LowpassTwice, HighpassTwice, BandpassTwice, NotchTwice, Resonant, EvenOdd, ShapeTwice, Stimulate, ShapeOscillator, AmpOscillator
};
struct Stage { Op op = Op::Gain; int8_t from = 0; /* 0 is the sample, 1 to 3 the stage whose output comes in */ uint8_t pad = 0; /* 6 dB down for each */ };
struct DspChain { std::array<Stage, 4> stages; bool two = false; /* stage 3 is heard too, by its own output */ };

class Dsp {
public:
    static constexpr int Piece = 64;
    /** codes: the control numbers, in the form of levelCode() with 12 more bits. The chain must live as long as this */
    void start(const DspChain&, const std::array<int32_t, 4>& codes);
    /** where the numbers go from here in FramesPerStep frames */
    void go(const std::array<int32_t, 4>& codes) { from_ = to_; to_ = codes; frame_ = 0; }
    void jump(const std::array<int32_t, 4>& codes) { from_ = to_ = codes; }
    /** in: 1 is the largest value. out[0] is stage 4, out[1] is stage 3 */
    void render(const float* in, float (*out)[Piece], int frames);
private:
    struct State { double a = 0, b = 0, c = 0, d = 0; int32_t phase = 0, last = 0; };
    void run(int stage, const float* x, const float* other, const float* c, const float* c1, float* y, int n);
    const DspChain* chain_ = nullptr; std::array<State, 4> state_{}; std::array<int32_t, 4> from_{}, to_{}; int frame_ = 0;
};
}
