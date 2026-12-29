param([switch]$Quick,[switch]$Check,[switch]$Stress)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$vc="C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Tools\MSVC\14.44.35207"
$sdk="C:\Program Files (x86)\Windows Kits\10"
$bin="$vc\bin\Hostx64\x64"
$env:LIB="$vc\lib\x64;$sdk\Lib\10.0.26100.0\um\x64;$sdk\Lib\10.0.26100.0\ucrt\x64"
$env:INCLUDE="$vc\include;$sdk\Include\10.0.26100.0\um;$sdk\Include\10.0.26100.0\shared;$sdk\Include\10.0.26100.0\ucrt"
$env:PATH="$PWD\release-media;$PWD\.tools\llvm\bin;$bin;$env:PATH"
$env:BLOOD_DB="$env:TEMP/BloodGram-0.3-db"
$env:LOCALAPPDATA="$PWD/.tools"
$env:TEMP="$PWD/.tools"
$env:TMP=$env:TEMP
$env:BLOOD_JOBS=3
$blood="$PWD/.tools/bin/blood.exe"
function Invoke-BloodTool {
    & $blood @args
    if ($LASTEXITCODE) {throw "Blood exited $LASTEXITCODE"}
}
if($Stress){
    Set-Location client
    Invoke-BloodTool build client.stress.main --release -o ../release-media/stress.exe
    & ../assets/embed.ps1 ../release-media/stress.exe
    & ../stress.ps1
    exit
}
if($Check){Set-Location client; Invoke-BloodTool check --all-errors;exit}
cl.exe /DNDEBUG /nologo /LD /MT /utf-8 /EHsc /O2 /std:c++17 /Fo.tools\ native\bridge.cpp native\qrcodegen.c /link /OUT:release-media\bg.dll /IMPLIB:client\native\bg.lib user32.lib gdi32.lib crypt32.lib bcrypt.lib shell32.lib comdlg32.lib gdiplus.lib dwmapi.lib ole32.lib winmm.lib client\native\ntgcalls.lib delayimp.lib /DELAYLOAD:ntgcalls.dll
if($LASTEXITCODE){throw 'Native build failed'}
Set-Location client
Invoke-BloodTool check
if(!$Quick){
    Invoke-BloodTool lint
    $env:BLOOD_TEST_COHORT='0'
    Invoke-BloodTool test
    Invoke-BloodTool build client.smoke.main -o ../release-media/verify.exe
    & ../assets/embed.ps1 ../release-media/verify.exe
    & ../fixtures.ps1
    Set-Location "$PSScriptRoot/client"
    & ../release-media/verify.exe
    if($LASTEXITCODE){throw 'Offline checks failed'}
}
Invoke-BloodTool build client.main --release -o ../release-media/BloodGram.exe
editbin.exe /NOLOGO /SUBSYSTEM:WINDOWS ../release-media/BloodGram.exe
if($LASTEXITCODE){throw 'Subsystem failed'}
& ../assets/embed.ps1 ../release-media/BloodGram.exe







