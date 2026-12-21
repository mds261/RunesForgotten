# Runes Forgotten: launch the Forgotten Crypt slice (D: copy only), wait until it is built, capture frames, close.
# Usage: crypt_capture.ps1 -Name v2 [-Extra "-CryptZoom=2.2"] [-Settle 15] [-Shots 1] [-Gap 4]
param([string]$Name = 'crypt', [string]$Extra = '', [int]$Settle = 15, [int]$Shots = 1, [int]$Gap = 4,
      [string]$Out = 'D:\RunesForgetten\Documentation\VisualQA\03_Unreal')
$p = 'D:\RunesForgetten\Game\MyProject2'
$log = "$p\Saved\Logs\capture_$Name.log"
Remove-Item $log -ErrorAction SilentlyContinue
$args = "`"$p\MyProject2.uproject`" -game -windowed -ResX=1280 -ResY=720 -nosound -ForgottenCrypt -CryptGod $Extra -abslog=`"$log`""
$proc = Start-Process "C:\Program Files\Epic Games\UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $args -PassThru
$t = 0
while ($t -lt 600) {
  if ((Test-Path $log) -and (Select-String -Path $log -Pattern 'RUNES Forgotten Crypt built' -Quiet)) { break }
  if ($proc.HasExited) { Write-Output "EXITED early"; break }
  Start-Sleep 5; $t += 5
}
Start-Sleep $Settle
for ($i = 0; $i -lt $Shots; $i++) {
  if ($proc.HasExited) { break }
  & "$p\Tools\Validation\capture_window.ps1" -ProcessId $proc.Id -Out "$Out\${Name}_$i.png"
  Start-Sleep $Gap
}
if (-not $proc.HasExited) { Stop-Process -Id $proc.Id }
Select-String -Path $log -Pattern 'RUNES|Fatal|Assertion' | Select-Object -Last 3 | ForEach-Object { $_.Line.Substring(0, [Math]::Min(200, $_.Line.Length)) }
