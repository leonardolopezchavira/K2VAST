// Levels, rates and envelopes, 50 times a second, as the K2000 has them.
// The numbers and rules here were measured from what the original system writes to its sound chips (tools/chip_log.cpp), and
// agree with the Musician's Guide where that has them. Nothing here allocates, so the audio thread can use all of it.
//
// Levels are in units of 1/1200 of a factor of two: 200 units are what the K2000 shows as 1 dB, 1200 units are 6.02 dB.
#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "sources.h"

namespace kv::synth {
constexpr int FramesPerStep = 480;      // the chips get a new value every 10 ms, and the control part makes one every 20 ms
constexpr int StepsPerTick = 2;
constexpr double TickSeconds = .02;
constexpr double LevelMin = -19200, LevelMax = 4800; // units; the limits of the amplifier
constexpr double Silence = LevelMin;    // the lowest level of an envelope

/** the level as the chips have it: the whole octaves, and 11 bits below them. The way between two levels is a straight line in this number */
int levelCode(double units);
constexpr int CodeOff = -49152;         // what a voice gets when it ends
/** the factor of a level code with 12 more bits */
float gainOf(int32_t code12);
/** back from the code to units */
double levelUnits(int code);
/** what the amplifier adds for the louder side of a pan from -7 to 7: at the center, both sides are 3 dB down */
double sideUnits(int pan);
/** the playback rate as the chips have it: 32768 is the recorded pitch */
int rateCode(int cents);

/** a level of an envelope, 0 to 150 %, in units */
double percentUnits(int percent);

/** an envelope of a program. The levels of the AMPENV are in units, those of ENV2 and ENV3 go from -1 to 1 */
struct EnvelopeSettings {
    struct Point { double level = 0; int ticks = 0; };
    std::array<Point, 7> points;        // attack 1 to 3, decay, release 1 to 3
    int loopTo = 0;                     // 0 is no loop, 1 to 3 is the attack segment where it starts
    bool bothWays = false;
    int repeats = 0;                    // 0 is no end
    bool releases() const { return points[4].ticks || points[5].ticks || points[6].ticks; }
};
/** the envelope of a sample: slopes in units, each for a number of recorded words. A length of 0 is until the key goes up */
struct NaturalEnvelope { struct Part { int slope = 0, words = 0; }; std::vector<Part> parts; }; // the last part is the release

/** what the ENVCTL page does to the times: 2 makes them half as long. Attack, decay, release */
using EnvelopeSpeeds = std::array<double, 3>;

/** one envelope of one voice, tick by tick */
class Envelope {
public:
    /** straight: as ENV2 and ENV3, which have straight lines from -1 to 1 */
    void start(const EnvelopeSettings&, bool straight = false);
    void start(const NaturalEnvelope&);
    double level() const { return level_; }
    /** the next tick. Each segment keeps the speed that it had at its start. rate: the playback rate, 1 is the recorded pitch; a natural envelope follows it */
    void next(const EnvelopeSpeeds&, double rate = 1);
    /** the key is up: from the next tick on, the release */
    void release();
    /** a pedal holds the voice again, in its release: the level stays until the next release() */
    void hold();
    bool attacked() const;              // the first segment is over
    bool decays() const;                // all attack segments are over
    /** true when the next tick of the release is the last one. For the natural envelope: when it is silent */
    bool ends(const EnvelopeSpeeds&) const;
    /** true when the next tick is the last one of a decay to nothing, while no release goes on */
    bool fadesOut(const EnvelopeSpeeds&) const;
    /** an envelope without any time is at its decay level one tick after the start */
    void settle() { if (own_ && parts_ == 1 && !part_[0].ticks) level_ = part_[0].level; }
    /** Only for the tests. When the ENVCTL page changes the times, some segments are one tick longer in the original
        system, from the way it rounds; this engine always takes the exact time. This makes the segment that ends now longer. false: none ends now */
    bool stay() { if (!own_ || done_) return false; if (cuts(tick_ + speed_)) { waits_ = 1; return true; } if (!holds_ && !over(tick_)) return false; waits_ = 2; return true; }
private:
    void nextOwn();
    bool over(double tick) const { return tick >= ticks_ + extra_ - 1e-6; }
    bool cuts(double tick) const { return over(tick) && !released_ && !back_ && !own_->bothWays && point_ == parts_ - 2 && !part_[size_t(parts_ - 1)].ticks; }
    double before(int part) const;
    void nextNatural();
    void go(int point, double to, double ticks, int kind);
    void toPart(int part) { go(part, part_[size_t(part)].level, part_[size_t(part)].ticks, kind_[size_t(part)]); }
    const EnvelopeSettings* own_ = nullptr; const NaturalEnvelope* natural_ = nullptr;
    double level_ = 0, from_ = 0, to_ = 0, base_ = 0, words_ = 0, place_ = 0, end_ = 0, tick_ = 0, speed_ = 1, fall_ = 1 /* natural: the speed of the release; own: the level of the last release segment */; double ticks_ = 0, extra_ = 0; int point_ = 0, loops_ = 0; size_t at_ = 0; int waits_ = 0;
    std::array<EnvelopeSettings::Point, 4> part_{}; std::array<int, 4> kind_{}; double begin_ = 0; int parts_ = 0, loop_ = -1; // the segments before the release that have a time
    bool looped_ = false, jumps_ = false, silent_ = false, back_ = false, holds_ = false, released_ = false, done_ = false, falls_ = false, straight_ = false, first_ = true; EnvelopeSpeeds speeds_{ 1, 1, 1 };
};

}
