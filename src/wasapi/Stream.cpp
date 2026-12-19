// SPDX-License-Identifier: AGPL-3.0-only
#include "wasapi/Stream.h"
#include <ks.h>
#include <ksmedia.h>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace voicecore {
namespace {

using Wave = std::unique_ptr<WAVEFORMATEX, decltype(&CoTaskMemFree)>;

bool parse(const WAVEFORMATEX& wave, PcmFormat& format) {
    const unsigned bytes = wave.wBitsPerSample / 8;
    if (wave.nSamplesPerSec < 8000 || wave.nSamplesPerSec > 192000 ||
        wave.nChannels == 0 || wave.nChannels > 32 || bytes < 2 || bytes > 4 ||
        wave.wBitsPerSample != bytes * 8 || wave.nBlockAlign != wave.nChannels * bytes)
        return false;

    unsigned valid = wave.wBitsPerSample;
    DWORD mask{};
    bool floating = wave.wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
    bool pcm = wave.wFormatTag == WAVE_FORMAT_PCM;
    if (wave.wFormatTag == WAVE_FORMAT_EXTENSIBLE && wave.cbSize >= 22) {
        const auto& ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE&>(wave);
        floating = ext.SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
        pcm = ext.SubFormat == KSDATAFORMAT_SUBTYPE_PCM;
        mask = ext.dwChannelMask;
        valid = ext.Samples.wValidBitsPerSample;
    }
    if ((!floating && !pcm) || (floating && (bytes != 4 || valid != 32)) ||
        valid < 16 || valid > bytes * 8 || (mask != 0 && std::popcount(mask) != wave.nChannels))
        return false;

    format = {wave.nChannels, bytes, valid, floating, {}};
    if (wave.nChannels <= 2 || mask == 0) {
        format.vocalSpeakers[0] = true;
        format.vocalSpeakers[1] = wave.nChannels > 1;
    } else {
        // Preserve the stereo front image. Use front centre only if no front
        // pair is declared. LFE and surround channels always receive silence.
        const DWORD fronts = mask & (SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT);
        const DWORD vocal = fronts != 0 ? fronts : mask & SPEAKER_FRONT_CENTER;
        if (vocal == 0)
            return false;
        unsigned channel = 0;
        while (mask != 0) {
            const DWORD bit = mask & (0u - mask);
            format.vocalSpeakers[channel++] = (vocal & bit) != 0;
            mask &= mask - 1;
        }
    }
    return true;
}

HRESULT activate(IMMDevice& endpoint, ComPtr<IAudioClient3>& client) {
    client.Reset();
    return endpoint.Activate(__uuidof(IAudioClient3), CLSCTX_ALL, nullptr,
                             reinterpret_cast<void**>(client.GetAddressOf()));
}

} // namespace

unsigned nearestPeriod(unsigned requested, unsigned fundamental, unsigned minimum,
                       unsigned maximum, unsigned fallback) noexcept {
    if (fundamental == 0 || minimum == 0 || maximum < minimum)
        return fallback;
    const auto first = (std::uint64_t(minimum) + fundamental - 1) / fundamental;
    const auto last = maximum / fundamental;
    if (first > last)
        return fallback;
    const auto multiple = (std::uint64_t(requested) + fundamental / 2) / fundamental;
    return static_cast<unsigned>(fundamental * std::clamp(multiple, first, std::uint64_t(last)));
}

float PcmFormat::decode(const BYTE* raw) const noexcept {
    if (floating) {
        float sample{};
        std::memcpy(&sample, raw, sizeof(sample));
        return clean(sample);
    }
    std::uint32_t word{};
    std::memcpy(&word, raw, bytes);
    const auto signedWord = std::bit_cast<std::int32_t>(word << (32 - bytes * 8));
    return static_cast<float>(signedWord) * (1.0f / 2147483648.0f);
}

void PcmFormat::encode(BYTE* raw, float sample) const noexcept {
    sample = std::clamp(clean(sample), -1.0f, 1.0f);
    if (floating) {
        std::memcpy(raw, &sample, sizeof(sample));
        return;
    }
    const auto scale = std::int64_t{1} << (validBits - 1);
    const auto integer = std::clamp(std::llround(double(sample) * double(scale)),
                                    -static_cast<long long>(scale), static_cast<long long>(scale - 1));
    const auto bits = static_cast<std::uint32_t>(integer) << (bytes * 8 - validBits);
    std::memcpy(raw, &bits, bytes);
}

float PcmFormat::readMono(const BYTE* frame, unsigned selection) const noexcept {
    if (selection == 0 && channels > 1)
        return 0.5f * (decode(frame) + decode(frame + bytes));
    const unsigned channel = selection == 0 ? 0 : selection - 1;
    return decode(frame + channel * bytes);
}

void PcmFormat::writeMono(BYTE* frame, float sample) const noexcept {
    for (unsigned channel = 0; channel < channels; ++channel)
        encode(frame + channel * bytes, vocalSpeakers[channel] ? sample : 0.0f);
}

Stream::Stream() : event(makeEvent()) {}
Stream::~Stream() { stop(); }

HRESULT Stream::open(IMMDeviceEnumerator& enumerator, const std::wstring& id,
                     bool isCapture, unsigned nominal) {
    if (!event)
        return E_OUTOFMEMORY;
    ComPtr<IMMDevice> endpoint;
    auto hr = enumerator.GetDevice(id.c_str(), &endpoint);
    if (FAILED(hr))
        return hr;
    if (FAILED(hr = activate(*endpoint.Get(), client)))
        return hr;

    WAVEFORMATEX* raw{};
    hr = client->GetMixFormat(&raw);
    Wave wave(raw, &CoTaskMemFree);
    if (FAILED(hr))
        return hr;
    if (!wave || !parse(*wave, format))
        return AUDCLNT_E_UNSUPPORTED_FORMAT;

    info.rate = wave->nSamplesPerSec;
    info.channels = wave->nChannels;
    info.requested = nominal;
    const auto rateAdjusted = static_cast<unsigned>(std::lround(double(nominal) * info.rate / engineRate));
    UINT32 normal{}, fundamental{}, minimum{}, maximum{};
    constexpr auto flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK;
    hr = client->GetSharedModeEnginePeriod(wave.get(), &normal, &fundamental, &minimum, &maximum);
    if (SUCCEEDED(hr)) {
        info.period = nearestPeriod(rateAdjusted, fundamental, minimum, maximum, normal);
        hr = client->InitializeSharedAudioStream(flags, info.period, wave.get(), nullptr);
    }
    if (FAILED(hr)) {
        info.defaultPeriod = true;
        if (FAILED(hr = activate(*endpoint.Get(), client)))
            return hr;
        if (FAILED(hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 0, 0, wave.get(), nullptr)))
            return hr;

        info.period = 0;
        WAVEFORMATEX* current{};
        UINT32 currentPeriod{};
        const auto query = client->GetCurrentSharedModeEnginePeriod(&current, &currentPeriod);
        Wave currentWave(current, &CoTaskMemFree);
        if (SUCCEEDED(query) && currentWave && currentWave->nSamplesPerSec == info.rate)
            info.period = currentPeriod;
        if (info.period == 0) {
            REFERENCE_TIME period{};
            if (FAILED(hr = client->GetDevicePeriod(&period, nullptr)))
                return hr;
            info.period = static_cast<unsigned>(std::lround(double(period) * info.rate / 1.0e7));
        }
    }

    if (FAILED(hr = client->GetBufferSize(&info.buffer)))
        return hr;
    if (info.buffer == 0 || info.period == 0 || info.buffer > 16384 || info.period > 8192)
        return AUDCLNT_E_BUFFER_SIZE_ERROR;
    REFERENCE_TIME latency{};
    if (SUCCEEDED(client->GetStreamLatency(&latency)))
        info.reportedMs = double(latency) / 10000.0;
    if (FAILED(hr = client->SetEventHandle(event.get())))
        return hr;
    return isCapture ? client->GetService(IID_PPV_ARGS(&capture))
                     : client->GetService(IID_PPV_ARGS(&render));
}

HRESULT Stream::start() noexcept {
    if (render) {
        BYTE* silence{};
        auto hr = render->GetBuffer(info.buffer, &silence);
        if (FAILED(hr))
            return hr;
        hr = render->ReleaseBuffer(info.buffer, AUDCLNT_BUFFERFLAGS_SILENT);
        if (FAILED(hr))
            return hr;
    }
    const auto hr = client->Start();
    started_ = SUCCEEDED(hr);
    return hr;
}

void Stream::stop() noexcept {
    if (started_) {
        client->Stop();
        started_ = false;
    }
}

} // namespace voicecore
