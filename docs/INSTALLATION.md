# Installation

## Compatibility

Tested: Windows x64, Sony DS4 v2 over Bluetooth, recomp build1794606036 through LarpCity1.3.0, ViceHook0.3.2. Both **LARP** and **VODKA** layouts are supported by the installer and runtime:

```text
LARP/
  bin/larp.exe
  bin/xinput1_4.dll
  mods/ViceHook.dll

VODKA/
  vodka.exe
  mods/ViceHook.dll      (do NOT put ViceHook's xinput1_4.dll beside vodka.exe)
```

Install the compatible loader separately. This release contains no game, recomp, loader or driver files. On **VODKA**, `vodka.exe` loads `mods/ViceHook.dll` natively without `xinput1_4.dll`; if an older ViceHook `xinput1_4.dll` proxy is present beside `vodka.exe`, remove or rename it so `ViceHook.dll` is not loaded twice.

## Compiled release

1. Download the Windows x64 ZIP and `SHA256SUMS.txt` from [Releases](https://github.com/fabricioply/police-radio-ds4/releases). The source-code ZIP is not the compiled mod.
2. Compare the published checksum with `Get-FileHash .\police-radio-ds4-v0.8.0-alpha.1-win-x64.zip -Algorithm SHA256`.
3. If Windows marked the ZIP as an Internet download, open its Properties and select **Unblock** before extracting. This lets its local startup scripts run under normal downloaded-script rules; the command uses RemoteSigned only for its own process, without changing global policy. Organizational Group Policy may still require administrator guidance.
4. Extract into a separate folder. Close the game and previous receivers.
5. Either use the [manual copy](#manual-installation) below, or double-click **Setup.exe**. In the optional UI, choose your game folder with **Browse**, then click **Install mod**. An existing installation changes the button to **Update mod**. You can also paste the folder path or any runtime executable path, or select the actual `mods`/`plugins` folder containing `ViceHook.dll`.

The installer verifies hashes, backs up existing owned files and copies the mod. Inside the selected mod folder, it creates `PoliceRadioDS4/settings.json` only if absent. Backups are stored under `PoliceRadioDS4/backups/`.

## Manual installation

The installer is optional. Copy the package's `mods` contents into your actual ViceHook mod folder (commonly `mods` or `plugins`). If `mods/PoliceRadioDS4/settings.json` does not exist, copy `settings.example.json` to `settings.json`. Preserve an existing settings file during updates and keep a backup before replacing files manually.

## Optional graphical setup

**Setup.exe** opens an English Windows interface with a sunset, palms and dark neon theme. Folder validation happens before enabling actions. Progress and readable results are shown in the window; **Show details** reveals technical output when needed. The game and radio receivers must be closed before changing files. The installer does not need an extra SDK/runtime download on the supported Windows setup: its UI uses Windows' .NET Framework.

Keep Setup.exe beside the extracted scripts, manifest and mods folder; do not run it from inside the ZIP or move only the EXE elsewhere. If Windows or organizational policy blocks the downloaded scripts, verify/unblock the trusted ZIP and re-extract, or use manual copying. The UI does not change global execution policy or elevate automatically.

## Without DS4Windows

Connect the Sony DS4 v2 over **Bluetooth** or **USB**. Automatic mode (`audioBackend: "auto"`) selects the native HID/SBC receiver on Bluetooth, or direct WASAPI USB speaker routing when a physical DS4 is connected over USB. The physical controller must be visible to the game and receiver; an active HidHide rule can prevent this. Neither direct mode depends on a virtual USB/IP audio device.

## With DS4Windows

The tested program was the [VIIPER-capable DS4Windows fork](https://github.com/Pav-Osmolski/DS4Windows), version5.0.96. Compatibility with every application called DS4Windows is not implied.

1. Follow its [upstream setup guide](https://pav-osmolski.github.io/DS4Windows/docs/getting-started/) to install its own required components.
2. Import `extras/LARP-DS4-NativeTouch.xml` from the release (also [available in the repository](https://github.com/fabricioply/police-radio-ds4/blob/main/config/LARP-DS4-NativeTouch.xml)) under that exact profile name. The automatic route currently checks this calibrated name and `ViiperDS4` output.
3. Touchpad **Passthru** preserves native game gestures. The sample profile is optional reference data, not a universal input mapping.
4. Local testing used `reference` audio transport. Before launching DS4Windows, it can be selected for that PowerShell session:

   ```powershell
   $env:DS4WINDOWS_DS4_AUDIO_TRANSPORT_MODE = 'reference'
   & 'D:\Apps\DS4Windows\DS4Windows.exe'
   ```

5. Confirm the virtual controller and `DS4Windows Controller 1 Audio` output exist in Windows. Missing virtual devices must be diagnosed first; see [Troubleshooting](TROUBLESHOOTING.md).

The mod verifies the managed physical DS4 and its corresponding virtual output. It does not guess an output from a generic “Wireless Controller” name.

## First use and settings

Launch normally, load a save and press **Home**. Set **Controller audio ON**, adjust volume and provoke a police scanner transmission. The scanner should play on the DS4 while other sounds stay on the usual output.

**Auto start** controls future receiver startup. Use **Controller audio OFF** to return current scanner audio to the usual output. Optional `Start Radio.cmd` and `Stop Radio.cmd` files live in `mods/PoliceRadioDS4/`. Explicit stop is durable for that plugin session; start manually or reload/reopen the game to resume.

```json
{
  "audioBackend": "auto",
  "autostart": true,
  "controllerSpeaker": true,
  "gain": 0.5,
  "endpointId": ""
}
```

`gain` is 0–1. `audioBackend` may be `auto`, `native`, `usb`, or `ds4windows`. `endpointId` is only required for explicitly configured manual DS4Windows routing; normal automatic use needs no endpoint ID. Optional `controllerSlot` (1–8) selects a managed DS4Windows input slot when multiple controllers are present.

## Update, remove and roll back

Close the game before updating, then open **Setup.exe** and choose **Update mod**. For removal, choose the same game folder and click **Remove mod**. Settings, logs, backups and other mods are preserved.

Advanced users can still use the scripts directly:

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Uninstall.ps1 -GameRoot "D:\Games\YourRecomp"
```

The uninstaller removes only enumerated runtime files, preserving settings, logs, backups and other mods. To roll back, restore the files from a verified backup to their original relative paths with the game closed. Uninstalling this mod does not require removing drivers.

### Launcher detection

The executable name is not used for automatic startup: the plugin passes its actual host PID. Manual start/stop finds the process loading this exact plugin file. If multiple mod folders are found, select the exact one. For manual installation, copy the contents of the ZIP `mods` folder into your actual loader directory. A compatible ViceHook loader and supported game mixer build are required. Other launchers remain untested in-game; report problems on Issues or Discussions.
