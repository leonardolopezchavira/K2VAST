#include "synth.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include "core/audition.h"
#include "core/program.h"
#include "resampler.h"
#include "sample_player.h"
#include "voice_control.h"

namespace kv::synth {
namespace {
constexpr int Voices = 24, Slots = 2 * Voices; // the K2000 has 24; the other slots are for those that fade out because a new note needs their place
constexpr int FadeFrames = 240, Piece = 64, Waiting = 64, TickFrames = FramesPerStep * StepsPerTick;
constexpr float SampleLevel = .5f;             // a sample goes into the DSP 6 dB below its largest value
constexpr float Full = .25f;                   // the main output with the volume at its highest; the same as with the original system

struct Voice {
    Patch* patch = nullptr; const Layer* layer = nullptr; SamplePlayer player; VoiceControl control; int key = 0, fade = -1; uint64_t age = 0;
    int frame = FramesPerStep, rate = 0, wait = 0 /* frames until it begins */; Dsp dsp; struct Out { int pair = 0; float side[2] = {}; } outs[2];
    static std::array<int32_t, 4> fine(const VoiceControl::Codes& c) { return { c[0] * 4096, c[1] * 4096, c[2] * 4096, c[3] * 4096 }; }
    bool counts() const { return patch && fade < 0; }

    void start(Patch* p, const Layer& l, const Start& s, const Channel& c, int k, int velocity, double glideFrom, uint64_t a) {
        { auto old = dsp; *this = {}; dsp = old; } patch = p; layer = &l; key = k; age = a; uint32_t seed = uint32_t(a) * 0x9E3779B9u; control.start(*p, l, s, c.values, k, velocity, glideFrom, seed); rate = control.firstRate(); player.start(s.range, rate, seed);
        // the other side of the pan goes down by 6 dB for each step, and this side a little up
        for (int i : { 0, 1 }) { auto& o = i ? l.second : l.out; int pan = i ? s.pan2 : s.pan; float g = std::exp2(float(4 - o.gain)), far = g / float(1 << std::abs(pan)); outs[i] = { o.pair, { pan <= 0 ? g : far, pan <= 0 ? far : g } }; }
        dsp.start(l.chain, fine(control.first()));
    }
    /** false: the voice is free again */
    template <class Tell> bool render(float (*out)[Resampler::Channels], int frames, const Channel& c, Tell&& tell) {
        int before = std::min(wait, frames); wait -= before; if (before && fade >= 0) return false; // nothing of it was heard yet
        for (int done = before; done < frames;) {
            if (frame == FramesPerStep) { auto s = control.next(c); if (s.stop) return false; if (fade < 0) tell(done, s.level(), s.rate); dsp.go(fine(s.codes)); frame = 0; if (s.range) player.change(*s.range, rate = s.rate); else if (s.rate != rate) player.glide(rate = s.rate); }
            int n = std::min({ frames - done, FramesPerStep - frame, Piece }); float x[Piece]; player.render(x, n);
            for (int i = 0; i < n; ++i) x[i] *= SampleLevel;
            float y[2][Piece]; dsp.render(x, y, n);
            if (fade >= 0) for (int i = 0; i < n; ++i) { float g = float(fade) / FadeFrames; for (auto& o : y) o[i] *= g; if (fade) --fade; }
            for (int k = 0; k < (layer->chain.two ? 2 : 1); ++k) { auto& o = outs[k]; for (int i = 0; i < n; ++i) { out[done + i][2 * o.pair] += y[k][i] * o.side[0]; out[done + i][2 * o.pair + 1] += y[k][i] * o.side[1]; } }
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
    Synth(const std::map<std::string, Bytes>& files, Objects builtIn, std::function<void(const Shown&)> watch) : rom_(sampleRom(files)), builtIn_(std::move(builtIn)), watch_(std::move(watch)), resampler_(std::make_unique<Resampler>(48000)) { for (int i = 0; i < 128; ++i) glideRates_[size_t(i)] = prog::scale(prog::field("common", "portaRate").scale).num(i).value_or(0); }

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
    int latency() const override { return resampler_->delay() + int(std::lround(EffectPath::Delay * rate_ / 48000)); }
    bool screen(player::Screen&) override { return false; } // it has no operating system with a display
    void button(int, bool) override {}
    void wheel(int) override {}

    void midi(const uint8_t* d, int n) override {
        if (n < 2 || (n < 3 && (d[0] & 0xf0) != 0xd0)) return;
        change(); int type = d[0] & 0xf0, key = d[1] & 127, value = n > 2 ? d[2] & 127 : 0;
        if (type == 0x90 && value) noteOn(key, value);
        else if (type == 0x80 || type == 0x90) noteOff(key, type == 0x80 ? value : 64);
        else if (type == 0xa0) channel_.keyPressure(key, value);
        else if (type == 0xd0) channel_.pressure(key);
        else if (type == 0xe0) channel_.wheel(value << 7 | key);
        else if (type == 0xb0) controller(key, value);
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
    void change() {
        auto* p = next_.exchange(nullptr, std::memory_order_acq_rel); if (!p) return;
        for (auto& w : waiting_) w.layer = nullptr;
        if (current_) leave(current_);
        current_ = p; keys_ = 0; glideRate_ = p->glideRate; glides_ = p->glides; shared_.start(*p, channel_); effect_.select(p->effect, channel_.values);
    }
    static void leave(Patch* p) { p->users.fetch_sub(1, std::memory_order_release); }
    /** 20 ms later, for what all voices share */
    void tick() {
        if (current_ && current_->mono && active()) { double step = glides_ ? glideStep(glideRate_) : 999; place_ = place_ < monoKey_ ? std::min<double>(monoKey_, place_ + step) : std::max<double>(monoKey_, place_ - step); }
        channel_.next(sounding()); if (current_) shared_.next(*current_, channel_); effect_.tick(channel_.values);
    }
    int sounding() const { int n = 0; for (auto& v : voices_) n += v.counts(); return n; }

    /** a layer that starts later: after its delay */
    struct Later { const Layer* layer = nullptr; int key = 0, velocity = 0; int64_t frames = 0; bool down = true; double from = 0; int moved = 0, release = 64, held = 0; /* mono mode: the velocity of the last key that came during the delay */ };
    /** true if a voice of this layer also starts, or goes on, when the key is up before its time */
    bool stays(const Later& w) const { auto& l = *w.layer; return w.held || (l.obeysSustain && channel_.values[src::Sustain] >= .5f) || l.throughAttack || l.untilDecay || l.ignoresRelease; }
    bool hears(const Layer& l, int place, int velocity) const { return l.plays(place, velocity) && enabled(l); }
    bool enabled(const Layer& l) const { int x = std::clamp(int(std::floor(128 * channel_.values[size_t(l.enable)] + .01)), -128, 127); bool in = x >= l.enableMin && x <= l.enableMax; return in != l.enableReverse; }
    /** With portamento, the layers and the samples are those of the key where the pitch starts */
    void trigger(int key, int velocity, bool keyUp) {
        int place = current_->mono && glides_ && !keyUp ? int(glideFrom_) : key;
        int count = 0; int64_t begins = std::max(now_, free_); // the processor of the K2000 needs about 1 ms for each layer, and a little more for each key
        for (auto& l : current_->layers) {
            if (l.atKeyUp != keyUp || !hears(l, place, velocity)) continue;
            double x = sourceAtStart(l, channel_.values, l.delaySource, key, velocity), seconds = l.minDelay + (l.maxDelay - l.minDelay) * x;
            bool down = !keyUp || (current_->mono && keys_); double from = keyUp ? key : glideFrom_; Later n{ &l, key, velocity, std::lround(seconds * 48000), down, from, 0, keyUp ? velocity : 64 }; ++count; if (seconds < .0005) begin(n, slot(begins + (count - 1) * 47));
            else if (down || stays(n)) for (auto& w : waiting_) if (!w.layer) { w = n; break; }
            if (l.opaque) break;
        }
        if (count) free_ = begins + count * 65 - 10;
    }
    /** how many frames a voice waits that is ready at this time. The K2000 gives new voices to its chips every 2 ms, one or two of them.
        So layers with almost the same sound do not begin together, and the keys of a chord begin one after the other */
    int slot(int64_t ready) {
        if (ready > slot_ + 96 || slot_ < 0) { slot_ = slot_ < 0 || slot_ + 96 <= now_ ? ready : slot_ + (ready - slot_ + 95) / 96 * 96; inSlot_ = 0; }
        else if (ready > slot_ || inSlot_ == 2) { slot_ += 96; inSlot_ = 0; }
        return int(slot_ - now_) + (inSlot_++ ? 3 : 0);
    }
    /** wait: frames until the sound begins */
    void begin(const Later& n, int wait = 0) {
        auto& l = *n.layer; int key = n.key, velocity = n.velocity; int sides = l.stereo ? 2 : 1; bool alt = sourceAtStart(l, channel_.values, l.altSource, key, velocity) >= .5, glide = current_->mono && glides_ && n.down;
        channel_.values[src::ChanCount] = float(std::min(1., (sounding() + sides) / 24.)); // the new voices count at once
        for (int side = 0; side < sides; ++side) if (auto s = current_->start(l, side, glide ? int(n.from) : key, velocity, alt); s.zone) {
            auto& v = place(); v.start(current_, l, s, channel_, key, velocity, glide ? n.from : key, ++age_); v.wait = wait; tell(v, 0, Shown::Starts, v.control.firstLevel(), v.rate); current_->users.fetch_add(1, std::memory_order_relaxed);
            if (glideRate_ != current_->glideRate) v.control.moveTo(key, 0, glideStep(glideRate_));
            if (current_->mono && (monoKey_ != key || (glide && place_ != n.from))) v.control.moveTo(monoKey_, n.moved, glides_ ? glideStep(glideRate_) : 0, place_); // another key came during the delay
            for (auto p : { VoiceControl::SostenutoPedal, VoiceControl::FreezePedal }) if (n.held & p) v.control.pedal(p, true);
            if (!n.down) { for (auto p : { std::pair{ VoiceControl::SustainPedal, src::Sustain } }) if (channel_.values[size_t(p.second)] >= .5f) v.control.pedal(p.first, true); v.control.keyUp(n.release); }
        }
    }
    void noteOn(int key, int velocity) {
        channel_.noteOn(key, velocity); if (!current_) return;
        if (current_->mono) { monoOn(key, velocity); return; }
        trigger(key, velocity, false);
    }
    void noteOff(int key, int velocity) {
        channel_.noteOff(key, current_ && current_->mono); if (!current_) return;
        if (current_->mono) { if (monoOff(key, velocity)) return; } else { for (auto& w : waiting_) if (w.key == key) letGo(w, velocity); for (auto& v : voices_) if (v.patch && v.key == key) up(v, velocity); }
        trigger(key, velocity, true); // with the velocity of the release
    }
    void letGo(Later& w, int velocity) { if (!w.layer || !w.down) return; w.down = false; w.release = velocity; if (!stays(w)) w.layer = nullptr; }
    void up(Voice& v, int velocity) { if (channel_.values[src::Sustain] >= .5f) v.control.pedal(VoiceControl::SustainPedal, true); v.control.keyUp(velocity); }
    void controller(int number, int value) {
        bool was = number < 96 && channel_.values[size_t(number)] >= .5f, down = value >= 64; channel_.controller(number, value);
        if (number == 5) glideRate_ = glideRates_[size_t(value)]; // a new program brings its own rate and switch
        if (number == src::PortaSwitch) glides_ = down;
        if (number == src::Sustain || number == src::Sostenuto || number == src::Freeze) {
            auto pedal = number == src::Sustain ? VoiceControl::SustainPedal : number == src::Sostenuto ? VoiceControl::SostenutoPedal : VoiceControl::FreezePedal;
            // the sustain pedal holds only the notes whose key is up, so that a key that is down can still end its note
            if (down || was) for (auto& v : voices_) if (v.counts() && (!down || pedal != VoiceControl::SustainPedal || !v.control.keyIsDown())) v.control.pedal(pedal, down);
            for (auto& w : waiting_) if (w.layer) { // these pedals hold a layer in its delay too
                if (!down) w.held &= ~pedal; else if (pedal != VoiceControl::SustainPedal && (pedal == VoiceControl::SostenutoPedal ? w.layer->obeysSostenuto : w.layer->obeysFreeze)) w.held |= pedal;
                if (!w.down && !stays(w)) w.layer = nullptr;
            }
        }
        if (number == 123) { for (auto& v : voices_) if (v.patch) v.control.keyUp(64); channel_.values[src::ChanState] = 0; for (auto& w : waiting_) w.layer = nullptr; keys_ = 0; }
        if (number == 120) { for (auto& v : voices_) if (v.counts()) fade(v); for (auto& w : waiting_) w.layer = nullptr; keys_ = 0; }
    }

    // ---- mono mode: one key at a time, the last one that went down. The others wait, and come back when it goes up
    
    Voice* leader() { Voice* n = nullptr; for (auto& v : voices_) if (v.counts() && v.patch == current_ && !v.control.released() && (!n || v.age > n->age)) n = &v; return n; }
    bool active() { bool any = leader(); for (auto& w : waiting_) any |= w.layer != nullptr; return any; }
    void follow() { for (auto& v : voices_) if (v.counts() && v.patch == current_) { glideFrom_ = v.control.place(); } if (auto* v = leader()) glideFrom_ = v->control.place(); }
    void moveAll(int key, int velocity) { monoKey_ = key; for (auto& w : waiting_) if (velocity) w.moved = velocity; for (auto& v : voices_) if (v.counts() && v.patch == current_ && !v.control.released()) { v.key = key; v.control.moveTo(key, velocity, glides_ ? glideStep(glideRate_) : 0); } }
    void remove(int key) { int n = 0; for (int i = 0; i < keys_; ++i) if (held_[size_t(i)] != key) held_[size_t(n++)] = uint8_t(held_[size_t(i)]); keys_ = n; }
    void monoOn(int key, int velocity) {
        bool overlaps = keys_ > 0, sounds = active();
        if (sounds && !leader()) glideFrom_ = place_; else follow(); // during the delay, the portamento goes on
        double from = sounds || overlaps || current_->glidesAtStart ? glideFrom_ : key; auto push = [&] { channel_.only(overlaps ? held_[size_t(keys_ - 1)] : key); remove(key); held_[size_t(keys_++)] = uint8_t(key); monoKey_ = key; };
        bool plays = false; for (auto& l : current_->layers) plays |= l.hasKey(key);
        if (!plays) return; // the K2000 does not see a key that is in the range of no layer
        if (sounds && current_->legato) { push(); moveAll(key, velocity); return; }
        push(); glideFrom_ = place_ = from; for (auto& x : voices_) if (x.counts() && x.patch == current_) fade(x);
        for (auto& w : waiting_) w.layer = nullptr;
        trigger(key, velocity, false);
    }
    /** true: another key is still down */
    bool monoOff(int key, int velocity) {
        int all = keys_; bool top = keys_ && held_[size_t(keys_ - 1)] == key; remove(key); if (keys_ == all) return true;
        if (keys_) { trigger(key, velocity, true); if (top) moveAll(held_[size_t(keys_ - 1)], 0); return true; }
        channel_.only(key); for (auto& w : waiting_) letGo(w, velocity);
        follow(); for (auto& v : voices_) if (v.counts() && v.patch == current_) { if (v.control.keyIsDown()) up(v, velocity); v.control.stopGlide(); }
        return false;
    }

    /** a free slot. With 24 voices the oldest one stops, first of those whose key is up. The lowest key stays */
    Voice& place() {
        int count = 0; Voice *old = nullptr, *free = nullptr, *fading = nullptr, *deep = nullptr; int lowest = 128; for (auto& v : voices_) if (v.counts() && v.control.keyIsDown()) lowest = std::min(lowest, v.key);
        for (auto& v : voices_) {
            if (!v.patch) { free = &v; continue; } if (!v.counts()) { if (!fading || v.fade < fading->fade) fading = &v; continue; } ++count;
            if (v.control.keyIsDown() && v.key == lowest) { deep = &v; continue; }
            if (!old || std::pair(!v.control.released(), v.age) < std::pair(!old->control.released(), old->age)) old = &v;
        }
        if (!old) old = deep;
        if (count >= Voices) fade(*old);
        if (!free) { free = fading ? fading : old; leave(free->patch); free->patch = nullptr; }
        return *free;
    }
    void fade(Voice& v) { v.fade = FadeFrames; tell(v, 0, Shown::Ends, CodeOff, v.rate); }
    void tell(const Voice& v, int at, Shown::What what, int level, int rate) { if (watch_) watch_({ now_ + at, v.age, what, level, rate }); }
    void play(int frames) {
        for (int left = frames; left > 0;) { // what waits comes at its own time
            int n = left; if (!frame_) tick(); n = std::min(n, TickFrames - frame_); for (auto& w : waiting_) if (w.layer) n = int(std::min<int64_t>(n, std::max<int64_t>(1, w.frames)));
            part(n); left -= n; frame_ = (frame_ + n) % TickFrames;
            for (auto& w : waiting_) if (w.layer && (w.frames -= n) <= 0) { auto x = w; w.layer = nullptr; begin(x); }
        }
    }
    void part(int frames) {
        float sum[Piece][Resampler::Channels] = {}; for (auto& v : voices_) if (v.patch && !v.render(sum, frames, channel_, [&](int at, int level, int rate) { tell(v, at, Shown::Goes, level, rate); })) { if (v.fade < 0) tell(v, 0, Shown::Ends, CodeOff, v.rate); leave(v.patch); v.patch = nullptr; }
        now_ += frames;
        for (int i = 0; i < frames; ++i) { // the first pair goes through the effect, and the others wait as long as that takes
            auto& other = later_[size_t(late_++ % EffectPath::Delay)]; float a[2]; effect_.run(sum[i], a); std::copy(a, a + 2, sum[i]); std::swap_ranges(other.begin(), other.end(), sum[i] + 2); highpass_.run(sum[i], resampler_->write());
        }
    }

    const SampleRom rom_; const Objects builtIn_; const std::function<void(const Shown&)> watch_; int64_t now_ = 0, free_ = 0, slot_ = -1; int inSlot_ = 0; std::mutex loading_; std::vector<std::shared_ptr<Patch>> patches_; // all that still can play
    std::atomic<Patch*> next_{ nullptr }; Patch* current_ = nullptr; std::array<Voice, Slots> voices_; uint64_t age_ = 0; Highpass highpass_; EffectPath effect_; std::array<std::array<float, Resampler::Channels - 2>, EffectPath::Delay> later_{}; uint64_t late_ = 0;
    Channel channel_; SharedControl shared_; int frame_ = 0; std::array<Later, Waiting> waiting_{}; std::array<uint8_t, 128> held_{}; int keys_ = 0, monoKey_ = 60; std::array<double, 128> glideRates_{}; double glideFrom_ = 12, place_ = 12, glideRate_ = 0; bool glides_ = false;
    std::unique_ptr<Resampler> resampler_; double rate_ = 48000; std::atomic<float> target_{ Full * .64f }; std::atomic<bool> boosted_{ false }; float volume_ = -1, limit_ = 1, smooth_ = .005f;
};
}
std::unique_ptr<player::SoundEngine> makeSynth(const std::map<std::string, Bytes>& files, Objects builtIn, std::function<void(const Shown&)> watch) { return std::make_unique<Synth>(files, std::move(builtIn), std::move(watch)); }
}
