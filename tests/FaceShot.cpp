// Draws Octave Fuzz's face to a PNG and checks the voice buttons, saved states and presets.   FaceShot <file.png> [scale]
#include "PluginEditor.h"
#include <cstdio>

static int fails = 0;
#define CHECK(c, m) do { if (! (c)) { std::printf ("FAIL: %s\n", m); ++fails; } } while (0)

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    OctaveFuzzProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto* content = ed->getChildComponent (0);
    auto get = [&p] (const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
    auto settle = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (50); };
    auto button = [&] (const juce::String& text) -> juce::TextButton*
    {
        for (auto* c : content->getChildren()) if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == text) return b;
        return nullptr;
    };

    for (auto* c : content->getChildren())
        CHECK (content->getLocalBounds().contains (c->getBounds()) && ! c->getBounds().isEmpty(), "every control is on the panel");
    auto *velvet = button ("Velvet"), *songbird = button ("Songbird"), *oct = button ("Octave"), *scoop = button ("Scoop mids");
    CHECK (velvet && songbird && oct && scoop, "the buttons are there");
    if (fails > 0) return 1;
    CHECK (songbird->getToggleState() && oct->getToggleState() && ! scoop->getToggleState(), "opens on the original sound");

    // a state from 0.1.0, made by taking the newer parameters out
    juce::MemoryBlock current, old;
    p.getStateInformation (current);
    {
        auto xml = juce::AudioProcessor::getXmlFromBinary (current.getData(), (int) current.getSize());
        for (auto* id : { "voice", "octave", "octaveon", "tone", "scoop" }) if (auto* e = xml->getChildByAttribute ("id", id)) xml->removeChildElement (e, true);
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
    }

    for (int i = 0; i < p.getNumPresets(); ++i) p.applyPreset (i);      // the last ones move every new control
    velvet->triggerClick(); oct->triggerClick(); scoop->triggerClick(); settle();
    CHECK (get ("voice") == 1.0f && velvet->getToggleState() && ! songbird->getToggleState(), "a voice button picks its voice");
    CHECK (get ("octaveon") < 0.5f && get ("scoop") > 0.5f, "Octave and Scoop buttons");
    p.getStateInformation (current);
    OctaveFuzzProcessor q; q.setStateInformation (current.getData(), (int) current.getSize());
    CHECK (q.apvts.getRawParameterValue ("voice")->load() == 1.0f, "the voice is saved with the session");

    p.setStateInformation (old.getData(), (int) old.getSize()); settle();
    CHECK (get ("voice") == 0.0f && get ("octave") == 1.0f && get ("octaveon") > 0.5f && get ("tone") == 0.5f && get ("scoop") < 0.5f && songbird->getToggleState(),
           "an old session opens on the original sound");

    p.applyPreset (5); settle();
    CHECK (get ("voice") == 1.0f, "Velvet Lead");
    ed.reset();
    ed.reset (p.createEditor());       // a fresh one, without the clicked buttons still highlighted
    settle();
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "face.png");
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, argc > 2 ? (float) std::atof (argv[2]) : 1.5f), out);
    if (fails == 0) std::printf ("Face checks passed\n");
    return fails == 0 ? 0 : 1;
}
