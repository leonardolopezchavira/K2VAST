#pragma once
// The plug-in: the library, the open sound, and the engine that plays it.
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <thread>
#include "library/session.h"
#include "player/host.h"

/** the library on disk, one for all windows and plug-ins of a program */
class SharedLibrary : public juce::ChangeBroadcaster {
public:
    SharedLibrary(); ~SharedLibrary() override;
    bool ready() const { return ready_; }
    void open(const juce::File& folder);
    std::pair<int, int> progress() const { return { done_, all_ }; }
    juce::String error() const { return ready_ ? error_ : juce::String(); }
    /** puts the sounds of the ROMs into the library, once, on its own thread */
    void addRomSounds(const juce::File& roms, const juce::File& cache); bool addingRomSounds() const { return adding_; }
    kv::library::Library library;
private:
    std::thread thread_, rom_; std::atomic<bool> adding_{ false }; std::atomic<bool> ready_{ false }; std::atomic<int> done_{ 0 }, all_{ 0 }; juce::String error_;
};
struct SharedSettings { SharedSettings(); juce::PropertiesFile file; juce::File folder; };

class K2VastProcessor : public juce::AudioProcessor, private juce::AsyncUpdater, private juce::ChangeListener {
public:
    enum Control { PitchWheel, ModWheel, Controller, Pressure, Sustain, Controls };
    explicit K2VastProcessor(kv::player::Host::Maker engineForTests = {});
    ~K2VastProcessor() override;

    // ---- for the window, on the message thread
    kv::library::Library& library() { return shared_->library; }
    SharedLibrary& shared() { return *shared_; }
    kv::library::Session& session() { return session_; }
    kv::player::Host& host() { return host_; }
    juce::PropertiesFile& settings() { return settings_->file; }
    void setRomFolder(const juce::File&); juce::File romFolder() const { return juce::File(juce::String::fromUTF8(host_.roms().u8string().c_str())); }
    void setLibraryFolder(const juce::File&); juce::File libraryFolder() const;
    juce::RangedAudioParameter& volume() { return *volume_; }
    juce::RangedAudioParameter& control(Control c) { return *controls_[size_t(c)]; }
    juce::RangedAudioParameter& boost() { return *boost_; }
    /** where a wheel is now, 0 to 1, also when MIDI moved it */
    float shown(Control c) const { return shown_[size_t(c)].load(); }
    juce::MidiKeyboardState& keys() { return keys_; }
    /** the tuning and the answer to the keyboard. A project of a DAW keeps its own; a new one starts with the last one */
    void setResponse(const kv::player::Response&); kv::player::Response response() const { return host_.response(); }
    void panic() { panic_ = true; }
    /** the loudest sample of a side since the last call */
    float takePeak(int side) { return peak_[size_t(side)].exchange(0); }
    /** the window hears of each change: 1 the open sound, 2 the library, 4 the engine, 8 a program change that had to wait for the user */
    std::function<void(int)> windowUpdate;
    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }
    void showAudioSettings();

    // ---- AudioProcessor
    const juce::String getName() const override { return "K2VAST"; }
    void prepareToPlay(double, int) override; void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override; using AudioProcessor::processBlock;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; }
    double getTailLengthSeconds() const override { return 8; }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return false; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; } void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override; void setStateInformation(const void*, int) override;

private:
    struct Saved { kv::Objects objects; int root = 0; kv::library::Ref ref; bool modified = false; };
    static bool parse(const void*, int, juce::String& parameters, Saved&);
    void handleAsyncUpdate() override; void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void notify(int what); void takePending(); void answer(const kv::player::Response&); void choose(int id);
    void send(const uint8_t* d, int n);
    static BusesProperties buses();
    juce::SharedResourcePointer<SharedSettings> settings_; juce::SharedResourcePointer<SharedLibrary> shared_;
    kv::library::Session session_; kv::player::Host host_;
    juce::AudioProcessorValueTreeState params_;
    juce::RangedAudioParameter *volume_, *boost_; std::array<juce::RangedAudioParameter*, Controls> controls_{};
    std::array<std::atomic<float>, Controls> shown_{}; std::array<float, Controls> last_{}; std::array<uint8_t, 128> cc_{}; std::array<bool, 128> ccSet_{}; // the last value of each controller, for after a load
    enum { Channel, IgnoreNotesOff, Change, BankSelect, ProgramLock }; std::array<std::atomic<int>, 5> rules_{}; std::atomic<int> hundred_{ 0 }, wanted_{ -1 }; std::atomic<bool> newLevels_{ false }; int shownRoot_ = 0; // MIDI settings for the audio thread, and the sound that a program change asks for
    int bend_ = 8192, pressure_ = 0, loads_ = 0; std::atomic<bool> panic_{ false }; std::array<std::atomic<float>, 2> peak_{};
    juce::MidiKeyboardState keys_; juce::MidiBuffer in_;
    std::atomic<int> what_{ 0 }; int engineNumber_ = -1;
    std::mutex stateLock_; std::optional<Saved> pending_; std::shared_ptr<const kv::library::Snapshot> packedOf_; kv::Bytes packed_; // for the project of the DAW
    struct Watch : juce::Timer { K2VastProcessor& p; explicit Watch(K2VastProcessor& x) : p(x) { startTimer(30); } void timerCallback() override; } watch_{ *this };
};
