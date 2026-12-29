// Finds the ROM files, starts the engine, and loads what the user wants to hear, all on its own thread.
// The window and the plug-in talk to this. The audio thread only calls midi() and render().
#pragma once
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <thread>
#include "sound_engine.h"

namespace kv::player {
namespace fs = std::filesystem;
class Host {
public:
    using Maker = std::function<std::unique_ptr<SoundEngine>(const fs::path& roms, const fs::path& cache, const std::function<void(const std::string&)>& says)>;
    enum class State { NoFolder, Starting, NoRoms, Ready, Loading, Failed };
    struct Status { State state = State::NoFolder; std::string text; std::vector<std::string> problems; double milliseconds = 0; int64_t sampleBytes = 0; int number = 0; };

    /** cache: a folder for the factory memory. maker: for tests; without it, the engine of engineKind() */
    explicit Host(fs::path cache, Maker maker = {});
    ~Host();
    void setRoms(const fs::path& folder);
    fs::path roms() const;
    /** plays this from now on. If something loads already, only the newest one is loaded after it. */
    void play(const ObjectPtr& root, const Objects& bank);
    void prepare(double rate);
    void setResponse(const Response&); Response response() const;
    Status status() const;
    /** counts the loads that are done. The engine then has forgotten the wheels. */
    int loads() const { return loads_.load(std::memory_order_acquire); }
    int latency() const { return latency_; }
    /** waits until nothing is left to do; false after the time */
    bool wait(int milliseconds);
    /** the display and the buttons of the original system */
    bool screen(Screen& s); void button(int code, bool down); void wheel(int clicks);

    void midi(const uint8_t* data, int size);
    void render(float* const out[SoundEngine::Outputs], int frames);
    void setVolume(float position, float boost) { volume_ = position; boost_ = boost; }
private:
    void run();
    void say(State, const std::string&, const LoadResult* = nullptr);
    const fs::path cache_; const Maker maker_;
    mutable std::mutex lock_; std::condition_variable work_, idle_;
    bool stop_ = false, busy_ = false; std::optional<fs::path> newRoms_; fs::path roms_; std::optional<double> newRate_; Response response_; bool newResponse_ = false; double rate_ = 48000;
    ObjectPtr root_; Objects bank_; bool newRoot_ = false; Status status_;
    std::mutex engineLock_, windowLock_; std::unique_ptr<SoundEngine> engine_; // the audio thread only tries engineLock_. The window has its own, so that it never stops the sound.
    std::atomic<int> loads_{ 0 }, latency_{ 0 }; std::atomic<float> volume_{ .8f }, boost_{ 1.f };
    std::thread thread_;
};
/** Reads the presets of each setup ROM in a folder. bank gets a name and the objects: first the ones of the setup ROM that plays,
    and its keymaps, then the same of the other versions, with the effects, keymaps and samples that only they have, and all effects of each version. It needs only the files of the setup ROMs */
void romBanks(const fs::path& folder, const std::function<void(const std::string& name, const Objects&)>& bank);
/** The original system, unless the environment variable K2VAST_ENGINE is "new". This is only for tests of the new engine. */
EngineKind engineKind();
/** the ROM files in a folder and one level below */
RomSet findRoms(const fs::path& folder);
}
