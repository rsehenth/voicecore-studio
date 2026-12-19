// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "engine/Engine.h"
#include "ui/Strings.h"
#include "ui/Theme.h"

namespace voicecore::ui {

enum class Led { off, cyan, green, red };

class StatusLed final : public juce::Component, public juce::SettableTooltipClient {
public:
    void setState(Led state);
    void paint(juce::Graphics&) override;
private:
    Led state_{Led::off};
};

// Text box with a recessed look, used for every numeric value.
class Readout final : public juce::Component {
public:
    Readout() { setInterceptsMouseClicks(false, false); }
    void setText(const juce::String&);
    void paint(juce::Graphics&) override;
private:
    juce::String text_;
};

// Icon followed by text; repaints only when the text actually changes.
class IconLabel final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit IconLabel(const juce::Image* icon) : icon_(icon) {}
    void setText(const juce::String&);
    void paint(juce::Graphics&) override;
private:
    const juce::Image* icon_;
    juce::String text_;
};

class IconButton final : public juce::Button {
public:
    IconButton() : juce::Button({}) {}
    void setIcons(const juce::Image* off, const juce::Image* on = nullptr);
    void setCaption(const juce::String&);
    void paintButton(juce::Graphics&, bool hover, bool down) override;
private:
    const juce::Image* off_{};
    const juce::Image* on_{};
    juce::String caption_;
};

// Segmented peak meter drawn from the VU assets. Levels come from the real engine snapshot.
class Meter final : public juce::Component {
public:
    // Spans -60 dB .. maxDb in 2 dB segments, vertically aligned with the fader scale.
    explicit Meter(int maxDb) : segments_((maxDb + 60) / 2) { setInterceptsMouseClicks(false, false); }
    void setInset(int inset) { if (inset != inset_) { inset_ = inset; repaint(); } }
    void update(const voicecore::Levels&);
    void reset();
    float peakLinear() const noexcept { return held_; }
    void paint(juce::Graphics&) override;
private:
    void rebuild(float pixelScale);
    float held_{};
    int segments_, inset_{}, lit_{}, clipHold_{};
    juce::Image on_[3], off_;
    juce::Rectangle<int> cachedFor_;
    float cachedScale_{};
    int cachedInset_{-1};
};

class DbScale final : public juce::Component {
public:
    explicit DbScale(int maxDb) : maxDb_(maxDb) { setBufferedToImage(true); setInterceptsMouseClicks(false, false); }
    void setInset(int inset) { if (inset != inset_) { inset_ = inset; repaint(); } }
    void paint(juce::Graphics&) override;
private:
    int maxDb_, inset_{};
};

// Rotary control with a title, an optional state LED and a value readout.
class KnobModule final : public juce::Component, public juce::SettableTooltipClient {
public:
    KnobModule(Str title, bool withLed, bool bipolar);
    void retranslate();
    void paint(juce::Graphics&) override {}
    void resized() override;
    float scale{1.0f};
    juce::Slider knob;
private:
    Str title_;
    bool withLed_;
    juce::Label label_;
    Readout readout_;
    StatusLed led_;
};

// Vertical fader + dB scale + meter + readout + action button.
class ChannelStrip final : public juce::Component, public juce::SettableTooltipClient {
public:
    ChannelStrip(int maxDb, Str caption);
    void retranslate();
    void paint(juce::Graphics&) override {}
    void resized() override;
    float scale{1.0f};
    bool withLimiter{};
    Str captionId;
    juce::Label caption;
    Readout readout;
    juce::Slider fader;
    DbScale dbScale;
    Meter meter;
    IconButton button;
    StatusLed limiterLed;
    juce::Label limiterLabel;
};

juce::String dbText(float linear, int places = 1);

} // namespace voicecore::ui
