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
    std::filesystem::path log_file;
};
struct DirectLaunchConfig {
    std::string audio_backend = "auto";
    std::string detection_mode = "auto";
    std::string endpoint_id;
    int volume_percent = 50;
    int controller_slot = 0;
};
struct LaunchResult { HANDLE process; DWORD pid; DWORD error; };
ReceiverCommand make_receiver_command(const std::filesystem::path& plugin, const std::filesystem::path& system, std::uint64_t generation = 0);
ReceiverCommand make_direct_receiver_command(const std::filesystem::path& plugin, const DirectLaunchConfig& config, std::uint64_t generation = 0);
LaunchResult start_hidden_receiver(const ReceiverCommand& command);
}
