#include "dsp.h"
#include <algorithm>
#include <cmath>
#include "control.h"

namespace kv::synth {
namespace {
constexpr double One = 2147483648.;
float clip(double x) { return float(std::clamp(x, -1., 1.)); }
/** back into -1 to 1, as a number that is too large for its bits */
double wrap(double x) { return x - 2 * std::floor(.5 * x + .5); }
/** half of a parabola up and one down: near a sine wave for a ramp from -1 to 1 */
double shape(double x) { return 4 * x * (1 - std::abs(x)); }
/** a soft limiter: a parabola that ends flat at 1 */
double limit(double x) { x = std::clamp(x, -1., 1.); return x * (2 - std::abs(x)); }
double turn(int32_t phase) { return phase / One; }
int32_t plus(int32_t phase, double step) { return int32_t(uint32_t(phase) + uint32_t(int64_t(step * One))); }
/** an all-pass filter of one pole, with the state s. The low-pass is half of its sum with the signal, the high-pass half of the difference */
double allpass(double x, double c, double& s) { double k = 1 - c, y = s - k * x; s = x + k * y; return y; }
/** the same with two poles, as a lattice. c sets the frequency and q the bandwidth */
struct Two { double all, inner, last; };
Two allpass2(double x, double c, double q, double& s0, double& s1) {
    double k = 1 - q, r = c - 1, e = x - k * s1, all = k * e + s1, in = e - r * s0, last = s0; s1 = r * in + s0; s0 = in; return { all, in, last };
}
}
void Dsp::start(const DspChain& chain, const std::array<int32_t, 4>& codes) {
    // an oscillator goes on from where the last note in this place left it, as in the K2000. So two notes do not always begin with the same phase
    std::array<int32_t, 4> phases; for (size_t k = 0; k < 4; ++k) phases[k] = state_[k].phase;
    *this = {}; chain_ = &chain; jump(codes); for (size_t k = 0; k < 4; ++k) { state_[k].phase = phases[k]; if (k && chain.stages[k].op == Op::SyncSlave) state_[k].last = phases[k - 1];
        if (chain.stages[k].op == Op::Noise && !phases[k]) state_[k].phase = 0x2f6e2b1; } // zeros would stay silent if nothing comes in. The K2000 always has something left from before
    // in the K2000, the functions work one time with the values of the note before its sample begins. A shaper makes a constant from silence,
    // and gives it out one frame later. So its note begins with a small click, and a filter after it answers to that
    float none[Piece] = {}, unheard[2][Piece]; render(none, unheard, 1); frame_ = 0;
}
void Dsp::render(const float* in, float (*out)[Piece], int frames) {
    float y[5][Piece], c[4][Piece]; std::copy(in, in + frames, y[0]);
    for (size_t k = 0; k < 4; ++k) {
        float slope = float(to_[k] - from_[k]) / FramesPerStep;
        if (slope == 0) std::fill(c[k], c[k] + frames, gainOf(to_[k])); else for (int i = 0; i < frames; ++i) c[k][i] = gainOf(from_[k] + int32_t(slope * float(frame_ + i + 1)));
        auto& s = chain_->stages[k]; float padded[Piece]; const float* x = y[s.from];
        if (s.pad) { float g = 1 / float(1 << s.pad); for (int i = 0; i < frames; ++i) padded[i] = x[i] * g; x = padded; }
        run(int(k), x, y[k], c[k], k ? c[k - 1] : c[k], y[k + 1], frames);
    }
    frame_ += frames; std::copy(y[4], y[4] + frames, out[0]); std::copy(y[3], y[3] + frames, out[1]);
}
/** x: the signal. other: the output of the stage before; for a First, that is its signal. c1: the number of that stage. c: the number */
void Dsp::run(int stage, const float* x, const float* other, const float* c, const float* c1, float* y, int n) {
    auto s = state_[size_t(stage)]; auto each = [&](auto f) { for (int i = 0; i < n; ++i) y[i] = f(i); };
    // some functions give their result one sample later
    auto later = [&](double v) { double r = s.d; s.d = v; return float(r); };
    switch (chain_->stages[size_t(stage)].op) {
        case Op::Gain: each([&](int i) { return clip(double(x[i]) * c[i]); }); break;
        case Op::First: std::copy(x, x + n, y); break;
        case Op::Lowpass: each([&](int i) { return clip(.5 * (x[i] + allpass(x[i], c[i], s.a))); }); break;
        case Op::Highpass: each([&](int i) { return clip(.5 * (x[i] - allpass(x[i], c[i], s.a))); }); break;
        case Op::Allpass: each([&](int i) { return clip(allpass(x[i], c[i], s.a)); }); break;
        case Op::Clip: each([&](int i) { double v = clip(4. * x[i]); return clip(.5 * (v + allpass(v, c[i], s.a))); }); break;
        case Op::Distort: each([&](int i) { return later(limit(9. * c[i] * x[i])); }); break;
        case Op::Shape: each([&](int i) { return later(shape(wrap(4 * std::clamp(double(c[i]) * x[i], -1., 1.)))); }); break;
        case Op::Wrap: each([&](int i) { return later(wrap(30 * std::clamp(double(c[i]) * x[i], -1., 1.))); }); break;
        case Op::Offset: each([&](int i) { return clip(x[i] - std::min(2. * c[i] - 1, 1.)); }); break;
        case Op::Sine: each([&](int i) { double p = turn(s.phase); s.phase = plus(s.phase, c[i]); return float(shape(p)); }); break;
        case Op::SineAdd: each([&](int i) { double p = turn(s.phase); s.phase = plus(s.phase, c[i]); return clip(.25 * shape(p) + x[i]); }); break;
        case Op::Saw: case Op::SyncMaster: each([&](int i) { double p = turn(s.phase); s.phase = plus(s.phase, c[i]); return float(p); }); break;
        case Op::SawAdd: each([&](int i) { s.phase = plus(s.phase, c[i]); return clip(.25 * turn(s.phase) + clip(2. * x[i])); }); break;
        case Op::SawShape: each([&](int i) { double p = turn(s.phase); s.phase = plus(s.phase, c[i]); return float(shape(wrap(p + clip(2. * x[i])))); }); break;
        case Op::SawDistort: each([&](int i) { double p = wrap(turn(s.phase) + x[i]); s.phase = plus(s.phase, c[i]); return clip(p * p - .375); }); break;
        case Op::Square: each([&](int i) { double p = turn(s.phase); s.phase = plus(s.phase, c[i]); return clip(32 * p); }); break;
        // each number is the sum of the two before it and of the signal: noise, as soon as something comes in
        case Op::Noise: each([&](int i) { int32_t next = int32_t(uint32_t(s.phase) + uint32_t(s.last) + uint32_t(int32_t(std::clamp(double(x[i]) * One, -One, One - 1)))); s.last = s.phase; s.phase = next; return clip(double(x[i]) + clip(turn(next) * c[i])); }); break;
        case Op::SyncSlave: { // each time the master begins again, the slave does too
            auto& master = s.last; each([&](int i) { int32_t was = master; master = plus(master, c1[i]); s.phase = master < was ? plus(INT32_MIN, .5 * c[i]) : plus(s.phase, c[i]); return float(turn(s.phase)); }); break; }
        case Op::Multiply: each([&](int i) { return clip(double(x[i]) * clip(double(other[i]) * c[i])); }); break;
        case Op::Add: each([&](int i) { return clip((double(x[i]) + other[i]) * c[i]); }); break;
        case Op::AddShape: each([&](int i) { return later(clip(c[i] * shape(wrap(double(clip(2. * x[i])) + clip(2. * other[i]))))); }); break;
        case Op::Crossfade: each([&](int i) { return clip(double(other[i]) + (double(x[i]) - other[i]) * c[i]); }); break;
        case Op::Modulate: each([&](int i) { return clip(.5 * other[i] + clip(double(other[i]) * c[i]) * double(x[i])); }); break;
        case Op::Boost: each([&](int i) { return clip(double(x[i]) - other[i] + clip(double(c[i]) * other[i])); }); break;
        case Op::Rest: each([&](int i) { return clip((c[i] - 1.) * x[i]); }); break;
        case Op::Edge: each([&](int i) { double step = clip(double(x[i]) - s.a), v = clip(step - s.b); s.b = step; s.a = x[i]; return clip(v * c[i]); }); break;

        case Op::Lowpass2: each([&](int i) { auto t = allpass2(other[i], c1[i], c[i], s.a, s.b); return clip(c1[i] * (1 - .5 * c[i]) * (t.inner + t.last)); }); break;
        case Op::Bandpass: each([&](int i) { return clip(.5 * (other[i] - allpass2(other[i], c1[i], c[i], s.a, s.b).all)); }); break;
        case Op::Notch: each([&](int i) { return clip(x[i] - .5 * (other[i] - allpass2(other[i], c1[i], c[i], s.a, s.b).all)); }); break;
        case Op::Allpass2: each([&](int i) { return clip(x[i] - (other[i] - allpass2(other[i], c1[i], c[i], s.a, s.b).all)); }); break;
        case Op::BoostMid: each([&](int i) { double v = allpass(allpass(other[i], c1[i], s.a), c1[i], s.b); v = .5 * (x[i] - v); return clip(x[i] - v + clip(c[i] * v)); }); break;
        case Op::BandpassTwice: each([&](int i) { double v = allpass(allpass(other[i], c1[i], s.a), c1[i], s.b); return clip(c[i] * .5 * (x[i] - v)); }); break;
        case Op::NotchTwice: each([&](int i) { double v = allpass(allpass(other[i], c1[i], s.a), c1[i], s.b); return clip(c[i] * .5 * (x[i] + v)); }); break;
        case Op::LowpassTwice: case Op::HighpassTwice: {
            bool high = chain_->stages[size_t(stage)].op == Op::HighpassTwice;
            each([&](int i) { double v = .5 * (other[i] + allpass(other[i], c1[i], s.a)); v = .5 * (v + allpass(v, c1[i], s.b)); return clip(c[i] * clip(high ? x[i] - v : v)); }); break; }
        // a filter with a fixed resonance of 12 dB
        case Op::Resonant: each([&](int i) { double was = s.a; s.a = std::clamp(s.a + std::clamp(c1[i] * s.b, -4., 4.), -4., 4.); s.b = std::clamp(s.b + std::clamp(c1[i] * (other[i] - s.a - .25 * s.b), -4., 4.), -4., 4.); return clip(.5 * c[i] * (s.a + was)); }); break;
        case Op::EvenOdd: each([&](int i) { return later(shape(wrap(24. * clip(double(c[i]) * other[i]) + 24. * clip(c1[i] * (std::min(1., 2. * other[i] * other[i]) - .25))))); }); break;
        case Op::ShapeTwice: each([&](int i) { double v = s.c; s.c = clip(c[i] * .5 * shape(wrap(3 * clip(c1[i] * shape(wrap(4 * std::clamp(double(c1[i]) * other[i], -1., 1.))))))); return later(v); }); break;
        case Op::Stimulate: each([&](int i) { double high = .5 * (other[i] - allpass(other[i], c1[i], s.a)), step = high - s.b; s.b = high; return float(limit(c[i] * step)); }); break;
        case Op::ShapeOscillator: each([&](int i) { double p = turn(s.phase); s.phase = plus(s.phase, c1[i]); return later(clip(c[i] * .5 * shape(wrap((.5 + 12. * other[i]) * shape(p))))); }); break;
        case Op::AmpOscillator: each([&](int i) { double p = turn(s.phase); s.phase = plus(s.phase, c1[i]); return clip(c[i] * (x[i] + other[i] * shape(p))); }); break;
    }
    state_[size_t(stage)] = s;
}
}
