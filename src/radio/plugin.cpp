#include "radio/capture_stub.hpp"
#include "radio/queue.hpp"
#include "radio/autostart.hpp"
#include "radio/menu.hpp"
#include "radio/menu_runtime.hpp"
#include <MinHook.h>
#include <tlhelp32.h>
#include <cstring>
#include <cwchar>
#include <exception>
#include <filesystem>

namespace {
using Register = void(*)(HMODULE,void(*)());
using Unregister = void(*)(HMODULE);
using Wait = void(*)(DWORD);
using GameVersion = uint32_t(*)();
using GameBase = void*(*)();
using Log = void(*)(const char*);
Register register_script;
Unregister unregister_script;
Wait wait_script;
GameVersion game_version;
GameBase game_base;
Log log_line;
HMODULE self_module;
HMODULE hook_module = nullptr;
ds4::radio::SharedRing* ring = nullptr;
void* target = nullptr;
bool initialized = false;
bool created = false;
bool hooked = false;
HANDLE receiver_process = nullptr;

void report(const char* text) { if(log_line) log_line(text); }

HMODULE resolve_vicehook(HMODULE self) {
    wchar_t path[32768]{};
    const auto size = GetModuleFileNameW(self, path, 32768);
    if(size && size < 32768) {
        const auto sibling = std::filesystem::path(path).parent_path() / L"ViceHook.dll";
        if(const auto exact = GetModuleHandleW(sibling.c_str())) return exact;
    }
    return GetModuleHandleW(L"ViceHook.dll");
}

int count_loaded_vicehook_modules() {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if(snapshot == INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    int count = 0;
    if(Module32FirstW(snapshot, &entry)) {
        do {
            if(_wcsicmp(entry.szModule, L"ViceHook.dll") == 0) ++count;
        } while(Module32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return count;
}

std::filesystem::path resolve_plugin_anchor(HMODULE self, HMODULE hook) {
    wchar_t self_buf[32768]{};
    const auto self_size = GetModuleFileNameW(self, self_buf, 32768);
    if(!self_size || self_size >= 32768) return {};
    const std::filesystem::path self_path(self_buf);
    const auto self_script = self_path.parent_path() / L"PoliceRadioDS4" / L"Start-Radio.ps1";
    const auto attr = GetFileAttributesW(self_script.c_str());
    if(attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) return self_path;
    if(hook) {
        wchar_t hook_buf[32768]{};
        const auto hook_size = GetModuleFileNameW(hook, hook_buf, 32768);
        if(hook_size && hook_size < 32768) {
            const auto hook_dir = std::filesystem::path(hook_buf).parent_path();
            const auto hook_data = hook_dir / L"PoliceRadioDS4";
            const auto dir_attr = GetFileAttributesW(hook_data.c_str());
            if(dir_attr != INVALID_FILE_ATTRIBUTES && (dir_attr & FILE_ATTRIBUTE_DIRECTORY))
                return hook_dir / L"PoliceRadioDS4.asi";
        }
    }
    return self_path;
}

bool install() {
    using namespace ds4::radio;
    auto* base = static_cast<unsigned char*>(game_base());
    if(!base) {
        report("[PoliceRadioDS4] Game image base unavailable; no hook installed.");
        return false;
    }
    unsigned char* hook_target = nullptr;
    if(supported_layout(game_version(), base + kSendStep)) {
        hook_target = base + kSendStep;
    } else if(auto* scanned = find_send_step_by_signature(base)) {
        hook_target = scanned;
        report("[PoliceRadioDS4] ScannerFE located via unique signature fallback.");
    } else {
        report("[PoliceRadioDS4] Unsupported build or modified mixer; no hook installed.");
        return false;
    }
    const auto name = mapping_name(GetCurrentProcessId());
    HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(SharedRing),name.c_str());
    if(!mapping) return false;
    ring = static_cast<SharedRing*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(SharedRing)));
    if(!ring) { CloseHandle(mapping); return false; }
    // This view, its handle and detached executable callbacks intentionally live
    // until game exit: an in-flight mixer return must survive ASI hot-unload.
    std::memset(ring,0,sizeof(*ring));
    ring->version = kVersion;
    ring->generation = GetTickCount64();
    auto* original = static_cast<unsigned char*>(VirtualAlloc(nullptr,64,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    if(!original) return false;
    std::memcpy(original,kSendPrologue.data(),kSendPrologue.size());
    const unsigned char jump[] = {0xff,0x25,0,0,0,0};
    const auto prefix = kSendPrologue.size();
    std::memcpy(original+prefix,jump,6);
    void* resume = hook_target+prefix;
    std::memcpy(original+prefix+6,&resume,8);
    DWORD old = 0;
    if(!VirtualProtect(original,64,PAGE_EXECUTE_READ,&old)) return false;
    FlushInstructionCache(GetCurrentProcess(),original,64);
    auto* callback = build_capture_stub(ring,original,reinterpret_cast<void*>(&GetTickCount64));
    if(MH_Initialize()!=MH_OK) return false;
    initialized = true;
    target = hook_target;
    void* unused = nullptr;
    if(MH_CreateHook(target,callback,&unused)!=MH_OK) return false;
    created = true;
    if(MH_EnableHook(target)!=MH_OK) return false;
    hooked = true;
    InterlockedExchange(&ring->installed,1);
    ring->magic = kMagic;
    report("[PoliceRadioDS4] ScannerFE capture installed (48 kHz mono); original audio stays active until receiver is ready.");
    return true;
}

void script_main() {
    try {
        if(count_loaded_vicehook_modules() > 1) {
            report("[PoliceRadioDS4] Warning: multiple ViceHook.dll modules are loaded in this process. On VODKA, remove xinput1_4.dll beside vodka.exe because VODKA loads mods\\ViceHook.dll natively.");
        }
        const bool installed=install();
        ds4::radio::initialize_menu(self_module,hook_module,ring,report);
        if(!installed) report("[PoliceRadioDS4] Capture unavailable; original audio preserved.");
        else {
            InterlockedExchange(&ring->telemetry.state,1);
            const auto anchor=resolve_plugin_anchor(self_module,hook_module);
            if(anchor.empty())
                report("[PoliceRadioDS4] Cannot resolve receiver location; original audio preserved.");
            else {
                ds4::radio::Preferences prefs;
                try {
                    const auto settings_file=anchor.parent_path()/L"PoliceRadioDS4"/L"settings.json";
                    if(GetFileAttributesW(settings_file.c_str())!=INVALID_FILE_ATTRIBUTES) {
                        prefs=ds4::radio::load_preferences(settings_file);
                    }
                } catch(...) {}
                if(!prefs.autostart) {
                    InterlockedExchange(&ring->telemetry.state,4);
                    report("[PoliceRadioDS4] Automatic receiver disabled in settings.json.");
                } else {
                    ds4::radio::DirectLaunchConfig config;
                    config.audio_backend=prefs.audio_backend;
                    config.detection_mode=prefs.detection_mode;
                    config.endpoint_id=prefs.endpoint;
                    config.volume_percent=prefs.volume;
                    config.controller_slot=prefs.controller_slot;
                    const auto launch=ds4::radio::start_hidden_receiver(ds4::radio::make_direct_receiver_command(anchor,config,ring->generation));
                    receiver_process=launch.process;
                    if(receiver_process) report("[PoliceRadioDS4] Automatic receiver launched directly in background.");
                    else {InterlockedExchange(&ring->telemetry.state,3);report("[PoliceRadioDS4] Automatic receiver unavailable; original audio preserved.");}
                }
            }
        }
    }
    catch(const std::exception& error) { report(error.what()); }
    bool was_ready=false;
    for(;;) {
        wait_script(0);
        ds4::radio::update_menu();
        const bool ready=ring&&InterlockedCompareExchange(&ring->ready,0,0)==1;
        if(ready&&!was_ready) report("[PoliceRadioDS4] Controller receiver ready; police radio routed to DS4.");
        if(!ready&&was_ready) report("[PoliceRadioDS4] Receiver stopped; original police radio restored.");
        was_ready=ready;
        if(receiver_process&&WaitForSingleObject(receiver_process,0)==WAIT_OBJECT_0) {
            DWORD code=0; GetExitCodeProcess(receiver_process,&code);
            if(ring&&ring->telemetry.state==1)InterlockedExchange(&ring->telemetry.state,code==0?4:3);
            report(code==0?"[PoliceRadioDS4] Automatic receiver exited; no automatic restart this session.":
                           "[PoliceRadioDS4] Automatic receiver failed; original audio preserved. Check PoliceRadioDS4/receiver.log.");
            CloseHandle(receiver_process);
            receiver_process=nullptr;
        }
    }
}

void remove() {
    ds4::radio::shutdown_menu();
    if(ring) {
        InterlockedExchange(&ring->ready,0);
        InterlockedExchange(&ring->enabled,0);
        InterlockedExchange(&ring->installed,0);
    }
    if(hooked) MH_DisableHook(target);
    if(created) MH_RemoveHook(target);
    if(initialized) MH_Uninitialize();
    if(receiver_process) { CloseHandle(receiver_process); receiver_process=nullptr; }
    // Do not free the detached stub, original trampoline or IPC view here.
}
}

BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        self_module=module;
        const auto hook = resolve_vicehook(module);
        if(!hook) return FALSE;
        hook_module = hook;
        register_script=reinterpret_cast<Register>(GetProcAddress(hook,"scriptRegister"));
        unregister_script=reinterpret_cast<Unregister>(GetProcAddress(hook,"scriptUnregister"));
        wait_script=reinterpret_cast<Wait>(GetProcAddress(hook,"scriptWait"));
        game_version=reinterpret_cast<GameVersion>(GetProcAddress(hook,"getGameVersion"));
        game_base=reinterpret_cast<GameBase>(GetProcAddress(hook,"getGameBase"));
        log_line=reinterpret_cast<Log>(GetProcAddress(hook,"logLine"));
        if(!register_script||!unregister_script||!wait_script||!game_version||!game_base) return FALSE;
        register_script(self_module,script_main);
    } else if(reason==DLL_PROCESS_DETACH) {
        remove();
        if(unregister_script) unregister_script(self_module);
    }
    return TRUE;
}
