using System.Diagnostics;
using System.Globalization;
namespace Ds4NativeAudio;
internal static class BackendSupervisor {
    internal static int Run(int pid,long generation,bool automatic,bool mirror,int volume,int slot=0,
        Func<bool>? running=null,Func<AudioBackend,long,Process>? launch=null) {
        using var owner=new Mutex(true,$"Local\\PoliceRadioDS4-v{SharedRadio.Version}-{pid}-supervisor",out bool created);
        if(!created)throw new IOException("An automatic backend supervisor already owns this game");
        try {
            using var radio=new SharedRadio(pid,generation);
            using var game=Process.GetProcessById(pid);
            if(!automatic){radio.Write64(56,0);radio.Write32(SharedRadio.Layout["volume"],volume);}
            running??=Ds4WindowsRunning;
            launch??=(backend,epoch)=>StartChild(backend,pid,radio.ExpectedGeneration,epoch,mirror,volume,slot);
            Process? child=null;AudioBackend? active=null;
            ConsoleCancelEventHandler cancel=(_,args)=>{args.Cancel=true;radio.Stop();};
            Console.CancelKeyPress+=cancel;
            void Retire() {
                // Invalidate the worker before disarming; a late Arm must fail.
                if(radio.Current){radio.Add64(SharedRadio.Layout["workerEpoch"],1);radio.Disarm();}
                if(child is null)return;
                try {
                    if(!child.WaitForExit(8000)){child.Kill();child.WaitForExit();}
                } finally {child.Dispose();child=null;}
            }
            try {
                while(radio.Current&&!radio.Stopped&&!game.HasExited) {
                    var desired=BackendPolicy.Select(running());
                    if(child is null||child.HasExited||active!=desired) {
                        Retire();
                        if(!radio.Current||radio.Stopped||game.HasExited)break;
                        radio.Write32(SharedRadio.Layout["backendMode"],(int)desired);
                        Console.WriteLine($"BACKEND: {(desired==AudioBackend.Native?"native Bluetooth":"DS4Windows virtual audio")}");
                        long epoch=radio.Read64(SharedRadio.Layout["workerEpoch"]);
                        child=launch(desired,epoch);active=desired;
                    }
                    Thread.Sleep(250);
                }
                return 0;
            } finally {
                Retire();if(radio.Current){radio.Disarm();radio.Write32(SharedRadio.Layout["backendMode"],0);}
                Console.CancelKeyPress-=cancel;
            }
        } finally {owner.ReleaseMutex();}
    }
    static bool Ds4WindowsRunning() {
        var peers=Process.GetProcessesByName("DS4Windows");bool found=peers.Length>0;
        foreach(var peer in peers)peer.Dispose();return found;
    }
    static Process StartChild(AudioBackend backend,int pid,long generation,long epoch,bool mirror,int volume,int slot) {
        string own=Environment.ProcessPath!;
        string path=backend==AudioBackend.Native?own:Path.Combine(Path.GetDirectoryName(own)!,"ds4-radio.exe");
        var info=new ProcessStartInfo(path){UseShellExecute=false,CreateNoWindow=true,RedirectStandardOutput=true,RedirectStandardError=true};
        foreach(string value in new[]{"--pid",pid.ToString(),"--expected-generation",generation.ToString(),"--worker-epoch",epoch.ToString(),"--automatic","--gain",(volume/100f).ToString(CultureInfo.InvariantCulture)})info.ArgumentList.Add(value);
        if(mirror)info.ArgumentList.Add("--mirror");
        if(backend==AudioBackend.Ds4Windows) {
            info.ArgumentList.Add("--auto-detect");
            if(slot!=0){info.ArgumentList.Add("--controller-slot");info.ArgumentList.Add(slot.ToString());}
        }
        var child=new Process{StartInfo=info};
        child.OutputDataReceived+=(_,line)=>{if(line.Data is not null)Console.WriteLine(line.Data);};
        child.ErrorDataReceived+=(_,line)=>{if(line.Data is not null)Console.Error.WriteLine(line.Data);};
        try {child.Start();child.BeginOutputReadLine();child.BeginErrorReadLine();return child;}
        catch{child.Dispose();throw;}
    }
}
