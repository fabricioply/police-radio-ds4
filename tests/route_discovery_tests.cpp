#include "radio/route_discovery.hpp"
#include <iostream>
using namespace ds4::discovery;
DiscoverySnapshot ready_snapshot() {
    DiscoverySnapshot snapshot;snapshot.backend_available=true;
    ControllerSnapshot input;input.slot=1;input.query_complete=input.backend_running=true;
    input.vendor=0x054c;input.product=0x09cc;input.transport=Transport::Bluetooth;
    input.device_path=L"fixture-input-1";input.active_output="ViiperDS4";input.profile_name="LARP-DS4-NativeTouch";
    input.ancestry.complete=input.ancestry.bluetooth=input.ancestry.sony_ds4=true;
    snapshot.controllers.push_back(input);
    EndpointSnapshot endpoint;endpoint.id=L"fixture-ds4-audio";endpoint.name=L"DS4Windows Controller 1 Audio (Wireless Controller)";
    endpoint.description=L"DS4Windows Controller 1 Audio";endpoint.active=true;
    endpoint.ancestry.complete=endpoint.ancestry.usbip=endpoint.ancestry.sony_ds4=true;endpoint.ancestry.usbip_port=7;
    snapshot.endpoints.push_back(endpoint);return snapshot;
}
int main() {
    int failed=0;auto check=[&](bool good,const char* name){std::cout<<(good?"PASS ":"FAIL ")<<name<<'\n';if(!good)++failed;};
    auto snapshot=ready_snapshot();check(discover_route(snapshot).ready(),"unique_physical_input_and_associated_virtual_output_ready");
    snapshot.observation_started=100;snapshot.observation_completed=3000;
    check(!discover_route(snapshot).ready(),"slow_collection_cannot_refresh_old_physical_evidence");
    snapshot.observation_completed=200;
    check(discover_route(snapshot).ready(),"bounded_collection_evidence_remains_eligible");
    snapshot.backend_available=false;check(discover_route(snapshot).state==Decision::BackendUnavailable,"endpoint_without_backend_not_ready");
    snapshot=ready_snapshot();snapshot.controllers.clear();check(discover_route(snapshot).state==Decision::NoController,"endpoint_without_controller_not_ready");
    snapshot=ready_snapshot();snapshot.endpoints[0].ancestry.usbip=false;check(!discover_route(snapshot).ready(),"friendly_name_alone_is_not_identity");
    snapshot=ready_snapshot();snapshot.endpoints[0].ancestry.complete=false;check(!discover_route(snapshot).ready(),"unreadable_output_ancestry_not_ready");
    snapshot=ready_snapshot();snapshot.endpoints[0].ancestry.usbip_port=-1;check(!discover_route(snapshot).ready(),"missing_virtual_port_not_ready");
    snapshot=ready_snapshot();snapshot.endpoints[0].name=L"QCY headset";snapshot.endpoints[0].description=L"QCY headset";check(!discover_route(snapshot).ready(),"headset_never_selected_as_fallback");
    snapshot=ready_snapshot();snapshot.endpoints[0].active=false;check(!discover_route(snapshot).ready(),"inactive_output_not_ready");
    snapshot=ready_snapshot();auto duplicate=snapshot.endpoints[0];duplicate.id=L"second-output";snapshot.endpoints.push_back(duplicate);
    check(discover_route(snapshot).state==Decision::Ambiguous,"two_matching_outputs_require_selection");
    snapshot=ready_snapshot();auto second=snapshot.controllers[0];second.slot=2;second.device_path=L"fixture-input-2";snapshot.controllers.push_back(second);
    check(discover_route(snapshot).state==Decision::Ambiguous,"two_physical_ds4_inputs_are_ambiguous");
    check(discover_route(snapshot,1).ready(),"explicit_input_slot_resolves_controller_ambiguity");
    snapshot=ready_snapshot();second.ancestry.complete=false;snapshot.controllers.push_back(second);
    check(discover_route(snapshot).state==Decision::Ambiguous,"unknown_second_ds4_does_not_silently_choose_first");
    snapshot=ready_snapshot();snapshot.controllers[0].transport=Transport::Usb;check(discover_route(snapshot).state==Decision::UnsupportedTransport,"unvalidated_usb_audio_requires_manual_mode");
    snapshot=ready_snapshot();snapshot.controllers[0].profile_name="Default";check(!discover_route(snapshot).ready(),"uncalibrated_profile_not_auto_routed");
    snapshot=ready_snapshot();snapshot.endpoints[0].id=L"recreated-endpoint";
    check(discover_route(snapshot).endpoint_id==L"recreated-endpoint","recreated_id_selected_only_with_same_association_proofs");

    EndpointSnapshot usb_ep;
    usb_ep.id=L"usb-ds4-audio";usb_ep.name=L"Speakers (Wireless Controller)";
    usb_ep.description=L"Wireless Controller";usb_ep.active=true;
    usb_ep.ancestry.complete=true;usb_ep.ancestry.sony_ds4=true;
    usb_ep.ancestry.usbip=false;usb_ep.ancestry.bluetooth=false;usb_ep.ancestry.other_virtual=false;
    check(discover_physical_usb_route(std::vector<EndpointSnapshot>{usb_ep}).ready(),"physical_usb_ds4_audio_endpoint_ready");

    auto usbip_ep=usb_ep;usbip_ep.ancestry.usbip=true;
    check(!discover_physical_usb_route(std::vector<EndpointSnapshot>{usbip_ep}).ready(),"usbip_virtual_endpoint_rejected_by_physical_usb");

    auto bt_ep=usb_ep;bt_ep.ancestry.bluetooth=true;
    check(!discover_physical_usb_route(std::vector<EndpointSnapshot>{bt_ep}).ready(),"bluetooth_endpoint_rejected_by_physical_usb");

    auto headset_ep=usb_ep;headset_ep.ancestry.sony_ds4=false;
    check(!discover_physical_usb_route(std::vector<EndpointSnapshot>{headset_ep}).ready(),"non_ds4_endpoint_rejected_by_physical_usb");

    auto second_usb=usb_ep;second_usb.id=L"usb-ds4-audio-2";
    check(discover_physical_usb_route(std::vector<EndpointSnapshot>{usb_ep,second_usb}).state==Decision::Ambiguous,"multiple_usb_ds4_endpoints_are_ambiguous");
    return failed?1:0;
}
