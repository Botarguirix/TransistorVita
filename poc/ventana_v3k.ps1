# Fotografia solo la ventana de la Vita3K propia (E:\Vita3k). Uso: pwsh ventana_v3k.ps1 <salida.png>
param([string]$Salida)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public class V { public delegate bool F(IntPtr h, IntPtr l);
[DllImport("user32.dll")] public static extern bool EnumWindows(F f, IntPtr l);
[DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
[DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
[DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr d, uint f);
public struct R { public int a, b, c, d; }
public static IntPtr De(uint pid) { IntPtr m = IntPtr.Zero; int s = 0; EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); R r; if (p == pid && IsWindowVisible(h) && GetWindowRect(h, out r)) { int q = (r.c - r.a) * (r.d - r.b); if (q > s) { s = q; m = h; } } return true; }, IntPtr.Zero); return m; } }
"@
$p = Get-Process Vita3K -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq 'E:\Vita3k\Vita3K.exe' } | Select-Object -First 1
if (-not $p) { 'no esta abierta'; exit }
$h = [V]::De([uint32]$p.Id); $r = New-Object V+R; [void][V]::GetWindowRect($h, [ref]$r)
if ($r.c -le $r.a) { 'sin ventana'; exit }
$b = New-Object Drawing.Bitmap ($r.c - $r.a), ($r.d - $r.b); $g = [Drawing.Graphics]::FromImage($b); $d = $g.GetHdc(); $ok = [V]::PrintWindow($h, $d, 2); $g.ReleaseHdc($d); $b.Save($Salida); "$ok $($b.Width)x$($b.Height)"
