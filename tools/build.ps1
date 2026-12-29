# 僅檢查與編譯，不開啟序列埠、不燒錄。
$ErrorActionPreference = 'Stop'
$pio = Join-Path $HOME '.platformio\penv\Scripts\pio.exe'
if (-not (Test-Path $pio)) { $pio = (Get-Command pio).Source }
$failed = @()
foreach ($side in 'VLC_TX','VLC_RX') {
    $project = Join-Path "$PSScriptRoot/.." $side
    $extra = @()
    if ($side -eq 'VLC_RX') { $extra = @('-e','fixed') }
    & $pio run -d $project -e dual -e single -e baseline -e nrz @extra
    if ($LASTEXITCODE -ne 0) { $failed += $side }
}
if ($failed.Count) {
    throw ("以下專案未通過編譯，請勿上傳 " + ($failed -join ', '))
}
Write-Output '兩個專案皆已編譯，尚未燒錄。'
