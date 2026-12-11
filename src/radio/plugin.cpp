#include "radio/capture_stub.hpp"
#include "radio/queue.hpp"
#include "radio/autostart.hpp"
#include "radio/menu_runtime.hpp"
#include <MinHook.h>
#include <cstring>
#include <exception>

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
ds4::radio::SharedRing* ring = nullptr;
void* target = nullptr;
bool initialized = false;
bool created = false;
bool hooked = false;
HANDLE receiver_process = nullptr;

void report(const char* text) { if(log_line) log_line(text); }

bool install() {
    using namespace ds4::radio;
    auto* base = static_cast<unsigned char*>(game_base());
    if(!base || !supported_layout(game_version(),base+kSendStep)) {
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
    void* resume = base+kSendStep+prefix;
    std::memcpy(original+prefix+6,&resume,8);
    DWORD old = 0;
    if(!VirtualProtect(original,64,PAGE_EXECUTE_READ,&old)) return false;
    FlushInstructionCache(GetCurrentProcess(),original,64);
    auto* callback = build_capture_stub(ring,original,reinterpret_cast<void*>(&GetTickCount64));
    if(MH_Initialize()!=MH_OK) return false;
    initialized = true;
    target = base+kSendStep;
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
        const bool installed=install();
        ds4::radio::initialize_menu(self_module,GetModuleHandleW(L"ViceHook.dll"),ring,report);
        if(!installed) report("[PoliceRadioDS4] Capture unavailable; original audio preserved.");
        else {
            InterlockedExchange(&ring->telemetry.state,1);
            wchar_t module_path[32768]{};
            wchar_t system_path[32768]{};
            const auto module_size=GetModuleFileNameW(self_module,module_path,32768);
            const auto system_size=GetSystemDirectoryW(system_path,32768);
            if(!module_size||module_size>=32768||!system_size||system_size>=32768)
                report("[PoliceRadioDS4] Cannot resolve receiver location; original audio preserved.");
            else {
                const auto launch=ds4::radio::start_hidden_receiver(ds4::radio::make_receiver_command(module_path,system_path,ring->generation));
                receiver_process=launch.process;
                if(receiver_process) report("[PoliceRadioDS4] Automatic receiver launched in background.");
                else {InterlockedExchange(&ring->telemetry.state,3);report("[PoliceRadioDS4] Automatic receiver unavailable; original audio preserved.");}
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
        const auto hook = GetModuleHandleW(L"ViceHook.dll");
        if(!hook) return FALSE;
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
