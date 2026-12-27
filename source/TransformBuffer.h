#pragma once
#include "TransformGrain.h"

namespace transform::buffer
{
enum Index : std::size_t { pitch, mix, size, density, count };
inline constexpr std::array<grain::Parameter,count> info{{
    {"bufferPitch","PITCH","Transpose the captured audio independently of scan speed.","st",-24,24,.1f,0,1,"BUFFER PITCH"},
    {"bufferMix","MIX","Balance the BUFFER effect with its own input.","%",-100,100,.1f,0,1,"BUFFER MIX"},
    {"bufferGrainSize","SIZE","Length of the repeated audio segment in milliseconds. Loop edges are automatically crossfaded.","ms",5,500,1,50,.5f,"BUFFER GRAIN SIZE"},
    {"bufferGrainDensity","DENSITY","Rate of segment retriggers in Hz. Faster rates restart the selected audio more often; between retriggers the segment loops.","Hz",1,100,.1f,40,1,"BUFFER GRAIN DENSITY"}
}};
using Controls=std::array<float,count>;

// A separate transport and a separate voice pool. Reuse the tested capture,
// scheduling and bandlimited resampling primitives, with the dedicated
// buffer-specific transition/window path. No GRAIN controls are read here.
class Engine
{
public:
    void prepare(double sr,int channels){processor.prepare(sr,channels);}
    void reset() noexcept {processor.reset();}
    void disable() noexcept {processor.disable();}
    void setControls(bool active,const grain::Controls& transport,const Controls& texture,
                     double bpm,double beat,double beatsPerBar) noexcept
    {
        grain::Controls values{};
        if(!active){processor.setControls(false,values);return;}
        for(std::size_t i=0;i<grain::mainCount;++i)values[i]=grain::info[i].initial;
        for(std::size_t i=grain::mainCount;i<values.size();++i)values[i]=transport[i];
        values[grain::bufferOn]=1;
        // BUFFER uses the dedicated crossfaded segment loop.
        values[0]=texture[size];
        values[1]=texture[density];
        values[2]=texture[pitch];
        values[8]=50.f;
        values[16]=texture[mix];
        values[17]=0;
        processor.setControls(active,values,bpm,beat,beatsPerBar);
    }
    void process(float& left,float& right) noexcept {processor.process(left,right);}
    void midiEvent(const std::uint8_t* data,int bytes) noexcept {processor.midiEvent(data,bytes);}
    void requestCapture() noexcept {processor.requestCapture();}
    void requestBufferGraph() noexcept {processor.requestBufferGraph();}
    void publishBufferGraphIfRequested() noexcept {processor.publishBufferGraphIfRequested();}
    bool readBufferGraph(grain::BufferFrame& frame) const noexcept {return processor.readBufferGraph(frame);}
private:
    grain::Engine processor{grain::Engine::Usage::buffer};
};
}
