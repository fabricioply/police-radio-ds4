#include "radio/shared.hpp"
#include <iostream>
int main() {
    using namespace ds4::radio;
    const auto telemetry=offsetof(SharedRing,telemetry);
    std::cout<<"{\"version\":"<<kVersion<<",\"size\":"<<sizeof(SharedRing)
      <<",\"slots\":"<<offsetof(SharedRing,slots)<<",\"slotSize\":"<<sizeof(Slot)
      <<",\"telemetry\":"<<telemetry<<",\"volume\":"<<telemetry+offsetof(Telemetry,volume_percent)
      <<",\"workerPid\":"<<telemetry+offsetof(Telemetry,worker_pid)
      <<",\"state\":"<<telemetry+offsetof(Telemetry,state)
      <<",\"hresult\":"<<telemetry+offsetof(Telemetry,last_hresult)
      <<",\"peak\":"<<telemetry+offsetof(Telemetry,peak_permille)
      <<",\"padding\":"<<telemetry+offsetof(Telemetry,padding_frames)
      <<",\"played\":"<<telemetry+offsetof(Telemetry,played)
      <<",\"consumed\":"<<telemetry+offsetof(Telemetry,consumed)
      <<",\"dropped\":"<<telemetry+offsetof(Telemetry,dropped)
      <<",\"waits\":"<<telemetry+offsetof(Telemetry,waits)
      <<",\"endpointName\":"<<telemetry+offsetof(Telemetry,endpoint_name)
      <<",\"errorText\":"<<telemetry+offsetof(Telemetry,error_text)
      <<",\"detectionCode\":"<<telemetry+offsetof(Telemetry,detection_code)
      <<",\"controllerSlot\":"<<telemetry+offsetof(Telemetry,controller_slot)
      <<",\"transport\":"<<telemetry+offsetof(Telemetry,controller_transport)
      <<",\"detectionReason\":"<<telemetry+offsetof(Telemetry,detection_reason)
      <<",\"controllerSpeaker\":"<<telemetry+offsetof(Telemetry,controller_speaker)
      <<",\"workerEpoch\":"<<telemetry+offsetof(Telemetry,worker_epoch)
      <<",\"backendMode\":"<<telemetry+offsetof(Telemetry,backend_mode)<<"}\n";
}
