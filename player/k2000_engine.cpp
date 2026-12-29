// The original K2000 operating system in the engine of K2000 Reborn. The way to load objects follows KurzFiler's k2-engine.js.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include "app/engine.h"
#include "app/rom_id.h"
#include "core/keymap_edit.h"
#include "core/sysex.h"
#include "k2/buttons.h"
#include "planner.h"
#include "sound_engine.h"

namespace kv::player {
// ---------------------------------------------------------------- ROM files
struct RomSet::Impl { std::map<std::string, Bytes> found; std::string wanted; };
RomSet::RomSet() : impl(std::make_unique<Impl>()) {}
RomSet::~RomSet() = default;
RomSet::RomSet(RomSet&&) noexcept = default;
RomSet& RomSet::operator=(RomSet&&) noexcept = default;
namespace {
struct SetupRom { const char *version, *hi, *lo; };
const SetupRom kSetups[] = { { "3.87C-6.0", "su6_hi", "su6_lo" }, { "3.87C-VX", "suvx_hi", "suvx_lo" }, { "3.87C-1.2TS", "su_hi", "su_lo" }, { "3.87C-1.0", "su1_hi", "su1_lo" } };
const SetupRom kFirst{ "1.0C", "eng_hi", "eng_lo" }; // the first system had its programs in its own ROMs. Only to read them; it does not play here.
const char* const kParts[][2] = { { "eng387_hi", "Operating system 3.87, high" }, { "eng387_lo", "Operating system 3.87, low" }, { "pcm1h", "Sound ROM 1, high" }, { "pcm1l", "Sound ROM 1, low" }, { "pcm2h", "Sound ROM 2, high" }, { "pcm2l", "Sound ROM 2, low" },
    { "pcm3h", "Sound ROM 3, high" }, { "pcm3l", "Sound ROM 3, low" }, { "pcm4h", "Sound ROM 4, high" }, { "pcm4l", "Sound ROM 4, low" }, { "fx", "Effects processor" }, { "lcd_font", "Character set of the display" } };
const char* const kExtra[2][4] = { { "rm1_1", "rm1_2", "rm1_3", "rm1_4" }, { "rm2_1", "rm2_2", "rm2_3", "rm2_4" } }; // Orchestral, Contemporary

const SetupRom& setupOf(const RomSet::Impl& set) {
    auto& f = set.found;
    auto all = [&](auto& l) { return std::all_of(std::begin(l), std::end(l), [&](const char* n) { return f.count(n); }); };
    auto is = [&](const SetupRom& s) { return f.count(s.hi) && f.count(s.lo); };
    for (auto& s : kSetups) if (s.version == set.wanted && is(s)) return s;
    if (set.wanted == kFirst.version && is(kFirst)) return kFirst;
    if ((all(kExtra[0]) || all(kExtra[1])) && is(kSetups[1])) return kSetups[1]; // it has the objects of the optional ROMs
    for (auto& s : kSetups) if (is(s)) return s;
    return kSetups[0];
}
k2::Roms romsOf(const RomSet& set) {
    k2::Roms r; auto& f = set.impl->found; std::string version = setupOf(*set.impl).version;
    for (auto& [name, data] : f) if (auto* slot = k2::app::romSlot(r, name, version)) *slot = data;
    if (version == kFirst.version) k2::app::emptySockets(r);
    return r;
}
}
bool RomSet::add(Bytes d) {
    if (d.size() < 1024 || d.size() > 0x200000 || (d.size() & (d.size() - 1))) return false;
    const char* name = k2::app::romName(d); while (!name && k2::app::halveDump(d)) name = k2::app::romName(d);
    return name && (impl->found.emplace(name, std::move(d)), true);
}
std::vector<std::string> RomSet::missing() const {
    std::vector<std::string> o; for (auto& p : kParts) if (!impl->found.count(p[0])) o.push_back(p[1]);
    auto& s = setupOf(*impl); if (!impl->found.count(s.hi)) o.push_back("Setup ROM, high"); if (!impl->found.count(s.lo)) o.push_back("Setup ROM, low");
    return o;
}
std::string RomSet::version() const { return setupOf(*impl).version; }
std::vector<std::string> RomSet::versions() const {
    std::vector<std::string> v{ version() }; for (auto& s : kSetups) if (s.version != v[0] && impl->found.count(s.hi) && impl->found.count(s.lo)) v.push_back(s.version);
    if (v[0] != kFirst.version && impl->found.count(kFirst.hi) && impl->found.count(kFirst.lo)) v.push_back(kFirst.version);
    return v;
}
void RomSet::use(const std::string& v) { impl->wanted = v; }
Bytes factoryMemory(const RomSet& set) { std::string err; auto r = k2::app::Engine::factoryRam(romsOf(set), err); if (r.empty()) throw Error("The K2000 system did not start: " + err); return r; }

// ---------------------------------------------------------------- the engine
namespace {
constexpr uint64_t kMs = 16000; // clocks
struct Refused : Error { using Error::Error; };

class K2000Engine : public SoundEngine {
public:
    K2000Engine(const RomSet& roms, const Bytes& factory) : factory_(factory) {
        std::string err; engine_ = k2::app::Engine::create(romsOf(roms), factory, {}, err);
        if (!engine_) throw Error("The K2000 system did not start: " + err);
    }
    void prepare(double rate) override { std::lock_guard<std::mutex> l(use_); rate_ = rate; engine_->prepare(rate); engine_->setVolume(volume_, boost_); fade_ = std::max(16, int(rate * .004)); }
    int latency() const override { return k2::app::Engine::latency(rate_); }
    bool screen(Screen& s) override {
        k2::app::Picture p; std::lock_guard<std::mutex> l(picture_); if (!engine_->picture(p)) return false;
        s.pixels.assign(p.pixels.begin(), p.pixels.end()); s.leds = p.leds; return true;
    }
    void button(int code, bool down) override { std::lock_guard<std::mutex> l(picture_); engine_->post({ k2::app::PanelEvent::Button, uint8_t(code), int16_t(down) }); }
    void wheel(int clicks) override { std::lock_guard<std::mutex> l(picture_); engine_->post({ k2::app::PanelEvent::Wheel, 0, int16_t(clicks) }); }

    LoadResult load(const ObjectPtr& root, const Objects& bank) override {
        std::lock_guard<std::mutex> one(loading_); auto t = std::chrono::steady_clock::now(); LoadResult r;
        Objects all = bank; ObjectPtr what = audition(root, all);
        Plan plan = planner_.plan(what, all);
        stopSound(); std::lock_guard<std::mutex> l(use_);
        try {
            try { send(plan, r); }
            catch (const Refused&) { // the object memory was full: the same again in an empty engine
                if (plan.reset) throw;
                plan = planner_.plan(what, all, true); plan.reset = true; send(plan, r);
            }
        } catch (const std::exception& e) {
            r.ok = false; r.problems.push_back(e.what()); planner_.clear(); try { reset(); } catch (...) {}
        }
        machine().quiet = false; quiet_ = false;
        r.restarted = plan.reset; r.sampleBytes = plan.bytes(); r.problems.insert(r.problems.begin(), plan.problems.begin(), plan.problems.end());
        r.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); return r;
    }

    void setResponse(const Response& x) override {
        std::lock_guard<std::mutex> one(loading_); want_ = x.valid(); if (have_ && have_->sameSystem(want_)) { std::lock_guard<std::mutex> l(use_); controls_ = want_.master.controls; have_ = want_; return; }
        stopSound(); std::lock_guard<std::mutex> l(use_); controls_ = want_.master.controls; machine().quiet = true; try { respond(); } catch (...) { machine().quiet = false; quiet_ = false; throw; } machine().quiet = false; quiet_ = false;
    }

    /** a program, setup or keymap in the memory; nullptr if there is none */
    ObjectPtr read(int hash) {
        std::lock_guard<std::mutex> one(loading_), l(use_); machine().quiet = true; ObjectPtr o; auto info = ask(sysex::dir(0, hash), { sysex::Info });
        if (int size = info->size; size > 0) {
            std::string name = info->name; while (!name.empty() && (name.back() == ' ' || !name.back())) name.pop_back();
            if (hashType(hash) == Keymap_) size = keymapSize(part(hash, 0, 28)); // DIR does not know the size of a keymap in the ROM
            Bytes d; while (int(d.size()) < size) { auto p = part(hash, int(d.size()), std::min(256, size - int(d.size()))); d.insert(d.end(), p.begin(), p.end()); }
            if (hashType(hash) != Program_) { std::vector<std::string> w; o = makeObject(hash, name, d, w); if (auto k = as<Keymap>(o); k && k->method == 0x17) { auto c = std::make_shared<Keymap>(*k); keymap::pack(*c); o = c; } }
            else { if ((d.size() - 48) % 224 == 0) d.insert(d.end(), 2, 0); if (auto s = sysex::fileSegments(d)) o = std::make_shared<Program>(hash, name, *s); }
        }
        machine().quiet = false; return o;
    }

    void setVolume(float v, float b) override { volume_ = v; boost_ = b; }
    void midi(const uint8_t* d, int n) override {
        if (n < 1 || n > 3) { if (n > 3 && use_.try_lock()) { if (!inSetup_) engine_->midi(d, n); use_.unlock(); } return; }
        if (use_.try_lock()) { flush(); play(d, n); use_.unlock(); }
        else if (waiting_ < int(wait_.size())) { auto& w = wait_[size_t(waiting_++)]; w.size = n; memcpy(w.data, d, size_t(n)); }
    }
    void render(float* const out[Outputs], int frames) override {
        lastRender_.store(++renders_, std::memory_order_release);
        if (!use_.try_lock()) { silence(out, frames); gain_ = 0; return; }
        flush(); engine_->setVolume(volume_, boost_); engine_->render(out, frames);
        engine_->midiOut([](int, const uint8_t*, int) {}); // the synth has no MIDI output yet
        float target = quiet_ ? 0.f : 1.f;
        if (gain_ != target || target == 0) {
            float step = 1.f / float(fade_), g = gain_;
            for (int i = 0; i < frames; ++i) { g = target > g ? std::min(target, g + step) : std::max(target, g - step); for (int c = 0; c < Outputs; ++c) if (out[c]) out[c][i] *= g; }
            gain_ = g; if (gain_ == 0 && quiet_) faded_.store(true, std::memory_order_release);
        }
        use_.unlock();
    }

private:
    k2::Machine& machine() { return engine_->machine(); }
    static void silence(float* const out[Outputs], int n) { for (int c = 0; c < Outputs; ++c) if (out[c]) std::fill(out[c], out[c] + n, 0.f); }
    /** asks the audio thread for a short fade, if it runs at all */
    void stopSound() {
        faded_ = false; quiet_ = true; auto before = lastRender_.load();
        for (int i = 0; i < 40 && !faded_; ++i) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); if (i == 25 && lastRender_ == before) break; if (i < 1 && !everRendered()) break; }
    }
    bool everRendered() const { return lastRender_ != 0; }

    // ---- MIDI. A setup plays only from the keyboard of the K2000, so its notes go to the scanner of the keyboard.
    void flush() { for (int i = 0; i < waiting_; ++i) play(wait_[size_t(i)].data, wait_[size_t(i)].size); waiting_ = 0; }
    void play(const uint8_t* d, int n) {
        int type = d[0] & 0xf0; bool on = type == 0x90 && n > 2 && d[2] > 0;
        if (type == 0x90 || type == 0x80) held_[d[1] & 127] = on ? d[2] : 0;
        if (!inSetup_ || d[0] >= 0xf0) {
            // a setup has its own controllers. For programs the K2000 has them in MIDI mode, for its keyboard
            for (size_t i = 0; i < controls_.size(); ++i) if (int from = Master::Sent[i], to = controls_[i]; to != from && (from ? type == 0xb0 && d[1] == from : type == 0xd0)) {
                uint8_t v = from ? d[2] : d[1], c = uint8_t(d[0] & 15), x[3] = { uint8_t((to ? 0xb0 : 0xd0) | c), to ? uint8_t(to) : v, v }; if (to < 128) engine_->midi(x, to ? 3 : 2); return; }
            engine_->midi(d, n); return;
        }
        auto& s = machine().scanner;
        if (type == 0x90 || type == 0x80) s.key(d[1], on ? d[2] : 0);
        else if (type == 0xe0) s.control(k2::Control::PitchWheel, d[2] << 7 | d[1]);
        else if (type == 0xd0) s.control(k2::Control::Pressure, d[1]);
        else if (type == 0xb0) switch (d[1]) {
            case 1: s.control(k2::Control::ModWheel, d[2]); break; case 6: s.control(k2::Control::DataSlider, d[2]); break; case 4: case 11: s.control(k2::Control::ControlPedal, d[2]); break;
            case 64: s.control(k2::Control::FootSwitch1, d[2]); break; case 66: s.control(k2::Control::FootSwitch2, d[2]); break; case 120: case 123: allUp(); break; default: break;
        }
    }
    void allUp() { for (int k = 0; k < 128; ++k) if (held_[size_t(k)]) { held_[size_t(k)] = 0; machine().scanner.key(uint8_t(k), 0); } }

    // ---- loading. The machine runs without sound, so this is much faster than a K2000.
    void run(int ms) { machine().run(uint64_t(ms) * kMs); }
    std::optional<sysex::Answer> ask(const Bytes& msg, std::initializer_list<int> answers) {
        uint8_t b; while (machine().midiOut(b)) {}
        if (!engine_->midi(msg.data(), int(msg.size()))) throw Error("The K2000 system has too many MIDI messages.");
        Bytes in;
        for (int ms = 0; ms < 20000; ++ms) {
            run(1);
            while (machine().midiOut(b)) { if (b == 0xf0) in.clear(); in.push_back(b); if (b == 0xf7) if (auto r = sysex::parse(in); r && std::find(answers.begin(), answers.end(), r->msg) != answers.end()) return r; }
        }
        throw Error("The K2000 system did not answer.");
    }
    Bytes part(int hash, int at, int n) {
        for (int i = 0; i < 3; ++i) if (auto r = ask(sysex::dump(0, hash, at, n), { sysex::Load, sysex::Dnak }); r->ok && r->offset == at && int(r->data.size()) == n) return r->data;
        throw Error("The K2000 system did not send an object.");
    }
    static int keymapSize(const Bytes& h) { std::set<int> l; for (size_t i = 0; i < 8; ++i) l.insert((h[12 + 2 * i] << 8 | h[13 + 2 * i]) + 2 * int(i)); return 28 + 768 * int(l.size()); }
    void write(const Item& i) {
        auto r = ask(sysex::write(0, i.hash, i.name.empty() ? "K2VAST" : i.name, i.data), { sysex::Info, sysex::Dack, sysex::Dnak });
        if (r->msg == sysex::Dnak) throw Refused("The K2000 system did not take \"" + i.name + "\" (code " + std::to_string(r->code) + ").");
    }
    // ---- the tables of Master and MIDI mode have no place in the library, so they are not in the plan
    enum { Intonation = 103, VelocityMap = 104, PressureMap = 105, MasterTable = 100, Table = 20 /* the number of our own ones */, KeyTable = 21, MasterID = 16, MasterSize = 524 };
    static Bytes to(int type, int id, Bytes b) { b[5] = uint8_t(type >> 7); b[6] = uint8_t(type & 127); b[7] = uint8_t(id >> 7); b[8] = uint8_t(id & 127); return b; }
    void put(int type, int id, const char* name, const Bytes& d) { if (ask(to(type, id, sysex::write(0, makeHash(1, Program_), name, d)), { sysex::Info, sysex::Dack, sysex::Dnak })->msg == sysex::Dnak) throw Error("The K2000 system did not take the tuning and response."); }
    Bytes table(int type, int id, int from, int n) { auto r = ask(to(type, id, sysex::dump(0, makeHash(1, Program_), from, n)), { sysex::Load, sysex::Dnak }); if (int(r->data.size()) != n) throw Error("The K2000 system did not send its settings."); return r->data; }
    /** The K2000 has a curve of its own for its keyboard, and setups play from the keyboard: first the user's curve, then this one.
        A curve has the highest velocities that still give 15, 31 ... 127, with straight lines between them. */
    static Bytes through(const std::array<int, 8>& user, const Bytes& keyboard) {
        Bytes o; for (int v : keyboard) { v = std::min(v, 127); int i = v / 16, lo = i ? user[size_t(i - 1)] : 0, hi = user[size_t(i)], start = i ? 16 * i - 1 : 0, end = 16 * i + 15; o.push_back(uint8_t(std::lround(lo + double(hi - lo) * (v - start) / (end - start)))); }
        return o;
    }
    void respond() {
        auto& w = want_; Bytes c; for (int v : w.cents) { c.push_back(uint8_t(v >> 8)); c.push_back(uint8_t(v)); } put(Intonation, Table, "K2VAST", c);
        put(VelocityMap, Table, "K2VAST", Bytes(w.velocity.begin(), w.velocity.end())); put(PressureMap, Table, "K2VAST", Bytes(w.pressure.begin(), w.pressure.end()));
        Bytes m; while (int(m.size()) < MasterSize) { auto d = table(MasterTable, MasterID, int(m.size()), std::min(256, MasterSize - int(m.size()))); m.insert(m.end(), d.begin(), d.end()); }
        m[5] = m[7] = m[9] = Table; m[10] = uint8_t(w.key); m[12] = uint8_t(w.transpose); m[13] = uint8_t(w.tune); // 33 and 35: for the keys of setups
        if (m[33] != KeyTable) { keyVelocity_ = table(VelocityMap, m[33], 0, 8); keyPressure_ = table(PressureMap, m[35], 0, 8); } // a fresh memory has those of the K2000
        put(VelocityMap, KeyTable, "K2VAST Keys", through(w.velocity, keyVelocity_)); put(PressureMap, KeyTable, "K2VAST Keys", through(w.pressure, keyPressure_)); m[33] = m[35] = KeyTable;
        auto& a = w.master; auto bit = [](uint8_t& b, int mask, int on) { b = uint8_t(on ? b | mask : b & ~mask); };
        bit(m[25], 4, a.monoA); bit(m[25], 8, a.monoB); bit(m[25], 16, a.effectLeft); bit(m[15], 16, !a.bendSmooth);
        for (size_t c = 0; c < 16; ++c) { uint8_t* q = &m[91 + 16 * c]; q[3] = uint8_t(a.volume | a.volumeLock << 7); q[4] = uint8_t(a.pan | a.panLock << 7); q[10] = uint8_t(a.gain << 3 | a.pair); } // the channels
        engine_->setMono(a.monoA, a.monoB); machine().fx.leftOnly = a.effectLeft; // the emulated machine does not read these two from the system
        put(MasterTable, MasterID, "Master", m); run(50); have_ = w;
    }
    void press(std::initializer_list<k2::Button> l) { for (auto b : l) for (bool down : { true, false }) { machine().scanner.button(uint8_t(b), down); run(50); } }
    void reset() {
        auto& m = machine(); if (!m.setRam(factory_) || !m.setSamples({})) throw Error("The K2000 system did not start again.");
        m.powerOn(); m.quiet = true; bool good = false;
        for (int i = 0; i < 100 && !good; ++i) { run(100); good = m.screen().find("ProgramMode") != std::string::npos; }
        run(500); uint8_t b; while (m.midiOut(b)) {} inSetup_ = false; have_.reset(); if (!good) throw Error("The K2000 system did not start again.");
    }
    /** there is no MIDI message for this, so it pushes the buttons */
    void selectSetup() {
        using B = k2::Button;
        for (int i = 1; i <= 5; ++i) {
            press({ B::Setup }); run(100 * i);
            for (B d : { B::Digit5, B::Digit9, B::Digit9 }) { press({ d }); run(20 * i); }
            press({ B::Enter });
            for (int ms = 0; ms < 1500; ms += 50) {
                run(50); std::string s = machine().screen(); bool there = s.rfind("SetupMode", 0) == 0, found = false;
                for (size_t at = 0; at < s.size();) { size_t e = std::min(s.find('\n', at), s.size()); auto l = s.substr(at, e - at); found = found || (l.size() > 24 && l.compare(20, 4, "599*") == 0); at = e + 1; }
                if (there && found && ms >= 200) { inSetup_ = true; return; }
            }
            press({ B::Program }); run(300);
        }
        throw Error("The K2000 system did not select the setup.");
    }
    void send(const Plan& p, LoadResult& r) {
        auto& m = machine(); m.quiet = true;
        // the keyboard and MIDI are different keys for the K2000
        std::array<uint8_t, 128> down = held_; bool setup = p.isSetup(), move = inSetup_ || setup || p.reset;
        if (move) for (int k = 0; k < 128; ++k) if (down[size_t(k)]) { uint8_t off[] = { 0x80, uint8_t(k), 64 }; play(off, 3); }
        if (p.reset) reset();
        if (have_ != want_) respond();
        if (inSetup_) { press({ k2::Button::Program }); run(300); inSetup_ = false; }
        for (auto& s : p.sounds) {
            size_t n = s.sound.size / 2; int16_t* to = m.sampleRoom(size_t(s.at), n); if (!to) throw Error("The samples are too large.");
            const uint8_t* d = s.sound.data(); for (size_t i = 0; i < n; ++i) to[i] = int16_t(d[2 * i] << 8 | d[2 * i + 1]);
        }
        for (auto& i : p.items) write(i);
        for (auto& [hash, text] : p.check) if (!builtIn(hash)) r.problems.push_back(text);
        if (setup) selectSetup();
        else { auto b = sysex::selectProgram(0, Slot); engine_->midi(b.data(), 4); run(100); }
        if (move) for (int k = 0; k < 128; ++k) if (down[size_t(k)]) { uint8_t on[] = { 0x90, uint8_t(k), down[size_t(k)] }; play(on, 3); }
    }
    bool builtIn(int hash) {
        auto i = builtIn_.find(hash); if (i != builtIn_.end()) return i->second;
        return builtIn_[hash] = ask(sysex::dir(0, hash), { sysex::Info })->size > 0;
    }

    Bytes factory_; std::unique_ptr<k2::app::Engine> engine_; Planner planner_; std::map<int, bool> builtIn_;
    std::mutex loading_, use_, picture_; // use_: the machine. The audio thread never waits for it.
    double rate_ = 48000; std::atomic<float> volume_{ .8f }, boost_{ 1.f };
    std::atomic<bool> quiet_{ false }, faded_{ false }; std::atomic<uint32_t> lastRender_{ 0 }; uint32_t renders_ = 0; float gain_ = 1; int fade_ = 192;
    std::array<int, 6> controls_ = Master::Sent; Response want_; std::optional<Response> have_; Bytes keyVelocity_, keyPressure_; // what the K2000 system has now, and its own curves for the keyboard
    bool inSetup_ = false; std::array<uint8_t, 128> held_{};
    struct Short { uint8_t data[3]; int size; }; std::array<Short, 512> wait_; int waiting_ = 0; // audio thread
};
}
Objects builtInObjects(const RomSet& roms, const Bytes& factory) {
    // engines side by side, on up to half of the processor cores
    Objects all; std::mutex lock; std::string wrong; std::atomic<int> next{ 0 }; std::vector<int> ids; for (int i = 1; i < 1000; ++i) for (int t : { Program_, Setup_, Keymap_, Sample_ }) ids.push_back(makeHash(i, t)); for (int i = 1; i < 1000; ++i) if (auto h = hashFor(i, Effect_)) ids.push_back(*h); auto work = [&] {
        try { K2000Engine e(roms, factory); for (int n; (n = next++) < int(ids.size());) if (auto o = e.read(ids[size_t(n)])) { std::lock_guard<std::mutex> l(lock); all[o->hash] = o; } }
        catch (const std::exception& x) { std::lock_guard<std::mutex> l(lock); wrong = x.what(); } };
    std::vector<std::thread> more; for (unsigned i = 0; i + 1 < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 4u); ++i) more.emplace_back(work); work(); for (auto& t : more) t.join(); if (!wrong.empty()) throw Error(wrong); return all;
}
std::unique_ptr<SoundEngine> makeK2000Engine(const RomSet& roms, const Bytes& factory) { return std::make_unique<K2000Engine>(roms, factory); }
}
