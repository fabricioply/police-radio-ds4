#include "radio/capture_stub.hpp"
#include <cstring>
#include <stdexcept>
extern "C" unsigned char ds4_stub_begin[], ds4_stub_end[];
extern "C" unsigned char ds4_stub_control[], ds4_stub_tick[], ds4_stub_original[];
namespace ds4::radio {
void* build_capture_stub(SharedRing* ring, void* original, void* tick) {
    const auto size = static_cast<size_t>(ds4_stub_end - ds4_stub_begin);
    if (size == 0 || size > 4096) throw std::runtime_error("Invalid capture template size");
    auto* memory = static_cast<unsigned char*>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!memory) throw std::runtime_error("Cannot allocate capture callback");
    std::memcpy(memory, ds4_stub_begin, size);
    std::memcpy(memory + (ds4_stub_control - ds4_stub_begin), &ring, sizeof(ring));
    std::memcpy(memory + (ds4_stub_tick - ds4_stub_begin), &tick, sizeof(tick));
    std::memcpy(memory + (ds4_stub_original - ds4_stub_begin), &original, sizeof(original));
    DWORD old = 0;
    if (!VirtualProtect(memory, size, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(memory, 0, MEM_RELEASE);
        throw std::runtime_error("Cannot protect capture callback");
    }
    FlushInstructionCache(GetCurrentProcess(), memory, size);
    return memory;
}
}
