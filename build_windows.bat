@echo off
set GCC=C:\msys64\mingw32\bin\g++.exe
set OUT=..\liberaltown-framework\plugins\samp-mobile-cef.dll
set SRC=src\main.cpp
set INC=-Isrc -Ideps\samp-plugin-sdk -Ideps\samp-plugin-sdk\amx

echo Building samp-mobile-cef.dll (Windows x86)...
cd /d "%~dp0"

"%GCC%" %SRC% %INC% ^
    -m32 ^
    -std=c++17 ^
    -O2 ^
    -shared ^
    -DWIN32 ^
    -D_WIN32 ^
    -static-libgcc ^
    -static-libstdc++ ^
    -o "%OUT%" ^
    2>&1

if %ERRORLEVEL% == 0 (
    echo.
    echo SUCCESS: samp-mobile-cef.dll built ^& copied to plugins/
) else (
    echo.
    echo FAILED — see error above
    exit /b 1
)
