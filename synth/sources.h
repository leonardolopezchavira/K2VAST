// The control sources of the K2000: what MIDI sends, and the ASRs, LFOs and FUNs of a layer. Each has a value from -1 to 1 and gets
// a new one 50 times a second. The rules were measured from the original system, like those in control.h. Nothing here allocates.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace kv::synth {
/** the numbers of the control sources, as programs have them. The other numbers below 96 are MIDI controllers */
namespace src {
enum : int { Off = 0, MWheel = 1, ChanState = 32, MPress = 33, BiMPress = 34, PWheel = 35, BiMWheel = 36, AbsPWheel = 37, GAsr2 = 38, GFun2 = 39, GLfo2 = 40, GLfo2Phase = 41, GFun4 = 42, VolCtl = 43, BalCtl = 45, ChanCount = 46,
    Clock4 = 47, Clock2 = 51, SyncState = 55, Clock1 = 56, GPhase1 = 60, GPhase2 = 61, GRand1 = 62, GRand2 = 63, Sustain = 64, PortaSwitch = 65, Sostenuto = 66, Freeze = 69,
    NoteState = 96, KeyState = 97, KeyNum = 98, BiKeyNum = 99, AttVel = 100, InvAttVel = 101, PPress = 102, BiPPress = 103, RelVel = 104, BiAttVel = 105, VTrig1 = 106, VTrig2 = 107, RandV1 = 108, RandV2 = 109,
    Asr1 = 110, Asr2 = 111, Fun1 = 112, Fun2 = 113, Lfo1 = 114, Lfo1Phase = 115, Lfo2 = 116, Lfo2Phase = 117, Fun3 = 118, Fun4 = 119, AmpEnv = 120, Env2 = 121, Env3 = 122, LoopState = 123, PlayRate = 124, AttackState = 125, ReleaseState = 126,
    On = 127, MinusOn = 128, GKeyNum = 129, GAttVel = 130, GLowKey = 131, GHighKey = 132, FirstConstant = 133, Count = 256 };
}
using SourceValues = std::array<float, src::Count>;

// ---------------------------------------------------------------- the pages of a layer
struct AsrSettings { enum Mode { Normal, Hold, Repeat }; int trigger = 0, mode = 0, delay = 0, attack = 0, release = 0; }; // the times are in ticks
struct LfoSettings { int shape = 1; double minHz = 0, maxHz = 0; int rate = 0; double phase = 0; };
struct FunSettings { int function = 0, a = 0, b = 0; };
/** the first number is for ASR1, LFO1 and FUN1 */
struct ModSettings { AsrSettings asr[2]; LfoSettings lfo[2]; FunSettings fun[4]; };

/** true if a segment of so many ticks is one tick longer in the K2000 */
bool oneTickLonger(int ticks);

class Asr {
public:
    void start(const AsrSettings&, double trigger);
    /** still: only the trigger counts in this tick */
    void next(const AsrSettings&, double trigger, bool still = false);
    double value() const { return value_; }
private:
    enum State { Idle, Ending, Delay, Attack, Top, Release } state_ = Idle;
    void go(const AsrSettings&, bool first);
    void fall(const AsrSettings&);
    double value_ = 0; int left_ = 0; bool on_ = false, quick_ = false, late_ = false, ready_ = true; // ready: the trigger was off since the last end
};
class Lfo {
public:
    void start(const LfoSettings& s) { phase_ = s.phase; }
    void next(const LfoSettings&, double control);
    double value(const LfoSettings&) const;
    double phase() const;
private:
    double phase_ = 0;
};
class Fun {
public:
    void start(const FunSettings& s, double a, double b) { *this = {}; run(s.function, a, b, true); }
    void next(const FunSettings& s, double a, double b) { run(s.function, a, b, false); }
    double value() const { return y_; }
private:
    void run(int function, double a, double b, bool first);
    double y_ = 0, low_ = 0, phase_ = 0; bool on_ = false;
};

/** the ASRs, LFOs and FUNs of a layer, or those that all layers share. Each reads the values and writes its own there, in the order
    of the K2000: ASR1, ASR2, FUN1, FUN2, LFO1, LFO2, FUN3, FUN4. So FUN1 and FUN2 have the LFOs of the tick before */
class Mods {
public:
    enum Part { Asr1 = 1, Asr2 = 2, Lfo1 = 4, Lfo2 = 8, Fun1 = 16, Fun2 = 32, Fun3 = 64, Fun4 = 128, All = 255, Shared = Asr2 | Lfo2 | Fun2 | Fun4 };
    void start(const ModSettings& s, SourceValues& v, int parts) { started_ = false; run(s, v, parts, true); }
    void next(const ModSettings& s, SourceValues& v, int parts) { run(s, v, parts, false); }
private:
    void run(const ModSettings&, SourceValues&, int parts, bool first);
    Asr asr_[2]; Lfo lfo_[2]; Fun fun_[4]; bool started_ = false; // the ASRs stand still for one tick after the start
};

struct Random { uint16_t state = 1; float next(); }; // from -1 to 1, another one each time
/** the values that all voices share: MIDI controllers, the wheel, pressure, clocks, the keys that are down */
class Channel {
public:
    Channel();
    void controller(int number, int value);
    void wheel(int value14) { wheel_ = double(value14 - 8192) / (value14 > 8192 ? 8191 : 8192); }
    void pressure(int value) { pressure_ = value / 127.; }
    void keyPressure(int key, int value) { keys_[std::size_t(key & 127)] = float(value) / 127; }
    float keyPressure(int key) const { return keys_[std::size_t(key & 127)]; }
    void noteOn(int key, int velocity) { down_[std::size_t(key & 127)] = true; range(); values[src::GKeyNum] = float(key) / 128; values[src::GAttVel] = float(velocity) / 127; }
    /** mono mode: the lowest and the highest key are both the key before this one */
    void only(int key) { values[src::GLowKey] = values[src::GHighKey] = float(key) / 128; }
    void noteOff(int key, bool mono = false) { down_[std::size_t(key & 127)] = false; if (!mono) range(); }
    /** 20 ms later. voices: how many sound */
    void next(int voices);
    SourceValues values{};
private:
    void range();
    double wheel_ = 0, smoothWheel_ = 0, pressure_ = 0, smoothPressure_ = 0; std::array<float, 128> keys_{}; std::array<bool, 128> down_{}; uint32_t ticks_ = 0; Random random_;
};
}
