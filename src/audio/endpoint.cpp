#include "audio/endpoint.hpp"
#include "platform/pnp_identity.hpp"
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>
#include <stdexcept>
#include <cmath>
namespace ds4 {
namespace {
template<typename Operation>
AudioResult access_volume(std::wstring_view id, Operation operation) {
    if (id.empty()) return {false, E_INVALIDARG, L"An explicit endpoint ID is required"};
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    struct Scope { HRESULT hr; ~Scope() { if (SUCCEEDED(hr)) CoUninitialize(); } } scope{com};
    if (FAILED(com) && com != RPC_E_CHANGED_MODE) return {false, com, L"COM initialization failed"};
    using Microsoft::WRL::ComPtr;
    ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
    if (FAILED(hr)) return {false, hr, L"Audio enumerator unavailable"};
    ComPtr<IMMDevice> device;
    const std::wstring owned_id(id);
    hr = enumerator->GetDevice(owned_id.c_str(), &device);
    if (FAILED(hr)) return {false, hr, L"Selected endpoint does not exist; no fallback was used"};
    ComPtr<IAudioEndpointVolume> control;
    hr = device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, &control);
    if (FAILED(hr)) return {false, hr, L"Endpoint volume control unavailable"};
    hr = operation(control.Get());
    return {SUCCEEDED(hr), hr, SUCCEEDED(hr) ? L"Explicit endpoint volume accessed" : L"Endpoint volume operation failed"};
}
}
AudioResult get_endpoint_volume(std::wstring_view id, float& volume, bool& muted) {
    return access_volume(id, [&](IAudioEndpointVolume* control) {
        HRESULT hr = control->GetMasterVolumeLevelScalar(&volume);
        if (FAILED(hr)) return hr;
        BOOL mute = FALSE;
        hr = control->GetMute(&mute);
        if (SUCCEEDED(hr)) muted = mute != FALSE;
        return hr;
    });
}
AudioResult set_endpoint_volume(std::wstring_view id, float volume) {
    if (!std::isfinite(volume) || volume < 0.0f || volume > 1.0f)
        return {false, E_INVALIDARG, L"Endpoint volume must be between 0% and 100%"};
    return access_volume(id, [&](IAudioEndpointVolume* control) {
        return control->SetMasterVolumeLevelScalar(volume, nullptr);
    });
}
std::vector<EndpointInfo> enumerate_render_endpoints() {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    struct Scope { HRESULT hr; ~Scope() { if (SUCCEEDED(hr)) CoUninitialize(); } } scope{com};
    if (FAILED(com) && com != RPC_E_CHANGED_MODE) throw std::runtime_error("COM initialization failed");
    using Microsoft::WRL::ComPtr;
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))))
        throw std::runtime_error("Audio endpoint enumerator unavailable");
    ComPtr<IMMDeviceCollection> collection;
    if (FAILED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &collection)))
        throw std::runtime_error("Cannot enumerate active audio endpoints");
    UINT count = 0;
    if (FAILED(collection->GetCount(&count))) throw std::runtime_error("Cannot count endpoints");
    std::vector<EndpointInfo> endpoints;
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        if (FAILED(collection->Item(i, &device))) continue;
        LPWSTR raw = nullptr;
        if (FAILED(device->GetId(&raw))) continue;
        EndpointInfo info{raw, L"(unnamed endpoint)"};
        CoTaskMemFree(raw);
        ComPtr<IPropertyStore> properties;
        if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &properties))) {
            PROPVARIANT value;
            PropVariantInit(&value);
            if (SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName, &value)) && value.vt == VT_LPWSTR)
                info.name = value.pwszVal;
            PropVariantClear(&value);
        }
        endpoints.push_back(std::move(info));
    }
    return endpoints;
}
std::optional<EndpointInfo> select_endpoint(std::span<const EndpointInfo> endpoints, std::wstring_view id) {
    if (id.empty()) return std::nullopt;
    for (const auto& endpoint : endpoints) if (endpoint.id == id) return endpoint;
    return std::nullopt;
}
std::vector<discovery::EndpointSnapshot> enumerate_discovery_endpoints() {
    const HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    struct ComScope{HRESULT value;~ComScope(){if(SUCCEEDED(value))CoUninitialize();}} scope{com};
    if(FAILED(com)&&com!=RPC_E_CHANGED_MODE)throw std::runtime_error("COM initialization failed during discovery");
    using Microsoft::WRL::ComPtr;
    ComPtr<IMMDeviceEnumerator> enumerator;
    if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&enumerator))))throw std::runtime_error("Discovery audio enumerator unavailable");
    ComPtr<IMMDeviceCollection> collection;
    if(FAILED(enumerator->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,&collection)))throw std::runtime_error("Discovery audio enumeration failed");
    UINT count=0;if(FAILED(collection->GetCount(&count))||count>1024)throw std::runtime_error("Invalid discovery endpoint count");
    // NAudio 2.2.1 PropertyKeys.cs / Windows endpoint property: InterfaceKey.
    const PROPERTYKEY interface_key{{0x233164c8,0x1b2c,0x4c7d,{0xbc,0x68,0xb6,0x71,0x68,0x7a,0x25,0x67}},1};
    std::vector<discovery::EndpointSnapshot> result;
    for(UINT index=0;index<count;++index) {
        ComPtr<IMMDevice> device;if(FAILED(collection->Item(index,&device)))continue;
        LPWSTR id=nullptr;if(FAILED(device->GetId(&id)))continue;
        discovery::EndpointSnapshot endpoint;endpoint.id=id;CoTaskMemFree(id);
        DWORD state=0;endpoint.active=SUCCEEDED(device->GetState(&state))&&(state&DEVICE_STATE_ACTIVE)!=0;
        ComPtr<IPropertyStore> properties;
        if(SUCCEEDED(device->OpenPropertyStore(STGM_READ,&properties))) {
            auto read=[&](const PROPERTYKEY& key) {
                PROPVARIANT value;PropVariantInit(&value);std::wstring text;
                if(SUCCEEDED(properties->GetValue(key,&value))&&value.vt==VT_LPWSTR&&value.pwszVal)text=value.pwszVal;
                PropVariantClear(&value);return text;
            };
            endpoint.name=read(PKEY_Device_FriendlyName);
            endpoint.description=read(PKEY_Device_DeviceDesc);
            endpoint.ancestry=discovery::inspect_interface_ancestry(read(interface_key));
        }
        result.push_back(std::move(endpoint));
    }
    return result;
}
}
