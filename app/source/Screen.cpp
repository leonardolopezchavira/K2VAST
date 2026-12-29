#include "Screen.h"
#include "core/effect_edit.h"
#include "core/keymap_edit.h"
#include "core/program.h"
#include "core/setup_edit.h"

namespace ui {
using J = Justification; using namespace kv; using look::text; using look::screen;
static String u8(const std::string& s) { return String::fromUTF8(s.c_str()); }

String brief(const String& l) {
    static const std::map<String, String> m{ { "Key tracking", "KeyTrk" }, { "Velocity tracking", "VelTrk" }, { "Source 1", "Src1" }, { "Source 2", "Src2" }, { "Depth control", "DptCtl" }, { "Minimum depth", "MinDpt" }, { "Maximum depth", "MaxDpt" }, { "Transpose", "Xpose" } };
    auto i = m.find(l); return i == m.end() ? l : i->second;
}
// ---------------------------------------------------------------- cells
String Cells::objectName(int type, int id) const {
    if (id == 0 && type != Program_) return "None"; int h = makeHash(id, type); if (auto o = p.session().get()->at(h)) return u8(o->name);
    if (auto e = p.library().entry({ p.session().ref().bank, h })) return u8(e->name);
    std::string n = type == Keymap_ ? prog::romKeymapName(id) : type == Program_ ? setup::romProgramName(id) : ""; if (type == Sample_) { auto& r = keymap::romSamples(); auto i = r.find(id); if (i != r.end()) n = i->second; }
    return n.empty() ? "not found" : u8(n);
}
std::vector<Option> Cells::objects(int type) const {
    std::vector<Option> o; far_->clear(); auto own = p.session().ref().bank; std::set<int> there; if (type == Keymap_) o.push_back({ 0, "0 None", "", false });
    for (auto& e : p.session().choices(type)) { o.push_back({ e.id(), String(e.id()) + " " + u8(e.name), "This bank", false }); there.insert(e.id()); }
    auto rom = [&](int id, const std::string& n) { if (!n.empty() && !there.count(id)) o.push_back({ id, String(id) + " " + u8(n), "Built in", false }); };
    if (type == Keymap_) for (auto& [i, n] : prog::romKeymaps()) rom(i, n); else if (type == Sample_) for (auto& [i, n] : keymap::romSamples()) rom(i, n); else for (int i = 1; i < 1000; ++i) rom(i, setup::romProgramName(i));
    library::Query q; q.types = { type }; q.repeats = false; q.sort = library::Query::BankOrder;
    for (auto& f : p.library().find(q)) if (f.ref.bank != own && far_->size() < 20000) { o.push_back({ 100000 + int(far_->size()), u8(f.entry.name), u8(f.ref.bank), false }); far_->push_back(f.ref); }
    return o;
}
void Cells::useObject(int type, int v, const std::function<void(int)>& then) const {
    auto& s = p.session(); try {
        if (v >= 100000) { if (size_t(v - 100000) < far_->size()) then(hashID(s.bring((*far_)[size_t(v - 100000)]))); return; }
        int h = makeHash(v, type); library::Ref r{ s.ref().bank, h }; if (v && !s.get()->at(h) && p.library().entry(r)) s.bring(r); then(v);
    } catch (const std::exception& e) { DBG(e.what()); ignoreUnused(e); }
}
String Cells::effectName(int b) const {
    int id = prog::effectID(b); auto n = prog::romEffectName(b); if (auto o = p.session().get()->at(prog::effectHash(b))) n = o->name; else if (auto e = p.library().entry({ p.session().ref().bank, prog::effectHash(b) })) n = e->name; else if (auto e2 = p.library().entry({ library::RomKeymaps, prog::effectHash(b) }); e2 && n.empty()) n = e2->name;
    return String(id) + " " + (n.empty() ? String("not found") : u8(n));
}
std::vector<Option> Cells::effects() const {
    std::vector<Option> o; std::set<int> own; for (auto& e : p.session().choices(Effect_)) { own.insert(e.hash & 255); o.push_back({ e.hash & 255, String(e.id()) + " " + u8(e.name), "This bank", false }); }
    for (auto& [b, n] : prog::romEffects()) if (!own.count(b)) o.push_back({ b, String(prog::effectID(b)) + " " + u8(n), "Built in", false });
    if (auto b = p.library().bank(library::RomKeymaps)) for (auto& e : b->entries) if (e.type() == Effect_ && e.id() >= 600 && !own.count(e.hash & 255)) o.push_back({ e.hash & 255, String(e.id()) + " " + u8(e.name), "Built in", false });
    return o;
}
Cell Cells::program(int layer, const prog::Field& f, const String& label) const {
    Cell c; c.id = String(layer) + "/" + String(f.tag) + "/" + String(f.byte) + "/" + u8(f.id); c.label = label.isEmpty() ? u8(f.label) : label; c.brief = brief(c.label); c.hint = u8(f.hint); auto& s = p.session();
    auto now = [&s] { return as<Program>(s.focus()); }; auto good = [layer](const prog::Ptr& q) { return q && layer < q->layers(); };
    c.get = [=] { auto q = now(); return good(q) ? prog::get(*q, layer, f) : f.min; }; c.limits = [=] { auto q = now(); return good(q) ? prog::limits(*q, layer, f) : std::pair{ f.min, f.max }; };
    auto me = *this; auto put = [=, &s](int v) { auto q = now(); if (!good(q)) return; auto n = prog::set(q, layer, f, v); if (n != q) s.edit(n, c.label.toStdString(), c.id.toStdString()); };
    c.set = put; c.text = [f](int v) { return u8(f.text(v)); }; c.parse = [f](const String& t) { return f.parse(t.toStdString()); };
    using K = prog::Kind;
    if (f.kind == K::Flag) { c.toggle = true; c.limits = [f] { return std::pair{ f.on ? 0 : 1, f.on ? 1 : 0 }; }; }
    else if (f.kind == K::List) c.options = [f] { std::vector<Option> o; for (size_t i = 0; i < f.options.size(); ++i) if (!f.options[i].empty()) o.push_back({ int(i), u8(f.options[i]), "", false }); return o; };
    else if (f.kind == K::Source) c.options = [f] { std::vector<Option> o; for (auto& g : prog::sourceGroups()) for (int v : g.sources) if (prog::sourceAllowed(f.scope, v)) o.push_back({ v, u8(prog::sourceName(v)), u8(g.name), false }); return o; };
    else if (f.kind == K::Keymap) { c.wide = true; c.options = [me] { return me.objects(Keymap_); }; c.text = [me](int v) { return String(v) + " " + me.objectName(Keymap_, v); }; c.set = [me, put](int v) { me.useObject(Keymap_, v, put); }; }
    else if (f.kind == K::Effect) { c.wide = true; c.options = [me] { return me.effects(); }; c.text = [me](int v) { return me.effectName(v); }; }
    c.start = jlimit(f.min, f.max, f.kind == K::Num && f.scale == "times" ? 40 : 0); return c;
}
Cell Cells::setup(int zone, const kv::setup::Field& f) const {
    Cell c; c.id = "z" + String(zone) + "/" + u8(f.id); c.label = u8(f.label); c.brief = brief(c.label); auto& s = p.session(); auto now = [&s] { return as<Setup>(s.focus()); }; auto me = *this;
    c.get = [=] { auto q = now(); return q ? kv::setup::get(*q, zone, f) : f.min; }; c.limits = [f] { return std::pair{ f.min, f.max }; }; auto put = [=, &s](int v) { if (auto q = now()) { auto n = kv::setup::set(q, zone, f, v); if (n != q) s.edit(n, c.label.toStdString(), c.id.toStdString()); } };
    c.set = put; c.text = [f](int v) { return u8(kv::setup::text(f, v)); }; c.parse = [f](const String& t) { return kv::setup::parse(f, t.toStdString()); };
    using K = kv::setup::Kind;
    if (f.kind == K::Flag) { c.toggle = true; c.text = [](int v) { return String(v ? "On" : "Off"); }; }
    else if (f.kind == K::List || f.kind == K::Control) c.options = [f] { std::vector<Option> o; if (f.kind == K::Control) o.push_back({ 128, u8(kv::setup::text(f, 128)), "", false }); for (int v = f.min; v <= f.max; ++v) if (f.kind == K::List || v != 128) o.push_back({ v, u8(kv::setup::text(f, v)), "", false }); return o; };
    else if (f.kind == K::Effect) { c.wide = true; c.options = [me] { return me.effects(); }; c.text = [me](int v) { return me.effectName(v); }; }
    else if (f.kind == K::Program) { c.wide = true; c.options = [me] { return me.objects(Program_); }; c.text = [me](int v) { return String(v) + " " + me.objectName(Program_, v); }; c.set = [=, &s](int v) { me.useObject(Program_, v, [=, &s](int id) { if (auto q = now()) s.edit(kv::setup::setProgram(q, zone, id), "Program", c.id.toStdString()); }); }; }
    return c;
}

// ---------------------------------------------------------------- parts of pages
Cards::Cards(Screen& s, std::vector<Card> l, int w) : minWidth_(w) { for (auto& c : l) { if (c.cells.empty()) continue; Box b; b.title = c.title; for (auto& x : c.cells) { b.cells.push_back(std::make_unique<CellView>(std::move(x), CellView::Row)); b.cells.back()->choose = [&s](const Cell& q) { s.choose(q); }; addAndMakeVisible(*b.cells.back()); } boxes_.push_back(std::move(b)); } }
int Cards::heightFor(int width) {
    int n = jlimit(1, jmax(1, int(boxes_.size())), (width + 12) / (minWidth_ + 12)), w = (width - 12 * (n - 1)) / n; std::vector<int> y(size_t(n), 0);
    for (auto& b : boxes_) { auto i = size_t(std::min_element(y.begin(), y.end()) - y.begin()); int h = 28 + 10 + int(b.cells.size()) * 28 + 6; b.area = { int(i) * (w + 12), y[i], w, h }; auto r = b.area.withTrimmedTop(36).reduced(12, 0); for (auto& c : b.cells) c->setBounds(r.removeFromTop(28)); y[i] += h + 10; }
    return jmax(0, *std::max_element(y.begin(), y.end()) - 10);
}
static void boxTitle(Graphics& g, Rectangle<int> r, const String& t) { auto& s = screen(); g.setColour(s.line); g.drawRect(r, 1); g.setColour(s.head); g.fillRect(r.withHeight(28)); text(g, t.toUpperCase(), r.withHeight(28).reduced(12, 0).toFloat(), 12, s.headText); }
void Cards::paint(Graphics& g) { for (auto& b : boxes_) boxTitle(g, b.area, b.title); }
Knobs::Knobs(Screen& s, std::vector<Cell> l, int n) : columns_(n) { for (auto& x : l) { cells_.push_back(std::make_unique<CellView>(std::move(x), CellView::Knob)); cells_.back()->choose = [&s](const Cell& q) { s.choose(q); }; addAndMakeVisible(*cells_.back()); } }
void Knobs::resized() { float w = float(getWidth() + 9) / float(columns_); for (size_t i = 0; i < cells_.size(); ++i) { int c = int(i) % columns_, r = int(i) / columns_, x = roundToInt(float(c) * w); cells_[i]->setBounds(x, r * 122, roundToInt(float(c + 1) * w) - 9 - x, 114); } }
Buttons::Buttons(std::vector<Item> l, const String& n) : note_(n) { for (auto& i : l) { auto b = std::make_unique<ScreenButton>(i.name); b->onClick = i.run; b->setToggleState(i.on, dontSendNotification); b->setEnabled(i.enabled); b->setTooltip(i.hint); addAndMakeVisible(*b); buttons_.push_back(std::move(b)); } }
void Buttons::resized() { int x = 0; for (auto& b : buttons_) { int w = b->bestWidth() + 4; b->setBounds(x, 0, w, 28); x += w + 6; } }
void Buttons::paint(Graphics& g) { int x = buttons_.empty() ? 0 : buttons_.back()->getRight() + 12; text(g, note_, getLocalBounds().withLeft(x).withHeight(28).toFloat(), 12, screen().mut); }

void Page::stack(std::unique_ptr<Component> c, std::function<int(int)> h, int gap) { addAndMakeVisible(*c); parts.push_back({ std::move(c), std::move(h), gap }); }
int Stack::heightFor(int w) { int y = 0; for (auto& p : parts) y += p.h(w) + p.gap; return y; }
void Stack::resized() { int y = 0; for (auto& p : parts) { int h = p.h(getWidth()); p.c->setBounds(0, y, getWidth(), h); y += h + p.gap; } }

// ---------------------------------------------------------------- the list to choose from
Picker::Picker(const String& t, std::vector<Option> o, int now, std::function<void(int)> pick, std::function<void()> close) : title_(t), all_(std::move(o)), now_(now), pick_(std::move(pick)), close_(std::move(close)) {
    setWantsKeyboardFocus(true); addAndMakeVisible(view_); view_.setViewedComponent(&list_, false); view_.setScrollBarsShown(true, false); view_.getVerticalScrollBar().getProperties().set("screen", true); addAndMakeVisible(cancel_); cancel_.onClick = [this] { close_(); };
    if (all_.size() > 40) { addAndMakeVisible(search_); search_.setJustification(J::centredLeft); search_.setTextToShowWhenEmpty("Search", screen().mut); search_.onTextChange = [this] { filter(); }; search_.onReturnKey = [this] { for (auto& r : rows_) if (r.option >= 0) { choose(r.option); return; } }; search_.onEscapeKey = [this] { close_(); }; }
    filter();
}
void Picker::ready() { if (search_.isVisible()) search_.grabKeyboardFocus(); else grabKeyboardFocus(); for (auto& r : rows_) if (r.option >= 0 && all_[size_t(r.option)].value == now_) view_.setViewPosition(0, jmax(0, r.area.getY() - view_.getHeight() / 3)); }
void Picker::choose(int i) { auto f = pick_; int v = all_[size_t(i)].value; auto c = close_; c(); f(v); }
void Picker::filter() { auto words = StringArray::fromTokens(search_.getText().toLowerCase(), true); rows_.clear(); String group; for (size_t i = 0; i < all_.size(); ++i) { auto& o = all_[i]; auto t = (o.name + " " + o.group).toLowerCase(); bool good = true; for (auto& w : words) good = good && t.contains(w); if (!good) continue; if (o.group != group) { group = o.group; rows_.push_back({ -1, group, {} }); } rows_.push_back({ int(i), {}, {} }); } layout(); }
void Picker::layout() {
    int w = jmax(100, view_.getWidth() - 10); size_t longest = 8; bool pic = false; for (auto& o : all_) { longest = jmax(longest, size_t(o.name.length())); pic = pic || o.diagram; }
    int cw = jlimit(110, 300, int(longest) * 9 + 20), n = jmax(1, (w + 6) / (cw + 6)), h = pic ? 58 : 28, x = 0, y = 0; if (pic) n = jmax(1, w / 160); cw = (w + 6) / n - 6;
    for (auto& r : rows_) { if (r.option < 0) { if (x) y += h + 6; x = 0; r.area = { 0, y + 4, w, 18 }; y += 26; continue; } r.area = { x * (cw + 6), y, cw, h }; if (++x == n) { x = 0; y += h + 6; } }
    if (x) y += h + 6; list_.setSize(w, jmax(y, view_.getHeight())); list_.repaint();
}
void Picker::resized() { auto r = getLocalBounds().reduced(1); auto top = r.removeFromTop(34).reduced(5, 4); cancel_.setBounds(top.removeFromRight(80)); top.removeFromRight(8); if (search_.isVisible()) search_.setBounds(top.removeFromRight(240)); view_.setBounds(r.reduced(11, 10)); layout(); }
void Picker::paint(Graphics& g) { auto& s = screen(); g.fillAll(s.bg); g.setColour(s.line); g.drawRect(getLocalBounds(), 1); g.setColour(s.head); g.fillRect(getLocalBounds().withHeight(34)); text(g, title_.toUpperCase(), getLocalBounds().withHeight(34).reduced(12, 0).toFloat(), 12, s.headText); }
void Picker::List::paint(Graphics& g) {
    auto& s = screen(); auto clip = g.getClipBounds();
    for (size_t i = 0; i < o.rows_.size(); ++i) { auto& r = o.rows_[i]; if (!clip.intersects(r.area)) continue; if (r.option < 0) { text(g, r.head, r.area.toFloat(), 12, s.mut); g.setColour(s.track); g.fillRect(r.area.getX(), r.area.getBottom() + 1, r.area.getWidth(), 1); continue; }
        auto& x = o.all_[size_t(r.option)]; bool on = x.value == o.now_, over = int(i) == o.over_; g.setColour(on ? s.on : over ? s.track.withAlpha(.5f) : s.bg); g.fillRect(r.area); g.setColour(s.line); g.drawRect(r.area, 1); auto fg = on ? s.onText : s.text;
        if (x.diagram) { text(g, x.name, r.area.withHeight(20).reduced(7, 0).toFloat(), 12, fg); drawAlgorithm(g, r.area.withTrimmedTop(20).reduced(8, 5).toFloat(), x.value, fg); } else text(g, x.name, r.area.reduced(8, 0).toFloat(), 12, fg); }
}
int Picker::at(Point<int> p) const { for (size_t i = 0; i < rows_.size(); ++i) if (rows_[i].option >= 0 && rows_[i].area.contains(p)) return int(i); return -1; }
void Picker::List::mouseMove(const MouseEvent& e) { int i = o.at(e.getPosition()); if (i != o.over_) { o.over_ = i; repaint(); } }
void Picker::List::mouseUp(const MouseEvent& e) { if (int i = o.at(e.getPosition()); i >= 0) o.choose(o.rows_[size_t(i)].option); }
bool Picker::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey) { close_(); return true; } return false; }

// ---------------------------------------------------------------- the screen
Screen::Screen(K2VastProcessor& x) : p(x), cells(x) {
    setWantsKeyboardFocus(true); addAndMakeVisible(view_); prev_.icon = -1; next_.icon = 1; prev_.setTitle("Previous layer"); next_.setTitle("Next layer");
    for (auto* b : { &prev_, &next_, &solo_, &mute_, &compare_, &back_ }) addChildComponent(b);
    solo_.setTooltip("Only this layer plays."); mute_.setTooltip("This layer is silent."); compare_.setTooltip("Plays the sound as it was before your edits.");
    auto go = [this](int d) { auto q = as<Program>(object()); if (!q || !q->layers()) return; layer = (layer + d + q->layers()) % q->layers(); block = -1; subPage = 0; refresh(); };
    prev_.onClick = [go] { go(-1); }; next_.onClick = [go] { go(1); }; solo_.onClick = [this] { session().setSolo(layer); }; mute_.onClick = [this] { session().setMute(layer); }; compare_.onClick = [this] { session().setCompare(!session().compare()); }; back_.onClick = [this] { session().back(); };
}
static bool editable(const ObjectPtr& o) { if (auto q = as<Program>(o)) return prog::whyNotEditable(*q).empty(); if (auto k = as<Keymap>(o)) return kv::keymap::whyNotEditable(*k).empty(); if (auto s = as<Setup>(o)) return kv::setup::whyNotEditable(*s).empty(); if (auto b = as<QuickBank>(o)) return b->known(); if (o && o->type() == Effect_) return kv::effect::whyNotEditable(*o).empty(); return as<Sample>(o) != nullptr; }
String Screen::signature() {
    auto o = object(); String s = String(look::screenIndex()) + "/" + tab + "/"; if (!o) return s + "none"; s << o->hash << "/" << int(session().compare()) << "/" << session().ref().hash << String::fromUTF8(session().ref().bank.c_str());
    if (auto q = as<Program>(o); q && editable(o)) {
        s << "/" << prog::get(*q, prog::Global, prog::field("effect", "effect")) << "/" << q->layers() << "/" << layer << "/" << block << "/" << subPage << "/" << envelope << "/"; if (tab == "Actions" || tab == "Notes") return s; auto f = [&](int l, const prog::Field& x) { return prog::get(*q, l, x); };
        s << f(layer, prog::algorithmField()) << "/"; for (auto& b : prog::blocks(*q, layer)) s << b.code << ","; s << f(layer, prog::field("keymap", "stereo")) << f(prog::Global, prog::field("common", "globals")) << f(layer, prog::ampModeField());
    } else if (auto k = as<Keymap>(o); k && editable(o)) { s << "/" << velocity << "/" << key << "/" << String(kv::keymap::ranges(*k).size()); }
    else if (o->type() == Effect_ && editable(o)) s << "/" << kv::effect::type(*as<Plain>(o));
    else if (auto b = as<QuickBank>(o)) { s << "/" << session().entry(); for (int i = 0; i < QuickBank::Entries; ++i) s << "," << b->entry(i); }
    else if (as<Sample>(o)) s << "/" << sound << "/" << process.function << "/" << u8(process.name) << int(process.copied != nullptr);
    else if (auto u = as<Setup>(o); u && editable(o)) { s << "/" << zone << "/" << int(u->data[2]); for (int z = 0; z < 3; ++z) s << int(kv::setup::isLocal(*u, z)) << "." << u->programID(z); }
    return s;
}
void Screen::openTab(const String& t) { closePicker(); tab = t; block = -1; subPage = 0; refresh(); }
void Screen::buildTabs() {
    StringArray names; auto o = object(); if (o) { if (as<Program>(o) && editable(o)) names = { "Overview", "Envelopes", "LFO+", "Keymap", "Layer", "Output", "Effect", "Common" }; else if (editable(o)) { names = { as<Keymap>(o) ? "Key Ranges" : as<Setup>(o) ? "Zones" : o->type() == Effect_ ? "Parameters" : o->type() == QABank_ ? "Entries" : "Sample" }; if (as<Sample>(o)) names.add("Process"); } else names = { "Overview" }; names.add("Actions"); names.add("Notes"); }
    if (!names.contains(tab) && !names.isEmpty()) tab = names[0];
    bool same = names.size() == int(tabs_.size()); for (int i = 0; same && i < names.size(); ++i) same = tabs_[size_t(i)]->getButtonText() == names[i];
    if (!same) { tabs_.clear(); for (auto& n : names) { auto b = std::make_unique<ScreenButton>(n); b->onClick = [this, n] { openTab(n); }; addAndMakeVisible(*b); tabs_.push_back(std::move(b)); } resized(); }
    for (auto& b : tabs_) b->setToggleState(b->getButtonText() == tab, dontSendNotification);
}
void Screen::refresh(bool force) {
    auto o = object(); if (o && o->hash != lastHash) { lastTab_[hashType(lastHash)] = tab; if (auto i = lastTab_.find(o->type()); i != lastTab_.end()) tab = i->second; bool other = !session().get()->objects.count(lastHash); lastHash = o->hash; closePicker(); if (other) { layer = 0; } block = -1; subPage = zone = velocity = sound = 0; key = 48; force = true; }
    auto q = as<Program>(o); if (q && editable(o)) { layer = jlimit(0, jmax(0, q->layers() - 1), layer); auto bl = prog::blocks(*q, layer); if (block > 0 && std::none_of(bl.begin(), bl.end(), [&](auto& b) { return b.block == block; })) block = -1; }
    buildTabs(); auto sig = signature();
    if (force || sig != made_) {
        if (!force && page_ && ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown() && !pending_) { pending_ = true; Timer::callAfterDelay(120, [safe = SafePointer<Screen>(this)] { if (safe) { safe->pending_ = false; safe->refresh(); } }); repaint(); return; } // a control in use must not go away
        if (pending_ && ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown()) return;
        int y = page_ && sig.upToFirstOccurrenceOf("/", false, false) == made_.upToFirstOccurrenceOf("/", false, false) ? view_.getViewPositionY() : 0; made_ = sig; if (range) range(0, 127);
        std::unique_ptr<Page> n; if (o) { if (tab == "Actions") n = actionsPage(*this); else if (tab == "Notes") n = notesPage(*this); else if (editable(o)) n = q ? programPage(*this, tab) : as<Keymap>(o) ? keymapPage(*this) : as<Setup>(o) ? setupPage(*this) : o->type() == Effect_ ? effectPage(*this) : o->type() == QABank_ ? quickPage(*this) : tab == "Process" ? processPage(*this) : samplePage(*this); }
        later([old = std::shared_ptr<Page>(std::move(page_))] {}); page_ = std::move(n); view_.setViewedComponent(page_.get(), false); layoutPage(); view_.setViewPosition(0, y);
    }
    bool prog = q && editable(o); for (auto* b : { &prev_, &next_, &solo_, &mute_ }) b->setVisible(prog); compare_.setVisible(o != nullptr); compare_.setEnabled(session().compare() || session().modified()); back_.setVisible(session().get()->path.size() > 1);
    solo_.setToggleState(session().solo() == layer, dontSendNotification); mute_.setToggleState(session().muted(layer), dontSendNotification); compare_.setToggleState(session().compare(), dontSendNotification);
    if (back_.isVisible()) { auto s = session().get(); auto from = s->at(s->path[s->path.size() - 2]); back_.setButtonText(from ? "Back to " + u8(from->name) : String("Back")); } resized(); repaint();
}
void Screen::layoutPage() { if (!page_) return; int w = view_.getWidth(), h = page_->heightFor(w); if (h > view_.getHeight()) { w -= 12; h = page_->heightFor(w); } page_->setSize(w, jmax(h, view_.getHeight())); }
void Screen::resized() {
    auto r = getLocalBounds().reduced(20, 15); r.removeFromTop(28 + 8); auto t = r.removeFromTop(38); int x = t.getRight(); auto put = [&](ScreenButton& b, int w, int gap) { if (!b.isVisible()) return; x -= w; b.setBounds(x, t.getY() + 4, w, 28); x -= gap; };
    x -= 200; put(compare_, 88, 4); put(mute_, 60, 4); put(solo_, 60, 18); put(next_, 28, 156); put(prev_, 28, 18); put(back_, jmin(260, back_.bestWidth()), 18); r.removeFromTop(8);
    auto b = r.removeFromBottom(36); r.removeFromBottom(10); float w = float(b.getWidth() + 6) / float(jmax(size_t(1), tabs_.size())); for (size_t i = 0; i < tabs_.size(); ++i) { int a = roundToInt(float(i) * w); tabs_[i]->setBounds(b.getX() + a, b.getY(), roundToInt(float(i + 1) * w) - 6 - a, 36); }
    view_.setBounds(r); if (picker_) picker_->setBounds(r); layoutPage();
}
void Screen::paint(Graphics& g) {
    auto& s = screen(); g.fillAll(s.bg); g.setColour(Colour(0xff0b0b10)); g.drawRect(getLocalBounds(), 6); auto r = getLocalBounds().reduced(20, 15).toFloat(); auto o = object(); auto top = r.removeFromTop(28); g.setColour(s.head); g.fillRect(top); top = top.reduced(10, 0);
    auto q = as<Program>(o); auto snap = session().get(); String kind = !o ? "K2VAST" : q ? "EditProg:" : as<Keymap>(o) ? "EditKeymap:" : as<Setup>(o) || o->type() == SetupK25_ ? "EditSetup:" : as<Sample>(o) ? "EditSample:" : o->type() == Effect_ ? "EditEffect:" : o->type() == QABank_ ? "QuickAccess:" : "Object:";
    text(g, kind + (o ? tab : String()), top, 16, s.headText); String right = o ? u8(library::fs::u8path(session().ref().bank).filename().u8string()) : String(); if (q && q->layers()) right << (right.isEmpty() ? "" : "  ") << "<>Layer " << layer + 1 << "/" << q->layers(); text(g, right, top.withTrimmedLeft(top.getWidth() / 2), 16, s.headText, J::centredRight); r.removeFromTop(8); auto t = r.removeFromTop(38);
    if (!o) { text(g, "No sound is open.", t, 32, s.text); text(g, p.shared().ready() && p.library().count() == 0 ? "The library is empty. Choose File, then Import Files, to add your .krz files." : "Choose a sound in the library, or make a new one.", r.removeFromTop(30), 16, s.text); return; }
    text(g, String(o->id()) + " " + u8(o->name) + (session().modified() ? "*" : ""), t.withRight(float(back_.isVisible() ? back_.getX() : prev_.isVisible() ? prev_.getX() : compare_.getX()) - 10), 32, s.c2);
    if (q && prev_.isVisible()) text(g, "Layer " + String(layer + 1) + "/" + String(q->layers()), { float(prev_.getRight()), t.getY(), float(next_.getX() - prev_.getRight()), 36 }, 12, s.text, J::centred);
    auto st = p.host().status(); using S = player::Host::State; String x; switch (st.state) { case S::Ready: x = st.milliseconds > 0 ? "Loaded in " + String(roundToInt(st.milliseconds)) + " ms" : String("Ready"); break; case S::Loading: x = "Loading"; break; case S::Starting: x = "Starting"; break; case S::Failed: x = "Not loaded"; break; default: x = "No ROM files"; } text(g, x, t.withLeft(t.getRight() - 190).withHeight(36), 12, s.mut, J::centredRight);
    if (!page_ && !picker_) { String why; if (q) why = u8(prog::whyNotEditable(*q)); else if (auto k = as<Keymap>(o)) why = u8(kv::keymap::whyNotEditable(*k)); else why = u8(kv::setup::whyNotEditable(*o)); text(g, why, r.withTrimmedTop(20).withHeight(24), 12, s.text); text(g, "It stays as it is, and you can still play, copy and export it.", r.withTrimmedTop(44).withHeight(24), 12, s.text); }
}
void Screen::choose(const Cell& c) { choose(c.label, c.options(), c.get(), c.set); }
void Screen::choose(const String& t, std::vector<Option> o, int now, std::function<void(int)> f) { closePicker(); picker_ = std::make_unique<Picker>(t, std::move(o), now, std::move(f), [this] { closePicker(); }); addAndMakeVisible(*picker_); view_.setVisible(false); picker_->setBounds(view_.getBounds()); picker_->ready(); }
void Screen::closePicker() { if (!picker_) return; removeChildComponent(picker_.get()); later([old = std::shared_ptr<Picker>(std::move(picker_))] {}); view_.setVisible(true); repaint(); }
bool Screen::keyPressed(const KeyPress& k) { if (k == KeyPress::escapeKey && picker_) { closePicker(); return true; } if (k == KeyPress::escapeKey && block >= 0) { block = -1; refresh(); return true; } return false; }
}
