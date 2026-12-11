#include "radio/ds4windows_query.hpp"
#include "platform/pnp_identity.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <optional>
#include <regex>
#include <stdexcept>
#include <vector>
namespace ds4::discovery {
namespace {
struct Handle { HANDLE value=nullptr;~Handle(){if(value)CloseHandle(value);} };
struct View {void* value=nullptr;~View(){if(value)UnmapViewOfFile(value);}};
struct MutexOwner {HANDLE value;bool owns=false;~MutexOwner(){if(owns)ReleaseMutex(value);}};
std::mutex query_lock;
DWORD poisoned_pid=0;
ULONGLONG poisoned_birth=0;
std::optional<ULONGLONG> process_birth(HANDLE process) {
    FILETIME created{},exited{},kernel{},user{};
    if(!GetProcessTimes(process,&created,&exited,&kernel,&user))return {};
    return (static_cast<ULONGLONG>(created.dwHighDateTime)<<32)|created.dwLowDateTime;
}
bool supported_process(HANDLE process) {
    std::wstring path(32768,L'\0');DWORD size=static_cast<DWORD>(path.size());
    if(!QueryFullProcessImageNameW(process,0,path.data(),&size))return false;
    path.resize(size);
    if(_wcsicmp(std::filesystem::path(path).filename().c_str(),L"DS4Windows.exe")!=0)return false;
    DWORD ignored=0;const DWORD bytes=GetFileVersionInfoSizeW(path.c_str(),&ignored);
    if(!bytes||bytes>1024*1024)return false;
    std::vector<BYTE> info(bytes);if(!GetFileVersionInfoW(path.c_str(),0,bytes,info.data()))return false;
    VS_FIXEDFILEINFO* fixed=nullptr;UINT length=0;
    if(!VerQueryValueW(info.data(),L"\\",reinterpret_cast<void**>(&fixed),&length)||length<sizeof(*fixed)||fixed->dwSignature!=0xfeef04bd)return false;
    return HIWORD(fixed->dwFileVersionMS)==5&&LOWORD(fixed->dwFileVersionMS)==0&&HIWORD(fixed->dwFileVersionLS)==96;
}
std::wstring widen_ascii(const std::string& value) {return {value.begin(),value.end()};}
std::pair<std::uint16_t,std::uint16_t> vid_pid(const std::string& value) {
    static const std::regex pattern(R"(^VID=(?:0x)?([0-9A-Fa-f]{4}), PID=(?:0x)?([0-9A-Fa-f]{4})$)");
    std::smatch match;
    if(!std::regex_match(value,match,pattern))throw std::runtime_error("Unsupported device identity reply");
    return {static_cast<std::uint16_t>(std::stoul(match[1],nullptr,16)),static_cast<std::uint16_t>(std::stoul(match[2],nullptr,16))};
}
}
BackendSnapshot query_ds4windows(std::chrono::milliseconds budget) {
    std::lock_guard serial(query_lock);
    BackendSnapshot snapshot;
    const auto deadline=GetTickCount64()+static_cast<ULONGLONG>(std::clamp(budget.count(),100LL,2000LL));
    auto remaining=[&]()->DWORD {const auto now=GetTickCount64();return now<deadline?static_cast<DWORD>(deadline-now):0;};
    Handle class_mapping{OpenFileMappingW(FILE_MAP_READ,FALSE,L"DS4Windows_IPCClassName.dat")};
    if(!class_mapping.value) {snapshot.diagnostic="DS4Windows query channel not present";return snapshot;}
    View class_view{MapViewOfFile(class_mapping.value,FILE_MAP_READ,0,0,128)};
    if(!class_view.value) {snapshot.diagnostic="DS4Windows query channel unreadable";return snapshot;}
    const auto* class_bytes=static_cast<const char*>(class_view.value);
    const auto class_length=strnlen_s(class_bytes,128);
    if(!class_length||class_length>=128) {snapshot.diagnostic="Invalid DS4Windows window class record";return snapshot;}
    const auto window=FindWindowW(widen_ascii(std::string(class_bytes,class_length)).c_str(),L"DS4Windows");
    DWORD pid=0;GetWindowThreadProcessId(window,&pid);
    Handle process{pid?OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid):nullptr};
    if(!window||!process.value||!supported_process(process.value)) {snapshot.diagnostic="Query peer is not the supported DS4Windows 5.0.96 process";return snapshot;}
    const auto birth=process_birth(process.value);
    if(!birth) {snapshot.diagnostic="Cannot establish backend process lifetime";return snapshot;}
    if(pid==poisoned_pid&&*birth==poisoned_birth) {snapshot.diagnostic="Backend query timed out earlier; restart backend before retrying or use manual routing";return snapshot;}
    Handle mutex{CreateMutexW(nullptr,FALSE,L"DS4Windows_IPCResultData_SingleTaskMtx")};
    if(!mutex.value) {snapshot.diagnostic="Query synchronization unavailable";return snapshot;}
    MutexOwner owner{mutex.value};
    const auto lock_result=WaitForSingleObject(mutex.value,remaining());
    owner.owns=lock_result==WAIT_OBJECT_0||lock_result==WAIT_ABANDONED;
    if(!owner.owns) {snapshot.diagnostic="DS4Windows query channel busy";return snapshot;}
    Handle mapping{CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,256,L"DS4Windows_IPCResultData.dat")};
    View reply{mapping.value?MapViewOfFile(mapping.value,FILE_MAP_ALL_ACCESS,0,0,256):nullptr};
    Handle event{CreateEventW(nullptr,FALSE,FALSE,L"DS4Windows_IPCResultData_ReadyEvent")};
    if(!reply.value||!event.value) {snapshot.diagnostic="Cannot establish query reply channel";return snapshot;}
    auto read=[&](unsigned slot,const char* property)->std::string {
        if(!remaining())throw std::runtime_error("Backend snapshot deadline exceeded");
        std::string command="Query."+std::to_string(slot)+"."+property;
        std::memset(reply.value,0,256);ResetEvent(event.value);MemoryBarrier();
        COPYDATASTRUCT message{0,static_cast<DWORD>(command.size()),command.data()};DWORD_PTR ignored=0;
        if(!SendMessageTimeoutW(window,WM_COPYDATA,0,reinterpret_cast<LPARAM>(&message),SMTO_ABORTIFHUNG|SMTO_BLOCK,
                                std::min(remaining(),100UL),&ignored)||WaitForSingleObject(event.value,remaining())!=WAIT_OBJECT_0) {
            // Legacy responses have no request id. Never reuse this peer after
            // a possibly delayed write, which could be mistaken for a fresh reply.
            poisoned_pid=pid;poisoned_birth=*birth;
            throw std::runtime_error("DS4Windows query timeout; peer quarantined for this process lifetime");
        }
        MemoryBarrier();const auto* data=static_cast<const char*>(reply.value);const auto length=strnlen_s(data,256);
        if(length>=256)throw std::runtime_error("Truncated DS4Windows query response");
        return {data,length};
    };
    try {
        if(read(1,"apprunning")!="True") {snapshot.diagnostic="DS4Windows controller service is stopped";return snapshot;}
        for(unsigned slot=1;slot<=8;++slot) {
            ControllerSnapshot entry;entry.slot=slot;entry.backend_running=true;
            const auto identity=read(slot,"devicevidpid");
            const auto path=read(slot,"devicepath");
            if(identity.empty()&&path.empty()) {entry.query_complete=true;snapshot.controllers.push_back(std::move(entry));continue;}
            const auto [vendor,product]=vid_pid(identity);entry.vendor=vendor;entry.product=product;
            entry.device_path=widen_ascii(path);
            const auto connection=read(slot,"conntype");
            entry.transport=connection=="BT"?Transport::Bluetooth:connection=="USB"?Transport::Usb:connection=="SONYWA"?Transport::SonyAdapter:Transport::Unknown;
            entry.active_output=read(slot,"activeoutdevtype");
            entry.profile_name=read(slot,"profilename");
            entry.ancestry=inspect_interface_ancestry(entry.device_path);
            // Fence a slot replaced while multiple legacy properties were read.
            entry.query_complete=read(slot,"devicepath")==path&&read(slot,"devicevidpid")==identity;
            snapshot.controllers.push_back(std::move(entry));
        }
        DWORD owner_now=0;GetWindowThreadProcessId(window,&owner_now);
        if(owner_now!=pid||WaitForSingleObject(process.value,0)!=WAIT_TIMEOUT)throw std::runtime_error("Backend changed during discovery");
        snapshot.available=true;
    } catch(const std::exception& error) {snapshot.available=false;snapshot.controllers.clear();snapshot.diagnostic=error.what();}
    return snapshot;
}
}
