#include "radio/queue.hpp"
#include "audio/endpoint.hpp"
#include "platform/usb_speaker.hpp"
#include "radio/discovery_monitor.hpp"
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <mmreg.h>
#include <wrl/client.h>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <cstring>

using namespace ds4::radio;
std::atomic_bool stopped{false};
SharedRing* active_ring = nullptr;
SharedRing* telemetry_ring = nullptr;
HRESULT last_hresult = S_OK;
uint64_t owned_epoch=0;
bool worker_current(SharedRing& ring) {return static_cast<uint64_t>(InterlockedCompareExchange64(&ring.telemetry.worker_epoch,0,0))==owned_epoch;}
bool speaker_enabled(SharedRing& ring) {return InterlockedCompareExchange(&ring.telemetry.controller_speaker,0,0)==1;}
BOOL WINAPI stop_handler(DWORD) {
    stopped.store(true);
    if(active_ring) request_stop(*active_ring);
    return TRUE;
}
struct Handle {
    HANDLE value=nullptr;
    ~Handle(){if(value)CloseHandle(value);}
};
void require(HRESULT hr,const char* message) {
    if(FAILED(hr)) { last_hresult=hr; std::cerr << "HRESULT 0x" << std::hex << static_cast<unsigned long>(hr) << std::dec << '\n'; throw std::runtime_error(message); }
}

int run(SharedRing& ring,std::wstring_view endpoint,DWORD pid,bool mirror,unsigned seconds,float gain,uint64_t generation,
        ds4::discovery::DiscoveryMonitor* monitor=nullptr,const ds4::discovery::RouteDecision* target=nullptr) {
    const auto com = CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(FAILED(com)&&com!=RPC_E_CHANGED_MODE) require(com,"COM initialization failed");
    struct ComScope { HRESULT hr; ~ComScope(){if(SUCCEEDED(hr))CoUninitialize();} } com_scope{com};
    using Microsoft::WRL::ComPtr;
    ComPtr<IMMDeviceEnumerator> enumerator;
    require(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&enumerator)),"Audio enumerator unavailable");
    ComPtr<IMMDevice> device;
    const std::wstring id(endpoint);
    require(enumerator->GetDevice(id.c_str(),&device),"Selected endpoint unavailable; no fallback used");
    for(const auto& entry:ds4::enumerate_render_endpoints()) if(entry.id==id) {
        WideCharToMultiByte(CP_UTF8,0,entry.name.c_str(),-1,ring.telemetry.endpoint_name,sizeof(ring.telemetry.endpoint_name),nullptr,nullptr);
        break;
    }
    ComPtr<IAudioClient> client;
    require(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&client),"Cannot open dedicated output");
    WAVEFORMATEX format{};
    format.wFormatTag=WAVE_FORMAT_IEEE_FLOAT;
    format.nChannels=2;
    format.nSamplesPerSec=48000;
    format.wBitsPerSample=32;
    format.nBlockAlign=8;
    format.nAvgBytesPerSec=384000;
    require(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_EVENTCALLBACK|
        AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
        200000,0,&format,nullptr),"Cannot initialize dedicated 48 kHz output");
    Handle event{CreateEventW(nullptr,FALSE,FALSE,nullptr)};
    if(!event.value) throw std::runtime_error("Cannot create render event");
    require(client->SetEventHandle(event.value),"Cannot set render event");
    ComPtr<IAudioRenderClient> render;
    require(client->GetService(IID_PPV_ARGS(&render)),"Render service unavailable");
    UINT32 capacity=0;
    require(client->GetBufferSize(&capacity),"Cannot obtain render buffer");
    BYTE* first=nullptr;
    require(render->GetBuffer(capacity,&first),"Cannot prime render buffer");
    require(render->ReleaseBuffer(capacity,AUDCLNT_BUFFERFLAGS_SILENT),"Cannot prime output");
    Handle game{OpenProcess(SYNCHRONIZE,FALSE,pid)};
    if(!game.value) throw std::runtime_error("Cannot monitor game process");
    bool started=false;
    struct StopAudio { IAudioClient* client; bool& started; ~StopAudio(){if(started)client->Stop();} } stop_audio{client.Get(),started};
    struct RouteGuard { SharedRing& ring; ~RouteGuard(){InterlockedExchange(&ring.ready,0);InterlockedExchange(&ring.enabled,0);if(ring.telemetry.state==2)InterlockedExchange(&ring.telemetry.state,4);} } route_guard{ring};
    const auto beginning=GetTickCount64();
    LONG64 next=InterlockedCompareExchange64(&ring.written,0,0);
    std::array<float,512> block{};
    size_t position=512;
    uint64_t blocks=0;
    InterlockedExchange(&ring.exclusive,mirror?0:1);
    InterlockedExchange64(&ring.heartbeat,static_cast<LONG64>(GetTickCount64()));
    require(client->Start(),"Cannot start render stream");
    started=true;
    active_ring=&ring;
    if((monitor&&target&&!monitor->matches_current(*target))||!worker_current(ring)||!speaker_enabled(ring)||!arm_route(ring,generation)) {
        std::cout << "CANCELLED: receiver startup stopped or plugin generation changed; original audio preserved." << std::endl;
        return 0;
    }
    if(!worker_current(ring)||!speaker_enabled(ring)){InterlockedExchange(&ring.ready,0);InterlockedExchange(&ring.enabled,0);return 0;}
    InterlockedExchange(&ring.telemetry.state,2);
    std::cout << "READY: ScannerFE -> explicit DS4 endpoint; mode=" << (mirror?"mirror":"exclusive") << "; gain=" << live_radio_gain(ring) << std::endl;
    while(!stopped.load() && WaitForSingleObject(game.value,0)==WAIT_TIMEOUT &&
          InterlockedCompareExchange(&ring.installed,0,0)==1 &&
          InterlockedCompareExchange(&ring.enabled,0,0)==1 && ring.generation==generation && worker_current(ring)&&speaker_enabled(ring)&&
          (!seconds||GetTickCount64()-beginning<static_cast<ULONGLONG>(seconds)*1000)) {
        if(monitor&&target&&!monitor->matches_current(*target)) {
            InterlockedExchange(&ring.ready,0);InterlockedExchange(&ring.enabled,0);
            std::cout<<"DISCOVERY: target lost, changed or stale; original radio restored."<<std::endl;
            break;
        }
        InterlockedExchange64(&ring.heartbeat,static_cast<LONG64>(GetTickCount64()));
        if(WaitForSingleObject(event.value,200)!=WAIT_OBJECT_0) throw std::runtime_error("Output event stalled; original audio restored");
        UINT32 padding=0;
        require(client->GetCurrentPadding(&padding),"Output disconnected; original audio restored");
        InterlockedExchange(&ring.telemetry.padding_frames,static_cast<LONG>(padding));
        if(padding>capacity) throw std::runtime_error("Invalid audio padding");
        const UINT32 available=capacity-padding;
        if(!available) continue;
        BYTE* raw=nullptr;
        require(render->GetBuffer(available,&raw),"Output buffer unavailable");
        auto* output=reinterpret_cast<float*>(raw);
        std::fill(output,output+static_cast<size_t>(available)*2,0.0f);
        gain=live_radio_gain(ring);
        float peak=0;
        for(size_t i=0;i<static_cast<size_t>(available)*2;++i) {
            if(position==512) {
                const auto previous=next;
                const bool received=read_block(ring,next,block);
                const auto discarded=next-previous-(received?1:0);
                if(discarded>0)InterlockedAdd64(&ring.telemetry.dropped,discarded);
                if(!received) {InterlockedIncrement64(&ring.telemetry.waits);break;}
                position=0;
                ++blocks;
            }
            output[i]=render_sample(block[position++],gain);
            peak=std::max(peak,std::abs(output[i]));
        }
        require(render->ReleaseBuffer(available,0),"Output submission failed");
        InterlockedExchange64(&ring.telemetry.played,static_cast<LONG64>(blocks));
        InterlockedExchange64(&ring.telemetry.consumed,next);
        InterlockedExchange(&ring.telemetry.peak_permille,static_cast<LONG>(peak*1000));
    }
    std::cout << "STOPPED: blocks played=" << blocks << "; original audio restored." << std::endl;
    return 0;
}

void record_route_error(SharedRing& ring,const std::exception& error) {
    strncpy_s(ring.telemetry.error_text,error.what(),_TRUNCATE);
    InterlockedExchange(&ring.telemetry.last_hresult,FAILED(last_hresult)?last_hresult:E_FAIL);
    InterlockedExchange(&ring.telemetry.state,3);
}
int run_discovery(SharedRing& ring,DWORD pid,bool mirror,unsigned seconds,float gain,std::optional<unsigned> slot,uint64_t generation,bool usb_direct=false) {
    using namespace ds4::discovery;
    Handle game{OpenProcess(SYNCHRONIZE,FALSE,pid)};
    if(!game.value)throw std::runtime_error("Cannot monitor game during controller discovery");
    const auto beginning=GetTickCount64();
    DiscoveryMonitor monitor(slot,usb_direct);
    if(usb_direct) {
        InterlockedExchange(&ring.telemetry.backend_mode,3);
        InterlockedExchange(&ring.telemetry.detection_code,101);
    }
    std::string previous_message;
    ULONGLONG retry_after=0;
    while(!stopped.load()&&WaitForSingleObject(game.value,0)==WAIT_TIMEOUT&&
          InterlockedCompareExchange(&ring.installed,0,0)==1&&ring.generation==generation&&worker_current(ring)&&
          InterlockedCompareExchange64(&ring.stop_requested,0,0)==0&&
          (!seconds||GetTickCount64()-beginning<static_cast<ULONGLONG>(seconds)*1000)) {
        if(!speaker_enabled(ring)) {
            InterlockedExchange(&ring.ready,0);InterlockedExchange(&ring.enabled,0);
            InterlockedExchange(&ring.telemetry.state,7);InterlockedExchange(&ring.telemetry.peak_permille,0);
            WaitForSingleObject(game.value,100);continue;
        }
        auto sample=monitor.latest();
        if(!sample.tick||GetTickCount64()-sample.tick>kMaxSnapshotAgeMs) {
            sample.route.state=Decision::BackendUnavailable;sample.route.reason="Waiting for a fresh controller discovery snapshot";
        }
        const auto& target=sample.route;
        strncpy_s(ring.telemetry.detection_reason,target.reason.c_str(),_TRUNCATE);
        InterlockedExchange(&ring.telemetry.detection_code,static_cast<LONG>(target.state)+1);
        InterlockedExchange(&ring.telemetry.controller_slot,static_cast<LONG>(target.slot));
        InterlockedExchange(&ring.telemetry.controller_transport,static_cast<LONG>(target.transport));
        const std::string message=std::string(decision_name(target.state))+": "+target.reason;
        if(message!=previous_message) {std::cout<<"DISCOVERY: "<<message<<std::endl;previous_message=message;}
        if(!target.ready()||GetTickCount64()<retry_after) {
            InterlockedExchange(&ring.ready,0);InterlockedExchange(&ring.enabled,0);
            InterlockedExchange(&ring.telemetry.peak_permille,0);
            const LONG waiting_state=target.ready()&&ring.telemetry.last_hresult!=0?3:target.state==Decision::Ambiguous?6:5;
            InterlockedExchange(&ring.telemetry.state,waiting_state);
            WaitForSingleObject(game.value,100);continue;
        }
        try {
            last_hresult=S_OK;
            InterlockedExchange(&ring.telemetry.last_hresult,0);ring.telemetry.error_text[0]=0;
            InterlockedExchange(&ring.telemetry.state,1);
            const auto elapsed=GetTickCount64()-beginning;
            unsigned remaining_seconds=0;
            if(seconds) {
                const auto total=static_cast<ULONGLONG>(seconds)*1000;
                if(elapsed>=total)break;
                remaining_seconds=static_cast<unsigned>((total-elapsed+999)/1000);
            }
            struct UsbSpeakerGuard {
                bool active;
                ~UsbSpeakerGuard() {
                    if(active) ds4::platform::set_usb_ds4_speaker_enabled(false);
                }
            } usb_guard{usb_direct};
            if(usb_direct) {
                std::string usb_diag;
                if(!ds4::platform::set_usb_ds4_speaker_enabled(true,&usb_diag)&&!usb_diag.empty()) {
                    std::cerr<<"DISCOVERY: USB HID speaker hint skipped ("<<usb_diag<<"); continuing WASAPI route."<<std::endl;
                }
            }
            run(ring,target.endpoint_id,pid,mirror,remaining_seconds,gain,generation,&monitor,&target);
            retry_after=GetTickCount64()+250;
        } catch(const std::exception& error) {
            InterlockedExchange(&ring.ready,0);InterlockedExchange(&ring.enabled,0);
            record_route_error(ring,error);
            std::cerr<<"DISCOVERY: output failed: "<<error.what()<<"; original audio preserved."<<std::endl;
            retry_after=GetTickCount64()+2000;
        }
    }
    InterlockedExchange(&ring.ready,0);InterlockedExchange(&ring.enabled,0);
    InterlockedExchange(&ring.telemetry.state,4);
    std::cout<<"STOPPED: discovery ended; original audio restored."<<std::endl;
    return 0;
}

int wmain(int argc,wchar_t** argv) {
    try {
        DWORD pid=0;
        std::wstring endpoint;
        bool mirror=false,stop=false,automatic=false,auto_detect=false,auto_usb=false;
        std::optional<unsigned> controller_slot;
        uint64_t expected_generation=0;
        std::optional<uint64_t> expected_epoch;
        unsigned seconds=0;
        float gain=0.5f;
        for(int i=1;i<argc;++i) {
            const std::wstring_view arg(argv[i]);
            if(arg==L"--mirror") mirror=true;
            else if(arg==L"--automatic") automatic=true;
            else if(arg==L"--auto-detect") auto_detect=true;
            else if(arg==L"--auto-usb") auto_usb=true;
            else if(arg==L"--controller-slot"&&i+1<argc) controller_slot=std::stoul(argv[++i]);
            else if(arg==L"--expected-generation"&&i+1<argc) expected_generation=std::stoull(argv[++i]);
            else if(arg==L"--worker-epoch"&&i+1<argc) expected_epoch=std::stoull(argv[++i]);
            else if(arg==L"--stop") stop=true;
            else if(arg==L"--pid"&&i+1<argc) pid=std::stoul(argv[++i]);
            else if(arg==L"--endpoint-id"&&i+1<argc) endpoint=argv[++i];
            else if(arg==L"--seconds"&&i+1<argc) seconds=std::stoul(argv[++i]);
            else if(arg==L"--gain"&&i+1<argc) gain=std::stof(argv[++i]);
            else throw std::invalid_argument("Unknown or incomplete argument");
        }
        const int route_modes=(auto_detect?1:0)+(auto_usb?1:0)+(!endpoint.empty()?1:0);
        if(!pid||(!stop&&route_modes!=1)||(stop&&route_modes>1)||
           (controller_slot&&(!auto_detect||*controller_slot<1||*controller_slot>8))||
           !std::isfinite(gain)||gain<0||gain>1||seconds>3600) {
            std::cout << "ds4-radio --pid <game PID> --endpoint-id <exact ID> [--mirror] [--seconds N] [--gain 0..1]\n"
                      << "ds4-radio --pid <game PID> --stop\n";
            std::cout<<"ds4-radio --pid <game PID> --auto-detect [--controller-slot 1..8] [--automatic]\n";
            std::cout<<"ds4-radio --pid <game PID> --auto-usb [--automatic]\n";
            return 2;
        }
        const auto name=mapping_name(pid);
        Handle mapping{OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,name.c_str())};
        if(!mapping.value) throw std::runtime_error("Radio plugin not loaded; original audio unchanged");
        // Keep the view for this helper's process lifetime; console-stop handler
        // can safely clear readiness until Windows terminates the process.
        auto* ring=static_cast<SharedRing*>(MapViewOfFile(mapping.value,FILE_MAP_ALL_ACCESS,0,0,sizeof(SharedRing)));
        if(!ring||ring->magic!=kMagic||ring->version!=kVersion||ring->installed!=1)
            throw std::runtime_error("Radio plugin unavailable or incompatible");
        const auto session_generation=expected_generation?expected_generation:ring->generation;
        if(session_generation!=ring->generation)throw std::runtime_error("Pending receiver belongs to an old plugin generation");
        if(stop) {request_stop(*ring);return 0;}
        owned_epoch=expected_epoch.value_or(static_cast<uint64_t>(InterlockedCompareExchange64(&ring->telemetry.worker_epoch,0,0)));
        const auto mutex_name=name+L"-receiver";
        Handle mutex{CreateMutexW(nullptr,FALSE,mutex_name.c_str())};
        if(!mutex.value) throw std::runtime_error("Cannot create receiver ownership mutex");
        const DWORD wait=WaitForSingleObject(mutex.value,5000);
        if(wait!=WAIT_OBJECT_0&&wait!=WAIT_ABANDONED) throw std::runtime_error("A receiver is already running for this game");
        struct MutexGuard {
            HANDLE handle;
            ~MutexGuard() { ReleaseMutex(handle); }
        } mutex_guard{mutex.value};
        if(session_generation!=ring->generation||ring->installed!=1||!worker_current(*ring))throw std::runtime_error("Plugin or backend changed before receiver ownership was established");
        telemetry_ring=ring;
        InterlockedExchange(&ring->telemetry.worker_pid,static_cast<LONG>(GetCurrentProcessId()));
        InterlockedExchange(&ring->telemetry.last_hresult,0);
        ring->telemetry.error_text[0]=0;
        InterlockedExchange(&ring->telemetry.state,1);
        InterlockedExchange64(&ring->telemetry.played,0);
        InterlockedExchange64(&ring->telemetry.dropped,0);
        InterlockedExchange64(&ring->telemetry.waits,0);
        if(!automatic) InterlockedExchange64(&ring->stop_requested,0);
        if(!automatic) InterlockedExchange(&ring->telemetry.volume_percent,static_cast<LONG>(std::lround(gain*100)));
        SetConsoleCtrlHandler(stop_handler,TRUE);
        if(auto_detect)return run_discovery(*ring,pid,mirror,seconds,gain,controller_slot,session_generation,false);
        if(auto_usb)return run_discovery(*ring,pid,mirror,seconds,gain,std::nullopt,session_generation,true);
        return run(*ring,endpoint,pid,mirror,seconds,gain,session_generation);
    } catch(const std::exception& error) {
        if(telemetry_ring) {
            record_route_error(*telemetry_ring,error);
        }
        if(active_ring) {InterlockedExchange(&active_ring->ready,0);InterlockedExchange(&active_ring->enabled,0);}
        std::cerr << "ERROR: " << error.what() << std::endl;
        return 1;
    }
}
