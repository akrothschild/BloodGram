$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
& release-media/ffmpeg.exe -v error -f lavfi -i "testsrc=size=320x240:duration=1:rate=15" -c:v libx264 -pix_fmt yuv420p -y .tools/sample.mp4
if($LASTEXITCODE){throw 'Could not generate test clip'}
& release-media/ffmpeg.exe -v error -i .tools/sample.mp4 -frames:v 1 -y .tools/sample.webp
if($LASTEXITCODE){throw 'Could not generate test sticker'}
& release-media/ffmpeg.exe -v error -i .tools/sample.mp4 -t 0.3 -y .tools/sample.gif
if($LASTEXITCODE){throw 'Could not generate test GIF'}
$data=[Text.Encoding]::UTF8.GetBytes('{"v":"5.6.1","fr":30,"ip":0,"op":30,"w":512,"h":512,"layers":[{"ty":1,"ind":1,"sw":512,"sh":512,"sc":"#aa1122","ks":{"o":{"k":100},"r":{"k":0},"p":{"k":[0,0]},"a":{"k":[0,0]},"s":{"k":[100,100]}},"ip":0,"op":30,"st":0}]}')
$file=[IO.File]::Create("$PWD/.tools/sample.tgs")
$zip=[IO.Compression.GZipStream]::new($file,[IO.Compression.CompressionMode]::Compress)
try{$zip.Write($data,0,$data.Length)}finally{$zip.Dispose();$file.Dispose()}

& release-media/ffmpeg.exe -v error -i .tools/sample.mp4 -frames:v 1 -y .tools/photo.jpg
if($LASTEXITCODE){throw 'Photo fixture failed'}
& release-media/ffmpeg.exe -v error -f lavfi -i anullsrc=r=48000:cl=mono -t 1 -c:a libopus -y .tools/silent.ogg
if($LASTEXITCODE){throw 'Voice fixture failed'}

