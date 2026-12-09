#pragma once

#include "PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include "ui/ChannelMeter.h"
#include "ui/ControlsLookAndFeel.h"
#include "ui/GuideOverlay.h"
#include "ui/HistoryGraph.h"
#include "ui/MeterBar.h"
#include "ui/NumericPanel.h"
#include "ui/SettingsOverlay.h"
#include "ui/Strings.h"
#include "ui/Theme.h"

using castmeter::ui::HistoryGraph;
using castmeter::ui::MeterBar;

//==============================================================================
/** 界面： 完整分区 +  参数联动。
    布局：顶行（标题+状态）｜左列竖向电平表（L/R ↔ M/S 视图切换）｜
    大数字行（右移）｜数值面板（3 列）｜历史曲线｜底部控制条 + 右下角时长。
    所有界面偏好经 Processor 的 APVTS 状态保存恢复。
*/
class CastMeterAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer
{
public:
    explicit CastMeterAudioProcessorEditor (CastMeterAudioProcessor& owner);
    ~CastMeterAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawColumn (juce::Graphics& g, juce::Rectangle<int> bounds,
                     const char* label, double valueLufs) const;
    static juce::String formatLufs (double valueLufs, bool& valid);
    void applyTheme(); // 参数 → 色板下发
    void applyLanguage(); // 参数 → 文案/下拉重建
    void rebuildTargetBox();
    void rebuildRangeBox();
    void setTargetSelection (int id); // 目标预设回显 + 悬停说明
    void applyAlwaysOnTop (bool on); // 应用到 Standalone 窗口
    void setupStandaloneControls(); // 窗口置顶开关 + 引导页（仅 Standalone）
    void openSettings(); // 打开设置弹窗（低频设置集中于此）
    void closeSettings();

    CastMeterAudioProcessor& processorRef;

    castmeter::ui::ChannelMeter channelMeter; // 立体声 L/R 电平（主视图）
    MeterBar meterBar;                      // M/S 条形表（M/S 视图）
    castmeter::ui::NumericPanel numericPanel; // LRA/PLR/PSR/TP/SP/Crest
    HistoryGraph historyGraph;
    juce::TextButton resetButton;
    juce::ToggleButton msToggle;            // M/S 视图：左列换为 M/S 条形 + 曲线叠加响度线
    juce::ComboBox rangeBox;                // 历史曲线显示范围（1/5/10/30 分钟）
    juce::ComboBox targetBox;               // 目标预设
    juce::TextButton settingsButton;        // 设置弹窗入口（语言/主题/量程等低频设置）
    juce::TooltipWindow tooltipWindow { this, 400 }; // 曲线悬停读数 + 目标预设说明
    castmeter::ui::ControlsLookAndFeel controlsLnf; // 控件主题（编辑器析构前解除绑定）

    // Standalone 专用控件（插件宿主内不显示）
    juce::ToggleButton topToggle;     // 窗口置顶
    std::unique_ptr<castmeter::ui::GuideOverlay> guideOverlay; // 首次启动引导页
    std::unique_ptr<castmeter::ui::SettingsOverlay> settingsOverlay; // 设置弹窗（按需创建）
    bool isStandalone() const noexcept { return juce::JUCEApplicationBase::isStandaloneApp(); }

    castmeter::ui::Palette palette { castmeter::ui::getPalette (false) };
    castmeter::ui::UiStrings strings { castmeter::ui::getStrings (false) };

    juce::String headerText, statusText, durationText;
    juce::String cachedM, cachedS, cachedI, cachedStatus, cachedDuration;
    double mValue = 0.0, sValue = 0.0, iValue = 0.0;
    int appliedLanguage = -1; // 已应用的界面语言档位（变化时才重建文案）

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CastMeterAudioProcessorEditor)
};
