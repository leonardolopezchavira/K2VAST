// Objects for the tests: sine waves, so that the pitch says which sample plays.
#pragma once
#include <cmath>
#include "core/audio_file.h"
#include "core/keymap_edit.h"
#include "core/program.h"
#include "core/setup_edit.h"
namespace objects {
using namespace kv;
inline ObjectPtr sine(int id, double hz, double seconds = .5) {
    std::vector<int16_t> v; for (int i = 0; i < int(44100 * seconds); ++i) v.push_back(int16_t(std::lround(20000 * std::sin(2 * M_PI * hz * i / 44100))));
    return audio::build("Sine " + std::to_string(int(hz)), { v }, 44100, {})->withHash(makeHash(id, Sample_));
}
inline keymap::Ptr keys(int id, int sid) { return keymap::assign(keymap::newKeymap(id, "Keymap " + std::to_string(id)), 0, 0, 127, sid, 1); }
inline prog::Ptr program(int id, int km) { return prog::set(prog::newProgram(id, "Test " + std::to_string(id)), 0, prog::field("keymap", "keymap"), km); }
inline Objects bank(std::initializer_list<ObjectPtr> l) { Objects o; for (auto& x : l) o[x->hash] = x; return o; }
}
