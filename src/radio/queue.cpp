#include "radio/queue.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace ds4::radio {
float live_radio_gain(SharedRing& ring) { return std::clamp(InterlockedCompareExchange(&ring.telemetry.volume_percent,0,0),0L,100L)/100.0f; }
void request_stop(SharedRing& ring) {
    InterlockedExchange64(&ring.stop_requested,1);
    InterlockedExchange(&ring.ready,0);
    InterlockedExchange(&ring.enabled,0);
}
bool arm_route(SharedRing& ring, uint64_t generation) {
    auto allowed=[&]{return ring.generation==generation &&
        InterlockedCompareExchange(&ring.installed,0,0)==1 &&
        InterlockedCompareExchange64(&ring.stop_requested,0,0)==0;};
    if(!allowed()) return false;
    InterlockedExchange(&ring.enabled,1);
    InterlockedExchange(&ring.ready,1);
    if(!allowed()) {
        InterlockedExchange(&ring.ready,0);
        InterlockedExchange(&ring.enabled,0);
        return false;
    }
    return true;
}
bool read_block(SharedRing& ring, LONG64& next, std::array<float,512>& output) {
    const auto written = InterlockedCompareExchange64(&ring.written,0,0);
    if (written <= next) return false;
    if (written-next > static_cast<LONG64>(kSlots)) next=written-kSlots;
    auto& slot = ring.slots[static_cast<size_t>(next)%kSlots];
    const LONG64 expected = (next+1)*2;
    if (InterlockedCompareExchange64(&slot.sequence,0,0) != expected) return false;
    std::copy(slot.samples.begin(),slot.samples.end(),output.begin());
    MemoryBarrier();
    if (InterlockedCompareExchange64(&slot.sequence,0,0) != expected) return false;
    ++next;
    return true;
}
float render_sample(float value, float gain) {
    if (!std::isfinite(value) || !std::isfinite(gain)) return 0;
    return std::clamp(value*gain,-0.95f,0.95f);
}
bool supported_layout(uint32_t version, const unsigned char* prologue) {
    return version==1794606036 && prologue && std::memcmp(prologue,kSendPrologue.data(),kSendPrologue.size())==0;
}
unsigned char* find_unique_signature(unsigned char* region, size_t size, std::span<const unsigned char> pattern) {
    if (!region || pattern.empty() || size < pattern.size()) return nullptr;
    unsigned char* match = nullptr;
    const size_t limit = size - pattern.size();
    for (size_t offset = 0; offset <= limit; ++offset) {
        if (std::memcmp(region + offset, pattern.data(), pattern.size()) == 0) {
            if (match != nullptr) return nullptr;
            match = region + offset;
        }
    }
    return match;
}
unsigned char* find_send_step_by_signature(unsigned char* image_base) {
    if (!image_base) return nullptr;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image_base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x10000) return nullptr;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image_base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return nullptr;
    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(section[i].Name, ".text", 5) == 0 && (section[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0) {
            const size_t span = section[i].Misc.VirtualSize ? section[i].Misc.VirtualSize : section[i].SizeOfRawData;
            return find_unique_signature(image_base + section[i].VirtualAddress, span, kSendSignature);
        }
    }
    return nullptr;
}
}
