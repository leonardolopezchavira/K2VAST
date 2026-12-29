// The control values of a voice: its level and its pitch, 50 times a second, as the K2000 has them.
// The numbers and rules here were measured from what the original system writes to its sound chips (tools/chip_log.cpp), and
// agree with the Musician's Guide where that has them. Nothing here allocates, so the audio thread can use all of it.
//
// Levels are in units of 1/1200 of a factor of two: 200 units are what the K2000 shows as 1 dB, 1200 units are 6.02 dB.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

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

/** the envelope of a program (its AMPENV page) */
struct EnvelopeSettings {
    struct Point { double level = 0; int ticks = 0; };
    std::array<Point, 7> points;        // attack 1 to 3, decay, release 1 to 3
    int loopTo = 0;                     // 0 is no loop, 1 to 3 is the attack segment where it starts
    bool bothWays = false;
    int repeats = 0;                    // 0 is no end
};
/** the envelope of a sample: slopes in units, each for a number of recorded words. A length of 0 is until the key goes up */
struct NaturalEnvelope { struct Part { int slope = 0, words = 0; }; std::vector<Part> parts; }; // the last part is the release

/** the level of one voice, tick by tick */
class Envelope {
public:
    void start(const EnvelopeSettings&);
    /** rate: the playback rate, 1 is the recorded pitch */
    void start(const NaturalEnvelope&, double rate);
    double level() const { return level_; }
    /** the next tick */
    void next();
    /** the key is up: from the next tick on, the release */
    void release();
    /** Only for the tests. About half of the segments are one tick longer in the original system, from the way it rounds; this
        engine always takes the time that the program has. This makes the segment that ends now longer. false: none ends now */
    bool stay() { if (!own_ || done_) return false; if (cuts(tick_ + 1)) { waits_ = 1; return true; } if (!holds_ && tick_ < ticks_) return false; waits_ = 2; if (released_) ++longer_; return true; }
    /** true when the voice ends. ticks: since the one that saw that the key is up, or -1 */
    bool over(int ticks) const;
private:
    void nextOwn();
    bool cuts(int tick) const { return tick >= ticks_ && !released_ && !back_ && !own_->bothWays && point_ == parts_ - 2 && !part_[size_t(parts_ - 1)].ticks; }
    double before(int part) const;
    void nextNatural();
    void go(int point, double to, int ticks);
    const EnvelopeSettings* own_ = nullptr; const NaturalEnvelope* natural_ = nullptr;
    double level_ = 0, from_ = 0, to_ = 0, base_ = 0, words_ = 0, place_ = 0, end_ = 0; int point_ = 0, tick_ = 0, ticks_ = 0, loops_ = 0; size_t at_ = 0; int waits_ = 0, longer_ = 0;
    std::array<EnvelopeSettings::Point, 4> part_{}; double begin_ = 0; int parts_ = 0, loop_ = -1; // the segments before the release that have a time
    bool jumps_ = false, silent_ = false, back_ = false, holds_ = false, released_ = false, done_ = false, falls_ = false;
};

/** what a voice sends to its sound part, step by step */
class VoiceControl {
public:
    /** offset: the level of the voice without its envelope, in units */
    void start(const EnvelopeSettings* own, const NaturalEnvelope* natural, double rate, double offset);
    int firstLevel() const { return was_; }
    /** the next value, for the 10 ms that start now */
    struct Step { int level; bool stop; };
    Step next();
    /** the key is up */
    void release() { released_ = true; }
    bool released() const { return released_; }
    /** for the tests: stays one tick longer where the original can do so. false: not here */
    bool stay() { if (step_ & 1 || since_ == 0 || ended_ >= 0) return false; return env_.stay(); }
private:
    int code() const { return levelCode(env_.level() + offset_); }
    Envelope env_; double offset_ = 0; int was_ = 0, now_ = 0, step_ = 0, since_ = -1, ended_ = -1; bool own_ = false, released_ = false;
};
}
