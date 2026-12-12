#include "MainComponent.h"

#include <juce_gui_extra/juce_gui_extra.h>

class TB3EditorApplication final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "TB-3 Standalone Editor"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const juce::String&) override {
        juce::String offlineError;
        if (!tb3::app::configureOfflineDataDirectory(getCommandLineParameterArray(), offlineError)) {
            juce::NativeMessageBox::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Ungültiger Offline-Datenordner", offlineError);
            quit();
            return;
        }
        const bool diagnostics = getCommandLineParameterArray().contains("--diagnostics");
        window_ = std::make_unique<Window>(getApplicationName(), diagnostics);
    }
    void shutdown() override { window_.reset(); }
    void systemRequestedQuit() override { quit(); }

private:
    class Window final : public juce::DocumentWindow {
    public:
        Window(const juce::String& name, bool diagnostics)
            : DocumentWindow(name, juce::Colour(0xff111313), allButtons) {
            setUsingNativeTitleBar(true);
            auto* content = new MainComponent(diagnostics);
            setContentOwned(content, true);
            setResizable(true, true);
            setResizeLimits(720, 480, 2200, 1400);
            centreWithSize(1280, 760);
            setVisible(true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window_;
};

START_JUCE_APPLICATION(TB3EditorApplication)

