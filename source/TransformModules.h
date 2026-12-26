#pragma once

#include "TransformPitchRouting.h"
#include "TransformHarmony.h"
#include "TransformFreq.h"
#include "TransformFreeze.h"
#include "TransformGrain.h"
#include "TransformMorph.h"
#include "TransformWavetable.h"
#include "TransformVocoder.h"
#include "TransformCreativeModes.h"
#include "TransformDeEss.h"
#include "TransformChannel.h"
#include <array>
#include <cstddef>
#include <algorithm>
#include <utility>
#include <vector>

namespace transform::modules
{
enum class Id : std::size_t
{
    tune, pitch, freq, harmony, freeze, grain, vocoder, morph, deEss, channel, count
};
inline constexpr std::size_t count = static_cast<std::size_t>(Id::count);
constexpr std::size_t index(Id id) noexcept { return static_cast<std::size_t>(id); }

struct Info
{
    const char* parameterId;
    const char* name;
    const char* description;
    const char* plannedControls;
};
inline constexpr std::array<Info, count> info {{
    { "tuneEnabled", "TUNE", "Detect notes and correct pitch to a selected scale.", "Chromatic tuner | Scale-based spectral correction" },
    { "pitchEnabled", "PITCH", "Transpose notes and change vocal resonances independently.", "Spectral, vocal and granular pitch shifting | Cascading feedback" },
    { "freqEnabled", "FREQ", "Displace frequencies by a fixed number of Hz.", "Shift in Hz | Stereo offset | Feedback | Sidebands" },
    { "harmonyEnabled", "HARMONY", "Add up to four pitched harmony voices to the lead.", "Four parallel voices | Interval | Pan | Level" },
    { "freezeEnabled", "FREEZE", "Capture audio as grains or pitched micro-loops, or convert rhythm to shaker percussion.", "Granular | Micro-loop | Shaker" },
    { "grainEnabled", "GRAIN", "Continuously reconstruct incoming audio with independently manipulated grains.", "Granular resynthesis | Pitch | Randomisation | Feedback" },
    { "vocoderEnabled", "VOCODER", "Apply the input spectral envelope to a carrier, or articulate vowels with Talk Box.", "8–48-band filter bank | MIDI synth | Noise | Sidechain | Talk Box" },
    { "morphEnabled", "MORPH", "Resynthesise detected notes or selected spectral components.", "Pitch-following harmonics | Reed | Metallic | Spectral and wavetable resynthesis" },
    { "deEssEnabled", "DE-ESS", "Reduce excessive sibilant frequencies in the input.", "Frequency | Threshold | Reduction | Attack and release" },
    { "channelEnabled", "CHANNEL", "Shape vocal dynamics, tone and harmonic saturation.", "Gate | Adjustable compressor | Low cut | Low, mid and high EQ | Presence | Saturation" }
}};

// Factory serial order retained for old presets and the initial selector layout.
inline constexpr std::array<Id, count> signalOrder {{
    Id::deEss, Id::tune, Id::pitch, Id::harmony, Id::freeze, Id::grain,
    Id::morph, Id::vocoder, Id::freq, Id::channel
}};
using Enabled = std::array<bool, count>;

// Fixed internal relationship: TUNE, PITCH and HARMONY are one linked stage.
// Remaining seven stages can be swapped freely, with rank zero the old path.
enum class FxStage : int { deEss, lead, freeze, grain, morph, vocoder, freq, channel };
inline constexpr int fxStageCount=8, fxOrderCount=40320;
using FxOrder=std::array<FxStage,fxStageCount>;
inline constexpr FxOrder factoryFxOrder {{ FxStage::deEss,FxStage::lead,FxStage::freeze,FxStage::grain,
    FxStage::morph,FxStage::vocoder,FxStage::freq,FxStage::channel }};
inline constexpr std::array<int,fxStageCount> factorial {{1,1,2,6,24,120,720,5040}};
inline constexpr int validFxOrder(int choice) noexcept { return std::clamp(choice,0,fxOrderCount-1); }
inline FxOrder decodeFxOrder(int choice) noexcept
{
    choice=validFxOrder(choice);
    auto available=factoryFxOrder, result=factoryFxOrder;
    for(int i=0;i<fxStageCount;++i)
    {
        const int weight=factorial[static_cast<std::size_t>(fxStageCount-1-i)];
        const int selected=choice/weight; choice%=weight;
        result[static_cast<std::size_t>(i)]=available[static_cast<std::size_t>(selected)];
        for(int j=selected;j<fxStageCount-1-i;++j)
            available[static_cast<std::size_t>(j)]=available[static_cast<std::size_t>(j+1)];
    }
    return result;
}
inline int encodeFxOrder(const FxOrder& order) noexcept
{
    auto available=factoryFxOrder; int choice=0;
    for(int i=0;i<fxStageCount;++i)
    {
        int selected=0;
        while(selected<fxStageCount-i && available[static_cast<std::size_t>(selected)]!=order[static_cast<std::size_t>(i)]) ++selected;
        if(selected==fxStageCount-i) return 0;
        choice+=selected*factorial[static_cast<std::size_t>(fxStageCount-1-i)];
        for(int j=selected;j<fxStageCount-1-i;++j)
            available[static_cast<std::size_t>(j)]=available[static_cast<std::size_t>(j+1)];
    }
    return choice;
}
inline int swapFxOrderSlots(int choice,int from,int to) noexcept
{
    choice=validFxOrder(choice);
    if(from<0 || from>=fxStageCount || to<0 || to>=fxStageCount || from==to) return choice;
    auto order=decodeFxOrder(choice);
    std::swap(order[static_cast<std::size_t>(from)],order[static_cast<std::size_t>(to)]);
    return encodeFxOrder(order);
}
inline constexpr FxStage stageForModule(Id id) noexcept
{
    switch(id)
    {
        case Id::tune: case Id::pitch: case Id::harmony: return FxStage::lead;
        case Id::deEss:return FxStage::deEss;
        case Id::freeze:return FxStage::freeze;
        case Id::grain:return FxStage::grain;
        case Id::morph:return FxStage::morph;
        case Id::vocoder:return FxStage::vocoder;
        case Id::freq:return FxStage::freq;
        default:return FxStage::channel;
    }
}
inline constexpr Id firstModule(FxStage stage) noexcept
{
    switch(stage)
    {
        case FxStage::lead:return Id::tune;
        case FxStage::deEss:return Id::deEss;
        case FxStage::freeze:return Id::freeze;
        case FxStage::grain:return Id::grain;
        case FxStage::morph:return Id::morph;
        case FxStage::vocoder:return Id::vocoder;
        case FxStage::freq:return Id::freq;
        default:return Id::channel;
    }
}
inline constexpr int stageWidth(FxStage stage) noexcept { return stage==FxStage::lead?3:1; }
inline std::array<Id,count> expandFxOrder(const FxOrder& order) noexcept
{
    std::array<Id,count> result{}; std::size_t pos=0;
    for(auto stage:order)
    {
        result[pos++]=firstModule(stage);
        if(stage==FxStage::lead){result[pos++]=Id::pitch;result[pos++]=Id::harmony;}
    }
    return result;
}
// Dynamis's fade-out/swap/fade-in transition, extended with latency warm-up.
// The order is decoded only at reset or the actual zero-wet switch.
class FxOrderTransition
{
public:
    void prepare(double sr,int choice,int delay) noexcept
    {
        step=static_cast<float>(1.0/std::max(1.0,sr*.01));
        warmupLength=delay;reset(choice);
    }
    void reset(int choice) noexcept
    {
        current=requested=validFxOrder(choice); stages=decodeFxOrder(current);amount=1.0f;warmup=0;
    }
    void request(int choice) noexcept { requested=validFxOrder(choice); }
    bool advance() noexcept
    {
        if(requested!=current)
        {
            amount=std::max(0.0f,amount-step);
            if(amount==0.0f)
            {
                current=requested;stages=decodeFxOrder(current);warmup=warmupLength;
                return true;
            }
        }
        else if(warmup>0) --warmup;
        else amount=std::min(1.0f,amount+step);
        return false;
    }
    const FxOrder& order() const noexcept { return stages; }
    int currentChoice() const noexcept { return current; }
    float wet() const noexcept { return amount; }
private:
    int current=0,requested=0,warmup=0,warmupLength=0;
    float amount=1.0f,step=1.0f;
    FxOrder stages=factoryFxOrder;
};

// TUNE and PITCH share a fixed-latency lead stage, with a corrected reference for PITCH BLEND.
class Chain
{
public:
    void prepare(double sampleRate, int channels, int orderChoice=0) { pitchEngine.prepare(sampleRate, channels); analysisCache.prepare(pitchEngine.latency()); harmonyEngine.prepare(sampleRate, channels); freqEngine.prepare(sampleRate, channels); freezeEngine.prepare(sampleRate, channels); grainEngine.prepare(sampleRate, channels); morphEngine.prepare(sampleRate, channels); spectralEngine.prepare(sampleRate, channels); wavetableEngine.prepare(sampleRate, channels); talkEngine.prepare(sampleRate, channels); vocoderEngine.prepare(sampleRate, channels, latency()); deEssEngine.prepare(sampleRate, channels); channelEngine.prepare(sampleRate, channels); transitionDry.assign(static_cast<std::size_t>(latency()),{}); originalDry.assign(transitionDry.size(),{}); transitionPos=0; transition.prepare(sampleRate,orderChoice,latency()); updateCarrierLatency(); }
    void reset() noexcept { pitchEngine.reset(); harmonyEngine.reset(); freqEngine.reset(); freezeEngine.reset(); grainEngine.reset(); morphEngine.reset(); spectralEngine.reset(); wavetableEngine.reset(); talkEngine.reset(); vocoderEngine.reset(); deEssEngine.reset(); channelEngine.reset(); std::fill(transitionDry.begin(),transitionDry.end(),std::array<float,2>{});std::fill(originalDry.begin(),originalDry.end(),std::array<float,2>{});transitionPos=0;transition.reset(transition.currentChoice());updateCarrierLatency(); }
    int latency() const noexcept { return pitchEngine.latency() + creative::fftSize; }
    void setFxOrder(int choice) noexcept { transition.request(choice); }
    void setEnabled(const Enabled& states) noexcept { enabled = states; }
    void setPitchControls(float semitones, float cents, float formant, bool masterEnabled, const pitch::Enhancements& enhancements = {},
                          float blend = 100.0f, float feedback = 0.0f, int algorithm = 0) noexcept
    {
        const bool active = masterEnabled && isEnabled(Id::pitch);
        pitchEngine.setControls(active, semitones, cents, formant, enhancements, blend, feedback, algorithm);
        // Alternator is centred around the corrected lead, not one of its two grain pitches.
        leadShift = active && algorithm != pitch::alternatorMode ? std::clamp(semitones, -24.0f, 24.0f) + 0.01f * std::clamp(cents, -100.0f, 100.0f) : 0.0f;
        leadFormant = active && algorithm == 0 ? formant : 0.0f;
    }
    void setHarmonyControls(const harmony::VoiceControls& values, bool masterEnabled) noexcept
    {
        harmonyEngine.setControls(masterEnabled && isEnabled(Id::harmony), values, leadShift, leadFormant);
    }
    float harmonyLeadShift() const noexcept { return leadShift; }
    void disableHarmony() noexcept { harmonyEngine.disable(); }
    void setFreqControls(const freq::Controls& values, bool masterEnabled) noexcept
    { freqEngine.setControls(masterEnabled && isEnabled(Id::freq), values); }
    void disableFreq() noexcept { freqEngine.disable(); }
    void setFreezeControls(const freeze::Controls& values, bool masterEnabled) noexcept
    { freezeEngine.setControls(masterEnabled && isEnabled(Id::freeze), values); }
    void disableFreeze() noexcept { freezeEngine.disable(); }
    void setGrainControls(const grain::Controls& values, bool masterEnabled, double bpm) noexcept
    { grainEngine.setControls(masterEnabled && isEnabled(Id::grain), values, bpm); }
    void requestGrainActivity() noexcept { grainEngine.requestActivity(); }
    bool readGrainActivity(grain::Activity& result) const noexcept { return grainEngine.readActivity(result); }
    void publishGrainActivity() noexcept { grainEngine.publishActivityIfRequested(); }
    void disableGrain() noexcept { grainEngine.disable(); }
    void setMorphControls(const morph::Controls& values, bool masterEnabled,
                          const creative::SpectralControls& spectral, const wavetable::Controls& wave, double bpm) noexcept
    {
        const bool on=masterEnabled && isEnabled(Id::morph);
        const bool mode=values.mode==creative::spectralMode;
        const bool waveMode=values.mode==wavetable::mode;
        if(on && !mode && !waveMode) morphEngine.setControls(true, values); else morphEngine.disable();
        spectralEngine.setControls(on && mode, spectral, bpm);
        wavetableEngine.setControls(on && waveMode, wave, bpm);
    }
    void disableMorph() noexcept { morphEngine.disable(); spectralEngine.disable(); wavetableEngine.disable(); }
    void setUserWave(const wavetable::Coefficients& c) noexcept { wavetableEngine.setUserWave(c); }
    void waveMidiEvent(const std::uint8_t* data,int bytes) noexcept { wavetableEngine.midiEvent(data,bytes); }
    void clearWaveMidi() noexcept { wavetableEngine.clearMidi(); }
    void requestWaveGraph() noexcept { wavetableEngine.requestGraph(); }
    bool readWaveGraph(wavetable::Frame& frame) const noexcept { return wavetableEngine.readGraph(frame); }
    void requestSpectrum() noexcept { spectralEngine.requestSpectrum(); }
    void readSpectrum(creative::Spectrum& input, creative::Spectrum& output) const noexcept { spectralEngine.readSpectrum(input,output); }
    void setVocoderControls(const vocoder::Controls& values, bool masterEnabled,
                            const creative::TalkControls& talk, double bpm) noexcept
    {
        const bool on=masterEnabled && isEnabled(Id::vocoder);
        const bool mode=values.carrier==creative::talkMode;
        vocoderEngine.setControls(on && !mode, values);
        talkEngine.setControls(on && mode, talk, bpm);
    }
    void disableVocoder() noexcept { vocoderEngine.disable(); talkEngine.disable(); }
    void setDeEssControls(const deess::Controls& values, bool masterEnabled) noexcept
    { deEssEngine.setControls(masterEnabled && isEnabled(Id::deEss), values); }
    void disableDeEss() noexcept { deEssEngine.disable(); }
    float deEssReductionDb() const noexcept { return deEssEngine.reductionDb(); }
    void setChannelControls(const channel::Controls& values, bool masterEnabled) noexcept
    { channelEngine.setControls(masterEnabled && isEnabled(Id::channel), values); }
    void disableChannel() noexcept { channelEngine.disable(); }
    float channelReductionDb() const noexcept { return channelEngine.reductionDb(); }
    bool vocoderAcceptsMidi() const noexcept { return vocoderEngine.acceptsMidi(); }
    void vocoderMidiEvent(const std::uint8_t* data, int bytes) noexcept { vocoderEngine.midiEvent(data, bytes); }
    bool freezeAcceptsMidi() const noexcept { return freezeEngine.acceptsMidi(); }
    void freezeMidiEvent(const std::uint8_t* data, int bytes) noexcept { freezeEngine.midiEvent(data, bytes); }
    freeze::Status freezeStatus() const noexcept { return freezeEngine.status(); }
    void setTuneCorrection(float semitones, float speedMs) noexcept
    {
        pitchEngine.setCorrection(semitones, speedMs);
        harmonyEngine.setCorrection(semitones, speedMs);
    }
    bool isEnabled(Id id) const noexcept { return enabled[index(id)]; }
    void processFrame(float& left, float& right, float& dryL, float& dryR, float sideL = 0.0f, float sideR = 0.0f, bool sideAvailable = false) noexcept
    {
        // Preserve the gate-conditioned input through the total fixed latency,
        // so a reorder fade does not bypass the INPUT Gate.
        float alignedL=left, alignedR=right;
        if(!transitionDry.empty())
        {
            auto& sample=transitionDry[transitionPos];
            auto& original=originalDry[transitionPos];
            std::swap(alignedL,sample[0]);std::swap(alignedR,sample[1]);
            std::swap(dryL,original[0]);std::swap(dryR,original[1]);
            if(++transitionPos==transitionDry.size()) transitionPos=0;
        }
        if(transition.advance()) updateCarrierLatency();
        for(auto stage:transition.order())
        {
            switch(stage)
            {
                case FxStage::deEss: deEssEngine.process(left,right); break;
                case FxStage::lead:
                {
                    const float harmonyInputL=left,harmonyInputR=right;
                    float unusedDryL=0.0f,unusedDryR=0.0f;
                    pitchEngine.process(left,right,unusedDryL,unusedDryR,&analysisCache);
                    harmonyEngine.process(harmonyInputL,harmonyInputR,left,right,&analysisCache);
                    break;
                }
                case FxStage::freeze: freezeEngine.process(left,right);break;
                case FxStage::grain: grainEngine.process(left,right);break;
                case FxStage::morph:
                {
                    morphEngine.process(left,right);
                    const float waveInputL=left,waveInputR=right;
                    spectralEngine.process(left,right);
                    wavetableEngine.process(waveInputL,waveInputR,left,right);
                    break;
                }
                case FxStage::vocoder:
                    vocoderEngine.process(left,right,sideL,sideR,sideAvailable);
                    talkEngine.process(left,right);
                    break;
                case FxStage::freq: freqEngine.process(left,right);break;
                case FxStage::channel: channelEngine.process(left,right);break;
            }
        }
        const float wet=transition.wet();
        if(wet<1.0f)
        {
            left=alignedL+(left-alignedL)*wet;
            right=alignedR+(right-alignedR)*wet;
        }
    }
private:
    void updateCarrierLatency() noexcept
    {
        int preceding=0;
        for(auto stage:transition.order())
        {
            if(stage==FxStage::vocoder){vocoderEngine.setInputLatency(preceding);break;}
            if(stage==FxStage::lead) preceding+=pitchEngine.latency();
            if(stage==FxStage::morph) preceding+=creative::fftSize;
        }
    }
    FxOrderTransition transition;
    std::vector<std::array<float,2>> transitionDry,originalDry;
    std::size_t transitionPos=0;
    Enabled enabled {};
    pitch::AnalysisCache analysisCache;
    pitch::Lead pitchEngine;
    harmony::Engine harmonyEngine;
    freq::Engine freqEngine;
    freeze::Engine freezeEngine;
    grain::Engine grainEngine;
    morph::Engine morphEngine;
    creative::Spectral spectralEngine;
    wavetable::Engine wavetableEngine;
    creative::TalkBox talkEngine;
    vocoder::Engine vocoderEngine;
    deess::Engine deEssEngine;
    channel::Engine channelEngine;
    float leadShift = 0.0f, leadFormant = 0.0f;
};
}
