#pragma once

// 主题色板。
// Palette 由 Processor 的 theme 参数驱动，经 setPalette 下发到各组件。
// 颜色为 ARGB。

#include <cstdint>

#include <juce_graphics/juce_graphics.h>

#include "LoudnessBand.h"

namespace castmeter::ui
{
struct Palette
{
    juce::Colour background;
    juce::Colour panel;
    juce::Colour track;
    juce::Colour border;
    juce::Colour gridLine;
    juce::Colour textPrimary;
    juce::Colour textSecondary;
    juce::Colour textDisabled;
    juce::Colour seriesL;
    juce::Colour seriesR;
    juce::Colour seriesS;
    juce::Colour targetLine;
    juce::Colour targetBand;
    juce::Colour below;
    juce::Colour on;
    juce::Colour above;
    juce::Colour severe;
    juce::Colour clipRisk;
};

inline Palette getPalette (bool light)
{
    const auto c = [] (std::uint32_t argb) { return juce::Colour (argb); };
    if (light)
        return { c (0xfff2f3f6), c (0xffe9ebee), c (0xffdfe2e8), c (0xffc9ced6), c (0x33000000),
                 c (0xff1a1d24), c (0xff5a6270), c (0xff9aa1ad),
                 c (0xff2f7fd6), c (0xff9b59c9), c (0xff4a5568),
                 c (0xffb8860b), c (0x33b8860b),
                 c (0xff2f6fd6), c (0xff2f9e5f), c (0xffc99a2e), c (0xffd64541), c (0xffd64541) };

    return { c (0xff11131a), c (0xff171a22), c (0xff1c202b), c (0xff2a2f3a), c (0x24ffffff),
             c (0xffe9ecf1), c (0xff8a93a5), c (0xff5b6472),
             c (0xff4fa3ff), c (0xffc084fc), c (0xffe9ecf1),
             c (0xffffc857), c (0x24ffc857),
             c (0xff4f9dff), c (0xff3fbf6f), c (0xffe8c547), c (0xffe5534b), c (0xffe5534b) };
}

inline juce::Colour bandColour (const Palette& palette, LoudnessBand band) noexcept
{
    switch (band)
    {
        case LoudnessBand::BelowTarget: return palette.below;  // 偏安静：蓝
        case LoudnessBand::OnTarget:    return palette.on;     // 达标：绿
        case LoudnessBand::AboveTarget: return palette.above;  // 偏高：黄
        case LoudnessBand::Severe:      return palette.severe; // 严重超标：红
        case LoudnessBand::Invalid:     break;
    }
    return palette.textDisabled;
}
}
