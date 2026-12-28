#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/src"
ARCH="${1:-x86_64}" # x86_64 or aarch64
CXX="${ARCH}-w64-mingw32-clang++"
WR="${ARCH}-w64-mingw32-windres"
"$WR" cerrohub.rc -O coff -o winres.o
F="-O2 -std=c++17 -Wall -Wno-misleading-indentation -D_UNICODE -DUNICODE -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -municode -static"
L="-ld2d1 -ldwrite -lwindowscodecs -ldxguid -lole32 -luuid -luser32 -lgdi32 -lshell32 -ladvapi32 -ldwmapi"
"$CXX" $F -mwindows -o ../WinPad.exe CerroPad.cpp winres.o $L -lwinmm &
"$CXX" $F -mwindows -o ../WinBar.exe CerroBar.cpp winres.o $L -lwinmm &
"$CXX" $F -mwindows -o ../WinDeck.exe CerroHub.cpp winres.o -ld3d11 -ldxgi -lcomdlg32 -lwinhttp -lcrypt32 -lbcrypt -lwintrust $L &
wait
