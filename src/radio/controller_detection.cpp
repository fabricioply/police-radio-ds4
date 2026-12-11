#include "radio/controller_detection.hpp"
#include <utility>
#include <algorithm>
#include <cwctype>
#include <regex>
namespace ds4::discovery {
bool is_ds4_hardware_id(std::wstring_view hardware_id) {
    if(is_ds4_v2_hardware_id(hardware_id))return true;
    std::wstring id(hardware_id);
    std::transform(id.begin(),id.end(),id.begin(),[](wchar_t ch){return static_cast<wchar_t>(std::towupper(ch));});
    // VIIPER exposes the original Sony DS4 USB persona, even for v2 input.
    static const std::wregex usb(LR"(VID_054C&PID_05C4($|[^0-9A-F]))");
    return std::regex_search(id,usb);
}
bool is_ds4_v2_hardware_id(std::wstring_view hardware_id) {
    std::wstring id(hardware_id);
    std::transform(id.begin(),id.end(),id.begin(),[](wchar_t ch){return static_cast<wchar_t>(std::towupper(ch));});
    static const std::wregex usb(LR"(VID_054C&PID_09CC($|[^0-9A-F]))");
    static const std::wregex bluetooth(LR"(VID&0002054C_PID&09CC($|[^0-9A-F]))");
    return std::regex_search(id,usb)||std::regex_search(id,bluetooth);
}
ControllerIdentity classify_controller(ControllerSnapshot snapshot) {
    ControllerIdentity result{std::move(snapshot),Presence::Unknown,{}};
    const auto& input=result.snapshot;
    if(!input.query_complete||!input.backend_running) {
        result.reason="DS4Windows status unavailable; physical presence unknown";return result;
    }
    if(input.device_path.empty()&&input.vendor==0&&input.product==0) {
        result.presence=Presence::Absent;result.reason="No input assigned to this DS4Windows slot";return result;
    }
    if(input.device_path.empty()) {result.reason="Input identity reply lacks a device path";return result;}
    if(input.ancestry.usbip||input.ancestry.other_virtual) {
        result.presence=Presence::VirtualInput;result.reason="Virtual input is not proof of a physical DS4";return result;
    }
    if(input.vendor!=0x054c||input.product!=0x09cc) {
        result.reason="Input model not in the verified Sony DS4 v2 allowlist";return result;
    }
    if(!input.ancestry.complete||!input.ancestry.sony_ds4) {
        result.reason="Physical ancestry unavailable (possibly hidden); do not assume disconnected or ready";return result;
    }
    if(input.transport==Transport::Bluetooth&&!input.ancestry.bluetooth) {
        result.reason="Backend transport disagrees with Bluetooth ancestry";return result;
    }
    if(input.transport==Transport::Unknown||input.transport==Transport::SonyAdapter) {
        result.reason="Input transport not supported for automatic routing";return result;
    }
    result.presence=Presence::VerifiedDs4;result.reason="Sony DS4 v2 input verified through backend and PnP ancestry";
    return result;
}
const char* transport_name(Transport value) {
    switch(value) {case Transport::Bluetooth:return "Bluetooth";case Transport::Usb:return "USB";
        case Transport::SonyAdapter:return "Sony adapter";default:return "unknown";}
}
}
