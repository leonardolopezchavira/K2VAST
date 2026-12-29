// A program, ready to play: all that the audio thread needs from the program, its keymaps and its samples.
// It does not change after it is made, and several notes can use it while another one already plays.
#pragma once
#include <atomic>
#include <memory>
#include <string>
#include "control.h"
#include "core/krz.h"

namespace kv::synth {
using Words = std::vector<int16_t>;

/** the sample ROMs: the four of each K2000, the Orchestral board and the Contemporary board */
struct RomPart { int64_t at = 0; /* the address of the first word, as sample headers have it */ std::shared_ptr<const Words> words; };
using SampleRom = std::vector<RomPart>;
/** files: by the names of the parts, as in player::RomSet. Parts that are not complete are left out. All copies of the plug-in in one host share the memory */
SampleRom sampleRom(const std::map<std::string, Bytes>& files);

enum class Playback { Normal, Reverse, BothWays, Noise };
/** what the sample player gets: places in words */
struct Range { const int16_t* data = nullptr; int64_t size = 0, start = 0, loop = 0, end = 0; Playback mode = Playback::Normal; };

/** one sound of a sample */
struct Zone {
    const int16_t* data = nullptr; int64_t size = 0, start = 0, alt = 0, loop = 0, end = 0;
    int volume = 0, altVolume = 0 /* units */, maxPitch = 0 /* cents */; NaturalEnvelope envelope, altEnvelope; bool rings = false; // as drums do: the key up does not stop it
};
struct Key { int16_t tuning = 0, volume = 0; int32_t zone[2] = { -1, -1 }; }; // the zones for the first and the second keymap of a layer
using KeyTable = std::array<std::array<Key, 128>, 8>;                       // 8 velocity levels; key 0 is MIDI note 12

struct Layer {
    int loKey = 0, hiKey = 127, transpose = 0, timbre = 0, keymapKeyTrack = 100, keymapVelTrack = 0; Playback playback = Playback::Normal; bool alt = false, stereo = false;
    int coarse = 0, fine = 0, keyTrack = 0, velTrack = 0; double fineHz = 0;          // semitones, cents, cents for a key, cents, Hz
    double adjust = 0, levelKeyTrack = 0, levelVelTrack = 0;                          // units
    int pad = 0, gain = 4, pair = 0, pan[2] = {}, panMode = 0;
    bool natural = false; EnvelopeSettings envelope; std::shared_ptr<const KeyTable> keys[2];
};
/** what a voice does with a key. zone is nullptr if nothing sounds. It has one of the two envelopes. rings: until its end, also when the key is up */
struct Start { const Zone* zone = nullptr; Range range; int cents = 0; double units = 0; const EnvelopeSettings* own = nullptr; const NaturalEnvelope* natural = nullptr; int pan = 0; bool rings = false; };

struct Patch {
    std::vector<Layer> layers; std::vector<Zone> zones; std::vector<std::shared_ptr<const Words>> words; int64_t sampleBytes = 0;
    std::atomic<int> users{ 1 }; // the player, and each voice
    /** side: 0 or 1, for the two keymaps of a stereo layer */
    Start start(const Layer&, int side, int key, int velocity) const;
};
/** The setup ROM's own objects are builtIn. problems: what the user must know, such as a sample that is not there or a part of
    the program that this engine does not have yet. nullptr if nothing can play */
std::shared_ptr<Patch> makePatch(const Program&, const Objects& bank, const Objects& builtIn, const SampleRom& rom, std::vector<std::string>& problems);
}
