// Editing, undo, saving, and the thread that loads. The engine here only notes what it gets.
#include <thread>
#include "core/effect_edit.h"
#include "library/session.h"
#include "objects.h"
#include "player/host.h"
#include "test.h"
using namespace kv; using namespace library; using namespace objects; namespace fs = std::filesystem;
struct FakeEngine : player::SoundEngine {
    static inline std::atomic<int> loads{ 0 }, notes{ 0 }; static inline std::string last; static inline std::mutex lock;
    player::LoadResult load(const ObjectPtr& r, const Objects&) override { std::this_thread::sleep_for(std::chrono::milliseconds(20)); std::lock_guard<std::mutex> l(lock); last = r->name; ++loads; return {}; }
    void prepare(double) override {} int latency() const override { return 7; } bool screen(player::Screen&) override { return false; } void button(int, bool) override {} void wheel(int) override {}
    void midi(const uint8_t*, int) override { ++notes; } void setVolume(float, float) override {}
    void render(float* const out[Outputs], int n) override { for (int c = 0; c < Outputs; ++c) if (out[c]) std::fill(out[c], out[c] + n, .25f); }
};
int main() {
    auto dir = fs::temp_directory_path() / "k2vast_session_test"; fs::remove_all(dir); Library lib; lib.open(dir);
    auto put = [&](const char* name, Objects o) { auto b = lib.createBank(name); lib.put(b, o); return b; };
    auto a = put("A", bank({ sine(200, 440), keys(200, 200), program(200, 200), program(201, 200) })), b = put("B", bank({ sine(200, 880), keys(200, 200), program(200, 200) }));
    Session s(lib); int calls = 0, sound = 0; s.changed = [&](bool x) { ++calls; sound += x; };
    int P = makeHash(200, Program_), K = makeHash(200, Keymap_);
    s.open({ a, P }); same("opens with its needs", s.get()->objects.size(), 3); ok("not modified", !s.modified());
    auto& f = prog::field("pitch", "coarse"); auto prg = [&] { return as<Program>(s.root()); };
    for (int i = 1; i <= 5; ++i) s.edit(prog::set(prg(), 0, f, i), "Coarse", "coarse");
    same("edits", prog::get(*prg(), 0, f), 5); ok("modified", s.modified()); s.undo(); same("a drag is one step of undo", prog::get(*prg(), 0, f), 0); ok("back to the saved sound", !s.modified()); s.redo(); same("redo", prog::get(*prg(), 0, f), 5);
    s.setCompare(true); same("compare shows the saved sound", prog::get(*prg(), 0, f), 0); s.edit(prog::set(prg(), 0, f, 9), "x"); s.setCompare(false); same("and nothing can change it", prog::get(*prg(), 0, f), 5);
    ok("enters the keymap", s.enter(K)); same("focus", s.focus()->hash, K); s.edit(s.focus()->withName("Other"), "Name");
    auto others = s.save(); same("tells who else uses the keymap", others.size(), 1); if (!others.empty()) same("its name", others[0], "Test 201"); same("saved", lib.objects(a).at(K)->name, "Other"); ok("not modified after saving", !s.modified());
    s.back(); same("back", s.focus()->hash, P);
    int n = s.bring({ b, K }); same("brings a keymap of another bank with a new number", hashID(n), 201); same("and its sample", s.get()->objects.count(makeHash(201, Sample_)), 1);
    same("the keymap uses the new sample", as<Keymap>(s.get()->at(n))->dependants().at(0), makeHash(201, Sample_));
    s.edit(prog::set(prg(), 0, prog::field("keymap", "keymap"), hashID(n)), "Keymap"); s.save(); same("saved with it", lib.objects(a).size(), 6);
    s.edit(prog::addLayer(prg()), "Layer"); s.setSolo(1); same("solo plays one layer", as<Program>(s.playing().first)->layers(), 1); s.setSolo(1); s.setMute(0); s.setMute(1); ok("mute of all layers", s.playing().first != nullptr);
    s.create(Program_, a); same("a new program has a free number", s.root()->id(), 202); ok("and is not saved yet", s.modified()); s.save(); same("then it is", lib.objects(a).count(makeHash(202, Program_)), 1);
    s.open({ a, makeHash(200, Program_) }); { int h = s.freeHash(Effect_); same("a free effect", hashID(h), 200); s.edit(effect::newEffect(h, "Mine"), "New Effect", "fx"); s.edit(prog::set(as<Program>(s.root()), prog::Global, prog::field("effect", "effect"), h & 255), "New Effect", "fx"); same("the next one", hashID(s.freeHash(Effect_)), 201); s.save(); ok("the effect goes to the bank", lib.objects(a).count(h) == 1); same("the program needs it", lib.withNeeds({ a, makeHash(200, Program_) }).count(h), size_t(1)); }
    for (int t : { int(Setup_), int(Keymap_), int(Effect_) }) { s.create(t, ""); ok("new setup, keymap or effect", s.root() != nullptr); } s.save(); ok("goes to a new bank", lib.bank(s.ref().bank).has_value());
    auto c = s.saveAs(b, "Copy"); same("save as", lib.entry(c)->name, "Copy");

    player::Host host(dir / "cache", [](const fs::path& p, const fs::path&, const std::function<void(const std::string&)>&) -> std::unique_ptr<player::SoundEngine> { if (p == "bad") throw Error("Not in this folder: all"); return std::make_unique<FakeEngine>(); });
    using St = player::Host::State; ok("asks for the ROM folder", host.status().state == St::NoFolder); float x[64]; float* out[10] = { x };
    host.play(s.root(), s.get()->objects); host.setRoms("bad"); host.wait(2000); ok("says what is missing", host.status().state == St::NoRoms && host.status().text == "Not in this folder: all"); host.render(out, 64); same("silence without an engine", x[3], 0);
    host.setRoms("good"); ok("starts", host.wait(3000)); same("and plays what was open", FakeEngine::loads, 1); host.render(out, 64); same("sound", x[3], .25);
    for (int i = 0; i < 50; ++i) host.play(program(200 + i, 1), {});
    ok("many edits", host.wait(3000)); { std::lock_guard<std::mutex> l(FakeEngine::lock); same("the newest one plays", FakeEngine::last, "Test 249"); } ok("and not each one is loaded", FakeEngine::loads < 6);
    fs::remove_all(dir); printf("%d failures\n", failures); return failures != 0;
}
