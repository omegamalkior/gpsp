# gpSP round 2 vs stock gpSP in gpSP's own portable test Azahar
# ("Azahar-RA3DS-Test (3DS gpSP chat)", own user folder), on a hidden desktop.
# Never touches the main Azahar or the other cores' test copies.
# Boots Metroid Fusion with scripted input for 6000 frames per run, records
# 3DS CPU work per frame (emulated ARM11 ticks, core only) and dumps a frame
# every 300 frames. Each variant runs $Runs times, alternating.
# Writes results.txt next to this script; frames and logs go to "test output".
param([int]$Runs = 2)
$ErrorActionPreference = 'Stop'
$here   = Split-Path -Parent $MyInvocation.MyCommand.Path
$testaz = Join-Path (Split-Path -Parent $here) 'Azahar-RA3DS-Test (3DS gpSP chat)'
$az     = Join-Path $testaz 'azahar.exe'
$e2e    = Join-Path $testaz 'AppData\sdmc\retroarch\e2e'
$rom    = 'sdmc:/roms/gba/metroid_fusion.gba'
$builds = Join-Path $here 'builds'
$keep   = Join-Path $here 'test output'
$variants = 'gpsp-original-az', 'gpsp-round2-az'
New-Item -ItemType Directory -Force -Path $e2e, $keep | Out-Null

# Azahar runs on a separate, never-shown Windows desktop: nothing appears on
# the user's screen or takes focus.
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class HiddenDesk {
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
  struct SI { public int cb; public string r, desk, title; public int x, y, w, h, cx, cy, fill, flags; public short show, r2; public IntPtr r3, i, o, e; }
  [StructLayout(LayoutKind.Sequential)]
  struct PI { public IntPtr hp, ht; public int pid, tid; }
  [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
  static extern IntPtr CreateDesktopW(string n, IntPtr d, IntPtr m, int f, uint a, IntPtr s);
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
  static extern bool CreateProcessW(string app, string cmd, IntPtr pa, IntPtr ta, bool inh, uint fl, IntPtr env, string dir, ref SI si, out PI pi);
  [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
  [DllImport("user32.dll")] static extern bool CloseDesktop(IntPtr h);
  static IntPtr desk = IntPtr.Zero;
  public static void Close() { if (desk != IntPtr.Zero) { CloseDesktop(desk); desk = IntPtr.Zero; } }
  public static int Start(string exe, string args, string dir) {
    const string name = "ClaudeGpspTest";
    Close();
    desk = CreateDesktopW(name, IntPtr.Zero, IntPtr.Zero, 0, 0x10000000, IntPtr.Zero);
    if (desk == IntPtr.Zero)
      throw new Exception("CreateDesktop failed: " + Marshal.GetLastWin32Error());
    SI si = new SI(); si.cb = Marshal.SizeOf(typeof(SI)); si.desk = name;
    PI pi;
    if (!CreateProcessW(exe, "\"" + exe + "\" " + args, IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, dir, ref si, out pi))
      throw new Exception("CreateProcess failed: " + Marshal.GetLastWin32Error());
    CloseHandle(pi.hp); CloseHandle(pi.ht);
    return pi.pid;
  }
}
'@

function Run-One($v, $n) {
  # Only gpSP's own copy matters; other cores' Azahar copies may run at the same time
  if (Get-Process -Name azahar -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $az }) {
    throw "gpSP's test Azahar is already running. Not starting."
  }
  $out = Join-Path $e2e ('out_' + $v)
  if (Test-Path $out) { Remove-Item -Recurse -Force $out }
  [IO.File]::WriteAllText((Join-Path $e2e 'autoload.txt'), $rom)
  $log = Join-Path $out 'log.txt'
  Write-Host ("{0} run {1} ..." -f $v, $n)
  $procId = [HiddenDesk]::Start($az, ('"' + (Join-Path $builds ('gpsp_' + $v + '.3dsx')) + '"'), $testaz)
  $p = Get-Process -Id $procId
  $deadline = (Get-Date).AddSeconds(1200)
  $line = $null
  while ((Get-Date) -lt $deadline) {
    Start-Sleep -Seconds 3
    if (Test-Path $log) { $line = Select-String -Path $log -Pattern '^DONE' | Select-Object -First 1 }
    if ($line -or $p.HasExited) { break }
  }
  Start-Sleep -Seconds 1
  if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
  Start-Sleep -Seconds 3
  [HiddenDesk]::Close()   # nothing from this run stays behind
  $dest = Join-Path $keep ("$v-run$n")
  if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
  New-Item -ItemType Directory -Force -Path $dest | Out-Null
  if (Test-Path $out) { Copy-Item (Join-Path $out '*') $dest -Force }
  if ($line) { return [double]($line.Line.Split(' ')[4]) }
  return $null
}

$t = @{}
foreach ($n in 1..$Runs) {
  foreach ($v in $variants) { $t["$v-$n"] = Run-One $v $n }
}
Remove-Item -Force (Join-Path $e2e 'autoload.txt') -ErrorAction SilentlyContinue
# Final cleanup: no test Azahar may remain
Get-Process -Name azahar -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $az } | Stop-Process -Force
[HiddenDesk]::Close()

$r = @('gpSP round 2 vs stock gpSP - test Azahar, Metroid Fusion, ' + (Get-Date -Format 'yyyy-MM-dd HH:mm'))
$r += 'Core work per frame in emulated 3DS CPU ticks, frames 601-6000 (lower is better).'
foreach ($v in $variants) {
  $vals = @(foreach ($n in 1..$Runs) { $t["$v-$n"] })
  $r += ('{0,-16} {1}' -f $v, (($vals | ForEach-Object { if ($_) { '{0:N0}' -f $_ } else { 'did not finish' } }) -join '  '))
}
$r | Set-Content (Join-Path $here 'results-raw.txt')
$r | ForEach-Object { Write-Host $_ }
