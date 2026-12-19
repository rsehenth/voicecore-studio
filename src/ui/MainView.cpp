// SPDX-License-Identifier: AGPL-3.0-only
#include "ui/MainView.h"
#include <algorithm>
#include <cmath>
#include <functional>

namespace voicecore::ui {
namespace {

using juce::String;

String dash() { return String::fromUTF8("\xe2\x80\x94"); }
String sep() { return String::fromUTF8("  \xc2\xb7  "); }
String number(double value, int places = 1) { return String(value, places); }
String count(std::uint64_t value) { return String(static_cast<juce::uint64>(value)); }

Str routeMessage(const wchar_t* issue) {
    if (issue == routeIssue::input) return Str::errInput;
    if (issue == routeIssue::main) return Str::errMain;
    if (issue == routeIssue::loop) return Str::errLoop;
    if (issue == routeIssue::monitor) return Str::errMonitor;
    if (issue == routeIssue::monitorDistinct) return Str::errMonitorDistinct;
    return Str::startFailed;
}

String stateName(State state) {
    switch (state) {
        case State::opening: return tr(Str::engineOpening);
        case State::running: return tr(Str::engineRunning);
        case State::recovering: return tr(Str::engineRecovering);
        case State::failed: return tr(Str::engineFailed);
        case State::idle:
        case State::stopped: break;
    }
    return tr(Str::engineIdle);
}

String stageName(Stage stage) {
    switch (stage) {
        case Stage::catalog: return tr(Str::stageCatalog);
        case Stage::route: return tr(Str::stageRoute);
        case Stage::capture: return tr(Str::stageCapture);
        case Stage::main: return tr(Str::mainOutput);
        case Stage::monitor: return tr(Str::stageMonitor);
        case Stage::wait: return tr(Str::stageWait);
        case Stage::none: break;
    }
    return {};
}

String streamSummary(Str name, const StreamInfo& stream) {
    if (!stream.rate)
        return tr(name) + sep() + dash();
    return tr(Str::diagStream, {tr(name), String(stream.rate), String(stream.channels), String(stream.period),
                                number(1000.0 * stream.period / stream.rate, 2), String(stream.buffer)})
        + (stream.defaultPeriod ? tr(Str::diagDefaultPeriod) : String{});
}

} // namespace

struct PanelSpec {
    enum class Kind { strip, section, sub } kind{};
    juce::Rectangle<int> bounds;
    Str title{};
    const juce::Image* icon{};
    bool pendingNote{};
};

// Static artwork (panels, titles, logo). Buffered, so the 30 Hz meter updates never repaint it.
class Backdrop final : public juce::Component {
public:
    Backdrop() {
        setBufferedToImage(true);
        setInterceptsMouseClicks(false, false);
    }

    float scale{1.0f};
    juce::Rectangle<int> header, routing, footer, logoArea;
    std::vector<PanelSpec> panels;

    void paint(juce::Graphics& g) override {
        const float s = scale;
        const auto full = getLocalBounds().toFloat();
        g.setGradientFill(juce::ColourGradient(colour::background.brighter(0.05f), 0.0f, 0.0f,
                                               colour::background.darker(0.25f), 0.0f, full.getHeight(), false));
        g.fillAll();
        g.setColour(colour::panel.withAlpha(0.45f));
        g.fillRect(header);
        g.fillRect(footer);
        g.setColour(colour::border);
        g.fillRect(0, header.getBottom() - 1, getWidth(), 1);
        g.fillRect(0, routing.getBottom() - 1, getWidth(), 1);
        g.fillRect(0, footer.getY(), getWidth(), 1);

        auto logo = logoArea;
        const auto mark = logo.removeFromLeft(logo.getHeight());
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(images().logo, mark.toFloat(), juce::RectanglePlacement::centred);
        g.setColour(colour::text);
        g.setFont(font(27.0f * s, true));
        g.drawText("VoiceCore Studio", logo.withTrimmedLeft(static_cast<int>(10 * s)), juce::Justification::centredLeft, true);

        for (const auto& panel : panels)
            paintPanel(g, panel);
    }

private:
    void paintPanel(juce::Graphics& g, const PanelSpec& panel) const {
        const float s = scale;
        const auto bounds = panel.bounds.toFloat();
        const float radius = 9.0f * s;
        g.setColour(panel.kind == PanelSpec::Kind::sub ? colour::control.withAlpha(0.55f) : colour::panel);
        g.fillRoundedRectangle(bounds, radius);
        g.setColour(colour::border);
        g.drawRoundedRectangle(bounds.reduced(0.5f), radius, 1.0f);
        if (panel.kind == PanelSpec::Kind::sub)
            return;

        if (panel.kind == PanelSpec::Kind::strip) {
            auto title = panel.bounds.reduced(static_cast<int>(14 * s), 0).removeFromTop(static_cast<int>(48 * s));
            const int iconSize = static_cast<int>(24 * s);
            const int textWidth = juce::GlyphArrangement::getStringWidthInt(font(17.0f * s, true), tr(panel.title));
            auto row = title.withSizeKeepingCentre(std::min(title.getWidth(), iconSize + static_cast<int>(10 * s) + textWidth),
                                                   title.getHeight());
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(*panel.icon, row.removeFromLeft(iconSize).withSizeKeepingCentre(iconSize, iconSize).toFloat());
            row.removeFromLeft(static_cast<int>(10 * s));
            g.setColour(colour::text);
            g.setFont(font(17.0f * s, true));
            g.drawText(tr(panel.title), row, juce::Justification::centredLeft, false);
            g.setColour(colour::cyan);
            g.fillRoundedRectangle(static_cast<float>(panel.bounds.getX()) + 14.0f * s,
                                   static_cast<float>(panel.bounds.getY()) + 50.0f * s,
                                   static_cast<float>(panel.bounds.getWidth()) - 28.0f * s, 2.5f * s, 1.0f);
            return;
        }

        const float x = static_cast<float>(panel.bounds.getX()), y = static_cast<float>(panel.bounds.getY());
        g.setColour(colour::cyan);
        g.fillRoundedRectangle(x + 16.0f * s, y + 14.0f * s, 4.0f * s, 24.0f * s, 2.0f);
        g.setColour(colour::text);
        g.setFont(font(22.0f * s, true));
        g.drawText(tr(panel.title), juce::Rectangle<float>(x + 30.0f * s, y + 10.0f * s, 300.0f * s, 32.0f * s),
                   juce::Justification::centredLeft);
        if (panel.pendingNote) {
            g.setColour(colour::textDim);
            g.setFont(font(13.0f * s));
            g.drawText(tr(Str::dspPendingBanner), juce::Rectangle<float>(x + 16.0f * s, y + 10.0f * s,
                       bounds.getWidth() - 32.0f * s, 32.0f * s), juce::Justification::centredRight);
        }
        g.setColour(colour::border);
        g.fillRect(x + 16.0f * s, y + 46.0f * s, bounds.getWidth() - 32.0f * s, 1.0f);
    }
};

class ToolWindow final : public juce::DocumentWindow {
public:
    ToolWindow(Str title, juce::Component* content, bool resizable, juce::LookAndFeel& look)
        : DocumentWindow(tr(title), colour::background, closeButton), title_(title) {
        setLookAndFeel(&look);
        setUsingNativeTitleBar(true);
        setContentOwned(content, true);
        setResizable(resizable, false);
        setIcon(images().logo);
    }
    ~ToolWindow() override { setLookAndFeel(nullptr); }
    void retitle() {
        setName(tr(title_));
        setTitle(getName());
        if (auto* peer = getPeer())
            peer->setTitle(getName()); // native title bar does not follow setName()
    }
    void closeButtonPressed() override { setVisible(false); }
    bool keyPressed(const juce::KeyPress& key) override {
        if (key == juce::KeyPress::escapeKey) {
            closeButtonPressed();
            return true;
        }
        return DocumentWindow::keyPressed(key);
    }
private:
    Str title_;
};

class SettingsPanel final : public juce::Component, private juce::ChangeListener {
public:
    SettingsPanel(unsigned& period, unsigned& channel, std::function<void()> onChanged)
        : period_(period), channel_(channel), onChanged_(std::move(onChanged)) {
        for (auto* label : {&languageLabel_, &channelLabel_, &periodLabel_, &hint_}) {
            label->setColour(juce::Label::textColourId, colour::textDim);
            label->setFont(font(15.0f));
            addAndMakeVisible(*label);
        }
        hint_.setColour(juce::Label::textColourId, colour::amber);
        for (auto* box : {&language_, &channel_box_, &period_box_})
            addAndMakeVisible(*box);
        for (std::size_t index = 0; index < Localization::languages().size(); ++index)
            language_.addItem(String::fromUTF8(Localization::languages()[index].nativeName), static_cast<int>(index) + 1);
        language_.setSelectedId(Localization::get().language() + 1, juce::dontSendNotification);
        language_.onChange = [this] { Localization::get().setLanguage(language_.getSelectedId() - 1); };
        channel_box_.onChange = [this] {
            channel_ = static_cast<unsigned>(std::max(0, channel_box_.getSelectedId() - 1));
            if (onChanged_)
                onChanged_();
        };
        period_box_.onChange = [this] {
            period_ = static_cast<unsigned>(period_box_.getSelectedId());
            if (onChanged_)
                onChanged_();
        };
        Localization::get().addChangeListener(this);
        retranslate();
        setSize(470, 230);
    }
    ~SettingsPanel() override { Localization::get().removeChangeListener(this); }

    void setLocked(bool locked) {
        channel_box_.setEnabled(!locked);
        period_box_.setEnabled(!locked);
        hint_.setVisible(locked);
    }

    void focusFirst() { language_.grabKeyboardFocus(); }

    void paint(juce::Graphics& g) override { g.fillAll(colour::panel); }

    void resized() override {
        auto area = getLocalBounds().reduced(20, 18);
        const std::pair<juce::Label*, juce::Component*> rows[]{
            {&languageLabel_, &language_}, {&channelLabel_, &channel_box_}, {&periodLabel_, &period_box_}};
        for (auto [label, box] : rows) {
            auto row = area.removeFromTop(38);
            label->setBounds(row.removeFromLeft(185));
            box->setBounds(row);
            area.removeFromTop(10);
        }
        hint_.setBounds(area.removeFromTop(28));
    }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { retranslate(); }

    void retranslate() {
        languageLabel_.setText(tr(Str::language), juce::dontSendNotification);
        channelLabel_.setText(tr(Str::captureChannel), juce::dontSendNotification);
        periodLabel_.setText(tr(Str::bufferRequest), juce::dontSendNotification);
        hint_.setText(tr(Str::settingsLocked), juce::dontSendNotification);
        language_.setSelectedId(Localization::get().language() + 1, juce::dontSendNotification);
        channel_box_.clear(juce::dontSendNotification);
        channel_box_.addItem(tr(Str::channelMono), 1);
        for (int index = 1; index <= 32; ++index)
            channel_box_.addItem(tr(Str::channelN, {String(index)}), index + 1);
        channel_box_.setSelectedId(static_cast<int>(channel_) + 1, juce::dontSendNotification);
        period_box_.clear(juce::dontSendNotification);
        for (int frames : {64, 128, 256, 512})
            period_box_.addItem(tr(Str::framesN, {String(frames)}), frames);
        period_box_.setSelectedId(static_cast<int>(period_), juce::dontSendNotification);
        language_.setTitle(tr(Str::language));
        channel_box_.setTitle(tr(Str::captureChannel));
        period_box_.setTitle(tr(Str::bufferRequest));
        language_.setTooltip(tr(Str::languageTip));
        channel_box_.setTooltip(tr(Str::captureChannelTip));
        period_box_.setTooltip(tr(Str::bufferTip));
    }

    unsigned& period_;
    unsigned& channel_;
    std::function<void()> onChanged_;
    juce::Label languageLabel_, channelLabel_, periodLabel_, hint_;
    juce::ComboBox language_, channel_box_, period_box_;
};

MainView::MainView() : backdrop_(std::make_unique<Backdrop>()) {
    settings_ = loadAudioSettings();
    period_ = settings_.period;
    channel_ = settings_.captureChannel;
    setLookAndFeel(&look_);
    const auto& pictures = images();
    addAndMakeVisible(*backdrop_);

    statusLabel_.setInterceptsMouseClicks(false, true);
    preset_.setEnabled(false);
    settingsButton_.setIcons(&pictures.settings);
    settingsButton_.onClick = [this] { showSettings(); };
    startStop_.onClick = [this] { session_.active() ? stop() : start(); };
    refreshButton_.onClick = [this] { refresh(); };
    input_.onChange = main_.onChange = [this] {
        message_.reset();
        settings_.inputId = String(selection(input_).c_str());
        settings_.mainId = String(selection(main_).c_str());
        settings_.monitorId = String(selection(monitor_).c_str());
        persistSettings();
    };
    monitor_.onChange = [this] {
        monitorOn_ = false;
        message_.reset();
        settings_.monitorId = String(selection(monitor_).c_str());
        persistSettings();
        applyState();
    };

    for (auto* component : std::initializer_list<juce::Component*>{
             &engineLed_, &statusLabel_, &preset_, &settingsButton_, &inputLabel_, &mainLabel_, &monitorLabel_,
             &input_, &main_, &monitor_, &refreshButton_, &startStop_, &mic_, &out_, &mon_, &rate_, &buffer_,
             &cpu_, &latency_, &diagnosticsButton_})
        addAndMakeVisible(*component);
    for (auto& module : timbre_)
        addAndMakeVisible(module);
    for (auto& module : processing_)
        addAndMakeVisible(module);
    for (auto* label : {&inputLabel_, &mainLabel_, &monitorLabel_}) {
        label->setColour(juce::Label::textColourId, colour::textDim);
        label->setInterceptsMouseClicks(false, false);
    }

    mic_.button.setIcons(&pictures.mic, &pictures.micMuted);
    out_.button.setIcons(&pictures.speaker, &pictures.speakerMuted);
    mon_.button.setIcons(&pictures.headphones);
    diagnosticsButton_.setIcons(&pictures.diagnostics);
    diagnosticsButton_.onClick = [this] { showDiagnostics(); };
    for (auto* strip : {&mic_, &out_}) {
        strip->button.setClickingTogglesState(true);
        strip->button.onClick = [this, strip] { setMute(strip->button.getToggleState()); };
        strip->fader.setEnabled(false);
    }
    out_.withLimiter = true;
    out_.caption.setVisible(false);
    out_.addAndMakeVisible(out_.limiterLed);
    out_.addAndMakeVisible(out_.limiterLabel);
    mon_.button.setClickingTogglesState(false);
    mon_.button.onClick = [this] { toggleMonitor(); };
    mon_.fader.setRange(-60.0, 0.0, 0.1);
    mon_.fader.setValue(settings_.monitorDb, juce::dontSendNotification);
    mon_.fader.setDoubleClickReturnValue(true, defaultMonitorDb);
    mon_.fader.onValueChange = [this] { applyMonitorGain(); persistSettings(); };
    mon_.fader.setWantsKeyboardFocus(true);

    Localization::get().addChangeListener(this);
    retranslate();
    refresh();
    applyMonitorGain();
    setSize(1180, 740);
    startTimerHz(30);
}

MainView::~MainView() {
    stopTimer();
    Localization::get().removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void MainView::changeListenerCallback(juce::ChangeBroadcaster*) { retranslate(); }

void MainView::retranslate() {
    inputLabel_.setText(tr(Str::microphone), juce::dontSendNotification);
    mainLabel_.setText(tr(Str::mainOutput), juce::dontSendNotification);
    monitorLabel_.setText(tr(Str::monitorOutput), juce::dontSendNotification);
    input_.setTextWhenNothingSelected(tr(Str::selectMic));
    main_.setTextWhenNothingSelected(tr(Str::selectMain));
    monitor_.setTextWhenNothingSelected(tr(Str::selectMonitor));
    input_.setTitle(tr(Str::microphone));
    main_.setTitle(tr(Str::mainOutput));
    monitor_.setTitle(tr(Str::monitorOutput));

    preset_.clear(juce::dontSendNotification);
    preset_.addItem(tr(Str::presetNone), 1);
    preset_.setSelectedId(1, juce::dontSendNotification);
    preset_.setTooltip(tr(Str::presetsPending));
    settingsButton_.setCaption({});
    settingsButton_.setTitle(tr(Str::settings));
    settingsButton_.setTooltip(tr(Str::settings));
    refreshButton_.setCaption(tr(Str::refresh));
    refreshButton_.setTooltip(tr(Str::refreshDevices));

    for (auto* strip : {&mic_, &out_, &mon_})
        strip->retranslate();
    mic_.setTooltip(tr(Str::gainPending));
    out_.setTooltip(tr(Str::gainPending));
    out_.limiterLabel.setTooltip(tr(Str::limiterPending));
    out_.limiterLed.setTooltip(tr(Str::limiterPending));
    mic_.fader.setTooltip(tr(Str::gainPending));
    out_.fader.setTooltip(tr(Str::gainPending));
    mon_.setTooltip(tr(Str::monitorVolumeTip));
    mic_.fader.setTitle(tr(Str::inputGain));
    out_.fader.setTitle(tr(Str::outputLevel));
    mon_.fader.setTitle(tr(Str::monitorVolume));
    mon_.fader.setTooltip(tr(Str::monitorVolumeTip));
    for (auto* strip : {&mic_, &out_}) {
        strip->button.setCaption(tr(Str::mute));
        strip->button.setTooltip(tr(Str::muteTip));
    }
    mon_.button.setCaption(tr(Str::headphones));
    mon_.button.setTooltip(tr(Str::headphonesTip));
    for (auto& module : timbre_)
        module.retranslate();
    for (auto& module : processing_)
        module.retranslate();

    diagnosticsButton_.setCaption(tr(Str::diagnostics));
    latency_.setTooltip(tr(Str::footerLatencyTip));
    cpu_.setTooltip(tr(Str::footerCpuTip));
    populate();
    applyState();
    if (settingsWindow_)
        settingsWindow_->retitle();
    if (diagnosticsWindow_)
        diagnosticsWindow_->retitle();
    backdrop_->repaint();
    timerCallback();
}

std::wstring MainView::selection(const juce::ComboBox& box) const {
    const int id = box.getSelectedId();
    return id > 0 && static_cast<std::size_t>(id) <= catalog_.endpoints.size()
        ? catalog_.endpoints[static_cast<std::size_t>(id - 1)].id : std::wstring{};
}

void MainView::refresh() {
    catalog_ = enumerate();
    populate();
    message_ = FAILED(catalog_.error) ? std::optional<Str>(Str::enumFailed) : std::nullopt;
}

void MainView::populate() {
    const auto saved = [this](const juce::ComboBox& box, const String& persisted) {
        auto current = selection(box);
        return current.empty() ? std::wstring(persisted.toWideCharPointer()) : current;
    };
    const auto inputId = saved(input_, settings_.inputId);
    const auto mainId = saved(main_, settings_.mainId);
    const auto monitorId = saved(monitor_, settings_.monitorId);
    input_.clear(juce::dontSendNotification);
    main_.clear(juce::dontSendNotification);
    monitor_.clear(juce::dontSendNotification);
    for (std::size_t index = 0; index < catalog_.endpoints.size(); ++index) {
        const auto& endpoint = catalog_.endpoints[index];
        const int id = static_cast<int>(index) + 1;
        String name(endpoint.name.c_str());
        if (endpoint.family != VirtualFamily::none)
            name += " [" + tr(Str::virtualTag) + "]";
        const auto duplicate = std::ranges::count_if(catalog_.endpoints, [&](const auto& other) {
            return other.flow == endpoint.flow && other.name == endpoint.name;
        });
        if (duplicate > 1)
            name += " [" + String(endpoint.id.c_str()).getLastCharacters(9) + "]";
        if (endpoint.flow == eCapture) {
            input_.addItem(name, id);
            if (endpoint.id == inputId)
                input_.setSelectedId(id, juce::dontSendNotification);
        } else {
            main_.addItem(name, id);
            if (endpoint.id == mainId)
                main_.setSelectedId(id, juce::dontSendNotification);
            if (endpoint.family == VirtualFamily::none) {
                monitor_.addItem(name, id);
                if (endpoint.id == monitorId)
                    monitor_.setSelectedId(id, juce::dontSendNotification);
            }
        }
    }
}

void MainView::start() {
    if (monitorOn_ && monitor_.getSelectedId() == 0) {
        message_ = Str::selectMonitorFirst;
        return;
    }
    Route route{selection(input_), selection(main_), monitorOn_ ? selection(monitor_) : std::wstring{}, period_,
                channel_};
    if (const auto* error = routeError(catalog_, route)) {
        message_ = routeMessage(error);
        return;
    }
    routeHasMonitor_ = !route.monitor.empty();
    applyMonitorGain();
    if (!session_.start(std::move(route))) {
        routeHasMonitor_ = false;
        message_ = Str::startFailed;
        return;
    }
    message_.reset();
    latest_ = {};
    latest_.state = State::opening;
    applyState();
}

void MainView::stop() {
    session_.requestStop();
    monitorOn_ = false;
    applyState();
}

void MainView::setMute(bool muted) {
    session_.mute(muted);
    mic_.button.setToggleState(muted, juce::dontSendNotification);
    out_.button.setToggleState(muted, juce::dontSendNotification);
}

void MainView::toggleMonitor() {
    if (!session_.active()) {
        if (!monitorOn_ && monitor_.getSelectedId() == 0) {
            message_ = Str::selectMonitorFirst;
            return;
        }
        message_.reset();
        monitorOn_ = !monitorOn_;
    } else if (routeHasMonitor_) {
        monitorOn_ = !monitorOn_;
    }
    applyMonitorGain();
    applyState();
}

// While running, the headphones button silences only the monitor stream; the main output is untouched.
void MainView::applyMonitorGain() {
    const double decibels = mon_.fader.getValue();
    const float linear = decibels <= -59.9 ? 0.0f : static_cast<float>(std::pow(10.0, decibels / 20.0));
    session_.monitorGain(routeHasMonitor_ && !monitorOn_ ? 0.0f : linear);
    mon_.readout.setText(dbText(linear) + " dB");
}

void MainView::persistSettings() {
    settings_.period = period_;
    settings_.captureChannel = channel_;
    settings_.monitorDb = mon_.fader.getValue();
    saveAudioSettings(settings_);
}

void MainView::applyState() {
    const bool active = session_.active();
    if (!active)
        routeHasMonitor_ = false;
    for (auto* box : {&input_, &main_, &monitor_})
        box->setEnabled(!active);
    refreshButton_.setEnabled(!active);
    startStop_.setCaption(tr(active ? Str::stop : Str::start));
    startStop_.setTooltip(tr(active ? Str::stopTip : Str::startTip));
    startStop_.setToggleState(active, juce::dontSendNotification);
    const bool monitorSwitchable = !active || routeHasMonitor_;
    mon_.button.setEnabled(monitorSwitchable);
    mon_.button.setToggleState(monitorOn_, juce::dontSendNotification);
    mon_.button.setTooltip(tr(monitorSwitchable ? Str::headphonesTip : Str::headphonesLocked));
    if (settingsPanel_)
        settingsPanel_->setLocked(active);
}

String MainView::statusText() const {
    String status = message_ ? tr(*message_) : stateName(latest_.state);
    if (FAILED(latest_.error) && !message_)
        status += sep() + stageName(latest_.stage) + " 0x" + String::toHexString(static_cast<int>(latest_.error));
    if (latest_.stage == Stage::capture && latest_.error == E_INVALIDARG)
        status += sep() + tr(Str::checkChannel);
    if (latest_.monitorReset && latest_.state == State::running)
        status += sep() + tr(Str::monitorOff)
                  + (FAILED(latest_.monitorError) ? " 0x" + String::toHexString(static_cast<int>(latest_.monitorError)) : String{});
    return status;
}

String MainView::diagnosticsText() const {
    String text = statusText() + "\n" + tr(Str::diagEngine) + "\n";
    text += streamSummary(Str::diagCapture, latest_.capture) + "\n";
    text += streamSummary(Str::diagMain, latest_.main) + "\n";
    text += streamSummary(Str::diagMonitor, latest_.monitor) + "\n";
    text += tr(Str::diagCpu, {number(resources_.cpuPercent, 2), number(latest_.threadCpu, 2),
                              latest_.mmcss ? tr(Str::diagActive) : dash()}) + "\n";
    text += tr(Str::diagMemory, {number(double(resources_.privateBytes) / 1048576),
                                 number(double(resources_.workingSet) / 1048576)}) + "\n";
    text += tr(Str::diagLatency, {number(latest_.mainEstimateMs, 2), number(latest_.monitorEstimateMs, 2)}) + "\n";
    const Str names[]{Str::diagCapture, Str::diagMain, Str::diagMonitor};
    for (unsigned i = 0; i < 3; ++i) {
        const auto& cb = latest_.callbacks[i];
        text += tr(Str::diagCallback, {tr(names[i]), number(cb.p50Us, 0), number(cb.p95Us, 0), number(cb.p99Us, 0),
                                       number(cb.maxUs, 0), number(cb.p99Budget, 1), count(cb.deadlines)}) + "\n";
    }
    const auto& cq = latest_.captureQueue;
    const auto& mq = latest_.monitorQueue;
    text += tr(Str::diagQueues, {count(cq.fill), count(mq.fill), number(cq.ppm, 0), number(mq.ppm, 0)}) + "\n";
    text += tr(Str::diagUnder, {count(cq.underflows + mq.underflows), count(cq.overflows + mq.overflows),
                                count(cq.inserted + mq.inserted), count(cq.discarded + mq.discarded)}) + "\n";
    text += tr(Str::diagFaults, {count(latest_.discontinuities), count(latest_.renderStarvations),
                                 count(latest_.attempts), count(latest_.recoveries), count(latest_.clips)});
    return text;
}

void MainView::timerCallback() {
    session_.read(latest_);
    if (latest_.monitorReset) {
        monitorOn_ = false;
        routeHasMonitor_ = false;
    }
    applyState();

    mic_.meter.update(latest_.input);
    out_.meter.update(latest_.output);
    mon_.meter.update(latest_.monitorLevel);
    latest_.input = latest_.output = latest_.monitorLevel = {};
    mic_.readout.setText(tr(Str::peak) + " " + dbText(mic_.meter.peakLinear()) + " dB");
    out_.readout.setText(tr(Str::peak) + " " + dbText(out_.meter.peakLinear()) + " dB");

    const auto status = statusText();
    statusLabel_.setText(status, juce::dontSendNotification);
    statusLabel_.setTooltip(status);
    switch (latest_.state) {
        case State::running: engineLed_.setState(Led::green); break;
        case State::opening:
        case State::recovering: engineLed_.setState(Led::cyan); break;
        case State::failed: engineLed_.setState(Led::red); break;
        case State::idle:
        case State::stopped: engineLed_.setState(Led::off); break;
    }

    if (nextResource_-- <= 0) {
        nextResource_ = 14;
        resources_ = resourceMeter_.read();
    }
    const bool running = latest_.state == State::running;
    rate_.setText("48 kHz");
    buffer_.setText(tr(Str::buffer) + ": " + String(running && latest_.main.period ? latest_.main.period : period_));
    cpu_.setText(tr(Str::cpu) + ": " + String(juce::roundToInt(resources_.cpuPercent)) + " %");
    latency_.setText(tr(Str::latency) + ": " + (running ? number(latest_.mainEstimateMs) + " ms" : dash()));

    if (diagnosticsText_ && diagnosticsWindow_->isVisible() && diagnosticsTick_++ % 8 == 0) {
        const auto text = diagnosticsText();
        if (text != diagnosticsText_->getText())
            diagnosticsText_->setText(text, false);
    }
}

void MainView::showSettings() {
    if (!settingsWindow_) {
        settingsPanel_ = new SettingsPanel(period_, channel_, [this] { persistSettings(); });
        settingsWindow_ = std::make_unique<ToolWindow>(Str::settings, settingsPanel_, false, look_);
        settingsWindow_->centreAroundComponent(this, settingsWindow_->getWidth(), settingsWindow_->getHeight());
    }
    settingsPanel_->setLocked(session_.active());
    settingsWindow_->setVisible(true);
    settingsWindow_->retitle();
    settingsWindow_->toFront(true);
    settingsPanel_->focusFirst();
}

void MainView::showDiagnostics() {
    if (!diagnosticsWindow_) {
        auto* editor = new juce::TextEditor;
        editor->setMultiLine(true, false);
        editor->setReadOnly(true);
        editor->setScrollbarsShown(true);
        editor->setFont(juce::Font(juce::FontOptions("Consolas", 15.0f, juce::Font::plain)));
        editor->setSize(900, 340);
        diagnosticsText_ = editor;
        diagnosticsWindow_ = std::make_unique<ToolWindow>(Str::diagTitle, editor, true, look_);
        diagnosticsWindow_->setResizeLimits(520, 240, 1800, 1000);
        diagnosticsWindow_->centreAroundComponent(this, diagnosticsWindow_->getWidth(), diagnosticsWindow_->getHeight());
    }
    diagnosticsTick_ = 0;
    diagnosticsWindow_->setVisible(true);
    diagnosticsWindow_->retitle();
    diagnosticsWindow_->toFront(true);
    diagnosticsText_->grabKeyboardFocus();
}

void MainView::resized() {
    auto bounds = getLocalBounds();
    scale_ = std::clamp(std::min(static_cast<float>(bounds.getWidth()) / 1180.0f,
                                 static_cast<float>(bounds.getHeight()) / 740.0f), 0.8f, 2.2f);
    const float s = scale_;
    const auto px = [s](float value) { return juce::roundToInt(value * s); };
    backdrop_->setBounds(bounds);
    backdrop_->scale = s;
    auto& panels = backdrop_->panels;
    panels.clear();
    const int pad = px(12);

    auto header = bounds.removeFromTop(px(64));
    auto routing = bounds.removeFromTop(px(72));
    auto footer = bounds.removeFromBottom(px(52));
    backdrop_->header = header;
    backdrop_->routing = routing;
    backdrop_->footer = footer;

    auto area = header.reduced(pad, px(10));
    backdrop_->logoArea = area.removeFromLeft(px(320));
    settingsButton_.setBounds(area.removeFromRight(area.getHeight()));
    area.removeFromRight(px(10));
    preset_.setBounds(area.removeFromRight(px(200)));
    area.removeFromRight(px(20));
    engineLed_.setBounds(area.removeFromLeft(px(26)).withSizeKeepingCentre(px(26), px(26)));
    area.removeFromLeft(px(8));
    statusLabel_.setFont(font(15.0f * s));
    statusLabel_.setBounds(area);

    area = routing.reduced(pad, px(8));
    const int rowHeight = px(36);
    auto buttons = area.removeFromRight(px(240));
    refreshButton_.setBounds(buttons.removeFromLeft(px(104)).removeFromBottom(rowHeight));
    buttons.removeFromLeft(pad);
    startStop_.setBounds(buttons.removeFromBottom(rowHeight));
    area.removeFromRight(pad);
    const int group = (area.getWidth() - 2 * pad) / 3;
    const std::pair<juce::Label*, juce::ComboBox*> routes[]{
        {&inputLabel_, &input_}, {&mainLabel_, &main_}, {&monitorLabel_, &monitor_}};
    for (auto [label, box] : routes) {
        auto column = area.removeFromLeft(group);
        area.removeFromLeft(pad);
        label->setFont(font(13.0f * s));
        label->setBounds(column.removeFromTop(px(20)));
        box->setBounds(column.removeFromBottom(rowHeight));
    }

    auto body = bounds.reduced(pad);
    const int stripWidth = std::clamp(static_cast<int>(body.getWidth() * 0.16f), px(150), px(240));
    const auto strip = [&](ChannelStrip& channel, juce::Rectangle<int> rect, Str title, const juce::Image* icon) {
        channel.scale = s;
        channel.setBounds(rect);
        panels.push_back({PanelSpec::Kind::strip, rect, title, icon, false});
    };
    const auto& pictures = images();
    strip(mic_, body.removeFromLeft(stripWidth), Str::micTitle, &pictures.mic);
    body.removeFromLeft(pad);
    strip(mon_, body.removeFromRight(stripWidth), Str::monTitle, &pictures.headphones);
    body.removeFromRight(pad);
    strip(out_, body.removeFromRight(stripWidth), Str::outTitle, &pictures.speaker);
    body.removeFromRight(pad);

    const auto timbreRect = body.removeFromTop(static_cast<int>(body.getHeight() * 0.44f));
    body.removeFromTop(pad);
    panels.push_back({PanelSpec::Kind::section, timbreRect, Str::timbre, nullptr, true});
    panels.push_back({PanelSpec::Kind::section, body, Str::processing, nullptr, true});

    auto row = timbreRect.reduced(pad, 0).withTrimmedTop(px(52)).withTrimmedBottom(pad);
    const int timbreWidth = row.getWidth() / 6;
    for (auto& module : timbre_) {
        module.scale = s;
        module.setBounds(row.removeFromLeft(timbreWidth));
    }
    row = body.reduced(pad, 0).withTrimmedTop(px(54)).withTrimmedBottom(pad);
    const int processingWidth = row.getWidth() / 5;
    for (auto& module : processing_) {
        module.scale = s;
        const auto rect = row.removeFromLeft(processingWidth).reduced(px(5), 0);
        module.setBounds(rect);
        panels.push_back({PanelSpec::Kind::sub, rect, {}, nullptr, false});
    }
    backdrop_->repaint();

    area = footer.reduced(pad, px(8));
    diagnosticsButton_.setBounds(area.removeFromRight(px(190)));
    const std::pair<IconLabel*, int> labels[]{{&rate_, 150}, {&buffer_, 150}, {&cpu_, 130}, {&latency_, 190}};
    for (auto [label, width] : labels)
        label->setBounds(area.removeFromLeft(px(static_cast<float>(width))));
}

} // namespace voicecore::ui
