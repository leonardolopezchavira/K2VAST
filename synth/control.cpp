#include "control.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace kv::synth {
int levelCode(double units) {
    double x = std::clamp(units, LevelMin, LevelMax) / 1200, octave = std::floor(x);
    return int(octave) * 2048 + std::min(2047, int((std::exp2(x - octave) - 1) * 2048 + 1e-6));
}
float gainOf(int32_t c) { // a float has the same form: whole octaves above 23 bits that go on in a straight line
    int32_t bits = c + (127 << 23); float f; if (bits < 0) return 0; std::memcpy(&f, &bits, 4); return f;
}
double levelUnits(int c) { return std::max(LevelMin, 1200 * std::log2(double(gainOf(std::max(c, -32768) * 4096)))); }
double sideUnits(int pan) { static constexpr double units[] = { -600, -252, -58, -15, -4, -2, -1, 0 }; return units[std::min(std::abs(pan), 7)]; }
int rateCode(int cents) { return int(std::lround(32768 * std::exp2(std::clamp(cents, -13200, 1199) / 1200.))); }

double percentUnits(int p) {
    struct Point { int percent; double units; };
    static constexpr Point points[] = { { 0, -20000 }, { 1, -18000 }, { 5, -10000 }, { 10, -8000 }, { 20, -6000 }, { 70, -2000 }, { 100, 0 }, { 250, 10000 } };
    for (size_t i = 1; i < std::size(points); ++i) if (p <= points[i].percent) { auto &a = points[i - 1], &b = points[i]; return a.units + (b.units - a.units) * (std::max(p, 0) - a.percent) / (b.percent - a.percent); }
    return points[7].units;
}

// ---------------------------------------------------------------- the envelopes
namespace {
/** Down, and for small steps up, the K2000 goes in a straight line in dB. For more than 6 dB up, the straight line is in the
    amplitude: in whole steps of 1/1024 of the level at the end, from a start that is rounded down to half a dB. The way through
    the segment is counted in 1/65536 */
double between(double from, double to, double n, int of) {
    if (n >= of - 1e-6) return to;
    double x = n / of; if (to - from <= 1200) return from + (to - from) * x;
    double low = 2 + (from - to < -15000 ? 0 : std::floor(1024 * std::pow(10., (std::ceil((from - to) / 100) - 1) / 40))), way = std::min(1., n * std::floor(65536. / of + .5) / 65536);
    int at = int(low + (1024.55 - low) * way); return to + (at < 3 ? -14380 : at == 3 ? -12007 : std::max(-9600., 4000 * std::log10(at / 1024.)));
}
}
// Attack 1 to 3 and the decay: a segment without time is left out. Only the first one gives its level to the start, and the last
// one the level that stays
void Envelope::start(const EnvelopeSettings& e, bool straight) {
    *this = {}; own_ = &e; straight_ = straight; loops_ = e.repeats; auto& p = e.points; bool rises = p[0].ticks; begin_ = level_ = !rises ? p[0].level : straight ? 0 : Silence; int first = e.loopTo - 1;
    for (int i = 0; i < 4; ++i) { if (i == first) { loop_ = parts_; jumps_ = !p[size_t(i)].ticks; } if (p[size_t(i)].ticks || i == 3) { kind_[size_t(parts_)] = i; part_[size_t(parts_++)] = p[size_t(i)]; } }
    if (loop_ == 0 && rises) silent_ = true;
    if (parts_ == 1 && !part_[0].ticks && !straight) begin_ = level_ = part_[0].level;
    first_ = true; from_ = to_ = level_; point_ = 0;
}
// kind: the number of the segment, 0 to 6
void Envelope::go(int point, double to, double ticks, int kind) {
    point_ = point; from_ = level_; to_ = to; ticks_ = ticks; tick_ = extra_ = 0; speed_ = speeds_[kind < 3 ? 0 : kind == 3 ? 1 : 2]; if (!ticks) { level_ = to; return; }
    // The K2000 adds up steps, and its rounding makes some segments one tick longer. A step of 1 or more goes to the end at once
    if (straight_ && std::min(1., speed_ / ticks) * std::abs(to - level_) >= .99998) speed_ = ticks;
    else if (ticks < .99) speed_ = std::max(speed_, ticks);
    else if (speed_ >= ticks) extra_ = speed_ - ticks + (straight_ || (kind < 4 && to - level_ <= 1200) ? speed_ : 0);
    else if (speed_ == 1 && (straight_ || to - level_ <= 1200) && (oneTickLonger(int(ticks + .5)) || (to == level_ && 65536 % int(ticks + .5) == 0))) extra_ = 1; // without a way to go, also those of 2, 4, 8 ... ticks
}
double Envelope::before(int part) const { return part ? part_[size_t(part - 1)].level : begin_; }
bool Envelope::attacked() const { return !own_ || released_ || !own_->points[0].ticks || (!first_ && (point_ > 0 || holds_ || over(tick_))); }
bool Envelope::decays() const { return !own_ ? looped_ : released_ || parts_ == 1 || (!first_ && (looped_ || holds_ || point_ == parts_ - 1 || (point_ == parts_ - 2 && over(tick_)))); }
// after a segment: which one is next
void Envelope::nextOwn() {
    auto& p = own_->points;
    if (released_) { while (point_ < 7 && !p[size_t(point_)].ticks) ++point_; if (point_ == 7) { done_ = true; return; } int n = point_;
        if (straight_) { // the speed comes from the levels of the program, also where a level is past the end of the range
            double way = p[size_t(n)].level - fall_, to = std::clamp(base_ + p[size_t(n)].level, -1., 1.), part = way ? (to - level_) / way : 1; fall_ = p[size_t(n)].level; go(n + 1, to, p[size_t(n)].ticks * (part < 0 ? 1 : std::max(part, 1e-3)), n); return;
        }
        go(n + 1, base_ + (n == 6 ? -20000 : p[size_t(n)].level), p[size_t(n)].ticks, n); return; }
    auto again = [&] { back_ = false; toPart(loop_); };
    if (back_) { // it is at the level before point_
        if (point_ > loop_ && !(silent_ && point_ == 1)) { go(point_ - 1, before(point_ - 1), part_[size_t(point_ - 1)].ticks, kind_[size_t(point_ - 1)]); return; }
        if (silent_) { if (point_) { go(0, level_, 1, 0); return; } level_ = straight_ ? 0 : Silence; }
        again(); return;
    }
    if (point_ + 1 < parts_) { toPart(point_ + 1); return; }
    if (loop_ < 0 || (own_->repeats && (!loops_ || (jumps_ && loop_ == parts_ - 1 && !own_->points[3].ticks)))) { holds_ = true; return; }
    looped_ = true; if (own_->repeats) --loops_;
    if (own_->bothWays) { back_ = true; int last = parts_ - 1; go(last, silent_ && !last ? level_ : before(last), part_[size_t(last)].ticks, kind_[size_t(last)]); }
    else if (jumps_) { back_ = true; go(loop_, before(loop_), 1, 0); if (loop_ == parts_ - 1 && !own_->points[3].ticks) { from_ = to_; extra_ = 0; } }
    else again();
}
void Envelope::start(const NaturalEnvelope& e) { *this = {}; natural_ = &e; end_ = e.parts.empty() ? 0 : e.parts[0].words; speed_ = 0; looped_ = !end_; }
void Envelope::next(const EnvelopeSpeeds& speeds, double rate) {
    speeds_ = speeds; words_ = rate * TickSeconds * 48000; if (done_) return;
    if (natural_) { if (!speed_) speed_ = speeds[1]; if (!holds_) nextNatural(); return; }
    bool begins = std::exchange(first_, false); if (begins && !released_ && !holds_) toPart(0);
    int waits = std::exchange(waits_, 0); if (waits == 2 || (holds_ && !released_)) return;
    if (waits == 3 && !released_) { nextOwn(); return; }
    for (int guard = 0; guard < 16 && !done_ && !holds_ && over(tick_); ++guard) { nextOwn(); if (jumps_ && looped_ && loop_ == parts_ - 1 && !released_ && !back_ && !ticks_ && point_ == parts_ - 1) return; } // a loop without any time stands still
    if (done_ || holds_ || over(tick_)) return;
    tick_ += speed_; level_ = straight_ ? from_ + (to_ - from_) * std::min(1., tick_ / ticks_) : between(from_, to_, tick_, ticks_);
    if (cuts(tick_)) { if (waits || (begins && !straight_)) waits_ = 3; else nextOwn(); } // the level that stays comes at once
}
// A tick belongs to the part where it ends. After the key is up, the sound falls by the part and by the release together. When
// that part is over, or has no time, it stands still for one tick and then falls by the release only. The speeds change only the
// part that stays, and the release; each keeps the speed that it had at its start
void Envelope::nextNatural() {
    auto& p = natural_->parts; if (done_ || at_ >= p.size()) return;
    size_t was = at_; place_ += words_; if (released_ && !waits_) { waits_ = 1; fall_ = speeds_[2]; } double step = 0, release = p.back().slope * fall_;
    if (falls_) step = release;
    else {
        if (p[at_].words && place_ >= end_ && at_ + 1 < p.size()) { end_ += p[++at_].words; if (p[at_].words && place_ >= end_) end_ += 65536; } // a part that is over in the tick in which it begins goes on until the counter of the K2000 has turned round
        if (at_ != was) speed_ = speeds_[1];
        if (released_ && (at_ != was || !p[at_].words)) falls_ = true;
        else step = p[at_].words ? p[at_].slope * words_ / 1920 + (released_ ? release : 0) : p[at_].slope * speed_;
    }
    if (!released_ && !p[at_].words) looped_ = true;
    level_ += step; done_ = level_ + step <= -18950;
}
bool Envelope::ends(const EnvelopeSpeeds& speeds) const { if (natural_) return done_; auto x = *this; x.next(speeds); if (!x.done_ && x.over(x.tick_)) x.nextOwn(); return x.done_; }
bool Envelope::fadesOut(const EnvelopeSpeeds& speeds) const { if (natural_ || released_) return false; auto x = *this; x.next(speeds); if (!x.holds_ && x.over(x.tick_)) x.nextOwn(); return x.holds_ && x.level_ <= Silence; }
void Envelope::release() { if (released_) return; released_ = true; holds_ = false; if (own_) { base_ = level_; fall_ = 0; point_ = 4; ticks_ = extra_ = tick_ = 0; back_ = false; } }
void Envelope::hold() { released_ = false; holds_ = true; falls_ = false; if (natural_) waits_ = 0; }
}
