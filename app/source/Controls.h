#pragma once
// The keys of the computer as a keyboard, and the volume in the bar at the top.
#include "Look.h"
#include "Processor.h"

class ComputerKeys {
public:
    explicit ComputerKeys(K2VastProcessor& p) : p_(p) {} ~ComputerKeys() { allOff(); }
    /** starts and stops the notes of the keys A to ; and changes the octave with Z and X. true: one of them is down */
    bool update(); void allOff(); bool playing() const { return !on_.empty(); }
private:
    K2VastProcessor& p_; std::map<int, int> on_; int octave_ = 4; bool z_ = false, x_ = false;
};
class Volume : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    explicit Volume(K2VastProcessor&); void paint(juce::Graphics&) override; void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void timerCallback() override; K2VastProcessor& p_; float drawn_ = -1, from_ = 0; std::array<float, 2> level_{};
};
