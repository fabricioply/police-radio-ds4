#include "radio/menu.hpp"
#include "json.hpp"
#include <windows.h>
#include <fstream>
#include <iostream>
using namespace ds4::radio;
int main() {
    int failed=0;
    auto check=[&](bool good,const char* name){std::cout<<(good?"PASS ":"FAIL ")<<name<<'\n';if(!good)++failed;};
    MenuState menu;
    menu_input(menu,MenuAction::Increase);
    check(menu.preferences.volume==50&&!menu.dirty,"closed_menu_does_not_change_volume");
    menu_input(menu,MenuAction::Toggle);
    check(menu.open,"menu_opens");
    menu.preferences.volume=98;
    check(menu_input(menu,MenuAction::Increase)&&menu.preferences.volume==100,"volume_limited_at_100");
    for(int n=0;n<30;++n) menu_input(menu,MenuAction::Decrease);
    check(menu.preferences.volume==0,"volume_limited_at_zero");
    menu_input(menu,MenuAction::Next);menu_input(menu,MenuAction::Activate);
    check(!menu.preferences.controller_speaker&&menu.preferences.autostart&&menu.debug,
          "speaker_toggle_changes_route_without_disabling_autostart_or_debug");
    menu_input(menu,MenuAction::Next);menu_input(menu,MenuAction::Activate);
    check(!menu.preferences.autostart&&menu.dirty,"autostart_toggle_marks_preferences_dirty");
    menu_input(menu,MenuAction::Next);menu_input(menu,MenuAction::Activate);
    check(!menu.debug,"debug_panel_can_collapse");
    menu_input(menu,MenuAction::Close);check(!menu.open,"menu_can_close");
    InputReleaseGate gate{3};
    unsigned mask=0;for(int i=0;i<200;++i)mask=menu_input_mask(gate,false,false,true);
    check(mask==2,"held_circle_remains_blocked_after_closing_menu");
    check(menu_input_mask(gate,false,false,false)==0,"gamepad_unblocked_only_after_release");
    gate.pending=3;
    check(menu_input_mask(gate,false,true,false)==1,"closing_keyboard_hold_does_not_block_released_pad");
    MenuDebug status;status.installed=status.ready=true;status.heartbeat_age=999;
    check(route_status(status).find("stale")!=std::string::npos,"stale_heartbeat_never_shows_healthy_route");
    status.stopped=true;
    check(route_status(status).find("Paused")!=std::string::npos,"stop_has_priority_over_stale_ready_flag");
    status.controller_speaker=false;
    check(route_status(status).find("Disabled")!=std::string::npos,"speaker_off_status_has_priority_over_receiver_state");
    const auto file=std::filesystem::temp_directory_path()/(L"DS4 preferences "+std::to_wstring(GetCurrentProcessId())+L".json");
    {std::ofstream out(file);out<<R"({"endpointId":"keep-output","gain":0.35,"custom":{"keep":true}})";}
    auto preferences=load_preferences(file);
    check(preferences.volume==35&&preferences.autostart&&preferences.controller_speaker&&preferences.endpoint=="keep-output","loads_existing_volume_and_default_autostart");
    preferences.volume=75;preferences.autostart=false;preferences.controller_speaker=false;save_preferences(file,preferences);
    nlohmann::json data;{std::ifstream in(file);in>>data;}
    check(data["gain"]==0.75&&data["autostart"]==false&&data["endpointId"]=="keep-output"&&data["custom"]["keep"]==true,"saving_ui_preferences_preserves_endpoint_and_unknown_keys");
    check(data.value("controllerSpeaker",true)==false&&!load_preferences(file).controller_speaker,
          "speaker_off_preference_survives_reload");
    {std::ofstream out(file);out<<R"({"gain":0.5,"audioBackend":"auto"})";}
    bool portable=false;try{const auto defaults=load_preferences(file);portable=defaults.endpoint.empty()&&defaults.controller_speaker&&defaults.autostart;}catch(...){}
    check(portable,"portable_auto_settings_do_not_require_a_personal_endpoint_id");
    {std::ofstream out(file);out<<"broken json";}
    bool refused=false;try{save_preferences(file,preferences);}catch(...){refused=true;}
    std::string original;{std::ifstream in(file);std::getline(in,original);}
    check(refused&&original=="broken json","invalid_configuration_is_not_overwritten");
    return failed?1:0;
}
