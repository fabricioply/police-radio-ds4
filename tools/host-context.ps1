function Resolve-RadioLayout([string]$Selected) {
    $current=[IO.Path]::GetFullPath($Selected.Trim().Trim('"'))
    if(Test-Path -LiteralPath $current -PathType Leaf){$current=Split-Path -Parent $current}
    if(-not(Test-Path -LiteralPath $current -PathType Container)){throw 'Selected folder does not exist.'}
    if($current.Length -gt [IO.Path]::GetPathRoot($current).Length){$current=$current.TrimEnd('\','/')}
    for($depth=0;$depth -lt 4 -and $current;$depth++) {
        $candidates=@()
        if((Test-Path -LiteralPath (Join-Path $current 'ViceHook.dll') -PathType Leaf) -or
           (Test-Path -LiteralPath (Join-Path $current 'PoliceRadioDS4.asi') -PathType Leaf)){$candidates=@($current)}
        else {
            foreach($name in @('mods','plugins','asi')) {
                $child=Join-Path $current $name
                if((Test-Path -LiteralPath (Join-Path $child 'ViceHook.dll') -PathType Leaf) -or
                   (Test-Path -LiteralPath (Join-Path $child 'PoliceRadioDS4.asi') -PathType Leaf)){$candidates+= $child}
            }
        }
        if($candidates.Count -gt 1){throw 'Multiple mod folders found. Select the exact folder containing ViceHook.dll.'}
        if($candidates.Count -eq 1){return [pscustomobject]@{ModDirectory=$candidates[0];HasLoader=(Test-Path -LiteralPath (Join-Path $candidates[0] 'ViceHook.dll') -PathType Leaf)}}
        $current=Split-Path -Parent $current
    }
    throw 'Choose the game folder or the actual mods/plugins folder containing the compatible ViceHook.dll loader.'
}

function Get-RadioHosts([string]$ModDirectory,[switch]$PluginOnly,[int]$GamePid=0) {
    $paths=@([IO.Path]::GetFullPath((Join-Path $ModDirectory 'PoliceRadioDS4.asi')))
    if(-not $PluginOnly){$paths+= [IO.Path]::GetFullPath((Join-Path $ModDirectory 'ViceHook.dll'))}
    $processes=if($GamePid -gt 0){Get-Process -Id $GamePid -ErrorAction SilentlyContinue}else{Get-Process}
    foreach($process in $processes) {
        try {
            foreach($module in $process.Modules) {
                if($paths -contains $module.FileName){$process;break}
            }
        } catch { continue }
    }
}
