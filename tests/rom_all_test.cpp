// Loads and plays each preset of each setup ROM. rom_all_test <folder with ROM files> <folder made by rom_presets> [part] [parts]
// With other setup ROMs, a part of the presets is compared with the sound that they have on their own system.
#include <cmath>
#include "library/library.h"
#include "player/host.h"
#include "test.h"
using namespace kv; namespace fs = std::filesystem;
int main(int argc, char** argv) {
    if (argc < 3) { printf("No ROM folder, so nothing is tested.\n"); return 0; }
    int part = argc > 3 ? atoi(argv[3]) : 0, parts = argc > 4 ? atoi(argv[4]) : 1; fs::path dir = argv[2]; auto roms = player::findRoms(argv[1]);
    auto make = [&](const std::string& v) { if (!v.empty()) roms.use(v); auto f = dir / ("factory-" + roms.version() + ".nv"); if (!fs::exists(f)) library::writeFileBytes(f, player::factoryMemory(roms)); auto e = player::makeK2000Engine(roms, library::readFileBytes(f)); e->prepare(48000); return e; };
    auto play = [](player::SoundEngine& e, int key, double seconds) { std::vector<float> all; uint8_t on[] = { 0x90, uint8_t(key), 100 }, off[] = { 0x80, uint8_t(key), 64 }; e.midi(on, 3); for (int n = int(seconds * 48000 / 256); n > 0; --n) { float a[256], b[256]; float* out[10] = { a, b }; e.render(out, 256); for (int i = 0; i < 256; ++i) all.push_back(a[i] + b[i]); } e.midi(off, 3); return all; };
    auto rms = [](const std::vector<float>& v) { double s = 0; for (float x : v) s += double(x) * x; return std::sqrt(s / double(v.size())); };
    auto engine = make(""); const std::pair<const char*, const char*> banks[] = { { "K2VX 5.00", "" }, { "Setup 6.0", "3.87C-6.0" }, { "Setup 1.2", "3.87C-1.2TS" }, { "Setup 1.0 Orchestral", "3.87C-1.0" }, { "First K2000 1.0C", "" }, { "K2000 Keymaps", "" }, { "Setup 6.0 Keymaps", "" }, { "Setup 1.2 Keymaps", "" }, { "Setup 1.0 Orchestral Keymaps", "" }, { "First K2000 1.0C Keymaps", "" } }; bool onlyKeymaps = argc > 5; int nr = 0, played = 0, silent = 0, trouble = 0, compared = 0, other = 0; double slowest = 0, sum = 0;
    for (auto [name, version] : banks) {
        auto path = dir / fs::u8path(std::string(name) + ".krz"); if (!fs::exists(path)) continue;
        auto o = readFile(library::readFileBytes(path)).objects; std::unique_ptr<player::SoundEngine> own;
        for (auto& [h, x] : o) {
            bool keymap = hashType(h) == Keymap_, bankOfKeymaps = std::string(name).find("Keymaps") != std::string::npos; if ((bankOfKeymaps ? !keymap : onlyKeymaps || (hashType(h) != Program_ && hashType(h) != Setup_)) || nr++ % parts != part) continue;
            auto r = engine->load(x, o); slowest = std::max(slowest, r.milliseconds); sum += r.milliseconds; ++played; if (!r.ok || !r.problems.empty()) { ++trouble; printf("%s, %s %d \"%s\": %s\n", name, typeName(h), hashID(h), x->name.c_str(), r.problems.empty() ? "?" : r.problems[0].c_str()); }
            double level = 0; for (int k : { 60, 48, 72, 36, 84, 96, 24 }) if ((level = std::max(level, rms(play(*engine, k, .25)))) > .0005) break;
            if (level <= .0005) { ++silent; printf("silent: %s, %s %d \"%s\"\n", name, typeName(h), hashID(h), x->name.c_str()); }
            if (*version && hashType(h) == Program_ && nr % 5 == 0) { // the same notes on both systems; the phases of LFOs differ, so only the levels are compared
                if (!own) own = make(version); own->load(x, {}); engine->load(x, o); double a = 0, b = 0; for (int k : { 60, 48, 72 }) { a += rms(play(*own, k, .3)); b += rms(play(*engine, k, .3)); } ++compared;
                if (std::abs(20 * std::log10((a + 1e-4) / (b + 1e-4))) > 3) { ++other; printf("other level: %s %d \"%s\": %.4f on its own system, %.4f here\n", name, hashID(h), x->name.c_str(), a, b); }
            }
        }
    }
    printf("%d presets, %d with problems, %d silent; %d compared, %d with another level; loading: %.0f ms on average, %.0f ms at most\n", played, trouble, silent, compared, other, sum / std::max(1, played), slowest); return 0;
}
