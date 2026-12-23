#include "HorizonDisplay.h"
#include "PhotoBackground.h"

namespace noise80
{
HorizonDisplay::HorizonDisplay (VisualFeed& f, std::function<double()> rate) : feed (f), sampleRate (std::move (rate))
{
    setOpaque (true);
    setTitle ("Noise engine display");
    setInterceptsMouseClicks (false, false);
    update();
    startTimerHz (30);
}

void HorizonDisplay::update()
{
    constexpr int n = 1 << order;
    const int start = feed.position.load (std::memory_order_acquire) - n;
    for (int i = 0; i < n; ++i)
    {
        const float window = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) n);
        buffer[(size_t) i] = feed.samples[(size_t) ((start + i) & (VisualFeed::size - 1))].load (std::memory_order_relaxed) * window;
    }
    std::fill (buffer.begin() + n, buffer.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (buffer.data(), true);

    const double rate = juce::jmax (8000.0, sampleRate());
    bool moving = false;
    for (int c = 0; c < columns; ++c)
    {
        // 45 Hz to 14 kHz, each column at least one bin wide.
        const auto hz = [] (float x) { return 45.0 * std::pow (14000.0 / 45.0, (double) x / columns); };
        const int a = juce::jlimit (1, n / 2 - 1, (int) (hz ((float) c) * n / rate)), b = juce::jlimit (a + 1, n / 2, (int) (hz ((float) c + 1.0f) * n / rate) + 1);
        float peak = 0.0f;
        for (int i = a; i < b; ++i) peak = juce::jmax (peak, buffer[(size_t) i]);
        const float db = juce::Decibels::gainToDecibels (peak * 4.0f / (float) n, -90.0f) + 4.5f * std::log2 ((float) hz ((float) c) / 200.0f) * 0.6f;
        const float target = juce::jlimit (0.0f, 1.0f, (db + 62.0f) / 50.0f);
        auto& v = glow[(size_t) c];
        v += (target - v) * (target > v ? 0.5f : 0.14f);
        moving = moving || std::abs (v - shownGlow[(size_t) c]) > 0.004f;
    }
    const auto follow = [&] (float& v, float target) { const float old = v; v += (target - v) * (target > v ? 0.4f : 0.12f); moving = moving || std::abs (v - old) > 0.002f; };
    follow (up, juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (feed.level[0].load(), -60.0f) / 45.0f));
    follow (down, juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (feed.level[1].load(), -60.0f) / 45.0f));
    const int notes = feed.notes.load();
    if (! moving && notes == lastNotes) return;             // still picture: no drawing, no processor time
    lastNotes = notes;
    shownGlow = glow;

    const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::writeOnly);
    const int photoRow = (int) (0.425f * photo::height);
    for (int c = 0; c < columns; ++c)
    {
        // Colour of the light at this point of the photograph, brought to full brightness.
        const auto* const p = photo::rgb + (photoRow * photo::width + c * photo::width / columns) * 3;
        const float brightest = juce::jmax (1.0f, (float) juce::jmax (p[0], p[1], p[2])), own = brightest / 150.0f;
        const float light = 0.16f + 0.24f * own + 0.95f * glow[(size_t) c] * (0.55f + 0.45f * own);
        for (int r = 0; r < rows; ++r)
        {
            const float y = ((float) r + 0.5f) / (float) rows * 2.0f - 1.0f;
            const float reach = y < 0.0f ? 0.2f + 0.55f * up : 0.2f + 0.55f * down;
            const float body = std::exp (-y * y / (2.0f * reach * reach)) * light;
            const float cool = y < 0.0f ? 1.0f : 0.0f;
            const auto channel = [&] (int k, float sky, float ground)
            {
                const float tint = 0.8f * (float) p[k] / brightest + 0.2f * (cool * sky + (1.0f - cool) * ground);
                return (juce::uint8) juce::jlimit (0, 255, (int) (7.0f + 244.0f * body * tint));
            };
            pixels.setPixelColour (c, r, juce::Colour (channel (0, 0.75f, 1.0f), channel (1, 0.88f, 0.86f), channel (2, 1.0f, 0.62f)));
        }
    }
    repaint();
}

void HorizonDisplay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff07090c));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (image, getLocalBounds().toFloat());
    g.setColour (theme::line);
    g.drawRect (getLocalBounds());
    if (lastNotes > 0)
    {
        g.setFont (theme::font (11.0f));
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        const auto box = getLocalBounds().removeFromBottom (18).removeFromRight (58).reduced (3, 2);
        g.fillRoundedRectangle (box.toFloat(), 3.0f);
        g.setColour (theme::text);
        g.drawText (juce::String (lastNotes) + (lastNotes == 1 ? " note" : " notes"), box, juce::Justification::centred);
    }
}
} // namespace noise80
