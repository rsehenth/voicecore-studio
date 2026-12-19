// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace voicecore::ui {

inline constexpr double defaultMonitorDb = -16.478174818886376;

struct AudioSettings {
    juce::String inputId, mainId, monitorId;
    double monitorDb{defaultMonitorDb};
    unsigned period{256};
    unsigned captureChannel{};
};

juce::PropertiesFile::Options settingsStorage();
AudioSettings loadAudioSettings();
void saveAudioSettings(const AudioSettings&);

} // namespace voicecore::ui
