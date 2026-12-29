$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
Add-Type 'using System; using System.Runtime.InteropServices; public class GuiCounts { [DllImport("user32.dll")] public static extern uint GetGuiResources(IntPtr h, uint kind); }'
$p=Start-Process -FilePath "$PWD/release-media/stress.exe" -WorkingDirectory "$PWD/client" -WindowStyle Hidden -PassThru
$t=[Diagnostics.Stopwatch]::StartNew()
$rows=while(!$p.HasExited){
    $p.Refresh()
    if($p.HasExited){break}
    [PSCustomObject]@{sec=[math]::Round($t.Elapsed.TotalSeconds,2);privateMiB=[math]::Round($p.PrivateMemorySize64/1MB,2);workingMiB=[math]::Round($p.WorkingSet64/1MB,2);handles=$p.HandleCount;gdi=[GuiCounts]::GetGuiResources($p.Handle,0);user=[GuiCounts]::GetGuiResources($p.Handle,1);threads=$p.Threads.Count}
    Start-Sleep -Milliseconds 250
}
$rows | Export-Csv .tools/stress.csv -NoTypeInformation
$rows | Select-Object -Last 4 | Format-Table
if($p.ExitCode){throw "Stress failure $($p.ExitCode)"}
