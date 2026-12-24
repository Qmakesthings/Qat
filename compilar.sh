#!/bin/sh
# Requer Python (pillow, numpy, scipy, opencv-python-headless) e MinGW-w64
set -e
python3 preparar.py
for k in black darkgrey grey Turtle Ana Mercy TortoiseShell_Ana TortoiseShell_Dark TortoiseShell_Light Orange Raccoon Pigeon; do python3 preparar.py $k; done
python3 gerar.py
x86_64-w64-mingw32-windres qat.rc qat.o
x86_64-w64-mingw32-g++-posix -O2 -s -mwindows qat.cpp qat.o -o Qat.exe -static -lgdiplus -lgdi32 -lole32 -lshell32 -ladvapi32
