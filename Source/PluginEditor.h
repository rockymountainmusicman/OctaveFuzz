#pragma once

#include "PluginProcessor.h"

class OctaveFuzzEditor : public juce::AudioProcessorEditor
{
public:
    explicit OctaveFuzzEditor (OctaveFuzzProcessor&);
    ~OctaveFuzzEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void setupKnob (juce::Slider&, juce::Label&, const juce::String& name);
    void setupTrim (juce::Slider&, juce::Label&, const juce::String& name);

    OctaveFuzzProcessor& processor;

    juce::ToggleButton active { "On" };
    juce::Slider drive, volume, blend, inTrim, outTrim;
    juce::Label driveL, volumeL, blendL, inTrimL, outTrimL;
    std::unique_ptr<BA> aActive;
    std::unique_ptr<SA> aDrive, aVolume, aBlend, aIn, aOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OctaveFuzzEditor)
};
