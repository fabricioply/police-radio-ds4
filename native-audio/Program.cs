using System.Buffers.Binary;
using SBC;
using System.Diagnostics;
using System.Text.Json;
using System.IO.MemoryMappedFiles;
namespace Ds4NativeAudio;
internal static class Program {
    static int Main(string[] args) {
        try {
            if(args.SequenceEqual(new[]{"--self-test"}))return SelfTests();
            if(args.SequenceEqual(new[]{"--backend-child-fail-fixture"}))return 1;
            if(args.Length==2&&args[0]=="--lease-check") {using var check=new ControllerLease(args[1]);return 0;}
            if(args.Length==4&&args[0]=="--backend-child-fixture") {
                int fixturePid=int.Parse(args[1]);
                using var fixtureOwner=new Mutex(true,$"Local\\PoliceRadioDS4-v{SharedRadio.Version}-{fixturePid}-receiver",out bool fixtureCreated);
                if(!fixtureCreated)throw new IOException("Overlapping backend fixture workers");
                try {
                    using var fixtureRadio=new SharedRadio(fixturePid,long.Parse(args[2]),long.Parse(args[3]));
                    fixtureRadio.Write32(SharedRadio.Layout["workerPid"],Environment.ProcessId);
                    fixtureRadio.Arm(false);
                    while(fixtureRadio.WorkerCurrent&&!fixtureRadio.Stopped)Thread.Sleep(5);
                    fixtureRadio.Disarm();return 0;
                }finally{fixtureOwner.ReleaseMutex();}
            }
            if(args.Length==2&&args[0]=="--verify-abi") {
                using var layout=JsonDocument.Parse(File.ReadAllText(args[1]));
                foreach(var field in SharedRadio.Layout)if(layout.RootElement.GetProperty(field.Key).GetInt32()!=field.Value)throw new IOException("C++/C# IPC layout mismatch: "+field.Key);
                Console.WriteLine("PASS C++/C# IPC version, size and all shared field offsets");return 0;
            }
            if(args.SequenceEqual(new[]{"--probe"})) {
                var btDevices=NativeHid.Enumerate(out var stats);
                var usbDevices=NativeHid.EnumerateUsb();
                using var buffer=new MemoryStream();
                using(var writer=new Utf8JsonWriter(buffer,new JsonWriterOptions{Indented=true})) {
                    writer.WriteStartObject();
                    writer.WriteString("backend","native-hid");
                    writer.WriteNumber("bluetoothCount",btDevices.Count);
                    writer.WriteNumber("usbCount",usbDevices.Count);
                    writer.WriteStartObject("diagnostics");
                    writer.WriteNumber("interfaces",stats.Interfaces);
                    writer.WriteNumber("sonyDs4",stats.SonyDs4);
                    writer.WriteNumber("usbDs4",stats.UsbDs4);
                    writer.WriteNumber("ancestryRejected",stats.AncestryRejected);
                    writer.WriteNumber("capsRejected",stats.CapsRejected);
                    writer.WriteString("lastSonyCaps",stats.LastSonyCaps);
                    writer.WriteEndObject();
                    writer.WriteStartArray("devices");
                    int idx=0;
                    foreach(var device in btDevices) {
                        writer.WriteStartObject();
                        writer.WriteNumber("index",idx++);
                        writer.WriteString("model","Sony DS4 v2");
                        writer.WriteString("transport","Bluetooth");
                        writer.WriteNumber("inputBytes",device.InputLength);
                        writer.WriteNumber("outputBytes",device.OutputLength);
                        writer.WriteEndObject();
                    }
                    foreach(var device in usbDevices) {
                        writer.WriteStartObject();
                        writer.WriteNumber("index",idx++);
                        writer.WriteString("model","Sony DS4 v2");
                        writer.WriteString("transport","USB");
                        writer.WriteNumber("inputBytes",device.InputLength);
                        writer.WriteNumber("outputBytes",device.OutputLength);
                        writer.WriteEndObject();
                    }
                    writer.WriteEndArray();
                    writer.WriteEndObject();
                }
                Console.WriteLine(System.Text.Encoding.UTF8.GetString(buffer.ToArray()));
                return 0;
            }
            if(args.SequenceEqual(new[]{"--tone"}))return Tone();
            if(args.Contains("--pid")) {
                int pid=0,slot=0;long generation=0,epoch=-1;bool automatic=false,mirror=false,stop=false,autoBackend=false;float gain=.5f;
                for(int i=0;i<args.Length;i++)switch(args[i]) {
                    case "--pid":pid=int.Parse(args[++i]);break;
                    case "--expected-generation":generation=long.Parse(args[++i]);break;
                    case "--automatic":automatic=true;break;
                    case "--auto-backend":autoBackend=true;break;
                    case "--worker-epoch":epoch=long.Parse(args[++i]);break;
                    case "--controller-slot":slot=int.Parse(args[++i]);break;
                    case "--mirror":mirror=true;break;
                    case "--stop":stop=true;break;
                    case "--gain":gain=float.Parse(args[++i],System.Globalization.CultureInfo.InvariantCulture);break;
                    default:throw new ArgumentException("Unknown or incomplete argument: "+args[i]);
                }
                if(pid<=0||generation<0||epoch< -1||slot<0||slot>8||!float.IsFinite(gain)||gain<0||gain>1)throw new ArgumentException("Invalid game PID, generation or gain");
                if(autoBackend&&!stop)return BackendSupervisor.Run(pid,generation,automatic,mirror,(int)Math.Round(gain*100),slot);
                return RadioWorker.Run(pid,generation,automatic,mirror,stop,(int)Math.Round(gain*100),epoch);
            }
            Console.WriteLine("ds4-native-audio --probe | --tone | --self-test | --verify-abi <layout.json> | --pid N [--automatic] [--mirror] [--stop]");return 2;
        } catch(Exception error){Console.Error.WriteLine(error.Message);return 1;}
    }
    static int Tone() {
        var competitors=Process.GetProcessesByName("DS4Windows");
        bool occupied=competitors.Length!=0;foreach(var process in competitors)process.Dispose();
        if(occupied)throw new InvalidOperationException("Exit DS4Windows before the native speaker test; no competing Bluetooth writers allowed");
        var devices=NativeHid.Enumerate();
        if(devices.Count!=1)throw new InvalidOperationException($"Expected one accessible physical Bluetooth DS4, found {devices.Count}; check connection and HidHide");
        using var writer=new HidWriter(devices[0]);
        using var timerResolution=new AudioTimerResolution();
        var encoder=new DualShock4SbcEncoder();var left=new short[128];var right=new short[128];
        var frames=Enumerable.Range(0,4).Select(_=>new byte[109]).ToArray();
        writer.Send(SpeakerProtocol.AudioControl(true));
        var clock=Stopwatch.StartNew();long sample=0;ushort sequence=0;
        try {
            // 80ms silence, 512ms tone at10%, 64ms tail. Only the DS4 HID handle is written.
            for(int batch=0;batch<41;batch++) {
                for(int frame=0;frame<4;frame++) {
                    for(int n=0;n<128;n++,sample++) {
                        short value=batch>=5&&batch<37?(short)(Math.Sin(2*Math.PI*440*sample/32000)*32767*.10): (short)0;
                        left[n]=right[n]=value;
                    }
                    if(!encoder.Encode(left,right,frames[frame]))throw new IOException("SBC encode failed");
                }
                writer.Send(SpeakerProtocol.AudioPacket(sequence,frames));sequence=unchecked((ushort)(sequence+4));
                double due=(batch+1)*16;
                while(clock.Elapsed.TotalMilliseconds<due){if(due-clock.Elapsed.TotalMilliseconds>2)Thread.Sleep(1);else Thread.SpinWait(100);}
            }
            Console.WriteLine($"NATIVE TONE SENT: {writer.Writes} writes; last transfer {writer.LastTransferred} bytes; DS4Windows absent.");
            return 0;
        } finally {try{writer.Send(SpeakerProtocol.AudioControl(false));}catch(Exception error){Console.Error.WriteLine("Speaker disable: "+error.Message);}}
    }
    static int SelfTests() {
        int failed=0;
        void Check(bool good,string name){Console.WriteLine((good?"PASS ":"FAIL ")+name);if(!good)failed++;}
        var encoder=new DualShock4SbcEncoder();
        Check(SpeakerProtocol.BluetoothCrc(System.Text.Encoding.ASCII.GetBytes("123456789"))==0x63da9f12,"crc_matches_independent_zlib_golden_vector");
        var silence=new byte[109];
        Check(encoder.Encode(new short[128],new short[128],silence)&&silence[0]==0x9c&&silence[1]==0x7f&&silence[2]==48,"sbc_format_32k_joint_stereo_bitpool48");
        var control=SpeakerProtocol.AudioControl(true);
        Check(control.Length==78&&control[0]==0x11&&control[2]==0xa0&&control[24]==0x4f,"audio_control_enables_speaker_with_scaled_volume");
        Check((control[3]&0x07)==0,"audio_control_does_not_claim_rumble_or_lightbar");
        Check((control[1]&0x1f)==4,"audio_control_preserves_working_bluetooth_input_interval");
        Check(BinaryPrimitives.ReadUInt32LittleEndian(control.AsSpan(74))==SpeakerProtocol.BluetoothCrc(control.AsSpan(0,74))&&control.Skip(74).Any(b=>b!=0),"control_crc_matches");
        var frames=new[]{silence,silence,silence,silence};
        var audio=SpeakerProtocol.AudioPacket(0x1234,frames);
        Check(audio.Length==462&&audio[0]==0x17&&audio[1]==0x44&&audio[2]==0xa0&&audio[3]==0x34&&audio[4]==0x12&&audio[5]==2,"large_report_header_sequence_and_speaker_target");
        Check(audio.AsSpan(6,109).SequenceEqual(silence)&&audio.AsSpan(333,109).SequenceEqual(silence),"four_sbc_frames_carried_in_order");
        Check(BinaryPrimitives.ReadUInt32LittleEndian(audio.AsSpan(458))==SpeakerProtocol.BluetoothCrc(audio.AsSpan(0,458))&&audio.Skip(458).Any(b=>b!=0),"audio_crc_matches");
        bool smallValid=false;
        try {
            var small=SpeakerProtocol.AudioPacket(0x1238,new[]{silence,silence});
            smallValid=small.Length==270&&small[0]==0x14&&small[3]==0x38&&small.AsSpan(6,109).SequenceEqual(silence)&&
                BinaryPrimitives.ReadUInt32LittleEndian(small.AsSpan(266))==SpeakerProtocol.BluetoothCrc(small.AsSpan(0,266));
        }catch(ArgumentException){}
        Check(smallValid,"reference_two_frame_remainder_has_correct_report_id_length_sequence_and_crc");
        var sourcePolicy=new SourcePacketPolicy();
        Check(sourcePolicy.NextFrames(0)==0&&sourcePolicy.NextFrames(768)==0,
            "source_clock_waits_for_four_real_sbc_frames_without_padding");
        Check(sourcePolicy.NextFrames(1536)==4&&sourcePolicy.NextFrames(512)==2&&sourcePolicy.NextFrames(0)==0,
            "source_clock_drains_four_frames_then_two_frame_remainder");
        Check(sourcePolicy.NextFrames(512)==0&&sourcePolicy.NextFrames(1024)==4&&sourcePolicy.NextFrames(256)==0,
            "source_clock_rearms_after_short_tail_without_emitting_silence");
        bool rejected=false;try{SpeakerProtocol.AudioPacket(0,new[]{new byte[10]});}catch(ArgumentException){rejected=true;}
        Check(rejected,"malformed_sbc_frames_rejected");
        var disabled=SpeakerProtocol.AudioControl(false);
        Check(disabled[2]==0&&disabled[24]==0,"disable_returns_audio_plane_to_off");
        var converter=new PcmConverter();var pcm=new Queue<short>();
        var second=new float[48000*2];Array.Fill(second,.25f);converter.Append(second,1,pcm);
        Check(pcm.Count==32000*2&&pcm.All(value=>value==(short)Math.Round(.25*32767)),"48_to_32k_resampling_preserves_count_and_constant_signal");
        var chunked=new PcmConverter();var split=new Queue<short>();
        for(int start=0;start<second.Length;start+=512)chunked.Append(second.AsSpan(start,Math.Min(512,second.Length-start)),1,split);
        Check(pcm.SequenceEqual(split),"resampling_preserves_phase_across_game_block_boundaries");
        var delayed=new Queue<short>();for(short n=0;n<6000;n++){delayed.Enqueue(n);delayed.Enqueue((short)-n);}
        int trimmed=AudioBacklog.Trim(delayed);
        Check(trimmed==6000-AudioBacklog.MaxFrames&&delayed.Count==AudioBacklog.MaxFrames*2&&delayed.Dequeue()==trimmed&&delayed.Dequeue()==-trimmed,"slow_hid_writer_discards_oldest_complete_stereo_frames");
        var slow=new Queue<short>();for(int tick=0;tick<1000;tick++){for(int n=0;n<768*2;n++)slow.Enqueue(1);AudioBacklog.Trim(slow);for(int n=0;n<512*2&&slow.Count>0;n++)slow.Dequeue();}
        Check(slow.Count<=AudioBacklog.MaxFrames*2,"repeated_writer_stalls_cannot_grow_pcm_backlog");
        string leaseKey="fixture-device-"+Environment.ProcessId;
        using(var first=new ControllerLease(leaseKey)) {
            bool competing=false;try{using var secondLease=new ControllerLease(leaseKey.ToUpperInvariant());}catch(IOException){competing=true;}
            Check(competing,"one_native_audio_owner_per_physical_controller");
            var processInfo=new ProcessStartInfo(Environment.ProcessPath!){UseShellExecute=false,CreateNoWindow=true,RedirectStandardError=true,RedirectStandardOutput=true};
            processInfo.ArgumentList.Add("--lease-check");processInfo.ArgumentList.Add(leaseKey);
            using(var peer=Process.Start(processInfo)!) {
                bool exited=peer.WaitForExit(10000);if(!exited)peer.Kill();
                Check(exited&&peer.ExitCode!=0,"physical_controller_lease_rejects_another_process");
            }
            using var independent=new ControllerLease(leaseKey+"-different");
        }
        using(var afterRelease=new ControllerLease(leaseKey))Check(true,"controller_lease_released_on_dispose");
        var retired=RetainLeaseFixture(leaseKey+"-retired");
        GC.Collect();GC.WaitForPendingFinalizers();GC.Collect();
        Check(retired.IsAlive,"pending_io_owner_and_mutex_remain_rooted_across_gc");
        var usbOn=SpeakerProtocol.UsbAudioControl(true);
        var usbOff=SpeakerProtocol.UsbAudioControl(false);
        Check(usbOn.Length==32&&usbOn[0]==0x05&&usbOn[1]==0xf0&&usbOn[22]==0x4f&&usbOff[22]==0,"usb_audio_control_packet_is_32_bytes_and_safe");
        int fakePid=Random.Shared.Next(1000000000,2000000000);
        Check(BackendPolicy.Select(false,false,false)==AudioBackend.Native&&
              BackendPolicy.Select(false,false,true)==AudioBackend.Usb&&
              BackendPolicy.Select(false,true,true)==AudioBackend.Native&&
              BackendPolicy.Select(true,false,true)==AudioBackend.Ds4Windows,
            "automatic_backend_supports_ds4windows_bluetooth_and_usb");
        Check(new PresenceSnapshot(100,Array.Empty<NativeDs4>(),false,"",1).Reason(200).Contains("USB"),
            "usb_presence_reason_is_informative");
        var pad=new NativeDs4("physical-pad",547,547);
        Check(new PresenceSnapshot(100,new[]{pad},false).Select(200)==pad,
            "connected_single_ds4_is_eligible");
        Check(new PresenceSnapshot(100,Array.Empty<NativeDs4>(),false).Select(200)==null&&
            new PresenceSnapshot(100,new[]{pad,pad with{Path="another-pad"}},false).Select(200)==null,
            "absent_or_ambiguous_ds4_keeps_original_route");
        Check(new PresenceSnapshot(100,new[]{pad},true).Select(200)==null&&
            new PresenceSnapshot(100,new[]{pad},false,"probe failed").Select(200)==null,
            "competing_writer_or_discovery_error_cannot_activate_speaker");
        Check(new PresenceSnapshot(100,new[]{pad},false).Select(100+PresenceSnapshot.MaxAgeMs+1)==null&&
            new PresenceSnapshot(100,new[]{pad},false).Select(99)==null,
            "stale_or_invalid_presence_observation_cannot_keep_speaker_active");
        using(var started=new ManualResetEventSlim())using(var proceed=new ManualResetEventSlim()) {
            int caller=Environment.CurrentManagedThreadId,probeThread=caller,connected=1;
            using var monitor=new PresenceMonitor(()=> {
                probeThread=Environment.CurrentManagedThreadId;started.Set();proceed.Wait();
                return new(Environment.TickCount64,Volatile.Read(ref connected)==1?new[]{pad}:Array.Empty<NativeDs4>(),false);
            });
            bool began=started.Wait(2000);
            Check(began&&probeThread!=caller&&monitor.Latest.Select(Environment.TickCount64)==null,
                "blocked_presence_probe_runs_off_audio_thread_and_snapshot_read_does_not_wait");
            proceed.Set();
            bool present=SpinWait.SpinUntil(()=>monitor.Latest.Select(Environment.TickCount64)!=null,2000);
            Volatile.Write(ref connected,0);
            bool absent=SpinWait.SpinUntil(()=>monitor.Latest.Select(Environment.TickCount64)==null,2000);
            Volatile.Write(ref connected,1);
            bool returned=SpinWait.SpinUntil(()=>monitor.Latest.Select(Environment.TickCount64)!=null,2000);
            Check(present&&absent&&returned,"idle_presence_monitor_tracks_disconnect_and_reconnect_without_audio_writes");
        }
        using(var fixture=MemoryMappedFile.CreateNew($"Local\\PoliceRadioDS4-v{SharedRadio.Version}-{fakePid}",SharedRadio.Size)) {
            using var view=fixture.CreateViewAccessor();view.Write(0,0x34524450);view.Write(4,SharedRadio.Version);view.Write(32,1);view.Write(48,42L);
            view.Write(SharedRadio.Layout["controllerSpeaker"],1);
            using var radio=new SharedRadio(fakePid,42);
            radio.Stop();Check(!radio.Arm(false)&&view.ReadInt32(12)==0,"native_arm_respects_stop_before_startup");
            view.Write(56,0L);Check(radio.Arm(false)&&view.ReadInt32(12)==1,"native_arm_current_generation");
            radio.Disarm();view.Write(SharedRadio.Layout["controllerSpeaker"],0);
            Check(!radio.Arm(false)&&view.ReadInt32(12)==0,"speaker_off_menu_preference_blocks_native_rearm");
            view.Write(SharedRadio.Layout["controllerSpeaker"],1);
            view.Write(48,43L);Check(!radio.Current&&!radio.Arm(false),"native_old_generation_cannot_rearm");
            view.Write(48,42L);radio.Disarm();
            view.Write(SharedRadio.Layout["workerEpoch"],1L);
            Check(!radio.Arm(false)&&view.ReadInt32(12)==0,"retired_backend_worker_cannot_rearm_during_handoff");
            view.Write(SharedRadio.Layout["workerEpoch"],0L);
            radio.RecordConvertedDrops(256);radio.RecordConvertedDrops(256);
            Check(view.ReadInt64(SharedRadio.Layout["dropped"])==3,"converted_drops_count_equivalent_48k_source_blocks");
            float[] source=Enumerable.Repeat(.125f,512).ToArray();view.WriteArray(SharedRadio.Slots+8,source,0,512);view.Write(SharedRadio.Slots,2L);view.Write(24,1L);
            long next=0;float[] copy=new float[512];Check(radio.ReadBlock(ref next,copy)&&next==1&&copy.SequenceEqual(source),"native_reader_copies_stereo_pcm_from_cpp_ring");
            view.Write(SharedRadio.Slots,3L);next=0;Check(!radio.ReadBlock(ref next,copy),"native_reader_rejects_incomplete_publication");
        }
        int coordinatorPid=Environment.ProcessId;
        using(var fixture=MemoryMappedFile.CreateNew($"Local\\PoliceRadioDS4-v{SharedRadio.Version}-{coordinatorPid}",SharedRadio.Size)) {
            using var view=fixture.CreateViewAccessor();view.Write(0,0x34524450);view.Write(4,SharedRadio.Version);view.Write(32,1);view.Write(48,42L);
            view.Write(SharedRadio.Layout["controllerSpeaker"],1);
            using var radio=new SharedRadio(coordinatorPid,42);
            int ds4Windows=0;
            Process LaunchFixture(AudioBackend backend,long epoch) {
                var info=new ProcessStartInfo(Environment.ProcessPath!){UseShellExecute=false,CreateNoWindow=true};
                foreach(string value in new[]{"--backend-child-fixture",coordinatorPid.ToString(),"42",epoch.ToString()})info.ArgumentList.Add(value);
                return Process.Start(info)!;
            }
            var supervision=Task.Run(()=>BackendSupervisor.Run(coordinatorPid,42,false,false,50,0,()=>Volatile.Read(ref ds4Windows)==1,LaunchFixture,()=>false,()=>false));
            bool Ready(AudioBackend backend)=>radio.Read32(12)==1&&radio.Read32(SharedRadio.Layout["backendMode"])==(int)backend;
            try {
                bool native=SpinWait.SpinUntil(()=>Ready(AudioBackend.Native),5000);
                int first=radio.Read32(SharedRadio.Layout["workerPid"]);
                Volatile.Write(ref ds4Windows,1);
                bool legacy=SpinWait.SpinUntil(()=>Ready(AudioBackend.Ds4Windows)&&radio.Read32(SharedRadio.Layout["workerPid"])!=first,5000);
                int secondPid=radio.Read32(SharedRadio.Layout["workerPid"]);
                bool firstRetired;try{using var old=Process.GetProcessById(first);firstRetired=old.HasExited;}catch(ArgumentException){firstRetired=true;}
                Volatile.Write(ref ds4Windows,0);
                bool resumed=SpinWait.SpinUntil(()=>Ready(AudioBackend.Native)&&radio.Read32(SharedRadio.Layout["workerPid"])!=secondPid,5000);
                Check(native&&legacy&&firstRetired&&resumed,"supervisor_switches_both_directions_after_old_process_releases_receiver");
            }finally{radio.Stop();}
            Check(supervision.Wait(10000)&&supervision.Result==0&&radio.Read32(12)==0,
                "manual_stop_terminates_supervisor_and_child_without_restarting_backend");
        }
        using(var backoffFixture=MemoryMappedFile.CreateNew($"Local\\PoliceRadioDS4-v{SharedRadio.Version}-{coordinatorPid}",SharedRadio.Size)) {
            using var view=backoffFixture.CreateViewAccessor();view.Write(0,0x34524450);view.Write(4,SharedRadio.Version);view.Write(32,1);view.Write(48,43L);
            view.Write(SharedRadio.Layout["controllerSpeaker"],1);
            using var radio=new SharedRadio(coordinatorPid,43);
            int launches=0;
            Process LaunchFail(AudioBackend backend,long epoch) {
                Interlocked.Increment(ref launches);
                var info=new ProcessStartInfo(Environment.ProcessPath!){UseShellExecute=false,CreateNoWindow=true};
                info.ArgumentList.Add("--backend-child-fail-fixture");
                return Process.Start(info)!;
            }
            var supervision=Task.Run(()=>BackendSupervisor.Run(coordinatorPid,43,false,false,50,0,()=>false,LaunchFail,()=>false,()=>false));
            Thread.Sleep(1300);
            radio.Stop();
            bool done=supervision.Wait(5000);
            int count=Volatile.Read(ref launches);
            Check(done&&count>=1&&count<=3,"supervisor_applies_backoff_on_rapid_child_exits");
        }
        return failed==0?0:1;
    }
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.NoInlining)]
    static WeakReference RetainLeaseFixture(string key) {
        var lease=new ControllerLease(key);PendingIoRoots.Retain(lease);return new WeakReference(lease);
    }
}
