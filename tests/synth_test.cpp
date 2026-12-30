// The new engine (synth/) with sounds that this test makes. No ROM files are used.
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <new>
#include "bands.h"
#include "chip_filter.h"
#include "objects.h"
#include "effect_cases.h"
#include "synth/control.h"
#include "synth/dsp.h"
#include "synth/sample_player.h"
#include "synth/synth.h"
#include "synth_scenes.h"
#include "test.h"
using namespace kv;
// the audio thread must not ask for memory
static thread_local bool watched = false; static std::atomic<int> asked{ 0 };
void* operator new(size_t n) { if (watched) ++asked; if (auto* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { if (watched) ++asked; std::free(p); }
void operator delete(void* p, size_t) noexcept { if (watched) ++asked; std::free(p); }
namespace {
struct Player {
    std::unique_ptr<player::SoundEngine> e = synth::makeSynth(); double rate; std::vector<float> left, right;
    explicit Player(double r = 48000) : rate(r) { e->prepare(r); e->setVolume(1, 1); }
    void midi(int a, int b, int c) { uint8_t m[] = { uint8_t(a), uint8_t(b), uint8_t(c) }; watched = true; e->midi(m, 3); watched = false; }
    void run(double seconds, int block = 64) { size_t n = size_t(seconds * rate), at = 0; left.assign(n, 0); right.assign(n, 0); for (; at < n; at += size_t(block)) { float* o[10] = { &left[at], &right[at] }; int k = int(std::min(n - at, size_t(block))); watched = true; e->render(o, k); watched = false; } }
    void load(const prog::Ptr& p, Objects b) { b[p->hash] = p; auto r = e->load(p, b); ok("it loads", r.ok && r.problems.empty(), r.problems.empty() ? "" : r.problems[0]); }
};
double level(const std::vector<float>& v) { double e = 0; for (float x : v) e += double(x) * x; return std::sqrt(e / double(v.size())); }
/** the strength of one frequency */
double at(const std::vector<float>& v, double hz, double rate) { double a = 0, b = 0; for (size_t i = 0; i < v.size(); ++i) { double w = .5 - .5 * std::cos(2 * M_PI * double(i) / double(v.size())), t = 2 * M_PI * hz * double(i) / rate; a += w * v[i] * std::cos(t); b += w * v[i] * std::sin(t); } return 4 * std::hypot(a, b) / double(v.size()); }
double jump(const std::vector<float>& v) { double m = 0; for (size_t i = 1; i < v.size(); ++i) m = std::max(m, double(std::abs(v[i] - v[i - 1]))); return m; }
}
int main() {
    { // the numbers for the sound chips, as the original system writes them
      std::ifstream file(std::string(K2VAST_TEST_DATA) + "/synth_voices.txt"); cases::Result r; int count = 0; auto rom = synth::sampleRom({});
      for (std::string line; std::getline(file, line); ++count) { std::istringstream in(line); auto original = cases::voices(in); auto c = cases::random(count); std::vector<std::string> problems; auto patch = synth::makePatch(*c.program, c.bank, {}, rom, problems); if (!patch) { r.wrong.push_back("no sound"); continue; } cases::compare(*patch, c, original, r); }
      for (auto& w : r.wrong) printf("  %s\n", w.c_str());
      printf("%d programs, %d voices, %d steps; the largest difference is %.3f dB\n", count, r.voices, r.steps, r.worst / 200); same("all programs are there", count, 80); ok("the control values are those of the original", r.wrong.empty()); }

    { // the functions already work before the sample begins: 2PARAM SHAPER makes a constant from silence, so its first value is not 0. After it comes silence at the input, so it stays there
      synth::DspChain chain; chain.stages = { { { synth::Op::First, 0 }, { synth::Op::EvenOdd, 1 }, { synth::Op::Gain, 2 }, { synth::Op::Gain, 3 } } };
      int32_t one = synth::levelCode(0) * 4096, even = synth::levelCode(-4000) * 4096; synth::Dsp d; float in[synth::Dsp::Piece] = {}, out[2][synth::Dsp::Piece]; d.start(chain, { even, one, one, one }); d.render(in, out, 8);
      double x = 24 * synth::gainOf(even) * -.25, loud = synth::gainOf(one), value = 4 * x * (1 - std::abs(x)) * loud * loud; ok("a value inside its range", x > -1 && value < -.1, std::to_string(x) + " " + std::to_string(value)); ok("a shaper begins with its value for silence", std::abs(out[0][0] - value) < .002 && std::abs(out[0][7] - value) < .002); }
    { // the keys of a chord begin 2 ms after each other
      using namespace objects; auto p = program(200, 300); Objects b = bank({ sine(400, 440, 1), keys(300, 400) }); std::vector<float> one, two;
      for (bool both : { false, true }) { Player s; s.load(p, b); s.run(.1); s.midi(0x90, 60, 80); if (both) s.midi(0x90, 67, 80); s.run(.03); (both ? two : one) = s.left; }
      size_t first = 0, second = 0; while (first < one.size() && std::abs(one[first]) < 1e-5) ++first; while (second < one.size() && std::abs(two[second] - one[second]) < 1e-5) ++second;
      ok("the notes of a chord begin one after the other", second > first + 80 && second < first + 110, std::to_string(first) + " " + std::to_string(second)); }
    { // the DSP functions: each third of an octave is as loud as in the original, within the range of a few notes, because an oscillator goes on from the last one
      std::ifstream file(std::string(K2VAST_TEST_DATA) + "/synth_functions.txt"); auto list = cases::functions(); size_t count = 0; double most = 0; int wrong = 0;
      for (std::string line; std::getline(file, line); ++count) {
          std::istringstream in(line); size_t i = 0; int louder = 0; in >> i >> louder; if (i >= list.size()) { ++wrong; continue; }
          std::vector<double> low, high, from, to; for (int a = 0, b = 0; in >> a >> b;) { from.push_back(.1 * a); to.push_back(.1 * (a + b)); }
          auto& x = list[i]; Player p; p.e->load(x.program, x.bank); double worst = 99;
          for (int n = 0; n < 24 && worst > .5; ++n) {
              p.midi(0x90, x.key, 100); p.run(x.held); auto b = bands::ofBoth(louder ? p.right : p.left, louder ? p.left : p.right, 0, size_t(x.held * 48000) - 2400); p.midi(0xb0, 120, 0); p.run(.25 + .0373 * (n * 7 % 9)); if (!n) low = high = b;
              worst = b.size() == from.size() ? 0 : 99; for (size_t k = 0; k < std::min(b.size(), from.size()); ++k) { low[k] = std::min(low[k], b[k]); high[k] = std::max(high[k], b[k]); worst = std::max({ worst, low[k] - to[k], from[k] - high[k] }); }
          }
          most = std::max(most, worst); if (worst > .6) { ++wrong; printf("  %s: %.2f dB\n", x.name.c_str(), worst); }
      }
      printf("%zu DSP functions and settings; at most %.2f dB in a third of an octave\n", count, most); ok("the functions are there", count > 150); same("the DSP functions are those of the original", wrong, 0); }

    { // programs with all kinds of sources
      std::ifstream file(std::string(K2VAST_TEST_DATA) + "/synth_controls.txt"); int count = 0, differs = 0; auto rom = synth::sampleRom({});
      for (std::string line; std::getline(file, line); ++count) { std::istringstream in(line); auto original = cases::voices(in); auto c = cases::controlled(count); std::vector<std::string> problems; auto patch = synth::makePatch(*c.program, c.bank, {}, rom, problems); cases::Result r; cases::compare(*patch, c, original, r); differs += !r.wrong.empty(); }
      printf("%d programs with sources; %d of them differ\n", count, differs); same("all of them are there", count, cases::Controlled); ok("the sources are those of the original", differs * 100 <= count * cases::MayDiffer, std::to_string(differs)); }
    { // short pieces: layers, delays, pedals, mono mode, portamento, Globals
      std::ifstream file(std::string(K2VAST_TEST_DATA) + "/synth_scenes.txt"); scenes::Mine mine; size_t count = 0; auto list = scenes::chosen(); int wrong = 0;
      for (std::string line; std::getline(file, line) && count < list.size(); ++count) { std::istringstream in(line); auto original = scenes::tracks(in); if (auto why = scenes::compare(list[count], original, mine.play(list[count])); !why.empty()) { ++wrong; printf("  %s: %s\n", list[count].name.c_str(), why.c_str()); } }
      printf("%zu short pieces\n", count); same("all pieces are there", count, list.size()); same("layers, pedals and mono mode are those of the original", wrong, 0); }

    { // the effects
      std::ifstream file(std::string(K2VAST_TEST_DATA) + "/synth_effects.txt"); auto list = effects::cases(); effects::Score score; size_t count = 0; auto engine = synth::makeSynth(); engine->prepare(48000); engine->setVolume(1, 1);
      for (std::string line; std::getline(file, line) && count < list.size(); ++count) { std::istringstream in(line); std::vector<double> original; for (double x; in >> x;) original.push_back(x / 10); effects::compare(score, list[count], original, effects::perform(*engine, list[count], .4)); }
      printf("%zu effects; at most %.2f dB in a third of an octave, except %d of %d with a chorus or a flange\n", count, score.most, score.movingWrong, score.moving); same("all of them are there", count, list.size()); ok("the effects are those of the original", !score.wrong && score.movingWrong * 10 <= score.moving); }

    auto a440 = objects::sine(200, 440, 2), a880 = objects::sine(201, 880, 2); auto keys = objects::keys(200, 200), other = objects::keys(201, 201); auto bank = objects::bank({ a440, a880, keys, other }); auto one = objects::program(200, 200), two = objects::program(201, 201);
    for (auto* p : { &one, &two }) *p = prog::set(*p, prog::Global, prog::field("effect", "wetDry"), 0);
    for (double rate : { 44100., 48000., 96000. }) { // the same pitch and level at each rate
        Player p(rate); p.load(one, bank); p.midi(0x90, 60, 100); p.run(.1); p.run(.5); double a = at(p.left, 440, rate); ok(("440 Hz at " + std::to_string(int(rate))).c_str(), a > .02 && at(p.left, 466, rate) < a * .01, std::to_string(a)); static double was = a; ok("the level", std::abs(a / was - 1) < .01, std::to_string(a / was));
        double rest = level(p.left), sine = a / std::sqrt(2); ok("a clean sine", std::abs(rest / sine - 1) < .01, std::to_string(rest / sine)); }
    { Player p; p.load(one, bank); ok("silence", (p.run(.05), level(p.left) == 0)); p.midi(0x90, 60, 100); p.midi(0x90, 67, 100); p.run(.3); ok("a chord", at(p.left, 440, 48000) > .01 && at(p.left, 659.26, 48000) > .01);
      p.midi(0x80, 60, 0); p.midi(0x90, 67, 0); p.run(1); p.run(.2); ok("it ends", level(p.left) < 1e-5, std::to_string(level(p.left))); }
    { // a new sound: the old notes go on, and the new ones have the new sound
      Player p; p.load(one, bank); p.midi(0x90, 60, 100); p.run(.3); double before = at(p.left, 440, 48000), step = jump(p.left); p.load(two, bank); p.run(.3); ok("the old note goes on", std::abs(at(p.left, 440, 48000) / before - 1) < .01 && jump(p.left) < step * 1.05);
      p.midi(0x90, 60, 100); p.run(.3); ok("both sounds", at(p.left, 440, 48000) > before * .9 && at(p.left, 880, 48000) > before * .9); p.midi(0x80, 60, 0); p.run(1); p.run(.2); ok("both end", level(p.left) < 1e-5);
      p.midi(0x90, 60, 100); p.run(.3); ok("only the new one", at(p.left, 440, 48000) < before * .01 && at(p.left, 880, 48000) > before * .9); }
    { // many notes, in blocks of each size; the 25th takes the voice of another one
      Player p; p.load(one, bank); for (int k = 0; k < 60; ++k) { p.midi(0x90, 36 + k, 90); p.run(.02, 1 + k * 7); } p.run(.2); ok("many notes", level(p.left) > .01 && std::all_of(p.left.begin(), p.left.end(), [](float x) { return std::isfinite(x) && std::abs(x) < 20; }));
      p.midi(0xb0, 120, 0); p.run(.5); p.run(1); ok("all sound off", level(p.left) < 1e-5); }
    { // a portamento goes from one sample to the next one, in tune
      auto split = keymap::assign(keys, 0, 54, 127, 201, 1); auto glide = one; for (auto* id : { "mono", "porta" }) glide = prog::set(glide, prog::Global, prog::field("common", id), 1); glide = prog::set(glide, prog::Global, prog::field("common", "portaRate"), 90);
      auto loop = [](const ObjectPtr& o) { auto c = std::make_shared<Sample>(*as<Sample>(o)); for (auto& h : c->headers) h.loop = h.start; return c; };
      Player p; p.load(glide, objects::bank({ loop(a440), loop(a880), split })); p.midi(0x90, 60, 100); p.run(1.5); p.run(.3); ok("the low sample", at(p.left, 440, 48000) > .01); p.midi(0x90, 72, 100); p.run(.6); p.run(.3); ok("the high sample", at(p.left, 1760, 48000) > .01 && at(p.left, 880, 48000) < .001, std::to_string(at(p.left, 1760, 48000)));
      p.midi(0x80, 72, 64); p.run(.6); p.run(.3); ok("and back", at(p.left, 440, 48000) > .01 && at(p.left, 220, 48000) < .001, std::to_string(at(p.left, 440, 48000))); }
    { // stereo: each side has its own sound
      std::vector<std::vector<int16_t>> s(2); for (int i = 0; i < 44100; ++i) { s[0].push_back(int16_t(12000 * std::sin(2 * M_PI * 441 * i / 44100))); s[1].push_back(int16_t(12000 * std::sin(2 * M_PI * 882 * i / 44100))); }
      auto x = std::make_shared<Sample>(*as<Sample>(audio::build("Two", s, 44100, {})->withHash(makeHash(202, Sample_)))); Player p; auto r = p.e->load(x, objects::bank({ x })); ok("a stereo sample", r.ok && r.problems.empty()); p.midi(0x90, x->headers[0].rootKey, 100); p.run(.3); double l = at(p.left, 441, 48000), h = at(p.right, 882, 48000); ok("left and right", l > .01 && h > .01 && at(p.left, 882, 48000) < l * .02 && at(p.right, 441, 48000) < h * .02); }
    { // the control part with everything at the same time, also mono mode and delays: no memory for the audio thread
      for (int i = 0; i < 12; ++i) { auto s = i < 6 ? scenes::random(i) : scenes::Scene{}; if (i >= 6) { auto c = cases::controlled(i); s.program = c.program; s.bank = c.bank; s.messages = { { 0, 0x90, c.key, c.velocity }, { 50, 0x90, c.key + 7, 90 }, { 300, 0x80, c.key, 64 }, { 350, 0x80, c.key + 7, 64 } }; }
          Player p; p.load(s.program, s.bank); double top = 0; for (int t = 0; t < s.length; t += 10) { for (auto& m : s.messages) if (m.ms == t) p.midi(m.status, m.key, m.value); watched = true; float b[2][480]; float* o[10] = { b[0], b[1] }; p.e->render(o, 480); watched = false; for (auto& side : b) for (float x : side) top = std::max(top, std::isfinite(x) ? double(std::abs(x)) : 1e9); } ok("a normal level", top < 8, std::to_string(top)); } }
    chip_filter::check([](const std::vector<int16_t>& w) {
        synth::SamplePlayer p; int64_t n = int64_t(w.size()); p.start({ w.data(), n, 0, 0, n - 1, synth::Playback::Normal }, chip_filter::Rate, 1); std::vector<float> x(20000);
        for (size_t i = 0; i < x.size(); i += 40) p.render(&x[i], 40);
        return x; });
    { // the effect while it sounds: the mix, parameter A, and another program
      auto moved = [](int type, int number, int x) { synth::EffectValues e; e.type = type; if (!synth::moveValue(e, number, x)) return -1; return *std::max_element(e.v.begin(), e.v.end()); };
      same("a delay feedback of 100%", moved(4, 17, 117), 10); same("and one that holds the sound", moved(4, 81, 100), 11); same("a flange delay", moved(3, 33, 127), 10); same("a longer one", moved(21, 33, 127), 60); same("not in this type", moved(4, 33, 127), -1);
      same("0% wet", synth::wetVolume(0) * 1000 + synth::dryVolume(0), 127); same("50% wet", synth::wetVolume(50) * 1000 + synth::dryVolume(50), 121121); same("100% wet", synth::wetVolume(100) * 1000 + synth::dryVolume(100), 127000);
      auto list = effects::cases(); Player p; for (auto& x : list) if (x.name.find("parameter") != std::string::npos) {
          auto q = prog::set(prog::set(prog::set(x.program, prog::Global, prog::field("fxmodA", "fxSrc1"), 1), prog::Global, prog::field("effect", "wetSrc"), 1), prog::Global, prog::field("effect", "wetDepth"), -60); auto b = x.bank; b[q->hash] = q; p.e->load(q, b);
          p.midi(0x90, 60, 100); for (int w = 0; w < 6; ++w) { p.midi(0xb0, 1, w * 25); p.run(.03); } p.midi(0x80, 60, 64); }
      ok("a normal level with an effect", std::all_of(p.left.begin(), p.left.end(), [](float x) { return std::abs(x) < 8; }));
      auto echo = effect::setType(effect::newEffect(prog::effectHash(50), "Echo", 4), 4); for (auto& f : effect::fields(4)) echo = effect::set(echo, f, f.label == "Delay feedback" || f.label == "Dry level" ? 0 : f.label == "Delay time" ? *effect::parse(*echo, f, "200") : effect::maximum(f));
      auto delayed = prog::set(prog::set(one, prog::Global, prog::field("effect", "effect"), 50), prog::Global, prog::field("effect", "wetDry"), 100); auto b = bank; b[echo->hash] = echo; Player d; d.load(delayed, b); d.midi(0x90, 60, 100);
      d.run(.2); double early = level(d.left); d.run(.05); double late = level(d.left); ok("an echo after 225 ms", early < late * .01, std::to_string(early / late)); d.load(delayed, b); d.run(.2); ok("the same effect goes on", level(d.left) > late * .5); }
    { // what is not there yet
      Player p; auto q = objects::program(200, 300); auto r = p.e->load(q, objects::bank({ q })); ok("a keymap that is not there", !r.problems.empty()); p.midi(0x90, 60, 100); p.run(.1); ok("gives silence", level(p.left) == 0); }
    same("the audio thread asks for no memory", asked.load(), 0);
    printf("%d failures\n", failures); return failures != 0;
}
