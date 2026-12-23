# Looks at the pictures of vk3-pairs.ps1 (P6 .ppm, 4K) without any library: a sheet, small, or a crop, each with its pair under it.
#   .\tools\vk3-pic.ps1 sheet <out.png> <cols> <cell width> <name> [<name> ...]     names in work\pairs, without .ppm; * allowed
#   .\tools\vk3-pic.ps1 crop  <out.png> <x,y,w,h> <width of each> <name> [...]      one under another
#   .\tools\vk3-pic.ps1 lay   <out name> 0 0 <frame> <overlay over black> <overlay over white>    the overlay (RECOMP_OVERLAY_DUMP_BG) laid over a 4K frame, a new .ppm in work\pairs
param([string]$What, [string]$Out, [string]$A, [int]$W, [Parameter(ValueFromRemainingArguments)][string[]]$Names)
Add-Type -AssemblyName System.Drawing
Add-Type -CompilerOptions '/unsafe' -ReferencedAssemblies System.Drawing.Common, System.Drawing.Primitives, System.Private.Windows.GdiPlus -TypeDefinition @'
using System; using System.IO; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class Ppm { public static Bitmap Load(string p) { var d = File.ReadAllBytes(p); int i = 2; var n = new int[3];
 for (int k = 0; k < 3; k++) { while (d[i] <= 32) i++; while (d[i] > 32) n[k] = n[k] * 10 + d[i++] - 48; } i++;
 int w = n[0], h = n[1]; var b = new Bitmap(w, h, PixelFormat.Format24bppRgb); var l = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, b.PixelFormat);
 var row = new byte[w * 3]; for (int y = 0; y < h; y++) { for (int x = 0; x < w; x++, i += 3) { row[x * 3] = d[i + 2]; row[x * 3 + 1] = d[i + 1]; row[x * 3 + 2] = d[i]; } Marshal.Copy(row, 0, l.Scan0 + y * l.Stride, w * 3); }
 b.UnlockBits(l); return b; }
 public static void Lay(string f, string k, string w, string o) { byte[] F = File.ReadAllBytes(f), K = File.ReadAllBytes(k), W = File.ReadAllBytes(w); if (F.Length != K.Length || K.Length != W.Length) throw new Exception("sizes differ");
 for (int i = 17; i < F.Length; i++) { int t = W[i] - K[i]; F[i] = (byte)Math.Min(255, K[i] + F[i] * Math.Max(0, t) / 255); } File.WriteAllBytes(o, F); } }
'@
$dir = Join-Path $PSScriptRoot '..\work\pairs'
if ($What -eq 'lay') { $p = $Names | ForEach-Object { [IO.Path]::GetFullPath("$dir\$_.ppm") }; [Ppm]::Lay($p[0], $p[1], $p[2], [IO.Path]::GetFullPath("$dir\$Out.ppm")); return }
$files = @($Names | ForEach-Object { Get-ChildItem $dir -Filter "$_.ppm" | Sort-Object Name })
if (-not $files) { throw "nothing named $Names" }
if ($What -eq 'crop') { $x, $y, $cw, $ch = $A -split ',' | ForEach-Object { [int]$_ }; $cols = 1 } else { $x = 0; $y = 0; $cw = 3840; $ch = 2176; $cols = [int]$A }
$h = [int]($W * $ch / $cw); $rows = [math]::Ceiling($files.Count / $cols)
$b = [Drawing.Bitmap]::new($W * $cols, $h * $rows); $g = [Drawing.Graphics]::FromImage($b); $g.InterpolationMode = 'HighQualityBicubic'
$i = 0; foreach ($f in $files) { $s = [Ppm]::Load($f.FullName)
    $g.DrawImage($s, [Drawing.Rectangle]::new(($i % $cols) * $W, [math]::Floor($i / $cols) * $h, $W, $h), [Drawing.Rectangle]::new($x, $y, $cw, $ch), 'Pixel'); $s.Dispose(); $i++ }
$g.Dispose(); $b.Save([IO.Path]::GetFullPath($Out, (Get-Location).Path)); "$($files.Count): " + (($files.BaseName) -join ' ')
