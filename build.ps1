# Run inside a Visual Studio x64 developer PowerShell.
param(
    [Parameter(Mandatory=$true)][string]$Qt,
    [Parameter(Mandatory=$true)][string]$FFmpeg,
    [Parameter(Mandatory=$true)][string]$Crt,
    [string]$Python = "python.exe",
    [string]$BuildDir = (Join-Path $PSScriptRoot "build"),
    [string]$Cache = (Join-Path $PSScriptRoot "cache"),
    [string]$Output = (Join-Path $PSScriptRoot "dist\TingJi"),
    [switch]$WithQwen
)
$ErrorActionPreference = "Stop"
function Confirm-Step([string]$Name) {
    if ($LASTEXITCODE -ne 0) { throw "Failed at $Name ($LASTEXITCODE)" }
}
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    throw "Start Visual Studio x64 Developer PowerShell first."
}
& $Python -c "import sys,struct; assert sys.version_info[:2]==(3,12) and struct.calcsize('P')==8"
Confirm-Step "Python 3.12 x64 check"
New-Item -ItemType Directory -Force -Path $Output,$Cache,(Join-Path $Output "translations") | Out-Null
$OldCl = $env:_CL_
try {
    $env:_CL_ = "/Z7"
    cmake -S $PSScriptRoot -B $BuildDir -G Ninja "-DCMAKE_PREFIX_PATH=$Qt" -DCMAKE_CXX_COMPILER=cl -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release
    Confirm-Step "CMake configure"
    cmake --build $BuildDir --parallel 3
    Confirm-Step "CMake build"
} finally {
    $env:_CL_ = $OldCl
}
Copy-Item -LiteralPath (Join-Path $BuildDir 'TingJi.exe') -Destination $Output -Force
& (Join-Path $Qt 'bin\windeployqt.exe') --release --no-translations --no-compiler-runtime --no-system-d3d-compiler --no-opengl-sw (Join-Path $Output 'TingJi.exe')
Confirm-Step "windeployqt"
Copy-Item -LiteralPath (Join-Path $Qt 'translations\qtbase_zh_CN.qm') -Destination (Join-Path $Output 'translations') -Force
& $Python -B -X utf8 (Join-Path $PSScriptRoot "bundle.py") --cache $Cache --dest $Output --ffmpeg $FFmpeg --crt $Crt
Confirm-Step "bundle"
if ($WithQwen) {
    & $Python -B -X utf8 (Join-Path $PSScriptRoot "engine\assets.py") (Join-Path $Output "models\qwen") proj model
    Confirm-Step "Qwen models"
}
& $Python -B -X utf8 (Join-Path $PSScriptRoot "tests\test_engine.py")
Confirm-Step "unit tests"
Write-Output (Join-Path $Output 'TingJi.exe')

