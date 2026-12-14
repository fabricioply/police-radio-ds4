using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;
namespace Ds4NativeAudio;
internal enum HidTransport { Bluetooth = 1, Usb = 2 }
internal sealed record NativeDs4(string Path, int InputLength, int OutputLength, HidTransport Transport = HidTransport.Bluetooth);
internal sealed class ProbeStats {
    public int Interfaces { get; set; }
    public int DetailsFailed { get; set; }
    public int MetadataFailed { get; set; }
    public int SonyDs4 { get; set; }
    public int UsbDs4 { get; set; }
    public int AncestryRejected { get; set; }
    public int CapsRejected { get; set; }
    public string LastSonyCaps { get; set; } = "";
    public int AttributeFailures { get; set; }
    public Dictionary<string, int> Models { get; } = new();
}
internal static class NativeHid {
    [StructLayout(LayoutKind.Sequential)] internal struct InterfaceData { public int Size; public Guid ClassGuid; public uint Flags; public IntPtr Reserved; }
    [StructLayout(LayoutKind.Sequential)] internal struct DeviceData { public int Size; public Guid ClassGuid; public uint Node; public IntPtr Reserved; }
    [StructLayout(LayoutKind.Sequential)] internal struct Attributes { public int Size; public ushort Vendor, Product, Version; }
    [StructLayout(LayoutKind.Sequential)] internal struct Caps {
        public ushort Usage, UsagePage, Input, Output, Feature;
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 17)] public ushort[] Reserved;
        public ushort LinkNodes, InputButtons, InputValues, InputIndices, OutputButtons, OutputValues, OutputIndices, FeatureButtons, FeatureValues, FeatureIndices;
    }
    internal static List<NativeDs4> Enumerate() => Enumerate(out _);
    internal static List<NativeDs4> Enumerate(out ProbeStats stats) => EnumerateByTransport(HidTransport.Bluetooth, out stats);
    internal static List<NativeDs4> EnumerateUsb() => EnumerateByTransport(HidTransport.Usb, out _);

    static List<NativeDs4> EnumerateByTransport(HidTransport targetTransport, out ProbeStats stats) {
        stats = new ProbeStats();
        HidD_GetHidGuid(out var guid);
        IntPtr devices = SetupDiGetClassDevs(ref guid, null, IntPtr.Zero, 0x12);
        if (devices == new IntPtr(-1)) throw new Win32Exception(Marshal.GetLastWin32Error());
        var found = new List<NativeDs4>();
        try {
            for (uint index = 0; index < 1024; index++) {
                var item = new InterfaceData { Size = Marshal.SizeOf<InterfaceData>() };
                if (!SetupDiEnumDeviceInterfaces(devices, IntPtr.Zero, ref guid, index, ref item)) {
                    int error = Marshal.GetLastWin32Error(); if (error == 259) break; throw new Win32Exception(error);
                }
                SetupDiGetDeviceInterfaceDetail(devices, ref item, IntPtr.Zero, 0, out uint required, IntPtr.Zero);
                stats.Interfaces++;
                if (required < 8 || required > 65536) continue;
                IntPtr detail = Marshal.AllocHGlobal((int)required);
                try {
                    Marshal.WriteInt32(detail, IntPtr.Size == 8 ? 8 : 6);
                    var info = new DeviceData { Size = Marshal.SizeOf<DeviceData>() };
                    if (!SetupDiGetDeviceInterfaceDetailInfo(devices, ref item, detail, required, out _, ref info)) { stats.DetailsFailed++; continue; }
                    string? path = Marshal.PtrToStringUni(IntPtr.Add(detail, 4)); if (path is null) continue;
                    using var metadata = CreateFile(path, 0, 3, IntPtr.Zero, 3, 0, IntPtr.Zero);
                    if (metadata.IsInvalid) { stats.MetadataFailed++; continue; }
                    var attributes = new Attributes { Size = Marshal.SizeOf<Attributes>() };
                    if (!HidD_GetAttributes(metadata, ref attributes)) { stats.AttributeFailures++; continue; }
                    string model = $"{attributes.Vendor:X4}:{attributes.Product:X4}";
                    stats.Models[model] = stats.Models.GetValueOrDefault(model) + 1;
                    if (attributes.Vendor != 0x054c || attributes.Product != 0x09cc) continue;
                    stats.SonyDs4++;
                    bool isBt = PhysicalBluetooth(info.Node);
                    bool isUsb = !isBt && PhysicalUsb(info.Node);
                    if (isUsb) stats.UsbDs4++;
                    bool matchesTransport = targetTransport == HidTransport.Bluetooth ? isBt : isUsb;
                    if (!matchesTransport) { stats.AncestryRejected++; continue; }
                    if (!HidD_GetPreparsedData(metadata, out IntPtr preparsed)) continue;
                    try {
                        int status = HidP_GetCaps(preparsed, out var caps);
                        stats.LastSonyCaps = $"status={status:X},page={caps.UsagePage},usage={caps.Usage},in={caps.Input},out={caps.Output}";
                        bool validCaps = targetTransport == HidTransport.Bluetooth
                            ? (caps.Output >= 462 && caps.Output <= 640)
                            : (caps.Output >= 32 && caps.Output <= 64);
                        if (status != 0x110000 || caps.UsagePage != 1 || caps.Usage != 5 || !validCaps) { stats.CapsRejected++; continue; }
                        found.Add(new NativeDs4(path, caps.Input, caps.Output, targetTransport));
                    } finally { HidD_FreePreparsedData(preparsed); }
                } finally { Marshal.FreeHGlobal(detail); }
            }
        } finally { SetupDiDestroyDeviceInfoList(devices); }
        return found.DistinctBy(device => device.Path, StringComparer.OrdinalIgnoreCase).ToList();
    }

    static bool PhysicalBluetooth(uint node) {
        bool bluetooth = false;
        for (int depth = 0; depth < 24; depth++) {
            var id = new StringBuilder(4096);
            if (CM_Get_Device_ID(node, id, id.Capacity, 0) != 0) return false;
            string value = id.ToString().ToUpperInvariant();
            if (value.Contains("USBIP_WIN2") || value.StartsWith("ROOT\\VIGEM") || value.StartsWith("ROOT\\VIRTUAL") || value.StartsWith("ROOT\\VIIPER")) return false;
            bluetooth |= value.StartsWith("BTHENUM\\") || value.StartsWith("BTHLEDEVICE\\");
            if (value == "HTREE\\ROOT\\0") return bluetooth;
            if (CM_Get_Parent(out uint parent, node, 0) != 0) return false;
            node = parent;
        }
        return false;
    }

    static bool PhysicalUsb(uint node) {
        bool usbDs4 = false;
        for (int depth = 0; depth < 24; depth++) {
            var id = new StringBuilder(4096);
            if (CM_Get_Device_ID(node, id, id.Capacity, 0) != 0) return false;
            string value = id.ToString().ToUpperInvariant();
            if (value.Contains("USBIP_WIN2") || value.StartsWith("ROOT\\VIGEM") || value.StartsWith("ROOT\\VIRTUAL") ||
                value.StartsWith("ROOT\\VIIPER") || value.StartsWith("BTHENUM\\") || value.StartsWith("BTHLEDEVICE\\")) return false;
            if (value.StartsWith("USB\\") && value.Contains("VID_054C") && value.Contains("PID_09CC")) usbDs4 = true;
            if (value == "HTREE\\ROOT\\0") return usbDs4;
            if (CM_Get_Parent(out uint parent, node, 0) != 0) return false;
            node = parent;
        }
        return false;
    }

    [DllImport("hid.dll")] static extern void HidD_GetHidGuid(out Guid guid);
    [DllImport("hid.dll", SetLastError = true)] [return: MarshalAs(UnmanagedType.U1)] static extern bool HidD_GetAttributes(SafeFileHandle device, ref Attributes attributes);
    [DllImport("hid.dll", SetLastError = true)] [return: MarshalAs(UnmanagedType.U1)] static extern bool HidD_GetPreparsedData(SafeFileHandle device, out IntPtr data);
    [DllImport("hid.dll")] [return: MarshalAs(UnmanagedType.U1)] static extern bool HidD_FreePreparsedData(IntPtr data);
    [DllImport("hid.dll")] static extern int HidP_GetCaps(IntPtr data, out Caps caps);
    [DllImport("setupapi.dll", EntryPoint = "SetupDiGetClassDevsW", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr SetupDiGetClassDevs(ref Guid guid, string? enumerator, IntPtr owner, uint flags);
    [DllImport("setupapi.dll", SetLastError = true)] static extern bool SetupDiEnumDeviceInterfaces(IntPtr devices, IntPtr info, ref Guid guid, uint index, ref InterfaceData data);
    [DllImport("setupapi.dll", EntryPoint = "SetupDiGetDeviceInterfaceDetailW", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetupDiGetDeviceInterfaceDetail(IntPtr devices, ref InterfaceData data, IntPtr detail, uint size, out uint required, IntPtr info);
    [DllImport("setupapi.dll", EntryPoint = "SetupDiGetDeviceInterfaceDetailW", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetupDiGetDeviceInterfaceDetailInfo(IntPtr devices, ref InterfaceData data, IntPtr detail, uint size, out uint required, ref DeviceData info);
    [DllImport("setupapi.dll")] static extern bool SetupDiDestroyDeviceInfoList(IntPtr devices);
    [DllImport("cfgmgr32.dll", EntryPoint = "CM_Get_Device_IDW", CharSet = CharSet.Unicode)] static extern int CM_Get_Device_ID(uint node, StringBuilder id, int length, uint flags);
    [DllImport("cfgmgr32.dll")] static extern int CM_Get_Parent(out uint parent, uint node, uint flags);
    [DllImport("kernel32.dll", EntryPoint = "CreateFileW", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern SafeFileHandle CreateFile(string path, uint access, uint share, IntPtr security, uint creation, uint flags, IntPtr template);
}
