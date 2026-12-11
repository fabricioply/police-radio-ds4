namespace Ds4NativeAudio;
internal enum AudioBackend {Native=1,Ds4Windows=2}
internal static class BackendPolicy {
    internal static AudioBackend Select(bool ds4WindowsRunning)=>ds4WindowsRunning?AudioBackend.Ds4Windows:AudioBackend.Native;
}
