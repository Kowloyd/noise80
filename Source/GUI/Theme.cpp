#include "Theme.h"
#include "PhotoBackground.h"

namespace noise80::theme
{
juce::Font font (float h, bool bold) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Font titleFont() { return font (10.5f, true).withExtraKerningFactor (0.14f); }

const juce::Image& background()
{
    static const juce::Image image = []
    {
        juce::Image small (juce::Image::RGB, photo::width, photo::height, false);
        for (int y = 0; y < photo::height; ++y)
            for (int x = 0; x < photo::width; ++x)
            {
                const auto* const p = photo::rgb + (y * photo::width + x) * 3;
                small.setPixelAt (x, y, juce::Colour (p[0], p[1], p[2]));
            }
        return small.rescaled (width, height, juce::Graphics::highResamplingQuality);
    }();
    return image;
}

LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, well);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, well);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::arrowColourId, dimText);
    setColour (juce::PopupMenu::backgroundColourId, popup);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::headerTextColourId, ground);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, line);
    setColour (juce::PopupMenu::highlightedTextColourId, light);
    setColour (juce::TextButton::buttonColourId, raised);
    setColour (juce::TextButton::buttonOnColourId, line);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, light);
    setColour (juce::TextEditor::backgroundColourId, well);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, line);
    setColour (juce::TextEditor::focusedOutlineColourId, dimText);
    setColour (juce::TextEditor::highlightColourId, line);
    setColour (juce::ListBox::backgroundColourId, well);
    setColour (juce::ListBox::textColourId, text);
    setColour (juce::ScrollBar::thumbColourId, line.brighter (0.3f));
    setColour (juce::TooltipWindow::backgroundColourId, popup);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, line);
    setColour (juce::AlertWindow::backgroundColourId, popup);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, line);
    setColour (juce::Label::textColourId, text);
    setColour (juce::CaretComponent::caretColourId, light);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float position, float start, float end, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto centre = area.getCentre();
    const float ring = size * 0.5f - 2.0f, radius = ring - 4.0f, angle = start + position * (end - start);
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const bool active = s.isMouseOverOrDragging() || s.hasKeyboardFocus (true);

    // Value arc. Bipolar controls fill from their zero, so the direction of a change is visible at a glance.
    const double lo = s.getMinimum(), hi = s.getMaximum();
    const float zero = std::abs (lo + hi) < 1.0e-6 ? start + (float) s.valueToProportionOfLength (0.0) * (end - start) : start;
    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, ring, ring, 0.0f, start, end, true);
    g.setColour (line.withAlpha (0.75f));
    g.strokePath (track, juce::PathStrokeType (1.6f));
    if (std::abs (angle - zero) > 0.01f)
    {
        value.addCentredArc (centre.x, centre.y, ring, ring, 0.0f, juce::jmin (zero, angle), juce::jmax (zero, angle), true);
        g.setColour (accent.withAlpha (active ? 1.0f : 0.85f));
        g.strokePath (value, juce::PathStrokeType (2.0f));
    }

    const auto disc = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre);
    g.setGradientFill (juce::ColourGradient (raised.brighter (active ? 0.22f : 0.1f), centre.x, disc.getY(), well, centre.x, disc.getBottom(), false));
    g.fillEllipse (disc);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (disc, 1.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.0f, -radius + 2.5f, 2.0f, radius * 0.5f, 1.0f);
    g.setColour (active ? light : text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float position, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const float middle = area.getCentreY();
    const float zero = s.getMinimum() < 0.0 && s.getMaximum() > 0.0 ? area.getX() + (float) s.valueToProportionOfLength (0.0) * area.getWidth() : area.getX();
    g.setColour (line);
    g.fillRoundedRectangle (area.getX(), middle - 1.0f, area.getWidth(), 2.0f, 1.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (juce::jmin (zero, position), middle - 1.5f, std::abs (position - zero), 3.0f, 1.5f);
    g.setColour (s.isMouseOverOrDragging() ? light : text);
    g.fillRoundedRectangle (position - 2.5f, middle - 6.0f, 5.0f, 12.0f, 2.0f);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    const auto area = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (well.withAlpha (0.85f));
    g.fillRoundedRectangle (area, 3.0f);
    g.setColour (c.isMouseOver (true) || c.hasKeyboardFocus (true) ? dimText : line);
    g.drawRoundedRectangle (area, 3.0f, 1.0f);
    juce::Path arrow;
    const float cx = (float) w - 9.0f, cy = (float) h * 0.5f;
    arrow.startNewSubPath (cx - 3.0f, cy - 1.5f);
    arrow.lineTo (cx, cy + 1.8f);
    arrow.lineTo (cx + 3.0f, cy - 1.5f);
    g.setColour (dimText);
    g.strokePath (arrow, juce::PathStrokeType (1.3f));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& c, juce::Label& label)
{
    label.setBounds (2, 1, c.getWidth() - 16, c.getHeight() - 2);
    label.setFont (getComboBoxFont (c));
    label.setMinimumHorizontalScale (0.8f);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&) { return font (12.5f); }
juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int) { return font (12.5f); }
juce::Font LookAndFeel::getPopupMenuFont() { return font (14.5f); }

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto area = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? line : raised.withAlpha (down ? 1.0f : 0.85f));
    g.fillRoundedRectangle (area, 3.0f);
    g.setColour (over || b.hasKeyboardFocus (true) ? dimText : line);
    g.drawRoundedRectangle (area, 3.0f, 1.0f);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour ((b.getToggleState() ? light : text).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1, 0.8f);
}
} // namespace noise80::theme
