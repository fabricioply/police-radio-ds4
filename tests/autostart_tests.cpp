#include "radio/autostart.hpp"
#include <fstream>
#include <iostream>
using namespace ds4::radio;
static BOOL CALLBACK visible_window(HWND window,LPARAM data) {
    auto* state=reinterpret_cast<DWORD*>(data);
    DWORD owner=0; GetWindowThreadProcessId(window,&owner);
    if(owner==state[0]&&IsWindowVisible(window)) state[1]=1;
    return TRUE;
}
int main() {
    int failures=0;
    auto check=[&](bool ok,const char* label){std::cout<<(ok?"PASS ":"FAIL ")<<label<<'\n';if(!ok)++failures;};
    wchar_t system[MAX_PATH]; GetSystemDirectoryW(system,MAX_PATH);
    const auto folder=std::filesystem::temp_directory_path()/(L"DS4 auto test "+std::to_wstring(GetCurrentProcessId()));
    const auto helper=folder/L"PoliceRadioDS4";
    std::filesystem::create_directories(helper);
    const auto plugin=folder/L"PoliceRadioDS4.asi";
    const auto script=helper/L"Start-Radio.ps1";
    const auto marker=helper/L"automatic.marker";
    // Real PowerShell fixture tests quoting, mode and hidden process creation.
    std::ofstream(script)<<"param([switch]$Automatic,[int]$GamePid)\nif (-not $Automatic -or $GamePid -le 0) { exit 9 }\nStart-Sleep -Milliseconds 500\nSet-Content -LiteralPath (Join-Path $PSScriptRoot 'automatic.marker') -Value 'started'\n";
    const auto command=make_receiver_command(plugin,system);
    check(command.application==(std::filesystem::path(system)/L"WindowsPowerShell/v1.0/powershell.exe").make_preferred().wstring(),"uses_explicit_system_powershell");
    check(command.script==script,"helper_resolved_relative_to_asi");
    const auto bound=make_receiver_command(plugin,system,42);
    check(bound.arguments.find(L"-GamePid "+std::to_wstring(GetCurrentProcessId()))!=std::wstring::npos,"autostart_binds_actual_host_pid_not_launcher_name");
    check(command.arguments.find(L"-ExecutionPolicy RemoteSigned")!=std::wstring::npos,"local_mod_script_policy_is_process_scoped");
    auto child=start_hidden_receiver(command);
    check(child.process!=nullptr,"starts_helper_in_path_with_spaces");
    if(child.process) {
        DWORD window_state[2]={child.pid,0}; EnumWindows(visible_window,reinterpret_cast<LPARAM>(window_state));
        check(window_state[1]==0,"automatic_helper_has_no_visible_window");
        check(WaitForSingleObject(child.process,15000)==WAIT_OBJECT_0,"helper_finishes");
        DWORD code=1; GetExitCodeProcess(child.process,&code);
        check(code==0&&std::filesystem::exists(marker),"automatic_switch_reaches_actual_script");
        CloseHandle(child.process);
    }
    const auto missing=make_receiver_command(folder/L"absent/PoliceRadioDS4.asi",system);
    child=start_hidden_receiver(missing);
    check(!child.process&&child.error==ERROR_FILE_NOT_FOUND,"missing_helper_not_started");

    DirectLaunchConfig auto_cfg;
    auto_cfg.audio_backend="auto";auto_cfg.volume_percent=65;auto_cfg.controller_slot=2;
    const auto direct_auto=make_direct_receiver_command(plugin,auto_cfg,77);
    check(direct_auto.application==(helper/L"ds4-native-audio.exe").make_preferred().wstring()&&
          direct_auto.arguments.find(L"powershell")==std::wstring::npos&&
          direct_auto.arguments.find(L"--auto-backend")!=std::wstring::npos&&
          direct_auto.arguments.find(L"--gain 0.65")!=std::wstring::npos&&
          direct_auto.arguments.find(L"--controller-slot 2")!=std::wstring::npos&&
          direct_auto.arguments.find(L"--expected-generation 77")!=std::wstring::npos,
          "direct_auto_launches_native_binary_without_powershell");

    DirectLaunchConfig usb_cfg;
    usb_cfg.audio_backend="usb";usb_cfg.volume_percent=50;
    const auto direct_usb=make_direct_receiver_command(plugin,usb_cfg,88);
    check(direct_usb.application==(helper/L"ds4-radio.exe").make_preferred().wstring()&&
          direct_usb.arguments.find(L"--auto-usb")!=std::wstring::npos,
          "direct_usb_launches_ds4_radio_with_auto_usb");

    DirectLaunchConfig ds4w_cfg;
    ds4w_cfg.audio_backend="ds4windows";ds4w_cfg.detection_mode="manual";ds4w_cfg.endpoint_id="{0.0.0.00000000}.{11111111-1111-1111-1111-111111111111}";
    const auto direct_ds4w=make_direct_receiver_command(plugin,ds4w_cfg,99);
    check(direct_ds4w.application==(helper/L"ds4-radio.exe").make_preferred().wstring()&&
          direct_ds4w.arguments.find(L"--endpoint-id")!=std::wstring::npos,
          "direct_ds4windows_manual_passes_endpoint_id");

    // Real hidden direct execution test using cmd.exe renamed/copied as ds4-native-audio.exe fixture.
    const auto direct_folder=std::filesystem::temp_directory_path()/(L"DS4 direct test "+std::to_wstring(GetCurrentProcessId()));
    const auto direct_helper=direct_folder/L"PoliceRadioDS4";
    std::filesystem::create_directories(direct_helper);
    const auto direct_plugin=direct_folder/L"PoliceRadioDS4.asi";
    const auto whoami_exe=std::filesystem::path(system)/L"whoami.exe";
    const auto fake_native=direct_helper/L"ds4-native-audio.exe";
    std::filesystem::copy_file(whoami_exe,fake_native,std::filesystem::copy_options::overwrite_existing);
    ReceiverCommand direct_run;
    direct_run.application=fake_native.wstring();
    direct_run.arguments=L"\""+fake_native.wstring()+L"\"";
    direct_run.directory=direct_helper.wstring();
    direct_run.log_file=direct_helper/L"receiver.log";
    auto direct_child=start_hidden_receiver(direct_run);
    check(direct_child.process!=nullptr,"direct_hidden_receiver_starts_without_script");
    if(direct_child.process) {
        check(WaitForSingleObject(direct_child.process,10000)==WAIT_OBJECT_0,"direct_hidden_receiver_exits");
        CloseHandle(direct_child.process);
        std::ifstream log_in(direct_run.log_file);
        std::string logged; std::getline(log_in,logged);
        check(!logged.empty(),"direct_hidden_receiver_redirects_output_to_receiver_log");
    }
    std::error_code cleanup_err;
    std::filesystem::remove_all(direct_folder,cleanup_err);
    return failures?1:0;
}
