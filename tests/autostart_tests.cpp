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
    return failures?1:0;
}
