// The new K2VAST engine (stage 2). It plays K2000 objects without the original operating system and uses nothing from engine/.
// Now it plays programs with all their layers and controls, without DSP functions and without the effect. Everything inside it runs at 48000 Hz.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include "player/sound_engine.h"

namespace kv::synth {
/** for the tests: what the control part gives to the sound part of a voice, with the time in frames of 48000 Hz */
struct Shown { int64_t frame; uint64_t voice /* another number for each voice that starts */; enum What { Starts, Goes, Ends } what; int level, rate; };
/** romFiles: the sample ROMs by the names of their parts, as in player::RomSet; builtIn: the objects of the setup ROM. Both can be empty */
std::unique_ptr<player::SoundEngine> makeSynth(const std::map<std::string, Bytes>& romFiles = {}, Objects builtIn = {}, std::function<void(const Shown&)> watch = {});
}
