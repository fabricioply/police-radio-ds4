#pragma once
#include <windows.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace ds4::radio {
inline constexpr uint32_t kMagic = 0x34524450;
inline constexpr uint32_t kVersion = 4;
inline constexpr uint32_t kScannerHash = 0x843c78a4;
inline constexpr size_t kFrame = 256;
inline constexpr size_t kSlots = 32;
struct alignas(64) Slot {
    volatile LONG64 sequence;
    std::array<float, kFrame * 2> samples;
};
struct alignas(64) Telemetry {
    volatile LONG volume_percent=50;
    volatile LONG worker_pid;
    volatile LONG state; // 0 absent, 1 starting, 2 playing, 3 failed, 4 stopped, 5 discovery waiting, 6 ambiguous
    volatile LONG last_hresult;
    volatile LONG peak_permille;
    volatile LONG padding_frames;
    volatile LONG64 played;
    volatile LONG64 consumed;
    volatile LONG64 dropped;
    volatile LONG64 waits;
    char endpoint_name[256];
    char error_text[192];
    volatile LONG detection_code;
    volatile LONG controller_slot;
    volatile LONG controller_transport;
    char detection_reason[192];
    volatile LONG controller_speaker=1; // Uses existing v4 telemetry padding.
    volatile LONG64 worker_epoch=0;
    volatile LONG backend_mode=0; // 1 direct native, 2 DS4Windows virtual audio.
};
struct alignas(64) SharedRing {
    uint32_t magic;
    uint32_t version;
    volatile LONG enabled;
    volatile LONG ready;
    volatile LONG64 heartbeat;
    volatile LONG64 written;
    volatile LONG installed;
    volatile LONG exclusive;
    volatile LONG64 captured;
    uint64_t generation;
    volatile LONG64 stop_requested;
    Slot slots[kSlots];
    Telemetry telemetry;
};
static_assert(offsetof(SharedRing, heartbeat) == 16);
static_assert(offsetof(SharedRing, written) == 24);
static_assert(offsetof(SharedRing, installed) == 32);
static_assert(offsetof(SharedRing, exclusive) == 36);
static_assert(offsetof(SharedRing, captured) == 40);
static_assert(offsetof(SharedRing, stop_requested) == 56);
static_assert(offsetof(SharedRing, slots) == 64);
static_assert(sizeof(Slot) == 2112);
static_assert(offsetof(SharedRing,telemetry)+offsetof(Telemetry,controller_speaker)==68356);
static_assert(offsetof(SharedRing,telemetry)+offsetof(Telemetry,worker_epoch)==68360);
static_assert(offsetof(SharedRing,telemetry)+offsetof(Telemetry,backend_mode)==68368);
static_assert(sizeof(SharedRing)==68416);
inline std::wstring mapping_name(DWORD pid) { return L"Local\\PoliceRadioDS4-v" + std::to_wstring(kVersion) + L"-" + std::to_wstring(pid); }
}
