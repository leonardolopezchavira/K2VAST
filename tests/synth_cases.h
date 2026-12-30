// Notes to compare the new engine (synth/) with the original system: programs with random settings, one after the other from a
// number, and what the original system sent to its sound chips for them. Used by original_test.cpp (which records them, with your
// own ROM files) and synth_test.cpp (which reads the recorded values, so that it needs no ROM).
#pragma once
#include <algorithm>
#include <random>
#include <sstream>
#include "objects.h"
#include "synth/voice_control.h"

namespace cases {
using namespace kv;
struct Event { int ms = 0, controller = 1 /* 128: the wheel, 129: pressure */, value = 0; };
struct Case { std::string name; prog::Ptr program; Objects bank; int key = 60, velocity = 100; double held = .5, after = .3; std::vector<Event> events; /* ms: 10 more than a multiple of 20, from the note on, because the original looks every 20 ms */ };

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

constexpr int Controlled = 60, MayDiffer = 25; // so many of these programs, and so many percent of them can differ: a small difference in time or in the rounding grows in a chain of sources
/** a program with all kinds of control sources: LFOs, ASRs, FUNs, all envelopes and their control, on the pitch and on the level */
inline Case controlled(int number) {
    std::mt19937 g(uint32_t(number) * 104729u + 3); auto R = [&](int a, int b) { return int(g() % unsigned(b - a + 1)) + a; };
    Case c = random(number + 5000); c.name = "controlled " + std::to_string(number); auto p = c.program; auto put = [&](const prog::Field& f, int v) { p = prog::set(p, 0, f, v); }; auto set = [&](const char* group, const char* id, int v) { put(prog::field(group, id), v); };
    auto raw = [&](const std::string& scale, double from, double to) { auto& s = prog::scale(scale); for (;;) { int r = R(s.min, s.max); auto v = s.num(r); if (v && *v >= from && *v <= to && std::find(s.skip.begin(), s.skip.end(), r) == s.skip.end()) return r; } };
    // without what takes part of a cent or a unit
    set("pitch", "fineHz", 0); set("pitch", "keyTrack", R(-8, 8)); set("pitch", "coarse", R(-20, -8)); set("keymap", "playback", 0); set("keymap", "stereo", 0); set("keymap", "altSwitch", 0); c.velocity = R(1, 127); c.key = R(40, 80); c.held = .02 * R(20, 60); c.after = .3;
    static const std::vector<int> outer{ 1, 1, 35, 33, 36, 37, 64, 74, 98, 99, 100, 101, 105, 106, 107, 96, 97, 125, 126, 123, 127, 128, 150, 180, 192, 210, 230 }, own{ 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122 };
    auto source = [&] { return R(0, 2) ? own[size_t(R(0, int(own.size()) - 1))] : outer[size_t(R(0, int(outer.size()) - 1))]; };
    static const std::vector<int> functions{ 1, 2, 3, 4, 5, 6, 9, 10, 13, 16, 17, 18, 19, 20, 22, 23, 25, 27, 29, 31, 32, 33, 35, 36, 37, 39, 41, 42, 43, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 61, 62, 63, 64, 65, 66, 67, 68, 69 }, shapes{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 34, 35, 38, 39 };
    for (auto& m : prog::modulators(false)) for (auto& f : m.fields) {
        if (f.id == "fun") put(f, functions[size_t(R(0, 3) ? R(0, int(functions.size()) - 1) : 0)]); else if (f.id == "shape") put(f, shapes[size_t(R(0, int(shapes.size()) - 1))]);
        else if (f.id == "minRate" || f.id == "maxRate") put(f, raw("lfoRate", .1, 12)); else if (f.id == "phase") put(f, R(0, 3)); else if (f.id == "mode") put(f, R(0, 2)); else if (f.id == "delay" || f.id == "attack" || f.id == "release") put(f, R(0, 1) ? raw("time", .02, .4) : 0); else put(f, R(0, 3) || f.id != "rateCtl" ? source() : 0);
    }
    for (int tag : { prog::ENV2, prog::ENV3 }) { auto& e = prog::envelope(tag); for (auto& x : e.points) { if (x.level) put(*x.level, R(-100, 100)); put(x.time, R(0, 3) ? raw("time", .02, .4) : 0); } if (R(0, 1)) { put(e.loop, R(1, 3)); put(e.count, R(0, 4)); } }
    if (R(0, 2) == 0) for (auto& group : prog::envctlGroups()) for (auto& f : group.fields) put(f, f.kind == prog::Kind::Source ? source() : R(0, 1) ? raw("envScale", .4, 2.5) : 0);
    set("pitch", "src1", source()); set("pitch", "depth", raw("ct", -1200, 1200)); if (R(0, 1)) { set("pitch", "src2", source()); set("pitch", "depthCtl", source()); set("pitch", "minDepth", raw("ct", -600, 600)); set("pitch", "maxDepth", raw("ct", -600, 600)); }
    auto page = prog::inputFields(4, "AMP"); put(page[3], source()); put(page[4], R(-20, 6)); if (R(0, 1)) { put(page[5], source()); put(page[6], source()); put(page[7], R(-15, 5)); put(page[8], R(-15, 5)); } if (R(0, 2) == 0) { set("crossfade", "xfade", source()); set("crossfade", "xfadeSense", R(0, 1)); }
    for (const char* v : { "vtrig1", "vtrig2" }) set("vtrig", v, R(0, 7));
    set("vtrig", "vtrigSense1", R(0, 1)); set("playing", "bendMode", R(0, 1)); p = prog::set(p, prog::Global, prog::field("common", "bendRange"), raw("ct", -400, 400));
    for (int i = R(0, 6), ms = 10; i > 0; --i) { ms += 20 * R(1, 12); if (ms < c.held * 1000 - 30) c.events.push_back({ ms, std::array{ 1, 1, 74, 128, 129 }[size_t(R(0, 4))], R(0, 2) ? R(0, 127) : R(0, 1) * 127 }); }
    c.bank.erase(c.program->hash); c.program = p; c.bank[p->hash] = p; return c;
}
/** synth_test compares one of so many of them with the numbers in data/synth_functions.txt */
constexpr size_t FunctionStep = 7;
/** each function in each algorithm that allows it, with low, middle and high settings. The sound is a saw of 100 Hz, with harmonics in each third of an octave */
inline std::vector<Case> functions() {
    std::vector<int16_t> saw; for (int i = 0; i < 44100; ++i) saw.push_back(int16_t((i % 441 - 220) * 100)); auto bank = objects::bank({ audio::build("Saw", { saw }, 44100, {})->withHash(makeHash(200, Sample_)), objects::keys(200, 200) });
    static const std::map<std::string, std::array<int, 3>> settings{ { "AMP", { -12, 0, 6 } }, { "FRQ", { -12, 24, 60 } }, { "AMT", { 6, 40, 120 } }, { "DRV", { -20, 0, 20 } }, { "EVN", { -20, -10, 0 } }, { "ODD", { 0, -10, -20 } }, { "DEP", { -20, -6, 6 } }, { "WRP", { -100, -40, 0 } },
        { "PWM", { 10, 50, 85 } }, { "RES", { -20, 12, 40 } }, { "WID", { 20, 70, 110 } }, { "PCH", { -24, 0, 24 } }, { "LF", { 2, 3, 4 } }, { "POS", { -60, 0, 60 } }, { "XFD", { -50, 0, 50 } }, { "SEP", { -12, 0, 12 } } };
    std::vector<Case> all;
    for (int a = 1; a <= 31; ++a) {
        auto plain = prog::setAlgorithm(objects::program(200, 200), 0, a); plain = prog::set(plain, prog::Global, prog::field("effect", "wetDry"), 0); plain = prog::set(plain, 0, prog::ampModeField(), 0);
        { auto& e = prog::envelope(prog::AMPENV); for (auto& x : e.points) { if (x.level) plain = prog::set(plain, 0, *x.level, 100); plain = prog::set(plain, 0, x.time, 0); } }
        for (int block = 1; block <= 4; ++block) for (auto& b : prog::blocks(*plain, 0)) if (b.block == block && (b.choices.size() > 1 || block == 1)) for (int code : b.choices) {
            if (a == 19 && (code == 60 || code == 61)) continue; // without one of its two functions, this algorithm does something else in the original. No factory program does that
            auto p = prog::setFunction(plain, 0, block, code); if (a == 19 && block < 3) p = prog::setFunction(p, 0, 3 - block, block == 1 ? 68 : 69);
            for (int s = 0; s < 3; ++s) {
                Case c; auto q = p; for (auto& y : prog::blocks(*p, 0)) for (auto& page : y.pages) { auto f = prog::inputFields(page.block, page.page); q = prog::set(q, 0, f[0], page.page == "AMP" && page.block == 4 ? -6 : settings.at(page.page)[size_t(y.block == block ? s : 1)]); for (auto& x : f) if (x.id == "velTrack") q = prog::set(q, 0, x, 0); }
                c.name = "algorithm " + std::to_string(a) + ", " + prog::functionName(code) + " (" + std::to_string(code) + "), " + (s == 0 ? "low" : s == 1 ? "middle" : "high"); c.program = q; c.bank = bank; c.bank[q->hash] = q; c.held = .25; c.after = .02; all.push_back(c);
            }
        }
    }
    return all;
}
/** all sources and envelopes at 0, to have the same start each time: a voice of the original begins with what the voice before it left */
inline Case rest() { Case c = random(0); auto p = objects::program(200, 200); p = prog::set(p, prog::Global, prog::field("effect", "wetDry"), 0); for (auto& m : prog::modulators(false)) for (auto& f : m.fields) p = prog::set(p, 0, f, 0); c.bank.erase(c.program->hash); c.program = p; c.bank[p->hash] = p; return c; }

/** one voice of the original: the numbers for its chips, and its level code every 10 ms. up: the step after which the key was up */
struct Voice { int length = 0, loop = 0, mode = 0, out = 0, rate = 0, first = 0, up = 1 << 20; std::vector<int> levels, rates /* only for controlled() */; };
using Voices = std::vector<Voice>;
inline std::string text(const Voices& all) { std::ostringstream o; o << all.size(); for (auto& v : all) { o << "  " << v.length << ' ' << v.loop << ' ' << v.mode << ' ' << v.out << ' ' << v.rate << ' ' << v.first << ' ' << v.up << ' ' << v.levels.size(); int was = 0; for (int l : v.levels) { o << ' ' << l - was; was = l; } o << ' ' << v.rates.size(); was = 0; for (int l : v.rates) { o << ' ' << l - was; was = l; } } return o.str(); }
inline Voices voices(std::istream& i) { size_t n = 0, m = 0; i >> n; Voices all(n); for (auto& v : all) { i >> v.length >> v.loop >> v.mode >> v.out >> v.rate >> v.first >> v.up >> m; int was = 0; for (size_t k = 0; k < m; ++k) { int d = 0; i >> d; v.levels.push_back(was += d); } i >> m; was = 0; for (size_t k = 0; k < m; ++k) { int d = 0; i >> d; v.rates.push_back(was += d); } } return all; }

struct Result { int voices = 0, steps = 0, longer = 0 /* ticks that the original stays longer at the end of a segment */; double worst = 0 /* units */; std::vector<std::string> wrong; int keyUp = 1 << 20 /* the step after which the original saw the key up, in the last note */; };
/** the original counts an attack in thousandths of its last level, so near the start its steps are large. loud: the largest level of the voice */
inline double apart(int a, int b, double loud) { double x = synth::levelUnits(a), y = synth::levelUnits(b), d = std::abs(x - y); return x < -18800 && y < -18800 ? 0 : d > 20 && std::abs(std::pow(10, x / 4000) - std::pow(10, y / 4000)) < .006 * std::pow(10, loud / 4000) ? 20 : d; }
/** compares what the new engine does for this note with the original */
/** near: so many cents of difference are allowed */
inline void compare(const synth::Patch& patch, const Case& c, const Voices& original, Result& r, double near = 1.5) {
    using namespace synth; auto say = [&](const std::string& t) { r.wrong.push_back(c.name + ", key " + std::to_string(c.key) + ", velocity " + std::to_string(c.velocity) + ": " + t); };
    std::vector<Start> mine; auto& l = patch.layers.at(0); Channel begin; begin.noteOn(c.key, c.velocity); for (int i = 0; i < 60; ++i) begin.next(0);
    SharedControl sharing; sharing.start(patch, begin);
    for (int s = 0; s < (l.stereo ? 2 : 1); ++s) if (auto x = patch.start(l, s, c.key, c.velocity, sourceAtStart(l, begin.values, l.altSource, c.key, c.velocity) >= .5); x.zone && x.zone->size) mine.push_back(x); // a voice without a sample is not in the list of the original's voices
    begin.values[size_t(src::ChanCount)] = float(double(mine.size()) / 24); // the note counts at once
    auto fresh = [&](const Start& s) { VoiceControl v; v.start(patch, l, s, begin.values, c.key, c.velocity, c.key, 1); return v; };
    if (mine.empty() && original.size() == 1 && original[0].length <= 2) return; // for the sample "Silence", the original starts a voice that has no sound
    if (mine.size() != original.size()) { say(std::to_string(mine.size()) + " voices, not " + std::to_string(original.size())); return; }
    for (size_t n = 0; n < mine.size(); ++n) {
        auto& s = mine[n]; auto& v = original[n]; ++r.voices; double loud = LevelMin; for (int x : v.levels) loud = std::max(loud, levelUnits(x)); auto number = [&](const char* what, int got, int want) { if (got != want) say(std::string(what) + " " + std::to_string(got) + ", not " + std::to_string(want)); };
        number("mode", int(s.range.mode), v.mode); number("output", l.out.pair << 7 | l.out.gain << 4 | (s.pan <= 0 ? 8 : 0) | std::abs(s.pan), v.out);
        if (s.range.mode != Playback::Noise) { number("length", int(s.range.end - s.range.start), v.length); number("loop", int(s.range.end - s.range.loop), v.loop); }
        // the first levels of the original can have what the voice before it left in the ASRs, LFOs, FUNs and envelopes
        bool old = false; for (int x : { l.fade, l.controls[3].page.moves.source, l.controls[3].page.moves.second, l.controls[3].page.moves.control }) old |= x >= src::Asr1 && x <= src::LoopState;
        // the key goes up between two steps, and the time that the original needs to see it is not the same each time
        double best = 0, least = 1e9; int firstWrong = 0, at = 0, gotRate = 0, wantRate = 0, wantAt = 0, gotAt = 0, longer = 0, seen = 0;
        bool bends = false; for (auto& e : c.events) bends |= e.controller >= 128;
        // the wheel and the pressure go on in steps of 20 ms of their own, which begin at another time for each note; so does the time at which a controller comes
        // With Globals on, the common modulators run since the program was chosen: the first round finds the place where they are
        const Channel atFirst = begin; const SharedControl sharedFirst = sharing; auto ahead = [&](int ticks) { begin = atFirst; sharing = sharedFirst; for (int i = 0; i < ticks; ++i) sharing.next(patch, begin); }; int bestAhead = 0, quiet = 60; for (auto& e : c.events) quiet = std::min(quiet, e.ms / 10);
        for (int round = patch.shares ? -128 : 0; round <= 0; ++round, round == 0 ? (ahead(bestAhead), void(least = 1e9)) : patch.shares ? ahead(round + 128) : void())
        for (int shift : { 1, 0, 2, -1 }) if (round == 0 || shift == 1) if (shift == 1 || !c.events.empty()) for (int slip : { 0, 1, 2, -1, -2 }) for (int press : { 0, 1, 2, -1, -2 }) if ((!slip && !press) || (bends && !round)) for (int late : { 0, 1, 2, -1, -2 }) for (int off : { 0, 2 }) /* so many steps before the voice, the channel sees the key up */ if (least > (c.events.empty() && !patch.shares ? .5 : 12) && (!round || (!late && !off))) {
            auto comes = [&](Channel& channel, SharedControl& common, int i) { // what happens before a step
                for (auto& e : c.events) if (e.ms / 10 + shift + (e.controller == 128 ? 2 * slip : e.controller == 129 ? 2 * press : 0) == i) { if (e.controller == 128) channel.wheel(e.value << 7 | e.value); else if (e.controller == 129) channel.pressure(e.value); else channel.controller(e.controller, e.value); }
                if (i & 1) { channel.next(int(mine.size())); common.next(patch, channel); } };
            VoiceControl v2 = fresh(s); Channel channel = begin; SharedControl common = sharing; double sum = 0, worst = old ? 0 : std::abs(levelUnits(v2.firstLevel()) - levelUnits(v.first)); int where = 0, rateGot = 0, rateWant = 0, a = v.first, b = v2.firstLevel(), stays = 0, early = 0; bool good = true, rates = !v.rates.empty();
            auto levelAt = [&](int i) { return i < int(v.levels.size()) ? v.levels[size_t(i)] : CodeOff; }; auto cents = [&](int got, int i) { return !rates || i + 1 >= int(v.rates.size()) ? 0. : std::max(0., 1200 * std::abs(std::log2(double(got) / v.rates[size_t(i) + 1])) - near); };
            for (int i = 0; i + 2 < (round ? std::min(quiet, int(v.levels.size())) : int(v.levels.size())) && good; ++i) {
                if (i > v.up + late) v2.keyUp(64);
                if (i == v.up + late + 1 - off) channel.noteOff(c.key);
                comes(channel, common, i);
                if (v2.beforeTick()) { // some segments of the original are one tick longer. This finds out which
                    auto far = [&](VoiceControl x) { Channel later = channel; SharedControl shared = common; x.next(later); comes(later, shared, i + 1); auto one = x.next(later); comes(later, shared, i + 2); auto two = x.next(later); return std::max(two.level() == CodeOff || levelAt(i + 2) == CodeOff ? 0 : apart(two.level(), levelAt(i + 2), loud), 4 * cents(one.rate, i + 1)); };
                    if (double least = far(v2); least > 8) { int best = 0; for (int which = 1; which < 8; ++which) { auto x = v2; if (!x.stay(which)) continue; if (double d = far(x); d < least - 1) { least = d; best = which; } } if (best) { v2.stay(best); ++stays; } }
                }
                auto step = v2.next(channel); int want = v.levels[size_t(i)], got = step.level(); if (want == CodeOff || got == CodeOff) { // one tick more or less at the end, where the sound is very soft
                    int left = 0; if (apart(want == CodeOff ? got : want, -32768, loud) == 0) { good = false; continue; } auto off = [&](int steps) { auto x = v2; int level = 0; for (int k = 0; k < steps; ++k) level = x.next(channel).level(); return level; };
                    if (got == CodeOff) { for (int k = i; k < int(v.levels.size()) && v.levels[size_t(k)] != CodeOff; ++k) ++left; } else for (; left < 9 && off(left) != CodeOff; ++left) {} early = left; if (left > 4) { worst = 99999; where = i; a = want; b = got; } good = false; continue; }
                sum += std::abs(levelUnits(want) - levelUnits(got)); if (round && rates && i + 1 < int(v.rates.size())) sum += 40000 * std::abs(std::log2(double(step.rate) / v.rates[size_t(i) + 1])); // The common modulators have a clock of their own, so what they do can come one tick earlier or later
                int rate = step.rate; if (patch.shares && !round) { auto near = [&](int x, const std::vector<int>& all, int at) { int lo = x, hi = x; bool first = true; for (int k = std::max(0, at - 2); k <= at + 2 && k < int(all.size()); ++k) if (int y = all[size_t(k)]; y != CodeOff) { lo = first ? y : std::min(lo, y); hi = first ? y : std::max(hi, y); first = false; } return std::clamp(x, lo, hi); };
                    int l = near(got, v.levels, i); if (l == got) want = got; else want = l; if (rates) { int r = near(rate, v.rates, i + 1); rate = i + 1 < int(v.rates.size()) ? int(std::lround(double(rate) / r * v.rates[size_t(i) + 1])) : rate; } }
                double d = i < 4 && old ? 0 : apart(want, got, loud); int rated = 0; if (double x = 40 * cents(rate, i); x > d) { d = x; rated = rate; } if (d > worst) { rateGot = rated; rateWant = rated ? v.rates[size_t(i) + 1] : 0; worst = d; where = i; a = want; b = got; if (d > 40 && !firstWrong) firstWrong = i; }
            }
            if (double cost = round ? sum : worst + early + .01 * stays + .0001 * sum; cost < least) { least = cost; best = worst; at = where; gotRate = rateGot; wantRate = rateWant; wantAt = a; gotAt = b; longer = stays; seen = v.up + late; if (round) bestAhead = round + 128; }
        }
        if (int first = fresh(s).firstRate(); v.rates.empty() || 1200 * std::abs(std::log2(double(first) / v.rate)) > near) number("pitch", first, v.rate);
        r.steps += int(v.levels.size()); r.longer += longer; r.keyUp = seen; r.worst = std::max(r.worst, best);
        if (best > 40) /* 0.2 dB */ { std::ostringstream o; if (gotRate) o << "rate at step " << at << " is " << 1200 * std::log2(double(gotRate) / wantRate) << " cents off; "; o << "level at step " << at << " is " << levelUnits(gotAt) / 200 << " dB, not " << levelUnits(wantAt) / 200 << " dB; key up after step " << v.up << " of " << v.levels.size(); if (std::getenv("SHOW")) { o << " (first wrong " << firstWrong << ")\n   "; auto cents = [](int code) { return int(1200 * std::log2(code / 32768.)); }; for (int l : v.levels) o << ' ' << int(levelUnits(l)); if (!v.rates.empty()) { o << "\n   rates"; for (int x : v.rates) o << ' ' << cents(x); } VoiceControl x = fresh(s); Channel channel = begin; SharedControl common = sharing; std::ostringstream rates; rates << "\n   rates " << cents(x.firstRate()); o << "\n   ";
            for (int i = 0; i < int(v.levels.size()); ++i) { if (i > v.up) { x.keyUp(64); channel.noteOff(c.key); } for (auto& e : c.events) if (e.ms / 10 + 1 == i) { if (e.controller == 128) channel.wheel(e.value << 7 | e.value); else if (e.controller == 129) channel.pressure(e.value); else channel.controller(e.controller, e.value); } if (i & 1) { channel.next(int(mine.size())); common.next(patch, channel); } auto z = x.next(channel); o << ' ' << int(levelUnits(z.level())); rates << ' ' << cents(z.rate); } o << rates.str(); } say(o.str()); }
    }
}
}
