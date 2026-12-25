#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p dist/1.4 build
compiler=${CXX:-x86_64-w64-mingw32-g++}
"${compiler}" -std=c++17 -DUNICODE -D_UNICODE -Ithird_party -O1 -c src/main.cpp -o build/whisper14.o
x86_64-w64-mingw32-windres -I. src/whisper.rc -O coff -o build/resources14.o
"${compiler}" -municode -mwindows -static -s -Wl,--no-insert-timestamp -Wl,--nxcompat,--dynamicbase,--high-entropy-va build/whisper14.o build/resources14.o -o dist/1.4/Whisper.exe -lole32 -lsapi -luuid -lshell32 -lshcore -lcomdlg32 -limm32 -lgdi32 -lgdiplus
