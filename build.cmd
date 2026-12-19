@echo off
g++ -std=c++17 -O2 -static -mwindows -s Solaris.cpp -o Solaris.exe -ld3d11 -ld3dcompiler -ldxgi -lruntimeobject -ldwmapi -lwinmm -lgdiplus -lshell32
