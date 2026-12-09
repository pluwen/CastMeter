#pragma once

// 历史曲线：
// L/R 视图 —— 立体声声道峰值曲线（L 蓝 / R 紫）+ -1 dBTP 风险线；
// M/S 视图 —— M（灰）/ S（白）响度曲线 + 目标线 ±1 LU 色带。
// 时间轴右侧为当前，向左滚动；显示范围独立于缓冲保留时长（1/5/10/30 分钟）。
// 量程下限由参数 meterRange 驱动（-50/-60）；鼠标悬停显示该时刻读数。
// 绘制用预分配顶点数组，按可见宽度抽稀，仅重绘本组件。

#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/HistoryBuffer.h"
#include "Theme.h"

namespace castmeter::ui
{
class HistoryGraph : public juce::SettableTooltipClient,
                      public juce::Component
{
public:
    explicit HistoryGraph (const castmeter::core::HistoryBuffer& historyBuffer);

    /** 编辑器 Timer 调用：目标值/数据/视图变化后重算视图并重绘。 */
    void refresh (double targetLufsValue, bool showMomentaryShortTerm);

    /** 显示时间范围。 */
    void setDisplaySeconds (double seconds);

    void setPalette (const Palette& newPalette) noexcept { palette = newPalette; repaint(); }
    void setMinLufs (float minLufsValue) noexcept;
    void setLanguage (bool english) noexcept { englishLabels = english; }

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    void rebuildPoints();

    const castmeter::core::HistoryBuffer& buffer;
    Palette palette { getPalette (false) };
    bool englishLabels = false;
    float axisMinLufs = -50.0f;
    bool showMS = false;
    double targetValue = -16.0;
    double displaySeconds = 60.0;

    std::vector<juce::Point<float>> mPoints, sPoints; // 响度（M/S 视图）
    std::vector<juce::Point<float>> lPoints, rPoints; // 声道峰值（L/R 视图）
    std::vector<bool> lValid, rValid;
};
}
