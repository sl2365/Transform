#pragma once
#include "TransformGrain.h"
#include <complex>
#include <utility>

namespace transform::creative
{
using Parameter = grain::Parameter;
inline constexpr double pi = 3.14159265358979323846;
inline float safe(float x) noexcept { return std::isfinite(x) ? std::clamp(x, -64.0f, 64.0f) : 0.0f; }
inline float unit(float x) noexcept { return std::clamp(x * 0.01f, 0.0f, 1.0f); }
inline float db(float x) noexcept { return std::pow(10.0f, x * .05f); }
inline float coefficient(float ms, double sr) noexcept
{ return static_cast<float>(-std::expm1(-1000.0 / (std::max(0.1f, ms) * sr))); }
inline float random(std::uint32_t& x) noexcept
{
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return static_cast<float>(x >> 8) * (1.0f / 16777216.0f);
}
inline constexpr std::array<Parameter, 16> spectralInfo {{
    {"spectralLowFreq","LO FREQ","Lowest frequency admitted to resynthesis.","Hz",20,20000,1,20,.4f,"LOW FREQUENCY"},
    {"spectralHighFreq","HI FREQ","Highest frequency admitted to resynthesis.","Hz",20,20000,1,20000,.4f,"HIGH FREQUENCY"},
    {"spectralLowLevel","LO LVL","Minimum individual frequency component level.","dB",-100,0,.1f,-100,1,"LOW LEVEL"},
    {"spectralHighLevel","HI LVL","Maximum individual frequency component level.","dB",-100,0,.1f,0,1,"HIGH LEVEL"},
    {"spectralAttack","ATT","Opening time of the individual spectral component masks.","ms",10,10000,1,10,.35f,"PARTIAL ATTACK"},
    {"spectralRelease","REL","Closing time of the individual spectral component masks.","ms",10,10000,1,100,.35f,"PARTIAL RELEASE"},
    {"spectralDissolve","DISSOLVE","Probability of randomly removing selected frequency components.","%",0,100,.1f,35,1},
    {"spectralRate","RATE","Speed of the random spectral mask changes when sync is off.","Hz",.1f,40,.01f,4,.35f},
    {"spectralDepth","DEPTH","Amount of random variation around DISSOLVE.","%",0,100,.1f,0,1},
    {"spectralStereo","STEREO","Vary spectral masks independently in each channel.","%",0,100,.1f,0,1},
    {"spectralPhase","PHASE","Randomise spectral component phases.","%",0,100,.1f,0,1},
    {"spectralLowPass","LO PASS","Low-pass filter the resynthesised audio.","Hz",20,20000,1,20000,.4f,"LOW PASS"},
    {"spectralMix","MIX","Balance original and spectrally resynthesised audio.","%",0,100,.1f,100,1},
    {"spectralGain","GAIN","Output gain for the reconstructed audio.","dB",-24,24,.1f,0,1},
    {"spectralSync","SYNC","Switch random mask rate between free and tempo-synced divisions.","",0,1,1,0,1,"RATE SYNC"},
    {"spectralDivision","RATE","Select straight or triplet random-mask clock divisions.","",1,12,1,5,1}
}};
inline constexpr std::array<const char*,12> vowels {{ "OO","OH","AW","AH","AA","AE","EH","EE","IH","ER","UH","OU" }};
inline constexpr std::array<const char*,6> waves {{ "Random","S&H","Saw","Sine","Square","Triangle" }};
inline constexpr std::array<Parameter, 14> talkInfo {{
    {"talkVowel","VOWEL","Morph continuously between vowel resonances.","",0,11,.01f,3,1},
    {"talkFormant","FORMANT","Shift all vocal resonances in semitones.","st",-12,12,.1f,0,1},
    {"talkResonance","RES","Strength of the vowel resonances.","%",0,100,.1f,75,1,"RESONANCE"},
    {"talkWidth","WIDTH","Bandwidth of the formant filters.","%",25,200,.1f,100,1},
    {"talkEnvDepth","ENV DPTH","Bipolar envelope-driven vowel movement.","%",-100,100,.1f,0,1,"ENVELOPE DEPTH"},
    {"talkThreshold","THR","Input level at which envelope-driven articulation opens.","dB",-60,0,.1f,-30,1,"THRESHOLD"},
    {"talkAttack","ATT","Rise time of the articulation envelope.","ms",1,10000,1,50,.35f,"ATTACK"},
    {"talkRelease","REL","Fall time of the articulation envelope.","ms",1,10000,1,200,.35f,"RELEASE"},
    {"talkWave","WAVE","Vowel modulation LFO waveform.","",0,5,1,3,1,"LFO WAVEFORM"},
    {"talkRate","RATE","Vowel modulation speed with sync off.","Hz",.01f,10,.01f,1,.35f},
    {"talkLfoDepth","LFO DPTH","Bipolar amount of LFO vowel movement.","%",-100,100,.1f,0,1,"LFO DEPTH"},
    {"talkMix","MIX","Balance original audio and the vowel-filtered signal.","%",0,100,.1f,100,1},
    {"talkSync","SYNC","Switch the LFO rate between free and host-tempo divisions.","",0,1,1,0,1,"RATE SYNC"},
    {"talkDivision","RATE","Select straight or triplet LFO clock divisions.","",1,12,1,5,1}
}};
using SpectralControls = std::array<float,spectralInfo.size()>;
using TalkControls = std::array<float,talkInfo.size()>;
constexpr int spectralMode=3, talkMode=4;
constexpr int fftSize=2048, hop=fftSize/4, bins=fftSize/2+1, graphBins=48;
using Spectrum = std::array<float,graphBins>;

// A constant-delay stage ensures dry/processed and external-carrier paths
// remain aligned when changing modes without renegotiating latency mid-block.
class StereoDelay
{
public:
    void reset() noexcept { buffer={}; pos=0; }
    void process(float& l,float& r) noexcept
    {
        std::swap(l,buffer[0][static_cast<std::size_t>(pos)]);
        std::swap(r,buffer[1][static_cast<std::size_t>(pos)]);
        pos=(pos+1)%fftSize;
    }
private:
    std::array<std::array<float,fftSize>,2> buffer{};
    int pos=0;
};

class Spectral
{
    using Complex=std::complex<float>;
    struct Channel
    {
        std::array<float,fftSize> input{}, sum{};
        std::array<float,bins> mask{}, thresholds{}, phases{};
        float low=0;
    };
public:
    void prepare(double rate,int channels) noexcept
    {
        sr=std::max(8000.0,rate); stereo=channels>1;
        for (int i=0;i<fftSize;++i)
        {
            window[i]=std::sqrt(0.5f-0.5f*std::cos(static_cast<float>(2*pi*i/fftSize)));
            int x=i, j=0;
            for(int bit=fftSize;bit>1;bit>>=1){ j=(j<<1)|(x&1); x>>=1; }
            reverse[i]=j;
        }
        for(int i=0;i<fftSize/2;++i) roots[i]=std::polar(1.0f,static_cast<float>(-2*pi*i/fftSize));
        for(int k=0;k<bins;++k)
        {
            const double hz=std::max(20.0, k*sr/fftSize);
            graphIndex[k]=std::clamp(static_cast<int>(graphBins*std::log(hz/20.0)/std::log(1000.0)),0,graphBins-1);
        }
        reset();
    }
    void reset() noexcept
    {
        channel={}; pos=frameCounter=warm=0; active=running=false; wet=0.0f; phase=0.0; randomState=0x792d3f1bu;
        for(auto& x:inGraph) x.store(0,std::memory_order_relaxed);
        for(auto& x:outGraph) x.store(0,std::memory_order_relaxed);
    }
    void setControls(bool enabled,const SpectralControls& v,double bpm) noexcept
    {
        active=enabled; if(!enabled) return;
        values=v; clock=grain::onsetRate(v[7],v[14]>=.5f,static_cast<int>(v[15]),bpm);
        att=coefficient(v[4],sr/hop); rel=coefficient(v[5],sr/hop);
        minimumHz=std::min(v[0],v[1]); maximumHz=std::max(v[0],v[1]);
        minimumLevel=db(std::min(v[2],v[3])); maximumLevel=db(std::max(v[2],v[3]));
        lowPass=static_cast<float>(-std::expm1(-2*pi*std::min<double>(v[11],sr*.49)/sr));
        gain=db(v[13]); targetMix=unit(v[12]);
        if(!running)
        {
            running=true; warm=fftSize; phase=1; wet=0;
            for(auto& ch:channel){ ch.mask.fill(0); ch.sum.fill(0); ch.low=0; }
        }
    }
    void disable() noexcept { active=false; }
    void process(float& l,float& r) noexcept
    {
        const float target=active && warm<=0?targetMix:0;
        wet+=std::clamp(target-wet, -static_cast<float>(1/(sr*.02)),static_cast<float>(1/(sr*.02)));
        if(warm>0) --warm;
        for(int c=0;c<2;++c)
        {
            auto& ch=channel[c]; float& sample=c==0?l:r;
            const float dry=ch.input[pos];
            ch.input[pos]=safe(sample);
            const float output=ch.sum[pos]; ch.sum[pos]=0;
            if(running && values[11]<19999.0f) ch.low+=lowPass*(output-ch.low); else ch.low=output;
            sample=safe(dry+wet*(gain*ch.low-dry));
        }
        pos=(pos+1)%fftSize;
        if(++frameCounter==hop)
        {
            frameCounter=0;
            if(running)
            {
                if(!active && wet<=0){running=false; for(auto& ch:channel) ch.sum.fill(0); clearGraph();}
                else render();
            }
        }
        if(!stereo) r=l;
    }
    void requestSpectrum() noexcept { requested.store(true,std::memory_order_relaxed); }
    void readSpectrum(Spectrum& input,Spectrum& output) const noexcept
    {
        for(int i=0;i<graphBins;++i){input[i]=inGraph[i].load(std::memory_order_relaxed);output[i]=outGraph[i].load(std::memory_order_relaxed);}
    }
private:
    void clearGraph() noexcept
    {
        for(int i=0;i<graphBins;++i){inGraph[i].store(0,std::memory_order_relaxed);outGraph[i].store(0,std::memory_order_relaxed);}
    }
    void fft(bool inverse) noexcept
    {
        for(int i=0;i<fftSize;++i) if(reverse[i]>i) std::swap(data[i],data[reverse[i]]);
        for(int length=2;length<=fftSize;length*=2)
            for(int i=0;i<fftSize;i+=length)
                for(int j=0;j<length/2;++j)
                {
                    auto w=roots[j*fftSize/length]; if(inverse) w=std::conj(w);
                    const auto a=data[i+j], b=w*data[i+j+length/2];
                    data[i+j]=a+b; data[i+j+length/2]=a-b;
                }
        if(inverse) for(auto& z:data) z*=1.0f/fftSize;
    }
    void render() noexcept
    {
        phase+=clock*hop/sr;
        if(phase>=1.0)
        {
            phase-=std::floor(phase);
            modulation=2*random(randomState)-1;
            for(int k=0;k<bins;++k)
            {
                channel[0].thresholds[k]=random(randomState); channel[0].phases[k]=2*random(randomState)-1;
                channel[1].thresholds[k]=random(randomState); channel[1].phases[k]=2*random(randomState)-1;
            }
        }
        const float dissolve=std::clamp(unit(values[6])+.5f*unit(values[8])*modulation,0.0f,1.0f);
        const float stereoAmount=unit(values[9]), phaseAmount=unit(values[10]);
        const bool publish=requested.exchange(false,std::memory_order_relaxed);
        Spectrum in{},out{};
        for(int c=0;c<(stereo?2:1);++c)
        {
            auto& ch=channel[c];
            for(int j=0;j<fftSize;++j) data[j]={ch.input[(pos+j)%fftSize]*window[j],0};
            fft(false);
            for(int k=0;k<bins;++k)
            {
                const float hz=static_cast<float>(k*sr/fftSize);
                const float amp=std::abs(data[k])*(static_cast<float>(pi)/fftSize);
                const float threshold=channel[0].thresholds[k]*(1-stereoAmount)+ch.thresholds[k]*stereoAmount;
                const bool freq=hz>=minimumHz && hz<=maximumHz;
                const bool level=amp>=minimumLevel && amp<=maximumLevel;
                const float wanted=freq && level && threshold>=dissolve?1.0f:0.0f;
                ch.mask[k]+=(wanted>ch.mask[k]?att:rel)*(wanted-ch.mask[k]);
                data[k]*=ch.mask[k];
                if(phaseAmount>0 && k>0 && k<bins-1)
                {
                    const float p=channel[0].phases[k]*(1-stereoAmount)+ch.phases[k]*stereoAmount;
                    data[k]*=std::polar(1.0f,static_cast<float>(pi)*phaseAmount*p);
                }
                if(k>0 && k<bins-1) data[fftSize-k]=std::conj(data[k]);
                if(publish){const int b=graphIndex[k];in[b]=std::max(in[b],amp);out[b]=std::max(out[b],amp*ch.mask[k]);}
            }
            fft(true);
            for(int j=0;j<fftSize;++j) ch.sum[(pos+j)%fftSize]+=data[j].real()*window[j]*.5f;
        }
        if(publish) for(int i=0;i<graphBins;++i){inGraph[i].store(in[i],std::memory_order_relaxed);outGraph[i].store(out[i],std::memory_order_relaxed);}
    }
    std::array<Channel,2> channel{};
    std::array<Complex,fftSize> data{};
    std::array<Complex,fftSize/2> roots{};
    std::array<float,fftSize> window{};
    std::array<int,fftSize> reverse{};
    std::array<int,bins> graphIndex{};
    std::array<std::atomic<float>,graphBins> inGraph{},outGraph{};
    std::atomic<bool> requested{false};
    SpectralControls values{};
    double sr=44100,clock=1,phase=0;
    int pos=0,frameCounter=0,warm=0;
    bool active=false,running=false,stereo=true;
    float wet=0,targetMix=1,gain=1,att=1,rel=1,minimumHz=20,maximumHz=20000,minimumLevel=0,maximumLevel=1,lowPass=1,modulation=0;
    std::uint32_t randomState=0x792d3f1bu;
};

// Original four-formant TPT state-variable filter bank; continuously morph
// centre frequencies and bandwidths rather than crossfading fixed vowel samples.
class TalkBox
{
    struct Filter
    {
        float s1=0,s2=0,g=0,k=1;
        float run(float x) noexcept
        {
            const float a=1/(1+g*(g+k)), v1=a*(s1+g*(x-s2)), v2=s2+g*v1;
            s1=2*v1-s1; s2=2*v2-s2;
            if(std::abs(s1)<1e-20f) s1=0;
            if(std::abs(s2)<1e-20f) s2=0;
            return k*v1;
        }
    };
    // Broad vowel landmarks, in Hz; interpolated in log frequency.
    static constexpr std::array<std::array<float,4>,12> formants {{
        {{300,870,2250,3400}},{{450,850,2450,3400}},{{550,1000,2550,3500}},
        {{750,1150,2650,3500}},{{850,1500,2700,3500}},{{650,1750,2700,3500}},
        {{530,1870,2600,3500}},{{270,2250,3000,3600}},{{410,2000,2550,3500}},
        {{490,1350,1700,3300}},{{420,1100,2450,3400}},{{340,700,2300,3300}}
    }};
public:
    void prepare(double rate,int channels) noexcept { sr=std::max(8000.0,rate); stereo=channels>1; reset(); }
    void reset() noexcept { filters={}; wet=env=0; phase=0; tick=0; active=false; awake=false; state=0x834cd12bu; randOld=randNew=0; position=3; }
    void disable() noexcept { active=false; }
    void setControls(bool enabled,const TalkControls& v,double bpm) noexcept
    {
        active=enabled; if(!enabled) return;
        values=v; clock=grain::onsetRate(v[9],v[12]>=.5f,static_cast<int>(v[13]),bpm);
        att=coefficient(v[6],sr); rel=coefficient(v[7],sr);
        threshold=db(v[5]); targetMix=unit(v[11]); shift=std::exp2(v[1]/12);
        if(!awake){awake=true; filters={};env=0;wet=0;position=v[0];tick=0;phase=0;randOld=randNew=2*random(state)-1;}
    }
    void process(float& l,float& r) noexcept
    {
        if(!awake) return;
        const float target=active?targetMix:0;
        wet+=std::clamp(target-wet,-static_cast<float>(1/(sr*.02)),static_cast<float>(1/(sr*.02)));
        if(!active && wet<=0){awake=false; return;}
        const float peak=std::max(std::abs(l),std::abs(r));
        const float goal=std::clamp((peak-threshold)/std::max(.001f,threshold),0.0f,1.0f);
        env+=(goal>env?att:rel)*(goal-env);
        phase+=clock/sr;
        if(phase>=1){phase-=std::floor(phase);randOld=randNew;randNew=2*random(state)-1;}
        if(tick--<=0)
        {
            tick=15;
            const float p=static_cast<float>(phase);
            float wave=0;
            switch(static_cast<int>(values[8]))
            {
                case 0: wave=randOld+(randNew-randOld)*p; break;
                case 1: wave=randNew; break;
                case 2: wave=2*p-1; break;
                case 4: wave=p<.5f?1.0f:-1.0f; break;
                case 5: wave=1-4*std::abs(p-.5f); break;
                default: wave=std::sin(static_cast<float>(2*pi)*p); break;
            }
            const float desired=std::clamp(values[0]+5.5f*(values[4]*.01f*env+values[10]*.01f*wave),0.0f,11.0f);
            position+=coefficient(8,sr/16)*(desired-position);
            const int a=std::clamp(static_cast<int>(position),0,10);
            const float f=position-a;
            for(int i=0;i<4;++i)
            {
                const float hz=std::clamp(shift*formants[a][i]*std::pow(formants[a+1][i]/formants[a][i],f),80.0f,static_cast<float>(sr*.44));
                const float bandwidth=(i==0?95.0f:i==1?125.0f:i==2?170.0f:240.0f)*(values[3]*.01f);
                const float g=std::tan(static_cast<float>(pi)*hz/static_cast<float>(sr));
                const float k=std::clamp(bandwidth/hz,.025f,2.0f);
                for(auto& bank:filters){bank[i].g=g; bank[i].k=k;}
            }
        }
        for(int c=0;c<(stereo?2:1);++c)
        {
            float& x=c==0?l:r;
            const float v=safe(x);
            float sum=0;
            for(int i=0;i<4;++i) sum+=filters[c][i].run(v)*(i==0?1.0f:i==1?.9f:i==2?.6f:.35f);
            const float strength=unit(values[2]);
            const float processed=v*(1-strength)*.65f+sum*strength*1.2f;
            x=safe(v+wet*(processed-v));
        }
        if(!stereo) r=l;
    }
private:
    std::array<std::array<Filter,4>,2> filters{};
    TalkControls values{};
    double sr=44100,clock=1,phase=0;
    float wet=0,env=0,att=1,rel=1,threshold=.03f,targetMix=1,shift=1,position=3,randOld=0,randNew=0;
    int tick=0; bool active=false,awake=false,stereo=true; std::uint32_t state=0x834cd12bu;
};
}
