@echo off
set PATH=C:\msys64\mingw32\bin;%PATH%
set CMAKE=C:\msys64\mingw32\bin\cmake.exe
set NINJA=C:\msys64\mingw32\bin\ninja.exe
set GXX=C:\msys64\mingw32\bin\g++.exe
set GCC=C:\msys64\mingw32\bin\gcc.exe
set PLUGINDIR=C:\Users\Administrator\Documents\cef-mobile\samp-mobile-cef-plugin

if exist "%PLUGINDIR%\build" rmdir /s /q "%PLUGINDIR%\build"
mkdir "%PLUGINDIR%\build"

"%CMAKE%" "%PLUGINDIR%" ^
    -B "%PLUGINDIR%\build" ^
    -G Ninja ^
    -DCMAKE_MAKE_PROGRAM="%NINJA%" ^
    -DCMAKE_CXX_COMPILER="%GXX%" ^
    -DCMAKE_C_COMPILER="%GCC%" ^
    -DCMAKE_BUILD_TYPE=Release ^
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ^
    2>&1

echo EXIT=%ERRORLEVEL%
