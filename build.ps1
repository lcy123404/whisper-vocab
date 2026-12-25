# Run in a Windows x64 MinGW-w64 environment with GCC >= 12 on PATH.
param([string] $Compiler = "g++", [string] $Windres = "windres", [switch] $Test)
$ErrorActionPreference = "Stop"
Push-Location $PSScriptRoot
try {
    $triple = & $Compiler -dumpmachine
    if ($LASTEXITCODE -or ($triple -notmatch '^x86_64-w64-mingw32')) {
        throw "Use the 64-bit MinGW-w64 g++ from MSYS2 MINGW64 or UCRT64."
    }
    New-Item -ItemType Directory -Force -Path build, dist/1.4 | Out-Null
    if ($Test) {
        & $Compiler -std=c++17 -finput-charset=UTF-8 -fexec-charset=UTF-8 -static -Ithird_party tests/core.cpp -o build/tests.exe
        if ($LASTEXITCODE) {throw "Test build failed"}
        & .\build\tests.exe
        if ($LASTEXITCODE) {throw "Core tests failed"}
    }
    & $Windres -I. src/whisper.rc -O coff -o build/resources14.o
    if ($LASTEXITCODE) {throw "Resource compilation failed"}
    & $Compiler -std=c++17 -DUNICODE -D_UNICODE -Ithird_party -O1 -finput-charset=UTF-8 -fexec-charset=UTF-8 -c src/main.cpp -o build/whisper14.o
    if ($LASTEXITCODE) {throw "Compile failed"}
    & $Compiler -municode -mwindows -static -s "-Wl,--no-insert-timestamp" "-Wl,--nxcompat,--dynamicbase,--high-entropy-va" build/whisper14.o build/resources14.o -o dist/1.4/Whisper.exe -lole32 -lsapi -luuid -lshell32 -lshcore -lcomdlg32 -limm32 -lgdi32 -lgdiplus
    if ($LASTEXITCODE) {throw "Link failed. Exit any running copy of dist\1.4\Whisper.exe first."}
    Get-FileHash -Path dist/1.4/Whisper.exe -Algorithm SHA256
} finally {
    Pop-Location
}
