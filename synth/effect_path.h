// The way of the sound through the effects unit: the first pair of outputs goes into it as one mono sound, and comes out as dry and
// wet. The unit has its own sample rate, and analog filters before and after it. Nothing here allocates, except the constructor.
#pragma once
#include "effects.h"
#include "sources.h"

namespace kv::synth {
/** what a program says about its effect */
struct EffectSettings {
    EffectValues values; int wet = 0, wetSource = 0, wetDepth = 0; // percent
    struct Move { int number = 0 /* 0: none */, adjust = 0, source = 0, depth = 0; } moves[2];
};
class EffectPath {
public:
    static constexpr int Delay = 48; // frames of 48000 Hz, also for a dry sound
    EffectPath();
    /** of a new program. If the old effect still sounds, it goes away first. values: of the control sources */
    void select(const EffectSettings&, const SourceValues& values);
    /** 20 ms later */
    void tick(const SourceValues& values);
    /** one frame of 48000 Hz; 1 is one voice at its highest level */
    void run(const float in[2], float out[2]);
private:
    static constexpr int Taps = 72, InAhead = 24, OutAhead = 16, InPhases = 25, OutPhases = 36, Ring = 128, Part = 8, Silent = 100 /* ticks, longer than the longest delay */;
    /** a volume in steps of half a dB (0 is not quite silent, as in the K2000), that two analog filters make smooth. The gain is exact in each 8th frame */
    struct Volume { double target = -100, a = -100, b = -100; float gain = 0, step = 0; void set(int v) { target = (v - 127) / 2.; } void jump(); void next(); };
    void begin(const SourceValues&);
    void update(const SourceValues&);
    void moves(EffectValues&, const SourceValues&) const;
    int wet(const SourceValues&) const;
    void volumes(int wet);
    EffectUnit unit_; EffectSettings now_, next_; EffectValues playing_; int wait_ = 0 /* ticks */, wet_ = -1, quiet_ = Silent; bool idle_ = true; float peak_ = 0;
    std::array<std::array<float, Taps>, InPhases> in_; std::array<std::array<float, Taps>, OutPhases> out_;
    // each ring is there twice, so that a row of it is always in one piece
    float heard_[2 * Ring] = {}, wetL_[2 * Ring] = {}, wetR_[2 * Ring] = {}, dry_[64][2] = {}; int64_t frame_ = 0; int64_t sample_ = 0; Volume dryVolume_, wetVolume_;
};
/** the volumes of the two sides for a mix of 0 to 100 percent: 127 is full, and each step half a dB */
int wetVolume(int percent);
inline int dryVolume(int percent) { return wetVolume(100 - percent); }
}
