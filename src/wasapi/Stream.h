// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "devices/Endpoints.h"
#include "engine/Engine.h"
#include <audioclient.h>
#include <array>

namespace voicecore {

struct StreamInfo {
    unsigned rate{}, channels{}, requested{}, period{}, buffer{};
    bool defaultPeriod{};
    double reportedMs{};
};

unsigned nearestPeriod(unsigned requested, unsigned fundamental, unsigned minimum,
                       unsigned maximum, unsigned fallback) noexcept;

struct PcmFormat {
    unsigned channels{}, bytes{}, validBits{};
    bool floating{};
    std::array<bool, 32> vocalSpeakers{};

    float decode(const BYTE*) const noexcept;
    void encode(BYTE*, float) const noexcept;
    float readMono(const BYTE* frame, unsigned selection) const noexcept;
    void writeMono(BYTE* frame, float sample) const noexcept;
};

class Stream {
public:
    Stream();
    ~Stream();
    Stream(const Stream&) = delete;
    HRESULT open(IMMDeviceEnumerator&, const std::wstring&, bool isCapture, unsigned nominal);
    HRESULT start() noexcept;
    void stop() noexcept;

    Event event;
    ComPtr<IAudioClient3> client;
    ComPtr<IAudioCaptureClient> capture;
    ComPtr<IAudioRenderClient> render;
    StreamInfo info;
    PcmFormat format;
private:
    bool started_{};
};

} // namespace voicecore
