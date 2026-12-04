@echo off
setlocal
chcp 65001 >nul

call "%~dp0_common.cmd" :init
if errorlevel 1 exit /b 1

set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Debug"
set "INPUT=%~2"
if "%INPUT%"=="" set "INPUT=Assets"
set "CONVERTER=build\bin\%CONFIG%-windows-x86_64\GlbConverter\GlbConverter.exe"
if not exist "%CONVERTER%" (
    echo [ERROR] GlbConverter has not been built. Run Tools\@build.cmd %CONFIG% _Tools\GlbConverter first.
    exit /b 1
)

if "%~3"=="" (
    python "%~dp0GlbConverter\convert_glb.py" "%CONVERTER%" "%INPUT%"
) else (
    python "%~dp0GlbConverter\convert_glb.py" "%CONVERTER%" "%INPUT%" "%~3"
)
exit /b %ERRORLEVEL%
