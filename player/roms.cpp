#include "roms.h"
#include <algorithm>
#include "core/setup_rom.h"

namespace kv::player {
// ---------------------------------------------------------------- ROM files
struct RomSet::Impl { std::map<std::string, Bytes> found; std::string wanted; };
RomSet::RomSet() : impl(std::make_unique<Impl>()) {}
RomSet::~RomSet() = default;
RomSet::RomSet(RomSet&&) noexcept = default;
RomSet& RomSet::operator=(RomSet&&) noexcept = default;
namespace {
const char* romName(const Bytes& file) {
    static const struct {
        const char* name;
        size_t size;
        uint64_t hash;  // FNV-1a
    } known[] = {
        {"eng_hi", 0x80000, 0x825615BBF620FFB7u},
        {"eng_lo", 0x80000, 0x4F9ECFA6E43C46C5u},
        {"eng387_hi", 0x80000, 0xFA1F1AB7CB24FAB8u},
        {"eng387_lo", 0x80000, 0xD637CD2A662A62D3u},
        // Setup ROMs: v1.2TS (base programs), v1.0 (Orchestral), v6.0 (other base programs), K2VX v5.00 (Contemporary and Orchestral)
        {"su_hi", 0x20000, 0x36B8C74E720C1D6Eu},
        {"su_lo", 0x20000, 0x86087D19DC1C99B5u},
        {"su1_hi", 0x40000, 0x617C53099D03C771u},
        {"su1_lo", 0x40000, 0x864B9FE8C0C72D38u},
        {"su6_hi", 0x40000, 0x53D1159EE3F2C3F4u},
        {"su6_lo", 0x40000, 0xBF5907DBB11376A8u},
        {"suvx_hi", 0x80000, 0x4D2419E8DC96E93Eu},
        {"suvx_lo", 0x80000, 0x584F49A3A09B1F26u},
        {"lcd_font", 0x400, 0xD6892BF6D227E4D1u},
        {"pcm1h", 0x100000, 0x7EA011B6A3952A8Fu},
        {"pcm1l", 0x100000, 0xC78E8224560284DFu},
        {"pcm2h", 0x100000, 0x1AB5AE09A7A79A3Du},
        {"pcm2l", 0x100000, 0xC123D272068EE01Cu},
        {"pcm3h", 0x100000, 0x083DC5B33F5D08E4u},
        {"pcm3l", 0x100000, 0x977A60AC6B8896C5u},
        {"pcm4h", 0x100000, 0xDCD6507A4361D27Au},
        {"pcm4l", 0x100000, 0x71A8FE3281E9554Eu},
        {"fx", 0x10000, 0xD71224D7D4619104u},
        {"rm1_1", 0x200000, 0xD927D607793686C0u},
        {"rm1_2", 0x200000, 0x55FBD170596F0508u},
        {"rm1_3", 0x200000, 0xFDC1CF9C8CB406C5u},
        {"rm1_4", 0x200000, 0x8CC92CFCCE2D8266u},
        {"rm2_1", 0x200000, 0x9EA15FACE3549D1Eu},
        {"rm2_2", 0x200000, 0x77196D38F45BA125u},
        {"rm2_3", 0x200000, 0xF5CE0E32164DCD0Du},
        {"rm2_4", 0x200000, 0x499E613528893D1Au},
    };
    uint64_t h = 0;
    for (const auto& k : known) {
        if (file.size() != k.size) continue;
        if (!h) {
            h = 0xCBF29CE484222325u;
            for (uint8_t b : file) h = (h ^ b) * 0x100000001B3u;
        }
        if (h == k.hash) return k.name;
    }
    return nullptr;
}

/** a dump read as a larger chip: takes away a first half that is empty or the same as the second */
bool halveDump(Bytes& dump) {
    const auto middle = dump.begin() + std::ptrdiff_t(dump.size() / 2);
    if (dump.size() < 2 || dump.size() % 2) return false;
    if (!std::equal(dump.begin(), middle, middle) && !std::all_of(dump.begin(), middle, [](uint8_t b) { return b == 0xFF; })) return false;
    dump.erase(dump.begin(), middle);
    return true;
}

struct SetupRom { const char *version, *hi, *lo; };
const SetupRom kSetups[] = { { "3.87C-6.0", "su6_hi", "su6_lo" }, { "3.87C-VX", "suvx_hi", "suvx_lo" }, { "3.87C-1.2TS", "su_hi", "su_lo" }, { "3.87C-1.0", "su1_hi", "su1_lo" } };
const SetupRom kFirst{ "1.0C", "eng_hi", "eng_lo" }; // the first system had its programs in its own ROMs. Only to read them; it does not play here.
const char* const kParts[][2] = { { "eng387_hi", "Operating system 3.87, high" }, { "eng387_lo", "Operating system 3.87, low" }, { "pcm1h", "Sound ROM 1, high" }, { "pcm1l", "Sound ROM 1, low" }, { "pcm2h", "Sound ROM 2, high" }, { "pcm2l", "Sound ROM 2, low" },
    { "pcm3h", "Sound ROM 3, high" }, { "pcm3l", "Sound ROM 3, low" }, { "pcm4h", "Sound ROM 4, high" }, { "pcm4l", "Sound ROM 4, low" }, { "fx", "Effects processor" }, { "lcd_font", "Character set of the display" } };
const char* const kExtra[2][4] = { { "rm1_1", "rm1_2", "rm1_3", "rm1_4" }, { "rm2_1", "rm2_2", "rm2_3", "rm2_4" } }; // Orchestral, Contemporary

const SetupRom& setupOf(const RomSet::Impl& set) {
    auto& f = set.found;
    auto all = [&](auto& l) { return std::all_of(std::begin(l), std::end(l), [&](const char* n) { return f.count(n); }); };
    auto is = [&](const SetupRom& s) { return f.count(s.hi) && f.count(s.lo); };
    for (auto& s : kSetups) if (s.version == set.wanted && is(s)) return s;
    if (set.wanted == kFirst.version && is(kFirst)) return kFirst;
    if ((all(kExtra[0]) || all(kExtra[1])) && is(kSetups[1])) return kSetups[1]; // it has the objects of the optional ROMs
    for (auto& s : kSetups) if (is(s)) return s;
    return kSetups[0];
}
}
bool RomSet::add(Bytes d) {
    if (d.size() < 1024 || d.size() > 0x200000 || (d.size() & (d.size() - 1))) return false;
    const char* name = romName(d); while (!name && halveDump(d)) name = romName(d);
    return name && (impl->found.emplace(name, std::move(d)), true);
}
std::vector<std::string> RomSet::missing(EngineKind kind) const {
    if (kind == EngineKind::New) return {};
    std::vector<std::string> o; for (auto& p : kParts) if (!impl->found.count(p[0])) o.push_back(p[1]);
    auto& s = setupOf(*impl); if (!impl->found.count(s.hi)) o.push_back("Setup ROM, high"); if (!impl->found.count(s.lo)) o.push_back("Setup ROM, low");
    return o;
}
std::string RomSet::version() const { return setupOf(*impl).version; }
std::vector<std::string> RomSet::versions() const {
    std::vector<std::string> v{ version() }; for (auto& s : kSetups) if (s.version != v[0] && impl->found.count(s.hi) && impl->found.count(s.lo)) v.push_back(s.version);
    if (v[0] != kFirst.version && impl->found.count(kFirst.hi) && impl->found.count(kFirst.lo)) v.push_back(kFirst.version);
    return v;
}
void RomSet::use(const std::string& v) { impl->wanted = v; }
const std::map<std::string, Bytes>& RomSet::files() const { return impl->found; }
Objects setupObjects(const RomSet& set) {
    auto& f = set.files(); auto read = [&](const SetupRom& s) {
        auto hi = f.find(s.hi), lo = f.find(s.lo); if (hi == f.end() || lo == f.end()) throw Error("The setup ROM is missing.");
        std::vector<std::string> warnings; auto o = readSetupRom(hi->second, lo->second, warnings);
        if (!warnings.empty()) throw Error("The setup ROM cannot be read: " + warnings[0]);
        return o;
    };
    auto& s = setupOf(*set.impl); auto o = read(s);
    // the first system has its own objects, and shows those of setup ROM 1.2 for the numbers that it does not have
    if (&s == &kFirst && f.count("su_hi") && f.count("su_lo")) for (auto& x : read(kSetups[2])) o.insert(x);
    return o;
}
}
