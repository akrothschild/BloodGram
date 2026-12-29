param([string]$Cache)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-Location $PSScriptRoot
$work=New-Item -ItemType Directory -Path (Join-Path $PSScriptRoot ([Guid]::NewGuid().ToString()))
function Install-MediaFile($Name,$Url,$Digest,$Member,$FileHash) {
    $file=Split-Path -Leaf $Member
    if((Test-Path -LiteralPath $file) -and (Get-FileHash -LiteralPath $file).Hash -eq $FileHash){return}
    if($Cache){$zip=Join-Path $Cache $Name}
    else{
        $zip=Join-Path $work.FullName $Name
        Write-Host "Downloading $file from $Url"
        Invoke-WebRequest -UseBasicParsing -Uri $Url -OutFile $zip
    }
    if((Get-FileHash -LiteralPath $zip).Hash -ne $Digest){throw "Unexpected archive hash for $file"}
    tar.exe -xf $zip -C $work.FullName $Member
    if($LASTEXITCODE){throw "Cannot extract $file"}
    $path=Join-Path $work.FullName $Member
    if((Get-FileHash -LiteralPath $path).Hash -ne $FileHash){throw "Unexpected hash for $file"}
    Copy-Item -LiteralPath $path -Destination $PSScriptRoot -Force
}
try {
    Install-MediaFile 'calls.zip' 'https://github.com/pytgcalls/ntgcalls/releases/download/v3.0.7/ntgcalls.windows-x86_64-shared_libs.zip' '6141E736BA7FA718917B411893209D9266F11B26D0FB6560D3720D25264B48D4' 'lib/ntgcalls.dll' 'B5396757E047616D008EF385DCC39CD09B276F745FC2E7610E470EF9660567EA'
    Install-MediaFile 'ffmpeg.zip' 'https://github.com/GyanD/codexffmpeg/releases/download/9.1/ffmpeg-9.1-essentials_build.zip' 'B9BBBB3ACECE000CBEEC994F856649354E52C773807841E78908374B24D658FD' 'ffmpeg-9.1-essentials_build/bin/ffmpeg.exe' 'ED8F66CB877087A96F5BBB40A2944F0E764F2AD8870D5CB647360D912E62BC07'
    Write-Host 'Media dependencies verified. Open BloodGram.exe.'
} finally {
    if($work.Parent.FullName -eq $PSScriptRoot -and $work.Name -match '^[a-f0-9-]{36}$'){
        Remove-Item -LiteralPath $work.FullName -Recurse -Force
    }
}
