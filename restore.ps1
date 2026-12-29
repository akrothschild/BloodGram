# Run in a separate PowerShell 7 process on Windows x64.
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
foreach($dir in '.tools','client/native','release-media'){New-Item -ItemType Directory -Force $dir | Out-Null}
function Get-VerifiedArchive($Url,$File,$Sha256) {
    if(!(Test-Path -LiteralPath $File)){Invoke-WebRequest -Uri $Url -OutFile $File}
    if((Get-FileHash -LiteralPath $File).Hash -ne $Sha256){throw "Unexpected archive hash for $File"}
}
if(!(Test-Path .tools/bin/blood.exe)){
    Get-VerifiedArchive 'https://github.com/anomalyco/blood/releases/download/v0.0.26/blood-0.0.26-windows-x86_64.zip' '.tools/blood.zip' '99CE754484151E748BB0A02D67C5E2889C25BA56F1B1A805A28BC4D96D3F3CBB'
    tar.exe -xf .tools/blood.zip -C .tools
    if($LASTEXITCODE){throw 'Blood extraction failed'}
}
if(!(Test-Path .tools/llvm/bin/clang.exe)){
    Get-VerifiedArchive 'https://github.com/llvm/llvm-project/releases/download/llvmorg-20.1.8/LLVM-20.1.8-win64.exe' '.tools/llvm.exe' '3197846A2B19063687DD56E93E34CD941E3548D907F23A6131571321BDF9FE7B'
    & 7z.exe x -y .tools/llvm.exe '-o.tools\llvm' 'bin\clang.exe' 'bin\lld-link.exe' 'bin\*.dll' 'lib\clang\*'
    if($LASTEXITCODE){throw 'LLVM extraction failed'}
}
Get-VerifiedArchive 'https://api.nuget.org/v3-flatcontainer/tdlib.native.win-x64/1.8.72/tdlib.native.win-x64.1.8.72.nupkg' '.tools/win.zip' '4B5F600654E90EC284DE853874E75745D1F7C89F9E16972166CB2A45A726FD00'
tar.exe -xf .tools/win.zip -C release-media --strip-components 3 runtimes/win-x64/native
if($LASTEXITCODE){throw 'TDLib extraction failed'}
tar.exe -xOf .tools/win.zip LICENSE.txt | Set-Content release-media/TDLib-LICENSE.txt
$crt='C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Redist\MSVC\14.44.35112\x64\Microsoft.VC143.CRT'
Copy-Item "$crt/msvcp140.dll","$crt/vcruntime140.dll","$crt/vcruntime140_1.dll" release-media
Get-Content native/qrcodegen.c -First 22 | Set-Content release-media/QR-LICENSE.txt
& .tools/bin/blood.exe --version

Get-VerifiedArchive 'https://github.com/pytgcalls/ntgcalls/releases/download/v3.0.7/ntgcalls.windows-x86_64-shared_libs.zip' '.tools/calls.zip' '6141E736BA7FA718917B411893209D9266F11B26D0FB6560D3720D25264B48D4'
tar.exe -xf .tools/calls.zip -C release-media --strip-components 1 lib/ntgcalls.dll
if($LASTEXITCODE){throw 'Voice DLL extraction failed'}
tar.exe -xf .tools/calls.zip -C client/native --strip-components 1 lib/ntgcalls.lib
if($LASTEXITCODE){throw 'Voice import library extraction failed'}
tar.exe -xOf .tools/calls.zip LICENSE | Set-Content release-media/Calls-LICENSE.txt
tar.exe -xOf .tools/calls.zip THIRD_PARTY_NOTICES.md | Set-Content release-media/Calls-NOTICES.md
Get-VerifiedArchive 'https://github.com/GyanD/codexffmpeg/releases/download/9.1/ffmpeg-9.1-essentials_build.zip' '.tools/ffmpeg.zip' 'B9BBBB3ACECE000CBEEC994F856649354E52C773807841E78908374B24D658FD'
tar.exe -xf .tools/ffmpeg.zip -C release-media --strip-components 2 ffmpeg-9.1-essentials_build/bin/ffmpeg.exe
if($LASTEXITCODE){throw 'FFmpeg extraction failed'}
tar.exe -xOf .tools/ffmpeg.zip ffmpeg-9.1-essentials_build/LICENSE | Set-Content release-media/FFmpeg-LICENSE.txt
Get-VerifiedArchive 'https://files.pythonhosted.org/packages/f9/ca/9b47a54a0553ba4ee1eb57ad279c23ce4e01c30638da5f2a1e4bee4dc357/rlottie_python-1.3.8-cp37-abi3-win_amd64.whl' '.tools/rlottie.zip' 'C89F0701FE207D734B6E669F9A4C8779B2D5CD6A015BAA59023A66A4F3923EC1'
tar.exe -xf .tools/rlottie.zip -C release-media --strip-components 1 rlottie_python/rlottie.dll
if($LASTEXITCODE){throw 'rlottie extraction failed'}
tar.exe -xOf .tools/rlottie.zip rlottie_python-1.3.8.dist-info/LICENSE | Set-Content release-media/rlottie-wrapper-LICENSE.txt
Copy-Item native/rlottie-*.txt,native/JSON-LICENSE.txt release-media



Copy-Item native/OpenSSL-LICENSE.txt,native/zlib-LICENSE.txt release-media
