using System.IO.MemoryMappedFiles;
using System.Text;
namespace Ds4NativeAudio;
internal unsafe sealed class SharedRadio:IDisposable {
    internal const int Version=4,Slots=64,SlotSize=2112,Telemetry=67648,Size=68416;
    internal static readonly Dictionary<string,int> Layout=new(){
        ["version"]=Version,["size"]=Size,["slots"]=Slots,["slotSize"]=SlotSize,["telemetry"]=Telemetry,
        ["volume"]=Telemetry,["workerPid"]=Telemetry+4,["state"]=Telemetry+8,["hresult"]=Telemetry+12,
        ["peak"]=Telemetry+16,["padding"]=Telemetry+20,["played"]=Telemetry+24,["consumed"]=Telemetry+32,
        ["dropped"]=Telemetry+40,["waits"]=Telemetry+48,["endpointName"]=Telemetry+56,["errorText"]=Telemetry+312,
        ["detectionCode"]=Telemetry+504,["controllerSlot"]=Telemetry+508,["transport"]=Telemetry+512,["detectionReason"]=Telemetry+516,
        ["controllerSpeaker"]=Telemetry+708,["workerEpoch"]=Telemetry+712,["backendMode"]=Telemetry+720};
    readonly MemoryMappedFile mapping;
    readonly MemoryMappedViewAccessor view;
    byte* memory;
    long convertedDropRemainder;
    internal readonly long ExpectedGeneration;
    internal readonly long ExpectedWorkerEpoch;
    internal SharedRadio(int pid,long generation,long epoch=-1) {
        mapping=MemoryMappedFile.OpenExisting($"Local\\PoliceRadioDS4-v{Version}-{pid}",MemoryMappedFileRights.ReadWrite);
        try {
            view=mapping.CreateViewAccessor(0,Size,MemoryMappedFileAccess.ReadWrite);
            byte* pointer=null;view.SafeMemoryMappedViewHandle.AcquirePointer(ref pointer);memory=pointer+view.PointerOffset;
            if(Read32(0)!=0x34524450||Read32(4)!=Version||Read32(32)!=1)throw new IOException("Radio plugin unavailable or incompatible");
            ExpectedGeneration=generation!=0?generation:Read64(48);
            ExpectedWorkerEpoch=epoch<0?Read64(Layout["workerEpoch"]):epoch;
            if(ExpectedGeneration!=Read64(48))throw new IOException("Pending helper belongs to an old plugin generation");
        } catch {if(memory!=null){view!.SafeMemoryMappedViewHandle.ReleasePointer();memory=null;}view?.Dispose();mapping.Dispose();throw;}
    }
    internal int Read32(int offset)=>Volatile.Read(ref *(int*)(memory+offset));
    internal long Read64(int offset)=>Interlocked.Read(ref *(long*)(memory+offset));
    internal void Write32(int offset,int value)=>Interlocked.Exchange(ref *(int*)(memory+offset),value);
    internal void Write64(int offset,long value)=>Interlocked.Exchange(ref *(long*)(memory+offset),value);
    internal void Add64(int offset,long value)=>Interlocked.Add(ref *(long*)(memory+offset),value);
    internal void RecordConvertedDrops(int frames) {
        long units=convertedDropRemainder+(long)frames*3;
        long blocks=units/512;convertedDropRemainder=units%512;
        if(blocks>0)Add64(Layout["dropped"],blocks);
    }
    internal void Text(int offset,int length,string value) {
        var target=new Span<byte>(memory+offset,length);target.Clear();
        byte[] text=Encoding.UTF8.GetBytes(value);text.AsSpan(0,Math.Min(text.Length,length-1)).CopyTo(target);Thread.MemoryBarrier();
    }
    internal bool Current=>Read32(32)==1&&Read64(48)==ExpectedGeneration;
    internal bool WorkerCurrent=>Current&&Read64(Layout["workerEpoch"])==ExpectedWorkerEpoch;
    internal bool Stopped=>Read64(56)!=0;
    internal bool SpeakerEnabled=>Read32(Layout["controllerSpeaker"])==1;
    internal void Stop(){Write64(56,1);Disarm();}
    internal void Disarm(){Write32(12,0);Write32(8,0);}
    internal bool Arm(bool mirror) {
        if(!WorkerCurrent||Stopped||!SpeakerEnabled)return false;
        Write32(36,mirror?0:1);Write64(16,Environment.TickCount64);Write32(8,1);Write32(12,1);
        if(!WorkerCurrent||Stopped||!SpeakerEnabled){Disarm();return false;}return true;
    }
    internal bool ReadBlock(ref long next,float[] destination) {
        long written=Read64(24);if(written<=next)return false;
        if(written-next>32){long skipped=written-next-32;next=written-32;Add64(Layout["dropped"],skipped);}
        int slot=Slots+(int)(next%32)*SlotSize;long sequence=(next+1)*2;
        if(Read64(slot)!=sequence)return false;
        new ReadOnlySpan<float>(memory+slot+8,512).CopyTo(destination);
        Thread.MemoryBarrier();if(Read64(slot)!=sequence)return false;
        next++;return true;
    }
    public void Dispose() {
        if(memory!=null){view.SafeMemoryMappedViewHandle.ReleasePointer();memory=null;}
        view.Dispose();mapping.Dispose();
    }
}
