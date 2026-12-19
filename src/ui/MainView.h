// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "devices/Endpoints.h"
#include "ui/Settings.h"
#include "ui/Widgets.h"
#include "wasapi/Session.h"
#include <memory>
#include <optional>

namespace voicecore::ui {

class Backdrop;
class ToolWindow;
class SettingsPanel;

// The whole mixer window content. Owns the audio Session and is the only place that talks to it.
class MainView final : public juce::Component, private juce::Timer, private juce::ChangeListener {
public:
    MainView();
    ~MainView() override;
    void resized() override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void retranslate();
    void refresh();
    void populate();
    void start();
    void stop();
    void applyState();
    void applyMonitorGain();
    void persistSettings();
    void setMute(bool);
    void toggleMonitor();
    juce::String statusText() const;
    juce::String diagnosticsText() const;
    std::wstring selection(const juce::ComboBox&) const;
    void showSettings();
    void showDiagnostics();

    VoiceLook look_;
    ComApartment com_{COINIT_APARTMENTTHREADED};
    Session session_;
    Catalog catalog_;
    Snapshot latest_;
    ResourceMeter resourceMeter_;
    ResourceSample resources_;
    int nextResource_{}, diagnosticsTick_{};
    std::optional<Str> message_;
    bool monitorOn_{}, routeHasMonitor_{}, wasActive_{};
    float scale_{1.0f};
    unsigned period_{256}, channel_{};
    AudioSettings settings_;

    std::unique_ptr<Backdrop> backdrop_;
    StatusLed engineLed_;
    juce::Label statusLabel_;
    juce::ComboBox preset_;
    IconButton settingsButton_;

    juce::Label inputLabel_, mainLabel_, monitorLabel_;
    juce::ComboBox input_, main_, monitor_;
    IconButton refreshButton_, startStop_;

    ChannelStrip mic_{12, Str::inputLevel}, out_{12, Str::outputLevel}, mon_{0, Str::monitorVolume};
    KnobModule timbre_[6]{{Str::bass, false, true}, {Str::mids, false, true}, {Str::treble, false, true},
                          {Str::brightness, false, true}, {Str::pitch, false, true}, {Str::formant, false, true}};
    KnobModule processing_[5]{{Str::bassBoost, true, false}, {Str::compressor, true, false}, {Str::gate, true, false},
                              {Str::deesser, true, false}, {Str::reverb, true, false}};

    IconLabel rate_{&images().waveform}, buffer_{&images().buffer}, cpu_{&images().cpu}, latency_{nullptr};
    IconButton diagnosticsButton_;

    std::unique_ptr<ToolWindow> settingsWindow_, diagnosticsWindow_;
    SettingsPanel* settingsPanel_{};
    juce::TextEditor* diagnosticsText_{};
    juce::TooltipWindow tooltips_{this, 500};
};

} // namespace voicecore::ui
