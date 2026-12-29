// The switch between the original system and the new engine, and the ROM files that each of them needs. No ROM files are used.
#include <cstdlib>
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
      auto s = h.status(); ok("it says that it does not play yet", s.state == St::Failed && s.problems.size() == 1); float x[64]; std::fill(x, x + 64, 1.f); float* out[10] = { x }; h.render(out, 64); ok("and gives silence", std::all_of(x, x + 64, [](float v) { return v == 0; })); player::Screen sc; ok("it has no display", !h.screen(sc)); }
    printf("%d failures\n", failures); return failures != 0;
}
