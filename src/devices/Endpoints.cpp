// SPDX-License-Identifier: AGPL-3.0-only
#include <initguid.h>
#include "devices/Endpoints.h"
#include <functiondiscoverykeys_devpkey.h>
#include <algorithm>
#include <atomic>
#include <cwctype>

namespace voicecore {
namespace {

struct Property {
    PROPVARIANT value{};
    ~Property() { PropVariantClear(&value); }
};

std::wstring stringProperty(IPropertyStore& store, REFPROPERTYKEY key) {
    Property property;
    if (SUCCEEDED(store.GetValue(key, &property.value)) && property.value.vt == VT_LPWSTR
        && property.value.pwszVal)
        return property.value.pwszVal;
    return {};
}

bool sameContainer(const Endpoint& a, const Endpoint& b) noexcept {
    return a.container != GUID{} && a.container == b.container;
}

} // namespace

Event makeEvent(bool manualReset) {
    return Event(CreateEventW(nullptr, manualReset, FALSE, nullptr), &CloseHandle);
}

ComApartment::ComApartment(DWORD model) noexcept : result(CoInitializeEx(nullptr, model)) {}
ComApartment::~ComApartment() { if (SUCCEEDED(result)) CoUninitialize(); }

const Endpoint* Catalog::find(const std::wstring& id) const noexcept {
    const auto found = std::ranges::find(endpoints, id, &Endpoint::id);
    return found == endpoints.end() ? nullptr : &*found;
}

VirtualFamily identifyVirtual(std::wstring name) {
    std::ranges::transform(name, name.begin(), [](wchar_t c) { return std::towlower(c); });
    if ((name.find(L"voicemeeter") != std::wstring::npos))
        return VirtualFamily::voicemeeter;
    if ((name.find(L"vb-audio") != std::wstring::npos) || (name.find(L"cable input") != std::wstring::npos) || (name.find(L"cable output") != std::wstring::npos)
        || (name.find(L"cable-a ") != std::wstring::npos) || (name.find(L"cable-b ") != std::wstring::npos)
        || (name.find(L"cable-c ") != std::wstring::npos) || (name.find(L"cable-d ") != std::wstring::npos))
        return VirtualFamily::cable;
    if ((name.find(L"virtual audio cable") != std::wstring::npos) || (name.find(L"virtual cable") != std::wstring::npos))
        return VirtualFamily::virtualCable;
    if ((name.find(L"jackrouter") != std::wstring::npos) || (name.find(L"synchronous audio router") != std::wstring::npos))
        return VirtualFamily::jack;
    if ((name.find(L"virtual audio") != std::wstring::npos) || (name.find(L"audio virtual") != std::wstring::npos))
        return VirtualFamily::other;
    return VirtualFamily::none;
}

Catalog enumerate(IMMDeviceEnumerator* enumerator) {
    Catalog catalog;
    ComPtr<IMMDeviceEnumerator> created;
    if (!enumerator) {
        catalog.error = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                         IID_PPV_ARGS(&created));
        if (FAILED(catalog.error))
            return catalog;
        enumerator = created.Get();
    }

    for (const auto flow : {eCapture, eRender}) {
        ComPtr<IMMDeviceCollection> collection;
        catalog.error = enumerator->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &collection);
        if (FAILED(catalog.error))
            return catalog;
        UINT count{};
        catalog.error = collection->GetCount(&count);
        if (FAILED(catalog.error))
            return catalog;
        for (UINT index = 0; index < count; ++index) {
            ComPtr<IMMDevice> device;
            if (FAILED(collection->Item(index, &device)))
                continue;
            LPWSTR id{};
            if (FAILED(device->GetId(&id)))
                continue;
            std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> ownedId(id, &CoTaskMemFree);
            Endpoint endpoint;
            endpoint.id = id;
            endpoint.flow = flow;
            ComPtr<IPropertyStore> store;
            if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &store))) {
                endpoint.name = stringProperty(*store.Get(), PKEY_Device_FriendlyName);
                endpoint.interfaceName = stringProperty(*store.Get(), PKEY_DeviceInterface_FriendlyName);
                Property container;
                if (SUCCEEDED(store->GetValue(PKEY_Device_ContainerId, &container.value))
                    && container.value.vt == VT_CLSID && container.value.puuid)
                    endpoint.container = *container.value.puuid;
            }
            endpoint.family = identifyVirtual(endpoint.name + L" " + endpoint.interfaceName);
            if (endpoint.name.empty())
                endpoint.name = endpoint.id;
            catalog.endpoints.push_back(std::move(endpoint));
        }
    }
    return catalog;
}

const wchar_t* routeError(const Catalog& catalog, const Route& route) noexcept {
    const auto* capture = catalog.find(route.input);
    const auto* main = catalog.find(route.main);
    if (!capture || capture->flow != eCapture)
        return routeIssue::input;
    if (!main || main->flow != eRender)
        return routeIssue::main;

    if (capture->family != VirtualFamily::none &&
        (capture->family == main->family || sameContainer(*capture, *main)))
        return routeIssue::loop;
    if (!route.monitor.empty()) {
        const auto* monitor = catalog.find(route.monitor);
        if (!monitor || monitor->flow != eRender)
            return routeIssue::monitor;
        if (monitor == main || monitor->family != VirtualFamily::none)
            return routeIssue::monitorDistinct;
    }
    return nullptr;
}

class Notifications::Listener final : public IMMNotificationClient {
public:
    Listener(const Route& route, HANDLE event)
        : event_(nullptr, &CloseHandle), ids_{route.input, route.main, route.monitor} {
        HANDLE copy{};
        if (DuplicateHandle(GetCurrentProcess(), event, GetCurrentProcess(), &copy,
                            0, FALSE, DUPLICATE_SAME_ACCESS))
            event_.reset(copy);
    }

    bool valid() const noexcept { return event_ != nullptr; }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out)
            return E_POINTER;
        *out = nullptr;
        if (iid != __uuidof(IUnknown) && iid != __uuidof(IMMNotificationClient))
            return E_NOINTERFACE;
        *out = static_cast<IMMNotificationClient*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto remaining = --references_;
        if (remaining == 0)
            delete this;
        return remaining;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR id, DWORD) override { return notify(id); }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR id) override { return notify(id); }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR id) override { return notify(id); }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR id, const PROPERTYKEY key) override {
        return IsEqualPropertyKey(key, PKEY_AudioEngine_DeviceFormat) ? notify(id) : S_OK;
    }

    std::atomic<unsigned> pending{};
private:
    HRESULT notify(LPCWSTR id) noexcept {
        if (id) {
            for (unsigned index = 0; index < 3; ++index) {
                if (ids_[index] == id) {
                    pending.fetch_or(1u << index, std::memory_order_release);
                    SetEvent(event_.get());
                }
            }
        }
        return S_OK;
    }

    std::atomic<ULONG> references_{1};
    Event event_;
    std::wstring ids_[3];
};

Notifications::Notifications(IMMDeviceEnumerator* enumerator, const Route& route, HANDLE event)
    : enumerator_(enumerator) {
    listener_.Attach(new Listener(route, event));
    result = listener_->valid() ? enumerator_->RegisterEndpointNotificationCallback(listener_.Get())
                                : E_OUTOFMEMORY;
}

Notifications::~Notifications() {
    if (SUCCEEDED(result))
        enumerator_->UnregisterEndpointNotificationCallback(listener_.Get());
}

unsigned Notifications::take() noexcept {
    return listener_->pending.exchange(0, std::memory_order_acq_rel);
}

} // namespace voicecore
