#include "audio/endpoint.hpp"
#include <iostream>
#include <string_view>

int wmain(int argc, wchar_t** argv) {
    try {
        if (argc == 2 && std::wstring_view(argv[1]) == L"--list-audio") {
            const auto endpoints = ds4::enumerate_render_endpoints();
            for (const auto& endpoint : endpoints)
                std::wcout << L"Name: " << endpoint.name << L"\nID: " << endpoint.id << L"\n\n";
            return 0;
        }
        if (((argc == 4 && std::wstring_view(argv[1]) == L"--get-volume") ||
             (argc == 6 && std::wstring_view(argv[1]) == L"--set-volume")) &&
            std::wstring_view(argv[2]) == L"--endpoint-id") {
            if (argc == 6) {
                if (std::wstring_view(argv[4]) != L"--volume-percent") return 2;
                const std::wstring value(argv[5]);
                if (value.empty() || value.find_first_not_of(L"0123456789") != std::wstring::npos)
                    throw std::invalid_argument("Volume must be an integer between 0 and 100");
                const auto parsed = std::stoul(value);
                if (parsed > 100) throw std::invalid_argument("Volume must be between 0 and 100");
                const auto result = ds4::set_endpoint_volume(argv[3], static_cast<float>(parsed) / 100.0f);
                if (!result.ok) { std::wcerr << result.message << L'\n'; return 1; }
            }
            float volume = 0;
            bool muted = false;
            const auto result = ds4::get_endpoint_volume(argv[3], volume, muted);
            if (!result.ok) { std::wcerr << result.message << L'\n'; return 1; }
            std::wcout << L"Endpoint volume: " << volume * 100 << L"%; muted: " << (muted ? L"yes" : L"no") << L'\n';
            return 0;
        }
        if ((argc == 4 || argc == 6) && std::wstring_view(argv[1]) == L"--test-audio" && std::wstring_view(argv[2]) == L"--endpoint-id") {
            unsigned gain = 3;
            if (argc == 6) {
                if (std::wstring_view(argv[4]) != L"--gain-percent") return 2;
                const std::wstring value(argv[5]);
                if (value.empty() || value.find_first_not_of(L"0123456789") != std::wstring::npos)
                    throw std::invalid_argument("Gain must be an integer between 1 and 25");
                const auto parsed = std::stoul(value);
                if (parsed < 1 || parsed > 25) throw std::invalid_argument("Gain must be between 1 and 25");
                gain = static_cast<unsigned>(parsed);
            }
            const auto result = ds4::play_test_tone(argv[3], static_cast<float>(gain) / 100.0f);
            std::wcout << (result.ok ? L"OK: " : L"ERROR: ") << result.message
                       << L" (HRESULT 0x" << std::hex << static_cast<unsigned long>(result.code) << L")\n";
            return result.ok ? 0 : 1;
        }
        std::wcout << L"PoliceRadioDS4 diagnostics\n"
                   << L"  --list-audio\n  --test-audio --endpoint-id <exact ID> [--gain-percent 1..25]\n"
                   << L"  --get-volume --endpoint-id <exact ID>\n"
                   << L"  --set-volume --endpoint-id <exact ID> --volume-percent 0..100\n"
                   << L"No output device is selected by default. Tone: 440 Hz, 500 ms, default amplitude 3%.\n";
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "ERROR: " << error.what() << '\n';
        return 1;
    }
}
