@echo off
setlocal
set "MOD_DIR=%~dp0.."
if not exist "%MOD_DIR%\dlls" mkdir "%MOD_DIR%\dlls"

rem Auto-detect MinGW-w64 x86_64 g++.exe (respects GPP env var, PATH, or common install folders)
if defined GPP if exist "%GPP%" goto :found_gpp
for %%P in (g++.exe) do if not "%%~$PATH:P"=="" (
    set "GPP=%%~$PATH:P"
    goto :found_gpp
)
for %%D in (
    "C:\msys64\mingw64\bin\g++.exe"
    "C:\msys64\ucrt64\bin\g++.exe"
    "C:\mingw64\bin\g++.exe"
    "C:\Program Files\mingw-w64\mingw64\bin\g++.exe"
    "D:\mingw64\bin\g++.exe"
    "D:\Program Files (x86)\mingw64\bin\g++.exe"
) do (
    if exist %%~D (
        set "GPP=%%~D"
        goto :found_gpp
    )
)

echo [ERROR] MinGW-w64 x86_64 g++.exe not found.
echo         Install MinGW-w64 / MSYS2 and add it to PATH, or set GPP=path\to\g++.exe.
exit /b 1

:found_gpp
echo [INFO] Using compiler: %GPP%
"%GPP%" -O2 -std=c++17 -DRC_DISABLE_ASSERTS -Wall -Wextra -Wno-unused-parameter ^
    -fno-exceptions -fno-rtti -I"%~dp0recast" ^
    -shared -static-libgcc -static-libstdc++ -s ^
    -o "%MOD_DIR%\dlls\main.dll" ^
    "%~dp0dllmain.cpp" ^
    "%~dp0ai_engine.cpp" ^
    "%~dp0tank_engine.cpp" ^
    "%~dp0tank_platform.cpp" ^
    "%~dp0tank_fcs.cpp" ^
    "%~dp0armor_director.cpp" ^
    "%~dp0tank_crew.cpp" ^
    "%~dp0nav_recast.cpp" ^
    "%~dp0recast\Recast.cpp" ^
    "%~dp0recast\RecastAlloc.cpp" ^
    "%~dp0recast\RecastArea.cpp" ^
    "%~dp0recast\RecastAssert.cpp" ^
    "%~dp0recast\RecastContour.cpp" ^
    "%~dp0recast\RecastFilter.cpp" ^
    "%~dp0recast\RecastLayers.cpp" ^
    "%~dp0recast\RecastMesh.cpp" ^
    "%~dp0recast\RecastMeshDetail.cpp" ^
    "%~dp0recast\RecastRasterization.cpp" ^
    "%~dp0recast\RecastRegion.cpp" ^
    "%~dp0recast\DetourAlloc.cpp" ^
    "%~dp0recast\DetourAssert.cpp" ^
    "%~dp0recast\DetourCommon.cpp" ^
    "%~dp0recast\DetourNavMesh.cpp" ^
    "%~dp0recast\DetourNavMeshBuilder.cpp" ^
    "%~dp0recast\DetourNavMeshQuery.cpp" ^
    "%~dp0recast\DetourNode.cpp" ^
    "%~dp0recast\DetourCrowd.cpp" ^
    "%~dp0recast\DetourLocalBoundary.cpp" ^
    "%~dp0recast\DetourObstacleAvoidance.cpp" ^
    "%~dp0recast\DetourPathCorridor.cpp" ^
    "%~dp0recast\DetourPathQueue.cpp" ^
    "%~dp0recast\DetourProximityGrid.cpp" ^
    -lkernel32 -luser32
if errorlevel 1 (
    echo [ERROR] MinGW-w64 compilation failed.
    exit /b 1
)
echo [OK] Built "%MOD_DIR%\dlls\main.dll"
exit /b 0
