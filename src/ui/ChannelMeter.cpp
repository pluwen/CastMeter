#include "ChannelMeter.h"

#include <cmath>

namespace castmeter::ui
{
namespace
{
constexpr float kMaxDbfs = 0.0f;
constexpr int   kScaleTicks[] = { -5, -10, -15, -20, -25, -30, -40, -50 };
constexpr float kClipRiskDbfs = -1.0f; // -1 dBTP 风险线
constexpr float kAxisLabelWidth = 18.0f;
}

ChannelMeter::ChannelMeter()
{
    setOpaque (true);
}

void ChannelMeter::setTarget (double targetLufsValue) noexcept
{
    if (! juce::exactlyEqual (targetLufsValue, targetValue))
    {
        targetValue = targetLufsValue;
        repaint();
    }
}

void ChannelMeter::setMinDbfs (float minDbfsValue) noexcept
{
    const float clamped = std::clamp (minDbfsValue, -70.0f, -40.0f);
    if (! juce::exactlyEqual (clamped, minDbfs))
    {
        minDbfs = clamped;
        repaint();
    }
}

void ChannelMeter::setValues (double peakDbfsLeft, double peakDbfsRight)
{
    if (! juce::exactlyEqual (peakDbfsLeft, leftPeak)
        || ! juce::exactlyEqual (peakDbfsRight, rightPeak))
    {
        leftPeak = peakDbfsLeft;
        rightPeak = peakDbfsRight;
        repaint();
    }
}

void ChannelMeter::paint (juce::Graphics& g)
{
    g.fillAll (palette.panel);

    auto bounds = getLocalBounds().toFloat().reduced (8.0f, 4.0f);
    const float topStrip = 18.0f;    // 数值小字
    const float bottomStrip = 14.0f; // L/R 标注
    const float barTop = bounds.getY() + topStrip;
    const float barBottom = bounds.getBottom() - bottomStrip;
    const float barHeight = barBottom - barTop;

    const float barWidth = std::min (26.0f, (bounds.getWidth() - kAxisLabelWidth - 12.0f) / 2.0f);
    const float lBarX = bounds.getX() + kAxisLabelWidth;
    const float rBarX = lBarX + barWidth + 8.0f;

    // 刻度：左侧轴列标注 + 横向刻度线
    g.setFont (juce::FontOptions (9.0f));
    for (const int tick : kScaleTicks)
    {
        const double norm = ((double) tick - (double) minDbfs) / ((double) kMaxDbfs - (double) minDbfs);
        if (norm < 0.0 || norm > 1.0)
            continue;
        const float y = barTop + (float) ((1.0 - norm) * (double) barHeight);
        g.setColour (palette.textDisabled);
        g.drawText (juce::String (tick), (int) bounds.getX(), (int) y - 7,
                    (int) kAxisLabelWidth - 2, 14, juce::Justification::centredRight);
        g.setColour (palette.gridLine.withAlpha (0.55f));
        g.drawHorizontalLine ((int) y, lBarX, rBarX + barWidth);
    }
    if (minDbfs <= -59.9f) // -60 量程档追加刻度
    {
        const float y = barBottom - 1.0f;
        g.setColour (palette.textDisabled);
        g.drawText ("-60", (int) bounds.getX(), (int) y - 7,
                    (int) kAxisLabelWidth - 2, 14, juce::Justification::centredRight);
    }

    // 响度目标参考线（虚线琥珀色）：峰值 dBFS 与目标 LUFS 量纲不同，仅作位置参考
    if (targetValue >= (double) minDbfs && targetValue <= kMaxDbfs)
    {
        const double targetNorm = (targetValue - (double) minDbfs) / ((double) kMaxDbfs - (double) minDbfs);
        const float targetY = barTop + (float) ((1.0 - targetNorm) * (double) barHeight);
        g.setColour (palette.targetLine);
        const float lineEnd = rBarX + barWidth;
        for (float x = lBarX; x < lineEnd; x += 10.0f)
            g.drawHorizontalLine ((int) targetY, x, std::min (x + 5.0f, lineEnd));
    }

    // -1 dBTP 风险线（红）
    const double clipNorm = ((double) kClipRiskDbfs - (double) minDbfs) / ((double) kMaxDbfs - (double) minDbfs);
    const float clipY = barTop + (float) ((1.0 - clipNorm) * (double) barHeight);
    g.setColour (palette.clipRisk);
    g.drawHorizontalLine ((int) clipY, lBarX, rBarX + barWidth);

    drawOneBar (g, lBarX, barWidth, barTop, barBottom, "L", leftPeak);
    drawOneBar (g, rBarX, barWidth, barTop, barBottom, "R", rightPeak);

    // 顶部数值小字（按条形列居中，允许略微超出条宽）
    g.setFont (juce::FontOptions (10.0f));
    auto drawValue = [bounds, topStrip] (juce::Graphics& graphics, float barX, float barWidth,
                                         const Palette& pal, double peakDbfs)
    {
        const bool valid = peakDbfs > -99.0;
        graphics.setColour (valid ? pal.textPrimary : pal.textDisabled);
        graphics.drawText (valid ? juce::String ((float) peakDbfs, 1) : juce::String::fromUTF8 (u8"--"),
                           (int) (barX + barWidth / 2.0f - 22.0f), (int) bounds.getY(),
                           44, (int) topStrip, juce::Justification::centred);
    };
    drawValue (g, lBarX, barWidth, palette, leftPeak);
    drawValue (g, rBarX, barWidth, palette, rightPeak);

    // 底部 L/R 标注
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (palette.textSecondary);
    g.drawText ("L", (int) lBarX, (int) barBottom, (int) barWidth, (int) bottomStrip,
                juce::Justification::centred);
    g.drawText ("R", (int) rBarX, (int) barBottom, (int) barWidth, (int) bottomStrip,
                juce::Justification::centred);
}

void ChannelMeter::drawOneBar (juce::Graphics& g, float barX, float barWidth,
                               float top, float bottom, const char*, double peakDbfs) const
{
    const float height = bottom - top;
    juce::Rectangle<float> track (barX, top, barWidth, height);

    g.setColour (palette.track);
    g.fillRoundedRectangle (track, 2.0f);

    if (peakDbfs > -99.0)
    {
        const double clamped = std::clamp (peakDbfs, (double) minDbfs, (double) kMaxDbfs);
        const double norm = (clamped - (double) minDbfs) / ((double) kMaxDbfs - (double) minDbfs);
        auto fill = juce::Rectangle<float> (barX, bottom - (float) (norm * (double) height),
                                            barWidth, (float) (norm * (double) height));
        g.setColour (bandColour (palette, classifyPeakLevel (peakDbfs)));
        g.fillRoundedRectangle (fill, 2.0f);
    }
}
}
