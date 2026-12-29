// Runs the script that tests/compare/compare.js makes, and prints a result for each line. compare.js does the same with KurzFiler.
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include "../../core/audio_file.h"
#include "../../core/keymap_edit.h"
#include "../../core/program.h"
#include "../../core/sample_edit.h"
#include "../../core/setup_edit.h"
#include "../../core/sysex.h"
using namespace kv;
static std::string hex(const Bytes& b) { uint32_t h = 2166136261u; for (uint8_t x : b) h = (h ^ x) * 16777619u; char t[32]; snprintf(t, sizeof t, "%zu:%08x", b.size(), h); return t; }
static Bytes load(const std::string& p) { std::ifstream f(p, std::ios::binary); if (!f) throw Error("no file " + p); return { std::istreambuf_iterator<char>(f), {} }; }
static std::vector<prog::Field> allFields() {
    std::vector<prog::Field> o; auto add = [&](const prog::Fields& l) { o.insert(o.end(), l.begin(), l.end()); };
    for (auto& g : prog::programGroups()) add(g.fields);
    for (auto& m : prog::modulators(true)) add(m.fields);
    for (auto& g : prog::layerGroups()) add(g.fields);
    o.push_back(prog::algorithmField()); o.push_back(prog::ampModeField()); for (auto& g : prog::envctlGroups()) add(g.fields);
    for (int t : { 33, 34, 35 }) { auto& e = prog::envelope(t); for (auto& p : e.points) { if (p.level) o.push_back(*p.level); o.push_back(p.time); } o.push_back(e.loop); o.push_back(e.count); }
    for (auto& m : prog::modulators(false)) add(m.fields);
    for (const char* p : { "AMP", "FRQ", "AMT", "DRV", "EVN", "ODD", "DEP", "WRP", "PWM", "RES", "WID", "PCH", "LF", "POS", "XFD", "SEP" }) for (int b = 1; b <= 4; ++b) add(prog::inputFields(b, p));
    add(prog::outputFields(3)); add(prog::outputFields(4)); return o;
}
static std::string describe(const Objects& all) {
    std::string s; for (auto& [h, o] : all) { s += std::to_string(h) + "=" + std::to_string(o->id()) + "=" + o->name + "=" + o->description() + "=" + hex(o->body()) + "<"; for (int d : o->dependants()) s += std::to_string(d) + ","; s += "> "; }
    return s;
}
int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::ifstream script(argv[1]); std::string line; auto fields = allFields(); auto& sf = setup::fields();
    prog::Ptr p, one; keymap::Ptr k; setup::Ptr u; sample::Ptr s; Objects objects;
    while (std::getline(script, line)) {
        std::istringstream in(line); std::string op; in >> op; std::vector<int> a; std::string rest;
        auto ints = [&] { int v; while (in >> v) a.push_back(v); }; auto word = [&] { std::getline(in >> std::ws, rest); };
        std::string out;
        try {
            if (op == "field") {
                ints(); auto& f = fields.at(size_t(a[0])); out = f.id + "|" + f.label + "|" + std::to_string(f.tag) + "|" + std::to_string(f.byte) + "|" + std::to_string(f.min) + "|" + std::to_string(f.max);
                for (int v = f.min - 2; v <= f.max + 2; ++v) { if (f.kind != prog::Kind::Num && (v < 0 && f.min >= 0)) continue; auto t = f.text(v); auto b = f.parse(t); out += "|" + t + ">" + (b ? std::to_string(*b) : "null"); }
            } else if (op == "parse") { int i; in >> i; word(); auto b = fields.at(size_t(i)).parse(rest); out = b ? std::to_string(*b) : "null"; }
            else if (op == "count") out = std::to_string(fields.size());
            else if (op == "krz") {
                word(); auto f = readFile(load(rest)); objects = f.objects; out = describe(objects) + std::to_string(f.warnings.size()) + " " + hex(writeFile(objects, false)) + " " + hex(writeFile(objects, true));
                Objects two = objects; importObjects(two, objects); importObjects(two, objects, Fill::Append); out += " " + hex(writeFile(two, false));
                for (auto& [h, o] : objects) { out += " "; for (int d : dependantsRecursive(objects, h)) out += std::to_string(d) + ","; for (int d : users(objects, h)) out += "u" + std::to_string(d); }
            } else if (op == "audio") { word(); auto x = audio::read(load(rest), "Some Name.wav"); out = x->name + " " + hex(x->body()) + " " + x->description(); for (auto& h : x->headers) out += " " + hex(Bytes(h.sound.data(), h.sound.data() + h.sound.size)); for (auto& w : audio::toWav(*x)) out += " " + w.name + " " + hex(w.data); }
            else if (op == "newprog") { p = prog::newProgram(200, "Test"); out = hex(p->body()); }
            else if (op == "takeprog") { ints(); p = as<Program>(objects.at(a[0])); out = prog::whyNotEditable(*p).substr(0, 20); }
            else if (op == "takekm") { ints(); k = as<Keymap>(objects.at(a[0])); out = std::to_string(keymap::ranges(*k).size()); }
            else if (op == "takesmp") { ints(); s = as<Sample>(objects.at(a[0])); out = sample::whyNotEditable(*s).substr(0, 10); }
            else if (op == "set") { ints(); auto& f = fields.at(size_t(a[1])); p = prog::set(p, a[0], f, a[2]); auto [lo, hi] = prog::limits(*p, a[0], f); out = std::to_string(prog::get(*p, a[0], f)) + " " + std::to_string(lo) + " " + std::to_string(hi) + " " + hex(p->body()); }
            else if (op == "alg") { ints(); p = prog::setAlgorithm(p, a[0], a[1]); out = hex(p->body()); for (auto& b : prog::blocks(*p, a[0])) { out += " " + std::to_string(b.block) + "/" + std::to_string(b.width) + "/" + std::to_string(b.code) + "/" + prog::functionName(b.code); for (auto& g : b.pages) out += "," + std::to_string(g.block) + g.page; } }
            else if (op == "fn") { ints(); auto b = prog::blocks(*p, a[0]); auto& x = b.at(size_t(a[1]) % b.size()); p = prog::setFunction(p, a[0], x.block, x.choices[size_t(a[2]) % x.choices.size()]); out = hex(p->body()); }
            else if (op == "add") p = prog::addLayer(p); else if (op == "dup") { ints(); p = prog::duplicateLayer(p, a[0]); } else if (op == "del") { ints(); p = prog::deleteLayer(p, a[0]); }
            else if (op == "mv") { ints(); p = prog::moveLayer(p, a[0], a[1]); } else if (op == "take") { ints(); one = prog::takeLayer(p, a[0]); out = hex(one->body()); } else if (op == "put") p = prog::putLayer(p, one);
            else if (op == "bytes") { auto b = sysex::programBytes(*p); out = hex(b); auto g = sysex::fileSegments(b); if (g) out += " " + hex(p->withSegments(*g)->body()); }
            else if (op == "write") { ints(); auto o = objects.at(a[0]); Bytes b = sysex::objectBytes(*o, 0x2000000 + a[1]); auto m = sysex::write(0, a[0], o->name, b); auto r = sysex::parse(m); out = hex(m) + " " + std::to_string(r->ok) + r->name + std::to_string(r->id) + " " + std::to_string(r->type) + " " + hex(r->data) + hex(sysex::dir(0, a[0])) + hex(sysex::readObject(0, a[0])); }
            else if (op == "newkm") k = keymap::newKeymap(200, "Km");
            else if (op == "kassign") { ints(); k = keymap::assign(k, a[0], a[1], a[2], a[3], a[4]); } else if (op == "ktune") { ints(); k = keymap::shiftTuning(k, a[0], a[1], a[2], a[3]); } else if (op == "kvol") { ints(); k = keymap::shiftVolume(k, a[0], a[1], a[2], a[3]); }
            else if (op == "krem") { ints(); k = keymap::removeSample(k, a[0]); } else if (op == "kspread") { ints(); auto i = keymap::sampleInfo({}, a[3]); k = keymap::spread(k, a[0], a[1], a[2], a[3], i->roots); out = i->name; for (auto& r : i->roots) out += r.name + std::to_string(r.root) + ","; }
            else if (op == "korig") { ints(); k = keymap::originalPitch(k, a[0], a[1], a[2], a[3]); } else if (op == "kresize") { ints(); auto z = keymap::zoneAt(keymap::ranges(*k).at(size_t(a[0])).keys, a[1]); k = keymap::resize(k, a[0], z.lo, z.hi, a[2], a[3]); }
            else if (op == "kaddv") { ints(); k = keymap::addVelocity(k, a[0]); } else if (op == "kdelv") { ints(); k = keymap::deleteVelocity(k, a[0]); } else if (op == "kcross") { ints(); k = keymap::setCrossover(k, a[0], a[1]); }
            else if (op == "kparts") { ints(); out = std::to_string(keymap::coarse(a[0])) + " " + std::to_string(keymap::fine(a[0])); }
            else if (op == "newsetup") { ints(); u = setup::newSetup(200, "Setup", a); }
            else if (op == "uset") { ints(); auto& f = sf.at(size_t(a[1])); u = setup::set(u, a[0], f, a[2]); int v = setup::get(*u, a[0], f); out = std::to_string(v) + setup::text(f, v) + " " + f.label; auto q = setup::parse(f, setup::text(f, v)); if (f.kind == setup::Kind::Number || f.kind == setup::Kind::Note) out += q ? std::to_string(*q) : "null"; for (auto [x, y] : setup::conflicts(*u)) out += "c" + std::to_string(x) + std::to_string(y); out += " " + std::to_string(setup::freeChannel(*u, a[0])) + u->description(); for (int d : u->dependants()) out += "," + std::to_string(d); }
            else if (op == "smove") { ints(); s = sample::move(s, a[0], sample::Point(a[1]), a[2]); auto v = sample::view(*s, a[0]); out = std::to_string(v.start) + " " + std::to_string(v.alt) + " " + std::to_string(v.loop) + " " + std::to_string(v.end) + " " + std::to_string(v.frames) + " " + std::to_string(sample::snap(v.channels[0], sample::Point(a[1]), a[2])); auto z = sample::nextZero(v.channels[0], sample::Point(a[1]), std::max(0, std::min(v.frames - 1, a[2])), a[2] & 1 ? 1 : -1); out += " " + (z ? std::to_string(*z) : "null"); }
            else if (op == "sloop") { ints(); s = sample::setLooped(s, a[0], a[1]); }
            else if (op == "note") { word(); auto n = parseNote(rest); out = n ? std::to_string(*n) + noteName(*n) : "null"; }
            else if (op == "clean") { word(); out = cleanName(rest); }
            else out = "?";
            if ((op[0] == 'k' || op == "newkm") && op != "krz" && k) out += " " + hex(k->body());
            if (op[0] == 'u') out += " " + hex(u->body());
            if ((op == "smove" || op == "sloop") && s) { Objects l{ { s->hash, s } }; out += " " + hex(writeFile(l, false)); }
            if (op == "add" || op == "dup" || op == "del" || op == "mv" || op == "put") out += hex(p->body());
        } catch (const std::exception& e) { out = "error"; if (argc > 2) out += std::string(" ") + e.what(); }
        std::cout << out << "\n";
    }
}
