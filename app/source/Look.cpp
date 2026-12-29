#include "Look.h"
#include <Resources.h>

namespace look {
using J = juce::Justification;
const std::vector<Scheme>& schemes() {
    static const Colour l{ 0xffb9cfe8 }, d{ 0xff14233f }, b{ 0xff2f51b4 }, w{ 0xfff4eedd }, lt{ 0xff93aed0 }, bt{ 0xff5f79c4 };
    static const std::vector<Scheme> v{
        { "Light", l, d, d, d, d, l, d, l, d, d, lt, lt, d, d, l },
        { "Blue", b, w, w, w, w, b, w, b, w, w, bt, bt, w, w, b },
        { "Night", Colour(0xff121e28), Colour(0xff33495a), Colour(0xffe6eff5), Colour(0xff9db2c0), Colour(0xff1f5366), Colour(0xfff0f9fc), Colour(0xff1a2a36), Colour(0xffe6eff5), Colour(0xff5fcbe8), Colour(0xfff6b94f), Colour(0xff2f4453), Colour(0xff22333f), Colour(0xff7f97a6), Colour(0xff1b4656), Colour(0xffe6eff5) } };
    return v;
}
static int now = 0;
const Scheme& screen() { return schemes()[size_t(now)]; } int screenIndex() { return now; } void setScreen(int i) { now = juce::jlimit(0, int(schemes().size()) - 1, i); }

static juce::Typeface::Ptr face(const char* d, int n) { return juce::Typeface::createSystemTypefaceFor(d, size_t(n)); }
juce::Font dots(float h) { static auto f = face(Resources::K2VastDots_ttf, Resources::K2VastDots_ttfSize); return juce::Font(juce::FontOptions(f)).withHeight(h); }
juce::Font label(float h, bool bold) { static auto a = face(Resources::ArchivoNarrowSemiBoldItalic_ttf, Resources::ArchivoNarrowSemiBoldItalic_ttfSize), b = face(Resources::ArchivoNarrowBoldItalic_ttf, Resources::ArchivoNarrowBoldItalic_ttfSize); return juce::Font(juce::FontOptions(bold ? b : a)).withPointHeight(h); }
juce::Font sans(float h, bool bold) { static auto a = face(Resources::OxygenRegular_ttf, Resources::OxygenRegular_ttfSize), b = face(Resources::OxygenBold_ttf, Resources::OxygenBold_ttfSize); return juce::Font(juce::FontOptions(bold ? b : a)).withPointHeight(h); }

void text(Graphics& g, const String& s, Rectangle<float> r, float h, Colour c, J j) {
    g.setFont(dots(h)); g.setColour(c); int most = juce::jmax(1, int((r.getWidth() + .5f) / (h * .75f))); String t = s; if (t.length() > most) t = t.substring(0, most - 1) + String::charToString(0x2026);
    float w = float(t.length()) * h * .75f, x = j.testFlags(J::left) ? r.getX() : j.testFlags(J::right) ? r.getRight() - w : r.getCentreX() - w / 2; // whole positions keep the dots sharp
    g.drawSingleLineText(t, juce::roundToInt(x), juce::roundToInt(r.getCentreY() - h / 2 + h * .875f));
}
void panel(Graphics& g, Rectangle<float> r, bool line) {
    juce::ColourGradient c(hw::panelTop, 0, r.getY(), hw::panelBottom, 0, r.getBottom(), false); c.addColour(.45, hw::panelMid); g.setGradientFill(c); g.fillRect(r);
    if (!line) return; auto l = r.reduced(16, 0).withY(r.getY() + 3).withHeight(1); juce::ColourGradient t(hw::teal, l.getX(), 0, hw::teal, l.getRight(), 0, false); t.addColour(.32, hw::teal); t.addColour(.6, hw::teal.withAlpha(.35f)); g.setGradientFill(t); g.fillRect(l);
}
void chassis(Graphics& g, Rectangle<float> r) {
    juce::ColourGradient c(hw::caseTop, 0, r.getY(), hw::caseBottom, 0, r.getBottom(), false); c.addColour(.12, hw::caseUpper); c.addColour(.6, hw::caseLower); g.setGradientFill(c); g.fillRect(r);
    g.setColour(Colour(0xff4a4b95)); g.fillRect(r.withHeight(1)); g.setColour(juce::Colours::white.withAlpha(.12f)); g.fillRect(r.withY(r.getY() + 1).withHeight(1));
}

int HardButton::bestWidth() const { return juce::roundToInt(juce::GlyphArrangement::getStringWidth(label(15), getButtonText())) + (light_ ? 43 : 28); }
void HardButton::paintButton(Graphics& g, bool over, bool down) {
    auto r = getLocalBounds().toFloat().reduced(2); bool on = getToggleState(), in = down || on; float a = isEnabled() ? 1.f : .45f;
    for (int i = 0; i < 3; ++i) { g.setColour(juce::Colours::black.withAlpha(.16f)); g.fillRoundedRectangle(r.translated(0, float(i) * .8f + .4f).expanded(float(i) * .5f), 5.5f); }
    juce::ColourGradient c = in ? juce::ColourGradient(Colour(0xff0b0b10), 0, r.getY(), Colour(0xff1c1d26), 0, r.getBottom(), false) : juce::ColourGradient(Colour(over ? 0xff3e3f4c : 0xff33343f), 0, r.getY(), Colour(over ? 0xff111117 : 0xff0b0b10), 0, r.getBottom(), false);
    if (!in) c.addColour(.45, Colour(over ? 0xff20212a : 0xff17181f));
    g.setGradientFill(c); g.fillRoundedRectangle(r, 5); g.setColour(in ? hw::accent : Colour(0xff96a0d7).withAlpha(.22f)); g.drawRoundedRectangle(r.expanded(.5f), 5.5f, 1);
    if (!in) { g.setColour(juce::Colours::white.withAlpha(.2f)); g.fillRect(r.reduced(4, 0).withHeight(1).translated(0, 1)); }
    if (hasKeyboardFocus(false)) { g.setColour(hw::accent); g.drawRoundedRectangle(r.reduced(1.5f), 4, 1.5f); }
    auto area = r;
    if (light_) {
        auto l = Rectangle<float>(8, 8).withCentre({ r.getX() + 17, r.getCentreY() });
        if (on) { juce::ColourGradient h(hw::led.withAlpha(.6f), l.getCentreX(), l.getCentreY(), hw::led.withAlpha(0.f), l.getCentreX() + 10, l.getCentreY(), true); g.setGradientFill(h); g.fillEllipse(l.expanded(6)); g.setColour(hw::led); g.fillEllipse(l); g.setColour(Colour(0xffffd6dc)); g.fillEllipse(l.reduced(2.4f)); }
        else { g.setColour(juce::Colours::black.withAlpha(.6f)); g.fillEllipse(l.expanded(1)); g.setColour(hw::ledOff); g.fillEllipse(l); }
        area.removeFromLeft(24);
    }
    g.setColour(Colour(0xfff3f4fa).withAlpha(a));
    if (!icon.isEmpty()) { g.strokePath(icon, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation(r.getCentreX() - 8, r.getCentreY() - 8)); return; }
    g.setFont(label(15)); g.drawText(getButtonText(), area, J::centred, false);
}
int ScreenButton::bestWidth() const { return juce::roundToInt(float(getButtonText().length()) * height * .75f) + 20; }
void ScreenButton::paintButton(Graphics& g, bool over, bool down) {
    auto& s = screen(); auto r = getLocalBounds().toFloat(); bool on = getToggleState() != down; Colour fg = (on ? s.onText : s.text).withAlpha(isEnabled() ? 1.f : .4f);
    if (!plain || on) { g.setColour(on ? s.on : s.bg); g.fillRect(r); }
    if (over && !on && isEnabled()) { g.setColour(s.track.withAlpha(.45f)); g.fillRect(r); }
    if (!plain) { g.setColour(s.line.withAlpha(isEnabled() ? 1.f : .4f)); g.drawRect(r, 1); }
    if (hasKeyboardFocus(false)) { g.setColour(fg); g.drawRect(r.reduced(2), 1); }
    if (icon) { juce::Path p; float x = r.getCentreX(), y = r.getCentreY(), d = icon < 0 ? 1.f : -1.f; p.startNewSubPath(x + 2.5f * d, y - 5); p.lineTo(x - 2.5f * d, y); p.lineTo(x + 2.5f * d, y + 5); g.setColour(fg); g.strokePath(p, juce::PathStrokeType(1.8f)); return; }
    look::text(g, getButtonText(), r.reduced(plain ? 4.f : 6.f, 0), height, fg, place);
}
void SoftButton::paintButton(Graphics& g, bool over, bool down) {
    auto r = getLocalBounds().toFloat().reduced(.5f); bool on = getToggleState() != down; g.setColour(on ? hw::rowOn : over ? hw::row.brighter(.1f) : hw::row); g.fillRoundedRectangle(r, 5); g.setColour(hasKeyboardFocus(false) ? hw::accent : hw::line); g.drawRoundedRectangle(r, 5, 1);
    g.setColour(hw::text.withAlpha(isEnabled() ? 1.f : .45f)); g.setFont(sans(13)); g.drawText(getButtonText(), r, J::centred, true);
}

// ---------------------------------------------------------------- one value
ScreenEditor::ScreenEditor() { setFont(dots(12)); setJustification(J::centred); setIndents(4, 0); setSelectAllWhenFocused(true); colours(); }
void ScreenEditor::colours() {
    auto& s = screen(); setColour(backgroundColourId, s.bg); setColour(textColourId, s.text); setColour(outlineColourId, s.line); setColour(focusedOutlineColourId, s.line); setColour(highlightColourId, s.text); setColour(highlightedTextColourId, s.bg); setColour(juce::CaretComponent::caretColourId, s.text);
    applyColourToAllText(s.text);
}
CellView::CellView(Cell c, Style s) : cell_(std::move(c)), style_(s) { setWantsKeyboardFocus(true); setTitle(cell_.label); setTooltip(cell_.hint); setMouseClickGrabsKeyboardFocus(true); }
Rectangle<int> CellView::valueArea() const {
    if (style_ == Knob) return { 6, getHeight() - 28, getWidth() - 12, 20 };
    int w = juce::jmin(cell_.wide ? 300 : cell_.options ? 190 : 132, getWidth() * (cell_.wide ? 3 : 2) / (cell_.wide ? 4 : 3) - 6); Rectangle<int> r(getWidth() - w, 2, w, getHeight() - 4); return cell_.number() ? r.reduced(24, 0) : r;
}
void CellView::resized() { if (edit_) edit_->setBounds(valueArea()); }
void CellView::paint(Graphics& g) {
    auto& s = screen(); int v = cell_.get(); auto [lo, hi] = cell_.limits(); auto val = cell_.text(v); auto va = valueArea(); bool focus = hasKeyboardFocus(true);
    if (style_ == Knob) {
        auto r = getLocalBounds().toFloat(); g.setColour(s.line); g.drawRect(r, focus ? 2.f : 1.f); text(g, cell_.brief, r.withHeight(28).reduced(4, 0), 12, s.text, J::centred);
        if (cell_.number()) {
            float n = hi > lo ? float(v - lo) / float(hi - lo) : 0, z = lo < 0 && hi > 0 ? float(-lo) / float(hi - lo) : 0; auto ang = [](float t) { return (-135 + 270 * t) * juce::MathConstants<float>::pi / 180; };
            juce::Point<float> c(r.getCentreX(), r.getY() + (r.getHeight() - 8) / 2 + 3); float rad = juce::jmin(24.f, (r.getHeight() - 58) / 2 + 2); juce::Path t, a; t.addCentredArc(c.x, c.y, rad, rad, 0, ang(0), ang(1), true); g.setColour(s.track); g.strokePath(t, juce::PathStrokeType(4));
            if (std::abs(n - z) > .002f) { a.addCentredArc(c.x, c.y, rad, rad, 0, ang(juce::jmin(n, z)), ang(juce::jmax(n, z)), true); g.setColour(s.c1); g.strokePath(a, juce::PathStrokeType(4)); }
            g.setColour(s.text); g.drawLine({ c.getPointOnCircumference(rad * .32f, ang(n)), c.getPointOnCircumference(rad * .78f, ang(n)) }, 2.5f);
            text(g, val, va.toFloat(), 12, s.text, J::centred);
        } else { auto b = Rectangle<float>(r.getX() + 8, r.getCentreY() - 10, r.getWidth() - 16, 26); bool on = cell_.toggle && v == cell_.limits().second; g.setColour(on ? s.on : s.bg); g.fillRect(b); g.setColour(s.line); g.drawRect(b, 1); text(g, val, b.reduced(3, 0), 12, on ? s.onText : s.text, J::centred); }
        return;
    }
    text(g, cell_.label, getLocalBounds().toFloat().withRight(float(va.getX()) - (cell_.number() ? 28.f : 4.f)), 12, s.text);
    bool on = cell_.toggle && v == hi; if (on) { g.setColour(s.on); g.fillRect(va); } g.setColour(s.line); g.drawRect(va, focus ? 2 : 1); text(g, val, va.toFloat().reduced(4, 0), 12, on ? s.onText : s.text, J::centred);
    if (cell_.number()) for (int d : { -1, 1 }) { auto b = d < 0 ? va.withX(va.getX() - 24).withWidth(25) : va.withX(va.getRight() - 1).withWidth(25); g.setColour(s.line); g.drawRect(b, 1); text(g, d < 0 ? "-" : "+", b.toFloat(), 12, (d < 0 ? v > lo : v < hi) ? s.text : s.track, J::centred); }
}
void CellView::put(int v) { auto [lo, hi] = cell_.limits(); v = juce::jlimit(lo, hi, v); if (v != cell_.get()) { cell_.set(v); repaint(); if (auto* h = getAccessibilityHandler()) h->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged); } }
void CellView::step(int by) {
    if (cell_.toggle) { auto [lo, hi] = cell_.limits(); cell_.set(cell_.get() == hi ? lo : hi); repaint(); return; }
    if (cell_.options) { auto o = cell_.options(); int v = cell_.get(), i = 0; while (i < int(o.size()) && o[size_t(i)].value != v) ++i; i = i == int(o.size()) ? 0 : juce::jlimit(0, int(o.size()) - 1, i + by); if (!o.empty() && o[size_t(i)].value != v) { cell_.set(o[size_t(i)].value); repaint(); } return; }
    put(cell_.get() + by);
}
void CellView::type() {
    if (!cell_.number() || !cell_.parse || edit_) return;
    edit_ = std::make_unique<ScreenEditor>(); addAndMakeVisible(*edit_); edit_->setBounds(valueArea()); edit_->setText(cell_.text(cell_.get()), false); edit_->grabKeyboardFocus(); edit_->selectAll();
    auto close = [this, safe = juce::Component::SafePointer<CellView>(this)](bool take) { if (!safe || !edit_) return; auto t = edit_->getText().trim(); auto was = cell_.text(cell_.get()); juce::MessageManager::callAsync([old = std::shared_ptr<juce::TextEditor>(std::move(edit_))] {}); if (take && t.isNotEmpty() && t != was) if (auto v = cell_.parse(t)) put(*v); if (safe) repaint(); };
    edit_->onReturnKey = [close, this] { close(true); grabKeyboardFocus(); }; edit_->onEscapeKey = [close, this] { close(false); grabKeyboardFocus(); }; edit_->onFocusLost = [close] { close(true); };
}
void CellView::mouseDown(const juce::MouseEvent& e) {
    dragging_ = false; last_ = e.getPosition(); from_ = pos_ = cell_.get(); if (!cell_.number()) return;
    if (style_ == Row) { auto va = valueArea(); if (e.x >= va.getX() - 24 && e.x < va.getX()) step(-1); else if (e.x >= va.getRight()) step(1); }
}
void CellView::mouseDrag(const juce::MouseEvent& e) {
    if (!cell_.number() || (style_ == Row && !valueArea().contains(e.getMouseDownPosition()))) return; if (!dragging_ && e.getDistanceFromDragStart() < 3) return;
    dragging_ = true; auto [lo, hi] = cell_.limits(); auto d = e.getPosition() - last_; last_ = e.getPosition(); pos_ = juce::jlimit(double(lo), double(hi), pos_ + (-d.y + d.x * .5) * (e.mods.isShiftDown() ? .2 : 1) / 170 * (hi - lo)); put(juce::roundToInt(pos_));
}
void CellView::mouseUp(const juce::MouseEvent& e) {
    if (dragging_) { dragging_ = false; return; } if (!contains(e.getPosition())) return;
    if (cell_.toggle) { if (style_ == Knob || valueArea().contains(e.getPosition())) step(1); return; }
    if (cell_.options) { if (choose && (style_ == Knob || valueArea().contains(e.getPosition()))) choose(cell_); return; }
    if (valueArea().contains(e.getPosition()) && e.getNumberOfClicks() == 1) type();
}
void CellView::mouseDoubleClick(const juce::MouseEvent& e) { if (cell_.number() && style_ == Knob && !valueArea().contains(e.getPosition())) put(cell_.start); }
void CellView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (style_ == Row || !cell_.number()) { Component::mouseWheelMove(e, w); return; } // the page scrolls
    static double rest = 0; auto [lo, hi] = cell_.limits(); rest += (w.isReversed ? -1 : 1) * w.deltaY * juce::jmax(8., (hi - lo) / 12.) * (e.mods.isShiftDown() ? .2 : 1); int n = int(rest); rest -= n; if (n) put(cell_.get() + n);
}
bool CellView::keyPressed(const juce::KeyPress& k) {
    using K = juce::KeyPress; int big = k.getModifiers().isShiftDown() ? 10 : 1;
    if (k.isKeyCode(K::upKey) || k.isKeyCode(K::rightKey)) { step(big); return true; } if (k.isKeyCode(K::downKey) || k.isKeyCode(K::leftKey)) { step(-big); return true; }
    if (k.isKeyCode(K::returnKey)) { if (cell_.toggle) step(1); else if (cell_.options) { if (choose) choose(cell_); } else type(); return true; }
    if (cell_.number() && (juce::CharacterFunctions::isDigit(k.getTextCharacter()) || k.getTextCharacter() == '-') && !k.getModifiers().isAnyModifierKeyDown()) { type(); if (edit_) edit_->setText(String::charToString(k.getTextCharacter()), false), edit_->moveCaretToEnd(); return true; }
    return false;
}
std::unique_ptr<juce::AccessibilityHandler> CellView::createAccessibilityHandler() {
    struct Value : juce::AccessibilityTextValueInterface { CellView& c; explicit Value(CellView& x) : c(x) {} bool isReadOnly() const override { return !c.cell_.parse; } String getCurrentValueAsString() const override { return c.cell_.text(c.cell_.get()); } void setValueAsString(const String& s) override { if (auto v = c.cell_.parse(s)) c.put(*v); } };
    juce::AccessibilityActions a; a.addAction(juce::AccessibilityActionType::press, [this] { if (cell_.toggle) step(1); else if (cell_.options) { if (choose) choose(cell_); } else type(); });
    return std::make_unique<juce::AccessibilityHandler>(*this, cell_.number() ? juce::AccessibilityRole::slider : juce::AccessibilityRole::button, std::move(a), juce::AccessibilityHandler::Interfaces(std::make_unique<Value>(*this)));
}

Theme::Theme() {
    setDefaultSansSerifTypeface(sans(14).getTypefacePtr());
    setColour(juce::PopupMenu::backgroundColourId, hw::bg); setColour(juce::PopupMenu::textColourId, hw::text); setColour(juce::PopupMenu::headerTextColourId, hw::mut); setColour(juce::PopupMenu::highlightedBackgroundColourId, hw::rowOn); setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour(juce::TextEditor::backgroundColourId, hw::well); setColour(juce::TextEditor::textColourId, hw::text); setColour(juce::TextEditor::outlineColourId, hw::line); setColour(juce::TextEditor::focusedOutlineColourId, hw::accent); setColour(juce::TextEditor::highlightColourId, hw::rowOn);
}
void Theme::drawScrollbar(Graphics& g, juce::ScrollBar& b, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool) { bool lcd = b.getProperties().contains("screen"); g.setColour((lcd ? screen().line : hw::line).withAlpha(over ? 1.f : .7f)); Rectangle<int> r = vertical ? Rectangle<int>(x + 2, start, w - 4, size) : Rectangle<int>(start, y + 2, size, h - 4); if (lcd) g.fillRect(r); else g.fillRoundedRectangle(r.toFloat(), 2); }
Rectangle<int> Theme::getTooltipBounds(const String& t, juce::Point<int> p, Rectangle<int> all) { juce::AttributedString a; a.append(t, sans(13)); juce::TextLayout l; l.createLayout(a, 300); return Rectangle<int>(p.x + 12, p.y + 16, int(l.getWidth()) + 18, int(l.getHeight()) + 12).constrainedWithin(all); }
void Theme::drawTooltip(Graphics& g, const String& t, int w, int h) { g.fillAll(hw::bg); g.setColour(hw::line); g.drawRect(0, 0, w, h); juce::AttributedString a; a.append(t, sans(13), hw::text); juce::TextLayout l; l.createLayout(a, float(w - 16)); l.draw(g, Rectangle<float>(9, 6, float(w - 16), float(h - 8))); }
}
