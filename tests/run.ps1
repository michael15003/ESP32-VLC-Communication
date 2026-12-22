$ErrorActionPreference = "Stop"
Push-Location "$PSScriptRoot/.."
try {
    foreach ($test in 'ascii','boards','boards_raw') {
        $binary = Join-Path $env:TEMP ("vlc-" + [guid]::NewGuid().ToString() + ".exe")
        $source = "tests/$test.cpp"
        $flags = @()
        if ($test -eq 'boards_raw') {
            $source = "tests/boards.cpp"
            $flags += '-DVLC_RAW_ASCII'
        }
        g++ -std=c++11 -Wall -Wextra -Werror -Ishared -Itests/mock @flags $source -o $binary
        if ($LASTEXITCODE -ne 0) { throw "測試編譯失敗 $test" }
        & $binary
        if ($LASTEXITCODE -ne 0) { throw "測試失敗 $test" }
        Remove-Item -LiteralPath $binary
    }
} finally { Pop-Location }
