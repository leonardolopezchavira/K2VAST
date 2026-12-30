// The effects of the new engine (synth/) beside those of the original unit: a short noise goes through each type at its middle,
// lowest and highest values, and through each value that a program can move while it plays.
#pragma once
#include <random>
#include "bands.h"
#include "core/effect_edit.h"
#include "objects.h"
#include "player/sound_engine.h"
#include "synth/effects.h"

namespace effects {
using namespace kv;
constexpr int Sound = 14400, Rest = 28800; // frames of the noise and of what comes after it
struct Case { std::string name; prog::Ptr program; Objects bank; bool moves = false; /* a chorus or a flange. The original stops its movement at a place that differs by some samples from time to time */ };

inline std::vector<Case> cases() {
    std::mt19937 g(7); std::vector<int16_t> noise; for (int i = 0; i < Sound; ++i) noise.push_back(int16_t(int(g() % 16001u) - 8000)); // not a distribution: these differ between compilers
    auto sample = audio::build("Noise", { noise }, 48000, {})->withHash(makeHash(200, Sample_)); auto keys = objects::keys(200, 200); auto program = objects::program(200, 200); int effect = 50;
    auto global = [](prog::Ptr p, const char* group, const char* id, int v) { return prog::set(p, prog::Global, prog::field(group, id), v); };
    program = global(program, "effect", "effect", effect); std::vector<Case> all; std::vector<effect::Ptr> middle;
    auto add = [&](const std::string& name, prog::Ptr p, effect::Ptr e) { bool moves = false; for (auto& f : effect::fields(effect::type(*e))) moves |= f.kind == effect::Kind::Speed; all.push_back({ name, p, objects::bank({ sample, keys, e }), moves }); };
    for (int t = 1; t <= effect::Types; ++t) for (int way : { 0, 1, 2 }) { // the chorus stands still, because nobody knows where it is when the note comes
        auto e = effect::newEffect(prog::effectHash(effect), "Test", t); for (auto& f : effect::fields(t)) {
            int most = effect::maximum(f); bool level = f.kind == effect::Kind::Level, time = f.kind == effect::Kind::Delay750 || f.kind == effect::Kind::Delay1500;
            e = effect::set(e, f, f.kind == effect::Kind::Speed || f.kind == effect::Kind::Depth ? 0 : way == 0 ? (time ? 10 + 3 * f.index : (most + 1) / 2) : way == 1 ? (level ? 7 : 0) : time ? 40 + f.index : most);
        }
        if (way == 0) middle.push_back(e);
        add(effect::typeName(t) + (way == 0 ? ", middle" : way == 1 ? ", lowest" : ", highest"), global(program, "effect", "wetDry", way == 1 ? 60 : 100), e);
    }
    auto& numbers = prog::field("fxmodA", "fxParam1");
    for (int n = 1; n <= numbers.max; ++n) for (int t = 1; t <= effect::Types; ++t) { // one type for each number, not always the first one
        int type = (t + n) % effect::Types + 1; auto e = synth::effectValues(*middle[size_t(type - 1)]), was = e; if (!synth::moveValue(e, n, 100) || e == was || n == 12 || n == 13 || n == 36 || n == 37) continue; // not the movement of the chorus
        auto p = global(global(global(program, "effect", "wetDry", 100), "fxmodA", "fxParam1", n), "fxmodA", "fxAdjust1", 20); p = global(global(p, "fxmodA", "fxSrc1", 127 /* on */), "fxmodA", "fxDepth1", 80);
        add(effect::typeName(type) + ", " + numbers.text(n) + " by parameter A", p, middle[size_t(type - 1)]); break;
    }
    return all;
}
/** dB in each third of an octave: left and right while the noise sounds, and after it. at: where it begins */
inline std::vector<double> levels(const std::vector<float> side[2], size_t at) {
    std::vector<double> o; double top = 1e-12; for (auto [from, n] : { std::pair{ size_t(0), size_t(Sound) }, std::pair{ size_t(Sound + 2400), size_t(Rest - 4800) } }) for (int s : { 0, 1 }) { auto all = bands::thirds(side[s], at + from, n); all = { all.begin() + 5, all.begin() + 29 }; /* 63 Hz to 12.5 kHz */ for (double x : all) { o.push_back(x); top = std::max(top, x); } }
    for (auto& x : o) x = 10 * std::log10(std::max(x, top * 1e-3)); return o;
}
inline void play(player::SoundEngine& e, int frames, std::vector<float>* to) {
    float b[2][48]; float* o[10] = { b[0], b[1] }; for (int n = frames / 48; n > 0; --n) { e.render(o, 48); if (to) for (int s = 0; s < 2; ++s) to[s].insert(to[s].end(), b[s], b[s] + 48); }
}
/** the noise with this effect. Another one comes before it, because the original unit keeps what a parameter A moved as long as the effect is the same */
inline std::vector<double> perform(player::SoundEngine& e, const Case& c, double wait) {
    auto rest = effect::newEffect(prog::effectHash(51), "Rest", 1); auto before = c.bank; before[rest->hash] = rest; e.load(prog::set(c.program, prog::Global, prog::field("effect", "effect"), 51), before); play(e, 9600, nullptr);
    e.load(c.program, c.bank); play(e, int(wait * 48000), nullptr); std::vector<float> out[2]; uint8_t on[] = { 0x90, 60, 100 }, off[] = { 0x80, 60, 64 };
    e.midi(on, 3); play(e, Sound + Rest + 4800, out); e.midi(off, 3);
    float peak = 0; for (auto& x : out) for (float y : x) peak = std::max(peak, std::abs(y)); size_t at = 0; while (at < 4800 && std::max(std::abs(out[0][at]), std::abs(out[1][at])) < .01f * peak) ++at; // the original needs up to 40 ms for a note
    return levels(out, at);
}
inline double most(const std::vector<double>& a, const std::vector<double>& b) { double d = a.size() == b.size() ? 0 : 99; for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) d = std::max(d, std::abs(a[i] - b[i])); return d; }
/** The new engine is close enough if it is within 1 dB in each third of an octave */
struct Score { int count = 0, wrong = 0, moving = 0, movingWrong = 0; double most = 0; };
inline void compare(Score& s, const Case& c, const std::vector<double>& original, const std::vector<double>& mine) {
    double d = most(original, mine); ++s.count; s.moving += c.moves; if (d <= 1) { s.most = std::max(s.most, d); return; } ++(c.moves ? s.movingWrong : s.wrong); printf("  %s: %.2f dB\n", c.name.c_str(), d);
}
}
