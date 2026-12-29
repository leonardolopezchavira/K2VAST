// The notes that both programs play for each sound, and how they are written: 48 kHz, left and right, 32-bit floats.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
namespace notes {
struct Event { double at; int a, b, c; };
// a middle note, a soft low one, a loud chord with the wheels, and the end of its sound
const Event script[] = { { 0, 0x90, 60, 100 }, { .8, 0x80, 60, 64 }, { 1.2, 0x90, 36, 60 }, { 2, 0x80, 36, 64 }, { 2.3, 0xb0, 1, 80 }, { 2.4, 0x90, 72, 120 }, { 2.4, 0x90, 76, 120 }, { 2.4, 0x90, 79, 120 }, { 2.8, 0xe0, 0, 96 },
    { 3.2, 0x80, 72, 64 }, { 3.2, 0x80, 76, 64 }, { 3.2, 0x80, 79, 64 }, { 3.3, 0xe0, 0, 64 }, { 3.3, 0xb0, 1, 0 } };
constexpr double length = 3.8; constexpr int Block = 240;
using Render = std::function<void(float* const*, int)>; using Midi = std::function<void(int, int, int)>;
inline double block(const Render& r, int n = Block, std::vector<float>* to = nullptr) {
    static float b[2][Block]; float* p[10] = { b[0], b[1] }; r(p, n); double e = 0;
    for (int i = 0; i < n; ++i) { e += double(b[0][i]) * b[0][i] + double(b[1][i]) * b[1][i]; if (to) { to->push_back(b[0][i]); to->push_back(b[1][i]); } } return e;
}
inline void wait(const Render& r, double seconds) { for (int n = int(seconds * 48000); n > 0; n -= Block) block(r, std::min(n, Block)); }
/** until it is silent, at most 4 seconds */
inline void settle(const Render& r) { for (int k = 0; k < 40; ++k) { double e = 0; for (int i = 0; i < 20; ++i) e += block(r); if (k >= 5 && std::sqrt(e / 9600) < 1e-5) return; } }
/** The times differ for each take, because LFOs and random values run on between the notes. */
inline void takes(const Render& r, const Midi& midi, int count, const std::string& file) {
    for (int t = 0; t < count; ++t) {
        settle(r); wait(r, (37 + t * 1511 % 4801) / 48000.); std::vector<float> o; size_t next = 0;
        for (int b = 0; b < int(length * 200); ++b) { while (next < std::size(script) && script[next].at <= b / 200. + 1e-9) { auto& e = script[next++]; midi(e.a, e.b, e.c); } block(r, Block, &o); }
        auto name = file + "." + std::to_string(t); if (FILE* f = fopen(name.c_str(), "wb")) { fwrite(o.data(), 4, o.size(), f); fclose(f); } else fprintf(stderr, "cannot write %s\n", name.c_str());
    }
}
}
