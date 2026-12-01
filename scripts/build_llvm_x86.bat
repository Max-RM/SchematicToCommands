@echo off
call "%~dp0build_common.bat" x86 %~1
exit /b %ERRORLEVEL%
