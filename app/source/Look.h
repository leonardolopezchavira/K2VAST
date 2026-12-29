#pragma once
// Colors, fonts and the small controls. All colors are here, so they are easy to change.
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <optional>
#include <vector>

namespace look {
using juce::Colour; using juce::String; using juce::Graphics; using juce::Rectangle; using juce::Point; using juce::Path; using juce::Justification;
namespace ink {
const Colour back{ 0xff0f1012 }, bar{ 0xff212328 }, panel{ 0xff26282d }, panel2{ 0xff1d1f23 }, well{ 0xff17181c }, box{ 0xff121316 }, tile{ 0xff1f2126 }, line{ 0xff3a3d45 }, track{ 0xff4a4d56 }, button{ 0xff2d3037 }, text{ 0xffe9eaee }, mut{ 0xff9da1ab }, dim{ 0xff6b6f7a }, dark{ 0xff101113 }, chosen{ 0xff1f4d4b },
    teal{ 0xff3fd0c4 }, pink{ 0xfff05fb5 }, orange{ 0xfff58a4b }, yellow{ 0xfff0c44c }, green{ 0xff62cf7a }, purple{ 0xffa58bff }; // the last five are the families of modulation sources
}
/** the names that the pages use */
struct Scheme { Colour bg, line, text, mut, on, onText, head, headText, c1, c2, track, grid; };
const Scheme& screen();

enum Weight { Regular, Medium, Bold };
juce::Font font(float size, Weight = Regular);
float widthOf(const String&, const juce::Font&);
void text(Graphics&, const String&, Rectangle<float>, float size, Colour, Justification = Justification::centredLeft, Weight = Regular);
void panel(Graphics&, Rectangle<float>, Colour = ink::panel, float corner = 5);
/** a picture of a curve, with a soft color below it */
void curve(Graphics&, const Path&, float bottom, Colour, float width = 2);
/** v and zero go from 0 to 1: the ring starts at zero */
void knob(Graphics&, Point<float> centre, float radius, float v, float zero, Colour, bool big, bool enabled = true);
Point<float> onKnob(Point<float> centre, float radius, float v);

/** a button of a page */
class ScreenButton : public juce::Button { public: explicit ScreenButton(const String& t = {}) : Button(t) { setButtonText(t); setMouseCursor(juce::MouseCursor::PointingHandCursor); } int icon = 0; float height = 14; bool plain = false, strong = false; /* icon: -1 and 1 are arrows */ Justification place = Justification::centred; int bestWidth() const; void paintButton(Graphics&, bool, bool) override; };
/** a picture that is a button */
class IconButton : public juce::Button { public: IconButton(const String& title, const char* svg, float width = 1.7f) : Button(title), path_(juce::Drawable::parseSVGPath(svg)), width_(width) { setTitle(title); setMouseCursor(juce::MouseCursor::PointingHandCursor); } bool filled = false; void paintButton(Graphics&, bool, bool) override; private: Path path_; float width_; };

struct Option { int value = 0; String name, group; bool diagram = false; };
/** one value of a sound, and how to show and change it */
struct Cell {
    String id, label, brief; std::function<int()> get; std::function<std::pair<int, int>()> limits; std::function<String(int)> text; std::function<std::optional<int>(const String&)> parse;
    std::function<void(int)> set; std::function<std::vector<Option>()> options; int start = 0; bool toggle = false; String hint; bool wide = false; std::function<Colour()> colour;
    bool number() const { return !options && !toggle; }
};
class CellView : public juce::Component, public juce::SettableTooltipClient {
public:
    /** Big and Knob: a knob with its name and value below. Row: name, value and the buttons - and +. Mini: name and value in a narrow row. Chip: the value in a small box, with the name above it if there is room */
    enum Style { Knob, Row, Big, Small, Mini, Chip };
    CellView(Cell c, Style s); std::function<void(const Cell&)> choose; // opens the list of options
    /** paints again if the value looks different */
    void refresh();
    void paint(Graphics&) override; void resized() override; void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override; void mouseEnter(const juce::MouseEvent&) override { over_ = true; repaint(); } void mouseExit(const juce::MouseEvent&) override { over_ = false; repaint(); }
    bool keyPressed(const juce::KeyPress&) override; void focusGained(FocusChangeType) override { repaint(); } void focusLost(FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    const Cell& cell() const { return cell_; }
    void step(int by); void type();
private:
    bool round() const { return style_ == Knob || style_ == Big || style_ == Small; } bool all() const { return round() || style_ == Mini || style_ == Chip; } float radius() const { return style_ == Big ? 19.f : style_ == Small ? 11.f : 15.f; }
    Rectangle<int> valueArea() const; void put(int v); String look() const;
    Cell cell_; Style style_; std::unique_ptr<juce::TextEditor> edit_; double from_ = 0, pos_ = 0; Point<int> last_; bool dragging_ = false, over_ = false; mutable String shown_;
};
/** a text box */
class ScreenEditor : public juce::TextEditor { public: ScreenEditor(); void colours(); };

class Theme : public juce::LookAndFeel_V4 { public: Theme();
    juce::Font getPopupMenuFont() override { return font(14.5f); } juce::Font getTextButtonFont(juce::TextButton&, int) override { return font(14); } void drawPopupMenuBackground(Graphics& g, int w, int h) override { g.fillAll(ink::bar); g.setColour(ink::track); g.drawRect(0, 0, w, h); }
    void drawScrollbar(Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override; int getDefaultScrollbarWidth() override { return 9; } void drawTextEditorOutline(Graphics&, int, int, juce::TextEditor&) override; void fillTextEditorBackground(Graphics&, int, int, juce::TextEditor&) override;
    void drawTooltip(Graphics&, const String&, int, int) override; Rectangle<int> getTooltipBounds(const String&, Point<int>, Rectangle<int>) override; };
}
