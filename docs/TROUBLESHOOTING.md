# Troubleshooting

Not every configuration has been tested. Report bugs in [Issues](https://github.com/fabricioply/police-radio-ds4/issues/new/choose) and questions/compatibility reports in [Discussions](https://github.com/fabricioply/police-radio-ds4/discussions).

## Optional Setup window

Extract the complete release before opening Setup.exe; moving only the EXE or running it inside the ZIP leaves its package files unavailable. Select the LARP, VODKA, or ViceHook mods/plugins folder containing the compatible `ViceHook.dll` loader. Any runtime executable name is accepted. Close the game and receiver before installing or removing files.

## Mod does not load or Home menu does not open in VODKA

VODKA (`vodka.exe`) has a built-in native mod loader (`vodka::mods`) that loads `mods/ViceHook.dll` directly. If you also copied a ViceHook `xinput1_4.dll` proxy beside `vodka.exe` (for example from a LARP `bin` folder or an older manual setup), `xinput1_4.dll` loads a second copy of `ViceHook.dll` (or one from a parent `../mods/ViceHook.dll`), splitting the script host and preventing `PoliceRadioDS4.asi` from running. Remove or rename `xinput1_4.dll` next to `vodka.exe` and keep only `vodka/mods/ViceHook.dll`. Both **Setup.exe** and `Install.ps1` detect and warn about this conflict automatically.

If an operation fails, the window displays the result and opens **Details**. You can select/copy that text for an issue. A protected game folder may require appropriate file permissions; the UI does not elevate automatically. Downloaded scripts still follow Windows/organizational policy. Manual copying is available if you prefer not to use setup.

## Controls stop while the menu is open

The menu intentionally blocks game input while open. Close it with Home or Circle. If the pad is missing from Windows' Game Controllers panel, check the input/virtual-device setup before changing radio volume.

## The DS4 disappears

Check whether DS4Windows/HidHide hides the physical pad and whether a working virtual controller replaces it. Locally, the physical controller was hidden while the virtual USB device had code43, leaving no usable replacement. Restoring physical visibility made it reappear.

The mod does not alter HidHide. Configure visibility with the application's own tools, confirm a virtual replacement works before hiding the physical device, and account for duplicate input if both are visible.

## “Waiting for DS4” / no verified output

The slot and Bluetooth identity can be visible even when the audio endpoint is missing. Check:

- Original physical DS4 v2, connected through Bluetooth.
- Tested DS4Windows fork/version, calibrated profile name and `ViiperDS4` output.
- A working virtual controller and active `DS4Windows Controller N Audio` output.
- **Controller audio ON**, volume above zero.

The receiver checks Sony identity, USB/IP ancestry, port and slot label. Unknown, ambiguous or unsupported outputs keep the scanner on the main output.

## Virtual USB code43

The tested machine once showed an imported Sony USB/IP device but no usable virtual HID/audio device. A directed restart of that failed virtual device/host, followed by reconnecting its exact local Sony export in `zero-copy` receive mode, restored enumeration. The earlier connection reported `low-latency`.

This is an observed recovery, **not a universal fix or proof that receive mode was the only cause**: the host restart also occurred. Persistence across every later startup has not been established. The mod does not automatically reset hosts, detach ports or reinstall drivers. Use upstream component diagnostics and identify the exact owned virtual device before attempting a repair; administrator help may be needed. A physical Bluetooth adapter or unrelated USB controller is not the same device.

## Stuttering

Native mode uses source-driven four/two-frame SBC reports. This improved local stuttering, but scheduling and adapter load can still affect playback. The tested DS4Windows reference mode is described in [Installation](INSTALLATION.md). Inspect drops, heartbeat and errors before increasing volume. Changing the Windows default output is unnecessary.

## Logs for reports

- `mods/ViceHook.log`: plugin load, unsupported build, receiver startup and route changes.
- `mods/PoliceRadioDS4/receiver.log`: automatic supervisor/receiver messages.
- Home → **Debug information**: route, volume, peak, captured/consumed blocks, queue, drops, heartbeat, worker PID and HRESULT.
- Manual sessions also write to their console.

Include versions, launcher, controller model, connection type, DS4Windows open/closed, profile/backend, reproduction steps and redacted excerpts. Remove Bluetooth addresses, personal paths and unrelated application information. No user logs are distributed in the release.
