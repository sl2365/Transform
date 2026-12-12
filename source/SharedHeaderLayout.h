#pragma once

// Shared 926-pixel design-space preset/header geometry. Both editors use this
// same function in resized(); the parent content transform handles GUI zoom.
namespace dca::sharedHeader
{
inline void layout(juce::Component& preset, juce::Component& previous,
                   juce::Component& next, juce::Component& browser,
                   juce::Component& themeEditor, juce::Component& bypass,
                   juce::Component& version, juce::Component* themeLabel,
                   juce::Component* themeKnob, juce::Component* mixLabel,
                   juce::Component* mixKnob)
{
    preset.setBounds(627, 13, 96, 26);
    previous.setBounds(723, 13, 21, 26);
    next.setBounds(744, 13, 21, 26);
    browser.setBounds(771, 13, 26, 26);
    themeEditor.setBounds(803, 13, 26, 26);
    const auto placeDial = [](juce::Component* label, juce::Component* knob)
    {
        if (label != nullptr) label->setBounds(823, 2, 58, 12);
        if (knob != nullptr) knob->setBounds(838, 16, 30, 30);
    };
    placeDial(themeLabel, themeKnob);
    placeDial(mixLabel, mixKnob);
    bypass.setBounds(882, 14, 34, 34);
    version.setBounds(872, 2, 54, 12);
}
}
