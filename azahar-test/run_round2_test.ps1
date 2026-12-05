# gpSP round 2 vs stock gpSP in the separate test Azahar (headless, minimized).
# Boots Metroid Fusion with scripted input for 6000 frames per run, records
# 3DS CPU work per frame (emulated ARM11 ticks, core only) and dumps a frame
# every 300 frames. Each variant runs $Runs times, alternating.
# Writes results.txt next to this script; frames and logs go to "test output".
param([int]$Runs = 2)
$ErrorActionPreference = 'Stop'
$here   = Split-Path -Parent $MyInvocation.MyCommand.Path
$testaz = Join-Path (Split-Path -Parent $here) 'Azahar3DSTest'
$az     = Join-Path $testaz 'azahar.exe'
$e2e    = Join-Path $testaz 'AppData\sdmc\retroarch\e2e'
$rom    = 'sdmc:/roms/gba/metroid_fusion.gba'
$builds = Join-Path $here 'builds'
$keep   = Join-Path $here 'test output'
$variants = 'gpsp-original-az', 'gpsp-round2-az'
New-Item -ItemType Directory -Force -Path $e2e, $keep | Out-Null

function Run-One($v, $n) {
  # The test Azahar is shared with other tests: wait (up to 1 hour) until it is free
  $wait = (Get-Date).AddMinutes(60)
  while (Get-Process -Name azahar -ErrorAction SilentlyContinue) {
    if ((Get-Date) -gt $wait) { throw 'The test Azahar stayed busy for an hour. Not starting.' }
    Write-Host 'Test Azahar is busy (another test), waiting ...'
    Start-Sleep -Seconds 20
  }
  $out = Join-Path $e2e ('out_' + $v)
  if (Test-Path $out) { Remove-Item -Recurse -Force $out }
  [IO.File]::WriteAllText((Join-Path $e2e 'autoload.txt'), $rom)
  $log = Join-Path $out 'log.txt'
  Write-Host ("{0} run {1} ..." -f $v, $n)
  $p = Start-Process -FilePath $az -ArgumentList ('"' + (Join-Path $builds ('gpsp_' + $v + '.3dsx')) + '"') -WindowStyle Minimized -PassThru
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

$r = @('gpSP round 2 vs stock gpSP - test Azahar, Metroid Fusion, ' + (Get-Date -Format 'yyyy-MM-dd HH:mm'))
$r += 'Core work per frame in emulated 3DS CPU ticks, frames 601-6000 (lower is better).'
foreach ($v in $variants) {
  $vals = @(foreach ($n in 1..$Runs) { $t["$v-$n"] })
  $r += ('{0,-16} {1}' -f $v, (($vals | ForEach-Object { if ($_) { '{0:N0}' -f $_ } else { 'did not finish' } }) -join '  '))
}
$r | Set-Content (Join-Path $here 'results-raw.txt')
$r | ForEach-Object { Write-Host $_ }
