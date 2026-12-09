#pragma once

// CastMeter 测量核心。
//
// 封装 libebur128：对外只暴露 prepare / process / resetRequest / getSnapshot，
// 不暴露任何 libebur128 类型，便于日后替换自研实现或编译为 OBS 原生滤镜。
//
// 线程模型：
//   - prepare / serviceStandby / resetRequest ：初始化线程或界面线程
//   - process / getSnapshot ：音频线程，且满足音频线程纪律：
//     无内存分配、无锁、无 IO、不抛异常（依据见 .cpp 顶部核查注释）
//
// 重置机制（重要设计依据）：
//   libebur128 v1.2.6 没有公开 reset API（已核查 ebur128.h / ebur128.c），
//   就地重置只能 destroy + init，涉及分配释放，禁止出现在音频线程。
//   因此采用双缓冲引擎交换：
//     1) 界面线程 resetRequest() 递增重置代号；
//     2) 界面线程 serviceStandby() 把"非活动槽位"重建为新状态并登记代号；
//     3) 音频线程在 process 开头检查：备用槽位代号已最新则原子切换活动槽位，
//        旧状态由界面线程下次 serviceStandby() 时销毁重建（延迟释放）。
//   若两次重置间隔小于界面重建耗时，第二次请求会被合并（显示短暂滞留，可接受）。
//
// 无效值语义：数据不足（如 I 在 400ms 前）或读数非有限时，
// 一律返回 invalidDb（-INFINITY），界面据此显示 "--"。

#include <cstddef>
#include <limits>

namespace castmeter::core
{
class LoudnessEngine
{
public:
    struct Snapshot
    {
        static constexpr double invalidDb = -std::numeric_limits<double>::infinity();

        double momentaryLufs   = invalidDb; // M：400ms 窗口
        double shortTermLufs   = invalidDb; // S：3s 窗口
        double integratedLufs  = invalidDb; // I：两级门限门控
        double lraLufs         = invalidDb; // LRA，LU（EBU Tech 3342）
        double truePeakMaxDbtp = invalidDb; // 自上次重置以来的 True Peak 最大值（dBTP）
        double samplePeakDbfs  = invalidDb; // 自上次 getSnapshot 的窗口采样峰值（dBFS）
        double channelPeakDbfs[2] { invalidDb, invalidDb }; // L/R 声道窗口峰值（单声道仅 [0]；界面立体声电平表用）
        double crestDb         = invalidDb; // 峰值/RMS，dB（3s 滑动 RMS）
        double maxMomentaryLufs   = invalidDb; // 自上次重置的 M 最大值
        double maxShortTermLufs   = invalidDb; // 自上次重置的 S 最大值
        double integratedSeconds  = 0.0;       // 自上次重置的累计计时
    };

    LoudnessEngine();
    ~LoudnessEngine();

    LoudnessEngine (const LoudnessEngine&) = delete;
    LoudnessEngine& operator= (const LoudnessEngine&) = delete;

    /** 构建/重建内部状态（两个槽位的 libebur128 状态 + 交织缓冲）。
        仅初始化线程调用（prepareToPlay）。maxBlockFrames 为 process 可能收到的
        最大块长；超过时引擎内部按该容量分块，不额外分配。
        @return false 表示初始化失败，引擎保持不可用（process 安全空操作）。 */
    bool prepare (double sampleRateHz, int numChannels, size_t maxBlockFrames);

    /** 【音频线程】处理一组 planar 声道指针（float）。
        契约：channelPointers 含 getNumChannels() 个有效指针，长度 numFrames。
        引擎未 prepare 时安全空操作。 */
    void process (const float* const* channelPointers, size_t numFrames) noexcept;

    /** 【界面线程】请求重置：I / TruePeak 最大值 / 窗口峰值回到无效状态。
        实际切换发生在音频线程的下一个 process 开头。 */
    void resetRequest() noexcept;

    /** 【界面线程】重建非活动槽位（30Hz Timer 或 resetRequest 后调用均可）。
        幂等；耗时几毫秒，不要在音频线程调用。 */
    void serviceStandby() noexcept;

    /** 【音频线程】读取当前快照（约每 100ms 调用一次）。
        纯计算：直方图门控为 O(1000 桶)，窗口能量为 O(窗口样本数)。 */
    Snapshot getSnapshot() noexcept;

    // LRA 的短时块统计与 Crest 的滑动 RMS 均按 100ms 块组织：30 × 100ms = 3s
    static constexpr int kRmsBlocks = 30;

    double getSampleRateHz() const noexcept;
    int getNumChannels() const noexcept;
    bool isPrepared() const noexcept;

private:
    void ensureActiveSlot() noexcept; // 音频线程专用：必要时切换活动槽位
    void destroySlots() noexcept;
    void warmupSlot (int slotIndex) noexcept;

    struct Impl;
    Impl* impl = nullptr; // Pimpl：头文件不暴露 ebur128.h
};
}
