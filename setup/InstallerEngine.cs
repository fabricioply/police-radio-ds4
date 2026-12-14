using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
namespace PoliceRadioSetup {
    public sealed class FolderInspection {
        public string Root="";
        public string ModDirectory="";
        public string LauncherKind="";
        public string Warning="";
        public string VodkaXInputConflictPath="";
        public bool HasLoader;
        public bool Valid;
        public bool Installed;
        public string Message="Choose the game folder.";
    }
    public sealed class OperationResult {
        public int ExitCode;
        public string Output="";
    }
    public sealed class InstallerEngine {
        readonly string packageRoot;
        public InstallerEngine(string packageRoot) {this.packageRoot=Path.GetFullPath(packageRoot);}
        static bool IsLauncherRoot(string dir) {
            foreach(string marker in new[]{"vodka.exe","vodka-launcher.exe","bin\\larp.exe","AmericasLauncher.exe","victory.exe","leila.exe"}) {
                if(File.Exists(Path.Combine(dir,marker)))return true;
            }
            string name=Path.GetFileName(dir);
            if(!String.IsNullOrEmpty(name)&&!String.Equals(name,"bin",StringComparison.OrdinalIgnoreCase)&&File.Exists(Path.Combine(dir,"larp.exe")))return true;
            return false;
        }
        static bool IsViceHookXInputProxy(string filePath) {
            if(!File.Exists(filePath))return false;
            try {
                var info=new FileInfo(filePath);
                if(info.Length<=0||info.Length>2097152)return false;
                string text=Encoding.Unicode.GetString(File.ReadAllBytes(filePath));
                return text.IndexOf("ViceHook.dll",StringComparison.OrdinalIgnoreCase)>=0;
            }catch{return false;}
        }
        public static FolderInspection Inspect(string supplied) {
            var result=new FolderInspection();
            if(String.IsNullOrWhiteSpace(supplied))return result;
            try {
                string root=Path.GetFullPath(supplied.Trim().Trim('"'));
                if(File.Exists(root))root=Path.GetDirectoryName(root);
                if(!Directory.Exists(root)){result.Message="Selected folder does not exist.";return result;}
                if(root.Length>Path.GetPathRoot(root).Length)root=root.TrimEnd(Path.DirectorySeparatorChar,Path.AltDirectorySeparatorChar);
                string selected=null;
                for(int depth=0;depth<4&&!String.IsNullOrEmpty(root);depth++) {
                    var candidates=new List<string>();
                    if(File.Exists(Path.Combine(root,"ViceHook.dll"))||File.Exists(Path.Combine(root,"PoliceRadioDS4.asi")))candidates.Add(root);
                    else foreach(string name in new[]{"mods","plugins","asi"}) {
                        string child=Path.Combine(root,name);
                        if(File.Exists(Path.Combine(child,"ViceHook.dll"))||File.Exists(Path.Combine(child,"PoliceRadioDS4.asi")))candidates.Add(child);
                    }
                    if(candidates.Count>1){result.Message="Multiple mod folders found. Select the exact folder containing ViceHook.dll.";return result;}
                    if(candidates.Count==1){selected=candidates[0];break;}
                    if(IsLauncherRoot(root)){result.Message="ViceHook.dll not found in this launcher's mods/plugins folder. Install ViceHook.dll first.";return result;}
                    root=Path.GetDirectoryName(root);
                }
                if(selected==null){result.Message="Choose the game or mods/plugins folder containing the compatible ViceHook.dll loader.";return result;}
                result.ModDirectory=selected;
                result.Root=String.Equals(Path.GetFileName(selected),"mods",StringComparison.OrdinalIgnoreCase)?Path.GetDirectoryName(selected):selected;
                result.HasLoader=File.Exists(Path.Combine(selected,"ViceHook.dll"));
                result.Valid=true;
                result.Installed=File.Exists(Path.Combine(selected,"PoliceRadioDS4.asi"));
                string parent=Path.GetDirectoryName(selected);
                if(!String.IsNullOrEmpty(parent)&&(File.Exists(Path.Combine(parent,"vodka.exe"))||File.Exists(Path.Combine(parent,"vodka-launcher.exe")))) {
                    result.LauncherKind="VODKA";
                    string proxy=Path.Combine(parent,"xinput1_4.dll");
                    if(IsViceHookXInputProxy(proxy)) {
                        result.VodkaXInputConflictPath=proxy;
                        result.Warning="VODKA conflict: remove or rename xinput1_4.dll beside vodka.exe (VODKA loads mods\\ViceHook.dll natively; xinput1_4.dll loads a duplicate ViceHook.dll).";
                    }
                } else if(!String.IsNullOrEmpty(parent)&&(File.Exists(Path.Combine(parent,"bin\\larp.exe"))||File.Exists(Path.Combine(parent,"larp.exe")))) {
                    result.LauncherKind="LARP";
                } else {
                    result.LauncherKind="ViceHook";
                }
                string label=result.LauncherKind=="ViceHook"?"Game":result.LauncherKind;
                result.Message=result.Installed?label+" mod found. Ready to update or remove it.":label+" folder found. Ready to install.";
            }catch(ArgumentException){result.Message="This folder path is not valid.";}
             catch(NotSupportedException){result.Message="This folder path is not supported.";}
             catch(PathTooLongException){result.Message="This folder path is too long.";}
            return result;
        }
        static string ExtractJsonString(string json,string key) {
            if(String.IsNullOrEmpty(json))return "";
            var match=Regex.Match(json,"\""+Regex.Escape(key)+"\"\\s*:\\s*\"((?:[^\"\\\\]|\\\\.)*)\"");
            if(!match.Success)return "";
            try{return Regex.Unescape(match.Groups[1].Value);}catch{return "";}
        }
        public static List<FolderInspection> DiscoverInstallations(string packageRoot,string vodkaConfigPath=null,string americasConfigPath=null) {
            var candidates=new List<string>();
            if(String.IsNullOrEmpty(vodkaConfigPath)) {
                vodkaConfigPath=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"app.skuza.vodka","launcher-config.json");
            }
            if(String.IsNullOrEmpty(americasConfigPath)) {
                americasConfigPath=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"AmericasLauncher","config.json");
            }
            try {
                if(File.Exists(vodkaConfigPath)) {
                    string json=File.ReadAllText(vodkaConfigPath,Encoding.UTF8);
                    string exe=ExtractJsonString(json,"larpExe");
                    if(!String.IsNullOrWhiteSpace(exe))candidates.Add(exe);
                }
            }catch{}
            try {
                if(File.Exists(americasConfigPath)) {
                    string json=File.ReadAllText(americasConfigPath,Encoding.UTF8);
                    foreach(string key in new[]{"VodkaRoot","CnfCommunityFolder","CnfFolder","CnfAmdFolder","ReVIctoryFolder","LeilaFolder"}) {
                        string value=ExtractJsonString(json,key);
                        if(!String.IsNullOrWhiteSpace(value))candidates.Add(value);
                    }
                }
            }catch{}
            try {
                if(!String.IsNullOrEmpty(packageRoot)&&Directory.Exists(packageRoot)) {
                    var parent=Directory.GetParent(Path.GetFullPath(packageRoot));
                    if(parent!=null&&parent.Exists) {
                        candidates.Add(parent.FullName);
                        foreach(var child in parent.GetDirectories())candidates.Add(child.FullName);
                    }
                }
            }catch{}
            var found=new List<FolderInspection>();
            var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach(string candidate in candidates) {
                var info=Inspect(candidate);
                if(info.Valid&&info.HasLoader&&seen.Add(info.ModDirectory))found.Add(info);
            }
            return found;
        }
        public static string DisableVodkaXInputProxy(string proxyPath) {
            if(String.IsNullOrWhiteSpace(proxyPath))throw new ArgumentException("Missing xinput1_4.dll path.");
            string full=Path.GetFullPath(proxyPath);
            if(!String.Equals(Path.GetFileName(full),"xinput1_4.dll",StringComparison.OrdinalIgnoreCase)||!IsViceHookXInputProxy(full))
                throw new InvalidOperationException("Target file is not a ViceHook xinput1_4.dll proxy.");
            string dir=Path.GetDirectoryName(full);
            string backup=Path.Combine(dir,"xinput1_4.dll.bak");
            if(File.Exists(backup))backup=Path.Combine(dir,"xinput1_4.dll.bak."+DateTime.Now.ToString("yyyyMMddHHmmss"));
            File.Move(full,backup);
            return backup;
        }
        static string Quote(string value) {
            var text=new StringBuilder("\"");int slashes=0;
            foreach(char character in value) {
                if(character=='\\'){slashes++;continue;}
                if(character=='"'){text.Append('\\',slashes*2+1);text.Append('"');}
                else{text.Append('\\',slashes);text.Append(character);}
                slashes=0;
            }
            text.Append('\\',slashes*2);text.Append('"');return text.ToString();
        }
        public OperationResult Run(string operation,string supplied,Action<string> log) {
            if(operation!="Install"&&operation!="Uninstall")throw new ArgumentException("Unknown setup operation.");
            var folder=Inspect(supplied);
            if(operation=="Install"&&!folder.HasLoader)throw new InvalidOperationException("Install the compatible ViceHook.dll loader first.");
            if(!folder.Valid)throw new InvalidOperationException(folder.Message);
            string script=Path.Combine(packageRoot,operation+".ps1");
            if(!File.Exists(script)||!File.Exists(Path.Combine(packageRoot,"manifest.json")))throw new InvalidOperationException("Extract the complete release ZIP before running Setup.exe.");
            string host=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"System32","WindowsPowerShell","v1.0","powershell.exe");
            var start=new ProcessStartInfo(host,"-NoLogo -NoProfile -NonInteractive -ExecutionPolicy RemoteSigned -File "+Quote(script)+" -GameRoot "+Quote(folder.ModDirectory));
            start.UseShellExecute=false;start.CreateNoWindow=true;start.WindowStyle=ProcessWindowStyle.Hidden;
            start.WorkingDirectory=packageRoot;start.RedirectStandardOutput=true;start.RedirectStandardError=true;
            var output=new StringBuilder();object gate=new object();
            using(var process=new Process()) {
                process.StartInfo=start;
                DataReceivedEventHandler received=delegate(object sender,DataReceivedEventArgs line){
                    if(line.Data==null)return;
                    lock(gate){output.AppendLine(line.Data);}
                    if(log!=null)log(line.Data);
                };
                process.OutputDataReceived+=received;process.ErrorDataReceived+=received;
                if(!process.Start())throw new InvalidOperationException("Windows could not start the local installer.");
                process.BeginOutputReadLine();process.BeginErrorReadLine();process.WaitForExit();
                return new OperationResult{ExitCode=process.ExitCode,Output=output.ToString()};
            }
        }
        public OperationResult RunSpeakerTest(Action<string> log) {
            string exe=Path.Combine(packageRoot,"mods","PoliceRadioDS4","ds4-native-audio.exe");
            if(!File.Exists(exe))throw new InvalidOperationException("Extract the complete release ZIP before testing the speaker.");
            var start=new ProcessStartInfo(exe,"--tone");
            start.UseShellExecute=false;start.CreateNoWindow=true;start.WindowStyle=ProcessWindowStyle.Hidden;
            start.WorkingDirectory=Path.GetDirectoryName(exe);start.RedirectStandardOutput=true;start.RedirectStandardError=true;
            var output=new StringBuilder();object gate=new object();
            using(var process=new Process()) {
                process.StartInfo=start;
                DataReceivedEventHandler received=delegate(object sender,DataReceivedEventArgs line){
                    if(line.Data==null)return;
                    lock(gate){output.AppendLine(line.Data);}
                    if(log!=null)log(line.Data);
                };
                process.OutputDataReceived+=received;process.ErrorDataReceived+=received;
                if(!process.Start())throw new InvalidOperationException("Windows could not start ds4-native-audio.exe.");
                process.BeginOutputReadLine();process.BeginErrorReadLine();
                if(!process.WaitForExit(15000)){try{process.Kill();}catch{}throw new TimeoutException("DS4 speaker test timed out.");}
                return new OperationResult{ExitCode=process.ExitCode,Output=output.ToString()};
            }
        }
    }
}
