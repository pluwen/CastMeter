/*
  CastMeter 自定义 Standalone 应用。
  仅编译进 CastMeter_Standalone 目标（CMakeLists target_compile_definitions +
  target_sources 门控），不影响 VST3。

  为什么自定义：JUCE 默认 Standalone 会静音音频输入（防 FX 插件反馈，见
  StandalonePluginHolder::muteInput 默认 true）。对纯测量工具这是错误默认——
  首次启动必然满屏 "--"。本文件把输入默认改为开启；反馈风险由编辑器的
  「输出静音」开关默认开启规避（麦克风→扬声器不回送，测量照常）。

  仅首次运行改默认（settings 无 shouldMuteInput 键时），尊重用户已保存的选择。
  设备选择/窗口位置等其余持久化仍由 JUCE 内置（audioSetup / windowX/Y）。
*/

#include <juce_core/system/juce_TargetPlatform.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace
{
class CastMeterStandaloneApp final : public juce::JUCEApplication
{
public:
    CastMeterStandaloneApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = CASTMETER_PROJECT_NAME;
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        options.folderName          = "";
        appProperties.setStorageParameters (options);
    }

    const juce::String getApplicationName() override    { return CASTMETER_PROJECT_NAME; }
    const juce::String getApplicationVersion() override { return CASTMETER_PROJECT_VERSION; }
    bool moreThanOneInstanceAllowed() override          { return true; }
    void anotherInstanceStarted (const juce::String&) override {}

    juce::StandaloneFilterWindow* createWindow()
    {
        return new juce::StandaloneFilterWindow (
            getApplicationName(),
            juce::LookAndFeel::getDefaultLookAndFeel().findColour (
                juce::ResizableWindow::backgroundColourId),
            createPluginHolder());
    }

    std::unique_ptr<juce::StandalonePluginHolder> createPluginHolder()
    {
        auto holder = std::make_unique<juce::StandalonePluginHolder> (
            appProperties.getUserSettings(),
            false,
            juce::String {},
            nullptr,
            juce::Array<juce::StandalonePluginHolder::PluginInOuts> {},
            false); // autoOpenMidiDevices

        // 首次运行：输入默认开启（其余逻辑见文件头注释）
        if (auto* settings = holder->settings.get())
            if (! settings->containsKey ("shouldMuteInput"))
                holder->getMuteInputValue().setValue (false);

        return holder;
    }

    void initialise (const juce::String&) override
    {
        mainWindow = juce::rawToUniquePtr (createWindow());
        if (mainWindow != nullptr)
            mainWindow->setVisible (true);
    }

    void shutdown() override
    {
        pluginHolder = nullptr;
        mainWindow = nullptr;
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (pluginHolder != nullptr)
            pluginHolder->savePluginState();
        if (mainWindow != nullptr)
            mainWindow->pluginHolder->savePluginState();

        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            juce::Timer::callAfterDelay (100, []()
            {
                if (auto app = juce::JUCEApplicationBase::getInstance())
                    app->systemRequestedQuit();
            });
        }
        else
        {
            quit();
        }
    }

protected:
    juce::ApplicationProperties appProperties;
    std::unique_ptr<juce::StandaloneFilterWindow> mainWindow;

private:
    std::unique_ptr<juce::StandalonePluginHolder> pluginHolder;
};
} // namespace

// JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 时（本目标已定义），此宏展开为
// juce_CreateApplication() 定义；入口点（main/WinMain）仍由
// juce_audio_plugin_client_Standalone.cpp 提供（其会绑定 createInstance 到本函数）
START_JUCE_APPLICATION (CastMeterStandaloneApp)
