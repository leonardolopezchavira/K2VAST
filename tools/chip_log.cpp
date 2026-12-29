// What the original system writes to its sound chips while a sound plays, for the work on the new engine.
//   chip_log <folder with ROM files> <folder for the factory memory> <p or s><number> <output.csv> [key velocity seconds]
//   chip_log <folder with ROM files> <folder for the factory memory> check     tests the recorder itself
//   chip_log <folder with ROM files> <folder for the factory memory> load [p<number>]     the time that 24 voices take
// The sounds are those of the setup ROM. The output comes from your own ROM files: keep it for yourself.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include "core/program.h"
#include "library/library.h"
#include "player/chip_log.h"
#include "player/host.h"
using namespace kv; using player::ChipWrite; namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
static double seconds(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }
static void render(player::SoundEngine& e, double s) { static float b[2][240]; float* out[10] = { b[0], b[1] }; for (int n = int(s * 200); n > 0; --n) e.render(out, 240); }
static void note(player::SoundEngine& e, int key, int velocity) { uint8_t m[] = { uint8_t(velocity ? 0x90 : 0x80), uint8_t(key), uint8_t(velocity ? velocity : 64) }; e.midi(m, 3); }
static const char* chipName(uint32_t a) { return a == ChipWrite::Effects ? "effects" : a < ChipWrite::Dsp1 ? "sample" : a < ChipWrite::Dsp2 ? "dsp1" : "dsp2"; }

/** the voices that the system writes to, which are those that sound */
static std::set<int> voices(const std::vector<ChipWrite>& log, uint64_t from) { std::set<int> v; for (auto& w : log) if (w.clock >= from && w.address >= ChipWrite::Dsp1 && (w.address & 0xFFFF) < 0x300) v.insert(int(w.address & 0xFFFF) >> 5); return v; }

static int check(player::SoundEngine& e, const ObjectPtr& sound) {
    std::vector<ChipWrite> log; player::recordChips(e, [&](const ChipWrite& w) { log.push_back(w); }); auto r = e.load(sound, {}); if (!r.ok) throw Error("The sound does not load.");
    note(e, 60, 100); render(e, .5); note(e, 64, 80); note(e, 67, 80); render(e, 1); size_t sounding = log.size(); note(e, 60, 0); render(e, .5); int wrong = 0;
    auto test = [&](const char* what, bool good) { printf("  %s %s\n", good ? "ok  " : "FAIL", what); wrong += !good; };
    test("there are writes for the notes", sounding > 1000); test("in the order of their time", std::is_sorted(log.begin(), log.end(), [](auto& a, auto& b) { return a.clock < b.clock; }));
    std::map<uint32_t, uint16_t> have; size_t effects = 0; // the chips must have what the last write to each address says
    for (auto& w : log) { if (w.address == ChipWrite::Effects) { ++effects; continue; } auto& x = have[w.address & ~1u]; x = w.size == 2 ? w.value : w.address & 1 ? uint16_t((x & 0xFF00) | (w.value & 0xFF)) : uint16_t((x & 0xFF) | w.value << 8); }
    size_t other = 0; for (auto& [a, v] : have) other += player::chipRegister(e, a) != v; size_t all = 0; for (uint32_t base : { ChipWrite::Dsp1, ChipWrite::Dsp2, ChipWrite::Samples }) for (uint32_t o = 0; o < 0x600; o += 2) if (!have.count(base + o) && player::chipRegister(e, base + o)) ++all;
    test("every register has its last recorded value", !other && have.size() > 1000); test("no register has a value that was not recorded", !all); test("the effects unit is in the log", effects > 0);
    // the system answers every 20 ms: the usual time between two groups of writes to one coefficient
    std::map<uint32_t, uint64_t> last; std::map<int, int> gaps; for (auto& w : log) if (w.address >> 16 == 0x60 && (w.address & 0xFFFF) < 0x300 && (w.address & 14) == 0) { auto& t = last[w.address]; if (t) ++gaps[int(std::lround(double(w.clock - t) / 16000))]; t = w.clock; }
    int usual = 0, most = 0; for (auto& [ms, n] : gaps) if (n > most) { most = n; usual = ms; } printf("       %zu writes, %zu registers, %zu bytes to the effects unit; a value comes every %d ms\n", log.size(), have.size(), effects, usual);
    size_t before = log.size(); player::recordChips(e, {}); render(e, .1); test("it stops", log.size() == before); return wrong;
}
int main(int argc, char** v) {
    if (argc < 4) { printf("chip_log <folder with ROM files> <folder for the factory memory> <p or s><number> <output.csv> [key velocity seconds]\nchip_log <roms> <memory> check\nchip_log <roms> <memory> load [p<number>]\n"); return 1; }
    try {
        auto roms = player::findRoms(v[1]); if (!roms.missing().empty()) throw Error("Not all ROM files are there."); fs::create_directories(v[2]); auto file = fs::path(v[2]) / ("factory-" + roms.version() + ".nv");
        if (!fs::exists(file)) library::writeFileBytes(file, player::factoryMemory(roms));
        auto e = player::makeK2000Engine(roms, library::readFileBytes(file)); e->prepare(48000); auto objects = player::setupObjects(roms); std::string what = v[3];
        auto find = [&](const std::string& s) { auto i = objects.find(makeHash(std::atoi(s.c_str() + 1), s[0] == 's' ? Setup_ : Program_)); if (i == objects.end()) throw Error("There is no sound " + s + "."); return i->second; };
        if (what == "check") { int wrong = check(*e, find("p1")); printf("%d failures\n", wrong); return wrong != 0; }
        if (what == "load") {
            std::vector<ChipWrite> log; player::recordChips(*e, [&](const ChipWrite& w) { log.push_back(w); });
            for (auto& s : argc > 4 ? std::vector<std::string>(v + 4, v + argc) : std::vector<std::string>{ "p1" }) {
                auto o = find(s); e->load(o, {}); render(*e, .5); for (int k = 0; k < 24; ++k) note(*e, 36 + 2 * k, 100);
                // the notes of many programs die away, so they are played again before each measurement
                double worst = 0, sum = 0; size_t least = 24; int n = 0; render(*e, .3);
                for (; n < 20; ++n) { for (int k = 0; k < 24; ++k) note(*e, 36 + 2 * k, 0); for (int k = 0; k < 24; ++k) note(*e, 36 + 2 * k, 100); render(*e, .05); log.clear(); auto t = Clock::now(); render(*e, .25); double c = seconds(t) / .25; worst = std::max(worst, c); sum += c; if (!log.empty()) least = std::min(least, voices(log, log.front().clock).size()); else least = 0; }
                printf("%s \"%s\", %d layers: at least %zu voices, %.1f%% of a core on average, %.1f%% at most (in a quarter of a second)\n", s.c_str(), o->name.c_str(), as<Program>(o) ? as<Program>(o)->layers() : 0, least, 100 * sum / n, 100 * worst); fflush(stdout);
                for (int k = 0; k < 24; ++k) note(*e, 36 + 2 * k, 0); render(*e, 1);
            }
            return 0;
        }
        if (argc < 5) throw Error("An output file is needed."); int key = argc > 5 ? std::atoi(v[5]) : 60, velocity = argc > 6 ? std::atoi(v[6]) : 100; double length = argc > 7 ? std::atof(v[7]) : 1;
        FILE* f = fopen(v[4], "w"); if (!f) throw Error("Cannot write the output file."); fprintf(f, "ms,chip,address,bytes,value\n"); size_t n = 0; uint64_t start = 0; bool on = false;
        player::recordChips(*e, [&](const ChipWrite& w) { if (on && !start) start = w.clock; fprintf(f, "%.4f,%s,%03X,%d,%04X\n", (double(w.clock) - double(start)) / 16000, chipName(w.address), unsigned(w.address & 0xFFFF), w.size, w.value); ++n; });
        e->load(find(what), {}); fprintf(f, "# note on\n"); on = true; note(*e, key, velocity); render(*e, length); fprintf(f, "# note off\n"); note(*e, key, 0); render(*e, .5); player::recordChips(*e, {}); fclose(f); printf("%zu writes\n", n);
    } catch (const std::exception& x) { printf("%s\n", x.what()); return 1; }
}
