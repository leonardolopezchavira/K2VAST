// The response of the filter between the words of a sample, as measured on a K2000 with OS 3.87. Both engines must have it.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include "test.h"
namespace chip_filter {
constexpr int Words = 4000, Rate = 13107; // the rate code: 0.4 words per frame
/** play: takes a loop of words and gives 20000 frames of it */
template <class Play> void check(Play&& play) {
    auto level = [&](double u, double heard) { // u: the frequency of the words, 1 is half their rate. heard: the frequency to look for
        std::vector<int16_t> w(Words); for (int i = 0; i < Words; ++i) w[size_t(i)] = int16_t(std::lround(12000 * std::cos(M_PI * u * i)));
        auto x = play(w); double c = 0, s = 0, f = M_PI * heard * Rate / 32768; int n = int(x.size());
        for (int i = 0; i < n; ++i) { double y = x[size_t(i)] * (1 - std::cos(2 * M_PI * (i + .5) / n)); c += y * std::cos(f * i); s += y * std::sin(f * i); }
        return 10 * std::log10(c * c + s * s + 1e-30);
    };
    double low = level(.01, .01), worst = 0; std::string all;
    struct { double u, dB; } heard[] = { { .1, .27 }, { .2, .47 }, { .3, .27 }, { .4, -.2 }, { .5, -.4 }, { .6, .1 }, { .66, .25 }, { .74, -.8 }, { .82, -3 }, { .9, -7.2 }, { .98, -13.5 } };
    for (auto& h : heard) { double d = level(h.u, h.u) - low; worst = std::max(worst, std::abs(d - h.dB)); all += " " + std::to_string(d); }
    ok("the treble of a sample is that of a K2000", worst < .4, all);
    ok("almost no false tones", level(.05, 1.95) - low < -90 && level(.5, 1.5) - low < -60, std::to_string(level(.05, 1.95) - low) + " " + std::to_string(level(.5, 1.5) - low));
}
}
