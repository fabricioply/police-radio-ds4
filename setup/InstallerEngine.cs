using System;
using System.Diagnostics;
using System.IO;
using System.Text;
namespace PoliceRadioSetup {
    public sealed class FolderInspection {
        public string Root="";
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
                if(File.Exists(root)&&String.Equals(Path.GetFileName(root),"larp.exe",StringComparison.OrdinalIgnoreCase))root=Path.GetDirectoryName(root);
                if(File.Exists(Path.Combine(root,"larp.exe"))&&String.Equals(Path.GetFileName(root.TrimEnd(Path.DirectorySeparatorChar)),"bin",StringComparison.OrdinalIgnoreCase))root=Path.GetDirectoryName(root);
                if(root.Length>Path.GetPathRoot(root).Length)root=root.TrimEnd(Path.DirectorySeparatorChar,Path.AltDirectorySeparatorChar);
                result.Root=root;
                if(!File.Exists(Path.Combine(root,"bin","larp.exe"))){result.Message="Cannot find bin\\larp.exe. Choose the game folder containing bin and mods.";return result;}
                if(!File.Exists(Path.Combine(root,"mods","ViceHook.dll"))){result.Message="ViceHook.dll is missing from mods. Install the compatible loader first.";return result;}
                result.Valid=true;
                result.Installed=File.Exists(Path.Combine(root,"mods","PoliceRadioDS4.asi"));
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
            if(!folder.Valid)throw new InvalidOperationException(folder.Message);
            string script=Path.Combine(packageRoot,operation+".ps1");
            if(!File.Exists(script)||!File.Exists(Path.Combine(packageRoot,"manifest.json")))throw new InvalidOperationException("Extract the complete release ZIP before running Setup.exe.");
            string host=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"System32","WindowsPowerShell","v1.0","powershell.exe");
            var start=new ProcessStartInfo(host,"-NoLogo -NoProfile -NonInteractive -ExecutionPolicy RemoteSigned -File "+Quote(script)+" -GameRoot "+Quote(folder.Root));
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
