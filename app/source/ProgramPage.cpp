// The pages of a program: the algorithm with its blocks, envelopes, modulation, and all other settings.
#include <cmath>
#include "Screen.h"
#include "core/keymap_edit.h"
#include "core/program.h"

namespace ui {
using namespace kv; using J = Justification; using look::text; using look::screen;
namespace {
String u8(const std::string& s) { return String::fromUTF8(s.c_str()); }
enum class Shape { Low, High, Band, Notch, Peak, All, Shaper, Amp, Osc, None };
Shape shapeOf(const String& n) {
    auto has = [&](std::initializer_list<const char*> l) { for (auto* x : l) if (n.contains(x)) return true; return false; }; bool osc = n.contains("OSC");
    return has({ "LOPAS", "LOWPASS", "LPGATE", "LP2RES", "LPCLIP", "STEEP" }) ? Shape::Low : n.contains("HIPAS") ? Shape::High : has({ "BANDPASS", "BAND2", "TWIN" }) ? Shape::Band : n.contains("NOTCH") ? Shape::Notch : has({ "PARA", "STIM" }) ? Shape::Peak : has({ "ALPASS", "ALLPASS" }) ? Shape::All
        : !osc && has({ "SHAP", "SHP", "DIST", "DST", "WRAP" }) ? Shape::Shaper : !osc && has({ "AMP", "GAIN", "PANNER", "XFADE" }) ? Shape::Amp : n == "NONE" ? Shape::None : Shape::Osc;
}
const char* iconOf(Shape s, const String& n) {
    switch (s) {
        case Shape::Low: return "M4 14H34C44 14 46 10 50 14L70 34"; case Shape::High: return "M4 34L24 14C28 10 30 14 40 14H70"; case Shape::Band: return "M4 34L32 12H42L70 34"; case Shape::Notch: return "M4 12H28L37 34L46 12H70"; case Shape::Peak: return "M4 24H22C30 24 32 10 37 10S44 24 52 24H70"; case Shape::All: return "M4 20H70";
        case Shape::Shaper: return "M4 26C16 4 26 8 37 20S58 34 70 12"; case Shape::Amp: return "M22 14H32L46 6V34L32 26H22ZM52 14C56 18 56 22 52 26"; case Shape::None: return "M4 20H70";
        default: return n.contains("SAW") || n.contains("SW") || n.contains("SYNC") ? "M4 32L26 8V32L48 8V32L70 8" : n.contains("SQ") || n.contains("PWM") ? "M4 30V10H26V30H48V10H70" : "M4 20C12 2 22 2 37 20S62 38 70 20";
    }
}
constexpr const char *kKeymapIcon = "M10 8V32M15 10V30M20 12V28M26 14V26M32 15V25M38 17V23M46 18V22M54 19V21", *kPitchIcon = "M6 20H68M28 10V30M36 5V35M44 10V30", *kOutIcon = "M37 8A12 12 0 1 0 37.1 8M37 4V20M14 20H4L10 15M60 20H70L64 15";
bool ignoresInput(const String& n) { for (auto* x : { "SINE", "SIN", "SAW", "SQUARE", "SQR", "LF SIN", "LF SAW", "LF SQR" }) if (n == x) return true; return false; }

// Seven columns, as on the K2000: KEYMAP, PITCH, F1 to F4 and OUT. A block is as wide as its functions.
struct Geometry {
    static constexpr float U = 1000 / 8.6f, Gap = .3f * U; static float left(float c) { return c * 1.3f * U; } static float out() { return left(6); }
    static float y(char port) { return port == 't' ? 30.f : port == 'm' ? 48.f : 66.f; }
    struct Line { Path path; float x1, y1, x0, y0; int from, to; char fromPort; bool straight; }; std::vector<int> starts; std::vector<Line> lines; bool keymap;
    explicit Geometry(int a) : keymap(prog::usesKeymap(a)) {
        for (auto& b : prog::algorithm(a)) starts.push_back(b.first); if (starts.empty()) return; int last = starts.back();
        auto end = [&](int f) { if (f == 0) return left(1) + U; int n = 5; for (int s : starts) if (s > f) { n = s; break; } return left(float(n + 1)) - Gap; };
        auto add = [&](int from, char fp, char route, int to, char tp) { // from -1: the keymap; to 5: the output
            float x0 = from < 0 ? U : end(from), x1 = to == 0 ? left(1) : to == 5 ? out() : left(float(to + 1)), y0 = y(fp), y1 = y(tp); Path p; p.startNewSubPath(x0, y0);
            if (route != '>') { float v = route == '^' ? 4.f : 92.f; p.lineTo(x0 + Gap * .33f, y0); p.lineTo(x0 + Gap * .33f, v); p.lineTo(x1 - Gap * .5f, v); p.lineTo(x1 - Gap * .5f, y1); } p.lineTo(x1, y1); lines.push_back({ p, x1, y1, x0, y0, from, to, fp, route == '>' }); };
        if (keymap) add(-1, 'm', '>', 0, 'm'); for (auto& w : prog::wiring(a)) add(w.from, w.fromPort, w.route, w.to, w.toPort);
        if (prog::doubleOutput(a)) { add(last, 't', '>', 5, 't'); add(last, 'b', '>', 5, 'b'); } else add(last, 'm', '>', 5, 'm');
    }
    Rectangle<float> block(size_t i) const { float x = left(float(starts[i] + 1)), e = left(float((i + 1 < starts.size() ? starts[i + 1] : 5) + 1)) - Gap; return { x, 12, e - x, 72 }; }
};
struct Program_t { Screen& s; prog::Ptr get() const { return as<Program>(s.object()); } int layer() const { return s.layer; } int read(const prog::Field& f, int l = -9) const { auto q = get(); int n = l == -9 ? layer() : l; return q && n < q->layers() ? prog::get(*q, n, f) : 0; } String shown(const prog::Field& f) const { return u8(f.text(read(f))); } };
const prog::Field* find(const prog::Fields& l, const char* id) { for (auto& f : l) if (f.id == id) return &f; return nullptr; }
double number(const prog::Field& f, int v) { if (f.kind == prog::Kind::Freq) return 440 * std::pow(2, (v + 60 - 69) / 12.); return prog::scale(f.scale).num(v).value_or(0); }
}

void drawAlgorithm(Graphics& g, Rectangle<float> r, int a, Colour c) {
    Geometry m(a); auto t = AffineTransform::scale(r.getWidth() / 1000, r.getHeight() / 96).translated(r.getX(), r.getY()); g.setColour(c); auto box = [&](float x0, float x1) { g.drawRect(Rectangle<float>(x0, 16, x1 - x0, 64).transformedBy(t), 1.f); };
    if (m.keymap) { box(0, Geometry::U); box(Geometry::left(1), Geometry::left(1) + Geometry::U); } for (size_t i = 0; i < m.starts.size(); ++i) { auto b = m.block(i); box(b.getX(), b.getRight()); } box(Geometry::out(), Geometry::out() + .8f * Geometry::U); for (auto& l : m.lines) g.strokePath(l.path, PathStrokeType(1), t);
}
namespace {
/** what modulates what, from Source 1 and Source 2 of the pitch and all blocks */
struct Route { String source, target, amount; int block, page; };
std::vector<Route> routes(Program_t m) {
    std::vector<Route> o; auto q = m.get(); if (!q) return o;
    auto look = [&](const prog::Fields& l, const String& name, int block, int page) { for (int n : { 1, 2 }) { auto* s = find(l, n == 1 ? "src1" : "src2"); if (!s) continue; int v = m.read(*s); if (!v) continue; auto* d = find(l, n == 1 ? "depth" : m.read(*find(l, "depthCtl")) ? "maxDepth" : "minDepth"); int a = m.read(*d); String t = u8(d->text(a)); o.push_back({ u8(prog::sourceName(v)), name, (a > 0 ? "+" : "") + t, block, page }); } };
    if (prog::usesKeymap(m.read(prog::algorithmField()))) look(prog::group("pitch"), "Pitch", 0, 0);
    for (auto& b : prog::blocks(*q, m.layer())) for (size_t i = 0; i < b.pages.size(); ++i) look(prog::inputFields(b.pages[i].block, b.pages[i].page), "F" + String(b.pages[i].block) + " " + u8(b.pages[i].page), b.block, int(i));
    return o;
}
/** the first value of a page, which says the most about a block */
const prog::Field& firstOf(const prog::Block::Page& p) { static std::map<std::pair<int, std::string>, prog::Fields> all; auto& l = all[{ p.block, p.page }]; if (l.empty()) l = prog::inputFields(p.block, p.page); return l.front(); }

class AlgorithmView : public Component, public SettableTooltipClient {
public:
    explicit AlgorithmView(Program_t m) : m_(m) {
        for (auto* b : { &prev_, &now_, &next_ }) addAndMakeVisible(b); prev_.icon = -1; next_.icon = 1; prev_.setTitle("Previous algorithm"); next_.setTitle("Next algorithm"); now_.setTitle("Choose an algorithm");
        prev_.onClick = [this] { set((m_.read(prog::algorithmField()) + 29) % 31 + 1); }; next_.onClick = [this] { set(m_.read(prog::algorithmField()) % 31 + 1); };
        now_.onClick = [this] { std::vector<Option> o; for (int a = 1; a < 32; ++a) o.push_back({ a, String(a) + (prog::usesKeymap(a) ? "" : " no keymap") + (prog::doubleOutput(a) ? " 2 outs" : ""), "", true }); auto m = m_; m_.s.choose("Algorithm", o, m_.read(prog::algorithmField()), [m](int a) { change(m, a); }); };
        setTitle("Algorithm");
    }
    static void change(Program_t m, int a) { if (auto q = m.get()) { m.s.block = -1; m.s.session().edit(prog::setAlgorithm(q, m.layer(), a), "Algorithm"); m.s.say("Algorithm " + String(a) + ". Blocks that still fit keep their function."); } }
    void resized() override { auto r = getLocalBounds().withHeight(34).reduced(12, 4); next_.setBounds(r.removeFromRight(28)); r.removeFromRight(10); now_.setBounds(r.removeFromRight(42)); r.removeFromRight(10); prev_.setBounds(r.removeFromRight(28)); }
    void paint(Graphics& g) override {
        auto& s = screen(); auto q = m_.get(); if (!q) return; int a = m_.read(prog::algorithmField()); now_.setButtonText(String(a)); g.setColour(s.line); g.drawRect(getLocalBounds(), 1); g.setColour(s.head); g.fillRect(0, 0, getWidth(), 34); text(g, "ALGORITHM " + String(a), { 12, 0, 160, 34 }, 12, s.headText);
        if (a < 1 || a > 31) return; Geometry m(a); auto t = place(); auto bl = prog::blocks(*q, m_.layer()); auto deaf = [&](int to) { for (auto& b : bl) if (b.block == to) return ignoresInput(u8(prog::functionName(b.code))); return false; }; StringArray list; for (auto& b : bl) if (auto n = u8(prog::functionName(b.code)); ignoresInput(n)) list.add(n);
        if (!list.isEmpty()) text(g, "Dotted wire: " + list.joinIntoString(" and ") + (list.size() > 1 ? " ignore their input." : " ignores its input."), { 180, 0, float(getWidth() - 340), 34 }, 12, s.headText);
        g.setColour(s.wire);
        for (auto& l : m.lines) { PathStrokeType st(2); if (deaf(l.to)) { Path p = l.path, d; p.applyTransform(t); float dash[] = { 2, 5 }; st.createDashedStroke(d, p, dash, 2); g.fillPath(d); continue; } g.strokePath(l.path, PathStrokeType(2), t); // the scale is not even, but the lines are straight
            auto e = Point<float>(l.x1, l.y1).transformedBy(t); Path tip; tip.addTriangle(e.x - 10, e.y - 6, e.x, e.y, e.x - 10, e.y + 6); g.fillPath(tip);
            if (!l.straight) for (auto& o : m.lines) if (&o != &l && o.from == l.from && o.fromPort == l.fromPort) { auto d = Point<float>(l.x0 + Geometry::Gap * .33f, l.y0).transformedBy(t); g.fillRect(Rectangle<float>(7, 7).withCentre(d)); break; } }
        if (!m.keymap) { text(g, "No keymap here:", { 14, 58, 240, 16 }, 12, s.mut); text(g, "SYNC M and SYNC S", { 14, 75, 240, 16 }, 12, s.mut); text(g, "make the sound.", { 14, 92, 240, 16 }, 12, s.mut); }
        auto r = routes(m_); boxes_ = boxes(); for (auto& b : boxes_) {
            bool on = b.block >= 0 && m_.s.block == b.block, over = &b - boxes_.data() == over_; g.setColour(on ? s.selected : s.bg); g.fillRect(b.area); if (over && !on) { g.setColour(s.track.withAlpha(.4f)); g.fillRect(b.area); } auto main = b.warm ? s.c2 : s.c1; g.setColour(main); g.drawRect(b.area, 2);
            auto fg = on ? s.selectedText : s.text; text(g, b.title, b.area.withHeight(24).reduced(3, 0), 12, fg, J::centred); text(g, b.sub, b.area.withTop(b.area.getBottom() - 24).reduced(3, 0), 12, fg, J::centred);
            auto p = Drawable::parseSVGPath(b.icon); g.setColour(on ? fg : main); g.strokePath(p, PathStrokeType(2.5f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::scale(.65f).translated(b.area.getCentreX() - 24, b.area.getCentreY() - 12));
            StringArray from; for (auto& x : r) if (x.block == b.block) from.addIfNotAlreadyThere(x.source); text(g, from.joinIntoString(" / "), b.area.withY(b.area.getBottom() + 13).withHeight(18), 12, s.mut, J::centred);
        }
    }
    void mouseMove(const MouseEvent& e) override { int n = -1; for (size_t i = 0; i < boxes_.size(); ++i) if (boxes_[i].area.contains(e.position)) n = int(i); if (n != over_) { over_ = n; repaint(); } setMouseCursor(n < 0 ? MouseCursor::NormalCursor : MouseCursor::PointingHandCursor); }
    void mouseExit(const MouseEvent&) override { over_ = -1; repaint(); }
    void mouseUp(const MouseEvent& e) override { for (auto& b : boxes_) if (b.area.contains(e.position)) { if (b.block < 0) m_.s.openTab(b.page); else { m_.s.block = m_.s.block == b.block ? -1 : b.block; m_.s.subPage = 0; m_.s.refresh(); } return; } }
private:
    struct Box { Rectangle<float> area; String title, sub; const char* icon; bool warm; int block; String page; };
    AffineTransform place() const { return AffineTransform::scale(float(getWidth() - 28) / 1000, 1).translated(14, 38); }
    std::vector<Box> boxes() const {
        auto q = m_.get(); int a = m_.read(prog::algorithmField()); Geometry m(a); auto t = place(); std::vector<Box> o; auto put = [&](float x, float w, String title, String sub, const char* icon, bool warm, int block, String page) { o.push_back({ Rectangle<float>(x, 12, w, 72).transformedBy(t), title, sub, icon, warm, block, page }); };
        if (m.keymap) { put(0, Geometry::U, "KEYMAP", m_.s.cells.objectName(Keymap_, m_.read(prog::field("keymap", "keymap"))), kKeymapIcon, false, -1, "Keymap"); put(Geometry::left(1), Geometry::U, "PITCH", m_.shown(prog::field("pitch", "coarse")), kPitchIcon, true, 0, {}); }
        auto bl = prog::blocks(*q, m_.layer()); for (size_t i = 0; i < bl.size() && i < m.starts.size(); ++i) { auto n = u8(prog::functionName(bl[i].code)); auto sh = shapeOf(n); auto r = m.block(i); String sub = bl[i].pages.empty() ? "No settings" : m_.shown(firstOf(bl[i].pages[0])); if (sub.endsWith("Hz") && sub.containsChar(' ')) sub = sub.fromFirstOccurrenceOf(" ", false, false); put(r.getX(), r.getWidth(), n, sub, iconOf(sh, n), sh == Shape::Shaper || sh == Shape::Osc, bl[i].block, {}); }
        put(Geometry::out(), .8f * Geometry::U, "OUT", prog::doubleOutput(a) ? String("2 outputs") : m_.shown(prog::outputFields(4)[0]), kOutIcon, false, -1, "Output"); return o;
    }
    void set(int a) { change(m_, a); }
    Program_t m_; ScreenButton prev_, now_, next_; std::vector<Box> boxes_; int over_ = -1;
};

void drawGrid(Graphics& g, Rectangle<float> r) { auto& s = screen(); g.setColour(s.grid); g.drawRect(r, 1); for (int i = 1; i < 5; ++i) { g.fillRect(r.getX() + r.getWidth() * float(i) / 5, r.getY(), 1.f, r.getHeight()); g.fillRect(r.getX(), r.getY() + r.getHeight() * float(i) / 5, r.getWidth(), 1.f); } }
/** a graph in a box with a title */
class Graph : public Component {
public:
    Graph(Program_t m, bool title) : m_(m), title_(title) { if (title) { addAndMakeVisible(open_); } }
    void resized() override { open_.setBounds(getWidth() - 68, 5, 56, 24); }
protected:
    Rectangle<float> plot() const { return title_ ? getLocalBounds().toFloat().withTrimmedTop(44).reduced(14, 0).withTrimmedBottom(28) : getLocalBounds().toFloat().withTrimmedBottom(20); }
    void frame(Graphics& g, const String& t) { if (!title_) return; auto& s = screen(); g.setColour(s.line); g.drawRect(getLocalBounds(), 1); g.setColour(s.head); g.fillRect(0, 0, getWidth(), 34); text(g, t, { 12, 0, float(getWidth() - 84), 34 }, 12, s.headText); }
    void below(Graphics& g, std::initializer_list<const char*> l) { auto r = plot().withY(plot().getBottom() + 4).withHeight(14); int i = 0, n = int(l.size()) - 1; for (auto* t : l) { text(g, t, r, 12, screen().mut, i == 0 ? J::centredLeft : i == n ? J::centredRight : J::centred); ++i; } }
    Program_t m_; bool title_; ScreenButton open_{ "Open" };
};
class EnvelopeGraph : public Graph {
public:
    EnvelopeGraph(Program_t m, int tag, bool title) : Graph(m, title), tag_(tag) { open_.onClick = [this] { m_.s.envelope = "AMPENV"; m_.s.openTab("Envelopes"); }; setTitle("Envelope"); }
    void paint(Graphics& g) override {
        auto& s = screen(); frame(g, "AMP ENV"); auto r = plot(); drawGrid(g, r); calc(); Path l; l.startNewSubPath(r.getX() + 4, zero_); for (int i = 0; i < 7; ++i) { if (i == 4) l.lineTo(hold_, points_[3].y); l.lineTo(points_[size_t(i)]); } Path f = l; f.lineTo(points_[6].x, zero_); f.closeSubPath(); bool natural = tag_ == prog::AMPENV && m_.read(prog::ampModeField()) == 1;
        float a = natural ? .3f : 1.f; g.setColour(s.c1.withAlpha(.16f * a)); g.fillPath(f); g.setColour(s.c1.withAlpha(a)); g.strokePath(l, PathStrokeType(2)); if (!natural) for (int i = 0; i < 7; ++i) { auto b = Rectangle<float>(11, 11).withCentre(points_[size_t(i)]); g.setColour(i == held_ || i == over_ ? s.c1 : s.bg); g.fillRect(b); g.setColour(s.c1); g.drawRect(b, 2); }
        if (natural) { Rectangle<float> b(r.getCentreX() - 140, r.getCentreY() - 14, 280, 28); g.setColour(s.bg); g.fillRect(b); g.setColour(s.line); g.drawRect(b, 1); text(g, "Natural envelope of the sample", b, 12, s.text, J::centred); } below(g, { "Att1-3", "Dec1", "Rel1-3" });
    }
    void mouseMove(const MouseEvent& e) override { int n = near(e.position); if (n != over_) { over_ = n; repaint(); } setMouseCursor(n < 0 ? MouseCursor::NormalCursor : MouseCursor::UpDownLeftRightResizeCursor); if (n >= 0) tell(n); }
    void mouseExit(const MouseEvent&) override { over_ = -1; repaint(); }
    void mouseDown(const MouseEvent& e) override {
        if (tag_ == prog::AMPENV && m_.read(prog::ampModeField()) == 1) { if (auto q = m_.get()) m_.s.session().edit(prog::set(q, m_.layer(), prog::ampModeField(), 0), "Envelope mode"); m_.s.say("The layer has its own amplitude envelope now."); return; }
        held_ = near(e.position); if (held_ < 0) return; auto& p = prog::envelope(tag_).points[size_t(held_)]; time_ = m_.read(p.time); level_ = p.level ? m_.read(*p.level) : 0; }
    void mouseDrag(const MouseEvent& e) override {
        auto q = m_.get(); if (held_ < 0 || !q) return; auto& p = prog::envelope(tag_).points[size_t(held_)]; double f = e.mods.isShiftDown() ? .2 : 1; int t = time_ + roundToInt(e.getDistanceFromDragStartX() / 4. * f), v = level_ - roundToInt(e.getDistanceFromDragStartY() * f / (plot().getHeight() * .92) * (hi_ - lo_));
        auto put = [&](const prog::Field& x, int n) { auto [lo, hi] = prog::limits(*q, m_.layer(), x); n = jlimit(lo, hi, n); if (x.kind == prog::Kind::Num) for (int k : prog::scale(x.scale).skip) if (n == k) n = 0; q = prog::set(q, m_.layer(), x, n); }; put(p.time, t); if (p.level) put(*p.level, v); m_.s.session().edit(q, "Envelope", "env" + std::to_string(tag_ * 10 + held_)); tell(held_); }
    void mouseUp(const MouseEvent&) override { held_ = -1; repaint(); }
private:
    void tell(int i) { auto& p = prog::envelope(tag_).points[size_t(i)]; m_.s.say(u8(p.name) + ": " + m_.shown(p.time) + (p.level ? ", " + m_.shown(*p.level) : String()) + ". Drag to change, with Shift for small steps."); }
    int near(Point<float> p) { calc(); int n = -1; float d = 16; for (int i = 0; i < 7; ++i) if (float x = points_[size_t(i)].getDistanceFrom(p); x < d) { d = x; n = i; } return n; }
    void calc() {
        auto& e = prog::envelope(tag_); std::array<double, 7> lv{}, tm{}; hi_ = 100; lo_ = 0; double sum = 0; for (size_t i = 0; i < 7; ++i) { auto& p = e.points[i]; lv[i] = p.level ? number(*p.level, m_.read(*p.level)) : 0; tm[i] = std::sqrt(std::max(0., number(p.time, m_.read(p.time)))); sum += tm[i]; hi_ = std::max(hi_, lv[i]); if (lv[i] < 0) lo_ = -100; }
        double hold = std::max(.35, sum * .16), w = sum + hold; auto r = plot().reduced(4, 6); auto y = [&](double v) { return float(r.getY() + (hi_ - v) / (hi_ - lo_) * r.getHeight()); }; double x = r.getX(); zero_ = y(0);
        for (size_t i = 0; i < 7; ++i) { if (i == 4) { x += hold / w * r.getWidth(); hold_ = float(x); } x += tm[i] / w * r.getWidth(); points_[i] = { float(x), y(lv[i]) }; } }
    int tag_, held_ = -1, over_ = -1, time_ = 0, level_ = 0; std::array<Point<float>, 7> points_; float zero_ = 0, hold_ = 0; double hi_ = 100, lo_ = 0;
};
/** the response of a filter, the curve of a shaper or the wave of an oscillator. It shows the idea, it is not a measurement. */
class CurveGraph : public Graph {
public:
    explicit CurveGraph(Program_t m) : Graph(m, true) { open_.onClick = [this] { m_.s.block = shown_; m_.s.subPage = 0; m_.s.refresh(); }; }
    void paint(Graphics& g) override {
        auto q = m_.get(); if (!q) return; auto bl = prog::blocks(*q, m_.layer()); if (bl.empty()) return; const prog::Block* b = nullptr; auto shape = [](const prog::Block& x) { return shapeOf(u8(prog::functionName(x.code))); }; auto plain = [&](const prog::Block& x) { auto s = shape(x); return s == Shape::Amp || s == Shape::None; };
        for (auto& x : bl) if (x.block == m_.s.block && !plain(x)) b = &x; if (!b) for (auto& x : bl) if (shape(x) <= Shape::Peak) { b = &x; break; } if (!b) for (auto& x : bl) if (!plain(x)) { b = &x; break; } if (!b) b = &bl[0];
        shown_ = b->block; auto n = u8(prog::functionName(b->code)); auto k = shape(*b); auto val = [&](const char* page, double other) { for (auto& p : b->pages) if (p.page == page) { auto& f = firstOf(p); return number(f, m_.read(f)); } return other; };
        double fc = val("FRQ", 800), rq = std::pow(10, val("RES", 0) / 20), wd = val("WID", 1.2), ga = val("AMP", 6); bool filter = k <= Shape::All; auto& s = screen(); frame(g, (filter ? "FILTER: " : k == Shape::Shaper ? "SHAPE: " : k == Shape::Osc ? "WAVE: " : "BLOCK: ") + n); auto r = plot(); drawGrid(g, r); Path c;
        for (int i = 0; i <= 160; ++i) {
            double y; if (filter) { double f = 20 * std::pow(1000, i / 160.), x = f / fc, qq = std::max(.35, rq * .8), den = std::sqrt(std::pow(1 - x * x, 2) + std::pow(x / qq, 2)), oc = std::log2(x) / std::max(.15, wd), h = 1;
                switch (k) { case Shape::Low: h = n.contains("4POLE") ? 1 / den / std::sqrt(1 + std::pow(x, 4)) : n == "LOPASS" ? 1 / std::sqrt(1 + x * x) : 1 / den; break; case Shape::High: h = n == "HIPASS" ? x / std::sqrt(1 + x * x) : x * x / den; break; case Shape::Band: h = 1 / (1 + oc * oc * 4); break; case Shape::Notch: h = std::max(.004, 1 - 1 / (1 + oc * oc * 6)); break;
                    case Shape::Peak: h = std::pow(10, ga / 20 / (n.contains("BASS") ? 1 + x * x : n.contains("TREBLE") ? 1 + 1 / (x * x) : 1 + oc * oc * 4)); break; default: break; } y = jlimit(4., 198., 60 - 20 * std::log10(h) * 3);
            } else { double x = i / 80. - 1, am = val("AMT", val("DRV", val("WRP", 1))), saw = std::fmod((x + 1) * 1.5, 1); y = 100 - 86 * (k == Shape::Osc ? n.contains("SAW") || n.contains("SW") || n.contains("SYNC") ? saw * 2 - 1 : n.contains("SQ") || n.contains("PWM") ? (saw < val("PWM", 50) / 100 ? 1 : -1) : std::sin(x * 9.42) : k == Shape::Shaper ? n.contains("DIST") ? std::tanh(x * (1 + std::max(0., am) / 8)) : std::sin(x * std::max(.1, std::abs(am)) * 3.14) : x); }
            float px = r.getX() + r.getWidth() * float(i) / 160, py = r.getY() + r.getHeight() * float(y) / 200; if (i) c.lineTo(px, py); else c.startNewSubPath(px, py); }
        Path f = c; f.lineTo(r.getBottomRight()); f.lineTo(r.getBottomLeft()); f.closeSubPath(); g.setColour(s.c2.withAlpha(.16f)); g.fillPath(f); g.setColour(s.c2); g.strokePath(c, PathStrokeType(2)); if (filter) below(g, { "20Hz", "20kHz" });
    }
private: int shown_ = -1;
};
class ModGraph : public Graph {
public:
    explicit ModGraph(Program_t m) : Graph(m, true) { open_.onClick = [this] { m_.s.openTab("LFO+"); }; }
    void paint(Graphics& g) override {
        auto& s = screen(); frame(g, "LFO1/2 AND MOD"); auto all = plot(); auto r = all.withWidth(all.getWidth() * .3f); drawGrid(g, r); for (int n : { 2, 1 }) { g.setColour(n == 1 ? s.c1 : s.c2); g.strokePath(wave(n, r), PathStrokeType(2)); } text(g, "LFO1", { r.getX(), r.getBottom() + 4, 40, 14 }, 12, s.c1); text(g, "LFO2", { r.getX() + 45, r.getBottom() + 4, 40, 14 }, 12, s.c2);
        routes_ = routes(m_); auto l = all.withTrimmedLeft(r.getWidth() + 14).withBottom(float(getHeight() - 6)); rows_.clear(); if (routes_.empty()) { text(g, "No modulation yet.", l.withHeight(20), 12, s.mut); text(g, "Click a block and", l.withHeight(20).translated(0, 22), 12, s.mut); text(g, "choose Source 1.", l.withHeight(20).translated(0, 44), 12, s.mut); }
        for (size_t i = 0; i < routes_.size() && i < 4; ++i) { auto x = l.removeFromTop(31); rows_.push_back(x); if (int(i) == over_) { g.setColour(s.track.withAlpha(.5f)); g.fillRect(x); } auto& o = routes_[i]; text(g, o.source + " > " + o.target, x.withTrimmedRight(70), 12, s.text); text(g, o.amount, x, 12, s.text, J::centredRight); }
        if (routes_.size() > 4) text(g, String(routes_.size() - 4) + " more", l.withHeight(18), 12, s.mut);
    }
    void mouseMove(const MouseEvent& e) override { int n = -1; for (size_t i = 0; i < rows_.size(); ++i) if (rows_[i].contains(e.position)) n = int(i); if (n != over_) { over_ = n; repaint(); } } void mouseExit(const MouseEvent&) override { over_ = -1; repaint(); }
    void mouseUp(const MouseEvent& e) override { for (size_t i = 0; i < rows_.size(); ++i) if (rows_[i].contains(e.position)) { m_.s.block = routes_[i].block; m_.s.subPage = routes_[i].page; m_.s.refresh(); return; } }
private:
    Path wave(int n, Rectangle<float> r) {
        auto q = m_.get(); bool shared = n == 2 && m_.read(prog::field("common", "globals"), prog::Global); int layer = shared ? prog::Global : m_.layer(); const prog::Modulator* mod = nullptr; for (auto& x : prog::modulators(shared)) if (x.tag == (n == 1 ? prog::LFO1 : prog::LFO2)) mod = &x; Path p; if (!mod || !q) return p;
        auto v = [&](const char* id) { auto* f = find(mod->fields, id); return std::pair{ f, m_.read(*f, layer) }; }; auto [sf, sv] = v("shape"); auto name = u8(sf->text(sv)); auto [rf, rv] = v("minRate"); double cyc = jlimit(1., 5., number(*rf, rv) / 2), ph = v("phase").second / 4.;
        for (int i = 0; i <= 200; ++i) { double t = std::fmod(i / 200. * cyc + ph, 1), y = 0; int st = name.contains("Step") ? name.retainCharacters("0123456789").getIntValue() : 0; if (name.contains("Sine")) y = std::sin(t * 6.2832); else if (name.contains("Square")) y = t < .5 ? 1 : -1; else if (name.contains("Tri")) y = t < .25 ? t * 4 : t < .75 ? 2 - t * 4 : t * 4 - 4; else if (name.contains("Rise")) y = t * 2 - 1; else if (name.contains("Fall")) y = 1 - t * 2; else if (st > 1) y = std::floor(t * st) / (st - 1) * 2 - 1; if (name.startsWith("+")) y = (y + 1) / 2;
            float px = r.getX() + r.getWidth() * float(i) / 200, py = r.getCentreY() - float(y) * r.getHeight() * .4f; if (i) p.lineTo(px, py); else p.startNewSubPath(px, py); } return p; }
    std::vector<Route> routes_; std::vector<Rectangle<float>> rows_; int over_ = -1;
};
class Row3 : public Component { public: std::vector<std::unique_ptr<Component>> c; void resized() override { int w = (getWidth() - 24) / 11, x = 0; for (size_t i = 0; i < c.size(); ++i) { int q = i + 1 == c.size() ? getWidth() - x : roundToInt(w * 3.45); c[i]->setBounds(x, 0, q, getHeight()); x += q + 12; } } };
/** the title of the selected block, with its pages */
class BlockBar : public Component { public: Buttons b; String title; BlockBar(std::vector<Buttons::Item> l, String t) : b(std::move(l)), title(t) { addAndMakeVisible(b); } void resized() override { b.setBounds(getLocalBounds().withTrimmedLeft(titleWidth())); } int titleWidth() const { return title.length() * 9 + 16; } void paint(Graphics& g) override { text(g, title, getLocalBounds().withHeight(28).toFloat(), 12, screen().c2); } };

class ProgramPage : public Stack {
public:
    ProgramPage(Screen& s, const String& tab) : Stack(s), m{ s } {
        auto& c = s.cells; int l = s.layer; auto q = m.get(); int alg = m.read(prog::algorithmField()); bool stereo = m.read(prog::field("keymap", "stereo")) != 0, global = m.read(prog::field("common", "globals"), prog::Global) != 0;
        auto cells = [&](const prog::Fields& f, int layer) { std::vector<Cell> o; for (auto& x : f) if (x.when.empty() || (x.when == "stereo" && stereo)) o.push_back(c.program(layer, x)); return o; };
        auto cards = [&](std::vector<Cards::Card> v, int w = 310) { auto k = std::make_unique<Cards>(s, std::move(v), w); auto* k2 = k.get(); stack(std::move(k), [k2](int x) { return k2->heightFor(x); }); };
        auto algorithm = [&] { stack(std::make_unique<AlgorithmView>(m), [](int) { return 166; }); }; bool open = s.block >= 0; // its knobs and a line of buttons need more room
        if (tab == "Overview") {
            algorithm(); auto g = std::make_unique<Row3>(); g->c.push_back(std::make_unique<EnvelopeGraph>(m, prog::AMPENV, true)); g->c.push_back(std::make_unique<CurveGraph>(m)); g->c.push_back(std::make_unique<ModGraph>(m)); for (auto& x : g->c) g->addAndMakeVisible(*x); stack(std::move(g), [open](int) { return open ? 178 : 200; });
            auto bl = prog::blocks(*q, l); if (s.block >= 0) {
                std::vector<Buttons::Item> b; String title = "PITCH"; prog::Fields f = prog::group("pitch"); std::vector<Cell> knobs;
                for (auto& x : bl) if (x.block == s.block) {
                    title = u8(prog::functionName(x.code)); f.clear(); b.push_back({ "Change Function", [this, x] { std::vector<Option> o; for (int k : x.choices) o.push_back({ k, u8(prog::functionName(k)), "", false }); auto mm = m; int block = x.block; screen.choose("Function in F" + String(block) + (x.width > 1 ? "-F" + String(block + x.width - 1) : String()), o, x.code, [mm, block](int k) { if (auto p = mm.get()) { mm.s.subPage = 0; mm.s.session().edit(prog::setFunction(p, mm.layer(), block, k), "Function"); } }); } });
                    if (x.pages.size() > 1) for (size_t i = 0; i < x.pages.size(); ++i) b.push_back({ "F" + String(x.pages[i].block) + " " + u8(prog::pageName(x.pages[i].page)), [this, i] { screen.subPage = int(i); screen.refresh(); }, int(i) == s.subPage });
                    if (!x.pages.empty()) { auto& pg = x.pages[size_t(jlimit(0, int(x.pages.size()) - 1, s.subPage))]; f = prog::inputFields(pg.block, pg.page); } }
                b.push_back({ "Main Controls", [this] { screen.block = -1; screen.refresh(); } }); stack(std::make_unique<BlockBar>(std::move(b), title), [](int) { return 28; }); knobs = cells(f, l); int n = jlimit(8, 11, int(knobs.size())); auto k = std::make_unique<Knobs>(s, std::move(knobs), n); auto* k2 = k.get(); stack(std::move(k), [k2](int w) { return k2->heightFor(w); });
            } else {
                std::vector<Cell> k; auto add = [&](const prog::Field& f, const String& name) { auto x = c.program(l, f, name); k.push_back(std::move(x)); }; if (prog::usesKeymap(alg)) { add(prog::field("pitch", "coarse"), "Pitch"); add(prog::field("pitch", "fine"), "Fine"); }
                std::map<String, int> seen; for (auto& b : bl) for (auto& p : b.pages) ++seen[u8(prog::pageName(p.page))]; for (auto& b : bl) for (auto& p : b.pages) { auto n = u8(prog::pageName(p.page)); add(firstOf(p), seen[n] > 1 ? "F" + String(p.block) + " " + n : n); }
                auto& e = prog::envelope(prog::AMPENV); for (auto [i, n] : { std::pair{ 0, "Attack" }, { 3, "Decay" }, { 4, "Release" } }) if (k.size() < 8) add(e.points[size_t(i)].time, n); auto v = std::make_unique<Knobs>(s, std::move(k)); auto* v2 = v.get(); stack(std::move(v), [v2](int w) { return v2->heightFor(w); });
            }
        } else if (tab == "Envelopes") {
            std::vector<Buttons::Item> b; for (auto* n : { "AMPENV", "ENV2", "ENV3", "Envelope Control" }) b.push_back({ n, [this, n] { screen.envelope = n; screen.refresh(); }, s.envelope == n }); stack(std::make_unique<Buttons>(std::move(b)), [](int) { return 28; });
            if (s.envelope == "Envelope Control") { std::vector<Cards::Card> v{ { "AMPENV mode", { c.program(l, prog::ampModeField()) } } }; for (auto& x : prog::envctlGroups()) v.push_back({ u8(x.id), cells(x.fields, l) }); cards(v); }
            else { int tag = s.envelope == "AMPENV" ? prog::AMPENV : s.envelope == "ENV2" ? prog::ENV2 : prog::ENV3; stack(std::make_unique<EnvelopeGraph>(m, tag, false), [](int) { return 220; }); auto& e = prog::envelope(tag); std::vector<Cards::Card> v{ { "Attack", {} }, { "Decay and loop", {} }, { "Release", {} } }; for (size_t i = 0; i < 7; ++i) { auto& to = v[i < 3 ? 0 : i == 3 ? 1 : 2].cells; to.push_back(c.program(l, e.points[i].time)); if (e.points[i].level) to.push_back(c.program(l, *e.points[i].level)); } v[1].cells.push_back(c.program(l, e.loop)); v[1].cells.push_back(c.program(l, e.count)); if (tag == prog::AMPENV) v[1].cells.push_back(c.program(l, prog::ampModeField(), "Envelope mode")); cards(v); }
        } else if (tab == "LFO+") {
            std::vector<Cards::Card> v; std::set<int> shared; if (global) for (auto& x : prog::modulators(true)) { shared.insert(x.tag); } for (auto& x : prog::modulators(false)) if (!shared.count(x.tag)) v.push_back({ u8(x.name), cells(x.fields, l) }); if (global) for (auto& x : prog::modulators(true)) v.push_back({ u8(x.name) + " (all layers)", cells(x.fields, prog::Global) }); cards(v, 340);
        } else if (tab == "Keymap") {
            int id = m.read(prog::field("keymap", "keymap")), id2 = m.read(prog::field("keymap", "keymap2")); std::vector<Buttons::Item> b; auto edit = [&](int n, const String& t) { int h = makeHash(n, Keymap_); if (n && s.session().get()->at(h)) b.push_back({ t, [this, h] { screen.session().enter(h); } });
                else if (library::Ref r{ library::RomKeymaps, h }; n && screen.p.library().entry(r)) b.push_back({ t == "Edit This Keymap" ? "Edit a Copy" : "Edit a Copy of the Second", [this, r, second = t != "Edit This Keymap"] { auto& ss = screen.session(); int own = ss.bring(r); if (auto q = as<Program>(ss.focus())) { ss.edit(prog::set(q, screen.layer, prog::field("keymap", second ? "keymap2" : "keymap"), hashID(own)), "Keymap"); ss.enter(own); } } }); }; edit(id, "Edit This Keymap"); if (stereo && id2 != id) edit(id2, "Edit Second Keymap");
            b.push_back({ "New Keymap", [this] { auto& se = screen.session(); int n = 200; std::set<int> used; for (auto& e : se.choices(Keymap_)) used.insert(e.id()); while (used.count(n)) ++n; if (n > 999) return; auto k = keymap::newKeymap(n, "New Keymap"); if (auto p = m.get()) { se.edit(k, "New Keymap", "newkm"); se.edit(prog::set(p, m.layer(), prog::field("keymap", "keymap"), n), "New Keymap", "newkm"); se.enter(k->hash); } } });
            stack(std::make_unique<Buttons>(std::move(b), id < 200 && id ? "Built-in keymaps cannot be edited yet." : ""), [](int) { return 28; }); cards({ { "Keymap", cells(prog::group("keymap"), l) }, { "Pitch", cells(prog::group("pitch"), l) } }, 440);
        } else if (tab == "Layer") {
            int n = q->layers(); auto act = [this](const char* label, std::function<prog::Ptr(prog::Ptr)> f, int to) { return [this, label, f, to] { if (auto p = m.get()) { try { screen.session().edit(f(p), label); if (to >= 0) screen.layer = to; screen.refresh(); } catch (const std::exception& e) { screen.say(u8(e.what())); } } }; };
            stack(std::make_unique<Buttons>(std::vector<Buttons::Item>{ { "New Layer", act("New Layer", [](auto p) { return prog::addLayer(p); }, n) }, { "Duplicate", act("Duplicate Layer", [l](auto p) { return prog::duplicateLayer(p, l); }, l + 1) }, { "Import Layer", [this] { screen.action("import-layer"); } }, { "Move Up", act("Move Layer", [l](auto p) { return prog::moveLayer(p, l, l - 1); }, l - 1), false, l > 0 }, { "Move Down", act("Move Layer", [l](auto p) { return prog::moveLayer(p, l, l + 1); }, l + 1), false, l + 1 < n }, { "Delete Layer", act("Delete Layer", [l](auto p) { return prog::deleteLayer(p, l); }, jmax(0, l - 1)), false, n > 1 } }), [](int) { return 28; });
            std::vector<Cards::Card> v; for (auto [id, name] : { std::pair{ "range", "Key and velocity range" }, { "playing", "Playing" }, { "enable", "Enable" }, { "pedals", "Pedals and release" }, { "vtrig", "Velocity triggers" }, { "crossfade", "Crossfade" } }) v.push_back({ name, cells(prog::group(id), l) }); cards(v, 340);
        } else if (tab == "Output") { std::vector<Cards::Card> v; if (prog::doubleOutput(alg)) { v.push_back({ "Upper wire (F4)", cells(prog::outputFields(4), l) }); v.push_back({ "Lower wire (F3)", cells(prog::outputFields(3), l) }); } else v.push_back({ "Output", cells(prog::outputFields(4), l) }); cards(v, 400);
        } else if (tab == "Effect") { stack(std::make_unique<Buttons>(effectButtons(s, m.read(prog::field("effect", "effect"), prog::Global), [this](int n) { if (auto p = m.get()) screen.session().edit(prog::set(p, prog::Global, prog::field("effect", "effect"), n), "New Effect", "newfx"); })), [](int) { return 28; }); cards({ { "Effect", cells(prog::group("effect"), prog::Global) }, { "Modulation of parameter A", cells(prog::group("fxmodA"), prog::Global) }, { "Modulation of parameter B", cells(prog::group("fxmodB"), prog::Global) } }, 400); }
        else if (tab == "Common") cards({ { "Program", cells(prog::group("common"), prog::Global) } }, 400);
        if (s.range) s.range(m.read(prog::field("range", "loKey")), m.read(prog::field("range", "hiKey")));
    }
private: Program_t m;
};
}
std::unique_ptr<Page> programPage(Screen& s, const String& tab) { return std::make_unique<ProgramPage>(s, tab); }
}
