#pragma once

#include <JuceHeader.h>
#include <cmath>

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

inline constexpr float smallSequencerDiameter = 8.0f;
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
        const bool compact = static_cast<bool>(getProperties().getWithDefault("harmonyRadioStyle", false));
        const bool status = static_cast<bool>(getProperties().getWithDefault("statusLedOnly", false));
        const bool power = static_cast<bool>(getProperties().getWithDefault("ledOnly", false));
        if (status || power)
        {
            const bool module = static_cast<bool>(getProperties().getWithDefault("modulePowerLed", false));
            const float d = module ? 9.0f : juce::jmin(getWidth(), getHeight()) - 6.0f;
            const float left = (getWidth() - d) * 0.5f;
            return x >= std::floor(left) && x < std::ceil(left + d)
                && y >= std::floor((getHeight() - d) * 0.5f)
                && y < std::ceil((getHeight() + d) * 0.5f);
        }
        const bool sequencer = static_cast<bool>(getProperties().getWithDefault("sequencerLabelStyle", false));
        const juce::Font font(compact ? juce::FontOptions(optionFontSize, juce::Font::bold)
            : sequencer ? juce::FontOptions(10.5f, juce::Font::bold) : juce::FontOptions(11.0f));
        const float textWidth = juce::GlyphArrangement::getStringWidth(font, getButtonText());
        const float fixedCentre = static_cast<float>(getProperties().getWithDefault("fixedLedCentreX", -1.0f));
        const float ledDiameter = labelLedDiameter(*this);
        const float left = fixedCentre >= 0.0f ? fixedCentre - ledDiameter * 0.5f
            : (static_cast<float>(getWidth()) - ledDiameter - 5.0f - textWidth) * 0.5f;
        const int textX = juce::roundToInt(left + ledDiameter + 5.0f);
        return x >= static_cast<int>(std::floor(left))
            && x < static_cast<int>(std::ceil(static_cast<float>(textX) + textWidth));
    }
};

}
