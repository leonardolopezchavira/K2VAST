// Plays the words of a sample at any speed: once or in a loop, forward, backward or both ways, or as noise.
#pragma once
#include "patch.h"

namespace kv::synth {
class SamplePlayer {
public:
    /** rate: a code from rateCode() */
    void start(const Range&, int rate, uint32_t seed);
    /** the rate goes to this one within the next FramesPerStep frames */
    void glide(int rate);
    /** another sample, at once */
    void change(const Range& r, int rate) { if (r.mode != Playback::Noise) start(r, rate, 1); else glide(rate); }
    /** 1 is the largest value that a sample can have. frames: no more than are left of the glide */
    void render(float* out, int frames);
    static constexpr int Taps = 16;
private:
    void neighbours(int64_t at, float* to) const;
    float word(int64_t at) const;
    void draw();
    Range r_; int64_t position_ = 0 /* 32 bits below the word */, rate_ = 0, from_ = 0, to_ = 0, mirror_ = 0; int step_ = 0; bool looped_ = false, sounds_ = false;
    uint32_t random_ = 1, drawn_ = 0; float noise_[Taps] = {};
};
}
