using System.Diagnostics;
using System.Globalization;
namespace Ds4NativeAudio;
internal static class BackendSupervisor {
    internal static int Run(int pid, long generation, bool automatic, bool mirror, int volume, int slot = 0,
        Func<bool>? running = null, Func<AudioBackend, long, Process>? launch = null,
        Func<bool>? hasBluetooth = null, Func<bool>? hasUsb = null) {
        using var owner = new Mutex(false, $"Local\\PoliceRadioDS4-v{SharedRadio.Version}-{pid}-supervisor");
        bool acquired = false;
        try {
            try { acquired = owner.WaitOne(5000); } catch (AbandonedMutexException) { acquired = true; }
            if (!acquired) throw new IOException("An automatic backend supervisor already owns this game");

            using var radio = new SharedRadio(pid, generation);
            using var game = Process.GetProcessById(pid);
            if (!automatic) { radio.Write64(56, 0); radio.Write32(SharedRadio.Layout["volume"], volume); }
            running ??= Ds4WindowsRunning;
            long lastHidProbe = 0;
            bool cachedBt = false, cachedUsb = false;
            void RefreshHid() {
                long now = Environment.TickCount64;
                if (lastHidProbe != 0 && now - lastHidProbe < 1000) return;
                lastHidProbe = now;
                try {
                    cachedBt = NativeHid.Enumerate(out var stats).Count > 0;
                    cachedUsb = stats.UsbDs4 > 0;
                } catch {
                    cachedBt = false;
                    cachedUsb = false;
                }
            }
            hasBluetooth ??= () => { RefreshHid(); return cachedBt; };
            hasUsb ??= () => { RefreshHid(); return cachedUsb; };
            launch ??= (backend, epoch) => StartChild(backend, pid, radio.ExpectedGeneration, epoch, mirror, volume, slot);

            Process? child = null; AudioBackend? active = null;
            long childStartedTick = 0;
            int consecutiveRapidExits = 0;
            ConsoleCancelEventHandler cancel = (_, args) => { args.Cancel = true; radio.Stop(); };
            Console.CancelKeyPress += cancel;
            void Retire() {
                // Invalidate the worker before disarming; a late Arm must fail.
                if (radio.Current) { radio.Add64(SharedRadio.Layout["workerEpoch"], 1); radio.Disarm(); }
                if (child is null) return;
                try {
                    if (!child.WaitForExit(8000)) { child.Kill(); child.WaitForExit(); }
                } finally { child.Dispose(); child = null; }
            }
            try {
                while (radio.Current && !radio.Stopped && !game.HasExited) {
                    bool ds4w = running();
                    bool bt = !ds4w && hasBluetooth();
                    bool usb = !ds4w && !bt && hasUsb();
                    var desired = BackendPolicy.Select(ds4w, bt, usb);
                    if (child is null || child.HasExited || active != desired) {
                        bool rapidExit = child is not null && child.HasExited && active == desired &&
                                         Environment.TickCount64 - childStartedTick < 3000;
                        if (active != desired) consecutiveRapidExits = 0;
                        Retire();
                        if (!radio.Current || radio.Stopped || game.HasExited) break;
                        if (rapidExit) {
                            consecutiveRapidExits++;
                            int backoffMs = Math.Min(5000, 500 * (1 << Math.Min(consecutiveRapidExits - 1, 4)));
                            for (int waited = 0; waited < backoffMs && radio.Current && !radio.Stopped && !game.HasExited; waited += 100) {
                                Thread.Sleep(100);
                            }
                            if (!radio.Current || radio.Stopped || game.HasExited) break;
                        } else if (childStartedTick != 0 && Environment.TickCount64 - childStartedTick >= 5000) {
                            consecutiveRapidExits = 0;
                        }
                        radio.Write32(SharedRadio.Layout["backendMode"], (int)desired);
                        string label = desired switch {
                            AudioBackend.Native => "native Bluetooth",
                            AudioBackend.Usb => "direct USB WASAPI",
                            _ => "DS4Windows virtual audio"
                        };
                        Console.WriteLine($"BACKEND: {label}");
                        long epoch = radio.Read64(SharedRadio.Layout["workerEpoch"]);
                        childStartedTick = Environment.TickCount64;
                        child = launch(desired, epoch);
                        active = desired;
                    }
                    Thread.Sleep(250);
                }
                return 0;
            } finally {
                Retire();
                if (radio.Current) { radio.Disarm(); radio.Write32(SharedRadio.Layout["backendMode"], 0); }
                Console.CancelKeyPress -= cancel;
            }
        } finally {
            if (acquired) owner.ReleaseMutex();
        }
    }
    static bool Ds4WindowsRunning() {
        var peers = Process.GetProcessesByName("DS4Windows"); bool found = peers.Length > 0;
        foreach (var peer in peers) peer.Dispose(); return found;
    }
    static Process StartChild(AudioBackend backend, int pid, long generation, long epoch, bool mirror, int volume, int slot) {
        string own = Environment.ProcessPath!;
        string path = backend == AudioBackend.Native ? own : Path.Combine(Path.GetDirectoryName(own)!, "ds4-radio.exe");
        var info = new ProcessStartInfo(path) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true };
        foreach (string value in new[] { "--pid", pid.ToString(), "--expected-generation", generation.ToString(), "--worker-epoch", epoch.ToString(), "--automatic", "--gain", (volume / 100f).ToString(CultureInfo.InvariantCulture) }) info.ArgumentList.Add(value);
        if (mirror) info.ArgumentList.Add("--mirror");
        if (backend == AudioBackend.Ds4Windows) {
            info.ArgumentList.Add("--auto-detect");
            if (slot != 0) { info.ArgumentList.Add("--controller-slot"); info.ArgumentList.Add(slot.ToString()); }
        } else if (backend == AudioBackend.Usb) {
            info.ArgumentList.Add("--auto-usb");
        }
        var child = new Process { StartInfo = info };
        child.OutputDataReceived += (_, line) => { if (line.Data is not null) Console.WriteLine(line.Data); };
        child.ErrorDataReceived += (_, line) => { if (line.Data is not null) Console.Error.WriteLine(line.Data); };
        try { child.Start(); child.BeginOutputReadLine(); child.BeginErrorReadLine(); return child; }
        catch { child.Dispose(); throw; }
    }
}
