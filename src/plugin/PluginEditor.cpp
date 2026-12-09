#include "PluginEditor.h"

#include "core/CoreInfo.h"

#include <cmath>

#if JucePlugin_Build_Standalone
 // 设置弹窗的「音频/MIDI 设置…」入口（仅独立应用运行时走到，VST3 分支不执行）
 #include <juce_audio_devices/juce_audio_devices.h>
 #include <juce_audio_utils/juce_audio_utils.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace
{
// 目标预设唯一权威列表。
// 构造 onChange、rebuildTargetBox 回显、timerCallback 匹配三处共用，避免列表漂移。
constexpr float kTargetPresets[] = { -16.0f, -14.0f, -20.0f, -23.0f, -24.0f };
constexpr int kNumTargetPresets = 5;
constexpr int kCustomTargetId = 6; // "自定义"

// 历史时长档位唯一权威表见 core/CoreInfo.h（kHistoryMinutes，0..3 ↔ 1/5/10/30 分钟）：
// 显示秒数 = 分钟 × 60；档位与 historyMinutes 参数一致。
}

//==============================================================================
CastMeterAudioProcessorEditor::CastMeterAudioProcessorEditor (CastMeterAudioProcessor& owner)
    : AudioProcessorEditor (owner),
      processorRef (owner),
      historyGraph (owner.getHistory())
{
    strings = castmeter::ui::getStrings (processorRef.getLanguageIndex() == 1);
    headerText = juce::String (castmeter::core::projectName)
                 + " v" + juce::String (castmeter::core::versionMajor)
                 + "." + juce::String (castmeter::core::versionMinor)
                 + "." + juce::String (castmeter::core::versionPatch)
                 + "  ·  " + juce::String::fromUTF8 (strings.headerSubtitle);

    addAndMakeVisible (channelMeter);
    addAndMakeVisible (meterBar);
    addAndMakeVisible (numericPanel);
    addAndMakeVisible (historyGraph);

    // 控件主题：扁平风格，随主题参数换色（析构时先解除绑定）
    resetButton.setLookAndFeel (&controlsLnf);
    rangeBox.setLookAndFeel (&controlsLnf);
    msToggle.setLookAndFeel (&controlsLnf);
    targetBox.setLookAndFeel (&controlsLnf);
    settingsButton.setLookAndFeel (&controlsLnf);

    resetButton.setButtonText (juce::String::fromUTF8 (strings.reset));
    resetButton.onClick = [this] { processorRef.resetMeasurement(); };
    addAndMakeVisible (resetButton);

    msToggle.setButtonText ("M/S");
    msToggle.onClick = [this] { processorRef.setMsView (msToggle.getToggleState()); resized(); repaint(); };
    addAndMakeVisible (msToggle);

    // 历史曲线显示范围（档位与 historyMinutes 参数一致：1/5/10/30 分钟）
    rangeBox.onChange = [this]
    {
        const int index = std::clamp (rangeBox.getSelectedItemIndex(), 0, castmeter::core::kNumHistoryChoices - 1);
        processorRef.setHistoryMinutesIndex (index);
        historyGraph.setDisplaySeconds (castmeter::core::kHistoryMinutes[index] * 60.0);
    };
    rebuildRangeBox();
    addAndMakeVisible (rangeBox);
    historyGraph.setDisplaySeconds (
        castmeter::core::kHistoryMinutes[std::clamp (processorRef.getHistoryMinutesIndex(), 0, castmeter::core::kNumHistoryChoices - 1)] * 60.0);

    // 目标预设；文案随语言参数重建
    targetBox.onChange = [this]
    {
        const int id = targetBox.getSelectedId();
        if (id >= 1 && id <= kNumTargetPresets)
            processorRef.setTargetLufsParameter (kTargetPresets[id - 1]);
    };
    rebuildTargetBox();
    addAndMakeVisible (targetBox);

    // 设置弹窗入口：语言/主题/量程/行开关/播放重置等低频设置集中于此
    settingsButton.setButtonText (juce::String::fromUTF8 (strings.settings));
    settingsButton.onClick = [this] { openSettings(); };
    addAndMakeVisible (settingsButton);

    msToggle.setToggleState (processorRef.getMsView(), juce::dontSendNotification);
    historyGraph.setDisplaySeconds (processorRef.getDisplaySeconds());

    // Standalone 专用控件与引导页（插件宿主内不显示）
    if (isStandalone())
        setupStandaloneControls();

    // 统一按当前语言重建文案（含 JUCE 内置界面语言、悬停说明等），
    // 保证恢复英文偏好重启后界面与内置菜单一致
    applyLanguage();

    setOpaque (true);
    setResizeLimits (800, 500, 1920, 1080); // 最小 800×500
    setSize (juce::jlimit (800, 1920, processorRef.getSavedWindowWidth()),
             juce::jlimit (500, 1080, processorRef.getSavedWindowHeight()));
    setResizable (true, false);

    startTimerHz (30); // 界面 30Hz 刷新
}

CastMeterAudioProcessorEditor::~CastMeterAudioProcessorEditor()
{
    // 设置弹窗内控件引用 controlsLnf，必须先于主题对象析构关闭
    settingsOverlay.reset();

    // LookAndFeel 指针必须先于主题对象析构解除
    resetButton.setLookAndFeel (nullptr);
    rangeBox.setLookAndFeel (nullptr);
    msToggle.setLookAndFeel (nullptr);
    targetBox.setLookAndFeel (nullptr);
    settingsButton.setLookAndFeel (nullptr);
    topToggle.setLookAndFeel (nullptr);
}

void CastMeterAudioProcessorEditor::timerCallback()
{
    applyTheme();

    // 界面语言变化（设置弹窗/宿主自动化）→ 重建全部文案
    if (appliedLanguage != processorRef.getLanguageIndex())
        applyLanguage();

    // 量程下限（设置弹窗/宿主自动化）→ 电平表与曲线（组件内部变化时才重绘）
    const float meterFloor = processorRef.meterRangeIndex.load (std::memory_order_relaxed) == 1
                                 ? -60.0f : -50.0f;
    historyGraph.setMinLufs (meterFloor);
    meterBar.setMinLufs (meterFloor);
    channelMeter.setMinDbfs (meterFloor);

    // 峰值保持档位 → 左侧电平表
    channelMeter.setPeakHoldIndex (processorRef.peakHoldIndex.load (std::memory_order_relaxed));

    const double target = (double) processorRef.targetLufs.load (std::memory_order_relaxed);

    mValue = processorRef.momentaryLufsDb.load (std::memory_order_relaxed);
    sValue = processorRef.shortTermLufsDb.load (std::memory_order_relaxed);
    iValue = processorRef.integratedLufsDb.load (std::memory_order_relaxed);

    bool mValid = false, sValid = false, iValid = false;
    const juce::String mText = formatLufs (mValue, mValid);
    const juce::String sText = formatLufs (sValue, sValid);
    const juce::String iText = formatLufs (iValue, iValid);

    if (processorRef.engineReady.load (std::memory_order_relaxed))
    {
        const double rateKHz = processorRef.currentSampleRate.load (std::memory_order_relaxed) / 1000.0;

        statusText = juce::String::fromUTF8 (strings.target)
                     + " " + juce::String ((float) target, 1) + " LUFS"
                     + juce::String::fromUTF8 (u8" · ") + juce::String (rateKHz, 1) + " kHz"
                     + juce::String::fromUTF8 (u8" · ") + juce::String (processorRef.loudnessChannels()) + "ch"
                     + juce::String::fromUTF8 (u8" · ") + juce::String (processorRef.currentBlockSize.load (std::memory_order_relaxed)) + " spl";
    }
    else
    {
        statusText = juce::String ("-- · ") + juce::String::fromUTF8 (strings.waitingHost);
    }

    meterBar.setValues (mValue, sValue, target);
    channelMeter.setValues ((double) processorRef.channelPeakDbfsL.load (std::memory_order_relaxed),
                            (double) processorRef.channelPeakDbfsR.load (std::memory_order_relaxed));
    numericPanel.setValues ((double) processorRef.lraLufs.load (std::memory_order_relaxed),
                            (double) processorRef.plrDb.load (std::memory_order_relaxed),
                            (double) processorRef.psrDb.load (std::memory_order_relaxed),
                            (double) processorRef.truePeakMaxDbtp.load (std::memory_order_relaxed),
                            (double) processorRef.samplePeakDbfs.load (std::memory_order_relaxed),
                            (double) processorRef.crestDb.load (std::memory_order_relaxed));
    numericPanel.setShowRows (processorRef.showPsr.load (std::memory_order_relaxed),
                              processorRef.showCrest.load (std::memory_order_relaxed));
    historyGraph.refresh (target, msToggle.getToggleState());

    // 目标预设下拉回显（自定义值 → "自定义"项；与 rebuildTargetBox 同一预设表）
    const int matchId = [&]
    {
        for (int i = 0; i < kNumTargetPresets; ++i)
            if (std::abs (target - (double) kTargetPresets[i]) < 0.05)
                return i + 1;
        return kCustomTargetId;
    }();
    if (targetBox.getSelectedId() != matchId)
        setTargetSelection (matchId);

    // M/S 开关回显（状态恢复时同步）
    const bool msView = processorRef.getMsView();
    if (msToggle.getToggleState() != msView)
        msToggle.setToggleState (msView, juce::dontSendNotification);

    // 系统信息（窗口右下角）：自上次重置的积分时长
    const std::int64_t total = (std::int64_t) processorRef.integratedSeconds.load (std::memory_order_relaxed);
    durationText = juce::String::fromUTF8 (strings.duration) + " "
                   + juce::String (total / 3600).paddedLeft ('0', 2) + ":"
                   + juce::String ((total % 3600) / 60).paddedLeft ('0', 2) + ":"
                   + juce::String (total % 60).paddedLeft ('0', 2);

    // 仅文本变化时重绘编辑器自身；条形表/曲线组件各自重绘
    if (mText != cachedM || sText != cachedS || iText != cachedI || statusText != cachedStatus
        || durationText != cachedDuration)
    {
        cachedM = mText;
        cachedS = sText;
        cachedI = iText;
        cachedStatus = statusText;
        cachedDuration = durationText;
        repaint();
    }
}

void CastMeterAudioProcessorEditor::applyLanguage()
{
    const bool english = processorRef.getLanguageIndex() == 1;
    strings = castmeter::ui::getStrings (english);
    numericPanel.setLanguage (english);
    historyGraph.setLanguage (english);
    rebuildTargetBox();
    if (isStandalone())
    {
        topToggle.setButtonText (juce::String::fromUTF8 (strings.alwaysOnTop));
        topToggle.setTooltip (juce::String::fromUTF8 (strings.onTopTip));
        if (guideOverlay != nullptr)
            guideOverlay->setLanguage (strings);
    }
    if (settingsOverlay != nullptr)
        settingsOverlay->relabel (strings);

    headerText = juce::String (castmeter::core::projectName)
                 + " v" + juce::String (castmeter::core::versionMajor)
                 + "." + juce::String (castmeter::core::versionMinor)
                 + "." + juce::String (castmeter::core::versionPatch)
                 + "  ·  " + juce::String::fromUTF8 (strings.headerSubtitle);
    cachedStatus.clear(); cachedDuration.clear(); // 强制下一帧重绘文本
    repaint();
}

//==============================================================================
// Standalone 专用，窗口置顶开关 + 首次启动引导页（输出静音开关在设置弹窗）
//==============================================================================
void CastMeterAudioProcessorEditor::setupStandaloneControls()
{
    topToggle.setButtonText (juce::String::fromUTF8 (strings.alwaysOnTop));
    topToggle.setTooltip (juce::String::fromUTF8 (strings.onTopTip));
    topToggle.setLookAndFeel (&controlsLnf);
    topToggle.setToggleState (processorRef.getAlwaysOnTopPref(), juce::dontSendNotification);
    topToggle.onClick = [this]
    {
        applyAlwaysOnTop (topToggle.getToggleState());
        processorRef.setAlwaysOnTopPref (topToggle.getToggleState());
    };
    addAndMakeVisible (topToggle);

    // 置顶偏好恢复：此时编辑器尚未挂到窗口，异步等父窗口就绪后应用
    if (processorRef.getAlwaysOnTopPref())
    {
        juce::Component::SafePointer<CastMeterAudioProcessorEditor> safeThis { this };
        juce::MessageManager::callAsync ([safeThis]
        {
            if (safeThis != nullptr)
                safeThis->applyAlwaysOnTop (safeThis->topToggle.getToggleState());
        });
    }

    // 首次启动引导页（guideDismissed 随插件状态持久化，只出现一次）
    if (! processorRef.getGuideDismissed())
    {
        guideOverlay = std::make_unique<castmeter::ui::GuideOverlay> ([safeOwner = &processorRef, safeThis = juce::Component::SafePointer<CastMeterAudioProcessorEditor> (this)]
        {
            safeOwner->setGuideDismissed();
            if (safeThis != nullptr)
            {
                safeThis->guideOverlay.reset(); // 析构即移除
                safeThis->repaint();
            }
        });
        guideOverlay->setLanguage (strings);
        guideOverlay->setPalette (palette);
        addAndMakeVisible (*guideOverlay);

        // 首次运行默认开启「输出静音」（防反馈，见引导页第 3 条说明；开关在设置弹窗）；
        // 之后的状态由参数持久化，不再改写（guideDismissed 只在首次运行时为 false）
        processorRef.setStandaloneMuteOutput (true);
    }
}

void CastMeterAudioProcessorEditor::applyAlwaysOnTop (bool on)
{
    // 编辑器在 Standalone 窗口内的父子链：editor → MainContentComponent → StandaloneFilterWindow
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        window->setAlwaysOnTop (on);
}

void CastMeterAudioProcessorEditor::rebuildTargetBox()
{
    // 目标预设（-16 直播/播客放首位为默认）：短文案随语言重建（紧凑宽度），
    // 完整场景说明放悬停提示（setTargetSelection）；选中值按当前参数回显
    const double currentTarget = (double) processorRef.targetLufs.load (std::memory_order_relaxed);

    targetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < kNumTargetPresets; ++i)
    {
        const juce::String value = juce::String ((int) kTargetPresets[i]);
        targetBox.addItem (value + " " + juce::String::fromUTF8 (strings.targetScene[i]), i + 1);
    }
    targetBox.addItem (juce::String::fromUTF8 (strings.targetScene[kNumTargetPresets]), kCustomTargetId);

    setTargetSelection ([&]
    {
        for (int i = 0; i < kNumTargetPresets; ++i)
            if (std::abs (currentTarget - (double) kTargetPresets[i]) < 0.05)
                return i + 1;
        return kCustomTargetId;
    }());
}

void CastMeterAudioProcessorEditor::setTargetSelection (int id)
{
    // 选中回显 + 悬停完整说明（预设值 → targetDesc；自定义 → 最后一项）
    targetBox.setSelectedId (id, juce::dontSendNotification);
    const int descIndex = std::clamp (id - 1, 0, 5);
    targetBox.setTooltip (juce::String::fromUTF8 (strings.targetDesc[descIndex]));
}

void CastMeterAudioProcessorEditor::rebuildRangeBox()
{
    // 历史时长档位（1/5/10/30，与 historyMinutes 参数一致，表见 CoreInfo.h）：
    // 文案随语言重建，选中值按当前参数回显（onChange 未触发，显示范围不受影响）
    const juce::String unit = juce::String::fromUTF8 (strings.minuteShort);

    rangeBox.clear (juce::dontSendNotification);
    for (int i = 0; i < castmeter::core::kNumHistoryChoices; ++i)
        rangeBox.addItem (juce::String (castmeter::core::kHistoryMinutes[i]) + " " + unit, i + 1);
    rangeBox.setSelectedItemIndex (std::clamp (processorRef.getHistoryMinutesIndex(), 0, castmeter::core::kNumHistoryChoices - 1),
                                   juce::dontSendNotification);
}

void CastMeterAudioProcessorEditor::openSettings()
{
    if (settingsOverlay != nullptr)
        return;

    castmeter::ui::SettingsOverlay::Hooks hooks;
    hooks.setLanguageIndex   = [this] (int index) { processorRef.setLanguageIndex (index); };
    hooks.setThemeIndex      = [this] (int index) { processorRef.setThemeIndex (index); };
    hooks.setMeterFloorIndex = [this] (int index) { processorRef.setMeterRangeIndex (index); };
    hooks.setPeakHoldIndex   = [this] (int index) { processorRef.setPeakHoldIndex (index); };
    hooks.close = [safeThis = juce::Component::SafePointer<CastMeterAudioProcessorEditor> (this)]
    {
        if (safeThis != nullptr)
            safeThis->closeSettings();
    };

    // 音频设备设置入口：打开 JUCE Standalone 内置音频设置对话框（仅独立应用）
    if (isStandalone())
        hooks.openAudioSettings = []
        {
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
                holder->showAudioSettingsDialog();
        };

    settingsOverlay = std::make_unique<castmeter::ui::SettingsOverlay> (
        processorRef.getApvts(), controlsLnf, isStandalone(), strings, std::move (hooks));
    settingsOverlay->setPalette (palette);
    addAndMakeVisible (*settingsOverlay);
    settingsOverlay->setBounds (getLocalBounds());
    settingsOverlay->toFront (true);
}

void CastMeterAudioProcessorEditor::closeSettings()
{
    if (settingsOverlay == nullptr)
        return;
    settingsOverlay.reset(); // 析构即移除
    repaint();
}

void CastMeterAudioProcessorEditor::applyTheme()
{
    // 主题参数 → 色板（变化时才下发）
    const bool light = processorRef.themeLight.load (std::memory_order_relaxed);
    auto newPalette = castmeter::ui::getPalette (light);
    const bool changed = newPalette.background != palette.background
                         || newPalette.textPrimary != palette.textPrimary;
    if (changed)
    {
        palette = newPalette;
        channelMeter.setPalette (palette);
        meterBar.setPalette (palette);
        numericPanel.setPalette (palette);
        historyGraph.setPalette (palette);
        controlsLnf.setPalette (palette);
        if (guideOverlay != nullptr)
            guideOverlay->setPalette (palette);
        if (settingsOverlay != nullptr)
            settingsOverlay->setPalette (palette);
        repaint();
    }
    else
    {
        palette = newPalette;
    }
}

juce::String CastMeterAudioProcessorEditor::formatLufs (double valueLufs, bool& valid)
{
    // -INF / NaN 一律显示 "--"
    valid = std::isfinite (valueLufs) && valueLufs > -99.0;
    return valid ? juce::String ((float) valueLufs, 1) : juce::String::fromUTF8 (u8"--");
}

void CastMeterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (palette.background);

    auto bounds = getLocalBounds().reduced (20);

    // 顶行：标题（左）+ 状态/目标（右）
    auto headerRow = bounds.removeFromTop (22);
    g.setColour (palette.textSecondary);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (headerText, headerRow.removeFromLeft (300), juce::Justification::centredLeft);
    g.drawText (statusText, headerRow, juce::Justification::centredRight);
    bounds.removeFromTop (4);

    // 左列电平表占位（与 resized() 一致）
    bounds.removeFromLeft (110);
    bounds.removeFromLeft (8);

    // 大数字行：M / S / I（按目标偏差分带着色， 变色逻辑）
    auto columns = bounds.removeFromTop (96);
    const auto colWidth = columns.getWidth() / 3;
    drawColumn (g, columns.removeFromLeft (colWidth), strings.momentary, mValue);
    drawColumn (g, columns.removeFromLeft (colWidth), strings.shortTerm, sValue);
    drawColumn (g, columns.removeFromLeft (colWidth), strings.integrated, iValue);

    // 系统信息（窗口右下角）：自上次重置的积分时长
    auto controlsStrip = getLocalBounds().reduced (20).removeFromBottom (32);
    g.setColour (palette.textDisabled);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (durationText, controlsStrip, juce::Justification::centredRight);
}

void CastMeterAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced (20);
    bounds.removeFromTop (24);  // 顶行
    bounds.removeFromTop (4);

    // 左列：竖向电平表贯穿全高。M/S 视图只切换该列显示的组件（值不同），
    // 两个组件共用同一槽位、仅靠可见性切换 —— 界面布局完全不变
    auto leftColumn = bounds.removeFromLeft (110);
    channelMeter.setBounds (leftColumn);
    meterBar.setBounds (leftColumn);
    channelMeter.setVisible (! msToggle.getToggleState());
    meterBar.setVisible (msToggle.getToggleState());
    bounds.removeFromLeft (8);

    bounds.removeFromTop (96);  // 大数字行（电平表右侧区域）
    bounds.removeFromTop (4);

    auto controls = bounds.removeFromBottom (32);

    // 数值面板（3 列，矮排）：高度恒定，宽度随窗口
    numericPanel.setBounds (bounds.removeFromTop (48));
    bounds.removeFromTop (8); // 标准间距

    // 历史曲线：填满数值面板与底部控制条之间的空间（高度随窗口自适应）
    historyGraph.setBounds (bounds);

    // 控件底部与面板底部对齐（内边距 4px）。
    // 宽度按中英文最长文案 + 左内边距 8 + 右侧箭头区 26 估算（positionComboBoxText）
    const int controlBottom = controls.getBottom();
    auto place = [&controls, controlBottom] (juce::Component& component, int width)
    {
        auto area = controls.removeFromLeft (width);
        component.setBounds (area.withHeight (24).withY (controlBottom - 24));
        controls.removeFromLeft (8);
    };
    place (resetButton, 56);   // "重置"/"Reset"
    place (rangeBox, 80);      // "30 分钟"/"30 min"
    place (targetBox, 132);    // "-16 直播/播客"/"-16 Live/Podcast"
    place (msToggle, 60);      // 胶囊 + "M/S"
    if (isStandalone())
        place (topToggle, 74); // 胶囊 + "置顶"/"On top"
    place (settingsButton, 72); // "设置"/"Settings"

    // 引导页/设置弹窗覆盖全窗口
    if (guideOverlay != nullptr)
        guideOverlay->setBounds (getLocalBounds());
    if (settingsOverlay != nullptr)
        settingsOverlay->setBounds (getLocalBounds());

    // 窗口大小记忆
    processorRef.saveWindowSize (getWidth(), getHeight());
}

void CastMeterAudioProcessorEditor::drawColumn (juce::Graphics& g, juce::Rectangle<int> bounds,
                                              const char* label, double valueLufs) const
{
    auto column = bounds.reduced (6);
    const bool valid = std::isfinite (valueLufs) && valueLufs > -99.0;
    const double target = (double) processorRef.targetLufs.load (std::memory_order_relaxed);

    // JUCE 的 String(const char*) 按 ASCII 解释字节 —— 含中文/非 ASCII 的字面量
    // 必须经 fromUTF8 显式构造（同状态栏教训）
    g.setColour (palette.textSecondary);
    g.setFont (juce::FontOptions (16.0f));
    g.drawText (juce::String::fromUTF8 (label) + juce::String::fromUTF8 (u8" · LUFS"),
                column.removeFromTop (22), juce::Justification::centred);

    g.setColour (valid ? castmeter::ui::bandColour (palette, castmeter::ui::classifyLoudness (valueLufs, target))
                       : palette.textDisabled);
    g.setFont (juce::FontOptions (46.0f));
    g.drawText (valid ? juce::String ((float) valueLufs, 1) : juce::String::fromUTF8 (u8"--"),
                column, juce::Justification::centred);
}
