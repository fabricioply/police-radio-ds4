namespace Ds4NativeAudio;
internal static class PendingIoRoots {
    static readonly System.Collections.Concurrent.ConcurrentBag<object> owners=new();
    internal static void Retain(object owner)=>owners.Add(owner);
}
