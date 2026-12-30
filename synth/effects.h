// The effects unit: the 27 types of the K2000, with their own sample rate of 33333 Hz. All of it was made from measurements: short
// clicks, noise and ramps went into the original unit, and the numbers in effects.cpp (delays, gains, filters) came out of its answers.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
#include "core/effect_edit.h"

namespace kv::synth {
/** the type of an effect and its values, in the order of effect::Field::index */
struct EffectValues { int type = 0; /* 0: no effect */ std::array<int, effect::Values> v{}; bool operator==(const EffectValues& o) const { return type == o.type && v == o.v; } };
EffectValues effectValues(const Plain&);
/** a parameter A or B of a program moves a value. number: from the list of "fxParam1"; x: 0 to 127. false: this type has no such value */
bool moveValue(EffectValues&, int number, int x);

class EffectUnit {
public:
    static constexpr double Rate = 1e6 / 30;
    EffectUnit();
    /** another effect, from silence */
    void start(const EffectValues&);
    /** other values of the same effect, while it sounds */
    void change(const EffectValues&);
    /** one sample at Rate, mono in, stereo out. The dry signal is a part of it if the effect has a dry level */
    void run(float in, float out[2]);

private:
    /** a delay line. at(1) is the sample before the last one that was written */
    struct Line {
        std::vector<float> data; uint32_t mask = 0, now = 0;
        void size(int n) { uint32_t s = 1; while (s < uint32_t(n)) s *= 2; data.assign(s, 0); mask = s - 1; }
        void write(float x) { data[++now & mask] = x; }
        float at(int d) const { return data[(now - uint32_t(d)) & mask]; }
        void clear() { std::fill(data.begin(), data.end(), 0.f); }
    };
    struct Allpass { Line line; float g = 0; int d = 1; void set(float gain, int delay) { g = gain; d = delay; } float run(float x) { float w = line.at(d - 1), v = x - g * w; line.write(v); return g * v + w; } };
    struct Biquad { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0; float run(float x) { float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } void clear() { z1 = z2 = 0; } };
    /** a feedback comb of a reverb, with a one-pole filter in the loop */
    struct Comb { Line line; int d = 1; float b = 0, a = 0, last = 0, out = 0; };
    struct Pair { float l = 0, r = 0; };
    enum class Tail : uint8_t { None, Room, Ultimate, Taps };

    void set(const EffectValues&);
    int get(const char* label, int otherwise = 0) const;
    float level(const char* label) const;
    Pair levels(const char* left, const char* right) const { return { level(left), level(right) }; }
    void combs(float x, float& l, float& r);

    EffectValues v_; const std::vector<effect::Field>* fields_ = nullptr;
    double dc_ = 0, last_ = 0;
    // the dry signal and the equalizers
    Line in_, eqLine_; int dryAt_ = 2, eqAt_ = 4, bands_ = 0; Pair dry_, eqOut_; std::array<Biquad, 9> eq_; float direct_ = 0;
    // chorus and flange: a low-pass, a line and two places in it that move together
    bool mod_ = false; int modFrom_ = 0; float modGain_ = 1; Biquad modFilter_; Line modLine_, modOutLine_; int modDelay_ = 0, modFromAt_ = 0, modTo_ = 0, modAtL_ = 12, modAtR_ = 10, modToDelayAt_ = 10; float modFeedback_ = 0; Pair modOut_; int lfo_ = 0, lfoStep_ = 0, lfoRange_ = 64 /* in 1/16 of a sample */, lfoFrame_ = 0; bool lfoUp_ = true; std::array<Allpass, 2> modSpread_;
    // delays. From: 0 the low-pass, 1 the input, 2 the parametric equalizer
    int taps_ = 0, delayFrom_ = 0, backAt_ = 2, rightBefore_ = 0; float toDelay_ = 0, modToDelay_ = 0, delayFeedback_ = 0; Line delayLine_; std::array<int, 4> tapAt_{}; std::array<Pair, 4> tapOut_; std::array<Allpass, 2> delaySpread_;
    // reverbs
    Tail tail_ = Tail::None; float dryToTail_ = 0, modToTail_ = 0, delayToTail_ = 0; Pair tailOut_, earlyOut_, accentOut_; Line tailIn_, later_, accent_; int preDelay_ = 0, earlyAt_ = 0, laterAt_ = 0, accentAt_ = 0, combCount_ = 0; float front_[3] = { 1, 0, 0 };
    std::array<Allpass, 3> early_; std::array<Allpass, 5> diffuse_; std::array<Comb, 7> combs_; int combAt_[2][7] = {}; const int16_t (*earlyTaps_)[2][5] = nullptr; std::array<Allpass, 2> tailSpread_;
    std::array<std::array<Allpass, 9>, 2> cloud_; std::array<Allpass, 2> accentSpread_; std::array<Line, 2> cloudLine_; const uint16_t* cloudAt_ = nullptr; std::array<float, 30> cloudLevel_{};
};
}
