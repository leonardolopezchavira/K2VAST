// What the original K2000 system writes to its sound chips, with the time. The new engine (synth/) is compared with it, so that
// its control values and its sound can be tested apart. Only for tests and tools.
#pragma once
#include <functional>
#include "sound_engine.h"

namespace kv::player {
/** Addresses: 5Fxxxx is the sample chip with 24 voices of 32 bytes; 60xxxx and 68xxxx are the two DSP chips; Effects is the
    line to the effects unit and the panel, one byte at a time. */
struct ChipWrite {
    static constexpr uint32_t Samples = 0x5F0000, Dsp1 = 0x600000, Dsp2 = 0x680000, Effects = 0x4FFD99;
    static constexpr double ClocksPerSecond = 16e6;
    uint64_t clock; // since the system started
    uint32_t address; uint16_t value; uint8_t size; // 1 or 2 bytes
};
/** Starts the original system again, and gives every write from its first instruction on. The calls come from the threads that
    load and render. An empty function stops it. Throws Error if this is another engine. */
void recordChips(SoundEngine& original, std::function<void(const ChipWrite&)> to);
/** what the chips have at an even address now */
uint16_t chipRegister(SoundEngine& original, uint32_t address);
}
