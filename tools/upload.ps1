# 確認 COM4 是發射板、COM3 是接收板並關閉兩端監控後才執行。
param([ValidateSet('dual','single','baseline','nrz')][string]$Mode = 'dual')
$ErrorActionPreference = 'Stop'
$pio = Join-Path $HOME '.platformio\penv\Scripts\pio.exe'
if (-not (Test-Path $pio)) { $pio = (Get-Command pio).Source }
$environment = $Mode.ToLowerInvariant()
$projects = @('VLC_TX', 'VLC_RX')
foreach ($project in $projects) {
    & $pio run -d "$PSScriptRoot/../$project" -e $environment
    if ($LASTEXITCODE -ne 0) { throw "$project 編譯失敗，兩板均未上傳。" }
}
foreach ($project in $projects) {
    # 使用各專案 platformio.ini 中設定的 upload_port。
    & $pio run -d "$PSScriptRoot/../$project" -e $environment -t upload
    if ($LASTEXITCODE -ne 0) { throw "$project 上傳失敗，請重新核對兩板版本與埠號。" }
}
Write-Output "TX 與 RX 已上傳 $environment，請開啟兩個序列監控。"
