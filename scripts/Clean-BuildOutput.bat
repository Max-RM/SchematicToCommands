@echo off
set "ROOT=%~dp0.."
pushd "%ROOT%"
if exist "build" rmdir /s /q "build"
echo Cache removed: build\
echo Output in dist\ is left in place.
popd
pause
