@echo off
REM build-windows.bat — build KlipperMacroUpdateManager on Windows
REM Requires: CMake, Ninja, Qt6 (e.g. from official installer), MSVC or MinGW-w64
REM Usage: scripts\build-windows.bat [--release] [--package]

setlocal enabledelayedexpansion

set BUILD_TYPE=Debug
set PACKAGE=0

where cmake >nul 2>&1 || (
    echo ERROR: cmake not found in PATH.
    exit /b 1
)
where ninja >nul 2>&1 || (
    echo ERROR: ninja not found in PATH.
    exit /b 1
)

for %%A in (%*) do (
    if "%%A"=="--release" set BUILD_TYPE=Release
    if "%%A"=="--package" set PACKAGE=1
)

echo === KlipperMacroUpdateManager Windows Build ===
echo     Build type : %BUILD_TYPE%

REM ── Qt6 location — adjust if installed elsewhere ───────────────────────────
if not defined CMAKE_PREFIX_PATH (
    if exist "C:\Qt\6.7.3\msvc2019_64\lib\cmake\Qt6" (
        set CMAKE_PREFIX_PATH=C:\Qt\6.7.3\msvc2019_64
    ) else if exist "C:\Qt\6.7.3\mingw_64\lib\cmake\Qt6" (
        set CMAKE_PREFIX_PATH=C:\Qt\6.7.3\mingw_64
    ) else (
        echo WARNING: CMAKE_PREFIX_PATH not set and Qt6 not found at default paths.
        echo Set CMAKE_PREFIX_PATH=C:\Qt\<version>\<kit> and re-run.
    )
)

set ROOT_DIR=%~dp0..
set BUILD_DIR=%ROOT_DIR%\build

REM If build dir was configured with a different generator, use a dedicated Ninja dir.
if exist "%BUILD_DIR%\CMakeCache.txt" (
    set CACHED_GENERATOR=
    for /f "tokens=2 delims==" %%G in ('findstr /b "CMAKE_GENERATOR:INTERNAL=" "%BUILD_DIR%\CMakeCache.txt"') do set CACHED_GENERATOR=%%G
    if defined CACHED_GENERATOR (
        if /i not "!CACHED_GENERATOR!"=="Ninja" (
            echo NOTICE: Existing %BUILD_DIR% uses generator '!CACHED_GENERATOR!'.
            set BUILD_DIR=%ROOT_DIR%\build-ninja
            echo         Using !BUILD_DIR! for this script run.
        )
    )
)

if defined CMAKE_PREFIX_PATH (
    cmake -B "%BUILD_DIR%" ^
          -G Ninja ^
          -DCMAKE_BUILD_TYPE=%BUILD_TYPE% ^
          -DCMAKE_PREFIX_PATH="%CMAKE_PREFIX_PATH%" ^
          -DCMAKE_INSTALL_PREFIX="%BUILD_DIR%\install" ^
          -S "%ROOT_DIR%"
) else (
    cmake -B "%BUILD_DIR%" ^
          -G Ninja ^
          -DCMAKE_BUILD_TYPE=%BUILD_TYPE% ^
          -DCMAKE_INSTALL_PREFIX="%BUILD_DIR%\install" ^
          -S "%ROOT_DIR%"
)

if errorlevel 1 goto :error

cmake --build "%BUILD_DIR%" --parallel
if errorlevel 1 goto :error

echo.
echo Binary: %BUILD_DIR%\klipper-macro-manager.exe

if "%PACKAGE%"=="1" (
    echo.
    echo === Packaging ===
    where windeployqt >nul 2>&1 || (
        echo ERROR: windeployqt not found in PATH.
        exit /b 1
    )
    where cpack >nul 2>&1 || (
        echo ERROR: cpack not found in PATH.
        exit /b 1
    )
    cmake --install "%BUILD_DIR%"
    REM windeployqt bundles required Qt DLLs next to the exe
    windeployqt --release "%BUILD_DIR%\klipper-macro-manager.exe"
    cd "%BUILD_DIR%"
    cpack -G NSIS
)

goto :eof

:error
echo Build failed.
exit /b 1
