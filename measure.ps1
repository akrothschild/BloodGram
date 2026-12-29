$ErrorActionPreference='Stop'
$watch=[Diagnostics.Stopwatch]::StartNew()
$p=Start-Process -FilePath "$PSScriptRoot\release-media\BloodGram.exe" -ArgumentList '--offline-benchmark' -PassThru -WindowStyle Hidden
$ready=$null
while(!$p.HasExited -and $watch.ElapsedMilliseconds -lt 10000){
    if([Threading.EventWaitHandle]::TryOpenExisting("Local\BloodGramBench$($p.Id)",[ref]$ready)){break}
    Start-Sleep -Milliseconds 5
}
if(!$ready){throw "No first frame signal (exit $($p.ExitCode))"}
$ms=$watch.ElapsedMilliseconds
$ready.Dispose()
$p.Refresh()
$cpu=$p.TotalProcessorTime
$modules=$p.Modules | Where-Object ModuleName -In 'bg.dll','libcrypto-3-x64.dll','libssl-3-x64.dll','libz.dll','tdjson.dll','msvcp140.dll','vcruntime140.dll','vcruntime140_1.dll'
$modules | ForEach-Object FileName
Start-Sleep -Seconds 5
$p.Refresh()
[PSCustomObject]@{FirstFrameMs=$ms;WorkingSetMiB=[Math]::Round($p.WorkingSet64/1MB,2);CpuMsOver5s=($p.TotalProcessorTime-$cpu).TotalMilliseconds}
$p.WaitForExit()
if($p.ExitCode){throw "Benchmark exited $($p.ExitCode)"}


