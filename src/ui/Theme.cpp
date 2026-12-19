// SPDX-License-Identifier: AGPL-3.0-only
#include "ui/Theme.h"
#include "BinaryData.h"
#include <cmath>

namespace voicecore::ui {
namespace {

juce::Image decode(const char* data, int size) {
    return juce::ImageFileFormat::loadFrom(data, static_cast<std::size_t>(size));
}
#define VC_IMAGE(name) decode(VoiceCoreAssets::name, VoiceCoreAssets::name##Size)

juce::Colour dimmed(juce::Colour colour, const juce::Component& component) {
    return component.isEnabled() ? colour : colour.withMultipliedAlpha(0.45f);
}

} // namespace

juce::Font font(float height, bool bold) {
    return juce::Font(juce::FontOptions("Segoe UI", height, bold ? juce::Font::bold : juce::Font::plain));
}

const Images& images() {
    static const Images loaded{
        VC_IMAGE(voicecorelogo256_png), VC_IMAGE(knobbody_png), VC_IMAGE(faderhandle_png),
        VC_IMAGE(ledoncyan_png), VC_IMAGE(ledoff_png), VC_IMAGE(ledstatusgreen_png), VC_IMAGE(ledclipred_png),
        VC_IMAGE(vugreen_png), VC_IMAGE(vuamber_png), VC_IMAGE(vured_png), VC_IMAGE(vuinactive_png),
        VC_IMAGE(microphone_png), VC_IMAGE(microphonemuted_png), VC_IMAGE(speaker_png),
        VC_IMAGE(speakermuted_png), VC_IMAGE(headphones_png), VC_IMAGE(settings_png), VC_IMAGE(cpu_png),
        VC_IMAGE(audiobuffer_png), VC_IMAGE(waveform_png), VC_IMAGE(diagnostics_png)};
    return loaded;
}

VoiceLook::VoiceLook() {
    setDefaultSansSerifTypefaceName("Segoe UI");
    setColour(juce::ComboBox::textColourId, colour::text);
    setColour(juce::ComboBox::arrowColourId, colour::textDim);
    setColour(juce::Label::textColourId, colour::text);
    setColour(juce::PopupMenu::backgroundColourId, colour::panel);
    setColour(juce::PopupMenu::textColourId, colour::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colour::cyan.darker(0.5f));
    setColour(juce::PopupMenu::highlightedTextColourId, colour::text);
    setColour(juce::TooltipWindow::backgroundColourId, colour::panel);
    setColour(juce::TooltipWindow::textColourId, colour::text);
    setColour(juce::TooltipWindow::outlineColourId, colour::border);
    setColour(juce::TextEditor::backgroundColourId, colour::control);
    setColour(juce::TextEditor::textColourId, colour::text);
    setColour(juce::TextEditor::outlineColourId, colour::border);
    setColour(juce::TextEditor::focusedOutlineColourId, colour::cyan);
    setColour(juce::ResizableWindow::backgroundColourId, colour::background);
}

void VoiceLook::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float position,
                                 float startAngle, float endAngle, juce::Slider& slider) {
    const auto area = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                             static_cast<float>(width), static_cast<float>(height));
    const float side = std::min(area.getWidth(), area.getHeight());
    const auto square = area.withSizeKeepingCentre(side, side);
    const auto centre = square.getCentre();
    const float thickness = std::max(2.5f, side * 0.05f);
    const float arcRadius = side * 0.5f - thickness;
    const float angle = startAngle + position * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour(colour::border.withAlpha(slider.isEnabled() ? 0.9f : 0.5f));
    g.strokePath(track, juce::PathStrokeType(thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (slider.isEnabled()) {
        const bool bipolar = static_cast<bool>(slider.getProperties()["bipolar"]);
        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        juce::Path value;
        value.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, std::min(from, angle),
                            std::max(from, angle), true);
        g.setColour(colour::cyan);
        g.strokePath(value, juce::PathStrokeType(thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(slider.isEnabled() ? 1.0f : 0.55f);
    g.drawImage(images().knob, square.reduced(thickness * 1.8f));
    const float radius = side * 0.5f - thickness * 1.8f;
    const auto direction = juce::Point<float>(std::sin(angle), -std::cos(angle));
    g.setColour(dimmed(colour::text, slider));
    g.drawLine(juce::Line<float>(centre + direction * radius * 0.35f, centre + direction * radius * 0.82f),
               std::max(2.0f, side * 0.04f));
}

juce::Slider::SliderLayout VoiceLook::getSliderLayout(juce::Slider& slider) {
    if (slider.getSliderStyle() != juce::Slider::LinearVertical)
        return LookAndFeel_V4::getSliderLayout(slider);
    return {slider.getLocalBounds().reduced(0, faderInset(slider.getWidth())), {}};
}

void VoiceLook::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float position,
                                 float minPosition, float maxPosition, juce::Slider::SliderStyle style,
                                 juce::Slider& slider) {
    if (style != juce::Slider::LinearVertical) {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, position, minPosition, maxPosition, style, slider);
        return;
    }
    const float centreX = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float inset = static_cast<float>(faderInset(slider.getWidth()));
    const float trackWidth = std::max(6.0f, static_cast<float>(width) * 0.2f);
    const auto track = juce::Rectangle<float>(centreX - trackWidth * 0.5f, static_cast<float>(y) - inset * 0.7f,
                                              trackWidth, static_cast<float>(height) + inset * 1.4f);
    g.setColour(colour::control);
    g.fillRoundedRectangle(track, trackWidth * 0.5f);
    g.setColour(colour::border.withAlpha(slider.isEnabled() ? 1.0f : 0.5f));
    g.drawRoundedRectangle(track.reduced(0.5f), trackWidth * 0.5f, 1.0f);

    const float handleWidth = static_cast<float>(slider.getWidth());
    const float handleHeight = handleWidth * 169.0f / 155.0f;
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(slider.isEnabled() ? 1.0f : 0.4f);
    g.drawImage(images().faderHandle, juce::Rectangle<float>(centreX - handleWidth * 0.5f,
                position - handleHeight * 0.5f, handleWidth, handleHeight));
    if (slider.hasKeyboardFocus(false)) {
        g.setColour(colour::cyan);
        g.drawRoundedRectangle(juce::Rectangle<float>(centreX - handleWidth * 0.5f, position - handleHeight * 0.5f,
                                                      handleWidth, handleHeight).reduced(2.0f), 6.0f, 1.5f);
    }
}

void VoiceLook::drawComboBox(juce::Graphics& g, int width, int height, bool isDown, int, int, int, int,
                             juce::ComboBox& box) {
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    const float radius = static_cast<float>(height) * 0.18f;
    g.setColour(colour::control);
    g.fillRoundedRectangle(bounds, radius);
    const bool highlight = isDown || box.hasKeyboardFocus(true);
    g.setColour(highlight ? colour::cyan : colour::border.withAlpha(box.isEnabled() ? 1.0f : 0.5f));
    g.drawRoundedRectangle(bounds.reduced(0.5f), radius, highlight ? 1.5f : 1.0f);

    const float size = static_cast<float>(height) * 0.16f;
    const float cx = static_cast<float>(width) - static_cast<float>(height) * 0.45f;
    const float cy = static_cast<float>(height) * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath(cx - size, cy - size * 0.5f);
    chevron.lineTo(cx, cy + size * 0.5f);
    chevron.lineTo(cx + size, cy - size * 0.5f);
    g.setColour(dimmed(colour::textDim, box));
    g.strokePath(chevron, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font VoiceLook::getComboBoxFont(juce::ComboBox& box) {
    return font(static_cast<float>(box.getHeight()) * 0.4f);
}

void VoiceLook::positionComboBoxText(juce::ComboBox& box, juce::Label& label) {
    label.setBounds(10, 1, box.getWidth() - box.getHeight() - 6, box.getHeight() - 2);
    label.setFont(getComboBoxFont(box));
}

} // namespace voicecore::ui
