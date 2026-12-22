$ErrorActionPreference = "Stop"
Push-Location "$PSScriptRoot/.."
try {
    foreach ($test in 'ascii','packets','boards') {
        $binary = Join-Path $env:TEMP ("vlc-" + [guid]::NewGuid().ToString() + ".exe")
        $source = "tests/$test.cpp"
        g++ -std=c++11 -Wall -Wextra -Werror -Ishared -Itests/mock $source -o $binary
        if ($LASTEXITCODE -ne 0) { throw "測試編譯失敗 $test" }
        & $binary
        if ($LASTEXITCODE -ne 0) { throw "測試失敗 $test" }
        Remove-Item -LiteralPath $binary
    }
} finally { Pop-Location }
