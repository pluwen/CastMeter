#pragma once

// 设置弹窗：低频设置集中于此（界面语言 / 主题 / 量程下限 / 数值行开关 / 播放自动重置；
// Standalone 另有输出静音开关与音频设备设置入口）。
// 与 GuideOverlay 同款：覆盖全窗口的模态层（半透明遮罩 + 居中面板），
// 「完成」按钮或点击面板外区域关闭。开关类参数经 APVTS ButtonAttachment 双向绑定，
// 下拉类走 Hooks 回调（文案随语言重建，见 relabel）。

#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "ControlsLookAndFeel.h"
#include "Strings.h"
#include "Theme.h"

namespace castmeter::ui
{
class SettingsOverlay : public juce::Component
{
public:
    /** 编辑器提供的参数写入 / 关闭回调。 */
    struct Hooks
    {
        std::function<void (int)> setLanguageIndex;   // 0=中文 1=English
        std::function<void (int)> setThemeIndex;      // 0=深色 1=浅色
        std::function<void (int)> setMeterFloorIndex; // 0=-50 LUFS 1=-60 LUFS
        std::function<void (int)> setPeakHoldIndex;   // 0=关 1=1s 2=2s 3=4s 4=常驻
        std::function<void()>     openAudioSettings;  // 仅 Standalone 提供
        std::function<void()>     close;              // 关闭弹窗
    };

    SettingsOverlay (juce::AudioProcessorValueTreeState& stateRef,
                     ControlsLookAndFeel& lnfRef,
                     bool standaloneBuild,
                     const UiStrings& initialStrings,
                     Hooks initialHooks)
        : state (stateRef), lnf (lnfRef), standalone (standaloneBuild), hooks (std::move (initialHooks))
    {
        langBox.setLookAndFeel (&lnf);
        themeBox.setLookAndFeel (&lnf);
        floorBox.setLookAndFeel (&lnf);
        peakHoldBox.setLookAndFeel (&lnf);
        psrToggle.setLookAndFeel (&lnf);
        crestToggle.setLookAndFeel (&lnf);
        resetPlayToggle.setLookAndFeel (&lnf);
        muteToggle.setLookAndFeel (&lnf);
        audioButton.setLookAndFeel (&lnf);
        doneButton.setLookAndFeel (&lnf);

        addAndMakeVisible (langBox);
        addAndMakeVisible (themeBox);
        addAndMakeVisible (floorBox);
        addAndMakeVisible (peakHoldBox);
        addAndMakeVisible (psrToggle);
        addAndMakeVisible (crestToggle);
        addAndMakeVisible (resetPlayToggle);
        if (standalone)
        {
            addAndMakeVisible (muteToggle);
            addAndMakeVisible (audioButton);
        }
        addAndMakeVisible (doneButton);

        // 开关类：经 attachment 双向绑定（参数持久化；编辑器 Timer 已消费对应原子镜像）
        psrAttach       = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, "showPsr", psrToggle);
        crestAttach     = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, "showCrest", crestToggle);
        resetPlayAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, "resetOnPlay", resetPlayToggle);
        if (standalone)
            muteAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, "standaloneMuteOutput", muteToggle);

        // 下拉类：文案随语言重建，走回调写参数
        langBox.onChange  = [this] { if (! rebuilding && hooks.setLanguageIndex != nullptr) hooks.setLanguageIndex (langBox.getSelectedItemIndex()); };
        themeBox.onChange = [this] { if (! rebuilding && hooks.setThemeIndex != nullptr) hooks.setThemeIndex (themeBox.getSelectedItemIndex()); };
        floorBox.onChange = [this] { if (! rebuilding && hooks.setMeterFloorIndex != nullptr) hooks.setMeterFloorIndex (floorBox.getSelectedItemIndex()); };
        peakHoldBox.onChange = [this] { if (! rebuilding && hooks.setPeakHoldIndex != nullptr) hooks.setPeakHoldIndex (peakHoldBox.getSelectedItemIndex()); };
        audioButton.onClick = [this] { if (hooks.openAudioSettings != nullptr) hooks.openAudioSettings(); };
        doneButton.onClick  = [this] { if (hooks.close != nullptr) hooks.close(); };

        setOpaque (false);
        relabel (initialStrings);
    }

    ~SettingsOverlay() override
    {
        // attachment 与 LNF 指针先于控件析构解除
        psrAttach.reset();
        crestAttach.reset();
        resetPlayAttach.reset();
        muteAttach.reset();
        langBox.setLookAndFeel (nullptr);
        themeBox.setLookAndFeel (nullptr);
        floorBox.setLookAndFeel (nullptr);
        peakHoldBox.setLookAndFeel (nullptr);
        psrToggle.setLookAndFeel (nullptr);
        crestToggle.setLookAndFeel (nullptr);
        resetPlayToggle.setLookAndFeel (nullptr);
        muteToggle.setLookAndFeel (nullptr);
        audioButton.setLookAndFeel (nullptr);
        doneButton.setLookAndFeel (nullptr);
    }

    void setPalette (const Palette& newPalette)
    {
        palette = newPalette;
        repaint();
    }

    /** 语言切换后重建文案（编辑器 applyLanguage 调用；下拉重建有 guard 防回调递归）。 */
    void relabel (const UiStrings& newStrings)
    {
        strings = newStrings;
        const juce::ScopedValueSetter<bool> guard (rebuilding, true);

        langBox.clear (juce::dontSendNotification);
        langBox.addItem (juce::String::fromUTF8 (u8"中文"), 1);
        langBox.addItem ("English", 2);
        langBox.setSelectedItemIndex (choiceIndexOf ("language"), juce::dontSendNotification);

        themeBox.clear (juce::dontSendNotification);
        themeBox.addItem (juce::String::fromUTF8 (strings.themeDark), 1);
        themeBox.addItem (juce::String::fromUTF8 (strings.themeLight), 2);
        themeBox.setSelectedItemIndex (choiceIndexOf ("theme"), juce::dontSendNotification);

        floorBox.clear (juce::dontSendNotification);
        floorBox.addItem ("-50 LUFS", 1);
        floorBox.addItem ("-60 LUFS", 2);
        floorBox.setSelectedItemIndex (choiceIndexOf ("meterRange"), juce::dontSendNotification);

        peakHoldBox.clear (juce::dontSendNotification);
        for (const char* choice : strings.peakHoldChoice)
            peakHoldBox.addItem (juce::String::fromUTF8 (choice), peakHoldBox.getNumItems() + 1);
        peakHoldBox.setSelectedItemIndex (choiceIndexOf ("peakHold"), juce::dontSendNotification);

        // 开关仅作胶囊样式（行标签由本组件绘制，文字留空）
        psrToggle.setButtonText ({});
        crestToggle.setButtonText ({});
        resetPlayToggle.setButtonText ({});
        muteToggle.setButtonText ({});

        audioButton.setButtonText (juce::String::fromUTF8 (strings.audioDevices));
        doneButton.setButtonText (juce::String::fromUTF8 (strings.done));

        rebuildRows();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        // 半透明遮罩：黑色系压暗背景，两种主题下都与面板拉开对比（浅色下白纱会与面板糊在一起）
        g.fillAll (juce::Colours::black.withAlpha (0.35f));

        const auto panel = panelBounds.toFloat();
        g.setColour (palette.panel);
        g.fillRoundedRectangle (panel, 8.0f);
        g.setColour (palette.border);
        g.drawRoundedRectangle (panel.reduced (0.5f), 8.0f, 1.0f);

        auto titleBand = panelBounds.reduced (20, 16).withHeight (28);
        g.setColour (palette.textPrimary);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 (strings.settingsTitle),
                    titleBand, juce::Justification::centredLeft);

        g.setColour (palette.textSecondary);
        g.setFont (juce::FontOptions (13.0f));
        for (const auto& row : rows)
        {
            auto labelArea = row.bounds;
            labelArea.removeFromRight (110); // 右侧留给控件，标签占其余宽度
            // label 是 UTF-8 字节（const char*），必须显式 fromUTF8（String(const char*) 按 ASCII 解释，中文会乱码）
            g.drawText (juce::String::fromUTF8 (row.label), labelArea, juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        rebuildRows();

        for (auto& row : rows)
        {
            auto controlArea = row.bounds;
            const int centreY = controlArea.getCentreY();
            switch (row.kind)
            {
                case Row::kComboLanguage:
                    langBox.setBounds (controlArea.removeFromRight (110).withHeight (22).withY (centreY - 11));
                    break;
                case Row::kComboTheme:
                    themeBox.setBounds (controlArea.removeFromRight (110).withHeight (22).withY (centreY - 11));
                    break;
                case Row::kComboFloor:
                    floorBox.setBounds (controlArea.removeFromRight (130).withHeight (22).withY (centreY - 11));
                    break;
                case Row::kComboPeakHold:
                    peakHoldBox.setBounds (controlArea.removeFromRight (110).withHeight (22).withY (centreY - 11));
                    break;
                case Row::kToggle:
                    row.component->setBounds (controlArea.removeFromRight (44).withHeight (22).withY (centreY - 11));
                    break;
                case Row::kButton:
                    break;
            }
        }

        auto area = panelBounds.reduced (20, 16);
        area.removeFromTop (28 + 10 + (int) rows.size() * 36); // 标题带 + 设置行

        if (standalone)
        {
            area.removeFromTop (6);
            audioButton.setBounds (area.removeFromTop (30));
            area.removeFromTop (6);
        }

        area.removeFromTop (8);
        doneButton.setBounds (area.removeFromBottom (32).withSizeKeepingCentre (110, 30));
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        // 点击面板以外（遮罩区域）关闭，同常见模态交互
        if (! panelBounds.contains (event.position.toInt()) && hooks.close != nullptr)
            hooks.close();
    }

private:
    static int choiceIndexOf (const juce::AudioProcessorValueTreeState& s, const char* id)
    {
        if (auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id)))
            return parameter->getIndex();
        return 0;
    }

    int choiceIndexOf (const char* id) const { return choiceIndexOf (state, id); }

    struct Row
    {
        enum Kind { kComboLanguage, kComboTheme, kComboFloor, kComboPeakHold, kToggle, kButton };
        const char* label;
        juce::Component* component; // 仅开关行使用
        Kind kind;
        juce::Rectangle<int> bounds;
    };

    /** 行定义 + 面板几何（行数随 Standalone 而异；resized/relabel/paint 共用）。 */
    void rebuildRows()
    {
        rows.clear();
        rows.push_back ({ strings.language, nullptr, Row::kComboLanguage, {} });
        rows.push_back ({ strings.theme, nullptr, Row::kComboTheme, {} });
        rows.push_back ({ strings.meterFloor, nullptr, Row::kComboFloor, {} });
        rows.push_back ({ strings.showPsrRow, &psrToggle, Row::kToggle, {} });
        rows.push_back ({ strings.showCrestRow, &crestToggle, Row::kToggle, {} });
        rows.push_back ({ strings.peakHold, &peakHoldBox, Row::kComboPeakHold, {} });
        rows.push_back ({ strings.resetOnPlay, &resetPlayToggle, Row::kToggle, {} });
        if (standalone)
            rows.push_back ({ strings.muteOutput, &muteToggle, Row::kToggle, {} });

        const int panelWidth = std::min (440, std::max (320, getWidth() - 48));
        const int contentHeight = 16 + 28 + 10            // 上边距 + 标题 + 标题下间距
                                  + (int) rows.size() * 36 // 设置行（行高 30 + 行间距 6）
                                  + (standalone ? 42 + 30 : 0) // 音频设备按钮行
                                  + 8 + 32 + 16;           // 完成按钮区 + 下边距

        panelBounds = juce::Rectangle<int> (panelWidth, contentHeight)
                          .withCentre (getLocalBounds().getCentre());

        auto area = panelBounds.reduced (20, 16);
        area.removeFromTop (28 + 10);
        for (auto& row : rows)
            row.bounds = area.removeFromTop (36);
    }

    juce::AudioProcessorValueTreeState& state;
    ControlsLookAndFeel& lnf;
    bool standalone;
    Hooks hooks;
    UiStrings strings { getStrings (false) };
    Palette palette { getPalette (false) };

    juce::ComboBox langBox, themeBox, floorBox, peakHoldBox;
    juce::ToggleButton psrToggle, crestToggle, resetPlayToggle, muteToggle;
    juce::TextButton audioButton, doneButton;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> psrAttach, crestAttach,
        resetPlayAttach, muteAttach;

    std::vector<Row> rows;
    juce::Rectangle<int> panelBounds;
    bool rebuilding = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsOverlay)
};
}
