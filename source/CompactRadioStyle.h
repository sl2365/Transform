#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <functional>

// Dusk v1.29.1 compactFilterRadio rendering, specialised for radio groups.
// Heading alignment is left rather than Dusk's centred ComboBox heading.
namespace dca::compactRadio
{
inline constexpr float diameter = 10.0f;
inline constexpr float centreX = 9.0f;
inline constexpr float headingFontSize = 10.5f;
inline constexpr float optionFontSize = 9.0f;
inline constexpr int headingHeight = 12;
inline constexpr int firstRowOffset = 14;
inline constexpr int rowHeight = 18;
inline constexpr int rowPitch = 20;
inline constexpr int headingInset = static_cast<int>(centreX - diameter * 0.5f);
inline juce::Colour textColour() { return juce::Colour(0xff8d949e); }
inline float radioFontSize(const juce::ToggleButton& button)
{
    return static_cast<bool>(button.getProperties().getWithDefault("sequencerBankSelector", false))
        ? headingFontSize : optionFontSize;
}

// Smaller solid sequencer status LEDs share this size with their hit test.
inline constexpr float smallSequencerDiameter = 8.0f;
inline constexpr float modulePowerDiameter = 8.0f;
inline float labelLedDiameter(const juce::ToggleButton& button)
{
    return static_cast<bool>(button.getProperties().getWithDefault("smallSequencerLed", false))
        ? smallSequencerDiameter : diameter;
}

// The layout cell may include empty space for alignment, but only the visible
// LED-to-text span is interactive. Keep that span independent of the glow.
class LedLabelToggle final : public juce::ToggleButton
{
public:
    LedLabelToggle() { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

    bool hitTest(int x, int y) override
    {
        if (!juce::ToggleButton::hitTest(x, y)) return false;
        if (static_cast<bool>(getProperties().getWithDefault("sequencerBankPower", false)))
        {
            const auto delta = juce::Point<float>(static_cast<float>(x), static_cast<float>(y))
                - getLocalBounds().toFloat().getCentre();
            const auto radius = smallSequencerDiameter * 0.5f;
            return delta.x * delta.x + delta.y * delta.y <= radius * radius;
        }
        const bool status = static_cast<bool>(getProperties().getWithDefault("statusLedOnly", false));
        const bool power = static_cast<bool>(getProperties().getWithDefault("ledOnly", false));
        if (status || power)
        {
            const bool module = static_cast<bool>(getProperties().getWithDefault("modulePowerLed", false));
            const float d = module ? modulePowerDiameter : juce::jmin(getWidth(), getHeight()) - 6.0f;
            const float left = (getWidth() - d) * 0.5f;
            return x >= std::floor(left) && x < std::ceil(left + d)
                && y >= std::floor((getHeight() - d) * 0.5f)
                && y < std::ceil((getHeight() + d) * 0.5f);
        }
        const bool compact = static_cast<bool>(getProperties().getWithDefault("compactRadioToggle", false));
        const bool harmony = static_cast<bool>(getProperties().getWithDefault("harmonyRadioStyle", false));
        const bool sequencer = static_cast<bool>(getProperties().getWithDefault("sequencerLabelStyle", false));
        const juce::Font font((compact || harmony) ? juce::FontOptions(compact ? radioFontSize(*this) : optionFontSize, juce::Font::bold)
            : sequencer ? juce::FontOptions(10.5f, juce::Font::bold) : juce::FontOptions(11.0f));
        const float textWidth = juce::GlyphArrangement::getStringWidth(font, getButtonText());
        const float fixedCentre = compact ? centreX : static_cast<float>(getProperties().getWithDefault("fixedLedCentreX", -1.0f));
        const float ledDiameter = compact ? diameter : labelLedDiameter(*this);
        const float left = fixedCentre >= 0.0f ? fixedCentre - ledDiameter * 0.5f
            : (static_cast<float>(getWidth()) - ledDiameter - 5.0f - textWidth) * 0.5f;
        const int textX = juce::roundToInt(left + ledDiameter + 5.0f);
        return x >= static_cast<int>(std::floor(left))
            && x < static_cast<int>(std::ceil(static_cast<float>(textX) + textWidth));
    }
};

inline void configureHeading(juce::Label& label)
{
    label.setBorderSize(juce::BorderSize<int>(0));
    label.setJustificationType(juce::Justification::centredLeft);
    label.setColour(juce::Label::textColourId, textColour());
    label.setFont(juce::Font(juce::FontOptions(headingFontSize, juce::Font::bold)));
    label.getProperties().set("compactRadioHeading", true);
}

inline void configure(juce::ToggleButton& button)
{
    button.getProperties().set("compactRadioToggle", true);
    button.getProperties().set("activeColour", juce::Colour(0xffffad42).toString());
    button.setColour(juce::ToggleButton::textColourId, textColour());
    button.setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

// Keep the full circular halo inside its component at every GUI scale.
inline juce::Rectangle<float> unclippedGlow(juce::Rectangle<float> led, juce::Rectangle<float> bounds)
{
    const float clearance = juce::jmin(juce::jmin(led.getX() - bounds.getX(), bounds.getRight() - led.getRight()),
                                      juce::jmin(led.getY() - bounds.getY(), bounds.getBottom() - led.getBottom()));
    return led.expanded(juce::jlimit(0.0f, 3.0f, clearance));
}

inline void draw(juce::Graphics& g, juce::ToggleButton& button,
                 bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown,
                 const std::function<juce::Colour(juce::Colour)>& resolve = {})
{
    const auto ink = [&resolve](juce::Colour c) { return resolve ? resolve(c) : c; };
    const auto bounds = button.getLocalBounds().toFloat();
    const bool active = static_cast<bool>(button.getProperties().getWithDefault("animatedToggleState",button.getToggleState()));
    const bool enabled = button.isEnabled();
    auto activeColour = juce::Colour(0xffffad42);
    const auto configuredColour = button.getProperties()
        .getWithDefault("activeColour", juce::var()).toString();
    if (configuredColour.isNotEmpty())
        activeColour = juce::Colour::fromString(configuredColour);

    activeColour = ink(activeColour);
    if (shouldDrawButtonAsHighlighted)
        activeColour = activeColour.brighter(0.10f);
    if (shouldDrawButtonAsDown)
        activeColour = activeColour.darker(0.15f);

    const juce::Font toggleFont(juce::FontOptions(radioFontSize(button), juce::Font::bold));
    const juce::Point<float> centre(centreX, bounds.getCentreY());
    const auto ledBounds = juce::Rectangle<float>(diameter, diameter).withCentre(centre);
    if (active && enabled)
    {
        g.setColour(activeColour.withAlpha(0.20f));
        g.fillEllipse(unclippedGlow(ledBounds, bounds));
    }

    // Compact filter selectors use Transform's radio treatment: a dark
    // centre, grey/amber ring and a small amber dot for the selected item.
    g.setColour(ink(juce::Colour(0xff24282e)));
    g.fillEllipse(ledBounds);
    g.setColour(active ? activeColour.brighter(0.30f) : ink(juce::Colour(0xff596069)));
    g.drawEllipse(ledBounds, 1.0f);
    if (active)
    {
        g.setColour(activeColour);
        g.fillEllipse(ledBounds.reduced(2.5f));
    }

    g.setColour(button.isEnabled()
        ? button.findColour(juce::ToggleButton::textColourId)
        : ink(textColour()).darker(0.35f));
    g.setFont(toggleFont);
    const int textX = juce::roundToInt(centre.x + diameter * 0.5f + 5.0f);
    g.drawFittedText(button.getButtonText(), textX, 0,
                     juce::jmax(0, button.getWidth() - textX), button.getHeight(),
                     juce::Justification::centredLeft, 1);
}
}
