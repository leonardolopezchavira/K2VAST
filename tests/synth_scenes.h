// Short pieces of music to compare the whole new engine (synth/) with the original system: layers, delays, pedals, mono mode and
// Globals. What the original does was recorded with original_test (with your own ROM files), so synth_test needs no ROM.
#pragma once
#include <map>
#include "synth_cases.h"

namespace scenes {
using namespace kv;
struct Message { int ms, status, key, value; };
struct Scene { std::string name; prog::Ptr program; Objects bank; std::vector<Message> messages; int length = 600 /* ms */; double cents = 3, level = .5 /* dB */, slack = 35 /* ms */; };

/** one voice: its times in ms, its rates and its levels in units */
struct Track { double start = 0, end = 0; std::vector<double> times; std::vector<int> rates, levels; };
using Tracks = std::vector<Track>;
inline std::string text(const Tracks& all) { std::ostringstream o; o << all.size(); for (auto& t : all) { o << "  " << std::lround(t.start * 10) << ' ' << std::lround(t.end * 10) << ' ' << t.times.size(); double time = t.start; int rate = 0, level = 0; for (size_t i = 0; i < t.times.size(); ++i) { long d = std::lround((t.times[i] - time) * 10); o << ' ' << d << ' ' << t.rates[i] - rate << ' ' << t.levels[i] - level; time += double(d) / 10; rate = t.rates[i]; level = t.levels[i]; } } return o.str(); }
inline Tracks tracks(std::istream& in) { size_t n = 0, m = 0; in >> n; Tracks all(n); for (auto& t : all) { in >> t.start >> t.end >> m; t.start /= 10; t.end /= 10; double time = t.start; int rate = 0, level = 0; for (size_t i = 0; i < m; ++i) { double d; int r, l; in >> d >> r >> l; t.times.push_back(time += d / 10); t.rates.push_back(rate += r); t.levels.push_back(level += l); } } return all; }

inline int raw(const char* scale, double v) { auto& s = prog::scale(scale); int best = s.min; double d = 1e9; for (int r = s.min; r <= s.max; ++r) if (std::find(s.skip.begin(), s.skip.end(), r) == s.skip.end()) if (auto x = s.num(r); x && std::abs(*x - v) < d) { d = std::abs(*x - v); best = r; } return best; }
/** a program to change step by step */
struct Edit {
    prog::Ptr p; int layer = 0;
    Edit& on(int l) { layer = l; return *this; }
    Edit& set(const char* group, const char* id, int v) { p = prog::set(p, layer, prog::field(group, id), v); return *this; }
    Edit& common(const char* id, int v) { p = prog::set(p, prog::Global, prog::field("common", id), v); return *this; }
    Edit& mod(int tag, const char* id, int v, bool shared = false) { for (auto& m : prog::modulators(shared)) if (m.tag == tag) for (auto& f : m.fields) if (f.id == id) { p = prog::set(p, shared ? int(prog::Global) : layer, f, v); return *this; } throw Error(std::string("no ") + id); }
    Edit& amp(int point, int level, double seconds) { auto& e = prog::envelope(prog::AMPENV); if (e.points[size_t(point)].level) p = prog::set(p, layer, *e.points[size_t(point)].level, level); p = prog::set(p, layer, e.points[size_t(point)].time, raw("time", seconds)); return *this; }
    /** another layer, like this one, so many semitones higher */
    Edit& add(int semitones) { p = prog::duplicateLayer(p, 0); layer = p->layers() - 1; return set("pitch", "coarse", prog::get(*p, 0, prog::field("pitch", "coarse")) + semitones); }
};
inline Edit plain() {
    Edit e{ objects::program(200, 200) }; e.p = prog::set(e.p, prog::Global, prog::field("effect", "wetDry"), 0); e.p = prog::set(e.p, 0, prog::ampModeField(), 0);
    return e.set("pitch", "coarse", -12).amp(0, 100, 0).amp(3, 40, .4).amp(4, 0, .3);
}

inline Objects all_bank() { return objects::bank({ objects::sine(200, 440, 2), objects::sine(201, 880, 2), objects::keys(200, 200) }); }
inline std::vector<Scene> all() {
    constexpr int On = 0x90, Up = 0x80, Ctl = 0xb0; std::vector<Scene> o; auto bank = all_bank();
    auto add = [&](const std::string& name, const Edit& e, std::vector<Message> m, int length = 600) { o.push_back({ name, e.p, bank, std::move(m), length }); };
    const std::vector<Message> note{ { 0, On, 60, 100 }, { 210, Up, 60, 64 } };
    auto delay = [](double s) { return raw("delay", s); };
    // ---- layers
    add("one layer", plain(), note); add("two layers", plain().add(7), note); add("a chord", plain(), { { 0, On, 60, 100 }, { 0, On, 64, 60 }, { 50, On, 67, 20 }, { 150, Up, 64, 64 }, { 250, Up, 60, 64 }, { 330, Up, 67, 64 } }, 800);
    for (int v : { 10, 40, 70, 100, 127 }) add("velocity zones " + std::to_string(v), plain().set("range", "hiVel", 4).add(7).set("range", "loVel", 3).set("range", "hiVel", 2), { { 0, On, 60, v }, { 100, Up, 60, 64 } }, 300);
    for (int k : { 59, 60, 61, 72, 73 }) add("key zones " + std::to_string(k), plain().set("range", "hiKey", 60).add(7).set("range", "loKey", 60).set("range", "hiKey", 72), { { 0, On, k, 100 }, { 100, Up, k, 64 } }, 300);
    add("opaque", plain().set("playing", "opaque", 1).add(7), note); add("opaque second", plain().add(7).set("playing", "opaque", 1).add(12), note); add("opaque, not enabled", plain().set("playing", "opaque", 1).set("enable", "enable", 1).set("enable", "enableMin", 10).add(7), note);
    for (int sense : { 0, 1 }) for (int m : { 0, 63, 64, 100, 101, 127 }) add("enable " + std::to_string(sense) + " " + std::to_string(m), plain().set("enable", "enable", 1).set("enable", "enableSense", sense).set("enable", "enableMin", 64).set("enable", "enableMax", 100).add(7), { { 0, Ctl, 1, m }, { 40, On, 60, 100 }, { 100, Up, 60, 64 } }, 300);
    for (int s : { 32, 33, 96, 127, 0, 253 }) add("enable by " + std::to_string(s), plain().set("enable", "enable", s).set("enable", "enableMin", 30).add(7), { { 0, 0xd0, 127, 0 }, { 60, On, 60, 100 }, { 160, Up, 60, 64 } }, 400);
    add("reverse trigger", plain().set("playing", "trigger", 1), note, 900); add("both triggers", plain().add(7).set("playing", "trigger", 1), note, 900); add("reverse trigger with a delay", plain().set("playing", "trigger", 1).set("playing", "minDelay", delay(.1)), note, 900);
    add("reverse trigger and the pedal", plain().set("playing", "trigger", 1), { { 0, On, 60, 100 }, { 50, Ctl, 64, 127 }, { 200, Up, 60, 64 }, { 400, Ctl, 64, 0 } }, 900);
    for (double d : { .02, .04, .1, .3 }) add("delay " + std::to_string(d), plain().add(7).set("playing", "minDelay", delay(d)), { { 0, On, 60, 100 }, { 500, Up, 60, 64 } }, 900);
    for (int m : { 0, 40, 127 }) for (int s : { 1, 36, 100, 127 }) add("delay by " + std::to_string(s) + ", wheel " + std::to_string(m), plain().add(7).set("playing", "minDelay", delay(.1)).set("playing", "maxDelay", delay(.4)).set("playing", "delaySrc", s), { { 0, Ctl, 1, m }, { 40, On, 60, 90 }, { 600, Up, 60, 64 } }, 900);
    add("delay longer than the note", plain().add(7).set("playing", "minDelay", delay(.3)), note); add("delay and the pedal", plain().add(7).set("playing", "minDelay", delay(.2)), { { 0, Ctl, 64, 127 }, { 0, On, 60, 100 }, { 100, Up, 60, 64 }, { 400, Ctl, 64, 0 } }, 800);
    // ---- pedals and the release
    for (int pedal : { 64, 66, 69 }) {
        auto n = "pedal " + std::to_string(pedal); const char* off = pedal == 64 ? "susPedal" : pedal == 66 ? "sosPedal" : "frzPedal";
        const std::vector<Message> held{ { 0, On, 60, 100 }, { 50, Ctl, pedal, 127 }, { 110, Up, 60, 64 }, { 310, Ctl, pedal, 0 } };
        add(n, plain(), held, 800); add(n + " off", plain().set("pedals", off, 1), held, 800); add(n + " before", plain(), { { 0, Ctl, pedal, 127 }, { 50, On, 60, 100 }, { 110, Up, 60, 64 }, { 310, Ctl, pedal, 0 } }, 800);
        add(n + " in the release", plain(), { { 0, On, 60, 100 }, { 110, Up, 60, 64 }, { 210, Ctl, pedal, 127 }, { 410, Ctl, pedal, 0 } }, 900);
        add(n + ", key down", plain(), { { 0, On, 60, 100 }, { 110, Ctl, pedal, 127 }, { 210, Ctl, pedal, 0 }, { 410, Up, 60, 64 } }, 900);
        for (int v : { 63, 64 }) add(n + " at " + std::to_string(v), plain(), { { 0, Ctl, pedal, v }, { 0, On, 60, 100 }, { 50, Ctl, pedal, v }, { 110, Up, 60, 64 }, { 310, Ctl, pedal, 0 } }, 800);
    }
    add("two keys and sostenuto", plain(), { { 0, On, 60, 100 }, { 60, Ctl, 66, 127 }, { 120, On, 64, 100 }, { 200, Up, 60, 64 }, { 200, Up, 64, 64 }, { 400, Ctl, 66, 0 } }, 800);
    auto slow = plain().amp(0, 50, .2).amp(1, 100, .2); add("a short note", slow, { { 0, On, 60, 100 }, { 90, Up, 60, 64 } }); add("through the attack", Edit(slow).set("pedals", "throughAttack", 1), { { 0, On, 60, 100 }, { 90, Up, 60, 64 } }, 900); add("until the decay", Edit(slow).set("pedals", "untilDecay", 1), { { 0, On, 60, 100 }, { 90, Up, 60, 64 } }, 1300);
    add("ignores the release", plain().set("pedals", "ignRelease", 1).amp(3, 0, .4), { { 0, On, 60, 100 }, { 90, Up, 60, 64 } }, 700);
    add("the same key two times", plain(), { { 0, On, 60, 100 }, { 100, On, 60, 60 }, { 300, Up, 60, 64 }, { 360, Up, 60, 64 } }, 900); add("the same key in its release", plain(), { { 0, On, 60, 100 }, { 100, Up, 60, 64 }, { 170, On, 60, 60 }, { 300, Up, 60, 64 } }, 900);
    add("the same key with the pedal", plain(), { { 0, On, 60, 100 }, { 50, Ctl, 64, 127 }, { 100, Up, 60, 64 }, { 170, On, 60, 60 }, { 220, Up, 60, 64 }, { 350, Ctl, 64, 0 } }, 900);
    // ---- the wheel
    const std::vector<Message> bent{ { 0, On, 60, 100 }, { 100, 0xe0, 127, 127 }, { 200, Up, 60, 64 }, { 300, 0xe0, 0, 0 }, { 400, 0xe0, 0, 64 } };
    for (int mode : { 0, 1, 2 }) add("bend mode " + std::to_string(mode), plain().common("bendRange", raw("ct", 200)).set("playing", "bendMode", mode), bent, 800);
    // ---- mono mode
    const std::vector<Message> over{ { 0, On, 60, 100 }, { 110, On, 72, 60 }, { 310, Up, 72, 64 }, { 410, Up, 60, 64 } }, apart{ { 0, On, 60, 100 }, { 110, Up, 60, 64 }, { 170, On, 72, 60 }, { 310, Up, 72, 64 } }, first{ { 0, On, 60, 100 }, { 110, On, 72, 60 }, { 210, Up, 60, 64 }, { 410, Up, 72, 64 } };
    for (int legato : { 0, 1 }) for (int porta : { 0, 1 }) for (int attack : { 0, 1 }) if (porta || !attack) {
        auto n = "mono " + std::to_string(legato) + std::to_string(porta) + std::to_string(attack); auto e = plain().set("keymap", "kmKeyTrack", 0).set("pitch", "keyTrack", raw("ctKey", 50)).common("mono", 1).common("legato", legato).common("porta", porta).common("attackPorta", attack).common("portaRate", 95);
        add(n, e, over, 900); add(n + " apart", e, apart, 900); add(n + ", first key up", e, first, 900);
        add(n + ", three keys", e, { { 0, On, 60, 100 }, { 60, On, 72, 100 }, { 120, On, 48, 100 }, { 220, Up, 48, 64 }, { 300, Up, 72, 64 }, { 380, Up, 60, 64 } }, 900);
        add(n + ", pedal", e, { { 0, Ctl, 64, 127 }, { 0, On, 60, 100 }, { 60, Up, 60, 64 }, { 120, On, 72, 100 }, { 200, Up, 72, 64 }, { 320, Ctl, 64, 0 } }, 900);
        add(n + ", two layers", Edit(e).add(7).set("range", "loKey", 66), over, 900); add(n + ", delay", Edit(e).add(7).set("playing", "minDelay", delay(.15)), over, 900);
    }
    auto glide = plain().set("keymap", "kmKeyTrack", 0).set("pitch", "keyTrack", raw("ctKey", 50)).common("mono", 1).common("porta", 1).common("portaRate", 90);
    for (int t : { 0, 64, 127 }) add("portamento time " + std::to_string(t), glide, { { 0, Ctl, 5, t }, { 20, On, 60, 100 }, { 130, On, 72, 60 }, { 410, Up, 72, 64 }, { 510, Up, 60, 64 } }, 900);
    add("portamento switch", glide, { { 0, On, 60, 100 }, { 110, On, 72, 60 }, { 150, Ctl, 65, 0 }, { 250, On, 48, 100 }, { 300, Ctl, 65, 127 }, { 400, Up, 48, 64 }, { 560, Up, 72, 64 }, { 700, Up, 60, 64 } }, 1100); add("portamento without mono", Edit(glide).common("mono", 0), over, 900);
    for (int s : { 98, 100, 106, 96, 97, 104, 129, 130, 131, 132 }) add("mono, source " + std::to_string(s), Edit(glide).set("pitch", "keyTrack", 0).set("pitch", "src1", s).set("pitch", "depth", raw("ct", 1200)), over, 900);
    // ---- what all voices share
    for (int s : { 32, 46, 131, 132, 129, 130 }) add("chord, source " + std::to_string(s), plain().set("pitch", "src1", s).set("pitch", "depth", raw("ct", 1200)), { { 0, On, 60, 100 }, { 110, On, 72, 60 }, { 210, On, 48, 90 }, { 310, Up, 60, 64 }, { 410, Up, 48, 64 }, { 510, Up, 72, 64 } }, 1000);
    const std::vector<Message> press{ { 0, On, 60, 100 }, { 60, On, 72, 100 }, { 150, 0xa0, 60, 127 }, { 250, 0xa0, 72, 64 }, { 350, 0xa0, 60, 0 }, { 450, Up, 60, 64 }, { 450, Up, 72, 64 } }; add("key pressure", plain().set("pitch", "src1", 102).set("pitch", "depth", raw("ct", 1200)), press, 900);
    add("Globals, ASR2", plain().common("globals", 1).mod(17, "trigger", 1, true).mod(17, "attack", raw("time", .2), true).mod(17, "release", raw("time", .2), true).set("pitch", "src1", 111).set("pitch", "depth", raw("ct", 1200)), { { 0, On, 60, 100 }, { 60, Ctl, 1, 127 }, { 160, On, 72, 100 }, { 310, Ctl, 1, 0 }, { 560, Up, 60, 64 }, { 560, Up, 72, 64 } }, 900);
    add("Globals, FUN2 and FUN4", plain().common("globals", 1).mod(25, "fun", 1, true).mod(25, "a", 1, true).mod(25, "b", 0, true).mod(27, "fun", 1, true).mod(27, "a", 113, true).mod(27, "b", 1, true).set("pitch", "src1", 119).set("pitch", "depth", raw("ct", 1200)), { { 0, Ctl, 1, 30 }, { 40, On, 60, 100 }, { 160, Ctl, 1, 100 }, { 310, On, 72, 100 }, { 460, Up, 60, 64 }, { 460, Up, 72, 64 } }, 900);
    for (int on : { 0, 127 }) for (int porta : { 0, 1 }) { add("switch " + std::to_string(on) + " program " + std::to_string(porta), Edit(glide).common("porta", porta), { { 0, Ctl, 65, on }, { 20, On, 60, 100 }, { 130, On, 72, 60 }, { 410, Up, 72, 64 }, { 510, Up, 60, 64 } }, 900); }
    add("FUN without a function", plain().mod(25, "a", 1).mod(25, "b", 127).set("pitch", "src1", 113).set("pitch", "depth", raw("ct", 1200)), { { 0, Ctl, 1, 30 }, { 40, On, 60, 100 }, { 160, Ctl, 1, 100 }, { 460, Up, 60, 64 } }, 900);
    add("Globals, FUN without a function", plain().common("globals", 1).mod(25, "a", 1, true).mod(25, "b", 127, true).set("pitch", "src1", 113).set("pitch", "depth", raw("ct", 1200)), { { 0, Ctl, 1, 30 }, { 40, On, 60, 100 }, { 160, Ctl, 1, 100 }, { 460, Up, 60, 64 } }, 900);
    add("decay to nothing", plain().amp(3, 0, .2), { { 0, On, 60, 100 }, { 600, Up, 60, 64 } }, 900); add("decay to nothing, ignores the release", plain().amp(3, 0, .2).set("pedals", "ignRelease", 1), { { 0, On, 60, 100 }, { 600, Up, 60, 64 } }, 900); add("decay to nothing with the pedal", plain().amp(3, 0, .2), { { 0, On, 60, 100 }, { 50, Ctl, 64, 127 }, { 100, Up, 60, 64 }, { 600, Ctl, 64, 0 } }, 900);
    for (int v : { 20, 64, 110 }) { add("reverse trigger, velocity " + std::to_string(v), plain().set("playing", "trigger", 1).set("range", "loVel", 3).set("pitch", "src1", 100).set("pitch", "depth", raw("ct", 1200)), { { 0, On, 60, 100 }, { 210, Up, 60, v } }, 900); add("reverse trigger, velocity 20 and " + std::to_string(v), plain().set("playing", "trigger", 1).set("range", "loVel", 3), { { 0, On, 60, 20 }, { 210, Up, 60, v } }, 900); }
    for (int legato : { 0, 1 }) { auto e = plain().common("mono", 1).common("legato", legato); auto n = "mono " + std::to_string(legato); add(n + ", layer above", Edit(e).add(7).set("range", "loKey", 66), over, 900); add(n + ", layer above, apart", Edit(e).add(7).set("range", "loKey", 66), apart, 900); add(n + ", layer below", Edit(e).add(7).set("range", "hiKey", 66), over, 900); add(n + ", layer by velocity", Edit(e).set("range", "loVel", 5).add(7), over, 900); add(n + ", reverse trigger", Edit(e).set("playing", "trigger", 1), over, 900);
        for (int s : { 131, 132 }) add(n + ", source " + std::to_string(s), Edit(e).set("pitch", "src1", s).set("pitch", "depth", raw("ct", 1200)), { { 0, On, 60, 100 }, { 60, On, 72, 100 }, { 120, On, 48, 100 }, { 220, Up, 48, 64 }, { 300, Up, 72, 64 }, { 380, Up, 60, 64 } }, 900); }
    for (auto [a, b] : { std::pair{ 0, 0 }, { 1, 0 }, { 0, 1 }, { 127, 1 }, { 1, 128 }, { 253, 0 }, { 0, 253 }, { 160, 0 }, { 0, 160 } }) add("no FUN of " + std::to_string(a) + " and " + std::to_string(b), plain().mod(25, "a", a).mod(25, "b", b).set("pitch", "src1", 113).set("pitch", "depth", raw("ct", 1200)), { { 0, Ctl, 1, 30 }, { 40, On, 60, 100 }, { 160, Ctl, 1, 100 }, { 460, Up, 60, 64 } }, 900);
    // ---- where the portamento of the next note begins
    for (int legato : { 0, 1 }) for (int rate : { 95, 70 }) for (int k = 0; k < 4; ++k) { auto n = "next note " + std::to_string(legato) + " " + std::to_string(rate) + " " + std::to_string(k); auto m = k == 0 ? over : k == 1 ? apart : k == 2 ? first : std::vector<Message>{ { 0, On, 60, 100 }, { 60, On, 72, 100 }, { 120, On, 48, 100 }, { 220, Up, 48, 64 }, { 300, Up, 72, 64 }, { 380, Up, 60, 64 } }; m.push_back({ 550, On, 65, 100 }); m.push_back({ 800, Up, 65, 64 }); add(n, Edit(glide).common("legato", legato).common("portaRate", rate), m, 1200); }
    for (int s : { 131, 132 }) { auto m = over; m.push_back({ 500, On, 65, 100 }); m.push_back({ 600, On, 67, 100 }); m.push_back({ 700, Up, 65, 64 }); m.push_back({ 800, Up, 67, 64 }); add("mono, next note, source " + std::to_string(s), Edit(glide).common("porta", 0).set("pitch", "keyTrack", 0).set("pitch", "src1", s).set("pitch", "depth", raw("ct", 1200)), m, 1100); }
    add("reverse trigger, a delay and the pedal", plain().set("playing", "trigger", 1).set("playing", "minDelay", delay(.1)), { { 0, On, 60, 100 }, { 50, Ctl, 64, 127 }, { 200, Up, 60, 64 }, { 400, Ctl, 64, 0 } }, 900);
    for (int porta : { 0, 1 }) add("mono, reverse trigger, first key up " + std::to_string(porta), Edit(glide).common("porta", porta).set("playing", "trigger", 1), first, 900);
    // ---- many voices, and all of them off
    auto spread = [](std::vector<Message>& m) { int k = 0; for (auto& x : m) if (x.status == Up) x.ms = 1000 + 10 * k++; };
    { std::vector<Message> m; for (int i = 0; i < 28; ++i) m.push_back({ i * 30, On, 40 + i, 100 }); for (int i = 0; i < 28; ++i) m.push_back({ 1000, Up, 40 + i, 64 }); spread(m); add("28 keys", plain(), m, 1700); }
    { std::vector<Message> m; for (int i = 0; i < 30; ++i) m.push_back({ i * 30, On, 40 + i * 11 % 30, 100 }); for (int i = 0; i < 30; ++i) m.push_back({ 1000, Up, 40 + i, 64 }); spread(m); add("30 keys, mixed", plain(), m, 1700); m.clear(); for (int i = 0; i < 28; ++i) m.push_back({ i * 30, On, 80 - i, 100 }); for (int i = 0; i < 28; ++i) m.push_back({ 1000, Up, 80 - i, 64 }); spread(m); add("28 keys down", plain(), m, 1700); }
    { std::vector<Message> m; for (int i = 0; i < 28; ++i) { m.push_back({ i * 30, On, 40 + i, 100 }); if (i % 3) m.push_back({ i * 30 + 50, Up, 40 + i, 64 }); } for (int i = 0; i < 28; i += 3) m.push_back({ 1000, Up, 40 + i, 64 }); std::stable_sort(m.begin(), m.end(), [](auto& a, auto& b) { return a.ms < b.ms; }); add("28 short notes", plain().amp(4, 0, 3), m, 1500); }
    add("all notes off", plain(), { { 0, On, 60, 100 }, { 60, On, 72, 100 }, { 200, Ctl, 123, 0 } }, 800);
    for (auto& s : o) if (!s.name.compare(0, 9, "bend mode")) s.slack = 50; else if (s.name == "portamento time 64" || !s.name.compare(0, 9, "next note")) s.cents = 110; // a glide stops where the key goes up
    return o;
}

/** played before each of them, so that the portamento always starts from the same key */
inline Scene before() { return { "before", plain().common("mono", 1).common("porta", 1).common("portaRate", 127).p, all_bank(), { { 0, 0x90, 60, 100 }, { 60, 0x80, 60, 64 } }, 100 }; }

/** "" if both are the same; else what differs. The original looks at the keys every 20 ms, so all times can differ by that much */
inline std::string compare(const Scene& s, const Tracks& original, const Tracks& mine) {
    const double slack = s.slack;
    std::ostringstream o; auto list = [](const Tracks& all) { std::ostringstream t; for (auto& x : all) t << " " << std::lround(x.start) << "-" << std::lround(x.end); return t.str(); };
    if (original.size() != mine.size()) { o << mine.size() << " voices, not " << original.size() << ":" << list(mine) << "; not" << list(original); return o.str(); }
    auto cents = [](int rate) { return 1200 * std::log2(std::max(1, rate) / 32768.); }; std::vector<bool> used(mine.size());
    for (auto& a : original) { // the best of those that are left
        double least = 1e9; std::string why; size_t which = 0;
        for (size_t n = 0; n < mine.size(); ++n) if (!used[n]) {
            auto& b = mine[n]; double cost = 0; std::ostringstream w; auto wrong = [&](double by, double most, const char* what, double at, double got, double want) { if (by <= most) return; if (by / most > cost) { w.str(""); w << what << " at " << std::lround(at) << " ms is " << got << ", not " << want; } cost = std::max(cost, by / most); };
            wrong(std::abs(a.start - b.start), slack, "the start", a.start, b.start, a.start); wrong(std::abs(a.end - b.end), slack + 20, "the end", a.start, b.end, a.end);
            for (size_t i = 0; i < a.times.size(); ++i) { double t = a.times[i], low = 1e9, high = -1e9, soft = 1e9, loud = -1e9; if (t < std::max(a.start, b.start) || t > std::min(a.end, b.end) - 25) continue;
                for (size_t k = 0; k < b.times.size(); ++k) if (std::abs(b.times[k] - t) <= slack) { double c = cents(b.rates[k]), l = synth::levelUnits(b.levels[k]) / 200; low = std::min(low, c); high = std::max(high, c); soft = std::min(soft, l); loud = std::max(loud, l); }
                if (low > high) continue; double c = cents(a.rates[i]), l = synth::levelUnits(a.levels[i]) / 200; wrong(std::max(low - c, c - high), s.cents, "the pitch", t, c < low ? low : high, c); if (l > -60 || loud > -60) wrong(std::max(soft - l, l - loud), s.level, "the level", t, l < soft ? soft : loud, l); }
            if (cost < least) { least = cost; why = w.str(); which = n; }
        }
        used[which] = true; if (least > 1) o << (o.str().empty() ? "" : "; ") << "voice of " << std::lround(a.start) << " ms: " << why;
    }
    if (!o.str().empty()) o << " |" << list(mine) << "; original" << list(original); return o.str();
}
}
