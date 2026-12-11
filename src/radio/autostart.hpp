#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
#include <cstdint>
namespace ds4::radio {
struct ReceiverCommand {
    std::wstring application;
    std::wstring arguments;
    std::wstring directory;
    std::filesystem::path script;
};
struct LaunchResult { HANDLE process; DWORD pid; DWORD error; };
ReceiverCommand make_receiver_command(const std::filesystem::path& plugin, const std::filesystem::path& system,std::uint64_t generation=0);
LaunchResult start_hidden_receiver(const ReceiverCommand& command);
}
