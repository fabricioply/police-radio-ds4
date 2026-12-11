#include "radio/discovery_monitor.hpp"
#include "json.hpp"
#include <windows.h>
#include <iostream>
#include <string_view>
int main(int argc,char** argv) {
    try {
        const auto snapshot=ds4::discovery::collect_discovery_snapshot();
        const auto decision=ds4::discovery::discover_route(snapshot);
        nlohmann::json output{{"backendAvailable",snapshot.backend_available},
            {"decision",ds4::discovery::decision_name(decision.state)},
            {"reason",decision.reason},{"slot",decision.slot},
            {"transport",ds4::discovery::transport_name(decision.transport)}};
        // Do not print HID paths, Bluetooth addresses or container identifiers.
        output["candidateReady"]=decision.ready();
        if(argc==2&&std::string_view(argv[1])=="--details") {
            output["controllers"]=nlohmann::json::array();
            for(const auto& controller:snapshot.controllers)if(controller.vendor) {
                output["controllers"].push_back({{"slot",controller.slot},{"activeOutput",controller.active_output},
                    {"profile",controller.profile_name},{"queryComplete",controller.query_complete}});
            }
            output["endpoints"]=nlohmann::json::array();
            for(const auto& endpoint:snapshot.endpoints) {
                auto utf8=[](const std::wstring& text){
                    const int bytes=WideCharToMultiByte(CP_UTF8,0,text.data(),static_cast<int>(text.size()),nullptr,0,nullptr,nullptr);
                    std::string result(bytes,'\0');WideCharToMultiByte(CP_UTF8,0,text.data(),static_cast<int>(text.size()),result.data(),bytes,nullptr,nullptr);return result;
                };
                output["endpoints"].push_back({{"name",utf8(endpoint.name)},{"description",utf8(endpoint.description)},
                    {"active",endpoint.active},{"usbip",endpoint.ancestry.usbip},{"sonyDs4",endpoint.ancestry.sony_ds4},
                    {"port",endpoint.ancestry.usbip_port},{"complete",endpoint.ancestry.complete}});
            }
        }
        std::cout<<output.dump(2)<<'\n';return 0;
    } catch(const std::exception& error) {
        std::cerr<<"Discovery failed: "<<error.what()<<'\n';return 1;
    }
}
