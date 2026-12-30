// The stereo voices of the sample chip, the switch between the original system and the new engine, and the ROM files that each of them needs. No ROM files are used.
#include <cstdlib>
#include "calvin/calvin.h"
#include "chip_filter.h"
#include "objects.h"
#include "player/chip_log.h"
#include "player/host.h"
#include "test.h"
using namespace kv; using namespace objects; namespace fs = std::filesystem; using St = player::Host::State;
int main() {
    auto dir = fs::temp_directory_path() / "k2vast_engines_test"; fs::remove_all(dir); fs::create_directories(dir / "none");
    player::RomSet none; ok("the original system needs its ROMs", none.missing(player::EngineKind::Original).size() == 14); ok("the new engine starts without files", none.missing(player::EngineKind::New).empty()); ok("a file that is no ROM", !none.add(Bytes(1024, 1)) && none.files().empty());
    bool threw = false; try { player::setupObjects(none); } catch (const Error&) { threw = true; } ok("no factory sounds without a setup ROM", threw);
    ::unsetenv("K2VAST_ENGINE"); ok("the original system is the standard", player::engineKind() == player::EngineKind::Original); ::setenv("K2VAST_ENGINE", "x", 1); ok("also with another word", player::engineKind() == player::EngineKind::Original);
    { ::unsetenv("K2VAST_ENGINE"); player::Host h(dir / "cache"); h.setRoms(dir / "none"); h.wait(5000); auto s = h.status(); ok("the original system asks for its files", s.state == St::NoRoms && s.text.find("Sound ROM 1") != std::string::npos); }
    ::setenv("K2VAST_ENGINE", "new", 1); ok("the switch", player::engineKind() == player::EngineKind::New);
    { player::Host h(dir / "cache"); h.setRoms(dir / "none"); h.wait(5000); same("the new engine starts", h.status().text, "Ready"); auto b = bank({ sine(200, 440), keys(200, 200), program(200, 200) }); h.play(b.at(makeHash(200, Program_)), b); h.wait(5000);
      auto s = h.status(); ok("it takes a program", s.state == St::Ready && s.problems.empty(), s.text); uint8_t on[] = { 0x90, 60, 100 }; h.midi(on, 3); float x[4800], y[4800]; float* out[10] = { x, y }; h.render(out, 4800); ok("and plays it", std::any_of(x, x + 4800, [](float v) { return std::abs(v) > .001f; })); player::Screen sc; ok("it has no display", !h.screen(sc)); }
    { // The K2000 starts both voices of a stereo layer with one write to its sample chip: bit 5 stands for the next voice
      std::vector<int16_t> ram(4000, 8000); k2::Calvin chip({}, ram.data(), ram.size()); int32_t v[k2::Calvin::kVoices];
      for (uint32_t n : { 0u, 1u }) { uint32_t at = n * 32; chip.write(at, 0x200); chip.write(at + 4, 0x200); chip.write(at + 6, 3999); chip.write(at + 8, 0x200); chip.write(at + 0x12, 0x8000); }
      chip.write(0x36, 0); chip.write(0x16, 0x21); chip.sample(v); ok("both sides of a stereo layer", v[0] > 0 && v[1] == v[0] && v[2] == 0); chip.write(0x36, 0); chip.sample(v); ok("each side stops by itself", v[0] > 0 && v[1] == 0);
      chip.write(0x16, 0); chip.write(0x16, 0x01); chip.sample(v); ok("a mono layer starts one voice", v[0] > 0 && v[1] == 0); }
    { // a portamento reaches another sample: the voice goes on in it at once, with its rate, and the other voices stay as they are
      std::vector<int16_t> ram(4000, 8000); std::fill(ram.begin() + 2000, ram.end(), int16_t(-4000)); k2::Calvin chip({}, ram.data(), ram.size()); int32_t v[k2::Calvin::kVoices], w = 0; auto run = [&](int n) { for (int i = 0; i < n; ++i) chip.sample(v); };
      auto place = [&](uint32_t at, uint16_t loop, uint16_t end, uint16_t start) { chip.write(at + 8, 0x200); chip.write(at + 10, loop); chip.write(at + 4, 0x200); chip.write(at + 6, end); chip.write(at, 0x200); chip.write(at + 2, start); };
      for (uint32_t at : { 0u, 32u }) { place(at, 100, 1900, 0); chip.write(at + 0x12, 0x8000); chip.write(at + 0x16, 1); } run(200); w = v[0]; ok("the first sample", w > 0 && v[1] == w);
      place(0, 2100, 3900, 2100); chip.write(0x12, 0x4000); run(40); ok("the second sample", v[0] < 0 && std::abs(v[0] + w / 2) < w / 100 && v[1] == w); run(5000); ok("it stays in its loop", v[0] < 0 && v[1] == w); }
    chip_filter::check([](const std::vector<int16_t>& w) {
        k2::Calvin chip({}, w.data(), w.size()); int32_t v[k2::Calvin::kVoices]; std::vector<double> x;
        chip.write(0, 0x200); chip.write(4, 0x200); chip.write(6, uint16_t(w.size() - 1)); chip.write(8, 0x200); chip.write(0x12, chip_filter::Rate); chip.write(0x16, 1);
        for (int i = 0; i < 20000; ++i) { chip.sample(v); x.push_back(v[0]); } return x; });
    printf("%d failures\n", failures); return failures != 0;
}
