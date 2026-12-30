#include "sources.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace kv::synth {
namespace {
constexpr double Top = 32767. / 32768; // the largest value that a source can have
double limit(double x) { return std::clamp(x, -1., Top); }
/** past the end, it goes on from the other end */
double wrap(double x) { return x - 2 * std::floor((x + 1) / 2); }
/** The sine of the K2000 is made of two parabolas. x: 1 is half a cycle */
double sine(double x) { x = wrap(x); return 4 * x * (1 - std::abs(x)); }
/** a source that switches something must go over 5/8 to be on, and under 3/8 to be off again. At the start, the middle counts */
bool switched(double x, bool was, bool first) { return first ? x >= .5 : x > (was ? .375 : .625); }
double tenTo(double b) { return std::pow(10, 2 * (b - 1)) * (1 + .028 * (1 - b)); } // from 1/100 to 1, with the small error of the K2000
int16_t word(double x) { return int16_t(std::clamp(std::lround(x * 32768), -32768l, 32767l)); }
double sign(double x) { return x < 0 ? -1 : 1; }
}

// The K2000 adds a rounded part of the way in each tick. After some numbers of ticks, a very small part is missing, and it needs one more
bool oneTickLonger(int ticks) { static constexpr uint64_t bits = 0x31bf8e54be2a72c8ull; return ticks < 64 && bits >> ticks & 1; }

// ---------------------------------------------------------------- ASR
void Asr::go(const AsrSettings& s, bool first) {
    quick_ = late_ = false;
    if (first && s.delay) { state_ = Delay; left_ = s.delay; }
    else if (s.attack) state_ = Attack;
    else { state_ = Top; value_ = 1; quick_ = !s.delay; }
}
// A release without a time ends at once, but not after an attack that came at once with the trigger
void Asr::fall(const AsrSettings& s) { late_ = false; if (s.release || quick_) state_ = Release; else { state_ = Ending; value_ = 0; } }
void Asr::start(const AsrSettings& s, double trigger) { *this = {}; on_ = switched(trigger, false, true); if (on_) { ready_ = false; go(s, true); } }
void Asr::next(const AsrSettings& s, double trigger, bool still) {
    bool was = on_; on_ = switched(trigger, was, false);
    if (state_ == Release && quick_ && on_ && !was) { go(s, true); return; }
    if (state_ == Release && s.mode == AsrSettings::Hold && on_ && !was) { go(s, true); return; }
    if (state_ == Idle) { if (!on_) ready_ = true; else if (ready_) { ready_ = false; go(s, true); return; } }
    if (!on_ && was) { if (state_ == Delay) { state_ = Idle; ready_ = true; return; } if (state_ == Attack || state_ == Top) { fall(s); return; } }
    if (still) return;
    switch (state_) {
        case Ending: state_ = Idle; ready_ = false; [[fallthrough]];
        case Idle: if (on_ && s.mode == AsrSettings::Repeat) go(s, false); break;
        case Delay: if (--left_ <= 0) go(s, false); break;
        case Attack: value_ = std::min(1., value_ + 1. / s.attack); if (value_ > 1 - 1e-6 && (late_ || s.attack == 1 || !oneTickLonger(s.attack))) { value_ = 1; state_ = Top; late_ = false; } else late_ = value_ > 1 - 1e-6; break;
        case Top: if (s.mode != AsrSettings::Hold) fall(s); break;
        case Release: value_ = std::max(0., value_ - 1. / std::max(1, s.release)); if (value_ < 1e-6 && (late_ || s.release <= 1 || !oneTickLonger(s.release))) { value_ = 0; state_ = Ending; late_ = false; } else late_ = value_ < 1e-6; break;
    }
}

// ---------------------------------------------------------------- LFO
void Lfo::next(const LfoSettings& s, double control) {
    control = std::min(std::abs(control), Top);
    // The K2000 has the rate in whole cents below one turn for each tick, from 12 octaves below it to 24 Hz. The control moves it in cents too
    auto cents = [](double hz) { return hz > 0 ? std::clamp(std::round(1200 * std::log2(hz * .02)), -14400., -1271.) : -14400; }; double low = cents(s.minHz);
    if (s.minHz > 0 || (s.rate && control)) phase_ += std::exp2((s.rate ? low + std::floor((cents(s.maxHz) - low) * control) : low) / 1200);
    phase_ -= std::floor(phase_);
}
double Lfo::phase() const { return wrap(2 * phase_); }
double Lfo::value(const LfoSettings& s) const {
    double x = wrap(2 * phase_), y;
    if (s.shape >= 20) { // so many levels between -1 and 1, each for the same time. The lowest one begins after half a cycle
        int n = 3 + (s.shape - 20) / 2; double at = phase_ + .5; y = 2. * std::min(n - 1, int((at - std::floor(at)) * n)) / (n - 1) - 1;
    } else switch ((s.shape + 1) / 2) {
        case 2: y = x >= 0 ? 1 : -1; break;
        case 3: y = std::abs(x) <= .5 ? 2 * x : sign(x) * 2 - 2 * x; break;
        case 4: y = x; break;
        case 5: y = -x; break;
        default: y = sine(x);
    }
    return s.shape && s.shape % 2 == (s.shape >= 20 ? 1 : 0) ? (1 + y) / 2 : y;
}

// ---------------------------------------------------------------- FUN
void Fun::run(int function, double a, double b, bool first) {
    double y = y_, rate = 0; bool ramp = false, was = on_;
    switch (function) {
        case 0: case 1: y = a + b; break; // no function is the same as the first one
        case 2: y = a - b; break;
        case 3: y = (a + b) / 2; break;
        case 4: y = a / 2 + b; break;
        case 5: y = a / 4 + b / 2; break;
        case 6: y = (a + 2 * b) / 3; break;
        case 9: y = a * b; break;
        case 10: y = -a * b; break;
        case 13: y = a * tenTo(b); break;
        case 16: y = std::abs(a + b); break;
        case 17: y = std::abs(a - b); break;
        case 18: y = std::min(a, b); break;
        case 19: y = std::max(a, b); break;
        case 20: { double n = std::floor(a * 16 - (a > 0 ? 1e-3 : 0)), q = std::abs(n); y = !q ? 0 : sign(n) * (2 * std::floor((b + 1) / 2 * (q + 1)) / q - 1); break; } // a gives the number of levels
        case 22: y = first ? 0 : wrap(y + a * limit(b - y)); break;
        case 23: low_ = wrap(low_ + a * limit(b - low_)); y = b - low_; break;
        case 25: y = a * y + b; break;
        case 27: y = a * limit(b - y); break;
        case 29: y = (a + b) * (a + b); break;
        case 31: y = sine(a + b); break;
        case 32: y = sine(a + b + .5); break;
        case 33: { double x = wrap(a + b); y = std::abs(x) <= .5 ? 2 * x : 2 * sign(x) - 2 * x; break; }
        case 35: { double p = std::abs(a), q = std::abs(b); y = p < 1. / 32768 ? -b : p >= q ? b / p : sign(b) * (1 - q) / (1 - p); break; }
        case 36: { double p = std::abs(a), q = std::abs(b); y = sign(a) * sign(b) * (p <= 1 - q ? (p < 1 ? p * q / (1 - p) : q) : 1 - (1 - q) * (1 - p) / p); break; }
        case 37: y = int16_t(word(a) ^ word(b)) / 32768.; break;
        case 39: y = wrap(8 * a * b); break;
        case 41: y = a >= .5 && b >= .5; break;
        case 42: y = a >= .5 || b >= .5; break;
        case 43: y = b >= a; break;
        case 47: ramp = true; rate = limit(a + b); break;
        case 48: ramp = true; rate = limit(a - b); break;
        case 49: case 53: ramp = true; rate = (a + b) / 2; break;
        case 50: ramp = true; rate = a * b; break;
        case 51: ramp = true; rate = -a * b; break;
        case 52: ramp = true; rate = a * tenTo(b); break;
        case 54: y = a * limit(y + b); break;
        case 55: y = wrap(a * y + b); break;
        case 56: y = wrap((a + 1) * y + b); break;
        case 57: y = first ? 0 : wrap(y + a * limit(y + b)); break;
        case 58: y = std::abs(a * y) + b; break;
        case 61: on_ = switched(a, on_, first); if (on_ && !was) y = b; break;
        case 62: on_ = switched(a, on_, first); if (!on_ && (was || first)) y = b; break;
        case 63: on_ = switched(a, on_, first); if (on_ || was) y = b; break;
        case 69: on_ = switched(a, on_, first); if (!on_ || !was) y = b; break;
        case 64: y = std::max(0., a - b); break;
        case 65: y = std::max(0., limit(a - b) + .5); break;
        case 66: y = std::max(0., limit(a - b) - .5); break;
        case 67: y = std::max(0., limit(a - b) + .25); break;
        case 68: y = std::max(0., limit(a - b) - .25); break;
        default: y = 0;
    }
    if (ramp) { if (!first) phase_ += rate / 2; phase_ -= std::floor(phase_); y = wrap(2 * phase_); } // at most 25 cycles a second
    y_ = limit(y);
}

void Mods::run(const ModSettings& s, SourceValues& v, int parts, bool first) {
    auto at = [&](int source) { return std::min(double(v[size_t(source & 255)]), Top); };
    auto asr = [&](int i) { if (!(parts & (Asr1 << i))) return; auto& x = s.asr[i]; if (first) asr_[i].start(x, at(x.trigger)); else asr_[i].next(x, at(x.trigger), !started_); v[size_t(src::Asr1 + i)] = float(asr_[i].value()); };
    auto lfo = [&](int i) { if (!(parts & (Lfo1 << i))) return; auto& x = s.lfo[i]; if (first) lfo_[i].start(x); else lfo_[i].next(x, at(x.rate)); v[size_t(src::Lfo1 + 2 * i)] = float(lfo_[i].value(x)); v[size_t(src::Lfo1Phase + 2 * i)] = float(lfo_[i].phase()); };
    auto fun = [&](int i) { if (!(parts & (Fun1 << i))) return; auto& x = s.fun[i]; if (first) fun_[i].start(x, at(x.a), at(x.b)); else fun_[i].next(x, at(x.a), at(x.b)); v[size_t(i < 2 ? src::Fun1 + i : src::Fun3 + i - 2)] = float(fun_[i].value()); };
    asr(0); asr(1); fun(0); fun(1); lfo(0); lfo(1); fun(2); fun(3); started_ = !first;
}

// ---------------------------------------------------------------- what all voices share
Channel::Channel() {
    values[src::On] = float(Top); values[src::MinusOn] = -1; values[src::SyncState] = 1; for (int s = 5; s < 32; ++s) if (s == 7 || s == 11) values[size_t(s)] = 1; else if (s == 8 || s == 10) values[size_t(s)] = 64 / 127.f;
    // the constants, from -.99 to .99: in steps of .01 near 0 and near the ends, and of .02 between them
    for (int i = 0; i < 60; ++i) { float x = float(i <= 10 ? i : i <= 50 ? 2 * i - 10 : i + 40) / 100; values[size_t(src::FirstConstant + 59 + i)] = x; values[size_t(src::FirstConstant + 59 - i)] = -x; }
    values[src::BiMWheel] = values[src::BiMPress] = -1; range();
}
void Channel::controller(int n, int value) { if (n > 0 && n < 96 && n != 32 && (n < 32 || n >= 64)) values[size_t(n)] = float(value) / 127; if (n == 1) values[src::BiMWheel] = float(2. * value / 127 - 1); }
void Channel::range() {
    int low = -1, high = -1; for (int k = 0; k < 128; ++k) if (down_[size_t(k)]) { if (low < 0) low = k; high = k; }
    if (low >= 0) { values[src::GLowKey] = float(low) / 128; values[src::GHighKey] = float(high) / 128; }
}
float Random::next() { bool top = state & 0x8000; state = uint16_t(state << 1); if (!top) state ^= 0x1D87; return float(int16_t(state)) / 32768; }
void Channel::next(int voices) {
    // the wheel and the pressure go 4/5 of the way in each tick
    smoothWheel_ += .8 * (wheel_ - smoothWheel_); smoothPressure_ += .8 * (pressure_ - smoothPressure_); auto set = [&](int s, double v) { values[size_t(s)] = float(v); };
    set(src::PWheel, smoothWheel_); set(src::AbsPWheel, std::abs(smoothWheel_)); set(src::MPress, smoothPressure_); set(src::BiMPress, 2 * smoothPressure_ - 1);
    set(src::ChanState, voices > 0 && std::find(down_.begin(), down_.end(), true) != down_.end()); set(src::ChanCount, std::min(1., voices / 24.)); set(src::GRand1, random_.next()); set(src::GRand2, random_.next());
    // the clocks: 120 beats a minute. Each has four forms: 1 or 0 and 1 or -1, both also a quarter of a cycle later
    double beat = ticks_++ * .02 * 2; auto clock = [&](int first, double cycle) { for (int i = 0; i < 4; ++i) { double x = cycle - (i & 1) * .25; bool on = x - std::floor(x) < .5; set(first + i, i < 2 ? on : on ? 1 : -1); } };
    clock(src::Clock4, beat * 4); clock(src::Clock2, beat * 2); clock(src::Clock1, beat); set(src::GPhase1, wrap(beat)); set(src::GPhase2, wrap(beat + .5));
}
}
