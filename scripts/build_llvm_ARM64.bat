@echo off
call "%~dp0build_common.bat" ARM64 %~1
exit /b %ERRORLEVEL%
