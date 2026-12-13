# Release-сборка NetMonitor для Windows. Результат: dist\windows\bin\NetMonitor.exe
# Пути к Qt и PostgreSQL поправь под свой компьютер:
$QtDir = 'C:\Qt\6.8.3\msvc2022_64'
$PgBin = 'C:\Program Files\PostgreSQL\16\bin'

$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
Remove-Item -Recurse -Force build-release-windows, dist\windows -ErrorAction SilentlyContinue

cmake -S . -B build-release-windows "-DCMAKE_PREFIX_PATH=$QtDir" "-DPG_BIN_DIR=$PgBin"; if ($LASTEXITCODE) { exit 1 }
cmake --build build-release-windows --config Release --parallel;                    if ($LASTEXITCODE) { exit 1 }
cmake --install build-release-windows --config Release --prefix dist\windows;        if ($LASTEXITCODE) { exit 1 }
Write-Host 'Готово: dist\windows\bin\NetMonitor.exe'
