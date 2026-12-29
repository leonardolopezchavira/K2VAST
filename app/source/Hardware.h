#pragma once
// The keyboard, the wheels and the sliders of the instrument.
#include "Look.h"
#include "Processor.h"

class Keyboard : public juce::Component, private juce::MidiKeyboardState::Listener, private juce::Timer {
public:
    explicit Keyboard(K2VastProcessor&); ~Keyboard() override;
    /** the light above the keys shows these notes */
    void setRange(int lo, int hi) { if (lo != lo_ || hi != hi_) { lo_ = lo; hi_ = hi; repaint(); } }
    /** notes from the keys of the computer; false if it is not one of them */
    bool computerKeys(); void allOff();
    void paint(juce::Graphics&) override; void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override;
    static constexpr int First = 36, Last = 96; // C2 to C7
private:
    juce::Rectangle<float> keyArea(int note) const; int noteAt(juce::Point<float>, float& velocity) const; void timerCallback() override;
    void handleNoteOn(juce::MidiKeyboardState*, int, int, float) override { changed_ = true; } void handleNoteOff(juce::MidiKeyboardState*, int, int, float) override { changed_ = true; }
    void drawWhite(juce::Graphics&, juce::Rectangle<float>, bool down, const juce::String&) const; void drawBlack(juce::Graphics&, juce::Rectangle<float>, bool down) const;
    K2VastProcessor& p_; int mouse_ = -1, lo_ = 0, hi_ = 127, octave_ = 4; std::map<int, int> computer_; std::atomic<bool> changed_{ false };
};
/** the pitch and modulation wheels, with ribs that turn */
class Wheel : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    Wheel(K2VastProcessor&, K2VastProcessor::Control, const juce::String&); void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void timerCallback() override; void put(float); bool pitch() const { return control_ == K2VastProcessor::PitchWheel; }
    K2VastProcessor& p_; K2VastProcessor::Control control_; float drawn_ = -1, from_ = 0; bool held_ = false;
};
/** a slider of the front panel. control -1: the volume */
class PanelSlider : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    PanelSlider(K2VastProcessor&, int control, const juce::String&); void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void timerCallback() override; juce::RangedAudioParameter& parameter() const; float value() const;
    K2VastProcessor& p_; int control_; float drawn_ = -1, from_ = 0;
};
