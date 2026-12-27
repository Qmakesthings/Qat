#!/bin/sh
# Compila o Qat.exe (Linux ou WSL). As outras skins fazem-se com adicionar_skin.py
set -e
python3 preparar.py
python3 gerar.py
x86_64-w64-mingw32-windres qat.rc qat.o
x86_64-w64-mingw32-g++-posix -O2 -s -mwindows qat.cpp qat.o -o Qat.exe -static -lgdiplus -lgdi32 -lole32 -lshell32 -ladvapi32 -lwinhttp -lbcrypt
