@echo off
call "%~dp0build_llvm_x64.bat" nopause
if errorlevel 1 goto FAIL
call "%~dp0build_llvm_x86.bat" nopause
if errorlevel 1 goto FAIL
call "%~dp0build_llvm_ARM64.bat" nopause
if errorlevel 1 goto FAIL
call "%~dp0build_llvm_ARM32.bat" nopause
if errorlevel 1 goto FAIL
echo All builds finished.
pause
exit /b 0
:FAIL
echo Build failed.
pause
exit /b 1
