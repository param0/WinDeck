#!/usr/bin/env bash
# ./build.sh x86_64 | aarch64   -> out/<arch>/{WinDeck,WinPad,WinBar}.exe
# llvm-mingw (https://github.com/mstorsjo/llvm-mingw) must be in PATH or in TOOLCHAIN.
set -euo pipefail
cd "$(dirname "$0")/src"
ARCH="${1:-x86_64}"; T="${TOOLCHAIN:+$TOOLCHAIN/bin/}$ARCH-w64-mingw32"; O="../out/$ARCH"; mkdir -p "$O"
"$T-windres" windeck.rc -O coff -o "$O/windeck.res"
F=(-O2 -std=c++17 -Wall -Wno-misleading-indentation -D_UNICODE -DUNICODE -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -municode -static)
L=(-ld2d1 -ldwrite -lwindowscodecs -ldxguid -lole32 -luuid -luser32 -lgdi32 -lshell32 -ladvapi32 -ldwmapi)
S=""; M=(-mwindows -s); [ "${2:-}" = shot ] && { S="-shot"; M=(-mconsole -DCUI_SHOT); }      # shot: draws its screens to PNG files, used for the documentation
"$T-clang++" "${F[@]}" "${M[@]}" -o "$O/WinPad$S.exe" WinPad.cpp "$O/windeck.res" "${L[@]}" -lwinmm & A=$!
"$T-clang++" "${F[@]}" "${M[@]}" -o "$O/WinBar$S.exe" WinBar.cpp "$O/windeck.res" "${L[@]}" -lwinmm & B=$!
"$T-clang++" "${F[@]}" "${M[@]}" -o "$O/WinDeck$S.exe" WinDeck.cpp "$O/windeck.res" -ld3d11 -ldxgi -lcomdlg32 -lwinhttp -lcrypt32 -lbcrypt -lwintrust "${L[@]}" & C=$!
wait $A; wait $B; wait $C; rm -f "$O/windeck.res"; ls -l "$O"
