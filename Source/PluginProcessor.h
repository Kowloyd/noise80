#pragma once
#include "DSP/Engine.h"
#include "Parameters/ParameterState.h"
#include "Presets/PresetManager.h"
#include <array>
#include <memory>

namespace noise80
{
class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor();

    void prepareToPlay (double sampleRate, int maximumBlockSize) override;
    void releaseResources() override {}
    void reset() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NOISE-80"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool supportsMPE() const override { return true; }
    double getTailLengthSeconds() const override { return 45.0; }     // longest release plus the longest reverb

    // One host program: presets are handled by the instrument itself.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "NOISE-80"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    ParameterState& getState() noexcept { return state; }
    PresetManager& getPresets() noexcept { return presets; }

private:
    void updateTransport() noexcept;

    ParameterState state;
    PresetManager presets { state };
    std::unique_ptr<dsp::Engine> engine;
    dsp::EngineParams params;
    dsp::HostTransport transport;
    std::array<dsp::MidiEvent, 1024> events;
    bool bypassed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
} // namespace noise80
