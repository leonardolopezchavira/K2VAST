#include "Hardware.h"
using namespace juce; using namespace look;
using J = juce::Justification;
static bool isBlack(int n) { int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
static int whitesBefore(int n) { static const int w[] = { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 }; return n / 12 * 7 + w[n % 12]; }

Keyboard::Keyboard(K2VastProcessor& p) : p_(p) { p_.keys().addListener(this); startTimerHz(50); setTitle("Keyboard"); }
Keyboard::~Keyboard() { allOff(); p_.keys().removeListener(this); }
void Keyboard::timerCallback() { if (changed_.exchange(false)) repaint(); if (!computer_.empty()) computerKeys(); }
Rectangle<float> Keyboard::keyArea(int n) const {
    const float top = 4, w = float(getWidth()) / float(whitesBefore(Last) - whitesBefore(First) + 1), h = float(getHeight()) - top, x = float(whitesBefore(n) - whitesBefore(First)) * w;
    if (!isBlack(n)) return { x, top, w, h };
    float shift = 0; switch (n % 12) { case 1: shift = .21f; break; case 3: shift = .37f; break; case 6: shift = .19f; break; case 8: shift = .29f; break; default: shift = .39f; } // each black key has its own place, as on a real keybed
    return { x + w * shift - w * .58f, top, w * .58f, h * .63f };
}
int Keyboard::noteAt(Point<float> p, float& v) const {
    for (bool black : { true, false }) for (int n = First; n <= Last; ++n) if (isBlack(n) == black) if (auto r = keyArea(n); r.contains(p)) { v = jlimit(.15f, 1.f, .25f + .8f * (p.y - r.getY()) / r.getHeight()); return n; }
    return -1;
}
void Keyboard::mouseDown(const MouseEvent& e) { mouseDrag(e); }
void Keyboard::mouseDrag(const MouseEvent& e) { float v = .8f; int n = noteAt(e.position, v); if (n == mouse_) return; if (mouse_ >= 0) p_.keys().noteOff(1, mouse_, .5f); mouse_ = n; if (n >= 0) p_.keys().noteOn(1, n, v); }
void Keyboard::mouseUp(const MouseEvent&) { if (mouse_ >= 0) p_.keys().noteOff(1, mouse_, .5f); mouse_ = -1; }
bool Keyboard::computerKeys() {
    static const String row = "awsedftgyhujkolp;"; bool any = false; auto mods = ModifierKeys::getCurrentModifiers(); bool free = !mods.isCommandDown() && !mods.isCtrlDown() && !mods.isAltDown();
    for (int i = 0; i < row.length(); ++i) {
        bool down = free && KeyPress::isKeyCurrentlyDown(row[i]); auto it = computer_.find(i); any = any || down;
        if (down && it == computer_.end()) { int n = octave_ * 12 + 12 + i; computer_[i] = n; p_.keys().noteOn(1, n, .8f); } else if (!down && it != computer_.end()) { p_.keys().noteOff(1, it->second, .5f); computer_.erase(it); }
    }
    static bool z = false, x = false; bool nz = free && KeyPress::isKeyCurrentlyDown('z'), nx = free && KeyPress::isKeyCurrentlyDown('x'); if (nz && !z) octave_ = jmax(0, octave_ - 1); if (nx && !x) octave_ = jmin(8, octave_ + 1); z = nz; x = nx; return any || nz || nx;
}
void Keyboard::allOff() { for (auto& c : computer_) p_.keys().noteOff(1, c.second, .5f); computer_.clear(); if (mouse_ >= 0) p_.keys().noteOff(1, mouse_, .5f); mouse_ = -1; }

static Path keyShape(Rectangle<float> r, float corner) { Path p; p.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner, false, false, true, true); return p; }
void Keyboard::drawWhite(Graphics& g, Rectangle<float> k, bool down, const String& name) const {
    auto r = k.reduced(.5f, 0); auto shape = keyShape(r, 3); ColourGradient c(Colour(down ? 0xff77777b : 0xffa9a9ab), 0, r.getY(), Colour(down ? 0xffaaaaaa : 0xffbdbcb8), 0, r.getBottom(), false);
    if (down) { c.addColour(.12, Colour(0xffbcbcbe)); c.addColour(.45, Colour(0xffd9d9d8)); c.addColour(.98, Colour(0xffe6e6e4)); }
    else { c.addColour(.07, Colour(0xffdedede)); c.addColour(.26, Colour(0xfff1f1ef)); c.addColour(.8, Colour(0xfffafaf8)); c.addColour(.945, Colour(0xfffdfdfb)); c.addColour(.955, Colour(0xffd5d4d0)); }
    g.setGradientFill(c); g.fillPath(shape);
    if (down) for (auto [x0, x1, a] : { std::tuple{ r.getX(), r.getX() + 6, .38f }, { r.getRight(), r.getRight() - 5, .28f } }) { g.setGradientFill(ColourGradient(Colour(0xff0a0a1e).withAlpha(a), x0, 0, Colour(0x000a0a1e), x1, 0, false)); g.fillPath(shape); }
    else { g.setColour(Colours::white); g.fillRect(r.withWidth(1).withTrimmedBottom(3)); g.setColour(Colour(0xff141428).withAlpha(.28f)); g.fillRect(r.withLeft(r.getRight() - 1.2f).withTrimmedBottom(3)); }
    if (name.isNotEmpty()) { g.setColour(Colour(0xff777a86)); g.setFont(sans(11)); g.drawText(name, r.withTrimmedBottom(down ? 5.f : 9.f).removeFromBottom(14), J::centred, false); }
}
void Keyboard::drawBlack(Graphics& g, Rectangle<float> r, bool down) const {
    for (int i = 4; i > 0; --i) { g.setColour(Colours::black.withAlpha(down ? .1f : .13f)); g.fillPath(keyShape(r.translated(down ? .6f : 1.6f, down ? .8f : 2.f).expanded(float(i) * (down ? .4f : .8f), float(i) * (down ? .4f : .8f)), 4)); }
    ColourGradient side(Colour(0xff2b2b30), r.getX(), 0, Colour(0xff0a0a0c), r.getRight(), 0, false); side.addColour(.14, Colour(0xff050507)); side.addColour(.82, Colour(0xff08080a)); side.addColour(.95, Colour(0xff3b3b42)); g.setGradientFill(side); g.fillPath(keyShape(r, 3));
    auto top = Rectangle<float>::leftTopRightBottom(r.getX() + r.getWidth() * .15f, r.getY(), r.getRight() - r.getWidth() * .19f, r.getBottom() - (down ? 4 : 9));
    ColourGradient t(Colour(down ? 0xff050506 : 0xff0b0b0d), 0, top.getY(), Colour(down ? 0xff26262c : 0xff34343b), 0, top.getBottom(), false); t.addColour(down ? .8 : .7, Colour(down ? 0xff141418 : 0xff1b1b20)); g.setGradientFill(t); g.fillPath(keyShape(top, 3));
    if (!down) { ColourGradient gl(Colours::white.withAlpha(.05f), top.getX(), 0, Colours::white.withAlpha(.03f), top.getRight(), 6, false); gl.addColour(.48, Colours::white.withAlpha(.2f)); g.setGradientFill(gl); g.fillPath(keyShape(top, 3)); g.setColour(Colours::white.withAlpha(.35f)); g.fillRect(top.getX() + 2, top.getBottom() - .2f, top.getWidth() - 4, 1.f); }
    auto lip = Rectangle<float>::leftTopRightBottom(r.getX() + r.getWidth() * .12f, r.getBottom() - (down ? 4 : 8), r.getRight() - r.getWidth() * .16f, r.getBottom() - 1); g.setGradientFill(ColourGradient(Colour(0xff3d3d45), 0, lip.getY(), Colour(0xff0c0c0f), 0, lip.getBottom(), false)); g.fillPath(keyShape(lip, 3));
}
void Keyboard::paint(Graphics& g) {
    g.fillAll(Colour(0xff050507)); auto lit = [&](int n) { return n >= lo_ && n <= hi_; }; auto down = [&](int n) { return p_.keys().isNoteOnForChannels(0xffff, n); };
    for (int n = First; n <= Last; ++n) if (!isBlack(n)) {
        auto r = keyArea(n); g.setGradientFill(lit(n) ? ColourGradient(Colour(0xff8ff5ea), 0, 0, Colour(0xff2fb5aa), 0, 4, false) : ColourGradient(Colour(0xff0b0b12), 0, 0, Colour(0xff0b0b12), 0, 4, false)); g.fillRect(r.withY(0).withHeight(4).reduced(.4f, 0));
        drawWhite(g, r, down(n), n % 12 == 0 ? "C" + String(n / 12 - 1) : String());
    }
    for (int n = First; n <= Last; ++n) if (isBlack(n)) drawBlack(g, keyArea(n), down(n));
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(.35f), 0, 4, Colours::transparentBlack, 0, 10, false)); g.fillRect(0, 4, getWidth(), 6);
}

// ---------------------------------------------------------------- wheels
Wheel::Wheel(K2VastProcessor& p, K2VastProcessor::Control c, const String& n) : p_(p), control_(c) { setTitle(n + " wheel"); startTimerHz(40); }
void Wheel::put(float v) { auto& a = p_.control(control_); a.setValueNotifyingHost(jlimit(0.f, 1.f, v)); }
void Wheel::timerCallback() { float v = held_ ? p_.control(control_).getValue() : p_.shown(control_); if (std::abs(v - drawn_) > .001f) { drawn_ = v; repaint(); } }
void Wheel::mouseDown(const MouseEvent&) { held_ = true; from_ = pitch() ? .5f : p_.shown(control_); p_.control(control_).beginChangeGesture(); }
void Wheel::mouseDrag(const MouseEvent& e) { put(from_ - float(e.getDistanceFromDragStartY()) / (pitch() ? 110.f : 90.f)); timerCallback(); }
void Wheel::mouseUp(const MouseEvent&) { if (pitch()) put(.5f); p_.control(control_).endChangeGesture(); held_ = false; }
void Wheel::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w) { if (!pitch()) put(p_.shown(control_) + w.deltaY * .4f); }
void Wheel::paint(Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced(3); g.setColour(Colour(0xff787dcd).withAlpha(.28f)); g.fillRoundedRectangle(r.expanded(3), 7); g.setColour(Colour(0xff10123a)); g.fillRoundedRectangle(r.expanded(2), 6.5f); g.setColour(Colour(0xff030305)); g.fillRoundedRectangle(r, 5);
    auto w = r.reduced(4, 2); Path clip; clip.addRoundedRectangle(w, 3); g.saveState(); g.reduceClipRegion(clip);
    ColourGradient c(Colour(0xff040405), 0, w.getY(), Colour(0xff020203), 0, w.getBottom(), false); c.addColour(.2, Colour(0xff17171b)); c.addColour(.46, Colour(0xff45454e)); c.addColour(.62, Colour(0xff2c2c33)); c.addColour(.85, Colour(0xff101013)); g.setGradientFill(c); g.fillRect(w);
    const float half = w.getHeight() / 2, cy = w.getCentreY(), v = drawn_ < 0 ? p_.shown(control_) : drawn_, turn = pitch() ? (v - .5f) * 92 : -46 + v * 92; auto rad = [](float a) { return a * MathConstants<float>::pi / 180; };
    for (int j = -17; j <= 17; ++j) { // the ribs are on a cylinder, so they are closer together near its edges
        float a = float(j) * 9 + turn; if (std::abs(j) < 2 || std::abs(a) > 80) continue; float co = std::cos(rad(a)), y = cy - half * std::sin(rad(a)), t = .5f + 2.2f * co;
        g.setColour(Colours::black.withAlpha(.65f)); g.fillRect(w.getX(), y - t / 2, w.getWidth(), t); g.setColour(Colours::white.withAlpha(.18f)); g.fillRect(w.getX(), y + t / 2, w.getWidth(), .25f + .8f * co);
    }
    float y1 = cy - half * std::sin(rad(turn + 10)), y2 = cy - half * std::sin(rad(turn - 10)); ColourGradient n(Colours::black, 0, y1, Colour(0xff6d6d79), 0, y2, false); n.addColour(.55, Colour(0xff1d1d22)); g.setGradientFill(n); g.fillRoundedRectangle(w.getX(), y1, w.getWidth(), y2 - y1, 4);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(.6f), w.getX(), 0, Colours::transparentBlack, w.getX() + 5, 0, false)); g.fillRect(w); g.setColour(Colours::white.withAlpha(.14f)); g.fillRect(w.withLeft(w.getRight() - 1)); g.restoreState();
}
// ---------------------------------------------------------------- sliders
PanelSlider::PanelSlider(K2VastProcessor& p, int c, const String& n) : p_(p), control_(c) { setTitle(n + " slider"); startTimerHz(40); }
RangedAudioParameter& PanelSlider::parameter() const { return control_ < 0 ? p_.volume() : p_.control(K2VastProcessor::Control(control_)); }
float PanelSlider::value() const { return control_ < 0 ? p_.volume().getValue() : p_.shown(K2VastProcessor::Control(control_)); }
void PanelSlider::timerCallback() { if (float v = value(); std::abs(v - drawn_) > .001f) { drawn_ = v; repaint(); } }
void PanelSlider::mouseDown(const MouseEvent&) { from_ = value(); parameter().beginChangeGesture(); }
void PanelSlider::mouseDrag(const MouseEvent& e) { parameter().setValueNotifyingHost(jlimit(0.f, 1.f, from_ - float(e.getDistanceFromDragStartY()) / float(getHeight() - 30) * (e.mods.isShiftDown() ? .2f : 1.f))); }
void PanelSlider::mouseUp(const MouseEvent&) { parameter().endChangeGesture(); }
void PanelSlider::mouseDoubleClick(const MouseEvent&) { parameter().setValueNotifyingHost(parameter().getDefaultValue()); }
void PanelSlider::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w) { parameter().setValueNotifyingHost(jlimit(0.f, 1.f, value() + w.deltaY * .4f)); }
void PanelSlider::paint(Graphics& g) {
    float h = float(getHeight()), travel = h - 30, y = 15 + travel * (1 - (drawn_ < 0 ? value() : drawn_)); g.setColour(hw::label.withAlpha(.85f)); for (int i = 0; i <= 8; ++i) g.fillRect(0.f, 15 + travel * float(i) / 8, 9.f, 1.f);
    Rectangle<float> slot(15, 2, 26, h - 4); g.setColour(Colour(0xff1a1f3e)); g.fillRoundedRectangle(slot, 3); g.setColour(Colours::black.withAlpha(.55f)); g.drawRoundedRectangle(slot.reduced(.5f), 3, 1); g.setColour(Colours::white.withAlpha(.08f)); g.fillRect(slot.getX() + 3, slot.getBottom(), 20.f, 1.f); g.setColour(Colour(0xff020204)); g.fillRoundedRectangle(26, 7, 4, h - 14, 2);
    Rectangle<float> cap(16, y - 14, 24, 28); for (int i = 4; i > 0; --i) { g.setColour(Colours::black.withAlpha(.14f)); g.fillRoundedRectangle(cap.translated(0, 3).expanded(float(i) * .7f), 4); }
    ColourGradient c(Colour(0xff3b3b43), 0, cap.getY(), Colour(0xff2a2a31), 0, cap.getBottom(), false); c.addColour(.22, Colour(0xff15151a)); c.addColour(.5, Colour(0xff222228)); c.addColour(.55, Colour(0xff1a1a1f)); c.addColour(.8, Colour(0xff0a0a0d)); g.setGradientFill(c); g.fillRoundedRectangle(cap, 3); g.setColour(Colour(0xfff3f3f6)); g.fillRect(cap.getX(), y - 1, cap.getWidth(), 2.f); g.setColour(Colours::white.withAlpha(.14f)); g.fillRect(cap.getX(), cap.getY() + 3, 1.f, cap.getHeight() - 6);
}
