#include "platform/usb_speaker.hpp"
#include "radio/controller_detection.hpp"
#include <windows.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <algorithm>
#include <array>
#include <cwctype>

extern "C" {
#include <hidsdi.h>
}

namespace ds4::platform {
namespace {
std::wstring upper(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](wchar_t ch) { return static_cast<wchar_t>(std::towupper(ch)); });
    return value;
}

bool is_physical_usb_ds4_node(DEVINST node) {
    bool usb_ds4 = false;
    for (unsigned depth = 0; depth < 24; ++depth) {
        ULONG size = 0;
        if (CM_Get_Device_ID_Size(&size, node, 0) != CR_SUCCESS || size == 0 || size > 4096) return false;
        std::wstring raw(size + 1, L'\0');
        if (CM_Get_Device_IDW(node, raw.data(), size + 1, 0) != CR_SUCCESS) return false;
        raw.resize(size);
        const auto id = upper(raw);
        if (id.find(L"USBIP_WIN2") != std::wstring::npos ||
            id.starts_with(L"ROOT\\VIGEM") ||
            id.starts_with(L"ROOT\\VIRTUAL") ||
            id.starts_with(L"ROOT\\VIIPER") ||
            id.starts_with(L"BTHENUM\\") ||
            id.starts_with(L"BTHLEDEVICE\\")) {
            return false;
        }
        if (id.starts_with(L"USB\\") && ds4::discovery::is_ds4_v2_hardware_id(id)) {
            usb_ds4 = true;
        }
        if (id == L"HTREE\\ROOT\\0") return usb_ds4;
        DEVINST parent = 0;
        if (CM_Get_Parent(&parent, node, 0) != CR_SUCCESS) return false;
        node = parent;
    }
    return false;
}
} // namespace

std::vector<std::wstring> enumerate_physical_usb_ds4_hid_paths() {
    std::vector<std::wstring> result;
    GUID hid_guid{};
    HidD_GetHidGuid(&hid_guid);
    HDEVINFO devices = SetupDiGetClassDevsW(&hid_guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (devices == INVALID_HANDLE_VALUE) return result;
    struct DeviceSetGuard {
        HDEVINFO handle;
        ~DeviceSetGuard() { SetupDiDestroyDeviceInfoList(handle); }
    } set_guard{devices};

    for (DWORD index = 0; index < 1024; ++index) {
        SP_DEVICE_INTERFACE_DATA item{};
        item.cbSize = sizeof(item);
        if (!SetupDiEnumDeviceInterfaces(devices, nullptr, &hid_guid, index, &item)) break;
        DWORD required = 0;
        SetupDiGetDeviceInterfaceDetailW(devices, &item, nullptr, 0, &required, nullptr);
        if (required < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W) || required > 65536) continue;
        std::vector<BYTE> buffer(required, 0);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buffer.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        SP_DEVINFO_DATA info{};
        info.cbSize = sizeof(info);
        if (!SetupDiGetDeviceInterfaceDetailW(devices, &item, detail, required, nullptr, &info)) continue;

        HANDLE metadata = CreateFileW(detail->DevicePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                      nullptr, OPEN_EXISTING, 0, nullptr);
        if (metadata == INVALID_HANDLE_VALUE) continue;
        struct HandleGuard {
            HANDLE h;
            ~HandleGuard() { CloseHandle(h); }
        } meta_guard{metadata};

        HIDD_ATTRIBUTES attrs{};
        attrs.Size = sizeof(attrs);
        if (!HidD_GetAttributes(metadata, &attrs)) continue;
        if (attrs.VendorID != 0x054C || attrs.ProductID != 0x09CC) continue;
        if (!is_physical_usb_ds4_node(static_cast<DEVINST>(info.DevInst))) continue;

        PHIDP_PREPARSED_DATA preparsed = nullptr;
        if (!HidD_GetPreparsedData(metadata, &preparsed) || !preparsed) continue;
        HIDP_CAPS caps{};
        const NTSTATUS status = HidP_GetCaps(preparsed, &caps);
        HidD_FreePreparsedData(preparsed);
        if (status != HIDP_STATUS_SUCCESS) continue;
        if (caps.UsagePage != 1 || caps.Usage != 5 || caps.OutputReportByteLength < 32 || caps.OutputReportByteLength > 64) {
            continue;
        }
        const std::wstring path(detail->DevicePath);
        if (std::none_of(result.begin(), result.end(), [&](const std::wstring& existing) {
                return _wcsicmp(existing.c_str(), path.c_str()) == 0;
            })) {
            result.push_back(path);
        }
    }
    return result;
}

bool set_usb_ds4_speaker_enabled(bool enabled, std::string* diagnostic) {
    const auto paths = enumerate_physical_usb_ds4_hid_paths();
    if (paths.empty()) {
        if (diagnostic) *diagnostic = "No physical USB DS4 HID interface found";
        return false;
    }
    if (paths.size() > 1) {
        if (diagnostic) *diagnostic = "Multiple physical USB DS4 HID interfaces found";
        return false;
    }
    HANDLE device = CreateFileW(paths.front().c_str(), GENERIC_READ | GENERIC_WRITE,
                                FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (device == INVALID_HANDLE_VALUE) {
        if (diagnostic) *diagnostic = "Cannot open physical USB DS4 HID interface";
        return false;
    }
    struct HandleGuard {
        HANDLE h;
        ~HandleGuard() { CloseHandle(h); }
    } device_guard{device};

    // DS4 USB output report 0x05 (32 bytes): validity 0xF0 updates audio mixer without claiming rumble/lightbar.
    std::array<BYTE, 32> report{};
    report[0] = 0x05;
    report[1] = 0xF0;
    report[19] = 0x00;
    report[20] = 0x00;
    report[21] = 0x00;
    report[22] = enabled ? 0x4F : 0x00;
    DWORD written = 0;
    if (!WriteFile(device, report.data(), static_cast<DWORD>(report.size()), &written, nullptr) || written < report.size()) {
        if (diagnostic) *diagnostic = "USB DS4 speaker HID control write failed";
        return false;
    }
    return true;
}
} // namespace ds4::platform
