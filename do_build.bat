@echo off
set CMAKE=C:\Users\Administrator\AppData\Local\Android\Sdk\cmake\3.22.1\bin\cmake.exe
set PLUGINDIR=C:\Users\Administrator\Documents\cef-mobile\samp-mobile-cef-plugin
set COMPDIR=C:\Users\Administrator\Documents\cef-mobile\liberaltown-framework\components

echo [1/2] Building...
"%CMAKE%" --build "%PLUGINDIR%\build" --config Release 2>&1
if %ERRORLEVEL% NEQ 0 (
    echo BUILD FAILED
    exit /b 1
)

echo [2/2] Copying to components/...
copy /y "%PLUGINDIR%\build\samp-mobile-cef.dll" "%COMPDIR%\samp-mobile-cef.dll"
if exist "%PLUGINDIR%\build\samp-mobile-cef.so" copy /y "%PLUGINDIR%\build\samp-mobile-cef.so" "%COMPDIR%\samp-mobile-cef.so"

echo.
echo DONE
dir "%COMPDIR%\samp-mobile-cef*"
