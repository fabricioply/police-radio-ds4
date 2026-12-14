namespace Ds4NativeAudio;
internal enum AudioBackend { Native = 1, Ds4Windows = 2, Usb = 3 }
internal static class BackendPolicy {
    internal static AudioBackend Select(bool ds4WindowsRunning, bool hasBluetoothDs4 = false, bool hasUsbDs4 = false) {
        if (ds4WindowsRunning) return AudioBackend.Ds4Windows;
        if (!hasBluetoothDs4 && hasUsbDs4) return AudioBackend.Usb;
        return AudioBackend.Native;
    }
}
