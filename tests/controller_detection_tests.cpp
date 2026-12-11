#include "radio/controller_detection.hpp"
#include <iostream>
using namespace ds4::discovery;
ControllerSnapshot physical_ds4() {
    ControllerSnapshot input;input.slot=1;input.query_complete=input.backend_running=true;
    input.vendor=0x054c;input.product=0x09cc;input.transport=Transport::Bluetooth;
    input.device_path=L"fixture-physical-ds4";input.ancestry.complete=input.ancestry.bluetooth=input.ancestry.sony_ds4=true;
    return input;
}
int main() {
    int failed=0;auto check=[&](bool good,const char* name){std::cout<<(good?"PASS ":"FAIL ")<<name<<'\n';if(!good)++failed;};
    check(is_ds4_v2_hardware_id(L"HID\\VID_054C&PID_09CC&COL01"),"usb_form_identity_recognized");
    check(is_ds4_v2_hardware_id(L"BTHENUM\\{service}_vid&0002054c_pid&09cc"),"bluetooth_form_identity_recognized");
    check(!is_ds4_v2_hardware_id(L"BTHENUM\\{service}_VID&0002054C_PID&0CE6"),"bluetooth_dualsense_not_ds4");
    check(!is_ds4_v2_hardware_id(L"HID\\VID_054C&PID_09CC0"),"product_prefix_is_not_exact_identity");
    check(is_ds4_hardware_id(L"USB\\VID_054C&PID_05C4&MI_00"),"viiper_ds4_v1_audio_persona_is_sony_ds4");
    check(!is_ds4_hardware_id(L"USB\\VID_054C&PID_05C40")&&!is_ds4_hardware_id(L"USB\\VID_054C&PID_0CE6"),"virtual_ds4_match_does_not_accept_prefix_or_dualsense");
    auto input=physical_ds4();check(classify_controller(input).presence==Presence::VerifiedDs4,"backend_and_physical_bluetooth_ancestry_agree");
    input.ancestry.usbip=true;check(classify_controller(input).presence==Presence::VirtualInput,"virtual_ds4_is_not_physical");
    input=physical_ds4();input.ancestry.other_virtual=true;check(classify_controller(input).presence==Presence::VirtualInput,"other_virtual_bus_is_not_physical");
    input=physical_ds4();input.ancestry.complete=false;check(classify_controller(input).presence==Presence::Unknown,"hidden_or_unreadable_does_not_mean_absent");
    input=physical_ds4();input.ancestry.bluetooth=false;check(classify_controller(input).presence==Presence::Unknown,"transport_mismatch_rejected");
    input=physical_ds4();input.vendor=0x1234;check(classify_controller(input).presence==Presence::Unknown,"generic_controller_name_cannot_override_ids");
    input=physical_ds4();input.product=0x0ce6;check(classify_controller(input).presence==Presence::Unknown,"dualsense_not_mistaken_for_ds4");
    input=physical_ds4();input.query_complete=false;check(classify_controller(input).presence==Presence::Unknown,"partial_backend_query_not_ready");
    input=physical_ds4();input.device_path.clear();check(classify_controller(input).presence==Presence::Unknown,"missing_path_cannot_prove_physical_input");
    input={};input.query_complete=input.backend_running=true;check(classify_controller(input).presence==Presence::Absent,"empty_backend_slot_is_absent");
    return failed?1:0;
}
