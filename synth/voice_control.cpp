#include "voice_control.h"
#include <algorithm>
#include <cmath>

namespace kv::synth {
namespace {
/** what a crossfade takes away for a value from 0 to 1, in units. It is near a quarter of a cosine; the K2000 makes it in steps */
double fadeUnits(double x, double last = 12478) {
    static constexpr int16_t units[] = {
        0, 0, 0, 1, 3, 4, 4, 6, 7, 9, 12, 13, 17, 20, 23, 28, 29, 35, 39, 43, 49, 51,
        59, 64, 69, 76, 79, 89, 95, 103, 110, 114, 126, 135, 144, 154, 158, 172, 182, 194, 204, 210, 227, 240,
        251, 264, 271, 291, 305, 320, 336, 344, 366, 383, 401, 420, 429, 456, 476, 497, 519, 530, 563, 588, 611, 638,
        651, 689, 715, 742, 771, 786, 827, 857, 888, 919, 934, 983, 1016, 1050, 1083, 1101, 1155, 1193, 1229, 1270, 1290, 1331,
        1392, 1436, 1481, 1505, 1574, 1623, 1674, 1727, 1752, 1834, 1892, 1953, 2013, 2045, 2145, 2216, 2285, 2362, 2403, 2522, 2612, 2706,
        2805, 2855, 3017, 3137, 3267, 3398, 3473, 3717, 3901, 4094, 4327, 4456, 4915, 5279, 5777, 6479, 7017, 0 };
    double at = std::clamp(x, 0., 1.) * 127; int i = std::min(126, int(at)); return -(units[i] + ((i < 126 ? units[i + 1] : last) - units[i]) * (at - i));
}
float key128(double key) { return float(std::clamp(key, 0., 127.) / 128); }
}
void VoiceControl::start(const Patch& p, const Layer& l, const Start& s, const SourceValues& channel, int key, int velocity, double glideFrom, uint32_t seed) {
    *this = {}; shared_ = p.shares; bend_ = p.bend; glideStep_ = glideStep(p.glideRate); random_.state = uint16_t(seed >> 8 | 1); patch_ = &p; layer_ = &l; start_ = s; note_ = key; target_ = key; glide_ = glideFrom; velocity_ = velocity; auto& v = values_; auto set = [&](int source, double x) { v[size_t(source)] = float(x); };
    std::copy(channel.begin(), channel.end(), v.begin()); for (int i = src::NoteState; i <= src::ReleaseState; ++i) v[size_t(i)] = 0;
    set(src::NoteState, 1); set(src::KeyState, 1); set(src::AttackState, 1); set(src::PlayRate, 1);
    if (s.own) env_[0].start(*s.own); else env_[0].start(*s.natural); env_[1].start(l.env2, true); env_[2].start(l.env3, true);
    read(channel); mods_.start(l.mods, values_, shared_ ? Mods::All & ~Mods::Shared : Mods::All); set(src::Env2, env_[1].level()); set(src::Env3, env_[2].level()); // the FUNs do not see them in this first tick
    wheel_ = values_[src::PWheel]; fade_ = values_[size_t(l.fade)]; rateNow_ = rateWas_ = pitch(); double silent = env_[0].level(); env_[0].next(speeds(), rateNow_ / 32768.); publish(); was_ = codes(silent); now_ = early_ = codes(env_[0].level());
}
/** the values of the channel, and those that come from the key */
void VoiceControl::read(const SourceValues& channel) {
    auto &v = values_; auto set = [&](int source, double x) { v[size_t(source)] = float(x); };
    std::copy(channel.begin(), channel.begin() + src::NoteState, v.begin()); std::copy(channel.begin() + src::GKeyNum, channel.begin() + src::GHighKey + 1, v.begin() + src::GKeyNum);
    double k = velocity_ / 127.; set(src::KeyNum, key128(glide_)); set(src::BiKeyNum, std::clamp((glide_ - 60) / 128, -1., 1.)); set(src::AttVel, k); set(src::InvAttVel, 1 - k); set(src::BiAttVel, 2 * k - 1);
    for (int i : { 0, 1 }) set(src::VTrig1 + i, (velocity_ >> 4 >= layer_->trigLevel[i]) != layer_->trigReverse[i]);
    if (shared_) { set(src::Asr2, v[src::GAsr2]); set(src::Fun2, v[src::GFun2]); set(src::Lfo2, v[src::GLfo2]); set(src::Lfo2Phase, v[src::GLfo2Phase]); set(src::Fun4, v[src::GFun4]); }
}
/** what the envelopes are now, for the FUNs of the next tick */
void VoiceControl::publish() {
    auto set = [&](int source, double x) { values_[size_t(source)] = float(std::clamp(x, -1., 1.)); };
    { double x = std::max(0., 1 + env_[0].level() / 16384); set(src::AmpEnv, x > 1 ? x - 2 : x == 1 && layer_->natural ? 0 : x); } // above 0 dB, it goes on from the other end; an envelope of a sample that stays at 0 dB gives nothing
    set(src::Env2, env_[1].level()); set(src::Env3, env_[2].level()); set(src::LoopState, env_[0].decays());
}
namespace { double moves(const Layer::Moves& m, const SourceValues& v) { return std::floor(m.depth * v[size_t(m.source)]) + std::floor((m.min + (m.max - m.min) * v[size_t(m.control)]) * v[size_t(m.second)]); } }
VoiceControl::Codes VoiceControl::ending() const { auto c = now_; c[3] = CodeOff; if (layer_->chain.two) c[2] = CodeOff; return c; }
namespace {
constexpr double Rate = 48000, Radians = 2 * 3.14159265358979323846 / Rate;
int codeOf(double number) { int power; double part = std::frexp(std::max(number, 1e-7), &power); return (power - 1) * 2048 + int(4096 * part) - 2048; }
double octaves(double cents) { return std::exp2(cents / 1200); }
double turnOf(double cents) { return 261.6256 * octaves(cents) * Radians; } // 0 cents is C4
double pole(double t) { return 2 * t / (1 + t); }
constexpr double PairLow = 42.7345 * Radians, PairHigh = 18467.18 * Radians;
}
/** the numbers of the DSP stages. Their formulas and limits were measured: each parameter was moved through its range in the original */
VoiceControl::Codes VoiceControl::codes(double envelope) const {
    using Law = Layer::Law; auto& l = *layer_; Codes out{}; auto value = [&](const Layer::Page& p) { return valueOf(p, glide_, velocity_) + moves(p.moves, values_); };
    double faded = 0; if (l.fade) { double x = fade_; faded = fadeUnits(l.fadeReverse ? 1 - std::abs(x) : std::abs(x)); }
    double place = l.panned ? std::clamp(value(l.position), -10000., 10000.) : 0;
    for (size_t k = 0; k < 4; ++k) {
        auto& c = l.controls[k]; auto& p = c.page; double v = c.law == Law::None ? 0 : c.law == Law::Volume ? unitsOf(p, start_, glide_, velocity_) + moves(p.moves, values_) : value(p), f = c.first >= 0 ? value(l.controls[size_t(c.first)].page) : 0, w = std::clamp(turnOf(f), PairLow, PairHigh);
        switch (c.law) {
            case Law::None: break;
            case Law::Volume: v += (l.gates ? 0 : envelope) + sideUnits(k == 3 ? start_.pan : start_.pan2) + faded; if (l.panned) { double x = (k == 3 ? 10000 - place : 10000 + place) / 20000; v += x < 1 ? fadeUnits(x, 19200) : -1e5; } out[k] = levelCode(v); break;
            case Law::Level: out[k] = levelCode(v); break;
            case Law::Pole: if (l.gates && k == 2) v += envelope;
                out[k] = codeOf(std::clamp(pole(std::tan(std::min(.5 * turnOf(v + f), 1.5))), .0030632, 1.751)); break;
            case Law::Pair: out[k] = codeOf(1 - std::cos(std::clamp(turnOf(v), PairLow, PairHigh))); break;
            case Law::Resonance: { // the bandwidth. The original comes from a table; this is within 1 % of it
                double r = -std::clamp(v, -2400., 4800.) / 1200, u = std::sin(.5 * w) * std::exp2(r), a = u * (1 + u * (.1851 + u * (-.2548 + u * (.1166 - .0168 * u))) - .0146 * w + .0027 * w * r); out[k] = codeOf(pole(a)); break; }
            case Law::Width: { double b = std::max(v, 0.) / 2000, t = std::tan(std::min(.5 * turnOf(f) * (std::exp2(b) - std::exp2(-b)), 1.5)); out[k] = codeOf(std::clamp(pole(t), .0030632, 1.4492)); break; }
            case Law::Resonant: { double x = turnOf(v); out[k] = codeOf(std::clamp(x * (1 + x * (-.027539 + x * (-.068524 + x * .011471))), .003067, 1.5488)); break; }
            case Law::Amount: out[k] = codeOf(std::clamp(v / 1000, .1, 4.)); break;
            case Law::Percent: out[k] = codeOf(std::clamp(v / 10000, .001, 16.)); break;
            case Law::Pitch: out[k] = codeOf(std::min(261.665 * octaves(v) / (.5 * Rate), .8333)); break;
            case Law::Slow: out[k] = codeOf(std::min(octaves(v) / (.5 * Rate), .8333)); break;
            case Law::Fade: out[k] = levelCode(std::max(2 * fadeUnits((std::clamp(v, -10000., 10000.) + 10000) / 20000), -18672.)); break;
        }
    }
    return out;
}
int VoiceControl::pitch() const {
    auto& l = *layer_; double cents = centsOf(l, start_, glide_, velocity_) + moves(l.pitch, values_); if (l.bend == Layer::Always || (l.bend == Layer::KeyDown && key_)) bent_ = std::floor(bend_ * wheel_);
    return rateCode(int(cents + bent_));
}
EnvelopeSpeeds VoiceControl::speeds() const {
    EnvelopeSpeeds s; for (size_t i = 0; i < 3; ++i) { auto& x = layer_->speed[i]; s[i] = x.adjust * std::pow(x.key, (glide_ - 60) / 64) * std::pow(x.velocity, velocity_ / 127.) * std::pow(x.depth, values_[size_t(x.source)]); }
    return s;
}
/** where the portamento is one tick later */
double VoiceControl::glided() const { return glide_ < target_ ? std::min(target_, glide_ + glideStep_) : std::max(target_, glide_ - glideStep_); }
void VoiceControl::follow(double at) { moved_ |= patch_->follow(*layer_, start_, at, velocity_); }
void VoiceControl::tick(const Channel& c) {
    ++ticks_; glide_ = glided();
    auto set = [&](int source, double x) { values_[size_t(source)] = float(x); };
    set(src::KeyState, key_); set(src::PPress, c.keyPressure(note_)); set(src::BiPPress, 2 * c.keyPressure(note_) - 1);
    set(src::RandV1, random_.next()); set(src::RandV2, (1 + random_.next()) / 10); set(src::PlayRate, std::min(1., rateNow_ / 65536.));
    if (ticks_ > 1) set(src::ChanState, c.values[src::ChanState]);
    auto speed = speeds_ = speeds(); // the envelopes come before the modulators, and see their values of the tick before
    mods_.next(layer_->mods, values_, shared_ ? Mods::All & ~Mods::Shared : Mods::All);
    set(src::NoteState, !fallen_); // the modulators see it one tick later
    if (since_ >= 0) ++since_;
    if (!frozen_ && (since_ != 1 || !start_.own)) env_[0].next(speed, rateNow_ / 32768.); // the first tick after the key is up stands still
    if (ticks_ == 1) { env_[1].settle(); env_[2].settle(); }
    if (ticks_ > 1 && !frozen_ && since_ != 1) for (int i : { 1, 2 }) env_[i].next(speed);
    publish(); set(src::AttackState, 0); set(src::ReleaseState, fallen_);
}
void VoiceControl::keyUp(int velocity) { if (!key_) return; key_ = false; values_[src::RelVel] = float(velocity) / 127; settle(); }
void VoiceControl::pedal(Pedal p, bool down) {
    auto& l = *layer_; if (p == SustainPedal ? !l.obeysSustain : p == SostenutoPedal ? !l.obeysSostenuto : !l.obeysFreeze) return;
    if (!down) held_ &= ~p; else if (p == SustainPedal || !let_) held_ |= p; // only the sustain pedal catches a voice in its release
    frozen_ = held_ & FreezePedal; settle();
}
void VoiceControl::settle() { let_ = !key_ && !held_ && !layer_->ignoresRelease && !start_.rings; }
void VoiceControl::moveTo(int key, int velocity, double keysPerTick, double from) {
    if (from >= 0) glide_ = from;
    note_ = key; key_ = true; settle(); target_ = key; if (velocity) velocity_ = velocity; if (keysPerTick > 0) glideStep_ = keysPerTick; else glide_ = key; }
bool VoiceControl::stay(int which) { auto all = *this; for (int i = 0; i < 3; ++i) if (which >> i & 1 && !env_[i].stay()) { *this = all; return false; } return true; }
// The odd steps begin a tick. On it, the K2000 finds the new values. It sends the rate between the last two at once and the new one
// 10 ms later; the level comes one step after the rate, and the other numbers of the DSP together with the rate. It looks at the controllers at three moments: for the modulators and the
// envelopes 10 ms before the new rate, for the rate, and 10 ms later for the level.
VoiceControl::Step VoiceControl::next(const Channel& c) {
    if (ended_ >= 0) return { ending(), rateNow_, ++ended_ >= 2 };
    if (step_++ & 1) {
        auto level = now_, old = early_; auto& l = *layer_;
        if (let_ && !fallen_ && (!l.throughAttack || env_[0].attacked()) && (!l.untilDecay || env_[0].decays())) { fallen_ = true; since_ = 0; for (auto& e : env_) e.release(); }
        else if (!let_ && fallen_) { fallen_ = false; since_ = -1; for (auto& e : env_) e.hold(); }
        bool ends = fallen_ && (since_ > 0 || !start_.own ? env_[0].ends(speeds_) : !start_.own->releases()); if (ends || (!frozen_ && env_[0].fadesOut(speeds_))) { ended_ = 0; return { ending(), rateNow_, false }; }
        was_ = now_; rateWas_ = rateNow_; tick(c); follow(glide_); read(c.values); rateNow_ = pitch(); early_ = codes(env_[0].level()); for (size_t i = 0; i < 4; ++i) if (!late(i)) level[i] = (old[i] + early_[i]) >> 1;
        if (!moved_) return { level, (rateWas_ + rateNow_) >> 1, false };
        moved_ = false; return { level, rateNow_, false, &start_.range };
    }
    // A portamento plays the sample of each key that it reaches. The level is that of the new sample one step before the sample
    follow(glided());
    // The new level is found last. What comes after it, the modulators, the crossfade and the bend, belongs to the next tick
    read(c.values); if (step_ > 1) now_ = codes(env_[0].level()); fade_ = values_[size_t(layer_->fade)]; wheel_ = values_[src::PWheel];
    Codes half; for (size_t i = 0; i < 4; ++i) half[i] = late(i) ? (was_[i] + now_[i]) >> 1 : early_[i];
    return { half, rateNow_, false };
}
void SharedControl::start(const Patch& p, Channel& c) { if (p.shares) { mods_.start(p.shared, c.values, Mods::Shared); give(c.values); } }
void SharedControl::next(const Patch& p, Channel& c) { if (p.shares) { mods_.next(p.shared, c.values, Mods::Shared); give(c.values); } }
void SharedControl::give(SourceValues& v) { v[src::GAsr2] = v[src::Asr2]; v[src::GFun2] = v[src::Fun2]; v[src::GLfo2] = v[src::Lfo2]; v[src::GLfo2Phase] = v[src::Lfo2Phase]; v[src::GFun4] = v[src::Fun4]; }
}
