param([Parameter(Mandatory=$true)][string]$GameRoot)
$ErrorActionPreference='Stop'
 . (Join-Path $PSScriptRoot 'mods\PoliceRadioDS4\HostContext.ps1')
$layout=Resolve-RadioLayout $GameRoot
$root=$layout.ModDirectory
if(@(Get-RadioHosts $root).Count){throw 'Close this game installation before changing the mod.'}
$folder=Join-Path $root 'PoliceRadioDS4'
foreach($name in @('ds4-native-audio','ds4-radio')) {
    $expected=Join-Path $root ('PoliceRadioDS4\'+$name+'.exe')
    if(Get-Process -Name $name -ErrorAction SilentlyContinue|Where-Object{$_.Path-eq$expected}){throw 'Stop the radio receiver before uninstalling.'}
}
$owned=@('mods/PoliceRadioDS4.asi')
$owned+=@('ds4-native-audio.exe','ds4-radio.exe','Start-Radio.ps1','HostContext.ps1','Start Radio.cmd','Stop Radio.cmd','settings.example.json',
    'MinHook-LICENSE.txt','JSON-LICENSE.txt','SbcSharp-LICENSE.txt','SbcSharp-NOTICE.md','DotNet-LICENSE.txt','DotNet-THIRD-PARTY-NOTICES.txt')|ForEach-Object{'mods/PoliceRadioDS4/'+$_}
foreach($relative in $owned) {
    $target=[IO.Path]::GetFullPath((Join-Path $root $relative.Substring(5)))
    if(-not$target.StartsWith($root.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Invalid uninstall target.'}
    if(Test-Path -LiteralPath $target -PathType Leaf){Remove-Item -LiteralPath $target}
}
Write-Output 'Police Radio DS4 removed. Settings, logs, backups, drivers and other mods were preserved.'
