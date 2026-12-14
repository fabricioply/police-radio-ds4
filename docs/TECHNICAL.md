# Technical details

## Optional setup UI

The **v0.8.0-alpha.1** distribution ships a redesigned x64 Windows Forms `Setup.exe` with a frameless DWM rounded window, cached backdrop compositing, and a translucent Leonida / Vice Beach sunset glass theme drawn in code (no game artwork or fonts are redistributed, and no extra desktop runtime is bundled). It auto-detects installed LARP and VODKA folders from their launcher configs, supports drag-and-drop, validates folder boundaries, warns about (and optionally renames in one click) conflicting `xinput1_4.dll` proxies beside `vodka.exe`, exposes a one-click Bluetooth DS4 speaker tone test (`--tone`), and runs the guarded PowerShell install/remove backend in hidden console windows. Meanwhile, `ds4-native-audio.exe` is published as a trimmed single-file `.NET 8` binary (~10.2 MB). Manual copying remains supported and no administrator elevation or global policy change is attempted automatically.

## Capture and coordination

`PoliceRadioDS4.asi` uses ViceHook and MinHook to capture the observed `ScannerFE` mixer group in recomp build1794606036 (with a unique 32-byte `.text` signature fallback if offsets shift). It verifies the expected prologue before installing the hook; other layouts retain original audio. The source is 48 kHz mono in 256-frame blocks, duplicated to stereo in a 32-slot shared-memory ring with seqlock publication. IPC version 4 is 68416 bytes. Compiler-derived offsets are compared with C# during the build.

The plugin reads `PoliceRadioDS4/settings.json` and launches `ds4-native-audio.exe` or `ds4-radio.exe` directly without spawning `powershell.exe` (with `Start-Radio.ps1` kept for manual start/stop). `ds4-native-audio.exe --auto-backend` starts exactly one worker: native Bluetooth when DS4Windows is absent and a Bluetooth DS4 is present, `ds4-radio.exe --auto-usb` when only a physical USB DS4 is present, or `ds4-radio.exe --auto-detect` when DS4Windows is running. Separate supervisor/receiver mutexes, plugin generations, exponential child-restart backoff and worker epochs prevent retired receivers from rearming. A handoff invalidates the old epoch, disarms original-audio suppression and waits for that worker to exit before starting another.

## Native Bluetooth

HID metadata and Bluetooth ancestry identify the physical Sony DS4 v2 `054C:09CC`; virtual inputs are rejected. PCM48→32kHz conversion preserves phase across blocks. Live gain precedes SBC joint-stereo encoding:128 samples/channel,16 blocks,8 subbands, bitpool48,109 bytes/frame.

Source-driven output starts with four real SBC frames in report`0x17` (462 bytes) and may drain a two-frame remainder in`0x14` (270 bytes). It does not pad an independent clock with continuous silence. Control uses`0x11`, mode`A0`, audio validity without claiming rumble/lightbar, and an output CRC with prefix`A2`. The input interval setting is4, matching the tested profile.

Writes use bounded overlapped I/O, cancellation and draining. Pending buffers and the controller lease stay rooted if the OS has not completed cancellation. Only one native writer owns a physical controller. PCM is bounded to2048 stereo frames/64ms, discarding oldest complete frames on overflow. A source tail shorter than two SBC frames may remain until more data arrives.

## DS4Windows route

The tested DS4Windows IPC supplies managed input identity. The route requires a verified physical DS4 v2, Bluetooth, `ViiperDS4`, the calibrated profile and a unique active output with exact per-slot label and complete USB/IP ancestry/port.

VIIPER exposes the original Sony USB persona `054C:05C4` even with v2 physical input. That output ancestry is accepted while physical input remains v2-only. WASAPI supplies48kHz stereo float to the explicit endpoint; Windows conversion and DS4Windows/VIIPER provide downstream formatting and Bluetooth delivery. No guessed fallback to another output is used.

## Original audio and settings

The callback suppresses the original scanner only when installed, enabled, ready, exclusive, not stopped, **Controller audio ON**, and heartbeat age≤250ms. It checks conditions again before muting. Disabling controller audio preserves the original signal even if a receiver writes a late ready flag.

Presence queries run on a background thread; the writer reads immutable snapshots and retires missing, stale or ambiguous observations. Manual stop is durable per plugin session. `controllerSpeaker`, `autostart` and `gain` are independent, and preference saves preserve unrelated JSON keys.

The mod does not automatically repair USB/IP, alter profiles/HidHide, install drivers, change pairing or select Windows' default audio device.

## Verification limits

Tests cover protocol/CRC, resampling, queue bounds, I/O lifetime, presence, real child-process handoffs, stop/generation/epoch guards, C++/C# ABI, actual callback mute protection and installer preservation. They do not prove compatibility with every launcher, controller, adapter or build. Human testing confirmed controls and scanner audio with DS4Windows open; native speaker audio was heard and improved after pacing changes. Other launchers have not been tested.
