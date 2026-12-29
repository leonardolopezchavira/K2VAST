// Counts what the factory sounds of all setup ROMs in a folder use: algorithms, DSP functions, FUNs, LFO shapes, playback modes and
// effect types. It says which of them the new engine needs first. The output has numbers and names of functions only.
//   rom_usage <folder with ROM files> <output.md>
#include <algorithm>
#include <cstdio>
#include <set>
#include "core/effect_edit.h"
#include "core/program.h"
#include "library/library.h"
#include "player/host.h"
#include "player/planner.h"
using namespace kv;
namespace {
struct Count { int layers = 0, programs = 0; };
struct Table { std::string title, what; std::map<int, Count> n; std::map<int, std::string> names; };
/** all values of a layer that name a control source */
std::set<int> sourcesOf(const Program& p, int layer) {
    std::set<int> o; auto add = [&](const prog::Fields& l) { for (auto& f : l) if (f.kind == prog::Kind::Source) o.insert(prog::get(p, layer, f)); };
    for (auto& g : prog::layerGroups()) add(g.fields);
    for (auto& g : prog::envctlGroups()) add(g.fields);
    for (auto& m : prog::modulators(false)) add(m.fields);
    for (auto& b : prog::blocks(p, layer)) for (auto& g : b.pages) add(prog::inputFields(g.block, g.page));
    return o;
}
}
int main(int argc, char** v) {
    if (argc < 3) { printf("rom_usage <folder with ROM files> <output.md>\n"); return 1; }
    try {
        auto roms = player::findRoms(v[1]); enum { Alg, Fun, Equation, Shape, Mode, Fx }; Table t[] = { { "Algorithms", "Algorithm", {}, {} }, { "DSP functions", "Function", {}, {} }, { "FUN equations", "Equation", {}, {} }, { "LFO shapes", "Shape", {}, {} }, { "Sample playback modes", "Mode", {}, {} }, { "Effect types (programs and setups)", "Type", {}, {} } };
        int programs = 0, layers = 0, setups = 0, noEffect = 0; std::map<int, int> layerCount; std::vector<std::set<int>> needs; // the functions of each program
        for (auto& version : roms.versions()) {
            roms.use(version); auto all = player::setupObjects(roms);
            for (auto& [h, o] : all) {
                std::set<int> fx; bool sound = false;
                for (int u : player::uses(*o)) if (hashType(u) == Effect_) { auto i = all.find(u); if (auto x = i == all.end() ? nullptr : as<Plain>(i->second)) fx.insert(effect::type(*x)); }
                if (as<Setup>(o)) { ++setups; sound = true; }
                else if (auto p = as<Program>(o)) {
                    sound = true; ++programs; ++layerCount[p->layers()]; std::set<int> own[5];
                    for (int l = 0; l < p->layers(); ++l) {
                        ++layers; auto use = [&](int table, std::set<int> what) { for (int x : what) { ++t[table].n[x].layers; own[table].insert(x); } };
                        int a = prog::get(*p, l, prog::algorithmField()); use(Alg, { a }); t[Alg].names[a] = std::to_string(a); std::set<int> f;
                        for (auto& b : prog::blocks(*p, l)) if (prog::functionName(b.code) != "NONE") { f.insert(b.code); t[Fun].names[b.code] = prog::functionName(b.code); }
                        use(Fun, f); auto used = sourcesOf(*p, l); std::set<int> eq, shapes;
                        for (auto& m : prog::modulators(false)) { // only those that something listens to
                            bool wanted = std::any_of(used.begin(), used.end(), [&](int s) { auto n = prog::sourceName(s); return n == m.name || n == "G" + m.name || n == m.name + "ph" || n == "G" + m.name + "ph"; }); if (!wanted) continue;
                            for (auto& q : m.fields) if (q.id == "fun" || q.id == "shape") { int x = prog::get(*p, l, q); (q.id == "fun" ? eq : shapes).insert(x); t[q.id == "fun" ? Equation : Shape].names[x] = q.text(x); }
                        }
                        use(Equation, eq); use(Shape, shapes); if (prog::usesKeymap(a)) { auto& m = prog::field("keymap", "playback"); int x = prog::get(*p, l, m); use(Mode, { x }); t[Mode].names[x] = m.text(x); }
                    }
                    for (int i = Alg; i <= Mode; ++i) for (int x : own[i]) ++t[i].n[x].programs; needs.push_back(own[Fun]);
                }
                if (sound) { if (fx.empty()) ++noEffect; for (int x : fx) { ++t[Fx].n[x].programs; t[Fx].names[x] = effect::typeName(x); } }
            }
        }
        std::string s = "# What the factory sounds use\n\n" + std::to_string(programs) + " programs with " + std::to_string(layers) + " layers, and " + std::to_string(setups) + " setups, of " + std::to_string(roms.versions().size()) + " setup ROM versions. Made by `tools/rom_usage.cpp`.\n";
        for (auto& x : t) {
            bool fx = &x == &t[Fx]; std::vector<std::pair<int, Count>> l(x.n.begin(), x.n.end()); std::stable_sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.second.programs > b.second.programs; });
            s += "\n## " + x.title + "\n\n" + std::to_string(l.size()) + " are in use." + (fx ? " " + std::to_string(noEffect) + " sounds name no effect of their ROM." : "") + "\n\n| " + x.what + (fx ? " | Sounds |\n|---|---|\n" : " | Programs | Layers |\n|---|---|---|\n");
            for (auto& [k, c] : l) { auto n = x.names[k]; for (size_t i = 0; (i = n.find('|', i)) != std::string::npos; i += 2) n.insert(i, "\\"); s += "| " + n + " | " + std::to_string(c.programs) + (fx ? "" : " | " + std::to_string(c.layers)) + " |\n"; }
        }
        // the next function is the one with which the most programs become complete; if none does, the one that most programs need
        s += "\n## Order for the DSP functions\n\nWith this order the most programs are complete early.\n\n| Step | Function | Programs that are complete |\n|---|---|---|\n"; std::set<int> have, left; for (auto& n : needs) left.insert(n.begin(), n.end());
        for (int step = 1; !left.empty(); ++step) {
            int best = 0; std::array<int, 3> score{ -1, 0, 0 };
            for (int f : left) { std::array<int, 3> c{}; for (auto& n : needs) { int missing = 0; for (int x : n) missing += !have.count(x) && x != f; if (!missing) ++c[0]; if (missing == 1 && n.count(f)) ++c[1]; c[2] += int(n.count(f)); } if (c > score) { score = c; best = f; } }
            have.insert(best); left.erase(best); s += "| " + std::to_string(step) + " | " + prog::functionName(best) + " | " + std::to_string(score[0]) + " |\n";
        }
        library::writeFileBytes(v[2], Bytes(s.begin(), s.end())); printf("%s", s.c_str());
    } catch (const std::exception& e) { printf("%s\n", e.what()); return 1; }
}
