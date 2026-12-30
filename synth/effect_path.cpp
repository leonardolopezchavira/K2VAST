#include "effect_path.h"
#include <cmath>
#include <complex>

namespace kv::synth {
namespace {
constexpr double Pi = 3.14159265358979323846;
constexpr float Largest = 32.f / 3; // of the unit's input: two sides of 5.3 voices
constexpr float Back = 8;           // and from its output to the level of a voice
using C = std::complex<double>;
/** The analog filters, fitted to measurements of the original way from 50 Hz to 15 kHz (within .1 dB): more treble before the unit, and
    less after it. Frequencies in kHz, tau in microseconds. Each sample holds for 30 microseconds */
struct Analog { double zero, pole, low, pair, q, tau, gain; };
constexpr Analog Before{ .81577, 1.68731, 15.6054, 18.4962, 2.59317, 5.285, .9996 }, After{ 1.81235, .92652, 7.44114, 17.4942, 1.73254, -.2195, .99964 };
C response(const Analog& a, double hz) {
    C s(0, hz / 1000); double w = 2 * Pi * hz, x = Pi * hz * 30e-6, hold = x > 0 ? std::sin(x) / x : 1, cut = hz < 15500 ? 1 : hz > 17700 ? 0 : .5 + .5 * std::cos(Pi * (hz - 15500) / 2200);
    return a.gain * (1. + s / a.zero) / (1. + s / a.pole) / (1. + s / a.low) / (1. + s / (a.q * a.pair) + s * s / (a.pair * a.pair)) * std::polar(hold * cut, -w * (a.tau * 1e-6 + 15e-6));
}
/** the answer to one sample, at each phase between two samples. The sum is the same for all phases */
template <size_t Phases, size_t Taps> void fill(std::array<std::array<float, Taps>, Phases>& table, const Analog& a, double rate, int ahead) {
    constexpr double Step = 20; std::vector<C> h; for (double hz = 0; hz < 17700; hz += Step) h.push_back(response(a, hz) * (hz > 0 ? 1 : .5));
    for (size_t p = 0; p < Phases; ++p) {
        double sum = 0; std::array<double, Taps> row;
        for (size_t j = 0; j < Taps; ++j) {
            double t = (double(j) + double(p) / Phases - ahead) / rate, edge = double(j) + double(p) / Phases, e = 6 * std::min(edge, Taps - edge) / Taps; C turn = std::polar(1., 2 * Pi * Step * t), at = 1; double y = 0;
            for (auto& x : h) { y += (x * at).real(); at *= turn; }
            row[j] = y * (e < 1 ? .5 - .5 * std::cos(Pi * e) : 1); sum += row[j];
        }
        for (size_t j = 0; j < Taps; ++j) table[p][Taps - 1 - j] = float(row[j] / sum * a.gain); // the newest sample is the last one
    }
}
constexpr uint8_t Wet[57] = { 0, 1, 5, 9, 12, 15, 17, 19, 21, 23, 25, 27, 29, 31, 33, 35, 37, 39, 41, 43, 45, 47, 49, 51, 53, 55, 57, 59, 61, 63, 67, 71, 75, 79, 83, 87, 91, 95, 99, 103, 107, 109, 111, 113, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127 };
/** The highest value of a source is a little below 1, so 20 + 50 * 1 is 69 */
int moved(double adjust, double depth, int source, const SourceValues& v, int most) { return int(std::clamp(std::floor(adjust + depth * v[size_t(source)] * (32767 / 32768.)), 0., double(most))); }
}
int wetVolume(int percent) { return Wet[std::clamp(percent, 0, 56)]; }

void EffectPath::Volume::jump() { a = b = target; gain = float(std::exp2(b / 6.0206)); if (target == -100) gain = 0; step = 0; }
void EffectPath::Volume::next() {
    constexpr double k = .0075472; // of 8 frames, for 22 ms
    if (a == target && b == target) { step = 0; gain = b == -100 ? 0 : gain; return; }
    a += k * (target - a); b += k * (a - b); if (std::abs(a - target) < .001 && std::abs(b - target) < .001) a = b = target;
    step = (float(std::exp2(b / 6.0206)) - gain) / Part;
}

EffectPath::EffectPath() { fill(in_, Before, 48000, InAhead); fill(out_, After, EffectUnit::Rate, OutAhead); dryVolume_.set(127); dryVolume_.jump(); wetVolume_.jump(); }
int EffectPath::wet(const SourceValues& v) const { return now_.values.type ? moved(now_.wet, now_.wetDepth, now_.wetSource, v, 100) : 0; }
void EffectPath::volumes(int w) { if (w == wet_) return; wet_ = w; dryVolume_.set(dryVolume(w)); wetVolume_.set(wetVolume(w)); }
void EffectPath::select(const EffectSettings& s, const SourceValues& v) {
    if (wait_) next_ = s;
    else if (s.values == now_.values) { now_ = s; update(v); } // the effect goes on
    else if (quiet_ >= Silent) { next_ = s; begin(v); dryVolume_.jump(); wetVolume_.jump(); }
    else { next_ = s; volumes(0); wait_ = 6; } // as in the K2000: dry for 120 ms, then the new effect begins
}
void EffectPath::begin(const SourceValues& v) {
    now_ = next_; playing_ = now_.values; moves(playing_, v); idle_ = !now_.values.type || (!now_.wet && (!now_.wetDepth || !now_.wetSource)); if (!idle_) unit_.start(playing_); volumes(wet(v));
}
void EffectPath::moves(EffectValues& x, const SourceValues& v) const { for (auto& m : now_.moves) if (m.number) moveValue(x, m.number, moved(m.adjust, m.depth, m.source, v, 127)); }
void EffectPath::update(const SourceValues& v) {
    if (idle_ && (now_.values.type && (now_.wet || (now_.wetDepth && now_.wetSource)))) { idle_ = false; unit_.start(playing_); }
    volumes(wet(v)); auto x = now_.values; moves(x, v); if (!(x == playing_)) { playing_ = x; if (!idle_) unit_.change(x); }
}
void EffectPath::tick(const SourceValues& v) {
    if (wait_) { if (!--wait_) begin(v); } else update(v);
    quiet_ = peak_ < 1e-5f ? std::min(quiet_ + 1, int(Silent)) : 0; peak_ = 0;
}
void EffectPath::run(const float in[2], float out[2]) {
    int at = int(frame_ % Ring); float x = (in[0] + in[1]) / Largest; heard_[at] = heard_[at + Ring] = x; peak_ = std::max({ peak_, std::abs(in[0]), std::abs(in[1]) });
    auto& d = dry_[frame_ % 64]; d[0] = in[0]; d[1] = in[1];
    while (sample_ * 36 / 25 + InAhead <= frame_) {
        int last = int((sample_ * 36 / 25 + InAhead) % Ring); const float* row = heard_ + last + Ring - Taps + 1; auto& h = in_[size_t(sample_ * 36 % 25)]; float sum = 0; for (int i = 0; i < Taps; ++i) sum += h[size_t(i)] * row[i];
        float y[2] = {}; if (!idle_) unit_.run(sum, y); int to = int(sample_ % Ring); wetL_[to] = wetL_[to + Ring] = y[0]; wetR_[to] = wetR_[to + Ring] = y[1]; ++sample_;
    }
    int64_t from = frame_ - Delay; float l = 0, r = 0;
    if (from >= 0) {
        int last = int((from * 25 / 36 + OutAhead) % Ring); const float *a = wetL_ + last + Ring - Taps + 1, *b = wetR_ + last + Ring - Taps + 1; auto& h = out_[size_t(from * 25 % 36)];
        for (int i = 0; i < Taps; ++i) l += h[size_t(i)] * a[i];
        for (int i = 0; i < Taps; ++i) r += h[size_t(i)] * b[i];
        l *= Back; r *= Back; peak_ = std::max({ peak_, std::abs(l), std::abs(r) });
    }
    if (frame_ % Part == 0) { dryVolume_.next(); wetVolume_.next(); }
    auto& old = dry_[(frame_ + 64 - Delay) % 64]; out[0] = old[0] * dryVolume_.gain + l * wetVolume_.gain; out[1] = old[1] * dryVolume_.gain + r * wetVolume_.gain;
    dryVolume_.gain += dryVolume_.step; wetVolume_.gain += wetVolume_.step; ++frame_;
}
}
