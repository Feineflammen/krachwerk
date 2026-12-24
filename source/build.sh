#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${CXX:=x86_64-w64-mingw32-g++}"
: "${RC:=x86_64-w64-mingw32-windres}"
dest=out/Krachwerk.vst3/Contents/x86_64-win
mkdir -p "$dest"
"$RC" asset.rc -O coff -o out/asset.o
"$CXX" -std=c++20 -O3 -DNDEBUG -I. -static -s -shared plugin.cpp out/asset.o -o "$dest/Krachwerk.vst3" -lgdiplus -lgdi32 -lole32 -lcomdlg32 -luser32 -lwinmm
