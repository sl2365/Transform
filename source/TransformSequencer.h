#pragma once

#include <JuceHeader.h>
#include "SequencerTargetOwnership.h"
#include <array>
#include <algorithm>
#include <cmath>

namespace transform::sequencer
{
constexpr int bankCount = 3;
constexpr int stepCount = 32;
// Gate parameters are deliberately shared; all other sequence IDs are bank-local.
inline juce::String bankId(const juce::String& id, int bank)
{
    return bank == 0 || id.startsWith("sequencerGate") ? id : id + "_b" + juce::String(bank + 1);
}
inline int bankForId(const juce::String& id)
{
    return id.endsWith("_b2") ? 1 : id.endsWith("_b3") ? 2 : 0;
}
inline juce::String baseId(const juce::String& id)
{
    return bankForId(id) == 0 ? id : id.dropLastCharacters(3);
}

constexpr int targetSlotCount = 16;
constexpr int rateChoiceCount = 14;

enum class Direction
{
    loop = 0,
    bounce,
    reverse,
    played,
    random,
    once
};

enum class GateStepMode
{
    off = 0,
    shortStep,
    longStep,
    rest
};

enum class Waveform
{
    saw = 0,
    sawDouble,
    sawDown,
    sawDownDouble,
    sine,
    sineDouble,
    triangle,
    triangleDouble,
    pulse25,
    pulse25Double,
    square,
    squareDouble,
    pulse75,
    pulse75Double
};

enum class TargetResponse { automatic, continuous, mirrored };

struct TargetInfo
{
    const char* parameterId;
    const char* displayName;
    TargetResponse response = TargetResponse::automatic;
};

inline constexpr std::array<TargetInfo, 280> targets
{{
    { "mix", "Dry / Wet" },
    { "output", "Output" },
    { "sequencerAttack", "Seq Attack" },
    { "sequencerRelease", "Seq Release" },
    { "sequencerPeak", "Seq Depth" },
    { "sequencerMove", "Seq Offset" },
    { "sequencerStart", "Seq Start" },
    { "sequencerEnd", "Seq End" },
    { "sequencerGateShortLength", "Gate Short" },
    { "sequencerGateLongLength", "Gate Long" },
    { "pitchSemitones", "Pitch Shift" },
    { "pitchFine", "Pitch Fine" },
    { "tuneAmount", "Tune Amount" },
    { "tuneSpeed", "Tune Speed" },
    { "pitchFormant", "Pitch Formant" },
    { "harmony1Interval", "Harmony 1 Interval" },
    { "harmony1Pan", "Harmony 1 Pan" },
    { "harmony1Level", "Harmony 1 Level" },
    { "harmony2Interval", "Harmony 2 Interval" },
    { "harmony2Pan", "Harmony 2 Pan" },
    { "harmony2Level", "Harmony 2 Level" },
    { "harmony3Interval", "Harmony 3 Interval" },
    { "harmony3Pan", "Harmony 3 Pan" },
    { "harmony3Level", "Harmony 3 Level" },
    { "harmony4Interval", "Harmony 4 Interval" },
    { "harmony4Pan", "Harmony 4 Pan" },
    { "harmony4Level", "Harmony 4 Level" },
    { "freqShift", "Freq Shift" },
    { "freqOffset", "Freq Offset" },
    { "freqFeedback", "Freq Feedback" },
    { "freqDelay", "Freq Delay" },
    { "freqBlend", "Freq Blend" },
    { "freezePitch", "Freeze Pitch" },
    { "freezeSize", "Freeze Size" },
    { "freezePosition", "Freeze Position" },
    { "freezeBlend", "Freeze Blend" },
    { "morphHarmonics", "Morph Harmonics" },
    { "morphTimbre", "Morph Timbre" },
    { "morphSub", "Morph Sub" },
    { "morphResponse", "Morph Response" },
    { "morphBlend", "Morph Blend" },
    { "vocoderAttack", "Vocoder Attack" },
    { "vocoderRelease", "Vocoder Release" },
    { "vocoderFormant", "Vocoder Formant" },
    { "vocoderWidth", "Vocoder Width" },
    { "vocoderNoise", "Vocoder Noise" },
    { "vocoderBlend", "Vocoder Blend" },
    { "deEssFrequency", "De-ess Frequency" },
    { "deEssThreshold", "De-ess Threshold" },
    { "deEssRange", "De-ess Range" },
    { "deEssAttack", "De-ess Attack" },
    { "deEssRelease", "De-ess Release" },
    { "channelGate", "Channel Gate" },
    { "channelComp", "Channel Compressor" },
    { "channelLowCut", "Channel Low Cut" },
    { "channelLow", "Channel Low" },
    { "channelMid", "Channel Mid" },
    { "channelHigh", "Channel High" },
    { "channelPresence", "Channel Presence" },
    { "tuneTolerance", "Tune Tolerance" },
    { "tuneVibrato", "Tune Vibrato" },
    { "tuneReference", "Tune Reference" },
    { "pitchPreserve", "Pitch Preserve" },
    { "pitchGlide", "Pitch Glide" },
    { "pitchDetune", "Pitch Detune" },
    { "pitchTransient", "Pitch Transient" },
    { "pitchBlend", "Pitch Blend" },
    { "pitchFeedback", "Pitch Feedback" },
    { "freqModRate", "Freq Mod Rate" },
    { "freqModDepth", "Freq Mod Depth" },
    { "freqPhase", "Freq Phase" },
    { "freqCutoff", "Freq Feedback LP" },
    { "freqDivision", "Freq Delay Division", TargetResponse::mirrored },
    { "harmony1Formant", "Harmony 1 Formant" },
    { "harmony1Human", "Harmony 1 Humanise" },
    { "harmony1Delay", "Harmony 1 Delay" },
    { "harmony2Formant", "Harmony 2 Formant" },
    { "harmony2Human", "Harmony 2 Humanise" },
    { "harmony2Delay", "Harmony 2 Delay" },
    { "harmony3Formant", "Harmony 3 Formant" },
    { "harmony3Human", "Harmony 3 Humanise" },
    { "harmony3Delay", "Harmony 3 Delay" },
    { "harmony4Formant", "Harmony 4 Formant" },
    { "harmony4Human", "Harmony 4 Humanise" },
    { "harmony4Delay", "Harmony 4 Delay" },
    { "freezeDensity", "Freeze Density" },
    { "freezeSmooth", "Freeze Smooth" },
    { "freezeDrift", "Freeze Drift" },
    { "freezeCapture", "Freeze Capture" },
    { "vocoderBandwidth", "Vocoder Bandwidth" },
    { "vocoderDetune", "Vocoder Detune" },
    { "vocoderUnvoiced", "Vocoder Unvoiced" },
    { "vocoderBands", "Vocoder Bands" },
    { "morphDensity", "Morph Density" },
    { "morphSmear", "Morph Smear" },
    { "morphModRate", "Morph Mod Rate" },
    { "morphModDepth", "Morph Mod Depth" },
    { "deEssBandwidth", "De-ess Bandwidth" },
    { "deEssAdaptive", "De-ess Adaptive" },
    { "channelThreshold", "Channel Threshold" },
    { "channelRatio", "Channel Ratio" },
    { "channelAttack", "Channel Attack" },
    { "channelRelease", "Channel Release" },
    { "channelSaturation", "Channel Saturation" },
    { "vocoderShift", "Vocoder Shift" },
    { "vocoderContour", "Vocoder Contour" },
    { "vocoderCompand", "Vocoder Compand" },
    { "vocoderModIn", "Vocoder Modulator Input" },
    { "vocoderCarIn", "Vocoder Carrier Input" },
    { "vocoderHarmonic", "Vocoder Harmonic" },
    { "vocoderSub", "Vocoder Sub" },
    { "freezeFormant", "Freeze Formant" },
    { "freezeAttack", "Freeze Attack" },
    { "freezeRelease", "Freeze Release" },
    { "freqRelativeShift", "Freq Relative Amount" },
    { "freezeGlide", "Freeze Glide" },
    { "grainSize", "Grain Size" },
    { "grainDensity", "Grain Density" },
    { "grainPitch", "Grain Pitch" },
    { "grainPosition", "Grain Pos" },
    { "grainSpray", "Grain Spray" },
    { "grainSizeVar", "Grain Size Var" },
    { "grainPitchVar", "Grain Pitch Var" },
    { "grainGainVar", "Grain Gain Var" },
    { "grainShape", "Grain Shape" },
    { "grainReverse", "Grain Reverse" },
    { "grainSpread", "Grain Spread" },
    { "grainTiming", "Grain Timing" },
    { "grainFeedback", "Grain Fdbk" },
    { "grainLowCut", "Grain Lo Cut" },
    { "grainHighCut", "Grain Hi Cut" },
    { "grainGain", "Grain Gain" },
    { "grainMix", "Grain Mix" },
    { "grainSync", "Grain Sync" },
    { "grainSnap", "Grain Snap", TargetResponse::mirrored },
    { "grainPan", "Grain Pan" },
    { "grainDivision", "Grain Density Division", TargetResponse::mirrored },
    { "grainGlide", "Grain Glide" },
    { "sequencerAttack_b2", "S2 Att" },
    { "sequencerRelease_b2", "S2 Rel" },
    { "sequencerPeak_b2", "S2 Depth" },
    { "sequencerMove_b2", "S2 Offset" },
    { "sequencerStart_b2", "S2 Start" },
    { "sequencerEnd_b2", "S2 End" },
    { "sequencerAttack_b3", "S3 Att" },
    { "sequencerRelease_b3", "S3 Rel" },
    { "sequencerPeak_b3", "S3 Depth" },
    { "sequencerMove_b3", "S3 Offset" },
    { "sequencerStart_b3", "S3 Start" },
    { "sequencerEnd_b3", "S3 End" },
    { "sequencerGateAttack", "Gate Att" },
    { "sequencerGateRelease", "Gate Rel" },
    { "spectralLowFreq", "Spectral Lo Freq" },
    { "spectralHighFreq", "Spectral Hi Freq" },
    { "spectralLowLevel", "Spectral Lo Lvl" },
    { "spectralHighLevel", "Spectral Hi Lvl" },
    { "spectralAttack", "Spectral Att" },
    { "spectralRelease", "Spectral Rel" },
    { "spectralDissolve", "Spectral Dissolve" },
    { "spectralRate", "Spectral Rate" },
    { "spectralDepth", "Spectral Depth" },
    { "spectralStereo", "Spectral Stereo" },
    { "spectralPhase", "Spectral Phase" },
    { "spectralLowPass", "Spectral Lo Pass" },
    { "spectralMix", "Spectral Mix" },
    { "spectralGain", "Spectral Gain" },
    { "spectralSync", "Spectral Sync" },
    { "spectralDivision", "Spectral Rate Division", TargetResponse::mirrored },
    { "talkVowel", "Talk Box Vowel" },
    { "talkFormant", "Talk Box Formant" },
    { "talkResonance", "Talk Box Res" },
    { "talkWidth", "Talk Box Width" },
    { "talkEnvDepth", "Talk Box Env Dpth" },
    { "talkThreshold", "Talk Box Thr" },
    { "talkAttack", "Talk Box Att" },
    { "talkRelease", "Talk Box Rel" },
    { "talkWave", "Talk Box Wave", TargetResponse::mirrored },
    { "talkRate", "Talk Box Rate" },
    { "talkLfoDepth", "Talk Box Lfo Dpth" },
    { "talkMix", "Talk Box Mix" },
    { "talkSync", "Talk Box Sync" },
    { "talkDivision", "Talk Box Rate Division", TargetResponse::mirrored },
    { "waveTableWave", "Wavetable Waveform" },
    { "waveTableMorph", "Wavetable Morph" },
    { "waveTableRobot", "Wavetable Robot" },
    { "waveTableShape", "Wavetable Shape" },
    { "waveTableWarp", "Wavetable Warp" },
    { "waveTableSmooth", "Wavetable Smooth" },
    { "waveTableFormant", "Wavetable Formant" },
    { "waveTableNoise", "Wavetable Noise" },
    { "waveTableFM", "Wavetable FM" },
    { "waveTableFMRatio", "Wavetable FM Ratio" },
    { "waveTableVibRate", "Wavetable Vib Rate" },
    { "waveTableVibDepth", "Wavetable Vib Depth" },
    { "waveTableSub", "Wavetable Sub" },
    { "waveTableBlend", "Wavetable Blend" },
    { "waveTableGain", "Wavetable Gain" },
    { "waveTableSync", "Wavetable Vib Sync" },
    { "waveTableDivision", "Wavetable Vib Division", TargetResponse::mirrored },
    { "waveTableFocus", "Wavetable Pitch Focus" },
    { "waveTableFlatten", "Wavetable Pitch Flattening" },
    { "waveTableEmphasis", "Wavetable Harmonic Emphasis" },
    { "waveTablePitchSmooth", "Wavetable Pitch Smoothing" },
    { "waveTableMetallic", "Wavetable Metallic Partials" },
    { "waveTableInterval", "Wavetable Harmonic Interval" },
    { "waveTableSpread", "Wavetable Stereo Spread" },
    { "waveTableOddEven", "Wavetable Odd and Even Harmonics" },
    { "waveTableDetail", "Wavetable Spectral Detail" },
    { "waveTableIntervalMix", "Wavetable Interval Mix" },
    { "waveTableDetune", "Wavetable Secondary Voice Detune" },
    { "waveTableCarrierNote", "Wavetable Carrier Note" },
    { "waveTableAttack", "Wavetable Spectral Attack" },
    { "waveTableRelease", "Wavetable Spectral Release" },
    { "waveTableDrift", "Wavetable Harmonic Drift" },
    { "grainBufferLength", "Buffer Length" },
    { "grainBufferStart", "Buffer Start" },
    { "grainBufferSpeed", "Buffer Speed" },
    { "grainOverdub", "Buffer Overdub" },
    { "grainSlices", "Buffer Slices" },
    { "grainScramble", "Buffer Scramble" },
    { "grainRepeat", "Buffer Slice Repeat" },
    { "grainSkip", "Buffer Slice Skip" },
    { "grainRatchet", "Buffer Ratchet" },
    { "grainProbability", "Buffer Probability" },
    { "grainSwing", "Buffer Swing" },
    { "grainThreshold", "Buffer Capture Threshold" },
    { "grainLengthGrid", "Buffer Length Division", TargetResponse::mirrored },
    { "grainCaptureGrid", "Buffer Capture Grid", TargetResponse::mirrored },
    { "grainRefresh", "Buffer Auto Refresh", TargetResponse::mirrored },
    { "bufferPitch", "Buffer Pitch" },
    { "bufferMix", "Buffer Mix" },
    { "bufferGrainSize", "Buffer Grain Size" },
    { "bufferGrainDensity", "Buffer Grain Density" },
    { "grainCaptureAction", "Buffer Capture" },
    { "grainHold", "Buffer Hold" },
    { "speakPitch", "Speech Pitch" },
    { "speakSpeed", "Speaking Speed" },
    { "speakMouth", "Mouth Resonance" },
    { "speakThroat", "Throat Resonance" },
    { "speakExpression", "Speech Expression" },
    { "speakBreath", "Speech Breath" },
    { "speakHighCut", "Speech High Cut" },
    { "speakLevel", "Speech Level" },
    { "speakRobot", "Robot Character" },
    { "speakAction", "Speak Trigger" },
    { "speakVoice", "Voice Character" },
    { "speakSibilance", "Sibilance" },
    { "sendTune", "Tune Send" },
    { "sendPitch", "Pitch Send" },
    { "sendFreq", "Frequency Shifter Send" },
    { "sendHarmony", "Harmony Send" },
    { "sendFreeze", "Freeze Send" },
    { "sendGrain", "Grain Send" },
    { "sendVocoder", "Vocoder Send" },
    { "sendMorph", "Morph Send" },
    { "sendDeEss", "De-Esser Send" },
    { "sendChannel", "Channel Send" },
    { "sendBuffer", "Buffer Send" },
    { "sendSpeak", "Speak Send" },
    { "bypass", "Bypass" },
    { "tuneEnabled", "TUNE Power" },
    { "pitchEnabled", "PITCH Power" },
    { "freqEnabled", "FREQ Power" },
    { "harmonyEnabled", "HARMONY Power" },
    { "freezeEnabled", "FREEZE Power" },
    { "grainEnabled", "GRAIN Power" },
    { "vocoderEnabled", "VOCODER Power" },
    { "morphEnabled", "MORPH Power" },
    { "deEssEnabled", "DE-ESS Power" },
    { "channelEnabled", "CHANNEL Power" },
    { "grainBufferOn", "BUFFER Power" },
    { "speakEnabled", "SPEAK Power" },
    { "envSensitivity", "ENV Sens" },
    { "envAttack", "ENV Attack" },
    { "envRelease", "ENV Release" },
    { "envHP", "ENV HP" },
    { "envLP", "ENV LP" },
    { "envDepth", "ENV Depth" },
    { "envEnabled", "ENV Power" },
    { "envExternal", "ENV Source" }
}};

inline constexpr int mixTargetChoice = 1;
inline constexpr int outputTargetChoice = 2;
inline constexpr int sequencerAttackTargetChoice = 3;
inline constexpr int sequencerReleaseTargetChoice = 4;
inline constexpr int sequencerDepthTargetChoice = 5;
inline constexpr int sequencerOffsetTargetChoice = 6;
inline constexpr int sequencerStartTargetChoice = 7;
inline constexpr int sequencerEndTargetChoice = 8;
inline constexpr int sequencerGateShortTargetChoice = 9;
inline constexpr int sequencerGateLongTargetChoice = 10;
inline constexpr int pitchSemitonesTargetChoice = 11;
inline constexpr int pitchFineTargetChoice = 12;
inline constexpr int tuneAmountTargetChoice = 13;
inline constexpr int tuneSpeedTargetChoice = 14;
inline constexpr int pitchFormantTargetChoice = 15;
inline constexpr int harmonyFirstTargetChoice = 16;
inline constexpr int freqFirstTargetChoice = 28;
inline constexpr int freezeFirstTargetChoice = 33;
inline constexpr int morphFirstTargetChoice = 37;
inline constexpr int vocoderFirstTargetChoice = 42;
inline constexpr int deEssFirstTargetChoice = 48;
inline constexpr int channelFirstTargetChoice = 53;
inline constexpr int tuneToleranceTargetChoice = 60;
inline constexpr int tuneVibratoTargetChoice = 61;
inline constexpr int tuneReferenceTargetChoice = 62;
inline constexpr int pitchPreserveTargetChoice = 63;
inline constexpr int pitchGlideTargetChoice = 64;
inline constexpr int pitchDetuneTargetChoice = 65;
inline constexpr int pitchTransientTargetChoice = 66;
inline constexpr int pitchBlendTargetChoice = 67;
inline constexpr int pitchFeedbackTargetChoice = 68;
inline constexpr int freqExtraFirstTargetChoice = 69;
inline constexpr int freqDivisionTargetChoice = 73;
inline constexpr int harmonyExtraFirstTargetChoice = 74;
inline constexpr int freezeExtraFirstTargetChoice = 86;
inline constexpr int vocoderExtraFirstTargetChoice = 90;
inline constexpr int vocoderBandsTargetChoice = 93;
inline constexpr int morphExtraFirstTargetChoice = 94;
inline constexpr int deEssExtraFirstTargetChoice = 98;
inline constexpr int channelExtraFirstTargetChoice = 100;
inline constexpr int vocoderToneFirstTargetChoice = 105;
inline constexpr int freezeCreativeFirstTargetChoice = 112;
inline constexpr int freqRelativeTargetChoice = 115;
inline constexpr int freezeGlideTargetChoice = 116;
inline constexpr int grainFirstTargetChoice = 117;
inline constexpr int grainBufferFirstTargetChoice = 215;
inline constexpr int bufferTextureFirstTargetChoice = 230;
inline constexpr int bufferCaptureTargetChoice = 234;
inline constexpr int bufferHoldTargetChoice = 235;
inline constexpr int speakFirstTargetChoice = 236;
inline constexpr int speakRobotTargetChoice = 244;
inline constexpr int speakTriggerTargetChoice = 245;
inline constexpr int speakVoiceTargetChoice = 246;
inline constexpr int speakSibilanceTargetChoice = 247;
inline constexpr int sendFirstTargetChoice = 248;
inline constexpr int migrateSchema23TargetChoice(int choice) noexcept
{
    return choice==244?0:choice;
}

inline constexpr int sequencerGateAttackTargetChoice = 151;
inline constexpr int sequencerGateReleaseTargetChoice = 152;
inline constexpr int spectralFirstTargetChoice = 153;
inline constexpr int talkFirstTargetChoice = 169;
inline constexpr int wavetableFirstTargetChoice = 183;
// Schema 16 contained CARRIER at choice 211. Remove that one target
// without allowing its old assignment to address NOTE or another control.
inline constexpr int retiredWavetableCarrierChoice = 211;
inline constexpr int migrateSchema16TargetChoice(int choice) noexcept
{
    return choice==retiredWavetableCarrierChoice?0:choice>retiredWavetableCarrierChoice?choice-1:choice;
}
inline constexpr int wavetableTargetChoiceForIndex(int index) noexcept
{
    return migrateSchema16TargetChoice(wavetableFirstTargetChoice+index);
}

inline constexpr int bypassTargetChoice=260;
inline constexpr int modulePowerFirstTargetChoice=261;
inline constexpr int envSensitivityTargetChoice=273;
inline constexpr int envAttackTargetChoice=274;
inline constexpr int envReleaseTargetChoice=275;
inline constexpr int envHPTargetChoice=276;
inline constexpr int envLPTargetChoice=277;
inline constexpr int envDepthTargetChoice=278;
inline constexpr int envEnabledTargetChoice=279;
inline constexpr int envExternalTargetChoice=280;
inline constexpr int envBank=3;
inline constexpr bool isEnvelopeDestination(int choice) noexcept
{
    return choice > 0 && choice < envSensitivityTargetChoice
        && !(choice>=sequencerAttackTargetChoice && choice<=sequencerGateLongTargetChoice)
        && !(choice>=139 && choice<=152)
        && choice!=bufferCaptureTargetChoice && choice!=speakTriggerTargetChoice;
}
inline constexpr int canonicalTargetChoice(int choice) noexcept { return choice; }
inline juce::String envTargetId(int slot) { return "envTarget" + juce::String(slot + 1); }
inline juce::String envTargetDepthId(int slot) { return envTargetId(slot) + "_depth"; }
inline juce::String envTargetEnabledId(int slot) { return envTargetId(slot) + "_enabled"; }

inline constexpr int bankControlChoice(int baseChoice, int bank) noexcept
{
    return bank == 0 ? baseChoice : 139 + (bank - 1) * 6 + baseChoice - sequencerAttackTargetChoice;
}

inline int targetChoiceForParameter(const juce::String& parameterId)
{
    for (size_t index = 0; index < targets.size(); ++index)
        if (parameterId == targets[index].parameterId)
            return static_cast<int>(index) + 1;
    return 0;
}

inline juce::String targetName(int choice)
{
    if (choice <= 0 || choice > static_cast<int>(targets.size()))
        return {};
    return targets[static_cast<size_t>(choice - 1)].displayName;
}

inline juce::String stepParameterId(int step, int bank = 0)
{
    return bankId("seqStep" + juce::String(step + 1), bank);
}

inline juce::String gateStepParameterId(int step)
{
    return "sequencerGateStep" + juce::String(step + 1);
}

inline GateStepMode gateStepModeFromChoice(float choice) noexcept
{
    return static_cast<GateStepMode>(juce::jlimit(
        static_cast<int>(GateStepMode::off),
        static_cast<int>(GateStepMode::rest),
        static_cast<int>(std::lround(choice))));
}

// Two cascaded one-poles give an S-shaped step response, with a soft start
// and tail. Keep both states across interrupted pulses and routing changes.
inline double gateSmoothingCoefficient(float milliseconds, double sampleRate) noexcept
{
    // Zero is a true hard edge, not a short ramp. Avoid division by zero.
    if (milliseconds <= 0.0f) return 1.0;
    const double seconds = 0.001 * std::clamp(static_cast<double>(milliseconds), 0.0, 100.0);
    return -std::expm1(-1.0 / (seconds * (std::max)(1.0, sampleRate)));
}

class GateEnvelope
{
public:
    void reset() noexcept { stage = gain = 1.0; }
    bool open() const noexcept { return stage == 1.0 && gain == 1.0; }

    float advance(float target, double attack, double release) noexcept
    {
        const double end = static_cast<double>(target);
        if (stage == end && gain == end)
            return target;
        // Bypass both stages on an instantaneous opening/closing edge,
        // even when the previous pulse was interrupted mid-envelope.
        if ((attack >= 1.0 && (end > stage || end > gain))
            || (release >= 1.0 && (end < stage || end < gain)))
        {
            stage = gain = end;
            return target;
        }
        stage += (end - stage) * (end > stage ? attack : release);
        // Choose the second stage's time by its own direction: when the
        // target reverses, it can finish its current motion before turning.
        gain += (stage - gain) * (stage > gain ? attack : release);
        // Snap only below -140 dB of remaining gain error, avoiding tails
        // that never reach exact unity/silence and allowing idle paths to sleep.
        if (std::abs(end - stage) < 1.0e-7 && std::abs(end - gain) < 1.0e-7)
            stage = gain = end;
        return static_cast<float>(gain);
    }
private:
    double stage = 1.0, gain = 1.0;
};

// Independent envelopes at the three existing insertion points. A mode change
// returns the outgoing route to unity using GT ATT (instantaneous at 0 ms).
class GateRouteEnvelopes
{
public:
    void reset() noexcept { for (auto& envelope : routes) envelope.reset(); }
    bool open() const noexcept { return routes[0].open() && routes[1].open() && routes[2].open(); }
    std::array<float, 3> advance(int mode, float target, double attack, double release) noexcept
    {
        std::array<float, 3> gains { 1.0f, 1.0f, 1.0f };
        for (size_t route = 0; route < routes.size(); ++route)
        {
            const bool selected = mode == static_cast<int>(route);
            if (selected || !routes[route].open())
                gains[route] = routes[route].advance(selected ? target : 1.0f, attack, release);
        }
        return gains;
    }
private:
    std::array<GateEnvelope, 3> routes {};
};

inline float gateStepTarget(GateStepMode mode, float position,
                            float shortLength, float longLength) noexcept
{
    position = juce::jlimit(0.0f, 1.0f, position);
    shortLength = juce::jlimit(0.10f, 0.60f, shortLength);
    longLength = juce::jlimit(0.65f, 0.95f, longLength);

    switch (mode)
    {
        case GateStepMode::shortStep:
            return position < shortLength ? 1.0f : 0.0f;
        case GateStepMode::longStep:
            return position < longLength ? 1.0f : 0.0f;
        case GateStepMode::rest:
            return 1.0f;
        case GateStepMode::off:
        default:
            return 0.0f;
    }
}

inline juce::String targetParameterId(int slot, int bank = 0)
{
    return bankId("seqTarget" + juce::String(slot + 1), bank);
}

using TargetLayout = dca::targetOwnership::Layout<bankCount, targetSlotCount, targets.size()>;

inline bool isTargetAssignmentId(const juce::String& id)
{
    const auto base = baseId(id);
    if (base.startsWith("envTarget"))
    {
        const auto envNumber = base.substring(9);
        return envNumber.isNotEmpty() && envNumber.containsOnly("0123456789");
    }
    if (!base.startsWith("seqTarget")) return false;
    const auto number = base.substring(9);
    return number.isNotEmpty() && number.containsOnly("0123456789");
}

inline juce::String targetEnabledParameterId(int slot, int bank = 0)
{
    return bankId("seqTargetEnabled" + juce::String(slot + 1), bank);
}

inline juce::String targetDepthParameterId(int slot, int bank = 0)
{
    return bankId(targetParameterId(slot) + "_depth", bank);
}

inline juce::String targetPhaseParameterId(int slot, int bank = 0)
{
    return bankId(targetParameterId(slot) + "_phase", bank);
}

inline double phaseWithTargetOffset(double phase, int length, Direction direction,
                                    float phaseFraction) noexcept
{
    // A full turn is identical to zero. ONCE never wraps or retriggers.
    phaseFraction = juce::jlimit(0.0f, 1.0f, phaseFraction);
    if (phaseFraction <= 0.0f || phaseFraction >= 1.0f)
        return phase;
    length = juce::jmax(1, length);
    const int cycleLength = direction == Direction::bounce && length > 1
                          ? 2 * (length - 1)
                          : direction == Direction::random ? length * 8 : length;
    return phase + static_cast<double>(phaseFraction) * cycleLength;
}

inline float applyTargetDepth(float canonicalSequenceValue, bool,
                              float depth) noexcept
{
    // Both sequence displays share one canonical domain: 0.5 is
    // neutral, Unipolar uses 0.5-1.0 and Bipolar uses 0.0-1.0. Moving towards
    // that neutral point makes 0% hold the saved destination and 100% retain
    // the established modulation exactly.
    canonicalSequenceValue = juce::jlimit(
        0.0f, 1.0f, canonicalSequenceValue);
    depth = juce::jlimit(0.0f, 1.0f, depth);
    return 0.5f + (canonicalSequenceValue - 0.5f) * depth;
}

// Only the owning bank/slot may publish modulation for a destination.
struct ModulationSample
{
    float canonical = 0.5f, depth = 0.0f;
    bool assigned = false, bipolar = false, negative = false;
};
using ModulationFrame = std::array<ModulationSample, targets.size() + 1>;

// The owning active target requests hard steps only at nonzero target depth,
// with no sequencer attack/release, or when the Step mode holds exact steps.
inline bool hardStepModulation(const ModulationSample& sample, bool stepMode,
                               float attack, float release) noexcept
{
    return sample.assigned && sample.depth > 0.0f
        && (stepMode || (attack <= 0.000001f && release <= 0.000001f));
}

// Keep the normal automation ramp for every other destination. Use this on
// generic parameter ramps, not product-specific engine/transport transitions.
template <typename Smoother, typename Value>
inline void setModulatedTarget(Smoother& smoother, Value value, bool immediate) noexcept
{
    if (immediate) smoother.setCurrentAndTargetValue(value);
    else smoother.setTargetValue(value);
}
inline float modulatedNormalised(float base, const ModulationSample& sample) noexcept
{
    const float canonical = applyTargetDepth(sample.canonical, sample.bipolar, sample.depth);
    if (sample.bipolar)
        return base + (2.0f * canonical - 1.0f) * juce::jmin(base, 1.0f - base);
    const float amount = juce::jlimit(0.0f, 1.0f, 2.0f * canonical - 1.0f);
    return sample.negative ? base - amount * base : base + amount * (1.0f - base);
}
// Both unipolar polarities store magnitude in canonical [0.5, 1].
// Bipolar stores signed values in [0, 1]. Select a discrete state from
// the shaped step FIRST, then apply the individual target depth to that
// state, never to the raw step magnitude before its threshold.
inline float mirroredSelectorNormalised(float base, const ModulationSample& sample,
                                        int choiceCount) noexcept
{
    if (choiceCount < 2) return base;
    const float signedValue=2.0f*juce::jlimit(0.0f,1.0f,sample.canonical)-1.0f;
    const float magnitude=sample.bipolar?std::abs(signedValue):juce::jlimit(0.0f,1.0f,signedValue);
    const float depth=juce::jlimit(0.0f,1.0f,sample.depth);
    if (depth <= 0.0f) return base;
    // A binary switch has no partial state. Below half depth retain the
    // saved state; at half depth or greater use the visible +/-50% crossing.
    if (choiceCount == 2)
        return depth >= 0.5f ? (magnitude >= 0.5f ? 1.0f : 0.0f) : base;
    const float intervals=static_cast<float>(choiceCount-1);
    const float selected=std::round(magnitude*intervals)/intervals;
    // For a radio group, depth limits movement from its saved choice toward
    // the already selected option; snap the result to a legal choice.
    return std::round((base+(selected-base)*depth)*intervals)/intervals;
}
inline float combineModulation(float base, const std::array<ModulationFrame, bankCount>& frames,
                               int target, int selectorChoiceCount = 0) noexcept
{
    for (const auto& frame : frames)
    {
        const auto& sample = frame[static_cast<size_t>(target)];
        if (sample.assigned)
            return juce::jlimit(0.0f, 1.0f, selectorChoiceCount > 0
                ? mirroredSelectorNormalised(base, sample, selectorChoiceCount) : modulatedNormalised(base, sample));
    }
    return juce::jlimit(0.0f, 1.0f, base);
}
// The visible Power LED is the opposite of the stored Bypass parameter.
// Evaluate the shared switch threshold in Power space, then return Bypass
// space to the existing audio crossfade and animation code.
inline float combineBypassAsPower(float baseBypass,
    const std::array<ModulationFrame, bankCount>& frames) noexcept
{
    return 1.0f - combineModulation(1.0f - baseBypass, frames, bypassTargetChoice, 2);
}
inline double beatsForRate(int rateIndex) noexcept
{
    constexpr std::array<double, rateChoiceCount> beats
    {
        1.0 / 32.0, 1.0 / 24.0, 1.0 / 16.0, 1.0 / 12.0,
        1.0 / 8.0, 1.0 / 6.0, 1.0 / 4.0, 1.0 / 3.0,
        1.0 / 2.0, 2.0 / 3.0, 1.0, 4.0 / 3.0, 2.0, 4.0
    };
    return beats[static_cast<size_t>(juce::jlimit(
        0, rateChoiceCount - 1, rateIndex))];
}

inline unsigned hash(unsigned value) noexcept
{
    value ^= value >> 16;
    value *= 0x7feb352dU;
    value ^= value >> 15;
    value *= 0x846ca68bU;
    value ^= value >> 16;
    return value;
}

inline int greatestCommonDivisor(int left, int right) noexcept
{
    while (right != 0)
    {
        const int remainder = left % right;
        left = right;
        right = remainder;
    }
    return left;
}

inline int randomOffset(int tick, int length) noexcept
{
    if (length <= 1)
        return 0;
    const int shuffle = tick / length;
    const int position = tick % length;
    const unsigned seed = hash(static_cast<unsigned>(length * 131
                                                     + shuffle * 977));
    int stride = 1 + static_cast<int>(seed
        % static_cast<unsigned>(length - 1));
    while (greatestCommonDivisor(stride, length) != 1)
        stride = stride % (length - 1) + 1;
    const int offset = static_cast<int>(
        hash(static_cast<unsigned>(length) ^ 0x9e3779b9U)
        % static_cast<unsigned>(length));
    return (offset + (shuffle & 1) + position * stride) % length;
}

struct Position
{
    int current = 0;
    int previous = 0;
    float fraction = 0.0f;
};

// One-shot playback has a half-open range. Never wrap the gate or modulation.
inline bool oncePhaseActive(double phase, int length) noexcept
{
    return phase >= 0.0 && phase < static_cast<double>(length);
}

inline Position positionForPhase(double phase, int length,
                                 Direction direction) noexcept
{
    length = juce::jmax(1, length);
    if (direction == Direction::once)
    {
        phase = juce::jlimit(0.0, static_cast<double>(length), phase);
        const int tick = juce::jmin(length - 1, static_cast<int>(std::floor(phase)));
        return { tick, juce::jmax(0, tick - 1),
                 static_cast<float>(phase - static_cast<double>(tick)) };
    }
    const int cycleLength = direction == Direction::bounce && length > 1
                          ? 2 * (length - 1)
                          : direction == Direction::random ? length * 8
                          : length;
    phase = std::fmod(phase, static_cast<double>(cycleLength));
    if (phase < 0.0)
        phase += static_cast<double>(cycleLength);
    const int tick = juce::jlimit(
        0, cycleLength - 1, static_cast<int>(std::floor(phase)));
    const auto offsetAt = [=](int value)
    {
        value = (value % cycleLength + cycleLength) % cycleLength;
        if (direction == Direction::reverse)
            return length - 1 - value;
        if (direction == Direction::bounce && value >= length)
            return cycleLength - value;
        if (direction == Direction::random)
            return randomOffset(value, length);
        return value;
    };
    return { offsetAt(tick), offsetAt(tick - 1),
             static_cast<float>(phase - std::floor(phase)) };
}

inline float transition(float previous, float current, float position,
                        float attack, float release) noexcept
{
    previous = juce::jlimit(0.0f, 1.0f, previous);
    current = juce::jlimit(0.0f, 1.0f, current);
    if (std::abs(current - previous) <= 0.0001f)
        return current;
    const float amount = juce::jlimit(
        0.0f, 1.0f, current >= previous ? attack : release);
    if (amount <= 0.000001f)
        return current;
    const float progress = juce::jlimit(0.0f, 1.0f, position / amount);
    const float eased = 1.0f - (1.0f - progress) * (1.0f - progress);
    return previous + eased * (current - previous);
}

inline float applyDepthOffset(float value, float minimum, float maximum,
                              float depth, float offsetAmount,
                              bool bipolar) noexcept
{
    value = juce::jlimit(0.0f, 1.0f, value);
    minimum = juce::jlimit(0.0f, 1.0f, minimum);
    maximum = juce::jlimit(minimum, 1.0f, maximum);
    depth = juce::jlimit(-1.0f, 1.0f, depth);
    offsetAmount = juce::jlimit(-1.0f, 1.0f, offsetAmount);
    const float lowerLimit = bipolar ? -1.0f : 0.0f;
    const auto toWorking = [lowerLimit](float input)
    {
        return juce::jlimit(lowerLimit, 1.0f, 2.0f * input - 1.0f);
    };
    const auto fromWorking = [](float input)
    {
        return juce::jlimit(0.0f, 1.0f, 0.5f * (input + 1.0f));
    };
    float workingValue = toWorking(value);
    float workingMinimum = toWorking(minimum);
    float workingMaximum = toWorking(maximum);
    if (depth <= 0.0f)
    {
        // Preserve the original contraction and neutral arithmetic exactly.
        const float scale = 1.0f + depth;
        workingValue *= scale;
        workingMinimum *= scale;
        workingMaximum *= scale;
    }
    else
    {
        // Positive DEPTH is the inverse of contraction: every step travels
        // linearly toward its full-scale endpoint, including silent steps.
        // Both unipolar modes share a positive magnitude; the negative mode's
        // sign is applied later. Bipolar retains the original sign (zero ties
        // go toward positive full scale). The original steps are never edited.
        const auto expand = [depth, bipolar](float input)
        {
            const float endpoint = bipolar && input < 0.0f ? -1.0f : 1.0f;
            return input * (1.0f - depth) + endpoint * depth;
        };
        workingValue = expand(workingValue);
        workingMinimum = expand(workingMinimum);
        workingMaximum = expand(workingMaximum);
    }
    const float offset = offsetAmount >= 0.0f
        ? offsetAmount * (1.0f - workingMaximum)
        : (-offsetAmount) * (lowerLimit - workingMinimum);
    return fromWorking(workingValue + offset);
}

inline float evaluate(
    const std::array<float, stepCount>& steps,
    double phase, int firstStep, int lastStep, Direction direction,
    float attack, float release, int* activeStep = nullptr) noexcept
{
    firstStep = juce::jlimit(0, stepCount - 1, firstStep);
    lastStep = juce::jlimit(firstStep, stepCount - 1, lastStep);
    const auto position = positionForPhase(
        phase, lastStep - firstStep + 1, direction);
    const int currentStep = firstStep + position.current;
    const int previousStep = firstStep + position.previous;
    if (activeStep != nullptr)
        *activeStep = currentStep;
    return transition(steps[static_cast<size_t>(previousStep)],
                      steps[static_cast<size_t>(currentStep)],
                      position.fraction, attack, release);
}

inline std::array<float, stepCount> makeWaveform(Waveform waveform,
                                                 bool bipolar) noexcept
{
    std::array<float, stepCount> result {};
    const int preset = static_cast<int>(waveform);
    const bool doubled = (preset & 1) != 0;
    const int shape = preset / 2;
    const int period = doubled ? stepCount / 2 : stepCount;
    for (int step = 0; step < stepCount; ++step)
    {
        const int local = step % period;
        const float phase = static_cast<float>(local)
                          / static_cast<float>(period);
        float value = 0.0f;
        if (shape == 0)
            value = static_cast<float>(local) / static_cast<float>(period - 1);
        else if (shape == 1)
            value = 1.0f - static_cast<float>(local)
                          / static_cast<float>(period - 1);
        else if (shape == 2)
            value = 0.5f + 0.5f * std::sin(
                juce::MathConstants<float>::twoPi * phase);
        else if (shape == 3)
            value = 1.0f - std::abs(2.0f * phase - 1.0f);
        else if (shape == 4)
            value = phase < 0.25f ? 1.0f : 0.0f;
        else if (shape == 5)
            value = phase < 0.50f ? 1.0f : 0.0f;
        else
            value = phase < 0.75f ? 1.0f : 0.0f;
        result[static_cast<size_t>(step)] = bipolar
            ? juce::jlimit(0.0f, 1.0f, value)
            : 0.5f + 0.5f * juce::jlimit(0.0f, 1.0f, value);
    }
    return result;
}
}
