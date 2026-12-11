#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
namespace ds4::discovery {
enum class Transport { Unknown, Bluetooth, Usb, SonyAdapter };
enum class Presence { Absent, VerifiedDs4, VirtualInput, Unknown };
struct PnpIdentity {
    bool complete=false;
    bool bluetooth=false;
    bool usbip=false;
    bool other_virtual=false;
    bool sony_ds4=false;
    int usbip_port=-1;
    std::wstring container_id;
};
struct ControllerSnapshot {
    unsigned slot=0;
    bool query_complete=false;
    bool backend_running=false;
    std::uint16_t vendor=0,product=0;
    Transport transport=Transport::Unknown;
    std::wstring device_path;
    std::string active_output;
    std::string profile_name;
    PnpIdentity ancestry;
};
struct ControllerIdentity {
    ControllerSnapshot snapshot;
    Presence presence=Presence::Unknown;
    std::string reason;
};
ControllerIdentity classify_controller(ControllerSnapshot snapshot);
bool is_ds4_v2_hardware_id(std::wstring_view hardware_id);
bool is_ds4_hardware_id(std::wstring_view hardware_id);
const char* transport_name(Transport transport);
}
