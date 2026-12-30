// The new K2VAST engine (stage 2). It plays K2000 objects without the original operating system and uses nothing from engine/.
// Now it plays programs with all their layers and controls, without DSP functions and without the effect. Everything inside it runs at 48000 Hz.
#pragma once
#include <map>
#include <memory>
#include "player/sound_engine.h"

namespace kv::synth {
/** romFiles: the sample ROMs by the names of their parts, as in player::RomSet; builtIn: the objects of the setup ROM. Both can be empty */
std::unique_ptr<player::SoundEngine> makeSynth(const std::map<std::string, Bytes>& romFiles = {}, Objects builtIn = {});
}
