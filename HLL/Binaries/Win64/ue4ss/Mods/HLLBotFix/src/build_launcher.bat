@echo off
setlocal
set "MOD_DIR=%~dp0.."
for %%I in ("%~dp0..\..\..\..\..\..\..") do set "GAME_ROOT=%%~fI"
if not exist "%MOD_DIR%\dlls" mkdir "%MOD_DIR%\dlls"

set "GPP=D:\Program Files (x86)\mingw64\bin\g++.exe"
if not exist "%GPP%" (
    echo [ERROR] MinGW-w64 compiler not found at "%GPP%".
    exit /b 1
)

echo [1/2] Building HLLoffline_shim.dll ...
"%GPP%" -O2 -std=c++17 -Wall -Wextra -Wno-unused-parameter -Werror ^
    -fno-exceptions -fno-rtti ^
    -shared -static -static-libgcc -static-libstdc++ -s ^
    -o "%MOD_DIR%\dlls\HLLoffline_shim.dll" ^
    "%~dp0HLLoffline_shim.cpp" ^
    -lkernel32 -luser32
if errorlevel 1 (
    echo [ERROR] HLLoffline_shim.dll compilation failed.
    exit /b 1
)
echo [OK] Built "%MOD_DIR%\dlls\HLLoffline_shim.dll"

echo [2/2] Building HLLoffline_start.exe ...
"%GPP%" -O2 -std=c++17 -Wall -Wextra -Wno-unused-parameter -Werror ^
    -fno-exceptions -fno-rtti -mwindows -municode ^
    -static -static-libgcc -static-libstdc++ -s ^
    -o "%GAME_ROOT%\HLLoffline_start.exe" ^
    "%~dp0HLLoffline_start.cpp" ^
    -lkernel32 -luser32 -ladvapi32 -lshell32
if errorlevel 1 (
    echo [ERROR] HLLoffline_start.exe compilation failed.
    exit /b 1
)
echo [OK] Built "%GAME_ROOT%\HLLoffline_start.exe"
exit /b 0
