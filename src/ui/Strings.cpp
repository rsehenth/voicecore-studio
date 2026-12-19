// SPDX-License-Identifier: AGPL-3.0-only
#include "ui/Strings.h"
#include "ui/Settings.h"
#include <array>

namespace voicecore::ui {
namespace {

constexpr std::array<Language, 2> registry{{{"en-US", "English (en-US)"}, {"pt-BR", "Português (pt-BR)"}}};
struct Entry { const char* text[registry.size()]; };
constexpr Entry table[] = {
#define VC_STR(id, en, pt) {{en, pt}},
#include "Strings.def"
#undef VC_STR
};

} // namespace

Localization::Localization() {
    juce::PropertiesFile file(settingsStorage());
    const auto saved = file.getValue("language");
    for (int index = 0; index < static_cast<int>(registry.size()); ++index)
        if (saved == registry[static_cast<std::size_t>(index)].code)
            current_ = index;
    if (saved.isEmpty() && juce::SystemStats::getUserLanguage().startsWithIgnoreCase("pt"))
        current_ = 1;
}

Localization& Localization::get() {
    static Localization instance;
    return instance;
}

std::span<const Language> Localization::languages() noexcept { return registry; }

void Localization::setLanguage(int index) {
    if (index < 0 || index >= static_cast<int>(registry.size()) || index == current_)
        return;
    current_ = index;
    juce::PropertiesFile file(settingsStorage());
    file.setValue("language", registry[static_cast<std::size_t>(index)].code);
    file.saveIfNeeded();
    sendChangeMessage();
}

juce::String Localization::text(Str id) const {
    return juce::String::fromUTF8(table[static_cast<std::size_t>(id)].text[current_]);
}

juce::String tr(Str id) { return Localization::get().text(id); }

juce::String tr(Str id, std::initializer_list<juce::String> arguments) {
    auto result = tr(id);
    int index = 0;
    for (const auto& argument : arguments)
        result = result.replace("{" + juce::String(index++) + "}", argument);
    return result;
}

} // namespace voicecore::ui
