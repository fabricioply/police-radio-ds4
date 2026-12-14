#pragma once
#include "radio/route_discovery.hpp"
#include <mutex>
#include <thread>
namespace ds4::discovery {
struct DiscoverySample {RouteDecision route;std::uint64_t tick=0;};
bool route_still_matches(const DiscoverySample& sample,const RouteDecision& target,std::uint64_t now);
DiscoverySnapshot collect_discovery_snapshot();
class DiscoveryMonitor {
public:
    explicit DiscoveryMonitor(std::optional<unsigned> preferred_slot, bool usb_direct = false);
    ~DiscoveryMonitor();
    DiscoverySample latest()const;
    bool matches_current(const RouteDecision& target)const;
    DiscoveryMonitor(const DiscoveryMonitor&)=delete;
    DiscoveryMonitor& operator=(const DiscoveryMonitor&)=delete;
private:
    mutable std::mutex lock_;
    DiscoverySample sample_;
    std::jthread worker_;
};
}
