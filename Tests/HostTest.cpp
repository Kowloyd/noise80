// Loads the finished VST3 from disk like a DAW: scan, create, play, save, reload.
#include "TestTools.h"
#include <juce_audio_processors/juce_audio_processors.h>

using namespace tools;

namespace
{
std::unique_ptr<juce::AudioPluginInstance> load (juce::AudioPluginFormatManager& manager, const juce::PluginDescription& d)
{
    juce::String error;
    auto p = manager.createPluginInstance (d, 48000.0, 512, error);
    if (p == nullptr) std::printf ("  %s\n", error.toRawUTF8());
    return p;
}

V play (juce::AudioPluginInstance& p)
{
    p.enableAllBuses();
    p.prepareToPlay (48000.0, 512);
    V out;
    juce::AudioBuffer<float> buffer (juce::jmax (2, p.getTotalNumOutputChannels()), 512);
    for (int k = 0; k < 140; ++k)
    {
        juce::MidiBuffer midi;
        if (k == 2) for (int n : { 48, 55, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);
        buffer.clear();
        p.processBlock (buffer, midi);
        out.insert (out.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + 512);
    }
    p.releaseResources();
    return out;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2) { std::puts ("Usage: noise80_host_test <path to NOISE-80.vst3>"); return 2; }
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    juce::AudioPluginFormatManager manager;
    juce::addDefaultFormatsToManager (manager);
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* format : manager.getFormats())
        if (format->fileMightContainThisPluginType (juce::String::fromUTF8 (argv[1])))
            format->findAllTypesForFile (found, juce::String::fromUTF8 (argv[1]));

    std::puts ("VST3 in a host");
    within ("plugins found in the file", found.size(), 1, 1);
    if (found.isEmpty()) return 1;
    within ("it is an instrument", found[0]->isInstrument ? 1 : 0, 1, 1);

    auto a = load (manager, *found[0]);
    within ("it loads", a != nullptr ? 1 : 0, 1, 1);
    if (a == nullptr) return 1;
    within ("parameters visible to the host", a->getParameters().size(), 248, 1.0e6);      // JUCE adds MIDI controller and bypass parameters
    for (auto* q : a->getParameters()) if (q->getName (64) == "Upper LP Cutoff") q->setValueNotifyingHost (0.3f);
    const auto x = play (*a);
    within ("it makes sound, RMS dB", finite (x) ? db (rms (x)) : -999.0, -45, -6);

    juce::MemoryBlock project;
    a->getStateInformation (project);
    auto b = load (manager, *found[0]);
    if (b == nullptr) return 1;
    b->setStateInformation (project.getData(), (int) project.getSize());
    const auto y = play (*b);
    double difference = 0;
    for (size_t i = 0; i < x.size(); ++i) difference = std::max (difference, (double) std::abs (x[i] - y[i]));
    within ("reopened project: largest sample difference", difference, 0, 0.02);

    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
