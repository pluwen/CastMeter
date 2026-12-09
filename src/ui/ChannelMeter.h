#pragma once

// L/R 立体声电平表（竖向）：每声道一根竖条（底部量程下限 → 顶部 0 dBFS），
// 左侧刻度轴，-1 dBTP 风险线（红），颜色按 classifyPeakLevel 分带；
// 顶部小字显示各声道数值，底部标注 L/R。单声道时 R 显示 "--"。
// 量程（-50/-60）由参数 meterRange 驱动。

#include <juce_gui_basics/juce_gui_basics.h>

#include <limits>

#include "Theme.h"

namespace castmeter::ui
{
class ChannelMeter : public juce::Component
{
public:
    ChannelMeter();

    /** 编辑器 Timer 调用；值变化时才重绘。无效声道（单声道的 R）传 -INF。 */
    void setValues (double peakDbfsLeft, double peakDbfsRight);

    void setPalette (const Palette& newPalette) noexcept { palette = newPalette; repaint(); }
    void setMinDbfs (float minDbfsValue) noexcept;
    void setTarget (double targetLufsValue) noexcept;

    void paint (juce::Graphics&) override;

private:
    void drawOneBar (juce::Graphics& g, float barX, float barWidth,
                     float top, float bottom, const char* label, double peakDbfs) const;

    Palette palette { getPalette (false) };
    float minDbfs = -50.0f;
    double leftPeak  = -std::numeric_limits<double>::infinity();
    double rightPeak = -std::numeric_limits<double>::infinity();
    double targetValue = -16.0;
};
}
