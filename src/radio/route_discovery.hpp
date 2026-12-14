#pragma once
#include "radio/controller_detection.hpp"
#include <optional>
#include <span>
namespace ds4::discovery {
inline constexpr std::uint64_t kMaxSnapshotAgeMs=2500;
enum class Decision { Ready, BackendUnavailable, NoController, IdentityUnknown, UnsupportedTransport, EndpointUnavailable, Ambiguous };
struct EndpointSnapshot {
    std::wstring id,name,description;
    bool active=false;
    PnpIdentity ancestry;
};
struct DiscoverySnapshot {
    bool backend_available=false;
    std::vector<ControllerSnapshot> controllers;
    std::vector<EndpointSnapshot> endpoints;
    std::string diagnostic;
    std::uint64_t observation_started=0,observation_completed=0;
};
struct RouteDecision {
    Decision state=Decision::BackendUnavailable;
    unsigned slot=0;
    Transport transport=Transport::Unknown;
    int usbip_port=-1;
    std::wstring endpoint_id;
    std::string reason;
    std::wstring input_identity; // internal comparison only; never written to logs
    bool ready()const{return state==Decision::Ready;}
};
RouteDecision discover_route(const DiscoverySnapshot& snapshot,std::optional<unsigned> preferred_slot=std::nullopt);
RouteDecision discover_physical_usb_route(std::span<const EndpointSnapshot> endpoints);
const char* decision_name(Decision state);
}
