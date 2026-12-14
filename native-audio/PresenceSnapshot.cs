namespace Ds4NativeAudio;
internal sealed record PresenceSnapshot(long Timestamp,NativeDs4[] Devices,bool Competing,string Error="",int UsbCount=0) {
    internal const long MaxAgeMs=1500;
    internal bool Fresh(long now)=>Timestamp>=0&&now>=Timestamp&&now-Timestamp<=MaxAgeMs;
    internal NativeDs4? Select(long now)=>Fresh(now)&&!Competing&&Error.Length==0&&Devices.Length==1?Devices[0]:null;
    internal string Reason(long now) {
        if(!Fresh(now))return "Waiting for a fresh DS4 connection check";
        if(Competing)return "Close DS4Windows to use native Bluetooth audio";
        if(Error.Length!=0)return "DS4 connection check failed: "+Error;
        if(Devices.Length==0)return UsbCount>0?"DS4 on USB; use auto/usb backend or connect via Bluetooth":"DS4 disconnected; police radio stays in headset";
        return "Multiple DS4 devices; explicit selection required";
    }
}
