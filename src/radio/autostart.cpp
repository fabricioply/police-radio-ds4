#include "radio/autostart.hpp"
#include <algorithm>
#include <cstdio>

namespace ds4::radio {
namespace {
std::wstring widen_utf8(const std::string& text) {
    if (text.empty()) return {};
    const int count = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (count <= 0) return {};
    std::wstring out(static_cast<size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), count);
    return out;
}

std::wstring format_gain(int volume_percent) {
    const double gain = std::clamp(volume_percent, 0, 100) / 100.0;
    wchar_t buf[32]{};
    std::swprintf(buf, 32, L"%.2f", gain);
    return buf;
}
} // namespace

ReceiverCommand make_receiver_command(const std::filesystem::path& plugin, const std::filesystem::path& system, std::uint64_t generation) {
    ReceiverCommand result;
    result.script = plugin.parent_path() / L"PoliceRadioDS4" / L"Start-Radio.ps1";
    result.directory = result.script.parent_path().wstring();
    result.application = (system / L"WindowsPowerShell" / L"v1.0" / L"powershell.exe").wstring();
    result.arguments = L"\"" + result.application + L"\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy RemoteSigned -WindowStyle Hidden -File \"" + result.script.wstring() + L"\" -Automatic";
    result.arguments += L" -GamePid " + std::to_wstring(GetCurrentProcessId());
    if (generation) result.arguments += L" -ExpectedGeneration " + std::to_wstring(generation);
    return result;
}

ReceiverCommand make_direct_receiver_command(const std::filesystem::path& plugin, const DirectLaunchConfig& config, std::uint64_t generation) {
    ReceiverCommand result;
    const auto data_dir = plugin.parent_path() / L"PoliceRadioDS4";
    result.directory = data_dir.wstring();
    result.log_file = data_dir / L"receiver.log";

    std::string backend = config.audio_backend;
    if (backend != "auto" && backend != "native" && backend != "usb" && backend != "ds4windows") {
        backend = "auto";
    }
    const bool use_legacy_binary = (backend == "ds4windows" || backend == "usb");
    const auto exe = data_dir / (use_legacy_binary ? L"ds4-radio.exe" : L"ds4-native-audio.exe");
    result.application = exe.wstring();

    std::wstring args = L"\"" + result.application + L"\" --pid " + std::to_wstring(GetCurrentProcessId()) +
                        L" --gain " + format_gain(config.volume_percent) + L" --automatic";
    if (generation != 0) {
        args += L" --expected-generation " + std::to_wstring(generation);
    }
    if (backend == "auto") {
        args += L" --auto-backend";
        if (config.controller_slot >= 1 && config.controller_slot <= 8) {
            args += L" --controller-slot " + std::to_wstring(config.controller_slot);
        }
    } else if (backend == "usb") {
        args += L" --auto-usb";
    } else if (backend == "ds4windows") {
        if (config.detection_mode == "manual" && !config.endpoint_id.empty()) {
            args += L" --endpoint-id \"" + widen_utf8(config.endpoint_id) + L"\"";
        } else {
            args += L" --auto-detect";
            if (config.controller_slot >= 1 && config.controller_slot <= 8) {
                args += L" --controller-slot " + std::to_wstring(config.controller_slot);
            }
        }
    }
    result.arguments = std::move(args);
    return result;
}

LaunchResult start_hidden_receiver(const ReceiverCommand& command) {
    if (!command.script.empty()) {
        const auto script_attr = GetFileAttributesW(command.script.c_str());
        if (script_attr == INVALID_FILE_ATTRIBUTES || (script_attr & FILE_ATTRIBUTE_DIRECTORY)) {
            return {nullptr, 0, ERROR_FILE_NOT_FOUND};
        }
    }
    const auto app_attr = GetFileAttributesW(command.application.c_str());
    if (app_attr == INVALID_FILE_ATTRIBUTES || (app_attr & FILE_ATTRIBUTE_DIRECTORY)) {
        return {nullptr, 0, ERROR_FILE_NOT_FOUND};
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;

    HANDLE log_handle = INVALID_HANDLE_VALUE;
    BOOL inherit = FALSE;
    if (!command.log_file.empty()) {
        SECURITY_ATTRIBUTES sa{};
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;
        log_handle = CreateFileW(command.log_file.c_str(), GENERIC_WRITE,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (log_handle != INVALID_HANDLE_VALUE) {
            startup.dwFlags |= STARTF_USESTDHANDLES;
            startup.hStdInput = INVALID_HANDLE_VALUE;
            startup.hStdOutput = log_handle;
            startup.hStdError = log_handle;
            inherit = TRUE;
        }
    }

    PROCESS_INFORMATION process{};
    auto arguments = command.arguments;
    const BOOL ok = CreateProcessW(command.application.c_str(), arguments.data(),
                                   nullptr, nullptr, inherit, CREATE_NO_WINDOW,
                                   nullptr, command.directory.c_str(), &startup, &process);
    const DWORD last_err = ok ? ERROR_SUCCESS : GetLastError();
    if (log_handle != INVALID_HANDLE_VALUE) CloseHandle(log_handle);
    if (!ok) return {nullptr, 0, last_err};
    CloseHandle(process.hThread);
    return {process.hProcess, process.dwProcessId, ERROR_SUCCESS};
}
}
