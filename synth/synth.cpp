#include "synth.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include "core/audition.h"
#include "resampler.h"
#include "sample_player.h"

namespace kv::synth {
namespace {
constexpr int Voices = 24, Slots = 2 * Voices; // the K2000 has 24; the other slots are for those that fade out because a new note needs their place
constexpr int FadeFrames = 240, Piece = 64;
constexpr float SampleLevel = .5f;             // a sample goes into the DSP 6 dB below its largest value
constexpr float Full = .25f;                   // the main output with the volume at its highest; the same as with the original system

struct Voice {
    Patch* patch = nullptr; SamplePlayer player; VoiceControl control; int key = 0, pair = 0, fade = -1; uint64_t age = 0; bool rings = false;
    int frame = FramesPerStep, rate = 0; int32_t from = 0, to = 0; float in = 0, side[2] = {};
    void keyUp() { if (!rings) control.release(); }
    bool counts() const { return patch && fade < 0; }

    void start(Patch* p, const Layer& l, const Start& s, int k, uint64_t a) {
        *this = {}; patch = p; rings = s.rings; key = k; age = a; pair = l.pair; rate = rateCode(s.cents); player.start(s.range, rate, uint32_t(a) * 0x9E3779B9u);
        // the other side of the pan goes down by 6 dB for each step, and this side a little up
        int turn = std::abs(s.pan);
        control.start(s.own, s.natural, rate / 32768., s.units + sideUnits(s.pan));
        in = SampleLevel / float(1 << l.pad); float g = std::exp2(float(4 - l.gain)), far = g / float(1 << turn); side[0] = s.pan <= 0 ? g : far; side[1] = s.pan <= 0 ? far : g; from = to = control.firstLevel() * 4096;
    }
    /** false: the voice is free again */
    bool render(float (*out)[Resampler::Channels], int frames) {
        for (int done = 0; done < frames;) {
            if (frame == FramesPerStep) { auto s = control.next(); if (s.stop) return false; from = to; to = s.level * 4096; frame = 0; }
            int n = std::min({ frames - done, FramesPerStep - frame, Piece }); float x[Piece]; player.render(x, n);
            float slope = float(to - from) / FramesPerStep;
            for (int i = 0; i < n; ++i) { float y = x[i] * in * gainOf(from + int32_t(slope * float(frame + i + 1))); x[i] = std::clamp(y, -1.f, 1.f); }
            if (fade >= 0) for (int i = 0; i < n; ++i) { x[i] *= float(fade) / FadeFrames; if (fade) --fade; }
            for (int i = 0; i < n; ++i) { out[done + i][2 * pair] += x[i] * side[0]; out[done + i][2 * pair + 1] += x[i] * side[1]; }
            frame += n; done += n; if (!fade) return false;
        }
        return true;
    }
};

/** takes away a constant offset, as the output of the K2000 does: 2.3 Hz, two times */
struct Highpass {
    double x[2][Resampler::Channels] = {}, y[2][Resampler::Channels] = {}, k = std::tan(std::acos(-1.) * 2.3 / 48000), gain = 1 / (1 + k), pole = (1 - k) / (1 + k);
    void run(const float* in, float* out) {
        for (int c = 0; c < Resampler::Channels; ++c) { double v = in[c]; for (int s = 0; s < 2; ++s) { double w = gain * (v - x[s][c]) + pole * y[s][c]; if (std::abs(w) < 1e-18) w = 0; x[s][c] = v; y[s][c] = v = w; } out[c] = float(v); }
    }
};

class Synth : public player::SoundEngine {
public:
    Synth(const std::map<std::string, Bytes>& files, Objects builtIn) : rom_(sampleRom(files)), builtIn_(std::move(builtIn)), resampler_(std::make_unique<Resampler>(48000)) {}

    player::LoadResult load(const ObjectPtr& root, const Objects& bank) override {
        std::lock_guard<std::mutex> l(loading_); auto t = std::chrono::steady_clock::now(); player::LoadResult r; Objects all = bank; std::shared_ptr<Patch> patch;
        if (auto p = as<Program>(audition(root, all))) patch = makePatch(*p, all, builtIn_, rom_, r.problems);
        else r.problems.push_back("The new engine does not play a " + std::string(typeName(root->hash)) + " yet.");
        r.ok = patch != nullptr; if (!patch) patch = std::make_shared<Patch>(); // silence
        r.sampleBytes = patch->sampleBytes; patches_.push_back(patch);
        if (auto* unused = next_.exchange(patch.get(), std::memory_order_acq_rel)) --unused->users;
        patches_.erase(std::remove_if(patches_.begin(), patches_.end(), [](auto& p) { return p->users.load(std::memory_order_acquire) == 0; }), patches_.end());
        r.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); return r;
    }
    void prepare(double rate) override { rate_ = std::max(8000., rate); resampler_ = std::make_unique<Resampler>(rate_); }
    int latency() const override { return resampler_->delay(); }
    bool screen(player::Screen&) override { return false; } // it has no operating system with a display
    void button(int, bool) override {}
    void wheel(int) override {}

    void midi(const uint8_t* d, int n) override {
        if (n < 3) return;
        int type = d[0] & 0xf0, key = d[1] & 127, value = d[2] & 127;
        if (type == 0x90 && value) noteOn(key, value);
        else if (type == 0x80 || type == 0x90) { for (auto& v : voices_) if (v.patch && v.key == key) v.keyUp(); }
        else if (type == 0xb0 && key == 123) { for (auto& v : voices_) if (v.patch) v.keyUp(); }
        else if (type == 0xb0 && key == 120) { for (auto& v : voices_) if (v.counts()) v.fade = FadeFrames; }
    }
    void render(float* const out[Outputs], int frames) override {
        change(); if (volume_ < 0) volume_ = target_;
        for (int done = 0; done < frames;) {
            int n = std::min(Resampler::MaxOut, frames - done); float pairs[Resampler::MaxOut][Resampler::Channels];
            for (int left = resampler_->needed(n); left > 0;) { int m = std::min(left, Piece); play(m); left -= m; }
            resampler_->read(pairs, n);
            for (int i = 0; i < n; ++i, ++done) {
                volume_ += (target_ - volume_) * smooth_; const float* p = pairs[i]; float mix[2];
                for (int s = 0; s < 2; ++s) mix[s] = (p[s] + p[2 + s] + p[4 + s] + p[6 + s]) * volume_;
                if (boosted_) { limit_ += (1 - limit_) * float(5 / rate_); float peak = std::max(std::abs(mix[0]), std::abs(mix[1])); if (peak * limit_ > .98f) limit_ = .98f / peak; mix[0] *= limit_; mix[1] *= limit_; } // down at once, up again in a second
                for (int s = 0; s < 2; ++s) if (out[s]) out[s][done] = mix[s];
                for (int c = 0; c < Resampler::Channels; ++c) if (out[2 + c]) out[2 + c][done] = p[c];
            }
        }
    }
    void setVolume(float position, float boost) override { target_ = Full * position * position * boost; boosted_ = boost > 1; if (!boosted_) limit_ = 1; }

private:
    // ---- the audio thread
    /** a new program plays from the next note on; the old notes keep the old one */
    void change() { if (auto* p = next_.exchange(nullptr, std::memory_order_acq_rel)) { if (current_) leave(current_); current_ = p; } }
    static void leave(Patch* p) { p->users.fetch_sub(1, std::memory_order_release); }
    void noteOn(int key, int velocity) {
        change(); if (!current_) return;
        for (auto& l : current_->layers) for (int side = 0; side < (l.stereo ? 2 : 1); ++side) if (auto s = current_->start(l, side, key, velocity); s.zone) { auto& v = place(); v.start(current_, l, s, key, ++age_); current_->users.fetch_add(1, std::memory_order_relaxed); }
    }
    /** a free slot. With 24 voices the oldest one stops, first of those whose key is up */
    Voice& place() {
        int count = 0; Voice *old = nullptr, *free = nullptr, *fading = nullptr;
        for (auto& v : voices_) {
            if (!v.patch) { free = &v; continue; } if (!v.counts()) { if (!fading || v.fade < fading->fade) fading = &v; continue; } ++count;
            if (!old || std::pair(!v.control.released(), v.age) < std::pair(!old->control.released(), old->age)) old = &v;
        }
        if (count >= Voices) old->fade = FadeFrames;
        if (!free) { free = fading ? fading : old; leave(free->patch); free->patch = nullptr; }
        return *free;
    }
    void play(int frames) {
        float sum[Piece][Resampler::Channels] = {}; for (auto& v : voices_) if (v.patch && !v.render(sum, frames)) { leave(v.patch); v.patch = nullptr; }
        for (int i = 0; i < frames; ++i) highpass_.run(sum[i], resampler_->write());
    }

    const SampleRom rom_; const Objects builtIn_; std::mutex loading_; std::vector<std::shared_ptr<Patch>> patches_; // all that still can play
    std::atomic<Patch*> next_{ nullptr }; Patch* current_ = nullptr; std::array<Voice, Slots> voices_; uint64_t age_ = 0; Highpass highpass_;
    std::unique_ptr<Resampler> resampler_; double rate_ = 48000; std::atomic<float> target_{ Full * .64f }; std::atomic<bool> boosted_{ false }; float volume_ = -1, limit_ = 1, smooth_ = .005f;
};
}
std::unique_ptr<player::SoundEngine> makeSynth(const std::map<std::string, Bytes>& files, Objects builtIn) { return std::make_unique<Synth>(files, std::move(builtIn)); }
}
