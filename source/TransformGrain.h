#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>
#include <limits>

namespace transform::grain
{
struct Parameter { const char* id; const char* name; const char* help; const char* unit; float low, high, step, initial, skew; const char* fullName = nullptr; };
inline constexpr std::array<const char*, 12> divisionNames {{
    "1/1", "1/1 T", "1/2", "1/2 T", "1/4", "1/4 T",
    "1/8", "1/8 T", "1/16", "1/16 T", "1/32", "1/32 T" }};
inline constexpr int divisionCount = static_cast<int>(divisionNames.size());
inline constexpr int defaultDivision = 5; // straight quarter note
inline constexpr const char* helpName(const Parameter& p) noexcept { return p.fullName != nullptr ? p.fullName : p.name; }
inline constexpr std::size_t mainCount=22;
enum BufferIndex : std::size_t { bufferOn=mainCount, hold, length, start, speed, direction, loop, overdub,
    slices, scramble, repeat, skip, ratchet, probability, swing, trigger, threshold, captureGrid, refresh, holdMode, lengthGrid, lengthSync, count };
inline constexpr std::array<const char*,3> directionNames{{"Forward","Reverse","Ping-Pong"}};
inline constexpr std::array<const char*,3> triggerNames{{"Manual","MIDI","Transient"}};
inline constexpr std::array<const char*,2> holdNames{{"Latch","Momentary"}};
inline constexpr std::array<const char*,16> clockNames{{"Off","1/32 T","1/32","1/16 T","1/16","1/8 T","1/8","1/4 T","1/4","1/2 T","1/2","1/1 T","1 bar","2 bars","4 bars","8 bars"}};
inline constexpr std::array<double,16> clockBeats{{0,1./12,.125,1./6,.25,1./3,.5,2./3,1,4./3,2,8./3,1,2,4,8}};
inline constexpr int clockLast=static_cast<int>(clockNames.size())-1;
inline constexpr int firstBarChoice=12;
inline constexpr int defaultLengthDivision=8; // straight quarter note
inline constexpr std::array<std::size_t,15> bufferKnobs{{length,start,speed,overdub,slices,scramble,repeat,skip,ratchet,probability,swing,threshold,
    lengthGrid,captureGrid,refresh}};
inline constexpr std::array<Parameter, count> info {{
    {"grainSize", "SIZE", "Duration of each grain.", "ms", 5, 500, 1, 50, 0.5f},
    {"grainDensity", "DENSITY", "Number of grains generated per second with S off.", "gr/s", 1, 100, 0.1f, 40, 1},
    {"grainPitch", "PITCH", "Transpose each grain in semitones.", "st", -24, 24, 0.1f, 0, 1},
    {"grainPosition", "POS", "Read older audio from the rolling buffer.", "ms", 0, 2000, 1, 0, 0.5f, "POSITION"},
    {"grainSpray", "SPRAY", "Randomly displace each grain further into recorded audio.", "ms", 0, 1000, 1, 0, 0.5f},
    {"grainSizeVar", "SIZE VAR", "Randomise grain duration around SIZE.", "%", 0, 100, 0.1f, 0, 1, "SIZE VARIATION"},
    {"grainPitchVar", "PITCH VAR", "Randomise transposition above or below PITCH.", "st", 0, 24, 0.1f, 0, 1, "PITCH VARIATION"},
    {"grainGainVar", "GAIN VAR", "Randomly attenuate individual grains.", "dB", 0, 24, 0.1f, 0, 1, "GAIN VARIATION"},
    {"grainShape", "SHAPE", "Morph from tapered grain envelopes to hard-edged pulses.", "%", 0, 100, 0.1f, 50, 1},
    {"grainReverse", "REVERSE", "Probability that each grain plays backwards.", "%", 0, 100, 0.1f, 0, 1},
    {"grainSpread", "SPREAD", "Randomly distribute grains across the stereo field.", "%", 0, 100, 0.1f, 0, 1},
    {"grainTiming", "TIMING", "Vary the regular spacing of grain onsets.", "%", 0, 100, 0.1f, 0, 1},
    {"grainFeedback", "FDBK", "Return bounded granular audio to the recording buffer.", "%", 0, 80, 0.1f, 0, 1, "FEEDBACK"},
    {"grainLowCut", "LO CUT", "Remove low frequencies from the reconstructed signal.", "Hz", 20, 2000, 1, 20, 0.4f, "LOW CUT"},
    {"grainHighCut", "HI CUT", "Reduce high frequencies in the reconstructed signal.", "Hz", 1000, 20000, 1, 20000, 0.5f, "HIGH CUT"},
    {"grainGain", "GAIN", "Adjust the reconstructed signal level.", "dB", -12, 12, 0.1f, 0, 1},
    {"grainMix", "MIX", "Balance this module's original and reconstructed audio.", "%", -100, 100, 0.1f, 0, 1},
    {"grainSync", "SYNC", "Switch DENSITY between free rate and host-tempo divisions.", "", 0, 1, 1, 0, 1, "DENSITY SYNC"},
    {"grainSnap", "SNAP", "Quantise each grain's transposition, including pitch variation, to the selected interval.", "", 0, 7, 1, 0, 1, "PITCH SNAP"},
    {"grainPan", "PAN", "Bias the stereo placement of grains; SPREAD adds random variation.", "%", -100, 100, 0.1f, 0, 1},
    {"grainDivision", "DENSITY", "Set grain onset interval in straight or triplet host-tempo note divisions. TIMING still varies spacing.", "", 1, static_cast<float>(divisionCount), 1, static_cast<float>(defaultDivision), 1, "DENSITY"},
    {"grainGlide", "GLIDE", "Bend each new grain up or down by this many semitones over its lifetime.", "st", -24, 24, 0.1f, 0, 1},
    {"grainBufferOn","BUF","Enable the independent BUFFER effect.","",0,1,1,0,1,"BUFFER ENABLE"},
    {"grainHold","HOLD","Protect the captured audio from OVERDUB. With OVERDUB at 0%, HOLD has no audible effect. CAPTURE can still select a new region.","",0,1,1,0,1,"BUFFER HOLD"},
    {"grainBufferLength","LENGTH","Length of the captured region in milliseconds when LENGTH SYNC is off.","ms",50,8000,1,1000,.5f,"BUFFER LENGTH"},
    {"grainBufferStart","START","Select where to capture in the live history: 0% is the newest region, 100% the oldest available region. Changes recapture it.","%",0,100,.1f,0,1,"BUFFER START"},
    {"grainBufferSpeed","SPEED","Move the playback position independently of pitch: 100% normal speed, 50% half speed, 0% repeats the same position, negative reverses. OVERDUB separately controls recording.","%",-200,200,.1f,100,1,"BUFFER SPEED"},
    {"grainBufferDirection","DIR","Forward follows signed Speed; Reverse inverts it; Ping-Pong reflects at the buffer edges.","",0,2,1,0,1,"BUFFER DIRECTION"},
    {"grainBufferLoop","LOOP","Keep playing the captured region. Off stops new grains when the scan reaches an edge; CAPTURE restarts playback. At SPEED 0% the scan never reaches an edge.","",0,1,1,1,1,"BUFFER LOOP"},
    {"grainOverdub","OVERDUB","Replace the captured recording with incoming audio: 0% preserves it, 100% replaces it completely over one buffer pass. HOLD prevents replacement.","%",0,100,.1f,0,1},
    {"grainSlices","SLICES","Divide the region for SCRAMBLE, REPEAT and SKIP. With those three at 0%, changing SLICES does not rearrange audio.","",1,32,1,8,1},
    {"grainScramble","SCRAMBLE","Chance of jumping to a random slice as the scan crosses a slice boundary; requires at least two SLICES and moving SPEED.","%",0,100,.1f,0,1},
    {"grainRepeat","REPEAT","Chance of staying on the current slice rather than moving to the next; requires at least two SLICES and moving SPEED. SCRAMBLE takes priority.","%",0,100,.1f,0,1,"SLICE REPEAT"},
    {"grainSkip","SKIP","Chance of jumping past the next slice; requires at least two SLICES and moving SPEED. SCRAMBLE and REPEAT take priority.","%",0,100,.1f,0,1,"SLICE SKIP"},
    {"grainRatchet","RATCHET","Retrigger additional grain positions within each regular onset interval. Creates rhythmic clusters.","",1,8,1,1,1},
    {"grainProbability","PROB","Chance of each grain sounding, including ratchets. 0% silences the granular signal; dry MIX may remain audible.","%",0,100,.1f,100,1,"GRAIN PROBABILITY"},
    {"grainSwing","SWING","Alternate longer and shorter intervals between grain position changes. Low DENSITY makes swing most apparent.","%",0,100,.1f,0,1},
    {"grainTrigger","TRIGGER","Choose automatic capture from MIDI note-on or input transients, or Manual for no automatic trigger. CAPTURE works in every mode.","",0,2,1,0,1,"CAPTURE TRIGGER"},
    {"grainThreshold","THRESH","Input level threshold for transient capture.","dB",-60,0,.1f,-24,1,"CAPTURE THRESHOLD"},
    {"grainCaptureGrid","GRID","Delay manual, MIDI and transient captures until the next host-tempo boundary. Off captures immediately.","",0,static_cast<float>(clockLast),1,0,1,"CAPTURE GRID"},
    {"grainRefresh","REFRESH","Repeat CAPTURE automatically on this host-tempo interval, even with HOLD on. Off disables automatic refresh.","",0,static_cast<float>(clockLast),1,0,1,"AUTO REFRESH"},
    {"grainHoldMode","HOLD MODE","Latch toggles HOLD on each click; Momentary protects the capture only while HOLD is pressed. Neither changes CAPTURE behaviour.","",0,1,1,0,1,"HOLD MODE"},
    {"grainLengthGrid","LENGTH","Set the capture length in host-tempo divisions, limited to 8 seconds.","",1,static_cast<float>(clockLast),1,static_cast<float>(defaultLengthDivision),1,"BUFFER LENGTH DIVISION"},
    {"grainLengthSync","S","Switch LENGTH between milliseconds and host-tempo divisions, retaining both settings.","",0,1,1,0,1,"LENGTH SYNC"}
}};
using Controls = std::array<float, info.size()>;
inline constexpr std::array<const char*, 8> snapNames {{ "Off", "1 st", "2 st", "3 st", "4 st", "5 st", "7 st", "12 st" }};
inline constexpr std::array<int, 8> snapIntervals {{ 0, 1, 2, 3, 4, 5, 7, 12 }};
inline double onsetRate(float density, bool sync, int division, double bpm) noexcept
{
    if (!sync) return density;
    const int index = std::clamp(division, 1, divisionCount) - 1;
    const double straight = std::clamp(bpm, 10.0, 1000.0) / 60.0 * std::exp2(index / 2 - 2);
    return (index % 2) != 0 ? straight * 1.5 : straight;
}
inline float snappedPitch(float pitch, int snap) noexcept
{
    const int interval = snapIntervals[static_cast<std::size_t>(std::clamp(snap, 0, 7))];
    if (interval == 0) return pitch;
    const float limit = static_cast<float>(48 / interval);
    return std::clamp(std::round(pitch / interval), -limit, limit) * interval;
}
struct ActivityGrain { float delayMs = 0, lengthMs = 0, pitch = 0, shape = 0, amplitude = 0, reverse = 0; };
struct Activity { std::array<ActivityGrain, 128> grains {}; int count = 0, activeCount = 0; std::uint32_t revision = 0; };
// Only the audio thread writes; GUI reads atomic fields and rejects a changed
// revision. A request is consumed at a block boundary, never in the grain loop.
class ActivityMailbox
{
public:
    void request() noexcept { requested.store(true, std::memory_order_relaxed); }
    bool consumeRequest() noexcept { return requested.exchange(false, std::memory_order_relaxed); }
    void begin() noexcept { revision.fetch_add(1); }
    void put(int i, const ActivityGrain& g) noexcept
    {
        auto& a = data[static_cast<std::size_t>(i)];
        a[0].store(g.delayMs); a[1].store(g.lengthMs); a[2].store(g.pitch);
        a[3].store(g.shape); a[4].store(g.amplitude); a[5].store(g.reverse);
    }
    void end(int n, int active) noexcept { count.store(n); activeCount.store(active); revision.fetch_add(1); }
    bool read(Activity& result) const noexcept
    {
        const auto first = revision.load();
        if ((first & 1u) != 0u || first == result.revision) return false;
        Activity next; next.count = count.load(); next.activeCount = activeCount.load(); next.revision = first;
        for (int i = 0; i < next.count; ++i)
        {
            const auto& a = data[static_cast<std::size_t>(i)];
            next.grains[static_cast<std::size_t>(i)] = {a[0].load(), a[1].load(), a[2].load(), a[3].load(), a[4].load(), a[5].load()};
        }
        if (revision.load() != first) return false;
        result = next; return true;
    }
private:
    static_assert(std::atomic<float>::is_always_lock_free && std::atomic<std::uint32_t>::is_always_lock_free && std::atomic<int>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);
    std::atomic<bool> requested {false};
    std::atomic<std::uint32_t> revision {0};
    std::atomic<int> count {0}, activeCount {0};
    std::array<std::array<std::atomic<float>, 6>, 128> data {};
};
// Two waveform traces and transport positions, published only on GUI request.
// [0..95] live history; [96..191] captured; remaining metadata below.
inline constexpr int bufferGraphBins=96, bufferGraphFields=2*bufferGraphBins+13;
enum GraphField : int { selectionLeft=2*bufferGraphBins, selectionRight, scanPosition, recordPosition,
    lengthMs, captureProgress, bufferStatus, bufferHeld, historyMs,
    bufferCaptureQueued, bufferCaptureWaiting, bufferScanStopped, bufferCaptureGeneration };
using BufferFrame=std::array<float,bufferGraphFields>;
class BufferMailbox
{
public:
    BufferMailbox() noexcept { for(auto& field:data)field.store(0.f,std::memory_order_relaxed); }
    void request() noexcept { requested.store(true,std::memory_order_relaxed); }
    bool consume() noexcept { return requested.exchange(false,std::memory_order_relaxed); }
    void publish(const BufferFrame& frame) noexcept
    {
        revision.fetch_add(1);
        for(std::size_t i=0;i<frame.size();++i) data[i].store(frame[i],std::memory_order_relaxed);
        revision.fetch_add(1);
    }
    bool read(BufferFrame& frame) const noexcept
    {
        const auto before=revision.load();
        if(before==0||(before&1u)!=0)return false;
        BufferFrame next{};
        for(std::size_t i=0;i<next.size();++i)next[i]=data[i].load(std::memory_order_relaxed);
        if(revision.load()!=before)return false;
        frame=next;return true;
    }
private:
    std::atomic<bool> requested{false};
    std::atomic<std::uint32_t> revision{0};
    std::array<std::atomic<float>,bufferGraphFields> data{};
};
class Engine
{
    static constexpr int phases = 128, taps = 24, bands = 16, shapes = 33, envelopeSize = 512;
    static constexpr int levels = 5, halfbandTaps = 63, halfbandDelay = (halfbandTaps - 1) / 2;
    static constexpr float pi = 3.14159265358979323846f;
    struct Grain { double pos = 0, rate = 1; int age = 0, length = 0, band = 0, level = 0; float shape = 0, left = 1, right = 1; double rateMultiplier = 1; int capturedBank=-1, retire=0; bool wraps=true;
        // Dedicated BUFFER loop voice. Zero attackLength identifies the
        // unchanged legacy GRAIN voice; pos is a fixed anchor for a loop.
        int segmentPhase=0, attackLength=0, retireTotal=0;
        float retireGain=1.f;
    };
public:
    enum class Usage { legacy, live, buffer };
    explicit Engine(Usage use=Usage::legacy) noexcept : usage(use) {}
    void prepare(double sampleRate, int channels)
    {
        sr = std::max(1.0, sampleRate); stereo = channels > 1;
        // Max source span is 500 ms * 16 (48 st), plus position/spray.
        capacity = (static_cast<int>(std::ceil(sr * 12.0)) + 1024 + 15) & ~15;
        for (int l = 0; l < levels; ++l)
            for (int ch = 0; ch < 2; ++ch)
                buffer[l][ch].assign(ch == 0 || stereo ? static_cast<std::size_t>(capacity >> l) : 0u, 0.0f);
        captureCapacity=(static_cast<int>(std::ceil(sr*8.0))+15)&~15;
        captureCapacity=std::max(16,captureCapacity);
        for(auto& bank: captured)
            for(int l=0;l<levels;++l)
                for(int ch=0;ch<2;++ch)
                    bank.audio[l][ch].assign(usage!=Usage::live&&(ch==0||stereo)?static_cast<std::size_t>(captureCapacity>>l):0u,0.0f);
        retireLength=std::max(2,static_cast<int>(sr*(usage==Usage::buffer?.035:.008)));
        transientRelease=static_cast<float>(std::exp(-1.0/(.03*sr)));
        // Cascaded half-band decimation supplies bandlimited source history for
        // high transposition ratios. Only the nonzero symmetric FIR taps are used.
        float hsum = 0.5f;
        for (int i = 0; i < halfbandDelay; i += 2)
        {
            const float x = static_cast<float>(i - halfbandDelay);
            const float window = 0.42f - 0.5f * std::cos(2.0f * pi * i / (halfbandTaps - 1))
                + 0.08f * std::cos(4.0f * pi * i / (halfbandTaps - 1));
            const float h = std::sin(0.5f * pi * x) / (pi * x) * window;
            halfband[i / 2] = h; hsum += 2.0f * h;
        }
        halfbandCentre = 0.5f / hsum;
        for (auto& h : halfband) h /= hsum;
        for (int b = 0; b < bands; ++b)
            for (int p = 0; p < phases; ++p)
            {
                const float cutoff = 0.94f / (1.0f + static_cast<float>(b) / (bands - 1));
                float sum = 0;
                auto* row = kernel.data() + (b * phases + p) * taps;
                for (int k = 0; k < taps; ++k)
                {
                    const float x = static_cast<float>(k - (taps / 2 - 1)) - static_cast<float>(p) / phases;
                    const float z = pi * cutoff * x;
                    const float window = 0.5f + 0.5f * std::cos(pi * x / (taps / 2));
                    row[k] = cutoff * (std::abs(z) < 1.0e-6f ? 1.0f : std::sin(z) / z) * window;
                    sum += row[k];
                }
                for (int k = 0; k < taps; ++k) row[k] /= sum;
            }
        for (int s = 0; s < shapes; ++s)
            for (int i = 0; i <= envelopeSize; ++i)
            {
                const float x = static_cast<float>(i) / envelopeSize;
                const float power = std::pow(10.0f, 1.0f - 2.0f * s / (shapes - 1));
                // Keep at least a short edge taper even at the hardest setting.
                const float edge = std::min({1.0f, x * 64.0f, (1.0f - x) * 64.0f});
                envelopes[s * (envelopeSize + 1) + i] = edge <= 0.0f ? 0.0f : std::pow(std::max(0.0f, std::sin(pi * x)), power) * edge;
            }
        if(usage==Usage::buffer)
            for(int i=0;i<=envelopeSize;++i)
                bufferFade[i]=0.5f-0.5f*std::cos(pi*static_cast<float>(i)/envelopeSize);
        smooth = static_cast<float>(1.0 - std::exp(-1.0 / (0.012 * sr)));
        reset();
    }
    void reset() noexcept
    {
        write = valid = silent = 0; phase = 1.0; interval = 1.0; active = false; running = false;
        grainCount = 0; recentCount = activityLease = 0; low = {}; high = {}; feedbackSample = {}; enable = 0; rng = 0x731bc329u; hasSignal = false;
        for (std::size_t i = 0; i < info.size(); ++i) target[i] = info[i].initial;
        resetTransport();
        bufferWet=0;
        current = target; lowCoeff = coefficient(target[13]); highCoeff = coefficient(target[14]); gain = 1;
        lowTarget = lowCoeff; highTarget = highCoeff; gainTarget = 1;
    }
    void disable() noexcept { if (running) { clearHistory(); resetTransport(); } captureRequest.store(false,std::memory_order_relaxed); active = false; running = false; enable = 0; bufferWet=0; silent = 0; }
    void setControls(bool on, const Controls& values, double bpm = 120.0,
                     double hostBeat=std::numeric_limits<double>::quiet_NaN(),double beatsPerBar=4.0) noexcept
    {
        active = on;
        if (!on) return;
        const float oldLow = target[13], oldHigh = target[14], oldGain = target[15];
        const bool wasBuffered=target[bufferOn]>=.5f;
        const bool wasLengthSynced=target[lengthSync]>=.5f;
        const float oldLength=target[length], oldStart=target[start], oldLengthGrid=target[lengthGrid],
            oldRefresh=target[refresh], oldCaptureGrid=target[captureGrid], oldThreshold=target[threshold];
        for (std::size_t i = 0; i < info.size(); ++i)
            target[i] = std::clamp(std::isfinite(values[i]) ? values[i] : info[i].initial, info[i].low, info[i].high);
        if(usage==Usage::live)target[bufferOn]=0.f;
        else if(usage==Usage::buffer)target[bufferOn]=1.f;
        syncRate = onsetRate(target[1], target[17] >= 0.5f, static_cast<int>(std::round(target[20])), bpm);
        if(target[bufferOn]>=.5f)
        {
            tempo=std::clamp(std::isfinite(bpm)?bpm:120.0,10.0,1000.0);
            const double nextBar=std::clamp(std::isfinite(beatsPerBar)?beatsPerBar:4.0,.25,64.0);
            const bool meterChanged=nextBar!=barBeats;barBeats=nextBar;
            beatIncrement=tempo/(60.0*sr);
            const bool jump=std::isfinite(hostBeat)&&std::abs(hostBeat-beat)>.05;
            if(std::isfinite(hostBeat))beat=hostBeat;
            if(!wasBuffered||!running)
            { capturePending=true; partialCapture=false; positionDebounce=0; nextRefreshBeat=nextBoundary(beat,clockInterval(refresh),true); }
            else if(wasLengthSynced!=(target[lengthSync]>=.5f)||oldStart!=target[start]
                ||(target[lengthSync]<.5f&&oldLength!=target[length])
                ||(target[lengthSync]>=.5f&&(oldLengthGrid!=target[lengthGrid]||std::abs(tempo-lengthTempo)>.1||meterChanged)))
            {
                if(!capturePending){partialCapture=false;positionDebounce=static_cast<int>(.075*sr);}
                capturePending=true;
            }
            lengthTempo=tempo;
            if(jump||meterChanged||oldRefresh!=target[refresh])nextRefreshBeat=nextBoundary(beat,clockInterval(refresh),true);
            if((jump||meterChanged||oldCaptureGrid!=target[captureGrid])&&quantisedPending)
                quantisedBeat=nextBoundary(beat,clockInterval(captureGrid),false);
            refreshBeats=clockInterval(refresh);
            if(!wasBuffered||oldThreshold!=target[threshold])
                thresholdAmplitude=std::pow(10.0f,target[threshold]*.05f);
        }
        else if(wasBuffered)
        {
            for(int i=0;i<grainCount;++i)if(grains[static_cast<std::size_t>(i)].capturedBank>=0)
                grains[static_cast<std::size_t>(i)].retire=retireLength;
            activeCapture=copyBank=-1;capturePending=quantisedPending=false;scanStopped=false;
            captureRequest.store(false,std::memory_order_relaxed);
        }
        if (target[13] != oldLow) lowTarget = coefficient(target[13]);
        if (target[14] != oldHigh) highTarget = coefficient(target[14]);
        if (target[15] != oldGain) gainTarget = std::pow(10.0f, target[15] / 20.0f);
        if (!running)
        {
            current = target; lowCoeff = lowTarget; highCoeff = highTarget; gain = gainTarget;
            running = true; phase = 1.0; interval = 1.0;
        }
    }
    void process(float& left, float& right) noexcept
    {
        if (activityLease > 0 && --activityLease == 0) recentCount = 0;
        if (!running || capacity == 0) return;
        enable += smooth * ((active ? 1.0f : 0.0f) - enable);
        if (!active && enable < 0.0001f) { disable(); return; }
        for (int i : {1, 12, 13, 14, 16}) current[i] += smooth * (target[i] - current[i]);
        if(usage==Usage::buffer)
        {
            // Keep the existing SIZE slew; update loop durations at bounded
            // intervals rather than discontinuously moving the read heads.
            current[0]+=std::min(smooth*(target[0]-current[0]),static_cast<float>(1000.0/sr));
        }
        lowCoeff += smooth * (lowTarget - lowCoeff); highCoeff += smooth * (highTarget - highCoeff);
        gain += smooth * (gainTarget - gain);
        if (std::max(std::abs(left), std::abs(right)) > 1.0e-6f) { silent = 0; hasSignal = true; }
        else if (silent < static_cast<int>(sr * 15.0)) ++silent;
        if(usage==Usage::buffer)
        {
            bufferWet+=smooth*((activeCapture>=0?1.f:0.f)-bufferWet);
            // Exact settled endpoints: the capture-ready ramp affects only
            // the wet signal, never increases the amount of direct audio.
            if(active&&enable>0.99995f)enable=1.f;
            if(bufferWet>0.99995f)bufferWet=1.f;
            if(activeCapture<0&&bufferWet<.00005f)bufferWet=0.f;
            if(std::abs(current[16]-target[16])<.005f)current[16]=target[16];
        }
        const float mix = enable * (0.5f + 0.005f * current[16]);
        const bool buffered=target[bufferOn]>=.5f;
        // Arm the empty history without auto-capturing silence before the
        // first input arrives. The musical clock and pending trigger still run.
        if(buffered&&!hasSignal&&activeCapture<0)
        {
            const float dry[2]={left,right};
            serviceTransport(dry,stereo?2:1);
            left*=1.f-mix;right*=1.f-mix;return;
        }
        if (!buffered && (!hasSignal || silent >= static_cast<int>(sr * 15.0)))
        {
            if (hasSignal) clearHistory();
            left *= 1.0f - mix; right *= 1.0f - mix; return;
        }
        const float tailFade = buffered ? 1.0f : std::clamp(static_cast<float>((15.0 * sr - silent) / (0.1 * sr)), 0.0f, 1.0f);
        const float dry[2] = {left, right};
        const int channels = stereo ? 2 : 1;
        for (int ch = 0; ch < channels; ++ch)
            buffer[0][ch][write] = dry[ch] + tailFade * current[12] * 0.01f * std::clamp(feedbackSample[ch], -2.0f, 2.0f);
        valid = std::min(valid + 1, capacity);
        // Each level is sampled on the same original-time grid. Capacity is a
        // multiple of 16, so wraparound preserves the phase of every level.
        for (int l = 1; l < levels && (write & ((1 << l) - 1)) == 0; ++l)
            decimate(l, channels);
        if (++write == capacity) write = 0;
        if(buffered)
        {
            serviceTransport(dry,channels);
            if(activeCapture>=0)
            {
                if(usage==Usage::buffer)scheduleBufferSegments();
                else scheduleBufferGrains();
            }
            else if(usage!=Usage::buffer&&phase>=interval)
            {
                phase-=interval;interval=1.0+0.85*target[11]*.01*randomSigned();
                if(hasSignal)spawn();
            }
        }
        else if (phase >= interval)
        {
            phase -= interval;
            interval = 1.0 + 0.85 * target[11] * 0.01 * randomSigned();
            if (silent < static_cast<int>(sr * 14.9)) spawn();
        }
        phase += (target[17] < 0.5f ? current[1] : syncRate) / sr;
        float wet[2] {}, weight = 0;
        for (int i = 0; i < grainCount;)
        {
            auto& g = grains[static_cast<std::size_t>(i)];
            const bool segment=g.attackLength>0;
            float e = segment?fadeWindow(static_cast<float>(g.age)/g.attackLength):envelope(g);
            if(g.retire>0)
            {
                const float remaining=static_cast<float>(g.retire)/static_cast<float>(g.retireTotal>0?g.retireTotal:retireLength);
                if(segment)e=g.retireGain*fadeWindow(remaining);
                else e*=usage==Usage::buffer?fadeWindow(remaining):remaining;
            }
            const bool fromCapture=g.capturedBank>=0;
            wet[0] += e * g.left * (segment?readSegment(0,g):fromCapture?readCaptured(0,g):read(0,g));
            if (stereo) wet[1] += e * g.right * (segment?readSegment(1,g):fromCapture?readCaptured(1,g):read(1,g));
            weight += e;
            if(segment)
            {
                if(g.age<g.attackLength)++g.age;
                if(++g.segmentPhase>=g.length)g.segmentPhase=0;
                if(g.retire>0&&--g.retire==0)g=grains[static_cast<std::size_t>(--grainCount)];
                else ++i;
                continue;
            }
            g.pos += g.rate;
            if (g.rateMultiplier != 1.0) g.rate *= g.rateMultiplier;
            const int cap = (fromCapture?captured[static_cast<std::size_t>(g.capturedBank)].length:capacity) >> g.level;
            bool ended=false;
            if(fromCapture&&!g.wraps)ended=g.pos>=cap||g.pos<0;
            else if(fromCapture)g.pos=wrapPosition(g.pos,cap);
            else if (g.pos >= cap) g.pos -= cap;
            else if (g.pos < 0) g.pos += cap;
            const bool retired=g.retire>0&&--g.retire==0;
            if (++g.age >= g.length||retired||ended) g = grains[static_cast<std::size_t>(--grainCount)];
            else ++i;
        }
        const float norm = 1.0f / std::max(1.0f, weight);
        for (int ch = 0; ch < channels; ++ch)
        {
            const float v = wet[ch] * norm;
            low[ch] += lowCoeff * (v - low[ch]);
            const float hp = v - std::clamp((current[13] - 20.0f) / 20.0f, 0.0f, 1.0f) * low[ch];
            high[ch] += highCoeff * (hp - high[ch]);
            wet[ch] = (hp + std::clamp((20000.0f - current[14]) / 1000.0f, 0.0f, 1.0f) * (high[ch] - hp)) * tailFade;
            feedbackSample[ch] = wet[ch];
        }
        if(usage==Usage::buffer)
        {
            const float dryGain=1.f-mix, wetGain=mix*gain*bufferWet;
            left=dryGain*left+wetGain*wet[0];
            right=dryGain*right+wetGain*(stereo?wet[1]:wet[0]);
        }
        else
        {
            left += mix * (gain * wet[0] - left);
            right += mix * (gain * (stereo ? wet[1] : wet[0]) - right);
        }
    }
    void requestCapture() noexcept { captureRequest.store(true,std::memory_order_relaxed); }
    void midiEvent(const std::uint8_t* data,int bytes) noexcept
    {
        if(active&&target[bufferOn]>=.5f&&static_cast<int>(target[trigger])==1&&data&&bytes==3
            &&(data[0]&0xf0)==0x90&&data[2]>0) queueCapture();
    }
    void requestBufferGraph() noexcept { bufferMailbox.request(); }
    bool readBufferGraph(BufferFrame& result) const noexcept { return bufferMailbox.read(result); }
    void publishBufferGraphIfRequested() noexcept
    {
        if(!bufferMailbox.consume())return;
        BufferFrame frame{};
        if(running&&valid>0)
        {
            const int available=std::min(valid,capacity);
            for(int i=0;i<bufferGraphBins;++i)
            {
                float peak=0;
                for(int k=0;k<8;++k)
                {
                    const int offset=static_cast<int>(static_cast<double>(i*8+k)*available/(bufferGraphBins*8));
                    const float v=buffer[0][0][static_cast<std::size_t>(wrap(write-available+offset,capacity))];
                    if(std::abs(v)>std::abs(peak))peak=v;
                }
                frame[static_cast<std::size_t>(i)]=peak;
            }
            const int wanted=std::min(available,desiredLength());
            const int older=static_cast<int>(static_cast<float>(available-wanted)*target[start]*.01f);
            frame[selectionLeft]=1.f-static_cast<float>(wanted+older)/static_cast<float>(available);
            frame[selectionRight]=1.f-static_cast<float>(older)/static_cast<float>(available);
            frame[historyMs]=static_cast<float>(available*1000./sr);
        }
        frame[bufferStatus]=!running||target[bufferOn]<.5f?0.f:activeCapture>=0?2.f:1.f;
        frame[bufferHeld]=target[hold]>=.5f?1.f:0.f;
        frame[bufferCaptureQueued]=quantisedPending?1.f:0.f;
        frame[bufferCaptureWaiting]=capturePending?1.f:0.f;
        frame[bufferScanStopped]=scanStopped?1.f:0.f;
        frame[bufferCaptureGeneration]=static_cast<float>(captureGeneration);
        frame[captureProgress]=copyBank<0?-1.f:static_cast<float>(copyCursor)/static_cast<float>(std::max(1,captured[static_cast<std::size_t>(copyBank)].length));
        if(activeCapture>=0)
        {
            const auto& bank=captured[static_cast<std::size_t>(activeCapture)];
            for(int i=0;i<bufferGraphBins;++i)
            {
                float peak=0;
                for(int k=0;k<8;++k)
                {
                    const int pos=std::min(bank.length-1,static_cast<int>(static_cast<double>(i*8+k)*bank.length/(bufferGraphBins*8)));
                    const float v=bank.audio[0][0][static_cast<std::size_t>(pos)];
                    if(std::abs(v)>std::abs(peak))peak=v;
                }
                frame[static_cast<std::size_t>(bufferGraphBins+i)]=peak;
            }
            frame[scanPosition]=static_cast<float>(scan/bank.length);
            frame[recordPosition]=static_cast<float>(bank.record)/static_cast<float>(bank.length);
            frame[lengthMs]=static_cast<float>(bank.length*1000./sr);
        }
        bufferMailbox.publish(frame);
    }
    void requestActivity() noexcept { activity.request(); }
    bool readActivity(Activity& result) const noexcept { return activity.read(result); }
    void publishActivityIfRequested() noexcept
    {
        if (!activity.consumeRequest()) return;
        activity.begin();
        // Prefer live grains; retain actual onsets between requests when a short
        // grain has already ended before the next audio-block snapshot.
        const int count = grainCount > 0 ? grainCount : recentCount;
        for (int i = 0; i < count; ++i)
            activity.put(i, grainCount > 0 ? describe(grains[static_cast<std::size_t>(i)])
                                          : recentEvents[static_cast<std::size_t>(i)]);
        activity.end(count, grainCount);
        recentCount = 0;
        activityLease = running ? static_cast<int>(sr * 0.25) : 0;
    }
private:
    struct CapturedRegion
    {
        std::array<std::array<std::vector<float>,2>,levels> audio;
        int length=0, record=0;
        // Read-side protection for the join between newly recorded audio
        // and the previous take. Never modify the stored capture to splice it.
        float writeSpliceBlend=0.f;
    };
    std::array<CapturedRegion,2> captured;
    BufferMailbox bufferMailbox;
    std::atomic<bool> captureRequest{false};
    // Audio-thread-only completion counter, exactly representable in the GUI
    // snapshot. Preserve it across resets so a fresh capture is distinguishable.
    std::uint32_t captureGeneration=0;
    int captureCapacity=0, activeCapture=-1, copyBank=-1, copyStart=0, copyCursor=0;
    int retireLength=2, positionDebounce=0, nextRatchet=1, ratchetCount=1, refractory=0;
    bool capturePending=false, partialCapture=false, quantisedPending=false, scanStopped=false, swingOdd=false, transientArmed=true;
    double tempo=120, lengthTempo=120, barBeats=4, beat=0, beatIncrement=0, quantisedBeat=0, nextRefreshBeat=0, scan=0, speedSmoothed=1;
    double pingSign=1, playbackSign=1, refreshBeats=0;
    double segmentAnchor=0.0, segmentDirection=1.0;
    float segmentSize=0.f, segmentPitch=0.f;
    int segmentUpdateAge=0;
    bool segmentOpen=false;
    void resetSegments() noexcept
    {
        segmentAnchor=0;segmentDirection=1;segmentSize=segmentPitch=0;
        segmentUpdateAge=0;segmentOpen=false;
    }
    void retireSegment(Grain& g,int samples) noexcept
    {
        if(g.retire>0)return;
        g.retire=g.retireTotal=samples;
        g.retireGain=fadeWindow(static_cast<float>(g.age)/g.attackLength);
    }
    void fadeCapturedGrains() noexcept
    {
        for(int i=0;i<grainCount;++i)
        {
            auto& g=grains[static_cast<std::size_t>(i)];
            if(g.capturedBank>=0&&g.retire==0)
            {
                if(g.attackLength>0)retireSegment(g,retireLength);
                else g.retire=retireLength;
            }
        }
    }
    float thresholdAmplitude=.0631f, overdubSmoothed=0, transientEnvelope=0, transientRelease=0;
    static int wrap(int p,int n) noexcept
    { if(p>=0&&p<n)return p; if(p<0&&p>=-n)return p+n; if(p>=n&&p<2*n)return p-n; p%=n;return p<0?p+n:p; }
    static double wrapPosition(double p,double n) noexcept
    {
        if(p>=n||p<0){p=std::fmod(p,n);if(p<0)p+=n;}
        return p;
    }
    double clockInterval(std::size_t index) const noexcept
    {
        const int choice=std::clamp(static_cast<int>(std::round(target[index])),0,clockLast);
        return clockBeats[static_cast<std::size_t>(choice)]*(choice>=firstBarChoice?barBeats:1.0);
    }
    static double nextBoundary(double ppq,double intervalBeats,bool strictlyNext) noexcept
    {
        if(intervalBeats<=0)return strictlyNext?std::numeric_limits<double>::infinity():ppq;
        return (strictlyNext?std::floor(ppq/intervalBeats+1.e-8)+1:std::ceil(ppq/intervalBeats-1.e-8))*intervalBeats;
    }
    void resetTransport() noexcept
    {
        captureRequest.store(false,std::memory_order_relaxed);
        activeCapture=copyBank=-1; copyCursor=copyStart=0;
        for(auto& bank:captured){bank.length=0;bank.record=0;bank.writeSpliceBlend=0.f;}
        positionDebounce=refractory=0;nextRatchet=ratchetCount=1;
        capturePending=partialCapture=quantisedPending=scanStopped=swingOdd=false;transientArmed=true;
        tempo=lengthTempo=120;barBeats=4;beat=quantisedBeat=0;beatIncrement=0;
        nextRefreshBeat=std::numeric_limits<double>::infinity();refreshBeats=0;
        scan=0;speedSmoothed=playbackSign=pingSign=1;overdubSmoothed=transientEnvelope=0;thresholdAmplitude=.0631f;
        resetSegments();
    }
    int desiredLength() const noexcept
    {
        const double grid=target[lengthSync]>=.5f?clockInterval(lengthGrid):0.0;
        const double ms=std::clamp(grid>0?grid*60000.0/tempo:static_cast<double>(target[length]),50.0,8000.0);
        return std::max(16,std::min(captureCapacity,(static_cast<int>(sr*ms*.001)/16)*16));
    }
    void queueCapture() noexcept
    {
        const double grid=clockInterval(captureGrid);
        if(grid>0){quantisedPending=true;quantisedBeat=nextBoundary(beat,grid,false);}
        else {capturePending=true;partialCapture=true;positionDebounce=0;}
    }
    bool bankReferenced(int bank) const noexcept
    {
        for(int i=0;i<grainCount;++i)if(grains[static_cast<std::size_t>(i)].capturedBank==bank)return true;
        return false;
    }
    void beginCapture() noexcept
    {
        if(!capturePending||positionDebounce>0||copyBank>=0)return;
        const int bank=activeCapture==0?1:0;
        if(bankReferenced(bank))return;
        const int available=std::max(0,((valid-32)/16)*16);
        const int wanted=desiredLength();
        const int minimum=std::max(16,(static_cast<int>(sr*.05)/16)*16);
        if(available<minimum||(!partialCapture&&available<wanted))return;
        const int n=std::min(available,wanted);
        const int older=(static_cast<int>(static_cast<float>(available-n)*target[start]*.01f)/16)*16;
        copyStart=wrap((write/16)*16-16-n-older,capacity);
        copyBank=bank;copyCursor=0;
        captured[static_cast<std::size_t>(bank)].length=n;
        captured[static_cast<std::size_t>(bank)].record=0;
        captured[static_cast<std::size_t>(bank)].writeSpliceBlend=0.f;
        capturePending=partialCapture=false;
    }
    void copyCapture(int channels) noexcept
    {
        if(copyBank<0)return;
        auto& bank=captured[static_cast<std::size_t>(copyBank)];
        // Copy oldest first, faster than the write head, with a bounded budget.
        // No sample-loop allocation or multi-second memcpy on a trigger.
        const int end=std::min(bank.length,copyCursor+256);
        for(int l=0;l<levels;++l)
        {
            const int cap=capacity>>l;
            const int first=copyCursor>>l;
            const int size=(end>>l)-first;
            const int source=wrap((copyStart>>l)+first,cap);
            const int contiguous=std::min(size,cap-source);
            for(int ch=0;ch<channels;++ch)
            {
                const auto* in=buffer[l][ch].data();
                auto* out=bank.audio[l][ch].data()+first;
                std::copy_n(in+source,contiguous,out);
                if(size>contiguous)std::copy_n(in,size-contiguous,out+contiguous);
            }
        }
        copyCursor=end;
        if(copyCursor!=bank.length)return;
        // The copied FIR history is correct in the interior. Recompute the
        // bounded prefix of each level with the region's circular history,
        // so samples near the wrap never depend on audio outside the capture.
        for(int l=1;l<levels;++l)
        {
            const int parent=bank.length>>(l-1), cap=bank.length>>l;
            for(int ch=0;ch<channels;++ch)
                for(int i=0;i<std::min(cap,64);++i)
                {
                    const auto& source=bank.audio[l-1][ch];
                    const auto back=[&](int n){return source[static_cast<std::size_t>(wrap(2*i-n,parent))];};
                    float sum=halfbandCentre*back(halfbandDelay);
                    for(int k=0;k<halfbandDelay;k+=2)
                        sum+=halfband[k/2]*(back(k)+back(halfbandTaps-1-k));
                    bank.audio[l][ch][static_cast<std::size_t>(i)]=sum;
                }
        }
        // Old grains retain their original read bank during a short fade.
        if(usage==Usage::buffer)fadeCapturedGrains();
        else for(int i=0;i<grainCount;++i)
            grains[static_cast<std::size_t>(i)].retire=retireLength;
        activeCapture=copyBank;copyBank=-1;copyCursor=0;
        captureGeneration=(captureGeneration+1u)&0x00ffffffu;
        const double dir=static_cast<int>(target[direction])==1?-1.0:1.0;
        speedSmoothed=target[speed]*.01;
        playbackSign=speedSmoothed*dir<0?-1.0:1.0;
        pingSign=1;scan=playbackSign<0?bank.length-1.0:0;
        scanStopped=false;phase=interval=1;nextRatchet=ratchetCount=1;swingOdd=false;
        resetSegments();
    }
    void recordCaptured(const float* dry,int channels) noexcept
    {
        if(activeCapture<0)return;
        if(target[hold]>=.5f){overdubSmoothed=0;return;}
        overdubSmoothed+=smooth*(target[overdub]*.01f-overdubSmoothed);
        if(overdubSmoothed<1.e-5f&&target[overdub]==0){overdubSmoothed=0;return;}
        auto& bank=captured[static_cast<std::size_t>(activeCapture)];
        const int pos=bank.record;
        for(int ch=0;ch<channels;++ch)
        {
            auto& old=bank.audio[0][ch][static_cast<std::size_t>(pos)];
            const float input=std::clamp(dry[ch]+current[12]*.01f*std::clamp(feedbackSample[ch],-2.0f,2.0f),-8.f,8.f);
            old+=overdubSmoothed*(input-old);
        }
        // Same causal half-band chain as live history, but wrapping inside
        // the pinned recording region. Compensate its delay at read time.
        for(int l=1;l<levels;++l)
            if((pos&((1<<l)-1))==0)
            {
                const int cap=bank.length>>(l-1), newest=pos>>(l-1);
                for(int ch=0;ch<channels;++ch)
                {
                    const auto& source=bank.audio[l-1][ch];
                    const auto back=[&](int n){return source[static_cast<std::size_t>(wrap(newest-n,cap))];};
                    float sum=halfbandCentre*back(halfbandDelay);
                    for(int k=0;k<halfbandDelay;k+=2)
                        sum+=halfband[k/2]*(back(k)+back(halfbandTaps-1-k));
                    bank.audio[l][ch][static_cast<std::size_t>(pos>>l)]=sum;
                }
            }
        if(++bank.record==bank.length)bank.record=0;
        if(usage==Usage::buffer)
        {
            // Retain the splice at the last recorded position after HOLD
            // or OVERDUB 0%; the recording itself remains unchanged.
            bank.writeSpliceBlend+=smooth*(1.f-bank.writeSpliceBlend);
            if(bank.writeSpliceBlend>.99995f)bank.writeSpliceBlend=1.f;
        }
    }
    void advanceScan() noexcept
    {
        if(activeCapture<0)return;
        const auto& bank=captured[static_cast<std::size_t>(activeCapture)];
        const bool loops=target[loop]>=.5f;
        if(scanStopped&&!loops)return;
        if(scanStopped)scanStopped=false;
        speedSmoothed+=smooth*(target[speed]*.01-speedSmoothed);
        if(target[speed]==0&&std::abs(speedSmoothed)<.0001)speedSmoothed=0;
        const int mode=static_cast<int>(std::round(target[direction]));
        const double delta=speedSmoothed*(mode==1?-1.0:mode==2?pingSign:1.0);
        if(delta==0)return;
        playbackSign=delta<0?-1.0:1.0;
        const double n=bank.length;
        double next=scan+delta;
        if(next<0||next>=n)
        {
            if(!loops){scan=delta<0?0:n-1;scanStopped=true;return;}
            if(mode==2){pingSign=-pingSign;next=next<0?-next:2*(n-1)-next;next=std::clamp(next,0.0,n-1);}
            else next=wrapPosition(next,n);
        }
        const int sliceCount=std::clamp(static_cast<int>(std::round(target[slices])),1,32);
        if(sliceCount>1&&(target[scramble]>0||target[repeat]>0||target[skip]>0))
        {
            const double sliceLength=n/sliceCount;
            const int previous=std::min(sliceCount-1,static_cast<int>(scan/sliceLength));
            const int upcoming=std::min(sliceCount-1,static_cast<int>(next/sliceLength));
            if(previous!=upcoming)
            {
                int destination=upcoming;
                if(chance(target[scramble]))destination=std::clamp(static_cast<int>((randomSigned()+1)*.5f*static_cast<float>(sliceCount)),0,sliceCount-1);
                else if(chance(target[repeat]))destination=previous;
                else if(chance(target[skip]))destination=upcoming+(delta<0?-1:1);
                if(!loops&&(destination<0||destination>=sliceCount))
                {scan=delta<0?0:n-1;scanStopped=true;return;}
                destination=wrap(destination,sliceCount);
                next=std::min(n-1.0,destination*sliceLength+std::fmod(next,sliceLength));
            }
        }
        scan=std::clamp(next,0.0,n-1);
    }
    bool chance(float percent) noexcept
    { return percent>=100.f||(percent>0&&(randomSigned()+1.f)*50.f<percent); }
    void serviceTransport(const float* dry,int channels) noexcept
    {
        if(positionDebounce>0)--positionDebounce;
        if(captureRequest.load(std::memory_order_relaxed)&&captureRequest.exchange(false,std::memory_order_relaxed))queueCapture();
        if(refractory>0)--refractory;
        if(static_cast<int>(target[trigger])==2)
        {
            const float magnitude=std::max(std::abs(dry[0]),std::abs(dry[1]));
            transientEnvelope=std::max(magnitude,transientEnvelope*transientRelease);
            if(transientEnvelope<thresholdAmplitude*.5f)transientArmed=true;
            if(transientArmed&&refractory==0&&transientEnvelope>=thresholdAmplitude)
            {queueCapture();transientArmed=false;refractory=std::max(1,static_cast<int>(sr*.05));}
        }
        if(quantisedPending&&beat+1.e-9>=quantisedBeat)
        {quantisedPending=false;capturePending=true;partialCapture=true;positionDebounce=0;}
        if(refreshBeats>0&&beat+1.e-9>=nextRefreshBeat)
        {capturePending=true;partialCapture=true;positionDebounce=0;nextRefreshBeat=nextBoundary(beat,refreshBeats,true);}
        beginCapture();copyCapture(channels);
        recordCaptured(dry,channels);
        advanceScan();
        beat+=beatIncrement;
    }
    void scheduleBufferGrains() noexcept
    {
        if(phase>=interval)
        {
            phase-=interval;
            const double variation=1.0+0.85*target[11]*.01*randomSigned();
            const double swingAmount=.5*target[swing]*.01;
            interval=variation*(swingOdd?1-swingAmount:1+swingAmount);
            swingOdd=!swingOdd;ratchetCount=std::clamp(static_cast<int>(std::round(target[ratchet])),1,8);
            nextRatchet=1;
            if(!scanStopped&&chance(target[probability]))spawnCaptured();
        }
        while(nextRatchet<ratchetCount&&phase>=interval*.5*nextRatchet/ratchetCount)
        {
            ++nextRatchet;
            if(!scanStopped&&chance(target[probability]))spawnCaptured();
        }
    }
    void scheduleBufferSegments() noexcept
    {
        // SIZE is the duration of a local repeating excerpt. The existing
        // DENSITY/ratchet clock restarts it and selects a new source anchor.
        // SPEED moves only the source-position scanner, never the local loop.
        bool changed=false;
        const auto selectPosition=[&]() noexcept
        {
            if(scanStopped||!chance(target[probability]))
            {
                if(segmentOpen)fadeCapturedGrains();
                segmentOpen=false;
                changed=false;
                return;
            }
            segmentAnchor=scan;
            segmentDirection=playbackSign;
            segmentOpen=true;
            changed=true;
        };
        if(phase>=interval)
        {
            phase-=interval;
            const double variation=1.0+0.85*target[11]*.01*randomSigned();
            const double swingAmount=.5*target[swing]*.01;
            interval=variation*(swingOdd?1-swingAmount:1+swingAmount);
            swingOdd=!swingOdd;
            ratchetCount=std::clamp(static_cast<int>(std::round(target[ratchet])),1,8);
            nextRatchet=1;
            selectPosition();
        }
        while(nextRatchet<ratchetCount&&phase>=interval*.5*nextRatchet/ratchetCount)
        {
            ++nextRatchet;
            selectPosition();
        }
        if((target[probability]<=0||scanStopped)&&segmentOpen)
        {
            fadeCapturedGrains();
            segmentOpen=false;
        }
        if(!segmentOpen)return;
        // At low Density a SIZE/PITCH edit still responds promptly. Preserve
        // fractional loop phase on editing rather than adding extra onsets.
        if(segmentUpdateAge<static_cast<int>(sr*.02))++segmentUpdateAge;
        const bool edited=segmentUpdateAge>=static_cast<int>(sr*.02)
            &&(std::abs(current[0]-segmentSize)>.49f||std::abs(target[2]-segmentPitch)>.049f
               ||(std::abs(current[0]-target[0])<.01f&&std::abs(target[0]-segmentSize)>.01f));
        if(changed||edited)startBufferSegment(changed);
    }
    void startBufferSegment(bool retrigger) noexcept
    {
        if(activeCapture<0||grainCount==static_cast<int>(grains.size()))return;
        const auto& bank=captured[static_cast<std::size_t>(activeCapture)];
        const double pitchSpeed=std::exp2(static_cast<double>(target[2])/12.0);
        int level=0;
        while(level+1<levels&&pitchSpeed>=static_cast<double>(1<<(level+1)))++level;
        const int stride=1<<level;
        if((bank.length>>level)<taps)return;
        const float ms=std::abs(current[0]-target[0])<.01f?target[0]:current[0];
        int n=std::max(2,static_cast<int>(std::lround(ms*.001*sr)));
        // Retrigger from a segment-sized source cell, not a continuously
        // time-aligned read head. Even at 100% SPEED this lets fast DENSITY
        // repeat the same material instead of reconstructing the dry input.
        // Keep at least two possible cells in a short capture.
        const double cell=std::max(1.0,std::min(n*pitchSpeed,bank.length*.5));
        const double base=std::floor(segmentAnchor/cell)*cell;
        const double start=segmentDirection>0?base:std::min(bank.length-1.0,base+cell-1.0);
        const bool wraps=target[loop]>=.5f;
        if(!wraps)
        {
            const double available=segmentDirection>0?bank.length-start:start+1.0;
            n=std::min(n,std::max(2,static_cast<int>(available/pitchSpeed)));
        }
        const int transition=std::max(2,std::min(static_cast<int>(sr*.008),n/2));
        double fraction=0.0;
        for(int i=0;i<grainCount;++i)
        {
            auto& old=grains[static_cast<std::size_t>(i)];
            if(old.attackLength==0||old.retire>0)continue;
            if(!retrigger&&old.capturedBank==activeCapture)
                fraction=static_cast<double>(old.segmentPhase)/old.length;
            retireSegment(old,transition);
        }
        const int band=std::clamp(static_cast<int>(std::ceil((pitchSpeed/stride-1.0)*(bands-1))),0,bands-1);
        auto& g=grains[static_cast<std::size_t>(grainCount++)];
        g={start/stride,pitchSpeed*segmentDirection/stride,0,n,band,level,
            target[8]*.01f*(shapes-1),1.f,1.f,1.0,activeCapture,0,wraps};
        g.attackLength=transition;
        g.segmentPhase=std::min(n-1,static_cast<int>(fraction*n));
        segmentSize=ms;segmentPitch=target[2];segmentUpdateAge=0;
    }
    void spawnCaptured() noexcept
    {
        if(activeCapture<0||grainCount==static_cast<int>(grains.size()))return;
        const auto& bank=captured[static_cast<std::size_t>(activeCapture)];
        const float grainSize=usage==Usage::buffer?current[0]:target[0];
        const float ms=std::clamp(grainSize*(1.f+target[5]*.0095f*randomSigned()),5.f,500.f);
        const int n=std::max(2,static_cast<int>(ms*.001*sr));
        const float startPitch=snappedPitch(target[2]+target[6]*randomSigned(),static_cast<int>(std::round(target[18])));
        const float endPitch=std::clamp(startPitch+target[21],-48.f,48.f);
        const double pitchSpeed=std::exp2(startPitch/12.0);
        const double maxSpeed=std::max(pitchSpeed,std::exp2(endPitch/12.0));
        int level=0;
        while(level+1<levels&&maxSpeed>=static_cast<double>(1<<(level+1)))++level;
        const int stride=1<<level;
        if((bank.length>>level)<taps)return;
        const double readDirection=playbackSign;
        const double rate=pitchSpeed/stride*(chance(target[9])?-readDirection:readDirection);
        const double offset=(target[3]+target[4]*(randomSigned()+1.f)*.5f)*.001*sr;
        const double position=scan;
        const double pos=target[loop]>=.5f?wrapPosition(position-offset,bank.length):std::clamp(position-offset,0.0,bank.length-1.);
        const float pan=stereo?std::clamp(target[10]*.01f*randomSigned()+target[19]*.01f,-1.f,1.f):0;
        const float amp=std::pow(10.f,-target[7]*(randomSigned()+1.f)*.025f);
        const int band=std::clamp(static_cast<int>(std::ceil((maxSpeed/stride-1.0)*(bands-1))),0,bands-1);
        grains[static_cast<std::size_t>(grainCount++)]={pos/stride,rate,0,n,band,level,
            target[8]*.01f*(shapes-1),amp*(1-std::max(0.f,pan)),amp*(1+std::min(0.f,pan)),
            endPitch==startPitch?1.0:std::exp2(static_cast<double>(endPitch-startPitch)/(12.0*(n-1))),
            activeCapture,0,target[loop]>=.5f};
        if(activityLease>0&&recentCount<static_cast<int>(recentEvents.size()))
            recentEvents[static_cast<std::size_t>(recentCount++)]=describe(grains[static_cast<std::size_t>(grainCount-1)]);
    }
    float readCaptured(int ch,const Grain& g) const noexcept
    {
        return readCapturedAt(ch,g,g.pos);
    }
    float readSegment(int ch,const Grain& g) const noexcept
    {
        // Preserve the exact SIZE period. The two forward-running heads
        // meet smoothly across the seam, with no hard reset or silent gap.
        const double phaseInLoop=g.segmentPhase, duration=g.length;
        const double width=std::max(1.0,std::min(sr*.006,duration*.25));
        const auto at=[&](double progress) noexcept
        {
            return readCapturedAt(ch,g,g.pos+g.rate*progress);
        };
        if(std::min(phaseInLoop,duration-phaseInLoop)>=width)return at(phaseInLoop);
        const double relative=phaseInLoop<width?phaseInLoop:phaseInLoop-duration;
        const double t=(relative+width)/(2*width);
        const float cross=fadeWindow(static_cast<float>(t));
        const float outgoing=at(duration-width+width*t*(2-t));
        const float incoming=at(width*t*t);
        return outgoing+cross*(incoming-outgoing);
    }
    float readCapturedAt(int ch,const Grain& g,double positionInLevel) const noexcept
    {
        const auto& bank=captured[static_cast<std::size_t>(g.capturedBank)];
        const int stride=1<<g.level, cap=bank.length>>g.level;
        const auto interpolate=[&](double sourcePosition) noexcept
        {
            const double pos=wrapPosition(sourcePosition+static_cast<double>(groupDelay(g.level))/stride,cap);
            const int base=static_cast<int>(pos);
            const double fractionalPhase=(pos-base)*phases;
            const int p=std::clamp(static_cast<int>(fractionalPhase),0,phases-1);
            const auto* row=kernel.data()+(g.band*phases+p)*taps;
            const auto& b=bank.audio[g.level][ch];
            int idx=wrap(base-(taps/2-1),cap);float result=0;
            if(usage==Usage::buffer)
            {
                // Interpolate adjacent fractional-delay kernels, including
                // the final phase whose next kernel starts one sample later.
                const float fraction=static_cast<float>(fractionalPhase-p);
                if(p<phases-1)
                {
                    const auto* following=row+taps;
                    for(int k=0;k<taps;++k)
                    {
                        result+=(row[k]+fraction*(following[k]-row[k]))*b[static_cast<std::size_t>(idx)];
                        if(++idx==cap)idx=0;
                    }
                }
                else
                {
                    const auto* following=kernel.data()+g.band*phases*taps;
                    float shifted=0;
                    for(int k=0;k<taps;++k)
                    {
                        result+=row[k]*b[static_cast<std::size_t>(idx)];
                        if(++idx==cap)idx=0;
                        shifted+=following[k]*b[static_cast<std::size_t>(idx)];
                    }
                    result+=fraction*(shifted-result);
                }
                return result;
            }
            for(int k=0;k<taps;++k){result+=row[k]*b[static_cast<std::size_t>(idx)];if(++idx==cap)idx=0;}
            return result;
        };
        if(usage==Usage::buffer)
        {
            const double logicalPosition=g.wraps?wrapPosition(positionInLevel*stride,bank.length):
                std::clamp(positionInLevel*stride,0.0,static_cast<double>(bank.length));
            const double pitchScale=std::max(1.0,std::abs(g.rate)*stride);
            const double taperLength=std::max(1.0,std::min(sr*.015*pitchScale,bank.length*.25));
            // A live overdub also creates a moving seam between the old and
            // new recordings. Smooth it on the read side only, including
            // after the writer stops. Align the seam to the decimated bank.
            const auto spliceRead=[&](double position) noexcept
            {
                if(bank.writeSpliceBlend<=0.f)return interpolate(position/stride);
                const double n=bank.length;
                const double splice=wrapPosition(bank.record-groupDelay(g.level),n);
                double width=std::min(sr*.010*pitchScale,n*.125);
                if(!g.wraps)width=std::min({width,splice,n-splice});
                if(width<=1.0)return interpolate(position/stride);
                const double relative=wrapPosition(position-splice,n);
                if(std::min(relative,n-relative)>=width)return interpolate(position/stride);
                const double d=relative<width?relative:relative-n;
                const double t=std::clamp((d+width)/(2*width),0.0,1.0);
                const float cross=fadeWindow(static_cast<float>(t));
                const float outgoing=interpolate((splice-width+width*t*(2-t))/stride);
                const float incoming=interpolate((splice+width*t*t)/stride);
                const float joined=outgoing+cross*(incoming-outgoing);
                if(bank.writeSpliceBlend>=1.f)return joined;
                const float original=interpolate(position/stride);
                return original+bank.writeSpliceBlend*(joined-original);
            };
            const double distance=std::min(logicalPosition,bank.length-logicalPosition);
            if(!g.wraps)
                return spliceRead(logicalPosition)*fadeWindow(static_cast<float>(distance/taperLength));
            if(distance<taperLength)
            {
                // Stitch the captured region's fixed loop boundary too.
                const double relative=logicalPosition<taperLength?logicalPosition:logicalPosition-bank.length;
                const double t=(relative+taperLength)/(2*taperLength);
                const float cross=fadeWindow(static_cast<float>(t));
                const float outgoing=spliceRead(bank.length-taperLength+taperLength*t*(2-t));
                const float incoming=spliceRead(taperLength*t*t);
                return outgoing+cross*(incoming-outgoing);
            }
            return spliceRead(logicalPosition);
        }
        const float result=interpolate(positionInLevel);
        // Tiny symmetric seam taper eliminates discontinuities when a grain
        // traverses the captured region boundary, in either direction.
        const double logical=positionInLevel*stride;
        const double taper=std::max(1.0,std::min(sr*.002,bank.length*.125));
        const float seam=static_cast<float>(std::clamp(std::min(logical,bank.length-logical)/taper,0.0,1.0));
        return result*seam;
    }
    ActivityGrain describe(const Grain& g) const noexcept
    {
        const int stride = 1 << g.level;
        double delay = g.capturedBank>=0?captured[static_cast<std::size_t>(g.capturedBank)].length-1.0-g.pos*stride:
            write - 1.0 - g.pos * stride + groupDelay(g.level);
        if (delay < 0.0) delay += capacity;
        if (delay >= capacity) delay -= capacity;
        return {static_cast<float>(delay * 1000.0 / sr),
            static_cast<float>(g.length * 1000.0 / sr),
            static_cast<float>(12.0 * std::log2(std::abs(g.rate) * stride)),
            g.shape / (shapes - 1), std::max(g.left, g.right), g.rate < 0 ? 1.0f : 0.0f};
    }
    ActivityMailbox activity;
    std::array<ActivityGrain, 128> recentEvents {};
    int recentCount = 0, activityLease = 0;
    double syncRate = 40.0;
    float coefficient(float hz) const noexcept { return static_cast<float>(1.0 - std::exp(-2.0 * pi * std::min<double>(hz, sr * 0.45) / sr)); }
    void clearHistory() noexcept { valid = 0; grainCount = 0; recentCount = 0; low = {}; high = {}; feedbackSample = {}; phase = 1.0; interval = 1.0; hasSignal = false; }
    static int groupDelay(int level) noexcept { return halfbandDelay * ((1 << level) - 1); }
    void decimate(int level, int channels) noexcept
    {
        const int parentCapacity = capacity >> (level - 1);
        const int newest = write >> (level - 1);
        for (int ch = 0; ch < channels; ++ch)
        {
            float sum = 0.0f;
            // Do not include stale samples left behind by a previous enable or tail.
            if (valid > 2 * groupDelay(level))
            {
                const auto& b = buffer[level - 1][ch];
                const auto readBack = [&](int back) noexcept
                { const int idx = newest - back; return b[static_cast<std::size_t>(idx < 0 ? idx + parentCapacity : idx)]; };
                sum = halfbandCentre * readBack(halfbandDelay);
                for (int k = 0; k < halfbandDelay; k += 2)
                    sum += halfband[k / 2] * (readBack(k) + readBack(halfbandTaps - 1 - k));
            }
            buffer[level][ch][static_cast<std::size_t>(write >> level)] = sum;
        }
    }
    float randomSigned() noexcept { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return static_cast<float>(rng >> 8) * (2.0f / 16777216.0f) - 1.0f; }
    void spawn() noexcept
    {
        if (grainCount == static_cast<int>(grains.size())) return;
        const float ms = std::clamp(target[0] * (1.0f + target[5] * 0.0095f * randomSigned()), 5.0f, 500.0f);
        int n = std::max(2, static_cast<int>(ms * 0.001 * sr));
        const float startPitch = snappedPitch(target[2] + target[6] * randomSigned(), static_cast<int>(std::round(target[18])));
        const double speed = std::exp2(startPitch / 12.0);
        const float endPitch = std::clamp(startPitch + target[21], -48.0f, 48.0f);
        const double endSpeed = std::exp2(endPitch / 12.0);
        // Reserve against the fastest possible read and slowest forward read
        // for the entire grain; never switch history levels mid-grain.
        const double maxSpeed = std::max(speed, endSpeed), minSpeed = std::min(speed, endSpeed);
        const bool reverse = (randomSigned() + 1.0f) * 50.0f < target[9];
        int level = 0;
        while (level + 1 < levels && maxSpeed >= static_cast<double>(1 << (level + 1))) ++level;
        const int stride = 1 << level;
        const double rate = speed / stride;
        const int firDelay = groupDelay(level);
        // Allow for both interpolation support and the decimation filter's
        // history. Shorten early grains while the rolling buffer fills.
        const double guard = firDelay + (taps / 2 + 3) * stride + 2.0;
        const double span = reverse ? maxSpeed : std::max(0.0, maxSpeed - 1.0);
        if (valid <= 2.0 * guard) return;
        if (span > 0.0)
            n = std::min(n, static_cast<int>(std::min<double>(n, (valid - 2.0 * guard) / span)));
        if (n < std::max(2, static_cast<int>(0.005 * sr))) return;
        const double recent = guard + (reverse ? 0.0 : span * n);
        const double historyLimit = valid - guard - (reverse ? maxSpeed * n : 0.0);
        const double overwriteLimit = capacity - guard - (reverse ? (maxSpeed + 1.0) * n : std::max(0.0, 1.0 - minSpeed) * n);
        const double limit = std::min(historyLimit, overwriteLimit);
        if (limit < recent) return;
        const double delay = std::min(recent + (target[3] + target[4] * (randomSigned() + 1.0f) * 0.5f) * 0.001 * sr, limit);
        const float pan = stereo ? std::clamp(target[10] * 0.01f * randomSigned() + target[19] * 0.01f, -1.0f, 1.0f) : 0;
        const float amplitude = std::pow(10.0f, -target[7] * (randomSigned() + 1.0f) * 0.025f);
        double pos = write - 1.0 - delay + firDelay;
        if (pos < 0.0) pos += capacity;
        if (pos >= capacity) pos -= capacity;
        const int band = std::clamp(static_cast<int>(std::ceil((maxSpeed / stride - 1.0) * (bands - 1))), 0, bands - 1);
        grains[static_cast<std::size_t>(grainCount++)] = { pos / stride, reverse ? -rate : rate, 0, n, band, level,
            target[8] * 0.01f * (shapes - 1), amplitude * (1.0f - std::max(0.0f, pan)), amplitude * (1.0f + std::min(0.0f, pan)),
            endPitch == startPitch ? 1.0 : std::exp2(static_cast<double>(endPitch - startPitch) / (12.0 * (n - 1))) };
        if (activityLease > 0 && recentCount < static_cast<int>(recentEvents.size()))
            recentEvents[static_cast<std::size_t>(recentCount++)] = describe(grains[static_cast<std::size_t>(grainCount - 1)]);
    }
    float read(int ch, const Grain& g) const noexcept
    {
        const int base = static_cast<int>(g.pos);
        const int p = std::clamp(static_cast<int>((g.pos - base) * phases), 0, phases - 1);
        const float* row = kernel.data() + (g.band * phases + p) * taps;
        const auto& b = buffer[g.level][ch];
        const int cap = capacity >> g.level;
        int idx = base - (taps / 2 - 1); if (idx < 0) idx += cap;
        float result = 0;
        for (int k = 0; k < taps; ++k) { result += row[k] * b[static_cast<std::size_t>(idx)]; if (++idx == cap) idx = 0; }
        return result;
    }
    float fadeWindow(float position) const noexcept
    {
        const float x=std::clamp(position,0.f,1.f)*envelopeSize;
        const int i=std::min(envelopeSize-1,static_cast<int>(x));
        return bufferFade[i]+(x-i)*(bufferFade[i+1]-bufferFade[i]);
    }
    float envelope(const Grain& g) const noexcept
    {
        if(usage==Usage::buffer)
        {
            // A raised-cosine crossfade has zero slope at the grain edges.
            // Retain duration/spacing with up to 15 ms rounded edges.
            const float halfDuration=.5f*static_cast<float>(g.length-1);
            const float fade=std::min(halfDuration,static_cast<float>(sr*.015));
            const int distance=std::min(g.age,g.length-1-g.age);
            return fadeWindow(static_cast<float>(distance)/fade);
        }
        const float x = static_cast<float>(g.age) * envelopeSize / (g.length - 1);
        const int i = std::min(envelopeSize - 1, static_cast<int>(x));
        const int s = std::min(shapes - 2, static_cast<int>(g.shape));
        const float f = x - i, t = g.shape - s;
        const auto* a = envelopes.data() + s * (envelopeSize + 1) + i;
        const auto* b = a + envelopeSize + 1;
        return (a[0] + f * (a[1] - a[0])) * (1 - t) + (b[0] + f * (b[1] - b[0])) * t;
    }
    const Usage usage;
    float bufferWet=0;
    double sr = 44100, phase = 1, interval = 1;
    int capacity = 0, write = 0, valid = 0, silent = 0, grainCount = 0;
    bool active = false, running = false, stereo = true, hasSignal = false;
    float smooth = 0, enable = 0, lowCoeff = 0, highCoeff = 0, gain = 1, lowTarget = 0, highTarget = 0, gainTarget = 1;
    std::uint32_t rng = 0x731bc329u;
    Controls current {}, target {};
    std::array<std::array<std::vector<float>, 2>, levels> buffer;
    std::array<float, (halfbandDelay + 1) / 2> halfband {};
    float halfbandCentre = 0.5f;
    std::array<Grain, 128> grains {};
    std::array<float, bands * phases * taps> kernel {};
    std::array<float, shapes * (envelopeSize + 1)> envelopes {};
    std::array<float, envelopeSize + 1> bufferFade {};
    std::array<float, 2> low {}, high {}, feedbackSample {};
};
}
