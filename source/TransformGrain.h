#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace transform::grain
{
struct Parameter { const char* id; const char* name; const char* help; const char* unit; float low, high, step, initial, skew; const char* fullName = nullptr; };
inline constexpr std::array<const char*, 12> divisionNames {{
    "1/1", "1/1 T", "1/2", "1/2 T", "1/4", "1/4 T",
    "1/8", "1/8 T", "1/16", "1/16 T", "1/32", "1/32 T" }};
inline constexpr int divisionCount = static_cast<int>(divisionNames.size());
inline constexpr int defaultDivision = 5; // straight quarter note
inline constexpr const char* helpName(const Parameter& p) noexcept { return p.fullName != nullptr ? p.fullName : p.name; }
inline constexpr std::array<Parameter, 22> info {{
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
    {"grainGlide", "GLIDE", "Bend each new grain up or down by this many semitones over its lifetime.", "st", -24, 24, 0.1f, 0, 1}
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
class Engine
{
    static constexpr int phases = 128, taps = 24, bands = 16, shapes = 33, envelopeSize = 512;
    static constexpr int levels = 5, halfbandTaps = 63, halfbandDelay = (halfbandTaps - 1) / 2;
    static constexpr float pi = 3.14159265358979323846f;
    struct Grain { double pos = 0, rate = 1; int age = 0, length = 0, band = 0, level = 0; float shape = 0, left = 1, right = 1; double rateMultiplier = 1; };
public:
    void prepare(double sampleRate, int channels)
    {
        sr = std::max(1.0, sampleRate); stereo = channels > 1;
        // Max source span is 500 ms * 16 (48 st), plus position/spray.
        capacity = (static_cast<int>(std::ceil(sr * 12.0)) + 1024 + 15) & ~15;
        for (int l = 0; l < levels; ++l)
            for (int ch = 0; ch < 2; ++ch)
                buffer[l][ch].assign(ch == 0 || stereo ? static_cast<std::size_t>(capacity >> l) : 0u, 0.0f);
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
        smooth = static_cast<float>(1.0 - std::exp(-1.0 / (0.012 * sr)));
        reset();
    }
    void reset() noexcept
    {
        write = valid = silent = 0; phase = 1.0; interval = 1.0; active = false; running = false;
        grainCount = 0; recentCount = activityLease = 0; low = {}; high = {}; feedbackSample = {}; enable = 0; rng = 0x731bc329u; hasSignal = false;
        for (std::size_t i = 0; i < info.size(); ++i) target[i] = info[i].initial;
        current = target; lowCoeff = coefficient(target[13]); highCoeff = coefficient(target[14]); gain = 1;
        lowTarget = lowCoeff; highTarget = highCoeff; gainTarget = 1;
    }
    void disable() noexcept { if (running) clearHistory(); active = false; running = false; enable = 0; silent = 0; }
    void setControls(bool on, const Controls& values, double bpm = 120.0) noexcept
    {
        active = on;
        if (!on) return;
        const float oldLow = target[13], oldHigh = target[14], oldGain = target[15];
        for (std::size_t i = 0; i < info.size(); ++i)
            target[i] = std::clamp(std::isfinite(values[i]) ? values[i] : info[i].initial, info[i].low, info[i].high);
        syncRate = onsetRate(target[1], target[17] >= 0.5f, static_cast<int>(std::round(target[20])), bpm);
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
        lowCoeff += smooth * (lowTarget - lowCoeff); highCoeff += smooth * (highTarget - highCoeff);
        gain += smooth * (gainTarget - gain);
        if (std::max(std::abs(left), std::abs(right)) > 1.0e-6f) { silent = 0; hasSignal = true; }
        else if (silent < static_cast<int>(sr * 15.0)) ++silent;
        const float mix = enable * (0.5f + 0.005f * current[16]);
        if (!hasSignal || silent >= static_cast<int>(sr * 15.0))
        {
            if (hasSignal) clearHistory();
            left *= 1.0f - mix; right *= 1.0f - mix; return;
        }
        const float tailFade = std::clamp(static_cast<float>((15.0 * sr - silent) / (0.1 * sr)), 0.0f, 1.0f);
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
        if (phase >= interval)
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
            const float e = envelope(g);
            wet[0] += e * g.left * read(0, g);
            if (stereo) wet[1] += e * g.right * read(1, g);
            weight += e;
            g.pos += g.rate;
            if (g.rateMultiplier != 1.0) g.rate *= g.rateMultiplier;
            const int cap = capacity >> g.level;
            if (g.pos >= cap) g.pos -= cap;
            else if (g.pos < 0) g.pos += cap;
            if (++g.age >= g.length) g = grains[static_cast<std::size_t>(--grainCount)];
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
        left += mix * (gain * wet[0] - left);
        right += mix * (gain * (stereo ? wet[1] : wet[0]) - right);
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
    ActivityGrain describe(const Grain& g) const noexcept
    {
        const int stride = 1 << g.level;
        double delay = write - 1.0 - g.pos * stride + groupDelay(g.level);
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
    float envelope(const Grain& g) const noexcept
    {
        const float x = static_cast<float>(g.age) * envelopeSize / (g.length - 1);
        const int i = std::min(envelopeSize - 1, static_cast<int>(x));
        const int s = std::min(shapes - 2, static_cast<int>(g.shape));
        const float f = x - i, t = g.shape - s;
        const auto* a = envelopes.data() + s * (envelopeSize + 1) + i;
        const auto* b = a + envelopeSize + 1;
        return (a[0] + f * (a[1] - a[0])) * (1 - t) + (b[0] + f * (b[1] - b[0])) * t;
    }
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
    std::array<float, 2> low {}, high {}, feedbackSample {};
};
}
