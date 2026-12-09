cmake_minimum_required(VERSION 3.22)

# CMake 4.x 兼容：允许较老的三方项目（如 libebur128）按 3.5 策略解析
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

# 版本号规则：问题修复加末位（0.6.1），新功能加次位（0.7.0）；与 src/core/CoreInfo.h 保持一致
project(CastMeter VERSION 0.6.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# core 静态库要链进 VST3 动态库，必须 PIC
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Windows 静态链接 MSVC 运行库（免装 VC Redist）
if (MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    # 源码含中文注释/字符串，MSVC 统一按 UTF-8 处理
    add_compile_options(/utf-8)
endif()

#  编译开关。
# 必须全局定义：这些宏在编译 JUCE 模块自身时也要生效，仅挂在插件目标上不够。
add_compile_definitions(
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

# Windows 写系统目录需管理员权限，普通终端构建会在复制步骤报错，故 Windows 默认 OFF
if (WIN32)
    option(CASTMETER_COPY_PLUGIN "构建后复制 VST3 到系统插件目录（便于 Reaper/OBS 实测）" OFF)
else()
    option(CASTMETER_COPY_PLUGIN "构建后复制 VST3 到系统插件目录（便于 Reaper/OBS 实测）" ON)
endif()
option(CASTMETER_OSX_UNIVERSAL "macOS 构建 arm64;x86_64 通用二进制（发布用，见）" OFF)

#  发布工程：代码签名（可选，不填则跳过/ad-hoc）
set(CASTMETER_CODESIGN_IDENTITY "-" CACHE STRING
    "macOS codesign identity（'-' = ad-hoc；发布填 Developer ID Application: ...）")
set(CASTMETER_SIGNTOOL_PATH "" CACHE STRING "Windows signtool.exe 完整路径（空 = 跳过签名）")
set(CASTMETER_SIGN_PFX "" CACHE STRING "Windows 签名证书 PFX 路径（空 = 跳过签名）")
set(CASTMETER_SIGN_PFX_PASSWORD "" CACHE STRING "Windows 签名证书密码")
set(CASTMETER_SIGN_TIMESTAMP "http://timestamp.digicert.com" CACHE STRING "RFC3161 时间戳服务器")

#  体积/性能（启用）：Release 全量 LTO + 死代码剔除 + 符号隐藏。
# 置于 FetchContent_MakeAvailable 之前，使 JUCE/三方目标一并生效。
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON) # MSVC /GL+/LTCG，Clang/GCC -flto
if (MSVC)
    add_link_options("$<$<CONFIG:Release>:/OPT:REF>" "$<$<CONFIG:Release>:/OPT:ICF>")
else()
    add_compile_options("$<$<CONFIG:Release>:-fvisibility=hidden>"
                        "$<$<CONFIG:Release>:-ffunction-sections>"
                        "$<$<CONFIG:Release>:-fdata-sections>")
    if (APPLE)
        add_link_options("$<$<CONFIG:Release>:-Wl,-dead_strip>")
    else()
        add_link_options("$<$<CONFIG:Release>:-Wl,--gc-sections>")
    endif()
endif()

# Windows 限定：JUCE 的 juceaide 在非 ASCII 路径下生成 .rc 资源时会崩溃，
# 在 configure 阶段提前拦截并给出明确指引（详见 docs/BUILD.md「Windows 已知问题」）
if (WIN32)
    foreach (_castmeter_dir "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
        if (_castmeter_dir MATCHES "[^ -~]")
            message(FATAL_ERROR
                "构建路径包含非 ASCII 字符：${_castmeter_dir}\n"
                "JUCE juceaide 在 Windows 非 ASCII 路径下会崩溃，"
                "请把项目放在纯英文路径（如 D:\\dev\\castmeter）。")
        endif()
    endforeach()
endif()

# ==============================================================================
# 三方依赖
# ==============================================================================
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    TRUE)
FetchContent_Declare(libebur128
    GIT_REPOSITORY https://github.com/jiixyj/libebur128.git
    GIT_TAG        v1.2.6
    GIT_SHALLOW    TRUE)
FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.16.1
    GIT_SHALLOW    TRUE)

# libebur128 / Catch2 一律静态链接。
# 用 CACHE FORCE：libebur128 自己会 option(BUILD_SHARED_LIBS ON)，且因 cmake_minimum_required
# 过低走 CMP0077 旧行为，普通变量会被其覆盖。
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared libraries" FORCE)

FetchContent_MakeAvailable(JUCE libebur128 Catch2)

# macOS 部署目标；发布阶段加 -DCASTMETER_OSX_UNIVERSAL=ON 出通用二进制
if (APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS deployment target" FORCE)
    if (CASTMETER_OSX_UNIVERSAL)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()

# ==============================================================================
# CastMeterCore：纯 C++ 测量核心，禁止依赖 JUCE
# 起在此加入 LoudnessEngine 等
# ==============================================================================
add_library(CastMeterCore STATIC
    src/core/Db.cpp
    src/core/LoudnessEngine.cpp
    src/core/HistoryBuffer.cpp)
target_include_directories(CastMeterCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(CastMeterCore PRIVATE ${libebur128_SOURCE_DIR}/ebur128) # 仅实现文件需要
target_link_libraries(CastMeterCore PRIVATE ebur128) # 静态库会传递链接依赖给下游

# ==============================================================================
# 插件目标：VST3 + Standalone
# ==============================================================================
juce_add_plugin(CastMeter
    COMPANY_NAME              "CastMeter"
    BUNDLE_ID                 "com.castmeter.plugin"
    PLUGIN_MANUFACTURER_CODE  "Obmt"
    PLUGIN_CODE               "ObMt"
    FORMATS                   "VST3" "Standalone"
    PRODUCT_NAME              "CastMeter"
    DESCRIPTION               "Live streaming LUFS meter for OBS"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    COPY_PLUGIN_AFTER_BUILD   ${CASTMETER_COPY_PLUGIN}
    VST3_CATEGORIES           "Fx")

target_sources(CastMeter PRIVATE
    src/plugin/PluginProcessor.cpp
    src/plugin/PluginEditor.cpp
    src/ui/MeterBar.cpp
    src/ui/ChannelMeter.cpp
    src/ui/NumericPanel.cpp
    src/ui/HistoryGraph.cpp)

# 自定义 Standalone 应用（修正输入静音默认值，见文件头注释）。
# 仅编译进 Standalone 目标；JucePlugin_Build_Standalone 下该文件提供 juce_CreateApplication。
target_sources(CastMeter_Standalone PRIVATE src/app/StandaloneApp.cpp)
target_compile_definitions(CastMeter_Standalone PRIVATE
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
    CASTMETER_PROJECT_NAME="${PROJECT_NAME}"
    CASTMETER_PROJECT_VERSION="${PROJECT_VERSION}")

target_link_libraries(CastMeter
    PRIVATE
        CastMeterCore
        #  模块清单（不使用 juce_dsp / juce_opengl / juce_gui_extra）
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_devices
        juce::juce_audio_basics
        juce::juce_data_structures
        juce::juce_gui_basics
        juce::juce_graphics
        juce::juce_events
        juce::juce_core
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
        # 体积/性能项（LTO、隐藏符号、dead_strip 等）按 在启用

# ==============================================================================
# 单元测试（Catch2，仅测试目标使用）
# ==============================================================================
enable_testing()

add_executable(CastMeterTests
    tests/test_smoke.cpp
    tests/test_engine.cpp
    tests/test_history.cpp)
target_link_libraries(CastMeterTests
    PRIVATE
        CastMeterCore
        ebur128
        Catch2::Catch2WithMain)
target_include_directories(CastMeterTests PRIVATE ${libebur128_SOURCE_DIR}/ebur128)
add_test(NAME CastMeterTests COMMAND CastMeterTests)

# ==============================================================================
# macOS Standalone 麦克风权限：
# JUCE 生成的 Info.plist 无 NSMicrophoneUsageDescription 时，macOS 会静默拒绝
# 音频输入（无弹窗、输入恒为零）。Makefile 流程无官方 plist 注入 API，
# 构建后用 PlistBuddy 写入（Add 失败则 Set，幂等）。
# ==============================================================================
if (APPLE)
    set(_castmeter_standalone_plist
        "${CMAKE_BINARY_DIR}/CastMeter_artefacts/$<CONFIG>/Standalone/CastMeter.app/Contents/Info.plist")
    set(_castmeter_mic_usage
        "CastMeter 需要访问音频输入设备（麦克风或虚拟声卡），用于测量直播响度。")
    add_custom_command(TARGET CastMeter_Standalone POST_BUILD
        COMMAND ${CMAKE_COMMAND}
                -DPLIST=${_castmeter_standalone_plist}
                "-DUSAGE=${_castmeter_mic_usage}"
                -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/InjectMicUsagePlist.cmake
        # 应用图标：icns 进 Resources，Info.plist 注册 CFBundleIconFile
        COMMAND ${CMAKE_COMMAND} -E copy
                ${CMAKE_CURRENT_SOURCE_DIR}/assets/AppIcon.icns
                "${CMAKE_BINARY_DIR}/CastMeter_artefacts/$<CONFIG>/Standalone/CastMeter.app/Contents/Resources/AppIcon.icns"
        COMMAND ${CMAKE_COMMAND}
                -DPLIST=${_castmeter_standalone_plist}
                -DKEY=CFBundleIconFile
                -DVALUE=AppIcon
                -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/SetPlistKey.cmake
        COMMAND ${CMAKE_COMMAND}
                -DPLIST=${_castmeter_standalone_plist}
                -DKEY=CFBundleIconName
                -DVALUE=AppIcon
                -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/SetPlistKey.cmake
        # 签名：TCC 以签名识别应用，未签名 bundle 的麦克风弹窗不可靠；
        # 必须在 plist 注入与图标写入之后执行（签名会封存这些内容）。
        # 默认 ad-hoc（'-'）；发布时设 CASTMETER_CODESIGN_IDENTITY 为 Developer ID
        COMMAND /usr/bin/codesign --force --sign "${CASTMETER_CODESIGN_IDENTITY}"
                "${CMAKE_BINARY_DIR}/CastMeter_artefacts/$<CONFIG>/Standalone/CastMeter.app"
        # 自检：链接规则被重跑时（如构建中断/重配置）会把 Info.plist 重写回
        # 干净模板，注入与签名随之丢失，半截产物曾静默装进 /Applications 导致
        # macOS 拒绝麦克风（v0.6.2 前的教训）。校验失败直接构建报错。
        COMMAND /usr/bin/codesign --verify --deep
                "${CMAKE_BINARY_DIR}/CastMeter_artefacts/$<CONFIG>/Standalone/CastMeter.app"
        COMMAND /usr/libexec/PlistBuddy -c "Print :NSMicrophoneUsageDescription"
                "${_castmeter_standalone_plist}"
        COMMENT "注入权限声明/应用图标 + 签名 + 自检 -> CastMeter.app")

    # VST3 也签名（发布硬性要求；ad-hoc 即可进宿主）
    add_custom_command(TARGET CastMeter_VST3 POST_BUILD
        COMMAND /usr/bin/codesign --force --sign "${CASTMETER_CODESIGN_IDENTITY}"
                "${CMAKE_BINARY_DIR}/CastMeter_artefacts/$<CONFIG>/VST3/CastMeter.vst3"
        COMMAND /usr/bin/codesign --verify
                "${CMAKE_BINARY_DIR}/CastMeter_artefacts/$<CONFIG>/VST3/CastMeter.vst3"
        COMMENT "签名 + 自检 -> CastMeter.vst3")
endif()

# ==============================================================================
# 便捷目标：把 Standalone 应用安装到 /Applications（仅 macOS，手工执行）
# 用法：cmake --build build --target install_standalone
# ==============================================================================
if (APPLE)
    add_custom_target (install_standalone
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_BINARY_DIR}/CastMeter_artefacts/$<CONFIG>/Standalone/CastMeter.app"
                "/Applications/CastMeter.app"
        DEPENDS CastMeter_Standalone
        COMMENT "安装 CastMeter.app -> /Applications")
endif()

# ==============================================================================
#  发布工程：Windows 代码签名（可选，填 CASTMETER_SIGN_PFX 后启用）
# ==============================================================================
if (WIN32 AND CASTMETER_SIGN_PFX)
    add_custom_command(TARGET CastMeter_VST3 POST_BUILD
        COMMAND "${CASTMETER_SIGNTOOL_PATH}" sign
                /fd SHA256 /td SHA256
                /tr "${CASTMETER_SIGN_TIMESTAMP}"
                /f "${CASTMETER_SIGN_PFX}" /p "${CASTMETER_SIGN_PFX_PASSWORD}"
                "$<TARGET_FILE:CastMeter_VST3>"
        COMMENT "signtool 签名 -> CastMeter.vst3")
    add_custom_command(TARGET CastMeter_Standalone POST_BUILD
        COMMAND "${CASTMETER_SIGNTOOL_PATH}" sign
                /fd SHA256 /td SHA256
                /tr "${CASTMETER_SIGN_TIMESTAMP}"
                /f "${CASTMETER_SIGN_PFX}" /p "${CASTMETER_SIGN_PFX_PASSWORD}"
                "$<TARGET_FILE:CastMeter_Standalone>"
        COMMENT "signtool 签名 -> CastMeter.exe")
endif()
