#pragma once

#include "PluginProcessor.h"
#include "PrintLook.h"

// Octave Fuzz's own knobs and colours: a loudspeaker horn seen from the front, on salmon paper.
class HornLook final : public print::Look
{
public:
    HornLook();
    void drawKnob (juce::Graphics&, print::P centre, float radius, float angle) override;
};

class OctaveFuzzEditor : public juce::AudioProcessorEditor
{
public:
    explicit OctaveFuzzEditor (OctaveFuzzProcessor&);
    ~OctaveFuzzEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void setupKnob (juce::Slider&, juce::Label&, const juce::String& name, const juce::String& tip, const juce::String& suffix = {});
    void setupButton (juce::TextButton&, const juce::String& tip);
    void showVoice (int voice);
    void layout();

    HornLook look;             // must stay the first member
    OctaveFuzzProcessor& processor;
    juce::Image panel;         // art/panel.jpg, drawn at twice the base size

    juce::Component content;   // all controls live here and are scaled to the window size
    static constexpr int baseW = 860, baseH = 600;

    juce::ToggleButton active { "On" };
    juce::TextButton voiceButton[octave::numVoices], octaveOn { "Octave" }, scoop { "Scoop mids" };
    juce::Label voiceNote;
    juce::Slider drive, octaveAmount, tone, blend, volume, inTrim, outTrim;
    juce::Label driveL, octaveAmountL, toneL, blendL, volumeL, inTrimL, outTrimL;
    juce::ComboBox presetBox;
    juce::TooltipWindow tips { this };
    std::unique_ptr<juce::ParameterAttachment> aVoice;
    std::unique_ptr<BA> aActive, aOctaveOn, aScoop;
    std::unique_ptr<SA> aDrive, aOctave, aTone, aBlend, aVolume, aIn, aOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OctaveFuzzEditor)
};
