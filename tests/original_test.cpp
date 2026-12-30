// Compares the new engine (synth/) with the original system: the control values, and the sound. It needs your own ROM files.
// original_test <folder of the ROMs> <cache folder> [part of parts] [--write folder]
// With --functions, it compares only the DSP functions whose name has this text in it ("," is in all); with --effects, only the effects; with --controls, everything else.
// With --write, it stores what the original does with the programs and the short pieces that have a sound of the test, for synth_test.
#include <complex>
#include <fstream>
#include "library/library.h"
#include "player/chip_log.h"
#include "player/host.h"
#include "synth/synth.h"
#include "bands.h"
#include "effect_cases.h"
#include "synth_scenes.h"
#include "test.h"
using namespace kv; using player::ChipWrite;
namespace {
constexpr int Rate = 48000;
struct Take { std::vector<float> side[2]; };
void render(player::SoundEngine& e, double seconds, Take* to) {
    float b[2][48]; float* o[10] = { b[0], b[1] };
    for (int n = int(std::lround(seconds * 1000)); n > 0; --n) { e.render(o, 48); if (to) for (int s = 0; s < 2; ++s) to->side[s].insert(to->side[s].end(), b[s], b[s] + 48); }
}
void midi(player::SoundEngine& e, int a, int b, int c) { uint8_t m[] = { uint8_t(a), uint8_t(b), uint8_t(c) }; e.midi(m, (a & 0xf0) == 0xd0 ? 2 : 3); }

/** the voices of one note, from what the original wrote to its chips */
cases::Voices voicesOf(const std::vector<ChipWrite>& log, uint64_t keyUp) {
    std::map<uint32_t, int> now; std::map<int, cases::Voice> v; std::map<int, bool> on;
    auto level = [](int code) { return code >= 0x4000 ? code - 0x10000 : code; };
    for (auto& w : log) {
        uint32_t chip = w.address >> 16, a = w.address & 0xffff; if (w.address == ChipWrite::Effects || a >= 24 * 32) continue;
        now[w.address] = w.value; int n = int(a / 32), at = int(a & 31); auto word = [&](int voice, int reg) { uint32_t b = ChipWrite::Samples + uint32_t(voice * 32 + reg); return now[b] << 16 | now[b + 2]; };
        if (chip == ChipWrite::Samples >> 16 && at == 0x16 && (w.value & 1) && !on[n]) for (int k = n; k <= n + (w.value & 0x20 ? 1 : 0); ++k) { // a stereo layer starts two voices with one write
            auto& x = v[k]; uint32_t d = ChipWrite::Dsp2 + uint32_t(k * 32); on[k] = true; x.length = word(k, 4) - word(k, 0); x.loop = word(k, 4) - word(k, 8); x.mode = w.value >> 1 & 3; x.out = now[d + 0x16]; x.first = level(now[d + 0x12]); x.rate = now[ChipWrite::Samples + uint32_t(k * 32 + 0x12)]; x.rates = { x.rate }; x.levels = { level(now[d + 0x10]) }; if (!word(k, 4)) v.erase(k); }
        else if (chip == ChipWrite::Samples >> 16 && at == 0x12 && on[n] && v.count(n)) { if (v[n].levels.back() != synth::CodeOff) v[n].rates.push_back(w.value); }
        else if (chip == ChipWrite::Dsp2 >> 16 && at == 0x10 && on[n] && v.count(n)) { auto& x = v[n]; if (w.clock > keyUp && x.up == 1 << 20) x.up = int(x.levels.size()) - 1; if (x.levels.back() != synth::CodeOff) x.levels.push_back(level(w.value)); }
    }
    cases::Voices out; for (auto& [_, x] : v) out.push_back(x); return out;
}
/** what the original does with a short piece of music */
scenes::Tracks tracksOf(player::SoundEngine& original, std::vector<ChipWrite>& log, const scenes::Scene& s) {
    scenes::perform(original, s, [&](int ms) { render(original, .001 * ms, nullptr); }, [&] { log.clear(); }); scenes::Tracks o; std::map<uint32_t, int> now; std::map<int, size_t> on; auto level = [](int code) { return code >= 0x4000 ? code - 0x10000 : code; };
    for (auto& w : log) {
        uint32_t chip = w.address >> 16, a = w.address & 0xffff; if (w.address == ChipWrite::Effects || a >= 24 * 32) continue;
        double t = double(w.clock - log[0].clock) / 16000; int n = int(a / 32), at = int(a & 31); now[w.address] = w.value; auto end = [&](int k) { if (on.count(k)) { o[on[k]].end = std::min(o[on[k]].end, t); on.erase(k); } }; auto rate = [&](int k) { return now[ChipWrite::Samples + 0x12 + uint32_t(k) * 32]; };
        if (chip == ChipWrite::Samples >> 16 && at == 0x16) for (int k = n; k <= n + (w.value & 0x20 ? 1 : 0); ++k) { end(k); if (w.value & 1) { on[k] = o.size(); o.push_back({ t, double(s.length), { t }, { rate(k) }, { level(now[ChipWrite::Dsp2 + 0x12 + uint32_t(k) * 32]) } }); } }
        else if (on.count(n) && chip == ChipWrite::Dsp2 >> 16 && at == 0x10) { int l = level(w.value); if (l == synth::CodeOff) { end(n); continue; } auto& x = o[on[n]]; x.times.push_back(t); x.rates.push_back(rate(n)); x.levels.push_back(l); }
    }
    render(original, .4, nullptr); return o;
}
/** one note, with its controllers. All voices have played something without sources before it, because a new voice begins with what the last one left */
cases::Voices noteOf(player::SoundEngine& original, std::vector<ChipWrite>& log, const cases::Case& x) {
    for (int k : { 1, 74, 64 }) midi(original, 0xb0, k, 0);
    midi(original, 0xd0, 0, 0); midi(original, 0xe0, 0, 64); auto rest = cases::rest(); original.load(rest.program, rest.bank); render(original, .02, nullptr);
    for (int k = 0; k < 24; ++k) midi(original, 0x90, 40 + k, 1);
    render(original, .12, nullptr); for (int k = 0; k < 24; ++k) midi(original, 0x80, 40 + k, 1); render(original, .1, nullptr);
    original.load(x.program, x.bank); render(original, .25, nullptr); log.clear(); midi(original, 0x90, x.key, x.velocity);
    for (int t = 0; t < int(std::lround(x.held * 1000)); t += 10) { for (auto& e : x.events) if (e.ms == t) { if (e.controller == 128) midi(original, 0xe0, e.value, e.value); else if (e.controller == 129) midi(original, 0xd0, e.value, 0); else midi(original, 0xb0, e.controller, e.value); } render(original, .01, nullptr); }
    uint64_t up = log.empty() ? 0 : log.back().clock; midi(original, 0x80, x.key, 64); render(original, x.after, nullptr); auto o = voicesOf(log, up); midi(original, 0xb0, 120, 0); render(original, .1, nullptr); return o;
}

struct Difference { int hz = 0, louder = 0; size_t delay = 0; std::vector<double> bands[2] /* dB, of the original and the new engine */; double third = 0 /* dB, in the worst third of an octave, the one at so many Hz */, rest = 0 /* dB: what is left when one is taken from the other */; };
Difference difference(const Take& original, const Take& mine, size_t n) {
    Difference d; auto power = [](const std::vector<float>& v) { double e = 0; for (float x : v) e += double(x) * x; return e; }; double left = power(original.side[0]), right = power(original.side[1]); int s = left > right ? 0 : 1;
    auto &a = original.side[s], &b = mine.side[s]; size_t delay = 0; n = std::min(n, b.size() - 2400); double least = 1e99; // the original needs up to 40 ms for a note
    for (size_t x = 0; x < 2400; ++x) { double e = 0; for (size_t i = 0; i < n; i += i < 4800 ? 1 : 7) { double y = double(a[i + x]) - b[i]; e += y * y; } if (e < least) { least = e; delay = x; } } d.delay = delay; d.louder = s;
    double e = 0, all = 1e-12; for (size_t i = 0; i < n; ++i) { double y = double(a[i + delay]) - b[i]; e += y * y; all += double(a[i + delay]) * a[i + delay]; } d.rest = 10 * std::log10(e / all + 1e-12);
    double top = 0; for (int side : { s, 1 - s }) { auto x = bands::thirds(original.side[side], delay, n), y = bands::thirds(mine.side[side], 0, n); top = std::max(top, *std::max_element(x.begin(), x.end())); for (auto [v, to] : { std::pair{ &x, &d.bands[0] }, { &y, &d.bands[1] } }) for (double z : *v) to->push_back(10 * std::log10(std::max(z, top * 1e-4))); for (size_t i = 0; i < x.size(); ++i) if (x[i] > top * 1e-4) if (double e = std::abs(10 * std::log10((y[i] + 1e-15) / x[i])); e > d.third) { d.third = e; d.hz = int(1000 * std::exp2((double(i) - 17) / 3)); }
        if (std::getenv("SHOW")) { for (auto* v : { &x, &y }) { printf("   "); for (double z : *v) printf(" %.1f", 10 * std::log10(z + 1e-15)); printf("\n"); } } }
    return d;
}
}
int main(int c, char** v) {
    if (c < 3) { printf("original_test <folder of the ROMs> <cache folder> [part of parts] [--write folder]\n"); return 2; }
    int part = 0, parts = 1; std::string write, only; bool controlsOnly = false, effectsOnly = false; for (int i = 3; i < c; ++i) if (std::string(v[i]) == "--write" && i + 1 < c) write = v[++i]; else if (std::string(v[i]) == "--functions" && i + 1 < c) only = v[++i]; else if (std::string(v[i]) == "--controls") controlsOnly = true; else if (std::string(v[i]) == "--effects") effectsOnly = true; else if (i + 2 < c && std::string(v[i + 1]) == "of") { part = std::stoi(v[i]) - 1; parts = std::stoi(v[i + 2]); i += 2; }
    auto roms = player::findRoms(v[1]); auto versions = roms.versions(); if (std::count(versions.begin(), versions.end(), "3.87C-6.0")) roms.use("3.87C-6.0");
    auto cache = std::filesystem::path(v[2]) / ("factory-" + roms.version() + ".nv"); Bytes memory; if (std::filesystem::exists(cache)) memory = library::readFileBytes(cache); else { memory = player::factoryMemory(roms); std::filesystem::create_directories(v[2]); library::writeFileBytes(cache, memory); }
    auto factory = player::setupObjects(roms); auto rom = synth::sampleRom(roms.files()); auto original = player::makeK2000Engine(roms, memory), mine = synth::makeSynth(roms.files(), factory);
    std::vector<ChipWrite> log; auto record = [&](const ChipWrite& w) { log.push_back(w); }; player::recordChips(*original, record); for (auto* e : { original.get(), mine.get() }) { e->prepare(Rate); e->setVolume(1, 1); }

    if (effectsOnly || !write.empty()) {
        std::ofstream to; if (!write.empty()) to.open(write + "/synth_effects.txt"); player::recordChips(*original, {}); auto list = effects::cases(); effects::Score score; auto fresh = synth::makeSynth(); fresh->prepare(Rate); fresh->setVolume(1, 1);
        for (size_t i = 0; i < list.size(); ++i) if (int(i) % parts == part) { // the original needs time until nothing is left of the effect before
            auto a = effects::perform(*original, list[i], 1.4), b = effects::perform(*fresh, list[i], .4); effects::compare(score, list[i], a, b); if (to.is_open()) { for (double x : a) to << std::lround(x * 10) << ' '; to << '\n'; } }
        printf("%d effects; at most %.2f dB in a third of an octave, except %d of %d with a chorus or a flange\n", score.count, score.most, score.movingWrong, score.moving); ok("the effects are those of the original", !score.wrong && score.movingWrong * 10 <= score.moving);
        if (effectsOnly) return failures != 0; player::recordChips(*original, record);
    }
    std::vector<cases::Case> all; auto simple = [&](const std::string& name, int keymap, const Objects& bank) { cases::Case x; x.name = name; x.program = objects::program(200, keymap); x.program = prog::set(x.program, prog::Global, prog::field("effect", "wetDry"), 0); x.bank = bank; return x; };
    if (write.empty()) {
        std::mt19937 g(5); auto R = [&](int a, int b) { return int(g() % unsigned(b - a + 1)) + a; };
        for (int k = 24; k <= 108; k += 7) { auto x = simple("piano", 1, {}); x.key = k; x.velocity = 15 + k; x.held = .3 + .1 * R(0, 9); all.push_back(x); }
        auto organ = [&] { for (auto& [h, o] : factory) if (hashType(h) == Keymap_ && hashID(h) < 200 && o->name.find("Organ") != std::string::npos) return hashID(h); return 1; }(); printf("organ: keymap %d\n", organ);
        for (int k = 24; k <= 108; k += 7) { auto x = simple("organ", organ, {}); x.key = k; x.velocity = 100; x.held = .3 + .1 * R(0, 9); all.push_back(x); }
        std::vector<int> keymaps; for (auto& [h, o] : factory) if (hashType(h) == Keymap_ && hashID(h) < 200) keymaps.push_back(hashID(h));
        for (int i = 0; i < 40; ++i) { int id = keymaps[g() % keymaps.size()]; auto x = simple("keymap " + std::to_string(id), id, {}); x.key = R(24, 100); x.velocity = R(1, 127); x.held = .2 + .1 * R(0, 9); if (i % 3 == 0) x.program = prog::set(x.program, 0, prog::field("keymap", "altSwitch"), 127); all.push_back(x); }
    }
    for (int i = 0; i < 80; ++i) all.push_back(cases::random(i));
    if (!only.empty()) all.clear();

    cases::Result r; double third = 0; int sounds = 0, close = 0, bad = 0; std::ofstream out; std::ofstream controls, pieces; if (!write.empty()) { out.open(write + "/synth_voices.txt"); controls.open(write + "/synth_controls.txt"); pieces.open(write + "/synth_scenes.txt"); } size_t shown = 0;
    for (size_t i = 0; i < all.size(); ++i) if (int(i) % parts == part) {
        auto& x = all[i]; auto a = original->load(x.program, x.bank), b = mine->load(x.program, x.bank); for (auto& t : a.problems) printf("the original: %s\n", t.c_str()); for (auto& t : b.problems) printf("the new one: %s\n", t.c_str());
        std::vector<std::string> problems; auto patch = synth::makePatch(*x.program, x.bank, factory, rom, problems); render(*original, .3, nullptr); log.clear(); Take one, two;
        midi(*original, 0x90, x.key, x.velocity); render(*original, x.held, &one); uint64_t up = log.empty() ? 0 : log.back().clock; midi(*original, 0x80, x.key, 64); render(*original, x.after, &one); auto voices = voicesOf(log, up);
        if (out) out << text(voices) << '\n';
        int longer = r.longer; compare(*patch, x, voices, r); for (; shown < r.wrong.size(); ++shown) printf("  %s\n", r.wrong[shown].c_str());
        if (write.empty() && !voices.empty()) {
            double held = r.keyUp > 9999 ? x.held : .01 * r.keyUp + .005; midi(*mine, 0x90, x.key, x.velocity); render(*mine, held, &two); midi(*mine, 0x80, x.key, 64); render(*mine, x.held + x.after - held, &two); // the original sees it with the next tick
            // The tests of the control values see when the original stops a voice, which is up to 20 ms later each time. So of the random programs,
            // which stop with a click, only the part until then is compared
            auto d = difference(one, two, x.name.compare(0, 6, "random") ? two.side[0].size() : std::max<size_t>(4800, size_t(held * Rate))); ++sounds; close += d.rest < -40; bool random = !x.name.compare(0, 6, "random"); float peak = 0; for (auto& side : one.side) for (float y : side) peak = std::max(peak, std::abs(y));
            // A segment that is longer in the original, and a sound that is 80 dB down, say nothing about the sound part; and when the difference for a random program is 30 dB below the sound, only its quiet edges are not the same
            bool counts = longer == r.longer && peak > 1e-4f && (!random || d.rest > -30), good = !counts || d.third <= (random ? .6 : .5); if (counts) third = std::max(third, d.third); bad += !good;
            if (!good) printf("  %s, key %d: %.2f dB in one third of an octave, %.1f dB left\n", x.name.c_str(), x.key, d.third, d.rest); }
        for (auto* e : { original.get(), mine.get() }) midi(*e, 0xb0, 120, 0);
        render(*original, .2, nullptr); render(*mine, 1, nullptr); // until the filter that removes the direct current is quiet too
    }
    if (write.empty() && !controlsOnly) { // the sound of each DSP function
        auto list = cases::functions(); int wrong = 0, count = 0; double most = 0;
        for (size_t i = 0; i < list.size(); ++i) if (int(i) % parts == part) {
            auto& x = list[i]; if (x.name.find(only) == std::string::npos) continue;
            std::unique_ptr<player::SoundEngine> fresh; Take one, two; Difference d;
            auto take = [&](player::SoundEngine& e) { Take t; midi(e, 0x90, x.key, 100); if (&e != original.get()) render(e, .001, nullptr); /* the delay of its effect: it must not begin after the original */ render(e, x.held, &t); midi(e, 0x80, x.key, 64); render(e, .1, &t); midi(e, 0xb0, 120, 0); return t; };
            for (bool restart : { false, true }) { // the original is slow to start again, so only if something is not the same: an oscillator or a filter begins with what the last note left in the same place
                if (restart) player::recordChips(*original, [](const ChipWrite&) {});
                for (auto& t : original->load(x.program, x.bank).problems) printf("%s\n", t.c_str());
                render(*original, restart ? .6 : .3, nullptr); fresh = synth::makeSynth(); fresh->prepare(Rate); fresh->setVolume(1, 1); fresh->load(x.program, x.bank); one = take(*original); two = take(*fresh);
                d = difference(one, two, size_t(x.held * Rate) - 2400); if (d.third <= .5) break;
            }
            if (auto* f = std::getenv("DUMP")) { std::ofstream o(f, std::ios::binary); for (auto* t : { &one, &two }) o.write(reinterpret_cast<const char*>(t->side[0].data()), 4 * 14000); }
            // An oscillator goes on from the last note, so two notes of the original are not the same either. Then the new engine has to be within what several notes give
            if (auto low = d, high = d; d.third > .5) {
                for (int again = 1; again < 9 && d.third > .5; ++again) {
                    for (auto* e : { original.get(), fresh.get() }) render(*e, .3 + .001 * (again * 7 % 9), nullptr);
                    auto more = difference(one = take(*original), two = take(*fresh), size_t(x.held * Rate) - 2400); d.third = 0;
                    for (size_t i = 0; i < more.bands[0].size(); ++i) { for (int e : { 0, 1 }) { low.bands[e][i] = std::min(low.bands[e][i], more.bands[e][i]); high.bands[e][i] = std::max(high.bands[e][i], more.bands[e][i]); }
                        if (double gap = std::max(low.bands[1][i] - high.bands[0][i], low.bands[0][i] - high.bands[1][i]); gap > d.third) { d.third = gap; d.hz = int(1000 * std::exp2((double(i % 31) - 17) / 3)); } }
                }
            }
            ++count; most = std::max(most, d.third); if (d.third > .5) { ++wrong; printf("  %s: %.2f dB in the third of an octave at %d Hz, %.1f dB left\n", x.name.c_str(), d.third, d.hz, d.rest); }
        }
        printf("%d DSP functions and settings; at most %.2f dB in a third of an octave\n", count, most); same("the DSP functions are those of the original", wrong, 0);
    }
    if (!only.empty()) return failures != 0;
    player::recordChips(*original, record); int differs = 0, programs = 0; for (int i = 0; i < cases::Controlled; ++i) if (i % parts == part) { // programs with all kinds of sources
        auto x = cases::controlled(i); auto voices = noteOf(*original, log, x); if (controls.is_open()) controls << text(voices) << '\n'; std::vector<std::string> problems; auto patch = synth::makePatch(*x.program, x.bank, factory, rom, problems); cases::Result one; compare(*patch, x, voices, one); ++programs; differs += !one.wrong.empty(); for (auto& w : one.wrong) printf("  %s\n", w.c_str()); }
    printf("%d programs with sources; %d of them differ\n", programs, differs); ok("the sources are those of the original", differs * 100 <= programs * (parts > 1 ? 2 : 1) * cases::MayDiffer) /* a part has few of them */;
    { scenes::Mine mine; auto list = scenes::chosen(); int wrong = 0, count = 0; for (size_t i = 0; i < list.size(); ++i) if (int(i) % parts == part) { ++count;
        auto& s = list[i]; auto a = tracksOf(*original, log, s), b = mine.play(s); scenes::align(a, b, s.length); if (pieces.is_open()) pieces << text(scenes::third(a)) << '\n'; if (auto why = compare(s, a, b); !why.empty()) { ++wrong; printf("  %s: %s\n", s.name.c_str(), why.c_str()); } }
      printf("%d short pieces\n", count); same("layers, pedals and mono mode are those of the original", wrong, 0); }
    printf("%d voices, %d steps; the largest difference of a level is %.3f dB; %d segments are 20 ms longer in the original\n", r.voices, r.steps, r.worst / 200, r.longer);
    ok("the control values are those of the original", r.wrong.empty()); if (write.empty()) { printf("%d notes; at most %.2f dB in a third of an octave; for %d of them, the difference is more than 40 dB below the sound\n", sounds, third, close); ok("the sound is that of the original", bad == 0); }
    if (!write.empty()) { // some of the functions for synth_test: the range of each third of an octave over a few notes, in tenths of a dB. No sound is written
        std::ofstream to(write + "/synth_functions.txt"); auto list = cases::functions(); player::recordChips(*original, [](const ChipWrite&) {});
        for (size_t i = 0; i < list.size(); i += cases::FunctionStep) {
            auto& x = list[i]; std::vector<double> low, high; original->load(x.program, x.bank); mine->load(x.program, x.bank); render(*original, .5, nullptr); int louder = 0;
            for (int n = 0; n < 8; ++n) {
                Take t[2]; for (int k : { 0, 1 }) { auto& e = k ? *mine : *original; midi(e, 0x90, x.key, 100); render(e, x.held, &t[k]); midi(e, 0x80, x.key, 64); render(e, .1, &t[k]); midi(e, 0xb0, 120, 0); render(e, .25 + .0373 * (n * 7 % 9), nullptr); }
                size_t count = size_t(x.held * Rate) - 2400; auto d = difference(t[0], t[1], count); if (!n) louder = d.louder; auto b = bands::ofBoth(t[0].side[louder], t[0].side[1 - louder], d.delay, count);
                if (!n) low = high = b; else for (size_t k = 0; k < b.size(); ++k) { low[k] = std::min(low[k], b[k]); high[k] = std::max(high[k], b[k]); }
            }
            double range = 0; for (size_t k = 0; k < low.size(); ++k) range = std::max(range, high[k] - low[k]);
            if (range > 2) continue; // it depends on the phase of an oscillator: only the comparison above tells something about it
            to << i << ' ' << louder; for (size_t k = 0; k < low.size(); ++k) to << ' ' << std::lround(low[k] * 10) << ' ' << std::lround((high[k] - low[k]) * 10); to << '\n';
        }
    }
    return failures != 0;
}
