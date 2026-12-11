#pragma once
#include "radio/shared.hpp"
namespace ds4::radio {
void* build_capture_stub(SharedRing* ring, void* original, void* tick_function);
}
