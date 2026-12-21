# Runes Forgotten performance A/B: Goblin Den expedition floor vs. Forgotten Crypt, using the project's horde benchmark.
# Usage: crypt_perf.ps1 [-Counts 12,36,60] -> D:\RunesForgetten\Documentation\Performance\crypt_perf_<stamp>.txt
param([int[]]$Counts = @(12, 36, 60))
$p = 'D:\RunesForgetten\Game\MyProject2'
$exe = 'C:\Program Files\Epic Games\UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe'
$out = "D:\RunesForgetten\Documentation\Performance\crypt_perf_$(Get-Date -Format yyyyMMdd_HHmm).txt"
$bench = "$p\Saved\HordeBenchmark.txt"
"GPU: $((Get-CimInstance Win32_VideoController | Select-Object -First 1).Name)  |  1280x720 windowed, FastProfile auto" | Set-Content $out
foreach ($mode in 'Baseline', 'Crypt') {
  foreach ($n in $Counts) {
    Remove-Item $bench -ErrorAction SilentlyContinue
    $extra = if ($mode -eq 'Crypt') { '-ForgottenCrypt' } else { '' }
    $a = "`"$p\MyProject2.uproject`" -game -windowed -ResX=1280 -ResY=720 -nosound -MotionQA -HordeQA=$n $extra -abslog=`"$p\Saved\Logs\perf_${mode}_$n.log`""
    $proc = Start-Process $exe -ArgumentList $a -PassThru
    if (-not $proc.WaitForExit(420000)) { Stop-Process -Id $proc.Id; "$mode $n : TIMEOUT" | Add-Content $out; continue }
    $line = if (Test-Path $bench) { Get-Content $bench -Raw } else { 'no result' }
    "$mode $n : $line" | Add-Content $out
  }
}
Get-Content $out
