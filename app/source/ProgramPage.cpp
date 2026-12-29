// The editor of a program on one page: the layers, the signal path with its knobs, the effect, the modulation sources, and what makes them.
#include <cmath>
#include "Screen.h"
#include "core/keymap_edit.h"
#include "core/program.h"

namespace ui {
using namespace kv; using J = Justification; using look::text; namespace ink = look::ink;
namespace {
String u8(const std::string& s) { return String::fromUTF8(s.c_str()); }
enum class Shape { Low, High, Band, Notch, Peak, All, Shaper, Amp, Osc, None };
Shape shapeOf(const String& n) {
    auto has = [&](std::initializer_list<const char*> l) { for (auto* x : l) if (n.contains(x)) return true; return false; }; bool osc = n.contains("OSC");
    return has({ "LOPAS", "LOWPASS", "LPGATE", "LP2RES", "LPCLIP", "STEEP" }) ? Shape::Low : n.contains("HIPAS") ? Shape::High : has({ "BANDPASS", "BAND2", "TWIN" }) ? Shape::Band : n.contains("NOTCH") ? Shape::Notch : has({ "PARA", "STIM" }) ? Shape::Peak : has({ "ALPASS", "ALLPASS" }) ? Shape::All
        : !osc && has({ "SHAP", "SHP", "DIST", "DST", "WRAP" }) ? Shape::Shaper : !osc && has({ "AMP", "GAIN", "PANNER", "XFADE" }) ? Shape::Amp : n == "NONE" ? Shape::None : Shape::Osc;
}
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
struct Program_t { Screen& s; prog::Ptr get() const { return as<Program>(s.object()); } int layer() const { return s.layer; } int read(const prog::Field& f, int l = -9) const { auto q = get(); int n = l == -9 ? layer() : l; return q && n < q->layers() ? prog::get(*q, n, f) : 0; } String shown(const prog::Field& f, int l = -9) const { return u8(f.text(read(f, l))); } };
const prog::Field* find(const prog::Fields& l, const char* id) { for (auto& f : l) if (f.id == id) return &f; return nullptr; }
double number(const prog::Field& f, int v) { if (f.kind == prog::Kind::Freq) return 440 * std::pow(2, (v + 60 - 69) / 12.); return prog::scale(f.scale).num(v).value_or(0); }
}

void drawAlgorithm(Graphics& g, Rectangle<float> r, int a, Colour c) {
    Geometry m(a); auto t = AffineTransform::scale(r.getWidth() / 1000, r.getHeight() / 96).translated(r.getX(), r.getY()); g.setColour(c); auto box = [&](float x0, float x1) { g.drawRect(Rectangle<float>(x0, 16, x1 - x0, 64).transformedBy(t), 1.f); };
    if (m.keymap) { box(0, Geometry::U); box(Geometry::left(1), Geometry::left(1) + Geometry::U); } for (size_t i = 0; i < m.starts.size(); ++i) { auto b = m.block(i); box(b.getX(), b.getRight()); } box(Geometry::out(), Geometry::out() + .8f * Geometry::U); for (auto& l : m.lines) g.strokePath(l.path, PathStrokeType(1), t);
}
namespace {
Colour sourceColour(int v) {
    if (v == 0) return ink::dim; if ((v >= 114 && v <= 117) || (v >= 40 && v <= 41) || (v >= 60 && v <= 61)) return ink::yellow; if (v == 110 || v == 111 || v == 38) return ink::green; if (v == 112 || v == 113 || v == 118 || v == 119 || v == 39 || v == 42) return ink::purple; if (v >= 120 && v <= 126) return ink::orange; if (v >= 127) return v >= 129 && v <= 132 ? ink::pink : ink::text; return ink::pink; }
/** the sources of the strip in the middle, with others that are the same in another form */
struct Tile { const char* name; int source; std::vector<int> also; int section; const Colour& colour; };
const std::vector<Tile>& tiles() {
    static const std::vector<Tile> t{ { "VEL", 100, { 101, 105, 130 }, 5, ink::pink }, { "KEY", 98, { 99, 129, 131, 132 }, 5, ink::pink }, { "PWHEEL", 35, { 37 }, -1, ink::pink }, { "MWHEEL", 1, { 36 }, -1, ink::pink }, { "PRESS", 33, { 34, 102, 103 }, -1, ink::pink }, { "DATA", 6, {}, -1, ink::pink }, { "AMPENV", 120, {}, 0, ink::orange }, { "ENV2", 121, {}, 0, ink::orange }, { "ENV3", 122, {}, 0, ink::orange },
        { "LFO1", 114, { 115 }, 2, ink::yellow }, { "LFO2", 116, { 117, 40, 41 }, 2, ink::yellow }, { "ASR1", 110, {}, 3, ink::green }, { "ASR2", 111, { 38 }, 3, ink::green }, { "FUN1", 112, {}, 4, ink::purple }, { "FUN2", 113, { 39 }, 4, ink::purple }, { "FUN3", 118, {}, 4, ink::purple }, { "FUN4", 119, { 42 }, 4, ink::purple } }; return t;
}
/** the first value of a page, which says the most about a block */
const prog::Fields& fieldsOf(const prog::Block::Page& p) { static std::map<std::pair<int, std::string>, prog::Fields> all; auto& l = all[{ p.block, p.page }]; if (l.empty()) l = prog::inputFields(p.block, p.page); return l; }
bool shared(Program_t m, int tag) { if (!m.read(prog::field("common", "globals"), prog::Global)) return false; for (auto& x : prog::modulators(true)) if (x.tag == tag) return true; return false; }
/** a modulator of the layer, or the one that all layers have in its place */
std::pair<const prog::Modulator*, int> modulator(Program_t m, int tag) { bool s = shared(m, tag); for (auto& x : prog::modulators(s)) if (x.tag == tag) return { &x, s ? prog::Global : m.layer() }; return { nullptr, 0 }; }
/** all sources that something in the layer uses */
std::set<int> used(Program_t m) {
    std::set<int> o; auto q = m.get(); if (!q) return o; auto look = [&](const prog::Fields& l, int layer) { bool noFun = false; for (auto& f : l) if (f.id == "fun") noFun = m.read(f, layer) == 0; if (!noFun) for (auto& f : l) if (f.kind == prog::Kind::Source) o.insert(m.read(f, layer)); };
    bool natural = m.read(prog::ampModeField()) == 1; if (!natural) o.insert(120); if (prog::usesKeymap(m.read(prog::algorithmField()))) look(prog::group("pitch"), m.layer()); for (auto& b : prog::blocks(*q, m.layer())) for (auto& p : b.pages) { look(fieldsOf(p), m.layer()); auto* v = find(fieldsOf(p), "velTrack"); auto* k = find(fieldsOf(p), "keyTrack"); if (v && m.read(*v)) o.insert(100); if (k && m.read(*k)) o.insert(98); }
    for (auto* g : { "playing", "enable", "crossfade", "keymap" }) look(prog::group(g), m.layer()); for (auto& g : prog::envctlGroups()) look(g.fields, m.layer()); for (auto* g : { "effect", "fxmodA", "fxmodB" }) look(prog::group(g), prog::Global);
    for (int round = 0; round < 3; ++round) for (int tag : { int(prog::LFO1), int(prog::LFO2), int(prog::FUN1), int(prog::FUN2), int(prog::FUN3), int(prog::FUN4) }) { static const std::map<int, std::vector<int>> of{ { prog::LFO1, { 114, 115 } }, { prog::LFO2, { 116, 117, 40, 41 } }, { prog::FUN1, { 112 } }, { prog::FUN2, { 113, 39 } }, { prog::FUN3, { 118 } }, { prog::FUN4, { 119, 42 } } }; for (int s : of.at(tag)) if (o.count(s)) if (auto [x, l] = modulator(m, tag); x) look(x->fields, l); }
    o.erase(0); return o;
}
bool uses(const std::set<int>& u, const Tile& t) { if (u.count(t.source)) return true; for (int a : t.also) if (u.count(a)) return true; return false; }

// ---------------------------------------------------------------- pictures
Path envelopePath(Program_t m, int tag, Rectangle<float> r, std::array<Point<float>, 7>* points = nullptr, float* zero = nullptr, double* low = nullptr, double* high = nullptr) {
    auto& e = prog::envelope(tag); std::array<double, 7> lv{}, tm{}; double hi = 100, lo = 0, sum = 0; for (size_t i = 0; i < 7; ++i) { auto& p = e.points[i]; lv[i] = p.level ? number(*p.level, m.read(*p.level)) : 0; tm[i] = std::sqrt(std::max(0., number(p.time, m.read(p.time)))); sum += tm[i]; hi = std::max(hi, lv[i]); if (lv[i] < 0) lo = -100; }
    double hold = std::max(.35, sum * .16), w = sum + hold, x = r.getX(); auto y = [&](double v) { return float(r.getY() + (hi - v) / (hi - lo) * r.getHeight()); }; Path p; p.startNewSubPath(r.getX(), y(0)); std::array<Point<float>, 7> pt;
    for (size_t i = 0; i < 7; ++i) { if (i == 4) { x += hold / w * r.getWidth(); p.lineTo(float(x), pt[3].y); } x += tm[i] / w * r.getWidth(); pt[i] = { float(x), y(lv[i]) }; p.lineTo(pt[i]); }
    if (points) *points = pt; if (zero) *zero = y(0); if (low) *low = lo; if (high) *high = hi; return p;
}
Path lfoPath(Program_t m, int tag, Rectangle<float> r) {
    auto [mod, layer] = modulator(m, tag); Path p; if (!mod) return p; auto v = [&, mod = mod, layer = layer](const char* id) { auto* f = find(mod->fields, id); return std::pair{ f, m.read(*f, layer) }; }; auto [sf, sv] = v("shape"); auto name = u8(sf->text(sv)); auto [rf, rv] = v("minRate"); double cyc = jlimit(1., 5., number(*rf, rv) / 2), ph = v("phase").second / 4.;
    for (int i = 0; i <= 200; ++i) { double t = std::fmod(i / 200. * cyc + ph, 1), y = 0; int st = name.contains("Step") ? name.retainCharacters("0123456789").getIntValue() : 0; if (name.contains("Sine")) y = std::sin(t * 6.2832); else if (name.contains("Square")) y = t < .5 ? 1 : -1; else if (name.contains("Tri")) y = t < .25 ? t * 4 : t < .75 ? 2 - t * 4 : t * 4 - 4; else if (name.contains("Rise")) y = t * 2 - 1; else if (name.contains("Fall")) y = 1 - t * 2; else if (st > 1) y = std::floor(t * st) / (st - 1) * 2 - 1; if (name.startsWith("+")) y = (y + 1) / 2;
        float px = r.getX() + r.getWidth() * float(i) / 200, py = r.getCentreY() - float(y) * r.getHeight() / 2; if (i) p.lineTo(px, py); else p.startNewSubPath(px, py); }
    return p;
}
Path asrPath(Program_t m, int tag, Rectangle<float> r) {
    auto [mod, layer] = modulator(m, tag); Path p; if (!mod) return p; auto t = [&, mod = mod, layer = layer](const char* id) { auto* f = find(mod->fields, id); return std::sqrt(std::max(0., number(*f, m.read(*f, layer)))); }; double d = t("delay"), a = t("attack"), e = t("release"), h = std::max(.5, (d + a + e) * .3), k = r.getWidth() / (d + a + h + e + .001); double x = r.getX(); p.startNewSubPath(r.getBottomLeft()); p.lineTo(float(x += d * k), r.getBottom()); p.lineTo(float(x += a * k), r.getY()); p.lineTo(float(x += h * k), r.getY()); p.lineTo(float(x += e * k), r.getBottom()); p.lineTo(r.getBottomRight()); return p;
}
/** a small picture of a source: the shape of an envelope or an LFO, or a slope for a controller */
void drawSource(Graphics& g, Program_t m, int source, Rectangle<float> r, Colour c) {
    auto line = [&](Path p) { g.setColour(c); g.strokePath(p, PathStrokeType(1.8f, PathStrokeType::curved)); };
    switch (source) {
        case 120: case 121: case 122: look::curve(g, envelopePath(m, source == 120 ? prog::AMPENV : source == 121 ? prog::ENV2 : prog::ENV3, r), r.getBottom(), c, 1.8f); return;
        case 114: case 115: line(lfoPath(m, prog::LFO1, r)); return; case 116: case 117: case 40: case 41: line(lfoPath(m, prog::LFO2, r)); return;
        case 110: look::curve(g, asrPath(m, prog::ASR1, r), r.getBottom(), c, 1.8f); return; case 111: case 38: look::curve(g, asrPath(m, prog::ASR2, r), r.getBottom(), c, 1.8f); return;
        case 0: g.setColour(ink::line); g.fillRect(r.withHeight(1.5f).withCentre(r.getCentre())); return;
        default: if (source >= 112 && source <= 119) { int tag = source == 112 ? prog::FUN1 : source == 113 ? prog::FUN2 : source == 118 ? prog::FUN3 : prog::FUN4; auto [mod, l] = modulator(m, tag); if (mod) { g.setColour(c == ink::track || c == ink::line ? ink::dim : c); g.setFont(look::font(12.5f)); g.drawFittedText(m.shown(mod->fields[0], l), r.toNearestInt(), J::centred, 2, .7f); } return; }
            Path p; p.startNewSubPath(r.getBottomLeft()); p.lineTo(r.getTopRight()); look::curve(g, p, r.getBottom(), c, 1.8f); }
}
/** the response of a filter, the curve of a shaper or the wave of an oscillator. It shows the idea, it is not a measurement. */
void drawBlock(Graphics& g, Program_t m, const prog::Block& b, Rectangle<float> r) {
    auto n = u8(prog::functionName(b.code)); auto k = shapeOf(n); auto val = [&](const char* page, double other) { for (auto& p : b.pages) if (p.page == page) { auto& f = fieldsOf(p).front(); return number(f, m.read(f)); } return other; };
    if (k == Shape::None) { g.setColour(ink::teal); g.fillRect(r.withHeight(1.8f).withCentre(r.getCentre())); return; }
    if (n.contains("PANNER") || n.contains("XFADE")) { double v = val("POS", val("XFD", 0)) / 100; Point<float> c(r.getCentreX(), r.getBottom() - 8); float q = jmin(r.getWidth() / 2 - 16, r.getHeight() - 14); Path a; a.addCentredArc(c.x, c.y, q, q, 0, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true); g.setColour(ink::track); g.strokePath(a, PathStrokeType(1.8f)); g.setColour(ink::teal); g.drawLine({ c, c.getPointOnCircumference(q - 3, float(jlimit(-1., 1., v)) * MathConstants<float>::halfPi) }, 2); bool pan = n.contains("PANNER"); text(g, pan ? "L" : "1", { c.x - q - 13, c.y - 8, 10, 14 }, 11.5f, ink::mut); text(g, pan ? "R" : "2", { c.x + q + 5, c.y - 8, 10, 14 }, 11.5f, ink::mut); return; }
    if (k == Shape::Amp) { bool natural = m.read(prog::ampModeField()) == 1; if (natural) { text(g, "Natural envelope", r, 12.5f, ink::mut, J::centred); return; } drawSource(g, m, 120, r.reduced(8, 8), ink::orange); text(g, "AMPENV", r.reduced(8, 4).withHeight(14), 11.5f, ink::orange, J::centredRight); return; }
    double fc = val("FRQ", 800), rq = std::pow(10, val("RES", 0) / 20), wd = val("WID", 1.2), ga = val("AMP", 6); bool filter = k <= Shape::All; Path c; float mark = 0, at = 0;
    for (int i = 0; i <= 240; ++i) {
        double y; if (filter) { double f = 20 * std::pow(1000, i / 240.), x = f / fc, qq = std::max(.35, rq * .8), den = std::sqrt(std::pow(1 - x * x, 2) + std::pow(x / qq, 2)), oc = std::log2(x) / std::max(.15, wd), h = 1;
            switch (k) { case Shape::Low: h = n.contains("4POLE") ? 1 / den / std::sqrt(1 + std::pow(x, 4)) : n == "LOPASS" ? 1 / std::sqrt(1 + x * x) : 1 / den; break; case Shape::High: h = n == "HIPASS" ? x / std::sqrt(1 + x * x) : x * x / den; break; case Shape::Band: h = 1 / (1 + oc * oc * 4); break; case Shape::Notch: h = std::max(.004, 1 - 1 / (1 + oc * oc * 6)); break;
                case Shape::Peak: h = std::pow(10, ga / 20 / (n.contains("BASS") ? 1 + x * x : n.contains("TREBLE") ? 1 + 1 / (x * x) : 1 + oc * oc * 4)); break; default: break; } y = jlimit(6., 199., 76 - 20 * std::log10(h) * 3);
        } else { double x = i / 120. - 1, am = val("AMT", val("DRV", val("WRP", 1))), saw = std::fmod((x + 1) * 1.5, 1); y = 100 - 80 * (k == Shape::Osc ? n.contains("SAW") || n.contains("SW") || n.contains("SYNC") ? saw * 2 - 1 : n.contains("SQ") || n.contains("PWM") ? (saw < val("PWM", 50) / 100 ? 1 : -1) : std::sin(x * 9.42) : k == Shape::Shaper ? n.contains("DIST") ? std::tanh(x * (1 + std::max(0., am) / 8)) : std::sin(x * std::max(.1, std::abs(am)) * 3.14) : x); }
        float px = r.getX() + r.getWidth() * float(i) / 240, py = r.getY() + r.getHeight() * float(y) / 200; if (filter && 20 * std::pow(1000, i / 240.) <= fc) { mark = px; at = py; } if (i) c.lineTo(px, py); else c.startNewSubPath(px, py); }
    if (filter) look::curve(g, c, r.getBottom(), ink::teal); else { g.setColour(ink::teal); g.strokePath(c, PathStrokeType(2, PathStrokeType::curved)); }
    if (filter) { text(g, "20 Hz", r.reduced(7, 2).removeFromBottom(14), 11, ink::dim); if (r.getWidth() > 200) text(g, "20 kHz", r.reduced(7, 2).removeFromTop(14), 11, ink::dim, J::centredRight); if (mark > 0) { auto e = Rectangle<float>(9, 9).withCentre({ mark, at }); g.setColour(ink::well); g.fillEllipse(e); g.setColour(ink::teal); g.drawEllipse(e, 1.8f); } }
}

// ---------------------------------------------------------------- the layers, as tabs
class LayerTabs : public Component, public SettableTooltipClient {
public:
    explicit LayerTabs(Program_t m) : m_(m) { setTitle("Layers"); }
    void paint(Graphics& g) override {
        auto q = m_.get(); if (!q) return; lay(); auto& se = m_.s.session();
        for (auto& t : tabs_) { bool on = t.layer == m_.layer(), sound = se.solo() >= 0 ? se.solo() == t.layer : !se.muted(t.layer); auto r = t.area; look::panel(g, r.withHeight(on ? r.getHeight() + 6 : r.getHeight()), on ? ink::panel : ink::panel2); if (over_ == t.layer && !on) { g.setColour(look::ink::hover); g.fillRoundedRectangle(r, 5); }
            auto c = power(t); g.setColour(ink::box); g.fillEllipse(c); g.setColour(ink::line); g.drawEllipse(c, 1); auto p = Drawable::parseSVGPath("M9 4V8.5M6.2 5.8A4.3 4.3 0 1 0 11.8 5.8"); g.setColour(sound ? ink::teal : ink::dim); g.strokePath(p, PathStrokeType(1.5f), AffineTransform::translation(c.getX(), c.getY()));
            auto col = on ? ink::text : ink::mut; float x = r.getX() + 36; if (r.getWidth() > 200) { text(g, "LAYER " + String(t.layer + 1) + " :", { x, r.getY(), 66, r.getHeight() }, 14.5f, col, J::centredLeft, look::Bold); x += 64; } else { text(g, String(t.layer + 1), { x, r.getY(), 20, r.getHeight() }, 14.5f, col, J::centredLeft, look::Bold); x += 20; }
            text(g, sourceName(t.layer), { x, r.getY(), r.getRight() - x - 50, r.getHeight() }, 14.5f, col); auto s = solo(t); if (se.solo() == t.layer) { g.setColour(ink::yellow); g.fillRoundedRectangle(s, 3); } text(g, "S", s, 12, se.solo() == t.layer ? ink::dark : ink::dim, J::centred, look::Bold);
            Path v; auto e = more(t).getCentre(); v.startNewSubPath(e.x - 4, e.y - 2); v.lineTo(e.x, e.y + 2); v.lineTo(e.x + 4, e.y - 2); g.setColour(ink::mut); g.strokePath(v, PathStrokeType(1.5f)); }
        for (int d : { -1, 1 }) if (auto a = d < 0 ? back_ : fore_; !a.isEmpty()) { Path v; auto e = a.getCentre(); float k = float(d) * 2; v.startNewSubPath(e.x - k, e.y - 4); v.lineTo(e.x + k, e.y); v.lineTo(e.x - k, e.y + 4); g.setColour(ink::text); g.strokePath(v, PathStrokeType(1.6f)); }
        look::panel(g, add_, ink::panel2); g.setColour(ink::mut); g.fillRect(Rectangle<float>(12, 1.6f).withCentre(add_.getCentre())); g.fillRect(Rectangle<float>(1.6f, 12).withCentre(add_.getCentre()));
    }
    void mouseMove(const MouseEvent& e) override { lay(); int n = -1; String tip; for (auto& t : tabs_) if (t.area.contains(e.position)) { n = t.layer; tip = power(t).expanded(4).contains(e.position) ? "Turns this layer off or on, until you open another sound." : solo(t).expanded(3).contains(e.position) ? "Only this layer plays." : more(t).expanded(3).contains(e.position) ? "Copy, move, import or delete layers" : String(); } if (add_.contains(e.position)) tip = "New layer"; setTooltip(tip); if (n != over_) { over_ = n; repaint(); } }
    void mouseExit(const MouseEvent&) override { over_ = -1; repaint(); }
    void mouseDown(const MouseEvent& e) override {
        lay(); auto& s = m_.s; auto show = [&s](int l) { s.layer = l; s.refresh(); }; int n = m_.get()->layers(); if (back_.contains(e.position)) { show(jmax(0, s.layer - 1)); return; } if (fore_.contains(e.position)) { show(jmin(n - 1, s.layer + 1)); return; } if (add_.contains(e.position)) { change("New Layer", [](auto p) { return prog::addLayer(p); }, n); return; }
        for (auto& t : tabs_) if (t.area.contains(e.position)) { if (power(t).expanded(4).contains(e.position)) { s.session().setMute(t.layer); return; } if (solo(t).expanded(3).contains(e.position)) { s.session().setSolo(t.layer); return; } bool menu = more(t).expanded(3).contains(e.position) || e.mods.isPopupMenu(); auto a = localAreaToGlobal(more(t).toNearestInt()); int l = t.layer; auto safe = SafePointer<Component>(getTopLevelComponent()); if (menu) this->menu(l, n, a); show(l); return; } }
private:
    struct Tab { int layer; Rectangle<float> area; };
    static Rectangle<float> power(const Tab& t) { return { t.area.getX() + 10, t.area.getCentreY() - 9, 18, 18 }; } static Rectangle<float> more(const Tab& t) { return { t.area.getRight() - 22, t.area.getCentreY() - 8, 16, 16 }; } static Rectangle<float> solo(const Tab& t) { return { t.area.getRight() - 42, t.area.getCentreY() - 8, 16, 16 }; }
    String sourceName(int l) const { return prog::usesKeymap(m_.read(prog::algorithmField(), l)) ? m_.s.cells.objectName(Keymap_, m_.read(prog::field("keymap", "keymap"), l)) : String("Oscillators"); }
    void lay() { tabs_.clear(); int n = m_.get() ? m_.get()->layers() : 0; if (!n) return; float room = float(getWidth()) - 40, w = jmin(256.f, room / float(n) - 6); int fit = n; if (w < 150) { fit = 5; room -= 44; w = room / 5 - 6; } int first = fit == n ? 0 : jlimit(0, n - fit, m_.layer() - fit / 2); float x = 0; back_ = fore_ = {}; if (fit < n) { back_ = { 0, 0, 18, 34 }; x = 22; } for (int i = first; i < first + fit; ++i) { tabs_.push_back({ i, { x, 0, w, 34 } }); x += w + 6; } if (fit < n) { fore_ = { x - 4, 0, 18, 34 }; x += 18; } add_ = { x, 0, 34, 34 }; }
    void change(const char* label, std::function<prog::Ptr(prog::Ptr)> f, int to) { auto& s = m_.s; if (auto p = m_.get()) try { s.session().edit(f(p), label); s.layer = to; s.refresh(); } catch (const std::exception& e) { s.say(u8(e.what())); } }
    void menu(int l, int n, Rectangle<int> at) {
        auto m = m_; auto act = [m](const char* label, std::function<prog::Ptr(prog::Ptr)> f, int to) { return [m, label, f, to] { if (auto p = m.get()) try { m.s.session().edit(f(p), label); m.s.layer = to; m.s.refresh(); } catch (const std::exception& e) { m.s.say(u8(e.what())); } }; };
        PopupMenu p; p.addItem("Duplicate", act("Duplicate Layer", [l](auto x) { return prog::duplicateLayer(x, l); }, l + 1)); p.addItem("Import a Layer...", [m] { m.s.action("import-layer"); }); p.addSeparator(); p.addItem("Move Left", l > 0, false, act("Move Layer", [l](auto x) { return prog::moveLayer(x, l, l - 1); }, l - 1)); p.addItem("Move Right", l + 1 < n, false, act("Move Layer", [l](auto x) { return prog::moveLayer(x, l, l + 1); }, l + 1)); p.addSeparator(); p.addItem("Delete Layer", n > 1, false, act("Delete Layer", [l](auto x) { return prog::deleteLayer(x, l); }, jmax(0, l - 1)));
        p.showMenuAsync(PopupMenu::Options().withTargetScreenArea(at).withParentComponent(getTopLevelComponent()));
    }
    Program_t m_; std::vector<Tab> tabs_; Rectangle<float> add_, back_, fore_; int over_ = -1;
};

// ---------------------------------------------------------------- the signal path: names, pictures and wires
constexpr float kColumn = 164, kFirst = 196, kOut = 162; float columnX(int c) { return c == 0 ? 0 : kFirst + kColumn * float(c - 1); } // 0 keymap, 1 pitch, 2 to 5 F1 to F4, 6 output
class SignalPath : public Component, public SettableTooltipClient {
public:
    explicit SignalPath(Program_t m) : m_(m) { setTitle("Signal path"); }
    void paint(Graphics& g) override {
        auto q = m_.get(); if (!q) return; int a = m_.read(prog::algorithmField()); auto bl = prog::blocks(*q, m_.layer()); bool km = prog::usesKeymap(a); lay(bl);
        for (size_t i = 0; i < parts_.size(); ++i) { auto& p = parts_[i]; bool dead = !km && i < 2; auto r = p.picture; look::panel(g, r, ink::well, 4); bool click = p.choices > 1 || i == 0; auto t = p.title.reduced(p.choices > 1 ? 26.f : 4.f, 0); g.setFont(look::font(14.5f, look::Medium)); g.setColour(dead ? ink::dim : over_ == int(i) && click ? look::ink::bright : ink::text); g.drawFittedText(p.name, t.toNearestInt(), J::centred, 1, .75f);
            if (p.choices > 1) for (int d : { -1, 1 }) { Path v; auto e = arrow(p, d).getCentre(); float k = float(d) * 2.2f; v.startNewSubPath(e.x - k, e.y - 4); v.lineTo(e.x + k, e.y); v.lineTo(e.x - k, e.y + 4); g.setColour(ink::mut); g.strokePath(v, PathStrokeType(1.6f)); }
            g.saveState(); Path clip; clip.addRoundedRectangle(r, 4); g.reduceClipRegion(clip); if (dead) text(g, i ? String() : String("Not used by this algorithm"), r, 12, ink::dim, J::centred); else if (i == 0) keymap(g, r.reduced(8, 7)); else if (i == 1) { int s = m_.read(prog::field("pitch", "src1")); drawSource(g, m_, s, r.reduced(10, 12), sourceColour(s)); if (s) text(g, u8(prog::sourceName(s)), r.reduced(8, 3).withHeight(14), 11.5f, sourceColour(s), J::centredRight); }
            else if (i + 1 == parts_.size()) output(g, r, a); else drawBlock(g, m_, bl[i - 2], r); g.restoreState(); }
        wires(g, a, bl);
    }
    void mouseMove(const MouseEvent& e) override { int n = -1; for (size_t i = 0; i < parts_.size(); ++i) if (parts_[i].title.contains(e.position)) n = int(i); String tip = n == 0 ? "Edit the keymap, or make a new one" : n > 1 && parts_[size_t(n)].choices > 1 ? "Click to choose what this block does." : ""; setTooltip(tip); setMouseCursor(tip.isEmpty() ? MouseCursor::NormalCursor : MouseCursor::PointingHandCursor); if (n != over_) { over_ = n; repaint(); } }
    void mouseExit(const MouseEvent&) override { over_ = -1; repaint(); }
    void mouseUp(const MouseEvent& e) override {
        auto q = m_.get(); if (!q) return; auto bl = prog::blocks(*q, m_.layer());
        for (size_t i = 0; i < parts_.size(); ++i) if (parts_[i].title.contains(e.position)) { if (i == 0) { keymapMenu(); return; } if (i < 2 || i - 2 >= bl.size() || parts_[i].choices < 2) return; auto x = bl[i - 2]; auto m = m_; auto use = [m, b = x.block](int k) { if (auto p = m.get()) m.s.session().edit(prog::setFunction(p, m.layer(), b, k), "Function"); };
            for (int d : { -1, 1 }) if (arrow(parts_[i], d).expanded(4, 6).contains(e.position)) { int n = int(x.choices.size()), at = int(std::find(x.choices.begin(), x.choices.end(), x.code) - x.choices.begin()); use(x.choices[size_t((at + d + n) % n)]); return; }
            std::vector<Option> o; for (int k : x.choices) o.push_back({ k, u8(prog::functionName(k)), "", false }); m_.s.choose("Function in F" + String(x.block) + (x.width > 1 ? " to F" + String(x.block + x.width - 1) : String()), o, x.code, use); return; }
    }
private:
    struct Part { String name; Rectangle<float> title, picture; int choices; }; std::vector<Part> parts_;
    static Rectangle<float> arrow(const Part& p, int d) { return { d < 0 ? p.title.getX() + 6 : p.title.getRight() - 22, p.title.getY(), 16, p.title.getHeight() }; }
    void lay(const std::vector<prog::Block>& bl) { parts_.clear(); auto add = [&](String n, float x, float w, int c) { parts_.push_back({ n, { x + 8, 6, w - 16, 24 }, { x + 10, 34, w - 20, 60 }, c }); }; add("KEYMAP", 0, kFirst, 1); add("PITCH", columnX(1), kColumn, 1); for (auto& b : bl) add(u8(prog::functionName(b.code)), columnX(b.block + 1), kColumn * float(b.width), int(b.choices.size())); add("OUTPUT", columnX(6), kOut, 1); }
    void wires(Graphics& g, int a, const std::vector<prog::Block>& bl) {
        if (bl.empty()) return; bool km = prog::usesKeymap(a); auto part = [&](int f) -> Rectangle<float> { if (f < 0) return parts_[0].picture; if (f == 0) return parts_[1].picture; if (f == 5) return parts_.back().picture; for (size_t i = 0; i < bl.size(); ++i) if (bl[i].block == f) return parts_[i + 2].picture; return parts_.back().picture; }; auto y = [](char p) { return p == 't' ? 50.f : p == 'm' ? 64.f : 78.f; };
        auto add = [&](int from, char fp, char route, int to, char tp) { auto r0 = part(from), r1 = part(to); float x0 = r0.getRight(), x1 = r1.getX(), y0 = y(fp), y1 = y(tp); bool deaf = false; for (auto& b : bl) if (b.block == to) deaf = ignoresInput(u8(prog::functionName(b.code))); Path p; p.startNewSubPath(x0, y0); if (route != '>') { float v = route == '^' ? 31.f : 97.f; p.lineTo(x0 + 6, y0); p.lineTo(x0 + 6, v); p.lineTo(x1 - 12, v); p.lineTo(x1 - 12, y1); } else if (y0 != y1) { p.lineTo(x0 + 6, y0); p.lineTo(x0 + 6, y1); } p.lineTo(x1 - 6, y1);
            g.setColour(deaf ? ink::track : ink::teal); g.strokePath(p, PathStrokeType(1.8f)); Path tip; tip.addTriangle(x1 - 7, y1 - 4.5f, x1, y1, x1 - 7, y1 + 4.5f); g.fillPath(tip); };
        if (km) add(-1, 'm', '>', 0, 'm'); for (auto& w : prog::wiring(a)) add(w.from, w.fromPort, w.route, w.to, w.toPort); int last = bl.back().block; if (prog::doubleOutput(a)) { add(last, 't', '>', 5, 't'); add(last, 'b', '>', 5, 'b'); } else add(last, 'm', '>', 5, 'm');
    }
    /** the key ranges of the keymap, higher where the velocity levels are louder */
    void keymap(Graphics& g, Rectangle<float> r) {
        int id = m_.read(prog::field("keymap", "keymap")), h = makeHash(id, Keymap_); auto k = as<Keymap>(m_.s.session().get()->at(h)); if (!k && id) { static std::map<int, std::shared_ptr<const Keymap>> rom; static int version = -1; auto& lib = m_.s.p.library(); if (version != lib.version()) { rom.clear(); version = lib.version(); } auto i = rom.find(id); if (i == rom.end()) { std::shared_ptr<const Keymap> x; try { if (lib.entry({ library::RomKeymaps, h })) { auto all = lib.objects(library::RomKeymaps); if (auto j = all.find(h); j != all.end()) x = as<Keymap>(j->second); } } catch (const std::exception&) {} i = rom.emplace(id, x).first; } k = i->second; }
        int lo = m_.read(prog::field("range", "loKey")), hi = m_.read(prog::field("range", "hiKey")); auto x = [&](float n) { return r.getX() + r.getWidth() * n / 128; }; std::vector<std::vector<std::pair<int, int>>> rows; if (k && keymap::whyNotEditable(*k).empty()) try { for (auto& v : keymap::ranges(*k)) { rows.emplace_back(); for (auto& z : keymap::zones(v.keys)) if (z.entry.sid) rows.back().push_back({ z.lo, z.hi }); } } catch (const std::exception&) { rows.clear(); } if (rows.empty()) rows.push_back({ { 0, 127 } });
        float rh = r.getHeight() / float(rows.size()); for (size_t v = 0; v < rows.size(); ++v) { float y = r.getBottom() - rh * float(v + 1); int n = 0; for (auto [a, b] : rows[v]) { bool in = b >= lo && a <= hi; g.setColour(ink::teal.withAlpha((in ? .8f : .2f) * (n++ % 2 ? .62f : 1.f))); g.fillRect(x(float(a)) + .4f, y + .7f, jmax(1.f, x(float(b + 1)) - x(float(a)) - .8f), rh - 1.4f); } }
    }
    void output(Graphics& g, Rectangle<float> r, int a) { int n = prog::doubleOutput(a) ? 2 : 1; for (int i = 0; i < n; ++i) { auto f = prog::outputFields(i == 0 ? 4 : 3); auto* p = find(f, "pan"); float v = float(m_.read(*p)) / 7; auto l = r.reduced(24, 0).withHeight(3).withCentre({ r.getCentreX(), r.getCentreY() + (n == 1 ? 0.f : i ? 14.f : -14.f) }); g.setColour(ink::line); g.fillRoundedRectangle(l, 1.5f); g.setColour(ink::teal); g.fillEllipse(Rectangle<float>(11, 11).withCentre({ l.getCentreX() + v * l.getWidth() / 2, l.getCentreY() })); text(g, "L", { l.getX() - 14, l.getCentreY() - 8, 10, 16 }, 11.5f, ink::mut); text(g, "R", { l.getRight() + 6, l.getCentreY() - 8, 10, 16 }, 11.5f, ink::mut); } }
    void keymapMenu() {
        auto m = m_; PopupMenu p; auto edit = [&](const char* field, const String& name) { int n = m.read(prog::field("keymap", field)), h = makeHash(n, Keymap_); if (n && m.s.session().get()->at(h)) p.addItem("Edit " + name, [m, h] { m.s.session().enter(h); }); else { library::Ref r{ library::RomKeymaps, h }; p.addItem("Edit a Copy of " + name, n && m.s.p.library().entry(r), false, [m, r, f = String(field)] { auto& ss = m.s.session(); try { int own = ss.bring(r); if (auto q = as<Program>(ss.focus())) { ss.edit(prog::set(q, m.s.layer, prog::field("keymap", f.toRawUTF8()), hashID(own)), "Keymap"); ss.enter(own); } } catch (const std::exception& e) { m.s.say(u8(e.what())); } }); } };
        edit("keymap", "This Keymap"); if (m.read(prog::field("keymap", "stereo"))) edit("keymap2", "the Second Keymap");
        p.addItem("New Keymap", [m] { auto& se = m.s.session(); int n = 200; std::set<int> have; for (auto& e : se.choices(Keymap_)) have.insert(e.id()); while (have.count(n)) ++n; if (n > 999) return; auto k = keymap::newKeymap(n, "New Keymap"); if (auto q = m.get()) { se.edit(k, "New Keymap", "newkm"); se.edit(prog::set(q, m.layer(), prog::field("keymap", "keymap"), n), "New Keymap", "newkm"); se.enter(k->hash); } });
        p.showMenuAsync(PopupMenu::Options().withTargetScreenArea(localAreaToGlobal(parts_[0].title.toNearestInt())).withParentComponent(getTopLevelComponent()));
    }
    Program_t m_; int over_ = -1;
};

// ---------------------------------------------------------------- the strip with the modulation sources
class SourceStrip : public Component {
public:
    explicit SourceStrip(Program_t m) : m_(m) { setTitle("Modulation sources"); }
    void paint(Graphics& g) override {
        look::panel(g, getLocalBounds().toFloat(), ink::strip); auto u = used(m_); auto& t = tiles();
        for (size_t i = 0; i < t.size(); ++i) { auto r = area(i); bool on = uses(u, t[i]); look::panel(g, r, on ? ink::panel : ink::tile, 4); if (int(i) == over_ && t[i].section >= 0) { g.setColour(look::ink::hover); g.fillRoundedRectangle(r, 4); } String n = t[i].name; if ((t[i].source == 116 && shared(m_, prog::LFO2)) || (t[i].source == 111 && shared(m_, prog::ASR2)) || (t[i].source == 113 && shared(m_, prog::FUN2)) || (t[i].source == 119 && shared(m_, prog::FUN4))) n = "G" + n;
            text(g, n, r.withHeight(28), 13.5f, on ? t[i].colour : ink::dim, J::centred, look::Medium); auto p = r.withTrimmedTop(30).reduced(9, 0).withTrimmedBottom(10); drawSource(g, m_, t[i].source, p, on ? t[i].colour : ink::line); }
    }
    void mouseMove(const MouseEvent& e) override { int n = at(e.position); if (n != over_) { over_ = n; repaint(); setMouseCursor(n >= 0 && tiles()[size_t(n)].section >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); } } void mouseExit(const MouseEvent&) override { over_ = -1; repaint(); }
    void mouseDown(const MouseEvent& e) override { int n = at(e.position); if (n >= 0 && tiles()[size_t(n)].section >= 0) { m_.s.section = tiles()[size_t(n)].section; m_.s.refresh(); } }
private:
    Rectangle<float> area(size_t i) const { float w = (float(getWidth()) - 4) / float(tiles().size()); return { 4 + float(i) * w, 4, w - 4, float(getHeight()) - 8 }; } int at(Point<float> p) const { for (size_t i = 0; i < tiles().size(); ++i) if (area(i).contains(p)) return int(i); return -1; }
    Program_t m_; int over_ = -1;
};

// ---------------------------------------------------------------- envelopes, LFOs, ASRs and functions
class EnvelopeGraph : public Component {
public:
    EnvelopeGraph(Program_t m, int tag) : m_(m), tag_(tag) { setTitle("Envelope"); }
    void paint(Graphics& g) override {
        look::panel(g, getLocalBounds().toFloat(), ink::well, 4); auto l = calc(); bool off = natural(); auto c = off ? ink::track : ink::orange; look::curve(g, l, zero_, c);
        if (off) { text(g, "Natural envelope of the sample. Click to make your own.", getLocalBounds().toFloat(), 13, ink::text, J::centred); return; }
        for (int i = 0; i < 7; ++i) { auto b = Rectangle<float>(8, 8).withCentre(points_[size_t(i)]); g.setColour(i == held_ || i == over_ ? c : ink::well); g.fillEllipse(b); g.setColour(c); g.drawEllipse(b, 1.7f); }
    }
    void mouseMove(const MouseEvent& e) override { int n = near(e.position); if (n != over_) { over_ = n; repaint(); } setMouseCursor(n < 0 ? MouseCursor::NormalCursor : MouseCursor::UpDownLeftRightResizeCursor); if (n >= 0) tell(n); }
    void mouseExit(const MouseEvent&) override { over_ = -1; repaint(); }
    void mouseDown(const MouseEvent& e) override {
        if (natural()) { if (auto q = m_.get()) m_.s.session().edit(prog::set(q, m_.layer(), prog::ampModeField(), 0), "Envelope mode"); m_.s.say("The layer has its own amplitude envelope now."); return; }
        held_ = near(e.position); if (held_ < 0) return; auto& p = prog::envelope(tag_).points[size_t(held_)]; time_ = m_.read(p.time); level_ = p.level ? m_.read(*p.level) : 0; }
    void mouseDrag(const MouseEvent& e) override {
        auto q = m_.get(); if (held_ < 0 || !q) return; auto& p = prog::envelope(tag_).points[size_t(held_)]; double f = e.mods.isShiftDown() ? .2 : 1; int t = time_ + roundToInt(e.getDistanceFromDragStartX() / 3. * f), v = level_ - roundToInt(e.getDistanceFromDragStartY() * f / plot().getHeight() * (hi_ - lo_));
        auto put = [&](const prog::Field& x, int n) { auto [lo, hi] = prog::limits(*q, m_.layer(), x); n = jlimit(lo, hi, n); if (x.kind == prog::Kind::Num) for (int k : prog::scale(x.scale).skip) if (n == k) n = 0; q = prog::set(q, m_.layer(), x, n); }; put(p.time, t); if (p.level) put(*p.level, v); m_.s.session().edit(q, "Envelope", "env" + std::to_string(tag_ * 10 + held_)); tell(held_); }
    void mouseUp(const MouseEvent&) override { held_ = -1; repaint(); }
private:
    bool natural() const { return tag_ == prog::AMPENV && m_.read(prog::ampModeField()) == 1; } Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced(9, 8); }
    void tell(int i) { auto& p = prog::envelope(tag_).points[size_t(i)]; m_.s.say(u8(p.name) + ": " + m_.shown(p.time) + (p.level ? ", " + m_.shown(*p.level) : String()) + ". Drag to change, with Shift for small steps."); }
    int near(Point<float> p) { calc(); int n = -1; float d = 14; for (int i = 0; i < 7; ++i) if (float x = points_[size_t(i)].getDistanceFrom(p); x < d) { d = x; n = i; } return n; }
    Path calc() { return envelopePath(m_, tag_, plot(), &points_, &zero_, &lo_, &hi_); }
    Program_t m_; int tag_, held_ = -1, over_ = -1, time_ = 0, level_ = 0; std::array<Point<float>, 7> points_; float zero_ = 0; double hi_ = 100, lo_ = 0;
};
/** the shape of a modulator, large */
class Picture : public Component { public: Picture(Program_t m, int source, Colour c) : m_(m), source_(source), c_(c) { setInterceptsMouseClicks(false, false); } void paint(Graphics& g) override { look::panel(g, getLocalBounds().toFloat(), ink::well, 4); drawSource(g, m_, source_, getLocalBounds().toFloat().reduced(12, 12), c_); } private: Program_t m_; int source_; Colour c_; };

// ---------------------------------------------------------------- the page
struct Section { const char* name; const Colour& colour; };
const Section kSections[] = { { "ENVELOPES", ink::orange }, { "ENVELOPE CONTROL", ink::orange }, { "LFO", ink::yellow }, { "ASR", ink::green }, { "FUNCTIONS", ink::purple }, { "LAYER SETTINGS", ink::pink } };
class SectionTabs : public Component {
public:
    explicit SectionTabs(Screen& s) : s_(s) { setTitle("Modulation pages"); }
    void paint(Graphics& g) override { for (int i = 0; i < 6; ++i) { bool on = s_.section == i; auto r = area(i); look::panel(g, r.withHeight(on ? r.getHeight() + 6 : r.getHeight()), on ? ink::panel : ink::panel2, 3); g.setColour(kSections[i].colour.withAlpha(on ? 1.f : .55f)); g.fillRoundedRectangle(r.withHeight(2.5f), 1); text(g, kSections[i].name, r, 14, on || i == over_ ? ink::text : ink::mut, J::centred, look::Medium); } }
    void mouseMove(const MouseEvent& e) override { int n = -1; for (int i = 0; i < 6; ++i) if (area(i).contains(e.position)) n = i; if (n != over_) { over_ = n; repaint(); } } void mouseExit(const MouseEvent&) override { over_ = -1; repaint(); }
    void mouseDown(const MouseEvent& e) override { for (int i = 0; i < 6; ++i) if (area(i).contains(e.position)) { s_.section = i; s_.refresh(); return; } }
private: Rectangle<float> area(int i) const { float w = (float(getWidth()) + 4) / 6; return { float(i) * w, 0, w - 4, float(getHeight()) }; } Screen& s_; int over_ = -1;
};
/** a round pad for a controller */
class PlayControl : public Component, private Timer {
public:
    PlayControl(K2VastProcessor& p, K2VastProcessor::Control c, const String& n) : p_(p), c_(c), name_(n) { setTitle(n); startTimerHz(30); }
    void paint(Graphics& g) override { auto r = Rectangle<float>(64, 64).withCentre({ float(getWidth()) / 2, 35 }); float v = jmax(0.f, drawn_); g.setColour(ink::panel2); g.fillEllipse(r); g.setColour(held_ ? ink::teal : ink::track); g.drawEllipse(r, 1.8f); bool bend = c_ == K2VastProcessor::PitchWheel; if (std::abs(v - (bend ? .5f : 0)) > .004f) { Path a; auto ang = [](float x) { return (-140 + 280 * x) * MathConstants<float>::pi / 180; }; float z = bend ? .5f : 0; a.addCentredArc(r.getCentreX(), r.getCentreY(), 32, 32, 0, ang(jmin(v, z)), ang(jmax(v, z)), true); g.setColour(ink::teal); g.strokePath(a, PathStrokeType(2.8f)); } g.setColour(ink::teal); g.fillEllipse(Rectangle<float>(10, 10).withCentre(look::onKnob(r.getCentre(), 21, v)));
        text(g, name_, { 0, 72, float(getWidth()), 18 }, 13, ink::text, J::centred); }
    void mouseDown(const MouseEvent&) override { held_ = true; from_ = c_ == K2VastProcessor::PitchWheel ? .5f : p_.shown(c_); p_.control(c_).beginChangeGesture(); repaint(); }
    void mouseDrag(const MouseEvent& e) override { put(from_ - float(e.getDistanceFromDragStartY() - e.getDistanceFromDragStartX()) / 140.f); timerCallback(); }
    void mouseUp(const MouseEvent&) override { if (c_ == K2VastProcessor::PitchWheel) put(.5f); p_.control(c_).endChangeGesture(); held_ = false; repaint(); }
    void mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w) override { if (c_ != K2VastProcessor::PitchWheel) put(p_.shown(c_) + w.deltaY * .4f); }
private:
    void put(float v) { p_.control(c_).setValueNotifyingHost(jlimit(0.f, 1.f, v)); } void timerCallback() override { float v = held_ ? p_.control(c_).getValue() : p_.shown(c_); if (std::abs(v - drawn_) > .002f) { drawn_ = v; repaint(); } }
    K2VastProcessor& p_; K2VastProcessor::Control c_; String name_; float drawn_ = -1, from_ = 0; bool held_ = false;
};

class ProgramPage : public Page {
public:
    explicit ProgramPage(Screen& s) : Page(s), m{ s } {
        int alg = m.read(prog::algorithmField()); bool stereo = m.read(prog::field("keymap", "stereo")) != 0, km = prog::usesKeymap(alg); auto q = m.get();
        put(std::make_unique<LayerTabs>(m), 0, 0, 920, 34); put(std::make_unique<SignalPath>(m), 0, 34, W, 104);
        for (int d : { -1, 1 }) { auto b = std::make_unique<ScreenButton>(); b->plain = true; b->icon = d; b->setTitle(d < 0 ? "Previous algorithm" : "Next algorithm"); b->onClick = [this, d] { algorithm((m.read(prog::algorithmField()) + 30 + d) % 31 + 1); }; put(std::move(b), d < 0 ? 1026.f : 1096.f, 4, 24, 26); }
        { Cell c; c.id = "algorithm"; c.label = c.brief = "Algorithm"; c.hint = "Click to choose from all 31 algorithms."; auto mm = m; c.get = [mm] { return mm.read(prog::algorithmField()); }; c.limits = [] { return std::pair{ 1, 31 }; }; c.text = [](int v) { return String(v); }; c.set = [this](int a) { algorithm(a); }; c.options = [] { std::vector<Option> o; for (int a = 1; a < 32; ++a) o.push_back({ a, String(a) + (prog::usesKeymap(a) ? "" : "  no keymap") + (prog::doubleOutput(a) ? "  2 outputs" : ""), "", true }); return o; }; c.colour = [] { return ink::teal; }; cell(std::move(c), CellView::Chip, 1052, 8, 42, 18); }
        // keymap
        auto& kf = prog::group("keymap"); auto at = [](const prog::Fields& l, const char* id) -> const prog::Field& { return *find(l, id); }; auto& c = s.cells; int l = s.layer; float y = 146; { auto x = c.program(l, at(kf, "keymap")); x.brief = {}; cell(std::move(x), CellView::Chip, 12, y, 172, 22, km); } if (stereo) { auto x = c.program(l, at(kf, "keymap2")); x.brief = {}; cell(std::move(x), CellView::Chip, 12, y + 25, 172, 22, km); }
        auto pinkNow = [this, l](const prog::Field& f) { return tracked(l, f); }; float ky = stereo ? 196.f : 188.f;
        for (auto [id, name, cx, row] : { std::tuple{ "transpose", "Xpose", 50, 0 }, { "kmKeyTrack", "KeyTrk", 146, 0 }, { "kmVelTrack", "VelTrk", 50, 1 }, { "timbre", "TimbreShift", 146, 1 } }) { auto& f = at(kf, id); auto x = String(name).contains("Trk") ? pinkNow(f) : c.program(l, f); x.brief = name; cell(std::move(x), CellView::Knob, float(cx) - 42, ky + float(row) * 77, 84, 74, km); }
        y = ky + 158; for (auto [g, id, name] : { std::tuple{ "keymap", "playback", "Playback" }, { "keymap", "altSwitch", "Alt start" }, { "keymap", "stereo", "Stereo" }, { "range", "loKey", "Low key" }, { "range", "hiKey", "High key" }, { "range", "loVel", "Low velocity" }, { "range", "hiVel", "High velocity" } }) { auto x = c.program(l, prog::field(g, id)); x.brief = name; cell(std::move(x), CellView::Mini, 10, y, 176, 17, km || String(g) == "range"); y += 17.2f; }
        // pitch, and the functions F1 to F4
        function(prog::group("pitch"), "Coarse", columnX(1), km); for (auto& b : prog::blocks(*q, l)) for (auto& p : b.pages) function(fieldsOf(p), u8(prog::pageName(p.page)), columnX(p.block + 1), true);
        // output
        float ox = columnX(6); int n = prog::doubleOutput(alg) ? 2 : 1; y = 146; for (int i = 0; i < n; ++i) { auto f = prog::outputFields(i == 0 ? 4 : 3); if (n > 1) { labels_.push_back({ { ox + 12, y - 4, 140, 16 }, i ? "Lower wire" : "Upper wire", 12.5f, ink::mut, J::centredLeft }); y += 12; } auto pan = c.program(l, at(f, "pan")); pan.brief = stereo ? "Pan 1" : "Pan"; cell(std::move(pan), n > 1 ? CellView::Knob : CellView::Big, stereo ? ox + 8 : ox + 41, y, 80, n > 1 ? 74.f : 82.f); if (stereo) { auto p2 = c.program(l, at(f, "pan2")); p2.brief = "Pan 2"; cell(std::move(p2), n > 1 ? CellView::Knob : CellView::Big, ox + 76, y, 80, n > 1 ? 74.f : 82.f); }
            y += n > 1 ? 70.f : 90.f; float step = n > 1 ? 16.8f : 18.5f; for (auto [id, name] : { std::pair{ "pair", "Pair" }, { "panMode", "Pan mode" }, { "gain", "Gain" } }) { auto x = c.program(l, at(f, id)); x.brief = name; cell(std::move(x), CellView::Mini, ox + 10, y, 142, 18); y += step; } y += 5; }
        y = jmax(y, 408.f); for (auto [id, name] : { std::pair{ "xfade", "Crossfade" }, { "xfadeSense", "Xfade sense" } }) { auto x = c.program(l, prog::field("crossfade", id)); x.brief = name; if (String(id) == "xfade") x.colour = source(l, prog::field("crossfade", id)); cell(std::move(x), CellView::Mini, ox + 10, y, 142, 18); y += 18.5f; }
        effect(); common(); put(std::make_unique<SourceStrip>(m), 0, 474, 1428, 92); put(std::make_unique<SectionTabs>(s), 0, 572, W, 34); sections();
        int i = 0; for (auto [k, name] : { std::pair{ K2VastProcessor::ModWheel, "Mod Wheel" }, { K2VastProcessor::Controller, "Data" }, { K2VastProcessor::Pressure, "Pressure" }, { K2VastProcessor::PitchWheel, "Bend" } }) { auto x = std::make_unique<PlayControl>(s.p, k, name); auto* px = x.get(); put(std::move(x), 1184 + 12 + float(i % 2) * 110, 572 + 42 + float(i / 2) * 108, 110, 92); px->toBack(); ++i; }
    }
    int heightFor(int) override { return 838; }
    void update() override { for (auto& o : views_) if (auto* v = dynamic_cast<CellView*>(o.get())) v->refresh(); else if (!dynamic_cast<PlayControl*>(o.get())) o->repaint(); repaint(1184, 0, 244, 90); }
    void paint(Graphics& g) override {
        look::panel(g, { 0, 34, float(W), 434 }); look::panel(g, { 1184, 0, 244, 302 }); look::panel(g, { 1184, 308, 244, 160 }); look::panel(g, { 0, 602, float(W), 236 }); look::panel(g, { 1184, 572, 244, 266 }); g.setColour(ink::teal); g.fillRoundedRectangle(1184, 572, 244, 2.5f, 1); g.setColour(ink::line); for (int c = 1; c < 7; ++c) g.fillRect(columnX(c), 146.f, 1.f, 310.f);
        if (screen.section < 5) { int n = screen.section < 2 ? 3 : screen.section == 4 ? 4 : 2; for (int i = 1; i < n; ++i) g.fillRect(float(W) * float(i) / float(n), 616.f, 1.f, n == 4 ? 140.f : 206.f); }
        text(g, "ALGORITHM", { 930, 0, 92, 34 }, 13.5f, ink::text, J::centredRight, look::Bold); text(g, "EFFECT", { 1198, 4, 120, 28 }, 14.5f, ink::text, J::centredLeft, look::Bold); text(g, "COMMON", { 1198, 310, 120, 28 }, 14.5f, ink::text, J::centredLeft, look::Bold); text(g, "PLAY CONTROLS", { 1184, 574, 244, 32 }, 14, ink::text, J::centred, look::Medium);
        for (auto& x : labels_) text(g, x.text, x.area, x.size, x.colour, x.place, x.size > 14 ? look::Bold : look::Regular);
    }
private:
    static constexpr int W = 1178; struct Label { Rectangle<float> area; String text; float size; Colour colour; J place; };
    void put(std::unique_ptr<Component> c, float x, float y, float w, float h) { c->setBounds(roundToInt(x), roundToInt(y), roundToInt(w), roundToInt(h)); addAndMakeVisible(*c); views_.push_back(std::move(c)); }
    CellView* cell(Cell c, CellView::Style st, float x, float y, float w, float h, bool on = true) { auto v = std::make_unique<CellView>(std::move(c), st); v->choose = [this](const Cell& k) { choose(k); }; v->setEnabled(on); if (!on) v->setAlpha(.4f); auto* p = v.get(); put(std::move(v), x, y, w, h); return p; }
    /** a short list opens as a menu at the value, a long one as a page with a search */
    void choose(const Cell& k) { auto o = k.options(); if (o.size() > 24 || k.id == "algorithm") { screen.choose(k); return; } PopupMenu p; int now = k.get(); for (auto& x : o) p.addItem(x.name.isEmpty() ? String("None") : x.name, true, x.value == now, [set = k.set, v = x.value] { set(v); }); p.showMenuAsync(PopupMenu::Options().withParentComponent(getTopLevelComponent()).withMousePosition()); }
    void algorithm(int a) { if (auto q = m.get()) { screen.session().edit(prog::setAlgorithm(q, m.layer(), a), "Algorithm"); screen.say("Algorithm " + String(a) + ". Blocks that still fit keep their function."); } }
    std::function<Colour()> source(int l, const prog::Field& f) const { auto mm = m; return [mm, l, f] { return sourceColour(mm.read(f, l)); }; }
    Cell tracked(int l, const prog::Field& f) const { auto c = screen.cells.program(l, f); c.colour = [] { return ink::pink; }; return c; }
    /** one function of the K2000: its value, how much the key and the velocity change it, and two sources */
    void function(const prog::Fields& f, const String& name, float x, bool on) {
        int l = screen.layer; auto& c = screen.cells; auto has = [&](const char* id) { return find(f, id); }; auto add = [&](const char* id, const String& n, CellView::Style st, int col, float y, std::function<Colour()> colour = {}) { auto* k = has(id); if (!k) return; auto v = c.program(l, *k); v.brief = n; if (colour) v.colour = colour; float cx = x + (col ? 120.f : 44.f); cell(std::move(v), st, cx - 38, y, 76, st == CellView::Big ? 82.f : 74.f, on); };
        auto pink = [] { return ink::pink; }; auto s1 = source(l, *has("src1")), s2 = source(l, *has("src2")); add(has("coarse") ? "coarse" : "adjust", name, CellView::Big, 0, 184); add("keyTrack", "KeyTrk", CellView::Knob, 1, 188, pink); add("velTrack", "VelTrk", CellView::Knob, 0, 266, pink); add("depth", "Depth", CellView::Knob, 1, 266, s1); add("minDepth", "MinDpt", CellView::Knob, 0, 343, s2); add("maxDepth", "MaxDpt", CellView::Knob, 1, 343, s2);
        std::vector<std::pair<const char*, const char*>> small; for (auto [id, n] : { std::pair{ "fine", "Fine" }, { "fineHz", "Hz" }, { "keyStart", "Start" }, { "pad", "Pad" } }) if (has(id)) small.push_back({ id, n }); float y = 146; size_t i = 0; if (small.size() == 3) { for (; i < 2; ++i) { auto v = c.program(l, *has(small[i].first)); v.brief = small[i].second; cell(std::move(v), CellView::Mini, x + 8 + float(i) * 75, y, 73, 17, on); } y += 18; } for (; i < small.size(); ++i) { auto v = c.program(l, *has(small[i].first)); v.brief = small[i].second; cell(std::move(v), CellView::Mini, x + 8, y, 148, 17, on); y += 18; }
        i = 0; for (auto [id, n] : { std::pair{ "src1", "Src1" }, { "src2", "Src2" }, { "depthCtl", "DptCtl" } }) { auto v = c.program(l, *has(id)); v.brief = n; v.colour = source(l, *has(id)); cell(std::move(v), CellView::Chip, x + 5 + float(i++) * 52, 424, 50, 32, on); }
    }
    void effect() {
        auto& c = screen.cells; auto g = prog::Global; auto x = c.program(g, prog::field("effect", "effect")); x.brief = {}; cell(std::move(x), CellView::Chip, 1196, 34, 220, 22);
        float bx = 1416; for (auto& i : effectButtons(screen, m.read(prog::field("effect", "effect"), g), [this](int n) { if (auto p = m.get()) screen.session().edit(prog::set(p, prog::Global, prog::field("effect", "effect"), n), "New Effect", "newfx"); })) { auto b = std::make_unique<ScreenButton>(i.name.replace("Edit This Effect", "Edit").replace("New Effect", "New")); b->height = 13; b->onClick = i.run; b->setEnabled(i.enabled); b->setTooltip(i.hint); float w = float(b->bestWidth()) - 6; bx -= w; put(std::move(b), bx, 7, w, 22); bx -= 5; }
        struct Row { const char *group, *adjust, *depth, *source, *parameter, *name; }; float y = 66; for (auto& r : { Row{ "effect", "wetDry", "wetDepth", "wetSrc", nullptr, "Wet/Dry" }, { "fxmodA", "fxAdjust1", "fxDepth1", "fxSrc1", "fxParam1", "Adjust" }, { "fxmodB", "fxAdjust2", "fxDepth2", "fxSrc2", "fxParam2", "Adjust" } }) {
            auto a = c.program(g, prog::field(r.group, r.adjust)); a.brief = r.name; auto d = c.program(g, prog::field(r.group, r.depth)); d.brief = "Depth"; d.colour = source(g, prog::field(r.group, r.source)); auto s = c.program(g, prog::field(r.group, r.source)); s.brief = "Source"; s.colour = d.colour; cell(std::move(a), r.parameter ? CellView::Knob : CellView::Big, 1192, y, 72, r.parameter ? 74.f : 82.f); cell(std::move(d), CellView::Knob, 1266, y + (r.parameter ? 0.f : 4.f), 66, 74); cell(std::move(s), CellView::Chip, 1336, y + (r.parameter ? 38.f : 20.f), 82, 32);
            if (r.parameter) { auto p = c.program(g, prog::field(r.group, r.parameter)); p.brief = String("Parameter ") + (String(r.group) == "fxmodA" ? "A" : "B"); cell(std::move(p), CellView::Chip, 1336, y + 2, 82, 32); } y += r.parameter ? 76.f : 82.f; }
    }
    void common() { float y = 338; for (auto& f : prog::group("common")) { auto x = screen.cells.program(prog::Global, f); x.brief = x.label; cell(std::move(x), CellView::Mini, 1194, y, 224, 17.5f); y += 17.9f; } }
    void title(float x, const String& t, Colour c) { labels_.push_back({ { x + 16, 610, 200, 24 }, t, 14.5f, c, J::centredLeft }); }
    void sections() {
        auto& c = screen.cells; int l = screen.layer; float w = W; auto chip = [&](const prog::Field& f, int layer, const String& n, float x, float y, float cw, bool src = false) { auto v = c.program(layer, f); v.brief = n; if (src || f.kind == prog::Kind::Source) v.colour = source(layer, f); cell(std::move(v), CellView::Chip, x, y, cw, 34); };
        auto knob = [&](const prog::Field& f, int layer, const String& n, float cx, float y, Colour col, CellView::Style st = CellView::Knob) { auto v = c.program(layer, f); v.brief = n; v.colour = [col] { return col; }; float cw = st == CellView::Small ? 48.f : 92.f; cell(std::move(v), st, cx - cw / 2, y, cw, st == CellView::Small ? 62.f : st == CellView::Big ? 82.f : 74.f); };
        switch (screen.section) {
            case 0: { int i = 0; for (auto [name, tag] : { std::pair{ "AMPENV", int(prog::AMPENV) }, { "ENV2", int(prog::ENV2) }, { "ENV3", int(prog::ENV3) } }) { float x = w / 3 * float(i++), ew = w / 3; title(x, name, ink::orange); auto& e = prog::envelope(tag); float mx = x + ew - 14; auto mini = [&](const prog::Field& f, const String& n, float mw) { auto v = c.program(l, f); v.brief = n; mx -= mw; cell(std::move(v), CellView::Mini, mx, 613, mw - 8, 18); }; mini(e.count, "Times", 86); mini(e.loop, "Loop", 122); if (tag == prog::AMPENV) mini(prog::ampModeField(), "Mode", 86); put(std::make_unique<EnvelopeGraph>(m, tag), x + 14, 636, ew - 28, 72);
                float k = (ew - 48) / 7; labels_.push_back({ { x + 12, 722, 34, 16 }, "Time", 11, ink::dim, J::centredLeft }); labels_.push_back({ { x + 12, 784, 34, 16 }, "Level", 11, ink::dim, J::centredLeft }); for (size_t p = 0; p < 7; ++p) { float cx = x + 42 + k * (float(p) + .5f); knob(e.points[p].time, l, e.points[p].name, cx, 710, ink::orange, CellView::Small); if (e.points[p].level) knob(*e.points[p].level, l, e.points[p].name, cx, 773, ink::orange, CellView::Small); } } break; }
            case 1: { int i = 0; for (auto& g : prog::envctlGroups()) { float x = w / 3 * float(i++), k = (w / 3 - 24) / 3; title(x, u8(g.id).toUpperCase(), ink::orange); int n = 0; for (auto& f : g.fields) if (f.kind != prog::Kind::Source) { String b = f.id.find("Key") != std::string::npos ? "KeyTrk" : f.id.find("Vel") != std::string::npos ? "VelTrk" : brief(u8(f.label)); auto* s = find(g.fields, (g.id + "Src").c_str()); if (!s) for (auto& y : g.fields) if (y.kind == prog::Kind::Source) s = &y; bool dep = f.id.find("Depth") != std::string::npos; auto v = c.program(l, f); v.brief = b; if (dep && s) v.colour = source(l, *s); else if (b.contains("Trk")) v.colour = [] { return ink::pink; }; else v.colour = [] { return ink::orange; }; cell(std::move(v), CellView::Knob, x + 12 + k * float(n % 3) + k / 2 - 46, 642 + float(n / 3) * 88, 92, 74); ++n; } else chip(f, l, "Source", x + 12 + k * 1.5f - 50, 748, 100); } break; }
            case 2: { int i = 0; for (int tag : { int(prog::LFO1), int(prog::LFO2) }) { float x = w / 2 * float(i), cw = (w / 2 - 28) / 5; auto [mod, layer] = modulator(m, tag); title(x, u8(mod->name) + (layer == prog::Global ? " (all layers)" : ""), ink::yellow); put(std::make_unique<Picture>(m, i ? 116 : 114, ink::yellow), x + 14, 636, w / 2 - 28, 86); auto f = [&, mod = mod](const char* id) -> const prog::Field& { return *find(mod->fields, id); }; auto px = [&](int n) { return x + 14 + cw * float(n); }; chip(f("shape"), layer, "Shape", px(0) + 6, 744, cw - 12); knob(f("minRate"), layer, "Min rate", px(1) + cw / 2, 734, ink::yellow, CellView::Big); knob(f("maxRate"), layer, "Max rate", px(2) + cw / 2, 734, ink::yellow, CellView::Big); chip(f("rateCtl"), layer, "Rate control", px(3) + 6, 744, cw - 12); chip(f("phase"), layer, "Phase", px(4) + 6, 744, cw - 12); ++i; } break; }
            case 3: { int i = 0; for (int tag : { int(prog::ASR1), int(prog::ASR2) }) { float x = w / 2 * float(i), cw = (w / 2 - 28) / 5; auto [mod, layer] = modulator(m, tag); title(x, u8(mod->name) + (layer == prog::Global ? " (all layers)" : ""), ink::green); put(std::make_unique<Picture>(m, i ? 111 : 110, ink::green), x + 14, 636, w / 2 - 28, 86); auto f = [&, mod = mod](const char* id) -> const prog::Field& { return *find(mod->fields, id); }; auto px = [&](int n) { return x + 14 + cw * float(n); }; chip(f("trigger"), layer, "Trigger", px(0) + 6, 744, cw - 12); chip(f("mode"), layer, "Mode", px(1) + 6, 744, cw - 12); int n = 2; for (auto [id, t] : { std::pair{ "delay", "Delay" }, { "attack", "Attack" }, { "release", "Release" } }) knob(f(id), layer, t, px(n++) + cw / 2, 734, ink::green, CellView::Big); ++i; } break; }
            case 4: { int i = 0; for (int tag : { int(prog::FUN1), int(prog::FUN2), int(prog::FUN3), int(prog::FUN4) }) { float x = w / 4 * float(i++), cw = w / 4 - 28; auto [mod, layer] = modulator(m, tag); title(x, u8(mod->name) + (layer == prog::Global ? " (all layers)" : ""), ink::purple); chip(mod->fields[0], layer, "Function", x + 14, 644, cw); chip(mod->fields[1], layer, "Input a", x + 14, 700, cw / 2 - 5); chip(mod->fields[2], layer, "Input b", x + 14 + cw / 2 + 5, 700, cw / 2 - 5); }
                labels_.push_back({ { 14, 770, w - 28, 20 }, "A function makes one modulation source from two others. Choose FUN1 to FUN4 as the source of a knob to use it.", 13, ink::mut, J::centred }); break; }
            default: { int i = 0; for (auto [id, name] : { std::pair{ "playing", "PLAYING" }, { "enable", "ENABLE" }, { "pedals", "PEDALS AND RELEASE" }, { "vtrig", "VELOCITY TRIGGERS" } }) { float x = w / 4 * float(i++), y = 640; title(x, name, ink::pink); for (auto& f : prog::group(id)) { auto v = c.program(l, f); v.brief = v.label; if (f.kind == prog::Kind::Source) v.colour = source(l, f); cell(std::move(v), CellView::Mini, x + 12, y, w / 4 - 28, 26); y += 29; } } }
        }
    }
    Program_t m; std::vector<std::unique_ptr<Component>> views_; std::vector<Label> labels_;
};
}
std::unique_ptr<Page> programPage(Screen& s) { return std::make_unique<ProgramPage>(s); }
}
