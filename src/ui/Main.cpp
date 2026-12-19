// SPDX-License-Identifier: AGPL-3.0-only
#include "ui/MainView.h"

namespace {
using namespace voicecore::ui;

class Window final : public juce::DocumentWindow {
public:
    Window() : DocumentWindow("VoiceCore Studio", colour::background, allButtons) {
        setUsingNativeTitleBar(true);
        setContentOwned(new MainView(), true);
        setIcon(images().logo);
        setResizable(true, false);
        setResizeLimits(980, 640, 3840, 2160);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }
    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class Application final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "VoiceCore Studio"; }
    const juce::String getApplicationVersion() override { return "0.2.0"; }
    bool moreThanOneInstanceAllowed() override { return false; }
    void initialise(const juce::String&) override { window_ = std::make_unique<Window>(); }
    void shutdown() override { window_.reset(); }
private:
    std::unique_ptr<Window> window_;
};
} // namespace

START_JUCE_APPLICATION(Application)