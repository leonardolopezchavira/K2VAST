#include "setup_edit.h"
#include <algorithm>
#include <cstring>
#include <regex>

namespace kv::keymap { std::string romProgram(int); std::string setupControl(int); }
namespace kv::setup {
const std::vector<Field>& fields() {
    static const std::vector<Field> v = [] {
        std::vector<Field> o{ { "program", "Program", 2, Kind::Program, 0, 999 }, { "channel", "MIDI channel", 1, Kind::Number, 1, 16 }, { "mode", "Mode", 6, Kind::List, 0, 3, 3 },
            { "programChange", "Program change", 6, Kind::Flag, 0, 1, 4, Code::Bit, 2 }, { "pitchBend", "Pitch bend", 6, Kind::Flag, 0, 1, 8, Code::Bit, 3 },
            { "low", "Low key", 4, Kind::Note, 0, 127 }, { "high", "High key", 5, Kind::Note, 0, 127 }, { "transpose", "Transpose", 7, Kind::Number, -60, 60, 0, Code::Signed, 0, false, "ST", "", 12 },
            { "volume", "Volume", 15, Kind::Number, 0, 127, 0, Code::Volume, 0, false, "", "Off", 10 } };
        struct C { const char *id, *label; int at; };
        for (C c : { C{ "press", "Pressure", 8 }, { "modWheel", "Mod wheel", 9 }, { "pedal", "Control pedal", 10 }, { "slider", "Slider", 11 }, { "switch1", "Foot switch 1", 12 }, { "switch2", "Foot switch 2", 13 } }) o.push_back({ c.id, c.label, c.at, Kind::Control, 0, 128 });
        o.push_back({ "effect", "Effect", 2, Kind::Effect, 1, 127, 0, Code::Plain, 0, true }); o.push_back({ "mix", "Wet/Dry mix", 3, Kind::Number, 0, 100, 0, Code::Plain, 0, true, "%", "", 10 });
        return o;
    }();
    return v;
}
const Field& field(const char* id) { for (auto& f : fields()) if (f.id == id) return f; throw Error(std::string("No setup field ") + id); }
std::string controlName(int v) { return keymap::setupControl(v); }
std::string romProgramName(int id) { return keymap::romProgram(id); }
std::string whyNotEditable(const Object& o) {
    if (o.type() == SetupK25_) return "This is a setup of the K2500 or K2600. K2VAST edits only setups of the K2000.";
    auto s = dynamic_cast<const Setup*>(&o); if (!s) return "This is not a K2000 setup.";
    auto p = s->problem(); return p.empty() ? "" : "K2VAST does not know the form of its data: " + p + ".";
}
static size_t place(const Field& f, int zone) { return size_t(f.all ? f.at : Setup::Head + zone * Setup::Zone + f.at); }
int get(const Setup& s, int zone, const Field& f) {
    size_t at = place(f, zone); auto& d = s.data; if (f.kind == Kind::Program) return d[at] << 8 | d[at + 1];
    int b = f.mask ? d[at] & f.mask : d[at];
    switch (f.code) { case Code::Signed: return b > 127 ? b - 256 : b; case Code::Volume: return b == 0 ? 127 : b == 127 ? 0 : b; case Code::Bit: return b >> f.bit & 1; case Code::Plain: break; }
    return b;
}
Ptr set(const Ptr& s, int zone, const Field& f, int v) {
    v = std::max(f.min, std::min(f.max, v)); if (v == get(*s, zone, f)) return s;
    size_t at = place(f, zone); Bytes d = s->data;
    if (f.kind == Kind::Program) { d[at] = uint8_t(v >> 8); d[at + 1] = uint8_t(v); }
    else { int b = f.code == Code::Volume ? (v == 127 ? 0 : v == 0 ? 127 : v) : f.code == Code::Bit ? v << f.bit : v & 255; d[at] = uint8_t(f.mask ? (d[at] & ~f.mask) | b : b); }
    return s->withData(std::move(d));
}
Ptr setKeys(const Ptr& s, int zone, int a, int b) { return set(set(s, zone, field("low"), std::min(a, b)), zone, field("high"), std::max(a, b)); }
Ptr setProgram(const Ptr& s, int zone, int id) { auto n = set(s, zone, field("program"), id); return id && get(*n, zone, field("mode")) == Off ? set(n, zone, field("mode"), Both) : n; }
std::string text(const Field& f, int v) {
    static const char* modes[] = { "Both", "MIDI", "Local", "Off" };
    if (f.kind == Kind::Note) return noteName(v);
    if (f.kind == Kind::Control) return controlName(v);
    if (f.kind == Kind::List) return modes[v & 3];
    return v == 0 && !f.zero.empty() ? f.zero : std::to_string(v) + f.unit;
}
std::optional<int> parse(const Field& f, const std::string& t) {
    static const std::regex re(R"(^\s*([+-]?\d+)\s*(st|%)?\s*$)", std::regex::icase);
    std::string s = t; for (char& c : s) c = char(tolower(c));
    if (!f.zero.empty() && s.find("off") != std::string::npos) return 0;
    if (f.kind == Kind::Note) return parseNote(t);
    std::smatch m; if (!std::regex_match(t, m, re) || m[1].length() > 8) return {};
    return std::max(f.min, std::min(f.max, std::atoi(m[1].str().c_str())));
}
bool isLocal(const Setup& s, int zone) { int m = get(s, zone, field("mode")); return m == Both || m == Local; }
Ptr newSetup(int id, const std::string& name, const std::vector<int>& programs) { // the other values are those of the "Basic Setup" of the K2000
    Bytes d{ 15, 0, 1, 40, 0, 0, 0, 0 }; for (int z = 0; z < 3; ++z) for (int b : { 3 + z, 1 + z, 0, 0, 0, 127, 15, 0, 0, 1, 4, 6, 64, 66, 0, 0 }) d.push_back(uint8_t(b));
    Ptr s = std::make_shared<Setup>(makeHash(id, Setup_), name, std::move(d));
    for (size_t z = 0; z < programs.size() && z < 3; ++z) s = setProgram(s, int(z), programs[z]);
    return s;
}
std::vector<std::pair<int, int>> conflicts(const Setup& s) {
    std::vector<std::pair<int, int>> o; auto p = [&](int z) { return isLocal(s, z) ? get(s, z, field("program")) : 0; }; auto c = [&](int z) { return get(s, z, field("channel")); };
    for (int a = 0; a < 3; ++a) for (int b = a + 1; b < 3; ++b) if (p(a) && p(b) && c(a) == c(b) && p(a) != p(b)) o.push_back({ a, b });
    return o;
}
int freeChannel(const Setup& s, int zone) { for (int c = 1; c <= 16; ++c) { bool used = false; for (int z = 0; z < 3; ++z) used = used || (z != zone && get(s, z, field("channel")) == c); if (!used) return c; } return 1; }
}
