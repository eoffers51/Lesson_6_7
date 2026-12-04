# Builds and runs the reading_buf host unit tests with the PC's gcc (no ESP-IDF needed).
# Usage (from any folder):  powershell -File test\host\run.ps1
# Output goes to test/host/build/ (gitignored). Exit code 0 = all tests passed.

$here = $PSScriptRoot
$root = Resolve-Path (Join-Path $here '..\..')
$out = Join-Path $here 'build'
$exe = Join-Path $out 'test_reading_buf.exe'

New-Item -ItemType Directory -Force $out | Out-Null

# -Werror: a warning on the PC is treated as a failure, same as the firmware build must be warning-free.
gcc -std=c11 -Wall -Wextra -Werror `
    -I (Join-Path $root 'components\reading_buf\include') `
    (Join-Path $here 'test_reading_buf.c') `
    (Join-Path $root 'components\reading_buf\reading_buf.c') `
    -o $exe
if ($LASTEXITCODE -ne 0) {
    Write-Output 'Host test build FAILED'
    exit $LASTEXITCODE
}

& $exe
exit $LASTEXITCODE
