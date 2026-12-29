// The new K2VAST engine (stage 2). It plays K2000 objects without the original operating system and uses nothing from engine/.
// Now it is only the frame: it starts, takes sounds and gives silence.
#pragma once
#include <memory>
#include "player/sound_engine.h"

namespace kv::synth {
std::unique_ptr<player::SoundEngine> makeSynth();
}
