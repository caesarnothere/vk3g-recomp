# The desktop shortcut is known again and taken away; one that leads elsewhere stays. In a temp folder, made as the window makes it.
#   pwsh -File installer/tests/test_shortcut.ps1 <kit> <empty temp folder>
param([string]$Kit, [string]$Tmp)
Add-Type -TypeDefinition @'
using System; using System.Text; using System.Runtime.InteropServices; using System.Runtime.InteropServices.ComTypes;
[ComImport, Guid("00021401-0000-0000-C000-000000000046")] class Link {}
[ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("000214F9-0000-0000-C000-000000000046")] interface ILinkW {
 void a(); void b(); void c(); void d(); void e([MarshalAs(UnmanagedType.LPWStr)] string s); void f(); void SetDir([MarshalAs(UnmanagedType.LPWStr)] string s); void g(); void SetArgs([MarshalAs(UnmanagedType.LPWStr)] string s);
 void h(); void i(); void j(); void k(); void l(); void SetIcon([MarshalAs(UnmanagedType.LPWStr)] string s, int n); void m(); void n(); void SetPath([MarshalAs(UnmanagedType.LPWStr)] string s); }
public static class Mk { public static void Lnk(string file, string target, string icon) { var l = (ILinkW)new Link(); l.SetPath(target); l.SetArgs("--play"); l.SetIcon(icon, 0); ((IPersistFile)l).Save(file, true); } }
'@
$bad = 0; $i = 0
foreach ($n in 'Games', ('A ' + -join [char[]](0x418,0x433,0x440,0x44b)), (-join [char[]](0x30b2,0x30fc,0x30e0))) { foreach ($same in 1, 0) { $i++
  $d = (New-Item -ItemType Directory -Force "$Tmp\$i\$n").FullName; $exe = "$d\Valhalla Knights 3 GOLD.exe"; Set-Content $exe x; Set-Content "$d\other.exe" x; Set-Content "$d\icon.ico" x; $lnk = "$Tmp\$i\t.lnk"
  [Mk]::Lnk($lnk, $(if ($same) { $exe } else { "$d\other.exe" }), "$d\icon.ico")
  Set-Content "$Tmp\$i\t.py" -Encoding utf8 -Value "import sys; sys.path.insert(0, sys.argv[1]); import common; import install as I`nclass P: state = {'shortcut': {'file': sys.argv[2], 'target': sys.argv[3]}}; save = lambda s: None`nI.drop_shortcut(P())"
  & "$Kit\app\python\python.exe" -I -X utf8 -B "$Tmp\$i\t.py" "$Kit\app\core" $lnk $exe
  $left = Test-Path $lnk; $ok = $left -eq (-not $same); if (-not $ok) { $bad++ }; "$(if ($ok) {'ok'} else {'FAILED'})  folder $i, ours $same, left $left" } }
"$bad failed"; exit $bad
