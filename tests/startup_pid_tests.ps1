$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$fixture=Join-Path ([IO.Path]::GetTempPath()) ('PoliceRadioDS4-startup-'+[guid]::NewGuid().ToString('N'))
$data=Join-Path $fixture 'plugins\PoliceRadioDS4'
$null=New-Item -ItemType Directory -Path $data -Force
try {
    Copy-Item -LiteralPath (Join-Path $project 'tools\start-radio.ps1') -Destination (Join-Path $data 'Start-Radio.ps1')
    Copy-Item -LiteralPath (Join-Path $project 'tools\host-context.ps1') -Destination (Join-Path $data 'HostContext.ps1')
    # This harmless executable only prints its arguments; no controller or game I/O.
    Copy-Item -LiteralPath (Join-Path $project 'build\Setup.Tests.exe') -Destination (Join-Path $data 'ds4-radio.exe')
    '{"audioBackend":"ds4windows","detectionMode":"auto","gain":0.5,"autostart":true}'|Set-Content -LiteralPath (Join-Path $data 'settings.json')
    $hostPid=$PID
    & powershell.exe -NoProfile -NonInteractive -ExecutionPolicy RemoteSigned -File (Join-Path $data 'Start-Radio.ps1') -Automatic -GamePid $hostPid -ExpectedGeneration 123
    $code=$LASTEXITCODE
    $log=Get-Content -LiteralPath (Join-Path $data 'receiver.log') -Raw
    if($code -ne 0 -or $log -notmatch "--pid $hostPid " -or $log -notmatch '--expected-generation 123'){
        throw "Explicit plugin PID/generation startup was blocked before reaching worker: $log"
    }
    Write-Output 'PASS automatic startup reaches worker using explicit host PID and generation without module enumeration.'
} finally {
    $resolved=[IO.Path]::GetFullPath($fixture)
    $allowed=[IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\')+'\PoliceRadioDS4-startup-'
    if(-not $resolved.StartsWith($allowed,[StringComparison]::OrdinalIgnoreCase)){throw 'Unsafe test cleanup target.'}
    Remove-Item -LiteralPath $resolved -Recurse -Force
}
