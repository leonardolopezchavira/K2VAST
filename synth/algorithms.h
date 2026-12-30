// The 31 algorithms: which signal each of the four DSP stages gets, and what the functions of a program do in them.
#pragma once
#include "dsp.h"

namespace kv::synth {
/** functions: by the block where each begins, 1 to 4; 0 where none begins. false: a function that is not known */
bool makeChain(int algorithm, const std::array<int, 5>& functions, DspChain& to);
}
