#pragma once
#include <array>
#include <algorithm>
#include <initializer_list>
#include <cmath>
#include <limits>

namespace transform::bufferPanel
{
inline constexpr int columns=9, pitch=65, topY=103, bottomY=169;
inline constexpr int leftPanelX=18, leftPanelRight=168, leftPanelBottom=232;
inline constexpr int buttonMargin=4, buttonHeight=18;
inline constexpr int buttonY=leftPanelBottom-buttonMargin-buttonHeight;
inline constexpr int modeLedWidth=16, modeLedHeight=26, modeLedY=buttonY-4;
inline constexpr int displayX=24, displayY=103, displayWidth=138;
inline constexpr int displayHeight=buttonY-6-displayY;

struct ButtonPlacement
{
    int captureX, captureWidth, loopX, loopWidth, holdX, holdWidth, modeX;
};
inline ButtonPlacement placeButtons(int captureMin,int loopMin,int holdMin) noexcept
{
    const int available=leftPanelRight-leftPanelX-2*buttonMargin-modeLedWidth;
    const int base=captureMin+loopMin+holdMin;
    const int gap=std::clamp((available-base)/3,1,3);
    const int spare=std::max(0,available-base-3*gap);
    const int captureWidth=captureMin+(spare+2)/3;
    const int loopWidth=loopMin+(spare+1)/3;
    const int holdWidth=holdMin+spare/3;
    const int captureX=leftPanelX+buttonMargin;
    const int loopX=captureX+captureWidth+gap;
    const int holdX=loopX+loopWidth+gap;
    return {captureX,captureWidth,loopX,loopWidth,holdX,holdWidth,holdX+holdWidth+gap};
}
inline constexpr int panelLeft=174, panelRight=836;

struct HeadingMetrics { float caption=0.f, marker=0.f, space=0.f; };
struct HeadingPlacement { int left=0, right=0; bool markerRight=false; float markerGap=0.f; };

// Keep the actual caption at the rotary center. The marker can move to the
// right only where neighbouring native-width glyphs would otherwise collide.
// Prefer the original left-hand marker and give each label its own hit area.
inline std::array<HeadingPlacement,columns> placeHeadings(
    const std::array<HeadingMetrics,columns>& metrics,int firstCentre,int rightEdge) noexcept
{
    std::array<HeadingPlacement,columns> best{};
    int bestCost=std::numeric_limits<int>::max();
    // Retain a full native space when possible. For unusually wide system
    // fonts, reduce only the whitespace beside the marker, never the glyphs.
    for (const float gapScale : {1.f, 0.5f, 0.f})
    {
      for(unsigned mask=0;mask<(1u<<columns);++mask)
      {
        std::array<HeadingPlacement,columns> candidate{};
        int cost=0, previousRight=panelLeft;
        for(int i=0;i<columns;++i)
        {
            const auto c=static_cast<std::size_t>(i);
            const bool right=(mask&(1u<<i))!=0;
            const float centre=static_cast<float>(firstCentre+i*pitch);
            const float markerGap=std::max(0.5f,metrics[c].space*gapScale);
            const float markerAdvance=metrics[c].marker+markerGap;
            const float leftEdge=centre-metrics[c].caption*.5f-(right?0.f:markerAdvance);
            const float rightEdgeOfText=centre+metrics[c].caption*.5f+(right?markerAdvance:0.f);
            // One pixel of glyph overhang at either boundary; retain the
            // actual uninterrupted caption and marker at the native font.
            const int l=static_cast<int>(std::floor(leftEdge))-1;
            const int r=static_cast<int>(std::ceil(rightEdgeOfText))+1;
            candidate[c]={l,r,right,markerGap};
            if(l<previousRight)cost+=(previousRight-l)*100;
            if(right)++cost;
            previousRight=r;
        }
        if(previousRight>rightEdge)cost+=(previousRight-rightEdge)*100;
        if(cost<bestCost){bestCost=cost;best=candidate;}
        if(bestCost==0)break;
      }
      if(bestCost<100)break;
    }
    return best;
}
}
