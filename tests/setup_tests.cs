using System;
using System.IO;
using PoliceRadioSetup;
class SetupTests {
    static int failures;
    static void Check(bool ok,string name){Console.WriteLine((ok?"PASS ":"FAIL ")+name);if(!ok)failures++;}
    static int Main(string[] args) {
        string fixture=Path.Combine(Path.GetTempPath(),"PoliceRadioSetup-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(fixture);
        try {
            if(args.Length==2&&args[0]=="--release-package") {
                string game=Path.Combine(fixture,"Full install & update");
                Directory.CreateDirectory(Path.Combine(game,"bin"));Directory.CreateDirectory(Path.Combine(game,"plugins"));
                File.WriteAllText(Path.Combine(game,"bin","AnotherRuntime.exe"),"fixture only");
                File.WriteAllText(Path.Combine(game,"plugins","ViceHook.dll"),"fixture only");
                string other=Path.Combine(game,"plugins","Other.asi");File.WriteAllText(other,"keep other mod");
                var release=new InstallerEngine(args[1]);var installed=release.Run("Install",game+Path.DirectorySeparatorChar,null);
                string settings=Path.Combine(game,"plugins","PoliceRadioDS4","settings.json");
                Check(installed.ExitCode==0&&File.Exists(settings)&&InstallerEngine.Inspect(game).Installed,"gui_engine_installs_real_release_backend");
                if(installed.ExitCode!=0){Console.WriteLine(installed.Output);return 1;}
                const string custom="{\"gain\":0.35,\"controllerSpeaker\":false,\"custom\":\"keep\"}";
                File.WriteAllText(settings,custom);
                var updated=release.Run("Install",game+Path.DirectorySeparatorChar,null);
                Check(updated.ExitCode==0&&File.ReadAllText(settings)==custom,"gui_engine_update_preserves_user_settings");
                var removed=release.Run("Uninstall",Path.Combine(game,"plugins")+Path.DirectorySeparatorChar,null);
                Check(removed.ExitCode==0&&!InstallerEngine.Inspect(game).Installed&&File.ReadAllText(settings)==custom&&File.ReadAllText(other)=="keep other mod","gui_engine_removes_release_without_changing_settings_or_other_mods");
                return failures==0?0:1;
            }
            string root=Path.Combine(fixture,"Game folder & test");
            Directory.CreateDirectory(Path.Combine(root,"bin"));Directory.CreateDirectory(Path.Combine(root,"mods"));
            string exe=Path.Combine(root,"bin","DifferentLauncher.exe");File.WriteAllText(exe,"fixture only");
            Check(!InstallerEngine.Inspect(root).Valid,"missing_loader_is_explained_before_install");
            File.WriteAllText(Path.Combine(root,"mods","ViceHook.dll"),"fixture only");
            Check(InstallerEngine.Inspect(root).Valid,"valid_game_folder_enables_install");
            Check(InstallerEngine.Inspect(Path.Combine(root,"bin")).Root==root,"selecting_bin_normalizes_to_game_root");
            Check(InstallerEngine.Inspect(exe).Root==root,"selecting_runtime_executable_normalizes_to_game_root");
            Check(InstallerEngine.Inspect(Path.Combine(root,"mods")).Valid,"direct_mod_folder_is_accepted");
            string alternate=Path.Combine(fixture,"Other launcher","plugins");Directory.CreateDirectory(alternate);
            File.WriteAllText(Path.Combine(alternate,"ViceHook.dll"),"fixture only");
            Check(InstallerEngine.Inspect(Path.GetDirectoryName(alternate)).ModDirectory==alternate,"plugin_folder_is_found_without_an_executable_name");
            Check(InstallerEngine.Inspect(alternate).Valid,"custom_mod_location_can_be_selected_directly");
            Check(InstallerEngine.Inspect(alternate+Path.DirectorySeparatorChar).ModDirectory==alternate,"trailing_separator_is_normalized");
            Check(!InstallerEngine.Inspect(Path.Combine(root,"missing")).Valid,"missing_path_does_not_select_ancestor");
            Directory.CreateDirectory(Path.Combine(root,"plugins"));File.WriteAllText(Path.Combine(root,"plugins","ViceHook.dll"),"fixture");
            Check(!InstallerEngine.Inspect(root).Valid,"ambiguous_mod_folders_are_refused");
            Directory.Delete(Path.Combine(root,"plugins"),true);

            File.WriteAllText(Path.Combine(root,"mods","PoliceRadioDS4.asi"),"fixture only");
            Check(InstallerEngine.Inspect(root).Installed,"existing_mod_is_identified_as_update");
            string package=Path.Combine(fixture,"Package with spaces");Directory.CreateDirectory(package);
            File.WriteAllText(Path.Combine(package,"Install.ps1"),"param([string]$GameRoot)\nWrite-Output ('Selected: '+$GameRoot)\n");
            File.WriteAllText(Path.Combine(package,"Uninstall.ps1"),"param([string]$GameRoot)\nthrow 'fixture operation failed'\n");
            File.WriteAllText(Path.Combine(package,"manifest.json"),"{}");
            var engine=new InstallerEngine(package);
            var result=engine.Run("Install",root,null);
            Check(result.ExitCode==0&&result.Output.Contains(Path.Combine(root,"mods")),"hidden_script_receives_spaces_and_ampersand_literally");
            result=engine.Run("Uninstall",root,null);
            Check(result.ExitCode!=0&&result.Output.Contains("fixture operation failed"),"backend_errors_are_captured_for_the_ui");
            bool rejected=false;try{new InstallerEngine(fixture).Run("Install",root,null);}catch(InvalidOperationException){rejected=true;}
            Check(rejected,"incomplete_extraction_is_reported_before_starting");
            return failures==0?0:1;
        } finally {
            string resolved=Path.GetFullPath(fixture);
            string allowed=Path.GetFullPath(Path.GetTempPath()).TrimEnd(Path.DirectorySeparatorChar)+Path.DirectorySeparatorChar+"PoliceRadioSetup-";
            if(!resolved.StartsWith(allowed,StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException("Refusing cleanup outside the setup test fixture.");
            Directory.Delete(resolved,true);
        }
    }
}
