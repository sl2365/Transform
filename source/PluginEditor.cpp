#include "PluginEditor.h"
#include "BufferPanelLayout.h"
#include "ThemeBackdrop.h"
#include "SharedHeaderLayout.h"
#include "MidiLearnIcon.h"
#include <BinaryData.h>
#include <algorithm>
#include <cmath>

namespace
{
const juce::Colour themeColour(0xff0c4346);
const juce::Colour knobTrackColour(0xff343940);
const juce::Colour knobBodyColour(0xff2b3036);
const juce::Colour knobLabelColour(0xff8d949e);
const juce::Colour knobValueColour(knobLabelColour.brighter(0.18f));
const juce::Colour controlAccentColour(0xff65cbb9);
const juce::Colour knobIndicatorColour(0xffd2b84f);
const juce::Colour tempoSyncLedColour(0xff55c96b);
const juce::Colour linkLedColour(0xffffad42);
const juce::Colour bipolarLedColour(0xffd96b72);
const juce::Colour unipolarNegativeLedColour(0xff8f68cf);
const juce::Colour powerLedColour(0xff82d16a);
const juce::Colour presetAccentColour(0xff72b9a9);
// One disabled text shade for all sequencer captions and values, including
// JUCE's internal slider/combobox labels. Keep geometry opacity separate.
constexpr float sequencerDisabledOpacity = 0.48f;
bool sequencerDimmed(juce::Component& component)
{
    for (auto* current = &component; current != nullptr; current = current->getParentComponent())
        if (static_cast<bool>(current->getProperties().getWithDefault("sequencerDimmed", false)))
            return true;
    return false;
}
juce::Colour sequencerDisabledText(juce::Component& component)
{
    const auto& palette = templateTheme::getPalette(component.getLookAndFeel());
    return templateTheme::colour(palette, templateTheme::sequencerPanelBackground).interpolatedWith(
        templateTheme::colour(palette, templateTheme::text), sequencerDisabledOpacity);
}
struct ScopedSequencerGraphicsDim
{
    juce::Graphics& graphics;
    bool dim;
    ScopedSequencerGraphicsDim(juce::Graphics& g, juce::Component& component)
        : graphics(g), dim(sequencerDimmed(component))
    { if (dim) graphics.beginTransparencyLayer(sequencerDisabledOpacity); }
    ~ScopedSequencerGraphicsDim() { if (dim) graphics.endTransparencyLayer(); }
};
constexpr auto presetFileExtension = ".transformpreset";
constexpr auto sequencerTargetDragPrefix = "transform-sequencer-target:";

class CircularTextToggle final : public juce::ToggleButton
{
public:
    bool hitTest(int x, int y) override
    {
        if (!juce::ToggleButton::hitTest(x, y)) return false;
        const auto centre = getLocalBounds().toFloat().getCentre();
        const float dx = static_cast<float>(x) - centre.x;
        const float dy = static_cast<float>(y) - centre.y;
        const float radius = 0.5f * static_cast<float>(juce::jmin(getWidth(), getHeight()));
        return dx * dx + dy * dy <= radius * radius;
    }
};

// Horizontal chain ends, with a separate floating centre link.
void drawLinkGlyph(juce::Graphics& g, juce::Rectangle<float> bounds, bool linked)
{
    const auto c = bounds.getCentre();
    const float scale = juce::jmin(bounds.getWidth(), bounds.getHeight()) / 18.0f;
    juce::Path sides;
    sides.startNewSubPath(c.x - 2.5f * scale, c.y - 3.8f * scale);
    sides.lineTo(c.x - 4.0f * scale, c.y - 3.8f * scale);
    sides.cubicTo(c.x - 8.5f * scale, c.y - 3.8f * scale,
                  c.x - 8.5f * scale, c.y + 3.8f * scale,
                  c.x - 4.0f * scale, c.y + 3.8f * scale);
    sides.lineTo(c.x - 2.5f * scale, c.y + 3.8f * scale);
    sides.startNewSubPath(c.x + 2.5f * scale, c.y - 3.8f * scale);
    sides.lineTo(c.x + 4.0f * scale, c.y - 3.8f * scale);
    sides.cubicTo(c.x + 8.5f * scale, c.y - 3.8f * scale,
                  c.x + 8.5f * scale, c.y + 3.8f * scale,
                  c.x + 4.0f * scale, c.y + 3.8f * scale);
    sides.lineTo(c.x + 2.5f * scale, c.y + 3.8f * scale);
    g.strokePath(sides, juce::PathStrokeType(1.6f * scale,
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (linked)
    {
        juce::Path middle;
        middle.startNewSubPath(c.x - 2.0f * scale, c.y);
        middle.lineTo(c.x + 2.0f * scale, c.y);
        g.strokePath(middle, juce::PathStrokeType(1.6f * scale,
            juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

// Match Afterglow v1.98.6 circular Link artwork and themed button colours.
void paintCircularLinkButton(juce::Graphics& g, juce::ToggleButton& button,
                         bool active, bool enabled, bool highlighted, bool down)
{
    auto& lf = button.getLookAndFeel();
    const auto bounds = button.getLocalBounds().toFloat();
    const auto circle = bounds.reduced(0.5f);
    auto fill = templateTheme::ink(lf, active && enabled
        ? juce::Colour(0xff47432c) : juce::Colour(0xff242a30));
    if (highlighted && enabled) fill = fill.brighter(0.10f);
    if (down && enabled) fill = fill.darker(0.15f);
    g.setColour(fill);
    g.fillEllipse(circle);
    g.setColour(templateTheme::ink(lf, active && enabled
        ? knobIndicatorColour : (highlighted ? knobLabelColour : juce::Colour(0xff59616a))));
    g.drawEllipse(circle, 1.0f);
    g.setColour(templateTheme::ink(lf, enabled
        ? (active ? knobIndicatorColour : knobValueColour)
        : knobLabelColour).withAlpha(enabled ? 1.0f : 0.5f));
    drawLinkGlyph(g, bounds.reduced(2.5f), active);
}

juce::String parameterHelp(const juce::String& title,
                           const juce::String& description)
{
    // Use a single line where possible; let the existing two-line fitted
    // label handle longer descriptions. Normalize embedded line breaks.
    return title.toUpperCase() + " | "
        + description.replaceCharacters("\r\n", "  ").trim();
}

// Resolve the public control before its JUCE-created value labels or other
// children. A labelled control and its heading must show identical help.
juce::String componentHelp(juce::Component* source,
                           const juce::Component& boundary)
{
    for (auto* component = source;
         component != nullptr && component != &boundary;
         component = component->getParentComponent())
    {
        if (dynamic_cast<juce::ComboBox*>(component) == nullptr
            && dynamic_cast<juce::Slider*>(component) == nullptr)
            continue;
        if (auto* client = dynamic_cast<juce::TooltipClient*>(component))
        {
            const auto description = client->getTooltip().trim();
            if (description.isNotEmpty())
            {
                const auto title = component->getName().trim();
                return title.isNotEmpty() ? parameterHelp(title, description)
                                          : description;
            }
        }
    }

    juce::String unnamedHelp;
    for (auto* component = source;
         component != nullptr && component != &boundary;
         component = component->getParentComponent())
    {
        if (auto* client = dynamic_cast<juce::TooltipClient*>(component))
        {
            const auto description = client->getTooltip().trim();
            if (description.isEmpty())
                continue;
            const auto title = component->getName().trim();
            if (title.isNotEmpty())
                return parameterHelp(title, description);
            if (unnamedHelp.isEmpty())
                unnamedHelp = description;
        }
    }
    // Never invent a product name or use the currently displayed choice as
    // a parameter title. Unnamed standalone help needs no title prefix.
    return unnamedHelp;
}

juce::Array<juce::File> presetFilesInFolder(const juce::File& folder)
{
    juce::Array<juce::File> files;
    if (! folder.isDirectory())
        return files;

    folder.findChildFiles(files, juce::File::findFiles, false);
    files.removeIf([](const juce::File& file)
    {
        return ! file.hasFileExtension(presetFileExtension);
    });
    std::sort(files.begin(), files.end(),
              [](const juce::File& first, const juce::File& second)
              {
                  return first.getFileNameWithoutExtension().compareNatural(
                             second.getFileNameWithoutExtension(), true) < 0;
              });
    return files;
}

juce::Path makeStarPath(juce::Rectangle<float> bounds)
{
    juce::Path path;
    const auto centre = bounds.getCentre();
    const float outerRadius = 0.5f * juce::jmin(bounds.getWidth(),
                                                bounds.getHeight());
    const float innerRadius = outerRadius * 0.43f;
    for (int point = 0; point < 10; ++point)
    {
        const float radius = (point % 2 == 0) ? outerRadius : innerRadius;
        const float angle = -juce::MathConstants<float>::halfPi
            + static_cast<float>(point)
                * juce::MathConstants<float>::pi / 5.0f;
        const juce::Point<float> position(
            centre.x + std::cos(angle) * radius,
            centre.y + std::sin(angle) * radius);
        if (point == 0)
            path.startNewSubPath(position);
        else
            path.lineTo(position);
    }
    path.closeSubPath();
    return path;
}

juce::Colour filterColourForId(int filterIndex, int typeId)
{
    static constexpr std::array<juce::uint32, 8> filterOneColours
    {
        0xff1479b8, 0xff159b91, 0xff3d6406, 0xffa46c3f,
        0xffc14521, 0xff5968d8, 0xff82436e, 0xff6e5fa8
    };
    static constexpr std::array<juce::uint32, 8> filterTwoColours
    {
        0xff82436e, 0xffb04378, 0xffc23d82, 0xff6e5fa8,
        0xff5968d8, 0xff159b91, 0xffa46c3f, 0xffc14521
    };
    const auto& colours = filterIndex == 2 ? filterTwoColours
                                            : filterOneColours;
    return juce::Colour(colours[static_cast<size_t>(juce::jlimit(
        0, static_cast<int>(colours.size()) - 1, typeId))]);
}

// Both surrounds share one artwork mapping in unscaled editor coordinates.
// Their independent rounded clips leave the gap and dark control panels intact.
// Decode once for each editor. No static Image or ImageCache lifetime may
// extend beyond destruction of the editor and unloading of the VST3.
juce::Image loadThemeBackgroundImage()
{
#if TRANSFORM_HAS_BACKGROUND_PNG
    return juce::ImageFileFormat::loadFrom(BinaryData::background_png, static_cast<size_t>(BinaryData::background_pngSize));
#elif TRANSFORM_HAS_BACKGROUND
    return juce::ImageFileFormat::loadFrom(
        BinaryData::transform_background_jpg,
        static_cast<size_t>(BinaryData::transform_background_jpgSize));
#else
    return {};
#endif
}

struct InterfaceSettings
{
    int scalePercent = 100;
    double themePercent = 50.0;
    bool sequencerOpen = false;
    bool sequencerAnimate = false;
};

InterfaceSettings loadInterfaceSettings()
{
    InterfaceSettings settings;
    const auto file = TransformAudioProcessor::getSettingsDirectory()
        .getChildFile("Settings.ini");
    if (! file.existsAsFile())
        return settings;

    juce::StringArray lines;
    lines.addLines(file.loadFileAsString());
    bool inGuiSection = false;
    for (auto line : lines)
    {
        line = line.trim();
        if (line.startsWithChar('['))
        {
            inGuiSection = line.equalsIgnoreCase("[GUI]");
            continue;
        }
        if (! inGuiSection)
            continue;

        const int separator = line.indexOfChar('=');
        if (separator <= 0)
            continue;
        const auto key = line.substring(0, separator).trim();
        const auto value = line.substring(separator + 1).trim();
        if (key.equalsIgnoreCase("ScalePercent"))
            settings.scalePercent = juce::jlimit(75, 300, value.getIntValue());
        else if (key.equalsIgnoreCase("ThemePercent"))
            settings.themePercent = juce::jlimit(0.0, 100.0,
                                                  static_cast<double>(value.getFloatValue()));
        else if (key.equalsIgnoreCase("SequencerOpen"))
            settings.sequencerOpen = value.getIntValue() != 0;
        else if (key.equalsIgnoreCase("SequencerAnimate"))
            settings.sequencerAnimate = value.getIntValue() != 0;
    }
    return settings;
}

class PresetPopupList final : public juce::PopupMenu::CustomComponent,
                              private juce::ListBoxModel
{
public:
    PresetPopupList(juce::Array<juce::File> filesToUse,
                    const juce::File& currentFile,
                    const templateTheme::Palette& paletteToUse,
                    std::function<void(const juce::File&)> selectionCallback)
        : juce::PopupMenu::CustomComponent(false),
          files(std::move(filesToUse)),
          palette(paletteToUse),
          onSelected(std::move(selectionCallback)),
          list("Preset quick list", this)
    {
        list.setRowHeight(rowHeight);
        list.setColour(juce::ListBox::backgroundColourId,
                       templateTheme::colour(palette,templateTheme::menuBackground));
        list.setColour(juce::ListBox::outlineColourId,
                       juce::Colours::transparentBlack);
        list.setOutlineThickness(0);
        addAndMakeVisible(list);
        list.updateContent();

        const int currentRow = files.indexOf(currentFile);
        if (currentRow >= 0)
        {
            list.selectRow(currentRow, false, false);
            rowToReveal = currentRow;
        }
    }

    void getIdealSize(int& idealWidth, int& idealHeight) override
    {
        idealWidth = 224;
        idealHeight = juce::jmax(1, juce::jmin(maximumVisibleRows,
                                               files.size())) * rowHeight + 4;
    }

    void resized() override
    {
        // Leave the same two-pixel frame visible as the Mode and Type menus.
        list.setBounds(getLocalBounds().reduced(2));
        if (rowToReveal >= 0)
        {
            list.scrollToEnsureRowIsOnscreen(rowToReveal);
            rowToReveal = -1;
        }
    }

private:
    int getNumRows() override
    {
        return files.size();
    }

    void paintListBoxItem(int row, juce::Graphics& g, int width, int height,
                          bool rowIsSelected) override
    {
        if (! juce::isPositiveAndBelow(row, files.size()))
            return;

        if (rowIsSelected)
        {
            g.setColour(templateTheme::mapColour(palette, juce::Colour(0xff2a3037)));
            g.fillRoundedRectangle(3.0f, 1.0f,
                                   static_cast<float>(width - 6),
                                   static_cast<float>(height - 2), 2.0f);
        }

        g.setColour(rowIsSelected
            ? templateTheme::mapColour(palette, knobIndicatorColour).brighter(0.28f)
            : templateTheme::mapColour(palette, knobValueColour));
        g.setFont(getLookAndFeel().getPopupMenuFont());
        g.drawFittedText(files.getReference(row).getFileNameWithoutExtension(),
                         8, 0, juce::jmax(0, width - 16), height,
                         juce::Justification::centredLeft, 1, 0.75f);
    }

    void listBoxItemClicked(int row, const juce::MouseEvent&) override
    {
        chooseRow(row);
    }

    void returnKeyPressed(int row) override
    {
        chooseRow(row);
    }

    void chooseRow(int row)
    {
        if (! juce::isPositiveAndBelow(row, files.size()))
            return;

        if (onSelected)
            onSelected(files.getReference(row));
        triggerMenuItem();
    }

    static constexpr int rowHeight = 20;
    static constexpr int maximumVisibleRows = 20;
    juce::Array<juce::File> files;
    const templateTheme::Palette& palette;
    std::function<void(const juce::File&)> onSelected;
    juce::ListBox list;
    int rowToReveal = -1;
};
}

class TransformAudioProcessorEditor::FolderTreeItem final
    : public juce::TreeViewItem
{
public:
    FolderTreeItem(juce::File directoryToUse,
                   std::function<void(const juce::File&, bool)>
                       selectionCallback,
                   std::function<void(const juce::File&, bool,
                                      juce::Point<int>)> contextCallback,
                   bool favouriteItem = false,
                   int depth = 0)
        : directory(std::move(directoryToUse)),
          onSelected(std::move(selectionCallback)),
          onContext(std::move(contextCallback)),
          isFavouriteItem(favouriteItem)
    {
        if (isFavouriteItem || depth >= 32)
            return;

        if (depth == 0)
            addSubItem(new FolderTreeItem(
                directory, onSelected, onContext, true, depth + 1));

        juce::Array<juce::File> childDirectories;
        directory.findChildFiles(childDirectories, juce::File::findDirectories,
                                 false);
        std::sort(childDirectories.begin(), childDirectories.end(),
                  [](const juce::File& first, const juce::File& second)
                  {
                      return first.getFileName().compareNatural(
                                 second.getFileName(), true) < 0;
                  });
        for (const auto& child : childDirectories)
            if (! child.isSymbolicLink())
                addSubItem(new FolderTreeItem(
                    child, onSelected, onContext, false, depth + 1));
    }

    bool mightContainSubItems() override
    {
        return getNumSubItems() > 0;
    }

    juce::String getUniqueName() const override
    {
        return isFavouriteItem
            ? directory.getFullPathName() + "::Favourites"
            : directory.getFullPathName();
    }

    int getItemHeight() const override
    {
        return 22;
    }

    void paintItem(juce::Graphics& g, int width, int height) override
    {
        if (isSelected())
        {
            g.setColour(templateTheme::ink(*this, presetAccentColour).withAlpha(0.30f));
            g.fillRoundedRectangle(0.0f, 1.0f, static_cast<float>(width),
                                   static_cast<float>(height - 2), 3.0f);
        }

        if (isFavouriteItem)
        {
            g.setColour(isSelected() ? templateTheme::ink(*this, knobIndicatorColour)
                                     : templateTheme::ink(*this, knobLabelColour).brighter(0.12f));
            g.fillPath(makeStarPath({ 2.0f,
                static_cast<float>(height) * 0.5f - 6.0f,
                12.0f, 12.0f }));
        }
        else
        {
            const auto folderBounds = juce::Rectangle<float>(
                2.0f, static_cast<float>(height) * 0.5f - 5.0f,
                13.0f, 10.0f);
            g.setColour(isSelected() ? templateTheme::ink(*this, knobIndicatorColour)
                                     : templateTheme::ink(*this, knobLabelColour).brighter(0.12f));
            g.fillRoundedRectangle(folderBounds, 1.5f);
            g.fillRect(folderBounds.getX() + 1.5f,
                       folderBounds.getY() - 2.0f, 5.0f, 3.0f);
        }
        g.setColour(isSelected() ? juce::Colours::white
                                 : templateTheme::ink(*this, knobValueColour));
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawFittedText(isFavouriteItem ? "Favourites"
                                         : directory.getFileName(),
                         21, 0, juce::jmax(0, width - 24), height,
                         juce::Justification::centredLeft, 1);
    }

    void itemSelectionChanged(bool isNowSelected) override
    {
        if (isNowSelected && onSelected)
            onSelected(directory, isFavouriteItem);
        repaintItem();
    }

    void itemClicked(const juce::MouseEvent& event) override
    {
        if (event.mods.isPopupMenu() && onContext)
            onContext(directory, isFavouriteItem,
                      event.getScreenPosition());
    }

    FolderTreeItem* findItemForDirectory(const juce::File& target,
                                         bool findFavourites = false)
    {
        if (isFavouriteItem == findFavourites
            && (findFavourites || directory == target))
            return this;

        for (int index = 0; index < getNumSubItems(); ++index)
            if (auto* child = dynamic_cast<FolderTreeItem*>(getSubItem(index)))
                if (auto* match = child->findItemForDirectory(
                        target, findFavourites))
                    return match;
        return nullptr;
    }

private:
    juce::File directory;
    std::function<void(const juce::File&, bool)> onSelected;
    std::function<void(const juce::File&, bool, juce::Point<int>)> onContext;
    bool isFavouriteItem = false;
};

namespace
{
void setParameterActualValue(juce::RangedAudioParameter* parameter,
                             float actualValue)
{
    if (parameter == nullptr)
        return;
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost(parameter->convertTo0to1(actualValue));
    parameter->endChangeGesture();
}
}

class TransformAudioProcessorEditor::SequencerPanel final
    : public juce::Component
{
public:
    class StepGrid final : public juce::Component,
                           public juce::SettableTooltipClient
    {
    public:
        StepGrid(TransformAudioProcessor& audioProcessor,
                 LookAndFeel& sharedLookAndFeelToUse,
                 LookAndFeel& compactLookAndFeelToUse,
                 std::function<void(const juce::String&)> helpCallback, int bank)
            : processor(audioProcessor), bankIndex(bank),
              sharedPopupLookAndFeel(sharedLookAndFeelToUse),
              compactPopupLookAndFeel(compactLookAndFeelToUse), stepHelp(std::move(helpCallback))
        {
            for (int step = 0; step < transform::sequencer::stepCount; ++step)
            {
                steps[static_cast<size_t>(step)]
                    = processor.parameters.getParameter(
                        transform::sequencer::stepParameterId(step, bankIndex));
                gateSteps[static_cast<size_t>(step)]
                    = processor.parameters.getParameter(
                        transform::sequencer::gateStepParameterId(step));
            }
            masterPower = processor.parameters.getRawParameterValue("sequencerMasterEnabled");
            bankPower = processor.parameters.getRawParameterValue(transform::sequencer::bankId("sequencerEnabled", bankIndex));
            gateModeValue = processor.parameters.getRawParameterValue("sequencerGateMode");
            start = processor.parameters.getRawParameterValue(transform::sequencer::bankId("sequencerStart", bankIndex));
            end = processor.parameters.getRawParameterValue(transform::sequencer::bankId("sequencerEnd", bankIndex));
            peak = processor.parameters.getRawParameterValue(transform::sequencer::bankId("sequencerPeak", bankIndex));
            move = processor.parameters.getRawParameterValue(transform::sequencer::bankId("sequencerMove", bankIndex));
            attack = processor.parameters.getRawParameterValue(
                transform::sequencer::bankId("sequencerAttack", bankIndex));
            release = processor.parameters.getRawParameterValue(
                transform::sequencer::bankId("sequencerRelease", bankIndex));
            setMouseCursor(juce::MouseCursor::NormalCursor);
            setTooltip("Click or drag vertically to set the sequencer steps; scroll to adjust; hold Shift before dragging or scrolling for fine adjustment");
        }

        void setAccent(juce::Colour colour)
        {
            accent = colour;
            repaint();
        }

        void setPolarityMode(int newMode)
        {
            newMode = juce::jlimit(0, 2, newMode);
            if (polarityMode == newMode)
                return;

            polarityMode = newMode;
            repaint();
        }

        void paint(juce::Graphics& graphics) override
        {
            const auto whole = getLocalBounds().toFloat();
            graphics.setColour(templateTheme::ink(*this, juce::Colour(0xff10151a)));
            graphics.fillRoundedRectangle(whole, 5.0f);
            const auto graph = graphBounds();
            const float columnWidth = graph.getWidth()
                                    / transform::sequencer::stepCount;
            const bool isBipolar = polarityMode == 1;
            const bool isNegative = polarityMode == 2;
            const int first = juce::jlimit(0, 30,
                juce::roundToInt(start != nullptr ? start->load() : 1.0f) - 1);
            const int last = juce::jlimit(first + 1, 31,
                juce::roundToInt(end != nullptr ? end->load() : 32.0f) - 1);
            // The shared gate row must remain independently visible and editable.
            const bool masterOn = masterPower != nullptr && masterPower->load() >= 0.5f;
            const bool bankOn = masterOn && bankPower != nullptr && bankPower->load() >= 0.5f;
            // Gate processing uses SEQ 1's clock and is bypassed in OFF mode.
            const bool gateOn = gateModeValue != nullptr && juce::roundToInt(gateModeValue->load()) != 3;
            const auto displaySteps = processor.getSequencerDisplaySteps(bankIndex);
            const int active = bankOn ? displaySteps.sequence : -1;
            if (! bankOn)
                graphics.beginTransparencyLayer(0.48f);

            std::array<float, transform::sequencer::stepCount> values {};
            float patternMinimum = 1.0f;
            float patternMaximum = 0.0f;
            for (int step = 0; step < transform::sequencer::stepCount; ++step)
            {
                const auto index = static_cast<size_t>(step);
                values[index] = steps[index] != nullptr
                    ? steps[index]->convertFrom0to1(steps[index]->getValue())
                    : 1.0f;
                patternMinimum = juce::jmin(patternMinimum, values[index]);
                patternMaximum = juce::jmax(patternMaximum, values[index]);
            }
            const float peakValue = peak != nullptr ? peak->load() : 0.0f;
            const float moveValue = move != nullptr ? move->load() : 0.0f;
            for (auto& value : values)
                value = transform::sequencer::applyDepthOffset(
                    value, patternMinimum, patternMaximum,
                    peakValue, moveValue, isBipolar);

            const auto displayedMagnitude = [isBipolar](float canonical)
            {
                return isBipolar ? juce::jlimit(0.0f, 1.0f, canonical)
                    : juce::jlimit(0.0f, 1.0f, 2.0f * canonical - 1.0f);
            };
            const auto displayY = [graph, isBipolar, isNegative,
                                   &displayedMagnitude](float canonical)
            {
                const float displayed = displayedMagnitude(canonical);
                if (isBipolar)
                    return graph.getBottom() - graph.getHeight() * displayed;
                return isNegative ? graph.getY()
                                      + graph.getHeight() * displayed
                                  : graph.getBottom()
                                      - graph.getHeight() * displayed;
            };
            if (isBipolar)
            {
                graphics.setColour(accent.withAlpha(0.22f));
                graphics.drawHorizontalLine(
                    juce::roundToInt(graph.getCentreY()), graph.getX(),
                    graph.getRight());
            }

            graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            for (int step = 0; step < transform::sequencer::stepCount; ++step)
            {
                const float x = graph.getX() + columnWidth * step;
                const auto cell = juce::Rectangle<float>(
                    x, graph.getY(), columnWidth, graph.getHeight());
                if ((step / 4) % 2 != 0)
                {
                    graphics.setColour(templateTheme::ink(*this, juce::Colour(0x0dffffff)));
                    graphics.fillRect(cell);
                }
                if (step == active)
                {
                    graphics.setColour(accent.withAlpha(0.22f));
                    graphics.fillRect(cell);
                }
                const float displayed = displayedMagnitude(
                    values[static_cast<size_t>(step)]);
                graphics.setColour(accent.withAlpha(
                    step == active ? 0.95f : 0.68f));
                if (isBipolar)
                {
                    const float y = graph.getBottom()
                                  - graph.getHeight() * displayed;
                    graphics.fillRect(x + 1.0f,
                        juce::jmin(y, graph.getCentreY()),
                        juce::jmax(1.0f, columnWidth - 2.0f),
                        std::abs(y - graph.getCentreY()));
                }
                else
                {
                    const float y = displayY(values[static_cast<size_t>(step)]);
                    graphics.fillRect(x + 1.0f,
                        isNegative ? graph.getY() : y,
                        juce::jmax(1.0f, columnWidth - 2.0f),
                        juce::jmax(0.0f, graph.getHeight() * displayed));
                }
                graphics.setColour(templateTheme::ink(*this, juce::Colour(0x553b4650)));
                graphics.drawVerticalLine(juce::roundToInt(x + columnWidth),
                                           graph.getY(), graph.getBottom());
            }

            const float attackValue = juce::jlimit(
                0.0f, 1.0f, attack != nullptr ? attack->load() : 0.0f);
            const float releaseValue = juce::jlimit(
                0.0f, 1.0f, release != nullptr ? release->load() : 0.0f);
            juce::Path envelope;
            constexpr int pointsPerStep = 16;
            for (int step = 0; step < transform::sequencer::stepCount; ++step)
            {
                const int previous = (step - 1
                    + transform::sequencer::stepCount)
                    % transform::sequencer::stepCount;
                for (int point = 0; point <= pointsPerStep; ++point)
                {
                    const float position = static_cast<float>(point)
                                         / static_cast<float>(pointsPerStep);
                    const float value = transform::sequencer::transition(
                        values[static_cast<size_t>(previous)],
                        values[static_cast<size_t>(step)], position,
                        attackValue, releaseValue);
                    const float x = graph.getX() + columnWidth
                        * (static_cast<float>(step) + position);
                    const float y = displayY(value);
                    if (step == 0 && point == 0)
                        envelope.startNewSubPath(x, y);
                    else
                        envelope.lineTo(x, y);
                }
            }
            graphics.setColour(templateTheme::ink(*this, juce::Colour(0xb0000000)));
            graphics.strokePath(envelope, juce::PathStrokeType(3.2f));
            graphics.setColour(accent.brighter(0.50f));
            graphics.strokePath(envelope, juce::PathStrokeType(1.35f));
            for (int step = 0; step < transform::sequencer::stepCount; ++step)
            {
                if (step >= first && step <= last)
                    continue;
                const float x = graph.getX() + columnWidth * step;
                graphics.setColour(templateTheme::ink(*this, juce::Colour(0xb0101419)));
                graphics.fillRect(x, graph.getY(), columnWidth,
                                  graph.getHeight());
            }
            graphics.setColour(accent.withAlpha(0.72f));
            graphics.drawRoundedRectangle(graph, 4.0f, 1.1f);
            if (! bankOn)
                graphics.endTransparencyLayer();
            graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            graphics.setColour(bankOn ? templateTheme::ink(*this, knobLabelColour)
                                      : sequencerDisabledText(*this));
            for (int step = 0; step < transform::sequencer::stepCount; step += 4)
                graphics.drawText(juce::String(step + 1),
                    juce::roundToInt(graph.getX() + columnWidth * step), 0,
                    juce::roundToInt(columnWidth * 4.0f), 12,
                    juce::Justification::centredLeft);

            if (! gateOn)
                graphics.beginTransparencyLayer(0.48f);
            const auto gateColour = processor.sequencerColour(0);
            const int gateActive = gateOn ? displaySteps.gate : -1;
            const int gateFirst = juce::jlimit(0, 30, juce::roundToInt(processor.parameters.getRawParameterValue("sequencerStart")->load()) - 1);
            const int gateLast = juce::jlimit(gateFirst + 1, 31, juce::roundToInt(processor.parameters.getRawParameterValue("sequencerEnd")->load()) - 1);
            const auto gateRow = gateBounds();
            const float gateColumnWidth = gateRow.getWidth()
                                        / transform::sequencer::stepCount;
            for (int step = 0; step < transform::sequencer::stepCount; ++step)
            {
                const auto index = static_cast<size_t>(step);
                const float x = gateRow.getX() + gateColumnWidth * step;
                const auto cell = juce::Rectangle<float>(
                    x + 1.0f, gateRow.getY(),
                    juce::jmax(1.0f, gateColumnWidth - 2.0f),
                    gateRow.getHeight());
                const auto mode = gateSteps[index] != nullptr
                    ? transform::sequencer::gateStepModeFromChoice(
                        gateSteps[index]->convertFrom0to1(
                            gateSteps[index]->getValue()))
                    : transform::sequencer::GateStepMode::rest;
                const auto cellAccent = gateColour.withAlpha(
                    step == gateActive ? 0.95f : 0.72f);

                graphics.setColour(templateTheme::ink(*this, juce::Colour(0xff111820)));
                graphics.fillRoundedRectangle(cell, 2.0f);
                if (mode == transform::sequencer::GateStepMode::shortStep)
                {
                    auto fill = cell.reduced(2.0f);
                    fill.setWidth(fill.getWidth() * 0.5f);
                    graphics.setColour(cellAccent);
                    graphics.fillRoundedRectangle(fill, 1.5f);
                }
                else if (mode == transform::sequencer::GateStepMode::longStep
                         || mode == transform::sequencer::GateStepMode::rest)
                {
                    graphics.setColour(cellAccent);
                    graphics.fillRoundedRectangle(cell.reduced(2.0f), 1.5f);
                    if (mode == transform::sequencer::GateStepMode::rest)
                    {
                        const auto centre = cell.getCentre();
                        const float halfWidth = cell.getWidth() * 0.22f;
                        const float halfHeight = cell.getHeight() * 0.19f;
                        juce::Path arrow;
                        arrow.startNewSubPath(centre.x - halfWidth, centre.y);
                        arrow.lineTo(centre.x + halfWidth, centre.y);
                        arrow.startNewSubPath(centre.x + halfWidth, centre.y);
                        arrow.lineTo(centre.x + halfWidth - halfHeight,
                                     centre.y - halfHeight);
                        arrow.startNewSubPath(centre.x + halfWidth, centre.y);
                        arrow.lineTo(centre.x + halfWidth - halfHeight,
                                     centre.y + halfHeight);
                        graphics.setColour(templateTheme::ink(*this, juce::Colour(0xff10151a))
                                               .withAlpha(0.88f));
                        graphics.strokePath(
                            arrow, juce::PathStrokeType(1.25f));
                    }
                }

                graphics.setColour(
                    mode == transform::sequencer::GateStepMode::off
                        ? templateTheme::ink(*this, knobTrackColour) : cellAccent.brighter(0.18f));
                graphics.drawRoundedRectangle(
                    cell, 2.0f, step == gateActive ? 1.4f : 0.8f);
                if (step < gateFirst || step > gateLast)
                {
                    graphics.setColour(templateTheme::ink(*this, juce::Colour(0xb0101419)));
                    graphics.fillRoundedRectangle(cell, 2.0f);
                }
            }
            if (! gateOn)
                graphics.endTransparencyLayer();
        }

        void mouseDown(const juce::MouseEvent& event) override
        {
            if (event.mods.isPopupMenu())
            {
                if (gateBounds().contains(event.position))
                    showGateMenu();
                else
                    showPatternMenu();
                return;
            }
            lastEditedCell = -1;
            fineStepIndex = -1;
            editingGateRow = gateBounds().contains(event.position);
            if (editingGateRow)
            {
                cycleGateMode(event.position);
                return;
            }
            const auto graph = graphBounds();
            if (event.mods.isShiftDown() && graph.contains(event.position))
            {
                const int step = stepAt(event.position, graph);
                if (auto* parameter = steps[static_cast<std::size_t>(step)])
                {
                    fineStepIndex = step;
                    fineStepAnchor = event.position;
                    fineStepStart = parameter->convertFrom0to1(parameter->getValue());
                    updateStepHelp(event.position);
                }
                return;
            }
            editAt(event.position);
        }

        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (editingGateRow)
                return;
            if (fineStepIndex >= 0)
            {
                // Relative precision edit of the selected step, without an
                // absolute jump on mouse-down or editing neighbouring steps.
                const float height = juce::jmax(1.0f, graphBounds().getHeight());
                const float direction = polarityMode == 2 ? -1.0f : 1.0f;
                const float span = polarityMode == 1 ? 1.0f : 0.5f;
                const float minimum = polarityMode == 1 ? 0.0f : 0.5f;
                const float delta = direction * span * 0.2f
                    * (fineStepAnchor.y - event.position.y) / height;
                setParameterActualValue(steps[static_cast<std::size_t>(fineStepIndex)],
                    juce::jlimit(minimum, 1.0f, fineStepStart + delta));
                updateStepHelp(fineStepAnchor);
                repaint();
                return;
            }
            editAt(event.position);
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            lastEditedCell = -1;
            fineStepIndex = -1;
            editingGateRow = false;
        }

        void mouseEnter(const juce::MouseEvent& event) override
        {
            updateStepHelp(event.position);
        }

        void mouseMove(const juce::MouseEvent& event) override
        {
            updateStepHelp(event.position);
        }

        void mouseWheelMove(const juce::MouseEvent& event,
                            const juce::MouseWheelDetails& wheel) override
        {
            const auto graph = graphBounds();
            if (! graph.contains(event.position) || wheel.deltaY == 0.0f)
                return;
            const int step = stepAt(event.position, graph);
            auto* parameter = steps[static_cast<std::size_t>(step)];
            if (parameter == nullptr) return;
            const float minimum = polarityMode == 1 ? 0.0f : 0.5f;
            // Wheel movement follows the visible bar edge in every polarity.
            const float direction = polarityMode == 2 ? -1.0f : 1.0f;
            const float delta = direction * (wheel.deltaY > 0.0f ? 1.0f : -1.0f)
                * (event.mods.isShiftDown() ? 0.005f : 0.025f);
            const float value = parameter->convertFrom0to1(parameter->getValue());
            setParameterActualValue(parameter, juce::jlimit(minimum, 1.0f, value + delta));
            updateStepHelp(event.position);
            repaint();
        }

        void nudge(int direction)
        {
            processor.nudgeSequencerPattern(false, direction, bankIndex);
            repaint();
        }

        void nudgeGates(int direction)
        {
            processor.nudgeSequencerPattern(true, direction);
            repaint();
        }

        std::function<void()> onSaveRequested;

    private:
        static int stepAt(juce::Point<float> position, juce::Rectangle<float> graph)
        {
            return juce::jlimit(0, transform::sequencer::stepCount - 1,
                static_cast<int>(std::floor((position.x - graph.getX()) / graph.getWidth()
                    * transform::sequencer::stepCount)));
        }

        void updateStepHelp(juce::Point<float> position)
        {
            const auto graph = graphBounds();
            juce::String description("Click or drag vertically to set the sequencer steps; scroll to adjust; hold Shift before dragging or scrolling for fine adjustment");
            if (graph.contains(position))
            {
                const int step = stepAt(position, graph);
                if (auto* parameter = steps[static_cast<std::size_t>(step)])
                {
                    const float canonical = parameter->convertFrom0to1(parameter->getValue());
                    const float value = polarityMode == 1 ? (2.0f * canonical - 1.0f)
                        : juce::jmax(0.0f, 2.0f * canonical - 1.0f) * (polarityMode == 2 ? -1.0f : 1.0f);
                    description += " | Step " + juce::String(step + 1) + ": " + juce::String(value * 100.0f, 1) + "%";
                }
            }
            setTooltip(description);
            if (stepHelp != nullptr) stepHelp(parameterHelp("Steps", description));
        }

        juce::Rectangle<float> graphBounds() const
        {
            const auto gate = gateBounds();
            auto graph = getLocalBounds().toFloat().reduced(5.0f)
                .withTrimmedTop(12.0f);
            graph.setBottom(gate.getY() - 4.0f);
            return graph;
        }

        juce::Rectangle<float> gateBounds() const
        {
            const auto inner = getLocalBounds().toFloat().reduced(5.0f);
            const float columnWidth = inner.getWidth()
                                    / transform::sequencer::stepCount;
            const float height = juce::jmax(
                8.0f, std::floor(columnWidth * 0.60f));
            return { inner.getX(), inner.getBottom() - height,
                     inner.getWidth(), height };
        }

        void cycleGateMode(juce::Point<float> position)
        {
            const auto row = gateBounds();
            const int step = juce::jlimit(
                0, transform::sequencer::stepCount - 1,
                static_cast<int>(std::floor(
                    (position.x - row.getX()) / row.getWidth()
                        * transform::sequencer::stepCount)));
            auto* parameter = gateSteps[static_cast<size_t>(step)];
            if (parameter == nullptr)
                return;
            const int current = static_cast<int>(
                transform::sequencer::gateStepModeFromChoice(
                    parameter->convertFrom0to1(parameter->getValue())));
            const int next = (current + 1)
                % (static_cast<int>(
                    transform::sequencer::GateStepMode::rest) + 1);
            setParameterActualValue(parameter, static_cast<float>(next));
            repaint();
        }

        void editAt(juce::Point<float> position)
        {
            const auto graph = graphBounds();
            if (! graph.contains(position))
                return;
            const float column = (position.x - graph.getX()) / graph.getWidth()
                               * transform::sequencer::stepCount;
            const int step = juce::jlimit(0,
                transform::sequencer::stepCount - 1,
                static_cast<int>(std::floor(column)));
            const bool isBipolar = polarityMode == 1;
            const bool isNegative = polarityMode == 2;
            const float displayed = isBipolar
                ? juce::jlimit(0.0f, 1.0f,
                    (graph.getBottom() - position.y) / graph.getHeight())
                : juce::jlimit(0.0f, 1.0f,
                    (isNegative ? position.y - graph.getY()
                                : graph.getBottom() - position.y)
                        / graph.getHeight());
            const float canonical = isBipolar
                ? displayed : 0.5f + 0.5f * displayed;
            setParameterActualValue(steps[static_cast<size_t>(step)],
                                    canonical);
            lastEditedCell = step;
            updateStepHelp(position);
            repaint();
        }

        void showPatternMenu()
        {
            compactPopupLookAndFeel.setPopupBorderColour(
                sharedPopupLookAndFeel.getPopupBorderColour());
            juce::PopupMenu menu;
            menu.setLookAndFeel(&compactPopupLookAndFeel);
            menu.addItem(1, "Zero");
            menu.addItem(2, "Max");
            menu.addItem(3, "Min");
            menu.addItem(4, "Random");
            menu.addSeparator();
            menu.addItem(5, "Reset");
            menu.addItem(6, "Save Sequence...");
            menu.addSeparator();
            menu.addItem(7, "Copy");
            menu.addItem(8, "Paste", clipboardValid);
            const juce::Component::SafePointer<StepGrid> safeThis(this);
            menu.showMenuAsync(
                juce::PopupMenu::Options()
                    .withTargetComponent(this)
                    .withMinimumWidth(128)
                    .withStandardItemHeight(20),
                [safeThis](int result)
                {
                    if (safeThis == nullptr || result == 0)
                        return;
                    auto& grid = *safeThis;
                    const bool isBipolar = grid.polarityMode == 1;
                    if (result >= 1 && result <= 4)
                    {
                        juce::Random random;
                        for (auto* parameter : grid.steps)
                        {
                            const float value = result == 1 ? 0.5f
                                : result == 2 ? 1.0f
                                : result == 3 ? (isBipolar ? 0.0f : 0.5f)
                                : (isBipolar ? random.nextFloat()
                                             : 0.5f
                                                 + 0.5f * random.nextFloat());
                            setParameterActualValue(parameter, value);
                        }
                    }
                    else if (result == 5)
                    {
                        for (int step = 0;
                             step < transform::sequencer::stepCount; ++step)
                        {
                            auto* parameter = grid.steps[static_cast<size_t>(step)];
                            const auto saved = grid.processor.getSavedParameterValue(
                                transform::sequencer::stepParameterId(step, grid.bankIndex));
                            const float value = saved.has_value()
                                ? *saved
                                : parameter->convertFrom0to1(
                                      parameter->getDefaultValue());
                            setParameterActualValue(parameter, value);
                        }
                    }
                    else if (result == 6
                             && grid.onSaveRequested != nullptr)
                    {
                        grid.onSaveRequested();
                    }
                    else if (result == 7)
                    {
                        for (size_t index = 0; index < grid.steps.size(); ++index)
                            clipboard[index]
                                = grid.steps[index]->convertFrom0to1(
                                    grid.steps[index]->getValue());
                        clipboardValid = true;
                    }
                    else if (result == 8 && clipboardValid)
                    {
                        for (size_t index = 0; index < grid.steps.size(); ++index)
                            setParameterActualValue(grid.steps[index],
                                                    clipboard[index]);
                    }
                    grid.repaint();
                });
        }

        void showGateMenu()
        {
            compactPopupLookAndFeel.setPopupBorderColour(
                sharedPopupLookAndFeel.getPopupBorderColour());
            juce::PopupMenu menu;
            menu.setLookAndFeel(&compactPopupLookAndFeel);
            menu.addItem(1, "Short");
            menu.addItem(2, "Long");
            menu.addItem(3, "Rest");
            menu.addItem(4, "Off");
            menu.addItem(5, "Random");
            menu.addSeparator();
            menu.addItem(6, "Reset");
            menu.addSeparator();
            menu.addItem(7, "Copy");
            menu.addItem(8, "Paste", gateClipboardValid);
            const juce::Component::SafePointer<StepGrid> safeThis(this);
            menu.showMenuAsync(
                juce::PopupMenu::Options()
                    .withTargetComponent(this)
                    .withMinimumWidth(128)
                    .withStandardItemHeight(20),
                [safeThis](int result)
                {
                    if (safeThis == nullptr || result == 0)
                        return;
                    auto& grid = *safeThis;
                    if (result >= 1 && result <= 4)
                    {
                        const std::array<transform::sequencer::GateStepMode, 4>
                            modes
                            {
                                transform::sequencer::GateStepMode::shortStep,
                                transform::sequencer::GateStepMode::longStep,
                                transform::sequencer::GateStepMode::rest,
                                transform::sequencer::GateStepMode::off
                            };
                        const auto mode = modes[static_cast<size_t>(result - 1)];
                        for (auto* parameter : grid.gateSteps)
                            setParameterActualValue(
                                parameter, static_cast<float>(mode));
                    }
                    else if (result == 5)
                    {
                        juce::Random random;
                        for (auto* parameter : grid.gateSteps)
                            setParameterActualValue(parameter,
                                static_cast<float>(random.nextInt(4)));
                    }
                    else if (result == 6)
                    {
                        for (int step = 0;
                             step < transform::sequencer::stepCount; ++step)
                        {
                            auto* parameter = grid.gateSteps[
                                static_cast<size_t>(step)];
                            const auto saved = grid.processor
                                .getSavedParameterValue(
                                    transform::sequencer::gateStepParameterId(
                                        step));
                            const float value = saved.has_value()
                                ? *saved
                                : parameter->convertFrom0to1(
                                      parameter->getDefaultValue());
                            setParameterActualValue(parameter, value);
                        }
                    }
                    else if (result == 7)
                    {
                        for (size_t index = 0;
                             index < grid.gateSteps.size(); ++index)
                            gateClipboard[index] = grid.gateSteps[index]
                                ->convertFrom0to1(
                                    grid.gateSteps[index]->getValue());
                        gateClipboardValid = true;
                    }
                    else if (result == 8 && gateClipboardValid)
                    {
                        for (size_t index = 0;
                             index < grid.gateSteps.size(); ++index)
                            setParameterActualValue(grid.gateSteps[index],
                                                    gateClipboard[index]);
                    }
                    grid.repaint();
                });
        }

        TransformAudioProcessor& processor;
        const int bankIndex;
        LookAndFeel& sharedPopupLookAndFeel;
        LookAndFeel& compactPopupLookAndFeel;
        std::function<void(const juce::String&)> stepHelp;
        std::array<juce::RangedAudioParameter*,
                   transform::sequencer::stepCount> steps {};
        std::array<juce::RangedAudioParameter*,
                   transform::sequencer::stepCount> gateSteps {};
        std::atomic<float>* masterPower = nullptr;
        std::atomic<float>* bankPower = nullptr;
        std::atomic<float>* gateModeValue = nullptr;
        std::atomic<float>* start = nullptr;
        std::atomic<float>* end = nullptr;
        std::atomic<float>* peak = nullptr;
        std::atomic<float>* move = nullptr;
        std::atomic<float>* attack = nullptr;
        std::atomic<float>* release = nullptr;
        juce::Colour accent { controlAccentColour };
        int polarityMode = 0;
        int lastEditedCell = -1;
        int fineStepIndex = -1;
        juce::Point<float> fineStepAnchor;
        float fineStepStart = 0.5f;
        bool editingGateRow = false;
        inline static std::array<float,
                                 transform::sequencer::stepCount> clipboard {};
        inline static bool clipboardValid = false;
        inline static std::array<float,
                                 transform::sequencer::stepCount>
            gateClipboard {};
        inline static bool gateClipboardValid = false;
    };

    class TargetList final : public juce::Component,
                             public juce::DragAndDropTarget,
                             public juce::SettableTooltipClient
    {
    public:
        TargetList(TransformAudioProcessor& audioProcessor,
                   std::function<void(const juce::String&)> helpCallback,
                   std::function<juce::Colour()> themeAccentProvider, int bank)
            : processor(audioProcessor), bankIndex(bank), showHelp(std::move(helpCallback)),
              getThemeAccent(std::move(themeAccentProvider))
        {
            for (int slot = 0; slot < transform::sequencer::targetSlotCount;
                 ++slot)
            {
                choices[static_cast<size_t>(slot)]
                    = processor.parameters.getParameter(
                        choiceId(slot));
                enabled[static_cast<size_t>(slot)]
                    = processor.parameters.getParameter(
                        enabledId(slot));
                depths[static_cast<size_t>(slot)]
                    = processor.parameters.getParameter(
                        depthId(slot));
                phases[static_cast<size_t>(slot)]
                    = isEnv() ? nullptr : processor.parameters.getParameter(
                        transform::sequencer::targetPhaseParameterId(slot, bankIndex));
            }
            setName("Targets");
            setTooltip(isEnv()?"Drop an effect parameter here. Bipolar target Depth.":"Drop a parameter label here. Left dial: Depth; right dial: Phase.");
        }

        void visitMidiTargetDials(const std::function<void(juce::Component&, const juce::String&, juce::Rectangle<int>, bool)>& visit)
        {
            const auto slots = assignedSlots();
            for (int row = 0; row < visibleRowCount() && row + firstVisibleRow < static_cast<int>(slots.size()); ++row)
            {
                const int slot = slots[static_cast<std::size_t>(row + firstVisibleRow)];
                visit(*this, depthId(slot), dialBounds(row, false), true);
                if(isEnv()) visit(*this,enabledId(slot), {8,26+row*rowHeight,6,6},true);
                if (!isEnv()) visit(*this, transform::sequencer::targetPhaseParameterId(slot, bankIndex), dialBounds(row, true), true);
            }
        }

        bool isInterestedInDragSource(const SourceDetails& details) override
        {
            const auto description = details.description.toString();
            if (!description.startsWith(sequencerTargetDragPrefix)) return false;
            const int choice=transform::sequencer::targetChoiceForParameter(description.fromFirstOccurrenceOf(sequencerTargetDragPrefix,false,false));
            return isEnv() ? transform::sequencer::isEnvelopeDestination(choice) : choice>0;
        }

        void itemDragEnter(const SourceDetails&) override
        {
            dragOver = true;
            repaint();
        }

        void itemDragExit(const SourceDetails&) override
        {
            dragOver = false;
            repaint();
        }

        ~TargetList() override
        {
            closingTargetList = true;
            if(draggedDialParameter!=nullptr) draggedDialParameter->endChangeGesture();
            if (targetDialog != nullptr)
            {
                targetDialog->exitModalState(0);
                targetDialog->setLookAndFeel(nullptr);
                targetDialog.reset();
            }
        }

        void itemDropped(const SourceDetails& details) override
        {
            dragOver = false;
            repaint();
            if (targetDialog != nullptr) return;
            const int requested = transform::sequencer::targetChoiceForParameter(
                details.description.toString().fromFirstOccurrenceOf(
                    sequencerTargetDragPrefix, false, false));
            if (isEnv())
            {
                if (!processor.isEnvelopeTargetAssigned(requested) && !processor.addEnvelopeTarget(requested))
                    showTargetNotice("Envelope destination unavailable or all 16 slots are occupied.");
                repaint(); return;
            }
            using dca::targetOwnership::DropKind;
            const auto plan = processor.planSequencerTargetDrop(requested, bankIndex);
            switch (plan.kind)
            {
                case DropKind::unchanged: return;
                case DropKind::full:
                    showTargetNotice("SEQ " + juce::String(bankIndex + 1)
                        + " has no free target slots. No target assignments were changed.");
                    return;
                case DropKind::move: confirmTargetMove(requested, plan.source); return;
                case DropKind::add:
                    if (!processor.commitSequencerTargetDrop(requested, bankIndex, plan.source))
                        showTargetNotice("The target assignments changed. Please drop the parameter again.");
                    repaint();
                    return;
                default:
                    if (requested > 0) showTargetNotice("The target assignments are invalid. No target was changed.");
                    return;
            }
        }

        void paint(juce::Graphics& graphics) override
        {
            const bool bankDimmed = sequencerDimmed(*this);
            const auto dimInk = [bankDimmed](juce::Colour colour)
            { return bankDimmed ? colour.withMultipliedAlpha(sequencerDisabledOpacity) : colour; };
            graphics.setColour(dimInk(templateTheme::ink(*this, juce::Colour(0xff10151a))));
            graphics.fillRoundedRectangle(getLocalBounds().toFloat(), 5.0f);
            graphics.setColour(dimInk(dragOver
                ? listColour().brighter(0.25f)
                : listColour().withAlpha(0.65f)));
            graphics.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f),
                                           5.0f, dragOver ? 2.0f : 1.0f);
            graphics.setColour(bankDimmed ? sequencerDisabledText(*this) : templateTheme::ink(*this, knobLabelColour));
            graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            graphics.drawText(isEnv() ? "ENV TARGETS" : "TARGETS", 5, 3, getWidth() - 10, 14,
                              juce::Justification::centred);
            graphics.setColour(dimInk(templateTheme::ink(*this, knobIndicatorColour)));
            graphics.setFont(juce::FontOptions(12.5f, juce::Font::bold));
            if (!isEnv()) graphics.drawText("!!!", randomButtonBounds(),
                              juce::Justification::centred, false);
            const auto slots = assignedSlots();
            const auto depthColour = getThemeAccent();
            if (slots.empty())
            {
                graphics.setColour(bankDimmed ? sequencerDisabledText(*this) : templateTheme::ink(*this, knobLabelColour).darker(0.25f));
                graphics.setFont(juce::FontOptions(10.5f));
                graphics.drawFittedText("DROP PARAMETER LABELS HERE",
                    8, 28, getWidth() - 16, getHeight() - 36,
                    juce::Justification::centred, 2);
                return;
            }
            const int visibleRows = juce::jmax(1, (getHeight() - 20) / rowHeight);
            const int maximumFirst = juce::jmax(
                0, static_cast<int>(slots.size()) - visibleRows);
            firstVisibleRow = juce::jlimit(0, maximumFirst, firstVisibleRow);
            for (int visibleRow = 0;
                 visibleRow < visibleRows
                    && firstVisibleRow + visibleRow
                        < static_cast<int>(slots.size());
                 ++visibleRow)
            {
                const int slot = slots[static_cast<size_t>(
                    firstVisibleRow + visibleRow)];
                const int y = 20 + visibleRow * rowHeight;
                const bool isEnabled = enabledForSlot(slot);
                graphics.setColour(dimInk(isEnabled
                                             ? listColour().withAlpha(0.18f)
                                             : templateTheme::ink(*this, juce::Colour(0xff171c21))));
                graphics.fillRoundedRectangle(4.0f, static_cast<float>(y),
                    static_cast<float>(getWidth() - 8),
                    static_cast<float>(rowHeight - 2), 2.5f);
                graphics.setColour(dimInk(isEnabled ? listColour()
                                             : templateTheme::ink(*this, knobTrackColour)));
                graphics.fillEllipse(8.0f, static_cast<float>(y + 6), 6.0f, 6.0f);

                const float rowAlpha = isEnabled ? 1.0f : 0.42f;
                for (const bool phaseDial : { false, true })
                {
                    if (isEnv() && phaseDial) continue;
                    const auto knob = dialBounds(visibleRow, phaseDial).toFloat();
                    graphics.setColour(dimInk(templateTheme::ink(*this, juce::Colour(0xff090c0f)).withMultipliedAlpha(
                        rowAlpha)));
                    graphics.fillEllipse(knob);
                    graphics.setColour(dimInk(depthColour.withAlpha(
                        0.42f * rowAlpha)));
                    graphics.drawEllipse(knob.reduced(0.5f), 1.0f);
                    const float amount = dialValue(slot, phaseDial);
                    if (isEnv() ? std::abs(amount-0.5f)>0.0001f : amount > 0.0001f)
                    {
                        constexpr float startAngle =
                            juce::MathConstants<float>::pi * 1.20f;
                        constexpr float arcLength =
                            juce::MathConstants<float>::pi * 1.60f;
                        juce::Path arc;
                        const auto arcBounds = knob.reduced(2.5f);
                        arc.addCentredArc(
                            arcBounds.getCentreX(), arcBounds.getCentreY(),
                            arcBounds.getWidth() * 0.5f,
                            arcBounds.getHeight() * 0.5f, 0.0f,
                            isEnv()?startAngle+arcLength*juce::jmin(0.5f,amount):startAngle,
                            startAngle + arcLength * (isEnv()?juce::jmax(0.5f,amount):amount), true);
                        graphics.setColour(dimInk(depthColour.withAlpha(
                            0.90f * rowAlpha)));
                        graphics.strokePath(
                            arc, juce::PathStrokeType(
                                1.7f, juce::PathStrokeType::curved,
                                juce::PathStrokeType::rounded));
                    }

                }
                graphics.setColour(bankDimmed ? sequencerDisabledText(*this)
                    : (isEnabled ? templateTheme::ink(*this, knobValueColour)
                                 : templateTheme::ink(*this, knobLabelColour).darker(0.35f)));
                graphics.setFont(juce::FontOptions(10.5f,
                    isEnabled ? juce::Font::bold : juce::Font::plain));
                graphics.drawFittedText(transform::sequencer::targetName(choiceForSlot(slot)),
                    isEnv()?38:58, y + 1, getWidth() - (isEnv()?61:81),
                    rowHeight - 4, juce::Justification::centredLeft, 1);
                graphics.setColour(dimInk(templateTheme::ink(*this, knobLabelColour)));
                const float closeX = static_cast<float>(getWidth() - 12);
                const float closeY = static_cast<float>(y)
                                   + 0.5f * static_cast<float>(rowHeight - 2);
                graphics.drawLine(closeX - 3.0f, closeY - 3.0f,
                                  closeX + 3.0f, closeY + 3.0f, 1.25f);
                graphics.drawLine(closeX + 3.0f, closeY - 3.0f,
                                  closeX - 3.0f, closeY + 3.0f, 1.25f);
            }
            if (canScrollUp())
            {
                graphics.setColour(dimInk(listColour()));
                const auto bounds = scrollUpBounds().toFloat();
                const auto centre = bounds.getCentre();
                graphics.drawLine(centre.x - 4.0f, centre.y + 2.0f,
                                  centre.x, centre.y - 2.0f, 1.6f);
                graphics.drawLine(centre.x, centre.y - 2.0f,
                                  centre.x + 4.0f, centre.y + 2.0f, 1.6f);
            }
            if (canScrollDown())
            {
                graphics.setColour(dimInk(listColour()));
                const auto bounds = scrollDownBounds().toFloat();
                const auto centre = bounds.getCentre();
                graphics.drawLine(centre.x - 4.0f, centre.y - 2.0f,
                                  centre.x, centre.y + 2.0f, 1.6f);
                graphics.drawLine(centre.x, centre.y + 2.0f,
                                  centre.x + 4.0f, centre.y - 2.0f, 1.6f);
            }
        }

        void mouseDown(const juce::MouseEvent& event) override
        {
            if (event.mods.isMiddleButtonDown())
            {
                resetDial(event, true);
                return;
            }
            if (!event.mods.isLeftButtonDown()) return;
            if (!isEnv() && randomButtonBounds().contains(event.getPosition()))
            {
                randomiseTargets();
                return;
            }
            if (canScrollUp() && scrollUpBounds().contains(event.getPosition()))
            {
                --firstVisibleRow;
                repaint();
                return;
            }
            if (canScrollDown()
                && scrollDownBounds().contains(event.getPosition()))
            {
                ++firstVisibleRow;
                repaint();
                return;
            }
            if (event.y < 20)
                return;
            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const auto slots = assignedSlots();
            if (! juce::isPositiveAndBelow(row,
                                           static_cast<int>(slots.size())))
                return;
            const int slot = slots[static_cast<size_t>(row)];
            const int visibleRow = row - firstVisibleRow;
            const int dial = dialAt(visibleRow, event.getPosition());
            if (dial >= 0)
            {
                draggingPhase = dial == 1;
                draggedDialParameter = dialParameter(slot, draggingPhase);
                if (draggedDialParameter != nullptr)
                {
                    dragStartDialValue = dialValue(slot, draggingPhase);
                    dragStartY = event.y;
                    dialDragSensitivity = event.mods.isShiftDown() ? 600.0f : 120.0f;
                    draggedDialParameter->beginChangeGesture();
                }
            }
            else if (dialBounds(visibleRow, false).contains(event.getPosition())
                     || (!isEnv() && dialBounds(visibleRow, true).contains(event.getPosition())))
                return; // Empty corners are neither the knob nor the target row.
            else if (event.x >= getWidth() - 24)
                { if (isEnv()) processor.removeEnvelopeTarget(slot); else processor.removeSequencerTarget(bankIndex, slot); }
            else
                setParameterActualValue(enabled[static_cast<size_t>(slot)],
                                        enabledForSlot(slot) ? 0.0f : 1.0f);
            repaint();
        }

        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (draggedDialParameter == nullptr)
                return;

            float value = juce::jlimit(
                0.0f, 1.0f,
                dragStartDialValue
                    + static_cast<float>(dragStartY - event.y) / dialDragSensitivity);
            if (isEnv())
                value=static_cast<float>(dca::centreDetent::snap(value,0.5,
                    draggedDialParameter->getValue(),value,0.5,
                    dialDragSensitivity>120?dca::centreDetent::Interaction::fineDrag:dca::centreDetent::Interaction::drag));
            draggedDialParameter->setValueNotifyingHost(
                draggedDialParameter->convertTo0to1(value));
            setDialTooltip(draggedDialParameter->convertFrom0to1(draggedDialParameter->getValue()), draggingPhase);
            repaint();
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            if (draggedDialParameter != nullptr)
            {
                draggedDialParameter->endChangeGesture();
                draggedDialParameter = nullptr;
            }
        }

        void mouseDoubleClick(const juce::MouseEvent& event) override
        {
            if (event.mods.isLeftButtonDown() && !event.mods.isMiddleButtonDown() && !event.mods.isRightButtonDown())
                resetDial(event, false);
        }

        void resetDial(const juce::MouseEvent& event, bool init)
        {
            if (! isEnabled())
                return;
            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const auto slots = assignedSlots();
            if (event.y < 20
                || ! juce::isPositiveAndBelow(
                    row, static_cast<int>(slots.size())))
                return;

            const int visibleRow = row - firstVisibleRow;
            const int dial = dialAt(visibleRow, event.getPosition());
            if (dial < 0)
                return;
            const bool phaseDial = dial == 1;
            const int slot = slots[static_cast<size_t>(row)];
            auto* parameter = dialParameter(slot, phaseDial);
            if (parameter == nullptr)
                return;
            if (draggedDialParameter != nullptr)
            {
                draggedDialParameter->endChangeGesture();
                draggedDialParameter = nullptr;
            }
            const auto saved = init ? std::optional<float>{}
                : processor.getSavedParameterValue(phaseDial
                    ? transform::sequencer::targetPhaseParameterId(slot, bankIndex)
                    : depthId(slot));
            const float value = saved.value_or(parameter->convertFrom0to1(parameter->getDefaultValue()));
            setParameterActualValue(parameter, value);
            setDialTooltip(parameter->convertFrom0to1(
                parameter->getValue()), phaseDial);
            repaint();
        }

        void mouseMove(const juce::MouseEvent& event) override
        {
            if (!isEnv() && randomButtonBounds().contains(event.getPosition()))
            {
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
                const auto tooltip =
                    "Randomise target assignments, enabled states and individual Depths";
                setName("Randomise Targets");
                setTooltip(tooltip);
                if (showHelp != nullptr)
                    showHelp(parameterHelp("Randomise Targets", tooltip));
                return;
            }
            if ((canScrollUp()
                    && scrollUpBounds().contains(event.getPosition()))
                || (canScrollDown()
                    && scrollDownBounds().contains(event.getPosition())))
            {
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
                const bool upwards = scrollUpBounds().contains(
                    event.getPosition());
                const auto tooltip = upwards ? "Show earlier targets"
                                             : "Show later targets";
                setName("Targets");
                setTooltip(tooltip);
                if (showHelp != nullptr)
                    showHelp(parameterHelp("Targets", tooltip));
                return;
            }

            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const auto slots = assignedSlots();
            const int visibleRow = row - firstVisibleRow;
            if (event.y >= 20
                && juce::isPositiveAndBelow(
                    row, static_cast<int>(slots.size()))
                && dialAt(visibleRow, event.getPosition()) >= 0)
            {
                setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
                const bool phaseDial = dialAt(visibleRow, event.getPosition()) == 1;
                setDialTooltip(dialValue(slots[static_cast<size_t>(row)], phaseDial), phaseDial);
            }
            else
            {
                setMouseCursor(juce::MouseCursor::NormalCursor);
                setName("Targets");
                setTooltip(isEnv()?"Drop an effect parameter here. Bipolar target Depth.":"Drop a parameter label here. Left dial: Depth; right dial: Phase.");
                if (showHelp != nullptr)
                    showHelp(parameterHelp("Targets", getTooltip()));
            }
        }

        void mouseWheelMove(const juce::MouseEvent& event,
                            const juce::MouseWheelDetails& wheel) override
        {
            const auto slots = assignedSlots();
            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const int visibleRow = row - firstVisibleRow;
            if (event.y >= 20
                && juce::isPositiveAndBelow(
                    row, static_cast<int>(slots.size()))
                && dialAt(visibleRow, event.getPosition()) >= 0)
            {
                const bool phaseDial = dialAt(visibleRow, event.getPosition()) == 1;
                auto* parameter = dialParameter(slots[static_cast<size_t>(row)], phaseDial);
                if (parameter != nullptr)
                {
                    float value = juce::jlimit(
                        0.0f, 1.0f,
                        parameter->convertFrom0to1(parameter->getValue())
                            + wheel.deltaY * (event.mods.isShiftDown() ? 0.024f : 0.12f));
                    if (isEnv()) value=static_cast<float>(dca::centreDetent::snap(value,0.5,
                        parameter->getValue(),value,0.5,dca::centreDetent::Interaction::wheel));
                    parameter->beginChangeGesture();
                    parameter->setValueNotifyingHost(
                        parameter->convertTo0to1(value));
                    parameter->endChangeGesture();
                    setDialTooltip(parameter->convertFrom0to1(parameter->getValue()), phaseDial);
                    repaint();
                }
                return;
            }

            const int visibleRows = juce::jmax(1, (getHeight() - 20) / rowHeight);
            const int maximumFirst = juce::jmax(
                0, static_cast<int>(slots.size()) - visibleRows);
            firstVisibleRow = juce::jlimit(
                0, maximumFirst,
                firstVisibleRow + (wheel.deltaY > 0.0f ? -1 : 1));
            repaint();
        }

    private:
        bool isEnv() const noexcept { return bankIndex == transform::sequencer::envBank; }
        juce::Colour listColour() const noexcept { return isEnv()?processor.envelopeColour():processor.sequencerColour(bankIndex); }
        juce::String choiceId(int slot) const { return isEnv()?transform::sequencer::envTargetId(slot):transform::sequencer::targetParameterId(slot,bankIndex); }
        juce::String depthId(int slot) const { return isEnv()?transform::sequencer::envTargetDepthId(slot):transform::sequencer::targetDepthParameterId(slot,bankIndex); }
        juce::String enabledId(int slot) const { return isEnv()?transform::sequencer::envTargetEnabledId(slot):transform::sequencer::targetEnabledParameterId(slot,bankIndex); }

        void showTargetNotice(const juce::String& message)
        {
            openTargetDialog(isEnv()?"Envelope Targets":"Sequencer Targets", message, -1, {});
        }

        void confirmTargetMove(int choice, dca::targetOwnership::Location source)
        {
            const auto from = "SEQ " + juce::String(source.bank + 1);
            const auto to = "SEQ " + juce::String(bankIndex + 1);
            openTargetDialog("Move sequencer target?",
                transform::sequencer::targetName(choice) + " is already assigned to " + from
                    + ".\n\nWould you like to move it to " + to + "?", choice, source);
        }

        void openTargetDialog(const juce::String& title, const juce::String& message,
                              int choice, dca::targetOwnership::Location source)
        {
            if (closingTargetList || targetDialog != nullptr) return;
            // Anchor the dialog to the entire plugin GUI, not the TARGETS list.
            auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>();
            auto* anchor = editor != nullptr ? static_cast<juce::Component*>(editor)
                                             : getTopLevelComponent();
            targetDialog = std::make_unique<juce::AlertWindow>(title, message,
                juce::AlertWindow::WarningIcon, anchor);
            targetDialog->setLookAndFeel(&getLookAndFeel());
            if (choice > 0)
            {
                targetDialog->addButton("Keep in SEQ " + juce::String(source.bank + 1), 0,
                    juce::KeyPress(juce::KeyPress::escapeKey, 0, 0),
                    juce::KeyPress(juce::KeyPress::returnKey, 0, 0));
                targetDialog->addButton("Move to SEQ " + juce::String(bankIndex + 1), 1);
            }
            else
                targetDialog->addButton("OK", 0, juce::KeyPress(juce::KeyPress::escapeKey, 0, 0),
                    juce::KeyPress(juce::KeyPress::returnKey, 0, 0));
            // Centre after the message and buttons have established the final size.
            targetDialog->centreAroundComponent(anchor, targetDialog->getWidth(),
                                               targetDialog->getHeight());
            const juce::Component::SafePointer<TargetList> safeThis(this);
            targetDialog->enterModalState(true, juce::ModalCallbackFunction::create(
                [safeThis, choice, source](int result)
                {
                    auto* list = safeThis.getComponent();
                    if (list == nullptr || list->closingTargetList || list->targetDialog == nullptr) return;
                    list->targetDialog->setLookAndFeel(nullptr);
                    list->targetDialog.reset();
                    if (result == 1 && choice > 0)
                    {
                        if (!list->processor.commitSequencerTargetDrop(choice, list->bankIndex, source))
                            list->showTargetNotice("The target assignments changed or the destination is full. No target was moved.");
                        list->repaint();
                    }
                }), false);
        }

        void randomiseTargets()
        {
            processor.randomiseSequencerTargets(bankIndex);
            firstVisibleRow = 0;
            repaint();
            if (showHelp != nullptr)
                showHelp("RANDOMISE TARGETS\nTarget assignments, enabled states and individual Depths were randomised using unassigned parameters.");
        }

        juce::Rectangle<int> randomButtonBounds() const
        {
            return { 0, 2, 24, 16 };
        }

        int choiceForSlot(int slot) const
        {
            auto* parameter = choices[static_cast<size_t>(slot)];
            return parameter != nullptr ? juce::roundToInt(
                parameter->convertFrom0to1(parameter->getValue())) : 0;
        }

        bool enabledForSlot(int slot) const
        {
            auto* parameter = enabled[static_cast<size_t>(slot)];
            return parameter != nullptr
                && parameter->convertFrom0to1(parameter->getValue()) >= 0.5f;
        }

        juce::RangedAudioParameter* dialParameter(int slot, bool phaseDial) const
        {
            return phaseDial ? phases[static_cast<size_t>(slot)] : depths[static_cast<size_t>(slot)];
        }

        float dialValue(int slot, bool phaseDial) const
        {
            auto* parameter = dialParameter(slot, phaseDial);
            return parameter != nullptr
                ? juce::jlimit(0.0f, 1.0f, parameter->convertFrom0to1(parameter->getValue()))
                : (phaseDial ? 0.0f : 1.0f);
        }

        juce::Rectangle<int> dialBounds(int visibleRow, bool phaseDial) const
        {
            return { phaseDial ? 38 : 18, 21 + visibleRow * rowHeight, 16, 16 };
        }

        int dialAt(int visibleRow, juce::Point<int> pos) const
        {
            for (const bool phaseDial : { false, true })
            {
                if (isEnv() && phaseDial) continue;
                const auto delta = pos.toFloat() - dialBounds(visibleRow, phaseDial).toFloat().getCentre();
                if (delta.x * delta.x + delta.y * delta.y <= 64.0f)
                    return phaseDial ? 1 : 0;
            }
            return -1;
        }

        void setDialTooltip(float value, bool phaseDial)
        {
            const auto name = phaseDial ? "Target Phase" : "Target Depth";
            const auto tooltip = phaseDial
                ? "Shift this target's position in the sequence ("
                    + juce::String(juce::roundToInt(value * 360.0f)) + juce::String::fromUTF8("\xc2\xb0") + ")"
                : "Modulation amount (" + juce::String(juce::roundToInt(isEnv()?value*200.0f-100.0f:value*100.0f)) + "%)";
            setName(name);
            setTooltip(tooltip);
            if (showHelp != nullptr)
                showHelp(parameterHelp(name, tooltip));
        }

        std::vector<int> assignedSlots() const
        {
            std::vector<int> result;
            for (int slot = 0; slot < transform::sequencer::targetSlotCount;
                 ++slot)
                if (choiceForSlot(slot) > 0)
                    result.push_back(slot);
            return result;
        }

        int visibleRowCount() const
        {
            return juce::jmax(1, (getHeight() - 20) / rowHeight);
        }

        bool canScrollUp() const
        {
            return firstVisibleRow > 0;
        }

        bool canScrollDown() const
        {
            return firstVisibleRow + visibleRowCount()
                < static_cast<int>(assignedSlots().size());
        }

        juce::Rectangle<int> scrollUpBounds() const
        {
            return { getWidth() - 22, 1, 20, 18 };
        }

        juce::Rectangle<int> scrollDownBounds() const
        {
            return { getWidth() - 22, getHeight() - 14, 20, 13 };
        }

        TransformAudioProcessor& processor;
        const int bankIndex;
        std::function<void(const juce::String&)> showHelp;
        std::function<juce::Colour()> getThemeAccent;
        std::array<juce::RangedAudioParameter*,
                   transform::sequencer::targetSlotCount> choices {};
        std::array<juce::RangedAudioParameter*,
                   transform::sequencer::targetSlotCount> enabled {};
        std::array<juce::RangedAudioParameter*,
                   transform::sequencer::targetSlotCount> depths {}, phases {};
        bool draggingPhase = false;
        juce::RangedAudioParameter* draggedDialParameter = nullptr;
        float dragStartDialValue = 1.0f;
        int dragStartY = 0;
        float dialDragSensitivity = 120.0f;
        bool dragOver = false;
        bool closingTargetList = false;
        std::unique_ptr<juce::AlertWindow> targetDialog;
        int firstVisibleRow = 0;
        static constexpr int rowHeight = 20;
    };

    class EnvelopeGraph final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit EnvelopeGraph(TransformAudioProcessor& p):processor(p)
        {
            setName("Envelope display");
            setTooltip("Detector input and smoothed envelope over the last 1.28 seconds (read only)");
            setMouseCursor(juce::MouseCursor::NormalCursor);
        }
        void refresh()
        {
            const auto next = processor.envelopeDisplay();
            const bool active = processor.isEnvelopeEffective();
            const bool missing = processor.isEnvelopeExternalSelected() && !processor.isEnvelopeExternalAvailable();
            if (next == history && active == displayedActive && missing == displayedMissing) return;
            history = next;
            displayedActive = active;
            displayedMissing = missing;
            repaint();
        }
        void paint(juce::Graphics& g) override
        {
            auto area=getLocalBounds().toFloat().reduced(1.0f);
            const auto& palette=processor.componentPalette();
            g.setColour(templateTheme::colour(palette,templateTheme::gridBackground));
            g.fillRoundedRectangle(area,4.0f);
            g.setColour(templateTheme::colour(palette,templateTheme::gridLine).withAlpha(0.55f));
            for(int i=1;i<4;++i) g.drawHorizontalLine(juce::roundToInt(area.getY()+area.getHeight()*i/4.0f),area.getX(),area.getRight());
            for(bool smooth:{false,true})
            {
                juce::Path path;
                for(size_t i=0;i<history.size();++i)
                {
                    const auto word=history[i];
                    const float v=static_cast<float>(smooth?(word&65535u):(word>>16))/65535.0f;
                    const float x=area.getX()+area.getWidth()*static_cast<float>(i)/static_cast<float>(history.size()-1);
                    const float y=area.getBottom()-1.0f-v*(area.getHeight()-2.0f);
                    if(i==0) path.startNewSubPath(x,y); else path.lineTo(x,y);
                }
                g.setColour(templateTheme::colour(palette,smooth?templateTheme::envelopeTrace:templateTheme::envelopeInput));
                g.strokePath(path,juce::PathStrokeType(smooth?1.5f:1.0f));
            }
            if (!displayedActive)
            {
                g.setFont(juce::FontOptions(10.5f));
                g.setColour(templateTheme::colour(palette,templateTheme::text));
                g.drawText(displayedMissing?"NO SIDECHAIN INPUT":"ENV OFF",
                    getLocalBounds(),juce::Justification::centred);
            }
        }
    private:
        TransformAudioProcessor& processor;
        std::array<std::uint32_t, transform::envelope::historySize> history {};
        bool displayedActive = false, displayedMissing = false;
    };

    SequencerPanel(TransformAudioProcessor& audioProcessor,
                   LookAndFeel& sharedLookAndFeel,
                   std::function<void(juce::Graphics&, juce::Rectangle<float>)> surroundPainter,
                   std::function<void(const juce::String&)> helpCallback,
                   std::function<juce::Colour()> themeAccentProvider, int bank)
        : processor(audioProcessor), bankIndex(bank),
          paintSurround(std::move(surroundPainter)),
          showHelp(std::move(helpCallback)),
          grid(audioProcessor, sharedLookAndFeel, patternMenuLookAndFeel, showHelp, bankIndex),
          targets(audioProcessor, showHelp, themeAccentProvider, bankIndex),
          envTargets(audioProcessor, showHelp, std::move(themeAccentProvider), transform::sequencer::envBank),
          envGraph(audioProcessor)
    {
        setLookAndFeel(&sharedLookAndFeel);
        patternMenuLookAndFeel.setThemePalette(sharedLookAndFeel.getThemePalette());
        addMouseListener(this, true);
        addAndMakeVisible(grid);
        addAndMakeVisible(targets);
        addChildComponent(envTargets);
        addChildComponent(envGraph);
        // ENV view selection is independent of the shared ENV power parameter.
        dca::compactRadio::configure(envViewButton);
        envViewButton.getProperties().set("sequencerBankSelector", true);
        envViewButton.setButtonText("ENV");
        envViewButton.setName("Envelope");
        envViewButton.setTooltip("Show the envelope follower; sequencers and Gate continue running");
        envViewButton.setClickingTogglesState(false);
        envViewButton.onClick=[this] { if(onEnvViewChanged) onEnvViewChanged(!envView); };
        addAndMakeVisible(envViewButton);
        envPowerButton.setName("Envelope Power");
        envPowerButton.setTooltip("Enable the signal-driven envelope follower");
        envPowerButton.setClickingTogglesState(true);
        envPowerButton.getProperties().set("statusLedOnly",true);
        envPowerButton.getProperties().set("ledDiameter",8.0f);
        envPowerButton.getProperties().set("sequencerBankPower",true);
        envPowerButton.getProperties().set("activeColour",powerLedColour.toString());
        envPowerButton.getProperties().set("midiLearnId","envEnabled");
        envPowerButton.getProperties().set("envDragId","envEnabled");
        addAndMakeVisible(envPowerButton);
        envPowerAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters,"envEnabled",envPowerButton);
        envSource.setName("Envelope Source");
        envSource.setTooltip("Detect the main input (INT) or external sidechain (EXT)");
        envSource.setClickingTogglesState(true);
        envSource.setButtonText("INT");
        envSource.getProperties().set("standardTextButton",true);
        envSource.getProperties().set("yellowActive",true);
        envSource.getProperties().set("midiLearnId","envExternal");
        envSource.getProperties().set("envDragId","envExternal");
        addChildComponent(envSource);
        envSourceAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters,"envExternal",envSource);
        const std::array<const char*,6> envCaption {"SENS","ATT","REL","HP","LP","DEPTH"};
        const std::array<const char*,6> envNames {"Envelope Sensitivity","Envelope Attack","Envelope Release","Envelope Detection High-Pass","Envelope Detection Low-Pass","Envelope Depth"};
        const std::array<const char*,6> envHelp {"Adjust the detector input level",
            "Time for the envelope to rise","Time for the envelope to fall",
            "Remove low frequency detector content; 20 Hz bypasses",
            "Remove high frequency detector content; 20 kHz bypasses",
            "Bipolar overall modulation strength"};
        for(size_t i=0;i<envKnobs.size();++i)
        {
            const juce::String id=envIds[i];
            auto& k=envKnobs[i]; auto& label=envLabels[i];
            auto* param=processor.parameters.getParameter(id);
            const auto range=param->getNormalisableRange();
            configureKnob(k,range.start,range.end,range.interval);
            k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,59,18);
            k.setName(envNames[i]); k.setTooltip(envHelp[i]);
            label.setName(envNames[i]); label.setText(envCaption[i],juce::dontSendNotification);
            label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::FontOptions(10.5f,juce::Font::bold));
            label.fixedCaptionWidth=true;
            label.parameterIdProvider=[id]{return id;};
            label.setTooltip(envHelp[i]);
            addChildComponent(k); addChildComponent(label);
            envAttachments[i]=makeSliderAttachment(id,k);
            if (i==3 || i==4)
            {
                k.textFromValueFunction=[](double v) { return v>=1000 ? juce::String(v/1000.0, v>=10000?1:2)+" kHz" : juce::String(v,0)+" Hz"; };
                k.valueFromTextFunction=[](const juce::String& text) { return static_cast<double>(text.getFloatValue())*(text.containsIgnoreCase("kHz")?1000.0:1.0); };
                k.updateText();
            }
            configureSavedReset(k,id);
        }
        setEnvView(false);
        for (int choice = 0; choice < 3; ++choice)
        {
            auto& button = bankButtons[static_cast<size_t>(choice)];
            dca::compactRadio::configure(button);
            button.getProperties().set("sequencerBankSelector", true);
            button.setButtonText("SEQ " + juce::String(choice + 1));
            button.setName("Sequencer " + juce::String(choice + 1));
            button.setTooltip("Select the sequencer to edit; enabled sequencers run together");
            button.setClickingTogglesState(false);
            button.setToggleState(choice == bankIndex, juce::dontSendNotification);
            button.onClick = [this, choice] { if (onBankSelected != nullptr) onBankSelected(choice); };
            addAndMakeVisible(button);

            auto& power = bankPowerButtons[static_cast<size_t>(choice)];
            power.setButtonText({});
            power.setName("Sequencer " + juce::String(choice + 1) + " Power");
            power.setTooltip("Enable or disable modulation for sequencer " + juce::String(choice + 1));
            power.setClickingTogglesState(true);
            power.getProperties().set("statusLedOnly", true);
            power.getProperties().set("sequencerBankPower", true);
            power.getProperties().set("activeColour", powerLedColour.toString());
            power.getProperties().set("midiLearnId", transform::sequencer::bankId("sequencerEnabled", choice));
            addAndMakeVisible(power);
        }
        const std::array<juce::Component*, 37> components
        {{ &hostSync, &bipolarButton,
           &animateButton, &gateModeButtons[0], &gateModeButtons[1],
           &gateModeButtons[2], &gateModeButtons[3],
           &waveformBox, &userSequenceBox, &directionBox, &directionModeBox,
           &rateSlider, &startSlider, &endSlider, &attackSlider,
           &releaseSlider, &peakSlider, &moveSlider,
           &startLabel, &endLabel, &attackLabel, &releaseLabel,
           &peakLabel, &moveLabel, &shortGateLabel, &longGateLabel,
           &nudgeLeft, &nudgeRight, &gateNudgeLeft, &gateNudgeRight,
           &rangeLinkButton,
           &shortGateSlider, &longGateSlider, &gateAttackSlider, &gateReleaseSlider,
           &gateAttackLabel, &gateReleaseLabel }};
        for (auto* component : components)
            addAndMakeVisible(component);

        waveformBox.getProperties().set("midiLearnId", transform::sequencer::bankId("sequencerWaveform", bankIndex));
        userSequenceBox.getProperties().set("midiLearnId", transform::sequencer::bankId("sequencerUserSequence", bankIndex));
        directionBox.getProperties().set("midiLearnId", transform::sequencer::bankId("sequencerDirection", bankIndex));
        directionModeBox.getProperties().set("midiLearnId", transform::sequencer::bankId("sequencerDirectionMode", bankIndex));
        hostSync.getProperties().set("midiLearnId", transform::sequencer::bankId("sequencerHostSync", bankIndex));
        rangeLinkButton.getProperties().set("midiLearnId", transform::sequencer::bankId("sequencerRangeLink", bankIndex));
        hostSync.setButtonText("HOST SYNC");
        bipolarButton.setButtonText("UNIPOLAR +");
        animateButton.setButtonText("ANIMATE");
        hostSync.setName("Host Sync");
        bipolarButton.setName("Sequencer Polarity");
        animateButton.setName("Animate");
        waveformBox.setName("Waveform");
        userSequenceBox.setName("User Sequence");
        directionBox.setName("Direction");
        directionModeBox.setName("Direction Mode");
        directionModeBox.setTooltip("Direction Mode: Normal runs continuously; Played runs from the start while MIDI notes are held; Step advances once per MIDI phrase or chord. Env Played runs while the envelope is active; Env Step advances once per envelope trigger (50% on, 45% rearm).");
        rateSlider.setName("Rate");
        startSlider.setName("Start");
        endSlider.setName("End");
        rangeLinkButton.setName("Start / End Link");
        attackSlider.setName("SQ ATT");
        releaseSlider.setName("SQ REL");
        peakSlider.setName("Depth");
        moveSlider.setName("Offset");
        shortGateSlider.setName("Short");
        longGateSlider.setName("Long");
        gateAttackSlider.setName("GT ATT");
        gateReleaseSlider.setName("GT REL");
        grid.setName("Steps");
        targets.setName("Targets");
        for (auto* button : { &hostSync, &bipolarButton,
                              &animateButton })
        {
            button->setClickingTogglesState(true);
            button->setColour(juce::ToggleButton::textColourId,
                              knobLabelColour);
            button->getProperties().set("activeColour",
                                        controlAccentColour.toString());
            button->getProperties().set("sequencerLabelStyle", true);
        }
        hostSync.getProperties().set("activeColour",
                                     juce::Colour(0xffffad42).toString());
        bipolarButton.setClickingTogglesState(false);
        bipolarButton.setToggleState(true, juce::dontSendNotification);
        for (auto* button : { &hostSync, &animateButton, &bipolarButton })
            button->getProperties().set("smallSequencerLed", true);
        const std::array<juce::String, 4> gateModeNames { "INPUT", "EFFECT", "OUTPUT", "OFF" };
        for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
        {
            auto& button = gateModeButtons[i];
            button.setButtonText(gateModeNames[i]);
            button.setName("Gate Mode: " + gateModeNames[i]);
            dca::compactRadio::configure(button);
            button.setClickingTogglesState(false);
            button.getProperties().set("midiLearnId", "sequencerGateMode");
        }
        nudgeLeft.getProperties().set("midiLearnId", transform::sequencer::bankId("sequencerStepNudge", bankIndex));
        nudgeRight.getProperties().set("midiLearnId", transform::sequencer::bankId("sequencerStepNudge", bankIndex));
        gateNudgeLeft.getProperties().set("midiLearnId", "sequencerGateNudge");
        gateNudgeRight.getProperties().set("midiLearnId", "sequencerGateNudge");
        nudgeLeft.setName("Nudge pattern left");
        nudgeRight.setName("Nudge pattern right");
        gateNudgeLeft.setName("Nudge Gates left");
        gateNudgeRight.setName("Nudge Gates right");
        for (auto* button : { &nudgeLeft, &nudgeRight,
                              &gateNudgeLeft, &gateNudgeRight })
            button->setClickingTogglesState(false);
        nudgeLeft.getProperties().set("presetArrowDirection", -1);
        nudgeRight.getProperties().set("presetArrowDirection", 1);
        gateNudgeLeft.getProperties().set("presetArrowDirection", -1);
        gateNudgeRight.getProperties().set("presetArrowDirection", 1);
        for (auto* button : { &nudgeLeft, &nudgeRight,
                              &gateNudgeLeft, &gateNudgeRight })
            button->getProperties().set("compactPresetArrow", true);
        rangeLinkButton.setButtonText({});
        rangeLinkButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        rangeLinkButton.setClickingTogglesState(true);
        rangeLinkButton.getProperties().set("rangeLinkIcon", true);
        rangeLinkButton.getProperties().set("yellowActive", true);
        rangeLinkButton.getProperties().set("compactRangeLink", true);
        rangeLinkButton.getProperties().set("activeColour",
                                             controlAccentColour.toString());
        nudgeLeft.onClick = [this] { grid.nudge(-1); };
        nudgeRight.onClick = [this] { grid.nudge(1); };
        gateNudgeLeft.onClick = [this] { grid.nudgeGates(-1); };
        gateNudgeRight.onClick = [this] { grid.nudgeGates(1); };

        hostSync.setTooltip("Synchronise the sequencer clock to the host tempo");
        bipolarButton.setTooltip(
            "Cycle target movement between Unipolar +, Bipolar and Unipolar -");
        animateButton.setTooltip(
            "Animate assigned controls without changing their stored values");
        animateButton.onClick = [this]
        {
            updateAnimatedControls();
            if (onAnimateChanged != nullptr)
                onAnimateChanged();
        };
        waveformBox.setTooltip("Replace the steps with a generated waveform");
        userSequenceBox.setTooltip("Load a saved user sequence");
        rateSlider.setTooltip("Set the sequencer rate");
        startSlider.setTooltip("Set the first step in the playback range");
        rangeLinkButton.setTooltip("Link Start and End so the range moves without changing length");
        endSlider.setTooltip("Set the last step in the playback range");
        directionBox.setTooltip("Direction: Choose how the sequence traverses its selected range (Forward, Reverse, Bounce, Random or Once). Once plays one pass; Step + Once holds the last step.");
        attackSlider.setTooltip("Smooth the rising edge between sequence steps");
        releaseSlider.setTooltip("Smooth the falling edge between sequence steps");
        peakSlider.setTooltip("Move all steps toward neutral or full scale; 0% restores the original curve");
        moveSlider.setTooltip("Offset the complete sequence up or down");
        nudgeLeft.setTooltip("Move the step values one position left");
        nudgeRight.setTooltip("Move the step values one position right");
        gateNudgeLeft.setTooltip("Move the Gate states one position left");
        gateNudgeRight.setTooltip("Move the Gate states one position right");
        shortGateSlider.setTooltip(
            "Set how much of a step remains open in Short Gate mode");
        longGateSlider.setTooltip(
            "Set how much of a step remains open in Long Gate mode");
        gateAttackSlider.setTooltip("Smooth the opening edge of each Gate pulse; 0 ms opens instantly");
        gateReleaseSlider.setTooltip("Smooth the closing edge of each Gate pulse; 0 ms closes instantly");
        gateModeButtons[0].setTooltip("Gate the input signal before the effect");
        gateModeButtons[1].setTooltip("Gate the effect signal only");
        gateModeButtons[2].setTooltip("Gate the complete output signal");
        gateModeButtons[3].setTooltip("Bypass Gate processing");

        // These headings are painted, so give them invisible help hit areas
        // with the same descriptions as their corresponding controls.
        const std::array<juce::Component*, 1> headingControls
        {{ &rateSlider }};
        for (size_t i = 0; i < headingControls.size(); ++i)
        {
            auto& heading = headingHelpAreas[i];
            auto* control = headingControls[i];
            heading.setName(control->getName());
            if (auto* tooltip = dynamic_cast<juce::TooltipClient*>(control))
                heading.setTooltip(tooltip->getTooltip());
            heading.setInterceptsMouseClicks(true, false);
            addAndMakeVisible(heading);
        }

        const auto configureTargetLabel = [](ParameterDragLabel& label,
                                             const juce::String& text,
                                             const juce::String& parameterId)
        {
            label.setText(text, juce::dontSendNotification);
            label.setName(text);
            label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::Font(juce::FontOptions(
                10.5f, juce::Font::bold)));
            label.setColour(juce::Label::textColourId, knobLabelColour);
            label.setInterceptsMouseClicks(true, false);
            label.parameterIdProvider = [parameterId] { return parameterId; };
            label.setTooltip("Drag " + text
                             + " onto a sequencer target slot");
        };
        configureTargetLabel(startLabel, "START", transform::sequencer::bankId("sequencerStart", bankIndex));
        configureTargetLabel(endLabel, "END", transform::sequencer::bankId("sequencerEnd", bankIndex));
        configureTargetLabel(attackLabel, "SQ ATT", transform::sequencer::bankId("sequencerAttack", bankIndex));
        configureTargetLabel(releaseLabel, "SQ REL", transform::sequencer::bankId("sequencerRelease", bankIndex));
        configureTargetLabel(peakLabel, "DEPTH", transform::sequencer::bankId("sequencerPeak", bankIndex));
        configureTargetLabel(moveLabel, "OFFSET", transform::sequencer::bankId("sequencerMove", bankIndex));
        configureTargetLabel(shortGateLabel, "SHORT",
                             "sequencerGateShortLength");
        configureTargetLabel(longGateLabel, "LONG",
                             "sequencerGateLongLength");
        configureTargetLabel(gateAttackLabel, "GT ATT", "sequencerGateAttack");
        configureTargetLabel(gateReleaseLabel, "GT REL", "sequencerGateRelease");
        gateAttackLabel.setTooltip(gateAttackSlider.getTooltip());
        gateReleaseLabel.setTooltip(gateReleaseSlider.getTooltip());
        startLabel.setTooltip(startSlider.getTooltip());
        endLabel.setTooltip(endSlider.getTooltip());
        attackLabel.setTooltip(attackSlider.getTooltip());
        releaseLabel.setTooltip(releaseSlider.getTooltip());
        peakLabel.setTooltip(peakSlider.getTooltip());
        moveLabel.setTooltip(moveSlider.getTooltip());
        shortGateLabel.setTooltip(shortGateSlider.getTooltip());
        longGateLabel.setTooltip(longGateSlider.getTooltip());

        waveformBox.addItem("Saw", 1);
        waveformBox.addItem("Saw Double", 2);
        waveformBox.addItem("Saw Down", 3);
        waveformBox.addItem("Saw Down Double", 4);
        waveformBox.addItem("Sine", 5);
        waveformBox.addItem("Sine Double", 6);
        waveformBox.addItem("Triangle", 7);
        waveformBox.addItem("Triangle Double", 8);
        waveformBox.addItem("Pulse 25", 9);
        waveformBox.addItem("Pulse 25 Double", 10);
        waveformBox.addItem("Square", 11);
        waveformBox.addItem("Square Double", 12);
        waveformBox.addItem("Pulse 75", 13);
        waveformBox.addItem("Pulse 75 Double", 14);
        waveformBox.setTextWhenNothingSelected("WAVEFORM");
        waveformBox.onChange = [this]
        {
            processor.selectWaveform(waveformBox.getSelectedItemIndex(), true, bankIndex);
            displayedWaveform = processor.getSelectedWaveform(bankIndex);
            grid.repaint();
        };
        displayedWaveform = processor.getSelectedWaveform(bankIndex);
        waveformBox.setSelectedItemIndex(displayedWaveform, juce::dontSendNotification);

        directionBox.addItem("Bounce", 2);
        directionBox.addItem("Forward", 1);
        directionBox.addItem("Once", 6);
        directionModeBox.addItem("Env Played", 2);
        directionModeBox.addItem("Env Step", 3);
        directionModeBox.addItem("Normal", 1);
        directionModeBox.addItem("Played", 4);
        directionModeBox.addItem("Step", 5);
        directionBox.addItem("Random", 5);
        directionBox.addItem("Reverse", 3);
        const std::array<juce::ComboBox*, 4> sequenceBoxes { &waveformBox, &userSequenceBox, &directionBox, &directionModeBox };
        for (auto* box : sequenceBoxes)
        {
            box->setJustificationType(juce::Justification::centred);
            box->setColour(juce::ComboBox::backgroundColourId,
                           juce::Colour(0xff19151f));
            box->setColour(juce::ComboBox::textColourId, knobValueColour);
            box->setColour(juce::ComboBox::outlineColourId, knobTrackColour);
            box->setColour(juce::ComboBox::arrowColourId,
                           knobIndicatorColour);
            box->setScrollWheelEnabled(true);
            box->getProperties().set("compactClosedCombo", true);
        }
        directionAttachment = std::make_unique<dca::SortedChoiceAttachment>(
            *processor.parameters.getParameter(transform::sequencer::bankId("sequencerDirection", bankIndex)), directionBox, 4, 1);
        directionModeAttachment = std::make_unique<dca::SortedChoiceAttachment>(
            *processor.parameters.getParameter(transform::sequencer::bankId("sequencerDirectionMode", bankIndex)), directionModeBox);
        hostSyncAttachment = std::make_unique<
            juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.parameters, transform::sequencer::bankId("sequencerHostSync", bankIndex), hostSync);
        for (int choice = 0; choice < 3; ++choice)
        {
            const auto index = static_cast<size_t>(choice);
            bankPowerAttachments[index] = std::make_unique<
                juce::AudioProcessorValueTreeState::ButtonAttachment>(
                    processor.parameters, transform::sequencer::bankId("sequencerEnabled", choice), bankPowerButtons[index]);
        }
        bankPowerButtons[static_cast<size_t>(bankIndex)].onStateChange = [this]
        {
            updateSequencerControlEnablement();
        };
        updateSequencerControlEnablement();
        auto* bipolarParameter = processor.parameters.getParameter(
            transform::sequencer::bankId("sequencerBipolar", bankIndex));
        auto* negativeParameter = processor.parameters.getParameter(
            transform::sequencer::bankId("sequencerUnipolarNegative", bankIndex));
        jassert(bipolarParameter != nullptr && negativeParameter != nullptr);
        if (bipolarParameter != nullptr && negativeParameter != nullptr)
        {
            bipolarModeAttachment = std::make_unique<juce::ParameterAttachment>(
                *bipolarParameter,
                [this](float)
                {
                    if (! updatingPolarityParameters)
                        syncPolarityFromParameters();
                }, nullptr);
            negativeModeAttachment = std::make_unique<juce::ParameterAttachment>(
                *negativeParameter,
                [this](float)
                {
                    if (! updatingPolarityParameters)
                        syncPolarityFromParameters();
                }, nullptr);
            bipolarButton.onClick = [this] { cyclePolarityMode(); };
            bipolarModeAttachment->sendInitialUpdate();
            negativeModeAttachment->sendInitialUpdate();
            syncPolarityFromParameters();
        }
        rangeLinkAttachment = std::make_unique<
            juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.parameters, transform::sequencer::bankId("sequencerRangeLink", bankIndex), rangeLinkButton);
        if (auto* gateModeParameter = processor.parameters.getParameter(
                "sequencerGateMode"))
        {
            gateModeAttachment = std::make_unique<juce::ParameterAttachment>(
                *gateModeParameter,
                [this](float)
                {
                    if (! updatingGateModeParameter)
                        syncGateModeFromParameter();
                }, nullptr);
            for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
                gateModeButtons[i].onClick = [this, i] { selectGateMode(static_cast<int>(i)); };
            gateModeAttachment->sendInitialUpdate();
            syncGateModeFromParameter();
        }

        configureKnob(rateSlider, 0.0, 13.0, 1.0);
        configureKnob(startSlider, 1.0, 31.0, 1.0);
        configureKnob(endSlider, 2.0, 32.0, 1.0);
        configureKnob(attackSlider, 0.0, 1.0, 0.001);
        configureKnob(releaseSlider, 0.0, 1.0, 0.001);
        attackSlider.textFromValueFunction
            = releaseSlider.textFromValueFunction
            = [](double value)
            {
                return juce::String(juce::roundToInt(value * 100.0)) + "%";
            };
        attackSlider.valueFromTextFunction
            = releaseSlider.valueFromTextFunction
            = [](const juce::String& text)
            {
                const double entered = text.getDoubleValue();
                return juce::jlimit(0.0, 1.0,
                                    entered > 1.0 || text.containsChar('%')
                                        ? entered * 0.01 : entered);
            };
        attackSlider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 52, 14);
        releaseSlider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 52, 14);
        configureKnob(shortGateSlider, 0.10, 0.60, 0.01);
        configureKnob(longGateSlider, 0.65, 0.95, 0.01);
        shortGateSlider.setDoubleClickReturnValue(true, 0.50);
        longGateSlider.setDoubleClickReturnValue(true, 0.90);
        for (auto* slider : { &gateAttackSlider, &gateReleaseSlider })
        {
            configureKnob(*slider, 0.0, 100.0, 0.1);
            slider->setDoubleClickReturnValue(true, 2.0);
            slider->textFromValueFunction = [](double value)
            {
                return juce::String(value, std::abs(value - std::round(value)) < 0.0001 ? 0 : 1) + "ms";
            };
            slider->valueFromTextFunction = [](const juce::String& text) { return text.getDoubleValue(); };
        }
        configureKnob(peakSlider, -1.0, 1.0, 0.001);
        configureKnob(moveSlider, -1.0, 1.0, 0.001);
        peakSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 14);
        moveSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 14);
        peakSlider.setScrollWheelEnabled(true);
        moveSlider.setScrollWheelEnabled(true);
        peakSlider.setDoubleClickReturnValue(true, 0.0);
        rateAttachment = makeSliderAttachment(transform::sequencer::bankId("sequencerRate", bankIndex), rateSlider);
        startAttachment = makeSliderAttachment(transform::sequencer::bankId("sequencerStart", bankIndex), startSlider);
        endAttachment = makeSliderAttachment(transform::sequencer::bankId("sequencerEnd", bankIndex), endSlider);
        attackAttachment = makeSliderAttachment(transform::sequencer::bankId("sequencerAttack", bankIndex), attackSlider);
        releaseAttachment = makeSliderAttachment(transform::sequencer::bankId("sequencerRelease", bankIndex), releaseSlider);
        peakAttachment = makeSliderAttachment(transform::sequencer::bankId("sequencerPeak", bankIndex), peakSlider);
        moveAttachment = makeSliderAttachment(transform::sequencer::bankId("sequencerMove", bankIndex), moveSlider);
        shortGateAttachment = makeSliderAttachment(
            "sequencerGateShortLength", shortGateSlider);
        longGateAttachment = makeSliderAttachment(
            "sequencerGateLongLength", longGateSlider);
        configureSavedReset(rateSlider, transform::sequencer::bankId("sequencerRate", bankIndex));
        configureSavedReset(startSlider, transform::sequencer::bankId("sequencerStart", bankIndex));
        configureSavedReset(endSlider, transform::sequencer::bankId("sequencerEnd", bankIndex));
        configureSavedReset(attackSlider, transform::sequencer::bankId("sequencerAttack", bankIndex));
        configureSavedReset(releaseSlider, transform::sequencer::bankId("sequencerRelease", bankIndex));
        configureSavedReset(peakSlider, transform::sequencer::bankId("sequencerPeak", bankIndex));
        configureSavedReset(moveSlider, transform::sequencer::bankId("sequencerMove", bankIndex));
        configureSavedReset(shortGateSlider, "sequencerGateShortLength");
        configureSavedReset(longGateSlider, "sequencerGateLongLength");
        gateAttackAttachment = makeSliderAttachment("sequencerGateAttack", gateAttackSlider);
        gateReleaseAttachment = makeSliderAttachment("sequencerGateRelease", gateReleaseSlider);
        configureSavedReset(gateAttackSlider, "sequencerGateAttack");
        configureSavedReset(gateReleaseSlider, "sequencerGateRelease");
        gateAttackSlider.updateText();
        gateReleaseSlider.updateText();
        linkedRangeLength = juce::jmax(
            1, juce::roundToInt(endSlider.getValue()
                               - startSlider.getValue()));
        rangeLinkButton.onClick = [this]
        {
            if (rangeLinkButton.getToggleState())
                linkedRangeLength = juce::jmax(
                    1, juce::roundToInt(endSlider.getValue()
                                       - startSlider.getValue()));
        };
        startSlider.onValueChange = [this]
        {
            if (! rangeLinkButton.getToggleState() || updatingLinkedRange)
                return;
            const juce::ScopedValueSetter<bool> guard(updatingLinkedRange, true);
            const int startValue = juce::roundToInt(startSlider.getValue());
            const int requestedEnd = startValue + linkedRangeLength;
            if (requestedEnd <= transform::sequencer::stepCount)
                endSlider.setValue(requestedEnd, juce::sendNotificationSync);
            else
                startSlider.setValue(transform::sequencer::stepCount
                                         - linkedRangeLength,
                                     juce::sendNotificationSync);
        };
        endSlider.onValueChange = [this]
        {
            if (! rangeLinkButton.getToggleState() || updatingLinkedRange)
                return;
            const juce::ScopedValueSetter<bool> guard(updatingLinkedRange, true);
            const int endValue = juce::roundToInt(endSlider.getValue());
            const int requestedStart = endValue - linkedRangeLength;
            if (requestedStart >= 1)
                startSlider.setValue(requestedStart, juce::sendNotificationSync);
            else
                endSlider.setValue(1 + linkedRangeLength,
                                   juce::sendNotificationSync);
        };
        rateSlider.textFromValueFunction = [](double value)
        {
            static const std::array<const char*, 14> names
            { "1/128", "1/64T", "1/64", "1/32T", "1/32", "1/16T",
              "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2T", "1/2", "1/1" };
            return juce::String(names[static_cast<size_t>(juce::jlimit(
                0, 13, juce::roundToInt(value)))]);
        };
        peakSlider.textFromValueFunction = moveSlider.textFromValueFunction
            = [](double value)
            {
                const auto percent = value * 100.0;
                return std::abs(percent) < 0.05
                    ? juce::String("0%")
                    : juce::String(percent, 1) + "%";
            };
        peakSlider.valueFromTextFunction = moveSlider.valueFromTextFunction
            = [](const juce::String& text) { return juce::jlimit(-1.0, 1.0, 0.01 * static_cast<double>(text.getFloatValue())); };
        shortGateSlider.textFromValueFunction
            = longGateSlider.textFromValueFunction
            = [](double value) { return juce::String(value * 100.0, 0) + "%"; };
        attackSlider.updateText();
        releaseSlider.updateText();
        peakSlider.updateText();
        moveSlider.updateText();

        grid.onSaveRequested = [this] { saveUserSequence(); };
        userSequenceBox.setTextWhenNothingSelected("USER");
        userSequenceBox.onChange = [this] { loadSelectedUserSequence(); };
        refreshUserSequences();
        updateAccent();
    }

    ~SequencerPanel() override
    {
        sequenceFileChooser.reset();
        removeMouseListener(this);
        setLookAndFeel(nullptr);
    }

    juce::Colour getAccent() const noexcept { return accent; }
    bool getAnimate() const noexcept
    {
        return animateButton.getToggleState();
    }
    void setAnimate(bool shouldAnimate)
    {
        animateButton.setToggleState(shouldAnimate,
                                     juce::dontSendNotification);
        updateAnimatedControls();
    }
    std::function<void()> onAnimateChanged;
    std::function<void(int)> onBankSelected;
    std::function<void(bool)> onEnvViewChanged;
    void setEnvView(bool enabled)
    {
        envView=enabled;
        envViewButton.setToggleState(enabled,juce::dontSendNotification);
        grid.setVisible(!enabled);
        targets.setEnabled(enabled || sequencerControlsEnabled);
        envTargets.setVisible(enabled); envGraph.setVisible(enabled); envSource.setVisible(enabled);
        for(auto& k:envKnobs) k.setVisible(enabled);
        for(auto& label:envLabels) label.setVisible(enabled);
        if (enabled) envGraph.refresh();
        repaint();
    }
    bool isSequenceChooserActive() const noexcept { return sequenceChooserActive; }

    void refreshComponentTheme(const templateTheme::Palette& palette)
    {
        patternMenuLookAndFeel.setThemePalette(palette);
        updateAccent();
        grid.repaint(); targets.repaint(); envGraph.repaint(); envTargets.repaint(); repaint();
    }

    void updateTargetHighlights()
    {
        const auto update = [this](ParameterDragLabel& label)
        {
            const auto parameterId = label.parameterIdProvider != nullptr
                ? label.parameterIdProvider() : juce::String();
            const int assignedBank = processor.assignedSequencerBank(transform::sequencer::targetChoiceForParameter(parameterId));
            label.setTargetAppearance(assignedBank >= 0, assignedBank >= 0 ? processor.sequencerColour(assignedBank) : accent);
        };
        update(startLabel);
        update(endLabel);
        update(attackLabel);
        update(releaseLabel);
        update(peakLabel);
        update(moveLabel);
        update(shortGateLabel);
        update(longGateLabel);
        update(gateAttackLabel);
        update(gateReleaseLabel);
        for(auto& label:envLabels) update(label);
    }
    void timerTick()
    {
        if (displayedWaveform != processor.getSelectedWaveform(bankIndex))
        {
            displayedWaveform = processor.getSelectedWaveform(bankIndex);
            waveformBox.setSelectedItemIndex(displayedWaveform, juce::dontSendNotification);
        }
        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastUserRefresh >= 500u && !userSequenceBox.isPopupActive())
        {
            lastUserRefresh = now;
            refreshUserSequences();
        }
        if (displayedUserSequence != processor.getSelectedUserSequence(bankIndex))
        {
            displayedUserSequence = processor.getSelectedUserSequence(bankIndex);
            userSequenceBox.setSelectedItemIndex(userSequenceFiles.indexOf(displayedUserSequence), juce::dontSendNotification);
        }
        updateSequencerControlEnablement();
        if (! updatingPolarityParameters)
            syncPolarityFromParameters();
        if (! updatingGateModeParameter)
            syncGateModeFromParameter();
        if (!envView) grid.repaint();
        targets.repaint();
        if (envView) { envTargets.repaint(); envGraph.refresh(); }
        const auto source=processor.getSequencerAnimatedNormalised("envExternal");
        envSource.setButtonText((getAnimate() && source.has_value()?*source>=0.5f:envSource.getToggleState())?"EXT":"INT");
        if(getAnimate() && source.has_value()) envSource.getProperties().set("animatedToggleState",*source>=0.5f);
        else envSource.getProperties().remove("animatedToggleState");
        envSource.repaint();
        auto& props=envPowerButton.getProperties();
        const auto power=processor.getSequencerAnimatedNormalised("envEnabled");
        if(getAnimate() && power.has_value()) props.set("animatedToggleState",*power>=0.5f);
        else props.remove("animatedToggleState");
        envPowerButton.repaint();
        updateAnimatedControls();
    }

    void paint(juce::Graphics& graphics) override
    {
        if (paintSurround != nullptr)
            paintSurround(graphics, getLocalBounds().toFloat());
        const auto panelColour = templateTheme::colour(
            templateTheme::getPalette(getLookAndFeel()), templateTheme::sequencerPanelBackground);
        const auto drawPanel = [this, &graphics, panelColour](juce::Rectangle<float> area)
        {
            graphics.setColour(panelColour);
            graphics.fillRoundedRectangle(area, 8.0f);
            graphics.setColour(templateTheme::ink(*this, knobTrackColour));
            graphics.drawRoundedRectangle(area, 8.0f, 1.0f);
        };
        drawPanel({ 10.0f, 10.0f, static_cast<float>(getWidth() - 20), 68.0f });
        drawPanel({ 10.0f, 84.0f, static_cast<float>(getWidth() - 20), 152.0f });
        if (envView) drawPanel({ 194.0f, 92.0f, 388.0f, 136.0f });
        graphics.setColour(timingControlsEnabled
            ? templateTheme::ink(*this, knobLabelColour) : sequencerDisabledText(*this));
        graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        graphics.drawText("RATE", 301, 11, 52, 13,
                          juce::Justification::centred);
        graphics.setColour(sequencerControlsEnabled
            ? templateTheme::ink(*this, knobLabelColour) : sequencerDisabledText(*this));
        graphics.drawText("STEPS", 12, 190, 58, 13,
                          juce::Justification::centred);
        graphics.setColour(gateControlsEnabled
            ? templateTheme::ink(*this, knobLabelColour) : sequencerDisabledText(*this));
        graphics.drawText("GATE", 70, 190, 62, 13,
                          juce::Justification::centred);
    }

    void resized() override
    {
        for (int choice = 0; choice < 3; ++choice)
        {
            const auto index = static_cast<size_t>(choice);
            bankPowerButtons[index].setBounds(16, 17 + choice * 20, 16, 16);
            bankButtons[index].setBounds(34, 15 + choice * 20, 64, 18);
        }
        envPowerButton.setBounds(100, 17, 16, 16);
        envViewButton.setBounds(118, 15, 80, 18);
        hostSync.setBounds(100, 35, 100, 18);
        animateButton.setBounds(100, 55, 100, 18);
        hostSync.getProperties().set("fixedLedCentreX",8.0f);
        animateButton.getProperties().set("fixedLedCentreX",8.0f);
        waveformBox.setBounds(205, 19, 90, 20);
        userSequenceBox.setBounds(205, 49, 90, 20);
        headingHelpAreas[0].setBounds(301, 11, 52, 13);
        rateSlider.setBounds(305, 26, 44, 48);
        startLabel.setBounds(353, 11, 52, 13);
        startSlider.setBounds(357, 26, 44, 48);
        rangeLinkButton.setBounds(402, 33, 18, 18);
        endLabel.setBounds(419, 11, 52, 13);
        endSlider.setBounds(423, 26, 44, 48);
        directionModeBox.setBounds(477, 19, 90, 20);
        directionBox.setBounds(477, 49, 90, 20);
        shortGateLabel.setBounds(656, 11, 56, 13);
        shortGateSlider.setBounds(662, 26, 44, 48);
        longGateLabel.setBounds(714, 11, 56, 13);
        longGateSlider.setBounds(720, 26, 44, 48);
        gateAttackLabel.setBounds(771, 11, 58, 13);
        gateAttackSlider.setBounds(774, 26, 52, 48);
        gateReleaseLabel.setBounds(829, 11, 58, 13);
        gateReleaseSlider.setBounds(832, 26, 52, 48);
        // Four headerless radio rows before the Gate knobs.
        // The shared 10 px ring and 9 px label stay intact; only row pitch is compacted.
        for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
            gateModeButtons[i].setBounds(586, 12 + static_cast<int>(i) * 16, 68, 16);
        bipolarButton.setBounds(12, 88, 118, 24);
        // Anchor every polarity caption to the centred UNIPOLAR + layout.
        // The LED and text origin must not move as the mode changes.
        const juce::Font polarityFont(juce::FontOptions(10.5f, juce::Font::bold));
        const float polarityCaptionWidth = juce::GlyphArrangement::getStringWidth(
            polarityFont, "UNIPOLAR +");
        const float polarityLedDiameter = dca::compactRadio::labelLedDiameter(bipolarButton);
        const float polarityContentX = static_cast<float>(bipolarButton.getWidth()) * 0.5f
            - (polarityLedDiameter + 5.0f + polarityCaptionWidth) * 0.5f;
        bipolarButton.getProperties().set("fixedLedCentreX",
            polarityContentX + polarityLedDiameter * 0.5f);
        attackLabel.setBounds(12, 118, 58, 13);
        releaseLabel.setBounds(70, 118, 62, 13);
        peakLabel.setBounds(135, 93, 58, 13);
        moveLabel.setBounds(135, 167, 58, 13);
        attackSlider.setBounds(15, 131, 52, 49);
        releaseSlider.setBounds(75, 131, 52, 49);
        peakSlider.setBounds(137, 107, 56, 40);
        moveSlider.setBounds(137, 181, 56, 40);
        nudgeLeft.setBounds(18, 204, 20, 20);
        nudgeRight.setBounds(44, 204, 20, 20);
        gateNudgeLeft.setBounds(78, 204, 20, 20);
        gateNudgeRight.setBounds(104, 204, 20, 20);
        grid.setBounds(194, 92, 554, 136);
        targets.setBounds(754, 92, getWidth() - 772, 136);
        envTargets.setBounds(590,92,158,136);
        envSource.setBounds(198,96,42,18);
        envGraph.setBounds(245,96,333,68);
        for(int i=0;i<static_cast<int>(envKnobs.size());++i)
        {
            int x=198+i*63;
            envLabels[static_cast<size_t>(i)].setBounds(x,164,63,13);
            envKnobs[static_cast<size_t>(i)].setBounds(x+2,177,59,48);
        }
    }

    void visitMidiTargetDials(const std::function<void(juce::Component&, const juce::String&, juce::Rectangle<int>, bool)>& visit)
    { if (targets.isShowing()) targets.visitMidiTargetDials(visit); if(envTargets.isShowing()) envTargets.visitMidiTargetDials(visit); }
private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    void setPolarityMode(int polarityMode)
    {
        polarityMode = juce::jlimit(0, 2, polarityMode);
        displayedPolarityMode = polarityMode;
        grid.setPolarityMode(polarityMode);

        const bool isBipolar = polarityMode == 1;
        const bool isNegative = polarityMode == 2;
        bipolarButton.setButtonText(isBipolar ? "BIPOLAR"
            : (isNegative ? "UNIPOLAR -" : "UNIPOLAR +"));
        bipolarButton.getProperties().set(
            "activeColour",
            (isBipolar ? bipolarLedColour
                       : (isNegative ? unipolarNegativeLedColour
                                     : controlAccentColour)).toString());
        bipolarButton.setToggleState(true, juce::dontSendNotification);
        bipolarButton.repaint();
    }

    void syncPolarityFromParameters()
    {
        const auto* bipolar = processor.parameters.getRawParameterValue(
            transform::sequencer::bankId("sequencerBipolar", bankIndex));
        const auto* negative = processor.parameters.getRawParameterValue(
            transform::sequencer::bankId("sequencerUnipolarNegative", bankIndex));
        const bool isBipolar = bipolar != nullptr && bipolar->load() >= 0.5f;
        const bool isNegative = ! isBipolar && negative != nullptr
            && negative->load() >= 0.5f;
        const int polarityMode = isBipolar ? 1 : (isNegative ? 2 : 0);
        if (displayedPolarityMode == polarityMode)
            return;
        setPolarityMode(polarityMode);
    }

    void cyclePolarityMode()
    {
        if (bipolarModeAttachment == nullptr
            || negativeModeAttachment == nullptr)
            return;

        const int nextMode = (juce::jlimit(0, 2, displayedPolarityMode) + 1) % 3;

        // Advance the label, LED and grid as one state. The two persisted
        // booleans are then written as a canonical pair without exposing the
        // intermediate pair through either attachment callback.
        setPolarityMode(nextMode);
        const juce::ScopedValueSetter<bool> guard(
            updatingPolarityParameters, true);
        negativeModeAttachment->setValueAsCompleteGesture(
            nextMode == 2 ? 1.0f : 0.0f);
        bipolarModeAttachment->setValueAsCompleteGesture(
            nextMode == 1 ? 1.0f : 0.0f);
    }

    void setGateMode(int gateMode)
    {
        gateMode = juce::jlimit(0, 3, gateMode);
        displayedGateMode = gateMode;
        for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
            gateModeButtons[i].setToggleState(static_cast<int>(i) == gateMode,
                                               juce::dontSendNotification);
        updateSequencerControlEnablement();
    }

    void syncGateModeFromParameter()
    {
        const auto* gateMode = processor.parameters.getRawParameterValue(
            "sequencerGateMode");
        const int mode = gateMode != nullptr
            ? juce::jlimit(0, 3, juce::roundToInt(gateMode->load())) : 0;
        if (displayedGateMode != mode)
            setGateMode(mode);
    }

    void selectGateMode(int nextMode)
    {
        if (gateModeAttachment == nullptr || nextMode == displayedGateMode)
            return;

        setGateMode(nextMode);
        const juce::ScopedValueSetter<bool> guard(
            updatingGateModeParameter, true);
        gateModeAttachment->setValueAsCompleteGesture(
            static_cast<float>(nextMode));
    }

    void mouseEnter(const juce::MouseEvent& event) override
    {
        if (showHelp == nullptr)
            return;

        const auto isWithin = [](juce::Component* component,
                                 const juce::Component& owner)
        {
            for (auto* current = component; current != nullptr;
                 current = current->getParentComponent())
                if (current == &owner)
                    return true;
            return false;
        };
        juce::String controlTitle;
        const std::array<juce::Slider*, 11> sequencerSliders
        {{ &rateSlider, &startSlider, &endSlider,
           &attackSlider, &releaseSlider, &peakSlider,
           &moveSlider, &shortGateSlider, &longGateSlider, &gateAttackSlider, &gateReleaseSlider }};
        for (auto* slider : sequencerSliders)
            if (isWithin(event.eventComponent, *slider))
            {
                controlTitle = slider->getName().trim();
                break;
            }

        for (auto* component = event.eventComponent;
             component != nullptr && component != this;
             component = component->getParentComponent())
        {
            if (auto* tooltipClient = dynamic_cast<juce::TooltipClient*>(component))
            {
                const auto tooltip = tooltipClient->getTooltip();
                if (tooltip.isNotEmpty())
                {
                    auto title = controlTitle.isNotEmpty()
                        ? controlTitle : component->getName().trim();
                    if (title.isEmpty())
                        if (auto* label = dynamic_cast<juce::Label*>(component))
                            title = label->getText().trim();
                    if (title.isEmpty())
                        title = "Sequencer";
                    showHelp(parameterHelp(title, tooltip));
                    return;
                }
            }
        }
    }

    void configureKnob(juce::Slider& slider, double minimum,
                       double maximum, double interval)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
        slider.setRange(minimum, maximum, interval);
        slider.setMouseDragSensitivity(80);
        slider.setColour(juce::Slider::rotarySliderFillColourId,
                         knobIndicatorColour);
        slider.setColour(juce::Slider::textBoxTextColourId, knobValueColour);
        slider.setColour(juce::Slider::textBoxBackgroundColourId,
                         juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxOutlineColourId,
                         juce::Colours::transparentBlack);
    }

    void updateSequencerControlEnablement()
    {
        const auto* master = processor.parameters.getRawParameterValue("sequencerMasterEnabled");
        const auto* bank = processor.parameters.getRawParameterValue(
            transform::sequencer::bankId("sequencerEnabled", bankIndex));
        const bool shouldEnable = master != nullptr && master->load() >= 0.5f
            && bank != nullptr && bank->load() >= 0.5f;
        const bool gateOn = displayedGateMode >= 0 && displayedGateMode != 3;
        const bool timingOn = shouldEnable || (bankIndex == 0 && gateOn);
        if (controlEnablementInitialized && sequencerControlsEnabled == shouldEnable
            && timingControlsEnabled == timingOn && gateControlsEnabled == gateOn)
            return;

        controlEnablementInitialized = true;
        sequencerControlsEnabled = shouldEnable;
        timingControlsEnabled = timingOn;
        gateControlsEnabled = gateOn;
        const auto setState = [](juce::Component& control, bool editable, bool lit, bool iconOnly = false)
        {
            control.getProperties().set("sequencerDimmed", ! lit);
            control.setEnabled(editable);
            // Text is drawn with the common disabled ink; only icon-only controls
            // use component opacity. Gate controls remain editable even when dim.
            control.setAlpha(! lit && iconOnly ? sequencerDisabledOpacity : 1.0f);
            control.repaint();
        };
        for (auto* control : std::array<juce::Component*, 9> {{
            &hostSync, &directionBox, &directionModeBox, &rateSlider, &startSlider, &endSlider,
            &startLabel, &endLabel, &rangeLinkButton }})
            setState(*control, timingOn, timingOn, control == &rangeLinkButton);
        for (auto* control : std::array<juce::Component*, 14> {{
            &bipolarButton, &waveformBox, &userSequenceBox,
            &attackSlider, &releaseSlider, &peakSlider, &moveSlider,
            &attackLabel, &releaseLabel, &peakLabel, &moveLabel,
            &nudgeLeft, &nudgeRight, &targets }})
            setState(*control, shouldEnable || (control==&targets && envView), shouldEnable,
                     control == &nudgeLeft || control == &nudgeRight);
        for (auto* control : std::array<juce::Component*, 10> {{
            &gateNudgeLeft, &gateNudgeRight, &shortGateLabel, &longGateLabel,
            &shortGateSlider, &longGateSlider, &gateAttackLabel, &gateReleaseLabel,
            &gateAttackSlider, &gateReleaseSlider }})
            setState(*control, true, gateOn,
                     control == &gateNudgeLeft || control == &gateNudgeRight);
        // The shared grid paints its modulation and Gate rows independently.
        for (auto& button : gateModeButtons)
            setState(button, true, true);
        repaint();
    }

    void configureVerticalSlider(juce::Slider& slider, double minimum,
                                 double maximum, double interval)
    {
        slider.setSliderStyle(juce::Slider::LinearVertical);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setRange(minimum, maximum, interval);
        slider.setMouseDragSensitivity(80);
        slider.setColour(juce::Slider::rotarySliderFillColourId,
                         knobIndicatorColour);
    }

    std::unique_ptr<SliderAttachment> makeSliderAttachment(
        const juce::String& id, DetentedSlider& slider)
    {
        if (processor.isMidiLearnTarget(id))
            slider.getProperties().set("midiLearnId", id);
        auto attachment = std::make_unique<SliderAttachment>(processor.parameters, id, slider);
        if (auto* parameter = processor.parameters.getParameter(id))
            slider.configureSmoothTravel(*parameter);
        slider.configureBipolarDetent();
        return attachment;
    }

    void configureSavedReset(DetentedSlider& slider, juce::String id)
    {
        if (auto* parameter = processor.parameters.getParameter(id))
        {
            const double initValue = parameter->convertFrom0to1(parameter->getDefaultValue());
            slider.onInitReset = [&slider, initValue]
            {
                slider.setValue(initValue, juce::sendNotificationSync);
            };
        }
        slider.onSavedStateReset = [this, &slider, id = std::move(id)]
        {
            const auto saved = processor.getSavedParameterValue(id);
            if (! saved.has_value())
                return false;
            slider.setValue(*saved, juce::sendNotificationSync);
            return true;
        };
    }

    void updateAccent()
    {
        accent = processor.sequencerColour(bankIndex);
        grid.setAccent(accent);
        updateTargetHighlights();
        repaint();
    }

    void updateAnimatedControls()
    {
        const auto update = [this](DetentedSlider& slider,
                                   const juce::String& parameterId)
        {
            const auto value = animateButton.getToggleState()
                ? processor.getSequencerAnimatedNormalised(parameterId)
                : std::nullopt;
            auto& sliderProperties = slider.getProperties();
            if (value.has_value())
            {
                const float displayPosition = slider.animationPosition(processor.parameters.getParameter(parameterId), *value);
                const bool changed = ! sliderProperties.contains("animatedNormalised")
                    || std::abs(static_cast<float>(
                           sliderProperties["animatedNormalised"]) - displayPosition)
                           > 0.000001f;
                if (changed)
                {
                    sliderProperties.set("animatedNormalised", displayPosition);
                    slider.repaint();
                }
            }
            else if (sliderProperties.contains("animatedNormalised"))
            {
                sliderProperties.remove("animatedNormalised");
                slider.repaint();
            }
        };
        update(attackSlider, transform::sequencer::bankId("sequencerAttack", bankIndex));
        update(releaseSlider, transform::sequencer::bankId("sequencerRelease", bankIndex));
        update(peakSlider, transform::sequencer::bankId("sequencerPeak", bankIndex));
        update(moveSlider, transform::sequencer::bankId("sequencerMove", bankIndex));
        update(startSlider, transform::sequencer::bankId("sequencerStart", bankIndex));
        update(endSlider, transform::sequencer::bankId("sequencerEnd", bankIndex));
        update(shortGateSlider, "sequencerGateShortLength");
        update(longGateSlider, "sequencerGateLongLength");
        update(gateAttackSlider, "sequencerGateAttack");
        update(gateReleaseSlider, "sequencerGateRelease");
        for(size_t i=0;i<envKnobs.size();++i) update(envKnobs[i],envIds[i]);
    }

    void refreshUserSequences()
    {
        auto files = processor.listUserSequences();
        if (files == userSequenceFiles) return;
        userSequenceFiles = std::move(files);
        userSequenceBox.clear(juce::dontSendNotification);
        for (int index = 0; index < userSequenceFiles.size(); ++index)
            userSequenceBox.addItem(userSequenceFiles[index].getFileNameWithoutExtension(), index + 1);
        userSequenceBox.setTextWhenNothingSelected("USER");
        displayedUserSequence = processor.getSelectedUserSequence(bankIndex);
        userSequenceBox.setSelectedItemIndex(userSequenceFiles.indexOf(displayedUserSequence), juce::dontSendNotification);
    }

    void loadSelectedUserSequence()
    {
        const int index = userSequenceBox.getSelectedItemIndex();
        if (juce::isPositiveAndBelow(index, userSequenceFiles.size()))
            processor.selectUserSequence(userSequenceFiles[index], true, bankIndex);
        displayedUserSequence = processor.getSelectedUserSequence(bankIndex);
        userSequenceBox.setSelectedItemIndex(userSequenceFiles.indexOf(displayedUserSequence), juce::dontSendNotification);
        grid.repaint();
    }

    void saveUserSequence()
    {
        if (sequenceChooserActive) return;
        sequenceChooserActive = true;
        sequenceFileChooser = std::make_unique<juce::FileChooser>(
            "Save Template User Sequence",
            TransformAudioProcessor::getSequencesDirectory()
                .getChildFile("New Sequence.templateseq"), "*.templateseq");
        const juce::Component::SafePointer<SequencerPanel> safeThis(this);
        sequenceFileChooser->launchAsync(
            juce::FileBrowserComponent::saveMode
                | juce::FileBrowserComponent::canSelectFiles,
            [safeThis](const juce::FileChooser& chooser)
            {
                const auto chosenFile = chooser.getResult();
                juce::MessageManager::callAsync([safeThis, chosenFile]() mutable
                {
                    if (safeThis == nullptr)
                        return;
                    safeThis->sequenceChooserActive = false;
                    safeThis->sequenceFileChooser.reset();
                    auto file = chosenFile;
                    if (file == juce::File())
                        return;
                    if (! file.hasFileExtension(".templateseq"))
                        file = file.withFileExtension(".templateseq");
                    auto xml = std::make_unique<juce::XmlElement>(
                        "TemplateSequence");
                    xml->setAttribute("gateShort",
                        safeThis->shortGateSlider.getValue());
                    xml->setAttribute("gateLong",
                        safeThis->longGateSlider.getValue());
                    xml->setAttribute("gateAttack", safeThis->gateAttackSlider.getValue());
                    xml->setAttribute("gateRelease", safeThis->gateReleaseSlider.getValue());
                    for (int step = 0; step < transform::sequencer::stepCount;
                         ++step)
                    {
                        auto* element = xml->createNewChildElement("Step");
                        element->setAttribute("index", step);
                        const auto read = [&safeThis](const juce::String& id)
                        {
                            auto* parameter = safeThis->processor.parameters
                                .getParameter(id);
                            return parameter != nullptr
                                ? parameter->convertFrom0to1(parameter->getValue())
                                : 0.0f;
                        };
                        element->setAttribute("value", read(
                            transform::sequencer::stepParameterId(step, safeThis->bankIndex)));
                        element->setAttribute("gate", read(
                            transform::sequencer::gateStepParameterId(step)));
                    }
                    if (xml->writeTo(file))
                        safeThis->refreshUserSequences();
                });
            });
    }

    TransformAudioProcessor& processor;
    const int bankIndex;
    std::function<void(juce::Graphics&, juce::Rectangle<float>)> paintSurround;
    std::function<void(const juce::String&)> showHelp;
    LookAndFeel patternMenuLookAndFeel { true };
    StepGrid grid;
    TargetList targets, envTargets;
    EnvelopeGraph envGraph;
    dca::compactRadio::LedLabelToggle envViewButton, envPowerButton;
    juce::ToggleButton envSource;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> envPowerAttachment,envSourceAttachment;
    std::array<DetentedSlider,6> envKnobs;
    std::array<ParameterDragLabel,6> envLabels;
    std::array<std::unique_ptr<SliderAttachment>,6> envAttachments;
    const std::array<const char*,6> envIds {"envSensitivity","envAttack","envRelease","envHP","envLP","envDepth"};
    bool envView=false;
    dca::compactRadio::LedLabelToggle hostSync;
    dca::compactRadio::LedLabelToggle bipolarButton;
    dca::compactRadio::LedLabelToggle animateButton;
    std::array<dca::compactRadio::LedLabelToggle, 4> gateModeButtons;
    std::array<dca::compactRadio::LedLabelToggle, 3> bankButtons, bankPowerButtons;
    CircularTextToggle rangeLinkButton;
    juce::uint32 lastUserRefresh = 0;
    int displayedWaveform = -1;
    juce::File displayedUserSequence;
    SteppedComboBox waveformBox;
    SteppedComboBox userSequenceBox;
    SteppedComboBox directionBox, directionModeBox;
    juce::ToggleButton nudgeLeft;
    juce::ToggleButton nudgeRight;
    juce::ToggleButton gateNudgeLeft;
    juce::ToggleButton gateNudgeRight;
    DetentedSlider rateSlider;
    DetentedSlider startSlider;
    DetentedSlider endSlider;
    DetentedSlider attackSlider;
    DetentedSlider releaseSlider;
    DetentedSlider peakSlider;
    DetentedSlider moveSlider;
    DetentedSlider shortGateSlider;
    DetentedSlider longGateSlider;
    DetentedSlider gateAttackSlider, gateReleaseSlider;
    std::array<juce::Label, 1> headingHelpAreas;
    ParameterDragLabel startLabel;
    ParameterDragLabel endLabel;
    ParameterDragLabel attackLabel;
    ParameterDragLabel releaseLabel;
    ParameterDragLabel peakLabel;
    ParameterDragLabel moveLabel;
    ParameterDragLabel shortGateLabel;
    ParameterDragLabel longGateLabel;
    ParameterDragLabel gateAttackLabel, gateReleaseLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        hostSyncAttachment, rangeLinkAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 3> bankPowerAttachments;
    std::unique_ptr<juce::ParameterAttachment> bipolarModeAttachment,
        negativeModeAttachment, gateModeAttachment;
    std::unique_ptr<dca::SortedChoiceAttachment> directionAttachment, directionModeAttachment;
    std::unique_ptr<SliderAttachment> rateAttachment, startAttachment,
        endAttachment, attackAttachment, releaseAttachment, peakAttachment,
        moveAttachment, shortGateAttachment, longGateAttachment, gateAttackAttachment, gateReleaseAttachment;
    juce::Array<juce::File> userSequenceFiles;
    std::unique_ptr<juce::FileChooser> sequenceFileChooser;
    bool sequenceChooserActive = false;
    juce::Colour accent { 0xff34d6c6 };
    int linkedRangeLength = transform::sequencer::stepCount - 1;
    int displayedPolarityMode = -1;
    int displayedGateMode = -1;
    bool updatingPolarityParameters = false;
    bool updatingGateModeParameter = false;
    bool updatingLinkedRange = false;
    bool sequencerControlsEnabled = true;
    bool timingControlsEnabled = true;
    bool gateControlsEnabled = true;
    bool controlEnablementInitialized = false;
};

void TransformAudioProcessorEditor::PresetDisplayLabel::paint(
    juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(findColour(juce::Label::backgroundColourId));
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(findColour(juce::Label::outlineColourId));
    g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
    g.setColour(isEnabled()
        ? findColour(juce::Label::textColourId)
        : findColour(juce::Label::textColourId).darker(0.45f));
    g.setFont(getFont());
    g.drawFittedText(getText(), getLocalBounds().reduced(6, 1),
                     getJustificationType(), 1, 0.72f);
}

void TransformAudioProcessorEditor::PresetDisplayLabel::mouseDown(
    const juce::MouseEvent& event)
{
    if (isEnabled() && event.mods.isLeftButtonDown() && onShowMenu != nullptr)
        onShowMenu();
}

void TransformAudioProcessorEditor::PresetDisplayLabel::mouseWheelMove(
    const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (! isEnabled() || onStep == nullptr
        || std::abs(wheel.deltaY) < 0.0001f)
        return;

    const int direction = wheel.deltaY > 0.0f ? -1 : 1;
    const auto now = juce::Time::getMillisecondCounter();
    if (direction == lastWheelDirection && now - lastWheelTimeMs < 100u)
        return;

    lastWheelDirection = direction;
    lastWheelTimeMs = now;
    onStep(direction);
}

void TransformAudioProcessorEditor::ParameterDragLabel::setTargetAppearance(
    bool assigned, juce::Colour accent)
{
    if (targetAssigned == assigned && targetAccent == accent)
        return;

    targetAssigned = assigned;
    targetAccent = accent;
    refreshThemeColour();
    repaint();
}

void TransformAudioProcessorEditor::ParameterDragLabel::refreshThemeColour()
{
    setColour(juce::Label::textColourId, targetAssigned ? targetAccent : templateTheme::ink(*this,knobLabelColour));
}

void TransformAudioProcessorEditor::ParameterDragLabel::paint(
    juce::Graphics& graphics)
{
    if (findParentComponentOfClass<SequencerPanel>() != nullptr)
    {
            const auto parameterId = parameterIdProvider != nullptr
                ? parameterIdProvider() : juce::String();
            const bool draggable = transform::sequencer::targetChoiceForParameter(
                parameterId) > 0;
            if (! draggable)
            {
                if (! dragHandleOnly)
                    juce::Label::paint(graphics);
                return;
            }

            auto colour = targetAssigned ? targetAccent : templateTheme::ink(*this, knobLabelColour);
            if (sequencerDimmed(*this))
                colour = sequencerDisabledText(*this);
            else if (! isEnabled())
                colour = colour.darker(0.42f);

            const auto caption = dragHandleOnly ? juce::String()
                                                : getText().trim();
            graphics.setColour(colour);
            const auto labelFont = getFont();
            graphics.setFont(labelFont);
            if (caption.isEmpty())
            {
                graphics.drawFittedText("::", getLocalBounds(),
                                        juce::Justification::centred, 1, 0.72f);
                return;
            }

            // Keep the caption itself centred over its knob.  The drag marker belongs
            // to this same label component, but sits one measured space outside the
            // centred caption so it cannot pull the visible control name sideways.
            if (fixedCaptionWidth)
                graphics.drawText(caption, getLocalBounds(), getJustificationType(), false);
            else
                graphics.drawFittedText(caption, getLocalBounds(), getJustificationType(), 1, 0.72f);
            const float captionWidth = juce::GlyphArrangement::getStringWidth(
                labelFont, caption);
            const float markerAdvance = juce::GlyphArrangement::getStringWidth(
                labelFont, "::");
            const float gap = juce::GlyphArrangement::getStringWidth(labelFont, " ");
            const float captionLeft = static_cast<float>(getWidth()) * 0.5f
                                    - captionWidth * 0.5f;
            const float markerX = dragHandleRight
                ? captionLeft + captionWidth + gap
                : captionLeft - gap - markerAdvance;
            // Give the glyphs a little drawing room beyond their typographic advance;
            // otherwise JUCE can clip the outer colon at small GUI scales.
            constexpr float markerPadding = 2.0f;
            const int markerLeft = juce::roundToInt(markerX - markerPadding);
            const int markerWidth = juce::jmax(
                1, juce::roundToInt(markerAdvance + markerPadding * 2.0f));
            graphics.drawText("::", markerLeft, 0, markerWidth, getHeight(),
                              getJustificationType(), false);
        return;
    }
    const auto parameterId = parameterIdProvider != nullptr
        ? parameterIdProvider() : juce::String();
    const bool draggable = transform::sequencer::targetChoiceForParameter(
        parameterId) > 0;
    if (! draggable)
    {
        if (! dragHandleOnly)
        {
            if (static_cast<bool>(getProperties().getWithDefault("centredNativeHeading",false)))
            {
                auto colour=templateTheme::ink(*this,knobLabelColour);
                if(!isEnabled())colour=colour.darker(0.42f);
                graphics.setColour(colour);
                graphics.setFont(getFont());
                graphics.drawText(getText().trim(),getLocalBounds(),getJustificationType(),false);
            }
            else
                juce::Label::paint(graphics);
        }
        return;
    }

    auto colour = targetAssigned ? targetAccent : templateTheme::ink(*this, knobLabelColour);
    if (! isEnabled())
        colour = colour.darker(0.42f);

    const auto caption = dragHandleOnly ? juce::String()
                                        : getText().trim();
    graphics.setColour(colour);
    auto labelFont = getFont();
    graphics.setFont(labelFont);
    if (caption.isEmpty())
    {
        graphics.drawFittedText("::", getLocalBounds(),
                                juce::Justification::centred, 1, 0.72f);
        return;
    }

    if (nativeCaptionCentreX >= 0.0f)
    {
        const float captionWidth=juce::GlyphArrangement::getStringWidth(labelFont,caption);
        const float markerWidth=juce::GlyphArrangement::getStringWidth(labelFont,"::");
        const float space=nativeMarkerGap;
        const float left=nativeCaptionCentreX-captionWidth*.5f;
        const float textHeight=static_cast<float>(getHeight());
        const auto textBounds=juce::Rectangle<float>(left-1.f,0.f,captionWidth+2.f,textHeight);
        graphics.drawText(caption,textBounds.getSmallestIntegerContainer(),juce::Justification::centred,false);
        const float markerLeft=dragHandleRight?left+captionWidth+space:left-space-markerWidth;
        const auto markerBounds=juce::Rectangle<float>(markerLeft-1.f,0.f,markerWidth+2.f,textHeight);
        graphics.drawText("::",markerBounds.getSmallestIntegerContainer(),juce::Justification::centred,false);
        return;
    }

    // GRAIN uses measured bounds for the complete glyph group. Never squeeze
    // the native font to fit a narrow rotary column.
    if (static_cast<bool>(getProperties().getWithDefault("unscaledGrainHeading", false)))
    {
        graphics.drawText(dragHandleRight ? caption + " ::" : ":: " + caption,
                          getLocalBounds(), getJustificationType(), false);
        return;
    }

    // Keep the caption itself centred over its knob.  The drag marker belongs
    // to this same label component, but sits one measured space outside the
    // centred caption so it cannot pull the visible control name sideways.
    // Fit the caption AND its marker as one measured unit. Reserve symmetric
    // room so the caption remains centred on the knob even in narrow labels.
    const float fullWidth = juce::GlyphArrangement::getStringWidth(labelFont, caption)
        + 2.0f * juce::GlyphArrangement::getStringWidth(labelFont, ":: ") + 6.0f;
    const float fit = juce::jmin(1.0f, static_cast<float>(getWidth()) / fullWidth);
    if (fit < 1.0f && !static_cast<bool>(getProperties().getWithDefault("centredNativeHeading", false)))
        labelFont = labelFont.withHorizontalScale(labelFont.getHorizontalScale() * fit);
    graphics.setFont(labelFont);
    graphics.drawText(caption, getLocalBounds(), getJustificationType(), false);
    const float captionWidth = juce::GlyphArrangement::getStringWidth(
        labelFont, caption);
    const float markerAdvance = juce::GlyphArrangement::getStringWidth(
        labelFont, "::");
    const float gap = juce::GlyphArrangement::getStringWidth(labelFont, " ");
    const float captionLeft = static_cast<float>(getWidth()) * 0.5f
                            - captionWidth * 0.5f;
    const float markerX = dragHandleRight
        ? captionLeft + captionWidth + gap
        : captionLeft - gap - markerAdvance;
    // Give the glyphs a little drawing room beyond their typographic advance;
    // otherwise JUCE can clip the outer colon at small GUI scales.
    constexpr float markerPadding = 2.0f;
    const int markerLeft = juce::jlimit(0, juce::jmax(0, getWidth() - 1),
        juce::roundToInt(markerX - markerPadding));
    const int markerWidth = juce::jlimit(1, juce::jmax(1, getWidth() - markerLeft),
        juce::roundToInt(markerAdvance + markerPadding * 2.0f));
    graphics.drawText("::", markerLeft, 0, markerWidth, getHeight(),
                      getJustificationType(), false);
}

void TransformAudioProcessorEditor::ParameterDragLabel::mouseDrag(
    const juce::MouseEvent& event)
{
    if (event.getDistanceFromDragStart() < 4)
        return;
    const auto parameterId = parameterIdProvider != nullptr
        ? parameterIdProvider() : juce::String();
    if (transform::sequencer::targetChoiceForParameter(parameterId) <= 0)
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this))
        if (! container->isDragAndDropActive())
            container->startDragging(
                juce::var(juce::String(sequencerTargetDragPrefix) + parameterId),
                this);
}

void TransformAudioProcessorEditor::BufferTargetButton::mouseDown(const juce::MouseEvent& event)
{
    dragGesture = false;
    if (sequencerDragId.isNotEmpty() && isEnabled() && event.mods.isLeftButtonDown())
    {
        const juce::Font font(juce::FontOptions(9.f,juce::Font::bold));
        const float captionWidth=juce::GlyphArrangement::getStringWidth(font,getButtonText());
        const float markerWidth=juce::GlyphArrangement::getStringWidth(font,":: ");
        const float markerEnd=(static_cast<float>(getWidth())-captionWidth)*.5f+markerWidth;
        dragGesture=static_cast<float>(event.x)<markerEnd;
    }
    if (!dragGesture) juce::ToggleButton::mouseDown(event);
}

void TransformAudioProcessorEditor::BufferTargetButton::mouseDrag(const juce::MouseEvent& event)
{
    if (!dragGesture)
    {
        juce::ToggleButton::mouseDrag(event);
        return;
    }
    if (!isEnabled() || event.getDistanceFromDragStart()<4) return;
    if (auto* container=juce::DragAndDropContainer::findParentDragContainerFor(this))
        if (!container->isDragAndDropActive())
            container->startDragging(juce::var(juce::String(sequencerTargetDragPrefix)+sequencerDragId),this);
}

void TransformAudioProcessorEditor::BufferTargetButton::mouseUp(const juce::MouseEvent& event)
{
    if (!dragGesture) juce::ToggleButton::mouseUp(event);
    dragGesture=false;
}

void TransformAudioProcessorEditor::BufferTargetButton::setSequencerAppearance(
    int bank, juce::Colour accent, std::optional<float> animated)
{
    auto& props=getProperties();
    const auto colour=bank>=0?accent.toString():juce::String();
    const int state=animated.has_value()?(*animated>=.5f?1:0):-1;
    if (props.getWithDefault("bufferSeqAccent",juce::String()).toString()==colour
        && static_cast<int>(props.getWithDefault("bufferSeqActive",-1))==state) return;
    props.set("bufferSeqAccent",colour);
    props.set("bufferSeqActive",state);
    repaint();
}

TransformAudioProcessorEditor::LookAndFeel::LookAndFeel(
    bool compactPopupFont, bool zoomPopup)
    : popupBorderColour(themeColour),
      useCompactPopupFont(compactPopupFont), useZoomPopup(zoomPopup)
{
    setColour(juce::Slider::textBoxTextColourId, knobValueColour);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff14181d));
    setColour(juce::PopupMenu::textColourId, knobValueColour);
    setColour(juce::PopupMenu::highlightedBackgroundColourId,
              juce::Colour(0xff2a3037));
    setColour(juce::PopupMenu::highlightedTextColourId,
              knobValueColour);
}

void TransformAudioProcessorEditor::LookAndFeel::setThemePalette(const templateTheme::Palette& palette)
{
    componentPalette = &palette;
    setColour(juce::Slider::textBoxTextColourId, templateTheme::colour(palette,templateTheme::value));
    setColour(juce::PopupMenu::backgroundColourId, templateTheme::colour(palette,templateTheme::menuBackground));
    setColour(juce::PopupMenu::textColourId, templateTheme::colour(palette,templateTheme::value));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, templateTheme::colour(palette,templateTheme::menuHighlight));
    setColour(juce::PopupMenu::highlightedTextColourId, templateTheme::colour(palette,templateTheme::value));
}

juce::Font TransformAudioProcessorEditor::LookAndFeel::getPopupMenuFont()
{
    auto font = juce::LookAndFeel_V4::getPopupMenuFont();
    if (useCompactPopupFont)
        font.setHeight(juce::jmax(9.0f, font.getHeight() - 1.5f));
    return font;
}

juce::Font TransformAudioProcessorEditor::LookAndFeel::getComboBoxFont(
    juce::ComboBox& box)
{
    auto font = juce::LookAndFeel_V4::getComboBoxFont(box);
    if (static_cast<bool>(box.getProperties().getWithDefault(
            "compactClosedCombo", false)))
        font.setHeight(font.getHeight() * 0.85f);
    return font;
}

void TransformAudioProcessorEditor::LookAndFeel::drawComboBoxTextWhenNothingSelected(
    juce::Graphics& g, juce::ComboBox& box, juce::Label& label)
{
    // JUCE paints the empty caption in ComboBox coordinates, whereas a
    // selected value is painted at the child label's actual origin.
    if (box.getName() == "User Sequence"
        && static_cast<bool>(box.getProperties().getWithDefault("compactClosedCombo", false)))
    {
        const juce::Graphics::ScopedSaveState saved(g);
        g.setOrigin(label.getX(), label.getY());
        if (sequencerDimmed(box))
        {
            // Match the selected-value label's disabled ink and text bounds.
            // JUCE's native placeholder uses a different shade, so bypass it
            // only while this USER selector is visually dimmed.
            g.setColour(sequencerDisabledText(label));
            g.setFont(label.getFont());
            g.drawFittedText(box.getTextWhenNothingSelected(),
                             label.getBorderSize().subtractedFrom(label.getLocalBounds()),
                             label.getJustificationType(), 1, label.getMinimumHorizontalScale());
        }
        else
            juce::LookAndFeel_V4::drawComboBoxTextWhenNothingSelected(g, box, label);
        return;
    }
    juce::LookAndFeel_V4::drawComboBoxTextWhenNothingSelected(g, box, label);
}

void TransformAudioProcessorEditor::LookAndFeel::drawLabel(juce::Graphics& g, juce::Label& label)
{
    if (! sequencerDimmed(label) || label.isBeingEdited())
    {
        juce::LookAndFeel_V4::drawLabel(g, label);
        return;
    }
    g.fillAll(label.findColour(juce::Label::backgroundColourId));
    g.setColour(sequencerDisabledText(label));
    g.setFont(label.getFont());
    g.drawFittedText(label.getText(), label.getBorderSize().subtractedFrom(label.getLocalBounds()),
                     label.getJustificationType(), 1, label.getMinimumHorizontalScale());
}

// The compact controls need a much smaller right-hand arrow reservation
// than the native 30 px. Use the same geometry for painting and text layout.
namespace { constexpr int compactComboArrowSpace = 18; }
void TransformAudioProcessorEditor::LookAndFeel::drawComboBox(
    juce::Graphics& g, int width, int height, bool down, int bx, int by,
    int bw, int bh, juce::ComboBox& box)
{
    const ScopedSequencerGraphicsDim dim(g, box);
    if (!static_cast<bool>(box.getProperties().getWithDefault("compactClosedCombo", false)))
    {
        juce::LookAndFeel_V4::drawComboBox(g,width,height,down,bx,by,bw,bh,box);
        return;
    }
    const juce::Rectangle<float> bounds(0.0f,0.0f,static_cast<float>(width),static_cast<float>(height));
    const float radius = 3.0f;
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(bounds,radius);
    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(bounds.reduced(0.5f),radius,1.0f);
    const float x = static_cast<float>(width) - 10.0f, y = static_cast<float>(height) * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath(x-5.5f,y-2.0f);
    chevron.lineTo(x,y+3.0f);
    chevron.lineTo(x+5.5f,y-2.0f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId).withAlpha(box.isEnabled()?0.9f:0.2f));
    g.strokePath(chevron,juce::PathStrokeType(2.0f));
}

void TransformAudioProcessorEditor::LookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    if (!static_cast<bool>(box.getProperties().getWithDefault("compactClosedCombo", false)))
    {
        juce::LookAndFeel_V4::positionComboBoxText(box,label);
        return;
    }
    label.setBounds(2,1,juce::jmax(0,box.getWidth()-compactComboArrowSpace-2),juce::jmax(0,box.getHeight()-2));
    label.setBorderSize(juce::BorderSize<int>(0,1,0,1));
    label.setFont(getComboBoxFont(box));
}

juce::Label* TransformAudioProcessorEditor::LookAndFeel::createSliderTextBox(juce::Slider& slider)
{
    auto* label = juce::LookAndFeel_V4::createSliderTextBox(slider);
    label->setFont(juce::Font(juce::FontOptions(static_cast<bool>(slider.getProperties().getWithDefault("compactHarmonyReadout", false)) ? 11.5f : 12.5f)));
    return label;
}

void TransformAudioProcessorEditor::LookAndFeel::drawRotarySlider(
    juce::Graphics& g, int x, int y, int width, int height,
    float position, float startAngle, float endAngle, juce::Slider& slider)
{
    const ScopedSequencerGraphicsDim dim(g, slider);
    if (slider.getProperties().contains("animatedNormalised"))
        position = juce::jlimit(0.0f, 1.0f, static_cast<float>(
            slider.getProperties()["animatedNormalised"]));
    const auto knobExtent = static_cast<float>(juce::jmin(width, height));
    const auto standardRadius = knobExtent * 0.40f + 2.0f;
    const auto radius = static_cast<bool>(slider.getProperties().getWithDefault(
        "afterglowTopBarKnob", false))
        ? juce::jmin(standardRadius, knobExtent * 0.5f - 2.0f)
        : standardRadius;
    const auto centre = juce::Point<float>(static_cast<float>(x + width) * 0.5f,
                                           static_cast<float>(y + height) * 0.5f);
    const auto angle = startAngle + position * (endAngle - startAngle);
    // Gate knobs remain editable in OFF but must use the same disabled
    // palette as an inactive modulation sequencer, not dimmed active ink.
    const bool enabled = slider.isEnabled() && ! sequencerDimmed(slider);
    const auto trackColour = enabled ? templateTheme::ink(*this, knobTrackColour) : templateTheme::ink(*this, juce::Colour(0xff25292e));
    const auto bodyColour = enabled ? templateTheme::ink(*this, knobBodyColour) : templateTheme::ink(*this, juce::Colour(0xff202328));
    auto indicatorColour = enabled ? (static_cast<bool>(slider.getProperties().getWithDefault("themeHsl",false))
            ? slider.findColour(juce::Slider::rotarySliderFillColourId)
            : templateTheme::ink(*this, slider.findColour(juce::Slider::rotarySliderFillColourId)))
                                   : templateTheme::ink(*this, juce::Colour(0xff555b63));

    if (enabled && slider.isMouseOverOrDragging())
        indicatorColour = indicatorColour.brighter(0.10f);

    float fillStartAngle = startAngle;
    float fillEndAngle = angle;
    if (static_cast<bool>(slider.getProperties().getWithDefault("hasCentreDetent", false)))
    {
        const double centreDetent = static_cast<double>(slider.getProperties()
            .getWithDefault("centreDetentValue", 0.0));
        const auto normalisedCentre = static_cast<float>(slider.getNormalisableRange()
            .convertTo0to1(centreDetent));
        const float centreAngle = startAngle + normalisedCentre * (endAngle - startAngle);
        fillStartAngle = juce::jmin(angle, centreAngle);
        fillEndAngle = juce::jmax(angle, centreAngle);
    }

    constexpr float ringThickness = 2.0f;
    juce::Path track;
    track.addCentredArc(centre.x, centre.y, radius, radius,
                        0.0f, startAngle, endAngle, true);
    g.setColour(trackColour);
    g.strokePath(track, juce::PathStrokeType(ringThickness,
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));

    if (std::abs(fillEndAngle - fillStartAngle) > 0.0001f)
    {
        juce::Path fill;
        fill.addCentredArc(centre.x, centre.y, radius, radius,
                           0.0f, fillStartAngle, fillEndAngle, true);
        g.setColour(indicatorColour);
        g.strokePath(fill, juce::PathStrokeType(ringThickness,
                                                 juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    g.setColour(bodyColour);
    g.fillEllipse(centre.x - radius * 0.72f,
                  centre.y - radius * 0.72f,
                  radius * 1.44f,
                  radius * 1.44f);
    g.setColour(indicatorColour);
    g.drawLine(centre.x, centre.y,
               centre.x + std::sin(angle) * radius * 0.58f,
               centre.y - std::cos(angle) * radius * 0.58f,
               2.0f);
}

void TransformAudioProcessorEditor::LookAndFeel::drawLinearSlider(
    juce::Graphics& graphics, int x, int y, int width, int height,
    float sliderPosition, float minSliderPosition, float maxSliderPosition,
    juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (slider.getProperties().contains("animatedNormalised"))
    {
        const float animated = juce::jlimit(
            0.0f, 1.0f, static_cast<float>(
                slider.getProperties()["animatedNormalised"]));
        sliderPosition = style == juce::Slider::LinearVertical
            ? static_cast<float>(y + height - 1)
                - animated * static_cast<float>(height - 2)
            : static_cast<float>(x + 1)
                + animated * static_cast<float>(width - 2);
    }
    if (style != juce::Slider::LinearVertical
        && style != juce::Slider::LinearHorizontal)
    {
        juce::LookAndFeel_V4::drawLinearSlider(
            graphics, x, y, width, height, sliderPosition,
            minSliderPosition, maxSliderPosition, style, slider);
        return;
    }

    const bool enabled = slider.isEnabled();
    const auto accent = enabled
        ? (static_cast<bool>(slider.getProperties().getWithDefault("themeHsl", false)) ? slider.findColour(juce::Slider::rotarySliderFillColourId) : templateTheme::ink(*this, slider.findColour(juce::Slider::rotarySliderFillColourId)))
        : templateTheme::ink(*this, juce::Colour(0xff555b63));
    if (style == juce::Slider::LinearHorizontal)
    {
        const float left = static_cast<float>(x + 1);
        const float right = static_cast<float>(x + width - 1);
        const float centreX = 0.5f * (left + right);
        const float centreY = static_cast<float>(y + height / 2);
        graphics.setColour(enabled
            ? templateTheme::ink(*this, juce::Colour(0xffb5bac0)).withAlpha(0.86f)
            : templateTheme::ink(*this, juce::Colour(0xff555b63)).withAlpha(0.58f));
        graphics.drawLine(left, centreY, right, centreY, 1.25f);
        graphics.drawLine(centreX, centreY - 4.0f,
                          centreX, centreY + 4.0f, 1.0f);
        graphics.setColour(accent);
        graphics.fillRoundedRectangle(sliderPosition - 2.0f,
                                      centreY - 6.0f,
                                      4.0f, 12.0f, 1.0f);
        return;
    }

    const float centreX = static_cast<float>(x + width / 2);
    const float top = static_cast<float>(y + 1);
    const float bottom = static_cast<float>(y + height - 1);
    const float centreY = 0.5f * (top + bottom);
    graphics.setColour(enabled
        ? templateTheme::ink(*this, knobTrackColour).withAlpha(0.90f)
        : templateTheme::ink(*this, juce::Colour(0xff555b63)).withAlpha(0.58f));
    graphics.drawLine(centreX, top, centreX, bottom, 1.25f);
    graphics.setColour(accent.withAlpha(enabled ? 0.92f : 0.42f));
    graphics.drawLine(centreX, centreY, centreX, sliderPosition, 2.6f);
    graphics.setColour(enabled
        ? templateTheme::ink(*this, knobTrackColour).withAlpha(0.90f)
        : templateTheme::ink(*this, juce::Colour(0xff555b63)).withAlpha(0.58f));
    graphics.drawLine(centreX - 4.0f, centreY,
                      centreX + 4.0f, centreY, 1.0f);
    graphics.setColour(accent);
    graphics.fillRoundedRectangle(centreX - 6.0f,
                                  sliderPosition - 2.0f,
                                  12.0f, 4.0f, 1.0f);
}

void TransformAudioProcessorEditor::LookAndFeel::drawToggleButton(
    juce::Graphics& g, juce::ToggleButton& button,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool ledOnly = static_cast<bool>(button.getProperties().getWithDefault("ledOnly", false));
    const bool statusLedOnly = static_cast<bool>(
        button.getProperties().getWithDefault("statusLedOnly", false));
    const bool snowflakeIcon = static_cast<bool>(
        button.getProperties().getWithDefault("snowflakeIcon", false));
    const bool sendRoutingIcon = static_cast<bool>(button.getProperties().getWithDefault("sendRoutingIcon",false));
    const bool listIcon = static_cast<bool>(
        button.getProperties().getWithDefault("listIcon", false));
    const bool themeGearIcon = static_cast<bool>(
        button.getProperties().getWithDefault("themeGearIcon", false));
    const int presetArrowDirection = static_cast<int>(
        button.getProperties().getWithDefault("presetArrowDirection", 0));
    const bool saveIcon = static_cast<bool>(
        button.getProperties().getWithDefault("saveIcon", false));
    const bool saveAsIcon = static_cast<bool>(
        button.getProperties().getWithDefault("saveAsIcon", false));
    const bool folderIcon = static_cast<bool>(
        button.getProperties().getWithDefault("folderIcon", false));
    const bool rangeLinkIcon = static_cast<bool>(
        button.getProperties().getWithDefault("rangeLinkIcon", false));
    const bool randomIcon = static_cast<bool>(
        button.getProperties().getWithDefault("randomIcon", false));
    const bool mixLockIcon = static_cast<bool>(
        button.getProperties().getWithDefault("mixLockIcon", false));
    const bool sequencerLabelStyle = static_cast<bool>(
        button.getProperties().getWithDefault("sequencerLabelStyle", false));
    const bool standardTextButton = static_cast<bool>(
        button.getProperties().getWithDefault("standardTextButton", false));
    const bool midiIcon = static_cast<bool>(button.getProperties().getWithDefault("midiLearnIcon", false));
    const bool yellowActive = static_cast<bool>(button.getProperties().getWithDefault("yellowActive", false));
    const int bufferSequenceState=static_cast<int>(button.getProperties().getWithDefault("bufferSeqActive",-1));
    const bool active = bufferSequenceState>=0?bufferSequenceState!=0:static_cast<bool>(button.getProperties().getWithDefault("animatedToggleState",button.getToggleState()));
    // Use the visual state for icon colours without disabling Gate editing.
    const bool dimmed = sequencerDimmed(button);
    const bool enabled = button.isEnabled() && ! dimmed;
    if (dimmed)
    {
        shouldDrawButtonAsHighlighted = false;
        shouldDrawButtonAsDown = false;
    }
    if (static_cast<bool>(button.getProperties().getWithDefault("compactRadioToggle", false)))
    {
        dca::compactRadio::draw(g, button, shouldDrawButtonAsHighlighted,
                                shouldDrawButtonAsDown, [this](juce::Colour c) { return templateTheme::ink(*this,c); });
        return;
    }
    auto activeColour = ledOnly ? templateTheme::ink(*this, juce::Colour(0xffff9363)) : templateTheme::ink(*this, controlAccentColour);
    const auto configuredColour = button.getProperties()
        .getWithDefault("activeColour", juce::var()).toString();
    if (static_cast<bool>(button.getProperties().getWithDefault("sendPinLed",false)))
        activeColour=templateTheme::colour(templateTheme::getPalette(*this),templateTheme::sendPinLed);
    else if (configuredColour.isNotEmpty())
        activeColour = templateTheme::ink(*this, juce::Colour::fromString(configuredColour));

    if (shouldDrawButtonAsHighlighted)
        activeColour = activeColour.brighter(0.10f);
    if (shouldDrawButtonAsDown)
        activeColour = activeColour.darker(0.15f);

    // Identical M/T indicator geometry and colours to Afterglow v1.97.8
    // Freeze Mode; active means T (the Transform Latch parameter is zero).
    if (static_cast<bool>(button.getProperties().getWithDefault("bufferHoldModeLed", false)))
    {
        const auto led = juce::Rectangle<float>(
            dca::compactRadio::smallSequencerDiameter,
            dca::compactRadio::smallSequencerDiameter)
            .withCentre({ bounds.getCentreX(), 18.0f });
        if (active && enabled)
        {
            g.setColour(activeColour.withAlpha(0.20f));
            g.fillEllipse(dca::compactRadio::unclippedGlow(led, bounds));
        }
        g.setColour(active && enabled ? activeColour
                                      : templateTheme::ink(*this, juce::Colour(0xff343940)));
        g.fillEllipse(led);
        g.setColour(active && enabled ? activeColour.brighter(0.30f)
                                      : templateTheme::ink(*this, juce::Colour(0xff596069)));
        g.drawEllipse(led, 1.0f);
        g.setColour(templateTheme::ink(*this, knobLabelColour));
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        g.drawText(active ? "T" : "M", 0, 0, button.getWidth(), 12,
                   juce::Justification::centred, false);
        return;
    }

    // Module selection has its own gold style; the embedded power LED is
    // a separate child button and does not affect the selected tab.
    if (static_cast<bool>(button.getProperties().getWithDefault("moduleTabStyle", false)))
    {
        const auto buttonBounds = bounds.reduced(0.5f);
        auto fill = active ? templateTheme::ink(*this, juce::Colour(0xff47432c)) : templateTheme::ink(*this, juce::Colour(0xff242a30));
        auto border = active ? templateTheme::ink(*this, knobIndicatorColour) : templateTheme::ink(*this, juce::Colour(0xff59616a));
        if (shouldDrawButtonAsHighlighted)
        {
            fill = fill.brighter(0.12f);
            border = border.brighter(0.15f);
        }
        if (shouldDrawButtonAsDown)
            fill = fill.darker(0.15f);
        g.setColour(enabled ? fill : fill.interpolatedWith(templateTheme::ink(*this, juce::Colour(0xff242a30)), 0.8f));
        g.fillRoundedRectangle(buttonBounds, 3.0f);
        g.setColour(enabled ? border : templateTheme::ink(*this, juce::Colour(0xff59616a)).withAlpha(0.55f));
        g.drawRoundedRectangle(buttonBounds, 3.0f, 1.0f);
        g.setColour(enabled ? (active ? templateTheme::ink(*this, knobIndicatorColour).brighter(0.12f)
                           : templateTheme::ink(*this, knobValueColour)) : templateTheme::ink(*this, knobValueColour).withAlpha(0.55f));
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        auto textBounds = button.getLocalBounds().reduced(4, 2);
        if (!static_cast<bool>(button.getProperties().getWithDefault("customTuneNote", false)))
        {
            textBounds = button.getLocalBounds().withTrimmedLeft(17).withTrimmedRight(1).reduced(0, 2);
            g.drawText(button.getButtonText(), textBounds, juce::Justification::centred, false);
        }
        else
            g.drawFittedText(button.getButtonText(), textBounds, juce::Justification::centred, 1);
        return;
    }

    if (rangeLinkIcon)
    {
        paintCircularLinkButton(g, button, active, enabled, shouldDrawButtonAsHighlighted,
                                shouldDrawButtonAsDown);
        return;
    }

    if (snowflakeIcon || listIcon || sendRoutingIcon || themeGearIcon || presetArrowDirection != 0
        || saveIcon || saveAsIcon || folderIcon || rangeLinkIcon
        || randomIcon || mixLockIcon || standardTextButton || midiIcon)
    {
        const auto buttonBounds = bounds.reduced(0.5f);
        if (! mixLockIcon)
        {
            g.setColour(active && enabled ? (yellowActive ? templateTheme::ink(*this, juce::Colour(0xff47432c)) : activeColour.darker(0.32f))
                                         : templateTheme::ink(*this, juce::Colour(0xff242a30)));
            g.fillRoundedRectangle(buttonBounds, 3.0f);
            g.setColour(active && enabled ? (yellowActive ? templateTheme::ink(*this, knobIndicatorColour) : activeColour.brighter(0.12f))
                                         : (shouldDrawButtonAsHighlighted
                                                ? templateTheme::ink(*this, knobLabelColour)
                                                : templateTheme::ink(*this, juce::Colour(0xff59616a))));
            g.drawRoundedRectangle(buttonBounds, 3.0f, 1.0f);
        }

        const auto iconColour = mixLockIcon
            ? (active && enabled ? activeColour
                                 : templateTheme::ink(*this, juce::Colour(0xff69717b)))
            : presetArrowDirection != 0
            ? templateTheme::ink(*this, knobIndicatorColour).withAlpha(enabled ? 0.9f : 0.2f)
            : (enabled
                   ? (active ? (yellowActive ? templateTheme::ink(*this, knobIndicatorColour).brighter(0.12f) : juce::Colours::white) : templateTheme::ink(*this, knobValueColour))
                   : templateTheme::ink(*this, knobLabelColour).darker(0.45f));
        g.setColour(iconColour);
        if (mixLockIcon)
        {
            const auto centre = bounds.getCentre();
            const auto body = juce::Rectangle<float>(10.0f, 8.0f)
                .withCentre(centre.translated(0.0f, 2.5f));
            const auto shackle = juce::Rectangle<float>(7.0f, 8.0f)
                .withCentre(centre.translated(0.0f, -2.0f));
            g.drawRoundedRectangle(shackle, 3.5f, 1.5f);
            g.fillRoundedRectangle(body, 1.5f);
            g.setColour(templateTheme::ink(*this, juce::Colour(0xff242a30)));
            g.fillEllipse(centre.x - 1.0f, centre.y + 1.0f,
                          2.0f, 2.0f);
        }
        else if (midiIcon)
        {
            transform::artwork::drawMidiLearnIcon(g, bounds, iconColour);
        }
        else if (randomIcon)
        {
            g.setFont(juce::Font(juce::FontOptions(
                15.0f, juce::Font::bold)));
            g.drawText("!!!", button.getLocalBounds(),
                       juce::Justification::centred, false);
        }
        else if (standardTextButton)
        {
            g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
            if (static_cast<bool>(button.getProperties().getWithDefault("nativeBufferTextButton",false)))
            {
                const auto assigned=button.getProperties().getWithDefault("bufferSeqAccent",juce::String()).toString();
                if (assigned.isNotEmpty() && enabled) g.setColour(juce::Colour::fromString(assigned));
                g.drawText(button.getButtonText(),button.getLocalBounds().reduced(2,2),
                           juce::Justification::centred,false);
            }
            else
                g.drawFittedText(button.getButtonText(),
                                 (static_cast<bool>(button.getProperties().getWithDefault("hasSequencerPower", false))
                                     ? button.getLocalBounds().withTrimmedLeft(16)
                                     : button.getLocalBounds()).reduced(5, 2),
                                 juce::Justification::centred, 1);
        }
        else if (rangeLinkIcon)
        {
            const auto centre = bounds.getCentre();
            const float iconScale = static_cast<bool>(
                button.getProperties().getWithDefault(
                    "compactRangeLink", false)) ? 0.75f : 1.0f;
            const auto upper = juce::Rectangle<float>(
                10.0f * iconScale, 7.0f * iconScale)
                .withCentre(centre.translated(-3.5f * iconScale,
                                              -2.5f * iconScale));
            const auto lower = juce::Rectangle<float>(
                10.0f * iconScale, 7.0f * iconScale)
                .withCentre(centre.translated(3.5f * iconScale,
                                              2.5f * iconScale));
            g.drawRoundedRectangle(upper, 3.0f * iconScale,
                                   1.4f * iconScale);
            g.drawRoundedRectangle(lower, 3.0f * iconScale,
                                   1.4f * iconScale);
            g.drawLine(centre.x - 2.0f * iconScale,
                       centre.y - 1.5f * iconScale,
                       centre.x + 2.0f * iconScale,
                       centre.y + 1.5f * iconScale,
                       1.4f * iconScale);
        }
        else if (snowflakeIcon)
        {
            const auto centre = bounds.getCentre();
            const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight())
                               * 0.275f;
            for (int axis = 0; axis < 3; ++axis)
            {
                const float angle = static_cast<float>(axis)
                                  * juce::MathConstants<float>::pi / 3.0f;
                const juce::Point<float> direction(std::cos(angle),
                                                    std::sin(angle));
                g.drawLine(centre.x - direction.x * radius,
                           centre.y - direction.y * radius,
                           centre.x + direction.x * radius,
                           centre.y + direction.y * radius, 1.5f);
            }
            g.fillEllipse(centre.x - 1.25f, centre.y - 1.25f, 2.5f, 2.5f);
        }
        else if (themeGearIcon)
        {
            templateTheme::drawGearIcon(g, bounds);
        }
        else if (sendRoutingIcon)
        {
            const auto c=bounds.getCentre();
            // A signal branching to three output sockets.
            g.drawLine(c.x-6.0f,c.y,c.x-1.0f,c.y,1.5f);
            g.drawLine(c.x-1.0f,c.y-5.0f,c.x-1.0f,c.y+5.0f,1.5f);
            g.fillEllipse(c.x-8.0f,c.y-1.75f,3.5f,3.5f);
            for(int row=-1;row<=1;++row)
            {
                const float y=c.y+5.0f*static_cast<float>(row);
                g.drawLine(c.x-1.0f,y,c.x+5.0f,y,1.5f);
                g.fillEllipse(c.x+4.0f,y-1.75f,3.5f,3.5f);
            }
        }
        else if (listIcon)
        {
            const float left = bounds.getX() + bounds.getWidth() * 0.26f;
            const float lineLeft = bounds.getX() + bounds.getWidth() * 0.43f;
            const float lineRight = bounds.getRight() - bounds.getWidth() * 0.22f;
            for (int row = 0; row < 3; ++row)
            {
                const float y = bounds.getY() + bounds.getHeight()
                              * (0.31f + static_cast<float>(row) * 0.19f);
                g.fillEllipse(left - 1.25f, y - 1.25f, 2.5f, 2.5f);
                g.drawLine(lineLeft, y, lineRight, y, 1.5f);
            }
        }
        else if (presetArrowDirection != 0)
        {
            const auto centre = bounds.getCentre();
            const float arrowScale = static_cast<bool>(
                button.getProperties().getWithDefault(
                    "compactPresetArrow", false)) ? 0.75f : 1.0f;
            const float innerOffset = 2.0f * arrowScale;
            const float pointOffset = 3.0f * arrowScale;
            const float halfHeight = 7.0f * arrowScale;
            juce::Path arrow;
            if (presetArrowDirection < 0)
            {
                arrow.startNewSubPath(centre.x + innerOffset,
                                      centre.y - halfHeight);
                arrow.lineTo(centre.x - pointOffset, centre.y);
                arrow.lineTo(centre.x + innerOffset,
                             centre.y + halfHeight);
            }
            else
            {
                arrow.startNewSubPath(centre.x - innerOffset,
                                      centre.y - halfHeight);
                arrow.lineTo(centre.x + pointOffset, centre.y);
                arrow.lineTo(centre.x - innerOffset,
                             centre.y + halfHeight);
            }
            g.strokePath(arrow, juce::PathStrokeType(2.0f * arrowScale));
        }
        else if (folderIcon)
        {
            const auto icon = juce::Rectangle<float>(14.0f, 10.0f)
                .withCentre(bounds.getCentre().translated(0.0f, 1.0f));
            g.fillRoundedRectangle(icon, 1.5f);
            g.fillRect(icon.getX() + 1.5f, icon.getY() - 2.0f,
                       5.0f, 3.0f);
        }
        else
        {
            const auto icon = bounds.withSizeKeepingCentre(14.0f, 14.0f);

            g.drawRoundedRectangle(icon, 1.5f, 1.4f);
            g.fillRect(icon.getX() + 3.0f, icon.getY(),
                       icon.getWidth() - 6.0f, 5.0f);
            g.setColour(templateTheme::ink(*this, juce::Colour(0xff242a30)));
            g.fillRect(icon.getX() + 5.0f, icon.getY() + 1.0f,
                       icon.getWidth() - 9.0f, 3.0f);
            g.setColour(iconColour);
            g.drawRect(icon.getX() + 3.5f, icon.getBottom() - 7.0f,
                       icon.getWidth() - 7.0f, 5.0f, 1.2f);

            if (saveAsIcon)
            {
                const auto pencilStart = juce::Point<float>(
                    icon.getRight() - 4.0f, icon.getBottom() + 2.5f);
                const auto pencilEnd = juce::Point<float>(
                    icon.getRight() + 3.0f, icon.getBottom() - 4.5f);
                g.drawLine({ pencilStart, pencilEnd }, 2.8f);
                g.fillEllipse(pencilEnd.x - 1.6f, pencilEnd.y - 1.6f,
                              3.2f, 3.2f);
                g.drawLine(pencilStart.x - 1.3f, pencilStart.y + 1.3f,
                           pencilStart.x + 1.3f, pencilStart.y - 1.3f,
                           1.3f);
            }
        }
        return;
    }

    const bool centredLed = ledOnly || statusLedOnly;
    const bool modulePowerLed = static_cast<bool>(button.getProperties().getWithDefault("modulePowerLed", false));
    const bool harmonyRadio = static_cast<bool>(button.getProperties().getWithDefault("harmonyRadioStyle", false));
    const float configuredLedDiameter = static_cast<float>(
        button.getProperties().getWithDefault("ledDiameter", -1.0f));
    const float diameter = configuredLedDiameter > 0.0f
                         ? configuredLedDiameter
                         : modulePowerLed ? dca::compactRadio::modulePowerDiameter
                         : statusLedOnly
                           ? (button.getProperties().contains("sequencerBankPower") || button.getProperties().getWithDefault("midiLearnId", juce::var()).toString() == "sequencerMasterEnabled" ? dca::compactRadio::smallSequencerDiameter : juce::jmin(bounds.getWidth(), bounds.getHeight()) - 6.0f)
                           : ledOnly
                             ? juce::jmin(bounds.getWidth(), bounds.getHeight()) - 6.0f
                             : dca::compactRadio::labelLedDiameter(button);
    const juce::Font toggleFont(sequencerLabelStyle
        ? juce::FontOptions(harmonyRadio ? 9.0f : 10.5f, juce::Font::bold)
        : juce::FontOptions(11.0f));
    const float textWidth = statusLedOnly ? 0.0f
        : juce::GlyphArrangement::getStringWidth(toggleFont, button.getButtonText());
    const float contentWidth = diameter + 5.0f + textWidth;
    const float contentX = bounds.getCentreX() - contentWidth * 0.5f;
    const float fixedLedCentreX = static_cast<float>(button.getProperties()
        .getWithDefault("fixedLedCentreX", -1.0f));
    const juce::Point<float> centre = centredLed
        ? bounds.getCentre()
        : juce::Point<float>(fixedLedCentreX >= 0.0f
                                 ? fixedLedCentreX
                                 : contentX + diameter * 0.5f,
                             bounds.getCentreY());
    const auto ledBounds = juce::Rectangle<float>(diameter, diameter).withCentre(centre);
    const auto targetAccent=button.getProperties().getWithDefault("powerTargetAccent",juce::String()).toString();
    if(targetAccent.isNotEmpty())
    {
        g.setColour(juce::Colour::fromString(targetAccent));
        g.drawEllipse(ledBounds.expanded(2.0f),1.0f);
    }
    const bool dimLabelLed = ! centredLed && sequencerLabelStyle && sequencerDimmed(button);
    if (dimLabelLed)
        g.beginTransparencyLayer(sequencerDisabledOpacity);
    if (active && enabled)
    {
        g.setColour(activeColour.withAlpha(0.20f));
        g.fillEllipse(modulePowerLed ? ledBounds.expanded(2.0f) : dca::compactRadio::unclippedGlow(ledBounds, bounds));
    }

    if (statusLedOnly)
    {
        const auto disabledActiveColour = activeColour.darker(0.72f);
        g.setColour(enabled
            ? (active ? activeColour : templateTheme::ink(*this, juce::Colour(0xff343940)))
            : (active ? disabledActiveColour : templateTheme::ink(*this, juce::Colour(0xff282c31))));
        g.fillEllipse(ledBounds);
        g.setColour(enabled
            ? (active ? activeColour.brighter(0.30f) : templateTheme::ink(*this, juce::Colour(0xff596069)))
            : (active ? disabledActiveColour.brighter(0.12f)
                      : templateTheme::ink(*this, juce::Colour(0xff41474e))));
        g.drawEllipse(ledBounds, 1.0f);
        if (button.getButtonText().isNotEmpty())
        {
            g.setColour(enabled
                ? (active ? templateTheme::ink(*this, juce::Colour(0xff17201b)) : templateTheme::ink(*this, knobValueColour))
                : templateTheme::ink(*this, knobValueColour).darker(0.45f));
            g.setFont(juce::Font(juce::FontOptions(8.0f, juce::Font::bold)));
            g.drawText(button.getButtonText(), ledBounds.toNearestInt(),
                       juce::Justification::centred, false);
        }
        return;
    }

    if (ledOnly)
    {
        g.setColour(templateTheme::ink(*this, juce::Colour(0xff24282e)));
        g.fillEllipse(ledBounds);
        g.setColour(active ? activeColour : templateTheme::ink(*this, juce::Colour(0xff69717b)));
        g.drawEllipse(ledBounds, 1.0f);

        const float iconRadius = diameter * 0.285f;
        const float gapAngle = juce::MathConstants<float>::pi * 0.23f;
        juce::Path powerRing;
        powerRing.addCentredArc(centre.x, centre.y, iconRadius, iconRadius, 0.0f,
                               gapAngle,
                               juce::MathConstants<float>::twoPi - gapAngle,
                               true);
        g.strokePath(powerRing, juce::PathStrokeType(1.8f,
                                                     juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        g.drawLine(centre.x, centre.y - iconRadius * 0.82f,
                   centre.x, centre.y + iconRadius * 0.10f, 1.8f);
        return;
    }

    g.setColour(harmonyRadio ? templateTheme::ink(*this, juce::Colour(0xff24282e)) : (active ? activeColour : templateTheme::ink(*this, juce::Colour(0xff343940))));
    g.fillEllipse(ledBounds);
    g.setColour(active ? activeColour.brighter(0.30f) : templateTheme::ink(*this, juce::Colour(0xff596069)));
    g.drawEllipse(ledBounds, 1.0f);

    if (harmonyRadio && active) { g.setColour(activeColour); g.fillEllipse(ledBounds.reduced(2.5f)); }
    if (dimLabelLed)
        g.endTransparencyLayer();
    g.setColour(dimLabelLed ? sequencerDisabledText(button)
        : (button.isEnabled() ? button.findColour(juce::ToggleButton::textColourId)
                              : templateTheme::ink(*this, knobLabelColour).darker(0.35f)));
    g.setFont(toggleFont);
    const int textX = juce::roundToInt(fixedLedCentreX >= 0.0f
        ? centre.x + diameter * 0.5f + 5.0f
        : contentX + diameter + 5.0f);
    g.drawFittedText(button.getButtonText(), textX, 0,
                     juce::jmax(0, button.getWidth() - textX), button.getHeight(),
                     juce::Justification::centredLeft, 1);
}

void TransformAudioProcessorEditor::LookAndFeel::getIdealPopupMenuSectionHeaderSizeWithOptions(
    const juce::String& text, int standardMenuItemHeight,
    int& idealWidth, int& idealHeight, const juce::PopupMenu::Options& options)
{
    if (!useZoomPopup)
    {
        juce::LookAndFeel_V4::getIdealPopupMenuSectionHeaderSizeWithOptions(
            text, standardMenuItemHeight, idealWidth, idealHeight, options);
        return;
    }
    const int rowHeight = options.getStandardItemHeight() > 0
        ? options.getStandardItemHeight() : standardMenuItemHeight;
    getIdealPopupMenuItemSizeWithOptions(
        text, false, rowHeight,
        idealWidth, idealHeight, options);
    if (rowHeight > 0)
        idealHeight = rowHeight;
}

void TransformAudioProcessorEditor::LookAndFeel::drawPopupMenuItem(
    juce::Graphics& g, const juce::Rectangle<int>& area,
    bool isSeparator, bool isActive, bool isHighlighted, bool isTicked,
    bool hasSubMenu, const juce::String& text,
    const juce::String& shortcutKeyText, const juce::Drawable* icon,
    const juce::Colour* textColour)
{
    const auto insetArea = area.withTrimmedLeft(3).withTrimmedRight(3);
    juce::LookAndFeel_V4::drawPopupMenuItem(
        g, insetArea, isSeparator, isActive, isHighlighted, isTicked,
        hasSubMenu, text, shortcutKeyText, icon, textColour);
}

void TransformAudioProcessorEditor::LookAndFeel::drawPopupMenuSectionHeader(
    juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& sectionName)
{
    if (!useZoomPopup)
    {
        juce::LookAndFeel_V4::drawPopupMenuSectionHeader(g, area, sectionName);
        return;
    }
    auto font = getPopupMenuFont();
    const auto itemTextBounds = area.reduced(1);
    font.setHeight(juce::jmin(
        font.getHeight(),
        static_cast<float>(itemTextBounds.getHeight()) / 1.3f));
    g.setFont(font.boldened());
    g.setColour(findColour(juce::PopupMenu::headerTextColourId));
    g.drawFittedText(sectionName, area.reduced(12, 0),
                     juce::Justification::centredLeft, 1, 1.0f);
}

void TransformAudioProcessorEditor::LookAndFeel::drawPopupMenuBackground(
    juce::Graphics& g, int width, int height)
{
    g.fillAll(templateTheme::ink(*this, juce::Colour(0xff14181d)));
    g.setColour(useZoomPopup ? templateTheme::colour(getThemePalette(), templateTheme::effectAccent)
        : templateTheme::resolve(getThemePalette(), templateTheme::effectAccent, getPopupBorderColour()));
    g.drawRect(0, 0, width, height, 2);
}

juce::PopupMenu::Options
TransformAudioProcessorEditor::LookAndFeel::getOptionsForComboBoxPopupMenu(
    juce::ComboBox& box, juce::Label& label)
{
    return juce::PopupMenu::Options()
        .withTargetComponent(&box)
        .withTargetScreenArea(box.getScreenBounds())
        .withPreferredPopupDirection(
            juce::PopupMenu::Options::PopupDirection::downwards)
        .withMinimumWidth(box.getWidth())
        .withMaximumNumColumns(1)
        .withStandardItemHeight(label.getHeight());
}

// Overlay is editor-owned and never intercepts input outside outlined targets.
class TransformAudioProcessorEditor::MidiLearnOverlay final : public juce::Component
{
public:
    explicit MidiLearnOverlay(TransformAudioProcessorEditor& e) : editor(e)
    {
        setMouseCursor(juce::MouseCursor::NormalCursor);
    }
    void refresh()
    {
        std::vector<Target> next;
        const auto add = [&](juce::Component& component, const juce::String& id, juce::Rectangle<int> local, bool circle)
        {
            if (id.isEmpty() || !component.isShowing() || !component.isEnabled()
                || !editor.processor.isMidiLearnTarget(id)) return;
            auto b = getLocalArea(&component, local).toFloat();
            if (b.isEmpty()) return;
            // A pinned knob and its panel original share the MIDI CC ID,
            // not their hit area. Never union separated control rectangles.
            for (const auto& t : next)
                if (t.id == id && t.bounds == b && t.circle == circle) return;
            next.push_back({ id, b, circle, editor.processor.getMidiLearnCC(id), editor.processor.getArmedMidiLearn() == id });
        };
        const auto scan = [&](const auto& self, juce::Component& parent) -> void
        {
            for (int i = 0; i < parent.getNumChildComponents(); ++i)
            {
                auto* child = parent.getChildComponent(i);
                if (child == this || !child->isShowing()) continue;
                const auto id = child->getProperties().getWithDefault("midiLearnId", juce::var()).toString();
                if (id.isNotEmpty())
                {
                    if (auto* slider = dynamic_cast<juce::Slider*>(child))
                    {
                        const auto style = slider->getSliderStyle();
                        const bool rotary = style == juce::Slider::Rotary || style == juce::Slider::RotaryHorizontalDrag
                            || style == juce::Slider::RotaryVerticalDrag || style == juce::Slider::RotaryHorizontalVerticalDrag;
                        auto b = slider->getLookAndFeel().getSliderLayout(*slider).sliderBounds;
                        if (rotary)
                        {
                            const auto size = juce::jmin(b.getWidth(), b.getHeight());
                            const int diameter = juce::jmin(size, juce::roundToInt(size * 0.8f + 7.0f));
                            b = juce::Rectangle<int>(diameter, diameter).withCentre(b.getCentre());
                        }
                        add(*child, id, b, rotary);
                    }
                    else if (dynamic_cast<CircularTextToggle*>(child)!=nullptr)
                        add(*child,id,child->getLocalBounds(),true);
                    else if (dynamic_cast<SequencerPowerToggle*>(child)!=nullptr)
                    {
                        const int d=juce::roundToInt(static_cast<float>(child->getProperties().getWithDefault("ledDiameter",8.0f)));
                        add(*child,id,juce::Rectangle<int>(d,d).withCentre(child->getLocalBounds().getCentre()),true);
                    }
                    else if (static_cast<bool>(child->getProperties().getWithDefault("sequencerBankPower", false)))
                        add(*child, id, juce::Rectangle<int>(8, 8).withCentre(child->getLocalBounds().getCentre()), true);
                    else add(*child, id, child->getLocalBounds(), false);
                    continue;
                }
                self(self, *child);
            }
        };
        scan(scan, editor.content);
        if (editor.sequencerOpen && editor.sequencerPanel != nullptr) editor.sequencerPanel->visitMidiTargetDials(add);
        if (next != targets)
        {
            targets = std::move(next);
            repaint();
            updateMouseCursor();
        }
    }
    bool hitTest(int, int) override
    {
        // Receive mouse moves across the whole panel so underlying controls
        // cannot show their own hand cursor outside a MIDI target.
        return true;
    }
    juce::MouseCursor getMouseCursor() override
    {
        // JUCE queries this when the mouse moves, including inside a single
        // overlay component. Use the real local outline hit test, not a cached
        // cursor state or the rectangular bounding box of a rotary.
        return juce::MouseCursor(find(getMouseXYRelative().toFloat(), false) != nullptr
            ? juce::MouseCursor::PointingHandCursor
            : juce::MouseCursor::NormalCursor);
    }
    void mouseEnter(const juce::MouseEvent&) override { updateMouseCursor(); }
    void mouseMove(const juce::MouseEvent&) override { updateMouseCursor(); }
    void mouseDrag(const juce::MouseEvent&) override { updateMouseCursor(); }
    void mouseDown(const juce::MouseEvent& event) override
    {
        const auto* target = find(event.position);
        if (target == nullptr) return;
        const auto id = target->id;
        if (event.mods.isRightButtonDown())
        {
            editor.processor.clearMidiLearn(id);
            editor.information.setText("MIDI LEARN | Assignment cleared.", juce::dontSendNotification);
        }
        else if (event.mods.isLeftButtonDown())
        {
            editor.processor.armMidiLearn(id);
            const auto* parameter = editor.processor.parameters.getParameter(id);
            if (transform::sequencer::baseId(id) == "sequencerStepNudge" || id == "sequencerGateNudge")
                editor.information.setText("MIDI LEARN | Turn an absolute MIDI CC knob for "
                    + juce::String(transform::sequencer::baseId(id) == "sequencerStepNudge" ? "STEPS" : "GATE") + " nudge.",
                    juce::dontSendNotification);
            else
                editor.information.setText("MIDI LEARN | Move a MIDI controller for " + (parameter != nullptr ? parameter->getName(64) : (transform::sequencer::baseId(id) == "sequencerWaveform" ? juce::String("WAVEFORM") : juce::String("USER"))) + ".", juce::dontSendNotification);
        }
        refresh();
    }
    void paint(juce::Graphics& g) override
    {
        for (const auto& target : targets)
        {
            const auto colour = target.armed ? templateTheme::ink(*this, juce::Colour(0xffffd46a)) : templateTheme::ink(*this, juce::Colour(0xff69bfff));
            g.setColour(colour.withAlpha(target.cc >= 0 || target.armed ? 1.0f : 0.7f));
            if (target.circle) g.drawEllipse(target.bounds, 1.5f);
            else g.drawRoundedRectangle(target.bounds, 2.0f, 1.3f);
            if (target.cc >= 0)
            {
                const auto badge = juce::Rectangle<float>(22.0f, 12.0f).withCentre(
                    { target.bounds.getCentreX(), target.bounds.getBottom() - 3.0f });
                g.setColour(templateTheme::ink(*this, juce::Colour(0xff316b9f)));
                g.fillRoundedRectangle(badge, 3.0f);
                g.setColour(templateTheme::ink(*this, juce::Colour(0xffa8d8ff)));
                g.drawRoundedRectangle(badge, 3.0f, 0.8f);
                g.setColour(juce::Colours::white);
                g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
                g.drawText(juce::String(target.cc), badge.toNearestInt(), juce::Justification::centred, false);
            }
        }
    }
private:
    struct Target
    {
        juce::String id;
        juce::Rectangle<float> bounds;
        bool circle;
        int cc;
        bool armed;
        bool operator==(const Target& t) const { return id == t.id && bounds == t.bounds && circle == t.circle && cc == t.cc && armed == t.armed; }
    };
    const Target* find(juce::Point<float> point, bool includeBadge = true) const
    {
        for (auto it = targets.rbegin(); it != targets.rend(); ++it)
        {
            bool inside = it->bounds.contains(point);
            if (inside && it->circle)
            {
                const auto centre = it->bounds.getCentre();
                const auto dx = point.x - centre.x;
                const auto dy = point.y - centre.y;
                const auto radius = it->bounds.getWidth() * 0.5f;
                inside = dx * dx + dy * dy <= radius * radius;
            }
            if (inside || (includeBadge && it->cc >= 0
                && juce::Rectangle<float>(22.0f, 12.0f)
                    .withCentre({ it->bounds.getCentreX(),
                                  it->bounds.getBottom() - 3.0f })
                    .contains(point)))
                return &*it;
        }
        return nullptr;
    }
    TransformAudioProcessorEditor& editor;
    std::vector<Target> targets;
};

void TransformAudioProcessorEditor::setMidiLearnOpen(bool open)
{
    if (midiLearnOverlay == nullptr) return;
    midiLearnButton.setToggleState(open, juce::dontSendNotification);
    midiLearnOverlay->setVisible(open);
    if (open)
    {
        midiLearnOverlay->setBounds(content.getLocalBounds());
        midiLearnOverlay->toFront(false);
        // Keep the mode switch available above the full-panel overlay.
        midiLearnButton.toFront(false);
        midiLearnOverlay->refresh();
        information.setText("MIDI LEARN | Click a highlighted control, then move a MIDI CC controller. Right-click to clear.", juce::dontSendNotification);
    }
    else processor.cancelMidiLearn();
    // Refresh even if the pointer is stationary when entering/leaving Learn.
    updateMouseCursor();
}

TransformAudioProcessorEditor::TransformAudioProcessorEditor(TransformAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p),
      backgroundImage(loadThemeBackgroundImage())
{
    processor.serviceComponentTheme(true);
    const auto storedSettings = loadInterfaceSettings();
    const auto presetsDirectory = TransformAudioProcessor::getPresetsDirectory();
    loadFavouritePresets();
    const auto storedPresetFile = processor.getCurrentPresetFile();
    const auto storedPresetFolder = storedPresetFile.getParentDirectory();
    if (storedPresetFile != juce::File()
        && (storedPresetFolder == presetsDirectory
            || storedPresetFolder.isAChildOf(presetsDirectory)))
    {
        currentPresetFile = storedPresetFile;
        selectedPresetFolder = storedPresetFolder;
    }

    // Decode the embedded PNG once per editor; never use ImageCache or a static image.
    const auto logoImage = juce::ImageFileFormat::loadFrom(
        BinaryData::logo_png, static_cast<size_t>(BinaryData::logo_pngSize));
    if (logoImage.isValid())
    {
        auto drawable = std::make_unique<juce::DrawableImage>();
        drawable->setImage(logoImage);
        logoDrawable = std::move(drawable);
    }
    lookAndFeel.setThemePalette(processor.componentPalette());
    zoomLookAndFeel.setThemePalette(processor.componentPalette());
    lookAndFeel.setPopupBorderColourProvider([this] { return filterAccent(1); });
    zoomLookAndFeel.setPopupBorderColourProvider([this] { return filterAccent(1); });
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(content);
    content.addMouseListener(this, true);
    content.setInterceptsMouseClicks(false, true);

    logoHitArea.setName("Zoom");
    logoHitArea.setTooltip("Choose the interface zoom percentage");
    logoHitArea.setInterceptsMouseClicks(true, false);
    logoHitArea.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    logoHitArea.setTriggeredOnMouseDown(false);
    logoHitArea.onClick = [this] { showZoomMenu(); };
    content.addAndMakeVisible(logoHitArea);

    versionLabel.setText("v" + juce::String(JucePlugin_VersionString),
                         juce::dontSendNotification);
    versionLabel.setJustificationType(juce::Justification::centred);
    versionLabel.setColour(juce::Label::textColourId, knobIndicatorColour);
    versionLabel.setFont(juce::Font(juce::FontOptions(8.5f,
                                                     juce::Font::bold)));
    content.addAndMakeVisible(versionLabel);

    mixDial = addDial(
        "mix", "MIX",
        "Blend dry and processed audio.");
    mixDial->slider.setCentreDetent(50.0);
    mixDial->slider.setDoubleClickReturnValue(true, 50.0);
    mixDial->slider.textFromValueFunction = [](double value)
    {
        const double signedValue = 2.0 * value - 100.0;
        return juce::String(signedValue, 1) + "%";
    };
    mixDial->slider.valueFromTextFunction = [](const juce::String& text)
    { return juce::jlimit(0.0, 100.0, 50.0 + 0.5 * static_cast<double>(text.getFloatValue())); };
    mixDial->slider.updateText();
    outputDial = addDial(
        "output", "OUT",
        "Adjust the final output level. 0 dB is unity gain.");
    outputDial->slider.setDoubleClickReturnValue(true, 0.0);
    themeDial = addDial(
        "", "THEME",
        "Fade from artwork to the selected theme gradient.",
        false);
    themeDial->label.setJustificationType(juce::Justification::centred);
    themeDial->slider.setRange(0.0, 100.0, 0.1);
    themeDial->slider.setValue(processor.componentPalette().themePercent.value_or(50.0),
                               juce::dontSendNotification);
    themeDial->slider.setDoubleClickReturnValue(true, 50.0);
    themeDial->slider.onInitReset = [this]
    {
        themeDial->slider.setValue(50.0, juce::sendNotificationSync);
    };
    themeDial->slider.setTextBoxStyle(
        juce::Slider::NoTextBox, false, 0, 0);
    themeDial->slider.getProperties().set("afterglowTopBarKnob", true);
    themeDial->slider.onValueChange = [this]
    {
        auto& theme = processor.componentPalette();
        const bool pendingExternalRefresh = observedThemeRevision != processor.componentThemeRevision();
        const auto value = themeDial->slider.getValue();
        if (theme.themePercent != value)
        {
            theme.themePercent = value;
            processor.componentThemeChanged();
        }
        if (pendingExternalRefresh)
        {
            refreshComponentTheme();
            if (componentThemeEditor != nullptr) componentThemeEditor->refresh(true);
        }
        else
            observedThemeRevision = processor.componentThemeRevision();
        information.setText(
            "THEME | Fade from artwork to the selected theme gradient.",
            juce::dontSendNotification);
        repaint();
        if (sequencerPanel != nullptr) sequencerPanel->repaint();
    };

    browserMixDial = addDial(
        "mix", "MIX",
        "Adjust the main Mix level while the preset browser is open.");
    browserMixDial->parameterId.clear();
    browserMixDial->slider.onSavedStateReset = [this]
    {
        return restoreDialFromSavedState(*mixDial);
    };
    browserMixDial->label.parameterIdProvider = {};
    browserMixDial->label.setInterceptsMouseClicks(true, false);
    browserMixDial->slider.setTextBoxStyle(
        juce::Slider::NoTextBox, false, 0, 0);
    browserMixDial->slider.getProperties().set("afterglowTopBarKnob", true);
    browserMixDial->slider.setCentreDetent(50.0);
    browserMixDial->slider.setDoubleClickReturnValue(true, 50.0);
    browserMixDial->slider.textFromValueFunction = [](double value)
    {
        const double signedValue = 2.0 * value - 100.0;
        return juce::String(signedValue, 1) + "%";
    };
    browserMixDial->slider.valueFromTextFunction = [](const juce::String& text)
    { return juce::jlimit(0.0, 100.0, 50.0 + 0.5 * static_cast<double>(text.getFloatValue())); };
    browserMixDial->slider.updateText();
    browserMixDial->slider.setVisible(false);
    browserMixDial->label.setVisible(false);

    for (size_t i = 0; i < transform::modules::count; ++i)
    {
        const auto& module = transform::modules::info[i];
        auto& tab = moduleTabs[i];
        tab.setName(module.name);
        tab.setButtonText(transform::modules::selectorName(static_cast<transform::modules::Id>(i)));
        const auto stage=transform::modules::stageForModule(static_cast<transform::modules::Id>(i));
        tab.setTooltip(juce::String(module.description)
            + (stage==transform::modules::FxStage::lead
                ? " Click to select; drag to swap the linked TUNE/PITCH/HARMONY group."
                : " Click to select this effect; drag to another FX slot to swap processing order."));
        tab.onOrderDrag=[this,stage](const juce::MouseEvent& event,bool firstMove){moveFxOrderDrag(event,stage,firstMove);};
        tab.onOrderDrop=[this](const juce::MouseEvent& event){finishFxOrderDrag(event);};
        tab.getProperties().set("moduleTabStyle", true);
        tab.setClickingTogglesState(false);
        tab.onClick = [this, i] { selectModule(static_cast<int>(i)); };
        content.addAndMakeVisible(tab);

        auto& power = modulePower[i];
        power.sequencerDragId=module.parameterId;
        power.getProperties().set("midiLearnId", module.parameterId);
        power.setName(module.name);
        power.setTooltip(module.description);
        power.getProperties().set("statusLedOnly", true);
        power.getProperties().set("modulePowerLed", true);
        power.getProperties().set("activeColour", juce::Colour(0xff42d6ff).toString());
        power.setClickingTogglesState(true);
        tab.addAndMakeVisible(power);
        moduleAttachments[i] = std::make_unique<
            juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.parameters, module.parameterId, power);
    }
    for(auto& link:fxLeadLinks)
    {
        link.setInterceptsMouseClicks(false,false);
        content.addAndMakeVisible(link);
    }
    const auto configureModuleLabel = [this](juce::Label& label, float fontSize,
                                               juce::Colour colour, bool bold)
    {
        label.setJustificationType(juce::Justification::centred);
        label.setFont(juce::Font(juce::FontOptions(fontSize, bold ? juce::Font::bold : juce::Font::plain)));
        label.setColour(juce::Label::textColourId, colour);
        label.setInterceptsMouseClicks(false, false);
        content.addAndMakeVisible(label);
    };
    tunerDisplay.setInterceptsMouseClicks(false, false);
    content.addAndMakeVisible(tunerDisplay);
    grainDisplay.setInterceptsMouseClicks(false, false);
    content.addAndMakeVisible(grainDisplay);
    spectralDisplay.setInterceptsMouseClicks(false,false);
    content.addAndMakeVisible(spectralDisplay);
    waveDisplay.setInterceptsMouseClicks(false,false);
    content.addAndMakeVisible(waveDisplay);
    pitchSemitonesDial = addDial("pitchSemitones", "PITCH", "Transpose the signal by up to two octaves in either direction.");
    pitchSemitonesDial->slider.setDoubleClickReturnValue(true, 0.0);
    pitchFineDial = addDial("pitchFine", "FINE", "Adjust pitch by up to 100 cents above or below the selected interval.");
    pitchFineDial->slider.setDoubleClickReturnValue(true, 0.0);
    pitchFormantDial = addDial("pitchFormant", "FORMANT", "Chords: shift resonance independently of the note.");
    pitchFormantDial->slider.setDoubleClickReturnValue(true, 0.0);
    pitchExtraDials[0] = addDial("pitchPreserve", "PRESERVE", "Chords: compensate for resonance shifts caused by transposition.");
    pitchExtraDials[1] = addDial("pitchGlide", "GLIDE", "Time to glide between manual pitch values.");
    pitchExtraDials[2] = addDial("pitchDetune", "DETUNE", "Separate left and right pitch by up to 100 cents.");
    pitchExtraDials[3] = addDial("pitchTransient", "TRANSIENT", "Chords: reduce phase smearing; Beats: increase attack preservation.");
    pitchExtraDials[4] = addDial("pitchBlend", "BLEND", "Mix the pitch effect with the tuned or unprocessed input.");
    pitchExtraDials[5] = addDial("pitchFeedback", "FEEDBACK", "Recirculate the shifted sound for cascading pitch repeats.");
    for (auto* dial : pitchExtraDials) dial->slider.setDoubleClickReturnValue(true, 0.0);
    pitchExtraDials[4]->slider.setDoubleClickReturnValue(true, 100.0);
    for (std::size_t i = 0; i < transform::harmony::voiceCount; ++i)
    {
        const auto& voice = transform::harmony::info[i];
        auto& voicePower = harmonyVoicePower[i];
        const auto number = juce::String(static_cast<int>(i + 1));
        voicePower.getProperties().set("midiLearnId", transform::harmony::powerIds[i]);
        voicePower.setButtonText(number);
        voicePower.setName("VOICE " + number);
        voicePower.setTooltip("Add an independently transposed harmony voice to the lead.");
        voicePower.getProperties().set("statusLedOnly", true);
        voicePower.getProperties().set("activeColour", tempoSyncLedColour.toString());
        voicePower.setClickingTogglesState(true);
        content.addAndMakeVisible(voicePower);
        harmonyVoiceAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.parameters, transform::harmony::powerIds[i], voicePower);
        auto& knobs = harmonyDials[i];
        knobs[0] = addDial(voice.intervalId, "INT", "Transpose this voice relative to the lead by up to two octaves.");
        knobs[0]->slider.setName("INTERVAL");
        knobs[0]->label.setName("INTERVAL");
        knobs[0]->slider.setDoubleClickReturnValue(true, voice.defaultInterval);
        knobs[1] = addDial(voice.panId, "PAN", "Balance this voice between left and right in stereo.");
        knobs[1]->slider.setDoubleClickReturnValue(true, 0.0);
        knobs[2] = addDial(voice.levelId, "LEVEL", "Add this voice to the lead. Zero mutes the voice.");
        knobs[2]->slider.setDoubleClickReturnValue(true, 0.0);
        knobs[3] = addDial(voice.formantId, "FORMANT", "Shift this harmony voice's resonances relative to the lead.");
        knobs[4] = addDial(voice.humanId, "HUMAN", "Add voice-specific detuning and timing offsets.");
        knobs[5] = addDial(voice.delayId, "DELAY", "Delay this harmony voice independently of the lead.");
        for (std::size_t j = 3; j < knobs.size(); ++j)
            knobs[j]->slider.setDoubleClickReturnValue(true, 0.0);
        for (auto* dial : knobs)
        {
            dial->slider.getProperties().set("compactHarmonyReadout", true);
            dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 53, 13);
            dial->label.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        }
    }
    const auto configureTuneChoice = [&](juce::Label& label, juce::ComboBox& box,
                                        const char* caption, const char* help, const auto& names)
    {
        configureModuleLabel(label, 10.5f, knobLabelColour, true);
        label.setText(caption, juce::dontSendNotification);
        label.setName(caption);
        label.setTooltip(help);
        label.setInterceptsMouseClicks(true, false);
        box.setName(caption);
        box.setTooltip(help);
        box.setJustificationType(juce::Justification::centred);
        box.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff19151f));
        box.setColour(juce::ComboBox::textColourId, knobValueColour);
        box.setColour(juce::ComboBox::outlineColourId, knobTrackColour);
        box.setColour(juce::ComboBox::arrowColourId, knobIndicatorColour);
        box.setScrollWheelEnabled(true);
        box.getProperties().set("compactClosedCombo", true);
        int item = 1;
        for (const auto* name : names) box.addItem(name, item++);
        content.addAndMakeVisible(box);
    };
    configureModuleLabel(harmonyModeLabel, 10.5f, knobLabelColour, true);
    harmonyModeLabel.setText("MODE", juce::dontSendNotification);
    harmonyModeLabel.setName("MODE");
    harmonyModeLabel.setTooltip("Fixed intervals, TUNE scale harmonies or held MIDI notes.");
    harmonyModeLabel.setInterceptsMouseClicks(true, false);
    constexpr std::array<const char*, 3> modeHelp {{ "Use fixed chromatic intervals.", "Constrain harmonies to the TUNE scale.", "Assign held MIDI notes to the harmony voices." }};
    for (std::size_t i = 0; i < harmonyModeButtons.size(); ++i)
    {
        auto& button = harmonyModeButtons[i];
        button.getProperties().set("midiLearnId", "harmonyMode");
        button.setButtonText(juce::String(transform::harmony::modeNames[i]).toUpperCase());
        button.setName(button.getButtonText());
        button.setTooltip(modeHelp[i]);
        button.setClickingTogglesState(false);
        button.setColour(juce::ToggleButton::textColourId, knobLabelColour);
        button.getProperties().set("sequencerLabelStyle", true);
        button.getProperties().set("harmonyRadioStyle", true);
        button.getProperties().set("fixedLedCentreX", 9.0f);
        button.getProperties().set("activeColour", juce::Colour(0xffffad42).toString());
        button.onClick = [this, i]
        {
            if (harmonyModeAttachment != nullptr)
                harmonyModeAttachment->setValueAsCompleteGesture(static_cast<float>(i));
        };
        content.addAndMakeVisible(button);
    }
    if (auto* parameter = processor.parameters.getParameter("harmonyMode"))
    {
        harmonyModeAttachment = std::make_unique<juce::ParameterAttachment>(*parameter, [this](float value)
        {
            const int choice = juce::jlimit(0, 2, juce::roundToInt(value));
            for (std::size_t i = 0; i < harmonyModeButtons.size(); ++i)
                harmonyModeButtons[i].setToggleState(static_cast<int>(i) == choice, juce::dontSendNotification);
        });
        harmonyModeAttachment->sendInitialUpdate();
    }
    freqDials[0] = addDial("freqShift", "SHIFT", "Move frequencies by a fixed number of Hz.");
    freqDials[1] = addDial("freqOffset", "OFFSET", "Separate right and left shifts in stereo.");
    for (std::size_t i = 0; i < 2; ++i)
        freqDials[i]->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 18);
    freqDials[2] = addDial("freqFeedback", "FEEDBACK", "Feed the shifted signal back into the shifter.");
    freqDials[3] = addDial("freqDelay", "DELAY", "Time between successive feedback shifts.");
    freqDials[4] = addDial("freqModRate", "MOD RATE", "Rate of sinusoidal frequency-shift modulation.");
    freqDials[5] = addDial("freqModDepth", "MOD DEPTH", "Amount of frequency-shift modulation in Hz.");
    freqDials[6] = addDial("freqPhase", "PHASE", "Right-channel carrier phase relative to the left.");
    freqDials[7] = addDial("freqCutoff", "FB LP", "Low-pass cutoff for the recirculating signal only.");
    freqDials[8] = addDial("freqBlend", "BLEND", "Mix this module with its unprocessed input.");
    constexpr std::array<double, 9> freqDefaults {{ 0.0, 0.0, 0.0, 20.0, 1.0, 0.0, 0.0, 12000.0, 100.0 }};
    for (std::size_t i = 0; i < freqDials.size(); ++i)
        freqDials[i]->slider.setDoubleClickReturnValue(true, freqDefaults[i]);
    freqSyncButton.getProperties().set("midiLearnId", "freqSync");
    freqSyncButton.setButtonText("SYNC");
    freqSyncButton.setName("SYNC");
    freqSyncButton.setTooltip("Synchronise the feedback delay to host tempo.");
    freqSyncButton.setClickingTogglesState(true);
    freqSyncButton.setColour(juce::ToggleButton::textColourId, knobLabelColour);
    freqSyncButton.getProperties().set("activeColour", tempoSyncLedColour.toString());
    freqSyncButton.getProperties().set("sequencerLabelStyle", true);
    content.addAndMakeVisible(freqSyncButton);
    freqSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters, "freqSync", freqSyncButton);
    freqSyncButton.onClick = [this] { updateModuleStatus(); };
    freqRelativeButton.getProperties().set("midiLearnId", "freqRelative");
    freqRelativeButton.setButtonText("RELATIVE");
    freqRelativeButton.setName("RELATIVE");
    freqRelativeButton.setTooltip("Set shift as a percentage of the detected fundamental instead of fixed Hz.");
    freqRelativeButton.setClickingTogglesState(true);
    freqRelativeButton.setColour(juce::ToggleButton::textColourId, knobLabelColour);
    freqRelativeButton.getProperties().set("activeColour", tempoSyncLedColour.toString());
    freqRelativeButton.getProperties().set("sequencerLabelStyle", true);
    content.addAndMakeVisible(freqRelativeButton);
    freqRelativeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters, "freqRelative", freqRelativeButton);
    freqRelativeButton.onClick = [this] { updateModuleStatus(); };
    freqRelativeDial = addDial("freqRelativeShift", "SHIFT", "Shift frequencies by this percentage of the detected fundamental.");
    freqRelativeDial->slider.setDoubleClickReturnValue(true, 0.0);
    freqDivisionDial = addDial("freqDivision", "DELAY", "Time between successive feedback shifts in host-tempo note divisions.");
    freqDivisionDial->slider.textFromValueFunction = [](double value)
    {
        return juce::String(transform::freq::syncNames[static_cast<std::size_t>(juce::jlimit(1, 8, juce::roundToInt(value)))]);
    };
    freqDivisionDial->slider.valueFromTextFunction = [](const juce::String& text)
    {
        for (int i = 1; i <= 8; ++i)
            if (text.trim().equalsIgnoreCase(transform::freq::syncNames[static_cast<std::size_t>(i)])) return static_cast<double>(i);
        return 3.0;
    };
    freqDivisionDial->slider.setDoubleClickReturnValue(true, 3.0);
    freqDivisionDial->slider.updateText();
    for (std::size_t i = 0; i < grainDials.size(); ++i)
    {
        if (i == 17) continue; // SYNC is the separate S LED, not a rotary.
        if(i>=transform::grain::mainCount&&std::find(transform::grain::bufferKnobs.begin(),
            transform::grain::bufferKnobs.end(),i)==transform::grain::bufferKnobs.end())continue;
        const auto& grainParameter = transform::grain::info[i];
        auto* dial = grainDials[i] = addDial(grainParameter.id, grainParameter.name, grainParameter.help);
        dial->slider.setName(transform::grain::helpName(grainParameter));
        dial->label.setName(transform::grain::helpName(grainParameter));
        if(i<transform::grain::mainCount)
            dial->label.getProperties().set("unscaledGrainHeading", true);
        else
            dial->label.getProperties().set("centredNativeHeading",true);
        dial->slider.setDoubleClickReturnValue(true, grainParameter.initial);
        dial->slider.getProperties().set("compactHarmonyReadout", true);
        dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 13);
        dial->label.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    }
    grainSyncButton.getProperties().set("midiLearnId", "grainSync");
    grainSyncButton.getProperties().set("statusLedOnly", true);
    grainSyncButton.getProperties().set("activeColour", juce::Colour(0xffffad42).toString());
    grainSyncButton.setName(transform::grain::helpName(transform::grain::info[17]));
    grainSyncButton.setTooltip(transform::grain::info[17].help);
    grainSyncButton.setClickingTogglesState(true);
    content.addAndMakeVisible(grainSyncButton);
    grainSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters, "grainSync", grainSyncButton);
    grainSyncButton.onClick = [this] { updateModuleStatus(); };
    configureModuleLabel(grainSyncLabel, 10.5f, knobLabelColour, true);
    grainSyncLabel.setText("S", juce::dontSendNotification);
    grainSyncLabel.setName(transform::grain::helpName(transform::grain::info[17]));
    grainSyncLabel.setBorderSize(juce::BorderSize<int>(0));
    grainSyncLabel.setMinimumHorizontalScale(1.0f);
    grainSyncLabel.setTooltip(transform::grain::info[17].help);
    grainSyncLabel.setInterceptsMouseClicks(true, false);
    grainDials[20]->slider.textFromValueFunction = [](double value)
    {
        return juce::String(transform::grain::divisionNames[static_cast<std::size_t>(juce::jlimit(1, transform::grain::divisionCount, juce::roundToInt(value)) - 1)]);
    };
    grainDials[20]->slider.valueFromTextFunction = [](const juce::String& text)
    {
        for (int i = 1; i <= transform::grain::divisionCount; ++i)
            if (text.trim().equalsIgnoreCase(transform::grain::divisionNames[static_cast<std::size_t>(i - 1)])) return static_cast<double>(i);
        return static_cast<double>(transform::grain::defaultDivision);
    };
    grainDials[20]->slider.updateText();
    {
        using namespace transform::grain;
        grainBufferDisplay.setInterceptsMouseClicks(false,false);
        content.addAndMakeVisible(grainBufferDisplay);
        // The FX-bar BUFFER LED is the only module power switch.
        constexpr std::array<std::size_t,2> switchIndices{{hold,loop}};
        for(std::size_t i=0;i<switchIndices.size();++i)
        {
            const auto& parameter=info[switchIndices[i]];
            auto& button=grainBufferSwitches[i];
            button.getProperties().set("standardTextButton",true);
            button.getProperties().set("nativeBufferTextButton",true);
            button.getProperties().set("yellowActive",true);
            button.setMouseCursor(juce::MouseCursor::PointingHandCursor);
            button.setButtonText(parameter.name);
            button.setName(helpName(parameter));button.setTooltip(parameter.help);
            button.getProperties().set("midiLearnId",parameter.id);
            button.setClickingTogglesState(i!=0);
            if(i==1)
                bufferLoopAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                    processor.parameters,parameter.id,button);
            content.addAndMakeVisible(button);
        }
        auto& holdButton=grainBufferSwitches[0];
        holdButton.setButtonText(":: HOLD");
        holdButton.sequencerDragId="grainHold";
        grainHoldAttachment=std::make_unique<juce::ParameterAttachment>(
            *processor.parameters.getParameter(info[hold].id),[this](float value)
            {
                const juce::ScopedValueSetter<bool> guard(updatingGrainHoldControls,true);
                grainBufferSwitches[0].setToggleState(value>=.5f,juce::dontSendNotification);
            });
        grainHoldAttachment->sendInitialUpdate();
        // Preserve the existing 0=Latch, 1=Momentary parameter. Afterglow's
        // illuminated mode LED means Toggle, so the display mapping is inverse.
        grainHoldModeButton.getProperties().set("bufferHoldModeLed",true);
        grainHoldModeButton.getProperties().set("activeColour",juce::Colour(0xff55c96b).toString());
        grainHoldModeButton.getProperties().set("midiLearnId",info[holdMode].id);
        grainHoldModeButton.setClickingTogglesState(true);
        grainHoldModeButton.setName(helpName(info[holdMode]));
        grainHoldModeButton.setTooltip("M (unlit): Momentary, hold to protect the captured recording and release to resume. T (lit): Toggle, click HOLD to protect or resume recording.");
        grainHoldModeButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        content.addAndMakeVisible(grainHoldModeButton);
        grainHoldModeAttachment=std::make_unique<juce::ParameterAttachment>(
            *processor.parameters.getParameter(info[holdMode].id),[this](float value)
            {
                grainHoldModeButton.setToggleState(value<.5f,juce::dontSendNotification);
            });
        grainHoldModeAttachment->sendInitialUpdate();
        grainHoldModeButton.onClick=[this]
        {
            grainHoldModeAttachment->setValueAsCompleteGesture(
                grainHoldModeButton.getToggleState()?0.f:1.f);
        };
        holdButton.onStateChange=[this]
        {
            if(updatingGrainHoldControls)return;
            const bool down=grainBufferSwitches[0].isDown();
            if(down&&!grainHoldDown)
                grainHoldMomentaryGesture=processor.parameters.getRawParameterValue("grainHoldMode")->load()>=.5f;
            const bool wasDown=grainHoldDown;
            grainHoldDown=down;
            if(grainHoldPressed&&!down)
            {
                grainHoldPressed=false;
                grainHoldAttachment->setValueAsCompleteGesture(0.f);
            }
            else if(down&&!wasDown&&grainHoldMomentaryGesture&&!grainHoldPressed
                    &&grainBufferSwitches[0].isShowing()&&grainBufferSwitches[0].isEnabled())
            {
                grainHoldPressed=true;
                grainHoldAttachment->setValueAsCompleteGesture(1.f);
            }
        };
        holdButton.onClick=[this]
        {
            // A momentary press still releases cleanly if automation changes
            // the mode before mouse-up; it must never become a latch click.
            if(!grainHoldMomentaryGesture&&processor.parameters.getRawParameterValue("grainHoldMode")->load()<.5f)
                grainHoldAttachment->setValueAsCompleteGesture(grainBufferSwitches[0].getToggleState()?0.f:1.f);
            grainHoldMomentaryGesture=false;
        };
        // Like Density, the two LENGTH values share one visual rotary.
        const auto& lengthSyncParameter=info[lengthSync];
        grainLengthSyncButton.getProperties().set("midiLearnId",lengthSyncParameter.id);
        grainLengthSyncButton.getProperties().set("statusLedOnly",true);
        grainLengthSyncButton.getProperties().set("activeColour",juce::Colour(0xffffad42).toString());
        grainLengthSyncButton.setName(helpName(lengthSyncParameter));
        grainLengthSyncButton.setTooltip(lengthSyncParameter.help);
        grainLengthSyncButton.setClickingTogglesState(true);
        content.addAndMakeVisible(grainLengthSyncButton);
        grainLengthSyncAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.parameters,lengthSyncParameter.id,grainLengthSyncButton);
        grainLengthSyncButton.onClick=[this]{updateGrainVisibility();};
        configureModuleLabel(grainLengthSyncLabel,10.5f,knobLabelColour,true);
        grainLengthSyncLabel.setText("S",juce::dontSendNotification);
        grainLengthSyncLabel.setName(helpName(lengthSyncParameter));
        grainLengthSyncLabel.setBorderSize(juce::BorderSize<int>(0));
        grainLengthSyncLabel.setMinimumHorizontalScale(1.f);
        grainLengthSyncLabel.setTooltip(lengthSyncParameter.help);
        grainLengthSyncLabel.setInterceptsMouseClicks(true,false);
        for(const auto clockIndex:{lengthGrid,captureGrid,refresh})
        {
            const bool lengthDivision=clockIndex==lengthGrid;
            auto& slider=grainDials[clockIndex]->slider;
            slider.textFromValueFunction=[lengthDivision](double value)
            {
                return juce::String(transform::grain::clockNames[static_cast<std::size_t>(
                    juce::jlimit(lengthDivision?1:0,transform::grain::clockLast,juce::roundToInt(value)))]);
            };
            slider.valueFromTextFunction=[lengthDivision](const juce::String& value)
            {
                for(int n=lengthDivision?1:0;n<=transform::grain::clockLast;++n)
                    if(value.trim().equalsIgnoreCase(transform::grain::clockNames[static_cast<std::size_t>(n)]))
                        return static_cast<double>(n);
                return lengthDivision?static_cast<double>(transform::grain::defaultLengthDivision):0.0;
            };
            slider.updateText();
        }
        const auto setupMode=[&](std::size_t group,std::size_t parameterIndex,auto& buttons,const auto& names)
        {
            const auto& parameter=info[parameterIndex];
            auto& heading=grainBufferModeLabels[group];
            dca::compactRadio::configureHeading(heading);
            heading.setText(parameter.name,juce::dontSendNotification);
            heading.setName(helpName(parameter));
            heading.setTooltip(parameter.help);
            content.addAndMakeVisible(heading);
            for(std::size_t i=0;i<buttons.size();++i)
            {
                auto& button=buttons[i];
                dca::compactRadio::configure(button);
                button.setButtonText(juce::String(names[i]).toUpperCase());
                button.setName(helpName(parameter));
                button.setTooltip(parameter.help);
                button.getProperties().set("midiLearnId",parameter.id);
                button.setClickingTogglesState(false);
                button.onClick=[this,group,i]
                {
                    if(auto* attachment=grainModeAttachments[group].get())
                        attachment->setValueAsCompleteGesture(static_cast<float>(i));
                    updateGrainVisibility();
                };
                content.addAndMakeVisible(button);
            }
            auto& attachment=grainModeAttachments[group];
            attachment=std::make_unique<juce::ParameterAttachment>(
                *processor.parameters.getParameter(parameter.id),[buttonsPtr=&buttons](float value)
                {
                    const auto selected=juce::jlimit(0,static_cast<int>(buttonsPtr->size())-1,juce::roundToInt(value));
                    for(std::size_t i=0;i<buttonsPtr->size();++i)
                        (*buttonsPtr)[i].setToggleState(static_cast<int>(i)==selected,juce::dontSendNotification);
                });
            attachment->sendInitialUpdate();
        };
        setupMode(0,direction,grainDirectionButtons,directionNames);
        setupMode(1,trigger,grainTriggerButtons,triggerNames);
        for(std::size_t textureIndex=0;textureIndex<transform::buffer::info.size();++textureIndex)
        {
            const auto& parameter=transform::buffer::info[textureIndex];
            auto* dial=bufferDials[textureIndex]=addDial(parameter.id,parameter.name,parameter.help);
            dial->label.setName(parameter.fullName);
            dial->slider.setName(parameter.fullName);
            dial->label.setFont(juce::Font(juce::FontOptions(11.f,juce::Font::bold)));
            dial->label.getProperties().set("centredNativeHeading",true);
            dial->slider.getProperties().set("compactHarmonyReadout",true);
            dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,60,13);
            dial->slider.setDoubleClickReturnValue(true,parameter.initial);
        }
        grainCaptureButton.setButtonText(":: CAPT");
        grainCaptureButton.sequencerDragId="grainCaptureAction";
        grainCaptureButton.setName("CAPTURE BUFFER");
        grainCaptureButton.setTooltip("Copy the selected live history into the playback buffer and restart the scan. GRID may delay capture. HOLD or 0% OVERDUB preserves it.");
        grainCaptureButton.getProperties().set("standardTextButton",true);
        grainCaptureButton.getProperties().set("nativeBufferTextButton",true);
        grainCaptureButton.getProperties().set("yellowActive",true);
        grainCaptureButton.setClickingTogglesState(false);
        grainCaptureButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        grainCaptureButton.onClick=[this]{processor.requestGrainCapture();};
        content.addAndMakeVisible(grainCaptureButton);
    }
    {
        using namespace transform::speak;
        for(std::size_t i=0;i<info.size();++i)
        {
            const auto& parameter=info[i];
            auto* dial=speakDials[i]=addDial(parameter.id,parameter.name,parameter.help);
            dial->label.setName(parameter.fullName);
            dial->slider.setName(parameter.fullName);
            dial->label.setFont(juce::Font(juce::FontOptions(11.f,juce::Font::bold)));
            dial->label.getProperties().set("centredNativeHeading",true);
            dial->slider.getProperties().set("compactHarmonyReadout",true);
            dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,72,13);
            dial->slider.setDoubleClickReturnValue(true,parameter.initial);
        }
        speakText.setName("Speech Text");
        speakText.setTooltip("Enter English text or phoneme symbols. Enter speaks; Shift+Enter inserts a new line.");
        speakText.setMultiLine(true,true);
        speakText.setReturnKeyStartsNewLine(true);
        speakText.setScrollbarsShown(true);
        speakText.setSelectAllWhenFocused(false);
        speakText.setInputRestrictions(maxTextLength);
        speakText.setFont(juce::Font(juce::FontOptions(13.f)));
        speakText.setColour(juce::TextEditor::textColourId,knobValueColour);
        speakText.setColour(juce::TextEditor::backgroundColourId,juce::Colour(0xff14181d));
        speakText.setColour(juce::TextEditor::outlineColourId,knobTrackColour);
        speakText.setColour(juce::TextEditor::focusedOutlineColourId,knobIndicatorColour);
        speakText.setColour(juce::TextEditor::highlightColourId,juce::Colour(0xff47432c));
        speakText.setColour(juce::TextEditor::highlightedTextColourId,knobValueColour);
        speakText.setText(processor.getSpeakText(),false);
        displayedSpeakRevision=processor.getSpeakTextRevision();
        speakText.onTextChange=[this]{processor.setSpeakText(speakText.getText());};
        speakText.onSpeak=[this]{if(speakTriggerButton.isEnabled()){processor.setSpeakText(speakText.getText());processor.requestSpeak();}};
        content.addAndMakeVisible(speakText);
        speakTriggerButton.setButtonText(":: SPEAK");
        speakTriggerButton.sequencerDragId="speakAction";
        speakTriggerButton.setName("Speak");
        speakTriggerButton.setTooltip("Speak the current text from its beginning. Drag :: to a sequencer target to retrigger the phrase.");
        speakTriggerButton.getProperties().set("standardTextButton",true);
        speakTriggerButton.getProperties().set("nativeBufferTextButton",true);
        speakTriggerButton.getProperties().set("yellowActive",true);
        speakTriggerButton.setClickingTogglesState(false);
        speakTriggerButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        speakTriggerButton.onClick=[this]{processor.setSpeakText(speakText.getText());processor.requestSpeak();};
        content.addAndMakeVisible(speakTriggerButton);
        const std::array<const char*,2> speechChoiceIds{{"speakPhonetic","speakSing"}};
        const std::array<std::array<const char*,2>,2> speechChoiceNames{{{{"TEXT","PHONETIC"}},{{"SPEECH","SING"}}}};
        const std::array<std::array<const char*,2>,2> speechChoiceTips{{
            {{"Convert English text into phonemes.","Enter phonemes such as HH EH L OW, with optional stress digits."}},
            {{"Use speech inflection around the voice pitch.","Use stable musical pitch with controlled vibrato; MIDI notes set the sung note."}}
        }};
        for(std::size_t group=0;group<speechChoiceIds.size();++group)
        {
            auto& buttons=group==0?speakInputButtons:speakModeButtons;
            for(std::size_t i=0;i<buttons.size();++i)
            {
                auto& button=buttons[i];
                dca::compactRadio::configure(button);
                button.setButtonText(speechChoiceNames[group][i]);
                button.setName(group==0?"Speech Input":"Speech Mode");
                button.setTooltip(speechChoiceTips[group][i]);
                button.getProperties().set("midiLearnId",speechChoiceIds[group]);
                button.setClickingTogglesState(false);
                button.onClick=[this,group,i]
                {
                    if(speakModeAttachments[group])
                        speakModeAttachments[group]->setValueAsCompleteGesture(static_cast<float>(i));
                };
                content.addAndMakeVisible(button);
            }
            speakModeAttachments[group]=std::make_unique<juce::ParameterAttachment>(
                *processor.parameters.getParameter(speechChoiceIds[group]),[this,group](float value)
                {
                    auto& choices=group==0?speakInputButtons:speakModeButtons;
                    for(std::size_t i=0;i<choices.size();++i)
                        choices[i].setToggleState(static_cast<int>(i)==juce::roundToInt(value),juce::dontSendNotification);
                });
            speakModeAttachments[group]->sendInitialUpdate();
        }
    }
    freezeDials[0] = addDial("freezePitch", "PITCH", "Transpose captured audio, set the micro-loop pitch or tune shaker brightness.");
    freezeDials[1] = addDial("freezeSize", "SIZE", "Length of overlapping grains or decay of shaker collisions.");
    freezeDials[2] = addDial("freezePosition", "POSITION", "Scan from the newest to the oldest captured audio.");
    freezeDials[3] = addDial("freezeDensity", "DENSITY", "Number of overlapping grains or rate of shaker collisions.");
    freezeDials[4] = addDial("freezeSmooth", "SMOOTH", "Smooth grain windows, micro-loop seams or shaker tone.");
    freezeDials[5] = addDial("freezeDrift", "DRIFT", "Vary grain or loop capture positions, or stereo shaker randomness.");
    freezeDials[6] = addDial("freezeCapture", "CAPTURE", "Length of recent audio available for grain or micro-loop capture.");
    freezeDials[7] = addDial("freezeBlend", "BLEND", "Mix the generated sound with this module's input.");
    freezeDials[8] = addDial("freezeFormant", "FORMANT", "Change the source span within each pitched micro-loop without changing its fundamental.");
    freezeDials[9] = addDial("freezeAttack", "ATTACK", "Micro-loop note fade-in or shaker envelope response.");
    freezeDials[10] = addDial("freezeRelease", "RELEASE", "Micro-loop note fade-out or shaker envelope decay.");
    freezeDials[11] = addDial("freezeGlide", "GLIDE", "Smooth pitch transitions between overlapping Micro-loop MIDI notes in Mono or Legato.");
    freezeDials[3]->slider.textFromValueFunction = [this](double value)
    {
        return juce::String(juce::roundToInt(value)) + (freezeAlgorithmButtons[2].getToggleState() ? "" : " gr");
    };
    constexpr std::array<double, 12> freezeDefaults {{ 0.0, 100.0, 0.0, 2.0, 100.0, 0.0, 2000.0, 100.0, 0.0, 15.0, 15.0, 0.0 }};
    for (std::size_t i = 0; i < freezeDials.size(); ++i)
    {
        auto* dial = freezeDials[i];
        dial->slider.setDoubleClickReturnValue(true, freezeDefaults[i]);
        dial->slider.getProperties().set("compactHarmonyReadout", true);
        dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 13);
        dial->label.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    }
    const auto configureFreezeRadio = [&](juce::Label& label, auto& buttons,
                                          std::unique_ptr<juce::ParameterAttachment>& attachment,
                                          const char* id, const char* caption,
                                          const char* help, const auto& names)
    {
        configureModuleLabel(label, 10.5f, knobLabelColour, true);
        label.setText(caption, juce::dontSendNotification);
        label.setName(caption);
        label.setTooltip(help);
        label.setInterceptsMouseClicks(true, false);
        for (std::size_t i = 0; i < buttons.size(); ++i)
        {
            auto& button = buttons[i];
            button.getProperties().set("midiLearnId", id);
            button.setButtonText(juce::String(names[i]).toUpperCase());
            button.setName(caption);
            button.setTooltip(help);
            button.setClickingTogglesState(false);
            button.setColour(juce::ToggleButton::textColourId, knobLabelColour);
            button.getProperties().set("sequencerLabelStyle", true);
            button.getProperties().set("harmonyRadioStyle", true);
            button.getProperties().set("fixedLedCentreX", 9.0f);
            button.getProperties().set("activeColour", linkLedColour.toString());
            button.onClick = [attachmentPtr = &attachment, i]
            {
                if (*attachmentPtr != nullptr)
                    (*attachmentPtr)->setValueAsCompleteGesture(static_cast<float>(i));
            };
            content.addAndMakeVisible(button);
        }
        if (auto* parameter = processor.parameters.getParameter(id))
        {
            attachment = std::make_unique<juce::ParameterAttachment>(*parameter, [buttonsPtr = &buttons](float value)
            {
                const int choice = juce::jlimit(0, static_cast<int>(buttonsPtr->size()) - 1, juce::roundToInt(value));
                for (std::size_t i = 0; i < buttonsPtr->size(); ++i)
                    (*buttonsPtr)[i].setToggleState(static_cast<int>(i) == choice, juce::dontSendNotification);
            });
            attachment->sendInitialUpdate();
        }
    };
    static_assert(std::tuple_size_v<decltype(pitchAlgorithmButtons)> == transform::pitch::algorithmNames.size());
    configureFreezeRadio(pitchAlgorithmLabel, pitchAlgorithmButtons, pitchAlgorithmAttachment,
                         "pitchAlgorithm", "ALGORITHM", "Choose Chords, Vocal, Granular, Bass, Beats, Textures or alternating pitch-aligned grains.",
                         transform::pitch::algorithmNames);
    configureFreezeRadio(freqModeLabel, freqModeButtons, freqModeAttachment,
                         "freqMode", "SIDEBAND", "Upper or lower shift, ring modulation, or opposite stereo shifts.", transform::freq::modeNames);
    configureFreezeRadio(morphModeLabel, morphModeButtons, morphModeAttachment,
                         "morphMode", "MODE", "Additive harmonics, reed-like odd harmonics, metallic partials, selective spectral resynthesis or wavetable vocal resynthesis.", transform::morph::modeNames);
    configureFreezeRadio(freezeAlgorithmLabel, freezeAlgorithmButtons, freezeAlgorithmAttachment,
                         "freezeAlgorithm", "ALGORITHM", "Granular time capture, pitched micro-loop synthesis or rhythm-driven shaker percussion.",
                         transform::freeze::algorithmNames);
    configureFreezeRadio(freezeVoiceModeLabel, freezeVoiceModeButtons, freezeVoiceModeAttachment,
                         "freezeVoiceMode", "VOICES", "Poly: up to eight voices; Mono: recapture each note; Legato: retain capture across overlapping notes.",
                         transform::freeze::voiceModeNames);
    configureFreezeRadio(freezeModeLabel, freezeModeButtons, freezeModeAttachment,
                         "freezeMode", "MODE", "Live: rolling capture; Hold: sustained capture; MIDI: note-triggered playback.",
                         transform::freeze::modeNames);
    configureFreezeRadio(freezeDirectionLabel, freezeDirectionButtons, freezeDirectionAttachment,
                         "freezeDirection", "DIRECTION", "Play grains or micro-loops forwards or backwards.",
                         transform::freeze::directionNames);
    morphDials[0] = addDial("morphHarmonics", "HARMONICS", "Amount of harmonics above the tracked fundamental.");
    morphDials[1] = addDial("morphTimbre", "TIMBRE", "Blend even harmonics into odd harmonics.");
    morphDials[2] = addDial("morphSub", "SUB", "Add a synthetic layer one octave below the tracked pitch.");
    morphDials[3] = addDial("morphResponse", "RESPONSE", "Envelope release time for the resynthesised signal.");
    morphDials[4] = addDial("morphDensity", "DENSITY", "Number of partials in the resynthesised sound.");
    morphDials[5] = addDial("morphSmear", "SMEAR", "Spread upper partials into nearby frequencies.");
    morphDials[6] = addDial("morphModRate", "MOD RATE", "Speed of timbre modulation.");
    morphDials[7] = addDial("morphModDepth", "MOD DEPTH", "Depth of timbre modulation.");
    morphDials[8] = addDial("morphBlend", "BLEND", "Mix resynthesised audio with this module input.");
    constexpr std::array<double, 9> morphDefaults {{ 50.0, 50.0, 0.0, 30.0, 6.0, 0.0, 1.0, 0.0, 0.0 }};
    for (std::size_t i = 0; i < morphDials.size(); ++i)
        morphDials[i]->slider.setDoubleClickReturnValue(true, morphDefaults[i]);
    vocoderDials[0] = addDial("vocoderAttack", "ATTACK", "How quickly the carrier follows the modulator band levels.");
    vocoderDials[1] = addDial("vocoderRelease", "RELEASE", "How slowly the modulator band levels fall.");
    vocoderDials[2] = addDial("vocoderFormant", "FORMANT", "Move the modulator spectral envelope up or down.");
    vocoderDials[3] = addDial("vocoderWidth", "WIDTH", "Stereo width of the vocoded output.");
    vocoderDials[4] = addDial("vocoderNoise", "NOISE", "Add high-frequency noise following the sibilant bands.");
    vocoderDials[5] = addDial("vocoderBandwidth", "BANDWIDTH", "Adjust the width of each analysis and carrier filter band.");
    vocoderDials[6] = addDial("vocoderDetune", "DETUNE", "Separate internal synth oscillator pitches by up to 100 cents.");
    vocoderDials[7] = addDial("vocoderUnvoiced", "UNVOICED", "Preserve consonants and speech detail from the incoming voice.");
    vocoderDials[8] = addDial("vocoderBlend", "BLEND", "Mix vocoded audio with this module input.");
    vocoderDials[9] = addDial("vocoderShift", "SHIFT", "Retune the analysis and carrier filter bank together; upper bands are limited by sample rate.");
    vocoderDials[10] = addDial("vocoderContour", "CONTOUR", "Tilt the relative band levels from dark to bright around a flat centre.");
    vocoderDials[11] = addDial("vocoderCompand", "COMPAND", "Reduce modulator dynamics and lift quieter speech before analysis.");
    vocoderDials[12] = addDial("vocoderModIn", "MOD IN", "Adjust the input level of the modulator before analysis.");
    vocoderDials[13] = addDial("vocoderCarIn", "CAR IN", "Adjust the input level of the carrier before filtering.");
    vocoderDials[14] = addDial("vocoderHarmonic", "HARMONIC", "Add nonlinear harmonic enrichment to the carrier.");
    vocoderDials[15] = addDial("vocoderSub", "SUB", "Add a pulse oscillator one octave below the internal MIDI carrier.");
    constexpr std::array<double, 16> vocoderDefaults {{ 5.0, 45.0, 0.0, 100.0, 0.0, 100.0, 0.0, 65.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 }};
    const auto compactVocoderDial = [](Dial* dial)
    {
        dial->slider.getProperties().set("compactHarmonyReadout", true);
        dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 13);
        dial->label.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    };
    for (std::size_t i = 0; i < vocoderDials.size(); ++i)
    {
        compactVocoderDial(vocoderDials[i]);
        vocoderDials[i]->slider.setDoubleClickReturnValue(true, vocoderDefaults[i]);
    }
    configureFreezeRadio(vocoderCarrierLabel, vocoderCarrierButtons, vocoderCarrierAttachment,
                         "vocoderCarrier", "MODE", "Vocoder using MIDI saw or pulse, noise or external sidechain, or Talk Box vowel articulation.", transform::vocoder::carrierNames);
    const auto setupCreativeDials = [this, &configureModuleLabel](auto& dials, const auto& info,
        std::size_t syncIndex, std::size_t divisionIndex, dca::compactRadio::LedLabelToggle& sync,
        juce::Label& syncLabel, auto& attachment)
    {
        for(std::size_t i=0;i<dials.size();++i)
        {
            if(i==syncIndex || juce::String(info[i].id)=="waveTableWave" || juce::String(info[i].id)=="waveTableCarrierMode") continue;
            const auto& param=info[i];
            auto* dial=dials[i]=addDial(param.id,param.name,param.help);
            dial->label.setName(transform::grain::helpName(param));
            dial->slider.setName(transform::grain::helpName(param));
            dial->label.setFont(juce::Font(juce::FontOptions(11.0f,juce::Font::bold)));
            dial->label.getProperties().set("centredNativeHeading",true);
            dial->slider.getProperties().set("compactHarmonyReadout",true);
            dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,76,13);
            dial->slider.setDoubleClickReturnValue(true,param.initial);
        }
        auto& rate=dials[divisionIndex]->slider;
        rate.textFromValueFunction=[](double v){return juce::String(transform::grain::divisionNames[static_cast<std::size_t>(juce::jlimit(1,12,juce::roundToInt(v))-1)]);};
        rate.valueFromTextFunction=[](const juce::String& t)
        {
            for(int i=0;i<12;++i) if(t.trim().equalsIgnoreCase(transform::grain::divisionNames[static_cast<std::size_t>(i)])) return static_cast<double>(i+1);
            return 5.0;
        };
        rate.updateText();
        const auto& param=info[syncIndex];
        sync.getProperties().set("midiLearnId",param.id);
        sync.getProperties().set("statusLedOnly",true);
        sync.getProperties().set("ledDiameter",8.0f);
        sync.getProperties().set("activeColour",juce::Colour(0xffffad42).toString());
        sync.setName(transform::grain::helpName(param));
        sync.setTooltip(param.help);
        sync.setClickingTogglesState(true);
        content.addAndMakeVisible(sync);
        attachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters,param.id,sync);
        sync.onClick=[this]{updateCreativeVisibility();};
        configureModuleLabel(syncLabel,10.5f,knobLabelColour,true);
        syncLabel.setText("S",juce::dontSendNotification);
        syncLabel.setName(transform::grain::helpName(param));
        syncLabel.setTooltip(param.help);
        syncLabel.setBorderSize(juce::BorderSize<int>(0));
        syncLabel.setMinimumHorizontalScale(1.0f);
        syncLabel.setInterceptsMouseClicks(true,false);
    };
    setupCreativeDials(spectralDials,transform::creative::spectralInfo,14,15,spectralSyncButton,spectralSyncLabel,spectralSyncAttachment);
    setupCreativeDials(talkDials,transform::creative::talkInfo,12,13,talkSyncButton,talkSyncLabel,talkSyncAttachment);
    setupCreativeDials(waveDials,transform::wavetable::info,transform::wavetable::sync,transform::wavetable::division,waveSyncButton,waveSyncLabel,waveSyncAttachment);
    for(std::size_t i=transform::wavetable::focus;i<waveDials.size();++i)
        if(auto* dial=waveDials[i])dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,65,13);
    for(const auto index : {transform::wavetable::focus,transform::wavetable::pitchSmooth,transform::wavetable::oddEven,transform::wavetable::detail})
    {
        auto& slider=waveDials[index]->slider;
        slider.textFromValueFunction=[](double value)
        {
            return std::abs(value)<.05?juce::String("0%"):juce::String(value,1)+"%";
        };
        slider.updateText();
    }
    auto& intervalSlider=waveDials[transform::wavetable::interval]->slider;
    intervalSlider.textFromValueFunction=[](double value)
    {
        const int semitones=juce::roundToInt(value);
        return semitones==0?juce::String("OFF"):juce::String(semitones)+" st";
    };
    intervalSlider.updateText();
    // Same signed-position presentation as the dry/wet MIX control.
    // The underlying 0-100 power crossfade and saved 35% default remain.
    auto& intervalMixSlider=waveDials[transform::wavetable::intervalLevel]->slider;
    intervalMixSlider.setCentreDetent(50.0);
    intervalMixSlider.textFromValueFunction=[](double value)
    {
        const double signedValue=2.0*value-100.0;
        return std::abs(signedValue)<.05?juce::String("0%"):juce::String(signedValue,1)+"%";
    };
    intervalMixSlider.valueFromTextFunction=[](const juce::String& text)
    {return juce::jlimit(0.0,100.0,50.0+.5*static_cast<double>(text.getFloatValue()));};
    intervalMixSlider.updateText();
    auto& noteSlider=waveDials[transform::wavetable::carrierNote]->slider;
    noteSlider.textFromValueFunction=[](double value)
    {
        return juce::MidiMessage::getMidiNoteName(juce::roundToInt(value),true,true,4);
    };
    noteSlider.valueFromTextFunction=[](const juce::String& text)
    {
        using namespace transform::wavetable;
        for(int n=minimumCarrierNote;n<=maximumCarrierNote;++n)
            if(text.trim().equalsIgnoreCase(juce::MidiMessage::getMidiNoteName(n,true,true,4)))
                return static_cast<double>(n);
        const auto clean=text.trim();
        return clean.isNotEmpty() && clean.containsOnly("0123456789")
            ?static_cast<double>(juce::jlimit(minimumCarrierNote,maximumCarrierNote,clean.getIntValue()))
            :static_cast<double>(defaultCarrierNote);
    };
    noteSlider.updateText();
    for(const auto index:{transform::wavetable::attack,transform::wavetable::release})
    {
        auto& slider=waveDials[index]->slider;
        slider.textFromValueFunction=[](double value)
        {return value<.5?juce::String("AUTO"):juce::String(value,0)+" ms";};
        slider.valueFromTextFunction=[](const juce::String& text)
        {return text.trim().equalsIgnoreCase("AUTO")?0.0:text.getDoubleValue();};
        slider.updateText();
    }
    // Page selection is instance UI state, never an audio parameter or
    // former sequencer target. Reuse the standard amber radio renderer.
    wavePageRail.setInterceptsMouseClicks(false,false);
    content.addAndMakeVisible(wavePageRail);
    for(std::size_t i=0;i<wavePageButtons.size();++i)
    {
        auto& button=wavePageButtons[i];
        dca::compactRadio::configure(button);
        button.setButtonText({});
        button.setName(i==0?"WAVETABLE MAIN":"WAVETABLE ADVANCED");
        button.setTooltip(i==0?"Show the main wavetable controls.":"Show advanced pitch tracking, harmonic shaping, secondary voice and stereo controls.");
        button.setClickingTogglesState(false);
        button.onClick=[this,i]
        {
            processor.setWaveAdvancedPage(i!=0);
            updateCreativeVisibility();
        };
        content.addAndMakeVisible(button);
    }
    configureTuneChoice(waveSelectorLabel,waveSelector,"WAVEFORM","Select a factory waveform or the embedded user wave.",transform::wavetable::names);
    waveSelectorLabel.parameterIdProvider=[] { return juce::String("waveTableWave"); };
    waveSelectorLabel.getProperties().set("centredNativeHeading",true);
    waveSelector.getProperties().set("midiLearnId","waveTableWave");
    waveSelectorAttachment=std::make_unique<dca::SortedChoiceAttachment>(*processor.parameters.getParameter("waveTableWave"),waveSelector);
    const auto& carrierParam=transform::wavetable::info[transform::wavetable::carrierMode];
    configureModuleLabel(waveCarrierLabel,11.0f,knobLabelColour,true);
    waveCarrierLabel.setText(carrierParam.name,juce::dontSendNotification);
    waveCarrierLabel.setName(transform::grain::helpName(carrierParam));
    waveCarrierLabel.setTooltip(carrierParam.help);
    // Draw the heading through the same native-font path as the adjacent
    // knob captions, but without a sequencer marker or draggable parameter.
    waveCarrierLabel.getProperties().set("centredNativeHeading",true);
    waveCarrierLabel.setFont(waveDials[transform::wavetable::carrierNote]->label.getFont());
    waveCarrierLabel.setBorderSize(juce::BorderSize<int>(0));
    waveCarrierLabel.setJustificationType(juce::Justification::centred);
    waveCarrierLabel.setInterceptsMouseClicks(true,false);
    constexpr std::array<const char*,3> carrierHelp{{
        "Follow the detected input pitch.",
        "Use the selected fixed carrier note.",
        "Follow the most recently held MIDI note; fall back to the selected note when none is held."}};
    for(std::size_t i=0;i<waveCarrierButtons.size();++i)
    {
        auto& button=waveCarrierButtons[i];
        dca::compactRadio::configure(button);
        button.setButtonText(juce::String(transform::wavetable::carrierNames[i]).toUpperCase());
        button.setName(transform::grain::helpName(carrierParam));
        button.setTooltip(carrierHelp[i]);
        button.getProperties().set("midiLearnId",carrierParam.id);
        button.setClickingTogglesState(false);
        button.onClick=[this,i]
        {
            if(waveCarrierAttachment)
                waveCarrierAttachment->setValueAsCompleteGesture(static_cast<float>(i));
        };
        content.addAndMakeVisible(button);
    }
    waveCarrierAttachment=std::make_unique<juce::ParameterAttachment>(
        *processor.parameters.getParameter(carrierParam.id),[this](float value)
        {
            const int selected=juce::jlimit(0,static_cast<int>(waveCarrierButtons.size())-1,juce::roundToInt(value));
            for(std::size_t i=0;i<waveCarrierButtons.size();++i)
                waveCarrierButtons[i].setToggleState(static_cast<int>(i)==selected,juce::dontSendNotification);
            // NOTE sets the fixed carrier or the MIDI no-note fallback, not
            // the tracked pitch. Keep its value and layout while disabling edits.
            // The parameter attachment also covers preset recall and automation.
            const bool noteEnabled=selected!=transform::wavetable::trackedCarrier;
            auto* noteDial=waveDials[transform::wavetable::carrierNote];
            noteDial->label.setEnabled(noteEnabled);
            noteDial->slider.setEnabled(noteEnabled);
        });
    waveCarrierAttachment->sendInitialUpdate();
    waveImportButton.setName("IMPORT WAVEFORM");
    waveImportButton.setTooltip("Import a single-cycle WAV file, embedded in the preset and project.");
    waveImportButton.getProperties().set("standardTextButton",true);
    waveImportButton.setClickingTogglesState(false);
    waveImportButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    waveImportButton.onClick=[this]{showWaveImport();};
    content.addAndMakeVisible(waveImportButton);
    auto& vowel=talkDials[0]->slider;
    vowel.textFromValueFunction=[](double v)
    {
        return juce::String(transform::creative::vowels[static_cast<std::size_t>(juce::jlimit(0,11,juce::roundToInt(v)))])+" "+juce::String(v,1);
    };
    vowel.valueFromTextFunction=[](const juce::String& t)
    {
        for(int i=0;i<12;++i) if(t.trim().equalsIgnoreCase(transform::creative::vowels[static_cast<std::size_t>(i)])) return static_cast<double>(i);
        return juce::jlimit(0.0,11.0,(t.containsChar(' ')?t.fromFirstOccurrenceOf(" ",false,false):t).getDoubleValue());
    };
    vowel.updateText();
    auto& wave=talkDials[8]->slider;
    wave.textFromValueFunction=[](double v){return juce::String(transform::creative::waves[static_cast<std::size_t>(juce::jlimit(0,5,juce::roundToInt(v)))]);};
    wave.valueFromTextFunction=[](const juce::String& t)
    {
        for(int i=0;i<6;++i) if(t.trim().equalsIgnoreCase(transform::creative::waves[static_cast<std::size_t>(i)])) return static_cast<double>(i);
        return 3.0;
    };
    wave.updateText();
    vocoderBandsDial = addDial("vocoderBands", "BANDS", "Choose eight to forty-eight filter bands.");
    vocoderBandsDial->slider.getProperties().set("compactHarmonyReadout", true);
    vocoderBandsDial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 13);
    vocoderBandsDial->label.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    vocoderBandsDial->slider.textFromValueFunction = [](double value)
    {
        return juce::String(transform::vocoder::bandCounts[static_cast<std::size_t>(juce::jlimit(0, 5, juce::roundToInt(value)))]);
    };
    vocoderBandsDial->slider.valueFromTextFunction = [](const juce::String& text)
    {
        const int value = text.getIntValue();
        int closest = 0;
        for (int i = 1; i < 6; ++i)
            if (std::abs(transform::vocoder::bandCounts[static_cast<std::size_t>(i)] - value) < std::abs(transform::vocoder::bandCounts[static_cast<std::size_t>(closest)] - value)) closest = i;
        return static_cast<double>(closest);
    };
    vocoderBandsDial->slider.setDoubleClickReturnValue(true, 3.0);
    vocoderBandsDial->slider.updateText();
    channelDials[0] = addDial("channelGate", "GATE", "Attenuate audio below this threshold. Minimum disables the noise gate.");
    channelDials[0]->slider.setName("NOISE GATE");
    channelDials[0]->label.setName("NOISE GATE");
    channelDials[0]->slider.setDoubleClickReturnValue(true, -80.0);
    channelDials[1] = addDial("channelComp", "COMP", "Increase dynamic compression and automatic makeup gain.");
    channelDials[1]->slider.setDoubleClickReturnValue(true, 0.0);
    channelDials[2] = addDial("channelLowCut", "LOW CUT", "Remove low-frequency rumble. Zero disables the filter.");
    channelDials[2]->slider.setDoubleClickReturnValue(true, 0.0);
    channelDials[3] = addDial("channelLow", "LOW", "Boost or cut the low-frequency band.");
    channelDials[3]->slider.setDoubleClickReturnValue(true, 0.0);
    channelDials[4] = addDial("channelMid", "MID", "Boost or cut the mid-frequency band.");
    channelDials[4]->slider.setDoubleClickReturnValue(true, 0.0);
    channelDials[5] = addDial("channelHigh", "HIGH", "Boost or cut the high-frequency band.");
    channelDials[5]->slider.setDoubleClickReturnValue(true, 0.0);
    channelDials[6] = addDial("channelPresence", "PRESENCE", "Boost or cut the upper-mid presence band.");
    channelDials[6]->slider.setDoubleClickReturnValue(true, 0.0);
    channelDials[7] = addDial("channelThreshold", "THRESH", "Level above which the compressor reduces gain.");
    channelDials[8] = addDial("channelRatio", "RATIO", "Compression ratio above the threshold.");
    channelDials[9] = addDial("channelAttack", "ATTACK", "How quickly compressor gain reduction increases.");
    channelDials[10] = addDial("channelRelease", "RELEASE", "How quickly compressor gain returns.");
    channelDials[11] = addDial("channelSaturation", "SAT", "Add soft saturation after dynamics and EQ.");
    constexpr std::array<double, 5> channelDefaults {{ -42.0, 8.0, 3.0, 100.0, 0.0 }};
    for (std::size_t i = 0; i < channelDefaults.size(); ++i)
        channelDials[7 + i]->slider.setDoubleClickReturnValue(true, channelDefaults[i]);
    channelDials[8]->slider.textFromValueFunction = [](double value) { return juce::String(value, 1) + ":1"; };
    channelDials[8]->slider.updateText();
    channelMeter.setInterceptsMouseClicks(false, false);
    content.addAndMakeVisible(channelMeter);
    deEssDials[0] = addDial("deEssFrequency", "FREQ", "Centre frequency of the sibilance detection band.");
    deEssDials[1] = addDial("deEssThreshold", "THRESHOLD", "Band level above which gain reduction begins.");
    deEssDials[2] = addDial("deEssRange", "RANGE", "Maximum attenuation of detected sibilance.");
    deEssDials[3] = addDial("deEssAttack", "ATTACK", "How quickly gain reduction responds to sibilance.");
    deEssDials[4] = addDial("deEssRelease", "RELEASE", "How quickly gain returns after sibilance.");
    deEssDials[5] = addDial("deEssBandwidth", "BANDWIDTH", "Adjust the width of the sibilance detection band.");
    deEssDials[6] = addDial("deEssAdaptive", "ADAPTIVE", "Raise the threshold relative to strong vocal body content.");
    constexpr std::array<double, 7> deEssDefaults {{ 6500.0, -24.0, 0.0, 2.0, 80.0, 100.0, 0.0 }};
    for (std::size_t i = 0; i < deEssDials.size(); ++i)
        deEssDials[i]->slider.setDoubleClickReturnValue(true, deEssDefaults[i]);
    configureFreezeRadio(deEssModeLabel, deEssModeButtons, deEssModeAttachment, "deEssMode", "MODE", "Reduce the selected band or the entire signal.", transform::deess::modeNames);
    configureFreezeRadio(deEssMonitorLabel, deEssMonitorButtons, deEssMonitorAttachment, "deEssMonitor", "MONITOR", "Listen to processed audio or only the removed signal.", transform::deess::monitorNames);
    deEssMeter.setInterceptsMouseClicks(false, false);
    content.addAndMakeVisible(deEssMeter);

    tuneKeyDial = addDial("tuneKey", "KEY", "Root note for the correction scale.");
    tuneKeyDial->slider.textFromValueFunction = [](double value)
    {
        return juce::String(transform::tune::keyNames[static_cast<std::size_t>(juce::jlimit(0, 11, juce::roundToInt(value)))]);
    };
    tuneKeyDial->slider.valueFromTextFunction = [](const juce::String& text)
    {
        for (std::size_t i = 0; i < transform::tune::keyNames.size(); ++i)
            if (text.trim().equalsIgnoreCase(transform::tune::keyNames[i])) return static_cast<double>(i);
        return 0.0;
    };
    tuneKeyDial->slider.setDoubleClickReturnValue(true, 0.0);
    tuneKeyDial->slider.updateText();
    configureTuneChoice(tuneScaleLabel, tuneScaleBox, "SCALE", "Allowed target notes. Custom uses the note buttons; MIDI uses held notes.", transform::tune::scaleNames);
    tuneScaleBox.getProperties().set("midiLearnId", "tuneScale");
    tuneScaleLabel.setJustificationType(juce::Justification::centredRight);
    tuneScaleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.parameters, "tuneScale", tuneScaleBox);
    tuneAmountDial = addDial("tuneAmount", "AMOUNT", "Correction strength. Zero leaves the audio unchanged.");
    tuneAmountDial->slider.setDoubleClickReturnValue(true, 0.0);
    tuneSpeedDial = addDial("tuneSpeed", "SPEED", "Correction response time. Zero is fastest; larger values glide.");
    tuneSpeedDial->slider.setDoubleClickReturnValue(true, 40.0);
    tuneToleranceDial = addDial("tuneTolerance", "TOLERANCE", "Leave pitch deviations within this many cents uncorrected.");
    tuneVibratoDial = addDial("tuneVibrato", "VIBRATO", "Preserve fast natural pitch variation while correcting slower drift.");
    tuneReferenceDial = addDial("tuneReference", "REFERENCE", "Frequency of the A4 tuning reference.");
    tuneReferenceDial->slider.setDoubleClickReturnValue(true, 440.0);
    for (std::size_t i = 0; i < tuneCustomButtons.size(); ++i)
    {
        auto& note = tuneCustomButtons[i];
        note.getProperties().set("midiLearnId", transform::tune::customIds[i]);
        note.setButtonText(transform::tune::keyNames[i]);
        note.setName(transform::tune::keyNames[i]);
        note.setTooltip("Include this pitch class in the custom correction scale.");
        note.getProperties().set("moduleTabStyle", true);
        note.getProperties().set("customTuneNote", true);
        note.setClickingTogglesState(true);
        content.addAndMakeVisible(note);
        tuneCustomAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.parameters, transform::tune::customIds[i], note);
    }
    for(std::size_t i=0;i<sendDials.size();++i)
    {
        const auto& send=transform::modules::sendInfo[i];
        auto* dial=sendDials[i]=addDial(send.id,transform::modules::info[i].name,send.help);
        dial->label.setName(send.name);
        dial->slider.setName(send.name);
        dial->label.setFont(juce::Font(juce::FontOptions(11.f,juce::Font::bold)));
        dial->label.getProperties().set("centredNativeHeading",true);
        dial->slider.getProperties().set("compactHarmonyReadout",true);
        dial->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,72,13);
        dial->slider.setDoubleClickReturnValue(true,0.0);
    }
    createSendPins();
    selectModule(processor.getEditorModule());

    const auto trackLockedMix = [this](Dial& dial)
    {
        const auto existing = dial.slider.onValueChange;
        dial.slider.onValueChange = [this, &dial, existing]
        {
            if (existing != nullptr)
                existing();
            if (mixLockButton.getToggleState() && ! restoringLockedMix)
                lockedMixValue = dial.slider.getValue();
        };
    };
    trackLockedMix(*mixDial);
    trackLockedMix(*browserMixDial);
    mixLockButton.setClickingTogglesState(true);
    mixLockButton.setName("Mix Lock");
    mixLockButton.getProperties().set("mixLockIcon", true);
    mixLockButton.getProperties().set(
        "activeColour", knobIndicatorColour.toString());
    mixLockButton.setTooltip(
        "Lock the current Mix level so loading presets cannot change it");
    mixLockButton.onClick = [this]
    {
        if (mixLockButton.getToggleState() && mixDial != nullptr)
            lockedMixValue = mixDial->slider.getValue();
        information.setText(
            mixLockButton.getToggleState()
                ? "MIX LOCK: ON | Presets retain the current Mix level."
                : "MIX LOCK: OFF | Presets can load their saved Mix level.",
            juce::dontSendNotification);
    };
    content.addAndMakeVisible(mixLockButton);

    bypassButton.sequencerDragId="bypass";
    bypassButton.getProperties().set("midiLearnId", "bypass");
    bypassButton.setName("Power");
    bypassButton.setTooltip("Switch Transform processing on or off");
    bypassButton.getProperties().set("ledOnly", true);
    bypassButton.getProperties().set("ledDiameter", 24.0f);
    bypassButton.getProperties().set(
        "activeColour", powerLedColour.toString());
    content.addAndMakeVisible(bypassButton);
    if (auto* parameter = processor.parameters.getParameter("bypass"))
        bypassAttachment = std::make_unique<juce::ParameterAttachment>(
            *parameter,
            [this](float value)
            {
                bypassButton.setToggleState(
                    value < 0.5f, juce::dontSendNotification);
            });
    bypassButton.onClick = [this]
    {
        // The host parameter is Bypass, while the UI presents Power.
        if (auto* parameter = processor.parameters.getParameter("bypass"))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(
                bypassButton.getToggleState() ? 0.0f : 1.0f);
            parameter->endChangeGesture();
        }
    };
    if (bypassAttachment != nullptr)
        bypassAttachment->sendInitialUpdate();

    sendsButton.setName("FX Sends");
    sendsButton.setTooltip("Open or close FX send levels. Enable the corresponding auxiliary outputs in the host.");
    sendsButton.getProperties().set("sendRoutingIcon",true);
    sendsButton.getProperties().set("yellowActive",true);
    sendsButton.getProperties().set("activeColour",presetAccentColour.toString());
    sendsButton.setClickingTogglesState(true);
    sendsButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    sendsButton.onClick=[this]{setSendsOpen(sendsButton.getToggleState());};
    content.addAndMakeVisible(sendsButton);
    presetBrowserButton.setName("Preset Browser");
    presetBrowserButton.setTooltip("Open or close the preset browser");
    presetBrowserButton.getProperties().set("listIcon", true);
    presetBrowserButton.getProperties().set("yellowActive", true);
    presetBrowserButton.getProperties().set(
        "activeColour", presetAccentColour.toString());
    presetBrowserButton.setClickingTogglesState(true);
    presetBrowserButton.onClick = [this]
    {
        setPresetBrowserOpen(presetBrowserButton.getToggleState());
    };
    content.addAndMakeVisible(presetBrowserButton);
    componentThemeEditor = std::make_unique<templateTheme::ComponentThemeEditor>(*this,
        processor.componentPalette(), processor.componentThemeFile(), processor.componentThemeSettings(),
        [this] { processor.componentThemeChanged(); refreshComponentTheme(); },
        [this](const juce::String& message) { information.setText(message, juce::dontSendNotification); },
        [this](bool visible) { componentThemeButton.setToggleState(visible, juce::dontSendNotification); });
    componentThemeButton.setName("Theme Editor");
    componentThemeButton.setTooltip("Customise and share the component colour palette");
    componentThemeButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    componentThemeButton.getProperties().set("themeGearIcon", true);
    componentThemeButton.getProperties().set("yellowActive", true);
    componentThemeButton.getProperties().set("activeColour", presetAccentColour.toString());
    componentThemeButton.setClickingTogglesState(false);
    componentThemeButton.onClick = [this] {
        componentThemeEditor->setZoomScale(juce::jmin(static_cast<float>(getWidth()) / designWidth,
            static_cast<float>(getHeight()) / activeDesignHeight()));
        componentThemeEditor->show(!componentThemeEditor->isVisible());
    };
    content.addAndMakeVisible(componentThemeButton);



    const auto configurePresetStepButton = [this](
        juce::ToggleButton& button, int direction,
        const juce::String& description)
    {
        button.setName(description);
        button.setTooltip(description);
        button.getProperties().set("presetArrowDirection", direction);
        button.setClickingTogglesState(false);
        content.addAndMakeVisible(button);
    };
    configurePresetStepButton(previousPresetButton, -1, "Previous preset");
    configurePresetStepButton(nextPresetButton, 1, "Next preset");
    previousPresetButton.onClick = [this] { stepPreset(-1); };
    nextPresetButton.onClick = [this] { stepPreset(1); };

    currentPresetLabel.setJustificationType(juce::Justification::centred);
    currentPresetLabel.setColour(juce::Label::backgroundColourId,
                                 juce::Colour(0xff14181d));
    currentPresetLabel.setColour(juce::Label::outlineColourId,
                                 knobTrackColour);
    currentPresetLabel.setColour(juce::Label::textColourId,
                                 knobValueColour);
    currentPresetLabel.setFont(juce::Font(
        juce::FontOptions(10.0f, juce::Font::bold)));
    currentPresetLabel.setMinimumHorizontalScale(0.68f);
    currentPresetLabel.setInterceptsMouseClicks(true, false);
    currentPresetLabel.setName("Current Preset");
    currentPresetLabel.onStep = [this](int direction) { stepPreset(direction); };
    currentPresetLabel.onShowMenu = [this] { showPresetQuickMenu(); };
    content.addAndMakeVisible(currentPresetLabel);

    const auto configureBrowserHeading = [this](
        juce::Label& label, const juce::String& text)
    {
        label.setText(text, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centredLeft);
        label.setColour(juce::Label::textColourId, knobLabelColour);
        label.setFont(juce::Font(juce::FontOptions(
            9.5f, juce::Font::bold)));
        content.addChildComponent(label);
    };
    configureBrowserHeading(presetFolderLabel, "FOLDERS");
    configureBrowserHeading(presetListLabel, "PRESETS");
    presetFolderTree.setRootItemVisible(false);
    presetFolderTree.setDefaultOpenness(false);
    presetFolderTree.setIndentSize(14);
    presetFolderTree.setColour(juce::TreeView::backgroundColourId,
                               juce::Colour(0xff11151a));
    presetFolderTree.setColour(juce::TreeView::linesColourId,
                               knobTrackColour);
    presetFolderTree.setColour(
        juce::TreeView::selectedItemBackgroundColourId,
        juce::Colours::transparentBlack);
    content.addChildComponent(presetFolderTree);
    presetList.setRowHeight(22);
    presetList.setColour(juce::ListBox::backgroundColourId,
                         juce::Colour(0xff11151a));
    presetList.setColour(juce::ListBox::outlineColourId, knobTrackColour);
    presetList.setOutlineThickness(1);
    presetList.onHorizontalStep = [this](int direction)
    {
        return handlePresetCursorKey(direction);
    };
    content.addChildComponent(presetList);

    const auto configureBrowserActionButton = [this](
        juce::ToggleButton& button, const juce::String& name,
        const juce::Identifier& icon)
    {
        button.setName(name);
        button.setTooltip(name);
        button.getProperties().set(icon, true);
        button.getProperties().set(
            "activeColour", presetAccentColour.toString());
        button.setClickingTogglesState(false);
        content.addChildComponent(button);
    };
    configureBrowserActionButton(
        presetSaveButton, "Save preset", juce::Identifier("saveIcon"));
    configureBrowserActionButton(
        presetSaveAsButton, "Save preset as", juce::Identifier("saveAsIcon"));
    configureBrowserActionButton(
        presetOpenFolderButton, "Open current preset folder",
        juce::Identifier("folderIcon"));
    presetSaveButton.onClick = [this] { saveCurrentPreset(); };
    presetSaveAsButton.onClick = [this] { showPresetSaveAs(); };
    presetOpenFolderButton.onClick = [this]
    {
        const auto root = TransformAudioProcessor::getPresetsDirectory();
        auto folder = selectedPresetFolder;
        if (! folder.isDirectory()
            || (folder != root && ! folder.isAChildOf(root)))
            folder = root;
        if (! folder.startAsProcess())
            information.setText(
                "PRESET FOLDER | The current folder could not be opened.",
                juce::dontSendNotification);
    };

    midiLearnButton.setName("MIDI LEARN");
    midiLearnButton.setTooltip("Click a highlighted control, then move a MIDI CC controller; right-click to clear its assignment.");
    midiLearnButton.setClickingTogglesState(true);
    midiLearnButton.getProperties().set("midiLearnIcon", true);
    midiLearnButton.getProperties().set("yellowActive", true);
    midiLearnButton.getProperties().set("activeColour", presetAccentColour.toString());
    midiLearnButton.onClick = [this] { setMidiLearnOpen(midiLearnButton.getToggleState()); };
    content.addAndMakeVisible(midiLearnButton);

    randomButton.setClickingTogglesState(false);
    randomButton.setName("Randomise");
    randomButton.getProperties().set("randomIcon", true);
    randomButton.getProperties().set(
        "activeColour", knobIndicatorColour.toString());
    randomButton.setTooltip(
        "Generate new settings for the selected module's applicable knobs, without changing its power or modes.");
    randomButton.onClick = [this] { randomiseSelectedModule(); };
    content.addAndMakeVisible(randomButton);

    information.setText(
        juce::String(JucePlugin_Name).toUpperCase() + " "
            + JucePlugin_VersionString + " | TUNE and PITCH available",
        juce::dontSendNotification);
    information.setColour(juce::Label::textColourId,
                          juce::Colours::lightgrey);
    information.setJustificationType(juce::Justification::centredLeft);
    information.setFont(juce::FontOptions(11.5f));
    information.setMinimumHorizontalScale(0.82f);
    content.addAndMakeVisible(information);

    int lowerPanelState = processor.getEditorLowerPanelState();
    if (lowerPanelState < 0)
        lowerPanelState = storedSettings.sequencerOpen ? 1 : 0;
    sequencerOpen = (lowerPanelState & 1) != 0;
    envelopeViewSelected = (lowerPanelState & 2) != 0;
    selectedSequencerBank = lowerPanelState >> 2;
    processor.setEditorLowerPanelState(lowerPanelState);
    for (int bank = 0; bank < transform::sequencer::bankCount; ++bank)
    {
        auto& panel = sequencerPanels[static_cast<size_t>(bank)];
        panel = std::make_unique<SequencerPanel>(
            processor, lookAndFeel,
            [this](juce::Graphics& g, juce::Rectangle<float> area)
            {
                paintPanelSurround(g, area, static_cast<float>(collapsedDesignHeight));
            },
            [this](const juce::String& helpText)
            {
                information.setText(helpText, juce::dontSendNotification);
            },
            [this] { return colourBarColour(); }, bank);
        content.addChildComponent(*panel);
        panel->setAnimate(storedSettings.sequencerAnimate);
        panel->setEnvView(envelopeViewSelected);
        panel->onEnvViewChanged=[this](bool enabled)
        {
            envelopeViewSelected = enabled;
            for(auto& other:sequencerPanels) if(other) other->setEnvView(enabled);
            storeLowerPanelState();
            updateSequencerTargetHighlights();
        };


        panel->onBankSelected = [this](int choice)
        {
            if (sequencerPanel == sequencerPanels[static_cast<size_t>(choice)].get()) return;
            if (sequencerPanel != nullptr) sequencerPanel->setVisible(false);
            selectedSequencerBank = choice;
            sequencerPanel = sequencerPanels[static_cast<size_t>(choice)].get();
            storeLowerPanelState();
            sequencerPanel->setVisible(sequencerOpen);
            sequencerPanel->timerTick();
            updateSequencerTargetHighlights();
            updateAnimatedParameterDisplays();
        };
        panel->onAnimateChanged = [this]
        {
            if (sequencerPanel == nullptr) return;
            const bool animate = sequencerPanel->getAnimate();
            for (auto& other : sequencerPanels) if (other != nullptr) other->setAnimate(animate);
            updateAnimatedParameterDisplays();
            saveInterfaceSettings(false, animate);
        };
    }
    sequencerPanel = sequencerPanels[static_cast<size_t>(selectedSequencerBank)].get();
    sequencerPanel->setVisible(sequencerOpen);

    sequencerButton.setClickingTogglesState(true);
    sequencerButton.setName("Sequencer");
    sequencerButton.setToggleState(sequencerOpen,
                                   juce::dontSendNotification);
    sequencerButton.getProperties().set("standardTextButton", true);
    sequencerButton.getProperties().set("yellowActive", true);
    sequencerButton.getProperties().set(
        "activeColour", controlAccentColour.toString());
    sequencerButton.setTooltip("Show or hide the sequencer");
    sequencerButton.onClick = [this]
    {
        setSequencerOpen(sequencerButton.getToggleState());
    };
    content.addAndMakeVisible(sequencerButton);
    sequencerButton.getProperties().set("hasSequencerPower", true);
    sequencerPowerButton.setName("Sequencer Master On");
    sequencerPowerButton.setTooltip("Enable or disable all three modulation sequencers");
    sequencerPowerButton.setClickingTogglesState(true);
    sequencerPowerButton.getProperties().set("midiLearnId", "sequencerMasterEnabled");
    sequencerPowerButton.getProperties().set("statusLedOnly", true);
    sequencerPowerButton.getProperties().set("activeColour", powerLedColour.toString());
    sequencerButton.addAndMakeVisible(sequencerPowerButton);
    sequencerPowerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.parameters, "sequencerMasterEnabled", sequencerPowerButton);

    midiLearnOverlay = std::make_unique<MidiLearnOverlay>(*this);
    content.addChildComponent(*midiLearnOverlay);
    midiLearnOverlay->setVisible(false);
    updateSequencerTargetHighlights();
    updatePresetNavigationDisplay();
    updatePresetBrowserVisibility();
    setResizable(true, true);
    updateZoomLimits();
    const float scale = static_cast<float>(processor.getEditorZoomPercent()) * 0.01f;
    setSize(juce::roundToInt(static_cast<float>(designWidth) * scale),
            juce::roundToInt(static_cast<float>(activeDesignHeight()) * scale));
    observedEditorWidth = getWidth();
    zoomTrackingReady = true;
    refreshComponentTheme();
    observedThemeValue = themeDial->slider.getValue();
    saveInterfaceSettings();
    startTimerHz(30);
}

TransformAudioProcessorEditor::~TransformAudioProcessorEditor()
{
    closingEditor = true;
    stopTimer();
    grainHoldModeButton.onClick=nullptr;
    grainBufferSwitches[0].onClick=nullptr;
    grainBufferSwitches[0].onStateChange=nullptr;
    if(grainHoldPressed&&grainHoldAttachment)
    {grainHoldPressed=false;grainHoldAttachment->setValueAsCompleteGesture(0.f);}
    juce::PopupMenu::dismissAllActiveMenus();
    presetFileChooser.reset();
    waveFileChooser.reset();
    if (presetOverwriteWindow != nullptr)
    {
        presetOverwriteWindow->exitModalState(0);
        presetOverwriteWindow->setLookAndFeel(nullptr);
        presetOverwriteWindow.reset();
    }
    if (presetDeleteWindow != nullptr)
    {
        presetDeleteWindow->exitModalState(0);
        presetDeleteWindow->setLookAndFeel(nullptr);
        presetDeleteWindow.reset();
    }
    componentThemeEditor.reset();
    processor.flushComponentTheme();
    processor.cancelMidiLearn();
    saveInterfaceSettings();
    sequencerPanel = nullptr;
    for (auto& panel : sequencerPanels) panel.reset();
    midiLearnOverlay.reset();
    if (presetFolderNameWindow != nullptr)
    {
        presetFolderNameWindow->exitModalState(0);
        presetFolderNameWindow->setLookAndFeel(nullptr);
        presetFolderNameWindow.reset();
    }
    content.removeMouseListener(this);
    presetFolderTree.setRootItem(nullptr);
    presetFolderRoot.reset();
    setLookAndFeel(nullptr);
}

bool TransformAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
    if(speakText.hasKeyboardFocus(true))return false;
    if (key.getKeyCode() == juce::KeyPress::leftKey)
        return handlePresetCursorKey(-1);
    if (key.getKeyCode() == juce::KeyPress::rightKey)
        return handlePresetCursorKey(1);
    return juce::AudioProcessorEditor::keyPressed(key);
}

void TransformAudioProcessorEditor::mouseDown(const juce::MouseEvent& event)
{
    if (! presetBrowserOpen || ! event.mods.isPopupMenu())
        return;
    for (auto* component = event.eventComponent; component != nullptr;
         component = component->getParentComponent())
    {
        if (component != &presetList)
            continue;
        const auto relative = event.getEventRelativeTo(&presetList);
        const int row = presetList.getRowContainingPosition(
            juce::roundToInt(relative.position.x),
            juce::roundToInt(relative.position.y));
        if (row < 0)
            showPresetContextMenu({}, event.getScreenPosition());
        return;
    }
}

void TransformAudioProcessorEditor::mouseEnter(const juce::MouseEvent& event)
{
    const auto isWithin = [](juce::Component* component,
                             const juce::Component& owner)
    {
        for (auto* current = component; current != nullptr;
             current = current->getParentComponent())
            if (current == &owner)
                return true;
        return false;
    };
    for (const auto& dial : dials)
        if (isWithin(event.eventComponent, dial->slider)
            || isWithin(event.eventComponent, dial->label))
        {
            information.setText(
                parameterHelp(dial->slider.getName(), dial->help),
                juce::dontSendNotification);
            return;
        }
    if (sequencerPanel != nullptr
        && isWithin(event.eventComponent, *sequencerPanel))
        return;
    const auto help = componentHelp(event.eventComponent, content);
    if (help.isNotEmpty())
        information.setText(help, juce::dontSendNotification);
}

TransformAudioProcessorEditor::Dial* TransformAudioProcessorEditor::addDial(
    const char* id, const char* caption, const char* description,
    bool attachToParameter)
{
    auto dial = std::make_unique<Dial>();
    dial->help = description;
    dial->parameterId = attachToParameter ? juce::String(id)
                                          : juce::String();
    dial->slider.setSliderStyle(
        juce::Slider::RotaryHorizontalVerticalDrag);
    dial->slider.setTextBoxStyle(
        juce::Slider::TextBoxBelow, false, 72, 18);
    dial->slider.setMouseDragSensitivity(80);
    dial->slider.setColour(
        juce::Slider::rotarySliderFillColourId, knobIndicatorColour);
    dial->slider.setColour(
        juce::Slider::textBoxTextColourId, knobValueColour);
    dial->slider.setColour(juce::Slider::textBoxBackgroundColourId,
                           juce::Colours::transparentBlack);
    dial->slider.setColour(juce::Slider::textBoxOutlineColourId,
                           juce::Colours::transparentBlack);
    dial->label.setText(caption, juce::dontSendNotification);
    auto* pointer = dial.get();
    dial->label.parameterIdProvider = [pointer]
    {
        return pointer->parameterId;
    };
    if (attachToParameter) dial->slider.getProperties().set("midiLearnId", id);
    // Display captions can be compact; the information strip uses full names.
    const juce::String shortName(caption);
    const auto fullName = [&]() -> juce::String
    {
        if (shortName == "OUT") return "OUTPUT";
        if (shortName == "INT") return "INTERVAL";
        if (shortName == "MOD RATE") return "MODULATION RATE";
        if (shortName == "MOD DEPTH") return "MODULATION DEPTH";
        if (shortName == "FB LP") return "FEEDBACK LOW PASS";
        if (shortName == "MOD IN") return "MODULATOR INPUT";
        if (shortName == "CAR IN") return "CARRIER INPUT";
        if (shortName == "COMP") return "COMPRESSION";
        if (shortName == "THRESH") return "THRESHOLD";
        if (shortName == "SAT") return "SATURATION";
        if (shortName == "FREQ") return "FREQUENCY";
        if (shortName == "HUMAN") return "HUMANISE";
        if (shortName == "SUB") return "SUB OCTAVE";
        return shortName;
    }();
    dial->slider.setName(fullName);
    dial->slider.setTooltip(description);
    dial->label.setName(fullName);
    dial->label.setTooltip(description);
    dial->label.setJustificationType(juce::Justification::centredTop);
    dial->label.setInterceptsMouseClicks(true, false);
    dial->label.setColour(juce::Label::textColourId, knobLabelColour);
    dial->label.setFont(juce::Font(juce::FontOptions(
        10.5f, juce::Font::bold)));
    content.addAndMakeVisible(dial->slider);
    content.addAndMakeVisible(dial->label);
    if (attachToParameter)
    {
        dial->attachment = std::make_unique<SliderAttachment>(
            processor.parameters, id, dial->slider);
        if(auto* param=processor.parameters.getParameter(id)) dial->slider.configureSmoothTravel(*param);
        dial->slider.configureBipolarDetent();
        // SliderAttachment installs its own formatter; apply units afterwards.
        // All main-panel numeric parameters use their real (not normalised) values.
        if (auto* parameter = processor.parameters.getParameter(id))
        {
            const double initValue = parameter->convertFrom0to1(parameter->getDefaultValue());
            pointer->slider.onInitReset = [pointer, initValue]
            {
                pointer->slider.setValue(initValue, juce::sendNotificationSync);
            };
            const auto unit = parameter->getLabel();
            if (unit.isNotEmpty())
            {
                const auto interval = parameter->getNormalisableRange().interval;
                const int decimals = interval >= 1.0f ? 0 : (interval > 0.0f && interval < 0.099f ? 2 : 1);
                const auto suffix = unit == "%" ? unit : " " + unit;
                dial->slider.setTextValueSuffix({});
                dial->slider.textFromValueFunction = [decimals, suffix](double value)
                {
                    return juce::String(value, decimals) + suffix;
                };
                dial->slider.valueFromTextFunction = [](const juce::String& text)
                {
                    return text.getDoubleValue();
                };
                dial->slider.updateText();
            }
        }
    }
    if (attachToParameter)
        pointer->slider.onSavedStateReset = [this, pointer]
        {
            return restoreDialFromSavedState(*pointer);
        };
    pointer->slider.onValueChange = [this, pointer]
    {
        information.setText(
            parameterHelp(pointer->slider.getName(), pointer->help),
            juce::dontSendNotification);
    };
    dials.push_back(std::move(dial));
    return pointer;
}

void TransformAudioProcessorEditor::randomiseSelectedModule()
{
    if (presetBrowserOpen || sendsOpen)
        return;

    // Refresh contextual availability (including the alternate FREQ knobs)
    // before selecting the visible controls. Never change an operating mode.
    updateModuleStatus();
    juce::Random random;
    int changed = 0;
    for (const auto& entry : dials)
    {
        auto& dial = *entry;
        if (&dial == mixDial || &dial == outputDial || &dial == themeDial
            || std::find(pinnedSendDials.begin(),pinnedSendDials.end(),&dial)!=pinnedSendDials.end()
            || &dial == browserMixDial || !dial.slider.isVisible()
            || !dial.slider.isEnabled() || dial.parameterId.isEmpty())
            continue;

        const auto& id = dial.parameterId;
        // Keep input gain staging, tuning reference and noise gate intentional.
        if (id == "vocoderModIn" || id == "vocoderCarIn"
            || id == "tuneReference" || id == "channelGate")
            continue;

        bool mutedVoice = false;
        if (selectedModule == static_cast<int>(transform::modules::Id::harmony))
            for (std::size_t voice = 0; voice < harmonyDials.size(); ++voice)
                if (!harmonyVoicePower[voice].getToggleState())
                    for (const auto* voiceDial : harmonyDials[voice])
                        if (voiceDial == &dial) mutedVoice = true;
        if (mutedVoice)
            continue;

        auto* parameter = processor.parameters.getParameter(id);
        if (parameter == nullptr)
            continue;

        // Use the real parameter mapping (including skew and discrete steps).
        // Moderate the default random range; cap gain-sensitive controls more
        // tightly. The underlying parameter ranges themselves remain unchanged.
        float low = 0.10f, high = 0.90f;
        const auto restrictTo = [&](float minimum, float maximum)
        {
            low = parameter->convertTo0to1(minimum);
            high = parameter->convertTo0to1(maximum);
        };
        if (id == "tuneKey" || id == "vocoderBands" || id == "freqDivision")
        {
            low = 0.0f;
            high = 1.0f;
        }
        else if (id == "pitchFeedback" || id == "freqFeedback" || id == "grainFeedback")
            restrictTo(0.0f, 35.0f);
        else if (id.startsWith("harmony") && id.endsWith("Level"))
            restrictTo(5.0f, 20.0f);
        else if (id == "channelLow" || id == "channelMid"
                 || id == "channelHigh" || id == "channelPresence")
            restrictTo(-3.0f, 3.0f);
        else if (id == "vocoderContour" || id == "grainGain")
            restrictTo(-4.0f, 4.0f);
        else if (id == "grainMix")
            restrictTo(-30.0f, 70.0f);
        else if (id == "deEssRange")
            restrictTo(0.0f, 12.0f);
        else if (id.endsWith("Blend"))
            restrictTo(35.0f, 85.0f);

        const float normalised = low + (high - low) * random.nextFloat();
        const auto& range = parameter->getNormalisableRange();
        const float value = parameter->convertTo0to1(
            range.snapToLegalValue(parameter->convertFrom0to1(normalised)));
        if (value == parameter->getValue())
            continue;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(value);
        parameter->endChangeGesture();
        ++changed;
    }
    information.setText(
        juce::String("RANDOMISE | ")
            + transform::modules::info[static_cast<std::size_t>(selectedModule)].name
            + (changed > 0 ? " settings randomised." : " has no changed eligible settings."),
        juce::dontSendNotification);
}

bool TransformAudioProcessorEditor::restoreDialFromSavedState(Dial& dial)
{
    if (dial.parameterId.isEmpty())
        return false;
    const auto saved = processor.getSavedParameterValue(dial.parameterId);
    if (! saved.has_value())
        return false;
    dial.slider.setValue(*saved, juce::sendNotificationSync);
    information.setText(
        "RESTORED: " + dial.label.getText() + " = "
            + dial.slider.getTextFromValue(dial.slider.getValue())
            + "\nReturned to the value stored in the current saved state.",
        juce::dontSendNotification);
    return true;
}

juce::Colour TransformAudioProcessorEditor::filterAccent(int filterIndex) const
{
    return filterIndex == 1 ? templateTheme::colour(processor.componentPalette(), templateTheme::effectAccent) : filterColourForId(filterIndex, 0);
}

void TransformAudioProcessorEditor::refreshComponentTheme()
{
    const auto& palette = processor.componentPalette();
    lookAndFeel.setThemePalette(palette);
    zoomLookAndFeel.setThemePalette(palette);
    observedThemeRevision = processor.componentThemeRevision();
    if (themeDial != nullptr) themeDial->slider.setValue(palette.themePercent.value_or(50.0), juce::dontSendNotification);
    for (auto& panel : sequencerPanels) if (panel != nullptr) panel->refreshComponentTheme(palette);
    const auto apply = [&](const auto& self, juce::Component& component) -> void
    {
        const auto update = [&](int id)
        {
            if (!component.isColourSpecified(id)) return;
            const juce::Identifier key("themeFactory_" + juce::String(id));
            auto& properties = component.getProperties();
            if (!properties.contains(key)) properties.set(key, component.findColour(id).toString());
            const auto base = juce::Colour::fromString(properties[key].toString());
            component.setColour(id,templateTheme::mapColour(palette,base));
        };
        if (auto* label = dynamic_cast<ParameterDragLabel*>(&component)) label->refreshThemeColour();
        else if (dynamic_cast<juce::Label*>(&component) != nullptr)
        {
            update(juce::Label::textColourId); update(juce::Label::backgroundColourId); update(juce::Label::outlineColourId);
        }
        if (dynamic_cast<juce::Slider*>(&component) != nullptr)
        {
            update(juce::Slider::textBoxTextColourId); update(juce::Slider::textBoxBackgroundColourId); update(juce::Slider::textBoxOutlineColourId);
        }
        else if (dynamic_cast<juce::TextEditor*>(&component) != nullptr)
        {
            update(juce::TextEditor::textColourId);update(juce::TextEditor::backgroundColourId);
            update(juce::TextEditor::outlineColourId);update(juce::TextEditor::focusedOutlineColourId);
            update(juce::TextEditor::highlightColourId);update(juce::TextEditor::highlightedTextColourId);
        }
        else if (dynamic_cast<juce::ComboBox*>(&component) != nullptr)
        {
            update(juce::ComboBox::backgroundColourId); update(juce::ComboBox::textColourId);
            update(juce::ComboBox::outlineColourId); update(juce::ComboBox::arrowColourId);
        }
        else
        {
            if (dynamic_cast<juce::ToggleButton*>(&component) != nullptr) update(juce::ToggleButton::textColourId);
            if (dynamic_cast<juce::TextButton*>(&component) != nullptr)
            {
                update(juce::TextButton::buttonColourId); update(juce::TextButton::textColourOffId);
            }
            if (dynamic_cast<juce::ListBox*>(&component) != nullptr)
            { update(juce::ListBox::backgroundColourId); update(juce::ListBox::outlineColourId); }
            else if (dynamic_cast<juce::TreeView*>(&component) != nullptr)
            { update(juce::TreeView::backgroundColourId); update(juce::TreeView::linesColourId); }
            else
                for (int i=0;i<component.getNumChildComponents();++i) self(self,*component.getChildComponent(i));
        }
        component.repaint();
    };
    apply(apply,content);
    repaint();
}

juce::Colour TransformAudioProcessorEditor::colourBarColour() const
{
    // The bar and target depth dials use the exact rightmost gradient top.
    return templateTheme::colour(processor.componentPalette(), templateTheme::effectTop);
}

void TransformAudioProcessorEditor::paintPanelSurround(
    juce::Graphics& g, juce::Rectangle<float> area, float globalY) const
{
    const float theme = themeDial != nullptr
        ? static_cast<float>(themeDial->slider.getValue()) : 50.0f;
    templateTheme::paintSurround(g,area,globalY,designWidth,expandedDesignHeight,
                                  backgroundImage,theme,processor.componentPalette());
}

void TransformAudioProcessorEditor::TunerDisplay::setReading(
    float hz, bool enabled, bool masterPower, int targetNote, float referenceHz)
{
    if (! std::isfinite(hz) || hz <= 0.0f || !enabled || !masterPower)
    {
        hz = 0.0f;
        targetNote = -1;
    }
    if (frequency != hz || tuningEnabled != enabled || masterEnabled != masterPower || targetMidi != targetNote || reference != referenceHz)
    {
        frequency = hz;
        reference = referenceHz;
        targetMidi = targetNote;
        tuningEnabled = enabled;
        masterEnabled = masterPower;
        repaint();
    }
}

void TransformAudioProcessorEditor::TunerDisplay::paint(juce::Graphics& g)
{
    g.addTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / 374.0f, static_cast<float>(getHeight()) / 122.0f));
    const bool valid = frequency > 0.0f;
    const auto reading = transform::tune::noteForFrequency(frequency, reference);
    const float cents = reading.cents;
    const auto accent = !valid ? templateTheme::ink(*this, knobLabelColour)
        : (std::abs(cents) <= 3.0f ? templateTheme::ink(*this, powerLedColour) : templateTheme::ink(*this, knobIndicatorColour));
    const auto font = [&g](float size, bool bold)
    {
        g.setFont(juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain)));
    };
    const auto text = [&g](const juce::String& value, int x, int y, int w, int h)
    {
        g.drawFittedText(value, x, y, w, h, juce::Justification::centred, 1);
    };
    const auto noteName = [](int midi) -> juce::String
    {
        if (midi < 0 || midi > 127) return "--";
        return juce::String(transform::tune::keyNames[static_cast<size_t>(midi % 12)])
            + juce::String(midi / 12 - 1);
    };
    g.setColour(templateTheme::ink(*this, knobLabelColour));
    font(10.5f, true);
    text("INPUT NOTE", 0, 1, 110, 15);
    text("FREQUENCY", 112, 1, 150, 15);
    text("TARGET NOTE", 264, 1, 110, 15);
    g.setColour(accent);
    font(25.0f, true);
    text(valid ? noteName(reading.midi) : "--", 0, 16, 110, 31);
    font(18.0f, true);
    text(valid ? juce::String(frequency, 1) + " Hz" : "-- Hz", 112, 16, 150, 31);
    g.setColour(templateTheme::ink(*this, knobIndicatorColour));
    font(25.0f, true);
    text(valid ? noteName(targetMidi) : "--", 264, 16, 110, 31);
    const float left = 25.0f, right = 349.0f;
    const float centre = (left + right) * 0.5f;
    g.setColour(templateTheme::ink(*this, knobTrackColour));
    g.fillRoundedRectangle(left, 64.0f, right - left, 4.0f, 2.0f);
    for (int tick = -50; tick <= 50; tick += 5)
    {
        const float x = centre + static_cast<float>(tick) * (right - left) / 100.0f;
        const bool major = tick % 10 == 0;
        g.setColour(tick == 0 ? templateTheme::ink(*this, powerLedColour) : templateTheme::ink(*this, knobLabelColour).withAlpha(major ? 0.7f : 0.35f));
        g.drawVerticalLine(juce::roundToInt(x), major ? 58.0f : 62.0f, 74.0f);
    }
    if (valid)
    {
        const float x = centre + juce::jlimit(-50.0f, 50.0f, cents) * (right - left) / 100.0f;
        juce::Path marker;
        marker.addTriangle(x - 5.0f, 49.0f, x + 5.0f, 49.0f, x, 58.0f);
        g.setColour(accent);
        g.fillPath(marker);
        g.drawLine(x, 58.0f, x, 76.0f, 2.0f);
    }
    g.setColour(templateTheme::ink(*this, knobLabelColour));
    font(10.0f, false);
    text("-50", 2, 77, 46, 15);
    text("0", 164, 77, 46, 15);
    text("+50", 326, 77, 46, 15);
    g.setColour(accent);
    font(13.0f, true);
    const juce::String deviation = valid ? (cents > 0.0f ? juce::String("+") : juce::String())
        + juce::String(cents, 1) + " cents" : juce::String("-- cents");
    text(deviation, 0, 91, 374, 16);
    g.setColour(templateTheme::ink(*this, knobValueColour));
    font(10.0f, false);
    text("A4 = " + juce::String(reference, 1) + " Hz", 0, 108, 374, 14);
}

void TransformAudioProcessorEditor::updateGrainVisibility()
{
    using namespace transform::grain;
    const bool main=fxPanelVisible()&&selectedModule==static_cast<int>(transform::modules::Id::grain);
    const bool buffer=fxPanelVisible()&&selectedModule==static_cast<int>(transform::modules::Id::buffer);
    grainDisplay.setVisible(main);grainBufferDisplay.setVisible(buffer);
    grainSyncButton.setVisible(main);grainSyncLabel.setVisible(main);
    const bool sync=grainSyncButton.getToggleState();
    const bool enabled=modulePower[transform::modules::index(transform::modules::Id::buffer)].getToggleState();
    const bool lengthSynced=grainLengthSyncButton.getToggleState();
    grainLengthSyncButton.setVisible(buffer);grainLengthSyncLabel.setVisible(buffer);
    grainLengthSyncButton.setEnabled(enabled);grainLengthSyncLabel.setEnabled(enabled);
    for(std::size_t i=0;i<grainDials.size();++i)
        if(auto* dial=grainDials[i])
        {
            const bool show=i<mainCount?(main&&(i!=1||!sync)&&(i!=20||sync)):
                (buffer&&(i!=length||!lengthSynced)&&(i!=lengthGrid||lengthSynced));
            dial->label.setVisible(show);dial->slider.setVisible(show);
            if(i>=mainCount)
            {
                const bool use=enabled&&(i!=threshold||processor.parameters.getRawParameterValue("grainTrigger")->load()>=1.5f);
                dial->label.setEnabled(use);dial->slider.setEnabled(use);
            }
        }
    for(std::size_t i=0;i<bufferDials.size();++i)
        if(auto* dial=bufferDials[i])
        {
            dial->label.setVisible(buffer);
            dial->slider.setVisible(buffer);
            dial->label.setEnabled(enabled);
            dial->slider.setEnabled(enabled);
        }
    for(auto& button:grainBufferSwitches)
    {
        button.setVisible(buffer);
        button.setEnabled(enabled);
    }
    if(grainHoldPressed&&(!buffer||!enabled))
    {grainHoldPressed=false;grainHoldAttachment->setValueAsCompleteGesture(0.f);}
    for(auto& heading:grainBufferModeLabels)
    {heading.setVisible(buffer);heading.setEnabled(enabled);}
    const auto showMode=[buffer,enabled](auto& buttons)
    {
        for(auto& button:buttons){button.setVisible(buffer);button.setEnabled(enabled);}
    };
    showMode(grainDirectionButtons);showMode(grainTriggerButtons);
    grainHoldModeButton.setVisible(buffer);grainHoldModeButton.setEnabled(enabled);
    grainCaptureButton.setVisible(buffer);
    grainCaptureButton.setEnabled(enabled&&processor.parameters.getRawParameterValue("bypass")->load()<.5f);
}

// Vortex v1.32.2 ordered five-slot pins, adapted to stable Transform FX IDs.
void TransformAudioProcessorEditor::createSendPins()
{
    for(int index=0;index<transform::sendPins::count;++index)
    {
        const auto i=static_cast<std::size_t>(index);
        auto* original=sendDials[i];
        // Wide enough for 100.0%; the LED hit target is outside its slider.
        original->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,48,13);
        auto* copy=addDial(original->parameterId.toRawUTF8(),
            transform::modules::selectorName(static_cast<transform::modules::Id>(i)),
            original->help.toRawUTF8());
        pinnedSendDials[i]=copy;
        copy->label.setName(original->label.getName());
        copy->slider.setName(original->slider.getName());
        copy->label.setTooltip(original->label.getTooltip());
        copy->slider.setTooltip(original->slider.getTooltip());
        copy->label.getProperties().set("centredNativeHeading",true);
        copy->label.nativeMarkerGap=2.0f;
        copy->slider.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
        copy->slider.setDoubleClickReturnValue(true,0.0);
        copy->label.setVisible(false);
        copy->slider.setVisible(false);

        auto& led=sendPinButtons[i];
        led.setName(original->slider.getName()+" PIN");
        led.setButtonText({});
        led.setClickingTogglesState(false);
        led.getProperties().set("statusLedOnly",true);
        led.getProperties().set("sendPinLed",true);
        led.setTooltip("Pin this send to the toolbar, or remove it. Up to five pins are saved with each preset.");
        led.onClick=[this,index]
        {
            const auto before=processor.getSendPins();
            const auto after=transform::sendPins::toggle(before,index);
            if(before==after)
            {
                information.setText("FX SENDS | Five sends already pinned. Unpin one before adding another.",
                    juce::dontSendNotification);
                return;
            }
            processor.setSendPins(after,true);
            refreshSendPins();
            const auto layout=transform::sendPins::decode(after);
            const bool pinned=std::find(layout.begin(),layout.end(),index)!=layout.end();
            information.setText(sendDials[static_cast<std::size_t>(index)]->slider.getName()
                +(pinned?" | Pinned to toolbar.":" | Removed from toolbar."),juce::dontSendNotification);
        };
        content.addChildComponent(led);
    }
}

void TransformAudioProcessorEditor::layoutSendPins()
{
    const auto layout=transform::sendPins::decode(displayedSendPins);
    for(int slot=0;slot<transform::sendPins::limit;++slot)
    {
        const auto index=layout[static_cast<std::size_t>(slot)];
        if(index<0) break;
        auto* dial=pinnedSendDials[static_cast<std::size_t>(index)];
        // Vortex's 40 x 34 rotary and 12 px header; five cells fit
        // between Transform's original logo and FX SENDS icon.
        const int centre=337+58*slot;
        const auto font=dial->label.getFont();
        const float captionWidth=juce::GlyphArrangement::getStringWidth(font,dial->label.getText().trim());
        const float markerWidth=juce::GlyphArrangement::getStringWidth(font,"::");
        // Measure the native heading, with the drag marker outside its centred
        // caption. Keep the original font and fit the available header strip.
        const int left=juce::jmax(302,static_cast<int>(std::floor(
            static_cast<float>(centre)-captionWidth*0.5f-markerWidth-dial->label.nativeMarkerGap-1.0f)));
        const int right=juce::jmin(595,static_cast<int>(std::ceil(
            static_cast<float>(centre)+captionWidth*0.5f+1.0f)));
        dial->label.nativeCaptionCentreX=static_cast<float>(centre-left);
        dial->label.setBounds(left,2,right-left,12);
        dial->slider.setBounds(centre-20,15,40,34);
    }
}

void TransformAudioProcessorEditor::refreshSendPins()
{
    displayedSendPins=processor.getSendPins();
    const auto layout=transform::sendPins::decode(displayedSendPins);
    for(int index=0;index<transform::sendPins::count;++index)
    {
        const auto i=static_cast<std::size_t>(index);
        const bool pinned=std::find(layout.begin(),layout.end(),index)!=layout.end();
        if(auto* copy=pinnedSendDials[i])
        {
            copy->label.setVisible(pinned);
            copy->slider.setVisible(pinned);
        }
        sendPinButtons[i].setToggleState(pinned,juce::dontSendNotification);
        sendPinButtons[i].setVisible(!presetBrowserOpen && sendsOpen);
    }
    layoutSendPins();
    if(midiLearnOverlay!=nullptr && midiLearnOverlay->isVisible()) midiLearnOverlay->refresh();
}

void TransformAudioProcessorEditor::updateSendAppearance()
{
    // Exact Vortex editable bypass dimming, in both representations.
    // Keep pin LEDs independent of the module's enable state.
    constexpr float bypassAlpha=0.58f;
    for(std::size_t i=0;i<sendDials.size();++i)
    {
        const auto* raw=processor.parameters.getRawParameterValue(transform::modules::info[i].parameterId);
        const auto animated=processor.getSequencerAnimatedNormalised(transform::modules::info[i].parameterId);
        const bool enabled=animated.has_value()?*animated>=.5f:raw!=nullptr && raw->load()>=0.5f;
        for(auto* dial:{sendDials[i],pinnedSendDials[i]})
        {
            if(!dial) continue;
            auto& sliderProperties=dial->slider.getProperties();
            if(sliderProperties.contains("effectBypassed")
                && static_cast<bool>(sliderProperties.getWithDefault("effectBypassed",false))==!enabled)
                continue;
            dial->slider.setAlpha(enabled?1.0f:bypassAlpha);
            dial->label.setAlpha(enabled?1.0f:bypassAlpha);
            sliderProperties.set("effectBypassed",!enabled);
            if(!enabled)
            {
                sliderProperties.remove("animatedNormalised");
                dial->slider.repaint();
            }
        }
    }
}

void TransformAudioProcessorEditor::updateModuleEditorVisibility()
{
    for(auto* dial:sendDials) if(dial)
    {
        dial->label.setVisible(sendsOpen && !presetBrowserOpen);
        dial->slider.setVisible(sendsOpen && !presetBrowserOpen);
    }
    const bool isTune = selectedModule == static_cast<int>(transform::modules::Id::tune);
    const bool isPitch = selectedModule == static_cast<int>(transform::modules::Id::pitch);
    const bool isHarmony = selectedModule == static_cast<int>(transform::modules::Id::harmony);
    const bool isFreq = selectedModule == static_cast<int>(transform::modules::Id::freq);
    const bool isFreeze = selectedModule == static_cast<int>(transform::modules::Id::freeze);
    updateGrainVisibility();
    const bool isMorph = selectedModule == static_cast<int>(transform::modules::Id::morph);
    const bool isVocoder = selectedModule == static_cast<int>(transform::modules::Id::vocoder);
    const bool isDeEss = selectedModule == static_cast<int>(transform::modules::Id::deEss);
    const bool isChannel = selectedModule == static_cast<int>(transform::modules::Id::channel);
    for (auto* dial : channelDials)
        if (dial != nullptr)
        {
            dial->label.setVisible(fxPanelVisible() && isChannel);
            dial->slider.setVisible(fxPanelVisible() && isChannel);
        }
    channelMeter.setVisible(fxPanelVisible() && isChannel);
    const bool isSpeak=fxPanelVisible()&&selectedModule==static_cast<int>(transform::modules::Id::speak);
    speakText.setVisible(isSpeak);
    speakTriggerButton.setVisible(isSpeak);
    for(auto& choice:speakInputButtons)choice.setVisible(isSpeak);
    for(auto& choice:speakModeButtons)choice.setVisible(isSpeak);
    for(auto* dial:speakDials)if(dial)
    {
        dial->label.setVisible(isSpeak);
        dial->slider.setVisible(isSpeak);
    }
    pitchAlgorithmLabel.setVisible(fxPanelVisible() && isPitch);
    for (auto& button : pitchAlgorithmButtons) button.setVisible(fxPanelVisible() && isPitch);
    deEssModeLabel.setVisible(fxPanelVisible() && isDeEss);
    for (auto& button : deEssModeButtons) button.setVisible(fxPanelVisible() && isDeEss);
    deEssMonitorLabel.setVisible(fxPanelVisible() && isDeEss);
    for (auto& button : deEssMonitorButtons) button.setVisible(fxPanelVisible() && isDeEss);
    deEssMeter.setVisible(fxPanelVisible() && isDeEss);
    for (auto* dial : deEssDials)
        if (dial != nullptr)
        {
            dial->label.setVisible(fxPanelVisible() && isDeEss);
            dial->slider.setVisible(fxPanelVisible() && isDeEss);
        }
    tunerDisplay.setVisible(fxPanelVisible() && isTune);
    freqModeLabel.setVisible(fxPanelVisible() && isFreq);
    for (auto& button : freqModeButtons) button.setVisible(fxPanelVisible() && isFreq);
    morphModeLabel.setVisible(fxPanelVisible() && isMorph);
    for (auto& button : morphModeButtons) button.setVisible(fxPanelVisible() && isMorph);
    freqSyncButton.setVisible(fxPanelVisible() && isFreq);
    freqRelativeButton.setVisible(fxPanelVisible() && isFreq);
    harmonyModeLabel.setVisible(fxPanelVisible() && isHarmony);
    for (auto& button : harmonyModeButtons) button.setVisible(fxPanelVisible() && isHarmony);
    vocoderCarrierLabel.setVisible(fxPanelVisible() && isVocoder);
    for (auto& button : vocoderCarrierButtons) button.setVisible(fxPanelVisible() && isVocoder);
    vocoderBandsDial->label.setVisible(fxPanelVisible() && isVocoder);
    vocoderBandsDial->slider.setVisible(fxPanelVisible() && isVocoder);
    for (auto* dial : vocoderDials)
        if (dial != nullptr)
        {
            dial->label.setVisible(fxPanelVisible() && isVocoder);
            dial->slider.setVisible(fxPanelVisible() && isVocoder);
        }
    for (auto* dial : morphDials)
        if (dial != nullptr)
        {
            dial->label.setVisible(fxPanelVisible() && isMorph);
            dial->slider.setVisible(fxPanelVisible() && isMorph);
        }
    updateCreativeVisibility();
    freezeAlgorithmLabel.setVisible(fxPanelVisible() && isFreeze);
    for (auto& button : freezeAlgorithmButtons) button.setVisible(fxPanelVisible() && isFreeze);
    const bool showFreezeVoices = fxPanelVisible() && isFreeze
        && freezeAlgorithmButtons[1].getToggleState() && freezeModeButtons[2].getToggleState();
    freezeVoiceModeLabel.setVisible(showFreezeVoices);
    for (auto& button : freezeVoiceModeButtons) button.setVisible(showFreezeVoices);
    freezeModeLabel.setVisible(fxPanelVisible() && isFreeze);
    for (auto& button : freezeModeButtons) button.setVisible(fxPanelVisible() && isFreeze);
    freezeDirectionLabel.setVisible(fxPanelVisible() && isFreeze);
    for (auto& button : freezeDirectionButtons) button.setVisible(fxPanelVisible() && isFreeze);
    for (auto* dial : freezeDials)
        if (dial != nullptr)
        {
            dial->label.setVisible(fxPanelVisible() && isFreeze);
            dial->slider.setVisible(fxPanelVisible() && isFreeze);
        }
    for (auto* dial : freqDials)
        if (dial != nullptr)
        {
            dial->label.setVisible(fxPanelVisible() && isFreq);
            dial->slider.setVisible(fxPanelVisible() && isFreq);
        }
    const bool showRelative = fxPanelVisible() && isFreq && freqRelativeButton.getToggleState();
    freqRelativeDial->label.setVisible(showRelative);
    freqRelativeDial->slider.setVisible(showRelative);
    freqDials[0]->label.setVisible(fxPanelVisible() && isFreq && !showRelative);
    freqDials[0]->slider.setVisible(fxPanelVisible() && isFreq && !showRelative);
    const bool showSyncDelay = fxPanelVisible() && isFreq && freqSyncButton.getToggleState();
    freqDivisionDial->label.setVisible(showSyncDelay);
    freqDivisionDial->slider.setVisible(showSyncDelay);
    freqDials[3]->label.setVisible(fxPanelVisible() && isFreq && !showSyncDelay);
    freqDials[3]->slider.setVisible(fxPanelVisible() && isFreq && !showSyncDelay);
    for (std::size_t i = 0; i < harmonyDials.size(); ++i)
    {
        harmonyVoicePower[i].setVisible(fxPanelVisible() && isHarmony);
        for (auto* dial : harmonyDials[i])
            if (dial != nullptr)
            {
                dial->label.setVisible(fxPanelVisible() && isHarmony);
                dial->slider.setVisible(fxPanelVisible() && isHarmony);
            }
    }
    for (auto* component : { static_cast<juce::Component*>(&tuneScaleLabel),
                             static_cast<juce::Component*>(&tuneScaleBox) })
        component->setVisible(fxPanelVisible() && isTune);
    for (auto& note : tuneCustomButtons) note.setVisible(fxPanelVisible() && isTune);
    for (auto* dial : { tuneKeyDial, tuneAmountDial, tuneSpeedDial, tuneToleranceDial, tuneVibratoDial, tuneReferenceDial })
        if (dial != nullptr)
        {
            dial->label.setVisible(fxPanelVisible() && isTune);
            dial->slider.setVisible(fxPanelVisible() && isTune);
        }
    for (auto* dial : { pitchSemitonesDial, pitchFineDial, pitchFormantDial,
                       pitchExtraDials[0], pitchExtraDials[1], pitchExtraDials[2], pitchExtraDials[3], pitchExtraDials[4], pitchExtraDials[5] })
        if (dial != nullptr)
        {
            dial->label.setVisible(fxPanelVisible() && isPitch);
            dial->slider.setVisible(fxPanelVisible() && isPitch);
        }
    refreshSendPins();
}

void TransformAudioProcessorEditor::updateTunerDisplay()
{
    const auto revision = processor.getTuneRevision();
    if (revision != lastTuneRevision)
    {
        lastTuneRevision = revision;
        staleTuneTicks = 0;
    }
    else if (staleTuneTicks < 10)
        ++staleTuneTicks;
    if (tunerDisplay.isVisible())
    {
        const float hz = staleTuneTicks < 10 ? processor.getTuneFrequency() : 0.0f;
        const int target = processor.getTuneTarget();
        const bool custom = tuneScaleBox.getSelectedId() == transform::tune::customScale + 1;
        for (auto& note : tuneCustomButtons) note.setEnabled(custom);
        const bool useKey = !custom && tuneScaleBox.getSelectedId() != transform::tune::midiScale + 1;
        tuneKeyDial->slider.setEnabled(useKey);
        tuneKeyDial->label.setEnabled(useKey);
        tunerDisplay.setReading(hz,
            modulePower[transform::modules::index(transform::modules::Id::tune)].getToggleState(),
            bypassButton.getToggleState(), target, processor.getTuneReference());
    }
}

int TransformAudioProcessorEditor::currentFxOrder() const noexcept
{
    if(const auto* order=processor.parameters.getRawParameterValue("fxOrder"))
        return transform::modules::validFxOrder(juce::roundToInt(order->load(std::memory_order_relaxed)));
    return 0;
}
juce::Rectangle<int> TransformAudioProcessorEditor::fxStageSlot(int choice,int slot) noexcept
{
    if(slot<0 || slot>=transform::modules::fxStageCount) return {};
    const auto order=transform::modules::decodeFxOrder(choice);
    int start=0;
    for(int i=0;i<slot;++i)
        start+=transform::modules::stageWidth(order[static_cast<std::size_t>(i)]);
    const int width=transform::modules::stageWidth(order[static_cast<std::size_t>(slot)]);
    return fxSelectorSlot(start).getUnion(fxSelectorSlot(start+width-1));
}
void TransformAudioProcessorEditor::layoutFxSelectors()
{
    fxOrderShown=currentFxOrder();
    const auto order=transform::modules::expandFxOrder(transform::modules::decodeFxOrder(fxOrderShown));
    for(std::size_t slot=0;slot<order.size();++slot)
    {
        const auto id=transform::modules::index(order[slot]);
        moduleTabs[id].setBounds(fxSelectorSlot(static_cast<int>(slot)));
        modulePower[id].setBounds(2,3,16,18);
        if(auto* dial=sendDials[id])
        {
            const int x=22+135*static_cast<int>(slot%6);
            const int y=slot<6?103:169;
            dial->label.setBounds(x,y,135,14);
            const int centre=x+67;
            dial->slider.setBounds(centre-24,y+14,48,44);
            sendPinButtons[id].setBounds(centre-35,y+22,14,14);
        }
    }
    // The connectors are noninteractive children of the scaled content;
    // they follow the linked group and are included in its drag snapshot.
    constexpr std::array<transform::modules::Id,3> linked{{
        transform::modules::Id::tune,transform::modules::Id::pitch,transform::modules::Id::harmony}};
    for(std::size_t i=0;i<fxLeadLinks.size();++i)
    {
        const auto left=moduleTabs[transform::modules::index(linked[i])].getBounds();
        const auto right=moduleTabs[transform::modules::index(linked[i+1])].getBounds();
        fxLeadLinks[i].setBounds(left.getRight(),left.getCentreY(),right.getX()-left.getRight(),1);
        fxLeadLinks[i].setVisible(!presetBrowserOpen);
    }
}
void TransformAudioProcessorEditor::FxGroupLink::paint(juce::Graphics& g)
{
    g.fillAll(templateTheme::ink(*this,juce::Colour(0xff59616a)));
}
void TransformAudioProcessorEditor::moveFxOrderDrag(const juce::MouseEvent& event,transform::modules::FxStage stage,bool firstMove)
{
    if(presetBrowserOpen || !isShowing() || currentFxOrder()!=fxOrderShown)
    {
        cancelFxOrderDrag();
        return;
    }
    if(firstMove)
    {
        cancelFxOrderDrag();
        fxDragChoice=fxOrderShown;
        const auto order=transform::modules::decodeFxOrder(fxDragChoice);
        const auto it=std::find(order.begin(),order.end(),stage);
        if(it==order.end()) return;
        fxDragFrom=static_cast<int>(std::distance(order.begin(),it));
        fxDragImage=content.createComponentSnapshot(fxStageSlot(fxDragChoice,fxDragFrom));
    }
    if(fxDragFrom<0 || currentFxOrder()!=fxDragChoice){cancelFxOrderDrag();return;}
    fxDragPoint=event.getEventRelativeTo(&content).getPosition();
    fxDragTo=-1;
    for(int slot=0;slot<transform::modules::fxStageCount;++slot)
        if(fxStageSlot(fxDragChoice,slot).contains(fxDragPoint) && slot!=fxDragFrom)
            fxDragTo=slot;
    repaint();
}
void TransformAudioProcessorEditor::finishFxOrderDrag(const juce::MouseEvent& event)
{
    const int from=fxDragFrom,choice=fxDragChoice;
    const auto point=event.getEventRelativeTo(&content).getPosition();
    int to=-1;
    for(int slot=0;slot<transform::modules::fxStageCount;++slot)
        if(fxStageSlot(choice,slot).contains(point)) to=slot;
    cancelFxOrderDrag();
    if(presetBrowserOpen || from<0 || to<0 || choice!=currentFxOrder()) return;
    const int next=transform::modules::swapFxOrderSlots(choice,from,to);
    if(next==choice) return;
    if(auto* parameter=processor.parameters.getParameter("fxOrder"))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(next)));
        parameter->endChangeGesture();
        layoutFxSelectors();
        juce::StringArray names;
        for(auto id:transform::modules::expandFxOrder(transform::modules::decodeFxOrder(next)))
            names.add(transform::modules::info[transform::modules::index(id)].name);
        information.setText("FX PROCESSING ORDER | "+names.joinIntoString(" > "),juce::dontSendNotification);
        repaint();
    }
}
void TransformAudioProcessorEditor::cancelFxOrderDrag()
{
    if(fxDragFrom<0) return;
    fxDragChoice=fxDragFrom=fxDragTo=-1;
    fxDragImage=juce::Image();
    repaint();
}
void TransformAudioProcessorEditor::paintOverChildren(juce::Graphics& g)
{
    if(fxDragFrom<0 || presetBrowserOpen) return;
    if(fxDragTo>=0)
    {
        const auto target=getLocalArea(&content,fxStageSlot(fxDragChoice,fxDragTo)).toFloat();
        g.setColour(templateTheme::ink(*this,knobIndicatorColour));
        g.drawRoundedRectangle(target.reduced(1.0f),3.0f,2.0f);
    }
    if(fxDragImage.isValid())
    {
        const int width=fxStageSlot(fxDragChoice,fxDragFrom).getWidth();
        const auto ghost=getLocalArea(&content,juce::Rectangle<int>(
            fxDragPoint.x-width/2,fxDragPoint.y+14,width,24));
        g.setOpacity(.84f);
        g.drawImageWithin(fxDragImage,ghost.getX(),ghost.getY(),ghost.getWidth(),ghost.getHeight(),
            juce::RectanglePlacement::stretchToFit);
        g.setOpacity(1.0f);
    }
}
void TransformAudioProcessorEditor::selectModule(int index)
{
    sendsOpen=false;
    sendsButton.setToggleState(false,juce::dontSendNotification);
    randomButton.setEnabled(true);
    selectedModule = juce::jlimit(0, static_cast<int>(transform::modules::count) - 1, index);
    processor.setEditorModule(selectedModule);
    for (size_t i = 0; i < moduleTabs.size(); ++i)
        moduleTabs[i].setToggleState(static_cast<int>(i) == selectedModule,
                                     juce::dontSendNotification);
    updateModuleEditorVisibility();
    updateModuleStatus();
    repaint();
}

void TransformAudioProcessorEditor::updateCreativeVisibility()
{
    const bool morph=fxPanelVisible() && selectedModule==static_cast<int>(transform::modules::Id::morph);
    const bool vocoder=fxPanelVisible() && selectedModule==static_cast<int>(transform::modules::Id::vocoder);
    const bool spectral=morph && morphModeButtons[transform::creative::spectralMode].getToggleState();
    const bool wave=morph && morphModeButtons[transform::wavetable::mode].getToggleState();
    const bool talk=vocoder && vocoderCarrierButtons[transform::creative::talkMode].getToggleState();
    const auto show=[](Dial* d,bool visible)
    {
        if(d){d->slider.setVisible(visible);d->label.setVisible(visible);}
    };
    for(auto* dial:morphDials) show(dial,morph && !spectral && !wave);
    for(auto* dial:vocoderDials) show(dial,vocoder && !talk);
    show(vocoderBandsDial,vocoder && !talk);
    spectralDisplay.setVisible(spectral);
    waveDisplay.setVisible(wave);
    waveSelectorLabel.setVisible(wave); waveSelector.setVisible(wave); waveImportButton.setVisible(wave);
    const bool advancedPage=processor.getWaveAdvancedPage();
    wavePageRail.setVisible(wave);
    wavePageRail.setPage(advancedPage);
    for(std::size_t i=0;i<wavePageButtons.size();++i)
    {
        wavePageButtons[i].setVisible(wave);
        wavePageButtons[i].setToggleState(advancedPage==(i!=0),juce::dontSendNotification);
    }
    waveSyncButton.setVisible(wave && !advancedPage); waveSyncLabel.setVisible(wave && !advancedPage);
    waveCarrierLabel.setVisible(wave && advancedPage);
    for(auto& button:waveCarrierButtons)button.setVisible(wave && advancedPage);
    for(std::size_t i=0;i<waveDials.size();++i)
    {
        const bool advancedDial=i>=transform::wavetable::focus;
        show(waveDials[i],wave && (advancedDial==advancedPage)
            && (i!=transform::wavetable::vibRate || !waveSyncButton.getToggleState())
            && (i!=transform::wavetable::division || waveSyncButton.getToggleState()));
    }
    // In each mode, swap the independent free-rate and synced-division controls.
    for(std::size_t i=0;i<spectralDials.size();++i)
        show(spectralDials[i],spectral && (i!=7 || !spectralSyncButton.getToggleState()) && (i!=15 || spectralSyncButton.getToggleState()));
    for(std::size_t i=0;i<talkDials.size();++i)
        show(talkDials[i],talk && (i!=9 || !talkSyncButton.getToggleState()) && (i!=13 || talkSyncButton.getToggleState()));
    spectralSyncButton.setVisible(spectral); spectralSyncLabel.setVisible(spectral);
    // The panel divisions differ only when the graph is visible.
    if(spectralPanelShown!=(spectral||wave)){spectralPanelShown=spectral||wave;repaint();}
    talkSyncButton.setVisible(talk); talkSyncLabel.setVisible(talk);
}
void TransformAudioProcessorEditor::updateModuleStatus()
{
    updateSendAppearance();
    updateCreativeVisibility();
    speakTriggerButton.setEnabled(modulePower[transform::modules::index(transform::modules::Id::speak)].getToggleState()
        &&processor.parameters.getRawParameterValue("bypass")->load()<.5f);
    if (selectedModule == static_cast<int>(transform::modules::Id::tune))
        updateTunerDisplay();
    if (selectedModule == static_cast<int>(transform::modules::Id::grain)
        || selectedModule == static_cast<int>(transform::modules::Id::buffer))
        updateGrainVisibility();
    if (selectedModule == static_cast<int>(transform::modules::Id::freq))
    {
        const bool visible = fxPanelVisible();
        const bool relative = freqRelativeButton.getToggleState();
        freqRelativeDial->label.setVisible(visible && relative);
        freqRelativeDial->slider.setVisible(visible && relative);
        freqDials[0]->label.setVisible(visible && !relative);
        freqDials[0]->slider.setVisible(visible && !relative);
        const bool sync = freqSyncButton.getToggleState();
        freqDials[3]->label.setVisible(visible && !sync);
        freqDials[3]->slider.setVisible(visible && !sync);
        freqDivisionDial->label.setVisible(visible && sync);
        freqDivisionDial->slider.setVisible(visible && sync);
    }
    if (selectedModule == static_cast<int>(transform::modules::Id::freeze))
    {
        const bool micro = freezeAlgorithmButtons[1].getToggleState();
        const bool shaker = freezeAlgorithmButtons[2].getToggleState();
        auto& density = freezeDials[3]->slider;
        if (static_cast<bool>(density.getProperties().getWithDefault("shakerDensity", false)) != shaker)
        {
            density.getProperties().set("shakerDensity", shaker);
            density.updateText();
        }
        const bool microMidi = micro && freezeModeButtons[2].getToggleState();
        const bool mono = !freezeVoiceModeButtons[0].getToggleState();
        const bool showVoices = fxPanelVisible() && microMidi;
        freezeVoiceModeLabel.setVisible(showVoices);
        freezeVoiceModeLabel.setEnabled(microMidi);
        for (auto& button : freezeVoiceModeButtons)
        {
            button.setVisible(showVoices);
            button.setEnabled(microMidi);
        }
        for (std::size_t i = 0; i < freezeDials.size(); ++i)
        {
            const bool use = i == 11 ? microMidi && mono : (i == 8 ? micro : (i >= 9 ? micro || shaker :
                (i == 1 || i == 3 ? !micro : (i == 2 || i == 6 ? !shaker : true))));
            freezeDials[i]->label.setEnabled(use);
            freezeDials[i]->slider.setEnabled(use);
        }
        freezeModeLabel.setEnabled(!shaker); freezeDirectionLabel.setEnabled(!shaker);
        for (auto& button : freezeModeButtons) button.setEnabled(!shaker);
        for (auto& button : freezeDirectionButtons) button.setEnabled(!shaker);
    }
    if (selectedModule == static_cast<int>(transform::modules::Id::vocoder))
    {
        const bool synthCarrier = vocoderCarrierButtons[0].getToggleState() || vocoderCarrierButtons[1].getToggleState();
        for (int i : {6, 15})
        {
            vocoderDials[static_cast<std::size_t>(i)]->label.setEnabled(synthCarrier);
            vocoderDials[static_cast<std::size_t>(i)]->slider.setEnabled(synthCarrier);
        }
    }
    if (selectedModule == static_cast<int>(transform::modules::Id::harmony))
        for (auto& voice : harmonyDials)
        {
            const bool useInterval = !harmonyModeButtons[2].getToggleState();
            voice[0]->label.setEnabled(useInterval);
            voice[0]->slider.setEnabled(useInterval);
        }
    if (selectedModule == static_cast<int>(transform::modules::Id::pitch))
    {
        const bool chords = pitchAlgorithmButtons[transform::pitch::chordsMode].getToggleState();
        const bool beats = pitchAlgorithmButtons[transform::pitch::beatsMode].getToggleState();
        pitchExtraDials[0]->label.setEnabled(chords);
        pitchExtraDials[0]->slider.setEnabled(chords);
        pitchExtraDials[3]->label.setEnabled(chords || beats);
        pitchExtraDials[3]->slider.setEnabled(chords || beats);
        pitchFormantDial->label.setEnabled(chords);
        pitchFormantDial->slider.setEnabled(chords);
    }
}

void TransformAudioProcessorEditor::setSendsOpen(bool shouldOpen)
{
    if(shouldOpen && presetBrowserOpen) setPresetBrowserOpen(false);
    sendsOpen=shouldOpen;
    sendsButton.setToggleState(shouldOpen,juce::dontSendNotification);
    for(std::size_t i=0;i<moduleTabs.size();++i)
        moduleTabs[i].setToggleState(!shouldOpen && static_cast<int>(i)==selectedModule,juce::dontSendNotification);
    randomButton.setEnabled(!shouldOpen);
    updatePresetBrowserVisibility();
    if(shouldOpen)
        information.setText("FX SENDS | Set output levels; activate the corresponding host outputs. Main MIX and OUT are independent.",
                            juce::dontSendNotification);
}

void TransformAudioProcessorEditor::setPresetBrowserOpen(bool shouldOpen)
{
    if(shouldOpen && sendsOpen)
    {
        sendsOpen=false;
        sendsButton.setToggleState(false,juce::dontSendNotification);
        randomButton.setEnabled(true);
        for(std::size_t i=0;i<moduleTabs.size();++i)
            moduleTabs[i].setToggleState(static_cast<int>(i)==selectedModule,juce::dontSendNotification);
    }
    presetBrowserOpen = shouldOpen;
    presetBrowserButton.setToggleState(shouldOpen,
                                       juce::dontSendNotification);
    if (shouldOpen)
    {
        const auto root = TransformAudioProcessor::getPresetsDirectory();
        root.createDirectory();
        if (! selectedPresetFolder.isDirectory()
            || (selectedPresetFolder != root
                && ! selectedPresetFolder.isAChildOf(root)))
            selectedPresetFolder = root;
        rebuildPresetFolderTree();
        information.setText(
            "PRESET BROWSER | Choose a folder, then click a preset to load it.\nSAVE overwrites the current preset; SAVE AS creates a new preset or copy.",
            juce::dontSendNotification);
    }
    updatePresetBrowserVisibility();
}

void TransformAudioProcessorEditor::updatePresetBrowserVisibility()
{
    if(presetBrowserOpen) cancelFxOrderDrag();
    for (const auto& dial : dials)
    {
        if(std::find(pinnedSendDials.begin(),pinnedSendDials.end(),dial.get())!=pinnedSendDials.end())
            continue; // Toolbar pins are independent of page/browser visibility.
        const bool visible = dial.get() == themeDial
            ? ! presetBrowserOpen
            : (dial.get() == browserMixDial
                ? presetBrowserOpen : ! presetBrowserOpen);
        dial->slider.setVisible(visible);
        dial->label.setVisible(visible);
    }

    for (size_t i = 0; i < moduleTabs.size(); ++i)
    {
        moduleTabs[i].setVisible(! presetBrowserOpen);
        modulePower[i].setVisible(! presetBrowserOpen);
    }
    for(auto& link:fxLeadLinks)link.setVisible(!presetBrowserOpen);
    updateModuleEditorVisibility();
    information.setVisible(! presetBrowserOpen);
    if (presetBrowserOpen) setMidiLearnOpen(false);
    midiLearnButton.setVisible(!presetBrowserOpen);
    randomButton.setVisible(! presetBrowserOpen);
    mixLockButton.setVisible(! presetBrowserOpen);
    presetFolderLabel.setVisible(presetBrowserOpen);
    presetListLabel.setVisible(presetBrowserOpen);
    presetFolderTree.setVisible(presetBrowserOpen);
    presetList.setVisible(presetBrowserOpen);
    presetSaveButton.setVisible(presetBrowserOpen);
    presetSaveAsButton.setVisible(presetBrowserOpen);
    presetOpenFolderButton.setVisible(presetBrowserOpen);
    resized();
    repaint();
}

void TransformAudioProcessorEditor::updateZoomLimits()
{
    const auto height = activeDesignHeight();
    if (auto* editorConstrainer = getConstrainer())
        editorConstrainer->setFixedAspectRatio(
            static_cast<double>(designWidth) / static_cast<double>(height));
    setResizeLimits(juce::roundToInt(designWidth * 0.75f),
                    juce::roundToInt(height * 0.75f),
                    designWidth * 3, height * 3);
}

void TransformAudioProcessorEditor::setZoomPercent(int percent)
{
    processor.setEditorZoomPercent(percent);
    const auto scale = processor.getEditorZoomPercent() * 0.01f;
    setSize(juce::roundToInt(designWidth * scale),
            juce::roundToInt(activeDesignHeight() * scale));
}

void TransformAudioProcessorEditor::showZoomMenu()
{
    if (zoomMenuOpen)
    {
        // Keep the open flag until the native popup completion callback runs.
        juce::PopupMenu::dismissAllActiveMenus();
        return;
    }
    zoomMenuOpen = true;
    juce::PopupMenu menu;
    menu.setLookAndFeel(&zoomLookAndFeel);
    const int current = juce::jlimit(75, 300, juce::roundToInt(100.0f * getWidth() / designWidth));
    menu.addSectionHeader("GUI Zoom: " + juce::String(current) + "%");
    for (int percent = 75; percent <= 300; percent += 25)
        menu.addItem(percent, juce::String(percent) + "%", true,
                     percent == current);

    menu.addSeparator();
    menu.addItem(1001, "Set as Default");
    const juce::Component::SafePointer<TransformAudioProcessorEditor> safeThis(this);
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetComponent(&logoHitArea)
            .withTargetScreenArea(logoHitArea.getScreenBounds())
            .withPreferredPopupDirection(
                juce::PopupMenu::Options::PopupDirection::downwards)
            .withMinimumWidth(75)
            .withMaximumNumColumns(1)
            .withStandardItemHeight(19),
        [safeThis](int result)
        {
            if (safeThis == nullptr || safeThis->closingEditor)
                return;
            safeThis->zoomMenuOpen = false;
            if (result >= 75 && result <= 300)
                safeThis->setZoomPercent(result);
            else if (result == 1001)
                safeThis->saveInterfaceSettings(true);
        });
}

void TransformAudioProcessorEditor::storeLowerPanelState()
{
    const auto state = (selectedSequencerBank << 2) | (envelopeViewSelected ? 2 : 0)
        | (sequencerOpen ? 1 : 0);
    if (processor.getEditorLowerPanelState() != state)
    {
        processor.setEditorLowerPanelState(state);
        processor.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    }
}

void TransformAudioProcessorEditor::restoreLowerPanelView()
{
    const auto state = processor.getEditorLowerPanelState();
    if (state < 0) return;
    const int bank = state >> 2;
    const bool env = (state & 2) != 0;
    if (env == envelopeViewSelected && bank == selectedSequencerBank
        && sequencerOpen == ((state & 1) != 0)) return;
    if (sequencerPanel != nullptr) sequencerPanel->setVisible(false);
    envelopeViewSelected = env;
    selectedSequencerBank = bank;
    for (auto& panel : sequencerPanels) if (panel) panel->setEnvView(env);
    sequencerPanel = sequencerPanels[static_cast<size_t>(bank)].get();
    setSequencerOpen((state & 1) != 0);
    if (sequencerPanel != nullptr) sequencerPanel->setVisible(sequencerOpen);
    updateSequencerTargetHighlights();
}

void TransformAudioProcessorEditor::setSequencerOpen(bool shouldOpen)
{
    if (sequencerOpen == shouldOpen)
        return;

    const float scale = juce::jlimit(
        0.75f, 3.0f,
        static_cast<float>(getWidth()) / static_cast<float>(designWidth));
    sequencerOpen = shouldOpen;
    storeLowerPanelState();
    sequencerButton.setToggleState(shouldOpen, juce::dontSendNotification);
    if (sequencerPanel != nullptr)
        sequencerPanel->setVisible(shouldOpen);
    updateZoomLimits();
    setSize(juce::roundToInt(static_cast<float>(designWidth) * scale),
            juce::roundToInt(static_cast<float>(activeDesignHeight()) * scale));
    saveInterfaceSettings();
    resized();
    repaint();
}

void TransformAudioProcessorEditor::updateSequencerTargetHighlights()
{
    if (sequencerPanel == nullptr)
        return;

    for (const auto& dial : dials)
    {
        const auto parameterId = dial->label.parameterIdProvider != nullptr
            ? dial->label.parameterIdProvider() : juce::String();
        const auto choice=transform::sequencer::targetChoiceForParameter(parameterId);
        const int bank = processor.assignedSequencerBank(choice);
        const bool env=processor.isEnvelopeTargetAssigned(choice);
        dial->label.setTargetAppearance(bank >= 0 || env, bank>=0?processor.sequencerColour(bank):processor.envelopeColour());
    }
    const bool animate=sequencerPanel->getAnimate();
    const auto updateBufferButton=[this,animate](BufferTargetButton& button)
    {
        const auto id=button.sequencerDragId;
        const int bank=processor.assignedSequencerBank(transform::sequencer::targetChoiceForParameter(id));
        const bool env=processor.isEnvelopeTargetAssigned(transform::sequencer::targetChoiceForParameter(id));
        auto animated=animate&&(bank>=0||env)&&button.isEnabled()
            ? processor.getSequencerAnimatedNormalised(id):std::nullopt;
        if(&button==&speakTriggerButton&&processor.speakPlaying()&&button.isEnabled())
            animated=1.f;
        button.setSequencerAppearance(bank>=0?bank:env?transform::sequencer::envBank:-1,bank>=0?processor.sequencerColour(bank):processor.envelopeColour(),animated);
    };
    updateBufferButton(grainCaptureButton);
    updateBufferButton(speakTriggerButton);
    updateBufferButton(grainBufferSwitches[0]);
    const auto updatePower=[this,animate](auto& power, const juce::String& id, bool invert)
    {
        const int choice=transform::sequencer::targetChoiceForParameter(id);
        const int bank=processor.assignedSequencerBank(choice);
        const bool env=processor.isEnvelopeTargetAssigned(choice);
        const auto value=animate?processor.getSequencerAnimatedNormalised(id):std::nullopt;
        const int state=value.has_value()?(((*value>=.5f)!=invert)?1:0):-1;
        auto& props=power.getProperties();
        const auto accent=bank>=0?processor.sequencerColour(bank).toString():env?processor.envelopeColour().toString():juce::String();
        if(static_cast<int>(props.getWithDefault("bufferSeqActive",-1))!=state ||
            props.getWithDefault("powerTargetAccent",juce::String()).toString()!=accent)
        {
            props.set("bufferSeqActive",state);
            props.set("powerTargetAccent",accent);
            power.repaint();
        }
    };
    updatePower(bypassButton,"bypass",true);
    for(size_t i=0;i<modulePower.size();++i) updatePower(modulePower[i],transform::modules::info[i].parameterId,false);
    const int waveBank=processor.assignedSequencerBank(transform::sequencer::wavetableFirstTargetChoice);
    const bool waveEnv=processor.isEnvelopeTargetAssigned(transform::sequencer::wavetableFirstTargetChoice);
    waveSelectorLabel.setTargetAppearance(waveBank>=0||waveEnv,waveBank>=0?processor.sequencerColour(waveBank):processor.envelopeColour());
    sequencerPanel->updateTargetHighlights();
}

void TransformAudioProcessorEditor::updateAnimatedParameterDisplays()
{
    const bool animate = sequencerPanel != nullptr
                      && sequencerPanel->getAnimate();
    for (const auto& dial : dials)
    {
        if (!dial->slider.isVisible()) continue;
        const auto parameterId = dial->label.parameterIdProvider != nullptr
            ? dial->label.parameterIdProvider() : juce::String();
        const bool effectBypassed=static_cast<bool>(dial->slider.getProperties().getWithDefault("effectBypassed",false));
        const auto value = animate && !effectBypassed && parameterId.isNotEmpty()
            ? processor.getSequencerAnimatedNormalised(parameterId)
            : std::nullopt;
        auto& sliderProperties = dial->slider.getProperties();
        if (value.has_value())
        {
            const float displayPosition=dial->slider.animationPosition(processor.parameters.getParameter(parameterId),*value);
            const bool changed = ! sliderProperties.contains("animatedNormalised")
                || std::abs(static_cast<float>(
                       sliderProperties["animatedNormalised"]) - displayPosition)
                       > 0.000001f;
            if (changed)
            {
                sliderProperties.set("animatedNormalised", displayPosition);
                dial->slider.repaint();
            }
        }
        else if (sliderProperties.contains("animatedNormalised"))
        {
            sliderProperties.remove("animatedNormalised");
            dial->slider.repaint();
        }
    }
}

void TransformAudioProcessorEditor::loadFavouritePresets()
{
    favouritePresetPaths.clear();
    const auto file = TransformAudioProcessor::getSettingsDirectory()
        .getChildFile("Favourites.ini");
    if (! file.existsAsFile())
        return;

    juce::StringArray lines;
    lines.addLines(file.loadFileAsString());
    bool inFavourites = false;
    for (auto line : lines)
    {
        line = line.trim();
        if (line.startsWithChar('['))
        {
            inFavourites = line.equalsIgnoreCase("[Favourites]");
            continue;
        }
        if (! inFavourites || ! line.startsWithIgnoreCase("Preset="))
            continue;

        auto relativePath = line.substring(7).trim()
            .replaceCharacter('\\', '/');
        if (relativePath.isNotEmpty()
            && ! favouritePresetPaths.contains(relativePath, true))
            favouritePresetPaths.add(relativePath);
    }
}

void TransformAudioProcessorEditor::saveFavouritePresets() const
{
    const auto settingsDirectory =
        TransformAudioProcessor::getSettingsDirectory();
    settingsDirectory.createDirectory();
    juce::String contents("[Favourites]\r\n");
    for (const auto& relativePath : favouritePresetPaths)
        contents += "Preset=" + relativePath + "\r\n";
    settingsDirectory.getChildFile("Favourites.ini")
        .replaceWithText(contents, false, false, "\r\n");
}

bool TransformAudioProcessorEditor::isPresetFavourite(
    const juce::File& file) const
{
    const auto root = TransformAudioProcessor::getPresetsDirectory();
    if (! file.existsAsFile()
        || (file.getParentDirectory() != root
            && ! file.isAChildOf(root)))
        return false;

    const auto relativePath = file.getRelativePathFrom(root)
        .replaceCharacter('\\', '/');
    return favouritePresetPaths.contains(relativePath, true);
}

juce::Array<juce::File>
TransformAudioProcessorEditor::favouritePresetFiles() const
{
    const auto root = TransformAudioProcessor::getPresetsDirectory();
    juce::Array<juce::File> files;
    for (const auto& relativePath : favouritePresetPaths)
    {
        const auto file = root.getChildFile(relativePath);
        if (file.existsAsFile() && file.hasFileExtension(presetFileExtension)
            && (file.getParentDirectory() == root || file.isAChildOf(root)))
            files.addIfNotAlreadyThere(file);
    }
    std::sort(files.begin(), files.end(),
              [](const juce::File& first, const juce::File& second)
              {
                  const int nameOrder = first.getFileNameWithoutExtension()
                      .compareNatural(second.getFileNameWithoutExtension(),
                                      true);
                  return nameOrder != 0
                      ? nameOrder < 0
                      : first.getFullPathName().compareNatural(
                            second.getFullPathName(), true) < 0;
              });
    return files;
}

juce::Array<juce::File>
TransformAudioProcessorEditor::navigationPresetFiles() const
{
    if (favouritesViewSelected)
        return favouritePresetFiles();

    const auto root = TransformAudioProcessor::getPresetsDirectory();
    auto folder = currentPresetFile.existsAsFile()
        ? currentPresetFile.getParentDirectory()
        : selectedPresetFolder;
    if (! folder.isDirectory()
        || (folder != root && ! folder.isAChildOf(root)))
        folder = root;
    return presetFilesInFolder(folder);
}

void TransformAudioProcessorEditor::togglePresetFavourite(
    const juce::File& file)
{
    const auto root = TransformAudioProcessor::getPresetsDirectory();
    if (! file.existsAsFile()
        || (file.getParentDirectory() != root && ! file.isAChildOf(root)))
        return;

    const auto relativePath = file.getRelativePathFrom(root)
        .replaceCharacter('\\', '/');
    const int existing = favouritePresetPaths.indexOf(relativePath, true);
    if (existing >= 0)
        favouritePresetPaths.remove(existing);
    else
        favouritePresetPaths.add(relativePath);
    saveFavouritePresets();
    refreshPresetList();
}

void TransformAudioProcessorEditor::copyPreset(const juce::File& file)
{
    if (! file.existsAsFile() || ! file.hasFileExtension(presetFileExtension))
        return;
    copiedPresetFile = file;
    information.setText(
        "PRESET COPIED: " + file.getFileNameWithoutExtension()
            + "\nRight-click a real preset folder or preset list and choose Paste preset here.",
        juce::dontSendNotification);
}

void TransformAudioProcessorEditor::pastePresetIntoFolder(
    const juce::File& folder)
{
    const auto root = TransformAudioProcessor::getPresetsDirectory();
    if (! copiedPresetFile.existsAsFile() || ! folder.isDirectory()
        || (folder != root && ! folder.isAChildOf(root)))
        return;

    const auto baseName = copiedPresetFile.getFileNameWithoutExtension();
    auto destination = folder.getChildFile(
        baseName + presetFileExtension);
    if (destination.exists())
    {
        destination = folder.getChildFile(
            baseName + " Copy" + presetFileExtension);
        int copyNumber = 2;
        while (destination.exists())
            destination = folder.getChildFile(
                baseName + " Copy " + juce::String(copyNumber++)
                    + presetFileExtension);
    }

    if (! copiedPresetFile.copyFileTo(destination))
    {
        information.setText(
            "PRESET PASTE FAILED | The preset file could not be copied.",
            juce::dontSendNotification);
        return;
    }

    selectedPresetFolder = folder;
    favouritesViewSelected = false;
    rebuildPresetFolderTree();
    information.setText(
        "PRESET PASTED: " + destination.getFileNameWithoutExtension()
            + "\nThe copy is independent of the original and can be edited or saved normally.",
        juce::dontSendNotification);
}

void TransformAudioProcessorEditor::showPresetContextMenu(
    const juce::File& file, juce::Point<int> position)
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);
    if (file.existsAsFile())
        menu.addItem(1, "Copy");
    menu.addItem(2, "Paste",
                 copiedPresetFile.existsAsFile()
                    && ! favouritesViewSelected
                    && selectedPresetFolder.isDirectory());
    if (file.existsAsFile() && file.hasFileExtension(presetFileExtension))
    {
        menu.addSeparator();
        menu.addItem(3, "Delete");
    }
    const auto safeThis = juce::Component::SafePointer<
        TransformAudioProcessorEditor>(this);
    const auto destinationFolder = selectedPresetFolder;
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetScreenArea({ position.x, position.y, 1, 1 })
            .withMinimumWidth(150),
        [safeThis, file, destinationFolder](int result)
        {
            if (auto* editor = safeThis.getComponent())
            {
                if (result == 1)
                    editor->copyPreset(file);
                else if (result == 2)
                    editor->pastePresetIntoFolder(destinationFolder);
                else if (result == 3)
                    editor->confirmDeletePreset(file);
            }
        });
}

void TransformAudioProcessorEditor::confirmDeletePreset(const juce::File& file)
{
    const auto root = TransformAudioProcessor::getPresetsDirectory();
    if (closingEditor || presetDeleteWindow != nullptr
        || presetOverwriteWindow != nullptr
        || ! file.existsAsFile() || ! file.hasFileExtension(presetFileExtension)
        || ! file.isAChildOf(root))
        return;

    presetDeleteWindow = std::make_unique<juce::AlertWindow>(
        "Delete Preset?",
        "Are you sure you want to delete the preset '" + file.getFileNameWithoutExtension()
            + "'?\n\nThe preset will be moved to the system Recycle Bin or Trash.",
        juce::AlertWindow::WarningIcon, this);
    presetDeleteWindow->setLookAndFeel(&lookAndFeel);
    presetDeleteWindow->addButton("Cancel", 0,
        juce::KeyPress(juce::KeyPress::escapeKey, 0, 0));
    presetDeleteWindow->addButton("Delete", 1);

    const auto safeThis = juce::Component::SafePointer<
        TransformAudioProcessorEditor>(this);
    presetDeleteWindow->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safeThis, file](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->closingEditor
                    || editor->presetDeleteWindow == nullptr)
                    return;

                editor->presetDeleteWindow->setLookAndFeel(nullptr);
                editor->presetDeleteWindow.reset();
                if (result != 1)
                    return;

                const auto rootDirectory = TransformAudioProcessor::getPresetsDirectory();
                if (! file.existsAsFile() || ! file.hasFileExtension(presetFileExtension)
                    || ! file.isAChildOf(rootDirectory) || ! file.moveToTrash())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Preset Deletion Failed",
                        "The preset could not be moved to the system Recycle Bin or Trash.",
                        "OK", editor);
                    return;
                }

                const auto relativePath = file.getRelativePathFrom(rootDirectory)
                    .replaceCharacter('\\', '/');
                const int favouriteIndex = editor->favouritePresetPaths.indexOf(relativePath, true);
                if (favouriteIndex >= 0)
                {
                    editor->favouritePresetPaths.remove(favouriteIndex);
                    editor->saveFavouritePresets();
                }
                if (editor->copiedPresetFile == file)
                    editor->copiedPresetFile = juce::File();
                if (editor->processor.getCurrentPresetFile() == file)
                    editor->processor.parameters.state.removeProperty("currentPresetPath", nullptr);
                if (editor->currentPresetFile == file)
                    editor->currentPresetFile = juce::File();

                editor->refreshPresetList();
                editor->information.setText(
                    "PRESET DELETED: " + file.getFileNameWithoutExtension()
                        + "\nThe preset has been moved to the system Recycle Bin or Trash.",
                    juce::dontSendNotification);
            }),
        false);
}

void TransformAudioProcessorEditor::showCreatePresetFolderDialog(
    const juce::File& parentFolder)
{
    const auto root = TransformAudioProcessor::getPresetsDirectory();
    if (! parentFolder.isDirectory()
        || (parentFolder != root && ! parentFolder.isAChildOf(root)))
        return;

    presetFolderNameWindow = std::make_unique<juce::AlertWindow>(
        "New Preset Folder",
        "Enter a name for the new folder inside "
            + (parentFolder == root ? juce::String("Presets")
                                    : parentFolder.getFileName()) + ".",
        juce::AlertWindow::NoIcon);
    presetFolderNameWindow->setLookAndFeel(&lookAndFeel);
    presetFolderNameWindow->addTextEditor(
        "folderName", {}, "Folder name:");
    presetFolderNameWindow->addButton(
        "Create", 1,
        juce::KeyPress(juce::KeyPress::returnKey, 0, 0));
    presetFolderNameWindow->addButton(
        "Cancel", 0,
        juce::KeyPress(juce::KeyPress::escapeKey, 0, 0));

    const auto safeThis = juce::Component::SafePointer<
        TransformAudioProcessorEditor>(this);
    presetFolderNameWindow->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safeThis, parentFolder](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->presetFolderNameWindow == nullptr)
                    return;

                const auto name = editor->presetFolderNameWindow
                    ->getTextEditorContents("folderName").trim();
                editor->presetFolderNameWindow->setLookAndFeel(nullptr);
                editor->presetFolderNameWindow.reset();
                if (result != 1)
                    return;

                if (name.isEmpty() || name == "." || name == ".."
                    || name.containsAnyOf("\\/:*?\"<>|")
                    || name.endsWithChar('.') || name.endsWithChar(' '))
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Invalid Folder Name",
                        "Please use a normal folder name without \\ / : * ? \" < > | or a trailing dot.",
                        "OK", editor);
                    return;
                }

                const auto folder = parentFolder.getChildFile(name);
                if (folder.exists())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Folder Already Exists",
                        "A file or folder with that name already exists.",
                        "OK", editor);
                    return;
                }

                const auto createResult = folder.createDirectory();
                if (createResult.failed())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Folder Creation Failed",
                        createResult.getErrorMessage(), "OK", editor);
                    return;
                }

                editor->selectedPresetFolder = folder;
                editor->favouritesViewSelected = false;
                editor->rebuildPresetFolderTree();
            }),
        false);
}

void TransformAudioProcessorEditor::confirmDeletePresetFolder(
    const juce::File& folder)
{
    const auto root = TransformAudioProcessor::getPresetsDirectory();
    if (! folder.isDirectory() || folder == root
        || ! folder.isAChildOf(root))
        return;

    const bool hasContents = folder.getNumberOfChildFiles(
        juce::File::findFilesAndDirectories) > 0;
    const auto message = hasContents
        ? "Delete the folder '" + folder.getFileName()
            + "' and everything inside it?\n\nThis moves the folder, presets and subfolders to the system Recycle Bin or Trash."
        : "Delete the empty folder '" + folder.getFileName()
            + "'?\n\nThis moves it to the system Recycle Bin or Trash.";
    const auto safeThis = juce::Component::SafePointer<
        TransformAudioProcessorEditor>(this);
    juce::AlertWindow::showOkCancelBox(
        juce::AlertWindow::WarningIcon,
        "Delete Preset Folder", message,
        "Delete", "Cancel", this,
        juce::ModalCallbackFunction::create(
            [safeThis, folder](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || result != 1)
                    return;

                const bool containedCurrentPreset =
                    editor->currentPresetFile.existsAsFile()
                    && editor->currentPresetFile.isAChildOf(folder);
                const bool containedCopiedPreset =
                    editor->copiedPresetFile.existsAsFile()
                    && editor->copiedPresetFile.isAChildOf(folder);
                if (! folder.moveToTrash())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Folder Deletion Failed",
                        "The preset folder could not be moved to the system Recycle Bin or Trash.",
                        "OK", editor);
                    return;
                }

                const auto rootDirectory =
                    TransformAudioProcessor::getPresetsDirectory();
                bool favouritesChanged = false;
                for (int index = editor->favouritePresetPaths.size();
                     --index >= 0;)
                {
                    const auto favouriteFile = rootDirectory.getChildFile(
                        editor->favouritePresetPaths[index]);
                    if (favouriteFile.isAChildOf(folder))
                    {
                        editor->favouritePresetPaths.remove(index);
                        favouritesChanged = true;
                    }
                }
                if (favouritesChanged)
                    editor->saveFavouritePresets();
                if (containedCopiedPreset)
                    editor->copiedPresetFile = juce::File();
                if (containedCurrentPreset)
                {
                    editor->currentPresetFile = juce::File();
                    editor->processor.parameters.state.removeProperty(
                        "currentPresetPath", nullptr);
                }

                editor->selectedPresetFolder = rootDirectory;
                editor->favouritesViewSelected = false;
                editor->rebuildPresetFolderTree();
                editor->updatePresetNavigationDisplay();
            }));
}

void TransformAudioProcessorEditor::showPresetFolderContextMenu(
    const juce::File& folder, bool favourites, juce::Point<int> position)
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);
    menu.addItem(1, "New folder...");
    menu.addItem(2, "Delete folder...",
                 ! favourites
                    && folder != TransformAudioProcessor::getPresetsDirectory()
                    && folder.isDirectory());
    menu.addSeparator();
    menu.addItem(3, "Paste preset here",
                 ! favourites && copiedPresetFile.existsAsFile()
                    && folder.isDirectory());
    lookAndFeel.setPopupBorderColour(filterAccent(1));
    const auto safeThis = juce::Component::SafePointer<
        TransformAudioProcessorEditor>(this);
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetScreenArea({ position.x, position.y, 1, 1 })
            .withMinimumWidth(150),
        [safeThis, folder, favourites](int result)
        {
            if (auto* editor = safeThis.getComponent())
            {
                if (result == 1)
                    editor->showCreatePresetFolderDialog(
                        favourites
                            ? TransformAudioProcessor::getPresetsDirectory()
                            : folder);
                else if (result == 2)
                    editor->confirmDeletePresetFolder(folder);
                else if (result == 3)
                    editor->pastePresetIntoFolder(folder);
            }
        });
}

void TransformAudioProcessorEditor::rebuildPresetFolderTree()
{
    const auto root = TransformAudioProcessor::getPresetsDirectory();
    root.createDirectory();
    presetFolderTree.setRootItem(nullptr);
    presetFolderRoot.reset();
    presetFolderRoot = std::make_unique<FolderTreeItem>(
        root,
        [this](const juce::File& folder, bool favourites)
        {
            if (favourites)
                selectFavouritePresets();
            else
                selectPresetFolder(folder);
        },
        [this](const juce::File& folder, bool favourites,
               juce::Point<int> position)
        {
            showPresetFolderContextMenu(folder, favourites, position);
        });
    presetFolderTree.setRootItem(presetFolderRoot.get());
    presetFolderRoot->setOpen(true);

    auto target = selectedPresetFolder;
    if (! target.isDirectory()
        || (target != root && ! target.isAChildOf(root)))
        target = root;

    if (auto* item = presetFolderRoot->findItemForDirectory(
            target, favouritesViewSelected))
    {
        for (auto* parent = item->getParentItem(); parent != nullptr;
             parent = parent->getParentItem())
            parent->setOpen(true);
        item->setSelected(true, true, juce::sendNotification);
        presetFolderTree.scrollToKeepItemVisible(item);
    }
    else
    {
        selectedPresetFolder = root;
        presetFolderRoot->setSelected(true, true, juce::sendNotification);
    }
}

void TransformAudioProcessorEditor::selectPresetFolder(
    const juce::File& folder)
{
    const auto root = TransformAudioProcessor::getPresetsDirectory();
    if (! folder.isDirectory()
        || (folder != root && ! folder.isAChildOf(root)))
        return;

    favouritesViewSelected = false;
    selectedPresetFolder = folder;
    refreshPresetList();
}

void TransformAudioProcessorEditor::selectFavouritePresets()
{
    favouritesViewSelected = true;
    refreshPresetList();
}

void TransformAudioProcessorEditor::refreshPresetList()
{
    visiblePresetFiles = favouritesViewSelected
        ? favouritePresetFiles()
        : presetFilesInFolder(selectedPresetFolder);

    presetList.updateContent();
    presetList.deselectAllRows();
    if ((favouritesViewSelected && isPresetFavourite(currentPresetFile))
        || (! favouritesViewSelected
            && currentPresetFile.getParentDirectory() == selectedPresetFolder))
        for (int index = 0; index < visiblePresetFiles.size(); ++index)
            if (visiblePresetFiles[index] == currentPresetFile)
            {
                selectedPresetBrowserColumn = index % 2;
                presetList.selectRow(index / 2);
                break;
            }
    presetList.repaint();
    updatePresetNavigationDisplay();
}

void TransformAudioProcessorEditor::updatePresetNavigationDisplay()
{
    const auto files = navigationPresetFiles();
    const bool hasPresets = ! files.isEmpty();
    previousPresetButton.setEnabled(hasPresets);
    nextPresetButton.setEnabled(hasPresets);

    if (currentPresetFile != juce::File())
    {
        currentPresetLabel.setText(
            currentPresetFile.getFileNameWithoutExtension(),
            juce::dontSendNotification);
        currentPresetLabel.setTooltip(currentPresetFile.getFullPathName());
    }
    else
    {
        currentPresetLabel.setText("NO PRESET", juce::dontSendNotification);
        currentPresetLabel.setTooltip({});
    }
}

bool TransformAudioProcessorEditor::handlePresetCursorKey(int direction)
{
    auto& keyDown = direction < 0
        ? previousPresetKeyDown : nextPresetKeyDown;
    if (! keyDown)
        stepPreset(direction);
    keyDown = true;
    return true;
}

void TransformAudioProcessorEditor::stepPreset(int direction)
{
    const auto files = navigationPresetFiles();
    if (files.isEmpty())
    {
        information.setText(
            "PRESET NAVIGATION | No presets are available in the selected folder.",
            juce::dontSendNotification);
        updatePresetNavigationDisplay();
        return;
    }

    int currentIndex = files.indexOf(currentPresetFile);
    if (currentIndex < 0)
        currentIndex = direction >= 0 ? -1 : 0;
    const int nextIndex = (currentIndex + (direction >= 0 ? 1 : -1)
                           + files.size()) % files.size();
    loadPresetFile(files[nextIndex]);
}

void TransformAudioProcessorEditor::showPresetQuickMenu()
{
    const auto files = navigationPresetFiles();
    if (files.isEmpty())
    {
        information.setText(
            "PRESET MENU | No presets are available in the current folder.",
            juce::dontSendNotification);
        return;
    }

    const auto safeThis = juce::Component::SafePointer<
        TransformAudioProcessorEditor>(this);
    auto quickList = std::make_unique<PresetPopupList>(
        files, currentPresetFile, processor.componentPalette(),
        [safeThis](const juce::File& file)
        {
            if (auto* editor = safeThis.getComponent())
                editor->loadPresetFile(file);
        });

    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);
    menu.addCustomItem(1, std::move(quickList), nullptr, "Preset list");
    lookAndFeel.setPopupBorderColour(filterAccent(1));
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetComponent(&currentPresetLabel)
            .withTargetScreenArea(currentPresetLabel.getScreenBounds())
            .withPreferredPopupDirection(
                juce::PopupMenu::Options::PopupDirection::downwards)
            .withMinimumWidth(220)
            .withMaximumNumColumns(1));
}

int TransformAudioProcessorEditor::getNumRows()
{
    return (visiblePresetFiles.size() + 1) / 2;
}

void TransformAudioProcessorEditor::paintListBoxItem(
    int row, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    const int firstColumnWidth = width / 2;
    for (int column = 0; column < 2; ++column)
    {
        const int index = row * 2 + column;
        if (! juce::isPositiveAndBelow(index, visiblePresetFiles.size()))
            continue;

        const int cellX = column == 0 ? 0 : firstColumnWidth;
        const int cellWidth = column == 0
            ? firstColumnWidth : width - firstColumnWidth;
        const auto& file = visiblePresetFiles.getReference(index);
        const bool isSelected = rowIsSelected
                             && column == selectedPresetBrowserColumn;
        if (isSelected)
        {
            g.setColour(templateTheme::ink(*this, presetAccentColour).withAlpha(0.30f));
            g.fillRoundedRectangle(static_cast<float>(cellX + 2), 1.0f,
                                   static_cast<float>(cellWidth - 4),
                                   static_cast<float>(height - 2), 3.0f);
        }

        const bool isCurrent = file == currentPresetFile;
        const bool isFavourite = isPresetFavourite(file);
        g.setColour(isFavourite ? templateTheme::ink(*this, knobIndicatorColour)
                                : templateTheme::ink(*this, knobLabelColour).darker(0.25f));
        g.fillPath(makeStarPath({ static_cast<float>(cellX + 7),
                                 static_cast<float>(height) * 0.5f - 5.0f,
                                 10.0f, 10.0f }));
        g.setColour(isCurrent ? templateTheme::ink(*this, knobIndicatorColour) : templateTheme::ink(*this, knobValueColour));
        g.setFont(juce::Font(juce::FontOptions(
            11.0f, isCurrent ? juce::Font::bold : juce::Font::plain)));
        g.drawFittedText(file.getFileNameWithoutExtension(), cellX + 24, 0,
                         juce::jmax(0, cellWidth - 48), height,
                         juce::Justification::centredLeft, 1);
        if (isCurrent)
        {
            g.setColour(templateTheme::ink(*this, knobIndicatorColour));
            g.fillEllipse(static_cast<float>(cellX + cellWidth - 18),
                          static_cast<float>(height) * 0.5f - 3.0f,
                          6.0f, 6.0f);
        }
    }
}

void TransformAudioProcessorEditor::listBoxItemClicked(
    int row, const juce::MouseEvent& event)
{
    const int eventWidth = event.eventComponent != nullptr
        ? event.eventComponent->getWidth() : presetList.getWidth();
    const int clickedColumn = event.position.x
        >= static_cast<float>(eventWidth) * 0.5f ? 1 : 0;
    const int clickedIndex = row * 2 + clickedColumn;
    if (! juce::isPositiveAndBelow(clickedIndex, visiblePresetFiles.size()))
    {
        if (event.mods.isPopupMenu())
            showPresetContextMenu({}, event.getScreenPosition());
        return;
    }
    selectedPresetBrowserColumn = clickedColumn;
    presetList.repaintRow(row);
    const int index = row * 2 + selectedPresetBrowserColumn;
    if (! juce::isPositiveAndBelow(index, visiblePresetFiles.size()))
        return;

    const int firstColumnWidth = eventWidth / 2;
    const int cellX = selectedPresetBrowserColumn == 0
        ? 0 : firstColumnWidth;
    const float positionInCell = event.position.x
        - static_cast<float>(cellX);
    const auto file = visiblePresetFiles[index];
    if (event.mods.isPopupMenu())
    {
        showPresetContextMenu(file, event.getScreenPosition());
        return;
    }
    if (positionInCell >= 3.0f && positionInCell <= 22.0f)
    {
        togglePresetFavourite(file);
        return;
    }
    loadPresetFile(file);
}

void TransformAudioProcessorEditor::returnKeyPressed(int row)
{
    loadPresetAtBrowserCell(row, selectedPresetBrowserColumn);
}

void TransformAudioProcessorEditor::selectedRowsChanged(int row)
{
    if (row < 0)
        return;

    if (! juce::isPositiveAndBelow(
            row * 2 + selectedPresetBrowserColumn,
            visiblePresetFiles.size()))
        selectedPresetBrowserColumn = 0;

    presetList.repaintRow(row);
}

void TransformAudioProcessorEditor::loadPresetAtBrowserCell(
    int row, int column)
{
    const int index = row * 2 + juce::jlimit(0, 1, column);
    if (! juce::isPositiveAndBelow(index, visiblePresetFiles.size()))
        return;

    loadPresetFile(visiblePresetFiles[index]);
}

void TransformAudioProcessorEditor::loadPresetFile(const juce::File& file)
{
    const bool preserveMix = mixLockButton.getToggleState();
    const double mixToPreserve = lockedMixValue;
    const juce::ScopedValueSetter<bool> mixRestoreGuard(
        restoringLockedMix, preserveMix);
    const auto result = processor.loadPresetFromFile(file);
    if (result.failed())
    {
        information.setText("PRESET LOAD FAILED | " + result.getErrorMessage(),
                            juce::dontSendNotification);
        return;
    }

    if (preserveMix)
    {
        setParameterActualValue(
            processor.parameters.getParameter("mix"),
            static_cast<float>(mixToPreserve));
        lockedMixValue = mixToPreserve;
    }

    refreshSendPins();
    updateSendAppearance();
    currentPresetFile = file;
    selectedPresetFolder = file.getParentDirectory();
    if (presetBrowserOpen)
        refreshPresetList();
    else
        updatePresetNavigationDisplay();
    information.setText(
        "PRESET LOADED: " + file.getFileNameWithoutExtension()
            + "\nClick another preset to load it, or use the Save As... button to save a copy.",
        juce::dontSendNotification);
}

void TransformAudioProcessorEditor::saveCurrentPreset()
{
    if (currentPresetFile == juce::File())
    {
        showPresetSaveAs();
        return;
    }

    requestPresetSave(currentPresetFile, false);
}

void TransformAudioProcessorEditor::requestPresetSave(const juce::File& file, bool saveAs)
{
    if (closingEditor || presetOverwriteWindow != nullptr
        || presetDeleteWindow != nullptr)
        return;

    if (! file.existsAsFile())
    {
        writePresetFile(file, saveAs, false);
        return;
    }

    presetOverwriteWindow = std::make_unique<juce::AlertWindow>(
        "Overwrite Preset?",
        "Are you sure you want to overwrite the preset '" + file.getFileNameWithoutExtension()
            + "'?\n\nThe existing preset will be replaced with the current settings.",
        juce::AlertWindow::WarningIcon, this);
    presetOverwriteWindow->setLookAndFeel(&lookAndFeel);
    presetOverwriteWindow->addButton("Cancel", 0,
        juce::KeyPress(juce::KeyPress::escapeKey, 0, 0));
    presetOverwriteWindow->addButton("Overwrite", 1);

    const auto safeThis = juce::Component::SafePointer<
        TransformAudioProcessorEditor>(this);
    presetOverwriteWindow->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safeThis, file, saveAs](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->closingEditor
                    || editor->presetOverwriteWindow == nullptr)
                    return;

                editor->presetOverwriteWindow->setLookAndFeel(nullptr);
                editor->presetOverwriteWindow.reset();
                if (result == 1)
                    editor->writePresetFile(file, saveAs, true);
            }),
        false);
}

void TransformAudioProcessorEditor::writePresetFile(const juce::File& file, bool saveAs,
                                          bool overwriteConfirmed)
{
    // Recheck the destination before writing, in case a new file appeared.
    if (! overwriteConfirmed && file.existsAsFile())
    {
        requestPresetSave(file, saveAs);
        return;
    }

    const auto result = processor.savePresetToFile(file);
    if (result.failed())
    {
        information.setText("PRESET SAVE FAILED | " + result.getErrorMessage(),
                            juce::dontSendNotification);
        return;
    }

    if (saveAs)
    {
        currentPresetFile = file;
        selectedPresetFolder = file.getParentDirectory();
        rebuildPresetFolderTree();
    }
    else
    {
        refreshPresetList();
    }
    updatePresetNavigationDisplay();
    information.setText(
        juce::String(saveAs ? "PRESET SAVED AS: " : "PRESET SAVED: ")
            + file.getFileNameWithoutExtension()
            + (overwriteConfirmed
                ? "\nThe preset file has been overwritten with the latest settings."
                : "\nThe preset has been saved."),
        juce::dontSendNotification);
}

void TransformAudioProcessorEditor::showPresetSaveAs()
{
    if (presetChooserActive) return;
    const auto root = TransformAudioProcessor::getPresetsDirectory();
    root.createDirectory();
    auto destinationFolder = selectedPresetFolder;
    if (! destinationFolder.isDirectory()
        || (destinationFolder != root
            && ! destinationFolder.isAChildOf(root)))
        destinationFolder = root;

    const auto suggestedName = currentPresetFile == juce::File()
        ? juce::String("New Preset")
        : currentPresetFile.getFileNameWithoutExtension();
    const auto suggestedFile = destinationFolder.getChildFile(
        suggestedName + presetFileExtension);
    presetChooserActive = true;
    if (componentThemeEditor != nullptr) componentThemeEditor->setExternalDialogActive(true);
    presetFileChooser = std::make_unique<juce::FileChooser>(
        "Save Transform Preset As", suggestedFile,
        "*" + juce::String(presetFileExtension), true, false, this);
    const auto safeThis = juce::Component::SafePointer<
        TransformAudioProcessorEditor>(this);
    presetFileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode
            | juce::FileBrowserComponent::canSelectFiles,
        [safeThis](const juce::FileChooser& chooser)
        {
            const auto chosenFile = chooser.getResult();
            juce::MessageManager::callAsync([safeThis, chosenFile]() mutable
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->closingEditor)
                    return;
                editor->presetChooserActive = false;
                editor->presetFileChooser.reset();
                auto file = chosenFile;
                if (file == juce::File())
                    return;
                if (! file.hasFileExtension(presetFileExtension))
                    file = file.withFileExtension(presetFileExtension);

                const auto rootDirectory =
                    TransformAudioProcessor::getPresetsDirectory();
                const auto parentDirectory = file.getParentDirectory();
                if (parentDirectory != rootDirectory
                    && ! parentDirectory.isAChildOf(rootDirectory))
                {
                    editor->information.setText(
                        "PRESET SAVE FAILED | Presets must be saved inside the Transform Presets folder.",
                        juce::dontSendNotification);
                    return;
                }

                editor->requestPresetSave(file, true);
            });
        });
}

void TransformAudioProcessorEditor::paint(juce::Graphics& g)
{
    const int designHeight = activeDesignHeight();
    g.fillAll(templateTheme::ink(*this, juce::Colour(0xff1b2026)));
    const float scale = juce::jmin(
        static_cast<float>(getWidth()) / static_cast<float>(designWidth),
        static_cast<float>(getHeight()) / static_cast<float>(designHeight));
    const float offsetX = 0.5f * (static_cast<float>(getWidth())
        - static_cast<float>(designWidth) * scale);
    const float offsetY = 0.5f * (static_cast<float>(getHeight())
        - static_cast<float>(designHeight) * scale);
    g.saveState();
    g.addTransform(
        juce::AffineTransform::scale(scale).translated(offsetX, offsetY));

    paintPanelSurround(g, { 8.0f, 52.0f, static_cast<float>(designWidth - 16), 216.0f }, 0.0f);

    const auto drawControlPanel = [this, &g](float x, float y,
                                       float width, float height)
    {
        g.setColour(templateTheme::colour(processor.componentPalette(), templateTheme::mainPanelBackground));
        g.fillRoundedRectangle(x, y, width, height, 8.0f);
        g.setColour(templateTheme::ink(*this, knobTrackColour));
        g.drawRoundedRectangle(x, y, width, height, 8.0f, 1.0f);
    };

    if (presetBrowserOpen)
    {
        drawControlPanel(18.0f, 62.0f, 890.0f, 196.0f);
        g.setColour(templateTheme::ink(*this, knobTrackColour));
        g.drawLine(288.0f, 70.0f, 288.0f, 250.0f, 1.0f);
    }
    else
    {
        // One shared tab panel above the module editor; panel gaps are 6 px.
        drawControlPanel(18.0f, 62.0f, 818.0f, 30.0f);
        if(sendsOpen) drawControlPanel(18.0f,98.0f,818.0f,134.0f);
        else if (selectedModule == static_cast<int>(transform::modules::Id::tune)
            || selectedModule == static_cast<int>(transform::modules::Id::speak))
        {
            drawControlPanel(18.0f, 98.0f, 320.0f, 134.0f);
            drawControlPanel(344.0f, 98.0f, 492.0f, 134.0f);
        }
        else if (selectedModule == static_cast<int>(transform::modules::Id::harmony))
        {
            drawControlPanel(18.0f, 98.0f, 78.0f, 134.0f);
            for (int i = 0; i < 4; ++i)
                drawControlPanel(static_cast<float>(102 + i * 185), 98.0f, 179.0f, 134.0f);
        }
        else if (selectedModule == static_cast<int>(transform::modules::Id::morph)
                 && (morphModeButtons[transform::creative::spectralMode].getToggleState()
                     || morphModeButtons[transform::wavetable::mode].getToggleState()))
        {
            drawControlPanel(18.0f,98.0f,106.0f,134.0f);
            drawControlPanel(130.0f,98.0f,150.0f,134.0f);
            drawControlPanel(286.0f,98.0f,550.0f,134.0f);
        }
        else if (selectedModule == static_cast<int>(transform::modules::Id::vocoder)
              || selectedModule == static_cast<int>(transform::modules::Id::pitch)
              || selectedModule == static_cast<int>(transform::modules::Id::freq)
              || selectedModule == static_cast<int>(transform::modules::Id::morph)
              || selectedModule == static_cast<int>(transform::modules::Id::deEss))
        {
            drawControlPanel(18.0f, 98.0f, 106.0f, 134.0f);
            drawControlPanel(130.0f, 98.0f, 706.0f, 134.0f);
        }
        else if (selectedModule == static_cast<int>(transform::modules::Id::channel))
        {
            drawControlPanel(18.0f, 98.0f, 406.0f, 134.0f);
            drawControlPanel(430.0f, 98.0f, 406.0f, 134.0f);
        }
        else if (selectedModule == static_cast<int>(transform::modules::Id::grain)
              || selectedModule == static_cast<int>(transform::modules::Id::buffer))
        {
            drawControlPanel(18.0f, 98.0f, 150.0f, 134.0f);
            drawControlPanel(174.0f, 98.0f, 662.0f, 134.0f);
        }
        else if (selectedModule == static_cast<int>(transform::modules::Id::freeze))
        {
            drawControlPanel(18.0f, 98.0f, 116.0f, 134.0f);
            drawControlPanel(140.0f, 98.0f, 116.0f, 134.0f);
            drawControlPanel(262.0f, 98.0f, 574.0f, 134.0f);
        }
        else
            drawControlPanel(18.0f, 98.0f, 818.0f, 134.0f);
        drawControlPanel(842.0f, 62.0f, 66.0f, 170.0f);
    }

    const juce::Rectangle<float> typeStrip(
        18.0f, 53.0f, static_cast<float>(designWidth - 36), 7.0f);
    templateTheme::paintColourBar(g, typeStrip, processor.componentPalette());

    if (logoDrawable != nullptr)
        logoDrawable->drawWithin(
            g, juce::Rectangle<float>(22.0f, 5.0f, 280.0f, 43.0f),
            juce::RectanglePlacement::xLeft
                | juce::RectanglePlacement::yMid
                | juce::RectanglePlacement::onlyReduceInSize,
            1.0f);
    else
    {
        g.setColour(templateTheme::ink(*this, juce::Colours::lightgrey));
        g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
        g.drawText("Transform", juce::Rectangle<int>(22, 5, 280, 43),
                   juce::Justification::centredLeft, false);
    }
    g.restoreState();
}

void TransformAudioProcessorEditor::resized()
{
    if (zoomTrackingReady)
        processor.setEditorZoomPercent(juce::roundToInt(100.0f * getWidth() / designWidth));
    const int designHeight = activeDesignHeight();
    content.setTransform(juce::AffineTransform());
    content.setBounds(0, 0, designWidth, designHeight);
    const float scale = juce::jmin(
        static_cast<float>(getWidth()) / static_cast<float>(designWidth),
        static_cast<float>(getHeight()) / static_cast<float>(designHeight));
    if (componentThemeEditor != nullptr) componentThemeEditor->setZoomScale(scale);
    const float offsetX = 0.5f * (static_cast<float>(getWidth())
        - static_cast<float>(designWidth) * scale);
    const float offsetY = 0.5f * (static_cast<float>(getHeight())
        - static_cast<float>(designHeight) * scale);
    content.setTransform(
        juce::AffineTransform::scale(scale).translated(offsetX, offsetY));

    constexpr int knobWidth = 60;
    constexpr int labelWidth = 70;
    const auto placeDial = [knobWidth, labelWidth](
        Dial* dial, int knobX, int labelY)
    {
        if (dial == nullptr)
            return;
        dial->label.setBounds(
            knobX - (labelWidth - knobWidth) / 2,
            labelY, labelWidth, 13);
        dial->slider.setBounds(knobX, labelY + 13, knobWidth, 57);
    };

    // Retained controls use their exact original Afterglow positions and
    // sizes. All removed delay-control positions are simply left empty.
    placeDial(mixDial, 845, 67);
    placeDial(outputDial, 845, 154);

    // Match the actual fitted drawable, not the full available logo space.
    const juce::Rectangle<float> logoArea(22.0f, 5.0f, 280.0f, 43.0f);
    const juce::RectanglePlacement placement(
        juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid
        | juce::RectanglePlacement::onlyReduceInSize);
    if (logoDrawable != nullptr)
        logoHitArea.setBounds(placement.appliedTo(
            logoDrawable->getDrawableBounds(), logoArea).getSmallestIntegerContainer());
    else
        logoHitArea.setBounds(logoArea.toNearestInt());
    layoutFxSelectors();
    tunerDisplay.setBounds(38, 99, 280, 91);
    tuneScaleLabel.setBounds(50, 199, 50, 20);
    tuneScaleBox.setBounds(106, 199, 144, 20);
    const std::array<Dial*, 6> tuneRow {{ tuneKeyDial, tuneAmountDial, tuneSpeedDial,
        tuneToleranceDial, tuneVibratoDial, tuneReferenceDial }};
    for (std::size_t i = 0; i < tuneRow.size(); ++i)
        placeDial(tuneRow[i], 355 + static_cast<int>(i) * 82, 121);
    for (std::size_t i = 0; i < tuneCustomButtons.size(); ++i)
        tuneCustomButtons[i].setBounds(352 + static_cast<int>(i) * 40, 201, 37, 25);

    // Centre the visible group using its longest label, retaining a common LED column.
    const auto centreRadioGroup = [](auto& buttons, int panelX, int panelWidth,
                                      int firstY, int step, int height)
    {
        const juce::Font font(juce::FontOptions(9.0f, juce::Font::bold));
        float longest = 0.0f;
        for (const auto& button : buttons)
            longest = juce::jmax(longest, juce::GlyphArrangement::getStringWidth(font, button.getButtonText()));
        // LED diameter 10, text gap 5; fixed LED centre is 9 within the button.
        const int visibleWidth = 15 + static_cast<int>(std::ceil(longest));
        const int x = panelX + (panelWidth - visibleWidth) / 2 - 4;
        const int width = juce::jmin(visibleWidth + 8, panelX + panelWidth - x);
        for (std::size_t i = 0; i < buttons.size(); ++i)
            buttons[i].setBounds(x, firstY + static_cast<int>(i) * step, width, height);
    };
    speakText.setBounds(24,104,308,79);
    for(std::size_t i=0;i<speakInputButtons.size();++i)
    {
        speakInputButtons[i].setBounds(24,186+static_cast<int>(i)*18,105,18);
        speakModeButtons[i].setBounds(132,186+static_cast<int>(i)*18,98,18);
    }
    speakTriggerButton.setBounds(244,201,84,22);
    // Retain the 11 px headings, 72 px readouts and 44 px rotary height.
    // The smaller column spacing leaves SIB beside HI CUT and LEVEL at
    // the end of the upper row, without widening or compressing the GUI.
    const std::array<transform::speak::Index,6> speechUpper{{
        transform::speak::pitch,transform::speak::speed,transform::speak::mouth,
        transform::speak::throat,transform::speak::expression,transform::speak::level}};
    const std::array<transform::speak::Index,5> speechLower{{
        transform::speak::breath,transform::speak::highCut,transform::speak::sibilance,
        transform::speak::robot,transform::speak::voiceCharacter}};
    const auto layoutSpeechRow=[this](const auto& speechRow,int speechY)
    {
        for(std::size_t speechColumn=0;speechColumn<speechRow.size();++speechColumn)
        {
            const int speechX=350+static_cast<int>(speechColumn)*80;
            auto* speechDial=speakDials[speechRow[speechColumn]];
            speechDial->label.setBounds(speechX,speechY,80,14);
            speechDial->slider.setBounds(speechX,speechY+14,80,44);
        }
    };
    layoutSpeechRow(speechUpper,103);
    layoutSpeechRow(speechLower,169);
    // PITCH uses the same two-panel geometry and full-size knob row as VOCODER.
    pitchAlgorithmLabel.setBounds(22, 105, 98, 13);
    centreRadioGroup(pitchAlgorithmButtons, 18, 106, 120, 15, 15);
    const std::array<Dial*, 9> pitchRow {{ pitchSemitonesDial, pitchFineDial, pitchFormantDial,
        pitchExtraDials[0], pitchExtraDials[1], pitchExtraDials[2], pitchExtraDials[3], pitchExtraDials[5], pitchExtraDials[4] }};
    for (std::size_t i = 0; i < pitchRow.size(); ++i)
    {
        const int x = 133 + static_cast<int>(i) * 78;
        pitchRow[i]->label.setBounds(x, 130, 76, 13);
        pitchRow[i]->slider.setBounds(x, 143, 76, 57);
    }
    // FREQ uses exactly the same grid as PITCH, including both DELAY controls.
    for (std::size_t i = 0; i < freqDials.size(); ++i)
    {
        const int x = 133 + static_cast<int>(i) * 78;
        freqDials[i]->label.setBounds(x, 130, 76, 13);
        freqDials[i]->slider.setBounds(x, 143, 76, 57);
    }
    freqDivisionDial->label.setBounds(freqDials[3]->label.getBounds());
    freqDivisionDial->slider.setBounds(freqDials[3]->slider.getBounds());
    // Shared compact row heights for HARMONY, FREEZE and VOCODER.
    constexpr int compactTopY = 103;
    constexpr int compactBottomY = 169;
    harmonyModeLabel.setBounds(22, 117, 70, 13);
    centreRadioGroup(harmonyModeButtons, 18, 78, 136, 23, 22);
    for (std::size_t i = 0; i < harmonyDials.size(); ++i)
    {
        const int x = 102 + static_cast<int>(i) * 185;
        harmonyVoicePower[i].setBounds(x + 2, 100, 16, 16);
        for (std::size_t j = 0; j < harmonyDials[i].size(); ++j)
        {
            auto* dial = harmonyDials[i][j];
            const int knobX = x + 18 + static_cast<int>(j % 3) * 53;
            const int y = j < 3 ? compactTopY : compactBottomY;
            dial->label.setBounds(knobX, y, 53, 14);
            dial->slider.setBounds(knobX, y + 14, 53, 44);
        }
    }
    freqModeLabel.setBounds(22, 105, 98, 13);
    centreRadioGroup(freqModeButtons, 18, 106, 120, 17, 17);
    freqSyncButton.setBounds(freqDials[3]->slider.getBounds().withY(203).withHeight(20));
    freqRelativeButton.setBounds(26, 196, 90, 20);
    freqRelativeDial->label.setBounds(freqDials[0]->label.getBounds());
    freqRelativeDial->slider.setBounds(freqDials[0]->slider.getBounds());
    // Left activity display; two ten-column rows keep the original rotary height.
    grainDisplay.setBounds(24, 103, 138, 124);
    {
        using namespace transform::grain;
        using namespace transform::bufferPanel;
        grainBufferDisplay.setBounds(displayX,displayY,displayWidth,displayHeight);
        // Use the native 9 px radio font to reserve the full option labels.
        // Nine equal 65 px rotary cells precede this measured right column.
        const juce::Font radioFont(juce::FontOptions(dca::compactRadio::optionFontSize,juce::Font::bold));
        float longestRadio=0.f;
        for(const auto* group:{&grainDirectionButtons,&grainTriggerButtons})
            for(const auto& button:*group)
                longestRadio=juce::jmax(longestRadio,juce::GlyphArrangement::getStringWidth(radioFont,button.getButtonText()));
        const int modeWidth=juce::jmax(76,static_cast<int>(std::ceil(longestRadio))+21);
        const int modeX=panelRight-modeWidth;
        const int gridX=modeX-columns*pitch;
        const std::array<Dial*,columns> upper{{
            grainDials[length],grainDials[speed],bufferDials[transform::buffer::size],
            grainDials[overdub],grainDials[captureGrid],grainDials[slices],
            grainDials[repeat],grainDials[ratchet],grainDials[swing]}};
        const std::array<Dial*,columns> lower{{
            grainDials[start],bufferDials[transform::buffer::pitch],bufferDials[transform::buffer::density],
            bufferDials[transform::buffer::mix],grainDials[refresh],grainDials[scramble],
            grainDials[skip],grainDials[probability],grainDials[threshold]}};
        const auto placeBufferRow=[&](const auto& row,int y)
        {
            std::array<HeadingMetrics,columns> metrics{};
            for(int i=0;i<columns;++i)
            {
                auto* dial=row[static_cast<std::size_t>(i)];
                dial->slider.setBounds(gridX+i*pitch,y+14,pitch,44);
                const auto font=dial->label.getFont();
                metrics[static_cast<std::size_t>(i)]={juce::GlyphArrangement::getStringWidth(font,dial->label.getText().trim()),
                    juce::GlyphArrangement::getStringWidth(font,"::"),
                    juce::GlyphArrangement::getStringWidth(font," ")};
            }
            const int firstCentre=gridX+pitch/2;
            const auto positions=placeHeadings(metrics,firstCentre,modeX);
            for(int i=0;i<columns;++i)
            {
                const auto c=static_cast<std::size_t>(i);
                auto& label=row[c]->label;
                const auto& pos=positions[c];
                label.dragHandleRight=pos.markerRight;
                label.nativeMarkerGap=pos.markerGap;
                label.nativeCaptionCentreX=static_cast<float>(firstCentre+i*pitch-pos.left);
                label.setBounds(pos.left,y,pos.right-pos.left,14);
            }
        };
        placeBufferRow(upper,compactTopY);
        placeBufferRow(lower,compactBottomY);
        grainDials[lengthGrid]->label.setBounds(grainDials[length]->label.getBounds());
        grainDials[lengthGrid]->label.dragHandleRight=grainDials[length]->label.dragHandleRight;
        grainDials[lengthGrid]->label.nativeMarkerGap=grainDials[length]->label.nativeMarkerGap;
        grainDials[lengthGrid]->label.nativeCaptionCentreX=grainDials[length]->label.nativeCaptionCentreX;
        grainDials[lengthGrid]->slider.setBounds(grainDials[length]->slider.getBounds());
        const auto lengthBounds=grainDials[length]->slider.getBounds();
        grainLengthSyncLabel.setBounds(lengthBounds.getRight()-15,lengthBounds.getY(),16,13);
        grainLengthSyncButton.setBounds(lengthBounds.getRight()-14,lengthBounds.getY()+12,14,14);
        const auto placeMode=[modeX,modeWidth](juce::Label& heading,auto& buttons,const auto& order,int y)
        {
            heading.setBounds(modeX+dca::compactRadio::headingInset,y,modeWidth-dca::compactRadio::headingInset,12);
            for(std::size_t i=0;i<order.size();++i)
                buttons[order[i]].setBounds(modeX,y+13+static_cast<int>(i)*16,modeWidth,16);
        };
        placeMode(grainBufferModeLabels[0],grainDirectionButtons,std::array<std::size_t,3>{{0,2,1}},103);
        placeMode(grainBufferModeLabels[1],grainTriggerButtons,std::array<std::size_t,3>{{0,1,2}},167);

        // Native button labels are measured, not shrunk. The compact M/T
        // control sits alongside HOLD, using Afterglow's exact 16 x 26 cell.
        const juce::Font buttonFont(juce::FontOptions(9.f,juce::Font::bold));
        const auto buttonWidth=[&](const juce::ToggleButton& button,int minimum)
        {
            return juce::jmax(minimum,static_cast<int>(std::ceil(
                juce::GlyphArrangement::getStringWidth(buttonFont,button.getButtonText())))+4);
        };
        const int captureMin=buttonWidth(grainCaptureButton,40);
        const int loopMin=buttonWidth(grainBufferSwitches[1],30);
        const int holdMin=buttonWidth(grainBufferSwitches[0],40);
        const auto row=placeButtons(captureMin,loopMin,holdMin);
        grainCaptureButton.setBounds(row.captureX,buttonY,row.captureWidth,buttonHeight);
        grainBufferSwitches[1].setBounds(row.loopX,buttonY,row.loopWidth,buttonHeight);
        grainBufferSwitches[0].setBounds(row.holdX,buttonY,row.holdWidth,buttonHeight);
        grainHoldModeButton.setBounds(row.modeX,modeLedY,modeLedWidth,modeLedHeight);
    }
    constexpr std::array<int, 20> grainOrder {{ 0, 1, 21, 2, 3, 8, 19, 14, 15, 12, 5, 11, 18, 6, 4, 9, 10, 13, 7, 16 }};
    for (std::size_t i = 0; i < grainOrder.size(); ++i)
    {
        const int x = 180 + static_cast<int>(i % 10) * 65;
        const int y = i < 10 ? compactTopY : compactBottomY;
        auto* dial = grainDials[static_cast<std::size_t>(grainOrder[i])];
        dial->label.setBounds(x, y, 65, 14);
        dial->slider.setBounds(x, y + 14, 65, 44);
    }
    // Reserve the native glyph width plus breathing room, independently of
    // the 65 px rotary cells. Short neighbours leave room for longer captions.
    // Keep captions centred above their rotaries whenever spacing permits.
    for (int row = 0; row < 2; ++row)
    {
        constexpr int leftEdge = 172, rightEdge = 836, gap = 2;
        std::array<int, 10> lefts {}, widths {};
        for (int column = 0; column < 10; ++column)
        {
            auto& label = grainDials[static_cast<std::size_t>(grainOrder[static_cast<std::size_t>(row * 10 + column)])]->label;
            const auto font = label.getFont();
            const auto marker = juce::GlyphArrangement::getStringWidth(font, ":: ");
            widths[static_cast<std::size_t>(column)] = static_cast<int>(std::ceil(juce::GlyphArrangement::getStringWidth(font, ":: " + label.getText()))) + 4;
            const int centre = label.getBounds().getCentreX();
            const int preferred = juce::roundToInt(centre - marker * 0.5f - widths[static_cast<std::size_t>(column)] * 0.5f);
            const int minimum = column == 0 ? leftEdge : lefts[static_cast<std::size_t>(column - 1)] + widths[static_cast<std::size_t>(column - 1)] + gap;
            lefts[static_cast<std::size_t>(column)] = juce::jmax(preferred, minimum);
        }
        for (int column = 9; column >= 0; --column)
        {
            const auto c = static_cast<std::size_t>(column);
            const int limit = column == 9 ? rightEdge : lefts[c + 1] - gap;
            lefts[c] = juce::jmin(lefts[c], limit - widths[c]);
            auto& label = grainDials[static_cast<std::size_t>(grainOrder[static_cast<std::size_t>(row * 10 + column)])]->label;
            label.setBounds(lefts[c], label.getY(), widths[c], label.getHeight());
        }
    }
    grainDials[20]->label.setBounds(grainDials[1]->label.getBounds());
    grainDials[20]->slider.setBounds(grainDials[1]->slider.getBounds());
    const auto densityBounds = grainDials[1]->slider.getBounds();
    grainSyncLabel.setBounds(densityBounds.getRight() - 15, densityBounds.getY(), 16, 13);
    grainSyncButton.setBounds(densityBounds.getRight() - 14, densityBounds.getY() + 12, 14, 14);
    constexpr std::array<int, 12> freezeOrder {{ 0, 8, 1, 2, 3, 4, 5, 6, 9, 10, 11, 7 }};
    for (std::size_t i = 0; i < freezeOrder.size(); ++i)
    {
        const int x = 279 + static_cast<int>(i % 6) * 90;
        const int y = i < 6 ? compactTopY : compactBottomY;
        auto* dial = freezeDials[static_cast<std::size_t>(freezeOrder[i])];
        dial->label.setBounds(x, y, 90, 14);
        dial->slider.setBounds(x, y + 14, 90, 44);
    }
    // Both FREEZE selector panels use matching rows and a common LED/text
    // column within each panel. MODE keeps its position when VOICES is hidden.
    freezeAlgorithmLabel.setBounds(22, 105, 108, 13);
    centreRadioGroup(freezeAlgorithmButtons, 18, 116, 120, 15, 15);
    freezeDirectionLabel.setBounds(22, 170, 108, 13);
    for (std::size_t i = 0; i < freezeDirectionButtons.size(); ++i)
        freezeDirectionButtons[i].setBounds(freezeAlgorithmButtons[0].getBounds()
            .withY(184 + static_cast<int>(i) * 15));
    freezeModeLabel.setBounds(144, 105, 108, 13);
    freezeVoiceModeLabel.setBounds(144, 170, 108, 13);
    centreRadioGroup(freezeVoiceModeButtons, 140, 116, 184, 15, 15);
    for (std::size_t i = 0; i < freezeModeButtons.size(); ++i)
        freezeModeButtons[i].setBounds(freezeVoiceModeButtons[0].getBounds()
            .withY(120 + static_cast<int>(i) * 15));
    morphModeLabel.setBounds(22, 111, 98, 13);
    centreRadioGroup(morphModeButtons, 18, 106, 127, 18, 18);
    spectralDisplay.setBounds(136, 103, 138, 124);
    // Match the two-row compact panel convention. Related controls are paired vertically.
    constexpr std::array<int,14> spectralOrder {{0,2,4,6,7,9,13,1,3,5,8,10,11,12}};
    for(std::size_t i=0;i<spectralOrder.size();++i)
    {
        const int x=286+static_cast<int>(i%7)*78, y=i<7?compactTopY:compactBottomY;
        auto* dial=spectralDials[static_cast<std::size_t>(spectralOrder[i])];
        dial->label.setBounds(x,y,78,14);
        dial->slider.setBounds(x,y+14,78,44);
    }
    spectralDials[15]->label.setBounds(spectralDials[7]->label.getBounds());
    spectralDials[15]->slider.setBounds(spectralDials[7]->slider.getBounds());
    const auto spectralRateBounds=spectralDials[7]->slider.getBounds();
    spectralSyncLabel.setBounds(spectralRateBounds.getRight()-18,spectralRateBounds.getY(),16,13);
    spectralSyncButton.setBounds(spectralRateBounds.getRight()-17,spectralRateBounds.getY()+12,14,14);
    waveSelectorLabel.setBounds(136,102,138,13);
    waveSelector.setBounds(136,117,78,20);
    waveImportButton.setBounds(218,117,56,20);
    waveDisplay.setBounds(136,141,138,69);
    // Keep both radio dots together on the LEFT of the dynamic caption,
    // with Radiance's 18 px spacing. Do not span the graph width.
    wavePageRail.setBounds(136,212,138,17);
    for(std::size_t i=0;i<wavePageButtons.size();++i)
        wavePageButtons[i].setBounds(136+static_cast<int>(i)*WavePageRail::radioPitch,
                                     212,WavePageRail::radioPitch,17);
    constexpr std::array<std::size_t,14> waveOrder {{
        transform::wavetable::morph,transform::wavetable::shape,transform::wavetable::formant,
        transform::wavetable::fm,transform::wavetable::vibRate,transform::wavetable::sub,transform::wavetable::gain,
        transform::wavetable::robot,transform::wavetable::warp,transform::wavetable::smooth,
        transform::wavetable::fmRatio,transform::wavetable::vibDepth,transform::wavetable::noise,transform::wavetable::blend }};
    for(std::size_t i=0;i<waveOrder.size();++i)
    {
        const int x=286+static_cast<int>(i%7)*78,y=i<7?compactTopY:compactBottomY;
        auto* dial=waveDials[waveOrder[i]];
        dial->label.setBounds(x,y,78,14);
        dial->slider.setBounds(x,y+14,78,44);
    }
    waveDials[transform::wavetable::division]->label.setBounds(waveDials[transform::wavetable::vibRate]->label.getBounds());
    waveDials[transform::wavetable::division]->slider.setBounds(waveDials[transform::wavetable::vibRate]->slider.getBounds());
    const auto waveRateBounds=waveDials[transform::wavetable::vibRate]->slider.getBounds();
    waveSyncLabel.setBounds(waveRateBounds.getRight()-18,waveRateBounds.getY(),16,13);
    waveSyncButton.setBounds(waveRateBounds.getRight()-17,waveRateBounds.getY()+12,14,14);
    constexpr std::array<std::size_t,16> advancedWaveOrder {{
        transform::wavetable::focus,transform::wavetable::flatten,transform::wavetable::metallic,
        transform::wavetable::interval,transform::wavetable::emphasis,transform::wavetable::carrierMode,
        transform::wavetable::attack,transform::wavetable::drift,
        transform::wavetable::detail,transform::wavetable::pitchSmooth,transform::wavetable::oddEven,
        transform::wavetable::intervalLevel,transform::wavetable::spread,transform::wavetable::carrierNote,
        transform::wavetable::release,transform::wavetable::detune }};
    // Eight equally spaced columns within the existing 550 px panel.
    // Keep rotary/readout heights, native fonts and precise centre alignment.
    // Give long captions the measured room needed for their separate drag
    // marker rather than scaling the font or clipping the first colon.
    for(std::size_t i=0;i<advancedWaveOrder.size();++i)
    {
        const int column=static_cast<int>(i%8);
        const int left=286+column*550/8,right=286+(column+1)*550/8;
        const int cellWidth=right-left,centre=(left+right)/2;
        const int y=i<8?compactTopY:compactBottomY;
        const auto index=advancedWaveOrder[i];
        const auto placeHeading=[&](juce::Label& label)
        {
            const auto font=label.getFont();
            const int required=static_cast<int>(std::ceil(juce::GlyphArrangement::getStringWidth(font,label.getText())
                +2*juce::GlyphArrangement::getStringWidth(font,":: ")+6.0f));
            const int width=juce::jmax(cellWidth,required);
            label.setBounds(centre-width/2,y,width,14);
        };
        if(index==transform::wavetable::carrierMode)
        {
            waveCarrierLabel.setBounds(left,y,cellWidth,14);
            centreRadioGroup(waveCarrierButtons,left,cellWidth,y+14,15,15);
            // Preserve the former alphabetical display order without
            // changing the parameter's Tracked/Fixed/MIDI identities.
            constexpr std::array<int,3> displayOrder{{transform::wavetable::fixedCarrier,
                transform::wavetable::midiCarrier,transform::wavetable::trackedCarrier}};
            for(std::size_t row=0;row<displayOrder.size();++row)
            {
                auto& button=waveCarrierButtons[static_cast<std::size_t>(displayOrder[row])];
                button.setBounds(button.getBounds().withY(y+14+static_cast<int>(row)*15));
            }
            continue;
        }
        auto* dial=waveDials[index];
        placeHeading(dial->label);
        // Same 13 px readout height and font, configured at creation.
        dial->slider.setBounds(left,y+14,cellWidth,44);
    }
    constexpr std::array<int,12> talkOrder {{0,1,2,4,8,9,3,5,6,7,10,11}};
    for(std::size_t i=0;i<talkOrder.size();++i)
    {
        const int x=133+static_cast<int>(i%6)*116, y=i<6?compactTopY:compactBottomY;
        auto* dial=talkDials[static_cast<std::size_t>(talkOrder[i])];
        dial->label.setBounds(x,y,114,14);
        dial->slider.setBounds(x,y+14,114,44);
    }
    talkDials[13]->label.setBounds(talkDials[9]->label.getBounds());
    talkDials[13]->slider.setBounds(talkDials[9]->slider.getBounds());
    const auto talkRateBounds=talkDials[9]->slider.getBounds();
    talkSyncLabel.setBounds(talkRateBounds.getRight()-18,talkRateBounds.getY(),16,13);
    talkSyncButton.setBounds(talkRateBounds.getRight()-17,talkRateBounds.getY()+12,14,14);
    for (std::size_t i = 0; i < morphDials.size(); ++i)
    {
        const int x = 133 + static_cast<int>(i) * 78;
        morphDials[i]->label.setBounds(x, 130, 76, 13);
        morphDials[i]->slider.setBounds(x, 143, 76, 57);
    }
    // Two compact rows: analysis and bank shape above, carrier and output below.
    constexpr std::array<int, 16> vocoderOrder {{ 12, 11, 0, 1, 2, 9, 5, 10, 13, 6, 15, 14, 4, 7, 3, 8 }};
    for (std::size_t i = 0; i < vocoderOrder.size(); ++i)
    {
        const int x = 133 + static_cast<int>(i % 8) * 87;
        const int y = i < 8 ? compactTopY : compactBottomY;
        auto* dial = vocoderDials[static_cast<std::size_t>(vocoderOrder[i])];
        dial->label.setBounds(x, y, 87, 14);
        dial->slider.setBounds(x, y + 14, 87, 44);
    }
    vocoderCarrierLabel.setBounds(22, 101, 98, 13);
    centreRadioGroup(vocoderCarrierButtons, 18, 106, 114, 12, 12);
    vocoderBandsDial->label.setBounds(28, 176, 86, 13);
    vocoderBandsDial->slider.setBounds(28, 189, 86, 40);
    const std::array<Dial*, 7> deEssRow {{ deEssDials[0], deEssDials[5], deEssDials[1],
        deEssDials[6], deEssDials[2], deEssDials[3], deEssDials[4] }};
    for (std::size_t i = 0; i < deEssRow.size(); ++i)
    {
        const int x = 175 + static_cast<int>(i) * 90;
        deEssRow[i]->label.setBounds(x - 6, 130, 88, 13);
        deEssRow[i]->slider.setBounds(x, 143, 76, 57);
    }
    deEssMeter.setBounds(290, 205, 386, 19);
    const std::array<Dial*, 6> dynamicsRow {{ channelDials[0], channelDials[1], channelDials[7],
        channelDials[8], channelDials[9], channelDials[10] }};
    const std::array<Dial*, 6> toneRow {{ channelDials[2], channelDials[3], channelDials[4],
        channelDials[5], channelDials[6], channelDials[11] }};
    for (std::size_t i = 0; i < dynamicsRow.size(); ++i)
    {
        const int x = 23 + static_cast<int>(i) * 66;
        dynamicsRow[i]->label.setBounds(x, 130, 66, 13);
        dynamicsRow[i]->slider.setBounds(x + 3, 143, 60, 57);
        toneRow[i]->label.setBounds(x + 412, 130, 66, 13);
        toneRow[i]->slider.setBounds(x + 415, 143, 60, 57);
    }
    channelMeter.setBounds(28, 205, 386, 19);
    deEssModeLabel.setBounds(22, 111, 98, 13);
    centreRadioGroup(deEssModeButtons, 18, 106, 125, 17, 17);
    deEssMonitorLabel.setBounds(22, 174, 98, 13);
    // Align both DE-ESS radio groups to the same LED and text columns.
    const auto modeRadioBounds = deEssModeButtons.front().getBounds();
    for (std::size_t i = 0; i < deEssMonitorButtons.size(); ++i)
        deEssMonitorButtons[i].setBounds(modeRadioBounds.getX(), 188 + static_cast<int>(i) * 17,
                                         modeRadioBounds.getWidth(), 17);
    dca::sharedHeader::layout(currentPresetLabel, previousPresetButton,
        nextPresetButton, presetBrowserButton, componentThemeButton,
        bypassButton, versionLabel,
        themeDial != nullptr ? &themeDial->label : nullptr,
        themeDial != nullptr ? &themeDial->slider : nullptr,
        browserMixDial != nullptr ? &browserMixDial->label : nullptr,
        browserMixDial != nullptr ? &browserMixDial->slider : nullptr);
    sendsButton.setBounds(currentPresetLabel.getX()-32,currentPresetLabel.getY(),26,26);
    layoutSendPins();
    mixLockButton.setBounds(891, 66, 14, 14);

    presetFolderLabel.setBounds(28, 66, 252, 14);
    presetListLabel.setBounds(298, 66, 544, 14);
    presetFolderTree.setBounds(26, 82, 256, 168);
    presetList.setBounds(296, 82, 548, 168);
    presetSaveButton.setBounds(870, 85, 26, 26);
    presetSaveAsButton.setBounds(870, 130, 26, 26);
    presetOpenFolderButton.setBounds(870, 175, 26, 26);

    information.setBounds(25, 236, 676, 28);
    midiLearnButton.setBounds(790, 236, 26, 26);
    randomButton.setBounds(826, 236, 26, 26);
    sequencerButton.setBounds(presetBrowserOpen ? 855 : 862,
                              presetBrowserOpen ? 220 : 236,
                              46, 26);
    sequencerPowerButton.setBounds(2, 3, 16, 20);
    for (auto& panel : sequencerPanels)
        if (panel != nullptr) panel->setBounds(
            8, collapsedDesignHeight, designWidth - 16,
            expandedDesignHeight - collapsedDesignHeight - 8);

    if (midiLearnOverlay != nullptr)
    {
        midiLearnOverlay->setBounds(content.getLocalBounds());
        if (midiLearnOverlay->isVisible()) midiLearnOverlay->refresh();
    }

    if (zoomTrackingReady && isShowing() && ! presetBrowserOpen
        && getWidth() != observedEditorWidth)
    {
        const int scalePercent = juce::jlimit(
            75, 300, juce::roundToInt(
                100.0f * static_cast<float>(getWidth())
                    / static_cast<float>(designWidth)));
        information.setText(
            "ZOOM | " + juce::String(scalePercent) + "%",
            juce::dontSendNotification);
    }
    observedEditorWidth = getWidth();
}

void TransformAudioProcessorEditor::ReductionMeter::setReduction(float db)
{
    db = juce::jlimit(0.0f, maxReduction, db);
    if (std::abs(db - reduction) < 0.025f) return;
    reduction = db;
    repaint();
}

void TransformAudioProcessorEditor::ReductionMeter::paint(juce::Graphics& g)
{
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.setColour(templateTheme::ink(*this, knobLabelColour));
    constexpr int sideWidth = 93;
    constexpr int gap = 6;
    g.drawText("Gain Reduction", 0, 0, sideWidth - gap, getHeight(), juce::Justification::centredRight);
    const auto track = juce::Rectangle<float>(static_cast<float>(sideWidth), 6.0f,
        static_cast<float>(getWidth() - 2 * sideWidth), 7.0f);
    g.setColour(templateTheme::ink(*this, knobTrackColour));
    g.fillRoundedRectangle(track, 3.0f);
    if (reduction > 0.0f)
    {
        g.setColour(templateTheme::ink(*this, linkLedColour));
        g.fillRoundedRectangle(track.withWidth(track.getWidth() * reduction / maxReduction), 3.0f);
    }
    g.setColour(templateTheme::ink(*this, knobValueColour));
    g.drawText(juce::String(reduction > 0.05f ? -reduction : 0.0f, 1) + " dB",
        getWidth() - sideWidth + gap, 0, sideWidth - gap, getHeight(), juce::Justification::centredLeft);
}

void TransformAudioProcessorEditor::GrainDisplay::tick(TransformAudioProcessor& owner)
{
    const int previousActive = frame.activeCount;
    const bool hadMarks = visibleFrame.count != 0;
    if (owner.readGrainActivity(frame))
    {
        staleTicks = 0;
        if (frame.count > 0)
        {
            visibleFrame = frame;
            holdTicks = 12;
        }
        else if (holdTicks > 0 && --holdTicks == 0)
            visibleFrame.count = 0;
    }
    else if (staleTicks < 10 && ++staleTicks == 10)
    {
        frame.activeCount = 0;
        visibleFrame.count = 0;
        holdTicks = 0;
    }
    if (hadMarks || visibleFrame.count != 0 || previousActive != frame.activeCount) repaint();
    owner.requestGrainActivity();
}

void TransformAudioProcessorEditor::GrainDisplay::paint(juce::Graphics& g)
{
    const auto text = templateTheme::ink(*this, knobLabelColour);
    const auto grid = templateTheme::ink(*this, knobTrackColour);
    const auto& palette = templateTheme::getPalette(getLookAndFeel());
    const auto forward = templateTheme::colour(palette, templateTheme::grainForward);
    const auto reverse = templateTheme::colour(palette, templateTheme::grainReverse);
    g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
    g.setColour(text);
    g.drawText("GRAIN ACTIVITY", 0, 0, getWidth(), 12, juce::Justification::centred);
    const juce::Rectangle<float> plot(21.0f, 17.0f, static_cast<float>(getWidth() - 25), 76.0f);
    // Fixed logarithmic history: expands the recent region without hiding
    // older grains or making the grid jump when a new grain arrives.
    const auto historyX = [&plot](float ms)
    {
        return plot.getRight() - plot.getWidth() * std::log1p(juce::jlimit(0.0f, 12000.0f, ms) / 100.0f) / std::log1p(120.0f);
    };
    g.setFont(juce::Font(juce::FontOptions(8.0f)));
    for (int st : {-48, -24, 0, 24, 48})
    {
        const float y = plot.getCentreY() - st * plot.getHeight() / 96.0f;
        g.setColour(grid.withAlpha(st == 0 ? 1.0f : 0.55f));
        g.drawHorizontalLine(juce::roundToInt(y), plot.getX(), plot.getRight());
        g.setColour(text);
        g.drawText(juce::String(st), 0, juce::roundToInt(y) - 5, 18, 10, juce::Justification::centredRight);
    }
    for (float ms : {0.0f, 100.0f, 1000.0f, 12000.0f})
    {
        g.setColour(grid.withAlpha(0.55f));
        g.drawVerticalLine(juce::roundToInt(historyX(ms)), plot.getY(), plot.getBottom());
    }
    g.saveState();
    g.reduceClipRegion(plot.getSmallestIntegerContainer());
    for (int i = 0; i < visibleFrame.count; ++i)
    {
        const auto& grain = visibleFrame.grains[static_cast<std::size_t>(i)];
        const float width = juce::jlimit(8.0f, 32.0f, grain.lengthMs * 0.064f);
        const float x = juce::jlimit(plot.getX() + width * 0.5f, plot.getRight() - width * 0.5f, historyX(grain.delayMs));
        const float y = juce::jlimit(plot.getY() + 7.0f, plot.getBottom() - 4.0f, plot.getCentreY() - grain.pitch * plot.getHeight() / 96.0f);
        const auto colour = grain.reverse > 0.5f ? reverse : forward;
        juce::Path envelope;
        for (int j = 0; j <= 12; ++j)
        {
            const float t = j / 12.0f;
            const float h = (j == 0 || j == 12) ? 0.0f : std::pow(std::max(0.0f, std::sin(3.14159265f * t)), std::pow(10.0f, 1.0f - 2.0f * grain.shape));
            const float px = x - width * 0.5f + width * t;
            if (j == 0) envelope.startNewSubPath(px, y + 3.0f);
            else envelope.lineTo(px, y + 3.0f - h * 7.0f);
        }
        envelope.closeSubPath();
        g.setColour(colour.withAlpha((0.35f + 0.55f * juce::jlimit(0.0f, 1.0f, grain.amplitude)) * (0.45f + 0.55f * holdTicks / 12.0f)));
        g.fillPath(envelope);
        g.setColour(colour.withAlpha(0.5f + 0.5f * holdTicks / 12.0f));
        g.strokePath(envelope, juce::PathStrokeType(1.0f));
    }
    g.restoreState();
    g.setColour(text);
    g.drawText("12 s", 21, 94, 24, 10, juce::Justification::centredLeft);
    g.drawText("1 s", juce::roundToInt(historyX(1000.0f)) - 10, 94, 20, 10, juce::Justification::centred);
    g.drawText("Now", getWidth() - 35, 94, 31, 10, juce::Justification::centredRight);
    g.setColour(forward); g.drawText("FWD", 4, 111, 27, 11, juce::Justification::centredLeft);
    g.setColour(reverse); g.drawText("REV", 34, 111, 27, 11, juce::Justification::centredLeft);
    g.setColour(text); g.drawText(juce::String(frame.activeCount) + " ACTIVE", 62, 111, getWidth() - 65, 11, juce::Justification::centredRight);
}

void TransformAudioProcessorEditor::GrainBufferDisplay::tick(TransformAudioProcessor& p)
{
    using namespace transform::grain;
    p.requestGrainBufferGraph();
    BufferFrame next{};
    const auto now=juce::Time::getMillisecondCounter();
    bool changed=false;
    if(p.readGrainBufferGraph(next)&&next!=frame)
    {
        if(next[bufferStatus]>1.5f&&next[bufferCaptureGeneration]!=frame[bufferCaptureGeneration])
        {captureFlash=true;captureFlashStarted=now;}
        if(next[bufferStatus]<.5f)captureFlash=false;
        frame=next;changed=true;
    }
    if(captureFlash&&now-captureFlashStarted>=850u)
    {captureFlash=false;changed=true;}
    if(changed)repaint();
}
void TransformAudioProcessorEditor::GrainBufferDisplay::paint(juce::Graphics& g)
{
    using namespace transform::grain;
    const auto& palette=templateTheme::getPalette(getLookAndFeel());
    const auto ink=templateTheme::colour(palette,templateTheme::grainForward);
    const auto recordInk=templateTheme::colour(palette,templateTheme::grainReverse);
    const auto text=templateTheme::ink(*this,knobLabelColour);
    const auto outline=templateTheme::ink(*this,knobTrackColour);
    const auto rect=getLocalBounds().toFloat().reduced(1);
    g.setColour(templateTheme::ink(*this,juce::Colour(0xff10151b)));
    g.fillRoundedRectangle(rect,2.f);
    g.setColour(outline);g.drawRoundedRectangle(rect,2.f,1.f);
    g.setFont(juce::Font(juce::FontOptions(9.f,juce::Font::bold)));
    g.setColour(text);g.drawText("LIVE HISTORY",0,1,getWidth(),11,juce::Justification::centred);
    const int traceHeight=juce::jmax(1,(getHeight()-50)/2);
    const juce::Rectangle<float> live(5.f,14.f,static_cast<float>(getWidth()-10),static_cast<float>(traceHeight));
    const juce::Rectangle<float> selected(5.f,static_cast<float>(29+traceHeight),
        static_cast<float>(getWidth()-10),static_cast<float>(traceHeight));
    const auto drawTrace=[&](juce::Rectangle<float> area,int startIndex)
    {
        g.setColour(outline);
        g.drawHorizontalLine(juce::roundToInt(area.getCentreY()),area.getX(),area.getRight());
        juce::Path path;
        for(int i=0;i<bufferGraphBins;++i)
        {
            const float x=area.getX()+area.getWidth()*static_cast<float>(i)/static_cast<float>(bufferGraphBins-1);
            const float y=area.getCentreY()-std::clamp(frame[static_cast<std::size_t>(startIndex+i)],-1.f,1.f)*area.getHeight()*.46f;
            if(i==0)path.startNewSubPath(x,y);else path.lineTo(x,y);
        }
        g.setColour(ink);g.strokePath(path,juce::PathStrokeType(1.f));
    };
    const float lo=std::clamp(frame[selectionLeft],0.f,1.f),hi=std::clamp(frame[selectionRight],lo,1.f);
    g.setColour(ink.withAlpha(.17f));
    g.fillRect(live.getX()+lo*live.getWidth(),live.getY(),(hi-lo)*live.getWidth(),live.getHeight());
    drawTrace(live,0);
    g.setColour(recordInk);g.drawVerticalLine(juce::roundToInt(live.getRight()),live.getY(),live.getBottom());
    g.setColour(text);g.drawText("CAPTURED REGION",0,16+traceHeight,getWidth(),11,juce::Justification::centred);
    drawTrace(selected,bufferGraphBins);
    if(frame[bufferStatus]>1.5f)
    {
        g.setColour(recordInk);g.drawVerticalLine(juce::roundToInt(selected.getX()+selected.getWidth()*std::clamp(frame[recordPosition],0.f,1.f)),selected.getY(),selected.getBottom());
        g.setColour(ink.brighter(.35f));g.drawVerticalLine(juce::roundToInt(selected.getX()+selected.getWidth()*std::clamp(frame[scanPosition],0.f,1.f)),selected.getY(),selected.getBottom());
    }
    g.setColour(text);g.setFont(juce::Font(juce::FontOptions(9.f)));
    juce::String status;
    const auto duration=juce::String(frame[lengthMs]*.001f,2)+" s";
    if(frame[bufferStatus]<.5f)status="BUFFER OFF";
    else if(frame[captureProgress]>=0)
        status="CAPTURING "+juce::String(juce::roundToInt(frame[captureProgress]*100))+"%";
    else if(frame[bufferCaptureQueued]>.5f)status="WAITING FOR GRID";
    else if(frame[bufferCaptureWaiting]>.5f)
        status=frame[bufferStatus]>1.5f?"RECAPTURE PENDING":"WAITING FOR HISTORY";
    else if(frame[bufferStatus]<1.5f)status="WAITING FOR HISTORY";
    else if(captureFlash)
    {
        status="CAPTURED  "+duration;
        g.setColour(ink.brighter(.35f));
    }
    else if(frame[bufferScanStopped]>.5f)status="STOPPED  "+duration;
    else status=juce::String(frame[bufferHeld]>.5f?"HELD  ":"PLAYING  ")+duration;
    g.drawText(status,2,getHeight()-17,getWidth()-4,14,juce::Justification::centred,false);
}

void TransformAudioProcessorEditor::showWaveImport()
{
    if(waveChooserActive)return;
    const auto directory=TransformAudioProcessor::getDataDirectory().getChildFile("Wavetables");
    directory.createDirectory();
    waveChooserActive=true;
    if(componentThemeEditor!=nullptr) componentThemeEditor->setExternalDialogActive(true);
    waveFileChooser=std::make_unique<juce::FileChooser>("Import single-cycle waveform",directory,"*.wav",true,false,this);
    const auto safeThis=juce::Component::SafePointer<TransformAudioProcessorEditor>(this);
    waveFileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safeThis](const juce::FileChooser& chooser)
        {
            const auto file=chooser.getResult();
            juce::MessageManager::callAsync([safeThis,file]
            {
                if(auto* editor=safeThis.getComponent();editor!=nullptr && !editor->closingEditor)
                {
                    editor->waveChooserActive=false;
                    editor->waveFileChooser.reset();
                    if(file==juce::File())return;
                    const auto result=editor->processor.importUserWave(file);
                    editor->information.setText(result.wasOk()?"IMPORT WAVEFORM | "+file.getFileNameWithoutExtension()+" embedded in the current sound."
                        :"IMPORT WAVEFORM | "+result.getErrorMessage(),juce::dontSendNotification);
                    if(result.failed()) juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,"Import waveform",result.getErrorMessage(),"OK",editor);
                }
            });
        });
}

void TransformAudioProcessorEditor::WaveDisplay::tick(TransformAudioProcessor& p)
{
    p.requestWaveGraph();
    transform::wavetable::Frame next{};
    if(p.readWaveGraph(next) && next!=frame)
    {
        frame=next;
        repaint();
    }
}
void TransformAudioProcessorEditor::WavePageRail::paint(juce::Graphics& g)
{
    const juce::Font font(juce::FontOptions(dca::compactRadio::headingFontSize,juce::Font::bold));
    const juce::String caption=advancedPage?secondaryCaption:primaryCaption;
    const float y=static_cast<float>(getHeight())*.5f;
    // One continuous horizontal connector passes underneath both radio
    // rings and ends just before the fixed, left-aligned caption.
    g.setColour(templateTheme::ink(*this,knobTrackColour).brighter(.20f));
    g.drawLine(dca::compactRadio::centreX,y,static_cast<float>(captionX-3),y,1.0f);
    g.setColour(templateTheme::ink(*this,knobLabelColour));
    g.setFont(font);
    g.drawText(caption,getLocalBounds().withTrimmedLeft(captionX),
               juce::Justification::centredLeft,false);
}

void TransformAudioProcessorEditor::WaveDisplay::paint(juce::Graphics& g)
{
    using namespace transform::wavetable;
    const auto area=getLocalBounds().toFloat().reduced(1);
    g.setColour(templateTheme::ink(*this,juce::Colour(0xff10151b)));
    g.fillRoundedRectangle(area,2);
    g.setColour(templateTheme::ink(*this,knobTrackColour));
    g.drawRoundedRectangle(area,2,1);
    auto inner=area.reduced(4);
    auto scopeArea=inner.removeFromTop(inner.getHeight()*.5f);
    g.drawHorizontalLine(juce::roundToInt(scopeArea.getCentreY()),scopeArea.getX(),scopeArea.getRight());
    float peak=.05f;
    for(int i=0;i<graphSize;++i)peak=std::max(peak,std::abs(frame[static_cast<std::size_t>(i)]));
    juce::Path path;
    for(int i=0;i<graphSize;++i)
    {
        const float x=scopeArea.getX()+scopeArea.getWidth()*static_cast<float>(i)/(graphSize-1);
        const float y=scopeArea.getCentreY()-frame[static_cast<std::size_t>(i)]/peak*scopeArea.getHeight()*.44f;
        if(i==0)path.startNewSubPath(x,y);else path.lineTo(x,y);
    }
    const auto& palette=templateTheme::getPalette(getLookAndFeel());
    g.setColour(templateTheme::colour(palette,templateTheme::wavetableWave));
    g.strokePath(path,juce::PathStrokeType(1.0f));
    inner.removeFromTop(3);
    g.setColour(templateTheme::colour(palette,templateTheme::wavetableFft));
    const float width=inner.getWidth()/partials;
    for(int i=0;i<partials;++i)
    {
        const float db=20.0f*std::log10(std::max(frame[static_cast<std::size_t>(graphSize+i)],1.e-6f));
        const float height=inner.getHeight()*juce::jlimit(0.0f,1.0f,(db+72.0f)/72.0f);
        g.fillRect(inner.getX()+static_cast<float>(i)*width,inner.getBottom()-height,width*.82f,height);
    }
}

void TransformAudioProcessorEditor::SpectralDisplay::tick(TransformAudioProcessor& p)
{
    p.requestSpectrum();
    p.readSpectrum(input,output);
    repaint();
}
void TransformAudioProcessorEditor::SpectralDisplay::paint(juce::Graphics& g)
{
    const auto& palette=templateTheme::getPalette(getLookAndFeel());
    const auto inputColour=templateTheme::colour(palette,templateTheme::spectralInput).withAlpha(.42f);
    const auto outputColour=templateTheme::colour(palette,templateTheme::spectralOutput);
    const auto area=getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(templateTheme::ink(*this,juce::Colour(0xff10151b)));
    g.fillRoundedRectangle(area,2.0f);
    g.setColour(templateTheme::ink(*this,knobTrackColour));
    g.drawRoundedRectangle(area,2.0f,1.0f);
    const auto graph=area.reduced(3.0f).withTrimmedBottom(10.0f);
    const float w=graph.getWidth()/static_cast<float>(input.size());
    const auto height=[&](float value)
    {
        const float level=20.0f*std::log10(std::max(value,1.0e-6f));
        return graph.getHeight()*juce::jlimit(0.0f,1.0f,(level+80.0f)/80.0f);
    };
    for(std::size_t i=0;i<input.size();++i)
    {
        const float x=graph.getX()+static_cast<float>(i)*w;
        const float h=height(input[i]), selected=height(output[i]);
        g.setColour(inputColour);
        g.fillRect(x,graph.getBottom()-h,w,h);
        g.setColour(outputColour);
        g.fillRect(x,graph.getBottom()-selected,w,selected);
    }
    g.setColour(templateTheme::ink(*this,knobValueColour));
    g.setFont(juce::Font(juce::FontOptions(8.0f,juce::Font::plain)));
    g.drawText("IN / RESYNTH",getLocalBounds().removeFromBottom(11),juce::Justification::centred);
}
void TransformAudioProcessorEditor::timerCallback()
{
    restoreLowerPanelView();
    if(currentFxOrder()!=fxOrderShown)
    {
        cancelFxOrderDrag();
        layoutFxSelectors();
        repaint();
    }
    if(!isShowing()) cancelFxOrderDrag();
    processor.serviceComponentTheme();
    if (observedThemeRevision != processor.componentThemeRevision())
    {
        refreshComponentTheme();
        if (componentThemeEditor != nullptr) componentThemeEditor->refresh(true);
    }
    if (grainDisplay.isShowing()) grainDisplay.tick(processor);
    if (grainBufferDisplay.isShowing()) grainBufferDisplay.tick(processor);
    if(spectralDisplay.isShowing()) spectralDisplay.tick(processor);
    if(waveDisplay.isShowing())
    {
        waveDisplay.tick(processor);
        const auto name=processor.getUserWaveName();
        if(name!=shownWaveName)
        {
            shownWaveName=name;
            waveSelector.setTooltip(name.isEmpty()?"Select a factory waveform or the embedded user wave.":"Select waveform. Embedded user wave: "+name);
        }
    }
    if (componentThemeEditor != nullptr) componentThemeEditor->setExternalDialogActive(presetChooserActive || waveChooserActive || presetOverwriteWindow != nullptr || presetDeleteWindow != nullptr || presetFolderNameWindow != nullptr || (sequencerPanel != nullptr && sequencerPanel->isSequenceChooserActive()));
    if(displayedSendPins!=processor.getSendPins()) refreshSendPins();
    if (midiLearnOverlay != nullptr && midiLearnOverlay->isVisible()) midiLearnOverlay->refresh();
    if (deEssMeter.isVisible()) deEssMeter.setReduction(processor.getDeEssReductionDb());
    if (channelMeter.isVisible()) channelMeter.setReduction(processor.getChannelReductionDb());
    const auto speechRevision=processor.getSpeakTextRevision();
    if(speechRevision!=displayedSpeakRevision)
    {
        const auto speech=processor.getSpeakText();
        if(speakText.getText()!=speech)speakText.setText(speech,false);
        displayedSpeakRevision=speechRevision;
    }
    const bool leftKeyDown = isShowing() && !speakText.hasKeyboardFocus(true)
        && juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::leftKey);
    const bool rightKeyDown = isShowing() && !speakText.hasKeyboardFocus(true)
        && juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::rightKey);
    if (leftKeyDown && ! previousPresetKeyDown)
        stepPreset(-1);
    if (rightKeyDown && ! nextPresetKeyDown)
        stepPreset(1);
    previousPresetKeyDown = leftKeyDown;
    nextPresetKeyDown = rightKeyDown;

    if (selectedModule != static_cast<int>(transform::modules::Id::tune))
        updateTunerDisplay();
    updateModuleStatus();
    updateSequencerTargetHighlights();
    if (sequencerOpen && sequencerPanel != nullptr)
        sequencerPanel->timerTick();
    updateAnimatedParameterDisplays();

    const auto processorPresetFile = processor.getCurrentPresetFile();
    if (processorPresetFile != currentPresetFile)
    {
        const auto root = TransformAudioProcessor::getPresetsDirectory();
        const auto parent = processorPresetFile.getParentDirectory();
        if (processorPresetFile != juce::File()
            && (parent == root || parent.isAChildOf(root)))
        {
            currentPresetFile = processorPresetFile;
            selectedPresetFolder = parent;
        }
        else
            currentPresetFile = juce::File();
        if (presetBrowserOpen)
            rebuildPresetFolderTree();
        else
            updatePresetNavigationDisplay();
    }

    // Host project restoration can occur while this editor is already open.
    const int currentZoom = juce::roundToInt(100.0f * getWidth() / designWidth);
    if (processor.getEditorZoomPercent() != currentZoom)
        setZoomPercent(processor.getEditorZoomPercent());
    const double currentTheme = themeDial != nullptr
        ? themeDial->slider.getValue() : 50.0;
    if (std::abs(currentTheme - observedThemeValue) > 0.0001)
    {
        observedThemeValue = currentTheme;
        stableSettingsTicks = 0;
        settingsDirty = true;
    }
    else if (settingsDirty && ++stableSettingsTicks >= 5)
    {
        saveInterfaceSettings();
        stableSettingsTicks = 0;
        settingsDirty = false;
    }
}

void TransformAudioProcessorEditor::saveInterfaceSettings(
    bool setZoomDefault, std::optional<bool> animateOverride) const
{
    const auto directory = TransformAudioProcessor::getSettingsDirectory();
    if (! directory.isDirectory() && directory.createDirectory().failed())
        return;
    // Preserve the last explicit ANIMATE selection across unrelated GUI
    // saves, including closing an older open editor with a different state.
    const auto storedSettings = loadInterfaceSettings();
    const bool animate = animateOverride.value_or(storedSettings.sequencerAnimate);
    // Other GUI preference writes must never change the default zoom.
    const int scalePercent = setZoomDefault ? processor.getEditorZoomPercent()
                                           : storedSettings.scalePercent;
    const double themePercent = processor.componentPalette().themePercent.value_or(50.0);
    juce::String text;
    text << "; Transform interface settings\r\n"
         << "[GUI]\r\n"
         << "ScalePercent=" << scalePercent << "\r\n"
         << "ThemePercent=" << juce::String(themePercent, 1) << "\r\n"
         << "SequencerOpen=" << (sequencerOpen ? 1 : 0) << "\r\n"
         << "SequencerAnimate=" << (animate ? 1 : 0) << "\r\n";
    directory.getChildFile("Settings.ini").replaceWithText(text);
}



