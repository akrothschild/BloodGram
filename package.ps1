$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$folder='packages/BloodGram-0.4.0-win-x64'
New-Item -ItemType Directory -Force $folder | Out-Null
$names=@('BloodGram.exe','bg.dll','tdjson.dll','libcrypto-3-x64.dll','libssl-3-x64.dll','libz.dll','msvcp140.dll','vcruntime140.dll','vcruntime140_1.dll','rlottie.dll')
foreach($name in $names){Copy-Item -LiteralPath "release-media/$name" -Destination $folder}
Copy-Item release-media/*-LICENSE.txt,release-media/rlottie-*.txt,release-media/Calls-NOTICES.md,README.md,Setup-Media.ps1 -Destination $folder
$files=Get-ChildItem $folder -File
if($files | Where-Object {$_.Name -notin $names -and $_.Name -notmatch '^(README.md|Setup-Media.ps1|Calls-NOTICES.md|[\w-]+-LICENSE.txt|rlottie-[A-Z]+.txt)$'}){throw 'Unexpected file in package directory'}
& "$PSScriptRoot/check-package.ps1" -Folder $folder
Compress-Archive -LiteralPath $folder -DestinationPath "$folder.zip" -Force
$hash=(Get-FileHash "$folder.zip").Hash.ToLowerInvariant()
"$hash  BloodGram-0.4.0-win-x64.zip" | Set-Content "$folder.zip.sha256" -Encoding ascii

