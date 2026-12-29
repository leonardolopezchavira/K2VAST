#include "planner.h"
#include <algorithm>
#include <cstring>
#include <functional>
#include <set>
#include "core/keymap_edit.h"
#include "core/program.h"
#include "core/setup_edit.h"
#include "core/sysex.h"

namespace kv::player {
namespace {
uint64_t mix(uint64_t h, const uint8_t* p, size_t n) { // fast enough for 64 MB of samples
    h ^= n * 0x9e3779b97f4a7c15ull;
    for (; n >= 8; p += 8, n -= 8) { uint64_t v; memcpy(&v, p, 8); h = (h ^ v) * 0xff51afd7ed558ccdull; h ^= h >> 32; }
    uint64_t v = 0; if (n) memcpy(&v, p, n); h = (h ^ v) * 0xc4ceb9fe1a85ec53ull; return h ^ h >> 29;
}
uint64_t mix(uint64_t h, uint64_t v) { uint8_t b[8]; memcpy(b, &v, 8); return mix(h, b, 8); }
uint64_t mix(uint64_t h, const Bytes& b) { return mix(h, b.data(), b.size()); }
uint64_t mix(uint64_t h, const std::string& s) { return mix(h, reinterpret_cast<const uint8_t*>(s.data()), s.size()); }

/** built-in objects are below 200. The setup ROM of the K2VX has 600 to 799, and the optional ROMs have 800 to 999. So K2VAST uses 200 to 599 */
bool canBeBuiltIn(int hash) {
    int id = hashID(hash); if (hashType(hash) == Effect_ && !prog::romEffectName(hash & 255).empty()) return true;
    return hashType(hash) == Effect_ ? id >= 600 : id < 200 || id >= 600;
}
int firstFree(int type, const std::map<int, bool>& taken) {
    if (type == Effect_) { for (int b = 48; b < 88; ++b) if (!taken.count(prog::effectHash(b))) return prog::effectHash(b); return 0; }
    for (int id = 200; id < 600; ++id) if (id != Slot && !taken.count(makeHash(id, type))) return makeHash(id, type);
    return 0;
}
/** a copy with the numbers that the objects have in the engine */
ObjectPtr renumbered(const ObjectPtr& o, const std::map<int, int>& to) {
    auto id = [&](int hash) { auto i = to.find(hash); return i == to.end() ? hashID(hash) : hashID(i->second); };
    if (auto p = as<Program>(o)) {
        auto segs = p->segments;
        for (auto& s : segs) {
            if (s.tag == 64) for (size_t at : { 7u, 11u }) if (int k = s.data[at] << 8 | s.data[at + 1]) { int n = id(makeHash(k, Keymap_)); s.data[at] = uint8_t(n >> 8); s.data[at + 1] = uint8_t(n); }
            if (s.tag == 15 && s.data[1]) { auto i = to.find(prog::effectHash(s.data[1])); if (i != to.end()) s.data[1] = uint8_t(i->second); }
        }
        return segs == p->segments ? o : p->withSegments(std::move(segs));
    }
    if (auto k = as<Keymap>(o)) {
        auto sid = [&](int s) { return s ? (s & ~1023) | id(makeHash(s & 1023, Sample_)) : 0; }; // the bits above the number stay
        auto c = std::make_shared<Keymap>(*k); c->sampleID = sid(k->sampleID); bool changed = c->sampleID != k->sampleID;
        if (k->perEntrySamples()) for (auto& m : c->maps) for (auto& e : m) { int n = sid(e.sid); changed = changed || n != e.sid; e.sid = n; }
        if (!changed) return o;
        c->raw.reset(); return c;
    }
    if (auto u = as<Setup>(o)) {
        if (!u->problem().empty()) return o;
        Bytes d = u->data;
        for (int z = 0; z < Setup::Zones; ++z) if (int own = u->ownProgram(z)) { int n = id(makeHash(own & 1023, Program_)); auto at = size_t(Setup::Head + z * Setup::Zone + 2); d[at] = uint8_t(n >> 8); d[at + 1] = uint8_t(n); }
        if (d[2]) { auto i = to.find(prog::effectHash(d[2])); if (i != to.end()) d[2] = uint8_t(i->second); }
        return u->withData(std::move(d));
    }
    return o;
}
}

std::vector<int> uses(const Object& o) {
    std::set<int> s;
    if (auto u = dynamic_cast<const Setup*>(&o)) {
        if (!u->problem().empty()) return {};
        for (int z = 0; z < Setup::Zones; ++z) if (setup::isLocal(*u, z)) if (int id = u->programID(z)) s.insert(makeHash(id & 1023, Program_));
        if (u->data[2]) s.insert(prog::effectHash(u->data[2]));
    } else if (auto p = dynamic_cast<const Program*>(&o)) {
        if (!prog::whyNotEditable(*p).empty()) return o.dependants();
        int n = p->layers();
        for (int l = 0; l < n; ++l) {
            if (!prog::usesKeymap(prog::get(*p, l, prog::algorithmField()))) continue;
            s.insert(makeHash(prog::get(*p, l, prog::field("keymap", "keymap")), Keymap_));
            if (prog::get(*p, l, prog::field("keymap", "stereo"))) s.insert(makeHash(prog::get(*p, l, prog::field("keymap", "keymap2")), Keymap_));
        }
        s.erase(makeHash(0, Keymap_));
        if (int fx = prog::get(*p, prog::Global, prog::field("effect", "effect"))) s.insert(prog::effectHash(fx));
    } else return o.dependants();
    return { s.begin(), s.end() };
}
ObjectPtr audition(const ObjectPtr& o, Objects& bank) {
    ObjectPtr x = o; bool stereo = false; int keymap = 1;
    if (auto s = as<Sample>(o)) {
        // the sound whose root key is nearest plays on each key, at its own pitch
        std::vector<keymap::Root> roots; for (int h : s->soundIndexes()) roots.push_back({ h + 1, s->headers[size_t(h)].rootKey, "" });
        stereo = s->stereo(); bank[o->hash] = o; auto k = keymap::newKeymap(998, o->name); k = keymap::spread(k, 0, 0, 127, o->id(), roots); bank[k->hash] = k; x = k;
    }
    if (auto k = as<Keymap>(x)) {
        bank[x->hash] = x; keymap = x->id();
        for (int h : k->dependants()) if (auto i = bank.find(h); i != bank.end()) if (auto s = as<Sample>(i->second)) stereo = stereo || s->stereo();
    } else if (o->type() == Effect_) bank[o->hash] = o;
    else return o;
    auto p = prog::newProgram(999, o->name);
    p = prog::set(p, 0, prog::field("keymap", "keymap"), keymap);
    if (stereo) { p = prog::set(p, 0, prog::field("keymap", "stereo"), 1); p = prog::set(p, 0, prog::field("keymap", "keymap2"), keymap); auto out = prog::outputFields(4); p = prog::set(p, 0, out[1], -7); p = prog::set(p, 0, out[2], 7); }
    if (o->type() == Effect_) { p = prog::set(p, prog::Global, prog::field("effect", "effect"), o->hash & 255); p = prog::set(p, prog::Global, prog::field("effect", "wetDry"), 50); }
    return p;
}

Planner::Key Planner::key(const ObjectPtr& o, const Objects& bank) {
    // The numbers of the objects that it uses are not a part of its content, but their content is.
    auto i = seen_.find(o.get()); Key h;
    if (i != seen_.end() && i->second.object.lock() == o) h = i->second.own;
    else {
        std::map<int, int> none; int n = 0; for (int d : uses(*o)) none[d] = makeHash(++n, 32); // numbers by position
        auto plain = renumbered(o, none); h = mix(uint64_t(o->type()), plain->body()); h = mix(h, o->name);
        if (auto s = as<Sample>(o)) for (auto& x : s->headers) if (x.sound) h = mix(h, x.sound.data(), x.sound.size);
        if (seen_.size() > 5000) seen_.clear();
        seen_[o.get()] = { o, h };
    }
    for (int d : uses(*o)) { auto b = bank.find(d); h = b == bank.end() ? mix(h, uint64_t(d)) : mix(h, key(b->second, bank)); }
    return h;
}
Plan Planner::plan(const ObjectPtr& root, const Objects& bank, bool fresh) {
    if (fresh) clear();
    Plan out; std::map<int, int> to; std::vector<ObjectPtr> need; std::set<int> known;
    // objects in the order in which they must go: a keymap after its samples, and a program after its keymaps
    std::function<void(const Object&, const std::string&)> add = [&](const Object& of, const std::string& name) {
        for (int h : uses(of)) {
            if (!known.insert(h).second) continue;
            auto i = bank.find(h); std::string what = std::string(typeName(h)) + " " + std::to_string(hashID(h));
            if (i != bank.end()) { add(*i->second, i->second->name); need.push_back(i->second); continue; }
            if (canBeBuiltIn(h)) { out.check.push_back({ h, what + ", which \"" + name + "\" uses, is not there and is not a built-in one." }); continue; }
            out.problems.push_back(what + ", which \"" + name + "\" uses, is not there.");
            if (hashType(h) == Effect_) to[h] = prog::effectHash(1); else to[h] = makeHash(hashType(h) == Program_ ? 199 : keymap::Silence, hashType(h));
        }
    };
    add(*root, root->name);
    auto place = [&](const ObjectPtr& o) -> bool { // false: there is no room
        int type = o->type(); auto k = std::pair{ type, key(o, bank) };
        if (auto i = slots_.find(k); i != slots_.end()) { to[o->hash] = i->second; return true; }
        auto s = as<Sample>(o); bool sound = s && sysex::hasSound(*s); int64_t frames = sound ? sysex::framesOf(*s) : 0;
        if (s && !sound) { out.problems.push_back("The sound of sample \"" + o->name + "\" is not there."); to[o->hash] = makeHash(keymap::Silence, Sample_); return true; }
        if (frames > SampleRam) { out.problems.push_back("Sample \"" + o->name + "\" does not go into the 64 MB of sample memory."); to[o->hash] = makeHash(keymap::Silence, Sample_); return true; }
        int hash = firstFree(type, taken_); if (!hash || next_ + frames > SampleRam) return false;
        Bytes data;
        try { data = sysex::objectBytes(*renumbered(o, to), SampleRam + next_); } catch (const Error& e) { out.problems.push_back(e.what()); to[o->hash] = makeHash(199, type); return true; }
        if (s) for (auto& h : s->headers) if (h.needsLoad()) { Sound part = h.sound; part.size = size_t(2 * h.frames()); out.sounds.push_back({ next_, part }); next_ += h.frames(); }
        out.items.push_back({ hash, o->name, std::move(data) }); taken_[hash] = true; slots_[k] = hash; to[o->hash] = hash; return true;
    };
    for (auto& o : need) if (!place(o)) {
        if (!fresh) { auto again = plan(root, bank, true); again.reset = true; return again; }
        out.problems.push_back("\"" + o->name + "\" does not go into the memory with the other objects.");
        to[o->hash] = o->type() == Effect_ ? prog::effectHash(1) : makeHash(o->type() == Program_ ? 199 : keymap::Silence, o->type());
    }
    out.items.push_back({ makeHash(Slot, root->type()), root->name, sysex::objectBytes(*renumbered(root, to)) });
    return out;
}
}
