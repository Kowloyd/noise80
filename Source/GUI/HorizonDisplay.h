#pragma once
#include "Theme.h"
#include <array>
#include <atomic>
#include <juce_dsp/juce_dsp.h>

namespace noise80
{
/** Audio thread to interface, without locks. A missed block only means a slightly older picture. */
struct VisualFeed
{
    static constexpr int size = 4096;
    std::array<std::atomic<float>, size> samples {};
    std::atomic<int> position { 0 };
    std::atomic<float> level[2] { 0.0f, 0.0f };         // UPPER, LOWER
    std::atomic<int> notes { 0 };

    void push (const float* left, const float* right, int n) noexcept
    {
        int p = position.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) { samples[(size_t) p].store (0.5f * (left[i] + right[i]), std::memory_order_relaxed); p = (p + 1) & (size - 1); }
        position.store (p, std::memory_order_release);
    }
};

/** The band of light from the photograph, lit by the sound: spectrum from left to right,
    UPPER glows into the sky and LOWER into the ground. Dim when nothing plays. */
class HorizonDisplay : public juce::Component, private juce::Timer
{
public:
    HorizonDisplay (VisualFeed&, std::function<double()> sampleRate);
    void paint (juce::Graphics&) override;
    /** Reads the latest sound and redraws if something changed. */
    void update();
private:
    static constexpr int columns = 96, rows = 24, order = 11;
    void timerCallback() override { if (isShowing()) update(); }
    VisualFeed& feed;
    std::function<double()> sampleRate;
    juce::dsp::FFT fft { order };
    std::array<float, 2 << order> buffer {};
    std::array<float, columns> glow {}, shownGlow {};
    float up = 0.0f, down = 0.0f;
    int lastNotes = -1;
    juce::Image image { juce::Image::RGB, columns, rows, true };
};
} // namespace noise80
