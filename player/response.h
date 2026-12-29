// How the whole synth is tuned and answers the keyboard: what a K2000 has in Master and MIDI mode, with its intonation table,
// velocity map and pressure map, and the other settings of these modes. They are the same for all sounds, so they are not in the library.
#pragma once
#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>

namespace kv::player {
/** The other settings of Master and MIDI mode that mean something without a disk and without a MIDI output, for all sounds */
struct Master {
    // outputs, and what the K2000 keeps for a MIDI channel: here it is the same for all 16
    int monoA = 0, monoB = 0, effectLeft = 0 /* 1: only the left side of A goes to the effect */, bendSmooth = 1, volume = 127, pan = 64, pair = 4 /* 0 is A, 1 is B, 4 is that of the program */, gain = 8 /* 0 is 30 dB, 7 is -12 dB, 8 is that of the program */, volumeLock = 0, panLock = 0;
    // MIDI
    int channel = 0 /* 0 is all */, ignoreNotesOff = 0, change = 0 /* program changes: Extended, Kurzweil, 0-127 */, bankSelect = 0 /* controller 0 or 32, only 0, only 32 */, programLock = 0;
    std::array<int, 6> controls{ 1, 64, 66, 4, 6, 0 };                    // what the wheel, foot switch 1 and 2, pedal, slider and pressure (0) of the player are in a program. 128 is off
    static constexpr std::array<int, 6> Sent{ 1, 64, 66, 4, 6, 0 };       // the controllers that a keyboard sends
    template <class F> void each(F f) {
        f(monoA, 0, 1); f(monoB, 0, 1); f(effectLeft, 0, 1); f(bendSmooth, 0, 1); f(volume, 0, 127); f(pan, 0, 127); f(pair, 0, 4); f(gain, 0, 8); f(volumeLock, 0, 1); f(panLock, 0, 1);
        f(channel, 0, 16); f(ignoreNotesOff, 0, 1); f(change, 0, 2); f(bankSelect, 0, 2); f(programLock, 0, 1); for (auto& c : controls) f(c, 0, 128);
    }
    /** only what the K2000 system must know */
    std::array<int, 10> system() const { return { monoA, monoB, effectLeft, bendSmooth, volume, pan, pair, gain, volumeLock, panLock }; }
    bool operator==(const Master& o) const { return system() == o.system() && channel == o.channel && ignoreNotesOff == o.ignoreNotesOff && change == o.change && bankSelect == o.bankSelect && programLock == o.programLock && controls == o.controls; }
};
struct Response {
    Master master;
    int tune = 0 /* cents, -100 to 100 */, transpose = 0 /* semitones, -60 to 60 */, key = 0 /* the first note of the intonation, 0 is C */;
    std::array<int, 12> cents{};                                              // for each note of the octave, -100 to 100
    static constexpr std::array<int, 8> Linear{ 15, 31, 47, 63, 79, 95, 111, 127 };
    std::array<int, 8> velocity = Linear, pressure = Linear;                  // the highest value that is still ppp, pp, p, mp, mf, f, ff and fff
    bool operator==(const Response& o) const { return tune == o.tune && transpose == o.transpose && key == o.key && cents == o.cents && velocity == o.velocity && pressure == o.pressure && master == o.master; }
    bool operator!=(const Response& o) const { return !(*this == o); }
    Response valid() const {
        Response r = *this; r.tune = std::clamp(tune, -100, 100); r.transpose = std::clamp(transpose, -60, 60); r.key = std::clamp(key, 0, 11); for (auto& c : r.cents) c = std::clamp(c, -200, 200);
        for (auto* m : { &r.velocity, &r.pressure }) { int low = 0; for (size_t i = 0; i < 8; ++i) { auto& v = (*m)[i]; v = std::clamp(v, low, 127); low = v; } }
        r.master.each([](int& v, int lo, int hi) { v = std::clamp(v, lo, hi); }); if (r.master.pair > 1) r.master.pair = 4;
        return r;
    }
    /** true if the K2000 system needs no message for the difference. New controllers do: an old one can have left a program without volume */
    bool sameSystem(const Response& o) const { Response a = *this, b = o; a.master = b.master = {}; return a == b && master.system() == o.master.system() && master.controls == o.master.controls; }
    /** the standard tuning and answer, with these other settings */
    Response standard() const { Response r; r.master = master; return r; }
    std::string text() const { std::string s = std::to_string(tune) + " " + std::to_string(transpose) + " " + std::to_string(key); auto add = [&](auto& a) { for (int v : a) s += " " + std::to_string(v); }; add(cents); add(velocity); add(pressure); Master m = master; m.each([&](int& v, int, int) { s += " " + std::to_string(v); }); return s; }
    /** wrong or missing numbers stay as they are at the start */
    static Response from(const std::string& s) {
        Response r; const char* p = s.c_str(); auto next = [&](int& v) { char* e = nullptr; long n = std::strtol(p, &e, 10); if (e != p) { v = int(std::clamp(n, -1000L, 1000L)); p = e; } };
        next(r.tune); next(r.transpose); next(r.key); for (auto& v : r.cents) next(v); for (auto& v : r.velocity) next(v); for (auto& v : r.pressure) next(v); r.master.each([&](int& v, int, int) { next(v); }); return r.valid();
    }
};
}
