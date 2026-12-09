#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <limits>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>

#include "core/HistoryBuffer.h"
#include "core/LoudnessEngine.h"
#include "core/MeterSnapshot.h"
#include "core/SpscRing.h"

//==============================================================================
/** CastMeter 音频处理器。

    参数、设置与状态保存：
    - AudioProcessorValueTreeState 持久化参数：
      targetLufs / historyMinutes / meterRange / theme / showPsr / showCrest / resetOnPlay
      / peakHold
    - 界面偏好（M/S 视图、显示秒数、窗口大小）存于 state 属性，随宿主工程保存恢复
    - resetOnPlay（默认关，OBS 场景）：宿主开始播放时自动重置
*/
class CastMeterAudioProcessor : public juce::AudioProcessor,
                              private juce::Timer,
                              private juce::AudioProcessorValueTreeState::Listener
{
public:
    CastMeterAudioProcessor();
    ~CastMeterAudioProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                 { return true; }

    const juce::String getName() const override     { return { "CastMeter" }; }
    bool acceptsMidi() const override               { return false; }
    bool producesMidi() const override              { return false; }
    bool isMidiEffect() const override              { return false; }
    double getTailLengthSeconds() const override    { return 0.0; }

    int getNumPrograms() override                    { return 1; }
    int getCurrentProgram() override                 { return 0; }
    void setCurrentProgram (int) override            {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // 界面线程只读的运行信息（音频/初始化线程写，原子传递）
    static constexpr float invalidFloat = -std::numeric_limits<float>::infinity();

    std::atomic<bool>    engineReady      { false };
    std::atomic<float>   momentaryLufsDb  { invalidFloat };  // -INF = 无效，界面显示 "--"
    std::atomic<float>   shortTermLufsDb  { invalidFloat };
    std::atomic<float>   integratedLufsDb { invalidFloat };
    std::atomic<float>   truePeakMaxDbtp  { invalidFloat };
    std::atomic<float>   samplePeakDbfs   { invalidFloat };
    std::atomic<float>   channelPeakDbfsL { invalidFloat };  // L/R 声道窗口峰值（立体声电平表）
    std::atomic<float>   channelPeakDbfsR { invalidFloat };  // 单声道时 R 保持无效

    // 动态参数
    std::atomic<float>   lraLufs            { invalidFloat };
    std::atomic<float>   plrDb              { invalidFloat };  // PLR = TruePeak max − I
    std::atomic<float>   psrDb              { invalidFloat };  // PSR = TruePeak max − Max S
    std::atomic<float>   crestDb            { invalidFloat };
    std::atomic<float>   maxMomentaryLufsDb { invalidFloat };
    std::atomic<float>   maxShortTermLufsDb { invalidFloat };
    std::atomic<double>  integratedSeconds  { 0.0 };

    // 参数镜像（APVTS Listener 在消息线程同步；界面只读）
    std::atomic<float>   targetLufs       { -16.0f };
    std::atomic<int>     meterRangeIndex  { 0 };   // 0 = -50，1 = -60
    std::atomic<bool>    themeLight       { false };
    std::atomic<bool>    showPsr          { true };
    std::atomic<bool>    showCrest        { true };
    std::atomic<int>     languageIndex    { 0 };   // 0 = 中文，1 = English
    std::atomic<int>     peakHoldIndex    { 1 };   // 0=关 1=1s 2=2s 3=4s 4=常驻（左侧电平表峰值保持）
    std::atomic<bool>    standaloneMuteOutput { false }; // Standalone 输出静音（防反馈，测量照常）

    std::atomic<double>  currentSampleRate { 0.0 };
    std::atomic<int>     currentBlockSize  { 0 };

    /** 历史缓冲（消息线程独占：Processor Timer 写、编辑器读） */
    const castmeter::core::HistoryBuffer& getHistory() const noexcept { return historyBuffer; }

    /** 因队列满而被丢弃的快照数（诊断用，正常应为 0） */
    std::uint64_t snapshotDroppedCount() const noexcept;

    /** 重置（消息线程调用，重置按钮；不暴露为可自动化参数）：
        引擎双缓冲重置 + 立即清空历史与显示。 */
    void resetMeasurement();

    /** 目标响度参数写入（界面目标预设下拉调用；消息线程） */
    void setTargetLufsParameter (float newTargetLufs);

    /** 历史时长档位写入（界面范围下拉调用；消息线程，档位 0..3 ↔ 1/5/10/30 分钟） */
    void setHistoryMinutesIndex (int index);

    /** 界面语言写入（消息线程，0=中文 1=English） */
    void setLanguageIndex (int index)
    {
        if (auto* parameter = apvts.getParameter ("language"))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) std::clamp (index, 0, 1)));
    }

    /** 主题档位写入（设置弹窗调用；消息线程，0=深色 1=浅色） */
    void setThemeIndex (int index)
    {
        if (auto* parameter = apvts.getParameter ("theme"))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) std::clamp (index, 0, 1)));
    }

    /** 量程下限档位写入（设置弹窗调用；消息线程，0=-50 1=-60） */
    void setMeterRangeIndex (int index)
    {
        if (auto* parameter = apvts.getParameter ("meterRange"))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) std::clamp (index, 0, 1)));
    }

    /** 峰值保持档位写入（设置弹窗调用；消息线程，0=关 1=1s 2=2s 3=4s 4=常驻） */
    void setPeakHoldIndex (int index)
    {
        if (auto* parameter = apvts.getParameter ("peakHold"))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) std::clamp (index, 0, 4)));
    }

    /** JUCE 内置界面（菜单栏/音频设置对话框）语言随界面语言切换；
        仅独立应用生效（插件宿主内不做任何事，避免影响宿主）。 */
    void setBuiltInUiLanguage (bool english)
    {
        if (! juce::JUCEApplicationBase::isStandaloneApp())
            return;
        if (english)
            juce::LocalisedStrings::setCurrentMappings (nullptr);
        else
            juce::LocalisedStrings::setCurrentMappings (makeChineseMappings());
    }

    /** 编辑器设置弹窗的开关类 attachment 需要（APVTS 归插件所有，仅供界面绑定） */
    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts; }
    /** 界面语言档位读取（0=中文 1=English） */
    int getLanguageIndex() const
    {
        if (auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("language")))
            return parameter->getIndex();
        return (int) languageIndex.load (std::memory_order_relaxed);
    }

    /** 历史时长档位读取（0..3 ↔ 1/5/10/30 分钟） */
    int getHistoryMinutesIndex() const
    {
        if (auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("historyMinutes")))
            return parameter->getIndex();
        return 2;
 }

    /** 测量声道数（未 prepare 时为 0）；界面状态行显示用 */
    int loudnessChannels() const noexcept { return loudnessEngine.getNumChannels(); }

    // 界面偏好（存于 apvts.state 属性，"窗口大小"同类）
    void setMsView (bool msView) { apvts.state.setProperty ("msView", msView, nullptr); }
    bool getMsView() const { return apvts.state.getProperty ("msView", false); }
    void setDisplaySeconds (double seconds) { apvts.state.setProperty ("displaySeconds", seconds, nullptr); }
    double getDisplaySeconds() const
    { return (double) apvts.state.getProperty ("displaySeconds", 60.0); }

    /** 窗口大小（编辑器 resized 时保存；状态随宿主工程存取） */
    void saveWindowSize (int width, int height)
    {
        apvts.state.setProperty ("windowW", width, nullptr);
        apvts.state.setProperty ("windowH", height, nullptr);
    }
    int getSavedWindowWidth() const { return (int) apvts.state.getProperty ("windowW", 800); }
    int getSavedWindowHeight() const { return (int) apvts.state.getProperty ("windowH", 500); }

    // （Standalone）：输出静音参数写入（界面开关调用；消息线程）
    void setStandaloneMuteOutput (bool on)
    {
        if (auto* parameter = apvts.getParameter ("standaloneMuteOutput"))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (on ? 1.0f : 0.0f));
    }

    // （Standalone）：首次启动引导页已阅标记（状态属性，随插件状态持久化）
    void setGuideDismissed() { apvts.state.setProperty ("guideDismissed", true, nullptr); }
    bool getGuideDismissed() const { return (bool) apvts.state.getProperty ("guideDismissed", false); }

    // （Standalone）：窗口置顶偏好（状态属性；应用到 DocumentWindow 在编辑器）
    void setAlwaysOnTopPref (bool on) { apvts.state.setProperty ("alwaysOnTop", on, nullptr); }
    bool getAlwaysOnTopPref() const { return (bool) apvts.state.getProperty ("alwaysOnTop", false); }

private:
    void timerCallback() override;                    // 消息线程：排空快照队列 → HistoryBuffer
    void publishSnapshot() noexcept;                  // 音频线程：读引擎快照 → 原子变量 + 队列
    void parameterChanged (const juce::String&, float) override; // APVTS 参数 → 原子镜像
    void syncFromParameters();                        // 消息线程：参数 → 原子镜像/历史窗口

    /** JUCE 内置界面的中文文案表（TRANS 键 → 中文，已逐条核对 JUCE 源码） */
    static juce::LocalisedStrings* makeChineseMappings();

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    castmeter::core::LoudnessEngine loudnessEngine;
    castmeter::core::SpscRing<castmeter::core::MeterSnapshot, 1024> snapshotRing;
    castmeter::core::HistoryBuffer historyBuffer;
    juce::AudioProcessorValueTreeState apvts;

    std::int64_t snapshotIntervalFrames = 1; // 0.1s 对应的帧数
    std::int64_t framesToNextSnapshot   = 1;
    std::int64_t totalFramesSinceStart  = 0; // 音频线程：MeterSnapshot::timestampMs 用

    // 诊断计数（仅设置 CASTMETER_DIAG 环境变量时输出到 /tmp/castmeter_diag.log）
    std::atomic<std::uint32_t> diagPublishCount { 0 }; // 音频线程：publishSnapshot 次数
    std::atomic<std::uint32_t> diagTimerCount   { 0 }; // 消息线程：timerCallback 次数
    std::atomic<std::uint32_t> diagDrainedTotal { 0 }; // 消息线程：累计汇入历史缓冲的样本数
    std::atomic<std::uint32_t> diagRingSize     { 0 }; // 消息线程：排空前队列长度
    std::atomic<std::uint32_t> diagBufferChannels { 0 }; // 音频线程：最近一次 processBlock 声道数

    // 是否 Standalone 环境（JUCE 9 无 PluginHostType::isStandalone，
    // 用 isStandaloneApp()；juce_events 按目标编译，值随目标正确）
    bool standaloneHost = juce::JUCEApplicationBase::isStandaloneApp();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CastMeterAudioProcessor)
};
