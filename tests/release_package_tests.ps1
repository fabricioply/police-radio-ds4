$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$fixture=Join-Path ([IO.Path]::GetTempPath()) ('PoliceRadioDS4-release-test-'+[guid]::NewGuid().ToString('N'))
$null=New-Item -ItemType Directory -Path $fixture
try {
    & (Join-Path $project 'tools\build-release.ps1') -OutputDirectory $fixture -SkipArchive|Out-Null
    $package=Join-Path $fixture 'police-radio-ds4-v0.8.0-alpha.1-win-x64'
    if(-not(Test-Path -LiteralPath (Join-Path $package 'Setup.exe'))){throw 'Optional graphical installer is missing.'}
    & (Join-Path $project 'build\Setup.Tests.exe') --release-package $package
    if($LASTEXITCODE-ne0){throw 'GUI engine failed the full release install/update/remove round trip.'}
    $game=Join-Path $fixture 'game'
    $null=New-Item -ItemType Directory -Path (Join-Path $game 'bin'),(Join-Path $game 'mods')
    Set-Content -LiteralPath (Join-Path $game 'bin\AnotherRuntime.exe') -Value 'fixture only'
    Set-Content -LiteralPath (Join-Path $game 'mods\ViceHook.dll') -Value 'loader fixture'
    Set-Content -LiteralPath (Join-Path $game 'mods\Other.asi') -Value 'keep other mod'
    $otherHash=(Get-FileHash -LiteralPath (Join-Path $game 'mods\Other.asi')).Hash
    $installer=Join-Path $package 'Install.ps1'
    & $installer -GameRoot $game|Out-Null
    $settings=Join-Path $game 'mods\PoliceRadioDS4\settings.json'
    $config=Get-Content -LiteralPath $settings -Raw|ConvertFrom-Json
    if($config.endpointId-ne''-or$config.audioBackend-ne'auto'){throw 'Portable default settings are not automatic.'}
    $config.gain=0.35;$config|ConvertTo-Json|Set-Content -LiteralPath $settings
    $settingsHash=(Get-FileHash -LiteralPath $settings).Hash
    & $installer -GameRoot $game|Out-Null
    if((Get-FileHash -LiteralPath $settings).Hash-ne$settingsHash){throw 'Release update changed user settings.'}
    if(@(Get-ChildItem -LiteralPath (Join-Path $game 'mods\PoliceRadioDS4\backups') -Filter manifest.json -Recurse).Count-ne1){throw 'Verified backup manifest missing.'}
    $manifest=Get-Content -LiteralPath (Join-Path $package 'manifest.json') -Raw|ConvertFrom-Json
    if(@($manifest.files|Where-Object{$_.path-match'(?i)settings\.json$|\.pdb$|diagnostic|\.log$|ViceHook|Kerosene'}).Count){throw 'Unnecessary or personal runtime file in release.'}
    . (Join-Path $project 'tools\host-context.ps1')
    Add-Type -TypeDefinition 'public static class RadioModuleFixture { [System.Runtime.InteropServices.DllImport("kernel32.dll",CharSet=System.Runtime.InteropServices.CharSet.Unicode)] public static extern System.IntPtr LoadLibrary(string path); [System.Runtime.InteropServices.DllImport("kernel32.dll")] public static extern bool FreeLibrary(System.IntPtr h); }'
    $modulePath=Join-Path $fixture 'PoliceRadioDS4.asi'
    Copy-Item -LiteralPath (Join-Path $env:WINDIR 'System32\version.dll') -Destination $modulePath
    $handle=[RadioModuleFixture]::LoadLibrary($modulePath)
    if($handle -eq [IntPtr]::Zero){throw 'Cannot load test module.'}
    try {
        $hosts=@(Get-RadioHosts $fixture -PluginOnly -GamePid $PID)
        if($hosts.Count -ne 1 -or $hosts[0].Id -ne $PID){throw 'Actual host PID was not found without a launcher name.'}
        $hosts=@(Get-RadioHosts $fixture -PluginOnly)
        if($hosts.Count -ne 1 -or $hosts[0].Id -ne $PID){throw 'Manual start could not find exact loaded plugin path.'}
        if(@(Get-RadioHosts (Join-Path $fixture 'other') -PluginOnly -GamePid $PID).Count){throw 'Different installation matched this host.'}
    } finally { $null=[RadioModuleFixture]::FreeLibrary($handle) }
    Write-Output 'PASS host discovery: actual PID, manual exact module path, unrelated installation rejected.'

    $shadowHost=Join-Path $fixture 'shadow-host'
    $shadowMods=Join-Path $shadowHost 'mods'
    $shadowTemp=Join-Path $fixture 'shadow-temp'
    $null=New-Item -ItemType Directory -Path $shadowMods,$shadowTemp -Force
    $vhCopy=Join-Path $shadowMods 'ViceHook.dll'
    $asiCopy=Join-Path $shadowTemp 'PoliceRadioDS4.asi'
    Copy-Item -LiteralPath (Join-Path $env:WINDIR 'System32\msimg32.dll') -Destination $vhCopy
    Copy-Item -LiteralPath (Join-Path $env:WINDIR 'System32\version.dll') -Destination $asiCopy
    $hVh=[RadioModuleFixture]::LoadLibrary($vhCopy)
    $hAsi=[RadioModuleFixture]::LoadLibrary($asiCopy)
    if($hVh -eq [IntPtr]::Zero -or $hAsi -eq [IntPtr]::Zero){throw 'Cannot load shadow-copy test modules.'}
    try {
        if(@(Get-RadioHosts $shadowMods -PluginOnly -GamePid $PID).Count -ne 1){throw 'Shadow-copied plugin host was not matched via ViceHook.dll directory.'}
        if(@(Get-RadioHosts (Join-Path $fixture 'other') -PluginOnly -GamePid $PID).Count){throw 'Unrelated installation matched shadow-copied plugin.'}
    } finally {
        if($hAsi -ne [IntPtr]::Zero){$null=[RadioModuleFixture]::FreeLibrary($hAsi)}
        if($hVh -ne [IntPtr]::Zero){$null=[RadioModuleFixture]::FreeLibrary($hVh)}
    }
    Write-Output 'PASS shadow-copy host discovery: matches via ViceHook.dll folder and rejects unrelated paths.'

    $vodkaDir=Join-Path $fixture 'vodka-test'
    $null=New-Item -ItemType Directory -Path (Join-Path $vodkaDir 'mods') -Force
    Set-Content -LiteralPath (Join-Path $vodkaDir 'vodka.exe') -Value 'fixture only'
    Set-Content -LiteralPath (Join-Path $vodkaDir 'mods\ViceHook.dll') -Value 'loader fixture'
    [IO.File]::WriteAllBytes((Join-Path $vodkaDir 'xinput1_4.dll'),[Text.Encoding]::Unicode.GetBytes('ViceHook.dll'))
    $vodkaOutput=(& $installer -GameRoot $vodkaDir | Out-String)
    if($vodkaOutput -notmatch 'Detected target: VODKA' -or $vodkaOutput -notmatch 'WARNING: Conflicting ViceHook xinput1_4\.dll'){
        throw "VODKA install did not report target or xinput1_4.dll conflict warning: $vodkaOutput"
    }
    & (Join-Path $package 'Uninstall.ps1') -GameRoot $vodkaDir|Out-Null

    $parentMods=Join-Path $fixture 'parent-escape'
    $nestedVodka=Join-Path $parentMods 'vodka'
    $null=New-Item -ItemType Directory -Path (Join-Path $parentMods 'mods'),(Join-Path $nestedVodka 'mods') -Force
    Set-Content -LiteralPath (Join-Path $parentMods 'mods\ViceHook.dll') -Value 'parent loader'
    Set-Content -LiteralPath (Join-Path $nestedVodka 'vodka.exe') -Value 'fixture only'
    $escaped=$false;try{Resolve-RadioLayout $nestedVodka|Out-Null}catch{$escaped=$true}
    if(-not$escaped){throw 'Resolve-RadioLayout escaped past a launcher root without ViceHook.dll.'}
    Write-Output 'PASS VODKA layout detection, xinput1_4.dll conflict warning, and launcher boundary enforcement.'
    $tampered=Join-Path $package 'mods\PoliceRadioDS4\Start-Radio.ps1'
    Add-Content -LiteralPath $tampered -Value '# tamper fixture'
    $refused=$false;try{& $installer -GameRoot $game|Out-Null}catch{$refused=$true}
    if(-not$refused){throw 'Modified release file accepted.'}
    & (Join-Path $package 'Uninstall.ps1') -GameRoot $game|Out-Null
    if(Test-Path -LiteralPath (Join-Path $game 'mods\PoliceRadioDS4.asi')){throw 'Release uninstaller left plugin.'}
    if((Get-FileHash -LiteralPath $settings).Hash-ne$settingsHash-or(Get-FileHash -LiteralPath (Join-Path $game 'mods\Other.asi')).Hash-ne$otherHash){throw 'Uninstall changed settings or another mod.'}
    Write-Output 'PASS public release: automatic defaults, verified backup, settings preservation, tamper rejection, minimal files and safe uninstall.'
} finally {
    $resolved=[IO.Path]::GetFullPath($fixture)
    $prefix=[IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\')+'\PoliceRadioDS4-release-test-'
    if(-not$resolved.StartsWith($prefix,[StringComparison]::OrdinalIgnoreCase)){throw 'Refusing cleanup outside this test fixture.'}
    Remove-Item -LiteralPath $resolved -Recurse -Force
}
