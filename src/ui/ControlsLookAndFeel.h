#pragma once

// 控件主题（LookAndFeel_V4 子类）：扁平风格，色板由主题参数驱动。
// 覆盖按钮 / 下拉框（含弹出菜单）/ 开关（胶囊样式）的绘制。

#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"

namespace castmeter::ui
{
class ControlsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void setPalette (const Palette& newPalette) noexcept { palette = newPalette; }

    // 独立应用窗口标题栏：暗色底、浅色居中标题（默认实现为浅灰底黑字，与主题不符）
    void drawDocumentWindowTitleBar (juce::DocumentWindow& window, juce::Graphics& g,
                                     int width, int height, int, int,
                                     const juce::Image*, bool) override
    {
        juce::ignoreUnused (window);
        g.fillAll (juce::Colour (palette.track));
        g.setColour (juce::Colour (palette.border));
        g.drawHorizontalLine (height - 1, 0.0f, (float) width);
        g.setColour (juce::Colour (palette.textPrimary));
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        g.drawText (window.getTitle(), 0, 0, width, height, juce::Justification::centred);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                               bool highlighted, bool down) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        auto fill = juce::Colour (palette.track);
        if (down)          fill = fill.brighter (0.06f);
        else if (highlighted) fill = fill.brighter (0.12f);
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 4.0f);
        g.setColour (juce::Colour (palette.border));
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool) override
    {
        // 独立应用标题栏的 "Options" 按钮文案来自 JUCE 非 TRANS 字面量，此处映射为中文
        auto text = button.getButtonText();
        if (text == "Options")
            text = juce::String::fromUTF8 (u8"选项");

        g.setColour (juce::Colour (palette.textPrimary));
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        g.drawText (text, button.getLocalBounds(), juce::Justification::centred);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override
    { return juce::Font (juce::FontOptions (13.0f)); }

    void drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                       int, int, int, int, juce::ComboBox& box) override
    {
        juce::Rectangle<float> bounds (0.0f, 0.0f, (float) width, (float) height);
        auto fill = juce::Colour (palette.track);
        if (isButtonDown)          fill = fill.brighter (0.06f);
        else if (box.isMouseOver()) fill = fill.brighter (0.12f);
        g.setColour (fill);
        g.fillRoundedRectangle (bounds.reduced (0.5f), 4.0f);
        g.setColour (juce::Colour (palette.border));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);

        juce::Path arrow;
        const float cx = bounds.getRight() - 14.0f;
        const float cy = bounds.getCentreY();
        arrow.addTriangle (cx - 4.0f, cy - 2.5f, cx + 4.0f, cy - 2.5f, cx, cy + 2.5f);
        g.setColour (juce::Colour (palette.textSecondary));
        g.fillPath (arrow);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override
    { return juce::Font (juce::FontOptions (13.0f)); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (10, 0, box.getWidth() - 40, box.getHeight());
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centredLeft);
        label.setColour (juce::Label::textColourId, juce::Colour (palette.textPrimary));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool highlighted, bool down) override
    {
        auto bounds = button.getLocalBounds().toFloat();
        const float switchH = 16.0f;
        auto switchBounds = bounds.withHeight (switchH).withWidth (30.0f)
                                .withY (bounds.getCentreY() - switchH / 2.0f);
        const bool on = button.getToggleState();
        auto trackFill = on ? juce::Colour (palette.seriesL) : juce::Colour (palette.track);
        if (down)          trackFill = trackFill.brighter (0.06f);
        else if (highlighted) trackFill = trackFill.brighter (0.12f);
        g.setColour (trackFill);
        g.fillRoundedRectangle (switchBounds, switchH / 2.0f);

        const float knob = switchH - 4.0f;
        const float knobX = on ? switchBounds.getRight() - knob - 2.0f
                               : switchBounds.getX() + 2.0f;
        g.setColour (juce::Colour (palette.textPrimary));
        g.fillEllipse (knobX, switchBounds.getCentreY() - knob / 2.0f, knob, knob);

        g.setColour (on ? juce::Colour (palette.textPrimary) : juce::Colour (palette.textSecondary));
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText (button.getButtonText(),
                    juce::Rectangle<float> (switchBounds.getRight() + 6.0f, bounds.getY(),
                                            bounds.getWidth() - switchBounds.getRight() - 6.0f,
                                            bounds.getHeight()),
                    juce::Justification::centredLeft);
    }

    void drawPopupMenuBackgroundWithOptions (juce::Graphics& g, int width, int height,
                                             const juce::PopupMenu::Options&) override
    {
        g.fillAll (juce::Colour (palette.panel));
        g.setColour (juce::Colour (palette.border));
        g.drawRect (0, 0, width, height);
    }

    juce::Font getPopupMenuFont() override
    { return juce::Font (juce::FontOptions (13.0f)); }

    void getIdealPopupMenuItemSize (const juce::String&, bool isSeparator,
                                    int standardMenuItemHeight, int& idealWidth, int& idealHeight) override
    {
        // 显式声明条目尺寸：保证高度计算与点击判定一致（否则可能出现点选相邻项的错位）
        if (isSeparator)
        {
            idealWidth = standardMenuItemHeight * 4;
            idealHeight = 8;
            return;
        }
        idealWidth = standardMenuItemHeight * 8;
        idealHeight = standardMenuItemHeight;
    }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted, bool isTicked,
                            bool, const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable*, const juce::Colour*) override
    {
        if (isSeparator)
        {
            g.setColour (juce::Colour (palette.gridLine));
            g.drawHorizontalLine (area.getCentreY(), (float) area.getX(), (float) area.getRight());
            return;
        }

        if (isHighlighted && isActive)
        {
            g.setColour (juce::Colour (0xff232834));
            g.fillRect (area);
        }

        auto textArea = area.toFloat().reduced (12.0f, 0.0f);
        g.setColour (isActive ? juce::Colour (palette.textPrimary) : juce::Colour (palette.textDisabled));
        g.setFont (juce::Font (juce::FontOptions (13.0f)));

        if (isTicked)
        {
            g.fillEllipse (textArea.getX(), textArea.getCentreY() - 2.5f, 5.0f, 5.0f);
            textArea.removeFromLeft (14.0f);
        }

        // 文字占满整行（本项目菜单无快捷键列，右侧不再预留半行宽度）
        g.drawText (text, textArea, juce::Justification::centredLeft);
    }

private:
    Palette palette { getPalette (false) };
};
}
