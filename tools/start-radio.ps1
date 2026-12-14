param([switch]$Stop,[switch]$Mirror,[switch]$Automatic,[UInt64]$ExpectedGeneration=0,[int]$GamePid=0)
$ErrorActionPreference = 'Stop'
try {
    if (-not $Stop) {
        $settings = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'settings.json') -Raw | ConvertFrom-Json
        # Older settings files omit autostart; the default is enabled.
        if ($Automatic -and $settings.autostart -eq $false) { exit 0 }
    }
    . (Join-Path $PSScriptRoot 'HostContext.ps1')
    $modDirectory=Split-Path -Parent $PSScriptRoot
    if($Automatic -and $GamePid -gt 0 -and $ExpectedGeneration -gt 0) {
        # The plugin supplies its own PID. The receiver validates the shared
        # memory header and generation before accessing any controller/audio.
        # External module enumeration is not a reliable startup prerequisite.
        $games=@(Get-Process -Id $GamePid -ErrorAction SilentlyContinue)
    } else {
        $games=@(Get-RadioHosts $modDirectory -PluginOnly -GamePid $GamePid)
    }
    if($games.Count -ne 1){throw 'Load a save with PoliceRadioDS4.asi enabled in this installation (exactly one matching host required).'}
    $nativeWorker = Join-Path $PSScriptRoot 'ds4-native-audio.exe'
    $legacyWorker = Join-Path $PSScriptRoot 'ds4-radio.exe'
    if ($Stop) { $stopWorker=$legacyWorker; if(Test-Path -LiteralPath $nativeWorker){$stopWorker=$nativeWorker}; & $stopWorker --pid $games[0].Id --stop; exit $LASTEXITCODE }
    $backend='auto'
    if ($null -ne $settings.audioBackend) { $backend=[string]$settings.audioBackend }
    if ($backend -notin @('auto','native','usb','ds4windows')) { throw 'audioBackend must be auto, native, usb or ds4windows.' }
    $worker=$nativeWorker
    if($backend -eq 'ds4windows' -or $backend -eq 'usb'){$worker=$legacyWorker}
    if(-not(Test-Path -LiteralPath $worker -PathType Leaf)){throw 'Selected radio backend executable is missing. Rebuild/install the complete package.'}
    $detectionMode = 'auto'
    if ($null -ne $settings.detectionMode) { $detectionMode = [string]$settings.detectionMode }
    if ($detectionMode -notin @('auto','manual')) { throw 'detectionMode must be auto or manual.' }
    if ($backend -eq 'ds4windows' -and $detectionMode -eq 'manual' -and $settings.endpointId -notmatch '^\{0\.0\.0\.00000000\}\.\{[0-9a-fA-F-]{36}\}$') { throw 'Set an explicit controller endpoint ID for manual routing.' }
    $gain = [float]$settings.gain
    if ([float]::IsNaN($gain) -or [float]::IsInfinity($gain) -or $gain -lt 0 -or $gain -gt 1) { throw 'Gain must be between zero and one.' }
    $radioArgs = @('--pid',[string]$games[0].Id,'--gain',$gain.ToString([Globalization.CultureInfo]::InvariantCulture))
    if ($ExpectedGeneration -ne 0) { $radioArgs += @('--expected-generation',$ExpectedGeneration.ToString([Globalization.CultureInfo]::InvariantCulture)) }
    if ($backend -eq 'auto' -or ($backend -eq 'ds4windows' -and $detectionMode -eq 'auto')) {
        if($backend -eq 'auto'){$radioArgs += '--auto-backend'}else{$radioArgs += '--auto-detect'}
        if ($null -ne $settings.controllerSlot) {
            $slot=0
            if (-not [int]::TryParse([string]$settings.controllerSlot,[ref]$slot) -or $slot -lt 1 -or $slot -gt 8) { throw 'controllerSlot must be an integer from one to eight.' }
            $radioArgs += @('--controller-slot',[string]$slot)
        }
    } elseif($backend -eq 'usb') { $radioArgs += '--auto-usb' }
    elseif($backend -eq 'ds4windows') { $radioArgs += @('--endpoint-id',[string]$settings.endpointId) }
    if ($Mirror) { $radioArgs += '--mirror' }
    if ($Automatic) {
        $radioArgs += '--automatic'
        # A plugin reload makes the previous receiver exit. Give it time to
        # release its mutex; never launch a second active receiver.
        $workerName=[IO.Path]::GetFileNameWithoutExtension($worker)
        $previous = @(Get-Process -Name $workerName -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $worker })
        # The supervisor can spend eight seconds draining a retiring worker.
        # Never silently abandon the new generation after only three seconds.
        foreach ($process in $previous) { if (-not $process.WaitForExit(13000)) { throw 'Previous audio supervisor did not retire; automatic routing could not restart.' } }
        & $worker @radioArgs *> (Join-Path $PSScriptRoot 'receiver.log')
    } else {
        Write-Output 'Police Radio DS4. Close this console or use Stop Radio to restore radio to the main output.'
        & $worker @radioArgs
    }
    exit $LASTEXITCODE
} catch {
    if ($Automatic) { $_ | Out-String | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'receiver.log'); exit 1 }
    Write-Error $_; exit 1
}
