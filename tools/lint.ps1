# clang-tidy over this project's own C files (main-to-refactor.c is left out on purpose).
# clang-tidy needs clang compiler flags, so a separate clang configuration is generated in build-clang/.
$root = Split-Path $PSScriptRoot -Parent
if (-not $env:IDF_PATH) {
    . C:\Espressif\tools\Microsoft.v6.1.1.PowerShell_profile.ps1 *> $null
}

idf.py -C $root -B "$root\build-clang" -D IDF_TOOLCHAIN=clang -D "SDKCONFIG=$root\build-clang\sdkconfig" reconfigure | Out-Null
if ($LASTEXITCODE -ne 0) {
    Write-Error "clang configuration failed"
    exit 1
}

$tidy = Get-ChildItem C:\Espressif\tools\esp-clang\*\esp-clang\bin\clang-tidy.exe | Sort-Object FullName | Select-Object -Last 1
$files = @("$root\main\main.c") + (Get-ChildItem "$root\components\*\*.c").FullName
& $tidy.FullName -p "$root\build-clang" --quiet $files
exit $LASTEXITCODE
