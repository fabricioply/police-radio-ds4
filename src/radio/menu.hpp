#pragma once
#include <filesystem>
#include <string>
#include <cstdint>
namespace ds4::radio {
struct Preferences {
    int volume=50;
    bool autostart=true;
    std::string endpoint;
    bool controller_speaker=true;
    std::string audio_backend="auto";
    std::string detection_mode="auto";
    int controller_slot=0;
};
Preferences load_preferences(const std::filesystem::path& file);
void save_preferences(const std::filesystem::path& file,const Preferences& preferences);
enum class MenuAction { Toggle, Close, Next, Previous, Increase, Decrease, Activate };
struct MenuState {
    bool open=false, debug=true, dirty=false;
    int selected=0;
    Preferences preferences;
};
bool menu_input(MenuState& menu,MenuAction action);
struct InputReleaseGate { unsigned pending=0; };
unsigned menu_input_mask(InputReleaseGate& gate,bool open,bool keyboard_held,bool pad_held);
struct MenuDebug {
    bool installed=false,ready=false,stopped=false,exclusive=true;
    uint64_t heartbeat_age=0,captured=0,played=0,dropped=0,waits=0;
    long worker_pid=0,peak=0,padding=0,queued=0,state=0,error_code=0;
    std::string endpoint,error,persistence;
    std::string detection;
    long detection_slot=0,detection_transport=0;
    bool native_audio=false;
    bool controller_speaker=true;
    long backend_mode=0;
};
std::string route_status(const MenuDebug& debug);
struct DrawApi {
    void (*rect)(float,float,float,float,uint32_t)=nullptr;
    void (*text)(const char*,float,float,float,uint32_t,int)=nullptr;
};
void draw_menu(const MenuState& menu,const MenuDebug& debug,const DrawApi& draw);
}
