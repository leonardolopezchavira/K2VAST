#pragma once
// The main window: a bar with the library at the top, and below it the editor of what is open. It has one layout, which
// is drawn larger or smaller with the window.
#include "Controls.h"
#include "Library.h"
#include "Look.h"
#include "Screen.h"

/** a question or a message in the window */
class Dialog : public juce::Component {
public:
    struct Button { juce::String name; std::function<void(const juce::String& typed)> run; }; Dialog(const juce::String& title, const juce::String& message, std::vector<Button>, std::function<void()> close, std::optional<juce::String> text = {}); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override; void mouseDown(const juce::MouseEvent&) override {} void visibilityChanged() override; void focus();
private: juce::String title_, message_; std::vector<std::unique_ptr<look::ScreenButton>> buttons_; std::unique_ptr<look::ScreenEditor> edit_; std::function<void()> close_; std::vector<Button> run_;
    juce::Rectangle<int> box() const; juce::TextLayout layout(int) const; void go(size_t);
};
/** a page over the screen, with a title and a Close button */
class Sheet : public juce::Component { public: Sheet(const juce::String& t, std::function<void()> close); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress& k) override { if (k != juce::KeyPress::escapeKey) return false; close_.onClick(); return true; } virtual void refresh() {} virtual void lay(juce::Rectangle<int>) = 0; protected: juce::String title_; look::ScreenButton close_{ "Close" }; };

/** a word in the bar at the top */
class BarTab : public juce::Button { public: explicit BarTab(const juce::String& t) : Button(t) { setButtonText(t); setMouseCursor(juce::MouseCursor::PointingHandCursor); } int bestWidth() const { return juce::roundToInt(look::widthOf(getButtonText(), look::font(13.5f, look::Bold))) + 22; } void paintButton(juce::Graphics&, bool, bool) override; };
/** the name of the open sound. A click opens the library */
class NameBox : public juce::Button { public: explicit NameBox(K2VastProcessor& p) : Button("Library"), p_(p) { setTitle("Open the library"); setMouseCursor(juce::MouseCursor::PointingHandCursor); } void paintButton(juce::Graphics&, bool, bool) override; private: K2VastProcessor& p_; };

class Window : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    static constexpr int Width = 1440, Height = 900, Bar = 50;
    explicit Window(K2VastProcessor&); ~Window() override; void paint(juce::Graphics& g) override { g.fillAll(look::ink::back); } void resized() override; bool keyPressed(const juce::KeyPress&) override; bool keyStateChanged(bool) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; } void filesDropped(const juce::StringArray&, int, int) override;
    void open(const kv::library::Ref&); void run(const juce::String& action); void importFiles(const juce::Array<juce::File>&); ui::Screen& screen() { return screen_; } LibraryPanel& list() { return library_; } void showSheet(const juce::String&); void showLibrary(bool); void appearance(bool light);
private:
    struct Content : juce::Component { Window& w; explicit Content(Window& x) : w(x) {} void paint(juce::Graphics& g) override { w.paintContent(g); } void mouseDown(const juce::MouseEvent&) override { w.screen_.grabKeyboardFocus(); } };
    /** behind the library: a click there closes it */
    struct Shade : juce::Component { Window& w; explicit Shade(Window& x) : w(x) {} void paint(juce::Graphics& g) override { g.fillAll(look::ink::veil); } void mouseDown(const juce::MouseEvent&) override { w.showLibrary(false); } };
    struct Toast : juce::Component { juce::String text; Toast() { setInterceptsMouseClicks(false, false); } void paint(juce::Graphics&) override; };
    void paintContent(juce::Graphics&); void layout(); void update(int what); void say(const juce::String&); void status(); void ask(const juce::String& title, const juce::String& message, std::vector<Dialog::Button>, std::optional<juce::String> text = {}); void closeDialog(); void closeSheet(); void timerCallback() override; void parentHierarchyChanged() override;
    void whenSafe(std::function<void()>); bool save(); void setScale(float); void menu(); void chooseFiles(const juce::String& title, const juce::String& types, int flags, std::function<void(const juce::FileChooser&)>); void chooseBank(std::function<void(const std::string&)>); void exportRefs(const std::vector<kv::library::Ref>&); void guarded(std::function<void()>); void showType(int type);
    K2VastProcessor& p_; look::Theme look_; Content content_{ *this }; bool greeted_ = false; juce::TooltipWindow tips_{ &content_, 700 };
    look::IconButton menu_{ "Menu", "M2 5H22M2 12H22M2 19H22", 1.9f }, undo_{ "Undo", "M9 5L4 10L9 15M4 10H15A5 5 0 0 1 15 20H11" }, redo_{ "Redo", "M15 5L20 10L15 15M20 10H9A5 5 0 0 0 9 20H13" }, heart_{ "Favorite", "M12 19C3 13 4 6 8 6C10.5 6 12 8 12 9C12 8 13.5 6 16 6C20 6 21 13 12 19Z", 1.5f }, prev_{ "Previous sound", "M7 15L12 8L17 15Z" }, next_{ "Next sound", "M7 9L12 16L17 9Z" }, gear_{ "Settings", "M12 8.4A3.6 3.6 0 1 0 12.01 8.4M12 3V5.4M12 18.6V21M3 12H5.4M18.6 12H21M5.6 5.6L7.3 7.3M16.7 16.7L18.4 18.4M5.6 18.4L7.3 16.7M16.7 7.3L18.4 5.6M12 5.4A6.6 6.6 0 1 0 12.01 5.4" };
    NameBox name_; look::ScreenButton save_{ "Save" }, compare_{ "Compare" }, back_{ "Back" }; std::vector<std::unique_ptr<BarTab>> kinds_; std::map<int, kv::library::Ref> last_; kv::library::Ref shownRef_; Volume volume_; ComputerKeys keys_;
    ui::Screen screen_; Shade shade_{ *this }; LibraryPanel library_; Toast toast_; juce::String message_; juce::uint32 messageTime_ = 0;
    std::unique_ptr<Dialog> dialog_; std::unique_ptr<Sheet> sheet_; std::unique_ptr<juce::FileChooser> chooser_;
};
std::unique_ptr<Sheet> tuningSheet(K2VastProcessor&, ui::Screen&, std::function<void()> close); std::unique_ptr<Sheet> settingsSheet(K2VastProcessor&, std::function<void()> close, std::function<void(const juce::String&)> action); std::unique_ptr<Sheet> copySheet(K2VastProcessor&, std::function<void()> close, std::function<void(const juce::String&)> say); std::unique_ptr<Sheet> originalSheet(K2VastProcessor&, std::function<void()> close);
std::unique_ptr<Sheet> masterSheet(K2VastProcessor&, ui::Screen&, std::function<void()> close, std::function<void(const juce::String&)> action);
