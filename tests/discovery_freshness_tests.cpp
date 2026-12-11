#include "radio/discovery_monitor.hpp"
#include <iostream>
using namespace ds4::discovery;
int main() {
    int failed=0;auto check=[&](bool good,const char* name){std::cout<<(good?"PASS ":"FAIL ")<<name<<'\n';if(!good)++failed;};
    RouteDecision target;target.state=Decision::Ready;target.slot=1;target.usbip_port=7;
    target.endpoint_id=L"fixture-output";target.input_identity=L"fixture-input";
    DiscoverySample sample{target,100};
    check(route_still_matches(sample,target,200),"fresh_matching_target_authorized");
    check(!route_still_matches(sample,target,3000),"stale_target_not_authorized");
    check(!route_still_matches(sample,target,50),"clock_rollback_not_authorized");
    sample.route.endpoint_id=L"recreated-output";check(!route_still_matches(sample,target,200),"endpoint_replacement_retires_previous_route");
    sample={target,100};sample.route.input_identity=L"replacement-input";
    check(!route_still_matches(sample,target,200),"slot_reuse_cannot_keep_previous_physical_route");
    sample={target,100};sample.route.state=Decision::NoController;
    check(!route_still_matches(sample,target,200),"disconnected_input_invalidates_route");
    return failed?1:0;
}
