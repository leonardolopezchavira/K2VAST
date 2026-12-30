// A program, ready to play: all that the audio thread needs from the program, its keymaps and its samples.
// It does not change after it is made, and several notes can use it while another one already plays.
#pragma once
#include <atomic>
#include <cmath>
#include <memory>
#include <string>
#include "control.h"
#include "algorithms.h"
#include "effect_path.h"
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
    const int16_t* data = nullptr; int64_t size = 0, start = 0, alt = 0, loop = 0, end = 0, back = 0; // back: the place of the loop in the header, also if the sample does not loop
    int volume = 0, altVolume = 0 /* units */, maxPitch = 0 /* cents */; NaturalEnvelope envelope, altEnvelope; bool rings = false; // as drums do: the key up does not stop it
    bool backward = false, bothWays = false, looped = false, startsAtAlt = false; // for layers with the normal playback; the last one changes the places of start and alt
};
struct Key { int16_t tuning = 0, volume = 0; int32_t zone[2] = { -1, -1 }; }; // the zones for the first and the second keymap of a layer
using KeyTable = std::array<std::array<Key, 128>, 8>;                       // 8 velocity levels; key 0 is MIDI note 12

struct Layer {
    int loKey = 0, hiKey = 127, transpose = 0, timbre = 0, keymapKeyTrack = 100, keymapVelTrack = 0; Playback playback = Playback::Normal; bool stereo = false;
    int coarse = 0, fine = 0, keyTrack = 0, velTrack = 0; double fineHz = 0;          // semitones, cents, cents for a key, cents, Hz
    /** where the sound goes. second: the own output of stage 3, in the algorithms that have two */
    struct Output { int pair = 0, pan[2] = {}, panMode = 0, gain = 4; }; Output out, second;
    bool natural = false; EnvelopeSettings envelope; std::shared_ptr<const KeyTable> keys[2];

    int loVel = 0, hiVel = 7, enable = 0, enableMin = 0, enableMax = 127; bool enableReverse = false, atKeyUp = false, opaque = false; int delaySource = 0; double minDelay = 0, maxDelay = 0; // seconds
    bool obeysSustain = true, obeysSostenuto = true, obeysFreeze = true, ignoresRelease = false, throughAttack = false, untilDecay = false; int trigLevel[2] = {}; bool trigReverse[2] = {};
    ModSettings mods; EnvelopeSettings env2, env3; int altSource = 0;
    /** a parameter: source 1 with its depth, and source 2, whose depth goes from min to max with another source */
    struct Moves { int source = 0, second = 0, control = 0; double depth = 0, min = 0, max = 0; bool any() const { return (source && depth != 0) || (second && (min != 0 || max != 0)); } } pitch; // cents
    /** an input page of a DSP function. The unit of the numbers depends on the page: cents, units (200 are 1 dB), 1/100 of a percent, or 1/1000 of what the page shows */
    struct Page { double hz = 0 /* on top of a pitch */, adjust = 0, key = 0 /* for each key */, velocity = 0; int keyStart = 0; bool startsAtKey = false, falls = false /* a positive velocity tracking takes away for soft notes */, both = false /* it adds for loud ones too */; Moves moves; };
    /** what makes the control number of a stage out of its page, and for some of them the page of the frequency */
    enum class Law : uint8_t { None, Volume /* of the voice, with its envelope */, Level, Pole, Pair, Resonance, Width, Resonant, Amount, Percent, Pitch, Slow, Fade };
    struct Control { Law law = Law::None; Page page; int8_t first = -1; /* the stage whose page has the frequency */ }; std::array<Control, 4> controls; DspChain chain; bool sampled = true, gates = false; /* LPGATE: the envelope moves the frequency, and not the level */
    Page position; bool panned = false; // PANNER and BAL AMP: stage 3 and stage 4 get the same level, and the position takes away from one of them
    struct Speed { double adjust = 1, key = 1, velocity = 1, depth = 1; int source = 0; } speed[3]; // of the envelopes: attack, decay, release
    int fade = 0; bool fadeReverse = false; enum { Always, Never, KeyDown } bend = Always;
    bool hasKey(int key) const { return key >= loKey && key <= hiKey; }
    bool plays(int key, int velocity) const { return key >= loKey && key <= hiKey && velocity >> 4 >= loVel && velocity >> 4 <= hiVel; }
};
/** what a voice does with a key. zone is nullptr if nothing sounds. It has one of the two envelopes. rings: until its end, also when the key is up */
struct Start { const Zone* zone = nullptr; Range range; int side = 0, tuning = 0; double volume = 0; const EnvelopeSettings* own = nullptr; const NaturalEnvelope* natural = nullptr; int pan = 0; bool rings = false; int pan2 = 0; /* of the second output */ };

struct Patch {
    std::vector<Layer> layers; std::vector<Zone> zones; std::vector<std::shared_ptr<const Words>> words; int64_t sampleBytes = 0;
    std::atomic<int> users{ 1 }; // the player, and each voice
    double bend = 0 /* cents */, glideRate = 0 /* keys in a second */; bool mono = false, legato = false, glides = false, glidesAtStart = false, shares = false; ModSettings shared; EffectSettings effect; // shares: the layers have ASR2, LFO2, FUN2 and FUN4 together
    /** side: 0 or 1, for the two keymaps of a stereo layer. alt: the sample begins at its alternate start */
    Start start(const Layer&, int side, int key, int velocity, bool alt) const;
    /** A portamento reached this key. true: another sample begins here, and s is what the voice does with it */
    bool follow(const Layer&, Start& s, double key, int velocity) const;
private:
    const Key& entry(const Layer&, int side, double key, int velocity) const;
};
/** how many keys a portamento goes on in a tick, for a rate in keys per second. The K2000 counts in 1/256 of a key */
inline double glideStep(double rate) { double n = std::round(rate * TickSeconds * 256); return (n < 235 ? n : n - 1) / 256; }
/** the pitch and the level of a voice, without its sources. The key can be between two keys, for a portamento */
int centsOf(const Layer&, const Start&, double key, int velocity);
double unitsOf(const Layer::Page&, const Start&, double key, int velocity);
/** the value of a page, without its sources */
double valueOf(const Layer::Page&, double key, int velocity);
/** The setup ROM's own objects are builtIn. problems: what the user must know, such as a sample that is not there or a part of
    the program that this engine does not have yet. nullptr if nothing can play */
std::shared_ptr<Patch> makePatch(const Program&, const Objects& bank, const Objects& builtIn, const SampleRom& rom, std::vector<std::string>& problems);
/** the value of a source when the key goes down: that of the channel, or one that comes from this key and its velocity */
double sourceAtStart(const Layer&, const SourceValues& channel, int source, int key, int velocity);
}
