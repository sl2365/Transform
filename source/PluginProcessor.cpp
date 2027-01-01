#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "InterfaceStateLogic.h"
#include "PresetStateCompatibility.h"
#include <cmath>
#include <algorithm>
#include <charconv>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace
{
float onePoleCoefficient(float cutoffHz, double sampleRate) noexcept
{
    const auto safeRate = juce::jmax(1.0, sampleRate);
    const auto safeCutoff = juce::jlimit(
        1.0f, static_cast<float>(safeRate * 0.45), cutoffHz);
    return std::exp(-juce::MathConstants<float>::twoPi * safeCutoff
                    / static_cast<float>(safeRate));
}

namespace ParameterIds
{
constexpr auto mix = "mix";
constexpr auto output = "output";
constexpr auto bypass = "bypass";
}

constexpr float smoothingSeconds = 0.020f;
}

TransformAudioProcessor::TransformAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)
          .withOutput("Speak Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("De-Ess Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("Tune Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("Pitch Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("Harmony Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("Freeze Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("Grain Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("Buffer Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("Morph Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("Vocoder Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("Freq Send", juce::AudioChannelSet::stereo(), false)
          .withOutput("Channel Send", juce::AudioChannelSet::stereo(), false)),
      parameters(*this, nullptr, "TransformParameters", createParameterLayout())
{
    bindParameterPointers();
    for (auto& point : envHistory) point.store(0, std::memory_order_relaxed);
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    for (auto& value : sequencerAnimatedNormalised)
        value.store(-1.0f, std::memory_order_relaxed);
    parameters.state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    for (int bank = 0; bank < transform::sequencer::bankCount; ++bank)
        parameters.state.setProperty("waveform" + juce::String(bank + 1),
            static_cast<int>(transform::sequencer::Waveform::sine), nullptr);
    parameters.state.setProperty("speakText",transform::speak::defaultText,nullptr);
    parameters.state.setProperty("fxSendPins",0,nullptr);
    restoreSpeakText(parameters.state);
    factoryParameterState = parameters.copyState();
    setSavedParameterState(parameters.copyState());
    getSettingsDirectory().createDirectory();
    (void) sharedTheme();
    initialiseInterfaceState();
    setSavedParameterState(parameters.copyState());
    getPresetsDirectory().createDirectory();
    ensureInitPreset();
    getSequencesDirectory().createDirectory();
    for (auto& event : midiIncoming) event.store(0, std::memory_order_relaxed);
    for (auto& first : midiFirstValue) first.store(0, std::memory_order_relaxed);
    updateMidiCapture();
}

TransformAudioProcessor::~TransformAudioProcessor()
{
    midiCaptureEnabled.store(false, std::memory_order_release);
    stopTimer();
}


templateTheme::SharedThemeStore& TransformAudioProcessor::sharedTheme()
{
    static templateTheme::SharedThemeStore theme([] {
        auto directory = getSettingsDirectory();
        if (directory.createDirectory().failed() || !directory.hasWriteAccess())
            directory = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile("Dead Channel Audio").getChildFile(juce::String(JucePlugin_Name) + "_Data")
                .getChildFile("Settings");
        directory.createDirectory();
        return directory;
    }());
    return theme;
}

void TransformAudioProcessor::initialiseInterfaceState()
{
    juce::StringArray lines;
    lines.addLines(getSettingsDirectory().getChildFile("Settings.ini").loadFileAsString());
    bool gui = false;
    for (auto line : lines)
    {
        line = line.trim();
        if (line.startsWithChar('[')) gui = line.equalsIgnoreCase("[GUI]");
        else if (gui && line.upToFirstOccurrenceOf("=", false, false).trim().equalsIgnoreCase("ScalePercent"))
            setEditorZoomPercent(line.fromFirstOccurrenceOf("=", false, false).trim().getIntValue());
    }
}


void TransformAudioProcessor::stripInstanceProperties(juce::ValueTree& state)
{
    state.removeProperty("editorLowerPanelState",nullptr);
    // Presets never carry instance-only UI state, even if externally edited.
    state.removeProperty("editorZoomPercent", nullptr);
    state.removeProperty("editorModule", nullptr);
    state.removeProperty("waveAdvancedPage", nullptr);
    state.removeProperty("grainBufferPage", nullptr); // legacy host UI property
    state.removeProperty("bufferRhythmPage", nullptr);

}

namespace
{
bool isSequencerNudge(const juce::String& id)
{
    return transform::sequencer::baseId(id) == "sequencerStepNudge" || id == "sequencerGateNudge";
}
}

bool TransformAudioProcessor::isMidiLearnTarget(const juce::String& id) const
{
    if (transform::sequencer::isTargetAssignmentId(id)) return false;
    return transform::sequencer::baseId(id) == "sequencerWaveform" || transform::sequencer::baseId(id) == "sequencerUserSequence"
        || isSequencerNudge(id) || parameters.getParameter(id) != nullptr;
}

// Called only on the message thread, by either the editor arrows or MIDI.
void TransformAudioProcessor::nudgeSequencerPattern(bool gates, int displacement, int bank)
{
    constexpr int count = transform::sequencer::stepCount;
    if (displacement % count == 0) return;
    std::array<juce::RangedAudioParameter*, count> cells {};
    std::array<float, count> values {};
    for (int i = 0; i < count; ++i)
    {
        const auto index = static_cast<std::size_t>(i);
        cells[index] = parameters.getParameter(gates
            ? transform::sequencer::gateStepParameterId(i)
            : transform::sequencer::stepParameterId(i, bank));
        if (cells[index] == nullptr) return;
        values[index] = cells[index]->convertFrom0to1(cells[index]->getValue());
    }
    for (int i = 0; i < count; ++i)
    {
        auto* p = cells[static_cast<std::size_t>(i)];
        const auto source = static_cast<std::size_t>(
            dca::interfaceState::nudgeSourceIndex(i, displacement, count));
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(values[source]));
        p->endChangeGesture();
    }
}

juce::Array<juce::File> TransformAudioProcessor::listUserSequences()
{
    juce::Array<juce::File> files;
    getSequencesDirectory().findChildFiles(files, juce::File::findFiles, false, "*.transformseq");
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
    { return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension(), true) < 0; });
    return files;
}

void TransformAudioProcessor::selectWaveform(int index, bool force, int bank)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!juce::isPositiveAndBelow(index, 14) || (!force && selectedWaveforms[static_cast<size_t>(bank)] == index)) return;
    const bool bipolar = parameters.getRawParameterValue(transform::sequencer::bankId("sequencerBipolar", bank))->load() >= 0.5f;
    const auto values = transform::sequencer::makeWaveform(static_cast<transform::sequencer::Waveform>(index), bipolar);
    for (int step = 0; step < transform::sequencer::stepCount; ++step)
        if (auto* p = parameters.getParameter(transform::sequencer::stepParameterId(step, bank)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(values[static_cast<size_t>(step)]));
            p->endChangeGesture();
        }
    selectedWaveforms[static_cast<size_t>(bank)] = index;
    selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    parameters.state.setProperty("waveform" + juce::String(bank + 1), index, nullptr);
}

bool TransformAudioProcessor::selectUserSequence(const juce::File& file, bool force, int bank)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!force && file == selectedUserSequences[static_cast<size_t>(bank)]) return true;
    if (!file.existsAsFile() || file.getParentDirectory() != getSequencesDirectory()) return false;
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || !xml->hasTagName("TransformSequence")) return false;
    const auto set = [this](const juce::String& id, double value)
    {
        if (auto* p = parameters.getParameter(id); p != nullptr && std::isfinite(value))
        {
            const auto& range = p->getNormalisableRange();
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(range.start, range.end, static_cast<float>(value))));
            p->endChangeGesture();
        }
    };
    if (xml->hasAttribute("gateShort")) set("sequencerGateShortLength", xml->getDoubleAttribute("gateShort", 0.5));
    if (xml->hasAttribute("gateLong")) set("sequencerGateLongLength", xml->getDoubleAttribute("gateLong", 0.9));
    if (xml->hasAttribute("gateAttack")) set("sequencerGateAttack", xml->getDoubleAttribute("gateAttack", 2.0));
    if (xml->hasAttribute("gateRelease")) set("sequencerGateRelease", xml->getDoubleAttribute("gateRelease", 2.0));
    for (auto* stepElement : xml->getChildWithTagNameIterator("Step"))
    {
        const int step = stepElement->getIntAttribute("index", -1);
        if (!juce::isPositiveAndBelow(step, transform::sequencer::stepCount)) continue;
        set(transform::sequencer::stepParameterId(step, bank), stepElement->getDoubleAttribute("value", 1.0));
        if (stepElement->hasAttribute("gate")) set(transform::sequencer::gateStepParameterId(step), stepElement->getDoubleAttribute("gate", static_cast<int>(transform::sequencer::GateStepMode::rest)));
    }
    selectedUserSequences[static_cast<size_t>(bank)] = file;
    selectedWaveforms[static_cast<size_t>(bank)] = -1;
    parameters.state.setProperty("waveform" + juce::String(bank + 1), -1, nullptr);
    return true;
}

void TransformAudioProcessor::dispatchMidiValue(const juce::String& id, int value)
{
    if (transform::sequencer::isTargetAssignmentId(id)) return;
    const int bank = transform::sequencer::bankForId(id);
    const auto base = transform::sequencer::baseId(id);
    if (base == "sequencerWaveform") { selectWaveform(dca::interfaceState::ccIndex(value, 14), false, bank); return; }
    if (base == "sequencerUserSequence")
    {
        const auto files = listUserSequences();
        if (!files.isEmpty()) selectUserSequence(files[dca::interfaceState::ccIndex(value, files.size())], false, bank);
        else selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
        return;
    }
    if (auto* p = parameters.getParameter(id))
    {
        const std::array<int,5> directions {0,1,2,4,5};
        const auto snapped = base=="sequencerDirection"
            ? p->convertTo0to1(static_cast<float>(directions[static_cast<size_t>(dca::interfaceState::ccIndex(value,5))]))
            : p->convertTo0to1(p->convertFrom0to1(static_cast<float>(value) / 127.0f));
        if (p->getValue() != snapped) p->setValueNotifyingHost(snapped);
    }
}

void TransformAudioProcessor::writeMidiMappingsToState(juce::ValueTree& state) const
{
    const juce::ScopedLock lock(midiStateLock);
    // Only the DAW state copy receives this child; it never enters APVTS.
    juce::ValueTree mappings { "MidiLearnMappings" };
    for (int cc = 0; cc < midiCCCount; ++cc)
    {
        const auto& id = midiMapping[static_cast<std::size_t>(cc)];
        if (id.isEmpty()) continue;
        juce::ValueTree entry { "Mapping" };
        entry.setProperty("cc", cc, nullptr);
        entry.setProperty("target", id, nullptr);
        mappings.appendChild(entry, nullptr);
    }
    state.appendChild(mappings, nullptr);
}

void TransformAudioProcessor::restoreMidiMappingsFromState(juce::ValueTree& state)
{
    const juce::ScopedLock lock(midiStateLock);
    const auto mappings = state.getChildWithName("MidiLearnMappings");
    // Replace, never merge. A project saved before this feature has no map.
    midiMapping.fill(juce::String());
    if (mappings.isValid())
    {
        for (int i = 0; i < mappings.getNumChildren(); ++i)
        {
            const auto entry = mappings.getChild(i);
            if (!entry.hasType("Mapping")) continue;
            auto id = entry.getProperty("target").toString();
            if (id == "sequencerWaveformAction") id = "sequencerWaveform";
            if (id == "sequencerUserWaveformAction") id = "sequencerUserSequence";
            const auto ccText = entry.getProperty("cc").toString();
            if (id.isEmpty() || !isMidiLearnTarget(id) || ccText.isEmpty()
                || ccText.length() > 3 || !ccText.containsOnly("0123456789")) continue;
            const int cc = ccText.getIntValue();
            if (cc < 0 || cc >= midiCCCount) continue;
            for (auto& mapped : midiMapping) if (mapped == id) mapped.clear();
            midiMapping[static_cast<std::size_t>(cc)] = id;
        }
    }
    // Strip all instance-only children before replacing the parameter tree.
    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild(i).hasType("MidiLearnMappings"))
            state.removeChild(i, nullptr);
    midiArmedId.clear();
    midiArmAfter = 0;
    midiLastDrained = 0;
    midiConsumed.fill(0);
    midiCaptureGeneration.fetch_add(1, std::memory_order_release);
    updateMidiCapture();
}

void TransformAudioProcessor::notifyMidiMappingChanged()
{
    // Mapping edits are non-parameter project changes, even when the learned
    // control value itself does not change. Let the host mark its state dirty.
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

int TransformAudioProcessor::getMidiLearnCC(const juce::String& id) const
{
    const juce::ScopedLock lock(midiStateLock);
    if (id.isEmpty()) return -1;
    for (int cc = 0; cc < midiCCCount; ++cc)
        if (midiMapping[static_cast<std::size_t>(cc)] == id) return cc;
    return -1;
}

void TransformAudioProcessor::updateMidiCapture()
{
    const bool needed = midiArmedId.isNotEmpty() || std::any_of(midiMapping.begin(), midiMapping.end(),
        [](const juce::String& id) { return id.isNotEmpty(); });
    midiCaptureEnabled.store(needed, std::memory_order_release);
    if (needed) { if (!isTimerRunning()) startTimerHz(60); }
    else stopTimer();
}

void TransformAudioProcessor::armMidiLearn(const juce::String& id)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!isMidiLearnTarget(id)) return;
    midiArmAfter = midiLatest.load(std::memory_order_acquire) >> 14;
    midiArmedId = id;
    updateMidiCapture();
}

void TransformAudioProcessor::cancelMidiLearn()
{
    const juce::ScopedLock lock(midiStateLock);
    midiArmedId.clear();
    updateMidiCapture();
}

void TransformAudioProcessor::clearMidiLearn(const juce::String& id)
{
    bool changed = false;
    {
        const juce::ScopedLock lock(midiStateLock);
        if (midiArmedId == id) midiArmedId.clear();
        const int cc = getMidiLearnCC(id);
        if (cc >= 0)
        {
            midiMapping[static_cast<std::size_t>(cc)].clear();
            changed = true;
        }
        updateMidiCapture();
    }
    if (changed) notifyMidiMappingChanged();
}

void TransformAudioProcessor::captureMidiCC(const juce::MidiBuffer& midi) noexcept
{
    if (!midiCaptureEnabled.load(std::memory_order_acquire)) return;
    const auto generation = midiCaptureGeneration.load(std::memory_order_acquire);
    if (midiCaptureAcknowledged.load(std::memory_order_relaxed) != generation)
    {
        // Only the producer resets its own mailboxes. Preserve the monotonic
        // serial so arming during a state restore also remains well defined.
        for (auto& event : midiIncoming) event.store(0, std::memory_order_relaxed);
        for (auto& first : midiFirstValue) first.store(0, std::memory_order_relaxed);
        midiLatest.store(0, std::memory_order_relaxed);
        midiCaptureAcknowledged.store(generation, std::memory_order_release);
    }
    for (const auto event : midi)
    {
        if (event.numBytes != 3 || (event.data[0] & 0xf0) != 0xb0) continue;
        const int cc = event.data[1] & 0x7f;
        if (cc >= midiCCCount) continue;
        const int value = event.data[2] & 0x7f;
        const auto index = static_cast<std::size_t>(cc);
        if (midiIncoming[index].load(std::memory_order_relaxed) == 0)
            midiFirstValue[index].store(value, std::memory_order_relaxed);
        const auto packed = (++midiSerial << 14) | (static_cast<std::uint64_t>(cc) << 7)
            | static_cast<std::uint64_t>(value);
        midiIncoming[static_cast<std::size_t>(cc)].store(packed, std::memory_order_release);
        midiLatest.store(packed, std::memory_order_release);
    }
}

void TransformAudioProcessor::timerCallback()
{
    bool mappingChanged = false;
    {
        const juce::ScopedLock lock(midiStateLock);
        if (midiCaptureAcknowledged.load(std::memory_order_acquire)
            != midiCaptureGeneration.load(std::memory_order_acquire)) return;
        const auto latest = midiLatest.load(std::memory_order_acquire);
        if (latest == midiLastDrained) return;
        midiLastDrained = latest;
        if (midiArmedId.isNotEmpty() && (latest >> 14) > midiArmAfter)
        {
            const auto cc = static_cast<std::size_t>((latest >> 7) & 0x7f);
            if (cc < midiMapping.size())
            {
                for (std::size_t i = 0; i < midiMapping.size(); ++i)
                {
                    if (midiMapping[i] != midiArmedId) continue;
                    midiMapping[i].clear();
                }
                mappingChanged = true;
                midiMapping[cc] = midiArmedId;
                midiArmedId.clear();
                // The learning gesture sets the starting position without moving
                // the pattern. Subsequent messages use their exact signed change.
                if (isSequencerNudge(midiMapping[cc]))
                    midiConsumed[cc] = latest;
                else
                    // Preserve the existing behaviour for absolute controls.
                    dispatchMidiValue(midiMapping[cc], static_cast<int>(latest & 0x7f));
            }
        }
        for (std::size_t cc = 0; cc < midiIncoming.size(); ++cc)
        {
            const auto event = midiIncoming[cc].load(std::memory_order_acquire);
            const auto previous = midiConsumed[cc];
            if (event == previous) continue;
            midiConsumed[cc] = event;
            if (isSequencerNudge(midiMapping[cc]))
            {
                // Absolute differences telescope: intermediate positions can be
                // coalesced without losing any net circular displacement.
                const int before = previous == 0
                    ? midiFirstValue[cc].load(std::memory_order_relaxed)
                    : static_cast<int>(previous & 0x7f);
                const int shift = dca::interfaceState::absoluteNudgeDelta(
                    before, static_cast<int>(event & 0x7f));
                if (shift != 0)
                    nudgeSequencerPattern(midiMapping[cc] == "sequencerGateNudge", shift, transform::sequencer::bankForId(midiMapping[cc]));
                continue;
            }
            if (midiMapping[cc].isEmpty()) continue;
            dispatchMidiValue(midiMapping[cc], static_cast<int>(event & 0x7f));
        }
    }
    if (mappingChanged) notifyMidiMappingChanged();
}
juce::File TransformAudioProcessor::getDataDirectory()
{
#if JUCE_WINDOWS
    std::array<wchar_t, 32768> modulePath {};
    const auto moduleHandle = static_cast<HMODULE>(
        juce::Process::getCurrentModuleInstanceHandle());
    if (moduleHandle != nullptr)
    {
        const auto pathLength = ::GetModuleFileNameW(
            moduleHandle, modulePath.data(),
            static_cast<DWORD>(modulePath.size()));
        if (pathLength > 0 && pathLength < modulePath.size() - 1)
        {
            const juce::File moduleFile(juce::String(modulePath.data()));
            auto folder = moduleFile.getParentDirectory();
            for (int depth = 0; depth < 6; ++depth)
            {
                if (folder.hasFileExtension(".vst3"))
                    return folder.getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
                const auto parent = folder.getParentDirectory();
                if (parent == folder)
                    break;
                folder = parent;
            }
            return moduleFile.getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
        }
    }
#endif
    return juce::File::getSpecialLocation(juce::File::currentApplicationFile)
        .getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
}

juce::File TransformAudioProcessor::getSettingsDirectory()
{
    return getDataDirectory().getChildFile("Settings");
}

juce::File TransformAudioProcessor::getPresetsDirectory()
{
    return getDataDirectory().getChildFile("Presets");
}

juce::File TransformAudioProcessor::getSequencesDirectory()
{
    return getDataDirectory().getChildFile("Sequences");
}

// Construct INIT from the immutable factory snapshot, not the current patch.
void TransformAudioProcessor::ensureInitPreset() const
{
    static juce::CriticalSection creationLock;
    const juce::ScopedLock lock(creationLock);
    const auto folder = getPresetsDirectory().getChildFile("Default");
    if (folder.createDirectory().failed()) return;
    const auto target = folder.getChildFile("INIT.transformpreset");
    if (target.exists()) return;
    auto state = factoryParameterState.createCopy();
    if (auto xml = state.createXml())
    {
        const juce::TemporaryFile temp(target);
        if (temp.getFile().replaceWithText(xml->toString()) && !target.exists())
        {
#if JUCE_WINDOWS
            // Do not replace an INIT created concurrently by a different host.
            ::MoveFileW(temp.getFile().getFullPathName().toWideCharPointer(),
                        target.getFullPathName().toWideCharPointer());
#else
            temp.overwriteTargetFileWithTemporary();
#endif
        }
    }
}

void TransformAudioProcessor::setSendPins(transform::sendPins::Packed packed, bool notifyHost)
{
    const auto valid=transform::sendPins::sanitise(packed);
    const auto previous=sendPins.exchange(valid,std::memory_order_relaxed);
    if(notifyHost && previous!=valid)
        updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

juce::Result TransformAudioProcessor::savePresetToFile(
    const juce::File& presetFile)
{
    if (presetFile == juce::File())
        return juce::Result::fail("No preset file was selected.");

    const auto parent = presetFile.getParentDirectory();
    const auto root = getPresetsDirectory();
    if (parent != root && ! parent.isAChildOf(root))
        return juce::Result::fail(
            "Presets must be saved inside the Transform Presets folder.");
    if (! parent.isDirectory() && parent.createDirectory().failed())
        return juce::Result::fail("The preset folder could not be created.");

    const juce::ScopedLock lock(midiStateLock);
    auto state = parameters.copyState();
    if (!validateSequencerTargetState(state))
        return juce::Result::fail("Invalid sequencer targets: each parameter may be assigned only once.");
    state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    state.removeProperty("currentPresetPath", nullptr);
    stripInstanceProperties(state);
    state.setProperty("fxSendPins",static_cast<int>(getSendPins()),nullptr);
    const auto xml = state.createXml();
    if (xml == nullptr)
        return juce::Result::fail("The plugin state could not be encoded.");

    const juce::TemporaryFile temporaryFile(presetFile);
    if (! temporaryFile.getFile().replaceWithText(xml->toString())
        || ! temporaryFile.overwriteTargetFileWithTemporary())
        return juce::Result::fail("The preset could not be written safely.");

    parameters.state.setProperty(
        "currentPresetPath", presetFile.getFullPathName(), nullptr);
    setSavedParameterState(state);
    return juce::Result::ok();
}

juce::Result TransformAudioProcessor::completeCompatibleState(juce::ValueTree& state, bool hostState)
{
    using namespace transform::sequencer;
    // Vortex-style ordered pins are retained separately from factory completion.
    // Older presets and malformed pin properties safely restore no pins.
    double pinValue=0.0;
    transform::sendPins::Packed restoredPins=0;
    if(dca::presetState::number(state.getProperty("fxSendPins",0),pinValue)
        && pinValue>=0.0 && pinValue<static_cast<double>(1u << (4*transform::sendPins::limit))
        && std::floor(pinValue)==pinValue)
        restoredPins=transform::sendPins::sanitise(static_cast<transform::sendPins::Packed>(pinValue));
    auto module = state.getProperty("editorModule", 0);
    const bool advancedPage=static_cast<bool>(state.getProperty("waveAdvancedPage", false));
    const bool oldBufferPage=static_cast<bool>(state.getProperty("grainBufferPage", false));
    const bool rhythmPage=static_cast<bool>(state.getProperty("bufferRhythmPage", false));
    const auto speakText=state.getProperty("speakText",transform::speak::defaultText).toString();
    if(speakText.length()>transform::speak::maxTextLength)
        return juce::Result::fail("Speech text exceeds the 512-character limit.");
    const auto waveData=state.getProperty("userWaveData");
    const auto waveName=state.getProperty("userWaveName");
    if (state.hasProperty("userWaveData"))
    {
        transform::wavetable::Cycle cycle{};
        if(!decodeUserWave(state,cycle))
            return juce::Result::fail("Invalid embedded wavetable.");
    }
    // Translate the removed choice before the shared Template completion
    // routine sees the current, shorter choice list. Validate the original
    // value against its own schema; no old target is silently redirected.
    bool hasSavedFxOrder=false;
    for(int i=0;i<state.getNumChildren();++i)
    {
        const auto field=state.getChild(i);
        if(field.hasType("PARAM") && field.getProperty("id").toString()=="fxOrder"
            && field.hasProperty("value") && field.getProperty("value").toString().trim().isNotEmpty())
            hasSavedFxOrder=true;
    }
    double incomingSchema=0;
    if(dca::presetState::number(state.getProperty("schemaVersion"),incomingSchema) && incomingSchema==16)
    {
        auto migrated=state.createCopy();
        for(int i=0;i<migrated.getNumChildren();++i)
        {
            auto field=migrated.getChild(i);
            if(!field.hasType("PARAM") || !isTargetAssignmentId(field.getProperty("id").toString()))continue;
            if(!field.hasProperty("value") || field.getProperty("value").toString().trim().isEmpty())continue;
            double value=0;
            if(!dca::presetState::number(field.getProperty("value"),value)
                || value<0 || value>215 || std::floor(value)!=value)
                return juce::Result::fail("Invalid schema 16 sequencer target.");
            field.setProperty("value",migrateSchema16TargetChoice(static_cast<int>(value)),nullptr);
        }
        state=migrated;
    }
    // Schema 18 encoded Off and the musical length in a single choice.
    // Separate them without losing the original free length or enabled division.
    if(incomingSchema==18)
    {
        auto migrated=state.createCopy();
        bool foundLengthGrid=false;
        bool syncedLength=false;
        for(int i=0;i<migrated.getNumChildren();++i)
        {
            auto field=migrated.getChild(i);
            if(!field.hasType("PARAM")||field.getProperty("id").toString()!="grainLengthGrid")continue;
            if(!field.hasProperty("value") || field.getProperty("value").toString().trim().isEmpty())continue;
            double value=0;
            if(foundLengthGrid||!dca::presetState::number(field.getProperty("value"),value)
                ||value<0||value>transform::grain::clockLast||std::floor(value)!=value)
                return juce::Result::fail("Invalid schema 18 grain length division.");
            foundLengthGrid=true;
            syncedLength=value>0;
            field.setProperty("value",syncedLength?value:static_cast<double>(transform::grain::defaultLengthDivision),nullptr);
        }
        if(foundLengthGrid)
        {
            juce::ValueTree syncField("PARAM");
            syncField.setProperty("id","grainLengthSync",nullptr);
            syncField.setProperty("value",syncedLength?1:0,nullptr);
            migrated.appendChild(syncField,nullptr);
        }
        state=migrated;
    }
    // Schema 23's removed local Speech Mix must never become Robot.
    // Retain the existing Speak Trigger and every unrelated assignment.
    if(incomingSchema==23)
    {
        auto migrated=state.createCopy();
        for(int i=0;i<migrated.getNumChildren();++i)
        {
            auto field=migrated.getChild(i);
            if(!field.hasType("PARAM")||!isTargetAssignmentId(field.getProperty("id").toString()))continue;
            if(!field.hasProperty("value") || field.getProperty("value").toString().trim().isEmpty())continue;
            double value=0;
            if(!dca::presetState::number(field.getProperty("value"),value)||value<0
                ||value>245||std::floor(value)!=value)
                return juce::Result::fail("Invalid schema 23 sequencer target.");
            field.setProperty("value",migrateSchema23TargetChoice(static_cast<int>(value)),nullptr);
        }
        state=migrated;
    }
    if(incomingSchema>=20&&incomingSchema<23)
    {
        // With SPEAK as the first member of the new factory permutation, the
        // first 9! ranks decode exactly as the previous nine-stage ranks.
        for(int i=0;i<state.getNumChildren();++i)
        {
            const auto field=state.getChild(i);
            if(!field.hasType("PARAM")||field.getProperty("id").toString()!="fxOrder")continue;
            if(!field.hasProperty("value") || field.getProperty("value").toString().trim().isEmpty())continue;
            double order=0;
            if(!dca::presetState::number(field.getProperty("value"),order)||order<0
                ||order>=transform::modules::nineStageFxOrderCount||std::floor(order)!=order)
                return juce::Result::fail("Invalid previous FX order.");
        }
    }
    const auto result = dca::presetState::complete(state, factoryParameterState, parameters,
        stateSchemaVersion, bankCount, targetSlotCount, static_cast<int>(Waveform::sine),
        [](int schema)
        {
            if (schema == stateSchemaVersion) return static_cast<int>(targets.size());
            if (schema == 26) return 259;
            if (schema == 25) return 247;
            if (schema == 24) return 246;
            if (schema == 23) return 245; // old MIX cleared above
            if (schema == 22) return 235;
            if (schema == 21) return 233;
            if (schema == 20) return 233; // obsolete playback mode is ignored by ID
            if (schema == 19) return 229;
            if (schema == 18) return 226;
            if (schema == 17) return 214;
            if (schema == 16) return 214; // already migrated above
            if (schema == 15) return 208;
            if (schema == 14) return 204;
            if (schema == 13) return 199;
            if (schema == 12 || schema == 11) return 182;
            if (schema == 10) return 152;
            if (schema == 9) return 138;
            return -1;
        },
        isTargetAssignmentId, targetParameterId, juce::Identifier("editorZoomPercent"), hostState);
    if (result.failed()) return result;
    // Legacy choice 3 stays reserved for old host automation. In saved states
    // migrate it to Forward + Played so the visible Direction list has no Played.
    for (int bank=0; bank<bankCount; ++bank)
    {
        juce::ValueTree dir, mode;
        for (int i=0; i<state.getNumChildren(); ++i)
        {
            auto child=state.getChild(i);
            const auto id=child.getProperty("id").toString();
            if(id==bankId("sequencerDirection",bank)) dir=child;
            if(id==bankId("sequencerDirectionMode",bank)) mode=child;
        }
        if(dir.isValid() && mode.isValid() && static_cast<int>(dir.getProperty("value"))==3)
        {
            dir.setProperty("value",0,nullptr);
            if(static_cast<int>(mode.getProperty("value"))==0) mode.setProperty("value",3,nullptr);
        }
    }
    if (result.wasOk())
    {
        if(incomingSchema>=9 && incomingSchema<20)
        {
            // Old BUFFER could sound only when both GRAIN and BUF were on.
            // Preserve which effect was active; never enable an additional
            // serial stage accidentally when an old preset/project is loaded.
            const auto findField=[&state](const char* id)
            {
                for(int i=0;i<state.getNumChildren();++i)
                {
                    auto field=state.getChild(i);
                    if(field.hasType("PARAM")&&field.getProperty("id").toString()==id)return field;
                }
                return juce::ValueTree{};
            };
            auto orderField=findField("fxOrder");
            double oldOrder=0;
            if(hasSavedFxOrder)
            {
                if(!orderField.isValid()||!dca::presetState::number(orderField.getProperty("value"),oldOrder)
                    ||oldOrder<0||oldOrder>=transform::modules::legacyFxOrderCount||std::floor(oldOrder)!=oldOrder)
                    return juce::Result::fail("Invalid legacy FX order.");
                orderField.setProperty("value",transform::modules::migrateLegacyFxOrder(static_cast<int>(oldOrder)),nullptr);
            }
            auto grainField=findField("grainEnabled");
            auto bufferField=findField("grainBufferOn");
            const bool buffered=static_cast<double>(grainField.getProperty("value"))>=.5
                &&static_cast<double>(bufferField.getProperty("value"))>=.5;
            bufferField.setProperty("value",buffered?1:0,nullptr);
            if(buffered)
            {
                grainField.setProperty("value",0,nullptr);
                const std::array<std::pair<const char*,const char*>,4> mappings{{
                    {"grainPitch","bufferPitch"},{"grainMix","bufferMix"},
                    {"grainSize","bufferGrainSize"},{"grainDensity","bufferGrainDensity"}}};
                for(const auto& mapping:mappings)
                    findField(mapping.second).setProperty("value",findField(mapping.first).getProperty("value"),nullptr);
            }
            if(hostState&&static_cast<int>(module)==static_cast<int>(transform::modules::Id::grain)&&oldBufferPage)
                module=static_cast<int>(transform::modules::Id::buffer);
        }
        if(hostState)
        {
            state.setProperty("editorModule", module, nullptr);
            state.setProperty("waveAdvancedPage", advancedPage, nullptr);
            state.setProperty("bufferRhythmPage", incomingSchema>=20&&rhythmPage, nullptr);
        }
        state.setProperty("speakText",(incomingSchema==0||incomingSchema>=23)?speakText:juce::String(transform::speak::defaultText),nullptr);
        state.setProperty("fxSendPins",static_cast<int>(restoredPins),nullptr);
        if(waveData.toString().isNotEmpty())
        {
            state.setProperty("userWaveData",waveData,nullptr);
            state.setProperty("userWaveName",waveName.toString().substring(0,128),nullptr);
        }
    }
    return result;
}

juce::Result TransformAudioProcessor::loadPresetFromFile(
    const juce::File& presetFile)
{
    if (! presetFile.existsAsFile())
        return juce::Result::fail("The preset file no longer exists.");
    const auto parent = presetFile.getParentDirectory();
    const auto root = getPresetsDirectory();
    if (parent != root && ! parent.isAChildOf(root))
        return juce::Result::fail(
            "Presets must be loaded from the Transform Presets folder.");

    const auto xml = juce::XmlDocument::parse(presetFile);
    if (xml == nullptr || ! xml->hasTagName("TransformParameters"))
        return juce::Result::fail("This is not a Transform preset.");
    auto restored = juce::ValueTree::fromXml(*xml);
    if (const auto completed = completeCompatibleState(restored, false); completed.failed())
        return completed;

    if (!validateSequencerTargetState(restored))
        return juce::Result::fail("Invalid sequencer targets: each parameter may be assigned only once.");

    restored.removeProperty("currentPresetPath", nullptr);
    for (int i = restored.getNumChildren(); --i >= 0;)
        if (restored.getChild(i).hasType("MidiLearnMappings"))
            restored.removeChild(i, nullptr);
    stripInstanceProperties(restored);
    const juce::ScopedLock lock(midiStateLock);
    setSendPins(static_cast<transform::sendPins::Packed>(static_cast<int>(restored.getProperty("fxSendPins",0))));
    setSavedParameterState(restored);
    restoreUserWave(restored);
    parameters.replaceState(restored);
    pendingSharedReset.store(true,std::memory_order_release);
    restoreSpeakText(restored);
    for (int bank = 0; bank < transform::sequencer::bankCount; ++bank)
    {
        selectedWaveforms[static_cast<size_t>(bank)] = juce::jlimit(-1, 13, static_cast<int>(restored.getProperty("waveform" + juce::String(bank + 1), 4)));
        selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    }
    parameters.state.setProperty(
        "currentPresetPath", presetFile.getFullPathName(), nullptr);
    return juce::Result::ok();
}

bool TransformAudioProcessor::decodeUserWave(const juce::ValueTree& state, transform::wavetable::Cycle& result)
{
    if(!state.hasProperty("userWaveData"))
    {
        result=transform::wavetable::factoryCycle(transform::wavetable::sineWave);
        return true;
    }
    const auto encoded=state.getProperty("userWaveData").toString();
    if(encoded.length()!=transform::wavetable::cycleSize*4)return false;
    const auto bytes=encoded.toStdString();
    return transform::wavetable::decodeCycle(bytes.data(),bytes.size(),result);
}

void TransformAudioProcessor::restoreUserWave(const juce::ValueTree& state)
{
    transform::wavetable::Cycle samples{};
    if(decodeUserWave(state,samples))
        moduleChain.setUserWave(transform::wavetable::analyseCycle(samples));
}

void TransformAudioProcessor::restoreSpeakText(const juce::ValueTree& state)
{
    const auto text=state.getProperty("speakText",transform::speak::defaultText).toString().substring(0,transform::speak::maxTextLength);
    const auto utf8=text.toStdString();
    moduleChain.publishSpeak({transform::speak::compile(utf8,false),transform::speak::compile(utf8,true)},true);
    speakTextRevision.fetch_add(1,std::memory_order_release);
}

juce::String TransformAudioProcessor::getSpeakText() const
{
    const juce::ScopedLock lock(midiStateLock);
    return parameters.state.getProperty("speakText",transform::speak::defaultText).toString();
}

void TransformAudioProcessor::setSpeakText(const juce::String& incoming)
{
    const auto text=incoming.substring(0,transform::speak::maxTextLength);
    {
        const juce::ScopedLock lock(midiStateLock);
        if(parameters.state.getProperty("speakText",transform::speak::defaultText).toString()==text)return;
        parameters.state.setProperty("speakText",text,nullptr);
        const auto utf8=text.toStdString();
        moduleChain.publishSpeak({transform::speak::compile(utf8,false),transform::speak::compile(utf8,true)},false);
        speakTextRevision.fetch_add(1,std::memory_order_release);
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

juce::String TransformAudioProcessor::getUserWaveName() const
{
    const juce::ScopedLock lock(midiStateLock);
    return parameters.state.getProperty("userWaveName").toString();
}

juce::Result TransformAudioProcessor::importUserWave(const juce::File& file)
{
    using namespace transform::wavetable;
    if(!file.existsAsFile() || !file.hasFileExtension("wav"))
        return juce::Result::fail("Select a single-cycle WAV file.");
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if(!reader || reader->numChannels==0 || reader->lengthInSamples<4 || reader->lengthInSamples>65536)
        return juce::Result::fail("The WAV must contain one cycle of 4 to 65536 samples.");
    const int length=static_cast<int>(reader->lengthInSamples);
    const int channels=reader->numChannels>1?2:1;
    juce::AudioBuffer<float> samples(channels,length);
    if(!reader->read(&samples,0,length,0,true,channels>1))
        return juce::Result::fail("The WAV could not be read.");
    int channel=0;
    if(channels>1 && samples.getRMSLevel(1,0,length)>samples.getRMSLevel(0,0,length))channel=1;
    Cycle cycle{};
    // Periodic linear interpolation, with full-cycle integration when
    // downsampling to avoid aliasing narrow imported pulses.
    const double ratio=static_cast<double>(length)/cycleSize;
    for(int i=0;i<cycleSize;++i)
    {
        const int taps=juce::jmax(1,static_cast<int>(std::ceil(ratio)));
        double sum=0;
        for(int tap=0;tap<taps;++tap)
        {
            const double pos=i*ratio+ratio*tap/taps;
            const int a=juce::jmin(length-1,static_cast<int>(pos));
            const int b=(a+1)%length;
            const float frac=static_cast<float>(pos-a);
            sum+=samples.getSample(channel,a)*(1-frac)+samples.getSample(channel,b)*frac;
        }
        cycle[static_cast<std::size_t>(i)]=static_cast<float>(sum/taps);
    }
    if(!normalise(cycle))return juce::Result::fail("The WAV contains no usable waveform.");
    const auto encoded=encodeCycle(cycle);
    if(!decodeCycle(encoded.data(),encoded.size(),cycle))
        return juce::Result::fail("The waveform could not be encoded.");
    {
        const juce::ScopedLock lock(midiStateLock);
        parameters.state.setProperty("userWaveData",juce::String::fromUTF8(encoded.data(),static_cast<int>(encoded.size())),nullptr);
        parameters.state.setProperty("userWaveName",file.getFileNameWithoutExtension().substring(0,128),nullptr);
        moduleChain.setUserWave(analyseCycle(cycle));
    }
    if(auto* parameter=parameters.getParameter(info[wave].id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(userWave)));
        parameter->endChangeGesture();
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    return juce::Result::ok();
}

juce::File TransformAudioProcessor::getCurrentPresetFile() const
{
    const auto path = parameters.state.getProperty(
        "currentPresetPath", juce::String()).toString();
    return path.isEmpty() ? juce::File() : juce::File(path);
}

void TransformAudioProcessor::setSavedParameterState(const juce::ValueTree& state)
{
    const juce::ScopedLock lock(savedParameterStateLock);
    savedParameterState = state.createCopy();
    savedParameterState.removeProperty("currentPresetPath", nullptr);
}

std::optional<float> TransformAudioProcessor::getSavedParameterValue(
    const juce::String& parameterId) const
{
    const juce::ScopedLock lock(savedParameterStateLock);
    for (int index = 0; index < savedParameterState.getNumChildren(); ++index)
    {
        const auto child = savedParameterState.getChild(index);
        if (child.getProperty("id").toString() != parameterId)
            continue;
        const float value = child.getProperty("value").toString()
            .getFloatValue();
        return std::isfinite(value) ? std::optional<float>(value)
                                    : std::nullopt;
    }
    return std::nullopt;
}

juce::AudioProcessorValueTreeState::ParameterLayout
TransformAudioProcessor::createParameterLayout()
{
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;
    using APC = juce::AudioParameterChoice;
    using API = juce::AudioParameterInt;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;

    const auto percentageAttributes = juce::AudioParameterFloatAttributes()
        .withLabel("%");
    const auto targetDepthAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            return juce::String(juce::roundToInt(value * 100.0f)) + "%";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() * 0.01f;
        });
    const auto targetPhaseAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            return juce::String(juce::roundToInt(value * 360.0f)) + juce::String::fromUTF8("\xc2\xb0");
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() / 360.0f;
        });
    const auto sequencerDepthOffsetAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            const auto percent = value * 100.0f;
            return std::abs(percent) < 0.05f
                ? juce::String("0%")
                : juce::String(percent, 1) + "%";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() * 0.01f;
        });
    auto outputRange = juce::NormalisableRange<float>(-24.0f, 12.0f, 0.1f);
    outputRange.setSkewForCentre(0.0f);

    for (std::size_t moduleIndex=0;moduleIndex<transform::modules::index(transform::modules::Id::buffer);++moduleIndex)
    {
        const auto& module=transform::modules::info[moduleIndex];
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(module.parameterId, 1),
            juce::String(module.name) + " Enabled", false));
    }
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::mix, 1), "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 35.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float value, int)
            { return juce::String(2.0f * value - 100.0f, 1); })
            .withValueFromStringFunction([](const juce::String& text)
            { return juce::jlimit(0.0f, 100.0f, 50.0f + 0.5f * text.getFloatValue()); })));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::output, 1), "Output", outputRange,
        0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APB>(
        juce::ParameterID(ParameterIds::bypass, 1), "Internal Bypass", false));

    layout.push_back(std::make_unique<APB>(juce::ParameterID("sequencerMasterEnabled", 1), "Sequencer Master Enabled", true));
    const auto defaultSteps = transform::sequencer::makeWaveform(transform::sequencer::Waveform::sine, false);
    for (int bank = 0; bank < transform::sequencer::bankCount; ++bank)
    {
        const auto bankName = "SEQ " + juce::String(bank + 1);
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(transform::sequencer::bankId("sequencerEnabled", bank), 1), bankName + " Enabled", bank == 0));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(transform::sequencer::bankId("sequencerHostSync", bank), 1), bankName + " Host Sync", true));
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(transform::sequencer::bankId("sequencerRate", bank), 1), bankName + " Rate",
            juce::StringArray { "1/128", "1/64T", "1/64", "1/32T", "1/32",
                "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2T",
                "1/2", "1/1" }, 6));
        layout.push_back(std::make_unique<API>(
            juce::ParameterID(transform::sequencer::bankId("sequencerStart", bank), 1), bankName + " Start", 1,
            transform::sequencer::stepCount - 1, 1));
        layout.push_back(std::make_unique<API>(
            juce::ParameterID(transform::sequencer::bankId("sequencerEnd", bank), 1), bankName + " End", 2,
            transform::sequencer::stepCount, transform::sequencer::stepCount));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(transform::sequencer::bankId("sequencerRangeLink", bank), 1),
            bankName + " Range Link", false));
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(transform::sequencer::bankId("sequencerDirection", bank), 1), bankName + " Direction",
            juce::StringArray { "Forward", "Bounce", "Reverse", "Played", "Random", "Once" },
            0));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(transform::sequencer::bankId("sequencerBipolar", bank), 1), bankName + " Bipolar", false));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(transform::sequencer::bankId("sequencerUnipolarNegative", bank), 1),
            bankName + " Unipolar Negative", false));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(transform::sequencer::bankId("sequencerAttack", bank), 1), bankName + " Attack",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
            targetDepthAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(transform::sequencer::bankId("sequencerRelease", bank), 1), bankName + " Release",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
            targetDepthAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(transform::sequencer::bankId("sequencerPeak", bank), 1), bankName + " Depth",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
            sequencerDepthOffsetAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(transform::sequencer::bankId("sequencerMove", bank), 1), bankName + " Offset",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
            sequencerDepthOffsetAttributes));
        for (int step = 0; step < transform::sequencer::stepCount; ++step)
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(transform::sequencer::stepParameterId(step, bank), 1),
                bankName + " Step " + juce::String(step + 1),
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.0001f), defaultSteps[static_cast<size_t>(step)]));

        juce::StringArray targetNames { "None" };
        for (const auto& target : transform::sequencer::targets)
            targetNames.add(target.displayName);
        for (int slot = 0; slot < transform::sequencer::targetSlotCount; ++slot)
        {
            layout.push_back(std::make_unique<APC>(
                juce::ParameterID(transform::sequencer::targetParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1), targetNames, 0,
                juce::AudioParameterChoiceAttributes().withAutomatable(false)));
            layout.push_back(std::make_unique<APB>(
                juce::ParameterID(
                    transform::sequencer::targetEnabledParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Enabled", true));
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(
                    transform::sequencer::targetDepthParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Depth",
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f,
                targetDepthAttributes));
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(transform::sequencer::targetPhaseParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Phase",
                juce::NormalisableRange<float>(0.0f, 1.0f, 1.0f / 360.0f), 0.0f,
                targetPhaseAttributes));
        }

    }

    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerGateShortLength", 1),
        "Sequencer Gate Short Length",
        juce::NormalisableRange<float>(0.10f, 0.60f, 0.01f), 0.50f,
        targetDepthAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerGateLongLength", 1),
        "Sequencer Gate Long Length",
        juce::NormalisableRange<float>(0.65f, 0.95f, 0.01f), 0.90f,
        targetDepthAttributes));
    for (int step = 0; step < transform::sequencer::stepCount; ++step)
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(transform::sequencer::gateStepParameterId(step), 1),
            "Sequencer Gate Step " + juce::String(step + 1),
            juce::StringArray { "Off", "Short", "Long", "Rest" },
            static_cast<int>(transform::sequencer::GateStepMode::rest)));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("sequencerGateMode", 1), "Sequencer Gate Mode",
        juce::StringArray { "Input", "Effect", "Output", "Off" }, 0));

    const auto gateTimeAttributes = juce::AudioParameterFloatAttributes()
        .withLabel("ms")
        .withStringFromValueFunction([](float value, int) { return juce::String(value, 1) + " ms"; })
        .withValueFromStringFunction([](const juce::String& text) { return text.getFloatValue(); });
    for (const auto* id : { "sequencerGateAttack", "sequencerGateRelease" })
        layout.push_back(std::make_unique<APF>(juce::ParameterID(id, 1),
            juce::String(id) == "sequencerGateAttack" ? "Gate Attack" : "Gate Release",
            juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 2.0f, gateTimeAttributes));

    // Append new parameters; preserve existing parameter IDs and order.
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("pitchSemitones", 1), "Pitch Shift",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 1.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("st")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("pitchFine", 1), "Pitch Fine",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("ct")));
    juce::StringArray tuneKeys, tuneScales;
    for (const auto* name : transform::tune::keyNames) tuneKeys.add(name);
    for (const auto* name : transform::tune::scaleNames) tuneScales.add(name);
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("tuneKey", 1), "Tune Key", tuneKeys, 0));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("tuneScale", 1), "Tune Scale", tuneScales, 0));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("tuneAmount", 1), "Tune Amount",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("tuneSpeed", 1), "Tune Speed",
        juce::NormalisableRange<float>(0.0f, 200.0f, 1.0f), 40.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("pitchFormant", 1), "Pitch Formant",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("st")));
    for (std::size_t i = 0; i < transform::harmony::voiceCount; ++i)
    {
        const auto& voice = transform::harmony::info[i];
        const auto name = juce::String("Harmony ") + juce::String(static_cast<int>(i + 1));
        layout.push_back(std::make_unique<APB>(juce::ParameterID(transform::harmony::powerIds[i], 1), name + " Enabled", true));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(voice.intervalId, 1), name + " Interval",
            juce::NormalisableRange<float>(-24.0f, 24.0f, 1.0f), voice.defaultInterval,
            juce::AudioParameterFloatAttributes().withLabel("st")));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(voice.panId, 1), name + " Pan",
            juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f, percentageAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(voice.levelId, 1), name + " Level",
            juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(voice.formantId, 1), name + " Formant",
            juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("st")));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(voice.humanId, 1), name + " Humanise",
            juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(voice.delayId, 1), name + " Delay",
            juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    }
    juce::StringArray harmonyModes;
    for (const auto* name : transform::harmony::modeNames) harmonyModes.add(name);
    layout.push_back(std::make_unique<APC>(juce::ParameterID("harmonyMode", 1), "Harmony Mode", harmonyModes, 0));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("freqShift", 1), "Freq Shift",
        juce::NormalisableRange<float>(-2000.0f, 2000.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("freqOffset", 1), "Freq Stereo Offset",
        juce::NormalisableRange<float>(-1000.0f, 1000.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("freqFeedback", 1), "Freq Feedback",
        juce::NormalisableRange<float>(0.0f, 95.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("freqDelay", 1), "Freq Feedback Delay",
        juce::NormalisableRange<float>(1.0f, 100.0f, 0.1f), 20.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("freqBlend", 1), "Freq Blend",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f, percentageAttributes));
    juce::StringArray freqModes;
    for (const auto* name : transform::freq::modeNames) freqModes.add(name);
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("freqMode", 1), "Freq Sideband", freqModes, 0));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freqModRate", 1), "Freq Mod Rate",
        juce::NormalisableRange<float>(0.05f, 20.0f, 0.01f, 0.4f), 1.0f, juce::AudioParameterFloatAttributes().withLabel("Hz")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freqModDepth", 1), "Freq Mod Depth",
        juce::NormalisableRange<float>(0.0f, 1000.0f, 0.1f, 0.5f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("Hz")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freqPhase", 1), "Freq Phase",
        juce::NormalisableRange<float>(-180.0f, 180.0f, 1.0f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("deg")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freqCutoff", 1), "Freq Feedback LP",
        juce::NormalisableRange<float>(100.0f, 20000.0f, 1.0f, 0.4f), 12000.0f, juce::AudioParameterFloatAttributes().withLabel("Hz")));
    layout.push_back(std::make_unique<APB>(juce::ParameterID("freqSync", 1), "Freq Delay Sync", false));
    layout.push_back(std::make_unique<APB>(juce::ParameterID("freqRelative", 1), "Freq Relative Shift", false));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freqRelativeShift", 1), "Freq Relative Amount",
        juce::NormalisableRange<float>(-200.0f, 200.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freqDivision", 1), "Freq Delay Division",
        juce::NormalisableRange<float>(1.0f, 8.0f, 1.0f), 3.0f));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("freezePitch", 1), "Freeze Pitch",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("st")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("freezeSize", 1), "Freeze Size",
        juce::NormalisableRange<float>(20.0f, 500.0f, 1.0f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("freezePosition", 1), "Freeze Position",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("freezeBlend", 1), "Freeze Blend",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freezeDensity", 1), "Freeze Density",
        juce::NormalisableRange<float>(2.0f, 8.0f, 1.0f), 2.0f, juce::AudioParameterFloatAttributes().withLabel("gr")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freezeSmooth", 1), "Freeze Smooth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freezeDrift", 1), "Freeze Drift",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freezeCapture", 1), "Freeze Capture",
        juce::NormalisableRange<float>(100.0f, 8000.0f, 1.0f, 0.5f), 2000.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freezeFormant", 1), "Freeze Formant",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("st")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freezeAttack", 1), "Freeze Attack",
        juce::NormalisableRange<float>(1.0f, 500.0f, 1.0f, 0.5f), 15.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freezeRelease", 1), "Freeze Release",
        juce::NormalisableRange<float>(1.0f, 1000.0f, 1.0f, 0.5f), 15.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("freezeGlide", 1), "Freeze Glide",
        juce::NormalisableRange<float>(0.0f, 500.0f, 1.0f, 0.5f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    for (std::size_t i=0;i<transform::grain::mainCount;++i)
    {
        const auto& p=transform::grain::info[i];
        const auto range = juce::NormalisableRange<float>(p.low, p.high, p.step, p.skew);
        if (juce::String(p.id) == "grainSync")
        {
            layout.push_back(std::make_unique<APB>(juce::ParameterID(p.id, 1), "Grain Density Sync", false));
            continue;
        }
        const bool grainDivision = juce::String(p.id) == "grainDivision";
        const bool grainSnap = juce::String(p.id) == "grainSnap";
        auto attributes = juce::AudioParameterFloatAttributes().withLabel(p.unit);
        if (grainDivision || grainSnap)
            attributes = attributes.withStringFromValueFunction([grainDivision](float value, int)
            {
                const auto index = static_cast<std::size_t>(juce::jlimit(grainDivision ? 1 : 0, grainDivision ? transform::grain::divisionCount : 7, juce::roundToInt(value)));
                return juce::String(grainDivision ? transform::grain::divisionNames[index - 1] : transform::grain::snapNames[index]);
            }).withValueFromStringFunction([grainDivision](const juce::String& text)
            {
                for (int i = grainDivision ? 1 : 0; i <= (grainDivision ? transform::grain::divisionCount : 7); ++i)
                    if (text.trim().equalsIgnoreCase(grainDivision ? transform::grain::divisionNames[static_cast<std::size_t>(i - 1)] : transform::grain::snapNames[static_cast<std::size_t>(i)]))
                        return static_cast<float>(i);
                return grainDivision ? static_cast<float>(transform::grain::defaultDivision) : 0.0f;
            });
        layout.push_back(std::make_unique<APF>(juce::ParameterID(p.id, 1), grainDivision ? juce::String("Grain Density Division") : juce::String("Grain ") + transform::grain::helpName(p), range, p.initial, attributes));
    }
    juce::StringArray freezeVoiceModes;
    for (const auto* name : transform::freeze::voiceModeNames) freezeVoiceModes.add(name);
    layout.push_back(std::make_unique<APC>(juce::ParameterID("freezeVoiceMode", 1), "Freeze Voice Mode", freezeVoiceModes, 0));
    juce::StringArray freezeAlgorithms;
    for (const auto* name : transform::freeze::algorithmNames) freezeAlgorithms.add(name);
    layout.push_back(std::make_unique<APC>(juce::ParameterID("freezeAlgorithm", 1), "Freeze Algorithm", freezeAlgorithms, 0));
    juce::StringArray freezeModes, freezeDirections;
    for (const auto* name : transform::freeze::modeNames) freezeModes.add(name);
    for (const auto* name : transform::freeze::directionNames) freezeDirections.add(name);
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("freezeMode", 1), "Freeze Mode", freezeModes, 0));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("freezeDirection", 1), "Freeze Direction", freezeDirections, 0));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("morphHarmonics", 1), "Morph Harmonics",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 50.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("morphTimbre", 1), "Morph Timbre",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 50.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("morphSub", 1), "Morph Sub",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("morphResponse", 1), "Morph Response",
        juce::NormalisableRange<float>(5.0f, 200.0f, 1.0f), 30.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("morphBlend", 1), "Morph Blend",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("morphDensity", 1), "Morph Density",
        juce::NormalisableRange<float>(1.0f, 16.0f, 1.0f), 6.0f));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("morphSmear", 1), "Morph Smear",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("morphModRate", 1), "Morph Mod Rate",
        juce::NormalisableRange<float>(0.05f, 20.0f, 0.01f, 0.5f), 1.0f, juce::AudioParameterFloatAttributes().withLabel("Hz")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("morphModDepth", 1), "Morph Mod Depth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    juce::StringArray morphModes;
    for (const auto* name : transform::morph::modeNames) morphModes.add(name);
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("morphMode", 1), "Morph Mode", morphModes, 0));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderAttack", 1), "Vocoder Attack",
        juce::NormalisableRange<float>(1.0f, 100.0f, 1.0f), 5.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderRelease", 1), "Vocoder Release",
        juce::NormalisableRange<float>(10.0f, 500.0f, 1.0f), 45.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderFormant", 1), "Vocoder Formant",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("st")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderWidth", 1), "Vocoder Width",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderNoise", 1), "Vocoder Noise",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderBlend", 1), "Vocoder Blend",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderBandwidth", 1), "Vocoder Bandwidth",
        juce::NormalisableRange<float>(50.0f, 200.0f, 0.1f), 100.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderDetune", 1), "Vocoder Detune",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("ct")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderUnvoiced", 1), "Vocoder Unvoiced",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 65.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderShift", 1), "Vocoder Shift",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("st")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderContour", 1), "Vocoder Contour",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderCompand", 1), "Vocoder Compand",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderModIn", 1), "Vocoder Modulator Input",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderCarIn", 1), "Vocoder Carrier Input",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderHarmonic", 1), "Vocoder Harmonic",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("vocoderSub", 1), "Vocoder Sub",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    juce::StringArray vocoderCarriers, vocoderBandChoices;
    for (const auto* name : transform::vocoder::carrierNames) vocoderCarriers.add(name);
    for (const auto* name : transform::vocoder::bandNames) vocoderBandChoices.add(name);
    layout.push_back(std::make_unique<APC>(juce::ParameterID("vocoderCarrier", 1), "Vocoder Carrier", vocoderCarriers, 0));
    layout.push_back(std::make_unique<APC>(juce::ParameterID("vocoderBands", 1), "Vocoder Bands", vocoderBandChoices, 3));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("deEssFrequency", 1), "De-ess Frequency",
        juce::NormalisableRange<float>(2000.0f, 12000.0f, 1.0f), 6500.0f, juce::AudioParameterFloatAttributes().withLabel("Hz")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("deEssThreshold", 1), "De-ess Threshold",
        juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f), -24.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("deEssRange", 1), "De-ess Range",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("deEssAttack", 1), "De-ess Attack",
        juce::NormalisableRange<float>(0.1f, 20.0f, 0.1f), 2.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("deEssRelease", 1), "De-ess Release",
        juce::NormalisableRange<float>(10.0f, 500.0f, 1.0f), 80.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("deEssBandwidth", 1), "De-ess Bandwidth",
        juce::NormalisableRange<float>(25.0f, 200.0f, 0.1f), 100.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("deEssAdaptive", 1), "De-ess Adaptive",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    juce::StringArray deEssModes, deEssMonitors;
    for (const auto* name : transform::deess::modeNames) deEssModes.add(name);
    for (const auto* name : transform::deess::monitorNames) deEssMonitors.add(name);
    layout.push_back(std::make_unique<APC>(juce::ParameterID("deEssMode", 1), "De-ess Mode", deEssModes, 0));
    layout.push_back(std::make_unique<APC>(juce::ParameterID("deEssMonitor", 1), "De-ess Monitor", deEssMonitors, 0));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("channelGate", 1), "Channel Gate",
        juce::NormalisableRange<float>(-80.0f, -20.0f, 0.1f), -80.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("channelComp", 1), "Channel Compressor",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("channelLowCut", 1), "Channel Low Cut",
        juce::NormalisableRange<float>(0.0f, 300.0f, 1.0f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("Hz")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("channelLow", 1), "Channel Low",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("channelMid", 1), "Channel Mid",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("channelHigh", 1), "Channel High",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("channelPresence", 1), "Channel Presence",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("channelThreshold", 1), "Channel Threshold",
        juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f), -42.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("channelRatio", 1), "Channel Ratio",
        juce::NormalisableRange<float>(1.0f, 20.0f, 0.1f), 8.0f, juce::AudioParameterFloatAttributes().withLabel(":1")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("channelAttack", 1), "Channel Attack",
        juce::NormalisableRange<float>(0.1f, 100.0f, 0.1f), 3.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("channelRelease", 1), "Channel Release",
        juce::NormalisableRange<float>(10.0f, 1000.0f, 1.0f), 100.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("channelSaturation", 1), "Channel Saturation",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("tuneTolerance", 1), "Tune Tolerance",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("ct")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("tuneVibrato", 1), "Tune Vibrato",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("tuneReference", 1), "Tune Reference",
        juce::NormalisableRange<float>(400.0f, 480.0f, 0.1f), 440.0f, juce::AudioParameterFloatAttributes().withLabel("Hz")));
    for (std::size_t i = 0; i < transform::tune::customIds.size(); ++i)
        layout.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID(transform::tune::customIds[i], 1),
            juce::String("Tune Note ") + transform::tune::keyNames[i], true));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("pitchPreserve", 1), "Pitch Preserve",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("pitchGlide", 1), "Pitch Glide",
        juce::NormalisableRange<float>(0.0f, 500.0f, 1.0f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("pitchDetune", 1), "Pitch Detune",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel("ct")));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("pitchTransient", 1), "Pitch Transient",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("pitchBlend", 1), "Pitch Blend",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(juce::ParameterID("pitchFeedback", 1), "Pitch Feedback",
        juce::NormalisableRange<float>(0.0f, 95.0f, 0.1f), 0.0f, percentageAttributes));
    juce::StringArray pitchAlgorithms;
    for (const auto* name : transform::pitch::algorithmNames) pitchAlgorithms.add(name);
    layout.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("pitchAlgorithm", 1), "Pitch Algorithm", pitchAlgorithms, 0));
    const auto addCreative = [&layout](const auto& info, const juce::String& prefix)
    {
        for (const auto& p : info)
        {
            const juce::String id(p.id);
            const juce::String name=prefix + (id.endsWith("Division") ? "Rate Division" : transform::grain::helpName(p));
            if(id=="waveTableWave")
            {
                juce::StringArray choices;
                for(const auto* choice:transform::wavetable::names) choices.add(choice);
                layout.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(p.id,1),name,choices,transform::wavetable::sineWave));
                continue;
            }
            if(id=="waveTableCarrierMode")
            {
                juce::StringArray choices;
                for(const auto* choice:transform::wavetable::carrierNames) choices.add(choice);
                layout.push_back(std::make_unique<juce::AudioParameterChoice>(
                    juce::ParameterID(p.id,1),name,choices,transform::wavetable::trackedCarrier));
                continue;
            }
            if(id.endsWith("Sync"))
            {
                layout.push_back(std::make_unique<APB>(juce::ParameterID(p.id,1),name,false));
                continue;
            }
            auto attributes=juce::AudioParameterFloatAttributes().withLabel(p.unit);
            if(id.endsWith("Division") || id=="talkWave")
            {
                const bool division=id.endsWith("Division");
                attributes=attributes.withStringFromValueFunction([division](float value,int)
                {
                    const auto index=static_cast<std::size_t>(juce::jlimit(0,division?11:5,juce::roundToInt(value)-(division?1:0)));
                    return juce::String(division?transform::grain::divisionNames[index]:transform::creative::waves[index]);
                }).withValueFromStringFunction([division](const juce::String& text)
                {
                    for(int i=0;i<(division?12:6);++i)
                        if(text.trim().equalsIgnoreCase(division?transform::grain::divisionNames[static_cast<std::size_t>(i)]:transform::creative::waves[static_cast<std::size_t>(i)]))
                            return static_cast<float>(i+(division?1:0));
                    return division?5.0f:3.0f;
                });
            }
            if(id=="waveTableIntervalMix")
            {
                attributes=attributes.withStringFromValueFunction([](float value,int)
                {
                    const float signedValue=2.0f*value-100.0f;
                    return std::abs(signedValue)<.05f?juce::String("0%"):juce::String(signedValue,1)+"%";
                }).withValueFromStringFunction([](const juce::String& text)
                {
                    return juce::jlimit(0.0f,100.0f,50.0f+.5f*text.getFloatValue());
                });
            }
            if(id=="waveTableCarrierNote")
            {
                attributes=attributes.withStringFromValueFunction([](float value,int)
                {
                    return juce::MidiMessage::getMidiNoteName(juce::roundToInt(value),true,true,4);
                }).withValueFromStringFunction([](const juce::String& text)
                {
                    using namespace transform::wavetable;
                    for(int n=minimumCarrierNote;n<=maximumCarrierNote;++n)
                        if(text.trim().equalsIgnoreCase(juce::MidiMessage::getMidiNoteName(n,true,true,4)))
                            return static_cast<float>(n);
                    const auto clean=text.trim();
                    return clean.isNotEmpty() && clean.containsOnly("0123456789")
                        ?static_cast<float>(juce::jlimit(minimumCarrierNote,maximumCarrierNote,clean.getIntValue()))
                        :static_cast<float>(defaultCarrierNote);
                });
            }
            if(id=="waveTableAttack" || id=="waveTableRelease")
                attributes=attributes.withStringFromValueFunction([](float value,int)
                {
                    return value<.5f?juce::String("AUTO"):juce::String(value,0)+" ms";
                }).withValueFromStringFunction([](const juce::String& text)
                {
                    return text.trim().equalsIgnoreCase("AUTO")?0.0f:text.getFloatValue();
                });
            layout.push_back(std::make_unique<APF>(juce::ParameterID(p.id,1),name,
                juce::NormalisableRange<float>(p.low,p.high,p.step,p.skew),p.initial,attributes));
        }
    };
    addCreative(transform::creative::spectralInfo,"Spectral ");
    addCreative(transform::creative::talkInfo,"Talk Box ");
    layout.push_back(std::make_unique<API>(juce::ParameterID("fxOrder",1),"FX Processing Order",0,
        transform::modules::fxOrderCount-1,0));
    addCreative(transform::wavetable::info,"Wavetable ");
    // Append the buffer parameters after all prior parameters so automation
    // IDs AND the original host parameter ordering remain unchanged.
    for(std::size_t index=transform::grain::mainCount;index<transform::grain::info.size();++index)
    {
        using namespace transform::grain;
        const auto& p=info[index];
        const auto fullName=juce::String(helpName(p));
        const auto hostName=index==bufferOn?juce::String("Buffer Enabled"):
            (fullName.startsWithIgnoreCase("Buffer ")?fullName:juce::String("Buffer ")+fullName);
        if(index==bufferOn||index==hold||index==loop||index==lengthSync)
        {
            layout.push_back(std::make_unique<APB>(juce::ParameterID(p.id,1),hostName,p.initial>=.5f));
            continue;
        }
        juce::StringArray choices;
        const auto appendChoices=[&](const auto& names){for(const auto* name:names)choices.add(name);};
        if(index==direction)appendChoices(directionNames);
        else if(index==trigger)appendChoices(triggerNames);
        else if(index==holdMode)appendChoices(holdNames);
        if(index==captureGrid||index==refresh||index==lengthGrid)
        {
            const bool lengthDivision=index==lengthGrid;
            const auto attributes=juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction([lengthDivision](float value,int)
                {
                    return juce::String(transform::grain::clockNames[static_cast<std::size_t>(
                        juce::jlimit(lengthDivision?1:0,transform::grain::clockLast,juce::roundToInt(value)))]);
                }).withValueFromStringFunction([lengthDivision](const juce::String& value)
                {
                    for(int i=lengthDivision?1:0;i<=transform::grain::clockLast;++i)
                        if(value.trim().equalsIgnoreCase(transform::grain::clockNames[static_cast<std::size_t>(i)]))
                            return static_cast<float>(i);
                    return lengthDivision?static_cast<float>(transform::grain::defaultLengthDivision):0.f;
                });
            layout.push_back(std::make_unique<APF>(juce::ParameterID(p.id,1),hostName,
                juce::NormalisableRange<float>(p.low,p.high,p.step,p.skew),p.initial,attributes));
            continue;
        }
        if(!choices.isEmpty())
        {
            layout.push_back(std::make_unique<APC>(juce::ParameterID(p.id,1),hostName,choices,static_cast<int>(p.initial)));
            continue;
        }
        layout.push_back(std::make_unique<APF>(juce::ParameterID(p.id,1),hostName,
            juce::NormalisableRange<float>(p.low,p.high,p.step,p.skew),p.initial,
            juce::AudioParameterFloatAttributes().withLabel(p.unit)));
    }
    // The four BUFFER parameters retain their original IDs and indices.
    // The former last, non-sequencable playback-mode parameter is removed.
    for(std::size_t bufferIndex=0;bufferIndex<transform::buffer::info.size();++bufferIndex)
    {
        const auto& p=transform::buffer::info[bufferIndex];
        layout.push_back(std::make_unique<APF>(juce::ParameterID(p.id,1),p.fullName,
            juce::NormalisableRange<float>(p.low,p.high,p.step,p.skew),p.initial,
            juce::AudioParameterFloatAttributes().withLabel(p.unit)));
    }
    // Append new speech parameters; preserve every existing host index.
    layout.push_back(std::make_unique<APB>(juce::ParameterID("speakEnabled",1),"Speak Enabled",false));
    const auto addSpeechParameter=[&layout](const transform::speak::Parameter& speechParameter)
    {
        layout.push_back(std::make_unique<APF>(juce::ParameterID(speechParameter.id,1),speechParameter.fullName,
            juce::NormalisableRange<float>(speechParameter.low,speechParameter.high,speechParameter.step,speechParameter.skew),
            speechParameter.initial,juce::AudioParameterFloatAttributes().withLabel(speechParameter.unit)));
    };
    for(std::size_t speechIndex=0;speechIndex<transform::speak::voiceCharacter;++speechIndex)
        addSpeechParameter(transform::speak::info[speechIndex]);
    layout.push_back(std::make_unique<APC>(juce::ParameterID("speakPhonetic",1),"Speech Input",
        juce::StringArray{"Text","Phonetic"},0));
    layout.push_back(std::make_unique<APC>(juce::ParameterID("speakSing",1),"Speech Mode",
        juce::StringArray{"Speech","Sing"},0));
    addSpeechParameter(transform::speak::info[transform::speak::voiceCharacter]);
    addSpeechParameter(transform::speak::info[transform::speak::sibilance]);
    for(const auto& send:transform::modules::sendInfo)
        layout.push_back(std::make_unique<APF>(juce::ParameterID(send.id,1),send.name,
            juce::NormalisableRange<float>(0.0f,100.0f,0.1f),0.0f,
            juce::AudioParameterFloatAttributes().withLabel("%")));
    for(int bank=0;bank<transform::sequencer::bankCount;++bank)
    {
        const auto bankName="SEQ "+juce::String(bank+1);
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(transform::sequencer::bankId("sequencerDirectionMode", bank), 1), bankName + " Direction Mode",
            juce::StringArray { "Normal", "Env Played", "Env Step", "Played", "Step" }, 0));
    }
    // Envelope follower is independent of the three sequencer banks and Gate.
    const auto envFloat = [&](const char* id, const char* name, float lo, float hi, float interval, float def,
                              const char* unit, int decimals, bool skew)
    {
        auto range = juce::NormalisableRange<float>(lo, hi, interval);
        if (skew) range.setSkewForCentre(std::sqrt(lo * hi));
        const juce::String suffix(unit);
        auto attrs = juce::AudioParameterFloatAttributes().withLabel(suffix)
            .withStringFromValueFunction([suffix, decimals](float v, int) { return juce::String(v, v==0.0f?0:decimals) + suffix; })
            .withValueFromStringFunction([](const juce::String& text) { return text.getFloatValue(); });
        layout.push_back(std::make_unique<APF>(juce::ParameterID(id, 1), name, range, def, attrs));
    };
    envFloat("envSensitivity", "Envelope Sensitivity", -24, 24, 0.1f, 0, " dB", 1, false);
    envFloat("envAttack", "Envelope Attack", 1, 500, 0.1f, 10, " ms", 1, true);
    envFloat("envRelease", "Envelope Release", 1, 2000, 0.1f, 80, " ms", 1, true);
    envFloat("envHP", "Envelope Detection HP", 20, 20000, 1, 20, " Hz", 0, true);
    envFloat("envLP", "Envelope Detection LP", 20, 20000, 1, 20000, " Hz", 0, true);
    envFloat("envDepth", "Envelope Depth", -100, 100, 0.1f, 100, "%", 1, false);
    layout.push_back(std::make_unique<APB>(juce::ParameterID("envEnabled", 1), "Envelope On", false));
    layout.push_back(std::make_unique<APB>(juce::ParameterID("envExternal", 1), "Envelope External", false));
    juce::StringArray envTargetNames { "None" };
    for (int choice = 1; choice <= static_cast<int>(transform::sequencer::targets.size()); ++choice)
        envTargetNames.add(transform::sequencer::targetName(choice));
    for (int slot = 0; slot < transform::envelope::slotCount; ++slot)
    {
        using namespace transform::sequencer;
        layout.push_back(std::make_unique<APC>(juce::ParameterID(envTargetId(slot), 1),
            "Envelope Target " + juce::String(slot+1), envTargetNames, 0,
            juce::AudioParameterChoiceAttributes().withAutomatable(false)));
        layout.push_back(std::make_unique<APB>(juce::ParameterID(envTargetEnabledId(slot), 1),
            "Envelope Target " + juce::String(slot+1) + " Enabled", true));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(envTargetDepthId(slot), 1),
            "Envelope Target " + juce::String(slot+1) + " Depth",
            juce::NormalisableRange<float>(0, 1, 0.0005f), 1.0f,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction([](float v, int) { return juce::String(v*200.0f-100.0f, v==0.5f?0:1)+"%"; })
                .withValueFromStringFunction([](const juce::String& v) { return (v.getFloatValue()+100.0f)/200.0f; })));
    }
    return { layout.begin(), layout.end() };
}

void TransformAudioProcessor::bindParameterPointers()
{
    const auto bind = [this](const juce::String& id)
    {
        auto* value = parameters.getRawParameterValue(id);
        jassert(value != nullptr);
        return value;
    };
    for (size_t i = 0; i < transform::modules::count; ++i)
        raw.moduleEnabled[i] = bind(transform::modules::info[i].parameterId);
    raw.pitchSemitones = bind("pitchSemitones");
    raw.pitchFine = bind("pitchFine");
    raw.pitchFormant = bind("pitchFormant");
    raw.pitchExtra = { bind("pitchPreserve"), bind("pitchGlide"), bind("pitchDetune"), bind("pitchTransient"),
                       bind("pitchBlend"), bind("pitchFeedback") };
    raw.pitchAlgorithm = bind("pitchAlgorithm");
    for (std::size_t i = 0; i < transform::harmony::voiceCount; ++i)
    {
        const auto& voice = transform::harmony::info[i];
        raw.harmonyPower[i] = bind(transform::harmony::powerIds[i]);
        raw.harmony[i] = { bind(voice.intervalId), bind(voice.panId), bind(voice.levelId), bind(voice.formantId), bind(voice.humanId), bind(voice.delayId) };
    }
    raw.freq = { bind("freqShift"), bind("freqOffset"), bind("freqFeedback"), bind("freqDelay"), bind("freqBlend") };
    raw.freqMode = bind("freqMode");
    raw.freqExtra = { bind("freqModRate"), bind("freqModDepth"), bind("freqPhase"), bind("freqCutoff") };
    raw.freqSync = bind("freqSync");
    raw.freqRelative = bind("freqRelative");
    raw.freqRelativeShift = bind("freqRelativeShift");
    raw.freqDivision = bind("freqDivision");
    raw.harmonyMode = bind("harmonyMode");
    for (std::size_t i = 0; i < raw.grain.size(); ++i) raw.grain[i] = bind(transform::grain::info[i].id);
    for (std::size_t i = 0; i < raw.bufferTexture.size(); ++i) raw.bufferTexture[i] = bind(transform::buffer::info[i].id);
    raw.freeze = { bind("freezePitch"), bind("freezeSize"), bind("freezePosition"), bind("freezeBlend") };
    raw.freezeExtra = { bind("freezeDensity"), bind("freezeSmooth"), bind("freezeDrift"), bind("freezeCapture") };
    raw.freezeMode = bind("freezeMode");
    raw.freezeDirection = bind("freezeDirection");
    raw.freezeAlgorithm = bind("freezeAlgorithm");
    raw.freezeVoiceMode = bind("freezeVoiceMode"); raw.freezeGlide = bind("freezeGlide");
    raw.freezeCreative = { bind("freezeFormant"), bind("freezeAttack"), bind("freezeRelease") };
    raw.morph = { bind("morphHarmonics"), bind("morphTimbre"), bind("morphSub"), bind("morphResponse"), bind("morphBlend") };
    raw.morphExtra = { bind("morphDensity"), bind("morphSmear"), bind("morphModRate"), bind("morphModDepth") };
    raw.fxOrder=bind("fxOrder");
    for(std::size_t i=0;i<raw.speak.size();++i)raw.speak[i]=bind(transform::speak::info[i].id);
    raw.speakPhonetic=bind("speakPhonetic");raw.speakSing=bind("speakSing");
    for(std::size_t i=0;i<raw.sends.size();++i) raw.sends[i]=bind(transform::modules::sendInfo[i].id);
    raw.morphMode = bind("morphMode");
    for(std::size_t i=0;i<raw.spectral.size();++i) raw.spectral[i]=bind(transform::creative::spectralInfo[i].id);
    for(std::size_t i=0;i<raw.wavetable.size();++i) raw.wavetable[i]=bind(transform::wavetable::info[i].id);
    for(std::size_t i=0;i<raw.talk.size();++i) raw.talk[i]=bind(transform::creative::talkInfo[i].id);
    raw.vocoder = { bind("vocoderAttack"), bind("vocoderRelease"), bind("vocoderFormant"), bind("vocoderWidth"), bind("vocoderNoise"), bind("vocoderBlend") };
    raw.vocoderExtra = { bind("vocoderBandwidth"), bind("vocoderDetune"), bind("vocoderUnvoiced") };
    raw.vocoderCarrier = bind("vocoderCarrier");
    raw.vocoderTone = { bind("vocoderShift"), bind("vocoderContour"), bind("vocoderCompand"), bind("vocoderModIn"), bind("vocoderCarIn"), bind("vocoderHarmonic"), bind("vocoderSub") };
    raw.vocoderBands = bind("vocoderBands");
    raw.deEss = { bind("deEssFrequency"), bind("deEssThreshold"), bind("deEssRange"), bind("deEssAttack"), bind("deEssRelease"), bind("deEssBandwidth"), bind("deEssAdaptive") };
    raw.deEssMode = bind("deEssMode");
    raw.deEssMonitor = bind("deEssMonitor");
    raw.channel = { bind("channelGate"), bind("channelComp"), bind("channelLowCut"), bind("channelLow"), bind("channelMid"), bind("channelHigh"), bind("channelPresence"), bind("channelThreshold"), bind("channelRatio"), bind("channelAttack"), bind("channelRelease"), bind("channelSaturation") };
    raw.tuneKey = bind("tuneKey");
    raw.tuneScale = bind("tuneScale");
    raw.tuneAmount = bind("tuneAmount");
    raw.tuneSpeed = bind("tuneSpeed");
    raw.tuneTolerance = bind("tuneTolerance");
    raw.tuneVibrato = bind("tuneVibrato");
    raw.tuneReference = bind("tuneReference");
    for (std::size_t i = 0; i < raw.tuneCustom.size(); ++i) raw.tuneCustom[i] = bind(transform::tune::customIds[i]);
    raw.mix = bind(ParameterIds::mix);
    raw.output = bind(ParameterIds::output);
    raw.bypass = bind(ParameterIds::bypass);
    masterSequencerEnabled = bind("sequencerMasterEnabled");
    for (int bank = 0; bank < transform::sequencer::bankCount; ++bank)
    {
        auto& bankRaw = bank == 0 ? raw : extraBanks[static_cast<size_t>(bank - 1)];
        bankRaw.sequencerEnabled = bind(transform::sequencer::bankId("sequencerEnabled", bank));
        bankRaw.sequencerHostSync = bind(transform::sequencer::bankId("sequencerHostSync", bank));
        bankRaw.sequencerRate = bind(transform::sequencer::bankId("sequencerRate", bank));
        bankRaw.sequencerStart = bind(transform::sequencer::bankId("sequencerStart", bank));
        bankRaw.sequencerEnd = bind(transform::sequencer::bankId("sequencerEnd", bank));
        bankRaw.sequencerDirection = bind(transform::sequencer::bankId("sequencerDirection", bank));
        bankRaw.sequencerDirectionMode = bind(transform::sequencer::bankId("sequencerDirectionMode", bank));
        bankRaw.sequencerBipolar = bind(transform::sequencer::bankId("sequencerBipolar", bank));
        bankRaw.sequencerUnipolarNegative = bind(transform::sequencer::bankId("sequencerUnipolarNegative", bank));
        bankRaw.sequencerAttack = bind(transform::sequencer::bankId("sequencerAttack", bank));
        bankRaw.sequencerRelease = bind(transform::sequencer::bankId("sequencerRelease", bank));
        bankRaw.sequencerPeak = bind(transform::sequencer::bankId("sequencerPeak", bank));
        bankRaw.sequencerMove = bind(transform::sequencer::bankId("sequencerMove", bank));
        for (int step = 0; step < transform::sequencer::stepCount; ++step)
        {
            const auto index = static_cast<size_t>(step);
            bankRaw.sequencerSteps[index] = bind(
                transform::sequencer::stepParameterId(step, bank));
        }
        for (int slot = 0; slot < transform::sequencer::targetSlotCount; ++slot)
        {
            const auto index = static_cast<size_t>(slot);
            bankRaw.sequencerTargets[index] = bind(
                transform::sequencer::targetParameterId(slot, bank));
            bankRaw.sequencerTargetEnabled[index] = bind(
                transform::sequencer::targetEnabledParameterId(slot, bank));
            bankRaw.sequencerTargetDepth[index] = bind(
                transform::sequencer::targetDepthParameterId(slot, bank));
            bankRaw.sequencerTargetPhase[index] = bind(transform::sequencer::targetPhaseParameterId(slot, bank));
        }
    }
    raw.sequencerGateShortLength = bind("sequencerGateShortLength");
    raw.sequencerGateLongLength = bind("sequencerGateLongLength");
    raw.sequencerGateAttack = bind("sequencerGateAttack");
    raw.sequencerGateRelease = bind("sequencerGateRelease");
    raw.sequencerGateMode = bind("sequencerGateMode");
    for (int step = 0; step < transform::sequencer::stepCount; ++step)
        raw.sequencerGateSteps[static_cast<size_t>(step)] = bind(transform::sequencer::gateStepParameterId(step));
    const std::array<const char*, 8> envIds { "envSensitivity","envAttack","envRelease","envHP","envLP","envDepth","envEnabled","envExternal" };
    for (size_t i=0; i<envIds.size(); ++i) envControls[i] = bind(envIds[i]);
    for (int i=0; i<transform::envelope::slotCount; ++i)
    {
        envChoices[static_cast<size_t>(i)] = bind(transform::sequencer::envTargetId(i));
        envDepths[static_cast<size_t>(i)] = bind(transform::sequencer::envTargetDepthId(i));
        envEnabledSlots[static_cast<size_t>(i)] = bind(transform::sequencer::envTargetEnabledId(i));
    }
    for (size_t target = 0; target < transform::sequencer::targets.size(); ++target)
    {
        const auto& info = transform::sequencer::targets[target];
        auto* parameter = parameters.getParameter(info.parameterId);
        sequencerTargetParameters[target] = parameter;
        using Response = transform::sequencer::TargetResponse;
        const bool mirrored = info.response == Response::mirrored ||
            (info.response == Response::automatic &&
                (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr ||
                 dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr));
        // Cache the legal number of states once, outside the audio callback.
        // Explicit float-backed radio selectors have a linear integer range.
        if (mirrored && parameter != nullptr)
        {
            if (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr)
                sequencerSelectorChoiceCounts[target] = 2;
            else if (dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr)
                sequencerSelectorChoiceCounts[target] = parameter->getNumSteps();
            else
            {
                const auto& range = parameter->getNormalisableRange();
                sequencerSelectorChoiceCounts[target] = range.interval > 0.0f
                    ? juce::jmax(1, juce::roundToInt((range.end-range.start)/range.interval)+1) : 0;
            }
        }
    }
}

float TransformAudioProcessor::load(const std::atomic<float>* value) noexcept
{
    const float loaded = value != nullptr
        ? value->load(std::memory_order_relaxed) : 0.0f;
    return std::isfinite(loaded) ? loaded : 0.0f;
}

transform::sequencer::TargetLayout TransformAudioProcessor::sequencerTargetLayout() const noexcept
{
    transform::sequencer::TargetLayout layout;
    for (int bank = 0; bank < transform::sequencer::bankCount; ++bank)
    {
        const auto& bankRaw = bankPointers(bank);
        for (size_t slot = 0; slot < bankRaw.sequencerTargets.size(); ++slot)
            layout.choices[static_cast<size_t>(bank)][slot] = juce::roundToInt(load(bankRaw.sequencerTargets[slot]));
    }
    return layout;
}

bool TransformAudioProcessor::validateSequencerTargetState(const juce::ValueTree& state)
{
    using namespace transform::sequencer;
    TargetLayout layout;
    for (int bank = 0; bank < bankCount; ++bank)
        for (int slot = 0; slot < targetSlotCount; ++slot)
        {
            const auto id = targetParameterId(slot, bank);
            int matches = 0;
            for (int i = 0; i < state.getNumChildren(); ++i)
            {
                const auto child = state.getChild(i);
                if (child.getProperty("id").toString() != id) continue;
                if (++matches != 1 || !child.hasProperty("value")) return false;
                const auto valueText = child.getProperty("value").toString();
                const auto* begin = valueText.toRawUTF8();
                const auto* end = begin + valueText.getNumBytesAsUTF8();
                double value = 0.0;
                const auto parsed = std::from_chars(begin, end, value);
                if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value) || value < 0.0
                    || value > static_cast<double>(targets.size()) || std::floor(value) != value) return false;
                layout.choices[static_cast<size_t>(bank)][static_cast<size_t>(slot)] = static_cast<int>(value);
            }
            if (matches != 1) return false;
        }
    if (!layout.valid()) return false;
    std::array<bool, targets.size()+1> envOwned {};
    for (int slot=0; slot<transform::envelope::slotCount; ++slot)
    {
        int matches=0;
        for (int i=0; i<state.getNumChildren(); ++i)
        {
            const auto field=state.getChild(i);
            if (field.getProperty("id").toString()!=envTargetId(slot)) continue;
            double value=0;
            if (++matches != 1 || !dca::presetState::number(field.getProperty("value"), value)
                || value<0 || value>static_cast<double>(targets.size()) || std::floor(value)!=value) return false;
            const int choice=static_cast<int>(value);
            if (choice!=0 && (!isEnvelopeDestination(choice) || envOwned[static_cast<size_t>(choice)])) return false;
            envOwned[static_cast<size_t>(choice)]=true;
        }
        if (matches != 1) return false;
    }
    return true;
}

int TransformAudioProcessor::assignedSequencerBank(int targetChoice) const noexcept
{
    if (!transform::sequencer::TargetLayout::validChoice(targetChoice)) return -1;
    // Label colour follows ownership, not enabled state.
    for (int bank = 0; bank < transform::sequencer::bankCount; ++bank)
        for (auto* choice : bankPointers(bank).sequencerTargets)
            if (juce::roundToInt(load(choice)) == targetChoice) return bank;
    return -1;
}

dca::targetOwnership::DropPlan TransformAudioProcessor::planSequencerTargetDrop(int choice, int bank) const noexcept
{
    return sequencerTargetLayout().plan(choice, bank);
}

void TransformAudioProcessor::setSequencerTargetValue(const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter(id))
    {
        const auto normalised = parameter->convertTo0to1(value);
        if (parameter->getValue() == normalised) return;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(normalised);
        parameter->endChangeGesture();
    }
}

bool TransformAudioProcessor::commitSequencerTargetDrop(int choice, int bank, dca::targetOwnership::Location expectedOwner)
{
    using namespace transform::sequencer;
    using dca::targetOwnership::DropKind;
    {
        const juce::ScopedLock lock(midiStateLock);
        // Recheck ownership and capacity after the asynchronous confirmation.
        const auto plan = sequencerTargetLayout().plan(choice, bank);
        if (!(plan.source == expectedOwner)) return false;
        if (plan.kind == DropKind::unchanged) return true;
        if (plan.kind != DropKind::add && plan.kind != DropKind::move) return false;
        const int slot = plan.destination.slot;
        if (plan.kind == DropKind::move)
        {
            const auto& source = bankPointers(plan.source.bank);
            const auto index = static_cast<size_t>(plan.source.slot);
            const auto depth = load(source.sequencerTargetDepth[index]);
            const auto phase = load(source.sequencerTargetPhase[index]);
            const auto enabled = load(source.sequencerTargetEnabled[index]);
            // Clear source before publishing destination; no duplicate exists during the edit.
            setSequencerTargetValue(targetParameterId(plan.source.slot, plan.source.bank), 0.0f);
            setSequencerTargetValue(targetDepthParameterId(slot, bank), depth);
            setSequencerTargetValue(targetPhaseParameterId(slot, bank), phase);
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), enabled);
        }
        else
        {
            setSequencerTargetValue(targetPhaseParameterId(slot, bank), 0.0f);
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), 1.0f);
        }
        setSequencerTargetValue(targetParameterId(slot, bank), static_cast<float>(choice));
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    return true;
}

void TransformAudioProcessor::removeSequencerTarget(int bank, int slot)
{
    using namespace transform::sequencer;
    if (!juce::isPositiveAndBelow(bank, bankCount) || !juce::isPositiveAndBelow(slot, targetSlotCount)) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        setSequencerTargetValue(targetParameterId(slot, bank), 0.0f);
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

void TransformAudioProcessor::randomiseSequencerTargets(int bank)
{
    using namespace transform::sequencer;
    if (!juce::isPositiveAndBelow(bank, bankCount)) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        const auto layout = sequencerTargetLayout();
        if (!layout.valid()) return;
        juce::Random random;
        const auto replacement = layout.randomBank(bank, [&random](int count) { return random.nextInt(count); });
        // Clear the whole edited bank before reassigning, so slot permutations cannot duplicate targets.
        for (int slot = 0; slot < targetSlotCount; ++slot)
            setSequencerTargetValue(targetParameterId(slot, bank), 0.0f);
        for (int slot = 0; slot < targetSlotCount; ++slot)
        {
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), random.nextBool() ? 1.0f : 0.0f);
            setSequencerTargetValue(targetDepthParameterId(slot, bank), random.nextFloat());
            setSequencerTargetValue(targetParameterId(slot, bank), static_cast<float>(replacement[static_cast<size_t>(slot)]));
        }
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

TransformAudioProcessor::TargetHighlights TransformAudioProcessor::getTargetHighlights() const noexcept
{
    using namespace transform::sequencer;
    TargetHighlights result;
    result.sequencerOwners = sequencerTargetLayout().owners();
    for (auto* target : envChoices)
    {
        const auto choice = juce::roundToInt(load(target));
        if (isEnvelopeDestination(choice))
            result.envelopeOwners[static_cast<size_t>(canonicalTargetChoice(choice))] = true;
    }
    return result;
}

bool TransformAudioProcessor::isEnvelopeTargetAssigned(int choice) const noexcept
{
    using namespace transform::sequencer;
    if (!isEnvelopeDestination(choice)) return false;
    const int canonical=canonicalTargetChoice(choice);
    for (auto* target : envChoices)
        if (canonicalTargetChoice(juce::roundToInt(load(target)))==canonical) return true;
    return false;
}

bool TransformAudioProcessor::addEnvelopeTarget(int choice)
{
    using namespace transform::sequencer;
    const juce::ScopedLock lock(midiStateLock);
    if (!isEnvelopeDestination(choice) || isEnvelopeTargetAssigned(choice)) return false;
    for (int slot=0;slot<transform::envelope::slotCount;++slot)
        if (load(envChoices[static_cast<size_t>(slot)])==0)
        {
            setSequencerTargetValue(envTargetDepthId(slot),1);
            setSequencerTargetValue(envTargetEnabledId(slot),1);
            setSequencerTargetValue(envTargetId(slot),static_cast<float>(choice));
            updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
            return true;
        }
    return false;
}

void TransformAudioProcessor::removeEnvelopeTarget(int slot)
{
    if (slot<0 || slot>=transform::envelope::slotCount) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        setSequencerTargetValue(transform::sequencer::envTargetId(slot),0);
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

std::array<std::uint32_t, transform::envelope::historySize> TransformAudioProcessor::envelopeDisplay() const noexcept
{
    std::array<std::uint32_t, transform::envelope::historySize> result {};
    if (!isEnvelopeEffective()) return result;
    auto write=envHistoryWrite.load(std::memory_order_acquire);
    for (size_t i=0;i<result.size();++i)
        result[i]=envHistory[(write+i)%result.size()].load(std::memory_order_relaxed);
    return result;
}

bool TransformAudioProcessor::isSequencerTargetAssigned(int targetChoice) const noexcept
{ return assignedSequencerBank(targetChoice) >= 0; }
float TransformAudioProcessor::applySequencerFrames(int targetChoice, float baseValue,
    const std::array<transform::sequencer::ModulationFrame, transform::sequencer::bankCount>& frames) const noexcept
{
    if (targetChoice <= 0 || targetChoice > static_cast<int>(sequencerTargetParameters.size())) return baseValue;
    auto* parameter = sequencerTargetParameters[static_cast<size_t>(targetChoice - 1)];
    if (parameter == nullptr) return baseValue;
    const int frameChoice = transform::sequencer::canonicalTargetChoice(targetChoice);
    bool assigned = false;
    for (const auto& frame : frames) assigned = assigned || frame[static_cast<size_t>(frameChoice)].assigned;
    auto& animated = sequencerAnimatedNormalised[static_cast<size_t>(targetChoice - 1)];
    const float envAmount = envAmounts[static_cast<size_t>(frameChoice)];
    const bool envAssigned = envAmount != 0.0f;
    if (!assigned && !envAssigned) { animated.store(-1.0f, std::memory_order_relaxed); return baseValue; }
    const float base = juce::jlimit(0.0f, 1.0f, parameter->convertTo0to1(baseValue));
    const int selectorChoiceCount = sequencerSelectorChoiceCounts[static_cast<size_t>(targetChoice - 1)];
    float value = targetChoice == transform::sequencer::bypassTargetChoice
        ? transform::sequencer::combineBypassAsPower(base, frames)
        : transform::sequencer::combineModulation(base, frames, frameChoice, selectorChoiceCount);
    if (envAssigned)
    {
        if (selectorChoiceCount == 0)
            value = transform::envelope::modulate(value,envBlockLevel,envAmount);
        else if (std::abs(envAmount)>=0.5f)
        {
            const bool on=(envBlockLevel>=0.5f)==(envAmount>0.0f);
            value=(on != (targetChoice==transform::sequencer::bypassTargetChoice)) ? 1.0f : 0.0f;
        }
    }
    const float actual = parameter->convertFrom0to1(value);
    animated.store(selectorChoiceCount > 0 ? parameter->convertTo0to1(actual) : value, std::memory_order_relaxed);
    return actual;
}
std::optional<float> TransformAudioProcessor::getSequencerAnimatedNormalised(const juce::String& parameterId) const noexcept
{
    return getSequencerAnimatedNormalised(transform::sequencer::targetChoiceForParameter(parameterId));
}

std::optional<float> TransformAudioProcessor::getSequencerAnimatedNormalised(int choice) const noexcept
{
    if (choice <= 0 || choice > static_cast<int>(sequencerAnimatedNormalised.size())) return std::nullopt;
    // Most controls are not modulated. Avoid ownership scans for those
    // whose audio-thread animation snapshot is already inactive.
    const float value = sequencerAnimatedNormalised[static_cast<size_t>(choice - 1)].load(std::memory_order_relaxed);
    if (!std::isfinite(value) || value < 0.0f) return std::nullopt;
    if ((!(load(masterSequencerEnabled) >= 0.5f && isSequencerTargetAssigned(choice))
            && !(isEnvelopeEffective() && isEnvelopeTargetAssigned(choice)))
        || lastCallbackWasBypassed.load(std::memory_order_relaxed)) return std::nullopt;
    const auto lastCallback = lastProcessBlockMs.load(std::memory_order_relaxed);
    if (lastCallback == 0 || juce::Time::getMillisecondCounter() - lastCallback > 250u) return std::nullopt;
    return juce::jlimit(0.0f, 1.0f, value);
}

bool TransformAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    const auto sidechain = layouts.getChannelSet(true, 1);
    for(int bus=1;bus<layouts.outputBuses.size();++bus)
    {
        const auto channels=layouts.getChannelSet(false,bus);
        if(!channels.isDisabled() && channels!=juce::AudioChannelSet::mono()
            && channels!=juce::AudioChannelSet::stereo()) return false;
    }
    return input == output
        && (output == juce::AudioChannelSet::mono()
            || output == juce::AudioChannelSet::stereo())
        && (sidechain.isDisabled() || sidechain == juce::AudioChannelSet::mono()
            || sidechain == juce::AudioChannelSet::stereo());
}

void TransformAudioProcessor::resetEnvelopeState() noexcept
{
    envDetector.reset();
    envTriggerEdges.reset();
    envCoefficientSettings.fill(-1000.0f);
    envAmounts.fill(0);
    envBlockLevel=0;
    envWasActive=false;
    envEffective.store(false,std::memory_order_relaxed);
    envExternalSelected.store(load(envControls[7])>=0.5f,std::memory_order_relaxed);
    envHistoryCounter=0;
    envDetectedPeak=0;
    for(auto& cell:envHistory) cell.store(0,std::memory_order_relaxed);
    envHistoryWrite.store(0,std::memory_order_release);
}

void TransformAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    currentSampleRate = juce::jmax(1.0, sampleRate);
    moduleChain.prepare(currentSampleRate, getChannelCountOfBus(false,0), juce::roundToInt(load(raw.fxOrder)));
    deEssReductionDb.store(0.0f, std::memory_order_relaxed);
    channelReductionDb.store(0.0f, std::memory_order_relaxed);
    setLatencySamples(moduleChain.latency());
    freqTailSeconds.store(15.0f, std::memory_order_relaxed);
    grainBufferTail.store(false,std::memory_order_relaxed);
    freezeStatus.store(transform::freeze::Status::bypassed, std::memory_order_relaxed);
    tuneDetector.prepare(currentSampleRate);
    tuneExpression.reset();
    tuneHeldNotes.reset();
    tuneTarget.store(-1, std::memory_order_relaxed);
    tuneWasEnabled = false;
    publishTuneFrequency(0.0f);
    const auto resetSmoother = [this](LinearSmoother& smoother, float value)
    {
        smoother.reset(currentSampleRate, smoothingSeconds);
        smoother.setCurrentAndTargetValue(value);
    };
    resetSmoother(mixValue,
        juce::jlimit(0.0f, 1.0f, load(raw.mix) * 0.01f));
    resetSmoother(outputGainValue,
        juce::Decibels::decibelsToGain(load(raw.output)));
    resetSmoother(bypassValue, load(raw.bypass) >= 0.5f ? 1.0f : 0.0f);
    bankClocks = {};
    midiPhrases.reset();
    resetEnvelopeState();
    previousFrames = {};
    bufferCaptureEdge.reset();
    speakTriggerEdge.reset();
    sequencerGateEnvelopes.reset();
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
}

void TransformAudioProcessor::releaseResources()
{
    moduleChain.reset();
    deEssReductionDb.store(0.0f, std::memory_order_relaxed);
    channelReductionDb.store(0.0f, std::memory_order_relaxed);
    freqTailSeconds.store(15.0f, std::memory_order_relaxed);
    grainBufferTail.store(false,std::memory_order_relaxed);
    freezeStatus.store(transform::freeze::Status::bypassed, std::memory_order_relaxed);
    tuneDetector.reset();
    tuneExpression.reset();
    tuneHeldNotes.reset();
    tuneTarget.store(-1, std::memory_order_relaxed);
    tuneWasEnabled = false;
    publishTuneFrequency(0.0f);
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    bankClocks = {};
    midiPhrases.reset();
    resetEnvelopeState();
    previousFrames = {};
    bufferCaptureEdge.reset();
    speakTriggerEdge.reset();
    sequencerGateEnvelopes.reset();
}

float TransformAudioProcessor::sanitiseSample(float sample, float limit) noexcept
{
    if (! std::isfinite(sample))
        return 0.0f;
    return juce::jlimit(-limit, limit, sample);
}

// Hosts which invoke their own bypass callback still receive the same delay
// advertised to the host. No FFT runs once the short disable fade is over.
void TransformAudioProcessor::clearSendOutputs(juce::AudioBuffer<float>& hostBuffer)
{
    for(int bus=1;bus<getBusCount(false);++bus)
        if(getChannelCountOfBus(false,bus)>0) getBusBuffer(hostBuffer,false,bus).clear();
}

void TransformAudioProcessor::processBlockBypassed(
    juce::AudioBuffer<float>& hostBuffer, juce::MidiBuffer& midi)
{
    auto buffer = getBusBuffer(hostBuffer, false, 0);
    clearSendOutputs(hostBuffer);
    moduleChain.resetSends();
    lastCallbackWasBypassed.store(true,std::memory_order_relaxed);
    midiPhrases.reset(); bankClocks={}; resetEnvelopeState();
    captureMidiCC(midi);
    juce::ScopedNoDenormals noDenormals;
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    previousFrames = {};
    bufferCaptureEdge.reset();
    speakTriggerEdge.reset();
    for (auto& value : sequencerAnimatedNormalised) value.store(-1.0f, std::memory_order_relaxed);
    moduleChain.setPitchControls(0.0f, 0.0f, 0.0f, false);
    moduleChain.setTuneCorrection(0.0f, 0.0f);
    tuneHeldNotes.reset();
    tuneExpression.reset();
    tuneTarget.store(-1, std::memory_order_relaxed);
    moduleChain.disableHarmony();
    moduleChain.disableFreq();
    freqTailSeconds.store(15.0f, std::memory_order_relaxed);
    grainBufferTail.store(false,std::memory_order_relaxed);
    moduleChain.disableFreeze();
    moduleChain.disableGrain();
    moduleChain.disableBuffer();
    moduleChain.disableSpeak();
    moduleChain.publishGrainActivity();
    moduleChain.disableMorph();
    moduleChain.clearWaveMidi();
    moduleChain.disableVocoder();
    moduleChain.setFxOrder(juce::roundToInt(load(raw.fxOrder)));
    moduleChain.disableDeEss();
    deEssReductionDb.store(0.0f, std::memory_order_relaxed);
    channelReductionDb.store(0.0f, std::memory_order_relaxed);
    moduleChain.disableChannel();
    freezeStatus.store(transform::freeze::Status::bypassed, std::memory_order_relaxed);
    if (tuneWasEnabled)
    {
        tuneDetector.reset();
        tuneWasEnabled = false;
        publishTuneFrequency(0.0f);
    }
    if (buffer.getNumChannels() == 0) return;
    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        float dryL = left[i], dryR = right != nullptr ? right[i] : dryL;
        float wetL = dryL, wetR = dryR;
        moduleChain.processFrame(wetL, wetR, dryL, dryR);
        left[i] = sanitiseSample(dryL, 64.0f);
        if (right != nullptr) right[i] = sanitiseSample(dryR, 64.0f);
    }
    for (int ch = channelCount; ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, buffer.getNumSamples());
}

void TransformAudioProcessor::processBlock(
    juce::AudioBuffer<float>& hostBuffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    captureMidiCC(midi);
    lastProcessBlockMs.store(juce::Time::getMillisecondCounter(),std::memory_order_relaxed);
    lastCallbackWasBypassed.store(false,std::memory_order_relaxed);
    auto buffer = getBusBuffer(hostBuffer, false, 0);
    const float* sideL = nullptr;
    const float* sideR = nullptr;
    if (getChannelCountOfBus(true, 1) > 0)
    {
        const auto side = getBusBuffer(hostBuffer, true, 1);
        if (side.getNumChannels() > 0)
        {
            sideL = side.getReadPointer(0);
            sideR = side.getNumChannels() > 1 ? side.getReadPointer(1) : sideL;
        }
    }
    const int sampleCount = buffer.getNumSamples();
    const int hostChannels = buffer.getNumChannels();
    const int activeChannels = juce::jmin(channelCount, hostChannels);
    for (int channel = activeChannels; channel < hostChannels; ++channel)
        buffer.clear(channel, 0, sampleCount);
    if (sampleCount <= 0 || activeChannels <= 0)
    {
        clearSendOutputs(hostBuffer);
        return;
    }
    if(pendingSharedReset.exchange(false,std::memory_order_acq_rel))
    {
        bankClocks={};
        midiPhrases.reset();
        resetEnvelopeState();
        previousFrames={};
        bufferCaptureEdge.reset();
        speakTriggerEdge.reset();
        sequencerGateEnvelopes.reset();
        for(auto& value:sequencerAnimatedNormalised) value.store(-1.0f,std::memory_order_relaxed);
    }
    struct AuxWrite { float* left=nullptr; float* right=nullptr; };
    std::array<AuxWrite,transform::modules::count> aux{};
    transform::modules::Enabled hostSends{};
    bool anyAux=false;
    for(std::size_t i=0;i<aux.size();++i)
    {
        const int bus=transform::modules::sendBusIndex(static_cast<transform::modules::Id>(i));
        if(getChannelCountOfBus(false,bus)<=0) continue;
        auto output=getBusBuffer(hostBuffer,false,bus);
        if(output.getNumChannels()==0) continue;
        // Do not clear or write here: an auxiliary may share storage with
        // the sidechain input until that sample has been consumed.
        aux[i]={output.getWritePointer(0),output.getNumChannels()>1?output.getWritePointer(1):nullptr};
        hostSends[i]=true;
        anyAux=true;
    }
    juce::Optional<juce::AudioPlayHead::PositionInfo> effectHostPosition;
    const bool modulationMayChangeFx = load(masterSequencerEnabled)>=.5f || load(envControls[6])>=.5f;
    const bool freqNeedsTempo = load(raw.freqSync) >= 0.5f
        && load(raw.moduleEnabled[transform::modules::index(transform::modules::Id::freq)]) >= 0.5f
        && load(raw.bypass) < 0.5f;
    const bool grainNeedsTempo = load(raw.moduleEnabled[transform::modules::index(transform::modules::Id::grain)]) >= 0.5f
        && load(raw.bypass) < 0.5f;
    if (freqNeedsTempo || grainNeedsTempo || modulationMayChangeFx || load(raw.moduleEnabled[transform::modules::index(transform::modules::Id::buffer)])>=.5f)
        if (auto* playhead = getPlayHead())
            effectHostPosition = playhead->getPosition();
    double hostTempo = 120.0;
    if (effectHostPosition.hasValue())
        if (const auto hostBpm = effectHostPosition->getBpm())
            if (std::isfinite(*hostBpm) && *hostBpm > 0.0)
                hostTempo = juce::jlimit(10.0, 1000.0, *hostBpm);
    using namespace transform::sequencer;
    envAmounts.fill(0.0f);
    using dca::sequencerTrigger::Mode;
    using dca::sequencerTrigger::isStep;
    using dca::sequencerTrigger::isPlayed;
    using dca::sequencerTrigger::usesEnvelope;
    const bool midiInitiallyHeld = midiPhrases.held>0;
    int midiRises=0, lastPhraseOffset=0, lastNoteOffset=-1, lastReleaseOffset=sampleCount;
    for (const auto metadata : midi)
    {
        const auto message=metadata.getMessage();
        const int offset=juce::jlimit(0,sampleCount-1,metadata.samplePosition);
        if(message.isNoteOn())
        {
            lastNoteOffset=offset;
            if(midiPhrases.noteOn(message.getChannel(),message.getNoteNumber()))
            { ++midiRises; lastPhraseOffset=offset; lastReleaseOffset=sampleCount; }
        }
        else if(message.isNoteOff() || message.isAllNotesOff() || message.isAllSoundOff())
        {
            const bool wasHeld=midiPhrases.held>0;
            if(message.isNoteOff()) midiPhrases.noteOff(message.getChannel(),message.getNoteNumber());
            else midiPhrases.allOff(message.getChannel());
            if(wasHeld && midiPhrases.held==0) lastReleaseOffset=offset;
        }
    }
    // Detector runs after current sequencer frames: consume the previous
    // callback's complete envelope-edge summary to avoid a modulation cycle.
    const int envRises=envTriggerEdges.rises;
    const bool envelopeHigh=envTriggerEdges.high;
    const bool masterEnabled = load(masterSequencerEnabled) >= 0.5f;
    const int gateMode = juce::jlimit(
        0, 3, juce::roundToInt(load(raw.sequencerGateMode)));
    const bool gateEnabled = gateMode != 3;
    struct GateClock { bool enabled=false, once=false, running=false, stepped=false; double phase=0.0, increment=0.0, stepBase=0.0; int length=32, first=0, last=31, from=0, until=0; Direction direction=Direction::loop; } gateClock;
    std::array<int, bankCount> displaySteps { -1, -1, -1 };
    // Snapshot all slot choices once per block, including disabled banks/targets.
    // Even if a host writes a structural choice directly, only one owner may modulate.
    const auto targetLayout = masterEnabled ? sequencerTargetLayout() : TargetLayout {};
    const auto owners = targetLayout.owners();
    auto priorFrames = previousFrames;
    for (int bank = 0; bank < bankCount; ++bank)
        if (!masterEnabled || load(bankPointers(bank).sequencerEnabled) < 0.5f) priorFrames[static_cast<size_t>(bank)] = {};
    // Discard a previous-block modulation sample if its target has moved or been removed.
    for (int bank = 0; bank < bankCount; ++bank)
        for (size_t choice = 1; choice < owners.size(); ++choice)
            if (priorFrames[static_cast<size_t>(bank)][choice].assigned && owners[choice].bank != bank)
                priorFrames[static_cast<size_t>(bank)][choice] = {};
    std::array<ModulationFrame, bankCount> frames {};
    std::array<bool, targets.size()+1> hardTargets {};
    for (int bank = 0; bank < bankCount; ++bank)
    {
        const auto& bankRaw = bankPointers(bank);
        auto& clock = bankClocks[static_cast<size_t>(bank)];
        const bool sequenceEnabled = masterEnabled && load(bankRaw.sequencerEnabled) >= 0.5f;
        // Bank 1 supplies the shared Gate clock even with modulation disabled.
        const bool clockEnabled = sequenceEnabled || (bank == 0 && gateEnabled);
        if (!clockEnabled)
        {
            clock.suspend();
            continue;
        }
        const bool hostSync=load(bankRaw.sequencerHostSync)>=0.5f;
        auto direction=static_cast<Direction>(juce::jlimit(0,5,juce::roundToInt(load(bankRaw.sequencerDirection))));
        auto mode=static_cast<Mode>(juce::jlimit(0,4,juce::roundToInt(load(bankRaw.sequencerDirectionMode))));
        if(direction==Direction::played)
        {
            // Legacy host automation can still address the reserved old index.
            direction=Direction::loop;
            if(mode==Mode::normal) mode=Mode::played;
        }
        const bool changed=clock.select(mode,static_cast<int>(direction));
        const bool onceMode=direction==Direction::once;
        const bool stepMode=isStep(mode);
        const bool playedMode=isPlayed(mode);
        const bool envMode=usesEnvelope(mode);
        juce::Optional<juce::AudioPlayHead::PositionInfo> hostPosition;
        if(hostSync)
            if(auto* playhead=getPlayHead()) hostPosition=playhead->getPosition();
        double bpm=120.0;
        if(hostPosition.hasValue())
            if(const auto hostBpm=hostPosition->getBpm())
                if(std::isfinite(*hostBpm) && *hostBpm>0.0) bpm=juce::jlimit(10.0,1000.0,*hostBpm);
        const bool sourceHigh=envMode?envelopeHigh:midiPhrases.held>0;
        const int rises=envMode?envRises:midiRises;
        const int triggerOffset=envMode?0:lastPhraseOffset;
        const bool phraseTriggered=playedMode && (rises>0 || (changed && sourceHigh));
        const bool normalOnceTriggered=mode==Mode::normal && onceMode && lastNoteOffset>=0;
        if(normalOnceTriggered || phraseTriggered) clock.onceRunning=true;
        if(!onceMode) clock.onceRunning=false;
        const auto previousTick=clock.stepTick;
        const double previousElapsed=clock.stepElapsed;
        if(stepMode) clock.advanceSteps(rises);
        const bool playedDuring=sourceHigh || (!envMode && (midiInitiallyHeld || rises>0))
            || (envMode && rises>0);
        const bool clockRunning=stepMode ? clock.stepTick>=0
            : playedMode ? playedDuring && (!onceMode || clock.onceRunning)
            : !onceMode || clock.onceRunning;
        clock.sourceHeld=sourceHigh;

        std::array<float, transform::sequencer::stepCount> steps {};
        const bool bipolar = sequenceEnabled && load(bankRaw.sequencerBipolar) >= 0.5f;
        const bool unipolarNegative = sequenceEnabled && ! bipolar
            && load(bankRaw.sequencerUnipolarNegative) >= 0.5f;
        const bool sequenceModulating = sequenceEnabled && clockRunning;
        const auto modulatedPrevious = [this, bank, sequenceModulating, &priorFrames](int target, const std::atomic<float>* parameter)
        {
            const float base = load(parameter);
            return sequenceModulating ? applySequencerFrames(transform::sequencer::bankControlChoice(target, bank), base, priorFrames) : base;
        };
        if (sequenceEnabled)
        {
            float sequenceMinimum = 1.0f;
            float sequenceMaximum = 0.0f;
            for (int step = 0; step < transform::sequencer::stepCount; ++step)
            {
                const auto index = static_cast<size_t>(step);
                steps[index] = juce::jlimit(
                    0.0f, 1.0f, load(bankRaw.sequencerSteps[index]));
                sequenceMinimum = juce::jmin(sequenceMinimum, steps[index]);
                sequenceMaximum = juce::jmax(sequenceMaximum, steps[index]);
            }
            const float peak = juce::jlimit(-1.0f, 1.0f, modulatedPrevious(
                transform::sequencer::sequencerDepthTargetChoice, bankRaw.sequencerPeak));
            const float move = juce::jlimit(-1.0f, 1.0f, modulatedPrevious(
                transform::sequencer::sequencerOffsetTargetChoice, bankRaw.sequencerMove));
            if (std::abs(peak) > 0.000001f || std::abs(move) > 0.000001f)
                for (auto& value : steps)
                    value = transform::sequencer::applyDepthOffset(
                        value, sequenceMinimum, sequenceMaximum,
                        peak, move, bipolar);
        }

        const int rate = juce::jlimit(
            0, transform::sequencer::rateChoiceCount - 1,
            static_cast<int>(std::lround(load(bankRaw.sequencerRate))));
        const double beatsPerStep = transform::sequencer::beatsForRate(rate);
        const double phaseIncrement = bpm / (
            60.0 * beatsPerStep * currentSampleRate);
        if(normalOnceTriggered || phraseTriggered)
            clock.freePhase=-static_cast<double>(normalOnceTriggered?lastNoteOffset:triggerOffset)*phaseIncrement;
        double clockPhaseAtBlockStart=clock.freePhase;
        double sequencePhase=clock.freePhase+0.5*static_cast<double>(sampleCount)*phaseIncrement;
        int activeFrom=0, activeUntil=sampleCount;
        if(playedMode)
        {
            if(phraseTriggered) activeFrom=triggerOffset;
            if(!envMode && !sourceHigh) activeUntil=lastReleaseOffset;
            if(activeUntil>activeFrom)
                sequencePhase=clock.freePhase+0.5*static_cast<double>(activeFrom+activeUntil)*phaseIncrement;
        }
        if(mode==Mode::normal && hostSync && !onceMode && hostPosition.hasValue())
            if(const auto ppq=hostPosition->getPpqPosition())
                if(std::isfinite(*ppq)){sequencePhase=*ppq/beatsPerStep; clockPhaseAtBlockStart=sequencePhase;}
        if(clockRunning && !stepMode)
            clock.freePhase+=static_cast<double>(playedMode?activeUntil:sampleCount)*phaseIncrement;
        if(!onceMode && clock.freePhase>1048576.0)
            clock.freePhase=std::fmod(clock.freePhase,static_cast<double>(stepCount*8));

        const int firstStep = juce::jlimit(
            1, transform::sequencer::stepCount - 1,
            static_cast<int>(std::lround(modulatedPrevious(
                transform::sequencer::sequencerStartTargetChoice,
                bankRaw.sequencerStart)))) - 1;
        const int lastStep = juce::jlimit(
            firstStep + 2, transform::sequencer::stepCount,
            static_cast<int>(std::lround(modulatedPrevious(
                transform::sequencer::sequencerEndTargetChoice,
                bankRaw.sequencerEnd)))) - 1;
        const float attack = juce::jlimit(0.0f, 1.0f, modulatedPrevious(
            transform::sequencer::sequencerAttackTargetChoice, bankRaw.sequencerAttack));
        const float release = juce::jlimit(0.0f, 1.0f, modulatedPrevious(
            transform::sequencer::sequencerReleaseTargetChoice,
            bankRaw.sequencerRelease));
        const int onceLength = lastStep - firstStep + 1;
        double stepBase=0.0;
        if(stepMode && clock.stepTick>=0)
        {
            const int cycle=direction==Direction::bounce?2*(onceLength-1):direction==Direction::random?8*onceLength:onceLength;
            clock.constrainStep(onceLength,cycle,onceMode);
            const bool finishedOnce=onceMode && previousTick>=onceLength-1;
            if(finishedOnce) clock.stepElapsed=previousElapsed;
            stepBase=static_cast<double>(clock.stepTick);
            sequencePhase=stepBase;
            if(rises>0 && !finishedOnce) activeFrom=triggerOffset;
            clockPhaseAtBlockStart=stepBase+clock.stepElapsed-static_cast<double>(activeFrom)*phaseIncrement;
            clock.stepElapsed=(std::min)(0.999999,clock.stepElapsed+static_cast<double>(sampleCount-activeFrom)*phaseIncrement);
        }
        const bool onceBlockRunning=onceMode && clock.onceRunning;
        const bool inRange=!onceMode || stepMode || (onceBlockRunning && oncePhaseActive(sequencePhase,onceLength));
        const bool sequenceActive=sequenceEnabled && clockRunning && inRange && activeUntil>activeFrom;
        if(onceBlockRunning && !stepMode && clock.freePhase>=onceLength) clock.onceRunning=false;
        if(playedMode && !sourceHigh) clock.onceRunning=false;
        float canonical=onceMode?0.5f:1.0f;
        if(sequenceActive)
            canonical=transform::sequencer::evaluate(steps,sequencePhase,firstStep,lastStep,direction,
                stepMode?0.0f:attack,stepMode?0.0f:release);
        auto& frame = frames[static_cast<size_t>(bank)];
        if (sequenceActive)
            for (size_t slot = 0; slot < bankRaw.sequencerTargets.size(); ++slot)
            {
                if (load(bankRaw.sequencerTargetEnabled[slot]) < 0.5f) continue;
                const int choice = targetLayout.choices[static_cast<size_t>(bank)][slot];
                if (!TargetLayout::validChoice(choice)) continue;
                if (!(owners[static_cast<size_t>(choice)] == dca::targetOwnership::Location { bank, static_cast<int>(slot) })) continue;
                auto& destination = frame[static_cast<size_t>(choice)];
                if (destination.assigned) continue;
                float value = canonical;
                const float phase = load(bankRaw.sequencerTargetPhase[slot]);
                if (phase > 0.0f && phase < 1.0f)
                    value = transform::sequencer::evaluate(steps, transform::sequencer::phaseWithTargetOffset(sequencePhase, onceLength, direction, phase), firstStep, lastStep, direction, stepMode?0.0f:attack, stepMode?0.0f:release);
                destination = { value, load(bankRaw.sequencerTargetDepth[slot]), true, bipolar, unipolarNegative };
                hardTargets[static_cast<size_t>(choice)] = hardStepModulation(destination, stepMode, attack, release);
            }
        // Display every bank at the final sample, like Gate, independently of
        // the block-rate modulation evaluation. Each bank retains its own clock.
        const double displayPhase=stepMode?stepBase:clockPhaseAtBlockStart+static_cast<double>(sampleCount-1)*phaseIncrement;
        const bool displayActive=sequenceEnabled && clockRunning && (!playedMode || sourceHigh)
            && (!onceMode || stepMode || oncePhaseActive(displayPhase,onceLength));
        displaySteps[static_cast<size_t>(bank)]=displayActive?firstStep+transform::sequencer::positionForPhase(displayPhase,onceLength,direction).current:-1;
        if(bank==0)
            gateClock={gateEnabled,onceMode&&!stepMode,clockRunning,stepMode,clockPhaseAtBlockStart,phaseIncrement,stepBase,
                onceLength,firstStep,lastStep,activeFrom,activeUntil,direction};
    }
    previousFrames = frames;
    for (size_t target = 1; target <= sequencerAnimatedNormalised.size(); ++target)
    {
        bool assigned = false;
        for (const auto& frame : frames) assigned = assigned || frame[target].assigned;
        if (!assigned) sequencerAnimatedNormalised[target - 1].store(-1.0f, std::memory_order_relaxed);
    }
    const auto sequenced = [this, &frames](int target, const std::atomic<float>* parameter)
    { return applySequencerFrames(target, load(parameter), frames); };
    // Evaluate envelope controls AFTER the sequencer, then scan only the
    // chosen input bus before writing any output. Never feed ENV back to
    // sequencer or ENV controls. Effect destinations combine in that order.
    envAmounts.fill(0.0f);
    envTriggerEdges.beginBlock();
    const bool envOn=sequenced(envEnabledTargetChoice,envControls[6])>=0.5f;
    const bool external=sequenced(envExternalTargetChoice,envControls[7])>=0.5f;
    const bool sideAvailable=sideL!=nullptr;
    envExternalAvailable.store(sideAvailable,std::memory_order_relaxed);
    envExternalSelected.store(external,std::memory_order_relaxed);
    const bool envActive=envOn && (!external || sideAvailable);
    envEffective.store(envActive,std::memory_order_relaxed);
    const float sens=sequenced(envSensitivityTargetChoice,envControls[0]);
    const float att=sequenced(envAttackTargetChoice,envControls[1]);
    const float rel=sequenced(envReleaseTargetChoice,envControls[2]);
    const float hp=sequenced(envHPTargetChoice,envControls[3]);
    const float lp=sequenced(envLPTargetChoice,envControls[4]);
    const float depth=sequenced(envDepthTargetChoice,envControls[5])*0.01f;
    if (envActive)
    {
        if (!envWasActive || external!=envLastExternal) { envDetector.reset(); envTriggerEdges.reset(); envDetectedPeak=0; envHistoryCounter=0; }
        if (sens != envCoefficientSettings[0]) envGain = juce::Decibels::decibelsToGain(sens);
        if (att != envCoefficientSettings[1]) envAttackCoefficient = transform::envelope::timeCoefficient(att,currentSampleRate);
        if (rel != envCoefficientSettings[2]) envReleaseCoefficient = transform::envelope::timeCoefficient(rel,currentSampleRate);
        if (hp != envCoefficientSettings[3]) envHPCoefficient = onePoleCoefficient(hp,currentSampleRate);
        if (lp != envCoefficientSettings[4]) envLPCoefficient = onePoleCoefficient(lp,currentSampleRate);
        envCoefficientSettings = { sens, att, rel, hp, lp };
        const bool highPass = hp > 20, lowPass = lp < 20000;
        const auto input=getBusBuffer(hostBuffer,true,external?1:0);
        const auto* inL=input.getReadPointer(0);
        const auto* inR=input.getNumChannels()>1?input.getReadPointer(1):inL;
        const unsigned graphPeriod=static_cast<unsigned>(juce::jmax(1.0,currentSampleRate/100.0));
        for(int sample=0;sample<sampleCount;++sample)
        {
            float detected=0;
            envBlockLevel=envDetector.step(inL[sample], inR[sample], envHPCoefficient, envLPCoefficient,
                highPass, lowPass, envGain, envAttackCoefficient, envReleaseCoefficient, detected);
            envTriggerEdges.observe(envBlockLevel);
            envDetectedPeak=juce::jmax(envDetectedPeak,detected);
            if (++envHistoryCounter>=graphPeriod)
            {
                envHistoryCounter=0;
                const auto write=envHistoryWrite.load(std::memory_order_relaxed);
                envHistory[write % envHistory.size()].store(transform::envelope::pack(envDetectedPeak,envBlockLevel),std::memory_order_relaxed);
                envHistoryWrite.store((write+1)%static_cast<unsigned>(envHistory.size()),std::memory_order_release);
                envDetectedPeak=0;
            }
        }
        std::array<bool,transform::sequencer::targets.size()+1> envOwned {};
        for (size_t slot=0;slot<envChoices.size();++slot)
        {
            const int choice=juce::roundToInt(load(envChoices[slot]));
            if (!isEnvelopeDestination(choice) || load(envEnabledSlots[slot])<0.5f) continue;
            const auto key=static_cast<size_t>(canonicalTargetChoice(choice));
            if (!envOwned[key]) { envOwned[key]=true; envAmounts[key]=depth*(2.0f*load(envDepths[slot])-1.0f); }
        }
    }
    else
    {
        envBlockLevel=0;
        envTriggerEdges.reset();
        if (envWasActive)
        {
            envDetector.reset();
            for (auto& cell:envHistory) cell.store(0,std::memory_order_relaxed);
        }
    }
    envWasActive=envActive;
    envLastExternal=external;

    const auto hard = [&hardTargets](int choice) noexcept
    { return hardTargets[static_cast<size_t>(canonicalTargetChoice(choice))]; };
    setModulatedTarget(mixValue, juce::jlimit(
        0.0f, 1.0f, sequenced(mixTargetChoice, raw.mix) * 0.01f), hard(mixTargetChoice));
    setModulatedTarget(outputGainValue, juce::Decibels::decibelsToGain(
        sequenced(outputTargetChoice, raw.output)), hard(outputTargetChoice));
    setModulatedTarget(bypassValue, sequenced(bypassTargetChoice, raw.bypass) >= 0.5f ? 1.0f : 0.0f,
        hard(bypassTargetChoice));

    const bool effectiveBypass=sequenced(bypassTargetChoice,raw.bypass)>=0.5f;
    transform::modules::Enabled moduleStates {};
    for (size_t i = 0; i < moduleStates.size(); ++i)
        moduleStates[i] = sequenced(modulePowerFirstTargetChoice+static_cast<int>(i),raw.moduleEnabled[i]) >= 0.5f;
    moduleChain.setEnabled(moduleStates);
    moduleChain.setFxOrder(juce::roundToInt(load(raw.fxOrder)));
    const bool speakActive=moduleStates[transform::modules::index(transform::modules::Id::speak)]&&!effectiveBypass;
    transform::speak::Controls speakControls{};
    for(std::size_t i=0;i<speakControls.size();++i)
        speakControls[i]=sequenced(i==transform::speak::sibilance?speakSibilanceTargetChoice:
            i==transform::speak::voiceCharacter?speakVoiceTargetChoice:
            speakFirstTargetChoice+static_cast<int>(i),raw.speak[i]);
    bool speakHigh=false;
    if(speakActive)
        for(const auto& frame:frames)
        {
            const auto& action=frame[static_cast<std::size_t>(speakTriggerTargetChoice)];
            if(!action.assigned)continue;
            speakHigh=mirroredSelectorNormalised(0.0f,action,2)>=0.5f;
            sequencerAnimatedNormalised[static_cast<std::size_t>(speakTriggerTargetChoice-1)]
                .store(speakHigh?1.f:0.f,std::memory_order_relaxed);
            break;
        }
    if(!speakActive)
        sequencerAnimatedNormalised[static_cast<std::size_t>(speakTriggerTargetChoice-1)].store(-1.f,std::memory_order_relaxed);
    if(speakTriggerEdge.update(speakHigh))moduleChain.requestSpeak();
    moduleChain.setSpeakControls(speakControls,!effectiveBypass,load(raw.speakPhonetic)>=.5f,load(raw.speakSing)>=.5f);
    moduleChain.setPitchControls(
        sequenced(transform::sequencer::pitchSemitonesTargetChoice, raw.pitchSemitones),
        sequenced(transform::sequencer::pitchFineTargetChoice, raw.pitchFine),
        sequenced(transform::sequencer::pitchFormantTargetChoice, raw.pitchFormant),
        !effectiveBypass,
        { sequenced(transform::sequencer::pitchPreserveTargetChoice, raw.pitchExtra[0]),
          sequenced(transform::sequencer::pitchGlideTargetChoice, raw.pitchExtra[1]),
          sequenced(transform::sequencer::pitchDetuneTargetChoice, raw.pitchExtra[2]),
          sequenced(transform::sequencer::pitchTransientTargetChoice, raw.pitchExtra[3]) },
        sequenced(transform::sequencer::pitchBlendTargetChoice, raw.pitchExtra[4]),
        sequenced(transform::sequencer::pitchFeedbackTargetChoice, raw.pitchExtra[5]),
        static_cast<int>(load(raw.pitchAlgorithm)));
    transform::modules::SendLevels sendLevels{};
    for(std::size_t i=0;i<sendLevels.size();++i)
        sendLevels[i]=sequenced(transform::sequencer::sendFirstTargetChoice+static_cast<int>(i),raw.sends[i]);
    transform::modules::Enabled hardSends{};
    for(std::size_t i=0;i<hardSends.size();++i) hardSends[i]=hard(sendFirstTargetChoice+static_cast<int>(i));
    moduleChain.setSendControls(sendLevels,hostSends,!effectiveBypass,hardSends);
    transform::harmony::VoiceControls harmonyValues {};
    for (std::size_t i = 0; i < harmonyValues.size(); ++i)
    {
        const int first = transform::sequencer::harmonyFirstTargetChoice + static_cast<int>(i) * 3;
        harmonyValues[i] = { sequenced(first, raw.harmony[i][0]),
                             sequenced(first + 1, raw.harmony[i][1]),
                             load(raw.harmonyPower[i]) >= 0.5f ? sequenced(first + 2, raw.harmony[i][2]) : 0.0f,
                             sequenced(transform::sequencer::harmonyExtraFirstTargetChoice + static_cast<int>(i) * 3, raw.harmony[i][3]),
                             sequenced(transform::sequencer::harmonyExtraFirstTargetChoice + static_cast<int>(i) * 3 + 1, raw.harmony[i][4]),
                             sequenced(transform::sequencer::harmonyExtraFirstTargetChoice + static_cast<int>(i) * 3 + 2, raw.harmony[i][5]) };
    }
    const int harmonyMode = static_cast<int>(load(raw.harmonyMode));
    const bool harmonyAudible = std::any_of(harmonyValues.begin(), harmonyValues.end(),
        [](const auto& voice) { return voice.level > 0.0f; });
    const bool harmonyTracks = harmonyMode != 0 && harmonyAudible && moduleStates[transform::modules::index(transform::modules::Id::harmony)]
        && !effectiveBypass;
    if (!harmonyTracks) moduleChain.setHarmonyControls(harmonyValues, !effectiveBypass);
    const int freqFirst = transform::sequencer::freqFirstTargetChoice;
    const int freqExtraFirst = transform::sequencer::freqExtraFirstTargetChoice;
    const transform::freq::Controls freqValues { sequenced(freqFirst, raw.freq[0]),
        sequenced(freqFirst + 1, raw.freq[1]), sequenced(freqFirst + 2, raw.freq[2]),
        sequenced(freqFirst + 3, raw.freq[3]), sequenced(freqFirst + 4, raw.freq[4]),
        static_cast<int>(load(raw.freqMode)), sequenced(freqExtraFirst, raw.freqExtra[0]),
        sequenced(freqExtraFirst + 1, raw.freqExtra[1]), sequenced(freqExtraFirst + 2, raw.freqExtra[2]),
        sequenced(freqExtraFirst + 3, raw.freqExtra[3]), load(raw.freqSync) >= 0.5f ? juce::roundToInt(sequenced(transform::sequencer::freqDivisionTargetChoice, raw.freqDivision)) : 0, hostTempo, load(raw.freqRelative) >= 0.5f,
        sequenced(transform::sequencer::freqRelativeTargetChoice, raw.freqRelativeShift) };
    moduleChain.setFreqControls(freqValues, !effectiveBypass);
    // Approximate the feedback decay to -60 dB; other effects retain the 15 s estimate.
    const double fb = std::clamp(static_cast<double>(freqValues.feedback) * 0.01, 0.0, 0.95);
    const bool freqActive = moduleStates[transform::modules::index(transform::modules::Id::freq)]
        && !effectiveBypass && freqValues.blend > 0.0f;
    const double tail = freqActive && fb > 0.0 ? -6.907755278982137 / std::log(fb)
        * transform::freq::delayMs(freqValues.delay, freqValues.sync, hostTempo) * 0.001 : 0.0;
    freqTailSeconds.store(static_cast<float>(tail + 0.1), std::memory_order_relaxed);

    transform::grain::Controls grainControls {},bufferControls{};
    transform::buffer::Controls bufferTexture{};
    const bool grainActive=moduleStates[transform::modules::index(transform::modules::Id::grain)] && !effectiveBypass;
    const bool bufferActive=moduleStates[transform::modules::index(transform::modules::Id::buffer)] && !effectiveBypass;
    if(grainActive)
        for(std::size_t i=0;i<transform::grain::mainCount;++i)
            grainControls[i]=sequenced(transform::sequencer::grainFirstTargetChoice+static_cast<int>(i),raw.grain[i]);
    bool captureHigh = false;
    if(bufferActive)
    {
        for(std::size_t i=transform::grain::mainCount;i<bufferControls.size();++i)
            bufferControls[i]=load(raw.grain[i]);
        for(std::size_t i=0;i<transform::grain::bufferKnobs.size();++i)
        {
            const auto index=transform::grain::bufferKnobs[i];
            bufferControls[index]=sequenced(transform::sequencer::grainBufferFirstTargetChoice+static_cast<int>(i),raw.grain[index]);
        }
        for(std::size_t i=0;i<bufferTexture.size();++i)
            bufferTexture[i]=sequenced(transform::sequencer::bufferTextureFirstTargetChoice+static_cast<int>(i),raw.bufferTexture[i]);
        // Resolve the new binary targets from the same exclusive-owner
        // frames as all other targets (including target depth and phase).
        for (const auto& frame : frames)
        {
            const auto& capture = frame[static_cast<std::size_t>(bufferCaptureTargetChoice)];
            if (capture.assigned)
            {
                captureHigh = mirroredSelectorNormalised(0.0f,capture,2)>=0.5f;
                sequencerAnimatedNormalised[static_cast<std::size_t>(bufferCaptureTargetChoice-1)]
                    .store(captureHigh?1.f:0.f,std::memory_order_relaxed);
                break;
            }
        }
        bufferControls[transform::grain::hold]=sequenced(bufferHoldTargetChoice,raw.grain[transform::grain::hold]);
    }
    else
    {
        sequencerAnimatedNormalised[static_cast<std::size_t>(bufferCaptureTargetChoice-1)].store(-1.f,std::memory_order_relaxed);
        sequencerAnimatedNormalised[static_cast<std::size_t>(bufferHoldTargetChoice-1)].store(-1.f,std::memory_order_relaxed);
    }
    const bool sequenceCapture = bufferCaptureEdge.update(captureHigh);
    double grainBeat=std::numeric_limits<double>::quiet_NaN();
    if(effectHostPosition.hasValue()&&effectHostPosition->getIsPlaying())
        if(const auto ppq=effectHostPosition->getPpqPosition())
            if(std::isfinite(*ppq))grainBeat=*ppq;
    double grainBeatsPerBar=4.0;
    if(effectHostPosition.hasValue())
        if(const auto signature=effectHostPosition->getTimeSignature())
            if(signature->numerator>0&&signature->denominator>0)
                grainBeatsPerBar=4.0*signature->numerator/signature->denominator;
    // A held or looping buffer can sustain indefinitely; JUCE maps infinity
    // to the VST3 infinite-tail flag rather than an enormous finite bounce.
    grainBufferTail.store(bufferActive
        &&(bufferControls[transform::grain::loop]>=.5f||std::abs(bufferControls[transform::grain::speed])<.001f),
        std::memory_order_relaxed);
    moduleChain.setGrainControls(grainControls,!effectiveBypass,hostTempo,grainBeat,grainBeatsPerBar);
    moduleChain.setBufferControls(bufferControls,bufferTexture,!effectiveBypass,hostTempo,grainBeat,grainBeatsPerBar);
    if (sequenceCapture) moduleChain.requestGrainCapture();
    const int freezeFirst = transform::sequencer::freezeFirstTargetChoice;
    const int freezeExtra = transform::sequencer::freezeExtraFirstTargetChoice;
    moduleChain.setFreezeControls({ sequenced(freezeFirst, raw.freeze[0]),
        sequenced(freezeFirst + 1, raw.freeze[1]), sequenced(freezeFirst + 2, raw.freeze[2]),
        sequenced(freezeFirst + 3, raw.freeze[3]), static_cast<int>(load(raw.freezeMode)),
        static_cast<int>(load(raw.freezeDirection)), sequenced(freezeExtra, raw.freezeExtra[0]),
        sequenced(freezeExtra + 1, raw.freezeExtra[1]), sequenced(freezeExtra + 2, raw.freezeExtra[2]),
        sequenced(freezeExtra + 3, raw.freezeExtra[3]), static_cast<int>(load(raw.freezeAlgorithm)),
        sequenced(transform::sequencer::freezeCreativeFirstTargetChoice, raw.freezeCreative[0]),
        sequenced(transform::sequencer::freezeCreativeFirstTargetChoice + 1, raw.freezeCreative[1]),
        sequenced(transform::sequencer::freezeCreativeFirstTargetChoice + 2, raw.freezeCreative[2]),
        static_cast<int>(load(raw.freezeVoiceMode)), sequenced(transform::sequencer::freezeGlideTargetChoice, raw.freezeGlide) }, !effectiveBypass);
    const int morphFirst = transform::sequencer::morphFirstTargetChoice;
    const int morphExtra = transform::sequencer::morphExtraFirstTargetChoice;
    transform::creative::SpectralControls spectralControls {};
    if (moduleStates[transform::modules::index(transform::modules::Id::morph)] && load(raw.morphMode)==transform::creative::spectralMode && !effectiveBypass)
        for(std::size_t i=0;i<spectralControls.size();++i)
            spectralControls[i]=sequenced(transform::sequencer::spectralFirstTargetChoice+static_cast<int>(i),raw.spectral[i]);
    transform::wavetable::Controls waveControls {};
    if(moduleStates[transform::modules::index(transform::modules::Id::morph)] && load(raw.morphMode)==transform::wavetable::mode && !effectiveBypass)
        for(std::size_t i=0;i<waveControls.size();++i)
        {
            const int choice=transform::sequencer::wavetableTargetChoiceForIndex(static_cast<int>(i));
            waveControls[i]=choice>0?sequenced(choice,raw.wavetable[i]):load(raw.wavetable[i]);
        }
    moduleChain.setMorphControls({ sequenced(morphFirst, raw.morph[0]),
        sequenced(morphFirst + 1, raw.morph[1]), sequenced(morphFirst + 2, raw.morph[2]),
        sequenced(morphFirst + 3, raw.morph[3]), sequenced(morphFirst + 4, raw.morph[4]),
        sequenced(morphExtra, raw.morphExtra[0]), sequenced(morphExtra + 1, raw.morphExtra[1]),
        sequenced(morphExtra + 2, raw.morphExtra[2]), sequenced(morphExtra + 3, raw.morphExtra[3]),
        static_cast<int>(load(raw.morphMode)) }, !effectiveBypass, spectralControls, waveControls, hostTempo);
    const int vocoderFirst = transform::sequencer::vocoderFirstTargetChoice;
    transform::creative::TalkControls talkControls {};
    if (moduleStates[transform::modules::index(transform::modules::Id::vocoder)] && load(raw.vocoderCarrier)==transform::creative::talkMode && !effectiveBypass)
        for(std::size_t i=0;i<talkControls.size();++i)
            talkControls[i]=sequenced(transform::sequencer::talkFirstTargetChoice+static_cast<int>(i),raw.talk[i]);
    moduleChain.setVocoderControls({ sequenced(vocoderFirst, raw.vocoder[0]),
        sequenced(vocoderFirst + 1, raw.vocoder[1]), sequenced(vocoderFirst + 2, raw.vocoder[2]),
        sequenced(vocoderFirst + 3, raw.vocoder[3]), sequenced(vocoderFirst + 4, raw.vocoder[4]),
        sequenced(vocoderFirst + 5, raw.vocoder[5]), static_cast<int>(load(raw.vocoderCarrier)),
        juce::roundToInt(sequenced(transform::sequencer::vocoderBandsTargetChoice, raw.vocoderBands)),
        sequenced(transform::sequencer::vocoderExtraFirstTargetChoice, raw.vocoderExtra[0]),
        sequenced(transform::sequencer::vocoderExtraFirstTargetChoice + 1, raw.vocoderExtra[1]),
        sequenced(transform::sequencer::vocoderExtraFirstTargetChoice + 2, raw.vocoderExtra[2]),
        sequenced(transform::sequencer::vocoderToneFirstTargetChoice + 0, raw.vocoderTone[0]),
        sequenced(transform::sequencer::vocoderToneFirstTargetChoice + 1, raw.vocoderTone[1]),
        sequenced(transform::sequencer::vocoderToneFirstTargetChoice + 2, raw.vocoderTone[2]),
        sequenced(transform::sequencer::vocoderToneFirstTargetChoice + 3, raw.vocoderTone[3]),
        sequenced(transform::sequencer::vocoderToneFirstTargetChoice + 4, raw.vocoderTone[4]),
        sequenced(transform::sequencer::vocoderToneFirstTargetChoice + 5, raw.vocoderTone[5]),
        sequenced(transform::sequencer::vocoderToneFirstTargetChoice + 6, raw.vocoderTone[6]) }, !effectiveBypass, talkControls, hostTempo);
    const int deEssFirst = transform::sequencer::deEssFirstTargetChoice;
    moduleChain.setDeEssControls({ sequenced(deEssFirst, raw.deEss[0]),
        sequenced(deEssFirst + 1, raw.deEss[1]), sequenced(deEssFirst + 2, raw.deEss[2]),
        sequenced(deEssFirst + 3, raw.deEss[3]), sequenced(deEssFirst + 4, raw.deEss[4]),
        static_cast<int>(load(raw.deEssMode)), static_cast<int>(load(raw.deEssMonitor)),
        sequenced(transform::sequencer::deEssExtraFirstTargetChoice, raw.deEss[5]),
        sequenced(transform::sequencer::deEssExtraFirstTargetChoice + 1, raw.deEss[6]) }, !effectiveBypass);
    const int channelFirst = transform::sequencer::channelFirstTargetChoice;
    moduleChain.setChannelControls({ sequenced(channelFirst, raw.channel[0]),
        sequenced(channelFirst + 1, raw.channel[1]),
        sequenced(channelFirst + 2, raw.channel[2]),
        sequenced(channelFirst + 3, raw.channel[3]),
        sequenced(channelFirst + 4, raw.channel[4]),
        sequenced(channelFirst + 5, raw.channel[5]),
        sequenced(channelFirst + 6, raw.channel[6]),
        sequenced(transform::sequencer::channelExtraFirstTargetChoice + 0, raw.channel[7]),
        sequenced(transform::sequencer::channelExtraFirstTargetChoice + 1, raw.channel[8]),
        sequenced(transform::sequencer::channelExtraFirstTargetChoice + 2, raw.channel[9]),
        sequenced(transform::sequencer::channelExtraFirstTargetChoice + 3, raw.channel[10]),
        sequenced(transform::sequencer::channelExtraFirstTargetChoice + 4, raw.channel[11]) }, !effectiveBypass);
    const bool vocoderMidiActive = moduleChain.vocoderAcceptsMidi();
    const bool freezeMidiActive = moduleChain.freezeAcceptsMidi();
    auto freezeMidi = midi.begin();
    const auto freezeMidiEnd = midi.end();

    // The tuner analyses the original input before gate, mix or output gain.
    // It does not write to the buffer and adds no audio-path latency.
    const bool tuneEnabled = moduleStates[transform::modules::index(transform::modules::Id::tune)]
                             && !effectiveBypass;
    const bool analyseTune = tuneEnabled || harmonyTracks;
    if (analyseTune)
    {
        if (!tuneWasEnabled)
        {
            tuneDetector.reset();
            publishTuneFrequency(0.0f);
        }
    }
    else if (tuneWasEnabled)
    {
        tuneDetector.reset();
        publishTuneFrequency(0.0f);
    }
    tuneWasEnabled = analyseTune;
    const int tuneKey = juce::roundToInt(load(raw.tuneKey));
    const int tuneScale = juce::roundToInt(load(raw.tuneScale));
    const float tuneAmount = tuneEnabled ? sequenced(transform::sequencer::tuneAmountTargetChoice, raw.tuneAmount) : 0.0f;
    const float tuneSpeed = sequenced(transform::sequencer::tuneSpeedTargetChoice, raw.tuneSpeed);
    const float tolerance = sequenced(transform::sequencer::tuneToleranceTargetChoice, raw.tuneTolerance);
    const float vibrato = sequenced(transform::sequencer::tuneVibratoTargetChoice, raw.tuneVibrato);
    const float reference = sequenced(transform::sequencer::tuneReferenceTargetChoice, raw.tuneReference);
    tuneReference.store(reference, std::memory_order_relaxed);
    unsigned customMask = 0;
    if (tuneScale == transform::tune::customScale)
        for (std::size_t i = 0; i < raw.tuneCustom.size(); ++i)
            if (load(raw.tuneCustom[i]) >= 0.5f) customMask |= 1u << i;
    const bool midiTune = tuneScale == transform::tune::midiScale;
    if (!analyseTune) tuneExpression.reset();
    const auto refreshCorrection = [&](bool fresh = false) noexcept
    {
        const auto full = tuneEnabled ? transform::tune::correctionForFrequency(tuneDetector.getFrequency(),
            tuneKey, tuneScale, 100.0f, reference, customMask, &tuneHeldNotes) : transform::tune::Correction {};
        tuneTarget.store(full.targetMidi, std::memory_order_relaxed);
        const float shift = tuneExpression.apply(full, tuneAmount, tolerance, vibrato, fresh);
        moduleChain.setTuneCorrection(shift, tuneSpeed);
        if (harmonyTracks)
        {
            auto resolved = harmonyValues;
            for (std::size_t i = 0; i < resolved.size(); ++i)
                if (!transform::harmony::resolveInterval(harmonyMode, i, tuneDetector.getFrequency(), reference,
                        tuneKey, tuneScale, customMask, tuneHeldNotes, moduleChain.harmonyLeadShift(), shift, resolved[i].interval))
                    resolved[i].level = 0.0f;
            moduleChain.setHarmonyControls(resolved, true);
        }
    };
    refreshCorrection();
    // Analyse whole blocks when correction is not required, preserving the
    // efficient tuner-only path. With correction active, consume each input
    // sample before it is overwritten; apply new estimates causally.
    const bool correctTune = analyseTune && tuneAmount > 0.0f;
    const bool speechRouteAnalysis=speakActive&&analyseTune;
    if (!speechRouteAnalysis && analyseTune && !correctTune && !midiTune && !harmonyTracks
        && tuneDetector.process(buffer.getReadPointer(0),
            activeChannels > 1 ? buffer.getReadPointer(1) : nullptr, sampleCount))
    {
        publishTuneFrequency(tuneDetector.getFrequency());
        refreshCorrection(true);
    }

    std::array<transform::sequencer::GateStepMode,
               transform::sequencer::stepCount> gateSteps {};
    if (gateEnabled)
        for (int step = 0; step < transform::sequencer::stepCount; ++step)
            gateSteps[static_cast<size_t>(step)] =
                transform::sequencer::gateStepModeFromChoice(
                    load(raw.sequencerGateSteps[static_cast<size_t>(step)]));
    const float shortLength = juce::jlimit(0.10f, 0.60f, sequenced(
        transform::sequencer::sequencerGateShortTargetChoice,
        raw.sequencerGateShortLength));
    const float longLength = juce::jlimit(0.65f, 0.95f, sequenced(
        transform::sequencer::sequencerGateLongTargetChoice,
        raw.sequencerGateLongLength));
    const bool gateProcessing = gateEnabled || !sequencerGateEnvelopes.open();
    const double gateAttack = gateProcessing ? transform::sequencer::gateSmoothingCoefficient(
        juce::jlimit(0.0f, 100.0f, sequenced(transform::sequencer::sequencerGateAttackTargetChoice,
            raw.sequencerGateAttack)), currentSampleRate) : 0.0f;
    const double gateRelease = gateProcessing ? transform::sequencer::gateSmoothingCoefficient(
        juce::jlimit(0.0f, 100.0f, sequenced(transform::sequencer::sequencerGateReleaseTargetChoice,
            raw.sequencerGateRelease)), currentSampleRate) : 0.0f;
    int gateActiveStep = -1;

    auto* left = buffer.getWritePointer(0);
    auto* right = activeChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        if (freezeMidi != freezeMidiEnd)
            while (freezeMidi != freezeMidiEnd && (*freezeMidi).samplePosition <= sample)
            {
                const auto event = *freezeMidi;
                if (freezeMidiActive) moduleChain.freezeMidiEvent(event.data, event.numBytes);
                if (vocoderMidiActive) moduleChain.vocoderMidiEvent(event.data, event.numBytes);
                // Retain held carrier notes even before the Wavetable page
                // or MIDI carrier is selected. Sample-ordered alongside
                // the existing note handlers; no allocations or locks.
                moduleChain.waveMidiEvent(event.data,event.numBytes);
                if(bufferActive)moduleChain.grainMidiEvent(event.data,event.numBytes);
                if(speakActive)moduleChain.speakMidiEvent(event.data,event.numBytes);
                if (tuneHeldNotes.event(event.data, event.numBytes) && analyseTune && (midiTune || harmonyMode == 2)) refreshCorrection();
                ++freezeMidi;
            }
        float dryL = left[sample];
        float dryR = right != nullptr ? right[sample] : dryL;
        if (!speechRouteAnalysis && (correctTune || harmonyTracks || (analyseTune && midiTune)) && tuneDetector.process(&dryL, right != nullptr ? &dryR : nullptr, 1))
        {
            publishTuneFrequency(tuneDetector.getFrequency());
            refreshCorrection(true);
        }
        float gateTarget = 1.0f;
        if (gateEnabled)
        {
            gateActiveStep = -1;
            const double rawPhase=gateClock.phase+static_cast<double>(sample)*gateClock.increment;
            const double gatePhase=gateClock.stepped?juce::jlimit(gateClock.stepBase,gateClock.stepBase+0.999999,rawPhase):rawPhase;
            if(gateClock.enabled && gateClock.running && sample>=gateClock.from && sample<gateClock.until
                && (!gateClock.once || transform::sequencer::oncePhaseActive(gatePhase,gateClock.length)))
            {
                const auto position=transform::sequencer::positionForPhase(gatePhase,
                    gateClock.last-gateClock.first+1,gateClock.direction);
                gateActiveStep = gateClock.first + position.current;
                gateTarget = transform::sequencer::gateStepTarget(
                    gateSteps[static_cast<size_t>(gateActiveStep)],
                    position.fraction, shortLength, longLength);
            }
        }
        const auto gateGains = gateProcessing
            ? sequencerGateEnvelopes.advance(gateMode, gateTarget, gateAttack, gateRelease)
            : std::array<float, 3> { 1.0f, 1.0f, 1.0f };

        const std::array<float,2> originalForTune{{dryL,dryR}};
        float effectInputL = dryL * gateGains[0];
        float effectInputR = dryR * gateGains[0];
        float wetL = effectInputL;
        float wetR = effectInputR;
        transform::modules::SendFrame sendFrame{};
        moduleChain.processFrame(wetL, wetR, dryL, dryR,
            sideL != nullptr ? sideL[sample] : 0.0f, sideR != nullptr ? sideR[sample] : 0.0f, sideL != nullptr,
            anyAux?&sendFrame:nullptr);
        if(speechRouteAnalysis)
        {
            const auto analysisInput=moduleChain.speakBeforeLead()?moduleChain.leadInput():originalForTune;
            if(tuneDetector.process(&analysisInput[0],right!=nullptr?&analysisInput[1]:nullptr,1))
            {
                publishTuneFrequency(tuneDetector.getFrequency());
                refreshCorrection(true);
            }
        }
        wetL *= gateGains[1];
        wetR *= gateGains[1];
        const float mix = mixValue.getNextValue();
        const float gain = outputGainValue.getNextValue();
        float processedL = gain * (dryL + (wetL - dryL) * mix);
        float processedR = gain * (dryR + (wetR - dryR) * mix);
        processedL *= gateGains[2];
        processedR *= gateGains[2];
        const float bypass = bypassValue.getNextValue();
        if(anyAux)
        {
            const float sendGain=(1.0f-bypass)*gateGains[1]*gateGains[2];
            for(std::size_t i=0;i<aux.size();++i)
            {
                if(!aux[i].left) continue;
                const float sl=sanitiseSample(sendFrame[i][0]*sendGain,64.0f);
                const float sr=sanitiseSample(sendFrame[i][1]*sendGain,64.0f);
                aux[i].left[sample]=aux[i].right?sl:0.5f*(sl+sr);
                if(aux[i].right) aux[i].right[sample]=sr;
            }
        }
        left[sample] = sanitiseSample(
            processedL + (dryL - processedL) * bypass, 64.0f);
        if (right != nullptr)
            right[sample] = sanitiseSample(
                processedR + (dryR - processedR) * bypass, 64.0f);
    }
    // Publish one coherent display snapshot after the final audio sample.
    std::uint32_t displaySnapshot = static_cast<std::uint32_t>(gateActiveStep + 1) << 18;
    for (int bank = 0; bank < bankCount; ++bank)
        displaySnapshot |= static_cast<std::uint32_t>(displaySteps[static_cast<size_t>(bank)] + 1) << (6 * bank);
    sequencerDisplaySteps.store(displaySnapshot, std::memory_order_relaxed);
    moduleChain.publishGrainActivity();
    freezeStatus.store(moduleChain.freezeStatus(), std::memory_order_relaxed);
    deEssReductionDb.store(moduleChain.deEssReductionDb(), std::memory_order_relaxed);
    channelReductionDb.store(moduleChain.channelReductionDb(), std::memory_order_relaxed);
}

void TransformAudioProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    const juce::ScopedLock lock(midiStateLock);
    auto state = parameters.copyState();
    state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    state.setProperty("fxSendPins",static_cast<int>(getSendPins()),nullptr);
    state.setProperty("editorZoomPercent", getEditorZoomPercent(), nullptr);
    state.setProperty("editorLowerPanelState",getEditorLowerPanelState(),nullptr);
    state.setProperty("editorModule", getEditorModule(), nullptr);
    state.setProperty("waveAdvancedPage", getWaveAdvancedPage(), nullptr);
    state.setProperty("bufferRhythmPage", getBufferRhythmPage(), nullptr);
    writeMidiMappingsToState(state);
    if (const auto xml = state.createXml())
        copyXmlToBinary(*xml, destination);
}

void TransformAudioProcessor::setStateInformation(const void* data, int size)
{
    const auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || ! xml->hasTagName("TransformParameters"))
        return;
    auto state = juce::ValueTree::fromXml(*xml);
    const int lowerState=static_cast<int>(state.getProperty("editorLowerPanelState",-1));
    if (completeCompatibleState(state, true).failed())
        return;
    if (!validateSequencerTargetState(state)) return;
    const juce::ScopedLock lock(midiStateLock);
    restoreMidiMappingsFromState(state);
    setEditorLowerPanelState(lowerState);
    setEditorZoomPercent(static_cast<int>(state.getProperty("editorZoomPercent", getEditorZoomPercent())));
    setEditorModule(static_cast<int>(state.getProperty("editorModule", getEditorModule())));
    setWaveAdvancedPage(static_cast<bool>(state.getProperty("waveAdvancedPage", false)));
    setBufferRhythmPage(static_cast<bool>(state.getProperty("bufferRhythmPage", false)));
    stripInstanceProperties(state);
    setSendPins(static_cast<transform::sendPins::Packed>(static_cast<int>(state.getProperty("fxSendPins",0))));
    setSavedParameterState(state);
    restoreUserWave(state);
    parameters.replaceState(state);
    pendingSharedReset.store(true,std::memory_order_release);
    restoreSpeakText(state);
    for (int bank = 0; bank < transform::sequencer::bankCount; ++bank)
    {
        selectedWaveforms[static_cast<size_t>(bank)] = juce::jlimit(-1, 13, static_cast<int>(state.getProperty("waveform" + juce::String(bank + 1), 4)));
        selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    }
}

juce::AudioProcessorEditor* TransformAudioProcessor::createEditor()
{
    return new TransformAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TransformAudioProcessor();
}
