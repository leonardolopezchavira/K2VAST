// The control part of one voice: its envelopes, ASRs, LFOs and FUNs, and the level and the rate that they make for the sound part.
#pragma once
#include "patch.h"

namespace kv::synth {
/** the control part of one voice: what it sends to its sound part, step by step */
class VoiceControl {
public:
    /** The layer and its patch must live as long as the voice. glideFrom: the key where the pitch starts; it goes to its own key as fast as the patch says */
    void start(const Patch&, const Layer&, const Start&, const SourceValues& channel, int key, int velocity, double glideFrom, uint32_t seed);
    /** the next values, for the 10 ms that start now. The step after stop is silent */
    /** range: another sample goes on from here, at once with this rate */
    /** codes: the control numbers of the four DSP stages, as levelCode() has them; the last one is the level of the voice */
    using Codes = std::array<int, 4>;
    struct Step { Codes codes; int rate; bool stop; const Range* range = nullptr; int level() const { return codes[3]; } };
    Step next(const Channel&);
    const Codes& first() const { return was_; }
    int firstLevel() const { return was_[3]; }
    int firstRate() const { return rateWas_; }

    void keyUp(int velocity);
    /** the pedals: they hold the voice, also in its release */
    enum Pedal { SustainPedal = 1, SostenutoPedal = 2, FreezePedal = 4 };
    void pedal(Pedal, bool down);
    /** true when the key is up and no pedal holds the voice */
    bool released() const { return let_; }
    bool keyIsDown() const { return key_; }
    /** mono mode: the same voice goes on to another key. velocity: 0 leaves it as it is. keysPerTick: 0 is at once. from: the key where the pitch is now, if it is another one */
    void moveTo(int key, int velocity, double keysPerTick, double from = -1);
    /** the key where the pitch is now */
    double place() const { return glide_; }
    void stopGlide() { target_ = glide_; }
    double value(int source) const { return values_[size_t(source)]; }
    /** for the tests: these envelopes (1, 2 and 4) stay one tick longer where the original can do so. false: one of them is not at such a place */
    bool stay(int which);
    bool beforeTick() const { return step_ & 1; }
private:
    void settle();
    void read(const SourceValues& channel);
    void tick(const Channel&);
    void publish();
    double glided() const;
    void follow(double at);
    Codes codes(double envelope) const;
    int pitch() const;
    Codes ending() const;
    bool late(size_t stage) const { return layer_->gates ? stage == 2 : layer_->controls[stage].law == Layer::Law::Volume; }
    EnvelopeSpeeds speeds() const;
    const Patch* patch_ = nullptr; const Layer* layer_ = nullptr; Start start_;
    SourceValues values_{}; Mods mods_; Envelope env_[3]; Codes was_{}, now_{}, early_{}; double wheel_ = 0, fade_ = 0; EnvelopeSpeeds speeds_{ 1, 1, 1 };
    Random random_; double glide_ = 60, target_ = 60, glideStep_ = 1000, bend_ = 0; mutable double bent_ = 0; int note_ = 60, velocity_ = 0, rateWas_ = 0, rateNow_ = 0, step_ = 0, ticks_ = 0, since_ = -1, ended_ = -1, held_ = 0;
    bool key_ = true, let_ = false, fallen_ = false, frozen_ = false, shared_ = false, moved_ = false;
};
/** what all voices share when Globals is on: ASR2, LFO2, FUN2 and FUN4 run on all the time, and their values belong to the channel */
class SharedControl {
public:
    void start(const Patch&, Channel&);
    void next(const Patch&, Channel&);
private:
    static void give(SourceValues&); Mods mods_;
};
}
