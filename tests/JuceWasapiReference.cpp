// SPDX-License-Identifier: AGPL-3.0-only
#include <juce_audio_devices/juce_audio_devices.h>
#include "diagnostics/Telemetry.h"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace voicecore;

class MutedPath final : public juce::AudioIODeviceCallback {
public:
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override {
        rate_ = device->getCurrentSampleRate();
    }

    void audioDeviceStopped() override {}

    void audioDeviceIOCallbackWithContext(const float* const* inputs, int numInputs,
                                         float* const* outputs, int numOutputs, int frames,
                                         const juce::AudioIODeviceCallbackContext&) override {
        const auto start = clockTicks();
        for (int offset = 0; offset < frames;) {
            const int length = std::min(static_cast<int>(blockFrames), frames - offset);
            auto block = std::span(scratch_).first(static_cast<std::size_t>(length));
            for (int i = 0; i < length; ++i) {
                const float first = numInputs > 0 && inputs[0] ? clean(inputs[0][offset + i]) : 0.0f;
                block[static_cast<std::size_t>(i)] = numInputs > 1 && inputs[1]
                    ? 0.5f * (first + clean(inputs[1][offset + i])) : first;
            }
            engine_.process(block, true);
            for (int i = 0; i < numOutputs; ++i)
                if (outputs[i])
                    std::ranges::copy(block, outputs[i] + offset);
            offset += length;
        }
        if (frames > 0)
            history.record(double(clockTicks() - start) * 1.0e6 / frequency_, 1.0e6 * frames / rate_);
    }

    CallbackHistory history;
private:
    const double frequency_ = clockFrequency();
    double rate_{engineRate};
    Engine engine_;
    std::array<float, blockFrames> scratch_{};
};

unsigned devicePeriod(IMMDeviceEnumerator& enumerator, const Endpoint& endpoint) {
    ComPtr<IMMDevice> device;
    ComPtr<IAudioClient3> client;
    if (FAILED(enumerator.GetDevice(endpoint.id.c_str(), &device)) ||
        FAILED(device->Activate(__uuidof(IAudioClient3), CLSCTX_ALL, nullptr,
                                reinterpret_cast<void**>(client.GetAddressOf()))))
        return 0;
    WAVEFORMATEX* format{};
    UINT32 period{};
    const auto hr = client->GetCurrentSharedModeEnginePeriod(&format, &period);
    CoTaskMemFree(format);
    return SUCCEEDED(hr) ? period : 0;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    juce::ScopedJuceInitialiser_GUI initialise;
    ComApartment apartment(COINIT_APARTMENTTHREADED);
    std::unique_ptr<juce::AudioIODeviceType> backend(
        juce::AudioIODeviceType::createAudioIODeviceType_WASAPI(juce::WASAPIDeviceMode::sharedLowLatency));
    if (!backend)
        return 1;
    backend->scanForDevices();
    const auto inputs = backend->getDeviceNames(true);
    const auto outputs = backend->getDeviceNames(false);
    if (argc == 2 && std::wstring_view(argv[1]) == L"--list") {
        for (int i = 0; i < inputs.size(); ++i)
            std::wcout << L"capture " << i << L" " << inputs[i].toWideCharPointer() << L'\n';
        for (int i = 0; i < outputs.size(); ++i)
            std::wcout << L"render " << i << L" " << outputs[i].toWideCharPointer() << L'\n';
        return 0;
    }
    if (argc != 6 || std::wstring_view(argv[1]) != L"--muted") {
        std::cerr << "--list | --muted <JUCE capture-index> <JUCE render-index> <frames> <seconds>\n";
        return 2;
    }
    try {
        const auto in = std::stoi(argv[2]), out = std::stoi(argv[3]);
        const auto wanted = std::stoi(argv[4]), seconds = std::stoi(argv[5]);
        if (in < 0 || in >= inputs.size() || out < 0 || out >= outputs.size()
            || wanted < 16 || wanted > 2048 || seconds < 1 || seconds > 600)
            return 2;
        const auto catalog = enumerate();
        const auto find = [&](const juce::String& name, EDataFlow flow) -> const Endpoint* {
            const Endpoint* matched{};
            for (const auto& endpoint : catalog.endpoints) {
                if (endpoint.flow == flow && juce::String(endpoint.name.c_str()) == name) {
                    if (matched)
                        return nullptr;
                    matched = &endpoint;
                }
            }
            return matched;
        };
        const auto* capture = find(inputs[in], eCapture);
        const auto* render = find(outputs[out], eRender);
        if (!capture || !render || routeError(catalog, {capture->id, render->id, {}}))
            return 2;
        ComPtr<IMMDeviceEnumerator> mm;
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&mm))))
            return 1;
        std::unique_ptr<juce::AudioIODevice> device(backend->createDevice(outputs[out], inputs[in]));
        if (!device)
            return 3;
        juce::BigInteger captureChannels, outputChannels;
        captureChannels.setBit(0);
        captureChannels.setBit(1);
        outputChannels.setRange(0, 2, true);
        const auto error = device->open(captureChannels, outputChannels, 48000, wanted);
        if (error.isNotEmpty()) {
            std::cerr << error << '\n';
            return 3;
        }
        MutedPath callback;
        device->start(&callback);
        const auto capturePeriod = devicePeriod(*mm.Get(), *capture);
        const auto renderPeriod = devicePeriod(*mm.Get(), *render);
        std::this_thread::sleep_for(std::chrono::seconds(seconds));
        device->stop();
        const auto result = callback.history.summarize();
        std::cout << "rate=" << device->getCurrentSampleRate() << " requested=" << wanted
                  << " capture_period=" << capturePeriod << " render_period=" << renderPeriod
                  << " block_frames=" << device->getCurrentBufferSizeSamples()
                  << " p50_us=" << result.p50Us << " p95_us=" << result.p95Us
                  << " p99_us=" << result.p99Us << " max_us=" << result.maxUs
                  << " calls=" << result.calls << " capture_xruns=" << device->getXRunCount()
                  << " reported_capture_frames=" << device->getInputLatencyInSamples()
                  << " reported_render_frames=" << device->getOutputLatencyInSamples() << '\n';
        return result.calls > 4 ? 0 : 4;
    } catch (const std::exception&) {
        return 2;
    }
}
