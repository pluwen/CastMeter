#pragma once

// Standalone 首次启动引导页。
// 仅 Standalone 显示（PluginHostType().isStandalone 门控在编辑器），
// 引导内容：选择设备 → 虚拟声卡路由 → 输出静音说明；「开始使用」关闭且不再显示
// （guideDismissed 状态随插件状态持久化）。

#include <juce_gui_basics/juce_gui_basics.h>

#include "Strings.h"
#include "Theme.h"

namespace castmeter::ui
{
class GuideOverlay : public juce::Component
{
public:
    explicit GuideOverlay (std::function<void()> onDismiss)
        : dismiss (std::move (onDismiss))
    {
        startButton.onClick = [this] { if (dismiss != nullptr) dismiss(); };
        addAndMakeVisible (startButton);
        setOpaque (true);
    }

    void setLanguage (const UiStrings& newStrings)
    {
        strings = newStrings;
        startButton.setButtonText (juce::String::fromUTF8 (strings.guideStart));
        repaint();
    }

    void setPalette (const Palette& newPalette)
    {
        palette = newPalette;
        startButton.setColour (juce::TextButton::buttonColourId, palette.panel);
        startButton.setColour (juce::TextButton::textColourOffId, palette.textPrimary);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (palette.background);

        auto bounds = getLocalBounds().reduced (48);
        auto titleRow = bounds.removeFromTop (48);
        g.setColour (palette.textPrimary);
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 (strings.guideTitle), titleRow,
                    juce::Justification::centredLeft);

        bounds.removeFromTop (12);
        g.setColour (palette.textSecondary);
        g.setFont (juce::FontOptions (15.0f));
        for (const char* line : { strings.guideLine1, strings.guideLine2, strings.guideLine3 })
        {
            const auto row = bounds.removeFromTop (56);
            g.drawFittedText (juce::String::fromUTF8 (line), row,
                              juce::Justification::centredLeft, 3, 0.8f);
            bounds.removeFromTop (4);
        }
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        startButton.setBounds (bounds.removeFromBottom (76).withSizeKeepingCentre (150, 36));
    }

private:
    UiStrings strings { getStrings (false) };
    Palette palette { getPalette (false) };
    juce::TextButton startButton;
    std::function<void()> dismiss;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GuideOverlay)
};
}
