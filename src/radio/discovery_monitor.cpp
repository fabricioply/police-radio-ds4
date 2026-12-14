#include "radio/discovery_monitor.hpp"
#include "radio/ds4windows_query.hpp"
#include "audio/endpoint.hpp"
#include <windows.h>
namespace ds4::discovery {
DiscoverySnapshot collect_discovery_snapshot() {
    const auto started=GetTickCount64();
    auto backend=query_ds4windows();
    DiscoverySnapshot result{backend.available,std::move(backend.controllers),{},std::move(backend.diagnostic)};
    result.observation_started=started;
    if(result.backend_available) {
        bool verified=false;
        for(const auto& input:result.controllers)if(classify_controller(input).presence==Presence::VerifiedDs4)verified=true;
        if(verified)result.endpoints=enumerate_discovery_endpoints();
    }
    result.observation_completed=GetTickCount64();return result;
}
DiscoveryMonitor::DiscoveryMonitor(std::optional<unsigned> slot, bool usb_direct):worker_([this,slot,usb_direct](std::stop_token token){
    while(!token.stop_requested()) {
        DiscoverySample next;
        next.tick=GetTickCount64();
        try {
            if(usb_direct) {
                const auto started=GetTickCount64();
                const auto endpoints=enumerate_discovery_endpoints();
                next.tick=started;
                next.route=discover_physical_usb_route(endpoints);
            } else {
                const auto snapshot=collect_discovery_snapshot();
                next.tick=snapshot.observation_started;
                next.route=discover_route(snapshot,slot);
            }
        }
        catch(const std::exception& error) {next.route.state=Decision::BackendUnavailable;next.route.reason=error.what();}
        {std::lock_guard guard(lock_);sample_=std::move(next);}
        for(unsigned count=0;count<10&&!token.stop_requested();++count)std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}) {}
DiscoveryMonitor::~DiscoveryMonitor() {worker_.request_stop();if(worker_.joinable())worker_.join();}
DiscoverySample DiscoveryMonitor::latest()const {std::lock_guard guard(lock_);return sample_;}
bool route_still_matches(const DiscoverySample& sample,const RouteDecision& target,std::uint64_t now) {
    if(!target.ready()||target.endpoint_id.empty()||target.input_identity.empty()||
       !sample.tick||now<sample.tick||now-sample.tick>kMaxSnapshotAgeMs||!sample.route.ready()) return false;
    if(target.transport==Transport::Usb&&target.usbip_port==0) {
        return sample.route.transport==Transport::Usb&&sample.route.endpoint_id==target.endpoint_id&&
               sample.route.input_identity==target.input_identity;
    }
    return target.usbip_port>0&&
        sample.route.slot==target.slot&&sample.route.endpoint_id==target.endpoint_id&&
        sample.route.usbip_port==target.usbip_port&&sample.route.input_identity==target.input_identity;
}
bool DiscoveryMonitor::matches_current(const RouteDecision& target)const {return route_still_matches(latest(),target,GetTickCount64());}
}
