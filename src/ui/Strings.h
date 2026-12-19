// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <initializer_list>
#include <span>

namespace voicecore::ui {

enum class Str {
#define VC_STR(id, en, pt) id,
#include "Strings.def"
#undef VC_STR
};

struct Language {
    const char* code;
    const char* nativeName;
};

// Single source of truth for the interface language. Changing it notifies every listener
// (the UI re-reads its strings immediately) and persists the choice.
class Localization final : public juce::ChangeBroadcaster {
public:
    static Localization& get();
    static std::span<const Language> languages() noexcept;

    int language() const noexcept { return current_; }
    void setLanguage(int index);
    juce::String text(Str id) const;

private:
    Localization();
    int current_{};
};

juce::String tr(Str id);
juce::String tr(Str id, std::initializer_list<juce::String> arguments);

} // namespace voicecore::ui
