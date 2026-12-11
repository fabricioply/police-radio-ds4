#pragma once
#include "audio/endpoint.hpp"
#include <cstdint>

namespace ds4 {
std::vector<float> make_test_tone(unsigned sample_rate, unsigned channels, float amplitude = 0.03f);
AudioResult playback_wait_result(DWORD wait_result);
}
