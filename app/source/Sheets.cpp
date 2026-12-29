// The pages over the screen: settings, copying between banks, and the display of the original system.
#include "Window.h"
using namespace juce; using namespace kv; using look::ScreenButton; using J = Justification;
static String u8(const std::string& s) { return String::fromUTF8(s.c_str()); }
namespace {
class SettingsSheet : public Sheet {
public:
    SettingsSheet(K2VastProcessor& p, std::function<void()> c, std::function<void(const String&)> a) : Sheet("Settings", std::move(c)), p_(p) {
        add("K2000 ROM files", [this] { auto f = p_.romFolder(); return f == File() ? String("Not chosen") : f.getFullPathName(); }, "Choose Folder", [a] { a("roms"); }); add("", [this] { auto s = p_.host().status(); using S = player::Host::State; return s.state == S::Ready || s.state == S::Loading ? String("The K2000 system runs.") : u8(s.text); });
        add("Library folder", [this] { return p_.libraryFolder().getFullPathName(); }, "Change Folder", [a] { a("library-folder"); }); add("", [this] { return p_.shared().ready() ? String(int(p_.library().banks().size())) + (p_.library().banks().size() == 1 ? " bank, " : " banks, ") + String(int(p_.library().count())) + " objects" : String("Reading the library"); });
        if (p.isStandalone()) add("Audio and MIDI", [] { return String("Sound output, buffer size and MIDI keyboards"); }, "Open", [a] { a("audio"); }); add("Level boost", [this] { return p_.boost().getCurrentValueAsText(); }, "Change", [this] { auto& b = p_.boost(); int n = roundToInt(b.getValue() * 3); b.setValueNotifyingHost(float((n + 1) % 4) / 3); });
        add("Tuning and response", [this] { return p_.response() == player::Response() ? String("Standard") : String("Changed"); }, "Open", [a] { a("tuning"); });
        add("Computer keyboard", [] { return String("A to ; play notes, Z and X change the octave."); }); add("Version", [] { return String("K2VAST ") + K2VAST_VERSION + ". Free software, AGPL-3.0. Engine: K2000 Reborn by Anthony C. Bartman."; });
    }
    void refresh() override { repaint(); } void lay(Rectangle<int> r) override { area_ = r; int y = r.getY(); for (auto& x : rows_) { x.y = y; if (x.button) x.button->setBounds(r.getRight() - 150, y + 5, 150, 28); y += 38; } }
    void paint(Graphics& g) override { Sheet::paint(g); auto& s = look::screen(); for (auto& x : rows_) { look::text(g, x.name, { float(area_.getX()), float(x.y), 200, 38 }, 14, s.text); look::text(g, x.value(), { float(area_.getX() + 210), float(x.y), float(area_.getWidth() - 370), 38 }, 14, s.text); if (x.name.isNotEmpty() && x.y > area_.getY()) { g.setColour(s.track); g.fillRect(area_.getX(), x.y, area_.getWidth(), 1); } } }
private:
    struct Row { String name; std::function<String()> value; std::unique_ptr<ScreenButton> button; int y = 0; }; void add(const String& n, std::function<String()> v, const String& b = {}, std::function<void()> f = {}) { Row r{ n, std::move(v), nullptr, 0 }; if (b.isNotEmpty()) { r.button = std::make_unique<ScreenButton>(b); r.button->onClick = [this, f] { f(); repaint(); }; addAndMakeVisible(*r.button); } rows_.push_back(std::move(r)); }
    K2VastProcessor& p_; std::vector<Row> rows_; Rectangle<int> area_;
};
/** the objects of one bank */
class BankList : public Component, private ListBoxModel {
public:
    BankList(K2VastProcessor& p, int first) : p_(p) { addAndMakeVisible(choose_); choose_.place = J::centredLeft; choose_.onClick = [this] { PopupMenu m; auto l = p_.library().banks(); for (auto& b : l) m.addItem(u8(b.path), true, b.path == bank, [this, n = b.path] { bank = n; refresh(); }); m.showMenuAsync(PopupMenu::Options().withTargetComponent(choose_).withParentComponent(getTopLevelComponent())); };
        addAndMakeVisible(list_); list_.setModel(this); list_.setMultipleSelectionEnabled(true); list_.setRowHeight(24); auto l = p.library().banks(); if (!l.empty()) bank = l[size_t(jmin(first, int(l.size()) - 1))].path; list_.getVerticalScrollBar().getProperties().set("screen", true); refresh(); }
    void refresh() { auto b = p_.library().bank(bank); entries_ = b ? b->entries : std::vector<library::Entry>(); choose_.setButtonText(b ? u8(bank) : String("Choose a bank")); list_.deselectAllRows(); list_.updateContent(); list_.repaint(); }
    std::vector<int> selected() const { std::vector<int> v; auto s = list_.getSelectedRows(); for (int i = 0; i < s.size(); ++i) if (isPositiveAndBelow(s[i], int(entries_.size()))) v.push_back(entries_[size_t(s[i])].hash); return v; } std::string bank;
    void resized() override { auto r = getLocalBounds(); choose_.setBounds(r.removeFromTop(28)); r.removeFromTop(6); list_.setBounds(r.reduced(1)); } void paint(Graphics& g) override { g.setColour(look::screen().line); g.drawRect(getLocalBounds().withTrimmedTop(34), 1); list_.setColour(ListBox::backgroundColourId, look::screen().bg); }
private:
    int getNumRows() override { return int(entries_.size()); } void paintListBoxItem(int i, Graphics& g, int w, int h, bool on) override { if (!isPositiveAndBelow(i, getNumRows())) return; auto& s = look::screen(); auto& e = entries_[size_t(i)]; if (on) { g.setColour(s.on); g.fillRect(0, 0, w, h); } auto c = on ? s.onText : s.text; Rectangle<float> r(8, 0, float(w - 16), float(h)); look::text(g, String(typeName(e.hash)).substring(0, 4), r, 14, c); look::text(g, String(e.id()), r.withTrimmedLeft(50), 14, c); look::text(g, u8(e.name), r.withTrimmedLeft(90), 14, c); }
    K2VastProcessor& p_; ScreenButton choose_; ListBox list_; std::vector<library::Entry> entries_;
};
class CopySheet : public Sheet {
public:
    CopySheet(K2VastProcessor& p, std::function<void()> c, std::function<void(const String&)> say) : Sheet("Copy Between Files", std::move(c)), p_(p), say_(std::move(say)), a_(p, 0), b_(p, 1) {
        for (Component* x : std::initializer_list<Component*>{ &a_, &b_, &right_, &left_, &remove_ }) addAndMakeVisible(x); right_.onClick = [this] { copy(a_, b_); }; left_.onClick = [this] { copy(b_, a_); }; remove_.setTooltip("Deletes the selected objects from their banks.");
        remove_.onClick = [this] { int n = int(a_.selected().size() + b_.selected().size()); if (!n) return; if (!sure_) { sure_ = true; remove_.setButtonText("Really Delete " + String(n) + "?"); Timer::callAfterDelay(4000, [s = SafePointer<CopySheet>(this)] { if (s) { s->sure_ = false; s->remove_.setButtonText("Delete"); } }); return; } sure_ = false; remove_.setButtonText("Delete"); try { for (auto* x : { &a_, &b_ }) if (auto v = x->selected(); !v.empty()) p_.library().remove(x->bank, v); say_(String(n) + " deleted."); } catch (const std::exception& e) { say_(u8(e.what())); } refresh(); };
    }
    void refresh() override { a_.refresh(); b_.refresh(); } void lay(Rectangle<int> r) override { auto m = r.withSizeKeepingCentre(170, r.getHeight()); a_.setBounds(r.withRight(m.getX())); b_.setBounds(r.withLeft(m.getRight())); m = m.reduced(12, 0).withTrimmedTop(80); for (auto* x : { &right_, &left_, &remove_ }) { x->setBounds(m.removeFromTop(30)); m.removeFromTop(10); } }
private:
    void copy(BankList& f, BankList& t) { auto v = f.selected(); if (v.empty() || f.bank == t.bank) { say_(v.empty() ? "Select what to copy first." : "Choose two different banks."); return; } try { std::sort(v.begin(), v.end(), [](int x, int y) { return hashType(x) != hashType(y) ? hashType(x) < hashType(y) : x < y; }); for (int h : v) { library::Ref r{ f.bank, h }; auto all = p_.library().withNeeds(r); p_.library().add(t.bank, all.at(h), all); } say_(String(int(v.size())) + " copied to " + u8(t.bank) + ", with all that they need."); } catch (const std::exception& e) { say_(u8(e.what())); } refresh(); }
    K2VastProcessor& p_; std::function<void(const String&)> say_; BankList a_, b_; ScreenButton right_{ "Copy >" }, left_{ "< Copy" }, remove_{ "Delete" }; bool sure_ = false;
};
/** The display of the K2000 system itself. For its own pages, such as Master and MIDI. What is changed here is not in the library. */
class OriginalSheet : public Sheet {
public:
    OriginalSheet(K2VastProcessor& p, std::function<void()> c) : Sheet("Original K2000 System", std::move(c)), p_(p) {
        for (int i = 0; i < 6; ++i) soft_.push_back(make("", 0x22 + i)); for (auto [n, k] : { std::pair{ "Program", 0x40 }, { "Setup", 0x41 }, { "QuickAccess", 0x42 }, { "Effects", 0x47 }, { "MIDI", 0x44 }, { "Master", 0x43 } }) mode_.push_back(make(n, k)); for (auto [n, k] : { std::pair{ "Edit", 0x20 }, { "Exit", 0x21 }, { "Up", 0x10 }, { "Down", 0x11 }, { "Left", 0x12 }, { "Right", 0x13 }, { "Chan-", 0x15 }, { "Chan+", 0x14 }, { "-", 0x17 }, { "+", 0x16 } }) move_.push_back(make(n, k)); for (auto [n, k] : { std::pair{ "7", 7 }, { "8", 8 }, { "9", 9 }, { "Cancel", 12 }, { "4", 4 }, { "5", 5 }, { "6", 6 }, { "Clear", 11 }, { "1", 1 }, { "2", 2 }, { "3", 3 }, { "Enter", 13 }, { "+/-", 10 }, { "0", 0 } }) digit_.push_back(make(n, k)); }
    void refresh() override { player::Screen s; if (p_.host().screen(s)) { picture_ = s; repaint(); } }
    void lay(Rectangle<int> r) override { auto t = r.withHeight(4 * 64 + 16).withWidth(4 * 240 + 16); int zoom = jmax(1, jmin((r.getWidth() - 16) / 240, 4)); t = Rectangle<int>(240 * zoom + 16, 64 * zoom + 16).withPosition(r.getCentreX() - 120 * zoom - 8, r.getY()); lcd_ = t.reduced(8); auto s = Rectangle<int>(lcd_.getX(), t.getBottom() + 6, lcd_.getWidth(), 26); for (size_t i = 0; i < 6; ++i) soft_[i]->setBounds(s.getX() + int(i) * s.getWidth() / 6 + 4, s.getY(), s.getWidth() / 6 - 8, 26); int y = s.getBottom() + 16; auto grid = [&](auto& l, int x, int n, int w) { for (size_t i = 0; i < l.size(); ++i) l[i]->setBounds(x + int(i) % n * (w + 6), y + int(i) / n * 34, w, 28); }; int x = t.getCentreX() - 420; grid(mode_, x, 2, 124); grid(move_, x + 290, 2, 90); grid(digit_, x + 510, 4, 76); }
    void paint(Graphics& g) override { Sheet::paint(g); auto& s = look::screen(); g.setColour(s.line); g.drawRect(lcd_.expanded(8), 1); if (picture_.pixels.empty()) { look::text(g, "The display shows here when the ROM files are found.", lcd_.toFloat(), 14, s.mut, J::centred); return; } float z = float(lcd_.getWidth()) / 240; RectangleList<float> dots; for (int y = 0; y < 64; ++y) for (int x = 0; x < 240; ++x) if (size_t i = size_t(y * 30 + x / 8); i < picture_.pixels.size() && picture_.pixels[i] >> (7 - x % 8) & 1) dots.addWithoutMerging({ float(lcd_.getX()) + float(x) * z, float(lcd_.getY()) + float(y) * z, z - .4f, z - .4f }); g.setColour(s.text); g.fillRectList(dots); }
private:
    std::unique_ptr<ScreenButton> make(const String& n, int code) { auto b = std::make_unique<ScreenButton>(n); b->onStateChange = [this, code, q = b.get(), down = std::make_shared<bool>(false)] { if (q->isDown() != *down) { *down = q->isDown(); p_.host().button(code, *down); } }; addAndMakeVisible(*b); return b; }
    K2VastProcessor& p_; player::Screen picture_; Rectangle<int> lcd_; std::vector<std::unique_ptr<ScreenButton>> soft_, mode_, move_, digit_;
};
/** what a K2000 has in Master and MIDI mode, with its editors for intonation tables, velocity maps and pressure maps */
class TuningSheet : public Sheet {
public:
    TuningSheet(K2VastProcessor& p, ui::Screen& s, std::function<void()> c) : Sheet("Tuning and Response", std::move(c)), p_(p) {
        using R = player::Response; static const char* notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; static const char* levels[] = { "ppp to", "pp to", "p to", "mp to", "mf to", "f to", "ff to", "fff to" };
        auto cell = [this](const String& id, const String& n, int lo, int hi, std::function<int&(R&)> at, const String& unit) { ui::Cell x; x.id = id; x.label = x.brief = n; x.get = [this, at] { auto r = p_.response(); return at(r); }; x.limits = [lo, hi] { return std::pair{ lo, hi }; }; x.set = [this, at, lo, hi](int v) { auto r = p_.response(); at(r) = jlimit(lo, hi, v); p_.setResponse(r); repaint(); }; x.text = [unit](int v) { return String(v) + unit; }; x.parse = [lo, hi](const String& t) -> std::optional<int> { if (!t.containsAnyOf("0123456789")) return {}; return jlimit(lo, hi, t.getIntValue()); }; return x; };
        std::vector<ui::Cell> all{ cell("tune", "Tune", -100, 100, [](R& r) -> int& { return r.tune; }, "ct"), cell("transpose", "Transpose", -60, 60, [](R& r) -> int& { return r.transpose; }, "ST"), cell("key", "Key", 0, 11, [](R& r) -> int& { return r.key; }, "") }, ton, vel, pre;
        all[2].text = [](int v) { return String(notes[jlimit(0, 11, v)]); }; all[2].parse = [](const String& t) -> std::optional<int> { for (int i = 11; i >= 0; --i) if (t.trim().equalsIgnoreCase(notes[i])) return i; return {}; };
        for (size_t i = 0; i < 12; ++i) ton.push_back(cell("ct" + String(int(i)), String(int(i) + 1) + " " + notes[i], -100, 100, [i](R& r) -> int& { return r.cents[i]; }, "ct"));
        for (size_t i = 0; i < 8; ++i) { vel.push_back(cell("v" + String(int(i)), levels[i], 0, 127, [i](R& r) -> int& { return r.velocity[i]; }, "")); pre.push_back(cell("p" + String(int(i)), levels[i], 0, 127, [i](R& r) -> int& { return r.pressure[i]; }, "")); }
        for (auto* l : { &vel, &pre }) for (size_t i = 0; i < 8; ++i) { bool isV = l == &vel; (*l)[i].set = [this, i, isV](int v) { auto r = p_.response(); auto& m = isV ? r.velocity : r.pressure; m[i] = v; for (size_t k = 0; k < 8; ++k) m[k] = k < i ? jmin(m[k], v) : k > i ? jmax(m[k], v) : v; p_.setResponse(r); repaint(); }; }
        cards_ = std::make_unique<ui::Cards>(s, std::vector<ui::Cards::Card>{ { "All sounds", all }, { "Velocity", vel }, { "Pressure", pre }, { "Intonation (from the key)", ton } }, 250); addAndMakeVisible(*cards_);
        auto cents = [this](const char* n, std::array<double, 12> ratio) { button(n, [this, ratio] { auto r = p_.response(); for (size_t i = 0; i < 12; ++i) r.cents[i] = roundToInt(1200 * std::log2(ratio[i]) - 100. * double(i)); p_.setResponse(r); }); };
        std::array<double, 12> equal{}, mean{}; for (size_t i = 0; i < 12; ++i) { equal[i] = std::pow(2., double(i) / 12); int fifths = (int(i) * 7) % 12; if (fifths > 8) fifths -= 12; double f = fifths * std::log2(std::pow(5., .25)); mean[i] = std::pow(2., f - std::floor(f)); }
        cents("Equal", equal); cents("Just", { 1, 16 / 15., 9 / 8., 6 / 5., 5 / 4., 4 / 3., 45 / 32., 3 / 2., 8 / 5., 5 / 3., 9 / 5., 15 / 8. }); cents("Pythagorean", { 1, 256 / 243., 9 / 8., 32 / 27., 81 / 64., 4 / 3., 729 / 512., 3 / 2., 128 / 81., 27 / 16., 16 / 9., 243 / 128. }); cents("Meantone", mean);
        auto curve = [this](const char* n, double power) { button(n, [this, power] { auto r = p_.response(); for (size_t i = 0; i < 8; ++i) r.velocity[i] = i == 7 ? 127 : roundToInt(127 * std::pow(double(i + 1) / 8, power)); if (power == 1) r.velocity = R::Linear; p_.setResponse(r); }); }; curve("Velocity: Light", 1.5); curve("Normal", 1); curve("Heavy", .67); button("Everything Standard", [this] { p_.setResponse({}); });
    }
    void lay(Rectangle<int> r) override { auto b = r.removeFromTop(28); int x = b.getX(); for (auto& k : buttons_) { int w = k->bestWidth(); k->setBounds(x, b.getY(), w, 28); x += w + 6; } r.removeFromTop(12); cards_->setBounds(r.withHeight(jmin(r.getHeight(), cards_->heightFor(r.getWidth())))); }
private:
    void button(const String& n, std::function<void()> f) { auto b = std::make_unique<ScreenButton>(n); b->onClick = [this, f] { f(); repaint(); }; addAndMakeVisible(*b); buttons_.push_back(std::move(b)); }
    K2VastProcessor& p_; std::unique_ptr<ui::Cards> cards_; std::vector<std::unique_ptr<ScreenButton>> buttons_;
};
/** the other settings of Master and MIDI mode that mean something in a synth without a disk and without a MIDI output */
class MasterSheet : public Sheet {
public:
    MasterSheet(K2VastProcessor& p, ui::Screen& s, std::function<void()> c) : Sheet("Master and MIDI", std::move(c)), p_(p) {
        auto pick = [this](const String& n, std::initializer_list<const char*> l, int start = 0) { ui::Cell x; x.id = x.label = x.brief = n; auto v = std::make_shared<int>(start); std::vector<String> names(l.begin(), l.end()); x.get = [v] { return *v; }; x.limits = [n = int(l.size())] { return std::pair{ 0, n - 1 }; }; x.set = [this, v](int k) { *v = k; repaint(); }; x.text = [names](int k) { return names[size_t(jlimit(0, int(names.size()) - 1, k))]; }; if (names[0] == "Off") { x.toggle = true; x.limits = [] { return std::pair{ 0, 1 }; }; x.text = [](int k) { return String(k ? "On" : "Off"); }; } else x.options = [names] { std::vector<look::Option> o; for (size_t i = 0; i < names.size(); ++i) o.push_back({ int(i), names[i], "", false }); return o; }; return x; };
        auto num = [this](const String& n, int start) { ui::Cell x; x.id = x.label = x.brief = n; auto v = std::make_shared<int>(start); x.get = [v] { return *v; }; x.limits = [] { return std::pair{ 0, 127 }; }; x.set = [this, v](int k) { *v = k; repaint(); }; x.text = [](int k) { return String(k); }; return x; };
        cards_ = std::make_unique<ui::Cards>(s, std::vector<ui::Cards::Card>{
            { "Outputs", { pick("Out A to Mix", { "Stereo", "Mono" }), pick("Out B to Mix", { "Stereo", "Mono" }), pick("Out A to effect", { "L+R", "L only" }) } },
            { "MIDI receive", { pick("Channel", { "All" }), pick("All notes off", { "Normal", "Ignore" }), pick("Bend smooth", { "Off", "On" }, 1), pick("Program change", { "Extended" }), pick("Bank select", { "Ctl 32" }) } },
            { "Channel", { num("Volume", 127), num("Pan", 64), pick("Out pair", { "Prog" }), pick("Out gain", { "Prog" }), pick("Volume lock", { "Off" }), pick("Pan lock", { "Off" }), pick("Program lock", { "Off" }) } },
            { "Controllers (in programs)", { pick("Mod wheel", { "MWheel" }), pick("Foot switch 1", { "Sustain" }), pick("Foot switch 2", { "SostPd" }), pick("Control pedal", { "Foot" }), pick("Data slider", { "Data" }), pick("Pressure", { "MPress" }) } } }, 250); addAndMakeVisible(*cards_);
        for (auto* n : { "Tuning and Response", "Everything Standard" }) { auto b = std::make_unique<ScreenButton>(n); addAndMakeVisible(*b); buttons_.push_back(std::move(b)); }
    }
    void lay(Rectangle<int> r) override { auto b = r.removeFromTop(28); int x = b.getX(); for (auto& k : buttons_) { int w = k->bestWidth(); k->setBounds(x, b.getY(), w, 28); x += w + 6; } r.removeFromTop(12); cards_->setBounds(r.withHeight(jmin(r.getHeight(), cards_->heightFor(r.getWidth())))); }
private:
    K2VastProcessor& p_; std::unique_ptr<ui::Cards> cards_; std::vector<std::unique_ptr<ScreenButton>> buttons_;
};
}
std::unique_ptr<Sheet> masterSheet(K2VastProcessor& p, ui::Screen& s, std::function<void()> c) { return std::make_unique<MasterSheet>(p, s, std::move(c)); }
std::unique_ptr<Sheet> tuningSheet(K2VastProcessor& p, ui::Screen& s, std::function<void()> c) { return std::make_unique<TuningSheet>(p, s, std::move(c)); }
std::unique_ptr<Sheet> settingsSheet(K2VastProcessor& p, std::function<void()> c, std::function<void(const String&)> a) { return std::make_unique<SettingsSheet>(p, std::move(c), std::move(a)); }
std::unique_ptr<Sheet> copySheet(K2VastProcessor& p, std::function<void()> c, std::function<void(const String&)> s) { return std::make_unique<CopySheet>(p, std::move(c), std::move(s)); }
std::unique_ptr<Sheet> originalSheet(K2VastProcessor& p, std::function<void()> c) { return std::make_unique<OriginalSheet>(p, std::move(c)); }
