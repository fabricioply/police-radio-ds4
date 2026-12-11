#include "radio/autostart.hpp"
namespace ds4::radio {
ReceiverCommand make_receiver_command(const std::filesystem::path& plugin, const std::filesystem::path& system,std::uint64_t generation) {
    ReceiverCommand result;
    result.script=plugin.parent_path()/L"PoliceRadioDS4"/L"Start-Radio.ps1";
    result.directory=result.script.parent_path().wstring();
    result.application=(system/L"WindowsPowerShell"/L"v1.0"/L"powershell.exe").wstring();
    result.arguments=L"\""+result.application+L"\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy RemoteSigned -WindowStyle Hidden -File \""+result.script.wstring()+L"\" -Automatic";
    result.arguments+=L" -GamePid "+std::to_wstring(GetCurrentProcessId());
    if(generation)result.arguments+=L" -ExpectedGeneration "+std::to_wstring(generation);
    return result;
}
LaunchResult start_hidden_receiver(const ReceiverCommand& command) {
    const auto attributes=GetFileAttributesW(command.script.c_str());
    if(attributes==INVALID_FILE_ATTRIBUTES||(attributes&FILE_ATTRIBUTE_DIRECTORY)) return {nullptr,0,ERROR_FILE_NOT_FOUND};
    STARTUPINFOW startup{};
    startup.cb=sizeof(startup);
    startup.dwFlags=STARTF_USESHOWWINDOW;
    startup.wShowWindow=SW_HIDE;
    PROCESS_INFORMATION process{};
    auto arguments=command.arguments;
    if(!CreateProcessW(command.application.c_str(),arguments.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                       nullptr,command.directory.c_str(),&startup,&process)) return {nullptr,0,GetLastError()};
    CloseHandle(process.hThread);
    return {process.hProcess,process.dwProcessId,ERROR_SUCCESS};
}
}
