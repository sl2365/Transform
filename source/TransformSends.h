#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace transform::sends
{
using Stereo=std::array<float,2>;

// Independent, latency-aligned post-stage taps. No audio-thread allocation;
// validity counters prevent stale samples after routing changes.
template<std::size_t N>
class Router
{
public:
    void prepare(double sampleRate,int maximumDelay)
    {
        const auto capacity=static_cast<std::size_t>(std::max(0,maximumDelay))+1;
        step=static_cast<float>(1.0/(0.020*std::clamp(sampleRate,8000.0,384000.0)));
        for(auto& route:routes) route.history.assign(capacity,{});
        reset();
    }
    void reset() noexcept
    {
        for(auto& route:routes)
        {
            route.active=false;
            route.target=0.0f;
            invalidate(route);
        }
    }
    void invalidateOrder() noexcept
    {
        for(auto& route:routes) invalidate(route);
    }
    void setControls(const std::array<float,N>& levels,const std::array<bool,N>& available,
                     const std::array<bool,N>& enabled,bool master, const std::array<bool,N>& hardLevels = {}) noexcept
    {
        for(std::size_t i=0;i<N;++i)
        {
            auto& route=routes[i];
            route.active=available[i];
            route.target=master&&enabled[i]&&available[i]&&std::isfinite(levels[i])
                ?std::clamp(levels[i]*0.01f,0.0f,1.0f):0.0f;
            if(!route.active) invalidate(route);
            else if(hardLevels[i] && master && enabled[i]) route.gain=route.target;
        }
    }
    bool wants(std::size_t i) const noexcept
    {
        const auto& route=routes[i];
        return route.active&&(route.target>0.0f||route.gain>0.0f);
    }
    Stereo capture(std::size_t i,float l,float r,int delay,bool ready=true) noexcept
    {
        auto& route=routes[i];
        if(!wants(i)||!ready||route.history.empty())
        {
            invalidate(route);
            return {};
        }
        const auto size=route.history.size();
        const auto age=static_cast<std::size_t>(std::clamp(delay,0,static_cast<int>(size-1)));
        route.history[route.write]={safe(l),safe(r)};
        route.valid=std::min(route.valid+1,size);
        const auto read=(route.write+size-age)%size;
        if(++route.write==size) route.write=0;
        if(route.valid<=age) return {};
        const float delta=route.target-route.gain;
        route.gain=std::abs(delta)<=step?route.target:route.gain+std::copysign(step,delta);
        if(route.gain==0.0f) { invalidate(route); return {}; }
        return {route.history[read][0]*route.gain,route.history[read][1]*route.gain};
    }
private:
    struct Route
    {
        std::vector<Stereo> history;
        std::size_t write=0,valid=0;
        float gain=0.0f,target=0.0f;
        bool active=false;
    };
    std::array<Route,N> routes{};
    float step=0.001f;
    static void invalidate(Route& route) noexcept
    { route.write=route.valid=0; route.gain=0.0f; }
    static float safe(float value) noexcept
    { return std::isfinite(value)?value:0.0f; }
};
}
