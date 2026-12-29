#include "host.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include "library/library.h"
#include "planner.h"
#include "synth/synth.h"

namespace kv::player {
RomSet findRoms(const fs::path& folder) {
    RomSet set; std::error_code e; std::vector<fs::path> files;
    auto look = [&](const fs::path& dir, std::vector<fs::path>* below) {
        for (fs::directory_iterator i(dir, fs::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e)) {
            std::error_code x; if (i->is_directory(x)) { if (below) below->push_back(i->path()); continue; }
            auto n = i->file_size(x); if (!x && n >= 1024 && n <= 0x200000 && !(n & (n - 1))) files.push_back(i->path());
        }
    };
    std::vector<fs::path> below; look(folder, &below); std::sort(below.begin(), below.end()); for (auto& d : below) look(d, nullptr);
    std::sort(files.begin(), files.end()); if (files.size() > 400) files.resize(400);
    for (auto& f : files) try { set.add(library::readFileBytes(f)); } catch (const std::exception&) {}
    return set;
}
namespace {
RomSet romsIn(const fs::path& folder, EngineKind kind) {
    RomSet roms = findRoms(folder); auto missing = roms.missing(kind);
    if (!missing.empty()) { std::string t = "Not in this folder: "; for (size_t i = 0; i < missing.size(); ++i) t += (i ? ", " : "") + missing[i]; throw Error(t); }
    return roms;
}
Bytes memoryOf(const RomSet& roms, const fs::path& cache, const std::function<void(const std::string&)>& says) {
    auto file = cache / ("factory-" + roms.version() + ".nv"); Bytes memory; std::error_code e;
    if (fs::exists(file, e)) try { memory = library::readFileBytes(file); } catch (const std::exception&) {}
    if (memory.size() == 0x42000 || memory.size() == 0x102000) return memory;
    says("Starting the K2000 system for the first time"); memory = factoryMemory(roms);
    fs::create_directories(cache, e); try { library::writeFileBytes(file, memory); } catch (const std::exception&) {}
    return memory;
}
std::unique_ptr<SoundEngine> makeOriginal(const fs::path& folder, const fs::path& cache, const std::function<void(const std::string&)>& says) {
    says("Reading the ROM files"); auto roms = romsIn(folder, EngineKind::Original); auto memory = memoryOf(roms, cache, says);
    says("Starting the K2000 system"); return makeK2000Engine(roms, memory);
}
std::unique_ptr<SoundEngine> makeNew(const fs::path& folder, const fs::path&, const std::function<void(const std::string&)>& says) {
    says("Reading the ROM files"); auto roms = romsIn(folder, EngineKind::New); Objects factory;
    try { factory = setupObjects(roms); } catch (const Error&) {} // without a setup ROM it still plays the samples of the user
    return synth::makeSynth(roms.files(), std::move(factory));
}
}
EngineKind engineKind() { auto* e = std::getenv("K2VAST_ENGINE"); return e && std::string(e) == "new" ? EngineKind::New : EngineKind::Original; }
void romBanks(const fs::path& folder, const std::function<void(const std::string&, const Objects&)>& bank) {
    auto roms = findRoms(folder); Objects first; bool playing = true; const std::map<std::string, std::string> names{ { "3.87C-VX", "K2VX 5.00" }, { "3.87C-6.0", "Setup 6.0" }, { "3.87C-1.2TS", "Setup 1.2" }, { "3.87C-1.0", "Setup 1.0 Orchestral" }, { "1.0C", "First K2000 1.0C" } };
    for (auto& v : roms.versions()) { // a copy, because use() changes the order
        roms.use(v); auto all = setupObjects(roms); Objects out; std::function<void(const Object&)> own = [&](const Object& o) {
            for (int h : uses(o)) { auto i = all.find(h); if (i == all.end() || hashType(h) == Program_) continue;
                auto was = first.find(h); auto same = [&] { return was != first.end() && was->second->body() == i->second->body(); };
                size_t n = out.size(); own(*i->second); // a keymap that uses a sample of its own is one of its own, too
                bool deeper = out.size() != n; if (hashType(h) == Keymap_) for (int d : uses(*i->second)) deeper = deeper || out.count(d); if (!same() || deeper) out[h] = i->second; } };
        if (first.empty()) first = all;
        for (auto& [h, o] : all) if (hashType(h) == Program_ || hashType(h) == Setup_) { out[h] = o; own(*o); }
        auto n = names.find(v); bank(n == names.end() ? v : n->second, out);
        Objects k; for (auto& [h, o] : all) if (hashType(h) == Keymap_) {
            k[h] = o; if (!playing) for (int d : uses(*o)) if (auto i = all.find(d); i != all.end()) if (auto w = first.find(d); w == first.end() || w->second->body() != i->second->body()) k[d] = i->second; }
        bank(playing ? "K2000 Keymaps" : (n == names.end() ? v : n->second) + " Keymaps", k);
        Objects fx; for (auto& [h, o] : all) if (hashType(h) == Effect_) fx[h] = o; bank(playing ? "K2000 Effects" : (n == names.end() ? v : n->second) + " Effects", fx); playing = false;
    }
}
Host::Host(fs::path cache, Maker maker) : cache_(std::move(cache)), maker_(maker ? std::move(maker) : engineKind() == EngineKind::New ? Maker(makeNew) : Maker(makeOriginal)) { status_.text = "Choose the folder with your K2000 ROM files."; thread_ = std::thread([this] { run(); }); }
Host::~Host() { { std::lock_guard<std::mutex> l(lock_); stop_ = true; } work_.notify_all(); thread_.join(); }
void Host::setRoms(const fs::path& f) { { std::lock_guard<std::mutex> l(lock_); newRoms_ = f; status_.state = State::Starting; ++status_.number; } work_.notify_all(); }
fs::path Host::roms() const { std::lock_guard<std::mutex> l(lock_); return newRoms_ ? *newRoms_ : roms_; }
void Host::play(const ObjectPtr& r, const Objects& b) { { std::lock_guard<std::mutex> l(lock_); root_ = r; bank_ = b; newRoot_ = true; } work_.notify_all(); }
void Host::setResponse(const Response& r) { { std::lock_guard<std::mutex> l(lock_); if (response_ == r.valid()) return; response_ = r.valid(); newResponse_ = true; } work_.notify_all(); }
Response Host::response() const { std::lock_guard<std::mutex> l(lock_); return response_; }
void Host::prepare(double rate) { { std::lock_guard<std::mutex> l(lock_); if (rate <= 0 || (rate == rate_ && !newRate_)) return; newRate_ = rate; } work_.notify_all(); }
Host::Status Host::status() const { std::lock_guard<std::mutex> l(lock_); return status_; }
bool Host::wait(int ms) { std::unique_lock<std::mutex> l(lock_); return idle_.wait_for(l, std::chrono::milliseconds(ms), [&] { return !busy_ && !newRoms_ && !newRate_ && !((newRoot_ || newResponse_) && engine_); }); }
void Host::say(State s, const std::string& t, const LoadResult* r) {
    std::lock_guard<std::mutex> l(lock_); status_.state = s; status_.text = t; ++status_.number;
    if (r) { status_.problems = r->problems; status_.milliseconds = r->milliseconds; status_.sampleBytes = r->sampleBytes; }
}
void Host::run() {
    std::unique_lock<std::mutex> l(lock_);
    for (;;) {
        busy_ = false; idle_.notify_all();
        work_.wait(l, [&] { return stop_ || newRoms_ || (engine_ && (newRate_ || newRoot_ || newResponse_)) || (!engine_ && newRate_); });
        if (stop_) return;
        busy_ = true;
        if (newRate_ && !engine_) { rate_ = *newRate_; newRate_.reset(); continue; }
        if (newRoms_) {
            auto folder = *newRoms_; newRoms_.reset(); if (newRate_) { rate_ = *newRate_; newRate_.reset(); } double rate = rate_; auto answer = response_; newResponse_ = false; l.unlock();
            std::unique_ptr<SoundEngine> made; std::string why;
            if (!folder.empty()) try { made = maker_(folder, cache_, [&](const std::string& t) { say(State::Starting, t); }); made->prepare(rate); made->setResponse(answer); } catch (const std::exception& e) { why = e.what(); made.reset(); }
            if (made) { latency_ = made->latency(); { std::lock_guard<std::mutex> w(windowLock_), e(engineLock_); std::swap(engine_, made); } made.reset(); say(State::Ready, "Ready"); }
            else say(folder.empty() ? State::NoFolder : State::NoRoms, folder.empty() ? "Choose the folder with your K2000 ROM files." : why);
            l.lock(); if (!engine_ || why.empty()) roms_ = folder;
            newRoot_ = newRoot_ || (root_ && why.empty());
            continue;
        }
        if (newRate_) { rate_ = *newRate_; newRate_.reset(); double r = rate_; l.unlock(); { std::lock_guard<std::mutex> e(engineLock_); engine_->prepare(r); latency_ = engine_->latency(); } l.lock(); continue; }
        if (newResponse_) { newResponse_ = false; auto r = response_; l.unlock(); try { engine_->setResponse(r); loads_.fetch_add(1, std::memory_order_release); } catch (const std::exception& e) { say(State::Failed, e.what()); } l.lock(); continue; }
        auto root = root_; auto bank = bank_; newRoot_ = false; l.unlock();
        if (root) {
            say(State::Loading, "Loading " + root->name); LoadResult r;
            try { r = engine_->load(root, bank); } catch (const std::exception& e) { r.ok = false; r.problems.push_back(e.what()); }
            loads_.fetch_add(1, std::memory_order_release); say(r.ok ? State::Ready : State::Failed, r.ok ? "Ready" : r.problems.back(), &r);
        }
        l.lock();
    }
}
bool Host::screen(Screen& s) { std::lock_guard<std::mutex> l(windowLock_); return engine_ && engine_->screen(s); }
void Host::button(int c, bool d) { std::lock_guard<std::mutex> l(windowLock_); if (engine_) engine_->button(c, d); }
void Host::wheel(int c) { std::lock_guard<std::mutex> l(windowLock_); if (engine_) engine_->wheel(c); }
void Host::midi(const uint8_t* d, int n) { if (!engineLock_.try_lock()) return; if (engine_) engine_->midi(d, n); engineLock_.unlock(); }
void Host::render(float* const out[SoundEngine::Outputs], int frames) {
    bool done = false;
    if (engineLock_.try_lock()) { if (engine_) { engine_->setVolume(volume_, boost_); engine_->render(out, frames); done = true; } engineLock_.unlock(); }
    if (!done) for (int c = 0; c < SoundEngine::Outputs; ++c) if (out[c]) std::fill(out[c], out[c] + frames, 0.f);
}
}
