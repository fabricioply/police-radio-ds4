#pragma once
#include "radio/controller_detection.hpp"
#include <string_view>
namespace ds4::discovery {
// Metadata only: never opens a HID input/output handle or changes device state.
PnpIdentity inspect_interface_ancestry(std::wstring_view interface_path);
}
