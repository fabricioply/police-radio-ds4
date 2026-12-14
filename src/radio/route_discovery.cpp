#include "radio/route_discovery.hpp"
#include <algorithm>
#include <cwctype>
namespace ds4::discovery {
namespace {
std::wstring folded(std::wstring value) {
    std::transform(value.begin(),value.end(),value.begin(),[](wchar_t ch){return static_cast<wchar_t>(std::towlower(ch));});return value;
}
bool exact_slot_label(const EndpointSnapshot& endpoint,unsigned slot) {
    const auto label=folded(L"DS4Windows Controller "+std::to_wstring(slot)+L" Audio");
    // DeviceDesc is the exact label assigned by this fork; FriendlyName adds
    // the adapter suffix. Neither is sufficient without verified USB/IP ancestry.
    if(folded(endpoint.description)==label)return true;
    const auto name=folded(endpoint.name);
    return name==label||(name.starts_with(label+L" (")&&name.ends_with(L")"));
}
}
RouteDecision discover_route(const DiscoverySnapshot& snapshot,std::optional<unsigned> preferred_slot) {
    if(snapshot.observation_started&&
       (snapshot.observation_completed<snapshot.observation_started||snapshot.observation_completed-snapshot.observation_started>kMaxSnapshotAgeMs))
        return {Decision::BackendUnavailable,0,Transport::Unknown,-1,{},"Controller evidence expired while collecting the snapshot"};
    if(!snapshot.backend_available)return {Decision::BackendUnavailable,0,Transport::Unknown,-1,{},snapshot.diagnostic.empty()?"DS4Windows query interface unavailable":snapshot.diagnostic};
    std::vector<ControllerIdentity> candidates;
    bool unknown=false,uncertain_ds4=false;
    for(const auto& entry:snapshot.controllers) {
        if(preferred_slot&&entry.slot!=*preferred_slot)continue;
        auto identity=classify_controller(entry);
        unknown=unknown||identity.presence==Presence::Unknown;
        uncertain_ds4=uncertain_ds4||(identity.presence==Presence::Unknown&&
            ((entry.vendor==0x054c&&entry.product==0x09cc)||!entry.query_complete));
        if(identity.presence==Presence::VerifiedDs4)candidates.push_back(std::move(identity));
    }
    if(candidates.empty())return {unknown?Decision::IdentityUnknown:Decision::NoController,0,Transport::Unknown,-1,{},unknown?"Input identity incomplete; original radio retained":"No verified DS4 present"};
    if(candidates.size()!=1)return {Decision::Ambiguous,0,Transport::Unknown,-1,{},"More than one DS4; select controllerSlot explicitly"};
    if(uncertain_ds4&&!preferred_slot)return {Decision::Ambiguous,0,Transport::Unknown,-1,{},"Another slot may contain a DS4; identity must be resolved or controllerSlot selected"};
    const auto& controller=candidates.front().snapshot;
    RouteDecision result{Decision::EndpointUnavailable,controller.slot,controller.transport,-1,{},"No unique verified DS4Windows audio output for this input slot"};
    if(controller.transport!=Transport::Bluetooth) {result.state=Decision::UnsupportedTransport;result.reason="USB audio has not been validated for this mod; use explicit manual routing";return result;}
    if(controller.active_output!="ViiperDS4") {result.reason="DS4Windows slot is not using the supported ViiperDS4 output";return result;}
    if(controller.profile_name!="LARP-DS4-NativeTouch") {result.reason="Automatic mode currently requires the calibrated LARP-DS4-NativeTouch profile";return result;}
    std::vector<const EndpointSnapshot*> outputs;
    for(const auto& endpoint:snapshot.endpoints) {
        if(endpoint.id.empty()||!endpoint.active||!endpoint.ancestry.complete||!endpoint.ancestry.usbip||
           !endpoint.ancestry.sony_ds4||endpoint.ancestry.usbip_port<=0||!exact_slot_label(endpoint,controller.slot))continue;
        if(std::none_of(outputs.begin(),outputs.end(),[&](const auto* item){return item->id==endpoint.id;}))outputs.push_back(&endpoint);
    }
    if(outputs.size()>1) {result.state=Decision::Ambiguous;result.reason="Multiple matching virtual audio outputs; manual selection required";return result;}
    if(outputs.empty())return result;
    result.state=Decision::Ready;result.endpoint_id=outputs.front()->id;result.usbip_port=outputs.front()->ancestry.usbip_port;
    result.reason="Managed DS4 input + verified USB/IP DS4 output + exact per-input slot label";
    result.input_identity=controller.device_path;
    return result;
}
RouteDecision discover_physical_usb_route(std::span<const EndpointSnapshot> endpoints) {
    std::vector<const EndpointSnapshot*> matches;
    for(const auto& endpoint:endpoints) {
        if(endpoint.id.empty()||!endpoint.active||!endpoint.ancestry.complete||!endpoint.ancestry.sony_ds4||
           endpoint.ancestry.usbip||endpoint.ancestry.bluetooth||endpoint.ancestry.other_virtual)continue;
        if(std::none_of(matches.begin(),matches.end(),[&](const auto* item){return item->id==endpoint.id;}))
            matches.push_back(&endpoint);
    }
    if(matches.empty()) {
        return {Decision::NoController,0,Transport::Usb,-1,{},"No physical USB DS4 audio endpoint found"};
    }
    if(matches.size()>1) {
        return {Decision::Ambiguous,0,Transport::Usb,-1,{},"Multiple USB DS4 audio endpoints; manual selection required"};
    }
    RouteDecision result{Decision::Ready,1,Transport::Usb,0,matches.front()->id,
        "Direct physical USB DS4 audio endpoint (WASAPI)",matches.front()->id};
    return result;
}
const char* decision_name(Decision value) {
    switch(value) {case Decision::Ready:return "ready";case Decision::NoController:return "no-controller";
        case Decision::IdentityUnknown:return "identity-unknown";case Decision::UnsupportedTransport:return "unsupported-transport";
        case Decision::EndpointUnavailable:return "endpoint-unavailable";case Decision::Ambiguous:return "ambiguous";
        default:return "backend-unavailable";}
}
}
