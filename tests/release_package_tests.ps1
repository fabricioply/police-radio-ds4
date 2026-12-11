$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$fixture=Join-Path ([IO.Path]::GetTempPath()) ('PoliceRadioDS4-release-test-'+[guid]::NewGuid().ToString('N'))
$null=New-Item -ItemType Directory -Path $fixture
try {
    & (Join-Path $project 'tools\build-release.ps1') -OutputDirectory $fixture -SkipArchive|Out-Null
    $package=Join-Path $fixture 'police-radio-ds4-v0.7.0-alpha.2-win-x64'
    if(-not(Test-Path -LiteralPath (Join-Path $package 'Setup.exe'))){throw 'Optional graphical installer is missing.'}
    & (Join-Path $project 'build\Setup.Tests.exe') --release-package $package
    if($LASTEXITCODE-ne0){throw 'GUI engine failed the full release install/update/remove round trip.'}
    $game=Join-Path $fixture 'game'
    $null=New-Item -ItemType Directory -Path (Join-Path $game 'bin'),(Join-Path $game 'mods')
    Set-Content -LiteralPath (Join-Path $game 'bin\larp.exe') -Value 'fixture only'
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
