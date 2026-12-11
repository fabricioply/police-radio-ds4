# Vendored source

- MinHook v1.3.3: https://github.com/TsudaKageyu/minhook/tree/v1.3.3 ; official source archive SHA256 `7c20d5101b50fb83296f3a3ee3889b0fb52a969c445fe41bc6f810853cc271b7`. Only required source/headers and notices are retained.
- nlohmann/json v3.11.3: https://github.com/nlohmann/json/tree/v3.11.3 ; single-header distribution and MIT license.
- SbcSharp and DS4 encoding integration: see `native-audio/ThirdParty/SbcSharp/NOTICE.md` and its Apache-2.0 license. The local SBC source includes its explicit license attribution.

No DS4Windows application source/binary, VIIPER executable, USB/IP driver or game/loader file is bundled. The self-contained receiver's .NET notices are taken from the exact restored runtime package when packaging a release.
