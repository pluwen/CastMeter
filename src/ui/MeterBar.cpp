#include "MeterBar.h"

#include <cmath>

namespace castmeter::ui
{
namespace
{
constexpr float kMaxLufs = 0.0f;
constexpr int   kScaleTicks[] = { -5, -10, -15, -20, -25, -30, -40, -50 };
constexpr float kAxisLabelWidth = 18.0f;
}

MeterBar::MeterBar()
{
    setOpaque (true);
}

void MeterBar::setMinLufs (float minLufsValue) noexcept
{
    const float clamped = std::clamp (minLufsValue, -70.0f, -40.0f);
    if (! juce::exactlyEqual (clamped, minLufs))
    {
        minLufs = clamped;
        repaint();
    }
}

void MeterBar::setValues (double momentaryLufs, double shortTermLufs, double targetLufsValue)
{
    if (! juce::exactlyEqual (momentaryLufs, momentaryValue)
        || ! juce::exactlyEqual (shortTermLufs, shortTermValue)
        || ! juce::exactlyEqual (targetLufsValue, targetValue))
    {
        momentaryValue = momentaryLufs;
        shortTermValue = shortTermLufs;
        targetValue = targetLufsValue;
        repaint();
    }
}

void MeterBar::paint (juce::Graphics& g)
{
    g.fillAll (palette.panel);

    auto bounds = getLocalBounds().toFloat().reduced (8.0f, 4.0f);
    const float topStrip = 18.0f;
    const float bottomStrip = 14.0f;
    const float barTop = bounds.getY() + topStrip;
    const float barBottom = bounds.getBottom() - bottomStrip;
    const float barHeight = barBottom - barTop;

    const float barWidth = std::min (26.0f, (bounds.getWidth() - kAxisLabelWidth - 12.0f) / 2.0f);
    const float mBarX = bounds.getX() + kAxisLabelWidth;
    const float sBarX = mBarX + barWidth + 8.0f;

    // 刻度：左侧轴列标注 + 横向刻度线
    g.setFont (juce::FontOptions (9.0f));
    for (const int tick : kScaleTicks)
    {
        const double norm = ((double) tick - (double) minLufs) / ((double) kMaxLufs - (double) minLufs);
        if (norm < 0.0 || norm > 1.0)
            continue;
        const float y = barTop + (float) ((1.0 - norm) * (double) barHeight);
        g.setColour (palette.textDisabled);
        g.drawText (juce::String (tick), (int) bounds.getX(), (int) y - 7,
                    (int) kAxisLabelWidth - 2, 14, juce::Justification::centredRight);
        g.setColour (palette.gridLine.withAlpha (0.55f));
        g.drawHorizontalLine ((int) y, mBarX, sBarX + barWidth);
    }
    if (minLufs <= -59.9f)
    {
        const float y = barBottom - 1.0f;
        g.setColour (palette.textDisabled);
        g.drawText ("-60", (int) bounds.getX(), (int) y - 7,
                    (int) kAxisLabelWidth - 2, 14, juce::Justification::centredRight);
    }

    // 目标线：贯穿两根条形，醒目
    if (targetValue >= (double) minLufs && targetValue <= (double) kMaxLufs)
    {
        const double targetNorm = (targetValue - (double) minLufs) / ((double) kMaxLufs - (double) minLufs);
        const float targetY = barTop + (float) ((1.0 - targetNorm) * (double) barHeight);
        g.setColour (palette.targetLine);
        g.drawHorizontalLine ((int) targetY, mBarX, sBarX + barWidth);
    }

    drawOneBar (g, mBarX, barWidth, barTop, barBottom, momentaryValue);
    drawOneBar (g, sBarX, barWidth, barTop, barBottom, shortTermValue);

    // 顶部数值小字
    g.setFont (juce::FontOptions (10.0f));
    auto drawValue = [bounds, topStrip] (juce::Graphics& graphics, float barX, float barWidth,
                                         const Palette& pal, double valueLufs)
    {
        const bool valid = valueLufs > -99.0;
        graphics.setColour (valid ? pal.textPrimary : pal.textDisabled);
        graphics.drawText (valid ? juce::String ((float) valueLufs, 1) : juce::String::fromUTF8 (u8"--"),
                           (int) (barX + barWidth / 2.0f - 22.0f), (int) bounds.getY(),
                           44, (int) topStrip, juce::Justification::centred);
    };
    drawValue (g, mBarX, barWidth, palette, momentaryValue);
    drawValue (g, sBarX, barWidth, palette, shortTermValue);

    // 底部 M/S 标注
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (palette.textSecondary);
    g.drawText ("M", (int) mBarX, (int) barBottom, (int) barWidth, (int) bottomStrip,
                juce::Justification::centred);
    g.drawText ("S", (int) sBarX, (int) barBottom, (int) barWidth, (int) bottomStrip,
                juce::Justification::centred);
}

void MeterBar::drawOneBar (juce::Graphics& g, float barX, float barWidth,
                           float top, float bottom, double valueLufs) const
{
    const float height = bottom - top;
    juce::Rectangle<float> track (barX, top, barWidth, height);

    g.setColour (palette.track);
    g.fillRoundedRectangle (track, 2.0f);

    if (valueLufs > -99.0)
    {
        const double clamped = std::clamp (valueLufs, (double) minLufs, (double) kMaxLufs);
        const double norm = (clamped - (double) minLufs) / ((double) kMaxLufs - (double) minLufs);
        auto fill = juce::Rectangle<float> (barX, bottom - (float) (norm * (double) height),
                                            barWidth, (float) (norm * (double) height));
        // 条形颜色按目标偏差分带
        g.setColour (bandColour (palette, classifyLoudness (valueLufs, targetValue)));
        g.fillRoundedRectangle (fill, 2.0f);
    }
}
}
