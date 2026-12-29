#include "synth.h"
#include <algorithm>

namespace kv::synth {
namespace {
class Synth : public player::SoundEngine {
public:
    player::LoadResult load(const ObjectPtr&, const Objects&) override { player::LoadResult r; r.ok = false; r.problems.push_back("The new engine does not play yet."); return r; }
    void prepare(double) override {}
    int latency() const override { return 0; }
    bool screen(player::Screen&) override { return false; } // it has no operating system with a display
    void button(int, bool) override {}
    void wheel(int) override {}
    void midi(const uint8_t*, int) override {}
    void render(float* const out[Outputs], int frames) override { for (int c = 0; c < Outputs; ++c) if (out[c]) std::fill(out[c], out[c] + frames, 0.f); }
    void setVolume(float, float) override {}
};
}
std::unique_ptr<player::SoundEngine> makeSynth() { return std::make_unique<Synth>(); }
}
