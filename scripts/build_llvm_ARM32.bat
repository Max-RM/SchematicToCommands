@echo off
call "%~dp0build_common.bat" ARM32 %~1
exit /b %ERRORLEVEL%
