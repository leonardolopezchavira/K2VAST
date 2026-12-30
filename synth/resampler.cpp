#include "resampler.h"
#include <algorithm>
#include <cmath>

namespace kv::synth {
Resampler::Resampler(double rate) : rate_(std::max<int64_t>(8000, std::llround(rate))) {
    if (rate_ != Rate) { // a sinc in a Kaiser window, longer if the host is slower than the engine
        double cut = .92 * std::min(1., double(rate_) / Rate), pi = std::acos(-1.); half_ = int(std::ceil(32 / std::min(1., double(rate_) / Rate)));
        auto bessel = [](double x) { double sum = 1, t = 1; for (int k = 1; k < 60; ++k) { t *= x * x / (4. * k * k); sum += t; } return sum; };
        for (int p = 0; p <= Phases; ++p) {
            std::vector<double> h; double sum = 0;
            for (int i = 0; i < 2 * half_; ++i) { double d = i - (half_ - 1) - double(p) / Phases, w = d / half_; h.push_back((std::abs(d) < 1e-9 ? cut : std::sin(pi * cut * d) / (pi * d)) * bessel(9 * std::sqrt(std::max(0., 1 - w * w)))); sum += h.back(); }
            for (double v : h) table_.push_back(float(v / sum));
        }
    }
    size_ = 1; while (size_ < 2 * half_ + int64_t(MaxOut) * Rate / rate_ + 8) size_ *= 2;
    in_.resize(size_t(size_) * Channels);
}
int Resampler::needed(int frames) const { return frames <= 0 ? 0 : int(std::max<int64_t>(0, (read_ + frames - 1) * Rate / rate_ + 1 - written_)); }
int Resampler::delay() const { return int(std::lround(double(half_) * double(rate_) / Rate)); }
void Resampler::read(float (*out)[Channels], int frames) {
    for (int n = 0; n < frames; ++n, ++read_) {
        int64_t at = read_ * Rate / rate_, rest = read_ * Rate % rate_;
        if (!half_) { std::copy_n(&in_[size_t(at % size_) * Channels], Channels, out[n]); continue; }
        int64_t phase = rest * Phases; const float* a = &table_[size_t(phase / rate_) * size_t(2 * half_)]; const float* b = a + 2 * half_; float x = float(phase % rate_) / float(rate_), sum[Channels] = {};
        for (int i = 0; i < 2 * half_; ++i) { const float* v = &in_[size_t((at - 2 * half_ + 1 + i) & (size_ - 1)) * Channels]; float c = a[i] + (b[i] - a[i]) * x; for (int k = 0; k < Channels; ++k) sum[k] += c * v[k]; }
        std::copy_n(sum, Channels, out[n]);
    }
}
}
