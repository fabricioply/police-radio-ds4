#include "audio/output.hpp"
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <mmreg.h>
#include <ks.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <numbers>
#include <stdexcept>
namespace ds4 {
std::vector<float> make_test_tone(unsigned sample_rate, unsigned channels, float amplitude) {
    if (sample_rate < 8000 || sample_rate > 384000 || channels == 0 || channels > 32)
        throw std::invalid_argument("Unsupported sample rate or channel count");
    if (!std::isfinite(amplitude) || amplitude < 0.01f || amplitude > 0.25f)
        throw std::invalid_argument("Test tone amplitude must be between 1% and 25%");
    const auto frames = sample_rate / 2;
    const unsigned ramp = std::max(1u, sample_rate / 100);
    std::vector<float> samples(static_cast<size_t>(frames) * channels, 0.0f);
    for (unsigned frame = 0; frame < frames; ++frame) {
        const double envelope = std::min({1.0, static_cast<double>(frame) / ramp, static_cast<double>(frames - 1 - frame) / ramp});
        const float value = static_cast<float>(amplitude * envelope * std::sin(2.0 * std::numbers::pi * 440.0 * frame / sample_rate));
        // Four-channel virtual pads may dedicate extra channels to actuators.
        for (unsigned channel = 0; channel < std::min(channels, 2u); ++channel)
            samples[static_cast<size_t>(frame) * channels + channel] = value;
    }
    return samples;
}
AudioResult playback_wait_result(DWORD result) {
    if (result == WAIT_OBJECT_0) return {true, S_OK, L"Audio buffer ready"};
    return {false, result == WAIT_TIMEOUT ? HRESULT_FROM_WIN32(ERROR_TIMEOUT) : E_FAIL,
            result == WAIT_TIMEOUT ? L"Audio device stopped responding (3 s timeout)" : L"Audio event wait failed"};
}
AudioResult play_test_tone(std::wstring_view endpoint_id, float amplitude) {
    if (endpoint_id.empty()) return {false, E_INVALIDARG, L"An explicit endpoint ID is required"};
    if (!std::isfinite(amplitude) || amplitude < 0.01f || amplitude > 0.25f)
        return {false, E_INVALIDARG, L"Test tone amplitude must be between 1% and 25%"};
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    struct ComScope { HRESULT hr; ~ComScope() { if (SUCCEEDED(hr)) CoUninitialize(); } } com_scope{com};
    if (FAILED(com) && com != RPC_E_CHANGED_MODE) return {false, com, L"COM initialization failed"};
    using Microsoft::WRL::ComPtr;
    ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
    if (FAILED(hr)) return {false, hr, L"Audio enumerator unavailable"};
    ComPtr<IMMDevice> device;
    const std::wstring id(endpoint_id);
    hr = enumerator->GetDevice(id.c_str(), &device);
    if (FAILED(hr)) return {false, hr, L"Selected endpoint does not exist; no fallback was used"};
    ComPtr<IAudioClient> client;
    hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &client);
    if (FAILED(hr)) return {false, hr, L"Cannot activate selected endpoint"};
    WAVEFORMATEX* raw_format = nullptr;
    hr = client->GetMixFormat(&raw_format);
    if (FAILED(hr)) return {false, hr, L"Cannot obtain endpoint format"};
    const auto free_format = [](WAVEFORMATEX* ptr) { CoTaskMemFree(ptr); };
    std::unique_ptr<WAVEFORMATEX, decltype(free_format)> format(raw_format, free_format);
    bool floating = format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
    bool pcm = format->wFormatTag == WAVE_FORMAT_PCM;
    if (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE && format->cbSize >= 22) {
        const auto* ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(format.get());
        floating = IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
        pcm = IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_PCM);
    }
    const unsigned bits = format->wBitsPerSample;
    if ((!floating || bits != 32) && (!pcm || (bits != 16 && bits != 24 && bits != 32)))
        return {false, AUDCLNT_E_UNSUPPORTED_FORMAT, L"Unsupported endpoint sample format"};
    if (format->nChannels == 0 || format->nChannels > 32 || format->nSamplesPerSec < 8000 ||
        format->nSamplesPerSec > 384000 || format->nBlockAlign != format->nChannels * (bits / 8))
        return {false, AUDCLNT_E_UNSUPPORTED_FORMAT, L"Invalid endpoint format"};
    hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
                            1000000, 0, format.get(), nullptr);
    if (FAILED(hr)) return {false, hr, L"Cannot initialize shared audio output"};
    HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!event) return {false, HRESULT_FROM_WIN32(GetLastError()), L"Cannot create audio event"};
    struct EventScope { HANDLE event; ~EventScope() { CloseHandle(event); } } event_scope{event};
    hr = client->SetEventHandle(event);
    if (FAILED(hr)) return {false, hr, L"Cannot set audio event"};
    ComPtr<IAudioRenderClient> renderer;
    hr = client->GetService(IID_PPV_ARGS(&renderer));
    if (FAILED(hr)) return {false, hr, L"Render service unavailable"};
    UINT32 capacity = 0;
    hr = client->GetBufferSize(&capacity);
    if (FAILED(hr)) return {false, hr, L"Cannot obtain buffer size"};
    const auto samples = make_test_tone(format->nSamplesPerSec, format->nChannels, amplitude);
    const auto frames = static_cast<UINT32>(samples.size() / format->nChannels);
    UINT32 written = 0;
    bool started = false;
    struct StopScope { IAudioClient* client; bool& started; ~StopScope() { if (started) client->Stop(); } } stop_scope{client.Get(), started};
    const ULONGLONG deadline = GetTickCount64() + 5000;
    for (;;) {
        UINT32 padding = 0;
        hr = client->GetCurrentPadding(&padding);
        if (FAILED(hr)) return {false, hr, L"Audio endpoint disconnected or invalidated"};
        if (written == frames && padding == 0) return {true, S_OK, L"Test tone sent to the selected endpoint; confirm sound on the DS4"};
        if (GetTickCount64() >= deadline) return {false, HRESULT_FROM_WIN32(ERROR_TIMEOUT), L"Audio stream exceeded its deadline"};
        if (padding > capacity) return {false, E_FAIL, L"Invalid audio buffer padding"};
        const UINT32 count = std::min(capacity - padding, frames - written);
        if (count) {
            BYTE* buffer = nullptr;
            hr = renderer->GetBuffer(count, &buffer);
            if (FAILED(hr)) return {false, hr, L"Cannot acquire audio buffer"};
            const size_t values = static_cast<size_t>(count) * format->nChannels;
            for (size_t i = 0; i < values; ++i) {
                const float value = samples[static_cast<size_t>(written) * format->nChannels + i];
                if (floating) std::memcpy(buffer + i * 4, &value, 4);
                else {
                    const double scale = bits == 16 ? 32767.0 : bits == 24 ? 8388607.0 : 2147483647.0;
                    const int32_t integer = static_cast<int32_t>(std::lround(value * scale));
                    std::memcpy(buffer + i * (bits / 8), &integer, bits / 8);
                }
            }
            hr = renderer->ReleaseBuffer(count, 0);
            if (FAILED(hr)) return {false, hr, L"Cannot submit audio buffer"};
            written += count;
        }
        if (!started) {
            hr = client->Start();
            if (FAILED(hr)) return {false, hr, L"Cannot start audio playback"};
            started = true;
        }
        const auto result = playback_wait_result(WaitForSingleObject(event, 3000));
        if (!result.ok) return result;
    }
}
}
