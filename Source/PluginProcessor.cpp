#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "bookends/BookendsStrip.h"

using APF = juce::AudioParameterFloat;
using APB = juce::AudioParameterBool;

const juce::StringArray& OctaveFuzzProcessor::voiceNames()
{
    static const juce::StringArray names { "Songbird", "Velvet", "Hornet" };
    return names;
}

juce::AudioProcessorValueTreeState::ParameterLayout OctaveFuzzProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<APB> (juce::ParameterID { "active", 1 }, "On", true));
    layout.add (std::make_unique<APF> (juce::ParameterID { "drive", 1 }, "Drive",
                                       juce::NormalisableRange<float> (0.f, 1.f), 0.3f));
    layout.add (std::make_unique<APF> (juce::ParameterID { "volume", 1 }, "Volume",
                                       juce::NormalisableRange<float> (0.f, 1.f), 0.7f));
    layout.add (std::make_unique<APF> (juce::ParameterID { "blend", 1 }, "Dry Blend",
                                       juce::NormalisableRange<float> (0.f, 1.f), 0.f));
    layout.add (std::make_unique<APF> (juce::ParameterID { "intrim", 1 }, "Input Trim",
                                       juce::NormalisableRange<float> (-12.f, 24.f, 0.1f), 6.f));
    layout.add (std::make_unique<APF> (juce::ParameterID { "outtrim", 1 }, "Output Trim",
                                       juce::NormalisableRange<float> (-12.f, 12.f, 0.1f), 0.f));
    // since 0.2.0. The defaults are the original sound, so sessions saved before them open unchanged.
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "voice", 2 }, "Voice", voiceNames(), 0));
    layout.add (std::make_unique<APF> (juce::ParameterID { "octave", 2 }, "Octave",
                                       juce::NormalisableRange<float> (0.f, 1.f), 1.f));
    layout.add (std::make_unique<APB> (juce::ParameterID { "octaveon", 2 }, "Octave On", true));
    layout.add (std::make_unique<APF> (juce::ParameterID { "tone", 2 }, "Tone",
                                       juce::NormalisableRange<float> (0.f, 1.f), 0.5f));
    layout.add (std::make_unique<APB> (juce::ParameterID { "scoop", 2 }, "Mid Scoop", false));
    return layout;
}

OctaveFuzzProcessor::OctaveFuzzProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", umberfield::Bookends::with (createLayout()))
{
}

bool OctaveFuzzProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    if (out != mono && out != stereo) return false;
    // mono -> mono, stereo -> stereo, or mono -> stereo (one input feeds both channels)
    return in == out || (in == mono && out == stereo);
}

octave::ChannelParams OctaveFuzzProcessor::readParams() const
{
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    octave::ChannelParams p;
    p.active  = get ("active") > 0.5;
    p.drive   = get ("drive");
    p.volume  = get ("volume");
    p.blend   = get ("blend");
    p.inGain  = juce::Decibels::decibelsToGain (get ("intrim"));
    p.voice   = juce::roundToInt (get ("voice"));
    p.octave  = get ("octaveon") > 0.5 ? get ("octave") : 0.0;
    p.tone    = get ("tone");
    p.scoop   = get ("scoop") > 0.5;
    p.outGain = juce::Decibels::decibelsToGain (get ("outtrim"));
    return p;
}

void OctaveFuzzProcessor::prepareToPlay (double sampleRate, int)
{
    bookends.prepare (sampleRate);
    // The 4x oversampling inside the circuit uses minimum-phase filters, so there is no latency to report.
    setLatencySamples (0);

    const auto p = readParams();
    for (auto& ch : channels)
    {
        ch.setTarget (p);
        ch.prepare (sampleRate);
    }
}

void OctaveFuzzProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const auto bookended = bookends.around (buffer);
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), 2);

    // mono in, stereo out: feed the same signal to both channels
    if (getTotalNumInputChannels() == 1 && numCh == 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());

    const auto p = readParams();
    for (auto& ch : channels)
        ch.setTarget (p);

    if (numCh == 0)
        return;

    const int n = buffer.getNumSamples();
    for (int ch = 0; ch < numCh; ++ch)
    {
        float* d = buffer.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            if ((i % subBlock) == 0) channels[ch].updateCoefficients();
            d[i] = (float) channels[ch].process ((double) d[i]);
        }
    }
}

namespace
{
    struct Preset { juce::String name; std::vector<std::pair<juce::String, float>> values; };

    // Volumes are set so each preset is about as loud as bypass on a guitar (measured on Telecaster takes at the default
    // Input Trim). Default is the plugin as it opens.
    Preset make (const char* name, int voice, float drive, float volume, float octave, float tone, bool scoop, float blend)
    {
        return { name, { { "voice", (float) voice }, { "drive", drive }, { "volume", volume }, { "octave", octave }, { "octaveon", 1.0f },
                         { "tone", tone }, { "scoop", scoop ? 1.0f : 0.0f }, { "blend", blend } } };
    }

    const std::vector<Preset>& presetTable()
    {
        using namespace octave;
        static const std::vector<Preset> t {
            make ("Default",            songbird, 0.30f, 0.70f, 1.00f, 0.50f, false, 0.00f),
            make ("Pure Octave",        songbird, 0.10f, 0.86f, 1.00f, 0.50f, false, 0.00f),
            make ("Octave + Dry",       songbird, 0.20f, 0.63f, 1.00f, 0.50f, false, 0.50f),
            make ("Fuzzy Octave",       songbird, 0.50f, 0.47f, 1.00f, 0.50f, false, 0.15f),
            make ("Wall of Fuzz",       songbird, 0.90f, 0.42f, 1.00f, 0.50f, false, 0.30f),
            make ("Velvet Lead",        velvet,   0.55f, 0.67f, 1.00f, 0.45f, false, 0.00f),
            make ("Singing Sustain",    velvet,   0.90f, 0.68f, 0.80f, 0.35f, false, 0.00f),
            make ("Velvet, No Octave",  velvet,   0.60f, 0.64f, 0.00f, 0.45f, false, 0.00f),
            make ("Hornet's Nest",      hornet,   0.70f, 0.65f, 1.00f, 0.55f, false, 0.00f),
            make ("Scooped Swarm",      hornet,   0.80f, 0.77f, 0.90f, 0.50f, true,  0.00f),
            make ("Low Hum",            hornet,   0.35f, 0.57f, 0.50f, 0.25f, false, 0.25f),
        };
        return t;
    }
}

int OctaveFuzzProcessor::getNumPresets() const { return (int) presetTable().size(); }

juce::String OctaveFuzzProcessor::getPresetName (int index) const
{
    const auto& t = presetTable();
    return juce::isPositiveAndBelow (index, (int) t.size()) ? t[(size_t) index].name : juce::String();
}

void OctaveFuzzProcessor::applyPreset (int index)
{
    const auto& t = presetTable();
    if (! juce::isPositiveAndBelow (index, (int) t.size())) return;
    for (const auto& kv : t[(size_t) index].values)
        if (auto* p = apvts.getParameter (kv.first))
            p->setValueNotifyingHost (p->convertTo0to1 (kv.second));
}

juce::AudioProcessorEditor* OctaveFuzzProcessor::createEditor() { return umberfield::withBookends (new OctaveFuzzEditor (*this), apvts); }

void OctaveFuzzProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void OctaveFuzzProcessor::setStateInformation (const void* data, int size)
{
    bookends.off();   // songs from before Bookends open without it
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OctaveFuzzProcessor(); }
