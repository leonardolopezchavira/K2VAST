// The effect editor, without ROM files.
#include "core/effect_edit.h"
#include "core/program.h"
#include "test.h"
using namespace kv; namespace fx = kv::effect;
static const fx::Field& of(int type, const char* label) { for (auto& f : fx::fields(type)) if (f.label == label) return f; throw std::runtime_error(label); }
int main() {
    int bad = 0, count = 0;
    for (int t = 1; t <= fx::Types; ++t) {
        auto o = fx::newEffect(prog::effectHash(48), "Test", t); bad += fx::type(*o) != t || !fx::whyNotEditable(*o).empty() || o->data.size() != 44; std::vector<bool> used(fx::Values);
        for (auto& f : fx::fields(t)) {
            bad += f.index >= fx::Values || used[size_t(f.index)]; used[size_t(f.index)] = true; bad += fx::get(*o, f) > fx::maximum(f);
            for (int v = 0; v <= fx::maximum(f); ++v) { auto n = fx::set(o, f, v); ++count; if (fx::get(*n, f) != v) ++bad; auto s = fx::text(*n, f, v); auto p = fx::parse(*n, f, s); if (!p || fx::text(*n, f, *p) != s) { ++bad; printf("%s %s %d %s\n", fx::typeName(t).c_str(), f.label.c_str(), v, s.c_str()); } }
        }
    }
    same("values that do not come back", bad, 0); ok("all types have values", count > 5000);
    auto o = fx::newEffect(prog::effectHash(48), "Test", 4); auto& time = of(4, "Delay time");
    same("40 ms", fx::text(*o, time, 40), "40ms"); same("5 ms steps", fx::text(*o, time, 112), "400ms"); same("10 ms steps", fx::text(*o, time, 147), "750ms"); same("longest", fx::text(*o, of(5, "Tap 4 delay"), 222), "1500ms");
    same("typed", *fx::parse(*o, time, "342"), 100); same("typed in seconds", *fx::parse(*o, time, "0.5 s"), 122); same("no number", fx::parse(*o, time, "abc").has_value(), false);
    auto big = fx::set(o, of(4, "Delay time"), 999); same("limit", fx::get(*big, time), 147); same("two bytes", int(big->data[2] << 8 | big->data[3]), 147); same("the old one stays", fx::get(*o, time), 112); ok("no change, no copy", fx::set(big, time, 147) == big);
    auto r = fx::newEffect(prog::effectHash(48), "Room", 7); auto& d = of(7, "Decay time"); same("hall", fx::text(*r, d, 0), "0.70s"); r = fx::set(r, of(7, "Room size"), 0); same("studio", fx::text(*r, d, 0), "0.20s");
    same("Hz", *fx::parse(*o, of(10, "Band 1 frequency"), "800"), 6); same("kHz", *fx::parse(*o, of(10, "Band 1 frequency"), "3,2k"), 10); same("negative", *fx::parse(*o, of(10, "Band 1 level"), "-6 dB"), 3); same("name", *fx::parse(*o, of(24, "High damping"), "bri"), 2);
    auto a = fx::set(fx::newEffect(prog::effectHash(48), "A", 2), of(2, "LFO speed"), 33), b = fx::setType(a, 24); same("the chorus is kept", fx::get(*b, of(24, "LFO speed")), 33); same("name kept", b->name, "A");
    b = fx::setType(fx::set(o, time, 90), 22); same("delay kept", fx::get(*b, of(22, "Delay time")), 90); b = fx::setType(o, 1); same("dry", fx::fields(1).size(), size_t(0));
    Plain odd(prog::effectHash(48), "Odd", Bytes{ 0, 99 }); ok("short data", !fx::whyNotEditable(odd).empty()); odd.data.assign(44, 0); ok("unknown type", !fx::whyNotEditable(odd).empty());
    printf("%d failures\n", failures); return failures != 0;
}
