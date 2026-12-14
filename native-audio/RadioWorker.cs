using System.Diagnostics;
using SBC;
namespace Ds4NativeAudio;
internal static class RadioWorker {
    internal static int Run(int pid,long generation,bool automatic,bool mirror,bool stop,int volume,long epoch=-1) {
        if(stop){using var command=new SharedRadio(pid,generation);command.Stop();return 0;}
        using var owner=new Mutex(false,$"Local\\PoliceRadioDS4-v{SharedRadio.Version}-{pid}-receiver");
        bool acquired=false;
        try {
            try{acquired=owner.WaitOne(5000);}catch(AbandonedMutexException){acquired=true;}
            if(!acquired)throw new IOException("A receiver already owns this game");
            using var radio=new SharedRadio(pid,generation,epoch);
            using var game=Process.GetProcessById(pid);
            using var presence=new PresenceMonitor();
            if(!automatic){radio.Write64(56,0);radio.Write32(SharedRadio.Layout["volume"],volume);}
            ConsoleCancelEventHandler cancel=(_,args)=>{args.Cancel=true;radio.Stop();};Console.CancelKeyPress+=cancel;
            try {
                radio.Write32(SharedRadio.Layout["workerPid"],Environment.ProcessId);
                radio.Write32(SharedRadio.Layout["detectionCode"],100);
                radio.Write32(SharedRadio.Layout["transport"],1);
                radio.Text(SharedRadio.Layout["endpointName"],256,"Physical Bluetooth DS4 (native)");
                string previous="";
                while(radio.WorkerCurrent&&!radio.Stopped&&!game.HasExited) {
                    try {
                        if(!radio.SpeakerEnabled){Waiting("Controller speaker disabled in Home menu",state:7);Thread.Sleep(100);continue;}
                        var observed=presence.Latest;
                        var device=observed.Select(Environment.TickCount64);
                        if(device is null){Waiting(observed.Reason(Environment.TickCount64),observed.Devices.Length>1);Thread.Sleep(100);continue;}
                        radio.Write32(SharedRadio.Layout["controllerSlot"],1);
                        Play(radio,game,device,mirror,presence);
                    } catch(Exception error) {
                        radio.Disarm();radio.Write32(SharedRadio.Layout["state"],3);
                        int code=error is System.ComponentModel.Win32Exception win32?unchecked((int)(0x80070000u|(uint)win32.NativeErrorCode)):error.HResult;
                        radio.Write32(SharedRadio.Layout["hresult"],code);radio.Text(SharedRadio.Layout["errorText"],192,error.Message);
                        Console.Error.WriteLine("NATIVE ERROR: "+error.Message);Thread.Sleep(500);
                    }
                }
                radio.Disarm();radio.Write32(SharedRadio.Layout["state"],4);return 0;
                void Waiting(string message,bool ambiguous=false,int state=0) {
                    radio.Disarm();radio.Write32(SharedRadio.Layout["state"],state!=0?state:ambiguous?6:5);
                    radio.Write32(SharedRadio.Layout["peak"],0);radio.Write32(SharedRadio.Layout["padding"],0);
                    radio.Write32(SharedRadio.Layout["controllerSlot"],0);
                    radio.Text(SharedRadio.Layout["detectionReason"],192,message);
                    if(message!=previous){Console.WriteLine("NATIVE: "+message);previous=message;}
                }
            } finally {radio.Disarm();Console.CancelKeyPress-=cancel;}
        } finally {if(acquired)owner.ReleaseMutex();}
    }
    static void Play(SharedRadio radio,Process game,NativeDs4 device,bool mirror,PresenceMonitor presence) {
        using var writer=new HidWriter(device);
        using var timerResolution=new AudioTimerResolution();
        var encoder=new DualShock4SbcEncoder();var left=new short[128];var right=new short[128];
        var encoded=Enumerable.Range(0,4).Select(_=>new byte[109]).ToArray();
        var encodedSmall=encoded.Take(2).ToArray();var sourcePolicy=new SourcePacketPolicy();
        var block=new float[512];var pcm=new Queue<short>();var converter=new PcmConverter();
        ushort sequence=0;long next=radio.Read64(24),blocks=0;
        radio.Write32(SharedRadio.Layout["state"],1);
        radio.Write32(SharedRadio.Layout["hresult"],0);radio.Text(SharedRadio.Layout["errorText"],192,"");
        radio.Text(SharedRadio.Layout["detectionReason"],192,"Physical DS4 Bluetooth; source-reference SBC32k; no DS4Windows");
        try {
            writer.Send(SpeakerProtocol.AudioControl(true));
            if(!StringComparer.OrdinalIgnoreCase.Equals(presence.Latest.Select(Environment.TickCount64)?.Path,device.Path)||!radio.Arm(mirror))return;
            radio.Write32(SharedRadio.Layout["state"],2);
            Console.WriteLine($"READY: native Bluetooth DS4, transport=source-reference, mode={(mirror?"mirror":"exclusive")}, PID={Environment.ProcessId}, DS4Windows absent.");
            var clock=Stopwatch.StartNew();
            double lastSend=0,maxGap=0,maxWrite=0,reportAt=5000;long packets=0,twoFramePackets=0,windowBlocks=0;
            while(radio.WorkerCurrent&&!radio.Stopped&&radio.SpeakerEnabled&&!game.HasExited&&radio.Read32(8)==1) {
                var observed=presence.Latest;
                var connected=observed.Select(Environment.TickCount64);
                if(connected is null||!StringComparer.OrdinalIgnoreCase.Equals(connected.Path,device.Path)) {
                    radio.Text(SharedRadio.Layout["detectionReason"],192,observed.Reason(Environment.TickCount64));
                    break;
                }
                radio.Write64(16,Environment.TickCount64);
                float gain=Math.Clamp(radio.Read32(SharedRadio.Layout["volume"]),0,100)/100f;
                while(radio.ReadBlock(ref next,block)){converter.Append(block,gain,pcm);blocks++;}
                radio.RecordConvertedDrops(AudioBacklog.Trim(pcm));
                radio.Write64(SharedRadio.Layout["played"],blocks);radio.Write64(SharedRadio.Layout["consumed"],next);
                int reportFrames=sourcePolicy.NextFrames(pcm.Count);
                if(reportFrames==0){
                    radio.Add64(SharedRadio.Layout["waits"],1);
                    radio.Write32(SharedRadio.Layout["peak"],0);radio.Write32(SharedRadio.Layout["padding"],pcm.Count/2);
                    Thread.Sleep(1);continue;
                }
                float peak=0;
                for(int frame=0;frame<reportFrames;frame++) {
                    for(int sample=0;sample<128;sample++) {
                        left[sample]=pcm.Dequeue();right[sample]=pcm.Dequeue();
                        peak=Math.Max(peak,Math.Max(Math.Abs((int)left[sample]),Math.Abs((int)right[sample]))/32767f);
                    }
                    if(!encoder.Encode(left,right,encoded[frame]))throw new IOException("SBC encoding failed");
                }
                double sendAt=clock.Elapsed.TotalMilliseconds;
                if(packets>0)maxGap=Math.Max(maxGap,sendAt-lastSend);
                lastSend=sendAt;
                writer.Send(SpeakerProtocol.AudioPacket(sequence,reportFrames==4?encoded:encodedSmall));sequence=unchecked((ushort)(sequence+reportFrames));
                maxWrite=Math.Max(maxWrite,clock.Elapsed.TotalMilliseconds-sendAt);packets++;
                if(reportFrames==2)twoFramePackets++;
                if(clock.Elapsed.TotalMilliseconds>=reportAt) {
                    Console.WriteLine(FormattableString.Invariant($"TIMING: transport=source-reference, blocks={blocks-windowBlocks}, packets={packets}, twoFramePackets={twoFramePackets}, maxGapMs={maxGap:F2}, maxWriteMs={maxWrite:F2}, queuedFrames={pcm.Count/2}"));
                    windowBlocks=blocks;packets=twoFramePackets=0;maxGap=maxWrite=0;reportAt=clock.Elapsed.TotalMilliseconds+5000;
                }
                radio.Write32(SharedRadio.Layout["peak"],(int)(peak*1000));radio.Write32(SharedRadio.Layout["padding"],pcm.Count/2);
            }
        } finally {
            radio.Disarm();
            try{writer.Send(SpeakerProtocol.AudioControl(false));}catch(Exception error){Console.Error.WriteLine("Speaker disable: "+error.Message);}
            Console.WriteLine($"STOPPED: native blocks={blocks}, writes={writer.Writes}; original radio restored.");
        }
    }
}
