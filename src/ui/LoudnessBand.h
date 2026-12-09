#pragma once

// 响度分带：纯逻辑、无 JUCE 依赖，可单元测试。
// 低于目标（偏安静）= BelowTarget（蓝）；目标附近 = OnTarget（绿）；
// 偏高 = AboveTarget（黄）；严重超标 = Severe（红）。
// 默认带宽：目标 ±1 LU 内为达标，+1~+3 LU 偏高，>+3 LU 严重（开放设置调整）。

namespace castmeter::ui
{
enum class LoudnessBand { Invalid, BelowTarget, OnTarget, AboveTarget, Severe };

inline LoudnessBand classifyLoudness (double valueLufs, double targetLufs) noexcept
{
    if (! (valueLufs > -99.0)) // 无效值（-INF/NaN/低于显示下限）一律 Invalid
        return LoudnessBand::Invalid;

    const double diff = valueLufs - targetLufs;
    if (diff < -1.0)  return LoudnessBand::BelowTarget;
    if (diff <= 1.0)  return LoudnessBand::OnTarget;
    if (diff <= 3.0)  return LoudnessBand::AboveTarget;
    return LoudnessBand::Severe;
}

/** 电平表分带（L/R 声道峰值，dBFS， 配套）：
    < -12 偏安静（蓝）；-12~-6 正常（绿）；-6~-1 偏热（黄）；
    > -1 超过 -1 dBTP 风险线（红）。 */
inline LoudnessBand classifyPeakLevel (double peakDbfs) noexcept
{
    if (! (peakDbfs > -99.0))
        return LoudnessBand::Invalid;
    if (peakDbfs > -1.0)  return LoudnessBand::Severe;
    if (peakDbfs > -6.0)  return LoudnessBand::AboveTarget;
    if (peakDbfs >= -12.0) return LoudnessBand::OnTarget;
    return LoudnessBand::BelowTarget;
}
}
