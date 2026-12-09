#include "PluginEditor.h"

#include "core/CoreInfo.h"

#include <cmath>

namespace
{
// 目标预设唯一权威列表。
// 构造 onChange、rebuildTargetBox 回显、timerCallback 匹配三处共用，避免列表漂移。
constexpr float kTargetPresets[] = { -16.0f, -14.0f, -20.0f, -23.0f, -24.0f };
constexpr int kNumTargetPresets = 5;
constexpr int kCustomTargetId = 6; // "自定义"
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

    resetButton.setButtonText (juce::String::fromUTF8 (u8"重置"));
    resetButton.onClick = [this] { processorRef.resetMeasurement(); };
    addAndMakeVisible (resetButton);

    msToggle.setButtonText ("M/S");
    msToggle.onClick = [this] { processorRef.setMsView (msToggle.getToggleState()); resized(); repaint(); };
    addAndMakeVisible (msToggle);

    // 历史曲线显示范围
    static constexpr double kRangeSeconds[] = { 60.0, 300.0, 600.0, 1800.0 };
    rangeBox.addItem (juce::String::fromUTF8 (u8"1 分钟"), 1);
    rangeBox.addItem (juce::String::fromUTF8 (u8"5 分钟"), 2);
    rangeBox.addItem (juce::String::fromUTF8 (u8"10 分钟"), 3);
    rangeBox.addItem (juce::String::fromUTF8 (u8"30 分钟"), 4);
    const int historyIndex = std::clamp (processorRef.getHistoryMinutesIndex(), 0, 3);
    rangeBox.setSelectedItemIndex (historyIndex, juce::dontSendNotification);
    rangeBox.onChange = [this]
    {
        processorRef.setHistoryMinutesIndex (rangeBox.getSelectedItemIndex());
        const int index = std::clamp (rangeBox.getSelectedItemIndex(), 0, 3);
        historyGraph.setDisplaySeconds (kRangeSeconds[index]);
    };
    addAndMakeVisible (rangeBox);
    historyGraph.setDisplaySeconds (kRangeSeconds[historyIndex]);

    // 目标预设；文案随语言参数重建
    targetBox.onChange = [this]
    {
        const int id = targetBox.getSelectedId();
        if (id >= 1 && id <= kNumTargetPresets)
            processorRef.setTargetLufsParameter (kTargetPresets[id - 1]);
    };
    rebuildTargetBox();
    addAndMakeVisible (targetBox);

    // 界面语言
    langBox.addItem (juce::String::fromUTF8 (u8"中文"), 1);
    langBox.addItem ("English", 2);
    langBox.setLookAndFeel (&controlsLnf); // 与范围/预设下拉同一主题样式
    langBox.setSelectedItemIndex (processorRef.getLanguageIndex(), juce::dontSendNotification);
    langBox.onChange = [this]
    {
        processorRef.setLanguageIndex (langBox.getSelectedItemIndex());
        applyLanguage();
    };
    addAndMakeVisible (langBox);

    msToggle.setToggleState (processorRef.getMsView(), juce::dontSendNotification);
    historyGraph.setDisplaySeconds (processorRef.getDisplaySeconds());

    // Standalone 专用控件与引导页（插件宿主内不显示）
    if (isStandalone())
        setupStandaloneControls();

    setOpaque (true);
    setResizeLimits (800, 500, 1920, 1080); // 最小 800×500
    setSize (juce::jlimit (800, 1920, processorRef.getSavedWindowWidth()),
             juce::jlimit (500, 1080, processorRef.getSavedWindowHeight()));
    setResizable (true, false);

    startTimerHz (30); // 界面 30Hz 刷新
}

CastMeterAudioProcessorEditor::~CastMeterAudioProcessorEditor()
{
    // LookAndFeel 指针必须先于主题对象析构解除
    resetButton.setLookAndFeel (nullptr);
    rangeBox.setLookAndFeel (nullptr);
    msToggle.setLookAndFeel (nullptr);
    targetBox.setLookAndFeel (nullptr);
    langBox.setLookAndFeel (nullptr);
    muteOutToggle.setLookAndFeel (nullptr);
    topToggle.setLookAndFeel (nullptr);
}

void CastMeterAudioProcessorEditor::timerCallback()
{
    applyTheme();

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
        targetBox.setSelectedId (matchId, juce::dontSendNotification);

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
        muteOutToggle.setButtonText (juce::String::fromUTF8 (strings.muteOutput));
        topToggle.setButtonText (juce::String::fromUTF8 (strings.alwaysOnTop));
        if (guideOverlay != nullptr)
            guideOverlay->setLanguage (strings);
    }
    headerText = juce::String (castmeter::core::projectName)
                 + " v" + juce::String (castmeter::core::versionMajor)
                 + "." + juce::String (castmeter::core::versionMinor)
                 + "." + juce::String (castmeter::core::versionPatch)
                 + "  ·  " + juce::String::fromUTF8 (strings.headerSubtitle);
    cachedStatus.clear(); cachedDuration.clear(); // 强制下一帧重绘文本
    repaint();
}

//==============================================================================
// Standalone 专用——输出静音/置顶开关 + 首次启动引导页
//==============================================================================
void CastMeterAudioProcessorEditor::setupStandaloneControls()
{
    muteOutToggle.setButtonText (juce::String::fromUTF8 (strings.muteOutput));
    muteOutToggle.setTooltip ("防止麦克风→扬声器反馈啸叫；测量不受影响");
    muteOutToggle.setLookAndFeel (&controlsLnf);
    muteOutToggle.setToggleState (processorRef.standaloneMuteOutput.load(),
                                  juce::dontSendNotification);
    muteOutToggle.onClick = [this]
    { processorRef.setStandaloneMuteOutput (muteOutToggle.getToggleState()); };
    addAndMakeVisible (muteOutToggle);

    topToggle.setButtonText (juce::String::fromUTF8 (strings.alwaysOnTop));
    topToggle.setTooltip ("窗口置顶，直播时浮在 OBS 上方");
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

        // 首次运行默认开启「输出静音」（防反馈，见引导页第 3 条说明）；
        // 之后的状态由参数持久化，不再改写（guideDismissed 只在首次运行时为 false）
        processorRef.setStandaloneMuteOutput (true);
        muteOutToggle.setToggleState (true, juce::dontSendNotification);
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
    // 目标预设（-16 直播/播客放首位为默认）：文案随语言重建，选中值按当前参数回显
    const bool english = processorRef.getLanguageIndex() == 1;
    const double currentTarget = (double) processorRef.targetLufs.load (std::memory_order_relaxed);

    targetBox.clear (juce::dontSendNotification);
    if (english)
    {
        targetBox.addItem ("-16 \u00b7 Live/Podcast (default)", 1);
        targetBox.addItem ("-14 \u00b7 YouTube/Spotify", 2);
        targetBox.addItem ("-20 \u00b7 Twitch/Gaming", 3);
        targetBox.addItem ("-23 \u00b7 EBU R128", 4);
        targetBox.addItem ("-24 \u00b7 ATSC TV", 5);
        targetBox.addItem ("Custom", 6);
    }
    else
    {
        targetBox.addItem (juce::String::fromUTF8 (u8"-16 \u00b7 直播/播客（默认）"), 1);
        targetBox.addItem (juce::String::fromUTF8 (u8"-14 \u00b7 YouTube/Spotify"), 2);
        targetBox.addItem (juce::String::fromUTF8 (u8"-20 \u00b7 Twitch/游戏"), 3);
        targetBox.addItem (juce::String::fromUTF8 (u8"-23 \u00b7 EBU 广播"), 4);
        targetBox.addItem (juce::String::fromUTF8 (u8"-24 \u00b7 ATSC 电视"), 5);
        targetBox.addItem (juce::String::fromUTF8 (u8"自定义"), 6);
    }

    static constexpr double kPresets[] = { -16.0, -14.0, -20.0, -23.0, -24.0 };
    int selected = kCustomTargetId; // 自定义
    for (int i = 0; i < kNumTargetPresets; ++i)
        if (std::abs (currentTarget - kPresets[i]) < 0.05)
            selected = i + 1;
    targetBox.setSelectedId (selected, juce::dontSendNotification);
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

    // 控件底部与面板底部对齐（内边距 4px）
    const int controlBottom = controls.getBottom();
    auto place = [&controls, controlBottom] (juce::Component& component, int width)
    {
        auto area = controls.removeFromLeft (width);
        component.setBounds (area.withHeight (24).withY (controlBottom - 24));
        controls.removeFromLeft (8);
    };
    place (resetButton, 60);
    place (rangeBox, 104);
    place (targetBox, 170);
    place (langBox, 104);
    place (msToggle, 66);
    if (isStandalone())
    {
        place (muteOutToggle, 110);
        place (topToggle, 70);
    }

    // 引导页覆盖全窗口
    if (guideOverlay != nullptr)
        guideOverlay->setBounds (getLocalBounds());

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
