#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const juce::Colour ink { 0xff1f2024 }, cream { 0xffe9e2cb }, salmon { 0xffd49a80 }, brick { 0xffb5553c };

    const char* const voiceTips[] {
        "The original Octave Fuzz: all the fuzz comes before the octave. Clearest at low Drive; at high Drive the octave fades, then blooms as the note dies away.",
        "Smooth and singing: the octave is made first and clipped afterwards, so it stays strong at any Drive.",
        "Thick and buzzing: more bottom end and more of the played note under the octave. Try it with Scoop mids."
    };
    const char* const voiceNotes[] { "Clear at low Drive, wild at high", "Smooth, and the octave always holds", "Thick and buzzing, best scooped" };

    void tenScale (juce::Slider& sl)
    {
        sl.textFromValueFunction = [] (double v) { return juce::String (v * 10.0, 1); };
        sl.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue() / 10.0; };
        sl.updateText();
    }
}

// ------------------------------------------------------------------ look
HornLook::HornLook()
    : print::Look ({ ink, cream, ink, juce::Colour (0xffe07a52) },
                   juce::Typeface::createSystemTypefaceFor (BinaryData::LimelightRegular_ttf, BinaryData::LimelightRegular_ttfSize),
                   juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize))
{
    markOn = ink;
    markOff = ink.withAlpha (0.32f);
}

// the mouth of a horn loudspeaker: a dark rim, a brick red flare with ribs, and a cream driver with the pointer on it
void HornLook::drawKnob (juce::Graphics& g, print::P c, float r, float angle)
{
    auto disc = [&] (float q) { juce::Path p; p.addEllipse (c.x - q, c.y - q, q * 2.0f, q * 2.0f); return p; };

    g.setColour (ink.withAlpha (0.4f));
    g.fillPath (disc (r), juce::AffineTransform::translation (r * 0.07f, r * 0.12f));
    g.setColour (ink);
    g.fillPath (disc (r));
    const float flare = r * 0.88f, throat = r * 0.42f;
    g.setColour (brick);
    g.fillPath (disc (flare));
    g.setColour (ink);
    print::hatchRound (g, disc (flare), c, flare, std::max (2.0f, r * 0.085f));
    const int ribs = 12;
    for (int i = 0; i < ribs; ++i)
    {
        const float a = angle + juce::MathConstants<float>::twoPi * ((float) i + 0.5f) / (float) ribs;
        print::cutLine (g, print::turned (c, a, throat), print::turned (c, a, flare), std::max (1.2f, r * 0.05f));
    }
    g.fillPath (disc (throat * 1.12f));
    g.setColour (cream);
    g.fillPath (disc (throat));
    g.setColour (ink.withAlpha (0.75f));
    print::hatchRound (g, disc (throat), c, throat, std::max (2.0f, r * 0.085f));

    juce::Path pointer;
    pointer.startNewSubPath (print::turned (c, angle, r * 0.94f));
    pointer.lineTo (print::turned (c, angle + 1.35f, r * 0.11f));
    pointer.lineTo (print::turned (c, angle, -r * 0.14f));
    pointer.lineTo (print::turned (c, angle - 1.35f, r * 0.11f));
    pointer.closeSubPath();
    g.setColour (ink);
    g.strokePath (pointer, juce::PathStrokeType (std::max (2.6f, r * 0.1f), juce::PathStrokeType::mitered));
    g.setColour (cream);
    g.fillPath (pointer);
}

// ------------------------------------------------------------------ editor
OctaveFuzzEditor::OctaveFuzzEditor (OctaveFuzzProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      panel (juce::ImageCache::getFromMemory (BinaryData::panel_jpg, BinaryData::panel_jpgSize))
{
    setLookAndFeel (&look);
    setOpaque (true);
    addAndMakeVisible (content);      // first, so every control gets the look as it is made
    auto& s = processor.apvts;

    active.setTitle ("On");
    content.addAndMakeVisible (active);
    aActive = std::make_unique<BA> (s, "active", active);

    for (int v = 0; v < octave::numVoices; ++v)
    {
        voiceButton[v].setButtonText (OctaveFuzzProcessor::voiceNames()[v]);
        setupButton (voiceButton[v], voiceTips[v]);
        voiceButton[v].onClick = [this, v] { aVoice->setValueAsCompleteGesture ((float) v); };
    }
    voiceNote.setJustificationType (juce::Justification::centredLeft);
    voiceNote.setFont (look.labelFont (18.0f));
    voiceNote.setInterceptsMouseClicks (false, false);
    content.addAndMakeVisible (voiceNote);
    aVoice = std::make_unique<juce::ParameterAttachment> (*s.getParameter ("voice"), [this] (float v) { showVoice (juce::roundToInt (v)); });
    aVoice->sendInitialUpdate();

    octaveOn.setClickingTogglesState (true);
    scoop.setClickingTogglesState (true);
    setupButton (octaveOn, "Off: plain fuzz, with no octave. Your DAW can automate this, like a footswitch.");
    setupButton (scoop, "Takes 12 dB out of the middle, around 1 kHz.");
    aOctaveOn = std::make_unique<BA> (s, "octaveon", octaveOn);
    aScoop    = std::make_unique<BA> (s, "scoop", scoop);

    setupKnob (drive,        driveL,        "Drive",  "How hard the fuzz is pushed.");
    setupKnob (octaveAmount, octaveAmountL, "Octave", "From plain fuzz (0) to the full octave (10).");
    setupKnob (tone,         toneL,         "Tone",   "Dark to the left, bright to the right, flat at 5.");
    setupKnob (blend,        blendL,        "Dry",    "Mixes in your clean guitar.");
    setupKnob (volume,       volumeL,       "Volume", "The level of the fuzz.");
    setupKnob (inTrim,  inTrimL,  "Input trim",  "Matches the plugin to your guitar's level.", " dB");
    setupKnob (outTrim, outTrimL, "Output trim", "The level of everything that comes out, dry guitar included.", " dB");
    for (auto* sl : { &inTrim, &outTrim })
        sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
    for (auto* lb : { &inTrimL, &outTrimL })
        lb->setJustificationType (juce::Justification::centredRight);
    for (auto* lb : { &driveL, &octaveAmountL, &toneL, &blendL, &volumeL })
        lb->setFont (look.titleFont (21.0f));

    aDrive  = std::make_unique<SA> (s, "drive",   drive);
    aOctave = std::make_unique<SA> (s, "octave",  octaveAmount);
    aTone   = std::make_unique<SA> (s, "tone",    tone);
    aBlend  = std::make_unique<SA> (s, "blend",   blend);
    aVolume = std::make_unique<SA> (s, "volume",  volume);
    aIn     = std::make_unique<SA> (s, "intrim",  inTrim);
    aOut    = std::make_unique<SA> (s, "outtrim", outTrim);

    for (auto* sl : { &drive, &octaveAmount, &tone, &blend, &volume })
        tenScale (*sl);

    for (int i = 0; i < processor.getNumPresets(); ++i)
        presetBox.addItem (processor.getPresetName (i), i + 1);
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.setTitle ("Presets");
    presetBox.onChange = [this] { processor.applyPreset (presetBox.getSelectedId() - 1); };
    content.addAndMakeVisible (presetBox);

    setResizable (true, true);
    setResizeLimits (baseW * 2 / 3, baseH * 2 / 3, baseW * 2, baseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);
}

OctaveFuzzEditor::~OctaveFuzzEditor()
{
    setLookAndFeel (nullptr);
}

void OctaveFuzzEditor::setupKnob (juce::Slider& sl, juce::Label& lb, const juce::String& name, const juce::String& tip, const juce::String& suffix)
{
    content.addAndMakeVisible (sl);   // first, so the value box gets the look
    sl.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    sl.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
    sl.setTextValueSuffix (suffix);
    sl.setTitle (name);
    sl.setTooltip (tip);

    lb.setText (name, juce::dontSendNotification);
    lb.setFont (look.labelFont (18.0f));
    lb.setJustificationType (juce::Justification::centred);
    lb.setInterceptsMouseClicks (false, false);
    content.addAndMakeVisible (lb);
}

void OctaveFuzzEditor::setupButton (juce::TextButton& b, const juce::String& tip)
{
    b.setTooltip (tip);
    content.addAndMakeVisible (b);
}

void OctaveFuzzEditor::showVoice (int voice)
{
    for (int v = 0; v < octave::numVoices; ++v)
        voiceButton[v].setToggleState (v == voice, juce::dontSendNotification);
    voiceNote.setText (voiceNotes[juce::jlimit (0, octave::numVoices - 1, voice)], juce::dontSendNotification);
}

// ------------------------------------------------------------------ painting and layout
void OctaveFuzzEditor::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (panel, getLocalBounds().toFloat());
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseW));

    g.setColour (ink);
    g.setFont (look.titleFont (38.0f));
    g.drawText ("Octave Fuzz", 26, 14, 330, 44, juce::Justification::centredLeft);
    g.setFont (look.titleFont (19.0f));
    g.drawText ("Voice", 42, 280, 70, 24, juce::Justification::centredLeft);
}

void OctaveFuzzEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setTransform (juce::AffineTransform::scale (s));
    content.setBounds (0, 0, baseW, baseH);
    layout();
}

void OctaveFuzzEditor::layout()
{
    active.setBounds (526, 21, 68, 30);
    presetBox.setBounds (606, 21, 228, 30);

    for (int v = 0; v < octave::numVoices; ++v)
        voiceButton[v].setBounds (112 + v * 98, 277, 92, 30);
    voiceNote.setBounds (408, 277, 220, 30);
    octaveOn.setBounds (634, 277, 86, 30);
    scoop.setBounds (726, 277, 96, 30);

    juce::Slider* big[] { &drive, &octaveAmount, &tone, &blend, &volume };
    juce::Label*  bigL[] { &driveL, &octaveAmountL, &toneL, &blendL, &volumeL };
    for (int k = 0; k < 5; ++k)
    {
        const juce::Rectangle<int> cell (25 + k * 162, 328, 162, 172);
        bigL[k]->setBounds (cell.withHeight (26));
        big[k]->setBounds (cell.withTrimmedTop (26));
    }

    juce::Slider* small[] { &inTrim, &outTrim };
    juce::Label*  smallL[] { &inTrimL, &outTrimL };
    for (int k = 0; k < 2; ++k)
    {
        const juce::Rectangle<int> cell (36 + k * 270, 516, 250, 72);
        smallL[k]->setBounds (cell.withWidth (88));
        small[k]->setBounds (cell.withTrimmedLeft (90).withWidth (140));
    }
}
