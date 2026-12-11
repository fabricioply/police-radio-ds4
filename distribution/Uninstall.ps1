param([Parameter(Mandatory=$true)][string]$GameRoot)
$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath($GameRoot).TrimEnd('\','/')
if(-not(Test-Path -LiteralPath (Join-Path $root 'bin\larp.exe'))-or-not(Test-Path -LiteralPath (Join-Path $root 'mods\ViceHook.dll'))){throw 'Unsupported game folder.'}
$game=Join-Path $root 'bin\larp.exe'
if(Get-Process -Name larp -ErrorAction SilentlyContinue|Where-Object{$_.Path-eq$game}){throw 'Close the game before uninstalling.'}
foreach($name in @('ds4-native-audio','ds4-radio')) {
    $expected=Join-Path $root ('mods\PoliceRadioDS4\'+$name+'.exe')
    if(Get-Process -Name $name -ErrorAction SilentlyContinue|Where-Object{$_.Path-eq$expected}){throw 'Stop the radio receiver before uninstalling.'}
}
$owned=@('mods/PoliceRadioDS4.asi')
$owned+=@('ds4-native-audio.exe','ds4-radio.exe','Start-Radio.ps1','Start Radio.cmd','Stop Radio.cmd','settings.example.json',
    'MinHook-LICENSE.txt','JSON-LICENSE.txt','SbcSharp-LICENSE.txt','SbcSharp-NOTICE.md','DotNet-LICENSE.txt','DotNet-THIRD-PARTY-NOTICES.txt')|ForEach-Object{'mods/PoliceRadioDS4/'+$_}
foreach($relative in $owned) {
    $target=[IO.Path]::GetFullPath((Join-Path $root $relative))
    if(-not$target.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Invalid uninstall target.'}
    if(Test-Path -LiteralPath $target -PathType Leaf){Remove-Item -LiteralPath $target}
}
Write-Output 'Police Radio DS4 removed. Settings, logs, backups, drivers and other mods were preserved.'
