using System.Buffers.Binary;
namespace Ds4NativeAudio;
internal static class SpeakerProtocol {
    // Match the tested native-touch profile. Zero requests the fastest inbound
    // HID interval on every audio write and needlessly loads the shared BT link.
    internal const byte BluetoothPollRate=4;
    internal static byte[] AudioControl(bool enabled) {
        var packet=new byte[78];packet[0]=0x11;packet[1]=0xc0|BluetoothPollRate;packet[2]=enabled?(byte)0xa0:(byte)0;
        // Audio validity only: leave motors/lightbar/flash ownership to the game.
        packet[3]=0xf0;packet[24]=enabled?(byte)0x4f:(byte)0;
        Finish(packet);return packet;
    }
    internal static byte[] UsbAudioControl(bool enabled) {
        var packet=new byte[32];
        packet[0]=0x05;
        packet[1]=0xf0;
        packet[22]=enabled?(byte)0x4f:(byte)0;
        return packet;
    }
    internal static byte[] AudioPacket(ushort sequence,IReadOnlyList<byte[]> frames) {
        if((frames.Count!=4&&frames.Count!=2)||frames.Any(frame=>frame.Length!=109))throw new ArgumentException("Two or four 109-byte SBC frames required");
        var packet=new byte[frames.Count==4?462:270];packet[0]=frames.Count==4?(byte)0x17:(byte)0x14;packet[1]=0x40|BluetoothPollRate;packet[2]=0xa0;
        BinaryPrimitives.WriteUInt16LittleEndian(packet.AsSpan(3),sequence);packet[5]=2;
        for(int i=0;i<frames.Count;i++)frames[i].CopyTo(packet,6+i*109);
        Finish(packet);return packet;
    }
    static void Finish(byte[] packet)=>BinaryPrimitives.WriteUInt32LittleEndian(packet.AsSpan(packet.Length-4),BluetoothCrc(packet.AsSpan(0,packet.Length-4)));
    internal static uint BluetoothCrc(ReadOnlySpan<byte> packet) {
        uint crc=Update(0xffffffff,0xa2);
        foreach(byte value in packet)crc=Update(crc,value);
        return ~crc;
    }
    static uint Update(uint crc,byte value) {
        crc^=value;for(int bit=0;bit<8;bit++)crc=(crc>>1)^((crc&1)!=0?0xedb88320u:0);return crc;
    }
}
