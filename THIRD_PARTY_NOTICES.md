# Third-party components

The project's own source is MIT licensed. Other components retain their licenses:

| Component | Use | License |
| --- | --- | --- |
| [MinHook 1.3.3](https://github.com/TsudaKageyu/minhook/tree/v1.3.3) | Mixer hook | BSD-2-Clause; `third_party/minhook-1.3.3/LICENSE.txt` |
| [nlohmann/json 3.11.3](https://github.com/nlohmann/json/tree/v3.11.3) | Preferences/diagnostics | MIT; `third_party/nlohmann-json-3.11.3/LICENSE.MIT` |
| [SbcSharp](https://github.com/Ylianst/SbcSharp), including the DS4 codec supplied in DS4Windows' Apache-licensed SbcSharp directory | Bluetooth SBC encoding | Apache-2.0; `native-audio/ThirdParty/SbcSharp/LICENSE.txt` and `NOTICE.md` |
| Microsoft .NET runtime | Self-contained receiver | Runtime package's MIT license and third-party notices, included as `DotNet-LICENSE.txt` and `DotNet-THIRD-PARTY-NOTICES.txt` |

The notices are also installed beside the executables. C++ binaries use the static Microsoft runtime; Microsoft components retain their applicable redistribution terms.

The recomp/game, ViceHook, DS4Windows, VIIPER, USB/IP drivers and Sony firmware are external prerequisites, not redistributed here. The release includes no game assets, executables, saves or recorded game audio.
