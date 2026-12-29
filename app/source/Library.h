#pragma once
// The library: a panel that opens from the name at the top of the window.
#include "Look.h"
#include "Processor.h"

class LibraryPanel : public juce::Component, private juce::ListBoxModel {
public:
    LibraryPanel(K2VastProcessor&); void clearSearch() { search_.setText({}, true); } void setType(int); int type() const { return type_; } void refresh(bool keepPlace = true);
    std::function<void(const kv::library::Ref&)> open; std::function<void(const juce::String&)> run; std::function<void(const kv::library::Ref&, const juce::String&)> action; std::function<void()> close;
    void select(const kv::library::Ref&); void step(int by); void ready();
    void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override; void mouseDown(const juce::MouseEvent&) override {}
private:
    int getNumRows() override { return int(found_.size()); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int, const juce::MouseEvent&) override; void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override { close(); } void returnKeyPressed(int) override; juce::String getTooltipForRow(int) override; juce::String getNameForRow(int r) override { return juce::isPositiveAndBelow(r, getNumRows()) ? juce::String::fromUTF8(found_[size_t(r)].entry.name.c_str()) : juce::String(); }
    struct Side : juce::ListBoxModel { LibraryPanel& o; explicit Side(LibraryPanel& x) : o(x) {} struct Row { int kind; juce::String text; std::string value; }; std::vector<Row> rows; /* kind: 0 a title, 1 everything, 2 favorites, 3 a bank, 4 a tag */
        int getNumRows() override { return int(rows.size()); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; void listBoxItemClicked(int, const juce::MouseEvent&) override; bool on(const Row&) const; juce::String getTooltipForRow(int r) override { return juce::isPositiveAndBelow(r, getNumRows()) ? juce::String::fromUTF8(rows[size_t(r)].value.c_str()) : juce::String(); } } side_{ *this };
    void side(); void bankMenu(const std::string&, juce::Point<int>); juce::Rectangle<int> details() const { return getLocalBounds().withTrimmedLeft(728).withTrimmedTop(64).withTrimmedRight(20).withTrimmedBottom(56); }
    K2VastProcessor& p_; int type_ = kv::Program_; std::vector<kv::library::Found> found_; std::set<kv::library::Ref> favorites_; kv::library::Ref now_; kv::library::Query query_; look::ScreenEditor search_; juce::ListBox list_, sideList_; std::vector<std::unique_ptr<look::ScreenButton>> types_; look::ScreenButton import_{ "Import Files" }, new_{ "New Program" }, copy_{ "Copy to Bank..." }, export_{ "Export for K2000..." }, notes_{ "Notes and Tags" }, remove_{ "Delete From Library..." }, sort_{ "Name" }, repeats_{ "Repeats" };
};
