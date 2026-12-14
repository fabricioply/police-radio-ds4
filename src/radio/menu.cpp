#include "radio/menu.hpp"
#include "json.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <cstdio>
namespace ds4::radio {
unsigned menu_input_mask(InputReleaseGate& gate,bool open,bool keyboard_held,bool pad_held) {
    if(open)return 3;
    if(!keyboard_held)gate.pending&=~1U;
    if(!pad_held)gate.pending&=~2U;
    return gate.pending;
}
static nlohmann::json read_settings(const std::filesystem::path& file) {
    std::ifstream in(file);
    if(!in) throw std::runtime_error("Cannot read settings.json");
    auto data=nlohmann::json::parse(in);
    if(!data.is_object()) throw std::runtime_error("settings.json must contain an object");
    return data;
}
Preferences load_preferences(const std::filesystem::path& file) {
    auto data=read_settings(file);
    const double gain=data.at("gain").get<double>();
    if(!std::isfinite(gain)||gain<0||gain>1) throw std::runtime_error("Invalid radio gain");
    int slot=0;
    if(data.contains("controllerSlot")&&data["controllerSlot"].is_number_integer()) {
        const int parsed=data["controllerSlot"].get<int>();
        if(parsed>=1&&parsed<=8) slot=parsed;
    }
    return {static_cast<int>(std::lround(gain*100)),
            data.value("autostart",true),
            data.value("endpointId",std::string{}),
            data.value("controllerSpeaker",true),
            data.value("audioBackend",std::string{"auto"}),
            data.value("detectionMode",std::string{"auto"}),
            slot};
}
void save_preferences(const std::filesystem::path& file,const Preferences& preferences) {
    if(preferences.volume<0||preferences.volume>100) throw std::runtime_error("Invalid radio volume");
    auto data=read_settings(file);
    data["gain"]=preferences.volume/100.0;
    data["autostart"]=preferences.autostart;
    data["controllerSpeaker"]=preferences.controller_speaker;
    const auto temporary=std::filesystem::path(file.wstring()+L".tmp."+std::to_wstring(GetCurrentProcessId()));
    {
        std::ofstream out(temporary,std::ios::binary|std::ios::trunc);
        out<<data.dump(2,' ',true)<<'\n';out.close();
        if(!out) {std::error_code ignored;std::filesystem::remove(temporary,ignored);throw std::runtime_error("Cannot write preferences");}
    }
    if(!MoveFileExW(temporary.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        std::error_code ignored;std::filesystem::remove(temporary,ignored);
        throw std::runtime_error("Cannot replace settings.json; previous file preserved");
    }
}
bool menu_input(MenuState& menu,MenuAction action) {
    if(action==MenuAction::Toggle) {menu.open=!menu.open;return false;}
    if(action==MenuAction::Close) {menu.open=false;return false;}
    if(!menu.open) return false;
    if(action==MenuAction::Next) {menu.selected=(menu.selected+1)%4;return false;}
    if(action==MenuAction::Previous) {menu.selected=(menu.selected+3)%4;return false;}
    const auto previous=menu.preferences;
    if(menu.selected==0) {
        if(action==MenuAction::Increase) menu.preferences.volume=std::min(100,menu.preferences.volume+5);
        if(action==MenuAction::Decrease) menu.preferences.volume=std::max(0,menu.preferences.volume-5);
    } else {
        bool& value=menu.selected==1?menu.preferences.controller_speaker:menu.selected==2?menu.preferences.autostart:menu.debug;
        if(action==MenuAction::Increase) value=true;
        if(action==MenuAction::Decrease) value=false;
        if(action==MenuAction::Activate) value=!value;
    }
    const bool changed=previous.volume!=menu.preferences.volume||previous.autostart!=menu.preferences.autostart||previous.controller_speaker!=menu.preferences.controller_speaker;
    menu.dirty=menu.dirty||changed;
    return changed;
}
std::string route_status(const MenuDebug& state) {
    if(!state.installed) return "Capture unavailable · original audio";
    if(!state.controller_speaker) return "Disabled · radio on main output";
    if(state.stopped) return "Paused · radio on main output";
    if(state.state==3) return "Receiver failed · original audio";
    if(state.state==5) return "Waiting for DS4 · original audio";
    if(state.state==6) return "Selection required · original audio";
    if(state.ready&&state.heartbeat_age>250) return "Receiver stale · original audio";
    if(state.ready) return state.exclusive?"Active · radio on DS4":"Mirror · DS4 and main output";
    if(state.state==1) return "Starting receiver...";
    return "Receiver stopped · original audio";
}
void draw_menu(const MenuState& menu,const MenuDebug& state,const DrawApi& draw) {
    if(!menu.open||!draw.rect||!draw.text) return;
    constexpr uint32_t white=0xF1F5F9FF,muted=0xA7B5C8FF,cyan=0x38DBCDFF;
    constexpr float x=.64f,w=.34f;
    const float height=menu.debug?.89f:.55f;
    auto text=[&](const std::string& value,float px,float py,float size=.017f,uint32_t color=0xF1F5F9FF,int align=0){draw.text(value.c_str(),px,py,size,color,align);};
    auto row=[&](int index,float y,float h){draw.rect(x+.012f,y,w-.024f,h,menu.selected==index?0x203F50FF:0x182536FF);if(menu.selected==index)draw.rect(x+.012f,y,.003f,h,cyan);};
    draw.rect(x+.004f,.064f,w,height,0x050A12FF);
    draw.rect(x,.06f,w,height,0x101A29FF);draw.rect(x,.06f,w,.004f,cyan);
    text("POLICE RADIO",x+.02f,.082f,.026f);
    text("DS4  /  SETTINGS  /  v0.8.0-alpha.1",x+.02f,.115f,.013f,muted);
    const bool healthy=state.controller_speaker&&state.installed&&state.ready&&!state.stopped&&state.heartbeat_age<=250&&state.state!=3;
    draw.rect(x+.014f,.149f,w-.028f,.035f,healthy?0x17483FFF:0x473B25FF);
    text(route_status(state),x+.023f,.154f,.016f);
    row(0,.207f,.08f);text("Radio volume",x+.024f,.218f);
    text(std::to_string(menu.preferences.volume)+"%",x+w-.024f,.212f,.026f,cyan,2);
    draw.rect(x+.025f,.27f,w-.05f,.007f,0x36475AFF);
    if(menu.preferences.volume)draw.rect(x+.025f,.27f,(w-.05f)*menu.preferences.volume/100,.007f,cyan);
    row(1,.298f,.043f);text("Controller audio",x+.024f,.310f);
    text(menu.preferences.controller_speaker?"ON":"OFF",x+w-.024f,.312f,.014f,menu.preferences.controller_speaker?cyan:muted,2);
    row(2,.350f,.043f);text("Auto start",x+.024f,.362f);
    text(menu.preferences.autostart?"ON":"OFF",x+w-.024f,.364f,.014f,menu.preferences.autostart?cyan:muted,2);
    row(3,.402f,.043f);text("Debug information",x+.024f,.414f);
    text(menu.debug?"OPEN":"CLOSED",x+w-.024f,.416f,.014f,muted,2);
    text(state.persistence.empty()?(menu.dirty?"Saving settings...":"Settings saved automatically"):state.persistence,x+.021f,.460f,.013f,muted);
    if(menu.debug) {
        text("LIVE DIAGNOSTICS",x+.021f,.498f,.013f,cyan);
        text("Output peak",x+.021f,.529f,.015f,muted);
        text(std::to_string(state.peak/10.0).substr(0,4)+"%",x+w-.025f,.529f,.015f,white,2);
        draw.rect(x+.023f,.560f,w-.046f,.005f,0x36475AFF);
        if(state.peak>0)draw.rect(x+.023f,.560f,(w-.046f)*std::min(1000L,state.peak)/1000,.005f,cyan);
        auto line=[&](const std::string& name,const std::string& value,float y){text(name,x+.021f,y,.014f,muted);text(value,x+w-.025f,y,.014f,white,2);};
        line("Captured / consumed blocks",std::to_string(state.captured)+" / "+std::to_string(state.played),.580f);
        line("Queue / output buffer",std::to_string(state.queued)+" blocks / "+std::to_string(state.padding)+" frames",.608f);
        line("Drops / empty reads",std::to_string(state.dropped)+" / "+std::to_string(state.waits),.636f);
        line("Heartbeat / worker PID",state.worker_pid?std::to_string(state.heartbeat_age)+" ms / "+std::to_string(state.worker_pid):"—",.659f);
        text(state.endpoint.empty()?"Output: waiting for receiver":"Output: "+state.endpoint.substr(0,42),x+.021f,.699f,.013f,muted);
        text("ScannerFE · 48 kHz mono · build 1794606036",x+.021f,.729f,.013f,muted);
        char error[40];std::snprintf(error,sizeof(error),"Last HRESULT: 0x%08lX",state.error_code);
        text(error,x+.021f,.759f,.013f,state.error_code?0xFFB87AFF:muted);
        if(!state.error.empty())text(state.error.substr(0,48),x+.021f,.789f,.012f,0xFFB87AFF);
        if(!state.detection.empty()) {
            if(state.error.empty())text(state.detection.substr(0,55),x+.021f,.789f,.012f,muted);
            if(state.backend_mode==3) {
                text("Direct USB · WASAPI · physical DS4",x+.021f,.819f,.012f,muted);
            } else {
                const auto transport=state.detection_transport==1?"Bluetooth":state.detection_transport==2?"USB":"unknown";
                text((state.native_audio||state.backend_mode==1)?"Native HID · Bluetooth · no DS4Windows":"DS4Windows · slot "+std::to_string(state.detection_slot)+" · "+transport,x+.021f,.819f,.012f,muted);
            }
        }
    }
    const float footer=menu.debug?.863f:.524f;
    text("↑↓ select   ←→ adjust   Enter / Cross toggle",x+.021f,footer,.0125f,muted);
    text("Home close   /   Circle back",x+.021f,footer+.027f,.0125f,muted);
}
}
