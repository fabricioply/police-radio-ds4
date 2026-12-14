param(
    [Parameter(Mandatory=$true)][Alias("LarpRoot")][string]$GameRoot,
    [ValidatePattern('^$|^\{0\.0\.0\.00000000\}\.\{[0-9a-fA-F-]{36}\}$')][string]$EndpointId=''
)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'host-context.ps1')
$layout=Resolve-RadioLayout $GameRoot
$root=$layout.ModDirectory
if(-not $layout.HasLoader){throw 'Install the compatible ViceHook.dll loader first.'}
$source = Join-Path $project 'build\Release'
foreach ($name in @('PoliceRadioDS4.asi','ds4-radio.exe','ds4-diagnostic.exe')) {
    if (-not (Test-Path -LiteralPath (Join-Path $source $name) -PathType Leaf)) { throw "Build Release first: missing $name" }
}
$nativeSource=Join-Path $project 'build\native\ds4-native-audio.exe'
if(-not(Test-Path -LiteralPath $nativeSource -PathType Leaf)){throw 'Build the native audio package before installing.'}
$plugin = Join-Path $root 'PoliceRadioDS4.asi'
$gameRunning = @(Get-RadioHosts $root).Count -gt 0
$samePlugin = (Test-Path -LiteralPath $plugin) -and ((Get-FileHash -LiteralPath $plugin).Hash -eq (Get-FileHash -LiteralPath (Join-Path $source 'PoliceRadioDS4.asi')).Hash)
if ($gameRunning -and -not $samePlugin) { throw 'Close the game before changing the installed plugin.' }
$destination = Join-Path $root 'PoliceRadioDS4'
$workerPath = Join-Path $destination 'ds4-radio.exe'
if (Get-Process -Name ds4-radio -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $workerPath }) { throw 'Stop the installed radio receiver before updating.' }
$nativePath=Join-Path $destination 'ds4-native-audio.exe'
if(Get-Process -Name ds4-native-audio -ErrorAction SilentlyContinue|Where-Object{$_.Path-eq$nativePath}){throw 'Stop native radio before updating.'}
$null = New-Item -ItemType Directory -Path $destination -Force
if (-not $samePlugin) { Copy-Item -LiteralPath (Join-Path $source 'PoliceRadioDS4.asi') -Destination $plugin -Force }
foreach ($name in @('ds4-radio.exe','ds4-diagnostic.exe')) { Copy-Item -LiteralPath (Join-Path $source $name) -Destination (Join-Path $destination $name) -Force }
Copy-Item -LiteralPath $nativeSource -Destination $nativePath -Force
foreach($name in @('LICENSE.txt','NOTICE.md')){Copy-Item -LiteralPath (Join-Path $project ('native-audio\ThirdParty\SbcSharp\'+$name)) -Destination (Join-Path $destination ('SbcSharp-'+$name)) -Force}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'host-context.ps1') -Destination (Join-Path $destination 'HostContext.ps1') -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'start-radio.ps1') -Destination (Join-Path $destination 'Start-Radio.ps1') -Force
Copy-Item -LiteralPath (Join-Path $project 'third_party\minhook-1.3.3\LICENSE.txt') -Destination (Join-Path $destination 'MinHook-LICENSE.txt') -Force
Copy-Item -LiteralPath (Join-Path $project 'third_party\nlohmann-json-3.11.3\LICENSE.MIT') -Destination (Join-Path $destination 'JSON-LICENSE.txt') -Force
$settings = Join-Path $destination 'settings.json'
if (-not (Test-Path -LiteralPath $settings)) { @{ endpointId=$EndpointId; gain=0.5; autostart=$true;controllerSpeaker=$true;audioBackend='auto' } | ConvertTo-Json | Set-Content -LiteralPath $settings -Encoding UTF8 }
@('@echo off','powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Start-Radio.ps1"','if errorlevel 1 pause') | Set-Content -LiteralPath (Join-Path $destination 'Start Radio.cmd') -Encoding Ascii
@('@echo off','powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Start-Radio.ps1" -Stop','if errorlevel 1 pause') | Set-Content -LiteralPath (Join-Path $destination 'Stop Radio.cmd') -Encoding Ascii
Write-Output "Installed own radio files in $destination; existing settings preserved."
if($layout.VodkaXInputConflict){
    Write-Output ("WARNING: Conflicting ViceHook xinput1_4.dll proxy detected at $($layout.VodkaXInputConflict). VODKA loads mods\ViceHook.dll natively; remove or rename that xinput1_4.dll before launching VODKA.")
}
