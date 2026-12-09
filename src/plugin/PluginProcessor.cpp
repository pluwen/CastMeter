#include "PluginProcessor.h"

#include "PluginEditor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace
{// JUCE 内置界面的中文文案表（键为 JUCE 源码中 TRANS() 的英文原文，已逐条核对）。
// 随界面语言切换（见 CastMeterAudioProcessor::setBuiltInUiLanguage）。
constexpr const char* kZhTranslations =
    "Options=选项\n"
    "Audio/MIDI Settings...=音频/MIDI 设置…\n"
    "Audio/MIDI Settings=音频/MIDI 设置\n"
    "Save current state...=保存当前状态…\n"
    "Save current state=保存当前状态\n"
    "Load a saved state...=加载已保存状态…\n"
    "Load a saved state=加载已保存状态\n"
    "Reset to default state=恢复默认状态\n"
    "Error whilst saving=保存时出错\n"
    "Couldn't write to the specified file!=无法写入指定的文件！\n"
    "Error whilst loading=加载时出错\n"
    "Couldn't read from the specified file!=无法读取指定的文件！\n"
    "Audio device type:=音频设备类型：\n"
    "Output:=输出：\n"
    "Input:=输入：\n"
    "Device:=设备：\n"
    "Sample rate:=采样率：\n"
    "Audio buffer size:=音频缓冲区大小：\n"
    "Active output channels:=活动的输出声道：\n"
    "Active input channels:=活动的输入声道：\n"
    "(no audio output channels found)=（未找到音频输出声道）\n"
    "(no audio input channels found)=（未找到音频输入声道）\n"
    "Control Panel=控制面板\n"
    "Opens the device's own control panel=打开设备自带的控制面板\n"
    "Reset Device=重置设备\n"
    "Resets the audio interface - sometimes needed after changing a device's properties in its custom control panel=重置音频接口——在设备自带控制面板中修改属性后有时需要执行\n"
    "Test=测试\n"
    "Plays a test tone=播放测试音\n"
    "Show advanced settings...=显示高级设置…\n"
    "OK=确定\n"
    "Active MIDI inputs:=活动的 MIDI 输入：\n"
    "No MIDI inputs available=没有可用的 MIDI 输入\n"
    "Bluetooth MIDI=蓝牙 MIDI\n"
    "Scan for bluetooth MIDI devices=扫描蓝牙 MIDI 设备\n"
    "MIDI Output:=MIDI 输出：\n"
    "none=无";
} // namespace

//==============================================================================
juce::LocalisedStrings* CastMeterAudioProcessor::makeChineseMappings()
{
    return new juce::LocalisedStrings (juce::CharPointer_UTF8 (kZhTranslations), false);
}

juce::AudioProcessorValueTreeState::ParameterLayout CastMeterAudioProcessor::createParameterLayout()
{
    //  参数表
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "targetLufs", 1 }, "Target LUFS",
        juce::NormalisableRange<float> (-30.0f, -5.0f, 0.1f), -16.0f));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "historyMinutes", 1 }, "History minutes",
        juce::StringArray { "1", "5", "10", "30" }, 2)); // 默认 10 分钟

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "meterRange", 1 }, "Meter range",
        juce::StringArray { "-50", "-60" }, 0));

    // 左侧电平表峰值保持线（设置弹窗调整保持时长；常驻 = 不下落）
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "peakHold", 1 }, "Peak hold",
        juce::StringArray { "Off", "1 s", "2 s", "4 s", "Hold" }, 1));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "theme", 1 }, "Theme",
        juce::StringArray { juce::String::fromUTF8 (u8"深色"), juce::String::fromUTF8 (u8"浅色") }, 0));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "showPsr", 1 }, "Show PSR", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "showCrest", 1 }, "Show Crest", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "resetOnPlay", 1 }, "Reset on play", false)); // OBS 场景默认关

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "language", 1 }, "Language",
        juce::StringArray { juce::String::fromUTF8 (u8"中文"), "English" }, 0));

    // Standalone 输出静音（防反馈；非 Standalone 宿主不生效、界面不显示）
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "standaloneMuteOutput", 1 }, "Mute output (standalone)", false));

    return layout;
}

CastMeterAudioProcessor::CastMeterAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CASTMETER", createParameterLayout())
{
    // 常驻汇入 Timer（消息线程）：窗口关闭也持续排空队列、累积历史，
    // 重新打开窗口时曲线连续
    startTimerHz (30);

    apvts.addParameterListener ("targetLufs", this);
    apvts.addParameterListener ("historyMinutes", this);
    apvts.addParameterListener ("meterRange", this);
    apvts.addParameterListener ("peakHold", this);
    apvts.addParameterListener ("theme", this);
    apvts.addParameterListener ("showPsr", this);
    apvts.addParameterListener ("showCrest", this);
    apvts.addParameterListener ("resetOnPlay", this);
    apvts.addParameterListener ("language", this);
    syncFromParameters();

   #if JUCE_STANDALONE_APPLICATION
    // 汉化 JUCE 独立应用内置界面（菜单栏与音频设置对话框）；随界面语言切换
    juce::LocalisedStrings::setCurrentMappings (makeChineseMappings());
   #endif
}

CastMeterAudioProcessor::~CastMeterAudioProcessor()
{
    apvts.removeParameterListener ("targetLufs", this);
    apvts.removeParameterListener ("historyMinutes", this);
    apvts.removeParameterListener ("meterRange", this);
    apvts.removeParameterListener ("peakHold", this);
    apvts.removeParameterListener ("theme", this);
    apvts.removeParameterListener ("showPsr", this);
    apvts.removeParameterListener ("showCrest", this);
    apvts.removeParameterListener ("resetOnPlay", this);
    apvts.removeParameterListener ("language", this);
    stopTimer();
}

void CastMeterAudioProcessor::parameterChanged (const juce::String& parameterId, float newValue)
{
    // 消息线程：参数 → 原子镜像
    if (parameterId == "targetLufs")          targetLufs.store (newValue, std::memory_order_relaxed);
    else if (parameterId == "meterRange")     meterRangeIndex.store ((int) newValue, std::memory_order_relaxed);
    else if (parameterId == "peakHold")       peakHoldIndex.store ((int) newValue, std::memory_order_relaxed);
    else if (parameterId == "theme")          themeLight.store (newValue > 0.5f, std::memory_order_relaxed);
    else if (parameterId == "showPsr")        showPsr.store (newValue > 0.5f, std::memory_order_relaxed);
    else if (parameterId == "showCrest")      showCrest.store (newValue > 0.5f, std::memory_order_relaxed);
    else if (parameterId == "resetOnPlay")    { /* prepareToPlay 时读取 */ }
    else if (parameterId == "language")       languageIndex.store ((int) newValue, std::memory_order_relaxed);
    else if (parameterId == "standaloneMuteOutput")
        standaloneMuteOutput.store (newValue > 0.5f, std::memory_order_relaxed);
    else if (parameterId == "historyMinutes")
    {
        // 档位 0..3 ↔ 1/5/10/30 分钟 → 历史窗口（100ms/点）
        static constexpr int kMinutes[] = { 1, 5, 10, 30 };
        const int index = std::clamp ((int) newValue, 0, 3);
        historyBuffer.setWindowPoints (kMinutes[index] * 600);
    }
}

void CastMeterAudioProcessor::syncFromParameters()
{
    // 消息线程：把 APVTS 当前值推入镜像（构造/恢复状态后调用）
    // 注意：getValue() 返回归一化 0..1 值，必须 denormalise 后再同步（修复：恢复状态后
    // 目标响度曾显示为归一化小数如 0.4 而非实际 dB 值）
    auto sync = [this] (const char* id)
    {
        if (auto* parameter = apvts.getParameter (id))
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
                parameterChanged (ranged->getParameterID(),
                                  ranged->convertFrom0to1 (ranged->getValue()));
    };
    sync ("targetLufs");
    sync ("historyMinutes");
    sync ("meterRange");
    sync ("peakHold");
    sync ("theme");
    sync ("showPsr");
    sync ("showCrest");
    sync ("resetOnPlay");
    sync ("language");
}

void CastMeterAudioProcessor::setTargetLufsParameter (float newTargetLufs)
{
    if (auto* parameter = apvts.getParameter ("targetLufs"))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (newTargetLufs));
}

void CastMeterAudioProcessor::setHistoryMinutesIndex (int index)
{
    if (auto* parameter = apvts.getParameter ("historyMinutes"))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) std::clamp (index, 0, 3)));
}

//==============================================================================
void CastMeterAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // 初始化线程：引擎整体重建（含 libebur128 init 与预热，不在音频回调做分配）
    currentSampleRate.store (sampleRate, std::memory_order_relaxed);
    currentBlockSize.store (samplesPerBlock, std::memory_order_relaxed);

    const int numChannels = getMainBusNumInputChannels();
    const bool prepared = numChannels >= 1 && numChannels <= 2
                       && samplesPerBlock >= 1
                       && loudnessEngine.prepare (sampleRate, numChannels,
                                                 (size_t) samplesPerBlock);
    engineReady.store (prepared, std::memory_order_relaxed);

    // 每 100ms 采样一次快照
    snapshotIntervalFrames = std::max<std::int64_t> (1, (std::int64_t) std::llround (0.1 * sampleRate));
    framesToNextSnapshot = snapshotIntervalFrames;
    totalFramesSinceStart = 0;

    // 宿主开始播放时自动重置（OBS 场景通常关闭）
    if (prepared && apvts.getRawParameterValue ("resetOnPlay")->load() > 0.5f)
        loudnessEngine.resetRequest();
}

void CastMeterAudioProcessor::releaseResources() {}

bool CastMeterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& input  = layouts.getMainInputChannelSet();
    const auto& output = layouts.getMainOutputChannelSet();

    // 直通工具：输入输出布局一致；OBS 常见 mono / stereo，勿在声道数变化时崩溃
    if (input != output)
        return false;

    return input == juce::AudioChannelSet::mono()
        || input == juce::AudioChannelSet::stereo();
}

void CastMeterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // 【音频线程自检】无分配、无锁、无 IO：
    //   直通不碰样本；测量只读 getReadPointer；引擎处理路径见 LoudnessEngine.cpp 核查注释。

    for (int channel = getMainBusNumOutputChannels(); channel < buffer.getNumChannels(); ++channel)
        buffer.clear (channel, 0, buffer.getNumSamples());

    const int numFrames = buffer.getNumSamples();
    if (numFrames <= 0)
        return;

    // （Standalone）：输出静音（防麦克风→扬声器反馈啸叫）。测量照常进行——
    // 必须在测量读取输入之后清空（Standalone 下输入/输出共用同一缓冲），不能提前。
    const bool muteOutput = standaloneHost
        && standaloneMuteOutput.load (std::memory_order_relaxed);

    const int numChannels = buffer.getNumChannels();
    if (! engineReady.load (std::memory_order_relaxed)
        || numChannels != loudnessEngine.getNumChannels()
        || numChannels < 1 || numChannels > 2)
    {
        if (muteOutput)
            for (int channel = 0; channel < numChannels; ++channel)
                buffer.clear (channel, 0, numFrames); // 引擎未就绪也保持静音承诺
        return; // 未初始化或布局变化：保持直通，不测量
    }

    const float* channelPointers[2] { buffer.getReadPointer (0), buffer.getReadPointer (1) };
    loudnessEngine.process (channelPointers, (size_t) numFrames);
    totalFramesSinceStart += numFrames;
    diagBufferChannels.store ((std::uint32_t) numChannels, std::memory_order_relaxed);

    framesToNextSnapshot -= numFrames;
    if (framesToNextSnapshot <= 0)
    {
        publishSnapshot();
        diagPublishCount.fetch_add (1u, std::memory_order_relaxed);
    }

    if (muteOutput)
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.clear (channel, 0, numFrames); // 测量已完成，清空输出防反馈
}

void CastMeterAudioProcessor::publishSnapshot() noexcept
{
    // 【音频线程】快照 → 原子变量（大数字/条形表）+ 无锁队列（历史曲线）
    const auto engineSnapshot = loudnessEngine.getSnapshot();

    momentaryLufsDb.store  ((float) engineSnapshot.momentaryLufs, std::memory_order_relaxed);
    shortTermLufsDb.store  ((float) engineSnapshot.shortTermLufs, std::memory_order_relaxed);
    integratedLufsDb.store ((float) engineSnapshot.integratedLufs, std::memory_order_relaxed);
    truePeakMaxDbtp.store  ((float) engineSnapshot.truePeakMaxDbtp, std::memory_order_relaxed);
    samplePeakDbfs.store   ((float) engineSnapshot.samplePeakDbfs, std::memory_order_relaxed);
    channelPeakDbfsL.store ((float) engineSnapshot.channelPeakDbfs[0], std::memory_order_relaxed);
    channelPeakDbfsR.store ((float) engineSnapshot.channelPeakDbfs[1], std::memory_order_relaxed);

    // 动态参数
    lraLufs.store            ((float) engineSnapshot.lraLufs, std::memory_order_relaxed);
    crestDb.store            ((float) engineSnapshot.crestDb, std::memory_order_relaxed);
    maxMomentaryLufsDb.store ((float) engineSnapshot.maxMomentaryLufs, std::memory_order_relaxed);
    maxShortTermLufsDb.store ((float) engineSnapshot.maxShortTermLufs, std::memory_order_relaxed);
    integratedSeconds.store  (engineSnapshot.integratedSeconds, std::memory_order_relaxed);

    // PLR = TruePeak max − I；PSR = TruePeak max − Max S（两者均有效才有意义）
    auto delta = [] (double a, double b) -> float
    {
        const bool ok = std::isfinite (a) && std::isfinite (b) && a > -99.0 && b > -99.0;
        return ok ? (float) (a - b) : invalidFloat;
    };
    plrDb.store (delta (engineSnapshot.truePeakMaxDbtp, engineSnapshot.integratedLufs),
                 std::memory_order_relaxed);
    psrDb.store (delta (engineSnapshot.truePeakMaxDbtp, engineSnapshot.maxShortTermLufs),
                 std::memory_order_relaxed);

    castmeter::core::MeterSnapshot snapshot;
    snapshot.momentary       = (float) engineSnapshot.momentaryLufs;
    snapshot.shortTerm       = (float) engineSnapshot.shortTermLufs;
    snapshot.integrated      = (float) engineSnapshot.integratedLufs;
    snapshot.truePeakMaxDbtp = (float) engineSnapshot.truePeakMaxDbtp;
    snapshot.samplePeakDbfs  = (float) engineSnapshot.samplePeakDbfs;
    snapshot.channelPeakDbfs[0] = (float) engineSnapshot.channelPeakDbfs[0];
    snapshot.channelPeakDbfs[1] = (float) engineSnapshot.channelPeakDbfs[1];
    snapshot.lra     = (float) engineSnapshot.lraLufs;
    snapshot.crestDb = (float) engineSnapshot.crestDb;

    const double sampleRate = loudnessEngine.getSampleRateHz();
    if (sampleRate > 0.0)
        snapshot.timestampMs = (std::uint32_t) std::llround (
            (double) totalFramesSinceStart / sampleRate * 1000.0);
    snapshotRing.push (snapshot); // 满则丢弃最新并计数（消费端 30Hz 全量排空）

    framesToNextSnapshot += snapshotIntervalFrames;
    if (framesToNextSnapshot <= 0) // 极端大块防护，避免长期欠账累积
        framesToNextSnapshot = snapshotIntervalFrames;
}

void CastMeterAudioProcessor::timerCallback()
{
    // 【消息线程】排空快照队列 → HistoryBuffer（窗口关闭也持续汇入）
    castmeter::core::MeterSnapshot snapshot;
    std::uint32_t drained = 0;
    while (snapshotRing.popFront (snapshot))
    {
        historyBuffer.append (snapshot.momentary, snapshot.shortTerm,
                              snapshot.channelPeakDbfs[0], snapshot.channelPeakDbfs[1]);
        ++drained;
    }
    diagDrainedTotal.fetch_add (drained, std::memory_order_relaxed);
    diagRingSize.store ((std::uint32_t) snapshotRing.size(), std::memory_order_relaxed);
    const std::uint32_t timerTicks = diagTimerCount.fetch_add (1u, std::memory_order_relaxed);

    // 诊断日志（仅设置 CASTMETER_DIAG 时启用；消息线程允许 IO）
    static const bool diagEnabled = std::getenv ("CASTMETER_DIAG") != nullptr;
    if (diagEnabled && timerTicks % 30u == 0u) // 每秒一条
    {
        if (std::FILE* file = std::fopen ("/tmp/castmeter_diag.log", "a"))
        {
            std::fprintf (file,
                          "timer=%u publish=%u ring=%u drained=%u buf=%d ready=%d "
                          "engCh=%d procCh=%u sr=%.0f blk=%d\n",
                          timerTicks,
                          diagPublishCount.load (std::memory_order_relaxed),
                          diagRingSize.load (std::memory_order_relaxed),
                          diagDrainedTotal.load (std::memory_order_relaxed),
                          getHistory().size(),
                          (int) engineReady.load (std::memory_order_relaxed),
                          loudnessEngine.getNumChannels(),
                          diagBufferChannels.load (std::memory_order_relaxed),
                          currentSampleRate.load (std::memory_order_relaxed),
                          currentBlockSize.load (std::memory_order_relaxed));
            std::fclose (file);
        }
    }
}

void CastMeterAudioProcessor::resetMeasurement()
{
    // 【消息线程】重置按钮：
    // 引擎走双缓冲重置协议（音频线程下一块开头切换）；历史与显示立即清空。
    loudnessEngine.resetRequest();
    historyBuffer.clear();

    momentaryLufsDb.store  (invalidFloat, std::memory_order_relaxed);
    shortTermLufsDb.store  (invalidFloat, std::memory_order_relaxed);
    integratedLufsDb.store (invalidFloat, std::memory_order_relaxed);
    truePeakMaxDbtp.store  (invalidFloat, std::memory_order_relaxed);
    samplePeakDbfs.store   (invalidFloat, std::memory_order_relaxed);
    channelPeakDbfsL.store (invalidFloat, std::memory_order_relaxed);
    channelPeakDbfsR.store (invalidFloat, std::memory_order_relaxed);
    lraLufs.store          (invalidFloat, std::memory_order_relaxed);
    plrDb.store            (invalidFloat, std::memory_order_relaxed);
    psrDb.store            (invalidFloat, std::memory_order_relaxed);
    crestDb.store          (invalidFloat, std::memory_order_relaxed);
    maxMomentaryLufsDb.store (invalidFloat, std::memory_order_relaxed);
    maxShortTermLufsDb.store (invalidFloat, std::memory_order_relaxed);
    integratedSeconds.store  (0.0, std::memory_order_relaxed);
}

std::uint64_t CastMeterAudioProcessor::snapshotDroppedCount() const noexcept
{
    return snapshotRing.droppedCount();
}

juce::AudioProcessorEditor* CastMeterAudioProcessor::createEditor()
{
    return new CastMeterAudioProcessorEditor (*this);
}

//==============================================================================
void CastMeterAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    // 参数 + 界面偏好 + 窗口大小，随宿主工程保存
    auto state = apvts.copyState();
    state.setProperty ("savedWindowW", getSavedWindowWidth(), nullptr);
    state.setProperty ("savedWindowH", getSavedWindowHeight(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void CastMeterAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            syncFromParameters(); // replaceState 不逐参数回调，手动同步镜像
        }
    }
}

//==============================================================================
// JUCE 宿主/独立应用创建插件实例的入口
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CastMeterAudioProcessor();
}
