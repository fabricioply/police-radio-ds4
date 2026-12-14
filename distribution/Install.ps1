param([Parameter(Mandatory=$true)][string]$GameRoot)
$ErrorActionPreference='Stop'
function Get-InstallerHash([string]$File) {
    $stream=[IO.File]::OpenRead($File)
    $sha=[Security.Cryptography.SHA256]::Create()
    try {[BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','')}
    finally {$sha.Dispose();$stream.Dispose()}
}
 . (Join-Path $PSScriptRoot 'mods\PoliceRadioDS4\HostContext.ps1')
$layout=Resolve-RadioLayout $GameRoot
$root=$layout.ModDirectory
Write-Output ("Detected target: $($layout.LauncherKind) ($root)")
if(-not $layout.HasLoader){throw 'Install the compatible ViceHook.dll loader first.'}
if(@(Get-RadioHosts $root).Count){throw 'Close this game installation before changing the mod.'}
$folder=Join-Path $root 'PoliceRadioDS4'
foreach($name in @('ds4-native-audio','ds4-radio')) {
    $expected=Join-Path $folder ($name+'.exe')
    if(Get-Process -Name $name -ErrorAction SilentlyContinue|Where-Object{$_.Path-eq$expected}){throw 'Stop the radio receiver before installing.'}
}
$manifest=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'manifest.json') -Raw|ConvertFrom-Json
$checked=@()
foreach($file in $manifest.files) {
    $relative=[string]$file.path
    if(-not $relative.StartsWith('mods/',[StringComparison]::Ordinal)){throw 'Manifest contains a non-mod path.'}
    $source=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot $relative))
    $target=[IO.Path]::GetFullPath((Join-Path $root $relative.Substring(5)))
    if(-not $source.StartsWith($PSScriptRoot.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase)-or
       -not $target.StartsWith($root.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Manifest path escapes its package or game folder.'}
    if((Get-InstallerHash $source)-ne$file.sha256){throw "Package integrity check failed: $relative"}
    $checked+=@{source=$source;target=$target;relative=$relative}
}
$backup=Join-Path $folder ('backups\'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
$saved=@()
foreach($entry in $checked) {
    if(Test-Path -LiteralPath $entry.target -PathType Leaf) {
        $destination=Join-Path $backup $entry.relative
        $null=New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force
        Copy-Item -LiteralPath $entry.target -Destination $destination
        $hash=Get-InstallerHash $entry.target
        if((Get-InstallerHash $destination)-ne$hash){throw 'Backup verification failed.'}
        $saved+=@{path=$entry.relative;sha256=$hash}
    }
}
if($saved.Count){@{gameRoot=$root;files=$saved}|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $backup 'manifest.json') -Encoding UTF8}
foreach($entry in $checked) {
    $null=New-Item -ItemType Directory -Path (Split-Path -Parent $entry.target) -Force
    Copy-Item -LiteralPath $entry.source -Destination $entry.target -Force
    if((Get-InstallerHash $entry.target)-ne(Get-InstallerHash $entry.source)){throw 'Installed file verification failed.'}
}
$settings=Join-Path $folder 'settings.json'
if(-not(Test-Path -LiteralPath $settings)){Copy-Item -LiteralPath (Join-Path $folder 'settings.example.json') -Destination $settings}
Write-Output 'Police Radio DS4 installed. Open the game, then press Home for settings.'
if($saved.Count){Write-Output "Verified backup: $backup"}
Write-Output 'Existing settings and other mods were preserved. No drivers or system audio settings were changed.'
if($layout.VodkaXInputConflict){
    Write-Output ("WARNING: Conflicting ViceHook xinput1_4.dll proxy detected at $($layout.VodkaXInputConflict). VODKA loads mods\ViceHook.dll natively; remove or rename that xinput1_4.dll before launching VODKA, otherwise duplicate ViceHook.dll instances will prevent PoliceRadioDS4.asi from running.")
}
