using System;
using System.Diagnostics;
using System.IO;
using System.Text;
namespace PoliceRadioSetup {
    public sealed class FolderInspection {
        public string Root="";
        public string ModDirectory="";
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
                    var candidates=new System.Collections.Generic.List<string>();
                    if(File.Exists(Path.Combine(root,"ViceHook.dll"))||File.Exists(Path.Combine(root,"PoliceRadioDS4.asi")))candidates.Add(root);
                    else foreach(string name in new[]{"mods","plugins","asi"}) {
                        string child=Path.Combine(root,name);
                        if(File.Exists(Path.Combine(child,"ViceHook.dll"))||File.Exists(Path.Combine(child,"PoliceRadioDS4.asi")))candidates.Add(child);
                    }
                    if(candidates.Count>1){result.Message="Multiple mod folders found. Select the exact folder containing ViceHook.dll.";return result;}
                    if(candidates.Count==1){selected=candidates[0];break;}
                    root=Path.GetDirectoryName(root);
                }
                if(selected==null){result.Message="Choose the game or mods/plugins folder containing the compatible ViceHook.dll loader.";return result;}
                result.ModDirectory=selected;
                result.Root=String.Equals(Path.GetFileName(selected),"mods",StringComparison.OrdinalIgnoreCase)?Path.GetDirectoryName(selected):selected;
                result.HasLoader=File.Exists(Path.Combine(selected,"ViceHook.dll"));
                result.Valid=true;
                result.Installed=File.Exists(Path.Combine(selected,"PoliceRadioDS4.asi"));
                result.Message=result.Installed?"Mod found. Ready to update or remove it.":"Game folder found. Ready to install.";
            }catch(ArgumentException){result.Message="This folder path is not valid.";}
             catch(NotSupportedException){result.Message="This folder path is not supported.";}
             catch(PathTooLongException){result.Message="This folder path is too long.";}
            return result;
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
    }
}
