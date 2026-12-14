#pragma once
#include "radio/shared.hpp"
#include <span>
namespace ds4::radio {
bool read_block(SharedRing& ring, LONG64& next, std::array<float, 512>& output);
void request_stop(SharedRing& ring);
bool arm_route(SharedRing& ring, uint64_t generation);
float render_sample(float value, float gain);
float live_radio_gain(SharedRing& ring);
bool supported_layout(uint32_t version, const unsigned char* prologue);
unsigned char* find_unique_signature(unsigned char* region, size_t size, std::span<const unsigned char> pattern);
unsigned char* find_send_step_by_signature(unsigned char* image_base);
inline constexpr uintptr_t kSendStep = 0x4e59a10;
inline constexpr std::array<unsigned char, 16> kSendPrologue{
    0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x53,0x48,0x81,0xec,0x98,0x01,0x00,0x00
};
inline constexpr std::array<unsigned char, 32> kSendSignature{
    0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x53,0x48,0x81,0xec,0x98,0x01,0x00,0x00,
    0x8b,0x81,0xd0,0x07,0x00,0x00,0x48,0x89,0xce,0x89,0x84,0x24,0x88,0x01,0x00,0x00
};
}
