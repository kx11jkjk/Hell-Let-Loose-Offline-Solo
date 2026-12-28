@echo off
chcp 65001 >nul
setlocal
set "ROOT=%~dp0"
set "SRC=%ROOT%HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix\src"

echo ============================================================
echo [1/2] Building HLLBotFix native C++ core (main.dll)...
echo ============================================================
call "%SRC%\build.bat"
if errorlevel 1 exit /b 1

echo.
echo ============================================================
echo [2/2] Building Solo Control Panel (FieldPanel.cs)...
echo ============================================================
set "CSC="
for %%C in (
    "%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
    "%WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe"
) do (
    if not defined CSC if exist %%~C set "CSC=%%~C"
)
if not defined CSC (
    echo [ERROR] .NET Framework 4.x csc.exe not found.
    exit /b 1
)
echo [INFO] Using C# compiler: %CSC%
"%CSC%" /nologo /codepage:65001 /optimize+ /warn:4 /warnaserror /target:winexe ^
    /reference:System.dll /reference:System.Drawing.dll /reference:System.Windows.Forms.dll ^
    /out:"%ROOT%HLLSoloConsole.exe" "%SRC%\FieldPanel.cs"
if errorlevel 1 (
    echo [ERROR] C# compilation failed.
    exit /b 1
)
echo [OK] Built "%ROOT%HLLSoloConsole.exe"
echo.
echo All components built successfully!
exit /b 0
