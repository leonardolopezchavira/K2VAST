// How the whole synth is tuned and answers the keyboard: what a K2000 has in Master and MIDI mode, with its intonation table,
// velocity map and pressure map. It is the same for all sounds, so it is not in the library.
#pragma once
#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>

namespace kv::player {
struct Response {
    int tune = 0 /* cents, -100 to 100 */, transpose = 0 /* semitones, -60 to 60 */, key = 0 /* the first note of the intonation, 0 is C */;
    std::array<int, 12> cents{};                                              // for each note of the octave, -100 to 100
    static constexpr std::array<int, 8> Linear{ 15, 31, 47, 63, 79, 95, 111, 127 };
    std::array<int, 8> velocity = Linear, pressure = Linear;                  // the highest value that is still ppp, pp, p, mp, mf, f, ff and fff
    bool operator==(const Response& o) const { return tune == o.tune && transpose == o.transpose && key == o.key && cents == o.cents && velocity == o.velocity && pressure == o.pressure; }
    bool operator!=(const Response& o) const { return !(*this == o); }
    Response valid() const {
        Response r = *this; r.tune = std::clamp(tune, -100, 100); r.transpose = std::clamp(transpose, -60, 60); r.key = std::clamp(key, 0, 11); for (auto& c : r.cents) c = std::clamp(c, -200, 200);
        for (auto* m : { &r.velocity, &r.pressure }) { int low = 0; for (size_t i = 0; i < 8; ++i) { auto& v = (*m)[i]; v = std::clamp(v, low, 127); low = v; } }
        return r;
    }
    std::string text() const { std::string s = std::to_string(tune) + " " + std::to_string(transpose) + " " + std::to_string(key); auto add = [&](auto& a) { for (int v : a) s += " " + std::to_string(v); }; add(cents); add(velocity); add(pressure); return s; }
    /** wrong or missing numbers stay as they are at the start */
    static Response from(const std::string& s) {
        Response r; const char* p = s.c_str(); auto next = [&](int& v) { char* e = nullptr; long n = std::strtol(p, &e, 10); if (e != p) { v = int(std::clamp(n, -1000L, 1000L)); p = e; } };
        next(r.tune); next(r.transpose); next(r.key); for (auto& v : r.cents) next(v); for (auto& v : r.velocity) next(v); for (auto& v : r.pressure) next(v); return r.valid();
    }
};
}
