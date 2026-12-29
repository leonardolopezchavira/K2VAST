// The DSP functions of the K2000's Sample Editor (manual, chapter 15), written new. They always make a new sample.
#pragma once
#include "sample_edit.h"

namespace kv::sample {
enum class Dsp { Normalize, Truncate, VolumeAdjust, Clear, Delete, Reverse, Invert, InsertZero, Mix, Insert, VolumeRamp, Crescendo, Resample, TimeWarp, PitchShift, MixBeat, Replicate, MixEcho, BeatVolume, CrossfadeLoop };
constexpr int DspCount = 20;
enum class Unit { Seconds /* in ms */, Decibel, Curve, Hertz, Tempo, Number, Cents };
struct DspParam { const char* id; const char* label; Unit unit; int min, max, start; };
struct DspInfo { const char* name; const char* hint; std::vector<DspParam> params; bool second = false, range = true; };
const DspInfo& dspInfo(Dsp);
const char* curveName(int); // 0 to 4
/** the sound that a function mixes or inserts. first to last are the frames of it that are used */
struct Second { std::vector<std::vector<float>> channels; double rate = 44100; int first = 0, last = -1; int step = 0; };
Second soundOf(const Sample&, int sound);
/** from and to: the first and the last frame, counted as in View. Values that are not given have their start value. Throws an Error with the reason if it cannot be done */
Ptr process(const Ptr&, int sound, Dsp, int from, int to, const std::map<std::string, int>& values = {}, const Second* = nullptr);
}
