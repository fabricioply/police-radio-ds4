$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$fixture = Join-Path $project ('.superpowers\package-test-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path (Join-Path $fixture 'bin'),(Join-Path $fixture 'mods')
Set-Content -LiteralPath (Join-Path $fixture 'bin\OtherRuntime.exe') -Value 'fixture only'
Set-Content -LiteralPath (Join-Path $fixture 'mods\ViceHook.dll') -Value 'preserve ViceHook'
Set-Content -LiteralPath (Join-Path $fixture 'mods\Kerosene.asi') -Value 'preserve other mod'
$before = (Get-FileHash -LiteralPath (Join-Path $fixture 'mods\Kerosene.asi')).Hash
$endpoint = '{0.0.0.00000000}.{11111111-1111-1111-1111-111111111111}'
& (Join-Path $project 'tools\install-radio.ps1') -LarpRoot $fixture -EndpointId $endpoint
if (-not (Test-Path -LiteralPath (Join-Path $fixture 'mods\PoliceRadioDS4\JSON-LICENSE.txt'))) { throw 'Missing bundled JSON license' }
if (-not (Test-Path -LiteralPath (Join-Path $fixture 'mods\PoliceRadioDS4\ds4-native-audio.exe'))) { throw 'Missing native backend' }
$settings = Join-Path $fixture 'mods\PoliceRadioDS4\settings.json'
$config = Get-Content -LiteralPath $settings -Raw | ConvertFrom-Json
$config.gain = 0.3
$config | Add-Member -NotePropertyName autostart -NotePropertyValue $false -Force
$config | ConvertTo-Json | Set-Content -LiteralPath $settings
& powershell.exe -NoProfile -NonInteractive -File (Join-Path $fixture 'mods\PoliceRadioDS4\Start-Radio.ps1') -Automatic
if ($LASTEXITCODE -ne 0) { throw 'Disabled autostart must exit quietly without requiring a running game' }
$configHash = (Get-FileHash -LiteralPath $settings).Hash
& (Join-Path $project 'tools\install-radio.ps1') -LarpRoot $fixture -EndpointId $endpoint
if ((Get-FileHash -LiteralPath $settings).Hash -ne $configHash) { throw 'Reinstall changed existing settings' }
Set-Content -LiteralPath (Join-Path $fixture 'mods\PoliceRadioDS4\keep.txt') -Value 'not owned'
& (Join-Path $project 'tools\uninstall-radio.ps1') -LarpRoot $fixture
if (Test-Path -LiteralPath (Join-Path $fixture 'mods\PoliceRadioDS4.asi')) { throw 'Plugin remained installed' }
if (Test-Path -LiteralPath (Join-Path $fixture 'mods\PoliceRadioDS4\ds4-radio.exe')) { throw 'Receiver remained installed' }
if (Test-Path -LiteralPath (Join-Path $fixture 'mods\PoliceRadioDS4\ds4-native-audio.exe')) { throw 'Native receiver remained installed' }
if (-not (Test-Path -LiteralPath $settings)) { throw 'Uninstall deleted preserved settings' }
if (-not (Test-Path -LiteralPath (Join-Path $fixture 'mods\PoliceRadioDS4\keep.txt'))) { throw 'Uninstall removed unowned file' }
if ((Get-FileHash -LiteralPath (Join-Path $fixture 'mods\Kerosene.asi')).Hash -ne $before) { throw 'Other mod changed' }
if ((Get-Content -LiteralPath (Join-Path $fixture 'mods\ViceHook.dll') -Raw).Trim() -ne 'preserve ViceHook') { throw 'ViceHook changed' }
$rejected = $false
try { & (Join-Path $project 'tools\install-radio.ps1') -LarpRoot (Join-Path $fixture 'missing') -EndpointId $endpoint } catch { $rejected = $true }
if (-not $rejected) { throw 'Invalid installation accepted' }
Write-Output 'PASS package install/reinstall/uninstall preserve other mods and user settings; invalid root rejected.'
