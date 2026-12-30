#include "effects.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace kv::synth {
namespace {
#include "effects_tables.inc"
constexpr double Pi = 3.14159265358979323846;
constexpr int Ms = 37;           // the unit counts 37 samples for a ms, also in its texts, but it runs at 33.3 for a ms. So all its times are 9/8 longer than shown
constexpr float Spread = .625f;  // the gain of its all-pass filters
constexpr float Mixer[11] = { 0, 8, 8, 12, 16, 22, 32, 42, 64, 84, 128 }; // each /128
constexpr float Back[11] = { 0, 12, 26, 38, 52, 65, 76, 88, 104, 116, 120 }, BackEq[11] = { 0, 12, 26, 39, 52, 63, 78, 92, 100, 110, 124 }, BackTaps[11] = { 0, 12, 26, 39, 52, 65, 78, 88, 100, 114, 124 }, BackFlange[3][11] = { { 0, 12, 26, 39, 52, 64, 76, 88, 104, 116, 120 }, { 0, 12, 25, 39, 52, 65, 78, 92, 104, 114, 128 }, { 0, 12, 26, 39, 52, 65, 78, 92, 104, 116, 128 } }; // the last two: with parametric EQ, with 4 taps
constexpr float EarlyLevel[11] = { 0, 4, 6, 9, 12.5, 17.75, 25, 37, 54, 78, 112 }, LaterLevel[11] = { 0, 2, 3, 4.5, 6.25, 8.75, 12.5, 18.5, 27, 38, 56 };
float at(const float (&t)[11], int v) { return t[std::clamp(v, 0, 10)] / 128; }
int delayTime(int v) { return v <= 40 ? 36 * v : v <= 112 ? 186 * (v - 41) + 1686 : 374 * (v - 113) + 15374; }
// Parametric EQ: the signal, and three band-passes side by side with these gains
constexpr double BandGain[3][13] = { { -.78125, -.71875, -.625, -.5, -.375, -.25, 0, .25, .5625, 1.015625, 1.5, 2.25, 3.125 }, { -.75, -.6875, -.625, -.5, -.375, -.25, 0, .25, .625, 1.015625, 1.5, 2.1875, 3 }, { -.8125, -.71875, -.625, -.5, -.375, -.25, 0, .25, .5625, .96875, 1.375, 2.125, 2.875 } };
constexpr double Band1[15] = { .10, .14, .20, .28, .40, .56, .80, 1.13, 1.60, 2.26, 3.20, 4.53, 6.40, 9.05, 12.0 };
constexpr double Band2[22] = { 13.0, .12, .16, .20, .25, .315, .40, .50, .63, .80, 1.00, 1.25, 1.60, 2.00, 2.50, 3.20, 4.00, 5.00, 6.40, 8.00, 10.00, 13.0 }; // the first one is an error of the original: 0.10 is shown
constexpr double Band3[29] = { .101, .1214, .1394, .1698, .2021, .24, .28, .34, .40, .48, .56, .67, .80, .95, 1.13, 1.35, 1.60, 1.90, 2.26, 2.69, 3.20, 3.80, 4.53, 5.40, 6.40, 8.0, 9.05, 10.80, 12.0 };
// Graphic EQ: half of the signal and nine band-passes, side by side
constexpr double GraphicB[9] = { 2.40625, 4.8125, 9.625, 19.25, 33, 66, 110, 176, 132 }, GraphicA1[9] = { -2041.09375, -2034.078125, -2019.625, -1989, -1922, -1768, -1408, -548, 1232 }, GraphicA2[9] = { 1017.1875, 1010.4375, 997.0625, 970.75, 920, 828, 680, 512, 633 };
constexpr double GraphicGain[13] = { -.21591, -.19318, -.17045, -.14205, -.1108, -.05682, 0, .09091, .19318, .32955, .5, .72727, 1 };
constexpr double LowPass[23] = { 400, 479, 571, 670, 801, 952, 1131, 1349, 1597, 1906, 2254, 2698, 3200, 3799, 4532, 5382, 6436, 7643, 9041, 10883, 12853, 15267, 17999 };
constexpr float CoarseB[23] = { 8, 8, 12, 14, 16, 18, 22, 26, 31, 35.5f, 40, 46.5f, 55.25f, 63.5f, 73, 83, 96, 109.5f, 124.5f, 143.5f, 166, 196, 240 }; // the types with gated and reverse reverb have the same filter in rounded numbers
constexpr float CoarseA[23] = { -479, -473, -465.5f, -457.5f, -447.125f, -436.5f, -423, -407, -390, -369.75f, -350, -325.75f, -290.75f, -258.25f, -220.0625f, -179, -128.625f, -75, -14, 62.25f, 150.75f, 272.25f, 451.5f };
constexpr float DryReverb[11] = { 0, .5f, .75f, .875f, 1.25f, 1.5f, 2, 2.5f, 3.5f, 4.5f, 6 }; // the dry signal of the ultimate reverb and the room simulator is loud
// rooms and halls
constexpr int16_t RoomSpread[5] = { 181, 269, 317, 359, 401 }, HallSpread[5] = { 449, 577, 653, 673, 811 }, RoomComb[5] = { 1470, 1722, 2128, 2370, 2530 }, HallComb[5] = { 2788, 3120, 3390, 3726, 4020 };
constexpr int16_t TailAt[2][5] = { { 202, -321, 575, -848, 1130 }, { 170, -246, 461, -693, 1199 } };
constexpr double HallTime[22] = { 1.00, 1.15, 1.33, 1.53, 1.77, 2.00, 2.35, 2.71, 3.13, 3.61, 4.16, 4.80, 5.54, 6.39, 7.37, 8.50, 9.80, 11.3, 13.0, 15.0, 17.3, 20.0 };
constexpr double UltimateTime[31] = { 1.0, 1.2, 1.4, 1.6, 1.9, 2.2, 2.5, 2.9, 3.4, 4.0, 4.6, 5.4, 6.3, 7.4, 8.6, 10, 12, 14, 16, 19, 22, 25, 29, 34, 40, 46, 54, 63, 74, 86, 99 };
// the values of the ultimate reverb that each size of the room simulator stands for. The decay is that of the largest volume, so it is shorter in smaller rooms
struct Room { int width, earlyMs, earlySpread, laterMs, laterSpread, volume; }; constexpr Room Rooms[5] = { { 2, 0, 1, 5, 0, 1 }, { 3, 5, 3, 12, 0, 2 }, { 4, 10, 4, 25, 0, 4 }, { 5, 25, 5, 50, 0, 6 }, { 8, 40, 6, 70, 0, 9 } };
constexpr const char* RoomSpreads[5] = { "000000000111122222222222", "000011122233445555555555", "001111223344556666666666", "112233445667777778888888", "234566777888888999999999" }; // the later spread for each decay time
constexpr int Near[11] = { 0, 4, 5, 6, 6, 7, 7, 8, 9, 9, 10 }, Middle[11] = { 0, 2, 2, 3, 4, 4, 5, 6, 6, 7, 8 }, Far[11] = { 0, 0, 1, 2, 2, 3, 4, 4, 5, 6, 6 };
// gated and reverse reverb
constexpr float Falling[30] = { 1, .9f, .8f, .7f, .6f, .6f, .5f, .45f, .4f, .35f, .3f, .3f, .25f, .225f, .2f, .175f, .15f, .15f, .125f, .1125f, .1f, .0875f, .075f, .075f, .0625f, .05625f, .05f, .04375f, .0375f, .0375f };
constexpr int GateAccent[2][12] = { { 0, 1935, 3796, 5658, 7519, 9381, 11242, 13104, 14965, 16901, 18688, 20624 }, { 0, 1935, 3722, 5658, 7519, 9381, 11317, 13104, 15040, 16901, 18763, 20624 } }, AccentLater[11] = { 0, 379, 772, 1137, 1503, 1875, 2261, 2653, 3019, 3398, 3750 };
constexpr float DampPole[10] = { 96, 64, 32, 16, -16, -32, -48, -64, -80, -96 };
// which value each number of the list "Parameter A" moves. The labels are those of effect::fields
struct Moved { int number; const char* label; int first = 1, last = effect::Types; /* the types that have it */ };
constexpr int Hold = 11; // the feedback that keeps the sound of a delay for ever, and lets nothing new in
constexpr Moved Moves[] = { { 1, "Accent delay" }, { 2, "Accent level" }, { 3, "Band 1 frequency" }, { 4, "Band 1 level" }, { 5, "Band 2 frequency" }, { 6, "Band 2 level" }, { 7, "Band 3 frequency" }, { 8, "Band 3 level" }, { 10, "Chorus delay" }, { 11, "Chorus source" }, { 12, "LFO depth" }, { 13, "LFO speed" }, { 14, "High damping", 6, 7 }, { 15, "Decay time", 7, 7 }, { 16, "Delay source" }, { 17, "Delay feedback" }, { 18, "Chorus to delay" }, { 19, "Dry to delay" }, { 20, "Delay in" }, { 20, "EQ or dry to delay" }, { 20, "EQ to delay" }, { 21, "Flange to delay" }, { 22, "Delay time" },
    { 23, "Feedback delay" }, { 24, "Tap 1 delay" }, { 25, "Tap 2 delay" }, { 26, "Tap 3 delay" }, { 27, "Tap 4 delay" }, { 28, "Dry level", 6, 7 }, { 29, "Early delay" }, { 30, "Early diffusion" }, { 31, "Early level" }, { 32, "Envelopment" }, { 33, "Flange delay" }, { 34, "Flange source" }, { 35, "Flange feedback" }, { 36, "LFO depth" }, { 37, "LFO speed" }, { 38, "Decay time", 8 }, { 39, "Envelope" }, { 40, "16 kHz" }, { 41, "63 Hz" }, { 42, "1 kHz" }, { 43, "125 Hz" }, { 44, "2 kHz" }, { 45, "250 Hz" }, { 46, "4 kHz" }, { 47, "500 Hz" }, { 48, "8 kHz" }, { 49, "Low-pass frequency" }, { 50, "Accent left" }, { 51, "Accent right" }, { 52, "Chorus left", 14 }, { 52, "Left level", 2, 2 }, { 53, "Chorus level" }, { 54, "Chorus right" }, { 54, "Right level", 2, 2 }, { 55, "Delay left" }, { 55, "Left level", 4, 4 }, { 55, "Chorus left", 13, 13 }, { 56, "Delay right" }, { 56, "Right level", 4, 4 }, { 57, "Dry level", 1, 5 }, { 57, "Dry level", 8 }, { 58, "EQ level" }, { 59, "Flange left" }, { 59, "Left level", 3, 3 }, { 60, "Flange level" }, { 61, "Flange right" }, { 61, "Right level", 3, 3 },
    { 62, "Right level", 8, 8 }, { 62, "Reverb right", 18, 18 }, { 63, "Reverb left", 14, 17 }, { 63, "Reverb left", 20 }, { 64, "Reverb right", 14, 17 }, { 64, "Reverb right", 20 }, { 65, "Left level", 9, 9 }, { 65, "Reverb left", 19, 19 }, { 66, "Right level", 9, 9 }, { 66, "Reverb right", 19, 19 }, { 67, "Tap 1 left" }, { 68, "Tap 1 right" }, { 69, "Tap 2 left" }, { 70, "Tap 2 level" }, { 71, "Tap 2 right" }, { 72, "Tap 3 left" }, { 73, "Tap 3 level" }, { 74, "Tap 3 right" }, { 75, "Tap 4 left" }, { 76, "Tap 4 right" }, { 77, "Decay time", 6, 6 }, { 78, "Room volume" }, { 79, "Listening position" },
    { 80, "Pre-delay" }, { 80, "Reverb pre-delay" }, { 82, "Reverb time" }, { 83, "High damping", 8 }, { 84, "Chorus to reverb" }, { 85, "Delay to reverb" }, { 86, "Dry to reverb" }, { 87, "Flange to reverb" }, { 88, "Reverb level" }, { 89, "Reverse time" }, { 90, "Room size" }, { 91, "Later delay" }, { 92, "Later level" }, { 93, "Later diffusion" }, { 94, "Left level", 8, 8 }, { 94, "Reverb left", 18, 18 } };
}

EffectValues effectValues(const Plain& o) { EffectValues e; if (!effect::whyNotEditable(o).empty()) return e; e.type = effect::type(o); for (auto& f : effect::fields(e.type)) e.v[size_t(f.index)] = std::clamp(effect::get(o, f), 0, effect::maximum(f)); return e; }
bool moveValue(EffectValues& e, int number, int x) {
    if (e.type < 1 || e.type > effect::Types) return false;
    auto& fields = effect::fields(e.type); auto find = [&](const char* label) { for (auto& f : fields) if (f.label == label) return &f; return static_cast<const effect::Field*>(nullptr); };
    if (number == 58 && (e.type == 18 || e.type == 19)) { for (auto* label : { "EQ left", "EQ right" }) e.v[size_t(find(label)->index)] = std::clamp(x, 0, 127) * 11 >> 7; return true; }
    if (number == 81) { auto* f = find("Delay feedback"); if (!f) return false; if (x >= 64) e.v[size_t(f->index)] = Hold; return true; }
    for (auto& m : Moves) if (m.number == number && e.type >= m.first && e.type <= m.last) if (auto* f = find(m.label)) {
        // the 128 positions of the source are divided by the number of values. The feedback of a delay has one more: it holds the sound. The delay of a flange is up to 10 ms, but 60 ms in one type
        int most = number == 17 ? Hold : number == 33 ? (e.type == 21 ? 60 : 10) : effect::maximum(*f); e.v[size_t(f->index)] = std::clamp(x, 0, 127) * (most + 1) >> 7; return true;
    }
    return false;
}

EffectUnit::EffectUnit() {
    for (auto* l : { &in_, &eqLine_, &modOutLine_ }) l->size(16);
    modLine_.size(4096); delayLine_.size(65536); tailIn_.size(4096); later_.size(8192); accent_.size(32768); for (auto& c : cloudLine_) c.size(32768);
    for (auto* s : { &modSpread_, &delaySpread_, &tailSpread_, &accentSpread_ }) for (auto& a : *s) a.line.size(256);
    for (auto& a : early_) a.line.size(512);
    for (auto& a : diffuse_) a.line.size(1024);
    for (auto& s : cloud_) for (auto& a : s) a.line.size(512);
    for (auto& c : combs_) c.line.size(8192);
}
int EffectUnit::get(const char* label, int otherwise) const { for (auto& f : *fields_) if (f.label == label) return v_.v[size_t(f.index)]; return otherwise; }
float EffectUnit::level(const char* label) const { return at(Mixer, get(label)); }
void EffectUnit::start(const EffectValues& v) {
    for (auto* l : { &in_, &eqLine_, &modOutLine_, &modLine_, &delayLine_, &tailIn_, &later_, &accent_, &cloudLine_[0], &cloudLine_[1] }) l->clear();
    for (auto* s : { &modSpread_, &delaySpread_, &tailSpread_, &accentSpread_ }) for (auto& a : *s) a.line.clear();
    for (auto& a : early_) a.line.clear();
    for (auto& a : diffuse_) a.line.clear();
    for (auto& s : cloud_) for (auto& a : s) a.line.clear();
    for (auto& c : combs_) { c.line.clear(); c.last = c.out = 0; }
    for (auto& b : eq_) b.clear();
    modFilter_.clear(); dc_ = last_ = 0; set(v); lfo_ = lfoFrame_ = 0; lfoUp_ = true; modFromAt_ = modTo_ = modDelay_;
}
void EffectUnit::change(const EffectValues& v) { if (!(v == v_)) set(v); }

namespace {
/** one pole, with a zero at half of the sample rate */
void lowPass(float& b0, float& b1, float& a1, int v) { double t = std::tan(Pi * LowPass[std::clamp(v, 0, 22)] * 8 / 9 / EffectUnit::Rate); b0 = b1 = float(t / (1 + t)); a1 = float((t - 1) / (1 + t)); }
float decay(double length, double seconds) { return float(std::min(127 / 128., std::round(512 * std::pow(10, -3 * length / (EffectUnit::Rate * seconds))) / 512)); }
}
void EffectUnit::set(const EffectValues& v) {
    v_ = v; int t = v.type; fields_ = &effect::fields(std::max(1, t)); auto is = [t](std::initializer_list<int> l) { return std::find(l.begin(), l.end(), t) != l.end(); };
    // ---- dry and equalizer
    bool bands = is({ 10, 12, 13, 20, 21 }), low = is({ 5, 8, 9, 18, 19, 26, 27 }), coarse = is({ 8, 9, 18, 19 }); dryAt_ = is({ 12, 13, 20 }) ? 1 : 2; dry_ = { 0, 0 }; eqOut_ = { 0, 0 }; bands_ = 0; direct_ = 0;
    if (t == 1) dry_ = { 1, 1 }; else if (t && !low) { float d = is({ 6, 7 }) ? DryReverb[std::clamp(get("Dry level"), 0, 10)] : level("Dry level"); dry_ = { d, d }; }
    if (bands) {
        static const char* const names[3][2] = { { "Band 1 frequency", "Band 1 level" }, { "Band 2 frequency", "Band 2 level" }, { "Band 3 frequency", "Band 3 level" } };
        for (int i = 0; i < 3; ++i) {
            int k = get(names[i][0]); double f = i == 0 ? Band1[k] : i == 1 ? Band2[k] : Band3[k], w = 2 * Pi * f * 1000 * 8 / 9 / Rate, al = std::sin(w) / (i == 0 ? 1 : i == 1 ? 2 : 6), g = BandGain[i][get(names[i][1])], a1 = -2 * std::cos(w) / (1 + al), a2 = (1 - al) / (1 + al);
            auto& q = eq_[size_t(i)]; q.a1 = float(a1); q.a2 = float(a2); q.b0 = float(g * (1 - a2) / 2); q.b1 = 0; q.b2 = -q.b0;
        }
        bands_ = 3; direct_ = 1; float e = level("EQ level") / 4; eqOut_ = { e, e };
    }
    if (low) {
        auto& q = eq_[0]; q.b2 = q.a2 = 0; int k = std::clamp(get("Low-pass frequency", 22), 0, 22); if (coarse) { q.b0 = q.b1 = CoarseB[k] / 512; q.a1 = CoarseA[k] / 512; } else lowPass(q.b0, q.b1, q.a1, k);
        bands_ = 1; float e = level(is({ 5, 8, 9 }) ? "Dry level" : "EQ level"); eqOut_ = is({ 18, 19 }) ? levels("EQ left", "EQ right") : Pair{ e, e };
    }
    if (t == 11) {
        static const char* const names[9] = { "63 Hz", "125 Hz", "250 Hz", "500 Hz", "1 kHz", "2 kHz", "4 kHz", "8 kHz", "16 kHz" };
        for (size_t i = 0; i < 9; ++i) { auto& q = eq_[i]; float b = float(GraphicB[i] / 512 * (GraphicGain[get(names[i])] - 1 / 22.)); q.b0 = b; q.b1 = 0; q.b2 = -b; q.a1 = float(GraphicA1[i] / 1024); q.a2 = float(GraphicA2[i] / 1024); }
        bands_ = 9; direct_ = .5f; eqOut_ = { 1, 1 };
    }
    eqAt_ = t == 11 ? 2 : 4;
    // ---- chorus and flange
    bool chorus = is({ 2, 13, 14, 16, 20, 22, 24, 26 }), flange = is({ 3, 21, 23, 25, 27 }), taps4 = is({ 26, 27 }); mod_ = chorus || flange;
    if (mod_) {
        const char* f = chorus ? "Chorus" : "Flange"; auto name = [f, this](const char* rest) { char s[32]; std::snprintf(s, sizeof s, "%s%s", f, rest); return level(s); };
        bool late = bands || taps4; modFrom_ = !late ? 1 : get(chorus ? "Chorus source" : "Flange source") && bands ? 2 : bands ? 1 : 0; modGain_ = late ? modFrom_ == 2 ? .25f * .49243f : .49243f : 1;
        modFilter_ = { .0429581f, .0859162f, .0429581f, -1.3203125f, .5f }; modAtR_ = taps4 ? 12 : bands ? 8 : 10; modAtL_ = modAtR_ + (bands ? 1 : 2); modToDelayAt_ = taps4 ? 10 : bands ? 6 : 10;
        modDelay_ = Ms * get(chorus ? "Chorus delay" : "Flange delay"); if (flange && t != 21 && modDelay_ > 10 * Ms) modDelay_ = 0; modFeedback_ = flange ? at(BackFlange[bands ? 1 : taps4 ? 2 : 0], get("Flange feedback")) * .984615f : 0;
        modOut_ = is({ 2, 3 }) ? levels("Left level", "Right level") : taps4 ? Pair{ name(" level"), name(" level") } : Pair{ name(" left"), name(" right") };
        lfoStep_ = get("LFO speed"); lfoRange_ = 64 * (get("LFO depth") + 1);
        modSpread_[0].set(Spread, 179); modSpread_[1].set(-Spread, 163); if (bands) { modSpread_[0].d = 161; modSpread_[1].d = 176; } if (taps4) { modSpread_[0].d = 163; modSpread_[1].d = 179; }
        modToDelay_ = name(" to delay"); modToTail_ = name(" to reverb");
    } else modToDelay_ = modToTail_ = 0;
    // ---- delay
    bool plain = is({ 4, 15, 17, 22, 23, 24, 25 }), eqDelay = is({ 12, 20, 21 }); taps_ = plain || eqDelay ? 1 : is({ 5, 26, 27 }) ? 4 : 0; delayToTail_ = 0;
    if (taps_ == 1) {
        int d = delayTime(get("Delay time")); delayFrom_ = plain || !get("Delay source") ? 1 : 2; /* 0 is the input and 1 the equalizer, although the K2000 shows them as EQ and Dry */ toDelay_ = is({ 4, 15, 17 }) ? 1 : level(t == 12 ? "Delay in" : plain ? "Dry to delay" : "EQ or dry to delay"); if (delayFrom_ == 2) toDelay_ /= 4;
        tapAt_[0] = d + 4; backAt_ = d + 2; rightBefore_ = eqDelay ? 1 : 0; tapOut_[0] = t == 4 ? levels("Left level", "Right level") : levels("Delay left", "Delay right"); delayFeedback_ = at(plain ? Back : BackEq, get("Delay feedback")); delayToTail_ = level("Delay to reverb");
        delaySpread_[0].set(Spread, eqDelay ? 161 : 179); delaySpread_[1].set(-Spread, eqDelay ? 176 : 163);
    }
    if (taps_ == 4) {
        static const char* const at[4] = { "Tap 1 delay", "Tap 2 delay", "Tap 3 delay", "Tap 4 delay" }; static const char* const left[4] = { "Tap 1 left", "Tap 2 left", "Tap 3 left", "Tap 4 left" }; static const char* const right[4] = { "Tap 1 right", "Tap 2 right", "Tap 3 right", "Tap 4 right" };
        delayFrom_ = 0; toDelay_ = t == 5 ? 1 : level("EQ to delay"); rightBefore_ = 0; delayFeedback_ = kv::synth::at(BackTaps, get("Delay feedback")); backAt_ = delayTime(get("Feedback delay")) + 2;
        for (size_t i = 0; i < 4; ++i) { tapAt_[i] = delayTime(get(at[i])) + 6; tapOut_[i] = levels(left[i], right[i]); if (t != 5 && (i == 1 || i == 2)) { float x = level(i == 1 ? "Tap 2 level" : "Tap 3 level"); tapOut_[i] = { x, x }; } }
        delaySpread_[0].set(Spread, 163); delaySpread_[1].set(-Spread, 179);
    }
    if (taps_ && get("Delay feedback") == Hold) { delayFeedback_ = 1; toDelay_ = modToDelay_ = 0; }
    // ---- reverbs
    bool room = is({ 14, 15, 22, 23 }), hall = is({ 16, 17, 24, 25 }); tail_ = room || hall ? Tail::Room : is({ 6, 7 }) ? Tail::Ultimate : is({ 8, 9, 18, 19 }) ? Tail::Taps : Tail::None;
    tailSpread_[0].set(Spread, 179); tailSpread_[1].set(-Spread, 163);
    if (tail_ == Tail::Room) {
        dryToTail_ = level("Dry to reverb"); tailOut_ = levels("Reverb left", "Reverb right"); tailOut_.l /= 2; tailOut_.r /= 2; preDelay_ = Ms * get("Reverb pre-delay"); combCount_ = 5;
        double seconds = 9 / 8. * (room ? (get("Reverb time") + 1) / 10. : HallTime[get("Reverb time")]);
        for (size_t i = 0; i < 5; ++i) { diffuse_[i].set(-Spread, room ? RoomSpread[i] : HallSpread[i]); auto& c = combs_[i]; c.d = room ? RoomComb[i] : HallComb[i]; c.b = std::max(.0625f, decay(c.d, seconds)) / 2; c.a = 0; for (size_t s : { 0, 1 }) combAt_[s][i] = TailAt[s][i]; }
        int h = get("High damping"); front_[0] = h == 2 ? .25f : h == 1 ? .5f : 1; front_[1] = h ? .5f : 0; front_[2] = h == 2 ? .25f : 0;
    }
    if (tail_ == Tail::Ultimate) {
        Room r{ get("Envelopment"), get("Early delay"), get("Early diffusion"), get("Later delay"), get("Later diffusion"), get("Room volume") }; double seconds = UltimateTime[get("Decay time")]; float early = at(EarlyLevel, get("Early level")), later = at(LaterLevel, get("Later level"));
        if (t == 7) { int s = std::min(get("Room size"), 4), place = get("Listening position"), l = get("Reverb level"); int time = std::min(get("Decay time"), 23); r = Rooms[s]; r.laterSpread = RoomSpreads[s][time] - '0'; early = at(EarlyLevel, place == 0 ? Near[l] : place == 1 ? Middle[l] : Far[l]); later = at(LaterLevel, place == 0 ? Far[l] : place == 1 ? Middle[l] : Near[l]); }
        earlyOut_ = { early, early }; tailOut_ = { later, later }; earlyAt_ = Ms * r.earlyMs; laterAt_ = Ms * r.laterMs; earlyTaps_ = &EarlyAt[r.width]; combCount_ = 7; float a = DampPole[get("High damping")] / 128;
        for (size_t i = 0; i < 3; ++i) early_[i].set(-Spread, EarlySpread[r.earlySpread][i]);
        for (size_t i = 0; i < 5; ++i) diffuse_[i].set(-Spread, LaterSpread[r.laterSpread][i]);
        for (size_t i = 0; i < 7; ++i) { auto& c = combs_[i]; c.d = RoomLength[r.volume][i]; c.b = decay(RoomLength[9][i], seconds) * (1 + a) / 2; c.a = a; for (size_t s : { 0, 1 }) combAt_[s][i] = LaterAt[r.width][s][i]; }
    }
    if (tail_ == Tail::Taps) {
        bool gated = is({ 8, 18 }), own = is({ 8, 9 }); int k = get(gated ? "Decay time" : "Reverse time"); size_t g = k < 2 ? 0 : k < 5 ? 1 : k < 8 ? 2 : 3; int shape = gated ? get("Envelope") : 2;
        for (size_t s : { 0, 1 }) for (size_t i = 0; i < 9; ++i) { int d = (gated ? GatedCloud : ReverseCloud)[g][s][i]; cloud_[s][i].set(d < 0 ? -Spread : Spread, std::abs(d)); }
        cloudAt_ = (gated ? GatedAt : ReverseAt)[k]; for (size_t i = 0; i < 30; ++i) cloudLevel_[i] = shape == 0 ? .25f : .625f * Falling[shape == 1 ? i : 29 - i];
        preDelay_ = Ms * get("Pre-delay"); accentAt_ = 4 + preDelay_ + GateAccent[gated ? 0 : 1][k] + AccentLater[get("Accent delay")]; tailOut_ = own ? levels("Left level", "Right level") : levels("Reverb left", "Reverb right"); accentOut_ = own ? levels("Accent level", "Accent level") : levels("Accent left", "Accent right"); accentSpread_[0].set(Spread, 167); accentSpread_[1].set(-Spread, 157);
    }
}

void EffectUnit::combs(float x, float& l, float& r) {
    for (auto& p : diffuse_) x = p.run(x);
    l = r = 0;
    for (size_t i = 0; i < size_t(combCount_); ++i) {
        auto& c = combs_[i]; float w = c.line.at(c.d - 1); c.out = c.b * (w + c.last) - c.a * c.out; c.last = w; c.line.write(x + c.out);
        int p = combAt_[0][i], q = combAt_[1][i]; float a = c.line.at(std::abs(p)), b = c.line.at(std::abs(q)); l += p < 0 ? -a : a; r += q < 0 ? -b : b;
    }
}
void EffectUnit::run(float input, float out[2]) {
    auto limit = [](float v) { return std::clamp(v, -2.f, 2.f); }; // the largest number of the unit
    auto limitLoop = [](float v) { return std::clamp(v, -1.88f, 1.88f); }; // in the loop of a delay it is between 1.7 and 2, and depends on the feedback
    // no constant part
    input = std::clamp(input, -1.f, 1.f); double y = input - last_ + dc_ * (511 / 512.); last_ = input; dc_ = std::abs(y) < 1e-15 ? 0 : y; float x = float(y) + 1e-15f; /* so small that nobody hears it, but the sums never get so near to 0 that the processor becomes slow */ in_.write(x);
    float l = dry_.l * in_.at(dryAt_), r = dry_.r * in_.at(dryAt_), e = x;
    if (bands_) { e = direct_ * x; for (int i = 0; i < bands_; ++i) e += eq_[size_t(i)].run(x); eqLine_.write(e); l += eqOut_.l * eqLine_.at(eqAt_); r += eqOut_.r * eqLine_.at(eqAt_); }
    float modLate = 0, modTail = 0;
    if (mod_) {
        // the delay goes on in whole samples: every 70 samples a new one, and the sound crosses over to it in 63
        if (++lfoFrame_ >= 70) { lfoFrame_ = 0; lfo_ += lfoUp_ ? lfoStep_ : -lfoStep_; if (lfo_ >= lfoRange_ + 16) { lfoUp_ = false; lfo_ = lfoRange_; } if (lfo_ < 0) { lfoUp_ = true; lfo_ = 0; } modFromAt_ = modTo_; modTo_ = modDelay_ + lfo_ / 16; }
        float f = std::min(lfoFrame_, 63) / 63.f, late = modLine_.at(modFromAt_ + 5) * (1 - f) + modLine_.at(modTo_ + 5) * f, m = modFilter_.run(late); modOutLine_.write(m); // 6 samples and the delay after the input
        modLine_.write(modGain_ * (modFrom_ == 1 ? x : modFrom_ == 2 ? eqLine_.at(2) : e) + modFeedback_ * m);
        l += modSpread_[0].run(modOutLine_.at(modAtL_ - 6)) * modOut_.l; r += modSpread_[1].run(modOutLine_.at(modAtR_ - 6)) * modOut_.r; modLate = modOutLine_.at(modToDelayAt_ - 6); modTail = modOutLine_.at(4);
    }
    float delayTail = 0;
    if (taps_) {
        delayLine_.write(limitLoop(toDelay_ * (delayFrom_ == 1 ? x : delayFrom_ == 2 ? eqLine_.at(3) : e) + modToDelay_ * modLate + delayFeedback_ * delayLine_.at(backAt_ - 1))); float a = 0, b = 0;
        for (size_t i = 0; i < size_t(taps_); ++i) { float s = delayLine_.at(tapAt_[i]); a += s * tapOut_[i].l; b += (rightBefore_ ? delayLine_.at(tapAt_[i] - 1) : s) * tapOut_[i].r; }
        l += delaySpread_[0].run(a); r += delaySpread_[1].run(b); delayTail = delayLine_.at(tapAt_[0] - 2);
    }
    if (tail_ == Tail::Room) {
        tailIn_.write(limit(dryToTail_ * x + modToTail_ * modTail + delayToTail_ * delayTail)); float s = front_[0] * tailIn_.at(preDelay_) + front_[1] * tailIn_.at(preDelay_ + 1) + front_[2] * tailIn_.at(preDelay_ + 2);
        float a, b; combs(s, a, b); l += tailSpread_[0].run(a * tailOut_.l); r += tailSpread_[1].run(b * tailOut_.r);
    } else if (tail_ == Tail::Ultimate) {
        float s = x; for (auto& p : early_) s = p.run(s); later_.write(s); float a = 0, b = 0;
        for (int q : (*earlyTaps_)[0]) { float w = later_.at(earlyAt_ + std::abs(q)); a += q < 0 ? -w : w; } for (int q : (*earlyTaps_)[1]) { float w = later_.at(earlyAt_ + std::abs(q)); b += q < 0 ? -w : w; }
        l += a * earlyOut_.l; r += b * earlyOut_.r; combs(later_.at(laterAt_), a, b); l += a * tailOut_.l; r += b * tailOut_.r;
    } else if (tail_ == Tail::Taps) {
        accent_.write(e); float w = accent_.at(accentAt_); l += accentSpread_[0].run(w * accentOut_.l); r += accentSpread_[1].run(w * accentOut_.r);
        for (size_t s : { 0, 1 }) { float c = accent_.at(preDelay_), sum = 0; for (auto& p : cloud_[s]) c = p.run(c); auto& line = cloudLine_[s]; line.write(c); int first = s ? 0 : 11; for (size_t i = 0; i < 30; ++i) sum += cloudLevel_[i] * line.at(first + cloudAt_[i]); if (s) r += sum * tailOut_.r; else l += sum * tailOut_.l; }
    }
    out[0] = limit(l) / 2; out[1] = limit(r) / 2;
}
}
