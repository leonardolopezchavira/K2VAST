// The pages of keymaps, setups and samples, and the pages that every object has.
#include <cmath>
#include "Screen.h"
#include "core/effect_edit.h"
#include "core/keymap_edit.h"
#include "core/sample_edit.h"
#include "core/setup_edit.h"

namespace ui {
using namespace kv; using J = Justification; using look::text; using look::screen;
namespace {
String u8(const std::string& s) { return String::fromUTF8(s.c_str()); }
Colour shade(int i, bool on) { auto& s = screen(); return on ? s.on : i % 2 ? s.track.withAlpha(.55f) : s.track.withAlpha(.25f); }
/** key ranges above a small keyboard. The numbers are keys from 0 (C0) to 127, or notes. */
class Strip : public Component {
public:
    struct Zone { int lo, hi; String name; bool on; }; std::function<std::vector<Zone>()> zones; std::function<void(int row, int key)> pick; std::function<void(int row, int lo, int hi)> resize; int first = 0, rows = 1;
    void paint(Graphics& g) override {
        auto& s = screen(); auto r = area(); auto z = zones(); float rh = r.getHeight() / float(rows); g.setColour(s.line); g.drawRect(r, 1);
        for (size_t i = 0; i < z.size(); ++i) { int row = rows > 1 ? int(i) : 0; Rectangle<float> b = Rectangle<float>::leftTopRightBottom(x(z[i].lo), r.getY() + rh * float(row), x(z[i].hi + 1), r.getY() + rh * float(row + 1)); if (z[i].hi < z[i].lo) continue; g.setColour(shade(int(i), z[i].on)); g.fillRect(b); g.setColour(s.line); g.drawRect(b, 1); if (b.getWidth() > 34) text(g, z[i].name, b.reduced(5, 2), 12, z[i].on ? s.onText : s.text, J::centred); }
        auto k = getLocalBounds().toFloat().removeFromBottom(26); g.setColour(s.line); g.drawRect(k, 1); for (int n = 0; n < 128; ++n) { int c = n % 12; if (c == 1 || c == 3 || c == 6 || c == 8 || c == 10) g.fillRect(x(n), k.getY(), jmax(1.f, x(n + 1) - x(n) - .5f), 14.f); else if (c == 0 || c == 5) g.fillRect(x(n), k.getY(), 1.f, k.getHeight()); if (c == 0) text(g, u8(noteName(n + first)), { x(n) + 3, k.getY() + 13, 40, 12 }, 8, s.text); }
    }
    void mouseMove(const MouseEvent& e) override { setMouseCursor(resize && edge(e.position).first >= 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor); }
    void mouseDown(const MouseEvent& e) override { held_ = resize ? edge(e.position) : std::pair{ -1, 0 }; auto z = zones(); if (held_.first >= 0) start_ = z[size_t(held_.first)]; int row = rowAt(e.position), k = key(e.position.x); if (pick && held_.first < 0) pick(row, k); }
    void mouseDrag(const MouseEvent& e) override { if (held_.first < 0) return; int k = key(e.position.x), lo = start_.lo, hi = start_.hi; if (held_.second < 0) lo = jmin(k, hi); else hi = jmax(k, lo); if (std::pair{ lo, hi } != last_) { last_ = { lo, hi }; resize(held_.first, lo, hi); } }
    void mouseUp(const MouseEvent&) override { held_ = { -1, 0 }; last_ = { -1, -1 }; }
private:
    Rectangle<float> area() const { return getLocalBounds().toFloat().withTrimmedBottom(30); } float x(int k) const { return float(getWidth()) * float(k) / 128; } int key(float p) const { return jlimit(0, 127, int(p / float(getWidth()) * 128)); } int rowAt(Point<float> p) const { return jlimit(0, rows - 1, int((p.y - area().getY()) / area().getHeight() * float(rows))); }
    std::pair<int, int> edge(Point<float> p) const { if (!area().contains(p)) return { -1, 0 }; auto z = zones(); for (bool own : { true, false }) for (size_t i = 0; i < z.size(); ++i) if ((z[i].on == own) && (rows == 1 || rowAt(p) == int(i)) && z[i].hi >= z[i].lo) { if (std::abs(p.x - x(z[i].lo)) < 5) return { int(i), -1 }; if (std::abs(p.x - x(z[i].hi + 1)) < 5) return { int(i), 1 }; } return { -1, 0 }; }
    std::pair<int, int> held_{ -1, 0 }, last_{ -1, -1 }; Zone start_{};
};
Cell number(const String& id, const String& label, std::function<int()> get, int lo, int hi, std::function<void(int)> set, std::function<String(int)> show = {}, std::function<std::optional<int>(const String&)> parse = {}) {
    Cell c; c.id = id; c.label = label; c.brief = brief(label); c.get = std::move(get); c.limits = [lo, hi] { return std::pair{ lo, hi }; }; c.set = std::move(set); c.text = show ? std::move(show) : [](int v) { return String(v); };
    c.parse = parse ? std::move(parse) : [lo, hi](const String& t) -> std::optional<int> { if (!t.containsAnyOf("0123456789")) return {}; return jlimit(lo, hi, roundToInt(t.replaceCharacter(',', '.').getDoubleValue())); }; return c;
}
Cell choice(const String& id, const String& label, std::function<int()> get, std::function<std::vector<Option>()> o, std::function<void(int)> set, std::function<String(int)> show, bool wide = true) { Cell c; c.id = id; c.label = label; c.brief = label; c.get = std::move(get); c.limits = [] { return std::pair{ 0, 1 << 30 }; }; c.options = std::move(o); c.set = std::move(set); c.text = std::move(show); c.wide = wide; return c; }
Cell toggle(const String& id, const String& label, std::function<int()> get, std::function<void(int)> set) { Cell c; c.id = id; c.label = label; c.brief = label; c.toggle = true; c.get = std::move(get); c.limits = [] { return std::pair{ 0, 1 }; }; c.set = std::move(set); c.text = [](int v) { return v ? "On" : "Off"; }; return c; }
std::unique_ptr<Cards> cardsOf(Screen& s, std::vector<Cards::Card> v, int w) { return std::make_unique<Cards>(s, std::move(v), w); }

// ---------------------------------------------------------------- keymap
class KeymapPage : public Stack {
public:
    explicit KeymapPage(Screen& s) : Stack(s) {
        auto get = [&s] { return as<Keymap>(s.object()); }; auto k = get(); auto r = keymap::ranges(*k); s.velocity = jlimit(0, int(r.size()) - 1, s.velocity); int v = s.velocity;
        auto edit = [&s, get](const char* label, std::function<keymap::Ptr(const keymap::Ptr&)> f, const char* id = "") { try { if (auto q = get()) s.session().edit(f(q), label, id); s.refresh(); } catch (const std::exception& e) { s.say(u8(e.what())); } };
        auto zone = [&s, get, v, k] { auto q = get(); if (!q) q = k; auto l = keymap::ranges(*q); return keymap::zoneAt(l[size_t(jmin(v, int(l.size()) - 1))].keys, s.key); };
        auto info = [&s](int id) { return keymap::sampleInfo(s.session().get()->objects, id); };
        static const char* levels[] = { "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff" };
        std::vector<Buttons::Item> b; for (size_t i = 0; i < r.size(); ++i) b.push_back({ String(levels[r[i].lo]) + (r[i].lo == r[i].hi ? String() : "-" + String(levels[r[i].hi])), [&s, i] { s.velocity = int(i); s.refresh(); }, int(i) == v });
        b.push_back({ "Split Velocity", [edit, v] { edit("Split Velocity", [v](auto& q) { return keymap::addVelocity(q, v); }); }, false, r[size_t(v)].lo < r[size_t(v)].hi }); b.push_back({ "Remove Range", [edit, v, &s] { s.velocity = jmax(0, v - 1); edit("Remove Velocity Range", [v](auto& q) { return keymap::deleteVelocity(q, v); }); }, false, r.size() > 1 });
        stack(std::make_unique<Buttons>(std::move(b)), [](int) { return 28; });
        auto strip = std::make_unique<Strip>(); strip->first = keymap::FirstNote;
        strip->zones = [&s, get, v, info] { std::vector<Strip::Zone> o; auto q = get(); if (!q) return o; auto l = keymap::ranges(*q); for (auto& z : keymap::zones(l[size_t(jmin(v, int(l.size()) - 1))].keys)) { auto i = info(z.entry.sid); o.push_back({ z.lo, z.hi, z.entry.sid == keymap::Silence || !z.entry.sid ? String("-") : i ? u8(i->name) : "Sample " + String(z.entry.sid), s.key >= z.lo && s.key <= z.hi }); } return o; };
        strip->pick = [&s](int, int key) { s.key = key; s.refresh(); };
        strip->resize = [edit, get, v, &s](int i, int lo, int hi) { auto l = keymap::ranges(*get()); auto z = keymap::zones(l[size_t(v)].keys); if (i >= int(z.size())) return; auto o = z[size_t(i)]; if (o.lo == lo && o.hi == hi) return; s.key = jlimit(lo, hi, s.key); edit("Key Range", [=](auto& q) { return keymap::resize(q, v, o.lo, o.hi, lo, hi); }, "kmrange"); };
        stack(std::move(strip), [](int) { return 130; });
        auto z = zone(); bool silent = !z.entry.sid || z.entry.sid == keymap::Silence; auto keyText = [](int n) { return u8(keymap::keyName(n)); }; auto keyParse = [](const String& t) { return keymap::parseKey(t.toStdString()); };
        auto change = [edit, zone, v](const char* label, const char* id, auto f) { edit(label, [=](const keymap::Ptr& q) { auto x = zone(); return f(q, v, x); }, id); };
        std::vector<Cell> keys{ number("klo", "Low key", [zone] { return zone().lo; }, 0, 127, [change, &s](int n) { change("Low Key", "klo", [n, &s](const keymap::Ptr& q, int r2, const keymap::KeyZone& x) { int lo = jmin(n, x.hi); s.key = jmax(s.key, lo); return keymap::resize(q, r2, x.lo, x.hi, lo, x.hi); }); }, keyText, keyParse),
            number("khi", "High key", [zone] { return zone().hi; }, 0, 127, [change, &s](int n) { change("High Key", "khi", [n, &s](const keymap::Ptr& q, int r2, const keymap::KeyZone& x) { int hi = jmax(n, x.lo); s.key = jmin(s.key, hi); return keymap::resize(q, r2, x.lo, x.hi, x.lo, hi); }); }, keyText, keyParse) };
        if (v > 0) { std::vector<String> n; keys.push_back(choice("kvel", "Starts at velocity", [get, v] { auto q = get(); if (!q) return 0; auto l = keymap::ranges(*q); return l[size_t(jmin(v, int(l.size()) - 1))].lo; }, [] { std::vector<Option> o; for (int i = 1; i < 8; ++i) o.push_back({ i, levels[i], "", false }); return o; }, [edit, v](int n) { edit("Velocity Range", [=](auto& q) { return keymap::setCrossover(q, v, n); }); }, [](int i) { return String(levels[jlimit(0, 7, i)]); }, false)); }
        auto& cells = s.cells; auto assign = [change, info](int id) { auto i = info(id); int ss = i && !i->roots.empty() ? i->roots[0].ss : 1; change("Sample", "", [=](const keymap::Ptr& q, int r2, const keymap::KeyZone& x) { return keymap::assign(q, r2, x.lo, x.hi, id, ss); }); };
        std::vector<Cell> sound{ choice("ksid", "Sample", [zone] { return zone().entry.sid; }, [&cells] { return cells.objects(Sample_); }, [&cells, assign](int n) { cells.useObject(Sample_, n, assign); }, [info](int id) { auto i = info(id); return String(id) + " " + (i ? u8(i->name) : String(id == keymap::Silence ? "Silence" : "not found")); }) };
        auto inf = info(z.entry.sid); if (inf && inf->roots.size() > 1) sound.push_back(choice("kss", "Root", [zone] { return zone().entry.ss; }, [inf] { std::vector<Option> o; for (auto& x : inf->roots) o.push_back({ x.ss, String(x.ss) + " " + u8(noteName(x.root)), "", false }); return o; }, [change](int n) { change("Root", "", [n](const keymap::Ptr& q, int r2, const keymap::KeyZone& x) { return keymap::assign(q, r2, x.lo, x.hi, x.entry.sid, n); }); }, [inf](int n) { for (auto& x : inf->roots) if (x.ss == n) return String(n) + " " + u8(noteName(x.root)); return String(n); }, false));
        sound.push_back(number("kco", "Coarse tune", [zone] { return keymap::coarse(zone().entry.tuning); }, -120, 60, [change](int n) { change("Coarse Tune", "kco", [n](const keymap::Ptr& q, int r2, const keymap::KeyZone& x) { return keymap::shiftTuning(q, r2, x.lo, x.hi, n * 100 + keymap::fine(x.entry.tuning)); }); }, [](int n) { return String(n) + "ST"; }));
        sound.push_back(number("kfi", "Fine tune", [zone] { return keymap::fine(zone().entry.tuning); }, -50, 50, [change](int n) { change("Fine Tune", "kfi", [n](const keymap::Ptr& q, int r2, const keymap::KeyZone& x) { return keymap::shiftTuning(q, r2, x.lo, x.hi, keymap::coarse(x.entry.tuning) * 100 + n); }); }, [](int n) { return String(n) + "ct"; }));
        sound.push_back(number("kvo", "Volume adjust", [zone] { return zone().entry.vol; }, keymap::VolumeMin, keymap::VolumeMax, [change](int n) { change("Volume", "kvo", [n](const keymap::Ptr& q, int r2, const keymap::KeyZone& x) { return keymap::shiftVolume(q, r2, x.lo, x.hi, n); }); }, [](int n) { return String(n * .5, 1) + "dB"; }, [](const String& t) -> std::optional<int> { if (!t.containsAnyOf("0123456789")) return {}; return jlimit(-127, 127, roundToInt(t.replaceCharacter(',', '.').getDoubleValue() * 2)); }));
        auto c = cardsOf(s, { { "Key range", keys }, { "Sound of the range", sound } }, 420); auto* c2 = c.get(); stack(std::move(c), [c2](int w) { return c2->heightFor(w); });
        std::vector<Buttons::Item> x{ { "Original Pitch", [change, inf] { change("Original Pitch", "", [inf](const keymap::Ptr& q, int r2, const keymap::KeyZone& y) { int root = 60; for (auto& o : inf->roots) if (o.ss == y.entry.ss) root = o.root; return keymap::originalPitch(q, r2, y.lo, y.hi, root); }); }, false, inf.has_value() && !silent && !inf->roots.empty(), "The first key of the range plays the sample as it was recorded." } };
        if (inf && inf->roots.size() > 1) x.push_back({ "Spread Roots", [change, inf] { change("Spread Roots", "", [inf](const keymap::Ptr& q, int r2, const keymap::KeyZone& y) { return keymap::spread(q, r2, y.lo, y.hi, y.entry.sid, inf->roots); }); }, false, true, "Each key gets the root that is nearest." });
        int split = s.key; x.push_back({ "New Range Here", [change, split] { change("New Key Range", "", [split](const keymap::Ptr& q, int r2, const keymap::KeyZone& y) { return keymap::assign(q, r2, split, y.hi, keymap::Silence, 1); }); }, false, s.key > z.lo || silent == false, "A new empty range from the key that you clicked to the end of this range." });
        x.push_back({ "Clear Range", [change] { change("Clear Range", "", [](const keymap::Ptr& q, int r2, const keymap::KeyZone& y) { return keymap::assign(q, r2, y.lo, y.hi, keymap::Silence, 1); }); }, false, !silent }); x.push_back({ "Import Sample", [&s] { s.action("import-sample"); }, false, true, "Reads a WAV or AIFF file and puts it on this key range." });
        int h = makeHash(z.entry.sid, Sample_); x.push_back({ "Edit This Sample", [&s, h] { s.session().enter(h); }, false, s.session().get()->at(h) != nullptr }); stack(std::make_unique<Buttons>(std::move(x)), [](int) { return 28; }); if (s.range) s.range(keymap::noteOf(z.lo), keymap::noteOf(z.hi));
    }
};
// ---------------------------------------------------------------- setup
class SetupPage : public Stack {
public:
    explicit SetupPage(Screen& s) : Stack(s) {
        namespace st = kv::setup; auto get = [&s] { return as<Setup>(s.object()); }; auto strip = std::make_unique<Strip>(); strip->rows = 3; strip->first = 0;
        strip->zones = [&s, get] { std::vector<Strip::Zone> o; auto q = get(); for (int z = 0; q && z < 3; ++z) { bool on = st::get(*q, z, st::field("mode")) != st::Off; int id = st::get(*q, z, st::field("program")); o.push_back({ st::get(*q, z, st::field("low")), st::get(*q, z, st::field("high")), "Zone " + String(z + 1) + ": " + (on ? String(id) + " " + s.cells.objectName(Program_, id) : String("Off")), z == s.zone }); } return o; };
        strip->pick = [&s](int row, int) { s.zone = row; s.refresh(); }; strip->resize = [&s, get](int z, int lo, int hi) { s.zone = z; if (auto q = get()) s.session().edit(st::setKeys(q, z, lo, hi), "Key Range", "zkeys"); }; stack(std::move(strip), [](int) { return 126; });
        std::vector<Cards::Card> v; auto q = get(); for (int z = 0; z < 3; ++z) { std::vector<Cell> c; for (auto& f : st::fields()) if (!f.all) { bool rest = std::string("program channel mode low high transpose volume").find(f.id) == std::string::npos; if (!rest) { auto x = s.cells.setup(z, f); x.wide = f.id == "program"; c.push_back(std::move(x)); } } v.push_back({ "Zone " + String(z + 1), std::move(c) }); }
        for (int z = 0; z < 3; ++z) { std::vector<Cell> c; for (auto& f : st::fields()) if (!f.all && std::string("program channel mode low high transpose volume").find(f.id) == std::string::npos) c.push_back(s.cells.setup(z, f)); v.push_back({ "Zone " + String(z + 1) + " controls", std::move(c) }); }
        auto c = cardsOf(s, v, 320); auto* c2 = c.get(); stack(std::move(c), [c2](int w) { return c2->heightFor(w); }); std::vector<Cell> e; for (auto& f : st::fields()) if (f.all) e.push_back(s.cells.setup(0, f)); auto d = cardsOf(s, { { "Effect of the setup", e } }, 500); auto* d2 = d.get(); stack(std::move(d), [d2](int w) { return d2->heightFor(jmin(w, 640)); });
        stack(std::make_unique<Buttons>(effectButtons(s, q->data[2], [&s](int n) { if (auto x = as<Setup>(s.object())) { Bytes d2 = x->data; d2[2] = uint8_t(n); s.session().edit(x->withData(d2), "New Effect", "newfx"); } })), [](int) { return 28; });
        std::vector<Buttons::Item> b; for (int z = 0; z < 3; ++z) { int h = makeHash(q->programID(z), Program_); b.push_back({ "Edit Program of Zone " + String(z + 1), [&s, h] { s.session().enter(h); }, false, st::isLocal(*q, z) && s.session().get()->at(h) != nullptr }); }
        String note; for (auto& x : st::conflicts(*q)) note = "Zones " + String(x.first + 1) + " and " + String(x.second + 1) + " have one channel, so only one program plays."; stack(std::make_unique<Buttons>(std::move(b), note), [](int) { return 28; }); if (s.range) s.range(st::get(*q, s.zone, st::field("low")), st::get(*q, s.zone, st::field("high")));
    }
};
// ---------------------------------------------------------------- sample
class Wave : public Component {
public:
    explicit Wave(Screen& s) : s_(s) { setWantsKeyboardFocus(true); }
    void show(double a, double b) { auto v = view(); if (!v) return; double n = v->frames, w = jlimit(16., n, b - a); from_ = jlimit(0., n - w, a); to_ = from_ + w; repaint(); }
    void all() { if (auto v = view()) show(0, v->frames); } void loop() { if (auto v = view()) { double m = jmax(64., (v->end - v->loop) * .1); show(v->loop - m, v->end + m); } } void zoom(double f) { double c = (from_ + to_) / 2, w = (to_ - from_) * f / 2; show(c - w, c + w); }
    std::optional<sample::View> view() const { auto o = as<Sample>(s_.object()); if (!o || !sample::whyNotEditable(*o, s_.sound).empty()) return {}; return sample::view(*o, s_.sound); }
    bool snap = true; bool select = false; std::function<void()> selected; // select: a drag chooses the range of a function
    int frameAt(float p) const { return roundToInt(from_ + (p - big().getX()) / big().getWidth() * (to_ - from_)); }
    void paint(Graphics& g) override {
        auto& c = screen(); auto v = view(); if (!v) return; if (to_ <= from_) { from_ = 0; to_ = v->frames; } auto r = big(), o = small(); g.setColour(c.grid); g.fillRect(r.withHeight(1).withCentre(r.getCentre())); if (v->loops()) { g.setColour(c.track.withAlpha(.45f)); g.fillRect(Rectangle<float>::leftTopRightBottom(jmax(r.getX(), x(v->loop)), r.getY(), jmin(r.getRight(), x(v->end + 1)), r.getBottom())); }
        size_t n = v->channels.size(); for (size_t i = 0; i < n; ++i) draw(g, v->channels[i], r.withHeight(r.getHeight() / float(n)).translated(0, float(i) * r.getHeight() / float(n)), from_, to_); g.setColour(c.line); g.drawRect(r, 1); draw(g, v->channels[0], o, 0, v->frames); g.drawRect(o, 1); float ax = o.getX() + o.getWidth() * float(from_ / v->frames), bx = o.getX() + o.getWidth() * float(to_ / v->frames); g.setColour(c.track.withAlpha(.4f)); g.fillRect(Rectangle<float>::leftTopRightBottom(ax, o.getY(), jmax(ax + 2, bx), o.getBottom())); g.setColour(c.line); g.drawRect(Rectangle<float>::leftTopRightBottom(ax, o.getY(), jmax(ax + 2, bx), o.getBottom()), 2);
        if (select) { auto& q = s_.process; auto b = Rectangle<float>::leftTopRightBottom(jlimit(r.getX(), r.getRight(), x(q.from)), r.getY(), jlimit(r.getX(), r.getRight(), x(q.to + 1)), r.getBottom()); g.setColour(c.on.withAlpha(.22f)); g.fillRect(b); g.setColour(c.on); g.drawRect(b.withWidth(jmax(2.f, b.getWidth())), 2); }
        for (int i = 0; i < 4 && !select; ++i) { auto p = place(*v, i); if (p < r.getX() - 1 || p > r.getRight() + 1) continue; g.setColour(c.text); g.fillRect(p - .75f, r.getY(), 1.5f, r.getHeight()); auto b = flag(i, p); g.fillRect(b); text(g, names()[i], b, 12, c.bg, J::centred); }
    }
    void mouseDown(const MouseEvent& e) override { held_ = -1; auto v = view(); if (!v) return; last_ = e.position.x; if (small().contains(e.position)) { held_ = 9; move(e.position.x); return; } if (!big().contains(e.position)) return; if (select) { auto& q = s_.process; held_ = 7; int at = jlimit(0, v->frames - 1, frameAt(e.position.x)); bool left = std::abs(x(q.from) - e.position.x) < 6, right = std::abs(x(q.to + 1) - e.position.x) < 6; if (e.mods.isShiftDown()) left = !(right = at > (q.from + q.to) / 2); anchor_ = right ? q.from : left ? q.to : at; if (!left && !right) return; mouseDrag(e); return; } for (int i = 3; i >= 0; --i) if (flag(i, place(*v, i)).expanded(3).contains(e.position)) { held_ = i; return; } for (int i = 3; i >= 0; --i) if (std::abs(place(*v, i) - e.position.x) < 5) { held_ = i; return; } held_ = 8; }
    void mouseDrag(const MouseEvent& e) override {
        auto v = view(); if (!v || held_ < 0) return; if (held_ == 9) return move(e.position.x); if (held_ == 8) { double d = (last_ - e.position.x) / big().getWidth() * (to_ - from_); last_ = e.position.x; return show(from_ + d, to_ + d); }
        if (held_ == 7) { auto& q = s_.process; int at = jlimit(0, v->frames - 1, frameAt(e.position.x)); q.from = jmin(anchor_, at); q.to = jmax(anchor_, at); repaint(); if (selected) selected(); return; }
        int to = roundToInt(from_ + (e.position.x - big().getX()) / big().getWidth() * (to_ - from_)); auto p = sample::Point(held_); if (snap && !e.mods.isShiftDown()) to = sample::snap(v->channels[0], p, to); if (auto o = as<Sample>(s_.object())) s_.session().edit(sample::move(o, s_.sound, p, to), "Sample " + std::string(names()[held_]), "smp" + std::to_string(held_)); }
    void mouseUp(const MouseEvent&) override { held_ = -1; }
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) override { double c = from_ + (e.position.x - big().getX()) / big().getWidth() * (to_ - from_), f = std::pow(.5, w.deltaY * 2); if (std::abs(w.deltaX) > std::abs(w.deltaY)) { double d = -w.deltaX * (to_ - from_); show(from_ + d, to_ + d); } else show(c - (c - from_) * f, c + (to_ - c) * f); }
private:
    static const char* const* names() { static const char* n[] = { "Start", "Alt", "Loop", "End" }; return n; }
    Rectangle<float> big() const { return getLocalBounds().toFloat().withTrimmedBottom(44); } Rectangle<float> small() const { return getLocalBounds().toFloat().removeFromBottom(36); } float x(double f) const { return big().getX() + float((f - from_) / (to_ - from_)) * big().getWidth(); } float place(const sample::View& v, int i) const { int p[] = { v.start, v.alt, v.loop, v.end + 1 }; return x(p[i]); }
    Rectangle<float> flag(int i, float p) const { float w = i == 0 ? 53.f : i == 1 ? 35.f : i == 2 ? 44.f : 35.f; return { i == 3 ? p - w : p, big().getY() + (i == 1 ? 17.f : i == 2 ? 34.f : 0.f), w, 16 }; }
    void move(float p) { auto v = view(); double c = (p - small().getX()) / small().getWidth() * v->frames, w = to_ - from_; show(c - w / 2, c + w / 2); }
    static void draw(Graphics& g, const Sound& d, Rectangle<float> r, double a, double b) { int w = int(r.getWidth()); double st = (b - a) / w; g.setColour(screen().c1); float mid = r.getCentreY(), h = r.getHeight() / 2 / 32768.f; if (st < 1) { Path p; for (int i = int(a); i <= int(b) + 1 && i < d.frames(); ++i) { float px = r.getX() + float((i - a) / st), py = mid - float(d.at(i)) * h; if (p.isEmpty()) p.startNewSubPath(px, py); else p.lineTo(px, py); } g.saveState(); g.reduceClipRegion(r.toNearestInt()); g.strokePath(p, PathStrokeType(1.5f)); g.restoreState(); return; } for (int i = 0; i < w; ++i) { auto [lo, hi] = sample::range(d, a + i * st, a + (i + 1) * st); g.fillRect(r.getX() + float(i), mid - float(hi) * h, 1.f, jmax(1.f, float(hi - lo) * h)); } }
    Screen& s_; double from_ = 0, to_ = 0; int held_ = -1, anchor_ = 0; float last_ = 0;
};
/** the end of the loop next to its start, so that a click in the joint can be seen */
class Joint : public Component { public: explicit Joint(Wave& w) : w_(w) {} void paint(Graphics& g) override { auto& c = screen(); auto r = getLocalBounds().toFloat(); g.setColour(c.line); g.drawRect(r, 1); g.setColour(c.head); g.fillRect(r.withHeight(28)); text(g, "LOOP JOINT", r.withHeight(28).reduced(12, 0), 12, c.headText); auto v = w_.view(); if (!v) return; r = r.withTrimmedTop(28).reduced(12, 10); if (!v->loops()) { text(g, "The sample plays to its end one time.", r.withHeight(20), 12, c.mut); return; }
        auto t = r.removeFromBottom(18); text(g, "End", t, 12, c.mut); text(g, "Loop start", t, 12, c.mut, J::centredRight); text(g, String((v->end - v->loop + 1) * 1000. / v->rate, 1) + "ms", t, 12, c.mut, J::centred); auto& d = v->channels[0]; const int n = 200; Path p; for (int i = -n; i < n; ++i) { int at = i < 0 ? v->end + 1 + i : v->loop + i; if (at < 0 || at >= d.frames()) continue; float x = r.getX() + r.getWidth() * float(i + n) / (2 * n), y = r.getCentreY() - float(d.at(at)) / 32768 * r.getHeight() / 2; if (p.isEmpty()) p.startNewSubPath(x, y); else p.lineTo(x, y); } g.setColour(c.track); g.fillRect(r.getCentreX(), r.getY(), 1.f, r.getHeight()); g.setColour(c.c1); g.strokePath(p, PathStrokeType(1.5f)); } private: Wave& w_; };
class SamplePage : public Stack {
public:
    explicit SamplePage(Screen& s) : Stack(s) {
        auto get = [&s] { return as<Sample>(s.object()); }; auto o = get(); int sounds = int(o->headers.size()) / (o->stereo() ? 2 : 1); s.sound = jlimit(0, jmax(0, sounds - 1), s.sound); auto why = sample::whyNotEditable(*o, s.sound); std::vector<Buttons::Item> b;
        if (sounds > 1) b.push_back({ "Sound " + String(s.sound + 1) + "/" + String(sounds), [&s, sounds] { std::vector<Option> l; auto q = as<Sample>(s.object()); for (int i = 0; i < sounds; ++i) l.push_back({ i, String(i + 1) + " " + u8(noteName(q->headers[size_t(i * (q->stereo() ? 2 : 1))].rootKey)), "", false }); s.choose("Sound of the sample", l, s.sound, [&s](int i) { s.sound = i; s.refresh(); }); } });
        if (!why.empty()) { stack(std::make_unique<Buttons>(std::move(b), u8(why)), [](int) { return 28; }); return; }
        auto w = std::make_unique<Wave>(s); auto* wave = w.get(); b.push_back({ "Show All", [wave] { wave->all(); } }); b.push_back({ "Show Loop", [wave] { wave->loop(); } }); b.push_back({ "Zoom Out", [wave] { wave->zoom(2); } }); b.push_back({ "Zoom In", [wave] { wave->zoom(.5); } });
        auto v = sample::view(*o, s.sound); stack(std::make_unique<Buttons>(std::move(b), String(v.frames / v.rate, 2) + "s, " + String(v.rate, 0) + "Hz, " + (o->stereo() ? "stereo, " : "mono, ") + File::descriptionOfSizeInBytes(o->ramSize())), [](int) { return 28; }); stack(std::move(w), [](int) { return 250; });
        /* it can be drawn once more after another object opened */ auto view = [o, get, n = s.sound] { auto q = get(); return sample::view(q && q->hash == o->hash && sample::whyNotEditable(*q, n).empty() ? *q : *o, n); }; std::vector<Cell> c; const char* n[] = { "Start", "Alternative start", "Loop start", "End" };
        for (int i = 0; i < 4; ++i) { auto pt = sample::Point(i); auto x = number("smp" + String(i), n[i], [view, pt] { auto q = view(); return q.at(pt); }, 0, v.frames - 1, [&s, get, pt, i](int to) { if (auto q = get()) s.session().edit(sample::move(q, s.sound, pt, to), "Sample Point", "smp" + std::to_string(i)); }); c.push_back(std::move(x)); }
        std::vector<Cell> d{ toggle("sloop", "Loop", [view] { return int(view().looped); }, [&s, get](int on) { if (auto q = get()) s.session().edit(sample::setLooped(q, s.sound, on), "Loop"); }), number("sroot", "Root key", [view] { return view().root; }, 0, 127, [&s, get](int k) { if (auto q = get()) s.session().edit(sample::setRootKey(q, s.sound, k), "Root Key", "sroot"); }, [](int k) { return u8(noteName(k)); }, [](const String& t) { return parseNote(t.toStdString()); }), toggle("ssnap", "Snap to zero crossings", [wave] { return int(wave->snap); }, [wave](int on) { wave->snap = on != 0; }) };
        auto zero = [&s, get, view](int pt, int dir) { return [=, &s] { auto q = view(); auto p = sample::Point(pt); if (auto to = sample::nextZero(q.channels[0], p, q.at(p), dir)) s.session().edit(sample::move(get(), s.sound, p, *to), "Zero Crossing", "zero" + std::to_string(pt)); }; };
        auto cards = cardsOf(s, { { "Start, loop and end", c }, { "Playing", d } }, 420); auto* k = cards.get(); stack(std::move(cards), [k](int x) { return k->heightFor(x); }); stack(std::make_unique<Buttons>(std::vector<Buttons::Item>{ { "< Loop Zero", zero(2, -1) }, { "Loop Zero >", zero(2, 1) }, { "< End Zero", zero(3, -1) }, { "End Zero >", zero(3, 1) }, { "Export WAV", [&s] { s.action("export-wav"); } } }), [](int) { return 28; }); stack(std::make_unique<Joint>(*wave), [](int) { return 130; });
        if (s.range) s.range(v.root, v.root);
    }
};
/** the functions that change the sound. The range is chosen with the mouse, and Apply is one step of undo */
class ProcessPage : public Stack {
public:
    explicit ProcessPage(Screen& s) : Stack(s) {
        auto get = [&s] { return as<Sample>(s.object()); }; auto o = get(); auto& q = s.process; auto why = sample::whyNotEditable(*o, s.sound); if (!why.empty()) { stack(std::make_unique<Buttons>(std::vector<Buttons::Item>{}, u8(why)), [](int) { return 28; }); return; }
        auto v = sample::view(*o, s.sound); if (q.hash != o->hash || q.sound != s.sound || q.to < 0) { q.from = 0; q.to = v.frames - 1; q.hash = o->hash; q.sound = s.sound; } q.to = jlimit(0, v.frames - 1, q.to); q.from = jlimit(0, q.to, q.from);
        auto f = sample::Dsp(q.function); auto& info = sample::dspInfo(f); auto w = std::make_unique<Wave>(s); auto* wave = w.get(); w->select = info.range || f == sample::Dsp::InsertZero; w->selected = [this] { for (auto* c : getChildren()) c->repaint(); };
        auto range = [&s, wave](int a, int b) { s.process.from = a; s.process.to = b; wave->repaint(); s.refresh(); }; std::vector<Buttons::Item> b{ { "Show All", [wave] { wave->all(); } }, { "Show Range", [wave, &s] { double m = jmax(32., (s.process.to - s.process.from) * .05); wave->show(s.process.from - m, s.process.to + m); } }, { "Select All", [range, v] { range(0, v.frames - 1); } }, { "Select Start to End", [range, get, &s] { auto x = sample::view(*get(), s.sound); range(x.start, x.end); } }, { "Select Loop", [range, get, &s] { auto x = sample::view(*get(), s.sound); range(x.loop, x.end); }, false, v.loops() } };
        stack(std::make_unique<Buttons>(std::move(b), String(v.frames / v.rate, 2) + "s, " + String(v.rate, 0) + "Hz"), [](int) { return 28; }); stack(std::move(w), [](int) { return 230; });
        auto ms = [](int n) { return String(n / 1000., 3) + "s"; }; double rate = v.rate; auto time = [rate](int n) { return String(n / rate, 3) + "s"; }; auto parse = [rate](const String& t) -> std::optional<int> { if (!t.containsAnyOf("0123456789")) return {}; return roundToInt(t.replaceCharacter(',', '.').getDoubleValue() * (t.containsIgnoreCase("ms") ? .001 : 1) * rate); };
        std::vector<Cell> c{ choice("dspf", "Function", [&s] { return s.process.function; }, [] { std::vector<Option> l; for (int i = 0; i < sample::DspCount; ++i) l.push_back({ i, sample::dspInfo(sample::Dsp(i)).name, "", false }); return l; }, [&s](int n) { s.process.function = n; s.refresh(); }, [](int n) { return String(sample::dspInfo(sample::Dsp(n)).name); }) };
        if (f != sample::Dsp::CrossfadeLoop) { c.push_back(number("dspa", info.range ? "Range start" : "Position", [&s] { return s.process.from; }, 0, v.frames - 1, [&s, wave](int n) { s.process.from = n; s.process.to = jmax(n, s.process.to); wave->repaint(); }, time, parse)); if (info.range) c.push_back(number("dspb", "Range end", [&s] { return s.process.to; }, 0, v.frames - 1, [&s, wave](int n) { s.process.to = n; s.process.from = jmin(n, s.process.from); wave->repaint(); }, time, parse)); }
        std::vector<Cell> d; for (auto& p : info.params) {
            std::string id = p.id; int fn = q.function; int start = p.start; if (f == sample::Dsp::TimeWarp) start = jlimit(p.min, p.max, roundToInt((q.to - q.from + 1) * 1000 / rate)); auto read = [&s, id, fn, start] { auto& m = s.process.values[fn]; auto i = m.find(id); return i == m.end() ? start : i->second; }; auto write = [&s, id, fn](int n) { s.process.values[fn][id] = n; s.repaint(); }; if (f == sample::Dsp::TimeWarp) q.values[fn].emplace(id, start);
            using U = sample::Unit; auto show = [ms, u = p.unit](int n) { return u == U::Seconds ? ms(n) : u == U::Decibel ? String(n) + "dB" : u == U::Hertz ? String(n) + "Hz" : u == U::Tempo ? String(n) + "BPM" : u == U::Cents ? String(n) + "ct" : String(n); };
            if (p.unit == U::Curve) d.push_back(choice("dsp" + String(id), p.label, read, [] { std::vector<Option> l; const char* n[] = { "Straight", "Exponential", "Cosine", "Equal power", "Mixer fader" }; for (int i = 0; i < 5; ++i) l.push_back({ i, String(sample::curveName(i)) + " " + n[i], "", false }); return l; }, write, [](int n) { return String(sample::curveName(n)); }, false));
            else if (p.unit == U::Seconds) d.push_back(number("dsp" + String(id), p.label, read, p.min, p.max, write, show, [](const String& t) -> std::optional<int> { if (!t.containsAnyOf("0123456789")) return {}; return roundToInt(t.replaceCharacter(',', '.').getDoubleValue() * (t.containsIgnoreCase("ms") ? 1 : 1000)); }));
            else d.push_back(number("dsp" + String(id), p.label, read, p.min, p.max, write, show));
        }
        std::vector<Cards::Card> cards{ { "Function", c } }; if (!d.empty()) cards.push_back({ "Values", d });
        if (info.second) {
            auto x = choice("dsp2", "Sound", [&s] { return s.process.source ? s.process.clip ? -1 : 0 : -2; }, [&s] { std::vector<Option> l; if (s.process.copied) l.push_back({ -1, "What you copied", "", false }); for (auto& e : s.cells.objects(Sample_)) if (e.value >= 200 || e.value >= 100000) l.push_back(e); return l; }, [&s](int n) { second(s, n); }, [&s](int) { return s.process.source ? u8(s.process.name) : String("Choose"); }); std::vector<Cell> e{ x };
            if (q.source) { double r2 = q.source->rate; int n = int(q.source->channels[0].size()); auto t2 = [r2](int i) { return String(i / r2, 3) + "s"; }; auto p2 = [r2](const String& t) -> std::optional<int> { if (!t.containsAnyOf("0123456789")) return {}; return roundToInt(t.replaceCharacter(',', '.').getDoubleValue() * r2); }; e.push_back(number("dsp2a", "Start", [&s] { return s.process.source->first; }, 0, n - 1, [&s](int i) { auto& y = *s.process.source; y.first = i; y.last = jmax(y.last, i); s.repaint(); }, t2, p2)); e.push_back(number("dsp2b", "End", [&s] { return s.process.source->last; }, 0, n - 1, [&s](int i) { auto& y = *s.process.source; y.last = i; y.first = jmin(y.first, i); s.repaint(); }, t2, p2)); if (f == sample::Dsp::MixBeat || f == sample::Dsp::Replicate) e.push_back(number("dsp2c", "Later each time", [&s] { return s.process.source->step; }, -n, n, [&s](int i) { s.process.source->step = i; s.repaint(); }, t2, p2)); }
            cards.push_back({ "Second sound", e });
        }
        auto k = cardsOf(s, cards, 320); auto* k2 = k.get(); stack(std::move(k), [k2](int x) { return k2->heightFor(x); });
        auto run = [&s, get](sample::Dsp fn, const char* label) { try { auto& y = s.process; if (auto x = get()) { double r0 = sample::view(*x, s.sound).rate; auto before = sample::view(*x, s.sound).frames; auto r = sample::process(x, s.sound, fn, y.from, y.to, y.values[int(fn)], y.source.get()); auto a = sample::view(*r, s.sound); if (fn == sample::Dsp::Resample && a.rate != r0) y.values[int(fn)].erase("rate"); if (y.to >= before - 1 || y.to >= a.frames) y.to = a.frames - 1; y.from = jmin(y.from, y.to); s.session().edit(r, label); s.refresh(true); s.say(String(label) + " is done. Undo takes it back, and Compare plays the saved sample."); } } catch (const std::exception& e) { s.say(u8(e.what())); } };
        auto copy = [&s, get] { if (auto x = get()) { s.process.copied = x; auto y = std::make_shared<sample::Second>(sample::soundOf(*x, s.sound)); y->first = s.process.from; y->last = s.process.to; clip() = y; second(s, -1); s.say("The range is copied. Mix, Insert and the beat functions can use it."); } };
        bool can = !info.second || q.source; stack(std::make_unique<Buttons>(std::vector<Buttons::Item>{ { "Apply", [run, f, &info] { run(f, info.name); }, false, can, "Changes the sample. You can undo it." }, { "Copy", copy, false, true, "Keeps the range as the second sound." }, { "Cut", [copy, run] { copy(); run(sample::Dsp::Delete, "Cut"); }, false, true, "Copies the range and takes it out." }, { "Paste", [run] { run(sample::Dsp::Insert, "Paste"); }, false, q.source != nullptr, "Puts the second sound in at the start of the range." } }, info.hint), [](int) { return 28; }); if (s.range) s.range(v.root, v.root);
    }
private:
    static std::shared_ptr<sample::Second>& clip() { static std::shared_ptr<sample::Second> c; return c; }
    static void second(Screen& s, int n) {
        auto& q = s.process; try {
            if (n == -1) { if (!clip()) return; q.source = std::make_shared<sample::Second>(*clip()); q.clip = true; q.name = "Copied range"; }
            else { library::Ref r{ s.session().ref().bank, makeHash(n, Sample_) }; ObjectPtr o = n < 100000 ? s.session().get()->at(r.hash) : nullptr; if (!o) { if (n >= 100000) r = s.cells.far(n); auto all = s.p.library().objects(r.bank); if (all.count(r.hash)) o = all.at(r.hash); } auto x = as<Sample>(o); if (!x) throw Error("This sample is not in the library."); if (auto why = sample::whyNotEditable(*x, 0); !why.empty()) throw Error(why); q.source = std::make_shared<sample::Second>(sample::soundOf(*x, 0)); q.clip = false; q.name = x->name; }
            s.refresh(true);
        } catch (const std::exception& e) { s.say(u8(e.what())); }
    }
};
// ---------------------------------------------------------------- Quick Access
/** ten sounds, as the number buttons of the K2000. One click plays one */
class QuickPage : public Stack {
public:
    explicit QuickPage(Screen& s) : Stack(s) {
        auto get = [&s] { return as<QuickBank>(s.object()); }; auto o = get(); auto pad = std::make_unique<Pad>(s); auto* p = pad.get(); stack(std::move(pad), [p](int) { return p->height(); });
        int n = s.session().entry(); auto name = [&s](int h) { return h ? String(hashID(h)) + " " + s.cells.objectName(hashType(h), hashID(h)) : String("Empty"); };
        auto use = [&s, get, n](int type) { return [&s, get, n, type](int v) { s.cells.useObject(type, v, [&s, get, n, type](int id) { if (auto q = get()) { s.session().edit(q->withEntry(n, id ? makeHash(id, type) : 0), "Quick Access Entry"); s.session().setEntry(n); } }); }; };
        auto one = [&](const char* id, const char* label, int type) { return choice(id, label, [get, n, type] { auto q = get(); int h = q ? q->entry(n) : 0; return h && hashType(h) == type ? hashID(h) : -1; }, [&s, type] { return s.cells.objects(type); }, use(type), [name, type](int v) { return v < 0 ? String("Choose") : name(makeHash(v, type)); }); };
        auto c = cardsOf(s, { { "Entry " + String(n), { one("qprog", "Program", Program_), one("qsetup", "Setup", Setup_) } } }, 420); auto* c2 = c.get(); stack(std::move(c), [c2](int w) { return c2->heightFor(jmin(w, 640)); }); int h = o->entry(n);
        stack(std::make_unique<Buttons>(std::vector<Buttons::Item>{ { "Edit This Sound", [&s, h] { library::Ref r{ s.session().ref().bank, h }; try { if (!s.session().get()->at(h)) s.session().bring(r); } catch (const std::exception&) {} s.session().enter(h); }, false, h && (s.session().get()->at(h) || s.p.library().entry({ s.session().ref().bank, h })), "Built-in sounds cannot be edited here. Open them in the library." }, { "Clear Entry", [&s, get, n] { if (auto q = get()) s.session().edit(q->withEntry(n, 0), "Clear Entry"); }, false, h != 0 } }, "The number keys 0 to 9 of your computer choose an entry, too."), [](int) { return 28; });
    }
private:
    struct Pad : Component {
        explicit Pad(Screen& s) : s_(s) { for (int i = 0; i < 10; ++i) { auto b = std::make_unique<ScreenButton>(); auto q = as<QuickBank>(s.object()); int h = q->entry(i); b->setButtonText(String(i) + "  " + (h ? s.cells.objectName(hashType(h), hashID(h)) : String("-"))); b->setTooltip(h ? String(hashType(h) == Setup_ ? "Setup " : "Program ") + String(hashID(h)) : String("Empty")); b->setToggleState(s.session().entry() == i, dontSendNotification); b->onClick = [&s, i] { s.session().setEntry(i); }; addAndMakeVisible(*b); keys_.push_back(std::move(b)); } }
        int height() const { return 4 * 56 - 8; } void resized() override { for (int i = 0; i < 10; ++i) { int row = i ? (9 - i) / 3 : 3, col = i ? (i - 1) % 3 : 1, w = (getWidth() - 16) / 3; keys_[size_t(i)]->setBounds(col * (w + 8), row * 56, w, 48); } }
        Screen& s_; std::vector<std::unique_ptr<ScreenButton>> keys_;
    };
};
// ---------------------------------------------------------------- effect
class EffectPage : public Stack {
public:
    explicit EffectPage(Screen& s) : Stack(s) {
        auto get = [&s] { return as<Plain>(s.object()); }; auto o = get(); int type = effect::type(*o); std::vector<Cards::Card> v{ { "Effect", {} } };
        v[0].cells.push_back(choice("fxtype", "Type", [get] { auto q = get(); return q ? effect::type(*q) : 1; }, [] { std::vector<Option> l; for (int i = 1; i <= effect::Types; ++i) l.push_back({ i, u8(effect::typeName(i)), "", false }); return l; }, [&s, get](int t) { if (auto q = get()) s.session().edit(effect::setType(q, t), "Effect Type"); }, [](int t) { return u8(effect::typeName(t)); }));
        for (auto& f : effect::fields(type)) {
            auto id = "fx" + String(f.index); auto read = [get, f, type] { auto q = get(); return q && effect::type(*q) == type ? effect::get(*q, f) : 0; }; auto write = [&s, get, f, type, id](int n) { auto q = get(); if (q && effect::type(*q) == type) if (auto x = effect::set(q, f, n); x != q) s.session().edit(x, f.label, id.toStdString()); }; auto show = [get, f](int n) { auto q = get(); return q ? u8(effect::text(*q, f, n)) : String(); };
            Cell c = f.list() ? choice(id, u8(f.label), read, [show, f] { std::vector<Option> l; for (int i = 0; i <= effect::maximum(f); ++i) l.push_back({ i, show(i), "", false }); return l; }, write, show, false) : number(id, u8(f.label), read, 0, effect::maximum(f), write, show, [get, f](const String& t) -> std::optional<int> { auto q = get(); if (!q) return {}; return effect::parse(*q, f, t.toStdString()); });
            if (v.back().title != u8(f.group)) v.push_back({ u8(f.group), {} }); v.back().cells.push_back(std::move(c));
        }
        auto c = cardsOf(s, v, 320); auto* c2 = c.get(); stack(std::move(c), [c2](int w) { return c2->heightFor(w); });
        if (type == 1) stack(std::make_unique<Buttons>(std::vector<Buttons::Item>{}, "This type does not change the sound."), [](int) { return 28; });
        else if (s.session().get()->path.size() < 2) stack(std::make_unique<Buttons>(std::vector<Buttons::Item>{}, "The keyboard plays a simple sound with half of this effect. Wet/dry is a value of each program."), [](int) { return 28; });
    }
};
// ---------------------------------------------------------------- for every object
class Heading : public Component { public: explicit Heading(String t) : t_(std::move(t)) {} void paint(Graphics& g) override { auto& s = screen(); g.setColour(s.head); g.fillRect(getLocalBounds()); text(g, t_.toUpperCase(), getLocalBounds().toFloat().reduced(12, 0), 12, s.headText); } private: String t_; };
class ActionsPage : public Stack {
public:
    explicit ActionsPage(Screen& s) : Stack(s) {
        auto o = s.object(); auto e = std::make_unique<look::ScreenEditor>(); auto* ed = e.get(); ed->setText(u8(o->name), false); ed->setJustification(J::centredLeft); ed->setInputRestrictions(16); ed->setTitle("Name");
        auto take = [&s, ed, h = o->hash] { auto x = s.object(); auto n = cleanName(ed->getText().toStdString()); if (x && x->hash == h && !n.empty() && n != x->name) s.session().edit(x->withName(n), "Name", "name"); }; ed->onReturnKey = take; ed->onFocusLost = take;
        auto part = [&](const String& t, std::vector<Buttons::Item> b) { stack(std::make_unique<Heading>(t), [](int) { return 26; }, 8); stack(std::make_unique<Buttons>(std::move(b)), [](int) { return 28; }, 16); }; stack(std::make_unique<Heading>("Name"), [](int) { return 26; }, 8); struct Name : Component { std::unique_ptr<Component> c; void resized() override { c->setBounds(getLocalBounds().withWidth(300)); } }; auto n = std::make_unique<Name>(); n->c = std::move(e); n->addAndMakeVisible(*n->c); stack(std::move(n), [](int) { return 30; }, 16);
        auto a = [&s](const char* t) { return [&s, t] { s.action(t); }; }; part("Library", { { "Save", a("save") }, { "Save a Copy", a("save-copy") }, { "Go Back to Saved", a("revert"), false, s.session().modified() }, { "Delete From Library", a("delete") } });
        part("Files", { { "Export for K2000 (.krz)", a("export-krz") }, { "Export WAV", a("export-wav"), false, as<Sample>(o) != nullptr } });
        auto snap = s.session().get(); String used; int count = 0; for (int h : dependantsRecursive(snap->objects, o->hash)) if (auto x = snap->at(h)) { if (++count <= 12) used << (used.isEmpty() ? "" : ", ") << u8(x->name); } std::vector<Buttons::Item> uses; for (int h : dependantsRecursive(snap->objects, o->hash)) if (uses.size() < 8) if (auto x = snap->at(h)) uses.push_back({ u8(x->name), [&s, h] { s.session().enter(h); } }); if (!uses.empty()) part("Uses " + String(count) + (count == 1 ? " object" : " objects"), std::move(uses));
    }
};
class NotesPage : public Page {
public:
    explicit NotesPage(Screen& s) : Page(s), ref_{ s.session().ref().bank, s.object()->hash } {
        mark_ = s.p.library().mark(ref_); note_.setMultiLine(true); note_.setReturnKeyStartsNewLine(true); note_.setJustification(J::topLeft); note_.setIndents(8, 8); note_.setSelectAllWhenFocused(false); note_.setText(u8(mark_.note), false); note_.setTextToShowWhenEmpty("Write a note", screen_().mut); addAndMakeVisible(note_); addAndMakeVisible(tag_); addAndMakeVisible(add_); tag_.setTextToShowWhenEmpty("New tag", screen_().mut); tag_.setJustification(J::centredLeft);
        note_.onFocusLost = [this] { keep(); }; add_.onClick = [this] { auto t = tag_.getText().trim().toStdString(); if (!t.empty() && std::find(mark_.tags.begin(), mark_.tags.end(), t) == mark_.tags.end()) mark_.tags.push_back(t); tag_.clear(); keep(); tags(); }; tag_.onReturnKey = add_.onClick; tags();
    }
    ~NotesPage() override { keep(); }
    int heightFor(int) override { return 420; }
    void resized() override { auto r = getLocalBounds().withTrimmedTop(34); int x = 0; auto t = r.removeFromTop(28); for (auto& b : list_) { int w = b->bestWidth() + 6; b->setBounds(x, t.getY(), w, 28); x += w + 6; } r.removeFromTop(8); auto a = r.removeFromTop(28); tag_.setBounds(a.removeFromLeft(220)); a.removeFromLeft(6); add_.setBounds(a.removeFromLeft(90)); r.removeFromTop(44); note_.setBounds(r.withHeight(jmin(240, r.getHeight()))); }
    void paint(Graphics& g) override { auto& s = screen_(); for (auto [y, t] : { std::pair{ 0, "TAGS" }, { 108, "NOTE" } }) { g.setColour(s.head); g.fillRect(0, y, getWidth(), 26); text(g, t, { 12, float(y), 200, 26 }, 12, s.headText); } if (list_.empty()) text(g, "No tags yet. The library search also finds tags.", { 0, 34, float(getWidth()), 28 }, 12, s.mut); }
private:
    static const look::Scheme& screen_() { return look::screen(); }
    void keep() { mark_.note = note_.getText().toStdString(); auto now = screen.p.library().mark(ref_); if (now.note != mark_.note || now.tags != mark_.tags) { mark_.favorite = now.favorite; try { screen.p.library().setMark(ref_, mark_); if (screen.action) screen.action("marks"); } catch (const std::exception&) {} } }
    void tags() { list_.clear(); for (auto& t : mark_.tags) { auto b = std::make_unique<ScreenButton>(u8(t) + " x"); b->setTooltip("Remove this tag"); b->onClick = [this, t] { mark_.tags.erase(std::remove(mark_.tags.begin(), mark_.tags.end(), t), mark_.tags.end()); keep(); screen.later([safe = SafePointer<NotesPage>(this)] { if (safe) safe->tags(); }); }; addAndMakeVisible(*b); list_.push_back(std::move(b)); } resized(); repaint(); }
    library::Ref ref_; library::Mark mark_; look::ScreenEditor note_, tag_; ScreenButton add_{ "Add Tag" }; std::vector<std::unique_ptr<ScreenButton>> list_;
};
}
std::unique_ptr<Page> keymapPage(Screen& s) { return std::make_unique<KeymapPage>(s); } std::unique_ptr<Page> setupPage(Screen& s) { return std::make_unique<SetupPage>(s); } std::unique_ptr<Page> samplePage(Screen& s) { return std::make_unique<SamplePage>(s); }
std::unique_ptr<Page> quickPage(Screen& s) { return std::make_unique<QuickPage>(s); }
std::unique_ptr<Page> processPage(Screen& s) { return std::make_unique<ProcessPage>(s); }
std::unique_ptr<Page> effectPage(Screen& s) { return std::make_unique<EffectPage>(s); }
std::vector<Buttons::Item> effectButtons(Screen& s, int stored, std::function<void(int)> use) {
    std::vector<Buttons::Item> b; int h = prog::effectHash(stored); auto& se = s.session(); auto add = [&s, use](ObjectPtr o) { auto& ss = s.session(); try { int own = ss.freeHash(Effect_); ss.edit(o->withHash(own), "New Effect", "newfx"); use(own & 255); ss.enter(own); } catch (const std::exception& e) { s.say(u8(e.what())); } };
    if (stored && se.get()->at(h)) b.push_back({ "Edit This Effect", [&s, h] { s.session().enter(h); } });
    else { library::Ref r{ library::RomKeymaps, h }; b.push_back({ "Edit a Copy", [&s, r, add] { if (auto o = s.p.library().objects(r.bank); o.count(r.hash)) add(o.at(r.hash)); }, false, stored && bool(s.p.library().entry(r)), "The built-in effects cannot be changed, so this makes a copy in this bank." }); }
    b.push_back({ "New Effect", [add] { add(effect::newEffect(prog::effectHash(48), "New Effect")); } }); return b;
}
std::unique_ptr<Page> actionsPage(Screen& s) { return std::make_unique<ActionsPage>(s); } std::unique_ptr<Page> notesPage(Screen& s) { return std::make_unique<NotesPage>(s); }
}
