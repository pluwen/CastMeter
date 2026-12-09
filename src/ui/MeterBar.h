#pragma once

// M/S 响度条形表（竖向）：与 L/R 电平表同形态（量程可调，默认 -50~0 LUFS），
// 左侧刻度轴，醒目的目标线（琥珀色），条形颜色按目标偏差分带。
// 开关打开时替换左列的 L/R 电平表，界面骨架不变。

#include <juce_gui_basics/juce_gui_basics.h>

#include <limits>

#include "Theme.h"

namespace castmeter::ui
{
class MeterBar : public juce::Component
{
public:
    MeterBar();

    /** 编辑器 Timer 调用；值变化时才重绘。 */
    void setValues (double momentaryLufs, double shortTermLufs, double targetLufsValue);

    void setPalette (const Palette& newPalette) noexcept { palette = newPalette; repaint(); }
    void setMinLufs (float minLufsValue) noexcept;

    void paint (juce::Graphics&) override;

private:
    void drawOneBar (juce::Graphics& g, float barX, float barWidth,
                     float top, float bottom, double valueLufs) const;

    Palette palette { getPalette (false) };
    float minLufs = -50.0f;
    double momentaryValue = -std::numeric_limits<double>::infinity();
    double shortTermValue = -std::numeric_limits<double>::infinity();
    double targetValue = -16.0;
};
}
