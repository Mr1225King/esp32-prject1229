# 主机端单元测试：用 MinGW gcc 编译纯 C 模块并运行
# 用法：pwsh tests/host/run_tests.ps1
$ErrorActionPreference = 'Stop'

$hostDir = $PSScriptRoot
$root = Split-Path -Parent (Split-Path -Parent $hostDir)

$gccCandidates = @(
    'D:\mingw64\bin\gcc.exe',
    'C:\mingw64\bin\gcc.exe'
)
$gcc = $gccCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $gcc) {
    $cmd = Get-Command gcc -ErrorAction SilentlyContinue
    if ($cmd) { $gcc = $cmd.Source }
}
if (-not $gcc) {
    Write-Error 'gcc not found: install MinGW-w64 or add gcc to PATH'
}

$outExe = Join-Path $env:TEMP 'esp32_voice_test_app_core.exe'

& $gcc -std=c11 -Wall -Wextra -Werror `
    -I "$root\components\app_core\include" `
    "$root\components\app_core\src\app_core.c" `
    "$hostDir\test_app_core.c" `
    -o $outExe
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

& $outExe
exit $LASTEXITCODE