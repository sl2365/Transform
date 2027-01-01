#pragma once

#include <JuceHeader.h>
#include "TransformSequencer.h"
#include "BufferSequencerTargets.h"
#include "SequencerTrigger.h"
#include "TemplateEnvelope.h"
#include "ThemePalette.h"
#include "SharedThemeStore.h"
#include "TransformModules.h"
#include "FxSendPins.h"
#include "TransformTune.h"
#include <array>
#include <cstdint>
#include <optional>
#include <limits>

class TransformAudioProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    void requestGrainCapture() noexcept { moduleChain.requestGrainCapture(); }
    void requestSpeak() noexcept { moduleChain.requestSpeak(); }
    void setSpeakText(const juce::String&);
    juce::String getSpeakText() const;
    unsigned getSpeakTextRevision() const noexcept { return speakTextRevision.load(std::memory_order_acquire); }
    bool speakPlaying() const noexcept { return moduleChain.speakPlaying(); }
    void requestGrainBufferGraph() noexcept { moduleChain.requestGrainBufferGraph(); }
    bool readGrainBufferGraph(transform::grain::BufferFrame& result) const noexcept { return moduleChain.readGrainBufferGraph(result); }
    void requestGrainActivity() noexcept { moduleChain.requestGrainActivity(); }
    bool readGrainActivity(transform::grain::Activity& result) const noexcept { return moduleChain.readGrainActivity(result); }
    void requestSpectrum() noexcept { moduleChain.requestSpectrum(); }
    void readSpectrum(transform::creative::Spectrum& input, transform::creative::Spectrum& output) const noexcept { moduleChain.readSpectrum(input,output); }
    void requestWaveGraph() noexcept { moduleChain.requestWaveGraph(); }
    bool readWaveGraph(transform::wavetable::Frame& result) const noexcept { return moduleChain.readWaveGraph(result); }
    juce::Result importUserWave(const juce::File&);
    juce::String getUserWaveName() const;
    TransformAudioProcessor();
    ~TransformAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void clearSendOutputs(juce::AudioBuffer<float>&);
    using juce::AudioProcessor::processBlockBypassed;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // Internal power is an ordinary automatable parameter, not the VST3
    // host bypass flag. JUCE supplies the separate native bypass parameter.
    // Keep CC capture in both audio callbacks, including host bypass.
    double getTailLengthSeconds() const override { return std::max({ grainBufferTail.load(std::memory_order_relaxed)?std::numeric_limits<double>::infinity():15.0, static_cast<double>(freqTailSeconds.load(std::memory_order_relaxed)), static_cast<double>(moduleChain.speakTailSeconds()), 2.0 * moduleChain.latency() / currentSampleRate }); }
    int getEditorModule() const noexcept { return editorModule.load(std::memory_order_relaxed); }
    void setEditorModule(int index) noexcept
    { editorModule.store(juce::jlimit(0, static_cast<int>(transform::modules::count) - 1, index), std::memory_order_relaxed); }
    bool getBufferRhythmPage() const noexcept { return bufferRhythmPage.load(std::memory_order_relaxed); }
    void setBufferRhythmPage(bool shown) noexcept { bufferRhythmPage.store(shown,std::memory_order_relaxed); }
    bool getWaveAdvancedPage() const noexcept { return waveAdvancedPage.load(std::memory_order_relaxed); }
    void setWaveAdvancedPage(bool advanced) noexcept { waveAdvancedPage.store(advanced,std::memory_order_relaxed); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // MIDI learn is independent of preset state. All mapping edits and host
    // notifications run on the message thread; audio only captures CC bytes.
    int getEditorZoomPercent() const noexcept { return editorZoomPercent.load(); }
    void setEditorZoomPercent(int percent) noexcept { editorZoomPercent.store(juce::jlimit(75, 300, percent)); }
    templateTheme::Palette& componentPalette() noexcept { return sharedTheme().palette; }
    juce::File& componentThemeFile() noexcept { return sharedTheme().association; }
    const juce::File& componentThemeSettings() const noexcept { return sharedTheme().settings; }
    void componentThemeChanged() { sharedTheme().changed(); }
    void flushComponentTheme() { sharedTheme().flush(); }
    void serviceComponentTheme(bool forcePoll=false) { sharedTheme().service(forcePoll); }
    std::uint64_t componentThemeRevision() const noexcept { return sharedTheme().revision(); }
    bool isMidiLearnTarget(const juce::String& id) const;
    void nudgeSequencerPattern(bool gates, int displacement, int bank = 0);
    static juce::Array<juce::File> listUserSequences();
    int getSelectedWaveform(int bank = 0) const { const juce::ScopedLock lock(midiStateLock); return selectedWaveforms[static_cast<size_t>(bank)]; }
    juce::File getSelectedUserSequence(int bank = 0) const { const juce::ScopedLock lock(midiStateLock); return selectedUserSequences[static_cast<size_t>(bank)]; }
    void selectWaveform(int index, bool force = false, int bank = 0);
    bool selectUserSequence(const juce::File&, bool force = false, int bank = 0);
    void armMidiLearn(const juce::String& id);
    void cancelMidiLearn();
    void clearMidiLearn(const juce::String& id);
    int getMidiLearnCC(const juce::String& id) const;
    juce::String getArmedMidiLearn() const
    {
        const juce::ScopedLock lock(midiStateLock);
        return midiArmedId;
    }
    juce::AudioProcessorValueTreeState parameters;
    static juce::AudioProcessorValueTreeState::ParameterLayout
        createParameterLayout();
    static juce::File getDataDirectory();
    static juce::File getSettingsDirectory();
    static juce::File getPresetsDirectory();
    static juce::File getSequencesDirectory();
    juce::Result savePresetToFile(const juce::File&);
    juce::Result loadPresetFromFile(const juce::File&);
    juce::File getCurrentPresetFile() const;
    static_assert(transform::sendPins::count == static_cast<int>(transform::modules::count));
    transform::sendPins::Packed getSendPins() const noexcept
    {
        return sendPins.load(std::memory_order_relaxed);
    }
    void setSendPins(transform::sendPins::Packed packed, bool notifyHost=false);
    std::optional<float> getSavedParameterValue(
        const juce::String& parameterId) const;
    float getTuneFrequency() const noexcept
    {
        return tuneFrequency.load(std::memory_order_relaxed);
    }
    int getTuneTarget() const noexcept { return tuneTarget.load(std::memory_order_relaxed); }
    float getTuneReference() const noexcept { return tuneReference.load(std::memory_order_relaxed); }
    std::uint32_t getTuneRevision() const noexcept
    {
        return tuneRevision.load(std::memory_order_acquire);
    }
    transform::freeze::Status getFreezeStatus() const noexcept
    { return freezeStatus.load(std::memory_order_relaxed); }
    float getDeEssReductionDb() const noexcept { return deEssReductionDb.load(std::memory_order_relaxed); }
    float getChannelReductionDb() const noexcept { return channelReductionDb.load(std::memory_order_relaxed); }
    struct SequencerDisplaySteps { int sequence; int gate; };
    SequencerDisplaySteps getSequencerDisplaySteps(int bank) const noexcept
    {
        const auto snapshot = sequencerDisplaySteps.load(std::memory_order_relaxed);
        return { static_cast<int>((snapshot >> (6 * bank)) & 63u) - 1,
                 static_cast<int>((snapshot >> 18) & 63u) - 1 };
    }
    int assignedSequencerBank(int targetChoice) const noexcept;
    dca::targetOwnership::DropPlan planSequencerTargetDrop(int targetChoice, int bank) const noexcept;
    bool commitSequencerTargetDrop(int targetChoice, int bank, dca::targetOwnership::Location expectedOwner);
    void randomiseSequencerTargets(int bank);
    void removeSequencerTarget(int bank, int slot);
    bool addEnvelopeTarget(int choice);
    void removeEnvelopeTarget(int slot);
    bool isEnvelopeTargetAssigned(int choice) const noexcept;
    juce::Colour envelopeColour() const noexcept { return templateTheme::colour(sharedTheme().palette, templateTheme::envelopeTrace); }
    std::array<std::uint32_t, transform::envelope::historySize> envelopeDisplay() const noexcept;
    bool isEnvelopeEffective() const noexcept
    {
        const auto stamp=lastProcessBlockMs.load(std::memory_order_relaxed);
        return !lastCallbackWasBypassed.load(std::memory_order_relaxed) && envEffective.load(std::memory_order_relaxed) && stamp!=0
            && juce::Time::getMillisecondCounter()-stamp<=250u;
    }
    bool isEnvelopeExternalSelected() const noexcept
    {
        const auto stamp = lastProcessBlockMs.load(std::memory_order_relaxed);
        if (stamp == 0 || juce::Time::getMillisecondCounter() - stamp > 250u
            || lastCallbackWasBypassed.load(std::memory_order_relaxed))
            return load(envControls[7]) >= 0.5f;
        return envExternalSelected.load(std::memory_order_relaxed);
    }
    bool isEnvelopeExternalAvailable() const noexcept { return envExternalAvailable.load(std::memory_order_relaxed); }
    juce::Colour sequencerColour(int bank) const noexcept
    { return templateTheme::colour(sharedTheme().palette, templateTheme::sequencerRole(bank)); }
    std::optional<float> getSequencerAnimatedNormalised(
        const juce::String& parameterId) const noexcept;

    std::optional<float> getSequencerAnimatedNormalised(int choice) const noexcept;
    struct TargetHighlights
    {
        transform::sequencer::TargetLayout::Owners sequencerOwners {};
        std::array<bool, transform::sequencer::targets.size()+1> envelopeOwners {};
    };
    TargetHighlights getTargetHighlights() const noexcept;

    int getEditorLowerPanelState() const noexcept { return editorLowerPanelState.load(std::memory_order_relaxed); }
    void setEditorLowerPanelState(int state) noexcept { if(state>=0 && state<=11) editorLowerPanelState.store(state,std::memory_order_relaxed); }
private:
    std::atomic<int> editorLowerPanelState{-1};
    static templateTheme::SharedThemeStore& sharedTheme();
    std::atomic<int> editorModule { 0 };
    std::atomic<transform::sendPins::Packed> sendPins { 0 };
    std::atomic<bool> bufferRhythmPage{false}, grainBufferTail{false};
    std::atomic<bool> waveAdvancedPage { false };
    std::atomic<int> editorZoomPercent { 100 };
    void ensureInitPreset() const;
    static bool decodeUserWave(const juce::ValueTree&, transform::wavetable::Cycle&);
    void restoreUserWave(const juce::ValueTree&);
    void restoreSpeakText(const juce::ValueTree&);
    std::atomic<unsigned> speakTextRevision{0};
    void initialiseInterfaceState();
    void stripInstanceProperties(juce::ValueTree&);
    void dispatchMidiValue(const juce::String&, int);
    std::array<int, transform::sequencer::bankCount> selectedWaveforms { 4, 4, 4 };
    std::array<juce::File, transform::sequencer::bankCount> selectedUserSequences;
    static constexpr int midiCCCount = 120; // Channel-mode CCs 120–127 are reserved.
    std::array<std::atomic<std::uint64_t>, midiCCCount> midiIncoming {};
    // First captured position for a restored mapping, even if several CCs
    // arrive before the first timer update. Published before midiIncoming.
    static_assert(std::atomic<int>::is_always_lock_free, "MIDI capture must be lock-free");
    std::array<std::atomic<int>, midiCCCount> midiFirstValue {};
    std::array<std::uint64_t, midiCCCount> midiConsumed {};
    // Mapping state is per processor instance, never shared on disk. Host state
    // callbacks can run outside the message thread; capture never takes this lock.
    mutable juce::CriticalSection midiStateLock;
    std::array<juce::String, midiCCCount> midiMapping {};
    // The audio producer acknowledges a restore before publishing fresh CCs.
    // Old pending events must not reach newly restored assignments.
    std::atomic<unsigned int> midiCaptureGeneration { 0 };
    std::atomic<unsigned int> midiCaptureAcknowledged { 0 };
    static_assert(std::atomic<unsigned int>::is_always_lock_free, "MIDI capture must be lock-free");
    std::atomic<std::uint64_t> midiLatest { 0 };
    std::atomic<bool> midiCaptureEnabled { false };
    std::uint64_t midiSerial = 0; // Audio thread only.
    std::uint64_t midiArmAfter = 0;
    std::uint64_t midiLastDrained = 0;
    juce::String midiArmedId;
    void captureMidiCC(const juce::MidiBuffer&) noexcept;
    void timerCallback() override;
    void updateMidiCapture();
    void writeMidiMappingsToState(juce::ValueTree&) const;
    void restoreMidiMappingsFromState(juce::ValueTree&);
    void notifyMidiMappingChanged();
    static constexpr int stateSchemaVersion = 27;
    static constexpr int channelCount = 2;
    using LinearSmoother = juce::SmoothedValue<
        float, juce::ValueSmoothingTypes::Linear>;

    struct ParameterPointers
    {
        std::array<std::atomic<float>*, transform::modules::count> moduleEnabled {};
        std::atomic<float>* pitchSemitones = nullptr;
        std::atomic<float>* pitchFine = nullptr;
        std::atomic<float>* pitchFormant = nullptr;
        std::array<std::atomic<float>*, 6> pitchExtra {};
        std::atomic<float>* pitchAlgorithm = nullptr;
        std::array<std::array<std::atomic<float>*, transform::harmony::controlsPerVoice>,
                   transform::harmony::voiceCount> harmony {};
        std::array<std::atomic<float>*, 5> freq {};
        std::atomic<float>* freqMode = nullptr;
        std::array<std::atomic<float>*, 4> freqExtra {};
        std::atomic<float>* freqSync = nullptr;
        std::atomic<float>* freqRelative = nullptr;
        std::atomic<float>* freqRelativeShift = nullptr;
        std::atomic<float>* freqDivision = nullptr;
        std::array<std::atomic<float>*, transform::harmony::voiceCount> harmonyPower {};
        std::atomic<float>* harmonyMode = nullptr;
        std::array<std::atomic<float>*, transform::grain::info.size()> grain {};
        std::array<std::atomic<float>*, transform::buffer::info.size()> bufferTexture {};
        std::array<std::atomic<float>*, transform::speak::count> speak {};
        std::array<std::atomic<float>*, transform::modules::count> sends {};
        std::atomic<float>* speakPhonetic=nullptr;
        std::atomic<float>* speakSing=nullptr;
        std::array<std::atomic<float>*, 4> freeze {};
        std::array<std::atomic<float>*, 4> freezeExtra {};
        std::atomic<float>* freezeMode = nullptr;
        std::atomic<float>* freezeDirection = nullptr;
        std::atomic<float>* freezeAlgorithm = nullptr;
        std::atomic<float>* freezeVoiceMode = nullptr;
        std::atomic<float>* freezeGlide = nullptr;
        std::array<std::atomic<float>*, 3> freezeCreative {};
        std::array<std::atomic<float>*, 5> morph {};
        std::array<std::atomic<float>*, 4> morphExtra {};
        std::atomic<float>* fxOrder = nullptr;
        std::atomic<float>* morphMode = nullptr;
        std::array<std::atomic<float>*, transform::creative::spectralInfo.size()> spectral {};
        std::array<std::atomic<float>*, transform::wavetable::info.size()> wavetable {};
        std::array<std::atomic<float>*, transform::creative::talkInfo.size()> talk {};
        std::array<std::atomic<float>*, 6> vocoder {};
        std::array<std::atomic<float>*, 3> vocoderExtra {};
        std::array<std::atomic<float>*, 7> vocoderTone {};
        std::atomic<float>* vocoderCarrier = nullptr;
        std::atomic<float>* vocoderBands = nullptr;
        std::array<std::atomic<float>*, 7> deEss {};
        std::atomic<float>* deEssMode = nullptr;
        std::atomic<float>* deEssMonitor = nullptr;
        std::array<std::atomic<float>*, 12> channel {};
        std::atomic<float>* tuneKey = nullptr;
        std::atomic<float>* tuneScale = nullptr;
        std::atomic<float>* tuneAmount = nullptr;
        std::atomic<float>* tuneSpeed = nullptr;
        std::atomic<float>* tuneTolerance = nullptr;
        std::atomic<float>* tuneVibrato = nullptr;
        std::atomic<float>* tuneReference = nullptr;
        std::array<std::atomic<float>*, 12> tuneCustom {};
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* output = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* sequencerEnabled = nullptr;
        std::atomic<float>* sequencerHostSync = nullptr;
        std::atomic<float>* sequencerRate = nullptr;
        std::atomic<float>* sequencerStart = nullptr;
        std::atomic<float>* sequencerEnd = nullptr;
        std::atomic<float>* sequencerDirection = nullptr;
        std::atomic<float>* sequencerDirectionMode = nullptr;
        std::atomic<float>* sequencerBipolar = nullptr;
        std::atomic<float>* sequencerUnipolarNegative = nullptr;
        std::atomic<float>* sequencerAttack = nullptr;
        std::atomic<float>* sequencerRelease = nullptr;
        std::atomic<float>* sequencerPeak = nullptr;
        std::atomic<float>* sequencerMove = nullptr;
        std::atomic<float>* sequencerGateShortLength = nullptr;
        std::atomic<float>* sequencerGateLongLength = nullptr;
        std::atomic<float>* sequencerGateAttack = nullptr;
        std::atomic<float>* sequencerGateRelease = nullptr;
        std::atomic<float>* sequencerGateMode = nullptr;
        std::array<std::atomic<float>*, transform::sequencer::stepCount>
            sequencerSteps {};
        std::array<std::atomic<float>*, transform::sequencer::stepCount>
            sequencerGateSteps {};
        std::array<std::atomic<float>*, transform::sequencer::targetSlotCount>
            sequencerTargets {};
        std::array<std::atomic<float>*, transform::sequencer::targetSlotCount>
            sequencerTargetEnabled {};
        std::array<std::atomic<float>*, transform::sequencer::targetSlotCount>
            sequencerTargetDepth {};
        std::array<std::atomic<float>*, transform::sequencer::targetSlotCount> sequencerTargetPhase {};
    } raw;
    std::array<ParameterPointers, transform::sequencer::bankCount - 1> extraBanks {};
    std::atomic<float>* masterSequencerEnabled = nullptr;
    const ParameterPointers& bankPointers(int bank) const noexcept
    { return bank == 0 ? raw : extraBanks[static_cast<size_t>(bank - 1)]; }

    std::atomic<float> freqTailSeconds { 15.0f };
    void bindParameterPointers();
    transform::sequencer::TargetLayout sequencerTargetLayout() const noexcept;
    static bool validateSequencerTargetState(const juce::ValueTree&);
    void setSequencerTargetValue(const juce::String& id, float value);
    void setSavedParameterState(const juce::ValueTree&);
    static float load(const std::atomic<float>*) noexcept;
    bool isSequencerTargetAssigned(int targetChoice) const noexcept;
    float applySequencerFrames(int targetChoice, float baseValue,
        const std::array<transform::sequencer::ModulationFrame, transform::sequencer::bankCount>& frames) const noexcept;

    static float sanitiseSample(float sample, float limit) noexcept;

    using BankClock = dca::sequencerTrigger::Clock;
    dca::sequencerTrigger::MidiPhraseTracker midiPhrases;
    dca::sequencerTrigger::EnvelopeEdges envTriggerEdges;
    std::array<BankClock, transform::sequencer::bankCount> bankClocks {};
    // Four six-bit fields (three banks and Gate); zero denotes no active step.
    std::atomic<std::uint32_t> lastProcessBlockMs { 0 };
    std::atomic<bool> lastCallbackWasBypassed { false };
    std::atomic<bool> pendingSharedReset { false };
    std::atomic<std::uint32_t> sequencerDisplaySteps { 0 };
    std::array<transform::sequencer::ModulationFrame, transform::sequencer::bankCount> previousFrames {};
    transform::sequencer::GateRouteEnvelopes sequencerGateEnvelopes;
    transform::bufferSequence::CaptureEdge bufferCaptureEdge, speakTriggerEdge;
    std::array<juce::RangedAudioParameter*, transform::sequencer::targets.size()>
        sequencerTargetParameters {};
    std::array<int, transform::sequencer::targets.size()> sequencerSelectorChoiceCounts {};
    // Audio-thread state; GUI reads only the atomic graph and status snapshots.
    transform::envelope::Detector envDetector;
    std::array<std::atomic<float>*, 8> envControls {};
    std::array<std::atomic<float>*, transform::envelope::slotCount> envChoices {}, envDepths {}, envEnabledSlots {};
    std::array<float, transform::sequencer::targets.size()+1> envAmounts {};
    std::array<std::atomic<std::uint32_t>, transform::envelope::historySize> envHistory {};
    std::atomic<unsigned> envHistoryWrite { 0 };
    std::atomic<bool> envEffective { false }, envExternalAvailable { false }, envExternalSelected { false };
    unsigned envHistoryCounter = 0;
    float envBlockLevel = 0.0f, envDetectedPeak = 0.0f;
    // Audio-thread-only cache; invalidated on processing reset/sample rate change.
    std::array<float, 5> envCoefficientSettings { -1000, -1, -1, -1, -1 };
    float envGain = 1, envAttackCoefficient = 0, envReleaseCoefficient = 0;
    float envHPCoefficient = 0, envLPCoefficient = 0;
    bool envLastExternal = false, envWasActive = false;
    void resetEnvelopeState() noexcept;
    mutable std::array<std::atomic<float>, transform::sequencer::targets.size()>
        sequencerAnimatedNormalised {};

    double currentSampleRate = 44100.0;
    LinearSmoother mixValue;
    LinearSmoother outputGainValue;
    LinearSmoother bypassValue;
    transform::modules::Chain moduleChain;
    std::atomic<float> deEssReductionDb { 0.0f };
    std::atomic<float> channelReductionDb { 0.0f };
    std::atomic<transform::freeze::Status> freezeStatus { transform::freeze::Status::bypassed };
    transform::tune::Detector tuneDetector;
    transform::tune::Expression tuneExpression;
    transform::tune::HeldNotes tuneHeldNotes;
    std::atomic<int> tuneTarget { -1 };
    std::atomic<float> tuneReference { 440.0f };
    bool tuneWasEnabled = false;
    std::atomic<float> tuneFrequency { 0.0f };
    std::atomic<std::uint32_t> tuneRevision { 0 };
    void publishTuneFrequency(float hz) noexcept
    {
        tuneFrequency.store(hz, std::memory_order_relaxed);
        tuneRevision.fetch_add(1, std::memory_order_release);
    }

    mutable juce::CriticalSection savedParameterStateLock;
    juce::ValueTree savedParameterState;
    juce::ValueTree factoryParameterState; // Immutable after construction.
    juce::Result completeCompatibleState(juce::ValueTree&, bool hostState);


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransformAudioProcessor)
};
