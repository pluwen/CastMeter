#include "NumericPanel.h"

#include <cmath>
#include <limits>

#include "Strings.h"

namespace castmeter::ui
{
namespace
{
constexpr const char* kUnits[NumericPanel::kRowCount] =
    { "LU", "LU", "LU", "dBTP", "dBFS", "dB" };
constexpr int kColumns = 3;
constexpr int kRows = 2;
constexpr float kColumnGutter = 14.0f; // 列间标准间隔，避免名称与数值糊在一起
}

NumericPanel::NumericPanel()
{
    setOpaque (true);
    for (int i = 0; i < kRowCount; ++i)
    {
        values[i] = -std::numeric_limits<double>::infinity();
        valid[i] = false;
    }
}

void NumericPanel::setLanguage (bool english) noexcept
{
    if (english != englishLabels)
    {
        englishLabels = english;
        repaint();
    }
}

void NumericPanel::setShowRows (bool showPsr, bool showCrest) noexcept
{
    if (showPsr != showPsrRow || showCrest != showCrestRow)
    {
        showPsrRow = showPsr;
        showCrestRow = showCrest;
        repaint();
    }
}

void NumericPanel::setValues (double lraLufs, double plrDb, double psrDb,
                              double truePeakMaxDbtp, double samplePeakDbfs, double crestDb)
{
    const double next[kRowCount] = { lraLufs, plrDb, psrDb, truePeakMaxDbtp,
                                     samplePeakDbfs, crestDb };
    bool changed = false;
    for (int i = 0; i < kRowCount; ++i)
    {
        valid[i] = std::isfinite (next[i]) && next[i] > -99.0;
        if (! juce::exactlyEqual (next[i], values[i]))
        {
            values[i] = next[i];
            changed = true;
        }
    }
    if (changed)
        repaint();
}

void NumericPanel::paint (juce::Graphics& g)
{
    g.fillAll (palette.panel);

    auto bounds = getLocalBounds().toFloat().reduced (8.0f, 5.0f);
    // 3 列 × 2 行：上排 LRA/PLR/PSR（动态），下排 TP/SP/Crest（峰值统计）；列间留标准间隔
    const float cellWidth = (bounds.getWidth() - (float) (kColumns - 1) * kColumnGutter)
                            / (float) kColumns;
    const float cellHeight = bounds.getHeight() / (float) kRows;

    const auto strings = getStrings (englishLabels);
    const char* kLabels[kRowCount] = { strings.lra, strings.plr, strings.psr,
                                       strings.truePeak, strings.samplePeak, strings.crest };

    auto drawCell = [&] (int valueIndex, int column, int row)
    {
        const float x = bounds.getX() + column * (cellWidth + kColumnGutter);
        const float y = bounds.getY() + row * cellHeight;
        const float width = cellWidth;

        g.setColour (palette.textSecondary);
        // 界面汉字字号最小 13px；英文可小一点（最低 10px）
        g.setFont (juce::FontOptions (englishLabels ? 10.5f : 13.0f));
        g.drawText (juce::String::fromUTF8 (kLabels[valueIndex]), (int) x, (int) y,
                    88, (int) cellHeight, juce::Justification::centredLeft);

        const bool showUnit = valid[valueIndex];
        const float valueWidth = width - 88.0f - (showUnit ? 34.0f : 2.0f);
        g.setColour (valid[valueIndex] ? palette.textPrimary : palette.textDisabled);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (valid[valueIndex] ? juce::String ((float) values[valueIndex], 1)
                                      : juce::String::fromUTF8 (u8"--"),
                    (int) (x + 88.0f), (int) y, (int) valueWidth, (int) cellHeight,
                    juce::Justification::centredRight);

        if (showUnit)
        {
            g.setColour (palette.textDisabled);
            g.drawText (kUnits[valueIndex], (int) (x + width - 34.0f), (int) y,
                        34, (int) cellHeight, juce::Justification::centredRight);
        }
    };

    drawCell (kLra, 0, 0);
    drawCell (kPlr, 1, 0);
    if (showPsrRow)
        drawCell (kPsr, 2, 0);
    drawCell (kTruePeak, 0, 1);
    drawCell (kSamplePeak, 1, 1);
    if (showCrestRow)
        drawCell (kCrest, 2, 1);

    // 列分隔线（轻量区分三组）
    g.setColour (palette.gridLine.withAlpha (0.5f));
    for (int column = 1; column < kColumns; ++column)
    {
        const float x = bounds.getX() + column * (cellWidth + kColumnGutter) - kColumnGutter / 2.0f;
        g.drawVerticalLine ((int) x, bounds.getY(), bounds.getBottom());
    }
}
}
