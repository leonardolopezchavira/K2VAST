// Notes to compare the new engine (synth/) with the original system: programs with random settings, one after the other from a
// number, and what the original system sent to its sound chips for them. Used by original_test.cpp (which records them, with your
// own ROM files) and synth_test.cpp (which reads the recorded values, so that it needs no ROM).
#pragma once
#include <algorithm>
#include <random>
#include <sstream>
#include "objects.h"
#include "synth/patch.h"

namespace cases {
using namespace kv;
struct Case { std::string name; prog::Ptr program; Objects bank; int key = 60, velocity = 100; double held = .5, after = .3; };

inline Case random(int number) {
    std::mt19937 g(uint32_t(number) * 7919u + 1); auto R = [&](int a, int b) { return int(g() % unsigned(b - a + 1)) + a; };
    Case c; c.name = "random " + std::to_string(number); bool natural = R(0, 1), stereo = R(0, 3) == 0;
    // a saw of 100 words, in both channels with another height
    std::vector<std::vector<int16_t>> sound(stereo ? 2 : 1); for (int i = 0; i < 40000; ++i) for (size_t s = 0; s < sound.size(); ++s) sound[s].push_back(int16_t((i % 100 - 50) * (s ? 150 : 300)));
    auto sample = std::make_shared<Sample>(*as<Sample>(audio::build("Saw", sound, 44100, {})->withHash(makeHash(200, Sample_))));
    std::vector<int> tail; auto envelope = [&] { int at = int(tail.size()) * 2; for (int n = R(1, 4); n > 0; --n) { tail.push_back(-R(0, 3000)); tail.push_back(R(300, 9000)); } tail.insert(tail.end(), { -R(0, 300), 0, -R(200, 4000), 0 }); return at; };
    int first = envelope(), second = envelope(); sample->recalcEnvelopes = false; sample->tail.clear(); for (int v : tail) { sample->tail.push_back(uint8_t(v >> 8)); sample->tail.push_back(uint8_t(v)); }
    int H = int(sample->headers.size()), alt = R(1, 15000), loop = R(0, 30000), volume = R(-20, 20), other = R(-20, 20), once = R(0, 3) == 0 ? 0x80 : 0, rings = R(0, 5) == 0 ? 4 : 0;
    for (int n = 0; n < H; ++n) { auto& h = sample->headers[size_t(n)]; int places = H * 32 - 32 - 32 * n; h.alt = h.start + alt; h.loop = h.start + loop; h.volumeAdjust = volume; h.altVolumeAdjust = other; h.flags |= once | rings; h.envelope = places + 8 + first; h.altEnvelope = places + 6 + second; }
    auto keys = objects::keys(200, 200); keys = keymap::shiftTuning(keys, 0, 0, 127, R(-300, 300)); keys = keymap::shiftVolume(keys, 0, 0, 127, R(-20, 20)); c.bank = objects::bank({ sample, keys });

    auto p = objects::program(200, 200); p = prog::set(p, prog::Global, prog::field("effect", "wetDry"), 0);
    auto set = [&](const char* group, const char* id, int v) { p = prog::set(p, 0, prog::field(group, id), v); }; auto amp = [&](size_t i, int v) { p = prog::set(p, 0, prog::inputFields(4, "AMP")[i], v); }; auto out = [&](size_t i, int v) { p = prog::set(p, 0, prog::outputFields(4)[i], v); };
    amp(0, R(-20, 12)); amp(1, R(-50, 50)); amp(2, R(-40, 60)); amp(9, R(0, 3)); out(0, R(0, 3)); out(1, R(-7, 7)); out(2, R(-7, 7)); out(3, R(0, 3)); out(4, R(0, 7));
    set("keymap", "transpose", R(-12, 12)); set("keymap", "timbre", R(-12, 12)); if (R(0, 1)) { set("keymap", "kmKeyTrack", R(-60, 60)); set("keymap", "kmVelTrack", R(-60, 60)); }
    set("keymap", "playback", R(0, 2)); set("keymap", "altSwitch", R(0, 1) * 127); // noise is another one each time
    set("pitch", "coarse", R(-12, 12)); set("pitch", "fine", R(-60, 60)); set("pitch", "fineHz", R(-60, 60)); set("pitch", "keyTrack", R(-30, 30)); set("pitch", "velTrack", R(-60, 60));
    if (stereo) { set("keymap", "stereo", 1); set("keymap", "keymap2", 200); }
    p = prog::set(p, 0, prog::ampModeField(), natural); auto& e = prog::envelope(prog::AMPENV);
    for (size_t i = 0; i < 7; ++i) { if (e.points[i].level) p = prog::set(p, 0, *e.points[i].level, R(i > 3 ? 1 : 4, i > 3 ? 150 : 100)); p = prog::set(p, 0, e.points[i].time, R(0, 4) ? R(4, 24) : 0); }
    if (R(0, 1)) { p = prog::set(p, 0, e.loop, R(1, 3)); p = prog::set(p, 0, e.count, R(0, 4)); }
    c.program = p; c.bank[p->hash] = p; c.key = R(24, 100); c.velocity = R(1, 127); c.held = R(0, 2) ? .3 + .001 * R(0, 900) : .001 * R(20, 200); return c;
}

/** one voice of the original: the numbers for its chips, and its level code every 10 ms. up: the step after which the key was up */
struct Voice { int length = 0, loop = 0, mode = 0, out = 0, rate = 0, first = 0, up = 1 << 20; std::vector<int> levels; };
using Voices = std::vector<Voice>;
inline std::string text(const Voices& all) { std::ostringstream o; o << all.size(); for (auto& v : all) { o << "  " << v.length << ' ' << v.loop << ' ' << v.mode << ' ' << v.out << ' ' << v.rate << ' ' << v.first << ' ' << v.up << ' ' << v.levels.size(); int was = 0; for (int l : v.levels) { o << ' ' << l - was; was = l; } } return o.str(); }
inline Voices voices(std::istream& i) { size_t n = 0, m = 0; i >> n; Voices all(n); for (auto& v : all) { i >> v.length >> v.loop >> v.mode >> v.out >> v.rate >> v.first >> v.up >> m; int was = 0; for (size_t k = 0; k < m; ++k) { int d = 0; i >> d; v.levels.push_back(was += d); } } return all; }

struct Result { int voices = 0, steps = 0, longer = 0 /* ticks that the original stays longer at the end of a segment */; double worst = 0 /* units */; std::vector<std::string> wrong; int keyUp = 1 << 20 /* the step after which the original saw the key up, in the last note */; };
/** the original counts an attack in thousandths of its last level, so near the start its steps are large. loud: the largest level of the voice */
inline double apart(int a, int b, double loud) { double x = synth::levelUnits(a), y = synth::levelUnits(b), d = std::abs(x - y); return x < -18800 && y < -18800 ? 0 : d > 20 && std::abs(std::pow(10, x / 4000) - std::pow(10, y / 4000)) < .004 * std::pow(10, loud / 4000) ? 20 : d; }
/** compares what the new engine does for this note with the original */
inline void compare(const synth::Patch& patch, const Case& c, const Voices& original, Result& r) {
    using namespace synth; auto say = [&](const std::string& t) { r.wrong.push_back(c.name + ", key " + std::to_string(c.key) + ", velocity " + std::to_string(c.velocity) + ": " + t); };
    std::vector<Start> mine; auto& l = patch.layers.at(0); for (int s = 0; s < (l.stereo ? 2 : 1); ++s) if (auto x = patch.start(l, s, c.key, c.velocity); x.zone) mine.push_back(x);
    if (mine.size() != original.size()) { say(std::to_string(mine.size()) + " voices, not " + std::to_string(original.size())); return; }
    for (size_t n = 0; n < mine.size(); ++n) {
        auto& s = mine[n]; auto& v = original[n]; ++r.voices; double loud = LevelMin; for (int x : v.levels) loud = std::max(loud, levelUnits(x)); auto number = [&](const char* what, int got, int want) { if (got != want) say(std::string(what) + " " + std::to_string(got) + ", not " + std::to_string(want)); };
        number("pitch", rateCode(s.cents), v.rate); number("mode", int(s.range.mode), v.mode); number("output", l.pair << 7 | l.gain << 4 | (s.pan <= 0 ? 8 : 0) | std::abs(s.pan), v.out);
        if (s.range.mode != Playback::Noise) { number("length", int(s.range.end - s.range.start), v.length); number("loop", int(s.range.end - s.range.loop), v.loop); }
        // the key goes up between two steps, and the time that the original needs to see it is not the same each time
        double best = 0, least = 1e9; int at = 0, wantAt = 0, gotAt = 0, longer = 0, seen = 0;
        for (int late : { 0, 1, 2, -1, -2 }) {
            VoiceControl v2; v2.start(s.own, s.natural, v.rate / 32768., s.units + sideUnits(s.pan)); double sum = 0, worst = std::abs(levelUnits(v2.firstLevel()) - levelUnits(v.first)); int where = 0, a = v.first, b = v2.firstLevel(), stays = 0, early = 0; bool good = true;
            for (int i = 0; i + 2 < int(v.levels.size()) && good; ++i) {
                if (i > v.up + late && !s.rings) v2.release();
                auto off = [&](const VoiceControl& from, int steps) { auto x = from; int level = 0; for (int k = 0; k < steps; ++k) level = x.next().level; return level; };
                if (i % 2 == 0 && i + 1 < int(v.levels.size())) { auto x = v2; if (apart(off(v2, 2), v.levels[size_t(i) + 1], loud) > 8 && x.stay() && apart(off(x, 2), v.levels[size_t(i) + 1], loud) <= 8) { v2 = x; ++stays; } }
                int want = v.levels[size_t(i)], got = v2.next().level; if (want == CodeOff || got == CodeOff) { // one tick more or less at the end, where the sound is very soft
                    int left = 0; if (apart(want == CodeOff ? got : want, -32768, loud) == 0) { good = false; continue; } if (got == CodeOff) { for (int k = i; k < int(v.levels.size()) && v.levels[size_t(k)] != CodeOff; ++k) ++left; } else for (; left < 9 && off(v2, left) != CodeOff; ++left) {} early = left; if (left > 4) { worst = 99999; where = i; a = want; b = got; } good = false; continue; }
                sum += std::abs(levelUnits(want) - levelUnits(got)); double d = apart(want, got, loud); if (d > worst) { worst = d; where = i; a = want; b = got; }
            }
            if (double cost = worst + early + .01 * stays + .0001 * sum; cost < least) { least = cost; best = worst; at = where; wantAt = a; gotAt = b; longer = stays; seen = v.up + late; }
        }
        r.steps += int(v.levels.size()); r.longer += longer; r.keyUp = seen; r.worst = std::max(r.worst, best);
        if (best > 40) /* 0.2 dB */ { std::ostringstream o; o << "level at step " << at << " is " << levelUnits(gotAt) / 200 << " dB, not " << levelUnits(wantAt) / 200 << " dB; key up after step " << v.up << " of " << v.levels.size(); if (std::getenv("SHOW")) { o << "\n   "; for (int l : v.levels) o << ' ' << int(levelUnits(l)); o << "\n   "; VoiceControl x; x.start(s.own, s.natural, v.rate / 32768., s.units + sideUnits(s.pan)); for (int i = 0; i < int(v.levels.size()); ++i) { if (i > v.up) x.release(); o << ' ' << int(levelUnits(x.next().level)); } } say(o.str()); }
    }
}
}
