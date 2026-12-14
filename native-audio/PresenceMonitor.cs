using System.Diagnostics;
namespace Ds4NativeAudio;
// PnP metadata queries must never stall the audio writer. Publish immutable,
// timestamped results and let the reader retire any stale observation.
internal sealed class PresenceMonitor:IDisposable {
    PresenceSnapshot latest=new(-1,Array.Empty<NativeDs4>(),false);
    readonly Thread thread;
    volatile bool stopping;
    internal PresenceSnapshot Latest=>Volatile.Read(ref latest);
    internal PresenceMonitor(Func<PresenceSnapshot>? probe=null) {
        probe??=Probe;
        thread=new Thread(()=> {
            while(!stopping) {
                long started=Environment.TickCount64;
                PresenceSnapshot result;
                try {result=probe();}
                catch(Exception error){result=new(started,Array.Empty<NativeDs4>(),false,error.Message);}
                Volatile.Write(ref latest,result);
                for(int n=0;n<5&&!stopping;n++)Thread.Sleep(50);
            }
        }){IsBackground=true,Name="DS4 presence monitor"};
        thread.Start();
    }
    static PresenceSnapshot Probe() {
        long started=Environment.TickCount64;
        var peers=Process.GetProcessesByName("DS4Windows");
        bool competing=peers.Length!=0;foreach(var peer in peers)peer.Dispose();
        if(competing)return new(started,Array.Empty<NativeDs4>(),true);
        var bt=NativeHid.Enumerate(out var stats).ToArray();
        return new(started,bt,false,"",stats.UsbDs4);
    }
    public void Dispose(){stopping=true;thread.Join(1000);}
}
