#include "PluginEditor.h"

namespace noise80
{
PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), owner (p), panel (p)
{
    setLookAndFeel (&lookAndFeel);
    tooltips.setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (panel);

    constexpr double ratio = (double) theme::width / theme::height;
    int width = owner.interfaceWidth.load();
    if (width <= 0)
    {
        // First time: design size, or smaller when the screen is.
        width = theme::width;
        if (const auto* const display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            width = juce::jmin (width, (int) (display->userBounds.getWidth() * 0.95), (int) ((display->userBounds.getHeight() - 90) * ratio));
    }
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (ratio);
    setResizeLimits (theme::width * 3 / 5, theme::height * 3 / 5, theme::width * 2, theme::height * 2);
    width = juce::jlimit (theme::width * 3 / 5, theme::width * 2, width);
    setSize (width, juce::roundToInt (width / ratio));
}

PluginEditor::~PluginEditor()
{
    tooltips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void PluginEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) theme::width, (float) getHeight() / (float) theme::height));
    panel.setBounds (0, 0, theme::width, theme::height);
    owner.interfaceWidth = getWidth();
}
} // namespace noise80
