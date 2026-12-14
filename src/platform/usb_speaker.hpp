#pragma once
#include <string>
#include <vector>

namespace ds4::platform {
std::vector<std::wstring> enumerate_physical_usb_ds4_hid_paths();
bool set_usb_ds4_speaker_enabled(bool enabled, std::string* diagnostic = nullptr);
}
