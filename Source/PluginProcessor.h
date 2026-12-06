#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "OptoCellModel.h"

class ResonanzCompProcessor : public juce::AudioProcessor
{
public:
    ResonanzCompProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Resonanz Comp"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> grMeter { 0.0f }, outMeter { 0.0f }, clipMeter { 0.0f };

    std::function<void()> onProgramChanged;

private:
    int currentProgram = 0;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    OptoCellModel cell;
    TubeTransformerStage stage[2];
    juce::SmoothedValue<float> makeup, mix, outGain;
    float hpState[2] {}, hpCoef = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanzCompProcessor)
};
