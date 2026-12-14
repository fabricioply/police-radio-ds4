#include "radio/capture_stub.hpp"
#include "radio/queue.hpp"
#include <limits>
#include <cmath>
#include <cstring>
#include <iostream>
#include <memory>

using namespace ds4::radio;
using Callback = uintptr_t(*)(void*);
static int original_calls = 0;
static unsigned tick_calls = 0;
static SharedRing* disabling_ring=nullptr;
ULONGLONG WINAPI expiring_tick() { return ++tick_calls == 1 ? 1000 : 1500; }
ULONGLONG WINAPI disabling_tick() {if(++tick_calls==2)disabling_ring->telemetry.controller_speaker=0;return 1000;}
uintptr_t original(void*) { ++original_calls; return 0x12345678; }
void check(bool ok, const char* name, int& failures) {
    std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
    if (!ok) ++failures;
}
int main() {
    int failures = 0;
    auto ring = std::make_unique<SharedRing>();
    std::array<std::byte, 0x820> group{};
    std::array<float, 256> mono;
    mono.fill(0.125f);
    auto* pcm = mono.data();
    std::memcpy(group.data() + 0x670, &pcm, 8);
    const uint32_t channels = 1;
    std::memcpy(group.data() + 0x7d0, &channels, 4);
    std::memcpy(group.data() + 0x810, &kScannerHash, 4);
    ring->enabled = ring->ready = ring->installed = 1;
    ring->heartbeat = static_cast<LONG64>(GetTickCount64());
    auto* memory = build_capture_stub(ring.get(), reinterpret_cast<void*>(&original), reinterpret_cast<void*>(&GetTickCount64));
    auto invoke = reinterpret_cast<Callback>(memory);
    check(invoke(group.data()) == 0x12345678 && original_calls == 1, "original_call_and_return_preserved", failures);
    check(ring->written == 1 && ring->slots[0].sequence == 2 &&
          ring->slots[0].samples[0] == 0.125f && ring->slots[0].samples[1] == 0.125f &&
          ring->slots[0].samples[511] == 0.125f, "scanner_mono_copied_to_stereo", failures);
    check(mono[0] == 0.125f, "mirror_preserves_original", failures);
    ring->exclusive=1;ring->telemetry.controller_speaker=0;
    const auto disabled_before=ring->written;
    invoke(group.data());
    check(ring->written==disabled_before&&mono[0]==0.125f,
          "speaker_off_overrides_ready_receiver_in_actual_callback",failures);
    ring->telemetry.controller_speaker=1;ring->exclusive=0;
    mono.fill(0.125f);
    auto pending=std::make_unique<SharedRing>();
    pending->installed=1; pending->generation=42;
    request_stop(*pending);
    check(pending->stop_requested==1&&!arm_route(*pending,42)&&pending->ready==0,
          "manual_stop_cancels_pending_automatic_start",failures);
    pending->stop_requested=0;
    check(!arm_route(*pending,41),"old_plugin_generation_cannot_arm_route",failures);
    check(arm_route(*pending,42)&&pending->ready==1&&pending->enabled==1,
          "current_uncancelled_generation_arms_route",failures);
    ring->stop_requested=1;
    ring->exclusive=1;
    const auto cancelled_before=ring->written;
    invoke(group.data());
    check(ring->written==cancelled_before&&mono[0]==0.125f,
          "stop_token_overrides_late_ready_write_in_actual_callback",failures);
    ring->stop_requested=0; ring->exclusive=0;
    auto expiring_ring = std::make_unique<SharedRing>();
    expiring_ring->enabled=expiring_ring->ready=expiring_ring->installed=expiring_ring->exclusive=1;
    expiring_ring->heartbeat=1000;
    auto* expiring_memory=build_capture_stub(expiring_ring.get(),reinterpret_cast<void*>(&original),reinterpret_cast<void*>(&expiring_tick));
    reinterpret_cast<Callback>(expiring_memory)(group.data());
    check(expiring_ring->written==1 && mono[0]==0.125f,"lease_expiring_during_capture_preserves_original",failures);
    VirtualFree(expiring_memory,0,MEM_RELEASE);
    auto disabling=std::make_unique<SharedRing>();
    disabling->enabled=disabling->ready=disabling->installed=disabling->exclusive=1;
    disabling->heartbeat=1000;disabling_ring=disabling.get();tick_calls=0;
    auto* disabling_memory=build_capture_stub(disabling.get(),reinterpret_cast<void*>(&original),reinterpret_cast<void*>(&disabling_tick));
    reinterpret_cast<Callback>(disabling_memory)(group.data());
    check(disabling->written==1&&mono[0]==0.125f,"speaker_disabled_during_capture_preserves_original",failures);
    VirtualFree(disabling_memory,0,MEM_RELEASE);disabling_ring=nullptr;
    ring->exclusive = 1;
    ring->heartbeat = static_cast<LONG64>(GetTickCount64());
    invoke(group.data());
    check(mono[0] == 0.0f && mono[255] == 0.0f, "exclusive_suppresses_only_captured_scanner", failures);
    mono.fill(0.125f);
    ring->ready = 0;
    const auto before = ring->written;
    invoke(group.data());
    check(ring->written == before && mono[0] == 0.125f, "missing_output_keeps_original", failures);
    ring->ready = 1;
    ring->heartbeat = static_cast<LONG64>(GetTickCount64()) - 1000;
    invoke(group.data());
    check(ring->written == before && mono[0] == 0.125f, "expired_receiver_keeps_original", failures);
    ring->heartbeat = static_cast<LONG64>(GetTickCount64());
    const uint32_t music_hash = 0x6e24e5b7;
    std::memcpy(group.data() + 0x810, &music_hash, 4);
    invoke(group.data());
    check(ring->written == before && mono[0] == 0.125f, "music_group_never_captured_or_muted", failures);
    std::memcpy(group.data() + 0x810, &kScannerHash, 4);
    ring->installed = 0;
    invoke(group.data());
    check(ring->written == before && mono[0] == 0.125f, "unloaded_plugin_keeps_original", failures);
    LONG64 next = 0;
    std::array<float,512> received{};
    check(read_block(*ring, next, received) && next == 1 && received[0] == 0.125f,
          "receiver_reads_published_frame", failures);
    auto clean = std::make_unique<SharedRing>();
    clean->enabled = clean->ready = clean->installed = 1;
    auto* overflow_memory = build_capture_stub(clean.get(), reinterpret_cast<void*>(&original), reinterpret_cast<void*>(&GetTickCount64));
    auto overflow_invoke = reinterpret_cast<Callback>(overflow_memory);
    for(int i=0;i<40;++i) {
        mono.fill(static_cast<float>(i+1)/100.0f);
        clean->heartbeat = static_cast<LONG64>(GetTickCount64());
        overflow_invoke(group.data());
    }
    next = 0;
    check(read_block(*clean, next, received) && next == 9 && std::abs(received[0]-0.09f)<0.00001f,
          "queue_overflow_discards_stale_frames", failures);
    next = clean->written;
    check(!read_block(*clean,next,received), "empty_queue_does_not_replay_old_audio", failures);
    check(render_sample(0.2f,0.5f) == 0.1f, "radio_volume_applied", failures);
    ring->telemetry.volume_percent=25;
    check(live_radio_gain(*ring)==0.25f,"live_volume_uses_current_shared_control",failures);
    ring->telemetry.volume_percent=0;
    check(render_sample(.8f,live_radio_gain(*ring))==0,"live_zero_volume_mutes_radio_samples",failures);
    ring->telemetry.volume_percent=200;
    check(live_radio_gain(*ring)==1,"invalid_live_volume_clamped",failures);
    check(render_sample(2.0f,1.0f) <= 0.95f && render_sample(-2.0f,1.0f) >= -0.95f,
          "radio_samples_limited", failures);
    check(render_sample(std::numeric_limits<float>::quiet_NaN(),1.0f) == 0.0f,
          "nonfinite_radio_samples_are_silent", failures);
    // Observed in live memory AND cached image b99f876b74d4a77f at RVA4e59a10.
    const unsigned char observed_prologue[] = {
        0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x53,0x48,0x81,0xec,0x98,0x01,0x00,0x00,0x8b
    };
    check(supported_layout(1794606036,observed_prologue), "observed_mixer_layout_accepted", failures);
    check(!supported_layout(0,kSendPrologue.data()), "unsupported_build_rejected", failures);
    auto changed = kSendPrologue; changed[0] ^= 1;
    check(!supported_layout(1794606036,changed.data()), "modified_mixer_code_rejected", failures);
    std::array<unsigned char, 128> code_region{};
    std::memcpy(code_region.data() + 24, kSendSignature.data(), kSendSignature.size());
    check(std::memcmp(kSendSignature.data(), kSendPrologue.data(), kSendPrologue.size()) == 0, "signature_matches_prologue_prefix", failures);
    check(find_unique_signature(code_region.data(), code_region.size(), kSendSignature) == code_region.data() + 24, "unique_signature_scan_finds_single_match", failures);
    std::memcpy(code_region.data() + 80, kSendSignature.data(), kSendSignature.size());
    check(find_unique_signature(code_region.data(), code_region.size(), kSendSignature) == nullptr, "duplicate_signature_match_is_rejected", failures);
    std::array<unsigned char, 16> short_region{};
    check(find_unique_signature(short_region.data(), short_region.size(), kSendSignature) == nullptr, "short_region_signature_scan_returns_null", failures);
    VirtualFree(overflow_memory, 0, MEM_RELEASE);
    VirtualFree(memory, 0, MEM_RELEASE);
    return failures ? 1 : 0;
}
