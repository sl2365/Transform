#pragma once
#include "TransformCreativeModes.h"
#include "TransformTune.h"
#include <cstdint>

namespace transform::wavetable
{
enum Index : std::size_t { wave,morph,robot,shape,warp,smooth,formant,noise,fm,fmRatio,vibRate,vibDepth,sub,blend,gain,sync,division, focus,flatten,emphasis,pitchSmooth,metallic,interval,spread,oddEven,detail, intervalLevel,detune,carrierMode,carrierNote,attack,release,drift, count };
inline constexpr int mode=4, partials=64, cycleSize=1024, graphSize=96;
inline constexpr std::array<const char*,7> names {{ "Digital","Pulse","Saw","Sine","Square","Triangle","User" }};
inline constexpr int userWave=6, sineWave=3;
enum CarrierMode : int { trackedCarrier=0,fixedCarrier,midiCarrier };
inline constexpr std::array<const char*,3> carrierNames{{"Tracked","Fixed","MIDI"}};
inline constexpr int minimumCarrierNote=12,maximumCarrierNote=108,defaultCarrierNote=57;
inline constexpr std::array<grain::Parameter,count> info {{
    {"waveTableWave","WAVE","Select an original factory waveform or the embedded user waveform.","",0,6,1,3,1,"WAVEFORM"},
    {"waveTableMorph","MORPH","Morph the complete measured spectrum into the selected waveform, retaining energy across frequency regions.","%",0,100,.1f,50,1},
    {"waveTableRobot","ROBOT","Lock spectral partial frequencies and phases to a coherent harmonic grid.","%",0,100,.1f,75,1,"HARMONIC QUANTISATION"},
    {"waveTableShape","SHAPE","Tilt harmonic amplitudes from dark to bright; centre retains the original shape.","%",-100,100,.1f,0,1},
    {"waveTableWarp","WARP","Disperse harmonic phases to reshape the reconstructed waveform.","%",-100,100,.1f,0,1},
    {"waveTableSmooth","SMOOTH","Smooth reconstructed spectral amplitudes between analysis frames; pitch tracking has its own smoothing.","ms",0,200,1,25,.5f,"SPECTRAL SMOOTHING"},
    {"waveTableFormant","FORMANT","Shift the measured vocal spectral envelope independently of the fundamental.","st",-12,12,.1f,0,1},
    {"waveTableNoise","NOISE","Retain diffuse upper-frequency articulation without passing the full unpitched input.","%",0,100,.1f,65,1,"UNVOICED NOISE"},
    {"waveTableFM","FM","Frequency-modulate the reconstructed partials at audio rate.","%",0,100,.1f,0,1,"SPECTRAL FREQUENCY MODULATION"},
    {"waveTableFMRatio","FM RATIO","Set the audio-rate modulator frequency relative to the tracked note.","x",.25f,8,.01f,2,.5f,"FM FREQUENCY RATIO"},
    {"waveTableVibRate","VIB RATE","Speed of generated vibrato when host sync is off.","Hz",.1f,20,.01f,5,.5f,"VIBRATO RATE"},
    {"waveTableVibDepth","VIB DPTH","Generate new vibrato independently of TUNE's vibrato preservation.","ct",0,200,1,0,.5f,"VIBRATO DEPTH"},
    {"waveTableSub","SUB","Add a sine oscillator one octave below the tracked note.","%",0,100,.1f,0,1,"SUB OCTAVE"},
    {"waveTableBlend","BLEND","Balance original audio and the complete wavetable resynthesis.","%",0,100,.1f,100,1},
    {"waveTableGain","GAIN","Adjust the reconstructed signal level.","dB",-12,12,.1f,0,1},
    {"waveTableSync","SYNC","Switch vibrato rate between free speed and host-tempo divisions.","",0,1,1,0,1,"VIBRATO SYNC"},
    {"waveTableDivision","VIB RATE","Set vibrato speed in straight or triplet host-tempo divisions.","",1,12,1,5,1,"VIBRATO RATE"},
    {"waveTableFocus","FOCUS","Bias pitch tracking and reconstructed spectral energy towards bass at negative values, or upper-midrange and vocal harmonics at positive values. Centre retains automatic tracking and the original balance.","%",-100,100,.1f,0,1,"PITCH DETECTION FOCUS"},
    {"waveTableFlatten","FLATTEN","Stabilise natural pitch fluctuations with sustained chromatic note locking and tighter partial tuning. Generated vibrato remains independent.","%",0,100,.1f,0,1,"PITCH FLATTENING"},
    {"waveTableEmphasis","EMPHASIS","Strongly accentuate prominent spectral partials over weaker ones and preserve their attacks, with level compensation.","%",0,100,.1f,0,1,"HARMONIC EMPHASIS"},
    {"waveTablePitchSmooth","P SMOOTH","Negative values speed pitch response; positive values slow it and smooth measured partial frequencies. Zero retains the automatic response independently of SMOOTH.","%",-100,100,.1f,0,1,"PITCH SMOOTHING"},
    {"waveTableMetallic","METALLIC","Blend phase-continuous, stretched inharmonic carriers into the harmonic reconstruction for bell-like and metallic textures.","%",0,100,.1f,0,1,"METALLIC PARTIALS"},
    {"waveTableInterval","INTERVAL","Add a secondary resynthesised voice at a selected interval from two octaves below to two above. Zero turns the additional voice off unless Detune is used.","st",-24,24,1,0,1,"HARMONIC INTERVAL"},
    {"waveTableSpread","SPREAD","Separate upper reconstructed partials across the stereo field with complementary panning. Bass retains its original stereo image; mono operation is unchanged.","%",0,100,.1f,0,1,"STEREO SPREAD"},
    {"waveTableOddEven","ODD/EVEN","Bias the reconstructed harmonic spectrum towards odd harmonics at negative values or even harmonics at positive values. Centre keeps the original balance.","%",-100,100,.1f,0,1,"ODD AND EVEN HARMONICS"},
    {"waveTableDetail","DETAIL","Turn left to soften fine spectral structure by blending neighbouring harmonic regions, or right to retain closer independent spectral peaks. Centre uses the original analysis resolution.","%",-100,100,.1f,0,1,"SPECTRAL DETAIL"},
    {"waveTableIntervalMix","INT MIX","Balance the voices: -100% is primary only, 0% is equal power, and 100% is secondary only. The factory -30% retains the original 35% secondary power.","%",0,100,.1f,35,1,"INTERVAL MIX"},
    {"waveTableDetune","DETUNE","Detune the secondary voice up to one semitone either side of Interval. With Interval off, any nonzero Detune creates a unison voice.","ct",-100,100,1,0,1,"SECONDARY VOICE DETUNE"},
    {"waveTableCarrierMode","CARRIER","Tracked follows input pitch; Fixed uses Note; MIDI follows the most recently held note and falls back to Note when none is held. The input spectrum continues to shape the carrier.","",0,2,1,0,1,"CARRIER MODE"},
    {"waveTableCarrierNote","NOTE","Set the fixed carrier note (C0 to C8), also used when no MIDI note is held. MIDI notes outside this range use its nearest endpoint.","",minimumCarrierNote,maximumCarrierNote,1,defaultCarrierNote,1,"CARRIER NOTE"},
    {"waveTableAttack","ATT","Set the rise time of reconstructed partials and their overall envelope. AUTO uses the existing spectral smoothing behaviour.","ms",0,500,1,0,.5f,"SPECTRAL ATTACK"},
    {"waveTableRelease","REL","Set the fall time of reconstructed partials and their overall envelope. AUTO uses the existing spectral smoothing behaviour.","ms",0,1000,1,0,.5f,"SPECTRAL RELEASE"},
    {"waveTableDrift","DRIFT","Continuously vary individual reconstructed partial frequencies with independent slow pitch motion, from stable to unstable and synthetic.","%",0,100,.1f,0,1,"HARMONIC DRIFT"}
}};
using Controls=std::array<float,count>;
using Cycle=std::array<float,cycleSize>;
using Coefficients=std::array<std::complex<float>,partials>;
using Frame=std::array<float,graphSize+partials>;
static constexpr float twoPi=static_cast<float>(2*creative::pi);
inline Controls defaults() noexcept
{
    Controls result{};
    for(std::size_t i=0;i<info.size();++i) result[i]=info[i].initial;
    return result;
}

// Single-period PCM, DC-free, peak-normalised; no external factory assets.
inline bool normalise(Cycle& samples) noexcept
{
    double dc=0;
    for(auto x:samples){if(!std::isfinite(x)) return false;dc+=x;}
    dc/=cycleSize;
    float peak=0;
    for(auto& x:samples){x-=static_cast<float>(dc);peak=std::max(peak,std::abs(x));}
    if(peak<1.e-6f) return false;
    for(auto& x:samples)x/=peak;
    return true;
}
using PackedCycle=std::array<char,cycleSize*4>;
inline PackedCycle encodeCycle(const Cycle& cycle) noexcept
{
    PackedCycle encoded{};
    constexpr char digits[]="0123456789abcdef";
    for(std::size_t i=0;i<cycle.size();++i)
    {
        const float sample=std::clamp(std::isfinite(cycle[i])?cycle[i]:0.0f,-1.0f,1.0f);
        const auto word=static_cast<unsigned>(std::lround(sample*32767.0f)+32768);
        for(int j=0;j<4;++j)encoded[4*i+static_cast<std::size_t>(j)]=digits[(word>>(12-4*j))&15u];
    }
    return encoded;
}
inline bool decodeCycle(const char* encoded,std::size_t length,Cycle& result) noexcept
{
    if(encoded==nullptr || length!=result.size()*4)return false;
    const auto nibble=[](char ch) -> int
    {
        if(ch>='0' && ch<='9')return ch-'0';
        if(ch>='a' && ch<='f')return ch-'a'+10;
        if(ch>='A' && ch<='F')return ch-'A'+10;
        return -1;
    };
    Cycle decoded{};
    for(std::size_t i=0;i<decoded.size();++i)
    {
        int word=0;
        for(int j=0;j<4;++j)
        {
            const int digit=nibble(encoded[4*i+static_cast<std::size_t>(j)]);
            if(digit<0)return false;
            word=(word<<4)|digit;
        }
        decoded[i]=static_cast<float>(word-32768)/32767.0f;
    }
    if(!normalise(decoded))return false;
    result=decoded;return true;
}
inline Coefficients analyseCycle(const Cycle& samples) noexcept
{
    Coefficients result{};
    for(int n=1;n<=partials;++n)
    {
        std::complex<double> sum{};
        for(int j=0;j<cycleSize;++j)
        {
            const double angle=-2*creative::pi*n*j/cycleSize;
            sum+=static_cast<double>(samples[static_cast<std::size_t>(j)])*std::complex<double>(std::cos(angle),std::sin(angle));
        }
        result[static_cast<std::size_t>(n-1)]=static_cast<std::complex<float>>(sum*(2.0/cycleSize));
    }
    return result;
}
inline Cycle factoryCycle(int index) noexcept
{
    Cycle result{};
    for(int j=0;j<cycleSize;++j)
    {
        const float p=static_cast<float>(j)/cycleSize, a=twoPi*p;
        float x=0;
        switch(index)
        {
            case 0:x=.65f*std::sin(a)+.3f*std::sin(3*a+.4f)+.24f*std::sin(7*a)+.16f*std::sin(11*a+.8f);break;
            case 1:x=p<.22f?1.0f:-1.0f;break;
            case 2:x=2*p-1;break;
            case 4:x=p<.5f?1.0f:-1.0f;break;
            case 5:x=1-4*std::abs(p-.5f);break;
            default:x=std::sin(a);break;
        }
        result[static_cast<std::size_t>(j)]=x;
    }
    normalise(result);
    return result;
}

// A single non-audio writer, serialised by the processor state lock; audio
// copies atomics once per block and retains the previous complete table on contention.
class UserMailbox
{
public:
    void publish(const Coefficients& c) noexcept
    {
        revision.fetch_add(1);
        for(std::size_t i=0;i<c.size();++i){data[2*i].store(c[i].real());data[2*i+1].store(c[i].imag());}
        revision.fetch_add(1);
    }
    bool read(Coefficients& result, unsigned& seen) const noexcept
    {
        const auto before=revision.load();
        if(before==seen || (before&1u)) return false;
        Coefficients copy{};
        for(std::size_t i=0;i<copy.size();++i)copy[i]={data[2*i].load(),data[2*i+1].load()};
        if(revision.load()!=before) return false;
        result=copy;seen=before;return true;
    }
private:
    std::array<std::atomic<float>,2*partials> data{};
    std::atomic<unsigned> revision{0};
};
static_assert(std::atomic<float>::is_always_lock_free && std::atomic<unsigned>::is_always_lock_free,
              "Wavetable mailboxes require lock-free atomics");

// Windowed sinusoidal spectral reconstruction. Each analysis frame groups
// spectral energy into a complete harmonic grid rather than selecting only
// the first few multiples of a monophonic estimate. A bounded FFT synthesis
// kernel reconstructs fractional-bin sinusoidal carriers with overlap-add.
// The caller supplies the already-aligned dry/other MORPH output.
class CarrierNotes
{
public:
    void reset() noexcept { order={};serial=0;latest=-1; }
    void event(const unsigned char* data,int bytes) noexcept
    {
        if(data==nullptr || bytes<3)return;
        const int command=data[0]&0xf0,channel=data[0]&15,noteNumber=data[1]&127;
        if(command==0x90 && data[2]!=0)
        {
            order[channel][noteNumber]=++serial;
            latest=noteNumber;
            return;
        }
        if(command==0x80 || command==0x90)
            order[channel][noteNumber]=0;
        else if(command==0xb0 && (noteNumber==120 || noteNumber==123))
            order[channel].fill(0);
        else return;
        std::uint64_t mostRecent=0;latest=-1;
        for(const auto& notes:order)
            for(int n=0;n<128;++n)
                if(notes[n]>mostRecent){mostRecent=notes[n];latest=n;}
    }
    int note() const noexcept {return latest;}
private:
    std::array<std::array<std::uint64_t,128>,16> order{};
    std::uint64_t serial=0;
    int latest=-1;
};

class Engine
{
    using Complex=std::complex<float>;
    static constexpr int size=creative::fftSize, hop=creative::hop, bins=size/2+1;
    static constexpr int slots=bins, kernelSteps=512, kernelRadius=4, waveOrders=partials;
    struct Channel
    {
        std::array<float,size> input{},sum{};
        std::array<Complex,bins> analysis{};
        std::array<float,bins> binPower{};
        std::array<float,slots> power{},weightedHz{},breath{},smoothed{},shaped{};
        float envelopePower=0;
    };
    struct WaveLookup
    {
        std::array<float,waveOrders> power{},argument{};
        std::array<float,waveOrders+1> cumulativePower{};
        void update(const Coefficients& coefficients) noexcept
        {
            cumulativePower[0]=0;
            for(int i=0;i<waveOrders;++i)
            {
                power[i]=std::norm(coefficients[i]);
                argument[i]=std::arg(coefficients[i]);
                cumulativePower[i+1]=cumulativePower[i]+power[i];
            }
        }
    };
public:
    void prepare(double rate,int channels) noexcept
    {
        sr=std::isfinite(rate) && rate>=8000 && rate<=384000?rate:44100;
        stereo=channels>1;
        detector.prepare(sr); focusDetector.prepare(sr);
        for(int i=0;i<size;++i)
        {
            window[i]=.5f-.5f*std::cos(twoPi*static_cast<float>(i)/size);
            int x=i,j=0;for(int bit=size;bit>1;bit>>=1){j=(j<<1)|(x&1);x>>=1;} reverse[i]=j;
        }
        for(int i=0;i<size/2;++i)roots[i]=std::polar(1.0f,-twoPi*static_cast<float>(i)/size);
        // Fourier transform of a centred Hann-windowed sinusoid. A short
        // lookup table avoids transcendental work for every partial/bin.
        const auto sinc=[](double x){return std::abs(x)<1.e-10?1.0:std::sin(creative::pi*x)/(creative::pi*x);};
        for(int i=0;i<=kernelRadius*kernelSteps;++i)
        {
            const double d=static_cast<double>(i)/kernelSteps;
            kernel[i]=static_cast<float>(.5*sinc(d)+.25*sinc(d-1)+.25*sinc(d+1));
        }
        for(int i=0;i<userWave;++i)
        {
            const auto index=static_cast<std::size_t>(i);
            factory[index]=analyseCycle(factoryCycle(i));
            factoryLookup[index].update(factory[index]);
        }
        user=factory[sineWave];userLookup=factoryLookup[sineWave];userSeen=0;
        // Phase dispersion is invariant across controls, pitch and rate.
        for(int n=0;n<slots;++n)
        {
            const float nFloat=static_cast<float>(n);
            partialDispersion[n]=std::clamp((nFloat-4)*.16f,0.0f,1.0f)*wrap(.73f*nFloat*nFloat);
        }
        autoFocusCoefficient=static_cast<float>(-std::expm1(-2*creative::pi*180/sr));
        focusCoefficient=autoFocusCoefficient;
        bassCoefficient=static_cast<float>(-std::expm1(-2*creative::pi*135/sr));
        mixStep=static_cast<float>(1/(.02*sr));
        peakRelease=creative::coefficient(80,sr);
        for(int i=0;i<bins;++i)
        {
            const double hz=std::max(20.0,i*sr/size);
            graphIndex[i]=std::clamp(static_cast<int>(partials*std::log(hz/20)/std::log(1000.0)),0,partials-1);
        }
        reset();
    }
    void reset() noexcept
    {
        clearAudio();
        carrierNotes.reset();
        active=running=false; wet=0; requested.store(false,std::memory_order_relaxed);
        clearGraph();
    }
    void setUserWave(const Coefficients& c) noexcept {userMailbox.publish(c);}
    void midiEvent(const unsigned char* message,int bytes) noexcept {carrierNotes.event(message,bytes);}
    void clearMidi() noexcept {carrierNotes.reset();}
    void setControls(bool enabled,const Controls& c,double bpm) noexcept
    {
        active=enabled && c[blend]>0;
        if(!active)return;
        values=c;
        for(std::size_t i=0;i<count;++i)
            values[i]=std::clamp(std::isfinite(c[i])?c[i]:info[i].initial,info[i].low,info[i].high);
        if(userMailbox.read(user,userSeen))userLookup.update(user);
        clock=grain::onsetRate(values[vibRate],values[sync]>=.5f,static_cast<int>(values[division]),bpm);
        level=creative::db(values[gain]); targetMix=creative::unit(values[blend]);
        if(!running)
        {
            clearAudio();running=true;warm=size;wet=0;
            const float semitones=std::round(values[interval]);
            intervalShift=semitones+values[detune]*.01f;
            intervalMix=(semitones!=0 || values[detune]!=0)?creative::unit(values[intervalLevel]):0;
        }
    }
    void disable() noexcept {active=false;}
    // baseL/R already carry the constant delay of the Spectral engine.
    // Do not cascade another delay, even when switching between the modes.
    void process(float inputL,float inputR,float& baseL,float& baseR) noexcept
    {
        if(!running)return;
        const float target=active && warm<=0?targetMix:0;
        wet+=std::clamp(target-wet,-mixStep,mixStep);
        if(warm>0)--warm;
        if(!active && wet<=0){running=false;clearGraph();return;}
        const std::array<float,2> inputNow{{creative::safe(inputL),stereo?creative::safe(inputR):creative::safe(inputL)}};
        std::array<float,2> filtered{},dry{},synth{};
        for(int c=0;c<(stereo?2:1);++c)
        {
            focusLow[c]+=focusCoefficient*(inputNow[c]-focusLow[c]);
            const float high=inputNow[c]-focusLow[c];
            focusLow2[c]+=focusCoefficient*(high-focusLow2[c]);
            filtered[c]=high-focusLow2[c];
            // Active only for a bass-biased focus. Keep the original
            // automatic detector path exactly unchanged at centre.
            if(focusBias<0)
            {
                bassLow[c]+=bassCoefficient*(inputNow[c]-bassLow[c]);
                bassLow2[c]+=bassCoefficient*(bassLow[c]-bassLow2[c]);
                filtered[c]+=(-focusBias)*(bassLow2[c]-filtered[c]);
            }
            auto& ch=channel[c];
            dry[c]=ch.input[pos];
            ch.input[pos]=inputNow[c];
            synth[c]=ch.sum[pos];ch.sum[pos]=0;
        }
        // Coherent partials can have more peak energy than the input even
        // at the same RMS. Softly control only large reconstructed peaks;
        // link the channels and leave the neutral/dry path and GAIN alone.
        const float inputPeak=std::max(std::abs(dry[0]),std::abs(dry[1]));
        peakEnvelope=std::max(inputPeak,peakEnvelope*(1-peakRelease));
        const float ceiling=std::max(.98f,peakEnvelope);
        const float peak=std::max(std::abs(synth[0]),std::abs(synth[1]));
        const float knee=ceiling*.75f;
        const float crest=peak>knee?(knee+(ceiling-knee)*std::tanh((peak-knee)/(ceiling-knee)))/peak:1.0f;
        for(int c=0;c<(stereo?2:1);++c)
        {
            float& base=c==0?baseL:baseR;
            const float out=dry[c]+reconstruction*(synth[c]*crest-dry[c]);
            base=creative::safe(base+wet*(level*out-base));
            if(c==scopeChannel)scope[scopePos]=base;
        }
        if(!stereo)baseR=baseL;
        detector.process(&inputNow[0],stereo?&inputNow[1]:nullptr,1);
        focusDetector.process(&filtered[0],stereo?&filtered[1]:nullptr,1);
        scopePos=(scopePos+1)%size;
        pos=(pos+1)%size;
        if(++counter==hop){counter=0;render();}
    }
    void requestGraph() noexcept {requested.store(true,std::memory_order_relaxed);}
    bool readGraph(Frame& frame) const noexcept
    {
        const auto before=graphRevision.load();if(before&1u)return false;
        Frame copy{};for(std::size_t i=0;i<copy.size();++i)copy[i]=graph[i].load();
        if(graphRevision.load()!=before)return false;
        frame=copy;return true;
    }
private:
    static float validPitch(float hz) noexcept
    {return hz>=tune::Detector::minimumHz && hz<=tune::Detector::maximumHz?hz:0;}
    void clearAudio() noexcept
    {
        detector.reset(); focusDetector.reset();
        channel={};scope={};focusLow={};focusLow2={};bassLow={};bassLow2={};
        phase={};offset={};metalPhase={};measuredSmooth={};
        intervalPhase={};intervalMetalPhase={};intervalGridPhase=intervalModPhase=intervalRootPhase=0;intervalShift=intervalMix=0;
        driftPhase={};layerDriftPhase={};driftClock=0;driftSmoothed=0;
        previousMagnitude={};previousPhase={};frequency={};combined={};
        pos=counter=scopePos=scopeChannel=warm=untracked=0;f0=grid=0;vibPhase=modPhase=gridPhase=subPhase=0;
        reconstruction=peakEnvelope=0;
        focusBias=0;focusCoefficient=autoFocusCoefficient;
        flattenAnchor=-1;flattenPending=-1;flattenFrames=0;flattenPitch=0;previousTotal=0;
    }
    void clearGraph() noexcept
    {
        graphRevision.fetch_add(1);
        for(auto& x:graph)x.store(0,std::memory_order_relaxed);
        graphRevision.fetch_add(1);
    }
    void fft(bool inverse) noexcept
    {
        for(int i=0;i<size;++i)if(reverse[i]>i)std::swap(data[i],data[reverse[i]]);
        for(int len=2;len<=size;len*=2)
            for(int i=0;i<size;i+=len)
                for(int j=0;j<len/2;++j)
                {
                    const auto w=inverse?std::conj(roots[j*size/len]):roots[j*size/len];
                    const auto a=data[i+j],b=data[i+j+len/2]*w;
                    data[i+j]=a+b;data[i+j+len/2]=a-b;
                }
        if(inverse)for(auto& z:data)z*=1.0f/size;
    }
    static float wrap(float p) noexcept {return std::remainder(p,twoPi);}
    float kernelAt(float d) const noexcept
    {
        const float x=std::abs(d)*kernelSteps;
        const int i=static_cast<int>(x);
        if(i>=kernelRadius*kernelSteps)return 0;
        return kernel[i]+(x-static_cast<float>(i))*(kernel[i+1]-kernel[i]);
    }
    void addPartial(float hz,float amplitude,float p) noexcept
    {
        if(hz<0){hz=-hz;p=-p;}
        if(amplitude<1.e-7f || hz<=0 || hz>=static_cast<float>(sr)*.495f)return;
        const float u=hz*size/static_cast<float>(sr);
        const int centre=static_cast<int>(std::floor(u));
        const auto z=std::polar(amplitude*size*.5f,p);
        for(int k=centre-kernelRadius+1;k<=centre+kernelRadius;++k)
        {
            const auto a=z*(kernelAt(u-static_cast<float>(k))*((k&1)?-1.0f:1.0f));
            const int positive=(k+size)%size,negative=(size-positive)%size;
            data[positive]+=a;data[negative]+=std::conj(a);
        }
    }
    // Smooth complementary low/high spectral weighting. A full turn
    // changes relative power by up to 28 dB, before RMS compensation.
    static float focusPower(float hz,float bias) noexcept
    {
        const float ratio=hz/350.0f, squared=ratio*ratio;
        return std::exp2(4.65f*bias*(squared-1)/(squared+1));
    }
    void render() noexcept
    {
        const int channels=stereo?2:1;
        const float rate=static_cast<float>(sr), binHz=rate/size;
        const float quantise=creative::unit(values[robot]),amount=creative::unit(values[morph]);
        const float formantRatio=std::exp2(values[formant]/12);
        const float spectralApproach=creative::coefficient(2+values[smooth],sr/hop);
        // Zero is AUTO: keep the precise previous spectral and level path.
        const bool customAttack=values[attack]>0,customRelease=values[release]>0;
        const float attackApproach=customAttack?creative::coefficient(values[attack],sr/hop):spectralApproach;
        const float releaseApproach=customRelease?creative::coefficient(values[release],sr/hop):spectralApproach;
        const auto selectedCarrier=static_cast<int>(std::round(values[carrierMode]));
        const bool forcedCarrier=selectedCarrier!=trackedCarrier;
        const float requestedDrift=creative::unit(values[drift]);
        driftSmoothed+=creative::coefficient(40,sr/hop)*(requestedDrift-driftSmoothed);
        if(requestedDrift==0 && driftSmoothed<1.e-5f)driftSmoothed=0;
        driftClock+=.01*hop/sr;driftClock-=std::floor(driftClock);
        const float driftReturn=creative::coefficient(100,sr/hop);
        const float smoothBias=values[pitchSmooth]*.01f;
        const float pitchApproach=creative::coefficient((8+28*quantise)*std::exp2(3*smoothBias),sr/hop);
        const float flattenAmount=creative::unit(values[flatten]);
        const float emphasisAmount=creative::unit(values[emphasis]);
        const float frequencyLock=forcedCarrier?1.0f:quantise+flattenAmount*(1-quantise);
        const float phaseLock=forcedCarrier?1.0f:quantise;
        const float metallicAmount=creative::unit(values[metallic]);
        const float spreadAmount=stereo?creative::unit(values[spread]):0;
        const float parity=values[oddEven]*.01f;
        const float detailAmount=values[detail]*.01f;
        const float semitones=std::round(values[interval]);
        const float targetInterval=semitones+values[detune]*.01f;
        const bool layerRequested=semitones!=0 || values[detune]!=0;
        const float targetIntervalMix=layerRequested?creative::unit(values[intervalLevel]):0;
        const float intervalApproach=creative::coefficient(15,sr/hop);
        intervalShift+=intervalApproach*(targetInterval-intervalShift);
        intervalMix+=intervalApproach*(targetIntervalMix-intervalMix);
        if(std::abs(targetInterval-intervalShift)<1.e-4f)intervalShift=targetInterval;
        if(targetIntervalMix==0 && intervalMix<1.e-5f)intervalMix=0;
        const bool intervalActive=intervalMix>0;
        const float intervalRatio=intervalActive?std::exp2(intervalShift/12):1;
        const float wantedFocus=values[focus]*.01f;
        focusBias+=creative::coefficient(25,sr/hop)*(wantedFocus-focusBias);
        if(wantedFocus==0 && std::abs(focusBias)<1.e-5f)focusBias=0;
        focusCoefficient=focusBias>0
            ?static_cast<float>(-std::expm1(-2*creative::pi*180*std::exp2(2*focusBias)/sr))
            :autoFocusCoefficient;
        const float noiseAmount=creative::unit(values[noise]);
        const float wantedReconstruction=std::clamp(std::max({amount,quantise,std::abs(values[shape])*.01f,
            std::abs(values[warp])*.01f,std::abs(values[formant])/3,creative::unit(values[fm])*4,
            values[vibDepth]/25,creative::unit(values[sub]),flattenAmount,emphasisAmount,metallicAmount,
            spreadAmount,std::abs(parity),std::abs(focusBias),intervalActive?1.0f:0.0f,
            forcedCarrier || customAttack || customRelease?1.0f:0.0f,driftSmoothed}),0.0f,1.0f);
        reconstruction+=creative::coefficient(12,sr/hop)*(wantedReconstruction-reconstruction);
        if(wantedReconstruction==0 && reconstruction<1.e-5f)reconstruction=0;
        const int table=std::clamp(static_cast<int>(std::round(values[wave])),0,userWave);
        const auto& lookup=table==userWave?userLookup:factoryLookup[table];
        const auto& wavePower=lookup.power;
        const auto& cumulativeWavePower=lookup.cumulativePower;
        // FFT and energy across BOTH channels. Shared carrier frequencies,
        // independent amplitude and stereo phase offsets.
        combined.fill(0);
        std::array<float,2> channelEnergy{};
        for(int c=0;c<channels;++c)
        {
            auto& ch=channel[c];
            for(int j=0;j<size;++j)data[j]={ch.input[(pos+j)%size]*window[j],0};
            fft(false);
            for(int k=0;k<bins;++k)
            {
                ch.analysis[k]=data[k];
                const float power=std::norm(data[k]);
                ch.binPower[k]=power;
                combined[k]+=power;channelEnergy[c]+=power;
            }
        }
        scopeChannel=stereo && channelEnergy[1]>channelEnergy[0]?1:0;
        constexpr float energyScale=2.0f/(size*size*.375f);
        float total=0,mid=0;
        for(int k=1;k<bins-1;++k)
        {
            total+=combined[k];const float hz=k*binHz;
            if(hz>=260 && hz<=4000)mid+=combined[k];
        }
        // A high-passed second detector can follow vocals above dominant
        // bass/drums; it never gates the spectral engine. With no trustworthy
        // estimate the reconstruction continues on a gentle fallback grid.
        const float broad=validPitch(detector.getFrequency());
        float detected=broad;
        const float focused=validPitch(focusDetector.getFrequency());
        if(focusBias>=0 && focused>=95 && (detected==0 || (detected<125 && focused>detected*1.5f && mid>total*.0025f)))detected=focused;
        if(focusBias>.12f && focused>=95 && mid>total*.0005f
            && (broad==0 || focused>broad*1.15f || focusBias>.65f))
            detected=focused;
        if(focusBias<0)
        {
            // Prefer the filtered bass estimate when it is credible; the
            // full-band reconstruction never discards the other regions.
            if(focused>0 && focused<=250 && (broad==0 || focused<broad || focusBias<-.65f))
                detected=focused;
            else if(focusBias>-.45f && focused>=95
                && (broad==0 || (broad<125 && focused>broad*1.5f && mid>total*.0025f)))
                detected=focused;
        }
        if(detected>0){untracked=0;f0=f0>0?f0+pitchApproach*(detected-f0):detected;}
        else
        {
            if(untracked<static_cast<int>(sr))untracked+=hop;
            if(f0<=0)f0=110;
            else if(untracked>static_cast<int>(sr*.2) && !(customRelease && total<1.e-9f))
                f0+=pitchApproach*(110-f0);
        }
        // The analysis grid must resolve neighbouring carriers at any
        // supported sample rate. Use an integer multiple at very high rates.
        // A fixed/MIDI carrier supplies the destination grid, not a
        // transposition of the source formants. Continue tracking input
        // pitch in the background for a clean return to Tracked mode.
        const int playedNote=selectedCarrier==midiCarrier?carrierNotes.note():-1;
        const float chosenNote=static_cast<float>(std::clamp(playedNote>=0?playedNote:
            static_cast<int>(std::round(values[carrierNote])),minimumCarrierNote,maximumCarrierNote));
        const float root=forcedCarrier?440.0f*std::exp2((chosenNote-69.0f)/12.0f):f0;
        const float spacing=root*std::max(1.0f,std::ceil(1.35f*binHz/root));
        grid=spacing;
        const int firstHarmonic=forcedCarrier?1:0;
        const int last=std::clamp(static_cast<int>(rate*.49f/grid),1,slots-1);
        const float note=440.0f*std::exp2(std::round(12*std::log2(f0/440.0f))/12);
        const float automaticRobotGrid=grid*(1+quantise*.65f*(note/f0-1));
        // Average natural pitch motion before choosing the held note.
        // Keep the original estimate for assigning FFT regions, and apply
        // the chromatic hold to synthesis only. Slow vibrato should not
        // leave the note latched to whichever extremum was tracked first.
        const float trackedMidi=69+12*std::log2(f0/440.0f);
        const bool resetHold=flattenAnchor<0 || flattenAmount==0 || untracked>static_cast<int>(sr*.2);
        if(resetHold)
            flattenPitch=trackedMidi;
        else
            flattenPitch+=creative::coefficient(12+108*flattenAmount,sr/hop)*(trackedMidi-flattenPitch);
        const int candidate=static_cast<int>(std::lround(flattenPitch));
        if(resetHold)
        {flattenAnchor=candidate;flattenPending=candidate;flattenFrames=0;}
        else if(const float difference=std::abs(flattenPitch-static_cast<float>(flattenAnchor));
                difference>.56f+.12f*flattenAmount)
        {
            const float holdSeconds=difference>=2.0f?.012f:.012f+.018f*flattenAmount;
            const int holdFrames=std::max(2,static_cast<int>(std::ceil(holdSeconds*rate/hop)));
            if(candidate!=flattenPending){flattenPending=candidate;flattenFrames=1;}
            else if(++flattenFrames>=holdFrames){flattenAnchor=candidate;flattenFrames=0;}
        }
        else flattenFrames=0;
        const float anchoredRatio=std::exp2((static_cast<float>(flattenAnchor)-trackedMidi)/12);
        const float flattenedRatio=1+flattenAmount*(anchoredRatio-1);
        const float robotGrid=forcedCarrier?grid:automaticRobotGrid+flattenAmount*(grid*anchoredRatio-automaticRobotGrid);
        const float synthesisRoot=forcedCarrier?root:f0*flattenedRatio;
        // Spectral attack preservation is opt-in with EMPHASIS. The
        // underlying spectral time constant is unchanged at zero.
        const float flux=std::clamp((total-previousTotal)/std::max(total,1.e-12f),0.0f,1.0f);
        previousTotal=total;
        const float amplitudeApproach=customAttack?attackApproach:
            spectralApproach+emphasisAmount*std::min(1.0f,flux*2)*(1-spectralApproach);
        vibPhase+=clock*hop/sr;vibPhase-=std::floor(vibPhase);
        const float vib=std::exp2(values[vibDepth]*static_cast<float>(std::sin(2*creative::pi*vibPhase))/1200)-1;
        const float fmHz=synthesisRoot*values[fmRatio],fmIndex=1.6f*creative::unit(values[fm]);
        modPhase+=fmHz*hop/sr;modPhase-=std::floor(modPhase);
        gridPhase+=robotGrid*(1+vib)*hop/sr;gridPhase-=std::floor(gridPhase);
        subPhase+=synthesisRoot*.5*(1+vib)*hop/sr;subPhase-=std::floor(subPhase);
        if(intervalActive)
        {
            intervalGridPhase+=robotGrid*(1+vib)*intervalRatio*hop/sr;
            intervalGridPhase-=std::floor(intervalGridPhase);
            intervalModPhase+=fmHz*intervalRatio*hop/sr;
            intervalModPhase-=std::floor(intervalModPhase);
            intervalRootPhase+=synthesisRoot*intervalRatio*(1+vib)*hop/sr;
            intervalRootPhase-=std::floor(intervalRootPhase);
        }
        else
        {
            intervalGridPhase=gridPhase;intervalModPhase=modPhase;
            intervalRootPhase=subPhase*2;intervalRootPhase-=std::floor(intervalRootPhase);
        }
        // Parabolic spectral peak locations and instantaneous frequencies.
        // Bins in a peak's Hann lobe use the same estimate, so a low note
        // does not get counted as several unrelated harmonics.
        std::array<float,bins> magnitudes{};
        for(int k=0;k<bins;++k)magnitudes[k]=std::sqrt(combined[k]);
        for(int k=1;k<bins-1;++k)
        {
            const float lo=magnitudes[k-1],m=magnitudes[k],hi=magnitudes[k+1];
            const float curvature=lo-2*m+hi;
            const float d=curvature<-1.e-8f?std::clamp(.5f*(lo-hi)/curvature,-.5f,.5f):0;
            const int dominant=stereo && channel[1].binPower[k]>channel[0].binPower[k]?1:0;
            const float p=std::arg(channel[dominant].analysis[k]);
            const float delta=wrap(p-previousPhase[k]-twoPi*static_cast<float>(k*hop)/size);
            const float inst=(static_cast<float>(k)+delta*size/(twoPi*hop))*binHz;
            frequency[k]=previousMagnitude[k]>combined[k]*.08f && combined[k]>1.e-9f
                ?std::clamp(inst,(k-.75f)*binHz,(k+.75f)*binHz):(k+d)*binHz;
            previousPhase[k]=p;previousMagnitude[k]=combined[k];
        }
        for(int c=0;c<channels;++c)
        {
            auto& ch=channel[c];ch.power.fill(0);ch.weightedHz.fill(0);ch.breath.fill(0);
        }
        std::array<Complex,slots> stereoCross{};
        for(int k=1;k<bins-1;++k)
        {
            if(combined[k]<1.e-12f)continue;
            int peak=k;
            for(int j=std::max(1,k-2);j<=std::min(bins-2,k+2);++j)
                if(combined[j]>combined[peak])peak=j;
            const float hz=std::max(binHz*.5f,frequency[peak]);
            const int n=std::clamp(static_cast<int>(std::lround(hz/grid)),firstHarmonic,last);
            // The slot below half the tracking grid is kept independent;
            // choosing a vocal focus must not transpose the entire bass line.
            const float local=(combined[std::max(0,peak-3)]+combined[std::min(bins-1,peak+3)])*.5f;
            const float tonal=std::clamp(1-4*local/std::max(combined[peak],1.e-12f),0.0f,1.0f);
            const float high=std::clamp((k*binHz-1200)/2200,0.0f,1.0f);
            const float breathFraction=.7f*high*(1-tonal);
            // At positive DETAIL, retain a nearby independently resolved
            // local maximum even if a stronger peak is only two bins away.
            // Crossfade power assignment, not pitch, to avoid an artificial
            // glide between two independent partials. Fixed FFT latency.
            int fineSlot=n;float fineHz=hz,fineMix=0;
            if(detailAmount>0)
            {
                int nearest=-1;
                for(int j=std::max(1,k-2);j<=std::min(bins-2,k+2);++j)
                    if(combined[j]>=combined[j-1] && combined[j]>combined[j+1]
                        && combined[j]>=combined[k]*.15f
                        && (nearest<0 || std::abs(j-k)<std::abs(nearest-k)
                            || (std::abs(j-k)==std::abs(nearest-k) && combined[j]>combined[nearest])))
                        nearest=j;
                if(nearest>=0 && nearest!=peak)
                {
                    fineHz=std::max(binHz*.5f,frequency[nearest]);
                    fineSlot=std::clamp(static_cast<int>(std::lround(fineHz/grid)),firstHarmonic,last);
                    fineMix=detailAmount;
                }
            }
            // Diffuse articulation has the same gain in both channels.
            // Positive focus never attenuates the >1.2 kHz residual.
            float breathGain=std::sqrt(breathFraction)*noiseAmount;
            if(focusBias<0 && breathGain>0)
                breathGain*=std::sqrt(std::min(1.0f,focusPower(k*binHz,focusBias)));
            for(int c=0;c<channels;++c)
            {
                auto& ch=channel[c];
                const float power=ch.binPower[k]*energyScale*(1-breathFraction);
                if(fineMix>0)
                {
                    const float finePower=power*fineMix,basePower=power-finePower;
                    ch.power[n]+=basePower;ch.weightedHz[n]+=basePower*hz;
                    ch.power[fineSlot]+=finePower;ch.weightedHz[fineSlot]+=finePower*fineHz;
                }
                else{ch.power[n]+=power;ch.weightedHz[n]+=power*hz;}
                ch.breath[k]=breathGain;
            }
            if(stereo)
            {
                const auto cross=channel[1].analysis[k]*std::conj(channel[0].analysis[k]);
                if(fineMix>0){stereoCross[n]+=cross*(1-fineMix);stereoCross[fineSlot]+=cross*fineMix;}
                else stereoCross[n]+=cross;
            }
        }
        // Morph each occupied region into the selected waveform's spectrum.
        // New overtones derive from local spectral energy, NOT the RMS of
        // the complete input assigned to one fundamental. Every occupied
        // frequency region retains its own carrier and articulation.
        // Cache shared per-slot weights on demand, rather than recomputing
        // the same powers for left and right or unused sparse regions.
        std::array<float,slots> tiltCache{},focusCache{};
        const float expand=amount*.65f;
        const float shapeExponent=values[shape]*.006f;
        for(int c=0;c<channels;++c)
        {
            auto& ch=channel[c];ch.shaped.fill(0);
            // Forward-map the envelope power: fractional destinations
            // share energy, including downward formant shifts where a
            // sparse source spectrum would otherwise be skipped.
            std::array<float,slots> shiftedPower{};
            for(int n=0;n<=last;++n)
            {
                const float dest=forcedCarrier?std::max(1.0f,static_cast<float>(n)*formantRatio):static_cast<float>(n)*formantRatio;
                if(dest>last)continue;
                const int j=static_cast<int>(dest);
                const float frac=dest-static_cast<float>(j);
                shiftedPower[j]+=ch.power[n]*(1-frac);
                if(j<last)shiftedPower[j+1]+=ch.power[n]*frac;
            }
            if(detailAmount<0)
            {
                // Energy-conserving blur of the harmonic envelope, not
                // temporal smoothing. Keep the independently tracked bass
                // slot untouched and fold edge power into valid regions.
                std::array<float,slots> softened{};
                softened[0]=shiftedPower[0];
                const float mix=-detailAmount;
                for(int n=1;n<=last;++n)
                {
                    const float p=shiftedPower[n];
                    softened[n]+=p*(1-.55f*mix);
                    softened[std::max(1,n-1)]+=p*.20f*mix;
                    softened[std::min(last,n+1)]+=p*.20f*mix;
                    softened[std::max(1,n-2)]+=p*.075f*mix;
                    softened[std::min(last,n+2)]+=p*.075f*mix;
                }
                shiftedPower=softened;
            }
            for(int n=0;n<=last;++n)
            {
                const float p=shiftedPower[n];
                if(p<=1.e-14f)continue;
                if(tiltCache[n]==0)
                {
                    const float hz=std::max(binHz,n*grid);
                    tiltCache[n]=shapeExponent==0?1.0f:std::pow(std::max(.125f,hz/1000),shapeExponent);
                }
                const float tilt=tiltCache[n];
                const float weight=p*tilt*tilt;
                ch.shaped[n]+=weight*(1-expand);
                if(expand==0)continue;
                const int harmonicRoot=std::max(1,n);
                const int orders=std::min(waveOrders,last/harmonicRoot);
                const float normal=cumulativeWavePower[orders];
                if(n==0 || normal<1.e-10f)ch.shaped[n]+=weight*expand;
                else for(int i=0;i<orders;++i)
                    ch.shaped[harmonicRoot*(i+1)]+=weight*expand*wavePower[i]/normal;
            }
            // Apply emphasis AFTER waveform expansion: otherwise all
            // overtones from a single isolated source receive one gain,
            // which disappears during level compensation. A band-relative
            // peak and a global floor sharpen weak/strong harmonic contrast.
            std::array<float,6> bandPeak{};
            float strongest=0;
            const auto band=[&](int n)
            {
                const float hz=n*grid;
                return hz<250?0:hz<500?1:hz<1000?2:hz<2000?3:hz<4000?4:5;
            };
            if(emphasisAmount>0)
                for(int n=0;n<=last;++n)
                {
                    const float p=ch.shaped[n];
                    bandPeak[band(n)]=std::max(bandPeak[band(n)],p);
                    strongest=std::max(strongest,p);
                }
            for(int n=0;n<slots;++n)
            {
                float p=n<=last?ch.shaped[n]:0;
                if(emphasisAmount>0 && p>1.e-14f)
                {
                    const float neighbour=(ch.shaped[std::max(0,n-2)]+ch.shaped[std::max(0,n-1)]
                        +ch.shaped[std::min(last,n+1)]+ch.shaped[std::min(last,n+2)])*.25f;
                    const float contrast=std::clamp(std::sqrt((p+1.e-12f)/(neighbour+1.e-12f)),.12f,3.0f);
                    const float reference=std::max(bandPeak[band(n)],strongest*.20f);
                    const float relative=std::clamp(p/std::max(reference,1.e-14f),0.0f,1.0f);
                    const float prominence=.015f+.985f*std::pow(relative,1.15f);
                    p*=1+emphasisAmount*(contrast*prominence-1);
                }
                if(focusBias!=0 && p>0)
                {
                    if(focusCache[n]==0)focusCache[n]=focusPower(n>0?n*grid:binHz,focusBias);
                    p*=focusCache[n];
                }
                // Harmonic balance operates on the complete expanded
                // spectrum, including overtones generated by the waveform.
                // The independent low-frequency slot is not a harmonic.
                if(parity!=0 && n>0)
                {
                    const float bias=(n&1)?-parity:parity;
                    p*=1+(bias<0?.96f:.60f)*bias;
                }
                ch.smoothed[n]+=(p>ch.smoothed[n]?amplitudeApproach:releaseApproach)*(p-ch.smoothed[n]);
                if(ch.smoothed[n]<1.e-14f)ch.smoothed[n]=0;
            }
        }
        // Preserve independent detected peaks when ROBOT is low; at high
        // settings lock their frequencies and phases to a coherent grid.
        std::array<float,slots> carrierHz{},carrierPhase{},metalHz{},metalMix{},layerPhase{};
        for(int n=0;n<=last;++n)
        {
            const float power=channel[0].power[n]+(stereo?channel[1].power[n]:0);
            const float rawMeasured=power>1.e-14f?(channel[0].weightedHz[n]+(stereo?channel[1].weightedHz[n]:0))/power:n*grid;
            if(measuredSmooth[n]<=0 || power<=1.e-14f)measuredSmooth[n]=rawMeasured;
            else measuredSmooth[n]+=pitchApproach*(rawMeasured-measuredSmooth[n]);
            const float measured=(rawMeasured+std::max(0.0f,smoothBias)*(measuredSmooth[n]-rawMeasured))*(n>0?flattenedRatio:1);
            const float ideal=n==0?std::clamp(measured,binHz*.5f,grid*.5f):n*robotGrid;
            const float wanted=(n>0 && (forcedCarrier || power<=1.e-14f)?ideal:measured+frequencyLock*(ideal-measured))*(1+vib);
            const float stableHz=std::clamp(wanted,binHz*.25f,rate*.495f);
            carrierHz[n]=stableHz;
            if(n>0 && driftSmoothed>0)
            {
                // Each partial has a different slow, bounded modulation.
                // Keep phase-locking coherent with the same drift integrals
                // in the main and transposed grids, even at ROBOT=100%.
                const float lfo=static_cast<float>(std::sin(2*creative::pi*(driftClock*(23+(n*37)%91)+.173*n)));
                const float ratio=std::exp2(driftSmoothed*60.0f*lfo/1200);
                carrierHz[n]=std::clamp(stableHz*ratio,binHz*.25f,rate*.495f);
                const float advance=twoPi*(carrierHz[n]-stableHz)*hop/rate;
                driftPhase[n]=wrap(driftPhase[n]+advance);
                layerDriftPhase[n]=intervalActive?wrap(layerDriftPhase[n]+advance*intervalRatio):driftPhase[n];
            }
            else
            {
                if(driftPhase[n]!=0)
                {
                    driftPhase[n]*=1-driftReturn;
                    if(std::abs(driftPhase[n])<1.e-5f)driftPhase[n]=0;
                }
                if(layerDriftPhase[n]!=0)
                {
                    layerDriftPhase[n]*=1-driftReturn;
                    if(std::abs(layerDriftPhase[n])<1.e-5f)layerDriftPhase[n]=0;
                }
            }
            phase[n]=wrap(phase[n]+twoPi*carrierHz[n]*hop/rate);
            const float nFloat=static_cast<float>(n);
            if(metallicAmount>0 && n>0)
            {
                // A second coherent oscillator with a stretched spectrum:
                // its fundamental is offset towards a non-integer ratio,
                // and progressively more upper partials become inharmonic.
                const float stretch=.22f*nFloat*nFloat/(16+nFloat*nFloat);
                const float shifted=carrierHz[n]+metallicAmount*(.41421356f*synthesisRoot+stretch*carrierHz[n]);
                metalHz[n]=std::min(shifted,rate*.495f);
                const float guard=std::clamp((rate*.49f-shifted)/(rate*.04f),0.0f,1.0f);
                metalMix[n]=metallicAmount*.85f*guard;
                metalPhase[n]=wrap(metalPhase[n]+twoPi*metalHz[n]*hop/rate);
            }
            else metalPhase[n]=phase[n];
            const float warpPhase=values[warp]*.0008f*nFloat*nFloat;
            const float shapePhase=amount*lookup.argument[static_cast<std::size_t>(std::max(0,n-1)%partials)];
            // Fixed phase dispersion of the upper carriers reduces the
            // otherwise extreme crest factor of hundreds of coincident
            // partials while retaining their exact harmonic ratios.
            const float dispersion=partialDispersion[n];
            const float locked=wrap(twoPi*static_cast<float>(gridPhase)*nFloat+warpPhase+shapePhase+dispersion+driftPhase[n]);
            carrierPhase[n]=wrap(phase[n]+(n==0?0:phaseLock)*wrap(locked-phase[n])+(1-phaseLock)*(warpPhase+shapePhase));
            if(intervalActive)
            {
                // Independent phase accumulators, with harmonic phase
                // locking inherited from the main voice. Transpose both
                // the ordinary and stretched metallic oscillator banks.
                intervalPhase[n]=wrap(intervalPhase[n]+twoPi*carrierHz[n]*intervalRatio*hop/rate);
                if(metalMix[n]>0)
                    intervalMetalPhase[n]=wrap(intervalMetalPhase[n]+twoPi*metalHz[n]*intervalRatio*hop/rate);
                else intervalMetalPhase[n]=intervalPhase[n];
                const float layerLocked=wrap(twoPi*static_cast<float>(intervalGridPhase)*nFloat+warpPhase+shapePhase+dispersion+layerDriftPhase[n]);
                layerPhase[n]=wrap(intervalPhase[n]+(n==0?0:phaseLock)*wrap(layerLocked-intervalPhase[n])+(1-phaseLock)*(warpPhase+shapePhase));
            }
            else{intervalPhase[n]=phase[n];intervalMetalPhase[n]=metalPhase[n];}
            if(stereo && std::abs(stereoCross[n])>1.e-10f)
                offset[n]=wrap(offset[n]+.4f*wrap(std::arg(stereoCross[n])-offset[n]));
        }
        const float beta2=fmIndex*fmIndex;
        const float j0=1-beta2*.25f+beta2*beta2/64;
        const float j1=fmIndex*(.5f-beta2/16+beta2*beta2/384);
        const float j2=beta2*(.125f-beta2/96);
        const float modulationPhase=twoPi*static_cast<float>(modPhase);
        const float layerModulationPhase=twoPi*static_cast<float>(intervalModPhase);
        const float layerFMHz=fmHz*intervalRatio;
        const bool publish=requested.exchange(false,std::memory_order_relaxed);
        std::array<float,partials> graphPower{};
        for(int c=0;c<channels;++c)
        {
            auto& ch=channel[c];data.fill({});
            float originalPower=0,synthPower=0;
            for(int n=0;n<=last;++n){originalPower+=ch.power[n];synthPower+=ch.smoothed[n];}
            // Bound overall change from formant/tilt without pumping weak
            // frequency regions to the RMS of the entire mixed signal.
            // The old compensation followed input energy immediately,
            // which would cancel a user-defined amplitude envelope. Follow
            // the separately smoothed source power only for explicit times.
            if(customAttack || customRelease)
            {
                const float approach=originalPower>ch.envelopePower
                    ?(customAttack?attackApproach:1.0f):(customRelease?releaseApproach:1.0f);
                ch.envelopePower+=approach*(originalPower-ch.envelopePower);
                if(ch.envelopePower<1.e-14f)ch.envelopePower=0;
            }
            else ch.envelopePower=originalPower;
            const float norm=std::clamp(std::sqrt(ch.envelopePower/std::max(synthPower,1.e-14f)),0.0f,2.5f);
            // At coarse FFT resolution, the grid may contain every second
            // (or higher) harmonic. Reserve a small amount of the existing
            // power for the actual chosen root so low MIDI/fixed notes
            // retain their pitch rather than sounding an octave higher.
            const bool coarseCarrier=forcedCarrier && grid>root*1.001f;
            const float anchorPower=coarseCarrier?.08f:0;
            const float carrierScale=coarseCarrier?std::sqrt(1-anchorPower):1;
            if(coarseCarrier)
            {
                const float hz=root*(1+vib),secondaryHz=hz*intervalRatio;
                const float mix=intervalActive?intervalMix*std::clamp((rate*.49f-secondaryHz)/(rate*.04f),0.0f,1.0f):0;
                const float amp=std::sqrt(2*synthPower*anchorPower)*norm;
                addPartial(hz,amp*std::sqrt(1-mix),static_cast<float>(subPhase*4*creative::pi));
                if(mix>0)
                    addPartial(secondaryHz,amp*std::sqrt(mix),static_cast<float>(intervalRootPhase*2*creative::pi));
            }
            for(int n=firstHarmonic;n<=last;++n)
            {
                const float amp=std::sqrt(2*ch.smoothed[n])*norm*carrierScale;
                if(amp<1.e-6f)continue;
                const float hz=carrierHz[n],p=carrierPhase[n]+(c==1?offset[n]:0);
                const auto modulated=[&](float h,float a,float ph,float modulationHz,float modulationAngle)
                {
                    addPartial(h,a*j0,ph);
                    if(fmIndex>.001f)
                    {
                        addPartial(h+modulationHz,a*j1,ph+modulationAngle);
                        addPartial(h-modulationHz,a*j1,ph-modulationAngle+static_cast<float>(creative::pi));
                        addPartial(h+2*modulationHz,a*j2,ph+2*modulationAngle);
                        addPartial(h-2*modulationHz,a*j2,ph-2*modulationAngle);
                    }
                };
                // Complementary partial panning creates stereo separation
                // without delays or polarity inversions. The fundamental
                // and independent bass region stay in their original image.
                const float pan=spreadAmount>0 && n>1
                    ? spreadAmount*.85f*((n&1)?1.0f:-1.0f)*(c==0?1.0f:-1.0f):0;
                const float mainPan=pan!=0?std::sqrt(1+pan):1;
                const float layerPan=pan!=0?std::sqrt(1-pan):1;
                const auto layered=[&](float h,float a,float ph,float secondaryPhase)
                {
                    if(!intervalActive)
                    {
                        modulated(h,a*mainPan,ph,fmHz,modulationPhase);
                        return;
                    }
                    // Taper the transposed layer before Nyquist and keep
                    // the corresponding primary power instead of losing it.
                    const float shifted=h*intervalRatio;
                    const float guard=std::clamp((rate*.49f-shifted)/(rate*.04f),0.0f,1.0f);
                    const float mix=intervalMix*guard;
                    modulated(h,a*std::sqrt(1-mix)*mainPan,ph,fmHz,modulationPhase);
                    if(mix>0)
                        modulated(shifted,a*std::sqrt(mix)*layerPan,secondaryPhase,layerFMHz,layerModulationPhase);
                };
                layered(hz,amp*std::sqrt(1-metalMix[n]),p,layerPhase[n]+(c==1?offset[n]:0));
                if(metalMix[n]>0)
                    layered(metalHz[n],amp*std::sqrt(metalMix[n]),metalPhase[n]+(c==1?offset[n]:0),
                        intervalMetalPhase[n]+(c==1?offset[n]:0));
            }
            addPartial(synthesisRoot*.5f,std::sqrt(2*ch.envelopePower)*creative::unit(values[sub])*.6f,
                static_cast<float>(subPhase*2*creative::pi));
            // Only diffuse upper-band energy is allowed back as articulation.
            // No unvoiced full-band waveform bypass at any NOISE setting.
            if(noiseAmount>0 || publish)
            for(int k=1;k<bins-1;++k)
            {
                if(ch.breath[k]!=0)
                {
                    const auto residual=ch.analysis[k]*ch.breath[k];
                    data[k]+=residual;data[size-k]+=std::conj(residual);
                }
                if(publish)
                {
                    const float amp=std::abs(data[k])*4.0f/size;
                    graphPower[graphIndex[k]]=std::max(graphPower[graphIndex[k]],amp);
                }
            }
            fft(true);
            for(int j=0;j<size;++j)ch.sum[(pos+j)%size]+=data[j].real()*window[j]*(2.0f/3);
        }
        if(publish)
        {
            graphRevision.fetch_add(1);
            const int period=std::clamp(static_cast<int>(rate/std::max(f0,1.0f)),graphSize,size-1);
            for(int i=0;i<graphSize;++i)
                graph[static_cast<std::size_t>(i)].store(scope[(scopePos-period+i*period/graphSize+size)%size],std::memory_order_relaxed);
            for(int i=0;i<partials;++i)graph[static_cast<std::size_t>(graphSize+i)].store(graphPower[i],std::memory_order_relaxed);
            graphRevision.fetch_add(1);
        }
    }
    tune::Detector detector,focusDetector;
    CarrierNotes carrierNotes;
    UserMailbox userMailbox;
    std::array<Coefficients,userWave> factory{};
    Coefficients user{};
    std::array<WaveLookup,userWave> factoryLookup{};
    WaveLookup userLookup{};
    unsigned userSeen=0;
    std::array<Channel,2> channel{};
    std::array<float,size> window{},scope{};
    std::array<int,size> reverse{};
    std::array<Complex,size/2> roots{};
    std::array<Complex,size> data{};
    std::array<float,kernelRadius*kernelSteps+1> kernel{};
    std::array<float,bins> combined{},previousPhase{},previousMagnitude{},frequency{};
    std::array<float,slots> phase{},offset{},metalPhase{},measuredSmooth{},intervalPhase{},intervalMetalPhase{};
    std::array<float,slots> driftPhase{},layerDriftPhase{},partialDispersion{};
    std::array<int,bins> graphIndex{};
    std::array<float,2> focusLow{},focusLow2{},bassLow{},bassLow2{};
    std::array<std::atomic<float>,graphSize+partials> graph{};
    std::atomic<unsigned> graphRevision{0};
    std::atomic<bool> requested{false};
    Controls values=defaults();
    double sr=44100,clock=5,vibPhase=0,modPhase=0,gridPhase=0,subPhase=0,intervalGridPhase=0,intervalModPhase=0,intervalRootPhase=0;
    float f0=0,grid=0,wet=0,level=1,targetMix=1,reconstruction=0,focusCoefficient=0,mixStep=0,peakEnvelope=0,peakRelease=0;
    float autoFocusCoefficient=0,bassCoefficient=0,focusBias=0,previousTotal=0,intervalShift=0,intervalMix=0;
    int flattenAnchor=-1,flattenPending=-1,flattenFrames=0;
    float flattenPitch=0,driftSmoothed=0;
    double driftClock=0;
    int pos=0,counter=0,scopePos=0,scopeChannel=0,warm=0,untracked=0;
    bool active=false,running=false,stereo=true;
};
}
