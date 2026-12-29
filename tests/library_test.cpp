#include "library/library.h"
#include "objects.h"
#include "test.h"
#include <chrono>
using namespace objects; using namespace kv::library;
static void quick(); int main() { quick();
    auto root = fs::temp_directory_path() / ("k2vast-lib-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())), in = root / "in"; fs::create_directories(in / "sub");
    auto file = bank({ sine(200, 440), sine(201, 660), keys(200, 200), keys(201, 201), program(200, 200), program(201, 201), program(202, 5), program(203, 444), setup::newSetup(200, "Split", { 200, 201 }) });
    auto save = [&](const char* n, const Objects& o) { writeFileBytes(in / n, writeFile(o, false)); }; save("one.krz", file); save("sub/two.KRZ", file); writeFileBytes(in / "bad.krz", Bytes(100, 7));
    writeFileBytes(in / "tone.wav", audio::toWav(*as<Sample>(sine(200, 500)))[0].data);
    Library l; l.open(root / "lib"); int n = 0; auto bad = l.importFolder(in, n); same("three files come in", n, 3); ok("and a damaged one is told", bad.size() == 1 && bad[0].find("bad.krz") == 0);
    same("banks", l.banks().size(), 3u); auto b = l.importFile(in / "one.krz"); same("the same file again is the same bank", b, "in/one.krz"); same("the subfolder stays", l.bank("in/sub/two.krz").has_value(), true);
    Query q; q.types = { Program_ }; same("programs", l.find(q).size(), 8u); q.repeats = false; auto f = l.find(q); same("without repeats", f.size(), 4u); same("copies", f[0].copies, 2);
    ok("what they need", f[0].entry.need == Need::Samples && f[2].entry.need == Need::BuiltIn && f[3].entry.need == Need::Incomplete); same("sample bytes", f[0].entry.sampleBytes, 44100);
    q.text = "test 20 sub"; q.repeats = true; same("search in names and banks", l.find(q).size(), 4u); q.text = ""; q.types = { Setup_ }; same("setups", l.find(q).size(), 2u);
    Ref r{ b, makeHash(200, Program_) }; auto o = l.withNeeds(r); same("a program comes with what it needs", o.size(), 3u); auto s = as<Sample>(o[makeHash(200, Sample_)]); ok("and with its sound", s && s->headers[0].sound && s->headers[0].sound.frames() == 22050 && s->headers[0].sound.at(1) == as<Sample>(file[makeHash(200, Sample_)])->headers[0].sound.at(1));
    same("all objects are the same as in the file", writeFile(l.everything(b), false) == writeFile(file, false), true);
    // marks
    l.setMark(r, { true, { "lead", "warm\ttab" }, "line 1\nline 2" }); q.types = { Program_ }; q.favorites = true; same("favorites", l.find(q).size(), 1u); q.favorites = false; q.tag = "lead"; same("tags", l.find(q).size(), 1u); q.tag = ""; q.text = "LINE"; same("a note is found", l.find(q).size(), 1u);
    // changes
    l.put(b, bank({ program(200, 201)->withName("Changed") })); same("a change is in the file", readFile(readFileBytes(root / "lib/in/one.krz")).objects.at(makeHash(200, Program_))->name, "Changed"); same("and the rest stays", l.objects(b).size(), 9u);
    auto mine = l.createBank("My: sounds"); same("a new bank", mine, "My_ sounds.krz"); auto u = l.withNeeds({ "in/sub/two.krz", makeHash(200, Setup_) }); auto a1 = l.add(mine, u[makeHash(200, Setup_)], u); same("a setup is copied with all that it needs", l.objects(mine).size(), 7u);
    auto a2 = l.add(mine, u[makeHash(200, Program_)], u); same("a program again gets a free number, and its samples are not copied", l.objects(mine).size(), 8u); same("number", hashID(a2.hash), 202); same("setup number", hashID(a1.hash), 200);
    auto clash = bank({ sine(200, 880), keys(200, 200), program(200, 200) }); auto a3 = l.add(mine, clash[makeHash(200, Program_)], clash); auto w = l.withNeeds(a3); same("other objects with the same numbers get free ones", w.size(), 3u); bool good = false; for (auto& x : w) if (x.second->name == "Sine 880") good = x.first == makeHash(202, Sample_); ok("and the links follow", good);
    auto e = readFile(l.exportFile({ a1, a3 })); same("export", e.objects.size(), 10u);
    l.remove(mine, { a3.hash }); same("remove", l.objects(mine).size(), 10u); l.renameBank(b, "New name"); same("the marks follow a new name", l.mark({ "in/New name.krz", r.hash }).tags.size(), 2u);
    l.removeBank("in/sub/two.krz"); ok("a deleted bank is kept aside", fs::exists(root / "lib/Deleted/two.krz") && !l.bank("in/sub/two.krz"));
    Library again; again.open(root / "lib"); same("after a new start, all is there", again.count(), l.count()); same("and the marks", again.mark({ "in/New name.krz", r.hash }).note, "line 1\nline 2");
    // speed with many objects
    Objects many; for (int i = 200; i < 900; ++i) many[makeHash(i, Program_)] = program(i, 5); auto big = writeFile(many, false); for (int i = 0; i < 60; ++i) { fs::create_directories(root / "big"); writeFileBytes(root / "big" / ("b" + std::to_string(i) + ".krz"), big); }
    auto now = [] { return std::chrono::steady_clock::now(); }; auto ms = [](auto t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); };
    auto t = now(); Library x; x.open(root / "big"); double first = ms(t); t = now(); Library y; y.open(root / "big"); double second = ms(t); t = now(); Query z; z.text = "test 512"; auto hits = y.find(z).size(); double search = ms(t);
    printf("       %zu objects: first scan %.0f ms, next start %.0f ms, search %.1f ms\n", y.count(), first, second, search); same("found", hits, 60u);
    fs::remove_all(root); printf(failures ? "%d failed\n" : "All passed\n", failures); return failures ? 1 : 0;
}

static void quick() {
    int h = *hashFor(200, QABank_); auto q = QuickBank::make(h, "Quick"); same("quick bank: number", hashID(h), 200); q = q->withEntry(3, makeHash(250, Program_))->withEntry(9, makeHash(201, Setup_)); same("its needs", q->dependants().size(), size_t(2)); same("empty", q->entry(0), 0);
    auto file = writeFile({ { h, q }, { makeHash(250, Program_), objects::program(250, 1) } }); auto back = readFile(file).objects; auto r = std::dynamic_pointer_cast<const QuickBank>(back.at(h)); ok("comes back from a file", r && r->body() == q->body());
    Objects target{ { makeHash(200, Program_), objects::program(200, 1) } }; Objects in{ { h, q }, { makeHash(250, Program_), objects::program(250, 1) }, { makeHash(201, Setup_), kv::setup::newSetup(201, "S", { 250 }) } }; target[makeHash(201, Setup_)] = kv::setup::newSetup(201, "Other", { 200 }); importObjects(target, in, Fill::Fill, 200); auto t = std::dynamic_pointer_cast<const QuickBank>(target.at(h)); same("the links follow a program", t->entry(3), makeHash(201, Program_)); same("and a setup", t->entry(9), makeHash(202, Setup_));
}
