@echo off
setlocal ENABLEDELAYEDEXPANSION

set "ARCH=%~1"
set "NOPAUSE=%~2"
if "%ARCH%"=="" (
    echo Usage: build_common.bat x64^|x86^|ARM64^|ARM32
    exit /b 1
)

set "SCRIPT_DIR=%~dp0"
set "CFG=%SCRIPT_DIR%llvm-path.txt"
if exist "%CFG%" set /p TOOLCHAIN=<"%CFG%"
if not defined TOOLCHAIN set "TOOLCHAIN=C:\llvm-mingw"
if not exist "%TOOLCHAIN%\bin" (
    echo [Error] llvm-mingw not found: "%TOOLCHAIN%"
    echo Write the toolchain path into scripts\llvm-path.txt
    if not defined NOPAUSE pause
    exit /b 1
)
echo %TOOLCHAIN%>"%CFG%"

pushd "%SCRIPT_DIR%.."
set "ROOT=%CD%"
popd

set "BIN=%TOOLCHAIN%\bin"
set "WIN7=0"

if /I "%ARCH%"=="x64" (
    set "CC=%BIN%\x86_64-w64-mingw32-clang++.exe"
    set "CRTSRC=%TOOLCHAIN%\x86_64-w64-mingw32\lib\libmsvcrt-os.a"
    set "WIN7=1"
) else if /I "%ARCH%"=="x86" (
    set "CC=%BIN%\i686-w64-mingw32-clang++.exe"
    set "CRTSRC=%TOOLCHAIN%\i686-w64-mingw32\lib\libmsvcrt-os.a"
    set "WIN7=1"
) else if /I "%ARCH%"=="ARM64" (
    set "CC=%BIN%\aarch64-w64-mingw32-clang++.exe"
) else if /I "%ARCH%"=="ARM32" (
    set "CC=%BIN%\armv7-w64-mingw32-clang++.exe"
) else (
    echo Unknown architecture: %ARCH%
    exit /b 1
)

if not exist "%CC%" (
    echo Compiler not found: %CC%
    if not defined NOPAUSE pause
    exit /b 1
)

set "RC=%BIN%\llvm-rc.exe"
if not exist "%RC%" set "RC=%BIN%\windres.exe"
if not exist "%RC%" (
    echo llvm-rc or windres not found
    exit /b 1
)

set "OBJ=%ROOT%\build\obj\%ARCH%"
set "DIST=%ROOT%\dist\%ARCH%"
if not exist "%OBJ%" mkdir "%OBJ%"
if not exist "%DIST%" mkdir "%DIST%"

echo Building %ARCH% with %CC%

set "RESOBJ=%OBJ%\app.res"
for %%F in ("%RC%") do set "RCBASENAME=%%~nF"
if /I "%RCBASENAME%"=="windres" (
    pushd "%ROOT%\src"
    "%RC%" -O coff -i app.rc -o "%RESOBJ%"
    set "RCERR=!ERRORLEVEL!"
    popd
) else (
    pushd "%ROOT%\src"
    "%RC%" /nologo /FO "%RESOBJ%" app.rc
    set "RCERR=!ERRORLEVEL!"
    popd
)
if not "!RCERR!"=="0" (
    echo Resource compiler failed.
    if not defined NOPAUSE pause
    exit /b 1
)

set "EXTRADEF="
set "EXTRALIB="
if "%WIN7%"=="1" (
    if not exist "%ROOT%\build\crt\%ARCH%" mkdir "%ROOT%\build\crt\%ARCH%"
    copy /Y "%CRTSRC%" "%ROOT%\build\crt\%ARCH%\libmsvcrt.a" >nul
    set "EXTRALIB=-L%ROOT%\build\crt\%ARCH%"
    set "EXTRADEF=-DSTC_WIN7_CRT"
    set "SUBCON=console:6.01"
    set "SUBGUI=windows:6.01"
) else (
    set "SUBCON=console:6.01"
    set "SUBGUI=windows:6.01"
)

set "COMMON=-std=c++17 -O2 -ffunction-sections -fdata-sections -finput-charset=utf-8 -DNOMINMAX -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -DWINVER=0x0601 -municode -static"
set "SRC=%ROOT%\src\i18n.cpp %ROOT%\src\inflate.cpp %ROOT%\src\nbt.cpp %ROOT%\src\schematic.cpp %ROOT%\src\blocks.cpp %ROOT%\src\convert.cpp %ROOT%\src\win7_crt.cpp"

"%CC%" %COMMON% %EXTRADEF% %EXTRALIB% %SRC% "%ROOT%\src\self_test.cpp" "%ROOT%\src\cli.cpp" "%RESOBJ%" -lshell32 -luser32 -Wl,--gc-sections "-Wl,-subsystem,%SUBCON%" -s -o "%DIST%\SchematicToCommands_cli_%ARCH%.exe"
if errorlevel 1 (
    echo CLI build failed.
    if not defined NOPAUSE pause
    exit /b 1
)

"%CC%" %COMMON% %EXTRADEF% %EXTRALIB% -mwindows %SRC% "%ROOT%\src\gui.cpp" "%RESOBJ%" -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -luser32 -Wl,--gc-sections "-Wl,-subsystem,%SUBGUI%" -s -o "%DIST%\SchematicToCommands_%ARCH%.exe"
if errorlevel 1 (
    echo GUI build failed.
    if not defined NOPAUSE pause
    exit /b 1
)

echo Built:
echo   %DIST%\SchematicToCommands_%ARCH%.exe
echo   %DIST%\SchematicToCommands_cli_%ARCH%.exe
if not defined NOPAUSE pause
exit /b 0
