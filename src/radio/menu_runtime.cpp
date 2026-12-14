#include "radio/menu_runtime.hpp"
#include "radio/menu.hpp"
#include <algorithm>
#include <cstring>
#include <array>
namespace ds4::radio {
namespace {
using Keyboard=void(*)(DWORD,WORD,BYTE,BOOL,BOOL,BOOL,BOOL);
using KeyboardRegistration=void(*)(Keyboard);
struct Pad { WORD buttons; BYTE left,right; SHORT lx,ly,rx,ry; };
using ReadPad=BOOL(*)(Pad*);
MenuState menu;
SharedRing* control=nullptr;
DrawApi draw;
KeyboardRegistration unregister_keyboard=nullptr;
void(*block_input)(uint32_t)=nullptr;
ReadPad read_pad=nullptr;
void(*write_log)(const char*)=nullptr;
std::filesystem::path settings;
std::string persistence;
uint64_t last_change=0,next_repeat=0;
WORD previous_buttons=0;
bool pad_initialized=false,registered=false;
InputReleaseGate release_gate;
std::array<bool,256> keyboard_down{};
void action(MenuAction input) {
    const bool was_open=menu.open;
    if(menu_input(menu,input)) {
        if(control) {
            InterlockedExchange(&control->telemetry.volume_percent,menu.preferences.volume);
            InterlockedExchange(&control->telemetry.controller_speaker,menu.preferences.controller_speaker?1:0);
        }
        last_change=GetTickCount64();persistence.clear();
    }
    if(was_open&&!menu.open)release_gate.pending=3;
    if(!was_open&&menu.open) {pad_initialized=false;release_gate.pending=0;}
}
void keyboard(DWORD key,WORD,BYTE,BOOL,BOOL,BOOL was_down,BOOL is_up) {
    if(key<keyboard_down.size())keyboard_down[key]=!is_up;
    if(is_up)return;
    if(key==VK_HOME) {if(!was_down)action(MenuAction::Toggle);return;}
    if(!menu.open)return;
    switch(key) {
        case VK_ESCAPE:action(MenuAction::Close);break;
        case VK_DOWN:action(MenuAction::Next);break;
        case VK_UP:action(MenuAction::Previous);break;
        case VK_LEFT:action(MenuAction::Decrease);break;
        case VK_RIGHT:action(MenuAction::Increase);break;
        case VK_RETURN:if(!was_down)action(MenuAction::Activate);break;
    }
}
void poll_pad() {
    if(!read_pad)return;
    Pad pad{};
    if(!read_pad(&pad)) {pad_initialized=false;return;}
    const auto now=GetTickCount64();
    if(!pad_initialized) {previous_buttons=pad.buttons;pad_initialized=true;next_repeat=now+350;return;}
    const WORD pressed=pad.buttons&~previous_buttons;
    WORD navigation=pressed&0xf;
    if(navigation)next_repeat=now+350;
    else if((pad.buttons&0xf)&&now>=next_repeat) {navigation=pad.buttons&0xf;next_repeat=now+110;}
    if(pressed&0x2000)action(MenuAction::Close);
    else if(pressed&0x1000)action(MenuAction::Activate);
    else if(navigation&1)action(MenuAction::Previous);
    else if(navigation&2)action(MenuAction::Next);
    else if(navigation&4)action(MenuAction::Decrease);
    else if(navigation&8)action(MenuAction::Increase);
    previous_buttons=pad.buttons;
}
MenuDebug snapshot() {
    MenuDebug result;result.persistence=persistence;
    if(!control)return result;
    auto& telemetry=control->telemetry;
    result.installed=InterlockedCompareExchange(&control->installed,0,0)==1;
    result.ready=InterlockedCompareExchange(&control->ready,0,0)==1;
    result.stopped=InterlockedCompareExchange64(&control->stop_requested,0,0)!=0;
    result.exclusive=InterlockedCompareExchange(&control->exclusive,0,0)==1;
    result.controller_speaker=InterlockedCompareExchange(&telemetry.controller_speaker,0,0)==1;
    const auto beat=InterlockedCompareExchange64(&control->heartbeat,0,0);
    result.heartbeat_age=beat?GetTickCount64()-static_cast<uint64_t>(beat):0;
    result.captured=InterlockedCompareExchange64(&control->captured,0,0);
    result.played=InterlockedCompareExchange64(&telemetry.played,0,0);
    result.dropped=InterlockedCompareExchange64(&telemetry.dropped,0,0);
    result.waits=InterlockedCompareExchange64(&telemetry.waits,0,0);
    result.worker_pid=InterlockedCompareExchange(&telemetry.worker_pid,0,0);
    result.peak=InterlockedCompareExchange(&telemetry.peak_permille,0,0);
    result.padding=InterlockedCompareExchange(&telemetry.padding_frames,0,0);
    const auto written=InterlockedCompareExchange64(&control->written,0,0);
    const auto consumed=InterlockedCompareExchange64(&telemetry.consumed,0,0);
    result.queued=static_cast<long>(std::clamp(written-consumed,0LL,static_cast<LONG64>(kSlots)));
    result.state=InterlockedCompareExchange(&telemetry.state,0,0);
    result.error_code=InterlockedCompareExchange(&telemetry.last_hresult,0,0);
    result.backend_mode=InterlockedCompareExchange(&telemetry.backend_mode,0,0);
    result.endpoint.assign(telemetry.endpoint_name,strnlen_s(telemetry.endpoint_name,sizeof(telemetry.endpoint_name)));
    if(result.state==3)result.error.assign(telemetry.error_text,strnlen_s(telemetry.error_text,sizeof(telemetry.error_text)));
    if(InterlockedCompareExchange(&telemetry.detection_code,0,0)!=0) {
        result.native_audio=InterlockedCompareExchange(&telemetry.detection_code,0,0)==100;
        result.detection.assign(telemetry.detection_reason,strnlen_s(telemetry.detection_reason,sizeof(telemetry.detection_reason)));
        result.detection_slot=InterlockedCompareExchange(&telemetry.controller_slot,0,0);
        result.detection_transport=InterlockedCompareExchange(&telemetry.controller_transport,0,0);
    }
    return result;
}
}
void initialize_menu(HMODULE self,HMODULE hook,SharedRing* ring,void(*log)(const char*)) {
    control=ring;write_log=log;
    wchar_t path[32768]{};
    const auto size=GetModuleFileNameW(self,path,32768);
    if(!size||size>=32768) {if(log)log("[PoliceRadioDS4] Menu: cannot resolve settings location.");return;}
    auto data_dir=std::filesystem::path(path).parent_path()/L"PoliceRadioDS4";
    const auto self_attr=GetFileAttributesW(data_dir.c_str());
    if((self_attr==INVALID_FILE_ATTRIBUTES||!(self_attr&FILE_ATTRIBUTE_DIRECTORY))&&hook) {
        wchar_t hook_path[32768]{};
        const auto hook_size=GetModuleFileNameW(hook,hook_path,32768);
        if(hook_size&&hook_size<32768) {
            const auto hook_data=std::filesystem::path(hook_path).parent_path()/L"PoliceRadioDS4";
            const auto hook_attr=GetFileAttributesW(hook_data.c_str());
            if(hook_attr!=INVALID_FILE_ATTRIBUTES&&(hook_attr&FILE_ATTRIBUTE_DIRECTORY)) data_dir=hook_data;
        }
    }
    settings=data_dir/L"settings.json";
    try {menu.preferences=load_preferences(settings);}
    catch(const std::exception& error) {persistence="Invalid settings · check log";if(log)log(error.what());}
    if(control) {
        InterlockedExchange(&control->telemetry.volume_percent,menu.preferences.volume);
        InterlockedExchange(&control->telemetry.controller_speaker,menu.preferences.controller_speaker?1:0);
    }
    draw.rect=reinterpret_cast<decltype(draw.rect)>(GetProcAddress(hook,"drawRect"));
    draw.text=reinterpret_cast<decltype(draw.text)>(GetProcAddress(hook,"drawText"));
    block_input=reinterpret_cast<decltype(block_input)>(GetProcAddress(hook,"blockGameInput"));
    read_pad=reinterpret_cast<ReadPad>(GetProcAddress(hook,"getPadState"));
    const auto register_keyboard=reinterpret_cast<KeyboardRegistration>(GetProcAddress(hook,"keyboardHandlerRegister"));
    unregister_keyboard=reinterpret_cast<KeyboardRegistration>(GetProcAddress(hook,"keyboardHandlerUnregister"));
    if(draw.rect&&draw.text&&block_input&&register_keyboard&&unregister_keyboard) {
        register_keyboard(keyboard);registered=true;
        if(log)log("[PoliceRadioDS4] Settings menu ready: Home opens volume and live diagnostics.");
    } else if(log)log("[PoliceRadioDS4] Menu overlay API unavailable; audio remains independent.");
}
void update_menu() {
    if(!registered)return;
    DWORD foreground_pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&foreground_pid);
    const bool focused=foreground_pid==GetCurrentProcessId();
    if(!focused) {release_gate.pending=0;keyboard_down.fill(false);pad_initialized=false;}
    if(menu.open&&focused)poll_pad();
    bool keyboard_held=false,pad_held=false;
    if(release_gate.pending&1) {
        for(int key:{VK_HOME,VK_ESCAPE,VK_RETURN,VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN})
            keyboard_held=keyboard_held||keyboard_down[key];
    }
    if((release_gate.pending&2)&&read_pad) {Pad pad{};pad_held=read_pad(&pad)&&(pad.buttons&0x300f)!=0;}
    const auto blocked=menu_input_mask(release_gate,menu.open&&focused,keyboard_held,pad_held);
    if(blocked)block_input(blocked);
    if(menu.dirty&&(!menu.open||GetTickCount64()-last_change>=500)) {
        try {save_preferences(settings,menu.preferences);persistence.clear();if(write_log)write_log("[PoliceRadioDS4] Menu preferences saved.");}
        catch(const std::exception& error) {persistence="Not saved · check ViceHook.log";if(write_log)write_log(error.what());}
        menu.dirty=false;
    }
    if(menu.open&&focused)draw_menu(menu,snapshot(),draw);
}
void shutdown_menu() {
    if(registered&&unregister_keyboard)unregister_keyboard(keyboard);
    registered=false;control=nullptr;
}
}
