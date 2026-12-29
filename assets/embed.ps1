param($Exe)
$ErrorActionPreference="Stop"
Add-Type -AssemblyName System.Drawing
if (!("GramRes" -as [type])) { Add-Type @"
using System;
using System.Runtime.InteropServices;
public class GramRes {
 [DllImport("kernel32",CharSet=CharSet.Unicode)] public static extern IntPtr BeginUpdateResource(string path,bool clear);
 [DllImport("kernel32",CharSet=CharSet.Unicode)] static extern bool UpdateResource(IntPtr h,IntPtr type,IntPtr id,ushort lang,byte[] buf,uint len);
 [DllImport("kernel32",CharSet=CharSet.Unicode)] public static extern bool EndUpdateResource(IntPtr h,bool discard);
 public static void Put(IntPtr h,int type,int id,byte[] bytes){ if(!UpdateResource(h,(IntPtr)type,(IntPtr)id,0,bytes,(uint)bytes.Length))throw new Exception();}
}
"@
}
$src=[Drawing.Image]::FromFile("$PSScriptRoot/BloodGram.png")
$h=[GramRes]::BeginUpdateResource((Resolve-Path $Exe).Path,$false)
if(!$h){throw 'Cannot open executable resources'}
$cancel=$true
try {
 $sizes=16,20,24,32,40,48,64,96,128,256
 $group=[IO.BinaryWriter]::new([IO.MemoryStream]::new())
 $ico=[IO.BinaryWriter]::new([IO.MemoryStream]::new())
 $data=[IO.MemoryStream]::new()
 foreach($b in $group,$ico){$b.Write([uint16]0);$b.Write([uint16]1);$b.Write([uint16]$sizes.Count)}
 $id=0
 foreach($n in $sizes){
   $id++
   $bmp=[Drawing.Bitmap]::new($n,$n)
   $g=[Drawing.Graphics]::FromImage($bmp)
   $g.InterpolationMode='HighQualityBicubic'
   $g.PixelOffsetMode='HighQuality'
   $g.DrawImage($src,0,0,$n,$n)
   $g.Dispose()
   $stream=[IO.MemoryStream]::new()
   $bmp.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
   $bmp.Dispose()
   $png=$stream.ToArray()
   [GramRes]::Put($h,3,$id,$png)
   foreach($b in $group,$ico){
     $b.Write([byte]($n%256));$b.Write([byte]($n%256));$b.Write([uint16]0);$b.Write([uint16]1);$b.Write([uint16]32);$b.Write([uint32]$png.Length)
   }
   $group.Write([uint16]$id)
   $ico.Write([uint32](6+16*$sizes.Count+$data.Length))
   $data.Write($png,0,$png.Length)
 }
 $ico.Write($data.ToArray())
 [IO.File]::WriteAllBytes("$PSScriptRoot/BloodGram.ico",$ico.BaseStream.ToArray())
 [GramRes]::Put($h,14,1,$group.BaseStream.ToArray())
 $cancel=$false
}finally{
 $src.Dispose()
 if(![GramRes]::EndUpdateResource($h,$cancel)){throw 'Failed to write resources'}
}


