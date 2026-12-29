#pragma once
// Colors, fonts and the small controls. Two families: "hardware" parts look like a K2000VX with an indigo case, and the
// "screen" parts look like the display of a K2000. All colors are here, so they are easy to change.
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <optional>
#include <vector>

namespace look {
using juce::Colour; using juce::String; using juce::Graphics; using juce::Rectangle;
struct Scheme { const char* name; Colour bg, line, text, mut, on, onText, head, headText, c1, c2, track, grid, wire, selected, selectedText; };
const std::vector<Scheme>& schemes();
/** the colors of the screen now */
const Scheme& screen(); void setScreen(int); int screenIndex();

namespace hw { // measured from a photo of an indigo K2VX
const Colour caseTop{ 0xff33347a }, caseUpper{ 0xff24256a }, caseLower{ 0xff1e1f58 }, caseBottom{ 0xff181946 }, panelTop{ 0xff252d56 }, panelMid{ 0xff1d2345 }, panelBottom{ 0xff1a1f3f },
    teal{ 0xff2f9a90 }, accent{ 0xff56c4bb }, label{ 0xffeef0f8 }, bg{ 0xff12152c }, row{ 0xff191c35 }, rowOn{ 0xff41459c }, well{ 0xff0d1022 }, line{ 0xff3a4270 }, text{ 0xffeceef8 }, mut{ 0xffaeb5d3 }, led{ 0xffff2f55 }, ledOff{ 0xff4a1420 };
}
juce::Font dots(float h); juce::Font label(float h, bool bold = false); juce::Font sans(float h, bool bold = false);
/** text for the display: all on one line, cut with ... */
void text(Graphics&, const String&, Rectangle<float>, float h, Colour, juce::Justification = juce::Justification::centredLeft);
void panel(Graphics&, Rectangle<float>, bool line = true); // the front panel, with its teal line
void chassis(Graphics&, Rectangle<float>);

/** a black button of the instrument, with a red light if it is one of several */
class HardButton : public juce::Button { public: HardButton(const String& t, bool light = false) : Button(t), light_(light) { setButtonText(t); setTooltip({}); } juce::Path icon; int bestWidth() const; void paintButton(Graphics&, bool, bool) override; private: bool light_; };
/** a button on the screen */
class ScreenButton : public juce::Button { public: explicit ScreenButton(const String& t = {}) : Button(t) { setButtonText(t); setMouseCursor(juce::MouseCursor::PointingHandCursor); } int icon = 0; float height = 12; bool plain = false; /* icon: -1 and 1 are arrows */ juce::Justification place = juce::Justification::centred; int bestWidth() const; void paintButton(Graphics&, bool, bool) override; };
/** a button of the library list, in the case's colors */
class SoftButton : public juce::Button { public: explicit SoftButton(const String& t) : Button(t) { setButtonText(t); } void paintButton(Graphics&, bool, bool) override; };

struct Option { int value = 0; String name, group; bool diagram = false; };
/** one value of a sound, and how to show and change it */
struct Cell {
    String id, label, brief; std::function<int()> get; std::function<std::pair<int, int>()> limits; std::function<String(int)> text; std::function<std::optional<int>(const String&)> parse;
    std::function<void(int)> set; std::function<std::vector<Option>()> options; int start = 0; bool toggle = false; String hint; bool wide = false;
    bool number() const { return !options && !toggle; }
};
class CellView : public juce::Component, public juce::SettableTooltipClient {
public:
    enum Style { Knob, Row };
    CellView(Cell c, Style s); std::function<void(const Cell&)> choose; // opens the list of options
    void paint(Graphics&) override; void resized() override; void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override; void focusGained(FocusChangeType) override { repaint(); } void focusLost(FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    const Cell& cell() const { return cell_; }
    void step(int by); void type();
private:
    Rectangle<int> valueArea() const; void put(int v);
    Cell cell_; Style style_; std::unique_ptr<juce::TextEditor> edit_; double from_ = 0, pos_ = 0; juce::Point<int> last_; bool dragging_ = false;
};
/** a text box on the screen */
class ScreenEditor : public juce::TextEditor { public: ScreenEditor(); void colours(); };

class Theme : public juce::LookAndFeel_V4 { public: Theme();
    juce::Font getPopupMenuFont() override { return sans(15); } juce::Font getTextButtonFont(juce::TextButton&, int) override { return sans(14); }
    void drawScrollbar(Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override; int getDefaultScrollbarWidth() override { return 9; }
    void drawTooltip(Graphics&, const String&, int, int) override; Rectangle<int> getTooltipBounds(const String&, juce::Point<int>, Rectangle<int>) override; };
}
