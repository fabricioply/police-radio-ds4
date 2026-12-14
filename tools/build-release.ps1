param([string]$OutputDirectory=(Join-Path (Split-Path -Parent $PSScriptRoot) 'dist'),[switch]$SkipArchive)
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$version='0.8.0-alpha.1'
$package=Join-Path ([IO.Path]::GetFullPath($OutputDirectory)) ('police-radio-ds4-v'+$version+'-win-x64')
if(Test-Path -LiteralPath $package){throw 'Package output already exists. Choose a fresh OutputDirectory.'}
$data=Join-Path $package 'mods\PoliceRadioDS4'
$null=New-Item -ItemType Directory -Path $data -Force
Copy-Item -LiteralPath (Join-Path $project 'build\Setup.exe') -Destination (Join-Path $package 'Setup.exe')
Copy-Item -LiteralPath (Join-Path $project 'build\Release\PoliceRadioDS4.asi') -Destination (Join-Path $package 'mods\PoliceRadioDS4.asi')
foreach($entry in @(
    @('build\native\ds4-native-audio.exe','ds4-native-audio.exe'),
    @('build\Release\ds4-radio.exe','ds4-radio.exe'),
    @('tools\start-radio.ps1','Start-Radio.ps1'),
    @('tools\host-context.ps1','HostContext.ps1'),
    @('config\settings.example.json','settings.example.json'),
    @('third_party\minhook-1.3.3\LICENSE.txt','MinHook-LICENSE.txt'),
    @('third_party\nlohmann-json-3.11.3\LICENSE.MIT','JSON-LICENSE.txt'),
    @('native-audio\ThirdParty\SbcSharp\LICENSE.txt','SbcSharp-LICENSE.txt'),
    @('native-audio\ThirdParty\SbcSharp\NOTICE.md','SbcSharp-NOTICE.md')
)){Copy-Item -LiteralPath (Join-Path $project $entry[0]) -Destination (Join-Path $data $entry[1])}
$assets=Get-Content -LiteralPath (Join-Path $project 'native-audio\obj\project.assets.json') -Raw|ConvertFrom-Json
$runtime=$assets.project.frameworks.'net8.0'.downloadDependencies|Where-Object{$_.name-eq'Microsoft.NETCore.App.Runtime.win-x64'}|Select-Object -First 1
$runtimeVersion=($runtime.version -replace '^\[([^,]+),.*$','$1').Trim()
$runtimeFolder=$null
foreach($cache in $assets.packageFolders.PSObject.Properties.Name) {
    $candidate=Join-Path $cache ('microsoft.netcore.app.runtime.win-x64\'+$runtimeVersion)
    if(Test-Path -LiteralPath (Join-Path $candidate 'LICENSE.TXT')){$runtimeFolder=$candidate;break}
}
if(-not$runtimeFolder){throw 'Cannot locate the bundled .NET runtime notices.'}
Copy-Item -LiteralPath (Join-Path $runtimeFolder 'LICENSE.TXT') -Destination (Join-Path $data 'DotNet-LICENSE.txt')
Copy-Item -LiteralPath (Join-Path $runtimeFolder 'THIRD-PARTY-NOTICES.TXT') -Destination (Join-Path $data 'DotNet-THIRD-PARTY-NOTICES.txt')
@('@echo off','powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Start-Radio.ps1"','if errorlevel 1 pause')|Set-Content -LiteralPath (Join-Path $data 'Start Radio.cmd') -Encoding Ascii
@('@echo off','powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Start-Radio.ps1" -Stop','if errorlevel 1 pause')|Set-Content -LiteralPath (Join-Path $data 'Stop Radio.cmd') -Encoding Ascii
$null=New-Item -ItemType Directory -Path (Join-Path $package 'extras')
Copy-Item -LiteralPath (Join-Path $project 'config\LARP-DS4-NativeTouch.xml') -Destination (Join-Path $package 'extras\LARP-DS4-NativeTouch.xml')
foreach($name in @('Install.ps1','Uninstall.ps1')){Copy-Item -LiteralPath (Join-Path $project ('distribution\'+$name)) -Destination (Join-Path $package $name)}
foreach($name in @('README.md','LICENSE','THIRD_PARTY_NOTICES.md')){Copy-Item -LiteralPath (Join-Path $project $name) -Destination (Join-Path $package $name)}
$null=New-Item -ItemType Directory -Path (Join-Path $package 'docs')
foreach($name in @('INSTALLATION.md','TROUBLESHOOTING.md','TECHNICAL.md')){Copy-Item -LiteralPath (Join-Path $project ('docs\'+$name)) -Destination (Join-Path $package ('docs\'+$name))}
$null=New-Item -ItemType Directory -Path (Join-Path $package 'docs\images')
Copy-Item -LiteralPath (Join-Path $project 'docs\images\setup.png') -Destination (Join-Path $package 'docs\images\setup.png')
$files=@(Get-ChildItem -LiteralPath (Join-Path $package 'mods') -Recurse -File|Sort-Object FullName|ForEach-Object{
    [ordered]@{path=$_.FullName.Substring($package.Length+1).Replace('\','/');sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}
})
@{version=$version;files=$files}|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $package 'manifest.json') -Encoding UTF8
if(-not$SkipArchive) {
    $zip=$package+'.zip'
    Compress-Archive -Path (Join-Path $package '*') -DestinationPath $zip -CompressionLevel Optimal
    ((Get-FileHash -LiteralPath $zip).Hash.ToLowerInvariant()+'  '+[IO.Path]::GetFileName($zip))|Set-Content -LiteralPath (Join-Path $OutputDirectory 'SHA256SUMS.txt') -Encoding Ascii
    Write-Output $zip
}
Write-Output $package
