#pragma once

#include <algorithm>
#include <cmath>

namespace transform::bufferSequence
{
// Binary destinations need a threshold rather than a continuous range.
// At zero depth/neutral, preserve the saved HOLD state. Positive modulation
// engages it; negative modulation releases it. A continuous high CAPTURE
// step is one event, not a request repeated on every audio block.
inline float strength(float canonical, float depth) noexcept
{
    if (!std::isfinite(canonical) || !std::isfinite(depth)) return 0.f;
    return (2.f * std::clamp(canonical, 0.f, 1.f) - 1.f)
        * std::clamp(depth, 0.f, 1.f);
}

inline bool holdLevel(bool base, float canonical, float depth,
                      bool bipolar, bool negative) noexcept
{
    const float amount = strength(canonical, depth);
    const float signedAmount = bipolar ? amount
        : std::max(0.f, amount) * (negative ? -1.f : 1.f);
    if (signedAmount >= .5f) return true;
    if (signedAmount <= -.5f) return false;
    return base;
}

inline bool captureLevel(float canonical, float depth) noexcept
{
    // Both unipolar directions encode their excursion above canonical neutral.
    // In bipolar mode only positive excursions trigger capture.
    return strength(canonical, depth) >= .5f;
}

struct CaptureEdge
{
    bool high = false;
    bool update(bool next) noexcept
    {
        const bool fire = next && !high;
        high = next;
        return fire;
    }
    void reset() noexcept { high = false; }
};
}
