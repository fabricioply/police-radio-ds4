namespace Ds4NativeAudio;
internal sealed class SourcePacketPolicy {
    bool draining;
    internal int NextFrames(int stereoSamples) {
        if(stereoSamples<0||(stereoSamples&1)!=0)throw new ArgumentOutOfRangeException(nameof(stereoSamples));
        // Begin a source batch with four real SBC frames, then drain any
        // two-frame remainder. An empty queue never creates silent packets.
        if(!draining&&stereoSamples>=1024)draining=true;
        if(draining&&stereoSamples>=1024)return 4;
        if(draining&&stereoSamples>=512)return 2;
        draining=false;return 0;
    }
}
