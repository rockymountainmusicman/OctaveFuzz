#include "PluginEditor.h"

namespace
{
    const juce::Colour bg     { 0xff17120f };
    const juce::Colour accent { 0xffe0702a };
}

OctaveFuzzEditor::OctaveFuzzEditor (OctaveFuzzProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    auto& s = processor.apvts;

    addAndMakeVisible (active);
    aActive = std::make_unique<BA> (s, "active", active);

    setupKnob (drive,  driveL,  "DRIVE");
    setupKnob (volume, volumeL, "VOLUME");
    setupKnob (blend,  blendL,  "DRY BLEND");
    setupTrim (inTrim,  inTrimL,  "INPUT TRIM");
    setupTrim (outTrim, outTrimL, "OUTPUT TRIM");

    aDrive  = std::make_unique<SA> (s, "drive",   drive);
    aVolume = std::make_unique<SA> (s, "volume",  volume);
    aBlend  = std::make_unique<SA> (s, "blend",   blend);
    aIn     = std::make_unique<SA> (s, "intrim",  inTrim);
    aOut    = std::make_unique<SA> (s, "outtrim", outTrim);

    setSize (480, 340);
}

void OctaveFuzzEditor::setupKnob (juce::Slider& sl, juce::Label& lb, const juce::String& name)
{
    sl.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    sl.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 18);
    sl.setColour (juce::Slider::rotarySliderFillColourId, accent);
    sl.setNumDecimalPlacesToDisplay (1);
    sl.textFromValueFunction = [] (double v) { return juce::String (v * 10.0, 1); };
    sl.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue() / 10.0; };
    addAndMakeVisible (sl);

    lb.setText (name, juce::dontSendNotification);
    lb.setJustificationType (juce::Justification::centred);
    lb.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible (lb);
}

void OctaveFuzzEditor::setupTrim (juce::Slider& sl, juce::Label& lb, const juce::String& name)
{
    sl.setSliderStyle (juce::Slider::LinearHorizontal);
    sl.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 18);
    sl.setTextValueSuffix (" dB");
    sl.setColour (juce::Slider::trackColourId, accent);
    addAndMakeVisible (sl);

    lb.setText (name, juce::dontSendNotification);
    lb.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible (lb);
}

void OctaveFuzzEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (accent);
    g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    g.drawText ("OCTAVE FUZZ", getLocalBounds().removeFromTop (50), juce::Justification::centred);
}

void OctaveFuzzEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromTop (36);

    active.setBounds (area.removeFromTop (26).removeFromLeft (80));

    auto row = area.removeFromTop (150);
    const int w = row.getWidth() / 3;
    juce::Slider* sl[] { &drive, &volume, &blend };
    juce::Label*  lb[] { &driveL, &volumeL, &blendL };
    for (int k = 0; k < 3; ++k)
    {
        auto cell = row.removeFromLeft (w);
        lb[k]->setBounds (cell.removeFromTop (18));
        sl[k]->setBounds (cell);
    }

    area.removeFromTop (10);
    auto r1 = area.removeFromTop (28);
    inTrimL.setBounds (r1.removeFromLeft (100));
    inTrim.setBounds (r1);
    auto r2 = area.removeFromTop (28);
    outTrimL.setBounds (r2.removeFromLeft (100));
    outTrim.setBounds (r2);
}
