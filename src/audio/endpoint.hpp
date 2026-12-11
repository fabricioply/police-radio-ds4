#pragma once
#include <windows.h>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "radio/route_discovery.hpp"

namespace ds4 {
struct EndpointInfo { std::wstring id; std::wstring name; };
struct AudioResult {
    bool ok;
    HRESULT code;
    std::wstring message;
};
std::vector<EndpointInfo> enumerate_render_endpoints();
std::vector<discovery::EndpointSnapshot> enumerate_discovery_endpoints();
std::optional<EndpointInfo> select_endpoint(std::span<const EndpointInfo> endpoints, std::wstring_view id);
AudioResult play_test_tone(std::wstring_view endpoint_id, float amplitude = 0.03f);
AudioResult get_endpoint_volume(std::wstring_view endpoint_id, float& volume, bool& muted);
AudioResult set_endpoint_volume(std::wstring_view endpoint_id, float volume);
}
