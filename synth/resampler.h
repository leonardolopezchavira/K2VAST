// From the 48000 Hz of the engine to the rate of the host. Fixed buffers, so the audio thread can use it.
#pragma once
#include <cstdint>
#include <vector>

namespace kv::synth {
class Resampler {
public:
    static constexpr int Channels = 8, MaxOut = 64, Rate = 48000;
    explicit Resampler(double rate);
    /** how many frames to write before read(frames) */
    int needed(int frames) const;
    /** a place for the next frame */
    float* write() { auto* p = &in_[size_t(written_++ % size_) * Channels]; return p; }
    /** frames: no more than MaxOut */
    void read(float (*out)[Channels], int frames);
    /** frames of the host from the input to the output */
    int delay() const;
private:
    static constexpr int Phases = 512;
    int64_t rate_, read_ = 0, written_ = 0, size_ = 0; int half_ = 0; std::vector<float> table_, in_;
};
}
