@echo off
chcp 65001 >nul
setlocal
set "ROOT=%~dp0"
set "SRC=%ROOT%HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix\src"

echo ============================================================
echo [1/3] Building HLLBotFix native C++ core (main.dll)...
echo ============================================================
call "%SRC%\build.bat"
if errorlevel 1 exit /b 1

echo.
echo ============================================================
echo [2/3] Building Steam/Epic offline launcher and shim...
echo ============================================================
call "%SRC%\build_launcher.bat"
if errorlevel 1 exit /b 1

echo.
echo ============================================================
echo [3/3] Building Solo Control Panel (FieldPanel.cs)...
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
    /reference:System.IO.Compression.dll /reference:System.IO.Compression.FileSystem.dll ^
    /out:"%ROOT%单机控制台.exe" "%SRC%\FieldPanel.cs"
if errorlevel 1 (
    echo [ERROR] C# compilation failed.
    exit /b 1
)
echo [OK] Built "%ROOT%单机控制台.exe"
echo.
echo All components (Steam + Epic universal) built successfully!
exit /b 0
