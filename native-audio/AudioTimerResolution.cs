using System.Runtime.InteropServices;
namespace Ds4NativeAudio;
// Sleep(1) otherwise wakes on the coarse Windows timer and can miss an entire
// 16 ms SBC packet. Keep the request scoped to active audio, including failures.
internal sealed class AudioTimerResolution:IDisposable {
    bool active;
    internal AudioTimerResolution() {
        if(timeBeginPeriod(1)!=0)throw new IOException("Cannot acquire 1 ms audio timer resolution");
        active=true;
    }
    public void Dispose() {if(active){active=false;timeEndPeriod(1);}}
    [DllImport("winmm.dll")] static extern uint timeBeginPeriod(uint period);
    [DllImport("winmm.dll")] static extern uint timeEndPeriod(uint period);
}
