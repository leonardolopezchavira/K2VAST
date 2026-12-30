// How loud a sound is in each third of an octave.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace kv::bands {
constexpr double Rate = 48000;
inline void fft(std::vector<std::complex<double>>& a) {
    size_t n = a.size(); for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) { auto w = std::polar(1., -2 * M_PI / double(len)); for (size_t i = 0; i < n; i += len) { std::complex<double> x = 1; for (size_t k = 0; k < len / 2; ++k, x *= w) { auto u = a[i + k], t = a[i + k + len / 2] * x; a[i + k] = u + t; a[i + k + len / 2] = u - t; } } }
}
inline std::vector<double> thirds(const std::vector<float>& s, size_t from, size_t count) { // with a short fade, so that the cut at the end is not heard in all of them
    size_t n = 1; while (n < count) n *= 2; std::vector<std::complex<double>> a(n); for (size_t i = 0; i < count && from + i < s.size(); ++i) a[i] = s[from + i] * (.5 - .5 * std::cos(M_PI * std::min(1., double(count - 1 - i) / 2400))); fft(a);
    std::vector<double> band(31); for (size_t k = 1; k < n / 2; ++k) { double hz = double(k) * Rate / double(n); int b = int(std::lround(3 * std::log2(hz / 1000))) + 17; if (b >= 0 && b < 31) band[size_t(b)] += std::norm(a[k]); } return band;
}
/** the thirds of both sides in dB, the louder side first, nothing below -40 dB of the loudest third */
inline std::vector<double> ofBoth(const std::vector<float>& first, const std::vector<float>& second, size_t from, size_t n) {
    std::vector<double> all; double top = 1e-15; for (auto* v : { &first, &second }) { auto x = thirds(*v, from, n); top = std::max(top, *std::max_element(x.begin(), x.end())); for (double z : x) all.push_back(10 * std::log10(std::max(z, top * 1e-4))); } return all;
}
}
