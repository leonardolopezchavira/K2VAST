#include "Processor.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include "Window.h"

using namespace kv;
static library::fs::path pathOf(const juce::File& f) { return library::fs::u8path(f.getFullPathName().toStdString()); }

// ---------------------------------------------------------------- settings
static juce::File settingsFolder() {
    auto other = juce::SystemStats::getEnvironmentVariable("K2VAST_SETTINGS_DIR", {}); if (other.isNotEmpty()) return juce::File(other); // for the tests
    auto f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    f = f.getChildFile("Application Support");
#endif
    return f.getChildFile("K2VAST");
}
static juce::PropertiesFile::Options options() { juce::PropertiesFile::Options o; o.storageFormat = juce::PropertiesFile::storeAsXML; o.millisecondsBeforeSaving = 500; return o; }
SharedSettings::SharedSettings() : file(settingsFolder().getChildFile("settings.xml"), options()), folder(settingsFolder()) { folder.createDirectory(); }
/** the ROM folder that the user already gave to K2000 Reborn or KurzFiler */
static juce::File knownRomFolder() {
    auto base = settingsFolder().getParentDirectory(); juce::StringArray l;
    if (auto xml = juce::parseXML(base.getChildFile("K2000 Reborn/settings.xml"))) for (auto* v : xml->getChildIterator()) if (v->getStringAttribute("name") == "romFolder") l.add(v->getStringAttribute("val"));
    for (auto* n : { "KurzFiler", "kurzfiler" }) l.add(juce::JSON::parse(base.getChildFile(n).getChildFile("engine-settings.json"))["folder"].toString());
    for (auto& p : l) if (juce::File::isAbsolutePath(p) && juce::File(p).isDirectory()) return juce::File(p);
    return {};
}

// ---------------------------------------------------------------- the library
SharedLibrary::SharedLibrary() { juce::SharedResourcePointer<SharedSettings> s; auto p = s->file.getValue("libraryFolder"); auto other = juce::SystemStats::getEnvironmentVariable("K2VAST_SETTINGS_DIR", {});
    open(juce::File::isAbsolutePath(p) ? juce::File(p) : other.isNotEmpty() ? juce::File(other).getChildFile("Library") : juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("K2VAST Library")); }
SharedLibrary::~SharedLibrary() { for (auto* t : { &rom_, &thread_ }) if (t->joinable()) t->join(); }
void SharedLibrary::addRomSounds(const juce::File& roms, const juce::File& cache) {
    if (adding_ || !ready_) return;
    if (rom_.joinable()) rom_.join();
    adding_ = true; sendChangeMessage(); rom_ = std::thread([this, r = pathOf(roms), c = pathOf(cache)] {
        try {
            player::romBanks(r, c, [&](const std::string& name, const kv::Objects& o) {
                if (library.bank(library::RomFolder + "/" + name + ".krz")) return; // from an older K2VAST
                auto file = c / library::fs::u8path(name + ".krz"); library::writeFileBytes(file, kv::writeFile(o, false)); library.importFile(file, library::RomFolder);
                std::error_code e; library::fs::remove(file, e); sendChangeMessage(); });
        } catch (const std::exception& e) { DBG(e.what()); juce::ignoreUnused(e); }
        adding_ = false; sendChangeMessage(); });
}
void SharedLibrary::open(const juce::File& f) {
    for (auto* t : { &rom_, &thread_ }) if (t->joinable()) t->join();
    ready_ = false; done_ = all_ = 0;
    thread_ = std::thread([this, path = pathOf(f)] { juce::String e; try { library.open(path, [this](int d, int a) { done_ = d; all_ = a; }); } catch (const std::exception& x) { e = juce::String::fromUTF8(x.what()); } error_ = e; ready_ = true; sendChangeMessage(); });
}

// ---------------------------------------------------------------- the plug-in
static const char* const kIds[] = { "pitchWheel", "modWheel", "controller", "pressure", "sustain" };
static juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout l; const char* names[] = { "Pitch Wheel", "Mod Wheel", "Controller", "Pressure", "Sustain Pedal" };
    l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("volume", 1), "Volume", 0.f, 1.f, .8f));
    for (int i = 0; i < 4; ++i) l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(kIds[i], 1), names[i], 0.f, 1.f, i ? 0.f : .5f));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID(kIds[4], 1), names[4], false));
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("boost", 1), "Level Boost", juce::StringArray{ "0 dB", "+6 dB", "+12 dB", "+18 dB" }, 1));
    return l;
}
juce::AudioProcessor::BusesProperties K2VastProcessor::buses() {
    auto b = BusesProperties().withOutput("Mix", juce::AudioChannelSet::stereo(), true); for (auto* n : { "A", "B", "C", "D" }) b = b.withOutput(n, juce::AudioChannelSet::stereo(), false); return b;
}
K2VastProcessor::K2VastProcessor(player::Host::Maker maker) : AudioProcessor(buses()), session_(shared_->library), host_(pathOf(settings_->folder), std::move(maker)), params_(*this, nullptr, "PARAMETERS", layout()) {
    volume_ = params_.getParameter("volume"); boost_ = params_.getParameter("boost");
    for (size_t i = 0; i < Controls; ++i) { controls_[i] = params_.getParameter(kIds[i]); shown_[i] = last_[i] = controls_[i]->getValue(); }
    in_.ensureSize(1 << 16);
    session_.changed = [this](bool sound) { if (int h = session_.get()->root; h != shownRoot_) { shownRoot_ = h; if (h) hundred_ = kv::hashID(h) / 100; } if (sound) { auto [root, bank] = session_.playing(); if (root) host_.play(root, bank); } updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true)); notify(1); };
    shared_->addChangeListener(this);
    { auto t = settings().getValue("response"); answer(player::Response::from(t.toStdString())); params_.state.setProperty("response", t, nullptr); }
    auto p = settings().getValue("romFolder"); auto f = juce::File::isAbsolutePath(p) ? juce::File(p) : knownRomFolder(); if (f != juce::File()) host_.setRoms(pathOf(f));
#if !K2VAST_TESTS
    if (isStandalone()) juce::MessageManager::callAsync([] { // every MIDI keyboard plays, without a visit to the settings
        if (auto* h = juce::StandalonePluginHolder::getInstance()) for (auto& d : juce::MidiInput::getAvailableDevices()) h->deviceManager.setMidiInputDeviceEnabled(d.identifier, true); });
#endif
}
K2VastProcessor::~K2VastProcessor() { shared_->removeChangeListener(this); cancelPendingUpdate(); }
void K2VastProcessor::showAudioSettings() {
#if !K2VAST_TESTS
    if (auto* h = juce::StandalonePluginHolder::getInstance()) h->showAudioSettingsDialog();
#endif
}
void K2VastProcessor::answer(const player::Response& r) {
    auto m = r.valid().master; if (m.system() != host_.response().master.system()) newLevels_ = true;
    rules_[Channel] = m.channel; rules_[IgnoreNotesOff] = m.ignoreNotesOff; rules_[Change] = m.change; rules_[BankSelect] = m.bankSelect; rules_[ProgramLock] = m.programLock; host_.setResponse(r);
}
void K2VastProcessor::choose(int id) {
    auto root = session_.root(); if (!root || !shared_->ready()) return;
    if (root->type() == QABank_) { session_.setEntry(id % 10); return; }
    int type = root->type() == Setup_ ? Setup_ : Program_; library::Ref to{ session_.ref().bank, makeHash(id, type) }; if (id < 1 || id > 999 || to == session_.ref() || !library().entry(to)) return;
    if (session_.modified()) { notify(8); return; }
    try { session_.open(to); } catch (const std::exception&) {}
}
void K2VastProcessor::setResponse(const player::Response& r) { auto t = juce::String(r.valid().text()); answer(r); params_.state.setProperty("response", t, nullptr); settings().setValue("response", t); updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true)); }
void K2VastProcessor::setRomFolder(const juce::File& f) { settings().setValue("romFolder", f.getFullPathName()); host_.setRoms(pathOf(f)); }
juce::File K2VastProcessor::libraryFolder() const { return shared_->ready() ? juce::File(juce::String::fromUTF8(shared_->library.folder().u8string().c_str())) : juce::File(); }
void K2VastProcessor::setLibraryFolder(const juce::File& f) { settings().setValue("libraryFolder", f.getFullPathName()); session_.close(); shared_->open(f); notify(2); }

void K2VastProcessor::notify(int w) { what_ |= w; triggerAsyncUpdate(); }
void K2VastProcessor::changeListenerCallback(juce::ChangeBroadcaster*) { notify(2); takePending(); }
void K2VastProcessor::handleAsyncUpdate() { takePending(); int w = what_.exchange(0);
#if !K2VAST_TESTS
    // once for each library. A user who deletes these banks does not get them again.
    if (auto s = host_.status().state; (s == player::Host::State::Ready || s == player::Host::State::Loading) && shared_->ready() && !shared_->addingRomSounds()) {
        auto f = libraryFolder().getFullPathName() + " 2"; /* 2: with the effects */ if (settings().getValue("romSoundsIn") != f) { settings().setValue("romSoundsIn", f); shared_->addRomSounds(romFolder(), settings_->folder); } }
#endif
    if (w && windowUpdate) windowUpdate(w); }
void K2VastProcessor::Watch::timerCallback() {
    if (int id = p.wanted_.exchange(-1); id >= 0) p.choose(id);
    if (int n = p.host_.status().number; n != p.engineNumber_) { p.engineNumber_ = n; if (int f = p.host_.latency(); f != p.getLatencySamples()) p.setLatencySamples(f); p.notify(4); }
}

void K2VastProcessor::prepareToPlay(double rate, int) { host_.prepare(rate); }
bool K2VastProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (auto& s : l.outputBuses) if (!s.isDisabled() && s != juce::AudioChannelSet::stereo()) return false;
    return true;
}
void K2VastProcessor::send(const uint8_t* d, int n) {
    // Program changes choose a sound of the open bank, with the numbers of a K2000: hundreds, and 0 to 99 in them. The engine does not hear of them.
    int type = d[0] & 0xf0; if (d[0] >= 0xf0 || n < 2 || n > 3) return;
    if (type == 0xc0) {
        int x = d[1] & 127; if (rules_[ProgramLock]) return;
        if (rules_[Change] == 2) wanted_ = x; else if (x < 100) wanted_ = hundred_ * 100 + x; else if (x < 110) hundred_ = x - 100;
        return;
    }
    if (type == 0xb0 && (d[1] == 0 || d[1] == 32)) { int only = rules_[BankSelect]; if (n > 2 && d[2] < 10 && !rules_[ProgramLock] && rules_[Change] == 0 && (!only || only == (d[1] ? 2 : 1))) hundred_ = d[2]; return; }
    if (type == 0xb0 && d[1] >= 123 && rules_[IgnoreNotesOff]) return;
    uint8_t m[3] = { uint8_t(type), n > 1 ? d[1] : uint8_t(0), n > 2 ? d[2] : uint8_t(0) };
    auto show = [&](Control c, float v) { shown_[size_t(c)] = v; };
    if (type == 0xb0 && m[1] < 120) { cc_[m[1]] = m[2]; ccSet_[m[1]] = true; if (m[1] == 1) show(ModWheel, m[2] / 127.f); if (m[1] == 6) show(Controller, m[2] / 127.f); if (m[1] == 64) show(Sustain, m[2] >= 64 ? 1.f : 0.f); if (m[1] == 121) return; }
    if (type == 0xe0) { bend_ = m[2] << 7 | m[1]; show(PitchWheel, float(bend_) / 16383.f); }
    if (type == 0xd0) { pressure_ = m[1]; show(Pressure, m[1] / 127.f); }
    host_.midi(m, n);
}
void K2VastProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals none; int frames = audio.getNumSamples();
    in_.clear(); if (int only = rules_[Channel]) { for (const auto e : midi) if (e.numBytes > 0 && (e.data[0] >= 0xf0 || (e.data[0] & 15) == only - 1)) in_.addEvent(e.data, e.numBytes, e.samplePosition); } else in_.addEvents(midi, 0, -1, 0); keys_.processNextMidiBuffer(in_, 0, frames, true); midi.clear();
    static constexpr float boosts[] = { 1, 2, 4, 8 }; host_.setVolume(volume_->getValue(), boosts[juce::jlimit(0, 3, juce::roundToInt(boost_->getValue() * 3))]);
    if (newLevels_.exchange(false)) ccSet_[7] = ccSet_[10] = false; // the new volume and pan stay until the next controller
    if (int n = host_.loads(); n != loads_) { // the engine has forgotten the wheels
        loads_ = n; uint8_t b[] = { 0xe0, uint8_t(bend_ & 127), uint8_t(bend_ >> 7) }, p[] = { 0xd0, uint8_t(pressure_) }; host_.midi(b, 3); if (pressure_) host_.midi(p, 2);
        for (int i = 0; i < 120; ++i) if (ccSet_[size_t(i)]) { uint8_t c[] = { 0xb0, uint8_t(i), cc_[size_t(i)] }; host_.midi(c, 3); }
    }
    for (size_t i = 0; i < Controls; ++i) if (float v = controls_[i]->getValue(); v != last_[i]) {
        last_[i] = v; int x = juce::roundToInt(v * 127), w = juce::roundToInt(v * 16383); uint8_t cc[] = { 0, 1, 6, 0, 64 };
        if (i == PitchWheel) { uint8_t b[] = { 0xe0, uint8_t(w & 127), uint8_t(w >> 7) }; send(b, 3); } else if (i == Pressure) { uint8_t b[] = { 0xd0, uint8_t(x) }; send(b, 2); } else { uint8_t b[] = { 0xb0, cc[i], uint8_t(x) }; send(b, 3); }
    }
    if (panic_.exchange(false)) { keys_.reset(); for (int k = 0; k < 128; ++k) { uint8_t off[] = { 0x80, uint8_t(k), 64 }; host_.midi(off, 3); } uint8_t s[] = { 0xb0, 64, 0 }, q[] = { 0xb0, 123, 0 }, z[] = { 0xb0, 120, 0 }; send(s, 3); host_.midi(q, 3); host_.midi(z, 3); }
    int done = 0;
    auto play = [&](int until) {
        float* out[10] = {};
        for (int bus = 0; bus < getBusCount(false); ++bus) for (int side = 0; side < 2 && getBus(false, bus)->isEnabled(); ++side) { int c = getChannelIndexInProcessBlockBuffer(false, bus, side); if (c < audio.getNumChannels()) out[2 * bus + side] = audio.getWritePointer(c, done); }
        host_.render(out, until - done); done = until;
    };
    for (const auto e : in_) { int at = juce::jmin(e.samplePosition, frames); if (at > done) play(at); send(e.data, e.numBytes); }
    if (done < frames) play(frames);
    for (int c = 0; c < juce::jmin(2, audio.getNumChannels()); ++c) if (float x = audio.getMagnitude(c, 0, frames); x > peak_[size_t(c)].load()) peak_[size_t(c)] = x;
}

// ---------------------------------------------------------------- the project of a DAW: the parameters, and the complete sound with its samples
static constexpr char kMagic[] = "K2VAST1";
void K2VastProcessor::getStateInformation(juce::MemoryBlock& to) {
    std::lock_guard<std::mutex> l(stateLock_); juce::XmlElement x("K2VAST"); x.addChildElement(params_.copyState().createXml().release());
    if (pending_) { x.setAttribute("root", pending_->root); x.setAttribute("bank", juce::String::fromUTF8(pending_->ref.bank.c_str())); x.setAttribute("modified", pending_->modified); packed_ = writeFile(pending_->objects, false); packedOf_ = nullptr; }
    else {
        auto s = session_.get(); x.setAttribute("root", s->root); x.setAttribute("bank", juce::String::fromUTF8(session_.ref().bank.c_str())); x.setAttribute("modified", session_.modified());
        if (s != packedOf_) { packed_ = s->root ? writeFile(s->objects, false) : Bytes(); packedOf_ = s; }
    }
    juce::MemoryOutputStream o(to, false); o.write(kMagic, 8); auto t = x.toString(juce::XmlElement::TextFormat().singleLine()); o.writeInt(int(t.getNumBytesAsUTF8())); o.write(t.toRawUTF8(), t.getNumBytesAsUTF8()); o.write(packed_.data(), packed_.size());
}
bool K2VastProcessor::parse(const void* data, int size, juce::String& parameters, Saved& s) {
    auto* b = static_cast<const uint8_t*>(data); if (size < 12 || memcmp(b, kMagic, 8)) return false;
    int n = int(juce::ByteOrder::littleEndianInt(b + 8)); if (n < 0 || n > size - 12) return false;
    auto x = juce::parseXML(juce::String::fromUTF8(reinterpret_cast<const char*>(b + 12), n)); if (!x) return false;
    if (auto* p = x->getChildByName("PARAMETERS")) parameters = p->toString();
    s.root = x->getIntAttribute("root"); s.ref = { x->getStringAttribute("bank").toStdString(), s.root }; s.modified = x->getBoolAttribute("modified");
    if (s.root && size > 12 + n) s.objects = readFile(b + 12 + n, size_t(size - 12 - n)).objects;
    return true;
}
void K2VastProcessor::setStateInformation(const void* data, int size) {
    Saved s; juce::String p; try { if (!parse(data, size, p, s)) return; } catch (const std::exception&) { return; }
    if (auto x = juce::parseXML(p)) { params_.replaceState(juce::ValueTree::fromXml(*x)); answer(player::Response::from(params_.state.getProperty("response").toString().toStdString())); }
    auto r = s.objects.find(s.root); if (r == s.objects.end()) return;
    host_.play(r->second, s.objects); { std::lock_guard<std::mutex> l(stateLock_); pending_ = std::move(s); } triggerAsyncUpdate();
}
void K2VastProcessor::takePending() {
    if (!shared_->ready()) return;
    std::optional<Saved> s; { std::lock_guard<std::mutex> l(stateLock_); s.swap(pending_); if (!s) return; }
    try { session_.open(std::move(s->objects), s->root, s->ref, s->modified || !library().entry(s->ref)); } catch (const std::exception&) {}
}
juce::AudioProcessorEditor* K2VastProcessor::createEditor() { return new Window(*this); }
#if !K2VAST_TESTS
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new K2VastProcessor(); }
#endif
