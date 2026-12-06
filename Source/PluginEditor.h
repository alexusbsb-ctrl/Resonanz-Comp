#pragma once
#include "PluginProcessor.h"

class LiquidLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
};

class ResonanzCompEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ResonanzCompEditor (ResonanzCompProcessor&);
    ~ResonanzCompEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    ResonanzCompProcessor& proc;
    LiquidLookAndFeel lnf;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    std::array<Knob, 10> knobs;
    juce::ComboBox safety, presetBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> safetyAtt;
    float gr = 0, out = 0, clip = 0, phase = 0;
};
