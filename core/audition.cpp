#include "audition.h"
#include "keymap_edit.h"
#include "program.h"

namespace kv {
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
}
