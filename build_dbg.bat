@echo off
set GCC=C:\msys64\mingw32\bin\g++.exe
set SRC=src\main.cpp
set SDK=deps\samp-plugin-sdk
cd /d "%~dp0"
"%GCC%" %SRC% -Isrc -I%SDK% -I%SDK%\amx -m32 -std=c++17 -O2 -shared -DWIN32 -D_WIN32 -static-libgcc -static-libstdc++ -o samp-mobile-cef.dll 2>build_err.txt
type build_err.txt
echo EXIT=%ERRORLEVEL%
