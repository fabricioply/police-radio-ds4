using System.ComponentModel;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
namespace Ds4NativeAudio;
internal sealed class HidWriter:IDisposable {
    [StructLayout(LayoutKind.Sequential)]struct Overlapped {public IntPtr Internal,InternalHigh;public uint Offset,OffsetHigh;public IntPtr Event;}
    readonly SafeFileHandle handle;
    readonly ControllerLease lease;
    readonly IntPtr buffer,overlapped,completion;
    bool pending,disposed;
    internal int Writes{get;private set;}
    internal uint LastTransferred{get;private set;}
    internal HidWriter(NativeDs4 device) {
        lease=new ControllerLease(device.Path);
        try {
            handle=NativeHid.CreateFile(device.Path,0xc0000000,3,IntPtr.Zero,3,0x40000000,IntPtr.Zero);
            if(handle.IsInvalid)throw new Win32Exception(Marshal.GetLastWin32Error(),"Cannot open physical DS4; check HidHide permissions and competing programs");
            completion=CreateEvent(IntPtr.Zero,true,false,null);
            if(completion==IntPtr.Zero)throw new Win32Exception(Marshal.GetLastWin32Error());
            buffer=Marshal.AllocHGlobal(640);overlapped=Marshal.AllocHGlobal(Marshal.SizeOf<Overlapped>());
        } catch {if(overlapped!=IntPtr.Zero)Marshal.FreeHGlobal(overlapped);if(buffer!=IntPtr.Zero)Marshal.FreeHGlobal(buffer);if(completion!=IntPtr.Zero)CloseHandle(completion);handle?.Dispose();lease.Dispose();throw;}
    }
    internal unsafe void Send(byte[] report) {
        ObjectDisposedException.ThrowIf(disposed,this);
        if(pending)throw new IOException("Previous HID write has not drained");
        if(report.Length>640)throw new ArgumentException("Report too large");
        new Span<byte>((void*)buffer,640).Clear();Marshal.Copy(report,0,buffer,report.Length);
        ResetEvent(completion);Marshal.StructureToPtr(new Overlapped{Event=completion},overlapped,false);
        pending=true;
        bool started=WriteFile(handle,buffer,(uint)report.Length,out _,overlapped);
        int error=started?0:Marshal.GetLastWin32Error();
        if(!started&&error!=997){pending=false;throw new Win32Exception(error,"DS4 write rejected");}
        if(!started&&WaitForSingleObject(completion,1000)!=0) {
            CancelIoEx(handle,overlapped);
            if(WaitForSingleObject(completion,2000)==0)pending=false;
            throw new IOException("DS4 HID write timed out");
        }
        if(!GetOverlappedResult(handle,overlapped,out uint count,false)) {
            error=Marshal.GetLastWin32Error();if(error!=996)pending=false;
            throw new Win32Exception(error,"DS4 write completion failed");
        }
        pending=false;LastTransferred=count;
        if(count<report.Length||count>640)throw new IOException("Invalid DS4 HID transfer length");
        Writes++;
    }
    public void Dispose() {
        if(disposed)return;disposed=true;
        if(pending){CancelIoEx(handle,overlapped);if(WaitForSingleObject(completion,2000)!=0){PendingIoRoots.Retain(this);handle.Dispose();Console.Error.WriteLine("Pending I/O buffers and controller lease retained until process exit");return;}pending=false;}
        handle.Dispose();CloseHandle(completion);Marshal.FreeHGlobal(overlapped);Marshal.FreeHGlobal(buffer);lease.Dispose();
    }
    [DllImport("kernel32.dll",SetLastError=true)]static extern bool WriteFile(SafeFileHandle handle,IntPtr buffer,uint count,out uint transferred,IntPtr overlapped);
    [DllImport("kernel32.dll",SetLastError=true)]static extern bool GetOverlappedResult(SafeFileHandle handle,IntPtr overlapped,out uint transferred,bool wait);
    [DllImport("kernel32.dll",SetLastError=true)]static extern bool CancelIoEx(SafeFileHandle handle,IntPtr overlapped);
    [DllImport("kernel32.dll",EntryPoint="CreateEventW",CharSet=CharSet.Unicode,SetLastError=true)]static extern IntPtr CreateEvent(IntPtr security,bool manual,bool initial,string? name);
    [DllImport("kernel32.dll")]static extern bool ResetEvent(IntPtr handle);
    [DllImport("kernel32.dll")]static extern uint WaitForSingleObject(IntPtr handle,uint milliseconds);
    [DllImport("kernel32.dll")]static extern bool CloseHandle(IntPtr handle);
}
