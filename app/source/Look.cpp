#include "Look.h"
#include <Resources.h>

namespace look {
using J = Justification;
namespace ink {
static const Inks kDark{ 0xff0f1012, 0xff212328, 0xff26282d, 0xff1d1f23, 0xff17181c, 0xff121316, 0xff1f2126, 0xff3a3d45, 0xff4a4d56, 0xff2d3037, 0xffe9eaee, 0xff9da1ab, 0xff8b909c, 0xff101113, 0xff1f4d4b, 0xff3fd0c4, 0xfff05fb5, 0xfff58a4b, 0xfff0c44c, 0xff62cf7a, 0xffa58bff, 0xff141518, 0xffc9ccd2, 0xfff3f4f6, 0xffc3c6cc, 0xff1d1f23, 0xff5d6069, 0xff3a3c43, 0xffe9eaee, 0x00000000, 0xff34363c, 0xff2a2c31, 0xfffafafc, 0x12f4f5f8, 0x8c08090a, 0x59050608 };
static const Inks kLight{ 0xffc5cbd4, 0xfff4f5f7, 0xffeceef2, 0xffe0e4ea, 0xfff8f9fb, 0xfffafbfc, 0xffdbe0e7, 0xffbcc3cd, 0xffa7afbb, 0xffd7dce4, 0xff1c2028, 0xff474e5a, 0xff5a616d, 0xfff8fafb, 0xffb9dfdb, 0xff086b65, 0xffa81f72, 0xffa34208, 0xff755500, 0xff1c6b33, 0xff5a3dc0, 0xffd0d6de, 0xfffafbfc, 0xff4a515e, 0xff2b303a, 0xfff4f5f7, 0xfffcfcfd, 0xffd5dae2, 0xff1c2028, 0xffa1a9b6, 0xffe6e9ee, 0xffdce0e6, 0xff10131a, 0x14202838, 0x59303844, 0x38303848 };
Colour back, bar, panel, panel2, well, box, tile, line, track, button, text, mut, dim, dark, chosen, teal, pink, orange, yellow, green, purple, strip, key, bigTop, bigLow, bigMark, knobTop, knobLow, knobMark, knobEdge, offTop, offLow, bright, hover, veil, shadow;
static bool light_ = false; bool light() { return light_; }
void use(bool l) { light_ = l; auto& i = l ? kLight : kDark; back = Colour(i.back); bar = Colour(i.bar); panel = Colour(i.panel); panel2 = Colour(i.panel2); well = Colour(i.well); box = Colour(i.box); tile = Colour(i.tile); line = Colour(i.line); track = Colour(i.track); button = Colour(i.button); text = Colour(i.text); mut = Colour(i.mut); dim = Colour(i.dim); dark = Colour(i.dark); chosen = Colour(i.chosen); teal = Colour(i.teal); pink = Colour(i.pink); orange = Colour(i.orange); yellow = Colour(i.yellow); green = Colour(i.green); purple = Colour(i.purple); strip = Colour(i.strip); key = Colour(i.key); bigTop = Colour(i.bigTop); bigLow = Colour(i.bigLow); bigMark = Colour(i.bigMark); knobTop = Colour(i.knobTop); knobLow = Colour(i.knobLow); knobMark = Colour(i.knobMark); knobEdge = Colour(i.knobEdge); offTop = Colour(i.offTop); offLow = Colour(i.offLow); bright = Colour(i.bright); hover = Colour(i.hover); veil = Colour(i.veil); shadow = Colour(i.shadow); }
static const bool ready_ = (use(true), true);
}
Scheme screen() { return { ink::panel, ink::line, ink::text, ink::mut, ink::teal, ink::dark, ink::panel2, ink::text, ink::teal, ink::teal, ink::track, ink::line.withAlpha(.55f) }; }

static juce::Typeface::Ptr face(const char* d, int n) { return juce::Typeface::createSystemTypefaceFor(d, size_t(n)); }
juce::Font font(float size, Weight w) {
    static const juce::Typeface::Ptr f[] = { face(Resources::RobotoCondensedRegular_ttf, Resources::RobotoCondensedRegular_ttfSize), face(Resources::RobotoCondensedMedium_ttf, Resources::RobotoCondensedMedium_ttfSize), face(Resources::RobotoCondensedSemiBold_ttf, Resources::RobotoCondensedSemiBold_ttfSize) };
    return juce::Font(juce::FontOptions(f[w])).withPointHeight(size > 24 ? size : size > 15.5f ? 18.f : size > 13.25f ? 14.f : 12.5f);
}
float widthOf(const String& s, const juce::Font& f) { return juce::GlyphArrangement::getStringWidth(f, s); }
void text(Graphics& g, const String& s, Rectangle<float> r, float size, Colour c, J j, Weight w) { if (s.isEmpty() || r.getWidth() < 2) return; g.setFont(font(size, w)); g.setColour(c); g.drawText(s, r, j, true); }
void panel(Graphics& g, Rectangle<float> r, Colour c, float corner) { g.setColour(c); g.fillRoundedRectangle(r, corner); }
void curve(Graphics& g, const Path& p, float bottom, Colour c, float width) {
    if (p.isEmpty()) return; auto b = p.getBounds(); Path f = p; f.lineTo(f.getCurrentPosition().x, bottom); f.lineTo(b.getX(), bottom); f.closeSubPath();
    g.setGradientFill(juce::ColourGradient(c.withAlpha(.42f), 0, b.getY(), c.withAlpha(.03f), 0, juce::jmax(b.getY() + 1, bottom), false)); g.fillPath(f); g.setColour(c); g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
static float angle(float v) { return (-140 + 280 * v) * juce::MathConstants<float>::pi / 180; }
Point<float> onKnob(Point<float> c, float r, float v) { return c.getPointOnCircumference(r, angle(v)); }
void knob(Graphics& g, Point<float> c, float r, float v, float z, Colour col, bool big, bool enabled) {
    juce::PathStrokeType st(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); Path t; t.addCentredArc(c.x, c.y, r + 4, r + 4, 0, angle(0), angle(1), true); g.setColour(ink::track); g.strokePath(t, st);
    if (std::abs(v - z) > .004f && enabled) { Path a; a.addCentredArc(c.x, c.y, r + 4, r + 4, 0, angle(juce::jmin(v, z)), angle(juce::jmax(v, z)), true); g.setColour(col); st.setStrokeThickness(2.6f); g.strokePath(a, st); }
    auto b = Rectangle<float>(2 * r, 2 * r).withCentre(c); g.setColour(ink::shadow); g.fillEllipse(b.translated(0, 2)); auto top = !enabled ? ink::offTop : big ? ink::bigTop : ink::knobTop, low = !enabled ? ink::offLow : big ? ink::bigLow : ink::knobLow;
    g.setGradientFill(juce::ColourGradient(top, 0, b.getY(), low, 0, b.getBottom(), false)); g.fillEllipse(b); if (!big && !ink::knobEdge.isTransparent()) { g.setColour(ink::knobEdge); g.drawEllipse(b, 1); } g.setColour(!enabled ? ink::dim : big ? ink::bigMark : ink::knobMark); g.drawLine({ onKnob(c, r * .45f, v), onKnob(c, r * .86f, v) }, 2);
}

int ScreenButton::bestWidth() const { return juce::roundToInt(widthOf(getButtonText(), font(height))) + 24; }
void ScreenButton::paintButton(Graphics& g, bool over, bool down) {
    auto r = getLocalBounds().toFloat().reduced(.5f); bool on = getToggleState() != down, lit = strong && isEnabled(); float a = isEnabled() ? 1.f : .4f; Colour fg = (lit ? ink::dark : on ? ink::teal : ink::text).withAlpha(a);
    if (tab) { look::text(g, getButtonText(), r, height, getToggleState() || over ? ink::text : ink::mut, J::centred, Medium); if (hasKeyboardFocus(false)) { g.setColour(ink::teal); g.drawRoundedRectangle(r.reduced(3), 5, 1); } return; }
    if (!plain || on) { g.setColour(lit ? ink::teal : on ? ink::box : ink::button.withAlpha(a)); g.fillRoundedRectangle(r, 6); }
    if (over && isEnabled()) { g.setColour(ink::hover); g.fillRoundedRectangle(r, 6); }
    if (on || hasKeyboardFocus(false)) { g.setColour(ink::teal.withAlpha(.8f)); g.drawRoundedRectangle(r, 6, 1); }
    if (icon) { Path p; float x = r.getCentreX(), y = r.getCentreY(), d = icon < 0 ? 1.f : -1.f; p.startNewSubPath(x + 2.2f * d, y - 4.5f); p.lineTo(x - 2.2f * d, y); p.lineTo(x + 2.2f * d, y + 4.5f); g.setColour(over ? ink::text : ink::mut); g.strokePath(p, juce::PathStrokeType(1.6f)); return; }
    look::text(g, getButtonText(), r.reduced(plain ? 4.f : 8.f, 0), height, fg, place);
}
void IconButton::paintButton(Graphics& g, bool over, bool down) {
    auto c = (getToggleState() ? ink::teal : over ? ink::bright : ink::text).withAlpha(isEnabled() ? down ? .6f : 1.f : .3f); g.setColour(c); auto b = getLocalBounds().toFloat().getCentre(); auto t = juce::AffineTransform::translation(b.x - 12, b.y - 12); // the pictures are 24 by 24
    if (filled || (getToggleState() && path_.isEmpty())) g.fillPath(path_, t); else g.strokePath(path_, juce::PathStrokeType(width_, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t); if (hasKeyboardFocus(false)) { g.setColour(ink::teal); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1), 5, 1); }
}

// ---------------------------------------------------------------- one value
ScreenEditor::ScreenEditor() { setFont(font(14)); setJustification(J::centred); setIndents(6, 0); setSelectAllWhenFocused(true); colours(); }
void ScreenEditor::colours() { setColour(backgroundColourId, ink::box); setColour(textColourId, ink::text); setColour(outlineColourId, ink::line); setColour(focusedOutlineColourId, ink::teal); setColour(highlightColourId, ink::chosen); setColour(highlightedTextColourId, ink::text); setColour(juce::CaretComponent::caretColourId, ink::teal); applyColourToAllText(ink::text); if (auto t = getTextToShowWhenEmpty(); t.isNotEmpty()) setTextToShowWhenEmpty(t, ink::dim); }
CellView::CellView(Cell c, Style s) : cell_(std::move(c)), style_(s) { setWantsKeyboardFocus(true); setTitle(cell_.label); setTooltip(cell_.hint); setMouseClickGrabsKeyboardFocus(true); }
Rectangle<int> CellView::valueArea() const {
    if (round()) { int y = juce::roundToInt(radius() * 2 + 4 + 5 + (style_ == Small ? 13 : 15)); return { 0, y, getWidth(), 17 }; }
    if (style_ == Mini) return getLocalBounds().withLeft(getWidth() / 3); if (style_ == Chip) return getLocalBounds().withTop(getHeight() - 18);
    int w = juce::jmin(cell_.wide ? 300 : cell_.options ? 190 : 150, getWidth() * (cell_.wide ? 3 : 2) / (cell_.wide ? 4 : 3) - 6); Rectangle<int> r(getWidth() - w, 2, w, getHeight() - 4); return cell_.number() ? r.reduced(24, 0) : r;
}
void CellView::resized() { if (edit_) edit_->setBounds(valueArea()); }
String CellView::look() const { auto [lo, hi] = cell_.limits(); int v = cell_.get(); return cell_.text(v) + "|" + String(v) + "|" + String(lo) + "|" + String(hi) + (cell_.colour ? cell_.colour().toString() : String()); }
void CellView::refresh() { if (look() != shown_) repaint(); }
void CellView::paint(Graphics& g) {
    shown_ = look(); int v = cell_.get(); auto [lo, hi] = cell_.limits(); auto val = cell_.text(v); auto va = valueArea(); bool focus = hasKeyboardFocus(true), lit = cell_.toggle && v == hi; auto r = getLocalBounds().toFloat(); auto col = cell_.colour ? cell_.colour() : ink::teal; bool off = v == 0 && !cell_.number() && (val == "OFF" || val == "None");
    auto chip = [&](Rectangle<float> b, float size) { b = b.reduced(.5f); g.setColour(ink::box); g.fillRoundedRectangle(b, 5); g.setColour(focus ? ink::teal : over_ ? ink::track : ink::line); g.drawRoundedRectangle(b, 5, 1); g.setColour(off || (cell_.toggle && !lit) ? ink::dim : cell_.colour || lit ? col : ink::text); g.setFont(font(size)); g.drawFittedText(val, b.reduced(4, 0).toNearestInt(), J::centred, 1, .75f); };
    if (round()) {
        float rad = radius(); Point<float> c(r.getCentreX(), rad + 6); bool on = isEnabled();
        if (cell_.number()) { float n = hi > lo ? float(v - lo) / float(hi - lo) : 0, z = lo < 0 && hi > 0 ? float(-lo) / float(hi - lo) : 0; if (over_ || focus) { g.setColour(ink::hover.withMultipliedAlpha(focus ? 1.4f : .8f)); g.fillEllipse(Rectangle<float>(2 * rad + 14, 2 * rad + 14).withCentre(c)); } knob(g, c, rad, n, z, col, style_ == Big, on);
            text(g, cell_.brief, { 0, rad * 2 + 8, r.getWidth(), 16 }, style_ == Small ? 12.f : 13.f, on ? ink::text : ink::dim, J::centred); text(g, val, va.toFloat(), 12, v != (lo < 0 && hi > 0 ? 0 : lo) && on ? col : ink::mut, J::centred); }
        else { chip(Rectangle<float>(r.getWidth() - 8, 24).withCentre(c), 13); text(g, cell_.brief, { 0, rad * 2 + 8, r.getWidth(), 16 }, 13, ink::text, J::centred); }
        return;
    }
    if (style_ == Mini) {
        if (over_ || focus) { g.setColour(ink::hover.withMultipliedAlpha(focus ? 1.4f : .8f)); g.fillRoundedRectangle(r, 3); } float lw = widthOf(cell_.brief, font(12.5f)) + 6; text(g, cell_.brief, r.reduced(3, 0), 12.5f, ink::mut);
        g.setFont(font(12.5f)); g.setColour(off || (cell_.toggle && !lit) || (cell_.number() && v == 0) ? ink::dim : cell_.colour || lit ? col : ink::text); g.drawFittedText(val, r.withLeft(juce::jmin(lw, r.getWidth() * .6f)).withTrimmedRight(3).toNearestInt(), J::centredRight, 1, .75f); g.setColour(ink::line.withAlpha(.6f)); g.fillRect(0.f, r.getBottom() - 1, r.getWidth(), 1.f); return;
    }
    if (style_ == Chip) { if (va.getY() >= 12) text(g, cell_.brief, r.withHeight(float(va.getY())), 11.5f, ink::mut, J::centred); chip(va.toFloat(), 12.5f); return; }
    text(g, cell_.label, r.withRight(float(va.getX()) - (cell_.number() ? 28.f : 4.f)), 14, ink::text); chip(va.toFloat(), 14);
    if (cell_.number()) for (int d : { -1, 1 }) text(g, d < 0 ? "-" : "+", (d < 0 ? va.withX(va.getX() - 24) : va.withX(va.getRight())).withWidth(24).toFloat(), 16, (d < 0 ? v > lo : v < hi) ? ink::mut : ink::line, J::centred);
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
    if (!cell_.number() || (!all() && !valueArea().contains(e.getMouseDownPosition()))) return; if (!dragging_ && e.getDistanceFromDragStart() < 3) return;
    dragging_ = true; auto [lo, hi] = cell_.limits(); auto d = e.getPosition() - last_; last_ = e.getPosition(); pos_ = juce::jlimit(double(lo), double(hi), pos_ + (-d.y + d.x * .5) * (e.mods.isShiftDown() ? .2 : 1) / 170 * (hi - lo)); put(juce::roundToInt(pos_));
}
void CellView::mouseUp(const juce::MouseEvent& e) {
    if (dragging_) { dragging_ = false; return; } if (!contains(e.getPosition())) return;
    if (cell_.toggle) { if (all() || valueArea().contains(e.getPosition())) step(1); return; }
    if (cell_.options) { if (choose && (all() || valueArea().contains(e.getPosition()))) choose(cell_); return; }
    if (valueArea().contains(e.getPosition()) && e.getNumberOfClicks() == 1) type();
}
void CellView::mouseDoubleClick(const juce::MouseEvent& e) { if (cell_.number() && round() && !valueArea().contains(e.getPosition())) put(cell_.start); }
void CellView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (!round() || !cell_.number()) { Component::mouseWheelMove(e, w); return; } // the page scrolls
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

Theme::Theme() { setDefaultSansSerifTypeface(font(14).getTypefacePtr()); colours(); }
void Theme::colours() {
    setColourScheme(ink::light() ? getLightColourScheme() : getDarkColourScheme());
    setColour(juce::PopupMenu::backgroundColourId, ink::bar); setColour(juce::PopupMenu::textColourId, ink::text); setColour(juce::PopupMenu::headerTextColourId, ink::mut); setColour(juce::PopupMenu::highlightedBackgroundColourId, ink::chosen); setColour(juce::PopupMenu::highlightedTextColourId, ink::text); setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
}
void Theme::drawScrollbar(Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool) { g.setColour(ink::track.withAlpha(over ? 1.f : .7f)); g.fillRoundedRectangle((vertical ? Rectangle<int>(x + 2, start, w - 4, size) : Rectangle<int>(start, y + 2, size, h - 4)).toFloat(), 4); }
void Theme::fillTextEditorBackground(Graphics& g, int w, int h, juce::TextEditor& e) { g.setColour(e.findColour(juce::TextEditor::backgroundColourId)); g.fillRoundedRectangle(0, 0, float(w), float(h), 6); }
void Theme::drawTextEditorOutline(Graphics& g, int w, int h, juce::TextEditor& e) { g.setColour(e.hasKeyboardFocus(true) ? ink::teal : ink::line); g.drawRoundedRectangle(.5f, .5f, float(w) - 1, float(h) - 1, 6, 1); if (e.hasKeyboardFocus(true) && e.isEmpty() && e.getTextToShowWhenEmpty().isNotEmpty()) text(g, e.getTextToShowWhenEmpty(), { 14, 0, float(w) - 20, float(h) }, 14, ink::dim); }
Rectangle<int> Theme::getTooltipBounds(const String& t, Point<int> p, Rectangle<int> all) { juce::AttributedString a; a.append(t, font(13)); juce::TextLayout l; l.createLayout(a, 300); return Rectangle<int>(p.x + 12, p.y + 16, int(l.getWidth()) + 18, int(l.getHeight()) + 12).constrainedWithin(all); }
void Theme::drawTooltip(Graphics& g, const String& t, int w, int h) { g.fillAll(ink::bar); g.setColour(ink::track); g.drawRect(0, 0, w, h); juce::AttributedString a; a.append(t, font(13), ink::text); juce::TextLayout l; l.createLayout(a, float(w - 16)); l.draw(g, Rectangle<float>(9, 6, float(w - 16), float(h - 8))); }
}
