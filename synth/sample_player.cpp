#include "sample_player.h"
#include <algorithm>
#include <cmath>

namespace kv::synth {
namespace {
constexpr int Taps = SamplePlayer::Taps, Phases = 512;
/** Between two words, the sound is a sum of 16 words: a sinc in a Kaiser window. How the chip of the K2000 does it is not
    known; this one adds nothing that you can hear, and its response is the same as that of the present engine */
struct Filter {
    float rows[Phases + 1][Taps];
    Filter() {
        auto bessel = [](double x) { double sum = 1, t = 1; for (int k = 1; k < 50; ++k) { t *= x / (2 * k) * (x / (2 * k)); sum += t; } return sum; };
        for (int p = 0; p <= Phases; ++p) {
            double h[Taps], sum = 0;
            for (int i = 0; i < Taps; ++i) { double d = i - (Taps / 2 - 1) - double(p) / Phases, w = d / (Taps / 2), sinc = d == 0 ? 1 : std::sin(M_PI * d) / (M_PI * d); sum += h[i] = sinc * bessel(8 * std::sqrt(std::max(0., 1 - w * w))); }
            for (int i = 0; i < Taps; ++i) rows[p][i] = float(h[i] / sum);
        }
    }
};
const Filter& filter() { static const Filter f; return f; }
constexpr float Scale = 1.f / 32768;
}
void SamplePlayer::start(const Range& r, int rate, uint32_t seed) {
    filter(); r_ = r; from_ = to_ = rate_ = int64_t(rate) << 17; step_ = FramesPerStep; looped_ = false; int64_t begin = r.start;
    sounds_ = r.data && r.size > 0 && std::min({ r.start, r.loop, r.end }) >= 0 && std::max(r.start, r.end) < r.size && r.loop <= r.end;
    switch (r.mode) {
        case Playback::Normal: sounds_ = sounds_ && r.start <= r.end; break;
        case Playback::Reverse: mirror_ = r.loop + r.end; begin = mirror_ - r.start; break; // counts up, but takes the words from the other end. Below 0 when it starts after the loop
        case Playback::BothWays: mirror_ = r.end; r_.end = std::max(r.end, 2 * r.end - r.loop - 1); break;                    // the way back comes after the way there
        case Playback::Noise: sounds_ = true; random_ = seed | 1; drawn_ = 0; begin = Taps; r_.loop = 0; r_.end = INT64_C(1) << 30; break;
    }
    r_.start = begin; position_ = begin << 32; if (r.mode == Playback::Noise) { drawn_ = Taps / 2; draw(); }
}
void SamplePlayer::glide(int rate) { from_ = rate_; to_ = int64_t(rate) << 17; step_ = from_ == to_ ? FramesPerStep : 0; }
void SamplePlayer::draw() { for (uint32_t need = uint32_t(position_ >> 32) + Taps / 2; int32_t(need - drawn_) >= 0; ++drawn_) { random_ ^= random_ << 13; random_ ^= random_ >> 17; random_ ^= random_ << 5; noise_[drawn_ % Taps] = float(int16_t(random_ >> 16)); } }
float SamplePlayer::word(int64_t at) const {
    if (r_.mode == Playback::Noise) return noise_[at & (Taps - 1)];
    if (r_.mode == Playback::Reverse) at = mirror_ - at; else if (r_.mode == Playback::BothWays && at > mirror_) at = 2 * mirror_ - at;
    return r_.data[at];
}
/** the words around the start, the loop and the end; far from them, render() takes them from the memory */
void SamplePlayer::neighbours(int64_t at, float* to) const {
    int64_t length = r_.end - r_.loop + 1, first = looped_ ? r_.loop : std::min(r_.loop, r_.start);
    for (int i = 0; i < Taps; ++i) {
        int64_t k = at + i;
        if (k > r_.end) k = r_.loop + (k - r_.loop) % length; else if (k < first) k = looped_ ? r_.end - (r_.end - k) % length : first;
        to[i] = word(k);
    }
}
void SamplePlayer::render(float* out, int frames) {
    if (!sounds_) { std::fill(out, out + frames, 0.f); return; }
    auto& f = filter(); int64_t length = (r_.end - r_.loop + 1) << 32; bool plain = r_.mode == Playback::Normal; float near[Taps];
    for (int n = 0; n < frames; ++n) {
        int64_t at = (position_ >> 32) - (Taps / 2 - 1); uint32_t part = uint32_t(position_); const float *a = f.rows[part >> 23], *b = f.rows[(part >> 23) + 1]; float x = float(part & 0x7FFFFF) * (1.f / 0x800000), sum[4] = {};
        auto add = [&](const auto* w) { for (int k = 0; k < Taps; k += 4) for (int j = 0; j < 4; ++j) sum[j] += (a[k + j] + (b[k + j] - a[k + j]) * x) * float(w[k + j]); };
        if (plain && at >= (looped_ ? r_.loop : std::min(r_.loop, r_.start)) && at + Taps - 1 <= r_.end) add(r_.data + at); else { neighbours(at, near); add(near); }
        out[n] = (sum[0] + sum[1] + sum[2] + sum[3]) * Scale;
        if (step_ < FramesPerStep) rate_ = from_ + (to_ - from_) * ++step_ / FramesPerStep;
        position_ += rate_; while (position_ >> 32 > r_.end) { position_ -= length; looped_ = true; }
        if (r_.mode == Playback::Noise) draw();
    }
}
}
