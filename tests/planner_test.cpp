#include "player/planner.h"
#include "objects.h"
#include "test.h"
using namespace objects; using namespace kv::player;
static std::string list(const Plan& p) { std::string s; for (auto& i : p.items) s += std::string(typeName(i.hash)).substr(0, 1) + (hashType(i.hash) == Setup_ ? "u" : "") + std::to_string(hashID(i.hash)) + " "; return s + (p.reset ? "reset" : ""); }
int main() {
    auto s1 = sine(200, 440), s2 = sine(201, 660); auto k1 = keys(200, 200), k2 = keys(201, 201); auto p1 = program(200, 200), p2 = program(201, 201); auto file = bank({ s1, s2, k1, k2, p1, p2 });
    int64_t frames = as<Sample>(s1)->headers[0].frames(); Planner q;
    auto r = q.plan(p1, file); same("a program goes with its sample and keymap, in this order", list(r), "S200 K200 P599 "); ok("the sound starts at the first word", r.sounds.size() == 1 && r.sounds[0].at == 0);
    same("after a change, only the program goes", list(q.plan(prog::set(p1, 0, prog::field("pitch", "fine"), 9), file)), "P599 ");
    r = q.plan(p2, file); same("the next sample gets the next numbers", list(r), "S201 K201 P599 "); same("and goes after the first one", r.sounds.at(0).at, frames);
    // another file that uses the same numbers for other objects
    auto x1 = sine(200, 880); auto other = bank({ x1, k1, p1 }); same("another file with the same numbers gets free ones", list(q.plan(p1, other)), "S202 K202 P599 ");
    same("and the first one is still there", list(q.plan(p1, file)), "P599 ");
    Objects copy; for (auto& [h, o] : file) copy[h] = o->clone(); same("a second copy of a file sends nothing again", list(q.plan(p1, copy)), "P599 ");
    auto keymapOf = [](const Plan& p) { return p.items.back().data[48 + 224 - 16 * 4 - 32 + 12] << 8 | p.items.back().data[48 + 224 - 16 * 4 - 32 + 13]; };
    same("the program has the new number of the keymap", keymapOf(q.plan(p1, other)), 202);
    r = q.plan(p1, bank({ p1 })); ok("a keymap that is not there is told", r.problems.size() == 1 && list(r) == "P599 ", list(r)); same("and is silent", keymapOf(r), 168);
    r = q.plan(program(300, 1), {}); ok("a built-in keymap is only checked", r.problems.empty() && r.check.size() == 2, std::to_string(r.check.size()));
    auto u = setup::newSetup(200, "Split", { 200, 201 }); Planner n; same("a setup goes with its programs, keymaps and samples", list(n.plan(u, file)), "S200 K200 P200 S201 K201 P201 Su599 ");
    same("after a change, only the setup goes", list(n.plan(setup::set(u, 0, setup::field("high"), 50), file)), "Su599 ");
    // the sample memory
    std::vector<ObjectPtr> big; Planner m; auto half = [&](int id) { auto s = std::make_shared<Sample>(*as<Sample>(s1)); s->hash = makeHash(id, Sample_); s->name = "Big " + std::to_string(id); auto& h = s->headers[0]; Bytes d(2 * 0x1200000); d[size_t(id)] = 1; h.sound = Sound::of(d); h.end = 0x1200000 - 1; h.loop = 0; return s; };
    auto b1 = half(200), b2 = half(201); auto large = bank({ b1, b2, k1, k2 }); m.plan(p1, large); r = m.plan(p2, large); same("when the memory is full, it starts again", list(r), "S200 K200 P599 reset"); ok("with the sound at the first word", r.sounds.at(0).at == 0);
    auto both = m.plan(u, bank({ b1, b2, k1, k2, p1, p2 })); ok("a setup that is too large is told", both.problems.size() == 1, std::to_string(both.problems.size()));
    // more objects than numbers
    Planner f; bool good = true, again = false; for (int i = 0; i < 1200; ++i) { auto k = keymap::assign(k1, 0, i % 120, i % 120 + 3, 200, 2 + i / 120); r = f.plan(p1, bank({ s1, k })); good = good && r.problems.empty(); again = again || r.reset; } ok("1200 keymaps in a row all play", good && again);
    // hearing other objects
    Objects l = bank({ s1 }); auto a = audition(s1, l); same("a sample plays through a program and a keymap", list(Planner().plan(a, l)), "S200 K200 P599 ");
    l = file; a = audition(k2, l); same("a keymap plays through a program", list(Planner().plan(a, l)), "S200 K200 P599 ");
    ObjectPtr fx = std::make_shared<Plain>(prog::effectHash(60), "Fx", Bytes(20)); l = {}; a = audition(fx, l); same("an effect plays through a program", list(Planner().plan(a, l)), "E200 P599 ");
    printf(failures ? "%d failed\n" : "All passed\n", failures); return failures ? 1 : 0;
}
