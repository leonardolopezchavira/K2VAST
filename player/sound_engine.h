// The boundary between K2VAST and an engine. The library, the editors and the window use only this file and planner.h's
// audition(). Stage 2 puts a new engine behind it.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "core/krz.h"
#include "response.h"

namespace kv::player {
struct LoadResult { bool ok = true; std::vector<std::string> problems; double milliseconds = 0; bool restarted = false; int64_t sampleBytes = 0; };
/** the display of the original instrument: 240 x 64 dots, row by row, bit 7 left */
struct Screen { static constexpr int Width = 240, Height = 64; std::vector<uint8_t> pixels; int leds = 0; };

class SoundEngine {
public:
    static constexpr int Outputs = 10; // Mix, A, B, C, D: left and right
    virtual ~SoundEngine() = default;

    // ---- any thread except the audio thread. One call at a time; it waits until it is done.
    /** plays this program, setup, keymap, sample or effect from now on. bank: the objects that it uses. */
    virtual LoadResult load(const ObjectPtr& root, const Objects& bank) = 0;
    /** the tuning and the answer to the keyboard, for all sounds */
    virtual void setResponse(const Response&) {}
    virtual void prepare(double sampleRate) = 0;
    /** frames from a note to its sound */
    virtual int latency() const = 0;
    /** false: the same screen as last time */
    virtual bool screen(Screen&) = 0;
    /** a button of the original panel, for the settings that only its operating system has */
    virtual void button(int code, bool down) = 0;
    virtual void wheel(int clicks) = 0;

    // ---- the audio thread. No call waits or allocates.
    /** a short MIDI message, for the next frame that render() makes */
    virtual void midi(const uint8_t* data, int size) = 0;
    /** null pointers are left out. While something loads, this is silence. */
    virtual void render(float* const out[Outputs], int frames) = 0;
    /** the volume slider, 0 to 1, and a factor */
    virtual void setVolume(float position, float boost) = 0;
};

/** the files of the ROMs of a K2000, whatever their names are */
struct RomSet {
    RomSet(); ~RomSet(); RomSet(RomSet&&) noexcept; RomSet& operator=(RomSet&&) noexcept;
    /** true if it is one of the ROMs */
    bool add(std::vector<uint8_t> file);
    /** what the user must still find; empty: all is there */
    std::vector<std::string> missing() const;
    /** names the setup ROM in use; each has its own factory memory */
    std::string version() const;
    /** the versions of the setup ROM that are there, the best one first. Each has its own programs and setups */
    std::vector<std::string> versions() const;
    /** takes this one of versions() */
    void use(const std::string& version);
    struct Impl; std::unique_ptr<Impl> impl;
};
/** the memory of a K2000 after a hard reset. It takes some seconds, so keep the result. */
Bytes factoryMemory(const RomSet&);
/** the programs, setups, keymaps, effects and samples (without sound) in the ROMs, with their own numbers. It takes some seconds, so keep the result. */
Objects builtInObjects(const RomSet&, const Bytes& factoryMemory);
/** the original K2000 system. Throws Error if it does not start. */
std::unique_ptr<SoundEngine> makeK2000Engine(const RomSet&, const Bytes& factoryMemory);
}
