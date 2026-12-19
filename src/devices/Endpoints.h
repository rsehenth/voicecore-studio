// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <windows.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <memory>
#include <string>
#include <vector>

namespace voicecore {

using Microsoft::WRL::ComPtr;
using Event = std::unique_ptr<void, decltype(&CloseHandle)>;
Event makeEvent(bool manualReset = false);

struct ComApartment {
    explicit ComApartment(DWORD model = COINIT_MULTITHREADED) noexcept;
    ~ComApartment();
    ComApartment(const ComApartment&) = delete;
    HRESULT result;
};

enum class VirtualFamily { none, cable, voicemeeter, virtualCable, jack, other };

struct Endpoint {
    std::wstring id, name, interfaceName;
    GUID container{};
    EDataFlow flow{};
    VirtualFamily family{};
};

struct Catalog {
    std::vector<Endpoint> endpoints;
    HRESULT error{S_OK};
    const Endpoint* find(const std::wstring&) const noexcept;
};

struct Route {
    std::wstring input, main, monitor;
    unsigned period{256};
    unsigned captureChannel{};
};

// routeError() returns one of these (compare by pointer) so the UI can localize the text.
namespace routeIssue {
inline constexpr const wchar_t* input = L"Selected microphone unavailable.";
inline constexpr const wchar_t* main = L"Selected output unavailable.";
inline constexpr const wchar_t* loop = L"Route blocked: feedback to the same virtual device.";
inline constexpr const wchar_t* monitor = L"Monitor output unavailable.";
inline constexpr const wchar_t* monitorDistinct = L"Use a distinct physical output for monitoring.";
}

Catalog enumerate(IMMDeviceEnumerator* = nullptr);
const wchar_t* routeError(const Catalog&, const Route&) noexcept;
VirtualFamily identifyVirtual(std::wstring name);

class Notifications {
public:
    Notifications(IMMDeviceEnumerator*, const Route&, HANDLE);
    ~Notifications();
    Notifications(const Notifications&) = delete;
    HRESULT result{S_OK};
    unsigned take() noexcept;

private:
    class Listener;
    IMMDeviceEnumerator* enumerator_;
    ComPtr<Listener> listener_;
};

} // namespace voicecore
