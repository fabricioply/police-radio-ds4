namespace Ds4NativeAudio;
internal static class AudioBacklog {
    internal const int MaxFrames=2048;
    internal static int Trim(Queue<short> pcm) {
        if((pcm.Count&1)!=0)throw new ArgumentException("Incomplete stereo PCM frame");
        int discarded=Math.Max(0,pcm.Count/2-MaxFrames);
        for(int i=0;i<discarded;i++){pcm.Dequeue();pcm.Dequeue();}
        return discarded;
    }
}
