#include "session.h"
#include <algorithm>
#include <chrono>
#include "core/keymap_edit.h"
#include "core/program.h"
#include "core/effect_edit.h"
#include "core/setup_edit.h"

namespace kv::library {
static int64_t clockMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void Session::set(Snapshot s) { auto p = std::make_shared<const Snapshot>(std::move(s)); std::lock_guard<std::mutex> l(lock_); now_ = std::move(p); }

void Session::open(const Ref& r) { open(library_.withNeeds(r), r.hash, r, false); }
void Session::open(Objects o, int root, const Ref& ref, bool modified) {
    entry_ = 0;
    if (!o.count(root)) throw Error("This sound is not in the library.");
    undo_.clear(); redo_.clear(); compare_ = false; solo_ = -1; mute_.clear();
    set({ root, { root }, std::move(o) }); { std::lock_guard<std::mutex> l(lock_); saved_ = modified ? nullptr : now_; ref_ = ref; } bank_ = ref.bank; new_ = modified && !library_.entry(ref); tell(true);
}
static int freeIn(const Objects& o, int type) {
    if (type == Effect_) { for (int b = 48; b < 118; ++b) if (!o.count(prog::effectHash(b))) return prog::effectHash(b); } // the numbers from 200 on
    else if (type == QABank_) { for (int id = 200; id < 1000; ++id) if (auto h = hashFor(id, type); h && !o.count(*h)) return *h; }
    else for (int id = 200; id < 1000; ++id) if (!o.count(makeHash(id, type))) return makeHash(id, type);
    throw Error("The bank has no free number.");
}
int Session::freeHash(int type) const { Objects all; if (library_.bank(bank_)) all = library_.objects(bank_); for (auto& [h, o] : get()->objects) all[h] = o; return freeIn(all, type); }
void Session::create(int type, const std::string& bank) {
    Objects there; if (library_.bank(bank)) there = library_.objects(bank);
    int h = freeIn(there, type), id = hashID(h);
    ObjectPtr o; if (type == Program_) o = prog::newProgram(id, "New Program"); else if (type == Setup_) o = setup::newSetup(id, "New Setup"); else if (type == Keymap_) o = keymap::newKeymap(id, "New Keymap"); else if (type == QABank_) o = QuickBank::make(h, "New Quick Bank"); else if (type == Effect_) o = effect::newEffect(h, "New Effect"); else throw Error("K2VAST cannot make this from nothing.");
    open({ { o->hash, o } }, o->hash, { bank, o->hash }, true); new_ = true;
}
void Session::close() { undo_.clear(); redo_.clear(); compare_ = false; set({}); { std::lock_guard<std::mutex> l(lock_); saved_ = now_; ref_ = {}; } new_ = false; tell(true); }

bool Session::enter(int hash) { auto s = *get(); if (compare_ || !s.objects.count(hash)) return false; s.path.push_back(hash); set(std::move(s)); tell(false); return true; }
void Session::back() { auto s = *get(); if (compare_ || s.path.size() < 2) return; s.path.pop_back(); set(std::move(s)); tell(false); }

void Session::edit(const ObjectPtr& o, const std::string& label, const std::string& key) {
    if (compare_ || !o) return;
    std::shared_ptr<const Snapshot> before; { std::lock_guard<std::mutex> l(lock_); before = now_; }
    auto i = before->objects.find(o->hash); if (i != before->objects.end() && i->second == o) return;
    auto t = clockMs(); bool same = !key.empty() && !undo_.empty() && undo_.back().key == key && t - undo_.back().time < 1000 && redo_.empty();
    if (same) undo_.back().time = t; else { undo_.push_back({ before, label, key, t }); if (undo_.size() > 500) undo_.erase(undo_.begin()); }
    redo_.clear(); Snapshot s = *before; s.objects[o->hash] = o; set(std::move(s)); tell(true);
}
void Session::undo() { if (!canUndo()) return; auto s = undo_.back(); undo_.pop_back(); redo_.push_back({ now_, s.label, "", 0 }); { std::lock_guard<std::mutex> l(lock_); now_ = s.state; } tell(true); }
void Session::redo() { if (!canRedo()) return; auto s = redo_.back(); redo_.pop_back(); undo_.push_back({ now_, s.label, "", 0 }); { std::lock_guard<std::mutex> l(lock_); now_ = s.state; } tell(true); }
bool Session::modified() const {
    std::lock_guard<std::mutex> l(lock_); if (!now_->root) return false; if (!saved_ || new_) return true; if (saved_ == now_) return false;
    for (auto& [h, o] : now_->objects) { auto i = saved_->objects.find(h); if (i == saved_->objects.end() ? true : i->second != o) return true; } return false;
}
void Session::setCompare(bool on) { if (on == compare_ || (on && !saved_)) return; { std::lock_guard<std::mutex> l(lock_); compare_ = on; } tell(true); }

int Session::bring(const Ref& r) {
    auto s = *get(); auto in = library_.withNeeds(r); if (!in.count(r.hash)) throw Error("This object is not in the library.");
    if (r.bank == bank_) { for (auto& x : in) s.objects.insert(x); set(std::move(s)); return r.hash; } // the edited ones stay
    Objects all; if (library_.bank(bank_)) all = library_.objects(bank_); for (auto& [h, o] : s.objects) all[h] = o;
    std::vector<int> keys; for (int t : { int(Sample_), int(Keymap_), int(Program_), 0, int(QABank_) }) for (auto& x : in) { int k = hashType(x.first); if (t ? k == t : k != Sample_ && k != Keymap_ && k != Program_ && k != QABank_) keys.push_back(x.first); }
    auto made = importObjects(all, in, Fill::Fill, 200); int now = 0; // in this order
    for (size_t i = 0; i < made.size() && i < keys.size(); ++i) { s.objects[made[i]] = all.at(made[i]); if (keys[i] == r.hash) now = made[i]; }
    set(std::move(s)); return now;
}
std::vector<Entry> Session::choices(int type) const {
    std::map<int, Entry> m; if (auto b = library_.bank(bank_)) for (auto& e : b->entries) if (e.type() == type) m[e.hash] = e;
    auto s = get(); for (auto& [h, o] : s->objects) if (hashType(h) == type) { auto& e = m[h]; e.hash = h; e.name = o->name; }
    std::vector<Entry> v; for (auto& x : m) v.push_back(x.second); return v;
}
std::vector<std::string> Session::save() {
    std::shared_ptr<const Snapshot> now, was; { std::lock_guard<std::mutex> l(lock_); now = now_; was = saved_; }
    if (!now->root) return {};
    if (bank_.empty() || !library_.bank(bank_)) bank_ = library_.createBank(bank_.empty() ? "My Sounds" : bank_.substr(0, bank_.rfind('.')));
    Objects there = library_.objects(bank_), out; std::vector<std::string> others; std::set<int> shown;
    for (auto& [h, o] : now->objects) {
        bool same = was && !new_ && was->objects.count(h) && was->objects.at(h) == o; if (same && there.count(h)) continue;
        out[h] = o; if (h != now->root) for (int u : users(there, h)) if (u != now->root && !now->objects.count(u) && shown.insert(u).second) others.push_back(there.at(u)->name);
    }
    if (!out.empty()) library_.put(bank_, out);
    { std::lock_guard<std::mutex> l(lock_); saved_ = now_; ref_ = { bank_, now->root }; } new_ = false; tell(false); return others;
}
Ref Session::saveAs(const std::string& bank, const std::string& name) {
    auto s = get(); auto o = s->at(s->root); if (!o) return {}; auto r = library_.add(bank, o->withName(name), s->objects); open(r); return r;
}
Objects Session::find(int hash) const {
    auto s = get(); if (s->at(hash)) return s->objects;
    std::string best = library_.entry({ bank_, hash }) ? bank_ : ""; if (best.empty()) for (auto& b : library_.banks()) if (isRomBank(b.path) && library_.entry({ b.path, hash }) && (best.empty() || b.path.find("K2VX") != std::string::npos || (b.path.find("6.0") != std::string::npos && best.find("K2VX") == std::string::npos))) best = b.path;
    try { if (!best.empty()) return library_.withNeeds({ best, hash }); } catch (const std::exception&) {}
    return {};
}
std::pair<ObjectPtr, Objects> Session::playing() const {
    auto s = get(); auto o = s->at(s->root);
    if (auto q = as<QuickBank>(o)) { int h = q->entry(entry_); auto all = h ? find(h) : Objects(); auto i = all.find(h); return { i == all.end() ? nullptr : i->second, std::move(all) }; } auto p = as<Program>(o);
    if (p && (solo_ >= 0 || !mute_.empty()) && prog::whyNotEditable(*p).empty()) {
        prog::Ptr out;
        for (int i = 0; i < p->layers(); ++i) if (solo_ >= 0 ? i == solo_ : !mute_.count(i)) { auto one = prog::takeLayer(p, i); out = out ? prog::putLayer(out, one) : one; }
        if (out) o = out; else { auto q = p; while (q->layers() > 1) q = prog::deleteLayer(q, 1); o = prog::set(q, 0, prog::field("range", "loKey"), 127); }
    }
    return { o, s->objects };
}
}
