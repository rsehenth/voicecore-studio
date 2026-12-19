// SPDX-License-Identifier: AGPL-3.0-only
// Developer tool (not shipped): renders the reusable widgets offscreen with synthetic levels so meter
// colours, segment alignment and pixel-scale handling can be checked without microphone signal.
// Usage: voicecore_ui_preview <out.png> [pixelScale] [full [width height]]
#include "ui/MainView.h"
#include "ui/Widgets.h"

using namespace voicecore::ui;

namespace {
struct Board final : juce::Component {
    void paint(juce::Graphics& g) override { g.fillAll(colour::panel); }
};
}

int main(int argc, char** argv) {
    if (argc < 2)
        return 2;
    const float pixelScale = argc > 2 ? static_cast<float>(std::atof(argv[2])) : 1.0f;
    juce::ScopedJuceInitialiser_GUI juce;
    if (argc > 3 && juce::String(argv[3]) == "full") {
        const int width = argc > 4 ? std::atoi(argv[4]) : 1180;
        const int height = argc > 5 ? std::atoi(argv[5]) : 740;
        MainView view;
        view.setSize(width, height);
        view.resized();
        const auto image = view.createComponentSnapshot(view.getLocalBounds(), true, pixelScale);
        juce::File(argv[1]).deleteFile();
        juce::FileOutputStream out{juce::File(argv[1])};
        juce::PNGImageFormat().writeImageToStream(image, out);
        return 0;
    }
    VoiceLook look;
    juce::LookAndFeel::setDefaultLookAndFeel(&look);
    {
        Board board;
        ChannelStrip strips[]{{12, Str::inputLevel}, {12, Str::outputLevel}, {0, Str::monitorVolume}};
        const float levels[]{0.03f, 0.5f, 1.2f}; // about -30 dB, -6 dB and clipping
        int x = 0;
        for (std::size_t i = 0; i < 3; ++i) {
            board.addAndMakeVisible(strips[i]);
            strips[i].setBounds(x, 0, 200, 560);
            strips[i].retranslate();
            strips[i].readout.setText(juce::String("Preview ") + dbText(levels[i]) + " dB");
            strips[i].button.setCaption(tr(Str::mute));
            strips[i].meter.update({levels[i], levels[i] * 0.7f, levels[i] >= 1.0f ? 1u : 0u});
            x += 200;
        }
        KnobModule knob(Str::bassBoost, true, false);
        board.addAndMakeVisible(knob);
        knob.setBounds(x, 0, 140, 200);
        board.setSize(x + 140, 560);
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), false, pixelScale);
        juce::File(argv[1]).deleteFile();
        juce::FileOutputStream out{juce::File(argv[1])};
        juce::PNGImageFormat().writeImageToStream(image, out);
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    return 0;
}
