$ErrorActionPreference = "Stop"
Push-Location "$PSScriptRoot/.."
try {
    foreach ($test in 'ascii','optics','optics_fixed','packets','protection','crc_off','linecode','boards','boards_single','boards_baseline','boards_fixed','boards_nrz') {
        $binary = Join-Path $env:TEMP ("vlc-" + [guid]::NewGuid().ToString() + ".exe")
        $source = "tests/$test.cpp"
        $flags = @()
        if ($test -eq 'crc_off') { $flags = @('-DVLC_CRC=0') }
        if ($test -eq 'optics_fixed') {
            $source = "tests/optics.cpp"
            $flags = @('-DVLC_ADAPTIVE=0')
        }
        if ($test -eq 'boards_single') {
            $source = "tests/boards.cpp"
            $flags = @('-DVLC_EXEC=1')
        }
        if ($test -eq 'boards_baseline') {
            $source = "tests/boards.cpp"
            $flags = @('-DVLC_EXEC=0')
        }
        if ($test -eq 'boards_fixed') {
            $source = "tests/boards.cpp"
            $flags = @('-DVLC_ADAPTIVE=0')
        }
        if ($test -eq 'boards_nrz') {
            $source = "tests/boards.cpp"
            $flags = @('-DVLC_MANCHESTER=0')
        }
        g++ @flags -std=c++11 -Wall -Wextra -Werror -Ishared -Itests/mock $source -o $binary
        if ($LASTEXITCODE -ne 0) { throw "測試編譯失敗 $test" }
        & $binary
        if ($LASTEXITCODE -ne 0) { throw "測試失敗 $test" }
        Remove-Item -LiteralPath $binary
    }
} finally { Pop-Location }
