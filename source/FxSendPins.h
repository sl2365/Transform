#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace transform::sendPins
{
inline constexpr int count = 12;
inline constexpr int limit = 5;
using Packed = std::uint32_t;
using Layout = std::array<int, limit>;

// Five ordered four-bit slots, 1-based FX indices; zero terminates the list.
inline constexpr Layout decode(Packed packed) noexcept
{
    Layout result {{-1,-1,-1,-1,-1}};
    if ((packed >> (4 * limit)) != 0) return result;
    unsigned seen = 0;
    bool ended = false;
    for (int slot = 0; slot < limit; ++slot)
    {
        const auto digit = (packed >> (4 * slot)) & 15u;
        if (digit == 0) { ended = true; continue; }
        if (ended || digit > static_cast<unsigned>(count) || (seen & (1u << digit)) != 0)
            return Layout {{-1,-1,-1,-1,-1}};
        seen |= 1u << digit;
        result[static_cast<std::size_t>(slot)] = static_cast<int>(digit) - 1;
    }
    return result;
}
inline constexpr Packed encode(const Layout& layout) noexcept
{
    Packed packed = 0;
    for (int slot = 0; slot < limit; ++slot)
    {
        const auto index = layout[static_cast<std::size_t>(slot)];
        if (index < 0) break;
        if (index >= count) return 0;
        packed |= static_cast<Packed>(index + 1) << (4 * slot);
    }
    return packed;
}
inline constexpr Packed sanitise(Packed packed) noexcept
{
    return encode(decode(packed));
}
inline constexpr Packed toggle(Packed packed, int index) noexcept
{
    packed = sanitise(packed);
    if (index < 0 || index >= count) return packed;
    auto layout = decode(packed);
    for (int slot = 0; slot < limit; ++slot)
        if (layout[static_cast<std::size_t>(slot)] == index)
        {
            for (int next = slot; next < limit - 1; ++next)
                layout[static_cast<std::size_t>(next)] = layout[static_cast<std::size_t>(next + 1)];
            layout.back() = -1;
            return encode(layout);
        }
    for (auto& entry : layout)
        if (entry == -1) { entry = index; return encode(layout); }
    return packed; // Full: never displace an existing pin.
}
}
