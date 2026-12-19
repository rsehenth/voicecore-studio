// SPDX-License-Identifier: AGPL-3.0-only
#include "ui/Settings.h"
#include <algorithm>
#include <cmath>

namespace voicecore::ui {

juce::PropertiesFile::Options settingsStorage() {
    juce::PropertiesFile::Options options;
    options.applicationName = "VoiceCore Studio";
    options.folderName = "VoiceCore Studio";
    options.filenameSuffix = ".settings";
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    return options;
}

AudioSettings loadAudioSettings() {
    juce::PropertiesFile file(settingsStorage());
    AudioSettings settings;
    settings.inputId = file.getValue("inputId");
    settings.mainId = file.getValue("mainId");
    settings.monitorId = file.getValue("monitorId");
    const double db = file.getDoubleValue("monitorDb", defaultMonitorDb);
    settings.monitorDb = std::clamp(std::isfinite(db) ? db : defaultMonitorDb, -60.0, 0.0);
    const int period = file.getIntValue("buffer", 256);
    settings.period = period == 64 || period == 128 || period == 256 || period == 512
        ? static_cast<unsigned>(period) : 256u;
    const int channel = file.getIntValue("captureChannel", 0);
    settings.captureChannel = static_cast<unsigned>(std::clamp(channel, 0, 32));
    return settings;
}

void saveAudioSettings(const AudioSettings& settings) {
    juce::PropertiesFile file(settingsStorage());
    file.setValue("inputId", settings.inputId);
    file.setValue("mainId", settings.mainId);
    file.setValue("monitorId", settings.monitorId);
    file.setValue("monitorDb", settings.monitorDb);
    file.setValue("buffer", static_cast<int>(settings.period));
    file.setValue("captureChannel", static_cast<int>(settings.captureChannel));
    file.saveIfNeeded();
}

} // namespace voicecore::ui
