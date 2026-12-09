#include "HistoryGraph.h"

#include <cmath>
#include <limits>

#include "Strings.h"

namespace castmeter::ui
{
namespace
{
constexpr float kAxisMaxLufs = 0.0f;
constexpr float kEdgeInsetX = 8.0f; // 面板内边距（与其它面板统一）
constexpr float kEdgeInsetY = 4.0f;
constexpr float kAxisWidth = 36.0f; // 左侧刻度列宽（比电平表刻度略宽，界面舒展）

// y 映射（相对绘图区高度）：无效值 → NaN 顶点（绘制时断开线段）；有限值钳到纵轴范围
float yFor (double valueLufs, float plotHeight, float axisMinLufs)
{
    if (! (valueLufs > -99.0))
        return std::numeric_limits<float>::quiet_NaN();
    const double clamped = std::clamp (valueLufs, (double) axisMinLufs, (double) kAxisMaxLufs);
    const double norm = (clamped - (double) axisMinLufs) / ((double) kAxisMaxLufs - (double) axisMinLufs);
    return (float) ((1.0 - norm) * (double) plotHeight); // 下限在底、0 在顶
}

void buildPath (juce::Path& path, const std::vector<juce::Point<float>>& points)
{
    path.clear();
    bool penUp = true;
    for (const auto& point : points)
    {
        if (std::isnan (point.getY()))
        {
            penUp = true;
            continue;
        }
        if (penUp)
        {
            path.startNewSubPath (point);
            penUp = false;
        }
        else
        {
            path.lineTo (point);
        }
    }
}

void buildPath (juce::Path& path, const std::vector<juce::Point<float>>& points,
                const std::vector<bool>& valid)
{
    path.clear();
    bool penUp = true;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        if (! valid[i] || std::isnan (points[i].getY()))
        {
            penUp = true;
            continue;
        }
        if (penUp)
        {
            path.startNewSubPath (points[i]);
            penUp = false;
        }
        else
        {
            path.lineTo (points[i]);
        }
    }
}
} // namespace

HistoryGraph::HistoryGraph (const castmeter::core::HistoryBuffer& historyBuffer)
    : buffer (historyBuffer)
{
    setOpaque (true);
    // 预分配按抽稀后的顶点上限：plotWidth×2，最宽 1920 窗口下约 3800，取 4096。
    // （旧代码按 kMaxPoints=18000 预分配，是实际用量的约 5 倍）
    const std::size_t capacity = 4096;
    mPoints.reserve (capacity);
    sPoints.reserve (capacity);
    lPoints.reserve (capacity);
    rPoints.reserve (capacity);
}

void HistoryGraph::refresh (double targetLufsValue, bool showMomentaryShortTerm)
{
    // 变化 guard：无新数据且目标/视图未变时跳过重建与重绘
    // （数据 10Hz 更新，Timer 30Hz；尺寸变化走 resized() 自行重建）
    const auto version = buffer.dataVersion();
    if (version == lastDataVersion
        && juce::exactlyEqual (targetLufsValue, targetValue)
        && showMomentaryShortTerm == showMS)
        return;
    lastDataVersion = version;
    targetValue = targetLufsValue;
    showMS = showMomentaryShortTerm;
    rebuildPoints();
    repaint();
}

void HistoryGraph::setMinLufs (float minLufsValue) noexcept
{
    const float clamped = std::clamp (minLufsValue, -70.0f, -40.0f);
    if (! juce::exactlyEqual (clamped, axisMinLufs))
    {
        axisMinLufs = clamped;
        rebuildPoints();
        repaint();
    }
}

void HistoryGraph::setDisplaySeconds (double seconds)
{
    seconds = std::clamp (seconds, 10.0, 1800.0);
    if (! juce::exactlyEqual (seconds, displaySeconds))
    {
        displaySeconds = seconds;
        rebuildPoints();
        repaint();
    }
}

void HistoryGraph::rebuildPoints()
{
    const int count = buffer.size();
    // 显示范围独立于缓冲保留时长（默认 1 分钟， 时间范围选项）
    const int rangePoints = std::max (1, (int) std::llround (displaySeconds * 10.0)); // 100ms/点
    const int visible = std::min (count, rangePoints);
    const float width = (float) getWidth();
    const float height = (float) getHeight() - 2.0f * kEdgeInsetY;

    // 绘图区左边界：刻度列（面内边距 + 轴宽），曲线不越过刻度列
    const float plotLeft = kEdgeInsetX + kAxisWidth;
    const float plotWidth = std::max (1.0f, width - plotLeft);

    // 按可见宽度抽稀（每 2px 一个顶点足够平滑），最新点始终保留
    const int maxVertices = std::max (64, (int) plotWidth * 2);
    const int stride = std::max (1, visible / maxVertices);

    mPoints.clear(); sPoints.clear(); lPoints.clear(); rPoints.clear();
    lValid.clear(); rValid.clear();
    const int firstIndex = count - visible;
    for (int k = 0; k < visible; k += stride)
    {
        const int index = firstIndex + k;
        const double agePoints = (double) (visible - 1 - k); // 距最新的点数
        const float x = plotLeft + (float) ((1.0 - agePoints / (double) rangePoints) * (double) plotWidth);
        const float m = buffer.momentaryAt (index);
        const float s = buffer.shortTermAt (index);
        const float l = buffer.channelPeakAt (index, 0);
        const float r = buffer.channelPeakAt (index, 1);
        mPoints.push_back ({ x, kEdgeInsetY + yFor (m, height, axisMinLufs) });
        sPoints.push_back ({ x, kEdgeInsetY + yFor (s, height, axisMinLufs) });
        lPoints.push_back ({ x, kEdgeInsetY + yFor (l, height, axisMinLufs) });
        rPoints.push_back ({ x, kEdgeInsetY + yFor (r, height, axisMinLufs) });
        lValid.push_back (l > -99.0f);
        rValid.push_back (r > -99.0f);
    }
    if (visible > 0 && (visible - 1) % stride != 0) // 保证最新点在右缘
    {
        const int index = count - 1;
        const float l = buffer.channelPeakAt (index, 0);
        const float r = buffer.channelPeakAt (index, 1);
        const float x = plotLeft + plotWidth;
        mPoints.push_back ({ x, kEdgeInsetY + yFor (buffer.momentaryAt (index), height, axisMinLufs) });
        sPoints.push_back ({ x, kEdgeInsetY + yFor (buffer.shortTermAt (index), height, axisMinLufs) });
        lPoints.push_back ({ x, kEdgeInsetY + yFor (l, height, axisMinLufs) });
        rPoints.push_back ({ x, kEdgeInsetY + yFor (r, height, axisMinLufs) });
        lValid.push_back (l > -99.0f);
        rValid.push_back (r > -99.0f);
    }
}

void HistoryGraph::paint (juce::Graphics& g)
{
    g.fillAll (palette.panel);

    const auto bounds = getLocalBounds().toFloat().reduced (kEdgeInsetX, kEdgeInsetY);
    const float height = bounds.getHeight();

    const auto yOf = [height, this] (float lufs)
    {
        const double norm = ((double) lufs - (double) axisMinLufs)
                            / ((double) kAxisMaxLufs - (double) axisMinLufs);
        return (float) ((1.0 - norm) * (double) height);
    };

    // 横向网格与左侧刻度
    g.setFont (juce::FontOptions (10.0f));
    for (int gridLufs = 0; gridLufs >= (int) axisMinLufs; gridLufs -= 10)
    {
        const float y = std::clamp (yOf ((float) gridLufs),
                                    bounds.getY() + 8.0f, bounds.getBottom() - 8.0f);
        g.setColour (palette.gridLine);
        g.drawHorizontalLine ((int) y, bounds.getX() + kAxisWidth, bounds.getRight());
        g.setColour (palette.textDisabled);
        g.drawText (juce::String (gridLufs), (int) bounds.getX() + 2, (int) y - 8,
                    26, 16, juce::Justification::centredRight);
    }

    if (showMS)
    {
        // M/S 视图：目标线与 ±1 LU 色带 + M（灰）/ S（白）响度曲线
        const float bandTop = yOf ((float) (targetValue + 1.0));
        const float bandBottom = yOf ((float) (targetValue - 1.0));
        g.setColour (palette.targetBand);
        g.fillRect (bounds.getX() + kAxisWidth, bandTop,
                    bounds.getWidth() - kAxisWidth, bandBottom - bandTop);
        const float targetY = yOf ((float) targetValue);
        g.setColour (palette.targetLine);
        g.drawHorizontalLine ((int) targetY, bounds.getX() + kAxisWidth, bounds.getRight());

        juce::Path mPath, sPath;
        buildPath (mPath, mPoints);
        buildPath (sPath, sPoints);
        g.setColour (palette.textSecondary);
        g.strokePath (mPath, juce::PathStrokeType (1.5f));
        g.setColour (palette.seriesS);
        g.strokePath (sPath, juce::PathStrokeType (1.5f));
    }
    else
    {
        // L/R 视图：响度目标参考线（虚线琥珀色。峰值 dBFS 与目标 LUFS 量纲不同，仅作位置参考）
        if (targetValue >= (double) axisMinLufs && targetValue <= (double) kAxisMaxLufs)
        {
            const float targetY = yOf ((float) targetValue);
            g.setColour (palette.targetLine.withAlpha (0.85f));
            for (float x = bounds.getX() + kAxisWidth; x < bounds.getRight(); x += 12.0f)
                g.drawHorizontalLine ((int) targetY, x, std::min (x + 6.0f, bounds.getRight()));
        }

        // 立体声声道峰值曲线
        juce::Path lPath, rPath;
        buildPath (lPath, lPoints, lValid);
        buildPath (rPath, rPoints, rValid);
        g.setColour (palette.seriesL);
        g.strokePath (lPath, juce::PathStrokeType (1.5f));
        g.setColour (palette.seriesR);
        g.strokePath (rPath, juce::PathStrokeType (1.5f));
    }

    // 图例：底部左侧（远离顶部 0 刻度线与数据，避免影响可读性）
    g.setFont (juce::FontOptions (11.0f));
    const int legendY = (int) bounds.getBottom() - 20;
    if (showMS)
    {
        g.setColour (palette.textSecondary);
        g.drawText ("M", (int) bounds.getX() + kAxisWidth + 4, legendY, 16, 16,
                    juce::Justification::centredLeft);
        g.setColour (palette.seriesS);
        g.drawText ("S", (int) bounds.getX() + kAxisWidth + 20, legendY, 16, 16,
                    juce::Justification::centredLeft);
    }
    else
    {
        g.setColour (palette.seriesL);
        g.drawText ("L", (int) bounds.getX() + kAxisWidth + 4, legendY, 16, 16,
                    juce::Justification::centredLeft);
        g.setColour (palette.seriesR);
        g.drawText ("R", (int) bounds.getX() + kAxisWidth + 20, legendY, 16, 16,
                    juce::Justification::centredLeft);
    }
}

void HistoryGraph::resized()
{
    // 尺寸变化：顶点几何全部失效，直接重建（不与 refresh 的数据代号 guard 关联）
    rebuildPoints();
    repaint();
}

void HistoryGraph::mouseMove (const juce::MouseEvent& event)
{
    const int count = buffer.size();
    if (count <= 0)
    {
        setTooltip ({});
        return;
    }

    const int rangePoints = std::max (1, (int) std::llround (displaySeconds * 10.0));
    const float plotLeft = kEdgeInsetX + kAxisWidth;
    const float plotWidth = std::max (1.0f, (float) getWidth() - 2.0f * kEdgeInsetX - kAxisWidth);

    // x → 距最新的点数 → 索引
    const double agePoints = std::clamp ((double) (event.position.x - plotLeft) / plotWidth
                                             * (double) rangePoints,
                                         0.0, (double) rangePoints);
    const int index = std::clamp (count - 1 - (int) std::llround (agePoints), 0, count - 1);

    const float m = buffer.momentaryAt (index);
    const float s = buffer.shortTermAt (index);
    const float l = buffer.channelPeakAt (index, 0);
    const float r = buffer.channelPeakAt (index, 1);

    auto fmt = [] (float v)
    { return v > -99.0f ? juce::String (v, 1) : juce::String::fromUTF8 (u8"--"); };

    const double ageSeconds = (double) (count - 1 - index) * 0.1;
    const auto strings = getStrings (englishLabels);
    setTooltip (juce::String::fromUTF8 (strings.at) + " -" + juce::String (ageSeconds, 1)
                + juce::String::fromUTF8 (strings.secondsSuffix) + ": "
                + "L " + fmt (l) + " / R " + fmt (r)
                + " \u00b7 M " + fmt (m) + " / S " + fmt (s));
}

void HistoryGraph::mouseExit (const juce::MouseEvent&)
{
    setTooltip ({});
}
}
