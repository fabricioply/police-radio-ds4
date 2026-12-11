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
}
