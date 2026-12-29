#include "Controls.h"
using namespace juce; using namespace look;
bool ComputerKeys::update() {
    static const String row = "awsedftgyhujkolp;"; bool any = false; auto mods = ModifierKeys::getCurrentModifiers(); bool free = !mods.isCommandDown() && !mods.isCtrlDown() && !mods.isAltDown();
    for (int i = 0; i < row.length(); ++i) {
        bool down = free && KeyPress::isKeyCurrentlyDown(row[i]); auto it = on_.find(i); any = any || down;
        if (down && it == on_.end()) { int n = octave_ * 12 + 12 + i; on_[i] = n; p_.keys().noteOn(1, n, .8f); } else if (!down && it != on_.end()) { p_.keys().noteOff(1, it->second, .5f); on_.erase(it); }
    }
    bool nz = free && KeyPress::isKeyCurrentlyDown('z'), nx = free && KeyPress::isKeyCurrentlyDown('x'); if (nz && !z_) octave_ = jmax(0, octave_ - 1); if (nx && !x_) octave_ = jmin(8, octave_ + 1); z_ = nz; x_ = nx; return any || nz || nx;
}
void ComputerKeys::allOff() { for (auto& c : on_) p_.keys().noteOff(1, c.second, .5f); on_.clear(); }

Volume::Volume(K2VastProcessor& p) : p_(p) { setTitle("Volume"); startTimerHz(30); }
void Volume::timerCallback() {
    bool again = false; for (size_t i = 0; i < 2; ++i) { float now = p_.takePeak(int(i)), next = jmax(now, level_[i] * .86f); if (next < .001f) next = 0; again = again || std::abs(next - level_[i]) > .002f; level_[i] = next; }
    if (float v = p_.volume().getValue(); std::abs(v - drawn_) > .001f) { drawn_ = v; setTooltip("Volume: " + p_.volume().getCurrentValueAsText()); again = true; } if (again) repaint();
}
void Volume::mouseDown(const MouseEvent&) { from_ = p_.volume().getValue(); p_.volume().beginChangeGesture(); }
void Volume::mouseDrag(const MouseEvent& e) { p_.volume().setValueNotifyingHost(jlimit(0.f, 1.f, from_ + float(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 160 * (e.mods.isShiftDown() ? .2f : 1.f))); }
void Volume::mouseUp(const MouseEvent&) { p_.volume().endChangeGesture(); }
void Volume::mouseDoubleClick(const MouseEvent&) { p_.volume().setValueNotifyingHost(p_.volume().getDefaultValue()); }
void Volume::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w) { p_.volume().setValueNotifyingHost(jlimit(0.f, 1.f, p_.volume().getValue() + w.deltaY * .4f)); }
void Volume::paint(Graphics& g) {
    float h = float(getHeight()); knob(g, { 18, h / 2 }, 12, jmax(0.f, drawn_), 0, ink::teal, true);
    for (int i = 0; i < 2; ++i) { Rectangle<float> r(40 + 6.f * float(i), h / 2 - 16, 4, 32); g.setColour(ink::back); g.fillRect(r); float db = level_[size_t(i)] > 0 ? 20 * std::log10(level_[size_t(i)]) : -90, v = jlimit(0.f, 1.f, (db + 54) / 54); g.setColour(db > -.1f ? ink::pink : ink::teal); g.fillRect(r.withTop(r.getBottom() - v * r.getHeight())); }
}
