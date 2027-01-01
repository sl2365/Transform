#pragma once

#include "PluginProcessor.h"
#include "CentreDetentedSlider.h"
#include "SortedChoiceAttachment.h"
#include "ComponentThemeEditor.h"
#include "CompactRadioStyle.h"
#include <cmath>
#include <functional>

class TransformAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                       public juce::DragAndDropContainer,
                                       private juce::Timer,
                                       private juce::ListBoxModel
{
public:
    explicit TransformAudioProcessorEditor(TransformAudioProcessor&);
    ~TransformAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    using SliderAttachment =
        juce::AudioProcessorValueTreeState::SliderAttachment;

    using DetentedSlider = dca::CentreDetentedSlider;

    class SteppedComboBox final : public juce::ComboBox
    {
    public:
        void mouseWheelMove(const juce::MouseEvent&,
                            const juce::MouseWheelDetails& wheel) override
        {
            if (! isEnabled() || isPopupActive() || getNumItems() <= 0
                || wheel.isInertial || std::abs(wheel.deltaY) < 0.0001f)
                return;
            const int direction = wheel.deltaY > 0.0f ? -1 : 1;
            const auto now = juce::Time::getMillisecondCounter();
            if (direction == lastWheelDirection
                && now - lastWheelTimeMs < 100u)
                return;
            lastWheelDirection = direction;
            lastWheelTimeMs = now;
            const int current = getSelectedItemIndex();
            const int next = current < 0
                ? (direction > 0 ? 0 : getNumItems() - 1)
                : juce::jlimit(0, getNumItems() - 1, current + direction);
            if (next != current)
                setSelectedItemIndex(next, juce::sendNotificationSync);
        }
    private:
        juce::uint32 lastWheelTimeMs = 0;
        int lastWheelDirection = 0;
    };

    // A real button with no painted chrome: only the existing logo is visible.
    class ZoomHitButton final : public juce::Button
    {
    public:
        ZoomHitButton() : juce::Button("Zoom") {}
    private:
        void paintButton(juce::Graphics&, bool, bool) override {}
    };

    class PresetDisplayLabel final : public juce::Label
    {
    public:
        std::function<void(int)> onStep;
        std::function<void()> onShowMenu;
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseWheelMove(const juce::MouseEvent&,
                            const juce::MouseWheelDetails&) override;
    private:
        juce::uint32 lastWheelTimeMs = 0;
        int lastWheelDirection = 0;
    };

    class PresetListBox final : public juce::ListBox
    {
    public:
        using juce::ListBox::ListBox;
        std::function<bool(int)> onHorizontalStep;
        bool keyPressed(const juce::KeyPress& key) override
        {
            int direction = 0;
            if (key.getKeyCode() == juce::KeyPress::leftKey)
                direction = -1;
            else if (key.getKeyCode() == juce::KeyPress::rightKey)
                direction = 1;
            if (direction != 0 && onHorizontalStep != nullptr
                && onHorizontalStep(direction))
                return true;
            return juce::ListBox::keyPressed(key);
        }
    };

    class ParameterDragLabel final : public juce::Label
    {
    public:
        std::function<juce::String()> parameterIdProvider;
        bool dragHandleOnly = false;
        bool dragHandleRight = false;
        bool fixedCaptionWidth = false;
        float nativeMarkerGap = 0.f;
        float nativeCaptionCentreX = -1.0f; // optional measured BUFFER heading centre
        void refreshThemeColour();
        void setTargetAppearance(bool assigned, juce::Colour accent);
        void paint(juce::Graphics&) override;
        void mouseDrag(const juce::MouseEvent&) override;
    private:
        bool targetAssigned = false;
        juce::Colour targetAccent { 0xff34d6c6 };
    };

    struct Dial
    {
        DetentedSlider slider;
        ParameterDragLabel label;
        std::unique_ptr<SliderAttachment> attachment;
        juce::String help;
        juce::String parameterId;
    };

    class MidiLearnOverlay;
    class SequencerPanel;
    class FolderTreeItem;
    class LookAndFeel final : public juce::LookAndFeel_V4, public templateTheme::PaletteProvider
    {
    public:
        explicit LookAndFeel(bool compactPopupFont = false, bool zoomPopup = false);
        void getIdealPopupMenuSectionHeaderSizeWithOptions(const juce::String&, int, int&, int&, const juce::PopupMenu::Options&) override;
        void drawPopupMenuSectionHeader(juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;
        void setThemePalette(const templateTheme::Palette& palette);
        const templateTheme::Palette& getThemePalette() const noexcept override { return *componentPalette; }
        juce::Label* createSliderTextBox(juce::Slider&) override;
        juce::Font getPopupMenuFont() override;
        void drawLabel(juce::Graphics&, juce::Label&) override;
        void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
        void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
        void drawComboBoxTextWhenNothingSelected(juce::Graphics&, juce::ComboBox&, juce::Label&) override;
        juce::Font getComboBoxFont(juce::ComboBox&) override;
        void drawRotarySlider(juce::Graphics&, int, int, int, int,
                              float, float, float, juce::Slider&) override;
        void drawLinearSlider(juce::Graphics&, int, int, int, int,
                              float, float, float,
                              juce::Slider::SliderStyle,
                              juce::Slider&) override;
        void drawToggleButton(juce::Graphics&, juce::ToggleButton&,
                              bool, bool) override;
        void drawPopupMenuItem(juce::Graphics&,
                               const juce::Rectangle<int>&,
                               bool, bool, bool, bool, bool,
                               const juce::String&, const juce::String&,
                               const juce::Drawable*,
                               const juce::Colour*) override;
        void drawPopupMenuBackground(juce::Graphics&, int, int) override;
        juce::PopupMenu::Options getOptionsForComboBoxPopupMenu(
            juce::ComboBox&, juce::Label&) override;
        void setPopupBorderColour(juce::Colour colour)
        {
            popupBorderColour = colour;
        }
        void setPopupBorderColourProvider(std::function<juce::Colour()> provider)
        {
            popupBorderColourProvider = std::move(provider);
        }
        juce::Colour getPopupBorderColour() const
        {
            return popupBorderColourProvider ? popupBorderColourProvider() : popupBorderColour;
        }
    private:
        templateTheme::Palette initialPalette = templateTheme::factoryPalette();
        const templateTheme::Palette* componentPalette = &initialPalette;
        juce::Colour popupBorderColour;
        std::function<juce::Colour()> popupBorderColourProvider;
        bool useCompactPopupFont = false;
        bool useZoomPopup = false;
    };

    TransformAudioProcessor& processor;
    // Declared before all child controls: the sequencer borrows this image
    // and is destroyed before the editor releases it.
    const juce::Image backgroundImage;
    LookAndFeel lookAndFeel;
    LookAndFeel zoomLookAndFeel { false, true };
    juce::Component content;
    std::vector<std::unique_ptr<Dial>> dials;
    Dial* mixDial = nullptr;
    Dial* outputDial = nullptr;
    Dial* themeDial = nullptr;
    Dial* browserMixDial = nullptr;
    Dial* pitchSemitonesDial = nullptr;
    Dial* pitchFineDial = nullptr;
    Dial* pitchFormantDial = nullptr;
    std::array<Dial*, 6> pitchExtraDials {};
    juce::Label pitchAlgorithmLabel;
    std::array<dca::compactRadio::LedLabelToggle, 7> pitchAlgorithmButtons;
    std::unique_ptr<juce::ParameterAttachment> pitchAlgorithmAttachment;
    std::array<std::array<Dial*, transform::harmony::controlsPerVoice>,
               transform::harmony::voiceCount> harmonyDials {};
    std::array<dca::compactRadio::LedLabelToggle, transform::harmony::voiceCount> harmonyVoicePower;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, transform::harmony::voiceCount> harmonyVoiceAttachments;
    juce::Label harmonyModeLabel;
    std::array<dca::compactRadio::LedLabelToggle, 3> harmonyModeButtons;
    std::unique_ptr<juce::ParameterAttachment> harmonyModeAttachment;
    std::array<Dial*, 9> freqDials {};
    juce::Label freqModeLabel;
    std::array<dca::compactRadio::LedLabelToggle, 4> freqModeButtons;
    dca::compactRadio::LedLabelToggle freqSyncButton, freqRelativeButton;
    Dial* freqRelativeDial = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freqRelativeAttachment;
    Dial* freqDivisionDial = nullptr;
    std::unique_ptr<juce::ParameterAttachment> freqModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freqSyncAttachment;
    // Shared linked page selector: unchanged Wavetable geometry and native font.
    class WavePageRail final : public juce::Component
    {
    public:
        explicit WavePageRail(const char* secondary="ADVANCED",const char* primary="MAIN") : secondaryCaption(secondary),primaryCaption(primary) {}
        static constexpr int radioPitch=18, captionX=49;
        void setPage(bool advanced)
        {
            if(advancedPage!=advanced){advancedPage=advanced;repaint();}
        }
        void paint(juce::Graphics&) override;
    private:
        juce::String secondaryCaption,primaryCaption;
        bool advancedPage=false;
    };
    // The leading :: is a dedicated drag handle. Leave the normal button
    // body to JUCE, especially HOLD's existing momentary mouse-down action.
    class BufferTargetButton final : public juce::ToggleButton
    {
    public:
        juce::String sequencerDragId;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void setSequencerAppearance(int bank, juce::Colour accent, std::optional<float> animated);
    private:
        bool dragGesture = false;
    };
    std::array<BufferTargetButton,2> grainBufferSwitches;
    juce::ToggleButton grainHoldModeButton;
    std::unique_ptr<juce::ParameterAttachment> grainHoldModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bufferLoopAttachment;
    std::array<Dial*,transform::buffer::info.size()> bufferDials{};
    std::unique_ptr<juce::ParameterAttachment> grainHoldAttachment;
    bool grainHoldPressed=false, grainHoldDown=false, grainHoldMomentaryGesture=false;
    bool updatingGrainHoldControls=false;
    dca::compactRadio::LedLabelToggle grainLengthSyncButton;
    juce::Label grainLengthSyncLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> grainLengthSyncAttachment;
    std::array<juce::Label,2> grainBufferModeLabels;
    std::array<dca::compactRadio::LedLabelToggle,3> grainDirectionButtons, grainTriggerButtons;
    std::array<std::unique_ptr<juce::ParameterAttachment>,2> grainModeAttachments;
    BufferTargetButton grainCaptureButton;
    class SpeechTextEditor final : public juce::TextEditor
    {
    public:
        std::function<void()> onSpeak;
        bool keyPressed(const juce::KeyPress& key) override
        {
            if(key.getKeyCode()==juce::KeyPress::returnKey)
            {
                if(key.getModifiers().isShiftDown()||key.getModifiers().isCtrlDown())
                    insertTextAtCaret("\n");
                else if(onSpeak) onSpeak();
                return true;
            }
            return juce::TextEditor::keyPressed(key);
        }
    };
    SpeechTextEditor speakText;
    BufferTargetButton speakTriggerButton;
    std::array<Dial*,transform::speak::count> speakDials{};
    std::array<Dial*,transform::modules::count> sendDials{};
    std::array<Dial*,transform::sendPins::count> pinnedSendDials{};
    std::array<dca::compactRadio::LedLabelToggle,transform::sendPins::count> sendPinButtons{};
    transform::sendPins::Packed displayedSendPins=0;
    void createSendPins();
    void refreshSendPins();
    void layoutSendPins();
    void updateSendAppearance();
    std::array<dca::compactRadio::LedLabelToggle,2> speakInputButtons,speakModeButtons;
    std::array<std::unique_ptr<juce::ParameterAttachment>,2> speakModeAttachments;
    unsigned displayedSpeakRevision=0;
    class GrainBufferDisplay final : public juce::Component
    {
    public:
        void tick(TransformAudioProcessor&);
        void paint(juce::Graphics&) override;
    private:
        transform::grain::BufferFrame frame{};
        std::uint32_t captureFlashStarted=0;
        bool captureFlash=false;
    } grainBufferDisplay;
    void updateGrainVisibility();
    std::array<Dial*, transform::grain::info.size()> grainDials {};
    dca::compactRadio::LedLabelToggle grainSyncButton;
    juce::Label grainSyncLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> grainSyncAttachment;
    class GrainDisplay final : public juce::Component
    {
    public:
        void tick(TransformAudioProcessor&);
        void paint(juce::Graphics&) override;
    private:
        transform::grain::Activity frame;
        int staleTicks = 0, holdTicks = 0;
        transform::grain::Activity visibleFrame;
    } grainDisplay;
    std::array<Dial*, 12> freezeDials {};
    juce::Label freezeVoiceModeLabel;
    std::array<dca::compactRadio::LedLabelToggle, transform::freeze::voiceModeNames.size()> freezeVoiceModeButtons;
    std::unique_ptr<juce::ParameterAttachment> freezeVoiceModeAttachment;
    juce::Label freezeAlgorithmLabel;
    std::array<dca::compactRadio::LedLabelToggle, transform::freeze::algorithmNames.size()> freezeAlgorithmButtons;
    std::unique_ptr<juce::ParameterAttachment> freezeAlgorithmAttachment;
    juce::Label freezeModeLabel, freezeDirectionLabel;
    std::array<dca::compactRadio::LedLabelToggle, transform::freeze::modeNames.size()> freezeModeButtons;
    std::array<dca::compactRadio::LedLabelToggle, transform::freeze::directionNames.size()> freezeDirectionButtons;
    std::unique_ptr<juce::ParameterAttachment> freezeModeAttachment, freezeDirectionAttachment;
    std::array<Dial*, transform::creative::spectralInfo.size()> spectralDials {};
    std::array<Dial*, transform::creative::talkInfo.size()> talkDials {};
    dca::compactRadio::LedLabelToggle spectralSyncButton, talkSyncButton;
    juce::Label spectralSyncLabel, talkSyncLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> spectralSyncAttachment, talkSyncAttachment;
    class SpectralDisplay final : public juce::Component
    {
    public:
        void tick(TransformAudioProcessor&);
        void paint(juce::Graphics&) override;
    private:
        transform::creative::Spectrum input{}, output{};
    } spectralDisplay;
    std::array<Dial*, transform::wavetable::info.size()> waveDials {};
    dca::compactRadio::LedLabelToggle waveSyncButton;
    WavePageRail wavePageRail;
    std::array<dca::compactRadio::LedLabelToggle,2> wavePageButtons;
    juce::Label waveSyncLabel;
    ParameterDragLabel waveSelectorLabel;
    // Use the same guarded single-step wheel handler as TUNE and SEQ.
    SteppedComboBox waveSelector;
    ParameterDragLabel waveCarrierLabel;
    std::array<dca::compactRadio::LedLabelToggle,transform::wavetable::carrierNames.size()> waveCarrierButtons;
    juce::ToggleButton waveImportButton {"IMPORT"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> waveSyncAttachment;
    std::unique_ptr<dca::SortedChoiceAttachment> waveSelectorAttachment;
    std::unique_ptr<juce::ParameterAttachment> waveCarrierAttachment;
    std::unique_ptr<juce::FileChooser> waveFileChooser;
    bool waveChooserActive=false;
    juce::String shownWaveName;
    class WaveDisplay final : public juce::Component
    {
    public:
        void tick(TransformAudioProcessor&);
        void paint(juce::Graphics&) override;
    private:
        transform::wavetable::Frame frame{};
    } waveDisplay;
    void showWaveImport();
    void updateCreativeVisibility();
    bool spectralPanelShown=false;
    std::array<Dial*, 9> morphDials {};
    juce::Label morphModeLabel;
    std::array<dca::compactRadio::LedLabelToggle, transform::morph::modeNames.size()> morphModeButtons;
    std::unique_ptr<juce::ParameterAttachment> morphModeAttachment;
    std::array<Dial*, 16> vocoderDials {};
    Dial* vocoderBandsDial = nullptr;
    juce::Label vocoderCarrierLabel;
    std::array<dca::compactRadio::LedLabelToggle, transform::vocoder::carrierNames.size()> vocoderCarrierButtons;
    std::unique_ptr<juce::ParameterAttachment> vocoderCarrierAttachment;
    std::array<Dial*, 7> deEssDials {};
    std::array<Dial*, 12> channelDials {};
    juce::Label deEssModeLabel, deEssMonitorLabel;
    std::array<dca::compactRadio::LedLabelToggle, transform::deess::modeNames.size()> deEssModeButtons;
    std::array<dca::compactRadio::LedLabelToggle, transform::deess::monitorNames.size()> deEssMonitorButtons;
    std::unique_ptr<juce::ParameterAttachment> deEssModeAttachment, deEssMonitorAttachment;
    class ReductionMeter final : public juce::Component
    {
    public:
        explicit ReductionMeter(float maximum = 24.0f) : maxReduction(maximum) {}
        void setReduction(float db);
        void paint(juce::Graphics&) override;
    private:
        float reduction = 0.0f;
        const float maxReduction;
    };
    ReductionMeter deEssMeter;
    ReductionMeter channelMeter { 48.0f };
    Dial* tuneKeyDial = nullptr;
    Dial* tuneAmountDial = nullptr;
    Dial* tuneSpeedDial = nullptr;
    Dial* tuneToleranceDial = nullptr;
    Dial* tuneVibratoDial = nullptr;
    Dial* tuneReferenceDial = nullptr;
    std::array<juce::ToggleButton, 12> tuneCustomButtons;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 12> tuneCustomAttachments;
    juce::Label tuneScaleLabel;
    SteppedComboBox tuneScaleBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tuneScaleAttachment;
    std::unique_ptr<juce::Drawable> logoDrawable;
    juce::Label versionLabel;
    ZoomHitButton logoHitArea;
    bool zoomMenuOpen = false;
    class FxSelectorButton final : public juce::ToggleButton
    {
    public:
        std::function<void(const juce::MouseEvent&, bool)> onOrderDrag;
        std::function<void(const juce::MouseEvent&)> onOrderDrop;
        void mouseDown(const juce::MouseEvent& event) override
        {
            if (onOrderDrag == nullptr) { juce::ToggleButton::mouseDown(event); return; }
            held = isEnabled() && event.mods.isLeftButtonDown();
            dragged = false;
            if (held) setState(juce::Button::buttonDown);
        }
        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (onOrderDrag == nullptr) { juce::ToggleButton::mouseDrag(event); return; }
            if (!held || (!dragged && event.getDistanceFromDragStart() < 4)) return;
            const bool firstMove = !dragged;
            dragged = true;
            onOrderDrag(event, firstMove);
        }
        void mouseUp(const juce::MouseEvent& event) override
        {
            if (onOrderDrag == nullptr) { juce::ToggleButton::mouseUp(event); return; }
            const bool wasHeld = held, wasDragged = dragged;
            held = dragged = false;
            const bool inside = getLocalBounds().contains(event.getPosition());
            setState(inside ? juce::Button::buttonOver : juce::Button::buttonNormal);
            if (!wasHeld) return;
            if (wasDragged)
            {
                if (onOrderDrop != nullptr) onOrderDrop(event);
            }
            else if (inside && isEnabled()) triggerClick();
        }
    private:
        bool held = false, dragged = false;
    };
    std::array<FxSelectorButton, transform::modules::count> moduleTabs;
    class FxGroupLink final : public juce::Component
    {
    public:
        void paint(juce::Graphics&) override;
    };
    std::array<FxGroupLink,2> fxLeadLinks;
    // 12 equal native-font buttons; retain the 5 px gap.
    static constexpr int fxSelectorStart=22, fxSelectorWidth=63, fxSelectorPitch=68;
    static juce::Rectangle<int> fxSelectorSlot(int slot) noexcept
    { return {fxSelectorStart+slot*fxSelectorPitch,65,fxSelectorWidth,24}; }
    static juce::Rectangle<int> fxStageSlot(int choice,int slot) noexcept;
    int currentFxOrder() const noexcept;
    void layoutFxSelectors();
    void moveFxOrderDrag(const juce::MouseEvent&,transform::modules::FxStage,bool);
    void finishFxOrderDrag(const juce::MouseEvent&);
    void cancelFxOrderDrag();
    int fxOrderShown=-1,fxDragChoice=-1,fxDragFrom=-1,fxDragTo=-1;
    juce::Point<int> fxDragPoint;
    juce::Image fxDragImage;
    class SequencerPowerToggle : public juce::ToggleButton
    {
    public:
        juce::String sequencerDragId;
        SequencerPowerToggle() { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
        bool hitTest(int x,int y) override
        {
            const auto delta=juce::Point<float>(static_cast<float>(x),static_cast<float>(y))-getLocalBounds().toFloat().getCentre();
            const auto radius=0.5f*static_cast<float>(getProperties().getWithDefault("ledDiameter",8.0f));
            return delta.x*delta.x+delta.y*delta.y<=radius*radius;
        }
        void mouseDown(const juce::MouseEvent& event) override
        {
            held=isEnabled()&&event.mods.isLeftButtonDown(); dragged=false;
            if(held) setState(juce::Button::buttonDown);
        }
        void mouseDrag(const juce::MouseEvent& event) override
        {
            if(!held||dragged||event.getDistanceFromDragStart()<4||sequencerDragId.isEmpty()) return;
            if(auto* container=juce::DragAndDropContainer::findParentDragContainerFor(this))
                if(!container->isDragAndDropActive())
                {
                    dragged=true;
                    container->startDragging(juce::var(juce::String("transform-sequencer-target:")+sequencerDragId),this);
                }
        }
        void mouseUp(const juce::MouseEvent& event) override
        {
            const bool click=held&&!dragged&&hitTest(event.x,event.y);
            held=dragged=false;
            setState(juce::Button::buttonNormal);
            if(click) triggerClick();
        }
    private:
        bool held=false,dragged=false;
    };
    std::array<SequencerPowerToggle, transform::modules::count> modulePower;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>,
               transform::modules::count> moduleAttachments;
    class TunerDisplay final : public juce::Component
    {
    public:
        void setReading(float hz, bool enabled, bool masterPower, int targetNote, float referenceHz);
        void paint(juce::Graphics&) override;
    private:
        float frequency = 0.0f;
        float reference = 440.0f;
        int targetMidi = -1;
        bool tuningEnabled = false;
        bool masterEnabled = true;
    } tunerDisplay;
    std::uint32_t lastTuneRevision = 0;
    int staleTuneTicks = 10;
    void updateModuleEditorVisibility();
    void updateTunerDisplay();
    int selectedModule = 0;
    // Keep the larger paint bounds for the glow, but only the visible power
    // circle is interactive. Use the same diameter property as the renderer.
    class BypassToggle final : public SequencerPowerToggle
    {
    public:
        bool hitTest(int x, int y) override
        {
            if (!juce::ToggleButton::hitTest(x, y))
                return false;
            const auto centre = getLocalBounds().toFloat().getCentre();
            const float radius = 0.5f * static_cast<float>(
                getProperties().getWithDefault("ledDiameter", 24.0f));
            const float dx = static_cast<float>(x) - centre.x;
            const float dy = static_cast<float>(y) - centre.y;
            return dx * dx + dy * dy <= radius * radius;
        }
    };
    BypassToggle bypassButton;
    std::unique_ptr<juce::ParameterAttachment> bypassAttachment;
    juce::ToggleButton mixLockButton;
    juce::ToggleButton presetBrowserButton;
    juce::ToggleButton sendsButton;
    juce::ToggleButton componentThemeButton;
    std::unique_ptr<templateTheme::ComponentThemeEditor> componentThemeEditor;
    bool presetChooserActive = false;
    void refreshComponentTheme();
    juce::ToggleButton previousPresetButton;
    juce::ToggleButton nextPresetButton;
    PresetDisplayLabel currentPresetLabel;
    juce::TreeView presetFolderTree;
    PresetListBox presetList { "Preset list", this };
    juce::Label presetFolderLabel;
    juce::Label presetListLabel;
    juce::ToggleButton presetSaveButton;
    juce::ToggleButton presetSaveAsButton;
    juce::ToggleButton presetOpenFolderButton;
    juce::ToggleButton midiLearnButton;
    juce::ToggleButton randomButton { "!!!" };
    juce::ToggleButton sequencerButton { "SEQ" };
    juce::ToggleButton sequencerPowerButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> sequencerPowerAttachment;

    std::array<std::unique_ptr<SequencerPanel>, transform::sequencer::bankCount> sequencerPanels;
    SequencerPanel* sequencerPanel = nullptr;
    std::unique_ptr<FolderTreeItem> presetFolderRoot;
    std::unique_ptr<juce::FileChooser> presetFileChooser;
    std::unique_ptr<juce::AlertWindow> presetFolderNameWindow;
    std::unique_ptr<juce::AlertWindow> presetOverwriteWindow;
    std::unique_ptr<juce::AlertWindow> presetDeleteWindow;
    bool closingEditor = false;
    juce::Array<juce::File> visiblePresetFiles;
    juce::File selectedPresetFolder;
    juce::File currentPresetFile;
    juce::File copiedPresetFile;
    juce::StringArray favouritePresetPaths;
    juce::Label information;
    std::unique_ptr<MidiLearnOverlay> midiLearnOverlay;
    void setMidiLearnOpen(bool);

    static constexpr int designWidth = 926;
    static constexpr int collapsedDesignHeight = 276;
    static constexpr int expandedDesignHeight = 530;
    int activeDesignHeight() const noexcept
    {
        return sequencerOpen ? expandedDesignHeight : collapsedDesignHeight;
    }

    Dial* addDial(const char*, const char*, const char*,
                  bool attachToParameter = true);
    bool restoreDialFromSavedState(Dial&);
    void selectModule(int);
    void randomiseSelectedModule();
    void updateModuleStatus();
    juce::Colour filterAccent(int filterIndex) const;
    juce::Colour colourBarColour() const;
    void paintPanelSurround(juce::Graphics&, juce::Rectangle<float>, float globalY) const;
    void setPresetBrowserOpen(bool);
    void setSendsOpen(bool);
    void updatePresetBrowserVisibility();
    void rebuildPresetFolderTree();
    void selectPresetFolder(const juce::File&);
    void selectFavouritePresets();
    void refreshPresetList();
    void updatePresetNavigationDisplay();
    void setSequencerOpen(bool);
    void storeLowerPanelState();
    void restoreLowerPanelView();
    bool envelopeViewSelected=false;
    int selectedSequencerBank=0;
    void showZoomMenu();
    void setZoomPercent(int);
    void updateZoomLimits();
    void updateSequencerTargetHighlights();
    void updateAnimatedParameterDisplays();
    bool handlePresetCursorKey(int direction);
    void stepPreset(int direction);
    void showPresetQuickMenu();
    void loadPresetFile(const juce::File&);
    void loadPresetAtBrowserCell(int row, int column);
    void showPresetContextMenu(const juce::File&, juce::Point<int>);
    void showPresetFolderContextMenu(const juce::File&, bool,
                                     juce::Point<int>);
    void copyPreset(const juce::File&);
    void pastePresetIntoFolder(const juce::File&);
    void showCreatePresetFolderDialog(const juce::File&);
    void confirmDeletePresetFolder(const juce::File&);
    juce::Array<juce::File> favouritePresetFiles() const;
    juce::Array<juce::File> navigationPresetFiles() const;
    bool isPresetFavourite(const juce::File&) const;
    void togglePresetFavourite(const juce::File&);
    void loadFavouritePresets();
    void saveFavouritePresets() const;
    void saveCurrentPreset();
    void requestPresetSave(const juce::File&, bool saveAs);
    void writePresetFile(const juce::File&, bool saveAs, bool overwriteConfirmed);
    void confirmDeletePreset(const juce::File&);
    void showPresetSaveAs();
    int getNumRows() override;
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked(int, const juce::MouseEvent&) override;
    void returnKeyPressed(int) override;
    void selectedRowsChanged(int) override;
    void timerCallback() override;
    void saveInterfaceSettings(bool setZoomDefault = false,
                               std::optional<bool> animateOverride = std::nullopt) const;
    bool zoomTrackingReady = false;
    int observedEditorWidth = designWidth;

    std::uint64_t observedThemeRevision = 0;
    double observedThemeValue = 100.0;
    int stableSettingsTicks = 0;
    bool settingsDirty = false;
    bool restoringLockedMix = false;
    double lockedMixValue = 35.0;
    bool presetBrowserOpen = false;
    bool sendsOpen = false;
    bool fxPanelVisible() const noexcept { return !presetBrowserOpen && !sendsOpen; }
    bool favouritesViewSelected = false;
    bool sequencerOpen = false;
    bool previousPresetKeyDown = false;
    bool nextPresetKeyDown = false;
    int selectedPresetBrowserColumn = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransformAudioProcessorEditor)
};
