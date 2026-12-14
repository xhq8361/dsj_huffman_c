param([switch]$Test)
$ErrorActionPreference = 'Stop'
$hufRoot = $PSScriptRoot
if ($hufRoot -match '[^\x00-\x7F]') { throw 'The project directory must be ASCII.' }
$hufTemp = Join-Path $hufRoot 'build-tmp'
New-Item -ItemType Directory -Force -Path $hufTemp | Out-Null
$hufOldTmp = $env:TMP
$hufOldTemp = $env:TEMP
$hufOldPath = $env:PATH
try {
    $env:TMP = $hufTemp
    $env:TEMP = $hufTemp
    $env:PATH = 'I:\mingw\mingw64\bin;I:\Qt\6.12.1\mingw_64\bin;' + $hufOldPath
    Push-Location $hufRoot
    try {
        & 'I:\mingw\mingw64\bin\cmake.exe' --preset mingw-release
        if ($LASTEXITCODE) { throw "CMake configure failed: $LASTEXITCODE" }
        & 'I:\mingw\mingw64\bin\cmake.exe' --build --preset mingw-release --parallel 4
        if ($LASTEXITCODE) { throw "Build failed: $LASTEXITCODE" }
        if ($Test) {
            & 'I:\mingw\mingw64\bin\ctest.exe' --preset mingw-release --parallel 4
            if ($LASTEXITCODE) { throw "CTest failed: $LASTEXITCODE" }
        }
    } finally { Pop-Location }
} finally {
    $env:TMP = $hufOldTmp
    $env:TEMP = $hufOldTemp
    $env:PATH = $hufOldPath
}
