// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace voicecore::ui {

namespace colour {
inline const juce::Colour background{0xff111923}, panel{0xff1b2733}, control{0xff101922},
    border{0xff354655}, cyan{0xff00c6ef}, text{0xfff2f6fa}, textDim{0xffa9b7c4},
    green{0xff65e921}, amber{0xffffb524}, red{0xfff53b42};
}

juce::Font font(float height, bool bold = false);

// Every image is decoded exactly once, from data embedded in the executable.
struct Images {
    juce::Image logo, knob, faderHandle;
    juce::Image ledCyan, ledOff, ledGreen, ledRed;
    juce::Image vuGreen, vuAmber, vuRed, vuOff;
    juce::Image mic, micMuted, speaker, speakerMuted, headphones, settings, cpu, buffer, waveform, diagnostics;
};
const Images& images();

// The fader handle is taller than it is wide; the slider and the dB scale share this inset
// so the scale ticks line up with the handle centre.
inline int faderInset(int width) noexcept { return juce::roundToInt(static_cast<float>(width) * 0.55f); }

class VoiceLook final : public juce::LookAndFeel_V4 {
public:
    VoiceLook();
    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height, float position,
                          float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height, float position,
                          float minPosition, float maxPosition, juce::Slider::SliderStyle,
                          juce::Slider&) override;
    juce::Slider::SliderLayout getSliderLayout(juce::Slider&) override;
    void drawComboBox(juce::Graphics&, int width, int height, bool isDown, int, int, int, int,
                      juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return font(15.0f); }
    juce::Font getTextButtonFont(juce::TextButton&, int height) override {
        return font(static_cast<float>(height) * 0.42f);
    }
};

} // namespace voicecore::ui
