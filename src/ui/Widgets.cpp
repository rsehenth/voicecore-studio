// SPDX-License-Identifier: AGPL-3.0-only
#include "ui/Widgets.h"
#include <cmath>

namespace voicecore::ui {

juce::String dbText(float linear, int places) {
    return linear > 0.00001f ? juce::String(20.0 * std::log10(linear), places) : juce::String(juce::CharPointer_UTF8("-\xe2\x88\x9e"));
}

void StatusLed::setState(Led state) {
    if (state == state_)
        return;
    state_ = state;
    repaint();
}

void StatusLed::paint(juce::Graphics& g) {
    const auto& pictures = images();
    const juce::Image* image = &pictures.ledOff;
    switch (state_) {
        case Led::cyan: image = &pictures.ledCyan; break;
        case Led::green: image = &pictures.ledGreen; break;
        case Led::red: image = &pictures.ledRed; break;
        case Led::off: break;
    }
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(*image, getLocalBounds().toFloat(), juce::RectanglePlacement::centred);
}

void Readout::setText(const juce::String& text) {
    if (text == text_)
        return;
    text_ = text;
    repaint();
}

void Readout::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(colour::control);
    g.fillRoundedRectangle(bounds, bounds.getHeight() * 0.2f);
    g.setColour(colour::border);
    g.drawRoundedRectangle(bounds.reduced(0.5f), bounds.getHeight() * 0.2f, 1.0f);
    g.setColour(isEnabled() ? colour::text : colour::textDim);
    g.setFont(font(bounds.getHeight() * 0.52f));
    g.drawFittedText(text_, getLocalBounds().reduced(4, 0), juce::Justification::centred, 1, 0.8f);
}

void IconLabel::setText(const juce::String& text) {
    if (text == text_)
        return;
    text_ = text;
    repaint();
}

void IconLabel::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds();
    if (icon_) {
        const auto iconArea = bounds.removeFromLeft(bounds.getHeight()).reduced(bounds.getHeight() / 8);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(*icon_, iconArea.toFloat(), juce::RectanglePlacement::centred);
        bounds.removeFromLeft(6);
    }
    g.setColour(colour::text);
    g.setFont(font(static_cast<float>(getHeight()) * 0.46f));
    g.drawText(text_, bounds, juce::Justification::centredLeft, true);
}

void IconButton::setIcons(const juce::Image* off, const juce::Image* on) {
    off_ = off;
    on_ = on ? on : off;
    repaint();
}

void IconButton::setCaption(const juce::String& caption) {
    if (caption == caption_)
        return;
    caption_ = caption;
    setTitle(caption);
    repaint();
}

void IconButton::paintButton(juce::Graphics& g, bool hover, bool down) {
    const auto bounds = getLocalBounds().toFloat().reduced(1.0f);
    const bool active = getToggleState();
    const float radius = bounds.getHeight() * 0.2f;
    auto fill = active ? colour::cyan.withAlpha(0.14f) : colour::control;
    if (hover && isEnabled())
        fill = fill.brighter(0.12f);
    if (down)
        fill = fill.darker(0.2f);
    g.setColour(fill);
    g.fillRoundedRectangle(bounds, radius);
    const bool focused = hasKeyboardFocus(false);
    g.setColour(active || focused ? colour::cyan : colour::border);
    g.drawRoundedRectangle(bounds, radius, active || focused ? 1.6f : 1.0f);

    auto inner = getLocalBounds().reduced(static_cast<int>(bounds.getHeight() * 0.2f), 0);
    const auto* icon = active ? on_ : off_;
    const float alpha = isEnabled() ? 1.0f : 0.4f;
    const auto textColour = (active ? colour::text : colour::textDim.brighter(0.2f)).withMultipliedAlpha(alpha);
    const float textHeight = std::min(bounds.getHeight() * 0.42f, 18.0f * std::max(1.0f, bounds.getHeight() / 40.0f));
    g.setFont(font(textHeight, true));
    const int textWidth = caption_.isEmpty() ? 0 : juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), caption_);
    const int iconSize = icon ? juce::roundToInt(bounds.getHeight() * 0.55f) : 0;
    const int gap = icon && textWidth ? 8 : 0;
    const int total = iconSize + gap + textWidth;
    auto row = inner.withSizeKeepingCentre(std::min(total, inner.getWidth()), inner.getHeight());
    if (icon) {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.setOpacity(alpha);
        g.drawImage(*icon, row.removeFromLeft(iconSize).withSizeKeepingCentre(iconSize, iconSize).toFloat());
        row.removeFromLeft(gap);
    }
    g.setColour(textColour);
    g.drawText(caption_, row, juce::Justification::centred, true);
}

void Meter::update(const voicecore::Levels& current) {
    held_ = std::max(current.peak, held_ * 0.9f);
    const float decibels = 20.0f * std::log10(std::max(held_, 0.001f));
    int lit = std::clamp(static_cast<int>(std::floor((decibels + 60.0f) / 2.0f)), 0, segments_);
    if (current.clips)
        clipHold_ = 24;
    else if (clipHold_)
        --clipHold_;
    if (clipHold_)
        lit = std::max(lit, 30); // the 0 dBFS segment stays lit briefly after a clip
    if (lit != lit_) {
        lit_ = lit;
        repaint();
    }
}

void Meter::reset() {
    held_ = 0.0f;
    clipHold_ = 0;
    if (lit_) {
        lit_ = 0;
        repaint();
    }
}

namespace {
constexpr int segmentGap = 2;
int segmentHeight(const juce::Component& meter, int inset, int segments) {
    return std::max(2, (meter.getHeight() - 2 * inset - segmentGap * (segments - 1)) / segments);
}
}

void Meter::rebuild(float pixelScale) {
    cachedFor_ = getLocalBounds();
    cachedScale_ = pixelScale;
    const int physicalWidth = juce::roundToInt(static_cast<float>(getWidth() - 8) * pixelScale);
    const int physicalHeight = juce::roundToInt(static_cast<float>(segmentHeight(*this, inset_, segments_)) * pixelScale);
    const auto& pictures = images();
    const auto scaled = [&](const juce::Image& source) {
        return source.rescaled(std::max(1, physicalWidth), std::max(1, physicalHeight), juce::Graphics::highResamplingQuality);
    };
    on_[0] = scaled(pictures.vuGreen);
    on_[1] = scaled(pictures.vuAmber);
    on_[2] = scaled(pictures.vuRed);
    off_ = scaled(pictures.vuOff);
    cachedInset_ = inset_;
}

void Meter::paint(juce::Graphics& g) {
    const float pixelScale = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (cachedFor_ != getLocalBounds() || cachedScale_ != pixelScale || cachedInset_ != inset_)
        rebuild(pixelScale);
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(colour::control);
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(colour::border);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 4.0f, 1.0f);

    const int height = segmentHeight(*this, inset_, segments_);
    const float width = static_cast<float>(getWidth() - 8);
    const float bottom = static_cast<float>(getHeight() - inset_);
    for (int index = 0; index < segments_; ++index) {
        const float top = bottom - static_cast<float>((index + 1) * height + index * segmentGap);
        const int topDb = -58 + 2 * index;
        const auto& picture = index >= lit_ ? off_ : on_[topDb > -4 ? 2 : topDb > -14 ? 1 : 0];
        g.drawImage(picture, juce::Rectangle<float>(4.0f, top, width, static_cast<float>(height)));
    }
}
void DbScale::paint(juce::Graphics& g) {
    const float top = static_cast<float>(inset_), span = static_cast<float>(getHeight() - 2 * inset_);
    g.setColour(colour::textDim);
    g.setFont(font(std::clamp(static_cast<float>(getHeight()) / 26.0f, 9.0f, 14.0f)));
    for (int db = maxDb_; db >= -60; db -= 6) {
        const float y = top + span * static_cast<float>(maxDb_ - db) / static_cast<float>(maxDb_ + 60);
        const auto text = db > 0 ? "+" + juce::String(db) : juce::String(db);
        g.drawText(text, juce::Rectangle<float>(0.0f, y - 8.0f, static_cast<float>(getWidth()) - 8.0f, 16.0f),
                   juce::Justification::centredRight);
        g.fillRect(static_cast<float>(getWidth()) - 5.0f, y - 0.5f, 5.0f, 1.0f);
    }
}

KnobModule::KnobModule(Str title, bool withLed, bool bipolar) : title_(title), withLed_(withLed) {
    knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    knob.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    knob.setRange(0.0, 1.0);
    knob.setValue(bipolar ? 0.5 : 0.0, juce::dontSendNotification);
    knob.getProperties().set("bipolar", bipolar);
    knob.setEnabled(false);
    label_.setJustificationType(withLed ? juce::Justification::centredLeft : juce::Justification::centred);
    label_.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(knob);
    addAndMakeVisible(label_);
    addAndMakeVisible(readout_);
    if (withLed)
        addAndMakeVisible(led_);
    readout_.setEnabled(false);
    retranslate();
}

void KnobModule::retranslate() {
    label_.setText(tr(title_), juce::dontSendNotification);
    knob.setTitle(tr(title_));
    readout_.setText(juce::String(juce::CharPointer_UTF8("\xe2\x80\x94")));
    setTooltip(tr(Str::dspPending));
    knob.setTooltip(tr(Str::dspPending));
    led_.setTooltip(tr(Str::dspPending));
}

void KnobModule::resized() {
    auto area = getLocalBounds().reduced(juce::roundToInt(6 * scale), juce::roundToInt(4 * scale));
    auto top = area.removeFromTop(juce::roundToInt(24 * scale));
    label_.setFont(font(14.0f * scale, false));
    label_.setColour(juce::Label::textColourId, colour::textDim);
    if (withLed_) {
        led_.setBounds(top.removeFromLeft(top.getHeight()).reduced(2));
        top.removeFromLeft(4);
    }
    label_.setBounds(top);
    auto bottom = area.removeFromBottom(juce::roundToInt(28 * scale));
    readout_.setBounds(bottom.withSizeKeepingCentre(std::min(bottom.getWidth(), juce::roundToInt(92 * scale)), bottom.getHeight()));
    knob.setBounds(area);
}

ChannelStrip::ChannelStrip(int maxDb, Str captionText) : captionId(captionText), dbScale(maxDb), meter(maxDb) {
    caption.setJustificationType(juce::Justification::centred);
    caption.setInterceptsMouseClicks(false, false);
    fader.setSliderStyle(juce::Slider::LinearVertical);
    fader.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    fader.setRange(-60.0, maxDb, 0.1);
    fader.setValue(0.0, juce::dontSendNotification);
    fader.setDoubleClickReturnValue(true, 0.0);
    fader.setScrollWheelEnabled(true);
    limiterLabel.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(caption);
    addAndMakeVisible(readout);
    addAndMakeVisible(dbScale);
    addAndMakeVisible(fader);
    addAndMakeVisible(meter);
    addAndMakeVisible(button);
}

void ChannelStrip::retranslate() {
    caption.setText(tr(captionId), juce::dontSendNotification);
    limiterLabel.setText(tr(Str::limiter), juce::dontSendNotification);
}

void ChannelStrip::resized() {
    auto area = getLocalBounds().reduced(juce::roundToInt(10 * scale), 0);
    area.removeFromTop(juce::roundToInt(54 * scale));
    auto captionRow = area.removeFromTop(juce::roundToInt(28 * scale));
    if (withLimiter) {
        limiterLabel.setFont(font(14.0f * scale));
        auto chip = captionRow.withSizeKeepingCentre(std::min(captionRow.getWidth(), juce::roundToInt(130 * scale)), captionRow.getHeight());
        limiterLed.setBounds(chip.removeFromLeft(chip.getHeight()).reduced(3));
        limiterLabel.setBounds(chip);
    } else {
        caption.setFont(font(14.0f * scale));
        caption.setColour(juce::Label::textColourId, colour::textDim);
        caption.setBounds(captionRow);
    }
    auto readoutRow = area.removeFromTop(juce::roundToInt(32 * scale));
    readout.setBounds(readoutRow.withSizeKeepingCentre(std::min(readoutRow.getWidth(), juce::roundToInt(130 * scale)), readoutRow.getHeight()));
    area.removeFromTop(juce::roundToInt(8 * scale));
    auto buttonArea = area.removeFromBottom(juce::roundToInt(44 * scale));
    area.removeFromBottom(juce::roundToInt(10 * scale));
    button.setBounds(buttonArea);

    const int faderWidth = juce::roundToInt(44 * scale);
    const int meterWidth = juce::roundToInt(26 * scale);
    const int scaleWidth = juce::roundToInt(40 * scale);
    const int gap = juce::roundToInt(6 * scale);
    const int total = scaleWidth + gap + faderWidth + gap * 2 + meterWidth;
    auto body = area.withSizeKeepingCentre(std::min(total, area.getWidth()), area.getHeight());
    dbScale.setInset(faderInset(faderWidth));
    meter.setInset(faderInset(faderWidth));
    dbScale.setBounds(body.removeFromLeft(scaleWidth));
    body.removeFromLeft(gap);
    fader.setBounds(body.removeFromLeft(faderWidth));
    body.removeFromLeft(gap * 2);
    meter.setBounds(body);
}

} // namespace voicecore::ui
