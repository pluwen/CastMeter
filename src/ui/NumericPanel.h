#pragma once

// 数值面板：3 列 × 2 行。
// 上排：LRA / PLR / PSR（动态）；下排：TP / SP / Crest（峰值统计）。
// PSR / Crest 行可由参数 showPsr / showCrest 隐藏。
// 积分时长不在此面板（窗口右下角系统信息）。无效值显示 "--"。

#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"

namespace castmeter::ui
{
class NumericPanel : public juce::Component
{
public:
    enum Row
    {
        kLra = 0, kPlr, kPsr, kTruePeak, kSamplePeak, kCrest, kRowCount
    };

    NumericPanel();

    /** 编辑器 Timer 调用；值变化时才重绘。无效值传 -INF。 */
    void setValues (double lraLufs, double plrDb, double psrDb,
                    double truePeakMaxDbtp, double samplePeakDbfs, double crestDb);

    void setPalette (const Palette& newPalette) noexcept { palette = newPalette; repaint(); }
    void setShowRows (bool showPsr, bool showCrest) noexcept;
    void setLanguage (bool english) noexcept;

    void paint (juce::Graphics&) override;

private:
    Palette palette { getPalette (false) };
    bool englishLabels = false;
    double values[kRowCount] {};
    bool valid[kRowCount] {};
    bool showPsrRow = true;
    bool showCrestRow = true;
};
}
