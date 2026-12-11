# Installation

## Compatibility

Tested: Windows x64, Sony DS4 v2 over Bluetooth, recomp build1794606036 through LarpCity1.3.0, ViceHook0.3.2. **Other launchers have not been tested.** The current installer/runtime expects this layout:

```text
YourRecomp/
  bin/larp.exe
  mods/ViceHook.dll
```

Install the compatible loader separately. This release contains no game, recomp, loader or driver files.

## Compiled release

1. Download the Windows x64 ZIP and `SHA256SUMS.txt` from [Releases](https://github.com/fabricioply/police-radio-ds4/releases). The source-code ZIP is not the compiled mod.
2. Compare the published checksum with `Get-FileHash .\police-radio-ds4-v0.7.0-alpha.1-win-x64.zip -Algorithm SHA256`.
3. If Windows marked the ZIP as an Internet download, open its Properties and select **Unblock** before extracting. This lets its local startup scripts run under normal downloaded-script rules; the command uses RemoteSigned only for its own process, without changing global policy. Organizational Group Policy may still require administrator guidance.
4. Extract into a separate folder. Close the game and previous receivers.
5. Open PowerShell in the extracted folder:

   ```powershell
   powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Install.ps1 -GameRoot "D:\Games\YourRecomp"
   ```

The installer verifies hashes, backs up existing owned files and copies the mod. It creates `mods/PoliceRadioDS4/settings.json` only if absent. Backups are stored under `mods/PoliceRadioDS4/backups/`.

Manual installation: copy the package's `mods` contents into the game's `mods` folder. If `mods/PoliceRadioDS4/settings.json` does not exist, copy `settings.example.json` to `settings.json`. Preserve an existing settings file during updates.

## Without DS4Windows

Connect the Sony DS4 v2 over Bluetooth. Automatic mode selects the native HID/SBC receiver. The physical controller must be visible to the game and receiver; an active HidHide rule can prevent this. This mode does not depend on a virtual USB/IP audio device.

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

`gain` is0–1. `audioBackend` may be `auto`, `native` or `ds4windows`. `endpointId` is only required for explicitly configured manual DS4Windows routing; normal automatic use needs no endpoint ID. Optional `controllerSlot` (1–8) selects a managed DS4Windows input slot when multiple controllers are present.

## Update, remove and roll back

Close the game before updating, then run the new installer. It preserves settings and backs up replaced files. To uninstall:

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Uninstall.ps1 -GameRoot "D:\Games\YourRecomp"
```

The uninstaller removes only enumerated runtime files, preserving settings, logs, backups and other mods. To roll back, restore the files from a verified backup to their original relative paths with the game closed. Uninstalling this mod does not require removing drivers.
