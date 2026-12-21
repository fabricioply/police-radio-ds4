# Police Radio DS4

Experimental police scanner audio on a DualShock 4 speaker, with an English in-game menu and automatic native Bluetooth, direct USB, and DS4Windows routing.

**Not every setup, launcher or usage scenario has been tested. LARP and VODKA have been tested locally; other launchers remain untested. If you find a bug, please report it through [Issues](https://github.com/fabricioply/police-radio-ds4/issues/new/choose) or [Discussions](https://github.com/fabricioply/police-radio-ds4/discussions).**

## Download and install

Download the **Windows x64 ZIP** from [Releases](https://github.com/fabricioply/police-radio-ds4/releases). GitHub's **Source code** downloads do not include compiled binaries.

1. Close the game and extract the complete release ZIP.
2. **Manual copy:** copy its `mods` contents into the actual ViceHook mod folder (usually `mods` or `plugins`). On the first install, copy `settings.example.json` to `settings.json` inside `mods/PoliceRadioDS4`. Keep an existing settings file when updating.
3. **Optional UI instead:** double-click **Setup.exe**, pick an auto-detected launcher from the dropdown (or drag and drop / **Browse** to the folder), fix any flagged VODKA `xinput1_4.dll` conflict in one click if prompted, and click **Install mod** or **Update mod**. You can also test your Bluetooth DS4 speaker directly from Setup or remove the mod cleanly.
4. Connect the Sony DS4 v2 over Bluetooth or USB, start the game and press **Home**. Set **Controller audio** to **ON**.

Setup uses a translucent Leonida / Vice Beach sunset glass theme. It is optional: manual installation remains fully supported. The installer verifies hashes, backs up replaced mod files and preserves settings and other mods. It does not install drivers or change the Windows default output. See [Installation](docs/INSTALLATION.md) for details.

![Optional setup UI, rendered with a sample folder](docs/images/setup.png)

The **v0.8.0-alpha.1** release adds VODKA launcher support and conflict detection, direct C++ autostart without PowerShell, a ~84% smaller trimmed receiver binary, a unique `.text` signature hook fallback, experimental direct USB DS4 support, and the redesigned `Setup.exe`.

## Features

- Police radio on the DS4 speaker; other game sounds stay on the normal output.
- DS4Windows closed + Bluetooth: dedicated native HID/SBC Bluetooth receiver.
- DS4Windows closed + USB: direct physical USB DS4 speaker routing over WASAPI (`audioBackend: "auto"` or `"usb"`, experimental).
- DS4Windows open: its verified per-controller virtual audio output.
- **Controller audio OFF:** scanner on the normal output, even with a connected DS4.
- Automatic receiver startup, live volume, connection monitoring and debug information.
- Original audio retained when a route is unavailable or its heartbeat expires.
- Automatically saved settings; **Auto start** and **Controller audio** are independent.

## Compatibility and testing

The name is launcher-neutral. Compatibility depends on the recomp build, mixer, loader and controller stack, not only the launcher name.

| Configuration | Status |
| --- | --- |
| Windows x64; original Sony DS4 v2 `054C:09CC`; Bluetooth | Tested locally |
| Recomp build `1794606036`, LarpCity 1.3.0, ViceHook 0.3.2 | Tested combination |
| Recomp build `1794606036`, VODKA, ViceHook 0.3.2 (Bluetooth) | Tested locally (direct native startup and live scanner routing verified) |
| Physical DS4 v2 over USB (direct WASAPI + HID `0x05`) | Experimental (unit-tested; in-game hardware verification pending) |
| Native Bluetooth radio | Heard on the controller; source-driven pacing improved initial stutter |
| DS4Windows 5.0.96, `ViiperDS4`, `LARP-DS4-NativeTouch`, reference transport | User confirmed game controls and police radio with DS4Windows open |
| Other launchers, builds, loaders or DS4Windows versions | **Untested** |
| Physical DS4 v1, third-party pads, DualSense | **Not supported by the current validated route** |
| Every reconnect, sleep/resume, hot-swap, adapter and volume scenario | **Not exhaustively tested** |

No launcher executable name is required. Both **LARP (LarpCity)** (`bin/larp.exe` + `mods/ViceHook.dll`) and **VODKA** (`vodka.exe` + `mods/ViceHook.dll`) are supported by the installer and runtime. On **VODKA**, do not place a ViceHook `xinput1_4.dll` proxy beside `vodka.exe`, because VODKA loads `mods/ViceHook.dll` natively; a leftover `xinput1_4.dll` loads a duplicate `ViceHook.dll` and stops `.asi` plugins from ticking. Automatic startup uses the PID of the process that loaded the plugin. Select the launcher folder or the actual `mods`/`plugins` folder containing a compatible `ViceHook.dll`. The compatible ViceHook API and supported recomp mixer layout are still required; unsupported mixer layouts are refused.

## English menu

| Input | Action |
| --- | --- |
| Home | Open / close |
| Up / Down or D-pad | Select |
| Left / Right or D-pad | Adjust |
| Enter or Cross | Toggle |
| Escape or Circle | Close / back |

Close the menu before controlling the character: it intentionally blocks game input while open. Touchpad gestures rely on the recomp/controller profile; the mod does not remap them.

## Requirements and documentation

- Compatible recomp and separately installed ViceHook with overlay APIs.
- Original Sony DS4 v2 over Bluetooth.
- For DS4Windows mode: the tested VIIPER-capable fork, functional virtual controller/audio components and calibrated profile; see [Installation](docs/INSTALLATION.md).
- No separate .NET SDK is needed for the release: the receiver is self-contained. Native C++ uses the static runtime.

Read [Installation](docs/INSTALLATION.md), [Troubleshooting](docs/TROUBLESHOOTING.md) and [Technical details](docs/TECHNICAL.md).

## Build

Use Visual Studio 2022/Build Tools with C++, MASM, Windows SDK and CMake, plus the .NET 8 SDK:

```powershell
.\tools\build.ps1
.\tools\build-release.ps1
```

The build runs receiver self-tests, a compiler-derived C++/C# IPC check and CTest. Packaging includes only mod binaries/scripts, default settings template, installers, documentation and required notices. Game files, drivers, DS4Windows, logs, personal settings and backups are excluded.

## Bug reports

Use [Issues](https://github.com/fabricioply/police-radio-ds4/issues/new/choose) for bugs and [Discussions](https://github.com/fabricioply/police-radio-ds4/discussions) for questions and compatibility reports. Include versions, launcher, controller model, connection type, DS4Windows open/closed, reproduction steps and relevant redacted logs. Remove personal paths, Bluetooth addresses and unrelated application information.

Experimental community mod; not affiliated with Sony, Rockstar or the external projects it interoperates with. See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).

portwatch-verify-0j7yy35wpwz0
