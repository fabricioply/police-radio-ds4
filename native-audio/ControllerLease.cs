using System.Collections.Concurrent;
using System.Security.Cryptography;
using System.Text;
namespace Ds4NativeAudio;
internal sealed class ControllerLease:IDisposable {
    static readonly ConcurrentDictionary<string,byte> localOwners=new();
    readonly string name;
    readonly Mutex mutex;
    bool disposed;
    internal ControllerLease(string path) {
        ArgumentException.ThrowIfNullOrEmpty(path);
        name="Local\\PoliceRadioDS4-physical-"+Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(path.ToUpperInvariant())));
        if(!localOwners.TryAdd(name,0))throw new IOException("Another native audio writer already owns this DS4");
        Mutex? candidate=null;bool owns=false;
        try {
            candidate=new Mutex(false,name);
            try{owns=candidate.WaitOne(0);}catch(AbandonedMutexException){owns=true;}
            if(!owns)throw new IOException("Another native audio process already owns this DS4");
            mutex=candidate;
        } catch {if(owns)candidate?.ReleaseMutex();candidate?.Dispose();localOwners.TryRemove(name,out _);throw;}
    }
    public void Dispose() {
        if(disposed)return;disposed=true;
        mutex.ReleaseMutex();mutex.Dispose();localOwners.TryRemove(name,out _);
    }
}
