param([Parameter(Mandatory=$true)][Alias("LarpRoot")][string]$GameRoot,[switch]$RemoveSettings)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'host-context.ps1')
$layout=Resolve-RadioLayout $GameRoot
$root=$layout.ModDirectory
if(@(Get-RadioHosts $root).Count){throw 'Close this game installation before uninstalling.'}
$folder = Join-Path $root 'PoliceRadioDS4'
$workerPath = Join-Path $folder 'ds4-radio.exe'
if (Get-Process -Name ds4-radio -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $workerPath }) { throw 'Stop the receiver before uninstalling.' }
$nativePath=Join-Path $folder 'ds4-native-audio.exe'
if(Get-Process -Name ds4-native-audio -ErrorAction SilentlyContinue|Where-Object{$_.Path-eq$nativePath}){throw 'Stop native radio before uninstalling.'}
$owned = @('PoliceRadioDS4\HostContext.ps1','PoliceRadioDS4.asi','PoliceRadioDS4\ds4-radio.exe','PoliceRadioDS4\ds4-diagnostic.exe','PoliceRadioDS4\Start-Radio.ps1','PoliceRadioDS4\Start Radio.cmd','PoliceRadioDS4\Stop Radio.cmd','PoliceRadioDS4\Iniciar radio.cmd','PoliceRadioDS4\Parar radio.cmd','PoliceRadioDS4\MinHook-LICENSE.txt')
if ($RemoveSettings) { $owned += 'PoliceRadioDS4\settings.json' }
$owned += 'PoliceRadioDS4\JSON-LICENSE.txt'
$owned += @('PoliceRadioDS4\ds4-native-audio.exe','PoliceRadioDS4\SbcSharp-LICENSE.txt','PoliceRadioDS4\SbcSharp-NOTICE.md')
foreach ($relative in $owned) { $path = Join-Path $root $relative; if (Test-Path -LiteralPath $path -PathType Leaf) { Remove-Item -LiteralPath $path } }
Write-Output 'Removed only enumerated radio files; other mods preserved. Settings kept unless -RemoveSettings was supplied.'
