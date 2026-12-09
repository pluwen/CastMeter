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

    /** 峰值保持档位（设置弹窗）：0=关 1=1s 2=2s 3=4s 4=常驻 */
    void setPeakHoldIndex (int index) noexcept;

    void paint (juce::Graphics&) override;

private:
    void drawOneBar (juce::Graphics& g, float barX, float barWidth,
                     float top, float bottom, const char* label, double peakDbfs,
                     float holdValueDb) const;

    Palette palette { getPalette (false) };
    float minDbfs = -50.0f;
    double leftPeak  = -std::numeric_limits<double>::infinity();
    double rightPeak = -std::numeric_limits<double>::infinity();
    double targetValue = -16.0;

    // 峰值保持标记：新峰值上跳并重新计时，保持期满后以固定速率下落（常驻不下落）
    int peakHoldIndex = 1;         // 0=关 1=1s 2=2s 3=4s 4=常驻
    bool reseedHold = true;        // 刚启用/换档：以当前读数为标记起点
    float holdL = -200.0f, holdR = -200.0f; // 标记值 dBFS（-200 = 无效/关闭）
    double holdStartL = 0.0, holdStartR = 0.0; // 当前标记值的首次到达时刻
    double lastUpdateMs = 0.0;
};
}
