#pragma once

#include "TransformPitchRouting.h"
#include "TransformHarmony.h"
#include "TransformFreq.h"
#include "TransformFreeze.h"
#include "TransformGrain.h"
#include "TransformBuffer.h"
#include "TransformMorph.h"
#include "TransformWavetable.h"
#include "TransformVocoder.h"
#include "TransformCreativeModes.h"
#include "TransformDeEss.h"
#include "TransformChannel.h"
#include "TransformSpeak.h"
#include "TransformSends.h"
#include <array>
#include <cstddef>
#include <algorithm>
#include <utility>
#include <vector>

namespace transform::modules
{
enum class Id : std::size_t
{
    tune, pitch, freq, harmony, freeze, grain, vocoder, morph, deEss, channel, buffer, speak, count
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
    { "grainEnabled", "GRAIN", "Continuously reconstruct incoming audio with independently controlled grains.", "Granular resynthesis | Pitch | Randomisation | Feedback" },
    { "vocoderEnabled", "VOCODER", "Apply the input spectral envelope to a carrier, or articulate vowels with Talk Box.", "8–48-band filter bank | MIDI synth | Noise | Sidechain | Talk Box" },
    { "morphEnabled", "MORPH", "Resynthesise detected notes or selected spectral components.", "Pitch-following harmonics | Reed | Metallic | Spectral and wavetable resynthesis" },
    { "deEssEnabled", "DE-ESS", "Reduce excessive sibilant frequencies in the input.", "Frequency | Threshold | Reduction | Attack and release" },
    { "channelEnabled", "CHANNEL", "Shape vocal dynamics, tone and harmonic saturation.", "Gate | Adjustable compressor | Low cut | Low, mid and high EQ | Presence | Saturation" },
    { "grainBufferOn", "BUFFER", "Capture and manipulate a live recording independently of GRAIN.", "Time stretch | Loop | Reverse | Slice rearrangement | Grain texture" },
    { "speakEnabled", "SPEAK", "Generate retro speech from text or phonemes. MIDI notes retrigger the voice.", "Offline voice | Speech and sing | MIDI and sequencer triggers" }
}};

// Factory serial order retained for old presets and the initial selector layout.
inline constexpr std::array<Id, count> signalOrder {{
    Id::speak, Id::deEss, Id::tune, Id::pitch, Id::harmony, Id::freeze, Id::grain, Id::buffer,
    Id::morph, Id::vocoder, Id::freq, Id::channel
}};
using Enabled = std::array<bool, count>;
struct SendInfo { const char* id; const char* name; const char* help; };
inline constexpr std::array<SendInfo,count> sendInfo {{
    { "sendTune", "Tune Send", "Send the corrected lead before PITCH and HARMONY. Enable this auxiliary output in the host." },
    { "sendPitch", "Pitch Send", "Send the processed lead before HARMONY. Enable this auxiliary output in the host." },
    { "sendFreq", "Frequency Shifter Send", "Send the signal after FREQ. Enable this auxiliary output in the host." },
    { "sendHarmony", "Harmony Send", "Send only the added harmony voices. Enable this auxiliary output in the host." },
    { "sendFreeze", "Freeze Send", "Send the signal after FREEZE. Enable this auxiliary output in the host." },
    { "sendGrain", "Grain Send", "Send the signal after GRAIN. Enable this auxiliary output in the host." },
    { "sendVocoder", "Vocoder Send", "Send the signal after VOCODER. Enable this auxiliary output in the host." },
    { "sendMorph", "Morph Send", "Send the signal after MORPH. Enable this auxiliary output in the host." },
    { "sendDeEss", "De-Esser Send", "Send the signal after DE-ESS. Enable this auxiliary output in the host." },
    { "sendChannel", "Channel Send", "Send the signal after CHANNEL. Enable this auxiliary output in the host." },
    { "sendBuffer", "Buffer Send", "Send the signal after BUFFER. Enable this auxiliary output in the host." },
    { "sendSpeak", "Speak Send", "Send the signal after SPEAK. Enable this auxiliary output in the host." }
}};
constexpr int sendBusIndex(Id id) noexcept
{
    for (std::size_t slot=0; slot<signalOrder.size(); ++slot)
        if (signalOrder[slot]==id) return static_cast<int>(slot)+1;
    return 0;
}
using SendLevels = std::array<float,count>;
using SendFrame = std::array<sends::Stereo,count>;


// Fixed internal relationship: TUNE, PITCH and HARMONY are one linked stage.
// Other stages can be swapped freely; rank zero keeps the original serial order.
enum class FxStage : int { deEss, lead, freeze, grain, morph, vocoder, freq, channel, buffer, speak };
inline constexpr int fxStageCount=10, fxOrderCount=3628800;
inline constexpr int nineStageFxOrderCount=362880;
using FxOrder=std::array<FxStage,fxStageCount>;
inline constexpr FxOrder factoryFxOrder {{ FxStage::speak,FxStage::deEss,FxStage::lead,FxStage::freeze,FxStage::grain,FxStage::buffer,
    FxStage::morph,FxStage::vocoder,FxStage::freq,FxStage::channel }};
inline constexpr std::array<int,fxStageCount> factorial {{1,1,2,6,24,120,720,5040,40320,362880}};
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
// Decode the exact eight-stage rank used by schemas <=19, insert BUFFER
// immediately after GRAIN, prepend SPEAK, and rank the ten-stage permutation.
inline constexpr int legacyFxOrderCount=40320;
inline int migrateLegacyFxOrder(int choice) noexcept
{
    choice=std::clamp(choice,0,legacyFxOrderCount-1);
    std::array<FxStage,8> available{{FxStage::deEss,FxStage::lead,FxStage::freeze,FxStage::grain,
        FxStage::morph,FxStage::vocoder,FxStage::freq,FxStage::channel}};
    FxOrder result{};std::size_t pos=0;
    result[pos++]=FxStage::speak;
    for(int i=0;i<8;++i)
    {
        const int weight=factorial[static_cast<std::size_t>(7-i)];
        const int selected=choice/weight;choice%=weight;
        const auto stage=available[static_cast<std::size_t>(selected)];
        result[pos++]=stage;
        if(stage==FxStage::grain)result[pos++]=FxStage::buffer;
        for(int j=selected;j<7-i;++j)
            available[static_cast<std::size_t>(j)]=available[static_cast<std::size_t>(j+1)];
    }
    return encodeFxOrder(result);
}
inline constexpr const char* selectorName(Id id) noexcept
{
    switch(id)
    {
        case Id::harmony:return "HRMNY";
        case Id::vocoder:return "VCDR";
        case Id::channel:return "CHNNL";
        default:return info[index(id)].name;
    }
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
        case Id::buffer:return FxStage::buffer;
        case Id::speak:return FxStage::speak;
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
        case FxStage::buffer:return Id::buffer;
        case FxStage::speak:return Id::speak;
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
    void prepare(double sampleRate, int channels, int orderChoice=0) { speakEngine.prepare(sampleRate); pitchEngine.prepare(sampleRate, channels); analysisCache.prepare(pitchEngine.latency()); harmonyEngine.prepare(sampleRate, channels); freqEngine.prepare(sampleRate, channels); freezeEngine.prepare(sampleRate, channels); grainEngine.prepare(sampleRate, channels); bufferEngine.prepare(sampleRate, channels); morphEngine.prepare(sampleRate, channels); spectralEngine.prepare(sampleRate, channels); wavetableEngine.prepare(sampleRate, channels); talkEngine.prepare(sampleRate, channels); vocoderEngine.prepare(sampleRate, channels, latency()); deEssEngine.prepare(sampleRate, channels); channelEngine.prepare(sampleRate, channels); transitionDry.assign(static_cast<std::size_t>(latency()),{}); originalDry.assign(transitionDry.size(),{}); transitionPos=0; transition.prepare(sampleRate,orderChoice,latency()); sendRouter.prepare(sampleRate,latency()); updateCarrierLatency(); }
    void reset() noexcept { speakEngine.reset(); pitchEngine.reset(); harmonyEngine.reset(); freqEngine.reset(); freezeEngine.reset(); grainEngine.reset(); bufferEngine.reset(); morphEngine.reset(); spectralEngine.reset(); wavetableEngine.reset(); talkEngine.reset(); vocoderEngine.reset(); deEssEngine.reset(); channelEngine.reset(); std::fill(transitionDry.begin(),transitionDry.end(),std::array<float,2>{});std::fill(originalDry.begin(),originalDry.end(),std::array<float,2>{});transitionPos=0;transition.reset(transition.currentChoice());sendRouter.reset();updateCarrierLatency(); }
    int latency() const noexcept { return pitchEngine.latency() + creative::fftSize; }
    void setFxOrder(int choice) noexcept { transition.request(choice); }
    void setEnabled(const Enabled& states) noexcept { enabled = states; }
    void resetSends() noexcept { sendRouter.reset(); pitchEngine.setReferenceSend(false); }
    void setSendControls(const SendLevels& levels, const Enabled& hostBuses, bool master, const Enabled& hardLevels = {}) noexcept
    {
        sendRouter.setControls(levels,hostBuses,enabled,master,hardLevels);
        pitchEngine.setReferenceSend(sendRouter.wants(index(Id::tune)));
    }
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
    void setGrainControls(const grain::Controls& values, bool masterEnabled, double bpm,
                          double hostBeat=std::numeric_limits<double>::quiet_NaN(),double beatsPerBar=4.0) noexcept
    { grainEngine.setControls(masterEnabled && isEnabled(Id::grain), values, bpm, hostBeat, beatsPerBar); }
    void setBufferControls(const grain::Controls& transport, const buffer::Controls& texture,
                           bool masterEnabled,double bpm,double hostBeat,double beatsPerBar) noexcept
    { bufferEngine.setControls(masterEnabled&&isEnabled(Id::buffer),transport,texture,bpm,hostBeat,beatsPerBar); }
    void requestGrainCapture() noexcept { bufferEngine.requestCapture(); }
    void grainMidiEvent(const std::uint8_t* data,int bytes) noexcept { bufferEngine.midiEvent(data,bytes); }
    void requestGrainBufferGraph() noexcept { bufferEngine.requestBufferGraph(); }
    bool readGrainBufferGraph(grain::BufferFrame& frame) const noexcept { return bufferEngine.readBufferGraph(frame); }
    void requestGrainActivity() noexcept { grainEngine.requestActivity(); }
    bool readGrainActivity(grain::Activity& result) const noexcept { return grainEngine.readActivity(result); }
    void publishGrainActivity() noexcept { grainEngine.publishActivityIfRequested(); bufferEngine.publishBufferGraphIfRequested(); }
    void disableGrain() noexcept { grainEngine.disable(); }
    void disableBuffer() noexcept { bufferEngine.disable(); }
    void setSpeakControls(const speak::Controls& c,bool masterEnabled,bool phonetic,bool singing) noexcept
    { speakEngine.setControls(masterEnabled&&isEnabled(Id::speak),c,phonetic,singing); }
    void publishSpeak(const speak::Programs& p,bool stop) noexcept { speakEngine.publish(p,stop); }
    void requestSpeak() noexcept { speakEngine.requestSpeak(); }
    void speakMidiEvent(const std::uint8_t* data,int bytes) noexcept { speakEngine.midiEvent(data,bytes); }
    void disableSpeak() noexcept { speakEngine.disable(); }
    bool speakPlaying() const noexcept { return speakEngine.isPlaying(); }
    float speakTailSeconds() const noexcept { return speakEngine.tailSeconds(); }
    bool speakBeforeLead() const noexcept { return speechBeforeLead; }
    std::array<float,2> leadInput() const noexcept { return currentLeadInput; }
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
    void processFrame(float& left, float& right, float& dryL, float& dryR, float sideL = 0.0f, float sideR = 0.0f, bool sideAvailable = false, SendFrame* sendFrame=nullptr) noexcept
    {
        if(sendFrame) sendFrame->fill({});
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
        if(transition.advance()) { updateCarrierLatency(); sendRouter.invalidateOrder(); }
        int remaining=latency();
        const auto tap=[&](Id id,float l,float r,bool ready=true) noexcept
        {
            if(sendFrame) (*sendFrame)[index(id)]=sendRouter.capture(index(id),l,r,remaining,ready);
        };
        for(auto stage:transition.order())
        {
            switch(stage)
            {
                case FxStage::speak: speakEngine.process(left,right); tap(Id::speak,left,right); break;
                case FxStage::deEss: deEssEngine.process(left,right); tap(Id::deEss,left,right); break;
                case FxStage::lead:
                {
                    currentLeadInput={left,right};
                    const float harmonyInputL=left,harmonyInputR=right;
                    float unusedDryL=0.0f,unusedDryR=0.0f;
                    sends::Stereo tuneTap{}, harmonyTap{};
                    pitchEngine.process(left,right,unusedDryL,unusedDryR,&analysisCache,
                        sendFrame && sendRouter.wants(index(Id::tune)) ? &tuneTap : nullptr);
                    remaining-=pitchEngine.latency();
                    tap(Id::tune,tuneTap[0],tuneTap[1],pitchEngine.referenceSendReady());
                    tap(Id::pitch,left,right);
                    harmonyEngine.process(harmonyInputL,harmonyInputR,left,right,&analysisCache,
                        sendFrame && sendRouter.wants(index(Id::harmony)) ? &harmonyTap : nullptr);
                    tap(Id::harmony,harmonyTap[0],harmonyTap[1]);
                    break;
                }
                case FxStage::freeze: freezeEngine.process(left,right);tap(Id::freeze,left,right);break;
                case FxStage::grain: grainEngine.process(left,right);tap(Id::grain,left,right);break;
                case FxStage::buffer: bufferEngine.process(left,right);tap(Id::buffer,left,right);break;
                case FxStage::morph:
                {
                    morphEngine.process(left,right);
                    const float waveInputL=left,waveInputR=right;
                    spectralEngine.process(left,right);
                    wavetableEngine.process(waveInputL,waveInputR,left,right);
                    remaining-=creative::fftSize;
                    tap(Id::morph,left,right);
                    break;
                }
                case FxStage::vocoder:
                    vocoderEngine.process(left,right,sideL,sideR,sideAvailable);
                    talkEngine.process(left,right);
                    tap(Id::vocoder,left,right);
                    break;
                case FxStage::freq: freqEngine.process(left,right);tap(Id::freq,left,right);break;
                case FxStage::channel: channelEngine.process(left,right);tap(Id::channel,left,right);break;
            }
        }
        const float wet=transition.wet();
        if(wet<1.0f)
        {
            left=alignedL+(left-alignedL)*wet;
            right=alignedR+(right-alignedR)*wet;
            if(sendFrame) for(auto& frame:*sendFrame) { frame[0]*=wet; frame[1]*=wet; }
        }
    }
private:
    void updateCarrierLatency() noexcept
    {
        speechBeforeLead=false;
        for(auto stage:transition.order())
        {
            if(stage==FxStage::speak){speechBeforeLead=true;break;}
            if(stage==FxStage::lead)break;
        }
        int preceding=0;
        for(auto stage:transition.order())
        {
            if(stage==FxStage::vocoder){vocoderEngine.setInputLatency(preceding);break;}
            if(stage==FxStage::lead) preceding+=pitchEngine.latency();
            if(stage==FxStage::morph) preceding+=creative::fftSize;
        }
    }
    FxOrderTransition transition;
    sends::Router<count> sendRouter;
    std::vector<std::array<float,2>> transitionDry,originalDry;
    std::size_t transitionPos=0;
    Enabled enabled {};
    speak::Engine speakEngine;
    bool speechBeforeLead=false;
    std::array<float,2> currentLeadInput{};
    pitch::AnalysisCache analysisCache;
    pitch::Lead pitchEngine;
    harmony::Engine harmonyEngine;
    freq::Engine freqEngine;
    freeze::Engine freezeEngine;
    grain::Engine grainEngine{grain::Engine::Usage::live};
    buffer::Engine bufferEngine;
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
