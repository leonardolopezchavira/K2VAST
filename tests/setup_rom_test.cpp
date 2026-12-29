// The factory objects read from the files of the setup ROMs, against the ones that the original system shows.
// setup_rom_test <folder with the ROM files> <folder to keep the factory memory>
// Without ROM files it checks only a small ROM made here.
#include "core/setup_rom.h"
#include <chrono>
#include "library/library.h"
#include "objects.h"
#include "player/host.h"
#include "test.h"
using namespace kv; using namespace objects; namespace fs = std::filesystem;
static void own() {
    // a ROM with a setup and an effect of odd size, some bytes after the start of the file
    auto s = kv::setup::newSetup(5, "Own", { 1, 2, 3 }); Bytes list; auto put = [&](int v, int n) { for (int i = n - 1; i >= 0; --i) list.push_back(uint8_t(v >> 8 * i)); };
    auto add = [&](int hash, std::string name, const Bytes& body) { name += '\0'; if (name.size() % 2) name += '\0'; put(hash, 2); put(int(6 + name.size() + body.size()), 2); put(int(2 + name.size()), 2); list.insert(list.end(), name.begin(), name.end()); list.insert(list.end(), body.begin(), body.end()); if (list.size() % 2) list.push_back(0); };
    add(prog::effectHash(3), "Odd", Bytes(15, 7)); add(s->hash, "Own  ", s->body());
    Bytes d(64); for (char c : std::string("SROM")) d.push_back(uint8_t(c)); d.resize(96); int size = -int(list.size() + 4); for (int i = 3; i >= 0; --i) d.push_back(uint8_t(size >> 8 * i)); d.insert(d.end(), list.begin(), list.end()); d.resize(2048);
    auto halves = [](const Bytes& x) { std::pair<Bytes, Bytes> h; for (size_t i = 0; i < x.size(); i += 2) { h.first.push_back(x[i]); h.second.push_back(x[i + 1]); } return h; };
    auto fails = [](const Bytes& a, const Bytes& b) { std::vector<std::string> w; try { readSetupRom(a, b, w); return false; } catch (const Error&) { return true; } };
    auto [hi, lo] = halves(d); std::vector<std::string> w; auto o = readSetupRom(hi, lo, w); ok("a small ROM", o.size() == 2 && w.empty()); auto i = o.find(s->hash); ok("its setup", i != o.end() && i->second->name == "Own" && i->second->body() == s->body());
    ok("no ROM", fails({}, {})); ok("halves of different sizes", fails(hi, Bytes(16))); ok("an empty chip", fails(Bytes(1024, 0xff), Bytes(1024, 0xff)));
    auto bad = d; bad[102] = 0x7f; auto [bh, bl] = halves(bad); ok("a wrong size inside", fails(bh, bl));
}
int main(int argc, char** argv) {
    own();
    if (argc < 3) { printf("No ROM folder: only the small ROM is tested. %d failures\n", failures); return failures != 0; }
    auto roms = player::findRoms(argv[1]); fs::create_directories(argv[2]); auto versions = roms.versions(); ok("there is a setup ROM", roms.missing().empty());
    if (failures) return 1;
    std::vector<std::string> only(argv + 3, argv + argc);
    for (auto& v : versions) {
        if (!only.empty() && std::find(only.begin(), only.end(), v) == only.end()) continue;
        roms.use(v); auto file = fs::path(argv[2]) / ("factory-" + v + ".nv"); Bytes memory; if (fs::exists(file)) memory = library::readFileBytes(file); else library::writeFileBytes(file, memory = player::factoryMemory(roms));
        auto t = std::chrono::steady_clock::now(); auto mine = player::setupObjects(roms); double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
        auto system = player::builtInObjects(roms, memory); std::map<std::string, int> n; int wrong = 0;
        auto report = [&](int h, const std::string& name, const char* what) { if (++wrong <= 12) printf("  %s: %s %d \"%s\" %s\n", v.c_str(), typeName(h), hashID(h), name.c_str(), what); };
        for (auto& [h, o] : system) { ++n[typeName(h)]; auto i = mine.find(h); if (i == mine.end()) report(h, o->name, "is not in the files"); else if (i->second->name != o->name) report(h, o->name, ("has the name " + i->second->name).c_str()); else if (i->second->body() != o->body()) report(h, o->name, ("differs, " + std::to_string(i->second->body().size()) + " bytes, not " + std::to_string(o->body().size())).c_str()); }
        for (auto& [h, o] : mine) if (!system.count(h)) report(h, o->name, "is only in the files");
        printf("%s:", v.c_str()); for (auto& [k, c] : n) printf(" %d %s", c, k.c_str()); printf("; read in %.0f ms, %d differ\n", ms, wrong); ok(v.c_str(), !wrong && !system.empty());
    }
    printf("%d failures\n", failures); return failures != 0;
}
