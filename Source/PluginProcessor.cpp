#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace noise80
{
PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this),
      engine (std::make_unique<dsp::Engine>())
{
    state.read (params);
}

void PluginProcessor::prepareToPlay (double sampleRate, int)
{
    engine->prepare (sampleRate);
    setLatencySamples (engine->getLatencySamples());
}

void PluginProcessor::reset() { engine->reset(); }

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    return layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void PluginProcessor::updateTransport() noexcept
{
    transport.playing = false;
    if (auto* const head = getPlayHead())
        if (const auto position = head->getPosition())
        {
            if (const auto bpm = position->getBpm())
                if (*bpm > 0.0) transport.bpm = *bpm;
            if (const auto ppq = position->getPpqPosition())
            {
                transport.songPosition = *ppq;
                transport.playing = position->getIsPlaying();
            }
        }
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) { buffer.clear(); return; }
    bypassed = false;

    state.read (params);
    updateTransport();

    float* const left = buffer.getWritePointer (0);
    float* const right = buffer.getWritePointer (1);
    const double beatsPerSample = transport.bpm / 60.0 / getSampleRate();
    int rendered = 0, count = 0;
    const auto render = [&] (int end)
    {
        engine->process (params, transport, events.data(), count, left + rendered, right + rendered, end - rendered);
        transport.songPosition += beatsPerSample * (end - rendered);
        rendered = end;
        count = 0;
    };

    noteFifo.read (noteFifo.getNumReady()).forEach ([&] (int i) { if (count < (int) events.size()) events[(size_t) count++] = notesFromInterface[(size_t) i]; });

    for (const auto message : midi)
    {
        if (message.numBytes < 1 || message.numBytes > 3 || message.data[0] < 0x80 || message.data[0] >= 0xF0) continue;
        const int at = juce::jlimit (0, juce::jmax (0, numSamples - 1), message.samplePosition);
        // A full event list is played up to this point, so no message is ever dropped.
        if (count == (int) events.size()) render (juce::jmax (rendered, at));
        events[(size_t) count++] = { at - rendered, message.data[0],
                                     message.numBytes > 1 ? message.data[1] : (juce::uint8) 0,
                                     message.numBytes > 2 ? message.data[2] : (juce::uint8) 0 };
    }
    render (numSamples);
    midi.clear();

    visual.push (left, right, numSamples);
    for (int l = 0; l < dsp::kNumLayers; ++l) visual.level[l].store (engine->getLayerLevel (l), std::memory_order_relaxed);
    visual.notes.store (engine->getVoices().countNotes(), std::memory_order_relaxed);

    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, numSamples);
}

void PluginProcessor::playFromInterface (int note, float velocity) noexcept
{
    const auto value = (juce::uint8) juce::jlimit (0, 127, juce::roundToInt (velocity * 127.0f));
    noteFifo.write (1).forEach ([&] (int i) { notesFromInterface[(size_t) i] = { 0, 0x90, (juce::uint8) juce::jlimit (0, 127, note), value }; });
}

void PluginProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Note-offs are not seen while bypassed, so everything stops instead of hanging.
    if (! bypassed) { engine->reset(); bypassed = true; }
    buffer.clear();
    midi.clear();
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor (*this); }

void PluginProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (const auto xml = state.toXml())
    {
        presets.addToXml (*xml);
        xml->setAttribute ("interfaceWidth", interfaceWidth.load());
        copyXmlToBinary (*xml, data);
    }
}

void PluginProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (state.fromXml (*xml))
        {
            presets.readFromXml (*xml);
            interfaceWidth = xml->getIntAttribute ("interfaceWidth", 0);
        }
}
} // namespace noise80

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new noise80::PluginProcessor(); }
