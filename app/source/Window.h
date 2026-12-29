#pragma once
// The main window: the bar at the top, the library, the screen, and the keyboard with its wheels.
#include "Hardware.h"
#include "Look.h"
#include "Screen.h"

class LibraryView : public juce::Component, private juce::ListBoxModel {
public:
    LibraryView(K2VastProcessor&); void setType(int); int type() const { return type_; } void refresh(bool keepPlace = true); void paint(juce::Graphics&) override; void resized() override;
    std::function<void(const kv::library::Ref&)> open; std::function<void()> make; std::function<void(const kv::library::Ref&, const juce::String&)> action; void select(const kv::library::Ref&); void step(int by); void focusSearch() { search_.grabKeyboardFocus(); }
private:
    int getNumRows() override { return int(found_.size()); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int, const juce::MouseEvent&) override; void returnKeyPressed(int) override; void filters(); juce::String getTooltipForRow(int) override; juce::String getNameForRow(int r) override { return juce::isPositiveAndBelow(r, getNumRows()) ? juce::String::fromUTF8(found_[size_t(r)].entry.name.c_str()) : juce::String(); }
    K2VastProcessor& p_; int type_ = kv::Program_; std::vector<kv::library::Found> found_; std::set<kv::library::Ref> favorites_; kv::library::Ref now_; kv::library::Query query_; juce::TextEditor search_; juce::ListBox list_; look::SoftButton new_{ "New Program" }, filter_{ "Filters" };
};
/** a question or a message in the window */
class Dialog : public juce::Component {
public:
    struct Button { juce::String name; std::function<void(const juce::String& typed)> run; }; Dialog(const juce::String& title, const juce::String& message, std::vector<Button>, std::function<void()> close, std::optional<juce::String> text = {}); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override; void mouseDown(const juce::MouseEvent&) override {} void visibilityChanged() override; void focus();
private: juce::String title_, message_; std::vector<std::unique_ptr<look::ScreenButton>> buttons_; std::unique_ptr<look::ScreenEditor> edit_; std::function<void()> close_; std::vector<Button> run_;
    juce::Rectangle<int> box() const; juce::TextLayout layout(int) const; void go(size_t);
};
/** a page over the screen, with a title and a Close button */
class Sheet : public juce::Component { public: Sheet(const juce::String& t, std::function<void()> close); void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress& k) override { if (k != juce::KeyPress::escapeKey) return false; close_.onClick(); return true; } virtual void refresh() {} virtual void lay(juce::Rectangle<int>) = 0; protected: juce::String title_; look::ScreenButton close_{ "Close" }; };

class Window : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    explicit Window(K2VastProcessor&); ~Window() override; void paint(juce::Graphics&) override {} void resized() override; bool keyPressed(const juce::KeyPress&) override; bool keyStateChanged(bool) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; } void filesDropped(const juce::StringArray&, int, int) override;
    void open(const kv::library::Ref&); void run(const juce::String& action); void importFiles(const juce::Array<juce::File>&); ui::Screen& screen() { return screen_; } LibraryView& list() { return library_; } void showSheet(const juce::String&);
private:
    struct Content : juce::Component { Window& w; explicit Content(Window& x) : w(x) {} void paint(juce::Graphics& g) override { w.paintContent(g); } void mouseDown(const juce::MouseEvent&) override { w.screen_.grabKeyboardFocus(); } };
    void paintContent(juce::Graphics&); void layout(); void update(int what); void say(const juce::String&); void ask(const juce::String& title, const juce::String& message, std::vector<Dialog::Button>, std::optional<juce::String> text = {}); void closeDialog(); void closeSheet(); void timerCallback() override; void parentHierarchyChanged() override;
    void whenSafe(std::function<void()>); bool save(); void setScale(float); void fileMenu(); void chooseFiles(const juce::String& title, const juce::String& types, int flags, std::function<void(const juce::FileChooser&)>); void chooseBank(std::function<void(const std::string&)>); void exportRefs(const std::vector<kv::library::Ref>&); void guarded(std::function<void()>);
    K2VastProcessor& p_; look::Theme look_; Content content_{ *this }; bool greeted_ = false; float scale_ = 1; juce::TooltipWindow tips_{ &content_, 700 };
    look::HardButton side_{ "" }, prev_{ "" }, next_{ "" }, file_{ "File" }, copy_{ "Copy Between Files" }, original_{ "K2000" }, settings_{ "Settings" }, save_{ "Save" }, undo_{ "Undo" }, redo_{ "Redo" }, panic_{ "Panic" }, light_{ "" }, size_{ "" }; std::vector<std::unique_ptr<look::HardButton>> kinds_;
    LibraryView library_; ui::Screen screen_; Keyboard keys_; PanelSlider volume_, data_; Wheel pitch_, mod_; bool showSide_ = true; juce::String message_; juce::uint32 messageTime_ = 0; int lastProblems_ = 0;
    std::unique_ptr<Dialog> dialog_; std::unique_ptr<Sheet> sheet_; std::unique_ptr<juce::FileChooser> chooser_; juce::String warned_;
};
std::unique_ptr<Sheet> tuningSheet(K2VastProcessor&, ui::Screen&, std::function<void()> close); std::unique_ptr<Sheet> settingsSheet(K2VastProcessor&, std::function<void()> close, std::function<void(const juce::String&)> action); std::unique_ptr<Sheet> copySheet(K2VastProcessor&, std::function<void()> close, std::function<void(const juce::String&)> say); std::unique_ptr<Sheet> originalSheet(K2VastProcessor&, std::function<void()> close);
