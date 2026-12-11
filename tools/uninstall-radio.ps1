param([Parameter(Mandatory=$true)][string]$LarpRoot,[switch]$RemoveSettings)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath($LarpRoot)
if (-not (Test-Path -LiteralPath (Join-Path $root 'bin\larp.exe') -PathType Leaf) -or -not (Test-Path -LiteralPath (Join-Path $root 'mods\ViceHook.dll') -PathType Leaf)) { throw 'Invalid LARP root.' }
$gamePath = Join-Path $root 'bin\larp.exe'
if (Get-Process -Name larp -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $gamePath }) { throw 'Close LARP before uninstalling.' }
$folder = Join-Path $root 'mods\PoliceRadioDS4'
$workerPath = Join-Path $folder 'ds4-radio.exe'
if (Get-Process -Name ds4-radio -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $workerPath }) { throw 'Stop the receiver before uninstalling.' }
$nativePath=Join-Path $folder 'ds4-native-audio.exe'
if(Get-Process -Name ds4-native-audio -ErrorAction SilentlyContinue|Where-Object{$_.Path-eq$nativePath}){throw 'Stop native radio before uninstalling.'}
$owned = @('mods\PoliceRadioDS4.asi','mods\PoliceRadioDS4\ds4-radio.exe','mods\PoliceRadioDS4\ds4-diagnostic.exe','mods\PoliceRadioDS4\Start-Radio.ps1','mods\PoliceRadioDS4\Start Radio.cmd','mods\PoliceRadioDS4\Stop Radio.cmd','mods\PoliceRadioDS4\Iniciar radio.cmd','mods\PoliceRadioDS4\Parar radio.cmd','mods\PoliceRadioDS4\MinHook-LICENSE.txt')
if ($RemoveSettings) { $owned += 'mods\PoliceRadioDS4\settings.json' }
$owned += 'mods\PoliceRadioDS4\JSON-LICENSE.txt'
$owned += @('mods\PoliceRadioDS4\ds4-native-audio.exe','mods\PoliceRadioDS4\SbcSharp-LICENSE.txt','mods\PoliceRadioDS4\SbcSharp-NOTICE.md')
foreach ($relative in $owned) { $path = Join-Path $root $relative; if (Test-Path -LiteralPath $path -PathType Leaf) { Remove-Item -LiteralPath $path } }
Write-Output 'Removed only enumerated radio files; other mods preserved. Settings kept unless -RemoveSettings was supplied.'
