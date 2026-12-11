param([Parameter(Mandatory=$true)][ValidateRange(1,2147483647)][int]$GamePid)
$ErrorActionPreference='Stop'
if(-not ('PoliceRadioStatusClock' -as [type])) {
    Add-Type -TypeDefinition 'public static class PoliceRadioStatusClock { [System.Runtime.InteropServices.DllImport("kernel32.dll")] public static extern ulong GetTickCount64(); }'
}
$name='Local\PoliceRadioDS4-v4-'+$GamePid
$mapping=[IO.MemoryMappedFiles.MemoryMappedFile]::OpenExisting($name,[IO.MemoryMappedFiles.MemoryMappedFileRights]::Read)
try {
    $view=$mapping.CreateViewAccessor(0,68416,[IO.MemoryMappedFiles.MemoryMappedFileAccess]::Read)
    try {
        if($view.ReadInt32(0)-ne0x34524450-or$view.ReadInt32(4)-ne4){throw 'Unexpected radio IPC header'}
        function Read-RadioText([long]$Offset,[int]$Length) {
            $bytes=[byte[]]::new($Length);$null=$view.ReadArray($Offset,$bytes,0,$Length)
            $end=[Array]::IndexOf($bytes,[byte]0);if($end-lt0){$end=$Length}
            [Text.Encoding]::UTF8.GetString($bytes,0,$end)
        }
        $telemetry=67648;$heartbeat=$view.ReadInt64(16);$age=$null
        if($heartbeat-ne0){$age=[long][PoliceRadioStatusClock]::GetTickCount64()-$heartbeat}
        $errorCode=[BitConverter]::ToUInt32([BitConverter]::GetBytes($view.ReadInt32($telemetry+12)),0)
        [ordered]@{
            gamePid=$GamePid;ipcVersion=4;installed=$view.ReadInt32(32);ready=$view.ReadInt32(12)
            enabled=$view.ReadInt32(8);stopped=$view.ReadInt64(56);exclusive=$view.ReadInt32(36)
            heartbeatAgeMs=$age;workerPid=$view.ReadInt32($telemetry+4);workerState=$view.ReadInt32($telemetry+8)
            volumePercent=$view.ReadInt32($telemetry);captured=$view.ReadInt64(40);played=$view.ReadInt64($telemetry+24)
            controllerSpeaker=$view.ReadInt32($telemetry+708)
            workerEpoch=$view.ReadInt64($telemetry+712);backendMode=$view.ReadInt32($telemetry+720)
            dropped=$view.ReadInt64($telemetry+40);waits=$view.ReadInt64($telemetry+48)
            peakPermille=$view.ReadInt32($telemetry+16);paddingFrames=$view.ReadInt32($telemetry+20)
            hresult=('0x'+$errorCode.ToString('X8'));endpoint=(Read-RadioText ($telemetry+56) 256)
            error=(Read-RadioText ($telemetry+312) 192);detection=(Read-RadioText ($telemetry+516) 192)
        }|ConvertTo-Json
    } finally {$view.Dispose()}
} finally {$mapping.Dispose()}
