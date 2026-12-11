namespace Ds4NativeAudio;
internal sealed class PcmConverter {
    long inputIndex;
    double outputPosition;
    float previousLeft,previousRight;
    internal void Append(ReadOnlySpan<float> stereo,float gain,Queue<short> output) {
        for(int index=0;index<stereo.Length;index+=2,inputIndex++) {
            float left=Sample(stereo[index],gain),right=Sample(stereo[index+1],gain);
            if(inputIndex==0){previousLeft=left;previousRight=right;}
            while(outputPosition<=inputIndex) {
                double fraction=inputIndex==0?1:outputPosition-(inputIndex-1);
                output.Enqueue((short)Math.Round((previousLeft+(left-previousLeft)*fraction)*32767));
                output.Enqueue((short)Math.Round((previousRight+(right-previousRight)*fraction)*32767));
                outputPosition+=1.5;
            }
            previousLeft=left;previousRight=right;
        }
    }
    static float Sample(float input,float gain)=>float.IsFinite(input)?Math.Clamp(input*gain,-.95f,.95f):0;
}
