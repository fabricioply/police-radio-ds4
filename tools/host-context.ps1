function Test-IsLauncherRoot([string]$Directory) {
    $markers = @('vodka.exe', 'vodka-launcher.exe', 'bin\larp.exe', 'AmericasLauncher.exe', 'victory.exe', 'leila.exe')
    foreach ($marker in $markers) {
        if (Test-Path -LiteralPath (Join-Path $Directory $marker) -PathType Leaf) { return $true }
    }
    $folderName = [IO.Path]::GetFileName($Directory)
    if ($folderName -and $folderName -ine 'bin' -and (Test-Path -LiteralPath (Join-Path $Directory 'larp.exe') -PathType Leaf)) {
        return $true
    }
    return $false
}

function Test-IsViceHookXInputProxy([string]$FilePath) {
    if (-not (Test-Path -LiteralPath $FilePath -PathType Leaf)) { return $false }
    try {
        $info = Get-Item -LiteralPath $FilePath -ErrorAction Stop
        if ($info.Length -le 0 -or $info.Length -gt 2097152) { return $false }
        $bytes = [IO.File]::ReadAllBytes($FilePath)
        $text = [Text.Encoding]::Unicode.GetString($bytes)
        return ($text -match 'ViceHook\.dll')
    } catch {
        return $false
    }
}

function Get-LauncherContext([string]$ModDirectory) {
    $parent = Split-Path -Parent $ModDirectory
    $kind = 'ViceHook'
    $vodkaConflict = $null
    if ($parent) {
        if ((Test-Path -LiteralPath (Join-Path $parent 'vodka.exe') -PathType Leaf) -or
            (Test-Path -LiteralPath (Join-Path $parent 'vodka-launcher.exe') -PathType Leaf)) {
            $kind = 'VODKA'
            $proxy = Join-Path $parent 'xinput1_4.dll'
            if (Test-IsViceHookXInputProxy $proxy) { $vodkaConflict = $proxy }
        } elseif ((Test-Path -LiteralPath (Join-Path $parent 'bin\larp.exe') -PathType Leaf) -or
                  (Test-Path -LiteralPath (Join-Path $parent 'larp.exe') -PathType Leaf)) {
            $kind = 'LARP'
        }
    }
    return [pscustomobject]@{
        LauncherKind        = $kind
        LauncherRoot        = $parent
        VodkaXInputConflict = $vodkaConflict
    }
}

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
        if($candidates.Count -eq 1){
            $modDir = $candidates[0]
            $context = Get-LauncherContext $modDir
            return [pscustomobject]@{
                ModDirectory        = $modDir
                HasLoader           = (Test-Path -LiteralPath (Join-Path $modDir 'ViceHook.dll') -PathType Leaf)
                LauncherKind        = $context.LauncherKind
                LauncherRoot        = $context.LauncherRoot
                VodkaXInputConflict = $context.VodkaXInputConflict
            }
        }
        if(Test-IsLauncherRoot $current){
            throw 'This launcher folder does not have ViceHook.dll in its mods/plugins folder yet. Install ViceHook.dll into its mods folder first.'
        }
        $current=Split-Path -Parent $current
    }
    throw 'Choose the game folder or the actual mods/plugins folder containing the compatible ViceHook.dll loader.'
}

function Get-RadioHosts([string]$ModDirectory,[switch]$PluginOnly,[int]$GamePid=0) {
    $expectedPlugin=[IO.Path]::GetFullPath((Join-Path $ModDirectory 'PoliceRadioDS4.asi'))
    $expectedLoader=[IO.Path]::GetFullPath((Join-Path $ModDirectory 'ViceHook.dll'))
    $processes=if($GamePid -gt 0){Get-Process -Id $GamePid -ErrorAction SilentlyContinue}else{Get-Process}
    foreach($process in $processes) {
        try {
            $hasExactPlugin=$false
            $hasExactLoader=$false
            $hasShadowPlugin=$false
            foreach($module in $process.Modules) {
                $file=$module.FileName
                if($file -ieq $expectedPlugin){$hasExactPlugin=$true;break}
                if($file -ieq $expectedLoader){$hasExactLoader=$true}
                if([IO.Path]::GetFileName($file) -ieq 'PoliceRadioDS4.asi'){$hasShadowPlugin=$true}
            }
            if($PluginOnly) {
                if($hasExactPlugin -or ($hasExactLoader -and $hasShadowPlugin)){$process}
            } else {
                if($hasExactPlugin -or $hasExactLoader){$process}
            }
        } catch { continue }
    }
}
