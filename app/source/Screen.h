#pragma once
// The screen in the middle of the window: pages for programs, keymaps, setups and samples.
#include "core/sample_dsp.h"
#include "Look.h"
#include "Processor.h"
#include "core/program.h"
#include "core/setup_edit.h"

namespace ui {
using namespace juce; using look::Cell; using look::CellView; using look::Option; using look::ScreenButton;
class Screen;

/** cells for the fields of the open object. A change goes to the session with one step of undo. */
struct Cells {
    explicit Cells(K2VastProcessor& x) : p(x) {} K2VastProcessor& p;
    Cell program(int layer, const kv::prog::Field&, const String& label = {}) const;
    Cell setup(int zone, const kv::setup::Field&) const;
    /** choices for a keymap, a program or a sample: built in, in this bank, and in the library */
    std::vector<Option> objects(int type) const; void useObject(int type, int value, const std::function<void(int)>& then) const; String objectName(int type, int id) const;
    std::vector<Option> effects() const; String effectName(int stored) const;
private:
    mutable std::shared_ptr<std::vector<kv::library::Ref>> far_ = std::make_shared<std::vector<kv::library::Ref>>(); // options from other banks: 100000 and up
public: kv::library::Ref far(int option) const { size_t i = size_t(option - 100000); return i < far_->size() ? (*far_)[i] : kv::library::Ref{}; }
};
String brief(const String& label);

/** boxes with a title and one value in each row, in as many columns as there is room for */
class Cards : public Component {
public:
    struct Card { String title; std::vector<Cell> cells; };
    Cards(Screen&, std::vector<Card>, int minWidth = 310); int heightFor(int width); void resized() override { heightFor(getWidth()); } void paint(Graphics&) override;
private:
    struct Box { String title; std::vector<std::unique_ptr<CellView>> cells; Rectangle<int> area; }; std::vector<Box> boxes_; int minWidth_;
};
/** knobs, eight in a row */
class Knobs : public Component {
public:
    Knobs(Screen&, std::vector<Cell>, int columns = 8); int heightFor(int width) const { ignoreUnused(width); return (int(cells_.size() + size_t(columns_) - 1) / columns_) * 86 - 8; } void resized() override;
private:
    std::vector<std::unique_ptr<CellView>> cells_; int columns_;
};
/** a row of buttons */
class Buttons : public Component {
public:
    struct Item { String name; std::function<void()> run; bool on = false, enabled = true; String hint; }; explicit Buttons(std::vector<Item>, const String& note = {}); void resized() override; void paint(Graphics&) override; int height() const { return 30; }
private:
    std::vector<std::unique_ptr<ScreenButton>> buttons_; String note_;
};
/** a list to choose from, in columns, with a search box */
class Picker : public Component {
public:
    Picker(const String& title, std::vector<Option>, int now, std::function<void(int)> pick, std::function<void()> close); void paint(Graphics&) override; void resized() override; bool keyPressed(const KeyPress&) override; void ready();
private:
    struct List : Component { Picker& o; explicit List(Picker& x) : o(x) {} void paint(Graphics&) override; void mouseUp(const MouseEvent&) override; void mouseMove(const MouseEvent&) override; void mouseExit(const MouseEvent&) override { o.over_ = -1; repaint(); } };
    Rectangle<int> box() const; void filter(); void layout(); int at(Point<int>) const; void choose(int index); void mouseDown(const MouseEvent& e) override { if (!box().contains(e.getPosition())) close_(); }
    String title_; std::vector<Option> all_; int now_, over_ = -1, used_ = 0, tall_ = 660; std::function<void(int)> pick_; std::function<void()> close_;
    struct Row { int option; String head; Rectangle<int> area; }; std::vector<Row> rows_; List list_{ *this }; Viewport view_; look::ScreenEditor search_; ScreenButton cancel_{ "Cancel" };
};

/** one page. It is made again when the structure of the object changes; a changed value only paints what looks different. */
class Page : public Component { public: explicit Page(Screen& s) : screen(s) {} virtual int heightFor(int width) = 0; virtual void update(); /** parts one below the other */ void stack(std::unique_ptr<Component>, std::function<int(int)> height, int gap = 10); protected: Screen& screen; struct Part { std::unique_ptr<Component> c; std::function<int(int)> h; int gap; }; std::vector<Part> parts; };
class Stack : public Page { public: using Page::Page; int heightFor(int w) override; void resized() override; };

/** the editor of a program: everything on one page, which fills the window below the bar */ std::unique_ptr<Page> programPage(Screen&); std::unique_ptr<Page> keymapPage(Screen&); std::unique_ptr<Page> setupPage(Screen&); std::unique_ptr<Page> samplePage(Screen&); std::unique_ptr<Page> effectPage(Screen&); std::unique_ptr<Page> processPage(Screen&); std::unique_ptr<Page> quickPage(Screen&); /** the buttons to edit the effect of a program or setup, or a copy of a built-in one */ std::vector<Buttons::Item> effectButtons(Screen&, int stored, std::function<void(int)> use); std::unique_ptr<Page> actionsPage(Screen&); std::unique_ptr<Page> notesPage(Screen&);
/** the wiring of an algorithm, small, for the list */
void drawAlgorithm(Graphics&, Rectangle<float>, int number, Colour);

class Screen : public Component {
public:
    Screen(K2VastProcessor&); void paint(Graphics&) override; void resized() override; bool keyPressed(const KeyPress&) override;
    /** something changed: shows the new values, or makes the page again */
    void refresh(bool force = false);
    void choose(const Cell&); void choose(const String& title, std::vector<Option>, int now, std::function<void(int)>); void closePicker(); Component* chooser() const; /* the open list of options, if any */
    void openTab(const String&); void later(std::function<void()> f) { MessageManager::callAsync([safe = SafePointer<Screen>(this), f] { if (safe) f(); }); }
    void say(const String& t) { if (message) message(t); } std::function<void(const String&)> message; std::function<void(const String&)> action;
    K2VastProcessor& p; Cells cells; kv::library::Session& session() { return p.session(); } kv::ObjectPtr object() { return p.session().focus(); }
    // what the pages remember while they are made again
    String tab = "Editor"; int layer = 0, section = 0, zone = 0, velocity = 0, key = 48, sound = 0; int lastHash = 0; bool showsProgram() const { return whole_; }
    /** the sample function: its range (frames), its values, and the second sound */
    struct Process { int function = 0, from = 0, to = -1, hash = 0, sound = -1; std::map<int, std::map<std::string, int>> values; kv::library::Ref second; bool clip = false; std::shared_ptr<kv::sample::Second> source; std::string name; std::shared_ptr<const kv::Sample> copied; } process;
private:
    String signature(); void buildTabs(); void layoutPage();
    struct Hold : Viewport { Hold() { setScrollBarsShown(true, false); getVerticalScrollBar().getProperties().set("screen", true); } } view_;
    void placePicker(); std::unique_ptr<Page> page_; std::unique_ptr<Picker> picker_; std::vector<std::unique_ptr<ScreenButton>> tabs_; String made_; std::map<int, String> lastTab_; /* the page that each type of object had last */ bool pending_ = false;
    bool whole_ = false; // the page has its own frame
};
}
